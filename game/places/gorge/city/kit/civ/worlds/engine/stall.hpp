#pragma once
// Market stalls and what hangs over a night lane, as Forms of civ-form.hpp.
//   stall-0 soup  stall-1 fruit  stall-2 bread  stall-3 grill  stall-4 jars          any seed; origin on the paving, x along the lane, +z to the customers, 2.5 m wide
//   wires   bare cables      festoon   cable with small bulbs                       seed = number*1000 + span in tenths of a metre; from (-span/2,0,0) to (span/2,0,0)
// Light comes only from bulbs and embers; steam gives back what the stall's own bulbs throw on it. Luminances in cd/m2, flux / (pi * area of the ball): bulb 7100 = 450 lm, a usual 40 W lamp (Energy Star table), frosted ball of 8 cm;
// festoon 4000 = 70 lm, about 1 W of LED (70 lm/W), ball of 4 cm; embers 23 = black body at 1100 K. Embers of grills were measured at up to 600 C (doi 10.1007/s13399-025-06830-z), but touching probes read
// glowing char more than 200 K too low (Kim, Univ. of Maryland 2019), so 830 C is taken; 1000 K would give 2.7, 1200 K 140.
#include "civ-form.hpp"
#include "glow.hpp"
#include "goods.hpp"
#include "cloth.hpp"
#include "../n2/script.hpp"
#include <algorithm>
#include <cstdlib>
#include <string>
namespace civcity::market {
namespace g=civ::glow;namespace part=civ::wall::part;using civ::Solid;using civ::skin::rnd;
struct Steam {P at;double r,h,dense;};                              // foot, radius there, height, scattering per metre in the thick of it
inline bool wheels(){static const bool on=[]{const char* v=std::getenv("PERI_CIV_STALLWHEEL");return v&&*v=='1';}();return on;}
struct Stall final:Form,glow::Bright,g::Own {
    struct Sail {Solid q;civ::sag::Hang h;};
    g::Body b;std::vector<int> thing;std::vector<Sail> sail;std::vector<Steam> steam;std::vector<g::Spot> lamp;int kind;unsigned id;double time;int ember=-1;
    static constexpr double top=.86;
    double r(int k)const{return rnd(int(id%99991u),k,941);}
    void good(civ::goods::What w,int shape,P c,P h,P v={0,1,0},P u={1,0,0}){b.add(shape,c,h,{civ::Timber},v,u);thing.resize(b.solid.size(),-1);thing.back()=int(w);}
    void cloth(P c,P w,P v,double across,double fall,double sag,double folds,bool hung,int mat){
        Solid q;q.kind=civ::Box;q.c=c;q.w=w.unit();q.v=(v-q.w*v.dot(q.w)).unit();q.u=q.v.cross(q.w);q.mat=std::int16_t(mat);q.h={across,.1,fall};q.s[0]=hung;q.s[1]=1;q.s[2]=sag;q.s[3]=folds;q.s[4]=double(id%9973u);q.s[5]=0;
        Sail s;s.h=civ::sag::hang(q,{time,1.6});q.h.y=s.h.room();s.h=s.h.still();s.q=q;sail.push_back(s);}
    void hood(P at,g::Body::Skin paint){                             // enamel shade on a cable, bulb inside: as the lamps over the painted boards
        const g::Body::Skin iron{civ::Dark};const P down{0,-1,0};b.rod({at.x,at.y+.10,at.z},{at.x,at.y+.34,at.z},.004,iron);b.rod({at.x,at.y+.075,at.z},{at.x,at.y+.115,at.z},.024,iron);
        Solid& h=b.add(civ::Curve,at+P{0,.045,0},{.125,.052,.125},paint,{0,1,0});const double k[8]={1,1,-.42,.06,0,0,.50,0};std::copy(k,k+8,h.s);
        const P warm=g::even({1.,.62,.30});constexpr double L=7100,q=.040;b.add(civ::Oval,at,{q,q*1.1,q},{civ::Hull,{.8,.78,.7},warm*(L*g::unit_),.3});
        g::Spot s;s.at=at;s.aim=down;s.size=.065;s.edge=.02;s.full=.45;s.reach=26;s.power=warm*(L*M_PI*q*q*1.8/250);lamp.push_back(s);}
    void crate(P at,double x,double y,double z){                     // slats with gaps; on the ground it stands on two bearers that reach down where the lane falls away
        if(at.y==0)for(int e:{-1,1})b.box({at.x+e*x*.7-.03,-.12,at.z-z},{at.x+e*x*.7+.03,.01,at.z+z},{civ::Timber});
        const g::Body::Skin w{civ::Timber};for(int e:{-1,1}){for(int j=0;j<3;++j){const double a=at.y+y*(j+.12)/3,c=at.y+y*(j+.85)/3;b.box({at.x-x,a,at.z+e*z-.006},{at.x+x,c,at.z+e*z+.006},w);b.box({at.x+e*x-.006,a,at.z-z},{at.x+e*x+.006,c,at.z+z},w);}for(int f:{-1,1})b.box({at.x+e*(x-.022)-.014,at.y,at.z+f*(z-.022)-.014},{at.x+e*(x-.022)+.014,at.y+y,at.z+f*(z-.022)+.014},w);}
        b.box({at.x-x,at.y+.01,at.z-z},{at.x+x,at.y+.025,at.z+z},w);}
    void tray(double x,double z,double half,double deep,civ::goods::What w,int salt){       // tilted towards the customers, fruit in rows and a second layer on the gaps of the first
        const P up=(P{0,1,.32}).unit(),along=(P{0,-.32,1}).unit();const P c{x,top+.075,z};b.add(civ::Box,c-up*.012,{half,.008,deep},{civ::Timber},up);for(int e:{-1,1}){b.add(civ::Box,c+P{e*half,0,0}+up*.02,{.008,.04,deep},{civ::Timber},up);b.add(civ::Box,c+along*(e*deep)+up*.02,{half,.04,.008},{civ::Timber},up);}
        const double R=w==civ::goods::Plum?.024:w==civ::goods::Apple?.036:.040;const int nx=std::max(2,int((2*half-.02)/(2.06*R))),nz=std::max(2,int((2*deep-.02)/(2.06*R)));
        for(int l=0;l<2;++l)for(int j=0;j<nz-l;++j)for(int i=0;i<nx-l;++i){if(l&&r(salt*97+i*13+j*5)<.25)continue;const double s=.93+.10*r(salt*31+i*7+j*11+l*3);const P p=c+P{(i+.5*(l+1)-nx/2.)*2.06*R,0,0}+along*((j+.5*(l+1)-nz/2.)*2.06*R)+up*(R+l*1.44*R);
            const P tilt=P{r(salt+i*3+j*17)-.5,1.1,r(salt+i*19+j*7)-.5}.unit();good(w,civ::Oval,p,{R*s,R*s*(w==civ::goods::Apple?.9:1.),R*s},tilt);}}
    void bowls(double x,double z,int n){for(int i=0;i<n;++i)good(civ::goods::Jar,civ::Cylinder,{x+.004*(r(i+300)-.5),top+.03+.052*i,z},{.072,.024,.072});}
    Stall(int kind_,unsigned seed,double t):kind(kind_),id(seed*5u+unsigned(kind_)+1u),time(t){
        b.id=id;const g::Body::Skin wood{civ::Timber},iron{civ::Dark},copper{civ::Copper},paint{civ::Hull,r(1)<.35?P{.055,.14,.13}:r(1)<.65?P{.23,.055,.035}:P{.30,.235,.11}};const double W=1.08,D=.42;
        // cart or table
        b.box({-W,top-.045,-D},{W,top,D},wood);
        if(kind==0||kind==3){b.box({-W+.04,.34,-D+.04},{W-.04,top-.045,D-.05},paint);for(int e:{-1,1}){b.add(civ::Cylinder,{e*(W-.18),.30,0},{.30,.022,.30},wood,{1,0,0},wheels()?P{0,1,0}:P{1,0,0});}b.rod({-W+.1,.30,0},{W-.1,.30,0},.018,iron);b.rod({W-.1,0,D-.1},{W-.1,.36,D-.1},.022,wood);b.rod({W-.1,.55,-.25},{W+.42,.80,-.25},.018,wood);b.rod({W-.1,.55,.25},{W+.42,.80,.25},.018,wood);b.rod({W+.42,.80,-.27},{W+.42,.80,.27},.014,wood);}
        else{for(int e:{-1,1})for(int f:{-1,1})b.rod({e*(W-.10),0,f*(D-.05)},{e*(W-.16),top-.04,f*(D-.09)},.026,wood);b.box({-W+.12,.24,-D+.08},{W-.12,.262,D-.10},wood);crate({-.55,.262,-.02},.26,.26,.20);crate({.30,.262,.02},.22,.22,.18);cloth({0,.60,D+.012},{0,-1,0},{0,0,1},W-.02,.215,0,.7,true,r(2)<.5?civ::Olive:civ::Wool);}
        // frame and roof
        const double yb=2.34+.10*r(3),yf=yb-.34-.10*r(4),out=.86;for(int e:{-1,1}){b.rod({e*(W-.03),kind==0||kind==3?top:0,-D+.04},{e*(W-.03),yb,-D+.04},.019,wood);b.rod({e*(W-.03),kind==0||kind==3?top:0,D-.04},{e*(W-.03),yf+.17,D-.04},.017,wood);b.rod({e*(W+.02),yb,-D-.02},{e*(W+.02),yf,D+.40},.013,wood);}
        b.rod({-W-.08,yb,-D-.02},{W+.08,yb,-D-.02},.017,wood);b.rod({-W-.08,yf,D+.40},{W+.08,yf,D+.40},.013,wood);const P fall{0,yf-yb,2*D+.42};
        if(kind==3){const int n=9;for(int i=0;i<n;++i){const double x=-W-.05+(2*W+.10)*(i+.5)/n;b.add(civ::Box,{x,(yb+yf)/2+.022+.005*(i%2),.19},{(W+.05)/n+.012,.0012,fall.size()/2+.05},{civ::Hull,i%4==1?P{.20,.10,.06}:P{.24,.25,.25}},P{0,fall.z,-fall.y});}}      // tin: cloth would burn over a grill
        else{const int dye=r(5)<.34?civ::Cloth:r(5)<.67?civ::Saffron:civ::Indigo;cloth({0,(yb+yf)/2+.03,.19},fall,{0,1,0},W+.10,fall.size()/2+.02,.045,.8,false,dye);cloth({0,yf-.115,D+.405},{0,-1,0},{0,0,1},W+.10,.115,0,.45,true,dye);}
        (void)out;for(int e:{-1,1})if(e<0||r(6)<.75)hood({e*(.46+.12*r(7+e)),yf-.10+.05*r(9+e),.12},paint);
        // the goods
        if(kind==0){
            for(int e:{-1,1}){const double x=e*.42-.08,R=.20+.03*r(20+e);b.box({x-R,top,-.05-R},{x+R,top+.05,-.05+R},iron);b.add(civ::Cylinder,{x,top+.05+.14,-.05},{R,.14,R},e<0?copper:iron);b.add(civ::Cylinder,{x,top+.332,-.05},{R-.012,.003,R-.012},{civ::Hull,e<0?P{.22,.10,.035}:P{.30,.24,.12},{},.12});for(int s:{-1,1})b.rod({x+s*(R+.03),top+.26,-.09},{x+s*(R+.03),top+.26,-.01},.008,iron);steam.push_back({{x,top+.34,-.05},R*.72,1.0+.35*r(22+e),2.4});
                b.rod({x+.05,top+.34,-.02},{x+.20,top+.62,.10},.007,iron);}
            bowls(.86,.10,6);bowls(.86,-.12,4);bowls(-.90,.16,5);good(civ::goods::Basket,civ::Cylinder,{.36,top+.07,.30},{.12,.07,.10});for(int i=0;i<2;++i)good(civ::goods::Jar,civ::Cylinder,{-.62+.16*i,top+.075,.31},{.045,.075,.045});}
        if(kind==1){using namespace civ::goods;const What w[4]={Citrus,Apple,Plum,Citrus};for(int i=0;i<4;++i)tray(-.79+.527*i,.10,.24,.26,w[(i+int(4*r(30)))%4],i+1);good(Basket,civ::Cylinder,{-.30,top+.10,-.31},{.16,.10,.11});good(Basket,civ::Cylinder,{.52,top+.09,-.31},{.14,.09,.11});}
        if(kind==2){using namespace civ::goods;b.box({-W+.06,top+.26,-.34},{W-.06,top+.28,-.10},wood);for(double x:{-W+.08,0.,W-.08})b.box({x-.012,top,-.34},{x+.012,top+.26,-.10},wood);
            for(int i=0;i<13;++i){const bool up=i>=7;const int k=up?i-7:i;const double x=-.86+(up?.34:.285)*k,l=.12+.035*r(40+i);const double a=.9*(r(60+i)-.5);good(Bread,civ::Oval,{x,(up?top+.28:top)+.052,up?-.22:.16+.05*(r(80+i)-.5)},{l,.055,.075},{0,1,0},{std::cos(a),0,std::sin(a)});}
            good(Basket,civ::Cylinder,{.88,top+.10,.22},{.15,.10,.15});for(int i=0;i<4;++i)good(Bread,civ::Oval,{.88+.06*std::cos(1.6*i),top+.23,.22+.06*std::sin(1.6*i)},{.035,.13,.035},P{.35*std::cos(1.6*i),1,.35*std::sin(1.6*i)}.unit());}
        if(kind==3){
            const double y=top+.20;b.box({-.70,top+.06,-.16},{.62,top+.075,.16},iron);for(int e:{-1,1}){b.box({-.70,top+.06,e*.16-.006},{.62,y,e*.16+.006},iron);}for(double x:{-.70,.62})b.box({x-.006,top+.06,-.16},{x+.006,y,.16},iron);for(double x:{-.6,.5})for(int e:{-1,1})b.rod({x,top,e*.13},{x,top+.07,e*.13},.010,iron);
            b.box({-.69,top+.075,-.15},{.61,top+.125,.15},{civ::Hull,{.05,.045,.042},g::even({1.,.05,.0})*(23*g::unit_),.95});ember=int(b.solid.size())-1;{g::Spot s;s.at={-.04,top+.14,0};s.aim={0,1,0};s.size=.30;s.edge=.0;s.full=.8;s.reach=9;s.power=g::even({1.,.05,.0})*(23*.45*1.30*.30/250);lamp.push_back(s);}      // .45: share of the bed that glows at a time
            for(int i=0;i<9;++i){const double x=-.62+.136*i+.02*(r(100+i)-.5);b.rod({x,y+.008,-.20},{x,y+.008,.30},.0022,iron);for(int j=0;j<6;++j){const P c=(i+j)%3==0?P{.20,.24,.06}:(i*3+j)%4==1?P{.42,.09,.04}:P{.26,.125,.06};b.add(civ::Oval,{x,y+.012,-.13+.050*j},{.019,.017,.023},{civ::Hull,c,{},.38});}}
            steam.push_back({{-.05,y+.03,0},.30,1.35,.9});bowls(.88,.12,5);good(civ::goods::Jar,civ::Cylinder,{.88,top+.09,-.20},{.055,.09,.055});good(civ::goods::Basket,civ::Cylinder,{-.92,top+.08,.05},{.11,.08,.14});}
        if(kind==4){using namespace civ::goods;for(int l=0;l<3;++l){const double y=top+.25*l,z=.18-.24*l;if(l)b.box({-W+.06,y-.02,z-.10},{W-.06,y,z+.10},wood);if(l)for(double x:{-W+.08,-.02,W-.08})b.box({x-.012,top,z-.08},{x+.012,y-.02,z-.056},wood);
                double x=-W+.18;for(int i=0;x<W-.14;++i){const double R=.045+.050*r(120+l*20+i),h=.05+.085*r(160+l*20+i);good(Jar,r(200+l*20+i)<.5?civ::Oval:civ::Cylinder,{x+R,y+h,z},{R,h,R});x+=2*R+.018+.03*r(240+l*20+i);}}}
        // beside it: crates, stools, a bucket
        const double s=r(12)<.5?-1:1;crate({s*(W+.34),0,-.12},.24,.30,.19);if(r(13)<.7)crate({s*(W+.32),.30,-.10},.23,.26,.18);
        if(kind==0||kind==3)for(int i=0;i<3;++i){const double x=-.7+.68*i+.10*(r(50+i)-.5),z=D+.42+.14*r(55+i);b.add(civ::Cylinder,{x,.44,z},{.155,.018,.155},i%2?paint:wood);for(int k=0;k<3;++k){const double a=2.0944*k+r(60+i);b.rod({x+.10*std::cos(a),.43,z+.10*std::sin(a)},{x+.155*std::cos(a),0,z+.155*std::sin(a)},.012,wood);}}
        else good(civ::goods::Basket,civ::Cylinder,{-s*(W+.24),.17,.15},{.19,.17,.19});
        b.close();thing.resize(b.solid.size(),-1);lo=b.lo;hi=b.hi;for(const Sail& q:sail){const P e=q.q.reach();lo={std::min(lo.x,q.q.c.x-e.x),std::min(lo.y,q.q.c.y-e.y),std::min(lo.z,q.q.c.z-e.z)};hi={std::max(hi.x,q.q.c.x+e.x),std::max(hi.y,q.q.c.y+e.y),std::max(hi.z,q.q.c.z+e.z)};}
    }
    // What stands and hangs along the walls between the stalls. Origin on the paving at the foot of the wall, x along it, z to the lane, H the wall's height; nothing reaches further out than .62 m.
    // side-0 bench with a notice board   side-1 crates, sacks, barrel, broom   side-2 shelf of goods under a small awning with a lamp   side-3 greens hanging down from the bed on top   side-4 posters pasted on the wall
    struct Beside {double H;};
    struct Out {int trade,kind,variant;};explicit Stall(Out w);      // what a shop puts out on the street, see wares.hpp
    struct Sheet {int trade;bool torn;};std::vector<Sheet> sheet;
    void paste(double x,double y,double z,double w,double h,int salt){const double a=.05*(r(salt)-.5);Solid& q=b.add(civ::Box,{x,y,z},{w/2,h/2,.0012},{civ::Hull,{.5,.47,.4},{},.95},{-std::sin(a),std::cos(a),0});(void)q;sheet.push_back({int(r(salt+1)*27.99),r(salt+2)<.45});thing.resize(b.solid.size(),-1);thing.back()=100+int(sheet.size())-1;}
    void sack(double x,double z,double R,double h,int salt){const P lin=r(salt)<.5?P{.34,.27,.17}:P{.28,.25,.20};const g::Body::Skin s{civ::Hull,lin,{},.97};
        // slumped on the ground, gathered folds running up to the tied neck, the hem flaring over the string
        const double lean=.05*(r(salt+1)-.5),turn=6.28*r(salt+2);b.add(civ::Oval,{x,h*.25,z},{R*1.05,h*.29,R*.93},s);b.add(civ::Oval,{x+lean*.5,h*.48,z},{R*.93,h*.37,R*.82},s,P{lean,.6,0}.unit());
        const auto on=[&](double a,double t){return P{x+lean*.6+R*.93*std::cos(t)*std::cos(a),h*(.48+.37*std::sin(t)),z+R*.82*std::cos(t)*std::sin(a)};};
        for(int i=0;i<11;++i){const double a=turn+.5712*i+.16*(r(salt+300+i)-.5),end=.15+.55*r(salt+320+i);const P k0=on(a,1.38),k1=on(a+.05,1.0),last=on(a+.09,end),k2=last+(P{x,h*.48,z}-last)*.09;b.rod(k0,k1,.013,s);b.rod(k1,k2,.010,s);}      // each fold sinks into the cloth, no blunt end
        const P neck{x+lean*.6,h*.86,z};b.add(civ::Oval,neck,{.045,.050,.042},s);b.add(civ::Cylinder,neck+P{0,.018,0},{.047,.007,.044},{civ::Hull,{.2,.15,.08},{},.95});
        for(int i=0;i<8;++i){const double a=turn+.785*i;b.add(civ::Oval,neck+P{.036*std::cos(a),.052,.034*std::sin(a)},{.020,.036+.012*r(salt+340+i),.012},s,P{.55*std::cos(a),1,.55*std::sin(a)}.unit());}}
    void barrel(double x,double z,double R,double h){const g::Body::Skin w{civ::Timber},iron{civ::Dark};for(int i=0;i<20;++i){const double a=2*M_PI*i/20;const P n{std::cos(a),0,std::sin(a)};for(int e:{0,1}){const P p0{x+n.x*R*(e?1.:.86),h*.5*e,z+n.z*R*(e?1.:.86)},p1{x+n.x*R*(e?.86:1.),h*.5*(e+1),z+n.z*R*(e?.86:1.)};b.add(civ::Box,(p0+p1)*.5,{.014,(p1-p0).size()/2+.004,R*.160},w,p1-p0,n);}}b.add(civ::Cylinder,{x,-.03,z},{R*.84,.04,R*.84},w);b.add(civ::Cylinder,{x,h-.03,z},{R*.85,.012,R*.85},w);for(double y:{.10,.32,.68,.90}){const double q=R*(.86+.14*(1-std::abs(2*y-1)))+.021;     // clear of the corners of the flat staves
            b.add(civ::Cylinder,{x,h*y,z},{q,.018,q},iron);}}
    Stall(int kind_,unsigned seed,double t,Beside w):kind(kind_+10),id(seed*7u+unsigned(kind_)+3u),time(t){
        using namespace civ::goods;const double H=w.H;b.id=id;const g::Body::Skin wood{civ::Timber},iron{civ::Dark},paint{civ::Hull,r(1)<.35?P{.055,.14,.13}:r(1)<.65?P{.23,.055,.035}:P{.30,.235,.11}};
        if(kind_==0){
            const double L=.86+.10*r(2);for(int i=0;i<3;++i)b.box({-L,.425,.10+.135*i},{L,.455,.225+.135*i},wood);for(int e:{-1,1}){b.box({e*(L-.16)-.035,0,.12},{e*(L-.16)+.035,.425,.18},wood);b.box({e*(L-.16)-.035,0,.40},{e*(L-.16)+.035,.425,.46},wood);b.box({e*(L-.16)-.03,.14,.18},{e*(L-.16)+.03,.20,.40},wood);}
            if(r(3)<.6)b.box({-L+.12,.455,.12},{-L+.60,.50,.48},{civ::Hull,r(4)<.5?P{.28,.07,.05}:P{.07,.11,.20},{},.95});if(r(5)<.6)good(Basket,civ::Cylinder,{L-.24,.565,.28},{.15,.11,.15});
            const double y0=.95,y1=std::min(H-.12,1.72);if(y1-y0>.45){b.box({-.62,y0,.0},{.62,y1,.028},wood);for(double y:{y0,y1})b.box({-.66,y-.025,0},{.66,y+.025,.045},wood);b.box({-.68,y1+.02,0},{.68,y1+.045,.14},{civ::Hull,{.12,.12,.12}});
            for(int i=0;i<4;++i)paste(-.45+.30*i+.05*(r(20+i)-.5),(y0+y1)/2+.10*(r(24+i)-.5),.031+.0025*i,.22+.05*r(28+i),.30+.10*r(32+i),40+5*i);}}
        if(kind_==1){
            crate({-.62,0,.27},.27,.32,.21);crate({-.58+.05*r(2),.33,.25},.25,.28,.19);if(r(3)<.6)crate({-.64,.62,.25},.23,.24,.18);for(int i=0;i<6;++i)good(r(4)<.5?Apple:Citrus,civ::Oval,{-.74+.075*(i%4),.40+.045*(i/4)+.04,.20+.09*(i%2)},{.037,.036,.037});
            sack(-.08,.28,.21,.62,50);sack(.26,.24,.19,.52,54);sack(.07,.45,.17,.40,58);barrel(.72,.30,.25,.78);if(r(5)<.6)good(Basket,civ::Cylinder,{.72,.90,.30},{.17,.11,.17});
            b.rod({1.08,.10,.30},{1.13,1.42,.05},.012,wood);for(int i=0;i<16;++i){const double a=(i-7.5)/7.5;b.rod({1.08,.17,.30},{1.08+.09*a,.005,.33+.02*std::sin(9.*i)},.0045,{civ::Hull,{.36,.25,.10},{},.95});}}
        if(kind_==2){
            const double Hs=std::max(H,1.72),W=1.02,top_=std::min(Hs-.02,1.62);for(int e:{-1,1}){b.box({e*W-.02,0,.03},{e*W+.02,top_,.07},wood);b.box({e*W-.02,0,.38},{e*W+.02,1.08,.42},wood);b.rod({e*W,1.06,.40},{e*W,top_-.04,.05},.014,wood);}
            for(int l=0;l<4;++l){const double y=.16+.37*l,D=l<2?.40:l==2?.36:.22;b.box({-W,y-.012,.04},{W,y+.012,D},wood);b.box({-W,y+.012,D-.012},{W,y+.045,D},wood);
                for(double x=-W+.16;x<W-.12;){const double q=r(int(x*50)+l*97+300);if(l==0||q<.28){good(Basket,civ::Cylinder,{x+.05,y+.10,(.04+D)/2},{.12,.088,.12});if(q<.5)for(int i=0;i<7;++i)good(i%2?Apple:Citrus,civ::Oval,{x+.05+.06*std::cos(.9*i)*(i>0),y+.185+.02*(i==0),(.04+D)/2+.06*std::sin(.9*i)*(i>0)},{.034,.033,.034});x+=.28;}
                    else{const double R=.045+.035*q,h=.06+.07*r(int(x*70)+l*31+500);good(Jar,q<.6?civ::Oval:civ::Cylinder,{x,y+.012+h,(.04+D)/2+.03*(q-.5)},{R,h,R});x+=2*R+.03+.03*q;}}}
            const double ya=Hs+.42,yf=Hs+.12;for(int e:{-1,1}){b.rod({e*(W+.05),0,.05},{e*(W+.05),ya,.05},.018,wood);b.rod({e*(W+.05),ya,.05},{e*(W+.05),yf,.60},.013,wood);}b.rod({-W-.08,ya,.05},{W+.08,ya,.05},.015,wood);b.rod({-W-.08,yf,.60},{W+.08,yf,.60},.012,wood);const P fall{0,yf-ya,.55};const int dye=r(6)<.34?civ::Cloth:r(6)<.67?civ::Saffron:civ::Indigo;cloth({0,(ya+yf)/2+.025,.325},fall,{0,1,0},W+.08,fall.size()/2,.03,.7,false,dye);cloth({0,yf-.09,.605},{0,-1,0},{0,0,1},W+.08,.09,0,.45,true,dye);
            hood({.30*(r(7)-.5),yf-.12,.44},paint);}
        if(kind_==3){                                                // shoots over the coping, leaves alternate along them and turn to the light
            const g::Body::Skin stem{civ::Hull,{.10,.075,.035},{},.9};for(int k=0;k<15;++k){const double x0=-1.15+2.3*(k+.8*r(60+k)-.4)/14,L=.30+.85*r(80+k)*r(100+k);P p{x0,H+.05,-.02};double dx=.35*(r(120+k)-.5);const int n=std::max(4,int(L/.055));for(int i=0;i<n;++i){const double u=double(i)/n;const P q{p.x+dx*.055+.012*(r(k*41+i*7+700)-.5),i==0?H+.055:p.y-(i==1?.02:.055),i==0?.05:std::max(.028,std::min(.09,p.z+.012*(r(k*37+i*5+900)-.45)))};b.rod(p,q,.0028*(1-.6*u),stem);p=q;
                    for(int e:{-1,1}){if(r(k*53+i*11+e+1300)<.18)continue;const double s=(.030-.012*u)*(.75+.5*r(k*29+i*13+e+1700)),a=.6+.7*r(k*17+i*19+e+2100);const P out=P{e*std::sin(a),-.55,.25+.35*r(k*23+i*3+e+2500)}.unit(),face=(P{0,.45,1}-out*(P{0,.45,1}).dot(out)).unit();const double tone=.75+.5*r(k*7+i*31+e+2900);b.add(civ::Oval,p+out*s*1.05,{s*.62,s,.0022},{civ::Hull,P{.075,.145,.040}*tone,{},.62},out,out.cross(face));}}}}
        if(kind_==4)for(int i=0,n=3+int(3*r(2));i<n;++i)paste(-.95+1.9*(i+.5)/n+.10*(r(10+i)-.5),std::min(H-.32,1.32+.22*(r(16+i)-.5)),.0025+.002*i,.30+.14*r(22+i),.42+.16*r(28+i),40+5*i);
        if(kind_==5){b.rod({0,0,.10},{0,2.62,.10},.045,wood);b.rod({0,2.50,.10},{0,2.56,.62},.016,iron);b.rod({0,2.18,.13},{0,2.53,.42},.011,iron);b.box({-.07,.0,.03},{.07,.10,.17},iron);b.cable({.03,2.55,.12},{.0,2.52,.60},.03,.005,iron);hood({0,2.20,.60},paint);}      // lamp on a post, where the wall is too low for one
        // The quay: side-6 nets drying over a beam, side-7 oars, coils of rope and a buoy on pegs, side-8 crab pots, a crate of floats and a pail
        const g::Body::Skin rope{civ::Hull,r(3)<.5?P{.36,.28,.17}:P{.27,.23,.17},{},.96};const P cork{.36,.23,.115},red{.36,.085,.035},pale{.50,.47,.40};
        const auto floatAt=[&](P c,P way,int k){b.add(civ::Oval,c,{.026+.008*r(k),.050,.026+.008*r(k)},{civ::Hull,(r(k+1)<.72?cork:r(k+1)<.88?red:pale)*(.75+.5*r(k+2)),{},.9},way);};
        const auto coil=[&](P c,double R,int turns,int k){for(int l=0;l<turns;++l){const double q=R*(1-.05*l+.07*(r(k+l)-.5)),a0=6.28*r(k+l+20);constexpr int N=16;P was;for(int i=0;i<=N;++i){const double a=a0+2*M_PI*i/N;const P e{c.x+.92*q*std::sin(a)+.012*(l%2),c.y-q+q*std::cos(a)*1.03-.012*l,c.z+.016*(l%3)+.010*std::sin(2*a+l)};if(i)b.rod(was,e,.0095,rope);was=e;}}
            b.rod({c.x-.03,c.y-.30*R,c.z+.045},{c.x+.02,c.y-2.02*R,c.z+.050},.0105,rope);for(int i=0;i<3;++i)b.rod({c.x-.045,c.y-(.95+.10*i)*R,c.z+.052},{c.x+.045,c.y-(.98+.10*i)*R,c.z+.052},.0105,rope);};
        if(kind_==6){
            const double yb=std::min(H-.25,2.10+.12*r(2)),W=.92;b.rod({-W,yb,.24},{W,yb+.03*(r(4)-.5),.24},.032,wood);for(int e:{-1,1}){b.rod({e*(W-.22),yb-.045,0},{e*(W-.22),yb-.045,.30},.013,iron);b.rod({e*(W-.22),yb-.34,0},{e*(W-.22),yb-.05,.25},.010,iron);b.rod({e*(W-.22),yb-.05,.295},{e*(W-.22),yb+.02,.295},.012,iron);b.box({e*(W-.22)-.03,yb-.40,0},{e*(W-.22)+.03,yb+.02,.010},iron);}
            const double mid[4]={-.55,-.10,.28,.62},half[4]={.30,.34,.29,.22};for(int i=0;i<4;++i){const double fall=.50+.30*r(10+i),z=.285+.018*(i%2);cloth({mid[i]+.05*(r(14+i)-.5),yb+.03-fall,z},{0,-1,0},{0,0,1},half[i],fall,0,1.1,true,civ::Wool);if(i%2==0)cloth({mid[i],yb-.02-.62*fall,.185},{0,-1,0},{0,0,1},half[i]*.9,.62*fall,0,.9,true,civ::Wool);}
            for(int l=0;l<2;++l){const double x0=l?-.18:-.80,x1=l?.80:.34,sag=.24+.22*r(30+l),z=.345+.03*l;constexpr int N=9;P was;for(int i=0;i<=N;++i){const double u=double(i)/N;const P c{x0+(x1-x0)*u,yb-.02-4*sag*u*(1-u),z};if(i){b.rod(was,c,.006,rope);floatAt((was+c)*.5,c-was,40+l*40+i*3);}was=c;}}}
        if(kind_==9)for(int i=0,n=2+(r(2)<.4);i<n;++i)paste(-.36+.36*i+.05*(r(10+i)-.5)+(n==2?.18:0),1.38+.20*(r(16+i)-.5),.0025+.002*i,.30+.08*r(22+i),.42+.14*r(28+i),40+5*i);      // side-9 two or three posters, for the wall between two windows
        if(kind_==7){
            const double y=1.62+.10*r(2);b.box({-.42,y-.05,0},{.96,y+.05,.026},wood);for(double q:{-.24,.10,.48,.86})b.rod({q,y,.02},{q,y+.035,.14},.013,wood);coil({-.24,y+.03,.07},.19+.03*r(5),4,60);coil({.48,y+.03,.07},.15+.03*r(6),3,90);
            {const P c{.10,y-.36,.17};b.rod({.10,y+.02,.10},c+P{0,.17,0},.007,rope);b.add(civ::Oval,c,{.135,.175,.135},{civ::Hull,red,{},.6});b.add(civ::Cylinder,c+P{0,.01,0},{.1385,.032,.1385},{civ::Hull,pale,{},.7});b.rod(c-P{0,.17,0},c-P{0,.21,0},.018,wood);}
            {const P c{.86,y-.30,.13};b.rod({.86,y+.02,.10},c+P{0,.12,0},.006,rope);b.add(civ::Oval,c,{.10,.13,.10},{civ::Hull,pale*.9,{},.7});}
            for(int i=0;i<2;++i){const P a{-.93+.19*i+.05*(r(110+i)-.5),0,.44-.05*i},e{-.80+.15*i,std::min(H-.15,2.62+.12*r(112+i)),.045};const P w=(e-a).unit(),flat=(P{0,0,1}-w*w.z).unit();b.rod(a,a+w*.16,.017,wood);b.rod(a+w*.16,e-w*.55,.0235,wood);b.add(civ::Box,e-w*.30,{.072,.30,.0095},wood,w,w.cross(flat));b.add(civ::Box,e-w*.075,{.0735,.075,.0110},{civ::Hull,i?red:P{.07,.16,.17},{},.7},w,w.cross(flat));b.add(civ::Cylinder,a+w*.98,{.028,.045,.028},{civ::Hull,{.10,.065,.04},{},.7},w);}}
        if(kind_==8){
            const auto pot=[&](P c,double R,double h_,int k){const g::Body::Skin cane{civ::Hull,P{.27,.18,.085}*(.8+.4*r(k)),{},.92};for(int i=0;i<18;++i){const double a=2*M_PI*i/18,t=a+.05;const P u{std::cos(a),0,std::sin(a)},o_{std::cos(t),0,std::sin(t)};b.rod(c+u*R,c+o_*(R*1.03)+P{0,h_*.62,0},.0055,cane);b.rod(c+o_*(R*1.03)+P{0,h_*.62,0},c+u*(R*.42)+P{0,h_,0},.0050,cane);}
                for(int l=0;l<7;++l){const double y=h_*(.03+.155*l),q=l<5?R*1.02:R*(1.02-.60*((.03+.155*l)-.62)/.38);P was;for(int i=0;i<=14;++i){const double a=2*M_PI*i/14;const P e=c+P{q*std::cos(a),y+.004*(i%2?1:-1),q*std::sin(a)};if(i)b.rod(was,e,.0055,cane);was=e;}}
                b.add(civ::Cylinder,c+P{0,.012,0},{R*.97,.010,R*.97},wood);};
            pot({-.62,0,.30},.255,.36,120);pot({-.08,0,.27},.235,.33,124);pot({-.36,.37,.27},.235,.33,128);
            crate({.62,0,.27},.30,.30,.22);for(int i=0;i<17;++i)floatAt({.42+.095*(i%5)+.02*(r(140+i)-.5),.28+.045*(i/10)+.015*r(160+i),.14+.13*(i/5%3)},{r(180+i)-.5,.25*(r(200+i)-.5),r(220+i)-.5},240+3*i);
            b.add(civ::Cylinder,{1.12,.15,.26},{.125,.15,.125},{civ::Hull,{.17,.19,.19},{},.45});b.add(civ::Cylinder,{1.12,.302,.26},{.115,.004,.115},{civ::Hull,{.02,.022,.022},{},.9});for(double y:{.04,.27})b.add(civ::Cylinder,{1.12,y,.26},{.1285,.006,.1285},iron);}
        b.close();thing.resize(b.solid.size(),-1);lo=b.lo;hi=b.hi;for(const Sail& q:sail){const P e=q.q.reach();lo={std::min(lo.x,q.q.c.x-e.x),std::min(lo.y,q.q.c.y-e.y),std::min(lo.z,q.q.c.z-e.z)};hi={std::max(hi.x,q.q.c.x+e.x),std::max(hi.y,q.q.c.y+e.y),std::max(hi.z,q.q.c.z+e.z)};}
    }
    // Paper: a trade's picture over its word, printed in one dark colour; corners torn off, rain marks. False where the paper is gone.
    bool printed(int k,P l,P half,double px,P& c)const{
        const Sheet& s=sheet[size_t(k)];const double n=civ::goods::n3(l.x/.05,l.y/.05,k*3.1,971);if(s.torn&&(l.x/half.x)*(k%2?1:-1)+l.y/half.y>1.05+.5*(n-.5))return false;
        const double S=std::min(half.x*1.5,half.y*1.05);double e=1e9;static const auto all=[]{std::vector<std::vector<civ::n2::Mark>> o;for(int i=0;i<28;++i)o.push_back(civ::n2::picture(i));return o;}();for(const auto& m:all[size_t(s.trade)])e=std::min(e,S*double(civ::n2::away(m,float(l.x/S),float((l.y-half.y*.38)/S))));
        static const auto words=[]{std::vector<civ::n2::Text> o;for(int i=0;i<28;++i)o.push_back(civ::n2::write(civ::n2::Script::Cord,civ::n2::tradeWord(i)));return o;}();const auto& w=words[size_t(s.trade)];const double T=std::min(half.x*1.6/w.w,half.y*.55);double f=1e9;for(const auto& m:w.marks)f=std::min(f,T*double(civ::n2::away(m,float(l.x/T+w.w/2),float((l.y+half.y*.82)/T))));
        const P paper=mixed(P{.56,.51,.41},P{.40,.33,.22},.8*civ::goods::n3(l.x/.09,l.y/.12,k*1.7,973)),ink[3]={{.05,.045,.05},{.30,.045,.03},{.04,.09,.17}};const double a=std::max(std::clamp(.5-(e-S*.030)/std::max(px,.0008),0.,1.),std::clamp(.5-(f-T*.045)/std::max(px,.0008),0.,1.));c=mixed(paper,ink[(s.trade+k)%3],.9*a);return true;}
    // A net gathered over a beam: diamonds of 42 mm, pulled long by its weight, twine of 2.4 mm in the front layer, the next layers darker in its shade. From far away their mean.
    void net(double x,double y,double px,int k,FormHit& h)const{
        const P twine=r(7)<.45?P{.105,.175,.150}:r(7)<.75?P{.235,.165,.095}:P{.30,.28,.23};double hide=1;P c{0,0,0};
        for(int l=0;l<3;++l){const double a=(x+.011*l+.25*k)/.026+.35*civ::goods::n3(x/.21,y/.33,k*2.1+l,981),e=(y+.017*l)/.050+.35*civ::goods::n3(x/.25,y/.30,k*2.1+l+7,982);const auto line=[&](double q){return part::cover((q-std::floor(q)-.5)*.023,.0026,px);};const double on_=1-(1-line(a+e))*(1-line(a-e));c=c+twine*(hide*on_*(1-.27*l));hide*=1-on_;}
        const double worn=.8+.4*civ::goods::n3(x/.16,y/.22,k*3.7,983);h.colour=(c+twine*(.22*hide))*worn;h.rough=.95;}
    static P mixed(P a,P b_,double t){return a+(b_-a)*t;}
    static P in(const Solid& q,P d){return {d.dot(q.u),d.dot(q.v),d.dot(q.w)};}static P back(const Solid& q,P d){return q.u*d.x+q.v*d.y+q.w*d.z;}
    bool trace(P o,P d,double from,double far,double pixel,FormHit& h)const override{return look(o,d,from,far,pixel,h,true);}
    bool look(P o,P d,double from,double far,double pixel,FormHit& h,bool bulbs)const{      // bulbs false: by day; only the embers glow
        g::Shine s;int i=-1;bool any=b.trace(o,d,from,far,pixel,s,i);double end=any?s.t:far;static const civ::Weather air{.45,.42,.5,.35,{.43,.335,.235}};
        const Sail* on=nullptr;civ::sag::Meet m,best;for(const Sail& q:sail){civ::sag::Meet e;if(civ::sag::meet(q.h,in(q.q,o-q.q.c),in(q.q,d),from,end,e)){end=e.t;best=e;on=&q;}}(void)m;
        if(on){const double px=end*pixel;const auto r_=civ::cloth::surface(on->h,on->q.mat,best.x,best.z,best.side,px,id%9973u+unsigned(on-sail.data()),air);h=FormHit{};h.t=end;h.flat=back(on->q,r_.s.flat);h.normal=back(on->q,r_.s.normal);h.colour=r_.s.colour;h.rough=r_.s.rough;if(kind==16)net(best.x,best.z,px,int(on-sail.data()),h);return true;}
        if(!any)return false;
        if(thing[size_t(i)]>=100){const Solid& q=b.solid[size_t(i)];const P l=in(q,o+d*s.t-q.c);P c;h=FormHit{};h.t=s.t;h.flat=h.normal=s.flat;h.rough=.95;if(printed(thing[size_t(i)]-100,l,q.h,s.t*pixel,c))h.colour=c;else h.colour=kind==10?P{.20,.13,.07}:P{.40,.36,.29};return true;}      // torn: board or paste shows
        if(thing[size_t(i)]>=0){const Solid& q=b.solid[size_t(i)];const auto f=civ::goods::surface(civ::goods::What(thing[size_t(i)]),q,o+d*s.t,s.flat,s.t*pixel/std::max(.15,std::abs(s.flat.dot(d))),id*31u+unsigned(i),air);h=FormHit{};h.t=s.t;h.flat=s.flat;h.normal=f.normal;h.colour=f.colour;h.rough=f.rough;return true;}
        if(i==ember){const P p=o+d*s.t;const double px=s.t*pixel,k=part::keep(.05,px),n=(civ::goods::n3(p.x/.035,p.y/.035+.02*time,p.z/.035,951)-.5)*k+.35*(civ::goods::n3(p.x/.012,p.y/.012,p.z/.012,952)-.5)*part::keep(.024,px),hot=part::soft(.45+2.4*n);s.glow=s.glow*(1.35*hot);s.colour=s.colour*.7+P{.32,.30,.28}*(.5*(1-hot));s.normal=(s.flat+P{n,0,-n}*.8).unit();}
        h=FormHit{};h.t=s.t;h.flat=s.flat;h.normal=s.normal;h.colour=s.colour;h.glow=bulbs||i==ember?s.glow:P{0,0,0};h.rough=s.rough;h.metal=s.metal;return true;}
    bool blocks(P o,P d,double from,double far,double)const override{
        civ::Hit h;h.t=far;if(b.tree->trace(o,d,from,h,true))return true;return others(o,d,from,far);}
    const civ::Tree* solids()const override{return b.tree.get();}
    bool others(P o,P d,double from,double far)const override{for(const Sail& q:sail){civ::sag::Meet e;if(civ::sag::meet(q.h,in(q.q,o-q.q.c),in(q.q,d),from,far,e))return true;}return false;}
    unsigned long long othersNear(P o,P d,double far,double r)const override{        // the box in which sag::meet looks for the cloth, wider by the cone
        unsigned long long all=0;for(size_t i=0;i<sail.size();++i){const Sail& q=sail[i];const auto h=q.h.still();const double m[3]={h.X,h.room(),h.Z};const P p=in(q.q,o-q.q.c),v=in(q.q,d);const double x[3]={p.x,p.y,p.z},y[3]={v.x,v.y,v.z};double a=0,b=far;
            for(int k=0;k<3;++k){const double w=(m[k]+r)*1.000001+1e-6;if(std::abs(y[k])<1e-12){if(std::abs(x[k])>w)b=-1;continue;}const double s=(-w-x[k])/y[k],e=(w-x[k])/y[k];a=std::max(a,std::min(s,e));b=std::min(b,std::max(s,e));}
            if(a<=b)all|=1ull<<std::min<size_t>(i,63);}
        return all;}
    bool othersOf(unsigned long long parts,P o,P d,double from,double far)const override{for(size_t i=0;i<sail.size();++i)if(parts>>std::min<size_t>(i,63)&1){const Sail& q=sail[i];civ::sag::Meet e;if(civ::sag::meet(q.h,in(q.q,o-q.q.c),in(q.q,d),from,far,e))return true;}return false;}
    std::vector<g::Spot> spots()const override{return lamp;}
    bool volume(P& a,P& c)const override{if(steam.empty())return false;a={1e9,1e9,1e9};c=a*-1.;for(const Steam& q:steam){const double R=q.r+.55*q.h*.5;a={std::min(a.x,q.at.x-R),std::min(a.y,q.at.y),std::min(a.z,q.at.z-R)};c={std::max(c.x,q.at.x+R),std::max(c.y,q.at.y+q.h),std::max(c.z,q.at.z+R)};}return true;}
    bool asks(P eye,double pixel)const override{return eye.size()*pixel<.25;}
    // Steam: thin drops that scatter the light of the stall's own bulbs, nothing else. Rises at .55 m/s, widens, tears.
    P air(P o,P d,double from,double far,double pixel)const override{
        P sum{0,0,0};for(const Steam& q:steam){
            const double wide=q.r+.275*q.h;double a=from,e=far;for(int k=0;k<3;++k){const double p=k==0?o.x-q.at.x:k==1?o.y-q.at.y-.5*q.h:o.z-q.at.z,v=k==0?d.x:k==1?d.y:d.z,m=k==1?.5*q.h:wide;if(std::abs(v)<1e-9){if(std::abs(p)>m)a=1e9;continue;}double x=(-m-p)/v,y=(m-p)/v;if(x>y)std::swap(x,y);a=std::max(a,x);e=std::min(e,y);}
            if(!(a<e))continue;constexpr int N=9;const double ds=(e-a)/N;for(int i=0;i<N;++i){
                const P p=o+d*(a+(i+.5)*ds)-q.at;const double u=p.y/q.h;if(u<=0||u>=1)continue;const double R=q.r+.275*p.y,sway=.10*u*std::sin(1.1*time-3.1*p.y+q.at.x*7),x=p.x-sway,z=p.z-.05*u*std::sin(.8*time-2.3*p.y),rr=(x*x+z*z)/(R*R);if(rr>=1)continue;
                const double px=(a+(i+.5)*ds)*pixel,rise=p.y-.55*time,k1=part::keep(.30,px),k2=part::keep(.11,px),n=.5+(civ::goods::n3(x/.16,rise/.22,z/.16,961)-.5)*k1+.55*(civ::goods::n3(x/.055,rise/.08,z/.055,962)-.5)*k2,dense=.55*q.dense*(1-rr)*(1-rr)*part::soft(u*7)*(1-u)*(1-u)*part::soft((n-.44-.16*u)*3.4);if(dense<=0)continue;
                for(const g::Spot& l:lamp){const P c=l.at-q.at-p;const double w=c.dot(c),t=std::sqrt(w),beam=part::soft((-(c.dot(l.aim))/t-l.edge)/(l.full-l.edge));if(beam<=0)continue;const double cs=-c.dot(d)/t,g_=.72,phase=(1-g_*g_)/(4*M_PI*std::pow(std::max(.02,1+g_*g_-2*g_*cs),1.5))*.7+.3/(4*M_PI);sum=sum+l.power*(M_PI*dense*phase*beam*ds/(w+l.size*l.size));}}}
        return sum;}
};
constexpr double lampScale=1.;                                      // the one factor for the lamps of plain and poor lanes, until Codex' common light scale is there
// Cables from wall to wall. Thinner than a pixel nearly everywhere, so they are given as thin layers with their true share of it: no broken lines, no crawling.
struct Wires final:Form,glow::Bright,g::Own {
    struct Bit {P a,b;double r;};std::vector<Bit> bit;std::vector<P> bulb;std::vector<g::Spot> lamp;P warm=g::even({1.,.60,.27});
    double L=4000,R=.021;
    Wires(unsigned seed,bool lit,bool pair=false){if(pair){R=.030;L=lampScale*100/(4*M_PI*M_PI*R*R);}      // pair: two bare bulbs of 100 lm
        const double span=(seed%1000u)*.1;const int id=int(seed/1000u%99991u);const int n=lit?1:2+int(3.99*rnd(id,1,971));lo={1e9,1e9,1e9};hi=lo*-1.;
        for(int k=0;k<n;++k){const double sag=(lit?.075:.03+.05*rnd(id,k,972))*span,y0=lit?0:.55*(rnd(id,k,973)-.5),y1=lit?.3*(rnd(id,k,974)-.5):.8*(rnd(id,k,974)-.5),z0=lit?0:.35*(rnd(id,k,975)-.5),z1=lit?0:1.6*(rnd(id,k,976)-.5),r=lit?.0045:.004+.006*rnd(id,k,977);constexpr int N=14;P was;
            const auto at=[&](double u){return P{span*(u-.5),y0+(y1-y0)*u-4*sag*u*(1-u),z0+(z1-z0)*u};};for(int i=0;i<=N;++i){const P p=at(double(i)/N);if(i)bit.push_back({was,p,r});was=p;lo={std::min(lo.x,p.x),std::min(lo.y,p.y),std::min(lo.z,p.z)};hi={std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};}
            if(lit){const int m=pair?2:std::max(3,int(span/.62));for(int i=0;i<m;++i)if(pair||rnd(id,i,978)>.06)bulb.push_back(at(pair?(i?.70:.30)+.08*(rnd(id,i,979)-.5):(i+.5)/m)-P{0,.055,0});
                // The bulbs at both ends hang a hand or two from the wall and light it there, so each is a source of its own; those between them, further from everything, go in three groups. Together exactly the light of all bulbs.
                const int all=int(bulb.size()),in=std::max(0,all-2);const auto source=[&](int from,int to){if(to<=from)return;g::Spot s;P c{0,0,0};for(int i=from;i<to;++i)c=c+bulb[size_t(i)];s.at=c*(1./(to-from));s.size=to-from==1?R:.25*(bulb[size_t(to)-1]-bulb[size_t(from)]).size();s.reach=to-from==1?9:24;s.power=warm*(L*M_PI*R*R*double(to-from)/250);lamp.push_back(s);};
                if(all)source(0,1);for(int k=0;k<3;++k)source(1+in*k/3,1+in*(k+1)/3);if(all>1)source(all-1,all);}}
        lo=lo-P{.05,.12,.05};hi=hi+P{.05,.05,.05};}
    bool trace(P,P,double,double,double,FormHit&)const override{return false;}bool blocks(P,P,double,double,double)const override{return false;}
    int veils(P o,P d,double from,double far,double pixel,FormVeil* out,int most)const override{
        int n=0;for(const Bit& q:bit){const P e=q.b-q.a,w=q.a-o;const double ee=e.dot(e),de=d.dot(e),dw=d.dot(w),ew=e.dot(w),D=ee-de*de;if(D<1e-12)continue;double u=(de*dw-ew)/D;if(u<0||u>=1)continue;const P c=q.a+e*u-o;const double t=c.dot(d);if(t<=from||t>=far)continue;const double off=(c-d*t).size(),px=std::max(1e-5,t*pixel),share=part::cover(off,2*q.r,px);if(share<=.004)continue;
            FormVeil v;v.t=t;v.share=share;v.flat=d*-1.;v.colour={.03,.03,.031};v.rough=.6;int i=n;if(n==most){if(out[n-1].t<=t)continue;--i;}else ++n;while(i>0&&out[i-1].t>t){out[i]=out[i-1];--i;}out[i]=v;}
        return n;}
    std::vector<g::Spot> spots()const override{return lamp;}
    bool volume(P& a,P& b)const override{if(bulb.empty())return false;a=lo;b=hi;return true;}
    P air(P o,P d,double from,double far,double pixel)const override{double s=0;for(const P& c:bulb){const P w=c-o;const double t=w.dot(d);if(t<=from||t>=far+.03)continue;const double px=t*pixel,off=(w-d*t).size();if(off>R+2*px)continue;s+=part::dot_(R,off,std::max(px,1e-5));}return warm*(s*L*g::unit_);}
};
// Lamps of plain and poor lanes (light/night-rules.md): door lamp, wall arm, bare bulbs on a wire. seed = number*1000 + lumens/10 of one bulb. Origin on the wall, y = 0 at the bulb, z to the street.
struct LaneLamp final:Form,glow::Bright,g::Own {
    g::Body b;std::vector<g::Spot> lamp;
    LaneLamp(unsigned seed,bool arm,bool low=false){                 // low: on a garden wall, its cable runs down behind the coping at once
        const int id=int(seed/1000u);const double lm=(seed%1000u)*10.,out=arm?.70:.25,q=arm?.050:.040,L=lampScale*lm/(4*M_PI*M_PI*q*q);const g::Body::Skin iron{civ::Dark},hood{civ::Hull,rnd(id,1,991)<.5?P{.055,.11,.09}:P{.16,.15,.13}};b.id=seed|1u;
        const P at{0,0,out},down{0,-1,0};const double up=arm?.34:.20;b.box({-.045,up-.09,0},{.045,up+.09,.010},iron);if(!low&&!arm)b.rod({0,up,-.27},{0,up,0},.016,iron);b.rod({0,up,0},{0,up+.03,out-.02},arm?.014:.010,iron);if(arm)b.rod({0,up-.07,.01},{0,up+.015,out*.55},.009,iron);b.rod({0,up+.03,out-.02},{0,.075,out},.009,iron);b.rod({0,.070,out},{0,.115,out},.026,iron);
        const double w=arm?.16:.125;Solid& h=b.add(civ::Curve,at+P{0,.045,0},{w,.055,w},hood,{0,1,0});const double k[8]={1,1,-.42,.06,0,0,.50,0};std::copy(k,k+8,h.s);
        const P warm=g::even({1.,.62,.30});b.add(civ::Oval,at,{q,q*1.1,q},{civ::Hull,{.8,.78,.7},warm*(L*g::unit_),.3});if(!low)b.cable({.02,up+.06,.006},{.02,up+.75,.006},.0,.005,iron);b.close();lo=b.lo;hi=b.hi;
        g::Spot s;s.at=at;s.aim=down;s.size=q+.02;s.edge=-.10;s.full=.35;s.reach=22;s.power=warm*(L*M_PI*q*q*1.8/250);lamp.push_back(s);}
    bool trace(P o,P d,double from,double far,double pixel,FormHit& h)const override{g::Shine s;int i=-1;if(!b.trace(o,d,from,far,pixel,s,i))return false;h=FormHit{};h.t=s.t;h.flat=s.flat;h.normal=s.normal;h.colour=s.colour;h.glow=s.glow;h.rough=s.rough;h.metal=s.metal;return true;}
    bool blocks(P o,P d,double from,double far,double)const override{civ::Hit h;h.t=far;return b.tree->trace(o,d,from,h,true);}
    const civ::Tree* solids()const override{return b.tree.get();}
    std::vector<g::Spot> spots()const override{return lamp;}
    bool volume(P&,P&)const override{return false;}bool asks(P,double)const override{return false;}P air(P,P,double,double,double)const override{return {0,0,0};}
};
template<int K> std::shared_ptr<const Form> beside(unsigned seed,double t){return std::make_shared<Stall>(K,seed/1000u,t,Stall::Beside{(seed%1000u)*.01});}
template<int K> std::shared_ptr<const Form> stall(unsigned seed,double t){return std::make_shared<Stall>(K,seed,t);}
inline Make maker(const std::string& name){
    if(name.size()==6&&name.compare(0,5,"side-")==0&&name[5]>='0'&&name[5]<='9'){static const Make by[10]={&beside<0>,&beside<1>,&beside<2>,&beside<3>,&beside<4>,&beside<5>,&beside<6>,&beside<7>,&beside<8>,&beside<9>};return by[name[5]-'0'];}      // seed = number*1000 + height of the wall in cm
    static const Make all[5]={&stall<0>,&stall<1>,&stall<2>,&stall<3>,&stall<4>};if(name.size()==7&&name.compare(0,6,"stall-")==0&&name[6]>='0'&&name[6]<'5')return all[name[6]-'0'];
    if(name=="doorlamp")return [](unsigned s,double)->std::shared_ptr<const Form>{return std::make_shared<LaneLamp>(s,false);};if(name=="sidelamp")return [](unsigned s,double)->std::shared_ptr<const Form>{return std::make_shared<LaneLamp>(s,false,true);};if(name=="wallarm")return [](unsigned s,double)->std::shared_ptr<const Form>{return std::make_shared<LaneLamp>(s,true);};
    if(name=="wires")return [](unsigned s,double)->std::shared_ptr<const Form>{return std::make_shared<Wires>(s,false);};if(name=="barewire")return [](unsigned s,double)->std::shared_ptr<const Form>{return std::make_shared<Wires>(s,true,true);};if(name=="festoon")return [](unsigned s,double)->std::shared_ptr<const Form>{return std::make_shared<Wires>(s,true);};return nullptr;}
}
