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
struct Inside {bool glass=false;P glow,day,sun[2],at[2];P back[2][3],mid[3],rise;int bays=0;};      // at[k]: where on the pane star k comes in (part's own frame, like Found::local): test visible_k THERE, not where the eye looks through
//      // glass false: a bar between two panes, use the surface of the frame instead
struct Rooms {      // put-roomrays.py
    enum Use {Living,Sleep,Kitchen,Craft,Tea,Study,Cabin,Uses};
    static constexpr double bay=3.4,high=2.85,pi=3.14159265358979;static constexpr int S=11;           // S: directions stored across and up for the mean
    struct Lamp {P at;double r,flux;P tint;int group;double rimY=0,rimR=0,opal=0,capY=0,capTop=0,capR=0;};                                             // flux in lumen; group 0: main light, 1: small one
    // A figure in its own axes: soles at the origin, y up, +z is where it looks; metres. The engine hands in the maker (civ-city.cpp), this file knows no people.
    struct Guest {virtual ~Guest()=default;virtual bool trace(P o,P d,double far,double pixel,double& t,P& flat,P& n,P& colour)const=0;virtual bool blocks(P o,P d,double far)const=0;};
    using Who=std::shared_ptr<const Guest>(*)(int kind,unsigned seed,double time);static Who& who(){static Who w=nullptr;return w;}      // kind 0: keeper, place = middle of the counter; 1: at a table; 2: at the bench
    static bool folk(){static const bool on=[]{const char* q=std::getenv("PERI_CIV_SHOPFOLK");return !q||(*q=='1');}();return on&&shopLight();}
    static bool homeLight(){static const bool on=[]{const char* q=std::getenv("PERI_CIV_HOMELIGHT");return !q||(*q>='1'&&*q<='4');}();return on&&shopLight();}
    static bool faceTrue(){static const bool on=[]{const char* q=std::getenv("PERI_CIV_HOMELIGHT");return q&&*q=='3';}();return on&&shopLight();}
    static bool faceLight(){static const bool on=[]{const char* q=std::getenv("PERI_CIV_HOMELIGHT");return q&&*q=='4';}();return on&&shopLight();}
    static constexpr int HOMES=5;size_t homes=0;static int homeUse(int use){return use==Living?0:use==Kitchen?1:use==Sleep?2:use==Study?3:-1;}      // homes: where the painted ones begin, 0: none
    static bool homeWin(){static const bool on=[]{const char* q=std::getenv("PERI_CIV_HOMEWIN");return !q||(*q=='1');}();return on&&homeLight();}
    static int barMat(unsigned owner,const Solid* q=nullptr){if(q&&q->s[3]==0&&q->s[1]>0)return int(q->s[1])-1;const double r=rnd(owner*2654435761u,131);return r<.38?int(White):r<.72?int(Timber):int(Dark);}
    // share of a pixel taken by rim and bars; x, y from the middle of a pane of half size hw, hh
    static double bars(unsigned owner,double x,double y,double hw,double hh,double px){
        const double p=std::max(px,.002);const auto over=[&](double q,double mid,double half){return std::clamp((std::min(q+p/2,mid+half)-std::max(q-p/2,mid-half))/p,0.,1.);};const int way=int(rnd(owner*2654435761u,133)*3.999);
        double u=over(std::abs(x),hw,.045),v=over(std::abs(y),hh,.045);if(way!=2&&hw>.38)u=std::max(u,over(x,0,.028));if(way==1&&hh>.55)v=std::max(v,over(y,hh*.42,.022));if(way==2&&hh>.45)v=std::max(v,over(y,0,.026));if(way==3){if(hh>.45)v=std::max(v,over(y,hh/3,.013));if(hh>.45)v=std::max(v,over(y,-hh/3,.013));}
        return 1-(1-u)*(1-v);}
    template<class Forest_> static size_t ownBars(Forest_& f){size_t n_=0;for(auto& p:f.part)for(Solid& q:p.solid){if(q.mat!=Pane||q.kind!=Box||q.s[3]!=0)continue;
        const P ax[3]={q.u,q.v,q.w};const double hf[3]={q.h.x,q.h.y,q.h.z};const int z=hf[0]<hf[1]?(hf[0]<hf[2]?0:2):(hf[1]<hf[2]?1:2),i=(z+1)%3,j=(z+2)%3;const double far=hf[0]+hf[1]+hf[2]+.4;
        double near_=.12;int frame=-1;for(const Solid& o:p.solid){if(o.mat==Pane)continue;const P d=o.c-q.c;const double off=std::abs(d.dot(ax[z]));if(off>far)continue;const auto half=[&](int k){return std::abs(o.u.dot(ax[k]))*o.h.x+std::abs(o.v.dot(ax[k]))*o.h.y+std::abs(o.w.dot(ax[k]))*o.h.z;};if(off-half(z)>hf[z]+.3)continue;
            const double a_=half(i),b_=half(j),da=std::abs(d.dot(ax[i])),db=std::abs(d.dot(ax[j]));if((a_<.08&&b_>=.5*hf[j]&&da+a_<hf[i]-.06&&db<.5*hf[j])||(b_<.08&&a_>=.5*hf[i]&&db+b_<hf[j]-.06&&da<.5*hf[i])){q.s[3]=-1;++n_;break;}
            const int m_=o.mat;const double lie=std::max(std::max(da-hf[i]-a_,db-hf[j]-b_),0.);if((m_==Timber||m_==White||m_==Dark||m_==Bronze||m_==Copper||m_==Rust||m_==Plate||m_==Coat)&&((a_<.12&&b_>=.8*hf[j])||(b_<.12&&a_>=.8*hf[i]))&&lie<near_-1e-4){near_=lie;frame=m_;}}
            if(q.s[3]==0&&frame>=0)q.s[1]=frame+1;}
        return n_;}
    static bool homeFolk(){static const bool on=[]{const char* q=std::getenv("PERI_CIV_HOMEFOLK");return !q||(*q=='1');}();return on&&folk();}      // kinds from 10: 10 eats, 11 reads on a chair, 12 reads on the sofa, 13 at the worktop
    struct Seat {P at,look;int kind;};
    // The people of one flat at one time. Made only when a ray comes near one; kept for all threads, and each thread remembers the last ones.
    struct Party {const std::vector<Seat>* seat=nullptr;unsigned flat=0;double time=0,kx=1,ky=1;unsigned here=0;
        // put-roomrays.py: a figure stands in turn()'s box (.95 to the side, 1.25 ahead), whichever way it looks inside a circle round its seat. All of them together: lo, hi. A ray or a ball that misses this meets nobody.
        double lo[3]{-1e30,-1e30,-1e30},hi[3]{1e30,1e30,1e30};
        double round_(int i)const{const P q=(*seat)[size_t(i)].look;return 1.5702/std::max(1e-6,std::sqrt(q.x*q.x+q.z*q.z))+1e-5;}
        void span(){lo[0]=lo[2]=1e30;hi[0]=hi[2]=-1e30;lo[1]=-.051*ky-1e-5;hi[1]=2.101*ky+1e-5;for(int i=0;i<int(seat->size())&&i<32;++i)if(here>>i&1){const P q=(*seat)[size_t(i)].at;const double r=round_(i);lo[0]=std::min(lo[0],q.x-r*kx);hi[0]=std::max(hi[0],q.x+r*kx);lo[2]=std::min(lo[2],q.z-r);hi[2]=std::max(hi[2],q.z+r);}}
        bool misses(P o,P d,double far)const{double from=0,to=far;const double p[3]={o.x,o.y,o.z},v[3]={d.x,d.y,d.z};for(int k=0;k<3;++k){if(std::abs(v[k])<1e-9){if(p[k]<lo[k]-1e-6||p[k]>hi[k]+1e-6)return true;continue;}double x=(lo[k]-p[k])/v[k],y=(hi[k]-p[k])/v[k];if(x>y)std::swap(x,y);from=std::max(from,x);to=std::min(to,y);}return from>to*(1+1e-9)+1e-9;}
        unsigned within(P p,double r)const{unsigned m=0;if(p.y>hi[1]+r||p.y<lo[1]-r)return 0;for(int i=0;i<int(seat->size())&&i<32;++i)if(here>>i&1){const P q=(*seat)[size_t(i)].at;const double w=round_(i),x=std::max(0.,std::abs(p.x-q.x)-w*kx),z=std::max(0.,std::abs(p.z-q.z)-w);if(x*x+z*z<=r*r)m|=1u<<i;}return m;}
        std::shared_ptr<const Guest> get(int i)const{
            const int kind=(*seat)[size_t(i)].kind;struct Known {unsigned flat=0;int seat=-1,kind=-1;double time=0;std::shared_ptr<const Guest> g;};static thread_local std::unique_ptr<std::array<Known,64>> mine;if(!mine)mine=std::make_unique<std::array<Known,64>>();
            Known& k=(*mine)[(flat*7u+unsigned(i))&63u];if(k.seat==i&&k.kind==kind&&k.flat==flat&&k.time==time)return k.g;
            using Key=std::tuple<double,unsigned,int,int>;static std::mutex gate;static std::map<Key,std::shared_ptr<const Guest>> all;const Key key{time,flat,i,kind};std::shared_ptr<const Guest> g;
            {std::lock_guard<std::mutex> hold(gate);const auto f=all.find(key);if(f!=all.end())g=f->second;}
            if(!g){g=who()((*seat)[size_t(i)].kind,(flat^unsigned((*seat)[size_t(i)].kind==3?i:i+1)*0x9e3779b1u)%1000003u,time);std::lock_guard<std::mutex> hold(gate);if(all.size()>=256)all.clear();g=all.emplace(key,g).first->second;}      // two threads may make the same one: they are equal
            k={flat,i,kind,time,g};return g;}
        // The ray in the figure's axes, its unit length there, and whether it comes near at all.
        bool turn(int i,P o,P d,double far,P& O,P& D,double& l)const{const Seat& q=(*seat)[size_t(i)];const P e{(o.x-q.at.x)/kx,o.y/ky,o.z-q.at.z},w{d.x/kx,d.y/ky,d.z};l=w.size();const auto in=[&](P v){return P{v.x*q.look.z-v.z*q.look.x,v.y,v.x*q.look.x+v.z*q.look.z};};O=in(e);D=in(w)*(1/l);
            double from=0,to=far*l;const double lo[3]={-.95,-.05,-1.25},hi[3]={.95,2.1,1.25},p[3]={O.x,O.y,O.z},v[3]={D.x,D.y,D.z};for(int k=0;k<3;++k){if(std::abs(v[k])<1e-12){if(p[k]<lo[k]||p[k]>hi[k])return false;continue;}double x=(lo[k]-p[k])/v[k],y=(hi[k]-p[k])/v[k];if(x>y)std::swap(x,y);from=std::max(from,x);to=std::min(to,y);}return from<to;}
        P back(int i,P n)const{const P f=(*seat)[size_t(i)].look;const P r{n.x*f.z+n.z*f.x,n.y,-n.x*f.x+n.z*f.z};return P{r.x/kx,r.y/ky,r.z}.unit();}
        bool blocks(P o,P d,double far)const{if(!here||misses(o,d,far))return false;for(int i=0;i<int(seat->size());++i)if(here>>i&1){P O,D;double l;if(!turn(i,o,d,far,O,D,l))continue;const auto g=get(i);if(g&&g->blocks(O,D,far*l))return true;}return false;}
        bool trace(P o,P d,double px,double& t,P& flat_,P& n,P& colour)const{bool any=false;if(here&&!misses(o,d,t))for(int i=0;i<int(seat->size());++i)if(here>>i&1){P O,D;double l;if(!turn(i,o,d,t,O,D,l))continue;const auto g=get(i);double far=t*l;P f,m,c;if(g&&g->trace(O,D,far,px*.6,far,f,m,c)){t=far/l;flat_=back(i,f);n=back(i,m);colour=c;any=true;}}return any;}};
    struct Glow {P at,back[2];};      // 25 cm of a lit table: where, and what it sends back per lamp group
    struct Room {int trade=-1;P big;bool dense=false,home=false,pale=false;P paint{1,1,1},tone{.45,.42,.38};std::vector<Glow> glow;std::vector<Seat> seat;int part=0,n=1,nx=0,ny=4,nz=4,hours=-1;double w=bay,d=4.2,h=high;bool own=false;std::vector<Lamp> lamp;std::vector<char> free;
        std::vector<P> e;                                                                         // light on a surface facing one of 6 ways, per cell: groups 0, 1, then day through bay 0..2
        std::vector<P> mean,front;};                                                                // the same sources: mean seen through a window of bay b; light on a curtain there
    Forest f;std::vector<Room> room;static const Weather& clean(){static const Weather w{.12,.02,.2,.05,{.43,.335,.235}};return w;}
    static P times(P a,P b){return {a.x*b.x,a.y*b.y,a.z*b.z};}
    static double rnd(unsigned a,int b){return skin::rnd(int(a),b,77);}
    // PERI_CIV_SHOPLIGHT=1: LOOKS versions of tea room and workshop, after all other rooms; the flat chooses.
    static bool shopLight(){static const bool on=[]{const char* q=std::getenv("PERI_CIV_SHOPLIGHT");return !q||(*q=='1');}();return on;}
    static bool shopLamps(){static const bool on=[]{const char* q=std::getenv("PERI_CIV_SHOPLAMP");return !q||(*q=='1');}();return on&&shopLight();}
    static bool shopGoods(){static const bool on=[]{const char* q=std::getenv("PERI_CIV_SHOPGOODS");return !q||(*q=='1');}();return on&&shopLight();}
    static constexpr int SELLS=7;size_t sells=0,shuts=0,works=0;static constexpr int PLANS=4;      // shuts: the tea rooms after hours, chairs on the tables
          // felt and cloth, fruit, iron ware, bakery, books, boots and coats, lamps: rooms from "sells" on, three widths each
    struct Ware {int form;double a,h,b;int stack;int m[3];};      // form 0 box, 1 ball, 2 pot, 3 roll lying into the shelf; half sizes in metres
    static const Ware* wares(int g){static const Ware all[SELLS][4]={
        {{3,.075,.075,.16,3,{Indigo,Wool,Saffron}},{0,.16,.045,.13,4,{Wool,Indigo,Olive}},{0,.14,.03,.12,5,{Saffron,Wool,Rose}},{3,.06,.06,.15,4,{Olive,Indigo,Wool}}},
        {{1,.055,.05,.055,1,{Rose,Olive,Saffron}},{0,.17,.09,.14,1,{Timber,Bark,Timber}},{1,.085,.08,.085,1,{Olive,Leaf,Olive}},{2,.05,.085,.05,1,{Saffron,Rose,Olive}}},
        {{2,.09,.08,.09,2,{Cast,Copper,Dark}},{0,.12,.05,.09,2,{Dark,Bark,Timber}},{3,.15,.15,.03,1,{Rust,Cast,Rust}},{2,.045,.06,.045,1,{Bronze,Copper,Cast}}},
        {{0,.13,.055,.08,2,{Ochre,Ochre,Timber}},{1,.075,.05,.075,1,{Ochre,Timber,Ochre}},{3,.045,.045,.16,3,{Ochre,Ochre,Bone}},{2,.12,.06,.12,1,{Bark,Bark,Wool}}},
        {{0,.018,.115,.08,1,{Indigo,Bark,Olive}},{0,.026,.125,.09,1,{Rust,Dark,Bone}},{0,.10,.022,.13,5,{Bone,Saffron,Indigo}},{0,.022,.105,.08,1,{Olive,Rust,Bone}}},
        {{0,.055,.13,.12,1,{Bark,Dark,Bark}},{0,.09,.055,.14,4,{Bone,White,Bone}},{0,.14,.05,.12,3,{Olive,Indigo,Wool}},{0,.10,.025,.07,3,{Bark,Dark,Rust}}},
        {{2,.05,.12,.05,1,{Bronze,Copper,Bronze}},{1,.075,.075,.075,1,{White,Bone,White}},{2,.025,.10,.025,1,{Bone,White,Wool}},{2,.08,.13,.08,1,{Copper,Dark,Bronze}}}};return all[g];}
    static constexpr int LOOKS=5;size_t looks=0;      // looks: where they begin, 0: none
    struct Look {int upper,lower;double dado;P main,small;double flux;int shade,floor,seat[2];double opal=0;};      // paint above and below, height of the lower part (0: none), colour of the lamps, lumens against the usual, shades, floor, seats
    static const Look& lookOf(int k){static const Look calm[LOOKS]={{White,Dark,1.05,{1.,.76,.50},{1.,.70,.42},.9,Olive,Bark,{Olive,Dark},.10},{White,Olive,1.3,{1.,.80,.60},{1.,.70,.42},1.05,White,Timber,{Saffron,Olive},.22},{Bone,Indigo,1.15,{1.,.73,.46},{1.,.62,.32},.75,Bronze,Slab,{Indigo,Timber},.08},{Bone,Timber,1.1,{1.,.80,.58},{1.,.74,.46},.95,White,Bark,{Dark,Olive},.22},{Timber,Timber,0,{1.,.66,.36},{1.,.62,.32},.85,Rust,Slab,{Olive,Indigo},.10}};if(shopLamps())return calm[k];
        static const Look all[LOOKS]={{White,Dark,1.05,{1.,.76,.50},{1.,.70,.42},1.,Olive,Bark,{Olive,Dark}},{White,Olive,1.3,{1.,.80,.60},{1.,.70,.42},1.35,Hull,Timber,{Saffron,Olive}},{Bone,Indigo,1.15,{1.,.73,.46},{1.,.62,.32},.75,Bronze,Slab,{Indigo,Timber}},{White,White,0,{1.,.88,.75},{1.,.76,.50},1.6,Hull,Ceramic,{Dark,Dark}},{Timber,Timber,0,{1.,.66,.36},{1.,.62,.32},.85,Dark,Slab,{Olive,Indigo}}};return all[k];}
    static int coat(unsigned flat){const double r=rnd(flat,63);return r<.23?0:r<.40?1:r<.56?2:r<.76?3:4;}      // old white, green, blue, white over timber, pale ochre
    const Room& of(int use,int n,unsigned flat)const{if(works&&use==Craft)return room[works+size_t((int(rnd(flat,46)*(PLANS-.001))*LOOKS+int(rnd(flat,41)*(LOOKS-.001)))*3+std::clamp(n,1,3)-1)];if(looks&&(use==Tea||use==Craft))return room[looks+size_t(((use==Tea?0:LOOKS)+int(rnd(flat,41)*(LOOKS-.001)))*3+std::clamp(n,1,3)-1)];if(homes&&homeUse(use)>=0)return room[homes+size_t((homeUse(use)*HOMES+coat(flat))*3+std::clamp(n,1,3)-1)];return of(use,n);}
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
    explicit Rooms(uint64_t seed=5,std::vector<Kind> more={}):kinds(std::move(more)){Dice d(seed);const int all=Uses+int(kinds.size());room.resize(size_t(all*3));for(int u=0;u<all;++u)for(int n=1;n<=3;++n)furnish(room[size_t(u*3+n-1)],d,u,n);if(shopLight()){looks=room.size();room.resize(looks+size_t(2*LOOKS*3));Dice own(seed^0x5F0Bull);for(int q=0;q<2*LOOKS;++q)for(int n=1;n<=3;++n)furnish(room[looks+size_t(q*3+n-1)],own,q<LOOKS?int(Tea):int(Craft),n,&lookOf(q%LOOKS));}if(shopGoods()){sells=room.size();room.resize(sells+size_t(2*SELLS*3));Dice own(seed^0x6005Dull);for(int g=0;g<2*SELLS;++g)for(int n=1;n<=3;++n)furnish(room[sells+size_t(g*3+n-1)],own,int(Tea),n,&lookOf((g*2+1+g/SELLS)%LOOKS),g%SELLS,g/SELLS);shuts=room.size();room.resize(shuts+size_t(LOOKS*3));for(int q=0;q<LOOKS;++q)for(int n=1;n<=3;++n)furnish(room[shuts+size_t(q*3+n-1)],own,int(Tea),n,&lookOf(q),-2);works=room.size();room.resize(works+size_t(PLANS*LOOKS*3));for(int g=0;g<PLANS;++g)for(int q=0;q<LOOKS;++q)for(int n=1;n<=3;++n)furnish(room[works+size_t((g*LOOKS+q)*3+n-1)],own,int(Craft),n,&lookOf(q),-1,g);}if(homeLight()){homes=room.size();room.resize(homes+size_t(4*HOMES*3));Dice own(seed^0x40E5ull);constexpr int uses[4]={Living,Kitchen,Sleep,Study};for(int u=0;u<4;++u)for(int q=0;q<HOMES;++q)for(int n=1;n<=3;++n)furnish(room[homes+size_t((u*HOMES+q)*3+n-1)],own,uses[u],n,nullptr,-1,0,q);}bake();}
    void furnish(Room& r,Dice& d,int use,int n,const Look* look=nullptr,int goods=-1,int version=0,int paint=-1){
        Build b;r.dense=look&&shopLamps();r.n=n;r.w=bay*n;r.d=use==Cabin?2.4:use==Craft||use==Tea?5.2:4.2;const Kind* kind=use>=Uses?&kinds[size_t(use-Uses)]:nullptr;if(kind){r.d=kind->deep;r.h=kind->high;r.hours=kind->hours;r.own=r.h>3.4;}const double w=r.w,D=r.d,high=r.h;
        const auto put=[&](double x0,double x1,double y0,double y1,double z0,double z1,int m,double k=.02){k=std::min({k,(x1-x0)*.4,(z1-z0)*.4});b.loft(y0,y1,{(x0+x1)/2,(z0+z1)/2,(x1-x0)/2,(z1-z0)/2,k},{(x0+x1)/2,(z0+z1)/2,(x1-x0)/2,(z1-z0)/2,k},m);};
        // ROUNDPOTS   round about its own axis: radius r0 at the foot, r1 at the top, rm half way (0: between them)
        const auto pot=[&](double y0,double y1,double x,double z,double r0,double r1,int m,double rm=0){const double M=std::max({r0,r1,rm})*1.04,A=r0*r0/(M*M),B=r1*r1/(M*M),C=rm>0?rm*rm/(M*M):(A+B)*.5;Solid& q=b.put(Curve,{x,(y0+y1)*.5,z},{M,(y1-y0)*.5,M},m);const double k[8]={1,1,(B-A)*.5,C-(A+B)*.5,0,0,C,0};std::copy(k,k+8,q.s);};
        const auto pillow=[&](double x,double y,double z,double hx,double hy,double hz,int m){b.put(Oval,{x,y,z},{hx,hy,hz},m);};
        const auto lamp=[&](P at,double radius,double flux,P tint,int g){b.put(Oval,at,{radius,radius,radius},civ::Lamp);r.lamp.push_back({at,radius,flux,tint,g});};
        const bool home=paint>=0;if(home){static const P walls[HOMES]={{.94,.93,.86},{.52,.60,.50},{.55,.64,.76},{.94,.93,.86},{.95,.86,.70}};r.home=true;r.paint=walls[paint];}const double tone=home?d.of(0,1):0;const P warm=look?look->main:home?P{1.,.70+.08*tone,.40+.16*tone}:P{1.,.66,.36},soft_=look?look->small:P{1.,.76,.50},cool=look?look->main:P{.93,.97,1.};const double more=look?look->flux:1;
        const auto pendant=[&](double x,double z,double y,double flux,P tint,int m){b.rod({x,high,z},{x,y+.16,z},.006,Dark);if(look)b.dome(x,z,y-.14,y+.16,.2,.30,.008,look->shade);else b.dome(x,z,y-.03,y+.16,.2,.19,.008,m);b.drum(x,z,high-.03,high,.05,.05,Dark);lamp({x,y,z},.055,flux*more,tint,0);if(look){r.lamp.back().rimY=y-.14;r.lamp.back().rimR=.192;r.lamp.back().opal=look->opal;}else if(home){r.lamp.back().rimY=y-.03;r.lamp.back().rimR=.192;}};
        const auto table=[&](double x,double z,double y,double flux,int m){b.drum(x,z,y,y+.02,.08,.08,m);b.rod({x,y,z},{x,y+.3,z},.012,m);b.dome(x,z,y+.31,y+.42,.12,.11,.006,Bronze);lamp({x,y+.32,z},.04,flux,warm,1);};
        const auto strip=[&](double x0,double x1,double y,double z,double flux){put(x0,x1,y+.045,y+.1,z-.06,z+.06,Hull,.01);for(double e:{x0+.03,x1-.03})b.rod({e,y+.1,z},{e,high,z},.005,Dark);const int k=std::max(2,int((x1-x0)/.45));if(look)for(int e:{-1,1})b.box(x0,x1,y-.05,y+.1,z+e*.13-.006,z+e*.13+.006,Hull);if(look)b.box(x0,x1,y+.1,y+.11,z-.136,z+.136,Hull);for(int i=0;i<k;++i)lamp({x0+(x1-x0)*(i+.5)/k,y+.02,z},.03,flux*more/k,cool,0);};
        const auto shelf=[&](double x0,double x1,double y,double z0,double z1,int what){put(x0,x1,y,y+.035,z0,z1,Timber,.005);for(double x=x0+.05;x<x1-.08;){const double t=what?d.of(.08,.2):d.of(.018,.055),h=what?d.of(.08,.26):d.of(.17,.29);if(d.odds(.84)){if(what)b.drum(x+t/2,(z0+z1)/2,y+.035,y+.035+h,t*.46,t*.46,d.odds(.4)?Copper:d.odds(.5)?Bone:Clay);else b.box(x,x+t*.93,y+.035,y+.035+h,z0+.04,z1-.03,d.odds(.3)?Indigo:d.odds(.4)?Saffron:d.odds(.5)?Olive:Bone);}x+=t+(what?.03:.002);}};
        const auto chair=[&](double x,double z,double back,int m){for(int e:{-1,1})for(int k:{-1,1})b.rod({x+.18*e,0,z+.18*k},{x+.17*e,.43,z+.17*k},.014,Dark);put(x-.21,x+.21,.43,.47,z-.21,z+.21,m,.05);const double c=sure::cos(back),s=sure::sin(back);for(int e:{-1,1})b.rod({x+.2*s+.17*e*c,.45,z+.2*c-.17*e*s},{x+.24*s+.17*e*c,.86,z+.24*c-.17*e*s},.013,Dark);b.rod({x+.24*s+.18*c,.78,z+.24*c-.18*s},{x+.24*s-.18*c,.78,z+.24*c+.18*s},.045,m);};
        const auto plant=[&](double x,double z){pot(0,.34,x,z,.13,.18,Clay);b.drum(x,z,.31,.32,.15,.15,Bark);};     // the pot; what grows in it is nature's
        const auto cup=[&](double x,double y,double z,int m){b.drum(x,z,y,y+.08,.036,.036,m);};
        const auto picture=[&](double x,double y,double hx,double hy,int m){put(x-hx,x+hx,y-hy,y+hy,D-.035,D,Timber,.004);b.box(x-hx+.03,x+hx-.03,y-hy+.03,y+hy-.03,D-.04,D-.03,m);};
        // Shell. Floors and walls differ by use; back door in one end, skirting, a beam.
        const bool plain_=!home&&!look&&use!=Craft&&use!=Cabin&&use!=Tea&&(!kind||kind->hours==Home);if(plain_){static const P lime[4]={{.94,.93,.86},{.80,.86,.92},{.95,.86,.70},{.72,.78,.68}};r.pale=true;r.paint=lime[use==Sleep?1:use==Kitchen?2:use==Study?3:0];}
        const int wall=home||plain_?Lime:use==Craft?Tuff:use==Cabin?Hull:Plaster,floor=use==Craft||(kind&&kind->hours!=Home)?Slab:use==Kitchen?Ceramic:Timber;
        b.box(-.1,w+.1,-.1,0,0,D+.1,look?look->floor:floor);if(look){const unsigned key=unsigned(version*7+goods*131+use*17+int(look->flux*1000)*5+n*1009);const bool vary=shopGoods()&&look->dado>0;const double pick=rnd(key,221),h=!vary?look->dado:pick<.12?0:pick<.32?.86:pick<.55?1.02:pick<.80?look->dado+.08:1.62;const int rail=vary?int(rnd(key,222)*3.999):0;const int up=look->upper,low=look->lower;b.box(-.1,w+.1,high,high+.1,0,D+.1,White);b.box(-.1,0,h,high,0,D+.1,up);b.box(w,w+.1,h,high,0,D+.1,up);b.box(-.1,w+.1,h,high,D,D+.1,up);
            if(h>0){b.box(-.1,0,0,h,0,D+.1,low);b.box(w,w+.1,0,h,0,D+.1,low);b.box(-.1,w+.1,0,h,D,D+.1,low);const double rh=rail==1?.045:rail==2?.010:.030,rt=rail==1?.040:rail==2?.006:.022;const int rm_=rail==1?Timber:rail==2?low:rail==3?White:Dark;b.box(0,rt,h-rh,h+rh,0,D,rm_);b.box(w-rt,w,h-rh,h+rh,0,D,rm_);b.box(0,w-1.13,h-rh,h+rh,D-rt,D,rm_);}}
        else{b.box(-.1,w+.1,high,high+.1,0,D+.1,home||plain_?White:use==Craft?Dark:Plaster);b.box(-.1,0,0,high,0,D+.1,wall);b.box(w,w+.1,0,high,0,D+.1,wall);b.box(-.1,w+.1,0,high,D,D+.1,wall);if(paint==3){b.box(0,.02,0,1.22,0,D,Timber);b.box(w-.02,w,0,1.22,0,D,Timber);b.box(0,w-1.13,0,1.22,D-.02,D,Timber);b.box(0,.035,1.22,1.26,0,D,Dark);b.box(w-.035,w,1.22,1.26,0,D,Dark);b.box(0,w-1.13,1.22,1.26,D-.035,D,Dark);}}
        if(use!=Cabin){const double x=w-.62;put(x-.5,x+.5,0,2.14,D-.06,D,Dark,.01);put(x-.43,x+.43,0,2.07,D-.09,D-.05,Timber,.01);b.put(Oval,{x-.35,1.02,D-.14},{.028,.028,.028},Bronze);b.box(0,w-1.13,0,.09,D-.02,D,Dark);}
        b.box(0,.02,0,.09,0,D,Dark);b.box(w-.02,w,0,.09,0,D,Dark);
        if(home&&(use==Living||use==Kitchen||use==Study))for(int i=0;i<n;++i){const int q=(paint+i+use)%4;static const P way[4]={{1,0,0},{-.60,0,.80},{-1,0,0},{.80,0,-.60}};const double at=bay*(i+.5)+(q<2?-.16:.16);if(q%2==0)chair(at+(q?-.05:.05),.62,q?1.57:-1.57,Timber);r.seat.push_back({{at,0,q%2?.70:.62},way[q],q%2?14:11});if(homeWin())r.seat.push_back({{at+(q<2?.22:-.22),0,.46},way[q^1],15});}
        if(use==Living)for(int i=0;i<n;++i){const double x=bay*i;
            if(i%2==0){put(x+.3,x+2.3,.08,.40,2.75,3.6,Indigo,.08);put(x+.3,x+2.3,.36,.82,3.42,3.68,Indigo,.08);for(int k:{0,1})put(x+.3+1.8*k,x+.5+1.8*k,.1,.58,2.75,3.62,Indigo,.07);for(int k=0;k<2;++k)pillow(x+.85+.9*k,.45,3.05,.44,.09,.38,Wool);pillow(x+.62,.62,3.32,.2,.2,.09,Saffron);for(int k=0;k<2;++k)r.seat.push_back({{x+.92+.86*k,0,3.0},{0,0,-1},12});if(home&&paint%2)r.seat.push_back({{x+2.7,0,1.9},{-.8,0,.6},14});
                b.drum(x+1.3,1.75,.36,.40,.42,.42,Timber);b.drum(x+1.3,1.75,0,.36,.035,.035,Dark);cup(x+1.15,.4,1.7,Clay);cup(x+1.42,.4,1.86,Bone);b.drum(x+1.3,2.1,0,.012,1.1,.95,Olive);pendant(x+1.35,1.95,1.95,900,warm,Copper);picture(x+1.2,1.65,.42,.3,Indigo);table(x+2.55,3.5,.5,260,Bronze);b.drum(x+2.55,3.5,0,.5,.17,.17,Timber);if(n==1)plant(x+.35,.7);}
            else{for(int j=0;j<4;++j)shelf(x+.15,x+1.9,.45+.48*j,D-.32,D-.02,0);put(x+.1,x+.15,0,2.4,D-.33,D-.01,Timber,.01);put(x+1.9,x+1.95,0,2.4,D-.33,D-.01,Timber,.01);b.drum(x+1.2,1.6,.70,.74,.55,.55,Timber);b.drum(x+1.2,1.6,0,.7,.05,.05,Dark);b.drum(x+1.2,1.6,0,.03,.3,.3,Dark);chair(x+.45,1.6,-1.57,Olive);chair(x+1.95,1.7,1.57,Olive);chair(x+1.2,2.4,0,Saffron);r.seat.push_back({{x+.40,0,1.6},{1,0,0},10});r.seat.push_back({{x+2.,0,1.7},{-1,0,0},11});r.seat.push_back({{x+1.2,0,2.43},{0,0,-1},10});cup(x+1.,.74,1.5,Bone);b.drum(x+1.35,1.65,.74,.80,.13,.13,Copper);pendant(x+1.2,1.6,1.75,800,warm,Rust);plant(x+2.6,.6);}}
        if(use==Sleep)for(int i=0;i<n;++i){const double x=bay*i;
            if(i%2==0){put(x+.25,x+1.75,0,.3,1.9,3.95,Timber,.03);put(x+.28,x+1.72,.3,.5,1.92,3.9,Bone,.07);pillow(x+.65,.56,3.6,.32,.1,.2,Wool);pillow(x+1.35,.56,3.6,.32,.1,.2,Wool);put(x+.24,x+1.76,.38,.56,1.85,3.15,Clay,.08);put(x+.2,x+1.8,.3,1.05,3.98,4.08,Timber,.02);put(x+1.85,x+2.25,0,.45,3.6,4.,Timber,.02);table(x+2.05,3.8,.45,300,Dark);pendant(x+1.6,1.9,2.2,600,soft_,Bone);b.drum(x+1.,1.35,0,.012,.8,.5,Saffron);picture(x+1.,1.7,.5,.24,Saffron);}
            else{put(x+.15,x+1.75,0,2.25,3.55,4.18,Timber,.02);b.box(x+.945,x+.955,.08,2.2,3.53,3.56,Dark);for(int e:{-1,1})b.rod({x+.95+.07*e,1.,3.53},{x+.95+.07*e,1.25,3.53},.009,Bronze);put(x+.2,x+1.3,.7,.74,.5,1.05,Timber,.02);for(double q:{.27,1.23})b.box(x+q-.02,x+q+.02,0,.7,.55,1.,Dark);chair(x+.75,1.4,0,Indigo);table(x+.4,.75,.74,280,Copper);plant(x+2.4,.6);pendant(x+1.6,2.,2.2,500,soft_,Clay);}}
        if(use==Kitchen)for(int i=0;i<n;++i){const double x=bay*i;
            put(x+.05,x+2.25,.08,.86,D-.62,D-.02,Olive,.01);put(x+.03,x+2.27,.86,.90,D-.65,D,Granite,.01);for(int k=0;k<4;++k){b.box(x+.05+.55*k-.003,x+.05+.55*k+.003,.1,.85,D-.625,D-.61,Dark);b.rod({x+.2+.55*k,.78,D-.645},{x+.42+.55*k,.78,D-.645},.008,Bronze);}shelf(x+.1,x+2.1,1.42,D-.28,D,1);shelf(x+.1,x+2.1,1.86,D-.28,D,1);
            b.drum(x+.55,D-.33,.90,1.08,.12,.12,Copper);b.rod({x+.67,1.03,D-.33},{x+.85,1.05,D-.33},.011,Dark);b.drum(x+1.3,D-.33,.895,.905,.2,.17,Dark);b.rod({x+1.3,.9,D-.12},{x+1.3,1.2,D-.12},.013,Bronze);b.rod({x+1.3,1.2,D-.12},{x+1.3,1.18,D-.32},.012,Bronze);for(int k=0;k<4;++k)b.rod({x+1.7+.12*k,1.34,D-.03},{x+1.7+.12*k,1.08+.03*(k%3),D-.03},.012,k%2?Dark:Bronze);
            put(x+.6,x+2.2,.72,.76,1.1,1.95,Timber,.05);for(double q:{.72,2.08})for(double z:{1.2,1.85})b.rod({x+q,0,z},{x+q,.72,z},.025,Timber);if(home){const int lay=(paint+i)%3;const auto sit=[&](double q,double z,int side,int kind_){if(side==0)chair(q,z+.03,0,Clay);else if(side==1)chair(q+.05,z,-1.57,Clay);else if(side==2)chair(q-.05,z,1.57,Clay);else chair(q,z-.02,3.14,Clay);r.seat.push_back({{q,0,z},side==0?P{0,0,-1}:side==1?P{1,0,0}:side==2?P{-1,0,0}:P{0,0,1},kind_});};
                if(lay==0){sit(x+.35,1.5,1,10);sit(x+2.45,1.55,2,11);sit(x+1.35,2.27,0,10);}else if(lay==1){sit(x+.95,2.27,0,11);sit(x+1.8,2.27,0,10);sit(x+2.45,1.5,2,10);r.seat.push_back({{x+2.85,0,2.5},{-.8,0,-.6},14});}else{sit(x+.35,1.55,1,11);sit(x+1.35,2.27,0,10);sit(x+2.45,1.55,2,10);}}
            else{chair(x+.95,.75,3.14,Clay);chair(x+1.8,.8,3.14,Clay);chair(x+1.35,2.3,0,Clay);r.seat.push_back({{x+.95,0,.77},{0,0,1},10});r.seat.push_back({{x+1.8,0,.80},{0,0,1},11});r.seat.push_back({{x+1.35,0,2.27},{0,0,-1},10});}r.seat.push_back({{x+.62,0,D-.86},{0,0,1},13});b.drum(x+1.3,1.5,.76,.84,.15,.15,Bone);for(int k=0;k<5;++k)pillow(x+1.3+.07*sure::cos(k*1.26),.86,1.5+.07*sure::sin(k*1.26),.036,.036,.036,k%2?Saffron:Clay);cup(x+.9,.76,1.3,Bone);pendant(x+1.4,1.5,1.62,1000,warm,Copper);
            lamp({x+1.1,1.39,D-.18},.02,180,soft_,1);put(x+.9,x+1.3,1.4,1.42,D-.23,D-.13,Dark,.004);}
        if(use==Craft&&!(look&&shopGoods()))for(int i=0;i<n;++i){const double x=bay*i;
            put(x+.3,x+2.5,.84,.92,2.,2.8,Timber,.02);for(double q:{.4,2.4})for(double z:{2.1,2.7})put(x+q-.05,x+q+.05,0,.84,z-.05,z+.05,Dark,.01);put(x+.5,x+.75,.92,1.08,2.2,2.55,Rust,.02);b.rod({x+.62,1.02,2.1},{x+.62,1.02,2.65},.03,Dark);b.drum(x+1.4,2.4,.92,1.1,.09,.09,Copper);for(int k=0;k<5;++k)b.rod({x+1.7+.13*k,.94,2.2},{x+1.75+.13*k,.94,2.45},.012,k%2?Bronze:Dark);
            b.box(x+.2,x+2.4,1.1,2.3,D-.05,D,Timber);for(int k=0;k<9;++k)b.rod({x+.35+.23*k,2.15-.07*(k%3),D-.08},{x+.35+.23*k,1.45+.1*(k%4),D-.08},.012+.008*(k%2),k%3?Dark:Bronze);put(x+.1,x+1.7,0,.8,D-.6,D-.08,Plate,.02);for(int k=0;k<3;++k)b.rod({x+.2+.5*k,.6,D-.62},{x+.45+.5*k,.6,D-.62},.01,Dark);b.drum(x+2.85,1.2,0,.9,.28,.28,Rust);for(int k=0;k<3;++k)put(x+2.6,x+3.15,.45*k,.45*k+.42,D-.75,D-.2,k%2?Timber:Coat,.02);if(look&&i==0)r.seat.push_back({{x+1.35,0,3.06},{0,0,-1},2});strip(x+.5,x+2.3,2.25,2.4,3600);lamp({x+2.1,1.5,2.35},.035,350,warm,1);b.rod({x+2.45,.92,2.7},{x+2.45,1.6,2.7},.012,Dark);b.rod({x+2.45,1.6,2.7},{x+2.1,1.62,2.35},.012,Dark);b.dome(x+2.1,2.35,1.48,1.6,.1,.12,.006,Bronze);}
        if(goods>=0){      // a shop: shelves along the back, the counter before them, goods behind the pane
            const auto stock=[&](double x0,double x1,double y,double free_,double z){const Ware* all=wares(goods);if(d.odds(.12))x0+=d.of(.2,.7);for(double x=x0;x<x1-.05;){
                const Ware& q=all[int(d.of(0,3.999))];const double big=d.of(.72,1.45);const int many=1+int(d.of(0,q.a<.03?13.99:4.99)),tone=int(d.of(0,2.999)),high_=q.stack>1?1+int(d.of(0,q.stack+.999)):1;const bool mixed=d.odds(.4);
                for(int k=0;k<many;++k){const double one=q.a<.03?d.of(.75,1.25):d.of(.93,1.07),A=q.a*big*(q.a<.03?d.of(.7,1.5):1.),H=std::min(q.h*big*one,free_*.48),B=q.b*std::min(big,1.2);if(x+2*A>x1)break;const double X=x+A;x+=2*A+(q.a<.03?.002:d.of(.006,.035));if(d.odds(.07))continue;      // one is sold
                    const int m=q.m[mixed?int(d.of(0,2.999)):tone],up=high_>1?std::max(1,high_-int(d.of(0,2.2))):1;for(int l=0;l<up&&2*H*(l+1)<free_;++l){const double Y=y+2*H*l,s_=l?d.of(-.18,.18)*A:0,zz=z+d.of(-.02,.02);
                        if(q.form==0)b.box(X+s_-A*.96,X+s_+A*.96,Y,Y+2*H*.97,zz-B,zz+B,m);else if(q.form==1)b.put(Oval,{X+s_,Y+H,zz},{A,H,B},m);else if(q.form==2)b.drum(X+s_,zz,Y,Y+2*H,A,A,m);else b.rod({X+s_,Y+H,zz-B},{X+s_,Y+H,zz+B},H,m);}}
                x+=d.odds(.3)?d.of(.10,.34):d.of(.02,.07);}};
            static constexpr int rows_[SELLS]={4,3,4,4,6,5,4};const int level=rows_[goods];const double step_=2.1/level;
            for(int i=0;i<n;++i){const double x=bay*i;
                for(int j=0;j<level;++j){const double y=.28+step_*j;put(x+.1,x+2.1,y,y+.03,D-.36,D-.02,Timber,.005);if(!(j==level-1&&d.odds(.35)))stock(x+.14,x+2.06,y+.03,step_-.07,D-.19);}for(double q:{.1,2.1})put(x+q-.025,x+q+.025,0,2.45,D-.37,D-.01,Timber,.008);
                b.box(x+.1,x+2.1,2.42,2.52,D-.40,D-.36,Timber);lamp({x+1.1,2.36,D-.52},.03,300,soft_,0);b.box(x+.95,x+1.25,2.41,2.43,D-.60,D-.44,Dark);
                for(double q:{.2,1.85}){put(x+q,x+q+1.25,.46,.50,.45,1.05,Timber,.01);for(double e:{.06,1.19})for(double z:{.51,.99})b.box(x+q+e-.025,x+q+e+.025,0,.46,z-.025,z+.025,Dark);stock(x+q+.03,x+q+1.22,.50,.34,.62);stock(x+q+.03,x+q+1.22,.50,.34,.90);}
                pendant(x+1.6,1.35,1.95,560,warm,Copper);b.rod({x+.35,2.42,.42},{x+2.95,2.42,.42},.012,Dark);for(double q:{.8,2.45}){b.drum(x+q,.42,2.30,2.42,.045,.045,Dark);lamp({x+q,2.28,.42},.03,190,warm,1);}      // two small lamps on a rail over the display, alone at night
                
                if(i==0){put(x+.5,x+2.3,0,.96,2.93,3.37,look->lower,.02);put(x+.45,x+2.35,.96,1.,2.90,3.40,Timber,.015);b.box(x+.62,x+.90,1.,1.05,3.0,3.3,Dark);b.drum(x+.76,3.15,1.05,1.075,.12,.12,Bronze);b.rod({x+.76,1.07,3.15},{x+.76,1.24,3.15},.012,Bronze);      // the scales
                    stock(x+1.85,x+2.28,1.,.30,3.18);pendant(x+1.4,3.0,1.95,700,warm,Copper);r.seat.push_back({{x+1.4,0,3.15},{0,0,-1},0});const double side_=version?-1:1;r.seat.push_back({{x+1.4+.42*side_,0,3.15},{.80*side_,0,-.60},3});}
                else{put(x+.7,x+2.1,.70,.74,2.4,3.1,Timber,.02);for(double e:{.8,2.0})for(double z:{2.5,3.0})b.box(x+e-.03,x+e+.03,0,.70,z-.03,z+.03,Dark);stock(x+.75,x+2.05,.74,.34,2.58);stock(x+.75,x+2.05,.74,.34,2.92);}}}
        if(use==Tea&&goods<0)for(int i=0;i<n;++i){const double x=bay*i;
            if(look)for(int k=0;k<2;++k){const double q=x+.98+1.3*k,z=1.15+1.5*k;const unsigned own_=unsigned(look->flux*1000)*31u+unsigned(n*97+i*13+k*7);const int ware[2]={look->flux>1.2?Bone:White,look->flux<.9?Olive:Clay};b.drum(q,z,.70,.74,.42,.42,Timber);b.drum(q,z,.03,.70,.045,.045,Bronze);b.drum(q,z,0,.03,.24,.24,Dark);
                if(goods==-2){for(int j=0;j<3;++j){const double a=j*2.0944+.5+k+i,X=q+.22*sure::cos(a),Z=z+.22*sure::sin(a);b.drum(X,Z,.742,.782,.17,.17,look->seat[j%2]);b.drum(X,Z,.782,1.17,.03,.03,Dark);b.drum(X,Z,1.17,1.19,.15,.15,Dark);}pendant(q,z,1.75,620,warm,Copper);continue;}      // stools upside down on the table
                for(int j=0;j<3;++j){const double a=j*2.0944+.5+k+i,s=sure::sin(a),c=sure::cos(a);if(shopGoods()&&z+.72*s<.72)continue;b.drum(q+.72*c,z+.72*s,.41,.45,.17,.17,look->seat[j%2]);b.drum(q+.72*c,z+.72*s,.02,.41,.03,.03,Dark);b.drum(q+.72*c,z+.72*s,0,.02,.15,.15,Dark);r.seat.push_back({{q+.72*c,0,z+.72*s},{-c,0,-s},1});if(rnd(own_,j)<.62){const double a_=a+.5*(rnd(own_,10+j)-.5)+.38,r_=.24+.06*rnd(own_,20+j),X=q+r_*sure::cos(a_),Z=z+r_*sure::sin(a_);const int m_=ware[int(rnd(own_,30+j)*1.999)];b.drum(X,Z,.74,.747,.062,.062,m_);const double w_=.030+.008*rnd(own_,40);pot(.747,.80+.03*rnd(own_,41),X,Z,w_*.75,w_,m_);}}
                {const int what=int(rnd(own_,50)*4.999),m_=ware[int(rnd(own_,51)*1.999)];const double X=q+.10*(rnd(own_,52)-.5),Z=z+.10*(rnd(own_,53)-.5),a_=6.2832*rnd(own_,54),c_=sure::cos(a_),s_=sure::sin(a_);const auto cone=[&](double y0,double y1,double r0,double r1,int m){pot(y0,y1,X,Z,r0,r1,m);};
                if(what==0){cone(.74,.79,.055,.082,m_);cone(.79,.845,.082,.05,m_);cone(.845,.855,.052,.045,Dark);b.put(Oval,{X,.864,Z},{.011,.011,.011},Dark);b.rod({X+.07*c_,.785,Z+.07*s_},{X+.135*c_,.845,Z+.135*s_},.010,m_);b.rod({X-.07*c_,.835,Z-.07*s_},{X-.115*c_,.82,Z-.115*s_},.006,m_);b.rod({X-.115*c_,.82,Z-.115*s_},{X-.08*c_,.775,Z-.08*s_},.006,m_);}
                else if(what==1){cone(.74,.86,.038,.05,m_);cone(.86,.91,.05,.026,m_);cone(.91,.95,.026,.034,m_);}
                else if(what==2){b.drum(X,Z,.74,.752,.11,.11,m_);for(int g=0;g<3;++g)b.put(Oval,{X+.045*sure::cos(a_+2.1*g),.774,Z+.045*sure::sin(a_+2.1*g)},{.042,.024,.034},Timber);}
                else if(what==3){b.box(X-.12,X+.12,.74,.752,Z-.12,Z+.12,Bark);for(int g=0;g<9;++g){const double u=X-.09+.18*rnd(own_,60+g),v=Z-.09+.18*rnd(own_,70+g);b.drum(u,v,.752,.758,.009,.009,g%2?White:Dark);}}}
                pendant(q,z,1.75,620,warm,Copper);}
            else for(int k=0;k<2;++k){const double q=x+.95+1.3*k,z=1.3+1.7*k;b.drum(q,z,.38,.42,.42,.42,Timber);b.drum(q,z,0,.38,.06,.06,Bronze);for(int j=0;j<3;++j){const double a=j*2.1+k+i;b.drum(q+.68*sure::cos(a),z+.68*sure::sin(a),0,.3,.18,.18,j%2?Olive:Saffron);cup(q+.22*sure::cos(a),.42,z+.22*sure::sin(a),Clay);}b.put(Oval,{q,.5,z},{.09,.08,.09},Copper);pendant(q,z,1.7,420,warm,k?Clay:Copper);}
            const double ahead=look?.25:0,top=look?.96:1.02;put(x+.1,x+2.2,0,top,D-1.1-ahead,D-.65-ahead,Plate,.03);put(x+.05,x+2.25,top,top+.04,D-1.15-ahead,D-.6-ahead,Timber,.02);if(look)r.seat.push_back({{x+1.35,0,D-1.125},{0,0,-1},0});for(int k=0;k<3;++k)shelf(x+.1,x+2.1,1.3+.42*k,D-.3,D,1);if(look&&i==0&&shopGoods())r.seat.push_back({{x+1.80,0,D-1.125},{.80,0,-.60},3});b.drum(x+.6,D-.85-ahead,top+.04,top+.40,.15,.15,Copper);b.put(Oval,{x+.6,top+.40,D-.85-ahead},{.15,.07,.15},Copper);lamp({x+1.6,1.27,D-.2},.02,220,soft_,1);}
        if(look&&shopGoods()&&goods==-1&&(use==Tea||use==Craft)){      // windowshow: what the house makes or serves, behind the glass
            Dice v(uint64_t(n*911+use*53)+uint64_t(look->flux*1000)*6271);const int glaze[5]={White,Bone,Clay,look->upper==White?Olive:White,Indigo},metal_[3]={Copper,Bronze,Cast};const bool tea=use==Tea;
            for(int i=0;i<n;++i){const double x=bay*i,x0=x+.16,x1=x+bay-.16;const int cloth_[4]={White,Bone,Saffron,Timber},on=cloth_[int(v.of(0,3.999))];
                put(x0,x1,.59,.62,.13,.31,Timber,.004);put(x0,x1,.81,.84,.30,.47,Timber,.004);put(x0,x1,.62,.81,.300,.312,on,.002);if(on!=Timber)put(x0+.01,x1-.01,.62,.624,.128,.30,on,.001);
                for(double q:{x0+.05,(x0+x1)/2,x1-.05})b.box(q-.022,q+.022,0,.81,.36,.40,Dark);for(double q:{x0+.05,x1-.05})b.box(q-.018,q+.018,0,.59,.20,.235,Dark);
                int g_=0;for(int row:{0,1}){const double y=row?.84:.624,z=row?.385:.215;for(double q=x0+.05;q<x1-.16;){
                    const double r=v.of(.045,.078),X=q+r,big=v.of(.85,1.2);const int kind_=int(v.of(0,4.999)),m=tea?glaze[int(v.of(0,4.999))]:metal_[int(v.of(0,2.999))];double wide=2*r;
                    const auto cone=[&](double a,double c,double ra,double rc,int m_){pot(y+a*big,y+c*big,X,z,ra,rc,m_);};
                    if(tea&&kind_==0){cone(0,.05,r*.65,r,m);cone(.05,.11,r,r*.6,m);cone(.11,.12,r*.62,r*.5,m);b.put(Oval,{X,y+.13*big,z},{.011,.011,.011},Dark);b.rod({X+r*.85,y+.045*big,z},{X+r*1.55,y+.105*big,z},.009,m);wide=2.6*r;}      // a teapot
                    else if(tea&&kind_==1){const int k=2+int(v.of(0,3.999));for(int l=0;l<k;++l)cone(.026*l,.026*l+.034,r*.55,r*.95,m);}      // bowls in a stack
                    else if(tea&&kind_==2){const int t[4]={Saffron,Rose,Indigo,Olive};b.drum(X,z,y,y+.13*big,r*.8,r*.8,t[int(v.of(0,3.999))]);b.drum(X,z,y+.13*big,y+.145*big,r*.84,r*.84,Bronze);}      // a tin of leaves
                    else if(tea&&kind_==3){const double R=std::min(.085,r*1.3);wide=2*R;b.drum(q+R,z,y,y+.06,.018,.018,m);b.drum(q+R,z,y+.06,y+.072,R,R,m);for(int g=0;g<5;++g)b.put(Oval,{q+R+(g?R*.55*sure::cos(1.571*g):0),y+(g?.092:.118),z+(g?R*.55*sure::sin(1.571*g):0)},{.034,.021,.028},v.odds(.5)?Timber:Saffron);}      // baking on a stand
                    else if(tea){cone(0,.10,r*.55,r*.8,m);cone(.10,.17,r*.8,r*.4,m);cone(.17,.20,r*.4,r*.5,m);}      // a jug
                    else{const int made=int(look-&lookOf(0))%5,k_=int(v.of(0,3.999));const double hi=.62+.38*big;      // WARES   what this house makes
                        const auto round_=[&](double a,double c,double ra,double rc,double rm,int m_){pot(y+a*hi,y+c*hi,X,z,ra,rc,m_,rm);};
                        const auto ringed=[&](double cx,double cy,double cz,double R,double thin,bool flat_,int m_){for(int s=0;s<14;++s){const double a0=s*pi/7,a1=(s+1)*pi/7;const auto on_=[&](double a)->P{return flat_?P{cx+R*sure::cos(a),cy,cz+R*sure::sin(a)}:P{cx+R*sure::cos(a),cy+R*sure::sin(a),cz};};b.rod(on_(a0),on_(a1),thin,m_);}};
                        if(made==0){
                            if(k_==0){const double w_=v.of(.07,.11),h_=v.of(.06,.10);wide=2*w_;b.box(q,q+2*w_,y,y+h_,z-.055,z+.055,Timber);b.box(q-.004,q+2*w_+.004,y+h_,y+h_+.012,z-.060,z+.060,Bark);b.box(q+w_-.010,q+w_+.010,y+h_-.018,y+h_+.004,z-.063,z-.055,Bronze);}      // a box with a lid
                            else if(k_==1){round_(0,.012,r*.45,r*.5,0,Bark);round_(.012,.075,r*.5,r*1.02,0,v.odds(.5)?Timber:Bark);}      // a turned bowl
                            else if(k_==2){for(int g=0;g<3;++g){const double h_=(.20-.035*g)*hi,x_=q+.055+.030*g;b.box(x_-.052,x_+.052,y+.002,y+h_,z+.030-.020*g,z+.040-.020*g,g%2?Bark:Timber);}wide=.17;}      // boards leaning one before the other
                            else{b.drum(X,z,y+.11*hi,y+.128*hi,r*1.05,r*1.05,Timber);for(int g=0;g<3;++g){const double a=g*2.0944+.4;b.rod({X+r*.85*sure::cos(a),y+.004,z+r*.85*sure::sin(a)},{X+r*.5*sure::cos(a),y+.112*hi,z+r*.5*sure::sin(a)},.008,Bark);}}}      // a small stool
                        else if(made==1){const int glaze_=glaze[int(v.of(0,4.999))];
                            if(k_==0){round_(0,.15,r*.60,r*.52,r*1.05,glaze_);round_(.15,.17,r*.50,r*.60,0,glaze_);}      // a jar
                            else if(k_==1){const int t=2+int(v.of(0,3.999));for(int l=0;l<t;++l)cone(.026*l,.026*l+.034,r*.55,r*.95,glaze_);}      // bowls in a stack
                            else if(k_==2){const double R=.075*hi;wide=2*R;b.rod({q+R,y+R+.004,z+.012},{q+R,y+R+.012,z+.024},R,glaze_);b.rod({q+R,y+R+.003,z+.008},{q+R,y+R+.004,z+.013},R*.62,glaze_==White?Bone:White);b.box(q+R-.04,q+R+.04,y,y+.012,z-.005,z+.05,Timber);}      // a plate on its stand
                            else{round_(0,.13,r*.52,r*.40,r*.86,glaze_);round_(.13,.19,r*.40,r*.52,0,glaze_);b.rod({X+r*.80,y+.05*hi,z},{X+r*1.12,y+.10*hi,z},.007,glaze_);b.rod({X+r*1.12,y+.10*hi,z},{X+r*.52,y+.165*hi,z},.007,glaze_);wide=2.3*r;}}      // a jug with its handle
                        else if(made==2){
                            if(k_==0){b.drum(X,z,y,y+.010,r*.9,r*.9,Dark);b.rod({X,y+.01,z},{X,y+.17*hi,z},.007,Dark);b.drum(X,z,y+.17*hi,y+.178*hi,r*.5,r*.5,Dark);b.drum(X,z,y+.178*hi,y+.178*hi+.07,.011,.011,Bone);}      // a candlestick
                            else if(k_==1){wide=.24;b.box(q,q+.24,y,y+.010,z-.075,z+.075,Bark);for(int g=0;g<4;++g){const double u=q+.035+.056*g;b.rod({u,y+.017,z-.055},{u,y+.017,z+.035},.0055,Cast);ringed(u,y+.017,z+.048,.013,.0045,true,Cast);}}      // hooks and keys laid out
                            else if(k_==2){const double R=.062*hi;wide=2*R+.02;for(int s=0;s<11;++s){const double a0=-.9+s*4.94/11,a1=-.9+(s+1)*4.94/11;b.rod({q+R+.01+R*sure::cos(a0),y+R+.01+R*1.08*sure::sin(a0),z},{q+R+.01+R*sure::cos(a1),y+R+.01+R*1.08*sure::sin(a1),z},.009,g_%2?Dark:Cast);}b.box(q+R-.03,q+R+.05,y,y+.014,z-.02,z+.03,Timber);++g_;}      // a horseshoe on its block
                            else{const int t=3+int(v.of(0,2.999));for(int l=0;l<t;++l)ringed(X+v.of(-.006,.006),y+.008+.015*l,z+v.of(-.006,.006),r*(.95-.05*l),.0075,true,l%2?Dark:Cast);}}      // iron rings in a heap
                        else if(made==3){const int m_=v.odds(.6)?Saffron:Bone;
                            if(k_<2){const int t=2+int(v.of(0,2.999));for(int l=0;l<t;++l)for(int o_=0;o_<2;++o_)ringed(X,y+.013+.024*l,z,r*(1.02-.34*o_),.013,true,l==1&&t>2?Bone:m_);}      // a coil of line
                            else if(k_==2){b.put(Oval,{X,y+r*.8,z},{r*.85,r*.8,r*.85},m_);ringed(X,y+r*.8,z,r*.86,.004,false,Bark);}      // a ball of twine
                            else{b.drum(X,z,y,y+.010,r*.8,r*.8,Timber);b.drum(X,z,y+.010,y+.13*hi,r*.45,r*.45,m_);b.drum(X,z,y+.13*hi,y+.14*hi,r*.8,r*.8,Timber);}}      // a reel of cord
                        else{const int m_=v.odds(.7)?Copper:Bronze;
                            if(k_==0){round_(0,.10,r*.80,r*.55,r*1.05,m_);round_(.10,.115,r*.50,r*.30,0,m_);b.put(Oval,{X,y+.122*hi,z},{.010,.010,.010},Dark);b.rod({X+r*.9,y+.045*hi,z},{X+r*1.6,y+.105*hi,z},.009,m_);b.rod({X-r*.6,y+.10*hi,z},{X-r*.3,y+.17*hi,z},.005,Dark);b.rod({X-r*.3,y+.17*hi,z},{X+r*.3,y+.17*hi,z},.007,Bark);b.rod({X+r*.3,y+.17*hi,z},{X+r*.6,y+.10*hi,z},.005,Dark);wide=2.7*r;}      // a kettle
                            else if(k_==1){const int t=2+int(v.of(0,1.999));for(int l=0;l<t;++l)cone(.030*l,.030*l+.055,r*(.92-.10*l),r*(1.-.10*l),m_);b.rod({X+r*.95,y+.045,z},{X+r*.95+.11,y+.060,z},.006,Dark);wide=2*r+.10;}      // pans, one in the other
                            else if(k_==2){round_(0,.15,r*.62,r*.45,r,m_);round_(.15,.175,r*.45,r*.62,0,m_);}      // a vessel
                            else{const double R=.07*hi;wide=2*R;b.rod({q+R,y+R+.004,z+.016},{q+R,y+R+.010,z+.024},R,m_);b.rod({q+R,y+R+.003,z+.012},{q+R,y+R+.004,z+.017},R*.7,m_==Copper?Bronze:Copper);b.box(q+R-.035,q+R+.035,y,y+.012,z-.005,z+.05,Timber);}}}      // a beaten dish on its stand
                    q+=wide+(v.odds(.22)?v.of(.10,.24):v.of(.02,.06));}}}}
        if(use==Study)for(int i=0;i<n;++i){const double x=bay*i;
            for(int j=0;j<5;++j)shelf(x+.12,x+2.1,.2+.46*j,D-.32,D-.02,j==3);for(double q:{.1,2.12})put(x+q-.025,x+q+.025,0,2.5,D-.33,D-.01,Timber,.008);put(x+.5,x+2.3,.71,.75,1.4,2.2,Timber,.03);for(double q:{.6,2.2})put(x+q-.03,x+q+.03,0,.71,1.45,2.15,Dark,.01);chair(x+1.4,2.55,0,Olive);r.seat.push_back({{x+1.4,0,2.52},{0,0,-1},11});b.box(x+.8,x+1.1,.75,.756,1.6,1.82,Bone);b.box(x+1.2,x+1.48,.75,.79,1.55,1.75,Indigo);table(x+2.05,1.65,.75,420,Bronze);put(x+1.35,x+1.95,.92,1.28,1.93,1.96,Dark,.01);b.rod({x+1.65,.75,1.96},{x+1.65,.95,1.96},.015,Dark);strip(x+.7,x+2.1,2.35,1.9,2200);if(i%2)plant(x+2.9,.6);}
        if(use==Cabin)for(int i=0;i<n;++i){const double x=bay*i;                                   // a ship's cabin: bunk, folding table, lockers
            put(x+.1,x+2.,.35,.48,1.55,2.35,Bone,.05);put(x+.08,x+2.02,0,.35,1.5,2.38,Plate,.02);pillow(x+.35,.54,1.95,.18,.09,.3,Wool);put(x+.9,x+2.,.44,.53,1.52,2.36,Saffron,.05);put(x+.1,x+2.,1.75,2.3,1.95,2.38,Coat,.04);for(int k:{0,1})b.put(Oval,{x+.55+.95*k,1.82,1.93},{.05,.02,.02},Bronze);put(x+2.3,x+3.2,.72,.75,1.2,2.3,Plate,.03);b.rod({x+2.75,0,1.7},{x+2.75,.72,1.7},.03,Dark);cup(x+2.6,.75,1.5,Coat);b.drum(x+2.8,1.,0,.45,.17,.17,Dark);lamp({x+1.05,1.72,2.05},.02,160,warm,1);lamp({x+2.,2.74,1.2},.05,650,soft_,0);b.drum(x+2.,1.2,2.78,high,.12,.12,Bronze);}
        if(look&&shopGoods()){Dice v(uint64_t(n*131+use*17+(std::max(goods,-1)+1)*7)+uint64_t(look->flux*1000)*4099);const int tint[6]={Indigo,Saffron,Olive,Rose,Bone,Rust};bool clock=!v.odds(.35);const bool frames=v.odds(.4);int hung=0;
            for(int e:{0,1}){const auto on_=[&](double a0,double a1,double y0,double y1,double z0,double z1,int m){if(e)b.box(w-a1,w-a0,y0,y1,z0,z1,m);else b.box(a0,a1,y0,y1,z0,z1,m);};const auto X=[&](double a){return e?w-a:a;};
                for(double z=.55+1.2*v.of(0,1);z<D-1.7;){if(hung>=3||v.odds(.45)){z+=v.of(.5,1.1);continue;}int what=int(v.of(0,5.999));if(what<=1&&!frames)what=5;if(what==4&&clock)what=5;++hung;
                    if(what<=1){const double hz=v.of(.16,.34),hy=v.of(.15,.30),y=v.of(1.62,1.78);on_(0,.025,y-hy,y+hy,z,z+2*hz,v.odds(.6)?Timber:Dark);on_(.02,.029,y-hy+.03,y+hy-.03,z+.03,z+2*hz-.03,Bone);const double h1=v.of(.3,.7);on_(.025,.032,y-hy+.06,y-hy+.06+(2*hy-.12)*h1,z+.06,z+2*hz-.06,tint[int(v.of(0,5.999))]);on_(.025,.032,y-hy+.06+(2*hy-.12)*h1,y+hy-.06,z+.06,z+2*hz-.06,tint[int(v.of(0,5.999))]);z+=2*hz+v.of(.18,.6);}
                    else if(what==2){on_(0,.03,1.35,2.05,z,z+.62,Timber);on_(.025,.034,1.39,2.01,z+.04,z+.58,Dark);for(int k=0;k<6;++k){on_(.03,.037,1.90-.085*k,1.918-.085*k,z+.08,z+.08+v.of(.18,.30),Bone);on_(.03,.037,1.90-.085*k,1.918-.085*k,z+.47,z+.54,Bone);}z+=.62+v.of(.2,.6);}
                    else if(what==3){on_(0,.03,1.66,1.74,z,z+1.0,Timber);for(int k=0;k<5;++k){const double q=z+.1+.2*k;b.rod({X(.03),1.70,q},{X(.10),1.71,q},.009,Bronze);if(!v.odds(.6))continue;const int m=tint[int(v.of(0,5.999))];const double low=v.of(.78,1.02),h=v.of(.07,.09);b.loft(low,1.45,{X(.10),q,.055,h},{X(.09),q,.05,h*.95},m);b.loft(1.45,1.69,{X(.09),q,.05,h*.95},{X(.085),q,.025,.03},m);}z+=1.0+v.of(.2,.5);}
                    else if(what==5){const int kind_=int(v.of(0,2.999));      // no frame: a poster pinned up, a small board with cups or tins, a bundle of dried herbs or cords on a nail
                        if(kind_==0){const double w_=v.of(.38,.62),h_=w_*v.of(1.2,1.5),y0=v.of(1.15,1.35);const int a_=tint[int(v.of(0,5.999))],b_=tint[int(v.of(0,5.999))];on_(0,.004,y0,y0+h_,z,z+w_,a_);on_(.003,.006,y0+h_*.55,y0+h_*.9,z+w_*.12,z+w_*.88,b_);for(int k=0;k<3;++k)on_(.003,.006,y0+h_*(.12+.12*k),y0+h_*(.16+.12*k),z+w_*.12,z+w_*(.5+.35*v.of(0,1)),Dark);z+=w_+v.of(.3,.8);}
                        else if(kind_==1){const double w_=v.of(.5,.9),y0=v.of(1.45,1.75);on_(0,.16,y0,y0+.025,z,z+w_,Timber);for(double q=z+.07;q<z+w_-.06;q+=v.of(.11,.24)){const double r_=v.of(.03,.05);b.drum(X(.08),q,y0+.025,y0+.025+v.of(.06,.17),r_,r_,tint[int(v.of(0,5.999))]);}z+=w_+v.of(.3,.8);}
                        else{const double q=z+.1,y0=v.of(1.9,2.1);b.rod({X(0),y0,q},{X(.07),y0,q},.008,Dark);b.loft(y0-.45,y0-.02,{X(.07),q,.05,.085},{X(.06),q,.015,.02},Olive);z+=v.of(.5,1.);}}
                    else if(!clock){clock=true;const double y=2.05,q=z+.17;b.rod({X(0),y,q},{X(.045),y,q},.17,Dark);b.rod({X(.04),y,q},{X(.05),y,q},.15,White);for(int k=0;k<12;++k){const double c=sure::cos(k*pi/6),r_=sure::sin(k*pi/6);b.rod({X(.049),y+.125*c,q+.125*r_},{X(.054),y+.125*c,q+.125*r_},.007,Dark);}b.rod({X(.053),y,q},{X(.053),y+.10,q+.04},.005,Dark);b.rod({X(.053),y,q},{X(.053),y+.03,q-.065},.007,Dark);z+=.34+v.of(.2,.6);}
                    else z+=.35;}}
            if(use!=Craft&&v.odds(.4))for(int i=0;i<1;++i)picture(bay*i+1.1,2.66,v.of(.45,.85),.10,tint[int(v.of(0,5.999))]);}
        if(look&&shopLamps()&&use==Tea&&goods<0){Dice v(uint64_t(n*37+11)+uint64_t(look->flux*1000)*7919);const int tone[5]={Copper,Bone,Clay,look->lower,Bronze};for(int e:{0,1}){const double z0=.5,z1=D-1.6;b.box(e?w-.24:0,e?w:.24,2.16,2.185,z0,z1,Timber);for(double z=z0+.12;z<z1-.12;){const double q=v.of(.05,.095),h=v.of(.10,.27),X=e?w-.12:.12;if(v.odds(.8)){const int m=tone[int(v.of(0,4.999))];if(v.odds(.5))b.drum(X,z,2.185,2.185+h,q,q,m);else pot(2.185,2.185+h,X,z,q,q*.6,m);}z+=2*q+v.of(.03,.25);}}}
        if(look&&shopGoods()&&use==Craft){      // WORKSHOP
            const int trade=int(look-&lookOf(0))%5,plan=version&3;Dice v(uint64_t(n*173+29+plan*997)+uint64_t(look->flux*1000)*6151);static const int tints[5][4]={{Timber,Bark,Bone,Timber},{Clay,Bone,Clay,Olive},{Dark,Rust,Dark,Bronze},{Saffron,Bone,Olive,Bark},{Copper,Bronze,Copper,Plate}};
            const auto some=[&]{return tints[trade][int(v.of(0,3.999))];};const double pots=trade==1?.9:trade==4?.75:trade==0?.12:.35,cases=trade==0?.75:.4,mid=w*.5;const int wood=plan%2?Bark:Timber;
            const auto cask=[&](double x,double z,double r,double h,bool open){pot(0.,h,x,z,r*.86,r*.86,Timber,r);for(double q:{.07,.27,.73,.93}){const double e_=2*q-1,wide=r*std::sqrt(1-(1-.86*.86)*e_*e_)+.005;b.drum(x,z,h*q-.018,h*q+.018,wide,wide,Dark);}
                if(open)for(int k=0;k<5;++k){const double a=k*1.31+v.of(0,.5),q=r*.45;b.rod({x+q*.3*sure::cos(a),h-.05,z+q*.3*sure::sin(a)},{x+q*sure::cos(a),h+v.of(.25,.6),z+q*sure::sin(a)},.012+.01*v.of(0,1),k%2?Timber:Bark);}else b.drum(x,z,h,h+.012,r*.78,r*.78,Bark);};
            int tubs=0;const auto store=[&](double x,double z,double r,double h,bool open){      // what stands about: a cask only where the trade needs one
                if(trade==1||((trade==2||trade==3)&&!tubs++)){cask(x,z,r,h,open);return;}
                if(trade==0){double y=0;const int pile=4+int(v.of(0,4.99));for(int k=0;k<pile;++k){const double t=v.of(.03,.075),l=r*v.of(.8,1.45),u=r*v.of(.22,.45),dx=v.of(-.05,.05),dz=v.of(-.05,.05);const bool turn=k%2;put(x+dx-(turn?u:l),x+dx+(turn?u:l),y,y+t,z+dz-(turn?l:u),z+dz+(turn?l:u),k%3==1?Bark:Timber,.004);y+=t;}}      // offcuts, crosswise
                else if(trade==2){for(int e:{-1,1}){b.box(x+e*r-.012,x+e*r+.012,0,.38,z-r*.8,z+r*.8,wood);b.box(x-r,x+r,0,.38,z+e*r*.8-.012,z+e*r*.8+.012,wood);}for(int k=0;k<16;++k)b.put(Oval,{x+v.of(-.8,.8)*r,.30+v.of(0,.07),z+v.of(-.6,.6)*r},{v.of(.04,.075),v.of(.03,.055),v.of(.04,.07)},Dark);b.box(x-r,x+r,.02,.29,z-r*.8,z+r*.8,Dark);}      // the coal bin
                else if(trade==3){const int turns=3+int(v.of(0,2.99));for(int k=0;k<turns;++k){const double y=.032+.052*k,R_=r*.85+v.of(-.012,.012);for(int s=0;s<14;++s){const double c0=s*pi/7,c1=(s+1)*pi/7;b.rod({x+R_*sure::cos(c0),y,z+R_*sure::sin(c0)},{x+R_*sure::cos(c1),y,z+R_*sure::sin(c1)},.027,k%3==1?Bone:Saffron);}}}
                else{double y=0;for(int k=0;k<3;++k){const double R_=r*(.95-.13*k);pot(y,y+.17,x+v.of(-.02,.02),z+v.of(-.02,.02),R_*.55,R_,k%2?Bronze:Copper,R_*.86);y+=.085;}}};      // bowls set in each other
            // things of the trade in a row on a board: from a to c along x or z, the board's top y, room above, middle of the board q
            const auto row=[&](bool deep,double a,double c,double y,double free_,double q,double half){if(v.odds(.22)){const double keep=v.of(.35,.65)*(c-a);if(v.odds(.5))c=a+keep;else a=c-keep;}      // LIVED   a half empty board
                const auto at=[&](double along,double across)->P{return deep?P{across,0,along}:P{along,0,across};};
                for(double s=a+v.of(0,.10);s<c-.07;s+=v.odds(.3)?v.of(.16,.42):v.of(.03,.12)){const double A0=v.of(.035,.115),h0=std::min(free_,v.of(.06,.30));const int m=some(),many=1+int(v.of(0,A0<.06?5.99:2.99));const double what=v.of(0,1);const bool pots_=what<pots,case_=!pots_&&v.odds(cases);double back=v.of(-.30,.30)*half;
                    for(int k=0;k<many&&s+2*A0<c;++k){const double A=A0*v.of(.92,1.06),h=h0*v.of(.94,1.04),B=std::min(A,half*.85),o=q+std::clamp(back+v.of(-.12,.12)*half,-(half-B),half-B);const P p=at(s+A,o);
                        if(pots_){if(v.odds(.10)&&2*B<free_){const P e=at(s+A-.8*A,o),g=at(s+A+.8*A,o);b.rod({e.x,y+B*.8,e.z},{g.x,y+B*.8,g.z},B*.8,m);}      // lying on its side
                            else if(what<pots*.5){pot(y,y+h*.88,p.x,p.z,B*.62,B*.52,m,B);pot(y+h*.88,y+h,p.x,p.z,B*.50,B*.60,m);}else{const int nest=1+int(v.of(0,2.99));double top=y;for(int j=0;j<nest&&top+h*.6<y+free_;++j){pot(top,top+h*.6,p.x,p.z,B*.8,B,m);top+=h*.16+.012;}}}
                        else if(case_){double top=y;const int pile=1+int(v.of(0,2.6));for(int j=0;j<pile;++j){const double t=h*(pile>1?.32:.7),dx=v.of(-.012,.012),u=B*v.of(.80,.95),l=A*v.of(.85,.98);if(top+t>y+free_)break;put(p.x-(deep?u:l)+dx,p.x+(deep?u:l)+dx,top,top+t,p.z-(deep?l:u)-dx,p.z+(deep?l:u)-dx,(j+k)%3?wood:Timber,.006);top+=t;}}
                        else if(trade==0||trade==2){const P e=at(s+A*.4,o-half*.35),g=at(s+A*1.5,o+half*.45);const double r=.008+.10*A;b.rod({e.x,y+r,e.z},{g.x,y+std::min(free_,h)*.95,g.z},r,m);}      // leaning
                        else if(v.odds(.35)){const P e=at(s+.1*A,o),g=at(s+1.9*A,o);const double r=std::min(.05,h*.3);b.rod({e.x,y+r,e.z},{g.x,y+r,g.z},r,m);}else b.drum(p.x,p.z,y,y+h*.5,B,B,m);
                        s+=2*A+v.of(.002,.022);}}};
            // tools lying about: hammers, chisels, tongs, a box with handles standing in it
            const auto tools=[&](bool deep,double a,double c,double y,double q,double half){const double here=a+v.of(.30,.62)*(c-a);{const double X=deep?q:here,Z=deep?here:q;      // the piece in work
                    if(trade==0){put(X-(deep?.09:.38),X+(deep?.09:.38),y,y+.035,Z-(deep?.38:.09),Z+(deep?.38:.09),Timber,.004);for(int k=0;k<6;++k)b.rod({X+v.of(-.2,.2),y+.040,Z+v.of(-.2,.2)},{X+v.of(-.2,.2),y+.046,Z+v.of(-.2,.2)},.003,Bone);}else if(trade==1)b.put(Oval,{X,y+.05,Z},{.11,.06,.09},Clay);
                    else if(trade==2)b.rod({X-(deep?.02:.33),y+.013,Z-(deep?.33:.02)},{X+(deep?.02:.33),y+.013,Z+(deep?.33:.02)},.012,Rust);else if(trade==3)for(int k=0;k<4;++k)b.rod({X-(deep?.04*k-.06:.26),y+.014,Z-(deep?.26:.04*k-.06)},{X+(deep?.05*k-.07:.26),y+.014,Z+(deep?.26:.05*k-.07)},.013,k%2?Bone:Saffron);else pot(y,y+.12,X,Z,.07,.15,Copper,.125);}
                for(double s=a+.06;s<c-.2;s+=v.of(.09,.20)+.75*std::abs(s-here)*v.of(.4,1.3)){if(std::abs(s-here)<.10&&trade!=0)continue;const double o=q+v.of(-.55,.55)*half,g=v.of(-.6,.6),L=v.of(.09,.16),cx=deep?o:s,cz=deep?s:o,ux=sure::cos(g),uz=sure::sin(g);const int what=int(v.of(0,4.999));const P e{ux*L,0,uz*L};
                    if(what==0){b.rod({cx-e.x,y+.016,cz-e.z},{cx+e.x,y+.016,cz+e.z},.012,Timber);b.rod({cx+e.x-uz*.05,y+.024,cz+e.z+ux*.05},{cx+e.x+uz*.05,y+.024,cz+e.z-ux*.05},.021,Dark);}else if(what==1){b.rod({cx-e.x,y+.012,cz-e.z},{cx,y+.012,cz},.013,Timber);b.rod({cx,y+.010,cz},{cx+e.x,y+.006,cz+e.z},.006,Bronze);}
                    else if(what==2){b.rod({cx-e.x,y+.009,cz-e.z},{cx+e.x,y+.009,cz+e.z+.03},.006,Dark);b.rod({cx-e.x,y+.009,cz-e.z+.05},{cx+e.x,y+.009,cz+e.z},.006,Dark);}else if(what==3){b.drum(cx,cz,y,y+.10,.045,.045,Timber);for(int k=0;k<4;++k)b.rod({cx+.02*sure::cos(k*1.6),y+.02,cz+.02*sure::sin(k*1.6)},{cx+.05*sure::cos(k*1.6),y+v.of(.17,.26),cz+.05*sure::sin(k*1.6)},.006,k%2?Timber:Dark);}
                    else put(cx-.09,cx+.09,y,y+v.of(.05,.11),cz-.06,cz+.06,some(),.006);}};
            const auto bench=[&](bool deep,double x0,double x1,double z0,double z1){put(x0,x1,.82,.90,z0,z1,wood,.015);for(double X:{x0+.07,x1-.07})for(double Z:{z0+.07,z1-.07})b.box(X-.04,X+.04,0,.82,Z-.04,Z+.04,wood);put(x0+.06,x1-.06,.20,.235,z0+.06,z1-.06,wood,.006);
                const double q=deep?(x0+x1)*.5:(z0+z1)*.5,half=(deep?x1-x0:z1-z0)*.5;row(deep,(deep?z0:x0)+.14,(deep?z1:x1)-.14,.235,.45,q,half*.7);tools(deep,(deep?z0:x0)+.05,(deep?z1:x1)-.45,.90,q,half);const double X=deep?q:x1-.24,Z=deep?z1-.24:q;put(X-.09,X+.09,.90,1.0,Z-.07,Z+.07,Dark,.01);b.rod({X-.12,.96,Z-.09},{X+.12,.96,Z-.09},.010,Dark);};      // the vice at its end
            const auto shelves=[&](bool deep,double a,double c,double q,double half,double top){for(double s=a;s<=c+.01;s+=(c-a)/std::max(1.,std::round((c-a)/1.1)))deep?put(q-half,q+half,0,top,s-.016,s+.016,wood,.005):put(s-.016,s+.016,0,top,q-half,q+half,wood,.005);
                for(double y=.14+.10*v.of(0,1);y<top-.1;y+=v.of(.36,.50)){deep?put(q-half,q+half,y,y+.028,a,c,wood,.005):put(a,c,y,y+.028,q-half,q+half,wood,.005);row(deep,a+.05,c-.05,y+.028,.29,q,half);}};
            const auto litter=[&](double X,double Z){for(int k=0;k<9;++k){const double qx=X+v.of(-.8,.8),qz=Z+v.of(-.6,.6),s=v.of(.010,.030);b.box(qx-s*2,qx+s*2,0,.004+s*.25,qz-s,qz+s,trade==1||trade==3?Bone:trade==0?Timber:some());}};
            // a brick hearth with glowing coals under a hood; the coals are real small lamps
            const auto hearth=[&](double X,double Z,double hx,double hz){put(X-hx,X+hx,0,.66,Z-hz,Z+hz,Tuff,.02);put(X-hx-.03,X+hx+.03,.66,.72,Z-hz-.03,Z+hz+.03,Slab,.02);for(int k=0;k<9;++k)b.put(Oval,{X+v.of(-.55,.55)*hx,.735,Z+v.of(-.5,.5)*hz},{.055,.035,.05},Dark);for(int k=0;k<3;++k){const double size_[3]={.050,.034,.042};lamp({X+(k-1)*.115+v.of(-.02,.02),.752,Z+v.of(-.09,.09)},size_[(k+n)%3],trade==2?300:120,P{1.,.33,.05},1);}for(int k=0;k<14;++k){const double a_=k*.449+v.of(-.15,.15),q_=v.of(.62,.95);b.put(Oval,{X+hx*.62*q_*sure::cos(a_),.742,Z+hz*.62*q_*sure::sin(a_)},{v.of(.030,.052),v.of(.020,.036),v.of(.030,.050)},Dark);}
                b.loft(1.72,2.30,{X,Z,hx+.05,hz+.05,.03},{X,Z,.20,.20,.03},Dark);b.box(X-.17,X+.17,2.30,high,Z-.17,Z+.17,Dark);};
            const auto big=[&](double X,double Z){litter(X,Z);
                if(trade==0)for(int k=0;k<9;++k){const double q=v.of(0,6.28),d_=v.of(.35,1.1),x_=X+d_*sure::cos(q),z_=Z+.7*d_*sure::sin(q),R_=v.of(.018,.034),turn=v.of(0,6.28);P old;for(int s=0;s<=4;++s){const double a=turn+s*1.15,rr=R_*(1-.12*s);const P at{x_+rr*sure::cos(a),.006+rr*(1+sure::sin(a)),z_+.012*s};if(s)b.rod(old,at,.004,Timber);old=at;}}      // curled shavings
                if(trade==0){for(double e:{-.62,.62}){for(double s:{-.20,.20}){b.rod({X+e-.09,.02,Z+s},{X+e,.60,Z+s*.55},.022,Timber);b.rod({X+e+.09,.02,Z+s},{X+e,.60,Z+s*.55},.022,Timber);}b.box(X+e-.035,X+e+.035,.59,.67,Z-.27,Z+.27,Timber);}
                    double y=.67;for(int k=0;k<5;++k){const double s=v.of(-.05,.05),h=v.of(.025,.05),wide=v.of(.11,.22);b.box(X-1.0-v.of(0,.15),X+1.0+v.of(0,.15),y,y+h,Z+s-wide,Z+s+wide,k%3==1?Bark:Timber);y+=h;}b.box(X-.10,X+.42,y,y+.004,Z-.04,Z+.08,Plate);b.box(X-.24,X-.10,y,y+.028,Z-.05,Z+.06,Bark);}      // boards on two trestles, a saw
                else if(trade==1){pot(.10,.19,X,Z,.37,.37,Bark,.38);b.drum(X,Z,.03,.60,.028,.028,Dark);b.drum(X,Z,.60,.635,.17,.17,Timber);for(double e:{-.40,.40}){b.box(X-.42,X+.42,.52,.57,Z+e-.03,Z+e+.03,Timber);for(double s:{-.39,.39})b.box(X+s-.03,X+s+.03,0,.52,Z+e-.03,Z+e+.03,Timber);}pot(.635,.92,X,Z,.085,.11,Clay,.15);
                    put(X+.60,X+1.05,0,.50,Z-.22,Z+.22,Timber,.02);b.put(Oval,{X+.82,.55,Z},{.17,.11,.15},Clay);for(int k=0;k<4;++k)pot(0.,v.of(.25,.55),X-.75-.02*k,Z-.45+.30*k,.09,.08,Clay,v.of(.12,.16));}      // kick wheel with a pot half made, clay on its block, drying jars
                else if(trade==2){hearth(X,Z+.25,.52,.40);const double x_=X-1.05,z_=Z-.05;pot(0.,.50,x_,z_,.25,.21,Bark,.225);b.box(x_-.15,x_+.15,.50,.55,z_-.09,z_+.09,Dark);b.box(x_-.075,x_+.075,.55,.66,z_-.05,z_+.05,Dark);b.box(x_-.21,x_+.15,.66,.76,z_-.06,z_+.06,Dark);for(int k=0;k<5;++k)b.rod({x_+.15+.045*k,.715+.004*k,z_},{x_+.198+.045*k,.719+.004*k,z_},.044-.008*k,Dark);b.rod({x_-.10,.785,z_-.02},{x_-.02,.785,z_+.24},.013,Timber);b.box(x_-.15,x_-.05,.762,.808,z_-.05,z_-.005,Dark);
                    pot(0.,.33,X+.78,Z-.05,.13,.17,Dark);b.drum(X+.78,Z-.05,.29,.31,.155,.155,Indigo);}      // forge, anvil on its block with the hammer, a bucket of water
                else if(trade==3){for(double e:{-.27,.27}){b.rod({X+e,.02,Z-.24},{X+e,.56,Z},.025,Timber);b.rod({X+e,.02,Z+.24},{X+e,.56,Z},.025,Timber);b.rod({X+e*.78-.012,.56,Z},{X+e*.78+.012,.56,Z},.40,Timber);}b.rod({X-.33,.56,Z},{X+.33,.56,Z},.022,Dark);for(int k=0;k<9;++k)b.rod({X-.19+.042*k,.56,Z},{X-.150+.042*k,.56,Z},.27+(k%2?.006:0),Saffron);
                    for(int k=0;k<5;++k){const double y=.035+.055*k;for(int s=0;s<16;++s){const double a0=s*pi/8,a1=(s+1)*pi/8,R_=.24+(k%2)*.012;b.rod({X-.85+R_*sure::cos(a0),y,Z+R_*sure::sin(a0)},{X-.85+R_*sure::cos(a1),y,Z+R_*sure::sin(a1)},.028,k==2?Bone:Saffron);}}}      // rope on a great spool, a coil on the floor
                else{hearth(X,Z+.15,.46,.40);pot(.80,1.18,X,Z+.15,.20,.34,Copper,.32);b.drum(X,Z+.15,1.175,1.195,.35,.35,Bronze);const double x_=X-1.0;pot(0.,.52,x_,Z,.20,.18,Bark);pot(.52,.84,x_,Z,.13,.22,Copper,.20);b.drum(x_,Z,.838,.852,.225,.225,Bronze);b.rod({x_+.12,.87,Z-.05},{x_+.36,.90,Z+.1},.013,Timber);}};      // a cauldron over the coals, another on the block being hammered
            // the long walk: twisting wheel, strands down the room, the sled at the far end
            const auto walk=[&](bool right){const auto X=[&](double q){return right?w-q:q;};const double z0=.75,z1=D-1.45;b.rod({X(.42),.95,z0-.05},{X(.42),.95,z0+.02},.34,Timber);b.rod({X(.42),.95,z0-.09},{X(.42),.95,z0+.10},.05,Dark);for(double e:{-.22,.22})b.rod({X(.42+e),.0,z0},{X(.42),.95,z0},.03,Timber);
                put(right?w-.75:.10,right?w-.10:.75,.10,.16,z1-.35,z1+.35,wood,.01);b.box(X(.42)-.04,X(.42)+.04,.16,1.10,z1-.05,z1+.05,wood);for(int k=0;k<4;++k)b.rod({X(.36+.04*k),.95+(k%2?.05:-.05),z0+.03},{X(.42),.95,z1-.05},.009,k%2?Saffron:Bone);const double zm=(z0+z1)*.5;b.box(X(.42)-.03,X(.42)+.03,0,.90,zm-.03,zm+.03,wood);b.box(X(.42)-.16,X(.42)+.16,.88,.92,zm-.03,zm+.03,wood);};
            const auto stand=[&](double X,double Z,double lx,double lz){const double q=std::sqrt(lx*lx+lz*lz);r.seat.push_back({{X,0,Z},{lx/q,0,lz/q},2});};
            const auto poles=[&](bool right,double z0,double z1){const auto X=[&](double q){return right?w-q:q;};const int many=trade==0?11:trade==2?8:2+int(v.of(0,2.999));double z=z0,lean=v.of(-.10,.10);for(int k=0;k<many&&z<z1;++k){if(v.odds(.3)){z+=v.of(.10,.30);lean=v.of(-.22,.22);}const double thick=v.of(.010,.030),h=v.odds(.35)?v.of(.55,1.0):v.of(1.3,2.25),foot=thick+.03+h*v.of(.10,.24);
                    b.rod({X(foot),thick*.6,z},{X(thick+.024),h,z+lean*h+v.of(-.04,.04)},thick,trade==2?(k%3==1?Rust:Dark):trade==4?Bronze:k%3?Timber:Bark);z+=thick*2+v.of(.012,.075);}};
            const auto coil=[&](bool right,double q){const double y=v.of(1.62,1.85);const auto X=[&](double a){return right?w-a:a;};const int m=trade==2||trade==4?Dark:Saffron;const double thin=m==Dark?.006:.012;b.box(std::min(X(0),X(.028)),std::max(X(0),X(.028)),y-.06,y+.06,q-.025,q+.025,Timber);b.rod({X(.02),y,q},{X(.135),y+.012,q},.011,Bronze);b.rod({X(.135),y+.012,q},{X(.145),y+.05,q},.011,Bronze);
                for(int k=0;k<6;++k){const double R_=.150+v.of(-.014,.014),x_=.034+thin+.015*k,cy=y+.010-R_+v.of(-.004,.004);for(int s=0;s<16;++s){const double a0=s*pi/8,a1=(s+1)*pi/8;b.rod({X(x_),cy+R_*sure::cos(a0),q+R_*sure::sin(a0)},{X(x_),cy+R_*sure::cos(a1),q+R_*sure::sin(a1)},thin,m);}}
                for(double a:{1.7,3.3,4.7}){const double cy=y-.14;b.rod({X(.03),cy+.15*sure::cos(a),q+.15*sure::sin(a)},{X(.12+thin),cy+.15*sure::cos(a),q+.15*sure::sin(a)},.026,m==Dark?Bronze:Bark);}};
            const double bx=plan==0?mid:plan==1?w-1.:plan==2?(n>1?w-1.55:w-1.25):1.30,bz=plan==0?1.95:plan==1?1.75:plan==2?(n>1?2.35:3.35):2.20;const bool fire=trade==2||trade==4;r.trade=trade;r.big={bx,0,bz+(trade==2?.25:trade==4?.15:0)};
            Dice u(uint64_t(n*7919+trade*271+plan*31)+977);const int means=(plan+trade+n)%3;      // 0: bare bulbs, 1: iron shades, 2: glass
            const auto cap=[&](double from,double top,double wide){r.lamp.back().capY=from;r.lamp.back().capTop=top;r.lamp.back().capR=wide;};
            const auto hang=[&](double x,double z,double y,double flux,int kind){if(fire)for(int k=0;k<2;++k)if(std::abs(x-r.big.x)<.85&&std::abs(z-r.big.z)<.85)x=k?r.big.x+.95:x<r.big.x&&r.big.x>1.3?r.big.x-.95:r.big.x+.95;x=std::clamp(x,.32,w-.32);const P dim{1.,.69,.40};
                if(kind==2){pendant(x,z,y,flux,warm,Copper);return;}b.rod({x,high,z},{x,y+.15,z},.006,Dark);b.drum(x,z,high-.03,high,.05,.05,Dark);
                if(kind==1){b.dome(x,z,y-.06,y+.16,.2,.22,.008,plan%2?Olive:Dark);lamp({x,y,z},.045,flux,warm,0);r.lamp.back().rimY=y-.06;r.lamp.back().rimR=.192;}
                else if(kind==0){b.drum(x,z,y+.095,y+.16,.017,.017,Dark);lamp({x,y,z},.034,flux,dim,0);cap(y+.095,y+.16,.017);}
                else{b.box(x-.085,x+.085,y-.135,y-.115,z-.085,z+.085,Dark);pot(y+.10,y+.19,x,z,.10,.03,Dark);for(int e:{-1,1})for(int s:{-1,1})b.rod({x+.075*e,y-.12,z+.075*s},{x+.075*e,y+.10,z+.075*s},.005,Dark);b.drum(x,z,y-.115,y-.04,.018,.018,Bone);lamp({x,y,z},.030,flux,dim,0);cap(y+.10,y+.19,.11);}};
            // the ground plans; the door stays free at the back on the right (x over w - 1.25, z over 3.9)
            if(plan==0){big(mid,1.95);bench(true,.08,.72,1.35,3.75);shelves(false,.12,w-1.35,D-.20,.17,2.05);poles(true,1.3,3.3);stand(trade==2||trade==4?mid-1.05:mid,trade==2||trade==4?2.55:2.75,0,-1);if(n>1)bench(false,w-1.95,w-.55,2.75,3.40);}
            else if(plan==1){big(w-1.0,1.75);bench(false,.45,w-1.45,2.95,3.60);shelves(false,.12,w-1.35,D-.20,.17,1.35);shelves(true,.95,2.55,.19,.16,1.95);stand(1.45,3.95,0,-1);if(trade==3)walk(true);else poles(true,2.6,3.7);if(n>1)store(w*.42,1.35,.29,.86,true);}
            else if(plan==2){bench(false,.50,std::min(2.7,w-.9),1.40,2.02);stand(1.35,2.38,0,-1);big(n>1?w-1.55:w-1.25,n>1?2.35:3.35);if(trade==3)walk(false);else poles(false,2.5,4.4);shelves(true,2.75,3.75,w-.19,.16,1.95);shelves(false,.90,w-1.35,D-.20,.17,.95);}
            else{if(trade==3)walk(true);else bench(true,w-.72,w-.08,.95,3.55);big(1.30,2.20);stand(trade==2||trade==4?.35:1.30,trade==2||trade==4?2.75:3.05,.15,-1);shelves(false,.12,w*.45,D-.20,.17,2.05);for(int k=0;k<3;++k)store(w*.45+.45+.50*k*.9,D-.36,v.of(.20,.25),v.of(.55,.85),k==1);if(n>1)bench(false,mid+.1,w-1.4,2.75,3.38);}
            for(int e:{0,1})for(int k=0;k<(trade==3?3:trade==0?0:1);++k)if(v.odds(.65))coil(e,.45+.42*k);
            for(int i=0;i<n;++i){const double x=bay*i,s=v.of(0,.5);      // behind each pane: finished work on a low board; casks; two hanging lamps; a rail with work hanging from it
                if(!(plan==3&&i==n-1)&&!(trade==3&&(plan==2&&i==0||plan&1&&i==n-1))){put(x+.35+s,x+1.85+s,.40,.44,.34,.80,wood,.01);for(double e:{.43,1.77})for(double z:{.40,.74})b.box(x+s+e-.025,x+s+e+.025,0,.40,z-.025,z+.025,Dark);row(false,x+.42+s,x+1.80+s,.44,.34,.57,.18);}
                if(v.odds(.45))store(x+2.75+v.of(-.1,.15),.62,v.of(.22,.29),v.of(.55,.90),v.odds(.5));if(v.odds(.35))put(x+2.1,x+2.45,0,v.of(.25,.40),.45,.80,v.odds(.5)?Timber:Bark,.01);
                const double x0_=x+1.0+v.of(-.1,.1),x1_=x+2.45+v.of(-.1,.1);const int near_=std::clamp(int(bx/bay),0,n-1);static const double lumen[3]={760,1250,1350};
                if(fire){hang(x1_,3.30+u.of(-.25,.25),u.of(1.92,2.20),900,means);if(i==near_||n==1)hang(x0_,1.25+u.of(-.2,.3),u.of(1.85,2.05),420,3);else if(u.odds(.6))hang(x0_,1.5+u.of(-.2,.3),u.of(1.95,2.2),620,means);}
                else if(trade==1&&i==near_){hang(bx+.12,bz+.05,1.58,820,1);hang(std::abs(x1_-bx)<.7?x0_:x1_,3.35,u.of(2.0,2.25),lumen[means],means);}
                else{hang(x0_,1.35+u.of(-.25,.35),u.of(1.90,2.24),lumen[means],means);hang(x1_,3.25+u.of(-.35,.35),u.of(1.90,2.24),lumen[means],means);}
                if(v.odds(.7)){const double zr=2.45+v.of(-.15,.15);b.rod({x+.5,2.56,zr},{x+2.9,2.56,zr},.022,trade==0||trade==3?Timber:Dark);for(double q:{.6,2.8})b.rod({x+q,2.56,zr},{x+q,high,zr},.010,Dark);
                    for(double q=x+.75;q<x+2.75;q+=v.of(.20,.52)){if(v.odds(.2)||(trade!=0&&trade!=1&&trade!=3&&std::abs(q-(plan==0?mid:plan==1?w-1.:plan==2?w-1.55:1.3))<.7))continue;const double y=2.46-v.of(0,.05),a=v.of(.055,.11);b.rod({q,2.56,zr},{q,y,zr},.005,Dark);if(trade==3||(trade==2&&v.odds(.4))){for(int s_=0;s_<12;++s_){const double c0=s_*pi/6,c1=(s_+1)*pi/6;b.rod({q+a*sure::sin(c0),y-a*1.4+a*1.4*sure::cos(c0),zr},{q+a*sure::sin(c1),y-a*1.4+a*1.4*sure::cos(c1),zr},trade==3?.018:.009,trade==3?Saffron:Dark);}}
                        else if(trade==0)b.box(q-.012,q+.012,y-v.of(.25,.50),y,zr-a*.7,zr+a*.7,Timber);else if(trade==2)b.rod({q,y,zr},{q+.01,y-v.of(.22,.45),zr},.011,Dark);else pot(y-a*1.5,y-a*.4,q,zr,a*.6,a,trade==1?Clay:Copper,a*.98);}}}
        }
        if(look&&shopGoods()&&goods>=0){      // a shop's side walls: a low rack with the shop's own wares along each, pictures stay free above it
            Dice v(uint64_t(n*211+goods*37+version*5)+uint64_t(look->flux*1000)*3571);const Ware* all=wares(goods);
            for(int e:{0,1}){const double z0=1.22,z1=e?D-1.70:D-2.45,deep_=.30;const auto X=[&](double q){return e?w-q:q;};const auto slab=[&](double y,double h){put(e?w-deep_:.02,e?w-.02:deep_,y,y+h,z0,z1,Timber,.005);};
                slab(.10,.03);slab(.47,.03);slab(.83,.035);for(double z:{z0+.02,z1-.02,(z0+z1)*.5})put(e?w-deep_+.01:.02,e?w-.02:deep_-.01,0,.83,z-.014,z+.014,Timber,.004);
                for(double y:{.13,.50,.865}){const double free_=y>.8?.30:.31;for(double z=z0+.06;z<z1-.08;){const Ware& q=all[int(v.of(0,3.999))];const double big=v.of(.72,1.4);const int many=1+int(v.of(0,q.a<.03?11.99:4.99)),tone=int(v.of(0,2.999));
                    for(int k=0;k<many;++k){const double A=q.a*big*(q.a<.03?v.of(.7,1.5):v.of(.95,1.05)),H=std::min(q.h*big,free_*.47),B=std::min(q.b*std::min(big,1.2),.125);if(z+2*A>z1-.04)break;const double c=z+A,xx=X(.165+v.of(-.012,.012));z+=2*A+(q.a<.03?.002:v.of(.006,.035));if(v.odds(.08))continue;const int m=q.m[tone];
                        if(q.form==0)b.box(xx-B,xx+B,y,y+2*H*.97,c-A*.96,c+A*.96,m);else if(q.form==1)b.put(Oval,{xx,y+H,c},{B,H,A},m);else if(q.form==2)b.drum(xx,c,y,y+2*H,A,A,m);else b.rod({xx-B,y+H,c},{xx+B,y+H,c},H,m);}
                    z+=v.odds(.3)?v.of(.10,.34):v.of(.02,.07);}}}}
        if(kind&&kind->fill){Tools t{b,high,put,pillow,lamp,pendant,table,strip,shelf,chair,plant,cup,picture};kind->fill(t,d,n,w,D);}
        r.part=f.add(b.take());
    }

