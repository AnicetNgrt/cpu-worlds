// civ-fine-ground.hpp   THE CLOSE SCALES OF ALL GROUNDS, from about 8 cm down to 1 mm: tufts and blades of grass, crumbs, grains and small stones that catch light.
// A material paints its own large pattern as before and asks here for what lies below it. Every part fades to its own mean before it is finer than a pixel
// (keep), so nothing jumps while zooming, the mean brightness stays, and a coarse pixel costs one comparison.
// a, b: place on the ground in its own metres; px: pixel size there in metres; seed: this piece of ground.
#pragma once
#include <algorithm>
#include <cmath>
namespace peri_fine {
enum Kind {Grass,Soil,Stone,Granite};
struct Fine {double tone=1,da=0,db=0;};      // tone: factor on the colour, mean 1; da, db: slope of the surface along a and b
inline int whole(double x){return int(static_cast<long long>(std::floor(x)));}      // wraps far out instead of overflowing
inline double rnd(int a,int b,unsigned c){unsigned h=unsigned(a)*0x9e3779b1u^unsigned(b)*0x85ebca6bu^c*0xc2b2ae35u;h^=h>>15;h*=0x2c1b3c6du;h^=h>>12;h*=0x297a2d39u;h^=h>>15;return h/4294967296.;}
inline double soft(double x){x=std::clamp(x,0.,1.);return x*x*(3-2*x);}
inline double keep(double size,double px){return soft(1.5-2*px/size);}      // as civ::skin::keep: 1 visible, 0 only its mean
// Smooth noise around 0 with its slope.
struct Wave {double v,x,y;};
inline Wave wave(double x,double y,unsigned k){
    const double fx=std::floor(x),fy=std::floor(y);const int i=whole(fx),j=whole(fy);const double p=x-fx,q=y-fy,u=p*p*(3-2*p),v=q*q*(3-2*q),du=6*p*(1-p),dv=6*q*(1-q);
    const double a=rnd(i,j,k),b=rnd(i+1,j,k),c=rnd(i,j+1,k),d=rnd(i+1,j+1,k),m=a-b-c+d;return {a+(b-a)*u+(c-a)*v+m*u*v-.5,du*(b-a+m*v),dv*(c-a+m*u)};
}
// One layer of stones or crumbs: at most one in each cell, wholly inside it, so that only this cell has to be asked. tall: height as a share of the radius.
inline void stones(Fine& f,double a,double b,double cell,double share,double tall,double k,double px,unsigned seed){
    const double turn=.61*(seed%11),c=std::cos(turn),s=std::sin(turn),x=(a*c+b*s)/cell,y=(b*c-a*s)/cell;const int i=whole(x),j=whole(y);if(rnd(i,j,seed)>share)return;
    const double pick=rnd(i,j,seed+1),r=.13+.23*pick*pick,R=1.38*r,dx=x-i-R-(1-2*R)*rnd(i,j,seed+2),dy=y-j-R-(1-2*R)*rnd(i,j,seed+3),flat=.55+.45*rnd(i,j,seed+4),lie=6.2832*rnd(i,j,seed+6),lc=std::cos(lie),ls=std::sin(lie),ex=dx*lc+dy*ls,ey=(dy*lc-dx*ls)/flat,q0=std::sqrt(ex*ex+ey*ey)/r;if(q0>=1.75)return;
    // Broken, not turned on a lathe: two scales of bulges move the outline and tilt the faces.
    const Wave g1=wave(ex/(1.1*r)+9.1*i,ey/(1.1*r)+5.3*j,seed+7),g2=wave(ex/(.42*r)+3.7*j,ey/(.42*r)+7.7*i,seed+8);const double q=q0*(1+.62*g1.v+.24*g2.v);if(q>=1.25)return;
    const double on=k*std::clamp((1-q)*r*cell/std::max(px,1e-5)+.5,0.,1.),shade=k*(1-on/std::max(k,1e-9))*soft((1.25-q)*4)*.30,own=.80+.55*rnd(i,j,seed+5);
    const double e_=std::min(q,.95),lift=tall*e_*e_*1.25/std::max(q0,1e-3)/r,ux=-lift*ex-tall*(.55*g1.x+.30*g2.x),uy=(-lift*ey-tall*(.55*g1.y+.30*g2.y))/flat,hx=ux*lc-uy*ls,hy=ux*ls+uy*lc;      // flat on top, steep at the rim
    f.tone*=(1-on)*(1-shade)+on*own;f.da=f.da*(1-on)+on*(hx*c-hy*s);f.db=f.db*(1-on)+on*(hx*s+hy*c);
}
// Soft layers from `size` down, each turned against the last so that no grid shows. w: strength of the first, less: of each next one, tilt: slope for the strength of 1.
inline void layers(Fine& f,double a,double b,double size,int n,double w,double less,double tilt,double px,unsigned seed){
    double c=1,s=0;for(int o=0;o<n;++o){const double k=keep(size,px);if(k<=0)return;const Wave q=wave((a*c+b*s)/size+3.7*o,(b*c-a*s)/size-1.9*o,seed+unsigned(o));f.tone+=k*w*q.v;const double t=k*w*tilt;f.da+=t*(q.x*c-q.y*s);f.db+=t*(q.x*s+q.y*c);size*=.45;w*=less;const double z=c*.7986-s*.6018;s=s*.7986+c*.6018;c=z;}}
inline Fine soil(double a,double b,double px,unsigned seed){
    Fine f;const double k0=keep(.080,px);if(k0<=0)return f;
    layers(f,a,b,.080,6,.40,.82,.50,px,seed);
    if(const double k=keep(.0030,px);k>0)stones(f,a,b,.0042,.72,.8,k,px,seed+31);      // sand
    if(const double k=keep(.0080,px);k>0)stones(f,a,b,.0125,.80,.50,k,px,seed+41);      // crumbs
    if(const double k=keep(.0150,px);k>0)stones(f,a,b,.0270,.55,.45,k,px,seed+47);      // clods
    if(const double k=keep(.0240,px);k>0)stones(f,a,b,.0610,.22,.45,k,px,seed+53);      // small stones
    return f;
}
constexpr double GRANITE=.9863;      // mean of the crystals: .17*.46+.35*.91+.48*1.23, seams left to the test
inline Fine stone(double a,double b,double px,unsigned seed){
    Fine f;if(keep(.040,px)<=0)return f;layers(f,a,b,.040,6,.30,.88,.55,px,seed);return f;
}
// Granite: a pavement of crystals 3 to 8 mm wide, each of one mineral: pale feldspar, grey quartz, black mica. The nearest seed owns the point; seeds lie anywhere in their cells, so no grid shows.
inline Fine granite(double a,double b,double px,unsigned seed){
    Fine f;if(keep(.040,px)<=0)return f;layers(f,a,b,.040,2,.22,.80,.50,px,seed);
    constexpr double CELL=.0052;const double k=keep(CELL,px);if(k<=0)return f;const Wave bend=wave(a/.006,b/.006,seed+61);const double x=a/CELL+.35*bend.v,y=b/CELL+.35*bend.x*.4;const int i=whole(x),j=whole(y);double one=9,two=9;int I=0,J=0;
    for(int v=-1;v<2;++v)for(int u=-1;u<2;++u){const double dx=i+u+rnd(i+u,j+v,seed+62)-x,dy=j+v+rnd(i+u,j+v,seed+63)-y,d=dx*dx+dy*dy;if(d<one){two=one;one=d;I=i+u;J=j+v;}else two=std::min(two,d);}
    const double m=rnd(I,J,seed+64),own=rnd(I,J,seed+65),t=m<.17?.36+.20*own:m<.52?.82+.18*own:1.10+.26*own,edge=1-soft((std::sqrt(two)-std::sqrt(one))*CELL/.0004),hair=.10*keep(.0012,px);      // the seam between two crystals is a hair's breadth darker
    f.tone+=k*(t*(1-hair*edge)/(1-.087*hair)/GRANITE-1);f.da+=k*.22*(rnd(I,J,seed+66)-.5);f.db+=k*.22*(rnd(I,J,seed+67)-.5);layers(f,a,b,.0018,2,.12,.8,.4,px,seed+68);return f;
}
// Grass: tufts of some 8 cm, and from some 4 mm a pixel on single blades. The uppermost blade is seen.
constexpr double BLADES=.688;      // mean of the blade picture, from test-ground.cpp
inline Fine grass(double a,double b,double px,unsigned seed){
    Fine f;const double k0=keep(.080,px);if(k0<=0)return f;
    const Wave w1=wave(a/.23,b/.23,seed+71),w2=wave(a/.23+9.1,b/.23+4.7,seed+72);const double x=a+.055*w1.v,y=b+.055*w2.v;
    double size=.080,w=.46;for(int o=0;o<3;++o){const double k=keep(size,px);if(k<=0)break;const Wave n=wave(x/size+3.7*o,y/size-1.9*o,seed+unsigned(o));f.tone+=k*w*n.v;f.da+=k*.35*n.x;f.db+=k*.35*n.y;size*=.45;w*=.80;}
    const double k=keep(.0075,px);if(k<=0)return f;
    // Seven layers of tufts. A tuft fills at most one cell of its layer, so one cell is asked for each layer. Its blades fan out from one root and lie over to one side, neighbours roughly the same way; each has its own heading, length, bend and tone.
    static const double way[7][2]={{.9553,.2955},{-.4161,.9093},{.1700,-.9854},{-.9422,-.3350},{.6216,-.7833},{-.7539,.6570},{.3624,.9320}},wide[7]={.056,.044,.050,.037,.053,.040,.047};
    const double lie=9*w1.v,Lx=std::cos(lie),Ly=std::sin(lie);double open=1,tone=0,da=0,db=0;
    for(int l=0;l<7&&open>.02;++l){
        const double c=way[l][0],s=way[l][1],X=(x*c+y*s)/wide[l]+.37*l,Y=(y*c-x*s)/wide[l]+.71*l;const int i=whole(X),j=whole(Y);const unsigned q=seed+90+16u*unsigned(l);
        const double e=1.9*(rnd(i,j,q+6)-.5),ec=1-.5*e*e*(1-e*e/12),es=e*(1-e*e/6),lx=(Lx*c+Ly*s)*ec-(Ly*c-Lx*s)*es,ly=(Ly*c-Lx*s)*ec+(Lx*c+Ly*s)*es;      // the way this tuft lies, in the layer's own axes
        const double dx=X-std::floor(X)-.5+.20*lx-.08*(rnd(i,j,q)-.5),dy=Y-std::floor(Y)-.5+.20*ly-.08*(rnd(i,j,q+1)-.5),r2=dx*dx+dy*dy;if(r2>.65*.65)continue;
        const double r=std::sqrt(r2),ux=dx/std::max(r,1e-6),uy=dy/std::max(r,1e-6),reach=.44+.20*(ux*lx+uy*ly);if(r>=reach)continue;
        const double n=9+std::floor(6*rnd(i,j,q+3)),at=(std::atan2(dy,dx)/6.283185307179586+.5+.5*(rnd(i,j,q+2)-.5)*r)*n+rnd(i,j,q+4);const int blade=((whole(at)%int(n))+int(n))%int(n);const unsigned own_=q+5+unsigned(blade)*131u;
        const double len=reach*(.45+.55*rnd(i,j,own_)),t=r/len;if(t>=1)continue;
        const double off=(at-std::floor(at)-.5-.36*(rnd(i,j,own_+1)-.5)-.56*(rnd(i,j,own_+4)-.5)*t*t)/n*6.283185307179586,d=r*wide[l]*std::sin(std::clamp(off,-1.5,1.5)),half=.0019*(.60+.80*rnd(i,j,own_+2))*std::sqrt(1-t),p=.5*std::max(px,1e-5),on=open*std::clamp((std::min(d+half,p)-std::max(d-half,-p))/(2*p),0.,1.);if(on<=0)continue;
        const double own=(.66+.62*t)*(.76+.48*rnd(i,j,own_+3))*(1-.05*l)*(1-.12*soft(1-std::abs(d)/std::max(.0005,.6*px))),lean=std::clamp(d/std::max(half,1e-4),-1.,1.)*.34,rise=.24*(1-1.6*t),hx=-rise*ux+lean*uy,hy=-rise*uy-lean*ux;      // up from the root, over, and down to the tip
        tone+=on*own;da+=on*(hx*c-hy*s);db+=on*(hx*s+hy*c);open-=on;
    }
    tone+=open*.46;f.tone+=k*(tone/BLADES-1);f.da=f.da*(1-.5*k)+k*da;f.db=f.db*(1-.5*k)+k*db;return f;
}
inline Fine ground(Kind kind,double a,double b,double px,unsigned seed){
    if(px>=.060)return {};Fine f=kind==Grass?grass(a,b,px,seed):kind==Soil?soil(a,b,px,seed):kind==Granite?granite(a,b,px,seed):stone(a,b,px,seed);f.tone=std::clamp(f.tone,.15,2.2);return f;
}
}
