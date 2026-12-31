#include "parts.hpp"
// Angular emission, measured at the centre of Pelagos. Compute this once
// per shutter and thread. No gaze, observer altitude or near-body filter
// belongs in the cache key. The foreground atmosphere is applied later.
IN_LIGHT const SkyWorlds& planetField(const Camera& c)
#ifdef PART_LIGHT
{
    using D=Crescent::D;
    const double t=c.preciseTime();
    const double solar=ephemeris::solarTime(t);
    struct Record {
        SkyWorlds light{};
        pelagic::Eclipse::Key weather{};
        uint32_t clouds=0,previous=0;
        float age=0;
        const uint32_t* set[2]{};
        bool ready=false;
    };
    struct Key {
        pelagic::Eclipse::Key weather;float phase,age;uint32_t clouds,previous;const uint32_t* set[2];
        bool operator==(const Key& k)const{return weather==k.weather&&phase==k.phase&&age==k.age&&clouds==k.clouds&&previous==k.previous&&set[0]==k.set[0]&&set[1]==k.set[1];}
    };
    static auto& all=*new momentshared::Once<Key,Record,8>;
    static thread_local struct History {std::shared_ptr<const Record> table[8];unsigned cursor=0;} history;
    const auto& ocean=atmosphere::fields[0];
    const auto& giant=atmosphere::fields[1];
    const float tau=ocean.preciseFraction(t),age=giant.preciseFraction(t);
    const pelagic::Eclipse::Key sky{0,0,0,ocean.active,synoptic::circulation.revision,
        ocean.previousActive,t,tau,synoptic::hydrometeors.revision,
        ocean.past.data(),ocean.current.data(),solar,ephemeris::solarSpeed()};
    for(const auto& held:history.table)if(held){const Record& row=*held;
        if(row.ready&&row.weather==sky&&row.light.phase==tau&&row.age==age&&
           row.clouds==giant.active&&row.previous==giant.previousActive&&
           row.set[0]==giant.past.data()&&row.set[1]==giant.current.data())return row.light;}
    static std::atomic<uint64_t> serial{0};
    auto fresh=all.get(Key{sky,tau,age,giant.active,giant.previousActive,{giant.past.data(),giant.current.data()}},[&](Record& row){
    row={};row.light.time=t;row.weather=sky;row.light.phase=tau;row.light.stamp=++serial;
    row.clouds=giant.active;row.previous=giant.previousActive;row.age=age;
    row.set[0]=giant.past.data();row.set[1]=giant.current.data();
    auto& orbit=pelagic::Medium::Return::get(t);
    D center=Crescent::point(orbit.body[0].center);
    const double range=center.length();
    struct Moments {
        double total=0.;
        D energy{},m{},s{},p{};
        void add(D e,D q){
            double w=LandIncident::luma(e);
            if(!(w>0.))return;
            total+=w;energy=energy+e;m=m+q*w;
            s=s+D{q.x*q.x,q.y*q.y,q.z*q.z}*w;
            p=p+D{q.x*q.y,q.y*q.z,q.z*q.x}*w;
        }
        void set(SkyWorlds::Emitter& lamp)const{
            if(total<1.e-13)return;
            auto vec=[](D d){return Vec{float(d.x),float(d.y),float(d.z)};};
            D q=m*(1./total);
            lamp.present=true;
            lamp.center=vec(q);
            lamp.flux=vec(energy*q.dot(q));
            lamp.diagonal=vec(s*(3./total)-D{q.x*q.x,q.y*q.y,q.z*q.z}*3.);
            lamp.cross=vec(p*(6./total)-D{q.x*q.y,q.y*q.z,q.z*q.x}*6.);
        }
    } group[2];
    auto collect=[&](int,bool outside,D e,D ray,double){
        group[int(outside)].add(e,ray*range);
    };
    SkyReceiver::disc<64>(t,D{},center.unit(),1024,collect);
    for(int i=0;i<2;++i)group[i].set(row.light.sources[i]);
    row.ready=true;
    });
    auto& mine=history.table[history.cursor];history.cursor=(history.cursor+1)%8;mine=std::move(fresh);
    return mine->light;
}
#else
;
#endif
inline void bindPlanets(const Camera& c){
    if(!planetReach()||!landEnabled()||!seePlanets()||!ephemeris::enabled()||
       !ephemeris::compact()||!ephemeris::travelling())return;
    ephemeris::Scope scope(0,c.preciseTime());
    worldLight=&planetField(c);
}
