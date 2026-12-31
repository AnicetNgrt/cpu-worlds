#include <algorithm>
#include <new>
#include <type_traits>
#include <cstring>
#include <malloc.h>
#define PERI_CIV_PRIME_ROOM 1
// sign_word.py was here
// The new city behind civ-city.hpp: houses of the kit (civ/structure/house_at.hpp), streets, rays. Compiled on its own.
//   PERI_CIV_PLACE   text written by eng.py from the plan's starter.json; must exist when PERI_CIV=1
//   PERI_CIV_OPEN=n  rays for the visible share of the sky, usual 6     PERI_CIV_SUN=n  rays across the main sun's disc, usual 4
//   PERI_CIV_PROBE=f appends where the engine's land was hit (metres from the planet's centre), to compare heights
#include "still.hpp"
#include "civ-city.hpp"
#include "civ-fair.hpp"
#include "civ-cutgrid.hpp"
#include "civ-rays.hpp"
#include "house_at.hpp"
#if __has_include("mark.hpp")                                      // from ready-4b on: the kit takes the plan's own chart and says what it built
#include "mark.hpp"
#define CIV_KIT_PLAN
#endif
#include "edge-plain.hpp"
#include "way.hpp"
#include "track.hpp"
#include "sett.hpp"
#include "square.hpp"
#include "rooms.hpp"
#include "cloth.hpp"
#include "wood.hpp"
#include "civ/worlds/engine/metal.hpp"                              // full path: the renderer has a metal.hpp of its own
#include <typeinfo>
#include <map>
#include <deque>
#include <array>
#include <string>
#include <unordered_map>
#include "civ-widetree.hpp"
#include "civ-form.hpp"
#include "civ-lampray.hpp"
#include "civ-sunlist.hpp"                                         // shadowkeep: PERI_CIV_SUNLIST=1
#include "civ-points.hpp"                                          // PERI_CIV_POINTS=1: lamps smaller than a pixel
#include "civ-ahead.hpp"
#include "civ-means-file.hpp"
#include "civ-clock.hpp"
#include "civ-skybake.hpp"                                        // civ/light/sky-1, frozen: the open sky and the light off walls, stored once per picture
#include "civ-dusk.hpp"
#if __has_include("civ-forms.hpp")
#if __has_include("civ/clusters/great.hpp")
#include "civ/clusters/great.hpp"
#include "civ/clusters/works_tonight.hpp"               // PERI_CIV_WORKSFILE: great works, small bridges, cooling tower                                 // a20b87f1235b2f508: the great works as copies of the kit
#define CIV_GREAT
#endif
#include "quay.hpp"
#include "terrace_front.hpp"
#include "shore_use.hpp"
#include "moored.hpp"
#include "garden_plots.hpp"
#include "boardwalk.hpp"
#include "civ-forms.hpp"                                          // static Make maker(const std::string&): the forms known by name
#else
#include <string>
namespace civcity{static Make maker(const std::string&){return nullptr;}}
#endif
#if __has_include("civ/structure/pieces.hpp")
#include "civ/structure/pieces.hpp"                               // a2c83e464e2b0024c: std::vector<civ::Copy> civ::pieces(HouseKit&,const std::string& name,P at,double spin,double size,unsigned seed)
#define CIV_PIECES
#endif
#include "civ-glass.hpp"                                          // rooms: clear glass before furnished rooms
#include "civ/worlds/engine/wares.hpp"                               // what shops put out on the street
#include "civ-hollow.hpp"
#include "civ-lampvalue.hpp"
#include "civ-waylamps.hpp"
#include "civ-shops.hpp"                                          // rooms: hours, shutters and dust of the shops
#include "civ/structure/bath-house.hpp"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <memory>
#include <thread>
#include <vector>
#include <string>
#include "tone-kit.hpp"
#include "yard-look.hpp"
namespace civcity {
inline namespace v11 {
using namespace civ;
static int number(const char* name,int usual){const char* p=std::getenv(name);return p?std::atoi(p):usual;}
static int number_(const char* name,int usual){static const int q=number("PERI_CIV_SIGNS",1)?number(name,usual):0;return q;}      // asked once: only for one name, PERI_CIV_NIGHT=0 or PERI_CIV_SIGNS=0 leaves the mirrors as they were
static int pointing(){static const int on=[]{const int q=int(number("PERI_CIV_POINTS",1));if(!q)std::fprintf(stderr,"PERI_CIV FAULT: this place has small lamps, but PERI_CIV_POINTS=0: from far they are left to chance\n");return q;}();return on;}      // lamps smaller than a pixel. 1: on. 3, only for measuring: small and large bodies black, no points
[[noreturn]] static void stop(const std::string& why){std::fprintf(stderr,"PERI_CIV: %s\n",why.c_str());std::exit(9);}       // never a silent empty town
struct Cut {double x,z,ax,az,hx,hz,y,tilt,over=6;};             // land to leave out: middle, axis, half sizes, level of the paving there, slope along the axis, how far above it
struct Floor {double x,z,ax,az,hx,hz,low,high;};                // rectangle on the ground: middle, long axis, half sizes, heights
struct Wish {Make make;P at;double spin;unsigned seed;};          // a `form` line of place.txt
struct Posed {                                                  // one form as it stands in this picture
    std::shared_ptr<const Form> form;P at;double c,s;
    P into(P q)const{return {q.x*c-q.z*s,q.y,q.x*s+q.z*c};}
    P back(P q)const{return {q.x*c+q.z*s,q.y,q.z*c-q.x*s};}
    bool near(P o,P d,double from,double far)const{                // o, d in the form's axes
        const double a[3]={o.x,o.y,o.z},b[3]={d.x,d.y,d.z},l[3]={form->lo.x,form->lo.y,form->lo.z},h[3]={form->hi.x,form->hi.y,form->hi.z};
        for(int i=0;i<3;++i){
            if(std::abs(b[i])<1e-12){if(a[i]<l[i]||a[i]>h[i])return false;continue;}
            const double p=(l[i]-a[i])/b[i],q=(h[i]-a[i])/b[i];from=std::max(from,std::min(p,q));far=std::min(far,std::max(p,q));
        }
        return from<=far;
    }
};
// All forms of a picture with a tree over their boxes, so that a hundred of them cost a ray little.
struct Crowd {
    double clock=-1;                                                    // seconds these forms were made for, for the people behind panes (put-shopfolk.py)
    struct Node {P lo,hi;int a,b;};                                    // b<0: forms a..a-b, else the two nodes a and b
    std::vector<Posed> all;std::vector<Node> node;std::vector<LampSpot> light;std::vector<int> airy;      // light: every lamp that is on in this picture; airy: forms that glow in the air
    void add(Posed q){all.push_back(std::move(q));}
    // Of lamps `from` to `to` of a list: the 6 that give most light in a cell of 6 m, for walls seen in wet ground and glass, and the 12 for the gloss of small bulbs in a cell of 12 m. Any thread may ask; the answer depends on nothing but the lamps.
    struct Nearby {
        using Best=std::vector<std::pair<float,int>>;std::vector<LampSpot> own;const LampSpot* l;int count,first;bool all;std::unordered_map<long long,std::vector<int>> grid;struct Shelf {std::mutex gate;std::unordered_map<long long,Best> lit,gloss,litOld,glossOld;};
        static size_t keep(){static const size_t n=[]{const char* q=std::getenv("PERI_CIV_NEARSLIM");const long v=q?std::atol(q):0;return size_t(v<=0?0:v==1?1024:v);}();return n;}      // PERI_CIV_NEARSLIM: near-keep.py
        mutable std::array<Shelf,64> shelf;
        static long long key(int x,int y,int z){return ((long long)x*1000003+(long long)z)*1009+(long long)y;}static int at(double x,double w){return int(std::floor(x/w));}
        // spots: lamps that stay where they are for good, or a copy of those that don't. first: number of the first one in the crowd's list. all_: big ones have a gloss too
        Nearby(const LampSpot* spots,int n,int first_,bool all_,bool copy):l(spots),count(n),first(first_),all(all_){if(copy){own.assign(spots,spots+n);l=own.data();}for(int i=0;i<n;++i)grid[key(at(l[i].at[0],12),at(l[i].at[1],12),at(l[i].at[2],12))].push_back(i);}
        static double most(const LampSpot& q){return std::max({q.power[0],q.power[1],q.power[2]});}
        Best find(int cx,int cy,int cz,bool lit)const{                 // in the cell's own numbers
            const double W=lit?6:12;const P c{(cx+.5)*W,(cy+.5)*W,(cz+.5)*W};Best all_;const int gx=at(c.x,12),gy=at(c.y,12),gz=at(c.z,12),k=lit?3:4,ky=lit?3:1;
            for(int x=-k;x<=k;++x)for(int y=-ky;y<=ky;++y)for(int z=-k;z<=k;++z){const auto g=grid.find(key(gx+x,gy+y,gz+z));if(g==grid.end())continue;for(int n:g->second){
                const LampSpot& q=l[n];const double m=most(q);const P e=c-P{q.at[0],q.at[1],q.at[2]};const double rr=e.dot(e);
                if(lit){const double r=std::min({24.,double(q.reach),std::sqrt(m/.002)});const int kk=int(std::ceil(r/6));if(rr>(r+5.2)*(r+5.2)||std::abs(cx-at(q.at[0],6))>kk||std::abs(cy-at(q.at[1],6))>kk||std::abs(cz-at(q.at[2],6))>kk)continue;all_.push_back({float(m/(rr+9)),n+first});}
                else{if(!all&&q.size>.1f)continue;const int kk=m>.02?4:2;if(std::abs(cx-at(q.at[0],12))>kk||std::abs(cy-at(q.at[1],12))>1||std::abs(cz-at(q.at[2],12))>kk)continue;all_.push_back({float(m/(rr+36)),n+first});}}}
            const size_t n=std::min<size_t>(lit?6:12,all_.size());std::partial_sort(all_.begin(),all_.begin()+std::ptrdiff_t(n),all_.end(),[](const auto& a,const auto& b){return a.first!=b.first?a.first>b.first:a.second<b.second;});all_.resize(n);if(keep())all_.shrink_to_fit();return all_;}
        void ask(P p,bool lit,std::array<std::pair<float,int>,24>& to,int& n)const{
            const double W=lit?6:12;const int x=at(p.x,W),y=at(p.y,W),z=at(p.z,W);const long long id=key(x,y,z);Shelf& s=shelf[size_t((unsigned long long)(id*0x9E3779B97F4A7C15ull)>>58)];std::lock_guard<std::mutex> hold(s.gate);auto& map=lit?s.lit:s.gloss;auto q=map.find(id);
            if(q==map.end()&&keep()){auto& old=lit?s.litOld:s.glossOld;Best b;const auto o=old.find(id);if(o!=old.end()){b=std::move(o->second);old.erase(o);}else b=find(x,y,z,lit);if(map.size()>=keep()){old=std::move(map);map=std::unordered_map<long long,Best>();}q=map.emplace(id,std::move(b)).first;}
            if(q==map.end())q=map.emplace(id,find(x,y,z,lit)).first;for(const auto& e:q->second)to[size_t(n++)]=e;}
    };
    size_t bulbs=0;std::shared_ptr<const Nearby> town,mine;             // bulbs: the first so many of light are lamps of the houses and streets, the rest signs and stalls; of those only the small ones have a gloss
    void spread(const std::vector<LampSpot>& fixed,std::shared_ptr<const Nearby> known=nullptr){                    // cheap: only sorts the lamps into a grid, those of the town once for good
        town.reset();if(known)town=std::move(known);else if(bulbs&&bulbs==fixed.size()){static std::mutex gate;static std::shared_ptr<const Nearby> kept;static const LampSpot* of=nullptr;static size_t n=0;std::lock_guard<std::mutex> hold(gate);if(!kept||of!=fixed.data()||n!=fixed.size()){kept=std::make_shared<Nearby>(fixed.data(),int(fixed.size()),0,true,false);of=fixed.data();n=fixed.size();}town=kept;}
        else if(bulbs)town=std::make_shared<Nearby>(light.data(),int(bulbs),0,true,true);      // shops with hours of their own: only some of the town's lamps burn
        mine=light.size()>bulbs?std::make_shared<Nearby>(light.data()+bulbs,int(light.size()-bulbs),int(bulbs),false,true):nullptr;}
    struct Few {std::array<int,12> n;int count=0;const int* begin()const{return n.data();}const int* end()const{return n.data()+count;}};
    Few nearest(P p,bool lit)const{std::array<std::pair<float,int>,24> a;int n=0;if(town)town->ask(p,lit,a,n);if(mine)mine->ask(p,lit,a,n);std::sort(a.begin(),a.begin()+n,[](const auto& x,const auto& y){return x.first!=y.first?x.first>y.first:x.second<y.second;});Few f;f.count=std::min(n,lit?6:12);for(int i=0;i<f.count;++i)f.n[size_t(i)]=a[size_t(i)].second;return f;}
    static Box3 around(const Posed& q){
        Box3 r;for(int i=0;i<8;++i){const P c=q.at+q.back({i&1?q.form->hi.x:q.form->lo.x,i&2?q.form->hi.y:q.form->lo.y,i&4?q.form->hi.z:q.form->lo.z});r.add(c,c);}return r;
    }
    struct Slim {double x,z;Box3 box;int is;};                          // a form while the tree is made: where it stands, its box, its number
    int split(std::vector<Slim>& l,int a,int e){
        const int me=int(node.size());node.push_back({});Box3 r;for(int i=a;i<e;++i)r.add(l[size_t(i)].box.lo,l[size_t(i)].box.hi);
        Node n{r.lo-P{.001,.001,.001},r.hi+P{.001,.001,.001},a,a-e};
        if(e-a>2){
            const bool x=r.hi.x-r.lo.x>r.hi.z-r.lo.z;const int m=(a+e)/2;
            if(x)std::nth_element(l.begin()+a,l.begin()+m,l.begin()+e,[](const Slim& p,const Slim& q){return p.x<q.x;});else std::nth_element(l.begin()+a,l.begin()+m,l.begin()+e,[](const Slim& p,const Slim& q){return p.z<q.z;});n.a=split(l,a,m);n.b=split(l,m,e);
        }
        node[me]=n;return me;
    }
    // Every box once, small records sorted; the forms follow in the order found.
    std::vector<Slim> sorted(){std::vector<Slim> l(all.size());for(size_t i=0;i<l.size();++i)l[i]={all[i].at.x,all[i].at.z,around(all[i]),int(i)};node.reserve(l.size()*2);split(l,0,int(l.size()));std::vector<Posed> now;now.reserve(all.size());for(const Slim& q:l)now.push_back(std::move(all[size_t(q.is)]));all=std::move(now);return l;}
    wide::Tree eight;                                                  // the same boxes, eight to a node: PERI_CIV_WIDE=1
    void close(){if(all.empty())return;const auto l=sorted();if(wide::on()){eight.clear();for(size_t i=0;i<l.size();++i)eight.add(int(i),l[i].box.lo,l[i].box.hi);eight.close();}}
    // Boxes made anew after forms were exchanged one for one; the order of the forms stays, so numbers kept elsewhere (airy) stay right.
    void refit(){for(size_t i=node.size();i-->0;){Node& n=node[i];Box3 r;if(n.b<0){for(int k=n.a;k<n.a-n.b;++k){const Box3 q=around(all[size_t(k)]);r.add(q.lo,q.hi);}n.lo=r.lo-P{.001,.001,.001};n.hi=r.hi+P{.001,.001,.001};}else for(const int k:{n.a,n.b}){const Node& c=node[size_t(k)];if(k==n.a){n.lo=c.lo;n.hi=c.hi;}else{n.lo={std::min(n.lo.x,c.lo.x),std::min(n.lo.y,c.lo.y),std::min(n.lo.z,c.lo.z)};n.hi={std::max(n.hi.x,c.hi.x),std::max(n.hi.y,c.hi.y),std::max(n.hi.z,c.hi.z)};}}}
        if(wide::on()){eight.clear();for(size_t i=0;i<all.size();++i){const Box3 b=around(all[i]);eight.add(int(i),b.lo,b.hi);}eight.close();}}
    bool empty()const{return all.empty();}
    // use(form) for every form whose box may be met; it may shorten far, and ends the walk by returning true.
    template<class Use> bool walk(P o,P d,double from,const double& far,Use use)const{
        if(all.empty())return false;if(eight.ready()&&wide::Tree::fits(o))return eight.walk(o,d,from,far,[&](int i){return use(all[size_t(i)]);});
        const auto inv=[](double e){return 1/(std::abs(e)<1e-14?1e-14:e);};const double ix=inv(d.x),iy=inv(d.y),iz=inv(d.z);int st[64],n=0;st[n++]=0;
        while(n){
            const Node& c=node[st[--n]];const double ax=(c.lo.x-o.x)*ix,bx=(c.hi.x-o.x)*ix,ay=(c.lo.y-o.y)*iy,by=(c.hi.y-o.y)*iy,az=(c.lo.z-o.z)*iz,bz=(c.hi.z-o.z)*iz;
            if(std::max({std::min(ax,bx),std::min(ay,by),std::min(az,bz),from})>std::min({std::max(ax,bx),std::max(ay,by),std::max(az,bz),far}))continue;
            if(c.b>=0){st[n++]=c.a;st[n++]=c.b;continue;}
            for(int i=c.a;i<c.a-c.b;++i)if(use(all[i]))return true;
        }
        return false;
    }
};
static bool setts(){static const bool on=[]{const char* n=std::getenv("PERI_CIV_SETT");return n&&*n=='1';}();return on;}
struct Place {
    std::unordered_map<int,std::array<double,2>> pavings;std::unordered_map<unsigned,std::array<double,2>> laidAs;      // kind of stones and age: by number of the way, and by seed of its pattern
    std::unordered_map<unsigned,square::Square> squares;const square::Square* squareOf(unsigned seed)const{if(squares.empty())return nullptr;const auto k=squares.find(seed);return k==squares.end()?nullptr:&k->second;}
    void layAs(sett::Lane& q)const{if(laidAs.empty())return;const auto k=laidAs.find(q.seed);if(k!=laidAs.end()){q.kind=int(k->second[0]);q.age=k->second[1];}}
    std::vector<Wish> wishes;Hollows hollows;                      // hollows: halls carved into the land's rock, see civ-hollow.hpp
    int boxFrom=0,boxTo=0;                                        // PERI_CIV_BOXES=2: these solids of the town's own part are stand-ins, drawn pink
    bool standIn(const Solid* s)const{const auto& all=kit.lib.f.part[root].solid;return boxTo>boxFrom&&s&&s>=all.data()+boxFrom&&s<all.data()+boxTo;}
    // EVERY ray that asks for something of ours goes through here: bodies of the kit, and the rock round our halls.
    bool trace(P o,P d,double from,Found& h,bool any=false,bool root_=false)const{      /*root*/
        const bool hit=kit.lib.f.trace(root,o,d,from,h,any,1,nullptr,root_);if(hollows.empty()||(hit&&any))return hit;
        Found g;g.t=h.t;if(!hollows.rock(o,d,from,g))return hit;h=g;return true;
    }
    std::unordered_map<int,char> beneath;                               // of these: the longer ones 3 cm lower, seen only in the wedge at a bend
    struct Paved {way::Ground g;double phase=0;int as=-1,kind=0;double shift=0;int yard=-1;};std::vector<std::vector<std::array<double,4>>> yards;              // phase: makes `along` count from the start of the way, whatever the picture's middle; as: a wedge between two pieces wears the pattern of this one
    std::unordered_map<int,Paved> grounds;                        // paving: solid of the town's own part -> its way
    std::unordered_map<long long,std::vector<int>> cutsAt;              // cuts by cells of 16 m
    static long long cell(double x,double z){return (long long)std::floor(x/16)*1000003+(long long)std::floor(z/16);}
    const Paved* ground(const Solid* s)const{
        const auto& all=kit.lib.f.part[root].solid;if(all.empty()||s<all.data()||s>=all.data()+all.size())return nullptr;const auto g=grounds.find(int(s-all.data()));return g==grounds.end()?nullptr:&g->second;
    }
    struct Foot {double x,z,ax,az,hx,hz,level[4];};                    // a house's rectangle and the ground at its corners: front left, front right, back left, back right
    // Age and damp of each house, from `aged AGE DAMP` lines in the order of the houses; `old x z(north) spin half depth low high AGE DAMP` for anything else, a wall or a part of a house: a rectangle placed as `front`, from low to high; the smallest one wins. See civ/worlds/ready-aged-745.
    struct Aged {double age=-1,damp=0;};std::vector<Aged> aged;struct Old {double x,z,s,c,half,deep,low,high;Aged a;};std::vector<Old> olds;std::unordered_map<long long,std::vector<int>> oldAt;
    // `wet x z(north) spin half y_top length amount`: water leaves the stone here, a spout (half under .4) or a coping, a leaking gutter.
    struct Wet {double x,z,s,c,half,top,len,amount;};std::vector<Wet> wets;std::unordered_map<long long,std::vector<int>> wetAt;
    void wetting(wall::Cause& q,P p,P n)const{
        const auto it=wetAt.find(cell(p.x,p.z));if(it==wetAt.end()||std::abs(n.y)>.7)return;
        for(int i:it->second){const Wet& w=wets[size_t(i)];const double dx=p.x-w.x,dz=p.z-w.z,x=dx*w.c-dz*w.s,z=dx*w.s+dz*w.c,D=w.top-p.y;if(D<=0||D>w.len*1.1||std::abs(z)>.30+.2*D||std::abs(x)>w.half+(w.half<.4?.5:0)||n.x*w.s+n.z*w.c>-.5||w.amount*(w.half<.4?2:1)<=q.run*(q.runHalf<.4?2:1))continue;q.run=w.amount;q.runX=x;q.runHalf=w.half;q.runDown=D;q.runLen=w.len;}}
    void closeAges(){for(size_t i=0;i<olds.size();++i){const Old& c=olds[i];const double r=std::hypot(c.half,c.deep);for(double x=std::floor((c.x-r)/16)*16;x<=c.x+r;x+=16)for(double z=std::floor((c.z-r)/16)*16;z<=c.z+r;z+=16)oldAt[cell(x+8,z+8)].push_back(int(i));}
        for(size_t i=0;i<wets.size();++i){const Wet& c=wets[i];const double r=c.half+3;for(double x=std::floor((c.x-r)/16)*16;x<=c.x+r;x+=16)for(double z=std::floor((c.z-r)/16)*16;z<=c.z+r;z+=16)wetAt[cell(x+8,z+8)].push_back(int(i));}}
    // How much this side lies in the shade, by its direction: 32 directions round, 9 slopes, made once.
    double shady(P n)const{
        static const std::array<float,33*9> t=[&]{std::array<float,33*9> q{};const P axis=inside({0,1,0}).unit();for(int i=0;i<=32;++i)for(int j=0;j<9;++j){const double a=2*M_PI*i/32,y=std::clamp(j/4.-1,-.999,.999),r=std::sqrt(1-y*y);q[size_t(j*33+i)]=float(wall::shaded({r*std::cos(a),y,r*std::sin(a)},{0,1,0},axis));}return q;}();
        double u=std::atan2(n.z,n.x)/(2*M_PI);u=(u-std::floor(u))*32;const double v=(std::clamp(n.y,-1.,1.)+1)*4;const int i=std::min(31,int(u)),j=std::min(7,int(v));const double a=u-i,b=v-j;const auto at=[&](int x,int y){return double(t[size_t(y*33+x)]);};
        return (at(i,j)*(1-a)+at(i+1,j)*a)*(1-b)+(at(i,j+1)*(1-a)+at(i+1,j+1)*a)*b;}
    void aging(wall::Cause& q,P p,P n)const{
        if(!wets.empty())wetting(q,p,n);
        if(aged.empty()&&olds.empty())return;const Aged* a=nullptr;double best=1e9;const long long here=cell(p.x,p.z);
        if(oldAt.count(here))for(int i:oldAt.at(here)){const Old& c=olds[size_t(i)];const double x=p.x-c.x,z=p.z-c.z;if(c.half*c.deep<best&&p.y>c.low&&p.y<c.high&&std::abs(x*c.c-z*c.s)<c.half&&std::abs(x*c.s+z*c.c)<c.deep){best=c.half*c.deep;a=&c.a;}}
        if(!a&&!aged.empty()&&feetAt.count(here)){best=1.5;for(int i:feetAt.at(here)){const Foot& f=feet[size_t(i)];const double x=p.x-f.x,z=p.z-f.z,out=std::max({std::abs(x*f.ax+z*f.az)-f.hx,std::abs(z*f.ax-x*f.az)-f.hz,0.});if(out>=best)continue;best=out;a=&aged[size_t(i)];}}
        if(!a||a->age<0)return;const double up_=std::clamp((n.y-.3)/.4,0.,1.);q.age=a->age;q.damp=std::clamp(a->damp*(.05+std::max(shady(n),.5*up_))/.55,0.,1.2);}      // what lies flat keeps its rain, also in the sun
    std::vector<Foot> feet;std::unordered_map<long long,std::vector<int>> feetAt;struct Stand {P at;unsigned lane=0,quarter=0;};std::unordered_map<unsigned,Stand> stands;struct Ward {unsigned lane,quarter;};std::vector<Ward> wards;      // stands: house number of a set piece -> where it stands
    double over(P p,unsigned house)const{const auto s=stands.find(house);return s!=stands.end()?p.y-s->second.at.y:above(p);}      // metres over the foot, also for set pieces
    // Which part of the town the house at this point stands in, by the middle of its rectangle; 0 where no house stands or no building colour is asked for.
    unsigned district(P p,double size,unsigned key,unsigned house=0)const{
        if(!building::here().on)return 0;if(house)if(const auto s=stands.find(house);s!=stands.end())return key==877u?s->second.lane:s->second.quarter;const auto near=feetAt.find(cell(p.x,p.z));if(near==feetAt.end())return 0;double best=1.5;const Foot* of=nullptr;
        for(int i:near->second){const Foot& f=feet[size_t(i)];const double x=p.x-f.x,z=p.z-f.z,out=std::max({std::abs(x*f.ax+z*f.az)-f.hx,std::abs(z*f.ax-x*f.az)-f.hz,0.});if(out<best){best=out;of=&f;}}
        if(!of)return 0;if(const size_t i=size_t(of-feet.data());i<wards.size())return key==877u?wards[i].lane:wards[i].quarter;return building::district(of->x,of->z,size,key);
    }
    // Metres above the ground at the foot of the house this point belongs to; 1e9 where no house stands. For the stored means: no ray needed.
    double above(P p)const{
        const auto near=feetAt.find(cell(p.x,p.z));if(near==feetAt.end())return 1e9;double best=1.5,high=1e9;       // balconies and eaves reach out up to 1.5 m
        for(int i:near->second){const Foot& f=feet[size_t(i)];const double x=p.x-f.x,z=p.z-f.z,a=x*f.ax+z*f.az,b=z*f.ax-x*f.az,out=std::max({std::abs(a)-f.hx,std::abs(b)-f.hz,0.});if(out>=best)continue;best=out;
            const double u=std::clamp(.5+.5*a/f.hx,0.,1.),v=std::clamp(.5+.5*b/f.hz,0.,1.);high=p.y-((f.level[0]*(1-u)+f.level[1]*u)*(1-v)+(f.level[2]*(1-u)+f.level[3]*u)*v);}
        return high;
    }
    // planned: the house in the plan's own chart (x, street level, -z of the plan; heights above the sea). The kit gets only this, never a place counted from the middle of a picture.
    struct More {int use=-1;double ground[4]={NAN,NAN,NAN,NAN},free=0;bool planned=false;P at;double low=0,own[4]{},spin=0;};
    // Walls at the quay that stand in the damp of the river, see wall::Cause::quay
    struct Shore {double x,z,s,c,half,foot;};std::vector<Shore> shores;std::unordered_map<long long,std::vector<int>> shoreAt;
    static long long shoreCell(double x,double z){return (long long)std::floor(x/16)*1000003+(long long)std::floor(z/16);}
    bool byWater(P p,P out,double& foot,double& corner)const{
        for(int i=-1;i<2;++i)for(int j=-1;j<2;++j){const long long id=shoreCell(p.x+16*i,p.z+16*j);if(!shoreAt.count(id))continue;
            for(int n:shoreAt.at(id)){const Shore& q=shores[size_t(n)];const double dx=p.x-q.x,dz=p.z-q.z,x=dx*q.c-dz*q.s,z=dx*q.s+dz*q.c;
                if(std::abs(x)<q.half+.02&&std::abs(z)<.08&&p.y>q.foot-.3&&p.y<q.foot+2.8&&out.x*q.s+out.z*q.c<-.9){foot=q.foot;corner=std::max(0.,q.half-std::abs(x));return true;}}}
        return false;}
    struct Block {double x,z,low[2],high[2],ax,az,hx,hz;int mat;};      // STAND-IN for a great work of the plan until its real form exists
    shops::List shopList;wares::Plan warePlan;
    std::shared_ptr<pts::Store> pointStore=std::make_shared<pts::Store>();std::vector<More> more;std::vector<size_t> workLamps;std::vector<LampSpot> lamps;                  // from PERI_CIV_EXTRA: `lot` per house in the order of place.txt, `lamp` per street lamp
    static constexpr double shining=2500;                               // cd/m2 of a lamp's body, a70b2d80e634ea75e allows 100 to 3000; its light follows from its size
    // Colour and strength of a lamp by kind (large hoods in the street are alike, small ones at houses differ) and age (old ones up to a quarter weaker and redder).
    // Smooth in the planet's own coordinates: the same lamp has the same colour in every picture, wherever that picture's middle lies.
    P tint(P local,double size)const{
        const P q=origin+outside(local);const auto wave=[&](double a,double b,double c,double long_){return .5+.5*std::sin((q.x*a+q.y*b+q.z*c)/long_);};
        const double kind=.5*wave(.61,.33,.72,1.9)+.5*wave(-.42,.81,.41,3.1),age=wave(.27,-.55,.79,2.3);const P a=size>.13?P{1,.69,.39}:P{1,.60,.29},b=size>.13?P{1,.75,.46}:P{1,.82,.64};
        P c=a+(b-a)*kind;c={c.x,c.y*(1-.06*age),c.z*(1-.14*age)};return c*((1-.25*age)/(.2126*c.x+.7152*c.y+.0722*c.z));
    }
    void lampsOf(int which,P at,P u,P v,P w,int deep=0){                 // every glowing body of the kit, wherever it hangs
        const Part& q=kit.lib.f.part[size_t(which)];
        for(const Solid& s:q.solid)if(s.mat==Lamp){
            const double k=std::cbrt(u.size()*v.size()*w.size()),a=s.h.x*k,b=s.h.y*k,c=s.h.z*k;
            const double area=s.kind==Oval?4*M_PI*std::pow((std::pow(a*b,1.6)+std::pow(a*c,1.6)+std::pow(b*c,1.6))/3,1/1.6):8*(a*b+a*c+b*c);
            const P p=at+u*s.c.x+v*s.c.y+w*s.c.z,power=tint(p,std::max({s.h.x,s.h.y,s.h.z}))*(M_PI*shining*area/(4*M_PI)/250);
            Cluster_* const group=s.kind==Oval?clusterAt(p):nullptr;const size_t had_=lamps.size();P give=power;if(s.kind==Cylinder){workLamps.push_back(lamps.size());give=tint(p,std::max({s.h.x,s.h.y,s.h.z}))*(peri::civ::lampvalue::workTube*(2*b/1.2)/(4*M_PI)/250);}if(!group)lamps.push_back({{float(p.x),float(p.y),float(p.z)},{float(give.x),float(give.y),float(give.z)},float(std::max({a,b,c}))});
            else if(group->lamp<0){const P m=group->at,g=give*double(group->n);group->lamp=int(lamps.size());lamps.push_back({{float(m.x),float(m.y),float(m.z)},{float(g.x),float(g.y),float(g.z)},float(.21+std::max({a,b,c}))});}
            if(const bool beamed_=s.kind==Oval&&s.h.x==s.h.z&&std::abs(s.h.x-.85*s.h.y)<1e-6;beamed_&&lamps.size()>had_){LampSpot& l=lamps.back();const P down=v.unit()*-1.;l.aim[0]=float(down.x);l.aim[1]=float(down.y);l.aim[2]=float(down.z);l.edge=group?-.25f:-.30f;l.full=group?.83f:.54f;}      // only where the hood is open
            if(pointing()){                                             // the same brightness as the body has in trace()
                const bool tube=s.kind==Cylinder;const P face=tint(p,std::max({s.h.x,s.h.y,s.h.z}))*((tube?double(peri::civ::lampvalue::tubeBrightness(float(peri::civ::lampvalue::workTube*(2*s.h.y/1.2)),float(s.h.x),float(2*s.h.y))):shining)*M_PI/250),half=v*s.h.y;const double r=s.kind==Oval?std::max({a,b,c}):std::sqrt(a*a+b*b+c*c);
                pointStore->bulb.push_back({{float(p.x),float(p.y),float(p.z)},{float(face.x),float(face.y),float(face.z)},{float(half.x),float(half.y),float(half.z)},float(r),float(std::max({s.h.x,s.h.y,s.h.z})),float(tube?M_PI*a*b:M_PI*r*r*1.0201),group?group->lamp:int(lamps.size()-1),tube});
            }
            // Under a hood (Houses2::hood: body .85 r, r, .85 r; opening 2 r wide, .35 r below the middle) the metal inside sends light down too.
            // It catches .59 of the body's light; dark bronze returns about .12 of that, a quarter meets the body again: .2 of the body's own strength straight down. White enamel would give over 1.
            if(s.kind==Oval&&s.h.x==s.h.z&&std::abs(s.h.x-.85*s.h.y)<1e-6){
                if(group&&group->down>=0)continue;const double all=group?.2*group->n:.2;if(group)group->down=int(lamps.size());
                const P down=v.unit()*-1.,o=(group?group->at:p)+down*(.35*b);LampSpot l{{float(o.x),float(o.y),float(o.z)},{float(power.x*all),float(power.y*all),float(power.z*all)},float(group?.21+1.9*b:1.9*b)};
                l.aim[0]=float(down.x);l.aim[1]=float(down.y);l.aim[2]=float(down.z);l.edge=0;l.full=1;l.reach=12;lamps.push_back(l);
            }
        }
        if(deep<12)for(const Copy& c:q.copy){const auto turn=[&](P e){return u*e.x+v*e.y+w*e.z;};lampsOf(c.part,at+turn(c.at),turn(c.u*c.sx),turn(c.v*c.sy),turn(c.w*c.sz),deep+1);}
    }
    // A street lamp: post or wall bracket, arm, hood, and the glowing body under it.
    // Lumens of a hood lamp of size r at the brightness `shining`: 4 pi * shining * area / 4 with area = 10.17 r r for its body.
    static double lampSize(double lumens){return lumens>0?std::sqrt(lumens/(M_PI*shining*10.17)):.14;}
    std::unordered_map<int,int> kinds;                                  // ways that are not paved: number, kind
    // Several slim heads on one low post are one lamp for the light: the first body that is met brings the light of all, the others are only seen.
    static int headsOf(double high,double lumens){return high<=3.41&&lumens>2000?std::min(3,int(std::ceil(lumens/2000-1e-9))):1;}
    struct Cluster_ {P at;int n;int lamp=-1,down=-1;};std::unordered_map<long long,std::vector<Cluster_>> clusters;static long long clusterCell(double x,double z){return (long long)std::floor(x)*1000003+(long long)std::floor(z);}
    void gather(P foot,P to,double high,double lumens){const int n=headsOf(high,lumens);if(n<2)return;const P c=foot+P{0,high-.12-1.857143*lampSize(lumens/n),0}+to*.6;clusters[clusterCell(c.x,c.z)].push_back({c,n});}
    Cluster_* clusterAt(P q){if(clusters.empty())return nullptr;for(int i=-1;i<2;++i)for(int j=-1;j<2;++j){const auto c=clusters.find(clusterCell(q.x+i,q.z+j));if(c!=clusters.end())for(Cluster_& k:c->second)if((k.at-q).size()<.24)return &k;}return nullptr;}
    static void streetLamp(Build& b,P foot,P to,double high,bool post,double lumens=0){
        const P top=foot+P{0,high,0},tip=top+to*.6;if(post){b.rod(foot-P{0,.3,0},top,.045,Dark);b.rod(foot-P{0,.1,0},foot+P{0,.35,0},.08,Dark);}
        b.rod(top-(post?P{0,.02,0}:to*.05),tip,.025,Dark);b.rod(top-P{0,.45,0}+(post?P{0,0,0}:to*.0),top+to*.35,.015,Dark);b.rod(tip,tip-P{0,.12,0},.015,Dark);const double r=lampSize(lumens);const int n=headsOf(high,lumens);if(n<2){Houses2::hood(b,tip-P{0,lumens>0?.12+1.857143*r:.38,0},r);return;}
        const double e=lampSize(lumens/n);const P mid=tip-P{0,.12,0},side{-to.z,0,to.x};for(int i=0;i<n;++i){const double a=2*M_PI*i/n;const P at=mid+(n==2?side*(i?-.2:.2):to*(.21*std::cos(a))+side*(.21*std::sin(a)));b.rod(mid,at,.012,Dark);const P c=at-P{0,1.857143*e,0};b.dome(c.x,c.z,c.y-e*.7,c.y+e*1.45,e*1.15,e*2.15,e*.12,Bronze);b.drum(c.x,c.z,c.y+e*1.35,c.y+e*1.9,e*.4,e*.4,Dark);b.drum(c.x,c.z,c.y+e*.7,c.y+e*1.35,e*.36,e*.36,Bone);b.put(Oval,c,{e*.85,e,e*.85},Lamp);}
    }
    HouseKit kit{1};civ::Fleet fleet;int root=-1,clear=-1;P origin,east,up,north;double zero=0;struct {int number=-1,slab=-1;P end,along;double rise=0;double run=0;unsigned seed=0;double lip[2]={-1,-1};} before;std::vector<Floor> floors;std::vector<Cut> cuts,homes;Box3 box;
    P inside(P q)const{return {q.dot(east),q.dot(up),q.dot(north)};}
    P outside(P q)const{return east*q.x+up*q.y+north*q.z;}
    // The soil of an unpaved way runs on past its width and down into the land, one sloping body on each side. Ragged where it ends (track.hpp), so nothing has a straight side.
    void banks(Build& b,P a,P e,P f,P upright,P w,double wide,const way::Ground& g,double run,int kind){
        const double c=.894427,s=.447214,l=(e-a).size();const P mid=(a+e)*.5;
        for(int k:{-1,1}){Solid q;q.kind=Box;q.mat=Slab;q.u=f;q.v=upright*c+w*(k*s);q.w=w*c-upright*(k*s);q.h={l/2+.3,.2,track::bank/2};q.c=mid+w*(k*wide/2)+q.w*(k*track::bank/2)-q.v*.2;
            Paved p{g,run+l/2-q.c.dot(f),-1};p.kind=kind;p.shift=k*(wide/2+track::bank/2);grounds.emplace(int(b.all.size()),p);b.all.push_back(q);}
    }
    int kindOf(int code)const{if(kinds.empty())return 0;const auto k=kinds.find(code>>5);return k==kinds.end()||code&1?0:k->second;}
    std::unordered_map<int,std::array<double,2>> kerbs;int ways=0;      // number of the `way` line: height of the edge stone right and left, below 0 as before
    std::unordered_map<int,std::array<double,3>> edging;      // edge stones: solid of the town's own part -> way along the street at its middle, side, street
    const std::array<double,3>* edgeOf(const Solid* q)const{const auto& all=kit.lib.f.part[root].solid;if(edging.empty()||all.empty()||q<all.data()||q>=all.data()+all.size())return nullptr;const auto g=edging.find(int(q-all.data()));return g==edging.end()?nullptr:&g->second;}
    double kerbOf(int number,int side)const{const auto k=kerbs.find(number);return k==kerbs.end()?-1:k->second[side<0?0:1];}
    static bool kerbBends(){static const bool on=[]{const char* q=std::getenv("PERI_CIV_KERBBENDS");return q&&std::atoi(q);}();return on;}
    static int kerbStone(){static const int m=[]{const char* q=std::getenv("PERI_CIV_KERBMAT");return !kerbBends()?int(Granite):q&&*q?std::atoi(q):int(Quarry);}();return m;}
    struct Bare{bool gone=false;double from=0,to=1,side[4]={0,1,0,1};};std::unordered_map<int,Bare> bareSides;             // PERI_CIV_NOKERB: number of the `way` line
    void readBareSides(){const char* n=std::getenv("PERI_CIV_NOKERB");if(!n||!*n)return;std::FILE* q=std::fopen(n,"r");if(!q){fair::once("nokerb",std::string("cannot read ")+n);return;}char line[160];while(std::fgets(line,sizeof line,q)){int i,what,zero;Bare b;if(std::sscanf(line,"%d%d%d%lf%lf%lf%lf%lf%lf",&i,&what,&zero,&b.from,&b.to,b.side,b.side+1,b.side+2,b.side+3)!=9){fair::once("nokerb line",std::string("bad line in ")+n+", left out");continue;}b.gone=what==2;bareSides[i]=b;}std::fclose(q);}
    // How far the lower slab may reach past a bend whose slope falls by `fall`: there it comes up by fall per metre and lies 3 cm deep.
    static bool lapFit(){static const bool on=[]{const char* q=std::getenv("PERI_CIV_LAPFIT");return q&&*q=='1';}();return on;}
    static double lap(double fall){return fall<=.06?.4:std::max(.03,.024/fall);}
    // put-wayends.py: every piece of way as laid, and the cheeks and edge stones of the stairs. finishWays() runs once, after the last line of the place file.
    struct Laid {P a,e,u;double half,l;bool stairs,shaped;int slab=-1;};std::vector<Laid> laidWays;struct Cheek {size_t solid,way;};std::vector<Cheek> cheeks;
    void finishWays(Build& b){
        if(!lapFit()||laidWays.empty())return;std::unordered_map<long long,std::vector<int>> cell;const auto key=[](double x,double z){return (static_cast<long long>(std::floor(x/8))<<32)^(static_cast<long long>(std::floor(z/8))&0xffffffffll);};
        for(size_t i=0;i<laidWays.size();++i){const Laid& q=laidWays[i];const double r=q.half+.3;const int x0=int(std::floor((std::min(q.a.x,q.e.x)-r)/8)),x1=int(std::floor((std::max(q.a.x,q.e.x)+r)/8)),z0=int(std::floor((std::min(q.a.z,q.e.z)-r)/8)),z1=int(std::floor((std::max(q.a.z,q.e.z)+r)/8));for(int x=x0;x<=x1;++x)for(int z=z0;z<=z1;++z)cell[key(x*8+4.,z*8+4.)].push_back(int(i));}
        // level of way q under or over p, false beside it
        const auto level=[&](const Laid& q,P p,double more,double& y){const double x=p.x-q.a.x,z=p.z-q.a.z,s=x*q.u.x+z*q.u.z,k=std::abs(-x*q.u.z+z*q.u.x);if(s<-more||s>q.l+more||k>q.half+more)return false;y=q.a.y+(q.e.y-q.a.y)*std::clamp(s/q.l,0.,1.);return true;};
        size_t cut=0,ends=0,stones=0;
        for(const Cheek& c:cheeks){
            Solid& q=b.all[c.solid];const Laid& own=laidWays[c.way];const int n=std::max(2,int(std::ceil(2*q.h.x/.05)));int from=0,best=0,to=0,run=0;
            for(int i=0;i<=n;++i){
                bool free=i<n;if(free){const P p=q.c+q.u*(q.h.x*((i+.5)*2/n-1));double mine=0,over=0;if(level(own,p,.5,mine)){const auto at=cell.find(key(p.x,p.z));if(at!=cell.end())for(int k:at->second){const Laid& o=laidWays[size_t(k)];if(!o.stairs&&!o.shaped&&level(o,p,0,over)&&over>mine+.02&&over<mine+1.05){free=false;break;}}}}
                if(free)++run;else{if(run>best)best=run,to=i;run=0;}
            }
            from=to-best;if(best==n)continue;++cut;
            if(best<2){q.c.y-=1;q.h.x=.01;continue;}      // wholly under the paving
            const double a=q.h.x*(from*2./n-1),e=q.h.x*(to*2./n-1);q.c=q.c+q.u*((a+e)/2);q.h.x=(e-a)/2;
        }
        for(size_t i=0;i<laidWays.size();++i){
            const Laid q=laidWays[i];if(q.stairs||q.shaped||q.half<.6||q.half>7||q.l<1)continue;const P side{-q.u.z,0,q.u.x};
            for(int end:{-1,1}){
                const P o=q.u*double(end),at=end<0?q.a:q.e;bool bare=true;
                for(int k=-2;k<=2&&bare;++k)for(double out:{.12,.45}){const P p=at+o*out+side*(q.half*.45*k);double y=0;const auto near=cell.find(key(p.x,p.z));if(near!=cell.end())for(int j:near->second)if(size_t(j)!=i&&level(laidWays[size_t(j)],p,.1,y)&&std::abs(y-at.y)<.9){bare=false;break;}
                    if(bare)for(const auto& h:feet){const double x=p.x-h.x,z=p.z-h.z;if(x*x+z*z<900&&std::abs(x*h.ax+z*h.az)<h.hx+.4&&std::abs(-x*h.az+z*h.ax)<h.hz+.4){bare=false;break;}}if(!bare)break;}
                if(!bare)continue;++ends;
                if(q.slab>=0){const Solid& top=b.all[size_t(q.slab)];Solid& low=b.all[size_t(q.slab)+1];const P way=low.u;const double toward=way.dot(o)<0?-1:1,reach=((low.c-top.c).dot(way)*toward+low.h.x)-top.h.x+.03;if(reach>0&&reach<low.h.x){low.h.x-=reach/2;low.c=low.c-way*(toward*reach/2);}}      // no second step 3 cm lower where nothing follows
                unsigned long long r=0x9e3779b97f4a7c15ull^static_cast<unsigned long long>(std::llround(at.x*100))*73856093ull^static_cast<unsigned long long>(std::llround(at.z*100))*19349663ull;const auto any=[&](double lo,double hi){r^=r<<13;r^=r>>7;r^=r<<17;return lo+(hi-lo)*double(r>>12)/4503599627370496.;};
                const double fall=(q.e.y-q.a.y)/q.l*end;const auto stone=[&](double out,double across,double top,P half,double lean,double turn){Solid s;s.kind=Box;s.mat=Slab;const P v=(P{0,1,0}+o*(any(-lean,lean)-fall*.6)+side*any(-lean,lean)).unit();P u=o*std::cos(turn)+side*std::sin(turn);u=(u-v*u.dot(v)).unit();s.u=u;s.v=v;s.w=u.cross(v);s.h=half;s.c=at+o*out+side*across+P{0,1,0}*(top+fall*out*.6)-v*half.y;b.all.push_back(s);++stones;};
                for(double x=-q.half-.15;x<q.half+.15;){      // put-wayfill.py: the ground is dug wider than the paving; an earth bank fills that trench and carries the broken slabs and the rubble
                    const double w=std::min(any(.45,.95),q.half+.15-x),long_=any(.85,1.15),drop=.15+any(0,.07)-fall*.6,deep=.55;Solid s;s.kind=Box;s.mat=Earth;const P v=(P{0,1,0}+o*drop+side*any(-.05,.05)).unit();s.u=(o-v*o.dot(v)).unit();s.v=v;s.w=s.u.cross(v);s.h={long_/2+.1,deep,w/2+.05};s.c=at+o*(long_/2-.1)+side*(x+w/2)-P{0,1,0}*(.010+any(0,.016)+drop*(long_/2-.1))-v*deep;b.all.push_back(s);++stones;x+=w;}
                for(double x=-q.half+.02;x<q.half-.15;){      // the last row: slabs of their own length, some missing
                    const double w=std::min(any(.32,.72),q.half-x),reach=any(0,1)<.24?0.:any(.14,.55);if(reach>0)stone(reach/2-.04,x+w/2,-any(.008,.055),{reach/2+.04,.09,w/2-any(.006,.02)},.045,any(-.05,.05));x+=w;}
                const int n=int(std::ceil(q.half*2*3.2));for(int k=0;k<n;++k){const double size=.025+.075*std::pow(any(0,1),2.),out=any(.0,.85);const double wide_=size*any(.8,1.3),high=size*any(.5,.9);stone(out,any(-q.half-.12,q.half+.12),-.02-.18*out+high*any(.3,1.),{wide_,high,size},.5,any(0,3.14));}      // rubble, lying in the bank
            }
        }
        std::fprintf(stderr,"PERI_CIV: way ends: %zu cheeks of stairs cut where they run under other paving, %zu ends on bare land made ragged with %zu stones\n",cut,ends,stones);
    }
    void way(Build& b,P a,P e,double wide,int code){
        const int here=ways++;if(!here)readBareSides();const auto bareAt=bareSides.find(here);const bool listed=bareAt!=bareSides.end();
        if(listed&&bareAt->second.gone){before.number=-1;before.slab=-1;return;}      // wholly on other paving
        if(listed&&!bareAt->second.gone&&(bareAt->second.from>0||bareAt->second.to<1)){const P full=e-a;const double f=bareAt->second.from,t=bareAt->second.to;e=a+full*t;a=a+full*f;}
        const auto share=[&](int k,double h,double& t0,double& t1){t0=0;t1=1;if(!listed||bareAt->second.gone)return;(void)h;t0=bareAt->second.side[k<0?0:2];t1=bareAt->second.side[k<0?1:3];};
        const int kind=kindOf(code);const size_t first=b.all.size();
        const bool stairs=code&1;way::Ground g;g.half=wide/2;g.right=way::Side(code>>1&3);g.left=way::Side(code>>3&3);g.seed=unsigned(code>>5);g.stairs=stairs;   // the plan's left is +w here
        const P d=e-a;const double l=std::hypot(d.x,d.z);if(l<.3)return;const P u{d.x/l,0,d.z/l},w{-u.z,0,u.x};laidWays.push_back({a,e,u,wide/2,l,stairs,kind!=0});
        const auto lip=[&](int side){const double h=kerbOf(here,side?1:-1);double t0,t1;share(side?1:-1,h,t0,t1);if(t1<=t0)return -1.;return h>=0?h:!kind&&!stairs&&(side?g.right:g.left)==way::Open?.05:-1.;};
        const bool on=(before.number==code>>5||(setts()&&!stairs&&before.number>=0))&&(before.end-a).size()<.02;const auto laidHere=pavings.find(code>>5);if(on&&setts()&&!squares.count(before.seed)&&!squares.count(unsigned(code>>5))&&(laidHere==pavings.end()?!laidAs.count(before.seed):laidAs.count(before.seed)&&laidAs[before.seed]==laidHere->second))g.seed=before.seed;if(laidHere!=pavings.end())laidAs[g.seed]=laidHere->second;const double run=on?before.run:0;
        // At a bend a wedge stays open on the outer side: from the middle of the way to both outer corners. Both edges are level and meet here, so a level triangle closes it exactly.
        if(!stairs&&on&&before.slab>=0){
            const P turn=u-before.along;const double k=turn.size();if(k>5e-4){
                const P out=turn*(-1/k);const double deep=wide/2*std::sqrt(1-k*k/4)+.001,half=wide/2*k/2+.0008;
                Solid q;q.kind=Loft;q.mat=Slab;q.c={a.x+out.x*deep/2,a.y-.025,a.z+out.z*deep/2};q.v=out;q.w={0,1,0};q.u=q.v.cross(q.w);q.h={half,deep/2,.025};const double form[8]={.5,1,.5,0,0,0,0,0};std::copy(form,form+8,q.s);
                grounds.emplace(int(b.all.size()),Paved{g,0,before.slab});b.all.push_back(q);
                const int out_=w.dot(out)<0?0:1;const double was=before.lip[out_],now=lip(out_);      // the kerb goes round the bend with the paving
                if(kerbBends()&&!kerbs.empty()&&was>=0&&now>=0&&half>.03&&half<1.6){const double high=std::max(was,now);Solid r;r.kind=Box;r.mat=kerbStone();r.c={a.x+out.x*(deep+.1),a.y+(high-.45)/2,a.z+out.z*(deep+.1)};r.u=q.u;r.v={0,1,0};r.w=out;r.h={half+.05,(high+.45)/2,.34};edging.emplace(int(b.all.size()),std::array<double,3>{run,1.,double(g.seed)+4096.*(1+out_)});b.all.push_back(r);}
            }
        }
        double early=.4;                                              // the lower slab's reach back over the piece before
        if(lapFit()&&!stairs&&on&&before.slab>=0){early=lap(before.rise-d.y/l);Solid& q=b.all[size_t(before.slab)+1];const double less=.4-early;q.h.x-=less/2;q.c=q.c-q.u*(less/2);}
        else if(lapFit()){                                            // put-lapends.py: free ends that climb
            if(before.slab>=0&&before.rise>0){Solid& q=b.all[size_t(before.slab)+1];const double less=.4-lap(before.rise);if(less>0){q.h.x-=less/2;q.c=q.c-q.u*(less/2);}}
            if(!stairs&&d.y<0)early=lap(-d.y/l);}
        before.rise=d.y/l;before.number=code>>5;before.seed=g.seed;before.end=e;before.along=u;before.run=run+l;before.slab=-1;for(int q:{0,1})before.lip[q]=lip(q);
        const auto slab=[&](P c,P half,P along,P upright,int mat){Solid q;q.kind=Box;q.mat=mat;q.c=c;q.u=along;q.v=upright;q.w=w;q.h=half;if(mat==Slab)grounds.emplace(int(b.all.size()),Paved{g,run+l/2-c.dot(along),-1});b.all.push_back(q);};
        if(stairs){
            const int n=std::max(1,int(std::ceil(std::abs(d.y)/.17)));
            for(int i=0;i<n;++i){const double q=(i+.5)/n,top=a.y+d.y*(d.y>0?(i+1.)/n:double(i)/n);slab({a.x+d.x*q,top-.15,a.z+d.z*q},{l/n/2+.015,.15,wide/2},u,{0,1,0},Slab);}
            // A sloping slab carries the steps, and a stone cheek on each side closes them: no jagged underside, no gaps.
            const double s=d.size(),rise=std::abs(d.y)/n*(l/s);const P f_=d*(1/s),v=w.cross(f_),over=v.y>0?v:v*-1.;
            slab((a+e)*.5-over*.175,{s/2,.175,wide/2},f_,over,Slab);
            for(int k:{-1,1})cheeks.push_back({b.all.size(),laidWays.size()-1}),slab((a+e)*.5+w*(k*(wide/2-.06))+over*((rise+.08-.36)/2),{s/2+.02,(rise+.08+.36)/2,.07},f_,over,Granite);
            for(int k:{-1,1})if(const double h=kerbOf(here,k);h>=0){edging.emplace(int(b.all.size()),std::array<double,3>{run+l/2,double(k),double(g.seed)});cheeks.push_back({b.all.size(),laidWays.size()-1});slab((a+e)*.5+w*(k*(wide/2+.225))+over*((h+rise-.45)/2),{s/2+.02,(h+rise+.45)/2,.215},f_,over,kerbStone());}
        }else{
            const double s=d.size();const P f=d*(1/s),v=w.cross(f);const P upright=v.y>0?v:v*-1.;before.slab=int(b.all.size());laidWays.back().slab=before.slab;
            slab((a+e)*.5-upright*.5,{s/2,.5,wide/2},f,upright,Slab);beneath.emplace(int(b.all.size()),1);slab(early<.4?(a+e)*.5-upright*.53+f*((.4-early)/2):(a+e)*.5-upright*.53,{early<.4?s/2+.4-(.4-early)/2:s/2+.4,.5,wide/2},f,upright,Slab);      // tops meet edge to edge; the longer one, 3 cm lower, closes the wedge at a bend
            if(kind)banks(b,a,e,f,upright,w,wide,g,run,kind);else for(int k:{-1,1}){const double h=kerbOf(here,k);double t0,t1;share(k,h,t0,t1);if(t1<=t0)continue;const bool whole=t0<=0&&t1>=1;const P m=whole?(a+e)*.5:a+(e-a)*((t0+t1)/2);const double part=whole?1.:t1-t0;if(h>=0||(k<0?g.left:g.right)==way::Open)edging.emplace(int(b.all.size()),std::array<double,3>{run+l*(whole?.5:(t0+t1)/2),double(k),double(g.seed)});if(h>=0)slab(m+w*(k*(wide/2+.1))+upright*((h-.45)/2),{s/2*part+.02,(h+.45)/2,.34},f,upright,kerbStone());else if((k<0?g.left:g.right)==way::Open)slab(m+w*(k*(wide/2-.12))-upright*.02,{s/2*part,.07,.12},f,upright,kerbs.empty()?int(Granite):kerbStone());}
        }
        if(kind)for(size_t i=first;i<b.all.size();++i)if(const auto p=grounds.find(int(i));p!=grounds.end())p->second.kind=kind;
        floors.push_back({(a.x+e.x)/2,(a.z+e.z)/2,u.x,u.z,l/2,kind?wide*.36:wide/2,std::min(a.y,e.y)-1.2,std::max(a.y,e.y)});
    }
    // One house of the kit, moved to its place in the picture. With PERI_CIV_PRINTS=FILE: number and fingerprint of every house, to compare two pictures.
    std::vector<Copy> build(const Lot& l,const More* m){
#ifdef CIV_KIT_PLAN
        if(!m||!m->planned){fair::once("plan","house "+std::to_string(l.seed)+" has no `plan` line, left out");return {};}
        Lot q=l;q.plan=true;q.at=m->at;q.low=m->low;q.spin=m->spin;for(int i=0;i<4;++i)q.ground[i]=m->own[i];std::vector<Copy> r=kit.at(q,l.at,l.spin);
        static std::FILE* const file=[]{const char* n=std::getenv("PERI_CIV_PRINTS");return n?std::fopen(n,"w"):nullptr;}();
        if(file){
            static const Marks marks(kit.lib.f);unsigned long long k=1469598103934665603ull;const auto add=[&](const void* p,size_t n){for(size_t i=0;i<n;++i)k=(k^static_cast<const unsigned char*>(p)[i])*1099511628211ull;};
            for(const Copy& c:r){add(&c.part,sizeof c.part);add(&c.dress,sizeof c.dress);add(&c.seed,sizeof c.seed);add(&c.sx,sizeof c.sx);add(&c.sy,sizeof c.sy);add(&c.sz,sizeof c.sz);}
            std::fprintf(file,"%u %016llx %016llx %zu\n",l.seed,(unsigned long long)marks(kit.own(q)),k,r.size());std::fflush(file);
        }
        return r;
#else
        (void)m;return kit.at(l);
#endif
    }
    static void block(Build& b,const Block& q){
        const double rise=(q.high[1]-q.high[0])/(2*q.hx),k=std::sqrt(1+rise*rise),tall=q.high[0]-q.low[0];Solid s;s.kind=Box;s.mat=q.mat;s.c={q.x,(q.low[0]+q.low[1]+q.high[0]+q.high[1])/4,q.z};
        s.u=P{q.ax,rise,q.az}*(1/k);s.w={-q.az,0,q.ax};s.v=s.w.cross(s.u);if(s.v.y<0){s.v=s.v*-1.;s.w=s.w*-1.;}s.h={q.hx*k,tall/2/k,q.hz};b.all.push_back(s);
    }
    // A wall that ends in the open gets a pier with a cap; one that runs on, or into a house, needs none.
    struct End {double x,z,low,top,thick,turn,mat;};
    void finish(Build& b,const std::vector<End>& ends,int)const{
        int made=0;std::unordered_map<long long,std::vector<int>> near;const auto block=[](double x,double z){return (long long)std::floor(x/16)*1000003+(long long)std::floor(z/16);};      // houses by squares of 16 m
        for(size_t i=0;i<homes.size();++i){const Cut& c=homes[i];const double r=std::hypot(c.hx+.12,c.hz+.12)+.01;for(double x=std::floor((c.x-r)/16)*16;x<=c.x+r;x+=16)for(double z=std::floor((c.z-r)/16)*16;z<=c.z+r;z+=16)near[block(x+8,z+8)].push_back(int(i));}
        std::unordered_map<long long,std::vector<size_t>> by;const auto cell=[](double x,double z){return (long long)std::floor(x)*1000003+(long long)std::floor(z);};for(size_t i=0;i<ends.size();++i)by[cell(ends[i].x,ends[i].z)].push_back(i);
        for(size_t i=0;i<ends.size();++i){
            const End& e=ends[i];bool open=true;for(int g=0;g<9&&open;++g)if(const auto there=by.find(cell(e.x+g%3-1,e.z+g/3-1));there!=by.end())for(size_t j:there->second)if((j^1)!=i&&j!=i&&std::hypot(ends[j].x-e.x,ends[j].z-e.z)<.45&&std::abs(ends[j].top-e.top)<.6)open=false;
            if(const auto there=near.find(block(e.x,e.z));open&&there!=near.end())for(const int h:there->second){if(!open)break;const Cut& c=homes[size_t(h)];const double p=e.x-c.x,q=e.z-c.z;if(std::abs(p*c.ax+q*c.az)<c.hx+.12&&std::abs(q*c.ax-p*c.az)<c.hz+.12)open=false;}
            if(!open)continue;++made;const P u{std::cos(e.turn),0,std::sin(e.turn)},w{-u.z,0,u.x};const double r=e.thick/2+.06,top=e.top+.17;
            const auto box=[&](double low,double high,double half,int mat){Solid q;q.kind=Box;q.mat=mat;q.c={e.x,(low+high)/2,e.z};q.u=u;q.v={0,1,0};q.w=w;q.h={half,(high-low)/2,half};b.all.push_back(q);};
            box(std::min(e.low,e.top-.5),top,r,int(e.mat));box(top,top+.09,r+.045,Granite);
        }
        std::fprintf(stderr,"PERI_CIV: %zu wall ends, %d of them free, each with a pier\n",ends.size(),made);
    }
    // Wall along an edge: foot and head at both ends, thickness, material.
    void wall(Build& b,const double* v){
        const double dx=v[2]-v[0],dz=v[3]-v[1],l=std::hypot(dx,dz);if(l<.05)return;const P u{dx/l,0,dz/l},w{-u.z,0,u.x};
        const double low=std::min(v[4],v[5]),top=(v[6]+v[7])/2,s=(v[7]-v[6])/l;Solid q;q.kind=Box;q.mat=int(v[9]);if(std::abs(v[7]-v[6])<.02){q.c={(v[0]+v[2])/2,(low+top)/2,(v[1]+v[3])/2};q.u=u;q.v={0,1,0};q.w=w;q.h={l/2+.01,(top-low)/2,v[8]/2};b.all.push_back(q);}
        else{                                                            // sloping top: one loft along the wall, an upright section at either end, both on the same level foot
            const double a=(v[6]-low)/2,e=(v[7]-low)/2,M=std::max(a,e)+std::abs(e-a)/2,t=v[8]/2;Solid r;r.kind=Loft;r.mat=q.mat;r.c={(v[0]+v[2])/2,low+(a+e)/2,(v[1]+v[3])/2};r.u={0,1,0};r.v=u;r.w=r.u.cross(r.v);r.h={M,l/2+.01,M};
            const double form[8]={(a+e)/2/M,t/M,(e-a)/2/M,0,(e-a)/2/M,0,0,0};std::copy(form,form+8,r.s);b.all.push_back(r);
        }
        const P f=P{u.x,s,u.z}.unit(),n=P{-u.x*s,1,-u.z*s}.unit();q.w=w;q.c={(v[0]+v[2])/2,top,(v[1]+v[3])/2};
        q.c.y=top+.05;q.u=f;q.v=n;q.h={l/2*std::sqrt(1+s*s)+.01,.06+std::abs(s)*.1,v[8]/2+.04};q.mat=Granite;b.all.push_back(q);      // coping stone
    }
    CutGrid cutGrid;                                               // PERI_CIV_CUTGRID=1: the same answer from cells of 2 m, see civ-cutgrid.hpp
    // Paving level where the plan cuts into the land at (x,z), else a very large number.
    // How far on (in units of the ray) x,z stays inside one of the cuts it lies in now; -1: it lies in none. Held back by a little, so rounding cannot matter.
    double cutOn(double x,double z,double dx,double dz)const{
        double on=-1;
        const auto one=[&](const Cut& c){const double p=x-c.x,q=z-c.z,a=p*c.ax+q*c.az,b=q*c.ax-p*c.az;if(!(std::abs(a)<=c.hx&&std::abs(b)<=c.hz))return;
            const double u=dx*c.ax+dz*c.az,w=dz*c.ax-dx*c.az;double far=1e9;constexpr double back=1e-6;
            if(u>1e-12)far=std::min(far,(c.hx-back-a)/u);else if(u<-1e-12)far=std::min(far,(-c.hx+back-a)/u);else if(std::abs(a)>c.hx-back)far=0;
            if(w>1e-12)far=std::min(far,(c.hz-back-b)/w);else if(w<-1e-12)far=std::min(far,(-c.hz+back-b)/w);else if(std::abs(b)>c.hz-back)far=0;
            on=std::max(on,std::max(0.,far));};
        if(!cutGrid.slot.empty()){if(const auto* near=cutGrid.find(x,z))for(int k=near->from;k<near->from+near->count;++k)one(cuts[size_t(cutGrid.id[size_t(k)])]);return on;}
        const auto near=cutsAt.find(cell(x,z));if(near!=cutsAt.end())for(int i:near->second)one(cuts[i]);return on;
    }
    double cut(double x,double z,double* over=nullptr)const{
        if(!cutGrid.slot.empty()){double low=1e9;const auto* near=cutGrid.find(x,z);if(!near)return low;for(int k=near->from;k<near->from+near->count;++k){const Cut& c=cuts[size_t(cutGrid.id[size_t(k)])];const double p=x-c.x,q=z-c.z,a=p*c.ax+q*c.az;if(std::abs(a)<=c.hx&&std::abs(q*c.ax-p*c.az)<=c.hz){low=std::min(low,c.y+c.tilt*a);if(over)*over=std::max(*over,c.y+c.tilt*a+c.over);}}return low;}
        double low=1e9;const auto near=cutsAt.find(cell(x,z));if(near==cutsAt.end())return low;for(int i:near->second){const Cut& c=cuts[i];const double p=x-c.x,q=z-c.z,a=p*c.ax+q*c.az;if(std::abs(a)<=c.hx&&std::abs(q*c.ax-p*c.az)<=c.hz){low=std::min(low,c.y+c.tilt*a);if(over)*over=std::max(*over,c.y+c.tilt*a+c.over);}}return low;
    }
    Place(){
        const auto start=std::chrono::steady_clock::now();
        const char* name=std::getenv("PERI_CIV_PLACE");if(!name)stop("PERI_CIV_PLACE is not set");std::FILE* f=std::fopen(name,"r");if(!f)stop(std::string("cannot open ")+name);{bool lost=false;f=fair::open(f,name,true,[](const char* q){return maker(q)!=nullptr;},&lost);if(lost)stop(std::string("no origin or axes in ")+name);}
        char what[32];Build all;int houses=0;
        struct Post {P at,to;double high;bool post;double lumens=0;};std::vector<Post> posts;std::vector<civ::waylamps::Way> walked;std::vector<End> ends;std::vector<Block> blocks;struct Grand {std::string name;P at;double spin;};std::vector<Grand> grand;double clear=6;std::unique_ptr<civ::QuayKit> shore;std::unique_ptr<civ::ShoreUse> use;std::unique_ptr<civ::TerraceKit> high;
        if(const char* extra=std::getenv("PERI_CIV_EXTRA")){
            std::FILE* g=std::fopen(extra,"r");if(!g)stop(std::string("cannot open ")+extra);g=fair::open(g,extra,false,[](const char*){return true;});
            while(std::fscanf(g,"%31s",what)==1){
                double v[12];static const bool plainQuays=[]{const char* q=std::getenv("PERI_CIV_SHORE");return q&&q[0]=='0'&&!q[1];}();const std::string k=plainQuays&&std::string(what)=="bare"?"block":what;const auto read=[&](int n){for(int i=0;i<n;++i)if(std::fscanf(g,"%lf",v+i)!=1)stop("bad line "+k+" in "+extra);};
                {   // groundOff(: PERI_CIV_SQUARES=0 leaves out squares, PERI_CIV_SHORE=0 leaves out quays, terrace fronts, boats, goods and boardwalks
                    const auto off=[](const char* n){const char* q=std::getenv(n);return q&&q[0]=='0'&&!q[1];};
                    static const bool noSquares=off("PERI_CIV_SQUARES"),noShore=off("PERI_CIV_SHORE");const auto any=[&](std::initializer_list<const char*> w){for(const char* q:w)if(k==q)return true;return false;};
                    if(k=="bare"||(noSquares&&any({"floor","slab","square"}))||(noShore&&any({"quay","front","solid","thing","boat","beached","boards","slip","plot","gang"}))){for(int c;(c=std::fgetc(g))!=EOF&&c!='\n';);continue;}
                }
                if(k=="hollow"){read(12);if(!(v[5]>0&&v[6]>0&&v[7]>0&&v[9]>=0)||(v[8]>.5&&v[6]<v[5]/2))stop(std::string("bad size of a hollow in ")+extra);hollows.all.emplace_back(v);continue;}
                if(k=="piece"){                                     // name, x, y, z north, spin, size, seed
                char kind[32];if(std::fscanf(g,"%31s",kind)!=1)stop(std::string("bad line piece in ")+extra);read(6);
#ifdef CIV_PIECES
                const std::vector<Copy> made=civ::pieces(kit,kind,{v[0],v[1],v[2]},v[3],v[4],unsigned(v[5]));if(made.empty()){fair::once("piece",std::string("no piece is called ")+kind+", left out");continue;}for(const Copy& c:made)if(c.house&&building::here().on)stands.emplace(c.house,Stand{{v[0],v[1],v[2]},building::district(v[0],v[2],78.,877u),building::district(v[0],v[2],165.,881u)});all.copies.insert(all.copies.end(),made.begin(),made.end());
#else
                stop("this program has no civ/structure/pieces.hpp");
#endif
                continue;}
                if(k=="arch"){read(10);if(!(v[3]>v[2]&&v[4]>v[6]&&v[5]>0&&v[6]>0&&v[7]>0))stop(std::string("bad size of an arch in ")+extra);all.arch(v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7],Kit::Round,int(v[9]),v[8]);continue;}      // x, z north, springing line, top, half width, half depth, opening: half width and rise, spin, material
                if(k=="quay"){for(int i=0;i<10;++i)if(std::fscanf(g,"%lf",v+i)!=1)stop("bad line quay in "+std::string(extra));if(!shore)shore=std::make_unique<civ::QuayKit>(kit);shore->piece(all,v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7],int(v[8]),unsigned(v[9]));for(const auto& q:shore->paved){way::Ground w;w.half=q.half;w.left=w.right=way::Open;w.seed=q.seed;w.use=.7;grounds.emplace(q.at,Paved{w,0,-1});}shore->paved.clear();continue;}
                if(k=="clear"){if(std::fscanf(g,"%lf",v)!=1)stop("bad line clear in "+std::string(extra));clear=v[0];continue;}
                if(k=="front"){for(int i=0;i<10;++i)if(std::fscanf(g,"%lf",v+i)!=1)stop("bad line front in "+std::string(extra));if(!shore)shore=std::make_unique<civ::QuayKit>(kit);if(!high)high=std::make_unique<civ::TerraceKit>(kit,*shore);high->front(all,v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7],int(v[8]),unsigned(v[9]));{const double c=std::cos(v[2]),s=std::sin(v[2]),y=(v[6]+v[7])/2;if(v[5]-.3-y>6)cuts.push_back({v[0]+s*1.24,v[1]+c*1.24,c,-s,v[3],1.36,y,(v[7]-v[6])/2/v[3],v[5]-.3-y});}continue;}
                if(k=="climb"){for(int i=0;i<8;++i)if(std::fscanf(g,"%lf",v+i)!=1)stop("bad line climb in "+std::string(extra));if(!shore)shore=std::make_unique<civ::QuayKit>(kit);if(!high)high=std::make_unique<civ::TerraceKit>(kit,*shore);high->climb(all,v[0],v[1],v[2],v[3],v[4],v[5],v[6],unsigned(v[7]));continue;}
                if(k=="solid"||k=="thing"||k=="boat"){const int n=k=="solid"?11:k=="thing"?6:11;for(int i=0;i<n;++i)if(std::fscanf(g,"%lf",v+i)!=1)stop("bad line "+k+" in "+std::string(extra));if(k=="solid"){block(all,Block{v[0],v[1],{v[2],v[3]},{v[4],v[5]},v[6],v[7],v[8],v[9],int(v[10])});continue;}if(!use)use=std::make_unique<civ::ShoreUse>(kit);const int what=int(v[0]);if(what<0||what>=(k=="boat"?int(civ::ShoreUse::Boats):int(civ::ShoreUse::Things)))stop("unknown "+k+" in "+std::string(extra));const int made=k=="boat"?use->vessel(what,unsigned(std::abs(v[1])*100+std::abs(v[3])*37)):use->thing[what];all.place(made,{v[1],v[2],v[3]},v[4],1,1,1,unsigned(k=="boat"?std::abs(v[1])*100:v[5]));civ::Fleet::Boat afloat_;if(k=="boat"){afloat_.part=made;afloat_.at={v[1],v[2],v[3]};afloat_.spin=v[4];afloat_.hull={use->longest,use->broad,use->draught,what};afloat_.cut=int(cuts.size());afloat_.rim=use->rim;}if(k=="boat")use->dry(what,[&](double m,double hx,double hz,double up){const double c=std::cos(v[4]),n=-std::sin(v[4]);cuts.push_back({v[1]+c*m,v[3]+n*m,c,n,hx,hz,v[2]+up,0,1.6});afloat_.mid.push_back(m);afloat_.level.push_back(up);++afloat_.cuts;});if(k=="boat"&&civ::Fleet::on()){for(int e:{0,1}){civ::Fleet::Line l;l.from={v[5+3*e],v[6+3*e],v[7+3*e]};l.to={(e?-.44:.46)*use->longest,.62,0};l.mat=Wool;fleet.line(kit.lib.f,afloat_,l);}fleet.boat.push_back(afloat_);}else if(k=="boat")for(int e:{0,1}){const double bow=(e?-.44:.46)*use->longest;const P p{v[1]+std::cos(v[4])*bow,v[2]+.62,v[3]-std::sin(v[4])*bow},q{v[5+3*e],v[6+3*e],v[7+3*e]};all.tube(p,(p+q)*.5-P{0,.5,0},q,.016,Wool);}continue;}
                if(k=="beached"){for(int i=0;i<8;++i)if(std::fscanf(g,"%lf",v+i)!=1)stop("bad line beached in "+std::string(extra));const int what=int(v[0]);if(what<0||what>=int(civ::ShoreUse::Boats))stop("unknown boat in "+std::string(extra));if(!use)use=std::make_unique<civ::ShoreUse>(kit);use->beach(all,what,{v[1],v[2],v[3]},v[4],v[5],int(v[6]),unsigned(v[7]));continue;}
                if(k=="boards"||k=="slip"){const auto get=[&](int n){for(int i=0;i<n;++i)if(std::fscanf(g,"%lf",v+i)!=1)stop("bad line "+k+" in "+std::string(extra));};if(k=="slip"){get(9);civ::BoardKit().slip(all,{v[0],v[1],v[2],0},{v[3],v[4],v[5],0},v[6],v[7],unsigned(v[8]));continue;}get(5);const double wide=v[0],water=v[1];const int flags=int(v[2]);const unsigned seed=unsigned(v[3]);const size_t many=size_t(v[4]);std::vector<civ::BoardKit::Q> line(many);for(auto& q:line){get(4);q={v[0],v[1],v[2],v[3]};}civ::BoardKit().walk(all,line,wide,water,flags,seed);continue;}
                if(k=="plot"){for(int i=0;i<10;++i)if(std::fscanf(g,"%lf",v+i)!=1)stop("bad line plot in "+std::string(extra));if(!shore)shore=std::make_unique<civ::QuayKit>(kit);civ::GardenKit(*shore).plot(all,v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7],int(v[8]),unsigned(v[9]));continue;}
                if(k=="gang"){for(int i=0;i<3;++i)if(std::fscanf(g,"%lf",v+i)!=1)stop("bad line gang in "+std::string(extra));if(civ::Fleet::on()){if(fleet.boat.empty())stop("gang without a boat in "+std::string(extra));auto& b=fleet.boat.back();civ::Fleet::Line l;l.walk=true;l.from={v[0],v[1],v[2]};l.mat=Timber;const double side=(v[0]-b.at.x)*std::sin(b.spin)+(v[2]-b.at.z)*std::cos(b.spin)>0?1:-1;l.to={0,b.rim+.05,side*b.hull.beam*.47};fleet.line(kit.lib.f,b,l);}continue;}
                if(k=="kerb"){read(3);static const bool off=[]{const char* q=std::getenv("PERI_CIV_KERB");return q&&q[0]=='0'&&!q[1];}();if(!off)kerbs[int(v[0])]={v[1],v[2]};continue;}
                if(k=="light"){read(8);if(!(v[7]>0&&v[5]>0))stop(std::string("bad light in ")+extra);posts.push_back({{v[0],v[1],v[2]},P{v[3],0,v[4]}.unit(),v[5],v[6]>.5,v[7]});continue;}      // foot, direction of the arm, height, post or bracket, lumens
                if(k=="yard"){                                      // earth with trodden lines, one flat body
                    read(8);const int n=int(v[7]);if(!(v[3]>0&&v[4]>0)||n<0||n>8)stop(std::string("bad yard in ")+extra);std::vector<std::array<double,4>> lines;const double y=v[5];Solid q;q.kind=Box;q.mat=Slab;q.c={v[0],y-.15,v[1]};q.u={std::cos(v[2]),0,-std::sin(v[2])};q.v={0,1,0};q.w={std::sin(v[2]),0,std::cos(v[2])};q.h={v[3],.15,v[4]};const double half=v[4];
                    for(int i=0;i<n;++i){read(4);lines.push_back({v[0],v[1],v[2],v[3]});}Paved p;p.g.half=half;p.kind=track::Yard;p.yard=int(yards.size());yards.push_back(lines);grounds.emplace(int(all.all.size()),p);all.all.push_back(q);continue;}
                if(k=="surface"){read(2);kinds[int(v[0])]=int(v[1]);continue;}      // number of a way, 1 gravel road, 2 trodden earth
                if(k=="square"){read(12);const int n=int(v[11]);if(!(v[5]>1&&v[6]>1&&v[7]>=0&&v[7]<=4&&v[8]>=0&&v[8]<=2)||n<0||n>200)stop(std::string("bad square in ")+extra);square::Square q;q.x=v[1];q.z=v[2];q.ux=v[3];q.uz=v[4];q.along=v[5];q.across=v[6];q.kind=int(v[7]);q.pattern=int(v[8]);q.age=v[9];q.seed=unsigned(v[10]);const unsigned at=unsigned(v[0]);for(int i=0;i<n;++i){read(6);if(!(v[0]>=0&&v[0]<square::Types))stop(std::string("bad part of a square in ")+extra);q.parts.push_back({int(v[0]),v[1],v[2],v[3],v[4],v[5]});}squares[at]=q;continue;}
                if(k=="floor"){                                     // the rule of a floor or flight that has bodies of its own (`slab` lines): number, then as `square`, then tread and outline
                    read(12);const int n=int(v[11]);if(!(v[5]>0&&v[6]>0&&v[7]>=0&&v[7]<=4&&v[8]>=0&&v[8]<=2)||n<0||n>200)stop(std::string("bad floor in ")+extra);square::Square q;q.x=v[1];q.z=v[2];q.ux=v[3];q.uz=v[4];q.along=v[5];q.across=v[6];q.kind=int(v[7]);q.pattern=int(v[8]);q.age=v[9];q.seed=unsigned(v[10]);const unsigned at=(1u<<24)+unsigned(v[0]);
                    for(int i=0;i<n;++i){read(6);if(!(v[0]>=0&&v[0]<square::Types))stop(std::string("bad part of a square in ")+extra);q.parts.push_back({int(v[0]),v[1],v[2],v[3],v[4],v[5]});}
                    read(2);q.tread=v[0];const int m=int(v[1]);if(m<3||m>16)stop(std::string("bad outline in ")+extra);for(int i=0;i<m;++i){read(2);q.outline.push_back({v[0],v[1]});}squares[at]=q;continue;}
                if(k=="slab"){                                      // one body of it: number of the floor, middle of its lower and upper edge (x y z each), half their lengths, thickness, then the direction uphill, x z
                    read(12);const P a{v[1],v[2],v[3]},e{v[4],v[5],v[6]},flat{v[10],0,v[11]};const double wa=v[7],wb=v[8],thick=v[9],run=(e-a).dot(flat);if(!(run>0&&wa>=0&&wb>=0&&thick>0))stop(std::string("bad slab in ")+extra);
                    const P along=P{flat.x,(e.y-a.y)/run,flat.z}.unit(),side=along.cross(P{0,1,0}).unit(),up=side.cross(along);const double L=(e-a).dot(along)/2,lean=(e-a).dot(side)/2,M=std::max({wa,wb,thick})+std::abs(lean)+.01;Solid b;b.kind=Loft;b.mat=Slab;b.u=side;b.v=along;b.w=up;b.c=(a+e)*.5-up*(thick/2);b.h={M,L+.001,M};const double s[8]={(wa+wb)/2/M,thick/2/M,(wb-wa)/2/M,0,lean/M,0,0,0};std::copy(s,s+8,b.s);
                    Paved p;p.g.half=std::max({wa,wb,1.2});p.g.seed=(1u<<24)+unsigned(v[0]);grounds.emplace(int(all.all.size()),p);all.all.push_back(b);continue;}
                if(k=="paving"){read(3);if(!(v[1]>=0&&v[1]<=4&&v[2]>=0&&v[2]<=1))stop(std::string("bad paving in ")+extra);pavings[int(v[0])]={v[1],v[2]};continue;}
                if(k=="shorewall"){                                          // x z(north) spin half foot, as `front`
                    for(int i=0;i<5;++i)if(std::fscanf(g,"%lf",v+i)!=1)stop("bad line shorewall in "+std::string(extra));
                    static const bool on=[]{const char* q=std::getenv("PERI_CIV_QUAYWALL");return !(q&&*q=='0');}();if(!on)continue;
                    const Shore w{v[0],v[1],std::sin(v[2]),std::cos(v[2]),v[3],v[4]};const int n=int(shores.size());shores.push_back(w);
                    for(double a=-w.half-8;a<w.half+8;a+=6){auto& l=shoreAt[shoreCell(w.x+w.c*a,w.z-w.s*a)];if(l.empty()||l.back()!=n)l.push_back(n);}
                    continue;}
                if(k=="aged"||k=="old"||k=="wet"){const int n=k=="old"?9:k=="wet"?7:2;for(int i=0;i<n;++i)if(std::fscanf(g,"%lf",v+i)!=1)stop("bad line "+k+" in "+std::string(extra));
                    static const bool on=[]{const char* q=std::getenv("PERI_CIV_AGED");return !(q&&*q=='0');}();if(!on)continue;wall::Means::aged()=true;if(n==7)wets.push_back({v[0],v[1],std::sin(v[2]),std::cos(v[2]),v[3],v[4],v[5],v[6]});else if(n==2)aged.push_back({v[0],v[1]});else olds.push_back({v[0],v[1],std::sin(v[2]),std::cos(v[2]),v[3],v[4],v[5],v[6],{v[7],v[8]}});continue;}
                if(k=="great"){char who[32];if(std::fscanf(g,"%31s%lf%lf%lf%lf",who,v,v+1,v+2,v+3)!=5)stop("bad line great in "+std::string(extra));grand.push_back({who,{v[0],v[1],v[2]},v[3]});continue;}      // name, x, underside, z north, spin
                const int n=k=="lot"?6:k=="lamp"?7:k=="plan"?9:k=="block"?11:0;if(!n){fair::once("word in extra","unknown word "+k+" in "+extra+", line left out");fair::skipLine(g);continue;}for(int i=0;i<n;++i)if(std::fscanf(g,"%lf",v+i)!=1)stop("bad line "+k+" in "+extra);
                if(k=="lot"){More m;m.use=int(v[0]);for(int i=0;i<4;++i)m.ground[i]=v[1+i];m.free=v[5];more.push_back(m);}
                else if(k=="plan"){if(more.empty())stop("plan without lot in "+std::string(extra));More& m=more.back();m.planned=true;m.at={v[0],v[1],v[2]};m.low=v[3];for(int i=0;i<4;++i)m.own[i]=v[4+i];m.spin=v[8];}
                else if(k=="block")blocks.push_back({v[0],v[1],{v[2],v[3]},{v[4],v[5]},v[6],v[7],v[8],v[9],int(v[10])});
                else posts.push_back({{v[0],v[1],v[2]},P{v[3],0,v[4]}.unit(),v[5],v[6]>.5});
            }
            std::fclose(g);
        }
        civ::WorksFile worksFile;if(!worksFile.fault.empty())fair::once("works",worksFile.fault+", the rest of the works file is left out");
        for(const auto& q:worksFile.great)grand.push_back({q.name,q.at,q.spin});
        worksFile.clear(blocks,kinds);
        worksFile.build(kit,all);
        if(!grand.empty()){                                          // before the houses: the works add their parts to the kit
#ifdef CIV_GREAT
            const char* works=std::getenv("PERI_CIV_WORKS");if(!works)stop("PERI_CIV_WORKS is not set");const auto begun=std::chrono::steady_clock::now();const civ::Great great(kit,works);
            for(const Grand& q:grand){size_t i=0;while(i<great.work.size()&&great.work[i].name!=q.name)++i;if(i==great.work.size()){fair::once("great","no great work "+q.name+" in "+works+", left out");continue;}
                const std::vector<Copy> c=great.at(int(i),q.at,q.spin);all.copies.insert(all.copies.end(),c.begin(),c.end());
                std::fprintf(stderr,"PERI_CIV: great work %s, %zu pieces, %d houses, built in %.2f s\n",q.name.c_str(),c.size(),great.work[i].houses,std::chrono::duration<double>(std::chrono::steady_clock::now()-begun).count());}
#else
            stop("this program has no great works");
#endif
        }
        while(std::fscanf(f,"%31s",what)==1){
            const std::string k=what;double v[12];const auto read=[&](int n){for(int i=0;i<n;++i)if(std::fscanf(f,"%lf",v+i)!=1)stop("bad line "+k+" in "+name);};
            if(k=="gone"){read(1);const int w=int(v[0]);if(w==0){if(feet.size()<aged.size())aged.erase(aged.begin()+long(feet.size()));++houses;}else if(w==1){++worksFile.ways;}else{worksFile.nextWall();}}      // a line that could not be read: its neighbours keep their numbers
            else if(k=="origin"){read(4);origin={v[0],v[1],v[2]};zero=v[3];}
            else if(k=="axes"){read(9);east={v[0],v[1],v[2]};up={v[3],v[4],v[5]};north={v[6],v[7],v[8]};}
            else if(k=="house"){                                     // x, street level, z north, spin, width, depth, low, high, epoch, frame, street, seed
                read(12);Lot l;l.at={v[0],v[1],v[2]};l.spin=v[3];l.wide=v[4];l.deep=v[5];l.low=v[6];l.high=v[7];l.epoch=int(v[8]);l.frame=int(v[9]);l.street=int(v[10]);l.seed=unsigned(v[11]);
                {bool fine=l.wide>.5&&l.wide<400&&l.deep>.5&&l.deep<400&&l.high>=2&&l.high<900&&l.at.y+l.high-l.low>=2&&l.at.y+l.high-l.low<1500;for(int i=0;i<12;++i)fine=fine&&std::isfinite(v[i]);      // written so that a NaN fails
                    if(!fine){static int bad=0;if(++bad<=20)std::fprintf(stderr,"PERI_CIV: house %d (seed %u, at %.1f %.1f %.1f, %.2f x %.2f m, floor to roof %.2f, foot to roof %.2f) left out: impossible size in %s%s\n",houses,l.seed,v[0],v[1],v[2],l.wide,l.deep,l.high,l.at.y+l.high-l.low,name,bad==20?"; further ones are not named":"");if(feet.size()<aged.size())aged.erase(aged.begin()+long(feet.size()));++houses;continue;}}
                if(!more.empty()){if(size_t(houses)>=more.size()){fair::once("lots","fewer lots than houses in PERI_CIV_EXTRA");more.resize(size_t(houses)+1);}const More& m=more[size_t(houses)];l.use=m.use;l.free=m.free;for(int i=0;i<4;++i)l.ground[i]=m.ground[i];}
                const int bath_=bathLot(l.at,l.wide,l.deep);const std::vector<Copy> built=bath_==0?bathHouse(kit,l.at,l.spin,1,14967):bath_==1?std::vector<Copy>{}:build(l,more.empty()?nullptr:&more[size_t(houses)]);all.copies.insert(all.copies.end(),built.begin(),built.end());++houses;
                floors.push_back({l.at.x,l.at.z,std::cos(l.spin),-std::sin(l.spin),l.wide/2,l.deep/2,l.low,l.at.y+l.high});
                cuts.push_back({l.at.x,l.at.z,std::cos(l.spin),-std::sin(l.spin),l.wide/2,l.deep/2,l.at.y,0,std::max(6.,l.high)});homes.push_back(cuts.back());{Foot t{l.at.x,l.at.z,std::cos(l.spin),-std::sin(l.spin),l.wide/2,l.deep/2,{}};for(int i=0;i<4;++i)t.level[i]=std::isfinite(l.ground[i])?l.ground[i]:l.at.y;feet.push_back(t);}      // no hillside inside a house either: from its street level up
            }else if(k=="way"){read(8);worksFile.nextWay(v);way(all,{v[0],v[1],v[2]},{v[3],v[4],v[5]},v[6],int(v[7]));walked.push_back({{v[0],v[1],v[2]},{v[3],v[4],v[5]},v[6],int(v[7])});}
            else if(k=="wall"){read(10);if(!worksFile.nextWall())continue;wall(all,v);for(int q=0;q<2;++q)ends.push_back({v[2*q],v[2*q+1],v[4+q],v[6+q],v[8],std::atan2(v[3]-v[1],v[2]-v[0]),v[9]});}
            else if(k=="form"){                                      // name, x, y, z north, spin, seed
                char kind[32];if(std::fscanf(f,"%31s",kind)!=1)stop(std::string("bad line form in ")+name);read(5);
                const Make m=maker(kind);if(!m)stop(std::string("no form is called ")+kind);wishes.push_back({m,{v[0],v[1],v[2]},v[3],unsigned(v[4])});m(unsigned(v[4]),0);      // asked for once now: what it reads from disk is read before the first picture
            }else if(k=="cut"){read(8);cuts.push_back({v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7],clear});}
            else{fair::once("word in place","unknown word "+k+" in "+name+", line left out");fair::skipLine(f);}
        }
        if(const char* crowd=std::getenv("PERI_CIV_PEOPLE");crowd&&*crowd){const size_t before=wishes.size();      // the people of the place, in a file of their own: `form name x y z spin seed`, `route n speed` and its points, `walk seed metres` (people-maker.hpp)
            const std::string bad=people::read(crowd,[&](Make m,double x,double y,double z,double spin,unsigned seed){if(wishes.size()>=16384)stop("too many forms");wishes.push_back({m,{x,y,z},spin,seed});});if(!bad.empty())stop(bad);civ::life::warmHeads(wishes.size()-before,[&](size_t i){const auto& q=wishes[before+i];q.make(q.seed,0);});}
#ifdef CIV_CARTS
        if(const carts::Fleet* fleet=carts::fleet())for(size_t i=0;i<fleet->cart.size();++i)wishes.push_back({&carts::make,{0,0,0},0,unsigned(i)});      // vehicles: each carries its own place, worked out from the clock
#endif
        finishWays(all);
        std::fclose(f);if(!houses&&wishes.empty()&&all.copies.empty()&&all.all.empty()&&blocks.empty())stop(std::string("nothing at all in ")+name);
        if(!houses&&all.copies.empty()&&all.all.empty())all.put(Oval,{0,0,0},{.0004,.0004,.0004},Dark);      // a place of forms only: a grain, so that the town itself has a box
        for(size_t i=0;i<cuts.size();++i){
            const Cut& c=cuts[i];const double r=std::hypot(c.hx,c.hz)+.01;
            for(double x=std::floor((c.x-r)/16)*16;x<=c.x+r;x+=16)for(double z=std::floor((c.z-r)/16)*16;z<=c.z+r;z+=16)cutsAt[cell(x+8,z+8)].push_back(int(i));
        }
        if(number("PERI_CIV_CUTGRID",0)){cutGrid.set(cuts);std::fprintf(stderr,"PERI_CIV: %zu cuts, %zu cells of 2 m, %zu entries, %.1f MB\n",cuts.size(),cutGrid.cells,cutGrid.id.size(),cutGrid.bytes()/1048576.);}
        if(!aged.empty()&&aged.size()!=feet.size()){fair::once("aged","`aged` lines and houses differ in number in PERI_CIV_EXTRA");aged.resize(feet.size());}closeAges();
        for(size_t i=0;i<feet.size();++i){const Foot& c=feet[i];const double r=std::hypot(c.hx,c.hz)+1.5;for(double x=std::floor((c.x-r)/16)*16;x<=c.x+r;x+=16)for(double z=std::floor((c.z-r)/16)*16;z<=c.z+r;z+=16)feetAt[cell(x+8,z+8)].push_back(int(i));}
        if(building::here().on)for(const Foot& c:feet)wards.push_back({building::district(c.x,c.z,78.,877u),building::district(c.x,c.z,165.,881u)});      // lane and quarter of every house, once
        finish(all,ends,houses);
        const int boxes=number("PERI_CIV_BOXES",1);boxFrom=int(all.all.size());if(boxes)for(const Block& q:blocks)block(all,q);      // 0: stand-ins left out, 1: grey stone, 2: pink, to find them
        boxTo=boxes==2?int(all.all.size()):boxFrom;if(!blocks.empty())std::fprintf(stderr,"PERI_CIV: %zu plain blocks stand for works that are not built yet: %s\n",blocks.size(),boxes==2?"PINK":boxes?"drawn as they are, NOT for showing":"left out");
        hollows.plant();if(!hollows.empty())std::fprintf(stderr,"PERI_CIV: %zu hollows in the rock\n",hollows.all.size());
        if(posts.empty())civ::waylamps::plan(walked,[&](double x,double y,double z,double tx,double tz,double high){posts.push_back({{x,y,z},{tx,0,tz},high,true});});
        for(const Post& q:posts)streetLamp(all,q.at,q.to,q.high,q.post,q.lumens),gather(q.at,q.to,q.high,q.lumens);
        if(const char* n=std::getenv("PERI_CIV_MYBEDS")){std::FILE* o=std::fopen(n,"w");if(!o)stop(std::string("cannot write ")+n);for(const auto& q:all.beds)std::fprintf(o,"%.4f %.4f %.4f %.6f %.6f %.6f %.6f %.6f %.6f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %d %d\n",q.at.x,q.at.y,q.at.z,q.u.x,q.u.y,q.u.z,q.w.x,q.w.y,q.w.z,q.hx,q.hz,double(q.soil),double(q.headroom),double(q.side),double(q.water),double(q.care),int(q.hangs),int(q.climbs));std::fclose(o);}
        if(civ::Fleet::on())fleet.room(kit.lib.f,all);root=kit.lib.f.add(all.take());if(civ::Fleet::on())fleet.settle(kit.lib.f,{root});lampsOf(root,{0,0,0},{1,0,0},{0,1,0},{0,0,1});if(ShopFronts::on()){std::vector<P> where;for(const LampSpot& l:lamps)where.push_back({l.at[0],l.at[1],l.at[2]});shopList.find(kit,root,{0,0,0},{1,0,0},{0,1,0},{0,0,1});shopList.lamps(where);if(wares::on())warePlan.make(shopList.all,int(shops::lane()));size_t in=0;for(int i:shopList.ofLamp)in+=i>=0;std::fprintf(stderr,"PERI_CIV: %zu shops with hours of their own, %zu of them empty, %zu lamps in them\n",shopList.all.size(),shopList.dusty.size(),in);}box=kit.lib.f.part[root].box;{std::vector<Copy> g;glass::gather<HouseKit,P,Copy>(kit,root,{0,0,0},{1,0,0},{0,1,0},{0,0,1},g);if(!g.empty()){Build b;b.copies=std::move(g);const size_t n=b.copies.size();this->clear=kit.lib.f.add(b.take());std::fprintf(stderr,"PERI_CIV: clear glass before the rooms of %zu blocks\n",n);}}
        std::fprintf(stderr,"PERI_CIV: %d houses, %.0f bodies shown, %zu lamps, %zu of them street lamps, box %.1f %.1f %.1f to %.1f %.1f %.1f\n",houses,kit.lib.f.shown(root),lamps.size(),posts.size(),box.lo.x,box.lo.y,box.lo.z,box.hi.x,box.hi.y,box.hi.z);
        if(Rooms::homeWin()){const auto c_=std::chrono::steady_clock::now();const size_t n_=Rooms::ownBars(kit.lib.f);std::fprintf(stderr,"PERI_CIV: %zu windows with solid bars of their own, found in %.2f s\n",n_,std::chrono::duration<double>(std::chrono::steady_clock::now()-c_).count());}
        double bytes=0;for(const Part& q:kit.lib.f.part)bytes+=double(q.solid.size()*sizeof(Solid)+q.copy.size()*sizeof(Copy)+q.two.size()*sizeof(Part::Node)+q.wide.size()*sizeof(Part::Wide)+q.order.size()*4);
        std::fprintf(stderr,"PERI_CIV: %zu stored parts, %.1f MB, of these %.1f MB for the town's %zu copies; made in %.2f s\n",kit.lib.f.part.size(),bytes/1e6,kit.lib.f.part[root].copy.size()*sizeof(Copy)/1e6,kit.lib.f.part[root].copy.size(),std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count());
        kit.slim();
        {auto& all=kit.lib.f.part;std::vector<char> used(all.size(),0);std::vector<int> todo{int(root)};if(this->clear>=0&&size_t(this->clear)<all.size())todo.push_back(this->clear);
            while(!todo.empty()){const int k=todo.back();todo.pop_back();if(used[size_t(k)])continue;used[size_t(k)]=1;for(const Copy& c:all[size_t(k)].copy)if(!used[size_t(c.part)])todo.push_back(c.part);}
            const char* ask=std::getenv("PERI_CIV_UNUSED");const bool give=ask&&std::atoi(ask)>0;double idle=0;size_t many=0;
            for(size_t k=0;k<all.size();++k)if(!used[k]){Part& q=all[k];const double b=double(q.solid.capacity()*sizeof(Solid)+q.copy.capacity()*sizeof(Copy)+q.two.capacity()*sizeof(Part::Node)+q.wide.size()*sizeof(Part::Wide)+q.order.capacity()*sizeof(int));if(b==0)continue;++many;idle+=b;
                if(give){Part e;e.box=q.box;e.bed=std::move(q.bed);e.gone=true;q=std::move(e);}}
            if(give)malloc_trim(0);      // the many small pieces go back to the machine, not only to the heap
            std::fprintf(stderr,"PERI_CIV_UNUSED: %zu of %zu stored parts are used by nothing here, %.1f MB, %s\n",many,all.size(),idle/1e6,give?"given back":"kept");}
    }
};
static void joints(const Place&);
static Place& harbour(){static Place p;return p;}
static const Place& place(){static const Place& p=harbour();static const bool told=(joints(p),true);(void)told;return p;}
// People behind panes: rooms.hpp asks for them by kind, the figures are those of the street with simple heads.
struct PaneGuest final:Rooms::Guest {bool home=false;std::shared_ptr<const Form> form;
    bool trace(P o,P d,double far,double pixel,double& t,P& flat,P& n,P& colour)const override{FormHit h;if(!form->trace(o,d,1e-4,far,pixel,h))return false;t=h.t;flat=h.flat;n=h.normal;colour=h.colour;
        if(Rooms::shopLamps()||(home&&Rooms::homeLight())){const double hi=std::max({colour.x,colour.y,colour.z}),lo=std::min({colour.x,colour.y,colour.z}),sat=hi>1e-6?(hi-lo)/hi:0,cloth=std::max(std::clamp((colour.y/std::max(colour.x,1e-6)-.68)/.12,0.,1.),std::clamp((colour.z/std::max(colour.x,1e-6)-.75)/.15,0.,1.)),knee=.58-.30*cloth;
            if(sat>knee){const double k=(knee+.3*(sat-knee))/sat,grey=.2126*colour.x+.7152*colour.y+.0722*colour.z;colour=(P{grey,grey,grey}*(1-k)+colour*k)*(1-.2*cloth);}}
        return true;}
    bool blocks(P o,P d,double far)const override{return form->blocks(o,d,1e-3,far,0);}};
static std::shared_ptr<const Rooms::Guest> paneGuest(int kind,unsigned seed,double time){
    if(kind>=10){const civ::life::Place at;if(kind==14||kind==15){auto form=civ::life::passing(civ::life::talker(seed,at,time,seed%3==0),{0,0,0},false);if(!form)return nullptr;auto g=std::make_shared<PaneGuest>();g->home=true;g->form=std::move(form);return g;}auto one=civ::life::passing(kind==12?civ::life::reader(seed,at,time,.50f):kind==11?civ::life::reader(seed,at,time,.47f):kind==13?civ::life::cook(seed,at,time,.90f):civ::life::diner(seed,at,time,.47f,.76f),{0,0,0},false);if(!one)return nullptr;auto g=std::make_shared<PaneGuest>();g->home=true;g->form=std::move(one);return g;}      // put-homefolk.py
    auto form=kind==0||kind==3?civ::life::counterPerson(kind?1:0,seed,time,1.f,.50f):civ::life::indoorPerson(kind==1?(Rooms::shopGoods()&&seed%5==0?"reader":"diner"):"worker",seed,time);if(!form)return nullptr;auto g=std::make_shared<PaneGuest>();g->form=std::move(form);return g;}
static const Rooms& rooms(){static const Rooms r=[]{Rooms::who()=&paneGuest;return Rooms();}();return r;}
// Light from sky and walls at one pixel. Each pixel of a 4 x 4 block has its own directions; their mean over the block's 16 sets,
// taken only from the same surface, has no pattern. Kept per picture, because neighbours are asked before their own turn comes.
static int skySets(){static const int n=number("PERI_CIV_SKYSETS",16)==64?64:16;return n;}      // different sets of sky directions among neighbouring pixels
struct Gathered {P p,flat;double up[2]{0,0},down[2]{0,0};double seen=0;P around,aroundLand,back[2];bool any=false;P toward;};
struct Dots;
// The eye's ray through what stands still (still.hpp, kind 2): asked by its direction, the land's distance and its width.
// Bytes per pixel count: the axes are shared by a house, and what few pixels have lies apart.
struct EyeRare {P ld;double lift,glassT;P glassN;const Hollow* hall;};
struct EyeKept {std::uint64_t ask;double t;P n,local,ln;const Solid* what;const double* ax;const EyeRare* rare;unsigned key,owner,house;short mat;bool found;
    static bool window(int m){return m==Pane||m==Shopfront||m==Workpane;}                    // only these ask for the ray in the part's own frame (rooms().look)
    // Left out: the part's size and number, which nobody asks of an eye's hit.
    void give(Found& h)const{h.t=t;h.n=n;h.local=local;h.ln=ln;h.what=what;h.key=key;h.owner=owner;h.house=house;h.mat=mat;h.hit=found;if(ax)std::memcpy(h.ax,ax,72);if(rare)h.ld=rare->ld;}
    bool take(civ::still::Store& to,const Found& h,bool found_,const EyeRare& r){
        found=found_;t=h.t;n=h.n;local=h.local;ln=h.ln;what=h.what;key=h.key;owner=h.owner;house=h.house;mat=short(h.mat);ax=nullptr;rare=nullptr;if(!found)return true;
        static_assert(sizeof h.ax==72);if(!(ax=to.axes.get(to.room,&h.ax[0].x)))return false;
        if(window(h.mat)||r.lift!=0||r.glassT!=0||r.hall){EyeRare* q=to.room.get<EyeRare>(1);if(!q)return false;*q=r;rare=q;}return true;}
};
static_assert(sizeof(EyeKept)==128);
struct Kept {
    std::vector<double> key;int w=0,h=0;
    std::once_flag dotted;std::shared_ptr<Dots> dots;                   // PERI_CIV_POINTS: the small lamps of this picture
    std::once_flag baked;std::unique_ptr<peri::civ::SkyStore> store;
    // Storage only. Keep the existing absolute pixel centers and the full 5 by 5 filter across page boundaries.
    static constexpr int cw=32,ch=16;
    struct Page {
        Gathered value[cw*ch];
        std::atomic<unsigned char> state[cw*ch]; // 0 untouched, 1 tracing, 2 published
        Page(){for(auto& x:state)x.store(0,std::memory_order_relaxed);}
    };
    const int across; const size_t count;
    const std::unique_ptr<std::atomic<Page*>[]> slots;
    struct Row {float v[20],all;};                                       // PERI_CIV_SKYTENT=2: one row of the smoothing, not yet divided by its weight
    struct RowPage {Row value[cw*ch];std::atomic<unsigned char> state[cw*ch];RowPage(){for(auto& x:state)x.store(0,std::memory_order_relaxed);}};
    std::unique_ptr<std::atomic<RowPage*>[]> lanes;
    struct Small {float p[3]{},flat[3]{},v[20]{};bool any=false;};          // PERI_CIV_SKYTENT=2: one pixel's own light, in the order of Row; p from the eye
    struct SmallPage {Small value[cw*ch];std::atomic<unsigned char> state[cw*ch];SmallPage(){for(auto& x:state)x.store(0,std::memory_order_relaxed);}};
    std::unique_ptr<std::atomic<SmallPage*>[]> smalls;
#ifdef CIV_SKYCOUNT
    static inline std::atomic<long long> live{0},peak{0};static void counted(long long n){const long long q=live.fetch_add(n)+n;long long m=peak.load();while(q>m&&!peak.compare_exchange_weak(m,q)){}}
#else
    static void counted(long long){}
#endif
    SmallPage& small(int x,int y){
        auto& slot=smalls[size_t(y/ch)*across+x/cw];SmallPage* p=slot.load(std::memory_order_acquire);
        if(!p){std::unique_ptr<SmallPage> fresh(new SmallPage);if(slot.compare_exchange_strong(p,fresh.get(),std::memory_order_acq_rel,std::memory_order_acquire)){p=fresh.release();counted(sizeof(SmallPage));}}
        return *p;
    }
    RowPage& lane(int x,int y){
        auto& slot=lanes[size_t(y/ch)*across+x/cw];RowPage* p=slot.load(std::memory_order_acquire);
        if(!p){std::unique_ptr<RowPage> fresh(new RowPage);if(slot.compare_exchange_strong(p,fresh.get(),std::memory_order_acq_rel,std::memory_order_acquire)){p=fresh.release();counted(sizeof(RowPage));}}
        return *p;
    }
    Kept(std::vector<double> k,int width,int height):key(std::move(k)),w(width),h(height),
        across((w+cw-1)/cw),count(size_t(across)*((h+ch-1)/ch)),slots(new std::atomic<Page*>[count]){
        for(size_t i=0;i<count;++i)slots[i].store(nullptr,std::memory_order_relaxed);
        if(number("PERI_CIV_SKYTENT",0)==2){lanes.reset(new std::atomic<RowPage*>[count]);for(size_t i=0;i<count;++i)lanes[i].store(nullptr,std::memory_order_relaxed);smalls.reset(new std::atomic<SmallPage*>[count]);for(size_t i=0;i<count;++i)smalls[i].store(nullptr,std::memory_order_relaxed);}
    }
    // A caller holds the view, and hence this Kept, from lookup through the last read.
    ~Kept(){const auto drop=[](auto* q){if(q){counted(-(long long)sizeof(*q));delete q;}};for(size_t i=0;i<count;++i){drop(slots[i].load(std::memory_order_relaxed));if(lanes){drop(lanes[i].load(std::memory_order_relaxed));drop(smalls[i].load(std::memory_order_relaxed));}}}
    Page& page(int x,int y){
        auto& slot=slots[size_t(y/ch)*across+x/cw];
        Page* p=slot.load(std::memory_order_acquire);
        if(!p){
            std::unique_ptr<Page> fresh(new Page);
            if(slot.compare_exchange_strong(p,fresh.get(),std::memory_order_acq_rel,std::memory_order_acquire)){p=fresh.release();counted(sizeof(Page));}
        }
        return *p;
    }
};
// PERI_CIV_CLOUDLAMPS=1 (put-lightlamps.py): what of either sun reaches the town's middle; the renderer knows
extern "C" __attribute__((weak)) void peri_civ_open(const double* at,double* share);
static dusk::Share openShare(const P& o){static const bool on=[]{const char* q=std::getenv("PERI_CIV_CLOUDLAMPS");return q&&*q=='1';}();if(!on||!peri_civ_open)return {};const double at[3]={o.x,o.y,o.z};double to[2]={1,1};peri_civ_open(at,to);return {to[0],to[1]};}
extern "C" __attribute__((weak)) int civSunGives(int,const double*,double,double);
struct View {const Place& at;P eye,sun[2];double radius[2];int open,rays;double reach;std::FILE* probe;std::shared_ptr<const Crowd> forms;double hour;int more;bool turn;P ahead,right,over;double scale;int w,h;std::shared_ptr<Kept> kept;int test=0,gives=-1;bool gone(int k)const{return gives>=0&&!(gives>>k&1);}double real=-1;dusk::Share share{};dusk::Now lampsNow{};std::shared_ptr<const sunlist::Picture<Crowd>> list;std::shared_ptr<civ::still::Store> still;      // still: only while the camera stands, see still.hpp
#ifdef CIV_GLOW
    std::shared_ptr<const glow::Airy> shine;                            // what shines in the air, sorted by direction from this eye
#endif
    int cellOf(P d)const{const double z=d.dot(ahead);if(z<=0)return 0;const int x=int(std::floor(d.dot(right)/z*scale+w*.5)),y=int(std::floor(d.dot(over)/z*scale+h*.5));return skySets()==64?(x&7)|(y&7)<<3:(x&3)|(y&3)<<2;}};      // place of a pixel in its 4 x 4 block
static bool meet(const View& v,P o,P d,double from,double far,double pixel,FormHit& best){
    bool any=false;
    v.forms->walk(o,d,from,far,[&](const Posed& q){
        const P a=q.into(o-q.at),b=q.into(d);FormHit h;
        if(q.near(a,b,from,far)&&q.form->trace(a,b,from,far,pixel,h)&&h.t<far){far=h.t;best=h;best.flat=q.back(h.flat);best.normal=q.back(h.normal);best.paneN=q.back(h.paneN);any=true;}
        return false;
    });
    return any;
}
// Where the time goes, summed over all threads; printed when the program ends.
struct Clock {std::atomic<long long> hit{0},sun{0},sky{0},stored{0},land{0},rays{0},hits{0},skin{0},cause{0},shade{0},looks{0},skins{0};~Clock(){if(skins)std::fprintf(stderr,"PERI_CIV thread seconds: materials %.2f, of these causes %.2f and shaded %.2f; %lld hits with a material, %.2f looks each\n",skin/1e9,cause/1e9,shade/1e9,skins.load(),double(looks)/skins);if(rays)std::fprintf(stderr,"PERI_CIV thread seconds: nearest hit %.1f, suns on houses %.1f, sky and walls around %.1f, looking up the stored sky %.1f, shadow on land and plants %.1f; %lld rays, %lld hits\n",hit/1e9,sun/1e9,sky/1e9,stored/1e9,land/1e9,rays.load(),hits.load());}};
static Clock spent;static civ::still::Tally stillEye("the eye's ray"),stillMiddle("ray to a pixel's middle"),stillWalls("sky rays of a pixel"),stillMaterial("material at the eye's hit");
inline bool untimed(){static const bool on=[]{const char* q=std::getenv("PERI_CIV_UNTIMED");return q&&*q=='1';}();return on;}
struct Span {std::atomic<long long>& to;std::chrono::steady_clock::time_point t=untimed()?std::chrono::steady_clock::time_point{}:std::chrono::steady_clock::now();~Span(){if(!untimed())to+=(std::chrono::steady_clock::now()-t).count();}};
static double radiusOf(int m,const Solid& s){                       // metres, a guess by material; 0 for large pieces, because a wall is often several of them side by side
    if(std::max({s.h.x,s.h.y,s.h.z})>1.6)return 0;
    static const bool noSeam=[]{const char* q=std::getenv("PERI_CIV_NOSEAM");return q&&*q=='1';}();
    if(noSeam&&(m==Granite||m==Ashlar)&&s.kind==Box&&std::min(s.h.x,s.h.z)<=.2&&std::max(s.h.x,s.h.z)>.5&&s.h.y>=.3)return 0;      // a piece of a wall: its neighbour goes on in the same plane
    switch(m){case Timber:case Bark:return .002;case Hull:case Coat:case Dark:case Plate:case Rust:case Copper:case Bronze:return .001;case Granite:case Ashlar:case Lime:case Sand:case Pave:case Concrete:return .008;case Slab:return .014;case Pane:case Shopfront:case Workpane:case Lamp:return 0;default:return .004;}
}
static const Weather weather=[]{Weather w{.45,.42,.4,.35,{.43,.335,.235}};if(const char* v=std::getenv("PERI_CIV_STONE")){P c;if(std::sscanf(v,"%lf %lf %lf",&c.x,&c.y,&c.z)!=3||!(c.x>0&&c.x<1&&c.y>0&&c.y<1&&c.z>0&&c.z<1))stop("bad PERI_CIV_STONE");w.stone=c;}if(building::here().on)w.stone=P(building::ground());return w;}();      // colour of the place's own rock
// PERI_CIV_JOINTS=FILE: one line `joint X Y Z size way` for every place in the joints where a small plant may stand; metres from the planet's middle,
// on the drawn surface, from the very numbers the paving is drawn with. Not on stairs. Off without the variable.
static void joints(const Place& p){
    const char* name=std::getenv("PERI_CIV_JOINTS");if(!name)return;std::FILE* f=std::fopen(name,"w");if(!f)stop(std::string("cannot write ")+name);int count=0;
    const auto& all=p.kit.lib.f.part[p.root].solid;
    for(size_t i=0;i<all.size();++i){
        const auto g=p.grounds.find(int(i));if(g==p.grounds.end()||g->second.as>=0||g->second.g.stairs||p.beneath.count(int(i)))continue;const Solid& q=all[i];if(q.kind!=Box)continue;
        const double mid=q.c.dot(q.u)+g->second.phase;way::tufts(mid-q.h.x,mid+q.h.x,g->second.g,weather,[&](double s,double x,double size){
            const P at=p.origin+p.outside(q.c+q.u*(s-mid)+q.w*x+q.v*q.h.y);std::fprintf(f,"joint %.4f %.4f %.4f %.3f %u\n",at.x,at.y,at.z,size,g->second.g.seed);++count;});
    }
    std::fclose(f);std::fprintf(stderr,"PERI_CIV: %d places for small plants in the joints\n",count);
}
// PERI_CIV_MEANS=1: detail finer than a pixel is read from stored means of walls, paving and metal (civ/worlds/engine). Made ahead (civ-ahead.hpp), then only read.
static sett::Lane settLane(const way::Ground& g,const Weather& w){
    sett::Lane q;q.half=g.half;q.seed=g.seed;q.use=g.use;q.shade=std::max(g.shade,.3+.2*((g.left==way::House)+(g.right==way::House)));q.earth=sett::soilOf(w);
    q.age=.25+.6*skin::rnd(int(g.seed),5,77);q.kind=g.half>3.2?sett::Slab:g.half>2.3?sett::Main:g.half>1.9?sett::Market:g.half<1.1||g.seed%5==0?sett::Poor:sett::Plain;
    q.drain=g.half<.75?0:g.right==way::House?1:g.left==way::House?-1:g.half>1?1:0;return q;
}
#include "civ-means-key.hpp"
struct Stored {wall::Means onWall;way::Means onWay;metal::Means onMetal;std::atomic<bool> done{false};static constexpr int walls=wall::Means::rows,ways=way::Means::rows,metals=metal::Means::rows;};
static Stored& storing(){static const std::unique_ptr<Stored> s=std::make_unique<Stored>();return *s;}
static bool meansOn(){static const bool on=number("PERI_CIV_MEANS",0)!=0;return on;}
static const Stored* stored(){return meansOn()&&storing().done.load(std::memory_order_acquire)?&storing():nullptr;}
// A flat box of cloth: its weave, seams and hems, and the light it lets through. Shape (sag, folds, wind) comes with the kit's own cloth body.
struct Drape {cloth::Result r;double thick;};
static bool drape(const Found& h,double px,Drape& out){
    if(h.mat!=Cloth&&h.mat!=Saffron&&h.mat!=Indigo&&h.mat!=Wool&&h.mat!=Olive||!h.what||h.what->kind!=Box)return false;
    const Solid& q=*h.what;const double a=q.h.x,b=q.h.y,c=q.h.z,thin=std::min({a,b,c});if(thin>.03||a+b+c-thin-std::max({a,b,c})<.06)return false;
    sag::Hang g;g.sag=g.folds=0;g.spans=1;g.seed=h.key%100003u;P x=q.u,y=q.v,z=q.w;
    if(b==thin){g.X=a;g.Z=c;g.hung=false;}else if(c==thin){y=q.w;z=q.v*-1.;g.X=a;g.Z=b;g.hung=true;}else{x=q.w;y=q.u;z=q.v*-1.;g.X=c;g.Z=b;g.hung=true;}
    const double face=h.ln.dot(y);if(std::abs(face)<.5)return false;
    const P at=h.local-q.c;out.r=cloth::surface(g,h.mat,at.dot(x),at.dot(z),face>0?1:-1,px,h.key,weather);
    const auto turn=[&](P n){return (x*n.x+y*n.y+z*n.z).unit();};out.r.s.normal=turn(out.r.s.normal);out.r.s.flat=turn(out.r.s.flat);out.thick=2*thin;return true;
}
// Single pieces of wood and metal. body: the piece as the material wants it; a flat metal roof is turned so that w points down its fall.
struct Piece {bool isWood=false,isMetal=false;metal::Use use;Solid body;};
static unsigned homeOf(const Found& h){return h.house?h.house:h.owner|1u;}             // one number per house, never 0
static Piece pieceOf(const Found& h){
    Piece r;if(!h.what)return r;const P e=h.what->h;const double big=std::max({e.x,e.y,e.z});
    if(h.mat==Timber||h.mat==Bark){r.isWood=big<2.5;if(r.isWood)r.body=*h.what;return r;}
    if(h.mat!=Rust&&h.mat!=Dark&&h.mat!=Hull&&h.mat!=Coat&&h.mat!=Plate&&h.mat!=Copper&&h.mat!=Bronze)return r;
    if(h.mat==Plate&&big>1.6)return r;                               // hull walls belong to wall.hpp: belts and rows of plates
    r.isMetal=true;r.use.house=homeOf(h);r.body=*h.what;Solid& b=r.body;
    if(b.kind==Box&&e.y<.12&&std::min(e.x,e.z)>.8&&b.v.y>.7&&h.mat!=Bronze&&h.mat!=Copper){
        if(std::abs(b.u.y)>std::abs(b.w.y)){const P u=b.u;b.u=b.w;b.w=u*-1.;std::swap(b.h.x,b.h.z);}
        if(b.w.y>0){b.w=b.w*-1.;b.u=b.u*-1.;}
        r.use.as=metal::Ribbed;
    }
    return r;
}
static int looksMost(){static const int n=std::clamp(int(number("PERI_CIV_LOOKS",6)),1,6);return n;}      // 1: one look per pixel, as wide as its long side, as before 22 December 2026 15:00
static bool plain(){static const bool on=number("PERI_CIV_PLAIN",0);return on;}      // materials and glass left out altogether: only for measuring what they cost
static Surface grey(P n){Surface s;s.colour={.4,.36,.3};s.rough=.9;s.metal=0;s.normal=n;return s;}
static bool dark(const View& v){return dusk::dark(v.sun[0].y,v.sun[1].y,v.share);}         // the lamps come on when both suns are low
// Rank of every lamp: in the open those in shade rather first, those under the free sky rather last, evenly spread, half of it chance, so a lane never comes on as one. Rooms: 5 + chance. -1: burns by day too (shops, work places), left alone. Made once.
static const std::vector<float>& lampRanks(){
    static const std::vector<float> rank=[]{const Place& p=place();const size_t n=p.lamps.size();const auto since=std::chrono::steady_clock::now();std::vector<float> key(n,-1.f),r(n,-1.f);
        const auto room=[&](size_t i){(void)i;return [&]{if(std::binary_search(p.workLamps.begin(),p.workLamps.end(),i))return 2;const auto in=[&](const std::vector<int>& q){return i<q.size()&&q[i]>=0;};if(in(p.shopList.ofLamp)&&p.shopList.burns(i,12.5))return 2;if(in(p.shopList.ofLamp)||in(p.shopList.ofRoom)||in(p.shopList.ofHome))return 1;return 0;}();};std::atomic<size_t> next{0};std::vector<std::thread> team;
        for(int k=0;k<8;++k)team.emplace_back([&]{for(size_t a;(a=next.fetch_add(256))<n;)for(size_t i=a;i<std::min(n,a+256);++i){if(const int k_=room(i)){if(k_==1)r[i]=float(3+civ::skin::rnd(int(i%1000003u),int(i/1000003u),979));continue;}const LampSpot& l=p.lamps[i];const P o{l.at[0],l.at[1],l.at[2]};int free=0;
            for(int j=0;j<8;++j){const P d{.819152*std::cos(.7853982*j+.3),.573576,.819152*std::sin(.7853982*j+.3)};Found g;g.t=60;free+=!p.trace(o+d*.5,d,1e-3,g,true);}
            key[i]=float(.45*free/8+.55*civ::skin::rnd(int(std::floor(o.x*4)),int(std::floor(o.z*4))*13+int(std::floor(o.y*4)),977));}});
        for(auto& t:team)t.join();std::vector<int> order;for(size_t i=0;i<n;++i)if(key[i]>=0)order.push_back(int(i));std::stable_sort(order.begin(),order.end(),[&](int a,int b){return key[size_t(a)]<key[size_t(b)];});
        for(size_t i=0;i<order.size();++i)r[size_t(order[i])]=float((i+.5)/order.size());
        for(size_t i=1;i<n;++i){const LampSpot &a=p.lamps[i-1],&b=p.lamps[i];if(r[i]>=0&&r[i-1]>=0&&b.edge>-1&&std::abs(a.at[0]-b.at[0])+std::abs(a.at[1]-b.at[1])+std::abs(a.at[2]-b.at[2])<.6f)r[i]=r[i-1];}      // the light a hood throws down belongs to the lamp in it
        if(std::getenv("PERI_CIV_CHECK"))std::fprintf(stderr,"PERI_CIV: ranks of %zu lamps in %.2f s, %zu in the open, %zu in rooms\n",n,std::chrono::duration<double>(std::chrono::steady_clock::now()-since).count(),order.size(),size_t(std::count_if(r.begin(),r.end(),[](float q){return q>=3;})));return r;}();return rank;}
static LampSpot ranked(size_t i){LampSpot l=place().lamps[i];if(dusk::wanted()){const float r=lampRanks()[i];if(r>=0)dusk::mark(l,2+r);}return l;}
static double rankAt(P p){return civ::skin::rnd(int(std::floor(p.x*4)),int(std::floor(p.z*4))*13+int(std::floor(p.y*4)),978)*.5;}      // stalls and strings: in the first half of dusk
// How far the lamp whose body is hit here has come up
static double bodyUp(const View& v,P on){
    if(!dusk::wanted())return 1;double best=.4,a=1;for(int n:v.forms->nearest(on,true)){const LampSpot& l=v.forms->light[size_t(n)];const double r=(P{l.at[0],l.at[1],l.at[2]}-on).size();if(r<best){best=r;a=dusk::length(l);}}
    return a<1.5||(a>3.5&&a<4.5)?1:dusk::rise(a>4.5?a-5:a-2,dusk::shared().get());}
static void glowing(Crowd& c){                                      // signs and holograms: their light, and which of them shine in the air
#ifdef CIV_GLOW
    std::vector<size_t> bright;for(size_t i=0;i<c.all.size();++i)if(dynamic_cast<const glow::Bright*>(c.all[i].form.get()))bright.push_back(i);
    std::stable_sort(bright.begin(),bright.end(),[&](size_t i,size_t j){const P& a=c.all[i].at;const P& b=c.all[j].at;return a.x!=b.x?a.x<b.x:a.z!=b.z?a.z<b.z:a.y<b.y;});      // by place: the order in c.all changes when a boat or a walker moves, and with it the list of lamps would be sorted anew
    const auto moves=[&](size_t i){return dynamic_cast<const carts::Lit*>(c.all[i].form.get())!=nullptr;};std::stable_partition(bright.begin(),bright.end(),[&](size_t i){return !moves(i);});      // vehicles last: from the first of them on every lamp moves
    size_t firstMoving=size_t(-1);
    for(size_t i:bright){const auto* b=dynamic_cast<const glow::Bright*>(c.all[i].form.get());const bool moving=moves(i);if(moving&&firstMoving==size_t(-1))firstMoving=c.light.size();
        const Posed& q=c.all[i];c.airy.push_back(int(i));
        for(const auto& s:b->spots()){const P at=q.at+q.back(s.at),aim=q.back(s.aim);LampSpot l;l.at[0]=float(at.x);l.at[1]=float(at.y);l.at[2]=float(at.z);l.aim[0]=float(aim.x);l.aim[1]=float(aim.y);l.aim[2]=float(aim.z);
            l.power[0]=float(s.power.x);l.power[1]=float(s.power.y);l.power[2]=float(s.power.z);l.size=float(s.size);l.edge=float(s.edge);l.full=float(s.full);l.reach=float(s.reach);if(moving){const double n=std::sqrt(double(l.aim[0])*l.aim[0]+double(l.aim[1])*l.aim[1]+double(l.aim[2])*l.aim[2]);if(n>1e-6)for(float& e:l.aim)e=float(e*(4.25/n));else{l.aim[0]=0;l.aim[1]=-4.25f;l.aim[2]=0;}}else if(dusk::wanted())dusk::mark(l,dynamic_cast<const civ::glow::Own*>(c.all[i].form.get())?2+rankAt(q.at):4);c.light.push_back(l);}      // 4.25: this lamp moves
    }
    static const bool tell=std::getenv("PERI_CIV_LAMPLIST")!=nullptr;if(tell)std::fprintf(stderr,"PERI_CIV: %zu lamps, moving from %lld on\n",c.light.size(),firstMoving==size_t(-1)?-1LL:static_cast<long long>(firstMoving));
#endif
}
static bool steady(){static const bool on=number("PERI_CIV_HOURS",0)!=0;return on;}
// The hour people live by (put-living.py, agent a5fb789b, 24 Dec 2026; coordinator: "the evening is counted from nightfall at each place, by the light at the place, not by the clock").
// 17 = it gets dark here, 8.6 (32.6) = it gets light. After nightfall the hours run on at their own pace: people go to bed some hours after dark. A short night never reaches those hours: most stay lit, and in its last part the clock runs quickly
// through the rest, so that lamps go out one by one and nothing jumps. By day, away from both ends, it is the sun's own hour as before. Only the two suns and the planet's axis go in: every player gets the same, nothing is remembered.
namespace living {
inline double light(double main,double second){const auto deg=[](double h){return std::asin(std::clamp(h,-1.,1.))*57.29577951308232;};return std::max(deg(main),deg(second)+1.72)-4;}      // above 0: light enough to do without a lamp; the higher sun at 4 degrees, the second counts as in dusk::low
inline double soft(double a,double b,double x){x=std::clamp((x-a)/(b-a),0.,1.);return x*x*(3-2*x);}
inline double hour(const double* up,const float* a,const float* b,int body){
    static const double table[5][3]={{.4300017810761546,-.793849441986747,-.4300017810761546},{-.28,.94,.20},{.4300017810761546,-.793849441986747,-.4300017810761546},{.13,-.91,-.36},{-.18,-.71,-.68}};      // ephemeris.hpp: the axis each planet turns about
    const double* q=table[body>=0&&body<5?body:0];const double n=std::sqrt(q[0]*q[0]+q[1]*q[1]+q[2]*q[2]),k[3]={q[0]/n,q[1]/n,q[2]/n};const auto dot=[](const auto* u,const auto* v){return double(u[0])*v[0]+double(u[1])*v[1]+double(u[2])*v[2];};
    double c[2][3];const float* s[2]={a,b};for(int i=0;i<2;++i){const double x[3]={k[1]*s[i][2]-k[2]*s[i][1],k[2]*s[i][0]-k[0]*s[i][2],k[0]*s[i][1]-k[1]*s[i][0]};c[i][0]=dot(k,s[i])*dot(k,up);c[i][1]=dot(up,s[i])-c[i][0];c[i][2]=dot(up,x);}
    const auto at=[&](double later){const double w=-later*.2617993877991494,co=std::cos(w),si=std::sin(w);return light(c[0][0]+c[0][1]*co+c[0][2]*si,c[1][0]+c[1][1]*co+c[1][2]*si);};      // light so many hours later; a planet's day has 24
    const double own=std::fmod(36+std::atan2(-c[0][2],c[0][1])*-3.819718634205488,24.);const bool day=at(0)>=0;      // own: 12 when the main sun stands highest
    const auto change=[&](double way){for(double t=.1;t<24.05;t+=.1)if((at(way*t)>=0)!=day){double lo=t-.1,hi=t;for(int i=0;i<30;++i){const double m=.5*(lo+hi);((at(way*m)>=0)!=day?hi:lo)=m;}return hi;}return -1.;};
    const double since=change(-1),until=change(1);if(since<0||until<0)return day?std::clamp(own,8.6,17.):own;      // no night or no day here: people keep the clock
    if(day){const double by=8.6+8.4*since/(since+until),w=soft(8.6,9.,own)*(1-soft(16.6,17.,own))*soft(0,1,std::min(since,until));return by+(own-by)*w;}
    const double night=since+until;double h;if(night>=15.6)h=std::min(17+since,std::max(26.,32.6-until));else{const double last=std::clamp(.3*night,.3,3.);h=17+since+(15.6-night)*std::clamp(1-until/last,0.,1.);}
    return h>=24?h-24:h;}
}
static double hourOf(const Place& p,const float* a,const float* b){const double far_=p.origin.size();const int body_=far_<5e6?2:far_<10.5e6?0:far_<12.5e6?4:far_<15e6?3:1;const double up[3]={p.up.x,p.up.y,p.up.z},s[3]={a[0],a[1],a[2]};const double h=living::hour(up,a,b,body_);if(!steady())return h;const double d=std::fmod(h+24,24.);if(d>=23.5||d<6.5)return 2.5;return d<19&&up[0]*s[0]+up[1]*s[1]+up[2]*s[2]>=.05?12.5:21.;}
// What this file makes ahead of the picture (civ-ahead.hpp): the forms as they stand at this time, and for stills the stored sky.
struct Posing {std::shared_ptr<const Crowd> kept,burning[2];double when=0,madeFor=-1,exact=-1;std::vector<std::shared_ptr<const Form>> made;P sun[2];dusk::Share share{};double hour=12,litAt[2]={-1,-1};
    struct Burnt {bool on;double hour;std::vector<LampSpot> light;std::shared_ptr<const Crowd::Nearby> town;};std::vector<std::shared_ptr<const Burnt>> burnt;};      // PERI_CIV_HOURS=1: the lamps of a time of day, sorted once
// The last moments, each whole; the caller holds the gate. posing(): the one being asked for.
static Posing*& posingNow(){static Posing first;static Posing* now=&first;return now;}
static Posing& posing(){return *posingNow();}
static std::vector<double>& posingTimes(){static std::vector<double> t;return t;}
static bool boatsSail(){return civ::Fleet::on();}      // boats stand in one common place: then one moment only, as before
static void posingFor(double time,double hour){
    (void)hour;if(boatsSail())return;static std::vector<Posing*> held{posingNow()};
    for(size_t i=0;i<held.size();++i)if(Posing* q=held[i];q->kept&&q->when==time&&(!steady()||q->madeFor==hour)){held.erase(held.begin()+std::ptrdiff_t(i));held.push_back(q);posingNow()=q;return;}
    Posing* q=held.back();
    if(q->kept){const auto lists=q->burnt;if(held.size()<3)q=new Posing;else{q=held.front();held.erase(held.begin());*q=Posing{};}q->burnt=lists;held.push_back(q);}
    posingNow()=q;auto& t=posingTimes();t.clear();for(const Posing* k:held)if(k->kept)t.push_back(k->when);t.push_back(time);}
// The kept forms with the lamps that burn under these suns: [0] street lamps off, [1] on. The forms themselves are shared, not made again. The caller holds the gate.
static std::shared_ptr<const Crowd> burning(Posing& q){
    const bool late_=dusk::dark(q.sun[0].y,q.sun[1].y,q.share),on=late_&&number("PERI_CIV_LAMPS",1);auto& to=q.burning[on?1:0];auto& at_=q.litAt[on?1:0];const Place& p=place();      // the suns as in dark() above
    if(to&&at_!=q.hour){std::vector<int> turned;p.shopList.switched(at_,q.hour,turned);if(!turned.empty())to=nullptr;at_=q.hour;}
    if(!to){at_=q.hour;auto c=std::make_shared<Crowd>(*q.kept);c->light.clear();c->airy.clear();std::shared_ptr<const Posing::Burnt> known;if(steady())for(const auto& b:q.burnt)if(b->on==on&&b->hour==q.hour)known=b;
        if(known)c->light=known->light;else if(!ShopFronts::on()){if(on){for(size_t k=0;k<p.lamps.size();++k)c->light.push_back(ranked(k));}else if(number("PERI_CIV_LAMPS",1))for(size_t i:p.workLamps)c->light.push_back(p.lamps[i]);}else if(number("PERI_CIV_LAMPS",1))for(size_t i=0;i<p.lamps.size();++i)if(((on||p.shopList.ofLamp[i]>=0)&&p.shopList.burns(i,q.hour))||(!on&&std::binary_search(p.workLamps.begin(),p.workLamps.end(),i)))c->light.push_back(ranked(i));for(Posed& o:c->all)o.form=my::day(std::move(o.form),!late_,rankAt(o.at));c->bulbs=c->light.size();glowing(*c);c->spread(place().lamps,known?known->town:nullptr);if(steady()&&!known){auto b=std::make_shared<Posing::Burnt>();b->on=on;b->hour=q.hour;b->light.assign(c->light.begin(),c->light.begin()+std::ptrdiff_t(c->bulbs));b->town=c->town;q.burnt.push_back(std::move(b));}to=std::move(c);}
    return to;
}
static void bake(const View& v);
#ifdef CIV_CARTS
// PERI_CIV_GIVEWAY=1: the crowd as this one eye sees it: vehicles near it bend their way round it. The caller holds the gate. Kept for the last eight eyes: the strips of a picture share it.
static std::shared_ptr<const Crowd> giving(const std::shared_ptr<const Crowd>& all,P eye,double time){
    struct Kept {std::shared_ptr<const Crowd> of,own;P eye;};static std::vector<Kept> kept;for(const Kept& k:kept)if(k.of==all&&(k.eye-eye).size()<1e-9)return k.own;
    std::shared_ptr<Crowd> own;for(size_t i=0;i<all->all.size();++i){const auto* dark=dynamic_cast<const my::Out*>(all->all[i].form.get());const auto* v=dynamic_cast<const carts::Vehicle*>(dark?dark->of.get():all->all[i].form.get());if(!v||v->number<0)continue;const P m=v->q.at-eye;if(m.x*m.x+m.z*m.z>20*20)continue;auto f=carts::makeFor(unsigned(v->number),time,eye);if(!f)continue;if(!own)own=std::make_shared<Crowd>(*all);own->all[i].form=dark?std::make_shared<const my::Out>(std::move(f)):std::move(f);}      // by day the vehicle comes in a cover that keeps its lamps out
    if(own)own->refit();const std::shared_ptr<const Crowd> out=own?std::shared_ptr<const Crowd>(own):all;if(kept.size()>=8)kept.erase(kept.begin());kept.push_back({all,out,eye});return out;}
#endif
static void sail(double time){
    if(!civ::Fleet::on())return;Place& p=harbour();
    p.fleet.sail(p.kit.lib.f,p.cuts,time,[&](const civ::Fleet::Boat& b,double x,double z,double t){(void)b;(void)x;(void)z;(void)t;civ::afloat::Water w;      // not wet: the boat stays as it was placed
#ifdef CIV_WATER_CONTACT
        w=contact(p,b.at,x,z,t);
#endif
        return w;});
}
static void aheadParts(){
    using peri::civ::ahead::Where;static std::once_flag once;std::call_once(once,[]{
        const auto there=[](const Where& w){const Posing& q=posing();return q.kept&&q.when==w.time&&std::abs(q.madeFor-q.hour)<1e-4&&std::abs(q.exact-civ::life::dayHour())<1e-4;};      // goods and signs depend on the hour too: two hours asked for at one time (the preparation does) are two crowds
        peri::civ::ahead::add({"forms",0,[there](const Where& w)->size_t{if(there(w))return 0;posing().made.assign(place().wishes.size(),nullptr);return std::max<size_t>(1,place().wishes.size());},
            [](const Where& w,size_t i){if(i<place().wishes.size()){const Wish& q=place().wishes[i];posing().made[i]=q.make(q.seed,w.time);}},
            [](const Where& w){sail(w.time);Posing& q=posing();const Place& p=place();auto fresh=std::make_shared<Crowd>();fresh->clock=w.time;
#ifdef CIV_GLOW
                for(size_t i=0;i<q.made.size();++i)if(q.made[i]&&dynamic_cast<const glow::Bright*>(q.made[i].get())){const int k=p.shopList.near(p.wishes[i].at);if(k>=0&&!dynamic_cast<const civ::glow::Own*>(q.made[i].get())&&!shops::isOpen(p.shopList.all[size_t(k)],q.hour))q.made[i]=std::make_shared<shops::Dark>(std::move(q.made[i]));}      // a sign goes out with its shop
#endif
                {for(size_t i=0;i<p.warePlan.of.size();++i){const shops::Front& f=p.shopList.all[i];const wares::Ware w=p.warePlan.of[i];if(!w.kind||!shops::isOpen(f,q.hour))continue;      // put away when the shop shuts
                    const P in=f.gw*(1/std::sqrt(f.gw.dot(f.gw))),along=f.gu*(1/std::sqrt(f.gu.dot(f.gu)));fresh->add({wares::form(w),f.gate-in*.34-P{0,.25,0},-along.x,along.z});}}
                {static int said=0;const bool say=said<3;said+=say;int up=0;for(const shops::Front& f:p.shopList.all){auto s=shops::stands(f,q.hour);up+=shops::isOpen(f,q.hour);if(s.form)fresh->add({std::move(s.form),s.at,s.c,s.s});}if(say&&!p.shopList.all.empty())std::fprintf(stderr,"PERI_CIV: %d of %zu shops open at %.2f h\n",up,p.shopList.all.size(),q.hour);if(const size_t n=say?p.shopList.upper.size():0){size_t on=0;for(size_t i=0;i<n;++i)on+=p.shopList.upperOn(int(i),q.hour);std::fprintf(stderr,"PERI_CIV: %zu of %zu real upper rooms lit\n",on,n);}}
                for(size_t i=0;i<q.made.size();++i)if(q.made[i])fresh->add({std::move(q.made[i]),p.wishes[i].at,std::cos(p.wishes[i].spin),std::sin(p.wishes[i].spin)});fresh->close();
                q.kept=std::move(fresh);q.burning[0]=q.burning[1]=nullptr;q.when=w.time;q.madeFor=q.hour;q.exact=civ::life::dayHour();},there});
        const auto kept=[](const Where&){return !meansOn()||storing().done.load(std::memory_order_acquire);};
        peri::civ::ahead::add({"means of materials",0,[kept](const Where& w)->size_t{if(!kept(w)&&civ::meansfile::load(storing(),civ::meansfile::agedOf<wall::Means>(0),PERI_CIV_MEANS_SOURCE))storing().done.store(true,std::memory_order_release);return kept(w)?0:size_t(Stored::walls+Stored::ways+Stored::metals);},
            [](const Where&,size_t n){Stored& s=storing();int i=int(n);if(i<Stored::walls){s.onWall.make(i,weather);return;}i-=Stored::walls;if(i<Stored::ways)s.onWay.make(i,weather);else s.onMetal.make(i-Stored::ways,weather);},
            [](const Where&){if(!storing().done.load(std::memory_order_acquire))civ::meansfile::save(storing(),civ::meansfile::agedOf<wall::Means>(0),PERI_CIV_MEANS_SOURCE);storing().done.store(true,std::memory_order_release);},kept});
        const auto view=[](const Where& w){return static_cast<const View*>(w.view);};const auto wanted=[view](const Where& w){return view(w)&&view(w)->kept&&number("PERI_CIV_STORE",0);};
        peri::civ::ahead::add({"stored sky",1,[=](const Where& w)->size_t{return wanted(w)&&!view(w)->kept->store;},[=](const Where& w,size_t){bake(*view(w));},{},[=](const Where& w){return !wanted(w)||view(w)->kept->store;}});
    });
}
static void ahead(const peri::civ::ahead::Where& w,int threads=6){std::string why;if(!peri::civ::ahead::complete(w,threads,why))stop("not ready for this picture: "+why);}
// How far away the place is still drawn, metres: PERI_CIV_REACH, usual 60 km. And how far a ray is followed inside our own part.
static double reach(){static const double r=[]{const char* q=std::getenv("PERI_CIV_REACH");return q?std::atof(q):60000.;}();return r;}
static double longest(){return std::max(1e6,2*reach());}
bool middle(double (&o)[3]){const P q=place().origin;if(!plain())(void)rooms();o[0]=q.x;o[1]=q.y;o[2]=q.z;return true;}
std::shared_ptr<const View> prepare(const Camera& c,const float a[3],const float b[3],float ra,float rb){
    const Place& p=place();const P e=P{c.nearEye[0],c.nearEye[1],c.nearEye[2]}*1e6-p.origin;
    if(e.size()*c.tanHalf/.55>reach())return {};                         // as far as it looks, not metres alone: binoculars bring things nearer
    if(number("PERI_CIV_CHECK",0)){                                     // is something of ours right in front of the lens?
        static std::mutex one;static P last{1e30,0,0};static double then=-1;std::lock_guard<std::mutex> hold(one);const P at=p.inside(e);
        if((at-last).size()>1e-6||then!=c.preciseTime()){last=at;then=c.preciseTime();const auto high=[&](const float* q){return std::asin(std::clamp(p.inside(P{q[0],q[1],q[2]}).unit().y,-1.,1.))*180/M_PI;};const P f{c.forward.x,c.forward.y,c.forward.z},r{c.right.x,c.right.y,c.right.z},u{c.up.x,c.up.y,c.up.z};Found best;best.t=longest();
            for(int j=-6;j<=6;++j)for(int i=-10;i<=10;++i){Found h;h.t=best.t;const P d=p.inside((f+r*(c.tanHalf*c.w/c.h*i/10.)+u*(c.tanHalf*j/6.)).unit());if(p.trace(at,d,1e-4,h)&&h.t<best.t)best=h;}
            std::fprintf(stderr,"PERI_CIV: engine time %.0f, local time %.1f h, main sun %.1f and second sun %.1f degrees high, nearest thing in view %.2f m away, material %d%s\n",then,hourOf(p,a,b),high(a),high(b),best.t,best.mat,best.t<1.5?"  <-- TOO CLOSE TO THE LENS":"");}
    }
    static std::FILE* const probe=[]{const char* n=std::getenv("PERI_CIV_PROBE");return n?std::fopen(n,"a"):nullptr;}();
    const auto sun=[&](const float* q){return p.inside(P{q[0],q[1],q[2]}).unit();};
    // Made ahead, once per picture: prepare() runs for every strip. For stills the other strips wait here, before their first ray.
    aheadParts();
#ifdef CIV_GLOW
    static std::shared_ptr<const glow::Airy> shine;static double wide_=0;std::shared_ptr<const glow::Airy> seenAir;
#endif
    static std::mutex gate;std::shared_ptr<const Crowd> forms;peri::civ::ahead::Where where{{c.nearEye[0]*1e6,c.nearEye[1]*1e6,c.nearEye[2]*1e6},p.box.hi.x-p.box.lo.x,c.preciseTime(),2.*c.tanHalf/c.h};
    const dusk::Share share_=openShare(p.origin);
    const bool makes_=false;      // civ-nextmoment.hpp asks for the things of a moment only
    // Has another strip of this very picture been here already? Then all of it is known, and nobody waits for the making of another moment.
    struct Ready {double time,hour,pixel,share[2];P eye,sun[2];std::shared_ptr<const Crowd> forms;std::shared_ptr<const void> air;};static std::mutex shortly;static std::vector<Ready> ready;const P eye_=p.inside(e),suns_[2]={sun(a),sun(b)};const double hour_=hourOf(p,a,b),lights_[2]={share_.a,share_.b};std::shared_ptr<const void> air_;
    const auto same=[](P x,P y){return x.x==y.x&&x.y==y.y&&x.z==y.z;};
    if(!boatsSail()){std::lock_guard<std::mutex> hold(shortly);for(const Ready& r:ready)if(r.time==where.time&&r.hour==hour_&&r.pixel==where.pixel&&r.share[0]==lights_[0]&&r.share[1]==lights_[1]&&same(r.eye,eye_)&&same(r.sun[0],suns_[0])&&same(r.sun[1],suns_[1])){forms=r.forms;air_=r.air;break;}}
#ifdef CIV_GLOW
    if(forms)seenAir=std::static_pointer_cast<const glow::Airy>(air_);
#endif
    if(forms&&!makes_){{std::lock_guard<std::mutex> hold(gate);{const double up_[3]={p.up.x,p.up.y,p.up.z},s_[3]={a[0],a[1],a[2]};civ::life::dayHour()=peri::civ::localHour(up_,s_);}}dusk::shared().set(dusk::now(suns_[0].y,suns_[1].y,share_));}      // as every order does
    if(forms&&makes_)return std::shared_ptr<const View>(std::shared_ptr<const View>(),reinterpret_cast<const View*>(&gate));
    if(!forms){std::lock_guard<std::mutex> hold(gate);posingFor(where.time,hour_);Posing& q=posing();q.sun[0]=suns_[0];q.sun[1]=suns_[1];{const double up_[3]={p.up.x,p.up.y,p.up.z},s_[3]={a[0],a[1],a[2]};civ::life::dayHour()=peri::civ::localHour(up_,s_);}q.share=share_;if(!makes_)dusk::shared().set(dusk::now(q.sun[0].y,q.sun[1].y,share_));if(dusk::wanted()&&!makes_)my::rising=[](double rank){return dusk::rise(rank,dusk::shared().get());};q.hour=hourOf(p,a,b);ahead(where,makes_?2:6);forms=burning(q);if(makes_)return std::shared_ptr<const View>(std::shared_ptr<const View>(),reinterpret_cast<const View*>(&gate));      // made; nothing to draw with

#ifdef CIV_CARTS
        if(carts::gives()&&carts::fleet())forms=giving(forms,p.inside(e),where.time);
#endif
#ifdef CIV_GLOW
        // One to two ms for a street, once per eye and moment, before the first ray; strips of the same picture share it.
        static std::shared_ptr<const Crowd> of;static P from{1e30,0,0};const P eye=p.inside(e);if(of!=forms||(from-eye).size()>1e-9||wide_!=where.pixel){auto list=std::make_shared<glow::Airy>();for(int i:forms->airy){const Posed& a=forms->all[size_t(i)];list->add(a.form.get(),a.at,std::atan2(a.s,a.c));}list->set(eye,where.pixel);shine=std::move(list);of=forms;from=eye;wide_=where.pixel;}
        seenAir=shine;
#endif

#ifdef CIV_GLOW
        air_=seenAir;
#endif
        if(!boatsSail()){std::lock_guard<std::mutex> also(shortly);if(ready.size()>=8)ready.erase(ready.begin());ready.push_back({where.time,hour_,where.pixel,{lights_[0],lights_[1]},eye_,{suns_[0],suns_[1]},forms,air_});}
    }
    // Local solar time from the main sun's place on its daily circle: 12 when it stands highest, before that it is in the east.
    const double hour=hourOf(p,a,b);
    std::shared_ptr<Kept> sky;
    if(number("PERI_CIV_EVEN",1)&&number("PERI_CIV_TURN",1)&&number("PERI_CIV_OPEN",6)>0){      // one store per picture, shared by its strips
        const P m=sun(a),q=sun(b);std::vector<double> id{e.x,e.y,e.z,double(c.forward.x),double(c.forward.y),double(c.forward.z),double(c.right.x),double(c.right.y),double(c.right.z),double(c.tanHalf),double(c.w),double(c.h),c.preciseTime(),m.x,m.y,m.z,q.x,q.y,q.z};
        static std::mutex door;static std::vector<std::shared_ptr<Kept>> held;std::lock_guard<std::mutex> hold(door);if(!number("PERI_CIV_FRESH",0))for(const auto& q:held)if(q->key==id)sky=q;      // several cameras may be drawn at once: the last four pictures keep their store
        if(!sky){sky=std::make_shared<Kept>(id,c.w,c.h);static const size_t most=size_t(std::clamp(number("PERI_CIV_HELD",4),1,4));while(held.size()>=most)held.erase(held.begin());held.push_back(sky);}}
    auto made=std::make_shared<View>(View{p,p.inside(e),{sun(a),sun(b)},{ra,rb},std::clamp(number("PERI_CIV_OPEN",6),0,64),std::clamp(number("PERI_CIV_SUN",4),1,64),(p.box.hi-p.box.lo).size(),probe,std::move(forms),hour,number("PERI_CIV_MORE",0),number("PERI_CIV_TURN",1)!=0,
        p.inside(P{c.forward.x,c.forward.y,c.forward.z}),p.inside(P{c.right.x,c.right.y,c.right.z}),p.inside(P{c.up.x,c.up.y,c.up.z}),c.h*.5/c.tanHalf,c.w,c.h,std::move(sky)});if(!civ::Fleet::on())made->still=civ::still::open<EyeKept>({stored()?1.:0.,e.x,e.y,e.z,double(c.forward.x),double(c.forward.y),double(c.forward.z),double(c.right.x),double(c.right.y),double(c.right.z),double(c.up.x),double(c.up.y),double(c.up.z),double(c.tanHalf)},c.w,c.h,c.preciseTime());made->share=share_;made->lampsNow=dusk::now(made->sun[0].y,made->sun[1].y,share_);
    if(Rooms::shopGoods()){const double up_[3]={p.up.x,p.up.y,p.up.z},s_[3]={a[0],a[1],a[2]};made->real=hourOf(p,a,b);static std::atomic<int> said{-1};const int now_=int(made->real*4);if(said.exchange(now_)!=now_)std::fprintf(stderr,"SHOPGOODS local time %.2f h, towns count %.1f h\n",made->real,hour);}
    if(sunlist::Picture<Crowd>::wanted())made->list=sunlist::carved(std::make_shared<sunlist::Picture<Crowd>>(p.kit.lib.f,p.root,made->forms,made->sun,made->radius,made->eye,1/made->scale,made->reach),p.hollows);
#ifdef CIV_GLOW
    made->shine=std::move(seenAir);
#endif
    if(number("PERI_CIV_TEST",0))made->test=int((c.preciseTime()-std::floor(c.preciseTime()))*64+.5);      // 64ths of the engine's time choose the test: several in one run
    if(static const int ask_=number("PERI_CIV_SUNGIVES",0);ask_&&civSunGives){const P o_=p.origin,size_=p.box.hi-p.box.lo;const double R=o_.size(),half=.5*std::hypot(size_.x,size_.z)+std::hypot(.5*(p.box.hi.x+p.box.lo.x),.5*(p.box.hi.z+p.box.lo.z))+500,up_[3]={o_.x/R,o_.y/R,o_.z/R};made->gives=civSunGives(c.nearBody,up_,p.zero+std::max(0.,p.box.hi.y)+300+half*half/(2*R),half/R);
        if(static const bool say_=number("PERI_CIV_SUNGIVESSAY",0)!=0;say_)std::fprintf(stderr,"SUNGIVES %.0f: suns %.2f %.2f degrees, gives %d\n",c.preciseTime(),std::asin(made->sun[0].y)*57.2957795,std::asin(made->sun[1].y)*57.2957795,made->gives);}
    if(made->kept&&number("PERI_CIV_STORE",0)){where.view=made.get();std::call_once(made->kept->baked,[&]{std::lock_guard<std::mutex> hold(gate);posingFor(where.time,hour_);Posing& q=posing();q.sun[0]=suns_[0];q.sun[1]=suns_[1];q.hour=hour_;ahead(where);});}      // only the stored sky is left to make here. Without the lock a picture of another moment could make the shared forms anew at the same time: a crash
    return made;
}
// Metres from the end of a lamp's own body to the outside of its hood; 0: no hood. The beams are those given in lampsOf, one group of slim heads has .21 m on its size.
static double hoodOut(const LampSpot& l){return l.edge==-.30f?1.2*l.size+.02:l.edge==-.25f?.4*std::max(0.,l.size-.21)+.02:l.edge==.574f?3.35*l.size+.02:0;}
static bool blocked(const View& v,P o,P d,double far){
    Found h;h.t=far;if(v.at.trace(o,d,1e-3,h,true))return true;
    return v.forms->walk(o,d,1e-3,far,[&](const Posed& q){const P a=q.into(o-q.at),b=q.into(d);return q.near(a,b,1e-3,far)&&q.form->blocks(a,b,1e-3,far,0);});
}
// Free share of a sun's disc. Fixed points on the disc: nothing flickers, the half shadow has as many steps as rays.
static double thinned(const View& v,P o,P d){                       // share of light that thin layers let through, along the sun's middle
    double f=1;v.forms->walk(o,d,1e-3,v.reach,[&](const Posed& q){const P a=q.into(o-q.at),b=q.into(d);if(q.near(a,b,1e-3,v.reach))f*=q.form->open(a,b,1e-3,v.reach);return f<=0;});return f;
}
static float discOf(const View& v,int k,P from,int rays);
static float discHere(const View& v,int k,P from,int rays);
static float disc(const View& v,int k,P from,int rays){return v.gone(k)?0.f:discHere(v,k,from,rays);}
// ROOMSUN: free share of a sun over a window's height, at eight fixed places; kept per window and moment, a pure function of both.
static double paneSun(const View& v,int k,P mid,P rise,P out){
    if(v.gone(k)||v.sun[k].dot(out)<=.01)return 0;
    const auto near_=[](double a){return std::round(a*1024)/1024;};mid={near_(mid.x),near_(mid.y),near_(mid.z)};
    struct Kept_ {std::array<double,8> key;double open=-1;};static thread_local std::array<Kept_,256> all;
    const std::array<double,8> key{mid.x,mid.y,mid.z,v.sun[k].x,v.sun[k].y,v.sun[k].z,v.forms?v.forms->clock:-1,double(k)+4*double(reinterpret_cast<uintptr_t>(&v.at))};
    Kept_& q=all[size_t(std::abs(std::llround(mid.x*1024)*73856093ll^std::llround(mid.y*1024)*19349663ll^std::llround(mid.z*1024)*83492791ll^k))%all.size()];
    if(q.open>=0&&q.key==key)return q.open;
    double sum=0;for(int j=0;j<8;++j)sum+=disc(v,k,mid+rise*((j+.5)/4-1)+out*.01,4);q.key=key;q.open=sum/8;return q.open;
}
static float discLand(const View& v,int k,P from,int rays){static const bool too=number("PERI_CIV_SUNGIVES",0)>1;return too?disc(v,k,from,rays):discHere(v,k,from,rays);}
static float discHere(const View& v,int k,P from,int rays){
    bool veiled=true;
    const float free=v.list&&v.list->can(rays)?v.list->free(k,from,rays,veiled,[&](P d){return blocked(v,from,d,v.reach);}):discOf(v,k,from,rays);return free>0&&veiled&&!v.forms->empty()?free*float(thinned(v,from,v.sun[k])):free;}
static float discOf(const View& v,int k,P from,int rays){
    const P s=v.sun[k];if(rays<2)return blocked(v,from,s,v.reach)?0.f:1.f;
    const P a=(std::abs(s.y)<.9?P{0,1,0}:P{1,0,0}).cross(s).unit(),b=s.cross(a);int seen=0;
    for(int i=0;i<rays;++i){const double r=v.radius[k]*std::sqrt((i+.5)/rays),q=2.399963*i;seen+=!blocked(v,from,(s+a*(r*std::cos(q))+b*(r*std::sin(q))).unit(),v.reach);}
    return float(seen)/rays;
}
// Curved stone: a rounded edge belongs to the flat side it rounds, a drum or an arch's underside has no direction of its own.
void layOn(const Found& h,wall::Cause& q){
    static const bool on=number("PERI_CIV_LIE",0)!=0;if(!on||!h.what)return;const Solid& s=*h.what;const P n=h.ln.unit(),at=h.local-s.c,ax[3]={s.u,s.v,s.w};const double half[3]={s.h.x,s.h.y,s.h.z};
    if(s.kind==Loft)return;                                          // flat and battered: its own normal is right
    int best=0;for(int i=1;i<3;++i)if(std::abs(n.dot(ax[i]))>std::abs(n.dot(ax[best])))best=i;const double c=n.dot(ax[best]);
    const bool sides=s.kind==Box||s.kind==Groin||(s.kind==Arch&&!(s.s[6]>0)),ends=best==1?s.kind==Cylinder||s.kind==Curve||s.kind==Flare||s.kind==Shell:best==2&&s.kind==Arch;
    if(s.kind==Box||((sides||ends)&&std::abs(c)>.7&&std::abs(at.dot(ax[best]))>half[best]-.03)){if(std::abs(c)>1-1e-9)return;q.lies=1;q.face=ax[best]*(c<0?-1.:1.);return;}
    q.lies=2;
}
// roofs get their whole colour from the one building colour (tone-kit.hpp)
static bool roofLook(const View& v,Surface& o,const Found& f,const wall::Cause& q,P at,double px){
    if(building::here().on&&f.what&&(f.mat==Pave||f.mat==Earth)&&f.what->kind==Box&&f.ln.y>.9){const Solid& b=*f.what;const P l=f.local-b.c;if(building::courtyard(o.colour,o.rough,f.mat,homeOf(f),P{l.dot(b.u),l.dot(b.v),l.dot(b.w)},b.h,b.s[7],px,q.damp>=0?q.damp:q.shade))return true;}
    if(!building::here().on||!f.what||f.n.y*(f.n.y<0?-1:1)<.12)return false;const P n=f.n.unit();return building::roofed(o.colour,o.rough,o.metal,f.mat,homeOf(f),f.key,at,n.y<0?n*-1.:n,px,[&]{return v.at.over(at,homeOf(f));},f.what->h,q.damp>=0?q.damp:q.shade,[&]{return v.at.district(at,165.,881u,homeOf(f));});}
// One ray: true if it leaves our city, else the light of the wall it meets, added to `sky` and `suns`.
static bool look(const View& v,double j1,double j2,P o_,P way,double far,double px_,int q,P& sky,P (&suns)[2],double* first=nullptr,P* land=nullptr,int spread=1,int most_=3,civ::still::Follow* way_=nullptr){
    // Up to three walls one after the other: a room behind an opening gets its light from its own floor and walls.
    P on=o_,to=way,left{1,1,1};
    for(int turn=0;turn<most_;++turn){
        Found w;w.t=turn?40:far;FormHit g;bool wall;const civ::still::Wall* had_=nullptr;
        if(way_&&way_->at){wall=turn<way_->count;if(wall){had_=way_->at+turn;w.t=had_->t;w.n={had_->n[0],had_->n[1],had_->n[2]};}}else wall=v.at.trace(on,to,1e-3,w,false,true);
        const bool body=!v.forms->empty()&&meet(v,on,to,1e-3,wall?w.t:turn?40:far,px_,g);
        if(!wall&&!body){if(!turn)return true;P& to_=land&&to.y<0?*land:sky;to_=to_+left;return false;}
        if(way_&&body){way_->at=nullptr;way_->lost=true;had_=nullptr;}
        if(!turn&&first)*first=body?g.t:w.t;
        P m=body?g.flat:w.n;if(m.dot(to)>0)m=m*-1.;Surface o;Drape veil_;bool thin_=false;const double run=body?g.t:w.t,wide=std::max(px_,.002)*(px_>.1||turn?1:run);
        if(body)o.colour=g.colour;else if(had_)o.colour={had_->colour[0],had_->colour[1],had_->colour[2]};else if(plain())o=grey(m);else if((thin_=drape(w,wide,veil_)))o=veil_.r.s;else{wall::Cause of;of.house=homeOf(w);v.at.aging(of,on+to*run,m);double wide_=wide;if(const Stored* s=stored()){of.stored(&s->onWall,v.at.above(on+to*run));if(px_>.1||turn)wide_=std::max(wide,wall::Means::to);}layOn(w,of);o=wall::surface(w.mat,w.local,w.ln.unit(),wide_,w.key,weather,of);if(!roofLook(v,o,w,of,on+to*run,wide_))o.colour=building::dressed(o.colour,w.mat,of.house,w.key,false,[&]{return v.at.district(on+to*run,78.,877u,of.house);});}
        if(way_&&way_->put&&!way_->lost){if(thin_)way_->lost=true;else way_->put[way_->made++]={w.t,{w.n.x,w.n.y,w.n.z},{o.colour.x,o.colour.y,o.colour.z}};}
        const P spot=on+to*run+m*.01,was=left;left={left.x*o.colour.x,left.y*o.colour.y,left.z*o.colour.z};
        for(int k=0;k<2;++k){if(v.gone(k))continue;const double z=m.dot(v.sun[k]);if(z>0&&!blocked(v,spot,v.sun[k],v.reach))suns[k]=suns[k]+left*z;
            if(thin_&&z<0&&!blocked(v,spot-m*(.02+veil_.thick),v.sun[k],v.reach)){const P c=veil_.r.through;suns[k]=suns[k]+P{was.x*c.x,was.y*c.y,was.z*c.z}*-z;}}
if(spread>1){      // a pane shows this wall sharply: its light from around is the mean over fixed directions, the same for every pixel (one direction per pixel drew a grid of 4 x 4)
            const P a_=(std::abs(m.y)<.9?P{0,1,0}:P{1,0,0}).cross(m).unit(),b_=m.cross(a_);const double part=1./spread;
            for(int s=0;s<spread;++s){const double r_=(s+.5)/spread,f_=2.399963*s,e_=std::sqrt(r_);P in{0,0,0},lit_[2]{{0,0,0},{0,0,0}};const P go=m*std::sqrt(1-r_)+a_*(e_*std::cos(f_))+b_*(e_*std::sin(f_));
                if(look(v,.5,0,spot,go,40,.2,s,in,lit_,nullptr,nullptr,1,most_-1))in=P{1,1,1};
                sky=sky+P{left.x*in.x,left.y*in.y,left.z*in.z}*part;for(int k=0;k<2;++k)suns[k]=suns[k]+P{left.x*lit_[k].x,left.y*lit_[k].y,left.z*lit_[k].z}*part;}
            return false;}
        const P mu=(std::abs(m.y)<.9?P{0,1,0}:P{1,0,0}).cross(m).unit(),mv=m.cross(mu);      // fixed by pixel and ray, never by chance: a still picture stays still
        const double r1=std::fmod(.5+.7548776662*(q+1)+.31*turn+j1,1.),r2=6.2831853*std::fmod(.5+.5698402910*(q+1)+.47*turn+j2,1.),e=std::sqrt(r1);
        on=spot;to=m*std::sqrt(1-r1)+mu*(e*std::cos(r2))+mv*(e*std::sin(r2));
    }
    return false;
}
// Own light and lamp light that one mirrored ray meets: signs, lamps, lit windows, walls and people under lamps, and holograms on the way. before: metres from the eye to the mirror; spread: opening of the ray by the mirror's roughness.
// What the lamps give a white surface at on, facing m (put-panelamp.py): beam, distance, and the three nearest are asked for what stands between.
static P lampsOn(const View& v,P on,P m){
    P all{0,0,0};int asked=0;const auto soft_=[](double x){x=std::clamp(x,0.,1.);return x*x*(3-2*x);};
    for(int n:v.forms->nearest(on,true)){const LampSpot l=dusk::lit(v.forms->light[size_t(n)]);const P e=P{l.at[0],l.at[1],l.at[2]}-on;const double rr=e.dot(e),r=std::sqrt(rr),c=e.dot(m)/std::max(r,1e-6);if(c<=0||r>l.reach)continue;
        const double aim_=double(l.aim[0])*l.aim[0]+double(l.aim[1])*l.aim[1]+double(l.aim[2])*l.aim[2],one_=aim_>2.25?1/std::sqrt(aim_):1.,beam=l.edge<=-1?1:soft_((-(e.x*l.aim[0]+e.y*l.aim[1]+e.z*l.aim[2])*one_/r-l.edge)/std::max(1e-3f,l.full-l.edge)),give=c*beam*soft_((l.reach-r)/(l.reach/3))/(rr+l.size*l.size);if(give*std::max({l.power[0],l.power[1],l.power[2]})<.002)continue;
        if(asked<3){++asked;if(r>l.size+.12&&blocked(v,on+m*.01,e*(1/r),std::max(1e-3,r-l.size-.08-hoodOut(l))))continue;}all=all+P{l.power[0],l.power[1],l.power[2]}*give;}
    return all;
}
static P atNight(const View& v,P o,P to,double far,double pixel,double before,double spread,bool bulbs){
    const Forest& f=v.at.kit.lib.f;Found w;w.t=far;FormHit g;const bool wall=f.trace(v.at.root,o,to,1e-3,w,false,1,nullptr,true);const double near_=wall?w.t:far,wide=pixel*(1+before/std::max(.3,near_))+spread;
    const bool body=!v.forms->empty()&&meet(v,o,to,1e-3,near_,wide,g);const double run=body?g.t:near_;P sum{0,0,0};
    if(wall||body){
        const P on=o+to*run;P m=body?g.flat:w.n,colour;if(m.dot(to)>0)m=m*-1.;bool matt=true;
        if(body){colour=g.colour;sum=g.glow;if(!bulbs&&.2126*sum.x+.7152*sum.y+.0722*sum.z>25)sum=P{0,0,0};}      // over 2000 cd/m2: a bulb of a stall or sign, see glossOf
        else if(w.mat==Lamp){if(bulbs&&v.at.shopList.burnsAt(on,v.hour))sum=v.at.tint(on,w.what?std::max({w.what->h.x,w.what->h.y,w.what->h.z}):0)*(bodyUp(v,on)*Place::shining*M_PI/250);matt=false;}
        else if(w.mat==Pane||w.mat==Shopfront||w.mat==Workpane){Found look=w;const Inside room=rooms().look(look,std::max(.01,run*wide),v.hour,v.sun,-1,v.real);if(room.glass){sum=room.glow*(.92*M_PI/250);matt=false;}else colour={.1,.1,.1};}
        else if(plain())colour={.4,.36,.3};
        else{wall::Cause of;of.house=homeOf(w);double px=std::max(.01,run*wide);if(const Stored* s=stored()){of.stored(&s->onWall,v.at.above(on));px=std::max(px,wall::Means::to);}layOn(w,of);Surface so_=wall::surface(w.mat,w.local,w.ln.unit(),px,w.key,weather,of);colour=roofLook(v,so_,w,of,on,px)?so_.colour:building::dressed(so_.colour,w.mat,of.house,w.key,false,[&]{return v.at.district(on,78.,877u,of.house);});}
        if(matt){
            P all{0,0,0};int asked=0;for(int n:v.forms->nearest(on,true)){const LampSpot l=dusk::lit(v.forms->light[size_t(n)]);const P e=P{l.at[0],l.at[1],l.at[2]}-on;const double rr=e.dot(e),r=std::sqrt(rr),c=e.dot(m)/std::max(r,1e-6);if(c<=0||r>l.reach)continue;
                const auto soft_=[](double x){x=std::clamp(x,0.,1.);return x*x*(3-2*x);};const double aim_=double(l.aim[0])*l.aim[0]+double(l.aim[1])*l.aim[1]+double(l.aim[2])*l.aim[2],one_=aim_>2.25?1/std::sqrt(aim_):1.;const double beam=l.edge<=-1?1:soft_((-(e.x*l.aim[0]+e.y*l.aim[1]+e.z*l.aim[2])*one_/r-l.edge)/std::max(1e-3f,l.full-l.edge)),give=c*beam*soft_((l.reach-r)/(l.reach/3))/(rr+l.size*l.size);if(give*std::max({l.power[0],l.power[1],l.power[2]})<.002)continue;
                if(asked<3){++asked;if(r>l.size+.12&&blocked(v,on+m*.01,e*(1/r),std::max(1e-3,r-l.size-.08-hoodOut(l))))continue;}all=all+P{l.power[0],l.power[1],l.power[2]}*give;}
            sum=sum+P{all.x*colour.x,all.y*colour.y,all.z*colour.z};}
    }
#ifdef CIV_GLOW
    if(v.shine)sum=sum+v.shine->along(o,to,run,pixel,before,spread);
#endif
    return sum;
}
// Gloss of the bulbs on a dull mirror: each one's light spread over the lobe of the roughness, its size included, so nothing sparkles from pixel to pixel.
static P glossOf(const View& v,P from,P d,P n,P flat,P f,double rough){
    P sum{0,0,0};const double a0=rough*rough,nv=std::max(.02,-n.dot(d));
    for(int k:v.forms->nearest(from,false)){
        const LampSpot l=dusk::lit(v.forms->light[size_t(k)]);const P e=P{l.at[0],l.at[1],l.at[2]}-from;const double rr=e.dot(e),r=std::sqrt(rr);const P to=e*(1/std::max(r,1e-6));const double nl=n.dot(to);if(nl<=.001||to.dot(flat)<=.001||r>l.reach)continue;
        const auto soft_=[](double x){x=std::clamp(x,0.,1.);return x*x*(3-2*x);};const double aim_=double(l.aim[0])*l.aim[0]+double(l.aim[1])*l.aim[1]+double(l.aim[2])*l.aim[2],one_=aim_>2.25?1/std::sqrt(aim_):1.;const double beam=l.edge<=-1?1:soft_((-(to.x*l.aim[0]+to.y*l.aim[1]+to.z*l.aim[2])*one_-l.edge)/std::max(1e-3f,l.full-l.edge));if(beam<=0)continue;
        const P h=(to-d).unit();const double nh=std::clamp(n.dot(h),0.,1.),a=std::min(1.,a0+.5*l.size/std::max(r,.1)),q=nh*nh*(a*a-1)+1,D=a0*a0/(M_PI*q*q),V=.5/(nl*std::sqrt(nv*nv*(1-a0*a0)+a0*a0)+nv*std::sqrt(nl*nl*(1-a0*a0)+a0*a0)),c=std::pow(1-std::clamp(h.dot(to),0.,1.),5);
        const double give=M_PI*D*V*nl*beam*soft_((l.reach-r)/(l.reach/3))/(rr+l.size*l.size);const P one{give*l.power[0]*(f.x+(1-f.x)*c),give*l.power[1]*(f.y+(1-f.y)*c),give*l.power[2]*(f.z+(1-f.z)*c)};
        if(std::max({one.x,one.y,one.z})<4e-5)continue;if(r>l.size+.12&&blocked(v,from,to,std::max(1e-3,r-l.size-.08-hoodOut(l))))continue;sum=sum+one;}
    return sum;
}
// The mirror as a whole: up to eight rays inside the opening that its roughness gives, the same ones for every pixel, each as wide as its share: calm in motion, no grain.
static P mirroredNight(const View& v,P from,P d,P n,P flat,P colour,double metal,double rough,double pixel,double before){
    const double a=rough*rough;const int rays=rough<.09?1:rough<.22?4:8;const P s=(std::abs(n.y)<.9?P{0,1,0}:P{1,0,0}).cross(n).unit(),u=n.cross(s);P sum{0,0,0};double all=0;
    for(int k=0;k<rays;++k){
        const double q=(k+.5)/rays,t=rays==1?0:a*std::sqrt(q/(1-q*.93)),g=2.399963*k;P h=(n+s*(t*std::cos(g))+u*(t*std::sin(g))).unit();P to=(d-h*(2*h.dot(d))).unit();all+=1;if(to.dot(flat)<.004)to=(to+flat*(.004-to.dot(flat))).unit();
        const double c=std::pow(1-std::clamp(-h.dot(d),0.,1.),5);const P f{.04+(colour.x-.04)*metal,.04+(colour.y-.04)*metal,.04+(colour.z-.04)*metal},F{f.x+(1-f.x)*c,f.y+(1-f.y)*c,f.z+(1-f.z)*c},l=atNight(v,from,to,std::min(v.reach,400.),pixel,before,rays==1?a:1.1*a/std::sqrt(double(rays)),rays==1);
        sum=sum+P{l.x*F.x,l.y*F.y,l.z*F.z};}
    sum=sum*((1-.5*rough)/all);if(rays>1)sum=sum+glossOf(v,from,d,n,flat,P{.04+(colour.x-.04)*metal,.04+(colour.y-.04)*metal,.04+(colour.z-.04)*metal},rough);return sum;
}
static double wetness(){static const double q=std::clamp(number("PERI_CIV_WET",0)*.01,0.,1.);return q;}      // PERI_CIV_WET=0..100: rain on the paving, 0 as before
static void turns(const View& v,int place,double& j1,double& j2){
    // Every pixel of a 4 x 4 block has its own set of directions: with one set for all, each blocker drew a sharp outline per direction.
    if(skySets()==64&&v.turn){int m=0;for(int k=0;k<3;++k){const int a=place>>k&1,b=place>>(3+k)&1;m|=((a^b)<<1|b)<<(4-2*k);}j1=(m+.5)/64;j2=(m*19%64)/64.;return;}      // every 4 x 4 pixels already spread over all heights and all sides
    static const int order[16]={0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5};const int cell=v.turn?order[place]:0;j1=v.turn?(cell+.5)/16:.5;j2=v.turn?(cell*7%16)/16.:0;
}
// Sky and the walls around: rays spread by the cosine. Where one meets a wall, that wall's own sunlight comes back once.
static bool splitShade(){static const bool on=number("PERI_CIV_SHADE",0)>0;return on;}
static int calm(int part){static const int n=std::clamp(int(number("PERI_CIV_CALM",0)),0,64),parts=int(number("PERI_CIV_CALMPARTS",7));return parts&part?n:0;}
static Gathered gather(const View& v,P p,P flat,int place,int fixed=0,const int* cell_=nullptr){
    civ::still::Sheet<civ::still::Walls>* const sheet_=cell_&&!fixed&&v.still&&v.open>0&&v.open<=8&&v.more<=v.open?v.still->walls.get():nullptr;const civ::still::Walls* got_=nullptr;civ::still::Walls now_{};civ::still::Wall met_[24];int met=0;bool note_=false;
    if(sheet_){civ::still::Mix k_;k_(p.x)(p.y)(p.z)(flat.x)(flat.y)(flat.z);now_.ask=k_.k;got_=sheet_->find(cell_[0],cell_[1]);note_=!got_;if(got_&&got_->ask!=now_.ask){if(civ::still::check())++stillWalls.other;got_=nullptr;}if(got_&&civ::still::check())note_=true;if(got_&&civ::still::idly()){int all_=0;for(int q=0;q<8;++q)all_+=got_->n[q];for(int q=0;q<all_;++q)civ::still::read(got_->at[q]);got_=nullptr;}}
    const civ::still::Wall* next_=got_&&!note_?got_->at:nullptr;const bool walk_=next_||(got_&&!note_);static const civ::still::Wall none_{};if(walk_&&!next_)next_=&none_;
    Gathered g;g.p=p;g.flat=flat;g.any=true;double j1,j2;turns(v,place,j1,j2);if(fixed)j1=.5,j2=0;const P from=p+flat*(.004+1e-9*(p-v.eye).size()),side=(std::abs(flat.y)<.9?P{0,1,0}:P{1,0,0}).cross(flat).unit(),over=flat.cross(side);
    for(int n=fixed?fixed:v.open;;n=v.more){
        int free=0,upAll=0,upFree=0,downAll=0,downFree=0;P sky{0,0,0},land{0,0,0},toward{0,0,0},back[2]{{0,0,0},{0,0,0}};
        for(int q=0;q<n;++q){
            const double e2=(q+j1)/n,e=std::sqrt(e2),c=std::sqrt(1-e2),a=2.399963*q+.4+6.2831853*j2;const P way=flat*c+side*(e*std::cos(a))+over*(e*std::sin(a));
            ++(way.y<0?downAll:upAll);
            static const double skyFar=number("PERI_CIV_OPENFAR",40);civ::still::Follow way_;if(walk_){way_.at=next_;way_.count=got_->n[q];next_+=got_->n[q];}else if(note_)way_.put=met_+met;
            const bool open_=look(v,j1,j2,from,way,skyFar,.4,q,sky,back,nullptr,splitShade()?&land:nullptr,1,3,walk_||note_?&way_:nullptr);
            if(note_){if(way_.lost){note_=false;}else{now_.n[q]=(unsigned char)(way_.made);met+=way_.made;}}
            if(!open_)continue;
            ++(way.y<0?downFree:upFree);
#ifdef CIV_HITS_TOWARD
            if(way.y<0){if(!splitShade())sky=sky+P{.15,.2,.13};continue;}                  // what leaves the city downwards meets land, as in sky-2: a guess for its light
#endif
            ++free;toward=toward+way;
        }
        g.up[0]=double(upFree)/n;g.up[1]=double(upAll)/n;g.down[0]=double(downFree)/n;g.down[1]=double(downAll)/n;
        g.seen=double(free)/n;g.toward=toward*(1./n);g.around=sky*(1./n);g.aroundLand=land*(1./n);for(int k=0;k<2;++k)g.back[k]=back[k]*(1./n);
        if(note_){
            if(got_){++stillWalls.read;if(std::memcmp(got_->n,now_.n,8)||(met&&std::memcmp(got_->at,met_,size_t(met)*sizeof(civ::still::Wall))))if(++stillWalls.wrong<9)std::fprintf(stderr,"PERI_CIV_STILL FAULT: sky rays, pixel %d %d, %d walls now\n",cell_[0],cell_[1],met);}
            else{civ::still::Wall* to_=met?v.still->room.get<civ::still::Wall>(size_t(met)):nullptr;bool full_=met&&!to_;if(!full_)if(auto* q_=sheet_->claim(cell_[0],cell_[1],&full_)){if(met)std::memcpy(to_,met_,size_t(met)*sizeof(civ::still::Wall));now_.at=to_;*q_=now_;sheet_->done(cell_[0],cell_[1]);if(civ::still::check())++stillWalls.written;}
                if(full_&&civ::still::check())++stillWalls.full;}}
        if(fixed||n!=v.open||v.more<=v.open||free==n||(splitShade()&&upFree+downFree==n))return g;              // more rays only where something stands in the way
    }
}
// PERI_CIV_STORE=1: the same light from sky-1, for everything that stands still. Made by the first strip; the others wait: for stills, never for flight.
static void bake(const View& v){
    using namespace peri::civ;const auto start=std::chrono::steady_clock::now();View still=v;{auto none=std::make_shared<Crowd>();none->close();still.forms=std::move(none);}
    auto store=std::make_unique<SkyStore>();store->pixel=float(1/v.scale);SkyBake b;b.scene=&still;b.rays=number("PERI_CIV_CELL",64);b.threads=6;
    b.face=[](const void* s,const double* o,const double* d,double far,double& t,double* n){const View& w=*static_cast<const View*>(s);Found h;h.t=far;if(!w.at.trace({o[0],o[1],o[2]},{d[0],d[1],d[2]},1e-6,h))return false;t=h.t;n[0]=h.n.x;n[1]=h.n.y;n[2]=h.n.z;return true;};
    b.look=[](const void* s,int q,double j1,double j2,const double* o,const double* d,double& first,double* sky,double (*sun)[3]){
        P a{0,0,0},c[2]{{0,0,0},{0,0,0}};dusk::shared().set(static_cast<const View*>(s)->lampsNow);const bool out=look(*static_cast<const View*>(s),j1,j2,{o[0],o[1],o[2]},{d[0],d[1],d[2]},40,.4,q,a,c,&first);sky[0]=a.x;sky[1]=a.y;sky[2]=a.z;for(int k=0;k<2;++k){sun[k][0]=c[k].x;sun[k][1]=c[k].y;sun[k][2]=c[k].z;}return out;};
    for(int j=0;j<v.h;++j)for(int i=0;i<v.w;++i){
        const P way=(v.ahead+v.right*((i+.5-v.w*.5)/v.scale)+v.over*((j+.5-v.h*.5)/v.scale)).unit();Found h;h.t=longest();if(!v.at.kit.lib.f.trace(v.at.root,v.eye,way,.02,h))continue;
        const P p=v.eye+way*h.t,n=h.n.dot(way)>0?h.n*-1.:h.n;const float a[3]={float(p.x),float(p.y),float(p.z)},c[3]={float(n.x),float(n.y),float(n.z)};b.want(*store,a,c,float(h.t));
    }
    const double asked=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();b.bake(*store);
    std::fprintf(stderr,"PERI_CIV: stored sky: %zu blocks, %zu cells, %zu of them measured with %d rays, %.2f %% started inside a body, %.1f MB; %.1f s to ask, %.1f s to bake\n",b.result.blocks,b.result.cells,b.result.nodes,b.rays,b.result.inside,store->bytes()/1e6,asked,std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count()-asked);
    v.kept->store=std::move(store);
}
// The pixel's own light, evened out over the 5 x 5 pixels around it, outer ones half: every one of the 16 sets then counts the same.
// PERI_CIV_EVENWIDTH=1: a neighbour's forms are met with the same width of ray as the eye's (scene.cpp: 2*pixel*dot(d,forward)), not with that of the picture's middle.
static bool evenWidth(){static const bool on=number("PERI_CIV_EVENWIDTH",0)>0;return on;}
#ifdef CIV_SKYCOUNT
static const bool skyCountTold=(std::atexit([]{std::fprintf(stderr,"SKYCOUNT: most at one time %.1f MB\n",double(Kept::peak.load())/1e6);}),true);
#endif
static Gathered evened(const View& v,P d,P p,P flat){
    const double z=d.dot(v.ahead);const int place=v.cellOf(d);if(!v.kept||z<=0)return gather(v,p,flat,place);
    Kept& k=*v.kept;const int x=int(std::floor(d.dot(v.right)/z*v.scale+v.w*.5)),y=int(std::floor(d.dot(v.over)/z*v.scale+v.h*.5));if(x<0||y<0||x>=k.w||y>=k.h)return gather(v,p,flat,place);
    const auto made=[&](int i,int j)->const Gathered&{              // from the pixel's middle, so that it does not matter who asks first
        auto& page=k.page(i,j);const int at=(j%Kept::ch)*Kept::cw+i%Kept::cw;
        auto& entry=page.value[at];auto& state=page.state[at];
        unsigned char none=state.load(std::memory_order_acquire);
        if(none==2)return entry;
        if(none==0&&state.compare_exchange_strong(none,1,std::memory_order_acq_rel,std::memory_order_acquire)){
            const P way=(v.ahead+v.right*((i+.5-v.w*.5)/v.scale)+v.over*((j+.5-v.h*.5)/v.scale)).unit();Found h;h.t=longest();FormHit form;bool found=v.at.kit.lib.f.trace(v.at.root,v.eye,way,.02,h);P n=h.n;double t=h.t;
            if(!v.forms->empty()&&meet(v,v.eye,way,.02,found?h.t:longest(),(evenWidth()?way.dot(v.ahead):1.)/v.scale,form)){found=true;n=form.flat;t=form.t;}
            if(found){if(n.dot(way)>0)n=n*-1.;entry=gather(v,v.eye+way*t,n,skySets()==64?(i&7)|(j&7)<<3:(i&3)|(j&3)<<2);}
            state.store(2,std::memory_order_release);
        }else while(state.load(std::memory_order_acquire)!=2)std::this_thread::yield();      // the maker never waits for anybody
        return entry;
    };
    static const bool twice=number("PERI_CIV_SKYTENT",0)==2;
    const auto tiny=[&](int i,int j)->const Kept::Small&{                   // as `made`, in half the room
        auto& page=k.small(i,j);const int at=(j%Kept::ch)*Kept::cw+i%Kept::cw;auto& entry=page.value[at];auto& state=page.state[at];
        unsigned char none=state.load(std::memory_order_acquire);if(none==2)return entry;
        if(none==0&&state.compare_exchange_strong(none,1,std::memory_order_acq_rel,std::memory_order_acquire)){
            Gathered g;
            const P way=(v.ahead+v.right*((i+.5-v.w*.5)/v.scale)+v.over*((j+.5-v.h*.5)/v.scale)).unit();Found h;h.t=longest();FormHit form;bool found;
            civ::still::Sheet<civ::still::Middle>* const mids_=v.still?v.still->middle.get():nullptr;const civ::still::Middle* mid_=mids_?mids_->find(i,j):nullptr;
            if(mid_&&civ::still::idly())civ::still::read(*mid_);if(mid_&&!civ::still::check()&&!civ::still::idly()){found=mid_->t>=0;if(found){h.t=mid_->t;h.n={mid_->n[0],mid_->n[1],mid_->n[2]};}}
            else{found=v.at.kit.lib.f.trace(v.at.root,v.eye,way,.02,h);
                if(mids_&&!(mid_&&civ::still::idly())){const civ::still::Middle m_{found?h.t:-1,{found?h.n.x:0,found?h.n.y:0,found?h.n.z:0}};
                    if(mid_){++stillMiddle.read;if(std::memcmp(&m_,mid_,sizeof m_))if(++stillMiddle.wrong<9)std::fprintf(stderr,"PERI_CIV_STILL FAULT: middle, pixel %d %d, %.17g kept, %.17g now\n",i,j,mid_->t,m_.t);}
                    else{bool full_=false;if(auto* q_=mids_->claim(i,j,&full_)){*q_=m_;mids_->done(i,j);if(civ::still::check())++stillMiddle.written;}else if(full_&&civ::still::check())++stillMiddle.full;}}}
            P n=h.n;double t=h.t;
            if(!v.forms->empty()&&meet(v,v.eye,way,.02,found?h.t:longest(),(evenWidth()?way.dot(v.ahead):1.)/v.scale,form)){found=true;n=form.flat;t=form.t;}
            if(found){if(n.dot(way)>0)n=n*-1.;const int cell_[2]={i,j};g=gather(v,v.eye+way*t,n,skySets()==64?(i&7)|(j&7)<<3:(i&3)|(j&3)<<2,0,cell_);}
            if(g.any){const P o=g.p-v.eye;const double f[26]={o.x,o.y,o.z,g.flat.x,g.flat.y,g.flat.z,g.up[0],g.up[1],g.down[0],g.down[1],g.seen,g.around.x,g.around.y,g.around.z,g.aroundLand.x,g.aroundLand.y,g.aroundLand.z,g.toward.x,g.toward.y,g.toward.z,g.back[0].x,g.back[0].y,g.back[0].z,g.back[1].x,g.back[1].y,g.back[1].z};
                for(int c=0;c<3;++c){entry.p[c]=float(f[c]);entry.flat[c]=float(f[3+c]);}for(int c=0;c<20;++c)entry.v[c]=float(f[6+c]);entry.any=true;}
            state.store(2,std::memory_order_release);
        }else while(state.load(std::memory_order_acquire)!=2)std::this_thread::yield();
        return entry;
    };
    if(twice&&k.lanes){                                                  // first along the row, then down the column
        const int wide=skySets()==64?8:4;const auto same=[](const Kept::Small& g,P p,P flat,double foot){if(!g.any||P{g.flat[0],g.flat[1],g.flat[2]}.dot(flat)<.92)return false;const P off=P{g.p[0],g.p[1],g.p[2]}-p;return std::abs(off.dot(flat))<=.2*off.size()+.05*foot+1e-3;};
        const auto row=[&](int i,int j)->const Kept::Row*{
            const Kept::Small& own=tiny(i,j);if(!own.any)return nullptr;const P ownP{own.p[0],own.p[1],own.p[2]},ownFlat{own.flat[0],own.flat[1],own.flat[2]};auto& page=k.lane(i,j);const int at=(j%Kept::ch)*Kept::cw+i%Kept::cw;auto& entry=page.value[at];auto& state=page.state[at];
            unsigned char none=state.load(std::memory_order_acquire);if(none==2)return &entry;
            if(none==0&&state.compare_exchange_strong(none,1,std::memory_order_acq_rel,std::memory_order_acquire)){
                double q[20]{},all=0;const double foot=ownP.size()/v.scale;
                for(int a=1-wide;a<wide;++a){
                    if(i+a<0||i+a>=k.w)continue;const Kept::Small& g=tiny(i+a,j);if(!same(g,ownP,ownFlat,foot))continue;const double w=double(wide-std::abs(a))/wide;all+=w;
                    for(int c=0;c<20;++c)q[c]+=g.v[c]*w;}
                for(int c=0;c<20;++c)entry.v[c]=float(q[c]);entry.all=float(all);state.store(2,std::memory_order_release);
            }else while(state.load(std::memory_order_acquire)!=2)std::this_thread::yield();      // its maker waits only for makers of single pixels, and those wait for nobody
            return &entry;
        };
        double q[20]{},all=0;const double foot=(p-v.eye).size()/v.scale;
        for(int b=1-wide;b<wide;++b){
            if(y+b<0||y+b>=k.h||!same(tiny(x,y+b),p-v.eye,flat,foot))continue;const Kept::Row* r=row(x,y+b);if(!r)continue;const double w=double(wide-std::abs(b))/wide;all+=r->all*w;for(int c=0;c<20;++c)q[c]+=r->v[c]*w;}
        if(const int n=calm(2);n&&all<(skySets()==64?64.:16.)-1e-9){const Gathered o=gather(v,p,flat,place,n);const double w=(skySets()==64?64.:16.)-all;all=(skySets()==64?64.:16.);const double f[20]={o.up[0],o.up[1],o.down[0],o.down[1],o.seen,o.around.x,o.around.y,o.around.z,o.aroundLand.x,o.aroundLand.y,o.aroundLand.z,o.toward.x,o.toward.y,o.toward.z,o.back[0].x,o.back[0].y,o.back[0].z,o.back[1].x,o.back[1].y,o.back[1].z};for(int c=0;c<20;++c)q[c]+=f[c]*w;}
        if(!(all>0))return gather(v,p,flat,place);
        const double u=1/all;Gathered g;g.p=p;g.flat=flat;g.any=true;for(double& c:q)c*=u;
        g.up[0]=q[0];g.up[1]=q[1];g.down[0]=q[2];g.down[1]=q[3];g.seen=q[4];g.around={q[5],q[6],q[7]};g.aroundLand={q[8],q[9],q[10]};g.toward={q[11],q[12],q[13]};g.back[0]={q[14],q[15],q[16]};g.back[1]={q[17],q[18],q[19]};return g;
    }
    Gathered sum;sum.p=p;sum.flat=flat;sum.any=true;double all=0;const double foot=(p-v.eye).size()/v.scale;
    static const bool tent=number("PERI_CIV_SKYTENT",0)==1;const int wide=skySets()==64?8:4,reach=tent?wide-1:wide/2;for(int j=-reach;j<=reach;++j)for(int i=-reach;i<=reach;++i){
        if(x+i<0||y+j<0||x+i>=k.w||y+j>=k.h)continue;const Gathered& g=made(x+i,y+j);if(!g.any||g.flat.dot(flat)<.92)continue;
        const P off=g.p-p;if(std::abs(off.dot(flat))>.2*off.size()+.05*foot+1e-3)continue;      // another surface, a step or an edge
        const double w=tent?double((wide-std::abs(i))*(wide-std::abs(j)))/(wide*wide):(std::abs(i)==reach?.5:1.)*(std::abs(j)==reach?.5:1.);all+=w;for(int q=0;q<2;++q){sum.up[q]+=g.up[q]*w;sum.down[q]+=g.down[q]*w;}sum.seen+=g.seen*w;sum.around=sum.around+g.around*w;sum.aroundLand=sum.aroundLand+g.aroundLand*w;sum.toward=sum.toward+g.toward*w;for(int q=0;q<2;++q)sum.back[q]=sum.back[q]+g.back[q]*w;
    }
    if(const int n=calm(2);n&&all<(skySets()==64?64.:16.)-1e-9){const Gathered g=gather(v,p,flat,place,n);const double w=(skySets()==64?64.:16.)-all;all=(skySets()==64?64.:16.);for(int q=0;q<2;++q){sum.up[q]+=g.up[q]*w;sum.down[q]+=g.down[q]*w;}sum.seen+=g.seen*w;sum.around=sum.around+g.around*w;sum.aroundLand=sum.aroundLand+g.aroundLand*w;sum.toward=sum.toward+g.toward*w;for(int q=0;q<2;++q)sum.back[q]=sum.back[q]+g.back[q]*w;}
    if(!(all>0))return gather(v,p,flat,place);const double u=1/all;sum.seen*=u;sum.around=sum.around*u;sum.aroundLand=sum.aroundLand*u;sum.toward=sum.toward*u;for(int q=0;q<2;++q)sum.back[q]=sum.back[q]*u;return sum;
}

// PERI_CIV_LAMPBACK: put-lampback.py. Lamplight thrown back by ground and walls, stored at fixed places.
namespace lampback {
static int whole(const char* n,int usual){const char* q=std::getenv(n);return q?std::atoi(q):usual;}
static int mode(){static const int n=whole("PERI_CIV_LAMPBACK",0);return n;}
static int parts(){static const int n=whole("PERI_CIV_LAMPBACK_PART",3);return n;}
static bool twice(){static const bool n=whole("PERI_CIV_LAMPBACK_TWICE",0)>0;return n;}
static bool checking(){static const bool n=whole("PERI_CIV_LAMPBACK_CHECK",0)>0;return n;}      // test: ask stored values again and name those that differ
static double soft(double x){x=std::clamp(x,0.,1.);return x*x*(3-2*x);}
static double part(P q,int i){return i==0?q.x:i==1?q.y:q.z;}
static double& part_(P& q,int i){return i==0?q.x:i==1?q.y:q.z;}
struct Count {std::atomic<long> points{0},lost{0},around{0},second{0},asked{0},buried{0},panes{0},turned{0},nanos{0},peak{0},tries{0},bad{0},walls{0};~Count(){if(mode()&&whole("PERI_CIV_LAMPBACK_LOG",0))std::fprintf(stderr,"LAMPBACK: %ld points, %ld without a spot; spots made: %ld (%ld inside a body), %ld second; %ld lamps asked; %ld panes; %.1f thread s filling; memory turned over %ld times, most %.1f MB\n",points.load(),lost.load(),around.load(),buried.load(),second.load(),asked.load(),panes.load(),1e-9*nanos.load(),turned.load(),peak.load()/1e6);if(checking())std::fprintf(stderr,"LAMPBACK CHECK: %ld panes asked, one in 16 again, %ld differ; %ld spots differ\n",tries.load(),bad.load(),walls.load());}};
static Count& count(){static Count c;return c;}
// The town's lamps that burn in a picture, by cells of 16 m; the same list gives the same number
struct Lamps {std::vector<LampSpot> spot;uint64_t mark=0;std::unordered_map<long long,std::vector<int>> grid;
    static long long cell(int x,int z){return (long long)x*1000003+z;}static double range(const LampSpot& l){return std::min(double(l.reach),std::sqrt(std::max({l.power[0],l.power[1],l.power[2]})/.002));}};
static std::shared_ptr<const Lamps> lampsOf(const View& v){
    static thread_local std::shared_ptr<const Crowd> of;static thread_local std::shared_ptr<const Lamps> mine;static thread_local int when=-1;const int quarter=int(std::floor(v.hour*4));if(of==v.forms&&mine&&when==quarter)return mine;
    const Crowd& c=*v.forms;const size_t n=std::min(c.bulbs,c.light.size());uint64_t h=1469598103934665603ull^uint64_t(quarter)*((parts()&2)?0x9e3779b97f4a7c15ull:0);const unsigned char* b=reinterpret_cast<const unsigned char*>(c.light.data());for(size_t i=0;i+8<=n*sizeof(LampSpot);i+=8){uint64_t q;std::memcpy(&q,b+i,8);h=(h^q)*0x9e3779b97f4a7c15ull;h^=h>>29;}h^=n;
    static std::mutex gate;static std::vector<std::shared_ptr<const Lamps>> known;std::lock_guard<std::mutex> hold(gate);std::shared_ptr<const Lamps> found;for(const auto& k:known)if(k->mark==h)found=k;
    if(!found){auto l=std::make_shared<Lamps>();l->mark=h;l->spot.assign(c.light.begin(),c.light.begin()+std::ptrdiff_t(n));for(size_t i=0;i<n;++i){const LampSpot& q=l->spot[i];const double r=Lamps::range(q);for(int x=int(std::floor((q.at[0]-r)/16));x<=int(std::floor((q.at[0]+r)/16));++x)for(int z=int(std::floor((q.at[2]-r)/16));z<=int(std::floor((q.at[2]+r)/16));++z)l->grid[Lamps::cell(x,z)].push_back(int(i));}
        if(known.size()>=8)known.erase(known.begin());known.push_back(l);found=l;}
    of=v.forms;mine=found;when=quarter;return found;}
// Lamplight on a spot: every lamp that gives more than half a lux, each with its shadow
static P direct(const View& v,const Lamps& L,P on,P m,double wide){      // wide: half the width of the ray that asks
    P all{0,0,0};const auto g=L.grid.find(Lamps::cell(int(std::floor(on.x/16)),int(std::floor(on.z/16))));if(g==L.grid.end())return all;long asked=0;
    for(int n:g->second){const LampSpot& l=L.spot[size_t(n)];const P e=P{l.at[0],l.at[1],l.at[2]}-on;const double rr=e.dot(e),r=std::sqrt(rr),up=e.dot(m);if(up<=0||r>l.reach)continue;const double high=std::sqrt(up*up+wide*wide),far2=rr-up*up+high*high,c=high/std::sqrt(far2);
        const double beam=l.edge<=-1?1:soft((-(e.x*l.aim[0]+e.y*l.aim[1]+e.z*l.aim[2])/r-l.edge)/std::max(1e-3f,l.full-l.edge)),give=c*beam*soft((l.reach-r)/(l.reach/3))/(far2+l.size*l.size);if(give*std::max({l.power[0],l.power[1],l.power[2]})<.002)continue;
        ++asked;if(r>l.size+.12&&blocked(v,on+m*.01,e*(1/r),std::max(1e-3,r-l.size-.08-hoodOut(l))))continue;all=all+P{l.power[0],l.power[1],l.power[2]}*give;}
    count().asked+=asked;return all;}
struct Key {uint64_t lamps;int kind,l,face,u,v,c,n1,n2;bool operator==(const Key& o)const{return !std::memcmp(this,&o,sizeof(Key));}size_t hash()const{uint64_t h=lamps^uint64_t(kind*64+l*8+face);for(int q:{u,v,c,n1,n2})h=(h^uint64_t(uint32_t(q)))*0x9e3779b97f4a7c15ull,h^=h>>29;return size_t(h);}};
static_assert(sizeof(Key)==40);
struct Hash {size_t operator()(const Key& k)const{return k.hash();}};
struct Got {bool there=true;float walls[3]{0,0,0},panes[3]{0,0,0};};
struct Spot:Got {std::once_flag once;};
// Six numbers in twelve bytes: 10 bits and 6 of exponent. Every value goes through here before anybody sees it, so a value just made and one read back are the same bits
static uint16_t small_(float f){if(!(f>0))return 0;int e=0;const float m=std::frexp(f,&e);long q=std::lround(double(m)*2048);if(q>=2048){q=1024;++e;}e+=40;return e<1?uint16_t(0):e>63?uint16_t(0xffff):uint16_t(e<<10|(q-1024));}
static float large_(uint16_t c){static const auto scale=[]{std::array<float,64> a{};for(int e=1;e<64;++e)a[size_t(e)]=float(std::ldexp(1./2048,e-40));return a;}();return c<1024?0.f:float(1024+(c&1023))*scale[c>>10];}
static void settle(Got& g){for(int q=0;q<3;++q){g.walls[q]=large_(small_(g.walls[q]));g.panes[q]=large_(small_(g.panes[q]));}}
// Bounded without quarrel: two halves of flat cells, 32 bytes each. What is used moves to the young half; when that is full the old one goes as a whole. Bits stay the same, a spot made again has the same value
struct Store {
    struct Name {uint64_t a,b;bool operator==(const Name& o)const{return a==o.a&&b==o.b;}};struct NameHash {size_t operator()(const Name& n)const{return size_t(n.a^n.b);}};
    struct Flat {uint64_t a,b;uint16_t v[6];uint16_t used,there;};static_assert(sizeof(Flat)==32);
    static constexpr int shelves=64;static size_t slots(){static const size_t n=std::max<size_t>(16,size_t(std::max(1,whole("PERI_CIV_LAMPBACK_MB",32)))*1000000/shelves/sizeof(Flat)/2);return n;}
    struct Half {Flat* cell=nullptr;size_t n=0;Half()=default;Half(const Half&)=delete;~Half(){std::free(cell);}
        Flat* at(const Name& k){if(!cell){cell=static_cast<Flat*>(std::calloc(slots(),sizeof(Flat)));if(!cell)throw std::bad_alloc();}size_t i=size_t(k.a%slots());while(cell[i].used&&!(cell[i].a==k.a&&cell[i].b==k.b))i=i+1==slots()?0:i+1;return cell+i;}};      // the cell of this name, or the free one where it belongs
    struct Shelf {std::mutex gate;Half half[2];int young=0;std::unordered_map<Name,std::shared_ptr<Spot>,NameHash> making;} shelf[shelves];
    static Store& it(){static Store s;return s;}
    static Name name(const Key& k){uint64_t w[5];std::memcpy(w,&k,40);uint64_t a=0x243f6a8885a308d3ull,b=0x13198a2e03707344ull;for(uint64_t q:w){a=(a^q)*0x9e3779b97f4a7c15ull;a^=a>>32;b=(b+q)*0xc2b2ae3d27d4eb4full;b^=b>>29;b+=a;}return {a,b};}
    static void read(const Flat& f,Got& g){g.there=f.there!=0;for(int q=0;q<3;++q){g.walls[q]=large_(f.v[q]);g.panes[q]=large_(f.v[q+3]);}}
    void keep(Shelf& q,const Name& k,const Got& g){if(q.half[q.young].n*10>=slots()*7){q.young^=1;Half& h=q.half[q.young];if(h.cell)std::memset(static_cast<void*>(h.cell),0,slots()*sizeof(Flat));h.n=0;count().turned++;}
        Flat* f=q.half[q.young].at(k);if(f->used)return;f->a=k.a;f->b=k.b;f->used=1;f->there=g.there;for(int e=0;e<3;++e){f->v[e]=small_(g.walls[e]);f->v[e+3]=small_(g.panes[e]);}++q.half[q.young].n;
        const long now=long((q.half[0].n+q.half[1].n)*sizeof(Flat)*shelves);if(now>count().peak.load())count().peak=now;}
    template<class F> void value(const Key& key,Got& out,F&& fill){const Name k=name(key);Shelf& q=shelf[k.b>>7&(shelves-1)];std::shared_ptr<Spot> s;
        {std::lock_guard<std::mutex> hold(q.gate);const Flat* f=q.half[q.young].at(k);if(f->used){read(*f,out);return;}f=q.half[q.young^1].at(k);if(f->used){read(*f,out);keep(q,k,out);return;}auto& m=q.making[k];if(!m)m=std::make_shared<Spot>();s=m;}
        std::call_once(s->once,[&]{fill(static_cast<Got*>(s.get()));settle(*s);std::lock_guard<std::mutex> hold(q.gate);keep(q,k,*s);q.making.erase(k);});out=*s;}
};
// The cell of a point on its plane: key, middle and normal, all from whole numbers
struct Cell {Key k;P at,n;};
static Cell cellAt(uint64_t lamps,int kind,int l,double h,P p,P n,int face,int U,int V){
    const double step=std::max(.05,h*.1);const int a=face>>1,b=(a+1)%3,c=(a+2)%3;const double na=part(n,a),mid1=(U+.5)*h,mid2=(V+.5)*h,height=part(p,a)-(part(n,b)*(mid1-part(p,b))+part(n,c)*(mid2-part(p,c)))/na;
    Cell r;r.k=Key{lamps,kind,l,face,U,V,int(std::floor(height/step)),int(std::lround(part(n,b)*16)),int(std::lround(part(n,c)*16))};const double x=r.k.n1/16.,y=r.k.n2/16.;part_(r.n,b)=x;part_(r.n,c)=y;part_(r.n,a)=(face&1?1:-1)*std::sqrt(std::max(.01,1-x*x-y*y));r.n=r.n.unit();
    part_(r.at,b)=mid1;part_(r.at,c)=mid2;part_(r.at,a)=(r.k.c+.5)*step;r.at=r.at+r.n*(.9*step);return r;}
static int faceOf(P n){const double x=std::abs(n.x),y=std::abs(n.y),z=std::abs(n.z);const int a=x>y&&x>z?0:y>z?1:2;return a*2+(part(n,a)>0);}
static P across(P n){return (std::abs(n.y)<.9?P{0,1,0}:P{1,0,0}).cross(n).unit();}
struct Sum {P walls{0,0,0},panes{0,0,0};bool there=true;};
static Sum around(const View& v,const Lamps& L,P p,P n,int rays,bool more);
// A lit window as a whole: the mean of what 64 rays spread over the pane and over all directions see behind it, bulbs and all. False: no glass
static bool paneMean(const View& v,const Lamps& L,const Found& w_,P on,P m,P& glow){
    if(!w_.what)return false;const Solid& q_=*w_.what;const P ln=w_.ln.unit(),own[3]={q_.u,q_.v,q_.w},rel=w_.local-q_.c;const double size[3]={q_.h.x,q_.h.y,q_.h.z},nx=std::abs(ln.dot(own[0])),ny=std::abs(ln.dot(own[1])),nz=std::abs(ln.dot(own[2]));const int a=nx>ny&&nx>nz?0:ny>nz?1:2,b=(a+1)%3,c=(a+2)%3;      // the pane's own axes: a house has many panes in one plane
    const auto world=[&](P e){return w_.ax[0]*e.x+w_.ax[1]*e.y+w_.ax[2]*e.z;};const P B=world(own[b]),C=world(own[c]);const double hb=size[b]*.97,hc=size[c]*.97;const bool slant=std::max({nx,ny,nz})<.9999;                    // sloped or round glass: its middle is the body's own, not the spot that was hit
    const int q0=int(std::lround(m.x*64)),q1=int(std::lround(m.y*64)),q2=int(std::lround(m.z*64));const P front=slant?P{q0/64.,q1/64.,q2/64.}.unit():m;const double far=q_.h.x+q_.h.y+q_.h.z+.1;
    P mid=slant?on-world(rel):on-B*rel.dot(own[b])-C*rel.dot(own[c]);const Key k{L.mark,slant?4:3,0,faceOf(front),int(std::lround(mid.x*256)),int(std::lround(mid.y*256)),int(std::lround(mid.z*256)),slant?(q0+64)*256+q1+64:int(std::lround(hb*256)),slant?q2+64:int(std::lround(hc*256))};mid=P{k.u/256.,k.v/256.,k.c/256.};
    const auto work=[&](Got* s){const P side=across(front),over=front.cross(side);P sum{0,0,0};int seen=0;const double wide=.01;
        for(int i=0;i<64;++i){const int j=i*37&63;const double e2=(j+.5)/64,e=std::sqrt(e2),f=2.399963229728653*j;const P out=front*std::sqrt(1-e2)+side*(e*std::cos(f))+over*(e*std::sin(f));const P at=slant?mid:mid+B*(((i%8)*2-7)/8.*hb)+C*(((i/8)*2-7)/8.*hc);const double back=slant?far:.06/std::max(.08,std::sqrt(1-e2));
            Found w;w.t=back*2;if(!v.at.trace(at+out*back,out*-1.,1e-3,w)||(w.mat!=Pane&&w.mat!=Shopfront&&w.mat!=Workpane))continue;Found look=w;const Inside room=rooms().look(look,std::max(.01,wide),v.hour,v.sun,-1,v.real);if(room.glass){sum=sum+room.glow*(.92*M_PI/250);++seen;}}
        s->there=seen>0;if(seen){sum=sum*(1./seen);s->panes[0]=float(sum.x);s->panes[1]=float(sum.y);s->panes[2]=float(sum.z);}count().panes++;};Got held;const Got* s=&held;Store::it().value(k,held,[&](Got* z){work(z);});
    if(checking()&&!(count().tries++&15)){Got t;work(&t);settle(t);if(t.there!=s->there||std::memcmp(t.panes,s->panes,sizeof t.panes))if(count().bad++<12)std::fprintf(stderr,"LAMPBACK CHECK pane at %.4f %.4f %.4f size %.4f %.4f normal %.9f %.9f %.9f owner %u house %u key %u mat %d kind %d: stored %.6f now %.6f\n",mid.x,mid.y,mid.z,hb,hc,m.x,m.y,m.z,unsigned(w_.owner),unsigned(w_.house),unsigned(w_.key),int(w_.mat),int(q_.kind),s->panes[0],t.panes[0]);}
    glow=P{s->panes[0],s->panes[1],s->panes[2]};return s->there;}
static P second(const View& v,const Lamps& L,P on,P m){
    const double h=1;const int face=faceOf(m),a=face>>1;const Cell c=cellAt(L.mark,2,0,h,on,m,face,int(std::floor(part(on,(a+1)%3)/h)),int(std::floor(part(on,(a+2)%3)/h)));Got held;const Got* s=&held;
    Store::it().value(c.k,held,[&](Got* s){const Sum q=around(v,L,c.at,c.n,64,false);const P all=q.there?q.walls*(parts()&1?1.:0.)+q.panes*(parts()&2?1.:0.):P{0,0,0};s->walls[0]=float(all.x);s->walls[1]=float(all.y);s->walls[2]=float(all.z);count().second++;});return {s->walls[0],s->walls[1],s->walls[2]};}
static Sum around(const View& v,const Lamps& L,P p,P n,int rays,bool more){
    const double thin=1/std::sqrt(double(rays));const P side=across(n),over=n.cross(side);Sum all;int inside=0;
    for(int q=0;q<rays;++q){const double e2=(q+.5)/rays,e=std::sqrt(e2),f=2.399963229728653*q;const P to=n*std::sqrt(1-e2)+side*(e*std::cos(f))+over*(e*std::sin(f));Found w;w.t=std::min(v.reach,120.);if(!v.at.trace(p,to,1e-3,w))continue;
        P m=w.n;if(m.dot(to)>0){++inside;m=m*-1.;}const double run=w.t,wide=.1;const P on=p+to*run;P colour;if(w.mat==Lamp)continue;
        if(w.mat==Pane||w.mat==Shopfront||w.mat==Workpane){P g;if(paneMean(v,L,w,on,m,g)){all.panes=all.panes+g;continue;}colour={.1,.1,.1};}
        else if(plain())colour={.4,.36,.3};
        else{wall::Cause of;of.house=homeOf(w);double px=std::max(.01,wide);if(const Stored* s=stored()){of.stored(&s->onWall,v.at.above(on));px=std::max(px,wall::Means::to);}layOn(w,of);Surface so_=wall::surface(w.mat,w.local,w.ln.unit(),px,w.key,weather,of);colour=roofLook(v,so_,w,of,on,px)?so_.colour:building::dressed(so_.colour,w.mat,of.house,w.key,false,[&]{return v.at.district(on,78.,877u,of.house);});}
        P l{0,0,0};if(parts()&1)l=direct(v,L,on+m*.004,m,run*thin);if(more)l=l+second(v,L,on,m);
        all.walls=all.walls+P{l.x*colour.x,l.y*colour.y,l.z*colour.z};}
    all.walls=all.walls*(1./rays);all.panes=all.panes*(1./rays);all.there=inside*4<rays;return all;}
struct Lit {bool there=true;float walls[3]{0,0,0},panes[3]{0,0,0};};
static const int rays=std::clamp(whole("PERI_CIV_LAMPBACK_SPOTRAYS",128),16,4096);
static int coarseFrom(){static const int l=std::clamp(whole("PERI_CIV_LAMPBACK_COARSEFROM",5),2,8);return l;}static int coarse(){static const int n=std::clamp(whole("PERI_CIV_LAMPBACK_COARSE",0),0,16384);return n;}      // put-coarserays.py
static int raysOf(int l){if(coarse()>0&&l>=coarseFrom())return std::max(16,coarse());static const bool far_=whole("PERI_CIV_LAMPBACK_FAR",1)>0;return far_?std::max(std::min(rays,64),rays>>std::max(0,l-3)):rays;}      // key level 2 is .5 m: 256 rays up to 1 m, 128 at 2 m, 64 from 4 m; such cells are 32 pixels wide or more
static Lit spotOf(const View& v,const Lamps& L,const Cell& c){
    struct Memo {Key k{0,-1,0,0,0,0,0,0,0};Lit lit;};static thread_local std::vector<Memo> memo(4096);const size_t h=c.k.hash();Memo& m=memo[h&4095];if(m.k==c.k)return m.lit;
    Got held;const Got* s=&held;Store::it().value(c.k,held,[&](Got* s){const auto t=std::chrono::steady_clock::now();const Sum q=around(v,L,c.at,c.n,raysOf(c.k.l),twice());s->there=q.there;s->walls[0]=float(q.walls.x);s->walls[1]=float(q.walls.y);s->walls[2]=float(q.walls.z);s->panes[0]=float(q.panes.x);s->panes[1]=float(q.panes.y);s->panes[2]=float(q.panes.z);count().around++;if(!q.there)count().buried++;count().nanos+=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-t).count();});
    if(checking()&&!(h>>20&63)){const Sum q=around(v,L,c.at,c.n,raysOf(c.k.l),twice());const float a[6]={large_(small_(float(q.walls.x))),large_(small_(float(q.walls.y))),large_(small_(float(q.walls.z))),large_(small_(float(q.panes.x))),large_(small_(float(q.panes.y))),large_(small_(float(q.panes.z)))};if(q.there!=s->there||std::memcmp(a,s->walls,12)||std::memcmp(a+3,s->panes,12))if(count().walls++<12)std::fprintf(stderr,"LAMPBACK CHECK spot level %d at %.3f %.3f %.3f: there %d %d walls %.6f %.6f panes %.6f %.6f\n",c.k.l,c.at.x,c.at.y,c.at.z,int(s->there),int(q.there),s->walls[0],a[0],s->panes[0],a[3]);}
    m.k=c.k;m.lit.there=s->there;std::memcpy(m.lit.walls,s->walls,sizeof s->walls);std::memcpy(m.lit.panes,s->panes,sizeof s->panes);return m.lit;}
static double level(const View& v,const Lamps& L,int l,P p,P flat,double share,P& sum){      // l may be -1, -2: finer cells where the wide ones find nothing
    const double h=.5*std::ldexp(1.,l);const int face=faceOf(flat),a=face>>1;const double x=part(p,(a+1)%3)/h-.5,y=part(p,(a+2)%3)/h-.5;const int U=int(std::floor(x)),V=int(std::floor(y));const double fx=x-U,fy=y-V;P got{0,0,0};double all=0;
    for(int k=0;k<4;++k){const double g=((k&1)?fx:1-fx)*((k>>1)?fy:1-fy);if(g<1e-4)continue;const Lit q=spotOf(v,L,cellAt(L.mark,1,l+2,h,p,flat,face,U+(k&1),V+(k>>1)));if(!q.there)continue;all+=g;const double a_=parts()&1||twice()?1:0,b_=parts()&2?1:0;got=got+P{q.walls[0]*a_+q.panes[0]*b_,q.walls[1]*a_+q.panes[1]*b_,q.walls[2]*a_+q.panes[2]*b_}*g;}
    if(all<.05)return l>-2?level(v,L,l-1,p,flat,share,sum):0;sum=sum+got*(share/all);return share;}
static const std::shared_ptr<View>& still(const View& v){
    static thread_local std::shared_ptr<const Crowd> of;static thread_local std::shared_ptr<View> kept;static thread_local double at[4]{};const double now[4]={v.eye.x,v.eye.y,v.eye.z,v.hour};
    if(!kept||of!=v.forms||std::memcmp(at,now,sizeof at)){kept=std::make_shared<View>(v);auto none=std::make_shared<Crowd>();none->close();kept->forms=std::move(none);kept->list.reset();kept->still.reset();kept->kept.reset();kept->hour=(std::floor(v.hour*4)+.5)/4;kept->real=-1;of=v.forms;std::memcpy(at,now,sizeof at);}return kept;}
// PERI_CIV_LAMPBACK_PARTS=1: put-lampparts.py. A spot keeps WHICH lamps and lit windows it sees thrown back, and how strongly, instead of the finished light: one stored spot serves every hour, every lamp set and the slow coming on at dusk.
// PERI_CIV_LAMPBACK_FILE=FILE: spots worked out beforehand (PERI_CIV_LAMPBACK_BAKE=FILE writes them, then the program goes on). A spot not in the file is worked out when first seen, by the same steps: same bits.
namespace parts_ {
static bool on(){static const bool b=whole("PERI_CIV_LAMPBACK_PARTS",0)>0;return b;}
using Words=std::vector<uint16_t>;      // [0] there, lamps*2; [1] windows; [2] rays; per lamp 5: number (2), three shares; per window 3: number (2), rays that see it
struct Glass {float mid[3],b[3],c[3],front[3],far;uint32_t slant;};static_assert(sizeof(Glass)==56);
struct Tally {std::atomic<long> size[12]{};std::atomic<long> filed{0},live{0},turned{0},nanos{0};~Tally(){if(on()&&whole("PERI_CIV_LAMPBACK_LOG",0))std::fprintf(stderr,"LAMPPARTS: %ld from the file, %ld made live in %.1f thread s, memory turned over %ld times\n",filed.load(),live.load(),1e-9*nanos.load(),turned.load());}};
static Tally& tally(){static Tally t;return t;}
// Every lamp of the town at its full strength and with an aim of length 1
static const Lamps& every(){static const Lamps all=[]{Lamps l;l.spot=place().lamps;for(size_t i=0;i<l.spot.size();++i){LampSpot& q=l.spot[i];const double a=dusk::length(q);if(a>1e-6)for(float& e:q.aim)e=float(e/a);const double r=Lamps::range(q);for(int x=int(std::floor((q.at[0]-r)/16));x<=int(std::floor((q.at[0]+r)/16));++x)for(int z=int(std::floor((q.at[2]-r)/16));z<=int(std::floor((q.at[2]+r)/16));++z)l.grid[Lamps::cell(x,z)].push_back(int(i));}return l;}();return all;}
static uint64_t sumOf(){const auto& L=place().lamps;uint64_t h=1469598103934665603ull^L.size();for(const LampSpot& l:L)for(int k=0;k<3;++k){uint32_t a,b;std::memcpy(&a,&l.at[k],4);std::memcpy(&b,&l.power[k],4);h=(h^a)*0x9e3779b97f4a7c15ull;h^=h>>29;h=(h^b)*0x9e3779b97f4a7c15ull;h^=h>>29;if(k==2&&l.edge>-1&&l.edge<0){uint32_t c;std::memcpy(&c,&l.edge,4);h=(h^c)*0x9e3779b97f4a7c15ull;h^=h>>29;}}return h;}/* hoodmark */
struct Head {char what[8];uint64_t lamps,spots,words,glass;};
struct File_ {std::vector<Store::Name> name;std::vector<uint32_t> at;std::vector<uint16_t> word;std::vector<Glass> glass;
    const uint16_t* get(const Store::Name& k)const{if(name.empty())return nullptr;size_t a=0,b=name.size();while(b-a>8){const double lo=double(name[a].a),hi=double(name[b-1].a);size_t m=hi>lo?a+size_t(std::clamp((double(k.a)-lo)/(hi-lo),0.,1.)*double(b-a-1)):a+(b-a)/2;m=std::clamp(m,a+(b-a)/8,b-1-(b-a)/8);if(name[m].a<=k.a)a=m;else b=m;if(name[a].a==k.a&&a+1<name.size()&&name[a+1].a!=k.a)break;}while(a>0&&name[a-1].a==k.a)--a;for(;a<name.size()&&name[a].a<=k.a;++a)if(name[a]==k)return word.data()+at[a];return nullptr;}};
static const File_& file(){static const File_ f=[]{File_ f;const char* n=std::getenv("PERI_CIV_LAMPBACK_FILE");if(!n||!*n||(*n=='0'&&!n[1]))return f;std::FILE* q=std::fopen(n,"rb");Head h{};bool good=q&&std::fread(&h,sizeof h,1,q)==1&&!std::memcmp(h.what,"LMPPART1",8)&&h.lamps==sumOf()&&h.spots<1u<<28&&h.words<1ull<<32&&h.glass<1u<<28;
        const auto read=[&](auto& v,size_t m){v.resize(m);good=good&&(!m||std::fread(v.data(),sizeof v[0],m,q)==m);};if(good){read(f.name,h.spots);read(f.at,h.spots);read(f.word,h.words);read(f.glass,h.glass);}if(q)std::fclose(q);if(!good){f=File_{};std::fprintf(stderr,"PERI_CIV FAULT: PERI_CIV_LAMPBACK_FILE %s missing or made for other lamps: this town works its thrown-back light out live\n",n);}else std::fprintf(stderr,"PERI_CIV_LAMPBACK_FILE: %zu spots, %zu windows, %.1f MB\n",f.name.size(),f.glass.size(),(f.name.size()*20.+f.word.size()*2.+f.glass.size()*56.)/1e6);return f;}();return f;}
// Windows seen by spots made live, numbered after those of the file
struct Panes {std::mutex gate;std::unordered_map<Key,uint32_t,Hash> known;std::deque<Glass> more;
    uint32_t number(const Key& k,const Glass& g){std::lock_guard<std::mutex> hold(gate);const auto [i,fresh]=known.try_emplace(k,uint32_t(file().glass.size()+more.size()));if(fresh)more.push_back(g);return i->second;}
    Glass get(uint32_t i){const auto& f=file().glass;if(i<f.size())return f[i];std::lock_guard<std::mutex> hold(gate);return more[i-f.size()];}};
static Panes& panes(){static Panes p;return p;}
static uint32_t glassOf(const Found& w_,P on,P m){
    const Solid& q_=*w_.what;const P ln=w_.ln.unit(),own[3]={q_.u,q_.v,q_.w},rel=w_.local-q_.c;const double size[3]={q_.h.x,q_.h.y,q_.h.z},nx=std::abs(ln.dot(own[0])),ny=std::abs(ln.dot(own[1])),nz=std::abs(ln.dot(own[2]));const int a=nx>ny&&nx>nz?0:ny>nz?1:2,b=(a+1)%3,c=(a+2)%3;
    const auto world=[&](P e){return w_.ax[0]*e.x+w_.ax[1]*e.y+w_.ax[2]*e.z;};const P B=world(own[b]),C=world(own[c]);const double hb=size[b]*.97,hc=size[c]*.97;const bool slant=std::max({nx,ny,nz})<.9999;
    const int q0=int(std::lround(m.x*64)),q1=int(std::lround(m.y*64)),q2=int(std::lround(m.z*64));const P front=slant?P{q0/64.,q1/64.,q2/64.}.unit():m;const double far=q_.h.x+q_.h.y+q_.h.z+.1;
    const P mid=slant?on-world(rel):on-B*rel.dot(own[b])-C*rel.dot(own[c]);const Key k{0,slant?4:3,0,faceOf(front),int(std::lround(mid.x*256)),int(std::lround(mid.y*256)),int(std::lround(mid.z*256)),slant?(q0+64)*256+q1+64:int(std::lround(hb*256)),slant?q2+64:int(std::lround(hc*256))};
    const auto f=[](double x){return float(std::round(x*65536)/65536);};const P B_=B*hb,C_=C*hc;return panes().number(k,Glass{{k.u/256.f,k.v/256.f,k.c/256.f},{f(B_.x),f(B_.y),f(B_.z)},{f(C_.x),f(C_.y),f(C_.z)},{f(front.x),f(front.y),f(front.z)},f(far),uint32_t(slant)});}
// What a window shines at this quarter of an hour; v: the still view
static P shine(const View& v,uint32_t id){
    Key k{};k.lamps=uint64_t(int64_t(std::floor(v.hour*4))+100000);k.kind=9;k.u=int(id);Got held;
    Store::it().value(k,held,[&](Got* s){const Glass g=panes().get(id);const P front=P{g.front[0],g.front[1],g.front[2]}.unit(),mid{g.mid[0],g.mid[1],g.mid[2]},B{g.b[0],g.b[1],g.b[2]},C{g.c[0],g.c[1],g.c[2]},side=across(front),over=front.cross(side);P sum{0,0,0};int seen=0;
        for(int i=0;i<64;++i){const int j=i*37&63;const double e2=(j+.5)/64,e=std::sqrt(e2),f=2.399963229728653*j;const P out=front*std::sqrt(1-e2)+side*(e*std::cos(f))+over*(e*std::sin(f));const P at=g.slant?mid:mid+B*(((i%8)*2-7)/8.)+C*(((i/8)*2-7)/8.);const double back=g.slant?double(g.far):.06/std::max(.08,std::sqrt(1-e2));
            Found w;w.t=back*2;if(!v.at.trace(at+out*back,out*-1.,1e-3,w)||(w.mat!=Pane&&w.mat!=Shopfront&&w.mat!=Workpane))continue;Found look=w;const Inside room=rooms().look(look,.01,v.hour,v.sun,-1,v.real);if(room.glass){sum=sum+room.glow*(.92*M_PI/250);++seen;}}
        s->there=seen>0;if(seen){sum=sum*(1./seen);s->panes[0]=float(sum.x);s->panes[1]=float(sum.y);s->panes[2]=float(sum.z);}count().panes++;});
    return {held.panes[0],held.panes[1],held.panes[2]};}
static Words make(const View& v,P p,P n,int rays){
    const Lamps& L=every();const double thin=1/std::sqrt(double(rays));const P side=across(n),over=n.cross(side);std::vector<std::pair<int,P>> got;std::vector<std::pair<uint32_t,int>> glass;int inside=0;long asked=0;
    for(int q=0;q<rays;++q){const double e2=(q+.5)/rays,e=std::sqrt(e2),f=2.399963229728653*q;const P to=n*std::sqrt(1-e2)+side*(e*std::cos(f))+over*(e*std::sin(f));Found w;w.t=120.;if(!v.at.trace(p,to,1e-3,w))continue;
        P m=w.n;if(m.dot(to)>0){++inside;m=m*-1.;}const P on=p+to*w.t;if(w.mat==Lamp)continue;
        if((w.mat==Pane||w.mat==Shopfront||w.mat==Workpane)&&w.what){const uint32_t id=glassOf(w,on,m);bool old=false;for(auto& g:glass)if(g.first==id){++g.second;old=true;break;}if(!old)glass.push_back({id,1});continue;}
        const P at=on+m*.004;const double wide=w.t*thin;const auto g=L.grid.find(Lamps::cell(int(std::floor(at.x/16)),int(std::floor(at.z/16))));if(g==L.grid.end())continue;P colour{0,0,0};bool known=false;
        for(int i:g->second){const LampSpot& l=L.spot[size_t(i)];const P e=P{l.at[0],l.at[1],l.at[2]}-at;const double up=e.dot(m);if(up<=0)continue;const double rr=e.dot(e);if(rr>double(l.reach)*l.reach)continue;const double r=std::sqrt(rr),high=std::sqrt(up*up+wide*wide),far2=rr-up*up+high*high,c=high/std::sqrt(far2);
            const double beam=l.edge<=-1?1:soft((-(e.x*l.aim[0]+e.y*l.aim[1]+e.z*l.aim[2])/r-l.edge)/std::max(1e-3f,l.full-l.edge)),give=c*beam*soft((l.reach-r)/(l.reach/3))/(far2+l.size*l.size);double worth_=give*std::max({l.power[0],l.power[1],l.power[2]}),more=1;if(worth_<.002)continue;static const double enough=std::clamp(whole("PERI_CIV_LAMPBACK_ENOUGH",0),0,1000)*.001;if(worth_<enough){const double lot=civ::skin::rnd(q+int(n.x*64)*131+int(p.y*32)*7,i,int(p.x*32)*37+int(p.z*32));if(lot*enough>worth_)continue;more=enough/worth_;}
            ++asked;if(r>l.size+.12&&blocked(v,at+m*.01,e*(1/r),std::max(1e-3,r-l.size-.08-hoodOut(l))))continue;
            if(!known){known=true;if(plain())colour={.4,.36,.3};else if(w.mat==Pane||w.mat==Shopfront||w.mat==Workpane)colour={.1,.1,.1};else{wall::Cause of;of.house=homeOf(w);double px=.1;if(const Stored* s=stored()){of.stored(&s->onWall,v.at.above(on));px=std::max(px,wall::Means::to);}layOn(w,of);Surface so_=wall::surface(w.mat,w.local,w.ln.unit(),px,w.key,weather,of);colour=roofLook(v,so_,w,of,on,px)?so_.colour:building::dressed(so_.colour,w.mat,of.house,w.key,false,[&]{return v.at.district(on,78.,877u,of.house);});}}
            bool old=false;for(auto& h:got)if(h.first==i){h.second=h.second+colour*(give*more);old=true;break;}if(!old)got.push_back({i,colour*(give*more)});}}
    count().asked+=asked;const auto worth=[&](const std::pair<int,P>& a){const LampSpot& l=L.spot[size_t(a.first)];return std::max({a.second.x*l.power[0],a.second.y*l.power[1],a.second.z*l.power[2]});};std::sort(got.begin(),got.end(),[&](const auto& a,const auto& b){const double x=worth(a),y=worth(b);return x!=y?x>y:a.first<b.first;});
    if(got.size()>24)got.resize(24);while(!got.empty()&&worth(got.back())<worth(got[0])*.002)got.pop_back();std::sort(glass.begin(),glass.end(),[](const auto& a,const auto& b){return a.second!=b.second?a.second>b.second:a.first<b.first;});
    Words o;o.reserve(3+got.size()*5+glass.size()*3);o.push_back(uint16_t((inside*4<rays?1:0)|got.size()<<1));o.push_back(uint16_t(glass.size()));o.push_back(uint16_t(rays));for(const auto& [i,c]:got){o.push_back(uint16_t(i&65535));o.push_back(uint16_t(i>>16));for(double q:{c.x,c.y,c.z})o.push_back(small_(float(q/rays)));}for(const auto& [i,c]:glass){o.push_back(uint16_t(i&65535));o.push_back(uint16_t(i>>16));o.push_back(uint16_t(c));}return o;}
// Spots made live, bounded: two generations, what is used moves to the young one
struct Live {struct One {std::once_flag once;Words w;std::atomic_flag held=ATOMIC_FLAG_INIT;uint64_t mark=0;Lit lit;};struct Shelf {std::mutex gate;std::unordered_map<Store::Name,std::shared_ptr<One>,Store::NameHash> gen[2];int young=0;} shelf[64];size_t most=6000;
    std::shared_ptr<One> get(const Store::Name& k){Shelf& s=shelf[k.b>>7&63];std::lock_guard<std::mutex> hold(s.gate);auto i=s.gen[s.young].find(k);if(i!=s.gen[s.young].end())return i->second;std::shared_ptr<One> o;auto j=s.gen[s.young^1].find(k);o=j!=s.gen[s.young^1].end()?j->second:std::make_shared<One>();if(s.gen[s.young].size()>=most){s.young^=1;s.gen[s.young].clear();tally().turned++;}s.gen[s.young].emplace(k,o);return o;}};
static Live& live(){static Live l;return l;}
// Every lamp's light in this picture
struct Burn {uint64_t mark=0;std::shared_ptr<const Crowd> of;dusk::Now now;int quarter=0;std::vector<std::array<float,3>> power;};
struct Which {std::unordered_map<std::string,std::vector<uint32_t>> at;
    static std::string key(const LampSpot& l){std::string k(sizeof l.at+sizeof l.edge+sizeof l.power,0);const auto edge=l.edge==0?decltype(l.edge)(0):l.edge;std::memcpy(k.data(),&l.at,sizeof l.at);std::memcpy(k.data()+sizeof l.at,&edge,sizeof edge);std::memcpy(k.data()+sizeof l.at+sizeof edge,&l.power,sizeof l.power);return k;}
    explicit Which(const std::vector<LampSpot>& all){for(size_t i=0;i<all.size();++i)at[key(all[i])].push_back(uint32_t(i));}
    size_t get(const LampSpot& l,size_t from,size_t none)const{const auto q=at.find(key(l));if(q==at.end())return none;const auto i=std::lower_bound(q->second.begin(),q->second.end(),uint32_t(from));return i!=q->second.end()?*i:q->second.front();}};
struct Burns {std::atomic<long> made{0},nanos{0},lamps{0};~Burns(){if(on()&&whole("PERI_CIV_LAMPBACK_LOG",0))std::fprintf(stderr,"LAMPBURN: %ld times, %ld lamps in all, %.3f s with all threads waiting\n",made.load(),lamps.load(),nanos.load()*1e-9);}};
static Burns& burns(){static Burns b;return b;}
static bool logs_(){static const bool on_=whole("PERI_CIV_LAMPBACK_LOG",0)>0;return on_;}
static const std::shared_ptr<const Burn>& burning(const View& v){
    static thread_local std::shared_ptr<const Burn> mine;const int quarter=int(std::floor(v.hour*4));const auto fits=[&](const Burn& b){return b.of==v.forms&&b.quarter==quarter&&b.now.turn==v.lampsNow.turn&&b.now.day==v.lampsNow.day;};if(mine&&fits(*mine))return mine;
    static std::mutex gate;static std::vector<std::shared_ptr<const Burn>> known;static uint64_t next=1;std::lock_guard<std::mutex> hold(gate);for(const auto& k:known)if(fits(*k))return mine=k;
    const auto since_=std::chrono::steady_clock::now();static const bool old_=whole("PERI_CIV_LAMPBACK_BURNOLD",0)>0;auto b=std::make_shared<Burn>();b->mark=next++;b->of=v.forms;b->now=v.lampsNow;b->quarter=quarter;const auto& all=place().lamps;b->power.assign(all.size(),{0,0,0});const Crowd& c=*v.forms;const size_t n=std::min(c.bulbs,c.light.size());size_t at=0;
    for(size_t i=0;i<n;++i){const LampSpot& l=c.light[i];const auto same=[&](size_t k){return !std::memcmp(all[k].at,l.at,sizeof l.at)&&all[k].edge==l.edge&&!std::memcmp(all[k].power,l.power,sizeof l.power);};size_t k=at;if(!old_){static const Which which(place().lamps);k=which.get(l,at,all.size());if(k==all.size())continue;}else{while(k<all.size()&&!same(k))++k;if(k==all.size()){for(k=0;k<at&&!same(k);)++k;if(k==at)continue;}}at=k+1;const LampSpot q=dusk::lit(l);b->power[k]={q.power[0],q.power[1],q.power[2]};}
    burns().made++;burns().lamps+=long(n);burns().nanos+=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-since_).count();
    for(const auto& k:known)if(k->quarter==b->quarter&&k->power==b->power){b->mark=k->mark;break;}
    if(known.size()>=8)known.erase(known.begin());known.push_back(b);return mine=b;}
struct Sums {std::atomic<long> miss{0},kept{0},summed{0};~Sums(){if(on()&&whole("PERI_CIV_LAMPBACK_LOG",0))std::fprintf(stderr,"LAMPSUM: %ld not in the thread's memory, %ld of them kept with the spot, %ld summed\n",miss.load(),kept.load(),summed.load());}};
static Sums& sums(){static Sums s;return s;}
static Lit value(const View& v,const Burn* b,const Cell& c){
    struct Memo {uint64_t mark=0;Key k{0,-1,0,0,0,0,0,0,0};Lit lit;};static thread_local std::vector<Memo> memo(16384);Memo& m=memo[c.k.hash()&16383];if(b&&m.mark==b->mark&&m.k==c.k)return m.lit;if(b&&logs_())sums().miss.fetch_add(1,std::memory_order_relaxed);
    const Store::Name k=Store::name(c.k);const uint16_t* w=file().get(k);std::shared_ptr<Live::One> one;if(!w){one=live().get(k);std::call_once(one->once,[&]{const auto t=std::chrono::steady_clock::now();one->w=make(v,c.at,c.n,raysOf(c.k.l));tally().live++;tally().size[std::clamp(c.k.l,0,11)]++;tally().nanos+=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-t).count();});w=one->w.data();}else if(logs_())tally().filed.fetch_add(1,std::memory_order_relaxed);
    if(b&&one&&!one->held.test_and_set(std::memory_order_acquire)){const bool same=one->mark==b->mark;Lit k_;if(same)k_=one->lit;one->held.clear(std::memory_order_release);if(same){if(logs_())sums().kept.fetch_add(1,std::memory_order_relaxed);m.mark=b->mark;m.k=c.k;m.lit=k_;return k_;}}
    Lit o;o.there=w[0]&1;if(!b)return o;if(logs_())sums().summed.fetch_add(1,std::memory_order_relaxed);const int lamps=w[0]>>1,glass=w[1];const float share=1.f/w[2];w+=3;
    if(o.there){double a[3]={0,0,0};for(int i=0;i<lamps;++i,w+=5){const auto& p=b->power[size_t(w[0])|size_t(w[1])<<16];if(p[0]>0||p[1]>0||p[2]>0)for(int q=0;q<3;++q)a[q]+=double(large_(w[2+q]))*p[size_t(q)];}for(int q=0;q<3;++q)o.walls[q]=float(a[q]);
        double g[3]={0,0,0};if(parts()&2)for(int i=0;i<glass;++i,w+=3){const P s=shine(v,uint32_t(w[0])|uint32_t(w[1])<<16);g[0]+=s.x*w[2];g[1]+=s.y*w[2];g[2]+=s.z*w[2];}for(int q=0;q<3;++q)o.panes[q]=float(g[q]*share);}
    if(one&&!one->held.test_and_set(std::memory_order_acquire)){one->mark=b->mark;one->lit=o;one->held.clear(std::memory_order_release);}
    m.mark=b->mark;m.k=c.k;m.lit=o;return o;}
// As cellAt, but parts of a moulding a few centimetres apart and slightly turned share a spot: a thrown back light is soft. STEP: height of a layer in hundredths of the cell, TURN: steps of the direction per unit
static Cell cellOf(int l,double h,P p,P n,int face,int U,int V){
    static const double part_h=std::clamp(whole("PERI_CIV_LAMPBACK_STEP",10),1,100)*.01,turn=std::clamp(whole("PERI_CIV_LAMPBACK_TURN",16),1,16);
    const double step=std::max(.05,h*part_h);const int a=face>>1,b=(a+1)%3,c=(a+2)%3;const int n1=int(std::lround(part(n,b)*turn)),n2=int(std::lround(part(n,c)*turn));P m{0,0,0};const double x=n1/turn,y=n2/turn;part_(m,b)=x;part_(m,c)=y;part_(m,a)=(face&1?1:-1)*std::sqrt(std::max(.01,1-x*x-y*y));m=m.unit();
    const double mid1=(U+.5)*h,mid2=(V+.5)*h,height=part(p,a)-(part(m,b)*(mid1-part(p,b))+part(m,c)*(mid2-part(p,c)))/part(m,a);
    Cell r;r.k=Key{0,5,l,face,U,V,int(std::floor(height/step)),n1,n2};r.n=m;part_(r.at,b)=mid1;part_(r.at,c)=mid2;part_(r.at,a)=(r.k.c+.5)*step;r.at=r.at+r.n*(.5*step+.045);return r;}
static double least(){static const double t=std::clamp(whole("PERI_CIV_LAMPBACK_LEAST",0),0,24)*.01;return t;}
static double level(const View& v,const Burn* b,int l,P p,P flat,double share,P& sum,bool every_=false){
    const double h=.5*std::ldexp(1.,l);const int face=faceOf(flat),a=face>>1;const double x=part(p,(a+1)%3)/h-.5,y=part(p,(a+2)%3)/h-.5;const int U=int(std::floor(x)),V=int(std::floor(y));const double fx=x-U,fy=y-V;P got{0,0,0};double all=0;const double cut=every_?0.:least();double whole_=1;if(cut>0){whole_=0;for(int k=0;k<4;++k)whole_+=std::max(0.,((k&1)?fx:1-fx)*((k>>1)?fy:1-fy)-cut);}
    for(int k=0;k<4;++k){double g=((k&1)?fx:1-fx)*((k>>1)?fy:1-fy);if(cut>0){g=(g-cut)/whole_;if(g<=0)continue;}if(b&&g<1e-4)continue;const Lit q=value(v,b,cellOf(l+2,h,p,flat,face,U+(k&1),V+(k>>1)));if(!q.there)continue;all+=g;const double a_=parts()&1?1:0;got=got+P{q.walls[0]*a_+q.panes[0],q.walls[1]*a_+q.panes[1],q.walls[2]*a_+q.panes[2]}*g;}
    if(all<.05&&cut>0)return level(v,b,l,p,flat,share,sum,true);if(all<.05)return l>-2?level(v,b,l-1,p,flat,share,sum):0;sum=sum+got*(share/all);return share;}
static double pixels(){static const double px=std::clamp(whole("PERI_CIV_LAMPBACK_PIXELS",64),4,256);return px;}
static int low(){static const int l=std::clamp(whole("PERI_CIV_LAMPBACK_LOW",0),0,4);return l;}      // finest cells asked for: 0 = .5 m, 1 = 1 m
// Works out the spots a walker sees from the streets, near every lamp in the open, and writes them
static void bake(const View& v,const char* name){
    const auto since=std::chrono::steady_clock::now();live().most=size_t(1)<<40;const Place& pl=place();const auto& rank=lampRanks();std::vector<P> eye;std::map<std::array<int,3>,int> had;
    for(size_t i=0;i<pl.lamps.size();++i){if(!(rank[i]>=0&&rank[i]<2))continue;const LampSpot& l=pl.lamps[i];for(int k=0;k<9;++k){const double r=k?7:0,a=k*.7853982;const P o{l.at[0]+r*std::cos(a),l.at[1]+0.,l.at[2]+r*std::sin(a)};Found g;g.t=12;if(k){const P to=o-P{l.at[0],l.at[1],l.at[2]};Found w;w.t=r;if(pl.trace(P{l.at[0],l.at[1],l.at[2]}+to*(.4/r),to*(1/r),1e-3,w,true))continue;}if(!pl.trace(o+P{0,-.4,0},P{0,-1,0},1e-3,g))continue;const P e{o.x,o.y-.4-g.t+1.7,o.z};if(had.try_emplace({int(std::floor(e.x/5)),int(std::floor(e.y/4)),int(std::floor(e.z/5))},1).second)eye.push_back(e);}}
    if(const int most=whole("PERI_CIV_LAMPBACK_BAKEEYES",0);most>0&&eye.size()>size_t(most))eye.resize(size_t(most));
    std::atomic<size_t> next{0};std::vector<std::thread> team;const int rays=whole("PERI_CIV_LAMPBACK_BAKERAYS",24000);
    for(unsigned t=0;t<std::max(1u,std::thread::hardware_concurrency());++t)team.emplace_back([&]{for(size_t i;(i=next.fetch_add(1))<eye.size();){if(i%500==0)std::fprintf(stderr,"LAMPPARTS BAKE eye %zu of %zu, %ld spots, %.0f s\n",i,eye.size(),tally().live.load(),std::chrono::duration<double>(std::chrono::steady_clock::now()-since).count());
        for(int q=0;q<rays;++q){const double y=1-2*(q+.5)/rays,r=std::sqrt(1-y*y),f=2.399963229728653*q;const P d{r*std::cos(f),y,r*std::sin(f)};Found w;w.t=200;if(!v.at.trace(eye[i],d,.02,w)||w.mat==Lamp)continue;P flat=w.n.unit();if(flat.dot(d)>0)flat=flat*-1.;const P p=eye[i]+d*w.t;
            const double x=std::log2(std::max(1.,pixels()*w.t/650/.5));int last=-1;for(double u:{x-.3,x,x+.3}){u=std::max(0.,u);const int l=std::max(low(),std::min(6,int(u)));P none{0,0,0};const auto wanted=[](int l_){return coarse()<=0||l_+2>=coarseFrom();};if(l!=last&&wanted(l))level(v,nullptr,l,p,flat,1,none);last=l;if(l<6&&u-l>.7){if(wanted(l+1))level(v,nullptr,l+1,p,flat,1,none);last=l+1;}}}}});
    for(auto& t:team)t.join();std::vector<std::pair<Store::Name,const Words*>> all;for(auto& s:live().shelf)for(auto& g:s.gen)for(auto& [k,o]:g)if(!o->w.empty())all.push_back({k,&o->w});std::sort(all.begin(),all.end(),[](const auto& a,const auto& b){return a.first.a!=b.first.a?a.first.a<b.first.a:a.first.b<b.first.b;});
    all.erase(std::unique(all.begin(),all.end(),[](const auto& a,const auto& b){return a.first==b.first;}),all.end());std::vector<Store::Name> n;std::vector<uint32_t> at;std::vector<uint16_t> word;for(const auto& [k,w]:all){n.push_back(k);at.push_back(uint32_t(word.size()));word.insert(word.end(),w->begin(),w->end());}const std::vector<Glass> glass(panes().more.begin(),panes().more.end());
    Head h{};std::memcpy(h.what,"LMPPART1",8);h.lamps=sumOf();h.spots=n.size();h.words=word.size();h.glass=glass.size();std::FILE* q=std::fopen(name,"wb");bool good=q&&std::fwrite(&h,sizeof h,1,q)==1;const auto put=[&](const auto& v){good=good&&(v.empty()||std::fwrite(v.data(),sizeof v[0],v.size(),q)==v.size());};put(n);put(at);put(word);put(glass);if(q)good=!std::fclose(q)&&good;
    for(int l=0;l<9;++l)std::fprintf(stderr,"LAMPPARTS BAKE cells of %.3f m: %ld\n",.125*(1<<l),tally().size[l].load());std::fprintf(stderr,"LAMPPARTS BAKE %s: %zu eyes, %zu spots, %.1f words each, %zu windows, %.1f MB, %.0f s\n",good?"written":"FAILED",eye.size(),n.size(),double(word.size())/std::max<size_t>(1,n.size()),glass.size(),(n.size()*20.+word.size()*2.+glass.size()*56.)/1e6,std::chrono::duration<double>(std::chrono::steady_clock::now()-since).count());}
static P light(const View& v,P p,P flat,double metres){
    const std::shared_ptr<View>& w=still(v);static const char* const bake_name=std::getenv("PERI_CIV_LAMPBACK_BAKE");if(const char* n=bake_name;n&&*n&&!file().name.size()){static std::once_flag once;std::call_once(once,[&]{const View all=*w;bake(all,n);});}
    const std::shared_ptr<const Burn>& b=burning(v);if(logs_())count().points++;const double x=std::log2(std::max(1.,pixels()*metres/v.scale/.5));const int l=std::max(low(),std::min(6,int(x)));const double f=l==6?0:soft((x-l-.7)/.3);P sum{0,0,0};double got=level(*w,b.get(),l,p,flat,1-f,sum);if(f>0)got+=level(*w,b.get(),l+1,p,flat,f,sum);if(got<=0){count().lost++;return {0,0,0};}return sum*(1/got);}
}
// Light from around on a point, 1 = 250 lux on white; metres: from the eye
static P light(const View& v,P p,P flat,double metres){
    if(parts_::on())return parts_::light(v,p,flat,metres);
    const auto L=lampsOf(v);const std::shared_ptr<View>& w=still(v);count().points++;
    if(mode()>=2){static const int rays=std::clamp(whole("PERI_CIV_LAMPBACK_RAYS",1024),16,65536);const Sum q=around(*w,*L,p+flat*.004,flat,rays,twice());return q.walls*(parts()&1||twice()?1.:0.)+q.panes*(parts()&2?1.:0.);}
    static const double px=std::clamp(whole("PERI_CIV_LAMPBACK_PIXELS",64),4,256);const double x=std::log2(std::max(1.,px*metres/v.scale/.5));const int l=std::min(6,int(x));const double f=l==6?0:soft((x-l-.7)/.3);P sum{0,0,0};double got=level(*w,*L,l,p,flat,1-f,sum);if(f>0)got+=level(*w,*L,l+1,p,flat,f,sum);if(got<=0){count().lost++;return {0,0,0};}return sum*(1/got);}
}
static double bodyShare(double wide,double far,double pixel){if(pointing()==3)return 0;const double x=std::clamp(2*wide/(far*pixel)-1.5,0.,1.);return x*x*(3-2*x);}      // how much of a lamp is drawn as a body: 0 under 1.5 pixels, 1 over 2.5
unsigned trace(const View& v,const Rays& r_,int lanes,Hits& out){dusk::shared().set(v.lampsNow);
    unsigned all=0;const Forest& f=v.at.kit.lib.f;Rays bare;if(v.test&2){bare=r_;for(int i=0;i<lanes;++i)if(bare.far[i]>.05f)bare.far[i]=1e6f;}const Rays& r=v.test&2?bare:r_;      // test 2: as if the engine's land were not there
    const peri::civ::SkyStore* store=v.kept?v.kept->store.get():nullptr;unsigned later=0;alignas(64) float at[3][most]{},up[3][most]{},away_[most]{};
    // What the second pass needs of a lane.
    struct Held {bool own=false,onWay=false,thin=false,laid=false;P d,flat,spot,glassN{0,1,0};Found h;double lift=0,glassT=0,closed=0,t=0,px=0,seenSoil=0,asked=0,shift=0,gx=0,gz=0,worn=0;FormHit form;const Hollow* hall=nullptr;Surface s;wall::Cause cause;way::Ground paved;track::Track soil;sett::Lane lane;const square::Square* ground=nullptr;const Solid* plate=nullptr;Drape veil;Piece piece;
        int looks=0;double fine=0;P step;civ::still::Material* put=nullptr;const civ::still::Material* same=nullptr;civ::still::Material at_;int kx=0,ky=0;};                             // looks>0: waits for the gathered paving
    static_assert(std::is_trivially_destructible_v<Held>);alignas(Held) unsigned char room_[most*sizeof(Held)];Held* const held_=reinterpret_cast<Held*>(room_);unsigned wait_=0,go_=0;      // made only for a lane that hits something: most packets of a strip far from the town hit nothing
    for(int i=0;i<lanes;++i){
        const P world{r.d[0][i],r.d[1][i],r.d[2][i]};
        if(v.probe&&r.far[i]<1e5f){static std::mutex one;const P q=v.at.origin+v.at.outside(v.eye)+world*double(r.far[i]);std::lock_guard<std::mutex> hold(one);std::fprintf(v.probe,"%.3f %.3f %.3f %.3f\n",q.x,q.y,q.z,double(r.far[i]*r.pixel[i]));}
        // Land at the lens itself: the eye stands lower than the engine's uncut land. In a cut lane or a hall we look on, anywhere else it is land.
        const bool under=!(r.far[i]>.05f);if(under){if(!(r.far[i]>=0))continue;double over=-1e9;const double y=v.at.cut(v.eye.x,v.eye.z,&over);if(!(v.eye.y>y-.05&&v.eye.y<over)&&!v.at.hollows.at(v.eye))continue;}
        const P d=v.at.inside(world);Found h;h.t=r.far[i];double lift=0;bool found,own=false;FormHit form;const Hollow* hall=nullptr;
        civ::still::Sheet<EyeKept>* const eyes_=v.still?static_cast<civ::still::Sheet<EyeKept>*>(v.still->eye.get()):nullptr;const EyeKept* had_=nullptr;const EyeKept* same_=nullptr;Found still_;bool foundStill_=false;EyeRare rare_{};std::uint64_t ask_=0;int ex_=0,ey_=0;bool note_=false;
        if(eyes_)if(const double z_=d.dot(v.ahead);z_>0){ex_=int(std::floor(d.dot(v.right)/z_*v.scale+v.w*.5));ey_=int(std::floor(d.dot(v.over)/z_*v.scale+v.h*.5));civ::still::Mix k_;k_(d.x)(d.y)(d.z)(double(r.far[i]))(double(r.pixel[i]));ask_=k_.k;
            had_=eyes_->find(ex_,ey_);note_=!had_&&v.still->pictures>civ::still::waits();if(had_&&had_->ask!=ask_){if(civ::still::check())++stillEye.other;had_=nullptr;}if(had_&&civ::still::check()){same_=had_;had_=nullptr;note_=true;}if(had_&&civ::still::idly()){civ::still::read(*had_);had_=nullptr;}}
        {Span s{spent.hit};++spent.rays;if(had_){had_->give(h);found=had_->found;if(had_->rare){lift=had_->rare->lift;hall=had_->rare->hall;}}else{found=f.trace(v.at.root,v.eye,d,.02,h);
            if(!v.at.cuts.empty()&&r.far[i]<1e9f&&60>.5*r.far[i]*r.pixel[i]&&!found){          // the engine's land covers a way here: look through it, but only down to the paving
                const P p=v.eye+d*double(r.far[i]);double over=-1e9;const double y=v.at.cut(p.x,p.z,&over);
                if(p.y>y-.05&&p.y<over){
                    double leave=r.far[i];static const bool walk=number("PERI_CIV_CUTWALK",0)!=0;
                    if(walk)for(const double end=r.far[i]+(under?600:60);leave<end;){const P q=v.eye+d*leave;const double on=v.at.cutOn(q.x,q.z,d.x,d.z);if(on<0)break;const double sure=leave+on;do leave+=under?std::max(.2,.01*leave):.2;while(leave<end&&leave<sure);}
                    else while(leave<r.far[i]+(under?600:60)){const P q=v.eye+d*leave;if(v.at.cut(q.x,q.z)>1e8)break;leave+=under?std::max(.2,.01*leave):.2;}
                    Found g;g.t=leave+.6;if(f.trace(v.at.root,v.eye,d,std::max(.02,r.far[i]-.05),g)){h=g;found=true;lift=std::max(0.,p.y-(v.eye+d*g.t).y);}
                }
            }
            if(!v.at.hollows.empty()&&!found&&r.far[i]<1e9f)if((hall=v.at.hollows.at(v.eye+d*double(r.far[i])))){      // the land here is the mouth of a hall: look on into it
                Found g;g.t=longest();const bool rock=v.at.hollows.rock(v.eye,d,double(r.far[i]),g,true);Found b;b.t=rock?g.t:double(r.far[i])+hall->front+hall->deep;
                if(f.trace(v.at.root,v.eye,d,std::max(.02,r.far[i]-.05),b)){h=b;found=true;}else if(rock){h=g;found=true;}else hall=nullptr;
            }
            }if(note_){still_=h;foundStill_=found;rare_.lift=lift;rare_.hall=hall;}
            const auto met=[&]{const double far=found?h.t:under?0.:double(r.far[i]);
                return meet(v,v.eye,d,.02,far,r.pixel[i],form);};
            if(!v.forms->empty()&&met()){own=found=true;lift=0;if(form.t<r.far[i])hall=nullptr;h.t=form.t;h.n=form.flat;}}
        double glassT=0;P glassN{0,1,0};if(had_&&!own){if(had_->rare&&had_->rare->glassT>0){glassT=had_->rare->glassT;glassN=had_->rare->glassN;}}else if(found&&v.at.clear>=0&&!(own&&form.pane)){Found g;g.t=h.t;if(f.trace(v.at.clear,v.eye,d,.02,g)){glassT=g.t;glassN=g.n;}}      // the eye looks through it
        if(note_&&!own){rare_.glassT=glassT;rare_.glassN=glassN;rare_.ld=still_.ld;
            if(same_){++stillEye.read;Found x=still_;same_->give(x);const Found& y=still_;const EyeRare none_{y.ld,0,0,{0,1,0},nullptr},&a_=same_->rare?*same_->rare:none_;const auto eq_=[](P a,P b){return !std::memcmp(&a,&b,sizeof(P));};
                if(same_->found!=foundStill_||a_.lift!=lift||a_.hall!=hall||a_.glassT!=glassT||(glassT>0&&!eq_(a_.glassN,glassN))||(foundStill_&&(x.t!=y.t||!eq_(x.n,y.n)||x.mat!=y.mat||x.key!=y.key||x.what!=y.what||x.owner!=y.owner||x.house!=y.house||!eq_(x.local,y.local)||!eq_(x.ln,y.ln)||!eq_(x.ld,y.ld)||std::memcmp(x.ax,y.ax,72))))if(++stillEye.wrong<9)std::fprintf(stderr,"PERI_CIV_STILL FAULT: eye, pixel %d %d, %.17g kept, %.17g now\n",ex_,ey_,x.t,y.t);}
            else{EyeKept now_;now_.ask=ask_;bool full_=!now_.take(*v.still,still_,foundStill_,rare_);if(!full_)if(EyeKept* q_=eyes_->claim(ex_,ey_,&full_)){*q_=now_;eyes_->done(ex_,ey_);if(civ::still::check())++stillEye.written;}if(full_&&civ::still::check())++stillEye.full;}}
        if(!found)continue;++spent.hits;Held& held=*new(held_+i) Held;go_|=1u<<i;
        double& closed=held.closed;                                            // the seam between two pieces of a way is no slot: what lies in it is lit as if level with the paving
        const double t=held.t=h.t,px=held.px=t*r.pixel[i]/std::max(.15,std::abs(h.n.dot(d)));Surface& s=held.s;wall::Cause& cause=held.cause;way::Ground& paved=held.paved;track::Track& soil=held.soil;soil.kind=0;double &seenSoil=held.seenSoil,&asked=held.asked,&shift=held.shift;bool &onWay=held.onWay,&thin=held.thin,&laid=held.laid;sett::Lane& lane=held.lane;const square::Square*& ground=held.ground;double &gx=held.gx,&gz=held.gz,&worn=held.worn;const Solid*& plate=held.plate;P& spot=held.spot;Drape& veil=held.veil;Piece& piece=held.piece;
        P& flat=held.flat;flat=h.n;if(flat.dot(d)>0)flat=flat*-1.;
        if(own){s.colour=form.colour;s.rough=form.rough;s.metal=form.metal;}
        else if(v.at.standIn(h.what)){s=grey(h.ln.unit());s.colour={.9,.05,.45};}
        else if(plain())s=grey(h.ln.unit());
        else{                                                       // land under the wall is not known here: damp and splashes only above our own bodies
            Span whole{spent.skin};++spent.skins;
            const Stored* means=stored();const double fine=std::max(t*r.pixel[i],px/6);const bool close=!means||wall::Means::details(fine);
            // The camera stands: this very question may have been answered in the picture before. Asked by everything the look depends on; the place, the weather and the settings never change while the program runs.
            civ::still::Sheet<civ::still::Material>* const sheet_=v.still?v.still->material.get():nullptr;const civ::still::Material* got_=nullptr;held.put=nullptr;held.same=nullptr;civ::still::Material raw_;
            if(sheet_)if(const double z_=d.dot(v.ahead);z_>0){
                held.kx=int(std::floor(d.dot(v.right)/z_*v.scale+v.w*.5));held.ky=int(std::floor(d.dot(v.over)/z_*v.scale+v.h*.5));
                civ::still::Mix k_;k_(d.x)(d.y)(d.z)(h.t)(double(r.pixel[i]))(static_cast<const void*>(h.what))(static_cast<const void*>(means))(h.local.x)(h.local.y)(h.local.z)(h.n.x)(h.n.y)(h.n.z)(std::uint64_t(h.key)<<32|h.owner)(std::uint64_t(h.house)<<32|unsigned(h.mat));raw_.ask=k_.k;
                got_=sheet_->find(held.kx,held.ky);if(got_&&got_->ask!=raw_.ask){if(civ::still::check())++stillMaterial.other;got_=nullptr;}
                else if(!got_){bool full_=false;held.put=sheet_->claim(held.kx,held.ky,&full_);if(full_&&civ::still::check())++stillMaterial.full;}
                if(got_&&civ::still::check()){held.same=got_;got_=nullptr;}if(got_&&civ::still::idly()){civ::still::read(*got_);got_=nullptr;}
            }
            static const bool lean=number("PERI_CIV_CAUSELEAN",0)!=0;const bool unread=lean&&((h.mat==Slab&&h.what&&v.at.ground(h.what))||[&]{const Piece q=pieceOf(h);return q.isWood||q.isMetal;}());
            if(!unread){
            double atFoot=1e9;
            if(got_){cause.under=got_->under;cause.out=got_->out==0?0:got_->out==1?.10:.45;cause.ground=got_->ground;cause.gap=got_->gap;cause.corner=got_->corner;cause.quay=got_->quay;cause.seen=got_->seen;atFoot=got_->atFoot;}else{
            if(close){Span part{spent.cause};cause=wall::causes(v.eye+d*t,flat,{0,1,0},px,[&](P o,P way,double far){Found w;w.t=far;return v.at.trace(o,way,1e-3,w)?w.t:far;});
                if(wall::Means::aged()&&cause.ground<2.9){Found w;w.t=3;const double low=v.at.trace(v.eye+d*t+flat*.42,{0,-1,0},1e-3,w)?w.t:1e9;if(low>cause.ground+.06)cause.ground=low;}}
            if(!v.at.shores.empty()&&(wall::kind(h.mat)==wall::Render||h.mat==Sand||h.mat==Ashlar)&&std::abs(flat.y)<.3){
                const P at=v.eye+d*t;
                if(double foot=0,corner=1e9;v.at.byWater(at,flat,foot,corner)){
                    Span part{spent.cause};cause.quay=1;cause.corner=std::min(cause.corner,corner);cause.ground=std::min(cause.ground,std::max(0.,at.y-foot));atFoot=at.y-foot;      // land is not known to the rays: the line itself says where the foot is
                    // the side of a door or window: where the wall is missing a hand's breadth beside this point
                    if(close&&cause.ground<1.95&&px<.08)for(int e:{-1,1}){
                        const P along=P{flat.z,0,-flat.x}*double(e);const auto wallAt=[&](double m){Found w;w.t=.17;return v.at.trace(at+along*m+flat*.05,flat*-1.,1e-3,w);};
                        double a=0,b=1e9;for(double m:{.06,.14,.24}){if(!wallAt(m)){b=m;break;}a=m;}
                        if(b<1e8){for(int k=0;k<4;++k){const double m=(a+b)/2;(wallAt(m)?a:b)=m;}cause.gap=std::min(cause.gap,(a+b)/2);}}
                }
            }
            }
            if(held.put||held.same){raw_.under=cause.under;raw_.out=cause.out==0?0:cause.out==.10?1:2;raw_.ground=cause.ground;raw_.gap=cause.gap;raw_.corner=cause.corner;raw_.quay=(unsigned char)(cause.quay);raw_.seen=cause.seen;raw_.atFoot=atFoot;}
            cause.house=homeOf(h);layOn(h,cause);cause.soil=nature::on()&&h.what&&h.what->kind==Box&&(std::min(h.what->h.x,h.what->h.z)<.9||(nature::on()&&(h.what->h.y<.05||h.what->h.y>2)));if(means)cause.stored(&means->onWall,atFoot<1e8?atFoot:v.at.above(v.eye+d*t));
            if(close&&px<.4&&cause.ground<2.3&&std::abs(flat.y)<.3&&h.what&&h.what->kind==Box&&wall::Used::on(wall::kind(h.mat))){      // a free upright corner: the side of this very body, with nothing beyond it and nothing standing out from it
                const Solid& q=*h.what;const P r=h.local-q.c,n_=h.ln.unit();const bool onX=std::abs(n_.dot(q.u))>std::abs(n_.dot(q.w));const P side=onX?q.w:q.u;const double half=onX?q.h.z:q.h.x,x=r.dot(side);
                P way{0,0,0};const double s_[3]={side.x,side.y,side.z};for(int i=0;i<3;++i)way=way+h.ax[i]*(s_[i]/std::max(1e-12,h.ax[i].dot(h.ax[i])));const double real=way.size();
                if(const double left=(half-std::abs(x))*real;left>=0&&left<.4&&real>0&&std::abs(way.y)<.2*real){way=way*((x<0?-1.:1.)/real);const P at=v.eye+d*t+flat*.05;Found w;w.t=left+.12;
                    if(!v.at.trace(at,way,1e-3,w)){Found z;z.t=.17;if(!v.at.trace(at+way*(left+.10),flat*-1.,1e-3,z))cause.edge=left;}}}
            if(close&&px<.5&&std::abs(flat.y)<.05&&h.what&&h.what->kind==Box&&wall::Used::on(wall::kind(h.mat))){
                const Solid& q=*h.what;const P r=h.local-q.c;const P at=v.eye+d*t;
                if(std::abs(q.h.x-.34)<1e-6&&q.h.z<.9&&q.h.y>.5){const double down=q.h.y-r.y;if(down>=0&&down<2.5)cause.soot=.8*std::exp(-down/.45);}      // a chimney stack (Heart::chimney, the hearth of a vault)
                else if(cause.ground>1.7&&cause.ground<4.4&&!cause.quay){
                    const double len=std::hypot(flat.x,flat.z);const P side{-flat.z/len,0,flat.x/len};const double s=at.dot(side);const int i=int(std::floor(s/7.)),j=int(std::floor(at.y/2.9));const unsigned k=cause.house%9973u+int(std::floor(at.dot(flat)*2+.5))*13u;
                    if(skin::rnd(i,j,k+701)<.24){
                        const double hw=.42+.42*skin::rnd(i,j,k+702),hh=.17+.13*skin::rnd(i,j,k+703),cs=(i+.2+.6*skin::rnd(i,j,k+704))*7.,cy=(j+.2+.6*skin::rnd(i,j,k+705))*2.9,x=s-cs,y=at.y-cy;
                        if(std::abs(x)<hw+.1&&y<hh+.1&&y>-hh-.55){
                            const P mid=at-side*x+P{0,-y,0}+flat*.30;Found low;low.t=3.7;bool whole=v.at.trace(mid,{0,-1,0},1e-3,low)&&low.t>2.2;
                            for(int c=0;whole&&c<5;++c){const P from=mid+side*(c<4?(c&1?1:-1)*(hw+.06):0.)+P{0,c<4?(c&2?1:-1)*(hh+.06):0.,0};Found w;w.t=.36;whole=v.at.trace(from,flat*-1.,1e-3,w)&&w.t>.28&&w.t<.32;}
                            if(whole){cause.signX=x;cause.signY=y;cause.signW=hw;cause.signH=hh;}
                        }}}}
            if(close){Span part{spent.shade};cause.shade=wall::shaded(flat,{0,1,0},v.at.inside({0,1,0}).unit());}
            v.at.aging(cause,v.eye+d*t,flat);
            }
            if(h.mat==Slab&&h.what)if(const Place::Paved* g=v.at.ground(h.what)){paved=g->g;paved.water=wetness();if(means)paved.far=&means->onWay;paved.shade=std::clamp(1-flat.dot(v.at.inside({0,1,0}).unit()),0.,1.)*.5;onWay=true;      // shade: a stand-in, no neighbours counted
                if(g->as>=0){plate=&f.part[v.at.root].solid[size_t(g->as)];g=v.at.ground(plate);h.ln=plate->v;}else plate=h.what;
                spot=h.local+plate->u*g->phase;
                if(g->kind){soil.kind=g->kind;soil.half=paved.half;soil.use=paved.use;soil.shade=paved.shade;shift=g->shift;if(g->yard>=0&&!got_)soil.walked=track::tread(v.at.yards[size_t(g->yard)],h.local.x,h.local.z,px);}else soil.kind=0;
                if(setts()&&!paved.stairs&&!g->kind){
                    laid=true;lane=settLane(paved,weather);v.at.layAs(lane);ground=v.at.squareOf(paved.seed);const P l{d.dot(h.ax[0]),d.dot(h.ax[1]),d.dot(h.ax[2])};const double s0=spot.dot(plate->u),t0=(spot-plate->c).dot(plate->w),m=plate->c.dot(plate->u)+g->phase;double s1=s0,t1=t0;
                    if(ground){gx=h.local.x;gz=h.local.z;worn=square::wear(*ground,gx,gz);if(plate==h.what&&h.ln.y>.9){square::sink(*ground,gx,gz,worn,l.x,l.z,l.y,fine);}}else
                    if(plate==h.what&&sett::sink(lane,s1,t1,l.dot(plate->u),l.dot(plate->w),l.dot(plate->v),fine,m-plate->h.x,m+plate->h.x))spot=spot+plate->u*(s1-s0)+plate->w*(t1-t0);
                }
                if(!paved.stairs&&plate==h.what){const Solid& q=*h.what;const bool end=std::abs(h.ln.dot(q.v))<.5;if(!end&&v.at.beneath.count(int(&q-v.at.kit.lib.f.part[v.at.root].solid.data())))closed=.034;else if(end&&std::abs(h.ln.dot(q.u))>.5&&q.h.y-(h.local-q.c).dot(q.v)<.035){const double down_=std::max(0.,q.h.y-(h.local-q.c).dot(q.v)),dive_=-(d.dot(h.ax[0])*q.v.x+d.dot(h.ax[1])*q.v.y+d.dot(h.ax[2])*q.v.z);if(dive_>.02&&down_/dive_<.4)held.t=t-down_/dive_;else closed=.035;h.ln=flat=q.v;}      /* put-edgeplane.py */}}
            thin=!onWay&&drape(h,px,veil);
            if(!thin&&!onWay)piece=pieceOf(h);
            if(means)piece.use.far=&means->onMetal;
            const auto skin=[&](P add,double wide){if(onWay&&soil.kind){double c=1;const P q=h.local+add;const Surface o=track::surface(q,(q-plate->c).dot(plate->w)+shift,h.ln.unit(),wide,weather,soil,&c);seenSoil+=c;++asked;return o;}return piece.isWood?wood::surface(piece.body,h.local+add,h.ln.unit(),wide,h.key,weather):piece.isMetal?metal::surface(piece.body,h.local+add,h.ln.unit(),wide,h.key,weather,piece.use):laid&&ground?square::surface(*plate,spot,gx+P(add).x,gz+P(add).z,h.ln.unit(),wide,h.key,weather,*ground,lane.earth):laid?sett::surface(*plate,spot+add,h.ln.unit(),wide,h.key,weather,lane):onWay?way::surface(*plate,spot+add,h.ln.unit(),wide,h.key,weather,paved):wall::surface(h.mat,h.local+add,h.ln.unit(),wide,h.key,weather,cause);};
            // What a pixel covers on a face seen at a low angle is long and narrow. One look with the long side as its width would blur stones away that are many pixels wide:
            // so up to six looks along it, each as wide as the pixel. The width changes smoothly with distance and angle, only the number of looks goes in steps.
            if(got_&&!thin){s.colour={got_->colour[0],got_->colour[1],got_->colour[2]};s.normal={got_->normal[0],got_->normal[1],got_->normal[2]};s.rough=got_->rough;s.metal=got_->metal;seenSoil=got_->seenSoil;asked=got_->asked;}else{
            const int looks=thin||looksMost()==1||fine>.7?1:std::clamp(int(std::ceil(px/fine-1e-6)),1,6);
            spent.looks+=looks;
            const bool gathers=!thin&&laid&&!ground&&!soil.kind&&!piece.isWood&&!piece.isMetal&&sett::paveWide()&&h.ln.unit().dot(plate->v)>.9;      // ordinary paving seen from above: shaded with its neighbours below
            if(thin)s=veil.r.s;else if(looks==1&&!gathers)s=skin({0,0,0},px);
            else if(gathers&&looks==1){held.looks=1;held.fine=px;wait_|=1u<<i;}
            else{
                P run=d-flat*d.dot(flat);run=run*(px/std::max(1e-9,run.size()));const P step{run.dot(h.ax[0]),run.dot(h.ax[1]),run.dot(h.ax[2])};
                if(gathers){held.looks=looks;held.fine=fine;held.step=step;wait_|=1u<<i;}else{P colour{0,0,0},normal{0,0,0};double rough=0,metal=0;
                for(int q=0;q<looks;++q){const Surface one=skin(step*((q+.5)/looks-.5),fine);if(!q)s=one;colour=colour+one.colour;normal=normal+one.normal.unit();rough+=one.rough;metal+=one.metal;}
                s.colour=colour*(1./looks);s.normal=normal.unit();s.rough=rough/looks;s.metal=metal/looks;}
            }
            }
            if(unread&&(held.put||held.same)){raw_.under=raw_.ground=raw_.gap=raw_.corner=raw_.atFoot=1e9;raw_.seen=1;raw_.out=raw_.quay=0;}
            if(held.put)*held.put=raw_;if(held.same){held.at_=raw_;}
        }
        held.d=d;held.h=h;held.lift=lift;held.own=own;held.form=form;held.hall=hall;held.glassT=glassT;held.glassN=glassN;
    }
    while(wait_){                                                       // lanes on the same plate and the same way, eight looks a call
        const int lead=__builtin_ctz(wait_);const Held& a=held_[lead];const P ln=a.h.ln.unit();P at_[most*6];double wide_[most*6];Surface got[most*6];int who[most],n=0,m=0;
        for(unsigned w=wait_;w;w&=w-1){const int i=__builtin_ctz(w);const Held& b=held_[i];const P e=b.h.ln.unit();
            if(b.plate!=a.plate||e.x!=ln.x||e.y!=ln.y||e.z!=ln.z||!sett::wide::alike(a.lane,b.lane))continue;
            who[m++]=i;wait_&=~(1u<<i);for(int q=0;q<b.looks;++q){at_[n]=b.looks==1?b.spot+P{0,0,0}:b.spot+b.step*((q+.5)/b.looks-.5);wide_[n++]=b.fine;}}
        for(int k=0;k<n;k+=8){const int c=std::min(8,n-k);if(c==1)got[k]=sett::surface(*a.plate,at_[k],ln,wide_[k],a.h.key,weather,a.lane);else sett::wide::surfaces(*a.plate,at_+k,ln,wide_+k,c,weather,a.lane,got+k);}
        for(int j=0,k=0;j<m;++j){Held& b=held_[who[j]];const int looks=b.looks;if(looks==1){b.s=got[k++];continue;}
            P colour{0,0,0},normal{0,0,0};double rough=0,metal=0;for(int q=0;q<looks;++q){const Surface& one=got[k++];if(!q)b.s=one;colour=colour+one.colour;normal=normal+one.normal.unit();rough+=one.rough;metal+=one.metal;}
            b.s.colour=colour*(1./looks);b.s.normal=normal.unit();b.s.rough=rough/looks;b.s.metal=metal/looks;}
    }
    if(v.still)for(unsigned left_=go_;left_;left_&=left_-1){Held& b=held_[__builtin_ctz(left_)];if(!b.put&&!b.same)continue;
        const auto fill_=[&](civ::still::Material& m){m.colour[0]=b.s.colour.x;m.colour[1]=b.s.colour.y;m.colour[2]=b.s.colour.z;m.normal[0]=b.s.normal.x;m.normal[1]=b.s.normal.y;m.normal[2]=b.s.normal.z;m.rough=b.s.rough;m.metal=b.s.metal;m.seenSoil=b.seenSoil;m.asked=float(b.asked);};
        if(b.put){fill_(*b.put);v.still->material->done(b.kx,b.ky);if(civ::still::check())++stillMaterial.written;}
        else{fill_(b.at_);const civ::still::Material &x=*b.same,&y=b.at_;++stillMaterial.read;if(x.ask!=y.ask||std::memcmp(x.colour,y.colour,offsetof(civ::still::Material,asked)-offsetof(civ::still::Material,colour))||x.asked!=y.asked||x.out!=y.out||x.quay!=y.quay)if(++stillMaterial.wrong<9)std::fprintf(stderr,"PERI_CIV_STILL FAULT: material %d, pixel %d %d, colour %.17g kept, %.17g now\n",int(b.h.mat),b.kx,b.ky,x.colour[0],y.colour[0]);}
    }
    for(unsigned left_=go_;left_;left_&=left_-1){const int i=__builtin_ctz(left_);Held& held=held_[i];
        const P& d=held.d;Found& h=held.h;bool& own=held.own;FormHit& form=held.form;const Hollow*& hall=held.hall;const double t=held.t,px=held.px,lift=held.lift,glassT=held.glassT,closed=held.closed;const P& glassN=held.glassN;P& flat=held.flat;Surface& s=held.s;wall::Cause& cause=held.cause;way::Ground& paved=held.paved;track::Track& soil=held.soil;
        const double seenSoil=held.seenSoil,asked=held.asked,gx=held.gx,gz=held.gz,worn=held.worn;const bool onWay=held.onWay,thin=held.thin,laid=held.laid;const sett::Lane& lane=held.lane;const square::Square* const ground=held.ground;const Solid* const plate=held.plate;const P& spot=held.spot;Drape& veil=held.veil;Piece& piece=held.piece;
        static const bool edgeStones=number("PERI_CIV_KERBSTONES",0)!=0;
            if(edgeStones&&!own&&!plain()&&!onWay&&(h.mat==Granite||h.mat==v.at.kerbStone())&&h.what&&h.what->kind==Box)if(const auto* e=v.at.edgeOf(h.what)){
                using wall::part::rnd;const Solid& q=*h.what;const P at=h.local-q.c,nl=h.ln.unit();const bool top=std::abs(nl.dot(q.v))>.5;const double fine=std::max(t*r.pixel[i],px/6);
                P run=d-flat*d.dot(flat);run=run*(1/std::max(1e-9,run.size()));const P far_{run.dot(h.ax[0]),run.dot(h.ax[1]),run.dot(h.ax[2])};      // what the pixel covers: px long this way, fine wide across it
                const double cu=std::abs(far_.dot(q.u)),cw=std::abs(far_.dot(q.w)),wu=std::max(1e-4,px*cu+fine*std::sqrt(std::max(0.,1-cu*cu))),ww=std::max(1e-4,px*cw+fine*std::sqrt(std::max(0.,1-cw*cw)));
                const double x=at.dot(q.w)*(*e)[1]+q.h.z;                              // 0 at the paving, growing outward
                const double split=q.h.z>.3?.31:9;const int row=top&&x>split,street=int((unsigned((*e)[2])*7u+((*e)[1]>0?3u:0u)+unsigned(row))&0xffffffu);
                const double along=at.dot(q.u)+(*e)[0]+(row?.47:0);const auto cut=[&](int i){return i+.36*(rnd(i,street,9301)-.5);};      // stones of .64 to 1.36 m
                int i=int(std::floor(along));if(along<cut(i))--i;else if(along>=cut(i+1))++i;
                const double left=along-cut(i),right=cut(i+1)-along,near_=std::min(left,right),side=left<right?-1:1,rows=std::abs(x-split);
                const auto share=[](double from,double half,double wide){return std::max(0.,std::min(from+wide/2,half)-std::max(from-wide/2,-half))/wide;};      // part of the pixel that lies on a strip
                const double gap=.005+.003*rnd(i,street,9302),worn_=.014+.010*rnd(i,street,9303);
                double joint=share(near_,gap,wu),edge=share(near_,gap+worn_,wu)-joint,joint2=0,edge2=0;if(top){joint2=share(rows,.006,ww);edge2=share(rows,.022,ww)-joint2;}
                const double one=wall::part::fade(.25,.9,wu),dark_=1-(1-joint)*(1-joint2);
                s.colour=s.colour*(1+one*.26*(rnd(i,street,9304)-.5));
                const double lean=top?one*.022:0;P n_=s.normal.unit()+q.u*(lean*(rnd(i,street,9305)-.5)+.55*side*edge)+q.w*(lean*(rnd(i,street,9306)-.5)+(top?.55*(*e)[1]*(x<split?1:-1)*edge2:0));
                s.normal=n_.unit();
                static const bool arris=number("PERI_CIV_KERBEDGE",0)!=0;
                if(arris){                                                  // hewn stones: each of its own tone, height and dressing; chipped arris, damp foot
                    const bool front=!top&&std::abs(nl.dot(q.w))>.5;const double tone=wall::part::fade(.25,.9,wu),up_=top?x:q.h.y-at.dot(q.v),wide_=top?ww:std::max(1e-4,fine),coarse=std::max(wu,wide_),b_=up_;
                    const unsigned key_=unsigned(street)+unsigned(i&7);const P across=top?q.w:q.v;
                    const auto soft=[&](double size,double other,unsigned k){return .5+wall::part::fade(size*.4,size*1.2,coarse)*(skin::noise(along/size,other,k)-.5);};      // its mean where the pixel is coarser
                    const P own_=(P(weather.stone)*.45+P{.255,.250,.235}*.55)*1.06;s.colour=s.colour*.08+own_*.92;                      // the clouds of the rock face go
                    const double hue_=tone*(rnd(i,street,9311)-.5);s.colour=s.colour*(1+tone*.36*(rnd(i,street,9310)-.5));s.colour={s.colour.x*(1+.12*hue_),s.colour.y,s.colour.z*(1-.16*hue_)};
                    s.colour=s.colour*(1+.24*skin::grain(along,b_,.022,2,coarse,key_+9325u)+.95*skin::grain(along,b_,.0085,3,coarse,key_+9320u)+.07*(soft(.19,b_/.16,key_+9328u)-.5));
                    // No two stand equally high or equally far out: on a low one a strip of its top shows in the front, on one set back a strip of its front in the top.
                    const double low_=.010*rnd(i,street,9313),back_=.008*rnd(i,street,9314),strip=front?share(up_,low_,wide_):top&&x<split?share(x,back_,wide_):0;
                    s.normal=s.normal.unit()*.25+(nl*(1-strip)+(front?q.v:q.w*(-(*e)[1]))*strip)*.75;
                    // The tool: slanting chisel rows with a smoother margin at the edges, or the pits of a pick.
                    const bool rows_=rnd(i,street,9315)<.7;const double inner=std::clamp((std::min(near_,b_)-.016)/.014,0.,1.),pits=(rows_?.42:.70)*(.45+.55*inner);
                    P tilt=q.u*(pits*skin::grain(along,b_,.017,4,coarse,key_+9330u))+across*(pits*skin::grain(b_,along,.017,4,coarse,key_+9360u));
                    if(rows_){const double pitch=.012+.010*rnd(i,street,9316),kt=wall::part::fade(pitch*.3,pitch*.8,coarse);
                        if(kt>0){const double turn=(.2+.5*rnd(i,street,9317))*(rnd(i,street,9318)<.5?-1:1),c_=std::cos(turn),s_=std::sin(turn),row_=(along*c_+b_*s_)/pitch+.35*skin::noise(along/.11,b_/.10,key_+9342u),hit=std::clamp(2.6*skin::noise(along/.05,b_/.045,key_+9343u)-.9,0.,1.)*(.15+.85*rnd(i,street,9319)*rnd(i,street,9320)),cut_=kt*inner*hit*std::sin(6.2832*row_);
                            tilt=tilt+(q.u*c_+across*s_)*(.20*cut_);s.colour=s.colour*(1-.06*cut_);}}
                    const double wave_=skin::noise(along/.07,9*rnd(i,street,9312),key_+9340u),bite=std::clamp((skin::noise(along/.13,3.3,key_+9341u)-.68)/.20,0.,1.),r_=.007+.007*wave_+.020*bite*(.4+wave_)+.006*bite*(skin::noise(along/.018,1.7,key_+9345u)-.5);
                    if(top?x<split:front){                                  // both faces lean to each other where they meet
                        const double in=share(std::max(0.,up_),r_,wide_),bend_=in*std::clamp(1-up_/r_,.25,1.),rim_=bite*std::max(0.,share(std::max(0.,up_),r_+.004,wide_)-in);
                        tilt=tilt+(top?q.w*(-(*e)[1]):q.v)*(.95*bend_);s.colour=s.colour*(1+in*(.10-.16*bite)-.10*rim_);s.rough=std::max(s.rough,.9);}
                    if(front){                                              // the foot stays damp where the gutter carries water; ragged, in runs
                        const double foot=std::max(0.,2*q.h.y-.45-up_),climb=.016+.045*soft(.33,1.7,key_/8u+9344u),wet_=std::exp(-foot/climb)*(.45+.75*soft(.9,5.1,9345u));
                        s.colour=(s.colour*(1-.42*wet_))*(1-.30*wet_)+P{.110,.094,.072}*(.30*wet_);s.rough=std::max(s.rough,.86);}
                    s.normal=(s.normal+tilt).unit();
                }
                s.colour=s.colour*(1-dark_)+P{.075,.064,.050}*dark_;s.rough=s.rough+(.95-s.rough)*dark_;
            }
            out.bare[i]=0;if(asked>0){                                  // only where land lies close below; over a drop the way keeps its edge
            const double drop=(double(r.far[i])-t)*std::abs(d.y),k=std::clamp((drop-.5)/.7,0.,1.);out.bare[i]=float((1-seenSoil/asked)*(1-k*k*(3-2*k)));}
        // Windows: the room behind the pane. Units there: cd/m2, and cd/m2 per lux. In ours 1 = 250 lux = 250/pi cd/m2, so per lux becomes times pi.
        Inside room;bool pane=false;
        if(!own&&!plain()&&(h.mat==Pane||h.mat==Shopfront||h.mat==Workpane)){
            Found look=h;room=rooms().look(look,px,v.hour,v.sun,v.forms?v.forms->clock:-1,v.real);pane=room.glass;
            if(pane){const double f0_=glassMirror()?glassAhead(h.n.unit().dot(d)):.08;s.colour={f0_,f0_,f0_};s.metal=1;s.rough=.03;}      // two faces of clear glass mirror .08 straight on; no matt part
            else s=wall::surface(Rooms::homeWin()&&h.mat==Pane?civ::Mat(Rooms::barMat(h.owner,h.what)):Dark,h.local,h.ln.unit(),px,h.key,weather,cause);      // bars and frames
        }
        P n=own?form.normal:(h.ax[0]*s.normal.x+h.ax[1]*s.normal.y+h.ax[2]*s.normal.z).unit();if(n.dot(d)>0)n=flat;
        const P p=v.eye+d*t,from=p+flat*(.004+closed+1e-9*t);                      // the hit is 64 bit: no more lift with distance, or contact shadows vanish in binoculars
        const auto put=[&](float (&to)[3][most],P q){to[0][i]=float(q.x);to[1][i]=float(q.y);to[2][i]=float(q.z);};
        const bool rammed=!own&&!onWay&&!pane&&!(h.what&&h.mat==Earth&&h.what->kind==Box&&h.what->s[7]>15.5)&&(h.mat==Sand||h.mat==Earth)&&h.n.y>.9&&building::here().on&&v.at.over(p,homeOf(h))<1;if(rammed&&!plain())s.colour=building::floorOf(s.colour);
        if(!own&&onWay&&soil.kind==track::Yard)s.colour=building::yard(s.colour,nature::soil(weather.stone*.4875+P{.056,.042,.02975}));
        if(!own&&!pane&&!rammed&&!plain()&&h.mat!=Lamp&&!(onWay&&soil.kind))if(onWay||!roofLook(v,s,h,cause,p,px))s.colour=building::dressed(s.colour,h.mat,homeOf(h),h.key,onWay,[&]{return onWay?0u:v.at.district(p,78.,877u,homeOf(h));});
        if(!own&&!pane)if(const double dust=v.at.shopList.dusty.empty()?0:.85*v.at.shopList.dustAt(p,n)){s.colour=s.colour*(1-dust)+P{.33,.31,.28}*dust;s.rough=s.rough+(.95-s.rough)*dust;s.metal=s.metal*(1-dust);}
        if(!own&&h.mat==Lamp&&((h.what&&h.what->kind==Cylinder)?true:!ShopFronts::on()?dark(v):dark(v)?v.at.shopList.burnsAt(p,v.hour):v.at.shopList.byDay(p,v.hour))){own=true;form.glow=v.at.tint(p,h.what?std::max({h.what->h.x,h.what->h.y,h.what->h.z}):0)*((h.what&&h.what->kind==Cylinder?double(peri::civ::lampvalue::tubeBrightness(float(peri::civ::lampvalue::workTube*(2*h.what->h.y/1.2)),float(h.what->h.x),float(2*h.what->h.y))):bodyUp(v,p)*Place::shining)*M_PI/250);if(pointing()&&v.kept&&h.what&&(pointing()==3||v.at.pointStore->ready))form.glow=form.glow*bodyShare(std::max({h.what->h.x,h.what->h.y,h.what->h.z}),t,r.pixel[i]);s.colour={.6,.6,.6};s.metal=0;}      // the body that gives the light
        if(glassT>0){const int how_=glassMirror();const double k=how_==0?glass::through(glassN.dot(d)):how_==3?0.:1-glassBoth(glassN.dot(d));s.colour=s.colour*k;form.glow=form.glow*k;}
        put(out.flat,v.at.outside(flat));put(out.normal,v.at.outside(n));put(out.colour,s.colour);put(out.glow,own?form.glow:P{0,0,0});
        if(!(out.bare[i]>0))out.bare[i]=own||!h.what?own?-0.f:0.f:-float(2*(h.what->h.x+h.what->h.y+h.what->h.z-std::min({h.what->h.x,h.what->h.y,h.what->h.z})-std::max({h.what->h.x,h.what->h.y,h.what->h.z})));      // see civ-city.hpp: people, vehicles, boats; how wide this piece is
        out.t[i]=float(t);out.rough[i]=float(s.rough);out.metal[i]=float(s.metal);out.height[i]=float(p.y+v.at.zero);
        out.lift[i]=float(lift+(v.test&1?.5:0));                      // test 1: the land's own shadow asked for half a metre higher
        if(hall)put(out.shift,v.at.outside(hall->at+hall->back({0,hall->tall/2,-hall->front-1})-p));
        static const bool cutLight=number("PERI_CIV_CUTLIGHT",0)!=0;
        if(cutLight){
            const Hollow* in=nullptr;if(!v.at.hollows.empty()){in=v.at.hollows.at(p);if(!in)in=v.at.hollows.at(p+flat*.3);}
            if(in){
                out.hall[i]=1;if(!hall)put(out.shift,v.at.outside(in->at+in->back({0,in->tall/2,-in->front-1})-p));
                for(int k=0;k<2;++k){                                       // from space to space along the sun's ray. Rock inside the halls has already been met by disc()
                    double s=0;const P o=v.at.hollows.at(p)?p:p+flat*.3;
                    for(int step=0;step<16;++step){const Hollow* q=v.at.hollows.at(o+v.sun[k]*s);if(!q)break;P m;bool open;s+=std::max(0.,q->leave(q->into(o+v.sun[k]*s),q->turn(v.sun[k]),-q->front,m,open))+.01;}
                    put(out.leave[k],v.at.outside(o+v.sun[k]*s-p));
                }
            }else if(!v.at.cuts.empty())for(const P& q:{p,p-flat*.3}){double over=-1e9;const double y=v.at.cut(q.x,q.z,&over);if(y<1e8&&q.y<over)out.dug[i]=1;}      // .3 m into the body: a wall stands on the very edge of its cut
        }
        if(pane){
            const double clear=glassMirror()?1-glassBoth(h.n.unit().dot(d)):1-(.08+.92*std::pow(1-std::min(1.,std::abs(n.dot(d))),5));put(out.glow,room.glow*(clear*M_PI/250));put(out.day,room.day*(clear*M_PI));
            static const bool paneLamp=number("PERI_CIV_PANELAMP",0)!=0;
            if(paneLamp&&!v.forms->light.empty()&&dark(v)&&room.day.x+room.day.y+room.day.z>0){const P l=lampsOn(v,p+flat*.02,flat)+(lampback::mode()?lampback::light(v,p,flat,t):P{0,0,0}),q=room.day*(clear*M_PI);out.glow[0][i]+=float(l.x*q.x);out.glow[1][i]+=float(l.y*q.y);out.glow[2][i]+=float(l.z*q.z);}
            for(int k=0;k<2;++k)if(room.sun[k].x+room.sun[k].y+room.sun[k].z>0){
                const P o=room.at[k]-h.local;put(out.sunIn[k],room.sun[k]*(clear*M_PI*disc(v,k,p+h.ax[0]*o.x+h.ax[1]*o.y+h.ax[2]*o.z+flat*.01,4)));
            }
            for(int k=0;k<2;++k)for(int b=0;b<room.bays;++b)if(const P& q=room.back[k][b];q.x>0){const auto turn_=[&](P o){return h.ax[0]*o.x+h.ax[1]*o.y+h.ax[2]*o.z;};if(const double free_=paneSun(v,k,p+turn_(room.mid[b]),turn_(room.rise),flat);free_>0){out.sunIn[k][0][i]+=float(q.x*clear*M_PI*free_);out.sunIn[k][1][i]+=float(q.y*clear*M_PI*free_);out.sunIn[k][2][i]+=float(q.z*clear*M_PI*free_);}}
        }
        {Span s_{spent.sun};
            out.main[i]=flat.dot(v.sun[0])>0?disc(v,0,from,v.rays):0.f;out.second[i]=flat.dot(v.sun[1])>0?disc(v,1,from,std::max(1,v.rays/2)):0.f;
            if(!own&&!plain()&&!thin&&!piece.isWood&&(!piece.isMetal||piece.use.as==metal::Ribbed))for(int k=0;k<2;++k)if(float& free=(k?out.second:out.main)[i];free>0){   // joints and ledges shade the wall they are part of
                const P s_=v.sun[k],in{s_.dot(h.ax[0]),s_.dot(h.ax[1]),s_.dot(h.ax[2])};
                free*=float(piece.isMetal?metal::lit(piece.body,h.local,h.ln.unit(),in,px,h.key,weather,piece.use):onWay&&(v.test&4||soil.kind)?1.:laid&&ground?square::lit(*ground,gx,gz,worn,in.x,in.z,in.y,px):laid?sett::lit(lane,spot.dot(plate->u),(spot-plate->c).dot(plate->w),in.dot(plate->u),in.dot(plate->w),in.dot(plate->v),px):onWay?way::lit(*plate,spot,h.ln.unit(),in,px,weather,paved):wall::lit(h.mat,h.local,h.ln.unit(),in,px,h.key,weather,cause));
            }
            const Edge e=!own&&h.what?roundedAt(*h.what,h.local,h.ln.unit(),px,radiusOf(h.mat,*h.what)):Edge{};out.share[i]=float(e.share);out.variance[i]=float(e.variance);
            if(e.share>0){
                const P g=e.normal+(s.normal-h.ln.unit());P m=(h.ax[0]*g.x+h.ax[1]*g.y+h.ax[2]*g.z).unit();if(m.dot(d)>-.001)m=(m-d*(m.dot(d)+.001)).unit();put(out.edge,v.at.outside(m));
                for(int k=0;k<2;++k)(k?out.edgeSecond:out.edgeMain)[i]=m.dot(v.sun[k])<=0?0.f:flat.dot(v.sun[k])>0?(k?out.second:out.main)[i]:disc(v,k,p+(flat+m)*.006,k?std::max(1,v.rays/2):v.rays);
            }}
        // Sun on the other face of a cloth comes through and is scattered: the underside of an awning glows.
        if(thin){const P other=p-flat*(veil.thick+.004);for(int k=0;k<2;++k)if(const double z=-flat.dot(v.sun[k]);z>0)put(out.sunIn[k],veil.r.through*(z*disc(v,k,other,k?std::max(1,v.rays/2):v.rays)));}
        {Span s_{spent.sky};
            const P side=(std::abs(flat.y)<.9?P{0,1,0}:P{1,0,0}).cross(flat).unit(),over=flat.cross(side);double j1,j2;turns(v,v.cellOf(d),j1,j2);
            Gathered sky_;sky_.seen=1;sky_.toward=flat*(2/3.);if(store&&!own&&!hall){later|=1u<<i;const double q[3]={p.x,p.y,p.z},m[3]={flat.x,flat.y,flat.z};for(int c=0;c<3;++c)at[c][i]=float(q[c]),up[c][i]=float(m[c]);away_[i]=float(t);}else if(v.open)sky_=evened(v,d,p,flat);
            out.mirror[i]=float(sky_.seen);
            // Smooth things show the real street, not only the sky. Duller ones keep the mean over the half space.
            if(s.rough<.3){
                P away=(d-n*(2*n.dot(d))).unit();if(away.dot(flat)<.01)away=(away+flat*(.01-away.dot(flat))).unit();P sky{0,0,0},suns[2]{{0,0,0},{0,0,0}};
                out.mirror[i]=look(v,j1,j2,from,away,v.reach,r.pixel[i],0,sky,suns,nullptr,nullptr,std::max(1,calm(1)))?1.f:0.f;put(out.mirrorAround,sky);for(int k=0;k<2;++k)put(out.mirrorLit[k],suns[k]);
            }
            // At night the mirror also shows what shines by itself and what stands under lamps. Wet stone does so up to a much duller finish, less and less.
            if(const double most=onWay&&paved.water>0?.62:.3;s.rough<most&&dark(v)&&number_("PERI_CIV_NIGHT",1)){
                const P l=mirroredNight(v,from,d,n,flat,s.colour,s.metal,std::max(.02,double(s.rough)),r.pixel[i],t)*std::min(1.,(most-s.rough)/(most>.5?.14:.05));out.glow[0][i]+=float(l.x);out.glow[1][i]+=float(l.y);out.glow[2][i]+=float(l.z);}
            // Bare metal has no matt light and the renderer gives it none from lamps: a dull sheet under a lamp was black. Its broad sheen, where the mirror above ends.
            if(s.metal>.05&&s.rough>.25&&!v.forms->light.empty()&&dark(v)&&number_("PERI_CIV_NIGHT",1)){
                const P l=glossOf(v,from,d,n,flat,s.colour,s.rough)*(s.metal*std::min(1.,(s.rough-.25)/.05));out.glow[0][i]+=float(l.x);out.glow[1][i]+=float(l.y);out.glow[2][i]+=float(l.z);}
            if(lampback::mode()&&!own&&!pane&&!hall&&s.metal<.99&&dark(v)&&!v.forms->light.empty()){const P l=lampback::light(v,p,flat,t)*(1-s.metal);out.glow[0][i]+=float(l.x*s.colour.x);out.glow[1][i]+=float(l.y*s.colour.y);out.glow[2][i]+=float(l.z*s.colour.z);}      // PERI_CIV_LAMPBACK
            if((own&&form.pane)||glassT>0){
                if(glassT>0){form.paneT=glassT;form.paneN=glassN;}P g=form.paneN;if(g.dot(d)>0)g=g*-1.;const P at=v.eye+d*form.paneT+g*.004;P none{0,0,0},no[2]{{0,0,0},{0,0,0}};
                out.pane[i]=1;out.paneT[i]=float(form.paneT);put(out.paneN,v.at.outside(g));
                out.paneMain[i]=g.dot(v.sun[0])>0?disc(v,0,at,v.rays):0.f;out.paneSecond[i]=g.dot(v.sun[1])>0?disc(v,1,at,std::max(1,v.rays/2)):0.f;
                out.paneMirror[i]=look(v,j1,j2,at,(d-g*(2*g.dot(d))).unit(),v.reach,r.pixel[i],0,none,no,nullptr,nullptr,glassMirror()>0?glassSpread():1)?1.f:0.f;const bool walls_=glassMirror()>0;put(out.paneAround,walls_?none:P{0,0,0});for(int k=0;k<2;++k)put(out.paneLit[k],walls_?no[k]:P{0,0,0});       // a wall mirrored in this glass stays black for now
            }
            out.sky[i]=float(sky_.seen);
            {const double u=sky_.up[1],l=sky_.down[1],both=u+l>0?(sky_.up[0]+sky_.down[0])/(u+l):sky_.seen;      // no ray that way: the joint opening
                out.skySeen[i]=float(u>0?sky_.up[0]/u:both);out.landSeen[i]=float(l>0?sky_.down[0]/l:both);}
#ifdef CIV_HITS_TOWARD
            put(out.toward,v.at.outside(sky_.toward));
#endif
            if(thin){                                               // sky on the other face of a cloth
                const P other=p-flat*(veil.thick+.004);const int m_=calm(4)?std::max(16,calm(4)):8;if(calm(4))j1=.5,j2=0;int free=0;for(int j=0;j<m_;++j){const double b=(m_==8?.7854*j:.8*j)+.4+6.2831853*j2,r=std::sqrt((j+j1)/m_),z=std::sqrt(1-r*r);free+=!blocked(v,other,flat*-z+side*(r*std::cos(b*3))+over*(r*std::sin(b*3)),40);}
                put(out.beyond,veil.r.through*(free/double(m_)));
            }
            put(out.around,sky_.around);put(out.aroundLand,sky_.aroundLand);for(int k=0;k<2;++k)put(out.bounce[k],sky_.back[k]);}
        all|=1u<<i;
    }
    if(later){
        Span s{spent.stored};alignas(64) float sky[most]{},round[3][most]{},back[2][3][most]{};const float *P_[3]={at[0],at[1],at[2]},*N_[3]={up[0],up[1],up[2]};float *A[3]={round[0],round[1],round[2]},*B[2][3]={{back[0][0],back[0][1],back[0][2]},{back[1][0],back[1][1],back[1][2]}};
#ifdef CIV_HITS_TOWARD
        alignas(64) float open_[3][most]{};float* T[3]={open_[0],open_[1],open_[2]};peri::civ::SkyBake::read(*store,P_,N_,away_,lanes,later,sky,A,B,T);
        for(int i=0;i<lanes;++i)if(later>>i&1){const P q=v.at.outside({open_[0][i],open_[1][i],open_[2][i]});out.toward[0][i]=float(q.x);out.toward[1][i]=float(q.y);out.toward[2][i]=float(q.z);}
#else
        peri::civ::SkyBake::read(*store,P_,N_,away_,lanes,later,sky,A,B);
#endif
        for(int i=0;i<lanes;++i)if(later>>i&1){out.sky[i]=out.skySeen[i]=out.landSeen[i]=sky[i];if(!(out.rough[i]<.3f))out.mirror[i]=sky[i];for(int c=0;c<3;++c){out.around[c][i]=round[c][i];for(int k=0;k<2;++k)out.bounce[k][c][i]=back[k][c][i];}}
    }
    return all;
}
int veils(const View& v,const Rays& r,int lanes,Veil out[veilsMost]){dusk::shared().set(v.lampsNow);
    int used=0;if(v.forms->empty())return 0;
    for(int i=0;i<lanes;++i){
        if(!(r.far[i]>.05f))continue;const P d=v.at.inside({r.d[0][i],r.d[1][i],r.d[2][i]});FormVeil all[veilsMost];int n=0;const double far=std::min(double(r.far[i]),longest());
        v.forms->walk(v.eye,d,.02,far,[&](const Posed& q){
            const P a=q.into(v.eye-q.at),b=q.into(d);FormVeil one[veilsMost];if(!q.near(a,b,.02,far))return false;
            const int m=q.form->veils(a,b,.02,far,r.pixel[i],one,veilsMost);
            for(int j=0;j<m;++j){one[j].flat=q.back(one[j].flat);int at=n<veilsMost?n++:veilsMost-1;if(at==veilsMost-1&&n==veilsMost&&all[at].share>0&&all[at].t<=one[j].t)continue;      // more than fit: the farthest goes
                while(at>0&&all[at-1].t>one[j].t){all[at]=all[at-1];--at;}all[at]=one[j];}
            return false;
        });
        for(int k=0;k<n;++k){
            const FormVeil& f=all[n-1-k];if(k>=used){for(int j=0;j<most;++j){out[k].share[j]=out[k].metal[j]=out[k].main[j]=out[k].second[j]=0;out[k].t[j]=100;out[k].rough[j]=1;out[k].height[j]=7790;for(int c=0;c<3;++c)out[k].flat[c][j]=c==1,out[k].colour[c][j]=out[k].glow[c][j]=0;}used=k+1;}
            P m=f.flat;if(m.dot(d)>0)m=m*-1.;const P w=v.at.outside(m),p=v.eye+d*f.t,from=p+m*.004;const double cs[3]={f.colour.x,f.colour.y,f.colour.z},g[3]={f.glow.x,f.glow.y,f.glow.z},ws[3]={w.x,w.y,w.z};
            out[k].t[i]=float(f.t);out[k].share[i]=float(f.share);out[k].rough[i]=float(f.rough);out[k].metal[i]=float(f.metal);out[k].height[i]=float(p.y+v.at.zero);for(int c=0;c<3;++c)out[k].flat[c][i]=float(ws[c]),out[k].colour[c][i]=float(cs[c]),out[k].glow[c][i]=float(g[c]);
            out[k].main[i]=m.dot(v.sun[0])>0?disc(v,0,from,1):0.f;out[k].second[i]=m.dot(v.sun[1])>0?disc(v,1,from,1):0.f;
        }
    }
    return used;
}
void shadow(const View& v,const Rays& r,int lanes,unsigned which,float a[],float b[]){dusk::shared().set(v.lampsNow);
    float* to[2]={a,b};Span s{spent.land};
    for(int i=0;i<lanes;++i){
        a[i]=b[i]=1;if(!(which>>i&1)||!(r.far[i]>0)||r.far[i]>1e9f||v.reach<2*r.far[i]*r.pixel[i])continue;      // the whole city under two pixels
        const P p=v.eye+v.at.inside({r.d[0][i],r.d[1][i],r.d[2][i]})*double(r.far[i])+P{0,.02+2e-7*r.far[i]+.5*r.far[i]*r.pixel[i],0};
        for(int k=0;k<2;++k)if(v.sun[k].y>-.05)to[k][i]=discLand(v,k,p,k?std::max(1,v.rays/2):v.rays);
        if(!v.at.kinds.empty()&&(a[i]<1||b[i]<1)){                  // land just under an unpaved way shows through its edge: it is as bright as the way above it
            Found g;g.t=1.2;if(v.at.trace(p+P{0,1.2,0},{0,-1,0},1e-3,g)&&g.what)if(const Place::Paved* w=v.at.ground(g.what);w&&w->kind){
                const P q=p+P{0,1.2-g.t+.006,0};for(int k=0;k<2;++k)if(v.sun[k].y>-.05)to[k][i]=discLand(v,k,q,k?std::max(1,v.rays/2):v.rays);}
        }
    }
}
bool touch(const double a[3],const double b[3],double far,double& t,double normal[3],bool& holds){
    const Place& p=place();const P d=p.inside(P{b[0],b[1],b[2]});Found h;h.t=far;
    if(!p.trace(p.inside(P{a[0],a[1],a[2]}-p.origin),d,1e-3,h))return false;
    P n=h.n;if(n.dot(d)>0)n=n*-1.;const P w=p.outside(n);t=h.t;normal[0]=w.x;normal[1]=w.y;normal[2]=w.z;holds=false;
    for(int m:{Lime,Sand,Rock,Ashlar,Granite,Ochre,Rose,Pale,Sage,Brick,Concrete,White,Plaster,Earth,Clay,Bone,Tuff,Cast,Sinter,Timber})holds|=h.mat==m;
    return true;
}
unsigned blocked(const Probe& q,int count){
    const Place& p=place();unsigned bits=0;
    for(int i=0;i<count;++i){Found h;h.t=q.far[i];if(p.trace({q.o[0][i],q.o[1][i],q.o[2][i]},{q.d[0][i],q.d[1][i],q.d[2][i]},1e-3,h,true))bits|=1u<<i;}
    return bits;
}
unsigned nearest(const Probe& q,int count,float t[],float normal[3][most],int material[]){
    const Place& p=place();unsigned bits=0;
    for(int i=0;i<count;++i){
        const P d{q.d[0][i],q.d[1][i],q.d[2][i]};Found h;h.t=q.far[i];if(!p.trace({q.o[0][i],q.o[1][i],q.o[2][i]},d,1e-3,h))continue;
        const P n=h.n.dot(d)>0?h.n*-1.:h.n;bits|=1u<<i;t[i]=float(h.t);normal[0][i]=float(n.x);normal[1][i]=float(n.y);normal[2][i]=float(n.z);material[i]=h.mat;
    }
    return bits;
}
int lamps(const View& v,const LampSpot*& first){first=v.forms->light.data();return int(v.forms->light.size());}
#define CIV_POINT_DUSK 1
#include "civ-points-draw.hpp"
bool air(const View& v,const Rays& r,int lanes,float add[3][most]){dusk::shared().set(v.lampsNow);
#ifdef CIV_GLOW
    bool any=false;if(!v.shine||v.shine->empty())return false;
    for(int i=0;i<lanes;++i){const P d=v.at.inside({r.d[0][i],r.d[1][i],r.d[2][i]});const P sum=v.shine->light(d,r.far[i],r.pixel[i]);
        add[0][i]=float(sum.x);add[1][i]=float(sum.y);add[2][i]=float(sum.z);any|=sum.x+sum.y+sum.z>0;}
    return any;
#else
    return false;
#endif
}
Chart chart(const View& v){
    Chart c{{v.eye.x,v.eye.y,v.eye.z}};const P* axis[3]={&v.at.east,&v.at.up,&v.at.north};float* to[3]={c.east,c.up,c.north};for(int k=0;k<3;++k){to[k][0]=float(axis[k]->x);to[k][1]=float(axis[k]->y);to[k][2]=float(axis[k]->z);}return c;
}
unsigned blocked(const View& v,const Probe& q,int count){dusk::shared().set(v.lampsNow);
    unsigned bits=0;for(int i=0;i<count;++i)if(q.far[i]>.002f&&blocked(v,P{q.o[0][i],q.o[1][i],q.o[2][i]},P{q.d[0][i],q.d[1][i],q.d[2][i]},double(q.far[i])))bits|=1u<<i;return bits;
}
void shaded(const View& v,const Probe& q,float radius,int count,float hidden[]){dusk::shared().set(v.lampsNow);
    static const double clear=number("PERI_CIV_CLEAR",0)*.01;      // a test only: what stands within so many cm of a lamp throws no shadow
    for(int i=0;i<count;++i){
        hidden[i]=0;if(!(q.far[i]>.002f))continue;
        const P o{q.o[0][i],q.o[1][i],q.o[2][i]},d{q.d[0][i],q.d[1][i],q.d[2][i]},a=(std::abs(d.y)<.9?P{0,1,0}:P{1,0,0}).cross(d).unit(),b=d.cross(a);const double far=q.far[i];
        const auto shut=[&](double r,double turn){const P to=d*far+a*(r*std::cos(turn))+b*(r*std::sin(turn));const double l=to.size();return l>clear&&blocked(v,o,to*(1/l),l-clear);};
        int n=0;for(int j=0;j<6;++j)n+=shut(radius*.95,1.0471976*j+.3);const bool middle=shut(0,0);      // rim and middle first: most points see all of it or nothing
        if((n==0&&!middle)||(n==6&&middle)){hidden[i]=middle;continue;}
        n=0;for(int j=0;j<32;++j)n+=shut(radius*std::sqrt((j+.5)/32),2.399963*j);hidden[i]=n/32.f;
    }
}
// PERI_CIV_LAMPRAY=0: every ray through the whole tree, as before. PERI_CIV_LAMPTEST=1: both ways for every lamp, counts any difference (slow).
struct LampTest {std::atomic<long long> asked{0},wrong{0},hint{0};~LampTest(){if(asked)std::fprintf(stderr,"LAMPTEST: %lld lamps asked both ways, %lld answers differ, %lld settled by the remembered body\n",asked.load(),wrong.load(),hint.load());}};
static LampTest lampTest;
#ifdef CIV_LAMPCOUNT
#define LAMP_COUNTS(X) X(calls)X(rays)X(packets)X(open)X(closed)X(shutRays)X(noted)X(house)X(boxes)X(trees)X(found)X(single)X(singleHit)X(discs)
struct LampCount {
#define X(n) std::atomic<long long> n{0};
    LAMP_COUNTS(X)
#undef X
    ~LampCount(){if(!calls)return;std::fprintf(stderr,"LAMPCOUNT:");
#define X(n) std::fprintf(stderr," " #n " %lld",n.load());
    LAMP_COUNTS(X)
#undef X
    std::fprintf(stderr,"\n");}};
static LampCount lampCount;
struct LampKinds {std::mutex gate;std::map<std::string,std::array<long long,2>> all;~LampKinds(){for(const auto& q:all)std::fprintf(stderr,"LAMPKIND: %s asked %lld hit %lld\n",q.first.c_str(),q.second[0],q.second[1]);}};
static LampKinds lampKinds;
struct LampKindsHere {std::unordered_map<const std::type_info*,std::array<long long,2>> all;~LampKindsHere(){std::lock_guard<std::mutex> hold(lampKinds.gate);for(const auto& q:all){auto& to=lampKinds.all[q.first->name()];to[0]+=q.second[0];to[1]+=q.second[1];}}};
static void lampKind(const Form* f,bool hit){static thread_local LampKindsHere here;auto& q=here.all[&typeid(*f)];++q[0];q[1]+=hit;}
#define LAMPKIND(f,s) lampKind(f,s)
#define LAMPCOUNT(n,k) lampCount.n.fetch_add(k,std::memory_order_relaxed)
#else
#define LAMPCOUNT(n,k) ((void)0)
#define LAMPKIND(f,s) ((void)0)
#endif
struct Laid {alignas(64) double x[8],y[8],z[8];void to(lampray::Rays8& r)const{std::memcpy(&r.x,x,64);std::memcpy(&r.y,y,64);std::memcpy(&r.z,z,64);}};      // eight rays as plain numbers, then into the registers in one go
void lampShade(const View& v,const Probe& all_,float radius,int count,const float live[],int lamp,float hidden[]){dusk::shared().set(v.lampsNow);
    Probe cut_;const Probe* use_=&all_;      // the ray ends outside the hood (put-hoodend.py); only where it really goes to this lamp
    if(lamp>=0&&size_t(lamp)<v.forms->light.size()){const LampSpot& l=v.forms->light[size_t(lamp)];if(const double out=hoodOut(l);out>0){cut_=all_;use_=&cut_;const double near_=l.size+.15;
        for(int i=0;i<count;++i)if(cut_.far[i]>.002f){const double x=all_.o[0][i]+all_.d[0][i]*double(all_.far[i])-l.at[0],y=all_.o[1][i]+all_.d[1][i]*double(all_.far[i])-l.at[1],z=all_.o[2][i]+all_.d[2][i]*double(all_.far[i])-l.at[2];if(x*x+y*y+z*z<near_*near_)cut_.far[i]=float(std::max(0.,all_.far[i]-out));}}}
    const Probe& q=*use_;
    static const bool fast=number("PERI_CIV_LAMPRAY",0)!=0&&number("PERI_CIV_CLEAR",0)==0,test=number("PERI_CIV_LAMPTEST",0)!=0;
    const auto old=[&](float* to){Probe w=q,s=q;bool full=false;for(int i=0;i<count;++i){if(live[i]>.75f){w.far[i]=0;full=true;}else{s.far[i]=0;if(!(live[i]>0))w.far[i]=0;}}
        if(full)shaded(v,s,radius,count,to);else for(int i=0;i<count;++i)to[i]=0;const unsigned bits=blocked(v,w,count);for(int i=0;i<count;++i)if(w.far[i]>0)to[i]=bits>>i&1;};
    if(!fast){old(hidden);return;}
    struct Turn {double c[6],s[6],C[32],S[32],R[32];Turn(){for(int j=0;j<6;++j)c[j]=std::cos(1.0471976*j+.3),s[j]=std::sin(1.0471976*j+.3);for(int j=0;j<32;++j)C[j]=std::cos(2.399963*j),S[j]=std::sin(2.399963*j),R[j]=std::sqrt((j+.5)/32);}};
    static const Turn turn;const auto& f=v.at.kit.lib.f;auto& note=lampray::memory().of(&f,std::max(0,lamp));if(note.lamp!=lamp){note.lamp=lamp;note.body.what=nullptr;note.form=-1;}
    const auto beyond=[&](P o,P d,double far){                      // rock round the halls, and forms: ray by ray as before
        if(!v.at.hollows.empty()){Found g;g.t=far;if(v.at.hollows.rock(o,d,1e-3,g))return true;}
        return !v.forms->empty()&&v.forms->walk(o,d,1e-3,far,[&](const Posed& e){const P a=e.into(o-e.at),b=e.into(d);return e.near(a,b,1e-3,far)&&e.form->blocks(a,b,1e-3,far,0);});};
    // Forms may remember their last ray (the beds keep a horizon for rays close together), so they are asked in the old order: first all full discs, rim before middle, then the single rays.
#ifdef CIV_BEDFORGET
    if(test)beds::forget();
#endif
    for(int i=0;i<count;++i)hidden[i]=0;
    // 3: the moving forms are looked up once for eight rays; then each ray asks those it meets, in the order of beyond()
    constexpr int crowdMost=96;int seen[crowdMost];unsigned char asks[crowdMost];int near_=0;
    const auto rock=[&](P o,P d,double far){if(v.at.hollows.empty())return false;Found g;g.t=far;return v.at.hollows.rock(o,d,1e-3,g);};
    const auto rest=[&](int j,P o,P d,double far){if(near_<0)return beyond(o,d,far);if(rock(o,d,far))return true;for(int k=0;k<near_;++k)if(asks[k]>>j&1){const Posed& e=v.forms->all[size_t(seen[k])];if(e.form->blocks(e.into(o-e.at),e.into(d),1e-3,far,0))return true;}return false;};
    // PERI_CIV_LAMPFORM: the form that hid this lamp last is asked first, and forms made of solids answer eight rays in one go. Which rays are shut does not depend on the order.
    static const bool together=lampray::formOn(),whole=number("PERI_CIV_RAYFILL",0)!=0;LAMPCOUNT(calls,1);
    const auto formShut=[&](const Posed& e,const lampray::Rays8& o8,const lampray::Rays8& d8,const lampray::V8& far8,unsigned want){       // e.form->solids() is there
        lampray::Rays8 a8,b8;if(whole){const lampray::V8 x=o8.x-e.at.x,y=o8.y-e.at.y,z=o8.z-e.at.z;a8.x=x*e.c-z*e.s;a8.y=y;a8.z=x*e.s+z*e.c;b8.x=d8.x*e.c-d8.z*e.s;b8.y=d8.y;b8.z=d8.x*e.s+d8.z*e.c;}else for(int j=0;j<8;++j){const P a=e.into(P{o8.x[j],o8.y[j],o8.z[j]}-e.at),b=e.into(P{d8.x[j],d8.y[j],d8.z[j]});a8.x[j]=a.x;a8.y[j]=a.y;a8.z[j]=a.z;b8.x[j]=b.x;b8.y[j]=b.y;b8.z[j]=b.z;}
        unsigned shut=lampray::Wide::get().tree(*e.form->solids(),a8,b8,far8,want);LAMPCOUNT(trees,1);
        for(int j=0;j<8;++j)if((want&~shut)>>j&1)if(e.form->others({a8.x[j],a8.y[j],a8.z[j]},{b8.x[j],b8.y[j],b8.z[j]},1e-3,far8[j]))shut|=1u<<j;return shut;};
    const auto remembered=[&](const lampray::Rays8& o8,const lampray::Rays8& d8,const lampray::V8& far8,unsigned want){
        if(note.form<0||size_t(note.form)>=v.forms->all.size())return 0u;const Posed& e=v.forms->all[size_t(note.form)];if(!e.form->solids())return 0u;const unsigned s=formShut(e,o8,d8,far8,want);LAMPCOUNT(noted,__builtin_popcount(s));return s;};
    // PERI_CIV_CROWDONCE: the moving forms any ray of this call can meet, looked up when first needed. -2: not yet, -1: too many, so every group looks for itself as before.
    static const bool onlyOnce=number("PERI_CIV_CROWDONCE",0)!=0;int near8[crowdMost],nears=-2;
    const auto lookUp=[&]{P ol{1e30,1e30,1e30},oh{-1e30,-1e30,-1e30},el=ol,eh=oh;for(int i=0;i<count;++i)if(live[i]>0&&q.far[i]>.002f){const double far=q.far[i];const P o{q.o[0][i],q.o[1][i],q.o[2][i]},e{o.x+q.d[0][i]*far,o.y+q.d[1][i]*far,o.z+q.d[2][i]*far};
            ol={std::min(ol.x,o.x),std::min(ol.y,o.y),std::min(ol.z,o.z)};oh={std::max(oh.x,o.x),std::max(oh.y,o.y),std::max(oh.z,o.z)};el={std::min(el.x,e.x),std::min(el.y,e.y),std::min(el.z,e.z)};eh={std::max(eh.x,e.x),std::max(eh.y,e.y),std::max(eh.z,e.z)};}
        const double m=.005,k=radius*1.01+m;return lampray::corridor(*v.forms,ol-P{m,m,m},oh+P{m,m,m},el-P{k,k,k},eh+P{k,k,k},near8,crowdMost);};
    // All moving forms and the rock, for the rays `want`.
    const auto crowdShut=[&](const lampray::Rays8& o8,const lampray::Rays8& d8,const lampray::V8& far8,unsigned want,int first){
        unsigned shut=0;if(v.forms->empty()&&v.at.hollows.empty())return shut;const auto ray=[&](int j,P& o,P& d){o={o8.x[j],o8.y[j],o8.z[j]};d={d8.x[j],d8.y[j],d8.z[j]};};P o,d;
        if(onlyOnce&&nears==-2)nears=lookUp();
        const int near=onlyOnce&&nears>=0?lampray::crowdOf(*v.forms,near8,nears,o8,d8,far8,want,seen,asks,crowdMost):lampray::crowd8(*v.forms,o8,d8,far8,want,seen,asks,crowdMost);LAMPCOUNT(boxes,near);
        if(onlyOnce&&!near&&v.at.hollows.empty())return shut;
        if(near<0){for(int j=0;j<8;++j)if(want>>j&1){ray(j,o,d);if(beyond(o,d,far8[j]))shut|=1u<<j;}return shut;}
        for(int k=0;k<near;++k){const unsigned ask=asks[k]&want&~shut;const Posed& e=v.forms->all[size_t(seen[k])];if(!ask||!e.form->solids())continue;const unsigned s=formShut(e,o8,d8,far8,ask);if(s){shut|=s;note.form=seen[k];LAMPCOUNT(found,__builtin_popcount(s));}}
        for(int n=0;n<8;++n){const int j=(n+first)%8;if(!((want&~shut)>>j&1))continue;ray(j,o,d);bool s=rock(o,d,far8[j]);
            for(int k=0;k<near&&!s;++k)if(asks[k]>>j&1){const Posed& e=v.forms->all[size_t(seen[k])];if(!e.form->solids()){LAMPCOUNT(single,1);s=e.form->blocks(e.into(o-e.at),e.into(d),1e-3,far8[j],0);if(s)LAMPCOUNT(singleHit,1);LAMPKIND(e.form.get(),s);}}
            if(s)shut|=1u<<j;}
        return shut;};
    static const int wide=int(number("PERI_CIV_LAMPWIDE",0));           // 1: one body, all rays of a point side by side (civ-lampwide.hpp). 2: the single rays of up to eight pixels together too
    for(int pass=0;pass<2;++pass){
      if(pass&&wide>1){                                                 // all lanes with a single ray
        const auto& W=lampray::Wide::get();for(int g=0;g<count;g+=8){lampray::Rays8 o8{},d8{};lampray::V8 far8{};unsigned want=0;const int most_=std::min(8,count-g);
            if(whole){for(int j=0;j<most_;++j){const int i=g+j;want|=unsigned(live[i]>0&&q.far[i]>.002f&&!(live[i]>.75f))<<j;}if(!want)continue;
                const auto row=[&](const auto* r)__attribute__((always_inline)){r+=g;if(most_==8)return lampray::V8{double(r[0]),double(r[1]),double(r[2]),double(r[3]),double(r[4]),double(r[5]),double(r[6]),double(r[7])};const auto k=[&](int j){return double(r[j<most_?j:0]);};return lampray::V8{k(0),k(1),k(2),k(3),k(4),k(5),k(6),k(7)};};
                o8.x=row(q.o[0]);o8.y=row(q.o[1]);o8.z=row(q.o[2]);d8.x=row(q.d[0]);d8.y=row(q.d[1]);d8.z=row(q.d[2]);far8=row(q.far);}
            else for(int j=0;j<most_;++j){const int i=g+j;if(live[i]>0&&q.far[i]>.002f&&!(live[i]>.75f))want|=1u<<j;}
            if(!want)continue;
            {Laid a_,b_;alignas(64) double l_[8];if(most_==8)for(int j=0;j<8;++j){a_.x[j]=q.o[0][g+j];a_.y[j]=q.o[1][g+j];a_.z[j]=q.o[2][g+j];b_.x[j]=q.d[0][g+j];b_.y[j]=q.d[1][g+j];b_.z[j]=q.d[2][g+j];l_[j]=q.far[g+j];}
             else for(int j=0;j<8;++j){const int i=g+(j<most_?j:0);a_.x[j]=q.o[0][i];a_.y[j]=q.o[1][i];a_.z[j]=q.o[2][i];b_.x[j]=q.d[0][i];b_.y[j]=q.d[1][i];b_.z[j]=q.d[2][i];l_[j]=q.far[i];}
             a_.to(o8);b_.to(d8);std::memcpy(&far8,l_,64);}
           bool deeper=false;
            if(together){
                unsigned shut=remembered(o8,d8,far8,want);if(const unsigned left=want&~shut){const unsigned s=W.many(f,v.at.root,o8,d8,far8,left,note.body,deeper);if(s)note.form=-1;shut|=s;LAMPCOUNT(house,__builtin_popcount(s));}
                if(const unsigned left=want&~shut;left&&!deeper)shut|=crowdShut(o8,d8,far8,left,0);
                LAMPCOUNT(rays,__builtin_popcount(want));LAMPCOUNT(packets,1);LAMPCOUNT(open,shut==0);LAMPCOUNT(closed,shut==want);LAMPCOUNT(shutRays,__builtin_popcount(shut));
                for(int j=0;j<most_;++j)if(want>>j&1)hidden[g+j]=deeper&&!(shut>>j&1)?-1.f:float(shut>>j&1);
                continue;}
            const unsigned shut=W.many(f,v.at.root,o8,d8,far8,want,note.body,deeper);
            near_=wide>2?lampray::crowd8(*v.forms,o8,d8,far8,want&~shut,seen,asks,crowdMost):-1;
            for(int j=0;j<most_;++j)if(want>>j&1){const int i=g+j;if(deeper&&!(shut>>j&1)){hidden[i]=-1;continue;}hidden[i]=(shut>>j&1)||rest(j,{q.o[0][i],q.o[1][i],q.o[2][i]},{q.d[0][i],q.d[1][i],q.d[2][i]},double(q.far[i]));}}
        break;
      }
      for(int i=0;i<count;++i){
        if(!(live[i]>0)||!(q.far[i]>.002f)||(live[i]>.75f)==(pass==1))continue;
        const P o{q.o[0][i],q.o[1][i],q.o[2][i]},d{q.d[0][i],q.d[1][i],q.d[2][i]};const double far=q.far[i];const bool one=!(live[i]>.75f);
        lampray::Cone cone(f);P way[lampray::RAYS],a,b;const auto aim=[&](double r,double c,double s,double& l){const P to=d*far+a*(r*c)+b*(r*s);l=to.size();return to*(1/l);};
        const auto aim8=[&](const lampray::V8& r,const lampray::V8& c,const lampray::V8& s,lampray::Rays8& to,lampray::V8& l)__attribute__((always_inline)){const lampray::V8 u=r*c,w=r*s,x=d.x*far+a.x*u+b.x*w,y=d.y*far+a.y*u+b.y*w,z=d.z*far+a.z*u+b.z*w;l=__builtin_elementwise_sqrt(x*x+y*y+z*z);const lampray::V8 k=1/l;to.x=x*k;to.y=y*k;to.z=z*k;};
        if(one){cone.rays=1;way[0]=d;cone.far[0]=far;}      // as blocked(): the direction as it came
        else{a=(std::abs(d.y)<.9?P{0,1,0}:P{1,0,0}).cross(d).unit();b=d.cross(a);cone.rays=7;cone.list=true;if(!(whole&&together&&wide>0)){way[0]=aim(0,1,0,cone.far[0]);for(int j=0;j<6;++j)way[j+1]=aim(radius*.95,turn.c[j],turn.s[j],cone.far[j+1]);}}
        if(wide>0&&!one){
            const auto& W=lampray::Wide::get();lampray::Rays8 rays;lampray::V8 far8;const bool rows=whole&&together;
            if(rows){const double r=radius*.95;const auto& C=turn.c;const auto& S=turn.s;aim8(lampray::V8{0.,r,r,r,r,r,r,0.},lampray::V8{1.,C[0],C[1],C[2],C[3],C[4],C[5],1.},lampray::V8{0.,S[0],S[1],S[2],S[3],S[4],S[5],0.},rays,far8);}
            else {Laid a_;alignas(64) double l_[8];for(int j=0;j<8;++j){const int k=j<7?j:0;a_.x[j]=way[k].x;a_.y[j]=way[k].y;a_.z[j]=way[k].z;l_[j]=cone.far[k];}a_.to(rays);std::memcpy(&far8,l_,64);}
            unsigned shut=0;bool known=false,over=false,deeper=false;int count_=0;W.disc(f,v.at.root,o,rays,far8,radius*1.001+1e-6,note.body,cone.found,count_,shut,known,over,deeper);if(known&&test)++lampTest.hint;
            if(deeper){hidden[i]=-1;continue;}
            const auto all8=[&](P e){lampray::Rays8 to;if(whole){to.x=lampray::same8(e.x);to.y=lampray::same8(e.y);to.z=lampray::same8(e.z);}else for(int j=0;j<8;++j)to.x[j]=e.x,to.y[j]=e.y,to.z[j]=e.z;return to;};LAMPCOUNT(discs,1);
            if(together){if(127&~shut)shut|=crowdShut(all8(o),rays,far8,127&~shut,1);}
            else{near_=wide>2?lampray::crowd8(*v.forms,o,rays,far8,127&~shut,seen,asks,crowdMost):-1;for(int n=1;n<=7;++n){const int j=n%7;if(!(shut>>j&1)&&rest(j,o,way[j],cone.far[j]))shut|=1u<<j;}}
            if(shut==0||shut==127){hidden[i]=float(shut&1);continue;}
            int n=0;for(int g=0;g<32;g+=8){P to[8];double l[8];
                if(rows&&!over){lampray::V8 R,C,S;__builtin_memcpy(&R,turn.R+g,64);__builtin_memcpy(&C,turn.C+g,64);__builtin_memcpy(&S,turn.S+g,64);aim8(double(radius)*R,C,S,rays,far8);}
                else {Laid a_;for(int j=0;j<8;++j){to[j]=aim(radius*turn.R[g+j],turn.C[g+j],turn.S[g+j],l[j]);a_.x[j]=to[j].x;a_.y[j]=to[j].y;a_.z[j]=to[j].z;}a_.to(rays);std::memcpy(&far8,l,64);}
                const unsigned s=over?0:W.edge(cone.found,count_,o,rays,far8);if(together&&!over){n+=__builtin_popcount(s|(s==255?0u:crowdShut(all8(o),rays,far8,255&~s,0)));continue;}
                near_=wide>2&&!over?lampray::crowd8(*v.forms,o,rays,far8,255&~s,seen,asks,crowdMost):-1;for(int j=0;j<8;++j)n+=over?blocked(v,o,to[j],l[j]):(s>>j&1)||rest(j,o,to[j],l[j]);}
            hidden[i]=n/32.f;continue;
        }
        if(note.body.what)for(int j=0;j<cone.rays;++j)if(lampray::hits(note.body,o,way[j],cone.far[j]))cone.shut|=1u<<j;
        const bool known=cone.shut==cone.all();if(known&&test)++lampTest.hint;
        if(!known){cone.walk(v.at.root,o,way,one?0.:radius*1.001+1e-6,0);if(cone.last.what)note.body=cone.last;}
        if(cone.deeper){hidden[i]=-1;continue;}
        for(int n=1;n<=cone.rays;++n){const int j=n%cone.rays;if(!(cone.shut>>j&1)&&beyond(o,way[j],cone.far[j]))cone.shut|=1u<<j;}
        if(one||cone.shut==0||cone.shut==cone.all()){hidden[i]=float(cone.shut&1);continue;}
        int n=0;for(int j=0;j<32;++j){double l;const P w=aim(radius*turn.R[j],turn.C[j],turn.S[j],l);bool s=false;
            if(cone.over)s=blocked(v,o,w,l);else{for(int k=0;k<cone.count&&!s;++k)s=lampray::hits(cone.found[k],o,w,l);s=s||beyond(o,w,l);}
            n+=s;}
        hidden[i]=n/32.f;
      }
    }
    bool ask=test;for(int i=0;i<count;++i)ask|=hidden[i]<0;
#ifdef CIV_BEDFORGET
    if(test)beds::forget();
#endif
    if(ask){float was[most];old(was);for(int i=0;i<count;++i){if(hidden[i]<0)hidden[i]=was[i];if(test&&live[i]>0){++lampTest.asked;if(was[i]!=hidden[i]){++lampTest.wrong;}}}}
}
bool taken(const double w[3],double radius){
    const Place& p=place();const P q=p.inside(P{w[0],w[1],w[2]}-p.origin);
    for(const Floor& f:p.floors){const double x=q.x-f.x,z=q.z-f.z;if(q.y>f.low-3&&q.y<f.high+3&&std::abs(x*f.ax+z*f.az)<f.hx+radius&&std::abs(z*f.ax-x*f.az)<f.hz+radius)return true;}
    return false;
}
}
}
