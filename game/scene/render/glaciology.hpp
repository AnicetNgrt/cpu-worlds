#pragma once
#include "airflow.hpp"
namespace peri::glaciology {
inline bool valid(){
    const auto& f=atmosphere::fields[0];
    return f.valid()&&f.current.size()>=atmosphere::frozen;
}
// Physical temperature and surface water (kg/m^2). Stress, reservoir
// pressure and aperture are normalized. Discharge is mg/(m^2 s).
// Both the drift and high suspended fractions are kg/m^2.
struct Sheet {
    F temperature,snow,stress,pressure;
    F discharge,drift,crystal,aperture;
    Sheet blend(const Sheet& b,F u)const{
        return {mix(temperature,b.temperature,u),mix(snow,b.snow,u),
                mix(stress,b.stress,u),mix(pressure,b.pressure,u),
                mix(discharge,b.discharge,u),mix(drift,b.drift,u),
                mix(crystal,b.crystal,u),mix(aperture,b.aperture,u)};
    }
};
inline Sheet sample(V n,double time){
    using namespace atmosphere;
    const auto& f=fields[0];
    F x=frac(.5f+met::angle(n.x,n.z)*.15915494309f)*cryo.w;
    F y=hi(0,lo(cryo.h-1,(.5f+met::angle(n.y,sqrtF(sq(n.x)+sq(n.z)))*.31830988618f)*cryo.h-.5f));
    F i=lo(cryo.w-1,floorF(x)),j=lo(cryo.h-2,floorF(y));
    I slot=addi(toI(i),muli(toI(j),cryo.stride()));
    F u=x-i,v=y-j;
    auto read=[&](const std::vector<uint32_t>& image){
        auto load=[&](int offset){
            const auto* src=image.data()+cryo.offset+offset;
            I a=met::word(src,slot),b=met::word(src+cryo.plane(),slot);
            auto lower=[](I p){return toF(p&ivec(255));};
            auto second=[](I p){return toF(shr(p,8)&ivec(255));};
            auto third=[](I p){return toF(shr(p,16)&ivec(255));};
            auto upper=[](I p){return toF(shr(p,24));};
            constexpr float q=1.f/255.f;
            return Sheet{195.f+lower(a)*(80.f*q),sq(second(a))*(64.f*q*q),third(a)*q,upper(a)*q,
                         sq(lower(b))*(36.f*q*q),sq(second(b))*(.072f*q*q),
                         sq(third(b))*(.024f*q*q),upper(b)*q};
        };
        auto row=[&](int offset){return load(offset).blend(load(offset+1),u);};
        return row(0).blend(row(cryo.stride()),v);
    };
    float alpha=f.preciseFraction(time);
    auto now=read(f.current);
    return alpha<1.f&&f.past.size()>=frozen?read(f.past).blend(now,alpha):now;
}
}
