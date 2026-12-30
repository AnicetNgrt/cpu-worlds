#pragma once
#include <malloc.h>
// One house of the kit for one lot: the whole door between the kit and an engine. Metres; x east, y up, z north; double.
//   static const HouseKit kit(1);                 once per process
//   lot.plan=true;                                the lot is in the PLAN'S OWN chart: at.x east, at.z = minus the plan's z, at.y, low and ground heights of the plan. Never counted from the middle of a picture
//   auto house=kit.at(lot);                       its copies: the house, its foundation, what hangs on that. Same lot, same house, in any order
//   auto house=kit.at(lot,where,spin);            the same house, bit for bit in its own frame, put where a picture wants it: `where` = the point lot.at in the picture's chart
//   kit.bounds(house)                             box around everything, signs and posts included
//   Found h;h.t=far;kit.trace(house,o,d,near,h)   o,d in the lot's chart. h.t distance, h.n outward normal, h.mat, h.key
//   surface(h.mat,h.local,h.ln.unit(),px,h.key,weather)      skin.hpp: colour, roughness, metal, fine normal (in the part's axes: turn it by h.ax)
// Compile with -D_USE_MATH_DEFINES on Windows. No light, sky or haze anywhere in here.
#include "sure.hpp"
#include "town.hpp"
#include "newtown.hpp"
#include <cstdio>
#include <cstdlib>
namespace civ {
struct Lot {
    P at;double spin=0,wide=8,deep=10,low=0,high=8;         // at: middle of the floor plan, y = street level; spin about y, 0: front looks to -z; low: ground under the foundation; high: wanted height
    int epoch=0,frame=0,street=0;unsigned seed=1;            // epoch 0..: from 3 on more of the late kind; street: 0 usual, 2 cars, 3 tight lane, 4 roof is a street
    double ground[4]={NAN,NAN,NAN,NAN};                     // height of the ground at the corners of the plan, same zero as low: front left (-x), front right, back left, back right, in the house's own frame. NAN: unknown, then it is taken to fall from front to back
    int use=-1;                                              // ground floor: 0 a home, 1 open to the street (shop, workshop, tea house), -1 not known
    double free=0;                                           // metres of open ground straight before the downhill side, no way and no neighbour in it: terraces may use up to 2.6 of them
    int form=-1;                                             // outline: 0 one body, 1 long low house beside a narrow tall one, 2 round a court, 3 spanning a way that runs from front to back; -1: from the lot (never 3)
    double pass=0;                                           // form 3: clear height the way needs at its highest point under the house, from street level
    int base=-1;                                             // Bases::Kind, to ask for one; -1: from the lot
    bool plan=false;                                         // say it: at, low and ground are the plan's own. Without it at() stops the program
};
// For tests and single houses that belong to no plan.
inline Lot alone(Lot l){l.at.x+=4016;l.at.z-=2472;l.plan=true;return l;}
struct HouseKit {
    Library lib;bool plain;size_t stockFrom=lib.f.part.size();Town town;NewTown kit;size_t stockTo=lib.f.part.size();      // order matters: the stock's parts are those made in between
    // PERI_CIV_SLIM=1, once, when the place is finished: forms of the stock that nothing refers to give their memory back. Their numbers and boxes stay. Returns bytes.
    double slim(){
        const char* n=std::getenv("PERI_CIV_SLIM");if(!n||*n!='1')return 0;auto& all=lib.f.part;std::vector<char> need(all.size(),0);std::vector<int> open;
        const auto ask=[&](int i){if(i>=0&&size_t(i)<all.size()&&!need[size_t(i)]){need[size_t(i)]=1;open.push_back(i);}};
        for(size_t i=0;i<all.size();++i)if(i<stockFrom||i>=stockTo)ask(int(i));
        while(!open.empty()){const int i=open.back();open.pop_back();for(const Copy& q:all[size_t(i)].copy)ask(q.part);}
        double bytes=0;size_t gone=0;for(size_t i=stockFrom;i<stockTo;++i)if(!need[i]){Part& p=all[i];bytes+=double(p.solid.capacity()*sizeof(Solid)+p.copy.capacity()*sizeof(Copy)+p.bed.capacity()*sizeof(Bed)+p.node.capacity()*sizeof(Part::Node)+p.wide.size()*sizeof(Part::Wide)+p.order.capacity()*sizeof(int));Part e;e.box=p.box;e.gone=true;p=std::move(e);++gone;}
        const int back=malloc_trim(0);      // otherwise the memory stays with the allocator; once per place, before its first picture
        std::fprintf(stderr,"PERI_CIV_SLIM: %zu of %zu stock forms emptied, %.1f MB, %s\n",gone,stockTo-stockFrom,bytes/1e6,back?"given back":"nothing given back");return bytes;
    }
    // The same city from every compiler and CPU: every draw stands in its own line (doors/order.py), and a sum is never fused with a product. Fused, some 4,500 of 21,000 houses come out differently, so the kit refuses to start.
    static void unfused(){volatile double a=1+0x1p-30,b=1-0x1p-30,c=-1;const double x=a,y=b,z=c;if(x*y+z!=0){std::fprintf(stderr,"civ kit: compiled with fused multiply-add, the city would differ from everybody else's. Add -ffp-contract=off\n");std::abort();}}
    static int prepare(int stone,bool people){unfused();Forest::bare=true;Kit::people=people;return stone;}      // no stand-in leaves; the beds stay and are nature's
    static bool plants(){Build::grove=Build::shrubs=-1;return true;}
    explicit HouseKit(uint64_t seed,bool people=false):lib(prepare(Sand,people)),plain(plants()),town(lib,seed),kit(lib,seed){}
    // The house in its own frame: middle of the floor plan at 0, street at y = 0, front to -z. Only from the lot, in whole millimetres; the picture, its middle, neighbours and order play no part.
    std::vector<Copy> own(const Lot& l,int* under=nullptr)const{
        if(!l.plan){std::fprintf(stderr,"civ kit: lot %u is not marked as plan coordinates (Lot::plan). See the head of house_at.hpp\n",l.seed);std::abort();}
        const auto mm=[](double v){return std::round(v*1000)/1000;};Build b;Dice d(uint64_t(l.seed)*2654435761u+17);double c[4];for(int i=0;i<4;++i)c[i]=mm(l.ground[i]-l.at.y);const P town_{mm(l.at.x)-4016,0,mm(l.at.z)+2472};      // zero of the city's patterns, fixed for good
        const int made=kit.put(b,d,{0,0,0},0,mm(l.wide),mm(l.deep),-mm(l.at.y-l.low),mm(l.high),l.epoch,l.frame,l.street,town,std::isnan(c[0]+c[1]+c[2]+c[3])?nullptr:c,l.base,l.use,mm(l.free),l.pass>0?3:l.form,mm(l.pass),&town_,l.spin);if(under)*under=made;
        const unsigned here=nameAt({mm(l.at.x),0,mm(l.at.z)});for(Copy& q:b.copies){q.house=l.seed*2u+1u;q.name=nameAt(q.at,here,q.seed);}return std::move(b.copies);}      // house: one number per lot (|1 gave lots 4290 and 4291 the same one); name: from the house's place in the plan and the copy's place in the house
    std::vector<Copy> at(const Lot& l,P where,double spin,int* under=nullptr)const{auto r=own(l,under);const double c=sure::cos(spin),e=sure::sin(spin);const auto turn=[&](P q){return P{c*q.x+e*q.z,q.y,c*q.z-e*q.x};};for(Copy& q:r){q.at=where+turn(q.at);q.u=turn(q.u);q.v=turn(q.v);q.w=turn(q.w);}return r;}
    std::vector<Copy> at(const Lot& l,int* under=nullptr)const{return at(l,l.at,l.spin,under);}
    // The front door as it is really built: middle of the opening in the lot's own frame (x along the front, y from the street, z from the front inwards) and in the chart; size; kind 0 round hatch, 1 sliding door, 2 curtain; -1: none.
    struct Door {int kind=-1;P own,at,out;double wide=0,high=0;};
    Door door(const Lot& l)const{return door(l,l.at,l.spin);}
    Door door(const Lot& l,P where,double spin)const{const Copy c=at(l,where,spin)[0];const House::Entry& e=kit.type[size_t(kit.which.at(c.part))].door;Door r;if(e.kind<0)return r;r.kind=e.kind;r.own={e.at.x*c.sx,e.at.y*c.sy,e.at.z*c.sz};r.at=c.at+c.u*r.own.x+c.v*r.own.y+c.w*r.own.z;r.out=c.w*-1.;r.wide=e.wide*c.sx;r.high=e.high*c.sy;return r;}
    // The closed blocks inside a house, for shadow maps: boxes no ray gets through. The house's end at its floor; below it there are some only where rooms go on downwards. Never fill the space under a house with a block of your own.
    // WHAT A BLOCK PROVES: no ray that starts and ends outside the house gets through it. It is NOT solid everywhere: open shop rooms and loggias reach into it.
    // So it must never make a point of its OWN house dark: for a point inside bounds(copies) use solids() of that house instead, then real rays. cores() of other houses count.
    struct Block {P c,u,v,w,h;};
    std::vector<Block> cores(const std::vector<Copy>& house)const{std::vector<Block> r;for(const Copy& c:house){const auto t=kit.which.find(c.part);if(t!=kit.which.end())for(const Core& k:kit.type[size_t(t->second)].core)r.push_back({c.at+c.u*(k.c.x*c.sx)+c.v*(k.c.y*c.sy)+c.w*(k.c.z*c.sz),c.u,c.v,c.w,{k.h.x*c.sx,k.h.y*c.sy,k.h.z*c.sz}});}return r;}
    // Blocks that ARE solid throughout: the massive middle of every storey, between the rooms at the front and the loggias at the back. Smaller than cores(). No visible point lies inside one,
    // so they may prove darkness for every point, also of their own house. Use solids() for the point's own house, cores() for all others.
    std::vector<Block> solids(const std::vector<Copy>& house)const{std::vector<Block> r;for(const Copy& c:house){const auto t=kit.which.find(c.part);if(t!=kit.which.end())for(const Core& k:kit.type[size_t(t->second)].solid)r.push_back({c.at+c.u*(k.c.x*c.sx)+c.v*(k.c.y*c.sy)+c.w*(k.c.z*c.sz),c.u,c.v,c.w,{k.h.x*c.sx,k.h.y*c.sy,k.h.z*c.sz}});}return r;}
    Box3 bounds(const std::vector<Copy>& house)const{Box3 r;for(const Copy& c:house){const Box3 q=lib.f.bounds(c);r.add(q.lo,q.hi);}return r;}
    // For tests and single houses. An engine puts the copies of many houses into its own tree and calls copy() on the leaves.
    bool copy(const Copy& e,P o,P d,double from,Found& h,bool any=false)const{
        const P r=o-e.at;const double was=h.t;if(!lib.f.trace(e.part,{r.dot(e.u)/e.sx,r.dot(e.v)/e.sy,r.dot(e.w)/e.sz},{d.dot(e.u)/e.sx,d.dot(e.v)/e.sy,d.dot(e.w)/e.sz},from,h,any,(1u^e.seed)*2654435761u+e.name)||h.t>was)return false;
        for(P& a:h.ax)a=e.u*a.x+e.v*a.y+e.w*a.z;h.n=(e.u*(h.n.x/e.sx)+e.v*(h.n.y/e.sy)+e.w*(h.n.z/e.sz)).unit();if(e.dress)h.mat=dressed(e.dress,h.mat);if(e.house)h.house=e.house;return true;
    }
    bool trace(const std::vector<Copy>& house,P o,P d,double from,Found& h,bool any=false)const{bool hit=false;for(const Copy& c:house)if(copy(c,o,d,from,h,any)){hit=true;if(any)return true;}return hit;}
};
}
