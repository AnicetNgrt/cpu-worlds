#pragma once
#include "../../structure/nature-on.hpp"
// Things on the squares of the plan (a3639a1326dc77e16: place-squares.txt). Origin = middle of the foot, x across, z the way it faces. Nothing leaves its room:
//   well 1.8 x 1.8 x 2.6   fountain 3.6 x 3.6 x 2.4   monument 2.2 x 2.2 x 4.5   bench 1.8 x .55 x .8   loading 5 x 2.6 (loading-s 3.4 x 2.6), flat   cart 2.4 x 1.8 x 2.5   goods 2.4 x 1.6 x 1.5   trough 4.4 x 2.1 x .7
// Names: KIND-AGE, age = building period of the square, 0 the oldest. Seed = NUMBER of the plan. Stones are laid one by one and differ in size and tone; the older, the more worn.
#include "wares.hpp"
#include "../n2/script.hpp"
namespace civcity::market {
// Cut stone: rounded and chipped edges, marks of the chisel, crystals, clouds, damp at the foot, moss in what stays wet, lichen on the old ones.
inline void carved(const civ::Solid& q,P p,P n,double px,int age,unsigned id,civ::glow::Shine& s){
    using namespace civ::skin;const P d=p-q.c;const double x[3]={d.dot(q.u),d.dot(q.v),d.dot(q.w)},h[3]={q.h.x,q.h.y,q.h.z},m[3]={n.dot(q.u),n.dot(q.v),n.dot(q.w)};const P axis[3]={q.u,q.v,q.w};
    int k=0;for(int i=1;i<3;++i)if(std::abs(m[i])>std::abs(m[k]))k=i;const int i=(k+1)%3,j=(k+2)%3;const bool box=q.kind==civ::Box,round_=q.kind==civ::Cylinder&&k!=1;const double turn=rnd(int(id%9973u),7,1601)*40;
    double a=x[i]+turn,b=x[j]+turn*.7;P A=axis[i],B=axis[j];if(round_||(!box&&k!=1)){a=std::atan2(x[2],x[0])*std::max(h[0],.02)+turn;b=x[1]+turn*.7;B=axis[1];A=n.cross(B).unit()*-1.;}
    const double old=1-age/4.;const auto high=[&](double u,double v){return .0016*(noise(u/.011+.8*noise(u/.05,v/.05,1602),v/.085,1603)-.5)*keep(.022,px)*(1.2-.6*old)+(.004+.005*old)*grain(u,v,.11,4,px,1604);};
    const double e=std::max(.0008,.5*px);double sa=-(high(a+e,b)-high(a-e,b))/(2*e),sb=-(high(a,b+e)-high(a,b-e))/(2*e);double edge=1e9;
    if(box){const double r=(.010+.014*old)*(.55+.9*noise((x[i]+x[j])/.05+turn,(x[i]-x[j])/.05,1605));for(int w=0;w<2;++w){const int c=w?j:i;const double g=h[c]-std::abs(x[c]);edge=std::min(edge,g);if(h[c]>r*1.5){const double t=std::clamp(1-g/r,0.,1.)*keep(.05,px);(w?sb:sa)+=(x[c]>0?1:-1)*t*t*1.1;}}}
    const double lean=std::hypot(sa,sb);if(lean>1.5){sa*=1.5/lean;sb*=1.5/lean;}s.normal=(n+A*sa+B*sb).unit();
    P c=s.colour*(1+.55*(noise(a/.0045,b/.0045,1610)-.5)*keep(.009,px)+.38*(noise(a/.0021,b/.0021,1611)-.5)*keep(.0042,px)+.45*grain(a,b,.34,4,px,1612));
    const double warm=noise(a/.5,b/.4,1620)*keep(.9,px)+.5*(1-keep(.9,px));c={c.x*(1+.12*(warm-.5)),c.y,c.z*(1-.16*(warm-.5))};
    if(edge<.03)c=c*(1+.22*std::exp(-edge/.007)*keep(.03,px));                    // rubbed edges are paler
    const double low=std::exp(-std::max(0.,p.y)/.16),wet=low*(.4+.9*noise(a/.23,b/.4,1621));c=c*(1-.34*std::min(1.,wet));
    const double kk=keep(.10,px),green=std::clamp((noise(a/.16,b/.13,1622)*.55+noise(a/.035,b/.03,1623)*.45*kk+.225*(1-kk)+.38*low+.22*old+(n.y>.6?.05:0)-.86)*4,0.,1.);c=civ::skin::mix(c,P{.075,.095,.038},civ::nature::grownToo()*.75*green);
    if(age<2)for(int l=0;l<2;++l){const double C=l?.021:.055,f=keep(1.6*C,px);if(f<=0)continue;const int u=int(std::floor(a/C)),v=int(std::floor(b/C));if(rnd(u,v,1630+l)>.20*(.4+1.6*noise(a/.6,b/.5,1632)))continue;const double R=.18+.26*rnd(u,v,1633+l),r=std::hypot(a/C-u-.5,b/C-v-.5)+.10*(noise(a/(.2*C),b/(.2*C),1635)-.5);const double t=std::clamp((R-r)*C/std::max(.0015,px)+.5,0.,1.);c=civ::skin::mix(c,rnd(u,v,1636)<.75?P{.36,.385,.30}:P{.40,.27,.08},civ::nature::grownToo()*.62*t*f);}
    s.colour={std::clamp(c.x,.004,.9),std::clamp(c.y,.004,.9),std::clamp(c.z,.004,.9)};
}
struct Thing final:Form,civ::glow::Own {
    using Skin=g::Body::Skin;g::Body b;unsigned id;int age;static constexpr double pi=3.14159265358979;
    double r(int k)const{return rnd(int(id%99991u),k,1501);}
    Skin stone(int k,double light=1)const{static const P tones[4]={{.30,.27,.22},{.25,.245,.235},{.34,.30,.235},{.27,.235,.20}};const P c=tones[size_t(r(1)*3.99)]*(light*(.86+.26*r(k)));return {civ::Hull,c,{},age==0?.7801:.8801};}                       // these two values mark stone, see carved()
    Skin water()const{return {civ::Hull,{.022,.034,.032},{},.04};}
    Skin wood{civ::Timber},iron{civ::Dark},bronze{civ::Bronze},copper{civ::Copper};
    // Ring of single stones between two radii, joints 6 mm; upright blocks turned to the middle
    void ring(double R0,double R1,double y0,double y1,int n,int salt,double turn=0,double light=1){
        const double m=(R0+R1)/2;for(int i=0;i<n;++i){const double a=2*pi*(i+turn)/n,half=m*std::tan(pi/n)-.003-.004*r(salt+i);const P out{std::cos(a),0,std::sin(a)};const double wear=(age<2?.010:.004)*r(salt+i+50);b.add(civ::Box,out*m+P{0,(y0+y1)/2-wear/2,0},{half,(y1-y0)/2-wear/2,(R1-R0)/2-.004*r(salt+i+90)},stone(salt+i,light),{0,1,0},{-out.z,0,out.x});}}
    void disc(P c,double R,double h,Skin k){b.add(civ::Cylinder,c+P{0,h/2,0},{R,h/2,R},k);}
    void write(P at,double wide,double high,Skin k,int salt){          // cut or cast letters on a face that looks to +z
        const auto t=civ::n2::write(civ::n2::Script::Frames,civ::n2::invent(uint64_t(id)*31+uint64_t(salt)));const double h=std::min(high,wide/t.w);
        for(const auto& e:t.marks){if(e.arc)continue;const auto m=civ::n2::turned(e);const P p{at.x+(m.ax-t.w/2)*h,at.y+(m.ay-.5)*h,at.z},q{at.x+(m.bx-t.w/2)*h,at.y+(m.by-.5)*h,at.z};const P d=q-p;const double l=d.size();if(l<1e-6)continue;b.add(civ::Box,(p+q)*.5,{l/2+h*.035,h*.035,.004},k,{-d.y/l,d.x/l,0},d*(1/l));}}
    void well(){
        ring(.60,.86,0,.10,12,100,.5,.92);ring(.46,.66,.10,.44,11,200);ring(.46,.655,.446,.78,12,300,.5);ring(.43,.70,.786,.90,10,400,.25,1.06);disc({0,.05,0},.47,.12,water());
        const int kind=age>=3?2:int(r(2)*2.99);
        if(kind==2){                                                       // a cast hand pump on a plank lid, spout over a pail
            for(int i=0;i<6;++i)b.box({-.56+.19*i,.90,-.52+.06*std::abs(i-2.5)},{-.56+.19*i+.18,.945,.52-.06*std::abs(i-2.5)},wood);b.add(civ::Cylinder,{0,1.30,0},{.075,.36,.075},iron);b.add(civ::Cylinder,{0,1.70,0},{.10,.05,.10},iron);b.add(civ::Oval,{0,1.77,0},{.085,.06,.085},iron);b.rod({0,1.42,.05},{0,1.40,.36},.030,iron);b.rod({0,1.40,.36},{0,1.33,.40},.030,iron);
            b.rod({0,1.72,-.05},{.05,1.92,-.12},.014,iron);b.rod({.05,1.92,-.12},{.10,1.18,-.44},.014,iron);disc({0,.945,.36},.12,.20,{civ::Hull,{.30,.31,.31},{},.4});return;}
        for(int e:{-1,1}){if(kind)b.box({e*.74-.055,.0,-.055},{e*.74+.055,2.12,.055},wood);else b.rod({e*.74,0,0},{e*.74,2.12,0},.028,iron);}
        b.rod({-.80,1.62,0},{.80,1.62,0},.055,wood);b.rod({.80,1.62,0},{.86,1.62,0},.016,iron);b.rod({.86,1.62,0},{.86,1.36,.04},.014,iron);b.rod({.86,1.36,.04},{.78,1.36,.04},.014,wood);for(int i=0;i<7;++i)b.rod({-.12+.034*i,1.62,-.058},{-.12+.034*i,1.62,.058},.066,{civ::Hull,{.33,.26,.16},{},.96});
        b.rod({.05,1.60,.06},{.05,1.16,.06},.009,{civ::Hull,{.33,.26,.16},{},.96});b.add(civ::Cylinder,{.05,1.02,.06},{.12,.115,.12},wood);for(double y:{.95,1.10})b.add(civ::Cylinder,{.05,y,.06},{.124,.009,.124},iron);P was{-.07,1.13,.06};for(int i=1;i<=8;++i){const double a=pi*i/8;const P c{.05-.12*std::cos(a),1.13+.10*std::sin(a),.06};b.rod(was,c,.005,iron);was=c;}
        if(kind){for(int e:{-1,1})for(int i=0;i<5;++i){const double u=.06+.135*i;b.add(civ::Box,{0,2.44-.60*u,e*u},{.88,.010,.078},i%2?wood:Skin{civ::Hull,{.17,.14,.11},{},.9},P{0,1,e*.60}.unit(),{1,0,0});}for(int e:{-1,1})for(int f:{-1,1})b.rod({e*.74,2.12,0},{e*.74,2.10,f*.52},.022,wood);b.rod({-.88,2.47,0},{.88,2.47,0},.022,iron);for(int e:{-1,1})b.rod({e*.74,2.10,0},{e*.74,2.46,0},.03,wood);}
        else{P q{-.74,2.12,0};for(int i=1;i<=12;++i){const double a=pi*i/12;const P c{-.74*std::cos(a),2.12+.36*std::sin(a),0};b.rod(q,c,.026,iron);q=c;}}
    }
    void fountain(){
        const int n=age>=3?12:r(2)<.5?16:14;const double fit=.955*std::cos(pi/n);ring(1.50*fit,1.76*fit,0,.12,n*2,100,0,.9);ring(1.38*fit,1.62*fit,.12,.46,n,200,.5);ring(1.34*fit,1.70*fit,.465,.565,n,300,0,1.06);      // the corners of the few-sided basins stay in the room too
        disc({0,.04,0},1.42*fit,.34,water());
        const int kind=int(r(3)*2.99);const int jets=kind==1?3:4;
        const auto fall=[&](P from,P push,double to){P was=from;for(int i=1;i<=9;++i){const double t=i/9.*std::sqrt(2*(from.y-to)/9.81);const P c=from+push*t-P{0,4.905*t*t,0};b.rod(was,c,.0075-.0025*i/9,{civ::Hull,{.30,.34,.34},{},.05});was=c;}};
        if(kind<2){for(int i=0;i<4;++i){const double R=.26-.02*i;b.add(civ::Cylinder,{0,.38+.21*i+.10,0},{R,.103,R},stone(500+i));}
            disc({0,1.22,0},.30,.05,stone(520));disc({0,1.27,0},.62,.09,stone(521,1.05));disc({0,1.345,0},.57,.02,water());b.add(civ::Cylinder,{0,1.62,0},{.10,.27,.10},stone(530));
            if(kind)b.add(civ::Oval,{0,2.05,0},{.20,.22,.20},age>1?copper:bronze);else{b.add(civ::Cylinder,{0,1.92,0},{.16,.03,.16},bronze);for(int i=0;i<3;++i){const double a=2*pi*i/3;b.rod({.05*std::cos(a),1.94,.05*std::sin(a)},{.15*std::cos(a),2.16,.15*std::sin(a)},.014,bronze);b.add(civ::Oval,{.15*std::cos(a),2.19,.15*std::sin(a)},{.045,.055,.045},bronze);}}
            for(int i=0;i<jets;++i){const double a=2*pi*(i+.5)/jets;const P o{std::cos(a),0,std::sin(a)};b.rod(o*.55+P{0,1.31,0},o*.70+P{0,1.30,0},.020,bronze);fall(o*.70+P{0,1.295,0},o*.55,.385);}}
        else{b.box({-.36,.10,-.36},{.36,1.02,.36},stone(500));b.box({-.42,1.02,-.42},{.42,1.12,.42},stone(501,1.06));b.box({-.26,1.12,-.26},{.26,1.92,.26},stone(502));b.box({-.32,1.92,-.32},{.32,2.02,.32},stone(503,1.06));b.add(civ::Oval,{0,2.12,0},{.13,.13,.13},stone(504));write({0,1.52,.264},.44,.20,bronze,3);
            for(int i=0;i<4;++i){const double a=pi*i/2;const P o{std::cos(a),0,std::sin(a)};b.rod(o*.35+P{0,.86,0},o*.52+P{0,.84,0},.022,bronze);b.add(civ::Cylinder,o*.365+P{0,.86,0},{.075,.010,.075},bronze,o,{0,1,0});fall(o*.52+P{0,.83,0},o*.7,.385);}}
    }
    void monument(){
        for(int i=0;i<3;++i){const double R=1.04-.20*i,y=.16*i;const int n=3;for(int a=0;a<n;++a)for(int c=0;c<n;++c)if(i==0||a!=1||c!=1||i==2){const double w=2*R/n;b.box({-R+w*a+.003,y,-R+w*c+.003},{-R+w*(a+1)-.003,y+.158-.006*r(100+i*9+a*3+c),-R+w*(c+1)-.003},stone(100+i*9+a*3+c,.95));}b.box({-R+.05,y,-R+.05},{R-.05,y+.14,R-.05},stone(130+i));}
        const int kind=int(r(2)*3.99);const double y=.478;
        if(kind==0){b.add(civ::Box,{.02,y+1.30,0},{.30,1.32,.19},stone(200),{.02,1,-.015});b.add(civ::Box,{-.03,y+2.72,.0},{.23,.16,.15},stone(200),{.16,1,.05});for(int i=0;i<4;++i)b.box({-.31+.025*i,y+.95+.16*i,.185},{.30-.03*i,y+.975+.16*i,.197},iron);write({0,y+1.95,.198},.46,.22,iron,5);}      // a boulder set upright, with counting cuts
        else if(kind==1){for(int i=0;i<3;++i){const double x=-.40+.40*i,h=2.9+.5*r(210+i)-(i==1?0:.4);b.box({x-.195,y,-.035},{x+.195,y+h,.035},{civ::Plate,i==0?P{.40,.41,.38}:i==1?P{.36,.17,.09}:P{.30,.34,.34}});for(int j=0;j<int(h/.34);++j)for(int e:{-1,1})b.add(civ::Oval,{x+e*.165,y+.18+.34*j,.036},{.018,.018,.010},iron);}for(double q:{.5,1.9}){b.box({-.64,y+q,-.085},{.64,y+q+.08,-.035},iron);}for(int e:{-1,1})b.rod({e*.4,y+1.95,-.08},{e*.4,y,-.52},.030,iron);write({0,y+1.35,.040},1.0,.30,bronze,5);}      // three plates of the ship that brought them
        else if(kind==2){b.box({-.36,y,-.36},{.36,y+.62,.36},stone(220));b.box({-.42,y+.62,-.42},{.42,y+.70,.42},stone(221,1.06));for(int i=0;i<4;++i){const double R=.22-.012*i;b.add(civ::Cylinder,{0,y+.98+.56*i,0},{R,.278,R},stone(225+i));}b.add(civ::Cylinder,{0,y+3.00,0},{.27,.06,.27},stone(230,1.06));b.add(civ::Oval,{0,y+3.32,0},{.24,.24,.24},copper);b.rod({0,y+3.5,0},{0,y+3.90,0},.012,bronze);write({0,y+.32,.364},.58,.26,bronze,5);}      // a column with the sun
        else{b.box({-.46,y,-.34},{.46,y+.80,.34},stone(240));b.box({-.52,y+.80,-.40},{.52,y+.88,.40},stone(241,1.06));const double q=y+.88;b.rod({0,q,0},{0,q+1.9,0},.055,iron);b.rod({-.42,q+1.62,0},{.42,q+1.62,0},.036,iron);P was{-.62,q+.62,0};for(int i=1;i<=10;++i){const double a=pi*(1+i/10.);const P c{.62*std::cos(a),q+.62+.52*std::sin(a),0};b.rod(was,c,.050,iron);was=c;}for(int e:{-1,1})b.add(civ::Box,{e*.60,q+.70,0},{.11,.018,.075},iron,P{e*.75,1,0});P w2{.10,q+2.0,0};for(int i=1;i<=10;++i){const double a=2*pi*i/10;const P c{.10*std::cos(a),q+2.0+.10*std::sin(a),0};b.rod(w2,c,.017,iron);w2=c;}write({0,y+.42,.344},.74,.30,bronze,5);}      // a ship's anchor
    }
    void bench(){
        const int kind=age==0?(r(2)<.6?1:2):int(r(2)*3.99);
        if(kind==1){for(int e:{-1,1})b.box({e*.58-.12,0,-.19},{e*.58+.12,.36,.19},stone(100+e));b.box({-.89,.36,-.235},{.89,.46,.235},stone(103,1.05));}
        else if(kind==2){for(int e:{-1,1})b.box({e*.55-.15,-.02,-.16},{e*.55+.15,.32,.16},stone(110+e));b.add(civ::Box,{0,.385,0},{.88,.065,.19},wood,{0,1,0});}
        else{const double back=.20;for(int e:{-1,1}){const double x=e*.68;b.rod({x,0,.20},{x,.42,.17},.016,iron);b.rod({x,0,-.22},{x,.42,-.15},.016,iron);b.rod({x,.42,.19},{x,.42,-.17},.016,iron);b.rod({x,.42,-.15},{x,.79,-.15-.27*back},.016,iron);if(kind==3){b.rod({x,.42,.17},{x,.60,.15},.013,iron);b.rod({x,.60,.17},{x,.60,-.17},.016,iron);}}
            for(int i=0;i<4;++i)b.box({-.88,.436,-.155+.094*i},{.88,.462-.004*r(120+i),-.155+.094*i+.084},wood);for(int i=0;i<3;++i){const double y=.53+.10*i;b.add(civ::Box,{0,y,-.128-back*(y-.42)*.72},{.88,.041,.012},wood,P{0,1,-.2});}}
    }
    void loading(bool small){                                          // a border of pale setts let into the paving, worn away where the wheels cross it; heavier stones at the corners
        const double X=small?1.59:2.39,Z=1.19;const auto line=[&](P a,P e,int salt){const P d=e-a;const double l=d.size();const int n=int(l/.155);const P u=d*(1/l);for(int i=1;i<n;++i){const double t=(i+.5)/(n+1);if(r(salt+i)<.10+.05*(3-std::min(age,3)))continue;const double w=.066+.008*r(salt+i+200);b.add(civ::Box,a+d*t+P{0,.003+.004*r(salt+i+300),0},{w,.006,.048},stone(salt+i,1.30),{0,1,0},u);}};
        line({-X,0,-Z},{X,0,-Z},1000);line({-X,0,Z},{X,0,Z},2000);line({-X,0,-Z},{-X,0,Z},3000);line({X,0,-Z},{X,0,Z},4000);for(int e:{-1,1})for(int f:{-1,1})b.box({e*X-.10+(e>0?-.0:0),-.01,f*Z-.10},{e*X+.10-(e>0?.08:0)+(e<0?0:0),.013,f*Z+.10-(f>0?.08:0)},stone(4500+e*2+f,1.1));
    }
    void trough(){
        const double X=1.55,Z=.42;for(int k=0;k<4;++k){const double w=2*X/4;for(int e:{-1,1})b.box({-X+w*k+.003,0,e>0?Z-.13:-Z},{-X+w*(k+1)-.003,.56-.012*r(100+k*2+e),e>0?Z:-Z+.13},stone(110+k*2+e));}for(int e:{-1,1})b.box({e>0?X:-X-.14,0,-Z},{e>0?X+.14:-X,.58,Z},stone(130+e));b.box({-X,.0,-Z+.13},{X,.44,Z-.13},water());
        for(int i=0;i<13;++i)for(int e:{-1,1})if(r(200+i*2+e)>.12)b.box({-2.02+.31*i,-.01,e>0?.50:-.92},{-2.02+.31*i+.298,.012+.006*r(230+i*2+e),e>0?.92:-.50},stone(260+i*2+e,.92));
        b.rod({-X-.02,.0,-.30},{-X-.02,.66,-.30},.020,iron);b.rod({-X-.02,.66,-.30},{-X+.22,.64,-.22},.018,bronze);
    }
    void goods(){                                                      // a load waiting: bales under a cloth, sacks, crates with cord
        const int kind=int(r(2)*2.99);for(int i=0;i<5;++i)b.box({-1.12,.09,-.62+.25*i},{1.12,.12,-.62+.25*i+.20},wood);for(double x:{-1.0,0.,1.0})b.box({x-.05,0,-.62},{x+.05,.09,.58},wood);
        if(kind==0){for(int l=0;l<2;++l)for(int i=0;i<3-l;++i)for(int f:{-1,1}){const double x=-.74+.74*i+.37*l,y=.12+.42*l;b.box({x-.35,y,f*.29-.27},{x+.35,y+.40,f*.29+.27},{civ::Hull,P{.30,.25,.15}*(.85+.3*r(300+l*9+i*2+f)),{},.97});for(double q:{-.18,.18})b.box({x+q-.012,y-.002,f*.29-.274},{x+q+.012,y+.405,f*.29+.274},{civ::Hull,{.12,.10,.07},{},.9});}}
        else if(kind==1){int k=0;for(int l=0;l<3;++l)for(int i=0;i<4-l;++i)for(int f=0;f<2-l/2;++f){const double x=-.78+.52*i+.26*l,z=l==2?0:-.28+.56*f,q=.05*(r(320+k)-.5);b.add(civ::Oval,{x+q,.25+.215*l,z},{.265,.135,.24},{civ::Hull,P{.40,.35,.26}*(.82+.3*r(340+k)),{},.97});b.add(civ::Oval,{x+q+.25,.27+.215*l,z},{.045,.05,.05},{civ::Hull,{.30,.25,.17},{},.97});++k;}}
        else{const double w[3]={.52,.44,.60};double x=-1.10;for(int i=0;i<3;++i){double y=.12;const int n=1+int(r(360+i)*2.6);for(int j=0;j<n;++j){const double h=.36+.07*r(370+i*4+j),in=.03*j;b.box({x+in,y,-.50+in},{x+w[i]*1.28-in,y+h,.48-in},wood);for(double y_:{.33,.66})b.box({x+in-.002,y+h*y_-.004,-.502+in},{x+w[i]*1.28-in+.002,y+h*y_+.004,.482-in},{civ::Hull,{.035,.028,.02},{},.95});for(double q:{.2,.8})b.box({x+in-.006+q*(w[i]*1.28-2*in)-.016,y-.002,-.507+in},{x+in+q*(w[i]*1.28-2*in)+.016,y+h+.004,.487-in},iron);y+=h+.004;if(y>1.05)break;}x+=w[i]*1.28+.04;}}
    }
    Thing(int kind,int age_,unsigned seed):id(seed),age(age_){
        b.id=seed;switch(kind){case 0:well();break;case 1:fountain();break;case 2:monument();break;case 3:bench();break;case 4:loading(false);break;case 5:loading(true);break;case 6:trough();break;default:goods();}b.close();lo=b.lo;hi=b.hi;}
    bool trace(P o,P d,double from,double far,double pixel,FormHit& h)const override{g::Shine s;int which=0;if(!b.trace(o,d,from,far,pixel,s,which))return false;if(const double k=b.skin[size_t(which)].rough;k==.7801||k==.8801)carved(b.solid[size_t(which)],o+d*s.t,s.flat,std::max(1e-5,s.t*pixel/std::max(.15,std::abs(s.flat.dot(d)))),age,id+unsigned(which)*131u,s);h=FormHit{};h.t=s.t;h.flat=s.flat;h.normal=s.normal;h.colour=s.colour;h.rough=s.rough;h.metal=s.metal;return true;}
    bool blocks(P o,P d,double from,double far,double)const override{civ::Hit h;h.t=far;return b.tree->trace(o,d,from,h,true);}
    const civ::Tree* solids()const override{return b.tree.get();}
};
template<int K,int A> std::shared_ptr<const Form> thingOf(unsigned seed,double){
    static std::map<unsigned,std::shared_ptr<const Form>> made;static std::mutex gate;std::lock_guard<std::mutex> hold(gate);auto& f=made[seed];if(!f)f=std::make_shared<Thing>(K,A,seed);return f;}
template<int T> std::shared_ptr<const Form> cartOf(unsigned seed,double){return wares::form({T,wares::Cart,int(seed%8u)});}
template<size_t... T> const std::array<Make,28>& carts(std::index_sequence<T...>){static const std::array<Make,28> all={{&cartOf<int(T)>...}};return all;}
// name: well-0 .. well-3, and so on; cart-TRADE (0..27): a handcart, seed chooses its goods
// stillstall-K: a stall for the squares of a whole town, made once per seed: cloth and steam stand still
template<int K> std::shared_ptr<const Form> stillStall(unsigned seed,double){static std::map<unsigned,std::shared_ptr<const Form>> made;static std::mutex gate;std::lock_guard<std::mutex> hold(gate);auto& f=made[seed];if(!f)f=std::make_shared<Stall>(K,seed,0.);return f;}
inline Make things(const std::string& name){
    if(name.size()==12&&name.compare(0,11,"stillstall-")==0&&name[11]>='0'&&name[11]<'5'){static const Make by[5]={&stillStall<0>,&stillStall<1>,&stillStall<2>,&stillStall<3>,&stillStall<4>};return by[name[11]-'0'];}
    static const char* const kinds[8]={"well","fountain","monument","bench","loading","loading-s","trough","goods"};const size_t cut=name.rfind('-');if(cut==std::string::npos)return nullptr;const std::string kind=name.substr(0,cut);const int age=std::clamp(std::atoi(name.c_str()+cut+1),0,3);
    if(kind=="cart"){const int trade=std::clamp(std::atoi(name.c_str()+cut+1),0,27);return carts(std::make_index_sequence<28>{})[size_t(trade)];}
#define KIND(K) {&thingOf<K,0>,&thingOf<K,1>,&thingOf<K,2>,&thingOf<K,3>}
    static const Make all[8][4]={KIND(0),KIND(1),KIND(2),KIND(3),KIND(4),KIND(5),KIND(6),KIND(7)};
#undef KIND
    for(int k=0;k<8;++k)if(kind==kinds[k])return all[k][age];return nullptr;}
}
