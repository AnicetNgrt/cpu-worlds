#pragma once
// WORKS: the few enormous bodies of a monolith town. A town raises one because it had to: grain, water, a shaft, its dead, its age, its council.
// Row for the engine: `work 0 0 0 0 TYPE SEED VOLUME PARTS FALL SIDE`
//   TYPE 0 granary  1 reservoir  2 shaft-house  3 tomb  4 temple  5 seat;  PARTS: bit 1<<TYPE for each further use inside it
//   VOLUME: cubic metres of built stone;  FALL, SIDE: metres the land drops from front to back and from left to right (negative: it rises)
// Frame: front to -z, x 0 = middle, y = 0 the ground at the main gate. The land is never levelled: every body goes down to it on feet of its own.
#include "mono.hpp"
namespace civ::fresh {
struct WorkSize {
    double x0,x1,z0,z1,high;                                         // the ground it takes, ramp and terraces included; highest point
    double W,D,H,front,ramp,terrace,g,gate,gx;int hand,stone,patch;bool bridge;double step;  // main body; front: where it begins; ramp: width of the ramp; terrace: its depth, g: its height; gate: width of the cleft, gx its middle; step: depth taken by the terraces behind
    struct Meet {double x,z,wide;int kind;double dx,dz;};            // kind 0 gate, 1 foot of the ramp; dx, dz: the way one walks in
    std::vector<Meet> meet;double fall,side;
    double land(double x,double z)const{return -fall*std::clamp(z/std::max(1.,z1),0.,1.)-side*std::clamp((x-gx)/(x1-x0),-1.,1.);}
};
inline WorkSize workSize(int type,unsigned seed,double volume,int parts=0,double fall=0,double side=0){
    static const double shape[6][5]={{1,.62,.62,.78,1.32},{1,.85,.24,.90,.70},{.62,.70,1.25,.62,.72},{1,1,.72,.46,1.31},{1,.95,.62,.50,1.01},{1,.70,.55,.78,1.08}};      // width, depth, height; how much of that block the outline fills; the stone in it against that, measured with worktest
    type=std::clamp(type,0,5);Dice d(seed*31ull+unsigned(type)*7+5);const double* q=shape[type];const double a=d.of(.92,1.10),c=d.of(.92,1.08),w=q[0]*a,p=q[1]*c,h=q[2]/(a*c);
    const double k=std::cbrt(std::max(3000.,volume)/(q[3]*q[4]*w*p*h));WorkSize s{};s.W=w*k;s.D=p*k;s.H=h*k;{static const int mix[6][3]={{Concrete,Concrete,Cast},{Quarry,Concrete,Cast},{Tuff,Tuff,Bone},{Granite,Concrete,Cast},{Cast,Cast,Concrete},{Tuff,Bone,Tuff}};Dice k_(seed*977u+unsigned(type)+3);const int* m=mix[int(k_.of(0,5.999))];s.stone=m[0];s.patch=m[2];}s.fall=fall;s.side=side;s.hand=std::abs(side)>1?(side>0?-1:1):d.odds(.5)?1:-1;
    s.gate=type==2?.17*s.W:type==5?std::clamp(.13*s.W,3.6,16.):std::clamp(.075*s.W,3.2,13.);s.gx=type==2||type==4||type==5?0:-s.hand*s.W*d.of(.03,.10);s.ramp=std::clamp(.06*s.W,3.6,12.);s.terrace=std::clamp(.10*s.W,5.,22.);
    const double way=s.W/2-s.gate/2-4-std::abs(s.gx);s.g=std::clamp(way/7.5,2.2,14.);s.bridge=s.g>=5;s.front=s.ramp+s.terrace;
    s.step=fall>1.5?std::ceil(fall/3.6)*2.4:0;const bool wing=parts&3&~(1<<type);const double more=wing?.16*s.W:0;      // silos or a cistern at the side away from the ramp
    const double lap=std::max(s.step/2.4*.4,type==5?.015*s.H:0.);s.x0=-s.W/2-(s.hand>0?more:2.2)-lap;s.x1=s.W/2+(s.hand<0?more:2.2)+lap;s.z0=0;s.z1=s.front+s.D+s.step;s.high=(type==1?1.1:0)+s.H*(parts&~(1<<type)&4?1.34:parts&~(1<<type)&16?1.17:1);
    s.meet.push_back({s.gx,0,s.gate,0,0,1});s.meet.push_back({s.hand*(s.W/2),s.ramp/2,s.ramp,1,double(-s.hand),0});return s;
}
struct GreatWork:Mono {
    using Mono::Mono;
    WorkSize s;double lift=6;
    struct R {double x0,x1,z0,z1,a=0,b=0,c=0,e=0;};                  // a rectangle at y = 0 and how far each side (left, right, front, back) leans in per metre; a side that leans is an outer one
    static Sec sec(const R& r,double y){const double x0=r.x0+r.a*y,x1=r.x1-r.b*y,z0=r.z0+r.c*y,z1=r.z1-r.e*y;return {(x0+x1)/2,(z0+z1)/2,std::max(.05,(x1-x0)/2),std::max(.05,(z1-z0)/2)};}
    double low(const R& r)const{return std::min({0.,s.land(r.x0,r.z0),s.land(r.x1,r.z0),s.land(r.x0,r.z1),s.land(r.x1,r.z1)})-2.5;}
    // A body cast in lifts of one height, all round at the same level; between two lifts an open joint as wide as a hand is long.
    void mass(R r,double y0,double y1,int m){
        const double gap=std::clamp(lift*.022,.10,.22),in=gap*.8;R q=r;if(r.a!=0)q.x0+=in;if(r.b!=0)q.x1-=in;if(r.c!=0)q.z0+=in;if(r.e!=0)q.z1-=in;
        sheds(r,y1,std::min(y1-y0,2.2*lift));for(double q:joint)if(q>y0+.3*lift&&q<y1-.3*lift)sheds(r,q-gap,std::min(q-y0,1.2*lift));
        for(double y=y0;y<y1-.01;){double n=y1;for(double q:joint)if(q>y+.3*lift&&q<y1-.3*lift&&!own_.odds(.14)){n=q;break;}const double t=n<y1?n-gap:y1;b.loft(y,t,sec(r,y),sec(r,t),own_.odds(.10)&&y>0?patchM:m);if(n<y1)b.loft(t-.01,n+.01,sec(q,t),sec(q,n),m);y=n;}
    }
    // Where water leaves the stone: every ledge, open joint and spout says so itself while the body is built. side 0 left 1 right 2 front 3 back; at: the face at that height; a..c along it; down: how far it can run.
    struct Run {int side;double at,a,c,top,down;bool spout;};std::vector<Run> runs;
    void sheds(const R& r,double y,double down){const Sec q=sec(r,y);if(down<1.2||y<1)return;const auto put=[&](int side,double lean,double at,double a,double c){if(lean!=0&&std::abs(lean)<.2&&c-a>1)runs.push_back({side,at,a,c,y,down,false});};put(0,r.a,q.x-q.hx,q.z-q.hz,q.z+q.hz);put(1,r.b,q.x+q.hx,q.z-q.hz,q.z+q.hz);put(2,r.c,q.z-q.hz,q.x-q.hx,q.x+q.hx);put(3,r.e,q.z+q.hz,q.x-q.hx,q.x+q.hx);}
    // Stones that lie ON a face and follow its lean: u0..u1 along it, y0..y1 up, `out` metres proud of it.
    void stoneOn(const R& r,int side,double u0,double u1,double y0,double y1,double out,int m){const double o=side%2?1:-1;const auto at=[&](double y){const Sec q=sec(r,y);const double f=side==0?q.x-q.hx:side==1?q.x+q.hx:side==2?q.z-q.hz:q.z+q.hz,c=f+o*(out-.35)/2,h=(out+.35)/2;Sec t=q;t.x=side<2?c:(u0+u1)/2;t.hx=side<2?h:(u1-u0)/2;t.z=side<2?(u0+u1)/2:c;t.hz=side<2?(u1-u0)/2:h;return t;};b.loft(y0,y1,at(y0),at(y1),m);}
    // The foot in rough courses, the highest one broken; and where the face was mended: a few blocks side by side in another stone. Its own dice: the body stays as it is.
    void dress(const R& r,double y1,bool foot,unsigned k){Dice d(k*389u+61u);d.of(0,1);const double big=std::clamp(s.W/90,1.,2.6),h=.56*big;const double F0=s.front+.62*s.D;
        for(int side=0;side<4;++side){const double lean=side==0?r.a:side==1?r.b:side==2?r.c:r.e;if(lean==0)continue;const bool zs=side<2;const double a0=zs?r.z0:r.x0,a1=zs?r.z1:r.x1,o=side%2?1:-1;
            if(foot&&side!=2)for(int c=0;c<4;++c)for(double u=a0+.1;u<a1-.4;){const double l=std::min(d.of(1.0,2.5)*big,a1-.1-u),m=u+l/2;u+=l;if(l<.3||(c==2&&d.odds(.22))||(c==3&&d.odds(.68)))continue;const double g=s.land(zs?(side?r.x1:r.x0):m,zs?m:r.z1),y=g+h*(c-1);const bool ladder=zs&&(side==1)==(s.hand>0)&&std::abs(m-F0)<2.2+l/2;if(ladder)continue;stoneOn(r,side,m-l/2+.008,m+l/2-.008,c?y:y-1.2,y+h-.014,(.34-.085*c)*std::min(big,1.6)+d.of(-.025,.025),d.odds(.84)?footM:patchM);}
            const double low_=side==2?s.g+1.2:4*h,area=(a1-a0)*std::max(0.,y1-low_);const int n=std::clamp(int(area/(55*big*big)),y1-low_>3?2:0,46);for(int i=0;i<n;++i){const int across=1+int(d.of(0,3.999)),tall=1+int(d.of(0,2.3));double y=low_+(y1-low_)*std::pow(d.of(0,1),1.35);const double w=d.of(1.0,1.7)*big,sh=std::abs(lean)*y+.6,u=d.of(a0+sh,std::max(a0+sh+.1,a1-sh-across*w));if(u+across*w>a1-sh)continue;
                bool ok=y+tall*h<y1-.2;for(double q:joint)ok&=q<y-.02||q-std::clamp(lift*.022,.10,.22)>y+tall*h+.02;if(side==2&&y<gh+.5&&u<s.gx+s.gate/2+1.5&&u+across*w>s.gx-s.gate/2-1.5)ok=false;if(side==2)for(const auto& q:holes)ok&=y>q[3]+.3||y+tall*h<q[2]-.3||u>q[1]+.4||u+across*w<q[0]-.4;if(zs&&(side==1)==(s.hand>0)&&u<F0+2.4&&u+across*w>F0-8.6)ok=false;if(!ok)continue;
                const int m=d.odds(.72)?patchM:footM;for(int j=0;j<tall;++j)for(int c=0;c<across;++c){if(d.odds(.2))continue;const double off=j%2?.5*w:0;const double p=u+c*w+off*(across>1?1:0);if(p+w>a1-sh)continue;stoneOn(r,side,p+.01,p+w-.01,y+j*h+.01,y+(j+1)*h-.012,d.of(.012,.045),m);}}}}
    std::vector<std::array<double,4>> holes;                         // openings in the front of the hall: x0 x1 y0 y1
    // A room for the one who keeps watch, built against a wall: door, window without glass, table and bench, one lamp hanging in it. Frame: the wall behind is z = 0, the door looks to -z.
    void lodge(P at,double yaw){if(lit<=0)return lodge_(at,yaw);lodge_(at,yaw);In a(b,at,yaw);hang.push_back({out({.1,2.16,-1.5}),.63});}
    void lodge_(P at,double yaw){In a(b,at,yaw);const double w=2.1,p=3.0;const int m=patchM;b.box(-w,w,-.4,2.76,-.28,.5,m);for(int e:{-1,1})b.box(e<0?-w:w-.28,e<0?-w+.28:w,-.4,2.75,-p,-.27,m);const double z0=-p,z1=-p+.28;b.box(-w+.27,-1.42,-.4,2.75,z0+.004,z1,m);b.box(-.48,.42,-.4,2.75,z0+.004,z1,m);b.box(1.36,w-.27,-.4,2.75,z0+.004,z1,m);b.box(-1.43,-.47,2.12,2.75,z0+.008,z1,m);b.box(.41,1.37,-.4,1.0,z0+.008,z1,m);b.box(.41,1.37,2.05,2.75,z0+.008,z1,m);b.box(.34,1.44,.98,1.06,z0-.09,z1+.02,upM);
        b.box(-w-.22,w+.22,2.74,3.0,-p-.34,.5,upM);b.box(-w+.1,w-.1,-.3,.025,-p+.02,-.1,Pave);b.box(.45,1.55,.70,.76,-1.35,-.62,Timber);for(int e:{-1,1})b.box(1.0+e*.46-.04,1.0+e*.46+.04,.02,.71,-1.28,-.7,Timber);b.box(.5,1.5,.40,.46,-1.98,-1.66,Timber);for(int e:{-1,1})b.box(1.0+e*.4-.04,1.0+e*.4+.04,.02,.41,-1.94,-1.7,Timber);b.box(-1.7,-1.0,.02,.5,-.95,-.32,Bark);}
    std::vector<double> joint;                                       // where one day's casting ended: uneven heights, level all round
    void pour(double H){joint.clear();for(double y=0;y<H*1.2;){y+=lift*own_.of(.70,1.34);joint.push_back(y);}}
    double line(double y)const{double q=joint.front();for(double v:joint)if(std::abs(v-y)<std::abs(q-y))q=v;return q;}
    // Things of human size. Frame: the wall is z = 0 at the sill and leans back by c per metre, outside is -z.
    void doorIn(double c,int m){b.box(-.68,.68,-.03,2.32,-.11,.35+2.4*c,m);b.box(-.48,.48,0,2.1,-.135,.3+2.4*c,Timber);b.rod({.36,1.02,-.16},{.36,1.02,-.1},.022,Bronze);}
    void perch(P at,double yaw,double c,double down,bool lamp){In a(b,at,yaw);b.box(-1.55,1.55,-.2,0,-1.3,.5,upM);for(int e:{-1,1})b.box(e*1.05-.13,e*1.05+.13,-.75,-.19,-.75,.4,upM);doorIn(c,patchM);
        for(int e:{-1,1}){for(double z:{-1.22,-.12})b.rod({e*1.47,-.05,z},{e*1.47,1.06,z},.021,Dark);for(double y:{.55,1.05})b.rod({e*1.47,y,-1.22},{e*1.47,y,-.0},.018,Dark);}for(double y:{.55,1.05})b.rod({down>0?-.75:-1.47,y,-1.22},{1.47,y,-1.22},.018,Dark);if(down>0)b.rod({-.75,-.05,-1.22},{-.75,1.06,-1.22},.021,Dark);
        if(down>0){const auto at_=[&](double y){return -1.42-(c*down-.47)*(1.1-y)/(down+1.1);};for(double x:{-1.36,-.86})b.rod({x,-down,at_(-down)},{x,1.1,at_(1.1)},.024,Dark);const int n=int(down/.3);for(int i=1;i<n;++i){const double y=-down+.3*i;b.rod({-1.36,y,at_(y)},{-.86,y,at_(y)},.014,Dark);}b.rod({-1.11,-down*.5,at_(-down*.5)},{-1.11,-down*.5,.3-c*down*.5},.02,Dark);}
        if(lamp&&lit>0){b.rod({.95,2.42,.1+2.4*c},{.95,2.42,-.42},.018,Dark);hood({.95,2.24,-.42},.06);}}
    void hoist(P at,double yaw,double reach,double drop){In a(b,at,yaw);b.box(-.13,.13,0,.28,-reach,1.6,Timber);b.box(-.09,.09,.28,.95,.9,1.1,Timber);const double z=-reach+.35;b.rod({-.09,-.2,z},{.09,-.2,z},.2,Bronze);b.rod({0,-.1,z-.2},{0,-drop+1.0,z-.2},.022,Dark);b.rod({0,-.1,z+.2},{0,-drop+.2,z+.2},.022,Dark);b.box(-.55,.55,-drop,-drop+.75,z-.75,z+.3,Timber);b.box(-.57,.57,-drop+.3,-drop+.38,z-.77,z+.32,Dark);}      // beam, wheel, a rope down each side, a crate on one
    void climb(double lean,double top){                              // the way of those who look after it: doors one above the other on the side of the ramp, a ladder to each
        const double q=s.hand,z0=s.front+.62*s.D,g=s.land(q*s.W/2,z0);const int n=std::clamp(int((top-g)/8.2),1,5);const double h=std::min(8.2,(top-g)/n);for(int i=1;i<=n;++i){const double y=g+h*i,x=q*(s.W/2-lean*std::max(0.,y));perch({x,y,z0},q<0?M_PI/2:-M_PI/2,lean,i==1?h+1.6:h,i==1||i==n);}
        const double y=std::min(top,g+h*n)+4.2;hoist({q*(s.W/2-lean*y),y,z0-6.5},q<0?M_PI/2:-M_PI/2,2.6,std::min(y-g-1.2,y*.8));}
    void spouts(double xa,double xb,double y,double z){const int n=std::clamp(int((xb-xa)/11),2,9);for(int i=0;i<n;++i){const double x=xa+(xb-xa)*(i+own_.of(.3,.7))/n;b.box(x-.2,x+.2,y,y+.16,z-.95,z+.7,patchM);runs.push_back({2,z,x-.17,x+.17,y,std::min(14.,y*.6),true});for(int e:{-1,1})b.box(x+e*.2-.07,x+e*.2+.07,y+.02,y+.34,z-.95,z+.7,patchM);}}
    // A top line a..c with a solid body `deep` metres under it: ramps and their walls.
    void slope(P a,P c,double half,double deep,int m){const P u=(c-a).unit(),v=P{0,0,0}+P{-u.x*u.y,1-u.y*u.y,-u.z*u.y}.unit();Solid& q=b.put(Box,(a+c)*.5-v*(deep/2),{(c-a).size()/2,deep/2,half},m);q.u=b.turn(u);q.v=b.turn(v);q.w=q.u.cross(q.v);}
    void post(double x,double z,double y,double px,double pz){       // a lamp on a post, its arm towards px, pz
        b.box(x-.22,x+.22,y-.5,y+.35,z-.22,z+.22,footM);b.rod({x,y+.3,z},{x,y+3.7,z},.055,Dark);const P e{x+px*.75,y+3.62,z+pz*.75};b.rod({x,y+3.62,z},e,.035,Dark);b.rod(e,e-P{0,.16,0},.02,Dark);if(lit>0)hood(e-P{0,.26,0},.075);
    }
    void bench(double x,double z,double y,double half,bool along){b.box(x-(along?half:.24),x+(along?half:.24),y-.1,y+.44,z-(along?.24:half),z+(along?.24:half),upM);}
    // The body with its cleft and the hall behind it: nothing is painted on, one can walk in. r at y = 0; up to y1.
    double slotEnd=0;double hx0=0,hx1=0,hz0=0,hz1=0,gh=0;
    void dress_at(const R& r,double y0,double y1,unsigned k){Dice d(k*389u+61u);d.of(0,1);const double big=std::clamp(s.W/90,1.,2.6),h=.56*big;for(int side=0;side<4;++side){const bool zs=side<2;const double lean=zs?r.a:r.c,sh=lean*y1+.7,a0=(zs?r.z0:r.x0)+sh,a1=(zs?r.z1:r.x1)-sh;const int n=std::clamp(int((a1-a0)*(y1-y0)/(60*big*big)),1,18);for(int i=0;i<n;++i){const int across=1+int(d.of(0,3.999));const double w=d.of(1.,1.7)*big,y=y0+1.1+d.of(0,1)*std::max(0.,y1-y0-2.2-h),u=d.of(a0,a1);bool ok=u+across*w<a1&&y+h<y1-.9;for(double q:joint)ok&=q<y-.02||q-std::clamp(lift*.022,.10,.22)>y+h+.02;if(side==2&&u<.10*s.W+3&&u+across*w>-.10*s.W-3)ok=false;if(!ok)continue;for(int c=0;c<across;++c)if(!d.odds(.2))stoneOn(r,side,u+c*w+.01,u+(c+1)*w-.01,y,y+h,d.of(.012,.045),d.odds(.72)?patchM:footM);}}}
    struct Slot {double x0=0,x1=0,z0=0,z1=0;};                       // open to the sky: daylight for the hall
    void hallBody(const R& r,double y1,double high,double hw,double hd,int m,int light=0){
        gh=high;const double gx=s.gx,g=s.gate/2,t=std::max(3.5,r.c*gh+2.4);hx0=gx-hw/2;hx1=gx+hw/2;hz0=r.z0+t;hz1=hz0+hd;const double f=low(r);
        // the front of the hall: beside the way in tall openings right through the wall, so that the sky lights the floor
        const auto wall_=[&](double x0,double x1,double la,double lb){const double i0=std::max(x0,hx0+.5),i1=std::min(x1,hx1-.5),wd=i1-i0,ys=std::max(s.g+1.7,gh*.40),yt=gh-.8;if(light==4||wd<3.2||yt-ys<1.8){mass({x0,x1,r.z0,hz0,la,lb,r.c,0},f,gh,m);return;}
            const int k=std::clamp(int(wd/4.2),1,3);const double w=std::clamp(wd/k*.36,.8,2.2);mass({x0,x1,r.z0,hz0,la,lb,r.c,0},f,ys,m);double x=x0;for(int i=0;i<k;++i){const double c=i0+wd*(i+.5)/k;mass({x,c-w/2,r.z0,hz0,i?0:la,0,r.c,0},ys,yt,m);holes.push_back({c-w/2,c+w/2,ys,yt});x=c+w/2;}mass({x,x1,r.z0,hz0,0,lb,r.c,0},ys,yt,m);mass({x0,x1,r.z0,hz0,la,lb,r.c,0},yt,gh,m);};
        wall_(r.x0,gx-g,r.a,0);wall_(gx+g,r.x1,0,r.b);
        mass({r.x0,hx0,hz0,hz1,r.a,0,0,0},f,gh,m);mass({hx1,r.x1,hz0,hz1,0,r.b,0,0},f,gh,m);{const double hs=std::max(5.2,gh*.5);const bool high_=light>=3&&gh-hs>1.4;mass({r.x0,r.x1,hz1,r.z1,r.a,r.b,0,r.e},f,high_?hs:gh,m);if(high_){const double w=std::clamp(.085*hw,.8,2.4);double x=r.x0;for(int i=0;i<4;++i){const double c=gx+(i-1)*hw*.29,e=i<3?c-w:r.x1;mass({x,e,hz1,r.z1,i?0:r.a,i<3?0:r.b,0,r.e},hs,gh,m);x=c+w;}}}Slot q;if(light==1)q={gx-hw*.32,gx+hw*.32,std::max(hz0+.6,hz1-4.2),hz1-.4};if(light==2){const double e=-s.hand,a=gx+e*std::clamp(.10*s.W,4.,16.)*.62,c=gx+e*(hw/2-.6);q={std::min(a,c),std::max(a,c),std::max(hz0+.3,r.z0+r.c*y1+2.2),slotEnd-.9};}
        if(q.x1-q.x0>.8&&q.z1-q.z0>.8){mass({r.x0,q.x0,r.z0,r.z1,r.a,0,r.c,r.e},gh,y1,m);mass({q.x1,r.x1,r.z0,r.z1,0,r.b,r.c,r.e},gh,y1,m);mass({q.x0,q.x1,r.z0,q.z0,0,0,r.c,0},gh,y1,m);mass({q.x0,q.x1,q.z1,r.z1,0,0,0,r.e},gh,y1,m);
            for(int e:{0,1}){b.box(q.x0-.42,q.x1+.42,y1-.1,y1+1.0,e?q.z1:q.z0-.42,e?q.z1+.42:q.z0,upM);b.box(e?q.x1:q.x0-.42,e?q.x1+.42:q.x0,y1-.1,y1+.99,q.z0-.01,q.z1+.01,upM);}}
        else mass(r,gh,y1,m);
        b.box(hx0-.05,hx1+.05,-1.2,.015,hz0-.3,hz1+.05,Pave);b.box(gx-g+.01,gx+g-.01,-1.2,.03,r.z0-.4,hz0-.29,Granite);      // floor, and one long sill worn by everybody
        const int n=std::clamp(int(hd/9),1,4);for(int i=0;i<n;++i)for(int e:{-1,1})hang.push_back({{gx+e*hw*.27,4.2,hz0+hd*(i+.5)/n},gh-4.2+.05});
        for(int e:{-1,1})bench(gx+e*(hw/2-.5),(hz0+hz1)/2,.015,std::min(hd*.35,7.),false);
    }
    void inside(int type){                                           // what the hall is for stands at its end
        const double x=s.gx,z=hz1,w=hx1-hx0;const auto block=[&](double c,double half,double y,double deep,int m){b.box(c-half,c+half,-.1,y,z-deep,z+.05,m);};
        if(type==0){const int n=std::clamp(int(w/3.2),2,6);for(int i=0;i<n;++i){const double c=hx0+w*(i+.5)/n;b.loft(1.5,4.6,{c,z-.55,.35,.6},{c,z-.8,1.05,.9},footM);b.box(c-.9,c+.9,-.1,.55,z-1.9,z-.2,upM);b.box(c-.75,c+.75,.4,.57,z-1.75,z-.35,Saffron);b.rod({c-.5,1.62,z-1.2},{c+.5,1.62,z-1.2},.05,Bronze);}}      // chutes over open bins
        else if(type==1){b.box(x-w*.36,x+w*.36,-.1,.62,z-4.6,z+.05,footM);b.box(x-w*.36+.35,x+w*.36-.35,.5,.625,z-4.25,z-.3,Dark);b.box(x-w*.36+.35,x+w*.36-.35,.52,.632,z-4.25,z-.3,Pane);for(int i=0;i<3;++i)b.rod({x+(i-1)*w*.2,1.5,z+.1},{x+(i-1)*w*.2,1.5,z-.7},.11,Bronze);}      // a basin and three spouts
        else if(type==3){block(x,2.2,.5,6,footM);b.loft(.45,1.7,{x,z-2.6,1.15,2.2},{x,z-2.6,.95,2.0},upM);}
        else if(type==4){for(int i=0;i<4;++i)b.box(x-w*.34+.5*i,x+w*.34-.5*i,-.1+.0*i,.17*(i+1),z-5+.45*i,z+.05,footM);b.box(x-1.3,x+1.3,.6,1.75,z-2.6,z-1.4,Granite);}
        else if(type==5){for(int i=0;i<4;++i)b.box(hx0-.05,hx1+.05,-.1,.42*(i+1),z-1.05*(4-i),z+.05,i%2?upM:footM);}      // rows to sit on, facing the light
    }
    void ramp(){                                                     // along the front up to the terrace, wide enough for a cart and people beside it
        const int h=s.hand;const double xa=h*s.W/2,xb=s.gx+h*(s.gate/2+3.2),w=s.ramp/2,y0=s.land(xa,w);const P a{xa,y0+.02,w},c{xb,s.g,w};slope(a,c,w-.02,s.g+3,footM);
        const double foot=low({-s.W/2,s.W/2,0,s.front});b.box(std::min(xb,xb-h*3.2),std::max(xb,xb-h*3.2),foot,s.g,0,s.ramp+.05,footM);
        slope(a+P{0,1.0,-w+.22},c+P{0,1.0,-w+.22},.2,1.4,upM);b.box(std::min(xb,xb-h*3.2),std::max(xb,xb-h*3.2),s.g-.3,s.g+1.0,.02,.42,upM);b.box(std::min(xb-h*2.8,xb-h*3.2),std::max(xb-h*2.8,xb-h*3.2),s.g-.3,s.g+1.,.41,s.ramp+.4,upM);
        const double x1=(xa+xb)/2;post(x1,s.ramp-.4,(y0+s.g)/2,0,-1);
    }
    double under=0;                                                  // the seat: terrace and forecourt run on into the shade of the head, up to its wall
    void court(double x0,double x1){                                 // small works: on the other side of the gate the ground itself is the place to meet, paved, with a low wall to sit on
        const double z0=.6,z1=s.front+.3+under;mass({x0,x1,z0,z1,.04,.04,.04,0},low({x0,x1,z0,z1}),-.02,footM);b.box(x0+.25,x1-.25,-.4,.02,z0+.25,z1,Pave);const double o=s.hand>0?x0:x1,q=s.hand;b.box(std::min(o+q*.3,o+q*.85),std::max(o+q*.3,o+q*.85),-.1,.46,z0+.3,z1-1.6,upM);
        const int n=std::clamp(int((x1-x0)/9),1,5);for(int i=0;i<n;++i){const double x=x0+(x1-x0)*(i+.5)/n;bench(x,z0+.65,.02,std::min(2.4,(x1-x0)/n*.36),true);if(i%2==0)post(x+(x1-x0)/n*.45,z0+.8,.02,0,1);}
    }
    void terraces(){                                                 // the terrace before the body, cut by the way in, bridged above it; and the steps behind that carry the fall of the land
        const double g=s.gate/2+.9,z0=s.ramp,z1=s.front+.4+under;{const R r{s.gx-g-.06,s.gx+g+.06,-.12,s.front+under+.35};b.box(r.x0,r.x1,low(r),-.03,r.z0,r.z1,footM);b.box(r.x0+.2,r.x1-.2,-.3,.021,r.z0+.01,r.z1,Pave);}      // the way in has a floor of its own from the paved way to the sill
        {const double o=s.hand*s.W/2,y=std::max(s.land(o,z0),s.land(o,s.front));if(y>s.g-.6)b.box(std::min(o,o-s.hand*.55),std::max(o,o-s.hand*.55),s.g-.8,std::max(s.g+1.02,y+1.2),z0+.15,s.front+.6,upM);}      // where the hill stands higher than the terrace a wall holds it back
        for(int e:{-1,1}){const double in=s.gx+e*g,out=e*s.W/2;
            if(e!=s.hand&&!s.bridge){court(std::min(in,out),std::max(in,out));continue;}R r{std::min(in,out),std::max(in,out),z0,z1,e<0?.05:0,e<0?0:.05,.05,0};mass(r,low(r),s.g,footM);b.box(r.x0+.7,r.x1-.7,s.g-.3,s.g+.018,z0+.7,s.front+.3+under,Pave);
            const double lo=std::min(in,out),hi=std::max(in,out);const bool stairs=e==s.hand;const double open0=s.gx+s.hand*(s.gate/2+.0),open1=s.gx+s.hand*(s.gate/2+3.2);      // where the ramp arrives there is no wall
            const auto wall=[&](double p,double q){if(q-p>.3)b.box(p,q,s.g-.2,s.g+1.02,z0+.05*s.g+.02,z0+.05*s.g+.40,upM);};if(stairs){const double p=std::min(open0,open1),q=std::max(open0,open1);wall(lo+.4,p);wall(std::max(q,lo),hi-.4);}else wall(lo+.4,hi-.4);
            const int n=std::clamp(int((hi-lo)/14),1,5);for(int i=0;i<n;++i){const double x=lo+(hi-lo)*(i+.5)/n;bench(x,z1-1.2,s.g,1.6,true);if(i%2==0)post(x+2.4,z0+1.1,s.g,0,1);}}
        if(s.bridge)b.box(s.gx-g-.05,s.gx+g+.05,s.g-.9,s.g-.006,z1-4.2,z1-.6,upM);if(s.bridge)for(int k:{0,1}){const double z=k?z1-.95:z1-4.2;b.box(s.gx-g-.05,s.gx+g+.05,s.g-.05,s.g+1.0,z,z+.35,upM);}
        if(s.step>0){const int n=int(std::lround(s.step/2.4));for(int i=0;i<n;++i){const double z=s.front+s.D+2.4*(i+1),y=-3.6*i-.3;R r{-s.W/2-.4*i,s.W/2+.4*i,s.front+s.D-1.5,z,.04,.04,0,.08};mass(r,low(r),y,footM);}}
    }
    void piers(double x,double z,double half,double y0,double y1,double leg,double deep,int m){      // two legs and a beam, the sky between them
        for(int e:{-1,1})b.loft(y0,y1-(y1-y0)*.24,{x+e*(half-leg),z,leg*1.12,deep*1.1},{x+e*(half-leg),z,leg,deep},m);b.box(x-half*1.08,x+half*1.08,y1-(y1-y0)*.24-.02,y1,z-deep*1.06,z+deep*1.06,m);
    }
    void wheels(double x,double z,double half,double y0,double y1,int m){      // two blades that lean on each other over the shaft, and the wheel that carries the rope
        const double t=half*.30;for(int e:{-1,1})b.loft(y0,y1,{x+e*(half-t),z,t,half*.75},{x+e*(half*.42),z,t*.7,half*.45},m);const double y=y0+(y1-y0)*.68,r=(y1-y0)*.17,w=half*.10;b.rod({x-half*.7,y,z},{x+half*.7,y,z},r*.10,Dark);for(int e:{-1,1})b.rod({x+e*w-.12,y,z},{x+e*w+.12,y,z},r,Rust);b.rod({x-w,y,z},{x+w,y,z},r*.86,Dark);for(int e:{-1,1})b.rod({x+e*w*.3,y,z-r*.86},{x+e*w*.3,y0-1,z-r*.86},.035,Dark);
    }
    void silos(double x,double z,double r,int n,double dz,double y1){for(int i=0;i<n;++i){const double q=z+dz*i,f=low({x-r,x+r,q-r,q+r}),t=y1*(i%2?.93:1);for(double y=f;y<t-.1;){double e=t;for(double q:joint)if(q>y+.3*lift&&q<t-.3*lift){e=q;break;}const double k=e<t?e-.14:t;b.drum(x,q,y,k,r,r,footM);if(e<t)b.drum(x,q,k-.01,e+.01,r-.12,r-.12,footM);y=e;}b.drum(x,q,t-.05,t+.5,r*1.03,r*1.03,upM);b.drum(x,q,t+.45,t+1.3,.7,.7,Dark);}}
    void work(int type,unsigned seed,double volume,int parts,double fall,double side){
        static const char* const names[6]={"granary","reservoir","shaft-house","tomb","temple","seat"};type=std::clamp(type,0,5);layout=names[type];plot={40,40,0,0,1,0};s=workSize(type,seed,volume,parts,fall,side);parts&=~(1<<type);
        own_=Dice(seed*977u+unsigned(type)+3);own_.of(0,1);footM=upM=shellM=s.stone;patchM=s.patch;
        const double W=s.W,D=s.D,H=s.H,F=s.front,hx=W/2;lift=std::clamp(H/9,3.2,9.);pour(H);const auto snap=[&](double y){return line(y);};
        under=type==5?.13*D:0;terraces();ramp();
        if(type==0){                                                 // a row of silos behind a wall of piers, under one heavy head with an open gallery
            const double top=snap(.80*H),gal=std::clamp(.07*H,2.6,6.);const R r{-hx,hx,F,F+D,.03,.03,.03,.03};hallBody(r,top,snap(.34*H),std::min(.42*W,30.),std::min(.45*D,34.),footM,4);dress(r,top,true,seed);
            const int n=std::clamp(int(W/(.15*W+2)+W/60),4,14);const double p=W/n;for(int i=0;i<n;++i){const double x=-hx+p*(i+.5);if(std::abs(x-s.gx)<p*.5+s.gate*.5)continue;silos(x,F+.03*top+.1,p*.46,1,0,top-.2);}
            const double o=.025*W;const int k=std::clamp(int(W/5.5),6,20);R u{-hx+.03*top-o,hx-.03*top+o,F+.03*top-p*.46-o,F+D-.03*top+o};for(int i=0;i<=k;++i)for(int e:{0,1}){const double x=u.x0+1+(u.x1-u.x0-2)*i/k,z=e?u.z1-1:u.z0+1;b.loft(top-.02,top+gal+.02,{x,z,.55,.8},{x,z,.42,.62},upM);}
            b.box(u.x0,u.x1,top-.9,top-.01,u.z0,u.z1,upM);b.box(u.x0+.02,u.x1-.02,top-.05,top+1.0,u.z0+.02,u.z0+.36,upM);if(gal>2.9)for(int i=0;i<5;++i)hang.push_back({{u.x0+(u.x1-u.x0)*(i+.5)/5,top+2.15,u.z0+3.2},gal-2.15+.05});R c{u.x0+4,u.x1-4,u.z0+6,u.z1-4};mass(c,top-.05,top+gal+.02,footM);{const R q{u.x0,u.x1,u.z0,u.z1,.02,.02,.04,.02};mass(q,top+gal,H,upM);}if(gal>3.3){lodge({-s.hand*.22*W,top,u.z0+6.05},0);if(W>70)lodge({s.hand*.27*W,top,u.z0+6.05},0);}
        }else if(type==1){                                           // a wall round deep water; leaning piers hold it
            const double t=std::max(8.,.17*W),gx=s.gx;const R r{-hx,hx,F,F+t,.10,.10,.14,.0};const double top=H;hallBody(r,top,snap(.55*H),std::min(.5*W,26.),std::max(3.,t-std::max(3.5,.14*snap(.55*H)+2.4)-2.5),footM,1);const double f=low({-hx,hx,F,F+D});
            mass({-hx,-hx+t,F+t,F+D-t,.10,0,0,0},f,top,footM);mass({hx-t,hx,F+t,F+D-t,0,.10,0,0},f,top,footM);mass({-hx,hx,F+D-t,F+D,.10,.10,0,.10},f,top,footM);
            b.box(-hx+t-.05,hx-t+.05,f,top-3.2,F+t-.05,F+D-t+.05,Dark);b.box(-hx+t-.04,hx-t+.04,top-3.3,top-3.17,F+t-.04,F+D-t+.04,Pane);for(int i=0;i<5;++i)b.box(-hx+t-.05,hx-t+.05,top-4.6,top-.55*(i+1),F+D-t-.05-.9*(i+1),F+D-t-.0-.9*i,upM);      // the water, and steps down into it
            const int n=std::clamp(int(W/9),5,14);for(int i=0;i<=n;++i){const double x=-hx+3+(W-6)*i/n;if(std::abs(x-gx)<s.gate/2+3)continue;const double y=top*(i%2?.82:.94),z=F;b.loft(low({x-2,x+2,z-4,z}),y,{x,z-1.2,1.5,3.2},{x,z+.14*y-.2,1.0,1.2},upM);}
            b.box(-hx+.10*top+.2,hx-.10*top-.2,top-.05,top+1.02,F+.14*top+.1,F+.14*top+.6,upM);dress({-hx,hx,F,F+D,.10,.10,.14,.10},top,true,seed);for(double q:{-.36,-.12,.12,.36})post(q*W,F+.14*top+.86,top,0,-1);if(t-.14*top>5.4)lodge({s.hand*.24*W,top,F+.14*top+4.9},0);
        }else if(type==2){                                           // two blades leaning on each other, the shaft between them, open to the sky
            const double g=s.gate/2;const double l=.15,f=low({-hx,hx,F,F+D});mass({-hx,-g,F,F+D,l,0,.05,.09},f,H,footM);mass({g,hx,F+D*.10,F+D*.94,0,l,.05,.09},f,.90*H,footM);dress({-hx,-g,F,F+D,l,0,.05,.09},H,true,seed);dress({g,hx,F+D*.10,F+D*.94,0,l,.05,.09},.90*H,true,seed+7);
            b.box(-g-.05,g+.05,-1.5,.015,F-.5,F+D,Pave);for(int i=0;i<3;++i){const double y=H*(.36+.19*i),z=F+D*(.30+.16*i);b.box(-g-.6,g+.6,y,y+H*.05,z-D*.05,z+D*.05,upM);}b.box(-g-hx*.10,g+.5,.90*H-.02,.90*H+H*.06,F+D*.22,F+D*.72,upM);
            {const double y=.80*H,r=std::min(H*.07,D*.13),z=F+D*.40;b.rod({-g-.8,y,z},{g+.8,y,z},r*.13,Dark);for(int e:{-1,1})b.rod({e*g*.34-.2,y,z},{e*g*.34+.2,y,z},r,Rust);b.rod({-g*.34,y,z},{g*.34,y,z},r*.88,Dark);b.rod({0,y,z+r*.88},{0,.3,z+r*.88},.05,Dark);}
            {const double z=F+D*.62,q=std::min(g-1.2,4.);b.box(-q,q,-.1,1.05,z-q,z-q+.4,upM);b.box(-q,q,-.1,1.05,z+q-.4,z+q,upM);for(int e:{-1,1})b.box(e<0?-q:q-.4,e<0?-q+.4:q,-.1,1.05,z-q+.39,z+q-.39,upM);b.box(-q+.38,q-.38,-.05,.03,z-q+.38,z+q-.38,Dark);}      // the mouth of the shaft and its wall
            for(int i=0;i<3;++i)hang.push_back({{0,4.4,F+D*(.30+.16*i)},H*(.36+.19*i)-4.4+.05});gh=H;hx0=-g;hx1=g;hz0=F;hz1=F+D;
        }else if(type==3){                                           // nothing but weight: steep at the foot, flatter above, split by one line
            const double y1=snap(.52*H),l=.24,u=.46;const R r{-hx,hx,F,F+D,l,l,l,l};hallBody(r,y1,snap(.40*H),std::min(.22*W,16.),std::min(.34*D,30.),footM,3);dress(r,y1,true,seed);
            const double k=y1*l,e=1.1+.006*W;const R q{-hx+k+e-u*y1,hx-k-e+u*y1,F+k+e-u*y1,F+D-k-e+u*y1,u,u,u,u};const double c=std::max(.5,.012*W),x=s.gx;R a=q,z=q;a.x1=x-c;a.b=0;z.x0=x+c;z.a=0;const double t=std::min(H,y1+(std::min(hx-k-e-std::abs(x),D/2-k-e)-3)/u);mass(a,y1-.02,t,upM);mass(z,y1-.02,t*(1-.03),upM);const double dz=F+k+e+2.6;mass({x-c-.05,x+c+.05,dz+u*0,F+D-k-e-u*(t-y1)-.5},y1-.02,t*.9,footM);
        }else if(type==4){                                           // terraces, one stair up the middle, on the last one a gate for the sky
            const int n=int(own_.of(4,6.999));const double body=H*.84,h=body/n;double x=hx,z0=F,z1=F+D;const double cw=std::clamp(.10*W,4.,16.);lift=std::max(3.2,h/std::max(1.,std::round(h/6)));pour(H);double inF=.40*D/n,inB=.24*D/n,inX=.56*hx/n;
            for(int i=0;i<n;++i){const double y=h*i,l=.10;R r{-x-l*-y,x+l*-y+2*l*y,z0-l*y,z1+l*y,l,l,l,l};r.x0=-x-l*y;r.x1=x+l*y;if(!i){slotEnd=F+inF+l*h;hallBody(r,h,h-std::max(1.6,.16*h),std::min(.34*W,30.),std::min(.4*D,30.),footM,2);dress(r,h,true,seed);}else{mass(r,y-.02,y+h,i%2?upM:footM);dress_at(r,y,y+h,seed+unsigned(i));}
                const double q=l*h;for(int e:{-1,1})b.box(e<0?-x+q+.05:x-q-.45,e<0?-x+q+.45:x-q-.05,y+h-.05,y+h+1.0,z0+q+.4,z1-q-.4,upM);      // low walls along each terrace
                spouts(-x+q+2,x-q-2,y+h-.4,z0+q);if(i&&i<4){In a(b,{(i%2?1:-1)*(cw*.5+(x-q-cw*.5)*.45),y,z0+l*y-l*y},0);doorIn(l,patchM);}if(i&&inF-l*h>4.6){for(int e:{-1,1})post(e*(cw*.5+1.1),z0-1.1,y,-e,0);if(i<4&&x-q-cw*.5>9)lodge({(i%2?-1:1)*(cw*.5+(x-q-cw*.5)*.42),y,z0+.12},0);}
                if(i){const double f=y,za=z0-inF*.98+l*h,zb=z0+l*h+.3;const int k=int(std::ceil((h)/.36));if(k<34)for(int j=0;j<k;++j)b.box(-cw*.32,cw*.32,f-.05,f+h*(j+1)/k,za+(zb-za)*j/k,zb+.2,upM);const P a{0,f+.02,za-.0},c{0,y+h+.02,zb};for(int e:{-1,1}){const P o{e*cw*.41,.7,0};const P u_=(c-a).unit(),v_=P{0,u_.z,-u_.y};Solid& w=b.put(Box,(a+c)*.5+o-v_*(h*.35),{cw*.09,h*.35,(c-a).size()/2},upM);w.w=b.turn(u_);w.v=b.turn(v_);w.u=w.v.cross(w.w);}}
                x-=inX;z0+=inF;z1-=inB;}
            hang.push_back({{0,body+3.2,(z0+z1)/2},body+(H-body)*.76-body-3.2+.05});piers(0,(z0+z1)/2,std::min(x*.8,.13*W),body-.05,H,x*.17,std::min(.05*D,x*.3),upM);
        }else{                                                       // a head heavier than its feet: the council sits in the shade it throws
            const double y1=snap(.46*H),o=.13*D,g=.07*W;const R r{-hx+g,hx-g,F+o,F+D-.04*D,.02,.02,.02,.02};hallBody(r,y1,y1-1.8,std::min(.5*W,34.),std::min(.42*D,34.),footM,3);dress(r,y1,true,seed);
            const int n=std::clamp(int(W/7),6,18);for(int i=0;i<=n;++i){const double x=-hx+1.3+(W-2.6)*i/n;if(std::abs(x-s.gx)<s.gate/2+1.6)continue;b.loft(low({x-1,x+1,F,F+o})+1,y1+.02,{x,F+o*.62,.85,o*.42},{x,F+o*.52,.62,o*.50},upM);}
            mass({-hx,hx,F,F+D,-.015,-.015,-.03,-.015},y1,y1+(H-y1)*.34,upM);const double ya=y1+(H-y1)*.34,yb=ya+(H-y1)*.34,q=std::clamp(.05*D,2.,8.);R in{-hx-.015*ya+q,hx+.015*ya-q,F-.03*ya+q,F+D+.015*ya-q};mass(in,ya-.02,yb+.02,footM);if(q>4.4&&yb-ya>3.3)for(int e:{-1,1})lodge({e*.24*W,ya,F-.03*ya+q+.12},0);if(yb-ya>2.9)for(int i=0;i<5;++i)hang.push_back({{-hx+W*(i+.5)/5,ya+2.3,F-.03*ya+q*.62},yb-ya-2.3+.05});
            const int k=std::clamp(int(W/3.6),8,30);for(int i=0;i<=k;++i){const double x=-hx+.6+(W-1.2)*i/k;b.box(x-.38,x+.38,ya-.02,yb+.02,F-.03*ya+.1,F-.03*ya+q+.1,upM);}const int kd=std::clamp(int(D/3.6),6,24);for(int i=1;i<=kd;++i)for(int e:{-1,1}){const double z=F+D*i/kd-.4;b.box(e<0?-hx-.012*ya:hx+.012*ya-q,e<0?-hx-.012*ya+q:hx+.012*ya,ya-.02,yb+.02,z-.38,z+.38,upM);}
            mass({-hx,hx,F,F+D,-.015,-.015,-.03,-.015},yb,H,upM);
        }
        if(type!=2)inside(type);
        const int hh=s.hand;const auto front=[&](double x,double y,double c){In a(b,{x,y,F+c*y},0);doorIn(c,patchM);};
        if(type==0){climb(.03,.74*H);hoist({s.gx-hh*.12*W,.80*H+std::clamp(.07*H,2.6,6.)*.5,F-.01*H},0,.075*W+4,.70*H);spouts(-hx+2,hx-2,.80*H-.6,F+.024*H-.09*W);}
        else if(type==1){climb(.10,.80*H);spouts(-hx+.1*H+1,hx-.1*H-1,H-.3,F+.14*H);}
        else if(type==2){climb(.15,.62*H);front(hh*.27*W,s.g,.05);if(s.bridge)front(-hh*.27*W,s.g,.05);for(int i:{1,2}){In a(b,{hh*.24*W,H*.22*i+s.g,F+.05*(H*.22*i+s.g)},0);perch(P{0,0,0},0,.05,0,i==1);}}
        else if(type==3){climb(.24,.44*H);front(hh*.30*W,s.g,.24);}
        else if(type==4){climb(.10,H*.84/6*.9);}
        else {climb(.02,.36*H);hoist({hh*.30*W,.46*H+.12*H,F-.03*.6*H},0,4.2,.50*H);spouts(-hx+2,hx-2,.45*H,F-.02*H);}
        // the further uses, each as a part one can see and name from afar
        const int o=-s.hand;if(parts&1)silos(o*(hx+.05*W),F+.18*D,.095*W,std::clamp(int(.7*D/(.185*W)),2,5),.185*W,.62*H);
        if(parts&2){const double z0=parts&1?F+.80*D:F+.12*D;const R r{o>0?hx-1.5:-hx-.15*W,o>0?hx+.15*W:-hx+1.5,z0,F+D*.98,o>0?0:.12,o>0?.12:0,.12,.12};const double y=std::max(4.,.16*H);mass(r,low(r),y,footM);const Sec q=sec(r,y);b.box(q.x-q.hx+1.2,q.x+q.hx-1.2,y-.1,y+.03,q.z-q.hz+1.2,q.z+q.hz-1.2,Pane);for(int e:{-1,1}){b.box(q.x-q.hx,q.x+q.hx,y-.05,y+.9,q.z+e*(q.hz-.6)-.6,q.z+e*(q.hz-.6)+.6,upM);b.box(q.x+e*(q.hx-.6)-.6,q.x+e*(q.hx-.6)+.6,y-.05,y+.89,q.z-q.hz+1.19,q.z+q.hz-1.19,upM);}}
        const double roof=type==3?.80*H:type==4?.84*H:type==1?H*.98:H;if(parts&4)wheels(type==1?-o*(hx-.15*W):.18*W*-o,F+D*(type==1?.90:.60),.085*W,roof-.6,s.high,upM);
        if(parts&8){const double w=std::clamp(.055*W,2.4,9.),x=o*hx*.62,z=F-s.terrace*.42;const double y=s.bridge?s.g:0;b.loft(y-.1,y+w*1.5,{x,z,w,std::min(w,s.terrace*.3)},{x,z,w*.62,std::min(w,s.terrace*.3)*.55},patchM);b.box(x-.55,x+.55,y-.05,y+w*.9,z-std::min(w,s.terrace*.3)-.02,z-std::min(w,s.terrace*.3)+.6,Dark);}
        if(parts&16&&type!=4)piers(-.16*W*-o,F+D*.42,.10*W,roof-.4,std::max(roof+3,1.17*H),.022*W,.03*D,upM);
        block[0]=s.x0;block[1]=s.x1;block[2]=0;block[3]=s.z1;entries.push_back({s.gx,0,-.5});finish();
    }
};
}
