#pragma once
// What is behind a pane: a real room of exact solids, seen by going on with the ray, lit by lamps that stand in it and by the day that
// comes in through its windows. The house's wall stays closed behind the glass, so shadows, cores and bounds never change.
//   Inside r=rooms.look(h,px,hour,sun);   h: hit on a pane (steps.hpp Found), px: pixel on it in metres, hour: local time 0..24,
//                                         sun: directions to the two stars in the chart h.ax belongs to
//   light leaving the glass towards the eye = (1-F)*(r.glow + r.day*Esky + r.sun[k]*Ek*visible_k) + F*reflection     (F: Fresnel of the glass)
//   glow in cd/m2; Esky: light of the sky on the pane, Ek: light of star k on a surface facing it, both in lux.
// Method of the old cities' habitat-roomlight (stored bounce light, day and lamps apart); new: lamps cast their light and shadows at the
// point itself, rounds are exact, a flat spans several windows, the sun falls in, and far away is the mean of the same rooms.
#include "sure.hpp"
#include "steps.hpp"
#include <array>
#include <cstdlib>
#include <map>
#include <memory>
#include <mutex>
#include <tuple>
#include <functional>
#include <atomic>
#include <thread>
#include <exception>
// PERI_CIV_PRIME_ROOM: Codex, rooms-workers.patch
namespace civ {
struct Inside {bool glass=false;P glow,day,sun[2],at[2];};      // at[k]: where on the pane star k comes in (part's own frame, like Found::local): test visible_k THERE, not where the eye looks through
//      // glass false: a bar between two panes, use the surface of the frame instead
struct Rooms {
    enum Use {Living,Sleep,Kitchen,Craft,Tea,Study,Cabin,Uses};
    static constexpr double bay=3.4,high=2.85,pi=3.14159265358979;static constexpr int S=11;           // S: directions stored across and up for the mean
    struct Lamp {P at;double r,flux;P tint;int group;double rimY=0,rimR=0;};                                             // flux in lumen; group 0: main light, 1: small one
    // A figure in its own axes: soles at the origin, y up, +z is where it looks; metres. The engine hands in the maker (civ-city.cpp), this file knows no people.
    struct Guest {virtual ~Guest()=default;virtual bool trace(P o,P d,double far,double pixel,double& t,P& flat,P& n,P& colour)const=0;virtual bool blocks(P o,P d,double far)const=0;};
    using Who=std::shared_ptr<const Guest>(*)(int kind,unsigned seed,double time);static Who& who(){static Who w=nullptr;return w;}      // kind 0: keeper, place = middle of the counter; 1: at a table; 2: at the bench
    static bool folk(){static const bool on=[]{const char* q=std::getenv("PERI_CIV_SHOPFOLK");return q&&*q=='1';}();return on&&shopLight();}
    struct Seat {P at,look;int kind;};
    // The people of one flat at one time. Made only when a ray comes near one; kept for all threads, and each thread remembers the last ones.
    struct Party {const std::vector<Seat>* seat=nullptr;unsigned flat=0;double time=0,kx=1,ky=1;unsigned here=0;
        std::shared_ptr<const Guest> get(int i)const{
            struct Known {unsigned flat=0;int seat=-1;double time=0;std::shared_ptr<const Guest> g;};static thread_local std::unique_ptr<std::array<Known,64>> mine;if(!mine)mine=std::make_unique<std::array<Known,64>>();
            Known& k=(*mine)[(flat*7u+unsigned(i))&63u];if(k.seat==i&&k.flat==flat&&k.time==time)return k.g;
            using Key=std::tuple<double,unsigned,int>;static std::mutex gate;static std::map<Key,std::shared_ptr<const Guest>> all;const Key key{time,flat,i};std::shared_ptr<const Guest> g;
            {std::lock_guard<std::mutex> hold(gate);const auto f=all.find(key);if(f!=all.end())g=f->second;}
            if(!g){g=who()((*seat)[size_t(i)].kind,(flat^unsigned(i+1)*0x9e3779b1u)%1000003u,time);std::lock_guard<std::mutex> hold(gate);if(all.size()>=256)all.clear();g=all.emplace(key,g).first->second;}      // two threads may make the same one: they are equal
            k={flat,i,time,g};return g;}
        // The ray in the figure's axes, its unit length there, and whether it comes near at all.
        bool turn(int i,P o,P d,double far,P& O,P& D,double& l)const{const Seat& q=(*seat)[size_t(i)];const P e{(o.x-q.at.x)/kx,o.y/ky,o.z-q.at.z},w{d.x/kx,d.y/ky,d.z};l=w.size();const auto in=[&](P v){return P{v.x*q.look.z-v.z*q.look.x,v.y,v.x*q.look.x+v.z*q.look.z};};O=in(e);D=in(w)*(1/l);
            double from=0,to=far*l;const double lo[3]={-.95,-.05,-1.25},hi[3]={.95,2.1,1.25},p[3]={O.x,O.y,O.z},v[3]={D.x,D.y,D.z};for(int k=0;k<3;++k){if(std::abs(v[k])<1e-12){if(p[k]<lo[k]||p[k]>hi[k])return false;continue;}double x=(lo[k]-p[k])/v[k],y=(hi[k]-p[k])/v[k];if(x>y)std::swap(x,y);from=std::max(from,x);to=std::min(to,y);}return from<to;}
        P back(int i,P n)const{const P f=(*seat)[size_t(i)].look;const P r{n.x*f.z+n.z*f.x,n.y,-n.x*f.x+n.z*f.z};return P{r.x/kx,r.y/ky,r.z}.unit();}
        bool blocks(P o,P d,double far)const{if(!here)return false;for(int i=0;i<int(seat->size());++i)if(here>>i&1){P O,D;double l;if(!turn(i,o,d,far,O,D,l))continue;const auto g=get(i);if(g&&g->blocks(O,D,far*l))return true;}return false;}
        bool trace(P o,P d,double px,double& t,P& flat_,P& n,P& colour)const{bool any=false;if(here)for(int i=0;i<int(seat->size());++i)if(here>>i&1){P O,D;double l;if(!turn(i,o,d,t,O,D,l))continue;const auto g=get(i);double far=t*l;P f,m,c;if(g&&g->trace(O,D,far,px*.6,far,f,m,c)){t=far/l;flat_=back(i,f);n=back(i,m);colour=c;any=true;}}return any;}};
    struct Room {std::vector<Seat> seat;int part=0,n=1,nx=0,ny=4,nz=4,hours=-1;double w=bay,d=4.2,h=high;bool own=false;std::vector<Lamp> lamp;std::vector<char> free;
        std::vector<P> e;                                                                         // light on a surface facing one of 6 ways, per cell: groups 0, 1, then day through bay 0..2
        std::vector<P> mean,front;};                                                                // the same sources: mean seen through a window of bay b; light on a curtain there
    Forest f;std::vector<Room> room;static const Weather& clean(){static const Weather w{.12,.02,.2,.05,{.43,.335,.235}};return w;}
    static P times(P a,P b){return {a.x*b.x,a.y*b.y,a.z*b.z};}
    static double rnd(unsigned a,int b){return skin::rnd(int(a),b,77);}
    // PERI_CIV_SHOPLIGHT=1: LOOKS versions of tea room and workshop, after all other rooms; the flat chooses.
    static bool shopLight(){static const bool on=[]{const char* q=std::getenv("PERI_CIV_SHOPLIGHT");return q&&*q=='1';}();return on;}
    static constexpr int LOOKS=5;size_t looks=0;      // looks: where they begin, 0: none
    struct Look {int upper,lower;double dado;P main,small;double flux;int shade,floor,seat[2];};      // paint above and below, height of the lower part (0: none), colour of the lamps, lumens against the usual, shades, floor, seats
    static const Look& lookOf(int k){static const Look all[LOOKS]={{White,Dark,1.05,{1.,.76,.50},{1.,.70,.42},1.,Olive,Bark,{Olive,Dark}},{White,Olive,1.3,{1.,.80,.60},{1.,.70,.42},1.35,Hull,Timber,{Saffron,Olive}},{Bone,Indigo,1.15,{1.,.73,.46},{1.,.62,.32},.75,Bronze,Slab,{Indigo,Timber}},{White,White,0,{1.,.88,.75},{1.,.76,.50},1.6,Hull,Ceramic,{Dark,Dark}},{Timber,Timber,0,{1.,.66,.36},{1.,.62,.32},.85,Dark,Slab,{Olive,Indigo}}};return all[k];}
    const Room& of(int use,int n,unsigned flat)const{if(looks&&(use==Tea||use==Craft))return room[looks+size_t(((use==Tea?0:LOOKS)+int(rnd(flat,41)*(LOOKS-.001)))*3+std::clamp(n,1,3)-1)];return of(use,n);}
    const Room& of(int use,int n)const{      // an unknown use is a living room
        if(use<0||size_t(use*3)>=room.size())use=Living;return room[size_t(use*3+std::clamp(n,1,3)-1)];}
    size_t bytes()const{size_t b=0;for(const Room& r:room)b+=(r.e.size()+r.mean.size()+r.front.size())*sizeof(P)+r.free.size();return b;}

