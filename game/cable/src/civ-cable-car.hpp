#pragma once
// A CAR of the space elevator, inside and outside, as exact solids of the shared house kit, with the shared materials and people.
// Own axes, metres: x sideways, y up along the trunk, z outwards from the trunk; the origin lies in the middle of the lounge's floor.
// make(CarRecord, seed) places everything. Light: lamps that stand in the room, both suns through the windows, the sky through the windows;
// what bounces from wall to wall is stored once per car for every direction light can come from, so it follows the ride without new work.
#include "civ/structure/steps.hpp"
#include "civ/worlds/engine/wood.hpp"
#include "civ/worlds/engine/metal.hpp"
#include "civ-form.hpp"
#include "people-form.hpp"
#include <array>
#include <immintrin.h>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <memory>
#include <sys/statvfs.h>
#include <unistd.h>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <algorithm>
#include <thread>
namespace cable {
inline namespace v1 {
using civ::P;
struct CarRecord {
    double glass=20.6,high=5.6,core=5.2;                                // radius of the window wall inside, height of the lounge, radius of the lift core
    int panes=26;double sill=.35,transom=3.95;
    double over=44,under=40;                                             // decks above and below, closed for now
    int cloth[3]={civ::Rust,civ::Indigo,civ::Olive};int floor=civ::Timber,wall=civ::Sage,frame=civ::Bronze;
    int plan=0;                                                          // 0 lounge with a bar, 1 rows of benches for people who ride every day, 2 dining car
    double full=.62;                                                     // share of the seats that is taken
};
// Three kinds of car; more by other numbers.
inline CarRecord carRecord(int type){
    CarRecord r;if(type==1){r.plan=1;r.high=4.4;r.transom=3.3;r.panes=34;r.core=4.4;r.cloth[0]=civ::Indigo;r.cloth[1]=civ::Rust;r.cloth[2]=civ::Indigo;r.floor=civ::Slab;r.wall=civ::White;r.frame=civ::Plate;r.full=.42;}
    if(type==2){r.plan=2;r.high=7.2;r.transom=5.1;r.panes=20;r.core=6;r.cloth[0]=civ::Olive;r.cloth[1]=civ::Olive;r.cloth[2]=civ::Rust;r.floor=civ::Ceramic;r.wall=civ::Ochre;r.frame=civ::Copper;r.full=.62;}
    return r;
}
struct Sitter {std::shared_ptr<const civcity::Form> form;P at;double spin;};
    template<class D>static auto someone(D& d,const char* kind){const unsigned s=unsigned(d.of(1,9e6));const double t=d.of(1,60);return civ::life::streetPerson(kind,s,t);}      // for the platforms; a car has its own
// rim, low, high: the lamp's own shade, a round edge at this distance, below and above the lamp's middle; leak: share that comes through its cloth.
struct CarLamp {P at;double r,flux;P tint;double rim=0,low=1e9,high=1e9,leak=0;
    double skip()const{return rim>0?rim*1.25+.06:r+.01;}
    // Share of the lamp's disc that is seen past the edge of its shade, in direction g from the lamp: a soft edge without noise.
    double seen(P g)const{if(rim<=0||g.size()<skip())return 1;const double h=std::max(1e-6,std::sqrt(g.x*g.x+g.z*g.z)),t=g.y/h,c=1/std::sqrt(1+t*t);
        const auto part=[&](double s){s=s*c/r;if(s>=1)return 1.;if(s<=-1)return 0.;return .5+(s*std::sqrt(1-s*s)+std::asin(s))/M_PI;};const double v=part(low-t*rim)+part(t*rim-high);return leak+(1-leak)*std::min(1.,v);}};
struct Car {
    static constexpr int Around=12,Up=6,Bins=Around*Up;                  // directions light can come from; Up: equal steps of the sine of the height
    static constexpr double step=1.5;
    CarRecord rec;civ::Forest f;int part=0;std::vector<Sitter> people;std::vector<CarLamp> lamp;struct Seat {P at;double turn;bool taken;};std::vector<Seat> seats;civ::Weather weather{.32,0,.55,.10,{.4,.36,.3}};
    int nx=0,ny=0;std::vector<char> free;
    struct Way {float open[Bins],back[3][Bins];};                       // for a surface facing one of 6 ways: share of its light from each direction, straight through a window and after bouncing
    std::vector<Way> way;std::vector<P> warm;                             // warm: the lamps' light after bouncing
    static P times(P a,P b){return {a.x*b.x,a.y*b.y,a.z*b.z};}
    // Draws stand in statements of their own: the order of arguments is the compiler's choice (g++ and clang differ).
    // Passengers come from one company of 48 seated and 12 standing people of each kind that all cars share: nobody is twice in a car, and a face is made once for all cars (it takes .4 s and 2.3 MB).
    // They are only noted here; make() builds them on all cores when the car is furnished.
    struct Guest {const char* kind;unsigned who;double moment;};std::vector<Guest> guest;unsigned company=0;std::map<std::string,unsigned> called;
    template<class D> std::shared_ptr<const civcity::Form> someone(D& d,const char* kind){(void)d.of(1,9e6);const double t=d.of(1,60);const unsigned many=std::string_view(kind)=="bencher"?48:12;guest.push_back({kind,7001u+53u*((called[kind]+++company*17u)%many),t});mark(guest.back().who);mark(t);return nullptr;}
    void seatAll(){std::atomic<size_t> next{0};const auto work=[&]{for(size_t i;(i=next++)<guest.size();)people[i].form=civ::life::streetPerson(guest[i].kind,guest[i].who,guest[i].moment);};std::vector<std::thread> team;for(unsigned i=0;i<std::max(1u,std::thread::hardware_concurrency());++i)team.emplace_back(work);for(auto& t:team)t.join();guest.clear();called.clear();}
    // ---- shapes
    static P polar(double r,double a,double y){return {r*std::sin(a),y,r*std::cos(a)};}      // a from z (outwards) towards x
    void make(const CarRecord& q,unsigned seed){
        using namespace civ;rec=q;company=seed;civ::Dice d(seed);Build b;const double R=q.glass,H=q.high,pi=M_PI;
        const auto put=[&](P c,double hx,double hy,double hz,int m,double spin,double round){round=std::min({round,hx*.45,hz*.45});b.loft(c.y-hy,c.y+hy,{c.x,c.z,hx,hz,round},{c.x,c.z,hx,hz,round},m,spin);};
        const auto light=[&](P at,double r,double flux,P tint,double rim=0,double low=1e9,double high=1e9,double leak=0){b.put(Oval,at,{r,r,r},civ::Lamp);lamp.push_back({at,r,flux,tint,rim,low,high,leak});};
        const P soft{1.,.93,.82},warm_{1.,.86,.69};
        // Shell: floor, ceiling with ribs, sill, frames, core. The glass itself is no body: see pane().
        b.drum(0,0,-.30,0,R+.55,R+.55,q.floor);b.drum(0,0,H,H+.35,R+.55,R+.55,q.wall);
        b.ring(0,0,0,.004,q.core+4.1,q.core+4.1,.12,q.frame);                                      // brass strip where the bar's floor begins
        b.ring(0,0,0,q.sill,R+.35,R+.35,.47,Timber);b.ring(0,0,q.sill,q.sill+.03,R+.36,R+.36,.53,Timber);
        b.ring(0,0,q.transom,q.transom+.09,R+.12,R+.12,.20,q.frame);b.ring(0,0,H-.42,H,R+.35,R+.35,.80,q.wall);b.ring(0,0,H-.47,H-.42,R+.30,R+.30,.80,q.frame);
        b.ring(0,0,.985,1.013,R-.225,R-.225,.028,q.frame);                                          // handrail in front of the glass
        for(int i=0;i<q.panes;++i){
            const double a=2*pi*i/q.panes;put(polar(R+.02,a,H/2),.045,H/2,.15,q.frame,a,.012);put(polar(R-.14,a,H/2),.028,H/2,.03,Dark,a,.005);
            b.rod(polar(R-.10,a,.999),polar(R-.24,a,.999),.009,q.frame);
            for(int e:{-1,1})for(double y:{.62,2.2,3.7,4.3})b.put(Oval,polar(R-.13,a+e*.0014,y),{.009,.009,.009},q.frame);      // screws of the frame
            // Ribs run from the frames to the core, deeper towards the core.
            if(i%2==0){const P m=polar((R+q.core)/2,a,H-.17);put(m,.085,.17,(R-q.core)/2,Timber,a,.02);put(polar(q.core+1.5,a,H-.42),.07,.10,1.4,Timber,a,.02);}
        }
        {   // Door in the first pane: two glazed leaves in a strong frame, threshold, handles, a lamp above. The rail and the sill end beside it (door leaves stand in front of the sill).
            const double a=pi/q.panes,w=R*std::sin(pi/q.panes)-.25;const double sn=std::sin(a),cs=std::cos(a);const auto on=[&](double u,double y,double r){return P{r*sn+u*cs,y,r*cs-u*sn};};
            for(int e:{-1,1}){put(on(e*1.35,1.25,R-.50),.09,1.25,.16,q.frame,a,.02);put(on(e*.66,.32,R-.50),.60,.30,.035,Timber,a,.01);for(double u:{.10,1.22})put(on(e*u,1.22,R-.50),.045,1.20,.035,q.frame,a,.008);put(on(e*.66,2.38,R-.50),.60,.045,.035,q.frame,a,.008);b.rod(on(e*.24,.95,R-.60),on(e*.24,1.45,R-.60),.014,q.frame);}
            put(on(0,2.56,R-.50),1.44,.10,.18,q.frame,a,.02);put(on(0,.006,R-1.1),1.3,.006,.45,Dark,a,.004);(void)w;}
        b.drum(0,0,0,H,q.core,q.core,q.wall);b.ring(0,0,0,1.15,q.core+.05,q.core+.05,.08,Timber);b.ring(0,0,1.15,1.20,q.core+.08,q.core+.08,.12,Timber);b.ring(0,0,0,.12,q.core+.075,q.core+.075,.1,Dark);
        const double lift[3]={.55,2.35,4.45};                                                    // doors: two lifts, one stair
        for(double a:lift){
            put(polar(q.core+.06,a,1.22),.98,1.22,.10,q.frame,a,.02);for(int e:{-1,1})put(polar(q.core+.12,a+e*.076,1.11),.40,1.09,.07,Plate,a+e*.076,.01);
            for(int e:{-1,1})b.rod(polar(q.core+.24,a+e*.014,.85),polar(q.core+.24,a+e*.014,1.35),.014,q.frame);
            put(polar(q.core+.17,a+.225,1.18),.05,.10,.02,q.frame,a+.225,.01);b.put(Oval,polar(q.core+.195,a+.225,1.22),{.016,.016,.01},Bone);b.put(Oval,polar(q.core+.195,a+.225,1.15),{.016,.016,.01},Bone);
            light(polar(q.core+.30,a,2.66),.07,1500,soft,.09,.06);b.rod(polar(q.core,a,2.78),polar(q.core+.30,a,2.78),.012,q.frame);b.drum(polar(q.core+.30,a,0).x,polar(q.core+.30,a,0).z,2.72,2.79,.09,.09,q.frame);
        }
        // Bar round part of the core: counter in short straight pieces, stools, shelves with bottles behind it.
        const double bar=q.core+2.6;
        if(q.plan!=1)for(int i=0;i<9;++i){const double a=1.05+.105*i*1.02;put(polar(bar,a,.52),.42,.50,.05,Timber,a,.01);put(polar(bar-.12,a,1.06),.435,.035,.36,Ceramic,a,.02);if(i)b.rod(polar(bar+.14,a-.05,.18),polar(bar+.14,a+.05,.18),.018,q.frame);
            if(i%2==0&&i<9){const P s=polar(bar+.62,a+d.of(-.02,.02),0);b.drum(s.x,s.z,0,.03,.20,.20,Dark);b.rod({s.x,0,s.z},{s.x,.70,s.z},.028,q.frame);b.drum(s.x,s.z,.70,.78,.19,.19,q.cloth[0]);b.ring(s.x,s.z,.26,.28,.16,.16,.02,q.frame);}
            for(double y:{1.42,1.86,2.30}){put(polar(q.core+.17,a,y),.42,.016,.14,Timber,a,.004);for(double u=-.36;u<.36;){const double w=d.of(.055,.11),h=d.of(.12,.32);if(d.odds(.8)){const P p=polar(q.core+.18,a,0)+P{std::cos(a)*(u+w/2),0,-std::sin(a)*(u+w/2)};const int m=d.odds(.3)?Copper:d.odds(.4)?Clay:d.odds(.5)?Bone:Olive;b.drum(p.x,p.z,y+.016,y+.016+h*.7,w*.42,w*.42,m);b.drum(p.x,p.z,y+.016+h*.7,y+.016+h,w*.15,w*.15,m);}u+=w+.01;}}
            if(i%3==1){const P p=polar(bar-.05,a,2.55);b.rod({p.x,H-.3,p.z},{p.x,2.68,p.z},.007,Dark);b.dome(p.x,p.z,2.50,2.70,.17,.19,.006,Copper);light({p.x,2.54,p.z},.05,2400,warm_,.17,-.04);}}
        if(q.plan!=1)for(int i=0;i<5;++i){const double a=1.1+.2*i+d.of(-.05,.05);const P p=polar(bar-.05+d.of(-.12,.12),a,0);const double t_=1.095+d.of(.08,.13);const int m_=d.odds(.5)?Bone:Ceramic;b.drum(p.x,p.z,1.095,t_,.038,.038,m_);}
        if(q.plan!=1){
            const auto one=[&](const char* kind,P at,double a){people.push_back({someone(d,kind),at,a});};
            one("worker",polar(bar-1.02,1.34,0),1.34+pi*0);                                       // the barkeeper, behind the counter
            for(int i:{5,7}){const double a=1.05+.105*i*1.02;one("bencher",polar(bar+.62,a,.33),a+pi);}      // guests on the stools, feet on the foot ring
            one("talker",polar(bar+.80,1.05+.105*7.1,0),1.05+.105*7.1+pi+.5);
            {const double a=q.plan?4.4:3.7;const P m=polar(9.45,a,0),along{std::cos(a),0,-std::sin(a)};one("walker",m-along*6.5,a+pi/2);}
        }
        // Armchairs in twos and threes, each group turned to the window as somebody left it; low table, lamp, cup, luggage.
        const auto chair=[&](P at,double a,int cloth){                    // a: where it looks
            const auto w=[&](double x,double y,double z){return at+P{std::cos(a)*x+std::sin(a)*z,y,-std::sin(a)*x+std::cos(a)*z};};
            for(int e:{-1,1})for(int k:{-1,1})b.rod(w(.30*e,0,.28*k),w(.28*e,.20,.26*k),.018,q.frame);
            put(w(0,.245,0),.37,.045,.35,Timber,a,.03);put(w(0,.365,.03),.285,.075,.31,cloth,a,.07);put(w(0,.425,.05),.265,.025,.28,cloth,a,.09);
            for(int e:{-1,1}){put(w(.335*e,.44,-.01),.05,.155,.33,cloth,a,.045);put(w(.335*e,.60,.02),.045,.012,.27,Timber,a,.03);}
            const Sec lo{w(0,0,-.30).x,w(0,0,-.30).z,.33,.065,.05},hi{w(0,0,-.45).x,w(0,0,-.45).z,.30,.05,.045};b.loft(at.y+.30,at.y+1.02,lo,hi,cloth,a);
            const P n=w(0,.93,-.36);b.put(Oval,n,{.19,.075,.06},cloth,a);
        };
        const auto seat=[&](P at,double a,double chance){const bool here=d.odds(chance);seats.push_back({at,a,here});if(here)people.push_back({someone(d,"bencher"),at,a});};
        if(q.plan==1){
            // Benches in rows along the spokes, back to back, slatted, with poles to hold on to; luggage nets above; straight lamps of many small bodies.
            for(int g=0;g<16;++g){const double a=2*pi*(g+.5)/16;const P o=polar(1,a,0),s{std::cos(a),0,-std::sin(a)};if(g%4==1)continue;
                for(int e:{-1,1})for(int k=0;k<9;++k){const double r=8.6+1.12*k;const P c=o*r+s*(e*.42);if(k%3==0||k==8)for(int f_:{-1,1})b.rod(c+s*(f_*.16),c+s*(f_*.13)+P{0,.42,0},.016,q.frame);if(k<8){const P m=o*(r+.56)+s*(e*.42);
                    for(int l=0;l<5;++l)put(m+s*(e*(-.20+.095*l))+P{0,.435,0},.040,.013,.55,Timber,a,.01);for(int l=0;l<4;++l)put(m+s*(e*(-.235-.02*l))+P{0,.56+.11*l,0},.011,.045,.55,l<2?q.cloth[0]:int(Timber),a,.004);
                    const bool here=d.odds(q.full);seats.push_back({m,a+e*pi/2,here});if(here)people.push_back({someone(d,"bencher"),m,a+e*pi/2});else if(d.odds(.12)){const int m_=d.odds(.5)?int(Rust):int(Olive);const double t_=a+d.of(-.3,.3);put(m+P{0,.60,0},.15,.15,.24,m_,t_,.04);}}}
                for(double r:{8.5,13.1,17.8}){b.rod(o*r,o*r+P{0,q.high,0},.02,q.frame);}b.rod(o*8.5+P{0,2.05,0},o*17.8+P{0,2.05,0},.017,q.frame);
                for(int e:{-1,1})b.rod(o*8.6+s*(e*.3)+P{0,2.25,0},o*17.6+s*(e*.3)+P{0,2.25,0},.012,q.frame);for(int k=0;k<30;++k)b.rod(o*(8.6+.31*k)+s*-.3+P{0,2.25,0},o*(8.6+.31*k)+s*.3+P{0,2.25,0},.005,q.frame);}
            for(int g=0;g<16;++g){const double a=2*pi*g/16;put(polar(13.2,a,q.high-.26),.10,.03,4.2,White,a,.02);for(int k=0;k<4;++k)light(polar(10.1+2.05*k,a,q.high-.33),.06,2100,{1.,.93,.82},.10,.04);}
        }
        if(q.plan==2){
            // Long tables on two rings, people opposite each other, cloths, plates, bowls, bottles, a lamp over every table.
            for(int g=0;g<13;++g){const double a=2*pi*(g+.5)/13,r=15.4;const P o=polar(1,a,0),s{std::cos(a),0,-std::sin(a)};put(o*r+P{0,.72,0},.44,.022,2.3,Timber,a,.02);for(int e:{-1,1}){put(o*(r+1.8*e)+P{0,.36,0},.30,.34,.05,Timber,a,.02);}b.rod(o*(r-1.8)+P{0,.22,0},o*(r+1.8)+P{0,.22,0},.03,q.frame);
                for(int e:{-1,1}){put(o*r+s*(e*.86)+P{0,.425,0},.17,.022,2.2,Timber,a,.02);for(double k:{-1.7,0.,1.7})put(o*(r+k)+s*(e*.86)+P{0,.20,0},.13,.20,.03,Timber,a,.01);
                    for(int k=0;k<4;++k){const P m=o*(r-1.65+1.1*k)+s*(e*.86);const P n=o*(r-1.65+1.1*k)+s*(e*.24);const bool here=d.odds(q.full);seats.push_back({m,a-e*pi/2,here});if(here)people.push_back({someone(d,"bencher"),m,a-e*pi/2});
                        if(here||d.odds(.3)){b.drum(n.x,n.z,.742,.754,.125,.125,d.odds(.6)?Bone:Ceramic);b.dome(n.x,n.z,.754,.80,.07,.045,.004,d.odds(.5)?Clay:Saffron);const P u=n+o*.19;b.drum(u.x,u.z,.742,.83,.033,.033,d.odds(.5)?Bone:Copper);}}}
                const P m=o*(r+d.of(-.5,.5));b.drum(m.x,m.z,.742,.96,.045,.045,Olive);b.drum(m.x,m.z,.96,1.05,.016,.016,Olive);for(double k:{-1.15,1.15}){const P l=o*(r+k);b.rod({l.x,q.high-.3,l.z},{l.x,2.16,l.z},.007,Dark);b.dome(l.x,l.z,1.94,2.16,.24,.21,.007,Copper);light({l.x,1.99,l.z},.06,2600,warm_,.24,-.05);}}
        }
        const int groups=q.plan?0:9;
        for(int g=0;g<groups;++g){
            double a=2*pi*(g+.5*d.of(.55,1.45))/groups;const double r=R-d.of(.95,1.02);if(!g)a=std::max(a,.33);      /* the door stands left of the first group */ const int n=d.odds(.35)?3:2,cloth=q.cloth[int(d.of(0,2.999))];
            for(int k=0;k<n;++k){const double o=(k-(n-1)*.5)*d.of(1.30,1.45),turn=a+pi*0+d.of(-.12,.12)-.16*(k-(n-1)*.5);const P at=polar(r,a,0)+P{std::cos(a)*o,0,-std::sin(a)*o};chair(at,turn,cloth);seat(at,turn,q.full);}
            const double side=(n-1)*.72+.80;const auto beside=[&](double u,double in){return polar(r-in,a,0)+P{std::cos(a)*u,0,-std::sin(a)*u};};const P t=beside(side,.02);b.drum(t.x,t.z,.40,.435,.34,.34,Timber);b.drum(t.x,t.z,.03,.40,.035,.035,q.frame);b.drum(t.x,t.z,0,.03,.20,.20,q.frame);
            b.drum(t.x-.12,t.z+.06,.435,.515,.036,.036,Bone);b.drum(t.x-.12,t.z+.06,.435,.443,.07,.07,Bone);if(d.odds(.6))put({t.x+.12,.447,t.z-.08},.09,.012,.13,Indigo,d.of(0,3),.004);
            // Lamp on a stem behind the group.
            const P s=beside(-side+.12,.28);const double up=d.of(-.42,-.12);b.drum(s.x,s.z,0,.035,.16,.16,q.frame);b.rod({s.x,0,s.z},{s.x,1.44+up,s.z},.013,q.frame);b.loft(1.44+up,1.72+up,{s.x,s.z,.21,.21,.21},{s.x,s.z,.115,.115,.115},Wool);b.ring(s.x,s.z,1.432+up,1.446+up,.215,.215,.012,q.frame);b.ring(s.x,s.z,1.714+up,1.728+up,.12,.12,.012,q.frame);b.rod({s.x,1.72+up,s.z},{s.x,1.78+up,s.z},.006,q.frame);b.put(Oval,{s.x,1.79+up,s.z},{.014,.018,.014},q.frame);light({s.x,1.55+up,s.z},.05,1100,warm_,.165,-.10,.15,.25);
            if(d.odds(.7)){const P c=beside(side+.55,.12);const double e=d.of(0,3);const int m=d.odds(.5)?Rust:Dark;put({c.x,.26,c.z},.27,.24,.11,m,e,.03);b.rod({c.x-.08,.55,c.z},{c.x+.08,.55,c.z},.011,Dark);for(int k:{-1,1}){b.rod({c.x+.08*k,.49,c.z},{c.x+.08*k,.55,c.z},.009,Dark);put({c.x+std::cos(e)*.17*k,.26,c.z-std::sin(e)*.17*k},.014,.245,.115,Timber,e,.004);}}
        }
        if(!q.plan){
            // Rugs under the groups, an inner ring of small tables for two, low bookcases between the groups, telescopes at the glass.
            for(int g=0;g<groups;++g){const double a=2*pi*(g+.5)/groups;const P c=polar(R-3.0,a,0);const int m=q.cloth[(g*2+1)%3];b.drum(c.x,c.z,0,.012,2.35,2.35,Wool);b.ring(c.x,c.z,.012,.016,2.30,2.30,.22,m);b.ring(c.x,c.z,.012,.016,1.70,1.70,.05,m);
                const double e=2*pi*(g+1.)/groups;if(g==groups-1)continue;                            // here is the door
                const P s=polar(R-3.2,e,0);put(s+P{0,.05,0},.19,.05,1.25,Dark,e,.01);for(double y:{.12,.50,.88})put(s+P{0,y,0},.21,.016,1.30,Timber,e,.006);for(double k:{-1.28,-.43,.43,1.28})put(s+P{std::sin(e)*k,.50,std::cos(e)*k},.205,.38,.016,Timber,e,.004);
                for(int side:{-1,1})for(double y:{.136,.516})for(double u=-1.22;u<1.2;){const double w=d.of(.018,.05),h=d.of(.20,.31);if(d.odds(.86)&&std::abs(std::abs(u+w/2)-.43)>.05){const P o{std::sin(e)*(u+w/2)+std::cos(e)*.10*side,y+h/2,std::cos(e)*(u+w/2)-std::sin(e)*.10*side};put(s+o,.075,h/2,w*.47,d.odds(.3)?int(Rust):d.odds(.3)?int(Indigo):d.odds(.4)?int(Olive):d.odds(.5)?int(Bone):int(Saffron),e,.002);}u+=w+.002;}
                if(g%2==0){const P v=polar(R-.95,e,0);for(int k=0;k<3;++k){const double z=2*pi*k/3;b.rod(v+P{.30*std::sin(z),0,.30*std::cos(z)},v+P{0,1.12,0},.014,q.frame);}b.rod(v+P{0,1.10,0},v+P{0,1.24,0},.03,q.frame);const P f_{std::sin(e)*.98,-.20,std::cos(e)*.98};b.rod(v+P{0,1.27,0}-f_*.30,v+P{0,1.27,0}+f_*.42,.045,Copper);b.rod(v+P{0,1.27,0}+f_*.42,v+P{0,1.27,0}+f_*.50,.056,q.frame);b.rod(v+P{0,1.27,0}-f_*.40,v+P{0,1.27,0}-f_*.30,.022,Dark);}}
            b.ring(0,0,.002,.012,11.0,11.0,1.55,Wool);for(double r:{10.95,9.62})b.ring(0,0,.012,.016,r,r,.10,q.cloth[1]);for(double r:{10.73,9.75})b.ring(0,0,.012,.0145,r,r,.035,q.cloth[0]);
            for(int k=0;k<72;++k){const double v=2*pi*k/72,h=2*pi*(k+.5)/72;put(polar(10.22,v,.0135),.311,.0025,.311,q.cloth[0],v+pi/4,.002);put(polar(10.22,v,.0145),.235,.0025,.235,Wool,v+pi/4,.002);put(polar(10.22,v,.0155),.125,.0025,.125,q.cloth[2],v+pi/4,.002);for(double r:{9.93,10.51})put(polar(r,h,.0135),.075,.0025,.075,q.cloth[1],h+pi/4,.002);}      // lozenges tip to tip, a small one in every gap
            for(double a:{2*pi*3.5/11,2*pi*8.5/11}){                                             // round sofas, open towards the window
                const P c=polar(13.7,a,0);b.drum(c.x,c.z,0,.014,3.1,3.1,Wool);b.ring(c.x,c.z,.014,.018,3.05,3.05,.30,q.cloth[0]);const int cloth=q.cloth[1];
                for(int k=0;k<9;++k){const double s=a+pi+(k-4)*.52;const auto w=[&](double r,double y){return c+P{r*std::sin(s),y,r*std::cos(s)};};put(w(2.05,.17),.50,.13,.40,Timber,s,.03);put(w(2.0,.37),.525,.075,.41,cloth,s,.07);put(w(2.42,.60),.60,.26,.09,cloth,s,.07);put(w(2.52,.45),.63,.42,.03,Timber,s,.01);if(d.odds(.45)){const double l=d.of(-.2,.2);put(w(2.24,.55)+P{std::cos(s)*l,0,-std::sin(s)*l},.20,.15,.06,q.cloth[k%3],s+d.of(-.2,.2),.06);}if(k%2==0)seat(w(1.93,0),s+pi,q.full);}
                b.drum(c.x,c.z,.30,.345,.62,.62,Timber);b.drum(c.x,c.z,.02,.30,.30,.36,Dark);for(int k=0;k<4;++k){const double s=d.of(0,6.28);b.drum(c.x+.4*std::sin(s),c.z+.4*std::cos(s),.345,.43,.036,.036,k%2?Bone:Ceramic);}b.dome(c.x,c.z,.345,.42,.17,.07,.008,Copper);}
            for(double a:{.95,2.75,4.85})for(int k=0;k<4;++k){const P c=polar(q.core+.75+.34*(k%2),a+.045*k,0);const double h=d.of(.22,.36),e=a+d.of(-.3,.3);const int m=d.odds(.4)?Rust:d.odds(.5)?Dark:Olive;put({c.x,h+.02,c.z},.24,h,.12,m,e,.03);for(double y:{h*.6,h*1.4})put({c.x,y+.02,c.z},.244,.012,.124,Timber,e,.004);b.rod({c.x-.07,2*h+.07,c.z},{c.x+.07,2*h+.07,c.z},.011,Dark);}
            for(int g=0;g<11;++g){if(g==3||g==8)continue;const double a=2*pi*(g+.5)/11,r=12.6+d.of(-.35,.35),turn=a+d.of(-.6,.6);const P t=polar(r,a,0);b.drum(t.x,t.z,.70,.735,.42,.42,Timber);b.drum(t.x,t.z,.03,.70,.03,.03,q.frame);b.drum(t.x,t.z,0,.03,.24,.24,q.frame);
                for(int e:{-1,1}){const double z=turn+(e+1)*pi/2;const P at=t-P{std::sin(z),0,std::cos(z)}*.86;chair(at,z,q.cloth[g%3]);seat(at,z,q.full);const P u=t-P{std::sin(z),0,std::cos(z)}*.22;if(d.odds(.7)){b.drum(u.x,u.z,.735,.742,.07,.07,Bone);b.drum(u.x,u.z,.742,.815,.036,.036,Bone);}}}
        }
        // Inner ring: hanging lamps, and a few people who stand and look out.
        if(q.plan!=1)for(int i=0;i<14;++i){const double a=2*pi*(i+.25)/14,r=q.plan==2?10.4:i&1?10.2:14.6;const P p=polar(r,a,0);b.rod({p.x,H-.3,p.z},{p.x,3.42,p.z},.009,Dark);b.dome(p.x,p.z,3.20,3.42,.30,.21,.008,Copper);light({p.x,3.26,p.z},.075,9500,soft,.30,-.06);}
        // Bowls on the core throw their light at the ceiling; the ceiling lights the room.
        for(int i=0;i<10;++i){const double a=2*pi*(i+.5)/10,y=q.high-1.75;const P p=polar(q.core+.52,a,y);b.rod(polar(q.core,a,y-.16),polar(q.core+.52,a,y-.13),.016,q.frame);b.drum(p.x,p.z,y-.14,y-.115,.21,.21,q.frame);b.ring(p.x,p.z,y-.14,y-.01,.22,.22,.012,q.frame);light(p,.075,8500,soft,.21,-1e9,-.01);}
        for(int i=0;i<5;++i){double a=d.of(0,2*pi);if(!q.plan){const int g=int(d.of(0,7.999));a=2*pi*(g+1.)/groups+(d.odds(.5)?.05:-.05);}people.push_back({someone(d,i&1?"listener":"stander"),polar(R-d.of(.95,1.4),a,0),a+d.of(-.4,.4)});}
        // Outside: closed decks above and below, a collar at each joint, arms that hold the rails at the trunk's side.
        b.drum(0,0,H+.36,q.over,R+.75,R+.75,Hull);b.drum(0,0,-q.under,-.31,R+.75,R+.75,Hull);for(double y:{-39.,-26.,-13.,-1.2,6.9,18.,31.,43.})b.drum(0,0,y,y+.8,R+1.15,R+1.15,Dark);
        b.flare(0,0,q.over,q.over+9,3,R*.8,R*.8,false,Hull);
        for(double y:{-34.,-14.,16.,38.})for(int e:{-1,1}){b.rod({9.*e,y,-R+2},{17.*e,y+(y>0?6:-6),-62},1.1,Plate);b.rod({9.*e,y+(y>0?9:-9),-R+2},{17.*e,y+(y>0?6:-6),-62},.6,Dark);b.box(17*e-2.2,17*e+2.2,y+(y>0?6:-6)-4.5,y+(y>0?6:-6)+4.5,-66,-60,Dark);}
        civ::Part p;p.solid=std::move(b.all);const size_t count=p.solid.size();part=f.add(std::move(p));
        const auto t0=std::chrono::steady_clock::now();seatAll();const auto t1=std::chrono::steady_clock::now();gather();if(const std::string name=storeName();name.empty())bake();else if(!load(name)){bake();save(name);}openSight();
        std::fprintf(stderr,"PERI_CIV_CABLE car: %zu solids, %zu lamps, %zu people, stored light %.1f MB in %.1f s, people in %.1f s\n",count,lamp.size(),people.size(),way.size()*sizeof(Way)/1e6+warm.size()*sizeof(P)/1e6,std::chrono::duration<double>(std::chrono::steady_clock::now()-t1).count(),std::chrono::duration<double>(t1-t0).count());
    }
    // ---- stored light from a file. PERI_CIV_CABLE_CARSTORE=FOLDER: the light a car keeps depends only on its bodies, lamps and passengers. A file that is missing, cut or wrong is never used; the light is then made as always.
    // The name holds the checksum of all that goes in, and `version`: raise it whenever bake() or the materials change. Nothing is deleted; with less than 10 GB free nothing is written.
    static constexpr std::uint64_t version=1;std::uint64_t marked=0x9e3779b97f4a7c15ull;
    template<class T> void mark(T v){double d=double(v);std::uint64_t q;std::memcpy(&q,&d,8);marked=mix_(marked,q);}
    static std::uint64_t mix_(std::uint64_t a,std::uint64_t b){a=(a^b)*0xd6e8feb86659fd93ull;return a^(a>>32);}
    static std::uint64_t sum_(const void* at,size_t n,std::uint64_t h){const char* c=static_cast<const char*>(at);for(;n>=8;n-=8,c+=8){std::uint64_t q;std::memcpy(&q,c,8);h=mix_(h,q);}for(;n;--n,++c)h=mix_(h,std::uint64_t((unsigned char)*c));return h;}
    struct Top {char word[8];std::uint64_t key,cells,sum;std::int32_t nx,ny;};
    std::string storeName(){const char* e=std::getenv("PERI_CIV_HEADSTORE");if(!e||!*e)return {};      // beside the people's heads
        
        mark(version);mark(step);mark(Bins);mark(rec.glass);mark(rec.high);mark(rec.core);for(const auto& q:f.part[size_t(part)].solid){mark(q.kind);mark(q.mat);for(const P& v:{q.c,q.h}){mark(v.x);mark(v.y);mark(v.z);}}
        for(const auto& l:lamp){for(const P& v:{l.at,l.tint}){mark(v.x);mark(v.y);mark(v.z);}for(double v:{l.r,l.flux,l.rim,l.low,l.high,l.leak})mark(v);}for(const auto& q:people){mark(q.at.x);mark(q.at.y);mark(q.at.z);mark(q.spin);}
        char n[40];std::snprintf(n,sizeof n,"/car-%016llx.light",(unsigned long long)marked);return e+std::string(n);}
    std::uint64_t check(const Top& t)const{std::uint64_t h=mix_(t.key,t.cells);h=mix_(h,std::uint64_t(t.nx)*4096u+std::uint64_t(t.ny));h=sum_(way.data(),way.size()*sizeof(Way),h);h=sum_(warm.data(),warm.size()*sizeof(P),h);return sum_(free.data(),free.size(),h);}
    bool load(const std::string& name){std::FILE* q=std::fopen(name.c_str(),"rb");if(!q)return false;const int X=2*int(std::ceil(rec.glass/step)),Y=4;const size_t N=size_t(X)*size_t(X)*size_t(Y);Top t{};char over;
        bool ok=std::fread(&t,sizeof t,1,q)==1&&!std::memcmp(t.word,"PERICAR1",8)&&t.key==marked&&t.nx==X&&t.ny==Y&&t.cells==N;
        if(ok){way.resize(N*6);warm.resize(N*6);free.resize(N);ok=std::fread(way.data(),sizeof(Way),way.size(),q)==way.size()&&std::fread(warm.data(),sizeof(P),warm.size(),q)==warm.size()&&std::fread(free.data(),1,N,q)==N&&std::fread(&over,1,1,q)==0&&check(t)==t.sum;}
        std::fclose(q);if(ok){nx=X;ny=Y;}else std::fprintf(stderr,"PERI_CIV_CABLE car: %s is not whole, its light is made again\n",name.c_str());return ok;}
    void save(const std::string& name)const{const size_t cut=name.rfind('/');struct statvfs v;if(::statvfs(name.substr(0,cut).c_str(),&v)||double(v.f_bavail)*double(v.f_frsize)<10e9)return;
        Top t{};std::memcpy(t.word,"PERICAR1",8);t.key=marked;t.cells=free.size();t.nx=nx;t.ny=ny;t.sum=check(t);const std::string half=name+"."+std::to_string(::getpid())+".half";std::FILE* q=std::fopen(half.c_str(),"wb");if(!q)return;
        bool ok=std::fwrite(&t,sizeof t,1,q)==1&&std::fwrite(way.data(),sizeof(Way),way.size(),q)==way.size()&&std::fwrite(warm.data(),sizeof(P),warm.size(),q)==warm.size()&&std::fwrite(free.data(),1,free.size(),q)==free.size();ok=!std::fclose(q)&&ok;
        if(!ok||std::rename(half.c_str(),name.c_str()))std::remove(half.c_str());}      // nobody ever sees half a file
    // ---- rays
    struct Near {double t=1e30;civ::Surface s;P glow{0,0,0};double foot=.002;};
    static P into(const Sitter& q,P v){const double c=std::cos(q.spin),s=std::sin(q.spin);return {v.x*c-v.z*s,v.y,v.x*s+v.z*c};}
    static P out(const Sitter& q,P v){const double c=std::cos(q.spin),s=std::sin(q.spin);return {v.x*c+v.z*s,v.y,v.z*c-v.x*s};}
    // Search tree over the passengers' boxes: a ray asks only those it passes, however many sit there. Left child is the next node; `next`: where to go on when a box is missed.
    struct Crowd {double lo[3],hi[3];int who,next;};std::vector<Crowd> crowd;
    void gather(){
        crowd.clear();std::vector<int> id(people.size());std::vector<std::array<double,6>> box(people.size());
        for(size_t i=0;i<people.size();++i){id[i]=int(i);const Sitter& q=people[i];auto& b=box[i];b={1e30,1e30,1e30,-1e30,-1e30,-1e30};
            for(int e=0;e<8;++e){const P w=q.at+out(q,P{double(e&1?q.form->hi.x:q.form->lo.x),double(e&2?q.form->hi.y:q.form->lo.y),double(e&4?q.form->hi.z:q.form->lo.z)});const double v[3]={w.x,w.y,w.z};for(int k=0;k<3;++k){b[size_t(k)]=std::min(b[size_t(k)],v[k]-1e-3);b[size_t(k+3)]=std::max(b[size_t(k+3)],v[k]+1e-3);}}}
        const std::function<void(int,int)> split=[&](int a,int n){const size_t me=crowd.size();crowd.push_back({});Crowd t{{1e30,1e30,1e30},{-1e30,-1e30,-1e30},-1,0};
            for(int i=a;i<a+n;++i)for(int k=0;k<3;++k){t.lo[k]=std::min(t.lo[k],box[size_t(id[size_t(i)])][size_t(k)]);t.hi[k]=std::max(t.hi[k],box[size_t(id[size_t(i)])][size_t(k+3)]);}
            if(n==1)t.who=id[size_t(a)];else{const int k=t.hi[0]-t.lo[0]>t.hi[2]-t.lo[2]?0:2,m=n/2;std::sort(id.begin()+a,id.begin()+a+n,[&](int x,int y){const double u=box[size_t(x)][size_t(k)]+box[size_t(x)][size_t(k+3)],v=box[size_t(y)][size_t(k)]+box[size_t(y)][size_t(k+3)];return u<v||(u==v&&x<y);});split(a,m);split(a+m,n-m);}
            t.next=int(crowd.size());crowd[me]=t;};
        if(!people.empty())split(0,int(people.size()));}
    template<class Use> void bodies(P o,P d,double far,Use use)const{
        const double o3[3]={o.x,o.y,o.z},i3[3]={1/(std::abs(d.x)<1e-12?1e-12:d.x),1/(std::abs(d.y)<1e-12?1e-12:d.y),1/(std::abs(d.z)<1e-12?1e-12:d.z)};
        for(int at=0;at<int(crowd.size());){const Crowd& box=crowd[size_t(at)];double from=0,to=far;for(int k=0;k<3;++k){const double u=(box.lo[k]-o3[k])*i3[k],v=(box.hi[k]-o3[k])*i3[k];from=std::max(from,std::min(u,v));to=std::min(to,std::max(u,v));}
            if(from>to){at=box.next;continue;}++at;if(box.who<0)continue;const Sitter& q=people[size_t(box.who)];const P O=into(q,o-q.at),D=into(q,d);double a=1e-4,b=far;bool in=true;const double oo[3]={O.x,O.y,O.z},dd[3]={D.x,D.y,D.z},lo[3]={q.form->lo.x,q.form->lo.y,q.form->lo.z},hi[3]={q.form->hi.x,q.form->hi.y,q.form->hi.z};
            for(int k=0;k<3&&in;++k){const double i=1/(std::abs(dd[k])<1e-12?1e-12:dd[k]);double p=(lo[k]-oo[k])*i,r=(hi[k]-oo[k])*i;if(p>r)std::swap(p,r);a=std::max(a,p);b=std::min(b,r);in=a<=b;}
            if(in&&use(q,O,D))return;}
    }
    bool blocked(P o,P d,double far,double seen=.002)const{civ::Found h;h.t=far;if(f.trace(part,o,d,1e-3,h,true))return true;bool hit=false;bodies(o,d,far,[&](const Sitter& q,P O,P D){return hit=q.form->blocks(O,D,1e-3,far,seen);});return hit;}
    // EIGHT SHADOW RAYS TOGETHER. All lamps are asked from the same place, so every box on the way is met once with eight directions instead of eight times. Boxes are widened by a hair, because here they are met in short numbers.
    // Gives the rays that are stopped. t stays the same number inside a copy, because the direction is scaled along with the ray.
    // What stopped a ray: the solid and the copies it lies in. The next point mostly has the same part between it and the lamp, so that one is asked first; the answer is the same with and without it.
    struct Stop {int deep=-1,copy[4]{},solid=0;};
    bool again(const Stop& s,P o,P d,double far)const{int which=part;for(int k=0;k<s.deep;++k){const auto& q=f.part[size_t(which)];if(size_t(s.copy[k])>=q.copy.size())return false;const auto& g=q.copy[size_t(s.copy[k])];const P r=o-g.at;o={r.dot(g.u)/g.sx,r.dot(g.v)/g.sy,r.dot(g.w)/g.sz};d={d.dot(g.u)/g.sx,d.dot(g.v)/g.sy,d.dot(g.w)/g.sz};which=g.part;}
        const auto& q=f.part[size_t(which)];double t;P z;return size_t(s.solid)<q.solid.size()&&meet(q.solid[size_t(s.solid)],o,d,1e-3,far,t,z);}
    // Which of eight rays from one place can meet this body at all, before each is asked by itself. Two sure tests: the body's own turned box, and the opening of a ring: whoever starts and ends inside a round opening stays inside it.
    // The big rings round the room (skirting, rail, window frames) have boxes as large as the car, so without the second test every ray asked every one of them. Widened by more than short numbers can be wrong; the answer never changes.
    static unsigned may(const civ::Solid& q,P o,__m256 X,__m256 Y,__m256 Z,__m256 E){
        const P e=o-q.c;const P ax[3]={q.u,q.v,q.w};const double h[3]={q.h.x,q.h.y,q.h.z};__m256 a=_mm256_setzero_ps(),b=E,D[3];double p[3];const __m256 tiny=_mm256_set1_ps(1e-9f),sign=_mm256_set1_ps(-0.f);
        for(int k=0;k<3;++k){const double i=1/h[k];p[k]=e.dot(ax[k])*i;D[k]=_mm256_add_ps(_mm256_add_ps(_mm256_mul_ps(X,_mm256_set1_ps(float(ax[k].x*i))),_mm256_mul_ps(Y,_mm256_set1_ps(float(ax[k].y*i)))),_mm256_mul_ps(Z,_mm256_set1_ps(float(ax[k].z*i))));
            const double wide=1.001+std::abs(p[k])*2e-6;const __m256 d=_mm256_blendv_ps(D[k],tiny,_mm256_cmp_ps(_mm256_andnot_ps(sign,D[k]),tiny,_CMP_LT_OQ));
            const __m256 u=_mm256_div_ps(_mm256_set1_ps(float(-wide-p[k])),d),v=_mm256_div_ps(_mm256_set1_ps(float(wide-p[k])),d);a=_mm256_max_ps(a,_mm256_min_ps(u,v));b=_mm256_min_ps(b,_mm256_max_ps(u,v));}
        __m256 yes=_mm256_cmp_ps(a,b,_CMP_LE_OQ);const double* k=q.s;
        if(q.kind==civ::Arch&&(k[6]>0||(k[4]==0&&k[5]==0))&&k[2]>0&&k[3]>0){const double x=(p[0]-k[0])/k[2],y=(p[1]-k[1])/k[3];if(x*x+y*y<.999){
            const __m256 u=_mm256_add_ps(_mm256_set1_ps(float(x)),_mm256_mul_ps(_mm256_mul_ps(D[0],E),_mm256_set1_ps(float(1/k[2])))),v=_mm256_add_ps(_mm256_set1_ps(float(y)),_mm256_mul_ps(_mm256_mul_ps(D[1],E),_mm256_set1_ps(float(1/k[3]))));
            yes=_mm256_andnot_ps(_mm256_cmp_ps(_mm256_add_ps(_mm256_mul_ps(u,u),_mm256_mul_ps(v,v)),_mm256_set1_ps(.999f),_CMP_LT_OQ),yes);}}
        return unsigned(_mm256_movemask_ps(yes));}
    unsigned stopped(int which,P o,const P* d,const double* far,unsigned live,Stop* by=nullptr,int deep=0)const{
        const auto& q=f.part[size_t(which)];if(q.node.empty()||!live)return 0;const __m256 O[3]={_mm256_set1_ps(float(o.x)),_mm256_set1_ps(float(o.y)),_mm256_set1_ps(float(o.z))};alignas(32) float i_[3][8],e_[8],d_[3][8];
        for(int k=0;k<8;++k){const bool on=live>>k&1;const auto inv=[](double e){return float(1/(std::abs(e)<1e-12?1e-12:e));};i_[0][k]=on?inv(d[k].x):1;i_[1][k]=on?inv(d[k].y):1;i_[2][k]=on?inv(d[k].z):1;e_[k]=on?float(far[k]*1.00001):-1;d_[0][k]=on?float(d[k].x):0;d_[1][k]=on?float(d[k].y):0;d_[2][k]=on?float(d[k].z):0;}const __m256 X_=_mm256_load_ps(d_[0]),Y_=_mm256_load_ps(d_[1]),Z_=_mm256_load_ps(d_[2]);
        const __m256 I[3]={_mm256_load_ps(i_[0]),_mm256_load_ps(i_[1]),_mm256_load_ps(i_[2])},E=_mm256_load_ps(e_),hair=_mm256_set1_ps(2e-5f);unsigned done=0;struct Next {int node;unsigned who;} st[96];int n=0;st[n++]={0,live};
        while(n){const Next now=st[--n];unsigned m=now.who&~done;if(!m)continue;const auto& c=q.node[size_t(now.node)];__m256 a=_mm256_setzero_ps(),e=E;
            for(int k=0;k<3;++k){const __m256 u=_mm256_mul_ps(_mm256_sub_ps(_mm256_sub_ps(_mm256_set1_ps(c.lo[k]),hair),O[k]),I[k]),v=_mm256_mul_ps(_mm256_sub_ps(_mm256_add_ps(_mm256_set1_ps(c.hi[k]),hair),O[k]),I[k]);a=_mm256_max_ps(a,_mm256_min_ps(u,v));e=_mm256_min_ps(e,_mm256_max_ps(u,v));}
            m&=unsigned(_mm256_movemask_ps(_mm256_cmp_ps(a,e,_CMP_LE_OQ)));if(!m)continue;if(c.b>=0){if(n+2<=96){st[n++]={c.b,m};st[n++]={c.a,m};}continue;}
            for(int i=c.a;i<c.a-c.b&&m;++i){const int k=q.order[size_t(i)];if(k>=0){const auto& b=q.solid[size_t(k)];for(unsigned w=m&may(b,o,X_,Y_,Z_,E);w;w&=w-1){const int r=__builtin_ctz(w);double t;P z;if(meet(b,o,d[r],1e-3,far[r],t,z)){done|=1u<<r;m&=~(1u<<r);if(by){by[r].solid=k;by[r].deep=deep;}}}}
                else{const auto& g=q.copy[size_t(-1-k)];const P r=o-g.at;P D[8];for(unsigned w=m;w;w&=w-1){const int x=__builtin_ctz(w);D[x]={d[x].dot(g.u)/g.sx,d[x].dot(g.v)/g.sy,d[x].dot(g.w)/g.sz};}const unsigned hit=stopped(g.part,{r.dot(g.u)/g.sx,r.dot(g.v)/g.sy,r.dot(g.w)/g.sz},D,far,m,deep<4?by:nullptr,deep+1);if(by)for(unsigned w=hit;w;w&=w-1){Stop& z=by[__builtin_ctz(w)];if(deep<4)z.copy[deep]=-1-k;else z.deep=-1;}done|=hit;m&=~hit;}}}
        return done;}
    static P tidy(P c){return {std::clamp(c.x,.01,.9),std::clamp(c.y,.01,.9),std::clamp(c.z,.01,.9)};}
    civ::Surface skin(const civ::Found& h,double px)const{
        using namespace civ;const P n=h.ln.unit();const Solid& q=*h.what;civ::Surface s;
        if(q.mat==Timber&&q.kind!=Cylinder&&std::min({q.h.x,q.h.y,q.h.z})<.5)s=wood::surface(q,h.local-q.c,n,px,h.key,weather,{.6,0,0});
        else if(q.mat==Bronze||q.mat==Dark||q.mat==Plate||q.mat==Copper)s=metal::surface(q,h.local-q.c,n,px,h.key,weather,{metal::Auto,{-1,0,0},.7,0,0});
        else s=wall::surface(q.mat,h.local,n,px,h.key,weather);
        if(!(s.normal.size()>.5))s.normal=n;if(!(s.flat.size()>.5))s.flat=n;if(q.mat==Timber&&n.y>.9&&h.local.y<.05){const double g=(s.colour.x+s.colour.y+s.colour.z)/3;s.colour=s.colour*.45+P{g*1.06,g*1.02,g*.90}*.55;}s.colour=tidy(s.colour);return s;
    }
    bool nearest(P o,P d,double far,double pixel,Near& r)const{const bool hit=nearest_(o,d,far,pixel,r);if(hit)r.foot=pixel*r.t;return hit;}
    bool nearest_(P o,P d,double far,double pixel,Near& r)const{
        civ::Found h;h.t=far;const bool hard=f.trace(part,o,d,1e-3,h);double t=hard?h.t:far;civcity::FormHit g,best;bool soft=false;P n0,n1;
        bodies(o,d,t,[&](const Sitter& q,P O,P D){if(q.form->trace(O,D,1e-3,t,pixel,g)&&g.t<t){t=g.t;best=g;soft=true;n0=out(q,g.flat);n1=out(q,g.normal);}return false;});
        if(soft){r.t=t;r.s.colour=best.colour;r.s.flat=n0;r.s.normal=n1;r.s.rough=best.rough;r.s.metal=best.metal;r.glow=best.glow;return true;}
        if(!hard)return false;
        r.t=h.t;r.s=skin(h,std::max(pixel*h.t,2e-4));r.glow={0,0,0};
        if(h.mat==civ::Lamp){r.s.colour={.6,.6,.6};const P p=o+d*h.t;for(const auto& l:lamp)if((p-l.at).size()<l.r*1.05)r.glow=l.tint*(l.flux/(4*M_PI*l.r*l.r*250));}
        // Cloth shades glow with what their lamp sends through them.
        else if(h.mat==civ::Wool){const P p=o+d*h.t;for(const auto& l:lamp)if(l.leak>0&&(p-l.at).size()<l.skip()){const P v=p-l.at;const double q=v.dot(v),pleat=.84+.16*std::cos(48*std::atan2(v.z,v.x));r.glow=l.tint*(l.leak*l.flux/(4*M_PI*std::max(.012,q)*250)*pleat*std::min(1.,.03/std::max(.012,q)));}}
        return true;
    }
    // ---- light
    static int bin(P d){const int j=std::clamp(int((d.y+1)*.5*Up),0,Up-1);double a=std::atan2(d.x,d.z)/(2*M_PI);a-=std::floor(a);return j*Around+std::min(Around-1,int(a*Around));}
    static P middle(int b){const double y=(b/Around+.5)*2/Up-1,a=(b%Around+.5)*2*M_PI/Around,r=std::sqrt(1-y*y);return {r*std::sin(a),y,r*std::cos(a)};}
    // Straight from the lamps, in the engine's unit (250 lux on white = 1). base < 0: every lamp is asked for its shadow (that is how the stored light is made).
    // Otherwise the strongest first, until all that is left could add less than `spare` of the light already there; the rest counts with the share of the asked ones that got through. most: the largest part of the picture this place can be.
    static inline double spare=.015;
    // WHAT A LAMP SEES. Depths in steps of a millimetre, 0: not looked yet. Any thread may make a look: it always comes out the same.
    static constexpr int Eye=256;struct Free_{void operator()(void* q)const{std::free(q);}};mutable std::unique_ptr<std::atomic<std::uint16_t>[],Free_> sight;
    void openSight(){sight.reset(static_cast<std::atomic<std::uint16_t>*>(std::calloc(lamp.size()*6*Eye*Eye,sizeof(std::uint16_t))));}
    static P eyeWay(int face,int x,int y){const double u=(x+.5)*2/Eye-1,v=(y+.5)*2/Eye-1,e=face&1?-1:1;const int k=face>>1;return (k==0?P{e,u,v}:k==1?P{u,e,v}:P{u,v,e}).unit();}
    double sightOf(size_t who,int face,int x,int y,const P& way)const{auto& q=sight[(who*6+size_t(face))*Eye*Eye+size_t(y)*Eye+size_t(x)];std::uint16_t v=q.load(std::memory_order_relaxed);if(!v){const auto& l=lamp[who];const double from=l.skip();const P o=l.at+way*from;double far=60;civ::Found h;h.t=far;if(f.trace(part,o,way,1e-4,h))far=h.t;
            civcity::FormHit g;bodies(o,way,far,[&](const Sitter& z,P O,P D){if(z.form->trace(O,D,1e-4,far,.002,g)&&g.t<far)far=g.t;return false;});v=std::uint16_t(std::clamp((from+far)*1000,1.,65000.));q.store(v,std::memory_order_relaxed);}return v*.001;}
    // 1 lit, 2 in shade, 0 ask a ray. d: from the place to the lamp, r: how far, m: the wall it lies on.
    int sees(size_t who,P p,P m,P d,double r)const{const P g=d*-1.;const double a[3]={std::abs(g.x),std::abs(g.y),std::abs(g.z)};const int k=a[0]>=a[1]&&a[0]>=a[2]?0:a[1]>=a[2]?1:2;const double top=k==0?g.x:k==1?g.y:g.z,u=(k==0?g.y:g.x)/a[k],v=(k==2?g.y:g.z)/a[k],X=(u+1)*.5*Eye-.5,Y=(v+1)*.5*Eye-.5;const int x=int(std::floor(X)),y=int(std::floor(Y)),face=k*2+(top<0);if(x<0||y<0||x+1>=Eye||y+1>=Eye)return 0;
        const P at=lamp[who].at;const double plane=(p-at).dot(m);int lit=0,shut=0;for(int e=0;e<4;++e){const P w=eyeWay(face,x+(e&1),y+(e>>1));const double c=w.dot(m);if(c*plane<=1e-6)return 0;const double wall=std::min(plane/c,r*1.5),deep=sightOf(who,face,x+(e&1),y+(e>>1),w);if(deep>wall-.004)++lit;else if(deep<wall-.03)++shut;else return 0;if(lit&&shut)return 0;}return lit?1:2;}
    P lamps(P p,P n,unsigned char* known=nullptr,double base=-1,double most=1,const P* wall=nullptr,double seen=.002)const{      // seen: width in metres in which the eye sees p
        struct Ask {double light;int who;double r;P d;};Ask ask[160];int m=0;double left=0;P e{0,0,0};
        for(size_t i=0;i<lamp.size()&&m<160;++i){const auto& l=lamp[i];const P g=l.at-p;const double turned=n.dot(g);if(turned<=0)continue;const double r2=g.dot(g),r=std::sqrt(r2),c=turned/r,w=l.flux/(4*M_PI*std::max(r2,l.r*l.r)*250);if(w*c<.0012)continue;const double see=l.seen(g*-1.);if(see<.004)continue;const double fade=std::min(1.,(w*c-.0012)/.0012);ask[m++]={w*c*fade*see,int(i),r,g*(1/r)};left+=ask[m-1].light;}
        const auto shut=[&](const Ask* q,int many){P d[8];double far[8];unsigned live=0;for(int k=0;k<many;++k){d[k]=q[k].d;far[k]=q[k].r-lamp[size_t(q[k].who)].skip();if(far[k]>1e-3)live|=1u<<k;}unsigned hit=0;if(wall)for(int k=0;k<many;++k)if(live>>k&1u){const int z=sees(size_t(q[k].who),p,*wall,d[k],q[k].r);if(z){live&=~(1u<<k);if(z==2)hit|=1u<<k;}}static thread_local Stop last[2][160];Stop* const mine=last[most<1];Stop by[8];for(int k=0;k<many;++k)if(live>>k&1u&&q[k].who<160){const Stop& s=mine[q[k].who];if(s.deep>=0&&again(s,p,d[k],far[k]))hit|=1u<<k;}
            if(live&~hit)hit|=stopped(part,p,d,far,live&~hit,by);for(int k=0;k<many;++k)if(by[k].deep>=0&&q[k].who<160)mine[q[k].who]=by[k];
            for(unsigned w=live&~hit;w;w&=w-1){const int k=__builtin_ctz(w);bool in=false;bodies(p,d[k],far[k],[&](const Sitter& g,P O,P D){return in=g.form->blocks(O,D,1e-3,far[k],seen);});if(in)hit|=1u<<k;}if(known)for(int k=0;k<many;++k)if(q[k].who<256)known[q[k].who]=hit>>k&1?2:1;return hit;};
        if(base<0||spare<=0){for(int k=0;k<m;k+=8){const int many=std::min(8,m-k);const unsigned hit=shut(ask+k,many);for(int g=0;g<many;++g)if(!(hit>>g&1))e=e+lamp[size_t(ask[k+g].who)].tint*ask[k+g].light;}return e;}
        std::sort(ask,ask+m,[](const Ask& a,const Ask& b){return a.light>b.light||(a.light==b.light&&a.who<b.who);});const double part=std::min(.12,spare/std::max(most,.02));double through=0,asked=0;int k=0;
        while(k<m&&left>=part*(base+through)){int many=0;double sum=0;while(many<8&&k+many<m&&(!many||left-sum>=part*(base+through+.6*sum)))sum+=ask[k+many++].light;const unsigned hit=shut(ask+k,many);for(int g=0;g<many;++g){const Ask& q=ask[k+g];if(!(hit>>g&1)){through+=q.light;e=e+lamp[size_t(q.who)].tint*q.light;}}left-=sum;asked+=sum;k+=many;}
        const double rest=asked>0?through/asked:1;for(;k<m;++k)e=e+lamp[size_t(ask[k].who)].tint*(ask[k].light*rest);return e;
    }
    bool within(P p)const{const double r=std::hypot(p.x,p.z);return r<rec.glass&&r>rec.core+.05&&p.y>0&&p.y<rec.high;}
    P cell(int i,int j,int k)const{return {(i+.5-nx*.5)*step,(j+.5)*rec.high/ny,(k+.5-nx*.5)*step};}
    static P facing(int s){return {s==0?1.:s==1?-1.:0.,s==2?1.:s==3?-1.:0.,s==4?1.:s==5?-1.:0.};}
    void bake(){
        nx=2*int(std::ceil(rec.glass/step));ny=4;const int N=nx*nx*ny;free.assign(size_t(N),0);way.assign(size_t(N*6),Way{});warm.assign(size_t(N*6),P{});
        for(int c=0;c<N;++c){const P p=cell(c%nx,c/(nx*nx),c/nx%nx);if(within(p)&&!blocked(p,{0,1,0},.02))free[size_t(c)]=1;}
        std::atomic<int> next{0};const auto work=[&]{
            for(int c;(c=next++)<N;){if(!free[size_t(c)])continue;const P p0=cell(c%nx,c/(nx*nx),c/nx%nx);
                for(int s=0;s<6;++s){Way& w=way[size_t(c*6+s)];P sum{0,0,0};constexpr int M=64;const P m=facing(s);
                    for(int k=0;k<M;++k){
                        P p=p0,n=m,share{1,1,1};unsigned h=unsigned(c*6+s)*2654435761u+unsigned(k)*40503u;
                        for(int turn=0;turn<5;++turn){
                            const auto r=[&](unsigned q){double v=civ::skin::rnd(int(h>>1),turn*7+int(q),91);return turn?v:q?(k+v)/M:std::fmod(k*.61803398875+v/M,1.);};
                            const double a=2*M_PI*r(0),q=r(1),z=std::sqrt(1-q),l=std::sqrt(q);const P u=n.cross(std::abs(n.y)<.9?P{0,1,0}:P{1,0,0}).unit(),v=n.cross(u);const P d=(u*(l*std::cos(a))+v*(l*std::sin(a))+n*z).unit();
                            civ::Found g;g.t=200;if(!f.trace(part,p,d,1e-3,g)){const int b=bin(d);if(!turn)w.open[b]+=1.f/M;else{w.back[0][b]+=float(share.x/M);w.back[1][b]+=float(share.y/M);w.back[2][b]+=float(share.z/M);}break;}
                            p=p+d*g.t;const P n_=g.ln.unit();if(!within(p+n_*.02)&&std::hypot(p.x,p.z)>rec.glass+.6)break;                     // outer skin of the car
                            if(g.mat==civ::Lamp)break;share=times(share,skin(g,.4).colour)*.95;n=n_;p=p+n*.004;sum=sum+times(share,lamps(p,n))*(1./M);
                            if(turn>1&&std::max({share.x,share.y,share.z})<.06)break;
                        }
                    }
                    warm[size_t(c*6+s)]=sum;}}};
        std::vector<std::thread> team;for(unsigned i=0;i<std::max(1u,std::thread::hardware_concurrency());++i)team.emplace_back(work);for(auto& t:team)t.join();
        // The lamps' bounced light is smooth in truth; what flickers from cell to cell is the small number of rays.
        for(int turn=0;turn<2;++turn){const auto old=warm;for(int c=0;c<N;++c)if(free[size_t(c)])for(int s=0;s<6;++s){P e{0,0,0};double all=0;const int x=c%nx,z=c/nx%nx;for(int k=-1;k<2;++k)for(int i=-1;i<2;++i){if(x+i<0||x+i>=nx||z+k<0||z+k>=nx)continue;const int b=c+i+k*nx;if(!free[size_t(b)])continue;const double w=(i?1:2)*(k?1:2);e=e+old[size_t(b*6+s)]*w;all+=w;}warm[size_t(c*6+s)]=e*(1/all);}}
    }
    // Light of the world outside, in the car's axes; radiance in the engine's unit.
    struct World {P to[2],beam[2],bin[Bins];double see[2];};
    P stored(P p,P n,const World& w)const{
        p=p+n*.35;const double x=std::clamp(p.x/step+nx*.5-.5,0.,nx-1.001),y=std::clamp(p.y/rec.high*ny-.5,0.,ny-1.001),z=std::clamp(p.z/step+nx*.5-.5,0.,nx-1.001);const int i=int(x),j=int(y),k=int(z);P e{0,0,0};double all=0;
        for(int c=0;c<8;++c){const int a=i+(c&1),b=j+(c>>1&1),g=k+(c>>2);const double q=(c&1?x-i:1-x+i)*(c&2?y-j:1-y+j)*(c&4?z-k:1-z+k);const size_t at=size_t(b*nx*nx+g*nx+a);if(q<1e-5||!free[at])continue;all+=q;
            const double m[3]={n.x,n.y,n.z};for(int s=0;s<3;++s){const double v=m[s]*m[s]*q;if(v<1e-5)continue;const size_t f_=at*6+size_t(2*s+(m[s]<0));const Way& o=way[f_];P t=warm[f_];
                for(int l=0;l<Bins;++l)t=t+P{(o.open[l]+o.back[0][l])*w.bin[l].x,(o.open[l]+o.back[1][l])*w.bin[l].y,(o.open[l]+o.back[2][l])*w.bin[l].z};
                // Bounced sun: read between the four stored directions round it, so that nothing jumps while the car rises.
                for(int u=0;u<2;++u)if(w.beam[u].x+w.beam[u].y>1e-5){const P d=w.to[u];const double Y=std::clamp((d.y+1)*.5*Up-.5,0.,Up-1.001);double A=std::atan2(d.x,d.z)/(2*M_PI);A=(A-std::floor(A))*Around-.5;const int y0=int(Y),a0=int(std::floor(A));P r{0,0,0};
                    for(int e=0;e<4;++e){const int l=(y0+(e>>1))*Around+((a0+(e&1))%Around+Around)%Around;const double g_=(e&1?A-a0:1-A+a0)*(e&2?Y-y0:1-Y+y0);r=r+P{o.back[0][l],o.back[1][l],o.back[2][l]}*g_;}
                    t=t+times(r,w.beam[u])*(w.see[u]*Bins/4.);}      // a sun's whole light, given to one bin of 4 pi / Bins
                e=e+t*v;}}
        return all>1e-4?e*(1/all):P{0,0,0};
    }
    P lit(P p,const Near& h,P d,const World& w,bool mirror,double most=1)const{
        const P m=h.s.flat;P n=h.s.normal.dot(d)<0?h.s.normal:h.s.flat;p=p+m*.003;
        // Grain finer than the pixel must not throw single sparks: its slopes go into the roughness instead, and the normal calms down.
        const double calm=std::clamp(h.foot/.005,0.,1.);{const P soft=(n*(1-.75*calm)+m*(.75*calm)).unit();if(soft.dot(d)<0)n=soft;}
        // Light from close by is held back: eight short looks.
        double open=0;{civ::Forest::Nearby close_;f.gather(part,p,m,.7,close_);const P u=m.cross(std::abs(m.y)<.9?P{0,1,0}:P{1,0,0}).unit(),v=m.cross(u);const int looks=mirror||spare<=0?8:4;for(int q_=0;q_<looks;++q_){const int k=looks==8?q_:q_/2*4+(q_&1);const double a=M_PI*(k*.25+(k&1?.12:0)),z=k&1?.80:.42,l=std::sqrt(1-z*z);civ::Found g;g.t=.7;const P q=(u*(l*std::cos(a))+v*(l*std::sin(a))+m*z).unit();open+=f.nearest(close_,q,1e-3,g)?.25+.75*g.t/.7:1;}open/=looks;}
        unsigned char known[256]={};const P soft_=stored(p,n,w)*open;P e=soft_+lamps(p,n,known,soft_.y,most,&m,h.foot);      // known: 1 this lamp is seen from here, 2 it is not
        P gloss{0,0,0};const double a1=sq_(std::clamp(h.s.rough,.12,1.));const P f0=P{.04,.04,.04}*(1-h.s.metal)+h.s.colour*h.s.metal;
        const auto shine=[&](P to,P light,double wide){const P half=(to-d).unit();const double w=std::min(1.,a1+wide*.5+.22*calm),a2=w*w,share=sq_(a1/w),c=std::max(0.,n.dot(half)),g=c*c*(a2-1)+1;gloss=gloss+times(f0,light)*std::min(12.,a2/(g*g)*.3*share);};      // wide: the light's own radius over its distance
        for(int k=0;k<2;++k){const double c=n.dot(w.to[k]);if(c>0&&w.see[k]>0&&w.beam[k].x+w.beam[k].y>1e-5&&m.dot(w.to[k])>0&&!blocked(p,w.to[k],150,h.foot)){const P b=w.beam[k]*(c*w.see[k]*pane(-w.to[k].dot(P{p.x,0,p.z}.unit())));e=e+b;shine(w.to[k],b,.005);}}
        if(h.s.rough<.6)for(size_t i=0;i<lamp.size();++i){const auto& l=lamp[i];const P g=l.at-p;const double r=g.size(),c=n.dot(g)/r;if(!(c>0)||l.flux*c/(4*M_PI*r*r*250)<=.02)continue;const double q=l.flux*l.seen(g*-1.)/(4*M_PI*r*r*250);if(q*c>.02&&(i<256&&known[i]?known[i]==1:r<l.skip()||!blocked(p,g*(1/r),r-l.skip(),h.foot)))shine(g*(1/r),l.tint*(q*c),l.r/r);}
        const double nv=std::max(.02,-n.dot(d)),f5=std::pow(1-nv,5.);const P fr=f0+(P{1,1,1}-f0)*(f5*(1-h.s.rough));
        P back=soft_;
        if(mirror&&std::max({fr.x,fr.y,fr.z})*(1-h.s.rough)>.02){const P q=(d-n*(2*n.dot(d))).unit();if(q.dot(m)>0){Near g;P seen=nearest(p,q,200,.01+h.s.rough*.3,g)?lit(p+q*g.t,g,q,w,false,std::max({fr.x,fr.y,fr.z})*(1-h.s.rough)):w.bin[bin(q)];const double most_=std::max({seen.x,seen.y,seen.z});if(most_>1.2)seen=seen*(1.2/most_);back=seen*(1-h.s.rough)+back*h.s.rough;}}
        return times(h.s.colour*(1-h.s.metal),e)+gloss+times(fr,back)+h.glow;
    }
    static double sq_(double v){return v*v;}
    static double pane(double c){c=std::clamp(std::abs(c),.02,1.);return .97*(1-mirrored(c));}
    // Panorama windows are coated, as a ship's bridge has them: straight on they throw back 1.5 % and not the 8 % of plain panes, so by night one sees the world and not the room.
    static double mirrored(double c){return .015+.985*std::pow(1-c,5.);}       // light let through two faces of the glass
    // What the eye sees along d: colour of the car, and the share of what lies outside that comes through. t: distance to a solid part, 0 for glass.
    P look(P o,P d,double pixel,const World& w,double& through,double& t,int known=-1,const Near* ahead=nullptr)const{
        Near h;if(known>0)h=*ahead;if(known<0?nearest(o,d,1e4,pixel,h):known>0){through=0;t=h.t;return lit(o+d*h.t,h,d,w,true);}
        const double A=d.x*d.x+d.z*d.z,B=o.x*d.x+o.z*d.z,C=o.x*o.x+o.z*o.z-rec.glass*rec.glass;through=1;t=0;if(A<1e-9||C>0)return {0,0,0};
        const double l=(-B+std::sqrt(B*B-A*C))/A;const P p=o+d*l,n=P{-p.x,0,-p.z}.unit();if(p.y<0||p.y>rec.high)return {0,0,0};
        const double c=std::max(.02,-n.dot(d));through=pane(c);const double back=mirrored(c);
        Near g;const P q=d-n*(2*n.dot(d));return (nearest(p+n*.002,q,200,.003,g)?lit(p+q*g.t,g,q,w,false,back):w.bin[bin(q)])*back;
    }
};
}
}
