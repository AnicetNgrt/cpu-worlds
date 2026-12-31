#pragma once
#include "ephemeris.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstdint>

// One clock for both the 3D pressure volumes and the mesh atmosphere.
// Epoch is a worldSecond value at absolute model step zero. Checkpoints
// carry the step/sequence, never a wall-clock sample or a second light.
namespace insolation {
constexpr double interval=32./ephemeris::fast;
inline double epoch(){
    static const double value=[](){
        const char* s=std::getenv("PERI_SOLAR_EPOCH");
        if(!s||!*s)return 0.;
        char* end=nullptr;
        double x=std::strtod(s,&end);
        return (end&&*end==0&&std::isfinite(x))?x:0.;
    }();
    return value;
}
inline double seconds(double completed){return epoch()+interval*completed;}
struct Direction {
    float x,y,z;
    Direction()=default;
    explicit Direction(ephemeris::Vector v):x(float(v.x)),y(float(v.y)),z(float(v.z)){}
    template<typename N> float cosine(const N& n)const{return x*n.x+y*n.y+z*n.z;}
};
struct Budget {float ground,upper;};
struct Drive {
    Direction main,amber;
    float keyFlux,amberFlux,reference;
    bool active;
    explicit Drive(int id,double completed){
        active=ephemeris::enabled();
        auto q=ephemeris::at(id,seconds(completed));
        main=Direction(q.key);amber=Direction(q.amber);
        keyFlux=float(q.mainFlux);amberFlux=float(q.amberFlux*.112);
        const double a=ephemeris::table[ephemeris::index(id)].a;
        // Mean incident flux per unit sphere for the nominal distance.
        // The large scale temperature profile already contains this term.
        reference=float(.25*2.13*1.112/(a*a));
    }
    template<typename N> float power(const N& n)const{
        return keyFlux*std::max(0.f,main.cosine(n))+amberFlux*std::max(0.f,amber.cosine(n));
    }
    // A reduced, two-stream-like boundary closure. Direct and multiply
    // scattered shortwave share a finite grazing path. Strong optical
    // loading returns increasing energy to the high column. Rejected
    // shortwave and surface albedo go to space.
    template<typename N> Budget partition(const N& n,float opacity,float albedo)const{
        const float u=std::max(0.f,main.cosine(n)),v=std::max(0.f,amber.cosine(n));
        auto fraction=[&](float mu){float m=.13f+.87f*mu;return m/(m+opacity);};
        float available=keyFlux*u+amberFlux*v;
        float below=keyFlux*u*fraction(u)+amberFlux*v*fraction(v);
        return {below*(1.f-albedo),.105f*(available-below)+.023f*available};
    }
};
} // namespace insolation
