#pragma once
#include "sure.hpp"      // sine, cosine and the like, the same bits on every processor and compiler (house kit, from ready-6a on)
// How a moored boat lies in moving water. No wave formula in here: the water is asked for through `at(ahead, port, time)`, in metres from the boat's
// middle, and answers with its height against the level at which the boat was placed. From the same time always follows the same pose: nothing is
// remembered from picture to picture, so stills, films and several machines agree.
//   Boats: x forward, y = 0 the water line, z to port, as in shore_use.hpp.
#include "steps.hpp"
#include <algorithm>
#include <cmath>
#include <vector>
namespace civ::afloat {
struct Water {bool wet=false;double height=0,ahead=0,port=0,depth=1e9;};      // slopes: metres up per metre towards the bow and towards port
struct Pose {double rise=0,pitch=0,roll=0;int asked=0;bool aground=false;};     // pitch > 0: bow up, roll > 0: port side up; radians
struct Craft {double length=6,beam=2,draught=.3;int size=0;double lag=-1;};      // size: 0 skiff, 1 workboat, 2 barge, 3 ferry; lag >= 0: this hull's own, seconds, instead of its size's
constexpr double most=1.4,tilt=.30;                                             // the box in the tree leaves room for this much and no more
// Weight and inertia: a hull answers the mean of what its length and beam lie on, and a heavier one also the mean of now and a moment ago.
// The moment is half the period of the shortest carried wave for a workboat, so such chop hardly lifts it, while a swell of 4 to 5 s does.
inline double lag(int size){constexpr double s[4]={0,.80,1.10,.95};return s[std::clamp(size,0,3)];}
template<class At>Pose pose(const Craft& h,double time,At at){
    const double a=.38*h.length,b=.42*h.beam;const double spot[5][2]={{0,0},{a,0},{-a,0},{0,b},{0,-b}};const double late=h.lag>=0?h.lag:lag(h.size);const int times=late>0?2:1;Pose r;double up=0,nod=0,lean=0,bed=-1e9;
    for(int k=0;k<times;++k){Water w[5];for(int i=0;i<5;++i){w[i]=at(spot[i][0],spot[i][1],time-k*late);++r.asked;if(!w[i].wet)return Pose{0,0,0,r.asked,false};}      // dry or not known here: it lies as it was placed
        up+=(2*w[0].height+w[1].height+w[2].height+w[3].height+w[4].height)/6;double s=0,t=0;for(const Water& q:w)s+=q.ahead/5,t+=q.port/5;
        nod+=.7*(w[1].height-w[2].height)/(2*a)+.3*s;lean+=.6*(w[3].height-w[4].height)/(2*b)+.4*t;if(!k)bed=w[0].height-w[0].depth;}
    r.rise=std::clamp(up/times,-most,most);r.pitch=std::clamp(sure::atan(nod/times),-tilt,tilt);r.roll=std::clamp(sure::atan(lean/times)*.85,-tilt,tilt);
    if(r.rise-h.draught<bed+.03){r.rise=std::min(most,bed+.03+h.draught);r.pitch*=.25;r.roll*=.25;r.aground=true;}return r;                             // not enough water: the keel touches the ground
}
struct Frame {P at,u,v,w;P out(P q)const{return at+u*q.x+v*q.y+w*q.z;}};
inline Frame frame(P at,double spin,const Pose& q){
    const double c=sure::cos(spin),s=sure::sin(spin);const P side{s,0,c},u{c*sure::cos(q.pitch),sure::sin(q.pitch),-s*sure::cos(q.pitch)},n=side.cross(u);
    return {at+P{0,q.rise,0},u,n*sure::cos(q.roll)-side*sure::sin(q.roll),side*sure::cos(q.roll)+n*sure::sin(q.roll)};
}
// A rope keeps its length: it hangs deeper when its ends come closer, and is straight when they pull. sag: how deep it hangs in still water
struct Rope {double length=0;};
inline Rope rope(P a,P e,double sag){const double d=std::max(.3,(e-a).size());return {d*(1+8./3*sag*sag/(d*d))};}
inline double hangs(const Rope& r,P a,P e){const double d=(e-a).size();return d>=r.length?.004:std::sqrt(3*d*(r.length-d)/8);}
template<class Kit>void draw(Kit& b,const Rope& r,P a,P e,double thick,int mat){const int n=10;const double s=hangs(r,a,e);P last=a;for(int i=1;i<=n;++i){const double t=double(i)/n;const P p=a+(e-a)*t-P{0,4*s*t*(1-t),0};b.rod(last,p,thick,mat);last=p;}}
// A gangway: two rails and treads, hinged on land at `a`; its other end lies loose on the gunwale at `e` and slides there. Its length never changes
template<class Kit>void gangway(Kit& b,P a,P e,double length,double wide,int mat){
    const P d=e-a,u=d.unit(),w=u.cross(P{0,1,0}).unit(),v=w.cross(u);const auto beam=[&](double x,double y,double z,double hx,double hy,double hz){auto& q=b.put(Box,a+u*x+v*y+w*z,{hx,hy,hz},mat);q.u=u;q.v=v;q.w=w;};
    for(int s:{-1,1})beam(length/2,.02,s*(wide/2-.04),length/2,.045,.03);const int n=std::max(3,int(length/.22));for(int i=0;i<n;++i)beam(length*(i+.5)/n,.078,0,length/n/2-.006,.013,wide/2);
    for(int i=1;i<n;i+=2)beam(length*(i+.5)/n,.104,0,.015,.013,wide/2-.03);                                                                            // cleats against slipping
}
}
