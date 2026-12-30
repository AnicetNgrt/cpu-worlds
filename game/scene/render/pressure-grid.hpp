#pragma once
// Included inside peri. Dry-body optics work in the rotating atmosphere,
// with an object-independent transmission field for each current exposure.
// Positions, lengths and coefficients here use megametres.
namespace strata {
inline constexpr bool enabled(int id){
    return id==3||id==4;
}
constexpr int stride=4,focal=24;
// Three families of planes, in fixed body-local coordinates. At least
// one of the three axis speeds exceeds 1/sqrt(3). A short overlap around
// the equal-speed directions interpolates the optical transfers.
struct Planes {
    struct Axis {
        F cosine,phase;
        Axis()=default;
        Axis(F d,F p):cosine(absF(d)),phase(sel(d>0.f,p,-p)){}
    };
    Axis order[3];
    F ratio[3];
    inline Planes(V eye,V d,float blend){
        order[0]=Axis(d.x,eye.x);order[1]=Axis(d.y,eye.y);order[2]=Axis(d.z,eye.z);
        auto rank=[](Axis& u,Axis& v){
            auto lower=u.cosine<v.cosine;
            F lo=sel(lower,u.phase,v.phase);
            F hi=sel(lower,v.phase,u.phase);
            F a=peri::hi(u.cosine,v.cosine),b=peri::lo(u.cosine,v.cosine);
            u.cosine=a;u.phase=hi;v.cosine=b;v.phase=lo;
        };
        rank(order[0],order[1]);rank(order[1],order[2]);rank(order[0],order[1]);
        F a=smooth(blend,0.f,order[0].cosine-order[1].cosine);
        F b=smooth(blend,0.f,order[0].cosine-order[2].cosine);
        ratio[0]=1;ratio[1]=a/(1+a);ratio[2]=b/(1+a+b);
    }
    // Constant phase in body coordinates; pressure and azimuthal lengths
    // are independent. |p|^2 along a ray is quadratic. Using the stable
    // positive root avoids tiny phase errors near the cloud base.
    struct Curve {
        F slope,curvature,delta;
        inline F next()const{
            return 2*delta/(slope+sqrtF(hi(0.f,sq(slope)+2*curvature*delta)));
        }
    };
    inline Curve curve(int family,F from,float spacing,float pressure,float radius,V p,V d,F mid)const{
        const Axis& axis=order[family];
        const F c=hi(.417f,axis.cosine);
        const F orient=sel(dot(p+d*mid,d)>0.f,F(1),F(-1));
        const V at=p+d*from;
        const F bend=orient/(radius*pressure);
        const F plane=(axis.phase+c*from)/spacing;
        const F height=(dot(at,at)-radius*radius)*(.5f*bend);
        const F phase=plane+height;
        const F slope=hi(.4f/spacing,c/spacing+dot(at,d)*bend);
        return {slope,bend,1-(phase-floorF(phase))};
    }
};
// The seven floats are additive source radiance, spectral transmission
// and the first absorption moment used by ice clouds.
struct Sample {
    V source{0},through{1};
    F distance{0};
};
struct Lane {
    static constexpr int lanes=sizeof(F)/4;
    struct Packet {
        union {Sample data;};
        Packet(){}
        ~Packet(){}
    };
    static constexpr int columns=4096/(stride*lanes)+4;
    struct Cache {
        int row[2][columns]{};
        Packet strip[2][columns];
    };
    // A worker can render two separate eyes in either order. Never retain
    // transfers across commands, even at identical times and coordinates.
    // The generation counter is advanced from Beam::begin while quiescent.
    struct Plane {
        std::unique_ptr<Packet[]> sample;
        std::unique_ptr<unsigned[]> stamp;
        int width=0,height=0,pages=0;
        bool ready(int n){
            width=1919/(n*lanes)+2;
            height=1079/n+2;
            pages=width*height;
            if(!stamp)stamp.reset(new(std::nothrow) unsigned[pages]{});
            if(!sample)sample.reset(new(std::nothrow) Packet[pages]);
            return stamp&&sample;
        }
    };
    struct View {
        Camera request{};
        bool dry=true;
        unsigned next=0;
        Plane fine,coarse,sunFine,sunCoarse;
        void bind(const Camera& c){
            if(!fine.ready(stride)||!coarse.ready(focal))return;
            if(!sunFine.ready(stride)||!sunCoarse.ready(focal))return;
            if(++next==~0u){
                std::memset(fine.stamp.get(),0,sizeof(unsigned)*fine.pages);
                std::memset(coarse.stamp.get(),0,sizeof(unsigned)*coarse.pages);
                std::memset(sunFine.stamp.get(),0,sizeof(unsigned)*sunFine.pages);
                std::memset(sunCoarse.stamp.get(),0,sizeof(unsigned)*sunCoarse.pages);
                next=1;
            }
            request=c;
            dry=false;
        }
        bool match(const Camera& c)const{return !dry&&!std::memcmp(&request,&c,sizeof(c));}
    };
    static inline View* views(){static View v[2];return v;}
    static inline void begin(const Camera* c,int count){
        View* v=views();
        v[0].dry=v[1].dry=true;
        int n=0;
        for(int i=0;i<count&&n<2;i++){
            const Camera& m=c[i];
            if(m.w!=1920||m.h!=1080||!enabled(m.nearBody))continue;
            if(!n||!v[0].match(m))v[n++].bind(m);
        }
    }
    unsigned mark=0;
    Plane* share=nullptr;
    std::unique_ptr<Cache> table;
    template<class Trace> inline Sample at(const Camera& c,int x,int y,int n,Trace trace,int plate=0,bool solar=false){
        // The two local rows also work for unprepared or irregular views.
        // On contention compute a private copy without waiting for the owner.
        if(!table){
            table.reset(new Cache);
            auto view=views();
            for(int i=0;i<2;i++)if(!plate&&view[i].match(c)){
                share=solar?(n==stride?&view[i].sunFine:&view[i].sunCoarse):
                            (n==stride?&view[i].fine:&view[i].coarse);
                mark=view[i].next;
                break;
            }
        }
        auto node=[&](int i,int j)->const Sample&{
            Packet& row=table->strip[j&1][i];
            int& token=table->row[j&1][i];
            const int tag=j+1+4096*plate;
            if(token!=tag){
                unsigned* key=nullptr;
                int index=0;
                if(share&&i>=0&&i<share->width&&j>=0&&j<share->height){
                    index=j*share->width+i;
                    key=share->stamp.get()+index;
                    unsigned current=__atomic_load_n(key,__ATOMIC_ACQUIRE);
                    if(current==mark){
                        ::new(&row.data)Sample(share->sample[index].data);
                        token=tag;
                        return row.data;
                    }
                    if(current==~0u||!__atomic_compare_exchange_n(key,&current,~0u,false,__ATOMIC_RELAXED,__ATOMIC_RELAXED))
                        key=nullptr;
                }
                F position;
                for(int b=0;b<lanes;b++)position.v[b]=float((i*lanes+b)*n*2+1-c.w);
                float slope=c.tanHalf/c.h;
                V direction=norm(V(c.forward)+V(c.up)*(float(c.h-2*j*n-1)*slope)+V(c.right)*(position*slope));
                ::new(&row.data)Sample(trace(direction,dot(direction,V(c.forward))*(2*slope)));
                if(key){
                    ::new(&share->sample[index].data)Sample(row.data);
                    __atomic_store_n(key,mark,__ATOMIC_RELEASE);
                }
                token=tag;
            }
            return row.data;
        };
        int i=std::max(0,x)/(n*lanes),j=y/n;
        // Bilinear reconstruction only spans the next 8/16-wide word
        // if a nonzero detector coefficient reaches it. Do not initialize
        // unneeded neighbours at crop boundaries or on narrow lenses.
        const bool right=x+lanes-1>((i+1)*lanes-1)*n,bottom=y%n!=0;
        const auto& a=node(i,j);
        const auto& b=right?node(i+1,j):a;
        const auto& l=bottom?node(i,j+1):a;
        const auto& r=right&&bottom?node(i+1,j+1):l;
        F u;alignas(64) int pick[lanes];
        for(int p=0;p<lanes;p++){
            int k=std::max(0,x+p);
            pick[p]=k/n-i*lanes;
            u.v[p]=float(k%n)/n;
        }
        I index;std::memcpy(&index,pick,sizeof(index));
        F v=float(y%n)/n;
        auto pair=[](auto l,auto r,auto z){
#if defined(__AVX512F__)
            if constexpr(sizeof(l)==64)return F(_mm512_permutex2var_ps(l.v,z,r.v));
            else
#endif
            {
                F p=_mm512_permutevar8x32_ps(l.v,z);
                F q=_mm512_permutevar8x32_ps(r.v,z);
                return sel(toF(z)>7,q,p);
            }
        };
        auto interp=[&](auto f){
            F x=mix(f(a),f(l),v),y=mix(f(b),f(r),v);
            return mix(pair(x,y,index),pair(x,y,addi(index,ivec(1))),u);
        };
        return {V(interp([](const Sample& q){return q.source.x;}),
                  interp([](const Sample& q){return q.source.y;}),
                  interp([](const Sample& q){return q.source.z;})),
                V(interp([](const Sample& q){return q.through.x;}),
                  interp([](const Sample& q){return q.through.y;}),
                  interp([](const Sample& q){return q.through.z;})),
                interp([](const Sample& q){return q.distance;})};
    }
};
}
