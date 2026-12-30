#pragma once
// Ways that nobody paved: gravel roads and trodden earth. By rule, nothing stored. x, z: the place's own level axes, t: metres across the way.
// Patterns hang on x and z only, so they run on over joints, bends and forks, whatever number a piece of way has; t says how much is walked and where the way ends.
// cover: 1 = way, 0 = the land behind shows. Its border is ragged up close and a soft band from afar, with the same mean, so there is no kerb and no line.
// Whatever is finer than the pixel goes into its mean: every pattern is centred, only its strength fades.
#include "civ/worlds/engine/sett.hpp"
namespace civ::track {
using namespace wall::part;using skin::rnd;using skin::noise;using skin::keep;using sett::wave;using sett::Wave;
enum Kind {None,Gravel,Earth,Yard};                               // Yard: a whole rectangle of earth with its own trodden lines, nothing shows through
constexpr double bank=.9;                                         // the way's soil runs on this far past its width and down into the land
struct Track {double half=1;int kind=Earth;double use=.6,shade=.3,walked=0;};      // walked: only for a Yard, from tread()
struct Point {P colour;double rough=.95,x=0,z=0,lost=0,cover=1;};      // x, z: slope of the surface
inline double bell(double x){return std::exp(-x*x);}
// One layer of stones: at most one in each cell, `share` of the cells have one. in: 0..1 inside a stone, tone: its own number.
struct Pebble {double in=0,tone=.5,s=0,t=0;};
// The cells are turned, each layer by its own angle, and stones lie anywhere in them and are of very different size, so no rows show.
inline Pebble pebble(double x_,double z_,double size,double share,unsigned k){
    const double turn=.61+1.7*(k%7),C=std::cos(turn),S=std::sin(turn),s=x_*C+z_*S,t=z_*C-x_*S;
    const int i=int(std::floor(s/size)),j=int(std::floor(t/size));Pebble r;
    for(int a=-1;a<=1;++a)for(int b=-1;b<=1;++b){
        const int m=i+a,n=j+b;if(rnd(m,n,k)>=share)continue;
        const double g=rnd(m,n,k+1),ra=size*(.17+.36*g*g+.05*g),rb=ra*(.6+.4*rnd(m,n,k+2)),w=6.2832*rnd(m,n,k+3),c=std::cos(w),e=std::sin(w),x=s-(m+.5+.92*(rnd(m,n,k+4)-.5))*size,y=t-(n+.5+.92*(rnd(m,n,k+5)-.5))*size;
        const double u=(x*c+y*e)/ra,v=(y*c-x*e)/rb,q=1-u*u*u*u-v*v*v*v;if(q<=r.in)continue;      // blunt, not round
        r.in=q;r.tone=rnd(m,n,k+6);r.s=-(4*u*u*u*c/ra-4*v*v*v*e/rb);r.t=-(4*u*u*u*e/ra+4*v*v*v*c/rb);
    }
    const double a=r.s*C-r.t*S;r.t=r.s*S+r.t*C;r.s=a;return r;
}
// Mean share of ground under pebble() for a given share of cells, measured by track_test.cpp.
inline double covered(double share){return share*(.3125-.0210*share);}
// How much is walked or driven: a wandering foot path, or two wheel tracks.
inline double worn(const Track& q,double x_,double z_,double t,double pt){
    const double m=.22*q.half*(noise(x_/6.5,z_/6.5,61)-.5)*2;
    if(q.kind==Gravel){const double w=.24,x=std::hypot(w,.5*pt),g=w/x;return std::min(1.,q.use*1.25*g*(bell((t-m*.4-.78)/x)+bell((t-m*.4+.78)/x)));}
    const double w=std::max(.28,.42*q.half),x=std::hypot(w,.5*pt);return std::min(1.,q.use*1.35*w/x*bell((t-m)/x));
}
// Yard: how much is walked at x, z when people keep to these lines (x0, z0, x1, z1 each). Lines wander a little and widen where they end.
template<class Lines> double tread(const Lines& lines,double x,double z,double px){
    double best=0;const double a=x+.5*(noise(x/2.1,z/2.1,71)-.5),b=z+.5*(noise(x/2.1,z/2.1,72)-.5);
    for(const auto& l:lines){const double dx=l[2]-l[0],dz=l[3]-l[1],n=std::max(1e-6,dx*dx+dz*dz),t=std::clamp(((a-l[0])*dx+(b-l[1])*dz)/n,0.,1.),d=std::hypot(a-l[0]-dx*t,b-l[1]-dz*t),end=std::min(t,1-t)*std::sqrt(n),w=std::hypot(.42+.35*std::exp(-end/.8),.5*px);best=std::max(best,.42/std::hypot(.42,.5*px)*bell(d/w));}
    return best;
}
inline double cover(const Track& q,double x,double z,double t,double px){
    if(q.kind==Yard)return 1;const double edge=q.half+.55*(noise(x/2.3,z/2.3,62)-.5)*keep(2.3,px)+.30*(noise(x/.7,z/.7,63)-.5)*keep(.7,px)-.05,k=keep(.09,px),wide=std::hypot(.62,px);
    const double c=(edge-std::abs(t))/wide,n=.75*(wave(x,z,.16,64).h-.5)*keep(.16,px)+.55*(wave(x,z,.055,65).h-.5)*k,sharp=1-.62*k;
    const double whole=q.half+.11+.16*noise(x/.42,z/.42,66)*keep(.42,px)+.08*wave(x,z,.16,64).h*keep(.16,px),firm=skin::soft(std::clamp((whole-std::abs(t))/std::hypot(.05,px),0.,1.));      // never the hollow under the way
    return std::max(firm,skin::soft(std::clamp(.5+(c+n)/sharp,0.,1.)));
}
inline Point at(const Track& q,double x,double z,double t,double px,const Weather& w){
    px=std::max(px,1e-5);constexpr unsigned k=700;Point r;r.cover=cover(q,x,z,t,px);if(r.cover<=0)return r;
    const double go=q.kind==Yard?q.walked:worn(q,x,z,t,px),side=1-go;const bool yard=q.kind==Yard;const P soil=yard?mix(w.stone*.75,P{.16,.12,.085},.35):sett::soilOf(w),stone=mix(w.stone,{.255,.250,.235},.45);
    // Trodden soil is dense, dry and pale; beside the path it stays loose, dark and full of humus.
    const P packed=yard?mix(soil*1.32,stone*.95,.20):mix(soil*1.55,stone*.75,.22),loose=soil*(yard?.80:.92);const double few=yard?.34*(1-.6*go):1;      // a yard is swept
   P body=mix(loose,packed,go);
    const double big=noise(x/1.7,z/1.7,k+1)-.5,mid=noise(x/.42,z/.42,k+2)-.5;const Wave step=wave(x,z,.21,k+3),grit=wave(x,z,.016,k+4),lump=wave(x,z,.05,k+5);
    const double kb=keep(1.7,px),km=keep(.42,px),ks=keep(.21,px),kg=keep(.016,px),kl=keep(.05,px);
    body=body*(1+.26*big*kb+.22*mid*km+.20*(step.h-.5)*ks+.34*(grit.h-.5)*kg+.22*(lump.h-.5)*kl);
    const double a=.020*(.5+.5*side),b=.0022,c=.006*(.35+.65*side);
    r.x=a*step.s*ks+b*grit.s*kg+c*lump.s*kl;r.z=a*step.t*ks+b*grit.t*kg+c*lump.t*kl;
    // Stones: rough gravel rolled aside by wheels, or what lies in the ground anyway.
    struct Layer {double size,share,high;};const bool g=q.kind==Gravel;const Layer layer[3]={g?Layer{.021,.92-.30*go,.004}:Layer{.019,(.22+.20*side)*few,.003},g?Layer{.042,.90-.45*go,.008}:Layer{.052,(.20+.18*side)*few,.007},g?Layer{.085,.34-.28*go,.014}:Layer{.19,(.12+.09*side)*few*.7,.019}};
    double lost=0;
    for(int i=0;i<3;++i){
        const Layer& l=layer[i];const double kp=keep(l.size,px),mean=covered(l.share);Pebble p;if(kp>0)p=pebble(x,z,l.size,l.share,k+20+unsigned(i)*9);
        const double in=std::clamp(p.in*3,0.,1.),there=kp*in+(1-kp)*mean;P tone=stone*((i?1.02:1.08)*(1+.55*(p.tone-.5)*kp));
        tone=mix(tone,body,.25+.25*go);                           // dust and mud on them
        body=mix(body,tone,there);const double rise=l.high*(1-.5*go);
        if(in>0){r.x=r.x*(1-in*kp)+rise*std::clamp(p.s,-90.,90.)*kp*(1-p.in);r.z=r.z*(1-in*kp)+rise*std::clamp(p.t,-90.,90.)*kp*(1-p.in);}
        lost+=(1-kp*kp)*mean*(i?.09:.13);
    }
    // Low green keeps to the middle strip of a road and to the sides, more in the shade.
    const double rest=side*side,green=std::clamp((g?.20:.16)*rest*(.6+.8*q.shade)*(1+1.6*(noise(x/.35,z/.35,k+7)-.5)*keep(.35,px)+1.2*(lump.h-.5)*kl),0.,.6);
    r.colour=mix(body,{.085,.105,.038},green);r.rough=.96-.10*go;r.lost=lost+(a*a*30)*(1-ks*ks)*.2+.012*(1-kg*kg)+.006*(1-kl*kl);return r;
}
// For a hit on such a way. local: the hit in the place's axes (y up); t: metres from the middle of the whole way, also on its banks.
inline Surface surface(P local,double t,P ln,double px,const Weather& w,const Track& way,double* shown=nullptr){
    const Point r=at(way,local.x,local.z,t,px,w);if(shown)*shown=r.cover;Surface o;o.flat=ln;o.colour=r.colour;double a=-r.x,b=-r.z;const double lean=std::hypot(a,b);if(lean>1.2){a*=1.2/lean;b*=1.2/lean;}
    o.normal=(ln+P{a,0,b}).unit();const double z=r.rough*r.rough;o.rough=std::pow(std::clamp(z*z+r.lost,1e-5,1.),.25);o.metal=0;return o;
}
}
