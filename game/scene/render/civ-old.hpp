#pragma once
#include "civ-switch.hpp"
#include "civ-places.hpp"
#include <cmath>
#include <cstdlib>
#include <vector>
// What was built before us, and where it has to give way.
//   1. PERI_CIV_CLEARS=1: an old settlement is not made at all where one of our places stands (unset or 0: as before): never anything old beneath anything new. No names, no list: a place that is in the index clears its own ground.
//   2. PERI_CIV_BEHIND=1: see behind().
//   3. PERI_CIV_OLD=0: the old things without a switch of their own are gone everywhere (floating city on Aurelia, wheel station with its dock, the ship Kalyx). Unset or 1: as before.
//      PERI_CIV_OLDCITY=1 keeps the floating city all the same. Its haze is air, not building: it stays when the city goes, unless PERI_CIV_OLDAIR=0.
// The scattered old towns go with PERI_SETTLEMENTS=13, the old fleet with PERI_ARMADA=0.
namespace civold_ground {
struct Zone {int body;double u[3],r;};                             // direction of its middle, metres along the ground
inline const std::vector<Zone>& zones(){
    static const std::vector<Zone> none;static const bool clears=[]{const char* p="1";return p&&*p=='1'&&!p[1];}();if(!clears||!::civ::on()||!civcity::ready())return none;
    static const std::vector<Zone> list=[]{std::vector<Zone> q;constexpr double ground[]={1.e7,1.6e7,1420000.,1.4e7,1.1e7};int b;double m[3],half;
        for(int i=0;civcity::placeAt(i,b,m,half);++i){if(b<0||b>4)continue;const double l=std::sqrt(m[0]*m[0]+m[1]*m[1]+m[2]*m[2]);if(!(l>0)||l-ground[b]>1.e5)continue;      // what flies in orbit clears nothing below it
            q.push_back({b,{m[0]/l,m[1]/l,m[2]/l},half});}
        return q;}();
    return list;
}
// reach: how far the old one spreads round its own middle, metres
template<class P>inline bool cleared(int body,const P& up,double reach){
    constexpr double ground[]={1.e7,1.6e7,1420000.,1.4e7,1.1e7};
    for(const Zone& z:zones())if(z.body==body){const double x=up.x-z.u[0],y=up.y-z.u[1],w=up.z-z.u[2],r=(z.r+reach)/ground[body];if(x*x+y*y+w*w<r*r)return true;}
    return false;
}
// PERI_CIV_BEHIND=1: a packet that an old building fills is still asked for our city, which may stand in front of it (without it: missing packets, "speckles"). Unset or 0: as before.
inline bool behind(){static const bool q=[]{const char* p="1";return ::civ::on()&&p&&*p=='1'&&!p[1];}();return q;}
inline bool gone(){static const bool q=[]{const char* p="0";return ::civ::on()&&p&&*p=='0'&&!p[1];}();return q;}
inline bool cityGone(){static const bool q=[]{const char* p="0";return gone()&&!(p&&*p=='1'&&!p[1]);}();return q;}
inline bool airGone(){static const bool q=[]{const char* p="0";return cityGone()&&p&&*p=='0'&&!p[1];}();return q;}
}
