#pragma once
// Paving of a square, by the stones of sett.hpp. A square has no direction of its own: every part of it is a field with its own courses.
//   border along the houses, rings round wells and trees, slabs before doors, rows of long stones for wheels, a drain at the low point, fields between them.
// All in metres of the place, x east, z north. What people wear down follows the lines they walk, not the middle of the square.
#include "sett.hpp"
#include <array>
#include <vector>
#include <cstdlib>
namespace civ::square {
enum Type {Ring,Apron,Walk,Track,Drain,Types};
struct Part {int type=Ring;double a=0,b=0,c=0,d=0,e=0;};
//   Ring  x z inner outer          Apron  x z dx dz half     the slab before a door, d points into the square
//   Walk  x0 z0 x1 z1 strength     Track  x0 z0 x1 z1 half   half the distance between the wheels      Drain  x z dx dz half
struct Square {
    double x=0,z=0,ux=1,uz=0,along=10,across=8;                       // middle, direction, half sizes along it and across
    int kind=sett::Main,pattern=0;double age=.5,shade=.35;unsigned seed=1;   // pattern: 0 one field, 1 fields between bands, 2 a star in the middle
    std::vector<std::array<double,2>> outline;                       // convex, x z; empty: the rectangle along x across
    double tread=0;                                                  // > 0: a flight of steps, this deep, climbing along u from `along` before the middle
    std::vector<Part> parts;
};
constexpr double border=.95,apron=1.1,wheel=.20,band=.42;
struct Field {sett::Lane lane;double s=0,t=0,us=1,uz=0,stretch=1;bool grate=false;};      // us, uz: direction of s in x, z
inline double wear(const Square& q,double x,double z){
    double w=.10;const double a=x+.7*(skin::noise(x/3.1,z/3.1,q.seed+5)-.5),b=z+.7*(skin::noise(x/3.1,z/3.1,q.seed+6)-.5);
    for(const Part& p:q.parts)if(p.type==Walk){const double dx=p.c-p.a,dz=p.d-p.b,n=std::max(1e-6,dx*dx+dz*dz),k=std::clamp(((a-p.a)*dx+(b-p.b)*dz)/n,0.,1.),d=((a-p.a-dx*k)*(a-p.a-dx*k)+(b-p.b-dz*k)*(b-p.b-dz*k));if(d<9)w+=(1-w)*p.e*std::exp(-d/.85);}
    return std::min(1.,w);
}
// The field a point lies in. `worn` is asked once per look and kept for the short steps of light and relief around it.
inline Field at(const Square& q,double x,double z,double worn){
    Field f;sett::Lane& l=f.lane;l.drain=0;l.age=q.age;l.shade=q.shade;l.worn=worn;l.town=1;
    const auto put=[&](int kind,unsigned seed,double half,double s,double t,double us,double uz,double rim){l.kind=kind;l.seed=q.seed*31u+seed;l.half=half;l.rim=rim;f.s=s;f.t=t;f.us=us;f.uz=uz;return f;};
    const double px=x-q.x,pz=z-q.z,s=px*q.ux+pz*q.uz,t=-px*q.uz+pz*q.ux;double rim=1e9;      // rim: distance to the nearest part laid before the fields
    for(size_t i=0;i<q.parts.size();++i){const Part& p=q.parts[i];const double dx=x-p.a,dz=z-p.b;const unsigned id=100+unsigned(i);
        if(p.type==Drain){const double a=dx*p.c+dz*p.d,b=-dx*p.d+dz*p.c,o=std::max(std::abs(a),std::abs(b))-p.e;if(o<0){f.grate=true;return put(sett::Slab,id,p.e,a,b,p.c,p.d,-o);}rim=std::min(rim,o);}
        else if(p.type==Apron){const double a=dx*p.c+dz*p.d,b=-dx*p.d+dz*p.c,o=std::max(std::abs(a-apron/2)-apron/2,std::abs(b)-p.e);if(o<0)return put(sett::Slab,id,apron/2,b,apron/2-a,-p.d,p.c,-o);rim=std::min(rim,o);}
        else if(p.type==Ring){const double r=std::hypot(dx,dz);if(r<p.d){const double w=std::max(r,1e-6),m=(p.c+p.d)/2,o=std::min(p.d-r,std::max(r-p.c,.0));if(r<p.c)return put(sett::Plain,id,p.d,dx,dz,1,0,p.c-r);const double turn=std::atan2(dz,dx);const Field g=put(sett::Market,id,(p.d-p.c)/2,turn*m,r-m,-dz/w,dx/w,std::min(o,(M_PI-std::abs(turn))*r));Field h=g;h.stretch=m/w;return h;}rim=std::min(rim,r-p.d);}
    }
    if(q.tread>0){                                                    // long stones across the slope, one row a step
        const double a=(s+q.along)/q.tread;const int i=int(std::floor(a));const double u=(a-i-.5)*q.tread;return put(sett::Main,300+unsigned(i),q.tread/2+1e-6,t,u,-q.uz,q.ux,std::min(rim,q.tread/2-std::abs(u)));}
    if(!q.outline.empty()){                                           // border along the nearest side, mitred where two meet
        double e0=1e9,e1=1e9,n0x=0,n0z=0,n1x=0,n1z=0,run=0;int k=0;const size_t m=q.outline.size();
        for(size_t i=0;i<m;++i){const auto& A=q.outline[i];const auto& B=q.outline[(i+1)%m];const double dx=B[0]-A[0],dz=B[1]-A[1],n=std::max(1e-9,std::hypot(dx,dz)),c=dx/n,d=dz/n,e=-(x-A[0])*d+(z-A[1])*c;      // inside lies to the left of A-B
            if(e<e0){e1=e0;n1x=n0x;n1z=n0z;e0=e;n0x=-d;n0z=c;k=int(i);run=(x-A[0])*c+(z-A[1])*d;}else if(e<e1){e1=e;n1x=-d;n1z=c;}}
        if(e0<border)return put(sett::Slab,10+unsigned(k),border/2,run,std::max(0.,e0)-border/2,n0z,-n0x,std::min({rim,border-e0,(e1-e0)/std::max(.05,std::hypot(n1x-n0x,n1z-n0z))}));
        rim=std::min(rim,e0-border);
    }
    const double ea=q.along-std::abs(s),eb=q.across-std::abs(t),edge=std::min(ea,eb);
    if(q.outline.empty()&&edge<border){const double o=std::min(border-edge,rim);if(ea<eb)return put(sett::Slab,s>0?1:2,border/2,t,(s>0?1:-1)*(border/2-ea),-q.uz,q.ux,std::min(o,std::abs(ea-eb)*.7071));return put(sett::Slab,t>0?3:4,border/2,s,(t>0?1:-1)*(border/2-eb),q.ux,q.uz,std::min(o,std::abs(ea-eb)*.7071));}
    if(q.outline.empty())rim=std::min(rim,edge-border);
    for(size_t i=0;i<q.parts.size();++i){const Part& p=q.parts[i];if(p.type!=Track)continue;const double dx=p.c-p.a,dz=p.d-p.b,n=std::max(1e-6,std::hypot(dx,dz)),ux=dx/n,uz=dz/n,a=(x-p.a)*ux+(z-p.b)*uz,b=-(x-p.a)*uz+(z-p.b)*ux;const double o=std::max(std::abs(std::abs(b)-p.e)-wheel,std::abs(a-n/2)-n/2);if(o<0){l.worn=std::max(worn,.75);return put(sett::Slab,200+unsigned(i)*2+(b>0),wheel,a,b-(b>0?1:-1)*p.e,ux,uz,std::min(rim,-o));}rim=std::min(rim,o);}
    static const bool one=[]{const char* e=std::getenv("PERI_CIV_SQUAREWELL");return e&&*e=='1';}();
    if(one&&q.pattern==2){double cx=q.x,cz=q.z,in=0;for(const Part& p:q.parts)if(p.type==Ring&&p.d>4){cx=p.a;cz=p.b;in=p.d;break;}
        const double dx=x-cx,dz=z-cz,r=std::hypot(dx,dz),W=1.9,slab=.36;if(r>=std::max(in,1e-3)){const int k=int((r-in)/W);const double lo=in+k*W,hi=lo+W;const bool out=r>hi-slab;const double a=out?hi-slab:lo,c=out?hi:hi-slab,m=(a+c)/2,turn=std::atan2(dz,dx);Field g=put(out?sett::Slab:sett::Market,40+unsigned(k)*2+out,(c-a)/2,turn*m,r-m,-dz/r,dx/r,std::min({rim,c-r,r-a,(M_PI-std::abs(turn))*r}));g.stretch=m/r;return g;}}
    static const bool rings=[]{const char* e=std::getenv("PERI_CIV_NEWHOUSES");return e&&*e=='1';}();
    if(rings&&q.pattern==2){                                          // round the middle: belts of small stones between single rows of slabs, as wide as a mason reaches; no rays, whose long stones looked like floorboards
        const double r=std::hypot(s,t),R0=.62*std::min(q.along,q.across),R=std::min(R0,7.6);if(r<R){const int n=std::max(2,int(std::lround(R/1.9))),k=std::min(n-1,int(r/(R/n)));const double W=R/n,lo=k*W,hi=lo+W,slab=.36,turn=std::atan2(t,s);if(k==0)return put(sett::Plain,40,W,s,t,q.ux,q.uz,std::min(rim,W-r));
            const bool out=r>hi-slab;const double a=out?hi-slab:lo,c=out?hi:hi-slab,m=(a+c)/2,x_=s/r,z_=t/r;Field g=put(out?sett::Slab:sett::Market,41+unsigned(k)*2+out,(c-a)/2,turn*m,r-m,-z_*q.ux-x_*q.uz,(-z_*q.uz+x_*q.ux),std::min({rim,c-r,r-a,(M_PI-std::abs(turn))*r}));g.stretch=m/r;return g;}rim=std::min(rim,r-R);}
    else if(q.pattern==2){                                                 // a star of eight points round the middle, only in rich or old places
        const double r=std::hypot(s,t),R=.62*std::min(q.along,q.across);if(r<R){const double turn=std::atan2(t,s),part=M_PI/8,k=std::floor(turn/part+.5),d=turn-k*part;const bool ray=(int(k)&1)==0;const double c=std::cos(k*part),e=std::sin(k*part),a=s*c+t*e,b=-s*e+t*c;const double o=std::min({rim,R-r,(part/2-std::abs(d))*r});return put(ray?sett::Slab:sett::Plain,40+unsigned(int(k)&15),R,a,b,q.ux*c-q.uz*e,q.uz*c+q.ux*e,o);}rim=std::min(rim,r-R);}
    if(q.pattern>=1){                                                 // fields of about 6 m between bands, courses turned from one to the next
        const double A=2*(q.along-border),B=2*(q.across-border);const int n=std::max(1,int(std::lround(A/6.2))),m=std::max(1,int(std::lround(B/6.2)));const double a=(s+A/2)/(A/n),b=(t+B/2)/(B/m);const int i=std::clamp(int(a),0,n-1),j=std::clamp(int(b),0,m-1);const double u=(a-i-.5)*A/n,v=(b-j-.5)*B/m,eu=A/n/2-std::abs(u),ev=B/m/2-std::abs(v);
        const bool bu=eu<band/2&&((u<0&&i>0)||(u>0&&i<n-1)),bv=ev<band/2&&((v<0&&j>0)||(v>0&&j<m-1));
        if(bv)return put(sett::Main,60+unsigned(j+(v>0)),band/2,s,v>0?-ev:ev,q.ux,q.uz,std::min(rim,band/2-ev));
        if(bu)return put(sett::Main,80+unsigned(i+(u>0)),band/2,t,u>0?eu:-eu,-q.uz,q.ux,std::min({rim,band/2-eu,j||v>0?std::max(0.,ev-band/2):1e9}));
        const double o=std::min({rim,i||u>0?eu-band/2:1e9,j||v>0?ev-band/2:1e9});const unsigned id=1000+unsigned(i*64+j);return (i+j)&1?put(q.kind,id,B/m/2+.01,u,v,q.ux,q.uz,std::max(0.,o)):put(q.kind,id,A/n/2+.01,v,-u,-q.uz,q.ux,std::max(0.,o));}
    return put(q.kind,9,q.across,s,t,q.ux,q.uz,rim);
}
inline double height(const Square& q,double x,double z,double worn){const Field f=at(q,x,z,worn);if(f.grate)return -.006-(std::abs(std::fmod(std::abs(f.s),.045)-.0225)<.012?.05:0);return sett::height(f.lane,f.s,f.t);}
inline bool sink(const Square& q,double& x,double& z,double worn,double dx,double dz,double dy,double px){return sett::sinkOn([&](double a,double b){return height(q,a,b,worn);},1e9,x,z,dx,dz,dy,px,-1e9,1e9);}
inline double lit(const Square& q,double x,double z,double worn,double dx,double dz,double dy,double px){return sett::litOn([&](double a,double b){return height(q,a,b,worn);},q.kind,x,z,dx,dz,dy,px);}
// Slopes come back along x and z of the place. px: size of the pixel on the ground, across; long pixels are split by the caller as for lanes.
inline sett::Point look(const Square& q,double x,double z,double px,const Weather& w,const P& earth){
    const double worn=wear(q,x,z);Field f=at(q,x,z,worn);f.lane.earth=earth;
    if(f.grate){sett::Point r;const double k=skin::keep(.045,px),open=std::abs(std::fmod(std::abs(f.s),.045)-.0225)<.012;r.colour=P{.055,.048,.042}*(1-.75*(k*open+(1-k)*.53));r.rough=.6;r.relief.lost=.2*(1-k*k);return r;}
    sett::Point r=sett::at(f.lane,f.s,f.t,px,w);const double s=r.relief.s*f.stretch,t=r.relief.t;r.relief.s=s*f.us-t*f.uz;r.relief.t=s*f.uz+t*f.us;
    // Stones cut where two fields meet, at any angle: their rim leans along the cut, so it is measured instead.
    const double k=skin::keep(.05,px);if(f.lane.rim<.05&&k>0){const double e=std::max(px*.35,2e-6),a=(height(q,x+e,z,worn)-height(q,x-e,z,worn))/(2*e)*k,b=(height(q,x,z+e,worn)-height(q,x,z-e,worn))/(2*e)*k,n=std::max(1.,std::hypot(a,b)/1.35);r.relief.s=a/n;r.relief.t=b/n;}
    // PERI_CIV_SQUAREDIRT=1: dust and trodden earth stay where nobody walks; the paths across the square are swept clean by feet.
    static const bool dirt=[]{const char* e=std::getenv("PERI_CIV_SQUAREDIRT");return e&&*e=='1';}();
    if(dirt){const double kb=skin::keep(2.4,px),ks=skin::keep(.4,px),n=.5+kb*(skin::noise(x/2.4,z/2.4,q.seed+31)-.5)+.5*ks*(skin::noise(x/.4,z/.4,q.seed+32)-.5),still=std::clamp((.62-worn)/.5,0.,1.);double lie=still*std::clamp((n-.18)/.45,0.,1.)*.78;static const bool thin=[]{const char* e=std::getenv("PERI_CIV_NEWHOUSES");return e&&*e=='1';}();      // the film is thin on a stone and thick in a joint, and dust is ground rock: the dry soil of the place, never the land's mean colour with its plants
        if(thin){const double low=px<.03?std::clamp((-.003-height(q,x,z,worn))/.004,0.,1.)*skin::keep(.03,px)+.35*(1-skin::keep(.03,px)):.35,much=lie*(.44+.56*low);const P dust=(w.stone*.5+P{.42,.38,.32}*.5)*.62;r.colour=r.colour*(1-much)+dust*much;lie=much;}
        else r.colour=r.colour*(1-lie)+nature::soil(P{.085,.064,.042})*lie;r.colour=r.colour*(1+.22*(1-still));r.rough=std::min(1.,r.rough+.25*lie);if(thin){const double feet=std::clamp((worn-.45)/.4,0.,1.);r.colour=r.colour*(1+.10*feet);r.rough*=1-.16*feet;}}
    return r;
}
// For a hit on the plate that carries the square: x, z in the place's metres.
inline Surface surface(const Solid& p,P local,double x,double z,P ln,double px,unsigned id,const Weather& w,const Square& q,const P& earth){
    if(ln.y<=.9)return wall::surface(Granite,local,ln,px,id,w);const sett::Point r=look(q,x,z,px,w,earth);Surface o;o.flat=ln;o.colour=r.colour;double a=-r.relief.s,b=-r.relief.t;const double lean=std::hypot(a,b);if(lean>1.4){a*=1.4/lean;b*=1.4/lean;}
    o.normal=(ln+P{a,0,b}).unit();const double m=r.rough*r.rough;o.rough=std::pow(std::clamp(m*m+r.relief.lost,1e-5,1.),.25);o.metal=0;return o;
}
}
