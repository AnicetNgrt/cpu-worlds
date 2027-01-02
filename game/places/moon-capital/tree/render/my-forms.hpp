#pragma once
#include <atomic>
// civ/moon: the capital at the upper end of the elevator, on Cinder. One tree of instanced parts:
//   lot 10 m < valley under glass 0.25 to 2 km < island 7 to 42 km < city 230 km; towers of eight kinds, hanging towers to 6 km. See moon-land.inc.
// Origin: ground at the anchor; x east, y up, z north; already bent with the planet (radius 1,427.67 km), so it is placed as a flat thing.
// FAR FORM ONLY. It never shows a window: where a storey is finer than a pixel its walls have the mean colour of wall and glass, nearer they are bare.
// Nearer than about 2 km the houses of the kit have to stand there instead; so far they do in one quarter (moon/quarter.py). No light of its own.
#include "civ-lampvalue.hpp"
#include "civ-form.hpp"
#include "civ-piece.hpp"
#include "civ-lampray.hpp"
#include "civ/structure/steps.hpp"
#include "moon-ground.hpp"
#include "farmean.hpp"
#include "moon-soil.hpp"
#include "moon-field.hpp"
#include <immintrin.h>
#include <array>
#include <functional>
#include <set>
#include <queue>
#include <chrono>
#include <map>
#include <mutex>
namespace civcity { namespace my {
using civ::Build;using civ::Dice;using civ::Forest;using civ::Solid;using civ::Sec;using civ::Copy;
constexpr double T=2*M_PI,moonR=1427666;
enum Stuff {Rib=100,Bone,Ochre_,Rose_,Slate,Vault,Cable,Deck,Verd,Dust,Garden,Solar,Heat,Beacon,Water,Mirror,Glim,Soil,Clay,SolarOld,Plate_,LandPale,LandClay,LandGrey,RoadLit,YardLit,Flood,MainLit,WhiteMark};               // own numbers, never the kit's
inline double rnd(int a,int b,int c){unsigned h=unsigned(a)*0x9e3779b1u^unsigned(b)*0x85ebca6bu^unsigned(c)*0xc2b2ae35u;h^=h>>15;h*=0x2c1b3c6du;h^=h>>13;h*=0x297a2d39u;h^=h>>16;return h/4294967296.;}
struct City final:Form {
    Forest f=Forest::noEight(),g=Forest::noEight(),shade=Forest::noEight();bool narrow=true;      // shade: see shades()
    int ropes=-1;Build rope;                                                     // g: all cables, see veils()
    std::vector<double> wide;std::vector<int> usual;int root=-1;
    std::vector<int> quarter,hung;
    struct Isle {P c;double r,a,turn,sx;P top,knot;std::vector<P> head;double step=0;int n=0;std::vector<float> near,up,base;std::vector<float> crowd;struct Hall {double x,z,r,lux;bool closed;double foot=0,high=0;int use=2;double cx=0,cz=0,ax=0,az=0;};std::vector<Hall> hall;std::vector<std::vector<int>> where,lit;int wide=0;struct Beam {float x,y,z,cd,r;bool flood;};std::vector<Beam> beam;std::vector<int> beamFrom,beamIn;int beamWide=0;std::shared_ptr<moonfield::Field> field;};std::vector<Isle> isle;
    // ---- parts
    static int skin(Dice& d){const double q=d.of(0,1);return q<.5?Bone:q<.68?Ochre_:q<.8?Rose_:Slate;}
    // A body of some lobes round a hall of glass. up=1 stands, up=-1 hangs. Collars tie the lobes; each lobe ends at its own height.
    int spire(Dice& d,double H,double R,int up,int way){
        if(way)return spire2(d,H,R,up,way);Build b;const int n=3+int(d.of(0,2.99));const double tw=d.of(-.5,.5),lean=d.of(-.04,.04)*H;const int m=skin(d),floors=std::max(3,int(H/d.of(150,260)));
        const auto lift=[&](double t){return up*H*t;};const auto shrink=[&](double t){return up>0?1-.62*std::pow(t,1.5):1-.86*std::pow(t,1.15);};
        const auto put=[&](double t0,double t1,double x0,double z0,double r0,double x1,double z1,double r1,int mat,double spin){
            double y0=lift(t0),y1=lift(t1);Sec a{x0,z0,r0,r0*.8,r0*.36},e{x1,z1,r1,r1*.8,r1*.36};if(y0>y1){std::swap(y0,y1);std::swap(a,e);}b.loft(y0,y1,a,e,mat,spin);};
        for(int k=0;k<n;++k){const double end=k?d.of(.5,.93):1,a0=T*k/n+d.of(-.2,.2);const int mat=d.odds(.8)?m:skin(d);
            for(int i=0;i<floors;++i){const double t0=double(i)/floors,t1=double(i+1)/floors;if(t0>=end)break;const double e1=std::min(t1,end),s0=shrink(t0),s1=shrink(e1),step=1-.05*(i%3);
                const double q0=R*.56*s0,q1=R*.56*s1,b0=a0+tw*t0,b1=a0+tw*e1;put(t0,e1,q0*std::cos(b0)+lean*t0*t0,q0*std::sin(b0),R*.46*s0*step,q1*std::cos(b1)+lean*e1*e1,q1*std::sin(b1),R*.46*s1*step,mat,-(b0+b1)/2);}
            const double s=shrink(end),q=R*.56*s,g=a0+tw*end,x=q*std::cos(g)+lean*end*end,z=q*std::sin(g),y=lift(end);b.put(civ::Oval,{x,y,z},{R*.40*s,R*.5*s,R*.33*s},d.odds(.5)?Vault:Verd,-g);
        }
        if(up>0)dress_(b,0,0,15,true,uint64_t(H*5));
        for(int i=0;i<floors;++i){const double t0=double(i)/floors,t1=double(i+1)/floors,x=lean*(t0+t1)*(t0+t1)/4;const double a=lift(t0),e=lift(t1);b.drum(x,0,std::min(a,e),std::max(a,e),R*.42*shrink(t1),R*.42*shrink(t1),Vault);
            if(i){const double r=R*1.04*shrink(t0),X=lean*t0*t0;b.ring(X,0,a-R*.035,a+R*.035,r,r,r*.2,Rib);}}
        if(up>0){const double y=lift(1);b.rod({lean,y,0},{lean,y+H*.09+30,0},R*.03+1,Cable);if(!moonfield::on())b.flare(0,0,-R*.4,0,R*.5,R*1.3,R*1.3,false,Rib);else {const size_t base_=b.all.size();{const double q=R*1.02+8,e=R*.10+6,s=R*.16+8;b.loft(-s,-3,{0,0,q,q,R*.45},{0,0,q,q,R*.45},m,0);b.loft(-R*.7-220,-s,{0,0,q*1.12+e,q*1.12+e,R*.5},{0,0,q+e,q+e,R*.45},m,0);}dress_(b,base_,-190,15,false,uint64_t(H*3));}}
        else {b.flare(0,0,-R*.7,2,R*.8,moonfield::on()?R*1.04:R*1.5,moonfield::on()?R*1.04:R*1.5,false,Rib);const double y=lift(1);b.rod({lean,y,0},{lean,y-H*.05-20,0},R*.03+1,Cable);}
        return f.add(b.take());
    }
    // The other three families. 1: slender shafts, each with its own height, tied by halls. 2: two tall blades with a gap of light between them. 3: bowls on a mast.
    int spire2(Dice& d,double H,double R,int up,int way){
        Build b;double turn=0;const int m=skin(d),m2=d.odds(.5)?m:skin(d);const auto part=[&](double y0,double y1,Sec a,Sec e,int mat,double spin){y0*=up;y1*=up;if(y0>y1){std::swap(y0,y1);std::swap(a,e);}b.loft(y0,y1,a,e,mat,spin);};
        const auto drum=[&](double x,double z,double y0,double y1,double r,int mat){b.drum(x,z,std::min(up*y0,up*y1),std::max(up*y0,up*y1),r,r,mat);};
        if(way==1){const int n=5+int(d.of(0,3.99));std::vector<P> at;for(int k=0;k<n;++k){const double a=T*k/n+d.of(-.25,.25),q=k?R*d.of(.55,.85):0,h=H*(k?d.of(.38,.92):1),r=R*d.of(.15,.25)*(k?1:1.3);at.push_back({q*std::cos(a),h,q*std::sin(a)});
                part(0,h*.6,{at.back().x,at.back().z,r*1.15,r,r*.5},{at.back().x,at.back().z,r,r*.9,r*.45},k%3?m:m2,-a);part(h*.6,h,{at.back().x,at.back().z,r,r*.9,r*.45},{at.back().x*.9,at.back().z*.9,r*.55,r*.5,r*.25},m,-a);b.put(civ::Oval,{at.back().x*.9,up*h,at.back().z*.9},{r*.6,r*1.1,r*.55},k%2?Vault:Verd,-a);}
            for(double y=H*d.of(.12,.2);y<H*.8;y+=H*d.of(.1,.2)){double q=0;int c=0;for(const P& e:at)if(e.y>y){q=std::max(q,std::hypot(e.x,e.z));++c;}if(c<2)break;drum(0,0,y,y+R*d.of(.12,.3),q+R*.12,Vault);drum(0,0,y-R*.05,y,q+R*.17,Rib);}}
        else if(way==2){const double g=R*d.of(.22,.34),a=d.of(0,T);turn=a;if(up>0&&moonfield::on())b.loft(-6,R*.15,{0,0,R*.62,g*1.1,g*.3},{0,0,R*.58,g*.8,g*.3},Vault,a);for(int s:{-1,1}){const double h=H*(s>0?1:d.of(.72,.94));const int n=5;for(int i=0;i<n;++i){const double t0=double(i)/n,t1=double(i+1)/n;const auto w=[&](double q){return R*(1.0-.75*q*q);};const auto z=[&](double q){return s*g*(1.5-.9*q*q);};
                    const double c=std::cos(a),e=std::sin(a);part(h*t0,h*t1,{z(t0)*e,z(t0)*c,w(t0),R*.26*(1-.4*t0),R*.16},{z(t1)*e,z(t1)*c,w(t1)*(i==n-1?.8:1),R*.26*(1-.4*t1),R*.16},i%2?m:m2,a);}}
            for(double y=H*.1;y<H*.68;y+=H*d.of(.07,.13))drum(0,0,y,y+R*.10,g*1.25,Vault);}
        else {b.rod({0,0,0},{0,up*H,0},R*.16,m2);double y=H*d.of(.03,.08);int i=0;while(y<H*.93){const double q=1-.72*std::pow(y/H,1.3),h=std::min(H*.95-y,R*d.of(.35,1.25)),r=R*q*d.of(.6,1.08);
                if(up>0)b.flare(0,0,y,y+h,r*.4,r,r,false,i%3?m:m2);else {part(y,y+h,{0,0,r,r,r*.58},{0,0,r*.45,r*.45,r*.26},i%3?m:m2,0);}if(up>0&&h>R*.5)b.dome(0,0,y+h,y+h+r*.3,r*.9,r*.3,2,Vault);y+=h*(up>0?1.28:1.1);++i;}}
        if(up>0)dress_(b,0,0,15,true,uint64_t(H*7));if(up>0){b.rod({0,H,0},{0,H*1.08+25,0},R*.03+1,Cable);if(!moonfield::on())b.flare(0,0,-R*.4,0,R*.5,R*1.3,R*1.3,false,Rib);else {const size_t base_=b.all.size();const double qx=(way==2?1.05:1.0)*R+8,qz=(way==2?.72:1.0)*R+8,e=R*.10+6,s=R*.16+8,c=qz*.22;b.loft(-s,-3,{0,0,qx,qz,c},{0,0,qx,qz,c},m2,turn);b.loft(-R*.7-220,-s,{0,0,qx*1.12+e,qz*1.12+e,c},{0,0,qx+e,qz+e,c},m,turn);dress_(b,base_,-190,15,false,uint64_t(H*3));}}else {b.flare(0,0,-R*.7,2,R*.8,moonfield::on()?R*1.04:R*1.5,moonfield::on()?R*1.04:R*1.5,false,Rib);b.rod({0,-H,0},{0,-H*1.05-20,0},R*.03+1,Cable);}      // as wide as the tower reaches at any turn: two blades have their corners at 1.26 R
        return f.add(b.take());
    }
#include "moon-street.inc"
#include "moon-walls.inc"
#include "moon-land.inc"
#include "moon-hill.inc"
    // ---- the hanging city
    static constexpr double Knot=260e3;
    // Cables as thick as their load asks for. ASSUMED: 4 t per square metre of island, a fibre that works at 5 GPa. Radius of one of n strands that share the island's weight; slope: cosine against the upright.
    static double strand(const Isle& o,double n,double slope=1){return std::max(.6,std::sqrt(M_PI*o.r*o.r*o.sx*4000*2.7/slope/5e9/n/M_PI));}
    // Everything of the city that touches the ground asks here. Its report shows whether the land came from the engine.
    int feet=0,real=0;double widest=0;double footing(const char* kind,double x,double z){widest=std::max(widest,std::hypot(x,z));const moon::Foot q=moon::foot(x,z);++feet;real+=q.real;static const bool tell=std::getenv("PERI_MOON_FEET")!=nullptr;if(tell)std::fprintf(stderr,"foot %s %.3f %.3f %.3f\n",kind,x,z,q.y);return q.y;}
    static double drop(double x,double z){return -(x*x+z*z)/(2*moonR);}
    static double deep(const Isle& q){return q.r*.2+6200*std::min(1.,q.r/11e3)+600;}
    static double tall(const Isle& q){return q.r*.16+3400;}
    static bool clear(const Isle& p,const Isle& q){                                         // room for the islands and for the cables of p past q
        const double flat=std::hypot(p.c.x-q.c.x,p.c.z-q.c.z)-p.r-q.r,gap=std::max(p.c.y-deep(p)-q.c.y-tall(q),q.c.y-deep(q)-p.c.y-tall(p));if(std::max(flat,gap)<900)return false;
        for(int i=0;i<=10;++i){const double y=q.c.y-deep(q)+(deep(q)+tall(q))*i/10;if(y<p.c.y)continue;const double t=(y-p.c.y)/(p.top.y-p.c.y),w=p.r*std::max(0.,1-(y-p.c.y)/(p.knot.y-p.c.y));const P m=p.c+(p.top-p.c)*t;if(std::hypot(m.x-q.c.x,m.z-q.c.z)-w-q.r<900)return false;}
        return true;
    }
    void place(Dice& d,double R,double a,double h,double r){
        Isle q;q.r=r;q.a=a;q.turn=d.of(0,T);q.sx=isle.empty()?.94:d.of(.78,1);q.c={R*std::cos(a),0,R*std::sin(a)};q.c.y=h+drop(q.c.x,q.c.z);q.top={1900*std::cos(a),Knot,1900*std::sin(a)};q.knot=q.c+(q.top-q.c)*(r*1.6/(Knot-q.c.y));
        for(const Isle& p:isle)if(!clear(p,q)||!clear(q,p))return;isle.push_back(q);
    }
    // The towns in the craters round about: a mast on the rim, quarters along the rim, and cableways up to the two islands with the straightest way.
    void craters(Build& b,Dice& d){
        static const double at[16][3]={{103,16,17},{85,52,17},{-98,-41,17},{103,-17,12},{34,-65,12},{70,-68,12},{16,79,12},{-62,115,12},{-11,106,12},{4,-95,11},{64,7,8},{40,25,12},{-65,-26,12},{-38,-29,10},{-23,58,10},{19,46,7}};      // x, z, radius in km
        const auto foot=[&](double x,double z){return P{x,footing("town",x,z),z};};
        for(const auto& c:at){const double X=c[0]*1e3,Z=c[1]*1e3,r=c[2]*1e3,home=std::atan2(-Z,-X);const P mast=foot(X+r*std::cos(home),Z+r*std::sin(home));
            b.place(anchor[0],mast,d.of(0,T),1.7,1.7,1.7,unsigned(d.next()));
            std::vector<Stop> stops_;const int n=int(T*r/2700);for(int i=0;i<n;++i){const double a=home+T*(i+d.of(-.25,.25))/n,near=std::cos((a-home)/2);if(!d.odds(.25+.7*near*near))continue;
                double best=1e300,slope=0,lean=0,bx=0,bz=0,by=0;P bu;for(int k=0;k<36;++k){const double q=r*(.88+.02*(k%12)),e=a+(k/12-1)*650/r,x=X+q*std::cos(e),z=Z+q*std::sin(e),y=moon::foot(x,z).y;double s,l,g;const P u=uphill(x,z,y,60,s);uphill(x,z,y,15,l);uphill(x,z,y,450,g);const double bad=std::abs(s-.27)+.5*std::abs(l-s)+1.2*std::max(0.,.22-g);if(bad<best){best=bad;slope=s;lean=g;bx=x;bz=z;by=y;bu=u;}}      // a real slope, small and large: the rim itself, not a bump on the plain
                static const bool say_=std::getenv("PERI_MOON_TOWNS")!=nullptr;const int homes_=hill.houses;{const double size_=d.of(70,150);Dice own_(uint64_t(&c-&at[0])*1009+uint64_t(i)*31+777001);if(slope<.42){const P at_=foot(bx,bz);const int id=town(own_,{bx,by,bz},bu,size_,slope,lean);if(id>=0){b.place(id,at_);const P e_{bu.z,0,-bu.x};const auto s_=[&](double x_,double z_){const double x=bx+e_.x*x_+bu.x*z_,z=bz+e_.z*x_+bu.z*z_;return P{x,moon::foot(x,z,by).y,z};};stops_.push_back({a,s_(-230,-150),s_(230,-150),s_(0,-112)});}}}if(say_)std::fprintf(stderr,"moon: town crater %d place %d at %.0f %.0f %.1f slope %.3f near %.3f houses %d\n",int(&c-&at[0]),i,bx,bz,by,slope,lean,slope<.42?hill.houses-homes_:-1);
                if(d.odds(.3*near))grounded(b,d,kinds[size_t(1+int(d.of(0,4.99)))][size_t(d.of(0,2.99))],X+(r*.99+420)*std::cos(a),Z+(r*.99+420)*std::sin(a));}
            rimRoads(b,X,Z,r,home,mast,stops_);
            std::vector<std::pair<double,size_t>> way;for(size_t i=0;i<isle.size();++i){const P e=isle[i].c-mast;way.push_back({std::hypot(e.x,e.z)-isle[i].r+1.5*e.y,i});}std::sort(way.begin(),way.end());
            for(int k=0;k<2;++k){const Isle& o=isle[way[size_t(k)].second];const P from=mast+P{0,1500,0};const double l=std::hypot(from.x-o.c.x,from.z-o.c.z);const P to=o.c+P{(from.x-o.c.x)/l*o.r*o.sx*.95,-120,(from.z-o.c.z)/l*o.r*o.sx*.95},e=to-from,side=P{-e.z,0,e.x}.unit()*70;
                for(int s:{-1,1})for(int i=0;i<16;++i){const auto at=[&](double q){return from*((1-q)*(1-q))+((from+to)*.5-P{0,e.size()*.05,0})*(2*q*(1-q))+to*(q*q)+side*s;};rope.rod(at(i/16.),at((i+1)/16.),1.6,Cable);}
                const int cars=int(e.size()/4200);for(int i=1;i<cars;++i){const double t=double(i)/cars,w=1-t;const P m=(from+to)*.5-P{0,e.size()*.05,0},p=from*(w*w)+m*(2*w*t)+to*(t*t);b.put(civ::Oval,p-P{0,45,0},{34,30,34},Bone);}}}
    }
    explicit City(unsigned seed){
        const bool was=Forest::bare;Forest::bare=false;Dice d(seed*7919ull+11),made(seed*104729ull+5);bays();parts(made);      // the parts have their own dice: a new detail in a part never moves an island
        
        place(d,0,0,15.5e3,21e3);for(int j=0;j<9000&&isle.size()<7;++j)place(d,d.of(33e3,52e3),d.of(0,T),d.of(16e3,34e3),d.of(9.5e3,14.5e3));for(int j=0;j<30000&&isle.size()<25;++j)place(d,d.of(20e3,66e3),d.of(0,T),d.of(14e3,62e3),d.of(3400,7600));
        std::vector<int> body;for(Isle& o:isle)body.push_back(land(o,d));
        Build b;for(size_t i=0;i<isle.size();++i){const Isle& o=isle[i];b.place(body[i],o.c,o.turn,1,1,1,unsigned(i*977+3));const double c=std::cos(o.turn),s=std::sin(o.turn);const int n=2*(7+int(o.r/2300));
            (void)n;for(const P& h:o.head){const P from=o.c+P{h.x*c+h.z*s,h.y,h.z*c-h.x*s},u=(o.knot-from).unit(),e=u.cross({0,1,0}).unit(),g=e.cross(u);const double q=strand(o,7.*double(o.head.size()),.85);
                for(int k=0;k<7;++k){const P w=k?(e*std::cos(T*k/6)+g*std::sin(T*k/6))*(6*q):P{0,0,0};rope.rod(from+w,o.knot+w*.8,q,Cable);}}
            P up=o.top;if(const char* line=std::getenv("PERI_CIV_CABLE");line&&std::atoi(line)!=0){const double g=T/2-T/9*std::floor((T/2-std::atan2(o.top.z,o.top.x))/(T/9)+.5);up={1940.4*std::cos(g),Knot,1940.4*std::sin(g)};}      // tied to the nearest of the elevator's nine outer strands: trunk.hpp, strand(3,k,h) at the knot; the trunk's x points west here, so strand k stands at 180 - 40 k degrees
            rope.rod(o.knot,up,strand(o,1),Cable);b.put(civ::Oval,o.knot,{o.r*.045,o.r*.085,o.r*.045},Bone);for(int k=0;k<3;++k)b.ring(o.knot.x,o.knot.z,o.knot.y+o.r*.03*(k-1)-40,o.knot.y+o.r*.03*(k-1)+40,o.r*.075,o.r*.075,o.r*.02,Rib);
            if(i){const double g=o.a,out=o.c.y*.95;for(int k:{-1,1}){const double e=g+k*1.6,h=g+k*.4;const P from=o.c+P{o.r*.9*std::cos(e),0,o.r*.9*std::sin(e)};P to{from.x+out*std::cos(h),0,from.z+out*std::sin(h)};to.y=footing("stay",to.x,to.z);rope.rod(from,to,strand(o,40),Cable);}}}      // stays against swinging: a fortieth of the weight each
        double all=0;for(const Isle& o:isle)all+=std::pow(strand(o,1),2);all=std::sqrt(all/9);      // above the knot nine cables carry everything
        const char* line=std::getenv("PERI_CIV_CABLE");const bool trunk=line&&std::atoi(line)!=0;      // the elevator (civ/sea/trunk.hpp) brings the same core from 9 km up and the nine cables itself: never both
        if(!trunk)rope.rod({0,9e3,0},{0,Knot*1.6,0},378,Cable);for(int k=0;k<(trunk?0:9);++k){const double a=T*k/9;rope.rod({2600*std::cos(a),Knot-9e3,2600*std::sin(a)},{1500*std::cos(a+.15),Knot*1.6,1500*std::sin(a+.15)},all,Cable);}
        std::printf("moon: cable radius, main island: %.1f m each of %zu strands, %.1f m in one; nine upper cables %.1f m\n",strand(isle[0],7.*double(isle[0].head.size()),.85),7*isle[0].head.size(),strand(isle[0],1),all);
        {const auto t0=std::chrono::steady_clock::now();Dice h(seed*32452843ull+7);hillParts(h);craters(b,h);std::fprintf(stderr,"moon: crater towns %.2f s\n",std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count());hillReport();}
        std::fprintf(stderr,"moon: %d feet on the ground, the farthest %.2f km from the elevator, %d of them on the engine's own land%s\n",feet,widest/1000,real,real==feet?"":", THE REST ON THE OLD 4 KM TABLE");root=f.add(b.take());ropes=g.add(rope.take());cableTable();Forest::bare=was;
        for(const auto& p:f.part){const P e=p.box.hi-p.box.lo;wide.push_back(std::max({e.x,e.y,e.z}));std::map<int,double> n;for(const Solid& s:p.solid)n[s.mat]+=s.h.x*s.h.y+s.h.y*s.h.z;for(const Copy& c:p.copy)n[usual[size_t(c.part)]]+=wide[size_t(c.part)]*wide[size_t(c.part)];int m=Bone;double top=0;for(const auto& q:n)if(q.second>top)top=q.second,m=q.first;usual.push_back(m);bool lamp=false;for(const Solid& s:p.solid)lamp|=bright(s.mat)>0;for(const Copy& c:p.copy)lamp|=lampIn[size_t(c.part)]!=0;lampIn.push_back(lamp);}
        {const char* q=std::getenv("PERI_MOON_TIGHT");const int on=q?std::atoi(q):1;int bodies=0,boxes=0;whole();shades(on>0);narrow=on!=0;/* -1: the tree without glass, wide boxes, to find out where a pixel comes from */if(const char* n=std::getenv("PERI_MOON_RAYTEST"))rayTest(std::atoll(n));if(on>1)for(auto& e:f.part)tighten(e,bodies,boxes);std::fprintf(stderr,"moon: narrow boxes: %d\n",on);}
        indexEmitters();
        gatherMarks();luxTest();axisTest();rayWhat();std::fprintf(stderr,"moon: %d wall bays\n",dressed);
        if(civ::farmean::mode()){const auto t0=std::chrono::steady_clock::now();means.build(f,[this](const Solid& s){const int m=s.mat;const P r=s.reach();if((means.now==street[0]||means.now==street[1]||means.now==streetOpen))return m==Vault?.55:0.;for(int w:{0,1})for(int p:home[w])if(p==means.now)return m==Bone||m==Dust?(s.h.y>1.9&&s.h.z>2?.16:0.):0.;return (m==Bone||m==Ochre_||m==Rose_||m==Slate||m==Clay)&&s.kind!=civ::Oval&&r.y>4.5&&std::max(r.x,r.z)>5?.27:0.;},[](const Solid& s){return std::clamp(s.mat-int(Rib),0,28);},[](const Solid& s){return meanTone(s.mat);},[this,lane=std::vector<char>()](const Solid& s)mutable{if(lane.empty()){lane.assign(f.part.size(),0);for(const auto& r:fronts)lane[size_t(r.first)]=char(r.second);for(int w:{0,1})for(int p:home[w])lane[size_t(p)]=3;for(int p:{street[0],street[1],streetOpen})lane[size_t(p)]=4;}double e=meanLux(s.mat);const int l=lane[size_t(means.now)];if(l>2)return l==4&&s.mat==Deck?13.:0.;if(l>0&&s.kind==civ::Box&&(s.mat==Bone||s.mat==Dust||s.mat==Clay||s.mat==Rose_||s.mat==Slate)&&s.c.z-s.h.z<-8&&s.c.y-s.h.y<12&&s.h.x>3)e+=frontLux(l)*std::min(12-(s.c.y-s.h.y),2*s.h.y)/std::max(1.,2*s.h.z);return e;});
            size_t n=0;for(const auto& q:means.node)n+=q.size();std::fprintf(stderr,"moon: FARMEAN %d: %zu groups, %.1f MB, %.2f s\n",civ::farmean::mode(),n,means.bytes()/1e6,std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count());}
        {civ::Box3 q=f.part[size_t(root)].box;const civ::Box3& e=g.part[size_t(ropes)].box;q.add(e.lo,e.hi);size_t bytes_=0;for(const Isle& i:isle)if(i.field){const double R=1.62*i.r+800;q.add(i.c-P{R,0,R},i.c+P{R,0,R});q.add(i.c+P{0,double(i.field->low)-1,0},i.c+P{0,double(i.field->top)+1,0});bytes_+=i.field->bytes();}std::fprintf(stderr,"moon: one ground: %.1f MB\n",bytes_/1e6);lo=q.lo;hi=q.hi;}double solids=0,copies=0;for(const auto& p:f.part)solids+=double(p.solid.size()),copies+=double(p.copy.size());
        std::printf("moon: capital seed %u: %zu islands, %d valleys and works, stored %.0f bodies and %.0f copies (%.1f MB), shown %.0f bodies; square %.3f %.3f %.3f\n",seed,isle.size(),cells,solids,copies,(solids*sizeof(Solid)+copies*sizeof(Copy))/1e6,f.shown(root),square.x,square.y,square.z);
    }
    // A ring of 250 m has one box, and everybody in the hall stands in it: every ray would ask all rings of the terraces. So it stands in the tree several times, in narrow boxes along its curve, its hole left free. Same bodies, same picture.
    static void pieces(const Solid& s,std::vector<civ::Box3>& to){
        const double* k=s.s;const auto at=[&](double x,double y,double z){return s.c+s.u*x+s.v*y+s.w*z;};
        if(s.kind==civ::Arch&&std::max(s.h.x,s.h.y)>10&&k[0]==0&&k[1]==0&&k[4]==0&&k[5]==0&&k[6]==1&&k[7]==1&&std::min(k[2],k[3])>.5&&std::min(k[2],k[3])<1){
            const double in=std::min(k[2],k[3])*(1-1e-9);const int n=std::clamp(int(std::ceil(M_PI/std::acos(in))),8,32);
            for(int i=0;i<n;++i){const double a=T*i/n,e=T*(i+1)/n,m=(a+e)/2,r=1/std::cos((e-a)/2)*(1+1e-9);const double q[5][2]={{in*std::cos(a),in*std::sin(a)},{in*std::cos(e),in*std::sin(e)},{std::cos(a),std::sin(a)},{std::cos(e),std::sin(e)},{r*std::cos(m),r*std::sin(m)}};
                civ::Box3 b;for(const auto& c:q)for(int z:{-1,1}){const P w=at(c[0]*s.h.x,c[1]*s.h.y,z*s.h.z);b.add(w,w);}to.push_back(b);}
            return;}
        if(s.kind==civ::Tube&&std::max(s.h.x,s.h.y)>50){
            constexpr int n=12;const double R=k[6]*1.001;const auto mix=[&](double a,double e,int c){return (1-a)*(1-e)*k[c]+((1-a)*e+a*(1-e))*k[c+2]+a*e*k[c+4];};      // control points of a piece of the parabola
            for(int i=0;i<n;++i){const double a=double(i)/n,e=double(i+1)/n;civ::Box3 b;for(const auto& t:{std::pair<double,double>{a,a},{a,e},{e,e}}){const P w=at(mix(t.first,t.second,0),mix(t.first,t.second,1),0);b.add(w-P{R,R,R},w+P{R,R,R});}to.push_back(b);}
            return;}
        const P e=s.reach();civ::Box3 b;b.add(s.c-e,s.c+e);to.push_back(b);}
    void tighten(civ::Part& p,int& bodies,int& boxes)const{
        std::vector<civ::Box3> b;std::vector<int> owner;bool any=false;for(size_t i=0;i<p.solid.size();++i){const size_t was=b.size();if(sound(p.solid[i]))pieces(p.solid[i],b);const size_t n=b.size()-was;if(n>1){any=true;++bodies;boxes+=int(n);}owner.insert(owner.end(),n,int(i));}
        if(!any)return;const int solids=int(b.size());for(const Copy& c:p.copy)b.push_back(f.bounds(c));p.node.clear();p.order.resize(b.size());for(size_t i=0;i<b.size();++i)p.order[i]=int(i);
        civ::Part q;q.order=std::move(p.order);q.solid.resize(size_t(solids));Forest::split(q,b,0,int(b.size()));      // the kit's own builder; it only looks at how many solids there are
        p.node=std::move(q.node);p.order=std::move(q.order);for(int& i:p.order)i=i>=solids?-1-(i-solids):owner[size_t(i)];}
    // The same bodies without the glass, for the rays to lamps: light goes through a Vault, and what hides nothing need not be asked. Same solids, same copies, so the same answer as blocks().
    // A house with less than no storeys gave a block of negative height: its box is inside out, and chance decided which ray found it. Such a block stays in the list (the numbers of the others colour them) but in no tree.
    // PERI_MOON_WHOLE=0: as before.
    static bool sound(const Solid& s){static const bool on=[]{const char* q=std::getenv("PERI_MOON_WHOLE");return !q||*q!='0';}();return !on||(s.h.x>0&&s.h.y>0&&s.h.z>0);}
    void whole(){
        int bad=0,parts=0;std::map<int,int> stuff;for(auto& p:f.part){int here=0;for(const Solid& s:p.solid)if(!sound(s))++here,++stuff[s.mat];if(!here)continue;bad+=here;++parts;
            std::vector<civ::Box3> b;std::vector<int> owner;for(size_t i=0;i<p.solid.size();++i)if(sound(p.solid[i])){const P e=p.solid[i].reach();civ::Box3 r;r.add(p.solid[i].c-e,p.solid[i].c+e);b.push_back(r);owner.push_back(int(i));}
            const int solids=int(b.size());for(const Copy& c:p.copy)b.push_back(f.bounds(c));civ::Part w;w.solid.resize(size_t(solids));w.order.resize(b.size());for(size_t i=0;i<b.size();++i)w.order[i]=int(i);if(!b.empty())Forest::split(w,b,0,int(b.size()));
            p.node=std::move(w.node);p.order=std::move(w.order);for(int& i:p.order)i=i>=solids?-1-(i-solids):owner[size_t(i)];}
        std::fprintf(stderr,"moon: %d blocks without a positive size left out, in %d parts",bad,parts);for(const auto& e:stuff)std::fprintf(stderr,"; stuff %d: %d",e.first,e.second);std::fprintf(stderr,"\n");}
    void shades(bool narrow){
        static const double margin=[]{const char* q=std::getenv("PERI_MOON_MARGIN");return q?std::atof(q):.001;}();      // metres: a face that lies in the side of its box must not be lost to rounding
        static const double copyMargin=[]{const char* q=std::getenv("PERI_MOON_COPYMARGIN");return q?std::atof(q):.001;}();
        static const bool one=[]{const char* q=std::getenv("PERI_MOON_ONESET");return !q||*q!='0';}();const bool lent=one&&(!Forest::borrower||Forest::borrower==&shade);if(lent){Forest::lender=&f;Forest::borrower=&shade;}      // lent: only trees here, bodies and copies are those of f
        shade.part.clear();for(const auto& p:f.part){civ::Part q;q.box=p.box;std::vector<civ::Box3> b;std::vector<int> owner;
            for(const Solid& s:p.solid)if(s.mat!=Vault&&sound(s)){const size_t was=b.size();if(narrow)pieces(s,b);else{const P e=s.reach();civ::Box3 r;r.add(s.c-e,s.c+e);b.push_back(r);}owner.insert(owner.end(),b.size()-was,lent?int(&s-p.solid.data()):int(q.solid.size()));if(!lent)q.solid.push_back(s);}
            const int solids=int(b.size());for(const Copy& c:p.copy){b.push_back(f.bounds(c));if(!lent)q.copy.push_back(c);}      // also those of glass alone: from afar a copy is asked as its own box
            for(size_t i=0;i<b.size();++i){auto& e=b[i];const double q=int(i)<solids?margin:copyMargin;const P m{q,q,q};e.lo=e.lo-m;e.hi=e.hi+m;}
            if(!b.empty()){civ::Part w;w.solid.resize(size_t(solids));w.order.resize(b.size());for(size_t i=0;i<b.size();++i)w.order[i]=int(i);Forest::split(w,b,0,int(b.size()));q.node=std::move(w.node);q.order=std::move(w.order);for(int& i:q.order)i=i>=solids?-1-(i-solids):owner[size_t(i)];}
            q.solid.shrink_to_fit();q.copy.shrink_to_fit();q.node.shrink_to_fit();q.order.shrink_to_fit();shade.part.push_back(std::move(q));}
        size_t bytes=0;for(const auto& p:shade.part)bytes+=p.solid.capacity()*sizeof(Solid)+p.copy.capacity()*sizeof(Copy);size_t trees=0;for(const auto& p:shade.part)trees+=p.node.capacity()*sizeof(civ::Part::Node)+p.order.capacity()*sizeof(int);std::fprintf(stderr,"moon: second set for shadow rays: %.1f MB of bodies%s, %.1f MB of trees\n",bytes/1e6,lent?" (lent by the first)":"",trees/1e6);}
    // ---- rays
    // Both trees asked the same: random rays round the square with real houses and all over the city, short ones as to lamps and long ones as to the sun.
    void rayTest(long long n)const{
        Forest tight=f;{int a=0,b=0;for(auto& q:tight.part)tighten(q,a,b);std::fprintf(stderr,"RAYTEST: %d rings and long bars in %d boxes\n",a,b);}
        unsigned long long s=88172645463325252ull;const auto r=[&]{s^=s<<13;s^=s>>7;s^=s<<17;return double(s>>11)/9007199254740992.;};const civ::Box3& all=f.part[size_t(root)].box;
        long long any=0,anyWrong=0,eightWrong=0,refused=0,hit=0,far_=0,tie=0;double worst=0;
        for(long long i=0;i<n;i+=8){
            const bool here=r()<.7;P o[8],d[8];double l[8];const P c=here?square+P{(r()-.5)*640,r()*140-4,(r()-.5)*640}:P{all.lo.x+r()*(all.hi.x-all.lo.x),all.lo.y+r()*(all.hi.y-all.lo.y),all.lo.z+r()*(all.hi.z-all.lo.z)};
            const P to=c+P{(r()-.5)*300,(r()-.3)*80,(r()-.5)*300};const bool lampLike=r()<.6;unsigned was=0;
            for(int j=0;j<8;++j){o[j]=c+P{(r()-.5)*3,(r()-.5)*3,(r()-.5)*3};if(lampLike){const P e=to-o[j];l[j]=e.size();d[j]=e*(1/l[j]);}else{const double y=2*r()-1,a=r()*T,q=std::sqrt(1-y*y);d[j]={q*std::cos(a),y,q*std::sin(a)};l[j]=r()<.5?60000:20+r()*380;}
                Hit h,k;h.t=k.t=l[j];const bool A=walk(f,root,o[j],d[j],1e-3,0,h,true,1,1,false),B=walk(shade,root,o[j],d[j],1e-3,0,k,true,1,1,false);++any;was|=unsigned(A)<<j;if(A!=B&&++anyWrong<9)std::fprintf(stderr,"RAYTEST: blocked %d, narrow %d: from %.6f %.6f %.6f along %.9f %.9f %.9f to %.3f\n",A,B,o[j].x,o[j].y,o[j].z,d[j].x,d[j].y,d[j].z,l[j]);
                Hit x,y_;x.t=y_.t=l[j];const bool C=walk(f,root,o[j],d[j],1e-3,0,x,false,1,1,true),D=walk(tight,root,o[j],d[j],1e-3,0,y_,false,1,1,true);if(C||D){++hit;if(C!=D||x.t!=y_.t){if(far_<18){const Solid* p_=x.what;const Solid* q_=y_.what;std::fprintf(stderr,"RAYTEST distance: old %d at %.6f kind %d stuff %d half %.2f %.2f %.2f | narrow %d at %.6f kind %d stuff %d half %.2f %.2f %.2f | from %.6f %.6f %.6f along %.9f %.9f %.9f to %.1f\n",C,x.t,p_?int(p_->kind):-1,x.mat,p_?p_->h.x:0,p_?p_->h.y:0,p_?p_->h.z:0,D,y_.t,q_?int(q_->kind):-1,y_.mat,q_?q_->h.x:0,q_?q_->h.y:0,q_?q_->h.z:0,o[j].x,o[j].y,o[j].z,d[j].x,d[j].y,d[j].z,l[j]);
                    Hit z;z.t=std::nextafter(std::min(x.t,y_.t)+1e-6,1e30);const bool F=walk(x.t<y_.t?tight:f,root,o[j],d[j],1e-3,0,z,false,1,1,true);std::fprintf(stderr,"RAYTEST distance: asked again only up to the nearer one, the tree that missed it says %d at %.6f\n",F,z.t);}++far_;worst=std::max(worst,std::abs(x.t-y_.t));}else if(x.key!=y_.key||x.mat!=y_.mat)++tie;}}
            unsigned shut=0;if(!eight(o,d,l,255,int(i&1023),shut))++refused;else if((shut&255)!=was)eightWrong+=__builtin_popcount((shut&255)^was);}
        std::fprintf(stderr,"RAYTEST: %lld shadow rays: %lld differ one by one, %lld differ eight at a time (%lld groups refused). %lld picture rays hit: %lld at another distance (largest %.3g m), %lld at the same distance on another body\n",any,anyWrong,eightWrong,refused,hit,far_,worst,tie);}
    struct Hit {double t;P n,ln,at,home;const Solid* what=nullptr;int mat=Bone;unsigned key=0;bool far=false;int part=-1;unsigned owner=0;civ::farmean::Path path;civ::farmean::Layers* soft=nullptr;double pad=0;};civ::farmean::Tree means;      // part: whose body it is, owner: which copy of it
    bool walk(int which,P o,P d,double from,double pixel,Hit& h,bool any,unsigned key,double size,bool glass=true)const{return walk(f,which,o,d,from,pixel,h,any,key,size,glass);}
    bool walk(const Forest& f,int which,P o,P d,double from,double pixel,Hit& h,bool any,unsigned key,double size,bool glass)const{      // glass: false: looks and shines through it. size: metres per unit of this frame
        const auto& q=f.part[size_t(which)];if(q.node.empty())return false;const auto& own=f.bodies(which);const bool stop=civ::farmean::mode()>1&&!any&&pixel>0&&means.f==&f;const auto inv=[](double e){return 1/(std::abs(e)<1e-14?1e-14:e);};const double ix=inv(d.x),iy=inv(d.y),iz=inv(d.z);const bool soft=!any&&h.soft&&means.f==&f;double pad=soft?h.pad/size:0;
        const auto enter=[&](const civ::Part::Node& c){const double ax=(c.lo[0]-pad-o.x)*ix,bx=(c.hi[0]+pad-o.x)*ix,ay=(c.lo[1]-pad-o.y)*iy,by=(c.hi[1]+pad-o.y)*iy,az=(c.lo[2]-pad-o.z)*iz,bz=(c.hi[2]+pad-o.z)*iz;const double a=std::max({std::min(ax,bx),std::min(ay,by),std::min(az,bz),from}),b=std::min({std::max(ax,bx),std::max(ay,by),std::max(az,bz),h.t});return a>b?1e300:a;};
        struct Next{int i;double t;}st[64];int n=0;bool found=false;{const double t=enter(q.node[0]);if(t<1e300)st[n++]={0,t};}
        while(n){const Next s=st[--n];if(s.t>h.t)continue;const auto& c=q.node[size_t(s.i)];
            if(soft){const auto& m=means.node[size_t(which)][size_t(s.i)];const double w=s.t*pixel;pad=w>.4?.55*w/size:0;      // a group finer than some pixels is one surface that covers its share of the pixel
                if(civ::farmean::softGroups()&&w>.4&&m.stuff!=Vault-Rib&&m.stuff!=Mirror-Rib&&m.size*size<civ::farmean::softest()*1.3*w){civ::farmean::Layer l;double k=0;if(means.soft(which,s.i,c,o,d,size,from,pixel,l,k)){if(l.a>0)h.soft->add(l);if(h.soft->T<.03&&l.t<h.t)h.t=l.t+m.size*size;if(k>=1)continue;}}}
            if(stop&&s.t>from){const auto& m=means.node[size_t(which)][size_t(s.i)];if(m.size*size<.5*s.t*pixel&&m.stuff!=Vault-Rib&&civ::farmean::Tree::fills(m,c,d)){
                const P p=o+d*s.t;const double x=(p.x-(c.lo[0]+c.hi[0])*.5)/(c.hi[0]-c.lo[0]),y=(p.y-(c.lo[1]+c.hi[1])*.5)/(c.hi[1]-c.lo[1]),z=(p.z-(c.lo[2]+c.hi[2])*.5)/(c.hi[2]-c.lo[2]);
                h.t=s.t;h.n=std::abs(y)>std::abs(x)&&std::abs(y)>std::abs(z)?P{0,y>0?1.:-1.,0}:std::abs(x)>std::abs(z)?P{x>0?1.:-1.,0,0}:P{0,0,z>0?1.:-1.};h.ln=h.n;h.at=h.home=p;h.what=nullptr;h.mat=int(Rib)+m.stuff;h.key=key*31u+unsigned(s.i);h.far=true;h.part=-1;h.path.start(which,s.i);found=true;continue;}}
            if(c.b>=0){const double ta=enter(q.node[size_t(c.a)]),tb=enter(q.node[size_t(c.b)]);if(ta<=tb){if(tb<1e300)st[n++]={c.b,tb};if(ta<1e300)st[n++]={c.a,ta};}else{if(ta<1e300)st[n++]={c.a,ta};st[n++]={c.b,tb};}continue;}
            for(int i=c.a;i<c.a-c.b;++i){const int k=q.order[size_t(i)];
                if(k>=0){double t;P m;const Solid& e=own.solid[size_t(k)];if(!glass&&e.mat==Vault)continue;if(soft&&pad>0&&civ::farmean::thinBars()&&e.mat!=Vault&&e.mat!=Mirror&&e.mat!=Glim&&e.mat!=Beacon){double k=0;if(civ::farmean::strand(e,o,d,size,from,pixel,s.t,k,[&](double at,double share,P n_){if(at<h.t){civ::farmean::Layer l;l.t=at;l.a=share;l.n=n_;l.colour=meanTone(e.mat);h.soft->add(l);}})&&k>=1)continue;}
                    if(civ::meet(e,o,d,from,h.t,t,m)){h.t=t;h.n=h.ln=m;h.at=h.home=o+d*t;h.what=&e;h.mat=e.mat;h.key=key*31u+unsigned(k);h.far=false;h.path.start(which,s.i);h.part=which;h.owner=key;found=true;if(any)return true;}}
                else {const Copy& e=own.copy[size_t(-1-k)];
                    if(wide[size_t(e.part)]*size<.8*s.t*pixel){                             // smaller than a pixel: its box, in its usual stuff
                        if(s.t>from&&s.t<h.t){const P p=o+d*s.t,m{(c.lo[0]+c.hi[0])*.5,(c.lo[1]+c.hi[1])*.5,(c.lo[2]+c.hi[2])*.5};const double x=(p.x-m.x)/(c.hi[0]-c.lo[0]),y=(p.y-m.y)/(c.hi[1]-c.lo[1]),z=(p.z-m.z)/(c.hi[2]-c.lo[2]);
                            h.t=s.t;h.n=std::abs(y)>std::abs(x)&&std::abs(y)>std::abs(z)?P{0,y>0?1.:-1.,0}:std::abs(x)>std::abs(z)?P{x>0?1.:-1.,0,0}:P{0,0,z>0?1.:-1.};h.ln=h.n;h.at=p;h.home=e.at;h.what=nullptr;h.mat=usual[size_t(e.part)];h.key=e.seed;h.far=true;h.part=-1;h.path.start(e.part,0);h.path.add(which,s.i,&e);found=true;if(any)return true;}
                        continue;}
                    const P r=o-e.at;const double before=h.t;const int had=soft?h.soft->n:0;if(soft)h.pad=pad*size;const bool there_=walk(f,e.part,{r.dot(e.u)/e.sx,r.dot(e.v)/e.sy,r.dot(e.w)/e.sz},{d.dot(e.u)/e.sx,d.dot(e.v)/e.sy,d.dot(e.w)/e.sz},from,pixel,h,any,(key^e.seed)*2654435761u+unsigned(-k),size*e.sx,glass);if(soft)for(int j=had;j<h.soft->n;++j){P& a=h.soft->l[j].n;a=(e.u*a.x+e.v*a.y+e.w*a.z).unit();}if(there_&&h.t<=before){h.home=wide[size_t(e.part)]*size<3000?e.at:e.at+e.u*(h.home.x*e.sx)+e.v*(h.home.y*e.sy)+e.w*(h.home.z*e.sz);h.n=(e.u*(h.n.x/e.sx)+e.v*(h.n.y/e.sy)+e.w*(h.n.z/e.sz)).unit();h.path.add(which,s.i,&e);found=true;if(any)return true;}}
            }}
        return found;
    }
    static double line(double x,double pitch,double half,double w){                          // share of a pixel w wide that a line of a row covers
        const double q=x/pitch,g=std::abs(q-std::floor(q)-.5)*pitch,e=pitch/2-g;const double mean=2*half/pitch,s=std::clamp((half-e)/std::max(w,.01)+.5,0.,1.),k=std::clamp(w/pitch*1.6-.4,0.,1.);return s*(1-k)+mean*k;
    }
    // Lamps under glass, from afar: what lies in a valley throws back the mean light that the kit's own lamps give the quarter with real houses (civ-city.cpp prints it as lux).
    // Only lamps outside houses; the light of rooms behind windows is NOT in it yet. 15 lux is a first guess until that print has been read.
    static double lampLux(){static const double e=[]{const char* q=std::getenv("PERI_MOON_LUX");return q?std::atof(q):15.;}();return e/250;}
    // ---- the lamps that stand in the city as bodies, for the engine's one list of lamps. Light, shadow and choice are its own; here is only where they are and how strong.
    static double bright(int mat){return mat==Glim?2500.:mat==Flood?60000.:0.;}               // cd/m2: a lit cover; the face of a floodlight for working yards
    // What a lamp is there for decides its colour and strength; lamp body, light on street and wall, rooms and the mean light from afar all ask here. PERI_MOON_LAMPTYPES=0: one amber, as before.
// Cool: docks, workshops, landing fields. Neutral: public halls, main roads. Warm: homes. Amber: old quarters. All four have the same brightness (.2126 r + .7152 g + .0722 b = 1), so a type changes the colour only.
enum Use {Cool,Neutral,Warm,Amber};
struct Lit {int use=Warm;double dim=1;};
static bool lampTypes(){static const bool on=[]{const char* q=std::getenv("PERI_MOON_LAMPTYPES");return !q||*q!='0';}();return on;}
static P hue(int use){static const P c[4]={{1.015,1.0,.956},{1.10,.99,.80},{1.25,.97,.62},{1.45,.93,.36}};return lampTypes()?c[std::clamp(use,0,3)]:c[Warm];}
static P tint(int mat){return mat==Flood?lampTypes()?hue(Cool):P{1.02,1.,.95}:hue(Warm);}
static P times(P a,P b){return {a.x*b.x,a.y*b.y,a.z*b.z};}
// The quarter at this place: the same pattern of old and working quarters that browns and greys the walls in one(), and darker towards the edge of the town.
static Lit townOf(const Isle& o,P p){if(!lampTypes())return {};const P r{p.x,o.c.y+1500,p.z};const double age=(grain(r*(1/1500.),361)*.65+grain(r*(1/420.),362)*.35-.32)/.36,work=(grain(r*(1/1900.),363)-.40)*4,q=std::clamp((std::hypot(p.x-o.c.x,p.z-o.c.z)/o.r-.35)/.55,0.,1.);Lit l;l.use=age>.68?Amber:work>.7?Cool:Warm;l.dim=(1-.6*q*q*(3-2*q))*(l.use==Amber?.75:1.);return l;}
Lit townAt(P p)const{if(lampTypes())for(const Isle& o:isle){if(p.y<o.c.y-9000||p.y>o.c.y+7000)continue;const double X=p.x-o.c.x,Z=p.z-o.c.z;if(X*X+Z*Z<1.3*o.r*o.r)return townOf(o,p);}return {};}
// A lamp in the open or in a hall; wide: radius of its cover, the big ones hang over the main roads.
Lit lampAt(P p,double wide)const{if(!lampTypes())return {};if(islands())if(const auto* h=hallAt(p))return {h->use,1};Lit l=townAt(p);if(wide>1.2)l.use=Neutral;return l;}
static int wallUse(double lux){return lux<40?Amber:lux<100?Warm:lux<200?Neutral:Cool;}          // great walls, by wallLux(): stores, homes, public floors, workshops
    // Light in one room of the great walls. A tower is used in layers: plant floors without light, whole floors that work, some tall halls lit from end to end, and fewer lit floors the higher up. mean: of all rooms in this layer, for panes finer than a pixel;
    // wide: metres in a pixel, a layer finer than that melts into the mean of the tower. PERI_MOON_LAYERS=0: every pane by lot, as before.
    double wallRoom(P p,double q,int pane,double wide,double& mean)const{
        static const bool on_=[]{const char* e=std::getenv("PERI_MOON_LAYERS");return !(e&&*e=='0');}();if(!on_){mean=78.3;return wallLux(q);}
        double H=0;for(const Isle& o:isle)if(std::abs(p.y-o.c.y)<9000&&std::hypot(p.x-o.c.x,p.z-o.c.z)<1.25*o.r){H=std::abs(p.y-o.c.y);break;}
        const double high=std::clamp(H/2600,0.,1.);const int a=int(std::floor(p.x/620)),b=int(std::floor(p.z/620)),id=a*7919+b;const double deep=34+30*rnd(a,b,881);const int n=int(std::floor(p.y/deep+rnd(a,b,882)));
        const double r=rnd(id,n,883),rest=.8+13.5*(1-.4*high)+55.6*(.1+.507*(1-.6*high)),k=std::clamp((wide-.25*deep)/(.35*deep),0.,1.);
        if(r<.20){mean=4*(1-k)+rest*k;return rnd(pane,n,886)<.05?45.:1.5;}
        if(r>.91){const double all=150*(1-.4*high);mean=all*(1-k)+rest*k;return all;}
        const double on=(.25+.8*rnd(id,n,884))*(1-.6*high);mean=78.3*(.1+.78*on)*(1-k)+rest*k;return rnd(pane,n,886)<(rnd(id,int(std::floor(p.y/8.6)),885)<on?.88:.10)?wallLux(q):1.5;}
    static constexpr double Near=420;                                                       // metres round the camera in which single lamps are handed over; further off the mean light stands for them
    std::vector<char> lampIn;                                                               // per part: is there a lamp in it
    struct Bulb {P c,a,b,e;int mat=0,kind=0;};
    void bulbs(int which,P o,double far,std::vector<Bulb>& out)const{                        // o and far in the frame of the part
        const auto& q=f.part[size_t(which)];if(q.node.empty()||!lampIn[size_t(which)])return;int st[64],n=0;st[n++]=0;
        while(n){const auto& c=q.node[size_t(st[--n])];const double x=std::max({c.lo[0]-o.x,0.,o.x-c.hi[0]}),y=std::max({c.lo[1]-o.y,0.,o.y-c.hi[1]}),z=std::max({c.lo[2]-o.z,0.,o.z-c.hi[2]});if(x*x+y*y+z*z>far*far)continue;if(c.b>=0){st[n++]=c.a;st[n++]=c.b;continue;}
            for(int i=c.a;i<c.a-c.b;++i){const int k=q.order[size_t(i)];if(k>=0){const Solid& s=q.solid[size_t(k)];if(bright(s.mat)>0)out.push_back({s.c,s.u*s.h.x,s.v*s.h.y,s.w*s.h.z,s.mat,s.kind});}
                else {const Copy& e=q.copy[size_t(-1-k)];if(!lampIn[size_t(e.part)])continue;const size_t was=out.size();const P r=o-e.at;bulbs(e.part,{r.dot(e.u)/e.sx,r.dot(e.v)/e.sy,r.dot(e.w)/e.sz},far/std::min({e.sx,e.sy,e.sz}),out);
                    const auto turn=[&](P v){return e.u*(v.x*e.sx)+e.v*(v.y*e.sy)+e.w*(v.z*e.sz);};for(size_t j=was;j<out.size();++j){Bulb& g=out[j];g.c=e.at+turn(g.c);g.a=turn(g.a);g.b=turn(g.b);g.e=turn(g.e);}}}}
    }
    // One light index per original part, regardless of how often the
    // part is instanced. Exclude long lines resolved by the veil pass.
    std::vector<std::vector<int>> luminous;
    void indexEmitters(){
        luminous.resize(f.part.size());
        for(size_t i=0;i<f.part.size();++i){
            const auto& p=f.part[i];auto& to=luminous[i];
            for(size_t j=0;j<p.solid.size();++j){
                const Solid& s=p.solid[j];
                if(lightBody(s))to.push_back(int(j));
            }
            for(size_t j=0;j<p.copy.size();++j)
                if(!luminous[size_t(p.copy[j].part)].empty())to.push_back(-1-int(j));
        }
    }
    static bool lightBody(const Solid& s){return bright(s.mat)>0&&slim(s)==0;}
    void emit(int part,const Emission& to)const{
        const auto& p=f.part[size_t(part)];
        for(int i:luminous[size_t(part)]){
            if(i<0){
                const Copy& c=p.copy[size_t(-1-i)];
                emit(c.part,to.child(c.at,c.u*c.sx,c.v*c.sy,c.w*c.sz));
            }else{
                const Solid& s=p.solid[size_t(i)];
                to.body(s.c,s.u*s.h.x,s.v*s.h.y,s.w*s.h.z,
                        s.kind==civ::Oval?1:s.kind==civ::Cylinder?2:0,
                        peri::civ::lampvalue::listGlow(float(bright(s.mat))));
            }
        }
    }
    void emitterBounds(const Emission& to)const override{emit(root,to);}
    void lamps(P eye,std::vector<FormLamp>& out)const override{
        std::vector<Bulb> all;bulbs(root,eye,Near,all);const P down{0,-1,0};for(const Bulb& g:all){
            const P l=g.a.size()>=g.b.size()&&g.a.size()>=g.e.size()?g.a:g.b.size()>=g.e.size()?g.b:g.e;const int n=std::clamp(int(std::ceil(2*l.size()/6)),1,12);      // a long lamp is handed over as pieces of 6 m
            const double area=(g.kind==civ::Box?4.:M_PI)*(std::abs(g.b.cross(g.e).dot(down))+std::abs(g.a.cross(g.e).dot(down))+std::abs(g.a.cross(g.b).dot(down))),I=bright(g.mat)*area/n;const Lit own=g.mat==Flood?Lit{Cool,1}:lampAt(g.c,g.kind==civ::Box?0:std::max(g.a.size(),g.e.size()));const P q=(g.mat==Flood?tint(Flood):hue(own.use))*own.dim;
            for(int i=0;i<n;++i){FormLamp o;o.at=g.c+l*((2*i+1.)/n-1);if((o.at-eye).size()>Near+60)continue;o.power=q*peri::civ::lampvalue::listCandela(float(I));o.size=std::max(.02,std::sqrt(area/n/M_PI));o.aim=down;o.edge=g.mat==Flood?.15:-.15;o.full=g.mat==Flood?.55:.95;o.reach=std::clamp(std::sqrt(I/.12),6.,220.);if(islands()&&g.mat==Glim)if(const auto* q_=hallAt(o.at))o.power=o.power*std::min(1.,q_->lux/60)*lampBay(o.at,q_);out.push_back(o);}}
    }
    // Lit rooms from afar, PERI_CIV_FARWINDOWS=1 (unset or 0: walls without light, as before). The light itself comes from the real rooms, see civ-farwindows.hpp; here only: which wall has how much glass and what is behind it.
    // Only where a storey is finer than a pixel and paint() mixes the glass into the wall; nearer the real windows have to do it.
    static civ::farwindows::Wall windows(const Hit& h,double t,double pixel,P d,double busy=.5,double night=0){
        civ::farwindows::Wall q;const int m=h.mat;if(!(m==Bone||m==Ochre_||m==Rose_||m==Slate||m==Clay||m==Dust&&h.what&&h.what->kind==civ::Loft&&h.what->h.y>45)||std::abs(h.ln.y)>=.5||!h.what)return q;const Solid& s=*h.what;const double l=std::hypot(h.ln.x,h.ln.z);const P side{h.ln.z/l,0,-h.ln.x/l},e=h.at-s.c;      // side: up x normal
        double wide,low,high;if(s.kind==civ::Oval||s.kind==civ::Tube)return q;      // a bent tube has no flat side to lay a grid on: its storeys are bodies (seatOf)
        
        if(s.kind==civ::Cylinder){if(std::abs(s.v.y)<.95||std::min(s.h.x,s.h.z)<5)return q;const double R=(s.h.x+s.h.z)/2;wide=2*M_PI*R;q.bays=int(wide/3);q.bay=wide/q.bays;q.u=(std::atan2(e.dot(s.u)/s.h.x,e.dot(s.w)/s.h.z)+M_PI)*R;low=-s.h.y;high=s.h.y;}
        else{const P r=s.reach();wide=2*(std::abs(side.dot(s.u))*s.h.x+std::abs(side.dot(s.v))*s.h.y+std::abs(side.dot(s.w))*s.h.z);q.bays=int((wide-1.2)/3);q.u=e.dot(side)+q.bays*1.5;low=-r.y;high=r.y;}
        q.storeys=int((high-low-1)/3.9);if(q.bays<3||q.storeys<2){q=civ::farwindows::Wall{};return q;}      // ribs, masts, posts and low plinths have no windows
        if(rnd(int(h.key),33,4)<(q.storeys>14?.25+.7*busy:night>0?.72:.04+.62*busy*busy)){q.wide=2.7;q.high=2.7;}      // houses of glass: wall to wall and floor to ceiling, the frames between
        q.y=e.y-low-.6;q.house=h.key;q.glass=q.wide*q.high*q.bays*q.storeys/(wide*(high-low));
        const double use=rnd(int(h.key),31,2);q.mixed=night>0||use<.12+1.3*busy;q.night=night;if(!q.mixed)q.kind=civ::farwindows::Home;
        q.facing=std::abs(h.n.dot(d));const double w=t*pixel,flat=std::max(.15,std::sqrt(std::max(0.,1-d.y*d.y)));q.du=w/std::clamp(q.facing/flat,.1,1.);q.dy=w/flat;
        // A big tower is not one grid from foot to top. Bands of 5 to 9 storeys by use: closed walls and machine floors, halls behind high glass, homes and offices; upright strips without windows are lifts and stairs. Finer than a pixel: the mean of all bands. PERI_MOON_BANDS=0: one grid.
        static const bool bands=[]{const char* e_=std::getenv("PERI_MOON_BANDS");return !e_||*e_!='0';}();if(bands&&q.storeys>14){const int deep=5+int(rnd(int(h.key),41,6)*4.99),floor_=int(std::floor((e.y-low-.3)/3.9)),band=(floor_+int(rnd(int(h.key),42,6)*deep))/deep;const double r=rnd(int(h.key),band,43),k=std::clamp((w-5)/7,0.,1.);
            const bool shut=r<.22||rnd(int(h.key)+int(std::floor(q.u/21)),band/3,44)<.15;if(shut){if(!(k>0))return civ::farwindows::Wall{};q.glass*=.66*k;return q;}
            if(r>.86||floor_<3){const double was=q.wide*q.high;q.wide=2.8;q.high=3.1;q.glass*=(1-k)*(q.wide*q.high/std::max(1.,was))+k;}q.glass*=1-.34*k;}
        return q;
    }
    // CLOSED WALLS of the great bodies: machine floors and lift shafts have no windows, but they are not blank. Cells of about 10 m, each of one kind: plates with joints, louvres, bundles of pipes, recessed fields with a frame. What is finer than a pixel melts into its mean. PERI_MOON_PLATES=0: blank as before.
    static void plates(const Hit& h,double w0,P d,FormHit& out){
        static const bool on=[]{const char* e=std::getenv("PERI_MOON_PLATES");return !e||*e!='0';}();const int m=h.mat;if(!on||!h.what||out.windows.glass>0||!(m==Bone||m==Ochre_||m==Rose_||m==Slate||m==Clay||m==Dust)||std::abs(h.ln.y)>=.5||h.what->kind==civ::Oval||h.what->kind==civ::Tube)return;
        const Solid& s=*h.what;const double high=s.reach().y;if(high<12)return;const double w=w0/std::max(.2,std::abs(h.n.dot(d))),fade=std::clamp((5-w)/3,0.,1.);if(!(fade>0))return;
        const double l=std::hypot(h.ln.x,h.ln.z);const P side{h.ln.z/l,0,-h.ln.x/l},e=h.at-s.c;double u=e.dot(side),wide;
        if(s.kind==civ::Cylinder){if(std::abs(s.v.y)<.95||std::min(s.h.x,s.h.z)<5)return;const double R=(s.h.x+s.h.z)/2;u=(std::atan2(e.dot(s.u)/s.h.x,e.dot(s.w)/s.h.z)+M_PI)*R;wide=2*M_PI*R;}
        else wide=2*(std::abs(side.dot(s.u))*s.h.x+std::abs(side.dot(s.v))*s.h.y+std::abs(side.dot(s.w))*s.h.z);if(wide<12)return;
        const double y=e.y+high,U=10.5,V=7.8;const int j=int(std::floor(y/V)),i=int(std::floor(u/U)),key=int(h.key)*13+int(std::floor(10*h.ln.x))*7+int(std::floor(10*h.ln.z));
        const int big=int(std::floor(u/(3*U))),tall=j/3;const double r=rnd(key+big,tall,951)<.55?rnd(key+big,tall,952):rnd(key+i,j,953),own=rnd(key+i,j,954);      // neighbours often belong to one installation
        const auto see=[&](double pitch){return std::clamp(pitch/(2.5*std::max(w,1e-4))-.5,0.,1.);};const double a=u-i*U,b=y-j*V;double k=.90+.20*own*see(U)+.10*(1-see(U)),bend=0,rise=0;
        const auto wave=[](double x){return x-std::floor(x);};
        if(r<.38){const double pu=own<.5?2.1:3.5,g=line(u,pu,.05,w)+line(y,own<.3?1.3:2.6,.05,w);const int pi_=int(std::floor(u/pu)),pj=int(std::floor(y/(own<.3?1.3:2.6)));k*=1+see(pu)*.16*(rnd(key+pi_,pj,955)-.5);k*=1-.55*std::min(1.,g);}
        else if(r<.60){const double f=wave(y/.65),q=see(.65);const bool frame=a<.35||a>U-.35||b<.4||b>V-.4;if(!frame){k*=.66*(1-q)+q*(f<.42?.30:.55+.55*f);rise=q*(f<.42?0:.55);}else k*=1.05;}
        else if(r<.80){const double pitch=own<.5?1.1:1.9,f=2*wave(u/pitch)-1,q=see(pitch);k*=(1-q)*.82+q*(std::abs(f)>.86?.35:1.);bend=q*std::clamp(f,-.86,.86);if(b<.5||(b>V/2&&b<V/2+.3)){k*=1-.45*see(.5);bend*=.3;}}
        else{const double in=std::min(std::min(a,U-a),std::min(b,V-b));const double q=see(1.2);k*=in<.8?1.06:(1-q)*.78+q*(in<1.05?.32:.80);if(in>1.05)k*=1-.4*line(b,1.95,.06,w);}
        k=1+fade*(k-1);out.colour=out.colour*k;if(bend!=0||rise!=0){const P t=std::abs(h.n.y)<.99?P{h.n.z,0,-h.n.x}.unit():side;P n=(h.n*std::sqrt(std::max(.1,1-bend*bend))+t*(fade*bend)+P{0,-fade*rise,0}).unit();out.normal=n.dot(d)>-.02?(n-d*(n.dot(d)+.02)).unit():n;}
    }
    // Mean light from afar, where single lamps are finer than a pixel: lumens of the lamps that stand there over the area, .6 of it landing on the ground; see the plan of roads and yards.
    static double frontLux(int lane){return .25*meanLux(lane==2?MainLit:RoadLit);}      // the lamps of a street send six tenths of their light to the ground, the rest to the house fronts on both sides, up to 12 m
    static double meanLux(int mat){static const bool on=[]{const char* e=std::getenv("PERI_MOON_MEANLAMPS");return !(e&&*e=='0');}();return !on?0.:mat==MainLit?58.:mat==RoadLit?5.8:mat==YardLit?18.:0.;}      // PERI_MOON_MEANLAMPS=0: lit streets come from elsewhere (agent a2716aafb23dbe1df)
    static double grain(P p,unsigned key){const int i=int(std::floor(p.x)),j=int(std::floor(p.y)),k=int(std::floor(p.z));const auto s=[](double v){return v*v*(3-2*v);};const double u=s(p.x-i),v=s(p.y-j),w=s(p.z-k);const auto q=[&](int a,int b,int c){return rnd(i+a+int(key&1023)*7,j+b,k+c);};const auto l=[](double a,double b,double t){return a+(b-a)*t;};
        return l(l(l(q(0,0,0),q(1,0,0),u),l(q(0,1,0),q(1,1,0),u),v),l(l(q(0,0,1),q(1,0,1),u),l(q(0,1,1),q(1,1,1),u),v),w);}
    // No green of our own: beds are bare soil until the planet's own plant maker puts plants there, and copper is not painted green. PERI_MOON_GREEN=1: the old colours, only to compare.
    static bool painted(){static const bool on=[]{const char* q=std::getenv("PERI_MOON_GREEN");return q&&*q=='1';}();return on;}
    // The colour of a stuff seen from afar, as paint() gives it on average. PERI_MOON_MEANTONE=0: only direction and glass are averaged.
    static P meanTone(int mat){static const P tone[29]={{.21,.195,.18},{.66,.63,.57},{.56,.33,.14},{.50,.27,.20},{.25,.28,.31},{.80,.57,.24},{.42,.41,.40},{.47,.445,.40},{.30,.32,.34},{.43,.39,.33},{.16,.115,.075},{.03,.04,.10},{.80,.80,.78},{.5,.05,.03},{.016,.022,.030},{.90,.90,.89},{.85,.82,.74},{.16,.115,.075},{.44,.31,.21},{.085,.062,.05},{.80,.80,.80},{.105,.099,.103},{.103,.081,.075},{.084,.079,.082},{.145,.143,.146},{.165,.158,.152},{.85,.86,.84},{.180,.174,.168},{.9,.9,.9}};
        if(mat==Ochre_||mat==Rose_||mat==Clay){const double k=mat==Rose_?.05:mat==Clay?.25:.22;return tone[mat-Rib]*k+P{.44,.395,.335}*(1-k);}if(mat==Slate)return tone[mat-Rib]*.4+P{.29,.28,.265}*.6;      // the same shares as in paint(), so that near and far keep one colour
        return tone[std::clamp(mat-int(Rib),0,28)];}
    static bool goldLids(){static const bool on=[]{const char* q=std::getenv("PERI_MOON_LIDMEAN");return civ::farmean::mode()&&(!q||*q!='0');}();return on;}
    static bool meanTones(){static const bool on=[]{const char* q=std::getenv("PERI_MOON_MEANTONE");return !q||*q!='0';}();return on;}
    void paint(const Hit& h,double w,FormHit& r,double lit=-1)const{      // lit: share of the wall's glass to mix into its colour, -1: by width as before
        static const P tone[29]={{.21,.195,.18},{.66,.63,.57},{.56,.33,.14},{.50,.27,.20},{.25,.28,.31},{.80,.57,.24},{.42,.41,.40},{.47,.445,.40},{.16,.34,.28},{.43,.39,.33},{.07,.15,.035},{.03,.04,.10},{.80,.80,.78},{.5,.05,.03},{.016,.022,.030},{.90,.90,.89},{.85,.82,.74},{.16,.115,.075},{.44,.31,.21},{.085,.062,.05},{.80,.80,.80},{.40,.37,.325},{.36,.265,.195},{.285,.28,.275},{.145,.143,.146},{.165,.158,.152},{.85,.86,.84},{.180,.174,.168},{.9,.9,.9}};
        const int m=std::clamp(h.mat-int(Rib),0,28)+Rib;P c=tone[m-Rib];if((m==Garden||m==Verd)&&!painted())c=m==Garden?tone[Soil-Rib]:P{.30,.32,.34};double rough=.85,metal=0;const P p=h.at;const double steep=std::abs(h.ln.y);
        double u=p.x*h.ln.z-p.z*h.ln.x;if(h.what&&(h.what->kind==civ::Cylinder||h.what->kind==civ::Oval)){const P e=p-h.what->c;u=std::atan2(e.z/h.what->h.z,e.x/h.what->h.x)*h.what->h.x;}
        if((m==Ochre_||m==Rose_||m==Clay)&&h.what&&std::max({h.what->h.x,h.what->h.y,h.what->h.z})>5){const double keep_=m==Clay?.25:m==Rose_?.05:.22;c=c*keep_+P{.44,.395,.335}*(1-keep_);}if(m==Slate&&h.what&&std::max({h.what->h.x,h.what->h.y,h.what->h.z})>5)c=c*.4+P{.29,.28,.265}*.6;      // whole buildings are baked dust; only small things carry full paint
        if(m!=Plate_&&m!=Water&&m<LandPale)c=c*(1+.22*(rnd(int(h.key),3,1)-.5));const double fine=std::clamp(1.4-w/9,0.,1.);if(fine>0&&m!=Plate_&&m!=Water&&m<LandPale)c=c*(1+fine*.16*(rnd(int(std::floor(u/9)),int(std::floor(p.y/12.6)),int(h.key))-.5));
        if(steep<.6&&m<LandPale&&(m==Rib||m==Bone||m==Ochre_||m==Rose_||m==Slate||m==Clay||m==Dust)&&w<4){      // joints between the plates of a wall, 24 cm of shadow and dirt; finer than a pixel they are its mean
            const auto line=[&](double q,double wide_){const double e=std::abs(q-wide_*std::round(q/wide_));return std::clamp((.12+w*.5-e)/std::max(w,.02),0.,std::min(1.,.24/std::max(w,.02)));};const double j=std::max(line(u,9),line(p.y,12.6));c=c*(1-.5*j*std::clamp((4-w)/2,0.,1.));}
        const bool great=h.what&&h.what->kind==civ::Loft&&h.what->h.y>40&&steep<.6&&m<LandPale&&m!=Vault&&m!=Mirror;if(great){      // a wall of hundreds of metres: plates of three sizes, each its own cast; hatches; dust and rust that ran down from the joints
            const auto see=[&](double size){return std::clamp(size/(2.5*std::max(w,.01))-.6,0.,1.);};const auto cell=[&](double a_,double b_,int key_){return rnd(int(std::floor(u/a_))+int(h.key)*31,int(std::floor(p.y/b_)),key_)-.5;};
            c=c*(1+.20*see(54)*cell(54,37.8,71)+.16*see(18)*cell(18,12.6,72)+.10*see(6)*cell(6,4.2,73));
            const double k1=see(5);if(k1>0){const double U=u/18,V=p.y/12.6,fu=(U-std::floor(U))*18,fv=(V-std::floor(V))*12.6,r=rnd(int(std::floor(U))+int(h.key)*17,int(std::floor(V)),74);if(r<.30){const double hw=r<.1?1.3:2.4,hh=r<.1?2.2:1.5,e=std::max(std::abs(fu-9)-hw,std::abs(fv-6)-hh);if(e<.35)c=c*(1-k1*(e>-.2?.55:.30));}}
            const double k2=see(9);if(k2>0){const double V=p.y/37.8,down=1-(V-std::floor(V)),r1=grain({u/2.6,std::floor(V)*3.1,p.y/260},h.key+5),r2=grain({u/7.5,std::floor(V)*1.7,p.y/400},h.key+6),run=std::clamp((r1*.6+r2*.4-.50)*5,0.,1.)*std::clamp(1.25-down*(1+.9*r2),0.,1.);c={c.x*(1-.30*k2*run),c.y*(1-.36*k2*run),c.z*(1-.42*k2*run)};}}
        P lying{.43,.40,.355};if(m>=LandPale&&m<=LandGrey){      // the rock: dark basalt low down, grey above it, pale highland on top; old quarters browned, young ones fresh. The stuff of a plate only shifts it a little
            const auto mix=[](P a,P e,double k){return a*(1-k)+e*k;};const double up=std::clamp((p.y+420+520*(grain(p*(1/2600.),31)-.5))/1000,0.,1.),old=std::clamp((grain(p*(1/3400.),32)-.42)*4,0.,1.);
            P q=up<.5?mix({.052,.049,.052},{.078,.073,.077},up*2):mix({.078,.073,.077},{.122,.115,.120},up*2-1);q=mix(q,{q.x*1.06,q.y*.96,q.z*.84},old);      // measured outside the city in the engine, by day: .07 to .105, nearly grey
            const double k=m==LandPale?1.10:m==LandGrey?.88:1.;c={q.x*k,q.y*k,q.z*k};if(m==LandClay)c={c.x*1.05,c.y*.93,c.z*.82};lying=mix(q,{.118,.110,.114},.6);}
        if(m>=LandPale&&m!=WhiteMark)c=c*(1+.18*(grain(p*(1/900.),3)-.5)+.13*(grain(p*(1/210.),4)-.5)*std::clamp(1.4-w/150,0.,1.)+.16*(grain(p*(1/31.),5)-.5)*std::clamp(1.4-w/22,0.,1.));      // open ground: pressed and banked dust, without the edges of the plates it lies on
        if(m>=LandPale&&m<RoadLit&&h.ln.y>.5){const double big=grain(p*(1/1500.),21)*.6+grain(p*(1/520.),22)*.4,lie=std::clamp((big-.50)*9,0.,1.)*(.72+.28*grain(p*(1/64.),23));c=c*(1-.45*lie)+lying*(.45*lie);}      // dust, lying where nobody drives: soft pale areas across several fields
        if(w<.6&&(m==Rib||m==Bone||m==Dust||m==Deck||m==Clay)){const double k=std::clamp(1.3-w/.45,0.,1.);c=c*(1+k*(.17*(grain(p*(1/1.7),h.key)-.5)+(w<.12?.13*(grain(p*(1/.23),h.key+1)-.5):0)));if((m==Dust||m==Deck)&&h.ln.y>.9){const double dirt=std::clamp((grain(p*(1/3.1),11)*.6+grain(p*(1/.8),12)*.4-.50)*4,0.,1.);c=c*(1-.24*k*dirt);rough=.85+.1*dirt;}}      // what the sinter was baked from: coarse and fine dust, uneven
        // WEAR of the street stones (moon-street.inc paving(): lofts 5 cm thick). Only colour and roughness, no body and no ray more: dust in the joints and blown along both sides, a paler polished track in the middle,
        // broken corners, soft stains, the tones of the stones nearer to each other. Every size leaves before it is finer than the pixel, near and far keep one mean. PERI_MOON_WEAR=0: as before.
        static const bool worn_=[]{const char* q=std::getenv("PERI_MOON_WEAR");return !q||*q!='0';}();
        if(worn_&&(m==Deck||m==Dust||m==Bone)&&h.ln.y>.9&&h.what&&h.what->kind==civ::Loft&&std::abs(h.what->h.z-.05)<1e-6&&std::abs(h.what->c.y+.05)<.02){
            const double r_=std::hypot(p.x,p.z),off=r_-44-23*std::max(0.,std::round((r_-44)/23)),walk=std::exp(-off*off/1.7),side=std::clamp((std::abs(off)-1.5)/1.4,0.,1.);const auto keep=[&](double size){return std::clamp(1.5-2*w/size,0.,1.);};
            const auto wave=[&](double size,unsigned k){return (grain({p.x/size,.5,p.z/size},k)-.5)*keep(size);};const double broad=wave(3.1,701),mid=wave(.7,702),fine=wave(.09,703);
            const civ::Solid& b=*h.what;const P l=p-b.c;const double e1=b.h.x-std::abs(l.dot(b.u)),e2=b.h.y-std::abs(l.dot(b.v)),edge=std::max(0.,std::min(e1,e2)),corner=std::max(0.,std::max(e1,e2)),near_=keep(.09);
            const double joint=near_*std::exp(-edge/.03*(1-.9*mid))+(1-near_)*std::min(1.,.03*(1/b.h.x+1/b.h.y));      // from afar the mean over the stone of what is drawn near
            const double chip=rnd(int(h.key),(l.dot(b.u)>0)+2*(l.dot(b.v)>0),704)<.4?keep(.08)*std::clamp((.05*(1+2*fine)-edge-.5*corner)/.012,0.,1.):0;const P even{.44,.415,.37},dust{.27,.255,.235};
            c=c*.5+even*.5;c=c*(1+.13*(walk-.45)+.20*mid+.16*fine);const double blown=std::clamp(.12+.45*side*side+.60*broad+.35*mid-.10*walk,0.,.8),fill=std::clamp(.75*joint+blown*(1-.75*joint),0.,.95);c=c*(1-fill)+dust*((1+.25*fine)*fill);
            const double stain=.30*std::clamp((grain({p.x/1.7,.5,p.z/1.7},705)-.70)/.18,0.,1.)*keep(1.7)*(1-fill);c=c*(1-stain-.35*chip);rough=std::clamp(.80+.15*fill-.18*walk*(1-fill),.3,1.);}
        if(m==Vault){rough=.10;metal=.85;}                                               // coated with gold against the sun; seen like this only where nothing lies behind it
        else if(m==Cable){metal=.6;rough=.45;}
        else if(m==Verd){metal=.3;rough=.5;}
        else if(m==Solar||m==SolarOld){rough=m==Solar?.12:.3;}
        else if(m==Water){rough=.035;}
        else if(m==Mirror){rough=.03;metal=1;}
        else if(m==Glim){const double k=peri::civ::lampvalue::listGlow(float(bright(Glim)))/10.04;r.glow={12.5*k,9.7*k,6.2*k};}      // the shining body of a lamp, 2,500 cd/m2; warm white, 10.04 = brightness of the colour
        else if(m==Flood){const double k=peri::civ::lampvalue::listGlow(float(bright(Flood)))/10.;r.glow=tint(Flood)*(10*k);}
        else if(m==WhiteMark){r.glow=MarkWhite;}
        else if(m==Beacon){r.glow={2.2,.10,.05};}                              // marker lamp, a real body of 3 m on a mast
        else if((m==Bone||m==Ochre_||m==Rose_||m==Slate||m==Clay)&&steep<.6){                          // share of glass in a wall, only where a storey of 4.2 m is no longer to be made out
            const double pane=lit>=0?lit:.27*std::clamp((w-3)/6,0.,1.);c=c*(1-pane)+P{.03,.036,.042}*pane;rough=.85-.3*pane;}
        r.colour=c;r.rough=rough;r.metal=metal;
    }
    static constexpr P MarkWhite{6.2,6.0,5.6};                                              // about 1,500 cd/m2, a globe of 2.6 m
    // MAST LAMPS below a pixel: every beacon of the city once more in a tree of its own, asked with a wide ray. Each hides the share of the pixel it really covers and shines that much, spread softly over its neighbours: it neither drops out nor flickers.
    struct Mark {float c[3];std::int16_t v[2];float r,l;std::uint8_t dim,mat;      // direction as a point of the octahedron, dim in 255 steps
        static double sg(double x){return x<0?-1.:1.;}
        void put(const Solid& s){c[0]=float(s.c.x);c[1]=float(s.c.y);c[2]=float(s.c.z);const double n=std::abs(s.v.x)+std::abs(s.v.y)+std::abs(s.v.z);double x=s.v.x/n,y=s.v.z/n;if(s.v.y<0){const double q=(1-std::abs(y))*sg(x),w=(1-std::abs(x))*sg(y);x=q;y=w;}v[0]=std::int16_t(std::lround(x*32767));v[1]=std::int16_t(std::lround(y*32767));r=float(s.h.x);l=float(s.h.y);dim=std::uint8_t(std::lround(std::clamp(s.h.z,0.,1.)*255));mat=std::uint8_t(s.mat);}
        P way()const{double x=v[0]/32767.,z=v[1]/32767.;const double y=1-std::abs(x)-std::abs(z);if(y<0){const double q=(1-std::abs(z))*sg(x),w=(1-std::abs(x))*sg(z);x=q;z=w;}return P{x,y,z}.unit();}};
    // Joins the lowest branches of a tree until a leaf holds up to `most` bodies: far fewer nodes, the same bodies in the same order.
    static void thicken(civ::Part& q,int most){if(q.node.empty())return;std::vector<int> from(q.node.size()),n(q.node.size());std::vector<char> whole(q.node.size());
        const auto count=[&](const auto& self,int i)->void{const auto& c=q.node[size_t(i)];if(c.b<0){from[size_t(i)]=c.a;n[size_t(i)]=-c.b;whole[size_t(i)]=1;return;}self(self,c.a);self(self,c.b);const size_t a=size_t(c.a),b=size_t(c.b);from[size_t(i)]=std::min(from[a],from[b]);n[size_t(i)]=n[a]+n[b];whole[size_t(i)]=whole[a]&&whole[b]&&(from[a]+n[a]==from[b]||from[b]+n[b]==from[a]);};
        std::vector<civ::Part::Node> out;const auto copy=[&](const auto& self,int i)->int{const int me=int(out.size());const auto c=q.node[size_t(i)];out.push_back(c);if(c.b<0)return me;if(whole[size_t(i)]&&n[size_t(i)]<=most){out[size_t(me)].a=from[size_t(i)];out[size_t(me)].b=-n[size_t(i)];return me;}const int l=self(self,c.a),m=self(self,c.b);out[size_t(me)].a=l;out[size_t(me)].b=m;return me;};
        count(count,0);copy(copy,0);out.shrink_to_fit();q.node.swap(out);}
    std::vector<Mark> mark;      // the lamps of m
    Forest m=Forest::noEight();int marks=-1;std::vector<char> markIn,rowIn,wallIn;
    // ROWS OF LAMPS below a pixel: a ridge lamp is .6 m wide and 60 m long. One ray hits it by luck, and a row of them becomes a row of white dots that twinkle in motion. Finer than a pixel its body is left out, and it is a thin layer
    // that covers the share of the pixel it really covers: a steady line with the same light. slim(): half width of such a lamp, 0: not a long one. PERI_MOON_LINES=0: the bodies alone, as before.
    static double slim(const Solid& s){static const bool on=[]{const char* q=std::getenv("PERI_MOON_LINES");return !q||*q!='0';}();if(!on||s.mat!=Glim||s.kind!=civ::Box)return 0;double a=s.h.x,b=s.h.y,c=s.h.z;if(a>b)std::swap(a,b);if(b>c)std::swap(b,c);if(a>b)std::swap(a,b);return c<5*b?0:.8*b;}
    static P glimGlow(){static const double k=peri::civ::lampvalue::listGlow(2500.f)/10.04;return {12.5*k,9.7*k,6.2*k};}
    void gather(int which,P at,P u,P v,P w,Build& to)const{const auto& q=f.part[size_t(which)];const auto turn=[&](P p){return u*p.x+v*p.y+w*p.z;};for(const Solid& s:q.solid)if(s.mat==Beacon||s.mat==WhiteMark){const double r=std::max(.3,turn({0,1,0}).size()*std::min({s.h.x,s.h.y,s.h.z}));to.put(civ::Oval,at+turn(s.c),{r,r,r},s.mat);}
            else if(const double r=slim(s);r>0){const P e=s.h.x>=s.h.y&&s.h.x>=s.h.z?s.u*s.h.x:s.h.y>=s.h.z?s.v*s.h.y:s.w*s.h.z,l=turn(e),c=at+turn(s.c);const auto* hall=islands()?hallAt(c):nullptr;const double dim=!islands()?1.:hall?std::clamp(std::min(1.,hall->lux/60)*lampBay(c,hall),.02,1.):.75;Solid& q=to.put(civ::Cylinder,c,{r,l.size(),dim},Glim);      // the third measure is no size here: how far the hall is dimmed
                q.v=l.unit();q.u=(std::abs(q.v.y)<.9?P{0,1,0}:P{1,0,0}).cross(q.v).unit();q.w=q.u.cross(q.v);}
        for(const Copy& c:q.copy)if(markIn[size_t(c.part)])gather(c.part,at+turn(c.at),turn(c.u*c.sx),turn(c.v*c.sy),turn(c.w*c.sz),to);}
    void gatherMarks(){static const bool on=[]{const char* q=std::getenv("PERI_MOON_MARKS");return !q||*q!='0';}();rowIn.assign(f.part.size(),0);wallIn.assign(f.part.size(),0);for(const auto& set:bay)for(int p:set)wallIn[size_t(p)]=1;for(const auto& r:fronts)rowIn[size_t(r.first)]=char(1+r.second);if(!on)return;for(const auto& p:f.part){bool in=false;for(const Solid& s:p.solid)in|=s.mat==Beacon||s.mat==WhiteMark||slim(s)>0;for(const Copy& c:p.copy)in|=markIn[size_t(c.part)]!=0;markIn.push_back(in);}
        const bool was=Forest::bare;Forest::bare=false;Build b;gather(root,{0,0,0},{1,0,0},{0,1,0},{0,0,1},b);std::fprintf(stderr,"moon: %zu mast lamps\n",b.all.size());marks=m.add(b.take());Forest::bare=was;
        // Only what the wide ray asks for is kept, 28 bytes a lamp in the order of the tree instead of a whole body of 192: 1.4 million of them were 340 MB.
        auto& q=m.part[size_t(marks)];mark.reserve(q.order.size());for(int i:q.order){const Solid& s=q.solid[size_t(i)];mark.emplace_back();mark.back().put(s);}
        std::vector<Solid>().swap(q.solid);std::vector<int>().swap(q.order);thicken(q,6);std::fprintf(stderr,"moon: lamps from afar: %.1f MB\n",(mark.size()*sizeof(Mark)+q.node.size()*sizeof(q.node[0]))/1e6);}
    static bool islands(){static const bool on=[]{const char* q=std::getenv("PERI_MOON_ISLANDS");return !q||*q!='0';}();return on;}
    double crowdAt(P p)const{for(const Isle& o:isle){if(o.crowd.empty()||p.y<o.c.y-9000||p.y>o.c.y+7000)continue;const double X=p.x-o.c.x,Z=p.z-o.c.z;if(X*X+Z*Z>1.3*o.r*o.r)continue;const double c=std::cos(o.turn),s=std::sin(o.turn),half=(o.n-1)/2.,x=(X*c-Z*s)/o.step+half,z=(X*s+Z*c)/o.step+half;if(x<0||z<0||x>=o.n-1||z>=o.n-1)continue;const int i=int(x),k=int(z);const double u=x-i,w=z-k;const auto at=[&](int a,int e){return double(o.crowd[size_t(k+e)*size_t(o.n)+size_t(i+a)]);};return std::clamp((at(0,0)*(1-u)+at(1,0)*u)*(1-w)+(at(0,1)*(1-u)+at(1,1)*u)*w,0.,1.);}return .5;}      // no survey here (slope towns, small islands): a place like any other
    // How many rooms are lit follows how thick the town stands: half as many as the common share at its edge, twice as many in the cores. roomLux: the mean of luxOf over all rooms of such a street.
    static double awake(double thick){return .5+1.6*thick;}
    static double roomLux(double thick){return !islands()?15.:44*awake(thick);}
    static double luxOf(double q){return !islands()?15.:q<.08?260.:q<.24?110.:q<.46?26.:3.;}
    static constexpr double Bucket=600,Spill=600;
    const typename Isle::Hall* hallAt(P p)const{for(const Isle& o:isle){if(!o.wide||p.y<o.c.y-9000||p.y>o.c.y+7000)continue;const double X=p.x-o.c.x,Z=p.z-o.c.z;if(X*X+Z*Z>1.3*o.r*o.r)continue;const double c=std::cos(o.turn),s=std::sin(o.turn),x=X*c-Z*s,z=X*s+Z*c;const int i=int(std::floor(x/Bucket))+o.wide/2,k=int(std::floor(z/Bucket))+o.wide/2;if(i<0||k<0||i>=o.wide||k>=o.wide)continue;
            const Isle::Hall* best=nullptr;double least=1.25;for(int e:o.where[size_t(k)*size_t(o.wide)+size_t(i)]){const Isle::Hall& h=o.hall[size_t(e)];const double q=std::hypot(x-h.x,z-h.z)/h.r;if(q<least)least=q,best=&h;}if(best)return best;}return nullptr;}
    // At night a great hall does not burn from end to end: quarters of 110 m sleep, burn half or work. One answer for its lamps and for its look from afar; wide: size of a pixel, m; finer than that shows the mean .65. PERI_MOON_BAYS=0: even.
    static constexpr double BayMean=.65;
    static bool lampBays(){static const bool on=[]{const char* q=std::getenv("PERI_MOON_BAYS");return !q||*q!='0';}();return on&&islands();}
    // Long halls: whole bays of 78 m across the length. Domes: sectors of 15 degrees between the ribs. cx, cz: the hall's middle in the city; ax, az: its length, 0: round.
    static double lampBay(P p,const typename Isle::Hall* h,double wide=0){if(!h||h->r<250||!lampBays())return 1;const int id=int(h->x)*31+int(h->z);const double X=p.x-h->cx,Z=p.z-h->cz,far_=std::clamp((wide-25)/50,0.,1.);const auto one_=[&](int k){const double q=rnd(id,k,99);return q<.31?.05:q<.55?.45:1.17;};
        const bool long_=h->ax!=0||h->az!=0;const double g=std::hypot(X,Z),step=long_?78:std::max(1.,g*T/24),at=long_?(X*h->ax+Z*h->az)/78:(std::atan2(Z,X)/T+.5)*24;const int k=int(std::floor(at));const double u=(at-k-.5)*step,edge=step/2-std::abs(u),t=std::clamp(.5-edge/8,0.,.5);int n=k+(u<0?-1:1);if(!long_)n=(n+24)%24;const double v=one_(long_?k:k%24)*(1-t)+one_(n)*t,mid=long_?0:std::clamp(1.4-g/50,0.,1.),m=std::max(far_,mid);return v*(1-m)+BayMean*m;}
    // Light of the lit roofs and main roads on what stands beside or hangs over them, lux; see land(). near: from the side onto the ground, up: from below.
    // Two parts, each a share of the light on the hall's floor: .26 = what floor and houses throw back out through the glass; .70 = straight from the lamps under the roof, a layer that shines down and to the sides, through clear glass at a slant. The second was missing: a hall with 110 lux inside stood on black ground.
    // from: the same light with its direction, so that every heap, stone and wall turned to a lit hall catches it: E = max(0, n.from). Worked out hall by hall; the grid of 150 m washed the bright edge away. PERI_MOON_SPILL=0: the grid.
    static bool spill(){static const bool on=[]{const char* q=std::getenv("PERI_MOON_SPILL");return !q||*q!='0';}();return on;}
    static constexpr double BeamCell=110;      // squares of the far lamps
    bool cityLight(P p,double& side,double& below,P* from=nullptr,P* tone=nullptr,const P* eye=nullptr,double lamps=0)const{side=below=0;P mix{0,0,0};double all_=0;if(tone)*tone=hue(Warm);if(from)*from={0,0,0};for(const Isle& o:isle){if(o.n<2||p.y<o.c.y-9000||p.y>o.c.y+7000)continue;const double X=p.x-o.c.x,Z=p.z-o.c.z;if(X*X+Z*Z>1.3*o.r*o.r)continue;const double c=std::cos(o.turn),s=std::sin(o.turn),half=(o.n-1)/2.,x=(X*c-Z*s)/o.step+half,z=(X*s+Z*c)/o.step+half;if(x<0||z<0||x>=o.n-1||z>=o.n-1)continue;
            const int i=int(x),k=int(z);const double u=x-i,w=z-k;const auto at=[&](const std::vector<float>& g){const size_t q=size_t(k)*size_t(o.n)+size_t(i);return (g[q]*(1-u)+g[q+1]*u)*(1-w)+(g[q+size_t(o.n)]*(1-u)+g[q+size_t(o.n)+1]*u)*w;};
            const double h=p.y-o.c.y-at(o.base);const auto soft=[](double q){q=std::clamp(q,0.,1.);return q*q*(3-2*q);};const double edge=soft((1.14*o.r-std::sqrt(X*X+Z*Z))/500)*soft((h+450)/300)*soft((o.c.y+7000-p.y)/500);if(!(edge>0))continue;const double high_=edge*std::exp(-std::max(0.,h-60)/260);
            if(from&&lamps>0&&o.beamWide){const double lx=X*c-Z*s,lz=X*s+Z*c,ly=p.y-o.c.y;const int bi=int(std::floor(lx/BeamCell))+o.beamWide/2,bk=int(std::floor(lz/BeamCell))+o.beamWide/2;if(bi>=0&&bk>=0&&bi<o.beamWide&&bk<o.beamWide){const size_t cell_=size_t(bk)*size_t(o.beamWide)+size_t(bi);for(int j=o.beamFrom[cell_];j<o.beamFrom[cell_+1];++j){const auto& l=o.beam[size_t(o.beamIn[size_t(j)])];const double ex=l.x-lx,ey=l.y-ly,ez=l.z-lz,g=std::sqrt(ex*ex+ez*ez);if(ey<=.3||g>=l.r)continue;const double rr=ex*ex+ey*ey+ez*ez,r=std::sqrt(rr),down_=ey/r;
                const double beam_=l.flood?soft((down_-.15)/.40):soft((down_+.15)/1.10),E=lamps*l.cd*beam_*soft((l.r-g)/(l.r/3))/(rr+.5);if(!(E>.01))continue;const Lit own=l.flood?Lit{Cool,1}:lampAt(p,.42);const double k=E*(l.flood?1.:own.dim)/r;const double hx=ex*k,hz=ez*k;*from=*from+P{hx*c+hz*s,ey*k,hz*c-hx*s};if(tone){const double w_=E*down_;mix=mix+(l.flood?tint(Flood):hue(own.use))*w_;all_+=w_;}}}}
            if(from&&spill()&&o.wide){const double lx=X*c-Z*s,lz=X*s+Z*c;const int bi=int(std::floor(lx/Bucket))+o.wide/2,bk=int(std::floor(lz/Bucket))+o.wide/2;if(bi>=0&&bk>=0&&bi<o.wide&&bk<o.wide)for(int e:o.lit[size_t(bk)*size_t(o.wide)+size_t(bi)]){const auto& l=o.hall[size_t(e)];if(!(l.foot>0))continue;const double ex=l.x-lx,ez=l.z-lz,g=std::sqrt(ex*ex+ez*ez),q=std::max(0.,g-l.foot),end=soft((Spill-q)/350);if(!(end>0))continue;
                    double own_=1;if(eye&&g<l.foot&&h>12&&lampBays()){      // the outside of a hall's own roof: its lamps hang below it and reach it only through the panes. Seen from inside (eye below the roof) everything stays as it is
                        const P v=*eye-o.c;const double ax=l.x-(v.x*c-v.z*s),az=l.z-(v.x*s+v.z*c),in_=(1-soft((std::sqrt(ax*ax+az*az)/l.foot-1)/.15))*(1-soft((v.y-at(o.base)-.8*l.high)/(.6*l.high)));own_=1-.88*(1-in_)*soft((l.foot-g)/(.25*l.foot))*soft((h-12)/40);}
                    const double flat=own_*(l.r>=250&&lampBays()?BayMean:1.)*high_*end*l.lux*(.26+.70)*.5*(1-q/std::sqrt(q*q+l.high*l.high)),k=g>1?q/(g*(.5*l.high)):0;const double hx=ex*k,hz=ez*k;*from=*from+P{flat*(hx*c+hz*s),flat,flat*(hz*c-hx*s)};if(tone){mix=mix+hue(l.use)*flat;all_+=flat;}}}      // the hall's middle stands half its height up
            else side+=high_*at(o.near);below+=edge*at(o.up)/(1+std::pow(std::max(0.,h)/700,2));}if(tone&&lampTypes()&&all_>0)*tone=mix*(1/all_);return side>0||below>0||(from&&from->y>0);}
    // PERI_MOON_LUXTEST=1: 24 fixed points, printed bit by bit, to compare machines.
    void axisTest()const{if(!std::getenv("PERI_MOON_AXIS"))return;for(int band=0;band<48;++band){double best=1e9,at=0,dir=0;for(int j=0;j<20;++j)for(int k=0;k<720;++k){const double y=band*250+j*12.5+3,a=T*k/720;Hit h;h.t=6000;if(walk(root,{0,y,0},{std::cos(a),0,std::sin(a)},1e-3,0,h,false,1,1,false)&&h.t<best)best=h.t,at=y,dir=a*180/M_PI;}std::fprintf(stderr,"AXIS %5d to %5d m: free to %.0f m%s, nearest at %.0f m height, %.0f degrees\n",band*250,band*250+250,best<1e8?best:6000.,best<1e8?"":" or more",at,dir);}}
    // PERI_MOON_RAYS=file: lines "name ox oy oz dx dy dz" in the frame of the city; tells what each ray meets, one after the other. Only a test.
    void rayWhat()const{const char* q_=std::getenv("PERI_MOON_RAYS");if(!q_)return;std::FILE* in=std::fopen(q_,"r");if(!in)return;char name[64];P o,d;while(std::fscanf(in,"%63s %lf %lf %lf %lf %lf %lf",name,&o.x,&o.y,&o.z,&d.x,&d.y,&d.z)==7){d=d.unit();double from=1e-3;for(int k=0;k<4;++k){Hit h;h.t=1e6;int floor=-1;if(!look(o,d,from,0,h,floor)){std::fprintf(stderr,"RAY %s %d: nothing more\n",name,k);break;}const P p=o+d*h.t;
        const char* kind="ground";double r[3]={0,0,0};P up{0,0,0};if(h.what){static const char* names[]={"k0","k1","k2","k3","k4","k5","k6","k7","k8","k9","k10","k11"};kind=names[std::clamp(int(h.what->kind),0,11)];r[0]=h.what->h.x;r[1]=h.what->h.y;r[2]=h.what->h.z;up=h.what->v;}
        std::fprintf(stderr,"RAY %s %d: %.1f m, %s part %d of %zu mat %d owner %u half %.2f %.2f %.2f up %.2f %.2f %.2f at %.1f %.1f %.1f floor %d\n",name,k,h.t,kind,h.part,h.what&&h.part>=0?f.part[size_t(h.part)].solid.size():size_t(0),h.mat,h.owner,r[0],r[1],r[2],up.x,up.y,up.z,p.x,p.y,p.z,floor);from=h.t+.05;
        if(const char* e=std::getenv("PERI_MOON_SUNS");e&&!k){P g[2];if(std::sscanf(e,"%lf %lf %lf %lf %lf %lf",&g[0].x,&g[0].y,&g[0].z,&g[1].x,&g[1].y,&g[1].z)==6)for(int j=0;j<2;++j){Hit w;w.t=1e6;int fl=-1;const bool hit=look(p+h.n*(h.n.dot(d)>0?-.3:.3),g[j].unit(),1e-3,0,w,fl);const P at=p+g[j].unit()*w.t;if(!hit)std::fprintf(stderr,"RAY %s sun %d: free\n",name,j);else std::fprintf(stderr,"RAY %s sun %d: behind part %d mat %d owner %u half %.1f %.1f %.1f, %.0f m away at %.0f %.0f %.0f floor %d\n",name,j,w.part,w.mat,w.owner,w.what?w.what->h.x:0,w.what?w.what->h.y:0,w.what?w.what->h.z:0,w.t,at.x,at.y,at.z,fl);}}}}std::fclose(in);}
    void luxTest()const{if(!std::getenv("PERI_MOON_LUXTEST"))return;for(int i=0;i<24;++i){const Isle& o=isle[size_t(i%7)%isle.size()];const double a=i*2.399963,q=o.r*(.15+.042*i);P p{o.c.x+q*std::cos(a),o.c.y,o.c.z+q*std::sin(a)};if(o.n>1){const double X=p.x-o.c.x,Z=p.z-o.c.z,c=std::cos(o.turn),s=std::sin(o.turn),half=(o.n-1)/2.;const int gi=std::clamp(int((X*c-Z*s)/o.step+half),0,o.n-1),gk=std::clamp(int((X*s+Z*c)/o.step+half),0,o.n-1);p.y+=double(o.base[size_t(gk)*size_t(o.n)+size_t(gi)])+45+30*(i%5);}double u,v;cityLight(p,u,v);std::fprintf(stderr,"LUXTEST %d %a %a  %.4f %.4f\n",i,u,v,u,v);}}
    // Cables. Wider than three pixels: round bodies. Thinner: the share of the pixel they cover, so that they neither break up nor vanish.
    // Eye rays among the cables. A cable counts there only if it is thicker than Thick pixels, and a hit only if it is nearer than what the ray has already met. So: groups whose thickest cable is too thin at the group's near side are left out,
    // then cables whose axis the ray passes further off than their radius. What is left goes through the very same exact test as before, in the same order.
    struct RopeAxis {P c,v;double r;};std::vector<RopeAxis> ropeAxis;std::vector<float> stout;
    void cableTable(){const auto& q=g.part[size_t(ropes)];ropeAxis.resize(q.order.size());stout.assign(q.node.size(),0.f);
        for(size_t i=0;i<q.order.size();++i){const Solid& s=q.solid[size_t(q.order[i])];ropeAxis[i]={s.c,s.v,s.kind==civ::Cylinder?std::max(s.h.x,s.h.z)+1e-3:1e30};}
        const auto fill=[&](const auto& self,int i)->float{const auto& c=q.node[size_t(i)];float w=0;if(c.b>=0)w=std::max(self(self,c.a),self(self,c.b));else for(int k=c.a;k<c.a-c.b;++k)w=std::max(w,float(q.solid[size_t(q.order[size_t(k)])].h.x*1.001));return stout[size_t(i)]=w;};
        if(!q.node.empty())fill(fill,0);std::fprintf(stderr,"moon: %zu cables, %.1f MB for finding them\n",ropeAxis.size(),(ropeAxis.size()*sizeof(RopeAxis)+stout.size()*4)/1e6);}
    template<class Fn> void cables(P o,P d,double from,const double& far,double pixel,Fn fn)const{
        const auto& q=g.part[size_t(ropes)];if(q.node.empty())return;const auto inv=[](double e){return 1/(std::abs(e)<1e-14?1e-14:e);};const double ix=inv(d.x),iy=inv(d.y),iz=inv(d.z),w=.05,thin_=pixel*Thick;int st[64],n=0;st[n++]=0;
        while(n){const int at=st[--n];const auto& c=q.node[size_t(at)];const double ax=(c.lo[0]-w-o.x)*ix,bx=(c.hi[0]+w-o.x)*ix,ay=(c.lo[1]-w-o.y)*iy,by=(c.hi[1]+w-o.y)*iy,az=(c.lo[2]-w-o.z)*iz,bz=(c.hi[2]+w-o.z)*iz;
            const double in=std::max({std::min(ax,bx),std::min(ay,by),std::min(az,bz),from});if(in>std::min({std::max(ax,bx),std::max(ay,by),std::max(az,bz),far})||in*thin_>stout[size_t(at)])continue;
            if(c.b>=0){st[n++]=c.a;st[n++]=c.b;continue;}
            for(int i=c.a;i<c.a-c.b;++i){const RopeAxis& l=ropeAxis[size_t(i)];const P m=d.cross(l.v);const double k=(o-l.c).dot(m),mm=m.dot(m);if(mm>1e-6&&k*k>l.r*l.r*mm)continue;fn(q.solid[size_t(q.order[size_t(i)])]);}}
    }
    template<class Fn> void near(P o,P d,double from,double far,double pixel,Fn fn)const{thin(g,ropes,o,d,from,far,pixel,.6,fn);}
    template<class Fn> void thin(const Forest& g,int which,P o,P d,double from,double far,double pixel,double more_,Fn fn)const{const auto& q=g.part[size_t(which)];thinBy(q,o,d,from,far,pixel,more_,[&](int i){fn(q.solid[size_t(q.order[size_t(i)])]);});}
    // The thin shapes in front of the camera use two binary trees. In a
    // small angular cell most ancestor decisions are identical. Compile the
    // fixed decisions away and retain the original arithmetic on every
    // uncertain node. Branch order matters when translucent layers merge.
    uint64_t generation=[]{static std::atomic<uint64_t> next{0};return ++next;}();
    struct ThinPlan {
        struct Item {
            P low,high;
            double radius;
            int first,count,exit;
        };
        std::vector<Item> items;
        const void* tree=nullptr;
        uint64_t serial=0;
        P eye;
        int cell[3];
        double from,endMin,endMax,scale,pxMin,pxMax,lower[3],upper[3];
        static constexpr double density=64.;
        static constexpr int limit=256;
        bool usable=false;
        bool possible(const Item& q,bool tight)const{
            const double w=scale*(tight?pxMin:pxMax)*q.radius;
            double a=from,b=tight?endMin:endMax;
            const auto trim=[&](int i,double lo,double hi,double o){
                double k=lower[i],l=upper[i],x=lo-w-o,y=hi+w-o;
                if(k<0)std::swap(x,y);
                double xa=x*k,xb=x*l,ya=y*k,yb=y*l;
                a=std::max(a,tight?std::max(xa,xb):std::min(xa,xb));
                b=std::min(b,tight?std::min(ya,yb):std::max(ya,yb));
                return a<=b;
            };
            return trim(0,q.low.x,q.high.x,eye.x)&&trim(1,q.low.y,q.high.y,eye.y)&&trim(2,q.low.z,q.high.z,eye.z);
        }
        bool append(const civ::Part& q,int pos){
            if(items.size()>=limit)return false;
            const auto& c=q.node[size_t(pos)];
            const P m{(c.lo[0]+c.hi[0])*.5,(c.lo[1]+c.hi[1])*.5,(c.lo[2]+c.hi[2])*.5};
            const P e{c.hi[0]-m.x,c.hi[1]-m.y,c.hi[2]-m.z};
            Item test{m-e,m+e,(m-eye).size()+e.size(),c.a,-c.b,0};
            if(!possible(test,false))return true;
            bool sure=possible(test,true);
            if(c.b<0){
                if(!sure)test.exit=int(items.size())+1;
                items.push_back(test);return true;
            }
            size_t index=items.size();
            if(!sure)items.push_back(test);
            if(!append(q,c.b)||!append(q,c.a))return false;
            if(!sure){
                if(items.size()==index+1)items.pop_back();
                else items[index].exit=int(items.size());
            }
            return true;
        }
        __attribute__((noinline)) void build(const civ::Part& q,uint64_t id,P origin,const int* key,double near_,double far_,double pixel,double factor){
            serial=id;tree=q.node.data();eye=origin;from=near_;
            endMin=far_*.5;endMax=far_*1.5;
            pxMin=pixel*.875;pxMax=pixel*1.125;scale=factor;
            for(int i=0;i<3;i++){
                cell[i]=key[i];
                double a=key[i]/density,b=(key[i]+1)/density;
                if(a==0)a=1.e-14;
                if(b==0)b=-1.e-14;
                lower[i]=1/a;upper[i]=1/b;
            }
            items.clear();usable=append(q,0);
        }
        static const ThinPlan* find(const civ::Part& q,uint64_t id,P origin,P d,double near_,double far_,double pixel,double factor){
            if(!(near_>.01&&far_>=near_&&far_<1.e40&&pixel>0&&pixel<=.01&&d.dot(d)<2&&origin.dot(origin)<1.e16))return nullptr;
            const auto key=[](double e){return int(std::floor((std::abs(e)<1.e-14?1.e-14:e)*density));};
            int cell[3]={key(d.x),key(d.y),key(d.z)};
            uint32_t hash=uint32_t(cell[0])*3913u+uint32_t(cell[1])*271u+uint32_t(cell[2])*749u;
            static thread_local ThinPlan map[2][64];
            auto& m=map[factor>.9][hash&63];
            if(!(m.tree==q.node.data()&&m.serial==id&&m.eye.x==origin.x&&m.eye.y==origin.y&&m.eye.z==origin.z&&m.from==near_&&m.scale==factor&&
                 m.cell[0]==cell[0]&&m.cell[1]==cell[1]&&m.cell[2]==cell[2]&&pixel>=m.pxMin&&pixel<=m.pxMax&&far_>=m.endMin&&far_<=m.endMax))
                m.build(q,id,origin,cell,near_,far_,pixel,factor);
            return m.usable?&m:nullptr;
        }
        template<class At> inline void run(P d,double far,double pixel,At emit)const{
            const auto inv=[](double e){return 1/(std::abs(e)<1.e-14?1.e-14:e);};
            const double ix=inv(d.x),iy=inv(d.y),iz=inv(d.z);
            for(size_t n=0;n<items.size();){
                const auto& v=items[n++];
                if(v.exit){
                    double w=scale*pixel*v.radius;
                    double ax=(v.low.x-w-eye.x)*ix,bx=(v.high.x+w-eye.x)*ix,
                        ay=(v.low.y-w-eye.y)*iy,by=(v.high.y+w-eye.y)*iy,
                        az=(v.low.z-w-eye.z)*iz,bz=(v.high.z+w-eye.z)*iz;
                    if(std::max({std::min(ax,bx),std::min(ay,by),std::min(az,bz),from})>
                       std::min({std::max(ax,bx),std::max(ay,by),std::max(az,bz),far})){n=v.exit;continue;}
                }
                for(int j=0;j<v.count;j++)emit(v.first+j);
            }
        }
    };
    template<class At> void thinBy(const civ::Part& q,P o,P d,double from,double far,double pixel,double more_,At at_)const{
        if(q.node.empty())return;
        if(const auto* local=ThinPlan::find(q,generation,o,d,from,far,pixel,more_)){
            local->run(d,far,pixel,at_);
            return;
        }
        originalThin(q,o,d,from,far,pixel,more_,at_);
    }
    template<class At> static void originalThin(const civ::Part& q,P o,P d,double from,double far,double pixel,double more_,At at_){
        if(q.node.empty())return;const auto inv=[](double e){return 1/(std::abs(e)<1e-14?1e-14:e);};const double ix=inv(d.x),iy=inv(d.y),iz=inv(d.z);int st[64],n=0;st[n++]=0;
        while(n){const auto& c=q.node[size_t(st[--n])];const P m{(c.lo[0]+c.hi[0])*.5,(c.lo[1]+c.hi[1])*.5,(c.lo[2]+c.hi[2])*.5},e{c.hi[0]-m.x,c.hi[1]-m.y,c.hi[2]-m.z};const double w=more_*pixel*((m-o).size()+e.size());
            const double ax=(m.x-e.x-w-o.x)*ix,bx=(m.x+e.x+w-o.x)*ix,ay=(m.y-e.y-w-o.y)*iy,by=(m.y+e.y+w-o.y)*iy,az=(m.z-e.z-w-o.z)*iz,bz=(m.z+e.z+w-o.z)*iz;
            if(std::max({std::min(ax,bx),std::min(ay,by),std::min(az,bz),from})>std::min({std::max(ax,bx),std::max(ay,by),std::max(az,bz),far}))continue;
            if(c.b>=0){st[n++]=c.a;st[n++]=c.b;continue;}for(int i=c.a;i<c.a-c.b;++i)at_(i);}
    }
    // The panes of the near vault. Each hangs a hair differently in its frame, has its own dust, more of it along the lower edge, and mist at the foot of the vault.
    // A thin layer: it hides a share of what lies behind. Real mirror images in it are not possible yet.
    template<class Keep> void glass(P o,P d,double from,double far,double pixel,Keep keep)const{
        const P e=o-square-P{0,NearTop,0},q{e.x/NearR,e.y/NearRise,e.z/NearR},g{d.x/NearR,d.y/NearRise,d.z/NearR};const double a=g.dot(g),b=q.dot(g),c=q.dot(q)-1,s=b*b-a*c;if(s<=0)return;const double w=std::sqrt(s);
        for(double t:{(-b-w)/a,(-b+w)/a}){if(!(t>from&&t<far))continue;const P p=e+d*t;if(p.y<0)continue;const double r=std::hypot(p.x,p.z);if(r<21)continue;const double el=std::atan2(p.y/NearRise,r/NearR);int k=0;while(k<Hoops-1&&lift(k+1)<el)++k;const int m=bars(k);
            const double u=(std::atan2(p.z,p.x)/T+1)*Gores*m,f1=u-std::floor(u),f2=(el-lift(k))/(lift(k+1)-lift(k));const int id=int(std::floor(u));const double h=rnd(id,k,5),far1=std::clamp(1.3-t*pixel/2,0.,1.);
            P nn=P{p.x/(NearR*NearR),p.y/(NearRise*NearRise),p.z/(NearR*NearR)}.unit();nn=(nn+P{rnd(id,k,6)-.5,rnd(id,k,7)-.5,rnd(id,k,8)-.5}*.014).unit();
            const double dust=.035+.05*h*h+(rnd(id,k,9)<.03?.10:0)+far1*.10*std::pow(1-f2,5)+far1*.03*std::pow(std::abs(2*f1-1),8),mist=.42*std::exp(-p.y/5.5)*(.6+.4*(far1*rnd(int(std::floor(u*7)),int(id),11)+(1-far1)*.5));
            const double across=std::max(.12,std::abs(nn.dot(d)));FormVeil v;v.t=t;v.share=std::clamp((dust+mist)/std::pow(across,.6),0.,.8);v.flat=nn.dot(d)>0?nn*-1:nn;v.colour={.62,.63,.60};v.rough=.12;v.metal=0;
            {const P side{-p.z/r,0,p.x/r},rise=nn.cross(side).unit();const double w1=t*pixel;const auto wide=[&](P a){const double k_=a.dot(d)/across;return 1.5*w1*std::sqrt(1+k_*k_);};const auto cover=[](double x,double W){return std::clamp((std::min(x+W/2,.045)-std::max(x-W/2,-.045))/W,0.,1.);};
                const double tall=(lift(k+1)-lift(k))*std::hypot(NearR*std::sin(el),NearRise*std::cos(el)),broad_=T*r/(Gores*m);const bool heavy=(f2<.5?k:k+1)%8==0;const double bar=1-(1-cover(std::min(f1,1-f1)*broad_,wide(side)))*(heavy?1.:1-cover(std::min(f2,1-f2)*tall,wide(rise)));
                if(bar>.001){const double both=1-(1-v.share)*(1-bar),part=std::clamp(bar/both,0.,1.);v.colour=v.colour*(1-part)+P{.25,.28,.31}*part;v.rough=.12*(1-part)+.7*part;v.share=both;}}
            keep(v);}
    }
    static constexpr double Thick=1.5;                                                      // radius in pixels from which a cable is a body
    // From afar one ray meets one single thing out of many in its pixel: a lit floor now, a dark roof in the next picture. So the colour and the lamp light of a pixel that covers more than 2 m are the mean of several looks spread over it.
    // Place, normal, sun and sky stay those of the middle ray. Rays from the eye start at 2 cm, those for shadow, sky and mirrors at 1 mm: only the first are asked more than once. PERI_MOON_FINE=number of further looks, 0: none, as before.
    bool trace(P o,P d,double from,double far,double pixel,FormHit& out)const override{
        const bool source=out.sourceOnly;
        if(!one(o,d,from,far,pixel,out))return false;
        if(source&&!out.lightBody)return true;
        static const int looks=[]{const char* q=std::getenv("PERI_MOON_FINE");return q?std::clamp(std::atoi(q),0,16):6;}();const double w=out.t*pixel;static const double start=[]{const char* q=std::getenv("PERI_MOON_FROM");return q?std::atof(q):.5;}();if(!looks||civ::farmean::mode()||from<.015||w<=start)return true;
        const double k=std::clamp((w-start)/(1.5*start),0.,1.);const P u=(std::abs(d.y)<.9?P{0,1,0}:P{1,0,0}).cross(d).unit(),v=d.cross(u);P c=out.colour,l=out.lamp,g=out.glow,face=out.normal;double n=1,pane_=out.windows.glass;static const bool faces=[]{const char* q=std::getenv("PERI_MOON_MEANFACE");return !q||*q!='0';}();
        for(int i=0;i<looks;++i){const double r=.62*pixel*std::sqrt((i+.7)/looks),a=2.399963*i+.4;FormHit h;if(!one(o,(d+u*(r*std::cos(a))+v*(r*std::sin(a))).unit(),from,far,pixel,h))continue;c=c+h.colour*k;l=l+h.lamp*k;g=g+h.glow*k;n+=k;if(faces){face=face+h.normal*k;pane_+=h.windows.glass*k;if(!(out.windows.glass>0)&&h.windows.glass>0&&w>2)out.windows=h.windows;}}
        out.colour=c*(1/n);out.lamp=l*(1/n);out.glow=g*(1/n);if(faces){if(face.size()>.15*n)out.normal=face.unit();if(out.normal.dot(d)>-.02)out.normal=(out.normal-d*(out.normal.dot(d)+.02)).unit();if(out.windows.glass>0)out.windows.glass=pane_/n;}return true;}
    // The ground beside the tree: every island has one surface of its own. floor: which island, -1 none.
    // The upright box of every island's ground in the city's axes, a metre wider on all sides, eight to a pack.
    struct LandBoxes {struct Pack {lampray::V8 x0,x1,y0,y1,z0,z1;};std::vector<Pack> pack;};mutable LandBoxes landBoxes;mutable std::once_flag landBoxesMade;
    static bool landBoxOn(){static const bool q=[]{const char* e=std::getenv("PERI_MOON_LANDBOX");return e&&*e=='1';}();return q;}
    // Same island boxes and closed slab intervals as lands(). Only the
    // packing and enumeration change. Process set bits in increasing order
    // so equal hits still belong to the same island.
    struct Lands {
        unsigned long long bit[4]={~0ull,~0ull,~0ull,~0ull};
        bool can(size_t i)const{return i>=256||(bit[i>>6]>>(i&63)&1);}
        size_t next(size_t i,size_t n)const{
            while(i<n&&i<256){
                const auto block=i>>6;
                const auto m=bit[block]&(~0ull<<(i&63));
                if(m)return (block<<6)+__builtin_ctzll(m);
                i=(block+1)<<6;
            }
            return i;
        }
    };
    __attribute__((target("avx512f"))) Lands queryLand(P o,P d,double from,double far)const{
        Lands r{};
        for(auto& q:r.bit)q=0;
        const auto inv=[](double e){return 1/(std::abs(e)<1.e-14?1.e-14:e);};
        const auto ix=_mm512_set1_pd(inv(d.x)),iy=_mm512_set1_pd(inv(d.y)),iz=_mm512_set1_pd(inv(d.z));
        const auto x=_mm512_set1_pd(o.x),y=_mm512_set1_pd(o.y),z=_mm512_set1_pd(o.z);
        for(size_t k=0;k<landBoxes.pack.size();k++){
            const auto& b=landBoxes.pack[k];
            const auto ax=(_mm512_loadu_pd(&b.x0)-x)*ix,bx=(_mm512_loadu_pd(&b.x1)-x)*ix;
            const auto ay=(_mm512_loadu_pd(&b.y0)-y)*iy,by=(_mm512_loadu_pd(&b.y1)-y)*iy;
            const auto az=(_mm512_loadu_pd(&b.z0)-z)*iz,bz=(_mm512_loadu_pd(&b.z1)-z)*iz;
            const auto lo=_mm512_max_pd(_mm512_max_pd(_mm512_min_pd(ax,bx),_mm512_min_pd(ay,by)),_mm512_min_pd(az,bz));
            const auto hi=_mm512_min_pd(_mm512_min_pd(_mm512_max_pd(ax,bx),_mm512_max_pd(ay,by)),_mm512_max_pd(az,bz));
            unsigned m=_mm512_cmp_pd_mask(lo,hi,_CMP_LE_OQ);
            m=_mm512_mask_cmp_pd_mask(m,hi,_mm512_set1_pd(from),_CMP_GE_OQ);
            m=_mm512_mask_cmp_pd_mask(m,lo,_mm512_set1_pd(far),_CMP_LE_OQ);
            m=_mm512_mask_cmp_pd_mask(m,_mm512_loadu_pd(&b.x0),_mm512_loadu_pd(&b.x1),_CMP_LE_OQ);
            r.bit[k>>3]|=static_cast<unsigned long long>(m)<<((k&7)*8);
        }
        return r;
    }
    Lands lands(P o,P d,double from,double far)const{Lands r;if(!landBoxOn())return r;
        std::call_once(landBoxesMade,[&]{const size_t N=std::min<size_t>(256,isle.size());landBoxes.pack.resize((N+7)/8);for(auto& b:landBoxes.pack)for(int j=0;j<8;++j)b.x0[j]=b.y0[j]=b.z0[j]=1e30,b.x1[j]=b.y1[j]=b.z1[j]=-1e30;
            for(size_t i=0;i<N;++i){const Isle& q=isle[i];if(!q.field||!q.field->n)continue;auto& b=landBoxes.pack[i/8];const int j=int(i&7);const moonfield::Field& g=*q.field;const double k=std::cos(q.turn),s=std::sin(q.turn),e1=g.e0+g.step*(g.n-1);
                for(int c=0;c<4;++c){const double u=c&1?e1:g.e0,v=c&2?e1:g.e0,X=q.c.x+u*k+v*s,Z=q.c.z-u*s+v*k;b.x0[j]=std::min(b.x0[j],X-1);b.x1[j]=std::max(b.x1[j],X+1);b.z0[j]=std::min(b.z0[j],Z-1);b.z1[j]=std::max(b.z1[j],Z+1);}
                b.y0[j]=q.c.y+g.low-1;b.y1[j]=q.c.y+g.top+1;}});
        if(__builtin_cpu_supports("avx512f"))return queryLand(o,d,from,far);
        const auto inv=[](double e){return 1/(std::abs(e)<1e-14?1e-14:e);};const double ix=inv(d.x),iy=inv(d.y),iz=inv(d.z);typedef lampray::V8 V;const auto lo=[](const V& a,const V& b){return (b<a)?b:a;};const auto hi=[](const V& a,const V& b){return (a<b)?b:a;};
        r.bit[0]=r.bit[1]=r.bit[2]=r.bit[3]=0;for(size_t k=0;k<landBoxes.pack.size();++k){const auto& b=landBoxes.pack[k];const V ax=(b.x0-o.x)*ix,bx=(b.x1-o.x)*ix,ay=(b.y0-o.y)*iy,by=(b.y1-o.y)*iy,az=(b.z0-o.z)*iz,bz=(b.z1-o.z)*iz;
            const V in=hi(hi(lo(ax,bx),lo(ay,by)),lo(az,bz)),out=lo(lo(hi(ax,bx),hi(ay,by)),hi(az,bz));const auto ok=(in<=out)&(out>=from)&(in<=far)&(b.x0<=b.x1);unsigned long long m=0;for(int j=0;j<8;++j)m|=(unsigned long long)(ok[j]&1)<<j;r.bit[k>>3]|=m<<((k&7)*8);}
        return r;}
    bool land_(P o,P d,double from,double& far,int& floor)const{bool any=false;const Lands may=lands(o,d,from,far);for(size_t i=may.next(0,isle.size());i<isle.size();i=may.next(i+1,isle.size())){const Isle& q=isle[i];if(!q.field)continue;const double R=1.62*q.r+800;const P e=o-q.c;const double b=e.dot(d),c=e.dot(e)-R*R;if(c>0&&(b>0||b*b<c))continue;      // a ball round the island first
            const double k=std::cos(q.turn),s=std::sin(q.turn);double t;if(q.field->hit({e.x*k-e.z*s,e.y,e.x*s+e.z*k},{d.x*k-d.z*s,d.y,d.x*s+d.z*k},from,far,t)){far=t;floor=int(i);any=true;}}return any;}
    // For shadows only: is any island in the way? The one that was in the way last (per thread) is asked first, and the first hit is the answer; land_() looks for the nearest and must ask them all. PERI_MOON_LANDANY=0: as before.
    // A square of whole ground (no gap, no edge) round the last hits. A ray that is below its lowest and above its highest point while over the square must go through it: no search needed, same answer. PERI_MOON_LANDCORE=0: off.
    struct Core {const City* city=nullptr;P c;double k=1,s=0,x0=0,x1=0,z0=0,z1=0,lo=0,hi=0;};struct Cores {static constexpr int Slots=4;Core q[Slots];int next=0,rest=0;};static Cores& cores(){static thread_local Cores q;return q;}
    static bool through(const Core& q,P o,P d,double from,double far){if(std::abs(d.y)<.05)return false;const P e=o-q.c;const double iy=1/d.y,a=(q.lo-e.y)*iy,b=(q.hi-e.y)*iy;if(!(std::min(a,b)>from&&std::max(a,b)<far))return false;
        const double x=e.x*q.k-e.z*q.s,z=e.x*q.s+e.z*q.k,u=d.x*q.k-d.z*q.s,v=d.x*q.s+d.z*q.k;const auto in=[&](double t){const double X=x+u*t,Z=z+v*t;return X>q.x0&&X<q.x1&&Z>q.z0&&Z<q.z1;};return in(a)&&in(b);}
    void core(const Isle& q,double k,double s,double x,double z)const{Cores& m=cores();if(m.rest>0){--m.rest;return;}const moonfield::Field& g=*q.field;const int i=int((x-g.e0)/g.step),j=int((z-g.e0)/g.step);
        for(int w=24;w>=6;w/=2){if(i-w<0||j-w<0||i+w>=g.n||j+w>=g.n)continue;float lo=1e9f,hi=-1e9f;bool whole=true;for(int b=j-w;b<=j+w&&whole;++b)for(int a=i-w;a<=i+w;++a){const size_t at=g.at(a,b);const float h=g.h[at];if(h<=moonfield::Field::Hole||g.rim[at]<0){whole=false;break;}lo=std::min(lo,h);hi=std::max(hi,h);}
            if(whole){Core& c=m.q[m.next++%Cores::Slots];c.city=this;c.c=q.c;c.k=k;c.s=s;c.x0=g.e0+(i-w)*g.step+.01;c.x1=g.e0+(i+w)*g.step-.01;c.z0=g.e0+(j-w)*g.step+.01;c.z1=g.e0+(j+w)*g.step-.01;c.lo=lo-.01;c.hi=hi+.01;m.rest=32;return;}}
        m.rest=256;}      // near an edge: do not look again at once
    struct Ball {P c;double rr,k,s;int land;};mutable std::vector<Ball> ball;mutable std::once_flag ballsMade;
    // A bit can only be removed when every direction in the queried
    // bundle misses the island. Apply the original slab to each survivor.
    Lands narrowed(P o,P d,double from,double far,unsigned long long bits)const{
        Lands r{};for(auto& q:r.bit)q=0;
        const auto inv=[](double e){return 1/(std::abs(e)<1.e-14?1.e-14:e);};
        const double ix=inv(d.x),iy=inv(d.y),iz=inv(d.z);
        for(bits&=~0ull>>1;bits;bits&=bits-1){
            const int i=__builtin_ctzll(bits),j=i&7;const auto& b=landBoxes.pack[i>>3];
            const double ax=(b.x0[j]-o.x)*ix,bx=(b.x1[j]-o.x)*ix,ay=(b.y0[j]-o.y)*iy,by=(b.y1[j]-o.y)*iy,az=(b.z0[j]-o.z)*iz,bz=(b.z1[j]-o.z)*iz;
            const double lo=std::max({std::min(ax,bx),std::min(ay,by),std::min(az,bz)});
            const double hi=std::min({std::max(ax,bx),std::max(ay,by),std::max(az,bz)});
            if(lo<=hi&&hi>=from&&lo<=far)r.bit[0]|=1ull<<i;
        }
        return r;
    }
    bool landShuts(P o,P d,double from,double far,unsigned long long hint=~0ull)const{
        if(!(hint&(~0ull>>1)))return false;
        static const bool keep=[]{const char* q=std::getenv("PERI_MOON_LANDCORE");return !q||*q!='0';}();if(keep&&far>1000)for(const Core& q:cores().q)if(q.city==this&&through(q,o,d,from,far))return true;
        static const bool quick=[]{const char* q=std::getenv("PERI_MOON_LANDANY");return !q||*q!='0';}();if(!quick){double t=far;int floor=-1;return land_(o,d,from,t,floor);}
        std::call_once(ballsMade,[&]{for(const Isle& q:isle){const double R=1.62*q.r+800;ball.push_back({q.c,R*R,std::cos(q.turn),std::sin(q.turn),q.field?1:0});}});      // what the first look at an island needs, close together in memory
        static thread_local size_t last=0;const size_t N=isle.size();if(last>=N)last=0;const Lands may=hint==~0ull?lands(o,d,from,far):narrowed(o,d,from,far,hint);
        size_t at=may.next(0,N);
        for(bool first=true;first||at<N;first=false){
            size_t i=last;
            if(first){if(i>=N||!may.can(i))continue;}
            else {i=at;at=may.next(at+1,N);if(i==last)continue;}
            const Ball& g_=ball[i];if(!g_.land)continue;const P e=o-g_.c;const double b=e.dot(d),c=e.dot(e)-g_.rr;if(c>0&&(b>0||b*b<c))continue;
            const Isle& q=isle[i];const double k=g_.k,s=g_.s;double t;if(q.field->hit({e.x*k-e.z*s,e.y,e.x*s+e.z*k},{d.x*k-d.z*s,d.y,d.x*s+d.z*k},from,far,t)){last=i;if(keep&&far>1000){const P p=e+d*t;core(q,k,s,p.x*k-p.z*s,p.x*s+p.z*k);}return true;}}return false;}
    // The tree and the ground: the nearer one. A ground hit carries no body and no path.
    bool look(P o,P d,double from,double pixel,Hit& h,int& floor,bool glass_=true)const{bool hit=walk(root,o,d,from,pixel,h,false,1,1,glass_);floor=-1;if(!moonfield::on())return hit;double t=h.t;if(land_(o,d,from,t,floor)){const Isle& q=isle[size_t(floor)];const double k=std::cos(q.turn),s=std::sin(q.turn);h.t=t;const P e=o+d*t-q.c;h.at={e.x*k-e.z*s,e.y,e.x*s+e.z*k};P flat,fine;double u,v;q.field->skin(h.at.x,h.at.z,flat,fine,u,v);h.ln=flat;h.n={flat.x*k+flat.z*s,flat.y,flat.z*k-flat.x*s};h.what=nullptr;h.mat=LandGrey;h.key=7;h.part=-1;h.far=false;h.path.n=0;hit=true;}return hit;}
    // A stone of the near streets' paving (moon-street.inc) or of the square inside them (moon-land.inc, heart())
    static bool stone(const Hit& h){return h.what&&h.what->kind==civ::Loft&&std::abs(h.what->h.z-.05)<1e-6&&std::abs(h.what->c.y+.05)<.02&&std::hypot(h.what->c.x,h.what->c.z)>.5;}
    // Its joints, 1 cm wide: the share of the pixel's footprint on the ground that they cover, worked out from the place alone, so that both stones beside a joint give the same. Along a slanted view the footprint is long, and a joint
    // across it weighs less than one along it. No ray, no body. w0: metres a pixel covers, across the view.
    static void pave(const Hit& h,double w0,P d,FormHit& out){const Solid& b=*h.what;const double m=std::hypot(b.c.x,b.c.z),hw=b.h.x,hd=b.h.y-lap(hw,m),r=std::hypot(h.at.x,h.at.z);if(!(r>1))return;
        const P ray{h.at.x/r,0,h.at.z/r},way{-ray.z,0,ray.x};for(int i=h.path.n-1;i>0;--i){const Copy& c=*h.path.s[i].copy;d={d.dot(c.u),d.dot(c.v),d.dot(c.w)};}
        const double flat_=std::hypot(d.x,d.z),down=std::max(.02,std::abs(d.y)/std::max(1e-9,d.size()));const P f=flat_>1e-6?P{d.x/flat_,0,d.z/flat_}:ray;const auto wide=[&](P a){const double k=a.dot(f)/down,q=a.x*-f.z+a.z*f.x;return std::max(1e-5,w0*std::sqrt(q*q+k*k));};
        // the joint lies half in this stone (e: from its middle inwards) and half in the next; the one on the far side of the stone counts, too. Wider than a stone: the mean
        const auto share=[](double e,double half,double W){const auto one_=[&](double x){return std::max(0.,std::min(x+W/2,Joint)-std::max(x-W/2,-Joint))/W;};const double mean=Joint/half,near_=std::clamp(2-W/half,0.,1.);return std::min(1.,(one_(e)+one_(2*half-e))*near_+mean*(1-near_));};
        const double turn=std::abs((h.at.x*-b.c.z+h.at.z*b.c.x)/(r*m)),j1=share((hw/m-std::asin(std::min(1.,turn)))*r,hw*r/m,wide(way)),j2=share(hd-std::abs(r-m),hd,wide(ray)),j=1-(1-j1)*(1-j2);
        const P deep{.062,.057,.050};out.colour=out.colour*(1-j)+deep*j;out.rough=out.rough*(1-j)+.95*j;out.metal*=1-j;}
    static bool barsRight(){static const bool on=[]{const char* q=std::getenv("PERI_MOON_BARSRIGHT");return !q||*q!='0';}();return on;}
    // What a quarter is built from: pale sinter, sand, red clay with iron, grey cast metal slag, black basalt; old quarters are stained and dusty. b: home of the body, r: the point, w: metres a pixel covers
    static P dyed(P c,P b,P r,double w){static constexpr double dye[5][3]={{.98,.97,.94},{.90,.75,.54},{.74,.50,.38},{.52,.57,.64},{.36,.355,.37}};
        const double q=std::clamp((.65*grain({b.x/1500,3.5,b.z/1500},341)+.35*grain({b.x/520,5.5,b.z/520},343)-.33)/.34,0.,1.)*4;const int a=std::min(3,int(q));const double s=std::clamp((q-a-.44)/.12,0.,1.),u=s*s*(3-2*s);const double light=.30*c.x+.59*c.y+.11*c.z;double tint[3];for(int k=0;k<3;++k)tint[k]=dye[a][k]*(1-u)+dye[a+1][k]*u;
        P e{c.x*.25+light*tint[0]*.80,c.y*.25+light*tint[1]*.80,c.z*.25+light*tint[2]*.80};const double age=std::clamp((grain({b.x/1100,7.5,b.z/1100},342)-.42)*4,0.,1.);double worn=.38*age;if(w<10&&age>0){const double near_=std::clamp(1.4-w/7,0.,1.);worn*=1+near_*1.5*(.6*grain(r*(1/9.),344)+.4*grain(r*(1/2.7),345)-.5);}return e*(1-worn)+P{.135,.122,.112}*worn;}
    bool one(P o,P d,double from,double far,double pixel,FormHit& out)const{
        Hit h;h.t=far;int floor=-1;civ::farmean::Layers layers;const bool soft_=civ::farmean::softly()&&pixel>0&&from>=.015&&!means.node.empty();if(soft_)h.soft=&layers;bool hit;
        if(out.onlyForm){
            // A direct-source query with no other potential emitter.
            // Land and cables can only block the first solid. Resolve
            // them only for a luminous hit or a transparent aperture.
            hit=walk(root,o,d,from,pixel,h,false,1,1);
            if(!hit||!h.what)return false;
            // A marker can expose a body behind it in the fine solver.
            // Retain every possible opening and its complete depth test.
            if(h.mat!=Vault&&h.mat!=Glim&&!lightBody(*h.what))return false;
            double far_=h.t;
            if(moonfield::on()&&land_(o,d,from,far_,floor))return false;
        }else hit=look(o,d,from,pixel,h,floor);
        h.soft=nullptr;
        const auto past=[&](Hit& q,bool glass_){bool there=true;for(int i=0;i<4&&there&&marks>=0&&from>=.015&&!q.far&&q.what&&q.mat==Glim;++i){const double r=slim(*q.what);if(!(r>0)||2*r>q.t*pixel)break;Hit n;n.t=far;there=look(o,d,q.t+.01,pixel,n,floor,glass_);q=n;}return there;};if(hit)hit=past(h,true);      // lamps that veils() draws as a line
        cables(o,d,from,h.t,pixel,[&](const Solid& s){double r;P m;if(civ::meet(s,o,d,from,h.t,r,m)&&s.h.x>=Thick*r*pixel){h.t=r;h.n=h.ln=m;h.at=o+d*r;h.what=&s;h.mat=Cable;h.key=7;h.far=false;h.path.n=0;hit=true;floor=-1;}});
        civ::farmean::Layers::Sum group;if(soft_&&layers.n){group=layers.over(hit?h.t:far);if(!hit&&group.W>.02){hit=true;h.t=group.t;h.n=h.ln=group.n.size()>1e-6?group.n.unit():d*-1;h.at=o+d*h.t;h.what=nullptr;h.mat=int(Rib);h.key=11;h.part=-1;h.far=false;h.path.n=0;floor=-1;group.T=0;}}      // nothing behind: the black sky keeps its share
        if(!hit)return false;
        const bool source=out.sourceOnly;
        const P* suns=out.suns;out=FormHit{};const bool row_=civ::farwindows::on()&&h.part>=0&&rowIn[size_t(h.part)]&&h.what&&std::abs(h.ln.z)>.5;const double rowFar=row_?std::clamp((h.t*pixel-2)/2,0.,1.):0;const bool rowPane=row_&&h.mat==Vault&&h.what->h.y<1.2,glass_=rowPane&&rowFar>=1;const Hit pane=h;const bool wallPane_=islands()&&h.mat==Vault&&!h.far&&h.what&&h.part>=0&&size_t(h.part)<wallIn.size()&&wallIn[size_t(h.part)];static const int panes_=[]{const char* q=std::getenv("PERI_MOON_PANES");return q&&*q?std::atoi(q):1;}();const double paneShare=wallPane_?h.t*pixel/std::max(.5,2*std::min(h.what->h.x,h.what->h.y)):0,wallFar=!wallPane_||!panes_?0:panes_==2?1:std::clamp((paneShare-.25)/.25,0.,1.);const bool clear=h.mat==Vault&&!h.far&&h.what&&!glass_&&wallFar<1;if(glass_)h.mat=Slate;bool under=false;
        const typename Isle::Hall* hall_=islands()&&(h.mat==Vault)?hallAt(o+d*h.t):nullptr;const bool road_=islands()&&h.mat==Vault&&h.part>=0&&(h.part==ringHall||h.part==tram);double wallMean_=78.3;const double inside_=road_?45.:hall_?hall_->lux:islands()&&h.part>=0&&size_t(h.part)<wallIn.size()&&wallIn[size_t(h.part)]&&h.what?wallRoom([&]{const P e=h.at-h.what->c,p=o+d*h.t;const double turn=std::atan2(h.n.x,h.n.z)-std::atan2(h.ln.x,h.ln.z),c=std::cos(turn),s=std::sin(turn);return P{p.x-(e.x*c+e.z*s),p.y-e.y,p.z-(e.z*c-e.x*s)};}(),rnd(int(h.key),int(h.what-f.part[size_t(h.part)].solid.data()),93),int(h.key)*31+int(h.what-f.part[size_t(h.part)].solid.data()),h.t*pixel,wallMean_):luxOf(rnd(int(h.key),92,6)/(rowPane?awake(crowdAt(o+d*h.t)):1.));const bool closed_=!road_&&hall_&&hall_->closed;if(clear&&!closed_){Hit in;in.t=far;const int was_=floor;if(look(o,d,h.t+.01,pixel,in,floor,false)&&past(in,false)){h=in;under=in.t-pane.t<3000&&floor<0;if(!under&&hall_&&!road_&&in.t-pane.t<std::max(3000.,2.6*hall_->r))under=hallAt(o+d*in.t)==hall_;}else{h=pane;floor=was_;}}if(closed_&&h.mat==Vault)h.mat=rnd(int(hall_->x),int(hall_->z),94)<.5?Slate:Dust;
        // Opaque foreground still wins the same depth comparison.
        // Through panes and the line overlay have already been resolved.
        out.lightBody=floor<0&&h.what&&lightBody(*h.what);
        if(source&&!out.lightBody){
            out.t=group.W>.5&&h.t>group.t?group.t:h.t;
            return true;
        }
        double busy=.5,night_=0;if(civ::farwindows::on()&&h.what){const P e=h.at-h.what->c,p=o+d*h.t;const double turn=std::atan2(h.n.x,h.n.z)-std::atan2(h.ln.x,h.ln.z),c=std::cos(turn),s=std::sin(turn);const P mid{p.x-(e.x*c+e.z*s),0,p.z-(e.z*c-e.x*s)};
            const double big=grain(mid*(1/2100.),41)*.65+grain(mid*(1/700.),42)*.35,q=std::clamp((big-.36)/.28,0.,1.);busy=q*q*(3-2*q);if((h.part>=0&&size_t(h.part)<wallIn.size()&&wallIn[size_t(h.part)])||(h.what->kind==civ::Loft&&h.what->h.y>45)){double H_=0;for(const Isle& u:isle)if(std::abs(p.y-u.c.y)<9000&&std::hypot(p.x-u.c.x,p.z-u.c.z)<1.25*u.r){H_=std::abs(p.y-u.c.y);break;}night_=(.20+.34*busy)*(1-.6*std::clamp(H_/2600,0.,1.));busy=.55+.45*busy;}}      // the great walls house many uses: work, inns and homes side by side
        out.t=h.t;out.piece=floor>=0?-0.f:civ::piece::mark(h.what,99.);if(h.n.dot(d)>0)h.n=h.n*-1;const bool stone_=paved()&&floor<0&&stone(h);if(stone_&&d.y<0)h.n=h.ln=P{0,1,0};out.flat=out.normal=h.n;if(civ::farwindows::on()){out.windows=windows(h,h.t,pixel,d,busy,night_);paint(h,h.t*pixel,out,out.windows.glass*(out.windows.glass>0?civ::farwindows::share(out.windows):0.));}else paint(h,h.t*pixel,out);
        if(stone_)pave(h,h.t*pixel,d,out);else if(floor<0)plates(h,h.t*pixel,d,out);
        // Row houses: every storey is a body of its own, so windows() finds no storeys. Their street side (-z of the row) has real panes in front of real rooms; near each pane shows its own furnished room (farwindows::pane), finer than a pixel wall and panes together are the mean light of the same rooms.
        // How many houses work or meet through the night follows the quarter; the rest are homes, by their own clock.
        
        if(floor>=0){const Isle& q=isle[size_t(floor)];const double k=std::cos(q.turn),s=std::sin(q.turn);P flat,fine;double pale,clay;q.field->skin(h.at.x,h.at.z,flat,fine,pale,clay);P m{fine.x*k+fine.z*s,fine.y,fine.z*k-fine.x*s};if(m.dot(d)>0)m=m*-1;h.n=m;out.normal=m;if(out.normal.dot(d)>-.02)out.normal=(out.normal-d*(out.normal.dot(d)+.02)).unit();      // colour of a quarter and of the clay land, without a border
            const double g=1+.25*pale;out.colour={out.colour.x*g*(1+.19*clay),out.colour.y*g*(1+.06*clay),out.colour.z*g*(1-.07*clay)};
            // GRADED LAND: flat ground near the towns is levelled lot by lot. Every lot has its own tone and the stripes of the blade that drew it, with a driven edge between the lots; wide parts stay untouched.
            if(fine.y>.972){const P r=o+d*h.t;const double w=h.t*pixel/std::sqrt(std::max(.02,std::abs(h.n.dot(d)))),much=moonfield::soft(.45,.50,.7*grain(r*(1/1300.),351)+.3*grain(r*(1/380.),353))*moonfield::soft(.972,.984,fine.y);if(much>0){
                const double A=.93*h.at.x+.37*h.at.z+60*(grain(r*(1/700.),352)-.5),B=.93*h.at.z-.37*h.at.x+60*(grain(r*(1/700.),354)-.5);const int j=int(std::floor(B/210));const double shift=150*rnd(j,3,355),wide=130+150*rnd(j,5,356),a=(A+shift)/wide,b=B/210;const int i=int(std::floor(a));
                const double e=std::min(std::min(a-i,1-(a-i))*wide,std::min(b-j,1-(b-j))*210),see=std::clamp(150/(4*std::max(w,.01))-.5,0.,1.),edge=1-moonfield::soft(0,34,e),own=rnd(i,j,357),way=rnd(i,j,358)<.5?A:B;
                const double k=1+much*see*.24*(own-.5)*(1-edge);(void)way;out.colour=out.colour*k;}}
            if(const double used=q.field->used(h.at.x,h.at.z);used>.01&&fine.y>.6){const P r=o+d*h.t;const double w=h.t*pixel,see=std::clamp(24/std::max(w,.01)-.5,0.,1.),n=see*(.62*grain(r*(1/46.),331)+.38*grain(r*(1/15.),332)-.5),k=std::clamp(1.35*used*(1+1.7*n),0.,1.);out.colour={out.colour.x*(1-.34*k),out.colour.y*(1-.42*k),out.colour.z*(1-.50*k)};      // earth turned over: darker and browner than the dust on top
            }
            if(q.field->fine>0&&fine.y>.6){double wear,burn;const double w=h.t*pixel/std::sqrt(std::max(.02,std::abs(h.n.dot(d))));q.field->trace(h.at.x,h.at.z,w,wear,burn);if(wear>.004||burn>.004){const P r=o+d*h.t;const double see=std::clamp(14/std::max(w,.01)-.5,0.,1.),n=see*(.6*grain(r*(1/21.),335)+.4*grain(r*(1/6.),336)-.5),k=std::clamp(1.6*wear*(1+.9*n),0.,1.),s=std::clamp(burn*(1+1.3*n),0.,1.);      // driven ground is pressed dark and even; blast leaves soot
                out.colour={out.colour.x*(1-.52*k)*(1-.72*s),out.colour.y*(1-.55*k)*(1-.73*s),out.colour.z*(1-.58*k)*(1-.74*s)};}}
            // Where the ground is a wall, its layers show: beds of 14 to 40 m, bent a little, each with its own tone and hardness; soft beds stand back, dust and broken stone lie on the ledges. Beds finer than two pixels melt into their mean.
            const double wall=1-moonfield::soft(.36,.54,fine.y);if(wall>0){const double w=h.t*pixel/std::max(.2,std::abs(h.n.dot(d)));const auto noise=[&](double s,unsigned key){const P r=o+d*h.t;return grain({r.x/s,r.y/(s*.35),r.z/s},key)-.5;};const double y=h.at.y+70*noise(900,311)+16*noise(170,312);
                double tone=0,push=0,slope=0;const double pitch[2]={46,15},part[2]={.20,.04*std::clamp((.34-fine.y)*8,0.,1.)};for(int j=0;j<2;++j){const double see=std::clamp(pitch[j]/(2*std::max(w,.01))-.5,0.,1.);if(!(see>0))continue;const double u=y/pitch[j],f=u-std::floor(u);const int k_=int(std::floor(u));const double here=rnd(k_,j,317),next=rnd(k_+1,j,317),e=moonfield::soft(.78,1,f);tone+=see*part[j]*2*(here*(1-e)+next*e-.5);const double bed=rnd(k_,j,318),clear_=std::clamp(pitch[j]/(9*std::max(w,.01))-.5,0.,1.)*std::clamp((noise(j?90:240,319+unsigned(k_&7))+.12)*5,0.,1.);push+=clear_*(bed>.55?moonfield::soft(.0,.16,f)*(1-moonfield::soft(.16,.40,f)):0)*(j?.35:.6);slope+=clear_*(f>.86?-.35:f<.12?.30:0)*(j?.5:1);}
                const double near_=std::clamp(9/std::max(w,.01)-.5,0.,1.);tone+=near_*.22*noise(9,313);out.colour=out.colour*(1+wall*(tone-.06))*(1-wall*.10)+P{.33,.31,.29}*(wall*push*.35);const P m2=(h.n+P{near_*.45*noise(14,314),slope*.8+push*.5,near_*.45*noise(14,315)}*wall).unit();out.normal=h.n=m2.dot(d)>-.02?(m2-d*(m2.dot(d)+.02)).unit():m2;}}
        if(moonsoil::on()&&h.mat>=LandPale&&h.mat<=MainLit&&h.mat!=Flood&&h.n.y>.55){const P p=o+d*h.t;const double w=h.t*pixel/std::sqrt(std::max(.02,std::abs(h.n.dot(d))));      // a flat view: between the pixel's short and its long side
            const double calm_=floor>=0?isle[size_t(floor)].field->calmAt(h.at.x,h.at.z):h.mat==RoadLit||h.mat==MainLit||h.mat==YardLit?.95:.6;auto s=moonsoil::at(p.x,p.z,w,h.mat==YardLit?.8:h.mat==RoadLit||h.mat==MainLit?.25:h.mat==LandClay?.35:.12,calm_);if(floor>=0){const double k=moonfield::soft(.55,.72,h.n.y);s.sx*=k;s.sz*=k;s.tone=1+(s.tone-1)*k;}else if(h.mat!=RoadLit&&h.mat!=MainLit&&h.mat!=YardLit){s.sx*=.22;s.sz*=.22;s.tone=1+(s.tone-1)*.45;}      // a rock or a wall carries dust, no craters of its own
            out.colour=out.colour*s.tone;out.normal=(h.n+P{-s.sx,0,-s.sz}).unit();if(out.normal.dot(d)>-.02)out.normal=(out.normal-d*(out.normal.dot(d)+.02)).unit();}
        // Looking through a row's pane can replace the foreground hit with
        // open ground. Only a hit that still belongs to a part has a row.
        double farLux=meanLux(h.mat);
        if(row_&&h.what&&h.part>=0&&size_t(h.part)<rowIn.size()&&h.ln.z<0&&
           rowIn[size_t(h.part)]>1&&h.what->c.y-h.what->h.y<12)
            farLux=std::max(farLux,frontLux(rowIn[size_t(h.part)]-1));
        const double ownLux=farLux;double groupGlass=0;if(civ::farmean::mode()&&h.path.n){const auto s=means.at(h.path,d,h.n,out.windows.glass,h.t*pixel,suns);if(s.any){if(meanTones()&&h.mat!=Vault&&h.mat!=Mirror&&h.mat!=Water){const bool land=h.mat>=LandPale&&h.mat<=LandGrey;const P own=meanTone(h.mat);const auto keep=[&](double c,double t){return land?std::clamp(c/t,.5,1.8):1.;};      // open ground keeps its own wide patches of light and dark
                const P c=out.colour;out.colour=c*(1-s.share)+P{s.colour.x*keep(c.x,own.x),s.colour.y*keep(c.y,own.y),s.colour.z*keep(c.z,own.z)}*s.share;farLux=ownLux*(1-s.share)+s.lux*s.share;}
            if(suns&&s.reach>0){out.groupShare=s.share;out.groupReach=s.reach;for(int k=0;k<2;++k)out.groupLit[k]=s.lit[k];}
            if(s.normal.size()>.15)out.normal=(s.normal.unit()+(out.normal-h.n)*(1-s.share)).unit();if(out.normal.dot(d)>-.02)out.normal=(out.normal-d*(out.normal.dot(d)+.02)).unit();
            if(civ::farwindows::on()&&!row_){groupGlass=s.glass*s.share;const double more_=s.glass>.002&&h.t*pixel>3?std::clamp((.19+.48*crowdAt(o+d*h.t))/.23,.3,2.9):1.;if(out.windows.glass>0)out.windows.glass=s.glass*more_;else if(s.glass>.002){out.windows=civ::farwindows::Wall{};out.windows.glass=s.glass*more_;out.windows.mixed=true;out.windows.house=h.key;out.windows.du=out.windows.dy=1e4;out.windows.facing=.7;}}}}      // a roof in a group with windows: only their mean
        if(group.W>0){const double T_=group.T;if(clear)out.lamp=out.lamp*T_;if(barsRight())out.glow=out.glow*T_;else out.colour=out.colour*T_+group.colour;farLux=(farLux*T_*(meanLux(h.mat)>0||farLux>0)+group.lux);P m=out.normal*T_+group.n;if(m.size()>.1)out.normal=m.unit();if(out.normal.dot(d)>-.02)out.normal=(out.normal-d*(out.normal.dot(d)+.02)).unit();if(group.W>.5)out.flat=out.normal;if(group.W>.5&&h.t>group.t)out.t=group.t;
            const double g=out.windows.glass*T_+group.glass;groupGlass=groupGlass*T_+group.glass;if(civ::farwindows::on()){if(!(out.windows.glass>0)&&g>.002){out.windows=civ::farwindows::Wall{};out.windows.mixed=true;out.windows.house=h.key;out.windows.du=out.windows.dy=1e4;out.windows.facing=.7;}out.windows.glass=g>.002?g:0;}
            if(suns){const double old=out.groupShare*T_;out.groupReach=std::max(out.groupReach,civ::farmean::softest()*h.t*pixel);for(int k=0;k<2;++k)out.groupLit[k]=(out.groupLit[k]*old+group.open*group.W)/std::max(1e-9,old+group.W);out.groupShare=std::min(1.,old+group.W);}}
        if(floor<0&&(h.mat<LandPale)&&h.mat!=Vault&&h.mat!=Mirror&&h.mat!=Solar&&h.mat!=SolarOld&&h.mat!=Beacon&&h.mat!=Glim&&h.mat!=Water){const P r=o+d*h.t,b=h.what||h.part>=0||h.far?h.home:r;out.colour=dyed(out.colour,b,r,h.t*pixel);}
        // Bars thinner than the pixel: they wear the dye of THEIR quarter even where only ground or sky lies behind them, and hide the lamp light behind them by the share they cover.
        double behind_=1;P bars_{0,0,0};if(group.W>0&&barsRight()){behind_=group.T;const P r=o+d*group.t;bars_=dyed(group.colour*(1/group.W),r,r,group.t*pixel)*group.W;out.colour=out.colour*behind_;}      // the bars themselves are added below, after the glass: they stand before it and get neither its tint nor the light of the room
        const auto roomHue=[&]{const bool wall_=islands()&&pane.part>=0&&size_t(pane.part)<wallIn.size()&&wallIn[size_t(pane.part)];if(road_)return hue(Neutral);if(hall_)return hue(hall_->use);return hue(wall_?wallUse(inside_):townAt(o+d*pane.t).use);};
        if(h.far&&h.mat==Vault){const double e=(islands()?inside_/250*(hall_&&hall_->r>=250&&lampBays()&&!road_?BayMean:1.):lampLux())*.8*.30;out.lamp=roomHue()*(e*behind_);}      // a whole valley smaller than a pixel: mean colour of its inside, seen through the glass
        if(clear&&h.t>pane.t&&under&&islands()&&h.mat!=Solar&&h.mat!=SolarOld&&h.mat!=Heat){const double w_=h.t*pixel,k=.30*std::clamp((w_-1.5)/4,0.,1.)+.67*std::clamp((w_-9)/9,0.,1.);out.colour=out.colour*(1-k)+P{.30,.275,.24}*(k*behind_);out.windows.glass*=1-k;static const bool calm_=[]{const char* q=std::getenv("PERI_MOON_HALLMEAN");return civ::farmean::mode()&&(!q||*q!='0');}();out.flat=out.normal=((calm_&&out.normal.size()>.5?out.normal:h.n)*(1-k)+P{0,1,0}*k+d*-.02).unit();if(suns){for(int j=0;j<2;++j)out.groupLit[j]=(out.groupLit[j]*out.groupShare*(1-k)+.66*k)/std::max(1e-9,out.groupShare*(1-k)+k);out.groupShare=std::max(out.groupShare,k/.88);out.groupReach=std::max(out.groupReach,hall_?.75*hall_->r:400.);}}      // from afar roofs, beds and lanes in a hall are finer than a pixel: their mean, no grains of sand
        if(clear&&h.t>pane.t){out.pane=true;out.paneT=pane.t;out.paneN=pane.n.dot(d)>0?pane.n*-1:pane.n;const bool gold=goldLids()&&hall_&&!road_?rnd(int(hall_->x),int(hall_->z),97)<.22:(pane.key*2654435761u>>28)<6;out.colour={out.colour.x*(gold?.86:.80),out.colour.y*(gold?.70:.82),out.colour.z*(gold?.40:.82)};
            if(under&&h.mat!=Solar&&h.mat!=SolarOld&&h.mat!=Heat){double e=islands()?inside_/250*(road_?1.:lampBay(o+d*h.t,hall_,h.t*pixel)):lampLux();if(islands()&&hall_&&!road_&&hall_->r>=250){const bool way_=h.mat==RoadLit||h.mat==MainLit||h.mat==Deck,green_=h.mat==Garden||h.mat==Soil,flat_=std::abs(h.ln.y)>.7;const double w_=h.t*pixel,far_=.30*std::clamp((w_-1.5)/4,0.,1.)+.70*std::clamp((w_-9)/9,0.,1.);e*=(way_?1.9:green_?.45:flat_?.55:1.05)*(1-far_)+.85*far_;}out.glow=out.glow*(islands()?std::min(1.,inside_/60):1.);out.lamp=times(out.colour,roomHue())*e;}}      // warm white of the lamps
        if(wallFar>0){const P c=P{.30,.275,.24}*.8;const double many_=std::clamp((paneShare-.7)/1.3,0.,1.),e=(inside_*(1-many_)+wallMean_*many_)/250;out.colour=out.colour*(1-wallFar)+c*(wallFar*behind_);const P mean_=lampTypes()?P{1.053,.994,.91}:hue(Warm);out.lamp=out.lamp*(1-wallFar)+times(c,roomHue()*(1-many_)+mean_*many_)*(e*wallFar*behind_);out.glow=out.glow*(1-wallFar);out.rough=out.rough*(1-wallFar)+.6*wallFar;out.metal*=1-wallFar;}      // (matt: the pane alone is a gold mirror and cost a mirror ray for every far window) panes of the great walls: from a quarter of a pane per pixel to a half the room behind turns into its mean, no second ray into it; from .7 to 2 panes the light of one pane turns into the mean of all, 78.3 lux by wallLux(). PERI_MOON_PANES 0: never, 2: always (only to measure)
        out.colour=out.colour+bars_;
        double pool=1;if(h.mat==YardLit&&h.what&&h.what->h.x>60){const P g=h.at-h.what->c;const double R=h.what->h.x/1.02;pool=0;for(double x:{-.95,-.35,.25,.92})for(int s:{-1,1}){const double u=(g.x-x*R)/30,v=(g.z-s*(.76*R-24))/34;pool+=std::exp(-u*u-v*v);}pool=.10+2.6*std::min(1.,pool);const double t_=grain({g.x/17,2.5,g.z/17},741),j_=std::clamp(6/std::max(.01,h.t*pixel)-.5,0.,1.);out.colour=out.colour*(.62+.30*t_)*(1-.35*j_*std::max(line(g.x,12,.35,h.t*pixel),line(g.z,12,.35,h.t*pixel)));}if(const double e=farLux*pool*(islands()&&h.mat==YardLit?(rnd(int(h.key),95,3)<.3?2.2:.15):1.)/250;e>0){const Lit own=h.mat==YardLit?Lit{Cool,1}:townAt(o+d*h.t);const P q=h.mat==YardLit?tint(Flood):hue(h.mat==MainLit?int(Neutral):own.use);out.lamp=times(out.colour,q)*(e*own.dim);}
        if(clear&&h.t>pane.t&&out.windows.glass>0)out.windows.facing*=.9;
        if(lampTypes()&&h.mat==Glim&&h.what){const Lit own=lampAt(o+d*h.t,h.what->kind==civ::Box?0:std::max(h.what->h.x,h.what->h.z));const P a=hue(own.use),b=hue(Warm);out.glow={out.glow.x*a.x/b.x*own.dim,out.glow.y*a.y/b.y*own.dim,out.glow.z*a.z/b.z*own.dim};}
        if(floor<0&&!under&&h.mat<LandPale&&h.mat!=Vault&&h.mat!=Mirror&&h.mat!=Water&&h.mat!=Glim&&h.mat!=Beacon&&h.mat!=Solar&&h.mat!=SolarOld){const P r=o+d*h.t;const double age=std::clamp((grain(r*(1/1500.),361)*.65+grain(r*(1/420.),362)*.35-.32)/.36,0.,1.),work=std::clamp((grain(r*(1/1900.),363)-.40)*4,0.,1.);out.colour={out.colour.x*(1.04-.24*age-.10*work),out.colour.y*(1.04-.28*age-.09*work),out.colour.z*(1.04-.34*age-.04*work)};}      // old quarters are browned by dust and sun, works grey, new ones pale: the same for every house of a quarter
        if(floor<0&&!under&&h.mat!=Mirror&&h.mat!=Water){      // floor<0: not the ground. Rooms finer than a pixel: wall and pane both show the mean of the lit rooms, by the share of glass
            const P in{.78,.60,.34};double glassy=0;if(row_&&(rowPane||h.mat==Bone||h.mat==Dust||h.mat==Clay||h.mat==Rose_||h.mat==Slate))glassy=.17*rowFar;else if(!clear)glassy=groupGlass*std::clamp((h.t*pixel-3)/4,0.,1.);
            if(rowPane&&!glass_)out.lamp=out.lamp*(1-rowFar);if(glassy>0){double own_=1;if(row_){const double wide_=std::clamp(20/std::max(.01,h.t*pixel)-1.25,0.,1.);if(wide_>0){const P p_=o+d*h.t;const double q=rnd(int(std::floor(p_.x/24)),int(std::floor(p_.y/16))*7919+977,int(std::floor(p_.z/24)));own_+=wide_*((q<.4?.35:q<.7?1.:1.87)-1);}}      // every block of 24 m has its own evening: some dark, some full. The mean stays 1; gone before a house is as small as a pixel
                const Lit town_=townAt(o+d*h.t);const double e=own_*glassy*roomLux(crowdAt(o+d*h.t))*town_.dim/250;out.lamp=out.lamp+times(in,hue(town_.use))*e;}}
        if(spill())out.lamp=out.lamp*std::clamp((h.t-280)/120.,0.,1.);      // nearer the lamps themselves shine, through the engine's list; what the halls throw out through their glass is not in that list and stays
        // A lid from afar: a pixel met either a rib or a pane, by chance, and showed bone or a lit room. Now both give the same: ribs and clear glass by their shares, behind the glass the light of this hall.
        if(goldLids()&&islands()&&pane.what&&!pane.far&&pane.part>=0&&size_t(pane.part)<lids.size()){const Lid& l=lids[size_t(pane.part)];const int at=int(pane.what-f.part[size_t(pane.part)].solid.data());double k=std::clamp((pane.t*pixel-8)/16,0.,1.);
            if(k>0&&at>=l.from&&at<l.to)if(const typename Isle::Hall* own=hallAt(o+d*pane.t)){k=k*k*(3-2*k);const P p=o+d*pane.t;P in{.30,.275,.24};double e=0;if(own->closed)in=meanTone(rnd(int(own->x),int(own->z),94)<.5?Slate:Dust);
                else{const bool gold=rnd(int(own->x),int(own->z),97)<.22;in={in.x*(gold?.86:.80),in.y*(gold?.70:.82),in.z*(gold?.40:.82)};e=own->lux/250*lampBay(p,own,pane.t*pixel);e*=.85;}
                const P rib=meanTone(Bone);const double g=l.glass;out.colour=out.colour*(1-k)+(rib*(1-g)+in*g)*k;out.lamp=out.lamp*(1-k)+times(in,hue(own->use))*(e*g*k);out.glow=out.glow*(1-k);out.windows.glass*=1-k;out.normal=(out.normal*(1-k)+(P{0,1,0}-d*.02)*k).unit();}}
        if(meanLux(MainLit)>0&&h.mat!=Vault){double side,below;P from;const P p=o+d*h.t;P tone_;if(cityLight(p,side,below,&from,&tone_,under?nullptr:&o,!spill()||meanLux(h.mat)>0||under?0.:std::clamp((h.t-280)/120.,0.,1.))){const double y=civ::farmean::mode()?out.normal.y:h.n.y;double e=side*(.3+.7*std::max(0.,y))+below*(1-y)*.5+std::max(0.,(civ::farmean::mode()||moonsoil::on()?out.normal:h.n).dot(from));if(under&&spill())e*=std::clamp((h.t-280)/120.,0.,1.);P c=out.colour;if(h.mat==Mirror){const double r=d.y-2*d.dot(h.n)*y;e=below*std::clamp(.15-3*r,0.,1.);}      // a mirror turned to the ground shows the lit city, one turned up the stars
            e/=250;out.lamp=out.lamp+(lampTypes()?times(c,tone_)*e:P{c.x*e*1.2,c.y*e*.97,c.z*e*.66});}}
        if(lampTypes()&&out.windows.glass>0){const Lit l=townAt(o+d*h.t);const P u=hue(l.use),v=hue(Warm);out.windows.lamps={u.x/v.x*l.dim,u.y/v.y*l.dim,u.z/v.z*l.dim};}      // the furnished rooms behind the windows burn the lamps of their quarter
        if(!spill())out.lamp=out.lamp*std::clamp((h.t-280)/120.,0.,1.);return true;}      // nearer the lamps themselves shine, through the engine's list
    // What hid the sun last, per thread: under the hanging city one body hides it from thousands of neighbouring points. It is asked first; if it is in the way, that is the answer, if not, nothing is decided and the
    // tree is asked as ever. So it can only change the time, never the picture. PERI_MOON_SUNLAST=0: off.
    struct SunLast {static constexpr int Slots=4;const City* city=nullptr;bool land=false;lampray::Body b[Slots];};static SunLast& sunLast(){static thread_local SunLast q;return q;}
    // PERI_MOON_ASKBOTH=1, test only: asks the old tree, too, and names every ray on which the two disagree.
    bool blocks(P o,P d,double from,double far,double pixel)const override{
        static const bool both=[]{const char* q=std::getenv("PERI_MOON_ASKBOTH");return q&&*q=='1';}();static const bool keep=[]{const char* q=std::getenv("PERI_MOON_SUNLAST");return !q||*q!='0';}();const bool sun_=keep&&!both&&far>1000;bool dry=false;
        if(sun_){SunLast& q=sunLast();if(q.city!=this){q=SunLast{};q.city=this;}
            if(q.land&&moonfield::on()){if(landShuts(o,d,from,far))return true;dry=true;q.land=false;}
            for(int i=0;i<SunLast::Slots;++i)if(q.b[i].what){P a=o,e=d;for(int j=0;j<q.b[i].deep;++j)lampray::step(*q.b[i].by[j],a,e);double t;P n;if(civ::meet(*q.b[i].what,a,e,from,far,t,n)){if(i)std::swap(q.b[i],q.b[i-1]);return true;}}}
        Hit h;h.t=far;bool shut=walk(narrow?shade:f,root,o,d,from,pixel,h,true,1,1,false);if(sun_&&shut&&h.what&&h.path.n>0){SunLast& q=sunLast();lampray::Body& b=q.b[SunLast::Slots-1];b.what=h.what;b.deep=h.path.n-1;for(int j=0;j<b.deep;++j)b.by[j]=h.path.s[h.path.n-1-j].copy;std::rotate(q.b,q.b+SunLast::Slots-1,q.b+SunLast::Slots);}
        if(!shut&&!both&&!dry&&moonfield::on()){shut=landShuts(o,d,from,far);if(shut){if(sun_)sunLast().land=true;}}      // thin cables throw no shadow yet
        if(both){static std::atomic<long long> asked{0};static std::atomic<int> told{0};++asked;Hit k;k.t=far;const bool old=walk(f,root,o,d,from,pixel,k,true,1,1,false);
            if(old!=shut&&told++<40){Hit a,b;a.t=b.t=far;const bool A=walk(f,root,o,d,from,0,a,false,1,1,false),B=walk(shade,root,o,d,from,0,b,false,1,1,false);const Hit& q=old?k:h;const Solid* w=q.what;
                std::fprintf(stderr,"ASKBOTH after %lld rays: old %d new %d; what one found: kind %d stuff %d half %.4f %.4f %.4f at %.9f, normal %.6f %.6f %.6f; nearest old %d %.9f new %d %.9f; from %.9f %.9f %.9f along %.12f %.12f %.12f, start %.4g far %.9f\n",asked.load(),old,shut,w?int(w->kind):-1,q.mat,w?w->h.x:0,w?w->h.y:0,w?w->h.z:0,q.t,q.n.x,q.n.y,q.n.z,A,a.t,B,b.t,o.x,o.y,o.z,d.x,d.y,d.z,from,far);}}
        return shut;}
    // Eight rays to the sun at once (PERI_CIV_SUN8): the bodies in one walk (lampray::Many, as for lamps), the ground ray by ray for those still free. The same questions as in blocks(), so the same answers.
    // The projected neighborhood is formed at the receiving end. A plan
    // describes the original seven directions from *any* origin in one
    // dyadic cell. No point samples or previous visibility values are reused.
    mutable std::once_flag sunlightMade;
    mutable bool ordered=false;
    bool pointLight()const override{
        if(!narrow||!landBoxOn()||isle.size()>63)return false;
        std::call_once(sunlightMade,[&]{
            if(moonfield::on())lands({0,0,0},{0,1,0},0,1);
            // Once all ancestor boxes contain their children, a hit on
            // a leaf implies hits on all its ancestors with the same ray.
            const auto& nodes=shade.part[size_t(root)].node;
            for(const auto& n:nodes)if(n.b>=0)for(int child:{n.b,n.a}){
                const auto& c=nodes[size_t(child)];
                for(int i=0;i<3;i++)if(!(n.lo[i]<=c.lo[i]&&c.hi[i]<=n.hi[i]))return;
            }
            ordered=true;
        });
        return ordered;
    }
    struct SunCell {
        static constexpr double width=128.;
        static constexpr int limit=12;
        unsigned long long serial=0,live=0;
        int x,y,z,count,leaf[limit];
        struct Packet {
            lampray::V8 ix,iy,iz,far;
            P lo,hi;
            // Taking lo minus the largest origin, and hi minus the
            // smallest origin, encloses the scalar slab for either sign.
            __attribute__((target("avx512f,avx512dq,avx512vl"),always_inline))
            bool overlaps(P a,P b)const{
                using namespace lampray;
                using namespace lampray::five;
                const V8 ax=(a.x-hi.x)*ix,bx=(b.x-lo.x)*ix,
                         ay=(a.y-hi.y)*iy,by=(b.y-lo.y)*iy,
                         az=(a.z-hi.z)*iz,bz=(b.z-lo.z)*iz;
                const V8 in=Many::hi8(Many::hi8(Many::lo8(ax,bx),Many::lo8(ay,by)),Many::hi8(Many::lo8(az,bz),all8(0.))),
                         out=Many::lo8(Many::lo8(Many::hi8(ax,bx),Many::hi8(ay,by)),Many::lo8(Many::hi8(az,bz),far));
                return 127&~bits8(in>out);
            }
        };
        __attribute__((target("avx512f,avx512dq,avx512vl"),noinline))
        void prepare(const City& c,const P* d,double far){
            using namespace lampray;
            using namespace lampray::five;
            V8 a,b,g;
            for(int j=0;j<8;++j){a[j]=d[j].x;b[j]=d[j].y;g[j]=d[j].z;}
            const P low{x*width,y*width,z*width};
            const Packet rays{Many::inv8(a),Many::inv8(b),Many::inv8(g),all8(far),low,low+P{width,width,width}};
            count=0;live=0;
            const auto& nodes=c.shade.part[size_t(c.root)].node;
            int stack[64],n=0;
            if(!nodes.empty())stack[n++]=0;
            while(n){
                const int id=stack[--n];const auto& m=nodes[size_t(id)];
                if(!rays.overlaps({m.lo[0],m.lo[1],m.lo[2]},{m.hi[0],m.hi[1],m.hi[2]}))continue;
                if(m.b>=0){stack[n++]=m.b;stack[n++]=m.a;continue;}
                live|=1ull<<63;
                if(count>=limit){count=-1;break;}
                leaf[count++]=id;
            }
            if(moonfield::on())for(size_t i=0;i<c.isle.size();++i){
                const auto& m=c.landBoxes.pack[i>>3];const int k=int(i&7);
                if(m.x0[k]<=m.x1[k]&&rays.overlaps({m.x0[k],m.y0[k],m.z0[k]},{m.x1[k],m.y1[k],m.z1[k]}))live|=1ull<<i;
            }
        }
        static const SunCell& get(const City& c,P p,const P* d,double far,unsigned long long serial){
            const auto cell=[](double e){return int(std::floor(e/width));};
            int i=cell(p.x),j=cell(p.y),k=cell(p.z);
            const unsigned h=unsigned(i)*3137u+unsigned(j)*2953u+unsigned(k)*1151u+unsigned(serial)*67u;
            static thread_local SunCell cache[512]{};
            SunCell& q=cache[h&511];
            if(q.serial!=serial||q.x!=i||q.y!=j||q.z!=k){
                q.serial=serial;q.x=i;q.y=j;q.z=k;
                q.prepare(c,d,far);
            }
            return q;
        }
    };
    bool sunWide()const override{return narrow;}
    // The projected cell usually covers a small ordered subset of
    // top-level leaves. Those leaves use the original slab and primitive
    // tests. The build checked parent containment before omitting ancestors.
    __attribute__((target("avx512f,avx512dq,avx512vl")))
    unsigned inColumn(const lampray::Rays8& o,const lampray::Rays8& d,const lampray::V8& far,
                      unsigned want,lampray::Body& note,bool& deeper,Band band)const{
        using namespace lampray;
        using namespace lampray::five;
        unsigned hit=note.what?hits8(note,o,d,far,want):0;
        deeper=false;if(hit==want)return hit;
        Many m(shade);m.far=far;m.shut=hit;
        const auto& q=shade.part[size_t(root)];const auto& own=shade.bodies(root);
        const V8 ix=Many::inv8(d.x),iy=Many::inv8(d.y),iz=Many::inv8(d.z);
        for(int p=0;p<band.count&&(want&~m.shut);++p){
            const auto& c=q.node[size_t(band.leaf[p])];
            const V8 ax=(double(c.lo[0])-o.x)*ix,bx=(double(c.hi[0])-o.x)*ix,
                     ay=(double(c.lo[1])-o.y)*iy,by=(double(c.hi[1])-o.y)*iy,
                     az=(double(c.lo[2])-o.z)*iz,bz=(double(c.hi[2])-o.z)*iz;
            const V8 in=Many::hi8(Many::hi8(Many::lo8(ax,bx),Many::lo8(ay,by)),Many::hi8(Many::lo8(az,bz),all8(0.))),
                     out=Many::lo8(Many::lo8(Many::hi8(ax,bx),Many::hi8(ay,by)),Many::lo8(Many::hi8(az,bz),far));
            const unsigned here=want&~m.shut&~bits8(in>out);
            if(!here)continue;
            for(int i=c.a;i<c.a-c.b;++i){
                const int k=q.order[size_t(i)];const unsigned ask=here&~m.shut;if(!ask)break;
                if(k>=0){
                    const Solid& s=own.solid[size_t(k)];
                    const unsigned got=hits8(s,o,d,far,ask);
                    if(got){m.shut|=got;m.last.what=&s;m.last.deep=0;}
                }else{
                    const Copy& e=own.copy[size_t(-1-k)];
                    Rays8 a=o,w;step8(e,a,d,w);m.by[0]=&e;
                    m.walk(e.part,a,w,ask,1);
                }
            }
        }
        if(m.last.what)note=m.last;
        deeper=m.deeper;return m.shut;
    }
    unsigned sun8(const P* o,const P* d,double far,unsigned want)const override{
        return solar(o,d,far,want,~0ull,{});
    }
    unsigned pointSun(P p,const P* d,double far,unsigned want,unsigned long long hint,Band band)const override{
        P o[8];for(auto& a:o)a=p;
        if(!(p.dot(p)<1.e16))return sun8(o,d,far,want);
        const auto& cell=SunCell::get(*this,p,d,far,hint);
        if(!cell.live)return 0;
        if(cell.count>0)band={cell.leaf,cell.count};
        return solar(o,d,far,want,cell.live,band);
    }
    unsigned solar(const P* o,const P* d,double far,unsigned want,unsigned long long hint,Band band)const{
        const auto single=[&]{unsigned s=0;for(int j=0;j<8;++j)if(want>>j&1&&blocks(o[j],d[j],lampray::FROM,far,0))s|=1u<<j;return s;};if(!(want&(want-1)))return single();
        SunLast& q=sunLast();if(q.city!=this){q=SunLast{};q.city=this;}unsigned shut=0;bool dry=false;const bool land=moonfield::on();
        if(q.land&&land){for(int j=0;j<8;++j)if(want>>j&1&&landShuts(o[j],d[j],lampray::FROM,far,hint))shut|=1u<<j;if(shut==want)return shut;dry=true;if(!shut)q.land=false;}
        lampray::Rays8 a,b;lampray::V8 l;for(int i=0;i<8;++i){a.x[i]=o[i].x;a.y[i]=o[i].y;a.z[i]=o[i].z;b.x[i]=d[i].x;b.y[i]=d[i].y;b.z[i]=d[i].z;l[i]=far;}
        const unsigned ask=want&~shut;lampray::Body note=q.b[0];bool deeper=false;const unsigned s=!(hint>>63)?0u:band.leaf?inColumn(a,b,l,ask,note,deeper,band)&ask:
            lampray::Wide::get().many(shade,root,a,b,l,ask,note,deeper)&ask;shut|=s;
        if(s&&(note.what!=q.b[0].what||note.deep!=q.b[0].deep||(note.deep>0&&note.by[note.deep-1]!=q.b[0].by[note.deep-1]))){std::rotate(q.b,q.b+SunLast::Slots-1,q.b+SunLast::Slots);q.b[0]=note;}
        if(deeper)for(int j=0;j<8;++j)if((want&~shut)>>j&1){Hit h;h.t=far;if(walk(shade,root,o[j],d[j],lampray::FROM,0,h,true,1,1,false))shut|=1u<<j;}
        if(land&&!dry)for(int j=0;j<8;++j)if((want&~shut)>>j&1&&landShuts(o[j],d[j],lampray::FROM,far,hint)){shut|=1u<<j;q.land=true;}
        return shut;}
    // The sun's disc from far below: seven rays in one walk. Unlike the cone to a lamp this one is kilometres long, so its width at a box is the width it has THERE, not the widest.
    struct Sun7 {const Forest& f;int rays;double far,spread;unsigned shut=0;bool over=false,deeper=false;int count=0;lampray::Body found[96];const Copy* by[lampray::DEEP];unsigned all()const{return (1u<<rays)-1;}
        // k: units of this frame per metre, at most. o, d: in this frame, d per metre of the ray
        bool walk(int which,P o,const P* d,double k,int deep){const auto& q=f.part[size_t(which)];if(q.node.empty())return false;const auto& own=f.bodies(which);const auto inv=[](double e){return 1/(std::abs(e)<1e-14?1e-14:e);};const double ix=inv(d[0].x),iy=inv(d[0].y),iz=inv(d[0].z),dd=d[0].dot(d[0]),id=1/std::sqrt(dd);int st[64],n=0;st[n++]=0;
            while(n){const auto& c=q.node[size_t(st[--n])];const P m{(c.lo[0]+c.hi[0])*.5-o.x,(c.lo[1]+c.hi[1])*.5-o.y,(c.lo[2]+c.hi[2])*.5-o.z},e{(c.hi[0]-c.lo[0])*.5,(c.hi[1]-c.lo[1])*.5,(c.hi[2]-c.lo[2])*.5};
                const double most=std::min(far,m.dot(d[0])/dd+(e.size())*id);if(most<0)continue;const double r=spread*k*most*1.02,ax=(m.x-e.x-r)*ix,bx=(m.x+e.x+r)*ix,ay=(m.y-e.y-r)*iy,by_=(m.y+e.y+r)*iy,az=(m.z-e.z-r)*iz,bz=(m.z+e.z+r)*iz;
                if(std::max({std::min(ax,bx),std::min(ay,by_),std::min(az,bz),0.})>std::min({std::max(ax,bx),std::max(ay,by_),std::max(az,bz),far}))continue;
                if(c.b>=0){st[n++]=c.b;st[n++]=c.a;continue;}
                for(int i=c.a;i<c.a-c.b;++i){const int g=q.order[size_t(i)];
                    if(g>=0){const Solid& s=own.solid[size_t(g)];if(s.mat==Vault)continue;for(int j=0;j<rays;++j)if(!(shut>>j&1)){double t;P w;if(civ::meet(s,o,d[j],lampray::FROM,far,t,w))shut|=1u<<j;}
                        if(count<96){lampray::Body& b=found[count++];b.what=&s;b.deep=deep;for(int j=0;j<deep;++j)b.by[j]=by[j];}else over=true;if(shut==all())return true;}
                    else{if(deep>=lampray::DEEP){deeper=true;return true;}const Copy& e_=own.copy[size_t(-1-g)];P a=o,w[7];for(int j=0;j<rays;++j){a=o;w[j]=d[j];lampray::step(e_,a,w[j]);}by[deep]=&e_;if(walk(e_.part,a,w,k/std::min({e_.sx,e_.sy,e_.sz}),deep+1))return true;}}}
            return false;}};
    struct SunNote {const City* city=nullptr;bool over=true;int count=0;lampray::Body found[96];};static SunNote& sunNote(){static thread_local SunNote q;return q;}
    bool sunFan(P o,const P* way,int rays,double spread,double far,unsigned& shut)const override{SunNote& q=sunNote();q.city=nullptr;Sun7 c{narrow?shade:f,rays,far,spread};c.walk(root,o,way,1,0);if(c.deeper)return false;
        shut=c.shut;if(moonfield::on())for(int j=0;j<rays;++j)if(!(shut>>j&1)){if(landShuts(o,way[j],lampray::FROM,far))shut|=1u<<j;}
        q.city=this;q.over=c.over;q.count=c.count;if(shut&&shut!=c.all())for(int i=0;i<c.count;++i)q.found[i]=c.found[i];return true;}
    bool sunMore(P o,P d,double far)const override{const SunNote& q=sunNote();if(q.city!=this||q.over)return blocks(o,d,1e-3,far,0);for(int i=0;i<q.count;++i)if(lampray::hits(q.found[i],o,d,far))return true;return moonfield::on()&&landShuts(o,d,lampray::FROM,far);}
    // What is in the way of a lamp: all rays in one walk, and the body that hid this lamp last is asked first (civ-lampray.hpp). Same bodies, same test, same answer as blocks().
    struct Fan {lampray::Memory memory;const City* city=nullptr;bool over=true;int count=0;lampray::Body found[lampray::MOST];};static Fan& last(){static thread_local Fan q;return q;}
    bool fan(P o,const P* way,const double* far,int rays,double r,int lamp,unsigned& shut)const override{
        Fan& q=last();auto& note=q.memory.of(&f,std::max(0,lamp));if(note.lamp!=lamp){note.lamp=lamp;note.body.what=nullptr;}
        lampray::Cone c(f);c.rays=rays;c.skip=Vault;c.list=rays>1;for(int i=0;i<rays;++i)c.far[i]=far[i];
        if(note.body.what)for(int i=0;i<rays;++i)if(lampray::hits(note.body,o,way[i],far[i]))c.shut|=1u<<i;
        q.city=this;q.over=true;q.count=0;if(c.shut==c.all()){shut=c.shut;return true;}
        c.walk(root,o,way,r,0);if(c.deeper)return false;if(c.last.what)note.body=c.last;shut=c.shut;
        q.over=c.over||!c.list;q.count=c.count;for(int i=0;i<c.count;++i)q.found[i]=c.found[i];return true;}
    bool more(P o,P d,double far)const override{const Fan& q=last();if(q.city!=this||q.over)return blocks(o,d,1e-3,far,0);for(int i=0;i<q.count;++i)if(lampray::hits(q.found[i],o,d,far))return true;return false;}
    bool eight(const P* o,const P* d,const double* far,unsigned want,int lamp,unsigned& shut)const override{
        static thread_local lampray::Memory memory;auto& note=memory.of(&shade,std::max(0,lamp));if(note.lamp!=lamp){note.lamp=lamp;note.body.what=nullptr;}
        lampray::Rays8 a,b;lampray::V8 l;for(int i=0;i<8;++i){a.x[i]=o[i].x;a.y[i]=o[i].y;a.z[i]=o[i].z;b.x[i]=d[i].x;b.y[i]=d[i].y;b.z[i]=d[i].z;l[i]=far[i];}
        bool deeper=false;shut=lampray::Wide::get().many(shade,root,a,b,l,want,note.body,deeper);return !deeper||shut==want;}
    int veils(P o,P d,double from,double far,double pixel,FormVeil* out,int most)const override{      // more layers than fit: a bundle of thin strands adds up in the last one
        int n=0;const auto keep=[&](const FormVeil& v){int at=n;if(n==most){if(most==0)return;FormVeil& e=out[n-1];const double both=1-(1-e.share)*(1-v.share);if(e.t<=v.t){e.share=both;return;}if(n>1){FormVeil& l=out[n-2];l.share=1-(1-l.share)*(1-e.share);}at=n-1;}else ++n;while(at>0&&out[at-1].t>v.t){out[at]=out[at-1];--at;}out[at]=v;};
        glass(o,d,from,far,pixel,keep);near(o,d,from,far,pixel,[&](const Solid& s){
            const P r=o-s.c;const double k=d.dot(s.v),q=1-k*k;if(q<1e-9)return;const double a=r.dot(d),b=r.dot(s.v),T_=(k*b-a)/q,along=b+T_*k;if(!(T_>from&&T_<far)||std::abs(along)>s.h.y)return;
            const double w=T_*pixel,R=s.h.x;if(R>=Thick*w)return;const double gap=(r+d*T_-s.v*along).size(),share=std::clamp((std::min(gap+w/2,R)-std::max(gap-w/2,-R))/w,0.,1.);if(share<=.002)return;
            FormVeil v;v.t=T_;v.share=share;v.flat=((d-s.v*k)*-1).unit();v.colour={.30,.29,.28};v.rough=.45;v.metal=.6;
            keep(v);});
        if(marks>=0)thinBy(m.part[size_t(marks)],o,d,from,far,pixel,1.6,[&](int i_){const Mark& k_=mark[size_t(i_)];const struct {P c,v,h;int mat;} s{{k_.c[0],k_.c[1],k_.c[2]},k_.mat==Glim?k_.way():P{0,1,0},{k_.r,k_.l,k_.dim/255.},k_.mat};const P r=s.c-o;const double t=r.dot(d),w=t*pixel;if(s.mat==Glim){const double k=d.dot(s.v),q=1-k*k;if(q<1e-6)return;const double a=r.dot(d)*-1,b=r.dot(s.v)*-1,T_=(k*b-a)/q,along=b+T_*k,W=T_*pixel;if(!(T_>from&&T_<far)||2*s.h.x>W)return;const double g=(d*T_-r-s.v*along).size()/W;if(g>=1.5)return;
                const double l=W/std::sqrt(q),part=std::clamp((std::min(along+l/2,s.h.y)-std::max(along-l/2,-s.h.y))/l,0.,1.),h=g<.5?.75-g*g:.5*(1.5-g)*(1.5-g),share=std::min(1.,h*part*2*s.h.x/W);if(share<1e-5)return;FormVeil v;v.t=T_;v.share=share;v.flat=d*-1;v.colour={.3,.3,.3};v.glow=glimGlow()*(.8*s.h.z);if(lampTypes()){const Lit own=lampAt(s.c,0);const P q=hue(own.use),b_=hue(Warm);v.glow={v.glow.x*q.x/b_.x*own.dim,v.glow.y*q.y/b_.y*own.dim,v.glow.z*q.z/b_.z*own.dim};}keep(v);return;}
            if(!(t>from&&t<far)||s.h.x*2>w)return;const double g=(r-d*t).size()/w;if(g>=1.5)return;      // smooth hat of three pixels; its sum over the pixels is one
            const double k=g<.5?.75-g*g:.5*(1.5-g)*(1.5-g),share=std::min(1.,1.17*k*M_PI*s.h.x*s.h.x/(w*w));if(share<1e-5)return;FormVeil v;v.t=std::max(from*1.0001,t-3*s.h.x);v.share=share;v.flat=d*-1;v.colour={.3,.3,.3};v.glow=s.mat==WhiteMark?MarkWhite:P{2.2,.10,.05};keep(v);});
        return n;
    }
    static std::shared_ptr<const Form> make(unsigned seed,double){static std::mutex lock;static std::map<unsigned,std::shared_ptr<const Form>> all;const std::lock_guard<std::mutex> g(lock);auto& q=all[seed];if(!q)q=std::make_shared<City>(seed);return q;}
};
// The same city, but its origin is the square of the quarter with real houses.
struct Near final:Form {
    std::shared_ptr<const Form> all;P o;explicit Near(unsigned seed):all(City::make(seed,0)),o(static_cast<const City*>(all.get())->square){lo=all->lo-o;hi=all->hi-o;}
    bool trace(P e,P d,double from,double far,double pixel,FormHit& h)const override{return all->trace(e+o,d,from,far,pixel,h);}
    bool blocks(P e,P d,double from,double far,double pixel)const override{return all->blocks(e+o,d,from,far,pixel);}
    bool fan(P e,const P* way,const double* far,int rays,double r,int lamp,unsigned& shut)const override{return all->fan(e+o,way,far,rays,r,lamp,shut);}
    bool more(P e,P d,double far)const override{return all->more(e+o,d,far);}
    bool pointLight()const override{return all->pointLight();}
    unsigned pointSun(P p,const P* d,double far,unsigned want,unsigned long long hint,Band band)const override{
        return all->pointSun(p+o,d,far,want,hint,band);
    }
    bool sunWide()const override{return all->sunWide();}
    unsigned sun8(const P* e,const P* d,double far,unsigned want)const override{P a[8];for(int i=0;i<8;++i)a[i]=e[i]+o;return all->sun8(a,d,far,want);}
    bool sunFan(P e,const P* way,int rays,double spread,double far,unsigned& shut)const override{return all->sunFan(e+o,way,rays,spread,far,shut);}
    bool sunMore(P e,P d,double far)const override{return all->sunMore(e+o,d,far);}
    bool eight(const P* e,const P* d,const double* far,unsigned want,int lamp,unsigned& shut)const override{P a[8];for(int i=0;i<8;++i)a[i]=e[i]+o;return all->eight(a,d,far,want,lamp,shut);}
    int veils(P e,P d,double from,double far,double pixel,FormVeil* v,int most)const override{return all->veils(e+o,d,from,far,pixel,v,most);}
    void emitterBounds(const Emission& to)const override{
        Emission q=to;q.at=q.at-q.turn(o);all->emitterBounds(q);
    }
    void lamps(P e,std::vector<FormLamp>& out)const override{const size_t was=out.size();all->lamps(e+o,out);for(size_t i=was;i<out.size();++i)out[i].at=out[i].at-o;}
    static std::shared_ptr<const Form> make(unsigned seed,double){static std::mutex lock;static std::map<unsigned,std::shared_ptr<const Form>> all;const std::lock_guard<std::mutex> g(lock);auto& q=all[seed];if(!q)q=std::make_shared<Near>(seed);return q;}      // one per seed: that is how the renderer knows it stands still
};
inline std::shared_ptr<const Form> day(std::shared_ptr<const Form> f,bool){return f;}      // called by the common code; my forms hold no signs, their lamp light counts only at night anyway
inline Make maker(const std::string& name){if(name=="cinder-near")return &Near::make;if(name=="cinder-capital")return &City::make;return nullptr;}
}}
