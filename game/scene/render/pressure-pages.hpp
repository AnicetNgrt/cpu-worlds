#pragma once
// Included inside peri::pelagic. All positions are in megametres.
// Each column contains only in-scattered pressure radiance, attenuation
// and its optical first moment. Opaque hits, illumination and the final
// sensor exposure are still evaluated on the actual receiver ray.
namespace pages {
constexpr int lanes=sizeof(F)/4;
constexpr float step=.66f,probe=.54f,span=.01495f;
constexpr float cell=.0001220703125f,refGrid=.0078125f;
struct Basis {
    V a,b,c;
    V reference,source;
    float pitch,cone;
    bool radial=false;
    static constexpr float blend=.18f;
    V direction(F x,F y){
        F u=x*pitch,v=y*pitch,r2=u*u+v*v;
        if(radial){
            F h=sqrtF(1.f+(1.f-2.f*blend)*r2);
            F z=(h-blend*(1.f-blend)*r2)/(1.f+sq(F(1.f-blend))*r2);
            return c*z+(a*u+b*v)*(blend+(1.f-blend)*z);
        }
        return (c*(1-.25f*r2)+a*u+b*v)*(1.f/(1.f+.25f*r2));
    }
    std::pair<F,F> uv(V d){
        F k=radial?(1.f/pitch)/hi(.001f,blend+(1.f-blend)*dot(d,c)):
                   (2.f/pitch)/hi(.001f,1.f+dot(d,c));
        return {dot(d,a)*k,dot(d,b)*k};
    }
};
inline __attribute__((noinline)) Flux ray(const Medium& air,V d,F pixel,F start,F finish,F center,F lower){
    Flux result{V(0),F(1),F(0)};
    air.column(d,hi(start,center+lower),finish,pixel,result.source,result.clear,result.moment);
    air.column(d,start,lo(finish,center-lower),pixel,result.source,result.clear,result.moment);
    return result;
}
struct Record {V source;F alpha,relative,valid;};
// Unlike a cumulative prefix, a separate transfer can be reprojected
// at its own pressure height. Accumulate all three in one march.
constexpr int band[]={0,4,7,11};
inline float layer(int k){return k==0?.00779f:Medium::shell[band[k]];}
inline float aim(int k){return .5f*(layer(k)+std::min(.02562f,layer(k+1)));}
inline void strata(Basis& map,Medium& air,F x,F y,Record* record){
    V d=map.direction(x,y);
    F mid=-dot(map.source,d);
    V w=map.source+d*mid;
    F impact=dot(w,w),ground=sqrtF(sq(10.00779f)-impact);
    auto valid=(mid>0)&(ground>.0001f);
    F start=hi(0,mid-sqrtF(sq(10.0316f)-impact)),end=sel(valid,mid-ground,start);
    Flux result{V(0),F(1),F(0)};
    Flux prefix[Medium::cells+1];
    F cone=map.cone*hi(.001f,dot(d,map.c));
    air.column<false,true>(d,start,end,cone,result.source,result.clear,result.moment,prefix);
    for(int k=0;k<3;k++){
        Flux p=k==0?result:prefix[band[k]];
        F alpha=1-p.clear;
        F u=mid-sqrtF(sq(10.f+layer(k+1))-impact);
        F v=mid-sqrtF(sq(10.f+layer(k))-impact);
        F relative=(p.moment-u*alpha)/hi(.00001f,v-u);
        record[k]={p.source,alpha,relative,sel(valid,F(1),F(0))};
    }
}
inline void read(Basis& map,Medium& air,F x,F y,Record* record){
    if(map.radial)return strata(map,air,x,y,record);
    V q=map.direction(x,y);
    F middle=-dot(map.reference,q);
    V z=map.reference+q*middle;
    F incidence=sq(10.f+span)-dot(z,z);
    F at=middle-sqrtF(incidence);
    V target=map.reference+q*at;
    V d=norm(target-map.source);
    F mid=-dot(map.source,d);
    V w=map.source+d*mid;
    F impact=dot(w,w),ground=sqrtF(sq(10.00779f)-impact);
    auto valid=(incidence>.00001f)&(middle>0)&(at>0)&(mid>0)&(ground>.0001f);
    F start=hi(0,mid-sqrtF(sq(10.0316f)-impact)),end=sel(valid,mid-ground,start);
    F cone=map.cone*(at/hi(.0001f,len(target-map.source)));
    Flux result{V(0),F(1),F(0)};
    Flux prefix[Medium::cells+1];
    air.column(d,start,end,cone,result.source,result.clear,result.moment,prefix);
    for(int k=0;k<4;k++){
        Flux p=k==0?result:prefix[k];
        F alpha=1-p.clear;
        F relative=(p.moment-start*alpha)/hi(.00001f,end-start);
        record[k]={p.source,alpha,relative,sel(valid,F(1),F(0))};
    }
}
constexpr int side=4096, square=4, across=side/square, count=side*side;
constexpr int phases=30;
constexpr unsigned busy=~0u;
constexpr float surface=.0002f,tolerance=.003f;
constexpr float frequency=2.f;

// A pressure footprint is set jointly by the projected sensor cone
// and the shortest surviving structures. Closer views need more
// frequent time samples to cover their larger angular parallax.
struct ApertureScale {
    float pitch,cone;
    double rate;
    static constexpr float bins=4.f;
    static ApertureScale at(const Camera& c,float clearance){
        const float angular=2.f*c.tanHalf/c.h;
        float shape=std::clamp((.000356f-angular*clearance)*(1.f/.000146f),0.f,1.f);
        shape=shape*shape*(3.f-2.f*shape);
        constexpr float narrow=1.4f;
        constexpr float floor=.00032f;
        float base=step+(narrow-step)*shape;
        float projected=(surface+(floor-surface)*shape)/clearance;
        return {std::sqrt(base*base*angular*angular+projected*projected),probe*angular,
                frequency+2.*std::round(shape*2.)*.5};
    }
};
// Endpoint identities belong to physical fields. A current field that
// becomes the previous field retains its identity only after verifying
// the exact archive transfer. Changing either interpoland retires it.
struct Endpoints {
    uint64_t past=0,current=0;
    uint32_t revision=0,sequence=0,seed=0;
    const uint32_t *from=nullptr,*to=nullptr;
    inline static uint64_t next=1;
    struct Blend {
        uint64_t a,b;
        double weight;
        bool operator==(const Blend& t)const{return a==t.a&&b==t.b&&weight==t.weight;}
    };
    void observe(const synoptic::Interval& f){
        auto& predecessor=f.past;
        auto& successor=f.current;
        if(current&&revision==f.revision&&to==successor.raw.data()&&from==predecessor.raw.data())return;
        const bool shared=current&&f.hasPrevious()&&f.revision==revision+1u&&to==predecessor.raw.data()&&
            seed==predecessor.header.seed&&sequence==predecessor.header.sequence;
        past=shared?current:next++;current=next++;
        revision=f.revision;sequence=successor.header.sequence;seed=successor.header.seed;
        from=predecessor.raw.data();to=successor.raw.data();
    }
    void observe(const atmosphere::Field& f){
        if(current&&revision==f.active&&to==f.current.data()&&from==f.past.data())return;
        const bool shared=current&&f.past.size()>=atmosphere::maritime&&revision!=f.active&&to==f.past.data()&&
            sequence==f.past[atmosphere::boreal];
        past=shared?current:next++;current=next++;
        revision=f.active;sequence=f.current[atmosphere::boreal];
        from=f.past.data();to=f.current.data();
    }
    Blend key(double t)const{
        if(t<=0)return {past,past,1.};
        if(t>=1)return {current,current,1.};
        return {past,current,t};
    }
};
struct Active {
    Endpoints::Blend local,wind,water;
    bool operator==(const Active& q)const{return local==q.local&&wind==q.wind&&water==q.water;}
};
inline Endpoints localField,windField,waterField;
inline void observe(){
    localField.observe(atmosphere::fields[0]);
    windField.observe(synoptic::circulation);
    waterField.observe(synoptic::hydrometeors);
}
inline Active key(double t,float tau){
    return {localField.key(tau),windField.key(synoptic::circulation.weight(t)),waterField.key(synoptic::hydrometeors.weight(t))};
}
// A short interpolation window keeps both physical samples only
// when they contribute. The weather endpoint is itself a sample that
// can be reused on either side of a regular archive exchange.
struct Interval {double a,b;float fraction;};
inline Interval sample(double t,double phase,double frequency,bool radial){
    double m=std::floor(t*frequency-phase);
    double a=(m+phase)/frequency,b=(m+1+phase)/frequency;
    // The local flow, synoptic wind and condensate can each hand off
    // independently. Include every physical boundary in both brackets.
    // The local clock arrives in binary32, the other clocks in binary64.
    auto edge=[&](double knot){
        if(knot<=t)a=std::max(a,knot);
        else b=std::min(b,knot);
    };
    auto insert=[&](const synoptic::Interval& h){
        if(h.hasPrevious()){edge(h.past.second);edge(h.current.second);}
    };
    insert(synoptic::circulation);
    insert(synoptic::hydrometeors);
    const auto& local=atmosphere::fields[0];
    if(local.inverse>0&&!local.past.empty()){
        edge(local.start);
        double estimate=double(local.start)+1./local.inverse;
        float end=float(estimate);
        bool match=end>local.start&&1.f/(end-local.start)==local.inverse&&local.preciseFraction(end)==1.f;
        edge(match?double(end):estimate);
    }
    constexpr float duty=.46f;
    double f=b>a?(t-a)/(b-a):0.;
    if(f<=(.5-.5*duty))return {a,a,0};
    if(f>=(.5+.5*duty))return {b,b,0};
    float fraction=std::clamp(float(.5+(f-.5)/duty),0.f,1.f);
    return {a,b,radial?fraction:fraction*fraction*(3.f-2.f*fraction)};
}
inline float localPhase(double t){
    return atmosphere::fields[0].preciseFraction(t);
}

struct Epoch {
    Active dependencies{};
    V source,light;
    double seconds;
    float tau;
    unsigned stamp=0;
    float weight=0;
};
// A body-centred cubic cover supplies fixed pressure observations for
// steep views. The two interleaved cubic lattices shorten the possible
// displacement at a cell corner. Magnification is quantized separately.
// World points, shutter clocks and optical support determine the stored
// values. Camera motion, roll and receiver geometry affect only lookup.
struct Chamber {
    V pole;
    float pitch,cone;
    double margin,scale,spacing;
    static Chamber at(const Camera& c){
        double x=c.nearEye[0],y=c.nearEye[1],z=c.nearEye[2];
        double clearance=std::sqrt(x*x+y*y+z*z)-10.015;
        constexpr float power=.0625f;
        double h=std::log2(std::max(.0001,clearance)*power);
        double spacing=std::exp2(std::round(h));
        double low=spacing/(power*std::sqrt(2.)),high=2.*low;
        double margin=std::min(clearance-low,high-clearance)/spacing;
        auto at=[&](double p){
            double t=p/spacing;
            margin=std::min(margin,.5-std::abs(std::round(t)-t));
            return float(std::round(t)*spacing);
        };
        double h0=0,h1=0;
        auto classify=[&](double v){
            double t=v/spacing;
            double f=std::abs(std::round(t)-t);
            h0+=f*f;h1+=(.5-f)*(.5-f);
        };
        classify(x);classify(y);classify(z);
        bool offset=h1<h0;
        margin=std::min(margin,std::abs(h0-h1)*.5773502691896258);
        double m=offset?.5*spacing:0;
        V pole=V(at(x-m),at(y-m),at(z-m))+V(float(m));
        float alt=std::max(.0001f,len(pole).v[0]-10.0316f);
        double aperture=2.*c.tanHalf/c.h;
        constexpr float levels=4.f;
        double level=std::log2(aperture)*levels;
        double scale=.5-std::abs(std::round(level)-level);
        float pitch=.75f*float(std::exp2(std::round(level)/levels));
        float cone=.5f*float(std::exp2(std::round(level)/levels));
        return {pole,std::sqrt(pitch*pitch+surface*surface/(alt*alt)),cone,margin,scale,spacing};
    }
    // Project the known shutter velocity onto the six axial faces and
    // eight diagonal faces of the chamber. A trajectory parallel to the
    // nearest face need not leave the pressure support through that face.
    double crossing(double x,double y,double z,Vec v,double clearance)const{
        double dx=x-pole.x.v[0],dy=y-pole.y.v[0],dz=z-pole.z.v[0];
        double result=1.e30;
        auto pair=[&](double gap,double speed){
            result=std::min(result,gap/std::max(1.e-12,std::abs(speed)*1.e-6));
        };
        pair(.5*spacing-std::abs(dx),v.x);
        pair(.5*spacing-std::abs(dy),v.y);
        pair(.5*spacing-std::abs(dz),v.z);
        for(double a:{-1.,1.})for(double b:{-1.,1.})
            pair(.75*spacing-std::abs(dx+a*dy+b*dz),v.x+a*v.y+b*v.z);
        const double low=spacing*16./std::sqrt(2.);
        double h=clearance+.0166;
        pair(std::min(h-low,2.*low-h),std::sqrt(double(v.x)*v.x+double(v.y)*v.y+double(v.z)*v.z));
        return std::max(0.,result);
    }
};
struct Chart {
    // A tangent needs a separate coordinate system. Its two radial
    // bands address the closest approach from below and above the sea.
    // Azimuth is periodic around the body. The sky band integrates
    // both arcs, with the far one weighted by the front transmission.
    struct Limb {
        static constexpr int width=32768,depth=128,group=16,base=64;
        static constexpr float tau=6.283185307179586f;
        struct Line {float c[5][group];};
        struct Buffer {
            alignas(64) unsigned generation[width/group*depth];
            alignas(64) Line rays[width/group*depth];
        };
        std::unique_ptr<Buffer> buffer;
        static constexpr float tauFloor=.00039f;
        int n=0;
        float delta=0;
        void bind(const Basis& map,bool flush){
            constexpr float angle=.65f,radial=.195f;
            float eye=len(map.reference).v[0],pitch=map.cone/pages::probe;
            float pivot=std::sqrt(std::max(.0001f,eye*eye-10.00779f*10.00779f));
            n=group*int(std::ceil((tau*10.00779f)/(pitch*angle*group*eye)));
            n=std::clamp(n,group,width);
            constexpr float cap=.00125f;
            delta=std::clamp(pivot*pitch*radial,tauFloor,cap);
            if(flush)std::memset(buffer->generation,0,sizeof buffer->generation);
        }
        __attribute__((noinline)) void issue(const Basis& pole,const Epoch& e,int k,int block,int row,unsigned old){
            unsigned* label=buffer->generation+k;
            do {
                if(old==busy){
                    __builtin_ia32_pause();
                    old=__atomic_load_n(label,__ATOMIC_ACQUIRE);
                }else if(__atomic_compare_exchange_n(label,&old,busy,false,__ATOMIC_ACQUIRE,__ATOMIC_ACQUIRE)){
                    Medium air{10.f,e.tau,e.seconds,e.source,e.light,nullptr};
                    constexpr float cone=.32f;
                    F width(pole.cone*(cone/pages::probe));
                    ephemeris::Scope local(0,e.seconds);
                    V inward=norm(e.source)*-1.f;
                    F radius=len(e.source);
                    float height=(row-base+(row<base?1:0))*delta;
                    F closest=F(10.00779f+height);
                    F sn=closest/radius,cs=sqrtF(1-sq(sn));
                    auto& line=buffer->rays[k];
                    for(int i=0;i<group;i+=lanes){
                        F x,y;
                        for(int j=0;j<lanes;j++){
                            float a=(block*group+i+j)*(tau/n);
                            x.v[j]=std::cos(a);y.v[j]=std::sin(a);
                        }
                        V q=pole.a*x+pole.b*y;
                        V east=norm(q-pole.c*(dot(q,inward)/dot(pole.c,inward)));
                        V d=norm(inward*cs+east*sn);
                        F mid=-dot(e.source,d);
                        V point=e.source+d*mid;
                        F impact=dot(point,point);
                        F half=sqrtF(sq(10.0316f)-impact);
                        F start=mid-half;
                        F cut=mid-sqrtF(sq(10.00779f)-impact);
                        Flux item{V(0),F(1),F(0)};
                        air.column(d,start,cut,width,item.source,item.clear,item.moment);
                        if(row>=base&&any(item.clear>.00012f)){
                            Flux far{V(0),F(1),F(0)};
                            air.column(d,mid,sel(item.clear>.00012f,mid+half,mid),width,far.source,far.clear,far.moment);
                            item.source=item.source+far.source*item.clear;
                            item.moment=item.moment+far.moment*item.clear;
                            item.clear=item.clear*far.clear;
                        }
                        F first=(item.moment-mid*(1-item.clear))/hi(.00001f,half);
                        std::memcpy(&line.c[0][i],&item.source.x,sizeof(F));
                        std::memcpy(&line.c[1][i],&item.source.y,sizeof(F));
                        std::memcpy(&line.c[2][i],&item.source.z,sizeof(F));
                        std::memcpy(&line.c[3][i],&item.clear,sizeof(F));
                        std::memcpy(&line.c[4][i],&first,sizeof(F));
                    }
                    __atomic_store_n(label,e.stamp,__ATOMIC_RELEASE);
                    return;
                }
            }while(old!=e.stamp);
        }
        inline const Line& require(const Basis& map,const Epoch* epochs,int x,int y){
            int block=x/group;
            int k=block+y*(width/group);
            unsigned phase=(unsigned(block)*13u+unsigned(y)*17u)%phases;
            auto& e=epochs[phase+(epochs[phase].weight>=.5f?phases:0)];
            auto old=__atomic_load_n(buffer->generation+k,__ATOMIC_ACQUIRE);
            if(old!=e.stamp)issue(map,e,k,block,y,old);
            return buffer->rays[k];
        }
        inline void probe(const Basis& map,const Epoch* epochs,V p,V d,F finish,F center,F impact,F depthMap,F& ok,Flux& result,const Camera& cam,F pixel){
            F half=sqrtF(sq(10.0316f)-impact);
            F ground=sqrtF(sq(10.00779f)-impact);
            F y=(sqrtF(impact)-10.00779f)*(1.f/delta);
            auto sky=(y>-.000001f)&(depthMap>center+half-.00001f);
            auto sea=(y<0)&(absF(finish-center+ground)<.00001f);
            F supported=sel((ok<.5f)&(sky|sea)&(y>-62.f)&(y<62.f),F(1),F(0));
            if(!any(supported>.5f))return;
            Flux average{V(0),F(0),F(0)};
            auto integrate=[&](float x,float z,float weight){
                V aim=norm(d+(V(cam.right)*x+V(cam.up)*z)*pixel);
                F mid=-dot(aim,p);
                V point=p+aim*mid;
                F impact2=dot(point,point);
                F row=(sqrtF(impact2)-10.00779f)*(1.f/delta);
                auto crossing=((y<0)&(row>0))|((y>0)&(row<0))|(absF(row)>61.f);
                aim=sel(crossing,d,aim);
                mid=sel(crossing,center,mid);
                row=sel(crossing,y,row);
                F extent=sel(crossing,half,sqrtF(sq(10.0316f)-impact2));
                V local=aim+p*(mid/dot(p,p));
                F a=dot(local,map.a),b=dot(local,map.b);
                for(int j=0;j<lanes;j++){
                    if(supported.v[j]==0)continue;
                    if(extent.v[j]<=0){
                        average.clear.v[j]+=weight;
                        continue;
                    }
                    float az=std::atan2(b.v[j],a.v[j])*(n/tau);
                    if(az<0)az+=n;
                    if(az>=n)az=0;
                    int x=int(az),x1=x+1==n?0:x+1;
                    float r=row.v[j]+(row.v[j]>=0?base:base-1);
                    int l=int(r),l1=l+1;
                    if(row.v[j]<0&&l==base-1)l1=l;
                    const auto& ll=require(map,epochs,x,l);
                    const auto& lr=require(map,epochs,x1,l);
                    const auto& hl=require(map,epochs,x,l1);
                    const auto& hr=require(map,epochs,x1,l1);
                    float wx=az-x,wy=r-l;
                    auto probe=[&](int i){
                        float lo=ll.c[i][x%group]*(1-wx)+lr.c[i][x1%group]*wx;
                        float hi=hl.c[i][x%group]*(1-wx)+hr.c[i][x1%group]*wx;
                        return lo*(1-wy)+hi*wy;
                    };
                    average.source.x.v[j]+=weight*probe(0);
                    average.source.y.v[j]+=weight*probe(1);
                    average.source.z.v[j]+=weight*probe(2);
                    float clear=probe(3);
                    average.clear.v[j]+=weight*clear;
                    average.moment.v[j]+=weight*(mid.v[j]*(1-clear)+extent.v[j]*probe(4));
                }
            };
            // A broad pixel can cover most of the shell in tangent
            // height. Project the angular footprint before interpolation.
            for(int i=-1;i<2;i++)for(int j=-1;j<2;j++)
                integrate(i*(1.f/3),j*(1.f/3),1.f/9);
            auto active=supported>.5f;
            result={sel(active,average.source,result.source),sel(active,average.clear,result.clear),sel(active,average.moment,result.moment)};
            ok=hi(ok,supported);
        }
    };
    Limb limb;

