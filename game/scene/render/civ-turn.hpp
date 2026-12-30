// The axis a body turns about, from the engine's own table (ephemeris.hpp), for local time: PERI_CIV_OWNAXIS=1. Unset or 0: Pelagos' axis for every body, as before.
// Cinder is bound to Pelagos and shares its axis and its chart, so nothing changes on either of them. A body that turned backwards would have its axis reversed, so that the hours still run forwards.
#pragma once
#include "civ-clock.hpp"
#if __has_include("ephemeris.hpp")
#include "ephemeris.hpp"
#else
#include "render/ephemeris.hpp"
#endif
namespace peri::civ {
struct Axis {double q[3];};
inline Axis turnAxis(int body,bool own){
    constexpr ephemeris::Vector p=ephemeris::polar;if(!own||body<0||body>4||body==0||body==2)return {{p.x,p.y,p.z}};
    const auto& o=ephemeris::table[body];const double s=o.spin<0?-1.:1.;return {{o.axis.x*s,o.axis.y*s,o.axis.z*s}};
}
inline double localHour(const double up[3],const double sun[3],int body,bool own){
    if(!own||body<=0||body==2||body>4)return localHour(up,sun);      // the old function itself: the same bits
    const Axis a=turnAxis(body,own);const double* axis=a.q;const auto dot=[](const double* a,const double* b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];};const double k=dot(axis,axis),h=dot(axis,up)/k;double noon[3],turned[3];
    for(int c=0;c<3;++c)noon[c]=up[c]-axis[c]*h;
    for(int c=0;c<3;++c)turned[c]=noon[(c+1)%3]*sun[(c+2)%3]-noon[(c+2)%3]*sun[(c+1)%3];
    return std::fmod(36-std::atan2(dot(axis,turned)/std::sqrt(k),dot(noon,sun))*12/3.14159265358979323846,24.);
}
}