    // ---- the rooms: x across, y up, z = 0 the window wall, z = d the back
    // Kinds of rooms made elsewhere: uses Uses, Uses+1, ... in the order given. fill places things and lamps; floor, walls and back door are made here.
    enum Hours {Always,Home,Work};
    struct Tools {Build& b;double high;std::function<void(double,double,double,double,double,double,int,double)> block;std::function<void(double,double,double,double,double,double,int)> pillow;std::function<void(P,double,double,P,int)> lamp;
        std::function<void(double,double,double,double,P,int)> pendant;std::function<void(double,double,double,double,int)> table;std::function<void(double,double,double,double,double)> strip;std::function<void(double,double,double,double,double,int)> shelf;
        std::function<void(double,double,double,int)> chair;std::function<void(double,double)> plant;std::function<void(double,double,double,int)> cup;std::function<void(double,double,double,double,int)> picture;
        void put(double x0,double x1,double y0,double y1,double z0,double z1,int m,double k=.02)const{block(x0,x1,y0,y1,z0,z1,m,k);}};
    struct Kind {double deep=4.2,high=2.85;void (*fill)(Tools&,Dice&,int n,double w,double D)=nullptr;int hours=Home;};      // metres; rooms over 3.4 m keep their true height behind a pane
    std::vector<Kind> kinds;
    explicit Rooms(uint64_t seed=5,std::vector<Kind> more={}):kinds(std::move(more)){Dice d(seed);const int all=Uses+int(kinds.size());room.resize(size_t(all*3));for(int u=0;u<all;++u)for(int n=1;n<=3;++n)furnish(room[size_t(u*3+n-1)],d,u,n);if(shopLight()){looks=room.size();room.resize(looks+size_t(2*LOOKS*3));Dice own(seed^0x5F0Bull);for(int q=0;q<2*LOOKS;++q)for(int n=1;n<=3;++n)furnish(room[looks+size_t(q*3+n-1)],own,q<LOOKS?int(Tea):int(Craft),n,&lookOf(q%LOOKS));}bake();}
    void furnish(Room& r,Dice& d,int use,int n,const Look* look=nullptr){
        Build b;r.n=n;r.w=bay*n;r.d=use==Cabin?2.4:use==Craft||use==Tea?5.2:4.2;const Kind* kind=use>=Uses?&kinds[size_t(use-Uses)]:nullptr;if(kind){r.d=kind->deep;r.h=kind->high;r.hours=kind->hours;r.own=r.h>3.4;}const double w=r.w,D=r.d,high=r.h;
        const auto put=[&](double x0,double x1,double y0,double y1,double z0,double z1,int m,double k=.02){k=std::min({k,(x1-x0)*.4,(z1-z0)*.4});b.loft(y0,y1,{(x0+x1)/2,(z0+z1)/2,(x1-x0)/2,(z1-z0)/2,k},{(x0+x1)/2,(z0+z1)/2,(x1-x0)/2,(z1-z0)/2,k},m);};
        const auto pillow=[&](double x,double y,double z,double hx,double hy,double hz,int m){b.put(Oval,{x,y,z},{hx,hy,hz},m);};
        const auto lamp=[&](P at,double radius,double flux,P tint,int g){b.put(Oval,at,{radius,radius,radius},civ::Lamp);r.lamp.push_back({at,radius,flux,tint,g});};
        const P warm=look?look->main:P{1.,.66,.36},soft_=look?look->small:P{1.,.76,.50},cool=look?look->main:P{.93,.97,1.};const double more=look?look->flux:1;
        const auto pendant=[&](double x,double z,double y,double flux,P tint,int m){b.rod({x,high,z},{x,y+.16,z},.006,Dark);if(look)b.dome(x,z,y-.14,y+.16,.2,.30,.008,look->shade);else b.dome(x,z,y-.03,y+.16,.2,.19,.008,m);b.drum(x,z,high-.03,high,.05,.05,Dark);lamp({x,y,z},.055,flux*more,tint,0);if(look){r.lamp.back().rimY=y-.14;r.lamp.back().rimR=.192;}};
        const auto table=[&](double x,double z,double y,double flux,int m){b.drum(x,z,y,y+.02,.08,.08,m);b.rod({x,y,z},{x,y+.3,z},.012,m);b.dome(x,z,y+.31,y+.42,.12,.11,.006,Bronze);lamp({x,y+.32,z},.04,flux,warm,1);};
        const auto strip=[&](double x0,double x1,double y,double z,double flux){put(x0,x1,y+.045,y+.1,z-.06,z+.06,Hull,.01);for(double e:{x0+.03,x1-.03})b.rod({e,y+.1,z},{e,high,z},.005,Dark);const int k=std::max(2,int((x1-x0)/.45));if(look)for(int e:{-1,1})b.box(x0,x1,y-.05,y+.1,z+e*.13-.006,z+e*.13+.006,Hull);if(look)b.box(x0,x1,y+.1,y+.11,z-.136,z+.136,Hull);for(int i=0;i<k;++i)lamp({x0+(x1-x0)*(i+.5)/k,y+.02,z},.03,flux*more/k,cool,0);};
        const auto shelf=[&](double x0,double x1,double y,double z0,double z1,int what){put(x0,x1,y,y+.035,z0,z1,Timber,.005);for(double x=x0+.05;x<x1-.08;){const double t=what?d.of(.08,.2):d.of(.018,.055),h=what?d.of(.08,.26):d.of(.17,.29);if(d.odds(.84)){if(what)b.drum(x+t/2,(z0+z1)/2,y+.035,y+.035+h,t*.46,t*.46,d.odds(.4)?Copper:d.odds(.5)?Bone:Clay);else b.box(x,x+t*.93,y+.035,y+.035+h,z0+.04,z1-.03,d.odds(.3)?Indigo:d.odds(.4)?Saffron:d.odds(.5)?Olive:Bone);}x+=t+(what?.03:.002);}};
        const auto chair=[&](double x,double z,double back,int m){for(int e:{-1,1})for(int k:{-1,1})b.rod({x+.18*e,0,z+.18*k},{x+.17*e,.43,z+.17*k},.014,Dark);put(x-.21,x+.21,.43,.47,z-.21,z+.21,m,.05);const double c=sure::cos(back),s=sure::sin(back);for(int e:{-1,1})b.rod({x+.2*s+.17*e*c,.45,z+.2*c-.17*e*s},{x+.24*s+.17*e*c,.86,z+.24*c-.17*e*s},.013,Dark);b.rod({x+.24*s+.18*c,.78,z+.24*c-.18*s},{x+.24*s-.18*c,.78,z+.24*c+.18*s},.045,m);};
        const auto plant=[&](double x,double z){b.loft(0,.34,{x,z,.13,.13,.05},{x,z,.18,.18,.07},Clay);b.drum(x,z,.31,.32,.15,.15,Bark);};     // the pot; what grows in it is nature's
        const auto cup=[&](double x,double y,double z,int m){b.drum(x,z,y,y+.08,.036,.036,m);};
        const auto picture=[&](double x,double y,double hx,double hy,int m){put(x-hx,x+hx,y-hy,y+hy,D-.035,D,Timber,.004);b.box(x-hx+.03,x+hx-.03,y-hy+.03,y+hy-.03,D-.04,D-.03,m);};
        // Shell. Floors and walls differ by use; back door in one end, skirting, a beam.
        const int wall=use==Craft?Tuff:use==Cabin?Hull:use==Kitchen?Bone:Plaster,floor=use==Craft||(kind&&kind->hours!=Home)?Slab:use==Kitchen?Ceramic:Timber;
        b.box(-.1,w+.1,-.1,0,0,D+.1,look?look->floor:floor);if(look){const double h=look->dado;const int up=look->upper,low=look->lower;b.box(-.1,w+.1,high,high+.1,0,D+.1,White);b.box(-.1,0,h,high,0,D+.1,up);b.box(w,w+.1,h,high,0,D+.1,up);b.box(-.1,w+.1,h,high,D,D+.1,up);
            if(h>0){b.box(-.1,0,0,h,0,D+.1,low);b.box(w,w+.1,0,h,0,D+.1,low);b.box(-.1,w+.1,0,h,D,D+.1,low);b.box(0,.022,h-.03,h+.03,0,D,Dark);b.box(w-.022,w,h-.03,h+.03,0,D,Dark);b.box(0,w-1.13,h-.03,h+.03,D-.022,D,Dark);}}
        else{b.box(-.1,w+.1,high,high+.1,0,D+.1,use==Craft?Dark:Plaster);b.box(-.1,0,0,high,0,D+.1,wall);b.box(w,w+.1,0,high,0,D+.1,wall);b.box(-.1,w+.1,0,high,D,D+.1,wall);}
        if(use!=Cabin){const double x=w-.62;put(x-.5,x+.5,0,2.14,D-.06,D,Dark,.01);put(x-.43,x+.43,0,2.07,D-.09,D-.05,Timber,.01);b.put(Oval,{x-.35,1.02,D-.14},{.028,.028,.028},Bronze);b.box(0,w-1.13,0,.09,D-.02,D,Dark);}
        b.box(0,.02,0,.09,0,D,Dark);b.box(w-.02,w,0,.09,0,D,Dark);
        if(use==Living)for(int i=0;i<n;++i){const double x=bay*i;
            if(i%2==0){put(x+.3,x+2.3,.08,.40,2.75,3.6,Indigo,.08);put(x+.3,x+2.3,.36,.82,3.42,3.68,Indigo,.08);for(int k:{0,1})put(x+.3+1.8*k,x+.5+1.8*k,.1,.58,2.75,3.62,Indigo,.07);for(int k=0;k<2;++k)pillow(x+.85+.9*k,.45,3.05,.44,.09,.38,Wool);pillow(x+.62,.62,3.32,.2,.2,.09,Saffron);
                b.drum(x+1.3,1.75,.36,.40,.42,.42,Timber);b.drum(x+1.3,1.75,0,.36,.035,.035,Dark);cup(x+1.15,.4,1.7,Clay);cup(x+1.42,.4,1.86,Bone);b.drum(x+1.3,2.1,0,.012,1.1,.95,Olive);pendant(x+1.35,1.95,1.95,900,warm,Copper);picture(x+1.2,1.65,.42,.3,Indigo);table(x+2.55,3.5,.5,260,Bronze);b.drum(x+2.55,3.5,0,.5,.17,.17,Timber);if(n==1)plant(x+.35,.7);}
            else{for(int j=0;j<4;++j)shelf(x+.15,x+1.9,.45+.48*j,D-.32,D-.02,0);put(x+.1,x+.15,0,2.4,D-.33,D-.01,Timber,.01);put(x+1.9,x+1.95,0,2.4,D-.33,D-.01,Timber,.01);b.drum(x+1.2,1.6,.70,.74,.55,.55,Timber);b.drum(x+1.2,1.6,0,.7,.05,.05,Dark);b.drum(x+1.2,1.6,0,.03,.3,.3,Dark);chair(x+.45,1.6,-1.57,Olive);chair(x+1.95,1.7,1.57,Olive);chair(x+1.2,2.4,0,Saffron);cup(x+1.,.74,1.5,Bone);b.drum(x+1.35,1.65,.74,.80,.13,.13,Copper);pendant(x+1.2,1.6,1.75,800,warm,Rust);plant(x+2.6,.6);}}
        if(use==Sleep)for(int i=0;i<n;++i){const double x=bay*i;
            if(i%2==0){put(x+.25,x+1.75,0,.3,1.9,3.95,Timber,.03);put(x+.28,x+1.72,.3,.5,1.92,3.9,Bone,.07);pillow(x+.65,.56,3.6,.32,.1,.2,Wool);pillow(x+1.35,.56,3.6,.32,.1,.2,Wool);put(x+.24,x+1.76,.38,.56,1.85,3.15,Clay,.08);put(x+.2,x+1.8,.3,1.05,3.98,4.08,Timber,.02);put(x+1.85,x+2.25,0,.45,3.6,4.,Timber,.02);table(x+2.05,3.8,.45,300,Dark);pendant(x+1.6,1.9,2.2,600,soft_,Bone);b.drum(x+1.,1.35,0,.012,.8,.5,Saffron);picture(x+1.,1.7,.5,.24,Saffron);}
            else{put(x+.15,x+1.75,0,2.25,3.55,4.18,Timber,.02);b.box(x+.945,x+.955,.08,2.2,3.53,3.56,Dark);for(int e:{-1,1})b.rod({x+.95+.07*e,1.,3.53},{x+.95+.07*e,1.25,3.53},.009,Bronze);put(x+.2,x+1.3,.7,.74,.5,1.05,Timber,.02);for(double q:{.27,1.23})b.box(x+q-.02,x+q+.02,0,.7,.55,1.,Dark);chair(x+.75,1.4,0,Indigo);table(x+.4,.75,.74,280,Copper);plant(x+2.4,.6);pendant(x+1.6,2.,2.2,500,soft_,Clay);}}
        if(use==Kitchen)for(int i=0;i<n;++i){const double x=bay*i;
            put(x+.05,x+2.25,.08,.86,D-.62,D-.02,Olive,.01);put(x+.03,x+2.27,.86,.90,D-.65,D,Granite,.01);for(int k=0;k<4;++k){b.box(x+.05+.55*k-.003,x+.05+.55*k+.003,.1,.85,D-.625,D-.61,Dark);b.rod({x+.2+.55*k,.78,D-.645},{x+.42+.55*k,.78,D-.645},.008,Bronze);}shelf(x+.1,x+2.1,1.42,D-.28,D,1);shelf(x+.1,x+2.1,1.86,D-.28,D,1);
            b.drum(x+.55,D-.33,.90,1.08,.12,.12,Copper);b.rod({x+.67,1.03,D-.33},{x+.85,1.05,D-.33},.011,Dark);b.drum(x+1.3,D-.33,.895,.905,.2,.17,Dark);b.rod({x+1.3,.9,D-.12},{x+1.3,1.2,D-.12},.013,Bronze);b.rod({x+1.3,1.2,D-.12},{x+1.3,1.18,D-.32},.012,Bronze);for(int k=0;k<4;++k)b.rod({x+1.7+.12*k,1.34,D-.03},{x+1.7+.12*k,1.08+.03*(k%3),D-.03},.012,k%2?Dark:Bronze);
            put(x+.6,x+2.2,.72,.76,1.1,1.95,Timber,.05);for(double q:{.72,2.08})for(double z:{1.2,1.85})b.rod({x+q,0,z},{x+q,.72,z},.025,Timber);chair(x+.95,.75,3.14,Clay);chair(x+1.8,.8,3.14,Clay);chair(x+1.35,2.3,0,Clay);b.drum(x+1.3,1.5,.76,.84,.15,.15,Bone);for(int k=0;k<5;++k)pillow(x+1.3+.07*sure::cos(k*1.26),.86,1.5+.07*sure::sin(k*1.26),.036,.036,.036,k%2?Saffron:Clay);cup(x+.9,.76,1.3,Bone);pendant(x+1.4,1.5,1.62,1000,warm,Copper);
            lamp({x+1.1,1.39,D-.18},.02,180,soft_,1);put(x+.9,x+1.3,1.4,1.42,D-.23,D-.13,Dark,.004);}
        if(use==Craft)for(int i=0;i<n;++i){const double x=bay*i;
            put(x+.3,x+2.5,.84,.92,2.,2.8,Timber,.02);for(double q:{.4,2.4})for(double z:{2.1,2.7})put(x+q-.05,x+q+.05,0,.84,z-.05,z+.05,Dark,.01);put(x+.5,x+.75,.92,1.08,2.2,2.55,Rust,.02);b.rod({x+.62,1.02,2.1},{x+.62,1.02,2.65},.03,Dark);b.drum(x+1.4,2.4,.92,1.1,.09,.09,Copper);for(int k=0;k<5;++k)b.rod({x+1.7+.13*k,.94,2.2},{x+1.75+.13*k,.94,2.45},.012,k%2?Bronze:Dark);
            b.box(x+.2,x+2.4,1.1,2.3,D-.05,D,Timber);for(int k=0;k<9;++k)b.rod({x+.35+.23*k,2.15-.07*(k%3),D-.08},{x+.35+.23*k,1.45+.1*(k%4),D-.08},.012+.008*(k%2),k%3?Dark:Bronze);put(x+.1,x+1.7,0,.8,D-.6,D-.08,Plate,.02);for(int k=0;k<3;++k)b.rod({x+.2+.5*k,.6,D-.62},{x+.45+.5*k,.6,D-.62},.01,Dark);b.drum(x+2.85,1.2,0,.9,.28,.28,Rust);for(int k=0;k<3;++k)put(x+2.6,x+3.15,.45*k,.45*k+.42,D-.75,D-.2,k%2?Timber:Coat,.02);if(look&&i==0)r.seat.push_back({{x+1.35,0,3.06},{0,0,-1},2});strip(x+.5,x+2.3,2.25,2.4,3600);lamp({x+2.1,1.5,2.35},.035,350,warm,1);b.rod({x+2.45,.92,2.7},{x+2.45,1.6,2.7},.012,Dark);b.rod({x+2.45,1.6,2.7},{x+2.1,1.62,2.35},.012,Dark);b.dome(x+2.1,2.35,1.48,1.6,.1,.12,.006,Bronze);}
        if(use==Tea)for(int i=0;i<n;++i){const double x=bay*i;
            if(look)for(int k=0;k<2;++k){const double q=x+.98+1.3*k,z=1.15+1.5*k;const unsigned own_=unsigned(look->flux*1000)*31u+unsigned(n*97+i*13+k*7);const int ware[2]={look->flux>1.2?Bone:White,look->flux<.9?Olive:Clay};b.drum(q,z,.70,.74,.42,.42,Timber);b.drum(q,z,.03,.70,.045,.045,Bronze);b.drum(q,z,0,.03,.24,.24,Dark);
                for(int j=0;j<3;++j){const double a=j*2.0944+.5+k+i,s=sure::sin(a),c=sure::cos(a);b.drum(q+.72*c,z+.72*s,.41,.45,.17,.17,look->seat[j%2]);b.drum(q+.72*c,z+.72*s,.02,.41,.03,.03,Dark);b.drum(q+.72*c,z+.72*s,0,.02,.15,.15,Dark);r.seat.push_back({{q+.72*c,0,z+.72*s},{-c,0,-s},1});if(rnd(own_,j)<.62){const double a_=a+.5*(rnd(own_,10+j)-.5)+.38,r_=.24+.06*rnd(own_,20+j),X=q+r_*sure::cos(a_),Z=z+r_*sure::sin(a_);const int m_=ware[int(rnd(own_,30+j)*1.999)];b.drum(X,Z,.74,.747,.062,.062,m_);const double w_=.030+.008*rnd(own_,40);b.loft(.747,.80+.03*rnd(own_,41),{X,Z,w_*.75,w_*.75,w_*.74},{X,Z,w_,w_,w_*.99},m_);}}
                {const int what=int(rnd(own_,50)*4.999),m_=ware[int(rnd(own_,51)*1.999)];const double X=q+.10*(rnd(own_,52)-.5),Z=z+.10*(rnd(own_,53)-.5),a_=6.2832*rnd(own_,54),c_=sure::cos(a_),s_=sure::sin(a_);const auto cone=[&](double y0,double y1,double r0,double r1,int m){b.loft(y0,y1,{X,Z,r0,r0,r0*.99},{X,Z,r1,r1,r1*.99},m);};
                if(what==0){cone(.74,.79,.055,.082,m_);cone(.79,.845,.082,.05,m_);cone(.845,.855,.052,.045,Dark);b.put(Oval,{X,.864,Z},{.011,.011,.011},Dark);b.rod({X+.07*c_,.785,Z+.07*s_},{X+.135*c_,.845,Z+.135*s_},.010,m_);b.rod({X-.07*c_,.835,Z-.07*s_},{X-.115*c_,.82,Z-.115*s_},.006,m_);b.rod({X-.115*c_,.82,Z-.115*s_},{X-.08*c_,.775,Z-.08*s_},.006,m_);}
                else if(what==1){cone(.74,.86,.038,.05,m_);cone(.86,.91,.05,.026,m_);cone(.91,.95,.026,.034,m_);}
                else if(what==2){b.drum(X,Z,.74,.752,.11,.11,m_);for(int g=0;g<3;++g)b.put(Oval,{X+.045*sure::cos(a_+2.1*g),.774,Z+.045*sure::sin(a_+2.1*g)},{.042,.024,.034},Timber);}
                else if(what==3){b.box(X-.12,X+.12,.74,.752,Z-.12,Z+.12,Bark);for(int g=0;g<9;++g){const double u=X-.09+.18*rnd(own_,60+g),v=Z-.09+.18*rnd(own_,70+g);b.drum(u,v,.752,.758,.009,.009,g%2?White:Dark);}}}
                pendant(q,z,1.75,620,warm,Copper);}
            else for(int k=0;k<2;++k){const double q=x+.95+1.3*k,z=1.3+1.7*k;b.drum(q,z,.38,.42,.42,.42,Timber);b.drum(q,z,0,.38,.06,.06,Bronze);for(int j=0;j<3;++j){const double a=j*2.1+k+i;b.drum(q+.68*sure::cos(a),z+.68*sure::sin(a),0,.3,.18,.18,j%2?Olive:Saffron);cup(q+.22*sure::cos(a),.42,z+.22*sure::sin(a),Clay);}b.put(Oval,{q,.5,z},{.09,.08,.09},Copper);pendant(q,z,1.7,420,warm,k?Clay:Copper);}
            const double ahead=look?.25:0,top=look?.96:1.02;put(x+.1,x+2.2,0,top,D-1.1-ahead,D-.65-ahead,Plate,.03);put(x+.05,x+2.25,top,top+.04,D-1.15-ahead,D-.6-ahead,Timber,.02);if(look)r.seat.push_back({{x+1.35,0,D-1.125},{0,0,-1},0});for(int k=0;k<3;++k)shelf(x+.1,x+2.1,1.3+.42*k,D-.3,D,1);b.drum(x+.6,D-.85-ahead,top+.04,top+.40,.15,.15,Copper);b.put(Oval,{x+.6,top+.40,D-.85-ahead},{.15,.07,.15},Copper);lamp({x+1.6,1.27,D-.2},.02,220,soft_,1);}
        if(use==Study)for(int i=0;i<n;++i){const double x=bay*i;
            for(int j=0;j<5;++j)shelf(x+.12,x+2.1,.2+.46*j,D-.32,D-.02,j==3);for(double q:{.1,2.12})put(x+q-.025,x+q+.025,0,2.5,D-.33,D-.01,Timber,.008);put(x+.5,x+2.3,.71,.75,1.4,2.2,Timber,.03);for(double q:{.6,2.2})put(x+q-.03,x+q+.03,0,.71,1.45,2.15,Dark,.01);chair(x+1.4,2.55,0,Olive);b.box(x+.8,x+1.1,.75,.756,1.6,1.82,Bone);b.box(x+1.2,x+1.48,.75,.79,1.55,1.75,Indigo);table(x+2.05,1.65,.75,420,Bronze);put(x+1.35,x+1.95,.92,1.28,1.93,1.96,Dark,.01);b.rod({x+1.65,.75,1.96},{x+1.65,.95,1.96},.015,Dark);strip(x+.7,x+2.1,2.35,1.9,2200);if(i%2)plant(x+2.9,.6);}
        if(use==Cabin)for(int i=0;i<n;++i){const double x=bay*i;                                   // a ship's cabin: bunk, folding table, lockers
            put(x+.1,x+2.,.35,.48,1.55,2.35,Bone,.05);put(x+.08,x+2.02,0,.35,1.5,2.38,Plate,.02);pillow(x+.35,.54,1.95,.18,.09,.3,Wool);put(x+.9,x+2.,.44,.53,1.52,2.36,Saffron,.05);put(x+.1,x+2.,1.75,2.3,1.95,2.38,Coat,.04);for(int k:{0,1})b.put(Oval,{x+.55+.95*k,1.82,1.93},{.05,.02,.02},Bronze);put(x+2.3,x+3.2,.72,.75,1.2,2.3,Plate,.03);b.rod({x+2.75,0,1.7},{x+2.75,.72,1.7},.03,Dark);cup(x+2.6,.75,1.5,Coat);b.drum(x+2.8,1.,0,.45,.17,.17,Dark);lamp({x+1.05,1.72,2.05},.02,160,warm,1);lamp({x+2.,2.74,1.2},.05,650,soft_,0);b.drum(x+2.,1.2,2.78,high,.12,.12,Bronze);}
        if(kind&&kind->fill){Tools t{b,high,put,pillow,lamp,pendant,table,strip,shelf,chair,plant,cup,picture};kind->fill(t,d,n,w,D);}
        r.part=f.add(b.take());
    }