    Basis basis;
    Epoch epochs[2*phases]{};
    unsigned serial=0;
    int x0=0,y0=0;
    struct Storage {
        alignas(64) uint64_t generation[across*across];
        alignas(64) uint32_t ratio[across*across];
        alignas(64) uint32_t bits[8][2*count];
    };
    static constexpr int width=across/8,capacity=width*width;
    // A 32 by 32 sample region occupies one compact SIMD address
    // range. Retain the recent region set across rotating strip jobs.
    // An idle region can leave after 32 requests. Placement
    // changes memory use only. The ray is a function of its absolute
    // integer chart address and physical epoch.
    struct Directory {
        static constexpr unsigned empty=~1u;
        alignas(64) uint32_t slots[capacity],free[capacity];
        alignas(64) uint32_t last[capacity];
        unsigned count=capacity,stamp=0;
        Directory(){
            for(int i=0;i<capacity;i++){
                slots[i]=empty;
                free[i]=(capacity-1-i)*64;
                last[i]=0;
            }
        }
        void begin(){
            for(int i=0;i<capacity;i++){
                if(slots[i]!=empty&&stamp-last[i]>=32u){
                    free[count++]=slots[i];
                    slots[i]=empty;
                }
            }
            ++stamp;
        }
        inline int ensure(int x,int y,Storage& data){
            int k=((x>>3)&(width-1))+width*((y>>3)&(width-1));
            unsigned slot=__atomic_load_n(slots+k,__ATOMIC_ACQUIRE);
            if(slot==empty&&__atomic_compare_exchange_n(slots+k,&slot,busy,false,__ATOMIC_ACQUIRE,__ATOMIC_ACQUIRE)){
                slot=free[__atomic_sub_fetch(&count,1u,__ATOMIC_RELAXED)];
                std::memset(data.generation+slot,0,64*sizeof(uint64_t));
                __atomic_store_n(slots+k,slot,__ATOMIC_RELEASE);
            }
            while(slot==busy){
                __builtin_ia32_pause();
                slot=__atomic_load_n(slots+k,__ATOMIC_ACQUIRE);
            }
            if(__atomic_load_n(last+k,__ATOMIC_RELAXED)!=stamp)
                __atomic_store_n(last+k,stamp,__ATOMIC_RELAXED);
            return int(slot)+(x&7)+(y&7)*8;
        }
        inline I address(I x,I y)const{
            I k=addi(shr(x,3),muli(shr(y,3),width));
            I inner=addi(x&ivec(7),muli(y&ivec(7),8));
            return addi(met::word(slots,k),inner);
        }
    };
    Directory cells;

