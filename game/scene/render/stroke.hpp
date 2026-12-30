#include <memory>
// Beam-filtered return strokes. Each candidate is a physical segment of the
// tree that seeded the photon transport. Extinction to it is integrated in
// exactly the same order as the sun and diffuse source inside the medium.
struct Channel {
    struct Link { Vec a,delta; float weight; };
    struct Cluster { Vec mid; float radius; };
    static constexpr int count=atmosphere::channels;
    static constexpr int block=6;
    Link links[count];
    atmosphere::Fork tip[count];
    atmosphere::Conductor fine[count];
    bool ready=false;
    static const Channel* fetch(const uint32_t* src,int slot){
        // The worker can stage several players at different points in
        // one atmospheric epoch. Their graphs stay alive while the whole
        // command renders, including on threads other than the creator.
        // Each (time group, lane) has exactly one source in an immutable
        // field. No field publication can run before the command drains.
        static Channel cache[atmosphere::sparks];
        static std::mutex guards[atmosphere::sparks];
        std::lock_guard<std::mutex> guard(guards[slot]);
        Channel& c=cache[slot];
        if(!c.ready||std::memcmp(src,c.tip,sizeof(c.tip)))c.load(src);
        return &c;
    }
    Cluster bounds[count/block];
    void load(const uint32_t* src){
        Vec points[count];
        for(int i=0;i<count;++i){
            atmosphere::Fork tip;
            std::memcpy(&tip,src+2*i,sizeof(tip));
            this->tip[i]=tip;
            if(i)fine[i].subdivide(tip,this->tip[tip.parent<i?tip.parent:i]);
            constexpr float unit=1.f/262144.f;
            const Vec p=points[i]={unit*tip.x,unit*tip.y,unit*tip.z};
            const Vec q=points[tip.parent<i?tip.parent:i];
            links[i]={p,{q.x-p.x,q.y-p.y,q.z-p.z},tip.current*(1.f/255.f)};
        }
        ready=true;
        for(int i=0;i<count;i+=block){
            Vec a=links[i].a,b=a;
            for(int j=i;j<i+block;j++){
                auto l=links[j];
                auto interval=[](float x,float dx,float& low,float& high){
                    low=std::min(low,std::min(x,x+dx));
                    high=std::max(high,std::max(x,x+dx));
                };
                interval(l.a.x,l.delta.x,a.x,b.x);
                interval(l.a.y,l.delta.y,a.y,b.y);
                interval(l.a.z,l.delta.z,a.z,b.z);
            }
            auto s=[](float x){return x*x;};
            bounds[i/block]={{(a.x+b.x)*.5f,(a.y+b.y)*.5f,(a.z+b.z)*.5f},
                .0026f+.5f*std::sqrt(s(a.x-b.x)+s(a.y-b.y)+s(a.z-b.z))};
        }
    }
};
struct Strokes {
    struct Segment {F range,flux;};
    // Each path is evaluated to completion on one thread. Keep worst-case
    // storage off the recursive scene stack. No allocation on the hot path.
    static inline thread_local const std::unique_ptr<Segment[]> segments=std::make_unique<Segment[]>(atmosphere::sparkLanes*Channel::count*atmosphere::splinters);
    int count=0;
    __attribute__((noinline)) void connect(const Channel& graph,V origin,V d,F t,F width,F start,F end,float power){
        const F beam=hi(0,width*t);
        if(!any(beam<.0039f))return;
        const F tolerance=hi(.0017f,(beam+width*.071f)*4.6f);
        for(int i=0;i<Channel::count;i+=Channel::block){
            const auto& g=graph.bounds[i/Channel::block];
            const V c=origin+V(g.mid);
            const F tc=dot(c,d);
            V q=c-d*tc;
            const F rad=tolerance+g.radius;
            if(!any((dot(q,q)<sq(rad))&(tc+rad>start)&(tc-rad<end)))continue;
            for(int j=i?i:1;j<i+Channel::block;j++){
                const auto& l=graph.links[j];
                const V a=origin+V(l.a),v=V(l.delta);
                const F t0=dot(a,d),dt=dot(v,d);
                const V u=a-d*t0,b=v-d*dt;
                const F span=dot(b,b);
                const F s=sat(-dot(b,u)/hi(1.e-17f,span));
                const F depth=t0+dt*s;
                const V diff=u+b*s;
                const F dist=dot(diff,diff);
                if(!any((dist<sq(tolerance+.00261f))&(depth+.009f>start)&(depth-.009f<end)))continue;
                const auto& filament=graph.fine[j].p;
                auto vector=[](const atmosphere::Conductor::Point& v){return V(v.x,v.y,v.z);};
                V previous=origin+vector(filament[0]);
                F along=dot(previous,d);
                V projected=previous-d*along;
                for(int k=1;k<=atmosphere::splinters;k++){
                    const V p=origin+vector(filament[k]);
                    const F t=dot(p,d);
                    const V x=p-d*t,edge=x-projected;
                    const F n2=dot(edge,edge),u=sat(-dot(projected,edge)/hi(1.e-17f,n2));
                    const F depth=along+(t-along)*u;
                    const V sep=projected+edge*u;
                    const F dist=dot(sep,sep);
                    const F actual=n2+sq(t-along);
                    projected=x;
                    along=t;
                    const F sigma=sq(1.11f*depth*width);
                    const F outer=sigma+.00037f*.00037f;
                    if(!any((dist<outer*12.25f)&(depth<end)))continue;
                    const auto valid=(dist<outer*12.25f)&(sel(depth<start,F(0),F(1))>0)&(depth<end);
                    const F line=sigma+.000014f*.000014f;
                    auto profile=[&](F variance,float r){
                        const F w=dist/variance;
                        const F radial=sq(1.f/(1.f+w*.88f))*smooth(12.25f,8.f,w);
                        // Ignore unresolved segment endpoints when estimating
                        // flux. The integral of an unresolved line falls as
                        // 1/range, and as 1/range^2 once shorter than a beam.
                        const F coverage=lo(1.f,sqrtF(actual/variance)*.58f);
                        return radial*(r/sqrtF(variance))*coverage;
                    };
                    const F peak=profile(line,.000014f)*(109.f*l.weight);
                    const F scatter=profile(outer,.00037f)*.503f;
                    const F brightness=smooth(.0039f,.0018f,beam)*smooth(0,.000045f,depth)*
                        (power*l.weight)*(peak+scatter);
                    segments[count++]={depth,mask(brightness,valid)};
                }
            }
        }
    }
    inline F within(F low,F end,F opacity,F remain,int first=0,int limit=-1)const{
        F emission=0;
        for(int i=first;i<(limit<0?count:limit);i++){
            const auto& s=segments[i];
            const auto hit=(sel(s.range<low,F(0),F(1))>0)&(s.range<end)&(s.flux>0);
            if(any(hit))emission=emission+mask(s.flux*transmit(opacity*hi(0,s.range-low)),hit);
        }
        return emission*remain;
    }
};
