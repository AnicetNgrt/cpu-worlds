#pragma once
// Included inside peri after the C0 parcel transport functions. The
// solver supplies geographic control-volume means. Ray coordinates
// stay in planet-centred Mm, including both endpoints of a time slice.
namespace nimbus {
inline bool synopticWind(){return bool(synoptic::circulation);}
inline bool water(){return bool(synoptic::hydrometeors);}
template<bool vertical=false> inline F geographicAngle(F y,F x){
    F a=absF(y),b=vertical?x:absF(x);
    // In a partially covered SIMD packet a ray with no sphere interval
    // may carry an undefined direction. A later selection discards its
    // contribution, but texture addresses are evaluated for all lanes.
    // Finite slopes are already in [0,1]. sat maps unordered slopes to 0.
    F z=hi(lo(a,b)/hi(hi(a,b),1.e-16f),0);
    auto high=z>.41421356237f;
    F t=z;if(any(high))t=sel(high,(z-1)/(z+1),z);
    F w=sq(t);
    F r=t*(1-w*(.33333284f-w*(.19993551f-w*(.14123249f-w*(.09769435f-.044309f*w)))));
    r=sel(high,r+.7853981634f,r);
    r=sel(a>b,1.570796327f-r,r);
    if constexpr(!vertical)r=sel(x<0,3.141592654f-r,r);
    return sel(y<0,-r,r);
}
inline met::Column::UV map(F x,F y,F z){
    F planar=sqrtF(sq(x)+sq(z));
    return {frac(.5f+geographicAngle(x,z)*.15915494309f),
           sat(.5f+geographicAngle<true>(y,planar)*.31830988618f)};
}
inline met::Column::UV uv(V n){return map(n.x,n.y,n.z);}
struct Chart {
    F cell,u,v;
    explicit Chart(met::Column::UV uv){
        // Bound both grid coordinates before forming any gather,
        // including inactive lanes of a partial receiver packet.
        F x=sat(uv.u)*640,y=sat(uv.v)*319;
        F i=lo(639,floorF(x)),j=lo(318,floorF(y));
        cell=i+641*j;u=x-i;v=y-j;
    }
    template<class Decoder>
    inline auto plane(const uint32_t* src,Decoder f)const{
        I i=toI(cell);
        int address=int(cell.v[0]);
        bool uniform=all(absF(cell-float(address))<.5f);
        auto at=[&](int p){return f(uniform?ivec(int(src[p+address])):met::word(src+p,i));};
        auto line=[&](int p){return at(p).blend(at(p+1),u);};
        return line(0).blend(line(641),v);
    }
};
struct Tetrad {
    F a,b,c,d;
    inline Tetrad blend(Tetrad y,F t)const{
        return {mix(a,y.a,t),mix(b,y.b,t),mix(c,y.c,t),mix(d,y.d,t)};
    }
};
// Four adjacent nodes on each of four pressure rows enclose nine cells.
// Decode these sixteen values once when the entire packet fits. Preserve
// both nonlinear mass decodes and spatial interpolation order exactly.
template<class Decode> inline Tetrad dryPlane(const Chart& site,int body,
                                              const uint32_t* src,Decode f){
#if defined(__AVX512F__)
    if(body==3||body==4){
        int m=int(site.cell.v[7]);
        int y=std::max(0,std::min(316,m/641-1));
        int x=std::max(0,std::min(637,m%641-1));
        int base=y*641+x;
        I offset=_mm512_sub_epi32(toI(site.cell),ivec(base));
        I row=_mm512_srli_epi32(offset,9);
        I col=_mm512_sub_epi32(offset,muli(row,641));
        if(!(_mm512_cmpgt_epu32_mask(row,ivec(2))|_mm512_cmpgt_epu32_mask(col,ivec(2)))){
            auto line=[&](int k){
                return _mm_loadu_si128(reinterpret_cast<const __m128i*>(src+base+641*k));
            };
            I tile=_mm512_castsi128_si512(line(0));
            tile=_mm512_inserti32x4(tile,line(1),1);
            tile=_mm512_inserti32x4(tile,line(2),2);
            tile=_mm512_inserti32x4(tile,line(3),3);
            auto packet=f(tile);
            I start=addi(col,_mm512_slli_epi32(row,2));
            auto at=[&](int k){
                I index=addi(start,ivec(k));
                auto take=[&](F v){return F(_mm512_permutexvar_ps(index,v.v));};
                return Tetrad{take(packet.a),take(packet.b),take(packet.c),take(packet.d)};
            };
            return at(0).blend(at(1),site.u).blend(at(4).blend(at(5),site.u),site.v);
        }
    }
#endif
    return site.plane(src,f);
}
inline F mass(F q){F a=.63f*q/hi(1.f,255.f-q);return a*a;}
inline Tetrad unpack(I x){
    return {toF(x&ivec(255)),toF(shr(x,8)&ivec(255)),toF(shr(x,16)&ivec(255)),toF(shr(x,24))};
}
inline Tetrad depositAt(const Chart& site,double t,unsigned level){
    auto& field=synoptic::hydrometeors;
    auto sample=[&](const synoptic::Field& source){
        return site.plane(source.plane(level),[](I word){
            Tetrad q=unpack(word);
            return Tetrad{mass(q.a),mass(q.b),mass(q.c)*6.1f*3.6f,mass(q.d)*1.26f*3.6f};
        });
    };
    float weight=float(field.weight(t));
    Tetrad latest=sample(field.current);
    return weight<1?sample(field.past).blend(latest,weight):latest;
}
inline Tetrad state(int body,met::Column::UV p,double t);
// Rain and snow in mm an hour (c, d) at the ground, or at one of the heights of sunshower::Fallout.
inline Tetrad deposit(V n,double t,unsigned level=0){
    Tetrad q=depositAt(Chart(uv(n)),t,level);
    if(nearsky::there()){                                      // it falls from the clouds one sees; colder than 1 degree it is snow
        constexpr float high[8]={200.f,1060.f,2055.f,3400.f,5190.f,7545.f,10640.f,14800.f};const float h=high[std::min(level,7u)];
        const F all=nearsky::falls(n,F(.00779f+h*1.e-6f),t),warm=synopticWind()?smooth(0.f,2.f,state(0,uv(n),t).d-(level?h*.0065f:0.f)):F(1);
        q.c=all*warm;q.d=all*(1.f-warm);
    }
    return q;
}
inline Tetrad sampleEdge(const Chart& site,const synoptic::Field& source,int k,int plane){
    auto src=source.edges.data()+k+plane*synoptic::cells;
    auto edge=[&](const synoptic::Field::FrontEdge& p){
        return Tetrad{F(p.a)+site.u*p.da,F(p.b)+site.u*p.db,
                      F(p.c)+site.u*p.dc,F(p.d)+site.u*p.dd};
    };
    return edge(src[0]).blend(edge(src[641]),site.v);
}
inline Tetrad state(int body,met::Column::UV p,double t){
    auto& field=synoptic::circulation;
    Chart site(p);
    auto sample=[&](const synoptic::Field& source){
        auto src=source.plane(body==0?0:body==3?2:4);
        int k=int(site.cell.v[0]);
        if(all(absF(site.cell-F(k))<.5f)){
            if(body==0&&!source.edges.empty())return sampleEdge(site,source,k,0);
            auto line=[&](int i){
                unsigned a=src[k+i],b=src[k+i+1];
                auto val=[&](int shift){
                    int q=int((a>>shift)&255u),d=int((b>>shift)&255u)-q;
                    return F(q)+F(d)*site.u;
                };
                return Tetrad{val(0),val(8),val(16),val(24)};
            };
            return line(0).blend(line(641),site.v);
        }
        return dryPlane(site,body,src,unpack);
    };
    float weight=float(field.weight(t));
    Tetrad a=sample(field.current);
    if(weight<1)a=sample(field.past).blend(a,weight);
    return {a.a-128,a.b-128,(a.c-127.5f)*(1.f/(255.f*.866f)),(a.d-127.5f)*(1.f/(255.f*.00916f))};
}
inline void gust(Vec n,double time,airflow::Gust& f){
    if(!synopticWind())return;
    Tetrad synoptic=state(0,uv(V(n)),time);
    // Upper atmosphere contribution to the frictional boundary layer.
    // The local C0 velocity anomaly remains present in each phase.
    f.u=.59f*f.u+.41f*synoptic.a.v[0];
    f.v=.59f*f.v+.41f*synoptic.b.v[0];
}
// The nonlinear mass curve has exactly 256 legal inputs at a
// lattice node. Evaluate it before, never after, spatial averaging.
struct Drops {
    float q[256]{};
    constexpr Drops(){
        for(int i=0;i<256;i++){
            float a=.63f*float(i)/(i==255?1.f:float(255-i));
            q[i]=a*a;
        }
    }
};
constexpr Drops droplets{};
inline Tetrad vapor(int body,const Chart& site,double t){
    auto& field=synoptic::circulation;
    unsigned row=body==0?1:body==3?2:3;
    const unsigned limit=(row+1)*synoptic::cells;
    float first=site.cell.v[0];
    bool same=all(absF(site.cell-F(first))<.5f);
    int k=int(first);
    float weight=float(field.weight(t));
    if(same&&field.current.edges.size()>=limit&&(weight>=1||field.past.edges.size()>=limit)){
        auto a=sampleEdge(site,field.current,k,row);
        if(weight<1)a=sampleEdge(site,field.past,k,row).blend(a,weight);
        return {a.a*(1.f/(255.f*.684f)),(a.b-127.5f)*(1.f/(255.f*.143f)),a.c,a.d};
    }
    auto sample=[&](const synoptic::Field& source){
        auto src=source.plane(body==0?1:body==3?3:5);
        if(same){
            if(source.edges.size()>=limit)return sampleEdge(site,source,k,row);
            auto node=[&](int i){
                unsigned a=src[k+i];
                return Tetrad{F(a&255u),F((a>>8)&255u),F(droplets.q[(a>>16)&255u]),F(droplets.q[a>>24])};
            };
            auto line=[&](int i){return node(i).blend(node(i+1),site.u);};
            return line(0).blend(line(641),site.v);
        }
        return dryPlane(site,body,src,[](I word){
            Tetrad q=unpack(word);
            return Tetrad{q.a,q.b,mass(q.c),mass(q.d)};
        });
    };
    Tetrad a=sample(field.current);
    if(weight<1)a=sample(field.past).blend(a,weight);
    return {a.a*(1.f/(255.f*.684f)),(a.b-127.5f)*(1.f/(255.f*.143f)),a.c,a.d};
}
inline Tetrad vapor(int body,met::Column::UV p,double t){return vapor(body,Chart(p),t);}
// Recover both physical endpoints at the material site. The absolute S3
// clock also drives Passage, including on a replayed or overdue shutter.
inline bool hasFronts(){
    const auto& f=synoptic::circulation;
    return f&&!f.current.folded.empty()&&(!f.hasPrevious()||!f.past.folded.empty());
}
inline Tetrad fronts(met::Column::UV uv,double t){
    const auto& f=synoptic::circulation;
    Chart site(uv);
    auto read=[&](const synoptic::Field& source){
        auto loHi=[](I d){return Tetrad{toF(d&ivec(65535)),toF(shr(d,16)),0,0};};
        auto q=site.plane(source.displacement.data(),loHi);
        auto m=site.plane(source.folded.data(),loHi);
        return Tetrad{q.a,q.b,m.a,m.b};
    };
    float k=float(f.weight(t));
    auto a=read(f.current);
    if(k<1.f&&f.hasPrevious())a=read(f.past).blend(a,k);
    return {a.a*(1.f/4096.f)-8.f,a.b*(1.f/4096.f)-8.f,
            a.c*(1.f/32768.f)-1.f,a.d*(1.f/32768.f)-1.f};
}
struct Optics {
    F density,overhead;
    inline Optics blend(Optics b,F t)const{
        return {mix(density,b.density,t),mix(overhead,b.overhead,t)};
    }
};
// Shared across every observer and tile during a worker command.
// In a quadratic interval the sum of absolute Lagrange weights is
// at most 5/4. The two large modes therefore have magnitude at most
// 5*sqrt(2)/4. Substitution in Medium::parcel bounds the vertical lift
// by 7.97 km and horizontal pressure displacement by 90.3 km.
// Add 20 km either side of the midpoint. With a cylindrical radius
// above 6 Mm this spans at most two chart cells along either axis.
// The original lookup remains authoritative at a pole or a longer arc.
struct Horizon {
    static constexpr int count=synoptic::cells;
    static constexpr unsigned w=synoptic::width,h=synoptic::height,stride=synoptic::pitch;
    static inline uint32_t roof[count];
    // One resident word per angular cell. Low bits are the exact
    // maximum height in metres. High bits enclose the monotone S3
    // pressure forcing over the current spatial and temporal cell.
    static inline bool hasMoisture=false;
    static inline F moistureMaximum(const Chart& q){
        if(!hasMoisture||revision!=synoptic::revision())return .4441f;
        const int address=int(q.cell.v[0]);
        bool uniform=all(absF(q.cell-F(address))<.5f);
        I code=uniform?ivec(int(roof[address])):met::word(roof,toI(q.cell));
        return toF(shr(code,16))*(1.f/65536.f);
    }
    static inline unsigned revision=~0u;
    static inline void begin(){
        auto& weather=synoptic::hydrometeors;
        if(!weather || revision==synoptic::revision())return;
        auto& a=weather.current.ceiling;
        auto& b=weather.hasPrevious()?weather.past.ceiling:a;
        auto cap=[](uint32_t t){
            unsigned cloud=t&65535u,rain=t>>16;
            return std::max(cloud?std::min(25621u,cloud)+8100u:0u,std::min(25000u,rain));
        };
        // Dilate across longitude in a padded row. The two cells past
        // each end wrap explicitly, including the first longitude.
        // The intermediate maximum fits in 16 bits because even a
        // saturated thermal reaches at most 25,621 + 8,100 metres.
        // Finish the horizontal pass before consuming adjacent rows.
        auto& pattern=synoptic::circulation;
        hasMoisture=bool(pattern);
        const auto* recent=hasMoisture?pattern.current.plane(1):nullptr;
        const auto* older=hasMoisture&&pattern.hasPrevious()?pattern.past.plane(1):recent;
        // Each physical component is a monotone function of its byte
        // code. Every bilinear and temporal weight is nonnegative.
        // Bound each component over all eight source corners, then
        // evaluate the monotone forcing curve once per angular cell.
        constexpr int lanes=sizeof(F)/sizeof(float);
        static_assert(w%lanes==0);
        auto maximum=[](I a,I b){
#ifdef __AVX512F__
            return _mm512_max_epu8(a,b);
#else
            return _mm256_max_epu8(a,b);
#endif
        };
        auto load=[](const uint32_t* p){
            I t;std::memcpy(&t,p,sizeof(t));return t;
        };
        auto temp=std::unique_ptr<uint16_t[]>(new uint16_t[w*h]);
        #ifdef _OPENMP
        #pragma omp parallel
        #endif
        {
            #ifdef _OPENMP
            #pragma omp for schedule(static)
            #endif
            for(unsigned y=0;y<h;y++){
                alignas(64) uint32_t row[w+4];
                auto p=y*stride;
                #ifdef _OPENMP
                #pragma omp simd
                #endif
                for(unsigned x=0;x<w;x++)row[x+2]=std::max(cap(a[p+x]),cap(b[p+x]));
                roof[p+w]=std::max(cap(a[p+w]),cap(b[p+w]));
                row[0]=row[w];row[1]=row[w+1];row[w+2]=row[2];row[w+3]=row[3];
                auto* out=temp.get()+y*w;
                #ifdef _OPENMP
                #pragma omp simd
                #endif
                for(unsigned x=0;x<w;x++)
                    out[x]=std::max(std::max(row[x],row[x+1]),
                        std::max(row[x+2],std::max(row[x+3],row[x+4])));
            }
            #ifdef _OPENMP
            #pragma omp for schedule(static)
            #endif
            for(int y=0;y<int(h);y++){
                auto at=[&](int i){return temp.get()+std::clamp(y+i,0,int(h-1))*w;};
                auto p=at(-2),q=at(-1),r=at(0),s=at(1),t=at(2);
                #ifdef _OPENMP
                #pragma omp simd
                #endif
                for(unsigned x=0;x<w;x++)
                    roof[y*stride+x]=std::max(std::max(p[x],q[x]),
                        std::max(r[x],std::max(s[x],t[x])));
                if(hasMoisture&&y+1<int(h))for(int x=0;x<int(w);x+=lanes){
                    int i=y*stride+x;
                    auto cell=[&](const uint32_t* p){
                        I a=maximum(load(p),load(p+1));
                        I b=maximum(load(p+stride),load(p+stride+1));
                        return maximum(a,b);
                    };
                    auto top=unpack(maximum(cell(recent+i),cell(older+i)));
                    F wet=smooth(.39f,1.02f,top.a*(1.f/(255.f*.684f)));
                    F cloud=smooth(.009f,.527f,mass(top.c)+mass(top.d));
                    F ascent=smooth(-.03f,.42f,(top.b-127.5f)*(1.f/(255.f*.143f)));
                    F force=.121f*wet+.176f*cloud+.147f*ascent+.0004f;
                    // Round outward to the next 1/65536 unit. The forcing
                    // lies in [0,.4444], leaving ample headroom in the high word.
                    I code=addi(toI(force*65536.f),ivec(1));
                    I low=load(roof+i);
#ifdef __AVX512F__
                    I packed=low|_mm512_slli_epi32(code,16);
#else
                    I packed=low|_mm256_slli_epi32(code,16);
#endif
                    std::memcpy(roof+i,&packed,sizeof(packed));
                }
            }
        }
        revision=synoptic::revision();
    }
    static inline F maximum(V p,F length){
        if(revision!=synoptic::revision())return .05f;
        auto use=(length<.040f)&(sq(p.x)+sq(p.z)>36.f);
        if(!any(use))return .05f;
        Chart point(uv(p));
        F limit=toF(met::word(roof,toI(point.cell))&ivec(65535))*1.e-6f;
        return sel(use,limit,F(.05f));
    }
};
struct Stack {
    static constexpr int plane=synoptic::cells;
    const uint32_t *fresh=nullptr,*prior=nullptr;
    float phase=1.f;
    explicit Stack(double seconds){
        const auto& data=synoptic::hydrometeors;
        if(!data)return;
        phase=float(data.weight(seconds));
        fresh=data.current.beam.data();
        if(phase<1.f)prior=data.past.beam.data();
    }
    struct Bounds{F cloud,fallout;};
    inline Bounds bounds(const Chart& q)const{
        auto& weather=synoptic::hydrometeors;
        int cell=int(q.cell.v[0]);
        bool uniform=all(absF(q.cell-F(cell))<.5f);
        auto at=[&](const synoptic::Field& source){
            I t=uniform?ivec(int(source.ceiling[cell])):met::word(source.ceiling.data(),toI(q.cell));
            return Bounds{toF(t&ivec(65535)),toF(shr(t,16))};
        };
        auto b=at(weather.current);
        if(prior){
            auto a=at(weather.past);
            b.cloud=hi(b.cloud,a.cloud);
            b.fallout=hi(b.fallout,a.fallout);
        }
        return {b.cloud*.000001f,b.fallout*.000001f};
    }
    static inline F altitude(F height){
        // Midpoints of consecutive pairs of mass-conserving S4 cells.
        F h=height-.00779f;
        return sat((h-.000320f)*(1.f/.000740f))+sat((h-.001060f)*(1.f/.000995f))
              +sat((h-.002055f)*(1.f/.001345f))+sat((h-.003400f)*(1.f/.001790f))
              +sat((h-.005190f)*(1.f/.002355f))+sat((h-.007545f)*(1.f/.003095f))
              +sat((h-.010640f)*(1.f/.004160f));
    }
    template<bool uniform,bool rain=false> inline Optics at(const Chart& q,F z,int slot,I index)const{
        auto eval=[&](const uint32_t* source){
#ifdef __AVX512F__
            if constexpr(uniform){
                // All rays read the same eight pressure nodes. Each adjacent
                // pair packs four 16-bit values into one 64-bit load, in the
                // order density, overhead, density, overhead on x86.
                const auto pair=[&](int i){
                    long long words;
                    std::memcpy(&words,source+slot+i,sizeof words);
                    return words;
                };
                const __m256i packed=_mm256_set_epi64x(
                    pair(plane+641),pair(plane),pair(641),pair(0));
                const __m512 v=_mm512_cvtepi32_ps(_mm512_cvtepu16_epi32(packed));
                // Interpolate across each pair with its exact integer
                // differences. Preserve both multiplies and adds per ray.
                const __m512 left=_mm512_permute_ps(v,_MM_SHUFFLE(1,0,1,0));
                const __m512 rows=_mm512_mask_sub_ps(v,0xcccc,v,left);
                const auto line=[&](__m512 t){
                    const F density=_mm512_permute_ps(t,0x00);
                    const F overhead=_mm512_permute_ps(t,0x55);
                    const F dx=_mm512_permute_ps(t,0xaa);
                    const F dy=_mm512_permute_ps(t,0xff);
                    return Optics{density+dx*q.u,overhead+dy*q.u};
                };
                const auto a=line(_mm512_shuffle_f32x4(rows,rows,0x00));
                const auto b=line(_mm512_shuffle_f32x4(rows,rows,0x55));
                const auto c=line(_mm512_shuffle_f32x4(rows,rows,0xaa));
                const auto d=line(_mm512_shuffle_f32x4(rows,rows,0xff));
                return a.blend(b,q.v).blend(c.blend(d,q.v),z);
            }
#endif
            auto node=[&](int delta){
                const auto* p=source+delta;
                I value;
                if constexpr(uniform)value=ivec(int(p[slot]));
                else value=met::word(p,index);
                return Optics{toF(value&ivec(65535)),toF(shr(value,16))};
            };
            auto line=[&](int i){
                return node(i).blend(node(i+1),q.u);
            };
            auto face=[&](int i){return line(i).blend(line(i+641),q.v);};
            return face(0).blend(face(plane),z);
        };
        auto& weather=synoptic::hydrometeors;
        auto out=eval(rain?weather.current.fallout.data():fresh);
        if(prior)out=eval(rain?weather.past.fallout.data():prior).blend(out,phase);
        if constexpr(rain)return {out.density*(1.f/3.25f),out.overhead*(1.f/512.f)};
        return {out.density*(1.f/65535.f),out.overhead*(1.f/1800.f)};
    }
    template<bool rain=false> inline Optics query(met::Column::UV p,F height)const{
        return sample<rain>(Chart(p),height);
    }
#ifdef __AVX512F__
    template<bool rain>
    inline Optics adjacent(const Chart& q,F z,int slot,I cells,__mmask16 alternate)const{
        int second=_mm_cvtsi128_si32(_mm512_castsi512_si128(_mm512_maskz_compress_epi32(alternate,cells)));
        if(_mm512_mask_cmpneq_epi32_mask(alternate,cells,ivec(second)))
            return at<false,rain>(q,z,slot,cells);
        // Two sites occupy sixteen packed words. Load each physical
        // neighbor pair once and recover per-ray corner values by
        // lane selection. Coordinates and temporal weights stay live.
        const I choice=_mm512_maskz_set1_epi32(alternate,8);
        auto evaluate=[&](const uint32_t* source){
            auto fetch=[](const uint32_t* src){
                long long words;std::memcpy(&words,src,sizeof(words));return words;
            };
            auto* x=source+slot;
            auto* y=source+second;
            I packed=_mm512_set_epi64(fetch(y+plane+641),fetch(y+plane),fetch(y+641),fetch(y),
                                       fetch(x+plane+641),fetch(x+plane),fetch(x+641),fetch(x));
            F density=toF(packed&ivec(65535)),overhead=toF(shr(packed,16));
            auto node=[&](int i){
                I order=addi(choice,ivec(i));
                return Optics{F(_mm512_permutexvar_ps(order,density.v)),
                              F(_mm512_permutexvar_ps(order,overhead.v))};
            };
            auto line=[&](int i){return node(i).blend(node(i+1),q.u);};
            auto face=[&](int i){return line(i).blend(line(i+2),q.v);};
            return face(0).blend(face(4),z);
        };
        auto& weather=synoptic::hydrometeors;
        auto out=evaluate(rain?weather.current.fallout.data():fresh);
        if(prior)out=evaluate(rain?weather.past.fallout.data():prior).blend(out,phase);
        if constexpr(rain)return {out.density*(1.f/3.25f),out.overhead*(1.f/512.f)};
        return {out.density*(1.f/65535.f),out.overhead*(1.f/1800.f)};
    }
#endif
#ifndef __AVX512F__
    template<bool rain>
    inline Optics twoSites(const Chart& q,F z,int slot,I cells,unsigned hit)const{
        int lane=__builtin_ctz(hit);
        I broadcast=_mm256_permutevar8x32_epi32(cells,ivec(lane));
        int second=_mm_cvtsi128_si32(_mm256_castsi256_si128(broadcast));
        I right=_mm256_cmpeq_epi32(cells,broadcast);
        if(unsigned(_mm256_movemask_ps(_mm256_castsi256_ps(right)))!=hit)
            return at<false,rain>(q,z,slot,cells);
        // A narrow register holds two sites on one vertical plane.
        // Equal source addresses still have their own fractional weights.
        I site=right&ivec(4);
        auto evaluate=[&](const uint32_t* src){
            auto face=[&](const uint32_t* ptr){
                auto fetch=[&](int i){
                    long long words;std::memcpy(&words,ptr+i,sizeof(words));return words;
                };
                I packed=_mm256_set_epi64x(fetch(second+641),fetch(second),fetch(slot+641),fetch(slot));
                F density=toF(packed&ivec(65535)),overhead=toF(shr(packed,16));
                auto differences=[](F v){
                    auto left=_mm256_shuffle_ps(v.v,v.v,_MM_SHUFFLE(2,2,0,0));
                    return F(_mm256_blend_ps(v.v,_mm256_sub_ps(v.v,left),0xaa));
                };
                density=differences(density);overhead=differences(overhead);
                auto point=[&](int i){
                    I order=addi(site,ivec(i));
                    return Optics{F(_mm256_permutevar8x32_ps(density.v,order)),
                                  F(_mm256_permutevar8x32_ps(overhead.v,order))};
                };
                auto line=[&](int i){
                    auto a=point(i),b=point(i+1);
                    return Optics{a.density+b.density*q.u,a.overhead+b.overhead*q.u};
                };
                return line(0).blend(line(2),q.v);
            };
            return face(src).blend(face(src+plane),z);
        };
        auto& weather=synoptic::hydrometeors;
        auto out=evaluate(rain?weather.current.fallout.data():fresh);
        if(prior)out=evaluate(rain?weather.past.fallout.data():prior).blend(out,phase);
        if constexpr(rain)return {out.density*(1.f/3.25f),out.overhead*(1.f/512.f)};
        return {out.density*(1.f/65535.f),out.overhead*(1.f/1800.f)};
    }
#endif
    template<bool rain=false> inline Optics sample(const Chart& q,F height)const{
        F z=altitude(height),k=lo(6,floorF(z));
        F address=q.cell+k*plane;
        int cell=int(address.v[0]);
        I slot=toI(address);
#ifdef __AVX512F__
        auto other=_mm512_cmpneq_epi32_mask(slot,ivec(cell));
        if(!other)return at<true,rain>(q,z-k,cell,slot);
        return adjacent<rain>(q,z-k,cell,slot,other);
#else
        unsigned equal=_mm256_movemask_ps(_mm256_castsi256_ps(_mm256_cmpeq_epi32(slot,ivec(cell))));
        if(equal==255)return at<true,rain>(q,z-k,cell,slot);
        return twoSites<rain>(q,z-k,cell,slot,255u^equal);
#endif
    }
    // The total optical column ends at the lower interface.
    // Its upper-level weight is exactly zero for both time planes.
    inline F base(const Chart& q,int level=0)const{
        int k=int(q.cell.v[0]);
        bool uniform=all(absF(q.cell-F(k))<.5f);
        auto eval=[&](const uint32_t* src){
            auto node=[&](int i){
                if(uniform)return F(src[k+i]>>16);
                return toF(shr(met::word(src+i,toI(q.cell)),16));
            };
            auto line=[&](int i){return mix(node(i),node(i+1),q.u);};
            return mix(line(0),line(641),q.v);
        };
        F over=eval(fresh+level*plane);
        if(prior)over=mix(eval(prior+level*plane),over,phase);
        return over*(1.f/1800.f);
    }
    // A sub-column above an open surface or partially shielded cell.
    // The local Eclipse atlas supersedes this estimate in its footprint.
    static inline F direct(F depth,F mu){
        F path=depth/sqrtF(.064f+sq(hi(0,mu)));
        return 1.f/(1.f+path*(.57f+path*.279f));
    }
};

// Vesper and Glacia have atmospheric tracers on the common rotating
// mesh. Boundary layer flow transports particles and stretches fronts.
// Their vertical profiles respond to each world's own temperatures,
// ice/ash loading and buoyant sources in C0.
// The filtered pressure-scale velocity is only used to transport broad
// Pelagos cloud bands. Surface wind, water and temperature remain local.
inline Tetrad carrier(met::Column::UV p,double time){
    auto& field=synoptic::circulation;
    if(field.current.filtered.empty()||(field.hasPrevious()&&field.past.filtered.empty()))
        return state(0,p,time);
    Chart site(p);
    float first=site.cell.v[0];
    bool same=all(absF(site.cell-first)<.5f);
    auto current=[&](const synoptic::Field::WindEdge* src,int k){
        auto line=[&](int i){
            auto& e=src[i+k];
            return Tetrad{e.x+site.u*e.dx,e.y+site.u*e.dy,0,0};
        };
        return line(0).blend(line(641),site.v);
    };
    float last=site.cell.v[sizeof(F)/4-1];
    bool pair=!same&&all((absF(site.cell-first)<.5f)|(absF(site.cell-last)<.5f));
    auto read=[&](const synoptic::Field& source){
        auto src=source.windEdges.data();
        if(same&&!source.windEdges.empty())return current(src,int(first));
        if(pair&&!source.windEdges.empty()){
            auto a=current(src,int(first));
            auto b=current(src,int(last));
            auto use=absF(site.cell-first)<.5f;
            return Tetrad{sel(use,a.a,b.a),sel(use,a.b,b.b),0,0};
        }
        return site.plane(source.filtered.data(),[](I d){
            return Tetrad{toF(d&ivec(65535)),toF(shr(d,16)),0,0};
        });
    };
    float weight=float(field.weight(time));
    auto a=read(field.current);
    if(weight<1)a=read(field.past).blend(a,weight);
    return {a.a*(1.f/256.f)-128,a.b*(1.f/256.f)-128,0,0};
}
// An eddy traverses the resolved atmosphere between two material charts.
// Each chart is centred on its own simulation epoch. Renew a chart only
// at zero amplitude and zero slope. Offsets decorrelate successive charts
// so the sky never cycles back to its initial pattern. Velocities are m/s.
struct Passage {
    float left,right,weight;
    V a,b;
    static inline V anchor(int64_t index){
        auto component=[&](uint32_t key){
            uint32_t v=uint32_t(index)*0x9e3779b9u+key;
            v=(v^(v>>16))*0x7feb352du;
            v=(v^(v>>15))*0x846ca68bu;
            return float(int32_t(v^(v>>16)))*0x1p-30f;
        };
        return V(component(0x33c16941u),component(0x95afb65bu),component(0x474ad065u));
    }
    static double synopticTime(double t){
        const auto& f=synoptic::circulation;
        const double start=f.past.header.seconds,end=f.current.header.seconds;
        return start+(end-start)*f.weight(t);
    }
    static double localTime(double t,float tau){
        const auto& f=atmosphere::fields[0];
        if(!maritime::available())return 40.*t;
        const double end=f.current[atmosphere::boreal];
        const double start=f.past.size()>=atmosphere::maritime?f.past[atmosphere::boreal]:end;
        return (start+(end-start)*tau)*32.;
    }
    explicit Passage(double t):Passage(synopticTime(t),120.*synoptic::step){}
    Passage(double epoch,double span){
        double u=epoch/span;
        int64_t serial=int64_t(std::floor(u));
        a=anchor(serial);b=anchor(serial+1);
        u-=double(serial);
        left=float(u*span*1.e-6);
        right=float((u-1.)*span*1.e-6);
        weight=float(1.-u*u*(3.-2.*u));
    }
    inline maritime::Footprint trace(V wind)const{
        return maritime::Footprint(a-wind*left,b-wind*right,weight);
    }
    inline V velocity(int id,V n,double t)const{
        auto g=airflow::sample(id,n,t);
        V east=V(n.z,0,-n.x)*(1.f/sqrtF(.0000021f+sq(n.x)+sq(n.z)));
        return east*g.u+cross(n,east)*g.v+n*g.w;
    }
    inline maritime::Footprint gust(int id,V n,double t)const{
        return trace(velocity(id,n,t));
    }
};
struct Front {
    maritime::Footprint path;
    F core,shroud,through,ridge,moist;
};
inline Front front(int body,V pos,F height,double time,const Passage& passage){
    V n=norm(pos);
    auto point=uv(n);
    auto mean=state(body,point,time);
    V east=V(n.z,0,-n.x)*(1.f/sqrtF(.0000021f+sq(n.x)+sq(n.z)));
    V wind=east*mean.a+cross(n,east)*mean.b;
    auto chart=passage.trace(wind);
    F large=chart.advect(pos,5.73f);
    F small=chart.advect(pos+V(.948f*large,.306f*large,-.413f*large)*(1.f/18.29f),18.29f);
    V change=V(large+.26f*small,-.39f*large+.72f*small,.45f*large-.88f*small);
    auto parcel=vapor(body,uv(pos+change*.076f),time);
    F low=parcel.c,upper=parcel.d;
    F pool=low+upper;
    F growth=smooth(-.033f,.354f,parcel.b);
    F wet=smooth(.427f,.948f,parcel.a);
    F base=body==4?smooth(.012f,.312f,pool):smooth(.11f,1.31f,pool);
    F fraction=upper/hi(.016f,pool);
    F active=.38f*wet+.51f*base+.173f*growth;
    F core=sat((active-.116f)*1.09f);
    F lower=smooth(.04f,.32f,height)*smooth(.71f,.374f,height);
    F ceiling=smooth(.33f,.611f,height)*smooth(.993f,.807f,height);
    F shade=lower*(1.17f-.731f*fraction)+ceiling*(.54f+.994f*fraction);
    F shroud=mix(shade,F(1),growth*.72f);
    F depth=(body==4?1.93f:2.26f)*sat(1.34f*active-.416f)*(.23f+.77f*base);
    F through=depth*(1-smooth(.11f,.86f,height));
    F ridge=.63f*large+.42f*small;
    return {chart,core,shroud,through,ridge,wet};
}
inline Front front(int body,V pos,F height,double time){
    return front(body,pos,height,time,Passage(time));
}
} // namespace nimbus
