#pragma once
// The round of a boat under way, known to both sides: civ-city.cpp puts the hull there, civ-wash.hpp the wake behind it. Plain numbers only.
// Two straight runs of 2 x half metres, `apart` = 2 x radius from each other, joined by half circles. Everything follows from the time, nothing is remembered.
#include <cmath>
namespace washtrack {
struct Track {double c[3]={0,0,0};float a[3]={1,0,0},o[3]={0,0,1};double half=90,radius=14,speed=2.6,phase=0,length=9.2,beam=2.7;};      // c: middle, metres from the planet's middle; a: along the runs, o: across, both level
struct Spot {double x,z,cx,cz;};                                  // metres along a and o from the middle; direction of travel
inline double round(const Track& t){return 4*t.half+6.283185307179586*t.radius;}
inline Spot at(const Track& t,double time){
    const double L=round(t),H=2*t.half,Q=3.141592653589793*t.radius;double s=t.phase+t.speed*time;s-=std::floor(s/L)*L;
    if(s<H)return {s-t.half,-t.radius,1,0};s-=H;
    if(s<Q){const double w=s/t.radius;return {t.half+t.radius*std::sin(w),-t.radius*std::cos(w),std::cos(w),std::sin(w)};}s-=Q;
    if(s<H)return {t.half-s,t.radius,-1,0};s-=H;const double w=s/t.radius;return {-t.half-t.radius*std::sin(w),t.radius*std::cos(w),-std::cos(w),-std::sin(w)};
}
}
extern "C" __attribute__((weak)) void periCivHulls(double time,int count,const washtrack::Track* all);      // the city tells the renderer which boats are under way in the pictures of this time
