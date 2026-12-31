#pragma once
#include "nightfall.hpp"
#include "ringshine.hpp"
// Light that a world has at night without its suns, for the meter of the eye. Vesper is not in it, and its glowing air keeps its light at night (convection.hpp), until its ground is lit by that glow too: else a player cannot see where to step. Counted only as far as the sun is missing, so the day stays as it is.
namespace peri::nightfall {
inline float ownLight(const Camera& c){
    if(c.nearBody!=1)return 0.f;
    const double far=std::sqrt(c.nearEye[0]*c.nearEye[0]+c.nearEye[1]*c.nearEye[1]+c.nearEye[2]*c.nearEye[2]);
    const float inside=float(std::clamp((1.-(far-::world[1].radius))/.7,0.,1.));      // in the air among the clouds; from 1,000 km up the eye is in dark space and sees the stars
    if(inside<=0.f)return 0.f;
    const V up=norm(V(float(c.nearEye[0]),float(c.nearEye[1]),float(c.nearEye[2])));
    const float missing=1.f-left(dot(up,key())).v[0];
    if(missing<=0.f)return 0.f;
    if(!ephemeris::enabled())return 0.f;
    const auto suns=ephemeris::at(1,c.preciseTime());const auto& ring=ringshine::Table::get();      // Aurelia: its ring, lit by both suns
    return 2.f*inside*missing*std::max(0.f,(ring.read(up,ringAxis(),key())*float(suns.mainFlux)+ring.read(up,ringAxis(),lightVector(suns.amber))*float(.112*suns.amberFlux)).v[0]);
}
}
