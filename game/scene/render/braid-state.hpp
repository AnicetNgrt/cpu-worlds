#pragma once
#include <cmath>
#include <cstdint>
#include <algorithm>
#include <array>
#include <cstring>
// A sliding local box in the dense inner belt. Distances in SI metres.
// The azimuthal width divides the orbit exactly, including the 2π seam.
namespace braid {
inline constexpr double pi=3.14159265358979323846;
inline constexpr double gm=1.145e15,ring=25e6,G=6.67430e-11;
inline constexpr double freq=0.0002707027890510181; // sqrt(gm / ring^3)
inline constexpr double shear=1.5*freq;
inline constexpr int repeat=1<<18;
inline constexpr double ly=2*pi*ring/repeat,lx=.75*ly;
inline constexpr int count=32768;
inline constexpr double radius=1.5,grainDensity=880,diameter=2*radius;
inline constexpr double mass=(4*pi/3)*grainDensity*radius*radius*radius;
inline constexpr double sigma=count*mass/(lx*ly);
inline constexpr double optical=count*(pi*radius*radius)/(lx*ly);
inline constexpr double critical=4*pi*pi*G*sigma/(freq*freq);
inline constexpr double speed=40,dt=20,interval=dt/speed;
inline constexpr uint32_t magic=0x31445242,command=0x31425250;
inline double wrap(double x,double side){return x-side*std::floor(x/side+.5);}
inline double slide(double t){return wrap(shear*t*lx,ly);}
// The high nibble identifies the size spectrum. Keep the 6-byte position
// stream and recover each body's radius from its permanent particle index.
// Quantile sampling dN/dr proportional to r^-3 preserves the same projected
// area. Bulk density then follows from the reference mass per square metre.
inline int spectrum(uint32_t source){return int(source>>28);}
inline constexpr uint32_t highFlight=0x08000000u;
inline double heightScale(uint32_t trajectory){return trajectory&highFlight ? 2.:1.;}
inline constexpr double ratio[4]={1.,3.,6.,6.5};
inline double radiusFor(int i,int spec){
    if(spec<1||spec>3)return radius;
    uint32_t k=uint32_t(i);
    k=(k*17749u+14473u)&32767u;
    k^=k>>7;
    k=(k*23369u+127u)&32767u;
    k^=k>>9;
    k=(k*25115u+13839u)&32767u;
    double u=(k+.5)/count;
    double q=1.-1./(ratio[spec]*ratio[spec]);
    return radius*std::sqrt(q/((1.-u*q)*(2*std::log(ratio[spec]))));
}
struct Grain {
    uint16_t x,y;
    int16_t z;
    double radial()const{return (x*(1./65536)-.5)*lx;}
    double along()const{return (y*(1./65536)-.5)*ly;}
    double height()const{return z*(1./1024);}
};
struct Header {
    uint32_t tag,bytes,epoch,n;
    uint64_t collisions;
    double seconds;
    float shift,rate,density,depth;
    float radialDispersion,verticalDispersion,rmsHeight,stability;
    float dissipation,contrast,peakImpact,momentum;
    uint32_t hits,trajectory;
    double timeStep;
};
struct Packet {
    Header header;
    Grain p[count];
};
static_assert(sizeof(Grain)==6&&sizeof(Header)==96&&sizeof(Packet)==196704);
}
