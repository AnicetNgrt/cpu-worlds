#pragma once
// Lit windows from afar: a wall whose windows are finer than a pixel gives off the mean light of the rooms behind them.
// Switch PERI_CIV_FARWINDOWS=1; unset or 0: nothing changes. Each place sets it in its own settings.txt.
//
// The brightness is not chosen here. Table looks through real panes into the real furnished rooms of rooms.hpp (Rooms::look: lamps with lumens, walls, curtains, who is at home at this hour)
// for many flats, every half hour of the day and four directions, and keeps the mean in cd/m2 of glass. So near and far come from the same rooms.
//
// What it holds: ONLY light that leaves through windows, shop windows too. Not in it: light of street lamps on the wall, signs, lamp bodies outside (agent a2716aafb23dbe1df).
// From afar to near, one pane as the measure: narrower than a pixel only the mean (share 1), with soft large differences between parts of a house; from two pixels up only real panes (share 0).
// Walls without panes as bodies (forms with their own ray function) get them by calculation: pane() says whether the ray looks through one, and hands over a pane solid with the address of its flat,
// so that Rooms::look shows the real furnished room behind it. No body, no memory. Walls that have panes as bodies: their glow times 1-share, light() times share.
//
//   P cd = farwindows::light(rooms, wall, hour);      wall: see Wall. cd/m2 of WALL, mean over glass and masonry; in engine units times M_PI/250 (civ-lampvalue.hpp, listGlow)
#include "rooms.hpp"
#include "far-fade.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <thread>
#include <vector>
namespace civ::farwindows {
inline bool on(){static const bool yes=[]{const char* e=std::getenv("PERI_CIV_FARWINDOWS");return e&&*e=='1'&&!e[1];}();return yes;}
enum Kind {Home,Work,Evening,Always,Kinds};      // Home: flats. Work: workshops, offices, stores at rest. Evening: inns, tea houses. Always: wards, stations, lit all night
struct Wall {
    double glass=0;                              // share of glass in the wall, 0..1; 0 = no windows, nothing happens
    int kind=Home;unsigned house=0;              // house: any number that belongs to this house and stays (seed of the copy), so that neighbours differ
    double u=0,y=0;                              // the place on the wall in metres: along it and up, in the house's own frame
    double du=0,dy=0;                            // metres of wall one pixel covers along and up: distance * pixel, divided by the slant
    double facing=1;                             // cosine between the ray and the wall's normal
    double storey=3.9,bay=3;                     // height of a storey, width of one window's part of the wall. Three bays are a flat
    int bays=0,storeys=0;                        // so many of them on this wall, counted from u=0 and y=0; 0: no end
    double night=0;                              // share of storeys, six at a time, that work through the night besides the usual one in seven
    bool mixed=false;                            // true: one house with several uses. kind is ignored: every 3 storeys by 12 bays have a use of their own (flats .52, workshops .34, inns .09, lit all night .05); from afar their mean
    P lamps{1,1,1};                              // the lamps of these rooms against the usual ones, colour and strength: a room is lit by its lamps alone, so its light goes with them
    double wide=1.8,high=1.75;                   // one pane, metres. Glass share of the wall: wide*high/(bay*storey), less where the wall has a rim without windows
};
inline double rnd(unsigned a,unsigned b,unsigned c,unsigned d){unsigned h=a*0x9e3779b1u^b*0x85ebca6bu^c*0xc2b2ae35u^d*0x27d4eb2fu;h^=h>>15;h*=0x2c1b3c6du;h^=h>>12;h*=0x297a2d39u;h^=h>>15;return h/4294967296.;}
// In a city without a day of its own some floors work through the night: about one in seven is lit from end to end.
inline bool allLit(const Wall& w,int storey){return w.mixed&&(rnd(w.house,7,unsigned(storey),10)<.14||(w.night>0&&rnd(w.house,8,unsigned(int(std::floor(storey/6.))),11)<w.night));}
// The use of the part of a mixed house around this bay and storey.
inline int useOf(const Wall& w,int bay,int storey){if(!w.mixed)return std::clamp(w.kind,0,Kinds-1);if(allLit(w,storey))return Always;const double q=rnd(w.house,unsigned(int(std::floor(bay/12.))),unsigned(int(std::floor(storey/3.))),9);return q<.52?Home:q<.86?Work:q<.95?Evening:Always;}
struct Table {
    static constexpr int Hours=48,Flats=256;
    struct Entry {P mean;double lit=0;};         // cd/m2 of glass, mean over all flats, dark ones too; and the share of flats that show light at all
    std::array<std::array<Entry,Hours>,Kinds> e;
    explicit Table(const Rooms& rooms){
        const auto one=[&](int job){
            const int kind=job/Hours,k=job%Hours;P sum;int lit=0;
            for(int f=0;f<Flats;++f){
                static constexpr int use[Kinds][4]={{Rooms::Living,Rooms::Living,Rooms::Sleep,Rooms::Kitchen},{Rooms::Craft,Rooms::Craft,Rooms::Craft,Rooms::Study},{Rooms::Tea,Rooms::Tea,Rooms::Tea,Rooms::Tea},{Rooms::Craft,Rooms::Study,Rooms::Craft,Rooms::Study}};
                Solid s;s.kind=Box;s.mat=Pane;s.c={0,0,0};s.u={1,0,0};s.v={0,1,0};s.w={0,0,1};s.h={.65,.65,.01};Rooms::glaze(s,f+1,1.5,1.55,3.,use[kind][f&3],1,2.8);
                Found h;h.what=&s;h.ln={0,0,1};h.local={0,0,.01};h.ax[0]={1,0,0};h.ax[1]={0,1,0};h.ax[2]={0,0,1};h.owner=unsigned(f)*2654435761u+97u*unsigned(kind);h.key=unsigned(f)*7919u;h.mat=Pane;
                P mine;for(const P& d:{P{0,0,-1},P{.7,-.25,-.7},P{-.7,-.25,-.7},P{0,-.7,-.7}}){h.ld=d.unit();mine=mine+rooms.look(h,1e3,kind==Always?11.:k*.5).glow*.25;}
                sum=sum+mine;lit+=.2126*mine.x+.7152*mine.y+.0722*mine.z>1;
            }
            e[size_t(kind)][size_t(k)]={sum*(1./Flats),std::max(.02,double(lit)/Flats)};
        };
        std::vector<std::thread> pool;const int jobs=Kinds*Hours,n=8;for(int t=0;t<n;++t)try{pool.emplace_back([&,t]{for(int j=t;j<jobs;j+=n)one(j);});}catch(...){for(int j=t;j<jobs;j+=n)one(j);}
        for(auto& t:pool)t.join();
    }
    Entry at(int kind,double hour)const{      // between two half hours in a straight line: lights go on one after the other, not all at once
        const double x=2*(hour-24*std::floor(hour/24));const int i=int(x)%Hours,j=(i+1)%Hours;const double w=x-std::floor(x);const auto& q=e[size_t(std::clamp(kind,0,Kinds-1))];
        return {q[size_t(i)].mean*(1-w)+q[size_t(j)].mean*w,q[size_t(i)].lit*(1-w)+q[size_t(j)].lit*w};
    }
};
inline const Table& table(const Rooms& rooms){static const Table t(rooms);return t;}
// How much of this wall's window light is drawn as a mean here; the rest, 1-share, belongs to the real panes (their glow times 1-share). wide, high: a window with its frame, metres.
inline double share(const Wall& w){return 1-std::min(farfade::detail(w.wide,1,w.du),farfade::detail(w.high,1,w.dy));}
inline P light(const Rooms& rooms,const Wall& w,double hour){
    if(!(w.glass>0))return {0,0,0};
    Table::Entry m=table(rooms).at(useOf(w,int(std::floor(w.u/w.bay)),int(std::floor(w.y/w.storey))),hour);
    if(w.mixed){const double own=std::min(farfade::detail(6*w.bay,1,w.du),farfade::detail(1.5*w.storey,1,w.dy));const double rest_=.86*(1-w.night),part[Kinds]={rest_*.52,rest_*.34,rest_*.09,rest_*.05+1-rest_};P all;for(int k=0;k<Kinds;++k)all=all+table(rooms).at(k,hour).mean*part[k];      // parts are told apart only while they are several pixels large, and softly along their edges
        const auto edge=[](double v,double n){const double f=v/n-std::floor(v/n);const double q=std::clamp(std::min(f,1-f)*6,0.,1.);return q*q*(3-2*q);};const bool whole=allLit(w,int(std::floor(w.y/w.storey)));const double k=whole?.95*farfade::detail(.7*w.storey,1,w.dy)*edge(w.y,w.storey):.85*own*edge(w.u,12*w.bay)*edge(w.y,3*w.storey);m.mean=m.mean*k+all*(1-k);}
    // Parts of a house are used differently: 36 m by 5 storeys, changing softly from one to the next, so no edge can be seen. Mean of all: 1.
    const double wide=36,high=5*w.storey,q=std::min(farfade::detail(wide/2,1,w.du),farfade::detail(high/2,1,w.dy));double k=1;
    if(q>0){const double x=w.u/wide,y=w.y/high;const int i=int(std::floor(x)),j=int(std::floor(y));const auto s=[](double v){return v*v*(3-2*v);};const double a=s(x-i),b=s(y-j);const auto r=[&](int e,int f){return 2*rnd(w.house,unsigned(i+e),unsigned(j+f),1)-1;};
        k+=q*(w.mixed?.3:.7)*((r(0,0)*(1-a)+r(1,0)*a)*(1-b)+(r(0,1)*(1-a)+r(1,1)*a)*b);}
    const double c=std::clamp(w.facing,0.,1.),through=1-(.08+.92*std::pow(1-c,5));
    m.mean=m.mean*(w.glass*k*through);return {m.mean.x*w.lamps.x,m.mean.y*w.lamps.y,m.mean.z*w.lamps.z};
}
// The pane this ray looks through, if any. s: the pane for Found::what; local: the point on it, x along the wall, y up, z outwards; owner, key: name of the flat's house and of the pane; hour: the one to ask Rooms::look with.
struct Look {Solid s;P local;unsigned owner=0,key=0;double hour=0;int kind=Home;};
inline bool pane(const Wall& w,double hour,Look& q){
    if(!(w.glass>0))return false;const int i=int(std::floor(w.u/w.bay)),j=int(std::floor(w.y/w.storey));if((w.bays&&(i<0||i>=w.bays))||(w.storeys&&(j<0||j>=w.storeys)))return false;
    const double x=w.u-(i+.5)*w.bay,y=w.y-j*w.storey-1.65;if(std::abs(x)>w.wide/2||std::abs(y)>w.high/2)return false;      // middle of the pane 1.65 m over the floor
    const int flat=int(std::floor(i/3.)),in=i-3*flat,kind=useOf(w,i,j);const unsigned name=unsigned(int(rnd(w.house,unsigned(flat),unsigned(j),5)*8388607.));
    static constexpr int use[Kinds][4]={{Rooms::Living,Rooms::Living,Rooms::Sleep,Rooms::Kitchen},{Rooms::Craft,Rooms::Craft,Rooms::Craft,Rooms::Study},{Rooms::Tea,Rooms::Tea,Rooms::Tea,Rooms::Tea},{Rooms::Craft,Rooms::Study,Rooms::Craft,Rooms::Study}};      // the same mixture as in Table
    q.s=Solid{};q.s.kind=Box;q.s.mat=Pane;q.s.c={0,0,0};q.s.u={1,0,0};q.s.v={0,1,0};q.s.w={0,0,1};q.s.h={w.wide/2,w.high/2,.01};Rooms::glaze(q.s,int(name)+1,(in+.5)*w.bay,1.65,3*w.bay,use[kind][name&3],3,w.storey-.6);
    q.local={x,y,.01};q.owner=w.house*2654435761u+97u*unsigned(kind);q.key=name*31u+unsigned(in);q.hour=kind==Always?11.:hour;q.kind=kind;return true;
}
}
