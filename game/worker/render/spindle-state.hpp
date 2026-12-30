#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
// The two-body co-rotating frame. +y on the line from sea to lunar anchor.
// x and z match the generator's tangential chart on Pelagos. Lengths in m.
namespace spindle {
constexpr double pi=3.141592653589793238;
constexpr double D=21377558.32643195;
constexpr double sea=10007790.;
constexpr double moon=1427683.174;
constexpr double span=D-sea-moon;
constexpr double muA=9.80665*sea*sea;
constexpr double muB=2.716*moon*moon;
constexpr double omega2=(muA+muB)/(D*D*D);
constexpr double centre=D*muB/(muA+muB);
constexpr double omega=.00031796685304709426;
constexpr double si=40.;
constexpr int count=256,shuttles=12;
constexpr uint32_t magic=0x3154464c; // LFT1
struct Vec{
    double x,y,z;
    Vec operator+(Vec r)const{return {x+r.x,y+r.y,z+r.z};}
    Vec operator-(Vec r)const{return {x-r.x,y-r.y,z-r.z};}
    Vec operator*(double k)const{return {x*k,y*k,z*k};}
    double dot(Vec r)const{return x*r.x+y*r.y+z*r.z;}
    double length()const{return std::sqrt(dot(*this));}
};
constexpr Vec up={.5613363236699855,.6081143506424843,-.5613363236699855};
constexpr Vec side={-.7071067811865476,0,-.7071067811865476};
constexpr Vec pole={.4300017810761546,-.793849441986747,-.4300017810761546};
constexpr Vec origin={-17.e6,-10.e6,36.e6};
inline Vec global(Vec p){return origin+side*p.x+up*(p.y+sea)+pole*p.z;}
inline Vec local(Vec p){p=p-origin;return {side.dot(p),up.dot(p)-sea,pole.dot(p)};}
inline double position(double k){
    const double t=k/count;
    return span*(.23*t+.385*(1.-std::cos(pi*t)));
}
struct Knot{
    float x,y,z; // displacement from position(i)
    float dx,dy,dz; // SI velocity
    float area,load; // square metres and gigapascals
};
struct Snapshot {
    uint32_t tag,seq,format,stations;
    double seconds,stress,deflection,forceA,forceB,wind;
    Knot p[count+1];
};
static_assert(sizeof(Snapshot)==64+32*(count+1));
struct Cabin{double s,v,a;};
inline Cabin schedule(int id,double t){
    // Separate ascent and return guideways. Stop 240 s at each terminal.
    constexpr double duration=6800.,wait=240.,half=duration+wait;
    double remain=std::fmod(t+2*half*id/shuttles,2*half);
    const bool reverse=remain>=half;
    if(reverse)remain-=half;
    const double rate=pi/duration;
    const double elapsed=std::min(remain,duration);
    const double approach=std::min(elapsed,duration-elapsed);
    constexpr double release=8.,join=28.75,interval=join-release;
    if(approach<join){
        // Keep the car on its bearing through the final eight seconds
        // of the transfer plate's travel. Match position, velocity and
        // acceleration to the unmodified cruise at the other end.
        const bool lunar=reverse!=(elapsed>duration*.5);
        if(approach<=release)return {lunar?span-55.:55.,0.,0.};
        const double x=span*.5*(1.-std::cos(rate*join))-55.;
        const double v=span*.5*rate*std::sin(rate*join)*interval;
        const double a=span*.5*rate*rate*std::cos(rate*join)*interval*interval;
        const double b=10*x-4*v+.5*a,c=-15*x+7*v-a,d=6*x-3*v+.5*a;
        const double h=(approach-release)/interval;
        const double height=55.+h*h*h*(b+h*(c+h*d));
        const double speed=h*h*(3*b+h*(4*c+h*5*d))/interval;
        const double accel=h*(6*b+h*(12*c+h*20*d))/(interval*interval);
        return {lunar?span-height:height,reverse?-speed:speed,lunar?-accel:accel};
    }
    const double u=elapsed*rate;
    const double amp=span*.5*(reverse?-1.:1.);
    return {span*.5-amp*std::cos(u),amp*rate*std::sin(u),amp*rate*rate*std::cos(u)};
}
} // namespace spindle
