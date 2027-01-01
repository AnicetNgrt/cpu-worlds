#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace civ::sunpath {
// Angles of the same 48 equidistant points on the sun's daily path.
// Keep the original argument order and double rounding.
struct Orbit {
    double x[48],y[48];
    Orbit(){
        for(int i=0;i<48;++i){
            const double a=i*2*3.14159265358979323846/48;
            x[i]=std::cos(a);y[i]=std::sin(a);
        }
    }
};

template<class P> inline double coverage(P flat,P up,P axis,double lift){
    static const Orbit ring;
    const P e=(std::abs(axis.dot(flat))<.99?axis.cross(flat):axis.cross(up)).unit();
    const P f=axis.cross(e);
    const double c=std::sqrt(std::max(0.,1-lift*lift));
    double day=0,sun=0;
    for(int i=0;i<48;++i){
        const P q=axis*lift+(e*ring.x[i]+f*ring.y[i])*c;
        const double h=q.dot(up);
        if(h<=0)continue;
        day+=h;
        sun+=std::max(0.,q.dot(flat))*std::min(1.,h*4);
    }
    return day>0?std::clamp(1-1.5*sun/day,0.,1.):1;
}

// Daily exposure drives material weathering. It depends only on
// orientation and season, so every parallel face can reuse it.
// The index is a hint. Check every input bit, even on a collision.
template<class P> inline double shade(P flat,P up,P axis,double lift){
    struct Entry {double key[10],shade;bool set;};
    static thread_local Entry entries[32]{};
    const double key[]={flat.x,flat.y,flat.z,up.x,up.y,up.z,axis.x,axis.y,axis.z,lift};
    std::uint64_t x,y,z;
    std::memcpy(&x,key,sizeof x);
    std::memcpy(&y,key+1,sizeof y);
    std::memcpy(&z,key+2,sizeof z);
    const auto tag=(x^(y>>3)^(z>>6))*0x9e3779b97f4a7c15ull;
    Entry& e=entries[tag>>59];
    if(e.set&&std::memcmp(e.key,key,sizeof key)==0)return e.shade;
    e.shade=coverage(flat,up,axis,lift);
    std::memcpy(e.key,key,sizeof key);
    e.set=true;
    return e.shade;
}
}
