#pragma once
// Plates of a ship's hull used again as roof and wall: the materials Sheet .. SheetBare on thin flat boxes. wall.hpp has no surface for them, so they looked like plain brown boards.
// This one knows the plate's own size: rivets run along its real edges, the sheet sinks in between the frames, paint goes at edges and rivets first, rust runs down from them,
// one plate in six carries a riveted patch. Three or four paints per house. PERI_CIV_HULLPLATE=1; without it nothing here is called.
// Everything finer than the pixel fades into its mean, so near and far agree.
#include <cmath>
#include <cstdlib>
#include "../../structure/skin.hpp"
namespace civ::hullplate {
using namespace skin;
inline bool on(){static const bool q=[]{const char* v=std::getenv("PERI_CIV_HULLPLATE");return v&&*v&&*v!='0';}();return q;}
inline bool takes(const Solid* q,int mat){return on()&&q&&q->kind==Box&&mat>=Sheet&&mat<=SheetBare&&q->h.z<=.02&&std::min(q->h.x,q->h.y)>.12;}      // bar(): u and v along the plate, w through it
inline P paintOf(unsigned house,int n){                             // 0 field, 1 band, 2 repaired with, 3 primer
    static const P set[7][3]={{{.46,.44,.385},{.30,.115,.065},{.25,.31,.32}},{{.20,.275,.30},{.47,.44,.37},{.34,.26,.13}},{{.37,.155,.085},{.43,.41,.36},{.22,.25,.25}},{{.225,.29,.225},{.43,.40,.33},{.36,.17,.10}},
        {{.45,.325,.145},{.20,.24,.26},{.42,.40,.35}},{{.36,.375,.365},{.42,.27,.10},{.20,.27,.29}},{{.125,.17,.21},{.43,.40,.34},{.35,.15,.085}}};
    if(n==3)return {.235,.105,.065};return set[int(rnd(int(house%9973u),61,187)*6.999)][n];
}
struct Look {P colour;double h=0,rough=.6,metal=.05;};
// a, b: metres from the middle of the plate, b upwards; A, B: its half sizes. Height in metres and the look of the paint
inline Look at(double a,double b,double A,double B,int mat,unsigned house,unsigned id,double age,double px,bool paint){
    const double left=a+A,right=A-a,low=b+B,high=B-b,side=std::min(left,right),flat_=std::min(low,high),edge=std::min(side,flat_);const auto r=[&](int k){return rnd(int(id%100003u),k,61);};
    Look l;const double kp=keep(.5,px),kr=keep(.022,px);const int bays=std::max(1,int(std::lround(2*A/.62)));const double bay=2*A/bays,f=left/bay-std::floor(left/bay);
    // Sheet sinks in between the frames behind it, each bay a little differently; rare dents.
    l.h=-(.004+.007*rnd(int(id%100003u),7+int(left/bay),62))*(1-std::cos(2*M_PI*f))*.5*(1-std::cos(M_PI*std::min(1.,flat_/std::min(.35,B))))*.5*kp;
    const double dent=soft((noise(a/.42+r(1)*9,b/.36,id%977u)-.80)*6)*keep(.4,px);l.h-=.010*dent*age;
    const auto rivets=[&](double along_,double span,double off){const int n=std::max(2,int(std::lround(span/.105)));const double step=span/n,x=along_-(std::floor(along_/step)+.5)*step;return std::hypot(x,off);};
    double d=std::min({rivets(left,2*A,low-.042),rivets(left,2*A,high-.042),rivets(low,2*B,side-.036)});
    for(int i=1;i<bays;++i)d=std::min(d,rivets(low,2*B,left-i*bay));                                  // one row on every frame
    // A patch: a smaller plate over a hole, with its own ring of rivets and its own paint.
    const bool has=r(3)<.17&&A>.45&&B>.36;double in=-1;if(has){const double pa=.17+.14*r(4),pb=.13+.10*r(5),ca=(A-pa-.12)*(2*r(6)-1),cb=(B-pb-.12)*(2*r(7)-1),x=a-ca,y=b-cb;in=std::min(pa-std::abs(x),pb-std::abs(y));
        if(in>0){d=std::min(rivets(x+pa,2*pa,pb-std::abs(y)-.028),rivets(y+pb,2*pb,pa-std::abs(x)-.028));l.h+=.008*std::min(1.,in/.004)*kp;}}
    const double dome=std::max(0.,1-(d/.0115)*(d/.0115));l.h+=.0065*std::sqrt(dome)*kr;
    if(!paint)return l;
    // Which paint: the band runs along the whole ship, one plate in nine came from another ship, one in twelve is only primed.
    P c=mat==SheetRed?paintOf(house,1):r(8)<.11?paintOf(house,2):paintOf(house,0);const bool primed=r(9)<.075;if(primed)c=mix(c,paintOf(house,3),.8);if(in>0)c=r(10)<.4?paintOf(house,3):r(10)<.7?paintOf(house,2):mix(c,P{.33,.335,.33},.7);
    c=c*(1+.26*(r(11)-.5)+.20*grain(a,b*.45,.8,6,px,id%977u+5));const double chalk=std::clamp((.12+.30*age)*(1+1.3*grain(a,b*.5,.9,4,px,id%977u+9)),0.,.6);c=mix(c,{.46,.44,.40},chalk*.5);
    // Paint goes in flakes: at the edges, round the rivets and in patches; a rim of primer shows between paint and rust.
    const double patchy=soft((noise(a/.55+r(12)*7,b/.42,id%977u+20)-.60+.22*(r(13)-.5))*4),n=.55*noise(a/.055,b/.045,id%977u+21)+.30*noise(a/.019,b/.016,id%977u+22)+.15*noise(a/.006,b/.006,id%977u+23),kf=keep(.05,px);
    const double amount=age*(1.05*std::exp(-edge/.018)+.75*std::exp(-d/.012)*keep(.03,px)+.62*patchy*keep(.45,px)+.62*.16*(1-keep(.45,px))+.10),x=amount-n*.95+.12,bare=kf*soft(x*7)+(1-kf)*std::clamp(amount*.55,0.,.8),rim=kf*std::max(0.,soft((x+.07)*7)-soft(x*7));
    // Water takes the rust down from the rivets and from under the plate above.
    double run=0;const double kw=keep(.04,px);{const int col=int(std::floor(left/.105));for(int q=-1;q<=1;++q){const int i=col+q;const double s=rnd(i,int(id%100003u),63);if(s>.16+.30*age)continue;const double top=high-.05,L=.12+.75*rnd(i,int(id%100003u),64)*s*3,w=.007+.016*std::min(1.,top/L),m=left-(i+.5)*.105-.010*(noise(b/.09,i,65)-.5);if(top>0&&top<L)run=std::max(run,(1-top/L)*soft(1.4-std::abs(m)/w));}run=kw*run+(1-kw)*.07;}
    const P rust=mix({.225,.098,.045},{.105,.054,.036},soft(.5+1.6*grain(a,b,.07,4,px,id%977u+30)));
    c=mix(c,{.225,.105,.055},.62*run);c=mix(c,paintOf(house,3),.75*rim);c=mix(c,rust,bare);
    // Dark line where the next plate laps over; dirt lies above the lower edge.
    const double lap=keep(.02,px)*std::exp(-edge/.006)+(1-keep(.02,px))*std::min(1.,.006/std::max(.05,B));c=c*(1-.55*lap)*(1-.20*std::exp(-low/.07)*keep(.07,px));if(in>-.012&&in<0)c=c*(1-.45*keep(.012,px));
    l.colour=c;l.rough=.44+.22*chalk+.34*bare;l.metal=mat==SheetBare&&!bare?.25:.04*(1-bare);return l;
}
// local, n: hit point and outward normal in the frame of the box's own axes. A pixel seen at a low angle asks a little past the edge too: it gets the edge, else the dark lap line grows without end and the colour falls below 0.
inline Surface surface(const Solid& q,P local,P n,double px,unsigned house,const Weather& w){
    Surface s;s.flat=s.normal=n;const P o=local-q.c;const double up=q.v.y<0?-1:1,a=std::clamp(o.dot(q.u),-q.h.x,q.h.x),b=std::clamp(o.dot(q.v)*up,-q.h.y,q.h.y);const unsigned id=unsigned(int(std::lround(q.c.x*16))*73856093)^unsigned(int(std::lround(q.c.y*16))*19349663)^unsigned(int(std::lround(q.c.z*16))*83492791);
    const double age=std::clamp(w.age+.25*(rnd(int(house%9973u),71,3)-.5),.1,1.);const Look l=at(a,b,q.h.x,q.h.y,q.mat,house,id,age,px,true);
    s.colour=l.colour;s.rough=std::min(1.,l.rough);s.metal=l.metal;
    if(std::abs(n.dot(q.w))<.7){s.colour=s.colour*.6;return s;}                                      // the thin rim of a plate
    const double e=std::max(.0015,.5*px);if(px<.09){const Look x=at(a+e,b,q.h.x,q.h.y,q.mat,house,id,age,px,false),y=at(a,b+e,q.h.x,q.h.y,q.mat,house,id,age,px,false);double da=-(x.h-l.h)/e,db=-(y.h-l.h)/e;const double lean=std::hypot(da,db);if(lean>1.1){da*=1.1/lean;db*=1.1/lean;}s.normal=(n+q.u*da+q.v*(db*up)).unit();}
    const double top=n.y;if(top>.35)s.colour=mix(s.colour,w.stone*.8,.35*w.dust*std::min(1.,(top-.35)*2)*(.6+.8*noise(o.x/1.9,o.z/1.9,34)));
    return s;
}
}
