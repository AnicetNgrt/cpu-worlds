#pragma once
#include "habitat-lamp.hpp"
namespace peri::metropolis {
// Bridge local mounting charts to the geodetic ray frame. Some city
// poses also prepare a patch of the ground, so the active light sampler
// can be shared by pavement, human beings and two-sided nearby foliage.
inline LampScope connectLamps(const Skyline* capital,const colonies::District* harbour){
    if(capital&&capital->passage.get()){
        return LampScope(capital,[](const void* input,V p,V n,V,F)->LampFlux{
            const auto& q=*static_cast<const Skyline*>(input);
            auto tangent=[&](V x){return V(dot(x,V(q.axes.x.f())),dot(x,V(q.axes.y.f())),dot(x,V(q.axes.z.f())));};
            return q.passage.lights.incident(tangent(p),tangent(n),q.rays);
        });
    }
    if(harbour&&harbour->rays.ready()&&(!harbour->area.bulbs.empty()||
       (harbour->moons.watch.night>0&&!harbour->city.avenue.sources.empty()))){
        return LampScope(harbour,[](const void* input,V p,V n,V,F)->LampFlux{
            const auto& q=*static_cast<const colonies::District*>(input);
            return q.area.incident(q.tangent(p),q.tangent(n),q.rays,&q.city.avenue,
                q.moons.watch.night*q.moons.watch.unitPower);
        });
    }
    return LampScope();
}
}
