#pragma once
#include "voxel.hpp"
// Optional shared Vesper sheet. All temperatures are in kelvins. Pressure
// uses MPa. Flux is kg per square metre of active conduit per second.
// Atmospheric and deposited masses refer to the full spherical cell area.
namespace peri::volcanism {
// The sheet as wide air and ground feel it. Its cells open one by one, here their heat has spread to the neighbours.
struct Wide {std::vector<uint32_t> past,current;};
inline Wide wide;
inline bool valid(){return !wide.current.empty();}
struct Sheet {
    F pressure,gate,flux,liquid,skin,ash,haze,deposit;
    Sheet blend(const Sheet& b,F t)const{
        return {mix(pressure,b.pressure,t),mix(gate,b.gate,t),mix(flux,b.flux,t),mix(liquid,b.liquid,t),
                mix(skin,b.skin,t),mix(ash,b.ash,t),mix(haze,b.haze,t),mix(deposit,b.deposit,t)};
    }
    F discharge()const{
        // Resolved flux and the state of the roof both contribute to
        // gas expansion. A hot lake remains luminous between discharges.
        return .613f*(flux/(.919f+flux))+.267f*gate+.12f*smooth(636.f,1122.f,skin);
    }
    F load()const{
        // Use the effective ash cross section of the resolved puffs.
        // Haze mass is expressed as sulfur-bearing precursor equivalent.
        return 680.f*ash+3174.f*haze;
    }
};
inline Sheet unpack(I a,I b){
    auto lower=[](I p){return toF(p&ivec(255));};
    auto second=[](I p){return toF(shr(p,8)&ivec(255));};
    auto third=[](I p){return toF(shr(p,16)&ivec(255));};
    auto upper=[](I p){return toF(shr(p,24));};
    constexpr float z=1.f/255.f;
    F x=sq(third(b)*z);
    return {lower(a)*(11.f*z),second(a)*z,sq(third(a))*(18.f*z*z),1220.f+upper(a)*(360.f*z),
            275.f+lower(b)*(1260.f*z),sq(second(b))*(.004f*z*z),
            .000287f*x/hi(.001f,1.f-x),sq(upper(b))*(.164f*z*z)};
}
// `vent`: the state of the one cell a vent stands in, not what has spread around it.
template<bool vent=false> inline Sheet read(V n,float alpha){
    using namespace atmosphere;
    const auto& f=fields[0];
    constexpr auto s=basaltFlow;
    F x=frac(.5f+met::angle(n.x,n.z)*.15915494309f)*s.w;
    F y=hi(0,lo(s.h-1,(.5f+met::angle(n.y,sqrtF(sq(n.x)+sq(n.z)))*.31830988618f)*s.h-.5f));
    F i=lo(s.w-1,floorF(x)),j=lo(s.h-2,floorF(y));
    I slot=addi(toI(i),muli(toI(j),s.stride()));
    F u=x-i,v=y-j;
    auto scan=[&](const std::vector<uint32_t>& image){
        auto load=[&](int offset){
            const auto* src=image.data()+(vent?s.offset:0)+offset;
            return unpack(met::word(src,slot),met::word(src+s.plane(),slot));
        };
        auto row=[&](int offset){return load(offset).blend(load(offset+1),u);};
        return row(0).blend(row(s.stride()),v);
    };
    auto now=scan(vent?f.current:wide.current);
    return alpha<1.f&&f.past.size()>=molten?scan(vent?f.past:wide.past).blend(now,alpha):now;
}
template<bool vent=false> inline Sheet sample(V n,double time){return read<vent>(n,atmosphere::fields[0].preciseFraction(time));}
}
