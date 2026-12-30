#pragma once
#include <cstdlib>
// Single pieces by name, for lines `piece NAME x y z spin size ROW` of a town's extra file (towns agent; written by civ/towns/make.cpp).
//   work   a landmark, a farm building or a thing of the town's edge. ROW counts from 0 in the text file PERI_CIV_TOWNWORKS:
//          KIND half-width half-depth height foot stone snow seed   (metres; foot: how far the ground lies below the floor; stone: Mat number; snow: 0..1)
// One stored part per row, used by any number of lines. Front looks to -z, y = 0 the floor. Any other name goes on to the styles agent.
#include "house_at.hpp"
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#if __has_include("civ/styles/pieces.hpp")
#include "civ/styles/pieces.hpp"
#define TOWNS_STYLES
#endif
#if __has_include("civ/town/heart.hpp")
#include "civ/town/heart.hpp"
#define TOWNS_HEART
#endif
namespace civ {
struct TownWork {
    struct Row {std::string kind;double X,Z,H,foot;int stone;double snow;unsigned seed;};
    Build b;Dice d;const Row& r;int st,trim;double X,Z,H,F;
    explicit TownWork(const Row& q):d(uint64_t(q.seed)*2654435761u+91),r(q),st(q.stone),trim(q.stone==Granite||q.stone==Brick?White:Granite),X(q.X),Z(q.Z),H(q.H),F(q.foot){}
    static P polar(double a,double r,double y){return {std::cos(a)*r,y,std::sin(a)*r};}
    // Walls with real openings: bays of arches between piers, a dark pane or the open air behind. Along x from x0 to x1 at depth z.
    void arcade(double x0,double x1,double y0,double y1,double z,double deep,int n,double share,int m,bool open,double spin=0,P mid={}){
        const double w=(x1-x0)/n,c=std::cos(spin),s=std::sin(spin);for(int i=0;i<n;++i){const double x=x0+w*(i+.5),h=y1-y0,rr=w*share/2,rise=std::min(rr,h*.35),spring=y0+std::max(.3,h*.86-rise);const P at{mid.x+x*c+z*s,0,mid.z+z*c-x*s};
            b.arch(at.x,at.z,spring,y1,w/2,deep/2,rr,rise,Build::Round,m,spin);for(int e:{-1,1}){const double px=x+e*(w/4+rr/2);b.put(Box,{mid.x+px*c+z*s,(y0+spring)/2,mid.z+z*c-px*s},{(w/2-rr)/2,(spring-y0)/2,deep/2},m,spin);}
            if(!open)b.put(Box,{mid.x+x*c+(z+deep*.3)*s,(y0+y1)/2,mid.z+(z+deep*.3)*c-x*s},{rr+.05,(y1-y0)/2-.05,.05},Pane,spin);}
    }
    void round(double rad,double y0,double y1,int n,double share,int m,bool open,double deep=.9){for(int i=0;i<n;++i){const double a=2*M_PI*i/n;const double w=2*rad*std::tan(M_PI/n);arcade(-w/2,w/2,y0,y1,-rad+deep/2,deep,1,share,m,open,a);}}
    void plinth(double hx,double hz,double y,int tiers,double front){       // steps on the street side, walls down to the ground on the others
        b.box(-hx,hx,-F-.6,y-.25,-hz,hz,st);b.box(-hx-.12,hx+.12,y-.25,y,-hz-.12,hz+.12,trim);for(int i=0;i<tiers;++i){const double s=y*(tiers-i-1)/tiers;b.box(-front,front,-F-.6,s+y/tiers*.02,-hz-.38*(i+1),-hz-.38*i,trim);}}
    void cap(double rad,double y,double h){                                // what stands on a drum: a dome, or a steep tent of slate where snow lies
        if(r.snow>.35){const Sec a{0,0,rad*1.06,rad*1.06,rad*.62},e{0,0,.12,.12,.05};b.loft(y,y+h*1.7,a,e,Copper);b.rod({0,y+h*1.6,0},{0,y+h*1.7+3,0},.07,Bronze);}
        else{b.dome(0,0,y,y+h,rad,h,.5,r.seed%3?st==Ochre?Ceramic:White:Copper);const int n=12;for(int i=0;i<n;++i){const double a=2*M_PI*i/n;b.tube(polar(a,rad*1.01,y),polar(a,rad*1.0,y+h*1.02),P{0,y+h*1.01,0},.09,trim);}b.drum(0,0,y+h*.97,y+h+1.4,rad*.09,rad*.09,trim);b.rod({0,y+h+1.4,0},{0,y+h+4.2,0},.07,Bronze);b.put(Oval,{0,y+h+3.2,0},{.34,.34,.34},Bronze);}}
    void tower(double x,double z,double half,double high,bool bell){
        const P was=b.at;b.at=was+b.turn({x,0,z});const double t=high*.72;b.box(-half*1.15,half*1.15,-F-.6,1.4,-half*1.15,half*1.15,trim);const Sec a{0,0,half,half,half*.08},e{0,0,half*.84,half*.84,half*.08};b.loft(1.4,t,a,e,st);
        for(int i=1;i*6<t-3;++i){const double k=half*(1-.16*(i*6.)/t);b.box(-k-.1,k+.1,i*6.-.18,i*6.+.12,-k-.1,k+.1,trim);for(int s=0;s<4;++s){const double q=s*M_PI/2;const P c{std::sin(q)*(k+.02),i*6.+2.4,std::cos(q)*(k+.02)};b.put(Box,c,{.22,.9,.12},Dark,q);}}
        const double k=half*.84;b.box(-k-.35,k+.35,t,t+.4,-k-.35,k+.35,trim);if(bell){for(int s=0;s<4;++s)arcade(-k,k,t+.4,high*.9,-k+.3,.6,1,.62,st,true,s*M_PI/2);b.box(-k-.3,k+.3,high*.9,high*.9+.35,-k-.3,k+.3,trim);b.put(Oval,{0,high*.8,0},{k*.34,k*.42,k*.34},Bronze);}
        else b.box(-k,k,t+.4,high*.9,-k,k,st);const Sec c1{0,0,k,k,k*.5},c2{0,0,.1,.1,.04};b.loft(high*.9+.3,high*(r.snow>.35?1.18:1.06),c1,c2,r.snow>.35?Copper:trim);b.at=was;}
    void barrel(double x0,double x1,double y,double half,double rise,int m,double z=0){       // a vault along x
        Solid& q=b.put(Arch,{(x0+x1)/2,y+rise/2,z},{half,rise/2,(x1-x0)/2},m,M_PI/2);const double k[8]={0,-1,(half-.4)/half,2*(rise-.4)/rise,0,-1,1,2};std::copy(k,k+8,q.s);}
    void lattice(double foot,double top,double y0,double y1,int bays,double rr,int m){       // four raking legs with crossed braces
        const auto at=[&](int i,double y){const double k=foot+(top-foot)*(y-y0)/(y1-y0);return P{(i==0||i==3?-1:1)*k,y,(i<2?-1:1)*k};};for(int i=0;i<4;++i){b.rod(at(i,y0-F),at(i,y1),rr,m);b.box(at(i,y0).x-rr*2.4,at(i,y0).x+rr*2.4,-F-.6,.35,at(i,y0).z-rr*2.4,at(i,y0).z+rr*2.4,Concrete);}
        for(int j=0;j<bays;++j){const double a=y0+(y1-y0)*j/bays,e=y0+(y1-y0)*(j+1)/bays;for(int i=0;i<4;++i){b.rod(at(i,a),at((i+1)%4,e),rr*.42,m);b.rod(at((i+1)%4,a),at(i,e),rr*.42,m);b.rod(at(i,e),at((i+1)%4,e),rr*.5,m);}}}
    void wheel(P c,double R,double wide,int m){Solid& q=b.put(Arch,c,{R,R,wide},m);const double k[8]={0,0,(R-.32)/R,(R-.32)/R,0,0,1,1};std::copy(k,k+8,q.s);for(int i=0;i<8;++i){const double a=M_PI*i/4;b.rod(c,c+P{std::cos(a)*(R-.2),std::sin(a)*(R-.2),0},.06,m);}b.rod(c-P{0,0,wide*2.2},c+P{0,0,wide*2.2},.22,Dark);}

