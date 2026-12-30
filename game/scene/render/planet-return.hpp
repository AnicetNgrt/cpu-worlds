// Incoming world light on Pelagos. The frame carries light above the air.
// Every receiver applies its own parallax, horizon and weather. Neither the
// eye position nor its latitude is a source of light.
struct SkyWorlds {
    using Orbit=pelagic::Medium::Return;
    struct Emitter {
        // Position and three times the projected source covariance, in Mm.
        Vec center{},flux{},diagonal{},cross{};
        bool present=false;
    };
    Emitter sources[2];
    double time{};
    float phase{};
    uint64_t stamp{};
};
inline thread_local const SkyWorlds* worldLight=nullptr;
inline bool planetReach(){
    static const bool enabled=[](){
        const char* s="1";
        return s&&s[0]=='1'&&!s[1];
    }();
    return enabled;
}

// Keep the diffuse and directional night components in proportion.
// Both see the same transfer before the receiver's slope, local horizon,
// surface colour or crown. The solar beams and lamps are independent.
struct NightBudget {
    // Estimate how much of a stand the unaided eye resolves. For a
    // tangent surface at clearance h its support R subtends R*cos(a)/h.
    // Over the projected lower hemisphere the density of u=cos(a)
    // is 2*u, and its mean square is 1/2. This ambient measurement is
    // independent of telescope, gaze, output raster and strip layout.
    static inline thread_local float resolved=0.f;
    template<class Frame> static float weight(const Frame& f){
        constexpr double reference=540./.55;
        const double span=double(Shell::radius)*reference/std::max(.01,double(f.clearance));
        const double area=.5*span*span;
        if(area<=1.)return 0.f;
        if(area>=64.)return 1.f;
        const double t=std::log2(area)*(1./6.);
        return float(t*t*(3.-2.*t));
    }
    template<class Frame> static void meter(const Frame& f){
        if(active())resolved=weight(f);
    }
    static bool active(){
        return planetReach()&&landEnabled()&&seePlanets()&&ephemeris::enabled()&&
               ephemeris::compact()&&ephemeris::travelling()&&ephemeris::body()==0;
    }
    static F dark(V n){
        // Evaluate both stars at the receiver. Smooth through twilight.
        return smooth(.012f,-.104f,hi(dot(n,key()),dot(n,sunlight())));
    }
    // Retain 14% of reflected light on unresolved land. Equally
    // bright slopes keep their contrast even under a strong planet.
    static float transmission(){return .14f+.86f*resolved;}
    static V glow(V n){
        const V base(.00021f,.00032f,.00057f);
        return active()?base*mix(F(1),F(transmission()),dark(n)):base;
    }
    static F share(V,F darkness){
        return mix(F(resolved),F(transmission()),darkness);
    }
};

