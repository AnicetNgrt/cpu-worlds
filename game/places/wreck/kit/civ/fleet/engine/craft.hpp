#pragma once
#include <unordered_map>
#include <immintrin.h>
// One craft as exact solids, for the engine's render(). Reads what craft-out.mjs wrote. No light and no sky in here:
// trace() says what a ray meets, look() what it is made of; the engine's one light call does the rest.
//   craft::Craft c=craft::Craft::load(file);
//   craft::Seen s; if(c.trace(o,d,1e-3,s)) { craft::Look k=c.look(s,o+d*s.t,px); ... }
//   c.blocked(o,d,from,to)      shadow and openness; clear glass lets light pass
// o, d in the craft's own metres: x starboard, y up, z to the bow, 0 0 0 pad level under the middle.
// Round things are solved on the true curve (no facets); boxes have round edges of the radius their material takes.
#include "solid.hpp"
#include "part-tree.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
namespace craft {
using civ::P;using civ::Solid;
inline P mul(P a,P b){return {a.x*b.x,a.y*b.y,a.z*b.z};}
inline P mix(P a,P b,double t){return a+(b-a)*t;}
inline double mix(double a,double b,double t){return a+(b-a)*t;}
inline double step(double a,double b,double x){x=std::clamp((x-a)/(b-a),0.,1.);return x*x*(3-2*x);}
struct Frame {P b,x{1,0,0},y{0,1,0},z{0,0,1};P in(P p)const{p=p-b;return {p.dot(x),p.dot(y),p.dot(z)};}P turn(P d)const{return {d.dot(x),d.dot(y),d.dot(z)};}P out(P d)const{return x*d.x+y*d.y+z*d.z;}};
struct Sec {double x=0,y=0,w=1,t=1,b=1,n=2;};
enum Shape {RoundBox,Exact,Hull,Shell,Rib};
// Smooth bodies: superellipse sections along z, a smooth curve between them.
inline thread_local long work[4]={0,0,0,0};                                // counts for tests: curve evaluations, solids tried, safety net asked, net out of steps too
inline thread_local bool stepwise=false;                                 // for tests: shells by steps, as before
inline thread_local int why=0;                                          // for tests, why a smooth body was not met: 0 never entered its box, 1 out of steps, 2 passed by the careful turn, 3 careful turn not asked, 5 begins in matter and never leaves it, 6 begins in matter and left it, 7 hit out of range
struct Bent {
    static constexpr int N=64;std::array<Sec,N+1> s;std::array<double,N+1> hold{};double z0=0,z1=1,grow=0,wall=0,floor=-99,r=0;int half=0;bool open=false;
    Sec at(double z)const{
        const double q=std::clamp((z-z0)/(z1-z0),0.,1.)*N;const int i=std::min(N-1,int(q));const double t=q-i;const Sec &a=s[std::max(0,i-1)],&b=s[i],&c=s[i+1],&d=s[std::min(N,i+2)];
        const auto f=[&](double Sec::*m){const double A=a.*m,B=b.*m,C=c.*m,D=d.*m;return .5*(2*B+(C-A)*t+(2*A-5*B+4*C-D)*t*t+(3*B-A-3*C+D)*t*t*t);};
        Sec o{f(&Sec::x),f(&Sec::y),std::max(.002,f(&Sec::w)),std::max(.002,f(&Sec::t)),std::max(.002,f(&Sec::b)),f(&Sec::n)};o.w+=grow;o.t+=grow;o.b+=grow;return o;
    }
    // Bounds near each node (four segments to both sides), from the largest slope and the smallest size of the curve itself:
    // hold: change of the gauge with z, per unit of gauge; tilt: slope of the middle line; wide, high: change of the half sizes with
    // their middle; bend: share of the changing exponent; lowW, lowH: smallest half sizes.
    std::array<double,N+1> tilt{},wide{},high{},bend{},lowW{},lowH{};
    void settle(){const double dz=(z1-z0)/N;struct Cut {double w=0,h=0,x=0,y=0,n=0,W=1e9,H=1e9,E=1e9;};std::array<Cut,N> cut;
        for(int i=0;i<N;++i){const Sec &a=s[std::max(0,i-1)],&b=s[i],&c=s[i+1],&d=s[std::min(N,i+2)];
            const auto steep=[&](double Sec::*m){const double A=a.*m,B=b.*m,C=c.*m,D=d.*m,p=C-A,q=2*(2*A-5*B+4*C-D),r=3*(3*B-A-3*C+D);const auto f=[&](double t){return std::abs(.5*(p+q*t+r*t*t))/dz;};double v=std::max(f(0),f(1));if(std::abs(r)>1e-15){const double t=-q/(2*r);if(t>0&&t<1)v=std::max(v,f(t));}return v;};
            Cut& k=cut[i];k.w=steep(&Sec::w);k.h=std::max(steep(&Sec::t),steep(&Sec::b));k.x=steep(&Sec::x);k.y=steep(&Sec::y);k.n=steep(&Sec::n);
            for(int j=0;j<=16;++j){const Sec o=at(z0+dz*(i+j/16.));k.W=std::min(k.W,o.w);k.H=std::min({k.H,o.t,o.b});k.E=std::min(k.E,o.n);}
            k.W=std::max(.002,k.W-k.w*dz/32);k.H=std::max(.002,k.H-k.h*dz/32);}
        for(int i=0;i<=N;++i){lowW[i]=lowH[i]=1e9;for(int j=std::max(0,i-4);j<=std::min(N-1,i+3);++j){const Cut& k=cut[j];const double e=.7*k.n/(k.E*k.E);
            hold[i]=std::max(hold[i],((k.w+k.x)/k.W+(k.h+k.y)/k.H+e)*1.02);tilt[i]=std::max(tilt[i],k.y*1.02);wide[i]=std::max(wide[i],(k.w+k.x)*1.02);high[i]=std::max(high[i],(k.h+k.y)*1.02);bend[i]=std::max(bend[i],e);lowW[i]=std::min(lowW[i],k.W);lowH[i]=std::min(lowH[i],k.H);}}}
    // Tight boxes round 16 short pieces: x and y from the finely sampled curve, widened by what it can change between two samples.
    static constexpr int Cuts=16;std::array<std::array<double,4>,Cuts> room{};
    void cutup(){const double dz=(z1-z0)/N;for(int c=0;c<Cuts;++c){auto& q=room[c];q={1e30,-1e30,1e30,-1e30};for(int i=c*N/Cuts*16;i<=(c+1)*N/Cuts*16;++i){const double z=z0+dz*i/16.;const Sec o=at(z);const int n=std::clamp(i/16,0,N);const double X=wide[n]*dz/16+1e-3,Y=(high[n]+tilt[n])*dz/16+1e-3;
        q[0]=std::min(q[0],o.x-o.w-X);q[1]=std::max(q[1],o.x+o.w+X);q[2]=std::min(q[2],(half>0?o.y:o.y-o.b)-Y);q[3]=std::max(q[3],(half<0?o.y:o.y+o.t)+Y);}}}
    bool reach(P p,P d,double& a,double& c)const{const double ix=1/(std::abs(d.x)<1e-14?1e-14:d.x),iy=1/(std::abs(d.y)<1e-14?1e-14:d.y),iz=1/(std::abs(d.z)<1e-14?1e-14:d.z),dz=(z1-z0)/Cuts;double in=1e300,out=-1e300;
        for(int i=0;i<Cuts;++i){const auto& q=room[i];const double z=z0+dz*i,A=(z-(i?0:1e-3)-p.z)*iz,B=(z+dz+(i<Cuts-1?0:1e-3)-p.z)*iz,C=(q[0]-p.x)*ix,D=(q[1]-p.x)*ix,G=(q[2]-p.y)*iy,H=(q[3]-p.y)*iy;const double n=std::max({a,std::min(A,B),std::min(C,D),std::min(G,H)}),m=std::min({c,std::max(A,B),std::max(C,D),std::max(G,H)});if(n<=m){in=std::min(in,n);out=std::max(out,m);}}
        if(in>out)return false;a=in;c=out;return true;}
    static double gauge(const Sec& s,double x,double y,double less=0){const double X=std::abs(x-s.x)/std::max(1e-3,s.w-less),Y=std::abs(y-s.y)/std::max(1e-3,(y>s.y?s.t:s.b)-less);return s.n==2?std::sqrt(X*X+Y*Y):std::pow(std::pow(X,s.n)+std::pow(Y,s.n),1/s.n);}
    struct Term {double v,rate;int id;};
    // How far a ray at p with direction d may go without meeting matter; 0 inside matter. id: which face is next.
    double free(P p,P d,int& id,bool sure=false,bool* leap=nullptr)const{
        ++work[0];        const Sec s=at(p.z);const double adz=std::abs(d.z),h=half>0?s.t:half<0?s.b:std::min(s.t,s.b),slope=hold[std::clamp(int((p.z-z0)/(z1-z0)*N+.5),0,N)];const int node=std::clamp(int((p.z-z0)/(z1-z0)*N+.5),0,N);const double W=sure?lowW[node]:s.w,H=sure?lowH[node]:h,G=gauge(s,p.x,p.y);
        const double cell=(z1-z0)/N*3.5/std::max(1e-9,adz);double go=0;
        const auto thin=[&](double go){return std::min(p.z-z0,z1-p.z)<.12+adz*go||half&&wall>0&&std::abs(p.y-s.y)<2*wall+std::abs(d.y)*go;};
        const double v=G-1;if(v>0){go=v/(std::abs(d.x)/W+std::abs(d.y)/H+adz*slope*std::max(1.,G)+1e-9);id=0;const double held=go;if(!sure){
            // The section is convex, so the tangent along the ray never lies beyond the first meeting with a constant section.
            const double e=1e-5,D=(gauge(at(p.z+d.z*e),p.x+d.x*e,p.y+d.y*e)-G)/e;const double tip=open||adz<1e-9?1e9:std::max(5e-4,.3*(d.z>0?z1-p.z:p.z-z0)/adz),most=std::min(tip,open||wall<=0?1e9:wall*.9);if(D<-1e-6)go=std::max(go,std::min(most,-v/D));else go=std::max(go,std::min(most,.03));if(leap&&go>held*1.01&&thin(go))*leap=true;}}   // where the section changes: never further than the wall is thick
        if(half){const double q=half>0?s.y-p.y:p.y-s.y;if(q>0){const double g=q/(std::abs(d.y)+adz*tilt[node]+1e-9);if(g>go)go=g,id=1;}}
        if(go>0)return std::min(go*.92,cell);
        if(wall<=0)return 0;
        const double g=gauge(s,p.x,p.y,wall),a=std::max(1e-3,W-wall),c=std::max(1e-3,H-wall);if(g>=1)return 0;
        double most=(1-g)/(std::abs(d.x)/a+std::abs(d.y)/c+adz*(wide[node]/a+high[node]/c+bend[node])+1e-9);id=2;
        if(!sure){const double e=1e-5,held=most,D=(gauge(at(p.z+d.z*e),p.x+d.x*e,p.y+d.y*e,wall)-g)/e;if(D>1e-6)most=std::max(most,std::min(wall,(1-g)/D));if(leap&&most>held*1.01&&thin(most))*leap=true;}             // a step no longer than the wall is thick cannot jump it
        const auto room=[&](double q,double rate,int n){if(q<=0)return false;const double e=q/(rate+1e-9);if(e<most)most=e,id=n;return true;};
        if(floor>-90&&!room(p.y-floor,std::abs(d.y),3))return 0;
        if(!open&&(!room(p.z-z0-wall,adz,4)||!room(z1-wall-p.z,adz,5)))return 0;
        return std::min(most*.92,cell);
    }
    // Ends of the stretch of a ray inside a constant section, taken less by `less`: from a (outside) towards b. 1e300: the ray passes it.
    double edge(P p,P d,double less,double a,double b)const{
        const Sec& c=s[0];const double w=std::max(1e-3,c.w+grow-less),t=std::max(1e-3,c.t+grow-less),u=std::max(1e-3,c.b+grow-less),way=b>a?1:-1,dx=d.x/w;double s_=a;
        for(int n=0;n<80;++n){const double x=(p.x+d.x*s_-c.x)/w,y0=p.y+d.y*s_-c.y,h=y0>0?t:u,y=y0/h,X=std::abs(x),Y=std::abs(y),ex=x<0?-dx:dx,ey=(y<0?-d.y:d.y)/h;double G,D;
            if(c.n==2){G=std::sqrt(X*X+Y*Y);D=(X*ex+Y*ey)/std::max(1e-300,G);}else{const double m=std::max(X,Y),i=X/m,j=Y/m,pi=std::pow(i,c.n-1),pj=std::pow(j,c.n-1),q=std::pow(pi*i+pj*j,1/c.n);G=m*q;D=(pi*ex+pj*ey)*q/(pi*i+pj*j);}
            if(G<=1+1e-13)return s_;
            if(D*way>=0)return 1e300;const double go=(G-1)/-D;s_+=go;if((b-s_)*way<0)return 1e300;if(std::abs(go)<1e-11*std::max(1.,std::abs(s_)))return s_;}
        return s_;
    }
    bool within(P p,double less)const{const Sec& c=s[0];const double x=std::abs(p.x-c.x)/std::max(1e-3,c.w+grow-less),y0=p.y-c.y,y=std::abs(y0)/std::max(1e-3,(y0>0?c.t:c.b)+grow-less);return c.n==2?x*x+y*y<=1:std::pow(x,c.n)+std::pow(y,c.n)<=1;}
    // First entry into the wall at or after `from`. id as in normal(), 6: an end face.
    bool shell(P p,P d,double a,double b,double from,double to,double& t,int& id)const{
        double lo=a,hi=b;id=0;{const double i=1/(std::abs(d.z)<1e-14?1e-14:d.z),x=(z0-p.z)*i,y=(z1-p.z)*i;if(std::min(x,y)>=lo-1e-5)lo=std::min(x,y),id=6;hi=std::min(hi,std::max(x,y));}
        if(half){const double g=(p.y-s[0].y)*half,r=d.y*half;if(std::abs(r)<1e-14){if(g<0)return false;}else{const double x=-g/r;if(r>0){if(x>=lo-1e-5)lo=x,id=1;}else hi=std::min(hi,x);}}
        if(lo>=hi||hi<=from||lo>=to)return false;
        if(!within(p+d*lo,0)){lo=edge(p,d,0,lo,hi);if(lo>1e299)return false;id=0;}
        const bool hollow=wall>0&&within(p+d*lo,wall);
        if(!hollow&&lo>=from){t=lo;return lo<to;}
        if(!within(p+d*hi,0))hi=edge(p,d,0,hi,lo);
        if(wall<=0||within(p+d*hi,wall))return false;                       // leaves through the open end, or no hollow
        const double back=edge(p,d,wall,hi,lo);if(back>1e299||back<from||back>=to||back>=hi)return false;t=back;id=2;return true;
    }
    P normal(P p,int id)const{
        const double e=2e-5;const auto slope=[&](auto f){return P{f(P{p.x+e,p.y,p.z})-f(P{p.x-e,p.y,p.z}),f(P{p.x,p.y+e,p.z})-f(P{p.x,p.y-e,p.z}),f(P{p.x,p.y,p.z+e})-f(P{p.x,p.y,p.z-e})}.unit();};
        if(id==1){const double z=std::clamp(p.z,z0+e,z1-e);return P{0,double(-half),half*(at(z+e).y-at(z-e).y)/(2*e)}.unit();}      // the cut plane follows the middle line, which may slope
        if(id==3)return {0,1,0};
        if(id==4)return {0,0,1};
        if(id==5)return {0,0,-1};
        const double less=id==2?wall:0,z=std::clamp(p.z,z0+e,z1-e);const P n=slope([&](P q){return gauge(at(z+q.z-p.z),q.x,q.y,less);});return id==2?n*-1.:n;
    }
    // Round bar along a section: distance, true near the bar and never too long outside.
    double bar(P p)const{
        ++work[0];        const Sec& s=this->s[0];if(s.n==2&&!stepwise){const double y0=p.y-s.y,iw=1/std::max(1e-3,s.w),ih=1/std::max(1e-3,y0>0?s.t:s.b),X=std::abs(p.x-s.x)*iw,Y=std::abs(y0)*ih,G=std::sqrt(X*X+Y*Y);double e=(G-1)*std::min({s.w,s.t,s.b});
            if(G>1||s.w==s.t&&s.w==s.b&&G>.3){const double a=X*iw,b=Y*ih;e=(G-1)*G/std::max(1e-9,std::sqrt(a*a+b*b));}double v=std::sqrt(e*e+p.z*p.z)-r;if(half)v=std::max(v,(s.y-p.y)*half);return v;}
        const double w=s.w,h=p.y>s.y?s.t:s.b,X=std::abs(p.x-s.x)/w,Y=std::abs(p.y-s.y)/h,G=gauge(s,p.x,p.y);double e=(G-1)*std::min({s.w,s.t,s.b});
        if(G>1||s.n==2&&s.w==s.t&&s.w==s.b&&G>.3){const double k=std::pow(G,1-s.n),a=k*std::pow(X,s.n-1)/w,b=k*std::pow(Y,s.n-1)/h;e=(G-1)/std::max(1e-9,std::hypot(a,b));}
        double v=std::hypot(e,p.z)-r;if(half)v=std::max(v,(s.y-p.y)*half);return v;
    }
};
struct Piece {Shape shape=Exact;Frame f;P h;double r=0;Solid s;int bent=-1;int kind=0;P tint;double glow=0;unsigned id=0;P mid,reach;int thin=0;double girth=0;bool water=false;long long garden=-1;long long front=-1,cloth=-1;double rows=-1,share=0;int field=-1,along=0;double rill=999,deep=0,cloud=1,inset=0;int walls=0;};      // thin: 0 no, -1 a wire of its own, n the cage of disc n; girth: radius of the bar
// A turning rotor: n blades given by four stations (distance from the hub, half width, angle), smeared over the circle. Frame: y along the shaft, blades at y 0.
struct Disc {Frame f;int n=5;double turn=0,R=1,H=.13;std::array<std::array<double,3>,4> at{};int kind=0;P tint;unsigned id=0;std::vector<int> bars;
    bool blade(double q,double& half,double& angle)const{if(q<at[0][0]||q>=at[3][0])return false;int i=0;while(i<2&&q>=at[i+1][0])++i;const double t=(q-at[i][0])/(at[i+1][0]-at[i][0]);half=mix(at[i][1],at[i+1][1],t);angle=(at[i][2]+at[i+1][2])*.5;return true;}
    // Share of the light along v (unit, own frame) that the blades stop at x in their plane, mean over a turn: their width against the circle, times how much
    // broader or narrower a leaf tilted about its length looks from there. face: the side of the blade.
    double cover(P x,P v,P& face)const{const double rad=std::hypot(x.x,x.z);double half,tilt;if(!blade(rad,half,tilt))return 0;const P round=P{x.z,0,-x.x}*(1/rad);face=P{0,std::cos(tilt),0}-round*std::sin(tilt);const double thick=.0065,A=std::abs(face.dot(v)),B=std::abs((round*std::cos(tilt)+P{0,std::sin(tilt),0}).dot(v)),wide=std::max(half*A+thick*.5*B,half*.5*A+thick*B);return std::min(.95,n*wide/(M_PI*rad)/std::max(.02,std::abs(v.y)));}};
struct Layer {double t=0,share=0;P flat,colour;double rough=.6,metal=0;};      // a sheet that hides only a share of what lies behind it
// Share of a pixel w wide, its middle e off the axis, that a bar of radius r covers: exact for a straight bar and a square pixel along it.
inline double covers(double e,double r,double w){return std::clamp((std::min(e+w*.5,r)-std::max(e-w*.5,-r))/std::max(w,1e-12),0.,1.);}
struct Seen {double t=1e30;P n,local,ln;int piece=-1,face=0;double through=1;bool pane=false;double paneT=0;P paneN;};      // n: outward; pane: clear glass in front of it, its first surface
struct Look {P colour,normal,tint{1,1,1};double rough=.6,metal=0,glow=0;bool glass=false;double spread=-1;double out[2]{1,1},wide=1;P light{0,0,0},lamps{0,0,0},opening{0,0,0};bool room=false;};                                   // linear; glow: 1 = an ordinary small lamp, the light code sets its level
struct Kind {const char* name;double cl,ch,joint,bond,rough,metal,grain;P bare,old,run;double rivet;bool holes,fine;};
inline const Kind kinds[]={
    {"raw_concrete",4.8,2.4,.012,0,.92,0,.16,{.56,.53,.48},{.25,.23,.19},{.13,.12,.10},0,true,false},{"smooth_concrete",6,3,.008,0,.70,0,.07,{.60,.57,.52},{.30,.27,.23},{.15,.13,.11},0,false,false},
    {"basalt",1.6,.62,.007,.5,.80,0,.22,{.34,.33,.32},{.15,.14,.10},{.42,.41,.38},0,false,false},{"limestone",2.2,.78,.008,.5,.88,0,.13,{.68,.62,.52},{.30,.25,.18},{.17,.14,.10},0,false,false},
    {"brick",.25,.077,.006,.5,.90,0,.20,{.66,.42,.30},{.28,.16,.11},{.60,.56,.50},0,false,false},{"ceramic",1.2,.9,.005,0,.28,0,.03,{.42,.36,.30},{.50,.47,.38},{.20,.17,.13},0,false,false},
    {"steel",4,1.8,.004,.5,.42,1,.05,{.62,.62,.62},{.22,.15,.10},{.26,.12,.05},.28,false,false},{"rusted_steel",3,1.5,.005,.5,.86,.4,.24,{.46,.44,.42},{.20,.09,.05},{.24,.10,.04},.22,false,false},
    {"bronze",1.6,1.,.004,0,.40,1,.06,{.64,.46,.22},{.16,.24,.19},{.20,.34,.27},.32,false,false},{"copper",.62,3.4,.014,0,.55,.7,.08,{.68,.36,.22},{.24,.42,.35},{.30,.50,.42},0,false,false},
    {"wood",3.6,.19,.005,.37,.74,0,.30,{.55,.42,.27},{.34,.32,.29},{.10,.08,.06},0,false,false},{"hull_plate",5.4,2.6,.006,.5,.50,.2,.05,{.60,.60,.60},{.30,.27,.24},{.24,.13,.07},.34,false,false},
    {"fabric",1.5,9,.012,0,.96,0,.10,{.62,.58,.50},{.46,.41,.33},{.28,.24,.19},0,false,false},{"hull_plate_small",1.25,2.2,.0022,0,.46,.03,.045,{.52,.52,.53},{.20,.19,.18},{.18,.13,.10},0,false,false},
    {"glass",1.6,1.8,.018,0,.06,0,0,{.30,.32,.32},{.07,.075,.07},{.16,.15,.13},0,false,false},{"laminate",.014,2.4,.0006,.37,.34,0,.10,{.52,.36,.20},{.16,.09,.045},{.2,.12,.06},0,false,true},
    {"fitting",9,9,0,0,.24,1,.05,{.66,.45,.22},{.12,.085,.05},{.2,.2,.1},0,false,true},{"enamel",9,9,0,0,.38,0,.05,{.42,.42,.41},{.10,.06,.045},{.2,.1,.05},0,false,true},
    {"hide",9,9,0,0,.66,0,.17,{.30,.19,.11},{.045,.03,.02},{.1,.07,.04},0,false,true},{"cord",9,9,0,0,.92,0,.20,{.55,.48,.36},{.20,.16,.11},{.2,.15,.1},0,false,true},{"soil",1e5,1e5,0,0,1,0,.45,{.20,.15,.10},{.09,.07,.04},{.08,.06,.04},0,false,false},
    {"rubber",9,9,0,0,.72,0,.10,{.06,.06,.06},{.03,.028,.026},{.03,.03,.03},0,false,true},{"skin",9,9,0,0,.55,0,.04,{.5,.3,.2},{.4,.24,.16},{.3,.2,.1},0,false,true},
    {"glasspane",9,9,0,0,.05,0,0,{.3,.3,.3},{.1,.1,.1},{.1,.1,.1},0,false,true},{"lamp",9,9,0,0,.5,0,0,{.8,.8,.8},{.8,.8,.8},{.8,.8,.8},0,false,true},{"screen",9,9,0,0,.12,0,0,{.05,.05,.05},{.05,.05,.05},{.05,.05,.05},0,false,true}};
inline const Kind paves[]={
    {"setts",.21,.135,.009,.5,.80,0,.24,{.34,.33,.32},{.13,.12,.09},{.42,.41,.38},0,false,false},{"paving_brick",.235,.115,.006,.5,.86,0,.20,{.60,.40,.29},{.24,.15,.11},{.60,.56,.50},0,false,false},
    {"small_flags",.62,.42,.009,.5,.86,0,.16,{.60,.55,.47},{.24,.21,.16},{.17,.14,.10},0,false,false},{"flags",1.05,.62,.009,.5,.86,0,.15,{.60,.55,.47},{.24,.21,.16},{.17,.14,.10},0,false,false},
    {"deck_plates",2.4,1.2,.010,.5,.84,0,.14,{.50,.50,.49},{.20,.16,.12},{.24,.13,.07},.30,false,false}};      // put-pave.py
constexpr int count=sizeof kinds/sizeof*kinds,Glass=23,Lamp=24,Screen=25,Fabric=12,Cord=19,Rubber=21,Laminate=15;
// The same numbers as hash() in stuff.mjs.
template<class... A> double hash(A... a){unsigned h=2166136261u;((h^=unsigned(int(std::int64_t(std::floor(double(a))))),h*=16777619u,h^=h>>13),...);h=(h^h>>15)*2246822507u;return (h^h>>13)/4294967296.;}
inline double frac(double x){return x-std::floor(x);}
inline bool contactOn(){static const bool on=[]{const char* s=std::getenv("PERI_CIV_CONTACT");return s&&std::atoi(s)>0;}();return on;}
inline thread_local bool shadowRay=false;
inline bool fieldOn(){static const bool on=[]{const char* s=std::getenv("PERI_CIV_FIELD");return s&&std::atoi(s)>0;}();return on;}
inline bool furrow(){static const bool on=[]{const char* s=std::getenv("PERI_CIV_FURROW");return s&&std::atoi(s)>0;}();return on;}
inline bool seamFit(){static const bool on=[]{const char* s=std::getenv("PERI_CIV_SEAMFIT");return s&&std::atoi(s)>0;}();return on;}
inline bool bayFront(double thick,double wide,double high){static const bool on=[]{const char* s=std::getenv("PERI_CIV_BAYFRONT");return s&&std::atoi(s)>0;}();return on&&thick<.06&&wide>.9&&high>1.1;}      // half sizes; bayfront-patch.py
inline int jointShare(){static const int on=[]{const char* s=std::getenv("PERI_CIV_JOINTSHARE");return s?std::atoi(s):0;}();return on;}
inline double noise(double x,double y,double s){const double i=std::floor(x),j=std::floor(y),a=x-i,b=y-j,p=a*a*(3-2*a),q=b*b*(3-2*b);return mix(mix(hash(i,j,s),hash(i+1,j,s),p),mix(hash(i,j+1,s),hash(i+1,j+1,s),p),q);}
struct Mark {Frame f;P m,h,c;int kind=1;};                                // painted by hand, seen along the frame's z
struct Rub {Frame f;P m,h;int way=0;double k=1;};
struct Wear {P a,b;double r=1,k=1;int kind=0;};
inline bool groundOn(){static const bool on=[]{const char* s=std::getenv("PERI_CIV_GROUND");return s&&std::atoi(s)>0;}();return on;}
inline long long wearCell(double x,double z){return (long long)(std::floor(x/8))*1000003LL+(long long)(std::floor(z/8));}
}
#include <cstdio>
#include <cstdlib>
namespace civcity {inline bool evening(double a,double b,double hour){static const double low=[]{const char* q=std::getenv("PERI_CIV_DUSK");return q?std::atof(q):.05;}();static const bool say=std::getenv("PERI_CIV_SUNPRINT")!=nullptr;
    if(say){static thread_local double last=-99;if(hour!=last){last=hour;std::fprintf(stderr,"PERI_CIV sun %.4f second %.4f hour %.3f\n",a,b,hour);}}
    return a<low&&b<low*.4;}}
