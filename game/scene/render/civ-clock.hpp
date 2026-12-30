// Local solar time on Pelagos: 12 when the main sun stands highest. Vectors in the planet's own axes. Proof: test-ahead.cpp.
#pragma once
#include <cmath>
namespace peri::civ {
inline double localHour(const double up[3],const double sun[3]){
    const double axis[3]={.4300017810761546,-.793849441986747,-.4300017810761546};      // ephemeris::polar: the planet turns about this, not about its y axis
    const auto dot=[](const double* a,const double* b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];};const double k=dot(axis,axis),h=dot(axis,up)/k;double noon[3],turned[3];
    for(int c=0;c<3;++c)noon[c]=up[c]-axis[c]*h;
    for(int c=0;c<3;++c)turned[c]=noon[(c+1)%3]*sun[(c+2)%3]-noon[(c+2)%3]*sun[(c+1)%3];
    return std::fmod(36-std::atan2(dot(axis,turned)/std::sqrt(k),dot(noon,sun))*12/3.14159265358979323846,24.);
}
}