// Receiver-space weather. The grid belongs to the surface, and the same
// column serves adjacent leaves, bare ground and distant land. The height
// of the receiving point chooses two successive pressure surfaces.
struct PlanetCover {
    using Map=pelagic::Eclipse;
    using Air=pelagic::Medium;
    static constexpr int side=Map::side, count=Map::count;
    struct Column {
        uint64_t stamp;
        uint32_t last;
        int x,y,level;
        alignas(64) float trans[count*(Air::cells+1)];
        __attribute__((noinline)) void build(const SkyWorlds& sky,V emitter,float radius){
            const float pitch=Map::support[level];
            constexpr int width=sizeof(F)/sizeof(float);
            Air air{10.f,sky.phase,sky.time,V(0),key()};
            for(int q=0;q<count;q+=width){
                F i,j;
                for(int s=0;s<width;++s){
                    i.v[s]=float(x*(side-1)+(q+s)%side);
                    j.v[s]=float(y*(side-1)+(q+s)/side);
                }
                V n=Map::normal(i*(pitch/Map::chartRadius),j*(pitch/Map::chartRadius));
                V site=n*(10.f+Air::shell[0]);
                V line=emitter-site;
                F inv=1.f/len(line);
                V aim=line*inv;
                F mu=dot(aim,n),span=radius*inv;
                // Incline the path to the visible portion at a partly
                // risen source. The direct flux carries the clipped area.
                F rise=lo(F(1),hi(mu,.5f*hi(0.f,mu+span)));
                V beam=norm(sel(mu<-.99f,n,aim+n*(rise-mu)));
                F cosine=dot(site,beam);
                auto path=[&](float h){
                    return sqrtF(hi(0.f,sq(cosine)+
                        (h-Air::shell[0])*(20.f+h+Air::shell[0])))-cosine;
                };
                auto motion=air.motion(norm(site+beam*path(.016f)));
                F last=path(Air::shell[Air::cells]),incoming=1;
                auto put=[&](int k){std::memcpy(trans+k*count+q,&incoming,sizeof(F));};
                put(Air::cells);
                for(int k=Air::cells-1;k>=0;k--){
                    F next=path(Air::shell[k]);
                    F ds=last-next,mid=.5f*(last+next);
                    V pos=site+beam*mid;
                    F footprint=hi(F(.586f*pitch),span*mid);
                    auto cell=air.parcel<false,true>(pos,len(pos)-10.f,footprint,ds,motion);
                    incoming=incoming*sq(sq(transmit(.25f*ds*cell.sigma)));
                    put(k);
                    last=next;
                }
            }
        }
        inline F at(F index)const{
#ifdef __AVX512F__
            return F(_mm512_i32gather_ps(toI(index),trans,4));
#else
            return F(_mm512_i32gather_ps(trans,toI(index),4));
#endif
        }
        inline F read(F u,F v,F layer)const{
            F i=lo(2,hi(floorF(u),0)),j=lo(2,hi(floorF(v),0));
            F k=lo(Air::cells-1,hi(floorF(layer),0));
            F start=i+side*j+count*k;
            F a=sat(u-i),b=sat(v-j);
            auto slice=[&](F p){
                return mix(mix(at(p),at(p+1),a),mix(at(p+side),at(p+side+1),a),b);
            };
            return mix(slice(start),slice(start+count),sat(layer-k));
        }
    };
    F x,y,z,scale;
    void address(V n,F h,F footprint){
        F inv=1.f/hi(.01f,absF(n.x)+absF(n.y)+absF(n.z));
        F u=n.x*inv,v=n.z*inv;
        x=sel(n.y<0,signCopy(1.f-absF(v),u),u)*Map::chartRadius;
        y=sel(n.y<0,signCopy(1.f-absF(u),v),v)*Map::chartRadius;
        z=boundary::shell(h);
        scale=footprint*12.e-6f;
    }
    template<class M> F lookup(const SkyWorlds& sky,int id,V emitter,float radius,int level,M valid)const{
        // Keep different sources in disjoint sets. A shared direct-mapped
        // bucket can evict the same two atmospheric columns every packet.
        constexpr int bins=32,ways=4;
        struct Cache {
            Column sets[5][bins][ways];
            uint32_t tick;
        };
        static thread_local std::unique_ptr<Cache> columns;
        if(!columns)columns=std::make_unique<Cache>();
        float pitch=Map::support[level];
        F i=hi(-1.e6f,lo(x*(1.f/pitch),1.e6f)),j=hi(-1.e6f,lo(y*(1.f/pitch),1.e6f));
        F a=floorF(i*(1.f/3)),b=floorF(j*(1.f/3));
        F u=i-a*3.f,v=j-b*3.f;
        auto bits=[](M flag){
#ifdef __AVX512F__
            return unsigned(flag);
#else
            return unsigned(_mm512_movemask_ps(flag.v));
#endif
        };
        F result=1;
        for(unsigned left=bits(valid);left;){
            auto lane=__builtin_ctz(left);
            int p=int(a.v[lane]),q=int(b.v[lane]);
            uint32_t hash=uint32_t(p)*0x792dc847u+uint32_t(q)*0x16e9d54du+
                          uint32_t(level)*0xcabf0177u;
            auto& set=columns->sets[id][(hash^(hash>>16))&(bins-1)];
            uint32_t now=++columns->tick;
            Column* choice=set;
            bool matched=false;
            for(auto& slot:set){
                if(slot.stamp==sky.stamp&&slot.x==p&&slot.y==q&&slot.level==level){
                    choice=&slot;matched=true;break;
                }
                if(!slot.stamp){choice=&slot;break;}
                if(now-slot.last>now-choice->last)choice=&slot;
            }
            auto& cell=*choice;
            cell.last=now;
            if(!matched){
                cell.stamp=sky.stamp;cell.x=p;cell.y=q;cell.level=level;
                cell.build(sky,emitter,radius);
            }
            auto chosen=(absF(a-float(p))<.5f)&(absF(b-float(q))<.5f);
            result=sel(chosen,cell.read(u,v,z),result);
            left=(left&(left-1))&~bits(chosen);
        }
        return result;
    }
    F visibility(const SkyWorlds& sky,int id,V emitter,float radius,F weight)const{
        // Startup renders precede C0. Never populate a cloud column
        // using missing endpoints, including before first installation.
        const auto& field=atmosphere::fields[0];
        constexpr size_t needed=atmosphere::sea.size();
        if(!field.valid()||field.current.size()<needed||
           (sky.phase<1.f&&field.past.size()<needed))return F(1.f);
        F left=sel((weight>0.f)&(z<Air::cells),F(1),F(0)),sum=1.f-left;
        for(int i=3;i<Map::layers&&any(left>0);i++){
            F blend=i==Map::layers-1?F(1):smooth(3.211f,1.789f,scale*(1.f/Map::support[i]));
            F w=left*blend;
            if(any(w>0))sum=sum+lookup(sky,id,emitter,radius,i,w>0)*w;
            left=hi(0.f,left-w);
        }
        return sum;
    }
};

