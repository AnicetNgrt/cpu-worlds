#pragma once
#include "habitat-rover.hpp"
#include "habitat-diver.hpp"
namespace peri::metropolis::frontier {
inline void assembly(Streets& population,Pt eye,double time){
    Driver pit;
    pit.parts.swap(population.parts);
    pit.thresholds(eye);pit.operations(eye,time);
    pit.parts.swap(population.parts);
    for(double x:{-532.,532.})for(double z:{184.,329.}){
        Pt lower{x,.542,z};
        if((eye-lower).size()<420.)population.lifts.push_back({Axes{lower},-1.,7.36-.542});
    }
    for(auto i:R::platforms){
        auto q=metres(R::stops[i].p);
        for(double s:{-1.,1.}){
            const auto v=q+Pt{s*9.6,.542-q.y,s*9.6};
            if((eye-v).size()<420.)population.lifts.push_back({Axes{v},-1.,q.y-.542});
        }
    }
}
template<class T,class U> int platformSide(const Axes& a,const T& stops,const U& platforms){
    for(auto k:platforms){
        const Pt v=a.base-metres(stops[k].p);
        if(v.dp(v)<4.4)return v.dp(a.x)>0.?1:-1;
    }
    return 0;
}
inline void operate(Streets& population,const civic::Actor& state,double t,Pt eye){
    if(state.kind==Kind::Van||state.kind==Kind::Freight||state.kind==Kind::Bus){
        Rover vehicle;
        vehicle.parts.swap(population.parts);
        const Pt p=metres(state.p),f=metres(state.forward);
        vehicle.run(state,Axes::from(p,f,alongY),(p-eye).size());
        vehicle.parts.swap(population.parts);
    }else if(state.kind==Kind::Tram){
        const auto axis=Axes::from(metres(state.p),metres(state.forward),alongY);
        const auto old=population.identity;
        population.identity=1497;
        population.tram(state,axis,(axis.base-eye).size(),brick,platformSide(axis,R::stops,R::platforms));
        population.identity=old;
    }else population.addActor(state,t,eye);
}
}