    // ---- light in a room
    // Straight from the lamps of one group to a point, past whatever stands between.
    // How far the shadow ray to lamp l has to go, and in "open" how much of the lamp the rim of its shade leaves free.
    static double toLamp(const Lamp& l,P p,P e,double t,double& open){
        const double all=t-l.r-.012;open=1;if(l.rimR<=0||p.y>=l.rimY-1e-4)return all;const double k=(l.rimY-p.y)/e.y,x=p.x+e.x*k-l.at.x,z=p.z+e.z*k-l.at.z,wide=l.r*k*t/e.y,c=std::clamp((l.rimR-std::sqrt(x*x+z*z))/wide,-1.,1.),q=std::sqrt(1-c*c);
        open=.5+(c*q+sure::atan2(c,q))/pi;return k*t-.02;}
    P direct(const Room& r,P p,P n,int g,const Party* party=nullptr)const{P s;for(const Lamp& l:r.lamp)if(l.group==g){const P e=l.at-p;const double t=e.size(),c=n.dot(e)/t;if(c<=0)continue;Found h;double open;h.t=toLamp(l,p,e,t,open);if(open<=1e-4)continue;if(h.t>.01&&(f.trace(r.part,p,e*(1/t),.004,h,true)||(party&&party->blocks(p,e*(1/t),t-l.r-.012))))continue;s=s+l.tint*(l.flux/(4*pi)*c*open/std::max(t*t,.0025));}return s;}
    static int cellsOf(const Room& r){return r.nx*r.ny*r.nz;}
    P stored(const Room& r,int source,P p,P n)const{
        const double q[3]={std::clamp(p.x/r.w*r.nx-.5,0.,r.nx-1.),std::clamp(p.y/r.h*r.ny-.5,0.,r.ny-1.),std::clamp(p.z/r.d*r.nz-.5,0.,r.nz-1.)};const int i=std::min(int(q[0]),r.nx-2),j=std::min(int(q[1]),r.ny-2),k=std::min(int(q[2]),r.nz-2);const double a[3]={q[0]-i,q[1]-j,q[2]-k};P s;double all=0;const double m[3]={n.x,n.y,n.z};
        for(int c=0;c<8;++c){const int at=((k+(c>>2))*r.ny+j+(c>>1&1))*r.nx+i+(c&1);const double w=(c&1?a[0]:1-a[0])*(c&2?a[1]:1-a[1])*(c&4?a[2]:1-a[2])*(r.free[size_t(at)]?1:1e-4);all+=w;for(int x=0;x<3;++x)s=s+r.e[size_t((source*cellsOf(r)+at)*6+2*x+(m[x]>0))]*(w*m[x]*m[x]);}
        return s*(1/all);
    }
    // Share of the half space over p, n (cosine weighted) that a window in the wall z = 0 fills: middle x, y, half sizes hx, hy. Exact, cut at the horizon.
    static double opening(P p,P n,double x,double y,double hx,double hy){
        const P c[4]={P{x-hx,y-hy,0}-p,P{x+hx,y-hy,0}-p,P{x+hx,y+hy,0}-p,P{x-hx,y+hy,0}-p};P v[8];int m=0;for(int i=0;i<4;++i){const P a=c[i],b=c[(i+1)&3];const double s=a.dot(n),t=b.dot(n);if(s>0)v[m++]=a;if((s>0)!=(t>0))v[m++]=a+(b-a)*(s/(s-t));}
        if(m<3)return 0;double sum=0;for(int i=0;i<m;++i){const P a=v[i].unit(),b=v[(i+1)%m].unit(),k=a.cross(b);const double l=k.size();if(l>1e-12)sum+=sure::atan2(l,a.dot(b))*k.dot(n)/l;}return std::min(1.,std::abs(sum)/(2*pi));
    }
    struct Window {double x=0,y=0,hx=0,hy=0,open=1;int bay=0;};                  // the pane, in the room's metres; its flat's other bays have the same one
    P albedo(const Found& h,double px,unsigned id)const{return h.mat==civ::Lamp?P{.8,.76,.68}:surface(h.mat,h.local,h.ln.unit(),px,id,clean()).colour;}
    static constexpr double inner=.5;                                                               // paint on the inside of the window wall
    void bake(){
        for(Room& r:room){r.nx=3*r.n+1;r.ny=std::max(4,int(std::lround(r.h/.71)));r.nz=std::max(4,int(std::lround(r.d/1.05)));const int N=cellsOf(r),sources=2+r.n;r.free.assign(size_t(N),1);r.e.assign(size_t(N*6*sources),{});}
        auto one=[&](int q){Room& r=room[size_t(q)];const int N=cellsOf(r),sources=2+r.n;constexpr int R=32;struct Ray{P p,n,a;int bay;P lamp[2];};std::vector<Ray> ray(size_t(N*6*R));
            for(int c=0;c<N;++c){const P p{(c%r.nx+.5)*r.w/r.nx,(c/r.nx%r.ny+.5)*r.h/r.ny,(c/r.nx/r.ny+.5)*r.d/r.nz};bool in=false;for(const Solid& s:f.part[size_t(r.part)].solid)in|=within(s,p);r.free[size_t(c)]=!in;if(in)continue;
                for(int k=0;k<6;++k){P n;(k<2?n.x:k<4?n.y:n.z)=k&1?1:-1;const P u=(k<2?P{0,1,0}:P{1,0,0}),v=n.cross(u);for(int i=0;i<R;++i){const double s=(i+.5)/R,a=i*2.39996323+c*.7;const P d=n*std::sqrt(1-s)+u*(std::sqrt(s)*sure::cos(a))+v*(std::sqrt(s)*sure::sin(a));Ray& y=ray[size_t((c*6+k)*R+i)];Found h;h.t=99;
                    if(f.trace(r.part,p,d,1e-4,h)){y.bay=-1;y.p=h.local+h.ln.unit()*.004;y.n=h.ln.unit();y.a=albedo(h,.5,1);for(int g:{0,1})y.lamp[g]=direct(r,y.p,y.n,g);}
                    else{const double t=d.z<0?p.z/-d.z:0;y.p=p+d*t+P{0,0,.004};y.n={0,0,1};y.a={inner,inner,inner};y.bay=std::clamp(int(y.p.x/bay),0,r.n-1);for(int g:{0,1})y.lamp[g]=direct(r,y.p,y.n,g);}}}}
            for(int turn=0;turn<4;++turn){std::vector<P> e(r.e.size());for(int s=0;s<sources;++s)for(int c=0;c<N;++c)if(r.free[size_t(c)])for(int k=0;k<6;++k){P sum;for(int i=0;i<R;++i){const Ray& y=ray[size_t((c*6+k)*R+i)];P l=turn?stored(r,s,y.p,y.n):P{};if(s<2)l=l+y.lamp[s];l=times(l,y.a);if(s>=2&&y.bay==s-2)l=l+P{1,1,1};sum=sum+l;}e[size_t((s*N+c)*6+k)]=sum*(1./R);}r.e=std::move(e);}
            // Seen from outside: the mean over a window, for S x S directions, and the light a curtain gets.
            r.mean.assign(size_t(r.n*sources*S*S),{});r.front.assign(size_t(r.n*sources),{});constexpr int M=80;
            for(int w=0;w<r.n;++w){for(int s=0;s<sources;++s)r.front[size_t(w*sources+s)]=stored(r,s,{bay*(w+.5),1.6,.12},{0,0,1})+(s<2?direct(r,{bay*(w+.5),1.6,.12},{0,0,1},s):P{});
                for(int j=0;j<S;++j)for(int i=0;i<S;++i){for(int k=0;k<M;++k){
                    // Directions spread like the weights mean() reads them with, so that nothing between two stored directions is lost.
                    const auto tent=[](double x){x-=std::floor(x);return x<.5?std::sqrt(2*x)-1:1-std::sqrt(2-2*x);};const P d=P{slope(i)+.48*tent(k*.819172513+.5),slope(j)*.75+.36*tent(k*.671043607+.5),1}.unit();
                    const P o{bay*(w+.5)+.9*(std::fmod(k*.754877666+.5,1.)-.5),(r.own?r.h*.5:1.65)+(r.own?r.h*.7:1.3)*(std::fmod(k*.569840291+.5,1.)-.5),0};P out[5];Window win;win.bay=w;win.x=bay*(w+.5);win.y=r.own?r.h*.5:1.65;win.hx=.45;win.hy=r.own?r.h*.35:.65;win.open=4*win.hx*win.hy/(bay*r.h);seen(r,o,d,.05,1,out,nullptr,nullptr,nullptr,false,&win);for(int s=0;s<sources;++s){P& m=r.mean[size_t((w*sources+s)*S*S+j*S+i)];m=m+out[s]*(1./M);}}}}
        };
        // Each room updates only its own arrays.
        std::atomic<int> next{0};std::thread pool[5];std::exception_ptr failure[6];
        auto fill=[&](int worker){try{for(int q;(q=next.fetch_add(1,std::memory_order_relaxed))<int(room.size());)one(q);}catch(...){failure[worker]=std::current_exception();}};
        for(int i=1;i<6;++i)try{pool[i-1]=std::thread(fill,i);}catch(...){break;}
        fill(0);
        for(auto& thread:pool)if(thread.joinable())thread.join();
        for(const auto& ex:failure)if(ex)std::rethrow_exception(ex);
    }
    static double slope(int i){return (i-(S-1)/2)*.48;}
    // What a ray that enters at z = 0 sees: light towards the eye per source (lamp groups; day per bay, for a wholly open wall).
    bool seen(const Room& r,P o,P d,double px,unsigned id,P (&out)[5],P* at=nullptr,P* n=nullptr,P* a=nullptr,bool bodies=true,const Window* win=nullptr,const Party* party=nullptr)const{
        Found h;h.t=99;for(P& p:out)p={};if(!f.trace(r.part,o,d,1e-4,h))return false;P m=h.ln.unit(),p=h.local+m*.004,c=albedo(h,px,id);bool person=false;if(party){double far=h.t;P flat_,n_,c_;if(party->trace(o,d,px,far,flat_,n_,c_)){person=true;m=n_;p=o+d*far+flat_*.006;c=c_;}}if(at)*at=p;if(n)*n=m;if(a)*a=c;
        for(int s=0;s<2+r.n;++s){P e=stored(r,s,p,m);if(s<2)e=e+direct(r,p,m,s,party);
            else if(win){const double x=win->x+bay*(s-2-win->bay),in_=opening(p,m,x,win->y,win->hx,win->hy)/win->open,all=opening(p,m,bay*(s-2+.5),r.h*.5,bay*.5,r.h*.5);double see=1;if(in_>.02||all>.02){const P g=P{x,win->y,0}-p;const double l=g.size();Found b;b.t=l-.02;see=f.trace(r.part,p,g*(1/l),.004,b,true)?0:1;}
                const double more=see*(in_-all);e={std::max(0.,e.x+more),std::max(0.,e.y+more),std::max(0.,e.z+more)};}out[s]=times(e,c)*(1/pi);}
        if(bodies&&!person&&h.mat==civ::Lamp)for(const Lamp& l:r.lamp)if((l.at-h.local).size()<l.r*1.1){out[l.group]=l.tint*(l.flux/(4*pi*pi*l.r*l.r));break;}
        return true;
    }
    // Lamp bodies seen through a piece of the window (middle c, half sizes hx, hy, in the room's metres), by their area: small and very bright, so never by chance.
    template<class F> P bulbs(const Room& r,P c,double hx,double hy,P d,const double* share,const F& clear)const{      // clear(place on the pane): no curtain there
        P s;const P u=P{d.z,0,-d.x}.unit(),v=d.cross(u);for(const Lamp& l:r.lamp){if(share[l.group]<=0)continue;const P q=l.at-d*(l.at.z/d.z);const double e=l.r*std::sqrt(pi/d.z)/2;      // half side of a square as large as the body's image on the pane
            const auto part=[&](double o,double half){return std::max(0.,std::min(half,o+e)-std::max(-half,o-e))/(2*half);};const double x=part(q.x-c.x,hx),y=part(q.y-c.y,hy);if(x*y<=0||!clear(q))continue;
            double open=0;for(int k=0;k<4;++k){Found h;h.t=l.at.z/d.z-l.r-.02;const P from=l.at+u*((k&1?.5:-.5)*l.r)+v*((k&2?.5:-.5)*l.r)-d*(l.r+.01);if(h.t<=0||!f.trace(r.part,from,d*-1.,1e-4,h,true))open+=.25;}
            s=s+l.tint*(l.flux/(4*pi*pi*l.r*l.r)*x*y*open*share[l.group]);}
        return s;
    }
    P mean(const Room& r,int w,int s,P d)const{const double z=std::max(d.z,1e-3),u=std::clamp(d.x/z/.48+(S-1)/2,0.,S-1.001),v=std::clamp(d.y/z/.36+(S-1)/2,0.,S-1.001);const int i=int(u),j=int(v);const P* m=&r.mean[size_t((w*(2+r.n)+s)*S*S+j*S+i)];return (m[0]*(1-u+i)+m[1]*(u-i))*(1-v+j)+(m[S]*(1-u+i)+m[S+1]*(u-i))*(v-j);}

