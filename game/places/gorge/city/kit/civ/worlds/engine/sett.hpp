#pragma once
// Paving by rule: nothing is stored per stone. Lane number, course and place in the course give size, tilt, tone, wear and repair of the stone under a point.
// The stone is found once per look; height, slope and joint come from it directly. What a pixel cannot show goes into its mean colour and its roughness.
// s along the lane, t across it, metres. Same call as way::surface, so it can stand beside it.
#include "civ/worlds/engine/wall.hpp"
namespace civ::sett {
using namespace wall::part;using skin::rnd;using skin::noise;using skin::keep;
enum Kind {Plain,Market,Main,Poor,Slab,Mended,Kinds};             // Slab: large plates for main streets and squares; Mended: small stones over a pipe, laid by the rule itself
struct Bond {double ds,dt,jump,gap,dome,settle,tilt,lip,rough,polish;};      // depth of a course, width of a stone, how uneven both are, joint, bulge, height between neighbours, tilt, rounding of the edge, roughness and how much of it feet take away
// PERI_CIV_FLUSH=1: laid by a mason who used a straightedge. Before, each stone could stand up to 12 mm above the next, and a low sun along the street made every cross joint a black ditch.
inline bool flush(){static const bool on=[]{const char* q=std::getenv("PERI_CIV_FLUSH");return q&&*q=='1';}();return on;}
inline const Bond& bond(int k){
    if(flush()){static const Bond f[Kinds]={{.21,.25,.72,.010,.003,.006,.009,.007,.84,.30},{.27,.34,.70,.009,.002,.005,.006,.007,.78,.32},{.40,.56,.62,.008,.001,.004,.0035,.006,.78,.36},{.17,.20,.80,.015,.008,.011,.022,.014,.90,.24},{.62,.86,.55,.007,.0008,.003,.0018,.005,.76,.38},{.10,.115,.45,.011,.003,.005,.016,.008,.88,.18}};return f[k];}
    static const Bond b[Kinds]={{.21,.25,.72,.011,.004,.016,.018,.013,.84,.30},{.27,.34,.70,.010,.003,.014,.012,.014,.78,.32},{.40,.56,.62,.009,.0015,.013,.008,.012,.78,.36},{.17,.20,.80,.018,.010,.020,.038,.022,.90,.24},{.62,.86,.55,.010,.001,.012,.005,.012,.76,.38},{.10,.115,.45,.012,.004,.009,.030,.014,.88,.18}};return b[k];}
// PERI_CIV_SEAMS=1: the line where this field meets another one: from s, t in direction ds, dt (unit), len long; the border course lies on the side (dt, -ds), two courses deep.
struct Seam {double s,t,ds,dt,len,deep;};      // deep: of the border course; 0: the other field lays it, or a channel runs there, and the stones of this field are only cut
constexpr double course=.115,border_=2*course;
inline bool seamed(){static const bool on=[]{const char* q=std::getenv("PERI_CIV_SEAMS");return q&&*q=='1';}();return on;}
struct Lane {
    const Seam* seam=nullptr;int seams=0;
    double half=1.3;unsigned seed=0;int kind=Plain,drain=1;            // drain: side of the gutter, -1, 0 none, 1
    double use=.6,shade=.5,town=1;                                   // how much is walked, damp shade, share of stones still there (falls to 0 at the wild end)
    double age=.5;                                                   // 0 newly laid, 1 centuries old: cracks, chips, mended strips
    double rim=1e9,worn=-1;                                          // for a square: how near the end of this field is, and how much is walked here; -1: as in a lane
    P earth{.17,.13,.09};                                            // the soil of the place, the same as beside the lane
};
inline P soilOf(const Weather& w){return nature::soil(mix(w.stone*.42,P{.075,.06,.042},.5));}      // as in way.hpp
struct Cut {double lo,hi;int i;};
// The stretch of an uneven row that holds x. Only neighbours are asked, so a lane may be of any length.
inline Cut cut(double x,double pitch,double jump,int row,unsigned k){
    int i=int(std::floor(x/pitch));const auto edge=[&](int n){return (n+jump*(rnd(n,row,k)-.5))*pitch;};double lo=edge(i),hi=edge(i+1);
    if(x<lo){hi=lo;lo=edge(--i);}else if(x>=hi){lo=hi;hi=edge(++i+1);}return {lo,hi,i};
}
struct Wave {double h,s,t;};                                         // noise 0..1 with its slope
inline Wave wave(double s,double t,double size,unsigned k){
    const double x=s/size,y=t/size;const int i=int(std::floor(x)),j=int(std::floor(y));const double a=x-i,b=y-j,u=a*a*(3-2*a),v=b*b*(3-2*b),A=rnd(i,j,k),B=rnd(i+1,j,k),C=rnd(i,j+1,k),D=rnd(i+1,j+1,k),e=B-A,f=C-A,g=A-B-C+D;
    return {A+e*u+f*v+g*u*v,6*a*(1-a)*(e+g*v)/size,6*b*(1-b)*(f+g*u)/size};
}
struct Stone {double u,v,w,h,du,dv,gap;int i,j;bool gutter,mended=false,edge=false;double ca=1,sa=0;};          // u along, v across from its middle; w, h size that way; du, dv distance to the nearest joint's middle
constexpr double gutter=.26,deep=.045;
// A strip opened for a pipe and closed again with small stones: whole courses, so it has no slivers and bends as they do.
inline double opened(const Lane& q){return .15+.5*q.age;}               // how many of the stretches of 17 m have one
inline int strip(const Bond& b){return std::max(1,int(std::lround(.55/b.ds)));}
inline bool mended(const Lane& q,int course){if(q.worn>=0)return false;const Bond& b=bond(q.kind);const int n=int(17/b.ds),a=int(std::floor(double(course)/n)),m=course-a*n,at=int((.15+.65*rnd(a,3,q.seed*7u+40))*n);return rnd(a,4,q.seed*7u+41)<opened(q)&&m>=at&&m<at+strip(b);}
inline double mendedShare(const Lane& q){if(q.worn>=0)return 0;const Bond& b=bond(q.kind);return opened(q)*strip(b)/int(17/b.ds);}
inline const Bond& bond(const Lane& q,const Stone& c){return bond(c.mended?int(Mended):q.kind);}
// How far a course runs out of line here: long bends of the whole course, and short ones where a mason had a larger stone at hand.
inline bool straight(){static const bool on=[]{const char* e=std::getenv("PERI_CIV_SLABSTRAIGHT");return e&&*e=='1';}();return on;}      // stones too long to follow a swing are cut straight
inline double bend(const Lane& q,double s,double t){
    if(straight()){const unsigned k=q.seed*7u;const double d=bond(q.kind).ds,small=std::clamp((.25-d)/.08,0.,1.);if(small<=0)return 0;return (q.worn>=0?.6:1)*small*(.05*(wave(t,s,1.1,k+4).h-.5)+.42*d*(wave(t,s,.62,k+24).h-.5));}
    const unsigned k=q.seed*7u;const double d=bond(q.kind).ds,big=std::clamp((d-.25)/.13,0.,1.),calm=q.worn>=0?.6:1;      // large stones are laid along a string: the same swing in them looks like cloth
    return calm*((.05-.028*big)*(wave(t,s,1.1,k+4).h-.5)+(.42*d*(1-big)+.034*big)*(wave(t,s,.62,k+24).h-.5));}
inline bool hollows(){static const bool on=[]{const char* e=std::getenv("PERI_CIV_GUTTERSTONE");return e&&*e=='1';}();return on;}      // channel stones with joints one can see
inline Stone findStone(const Lane& q,double s,double t){
    const Bond& b=bond(q.kind);double lo=-q.half,hi=q.half;if(q.drain>0)hi-=gutter;else if(q.drain<0)lo+=gutter;
    Stone r;r.gutter=t>hi&&q.drain>0||t<lo&&q.drain<0;const unsigned k=q.seed*7u;
    if(r.gutter){const Cut c=cut(s,hollows()?.25:.48,.4,0,k+3);const double m=q.drain>0?hi+gutter/2:lo-gutter/2;r.w=c.hi-c.lo;r.h=gutter;r.u=s-(c.lo+c.hi)/2;r.v=t-m;r.du=std::min(s-c.lo,c.hi-s);r.dv=gutter/2-std::abs(r.v);r.i=c.i;r.j=1<<20;r.gap=hollows()?std::max(.012,b.gap):.007;return r;}
    const double bent=s+bend(q,s,t);Cut c=cut(bent,b.ds,b.jump,0,k+1);      // courses are never ruled lines
    if(mended(q,c.i)){                                               // the course split into small ones
        const Bond& m=bond(Mended);const int rows=std::max(1,int(std::lround((c.hi-c.lo)/m.ds))),row=std::min(rows-1,int((bent-c.lo)/(c.hi-c.lo)*rows));const double each=(c.hi-c.lo)/rows;c={c.lo+row*each,c.lo+(row+1)*each,c.i*16+row+(1<<22)};
        const int n=std::max(2,int(std::lround((hi-lo)/m.dt)));const double wide=(hi-lo)/n;const auto side=[&](int e){return e<=0?lo:e>=n?hi:lo+(e+m.jump*(rnd(e,c.i,k+2)-.5))*wide;};int e=std::clamp(int((t-lo)/wide),0,n-1);if(t<side(e))--e;else if(t>=side(e+1)&&e<n-1)++e;e=std::max(0,e);const Cut a{side(e),side(e+1),e};
        r.mended=true;r.w=each;r.h=a.hi-a.lo;r.u=bent-(c.lo+c.hi)/2;r.v=t-(a.lo+a.hi)/2;r.du=std::min(bent-c.lo,c.hi-bent);r.dv=std::min(t-a.lo,a.hi-t);r.i=c.i;r.j=a.i;r.gap=m.gap*(.6+.8*rnd(c.i,a.i,k+6));return r;}
    const double shift=b.dt*rnd(c.i,7,k+5);Cut a=cut(t+shift,b.dt,b.jump,c.i,k+2);a.lo-=shift;a.hi-=shift;const double least=.36*b.dt;
    const auto edge=[&](int n){return (n+b.jump*(rnd(n,c.i,k+2)-.5))*b.dt-shift;};
    if(a.hi<lo+least){++a.i;a.lo=a.hi;a.hi=edge(a.i+1);}else if(a.lo>hi-least){--a.i;a.hi=a.lo;a.lo=edge(a.i);}      // no slivers at the sides
    if(a.lo<lo+least)a.lo=lo;if(a.hi>hi-least)a.hi=hi;
    r.w=c.hi-c.lo;r.h=a.hi-a.lo;r.u=bent-(c.lo+c.hi)/2;r.v=t-(a.lo+a.hi)/2;r.du=std::min(bent-c.lo,c.hi-bent);r.dv=std::min(t-a.lo,a.hi-t);r.i=c.i;r.j=a.i;r.gap=b.gap*(.6+.8*rnd(c.i,a.i,k+6));return r;
}
inline double tread(const Lane& q,double s,double t){if(q.worn>=0)return q.worn;const double m=.25*q.half*(noise(s/5.5,3.1,q.seed+18)-.5),x=(t-m)/std::max(.35,.45*q.half);return std::min(1.,q.use*1.2*std::exp(-x*x));}
// Slope variance of joints, of the stones themselves and of their grain, and the share of sun lost per slope of shadow. Measured by sett_test.cpp, not guessed.
struct Fit {double joint,stone,shade;};
inline const Fit& fit(int k){if(flush()){static const Fit g[Kinds]={{.0112,.0004,.0056},{.0050,.0002,.0046},{.0022,.0001,.0039},{.0305,.0014,.0106},{.0004,.0001,.0035},{.0186,.0001,.0076}};return g[k];}
    static const Fit f[Kinds]={{.1027,.0005,.0276},{.0831,.0003,.0221},{.0610,.0001,.0160},{.0858,.0019,.0247},{.0420,.0001,.0124},{.1906,.0001,.0494}};return f[k];}
constexpr double creep=.016;                                       // how far moss reaches from a joint onto the stones
inline double creeping(const Bond& b){return 2*creep*(1/b.ds+1/b.dt)*.9;}      // mean of that over a stone
// Minerals: dark and light grains with sharp edges, as many of one as of the other, so the mean stays.
inline double grains(double s,double t,double px,unsigned k){double sum=0;for(double size:{.0042,.011}){const double on=keep(size,px);if(on<=0)continue;const double g=rnd(int(std::floor(s/size+.35*(t/size-std::floor(t/size)))),int(std::floor(t/size)),k+unsigned(size*1e4));sum+=on*(g<.14?-.30:g>.86?.30:0);}return sum;}
inline bool finestone(){static const bool on=[]{const char* q=std::getenv("PERI_CIV_FINESTONE");return q&&*q=='1';}();return on;}
// Minerals under PERI_CIV_FINESTONE: three sizes, weak where coarse, turned with the stone and of its own strength. Mean 0 at every distance.
inline double fine(const Stone& c,double px,unsigned k){
    const double turn=6.2832*rnd(c.i,c.j,k+1),X=std::cos(turn),Y=std::sin(turn),A=c.u*X+c.v*Y,B=c.v*X-c.u*Y,much=.5+rnd(c.i,c.j,k+2);double sum=0;
    for(int e=0;e<3;++e){const double size=e==0?.0017:e==1?.0039:.0083,on=keep(size,px);if(on<=0)continue;
        const double x=A/size-.5,y=B/size-.5;const int I=int(std::floor(x)),J=int(std::floor(y));const unsigned n=k+7u+unsigned(e)*31u+unsigned(c.i&7)*5u;double best=1e9,g=.5;
        for(int m=0;m<4;++m){const int i=I+(m&1),j=J+(m>>1);const double p=x-i+.5-(.18+.64*rnd(i,j,n+7)),q=y-j+.5-(.18+.64*rnd(i,j,n+8)),d=p*p+q*q;if(d<best){best=d;g=rnd(i,j,n);}}
        sum+=on*(e==0?.17:e==1?.13:.07)*(g<.2?-1:g>.8?1:0);}
    return sum*much;}
constexpr double grainy=.0050,tooled=.0060,hollow=.14;                          // hollow: the gutter's own
// Share of the pixel that lies in the gutter.
inline double drained(const Lane& q,double t,double px){if(!q.drain)return 0;const double x=q.drain>0?t:-t,a=std::max(x-px/2,q.half-gutter),b=std::min(x+px/2,q.half),all=std::min(x+px/2,q.half)-std::max(x-px/2,-q.half);return std::clamp((b-a)/std::max(1e-6,all),0.,1.);}
// Two rows of small stones along the seam, joints broken from row to row. The stones of the field are cut to it.
inline bool border(const Lane& q,double s,double t,Stone& r,double& to){
    int at=-1;double x=0,y=1e9;to=1e9;
    for(int i=0;i<q.seams;++i){const Seam& e=q.seam[i];const double a=(s-e.s)*e.ds+(t-e.t)*e.dt,b=(s-e.s)*e.dt-(t-e.t)*e.ds;if(a<0||a>e.len||b<-.03)continue;if(b<e.deep){if(b<y){y=b;x=a;at=i;}}else to=std::min(to,b-e.deep);}
    if(at<0)return false;const Seam& e=q.seam[at];const int row=y<course?0:1;const unsigned k=q.seed*7u+91+unsigned(row);const double along=x+e.s*e.ds+e.t*e.dt;Cut c=cut(along,.135,.45,row,k);
    r=Stone{};r.mended=true;r.w=c.hi-c.lo;r.h=course;r.u=along-(c.lo+c.hi)/2;r.v=y-(row+.5)*course;r.du=std::min(along-c.lo,c.hi-along);r.dv=std::max(0.,course/2-std::abs(r.v));r.i=c.i;r.j=(1<<21)+row+int(std::floor((e.s*e.dt-e.t*e.ds)*4))*2;r.gap=bond(Mended).gap*(.6+.8*rnd(c.i,r.j,k));r.edge=true;r.ca=e.ds;r.sa=e.dt;return true;
}
// A stone of which the cut at a seam would leave less than 7 cm: its rest belongs to the next stone inwards. No mason lays a sliver.
inline bool sliver(const Lane& q,const Stone& c,double s,double t,bool& across,double& dir){
    if(c.gutter)return false;for(int i=0;i<q.seams;++i){const Seam& e=q.seam[i];const double a=(s-e.s)*e.ds+(t-e.t)*e.dt,b=(s-e.s)*e.dt-(t-e.t)*e.ds;if(a<0||a>e.len||b<e.deep-.03||b>e.deep+.12)continue;
        if(b-(c.u*e.dt-c.v*e.ds)+(std::abs(e.dt)*c.w+std::abs(e.ds)*c.h)/2-e.deep<.07){across=std::abs(e.ds)>=std::abs(e.dt);dir=(across?-e.ds:e.dt)<0?-1:1;return true;}}return false;}
inline Stone joined(const Lane& q,Stone c,double s,double t){
    if(c.gutter)return c;bool across;double dir;
    if(sliver(q,c,s,t,across,dir)){
        if(across){const double far=c.h/2-dir*c.v+.004;if(std::abs(t+dir*far)<q.half){Stone o=findStone(q,s,t+dir*far);if(!o.gutter){const double v=o.v-dir*far;o.dv=o.h/2-dir*v;o.v=std::clamp(v,-o.h/2,o.h/2);return o;}}}
        else{const double far=c.w/2-dir*c.u+.004;Stone o=findStone(q,s+dir*far,t);if(!o.gutter){const double u=o.u-dir*far;o.du=o.w/2-dir*u;o.u=std::clamp(u,-o.w/2,o.w/2);return o;}}
        return c;}
    if(c.dv<.03){const double d=c.v<0?-1:1,T=t+d*(c.dv+.004);if(std::abs(T)<q.half){const Stone o=findStone(q,s,T);if(sliver(q,o,s,T,across,dir)&&across&&dir==-d)c.dv=c.h/2+std::abs(c.v);}}
    if(c.du<.03){const double d=c.u<0?-1:1,S=s+d*(c.du+.004);const Stone o=findStone(q,S,t);if(sliver(q,o,S,t,across,dir)&&!across&&dir==-d)c.du=c.w/2+std::abs(c.u);}
    return c;
}
inline Stone find(const Lane& q,double s,double t){Stone c=findStone(q,s,t);if(q.seams&&!c.gutter){Stone b;double to;if(border(q,s,t,b,to))c=b;else if(to<.75){c=joined(q,c,s,t);if(to<c.dv)c.dv=to;}}if(q.rim<c.dv)c.dv=std::max(0.,q.rim);return c;}
struct Relief {double h=0,s=0,t=0,face=1,lost=0,crack=0,corner=0;};
inline double sunk(const Bond& b){return b.settle/2;}                 // the whole lies this much lower, so that the higher stones end at the plate people stand on
// Height and its slope, less whatever is finer than the pixel.
inline Relief relief(const Lane& q,const Stone& c,double s,double t,double ps,double pt,double walked,bool there,bool grain=true){
    const Bond& b=bond(q,c);const unsigned k=q.seed*7u;const double pm=std::max(ps,pt),ks=std::min(keep(b.ds,ps),keep(b.dt,pt)),kg=keep(.03,pm),kd=keep(gutter,pt);Relief r;
    if(!there){const Wave n=wave(s,t,.11,k+30);r.h=-.006-.010*n.h-sunk(bond(q.kind));r.s=-.010*n.s*ks;r.t=-.010*n.t*ks;r.face=0;return r;}
    const double x1=2*c.u/c.w,x2=2*c.v/c.h,tu=b.tilt*(rnd(c.i,c.j,k+7)-.5)*2,tv=b.tilt*(rnd(c.i,c.j,k+8)-.5)*2,dome=c.gutter?.001:b.dome*(1-.5*walked);
    double h=b.settle*(rnd(c.i,c.j,k+9)-.5)-sunk(bond(q.kind))+tu*c.u+tv*c.v-dome*(x1*x1+x2*x2)/2-.003*walked,hs=(tu-2*dome*x1/c.w)*ks,ht=(tv-2*dome*x2/c.h)*ks;
    if(c.gutter){h-=deep*(1-x2*x2);ht+=4*deep*x2/c.h*kd;}
    // Hollow from feet, deeper in some stones than in others.
    if(walked>.02&&!c.gutter){const double a=.006*walked*(.3+rnd(c.i,c.j,k+42)),e1=1-x1*x1,e2=1-x2*x2;h-=a*e1*e2;hs+=4*a*x1/c.w*e2*ks;ht+=4*a*x2/c.h*e1*ks;}
    if(grain&&kg>0){const double a=.0016*(1-.7*walked);const Wave n=wave(s,t,.035,k+10+unsigned(c.i&3));h+=a*(n.h-.5);hs+=a*n.s*kg;ht+=a*n.t*kg;}
    // The tool: rows of chisel strokes, each stone in its own direction, or the pits of a pick. Feet take them away.
    const double kt=keep(.016,pm);if(grain&&kt>0){const double left=1-.85*walked;if(rnd(c.i,c.j,k+43)<.65){
            const double turn=.9*(rnd(c.i,c.j,k+44)-.5)+(rnd(c.j,c.i,k+45)<.3?1.5708:0),x=std::cos(turn),y=std::sin(turn),pitch=.014+.012*rnd(c.i,c.j,k+46);const Wave n=wave(s,t,.09,k+47);const double row=(c.u*x+c.v*y)/pitch+(finestone()?.35:2.2)*n.h,line=std::floor(row),f=6.2832*(row-line);
            // Strokes are short: each ends after a hand's breadth, some are missing, and whole patches are worn smooth.
            const double far=(c.v*x-c.u*y)/(.05+.05*rnd(int(line),c.j,k+55))+7*rnd(int(line),c.i,k+56),cell=std::floor(far),in=far-cell,hit=rnd(int(line)*53+int(cell),c.i*31+c.j,k+48),patch=std::clamp((wave(s,t,.17,k+57).h-.30)*3.2,0.,1.),a=(finestone()?.0007:.0021)*left*patch*(hit<.22?0:.35+.65*hit)*std::min(1.,5*in*(1-in));h-=a*(1-std::cos(f))/2;const double g=-a*3.1416*std::sin(f)*kt;hs+=g*(x/pitch+(finestone()?.35:2.2)*n.s);ht+=g*(y/pitch+(finestone()?.35:2.2)*n.t);}
        else if(finestone()){      // pits of a pick in two sizes, turned with the stone: no grid shared by neighbours
            const double turn=6.2832*rnd(c.i,c.j,k+58),x=std::cos(turn),y=std::sin(turn),A=c.u*x+c.v*y,B=c.v*x-c.u*y;
            for(double size:{.006,.017}){const double kp=keep(size,pm);if(kp<=0)continue;const double a=(size<.01?.0005:.0010)*left*(.4+1.2*rnd(c.i,c.j,k+59));const Wave n=wave(A,B,size,k+49);h-=a*n.h;hs-=a*kp*(n.s*x-n.t*y);ht-=a*kp*(n.s*y+n.t*x);}}
        else{const double a=.0024*left;const Wave n=wave(s,t,.013,k+49);h-=a*n.h;hs-=a*n.s*kt;ht-=a*n.t*kt;}}
    // A hairline crack through some stones, more in old lanes.
    if(!c.gutter&&!c.mended&&rnd(c.i,c.j,k+50)<.04+.16*q.age){const double turn=3.1416*rnd(c.i,c.j,k+51),x=std::cos(turn),y=std::sin(turn);const Wave n=wave(s,t,.07,k+52);const double e=c.u*x+c.v*y+.035*(n.h-.5)+.2*c.h*(rnd(c.i,c.j,k+53)-.5),a=std::max(e-pm/2,-.0011),z=std::min(e+pm/2,.0011);r.crack=std::max(0.,z-a)/pm;if(pm<.003&&std::abs(e)<.0022)h-=.003*(1-std::abs(e)/.0022);}
    // The rim: rounded, more so where people walk, down to the filled joint.
    const bool along=c.du<c.dv;const double kj=keep(.05,along?ps:pt);double d=std::min(c.du,c.dv),ns=along?(c.u>0?-1:1):0,nt=along?0:(c.v>0?-1:1);const double lip=b.lip*(.7+.6*walked);
    {const double R=.6*lip+.004,e=R+c.gap/2-c.du,f=R+c.gap/2-c.dv;if(e>0&&f>0){const double l=std::hypot(e,f);d=R+c.gap/2-l;ns=e/l*(c.u>0?-1:1);nt=f/l*(c.v>0?-1:1);r.corner=l>R?keep(.02,pm):0;}}      // no stone keeps a sharp corner
    if(d<.05){const Wave n=wave(s,t,.055,k+54);const double m=std::max(0.,n.h-.60)/.40,a=(.010+.016*q.age)*(c.gutter?hollows()?.5:0:flush()?.3:1);d-=a*m*m;ns-=2*a*m/.40*n.s;nt-=2*a*m/.40*n.t;}      // chipped edges
    const double x=std::clamp((d-c.gap/2)/lip,0.,1.),fill=-sunk(bond(q.kind))-(flush()?.0015+.0025*rnd(c.j,c.i,k+11):.008+.006*rnd(c.j,c.i,k+11))-(c.gutter?deep*(1-x2*x2):0);
    r.face=1-(1-x)*(1-x);r.h=fill+(h-fill)*r.face;r.s=hs*r.face;r.t=ht*r.face;
    if(x<1&&x>0&&kj>0){const double g=std::min(flush()?.8:1.35,(h-fill)*2*(1-x)/lip)*kj;r.s+=g*ns;r.t+=g*nt;}
    if(c.edge){const double a=r.s,b=r.t;r.s=a*c.ca+b*c.sa;r.t=a*c.sa-b*c.ca;}
    const Fit& f=fit(c.mended?int(Mended):q.kind);r.lost=f.joint*(1-kj*kj)+f.stone*(1-ks*ks)+grainy*(1-kg*kg)+tooled*(1-kt*kt)+hollow*(1-kd*kd)*drained(q,t,pt);return r;
}
// Share of the pixel that lies in the joints of one direction.
inline double inside(double d,double gap,double px){const double a=std::max(d-px/2,-gap/2),b=std::min(d+px/2,gap/2);return std::max(0.,b-a)/px;}
inline double present(const Lane& q,const Stone& c,double t){if(q.town>=1)return 1;const double x=std::abs(t)/q.half;return std::clamp(q.town*1.25-(1-q.town)*(.25+.7*x*x),0.,1.);}
struct Point {P colour;double rough=.8;Relief relief;};
// Sand blown together along the sides, and leaves on it. share: how much of the pixel; the same mean near and far.
struct Far {double joint,creep;};
inline Far farOf(const Lane& q,double over){const auto open=[](const Bond& b){return 1-(1-b.gap/b.ds)*(1-b.gap/b.dt);};const Bond& a=bond(q.kind);const Bond& m=bond(Mended);return {open(a)+(open(m)-open(a))*over,creeping(a)+(creeping(m)-creeping(a))*over};}
struct Litter {double sand=0,leaf=0;P colour;};
inline Litter litter(const Lane& q,double s,double t,double px,double walked){
    const unsigned k=q.seed*7u;const double x=std::clamp((std::abs(t)/q.half-.62)/.38,0.,1.),here=q.worn>=0?0:x*x*(1-walked);Litter r;if(here<=0)return r;const double kn=keep(.45,px),n=noise(s/.45,t/.3,k+60),kl=keep(.05,px);
    r.sand=.55*here*(.5+(n-.5)*1.4*kn);r.sand=std::clamp(r.sand,0.,.8);const double many=.10*here*(.4+.6*q.shade);r.leaf=many*.42;r.colour={.20,.125,.045};
    if(kl>0){const double z=.055;const int i=int(std::floor(s/z)),j=int(std::floor(t/z));double on=0;if(rnd(i,j,k+61)<many){const double a=6.2832*rnd(i,j,k+62),u=s/z-i-.5,v=t/z-j-.5,p=(u*std::cos(a)+v*std::sin(a))/.46,w=(v*std::cos(a)-u*std::sin(a))/(.29*std::max(.05,1-p*p));on=std::abs(p)<1&&std::abs(w)<1;r.colour=mix(P{.24,.15,.04},P{.13,.075,.035},rnd(i,j,k+63));}r.leaf=kl*on+(1-kl)*r.leaf;}
    return r;
}
inline P strewn(P c,const Litter& l,const P& earth){return mix(mix(c,earth*1.35,l.sand),l.colour,nature::grown()*l.leaf);}
inline double overPipe(const Lane& q,double s,double t,double px,double near){const double k=keep(.55,px);return k*near+(1-k)*mendedShare(q);}
// Stones, gutter and joints all finer than the pixel: the same sums as in at() with every pattern at its mean. No stone is looked for.
inline Point afar(const Lane& q,double s,double t,double px,const Weather& w){
    const Bond& b=bond(q.kind);const double walked=tread(q,s,t),g=drained(q,t,px),x=std::abs(t)/q.half,p=q.town>=1?1:std::clamp(q.town*1.25-(1-q.town)*(.25+.7*x*x),0.,1.),side=1-walked;Point r;
    P body=mix(mix(w.stone,{.255,.250,.235},.55),mix(w.stone,{.40,.385,.35},.5),.05+.04*w.age)*(1+.22*(noise(s/1.3,t/.9,q.seed*7u+20)-.5)*keep(1.3,px));
    const double moss=nature::grown()*std::clamp((.25+.55*q.shade+.25*g)*(1-.8*walked),0.,.8);const double over=overPipe(q,s,t,px,keep(.55,px)>0&&mended(q,cut(s+bend(q,s,t),b.ds,b.jump,0,q.seed*7u+1).i));const Far fa=farOf(q,over);body=body*(1-.12*over);body=body*(.92+.22*walked)*(1-.18*side*(1+.5*g));const P soil=q.earth*.9,green{.070,.095,.030};body=mix(body,green*1.3,std::min(.75,(.14+fa.creep)*moss*side));
    const double joint=(1-g)*fa.joint+g*.04;r.colour=strewn(mix(q.earth*(1+.25*walked),mix(body,mix(soil,green,moss),joint),p),litter(q,s,t,px,walked),q.earth);r.rough=.93+(b.rough-b.polish*walked-.93)*(1-joint)*p;
    const Fit& f=fit(q.kind);r.relief.lost=p*(f.joint+(fit(Mended).joint-f.joint)*over+f.stone+grainy+tooled+hollow*g);return r;
}
// ps, pt: what the pixel covers along and across the lane. A pixel at a low angle is long and narrow.
inline Point at(const Lane& q,double s,double t,double ps,double pt,const Weather& w){
    ps=std::max(ps,1e-5);pt=std::max(pt,1e-5);const double px=std::max(ps,pt);if(std::min(ps,pt)>=std::max(.375,.76*bond(q.kind).ds))return afar(q,s,t,pt,w);const Stone c=find(q,s,t);const Bond& b=bond(q,c);const unsigned k=q.seed*7u;const double ks=std::min(keep(b.ds,ps),keep(b.dt,pt)),walked=tread(q,s,t),p=present(q,c,t);const bool there=p>=1||rnd(c.i,c.j,k+12)<p;Point r;
    r.relief=relief(q,c,s,t,ps,pt,walked,there);
    const double a=ks*there+(1-ks)*p;                                 // share of stone paving here, seen from afar its mean
    const P stone=mix(w.stone,{.255,.250,.235},.55),newer=mix(w.stone,{.40,.385,.35},.5);const double fresh=.05+.04*w.age,swap=ks*(rnd(c.i,c.j,k+13)<fresh)+(1-ks)*fresh;
    const double r1=(rnd(c.i,c.j,k+14)-.5)*ks,r2=(rnd(c.i,c.j,k+15)-.5)*ks;P body=mix(stone,newer,swap)*(1+.42*r1);body={body.x*(1+.12*r2),body.y,body.z*(1-.15*r2)};
    body=body*(1+.09*(wave(s,t,.045,k+16+unsigned(c.j&3)).h-.5)*keep(.045,px)+.22*(noise(s/1.3,t/.9,k+20)-.5)*keep(1.3,px)+(finestone()?fine(c,px,k+90):grains(s,t,px,k+90+unsigned(c.i&3))));
    const double over=overPipe(q,s,t,px,c.mended);const Far fa=farOf(q,over);const double wet=drained(q,t,pt),side=1-walked,damp=std::clamp((.25+.55*q.shade+wet*.25)*(1-.8*walked),0.,.8),moss=nature::grown()*damp*(1+.5*(noise(s/.5,t/.5,k+21)-.5)*keep(.5,px));      // never clipped: near and far keep one mean
    body=body*(.92+.22*walked)*(1-.18*side*(1+.5*wet))*(1-.12*over);
    const P soil=q.earth*(.72+.36*(wave(s,t,.02,k+22).h*keep(.02,px)+.5*(1-keep(.02,px)))),green{.070,.095,.030};const double rim=keep(2*creep,px),edge=rim>0?std::exp(-std::max(0.,std::min(c.du-c.gap/2,c.dv-c.gap/2))/creep):0;body=mix(body,green*1.3,std::min(.75,(.14+rim*edge+(1-rim)*fa.creep)*moss*side));
    const double mean=wet*.04+(1-wet)*fa.joint,line=std::max(1-(1-inside(c.du,c.gap,ps))*(1-inside(c.dv,c.gap,pt)),r.relief.corner);const Litter lie=litter(q,s,t,px,walked);body=body*(1-.55*r.relief.crack);
    const double joint=ks*line+(1-ks)*mean;const P fill=mix(soil,green,moss),bare=q.earth*(1+.25*walked)*(.9+.2*(noise(s/.3,t/.3,k+23)*keep(.3,px)+.5*(1-keep(.3,px))));
    r.colour=strewn(mix(bare,mix(body,fill,joint),a),lie,q.earth);r.rough=.93+(b.rough-b.polish*walked-.93)*(1-joint)*a;r.relief.lost*=a;return r;
}
inline Point at(const Lane& q,double s,double t,double px,const Weather& w){return at(q,s,t,px,px,w);}
inline double height(const Lane& q,double s,double t){const Stone c=find(q,s,t);return relief(q,c,s,t,1e-4,1e-4,tread(q,s,t),q.town>=1||rnd(c.i,c.j,q.seed*7u+12)<present(q,c,t)).h;}
// True relief close up: where the ray meets the stones, not the flat plate. ds, dt, dh: direction of the ray in lane axes, dh < 0. Fades out before the joints get too fine and at flat angles, so nothing jumps. s0, s1: the ends of this piece of paving; the search stays on it.
template<class Height>bool sinkOn(const Height& height,double half,double& s,double& t,double ds,double dt,double dh,double px,double s0,double s1){
    const double k=(1-std::clamp((px-.0012)/.0024,0.,1.))*std::clamp((-dh-.05)/.05,0.,1.);if(k<=0)return false;const auto room=[](double x,double d,double lo,double hi){return d>1e-9?(hi-x)/d:d<-1e-9?(lo-x)/d:1e9;};
    const double run=std::min({.16,.080/-dh,room(t,dt,-half,half),room(s,ds,s0,s1)});constexpr int n=10;if(run<=0)return false;double a=0,ga=-height(s,t)*k;if(ga<=0)return false;
    for(int i=1;i<=n;++i){const double l=run*i/n,g=l*dh-k*height(s+ds*l,t+dt*l);if(g<=0){const double z=a+(l-a)*ga/(ga-g);s+=ds*z;t+=dt*z;return true;}a=l;ga=g;}
    s+=ds*a;t+=dt*a;return true;
}
inline bool sink(const Lane& q,double& s,double& t,double ds,double dt,double dh,double px,double s0=-1e9,double s1=1e9){return sinkOn([&](double a,double b){return height(q,a,b);},q.half,s,t,ds,dt,dh,px,s0,s1);}
inline double highest(const Bond& b){return b.tilt*(b.ds+b.dt)*(1+b.jump)/2+.0009;}      // no stone reaches higher
// Share of a sun that rims, tilted stones and the gutter let through.
template<class Height>double litOn(const Height& height,int kind,double s,double t,double as,double at_,double up,double px){
    const double side=std::hypot(as,at_);if(up<=0)return 1;if(side<1e-6)return 1;const double fade=keep(.05,px),lost=1-std::exp(-fit(kind).shade*side/up);if(fade<=0)return 1-lost;
    const double h0=height(s,t),far=std::min(.25,.032*side/up);const double top=highest(bond(kind))-h0;double free=1;
    for(int i=0;i<6&&free>0;++i){const double x=(i+.6)/6,d=far*x*x+std::max(.0008,px*.5),blur=.0003+.01*d+.25*px;if(d*up/side>=top)break;const double rise=height(s+as/side*d,t+at_/side*d)-h0-d*up/side;free=std::min(free,std::clamp(1-rise/blur,0.,1.));}
    return 1-fade*(1-free)-(1-fade)*lost;
}
inline double lit(const Lane& q,double s,double t,double as,double at_,double up,double px){return litOn([&](double a,double b){return height(q,a,b);},q.kind,s,t,as,at_,up,px);}
// Places for moss and small plants between s0 and s1, by the same rule as the stones: put(s, t, height, joint width, moisture 0..1, how much is walked 0..1).
// One candidate per stone, where three stones meet. The same places for the same lane, whoever asks and from wherever.
template<class Put> void joints(const Lane& q,double s0,double s1,Put put){
    const Bond& b=bond(q.kind);const unsigned k=q.seed*7u;
    for(int i=int(std::floor(s0/b.ds))-1;i*b.ds<s1+b.ds;++i){
        const double line=(i+b.jump*(rnd(i,0,k+1)-.5))*b.ds,shift=b.dt*rnd(i,7,k+5);
        for(int j=int(std::floor((shift-q.half)/b.dt))-1;j*b.dt-shift<q.half+b.dt;++j){
            const double t=(j+b.jump*(rnd(j,i,k+2)-.5))*b.dt-shift;if(std::abs(t)>q.half-.03)continue;
            double s=line;for(int n=0;n<6;++n)s=line-bend(q,s,t);s+=.001;      // courses are bent
            if(s<s0||s>=s1)continue;const Stone c=find(q,s,t);if(c.gutter||std::min(c.du,c.dv)>c.gap/2)continue;
            const double walked=tread(q,s,t);put(s,t,height(q,s,t),c.gap,std::clamp((.25+.55*q.shade)*(1-.8*walked)+.3*(1-present(q,c,t)),0.,1.),walked);
        }
    }
}
// For a hit on a paved Solid, as way::surface: u along, v up, w across.
inline Surface surface(const Solid& q,P local,P ln,double px,unsigned id,const Weather& w,const Lane& lane){
    if(ln.dot(q.v)<=.9)return wall::surface(Granite,local,ln,px,id,w);
    const Point r=at(lane,local.dot(q.u),(local-q.c).dot(q.w),px,w);Surface o;o.flat=ln;o.colour=r.colour;double a=-r.relief.s,b=-r.relief.t;const double lean=std::hypot(a,b);if(lean>1.4){a*=1.4/lean;b*=1.4/lean;}
    o.normal=(q.v+q.u*a+q.w*b).unit();const double z=r.rough*r.rough;o.rough=std::pow(std::clamp(z*z+r.relief.lost,1e-5,1.),.25);o.metal=0;return o;
}
}