namespace civcity {inline thread_local bool waterRay=false;}      // true while a mirror ray of the water asks: PERI_CIV_FARLIT=2 serves only those
namespace civcity {struct Lens {civ::P eye{0,0,0};double pixel=0;civ::P sun[2]{{0,0,0},{0,0,0}};double hour=12;bool dark=false;double now=0;};inline thread_local Lens lens;
// PERI_CIV_GUESTLIGHT: what stands on a ship without being part of it. Set while a ship is asked for its lamps' light, so that its shadow rays meet those things too. o, d in the ship's own axes.
struct Guests {const void* who=nullptr;bool(*block)(const void*,civ::P,civ::P,double,double)=nullptr;};inline thread_local Guests guests;
inline bool guestBlocks(civ::P o,civ::P d,double from,double far){return guests.block&&guests.block(guests.who,o,d,from,far);}}      // the eye in the axes of the form being asked, and the width of its pixel per metre
namespace craft {
#include "walls.hpp"
}
#include "lit-opening.hpp"
#include "building.hpp"
namespace craft {
struct Flood {P at,aim,h,power;double lumen=0,size=0,reach=0;bool flat=false;int group=-1;};      // a real lamp of a giant; power: light on white facing it 1 m away, 1 = 250 lux
class Craft {
    civ::PartTree strings;                                      // over `wires`
    template<class Take> void wired(P o,P d,double from,double far,double pixel,const Take& take)const{strings.each(o,d,from,far,pixel,[&](int i){take(wires[i]);});}
    struct Node {float lo[3],hi[3];int a,b;};
    std::vector<Node> node;std::vector<int> order;
    struct Fan {__m256 lo[3],hi[3];int a[8],b[8];};std::vector<Fan> fan;std::vector<int> cut;      // cut: place in order where a node's second half begins. b<0: bodies order[a] to order[a-b-1]; b>0: another fan at a; 0: empty
    static bool wideOn(){static const bool on=[]{const char* q=std::getenv("PERI_CIV_WIDE");return q&&std::atoi(q)>0;}();return on;}
    int fold(int top){
        const int me=int(fan.size());fan.push_back({});int own[8]{top},n=1;const auto size=[&](int i){const Node& q=node[i];const double x=double(q.hi[0])-q.lo[0],y=double(q.hi[1])-q.lo[1],z=double(q.hi[2])-q.lo[2];return x*y+y*z+z*x;};
        while(n<8){int best=-1;double most=-1;for(int i=0;i<n;++i)if(node[own[i]].b>=0&&size(own[i])>most)most=size(own[i]),best=i;if(best<0)break;const Node& q=node[own[best]];own[best]=q.a;own[n++]=q.b;}      // open the largest box first
        alignas(32) float lo[3][8],hi[3][8];int a[8],b[8];for(int i=0;i<8;++i){for(int k=0;k<3;++k)lo[k][i]=1e30f,hi[k][i]=-1e30f;a[i]=b[i]=0;}
        for(int i=0;i<n;++i){const Node q=node[own[i]];for(int k=0;k<3;++k)lo[k][i]=q.lo[k],hi[k][i]=q.hi[k];if(q.b<0)a[i]=q.a,b[i]=q.b;else a[i]=fold(own[i]),b[i]=1;}
        Fan& w=fan[me];for(int k=0;k<3;++k)w.lo[k]=_mm256_load_ps(lo[k]),w.hi[k]=_mm256_load_ps(hi[k]);for(int i=0;i<8;++i)w.a[i]=a[i],w.b[i]=b[i];return me;}
    int cuts(int i){const Node& q=node[i];if(q.b<0)return q.a;const int first=cuts(q.a);cut[i]=cuts(q.b);return first;}
    // Two bodies (places in order) at the same distance: does the old search reach i before j? It takes the half whose box begins nearer, the second half if both begin alike.
    bool sooner(int i,int j,const double (&O)[3],const double (&inv)[3],double start)const{
        const auto enter=[&](int c){const Node& q=node[c];double a=start;for(int k=0;k<3;++k)a=std::max(a,std::min((q.lo[k]-O[k])*inv[k],(q.hi[k]-O[k])*inv[k]));return a;};
        for(int c=0;;){const Node& q=node[c];if(q.b<0)return i<j;const bool x=i>=cut[c],y=j>=cut[c];if(x==y){c=x?q.b:q.a;continue;}return (enter(q.a)<enter(q.b))!=x;}}
    void widen(){if(!wideOn()||node.empty())return;cut.assign(node.size(),0);cuts(0);fan.reserve(node.size()/6+8);fold(0);std::fprintf(stderr,"PERI_CIV_WIDE: %zu bodies, %zu steps of two folded into %zu of eight\n",piece.size(),node.size(),fan.size());}
    // Calls test(place in order) for the bodies whose boxes the ray meets between start and t, nearest boxes first; t is the caller's and shrinks as he finds something. test true: enough.
    template<class T> bool eight(P o,P d,const double (&inv)[3],double start,const double& t,bool any,T test)const{
        const Node& r=node[0];const double O[3]={o.x,o.y,o.z};double at=start,out=t;for(int k=0;k<3;++k){const double x=(r.lo[k]-O[k])*inv[k],y=(r.hi[k]-O[k])*inv[k];at=std::max(at,std::min(x,y));out=std::min(out,std::max(x,y));}if(at>out)return false;
        const double D[3]={d.x,d.y,d.z};__m256 from[3][2],turn[3];bool back[3];                  // counted from where the ray enters the whole, so floats are fine enough from any distance; the rest of their error goes into the boxes
        for(int k=0;k<3;++k){const double q=O[k]+D[k]*at,e=2.4e-7*std::abs(q)+1e-6;back[k]=inv[k]<0;from[k][0]=_mm256_set1_ps(float(q+e));from[k][1]=_mm256_set1_ps(float(q-e));turn[k]=_mm256_set1_ps(float(inv[k]));}
        struct Wait {int a,b;float t;} st[400];int n=0;st[n++]={0,1,0};const auto limit=[&]{return float(std::min(1e30,t-at))*1.000001f+1e-6f;};float end=limit();
        while(n){const Wait w=st[--n];if(w.t>end)continue;
            if(w.b<0){for(int i=w.a;i<w.a-w.b;++i)if(test(i))return true;end=limit();continue;}
            const Fan& q=fan[size_t(w.a)];__m256 a=_mm256_setzero_ps(),b=_mm256_set1_ps(end);
            for(int k=0;k<3;++k){const __m256 lo=_mm256_mul_ps(_mm256_sub_ps(q.lo[k],from[k][0]),turn[k]),hi=_mm256_mul_ps(_mm256_sub_ps(q.hi[k],from[k][1]),turn[k]);a=_mm256_max_ps(a,back[k]?hi:lo);b=_mm256_min_ps(b,back[k]?lo:hi);}
            unsigned hit=unsigned(_mm256_movemask_ps(_mm256_cmp_ps(a,_mm256_mul_ps(b,_mm256_set1_ps(1.000001f)),_CMP_LE_OQ)));if(!hit)continue;alignas(32) float near[8];_mm256_store_ps(near,a);const int first=n;
            while(hit){const int i=__builtin_ctz(hit);hit&=hit-1;if(!q.b[i])continue;const Wait x{q.a[i],q.b[i],near[i]};int j=n++;if(!any)while(j>first&&st[j-1].t<x.t){st[j]=st[j-1];--j;}st[j]=x;}      // the nearest on top
        }
        return false;}
    int build(int a,int b,int depth=0){
        const int me=int(node.size());node.push_back({});Node n{};double lo[3]={1e30,1e30,1e30},hi[3]={-1e30,-1e30,-1e30},cl[3]={1e30,1e30,1e30},ch[3]={-1e30,-1e30,-1e30};
        for(int i=a;i<b;++i){const Piece& p=piece[order[i]];const double c[3]={p.mid.x,p.mid.y,p.mid.z},e[3]={p.reach.x,p.reach.y,p.reach.z};for(int k=0;k<3;++k){lo[k]=std::min(lo[k],c[k]-e[k]);hi[k]=std::max(hi[k],c[k]+e[k]);cl[k]=std::min(cl[k],c[k]);ch[k]=std::max(ch[k],c[k]);}}
        for(int k=0;k<3;++k){n.lo[k]=std::nextafterf(float(lo[k]-1e-4),-1e30f);n.hi[k]=std::nextafterf(float(hi[k]+1e-4),1e30f);}
        if(b-a<=2){n.a=a;n.b=a-b;}else{
            const auto at=[&](int i,int k){const P& c=piece[i].mid;return k==0?c.x:k==1?c.y:c.z;};const auto sort=[&](int k){std::sort(order.begin()+a,order.begin()+b,[&](int x,int y){const double p=at(x,k),q=at(y,k);return p<q||p==q&&x<y;});};
            int axis=0,m=(a+b)/2;for(int j=1;j<3;++j)if(ch[j]-cl[j]>ch[axis]-cl[axis])axis=j;
            if(depth<40){double least=1e300;const int l=b-a;std::vector<double> right(l);
                struct Room {double lo[3]={1e30,1e30,1e30},hi[3]={-1e30,-1e30,-1e30},work=0;void add(const Piece& p){const double c[3]={p.mid.x,p.mid.y,p.mid.z},e[3]={p.reach.x,p.reach.y,p.reach.z};for(int k=0;k<3;++k){lo[k]=std::min(lo[k],c[k]-e[k]);hi[k]=std::max(hi[k],c[k]+e[k]);}work+=p.shape==Hull?8:p.shape==Shell||p.shape==Rib?4:1;}double cost()const{const double x=hi[0]-lo[0],y=hi[1]-lo[1],z=hi[2]-lo[2];return (x*y+y*z+z*x)*work;}};
                for(int k=0;k<3;++k){sort(k);Room r;for(int i=l-1;i>0;--i){r.add(piece[order[a+i]]);right[i]=r.cost();}Room q;for(int i=1;i<l;++i){q.add(piece[order[a+i-1]]);const double c=q.cost()+right[i];if(c<least)least=c,axis=k,m=a+i;}}}
            sort(axis);const int u=build(a,m,depth+1),v=build(m,b,depth+1);n.a=u;n.b=v;}
        node[me]=n;return me;
    }
public:
    std::vector<Piece> piece;std::vector<Bent> bent;std::vector<Rub> rubs;std::vector<Wear> wears;std::unordered_map<long long,std::vector<int>> wearAt;std::vector<Mark> marks;std::vector<int> wipes;std::unordered_map<long long,std::vector<int>> markAt;std::vector<Disc> discs;std::vector<int> wires;std::vector<Flood> floods;int groups=0;std::string people,flies;double age=.4;
    P low()const{return {node[0].lo[0],node[0].lo[1],node[0].lo[2]};}
    P high()const{return {node[0].hi[0],node[0].hi[1],node[0].hi[2]};}
    // put-clothsign.py: signs of a cloth's distance for four steps at once
    static bool clothSign(){static const bool on=[]{const char* s=std::getenv("PERI_CIV_CLOTHSIGN");return s&&std::atoi(s)>0;}();return on;}
    static __m256d sines(__m256d x){
        const __m256d n=_mm256_round_pd(_mm256_mul_pd(x,_mm256_set1_pd(0.31830988618379067154)),_MM_FROUND_TO_NEAREST_INT|_MM_FROUND_NO_EXC),r=_mm256_sub_pd(_mm256_sub_pd(x,_mm256_mul_pd(n,_mm256_set1_pd(3.14159265160560607910))),_mm256_mul_pd(n,_mm256_set1_pd(1.98418715485759733e-9))),q=_mm256_mul_pd(r,r);
        __m256d s=_mm256_set1_pd(2.8114572543455206e-15);for(const double c:{-7.6471637318198164e-13,1.6059043836821613e-10,-2.5052108385441720e-8,2.7557319223985893e-6,-1.9841269841269841e-4,8.3333333333333333e-3,-1.6666666666666666e-1})s=_mm256_add_pd(_mm256_mul_pd(s,q),_mm256_set1_pd(c));
        s=_mm256_add_pd(r,_mm256_mul_pd(_mm256_mul_pd(r,q),s));const __m256d h=_mm256_mul_pd(n,_mm256_set1_pd(.5)),odd=_mm256_cmp_pd(h,_mm256_floor_pd(h),_CMP_NEQ_UQ);return _mm256_xor_pd(s,_mm256_and_pd(odd,_mm256_set1_pd(-0.)));}
    // First crossing: near(s) four rough distances, at(s) the old exact one, both along the ray. Walks n steps from a to b, halves `halves` times, asks take(s) of every crossing, just as the old loop.
    template<class Near,class At,class Take> static bool crossings(double a,double b,int n,int halves,const Near& near,const At& at,const Take& take){
        const auto below=[&](__m256d s,int lanes){const __m256d f=near(s);int m=_mm256_movemask_pd(f);const int sure=_mm256_movemask_pd(_mm256_cmp_pd(_mm256_andnot_pd(_mm256_set1_pd(-0.),f),_mm256_set1_pd(1e-9),_CMP_GT_OQ));if((sure&lanes)!=lanes){alignas(32) double q[4];_mm256_store_pd(q,s);for(int k=0;k<4;++k)if(lanes>>k&1&&!(sure>>k&1))m=m&~(1<<k)|(at(q[k])<0)<<k;}return m;};
        const auto one=[&](double s){return (below(_mm256_set1_pd(s),1)&1)!=0;};
        bool f0=one(a);double s0=a;for(int i=1;i<=n;i+=4){alignas(32) double s[4];_mm256_store_pd(s,_mm256_add_pd(_mm256_set1_pd(a),_mm256_div_pd(_mm256_mul_pd(_mm256_set1_pd(b-a),_mm256_setr_pd(i,i+1,i+2,i+3)),_mm256_set1_pd(n))));const int lanes=n-i>=3?15:(1<<(n-i+1))-1,m=below(_mm256_load_pd(s),lanes);
            if((m&lanes)!=(f0?lanes:0))for(int k=0;k<4&&lanes>>k&1;++k){const bool f1=m>>k&1;if(f0!=f1){double lo=k?s[k-1]:s0,hi=s[k];for(int j=0;j<halves;j+=2){const double c=(lo+hi)/2,l=(lo+c)/2,h=(c+hi)/2;const int w=below(_mm256_setr_pd(c,l,h,c),7);if((w&1)==int(f0)){lo=c;if((w>>2&1)==int(f0))lo=h;else hi=h;}else{hi=c;if((w>>1&1)==int(f0))lo=l;else hi=l;}}/* two halvings a turn */if(take((lo+hi)/2))return true;}f0=f1;}
            s0=s[3];}
        return false;}
    // cloth-patch.py: the sheet z = fold(x, d), x across, d down from the line
    struct Hang {double w,L,m,k1,k2,a,b,c,pegs;
        explicit Hang(const Piece& q){const bool X=q.h.x<q.h.z;w=X?q.h.z:q.h.x;m=X?q.h.x:q.h.z;L=2*q.h.y;const double s=double(q.cloth);k1=2*M_PI/(.20+.12*hash(s,1));k2=2*M_PI/(.43+.25*hash(s,2));a=6.283*hash(s,3);b=6.283*hash(s,4);c=6.283*hash(s,5);pegs=std::max(1.,std::round(2*w/.45));}
        double fold(double x,double d)const{const double g=.22+.78*std::min(1.,d/.55),e=.9*d+.35*std::sin(2.3*x+c);return .97*m*(.30*std::sin(1.7*x+1.3*d+c)*std::min(1.,d/.4)+g*(.38*std::sin(k1*x+a+e)+.32*std::sin(k2*x+b-1.3*e)));}
        bool in(double x,double d)const{const double u=(x+w)/(2*w);if(u<0||u>1)return false;const double p=std::sin(M_PI*u*pegs);return d>.045*p*p&&d<L-.022-.013*std::sin(5*x+a)-.008*std::sin(13*x+b)&&std::abs(x)<w-.012-.010*std::sin(6*d+c);}
    };
    static bool sheet(const Piece& q,P p,P v,double from,double to,double& t,P& ln,int& face){
        if(q.h.y<q.h.x&&q.h.y<q.h.z){      // stretched between two beams: hangs in a bow along z, soft folds between its eyelets
            const double hx=q.h.x,hz=q.h.z,S=2*(q.h.y-.05),a1=6.283*hash(double(q.cloth),6),k=2*M_PI/(.8+.5*hash(double(q.cloth),7));double a=from,b=to;const double e[3]={p.x,p.y,p.z},d[3]={v.x,v.y,v.z},h[3]={hx,q.h.y,hz};
            const auto lie=[&](double x,double z){const double t=z/hz,u=x/hx;return q.h.y-.025-S*(1-t*t)-.022*(1-u*u)+.013*std::sin(k*x+a1+.35*z)*(.35+.65*t*t)+.006*std::sin(1.9*k*x-a1+.6*z);};
            for(int i=0;i<3;++i){const double q_=1/(std::abs(d[i])<1e-14?1e-14:d[i]),lo=(-h[i]-e[i])*q_,hi=(h[i]-e[i])*q_;a=std::max(a,std::min(lo,hi));b=std::min(b,std::max(lo,hi));}if(a>=b)return false;
            const auto at=[&](double s){return p.y+v.y*s-lie(p.x+v.x*s,p.z+v.z*s);};const int n=int(std::clamp(std::ceil(std::hypot(v.x,v.z)*(b-a)/.09),2.,48.));
            if(clothSign()){const auto V=[](double c){return _mm256_set1_pd(c);};const auto near=[&](__m256d s){const auto mul=[](__m256d x,__m256d y){return _mm256_mul_pd(x,y);};const auto add=[](__m256d x,__m256d y){return _mm256_add_pd(x,y);};
                    const __m256d x=add(V(p.x),mul(V(v.x),s)),z=add(V(p.z),mul(V(v.z),s)),T=mul(z,V(1/hz)),U=mul(x,V(1/hx)),TT=mul(T,T),kx=mul(V(k),x);
                    const __m256d rest=_mm256_sub_pd(add(V(p.y),mul(V(v.y),s)),_mm256_sub_pd(_mm256_sub_pd(V(q.h.y-.025),mul(V(S),_mm256_sub_pd(V(1),TT))),mul(V(.022),_mm256_sub_pd(V(1),mul(U,U)))));if(_mm256_movemask_pd(_mm256_cmp_pd(_mm256_andnot_pd(V(-0.),rest),V(.0195),_CMP_GT_OQ))==15)return rest;/* the folds are at most .019 deep */
                    const __m256d A=mul(mul(V(.013),sines(add(add(kx,V(a1)),mul(V(.35),z)))),add(V(.35),mul(V(.65),TT))),B=mul(V(.006),sines(add(_mm256_sub_pd(mul(V(1.9),kx),V(a1)),mul(V(.6),z))));
                    return _mm256_sub_pd(rest,add(A,B));};
                return crossings(a,b,n,18,near,at,[&](double s){const double x=p.x+v.x*s,z=p.z+v.z*s;if(!(s>from+1e-4&&s<to&&std::abs(x)<hx-.01-.012*std::sin(2.6*z+a1)&&std::abs(z)<hz-.004))return false;if(shadowRay){t=s;ln={0,1,0};face=0;return true;}/* nobody reads its normal */const double w=.004;P m=P{-(lie(x+w,z)-lie(x-w,z))/(2*w),1,-(lie(x,z+w)-lie(x,z-w))/(2*w)}.unit();if(m.dot(v)>0)m=m*-1.;t=s;ln=m;face=0;return true;});}
            double s0=a,f0=at(a);
            for(int i=1;i<=n;++i){const double s1=a+(b-a)*i/n,f1=at(s1);if((f0<0)!=(f1<0)){double lo=s0,hi=s1;for(int j=0;j<18;++j){const double m=(lo+hi)/2;((at(m)<0)==(f0<0)?lo:hi)=m;}
                    const double s=(lo+hi)/2,x=p.x+v.x*s,z=p.z+v.z*s;if(s>from+1e-4&&s<to&&std::abs(x)<hx-.01-.012*std::sin(2.6*z+a1)&&std::abs(z)<hz-.004){const double w=.004;P m=P{-(lie(x+w,z)-lie(x-w,z))/(2*w),1,-(lie(x,z+w)-lie(x,z-w))/(2*w)}.unit();if(m.dot(v)>0)m=m*-1.;t=s;ln=m;face=0;return true;}}
                s0=s1;f0=f1;}
            return false;}
        const Hang g(q);const bool X=q.h.x<q.h.z;const double x0=X?p.z:p.x,dx=X?v.z:v.x,z0=X?p.x:p.z,dz=X?v.x:v.z;double a=from,b=to;const double e[3]={x0,p.y,z0},d[3]={dx,v.y,dz},h[3]={g.w,q.h.y,g.m};
        for(int k=0;k<3;++k){const double i=1/(std::abs(d[k])<1e-14?1e-14:d[k]),lo=(-h[k]-e[k])*i,hi=(h[k]-e[k])*i;a=std::max(a,std::min(lo,hi));b=std::min(b,std::max(lo,hi));}if(a>=b)return false;
        const auto at=[&](double s){return z0+dz*s-g.fold(x0+dx*s,q.h.y-p.y-v.y*s);};const int n=int(std::clamp(std::ceil(std::hypot(dx,v.y)*(b-a)/.028),3.,72.));
        if(clothSign()){const auto V=[](double c){return _mm256_set1_pd(c);};const auto near=[&](__m256d s){const auto mul=[](__m256d x,__m256d y){return _mm256_mul_pd(x,y);};const auto add=[](__m256d x,__m256d y){return _mm256_add_pd(x,y);};const auto cut=[&](__m256d y){return _mm256_min_pd(V(1),y);};
                const __m256d x=add(V(x0),mul(V(dx),s)),d=_mm256_sub_pd(V(q.h.y-p.y),mul(V(v.y),s)),G=add(V(.22),mul(V(.78),cut(mul(d,V(1/.55))))),E=add(mul(V(.9),d),mul(V(.35),sines(add(mul(V(2.3),x),V(g.c)))));
                const __m256d A=mul(mul(V(.30),sines(add(add(mul(V(1.7),x),mul(V(1.3),d)),V(g.c)))),cut(mul(d,V(2.5)))),B=mul(V(.38),sines(add(add(mul(V(g.k1),x),V(g.a)),E))),C=mul(V(.32),sines(_mm256_sub_pd(add(mul(V(g.k2),x),V(g.b)),mul(V(1.3),E))));
                return _mm256_sub_pd(add(V(z0),mul(V(dz),s)),mul(V(.97*g.m),add(A,mul(G,add(B,C)))));};
            return crossings(a,b,n,16,near,at,[&](double s){const double x=x0+dx*s,y=q.h.y-p.y-v.y*s;if(!(s>from+1e-4&&s<to&&g.in(x,y)))return false;if(shadowRay){t=s;ln={0,1,0};face=0;return true;}/* nobody reads its normal */const double w=.002,fx=(g.fold(x+w,y)-g.fold(x-w,y))/(2*w),fd=(g.fold(x,y+w)-g.fold(x,y-w))/(2*w);P m=X?P{1,fd,-fx}:P{-fx,fd,1};m=m.unit();if(m.dot(v)>0)m=m*-1.;t=s;ln=m;face=0;return true;});}
        double s0=a,f0=at(a);
        for(int i=1;i<=n;++i){const double s1=a+(b-a)*i/n,f1=at(s1);if((f0<0)!=(f1<0)){double lo=s0,hi=s1;for(int j=0;j<16;++j){const double mid=(lo+hi)/2;((at(mid)<0)==(f0<0)?lo:hi)=mid;}
                const double s=(lo+hi)/2,x=x0+dx*s,y=q.h.y-p.y-v.y*s;if(s>from+1e-4&&s<to&&g.in(x,y)){const double w=.002,fx=(g.fold(x+w,y)-g.fold(x-w,y))/(2*w),fd=(g.fold(x,y+w)-g.fold(x,y-w))/(2*w);P m=X?P{1,fd,-fx}:P{-fx,fd,1};m=m.unit();if(m.dot(v)>0)m=m*-1.;t=s;ln=m;face=0;return true;}}
            s0=s1;f0=f1;}
        return false;}
    // First entry into one piece. ln: normal in its own frame.
    bool meet(const Piece& q,P o,P d,double from,double to,double& t,P& ln,int& face)const{
        ++work[1];if(q.shape==Exact){P n;if(!civ::meet(q.s,o,d,from,to,t,n))return false;ln={n.dot(q.s.u),n.dot(q.s.v),n.dot(q.s.w)};return true;}
        const P p=q.f.in(o),v=q.f.turn(d);
        if(q.cloth>=0&&q.shape==RoundBox){t=-1;return sheet(q,p,v,from,to,t,ln,face);}
        bool relief=false;if(q.shape==RoundBox&&q.rows>=0){                                                // the relief first, then the plain body behind it
            const double M=Wall::Most,e[3]={p.x,p.y,p.z},g[3]={v.x,v.y,v.z},h[3]={q.h.x+M,q.h.y+M,q.h.z+M};double a=from,b=to;for(int k=0;k<3;++k){const double i=1/(std::abs(g[k])<1e-14?1e-14:g[k]),x=(-h[k]-e[k])*i,y=(h[k]-e[k])*i;a=std::max(a,std::min(x,y));b=std::min(b,std::max(x,y));}if(a>=b)return false;
            const P eye=q.f.in(civcity::lens.eye);bool any=false;for(int k=0;k<3;++k)for(int sg:{-1,1}){const Wall w(q.h,q.r,q.rows,q.share,k,sg,q.f.b);double s;P m;if(w.good()&&w.meet(p,v,from,to,eye,civcity::lens.pixel,s,m)&&s<to)to=t=s,ln=m,face=7,any=true;}
            relief=any;
        }
        if(q.shape==RoundBox){
            const double e[3]={p.x,p.y,p.z},g[3]={v.x,v.y,v.z},h[3]={q.h.x,q.h.y,q.h.z},r=q.r;double tN=-1e30,tF=1e30;
            for(int k=0;k<3;++k){const double i=1/(std::abs(g[k])<1e-14?1e-14:g[k]),a=(-h[k]-e[k])*i,b=(h[k]-e[k])*i;tN=std::max(tN,std::min(a,b));tF=std::min(tF,std::max(a,b));}
            if(tN>tF||tF<from||tN>=to)return relief;
            double O[3],D[3],C[3],best=tN;int beyond=0;for(int k=0;k<3;++k){const double s=e[k]+g[k]*tN<0?-1:1;O[k]=e[k]*s;D[k]=g[k]*s;C[k]=h[k]-r;beyond+=O[k]+D[k]*tN>C[k];}
            if(beyond>1&&r>0){best=1e30;double A=0,B=0,Q=-r*r;for(int k=0;k<3;++k){const double c=O[k]-C[k];A+=D[k]*D[k];B+=c*D[k];Q+=c*c;}
                double w=B*B-A*Q;if(w>0)best=(-B-std::sqrt(w))/A;
                for(int k=0;k<3;++k){const int i=(k+1)%3,j=(k+2)%3;const double ci=O[i]-C[i],cj=O[j]-C[j],a=D[i]*D[i]+D[j]*D[j],b=ci*D[i]+cj*D[j],c=ci*ci+cj*cj-r*r,m=b*b-a*c;if(m>0&&a>1e-18){const double s=(-b-std::sqrt(m))/a;if(s>=tN&&s<best&&std::abs(O[k]+D[k]*s)<C[k])best=s;}}
                if(best>1e29||best>tF)return relief;}
            if(best<=from&&shadowRay&&q.rows<0&&tF>from+.01&&from<to&&contactOn()){double deep=1e30;int out=0;for(int k=0;k<3;++k){const double x=std::abs(e[k]+g[k]*from);deep=std::min(deep,h[k]-x);out+=x>C[k];}
                if(deep>0&&deep<.003&&(out<2||r<.003)){t=std::nextafter(from,1e300);if(t<to){face=0;ln=P{0,1,0};return true;}}}
            if(best<=from||best>=to)return relief;
            face=0;
            t=best;double n[3],l=0;for(int k=0;k<3;++k){const double x=e[k]+g[k]*t;n[k]=std::max(0.,std::abs(x)-C[k])*(x<0?-1:1);l+=n[k]*n[k];}
            if(l<1e-24){int k=0;double m=-1e30;for(int i=0;i<3;++i){const double x=std::abs(e[i]+g[i]*t)-h[i];if(x>m)m=x,k=i;}n[0]=n[1]=n[2]=0;n[k]=e[k]+g[k]*t<0?-1:1;}
            ln=P{n[0],n[1],n[2]}.unit();return true;
        }
        const Bent& b=bent[q.bent];const double e[3]={p.x-q.h.x,p.y-q.h.y,p.z-q.h.z},g[3]={v.x,v.y,v.z},*r=&b.s[0].x;(void)r;double a=-1e30,c=1e30;int cap=2;const double ext[3]={q.reach.x,q.reach.y,q.reach.z};(void)ext;
        const double half[3]={q.s.h.x,q.s.h.y,q.s.h.z};for(int k=0;k<3;++k){const double i=1/(std::abs(g[k])<1e-14?1e-14:g[k]),x=(-half[k]-e[k])*i,y=(half[k]-e[k])*i;if(std::min(x,y)>a)a=std::min(x,y),cap=k;c=std::min(c,std::max(x,y));}
        if(q.shape==Hull&&!stepwise){double A=std::max(a,from),C=c;if(!b.reach(p,v,A,C))return false;if(A>std::max(a,from)+1e-9)a=A,cap=0;c=C;}
        const double leave=c;c=std::min(c,to);const bool outside=a>from;double s=std::max(a,from);if(s>=c)return false;
        if(q.shape==Rib){
            double k=b.bar(p+v*s);if(k>c-s)return false;bool in=k<0;for(int n=0;n<400&&s<c;++n){if(n)k=b.bar(p+v*s);if(in){if(k>0)in=false;s+=std::max(1e-4,std::abs(k));continue;}
                if(k<4e-6){const P x=p+v*s;const double w=2e-5;ln=P{b.bar({x.x+w,x.y,x.z})-b.bar({x.x-w,x.y,x.z}),b.bar({x.x,x.y+w,x.z})-b.bar({x.x,x.y-w,x.z}),b.bar({x.x,x.y,x.z+w})-b.bar({x.x,x.y,x.z-w})}.unit();t=s;face=0;return s>from;}s+=k*.95;}
            return false;
        }
        if(q.shape==Shell&&!stepwise){int id;if(!b.shell(p,v,a,leave,from,to,t,id))return false;face=id;if(id==6)ln={0,0,v.z>0?-1.:1.};else{ln=b.normal(p+v*t,id);if(ln.dot(v)>0)ln=(ln-v*(ln.dot(v)+1e-3)).unit();}return true;}
        const double begin=s;bool leapt=false,spent=false,held=false,cut=false;double T=0,end=leave;P L;int F=0;for(int turn=0;turn<2;++turn){const bool sure=turn;s=begin;
        int id=0;double k=b.free(p+v*s,v,id,sure);
        if(k==0){if(outside&&cap==2){t=s;ln={0,0,v.z>0?-1.:1.};face=6;return true;}
            for(int n=0;n<400&&k==0&&s<c;++n){s+=.002;k=b.free(p+v*s,v,id,sure);}if(k==0){why=5;return false;}if(!sure)why=6;}                        // started within matter: leave it first
        double was=s;bool clear=k>0;                                                    // was: last place known to be free
        const int most=sure?4000000:400;int n=0;for(;n<most&&s<end;++n){
            bool far=false;int next=id;double m=b.free(p+v*s,v,next,sure,&far);leapt|=far;
            if(m==0&&clear&&s-was>2e-6){double hi=s;while(hi-was>1e-6){const double mid=(was+hi)/2;int f=id;if(b.free(p+v*mid,v,f)==0)hi=mid;else was=mid,id=f;}s=hi;}
            // The limit is looked at only here, after the place itself: the last step may have gone into matter that begins before it.
            if(s>=to){cut=true;break;}
            if(m>0)was=s,clear=true;
            // Close to a face is not yet a hit: behind the cut plane of a hollow half body there is only its opening.
            if(m>0&&m<3e-6){int f=next;if(b.free(p+v*(s+2e-5),v,f)>0){id=next;s+=2e-5;continue;}double hi=s+2e-5;for(int j=0;j<7;++j){const double mid=(s+hi)/2;int g=next;if(b.free(p+v*mid,v,g)==0)hi=mid;else s=mid,next=g;}}if(m<3e-6){if(m>0)id=next;const P x=p+v*s;ln=b.normal(x,id);if(ln.dot(v)>0){int f=id;if(b.free(p+v*(s+2e-5),v,f)>0){s+=2e-5;continue;}ln=(ln-v*(ln.dot(v)+1e-3)).unit();}if(!sure&&leapt){held=true;T=s;L=ln;F=id;end=s;break;}t=s;face=id;if(!(s>=from&&s<to))why=7;return s>=from&&s<to;}
            id=next;s+=sure?std::max(m,1e-5):m;}
        spent=n>=most;if(sure){work[3]+=spent;why=why==6?6:spent?1:2;if(held){t=T;ln=L;face=F;return T>=from&&T<to;}return false;}if(why!=6)why=3;if(!spent&&!held&&(b.open&&!cut||!leapt))return false;++work[2];}   // safety net: no hit, but out of steps or a long step where matter is thin
        return false;
    }
    // Nearest thing. Clear glass is noted (first surface, share let through) and looked through.
    // pixel: width of a pixel per metre. Negative: no layers, everything solid. 0: only ropes and cages are left out (shadow rays, `open` has them).
    static bool fine(const Piece& p,P o,double pixel){return p.thin&&(pixel==0||(p.mid-o).size()*pixel*1.5>2*p.girth);}
    bool trace(P o,P d,double from,Seen& out,bool any=false,double pixel=-1,bool panes=false)const{
        const double lim=out.t;double start=from,beyond=from;int glazed=-1;Seen best;P one[3];const double inv[3]={1/(std::abs(d.x)<1e-12?1e-12:d.x),1/(std::abs(d.y)<1e-12?1e-12:d.y),1/(std::abs(d.z)<1e-12?1e-12:d.z)},O[3]={o.x,o.y,o.z};(void)one;
        for(int turn=0;turn<6;++turn){
            double t=lim;int hit=-1,face=0;P ln;struct Wait {int node;double a;} st[96];int n=0;const auto enter=[&](int i){const Node& q=node[i];double a=start,b=t;for(int k=0;k<3;++k){const double x=(q.lo[k]-O[k])*inv[k],y=(q.hi[k]-O[k])*inv[k];a=std::max(a,std::min(x,y));b=std::min(b,std::max(x,y));}return a>b?1e300:a;};{const double a=enter(0);if(a<1e300)st[n++]={0,a};}
            if(!fan.empty()){n=0;int won=-1;double past=t;if(eight(o,d,inv,start,t,any,[&](int i){const int k=order[i];const Piece& p=piece[k];if(any&&p.kind==Glass||panes&&p.kind!=Glass||pixel>=0&&fine(p,o,pixel))return false;double s;P m;int f=0;if(!meet(p,o,d,k==glazed?beyond:start,past,s,m,f)||won>=0&&s==t&&!sooner(i,won,O,inv,start)||won<0&&!(s<t))return false;t=s;past=std::nextafter(t,1e300);won=i;hit=k;ln=m;face=f;if(!any)return false;out.t=s;out.piece=hit;return true;}))return true;}
            while(n){const Wait w=st[--n];if(w.a>t)continue;const Node& q=node[w.node];                    // the nearer box first; what lies beyond the hit is dropped
                if(q.b<0){for(int i=q.a;i<q.a-q.b;++i){const Piece& p=piece[order[i]];if(any&&p.kind==Glass||panes&&p.kind!=Glass||pixel>=0&&fine(p,o,pixel))continue;double s;P m;int f=0;if(meet(p,o,d,order[i]==glazed?beyond:start,t,s,m,f)){t=s;hit=order[i];ln=m;face=f;if(any){out.t=s;out.piece=hit;return true;}}}}
                else{Wait x{q.a,enter(q.a)},y{q.b,enter(q.b)};if(x.a<y.a)std::swap(x,y);if(x.a<1e300)st[n++]=x;if(y.a<1e300)st[n++]=y;}}
            if(hit<0){out.through=best.through;out.pane=best.pane;out.paneT=best.paneT;out.paneN=best.paneN;return false;}
            const Piece& p=piece[hit];const P world=(p.shape==Exact?p.s.u*ln.x+p.s.v*ln.y+p.s.w*ln.z:p.f.out(ln)).unit();
            if(panes){const P x=o+d*t;out={t,world,p.shape==Exact?P{(x-p.s.c).dot(p.s.u),(x-p.s.c).dot(p.s.v),(x-p.s.c).dot(p.s.w)}:p.f.in(x),ln,hit,face};return true;}
            if(p.kind==Glass){const double c=std::max(.05,std::abs(world.dot(d))),f=.04+.96*std::pow(1-c,5);if(!best.pane)best.pane=true,best.paneT=t,best.paneN=world;best.through*=(1-f)*(1-f)*std::pow(.93,1/std::sqrt(1-(1-c*c)/2.31));start=t;beyond=t+.010/std::max(.2,c);glazed=hit;continue;}
            const double th=best.through,pt=best.paneT;const bool pane=best.pane;const P pn=best.paneN;const P x=o+d*t;out={t,world,p.shape==Exact?P{(x-p.s.c).dot(p.s.u),(x-p.s.c).dot(p.s.v),(x-p.s.c).dot(p.s.w)}:p.f.in(x),ln,hit,face,th,pane,pt,pn};return true;
        }
        out.through=best.through;out.pane=best.pane;return false;
    }
    bool blocked(P o,P d,double from,double to,double pixel=-1)const{Seen s;s.t=to;struct Mark{bool was=shadowRay;Mark(){shadowRay=true;}~Mark(){shadowRay=was;}} mark;return trace(o,d,from,s,true,pixel);}
    // One bar against a pixel (or, for shadows, against the sun's disc): its share, distance and the side it shows.
    bool bar(const Piece& p,P o,P d,double from,double far,double pixel,double& t,double& share,P& n)const{
        P c,a;double r=p.girth,half=0;
        if(p.shape==Rib){const P q=p.f.in(o),v=p.f.turn(d);if(std::abs(v.z)<1e-6)return false;t=-q.z/v.z;if(t<=from||t>=far)return false;const P x=q+v*t;const Bent& b=bent[p.bent];const Sec& s=b.s[0];if(b.half&&(x.y-s.y)*b.half<0)return false;
            const double e=1e-5,g=Bent::gauge(s,x.x,x.y);if(g<.2)return false;P out{(Bent::gauge(s,x.x+e,x.y)-g)/e,(Bent::gauge(s,x.x,x.y+e)-g)/e,0};const double slope=out.size();if(slope<1e-9)return false;out=out*(1/slope);const double off=(g-1)/slope;c=p.f.b+p.f.out(x-out*off);a=p.f.out(P{-out.y,out.x,0}).unit();half=1e9;}
        else{c=p.s.c;a=p.s.v;half=p.s.h.y;}
        const P side0=a.cross(d);const double l=side0.size();if(l<1e-6)return false;const P side=side0*(1/l),w=o-c;const double miss=w.dot(side),ad=a.dot(d);t=(ad*w.dot(a)-w.dot(d))/(l*l);if(t<=from||t>=far)return false;
        const double foot=std::max(t*pixel,1e-6);if(std::abs(miss)>r+foot*.5)return false;const double along=w.dot(a)+t*ad;share=covers(miss,r,foot);if(half<1e8)share*=std::clamp((half+foot*.5-std::abs(along))/foot,0.,1.);if(!(share>0))return false;
        const double k=std::clamp(miss/r,-.7,.7);const P face=(d*-1.+a*ad).unit();n=(face*std::sqrt(1-k*k)+side*k).unit();return true;
    }
    // Where a ray meets the plane of a rotor: share of blades and, once its bars are far below a pixel, of the two cages; exact circles, no steps.
    static double old(double foot){return step(.030,.065,foot);}                                // 0: cage bar by bar, 1: cage as an even grating
    // Layers along a ray, nearest first, at most one a rotor: rotors, wires, dirt on the first pane.
    int layers(P o,P d,double from,double far,double pixel,Layer* out,int most)const{
        int n=0;const auto give=[&](const Layer& l){if(!(l.share>.002))return;int i=n<most?n++:l.t<out[most-1].t?most-1:-1;if(i<0)return;for(;i>0&&out[i-1].t>l.t;--i)out[i]=out[i-1];out[i]=l;};
        for(const Disc& g:discs){
            const P q=g.f.in(o),v=g.f.turn(d);const double R=g.R+.06,H=g.H+.08;                 // the flat can round it
            double a=from,b=far;{const double A=v.x*v.x+v.z*v.z,B=q.x*v.x+q.z*v.z,C=q.x*q.x+q.z*q.z-R*R;if(A>1e-12){const double w=B*B-A*C;if(w<=0)continue;const double s=std::sqrt(w);a=std::max(a,(-B-s)/A);b=std::min(b,(-B+s)/A);}else if(C>0)continue;const double i=1/(std::abs(v.y)<1e-9?1e-9:v.y),x=(-H-q.y)*i,y=(H-q.y)*i;a=std::max(a,std::min(x,y));b=std::min(b,std::max(x,y));if(a>=b)continue;}
            double keep=1,all=0;Layer l;P normal{0,0,0};const auto add=[&](double s,double t,P n,P colour,double rough,double metal){if(!(s>0))return;keep*=1-s;all+=s;l.t+=t*s;normal=normal+n*s;l.colour=l.colour+colour*s;l.rough+=rough*s;l.metal+=metal*s;};l.rough=0;l.colour={0,0,0};
            const double away=(g.f.b-o).size(),even=old(away*pixel);const Kind& W=kinds[g.kind];
            if(std::abs(v.y)>1e-6){const double t=-q.y/v.y;const P x=q+v*t;const double rad=std::hypot(x.x,x.z);P n;if(const double s=t>from&&t<far?g.cover(x,v,n):0;s>0){
                // Blades: width over the length of the circle; seen at a slant their twist shows more of them. The film's open time covers two passes of five blades, a trace of them stays.
                const double phi=std::atan2(x.x,x.z);
                const double trace=1+.16*std::cos(g.n*(phi-g.turn));
                // Edge of the disc soft by a pixel.
                const double foot=std::max(1e-6,t*pixel),rim=std::clamp((g.at[3][0]-rad)/foot+.5,0.,1.);add(std::min(.95,s*trace)*rim,t,g.f.out(n.dot(v)>0?n*-1.:n),g.tint*.92,.30,0);}}
            if(even<1)for(int i:g.bars){const Piece& p=piece[i];if(!fine(p,o,pixel))continue;double t,s;P m;if(!bar(p,o,d,from,far,pixel,t,s,m))continue;const Kind& K=kinds[p.kind];Seen seen;seen.t=t;seen.n=m;seen.ln=P{m.dot(p.s.u),m.dot(p.s.v),m.dot(p.s.w)};if(p.shape==Rib)seen.ln=p.f.turn(m);seen.piece=i;const P x=o+d*t;seen.local=p.shape==Exact?P{(x-p.s.c).dot(p.s.u),(x-p.s.c).dot(p.s.v),(x-p.s.c).dot(p.s.w)}:p.f.in(x);const P c=s>.04&&pixel>0?look(seen,x,std::max(t*pixel,1e-4)).colour:p.tint;add(s*(1-even),t,m,c,K.rough,K.metal);}
            if(even>0&&std::abs(v.y)>1e-6)for(int side:{-1,1}){const double t=(side*g.H-q.y)/v.y;if(t<=from||t>=far)continue;const P x=q+v*t;const double rad=std::hypot(x.x,x.z),foot=t*pixel;if(rad>g.R+foot*.5)continue;
                const double bars=16*2*.0065/(2*M_PI*std::max(.17,rad)),hoops=4*2*.0045/(g.R*.75),low=std::abs(v.y),open=std::clamp((g.R-rad)/std::max(foot,1e-6)+.5,0.,1.);const P up=g.f.out(P{0,v.y>0?-1.:1.,0});add(std::min(.9,(1-(1-bars)*(1-hoops))*2/(1+low))*even*open,t,up,g.bars.empty()?P{.3,.3,.3}:piece[g.bars[0]].tint,.5,1);}
            if(all>0){const double i=1/all;l.t*=i;l.colour=l.colour*i;l.rough*=i;l.metal*=i;l.flat=normal.size()>1e-6?normal.unit():d*-1.;l.share=1-keep;give(l);}
        }
        wired(o,d,from,far,pixel,[&](int i){const Piece& p=piece[i];if(!fine(p,o,pixel))return;Layer l;if(!bar(p,o,d,from,far,pixel,l.t,l.share,l.flat))return;l.colour=p.tint;l.rough=kinds[p.kind].rough;l.metal=kinds[p.kind].metal;give(l);});
        if(pixel>0){Layer l;if(dirt(o,d,from,far,pixel,l))give(l);}
        return n;
    }
    // Share of light that rotors, cages and ropes let through; the sun's disc softens them. Exactly 1 where nothing is in the way.
    double open(P o,P d,double from,double far)const{
        constexpr double Sun=.0093;double keep=1;
        for(const Disc& g:discs){
            const P q=g.f.in(o),v=g.f.turn(d);const double R=g.R+.06,H=g.H+.08;const double i=1/(std::abs(v.y)<1e-9?1e-9:v.y),x0=(-H-q.y)*i,x1=(H-q.y)*i,a=std::max(from,std::min(x0,x1)),b=std::min(far,std::max(x0,x1));if(a>=b)continue;
            const double A=v.x*v.x+v.z*v.z,B=q.x*v.x+q.z*v.z,C=q.x*q.x+q.z*q.z-R*R,w=B*B-A*C;if(A>1e-12?(w<=0||(-B-std::sqrt(w))/A>=b||(-B+std::sqrt(w))/A<=a):C>0)continue;
            const double even=old((g.f.b-o).size()*Sun);
            const double t=-q.y*i,low=std::abs(v.y);const P x=q+v*t;P face;
            if(t>from&&t<far)keep*=1-g.cover(x,v,face);
            if(even<1)for(int k:g.bars){double s,u;P m;if(bar(piece[k],o,d,from,far,Sun,u,s,m))keep*=1-s*(1-even);}
            if(even>0)for(int side:{-1,1}){const double u=(side*g.H-q.y)*i;if(u<=from||u>=far)continue;const P y=q+v*u;const double r=std::hypot(y.x,y.z);if(r>g.R)continue;const double bars=16*2*.0065/(2*M_PI*std::max(.17,r)),hoops=4*2*.0045/(g.R*.75);keep*=1-std::min(.9,(1-(1-bars)*(1-hoops))*2/(1+low))*even;}
        }
        wired(o,d,from,far,Sun,[&](int k){double s,u;P m;if(bar(piece[k],o,d,from,far,Sun,u,s,m))keep*=1-s;});
        return keep;
    }
    // What lies on a pane: a thin film, dust gathered in the corners, the track of the wiper with its rim, hair lines the way it is wiped.
    bool dirt(P o,P d,double from,double far,double pixel,Layer& l)const{
        Seen s;s.t=far;if(!trace(o,d,from,s,false,-1,true))return false;const Piece& p=piece[s.piece];const P x=o+d*s.t;const double px=s.t*pixel,id=p.id&4095;const P e=s.local;double edge=1e3,low=0,u=e.x,v=e.y;
        if(p.shape==Exact&&p.s.kind==civ::Loft){const double*k=p.s.s;const P h=p.s.h;const double Y=e.y/h.y,half=(k[0]+k[2]*Y)*h.x;edge=std::max(0.,std::min(half-std::abs(e.x),h.y-std::abs(e.y)));low=1-std::clamp((e.y+h.y)/.22,0.,1.);}
        else if(p.shape==RoundBox){edge=std::max(0.,std::min(p.h.x-std::abs(e.x),p.h.y-std::abs(e.y)));}else if(p.shape==Exact)edge=std::max(0.,p.s.h.x-std::hypot(e.x,e.z));else{u=e.z;v=e.x;}
        const auto F=[&](double w){return px<w*.3?1.:1-step(.3,1,px/w);};const double cloud=.5+F(.3)*(noise(u/.21,v/.17,id+61)-.5),fleck=.5+F(.05)*(noise(u/.03,v/.026,id+62)-.5);
        double film=.012+.030*step(.35,.85,cloud),dust=(.34*std::exp(-edge/.022)+.10*std::exp(-edge/.075)*(1+1.6*low))*(.45+1.1*fleck*cloud),hair=0;
        for(const int wipe_:wipes){const Mark& m=marks[wipe_];const P q=m.f.in(x);if(std::abs(q.z)>.16)continue;const double r=std::hypot(q.x,q.y),a=std::atan2(q.x,q.y),w=std::max(px,.0015);const double out=std::max({m.h.y-r,r-m.h.x,(std::abs(a)-m.h.z)*r});const double in=1-step(-w,w,out);film*=1-.75*in;dust*=1-.8*in;dust+=.16*std::exp(-std::pow(std::max(0.,out)/.020,2))*step(-.5*w,.5*w,out)*(.6+.8*fleck);
            // Streaks along the way of the rubber, only inside the track.
            film+=in*.030*F(.012)*step(.62,.9,noise(r/.006,a/1.3,id+63));}
        for(int i=0;i<3;++i){const double g=.35+.9*i+.4*hash(id,i,71),c=std::cos(g),q=std::sin(g),A=u*c+v*q,B=v*c-u*q,row=std::floor(B/.055),on=hash(row,std::floor(A/.17),id,72+i);if(on>.30)continue;const double off=std::abs(B/.055-row-.5-(hash(row,id,75+i)-.5)*.7)*.055,len=std::abs(frac(A/.17)-.5);if(len<.36)hair+=covers(off,.00016,std::max(px,1e-5))*.5;}
        l.t=s.t;l.share=std::clamp(film+dust+hair,0.,.75)/std::max(.30,std::abs(s.n.dot(d)))*.9;l.share=std::min(l.share,.80);l.flat=s.n.dot(d)>0?s.n*-1.:s.n;l.colour={.44,.38,.30};l.rough=.95;l.metal=0;return true;
    }
    static double height(const Kind& K,int kind,double u,double v,double id,double px,double groove=-1){
        const double row=std::floor(v/K.ch),uu=u/K.cl+(int64_t(row)&1?K.bond:0),du=std::min(frac(uu),1-frac(uu))*K.cl,dv=std::min(frac(v/K.ch),1-frac(v/K.ch))*K.ch,jd=std::min(du,dv);double h=0;
        if(K.joint>0&&(groove<0?px<K.joint*4:groove>0))h-=(groove<0?1.:groove)*K.joint*.8*(1-step(K.joint*.6,K.joint*1.5,jd));
        if(K.rivet>0&&px<.03){const double a=frac((du<dv?v:u)/K.rivet)-.5,b=(jd-.07)/K.rivet;h+=.006*(1-step(.008,.016,std::hypot(a,b)*K.rivet));}
        if(px<.05&&!(kind==Fabric&&groundOn()))h+=K.grain*(kind==10?.006*noise(u/.9,v/.012,id):.010*noise(u/.045,v/.045,id)+.02*noise(u/.21,v/.21,id));
        if(kind==Cord&&px<.004)h+=.0006*std::abs(std::sin(u/.0021))*std::abs(std::sin(v/.0034));
        if(kind==Fabric&&px<.02)h+=groundOn()?.0022*noise(u/.24,v/.19,id+6):.0045*noise(u/.11,v/.028,id+6)+.0012*noise(u/.022,v/.016,id+7);
        if(K.fine)return h;
        if(px<1)h+=(K.metal>0?.004:.003)*hash(std::floor(uu),row,id,6)*step(K.joint,K.joint*3,jd)+(K.metal>0?.010*noise(u/.8,v/.7,id):0);
        return h;
    }
    // put-district.py: whose quarter a point of a city wall lies in, and the coat of its house
    static bool districtOn(){static const bool on=[]{const char* s=std::getenv("PERI_CIV_DISTRICT");return s&&std::atoi(s)>0;}();return on;}
    struct Quarter {building::Site site;int part=0;P mean;double late=0;};      // late: hours by which this quarter goes to bed before the others (some early, one in five long awake)
    static const Quarter& quarter(unsigned id){
        static const std::array<Quarter,64> all=[]{std::array<Quarter,64> a;
            static constexpr int home[10][3]={{building::Limestone,building::Slate,building::Larch},{building::RedSandstone,building::Limestone,building::Oak},{building::Basalt,building::Chalk,building::NoWood},{building::Tuff,building::Basalt,building::Cedar},{building::Sandstone,building::Slate,building::Pine},{building::Chalk,building::Clay,building::Oak},{building::Laterite,building::Coral,building::Palm},{building::Slate,building::Granite,building::Birch},{building::Clay,building::Limestone,building::Pine},{building::Marble,building::Schist,building::Cedar}};
            for(unsigned i=0;i<64;++i){Quarter& q=a[i];building::Site& s=q.site;const int k=int(i%10);s.on=true;s.rock=home[k][0];s.rock2=home[k][1];s.wood=home[k][2];s.warm=4+20*building::luck(i,301);s.rain=300+900*building::luck(i,302);s.sun=.5;s.snow=0;s.wealth=.25+.65*building::luck(i,303);s.age=.2+.6*building::luck(i,304);s.culture=11+i*7;s.air=0;s.plate=0;
                const double u=building::luck(i,305),n=building::luck(i,306);q.late=n<.2?-2.2:n<.5?0:n<.8?2.2:3.6;q.part=k==8||(k==1&&u<.4)?int(building::Bricks):u<.55?int(building::Plastered):int(building::Wall);building::C m;for(unsigned h=0;h<48;++h){const building::C c=one(q,building::hash(h,i+77),h/4);m.x+=c.x/48;m.y+=c.y/48;m.z+=c.z/48;}q.mean=P{m.x,m.y,m.z};}return a;}();
        return all[id&63];}
    static building::C one(const Quarter& q,unsigned house,unsigned street){const double u=building::luck(house,311);const int part=u<.90?q.part:u<.95?int(building::Plastered):int(building::Wall);return building::coat(q.site,part,house,street).c;}
    // One quarter for a point in space, so that a front, its side walls and the balconies before it belong together.
    static const Quarter& quarterAt(P w){
        const double y=(std::floor(w.y/42)+.5)*42,a=(std::floor(.87*(w.x+w.z)/24)+.5)*24+30*std::sin(y/31.),c=y+14*std::sin(a/71.);      // borders run between houses and storey blocks, never across a wall
        const double u=a/250,v=c/105,iu=std::floor(u),iv=std::floor(v);double best=1e9;unsigned id=0;
        for(int i=-1;i<=1;++i)for(int j=-1;j<=1;++j){const unsigned k=building::hash(unsigned(int(iu)+i+4096),unsigned(int(iv)+j+4096));const double du=(iu+i+.12+.76*building::luck(k,1)-u)*2.38,dv=iv+j+.12+.76*building::luck(k,2)-v,d=du*du+dv*dv;if(d<best)best=d,id=k;}return quarter(id>>7);}
    static P districtWall(const lit_opening::Front& f,double x,double y,P world,double px,long long body,int kind,P tint){
        if(lit_opening::houseFront(f.W)){      // a house of its own
            if(kind==11||kind==7||kind==10)return tint;const Quarter& q=quarterAt(world);const unsigned id=unsigned(lit_opening::mixed(std::uint64_t(body))>>20),street=1u+unsigned(int(std::floor((world.x+world.z*.31)/85))*37+int(std::floor(world.z/60)))%9973u;const double u=building::luck(id,321);
            const int part=u<.52?int(building::Plastered):u<.80?int(building::Wall):int(building::Bricks);const building::C h=building::coat(q.site,part,id,street).c;const double m=.12+.38*std::clamp((px-1.5)/9,0.,1.);return P{h.x+(q.mean.x-h.x)*m,h.y+(q.mean.y-h.y)*m,h.z+(q.mean.z-h.z)*m};}
        const Quarter& q=quarterAt(world);const double far=std::clamp((px-9)/21,0.,1.);if(far>=1)return q.mean;
        const auto w=lit_opening::place(f,x,y).whole;const building::C h=one(q,unsigned(w^(w>>32)),unsigned(int(std::floor(x/120)))+unsigned(f.seed));const double m=.42+.58*far;return P{h.x+(q.mean.x-h.x)*m,h.y+(q.mean.y-h.y)*m,h.z+(q.mean.z-h.z)*m};}      // neighbours build alike: a house differs from its quarter, but does not leave it
    // What the surface is made of at a point. px: width of a pixel there in metres (distance x angle), so detail goes by angle.
    Look look(const Seen& s,P world,double px,P ray=P{0,0,0})const{
        const Piece& q=piece[s.piece];const int laid=q.field<0&&q.shape==RoundBox&&s.ln.y>.9?q.along:0;const Kind& K=laid>0?paves[laid-1]:kinds[q.kind];Look o;o.normal=s.n;P c=q.tint;if(districtOn()&&(q.kind==1||q.kind==3||q.kind==4)&&q.shape==RoundBox&&std::abs(s.n.y)<.5&&q.h.y>.4&&q.h.y*std::max(q.h.x,q.h.z)>1.2){const P m=quarterAt(world).mean;const double old=.2126*c.x+.7152*c.y+.0722*c.z,k=std::clamp(.55+1.1*old,.7,1.25);c=mix(c,m*k,lit_opening::houseFront(2*std::max(q.h.x,q.h.z))?.22:.72);}double rough=K.rough,metal=K.metal;
        if(q.kind==Lamp||q.kind==Screen){o.colour=q.kind==Lamp?P{.75,.72,.66}:P{.02,.025,.03};o.tint=q.tint;o.glow=q.glow;o.rough=K.rough;
            if(q.kind==Screen){const double f=1-step(.3,1,px/.006),row=frac(s.local.y/.012)<.5&&hash(std::floor(s.local.x/.009),std::floor(s.local.y/.012),q.id&4095)>.45?1:0;o.glow*=mix(.3,row,f)*.4;}return o;}
        if(q.kind==20&&q.shape==RoundBox&&q.garden<0&&s.ln.y>.95&&(std::min(q.h.x,q.h.z)>4||q.field>=0)&&furrow()){const int use=q.field;      // furrow-patch.py
            const double g=double(q.id&4095),x=s.local.x+q.h.x,z=s.local.z+q.h.z,W=2*q.h.x,L=2*q.h.z;const auto F=[&](double w){return px<w*.3?1.:1-step(.3,1,px/w);};const auto wave=[&](double w,double k){const double v=F(w);return v>0?.5+v*(noise(x/w,z/w,g+k)-.5):.5;};
            // Plots: strips across the field, each cut into pieces of its own length.
            const double nx=std::max(1.,std::floor(W/13+.5)),sx=W/nx,col=std::min(nx-1,std::floor(x/sx)),nz=std::max(1.,std::floor(L/(17+14*hash(col,1,g+1))+.5)),sz=L/nz,shift=nz>1?(hash(col,2,g+2)-.5)*.5:0,zz=z/sz+shift,row=std::clamp(std::floor(zz),0.,nz-1);
            const double dx=std::min(nx>1?std::min(col>0?x-col*sx:1e3,col<nx-1?(col+1)*sx-x:1e3):1e3,1e3),dz=std::min(row>0?(zz-row)*sz:1e3,row<nz-1?(row+1-zz)*sz:1e3),rim=std::min({x,z,W-x,L-z});
            const double way=std::min({dx-(.30+.25*hash(col,3,g+3)),dz-.28,rim-.35})+.22*(wave(1.1,4)-.5)+.10*(wave(.3,5)-.5),path=1-step(-.12-px*.5,.12+px*.5,way);
            const double kind=use<0?hash(col,row,g+6):use==0?.3:use==1?.2:use==2?.7:use==3?.75:.9,turn=use<0?hash(col,row,g+7):q.along?0.:1.,gap=use==1?1.2:use==0?.45+.2*hash(g,1,8):.62+.34*hash(col,row,g+8),along=turn<.68?x:z,other=turn<.68?z:x,bend=.16*(noise(other/6.5,along/9,g+9)-.5)+.05*(noise(other/1.1,along/1.3,g+10)-.5);
            const double deep=kind<.66?1.:kind<.84?.35:0.,fr=F(gap),ph=6.2831853*(along+bend)/gap,head=step(.1,1.1,way),clod=F(.22);
            const double up=.5+.5*std::cos(ph),age=.82+.36*hash(col,row,g+11);
            P c0=q.tint*(age*(.80+.40*wave(3.1,12))*(.82+.36*wave(.42,13))*(.86+.28*wave(.07,14)));
            c0=c0*(1+fr*deep*head*(.62*(up-.5)));                                                   // the crest is dry and light, the furrow damp
            const double lump=kind>=.84?1.:.45,cl=noise(x/.22,z/.19,g+15);c0=c0*(1+clod*lump*.7*(cl-.5));
            const double stone=F(.09)*step(.90,.94,noise(x/.09+3.1,z/.08,g+16))*step(.45,.7,wave(5,17));c0=mix(c0,P{.24,.22,.19},stone*.8);
            const P trod=(q.tint*1.55+P{.022,.019,.015})*(.86+.28*wave(.8,18))*(.9+.2*wave(.06,19));o.colour=mix(c0,trod,path);o.rough=.96;o.metal=0;
            P tilt{};const double A=fr*deep*head*(1-path)*.055*6.2831853/gap*std::sin(ph);(turn<.68?tilt.x:tilt.z)+=A;
            const double e=std::max(px,.02);if(clod>0){const auto H=[&](double X,double Z){return .034*lump*noise(X/.22,Z/.19,g+15)+.012*noise(X/.07,Z/.07,g+14)*F(.07);};const double h0=H(x,z);tilt=tilt+P{-(H(x+e,z)-h0)/e,0,-(H(x,z+e)-h0)/e}*(clod*(1-.75*path));}
            if(use>=0){const double across=q.along?x-W/2:z-L/2,run=q.along?z:x,wide=q.along?W:L;      // put-field.py
                if(use==1){const double f=F(.35),lane=std::abs(frac((across+W)/1.2)-.5)*1.2,e=std::max(.03,px*.5),foot=step(.42-e,.42+e,lane);o.colour=mix(o.colour,trod,.8*(f*foot+(1-f)*.3));}
                if(use==2){const double f=F(1.4),cx=(frac(x/4.5)-.5)*4.5,cz=(frac(z/4.5)-.5)*4.5,r=std::hypot(cx,cz)+.25*(wave(.6,21)-.5),e=std::max(.05,px*.5);o.colour=mix(o.colour,o.colour*.55,f*(1-step(.75-e,.75+e,r))+(1-f)*.09);}
                if(std::abs(q.rill)<wide/2+1.5){const double d=std::abs(across-q.rill+.03*std::sin((q.along?world.z:world.x)/2.3)),e=std::max(.008,px*.5),in=1-step(.21-e,.21+e,d),curb=(1-step(.36-e,.36+e,d))*(1-in),seam=F(.03)*(1-step(.012,.012+e,std::abs(frac(run/.62)-.5)*.62));
                    o.colour=o.colour*(1-.42*std::exp(-std::max(0.,d-.36)/.7));o.colour=mix(o.colour,P{.33,.31,.27}*((.8+.4*hash(std::floor(run/.62),across>0?1.:0.,g))*(1-.5*seam)),curb);o.colour=mix(o.colour,P{.030,.034,.026},in);o.rough=mix(o.rough,.16,in);tilt=tilt*(1-in)*(1-curb);
                    if(in>.5&&px<.1){const double a=run/.31+4*noise(run/1.7,across/.2,g);tilt=tilt+P{.02*std::sin(a),0,.02*std::cos(1.3*a)};}}}
            o.normal=q.f.out((s.ln+tilt).unit()).unit();return o;}
        if(q.garden>=0){
            const double g=double(q.garden),x=world.x,z=world.z;const auto F=[&](double w){return px<w*.3?1.:1-step(.3,1,px/w);};      // 1: a pattern this wide is seen, 0: only its mean
            const auto wave=[&](double w,double k){const double f=F(w);return f>0?.5+f*(noise(x/w,z/w,g+k)-.5):.5;};
            if(s.n.y<.9){const double deep=q.h.y-s.local.y;const P grass{.075,.135,.040},soil{.105,.074,.045};const double rag=.05+.09*wave(.3,60),in=1-step(rag,rag+.03+px,deep),stone=F(.12)*step(.80,.88,noise(x/.12+z/.17,world.y/.10,g+61));
                o.colour=mix(mix(soil*(.7+.6*wave(.22,62)),P{.24,.22,.19},stone),grass*(.8+.4*wave(.09,63)),in);o.rough=.95;o.metal=0;return o;}
            if(q.garden==9){                                                                      // a bank: by height over the water (4.0): wet stones, pebbles and sand, then grass that thins out downwards
                const double h=world.y-4+.35*(wave(2.3,70)-.5)+.5*(wave(9,71)-.5),stone=F(.16)*step(.50,.72,noise(x/.16,z/.13,g+72)),tint=.75+.5*wave(.21,73);const P sand{.330,.285,.205},peb=mix(P{.30,.28,.25},P{.17,.165,.155},wave(.34,74));
                P c1=mix(sand*(.85+.3*wave(.7,75)),peb*tint,.35+.55*stone*(1-step(.7,1.3,h)));const double green=step(.75,1.5,h+.5*(wave(.6,76)-.5));c1=mix(c1,mix(P{.070,.130,.036},P{.150,.155,.060},wave(4.1,77))*(.6+.5*wave(.3,78)+.3*wave(.05,79)),green);
                const double wet=1-step(.02,.22,h);o.colour=c1*(1-.55*wet);o.rough=.92-.55*wet;o.metal=0;const double e=std::max(px,.03),fine=F(.35);if(fine>0){const auto H=[&](double X,double Z){return .035*noise(X/.16,Z/.13,g+72)+.03*noise(X/.5,Z/.5,g+80);};const double h0=H(x,z);o.normal=(s.n+P{-(H(x+e,z)-h0)/e,0,-(H(x,z+e)-h0)/e}*(fine*.8)).unit();}return o;}
            // Paths: two families of lines that bend with the land; between them the pieces of ground.
            const double bx=9*(noise(x/70,z/90,g+1)-.5)+2.2*(noise(x/17,z/19,g+2)-.5),bz=9*(noise(x/85,z/65,g+3)-.5)+2.2*(noise(x/16,z/21,g+4)-.5),a=(x+bx)/37,b=(z+bz)/49;
            const double row=std::floor(b),shift=hash(row,3,g+5)*.8,aa=a+shift,col=std::floor(aa),da=std::min(aa-col,1-aa+col)*37,db=std::min(b-row,1-b+row)*49,wide=.75+.5*hash(row,0,g+6),off=std::min(da-.55,db-wide);      // metres from the edge of the nearest path
            const double kind=hash(col,row,g+7),tone=hash(col,row,g+8),turn=hash(col,row,g+9);const double rag=.35*(wave(.8,10)-.5),path=1-step(-.10-px*.5,.10+px*.5,off+rag);
            const double big=wave(11,11),mid=wave(2.6,12),small=wave(.45,13),blade=wave(.05,14);P c0;double rough=.95,lift=0;
            const P lawn=mix(P{.062,.125,.034},P{.105,.150,.046},.55*big+.45*mid)*(.72+.35*small+.21*blade);
            if(kind<.46)c0=lawn*(.9+.2*tone);
            else if(kind<.66){const double dry=.35+.5*tone;c0=mix(P{.085,.135,.040},P{.205,.180,.080},dry*(.35+.9*mid*big*2))*(.65+.45*small+.25*blade);      // meadow, flowers in drifts
                const double drift=step(.55,.75,wave(3.7,15)),dot=F(.09)*step(.86,.92,noise(x/.09,z/.09,g+16))+(1-F(.09))*.09;const P bloom=turn<.35?P{.62,.52,.10}:turn<.7?P{.55,.55,.50}:P{.34,.16,.42};c0=mix(c0,bloom,dot*drift);lift=.5;}
            else if(kind<.88){const double w=turn<.5?x:z,l=turn<.5?z:x,line=w/.85,f=F(.85),cut=std::abs(frac(line)-.5)*2,bed=f*(1-step(.45,.62,cut))+(1-f)*.53;const double crop=hash(std::floor(line/6),std::floor(l/7),g+17),up=.35+.65*crop;      // kitchen beds: rows of plants, bare earth between
                const P earth=P{.110,.078,.048}*(.75+.5*wave(.18,18)),leaf=mix(P{.060,.130,.030},P{.120,.185,.070},crop)*(.65+.7*wave(.16,19));c0=mix(earth,leaf,bed*up);}
            else c0=mix(lawn,P{.120,.088,.055},.8*(1-step(.6,1.3,std::hypot(frac(x/6.2)-.5,frac(z/6.2)-.5)*6.2+rag))*F(3)+(1-F(3))*.05);      // orchard: open earth round the trunks
            const double tread=(1-step(0,1.6,off))*(.25+.5*mid);c0=mix(c0,P{.150,.118,.075}*(.85+.3*small),tread*.75);
            const double gravel=.5+F(.03)*(noise(x/.03,z/.03,g+20)-.5);const P way=mix(P{.255,.225,.180},P{.310,.285,.240},hash(row,1,g+21))*(.80+.22*small+.18*gravel);
            o.colour=mix(c0,way,path);o.rough=rough;o.metal=0;
            const double e=std::max(px,.02),fine=F(.35)*(1-path);if(fine>0){const auto H=[&](double X,double Z){return .030*noise(X/.45,Z/.45,g+13)+(px<.03?.012*noise(X/.05,Z/.05,g+14):0);};const double h0=H(x,z);o.normal=(s.n+P{-(H(x+e,z)-h0)/e,0,-(H(x,z+e)-h0)/e}*(fine*(.8+lift))).unit();}
            return o;}
        if(q.water&&s.n.y>.9){                                       // a sheltered lake: eight trains of small waves, the gusts make some water rougher than other
            const double gust=.55+.9*noise(world.x/61,world.z/47,3);double sx=0,sz=0,lost=.00002;
            static constexpr double wave[8][4]={{8.7,.0050,.35,1.1},{5.3,.0060,-.42,4.0},{3.1,.0070,.12,2.3},{1.9,.0080,.71,.4},{1.13,.0085,-.25,5.2},{.67,.0085,.93,3.3},{.39,.0080,-.80,1.7},{.23,.0070,.28,.9}};      // length, slope, way, phase
            static const bool run=[]{const char* s=std::getenv("PERI_CIV_LAKEMOVE");return s&&std::atoi(s)>0;}();
            for(int i=0;i<8;++i){const double* w=wave[i];const double seen=1-step(.18,.55,px/w[0]),a=w[1]*gust;lost+=.5*a*a*(1-seen*seen);if(!(seen>0))continue;
                const double cx=std::cos(w[2]+.6),cz=std::sin(w[2]+.6),bend=2.2*noise(world.x/(w[0]*4.3),world.z/(w[0]*3.7),40+i),g=a*seen*std::cos(6.2831853/w[0]*(world.x*cx+world.z*cz)+w[3]+bend*3-(run?std::sqrt(9.81*6.2831853/w[0])*civcity::lens.now:0));sx+=g*cx;sz+=g*cz;}
            o.colour=q.tint;
            if(q.deep>0){                                            // put-canal.py
                const double l=ray.size(),c=l>0?std::min(1.,std::abs(ray.dot(s.n))/l):1,way=q.deep*(1+1/std::sqrt(1-(1-c*c)*.5653));      // down with the light, back along the bent ray
                const P T{std::exp(-(.30+.35*q.cloud)*way),std::exp(-(.05+.45*q.cloud)*way),std::exp(-(.07+.85*q.cloud)*way)};o.colour=P{.17*T.x+q.tint.x*(1-T.x),.155*T.y+q.tint.y*(1-T.y),.115*T.z+q.tint.z*(1-T.z)};
                if(q.walls>0){const P h=q.shape==RoundBox?q.h:q.s.h;double d=h.z-std::abs(s.local.z);if(q.walls>1)d=std::min(d,h.x-std::abs(s.local.x));d-=q.inset;const double wide=std::max(.45,px);o.colour=o.colour*(1-.72*std::exp(-std::max(0.,d)/wide)*.45/wide);}}
            o.normal=P{-sx,1,-sz}.unit();o.rough=.05;o.metal=0;o.spread=lost;return o;}
        if(q.front>=0&&q.shape==RoundBox){int a=0,sg=1;double most=-1e30;const double e[3]={s.local.x,s.local.y,s.local.z},h[3]={q.h.x,q.h.y,q.h.z};for(int i=0;i<3;++i)if(std::abs(e[i])-h[i]>most)most=std::abs(e[i])-h[i],a=i,sg=e[i]<0?-1:1;
            if(a!=1&&((h[2-a]>1.35&&h[1]>1.35)||bayFront(h[a],h[2-a],h[1]))){const int b=2-a;const auto in=[&](P w){const P l=q.f.turn(w);const double g[3]={l.x,l.y,l.z};return P{g[b],g[1],-sg*g[a]};};const civcity::Lens& eye=civcity::lens;
                const lit_opening::Front f{2*h[b],2*h[1],lit_opening::mixed(std::uint64_t(q.front)*64+a*2+(sg>0)),districtOn()&&(eye.hour>=17||eye.hour<8.6)?std::fmod(eye.hour+quarterAt(world).late*std::clamp(std::min(eye.hour<12?eye.hour+7:eye.hour-17,eye.hour<12?8.6-eye.hour:32.6-eye.hour),0.,1.)+24,24.):eye.hour,(eye.hour>=17||eye.hour<8.6)};const P d=in(ray).unit();if(d.z>0){
                const double x=e[b]+h[b],y=e[1]+h[1],flat=px*std::max(.15,d.z);const auto r=lit_opening::see(f,x,y,d,flat,districtOn()&&q.kind!=9?districtWall(f,x,y,world,flat,(long long)q.front,int(q.kind),q.tint):q.tint);P m{0,r.normal.y,0};(b==0?m.x:m.z)=r.normal.x;(a==0?m.x:m.z)=-sg*r.normal.z;
                const double dz=std::max(.02,d.z);for(int k=0;k<2;++k)if(eye.sun[k].size()>.5&&r.z>.004){const P w=in(eye.sun[k]);o.out[k]=w.z<-1e-6&&lit_opening::leaves(f,x+d.x/dz*r.z,y+d.y/dz*r.z,r.z,w)?1:0;}
                o.wide=r.z>.004?1/(1+1.1*r.z):1;o.normal=q.f.out(m).unit();o.colour=r.colour;o.rough=std::clamp(r.rough,.08,1.);o.metal=0;o.light=r.light;if(r.light.x+r.light.y+r.light.z>0){const auto k=lit_opening::place(f,x,y).kind;if(lit_opening::farLit()){o.opening=r.light;o.room=lit_opening::shines(f,lit_opening::place(f,x,y));}else if(k==lit_opening::Window||k==lit_opening::Loggia||k==lit_opening::Stairs)o.opening=r.light,o.room=true;}return o;}}}
        // Chart: u, v in metres and their directions; edge: metres to the nearest edge of the part.
        double u,v,edge=1e3,below=1e3;P U,V;
        const auto foot=[&](const P& A){const P r=q.f.turn(ray);const double l=r.size();if(!(l>0))return px;const double c=std::max(.12,std::abs(r.dot(s.ln))/l),a=r.dot(A)/l/c;return px*std::sqrt(1+a*a);};/* width of the pixel on the surface along A */const P p=s.local,n=q.cloth>=0?(q.h.y<q.h.x&&q.h.y<q.h.z?P{0,s.ln.y<0?-1.:1.,0}:q.h.x<q.h.z?P{s.ln.x<0?-1.:1.,0,0}:P{0,0,s.ln.z<0?-1.:1.}):s.ln;const double ax=std::abs(n.x),ay=std::abs(n.y),az=std::abs(n.z);P bend{};
        const bool rod=q.shape==Exact&&(q.s.kind==civ::Cylinder||q.s.kind==civ::Flare);
        if(rod){const double R=q.s.h.x,rho=std::hypot(p.x,p.z);if(ay<.95){u=std::atan2(p.x,p.z)*R;v=p.y;V={0,1,0};U=V.cross(n).unit();edge=q.s.h.y-std::abs(p.y);bend={0,p.y<0?-1.:1.,0};}else{u=p.x;v=p.z;U={1,0,0};V={0,0,1};edge=R-rho;bend=P{p.x,0,p.z}.unit();}below=edge;}
        else if(q.shape==Hull||q.shape==Shell||q.shape==Rib){const Sec& m=bent[q.bent].s[Bent::N/2];if(az<.9){const double R=.5*(m.w+.5*(m.t+m.b));u=p.z;v=std::atan2(p.y-m.y,p.x-m.x)*R;U={0,0,1};V=U.cross(n).unit();U=n.cross(V);}else{u=p.x;v=p.y;U={1,0,0};V={0,1,0};}}
        else{const bool side=ax>az||ay>.8,flat=ay>.8;u=side?p.z:p.x;v=flat?p.x:p.y;U=side?P{0,0,1}:P{1,0,0};V=flat?P{1,0,0}:P{0,1,0};
            if(q.shape==RoundBox||q.s.kind==civ::Loft){const P h=q.shape==RoundBox?q.h:q.s.h;const P a=q.shape==RoundBox?p:P{p.x,p.y,p.z};const double hu=side?h.z:h.x,hv=flat?h.x:h.y,pu=side?a.z:a.x,pv=flat?a.x:a.y;edge=std::max(0.,std::min(hu-std::abs(pu),hv-std::abs(pv)));below=std::max(0.,hv-pv);if(K.joint>0&&seamFit()){const bool one=2*hv<K.ch;const double bond=one?0:K.bond;if(one)v+=K.ch*.5;if(2*hu<K.cl*(1-bond))u+=K.cl*(1-bond)*.5;}
                if(q.s.kind==civ::Loft&&q.shape==Exact){const double*k=q.s.s;const P e{p.x/h.x,p.y/h.y,p.z/h.z};P first,second;double s0=1e30,s1=1e30;const auto plane=[&](P m,double room){const P g{m.x/h.x,m.y/h.y,m.z/h.z};const double l=g.size(),d=(room-m.dot(e))/l;if(d<s0){s1=s0;second=first;s0=d;first=g*(1/l);}else if(d<s1){s1=d;second=g*(1/l);}};
                    plane({0,1,0},1);plane({0,-1,0},1);for(int i:{-1,1}){plane({double(i),-k[2]-k[4]*i,0},k[0]);plane({0,-k[3]-k[5]*i,double(i)},k[1]);for(int j:{-1,1})plane({double(i),-k[2]-k[3]+k[7]-k[4]*i-k[5]*j,double(j)},k[0]+k[1]-k[6]);}edge=std::max(0.,s1);bend=second;}}}
        if(laid>0){u=p.x;v=p.z+q.rill;U={1,0,0};V={0,0,1};}const double id=laid>0?97*laid:q.id&4095;const auto F=[&](double w){return px<w*.3?1.:1-step(.3,1,px/w);};
        P tilt{0,0,0},own{1,1,1};double ownRough=-1,ownMetal=1;                                      // the wall's own form (walls.hpp)
        if(q.rows>=0&&q.shape==RoundBox){int k=0,sg=1;double most=-1e30;const double e[3]={p.x,p.y,p.z},h[3]={q.h.x,q.h.y,q.h.z};for(int i=0;i<3;++i)if(std::abs(e[i])-h[i]>most)most=std::abs(e[i])-h[i],k=i,sg=e[i]<0?-1:1;
            const Wall w(q.h,q.r,q.rows,q.share,k,sg,q.f.b);if(w.good()&&most>-1e-3&&w.wide(p)>=0&&w.wide(p)<=2*w.A&&w.high(p)>=0&&w.high(p)<=2*w.B){double rim=1e3;ownRough=1;w.paint(p,n,q.f.turn(ray),px,q.f.in(civcity::lens.eye),civcity::lens.pixel,own,ownRough,ownMetal,o.light,o.lamps,tilt,rim);edge=rim;below=1e3;}}
        const Kind& k=K;const double grow=age*1;const double row=std::floor(v/k.ch),uu=u/k.cl+(int64_t(row)&1?k.bond:0),col=std::floor(uu);double t=1;
        static const bool even_=[]{const char* s=std::getenv("PERI_CIV_HULL");return s&&std::atoi(s)>0;}();const bool plain=even_&&q.rows>=0;
        if(!plain)for(const auto& [m,a]:{std::pair{1.,.09},std::pair{5.,.07},std::pair{23.,.07}}){const double f=F(std::min(k.cl,k.ch*2)*m);if(f>0)t+=f*a*2*(hash(col/m,row/m,id,m)-.5);}
        const double cloud=noise(u/1.6,v/1.3,id+1)*.45*F(1.6)+noise(u/.35,v/.3,id+2)*.35*F(.35)+noise(u/.07,v/.06,id+3)*.2*F(.07)+.5*(1-.45*F(1.6)-.35*F(.35)-.2*F(.07));
        const double soft=k.fine?.16:(k.rivet>0||q.kind==5||q.kind==12||q.kind==13)?.30:.68;c=mix(c,k.old,grow*soft*step(.42,.78,cloud));
        const double g=k.grain;t+=g*(F(.045)*(noise(u/(q.kind==10?.9:.02),v/.02,id)-.5)+F(.3)*.8*(noise(u/(q.kind==10?2:.14),v/.14,id+3)-.5))*2+std::max(.05,g*.5)*F(.007)*(noise(u/.004,v/.004,id+20)-.5)*2;
        if(q.kind==Laminate)t+=F(.014)*.36*(hash(std::floor(u/.014),id,90)-.5)+F(.004)*.34*(noise(u/.0022,v/.35,id+31)-.5);
        if(k.rivet>0||q.kind==13)for(const auto& [w,l]:{std::pair{.31,.0011},std::pair{.83,.0018}}){const double i=std::floor(u/w),j=std::floor(v/(w*.7)),m=hash(i,j,id,51);if(m<.45*grow){const double a=(frac(u/w)-.5)*w,b=(frac(v/(w*.7))-.5)*w*.7,e=std::abs(b-(hash(i,j,id,52)-.5)*1.6*a-a*a*(hash(i,j,id,53)-.5)*3),x=(1-step(l*.4,l,e))*(1-step(w*.25,w*.36,std::abs(a)))*F(l*3);c=mix(c,k.bare,.6*x);rough=mix(rough,.3,x);}}
        if(k.joint>0){const double du=std::min(frac(uu),1-frac(uu))*k.cl,dv=std::min(frac(v/k.ch),1-frac(v/k.ch))*k.ch,jd=std::min(du,dv),f=F(k.joint*3),share=1-(1-2.2*k.joint/k.cl)*(1-2.2*k.joint/k.ch);if(!jointShare())t*=1-.62*mix(share,1-step(k.joint*.7,k.joint*1.5,jd),f);
            else{const double half=1.1*k.joint,fu=foot(U),fv=foot(V);const auto cover=[&](double d,double w){const double wide=std::max(1e-6,1.3*w)/2;return std::max(0.,std::min(d+wide,half)-std::max(d-wide,-half))/(2*wide);};      // jointshare2-patch.py
                const auto one=[&](double d,double w,double pitch){const double near=1-step(k.joint*.7,k.joint*1.5,d);return mix(std::min(1.,2*half/pitch),mix(near,cover(d,w),step(.4,1.2,w/k.joint)),w<pitch*.3?1.:1-step(.3,1,w/pitch));};
                t*=1-.62*(1-(1-one(du,fu,k.cl))*(1-one(dv,fv,k.ch)));}}
        const double chip=(k.fine?(1-step(0,.0008+.004*noise(u/.02,v/.02,id+4),edge))*F(.006)*(k.metal>0?.9:1.6):(1-step(0,.004+.05*std::pow(noise(u/.13,v/.13,id+4),2),edge))*F(.06))*grow;c=mix(c,k.bare,std::min(1.,.75*chip));if(k.metal>0)rough=mix(rough,.3,chip);
        if(s.n.y<.6&&!k.fine){const double w=noise(u/.16,v/9,id+5)*.55*F(.32)+.225*F(.32)+.5*(1-F(.32));c=mix(c,k.run,grow*.5*step(.46,.76,w)*std::exp(-below/1.5));}
        static const bool wear_=[]{const char* e=std::getenv("PERI_CIV_HULLWEAR");return e&&std::atoi(e)>0;}();
        if(wear_&&q.rows>=0){
            t*=1+.13*2*(noise(u/35,v/28,id+61)-.5)*F(28)+.11*2*(noise(u/140,v/110,id+62)-.5)*F(110);
            {const double f=F(2),i=std::floor(u/7),j=std::floor(v/6);double in=0,weld=0,tone=0;                               // patches
                if(f>0&&hash(i,j,id,63)<1/14.){const double hw=1+1.5*hash(i,j,id,64),hh=.8+1.2*hash(i,j,id,65),x=std::abs((frac(u/7)-.5)*7+(hash(i,j,id,66)-.5)*1.6),y=std::abs((frac(v/6)-.5)*6+(hash(i,j,id,67)-.5)*1.4),d=std::min(hw-x,hh-y),e=std::max(.02,px*.5);in=step(-e,e,d);weld=in*(1-step(.05,.05+2*e,d))*F(.1);tone=hash(i,j,id,68);}
                if(in>0){c=mix(c,tone<.35?P{.20,.105,.065}:c*(tone<.7?1.22:.74),.8*in*f);t*=1-.5*weld;}}
            if(std::abs(s.n.y)<.6){const double f=F(.8),i=std::floor(u/4),j=std::floor(v/44);double dark=.0225;                // streaks
                if(f>0){double here=0;if(hash(i,j,id,69)<.33){const double top=.55+.44*hash(i,j,id,70),len=8+20*hash(i,j,id,71)+12*hash(i,j,id,72),y=(top-frac(v/44))*44,wide=.12+.5*hash(i,j,id,73),x=std::abs((frac(u/4)-.5)*4+(hash(i,j,id,74)-.5)*1.8+.25*(noise(v/6,i,id+75)-.5));
                        if(y>0&&y<len){const double fall=1-y/len;here=.75*fall*(1-step(wide*.45,wide*(.8+.5*(1-fall)),x))*(.6+.4*noise(u/.18,v/5,id+76))*step(0,.15,y);}}
                    dark=mix(dark,here,f);}
                c=mix(c,k.run*.55,std::min(.8,dark*1.0));}
            {const double f=F(6),i=std::floor(u/60),j=std::floor(v/48);double soot=.02;                                         // soot
                if(f>0){double here=0;if(hash(i,j,id,77)<.25){const double R=6+9*hash(i,j,id,78),x=(frac(u/60)-.5)*60+(hash(i,j,id,79)-.5)*24,y=(frac(v/48)-.5)*48+(hash(i,j,id,80)-.5)*14,d=std::hypot(x,y*.7)/R;here=.6*(1-step(.15,1.,d+.5*(noise(u/3.5,v/5,id+81)-.5)));}
                    soot=mix(soot,here,f);}
                t*=1-soot;rough=mix(rough,.9,soot);}
        }
        if(groundOn()&&s.n.y>.9&&(laid>0||(q.kind==2||q.kind==3)&&q.shape==RoundBox&&std::min(q.h.x,q.h.z)>3)){      // ground-patch.py: paving
            const double X=world.x,Z=world.z;const auto W=[&](double w,double k){const double f=F(w);return f>0?2*f*(noise(X/w,Z/w,k)-.5):0.;};
            t*=1+.10*W(33,301)+.07*W(8.5,302)+.05*W(1.9,303);
            {const double f=F(k.ch*1.5),a=hash(col,row,id,304);if(f>0){t*=1+f*(laid>0?.44:.20)*(hash(col,row,id,305)-.5);if(a<.05)c=mix(c,c*.70,f);else if(a<.085)c=mix(c,P{c.x*1.16,c.y*1.05,c.z*.90},f);}}
            {const double f=F(3),i=std::floor(X/23),j=std::floor(Z/17);if(f>0&&hash(i,j,306)<.34){const double hx=1+2.2*hash(i,j,307),hz=.8+1.7*hash(i,j,308),x=std::abs(X-(i+.5)*23-(hash(i,j,309)-.5)*13),z=std::abs(Z-(j+.5)*17-(hash(i,j,310)-.5)*9),d=std::min(hx-x,hz-z),e=std::max(.012,px*.5),in=step(-e,e,d),seam=in*(1-step(.02,.02+2*e,d))*F(.05),tone=hash(i,j,311);      // mended with other stone
                if(in>0){c=mix(c,tone<.4?c*.66:tone<.7?P{c.x*1.20,c.y*1.08,c.z*.92}:c*1.17,.85*in*f);t*=1-.5*seam;}}}
            if(q.h.x>12){const double x=std::abs(frac(X/26.4)-.5)*26.4,e=std::max(.006,px*.5),course=1-step(.42-e,.42+e,x),slot=1-step(.045-e,.045+e,x),end=F(.05)*(1-step(.02,.02+e,std::abs(frac(Z/1.2)-.5)*1.2));c=mix(c,c*.74,course*F(.9));t*=1-.78*slot*(1-end)*F(.12);}      // a course of darker stone with the slot in it that takes the rain
            const double damp=.6*step(.70,.86,.5+.5*W(12,312)+.18*W(2.2,313));if(damp>0){c=mix(c,c*.70,.75*damp);rough=mix(rough,.42,.7*damp);}
        }
        c=c*std::max(.25,t);
        if(!wears.empty()&&px<1.2&&!k.fine&&q.kind!=Glass){const auto near=wearAt.find(wearCell(world.x,world.z));if(near!=wearAt.end()){const bool up=s.n.y>.9,wall=std::abs(s.n.y)<.4;for(const int i:near->second){const Wear& r=wears[i];if(r.kind==4){                      // put-rustrun.py: rust
                const double lie=step(.80,.50,std::abs(s.n.y));if(lie<=0)continue;const P ab=r.b-r.a,ap=world-r.a;const double L=ab.size();if(L<.1)continue;const P go=ab*(1/L);const double along=ap.dot(go),deep=ap.dot(s.n);if(along<-r.r||along>L||std::abs(deep)>3.5)continue;
                const P off=ap-go*along-s.n*deep;const double across=off.dot(s.n.cross(go)),d=std::abs(across)/r.r;if(d>1)continue;const double h=std::clamp(along/L,0.,1.),w=1-.45*h,seed=340+i%97;
                const double thread=.42+F(.5)*1.5*(noise(across/.42,along/7.5,seed)-.5)+F(.14)*.9*(noise(across/.11,along/2.6,seed+101)-.5),end=step(-r.r*.5,.0,along)*(1-step(.45,1,h+.35*(noise(across/.30,0,seed+7)-.5)*F(.4)));
                const double a=r.k*lie*end*(1-step(.35*w,w,d))*std::clamp(thread*1.5,0.,1.)*F(r.r*1.5);if(!(a>0))continue;const double dark=noise(across/.8,along/5,seed+211);c=mix(c,mix(P{.30,.125,.042},P{.135,.058,.028},dark),.85*a);rough=mix(rough,.92,.7*a);continue;}
            if(r.kind==3?!wall:!up)continue;      // ground-patch.py: wear
            const P ab=r.b-r.a,ap=world-r.a;const double l=ab.dot(ab),h=l>1e-9?std::clamp(ap.dot(ab)/l,0.,1.):0;const P off=ap-ab*h;if(r.kind!=3&&std::abs(off.y)>.14)continue;const double d=(r.kind==3?off.size():std::hypot(off.x,off.z))/r.r;if(d>1.4)continue;
            const double n=.55*F(.6)*(noise(world.x/.6+world.y/.9,world.z/.6+world.y/.7,320+r.kind)-.5)+.30*F(.13)*(noise(world.x/.13+world.y/.2,world.z/.13,330+r.kind)-.5),edge=r.kind==0?1-step(.70,.86,d+n):r.kind==3?1-step(.25,1.02,d+n):1-step(.35,1.02,d+.8*n),a=r.k*edge*(r.kind==3?1-.55*h:1.)*F(r.r*1.5);if(!(a>0))continue;
            if(r.kind==0){c=c*(1-.66*a);rough=mix(rough,.10,.92*a);}else if(r.kind==1){c=mix(c,P{c.x*.66+.012,c.y*.61+.009,c.z*.54+.005},a);rough=mix(rough,.40,.8*a);}else if(r.kind==2){c=mix(c,P{.045,.038,.030},.80*a);rough=mix(rough,.70,.5*a);}else c=mix(c,P{.050,.038,.027},.94*a);}}}
        // Signs and borders: brushed on, so their edges waver and they have worn thin.
        if(const auto signs=markAt.find(wearCell(world.x,world.z));signs!=markAt.end())for(const int sign_:signs->second){const Mark& r=marks[sign_];if(k.fine&&r.kind!=6)continue;const P e=r.f.in(world)-r.m;if(std::abs(e.x)>r.h.x||std::abs(e.y)>r.h.y||std::abs(e.z)>r.h.z)continue;
            const double waver=(noise(e.x/.013,e.y/.013,r.kind+7)-.5)*.005,x=e.x+waver,y=e.y+waver;double d=-1;                    // d: metres inside the paint
            if(r.kind==6){const double rad=std::hypot(e.x/r.h.x,e.y/r.h.y),spots=noise(e.x/.045,e.y/.06,23)*.6+noise(e.x/.013,e.y/.015,24)*.4,a=(1-step(.25,1,rad+.55*(spots-.5)))*.78*grow/std::max(.4,age);c=mix(c,r.c,std::min(.85,a));rough=mix(rough,.9,.6*a);continue;}
            if(r.kind==7)d=std::min(r.h.x-std::abs(x),r.h.y-std::abs(y))-.006;
            else if(r.kind>=1000){                                              // stencilled figures, three or four
                const int n=r.kind-1000,many=n>999?4:3;const double wide=r.h.x*2/many,i=std::floor((x+r.h.x)/wide),X=(frac((x+r.h.x)/wide)-.5)*wide,H=r.h.y*.86,B=std::min(wide*.32,H*.62),s=H*.115;if(i>=0&&i<many){static constexpr int on[10]={0x77,0x24,0x5D,0x6D,0x2E,0x6B,0x7B,0x25,0x7F,0x6F};const int back=many-1-int(i),q=on[(back==3?n/1000:back==2?n/100:back==1?n/10:n)%10];
                    const auto flat=[&](double Y){d=std::max(d,std::min(s-std::abs(y-Y),B-s*.4-std::abs(X)));};const auto tall=[&](double Z,double Y){d=std::max(d,std::min(s-std::abs(X-Z),H*.5-s*.55-std::abs(y-Y)));};const double T=H-s,E=B;if(q&1)flat(T);if(q&2)tall(-E,T/2);if(q&4)tall(E,T/2);if(q&8)flat(0);if(q&16)tall(-E,-T/2);if(q&32)tall(E,-T/2);if(q&64)flat(-T);}}
            else if(r.kind==1){const double tooth=std::abs(frac(x/.095)*2-1),Y=(y+r.h.y)/(2*r.h.y);d=std::max((tooth-1.25*Y)*.04,.004-std::abs(y-r.h.y*.86));}
            else if(r.kind==2){const double z=r.h.y,l=y>-z*.1?std::hypot(x,y+z*.1):std::abs(x);if(y>-z*.86)for(double R:{.86,.55})d=std::max(d,z*.095-std::abs(l-z*R));d=std::max(d,z*.17-std::hypot(x,y+z*.1));d=std::max(d,z*.06-std::abs(y+z*.86));}
            else{const double w=.0165,i=std::floor((e.x+r.h.x)/w);if(i<14&&int(i)%6!=5)d=.0042-std::abs(frac((x+r.h.x)/w)-.5)*w-(std::abs(y+(hash(i,3)-.5)*.012)>r.h.y*.72?1:0);if(int((e.x+r.h.x)/w)<5)d=std::max(d,.0036-std::abs(y-(e.x+r.h.x-.04)*.55));}
            const double lay=r.kind>=7?step(-std::max(.0012,px*.5),std::max(.0012,px*.5),d)*(1-.8*grow*step(.66,.86,noise(e.x/.05,e.y/.04,r.kind+5))*F(.05)):step(-std::max(.0012,px*.5),std::max(.0012,px*.5),d)*(.55+.45*step(.25,.6,noise(e.x/.03,e.y/.03,r.kind+3)))*(1-.75*grow*step(.55,.8,noise(e.x/.07,e.y/.05,r.kind+5)));c=mix(c,r.c,.92*lay);}
        // The sun bleaches what faces it, dust and splashes climb from below.
        if(!k.fine&&q.kind!=Glass){const double A=noise(world.x/.5+world.z/.7,world.y/.4,id+14);c=mix(c,c*.88+P{.085,.075,.060},grow*.8*step(.15,.95,s.n.y)*(.35+.65*A));
            const double low=step(1.0,.18,world.y+(A-.5)*.45)*(s.n.y>.5?.5:s.n.y<-.5?.30:1);c=mix(c,P{.23,.165,.105},grow*.55*low);rough=mix(rough,.92,.7*low);}
        // Dirt of the place it flies in.
        const double A=noise(u/2.6,v/2,id+9)*F(2.6)+.5*(1-F(2.6)),fine=noise(u/.11,v/.13,id+10)*F(.2)+.5*(1-F(.2));const auto lay=[&](P d,double x,double r){x=std::clamp(x,0.,.92);c=mix(c,d,x);rough=mix(rough,r,x);metal*=1-x;};
        const double out_=s.pane?0:1;if(flies=="salt")lay({.76,.76,.72},out_*grow*.40*step(.36,.92,A*.75+fine*.25)*(.35+.65*std::exp(-below/2.2)),.95);
        if(flies=="dust")lay({.47,.34,.20},out_*grow*(s.n.y>.5?.7*step(.12,.6,A):.26*step(.25,.9,A*.8+fine*.2)),1);
        if(flies=="ice")lay({.80,.87,.93},out_*grow*(s.n.y>.4?.8:.2)*step(.30,.80,A*.75+fine*.25),.3);
        if(flies=="soot")lay({.045,.04,.037},out_*grow*.45*step(.35,.8,A),.97);
        // Worn places: lines the way things slide.
        if(px<.12&&q.kind!=Rubber&&q.kind!=Cord&&q.kind!=Fabric)for(const Rub& r:rubs){const P e=r.f.in(world)-r.m;const double w=std::max({std::abs(e.x)/r.h.x,std::abs(e.y)/r.h.y,std::abs(e.z)/r.h.z});if(w>1.15)continue;
            const double l=r.way==0?e.x:r.way==1?e.y:e.z,x=(r.way==0?e.y:e.x)+(r.way==2?e.y:e.z)*.7,f=F(.004)*(noise(x/.0022,l/.22,3)-.5)+F(.02)*.8*(noise(x/.012,l/.5,5)-.5),spots=F(.2)*(noise(x/.11,l/.35,9)-.5),a=r.k*(1-step(.75,1.15,w+.35*spots))*step(-.22,.42,f+spots*.9),deep=a*step(.30,.62,f+.35);
            const P bare=q.kind==Laminate?P{.50,.35,.20}:k.metal>0?P{.50,.485,.46}:c*1.45+P{.03,.03,.03};c=mix(mix(c,c*.72,.35*a),bare,std::min(.9,.35*a+.6*deep));rough=mix(rough,std::max(.22,rough-.2),deep);}
        // Fine slopes: grain and joints; and the round of an edge too small to be its own surface.
        P m=q.cloth>=0?mix(n,s.ln,F(.25)).unit():n;if(px<.05){const double groove=jointShare()>1&&k.joint>0?1-step(.5,1,std::max(foot(U),foot(V))/(2.2*k.joint)):-1;const double e=std::max(.0015,px),h0=height(k,q.kind,u,v,id,px,groove),a=std::clamp((height(k,q.kind,u+e,v,id,px,groove)-h0)/e,-.6,.6),b=std::clamp((height(k,q.kind,u,v+e,id,px,groove)-h0)/e,-.6,.6);m=(m-U*a-V*b).unit();}
        if(ownRough>=0){c={c.x*own.x,c.y*own.y,c.z*own.z};rough*=ownRough;metal*=ownMetal;if(shipRoom()){const double glassy=std::clamp((1-ownRough)*1.3,0.,1.);m=m*(1-glassy)+n*glassy;rough=mix(rough,.08,glassy);}m=(m+tilt).unit();o.light=o.light+P{c.x*o.lamps.x,c.y*o.lamps.y,c.z*o.lamps.z};}
        const double lip=q.kind==Rubber?.003:.0018,rim=std::max(lip,px);if(bend.size()>.5&&edge<rim)m=(m+bend*(.9*(1-edge/rim)*lip/rim)).unit();
        o.normal=q.shape==Exact?q.s.u*m.x+q.s.v*m.y+q.s.w*m.z:q.f.out(m);o.normal=o.normal.unit();o.colour=c;o.rough=std::clamp(rough,.08,1.);o.metal=metal;return o;
    }
    static Craft load(const std::string& file){
        std::ifstream in(file);if(!in)throw std::runtime_error("no craft "+file);Craft c;std::string line,word;std::vector<std::pair<int,int>> held;std::getline(in,line);int want=0;{std::istringstream q(line);int version=0;std::string seed;q>>word>>version>>c.people>>seed>>word>>c.age>>word>>c.flies>>word>>want;if(!q||version!=1)throw std::runtime_error("not a craft: "+file);}
        const auto P3=[](std::istringstream& q){P p;q>>p.x>>p.y>>p.z;return p;};const auto axes=[&](std::istringstream& q){Frame f;f.b=P3(q);f.x=P3(q).unit();f.y=P3(q).unit();f.z=P3(q).unit();return f;};
        while(std::getline(in,line)){if(line.empty())continue;std::istringstream q(line);q>>word;if(word=="mark"){Mark r;r.f=axes(q);r.m=P3(q);r.h=P3(q);q>>r.kind;r.c=P3(q);if(!q)throw std::runtime_error("bad line "+line);const int me=int(c.marks.size());c.marks.push_back(r);if(r.kind==5){c.wipes.push_back(me);continue;}
                const P at=r.f.b+r.f.out(r.m);const double wx=std::abs(r.f.x.x)*r.h.x+std::abs(r.f.y.x)*r.h.y+std::abs(r.f.z.x)*r.h.z+.05,wz=std::abs(r.f.x.z)*r.h.x+std::abs(r.f.y.z)*r.h.y+std::abs(r.f.z.z)*r.h.z+.05;      // .05: the axes are rounded in the file
                for(double x=std::floor((at.x-wx)/8);x*8<=at.x+wx;++x)for(double z=std::floor((at.z-wz)/8);z*8<=at.z+wz;++z)c.markAt[wearCell(x*8+4,z*8+4)].push_back(me);continue;}
            if(word=="wear"){Wear r;q>>r.kind;r.a=P3(q);r.b=P3(q);q>>r.r>>r.k;if(!q)throw std::runtime_error("bad line "+line);if(!groundOn())continue;const int me=int(c.wears.size());c.wears.push_back(r);const double m=r.r*1.4;
                for(double x=std::floor((std::min(r.a.x,r.b.x)-m)/8);x*8<=std::max(r.a.x,r.b.x)+m;++x)for(double z=std::floor((std::min(r.a.z,r.b.z)-m)/8);z*8<=std::max(r.a.z,r.b.z)+m;++z)c.wearAt[wearCell(x*8+4,z*8+4)].push_back(me);continue;}
            if(word=="rub"){Rub r;r.f=axes(q);r.m=P3(q);r.h=P3(q);q>>r.way>>r.k;if(!q)throw std::runtime_error("bad line "+line);c.rubs.push_back(r);continue;}
            Piece p;q>>p.kind;p.tint=P3(q);q>>p.glow>>p.id;if(p.kind<0||p.kind>=count)throw std::runtime_error("bad matter");
            if(word=="disc"){Disc g;g.f=axes(q);q>>g.n>>g.turn>>g.R>>g.H;for(auto& s:g.at)for(double& x:s)q>>x;if(!q)throw std::runtime_error("bad line "+line);g.kind=p.kind;g.tint=p.tint;g.id=p.id;c.discs.push_back(g);--want;continue;}
            const auto around=[&](const Frame& f,P m,P h){p.mid=f.b+f.out(m);p.reach={std::abs(f.x.x)*h.x+std::abs(f.y.x)*h.y+std::abs(f.z.x)*h.z,std::abs(f.x.y)*h.x+std::abs(f.y.y)*h.y+std::abs(f.z.y)*h.z,std::abs(f.x.z)*h.x+std::abs(f.y.z)*h.y+std::abs(f.z.z)*h.z};};
            if(word=="box"){p.shape=RoundBox;p.f=axes(q);p.h=P3(q);q>>p.r;around(p.f,{},p.h);}
            else if(word=="rod"){const P a=P3(q),b=P3(q);double r=0,e=0;q>>r>>e;const double R=std::max({r,e,1e-5}),l=(b-a).size();if(l<1e-6)continue;Solid& s=p.s;s.c=(a+b)*.5;s.v=(b-a)*(1/l);s.u=(std::abs(s.v.y)<.9?P{0,1,0}:P{1,0,0}).cross(s.v).unit();s.w=s.u.cross(s.v);s.h={R,l/2,R};
                if(std::abs(r-e)<1e-9)s.kind=civ::Cylinder;else{s.kind=civ::Flare;const double m=(r+e)/(2*R),d=(e-r)/(2*R);s.s[0]=s.s[1]=1;s.s[2]=2*m*d;s.s[3]=-d*d;s.s[6]=m*m;}p.mid=s.c;p.reach=s.reach();}
            else if(word=="egg"){const Frame f=axes(q);Solid& s=p.s;s.kind=civ::Oval;s.c=f.b;s.u=f.x;s.v=f.y;s.w=f.z;s.h=P3(q);p.mid=s.c;p.reach=s.reach();}
            else if(word=="loft"){const Frame f=axes(q);double e[6],g[6];for(double& x:e)q>>x;for(double& x:g)q>>x;const double X=std::max(e[3],g[3])+.5*std::abs(g[1]-e[1]),Z=std::max(e[4],g[4])+.5*std::abs(g[2]-e[2]);Solid& s=p.s;s.kind=civ::Loft;s.u=f.x;s.v=f.z;s.w=f.y;s.h={X,.5*(g[0]-e[0]),Z};s.c=f.b+f.out({.5*(e[1]+g[1]),.5*(e[2]+g[2]),.5*(e[0]+g[0])});
                const double l=e[5]*std::min(e[3]/X,e[4]/Z),r=g[5]*std::min(g[3]/X,g[4]/Z);s.s[0]=.5*(g[3]+e[3])/X;s.s[1]=.5*(g[4]+e[4])/Z;s.s[2]=.5*(g[3]-e[3])/X;s.s[3]=.5*(g[4]-e[4])/Z;s.s[4]=.5*(g[1]-e[1])/X;s.s[5]=.5*(g[2]-e[2])/Z;s.s[6]=.5*(l+r);s.s[7]=.5*(r-l);p.mid=s.c;p.reach=s.reach();}
            else if(word=="hull"||word=="shell"||word=="rib"){p.f=axes(q);Bent b;std::vector<std::array<double,7>> ring;const auto read=[&]{std::array<double,7> r{};for(double& x:r)q>>x;ring.push_back(r);};
                if(word=="hull"){int n=0;q>>b.half>>b.wall>>b.floor>>n;for(int i=0;i<n;++i)read();p.shape=Hull;}
                else if(word=="shell"){q>>b.half>>b.wall>>b.z0>>b.z1;read();b.grow=b.wall;b.open=true;p.shape=Shell;}
                else{q>>b.half>>b.r;read();p.shape=Rib;b.z0=ring[0][0]-b.r;b.z1=ring[0][0]+b.r;p.f.b=p.f.b+p.f.z*ring[0][0];b.z0=-b.r;b.z1=b.r;}
                if(!q)throw std::runtime_error("bad line "+line);
                if(p.shape!=Hull)b.s.fill({ring[0][1],ring[0][2],ring[0][3],ring[0][4],ring[0][5],ring[0][6]});
                else{                                                         // the generator's curve through the rings, set out evenly along z
                    std::vector<std::array<double,7>> fine;const int n=int(ring.size());for(int i=0;i+1<n;++i)for(int j=0;j<64;++j){const double t=j/64.;std::array<double,7> r{};for(int k=0;k<7;++k){const double A=ring[std::max(0,i-1)][k],B=ring[i][k],C=ring[i+1][k],D=ring[std::min(n-1,i+2)][k],x=.5*(2*B+(C-A)*t+(2*A-5*B+4*C-D)*t*t+(3*B-A-3*C+D)*t*t*t);r[k]=k>2&&k<6?std::max(.004,x):x;}fine.push_back(r);}fine.push_back(ring[n-1]);
                    b.z0=fine.front()[0];b.z1=fine.back()[0];size_t at=0;for(int i=0;i<=Bent::N;++i){const double z=b.z0+(b.z1-b.z0)*i/Bent::N;while(at+2<fine.size()&&fine[at+1][0]<z)++at;const auto&A=fine[at],&B=fine[at+1];const double t=std::clamp((z-A[0])/std::max(1e-12,B[0]-A[0]),0.,1.);const auto f=[&](int k){return mix(A[k],B[k],t);};b.s[i]={f(1),f(2),f(3),f(4),f(5),f(6)};}
                }
                for(Sec& s:b.s){if(b.half>0)s.b=s.t;if(b.half<0)s.t=s.b;}                 // half bodies: the same radius on the side cut away, so the step length holds there too
                b.settle();if(p.shape==Hull)b.cutup();double x0=1e30,x1=-1e30,y0=1e30,y1=-1e30;for(const Sec& s:b.s){const double g=b.grow+(p.shape==Rib?b.r:0);x0=std::min(x0,s.x-s.w-g);x1=std::max(x1,s.x+s.w+g);y0=std::min(y0,b.half>0?s.y:s.y-s.b-g);y1=std::max(y1,b.half<0?s.y:s.y+s.t+g);}
                const double slack=p.shape==Hull?.003:1e-6;p.h={(x0+x1)/2,(y0+y1)/2,(b.z0+b.z1)/2};p.s.h={(x1-x0)/2+slack,(y1-y0)/2+slack,(b.z1-b.z0)/2};around(p.f,p.h,p.s.h);p.bent=int(c.bent.size());c.bent.push_back(b);}
            else throw std::runtime_error("unknown solid "+word);
            if(!q)throw std::runtime_error("bad line "+line);
            if(q>>word&&word=="pave"){q>>p.along>>p.rill;if(!q||p.along<1||p.along>int(sizeof paves/sizeof*paves))throw std::runtime_error("bad line "+line);}else if(q&&word=="field"){int a=0,b=0;double e=999;q>>a>>b>>e;if(!q)throw std::runtime_error("bad line "+line);if(fieldOn())p.field=a,p.along=b,p.rill=e;}else if(q&&word=="thin"){q>>p.thin;p.girth=p.shape==Rib?c.bent[p.bent].r:std::max(p.s.h.x,p.s.h.z);const int me=int(c.piece.size());if(p.thin<0)c.wires.push_back(me);else held.push_back({p.thin,me});}else if(q&&word=="front"){long long n=0;q>>n;static const bool on=[]{const char* s=std::getenv("PERI_CIV_FRONT");return !s||std::atoi(s)>0;}();if(on)p.front=n;}else if(q&&word=="garden"){long long n=0;q>>n;static const bool on=[]{const char* s=std::getenv("PERI_CIV_GARDEN");return s&&std::atoi(s)>0;}();if(on)p.garden=n;}else if(q&&word=="cloth"){q>>p.cloth;if(!q)throw std::runtime_error("bad line "+line);}else if(q&&word=="water"){static const bool on=[]{const char* s=std::getenv("PERI_CIV_LAKE");return !s||std::atoi(s)>0;}();p.water=on;double deep=0;int walls=0;if(q>>deep){if(!(q>>walls)||deep<=0||walls<0||walls>2)throw std::runtime_error("bad line "+line);p.deep=deep;p.walls=walls;double more=0;if(q>>more){if(more<0)throw std::runtime_error("bad line "+line);p.cloud=more;if(q>>more){if(more<0)throw std::runtime_error("bad line "+line);p.inset=more;}}}}else if(q&&word=="rows"){q>>p.rows>>p.share;if(!q)throw std::runtime_error("bad line "+line);const double M=Wall::Most*1.7321;p.reach=p.reach+P{M,M,M};}else if(q&&word=="flood"){Flood f;q>>f.lumen;f.aim=P3(q);if(!q)throw std::runtime_error("bad line "+line);f.at=p.f.b;f.h=p.h;f.flat=f.aim.size()>.5;f.size=p.h.size();{std::string more;double r=0;if(q>>more&&more=="clear"&&q>>r)f.size=std::max(f.size,r);}const double Y=.2126*p.tint.x+.7152*p.tint.y+.0722*p.tint.z;f.power=p.tint*(f.lumen/(f.flat?M_PI:4*M_PI)/250/Y);const double most=std::max({f.power.x,f.power.y,f.power.z});f.reach=std::sqrt(most/.0004);if(f.flat){for(const Flood& o:c.floods)if(o.flat&&std::floor(o.at.x/700)==std::floor(f.at.x/700)&&std::floor(o.at.z/900)==std::floor(f.at.z/900)&&(o.aim-f.aim).size()<.1){f.group=o.group;break;}if(f.group<0)f.group=c.groups++;}c.floods.push_back(f);}
            c.piece.push_back(p);}
        if(int(c.piece.size())!=want)throw std::runtime_error("solids missing in "+file);
        // Rotors that stand still have no disc: their cage bars count as single wires.
        for(auto [g,i]:held){if(g>=1&&g<=int(c.discs.size()))c.discs[g-1].bars.push_back(i);else c.wires.push_back(i);}
        for(size_t i=0;i<c.piece.size();++i)c.order.push_back(int(i));c.node.reserve(c.piece.size()*2);c.build(0,int(c.piece.size()));c.widen();c.strings.make(int(c.wires.size()),[&](int i,double lo[3],double hi[3]){const Piece& p=c.piece[c.wires[i]];if(p.shape!=Exact)return false;
            const double m[3]={p.s.c.x,p.s.c.y,p.s.c.z},a[3]={p.s.v.x,p.s.v.y,p.s.v.z};for(int k=0;k<3;++k){const double e=std::abs(a[k])*p.s.h.y+std::sqrt(std::max(0.,1-a[k]*a[k]))*p.girth+1e-4;lo[k]=m[k]-e;hi[k]=m[k]+e;}return true;});return c;
    }
};
}