    // ---- a holy place: steps, a round hall under a dome or tent, an open walk round it, one tall tower that is seen from the road
    void temple(){
        const double y=std::min(3.6,1.2+X*.06),R=std::min(X,Z)*.62;plinth(X,Z,y,0,X*.42);const int n=12+int(r.seed%3)*2;const double h1=H*.34,h2=H*.2;
        round(R,y,y+h1*.62,n,.66,st,true,.8);b.ring(0,0,y+h1*.62,y+h1*.62+.45,R*1.08,R*1.08,R*.36,trim);const double in=R*.74;b.drum(0,0,y,y+h1,in,in,st);round(in+.32,y+h1*.64,y+h1,n,.34,st,false,.5);b.ring(0,0,y+h1,y+h1+.5,in*1.1,in*1.1,in*.5,trim);
        const double up=in*.86;b.drum(0,0,y+h1,y+h1+h2,up-.5,up-.5,st);round(up,y+h1+.5,y+h1+h2,n,.42,st,false,.6);b.ring(0,0,y+h1+h2,y+h1+h2+.4,up*1.1,up*1.1,up*.3,trim);const P was=b.at;cap(up,y+h1+h2+.4,H-h1-h2);
        // the door: a deep pointed gate on the street side
        for(int i=0;i<3;++i)b.arch(0,-R*.98-1.1+i*.55,y,y+h1*.95-i*.5,R*.36-i*.35,.3,R*.22-i*.12,h1*.55-i*.25,Build::Round,i%2?trim:st);b.box(-R*.2,R*.2,y,y+h1*.5,-R*.98+.6,-R*.98+.75,Timber);b.at=was;
        tower(X*.8,Z*.72,std::max(2.4,X*.11),H*1.55,true);if(X>16)tower(-X*.8,Z*.72,std::max(2.,X*.09),H*1.05,false);
        for(int e:{-1,1}){const double x=e*X*.86;b.box(x-.6,x+.6,y,y+1.1,-Z+.6,-Z+1.8,trim);b.drum(x,-Z+1.2,y+1.1,y+3.6,.32,.32,st);b.put(Oval,{x,y+3.9,-Z+1.2},{.42,.42,.42},Lamp);}
        for(double z=-Z+4;z<Z-3;z+=3.4)for(int e:{-1,1})b.box(e*X-.22,e*X+.22,y,y+.95,z,z+2.7,st);}
    void gate(){                                                            // over a way: X half the way's width
        const double w=std::max(1.6,X*.45),t=Z;for(int e:{-1,1}){const double x=e*(X+w);b.box(x-w,x+w,-F-.6,H*.82,-t,t,st);b.box(x-w-.2,x+w+.2,H*.82,H*.82+.35,-t-.2,t+.2,trim);b.box(x-w*.8,x+w*.8,H*.82+.35,H,-t*.8,t*.8,st);for(int i=-1;i<2;++i)b.box(x+i*w*.56-w*.16,x+i*w*.56+w*.16,H,H+.8,-t*.8,-t*.8+.4,st);b.box(x-.25,x+.25,H*.5,H*.62,-t-.02,-t+.2,Dark);
            const Sec a{x,0,w+.5,t+.5,.1},c{x,0,w,t,.1};b.loft(-F-.6,1.6,a,c,trim);}
        b.arch(0,0,H*.42,H*.78,X,t*.8,X*.96,std::min(X*.9,H*.3),Build::Round,st);b.box(-X,X,H*.78,H*.78+.3,-t*.86,t*.86,trim);}
    // ---- a mine
    void headframe(){
        const double w=X*.42;lattice(w,w*.72,.4,H*.86,std::max(4,int(H/6)),.24,Rust);for(int e:{-1,1}){b.rod({e*w*.75,H*.84,w*.6},{e*w*1.5,-F,Z*.98},.3,Rust);b.box(e*w*1.5-.9,e*w*1.5+.9,-F-.6,.3,Z*.98-.9,Z*.98+.9,Concrete);for(int i=1;i<5;++i){const double k=i/5.;const P a{e*w*(.75+.75*k),H*.84*(1-k),w*.6+(Z*.98-w*.6)*k};if(e<0)b.rod(a,{-a.x,a.y,a.z},.14,Rust);}}
        b.box(-w,w,H*.86,H*.86+.25,-w,w,Dark);for(int e:{-1,1}){const P c{e*w*.42,H*.86+3.1,0};wheel({c.x,c.y,c.z},2.7,.14,Dark);}
        for(int e:{-1,1})for(int s:{-1,1})b.rod({e*w*.8,H*.86,s*w*.8},{e*w*.42,H*.86+3.1,s*.5},.14,Rust);for(int i=0;i<4;++i){const double a=(i==0||i==3?-1:1)*w,c=(i<2?-1:1)*w;const double a2=(i==1||i==0?1:-1)*(i==0?w:i==2?w:w);(void)a2;b.rod({a,H*.86+1.1,-c},{a,H*.86+1.1,c},.05,Dark);b.rod({-a,H*.86+1.1,c},{a,H*.86+1.1,c},.05,Dark);}
        // shaft house at the foot, winding house behind, the ropes between them, a stack
        b.box(-w*1.25,w*1.25,-F-.6,5.2,-w*1.25,w*1.25,SheetRed);b.box(-w*1.35,w*1.35,5.2,5.5,-w*1.35,w*1.35,Sheet);b.box(-1.8,1.8,0,3.4,-w*1.25-.06,-w*1.25+.1,Dark);
        const double hx=X*.62,z0=Z*.5+w,z1=std::max(z0+9,Z*1.4),hh=8.5;b.box(-hx,hx,-F-.6,hh,z0+.7,z1-.7,Brick);arcade(-hx,hx,.6,hh,z0+.35,.7,5,.5,Brick,false);arcade(-hx,hx,.6,hh,-z1+.35,.7,5,.5,Brick,false,M_PI);barrel(-hx-.4,hx+.4,hh,(z1-z0)/2+.3,3.6,Sheet,(z0+z1)/2);
        for(int e:{-1,1})b.tube({e*w*.42,H*.86+5.7,0},{e*w*.42,(H+hh)*.46,z0*.5},{e*w*.42,hh+1.5,z0+2},.05,Dark);const Sec a{hx+3,(z0+z1)/2,1.5,1.5,.5},c{hx+3,(z0+z1)/2,.95,.95,.35};b.loft(-F-.6,H*.95,a,c,Brick);b.ring(hx+3,(z0+z1)/2,H*.95,H*.95+.5,1.25,1.25,.45,trim);}
    void sorting(){                                                         // breaker and loading house on legs, the ore wagons pass under it
        const double leg=6.2;for(double x=-X+1;x<=X-.9;x+=(2*X-2)/4)for(int e:{-1,1}){b.box(x-.35,x+.35,-F-.6,leg,e*Z*.8-.35,e*Z*.8+.35,Concrete);b.rod({x,leg-1.8,e*Z*.8},{x,leg,e*Z*.3},.16,Rust);}
        b.box(-X,X,leg,leg+.4,-Z,Z,Concrete);b.box(-X+.2,X-.2,leg+.4,H*.7,-Z+.2,Z-.2,SheetRed);b.box(-X*.3,X*.55,H*.7,H,-Z*.75,Z*.75,SheetBare);for(int s:{-1,1})for(int i=0;i<7;++i){const double x=-X+X*2*(i+.5)/7;b.box(x-.8,x+.8,leg+2,leg+3.6,s*(Z-.2)-.05,s*(Z-.2)+.05,Pane);b.box(x-.9,x+.9,leg+3.6,leg+3.8,s*(Z-.1)-.15,s*(Z-.1)+.15,Dark);}
        b.box(-X-.2,X+.2,H*.7,H*.7+.25,-Z-.2,Z+.2,Sheet);b.box(-X*.33,X*.58,H,H+.25,-Z*.82,Z*.82,Sheet);for(int i=-1;i<2;++i){const Sec a{i*X*.5,0,.5,.5,.1},c{i*X*.5,0,1.7,1.7,.3};b.loft(leg-2.2,leg,a,c,Rust);}
        const P a{X,H*.8,0},e{X+26,-F+1,0};for(int s:{-1,1}){b.rod(a+P{0,0,s*1.2},e+P{0,0,s*1.2},.16,Rust);b.rod(a+P{0,2.2,s*1.2},e+P{0,2.2,s*1.2},.12,Rust);for(int i=0;i<9;++i){const double k=i/9.;const P q=a+(e-a)*k,v=a+(e-a)*(k+1/9.);b.rod(q+P{0,2.2,s*1.2},v+P{0,0,s*1.2},.07,Rust);}}
        Solid& belt=b.put(Box,(a+e)*.5+P{0,.2,0},{(e-a).size()/2,.12,1.1},Dark);belt.u=b.turn((e-a).unit());belt.w=b.turn({0,0,1});belt.v=belt.w.cross(belt.u);for(double k:{.35,.7}){const P q=a+(e-a)*k;for(int s:{-1,1})b.rod({q.x,-F-1,s*2.2},q+P{0,0,s*1.1},.16,Rust);}}
    void heap(){                                                            // waste rock at the angle it rests at (34 degrees): many cones tipped one beside the other, blocks at the foot
        const auto cone=[&](double x,double z,double top,int m){const double low=-F-1,R=(top-low)*1.5;const double s=d.of(0,1.5);const Sec a{x,z,R,R*d.of(.85,1),R*.56},c{x+d.of(-.05,.05)*R,z+d.of(-.05,.05)*R,R*.16,R*.13,R*.09};b.loft(low,top*.86+low*.14,a,c,m,s);const Sec e{c.x,c.z,R*.04,R*.04,R*.02};b.loft(top*.86+low*.14,top,c,e,m,s);};
        const double T=X*.42;for(int i=0;i<26;++i){const double u=d.of(-.8,.8),v=d.of(-.45,.45);cone(X*u,Z*v,T*(1-.5*std::abs(u)-.5*std::abs(v))*d.of(.72,1.04),i%4==1?Quarry:i%4==3?Dark:Earth);}
        for(int i=0;i<160;++i){const double a=d.of(0,6.28),k=d.of(.9,1.35),s=d.of(.15,.9)*d.of(.4,1);b.put(Box,{std::cos(a)*X*k,-F*.4+s*.2,std::sin(a)*Z*k},{s,s*d.of(.5,.9),s*d.of(.6,1)},Quarry,d.of(0,3));}}
    void track(){                                                           // X: half its length, H: how much it climbs over that length
        const P a{-X,0,0},e{X,H,0};const P u=(e-a).unit();const auto bar=[&](P c,P h,int m){Solid& q=b.put(Box,c,h,m);q.u=b.turn(u);q.w=b.turn({0,0,1});q.v=q.w.cross(q.u);};const double l=(e-a).size()/2;
        for(int s:{-1,1})bar((a+e)*.5+P{0,.16,s*.53},{l+.02,.07,.035},Rust);const int n=int(2*l/.7);for(int i=0;i<n;++i)bar(a+(e-a)*((i+.5)/n)+P{0,.05,0},{.11,.06,.9},Timber);}
    void wagons(){for(int i=0;i<int(Z);++i){const double x=(i-(Z-1)/2)*3.3;const Sec a{x,0,.75,.42,.05},c{x,0,1.4,.85,.05};b.loft(.75,1.95,a,c,Rust);b.box(x-1.2,x+1.2,.6,.76,-.5,.5,Dark);for(int s:{-1,1})for(int e:{-1,1}){b.rod({x+e*.75,.45,s*.45},{x+e*.75,.45,s*.6},.26,Dark);}b.put(Oval,{x,1.95,0},{1.2,.42,.7},Quarry);b.rod({x+1.2,.7,0},{x+2.1,.7,0},.06,Dark);}}
    // ---- science
    void observatory(){
        const double R=std::min(X,Z)*.7,y=.9;b.drum(0,0,-F-.6,y,R*1.35,R*1.35,trim);b.drum(0,0,y,H*.52,R*.97,R*.97,st);round(R+.12,y+.6,H*.5,16,.36,st,false,.5);b.ring(0,0,H*.52,H*.52+.35,R*1.28,R*1.28,R*.4,trim);for(int i=0;i<32;++i)b.rod(polar(M_PI*i/16,R*1.22,H*.52+.35),polar(M_PI*i/16,R*1.22,H*.52+1.35),.025,Dark);b.ring(0,0,H*.52+1.33,H*.52+1.4,R*1.24,R*1.24,.07,Dark);
        const double y1=H*.55,h=H-y1;b.drum(0,0,H*.52,y1,R*1.01,R*1.01,Dark);b.dome(0,0,y1,y1+h,R,h,.25,Hull);const double turn=(r.seed%16)*M_PI/8,w=R*.17;                          // the slit: a dark band with two shutters beside it
        const auto rib=[&](double off,double rad,double lift,int m){const P o{-std::sin(turn)*off,0,std::cos(turn)*off},f{std::cos(turn),0,std::sin(turn)};const double c=std::sqrt(std::max(0.,1-off*off/R/R));P last;for(int i=0;i<=9;++i){const double a=M_PI/2*(i*1.1)/9;const P q=o+f*(std::cos(a)*R*c*lift)+P{0,y1+std::sin(a)*h*c*lift,0};if(i)b.rod(last,q,rad,m);last=q;}};
        rib(0,w*.8,.965,Dark);rib(-w,.13,1.02,White);rib(w,.13,1.02,White);const double k=X*.42;b.box(R*.7,R*.7+k*1.5,-F-.6,H*.36,-k*.7,k*.7,st);b.box(R*.7,R*.7+k*1.5+.25,H*.36,H*.36+.3,-k*.7-.25,k*.7+.25,trim);for(int s:{-1,1})for(int i=0;i<3;++i){const double x=R*1.25+i*k*.36;b.box(x-.45,x+.45,1.1,2.8,s*k*.7-.06,s*k*.7+.06,Pane);}b.box(R*.7+k*1.5-.02,R*.7+k*1.5+.08,0,2.4,-.7,.7,Timber);}
    void dish(){
        const double R=X,y=H-R*.55;lattice(R*.42,R*.2,.3,y-R*.18,3,.12,White);b.drum(0,0,y-R*.2,y-R*.05,R*.3,R*.3,Hull);const double lift=.72+.04*(r.seed%5);const P dir{std::cos(.7)*std::cos(lift),std::sin(lift),std::sin(.7)*std::cos(lift)};const P v=dir*-1.,u=P{0,1,0}.cross(v).unit(),w=u.cross(v);const P rim=P{0,y+R*.42,0}+dir*(R*.12);const double deep=R*.34;
        Solid& q=b.put(Shell,rim+v*(deep/2),{R,deep/2,R},White);const double k[8]={-1,(R-.12)/R,(deep-.12)/(deep/2),(R-.12)/R,-1,1,2,1};std::copy(k,k+8,q.s);q.u=b.turn(u);q.v=b.turn(v);q.w=b.turn(w);const P f=rim+dir*(R*.62);for(int i=0;i<4;++i){const double a=M_PI/2*i+.4;b.rod(rim+u*(std::cos(a)*R*.86)+w*(std::sin(a)*R*.86)+v*(deep*.2),f,.06,Hull);}b.rod(f-dir*.6,f+dir*.5,.32,Hull);
        for(int i=0;i<8;++i){const double a=M_PI/4*i;b.rod(P{0,y,0},rim+u*(std::cos(a)*R*.7)+w*(std::sin(a)*R*.7)+v*(deep*.55),.07,Hull);}b.box(-1.4,1.4,-F-.6,2.5,R*.5,R*.5+2.4,st);b.box(-1.5,1.5,2.5,2.7,R*.5-.1,R*.5+2.5,trim);}
    void mast(){lattice(X,X*.16,.3,H,std::max(6,int(H/5)),.13,r.seed%2?White:Rust);b.rod({0,H,0},{0,H*1.14,0},.09,White);for(int i=0;i<3;++i){const double y=H*(.62+.12*i),a=2.1*i;const P o=polar(a,X*.5,y);b.rod({0,y,0},o,.08,Hull);b.put(Cylinder,o,{.9,.25,.9},White).v=b.turn(polar(a,1,0));Solid& q=b.all.back();q.u=b.turn({0,1,0});q.w=q.u.cross(q.v);}b.put(Oval,{0,H*1.14,0},{.2,.2,.2},Lamp);}
    // ---- trade, farm, edge
    void market(){                                                          // an open hall of vaulted bays
        const int nx=std::max(2,int(2*X/6)),nz=std::max(1,int(2*Z/6));const double w=2*X/nx,l=2*Z/nz,y0=H*.55;b.box(-X-.5,X+.5,-F-.6,.02,-Z-.5,Z+.5,Pave);for(int i=0;i<=nx;++i)for(int j=0;j<=nz;++j){const double x=-X+i*w,z=-Z+j*l;b.box(x-.32,x+.32,0,.5,z-.32,z+.32,trim);b.drum(x,z,.5,y0-.35,.23,.23,st);b.box(x-.36,x+.36,y0-.35,y0,z-.36,z+.36,trim);}
        for(int i=0;i<nx;++i)for(int j=0;j<nz;++j){const double x=-X+(i+.5)*w,z=-Z+(j+.5)*l;b.groin(x,z,y0,H*.88,w/2,l/2,w/2-.3,H*.24,l/2-.3,H*.24,st);if(r.snow>.35){const Sec a{x,z,w/2,l/2,0},c{x,z,.1,.1,0};b.loft(H*.88,H*1.35,a,c,Copper);}else{b.dome(x,z,H*.88,H*1.12,w*.4,H*.24,.3,(i+j)%2?White:st==Ochre?Ceramic:White);}}
        for(int i=0;i<nx;++i)if(d.odds(.7)){const double x=-X+(i+.5)*w,z=-Z+l*(.4+.3*d.of(0,1));b.box(x-1.3,x+1.3,.75,.85,z-.55,z+.55,Timber);for(int s:{-1,1})b.box(x+s*1.1-.05,x+s*1.1+.05,0,.75,z-.4,z+.4,Timber);for(int k=0;k<5;++k)b.put(Oval,{x+d.of(-1.1,1.1),.95,z+d.of(-.35,.35)},{.17,.14,.17},k%2?Saffron:Olive);}}
    void silo(){const int n=2+int(r.seed%3);for(int i=0;i<n;++i){const double x=(i-(n-1)/2.)*X*2.05/n*1.02,R=X/n*.96;b.drum(x,0,-F-.6,H*.84,R,R,i%3==1?Concrete:st);for(double y=2;y<H*.8;y+=2.6)b.ring(x,0,y,y+.1,R+.05,R+.05,.09,Rust);const Sec a{x,0,R*1.05,R*1.05,R*.6},c{x,0,.2,.2,.1};b.loft(H*.84,H,a,c,Sheet);b.box(x-.6,x+.6,0,2.1,-R-.1,-R+.3,Timber);}b.box(-X*.9,X*.9,H*.98,H*1.02+.6,-.5,.5,SheetBare);}
    void barn(){const double y=.35;b.box(-X,X,-F-.6,y,-Z,Z,trim);b.box(-X+.1,X-.1,y,H*.6,-Z+.1,Z-.1,r.snow>.2?Timber:st);const int n=std::max(3,int(X*.7));for(int s:{-1,1})for(int i=0;i<=n;++i){const double x=-X+.2+(2*X-.4)*i/n;b.box(x-.12,x+.12,y,H*.6,s*(Z-.05)-.1,s*(Z-.05)+.1,Bark);}b.box(-1.7,1.7,y,3.1,-Z-.02,-Z+.2,Dark);b.box(-1.8,0,y,3.15,-Z-.12,-Z-.02,Bark);
        const double rise=H*.4;for(int s:{-1,1}){const double L=std::hypot(Z+.5,rise);Solid& q=b.put(Box,{0,H*.6+rise/2,s*(Z+.5)/2},{X+.4,.09,L/2+.05},r.snow>.2?SheetSlate:SheetRed);const P w=P{0,-rise,s*(Z+.5)}.unit();q.u=b.turn({1,0,0});q.w=b.turn(w);q.v=q.w.cross(q.u);}for(int e:{-1,1}){Solid& q=b.put(Loft,{e*(X-.2),H*.6+rise/2,0},{Z,rise/2,Z},r.snow>.2?Timber:st);const double k[8]={.1/Z,.5,0,-.5+.02,0,0,0,0};std::copy(k,k+8,q.s);}}
    void windpump(){lattice(X,X*.22,.2,H,4,.06,Rust);const P c{0,H+.4,-.6};for(int i=0;i<14;++i){const double a=2*M_PI*i/14;const P o{std::cos(a),std::sin(a),0};Solid& q=b.put(Box,c+o*1.35,{.62,.17,.015},Sheet);q.u=b.turn(o);q.v=b.turn(P{-o.y,o.x,.45}.unit());q.w=q.u.cross(q.v);}b.rod(c,{0,H+.4,2.4},.05,Rust);b.box(-.02,.02,H,H+.9,1.7,2.7,Sheet);b.rod({0,-F,0},{0,H,0},.03,Dark);b.ring(X+2.4,0,-F-.5,1.1,1.9,1.9,.25,st);b.drum(X+2.4,0,-F-.5,.85,1.7,1.7,Pane);}
    void plough(){for(int i=0;i<12;++i){const double z=-Z+Z*2*(i+.5)/12;const P u=P{1,H,0}.unit();Solid& q=b.put(Box,{d.of(-.05,.05),F*z,z},{X*std::sqrt(1+H*H),.11,.2+d.of(-.03,.03)},i%5==2?Clay:Earth);q.u=b.turn(u);q.w=b.turn({0,0,1});q.v=q.w.cross(q.u);}}      // H, foot: slope of the ground along x and z
    // ---- what fills a square and the fields
    void stall(){const int cloth[6]={Saffron,Indigo,Olive,Wool,Cloth,SheetRed};const int c0=cloth[r.seed%6];for(int e:{-1,1})for(int q:{-1,1})b.rod({e*X*.94,-F,q*Z*.9},{e*X*.94,q<0?2.15:2.7,q*Z*.9},.035,Timber);const double L=std::hypot(Z*2.3,.6);for(int i=0;i<6;++i){Solid& c=b.put(Box,{-X+X*2*(i+.5)/6,2.46,-Z*.12},{X/6,.012,L/2},i%2?c0:Wool);const P w=P{0,.6,Z*2.3}.unit();c.w=b.turn(w);c.u=b.turn({1,0,0});c.v=c.w.cross(c.u);Solid& v=b.put(Box,{-X+X*2*(i+.5)/6,2.02,-Z*1.27},{X/6-.01,.13,.012},i%2?c0:Wool);(void)v;}
        b.box(-X*.9,X*.9,.82,.88,-Z*.75,Z*.1,Timber);for(int e:{-1,1})b.box(e*X*.8-.04,e*X*.8+.04,0,.82,-Z*.7,0,Timber);const int goods[5]={Saffron,Olive,Clay,Rose,Copper};for(int i=0;i<4;++i){const double x=-X*.68+X*1.36*i/3;const int g=goods[(r.seed+i)%5];b.box(x-.3,x+.3,.88,1.04,-Z*.7,-Z*.1,Bark);for(int k=0;k<9;++k)b.put(Oval,{x-.2+.2*(k%3),1.08+.03*(k%2),-Z*.62+.17*(k/3)},{.09,.08,.09},g);}
        for(int i=0;i<3;++i){const double x=d.of(-X*.8,X*.8);b.box(x-.28,x+.28,0,.34,Z*.35,Z*.35+.42,Timber);if(i){const double X0=x,Z0=Z*.35+.21;const Sec a{X0,Z0,.18,.15,.12},m{X0+.01,Z0,.23,.185,.16},n{X0-.01,Z0,.20,.16,.14},s{X0,Z0,.11,.09,.08},t{X0,Z0,.045,.045,.04},e{X0+.02,Z0,.10,.07,.05};const int c=i%2?Wool:Hair;b.loft(.34,.46,a,m,c);b.loft(.46,.64,m,n,c);b.loft(.64,.75,n,s,c);b.loft(.75,.82,s,t,c);b.drum(X0,Z0,.805,.845,.052,.052,Bark);b.loft(.84,.92,t,e,c);}}b.rod({-X*.5,2.35,-Z*.9},{-X*.5,1.95,-Z*.9},.01,Dark);if(!later())b.put(Oval,{-X*.5,1.88,-Z*.9},{.1,.13,.1},Lamp);else{const double q=.105,x=-X*.5,z=-Z*.9,y=1.84;b.dome(x,z,y-q*.35,y+q*1.45,q*2.1,q*1.8,q*.16,Bronze);b.drum(x,z,y+q*1.35,y+q*1.9,q*.5,q*.5,Dark);b.drum(x,z,y+q*.7,y+q*1.35,q*.42,q*.42,Bone);b.put(Oval,{x,y,z},{q*.85,q,q*.85},Lamp);}}      // a shade over the bulb, as the street lamps
    static bool later(){static const bool v=[]{const char* e=std::getenv("PERI_CIV_NEWHOUSES");return e&&*e=='1';}();return v;}      // PERI_CIV_NEWHOUSES=1: shades over the stall bulbs, tubs and seats of one stone
    void tub(){if(later()){      // an open trough of stone full of soil: the rim is four stones, not a lid, or no tree can stand in it
            b.box(-X*.62,X*.62,-F-.3,H-.3,-Z*.62,Z*.62,st);for(int e:{-1,1}){b.box(e>0?X*.53:-X*.62,e>0?X*.62:-X*.53,H-.3,H,-Z*.62,Z*.62,st);b.box(-X*.53,X*.53,H-.3,H,e>0?Z*.53:-Z*.62,e>0?Z*.62:-Z*.53,st);b.box(e>0?X*.52:-X*.68,e>0?X*.68:-X*.52,H,H+.07,-Z*.68,Z*.68,st);b.box(-X*.52,X*.52,H,H+.07,e>0?Z*.52:-Z*.68,e>0?Z*.68:-Z*.52,st);}
            b.box(-X*.53,X*.53,H-.3,H+.03,-Z*.53,Z*.53,Earth);b.bed(-X*.52,X*.52,H+.03,-Z*.52,Z*.52,.55,30,.5,.8,true);b.box(-X,X,.4,.46,-Z*1.12,-Z*.78,Timber);for(int e:{-1,1})b.box(e*X*.8-.06,e*X*.8+.06,-F,.4,-Z*1.1,-Z*.8,st);return;}
        b.box(-X*.62,X*.62,-F-.3,H,-Z*.62,Z*.62,st);b.box(-X*.68,X*.68,H,H+.07,-Z*.68,Z*.68,later()?st:trim);b.bed(-X*.52,X*.52,H+.06,-Z*.52,Z*.52,.55,30,.5,.8,true);b.box(-X,X,.4,.46,-Z*1.12,-Z*.78,Timber);for(int e:{-1,1})b.box(e*X*.8-.06,e*X*.8+.06,-F,.4,-Z*1.1,-Z*.8,st);}
    void bench(){for(int e:{-1,1})b.box(e*X*.7-.16,e*X*.7+.16,-F-.2,.38,-Z*.8,Z*.8,st);b.box(-X,X,.38,.5,-Z,Z,later()?st:trim);if(r.seed%2){b.box(-X*.8,-X*.1,.5,.53,-Z*.8,Z*.8,Wool);b.box(X*.1,X*.8,.5,.53,-Z*.8,Z*.8,Indigo);}}      // felt mats on stone
    // Goods waiting for the caravan: corded bales, sacks that sag against each other, two chests, a cover thrown over one end
    void bales(){const int felt[4]={Wool,Bone,Olive,Wool};b.box(-1.9,1.9,-F,.05,-.72,.72,Timber);for(int i=0;i<9;++i)b.box(-1.88+.42*i,-1.5+.42*i,.05,.075,-.72,.72,Bark);
        const auto bale=[&](double x,double y,double z,double hx,double h,double hz,int m){const Sec lo{x,z,hx*.94,hz*.94,.04},mi{x,z,hx,hz,.055},up{x+d.of(-.02,.02),z,hx*.92,hz*.92,.05};b.loft(y,y+h*.42,lo,mi,m);b.loft(y+h*.42,y+h,mi,up,m);
            for(double q:{-.52,.52}){const double X=x+hx*q;for(int e:{-1,1})b.tube({X,y+.01,z+e*hz*.90},{X,y+h*.45,z+e*(hz*1.07)},{X,y+h+.01,z+e*hz*.84},.013,Bark);b.rod({X,y+h+.012,z-hz*.86},{X,y+h+.012,z+hz*.86},.013,Bark);}for(int e:{-1,1})b.tube({x+e*hx*.9,y+.01,z},{x+e*hx*1.07,y+h*.45,z},{x+e*hx*.84,y+h+.01,z},.013,Bark);b.rod({x-hx*.86,y+h+.014,z},{x+hx*.86,y+h+.014,z},.013,Bark);b.put(Oval,{x,y+h+.03,z},{.045,.03,.045},Bark);};
        double x=-1.45;for(int i=0;i<3;++i){const double hx=d.of(.34,.42);bale(x,.075,d.of(-.05,.05)-.2,hx,d.of(.44,.54),.33,felt[(i+r.seed)%4]);if(i<2)bale(x+.3+d.of(-.06,.06),.6,-.16+d.of(-.04,.04),d.of(.33,.39),d.of(.38,.46),.3,felt[(i+2+r.seed)%4]);x+=.86;}
        for(int i=0;i<6;++i){const int low=i<4;const double X=low?.60+.36*(i%4):.79+.36*(i-4),Z_=.36+d.of(-.03,.03),Y=low?.075:.30,a=d.of(-.14,.14);const int m=i%3==1?Bone:Wool;b.put(Oval,{X,Y+.13,Z_},{.215,.135,.33},m,a);b.put(Oval,{X,Y+.12,Z_},{.19,.12,.36},m,a);for(int e:{-1,1})b.put(Oval,{X+std::sin(a)*e*.37,Y+.12,Z_+e*.37},{.10,.035,.05},m,a);}      // sacks lying on each other, their corners tied
        for(int i=0;i<2;++i){const double X=1.28,Z_=-.32,y=.075+.50*i,w=i?.30:.38;b.box(X-w,X+w,y,y+.36,Z_-.24,Z_+.24,Timber);const Sec lo{X,Z_,w+.015,.255,.02},up{X,Z_,w-.01,.17,.08};b.loft(y+.36,y+.485,lo,up,Timber);for(double q:{-.62,.62})b.box(X+w*q-.025,X+w*q+.025,y-.004,y+.37,Z_-.262,Z_+.262,Rust);b.box(X-.045,X+.045,y+.27,y+.40,Z_-.285,Z_-.24,Bronze);}
        for(int i=0;i<4;++i){const double z0=-.56+.24*i,y=1.10-.035*std::abs(i-1.5);const Sec q{-1.02+d.of(-.03,.03),z0,.52,.135,.02},s{-1.02,z0,.50,.13,.02};b.loft(y,y+.022,q,s,Indigo);}}
    // A niche for travellers beside a rock: a pillar of rough courses, a small roof of slabs, a lamp that burns, stones people have added, a bench
    void wayshrine(){b.box(-.62,.62,-F-.6,.34,-.42,.5,st);b.box(-.5,.5,.34,.92,-.32,.42,st);for(int e:{-1,1})b.box(e*.39-.11,e*.39+.11,.92,1.62,-.32,.42,st);b.box(-.28,.28,.92,1.62,.18,.42,st);b.arch(0,.05,1.36,1.86,.5,.37,.28,.27,Build::Round,trim);b.box(-.54,.54,.88,.95,-.4,.44,trim);for(int i=0;i<4;++i){const Sec a{0,.05,.72-.15*i,.58-.11*i,.02},c{0,.05,.66-.15*i,.53-.11*i,.02};b.loft(1.86+.1*i,1.975+.1*i,a,c,i%2?Granite:Slab);}b.put(Oval,{0,2.36,.05},{.11,.15,.11},st);
        b.drum(0,-.02,.95,1.02,.075,.075,Bronze);b.put(Oval,{0,1.07,-.02},{.03,.05,.03},Lamp);for(int i=0;i<3;++i)b.put(Oval,{-.17+.15*i,.985,-.2},{.035,.035,.035},i==1?Rose:Bone);const int c[4]={Saffron,Wool,Indigo,Rose};for(int i=0;i<4;++i){const double x=-.42+.27*i;b.box(x-.05,x+.05,1.42-.05*(i%2),1.80,-.345,-.33,c[(i+r.seed)%4]);}
        for(int i=0;i<26;++i){const double t=i/26.,a=i*2.4;const double q=.55*(1-t)+.05;b.put(Oval,{-1.28+std::cos(a)*q,.62*t+.05-F*.2,.12+std::sin(a)*q},{d.of(.10,.19)*(1.1-.5*t),d.of(.07,.12),d.of(.09,.16)*(1.1-.5*t)},i%4==0?Granite:st,d.of(0,3));}
        b.box(.95,2.65,.38,.49,-.28,.2,trim);for(double x:{1.15,2.45})b.box(x-.15,x+.15,-F-.5,.38,-.22,.15,st);}
    void trough(){b.box(-X,X,-F-.4,.62,-Z,Z,st);b.box(-X+.18,X-.18,.6,.625,-Z+.18,Z-.18,Pane);for(int e:{-1,1}){b.box(-X-.05,X+.05,.62,.72,e*(Z-.09)-.13,e*(Z-.09)+.13,trim);b.box(e*(X-.09)-.13,e*(X-.09)+.13,.62,.72,-Z+.18,Z-.18,trim);}b.box(-.28,.28,-F-.4,1.75,Z,Z+.5,st);b.box(-.36,.36,1.75,1.9,Z-.08,Z+.58,trim);b.rod({0,1.3,Z+.1},{0,1.24,Z-.3},.045,Bronze);b.rod({0,1.24,Z-.3},{0,.62,Z-.34},.02,Pane);}
    // A solid in its own frame: v is its axis, a the turn about it.
    void lay(int kind,P c,P h,P v,double a,int m,P off={}){
        v=v.unit();P u=v.cross(std::abs(v.y)<.9?P{0,1,0}:P{1,0,0}).unit(),w=u.cross(v);const P x=u*std::cos(a)+w*std::sin(a),z=x.cross(v);Solid& q=b.put(kind,c+x*off.x+v*off.y+z*off.z,h,m);q.u=b.turn(x);q.v=b.turn(v);q.w=b.turn(z);
    }
    void melon(P c,double R,P axis,int m){                              // nine ribs round one axis, a stalk where it hung
        const double H=R*.88;const double a0=d.of(0,1);for(int i=0;i<9;++i)lay(Oval,c,{R*.58,H,R*.46},axis,a0+2*M_PI*i/9,m,{R*.42,0,0});
        const P v=axis.unit(),t=c+v*(H*.93),e=t+v*.035;b.rod(c+v*(H*.8),e,.011,Bark);b.rod(e,e+(v+P{d.of(-.9,.9),d.of(-.1,.4),d.of(-.9,.9)}).unit()*.045,.008,Bark);
    }
    void melons(){
        struct Ball {P c;double R;};std::vector<Ball> had;
        for(int i=0;i<44;++i){const double R=d.of(.125,.15);P best;double low=1e9;
            for(int k=0;k<60;++k){const double x=d.of(-1.22+R,1.02-R),z=d.of(-.52+R,.52-R);double y=.8+R*.93;for(const Ball& o:had){const double q=std::hypot(x-o.c.x,z-o.c.z),r=(R+o.R)*.965;if(q<r)y=std::max(y,o.c.y+std::sqrt(r*r-q*q));}if(y<low){low=y;best={x,y,z};}}
            if(low+R>1.42)break;had.push_back({best,R});melon(best,R,{d.of(-.8,.8),d.of(.25,1),d.of(-.8,.8)},i%4==1?Ochre:Olive);}
    }
    void sack(double x,double y,double z,double hx,double hy,double hz,double spin){      // full of grain, lying: soft bulges that run into each other, the tied neck at one end, two ears at the other
        const P was=b.at;b.at=was+b.turn({x,0,z});const double c=std::cos(spin),s=std::sin(spin);const auto at=[&](double u,double h,double w){return P{u*c+w*s,y+h,w*c-u*s};};
        const auto bulge=[&](double u,double h,double w,double a,double e,double f){b.put(Oval,at(u,h,w),{a,e,f},Wool,spin);};
        bulge(0,hy*.98,0,hx*.99,hy*.98,hz*.97);for(int e:{-1,1})for(int f:{-1,1})bulge(e*hx*.36+d.of(-.01,.01),hy*(.86+d.of(-.04,.04)),f*hz*.34,hx*.60,hy*.86,hz*.63);
        bulge(hx*.10,hy*1.10,hz*d.of(-.2,.2),hx*.62,hy*.84,hz*.60);bulge(hx*.74,hy*.88,0,hx*.27,hy*.50,hz*.42);
        b.rod(at(hx*.90,hy*.88,0),at(hx+.03,hy*.90,0),.030,Wool);b.rod(at(hx+.004,hy*.89,0),at(hx+.020,hy*.895,0),.036,Bark);for(int e=0;e<3;++e){const double q=(e-1)*.55;b.rod(at(hx+.018,hy*.9,0),at(hx+.078,hy*.9+.022*(e==1),.052*q),.022,Wool);}
        for(int e:{-1,1})bulge(-hx*.90,hy*.90,e*hz*.66,.052,.030,.034);b.at=was;
    }
    void sacks(){
        for(int i=0;i<3;++i)for(int e:{-1,1})sack(-.84+.76*i+d.of(-.015,.015),.8,e*.262,.335,.125,.235,(d.odds(.5)?0:M_PI)+d.of(-.05,.05));
        const int n=d.odds(.5)?2:3;for(int i=0;i<n;++i)sack(-.70+.62*i+d.of(-.03,.03),1.005,d.of(-.05,.05),.36,.12,.235,M_PI/2*(d.odds(.5)?1:-1)+d.of(-.12,.12));
    }
    void crateAt(double x,double y,double z,double hx,double h,double hz){   // slats with gaps on four posts, dark inside
        b.box(x-hx+.018,x+hx-.018,y+.01,y+h-.05,z-hz+.018,z+hz-.018,Dark);b.box(x-hx,x+hx,y,y+.02,z-hz,z+hz,Timber);const int n=3;const double g=.022,t=(h-.02-g*(n-1))/n;
        for(int i=0;i<n;++i){const double q=y+.02+i*(t+g);for(int e:{-1,1}){b.box(x-hx,x+hx,q,q+t,z+e*hz-.009,z+e*hz+.009,Timber);b.box(x+e*hx-.009,x+e*hx+.009,q,q+t,z-hz,z+hz,Timber);}}
        for(int e:{-1,1})for(int f:{-1,1})b.box(x+e*(hx-.02)-.02,x+e*(hx-.02)+.02,y,y+h+.004,z+f*(hz+.012)-.012,z+f*(hz+.012)+.012,Bark);
        for(int i=0;i<4;++i){const double w=2*hz/4;b.box(x-hx,x+hx,y+h,y+h+.016,z-hz+w*i+.007,z-hz+w*(i+1)-.007,Timber);}
    }
    void crates(){
        for(int i=0;i<3;++i)for(int e:{-1,1})crateAt(-.86+.74*i+d.of(-.02,.02),.8,e*.262,.33,.30,.225);
        const int gone=int(d.of(0,2.99));for(int i=0;i<3;++i)if(i!=gone)crateAt(-.84+.74*i+d.of(-.03,.03),1.117,d.of(-.16,.16),.30,.26,.22);
    }
    void spoked(P c,double R,double wide,double side){                  // rim of bent wood under an iron tyre, ten spokes, a turned hub with its cap
        const auto hoop=[&](double r,double in,double w,int m){Solid& q=b.put(Arch,c,{r,r,w},m);const double k[8]={0,0,in/r,in/r,0,0,1,1};std::copy(k,k+8,q.s);};hoop(R,R-.013,wide*.92,Dark);hoop(R-.011,R-.075,wide,Timber);
        for(int i=0;i<10;++i){const double a=M_PI*(i+.5)/5;b.rod(c+P{std::cos(a)*.06,std::sin(a)*.06,side*.012},c+P{std::cos(a)*(R-.06),std::sin(a)*(R-.06),0},.019,Timber);}
        b.rod(c-P{0,0,.085},c+P{0,0,.085},.080,Bark);for(int e:{-1,1})b.rod(c+P{0,0,e*.062},c+P{0,0,e*.076},.084,Dark);b.rod(c+P{0,0,side*.08},c+P{0,0,side*.115},.034,Dark);
    }
    void cart(){const int load=r.seed%3;b.box(-1.25,1.05,.72,.8,-.55,.55,Timber);for(int s:{-1,1}){b.box(-1.25,1.05,.8,1.15,s*.55-.025,s*.55+.025,Bark);spoked({-.1,.56,s*.70},.56,.032,s);b.box(-.16,-.04,.58,.73,s*.44-.05,s*.44+.05,Timber);if(s>0)b.rod({-.1,.56,-.66},{-.1,.56,.66},.032,Bark);b.rod({1.05,.76,s*.42},{2.,.5,s*.36},.035,Timber);}b.box(-1.28,-1.22,.8,1.15,-.55,.55,Bark);b.rod({.8,.72,0},{.85,0,0},.04,Timber);if(load==0)sacks();else if(load==1)crates();else melons();}
    // ---- behind the houses: firewood, washing, a shed, a piece of fence. H: height, F: how far the feet reach down a slope
    void wood(){b.box(-X,X,-F-.3,.04,-Z*.8,Z*.8,st);const int rows=std::max(3,int(H/.145)),n=std::max(5,int(2*X/.165));for(int j=0;j<rows;++j)for(int i=0;i<n-j%2;++i){if(j==rows-1&&d.odds(.35))continue;const double x=-X+(i+.5+.5*(j%2))*2*X/n,y=.115+j*.142,e=d.of(-.05,.05);b.rod({x,y,-Z+e},{x+d.of(-.015,.015),y,Z+e},d.of(.062,.08),d.odds(.35)?Timber:Bark);}
        for(int e:{-1,1})for(int q:{-1,1})b.rod({e*(X+.06),-F-.3,q*Z*.6},{e*(X+.06),H+(q<0?.16:.34),q*Z*.6},.04,Timber);Solid& c=b.put(Box,{0,H+.29,0},{X+.22,.022,Z+.28},Bark);const P w=P{0,.15,1}.unit();c.w=b.turn(w);c.u=b.turn({1,0,0});c.v=c.w.cross(c.u);}
    void washing(){for(int e:{-1,1}){b.rod({e*X,-F-.4,0},{e*X,H,0},.05,Timber);b.rod({e*X,H-.08,-.4},{e*X,H-.08,.4},.03,Timber);}const int cloth[5]={Wool,Cloth,Indigo,Olive,Saffron};for(int q:{-1,1}){b.rod({-X,H-.06,q*.36},{X,H-.06,q*.36},.008,Dark);double x=-X+d.of(.2,.6);while(x<X-.5){const double w=d.of(.3,.85),h=w>.6?d.of(.7,1.15):d.of(.35,.8);if(x+w>X-.15)break;b.box(x,x+w,H-.08-h,H-.05,q*.36-.006,q*.36+.006,cloth[int(d.of(0,4.99))]);x+=w+d.of(.06,d.odds(.3)?1.1:.25);}}}
    void shed(){b.box(-X-.06,X+.06,-F-.4,.12,-Z-.06,Z+.06,st);b.box(-X,X,.12,H,-Z,Z,Timber);const int n=std::max(4,int(2*X/.34));for(int q:{-1,1})for(int i=0;i<=n;++i){const double x=-X+2*X*i/n;b.box(x-.025,x+.025,.12,H,q*Z-.018,q*Z+.018,Bark);}for(int e:{-1,1})for(int i=0;i<=4;++i){const double z=-Z+2*Z*i/4;b.box(e*X-.018,e*X+.018,.12,H,z-.025,z+.025,Bark);}
        const double x0=-X*.55;b.box(x0,x0+.8,.12,1.86,-Z-.045,-Z,Bark);b.box(x0+.66,x0+.72,.95,1.05,-Z-.075,-Z-.04,Bronze);Solid& c=b.put(Box,{0,H+.07,0},{X+.2,.05,Z+.26},Bark);const P w=P{0,-.13,1}.unit();c.w=b.turn(w);c.u=b.turn({1,0,0});c.v=c.w.cross(c.u);b.box(-X,X,H-.02,H+.12,-Z,-Z+.1,Timber);}
    void fence(){const int m=std::max(2,int(2*X/1.5));for(int i=0;i<=m;++i){const double x=-X+2*X*i/m;b.rod({x,-F-.5,0},{x+d.of(-.05,.05),H+d.of(-.06,.06),d.of(-.04,.04)},.05,Bark);}for(double y:{H*.42,H*.85})for(int i=0;i<m;++i){if(d.odds(.05))continue;const double a=-X+2*X*i/m,c=-X+2*X*(i+1)/m;b.rod({a-.08,y+d.of(-.03,.03),.05},{c+.08,y+d.of(-.03,.03),.05},.032,Timber);}}
    // ---- against the high bases of plots; the wall stands at z = 0, the open side is -z
    void buttress(){const double h1=H*.52,h2=H-.3;b.box(-X-.05,X+.05,-F-.4,.22,-Z-.07,.05,st);b.box(-X,X,.22,h1,-Z,.05,st);const auto slope_=[&](double y,double za,double zb,double up){const Sec a{0,(za+.05)/2,X+.02,(.05-za)/2+.02,.01},c{0,(zb+.05)/2,X,(.05-zb)/2,.01};b.loft(y,y+up,a,c,st);};slope_(h1,-Z,-Z*.55,.24);b.box(-X,X,h1+.24,h2,-Z*.55,.05,st);slope_(h2,-Z*.55,-.02,.3);}
    void spout(){b.box(-X-.05,X+.05,H-.12,H-.03,-Z,.05,Ashlar);for(int e:{-1,1})b.box(e*(X+.02)-.03,e*(X+.02)+.03,H-.03,H+.05,-Z,.05,Ashlar);b.box(-.42,.42,-.12,.05,-.75,.02,Quarry);}      // carries the water of the yard off the wall; a flat stone where it falls
    void cellar(){const double w=X-.1;b.box(-X-.12,X+.12,-F-.3,.1,-.62,.03,st);for(int e:{-1,1})b.box(e*(X+.02)-.11,e*(X+.02)+.11,.1,H,-.17,.05,Ashlar);b.box(-X-.2,X+.2,H,H+.24,-.2,.05,Ashlar);const int n=5;for(int i=0;i<n;++i){const double a=-w+2*w*i/n;b.box(a+.006,a+2*w/n-.006,.12,H-.02,-.085,-.03,Timber);}for(double y:{.45,H-.4})b.box(-w,w*.8,y-.035,y+.035,-.105,-.08,Dark);b.ring(w*.62,-.11,1.02,1.1,.05,.05,.014,Dark);}
    void litter(){for(int i=0;i<46;++i){const double k=std::pow(d.of(0,1),.7),a=d.of(0,6.283),x=std::cos(a)*X*k,z=std::sin(a)*Z*k,w=d.of(0,3.14),l=d.of(.06,.17);b.rod({x-std::cos(w)*l,.007,z-std::sin(w)*l},{x+std::cos(w)*l,.012,z+std::sin(w)*l},d.of(.004,.007),d.odds(.75)?Bone:Bark);}for(int i=0;i<5;++i){const double a=d.of(0,6.283),k=d.of(0,.8);b.put(Oval,{std::cos(a)*X*k,.004,std::sin(a)*Z*k},{d.of(.06,.16),.012,d.of(.05,.12)},Earth,d.of(0,3));}}      // straw and trodden dirt where people trade
    void crop(){for(int i=0;i<4;++i){const double z=-Z+Z*2*(i+.5)/4;for(int k=0;k<3;++k){const double x0=-X+2*X*k/3,x1=x0+2*X/3-(!later()||H*H+F*F>1e-4?.12:0),y=H*(x0+x1)/2+F*z;const bool flat_=later()&&std::abs(F)<=.02;const double in_=flat_?.13:-1.;b.box(flat_?std::max(x0,-X+.08):x0,flat_?std::min(x1,X-.08):x1,y-.5,y+.16,std::max(z-.62,-Z+in_),std::min(z+.62,Z-in_),Earth);if(later()&&std::abs(F)>.02){const double s=F>0?-1:1,q=z+s*.62;const double low=y-.55-std::abs(F)*1.1;b.box(x0-.06,x1+.06,low,y+.10,std::min(q,q+s*.2),std::max(q,q+s*.2),st);b.box(x0-.06,x1+.06,y+.10,y+.21,std::min(q-s*.04,q+s*.24),std::max(q-s*.04,q+s*.24),st);if(k==0)b.box(x0-.2,x0,low,y+.18,z-.62,z+.62,st);if(k==2)b.box(x1,x1+.2,low,y+.18,z-.62,z+.62,st);}      // the earth of a step is held by a wall of the place's stone, not by its own bare side
        b.bed(x0+.05,x1-.05,y+.17,z-.5,z+.5,.55,30,.5,.8);}}}
    void beds(){for(int i=0;i<2;++i)for(int k=0;k<3;++k){const double x0=-X+.3+2*X*k/3,x1=x0+2*X/3-.8,z=i?Z*.5:-Z*.5,y=std::max(H*x0,H*x1)+F*z+(F>0?F:-F)*1.6;for(int e:{-1,1}){b.box(x0,x1,y-1.2,y+.3,z+e*1.6-.07,z+e*1.6+.07,Timber);b.box(e<0?x0:x1-.12,e<0?x0+.12:x1,y-1.2,y+.3,z-1.6,z+1.6,Timber);}b.box(x0+.1,x1-.1,y-1.2,y+.2,z-1.55,z+1.55,Earth);if((i*3+k)%4!=3)b.bed(x0+.15,x1-.15,y+.21,z-1.45,z+1.45,.55,30,.5,.8);}}
    void floor(){b.drum(0,0,-F-.6,.06,X,X,Pave);const int n=30;for(int i=0;i<n;++i){const double a=2*M_PI*i/n;if(i==22||i==23)continue;const P q=polar(a,X*.98,0);b.put(Box,{q.x,.18-F*.3,q.z},{X*M_PI/n*.92,.3+F*.3,.2},st,-a+M_PI/2);}for(int i=0;i<3;++i){const P q=polar(1.+i*.9,X*.55,0);const Sec a{q.x,q.z,1.5,1.5,.8},c{q.x,q.z,.15,.15,.07};b.loft(.06,d.of(1.5,2.4),a,c,Saffron);}b.rod({0,0,0},{0,1.9,0},.09,Bark);}
    void well(){b.drum(0,0,-F-.6,.16,2.25,2.25,later()?st:trim);b.drum(0,0,-F-.6,.32,1.78,1.78,st);b.ring(0,0,-F-.6,.95,1.25,1.25,.32,st);b.drum(0,0,-F-.5,.2,.95,.95,Dark);for(int e:{-1,1})b.box(e*1.15-.09,e*1.15+.09,.6,2.5,-.09,.09,Timber);b.rod({-1.15,2.15,0},{1.15,2.15,0},.09,Bark);b.rod({0,2.15,0},{0,.6,0},.015,Dark);for(int s:{-1,1}){Solid& q=b.put(Box,{0,2.72,s*.5},{1.6,.035,.65},Bark);const P w=P{0,-.42,s*1.}.unit();q.w=b.turn(w);q.u=b.turn({1,0,0});q.v=q.w.cross(q.u);}}
    void cistern(){const double R=X;b.ring(0,0,-F-.6,.7,R*1.08,R*1.08,R*.16,trim);b.dome(0,0,.4,.4+H,R,H,.35,st);for(int i=0;i<5;++i)b.ring(0,0,.4+H*std::sqrt(1-std::pow(.95-.17*i,2))-.1,.4+H*std::sqrt(1-std::pow(.95-.17*i,2))+.12,R*(.95-.17*i)+.25,R*(.95-.17*i)+.25,.5,trim);b.drum(0,0,.2+H,1.5+H,.5,.5,trim);for(int i=0;i<2;++i)b.arch(0,-R-1.6+i*1.2,.0,3.4-i*.3,1.7-i*.2,.6,1.-i*.05,1.6,Build::Round,st);b.box(-1,1,-F-.6,.05,-R-2.2,-R,trim);}
    void pen(){const int n=std::max(3,int(X/1.2));const auto side=[&](P a,P e){const int m=std::max(2,int((e-a).size()/2.4));for(int i=0;i<=m;++i){const P q=a+(e-a)*(double(i)/m);b.rod({q.x,-F-.5,q.z},{q.x+d.of(-.05,.05),1.25,q.z},.07,Bark);}for(double y:{.45,.85,1.15})b.rod(a+P{0,y+d.of(-.04,.04),0},e+P{0,y+d.of(-.04,.04),0},.045,Timber);};(void)n;side({-X,0,-Z},{-1.2,0,-Z});side({1.2,0,-Z},{X,0,-Z});side({X,0,-Z},{X,0,Z});side({X,0,Z},{-X,0,Z});side({-X,0,Z},{-X,0,-Z});b.box(-X*.5,X*.1,.05,.6,Z*.5,Z*.5+.6,Timber);}
    void fort(){const double t=H*.92;b.box(-X*1.12,X*1.12,-F-.6,1.6,-X*1.12,X*1.12,trim);const Sec a{0,0,X,X,X*.06},c{0,0,X*.86,X*.86,X*.05};b.loft(1.6,t,a,c,st);for(int i=1;i*7<t-3;++i){const double k=X*(1-.14*(i*7.)/t);b.box(-k-.09,k+.09,i*7.-.15,i*7.+.1,-k-.09,k+.09,trim);for(int s=0;s<4;++s)for(int e:{-1,1}){const double q=s*M_PI/2,o=e*k*.45;b.put(Box,{std::sin(q)*k+std::cos(q)*o,i*7.+2.6,std::cos(q)*k-std::sin(q)*o},{.16,.8,.1},Dark,q);}}
        const double k=X*.95;b.box(-k,k,t,t+.5,-k,k,trim);for(int s=0;s<4;++s){const double q=s*M_PI/2;const auto put_=[&](double x,double y,double hx,double hy,double hz,double z){b.put(Box,{x*std::cos(q)+z*std::sin(q),y,z*std::cos(q)-x*std::sin(q)},{hx,hy,hz},st,q);};put_(0,t+.95,k,.45,.2,k-.2);const int n=std::max(3,int(k/1.1));for(int i=0;i<n;++i)put_(-k+k*2*(i+.5)/n,t+1.85,k/n*.55,.48,.2,k-.2);for(int i=0;i<=n;++i)put_(-k+k*2*double(i)/n,t-.35,.2,.38,.35,k-.35);}
        b.arch(0,-X*1.12-.1,-.2,4.6,1.9,.5,1.1,1.3,Build::Round,trim);b.box(-1.1,1.1,-.6,3.6,-X*1.12-.05,-X*1.12+.1,Timber);b.box(-X*.25,X*.25,t+.5,t+3.4,-X*.25,X*.25,st);b.box(-X*.3,X*.3,t+3.4,t+3.7,-X*.3,X*.3,trim);b.rod({0,t+3.7,0},{0,t+9,0},.07,Dark);b.box(.05,2.4,t+7.4,t+8.8,-.02,.02,Cloth);}
    void crane(){for(int e:{-1,1})for(int s:{-1,1}){b.rod({e*X,-F-.5,s*Z},{e*X*.8,H*.45,s*Z*.6},.22,Rust);b.box(e*X-.5,e*X+.5,-F-.6,.5,s*Z-.7,s*Z+.7,Concrete);}b.box(-X*.95,X*.95,H*.45,H*.45+.6,-Z*.75,Z*.75,Rust);b.drum(0,0,H*.45+.6,H*.45+1.2,1.6,1.6,Dark);b.box(-1.8,1.8,H*.45+1.2,H*.45+4,-1.5,3.4,SheetOchre);b.box(-1.85,-.9,H*.45+2.3,H*.45+3.5,-1.6,-.2,Pane);const P a{0,H*.45+3,-1},e{0,H,-H*.75};for(int s:{-1,1}){b.rod(a+P{s*.7,0,0},e,.13,Rust);b.rod(a+P{s*.7,1.6,1},e,.09,Rust);for(int i=0;i<8;++i){const double k=i/8.,m=(i+1)/8.;b.rod(a+P{s*.7,0,0}+(e-a-P{s*.7,0,0})*k,a+P{s*.7,1.6,1}+(e-a-P{s*.7,1.6,1})*m,.05,Rust);}}b.rod({0,H*.45+4,2},{0,H*.8,1.6},.12,Rust);b.rod({0,H*.8,1.6},e,.04,Dark);b.rod(e,{e.x,H*.3,e.z},.03,Dark);b.put(Oval,{e.x,H*.3,e.z},{.3,.45,.2},Dark);}
    void turbine(){const Sec a{0,0,1.5,1.5,.6},c{0,0,.8,.8,.32};b.box(-3,3,-F-1,.3,-3,3,Concrete);b.loft(.3,H,a,c,White);b.box(-1.1,1.1,H-.9,H+1.1,-2,3.4,Hull);const P m{0,H+.1,-2.4};b.put(Oval,m,{1,1,1.3},White);for(int i=0;i<3;++i){const double q=2.094*i+(r.seed%7)*.3;const P o{std::cos(q),std::sin(q),0};const double L=X;Solid& s=b.put(Loft,m+o*(L/2+.6),{1.3,L/2,1.3},White);s.v=b.turn(o);s.w=b.turn(P{0,0,1});s.u=s.v.cross(s.w);const double k[8]={.62,.13,-.36,-.08,0,0,0,0};std::copy(k,k+8,s.s);}}
    bool make(){using F_=void(TownWork::*)();static const std::map<std::string,F_> all={{"temple",&TownWork::temple},{"gate",&TownWork::gate},{"headframe",&TownWork::headframe},{"sorting",&TownWork::sorting},{"heap",&TownWork::heap},{"track",&TownWork::track},{"wagons",&TownWork::wagons},{"observatory",&TownWork::observatory},{"dish",&TownWork::dish},{"mast",&TownWork::mast},{"market",&TownWork::market},{"silo",&TownWork::silo},{"barn",&TownWork::barn},{"windpump",&TownWork::windpump},{"well",&TownWork::well},{"plough",&TownWork::plough},{"cistern",&TownWork::cistern},{"pen",&TownWork::pen},{"fort",&TownWork::fort},{"crane",&TownWork::crane},{"turbine",&TownWork::turbine},{"stall",&TownWork::stall},{"tub",&TownWork::tub},{"bench",&TownWork::bench},{"bales",&TownWork::bales},{"wayshrine",&TownWork::wayshrine},{"trough",&TownWork::trough},{"cart",&TownWork::cart},{"crop",&TownWork::crop},{"beds",&TownWork::beds},{"floor",&TownWork::floor},{"litter",&TownWork::litter},{"buttress",&TownWork::buttress},{"spout",&TownWork::spout},{"cellar",&TownWork::cellar},{"wood",&TownWork::wood},{"washing",&TownWork::washing},{"shed",&TownWork::shed},{"fence",&TownWork::fence}};
        const auto i=all.find(r.kind);if(i==all.end())return false;(this->*i->second)();return true;}
};
inline std::vector<Copy> pieces(HouseKit& kit,const std::string& name,P at,double spin,double size,unsigned seed){
#ifdef TOWNS_HEART
    if(name=="heart"){                                                      // heart.hpp: one building per line of PERI_CIV_HEARTFILE
        static const auto all=[]{const char* f=std::getenv("PERI_CIV_HEARTFILE");if(!f){std::fprintf(stderr,"towns: PERI_CIV_HEARTFILE is not set\n");std::exit(9);}return town::heartOrders(f);}();static auto ready=town::heartEverybody(all);static std::map<unsigned,int> made;
        if(seed>=all.size()){std::fprintf(stderr,"towns: no heart line %u\n",seed);std::exit(9);}auto i=made.find(seed);if(i==made.end()){Part p;p.solid=std::move(ready[seed]);Part g_=glass::take<std::vector<Solid>,Part>(p.solid);i=made.emplace(seed,kit.lib.f.add(std::move(p))).first;if(!g_.solid.empty())glass::layer()[i->second]=kit.lib.f.add(std::move(g_));}
        Copy c;c.part=i->second;const double k=std::cos(spin),s=std::sin(spin);c.at=at;c.u={k,0,-s};c.v={0,1,0};c.w={s,0,k};c.sx=c.sy=c.sz=size;c.seed=seed;c.house=0x40000000u|(unsigned(std::lround(at.x*4))*7919u^unsigned(std::lround(at.z*4))*104729u)>>3<<1|1u;return {c};
    }
#endif
    if(name!="work"){
#ifdef TOWNS_STYLES
        return styles::pieces(kit,name,at,spin,size,seed);
#else
        return {};
#endif
    }
    static std::vector<TownWork::Row> rows;static std::map<unsigned,int> part;
    if(rows.empty()){const char* f=std::getenv("PERI_CIV_TOWNWORKS");std::ifstream in(f?f:"");if(!in){std::fprintf(stderr,"towns: PERI_CIV_TOWNWORKS is not set or cannot be opened\n");std::exit(9);}std::string l;while(std::getline(in,l)){if(l.empty()||l[0]=='#')continue;std::istringstream s(l);TownWork::Row r;if(!(s>>r.kind>>r.X>>r.Z>>r.H>>r.foot>>r.stone>>r.snow>>r.seed)){std::fprintf(stderr,"towns: bad row %s\n",l.c_str());std::exit(9);}rows.push_back(r);}}
    if(seed>=rows.size()){std::fprintf(stderr,"towns: no row %u\n",seed);std::exit(9);}
    auto i=part.find(seed);if(i==part.end()){TownWork w(rows[seed]);if(!w.make()){std::fprintf(stderr,"towns: no work is called %s\n",rows[seed].kind.c_str());std::exit(9);}i=part.emplace(seed,kit.lib.f.add(w.b.take())).first;}
    Copy c;c.part=i->second;const double k=std::cos(spin),s=std::sin(spin);c.at=at;c.u={k,0,-s};c.v={0,1,0};c.w={s,0,k};c.sx=c.sy=c.sz=size;c.seed=seed;c.house=0x40000000u|(unsigned(std::lround(at.x*4))*7919u^unsigned(std::lround(at.z*4))*104729u)>>3<<1|1u;return {c};
}
}
