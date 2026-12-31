#pragma once
#include "night-ground.hpp"
#include "ringshine.hpp"
// Light that a world has at night without its suns, for the meter of the eye. Vesper is not in it: with an eye that closes for its glowing sky, its ground is too dark to walk on. Counted only as far as the sun is missing, so the day stays as it is.
namespace peri::nightfall {
inline float ownLight(const Camera& c){
    if(c.nearBody<0||c.nearBody==3||c.nearBody>4||!ephemeris::enabled())return 0.f;
    const double far=std::sqrt(c.nearEye[0]*c.nearEye[0]+c.nearEye[1]*c.nearEye[1]+c.nearEye[2]*c.nearEye[2]);
    if(!(far>0.)||!std::isfinite(far))return 0.f;
    const float inside=float(std::clamp((1.-(far-::world[c.nearBody].radius))/.7,0.,1.));      // near the ground or among the clouds; from 1,000 km up the eye is in dark space and sees the stars
    if(inside<=0.f)return 0.f;
    const V up=norm(V(float(c.nearEye[0]),float(c.nearEye[1]),float(c.nearEye[2])));
    const float missing=1.f-left(dot(up,key())).v[0];
    if(missing<=0.f)return 0.f;
    if(c.nearBody!=1)return counted*ground[c.nearBody]*lightOf(nightSky(up,c.nearBody)).v[0];      // the starlit ground round the eye
    const auto suns=ephemeris::at(1,c.preciseTime());const auto& ring=ringshine::Table::get();      // Aurelia: its ring, lit by both suns
    return 2.f*inside*missing*std::max(0.f,(ring.read(up,ringAxis(),key())*float(suns.mainFlux)+ring.read(up,ringAxis(),lightVector(suns.amber))*float(.112*suns.amberFlux)).v[0]);
}
}