    // ---- who lives there
    // Share of each lamp group that is on. Every flat has its own hours; some stay dark, a few are up all night.
    static std::array<double,2> lamps(unsigned flat,int use,double hour,int hours=-1){
        if(hours==Always)return {1,1};if(hours==Work)use=Craft;
        const double a=rnd(flat,1),b=rnd(flat,2),c=rnd(flat,3);const auto on=[&](double from,double to){double t=hour-from;t-=24*std::floor(t/24);return t<to-from?1.:0.;};
        if(use==Craft||use==Study){const double main=c<.12?1:on(6.5+2*a,17+3.5*b);return {main,std::max(main*(a<.6),on(17+3.5*b,18.5+4*b)*(c<.5))};}
        if(use==Tea)return {on(15.5+2*a,22.5+3*b),on(9+2*a,23+3*b)};
        if(c<.2)return {0,c<.05?on(18,30):0};                                                        // nobody at home; some leave a small lamp on
        const double main=std::max(on(17+2.4*a,20.8+2.4*b),on(5.8+1.5*b,7.+1.6*a)*(a<.6)),late=on(19+2*b,22+3.6*a);return {use==Sleep?main*(b<.55):main,late*(a<.75)};
    }
    // Curtains of one window: covered from the left and right, from above (0..1).
    static std::array<double,3> cloth(unsigned pane,int use){const double r=rnd(pane,11),q=rnd(pane,12);if(use==Craft||use==Tea)return {0,0,r<.25?.2+.3*q:0};if(r<.24)return {0,0,0};if(r<.56)return {.1+.2*q,.12+.16*rnd(pane,13),0};if(r<.70)return {.3+.35*q,0,0};if(r<.84)return {0,0,.25+.5*q};if(r<.93)return {.5,.36+.1*q,0};return {.1,.42+.2*q,0};}