// Fold the giant and its ring together, keeping the moons independent
// of that direction. Retain the first moment for both sides of a leaf.
struct GroundBeam {
    V energy,axis;
    F variance;
    void reset(){energy=axis=V(0);variance=0.f;}
    void collect(V light,V ray,F width2){
        F y=light.x*.2126f+light.y*.7152f+light.z*.0722f;
        energy=energy+light;
        axis=axis+ray*y;
        variance=variance+y*width2;
    }
    void finish(V normal,V& up,F gain){
        F y=energy.x*.2126f+energy.y*.7152f+energy.z*.0722f;
        F inv=1.f/hi(1.e-14f,y);
        axis=axis*inv;
        variance=sat(variance*inv+1.5f*hi(0.f,1.f-dot(axis,axis)));
        energy=energy*gain;
        up=up+energy*sat(dot(normal,axis));
    }
    void project(V n,V up,F residual,V& even,V& odd)const{
        F mu=dot(axis,n);
        F width=sqrtF(hi(1.e-12f,residual+variance*sat(1.f-mu*mu)));
        // The clipped directions have already been integrated above the
        // local horizontal. Do not scatter them into the lower half-space
        // by fitting a symmetric cone wider than that visible interval.
        F t=dot(n,up);
        width=lo(width,hi(1.e-6f,absF(mu)+2.f*sqrtF(hi(0.f,1.f-t*t))));
        F a=absF(mu),clip=hi(0.f,width-a);
        even=even+energy*(.5f*a+.25f*clip*(clip/width));
        odd=odd+energy*(.5f*mu);
    }
};
struct GroundWorlds {
    GroundBeam disc[2];
    unsigned mask=0;
    void project(V n,V up,V& even,V& odd)const{
        F residual=sat(1.f-dot(n,n));
        for(unsigned bits=mask;bits;bits&=bits-1)
            disc[__builtin_ctz(bits)].project(n,up,residual,even,odd);
    }
    // A branch interpolates its local sky and its own position. Convert the
    // old frame's lobes only at that junction, before the time integration.
    void blend(const LandTransport* near,const F* sector,F t){
        for(int i=0;i<2;++i){
            int k=near?near->index[i]:-1;
            if(!(mask&(1u<<i))&&k<0)continue;
            auto& out=disc[i];
            if(!(mask&(1u<<i)))out.reset();
            V e(0),d=out.axis;
            F w=out.variance;
            if(k>=0){
                const auto& beam=near->returned[k];
                e=V(beam.hue)*sector[k];
                d=V(beam.axis);
                w=sat(1.5f*(1.f-dot(d,d)));
            }
            auto move=[&](auto a,auto b){return sel(t>.99999994f,b,mix(a,b,t));};
            out.energy=move(e,out.energy);
            out.axis=move(d,out.axis);
            out.variance=move(w,out.variance);
            mask|=1u<<i;
        }
    }
    __attribute__((noinline)) void apply(const SkyWorlds& sky,
                                         V n,F h,F footprint,V& up){
        using Orbit=SkyWorlds::Orbit;
        F darkness=NightBudget::dark(n);
        if(NightBudget::resolved==0.f&&!any(darkness>0.f))return;
        auto& current=Orbit::get(sky.time);
        V site=n*(10.f+h);
        F z=hi(0.f,h-.00779f);
        auto& gas=radiometry::solar<0>();
        disc[0].reset();
        disc[1].reset();
        PlanetCover weather;
        weather.address(n,h,footprint);
        auto admit=[&](int id,V position,float extent,V aim,F mu,F width,V incoming){
            int owner=id<2?0:1;
            if(!any((mu+width)>0.f))return;
            // Integrate an angular column over the visible part only.
            // Two Gauss ordinates capture the red limb. The sum is never
            // renormalised to a full disc when the horizon cuts the light.
            F low=hi(0.f,mu-width),high=hi(0.f,mu+width);
            F half=.5f*(high-low),middle=.5f*(high+low);
            F a=lo(1.f,middle-.5773502692f*half);
            F b=lo(1.f,middle+.5773502692f*half);
            V loRay=gas.light(z,a),hiRay=gas.light(z,b);
            V mean=(loRay+hiRay)*.5f;
            V clear=incoming*mean*(half/hi(1.e-7f,width));
            F wa=loRay.x+loRay.y+loRay.z,wb=hiRay.x+hiRay.y+hiRay.z;
            F elevation=(a*wa+b*wb)/hi(1.e-10f,wa+wb);
            // Move the incident ray toward the visible bright part.
            V corrected=norm(sel(half>0.f,aim+n*(elevation-mu),n));
            F cover=weather.visibility(sky,id,position,extent,half);
            disc[owner].collect(clear*cover,corrected,sq(half));
            mask|=1u<<owner;
        };
        for(const auto& lamp:sky.sources){
            if(!lamp.present)continue;
            V line=V(lamp.center)-site;
            F k=1.f/len(line);
            V aim=line*k;
            F mu=dot(n,aim);
            V m=n-aim*mu;
            V d(lamp.diagonal),c(lamp.cross);
            F variance=m.x*(m.x*d.x+m.y*c.x)+m.y*(m.y*d.y+m.z*c.y)+m.z*(m.z*d.z+m.x*c.z);
            F width=hi(.00001f,sqrtF(hi(0.f,variance))*k);
            float extent=std::sqrt(std::max(.0f,.5f*(lamp.diagonal.x+lamp.diagonal.y+lamp.diagonal.z)));
            admit(int(&lamp-sky.sources),V(lamp.center),extent,aim,mu,width,V(lamp.flux)*sq(k));
        }
        for(int index=1;index<4;++index){
            const auto& body=current.body[index];
            V line=body.center-site;
            F k=1.f/len(line),size=k*body.radius;
            V center=line*k;
            if(!any((dot(n,center)+size)>0.f))continue;
            F key=-dot(center,body.key),phase=Orbit::phase(key,size);
            V power=body.white*phase+body.orange*Orbit::phase(-dot(center,body.rim),size);
            F shift=.1875f*size*(1.f+key)/hi(.013f,phase);
            V aim=norm(center+(body.key+center*key)*shift);
            F mu=dot(aim,n),radius=hi(.00001f,.8660254f*size*sqrtF(sat(1.f-mu*mu)));
            F pass=1.f;
            for(unsigned bits=body.blockers;bits;bits&=bits-1){
                const auto& other=current.body[__builtin_ctz(bits)];
                V offset=other.center-site;
                F j=1.f/len(offset),r=other.radius*j;
                F separation=len(center-offset*j);
                F fraction=sq(sat(r/size))*ease(sat((r+size-separation)/(2.f*lo(r,size))));
                pass=pass*sel(j>k,1.f-fraction,F(1));
            }
            admit(1+index,body.center,body.radius,aim,mu,radius,power*(sq(k)*pass));
        }
        F gain=NightBudget::share(disc[0].energy+disc[1].energy,darkness);
        for(unsigned bits=mask;bits;bits&=bits-1){
            // A terrain hit already contributes its own slope, summit
            // opening and crown closure. The observer's Palisade would
            // darken another place or a whole distant valley a second time.
            auto& field=disc[__builtin_ctz(bits)];
            field.finish(n,up,gain);
        }
    }
};
