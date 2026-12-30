#pragma once
// Included inside peri. The rolling C0 channel may still be serving an
// older snapshot. Earlier formats keep their previous optical path.
namespace maritime {
struct Water {
    F cloud,ice,rain,snow;
    inline Water blend(const Water& q,F x)const{
        return {mix(cloud,q.cloud,x),mix(ice,q.ice,x),mix(rain,q.rain,x),mix(snow,q.snow,x)};
    }
};
struct Stratum {
    V a,b;
    Water phase;
};
struct Air {
    Stratum deck[3];
    float weight=0;
    bool valid=false;
};
inline bool available(){
    const auto& f=atmosphere::fields[0];
    return f.valid()&&f.current.size()>=atmosphere::maritime;
}
// Evaluate each inverse trajectory on the side of its last reset. A
// frame can straddle the reset, e.g. solver steps 58 -> 66. A coordinate
// whose epoch has changed carries zero weight at the crossing. Interpolating
// old and new world positions directly would sweep a plume across the sky.
struct Clock {
    float a0,a1,b0,b1,weight;
    Clock(uint32_t first,uint32_t last,float t){
        constexpr uint32_t cycle=64;
        uint32_t dt=last-first;
        if(dt>=cycle){
            static const bool carry=[](){
                const char* p="1";
                return p&&std::atoi(p)==1;
            }();
            // The common old snapshot still supplies the first endpoint
            // after a long hold. Only the last cycle of reset ages is
            // observable. A backwards clock remains a fresh start.
            if(carry&&last>first)dt=1+(dt-1)%cycle;
            else{dt=0;t=1.f;first=last;}
        }
        const float u=t*dt;
        auto pair=[&](uint32_t age,float& prior,float& fresh){
            if(!dt){prior=0;fresh=1.f;return;}
            uint32_t until=age?cycle-age:0;
            if(until>=dt){prior=1.f-t;fresh=t;return;}
            if(u<float(until)){
                prior=1.f;fresh=0;
            }else{
                prior=0.f;fresh=(u-float(until))/float(dt-until);
            }
        };
        pair(first%cycle,a0,a1);
        pair((first+cycle/2)%cycle,b0,b1);
        float age=float(first%cycle)+u;
        if(age>=cycle)age-=cycle;
        float gate=std::min(age,cycle-age)*(2.f/cycle);
        weight=gate*gate*(3.f-2.f*gate);
    }
};
inline Air sample(V n,float t){
    Air out;
    if(!available())return out;
    constexpr auto m=atmosphere::mixed;
    const auto& f=atmosphere::fields[0];
    const uint32_t* b=f.current.data();
    uint32_t to=b[atmosphere::boreal];
    const uint32_t* a=f.past.size()>=atmosphere::maritime?f.past.data():b;
    uint32_t from=a[atmosphere::boreal];
    Clock clock(from,to,t);
    out.valid=true;out.weight=clock.weight;
    F x=frac(.5f+met::angle(n.x,n.z)*.15915494309f)*m.w;
    F y=sat(.5f+met::angle(n.y,sqrtF(sq(n.x)+sq(n.z)))*.31830988618f)*(m.h-1);
    F i=lo(m.w-1,floorF(x)),j=lo(m.h-2,floorF(y));
    I slot=addi(toI(i),muli(toI(j),m.stride()));
    F u=x-i,v=y-j;
    auto read=[&](const uint32_t* p){
        auto at=[&](int dy){
            auto node=[&](int dx){
                I z=met::word(p+dx+dy,slot);
                auto component=[](F q){
                    return sq((q*.625f)/hi(1.f,255.f-q));
                };
                return Water{component(toF(z&ivec(255))),component(toF(shr(z,8)&ivec(255))),
                    component(toF(shr(z,16)&ivec(255))),component(toF(shr(z,24)))};
            };
            return node(0).blend(node(1),u);
        };
        return at(0).blend(at(m.stride()),v);
    };
    struct Pair {F a,b;};
    auto drift=[&](const uint32_t* p){
        auto at=[&](int dy){
            I left=met::word(p+dy,slot),right=met::word(p+dy+1,slot);
            return Pair{mix(toF(left&ivec(65535)),toF(right&ivec(65535)),u)-32768.f,
                        mix(toF(shr(left,16)),toF(shr(right,16)),u)-32768.f};
        };
        auto low=at(0),high=at(m.stride());
        return Pair{mix(low.a,high.a,v),mix(low.b,high.b,v)};
    };
    auto wind=[&](int offset){
        Pair right=drift(b+offset);
        if(t>=1.f||a==b)return Pair{right.a*.000024f,right.b*.000024f};
        Pair left=drift(a+offset);
        return Pair{(left.a*clock.a0+right.a*clock.a1)*.000024f,
                    (left.b*clock.b0+right.b*clock.b1)*.000024f};
    };
    for(int k=0;k<3;k++){
        int p=m.offset+k*m.plane();
        Water phase=read(b+p);
        if(t<1.f&&a!=b)phase=read(a+p).blend(phase,t);
        auto x=wind(p+3*m.plane()),y=wind(p+6*m.plane()),z=wind(p+9*m.plane());
        out.deck[k]={V(x.a,y.a,z.a),V(x.b,y.b,z.b),phase};
    }
    return out;
}
// Ground fallout from the actual pressure column. Rates are
// normalized mass fluxes. A legacy C0 client has no phase information.
inline Water surface(V outward,double time){
    if(!available())return {0,0,0,0};
    return sample(outward,atmosphere::fields[0].preciseFraction(time)).deck[0].phase;
}
// A ray visits a few of the 160x80 trajectory cells. An aperture can
// visit 34 different times in one frame. Resolve only the cells touched
// at each time and keep their bilinear edge coefficients in the worker.
// The full temporal interpolation still precedes every spatial mix.
struct Field {
    static constexpr int stride=atmosphere::mixed.stride(),plane=atmosphere::mixed.plane();
    struct Key {
        uint32_t version,from,to;
        float age;
        const uint32_t *a,*b;
        bool operator==(const Key& k)const{
            return version==k.version&&from==k.from&&to==k.to&&age==k.age&&a==k.a&&b==k.b;
        }
    };
    Key key{};
    float weight=0;
    Clock clock{0,0,1.f};
    struct Edge {
        float a,da,b,db;
        inline F sample(F u,F v)const{
            return mix(F(a)+u*da,F(b)+u*db,v);
        }
    };
    struct Stencil {
        int address=-1;
        Edge axis[18],wet;
    };
    // These records are private to the calling render thread. A Motion
    // consumes its borrowed Field in the same column, before any other
    // pressure time is requested.
    mutable Stencil stencil[8];
    static inline const Field* current(float t){
        if(!available())return nullptr;
        const auto& f=atmosphere::fields[0];
        auto b=f.current.data(),a=f.past.size()>=atmosphere::maritime?f.past.data():b;
        constexpr int p=atmosphere::boreal;
        Key k{f.active,a[p],b[p],t,a,b};
        struct Times {
            Field sample[40];
            unsigned last=0,next=0;
        };
        static thread_local std::unique_ptr<Times> history;
        if(!history)history=std::make_unique<Times>();
        Times& times=*history;
        if(times.sample[times.last].key==k)return times.sample+times.last;
        for(unsigned j=0;j<40;j++)if(times.sample[j].key==k){
            times.last=j;
            return times.sample+j;
        }
        times.last=times.next;
        times.next=(times.next+1)%40;
        Field& fresh=times.sample[times.last];
        fresh.key=k;
        fresh.clock=Clock(k.from,k.to,t);
        fresh.weight=fresh.clock.weight;
        for(auto& q:fresh.stencil)q.address=-1;
        fresh.patch.valid=false;
        return &fresh;
    }
    __attribute__((noinline)) void resolve(Stencil& out,int address)const{
        auto [version,first,last,t,a,b]=key;
        constexpr int step[]={0,1,stride,stride+1};
        auto edge=[](const float* s){return Edge{s[0],s[1]-s[0],s[2],s[3]-s[2]};};
        for(int k=0;k<9;k++){
            const int p=atmosphere::mixed.offset+(k+3)*plane+address;
            float left[4],right[4];
            for(int j=0;j<4;j++){
                uint32_t x=a[p+step[j]],y=b[p+step[j]];
                float ax=float(x&65535)-32768.f,ay=float(y&65535)-32768.f;
                float bx=float(x>>16)-32768.f,by=float(y>>16)-32768.f;
                left[j]=(ax*clock.a0+ay*clock.a1)*.000024f;
                right[j]=(bx*clock.b0+by*clock.b1)*.000024f;
            }
            out.axis[k]=edge(left);
            out.axis[k+9]=edge(right);
        }
        const int offset=atmosphere::windPlane(0)+address;
        float wet[4];
        for(int j=0;j<4;j++){
            float x=float(a[offset+step[j]]>>24)*(1.21f/255.f);
            float y=float(b[offset+step[j]]>>24)*(1.21f/255.f);
            wet[j]=x+(y-x)*t;
        }
        out.wet=edge(wet);
        out.address=address;
    }
    struct Sample {V a,b;F q;};
    struct Pair {F a,b;};
    // A broad beam spans multiple C0 cells, but traverses very few
    // cell edges between the top and the bottom of the atmosphere.
    // Keep both inverse trajectories at the actual four corners of
    // every lane. Membership is exact, including longitude wrap and
    // pole closure. Re-evaluate the spatial and vertical weights at
    // each point, including inside the solar path.
    struct Patch {
        I address;
        Pair corner[9][4];
        bool valid=false;
        inline Pair sample(int k,F u,F v)const{
            auto* p=corner[k];
            auto blend=[](Pair x,Pair y,F t){return Pair{mix(x.a,y.a,t),mix(x.b,y.b,t)};};
            return blend(blend(p[0],p[1],u),blend(p[2],p[3],u),v);
        }
    };
    mutable Patch patch;
    __attribute__((noinline)) void resolve(Patch& out,I slot)const{
#ifdef __AVX512F__
        // Exact adjacent trajectory table. Use the actual 4x4 pressure
        // nodes when every active column is representable by that tile.
        const int center=_mm_cvtsi128_si32(_mm512_castsi512_si128(_mm512_permutexvar_epi32(ivec(7),slot)));
        constexpr int w=atmosphere::mixed.w,h=atmosphere::mixed.h;
        const int x=std::max(0,std::min(w-3,center%stride-1));
        const int y=std::max(0,std::min(h-4,center/stride-1));
        const int base=y*stride+x;
        I offset=_mm512_sub_epi32(slot,ivec(base));
        I row=_mm512_srli_epi32(offset,7);
        I col=_mm512_sub_epi32(offset,muli(row,stride));
        if(!(_mm512_cmpgt_epu32_mask(row,ivec(2))|_mm512_cmpgt_epu32_mask(col,ivec(2)))){
            I start=addi(col,_mm512_slli_epi32(row,2));
            constexpr int jump[]={0,1,4,5};
            for(int k=0;k<9;k++){
                const int site=atmosphere::mixed.offset+(k+3)*plane+base;
                auto line=[&](const uint32_t* data){
                    const uint32_t* p=data+site;
                    auto row=[&](int i){return _mm_loadu_si128(reinterpret_cast<const __m128i*>(p+i*stride));};
                    I tile=_mm512_castsi128_si512(row(0));
                    tile=_mm512_inserti32x4(tile,row(1),1);
                    tile=_mm512_inserti32x4(tile,row(2),2);
                    return _mm512_inserti32x4(tile,row(3),3);
                };
                I x=line(key.a),y=line(key.b);
                F ax=toF(x&ivec(65535))-32768.f,ay=toF(y&ivec(65535))-32768.f;
                F bx=toF(shr(x,16))-32768.f,by=toF(shr(y,16))-32768.f;
                F a=(ax*clock.a0+ay*clock.a1)*.000024f,b=(bx*clock.b0+by*clock.b1)*.000024f;
                for(int j=0;j<4;j++){
                    I index=addi(start,ivec(jump[j]));
                    out.corner[k][j]={F(_mm512_permutexvar_ps(index,a.v)),F(_mm512_permutexvar_ps(index,b.v))};
                }
            }
            out.address=slot;out.valid=true;
            return;
        }
#endif
        constexpr int delta[]={0,1,stride,stride+1};
        for(int k=0;k<9;k++){
            const int base=atmosphere::mixed.offset+(k+3)*plane;
            for(int j=0;j<4;j++){
                I x=met::word(key.a+base+delta[j],slot);
                I y=met::word(key.b+base+delta[j],slot);
                F ax=toF(x&ivec(65535))-32768.f,ay=toF(y&ivec(65535))-32768.f;
                F bx=toF(shr(x,16))-32768.f,by=toF(shr(y,16))-32768.f;
                out.corner[k][j]={(ax*clock.a0+ay*clock.a1)*.000024f,(bx*clock.b0+by*clock.b1)*.000024f};
            }
        }
        out.address=slot;
        out.valid=true;
    }
    template<bool direct> inline Sample at(int index,I slot,F u,F v,F h,bool wet)const{
        Stencil* cached=nullptr;
        if constexpr(direct){
            cached=stencil+((index+(index>>7)*2)&7);
            if(cached->address!=index)resolve(*cached,index);
        }
        auto interp=[&](auto load){
            auto line=[&](int dy){return mix(load(dy),load(dy+1),u);};
            return mix(line(0),line(stride),v);
        };
        if constexpr(!direct){
            if(!patch.valid||std::memcmp(&slot,&patch.address,sizeof(slot)))resolve(patch,slot);
        }
        auto cell=[&](int k){
            if constexpr(direct)return Pair{cached->axis[k].sample(u,v),cached->axis[k+9].sample(u,v)};
            else return patch.sample(k,u,v);
        };
        F s=smooth(.01032f,.01546f,h),t=smooth(.01546f,.02207f,h);
        bool second=!all(h<F(.01032f));
        bool third=!all(h<F(.01546f));
        auto z=[&](int dim){
            auto a=cell(dim);
            if(!second)return a;
            auto b=cell(dim+1);
            a={mix(a.a,b.a,s),mix(a.b,b.b,s)};
            if(!third)return a;
            auto c=cell(dim+2);
            return Pair{mix(a.a,c.a,t),mix(a.b,c.b,t)};
        };
        F moisture=0;
        if(wet){
            if constexpr(direct)moisture=cached->wet.sample(u,v);
            else moisture=interp([&](int offset){
                auto sample=[&](const uint32_t* p){
                    return toF(shr(met::word(p+atmosphere::windPlane(0)+offset,slot),24))*(1.21f/255.f);
                };
                return mix(sample(key.a),sample(key.b),key.age);
            });
        }
        auto x=z(0),y=z(3),w=z(6);
        return {V(x.a,y.a,w.a),V(x.b,y.b,w.b),moisture};
    }
    inline Sample sample(met::Column::UV uv,F height,bool wet=true)const{
        // Bound the base and the +1 taps before *any* lane is converted
        // to an integer, including lanes with no physical cloud interval.
        constexpr auto m=atmosphere::mixed;
        F x=sat(uv.u)*m.w,y=sat(uv.v)*(m.h-1);
        F i=lo(m.w-1,floorF(x)),j=lo(m.h-2,floorF(y));
        F p=i+j*stride;
        I slot=toI(p);
        F u=x-i,v=y-j;
        const int k=int(p.v[0]);
        if(all(absF(p-float(k))<.5f))return at<true>(k,slot,u,v,height,wet);
        return at<false>(k,slot,u,v,height,wet);
    }
};

// One solar/optical sample carries the two parcels passing through it.
// The pressure intervals are smoothly overlapped. A short correlation
// estimate keeps identical trajectories at unit variance in still air.
struct Footprint {
    V a,b;
    F separation,drier;
    float first;
    bool valid;
    inline Footprint(V left,V right,float weight):
        a(left),b(right),separation(dot(left-right,left-right)),drier(0),first(weight),valid(true){}
    inline Footprint(const Field* field,met::Column::UV uv,F height,V legacy,F dry,bool wet=true):
        a(legacy),b(legacy),separation(0),drier(dry),first(0),valid(field!=nullptr){
        if(!valid)return;
        auto at=field->sample(uv,height,wet);
        a=-at.a;b=-at.b;
        separation=dot(b-a,b-a);
        if(wet)drier=smooth(.53f,.31f,at.q);
        first=field->weight;
    }
    // Remove the integral part of the world position before adding
    // a small, moving displacement. The product remainder retains
    // the local fraction even at the opposite side of the planet.
    struct Cell {
        V base,offset;
        F rate;
        __attribute__((always_inline)) Cell(const V& point,F f):rate(f){
            auto axis=[&](F p,F& i){
                i=floorF(p*f);
#ifdef __AVX512F__
                return F(_mm512_fmsub_ps(p.v,f.v,i.v));
#else
                return F(_mm512_fmsub_ps(p.v,f.v,i.v));
#endif
            };
            offset.x=axis(point.x,base.x);
            offset.y=axis(point.y,base.y);
            offset.z=axis(point.z,base.z);
        }
        __attribute__((always_inline)) inline V moved(const V& d)const{
            auto axis=[&](F dx,F u){
#ifdef __AVX512F__
                return F(_mm512_fmadd_ps(dx.v,rate.v,u.v));
#else
                return F(_mm512_fmadd_ps(dx.v,rate.v,u.v));
#endif
            };
            return V(axis(d.x,offset.x),axis(d.y,offset.y),axis(d.z,offset.z));
        }
    };
    struct Origin {
        I sum;
        V raw;
        F x,y,z;
        __attribute__((always_inline)) explicit Origin(const V& p):Origin(p,V(0)){}
        __attribute__((always_inline)) Origin(const Cell& cell,const V& delta):Origin(cell.moved(delta),cell.base){}
        __attribute__((always_inline)) Origin(const V& p,const V& base){
            F a=floorF(p.x),b=floorF(p.y),c=floorF(p.z);
            // The doubled fraction is exact in binary arithmetic.
            auto kernel=[](F q){
#ifdef __AVX512F__
                return sq(q)*F(_mm512_fnmadd_ps(q.v,F(2.f).v,F(3.f).v));
#else
                return sq(q)*F(_mm512_fnmadd_ps(q.v,F(2.f).v,F(3.f).v));
#endif
            };
            raw=V(p.x-a,p.y-b,p.z-c);
            x=kernel(raw.x);y=kernel(raw.y);z=kernel(raw.z);
            a=a+base.x;b=b+base.y;c=c+base.z;
            constexpr int dx=501125321,dy=1136930381,dz=1720413743;
            auto i=addi(muli(toI(a),dx),ivec(0x6412b95f));
            sum=addi(i,addi(muli(toI(b),dy),muli(toI(c),dz)));
        }

    };
    struct Contrast { F density,slope; };
    static inline F lerpF(F a,F b,F u){
#ifdef __AVX512F__
        return F(_mm512_fmadd_ps((b-a).v,u.v,a.v));
#else
        return F(_mm512_fmadd_ps((b-a).v,u.v,a.v));
#endif
    }
    struct Noise {
        F a,b,c,d,e,f,g,h;
        __attribute__((always_inline)) explicit Noise(I sum){
            constexpr uint32_t dx=501125321u,dy=1136930381u,dz=1720413743u;
            auto hash=[&](uint32_t slot){
                I q=addi(sum,ivec(int(slot)));
                return toF(muli(xori(q,shr(q,15)),0x27d4eb2d));
            };
            a=hash(0);b=hash(dx);c=hash(dy);d=hash(dy+dx);
            e=hash(dz);f=hash(dz+dx);g=hash(dz+dy);h=hash(dz+dy+dx);
        }
        // Analytic directional derivative of trilinear value noise.
        // Each fractional axis is eased with u*u*(3-2*u). Its derivative
        // vanishes at the shared boundary of the two lattice cells.
        template<bool transported=true> inline Contrast forward(const Origin& site,const V& ray)const{
            auto blend=[](F a,F b,F u){
                if constexpr(transported)return lerpF(a,b,u);
                else return mix(a,b,u);
            };
            F x=site.x,y=site.y,z=site.z;
            F x00=blend(a,b,x),x10=blend(c,d,x),x01=blend(e,f,x),x11=blend(g,h,x);
            F y0=blend(x00,x10,y),y1=blend(x01,x11,y);
            F sx=blend(blend(b-a,d-c,y),blend(f-e,h-g,y),z);
            F sy=blend(x10-x00,x11-x01,z),sz=y1-y0;
            V shape=site.raw*(V(1)-site.raw);
            F slope=dot(V(sx,sy,sz),shape*ray);
            return {blend(y0,y1,z)*0x1p-31f,slope*(6.f*0x1p-31f)};
        }
        __attribute__((always_inline)) inline F sample(const Origin& site)const{
            F x=site.x,y=site.y;
            return lerpF(lerpF(lerpF(a,b,x),lerpF(c,d,x),y),lerpF(lerpF(e,f,x),lerpF(g,h,x),y),site.z)*0x1p-31f;
        }
    };
    inline F normalization(float f)const{
        // Combine the two ratios before evaluating the inverse
        // standard deviation. The denominator is at least one.
        F scale=separation*(2.62f*f*f);
        return sqrtF((1.f+scale)/(1.f+(1.f-2.f*first*(1.f-first))*scale));
    }
    __attribute__((noinline)) Contrast profile(const V& at,float f,const V& ray)const{
        if(!valid){
            Origin q((at+a)*f);
            return Noise(q.sum).forward<false>(q,ray);
        }
        if(first>=1.f||first<=0.f){
            Origin q(Cell(at,f),first>=1.f?a:b);
            return Noise(q.sum).forward(q,ray);
        }
        F norm=normalization(f);
        Cell cell(at,f);
        Origin l(cell,a),r(cell,b);
        Contrast x=Noise(l.sum).forward(l,ray),y=Noise(r.sum).forward(r,ray);
        return {lerpF(y.density,x.density,first)*norm,lerpF(y.slope,x.slope,first)*norm};
    }
    inline F advect(const V& at,float f)const{return blendAt(at.x,at.y,at.z,f);}
    __attribute__((noinline)) F blendAt(F x,F y,F z,float f)const{
        V at(x,y,z);
        if(!valid)return noise((at+a)*f);
        Cell cell(at,f);
        if(first>=1.f||first<=0.f){
            Origin q(cell,first>=1.f?a:b);
            return Noise(q.sum).sample(q);
        }
        F norm=normalization(f);
        Origin l(cell,a),r(cell,b);
        Noise sample(l.sum);
        F p=sample.sample(l);
        // The two back trajectories often reach the same lattice
        // origins. Only the eight corner hashes coincide. Keep the
        // displaced fractional coordinates and both interpolations.
#if defined(__AVX512F__)
        F q=_mm512_cmpneq_epi32_mask(l.sum,r.sum)?Noise(r.sum).sample(r):sample.sample(r);
#else
        F q=Noise(r.sum).sample(r);
#endif
        return lerpF(q,p,first)*norm;
    }
};
} // namespace maritime
