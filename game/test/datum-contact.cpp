// On x86-64-v4
// c++ -std=c++17 -O2 -march=x86-64-v4 game/test/datum-contact.cpp -o /tmp/datum-contact && /tmp/datum-contact
#ifdef NDEBUG
#error Assertions required
#endif
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
struct Vec {float x,y,z;};
#include "../scene/render/simd.hpp"

namespace peri {
// Execute the production polar endpoint on an actual 48 m radial cell.
// The ray is 1,000 m above a sphere of radius 10,000 km. A low bank
// lies between two genuine datum-height samples. Omitting the ordinary
// secant step would sail straight through the first dry contact.
struct Frame {int id=0;float clearance=1000.f,low=0.f,eye=10001000.f;};
struct Point {V dp;F delta;};
struct Ray {
    F cosine;
    bool exact=false;
    const Frame& frame;
    Ray(const Frame& f,float sea):frame(f){
        const double a=f.clearance,r=f.eye,b=sea;
        cosine=float(-(a*(2*r-a)+b*b)/(2*r*b));
    }
    Point at(F metres)const{
        const F d=metres*(metres+2.f*frame.eye*cosine);
        const F height=d/(sqrtF(frame.eye*frame.eye+d)+frame.eye);
        return {V(0),height};
    }
    F meet(F,F&)const{std::abort();}
};
struct Horizon {
    struct Key {float projection=.0003f;} key;
    struct Interval {F t0=9982.f,t1=10030.f,guess=9995.f,fall=0.f;};
    struct Pressure {
        F atBank;
        F sampleBed(const Frame&,V,F range,F)const{
            return hi(0.f,atBank+2.5f-.5f*absF(range-10005.f));
        }
    } pressure;
};
#define PART_GROUND
#define IN_GROUND inline
#include "../scene/render/polar-endpoint.hpp"
#undef IN_GROUND
#undef PART_GROUND
static void dryBank(){
    Frame f;
    Ray r(f,10020.f);
    Horizon h;
    Horizon::Interval iv;
    const F bank=10000.f;
    h.pressure.atBank=f.clearance+r.at(bank).delta;
    iv.fall=(f.clearance+r.at(iv.guess).delta)/(bank-iv.guess);
    auto bed=[&](F t){return h.pressure.sampleBed(f,V(0),t,1.f);};
    const F result=polarEndpoint(f,h,r,iv);
    for(int i=0;i<16;++i){
        assert(bed(iv.guess).v[i]==f.low&&bed(F(10020.f)).v[i]==f.low);
        assert(bed(bank).v[i]>1.98f&&bed(bank).v[i]<1.99f);
        assert(std::abs(result.v[i]-10000.f)<.01f);
        assert(bed(result).v[i]>f.low);
    }
}
}
int main(){
    peri::dryBank();
    std::puts("The dry 10 km bank remains visible before the analytic water root.");
}