    // ---- light in a room
    // Straight from the lamps of one group to a point, past whatever stands between.
    // How far the shadow ray to lamp l has to go, and in "open" how much of the lamp the rim of its shade leaves free.
    static double toLamp(const Lamp& l,P p,P e,double t,double& open){
        const double all=t-l.r-.012;open=1;
        if(l.capR>0&&p.y>l.capTop+1e-4){const double k=(l.capY-p.y)/e.y,x=p.x+e.x*k-l.at.x,z=p.z+e.z*k-l.at.z,wide=l.r*k*t/-e.y,c=std::clamp((l.capR-std::sqrt(x*x+z*z))/wide,-1.,1.),q=std::sqrt(1-c*c);open=.5-(c*q+sure::atan2(c,q))/pi;return (l.capTop-p.y)/e.y*t-.02;}
        if(l.rimR<=0||p.y>=l.rimY-1e-4)return all;const double k=(l.rimY-p.y)/e.y,x=p.x+e.x*k-l.at.x,z=p.z+e.z*k-l.at.z,wide=l.r*k*t/e.y,c=std::clamp((l.rimR-std::sqrt(x*x+z*z))/wide,-1.,1.),q=std::sqrt(1-c*c);
        open=.5+(c*q+sure::atan2(c,q))/pi;return k*t-.02;}
    P direct(const Room& r,P p,P n,int g,const Party* party=nullptr)const{P s;for(const Lamp& l:r.lamp)if(l.group==g){const P e=l.at-p;const double t=e.size(),c=n.dot(e)/t;if(c<=0)continue;
            if(l.opal>0&&t>.3){double free_=1;if(p.y<l.rimY-1e-4)toLamp(l,p,e,t,free_);else free_=0;Found q;q.t=t-.26;if(free_<1&&!f.trace(r.part,p,e*(1/t),.004,q,true)&&!(party&&party->blocks(p,e*(1/t),t-.26)))s=s+l.tint*(l.flux*l.opal*(1-free_)/(4*pi)*c/(t*t));}      // through the shade, where the bulb itself is hidden
            Found h;double open;h.t=toLamp(l,p,e,t,open);if(open<=1e-4)continue;if(h.t>.01&&(f.trace(r.part,p,e*(1/t),.004,h,true)||(party&&party->blocks(p,e*(1/t),t-l.r-.012))))continue;s=s+l.tint*(l.flux/(4*pi)*c*open/std::max(t*t,.0025));}return s;}
    // Share of the stored light left at a point: near things (.7 m) cover it, the nearer the more; what they send back themselves is about a fifth.
    // put-roomrays.py: all leaves of the room's tree that come within r of p. False: too many, or not a plain list of bodies; then every ray walks by itself.
#ifdef __AVX2__
    struct Bough {const Part::Wide* w;int slot,first,last;};static constexpr int FEW=20;
    static bool reach(const Part& q,P p,double r,Bough* out,int& n){
        n=0;if(q.wide.empty()||!q.copy.empty())return false;int st[64],m=0;st[m++]=0;const __m256 x=_mm256_set1_ps(float(p.x)),y=_mm256_set1_ps(float(p.y)),z=_mm256_set1_ps(float(p.z)),no=_mm256_setzero_ps(),most=_mm256_set1_ps(float(r*r*1.002+1e-5));
        while(m){const Part::Wide& w=q.wide[size_t(st[--m])];const auto off=[&](int k,const __m256& v){return _mm256_max_ps(no,_mm256_max_ps(_mm256_sub_ps(_mm256_load_ps(w.side[k]),v),_mm256_sub_ps(v,_mm256_load_ps(w.side[k+3]))));};const __m256 a=off(0,x),b=off(1,y),c=off(2,z);
            unsigned in=unsigned(_mm256_movemask_ps(_mm256_cmp_ps(_mm256_add_ps(_mm256_add_ps(_mm256_mul_ps(a,a),_mm256_mul_ps(b,b)),_mm256_mul_ps(c,c)),most,_CMP_LE_OQ)))&((1u<<w.many())-1);
            for(;in;in&=in-1){const int k=__builtin_ctz(in);if(w.child[k]>=0){if(m>=64)return false;st[m++]=w.child[k];}else{if(n>=FEW)return false;const int is=~w.child[k];out[n++]={&w,k,is>>2,(is>>2)+(is&3)+1};}}}
        return true;}
    // How far a ray gets among these bodies: the questions of swift.hpp's leaf, in its own words.
    static double among(const Part& q,const Bough* leaf,int n,P o,P d,double from,double far){
        const swift::Ray ray{{o.x,o.y,o.z,0},{d.x,d.y,d.z,0}};const Forest::Slope slope(d);double t=far;
        for(int j=0;j<n;++j){const Bough& e=leaf[j];if(!Forest::passes(*e.w,e.slot,o,slope,0,from,t))continue;for(int i=e.first;i<e.last;++i){const Solid& s=q.solid[size_t(q.order[size_t(i)])];if((s.kind==Box||s.kind>=Arch)&&swift::misses(s,ray,from,t))continue;double x;P m;if(meet(s,o,d,from,t,x,m)&&x<t)t=x;}}
        return t;}
#endif
    double nearby(const Room& r,P p,P n,const Party* party)const{
        constexpr int K=8;constexpr double far=.7;const P u=(std::abs(n.y)>.7?P{1,0,0}:P{0,1,0}).cross(n).unit(),v=n.cross(u);double lost=0;Party some;if(party){some=*party;some.here=party->within(p,far+1e-3);if(!some.here)party=nullptr;else party=&some;}
#ifdef __AVX2__
        const Part& q_=f.part[size_t(r.part)];Bough leaf[FEW];int many=0;const bool listed=reach(q_,p,far+1e-3,leaf,many);
#else
        constexpr bool listed=false;
#endif
        for(int i=0;i<K;++i){const double q=(i+.5)/K,a=i*2.39996323;const P d=n*std::sqrt(1-q)+u*(std::sqrt(q)*sure::cos(a))+v*(std::sqrt(q)*sure::sin(a));double t=far;
#ifdef __AVX2__
            if(listed)t=many?among(q_,leaf,many,p,d,.004,far):far;else
#endif
            {(void)listed;Found h;h.t=far;if(f.trace(r.part,p,d,.004,h))t=h.t;}
            if(party){P x,y,z;party->trace(p,d,.02,t,x,y,z);}lost+=(1-t/far)*(1-t/far);}
        return 1-.8*lost/K;}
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
    // WORKLIFE   what use leaves on floor, walls and ceiling of a workshop. c: clean colour, p: place, n: normal, px: metres a pixel covers
    static double cloud(double x,double z,int s){const double i=std::floor(x),j=std::floor(z);double u=x-i,v=z-j;u*=u*(3-2*u);v*=v*(3-2*v);const auto g=[&](int a,int b){return rnd(unsigned(int(i)+a)*73856093u^unsigned(int(j)+b)*19349663u,s);};return (g(0,0)*(1-u)+g(1,0)*u)*(1-v)+(g(0,1)*(1-u)+g(1,1)*u)*v;}
    P soil(P c,P p,P n,double px,const Room& r)const{
        const auto mix=[](P a,P b,double k){return a*(1-k)+b*k;};const auto ease=[](double x){x=std::clamp(x,0.,1.);return x*x*(3-2*x);};const double dx=p.x-r.big.x,dz=p.z-r.big.z,away=std::sqrt(dx*dx+dz*dz);const bool fire=r.trade==2||r.trade==4,ground=n.y>.7&&p.y<.03;
        const double a=ground?p.x:std::abs(n.x)>.7?p.z:p.x,b=ground||std::abs(n.y)>.7?p.z:p.y,rough=.6*cloud(a*2.3,b*2.3,211)+.4*cloud(a*7.1,b*7.1,212);
        const bool shell=p.x<.03||p.x>r.w-.03||p.z>r.d-.03||p.y>r.h-.03;
        if(fire){if(shell&&!ground){const double up=ease((p.y-.9)/(r.h-.9));c=c*(1-.20*up*(.5+rough));const double from=p.y>r.h-.03?away:away+.5*(r.h-p.y);c=mix(c,P{.035,.032,.030},.80*std::exp(-from*from/1.1)*(.55+.75*rough));}
            else if(away<.75&&p.y>.03&&p.y<.80)c=mix(c,P{.045,.040,.037},std::clamp(.25+.65*ease((p.y-.25)/.5)*(.5+.8*rough),0.,.9));}
        if(ground){double way=1e9;const auto line=[&](P u,P v){const double ex=v.x-u.x,ez=v.z-u.z,k=std::clamp(((p.x-u.x)*ex+(p.z-u.z)*ez)/std::max(1e-6,ex*ex+ez*ez),0.,1.),x=p.x-u.x-k*ex,z=p.z-u.z-k*ez;way=std::min(way,x*x+z*z);};
            const P door{r.w-.62,0,r.d};for(const Seat& q:r.seat){line(door,q.at);line(q.at,r.big);}const double walked=std::exp(-way/.14)*(.6+.6*rough),edge=std::min({p.x,r.w-p.x,r.d-p.z,.5})/.5,grey=(c.x+c.y+c.z)/3;
            c=c*(1-.30*(1-ease(edge))*(.5+rough))*(1-.12*rough);c=mix(c,P{grey*1.35+.02,grey*1.28+.02,grey*1.16+.02},.45*std::min(1.,walked));
            if(fire)c=mix(c,P{.05,.047,.045},.62*std::exp(-away*away/1.0)*(.4+.9*rough));}
        else if(shell&&p.y<.6)c=c*(1-.34*ease(1-p.y/.6)*(.35+1.1*rough));
        const double soft=std::clamp(1-px/.05,0.,1.);      // spots smaller than a pixel become their mean
        if(r.trade==1&&(ground||shell)&&p.y<1.3){const double near_=std::exp(-away*away/.9)*(ground?1:1-p.y/1.3),fine=ease((cloud(a*21,b*21,213)*.65+cloud(a*47,b*47,214)*.35-.60)/.10),k=near_*(.45+.55*rough)*(.35+.65*(fine*soft+.22*(1-soft)));c=mix(c,P{.46,.35,.26},std::min(.85,k));}
        if(r.trade==0&&ground){const double k=std::exp(-away*away/1.3)*(.25+.75*rough)*(.7+.3*(cloud(a*60,b*60,215)*soft+.5*(1-soft)));c=mix(c,P{.66,.50,.31},std::min(.8,k));}
        if(r.trade==3&&ground)c=mix(c,P{.55,.46,.28},.35*std::exp(-away*away/1.2)*rough*rough);
        return c;}
    P albedo(const Found& h,double px,unsigned id,const Room& r)const{const P c=clean_(h,px,id,r);return r.trade<0||h.mat==civ::Lamp?c:soil(c,h.local,h.ln.unit(),px,r);}
    P clean_(const Found& h,double px,unsigned id,const Room& r)const{if((r.home||r.pale)&&h.mat==Lime)return times(surface(White,h.local,h.ln.unit(),px,id,clean()).colour,r.paint);return h.mat==civ::Lamp?P{.8,.76,.68}:surface(h.mat,h.local,h.ln.unit(),px,id,clean()).colour;}
    static constexpr double inner=.5;                                                               // paint on the inside of the window wall
    void bake(){
        for(Room& r:room){r.nx=3*r.n+1;r.ny=std::max(4,int(std::lround(r.h/.71)));r.nz=std::max(4,int(std::lround(r.d/1.05)));const int N=cellsOf(r),sources=2+r.n;r.free.assign(size_t(N),1);r.e.assign(size_t(N*6*sources),{});}
        auto one=[&](int q){Room& r=room[size_t(q)];const int N=cellsOf(r),sources=2+r.n;if((looks&&(q/3==Tea||q/3==Craft))||(works&&looks&&q>=int(looks)+LOOKS*3&&q<int(looks)+2*LOOKS*3)){r.mean.assign(size_t(r.n*sources*S*S),{});r.front.assign(size_t(r.n*sources),{});return;}      // ROOMSTART: of() never gives these
            constexpr int R=32;struct Ray{P p,n,a;int bay;P lamp[2];};std::vector<Ray> ray(size_t(N*6*R));
            for(int c=0;c<N;++c){const P p{(c%r.nx+.5)*r.w/r.nx,(c/r.nx%r.ny+.5)*r.h/r.ny,(c/r.nx/r.ny+.5)*r.d/r.nz};bool in=false;for(const Solid& s:f.part[size_t(r.part)].solid)in|=within(s,p);r.free[size_t(c)]=!in;if(in)continue;
                for(int k=0;k<6;++k){P n;(k<2?n.x:k<4?n.y:n.z)=k&1?1:-1;const P u=(k<2?P{0,1,0}:P{1,0,0}),v=n.cross(u);for(int i=0;i<R;++i){const double s=(i+.5)/R,a=i*2.39996323+c*.7;const P d=n*std::sqrt(1-s)+u*(std::sqrt(s)*sure::cos(a))+v*(std::sqrt(s)*sure::sin(a));Ray& y=ray[size_t((c*6+k)*R+i)];Found h;h.t=99;
                    if(f.trace(r.part,p,d,1e-4,h)){y.bay=-1;y.p=h.local+h.ln.unit()*.004;y.n=h.ln.unit();y.a=albedo(h,.5,1,r);for(int g:{0,1})y.lamp[g]=direct(r,y.p,y.n,g);}
                    else{const double t=d.z<0?p.z/-d.z:0;y.p=p+d*t+P{0,0,.004};y.n={0,0,1};y.a={inner,inner,inner};y.bay=std::clamp(int(y.p.x/bay),0,r.n-1);for(int g:{0,1})y.lamp[g]=direct(r,y.p,y.n,g);}}}}
            {P sum;double all=0;for(int c=0;c<N;++c)if(r.free[size_t(c)])for(int i=0;i<6*R;++i){sum=sum+ray[size_t(c*6*R+i)].a;++all;}if(all>0)r.tone=sum*(1/all);}
            for(int turn=0;turn<4;++turn){std::vector<P> e(r.e.size());for(int s=0;s<sources;++s)for(int c=0;c<N;++c)if(r.free[size_t(c)])for(int k=0;k<6;++k){P sum;for(int i=0;i<R;++i){const Ray& y=ray[size_t((c*6+k)*R+i)];P l=turn?stored(r,s,y.p,y.n):P{};if(s<2)l=l+y.lamp[s];l=times(l,y.a);if(s>=2&&y.bay==s-2)l=l+P{1,1,1};sum=sum+l;}e[size_t((s*N+c)*6+k)]=sum*(1./R);}r.e=std::move(e);}
            {std::vector<char> has(r.free.size(),0);for(int c=0;c<N;++c)has[size_t(c)]=r.free[size_t(c)]!=0;for(int pass=0;pass<4;++pass){const std::vector<char> was=has;for(int c=0;c<N;++c)if(!was[size_t(c)]){const int i=c%r.nx,j=c/r.nx%r.ny,k=c/r.nx/r.ny;int from[6],many=0;const auto look_=[&](int a,int b_,int c_){if(a<0||b_<0||c_<0||a>=r.nx||b_>=r.ny||c_>=r.nz)return;const int o=(c_*r.ny+b_)*r.nx+a;if(was[size_t(o)])from[many++]=o;};
                look_(i-1,j,k);look_(i+1,j,k);look_(i,j-1,k);look_(i,j+1,k);look_(i,j,k-1);look_(i,j,k+1);if(!many)continue;has[size_t(c)]=1;for(int s=0;s<sources;++s)for(int e=0;e<6;++e){P sum;for(int q_=0;q_<many;++q_)sum=sum+r.e[size_t((s*N+from[q_])*6+e)];r.e[size_t((s*N+c)*6+e)]=sum*(1./many);}}}}
            if(r.home&&faceLight())for(int k=0;k<int(r.d/.25);++k)for(int i=0;i<int(r.w/.25);++i){const P o{(i+.5)*.25,1.15,(k+.5)*.25};bool near_=false;for(const Seat& q:r.seat){const double x=o.x-q.at.x,z=o.z-q.at.z;near_|=x*x+z*z<1.1&&x*q.look.x+z*q.look.z>.12;}if(!near_)continue;
                Found t;t.t=.6;if(!f.trace(r.part,o,{0,-1,0},1e-4,t)||t.ln.unit().y<.9)continue;const P on=t.local+P{0,.004,0},c=albedo(t,.25,1,r);Glow g{on,{}};for(int s=0;s<2;++s)g.back[s]=times(stored(r,s,on,{0,1,0})+direct(r,on,{0,1,0},s),c);r.glow.push_back(g);}
            // Seen from outside: the mean over a window, for S x S directions, and the light a curtain gets.
            r.mean.assign(size_t(r.n*sources*S*S),{});r.front.assign(size_t(r.n*sources),{});
            for(int w=0;w<r.n;++w){for(int s=0;s<sources;++s)r.front[size_t(w*sources+s)]=stored(r,s,{bay*(w+.5),1.6,.12},{0,0,1})+(s<2?direct(r,{bay*(w+.5),1.6,.12},{0,0,1},s):P{});
#ifndef ROOM_FIELD_RAYS
#define ROOM_FIELD_RAYS 28
#endif
                std::vector<double> weight(size_t(S*S),0.);Window win;win.bay=w;win.x=bay*(w+.5);win.y=r.own?r.h*.5:1.65;win.hx=.45;win.hy=r.own?r.h*.35:.65;win.open=4*win.hx*win.hy/(bay*r.h);
                for(int j=-1;j<S;++j)for(int i=-1;i<S;++i)for(int k=0;k<ROOM_FIELD_RAYS;++k){const int all=((j+1)*(S+1)+i+1)*ROOM_FIELD_RAYS+k;const auto part=[](double x){return x-std::floor(x);};
                    // two of the four numbers run on from field to field, so neighbouring fields look through other places of the pane
                    const double u=part(k*.819172513+.5+.137*(i+1)+.411*(j+1)),v=part(k*.671043607+.5+.293*(i+1)+.179*(j+1));const P d=P{slope(0)+.48*(i+u),slope(0)*.75+.36*(j+v),1}.unit();
                    const P o{bay*(w+.5)+.9*(part(all*.754877666+.5)-.5),(r.own?r.h*.5:1.65)+(r.own?r.h*.7:1.3)*(part(all*.569840291+.5)-.5),0};P out[5];seen(r,o,d,.05,1,out,nullptr,nullptr,nullptr,false,&win);
                    for(int c=0;c<4;++c){const int x=i+(c&1),y=j+(c>>1);if(x<0||y<0||x>=S||y>=S)continue;const double g=(c&1?u:1-u)*(c>>1?v:1-v);weight[size_t(y*S+x)]+=g;for(int s=0;s<sources;++s){P& m=r.mean[size_t((w*sources+s)*S*S+y*S+x)];m=m+out[s]*g;}}}
                for(int s=0;s<sources;++s)for(int c=0;c<S*S;++c){P& m=r.mean[size_t((w*sources+s)*S*S+c)];m=m*(1/weight[size_t(c)]);}}
        };
        // Each room updates only its own arrays.
        std::atomic<int> next{0};std::thread pool[5];std::exception_ptr failure[6];
        auto fill=[&](int worker){try{for(int q;(q=next.fetch_add(1,std::memory_order_relaxed))<int(room.size());)one(q);}catch(...){failure[worker]=std::current_exception();}};
        for(int i=1;i<6;++i)try{pool[i-1]=std::thread(fill,i);}catch(...){break;}
        fill(0);
        for(auto& thread:pool)if(thread.joinable())thread.join();
        for(const auto& ex:failure)if(ex)std::rethrow_exception(ex);
    }
    // ROOMLIGHT   The sun behind a pane (middle X, Y, half sizes hx, hy, room's metres), g: towards the sun. Light arriving at p, n after the first landing, sun on a surface facing it = 1; p nullptr: mean of the room.
    // bare: share of the pane without cloth; cloth: what the lit part of the curtain sends on, as a colour (0: none).
    struct Landing {std::array<double,8> key{};P at[9],n[9],a[9],mean;bool made=false;};
    const Landing& landing(const Room& r,double X,double Y,double hx,double hy,P g)const{
        static thread_local std::array<Landing,64> all;const std::array<double,8> key{double(r.part),X,Y,hx,hy,g.x,g.y,g.z};Landing& q=all[size_t(std::llround(std::abs(X*7919+Y*104729+hx*1299709+g.x*15485863+r.part*31)))%64];if(q.made&&q.key==key)return q;
        q.key=key;q.made=true;q.mean={};
        for(int i=0;i<9;++i){const P o{std::clamp(X+(i%3-1)*.66*hx,.01,r.w-.01),std::clamp(Y+(i/3-1)*.66*hy,.01,r.h-.01),.002};Found h;h.t=99;if(!f.trace(r.part,o,g*-1.,1e-4,h)){q.at[i]=o;q.n[i]={0,0,-1};q.a[i]={};continue;}q.n[i]=h.ln.unit();q.at[i]=h.local+q.n[i]*.004;q.a[i]=albedo(h,.15,1,r);q.mean=q.mean+q.a[i]*(1/9.);}return q;}
    P sunBack(const Room& r,double X,double Y,double hx,double hy,P g,double bare,P cloth,const P* p,const P* n)const{
        if(g.z>=-.02)return P{};const Landing& q=landing(r,X,Y,hx,hy,g);const double area=4*hx*hy,flux=area*-g.z,A=2*(r.w*r.d+r.w*r.h+r.d*r.h);const P first=q.mean*bare+cloth,round=times(first,P{r.tone.x/(1-r.tone.x),r.tone.y/(1-r.tone.y),r.tone.z/(1-r.tone.z)})*(1/A);
        if(!p)return times(round,P{1/r.tone.x,1/r.tone.y,1/r.tone.z})*flux;P e=round;
        for(int i=0;i<9;++i){const P d=q.at[i]-*p;const double dd=d.dot(d)+1e-6,on=std::max(0.,n->dot(d))*std::max(0.,-q.n[i].dot(d))/dd;e=e+q.a[i]*(bare/9*on/(pi*dd+area*.3));}
        if(cloth.x+cloth.y+cloth.z>0){const P d=P{X,Y,0}-*p;const double dd=d.dot(d)+1e-6,on=std::max(0.,n->dot(d))*std::max(0.,-d.z)/dd;e=e+cloth*(on/(pi*dd+area));}
        return e*flux;}
    static double slope(int i){return (i-(S-1)/2)*.48;}
    // What a ray that enters at z = 0 sees: light towards the eye per source (lamp groups; day per bay, for a wholly open wall).
    bool seen(const Room& r,P o,P d,double px,unsigned id,P (&out)[5],P* at=nullptr,P* n=nullptr,P* a=nullptr,bool bodies=true,const Window* win=nullptr,const Party* party=nullptr,unsigned lit=3,double* shade=nullptr)const{      // lit: the lamp groups that are on, for the others no ray; shade: what nearby() said
        Found h;h.t=99;for(P& p:out)p={};if(!f.trace(r.part,o,d,1e-4,h,false,1,nullptr,/*root*/true))return false;P m=h.ln.unit(),p=h.local+m*.004,c=albedo(h,px,id,r);bool person=false;if(party){double far=h.t;P flat_,n_,c_;if(party->trace(o,d,px,far,flat_,n_,c_)){person=true;m=n_;p=o+d*far+flat_*.006;c=c_;}}if(at)*at=p;if(n)*n=m;if(a)*a=c;
        const double left=r.dense?nearby(r,p,m,party):1;if(shade)*shade=left;double filled=0;P sent[2];
        if(person&&!r.glow.empty()){for(const Glow& q:r.glow){const P e=q.at-p;const double dd=e.dot(e),up=-e.y,on=m.dot(e);if(on<=0||up<=0||dd>2.25)continue;const double part=.0625*on*up/(dd*(pi*dd+.0625));filled+=part;for(int s=0;s<2;++s)sent[s]=sent[s]+q.back[s]*part;}      // the lit table before him: patches of 25 cm
            if(filled>.9){for(P& q:sent)q=q*(.9/filled);filled=.9;}}
        if(person&&r.home&&faceTrue()){filled=1;constexpr int K=256;const P u=(std::abs(m.y)>.7?P{1,0,0}:P{0,1,0}).cross(m).unit(),v=m.cross(u);
            for(int i=0;i<K;++i){const double q=(i+.5)/K,b_=i*2.39996323;const P w=m*std::sqrt(1-q)+u*(std::sqrt(q)*sure::cos(b_))+v*(std::sqrt(q)*sure::sin(b_));Found g;g.t=99;const bool wall_=f.trace(r.part,p,w,.004,g,false,1,nullptr,/*root*/true);double t=wall_?g.t:99;P flat_,n_,c_;
                if(party->trace(p+m*.004,w,.02,t,flat_,n_,c_)){const P y=p+m*.004+w*t+flat_*.006;for(int s=0;s<2;++s)sent[s]=sent[s]+times(stored(r,s,y,n_)+direct(r,y,n_,s,party),c_)*(1./K);}
                else if(wall_&&g.mat!=civ::Lamp){const P l=g.ln.unit(),y=g.local+l*.004,c1=albedo(g,.02,id,r);for(int s=0;s<2;++s)sent[s]=sent[s]+times(stored(r,s,y,l)+direct(r,y,l,s,party),c1)*(1./K);}}}
        for(int s=0;s<2+r.n;++s){if(s<2&&!(lit>>s&1))continue;P e=stored(r,s,p,m)*(left*(1-filled));if(s<2)e=e+sent[s];if(s<2)e=e+direct(r,p,m,s,party);
            else if(win){const double x=win->x+bay*(s-2-win->bay),in_=opening(p,m,x,win->y,win->hx,win->hy)/win->open,all=opening(p,m,bay*(s-2+.5),r.h*.5,bay*.5,r.h*.5);double see=1;if(in_>.02||all>.02){const P g=P{x,win->y,0}-p;const double l=g.size();Found b;b.t=l-.02;see=f.trace(r.part,p,g*(1/l),.004,b,true,1,nullptr,/*root*/true)?0:1;}
                const double more=see*(in_-all);e={std::max(0.,e.x+more),std::max(0.,e.y+more),std::max(0.,e.z+more)};}out[s]=times(e,c)*(1/pi);}
        if(!person&&r.dense&&h.mat!=civ::Lamp)for(const Lamp& l:r.lamp)if(l.opal>0){const P q=h.local-l.at;if(q.x*q.x+q.z*q.z<.043&&q.y>-.15&&q.y<.165){const double qq_=std::max(.004,q.dot(q)),bulb_=std::abs(m.dot(q))/(4*pi*qq_*std::sqrt(qq_)),lit=(bulb_+.5*.79/.38)/1.5*(.55+.45*std::abs(m.dot(d)));out[l.group]=out[l.group]+l.tint*(l.flux*l.opal/pi*lit);break;}}      // the shade: four fifths of the bulb's light meet it, .38 m2; brightest level with the bulb, dimmer towards its outline
        if(!person&&(r.trade==2||r.trade==4)&&h.mat==Dark&&h.local.y>.70&&h.local.y<.80){const double dx=h.local.x-r.big.x,dz=h.local.z-r.big.z,q=std::exp(-(dx*dx+dz*dz)/.045),k=heat(h.local,px);out[1]=out[1]+P{1.,.19,.015}*(60*q*std::exp(3.2*(k-1)));}      // the coals round the fire
        if(bodies&&!person&&h.mat==civ::Lamp)for(const Lamp& l:r.lamp)if((l.at-h.local).size()<l.r*1.1){out[l.group]=l.tint*(l.flux/(4*pi*pi*l.r*l.r));if(l.tint.y<.4){const double k=heat(h.local,px);out[l.group]=P{l.tint.x,l.tint.y*(.62+.50*k),l.tint.z*(.3+1.1*k)}*(l.flux/(4*pi*pi*l.r*l.r)*emberLight(k,px));}break;}
        return true;
    }
    // EMBERS   how hot a coal is at a place, 0 to 1: cracks between lumps of ash, about 1 cm; seen from afar only the mean is left
    static double heat(P p,double px){double a=1;const P q=p*85.;const int X=int(std::floor(q.x)),Y=int(std::floor(q.y)),Z=int(std::floor(q.z));double one=9,two=9;
        for(int i=-1;i<2;++i)for(int j=-1;j<2;++j)for(int k=-1;k<2;++k){const unsigned s=unsigned(X+i)*73856093u^unsigned(Y+j)*19349663u^unsigned(Z+k)*83492791u;const P c{X+i+rnd(s,1),Y+j+rnd(s,2),Z+k+rnd(s,3)};const double d=(c-q).size();if(d<one){two=one;one=d;}else two=std::min(two,d);}
        a=std::clamp(1-(two-one)*3.,0.,1.);const double far_=std::clamp(px*85.*.8,0.,1.);return a*(1-far_)+0.49*far_;}
    static double emberLight(double k,double px){const double far_=std::clamp(px*85.*.8,0.,1.);return std::exp(7*(k-1))*6.00*(1-far_)+far_;}      // 1,000 to 1,600 K: a factor of 1,100 in light; 6.00 keeps the mean of the body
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
        if(use==Tea)return {on(9+2*a,22.5+3*b),on(9+2*a,23+3*b)};      // guests from opening to closing: the main lamp too (put-tealamp.py)
        if(c<.2)return {0,c<.05?on(18,30):0};                                                        // nobody at home; some leave a small lamp on
        const double main=std::max(on(17+2.4*a,20.8+2.4*b),on(5.8+1.5*b,7.+1.6*a)*(a<.6)),late=on(19+2*b,22+3.6*a);return {use==Sleep?main*(b<.55):main,late*(a<.75)};
    }
    static bool nightCloth(){static const bool n=[]{const char* q=std::getenv("PERI_CIV_NIGHTCLOTH");return q&&std::atoi(q)>0;}();return n;}
    // Curtains of one window: covered from the left and right, from above (0..1).
    static std::array<double,3> cloth(unsigned pane,int use){const double r=rnd(pane,11),q=rnd(pane,12);if(use==Craft||use==Tea)return {0,0,r<.25?.2+.3*q:0};if(r<.24)return {0,0,0};if(r<.56)return {.1+.2*q,.12+.16*rnd(pane,13),0};if(r<.70)return {.3+.35*q,0,0};if(r<.84)return {0,0,.25+.5*q};if(r<.93)return {.5,.36+.1*q,0};return {.1,.42+.2*q,0};}

    // ---- one pane. Its solid may carry the address of its flat (glaze); a plain pane is its own room, a large one is divided by bars.
    static void glaze(Solid& s,int id,double x,double y,double wide,int use,int bays,double tall){const double k[8]={double(id),x,y,wide,double(use+1),double(bays),tall,0};std::copy(k,k+8,s.s);}
    Inside look(const Found& h,double px,double hour,const P* sun=nullptr,double time=-1,double real=-1)const{      // real: true local time; the towns count only three times of day (PERI_CIV_HOURS), and all shops would shut at once
      // time: seconds of the picture, for the people; below 0: nobody

        Inside r;const Solid& q=*h.what;const P n=h.ln.unit();if(std::abs(n.y)>.7)return r;const P a=P{n.x,0,n.z}.unit().cross({0,1,0}),in=P{-n.x,0,-n.z}.unit(),rel=h.local-q.c;const auto half=[&](P e){return std::abs(q.u.dot(e))*q.h.x+std::abs(q.v.dot(e))*q.h.y+std::abs(q.w.dot(e))*q.h.z;};
        const bool front_=looks&&2*half(a)>2.1&&2*half({0,1,0})>1.95;double hw=half(a),hh=half({0,1,0}),x=rel.dot(a),y=rel.y;int id=0,use,bays;double wide,tall,cx,cy;
        if(q.s[3]>0){id=int(q.s[0]);cx=q.s[1];cy=q.s[2];wide=q.s[3];use=int(q.s[4])-1;bays=int(q.s[5]);tall=q.s[6];}
        else{                                                                                      // bars 5 cm wide where a pane would be too large to be one
            const int nx=std::max(1,int(std::ceil(2*hw/1.75))),ny=std::max(1,int(std::ceil(2*hh/3.3)));const double sx=2*hw/nx,sy=2*hh/ny;const int i=std::clamp(int((x+hw)/sx),0,nx-1),j=std::clamp(int((y+hh)/sy),0,ny-1);const double ox=x+hw-(i+.5)*sx,oy=y+hh-(j+.5)*sy;
            if(!(q.s[3]<0&&homeWin()&&q.kind==Box)&&((nx>1&&sx/2-std::abs(ox)<.025)||(ny>1&&sy/2-std::abs(oy)<.12)))return r;const int per=nx>1?4:1,g=i/per,m=std::min(per,nx-g*per);wide=nx>1?m*sx:std::max(2.6,2*hw+1.4);bays=std::clamp(int(std::lround(wide/bay)),1,3);tall=ny>1||2*hh>2.3?sy:2.8;id=1+g+97*j;cx=nx>1?(i-g*per+.5)*sx:wide*.5;cy=ny>1||2*hh>2.3?tall/2:1.55;x=ox;y=oy;if(nx>1)hw=sx/2;if(ny>1)hh=sy/2;use=-1;}
        if(q.s[3]<=0&&q.s[6]>0&&q.s[7]>0){const double W=2*q.s[6],H=2*q.s[2];const int nx=std::max(1,int(std::ceil(W/1.75))),to=q.s[5]*(q.u.dot(a)<0?-1:1)<0?0:(nx-1)/4,m=std::min(4,nx-to*4);wide=nx>1?m*W/nx:std::max(2.6,W+1.4);bays=std::clamp(int(std::lround(wide/bay)),1,3);tall=H>2.3?H:2.8;id=1+to;cx=std::clamp(q.s[5]*(q.u.dot(a)<0?-1:1)+W*.5-to*4*W/nx+(nx>1?0.:(wide-W)*.5),hw+.05,wide-hw-.05);cy=std::clamp((H>2.3?tall/2:1.55)+q.s[4],hh+.1,tall-.1);}      // DOORROOM: a door's pane looks into the shop's room
        const double barred=homeWin()&&q.s[3]==0&&!front_&&hw>.2&&hh>.25?bars(h.owner,x,y,hw,hh,px):0;if(barred>.5&&px<.02)return r;
        unsigned flat=(h.owner^unsigned(id)*0x9e3779b1u)*2654435761u;const unsigned pane=h.key*31u+unsigned(int(cx*16));if(use<0){use=int(rnd(flat,21)*(Uses-1.001));if(front_&&use!=Tea&&use!=Craft)use=rnd(flat,43)<.6?Tea:Craft;}const bool above=homeWin()&&q.s[3]<=0&&q.c.y>3.2;if(above&&(use==Tea||use==Craft)){const double r_=rnd(flat,135);use=r_<.42?Living:r_<.66?Kitchen:r_<.84?Sleep:Study;}
        int sell=-1;if(sells&&!above){if(q.s[3]<=0&&q.s[7]>0){const int g=int(q.s[7])-1;const double r_=rnd(flat,44);use=g==3&&r_<.35?int(Craft):int(Tea);sell=r_>.65||use==Craft?-1:g==0?0:g==2?1:g==3?2:-1;}else if(use==Tea){const double r_=rnd(flat,44);if(r_<.35)sell=3+int(r_/.35*3.999);}}
        if(sells&&real>=0&&(use==Tea||use==Craft))hour=real;const double h_=hour-24*std::floor(hour/24);const bool late=sell==1||sell==2;      // food and repairs open late, the others go one after the other
        const bool shut=sells&&(sell>=0?(h_<5?h_+24:h_)<(sell==1||sell==3?6.2:7.8)+1.4*rnd(flat,1)||(h_<5?h_+24:h_)>=(late?23.4:20.6)+(late?2.6:3.2)*rnd(flat,2):use==Tea&&h_>2&&(lamps(flat,use,hour)[0]+lamps(flat,use,hour)[1]<=0));
        const unsigned house=flat;unsigned folk_=flat;if(homes&&homeUse(use)>=0&&q.s[3]<=0){flat=(flat^unsigned(int(std::lround(q.c.y/2.9))+64)*0x9e3779b1u)*2654435761u;folk_=(flat^h.key*0x85ebca6bu)*2654435761u;}
        const Room& m=shut&&use==Tea&&sell<0?room[shuts+size_t(int(rnd(flat,41)*(LOOKS-.001))*3+std::clamp(bays,1,3)-1)]:sell>=0?room[sells+size_t((sell+(rnd(flat,48)<.5?SELLS:0))*3+std::clamp(bays,1,3)-1)]:of(use,bays,flat);const double kx=m.w/wide,ky=m.own?1:m.h/tall,mirror=rnd(flat,22)<.5?-1:1;auto on=lamps(house,use,hour,m.hours);if(sell>=0)on[0]=on[1]=shut?0.:1.;const bool shop=looks&&(use==Tea||use==Craft),trading=on[0]>0||(use==Tea&&on[1]>0);if(shop&&on[0]<=0&&(sun?sun[0].y<.05&&sun[1].y<.02:hour<7||hour>=17.5)){if(shopLamps()){on[0]=0;on[1]=sell>=0?.45:.30+.2*rnd(flat,42);}else if(sell>=0){on[0]=0;on[1]=1;}else{on[0]=.12+.14*rnd(flat,42);on[1]=std::max(on[1],.8);}}if(shopLamps()&&shop&&trading&&sun){const double k=1-.68*std::clamp((std::max(sun[0].y,sun[1].y)-.04)/.22,0.,1.);on[0]*=k;on[1]*=k;}      // closed and dark outside: the lamps turned down (put-daylamp.py: by day too) and the one at the back, so that a passer-by sees the shop and not a black mirror
        const double dim=shop?.6+.8*rnd(flat,23):.75+.5*rnd(flat,23),share[2]={on[0]*dim,on[1]*dim};
        const auto turn=[&](P e){return P{e.dot(a)*kx*mirror,e.y*ky,e.dot(in)};};P d=turn(h.ld);d=d*(1/std::max(1e-9,d.size()));if(d.z<.03)d=P{d.x,d.y,.03}.unit();const auto enter=[&](double u,double v){const double X=(cx+u)*kx;return P{std::clamp(mirror<0?m.w-X:X,.01,m.w-.01),std::clamp((cy+v)*ky,.01,m.h-.01),0};};
        const int w=std::clamp(int(enter(0,0).x/bay),0,m.n-1);const double open=std::min(1.,4*hw*hh/(wide/m.n*tall));auto c=shopLamps()&&shop&&(shut||(use==Tea&&sell<0&&q.c.y>3.2))?std::array<double,3>{0,0,shut?(rnd(flat,46)<.7?.55+.35*rnd(flat,47):0.):.16+.10*rnd(flat,47)}:shut&&shop?std::array<double,3>{0,0,rnd(flat,46)<.45?.28+.34*rnd(flat,47):0.}:m.hours==Always||shop?std::array<double,3>{0,0,0}:cloth(pane,m.hours==Work?int(Craft):use);if(above&&m.home){const double r_=rnd(pane,137),f_=.09+.10*rnd(pane,138);if(c[0]+c[1]+c[2]<=0&&r_<.75){c[0]=.10+.16*rnd(pane,139);c[1]=.10+.16*rnd(pane,140);}if(c[0]+c[1]>0&&c[2]<=0)c[2]=f_;}
        // PERI_CIV_NIGHTCLOTH (put-nightcloth.py): no lamp burning and dark outside, so the curtains are drawn, a family at a time; a hand leaves a gap here and there.
        if(nightCloth()&&!shop&&m.hours!=Always&&m.hours!=Work&&on[0]<=0&&on[1]<=0&&(sun?sun[0].y<.0&&sun[1].y<.0:hour<6||hour>=18.5)&&rnd(flat,151)<.82){const double r_=rnd(pane,152),q_=rnd(pane,153);c=rnd(flat,154)<.7?std::array<double,3>{.5,r_<.6?.5:.36+.14*q_,c[2]}:std::array<double,3>{0,0,r_<.6?1.:.72+.28*q_};}
        const double glass=.80*(1-barred);r.glass=true;
        const P dye[5]={{.62,.55,.43},{.52,.22,.12},{.55,.36,.13},{.20,.27,.33},{.40,.42,.30}};static const P linen[8]={{.74,.71,.64},{.66,.64,.58},{.44,.45,.44},{.30,.38,.27},{.22,.31,.42},{.40,.47,.52},{.50,.25,.16},{.55,.41,.20}};const bool own_=homeLight()&&!shop;const P fabric=own_?linen[int(rnd(flat,24)*7.999)]:dye[int(rnd(flat,24)*4.999)];const double through=own_?.05+.30*rnd(flat,27)*rnd(flat,27):.22;const bool woven=own_&&rnd(flat,28)<.35;const double rows=6+8*rnd(flat,29);
        const auto weave=[&](double u){return woven?1-.45*skin::keep(.25/rows,px)*((std::fmod(std::abs(u)*rows,1.)<.4)-.4):1.;};const P tone=skin::mix({1,1,1},fabric*(1/.45),.12);
        // Near: four looks inside the pixel once it is wider than 2 cm. Far: the stored mean. Between them a slow change over the pane's own size.
        const double near_=skin::keep(2.6*std::min(2*hw,2*hh),px);const P frontLamp=m.front[size_t(w*(2+m.n))]*share[0]+m.front[size_t(w*(2+m.n)+1)]*share[1];const auto curtain=[&](double shade){r.glow=r.glow+times(frontLamp,fabric)*(through/pi*shade);r.day=r.day+fabric*(shade/pi);};
        const auto covered=[&](double u,double v){const double t=.11/d.z,s=(u+d.x*mirror/kx*t+hw)/(2*hw),z=(hh-v-d.y/ky*t)/(2*hh);return (c[0]>0&&s<c[0])||(c[1]>0&&1-s<c[1])||(c[2]>0&&z<c[2]);};const auto clear=[&](P q_){return !covered((mirror<0?m.w-q_.x:q_.x)/kx-cx,q_.y/ky-cy);};
        static const bool roomSun=[]{const char* q=std::getenv("PERI_CIV_ROOMSUN");return !q||(*q=='1');}();P back_[2][3];      // ROOMSUN: the beam's light given back by floor and walls
        const double shaded_=std::min(1.,c[0]+c[1]+c[2]);const P cloth_=fabric*(through*shaded_);
        const auto given=[&](int k,int b,const P* p_,const P* m_){const P g=turn({h.ax[0].dot(sun[k]),h.ax[1].dot(sun[k]),h.ax[2].dot(sun[k])}).unit(),e=sunBack(m,std::clamp(enter(0,0).x+m.w/m.n*(b-w),.05,m.w-.05),enter(0,0).y,hw*kx,hh*ky,g,1-shaded_,cloth_,p_,m_);return p_?e:times(e,m.tone)*(1/pi);};
        Window win;{const P c_=enter(0,0);win.x=c_.x;win.y=c_.y;win.hx=hw*kx;win.hy=hh*ky;win.bay=w;win.open=std::max(.01,open);}const Inside zero=r;Inside close=zero,far=zero;Party party;const Party* guests=nullptr;
        if(shop&&trading&&time>=0&&near_>0&&folk()&&who()&&!m.seat.empty()){party={&m.seat,flat,time,kx,ky,0};for(int i=0;i<int(m.seat.size())&&i<32;++i)if((m.seat[size_t(i)].kind!=1&&m.seat[size_t(i)].kind!=3)||rnd(flat,50+i)<(m.seat[size_t(i)].kind==3?.6:.5))party.here|=1u<<i;for(int i=0;i<int(m.seat.size())&&i<32;++i)if(m.seat[size_t(i)].kind==0&&m.seat[size_t(i)].at.x>bay)party.here&=~(1u<<i);party.span();guests=&party;}      // one keeper, however wide the shop
        if(!shop&&on[0]>0&&time>=0&&near_>0&&homeFolk()&&who()&&!m.seat.empty()&&(use==Living||use==Kitchen||use==Study)&&rnd(folk_,60)<(homeLight()?.85:.8)){party={&m.seat,folk_,time,kx,ky,0};const int all=std::min(32,int(m.seat.size()));
            for(int i=0;i<all;++i)if(m.seat[size_t(i)].kind!=15&&rnd(folk_,61+i)<(m.home&&m.seat[size_t(i)].at.z<.75?0:m.seat[size_t(i)].kind==14?.3:m.seat[size_t(i)].kind==13?.35:.42))party.here|=1u<<i;if(m.home){int last=-1;if(above){for(int i=0;i<all;++i)if(m.seat[size_t(i)].kind==15&&rnd(folk_,95+i)<.45)party.here|=1u<<i;}for(int i=0;i<all;++i)if(m.seat[size_t(i)].at.z<.75&&m.seat[size_t(i)].kind!=15&&!(i+1<all&&m.seat[size_t(i+1)].kind==15&&(party.here>>(i+1)&1))){last=i;if(rnd(folk_,95+i)<.72)party.here|=1u<<i;}if(!party.here&&last>=0)party.here=1u<<last;}if(!party.here)party.here=1u<<int(rnd(folk_,59)*(all-.001));      // somebody lit the lamp
            bool cooks=false;for(int i=0;i<all;++i)if(party.here>>i&1&&m.seat[size_t(i)].kind==13){if(cooks)party.here&=~(1u<<i);cooks=true;}party.span();guests=&party;}
        if(near_>0){if(px>.02){const double fx=std::min(px,2*hw),fy=std::min(px,2*hh);close.glow=times(bulbs(m,enter(std::clamp(x,-hw+fx/2,hw-fx/2),std::clamp(y,-hh+fy/2,hh-fy/2)),fx/2*kx,fy/2*ky,d,share,clear),tone);}
            const int side_=px<=.02?1:px>.45*2*std::min(hw,hh)?3:2,K=side_*side_;const double fx=std::min(px,2*hw),fy=std::min(px,2*hh),X_=std::clamp(x,-hw+fx/2,hw-fx/2),Y_=std::clamp(y,-hh+fy/2,hh-fy/2);for(int k=0;k<K;++k){const double u=K>1?X_+((k%side_+.5)/side_-.5)*fx:x,v=K>1?Y_+((k/side_+.5)/side_-.5)*fy:y;const P o=enter(u,v);
                // Cloth hangs 9 to 13 cm behind the glass, in folds.
                double t=.11/d.z;for(int i=0;i<2;++i)t=(.11+.02*sure::sin((u+d.x*mirror/kx*t)*42))/d.z;const double U=u+d.x*mirror/kx*t,V=v+d.y/ky*t,s=(U+hw)/(2*hw),z=(hh-V)/(2*hh);
                const bool side=(c[0]>0&&s<c[0])||(c[1]>0&&1-s<c[1]),top=c[2]>0&&z<c[2];if(side||top){const bool roll=!side;const double fold=roll?1-.25*skin::keep(.05,px)*(std::fmod(std::abs(V)*20,1.)<.12):1+.38*sure::cos(U*42)*skin::keep(.15,px);const Inside was=r;r=zero;curtain(fold*weave(roll?V:U)/K);r.glow=r.glow+close.glow;r.day=r.day+close.day;for(int q_:{0,1})r.sun[q_]=close.sun[q_];if(sun)for(int q_:{0,1}){const double e=P{h.ax[0].dot(sun[q_]),h.ax[1].dot(sun[q_]),h.ax[2].dot(sun[q_])}.dot(n);if(e>0)r.sun[q_]=r.sun[q_]+fabric*(e*fold/pi/K);}for(int q_:{0,1})r.at[q_]=h.local;close=r;r=was;continue;}
                P e[5],p,nn,al;double shade_=1;if(!seen(m,o,d,std::max(px,.002),flat,e,&p,&nn,&al,K==1,&win,guests,unsigned(share[0]!=0)|unsigned(share[1]!=0)<<1,&shade_))continue;P sum=e[0]*share[0]+e[1]*share[1];close.glow=close.glow+times(sum,tone)*(1./K);for(int i=0;i<m.n;++i)close.day=close.day+e[2+i]*(open/K);
                if(roomSun&&sun){const double free_=shade_;for(int k_:{0,1})for(int b=0;b<m.n;++b)back_[k_][b]=back_[k_][b]+times(given(k_,b,&p,&nn),al)*(free_/pi/K);}
                if(sun)for(int i:{0,1}){const P g=turn({h.ax[0].dot(sun[i]),h.ax[1].dot(sun[i]),h.ax[2].dot(sun[i])}).unit();if(g.z>=-.02||nn.dot(g)<=0)continue;const double l=p.z/-g.z;const P e_=p+g*l,mid=enter(0,0);const double step=m.w/m.n,off=e_.x-mid.x-step*std::round((e_.x-mid.x)/step);if(e_.x<0||e_.x>m.w||std::abs(off)>hw*kx||std::abs(e_.y-mid.y)>hh*ky)continue;Found b;b.t=l;if(f.trace(m.part,p,g,.004,b,true))continue;const double du=off/kx*mirror,dv=(e_.y-mid.y)/ky,s_=(du+hw)/(2*hw),z_=(hh-dv)/(2*hh);if((c[0]>0&&s_<c[0])||(c[1]>0&&1-s_<c[1])||(c[2]>0&&z_<c[2]))continue;
                    close.sun[i]=close.sun[i]+al*(nn.dot(g)/pi/K);close.at[i]=h.local+a*(du-x)+P{0,dv-y,0};}}}
        if(near_<1){const P mid_=enter(0,0),look_=d*(1/std::max(1e-3,d.z)),aim=P{look_.x+(mid_.x-bay*(w+.5))/(.7*m.d),look_.y+(mid_.y-(m.own?m.h*.5:1.65))/(.7*m.d),1};const auto seenFar=[&](int s_){return mean(m,w,s_,aim);};      // a pane beside the middle of its bay sees another part of the room
            const double cover=std::min(1.,c[0]+c[1]+c[2]);curtain(cover);far=r;r=zero;far.glow=far.glow+times(seenFar(0)*share[0]+seenFar(1)*share[1],tone)*(1-cover)+times(bulbs(m,enter(0,0),hw*kx,hh*ky,d,share,clear),tone);for(int i=0;i<m.n;++i)far.day=far.day+seenFar(2+i)*(open*(1-cover));}
        r=zero;r.glow=(close.glow*near_+far.glow*(1-near_))*glass;r.day=(close.day*near_+far.day*(1-near_))*glass;for(int i:{0,1}){r.sun[i]=close.sun[i]*(near_*glass);r.at[i]=close.at[i];}
        if(roomSun&&sun){r.bays=m.n;r.rise={0,hh,0};for(int b=0;b<m.n;++b){r.mid[b]=a*((b-w)*wide/m.n*mirror-x)+P{0,-y,0};for(int k:{0,1})r.back[k][b]=(back_[k][b]*near_+(near_<1?given(k,b,nullptr,nullptr):P{})*(1-near_))*glass;}}return r;
    }
};
}