    // ---- one pane. Its solid may carry the address of its flat (glaze); a plain pane is its own room, a large one is divided by bars.
    static void glaze(Solid& s,int id,double x,double y,double wide,int use,int bays,double tall){const double k[8]={double(id),x,y,wide,double(use+1),double(bays),tall,0};std::copy(k,k+8,s.s);}
    Inside look(const Found& h,double px,double hour,const P* sun=nullptr,double time=-1)const{      // time: seconds of the picture, for the people; below 0: nobody

        Inside r;const Solid& q=*h.what;const P n=h.ln.unit();if(std::abs(n.y)>.7)return r;const P a=P{n.x,0,n.z}.unit().cross({0,1,0}),in=P{-n.x,0,-n.z}.unit(),rel=h.local-q.c;const auto half=[&](P e){return std::abs(q.u.dot(e))*q.h.x+std::abs(q.v.dot(e))*q.h.y+std::abs(q.w.dot(e))*q.h.z;};
        const bool front_=looks&&2*half(a)>2.1&&2*half({0,1,0})>1.95;double hw=half(a),hh=half({0,1,0}),x=rel.dot(a),y=rel.y;int id=0,use,bays;double wide,tall,cx,cy;
        if(q.s[3]>0){id=int(q.s[0]);cx=q.s[1];cy=q.s[2];wide=q.s[3];use=int(q.s[4])-1;bays=int(q.s[5]);tall=q.s[6];}
        else{                                                                                      // bars 5 cm wide where a pane would be too large to be one
            const int nx=std::max(1,int(std::ceil(2*hw/1.75))),ny=std::max(1,int(std::ceil(2*hh/3.3)));const double sx=2*hw/nx,sy=2*hh/ny;const int i=std::clamp(int((x+hw)/sx),0,nx-1),j=std::clamp(int((y+hh)/sy),0,ny-1);const double ox=x+hw-(i+.5)*sx,oy=y+hh-(j+.5)*sy;
            if((nx>1&&sx/2-std::abs(ox)<.025)||(ny>1&&sy/2-std::abs(oy)<.12))return r;const int per=nx>1?4:1,g=i/per,m=std::min(per,nx-g*per);wide=nx>1?m*sx:std::max(2.6,2*hw+1.4);bays=std::clamp(int(std::lround(wide/bay)),1,3);tall=ny>1||2*hh>2.3?sy:2.8;id=1+g+97*j;cx=nx>1?(i-g*per+.5)*sx:wide*.5;cy=ny>1||2*hh>2.3?tall/2:1.55;x=ox;y=oy;if(nx>1)hw=sx/2;if(ny>1)hh=sy/2;use=-1;}
        const unsigned flat=(h.owner^unsigned(id)*0x9e3779b1u)*2654435761u,pane=h.key*31u+unsigned(int(cx*16));if(use<0){use=int(rnd(flat,21)*(Uses-1.001));if(front_&&use!=Tea&&use!=Craft)use=rnd(flat,43)<.6?Tea:Craft;}
        const Room& m=of(use,bays,flat);const double kx=m.w/wide,ky=m.own?1:m.h/tall,mirror=rnd(flat,22)<.5?-1:1;auto on=lamps(flat,use,hour,m.hours);const bool shop=looks&&(use==Tea||use==Craft),trading=on[0]>0||(use==Tea&&on[1]>0);if(shop&&on[0]<=0&&(sun?sun[0].y<.05&&sun[1].y<.02:hour<7||hour>=17.5)){on[0]=.12+.14*rnd(flat,42);on[1]=std::max(on[1],.8);}      // closed and dark outside: the lamps turned down and the one at the back, so that a passer-by sees the shop and not a black mirror
        const double dim=shop?.6+.8*rnd(flat,23):.75+.5*rnd(flat,23),share[2]={on[0]*dim,on[1]*dim};
        const auto turn=[&](P e){return P{e.dot(a)*kx*mirror,e.y*ky,e.dot(in)};};P d=turn(h.ld);d=d*(1/std::max(1e-9,d.size()));if(d.z<.03)d=P{d.x,d.y,.03}.unit();const auto enter=[&](double u,double v){const double X=(cx+u)*kx;return P{std::clamp(mirror<0?m.w-X:X,.01,m.w-.01),std::clamp((cy+v)*ky,.01,m.h-.01),0};};
        const int w=std::clamp(int(enter(0,0).x/bay),0,m.n-1);const double open=std::min(1.,4*hw*hh/(wide/m.n*tall));const auto c=m.hours==Always||shop?std::array<double,3>{0,0,0}:cloth(pane,m.hours==Work?int(Craft):use);const double glass=.80;r.glass=true;
        const P dye[5]={{.62,.55,.43},{.52,.22,.12},{.55,.36,.13},{.20,.27,.33},{.40,.42,.30}};const P fabric=dye[int(rnd(flat,24)*4.999)];const double through=.22;const P tone=skin::mix({1,1,1},fabric*(1/.45),.12);
        // Near: four looks inside the pixel once it is wider than 2 cm. Far: the stored mean. Between them a slow change over the pane's own size.
        const double near_=skin::keep(2.6*std::min(2*hw,2*hh),px);const P frontLamp=m.front[size_t(w*(2+m.n))]*share[0]+m.front[size_t(w*(2+m.n)+1)]*share[1];const auto curtain=[&](double shade){r.glow=r.glow+times(frontLamp,fabric)*(through/pi*shade);r.day=r.day+fabric*(shade/pi);};
        const auto covered=[&](double u,double v){const double t=.11/d.z,s=(u+d.x*mirror/kx*t+hw)/(2*hw),z=(hh-v-d.y/ky*t)/(2*hh);return (c[0]>0&&s<c[0])||(c[1]>0&&1-s<c[1])||(c[2]>0&&z<c[2]);};const auto clear=[&](P q_){return !covered((mirror<0?m.w-q_.x:q_.x)/kx-cx,q_.y/ky-cy);};
        Window win;{const P c_=enter(0,0);win.x=c_.x;win.y=c_.y;win.hx=hw*kx;win.hy=hh*ky;win.bay=w;win.open=std::max(.01,open);}const Inside zero=r;Inside close=zero,far=zero;Party party;const Party* guests=nullptr;
        if(shop&&trading&&time>=0&&near_>0&&folk()&&who()&&!m.seat.empty()){party={&m.seat,flat,time,kx,ky,0};for(int i=0;i<int(m.seat.size())&&i<32;++i)if(m.seat[size_t(i)].kind!=1||rnd(flat,50+i)<.5)party.here|=1u<<i;for(int i=0;i<int(m.seat.size())&&i<32;++i)if(m.seat[size_t(i)].kind==0&&m.seat[size_t(i)].at.x>bay)party.here&=~(1u<<i);guests=&party;}      // one keeper, however wide the shop
        if(near_>0){if(px>.02){const double fx=std::min(px,2*hw),fy=std::min(px,2*hh);close.glow=times(bulbs(m,enter(std::clamp(x,-hw+fx/2,hw-fx/2),std::clamp(y,-hh+fy/2,hh-fy/2)),fx/2*kx,fy/2*ky,d,share,clear),tone);}
            const int side_=px<=.02?1:px>.45*2*std::min(hw,hh)?3:2,K=side_*side_;const double fx=std::min(px,2*hw),fy=std::min(px,2*hh),X_=std::clamp(x,-hw+fx/2,hw-fx/2),Y_=std::clamp(y,-hh+fy/2,hh-fy/2);for(int k=0;k<K;++k){const double u=K>1?X_+((k%side_+.5)/side_-.5)*fx:x,v=K>1?Y_+((k/side_+.5)/side_-.5)*fy:y;const P o=enter(u,v);
                // Cloth hangs 9 to 13 cm behind the glass, in folds.
                double t=.11/d.z;for(int i=0;i<2;++i)t=(.11+.02*sure::sin((u+d.x*mirror/kx*t)*42))/d.z;const double U=u+d.x*mirror/kx*t,V=v+d.y/ky*t,s=(U+hw)/(2*hw),z=(hh-V)/(2*hh);
                const bool side=(c[0]>0&&s<c[0])||(c[1]>0&&1-s<c[1]),top=c[2]>0&&z<c[2];if(side||top){const bool roll=!side;const double fold=roll?1-.25*skin::keep(.05,px)*(std::fmod(std::abs(V)*20,1.)<.12):1+.38*sure::cos(U*42)*skin::keep(.15,px);const Inside was=r;r=zero;curtain(fold/K);r.glow=r.glow+close.glow;r.day=r.day+close.day;for(int q_:{0,1})r.sun[q_]=close.sun[q_];if(sun)for(int q_:{0,1}){const double e=P{h.ax[0].dot(sun[q_]),h.ax[1].dot(sun[q_]),h.ax[2].dot(sun[q_])}.dot(n);if(e>0)r.sun[q_]=r.sun[q_]+fabric*(e*fold/pi/K);}for(int q_:{0,1})r.at[q_]=h.local;close=r;r=was;continue;}
                P e[5],p,nn,al;if(!seen(m,o,d,std::max(px,.002),flat,e,&p,&nn,&al,K==1,&win,guests))continue;P sum=e[0]*share[0]+e[1]*share[1];close.glow=close.glow+times(sum,tone)*(1./K);for(int i=0;i<m.n;++i)close.day=close.day+e[2+i]*(open/K);
                if(sun)for(int i:{0,1}){const P g=turn({h.ax[0].dot(sun[i]),h.ax[1].dot(sun[i]),h.ax[2].dot(sun[i])}).unit();if(g.z>=-.02||nn.dot(g)<=0)continue;const double l=p.z/-g.z;const P e_=p+g*l,mid=enter(0,0);const double step=m.w/m.n,off=e_.x-mid.x-step*std::round((e_.x-mid.x)/step);if(e_.x<0||e_.x>m.w||std::abs(off)>hw*kx||std::abs(e_.y-mid.y)>hh*ky)continue;Found b;b.t=l;if(f.trace(m.part,p,g,.004,b,true))continue;const double du=off/kx*mirror,dv=(e_.y-mid.y)/ky,s_=(du+hw)/(2*hw),z_=(hh-dv)/(2*hh);if((c[0]>0&&s_<c[0])||(c[1]>0&&1-s_<c[1])||(c[2]>0&&z_<c[2]))continue;
                    close.sun[i]=close.sun[i]+al*(nn.dot(g)/pi/K);close.at[i]=h.local+a*(du-x)+P{0,dv-y,0};}}}
        if(near_<1){const P mid_=enter(0,0),look_=d*(1/std::max(1e-3,d.z)),aim=P{look_.x+(mid_.x-bay*(w+.5))/(.7*m.d),look_.y+(mid_.y-(m.own?m.h*.5:1.65))/(.7*m.d),1};const auto seenFar=[&](int s_){return mean(m,w,s_,aim);};      // a pane beside the middle of its bay sees another part of the room
            const double cover=std::min(1.,c[0]+c[1]+c[2]);curtain(cover);far=r;r=zero;far.glow=far.glow+times(seenFar(0)*share[0]+seenFar(1)*share[1],tone)*(1-cover)+times(bulbs(m,enter(0,0),hw*kx,hh*ky,d,share,clear),tone);for(int i=0;i<m.n;++i)far.day=far.day+seenFar(2+i)*(open*(1-cover));}
        r=zero;r.glow=(close.glow*near_+far.glow*(1-near_))*glass;r.day=(close.day*near_+far.day*(1-near_))*glass;for(int i:{0,1}){r.sun[i]=close.sun[i]*(near_*glass);r.at[i]=close.at[i];}return r;
    }
};
}
