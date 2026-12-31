#pragma once
#include "nightfall.hpp"
#include "ringshine.hpp"
// Light that a world has at night without its suns, for the meter of the eye. Counted only as far as the sun is missing, so the day stays as it is.
namespace peri::nightfall {
inline float ownLight(const Camera& c){
    if(c.nearBody!=1&&c.nearBody!=3)return 0.f;
    const V up=norm(V(float(c.nearEye[0]),float(c.nearEye[1]),float(c.nearEye[2])));
    const float missing=1.f-left(dot(up,key())).v[0];
    if(missing<=0.f)return 0.f;
    if(c.nearBody==3)return .15f*missing;             // Vesper: its lava, and the ash and gas above that glow with it
    if(!ephemeris::enabled())return 0.f;
    const auto suns=ephemeris::at(1,c.preciseTime());const auto& ring=ringshine::Table::get();      // Aurelia: its ring, lit by both suns
    return 2.f*missing*std::max(0.f,(ring.read(up,ringAxis(),key())*float(suns.mainFlux)+ring.read(up,ringAxis(),lightVector(suns.amber))*float(.112*suns.amberFlux)).v[0]);
}
}