    std::unique_ptr<Storage> data;
    bool bind(const Camera& c,double anchor,const Chamber* room=nullptr){
        V eye;
        if(!data)data.reset(new(std::nothrow) Storage);
        if(!limb.buffer)limb.buffer.reset(new(std::nothrow) Limb::Buffer);
        if(!data||!limb.buffer)return false;
        cells.begin();
        if(c.nearBody==0)eye=V(float(c.nearEye[0]),float(c.nearEye[1]),float(c.nearEye[2]));
        else eye=V(c.pos)-V(world[0].pos);
        auto clock=c.preciseTime();
        V light=ephemeris::enabled()?lightVector(ephemeris::at(0,clock).key):V(sunDir);
        Basis other{};
        // All directions of a pilot share the body map. Its pole is
        // predicted for the physical weather interval midpoint.
        auto vel=c.motion();
        double v[]={vel.x*1.e-6,vel.y*1.e-6,vel.z*1.e-6};
        double p[]={eye.x.v[0],eye.y.v[0],eye.z.v[0]};
        double radius=0,drift=0,speed=0,adjusted=0;
        for(int i=0;i<3;i++){
            if(c.nearBody==0)p[i]=c.nearEye[i];
            radius+=p[i]*p[i];
            speed+=v[i]*v[i];
            drift+=p[i]*v[i];
            p[i]+=v[i]*(anchor-clock);
            adjusted+=p[i]*p[i];
        }
        double lift=drift*drift<.0004*radius*speed?std::sqrt(radius/adjusted):1.;
        auto rounded=[&](int i){return float(std::round(p[i]*lift/refGrid)*refGrid);};
        V ref=room?room->pole:V(rounded(0),rounded(1),rounded(2));
        other.radial=room!=nullptr;
        other.reference=ref;
        other.c=norm(ref)*(-1.f);
        V guide=absF(other.c.y).v[0]>.92f?V(1,0,0):V(0,1,0);
        other.a=norm(cross(other.c,guide));
        other.b=cross(other.a,other.c);
        float altitude=std::max(.0001f,len(ref).v[0]-10.0316f);
        auto calibration=room?ApertureScale{room->pitch,room->cone,frequency}:ApertureScale::at(c,altitude);
        other.pitch=calibration.pitch;
        other.cone=calibration.cone;
        auto eq=[](V a,V b){return a.x.v[0]==b.x.v[0]&&a.y.v[0]==b.y.v[0]&&a.z.v[0]==b.z.v[0];};
        bool valid=serial!=0&&other.radial==basis.radial&&eq(other.reference,basis.reference)&&
                   other.pitch==basis.pitch&&other.cone==basis.cone;
        if(serial>64000u){
            serial=0;valid=false;
            std::memset(data->generation,0,sizeof data->generation);
        }
        basis=other;
        limb.bind(basis,!serial);
        auto [x,y]=basis.uv(V(c.forward));
        x0=int(std::clamp(x.v[0],-16000.f,16000.f));y0=int(std::clamp(y.v[0],-16000.f,16000.f));
        if(room)x0=y0=0;
        Vec velocity=c.motion();
        for(int k=0;k<phases;k++){
            double phase=(k+.5)/phases;
            auto limits=sample(clock,phase,calibration.rate,basis.radial);
            Epoch low=epochs[k],high=epochs[k+phases];
            auto create=[&](double t){
                double t2=t-clock;
                double normal=lift!=1.?std::sqrt(radius/(radius+2*drift*t2+speed*t2*t2)):1.;
                auto next=[&](double p,float v,int i){
                    if(c.nearBody==0)p=c.nearEye[i];
                    float at=float((p+v*1.e-6*t2)*normal);
                    return cell>0?std::round(at/cell)*cell:at;
                };
                V target=room?room->pole:V(next(eye.x.v[0],velocity.x,0),next(eye.y.v[0],velocity.y,1),next(eye.z.v[0],velocity.z,2));
                float tau=localPhase(t);
                auto dependencies=key(t,tau);
                auto matches=[&](const Epoch& g){
                    return valid&&g.stamp&&t==g.seconds&&eq(g.source,target)&&dependencies==g.dependencies;
                };
                // The same endpoint becomes the previous state when the
                // interval rolls. A page requested for the first time after
                // that exchange must evaluate with its new local fraction.
                if(matches(low)){low.tau=tau;return low;}
                if(matches(high)){high.tau=tau;return high;}
                Epoch e;
                e.dependencies=dependencies;
                e.seconds=t;e.source=target;e.tau=tau;
                e.light=ephemeris::enabled()?lightVector(ephemeris::at(0,t).key):light;
                e.stamp=(++serial)<<16;
                return e;
            };
            epochs[k]=create(limits.a);
            epochs[k].weight=limits.fraction;
            epochs[k+phases]=limits.fraction>0?create(limits.b):Epoch{};
        }
        return true;
    }
    // 13 bits per square-root radiance, 14 for the bounded opacity,
    // 11 for the conditional centroid. A zero centroid code means the
    // direction or radiance was unsupported. Trace that receiver.
    void save(int level,int offset,const Record& p){
        auto item=[](F n){return toI(sqrtF(lo(4,hi(0,n)))*4095.5f+.5f);};
        auto ok=(p.valid>.5f)&(maxComp(p.source)<4.f);
        F alpha=sat(p.alpha),centroid=sat(p.relative/hi(.00001f,alpha));
        I r=item(p.source.x),g=item(p.source.y),z=item(p.source.z);
        I opacity=toI(alpha*16383.f+.5f);
        I id=toI(mask(F(1)+floorF(centroid*2046.f+.5f),ok));
        I a=r|muli(g,1<<13)|muli(opacity,1<<26);
        I b=z|muli(shr(opacity,6),1<<13)|muli(id,1<<21);
        std::memcpy(data->bits[2*level]+offset,&a,sizeof(I));
        std::memcpy(data->bits[2*level+1]+offset,&b,sizeof(I));
    }
    // A publication stamp encodes the two epoch identifiers, wrap
    // coordinates and the bracket fraction. A reader never observes a
    // partly written pair. On a regular step promote the former second
    // endpoint without repeating its pressure march.
    static constexpr uint64_t writing=~uint64_t(0);
    __attribute__((noinline)) void publish(int tile,int x,int y,unsigned z,uint64_t old,uint64_t stamp){
        auto* label=data->generation+tile;
        do {
            if(old==writing){
                __builtin_ia32_pause();
                old=__atomic_load_n(label,__ATOMIC_ACQUIRE);
            }else if(__atomic_compare_exchange_n(label,&old,writing,false,__ATOMIC_ACQUIRE,__ATOMIC_ACQUIRE)){
                auto trace=[&](const Epoch& e,int offset){
                    Basis form=basis;
                    form.source=e.source;
                    ephemeris::Scope local(0,e.seconds);
                    Medium air{10.f,e.tau,e.seconds,e.source,e.light,nullptr};
                    for(int l=0;l<square*square;l+=lanes){
                        F u,v;
                        for(int i=0;i<lanes;i++){
                            u.v[i]=x*square+(l+i)%square;
                            v.v[i]=y*square+(l+i)/square;
                        }
                        Record records[4];
                        read(form,air,u,v,records);
                        for(int i=0;i<(form.radial?3:4);i++)save(i,offset+tile*square*square+l,records[i]);
                    }
                };
                if((old&65535u)!=(stamp&65535u))old=0;
                unsigned prior=(old>>16)&0xffff0000u,tail=old&0xffff0000u;
                auto& first=epochs[z];
                auto& second=epochs[z+phases];
                if(tail==first.stamp){
                    for(int level=0;level<(basis.radial?6:8);level++)
                        std::memcpy(data->bits[level]+tile*16,data->bits[level]+tile*16+count,64);
                }else if(prior!=first.stamp)trace(first,0);
                if(second.stamp&&second.stamp!=tail)trace(second,count);
                data->ratio[tile]=unsigned(stamp>>48);
                __atomic_store_n(label,stamp,__ATOMIC_RELEASE);
                return;
            }
        }while(old!=stamp);
    }
    inline void ensure(int x,int y){
        int tile=cells.ensure(x,y,*data);
        unsigned epoch=(unsigned(x)*13u+unsigned(y)*17u)%phases;
        auto& e=epochs[epoch];
        uint64_t weight=uint64_t(e.weight*65535.f+.5f);
        uint64_t stamp=(weight<<48)|(uint64_t(e.stamp)<<16)|epochs[epoch+phases].stamp;
        stamp|=((unsigned(x)>>10)&255u)+(((unsigned(y)>>10)&255u)<<8);
        uint64_t prior=__atomic_load_n(data->generation+tile,__ATOMIC_ACQUIRE);
        if(prior!=stamp)publish(tile,x,y,epoch,prior,stamp);
    }
    inline Record fetch(int level,I x,I y)const{
        auto wrap=[](I a){return shr(a&ivec(side-1),2);};
        I tile=cells.address(wrap(x),wrap(y));
        I index=addi(muli(tile,16),addi(x&ivec(3),muli(y&ivec(3),4)));
        auto decode=[&](I where){
            I a=met::word(data->bits[2*level],where);
            I b=met::word(data->bits[2*level+1],where);
            F alpha=toF(shr(a,26)|muli(shr(b,13)&ivec(255),64))*(1.f/16383.f);
            F m=toF(shr(b,21));
            auto channel=[](I q){return sq(toF(q&ivec(8191))*(2.f/8191.f));};
            return Record{V(channel(a),channel(shr(a,13)),channel(b)),alpha,alpha*(m-1.f)*(1.f/2046.f),sel(m>0,F(1),F(0))};
        };
        auto a=decode(index);
        F f=toF(met::word(data->ratio,tile))*(1.f/65535.f);
        if(!any(f>0))return a;
        auto b=decode(addi(index,toI(sel(f>0,F(count),F(0)))));
        return {mix(a.source,b.source,f),mix(a.alpha,b.alpha,f),mix(a.relative,b.relative,f),mix(a.valid,b.valid,f)};
    }
    inline Record gather(int level,F u,F v,F pixel){
        F x=floorF(u+.5f)-1.f,y=floorF(v+.5f)-1.f,a=u-x-1.f,b=v-y-1.f;
#ifdef __AVX512F__
        int left=int(_mm512_reduce_min_ps(x.v))>>2;
        int right=(int(_mm512_reduce_max_ps(x.v))+2)>>2;
        int top=int(_mm512_reduce_min_ps(y.v))>>2;
        int bottom=(int(_mm512_reduce_max_ps(y.v))+2)>>2;
#else
        int left=INT32_MAX,right=INT32_MIN,top=INT32_MAX,bottom=INT32_MIN;
        for(int i=0;i<lanes;i++){
            int u=int(x.v[i]),v=int(y.v[i]);
            left=std::min(left,u>>2);right=std::max(right,(u+2)>>2);
            top=std::min(top,v>>2);bottom=std::max(bottom,(v+2)>>2);
        }
#endif
        if(level==0||basis.radial){
            if((right-left+1)*(bottom-top+1)<=60){
                for(int j=top;j<=bottom;j++)for(int i=left;i<=right;i++)ensure(i,j);
            }else{
                for(int k=0;k<lanes;k++){
                    int u=int(x.v[k]),v=int(y.v[k]);
                    for(int j=v>>2;j<=((v+2)>>2);j++)for(int i=u>>2;i<=((u+2)>>2);i++)ensure(i,j);
                }
            }
        }
        I ix=toI(x),iy=toI(y),jx=addi(ix,ivec(1)),jy=addi(iy,ivec(1)),kx=addi(ix,ivec(2)),ky=addi(iy,ivec(2));
        F variance=lo(.55f,hi(0.f,(sq(pixel)-sq(F(basis.cone)))/(12.f*sq(F(basis.pitch)))));
        auto blend=[&](Record l,Record m,Record r,F f){
            F x=hi(absF(f),variance+sq(f));
            F a=.5f*(x-f),b=.5f*(x+f);
            auto mix=[&](auto u,auto v,auto w){return v+(u-v)*a+(w-v)*b;};
            return Record{mix(l.source,m.source,r.source),mix(l.alpha,m.alpha,r.alpha),mix(l.relative,m.relative,r.relative),mix(l.valid,m.valid,r.valid)};
        };
        auto row=[&](I y){return blend(fetch(level,ix,y),fetch(level,jx,y),fetch(level,kx,y),a);};
        return blend(row(iy),row(jy),row(ky),b);
    }
};
struct Channel {
    Channel* owner=nullptr;
    Chart views[4];
    Camera cam;
    int a=0,b=0;
    float sweep=-1,zoom=-1;
    int slot[2];
    float scale[2],focus,share;
    unsigned idle[4]{};
    // Disparity of material away from the focal sphere is bounded
    // by transverse travel times the difference in inverse depths.
    // A quarter second times the 24 km pressure span is .006 Mm s.
    // Narrow views, high relative speed and close observers retain
    // the native pressure solver.
    static float support(const Camera& c,bool& radial){
        radial=false;
        if(c.nearBody!=0&&c.nearBody!=2)return 0;
        auto bounded=[](Vec q){
            double x=q.x,y=q.y,z=q.z;
            return x*x+y*y+z*z>.999&&x*x+y*y+z*z<1.001;
        };
        if(!bounded(c.forward)||!bounded(c.right)||!bounded(c.up))return 0;
        if(c.w!=1920||c.h!=1080||!maritime::available()||!nimbus::water()||!nimbus::synopticWind())return 0;
        if(!(c.preciseTime()>=0.&&c.preciseTime()<1.e8))return 0;
        double angle=2.*c.tanHalf/c.h;
        if(!(angle>.00015&&angle<.0025))return 0;
        auto v=c.motion();
        double velocity=1.e-6*std::sqrt(double(v.x)*v.x+double(v.y)*v.y+double(v.z)*v.z);
        double x=c.pos.x-world[0].pos.x,y=c.pos.y-world[0].pos.y,z=c.pos.z-world[0].pos.z;
        if(c.nearBody==0){x=c.nearEye[0];y=c.nearEye[1];z=c.nearEye[2];}
        double clearance=std::sqrt(x*x+y*y+z*z)-10.0316;
        if(!(clearance>.16&&clearance<35&&clearance*angle>.000175))return 0;
        double minAngle=angle/std::sqrt(1.+c.tanHalf*c.tanHalf*(1.+(16./9.)*(16./9.)));
        double t=std::clamp((.000356-angle*clearance)/.000146,0.,1.);
        t=t*t*(3.-2.*t);
        double disparity=velocity*.012/((2.+2.*t)*clearance*clearance*minAngle);
        double drift=velocity*4.4/clearance;
        auto edge=[](double t){return std::clamp(t,0.,1.);};
        double envelope=std::min({edge((clearance-.16)/.035),edge((35.-clearance)/3.),
            edge((clearance*angle-.000175)/.000030),edge((angle-.00015)/.00005),
            edge((.0025-angle)/.00025),edge((.50+1.25*t-disparity)/(.10+.2*t)),
            edge((.18+.15*t-drift)/(.02+.02*t))});
        if(c.nearBody==0){
            double slope=-(x*c.forward.x+y*c.forward.y+z*c.forward.z)/(clearance+10.0316);
            double projected=clearance*angle;
            if(clearance<2.6&&slope>.83&&projected>.00030){
                // High relative velocity limits reuse. At a cell edge the
                // observer returns continuously to direct optical transport.
                radial=true;
                auto cell=Chamber::at(c);
                // Distance to the nearest body-centred face is a lower
                // bound on how long this pressure support remains available
                // under shutter motion. Avoid acquiring a short-lived chart
                // as the eye crosses a chamber boundary at speed.
                double along=std::max({std::abs(v.x),std::abs(v.y),std::abs(v.z),
                    (std::abs(v.x)+std::abs(v.y)+std::abs(v.z))*.57735026919f})*1.e-6;
                double travel=cell.spacing/std::max(along,1.e-9);
                double dwell=cell.crossing(x,y,z,v,clearance);
                // Translation changes projected support on one axis.
                // Radial motion also changes its area in both axes.
                // Limit the first-order fractional area change over one
                // optical epoch. The actual eye still intersects every
                // receiving layer at its own position and pitch.
                double radialSpeed=std::abs(v.x*x+v.y*y+v.z*z)*1.e-6/(clearance+10.0316);
                double magnification=2.*radialSpeed/(frequency*clearance);
                constexpr double dwellFloor=.035,shutter=.38,span=.20;
                return float(std::min({edge((slope-.83)/.145),edge((2.6-clearance)*2),
                    edge((clearance-.16)/.06),edge((projected-.00030)/.00014),
                    edge((angle-.00015)/.00005),edge((.0025-angle)/.0005),
                    edge(cell.margin/.032),edge(cell.scale/.12),edge((dwell-dwellFloor)/shutter),
                    edge((travel-span)/(.9*span)),edge((.13-magnification)/.045)}));
            }
            double departure=std::max({(clearance-2.6)*2,(.83-slope)/.10,
                                        (.00030-projected)/.00004});
            envelope=std::min(envelope,edge(departure));
        }
        return float(envelope);
    }
    // A pressure chart fades in or out by physical direction. A rapid
    // change in projected scale does not replace the entire sphere at once.
    inline F weight(const Medium& air,V d,F center,F impact)const{
        if(share>=1)return 1;
        V q=air.p+d*(center-sqrtF(sq(10.f+span)-impact));
        F wave=(q.x*.527f-q.y*.442f-q.z*.726f)*1.375f;
        F cycle=absF(frac(wave)-.5f)*2;
        return smooth(0.f,1.f,(share*1.17f-cycle)*(1.f/.17f));
    }
    bool bind(const Camera& c,const Chamber* room,Channel* provider){
        std::memcpy(&cam,&c,sizeof c);
        owner=provider;
        if(owner)return true;
        if(room){
            a=b=0;
            slot[0]=slot[1]=0;
            zoom=sweep=-1;
            idle[0]=0;
            for(int i=1;i<4;i++)if(++idle[i]>32&&views[i].data)views[i]=Chart{};
            return views[0].bind(c,c.preciseTime(),room);
        }
        auto v=c.motion();
        const double t=cam.preciseTime();
        const double interval=6.4;
        const double center=std::floor(t/interval)*interval;
        int k=int(std::floor(t/interval))&1;
        double width=2.;
        double dt=t-center-.5*interval;
        bool moving=v.x!=0||v.y!=0||v.z!=0;
        a=k;b=k;sweep=-1;
        double anchor[2]{};
        if(!moving){
            a=b=0;
            anchor[a]=t;
        }else if(std::abs(dt)>=.5*width){
            a=b=k^int(dt>0);
            anchor[a]=center+(dt>0?interval:0.);
        }else{
            b=1-k;
            anchor[a]=center;
            anchor[b]=center+interval;
            sweep=float(.5+dt/width);
        }
        // Expose an optical scale over a finite physical lens interval.
        // The chart is addressed by lens octave and forecast pole, both
        // reusable on either side of their respective transition.
        float n=ApertureScale::bins;
        float location=std::log2(2.f*c.tanHalf/c.h)*n;
        int low=int(std::floor(location)),high=low+1;
        constexpr float blend=.5f;
        float f=location-low;
        zoom=blend>0?std::clamp(.5f+(f-.5f)/blend,0.f,1.f):float(f>=.5f);
        if(zoom==1)low=high;
        if(zoom==0)high=low;
        auto bindStep=[&](int lens,int index){
            Camera shot=cam;
            shot.tanHalf=.5f*c.h*std::exp2(lens/n);
            int i=2*(lens&1);
            slot[index]=i;
            idle[i+a]=idle[i+b]=0;
            if(!views[i+a].bind(shot,anchor[a]))return false;
            if(a!=b&&!views[i+b].bind(shot,anchor[b]))return false;
            float eye=len(views[i+a].basis.reference).v[0]-10.0316f;
            scale[index]=1.f/std::max(.025f,1350.f*views[i+a].basis.pitch*eye);
            return true;
        };
        for(unsigned& age:idle)++age;
        if(!bindStep(low,0))return false;
        slot[1]=slot[0];
        if(low!=high&&!bindStep(high,1))return false;
        // A lens transition can cross a pole transition. Hold the
        // spatial phasing independent of the pair of active poles.
        focus=1.f/std::max(.025f,1024.f*std::exp2(low/n));
        for(int i=0;i<4;i++)if(idle[i]>32&&views[i].data)views[i]=Chart{};
        return true;
    }
};
struct Flight {
    std::unique_ptr<Channel> panel;
    bool serving=false;
    unsigned idle=0;
};
inline Flight registry[16];
inline bool same(const Camera& a,const Camera& b){
    auto equal=[](Vec p,Vec q){return p.x==q.x&&p.y==q.y&&p.z==q.z;};
    if(a.w!=b.w||a.h!=b.h||a.nearBody!=b.nearBody||a.tanHalf!=b.tanHalf||
       a.preciseTime()!=b.preciseTime()||!equal(a.forward,b.forward)||!equal(a.motion(),b.motion())||
       !equal(a.right,b.right)||!equal(a.up,b.up))return false;
    return a.nearBody==0?(a.nearEye[0]==b.nearEye[0]&&a.nearEye[1]==b.nearEye[1]&&a.nearEye[2]==b.nearEye[2]):equal(a.pos,b.pos);
}
inline Channel* lookup(const Camera& c){
    for(auto& f:registry)if(f.serving&&same(f.panel->cam,c))return f.panel.get();
    return nullptr;
}
inline void prepare(const Camera* c,int count){
    for(auto& f:registry){
        if(!f.serving&&f.panel&&++f.idle>32)f.panel.reset();
        f.serving=false;
    }
    if(count<1)return;
    bool first=true;
    for(int k=0;k<count;k++){
        bool radial=false;
        float amount=Channel::support(c[k],radial);
        if(amount<=0||lookup(c[k]))continue;
        if(first){observe();first=false;}
        Flight *chosen=nullptr;
        Channel* provider=nullptr;
        auto room=radial?Chamber::at(c[k]):Chamber{};
        auto matching=[&](Channel* panel){
            if(!radial||!panel||!panel->views[0].serial)return false;
            const auto& m=panel->views[0].basis;
            return m.radial&&room.pitch==m.pitch&&room.cone==m.cone&&
                room.pole.x.v[0]==m.reference.x.v[0]&&room.pole.y.v[0]==m.reference.y.v[0]&&
                room.pole.z.v[0]==m.reference.z.v[0];
        };
        double best=1.e30;
        for(auto& f:registry){
            if(f.serving){
                auto* panel=f.panel.get();
                if(panel&&!panel->owner&&matching(panel)&&panel->cam.preciseTime()==c[k].preciseTime())
                    provider=panel;
                continue;
            }
            double score=.1;
            if(f.panel){
                score=100+1./(1.+f.idle);
                const auto& old=f.panel->cam;
                if(old.nearBody==c[k].nearBody){
                    double x=old.pos.x-c[k].pos.x,y=old.pos.y-c[k].pos.y,z=old.pos.z-c[k].pos.z;
                    score=x*x+y*y+z*z;
                    auto squared=[](double q){return q*q;};
                    score+=.0001*(squared(old.forward.x-c[k].forward.x)+squared(old.forward.y-c[k].forward.y)+squared(old.forward.z-c[k].forward.z));
                }
            }
            if(matching(f.panel.get()))score=-1;
            if(score<best){best=score;chosen=&f;}
        }
        if(!chosen)continue;
        if(!chosen->panel)chosen->panel.reset(new(std::nothrow) Channel{});
        if(!chosen->panel||!chosen->panel->bind(c[k],radial?&room:nullptr,provider)){
            chosen->panel.reset();
            continue;
        }
        chosen->panel->share=amount;
        chosen->serving=true;chosen->idle=0;
    }
}

inline bool one(Chart& page,F coverage,const Medium& air,const Camera& cam,V d,F pixel,F start,F finish,F center,F lower,F impact,F depth,V& clouds,F& clear,F& range){
    F ground=sqrtF(sq(10.00779f)-impact);
    auto active=(finish>start)&(coverage>0);
    F high=center-sqrtF(sq(10.01180f)-impact);
    F sea=center-ground;
    auto visible=active&(center>0)&(ground>.03f)&(depth<center)&(start>0)&(finish>high)&(finish<sea+.000050f);
    auto complete=[&](auto ok,Flux result){
        F supported=sel(active,sel(ok,F(1),F(0)),F(1));
        if(!page.basis.radial&&!all(supported>.5f)){
            page.limb.probe(page.basis,page.epochs,air.p,d,finish,center,impact,depth,supported,result,cam,pixel);
        }
        auto unresolved=supported<.5f;
        if(any(unresolved)){
            auto exact=ray(air,d,pixel,start,sel(unresolved,finish,start),center,lower);
            result={sel(unresolved,exact.source,result.source),sel(unresolved,exact.clear,result.clear),sel(unresolved,exact.moment,result.moment)};
        }
        clouds=sel(active,result.source,V(0));
        clear=sel(active,result.clear,F(1));
        range=sel(active,result.moment,F(0));
        return true;
    };
    if(!any(visible))return complete(visible,Flux{V(0),F(1),F(0)});
    Basis& map=page.basis;
    if(map.radial){
        auto ok=visible;
        auto front=Flux{V(0),F(1),F(0)};
        for(int k=2;k>=0;k--){
            F near=sqrtF(sq(10.f+layer(k+1))-impact),far=sqrtF(sq(10.f+layer(k))-impact);
            F top=center-near,bottom=center-far;
            F run=hi(.00001f,bottom-top);
            auto present=visible&(finish>top);
            if(!any(present))continue;
            F at=center-sqrtF(sq(10.f+aim(k))-impact);
            V site=air.p+d*at;
            V delta=site-map.reference;
            V q=norm(delta);
            auto [u,v]=map.uv(q);
            auto valid=present&(dot(site,map.reference-site)>0.f)&(absF(u-page.x0)<2045.f)&(absF(v-page.y0)<2045.f);
            ok=ok&(sel(present,sel(valid,F(1),F(0)),F(1))>.5f);
            if(!any(valid))continue;
            if(!all(valid)){
                F lanes=sel(valid,F(1),F(0));
                int i=0;
                while(!lanes.v[i])++i;
                u=sel(valid,u,F(u.v[i]));
                v=sel(valid,v,F(v.v[i]));
            }
            F aperture=pixel*at/hi(.00001f,len(delta))/hi(.35f,Basis::blend+(1.f-Basis::blend)*dot(q,map.c));
            auto water=page.gather(k,u,v,aperture);
            ok=ok&(sel(valid,water.valid,F(1))>.999f);
            F alpha=sat(water.alpha),clear=1-alpha;
            // Optical depth is -log(T). The odd atanh series evaluated
            // at (1-T)/(1+T) remains bounded as T tends to zero.
            F a=alpha/hi(1,1+clear),a2=sq(a);
            F optical=a*(2.f+a2*(.6666667f+a2*(.4f+a2*.2857143f)));
            F ratio=lo(1.25f,hi(.75f,dot(q,site)/lo(-.001f,dot(d,site))));
            F adjust=optical*(ratio-1);
            F alpha1=sat(alpha+clear*adjust*(1.f-.5f*adjust));
            F scale=sel(alpha>.00001f,alpha1/hi(.00001f,alpha),F(1));
            V source=water.source*scale;
            F moment=scale*(top*alpha+run*water.relative);
            auto direct=valid&(finish<bottom-.000003f);
            if(any(direct)){
                Flux clip{V(0),F(1),F(0)};
                air.column(d,top,sel(direct,finish,top),pixel,clip.source,clip.clear,clip.moment);
                source=sel(direct,clip.source,source);
                alpha1=sel(direct,1-clip.clear,alpha1);
                moment=sel(direct,clip.moment,moment);
            }
            F weight=sel(valid,front.clear,F(0));
            front.source=front.source+source*weight;
            front.moment=front.moment+moment*weight;
            front.clear=front.clear-alpha1*weight;
        }
        return complete(ok,front);
    }
    F at=center-sqrtF(sq(10.f+span)-impact);
    V site=air.p+d*at;
    V q=norm(site-map.reference);
    auto [u,v]=map.uv(q);
    auto valid=visible&(dot(site,map.reference-site)>0.f)&(absF(u-page.x0)<2045.f)&(absF(v-page.y0)<2045.f);
    if(!any(valid))return complete(valid,Flux{V(0),F(1),F(0)});
    if(!all(valid)){
        F lanes=sel(valid,F(1),F(0));
        int i=0;
        while(!lanes.v[i])++i;
        u=sel(valid,u,F(u.v[i]));
        v=sel(valid,v,F(v.v[i]));
    }
    F aperture=pixel/hi(.35f,.5f+.5f*dot(q,map.c));
    F total=sea-start;
    auto recover=[&](Record sample){
        return Flux{sample.source,1-sat(sample.alpha),start*sample.alpha+total*sample.relative};
    };
    Record water=page.gather(0,u,v,aperture);
    auto ok=valid&(water.valid>.999f);
    Flux result=recover(water);
    auto elevated=ok&(finish<sea-.000003f);
    if(any(elevated)){
        F a=sea;
        Flux lower=result;
        for(int i=1;i<=3;i++){
            float r=10.f+Medium::shell[i];
            F b=center-sqrtF(r*r-impact);
            auto lanes=elevated&(finish<a);
            if(!any(lanes))break;
            Record top=page.gather(i,u,v,aperture);
            ok=ok&(sel(lanes,top.valid,F(1))>.999f);
            Flux upper=recover(top);
            auto inside=lanes&(finish>b-.000001f);
            if(any(inside)){
                F length=hi(.00001f,a-b),t=sat((finish-b)/length);
                F alpha=hi(0,upper.clear-lower.clear);
                F mean=((lower.moment-upper.moment)/hi(.0001f,alpha)-b)/length;
                mean=sel(alpha>.0001f,sat(mean),F(.5f));
                // The nonnegative linear extinction distribution on a
                // possibly cropped interval matches the measured first moment.
                F x0=hi(0,3*mean-2.f),x1=lo(1,3*mean);
                F z=sat((t-x0)/hi(.0001f,x1-x0));
                F slope=hi(-1,lo(1,3.f*(1.f-2.f*mean)));
                F w=sat(z+slope*z*(1.f-z));
                F first=sq(z)*(.5f+slope*(.5f-(2.f/3)*z));
                Flux part{mix(upper.source,lower.source,w),mix(upper.clear,lower.clear,w),
                          upper.moment+alpha*(b*w+length*(x0*w+(x1-x0)*first))};
                auto direct=inside&(alpha*(t*(1.f-t))>tolerance);
                if(any(direct)){
                    Flux cut{V(0),F(1),F(0)};
                    air.column(d,b,sel(direct,finish,b),pixel,cut.source,cut.clear,cut.moment);
                    part.source=sel(direct,upper.source+cut.source*upper.clear,part.source);
                    part.clear=sel(direct,upper.clear*cut.clear,part.clear);
                    part.moment=sel(direct,upper.moment+cut.moment*upper.clear,part.moment);
                }
                result={sel(inside,part.source,result.source),sel(inside,part.clear,result.clear),sel(inside,part.moment,result.moment)};
            }
            lower=upper;
            a=b;
        }
    }
    return complete(ok,result);
}
inline bool resolve(Channel* link,F coverage,const Medium& air,const Camera& cam,V d,F pixel,F start,F finish,F center,F lower,F impact,F depth,V& clouds,F& clear,F& range){
    if(!link)return false;
    Channel& channel=link->owner?*link->owner:*link;
    // A SIMD group may include both a transition and a pure
    // endpoint. Preserve that endpoint to the last bit regardless
    // of which neighboring pixels happened to share the group.
    auto join=[](auto a,auto b,F x){return sel(x<1.f,sel(x>0.f,mix(a,b,x),a),b);};
    auto solve=[&](int idx,V& value,F& ratio,F& moment,F demand){
        return one(channel.views[idx],demand,air,cam,d,pixel,start,finish,center,lower,impact,depth,value,ratio,moment);
    };
    if(channel.a==channel.b&&channel.slot[0]==channel.slot[1])return solve(channel.slot[0]+channel.a,clouds,clear,range,coverage);
    F time=center-sqrtF(sq(10.f+span)-impact);
    V point=air.p+d*time;
    constexpr float duty=.09f;
    auto progress=[&](F wave,float phase,float span){
        F cycle=absF(frac(wave)-.5f)*2;
        return smooth(0.f,1.f,(phase*(1.f+span)-cycle)*(1.f/span));
    };
    auto lens=[&](int i,V& light,F& alpha,F& path,F support){
        int a=channel.slot[i]+channel.a,b=channel.slot[i]+channel.b;
        if(a==b)return solve(a,light,alpha,path,support);
        F wave=(point.x*.672f+point.y*.527f+point.z*.719f)*(channel.scale[i]);
        F shade=progress(wave,channel.sweep,duty);
        if(!any(shade>0))return solve(a,light,alpha,path,support);
        if(!any(shade<1))return solve(b,light,alpha,path,support);
        V color;
        F ratio,step;
        solve(a,light,alpha,path,support*(1-shade));
        solve(b,color,ratio,step,support*shade);
        light=join(light,color,shade);alpha=join(alpha,ratio,shade);path=join(path,step,shade);
        return true;
    };
    if(channel.slot[0]==channel.slot[1])return lens(0,clouds,clear,range,coverage);
    F wave=(point.x*.574f-point.y*.778f+point.z*.362f)*channel.focus;
    constexpr float dutyZoom=.14f;
    F weight=progress(wave,channel.zoom,dutyZoom);
    if(!any(weight>0))return lens(0,clouds,clear,range,coverage);
    if(!any(weight<1))return lens(1,clouds,clear,range,coverage);
    V color;
    F ratio,step;
    lens(0,clouds,clear,range,coverage*(1-weight));
    lens(1,color,ratio,step,coverage*weight);
    clouds=join(clouds,color,weight);clear=join(clear,ratio,weight);range=join(range,step,weight);
    return true;
}

}
