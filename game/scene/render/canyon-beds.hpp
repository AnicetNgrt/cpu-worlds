#pragma once
// The rock of canyon country: beds of unequal strength and thickness, one table for the solver (what stands, what gives way) and for the picture (which bed is at the surface).
// Coordinate: metres above sea level minus the gentle dip and folds of the beds. The table repeats every 2048 m.
#include <cmath>
#include <cstdint>
namespace peri::canyonbeds {
constexpr int COUNT=15;constexpr double PERIOD=2048;
struct Bed{float thick,hard;};      // metres, strength 0..1
constexpr Bed TABLE[COUNT]={{210,.12f},{34,.80f},{150,.20f},{165,1.f},{290,.10f},{22,.62f},{95,.16f},{78,.92f},{330,.08f},{118,.97f},{60,.20f},{16,.60f},{240,.14f},{190,1.f},{50,.30f}};
constexpr double total(){double s=0;for(auto& b:TABLE)s+=b.thick;return s;}
static_assert(total()>2047.9&&total()<2048.1);
// Dip and folds in metres at map place u,v (metres on the range's own plane). Waves are cubic, the same for one number and for a packet of rays.
constexpr float DU=.006f,DV=-.004f,HIGH[3]={34.f,21.f,6.f},FU[3]={1.f/57000,-1.f/48000,1.f/10700},FV[3]={1.f/90000,1.f/33000,1.f/14500};
template<class T> inline T bow(T t){T x=2.f*t-1.f;return (x*x*x-x)*2.598f;}
inline double fold(double u,double v){double s=DU*u+DV*v;for(int k=0;k<3;k++){double t=u*FU[k]+v*FV[k];s+=HIGH[k]*bow(t-std::floor(t));}return s;}
}
