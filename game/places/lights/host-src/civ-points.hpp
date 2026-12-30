#pragma once
// Lamps smaller than a pixel, PERI_CIV_POINTS=1. Drawn as the engine draws stars: always, by their light, never by the luck of one ray. After a70b2d80e634ea75e's points-edit.py, version 4 (weights, halo, body and point share the light).
// New here: 1. how much of a lamp can be seen from 144 directions comes from a file made once per place (PERI_CIV_POINTMAKE=FILE makes it, PERI_CIV_POINTFILE=FILE reads it). A lamp that no direction sees, most lamps in rooms, is left out for good.
// 2. Lamps within half a pixel are one point; its light and its visible share are exact sums over its lamps, made once per hour of the town: no dice, nothing flickers. 3. Tube lamps, hours and day as the bodies have them.
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <vector>
namespace civcity { namespace pts {
// What of its lit surfaces a drawn town still shows itself at this distance; the stored light shows the rest. One pixel of a plain full HD view is 25 m wide at 25 km and 56 m at 55 km: there single rays miss most lamp pools.
inline double nearShare(double metres){const double x=std::clamp((55000-metres)/30000,0.,1.);return x*x*(3-2*x);}
inline int off(){static const int k=[]{const char* q=std::getenv("PERI_CIV_POINTDARK");return q?std::atoi(q):0;}();return k;}inline bool black(){return off()&1;}      // only for measuring
constexpr int around=12,cells=around*around;                            // directions: a square of 12 x 12 folded over the ball, y up
struct Bulb {float at[3],glow[3],axis[3];float r,wide,area;int lamp;bool tube;};      // glow: of the body's face; area: what is seen of it from afar, m2; axis: half a tube's length
struct Twig {float mid[3],r;int a,b,left,right,sum;};                  // sum: its place in State::sum, -1: few lamps, added up one by one
struct Sum {float light[3],at[3],wide,share[cells];};                  // light: candela-like, unhidden; at: middle of the light; share: seen from each direction
struct State {double hour;bool dusk;std::vector<Sum> sum;std::vector<float> on;};
struct Store {
    std::vector<Bulb> bulb;std::once_flag one;bool ready=false;int glow=-1;float hours[4][24]{};bool light=false;std::vector<int> root;      // light: a town of a light file, its lamps are the fourth layer
    std::vector<Twig> twig;std::vector<unsigned char> share;int sums=0;
    std::mutex gate;std::vector<std::shared_ptr<const State>> state;
};
inline void way(int i,int j,double& x,double& y,double& z){            // middle of a cell -> direction, not of length one
    x=(i+.5)/around*2-1;z=(j+.5)/around*2-1;y=1-std::abs(x)-std::abs(z);if(y<0){const double k=x;x=(1-std::abs(z))*(k<0?-1:1);z=(1-std::abs(k))*(z<0?-1:1);}
}
struct Four {int at[4];float w[4];};                                   // the four cells round a direction
inline Four four(double x,double y,double z){
    const double k=1/(std::abs(x)+std::abs(y)+std::abs(z));x*=k;z*=k;if(y<0){const double q=x;x=(1-std::abs(z))*(q<0?-1:1);z=(1-std::abs(q))*(z<0?-1:1);}
    const double u=(x+1)*.5*around-.5,w=(z+1)*.5*around-.5;const int i=int(std::floor(u)),j=int(std::floor(w));const double fu=u-i,fw=w-j;
    const auto of=[](int a,int b){                                       // over the edge of the map its neighbour lies mirrored on the same edge
        if(a<0||a>=around){a=std::clamp(a,0,around-1);b=around-1-b;}if(b<0||b>=around){b=std::clamp(b,0,around-1);a=around-1-a;}return std::clamp(b,0,around-1)*around+std::clamp(a,0,around-1);};
    return {{of(i,j),of(i+1,j),of(i,j+1),of(i+1,j+1)},{float((1-fu)*(1-fw)),float(fu*(1-fw)),float((1-fu)*fw),float(fu*fw)}};
}
} }
