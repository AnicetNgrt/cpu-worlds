#include <algorithm>
#define PERI_CIV_PRIME_ROOM 1
// sign_word.py was here
// The new city behind civ-city.hpp: houses of the kit (civ/structure/house_at.hpp), streets, rays. Compiled on its own.
//   PERI_CIV_PLACE   text written by eng.py from the plan's starter.json; must exist when PERI_CIV=1
//   PERI_CIV_OPEN=n  rays for the visible share of the sky, usual 6     PERI_CIV_SUN=n  rays across the main sun's disc, usual 4
//   PERI_CIV_PROBE=f appends where the engine's land was hit (metres from the planet's centre), to compare heights
#include <cstring>
#include <cstdint>
#include "civ-city.hpp"
#include "civ-fair.hpp"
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
#include <unordered_map>
#include "civ-form.hpp"
#include "civ-lampray.hpp"
#include "ephemeris.hpp"
#include "civ-widetree.hpp"
#include "civ-cutgrid.hpp"
#include "civ-sunlist.hpp"                                         // shadowkeep: PERI_CIV_SUNLIST=1
#include "civ-ahead.hpp"
#include "civ-clock.hpp"
#include "civ-skybake.hpp"                                        // civ/light/sky-1, frozen: the open sky and the light off walls, stored once per picture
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
namespace civcity {
inline namespace v11 {
using namespace civ;
static int number(const char* name,int usual){const char* p=std::getenv(name);return p?std::atoi(p):usual;}
static int number_(const char* name,int usual){static const int q=number("PERI_CIV_SIGNS",1)?number(name,usual):0;return q;}      // asked once: only for one name, PERI_CIV_NIGHT=0 or PERI_CIV_SIGNS=0 leaves the mirrors as they were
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
    struct Node {P lo,hi;int a,b;};                                    // b<0: forms a..a-b, else the two nodes a and b
    std::vector<Posed> all;std::vector<Node> node;std::vector<LampSpot> light;std::vector<int> airy;      // light: every lamp that is on in this picture; airy: forms that glow in the air
    void add(Posed q){all.push_back(std::move(q));}
    // Of lamps `from` to `to` of a list: the 6 that give most light in a cell of 6 m, for walls seen in wet ground and glass, and the 12 for the gloss of small bulbs in a cell of 12 m. Any thread may ask; the answer depends on nothing but the lamps.
    struct Nearby {
        using Best=std::vector<std::pair<float,int>>;std::vector<LampSpot> own;const LampSpot* l;int count,first;bool all;std::unordered_map<long long,std::vector<int>> grid;struct Shelf {std::mutex gate;std::unordered_map<long long,Best> lit,gloss,litOld,glossOld;};mutable std::array<Shelf,64> shelf;
        static size_t keep(){static const size_t n=[]{const char* q=std::getenv("PERI_CIV_NEARSLIM");const long v=q?std::atol(q):0;return size_t(v<=0?0:v==1?1024:v);}();return n;}      // PERI_CIV_NEARSLIM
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
    // Great bodies (over 500 m) keep their place from picture to picture, or move as a whole: `stand` is a number for where all of them are now. If one moves, the number is another one. See farshade.
    std::uint64_t stand=0;double high=0;static bool great(const Posed& q){const P e=q.form->hi-q.form->lo;return std::max({e.x,e.y,e.z})>500;}
    wide::Tree eight;                                                  // the same boxes, eight to a node: PERI_CIV_WIDE=1
    void close(){std::vector<Slim> l;if(!all.empty())l=sorted();if(wide::on()){eight.clear();for(size_t i=0;i<l.size();++i)eight.add(int(i),l[i].box.lo,l[i].box.hi);eight.close();}stand=0;high=0;for(const Posed& q:all)if(great(q)){std::uint64_t h=1469598103934665603ull;for(double x:{q.at.x,q.at.y,q.at.z,q.c,q.s,q.form->lo.x,q.form->lo.y,q.form->lo.z,q.form->hi.x,q.form->hi.y,q.form->hi.z}){std::uint64_t b;std::memcpy(&b,&x,8);h=(h^b)*0x9E3779B97F4A7C15ull;h^=h>>29;}stand+=h;high=std::max(high,q.at.y+q.form->hi.y);}}      // a sum: the order in the list does not matter
    bool empty()const{return all.empty();}
    // Eight rays down the tree together: every box is asked once for all of them. use(form, which) with the rays that may meet its box; it returns the rays that need no more asking. Same boxes and same tests as walk() and Posed::near, side by side.
    typedef double V8 __attribute__((vector_size(64)));typedef long long M8 __attribute__((vector_size(64)));
    static unsigned bits8(const M8& m){union{M8 all;__m256d half[2];} u;u.all=m;return unsigned(_mm256_movemask_pd(u.half[0]))|unsigned(_mm256_movemask_pd(u.half[1]))<<4;}
    static V8 lo8(const V8& a,const V8& b){return (b<a)?b:a;}static V8 hi8(const V8& a,const V8& b){return (a<b)?b:a;}static V8 all8(double v){return V8{v,v,v,v,v,v,v,v};}
    static unsigned near8(const Posed& e,const V8* o,const V8* d,double from,const V8& far){
        const V8 x=o[0]-e.at.x,y=o[1]-e.at.y,z=o[2]-e.at.z;const V8 a[3]={x*e.c-z*e.s,y,x*e.s+z*e.c},b[3]={d[0]*e.c-d[2]*e.s,d[1],d[0]*e.s+d[2]*e.c};const P& l=e.form->lo;const P& h=e.form->hi;const double lo[3]={l.x,l.y,l.z},hi[3]={h.x,h.y,h.z};
        V8 in=all8(from),out=far;M8 none=M8{};for(int i=0;i<3;++i){const M8 flat=(b[i]<1e-12)&(b[i]>-1e-12);none|=flat&((a[i]<lo[i])|(a[i]>hi[i]));const V8 p=(lo[i]-a[i])/b[i],q=(hi[i]-a[i])/b[i],s=hi8(in,lo8(p,q)),t=lo8(out,hi8(p,q));in=flat?in:s;out=flat?out:t;}
        return bits8((in<=out)&~none);}
    template<class Use> void walk8(const P* o8,const P* d8,double from,const double* far8,unsigned want,Use use)const{
        if(all.empty()||!want)return;V8 o[3],d[3],inv[3],far;for(int j=0;j<8;++j){const double a[3]={o8[j].x,o8[j].y,o8[j].z},b[3]={d8[j].x,d8[j].y,d8[j].z};for(int i=0;i<3;++i){o[i][j]=a[i];d[i][j]=b[i];inv[i][j]=1/(std::abs(b[i])<1e-14?1e-14:b[i]);}far[j]=far8[j];}
        const V8 first=all8(from);int st[64],n=0;st[n++]=0;
        while(n){const Node& c=node[size_t(st[--n])];const V8 ax=(c.lo.x-o[0])*inv[0],bx=(c.hi.x-o[0])*inv[0],ay=(c.lo.y-o[1])*inv[1],by=(c.hi.y-o[1])*inv[1],az=(c.lo.z-o[2])*inv[2],bz=(c.hi.z-o[2])*inv[2];
            const V8 in=hi8(hi8(hi8(lo8(ax,bx),lo8(ay,by)),lo8(az,bz)),first),out=lo8(lo8(lo8(hi8(ax,bx),hi8(ay,by)),hi8(az,bz)),far);const unsigned here=want&~bits8(in>out);if(!here)continue;
            if(c.b>=0){st[n++]=c.a;st[n++]=c.b;continue;}
            for(int i=c.a;i<c.a-c.b;++i)if(const unsigned some=here&want&near8(all[size_t(i)],o,d,from,far);some){want&=~use(all[size_t(i)],some);if(!want)return;}}
    }
    // use(form) for every form whose box may be met; it may shorten far, and ends the walk by returning true.
    template<class Use> bool walk(P o,P d,double from,const double& far,Use use)const{
        if(all.empty())return false;if(eight.ready()&&wide::Tree::fits(o))return eight.walk(o,d,from,far,[&](int i){return use(all[size_t(i)]);});const auto inv=[](double e){return 1/(std::abs(e)<1e-14?1e-14:e);};const double ix=inv(d.x),iy=inv(d.y),iz=inv(d.z);int st[64],n=0;st[n++]=0;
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
    bool trace(P o,P d,double from,Found& h,bool any=false)const{
        const bool hit=kit.lib.f.trace(root,o,d,from,h,any);if(hollows.empty()||(hit&&any))return hit;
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
    std::vector<Foot> feet;std::unordered_map<long long,std::vector<int>> feetAt;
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
    std::vector<More> more;std::vector<size_t> workLamps;std::vector<LampSpot> lamps;                  // from PERI_CIV_EXTRA: `lot` per house in the order of place.txt, `lamp` per street lamp
    static constexpr double shining=2500;                               // cd/m2 of a lamp's body, a70b2d80e634ea75e allows 100 to 3000; its light follows from its size
    // Colour and strength of a lamp by kind (large hoods in the street are alike, small ones at houses differ) and age (old ones up to a quarter weaker and redder).
    // Smooth in the planet's own coordinates: the same lamp has the same colour in every picture, wherever that picture's middle lies.
    // PERI_MOON_LAMPTYPES (0: as before): the kind of lamp decides its colour, the same four types as my-forms.hpp hue(): hoods over the street neutral, lamps at doors warm as ever, tubes over workplaces cool white. Age keeps its part.
    P tint(P local,double size,bool tube=false)const{
        static const bool types=[]{const char* e=std::getenv("PERI_MOON_LAMPTYPES");return !e||*e!='0';}();
        const P q=origin+outside(local);const auto wave=[&](double a,double b,double c,double long_){return .5+.5*std::sin((q.x*a+q.y*b+q.z*c)/long_);};
        const double kind=.5*wave(.61,.33,.72,1.9)+.5*wave(-.42,.81,.41,3.1),age=wave(.27,-.55,.79,2.3);const P a=size>.13?P{1,.69,.39}:P{1,.60,.29},b=size>.13?P{1,.75,.46}:P{1,.82,.64};
        P c=a+(b-a)*kind;if(types&&(tube||size>.13)){const P u=tube?P{.94,1.005,1.12}:P{1.08,.99,.84},v=tube?P{.99,1.002,1.01}:P{1.12,.99,.76};c=u+(v-u)*kind;}c={c.x,c.y*(1-.06*age),c.z*(1-.14*age)};return c*((1-.25*age)/(.2126*c.x+.7152*c.y+.0722*c.z));
    }
    void lampsOf(int which,P at,P u,P v,P w,int deep=0){                 // every glowing body of the kit, wherever it hangs
        const Part& q=kit.lib.f.part[size_t(which)];
        for(const Solid& s:q.solid)if(s.mat==Lamp){
            const double k=std::cbrt(u.size()*v.size()*w.size()),a=s.h.x*k,b=s.h.y*k,c=s.h.z*k;
            const double area=s.kind==Oval?4*M_PI*std::pow((std::pow(a*b,1.6)+std::pow(a*c,1.6)+std::pow(b*c,1.6))/3,1/1.6):8*(a*b+a*c+b*c);
            const P p=at+u*s.c.x+v*s.c.y+w*s.c.z,power=tint(p,std::max({s.h.x,s.h.y,s.h.z}))*(M_PI*shining*area/(4*M_PI)/250);
            P give=power;if(s.kind==Cylinder){workLamps.push_back(lamps.size());give=tint(p,std::max({s.h.x,s.h.y,s.h.z}),true)*(peri::civ::lampvalue::workTube*(2*b/1.2)/(4*M_PI)/250);}lamps.push_back({{float(p.x),float(p.y),float(p.z)},{float(give.x),float(give.y),float(give.z)},float(std::max({a,b,c}))});
            // Under a hood (Houses2::hood: body .85 r, r, .85 r; opening 2 r wide, .35 r below the middle) the metal inside sends light down too.
            // It catches .59 of the body's light; dark bronze returns about .12 of that, a quarter meets the body again: .2 of the body's own strength straight down. White enamel would give over 1.
            if(s.kind==Oval&&s.h.x==s.h.z&&std::abs(s.h.x-.85*s.h.y)<1e-6){
                const P down=v.unit()*-1.,o=p+down*(.35*b);const double white=s.h.y>.2&&publicLamp()>0?1.:.2;LampSpot l{{float(o.x),float(o.y),float(o.z)},{float(power.x*white),float(power.y*white),float(power.z*white)},float(1.9*b)};      // hoods this large are the enamelled ones of streetLamp
                
                l.aim[0]=float(down.x);l.aim[1]=float(down.y);l.aim[2]=float(down.z);l.edge=0;l.full=1;l.reach=12;lamps.push_back(l);
            }
        }
        if(deep<12)for(const Copy& c:q.copy){const auto turn=[&](P e){return u*e.x+v*e.y+w*e.z;};lampsOf(c.part,at+turn(c.at),turn(c.u*c.sx),turn(c.v*c.sy),turn(c.w*c.sz),deep+1);}
    }
    // A street lamp: post or wall bracket, arm, hood, and the glowing body under it.
    // Lumens of a hood lamp of size r at the brightness `shining`: 4 pi * shining * area / 4 with area = 10.17 r r for its body.
    static double lampSize(double lumens){return lumens>0?std::sqrt(lumens/(M_PI*shining*10.17)):.14;}
    std::unordered_map<int,int> kinds;                                  // ways that are not paved: number, kind
    // PERI_MOON_STREETLAMP: lumens of a public street lamp the place file gives no strength (0: the old body of 1565 lumens under dark bronze). 4000 lm under white enamel is an ordinary lamp of a main street.
    static double publicLamp(){static const double q=[]{const char* e=std::getenv("PERI_MOON_STREETLAMP");return e?std::atof(e):4000.;}();return q;}
    static void streetLamp(Build& b,P foot,P to,double high,bool post,double lumens=0){
        const bool enamel=!(lumens>0)&&publicLamp()>0;if(enamel)lumens=publicLamp();
        const P top=foot+P{0,high,0},tip=top+to*.6;if(post){b.rod(foot-P{0,.3,0},top,.045,Dark);b.rod(foot-P{0,.1,0},foot+P{0,.35,0},.08,Dark);}
        b.rod(top-(post?P{0,.02,0}:to*.05),tip,.025,Dark);b.rod(top-P{0,.45,0}+(post?P{0,0,0}:to*.0),top+to*.35,.015,Dark);b.rod(tip,tip-P{0,.12,0},.015,Dark);const double r=lampSize(lumens);if(enamel)Houses2::hood(b,tip-P{0,.12+1.857143*r,0},r,Bone);else Houses2::hood(b,tip-P{0,lumens>0?.12+1.857143*r:.38,0},r);
    }
    HouseKit kit{1};civ::Fleet fleet;int root=-1,clear=-1;P origin,east,up,north;double zero=0;struct {int number=-1,slab=-1;P end,along;double run=0;unsigned seed=0;} before;std::vector<Floor> floors;std::vector<Cut> cuts,homes;Box3 box;
    P inside(P q)const{return {q.dot(east),q.dot(up),q.dot(north)};}
    P outside(P q)const{return east*q.x+up*q.y+north*q.z;}
    // The soil of an unpaved way runs on past its width and down into the land, one sloping body on each side. Ragged where it ends (track.hpp), so nothing has a straight side.
    void banks(Build& b,P a,P e,P f,P upright,P w,double wide,const way::Ground& g,double run,int kind){
        const double c=.894427,s=.447214,l=(e-a).size();const P mid=(a+e)*.5;
        for(int k:{-1,1}){Solid q;q.kind=Box;q.mat=Slab;q.u=f;q.v=upright*c+w*(k*s);q.w=w*c-upright*(k*s);q.h={l/2+.3,.2,track::bank/2};q.c=mid+w*(k*wide/2)+q.w*(k*track::bank/2)-q.v*.2;
            Paved p{g,run+l/2-q.c.dot(f),-1};p.kind=kind;p.shift=k*(wide/2+track::bank/2);grounds.emplace(int(b.all.size()),p);b.all.push_back(q);}
    }
    int kindOf(int code)const{if(kinds.empty())return 0;const auto k=kinds.find(code>>5);return k==kinds.end()||code&1?0:k->second;}
    void way(Build& b,P a,P e,double wide,int code){
        const int kind=kindOf(code);const size_t first=b.all.size();
        const bool stairs=code&1;way::Ground g;g.half=wide/2;g.right=way::Side(code>>1&3);g.left=way::Side(code>>3&3);g.seed=unsigned(code>>5);g.stairs=stairs;   // the plan's left is +w here
        const P d=e-a;const double l=std::hypot(d.x,d.z);if(l<.3)return;const P u{d.x/l,0,d.z/l},w{-u.z,0,u.x};
        const bool on=(before.number==code>>5||(setts()&&!stairs&&before.number>=0))&&(before.end-a).size()<.02;const auto laidHere=pavings.find(code>>5);if(on&&setts()&&!squares.count(before.seed)&&!squares.count(unsigned(code>>5))&&(laidHere==pavings.end()?!laidAs.count(before.seed):laidAs.count(before.seed)&&laidAs[before.seed]==laidHere->second))g.seed=before.seed;if(laidHere!=pavings.end())laidAs[g.seed]=laidHere->second;const double run=on?before.run:0;
        // At a bend a wedge stays open on the outer side: from the middle of the way to both outer corners. Both edges are level and meet here, so a level triangle closes it exactly.
        if(!stairs&&on&&before.slab>=0){
            const P turn=u-before.along;const double k=turn.size();if(k>5e-4){
                const P out=turn*(-1/k);const double deep=wide/2*std::sqrt(1-k*k/4)+.001,half=wide/2*k/2+.0008;
                Solid q;q.kind=Loft;q.mat=Slab;q.c={a.x+out.x*deep/2,a.y-.025,a.z+out.z*deep/2};q.v=out;q.w={0,1,0};q.u=q.v.cross(q.w);q.h={half,deep/2,.025};const double form[8]={.5,1,.5,0,0,0,0,0};std::copy(form,form+8,q.s);
                grounds.emplace(int(b.all.size()),Paved{g,0,before.slab});b.all.push_back(q);
            }
        }
        before.number=code>>5;before.seed=g.seed;before.end=e;before.along=u;before.run=run+l;before.slab=-1;
        const auto slab=[&](P c,P half,P along,P upright,int mat){Solid q;q.kind=Box;q.mat=mat;q.c=c;q.u=along;q.v=upright;q.w=w;q.h=half;if(mat==Slab)grounds.emplace(int(b.all.size()),Paved{g,run+l/2-c.dot(along),-1});b.all.push_back(q);};
        if(stairs){
            const int n=std::max(1,int(std::ceil(std::abs(d.y)/.17)));
            for(int i=0;i<n;++i){const double q=(i+.5)/n,top=a.y+d.y*(d.y>0?(i+1.)/n:double(i)/n);slab({a.x+d.x*q,top-.15,a.z+d.z*q},{l/n/2+.015,.15,wide/2},u,{0,1,0},Slab);}
            // A sloping slab carries the steps, and a stone cheek on each side closes them: no jagged underside, no gaps.
            const double s=d.size(),rise=std::abs(d.y)/n*(l/s);const P f_=d*(1/s),v=w.cross(f_),over=v.y>0?v:v*-1.;
            slab((a+e)*.5-over*.175,{s/2,.175,wide/2},f_,over,Slab);
            for(int k:{-1,1})slab((a+e)*.5+w*(k*(wide/2-.06))+over*((rise+.08-.36)/2),{s/2+.02,(rise+.08+.36)/2,.07},f_,over,Granite);
        }else{
            const double s=d.size();const P f=d*(1/s),v=w.cross(f);const P upright=v.y>0?v:v*-1.;before.slab=int(b.all.size());
            slab((a+e)*.5-upright*.5,{s/2,.5,wide/2},f,upright,Slab);beneath.emplace(int(b.all.size()),1);slab((a+e)*.5-upright*.53,{s/2+.4,.5,wide/2},f,upright,Slab);      // tops meet edge to edge; the longer one, 3 cm lower, closes the wedge at a bend
            if(kind)banks(b,a,e,f,upright,w,wide,g,run,kind);else for(int k:{-1,1})if((k<0?g.left:g.right)==way::Open)slab((a+e)*.5+w*(k*(wide/2-.12))-upright*.02,{s/2,.07,.12},f,upright,Granite);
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
    // Paving level where the plan cuts into the land at (x,z), else a very large number.
    CutGrid cutGrid;                                               // PERI_CIV_CUTGRID=1: the same answer from cells of 2 m, see civ-cutgrid.hpp
    double cut(double x,double z,double* over=nullptr)const{
        if(!cutGrid.slot.empty()){double low=1e9;const auto* near=cutGrid.find(x,z);if(!near)return low;for(int k=near->from;k<near->from+near->count;++k){const Cut& c=cuts[size_t(cutGrid.id[size_t(k)])];const double p=x-c.x,q=z-c.z,a=p*c.ax+q*c.az;if(std::abs(a)<=c.hx&&std::abs(q*c.ax-p*c.az)<=c.hz){low=std::min(low,c.y+c.tilt*a);if(over)*over=std::max(*over,c.y+c.tilt*a+c.over);}}return low;}
        double low=1e9;const auto near=cutsAt.find(cell(x,z));if(near==cutsAt.end())return low;for(int i:near->second){const Cut& c=cuts[i];const double p=x-c.x,q=z-c.z,a=p*c.ax+q*c.az;if(std::abs(a)<=c.hx&&std::abs(q*c.ax-p*c.az)<=c.hz){low=std::min(low,c.y+c.tilt*a);if(over)*over=std::max(*over,c.y+c.tilt*a+c.over);}}return low;
    }
    Place(){
        const auto start=std::chrono::steady_clock::now();
        const char* name=std::getenv("PERI_CIV_PLACE");if(!name)stop("PERI_CIV_PLACE is not set");std::FILE* f=std::fopen(name,"r");if(!f)stop(std::string("cannot open ")+name);{bool lost=false;f=fair::open(f,name,true,[](const char* q){return maker(q)!=nullptr;},&lost);if(lost)stop(std::string("no origin or axes in ")+name);}
        char what[32];Build all;int houses=0;
        struct Post {P at,to;double high;bool post;double lumens=0;};std::vector<Post> posts;std::vector<End> ends;std::vector<Block> blocks;struct Grand {std::string name;P at;double spin;};std::vector<Grand> grand;double clear=6;std::unique_ptr<civ::QuayKit> shore;std::unique_ptr<civ::ShoreUse> use;std::unique_ptr<civ::TerraceKit> high;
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
                const std::vector<Copy> made=civ::pieces(kit,kind,{v[0],v[1],v[2]},v[3],v[4],unsigned(v[5]));if(made.empty()){fair::once("piece",std::string("no piece is called ")+kind+", left out");continue;}all.copies.insert(all.copies.end(),made.begin(),made.end());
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
            }else if(k=="way"){read(8);worksFile.nextWay(v);way(all,{v[0],v[1],v[2]},{v[3],v[4],v[5]},v[6],int(v[7]));}
            else if(k=="wall"){read(10);if(!worksFile.nextWall())continue;wall(all,v);for(int q=0;q<2;++q)ends.push_back({v[2*q],v[2*q+1],v[4+q],v[6+q],v[8],std::atan2(v[3]-v[1],v[2]-v[0]),v[9]});}
            else if(k=="form"){                                      // name, x, y, z north, spin, seed
                char kind[32];if(std::fscanf(f,"%31s",kind)!=1)stop(std::string("bad line form in ")+name);read(5);
                const Make m=maker(kind);if(!m)stop(std::string("no form is called ")+kind);wishes.push_back({m,{v[0],v[1],v[2]},v[3],unsigned(v[4])});m(unsigned(v[4]),0);      // asked for once now: what it reads from disk is read before the first picture
            }else if(k=="cut"){read(8);cuts.push_back({v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7],clear});}
            else{fair::once("word in place","unknown word "+k+" in "+name+", line left out");fair::skipLine(f);}
        }
        if(const char* crowd=std::getenv("PERI_CIV_PEOPLE");crowd&&*crowd){      // the people of the place, in a file of their own: lines `form name x y z spin seed`
            const std::string bad=people::read(crowd,[&](auto m,double x,double y,double z,double spin,unsigned seed){if(wishes.size()>=16384)stop("too many forms");wishes.push_back({m,{x,y,z},spin,seed});m(seed,0);});
            if(!bad.empty())stop(bad);std::fprintf(stderr,"PERI_CIV: %zu forms after the people of %s\n",wishes.size(),crowd);}
        std::fclose(f);if(!houses&&wishes.empty()&&all.copies.empty()&&all.all.empty()&&blocks.empty())stop(std::string("nothing at all in ")+name);
        if(!houses&&all.copies.empty()&&all.all.empty())all.put(Oval,{0,0,0},{.0004,.0004,.0004},Dark);      // a place of forms only: a grain, so that the town itself has a box
        if(number("PERI_CIV_CUTGRID",0)){cutGrid.set(cuts);std::fprintf(stderr,"PERI_CIV: %zu cuts, %zu cells of 2 m, %zu entries, %.1f MB\n",cuts.size(),cutGrid.cells,cutGrid.id.size(),cutGrid.bytes()/1048576.);}
        for(size_t i=0;i<cuts.size();++i){
            const Cut& c=cuts[i];const double r=std::hypot(c.hx,c.hz)+.01;
            for(double x=std::floor((c.x-r)/16)*16;x<=c.x+r;x+=16)for(double z=std::floor((c.z-r)/16)*16;z<=c.z+r;z+=16)cutsAt[cell(x+8,z+8)].push_back(int(i));
        }
        if(!aged.empty()&&aged.size()!=feet.size()){fair::once("aged","`aged` lines and houses differ in number in PERI_CIV_EXTRA");aged.resize(feet.size());}closeAges();
        for(size_t i=0;i<feet.size();++i){const Foot& c=feet[i];const double r=std::hypot(c.hx,c.hz)+1.5;for(double x=std::floor((c.x-r)/16)*16;x<=c.x+r;x+=16)for(double z=std::floor((c.z-r)/16)*16;z<=c.z+r;z+=16)feetAt[cell(x+8,z+8)].push_back(int(i));}
std::fprintf(stderr,"QUICK ends begin at %.2f s\n",std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count());finish(all,ends,houses);std::fprintf(stderr,"QUICK ends end at %.2f s\n",std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count());
        const int boxes=number("PERI_CIV_BOXES",1);boxFrom=int(all.all.size());if(boxes)for(const Block& q:blocks)block(all,q);      // 0: stand-ins left out, 1: grey stone, 2: pink, to find them
        boxTo=boxes==2?int(all.all.size()):boxFrom;if(!blocks.empty())std::fprintf(stderr,"PERI_CIV: %zu plain blocks stand for works that are not built yet: %s\n",blocks.size(),boxes==2?"PINK":boxes?"drawn as they are, NOT for showing":"left out");
        hollows.plant();if(!hollows.empty())std::fprintf(stderr,"PERI_CIV: %zu hollows in the rock\n",hollows.all.size());
        for(const Post& q:posts)streetLamp(all,q.at,q.to,q.high,q.post,q.lumens);
        if(const char* n=std::getenv("PERI_CIV_MYBEDS")){std::FILE* o=std::fopen(n,"w");if(!o)stop(std::string("cannot write ")+n);for(const auto& q:all.beds)std::fprintf(o,"%.4f %.4f %.4f %.6f %.6f %.6f %.6f %.6f %.6f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %d %d\n",q.at.x,q.at.y,q.at.z,q.u.x,q.u.y,q.u.z,q.w.x,q.w.y,q.w.z,q.hx,q.hz,double(q.soil),double(q.headroom),double(q.side),double(q.water),double(q.care),int(q.hangs),int(q.climbs));std::fclose(o);}
        if(civ::Fleet::on())fleet.room(kit.lib.f,all);root=kit.lib.f.add(all.take());if(civ::Fleet::on())fleet.settle(kit.lib.f,{root});lampsOf(root,{0,0,0},{1,0,0},{0,1,0},{0,0,1});if(ShopFronts::on()){std::vector<P> where;for(const LampSpot& l:lamps)where.push_back({l.at[0],l.at[1],l.at[2]});shopList.find(kit,root,{0,0,0},{1,0,0},{0,1,0},{0,0,1});shopList.lamps(where);if(wares::on())warePlan.make(shopList.all,int(shops::lane()));size_t in=0;for(int i:shopList.ofLamp)in+=i>=0;std::fprintf(stderr,"PERI_CIV: %zu shops with hours of their own, %zu of them empty, %zu lamps in them\n",shopList.all.size(),shopList.dusty.size(),in);}box=kit.lib.f.part[root].box;{std::vector<Copy> g;glass::gather<HouseKit,P,Copy>(kit,root,{0,0,0},{1,0,0},{0,1,0},{0,0,1},g);if(!g.empty()){Build b;b.copies=std::move(g);const size_t n=b.copies.size();clear=kit.lib.f.add(b.take());std::fprintf(stderr,"PERI_CIV: clear glass before the rooms of %zu blocks\n",n);}}
        std::fprintf(stderr,"PERI_CIV: %d houses, %.0f bodies shown, %zu lamps, %zu of them street lamps, box %.1f %.1f %.1f to %.1f %.1f %.1f\n",houses,kit.lib.f.shown(root),lamps.size(),posts.size(),box.lo.x,box.lo.y,box.lo.z,box.hi.x,box.hi.y,box.hi.z);
        double bytes=0;for(const Part& q:kit.lib.f.part)bytes+=double(q.solid.size()*sizeof(Solid)+q.copy.size()*sizeof(Copy)+q.node.size()*sizeof(Part::Node)+q.wide.size()*sizeof(Part::Wide)+q.order.size()*4);
        std::fprintf(stderr,"PERI_CIV: %zu stored parts, %.1f MB, of these %.1f MB for the town's %zu copies; made in %.2f s\n",kit.lib.f.part.size(),bytes/1e6,kit.lib.f.part[root].copy.size()*sizeof(Copy)/1e6,kit.lib.f.part[root].copy.size(),std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count());
        {unsigned long long k=1469598103934665603ull;const auto add=[&](const void* p,size_t n){const auto* q=static_cast<const unsigned char*>(p);for(size_t i=0;i<n;++i)k=(k^q[i])*1099511628211ull;};const auto num=[&](double v){add(&v,8);};const auto vec=[&](const P& v){num(v.x);num(v.y);num(v.z);};size_t items=0;
        for(const Part& q:kit.lib.f.part){for(const Solid& s:q.solid){num(int(s.kind));num(int(s.mat));vec(s.c);vec(s.u);vec(s.v);vec(s.w);vec(s.h);for(double v:s.s)num(v);num(s.name);}for(const Copy& c:q.copy){num(c.part);vec(c.at);vec(c.u);vec(c.v);vec(c.w);num(c.sx);num(c.sy);num(c.sz);num(c.seed);num(c.dress);num(c.house);num(c.name);}
            for(int i:q.order)num(i);for(const auto& n:q.node){add(n.lo,12);add(n.hi,12);num(n.a);num(n.b);}items+=q.solid.size()+q.copy.size();num(1e9);}
        size_t heads=0;{std::unordered_map<const void*,int> seen;for(const auto& w:wishes){const auto f=w.make(w.seed,0);const auto* q=dynamic_cast<const civ::life::Passing*>(f.get());if(!q||!q->q.p.skin)continue;const auto* h=q->q.p.skin;const auto at=seen.emplace(h,int(seen.size()));num(at.first->second);if(at.second)for(const auto* c:{&h->all,&h->fine}){num(c->nx);num(c->ny);num(c->nz);num(c->h);num(c->o.x);num(c->o.y);num(c->o.z);add(c->d.data(),c->d.size()*sizeof(c->d[0]));}}heads=seen.size();}
        std::fprintf(stderr,"QUICKSUM %016llx over %zu parts, %zu bodies and copies, %zu forms, %zu heads; %.2f s since the start of the place\n",k,kit.lib.f.part.size(),items,wishes.size(),heads,std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count());}

        kit.slim();
    }
};
static void joints(const Place&);
static Place& harbour(){static Place p;return p;}
static const Place& place(){static const Place& p=harbour();static const bool told=(joints(p),true);(void)told;return p;}
static const Rooms& rooms(){static const Rooms r;return r;}
// Light from sky and walls at one pixel. Each pixel of a 4 x 4 block has its own directions; their mean over the block's 16 sets,
// taken only from the same surface, has no pattern. Kept per picture, because neighbours are asked before their own turn comes.
struct Gathered {P p,flat;double up[2]{0,0},down[2]{0,0};double seen=0;P around,aroundLand,back[2];bool any=false;P toward;};
// The nearest form on the ray through a pixel's middle, searched once (PERI_CIV_ONCE). t: its distance; no form met: up to where was looked.
struct Eyed {double t=0;float v[16];bool met=false;};
static bool evenWidth(){static const bool on=[]{const char* e=std::getenv("PERI_CIV_EVENWIDTH");return e&&*e=='1';}();return on;}      // a ray's width as the engine gives it, narrower towards the picture's edge
struct Kept {
    std::vector<double> key;int w=0,h=0;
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
    struct Eyes {Eyed value[cw*ch];std::atomic<unsigned char> state[cw*ch];Eyes(){for(auto& x:state)x.store(0,std::memory_order_relaxed);}};      // 0 untouched, 1 being written, 2 there
    std::unique_ptr<std::atomic<Eyes*>[]> eyed;                         // only with PERI_CIV_ONCE
    Eyes& eyes(int x,int y){auto& slot=eyed[size_t(y/ch)*across+x/cw];Eyes* p=slot.load(std::memory_order_acquire);
        if(!p){std::unique_ptr<Eyes> fresh(new Eyes);if(slot.compare_exchange_strong(p,fresh.get(),std::memory_order_acq_rel,std::memory_order_acquire))p=fresh.release();}return *p;}
    static bool once(){static const bool on=[]{const char* e=std::getenv("PERI_CIV_ONCE");return e&&*e=='1'&&evenWidth();}();return on;}
    Kept(std::vector<double> k,int width,int height):key(std::move(k)),w(width),h(height),
        across((w+cw-1)/cw),count(size_t(across)*((h+ch-1)/ch)),slots(new std::atomic<Page*>[count]){
        for(size_t i=0;i<count;++i)slots[i].store(nullptr,std::memory_order_relaxed);
        if(once()){eyed.reset(new std::atomic<Eyes*>[count]);for(size_t i=0;i<count;++i)eyed[i].store(nullptr,std::memory_order_relaxed);}
    }
    // A caller holds the view, and hence this Kept, from lookup through the last read.
    int users=0;      // PERI_CIV_LETGO=1: strips at work on this picture, counted under the lock of prepare(); with the last one its pages go. A later strip makes the few it shares with others anew, with the same values.
    static bool letGo(){static const bool on=[]{const char* e=std::getenv("PERI_CIV_LETGO");return e&&*e=='1';}();return on;}
    void drop(){for(size_t i=0;i<count;++i){delete slots[i].exchange(nullptr,std::memory_order_relaxed);if(eyed)delete eyed[i].exchange(nullptr,std::memory_order_relaxed);}}
    ~Kept(){drop();}
    Page& page(int x,int y){
        auto& slot=slots[size_t(y/ch)*across+x/cw];
        Page* p=slot.load(std::memory_order_acquire);
        if(!p){
            std::unique_ptr<Page> fresh(new Page);
            if(slot.compare_exchange_strong(p,fresh.get(),std::memory_order_acq_rel,std::memory_order_acquire))p=fresh.release();
        }
        return *p;
    }
};
struct View {const Place& at;P eye,sun[2];double radius[2];int open,rays;double reach;std::FILE* probe;std::shared_ptr<const Crowd> forms;double hour;int more;bool turn;P ahead,right,over;double scale;int w,h;std::shared_ptr<Kept> kept;int test=0;std::shared_ptr<const sunlist::Picture<Crowd>> list;std::shared_ptr<const std::vector<LampSpot>> lit;      // lit: the place's lamps and those of the forms near this eye
#ifdef CIV_GLOW
    std::shared_ptr<const glow::Airy> shine;                            // what shines in the air, sorted by direction from this eye
#endif
    std::shared_ptr<void> user;      // PERI_CIV_LETGO: this strip counts among the users of `kept` until its view goes
    int cellOf(P d)const{const double z=d.dot(ahead);if(z<=0)return 0;const int x=int(std::floor(d.dot(right)/z*scale+w*.5)),y=int(std::floor(d.dot(over)/z*scale+h*.5));return (x&3)|(y&3)<<2;}};      // place of a pixel in its 4 x 4 block
// place: only where it is and how it faces are wanted, not its light.
static bool meet(const View& v,P o,P d,double from,double far,double pixel,FormHit& best,bool place=false){
    bool any=false,own_=false;const Posed* hall_=nullptr;
    v.forms->walk(o,d,from,far,[&](const Posed& q){
        const P a=q.into(o-q.at),b=q.into(d);FormHit h;const P suns_[2]={q.into(v.sun[0]),q.into(v.sun[1])};static const bool deep=number("PERI_CIV_DEEPCUT",0)>0;if(!place&&(deep||civ::farmean::shades()))h.suns=suns_;
        const bool town_=deep&&q.form.get()==my::hallForm();if(town_)hall_=&q;
        if(q.near(a,b,from,far)&&q.form->trace(a,b,from,far,pixel,h)&&h.t<far){own_=town_;far=h.t;best=h;best.suns=nullptr;best.flat=q.back(h.flat);best.normal=q.back(h.normal);best.paneN=q.back(h.paneN);any=true;}
        return false;
    });
    if(any&&hall_){const P e=o+d*best.t;
        if(!own_){FormHit g=best;g.normal=hall_->into(best.normal);g.flat=hall_->into(best.flat);my::hallGuest(hall_->into(e-hall_->at),g,hall_->into(v.sun[0]));best.closed=g.closed;best.down=g.down;best.lamp=g.lamp;best.bounce[0]=g.bounce[0];}
        if(best.down.size()>0){const P s=e+best.flat*(.02+1e-6*best.t),up{0,1,0};bool shut=false;v.forms->walk(s,up,.01,40,[&](const Posed& q){if(shut||&q==hall_)return shut;const P a=q.into(s-q.at);if(q.near(a,up,.01,40)&&q.form->blocks(a,up,.01,40,pixel))shut=true;return shut;});if(!shut)best.bounce[0]=best.bounce[0]+best.down;best.down={0,0,0};}}
    return any;
}
// As meet() for the ray through the middle of pixel i j, searched once. Kept rounded, and the one who searched gets it rounded too: all see the same.
static bool meetEyed(const View& v,int i,int j,P way,double far,double pixel,FormHit& h){
    bool there=false;v.forms->walk(v.eye,way,.02,far,[&](const Posed& q){there=there||q.near(q.into(v.eye-q.at),q.into(way),.02,far);return there;});if(!there)return false;      // most of the picture: no box on the way, nothing to keep
    Kept& k=*v.kept;auto& page=k.eyes(i,j);const int at=(j%Kept::ch)*Kept::cw+i%Kept::cw;Eyed& e=page.value[at];auto& state=page.state[at];
    const auto give=[&](const Eyed& e){if(!e.met||!(e.t<far))return false;const float* a=e.v;h=FormHit{};h.t=e.t;h.flat={a[0],a[1],a[2]};h.normal={a[3],a[4],a[5]};h.colour={a[6],a[7],a[8]};h.glow={a[9],a[10],a[11]};h.rough=a[12];h.metal=a[13];h.soft=a[14];return true;};
    if(state.load(std::memory_order_acquire)==2&&(e.met||far<=e.t))return give(e);
    FormHit g;const bool met=meet(v,v.eye,way,.02,far,pixel,g);if(met&&(g.pane||g.windows.glass>0||g.bounce[0].size()>0||g.bounce[1].size()>0||g.closed>0)){h=g;return true;}      // clear glass is never kept
    Eyed mine;mine.met=met;mine.t=met?g.t:far;const P* from[4]={&g.flat,&g.normal,&g.colour,&g.glow};for(int n=0;n<4;++n){mine.v[3*n]=float(from[n]->x);mine.v[3*n+1]=float(from[n]->y);mine.v[3*n+2]=float(from[n]->z);}mine.v[12]=float(g.rough);mine.v[13]=float(g.metal);mine.v[14]=float(g.soft);mine.v[15]=0;
    unsigned char none=0;if(state.compare_exchange_strong(none,1,std::memory_order_acq_rel,std::memory_order_acquire)){e=mine;state.store(2,std::memory_order_release);}      // somebody else writing: they write the same
    return give(mine);
}
// Where the time goes, summed over all threads; printed when the program ends.
struct Clock {std::atomic<long long> hit{0},sun{0},sky{0},stored{0},land{0},rays{0},hits{0},skin{0},cause{0},shade{0},looks{0},skins{0};~Clock(){if(skins)std::fprintf(stderr,"PERI_CIV thread seconds: materials %.2f, of these causes %.2f and shaded %.2f; %lld hits with a material, %.2f looks each\n",skin/1e9,cause/1e9,shade/1e9,skins.load(),double(looks)/skins);if(rays)std::fprintf(stderr,"PERI_CIV thread seconds: nearest hit %.1f, suns on houses %.1f, sky and walls around %.1f, looking up the stored sky %.1f, shadow on land and plants %.1f; %lld rays, %lld hits\n",hit/1e9,sun/1e9,sky/1e9,stored/1e9,land/1e9,rays.load(),hits.load());}};
static Clock spent;
struct Span {std::atomic<long long>& to;std::chrono::steady_clock::time_point t=std::chrono::steady_clock::now();~Span(){to+=(std::chrono::steady_clock::now()-t).count();}};
static double radiusOf(int m,const Solid& s){                       // metres, a guess by material; 0 for large pieces, because a wall is often several of them side by side
    if(std::max({s.h.x,s.h.y,s.h.z})>1.6)return 0;
    switch(m){case Timber:case Bark:return .002;case Hull:case Coat:case Dark:case Plate:case Rust:case Copper:case Bronze:return .001;case Granite:case Ashlar:case Lime:case Sand:case Pave:case Concrete:return .008;case Slab:return .014;case Pane:case Shopfront:case Workpane:case Lamp:return 0;default:return .004;}
}
static const Weather weather{.35,0,.4,.45,{.33,.32,.30}};      // Cinder: no rain, grey rock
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
    // Cinder: dry grey dust in the joints, no damp, no gutter; the wider streets lie in large slabs.
    {q.earth={.115,.110,.102};q.shade=0;q.drain=0;q.kind=g.half>1.9?sett::Slab:g.half<1.1||g.seed%5==0?sett::Poor:sett::Plain;return q;}
    q.drain=g.half<.75?0:g.right==way::House?1:g.left==way::House?-1:g.half>1?1:0;return q;
}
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
static bool dark(const View& v){static const bool deep=number("PERI_CIV_DEEPCUT",0)>0;return deep||(v.sun[0].y<.05&&v.sun[1].y<.02);}         // a town under the rock burns its lamps all day. The lamps come on when both suns are low
static void glowing(Crowd& c){                                      // signs and holograms: their light, and which of them shine in the air
#ifdef CIV_GLOW
    std::vector<size_t> bright;for(size_t i=0;i<c.all.size();++i)if(dynamic_cast<const glow::Bright*>(c.all[i].form.get()))bright.push_back(i);
    std::stable_sort(bright.begin(),bright.end(),[&](size_t i,size_t j){const P& a=c.all[i].at;const P& b=c.all[j].at;return a.x!=b.x?a.x<b.x:a.z!=b.z?a.z<b.z:a.y<b.y;});      // by place: the order in c.all changes when a boat or a walker moves, and with it the list of lamps would be sorted anew
    for(size_t i:bright){const auto* b=dynamic_cast<const glow::Bright*>(c.all[i].form.get());
        const Posed& q=c.all[i];c.airy.push_back(int(i));
        for(const auto& s:b->spots()){const P at=q.at+q.back(s.at),aim=q.back(s.aim);LampSpot l;l.at[0]=float(at.x);l.at[1]=float(at.y);l.at[2]=float(at.z);l.aim[0]=float(aim.x);l.aim[1]=float(aim.y);l.aim[2]=float(aim.z);
            l.power[0]=float(s.power.x);l.power[1]=float(s.power.y);l.power[2]=float(s.power.z);l.size=float(s.size);l.edge=float(s.edge);l.full=float(s.full);l.reach=float(s.reach);c.light.push_back(l);}
    }
#endif
}
static bool steady(){static const bool on=number("PERI_CIV_HOURS",0)!=0;return on;}
static double hourOf(const Place& p,const float* a){const double up[3]={p.up.x,p.up.y,p.up.z},s[3]={a[0],a[1],a[2]};const double h=peri::civ::localHour(up,s);if(!steady())return h;const double d=std::fmod(h+24,24.);if(d>=23.5||d<6.5)return 2.5;return d<19&&up[0]*s[0]+up[1]*s[1]+up[2]*s[2]>=.05?12.5:21.;}
// What this file makes ahead of the picture (civ-ahead.hpp): the forms as they stand at this time, and for stills the stored sky.
struct Posing {std::shared_ptr<const Crowd> kept,burning[2];double when=0,madeFor=-1;std::vector<std::shared_ptr<const Form>> made;P sun[2];double hour=12,litAt[2]={-1,-1};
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
// PERI_CIV_LAMPREUSE=1: the lamp list of a picture nobody holds any more goes to the next picture. Its first part, the lamps of houses and streets, is the same for one state of the lamps
// and only ever read; the signs behind it are put on again each time. Without it 670 000 lamps are copied twice per picture on one core: once into the list, once more when the first sign makes it grow.
struct LampPool {
    struct Old {std::shared_ptr<const Posing::Burnt> of;std::vector<LampSpot> light;};
    std::mutex gate;std::vector<Old> old;                                   // at most three, the newest last
    static LampPool& get(){static LampPool* q=new LampPool;return *q;}      // never destroyed: pictures may outlive the statics
    static bool on(){static const bool q=number("PERI_CIV_LAMPREUSE",0)!=0;return q;}
    void give(std::shared_ptr<const Posing::Burnt> of,std::vector<LampSpot>&& light){Old gone;std::lock_guard<std::mutex> hold(gate);if(old.size()>=3){gone=std::move(old.front());old.erase(old.begin());}old.push_back({std::move(of),std::move(light)});}
    void take(const std::shared_ptr<const Posing::Burnt>& of,std::vector<LampSpot>& to){
        {std::lock_guard<std::mutex> hold(gate);for(size_t i=old.size();i--;)if(old[i].of==of){to=std::move(old[i].light);old.erase(old.begin()+std::ptrdiff_t(i));to.resize(of->light.size());return;}}
        to.reserve(of->light.size()+of->light.size()/16+4096);to.assign(of->light.begin(),of->light.end());}
};
// The kept forms with the lamps that burn under these suns: [0] street lamps off, [1] on. The forms themselves are shared, not made again. The caller holds the gate.
static std::shared_ptr<const Crowd> burning(Posing& q){
    const bool on=q.sun[0].y<.05&&q.sun[1].y<.02&&number("PERI_CIV_LAMPS",1);auto& to=q.burning[on?1:0];auto& at_=q.litAt[on?1:0];const Place& p=place();      // the suns as in dark() above
    if(to&&at_!=q.hour){std::vector<int> turned;p.shopList.switched(at_,q.hour,turned);if(!turned.empty())to=nullptr;at_=q.hour;}
    if(!to){at_=q.hour;std::shared_ptr<const Posing::Burnt> known;if(steady())for(const auto& b:q.burnt)if(b->on==on&&b->hour==q.hour)known=b;const bool again=known&&LampPool::on();
        auto c=again?std::shared_ptr<Crowd>(new Crowd(*q.kept),[known](Crowd* x){LampPool::get().give(known,std::move(x->light));delete x;}):std::make_shared<Crowd>(*q.kept);c->light.clear();c->airy.clear();
        if(again)LampPool::get().take(known,c->light);else if(known)c->light=known->light;else if(!ShopFronts::on()){if(on)c->light=p.lamps;else if(number("PERI_CIV_LAMPS",1))for(size_t i:p.workLamps)c->light.push_back(p.lamps[i]);}else if(number("PERI_CIV_LAMPS",1))for(size_t i=0;i<p.lamps.size();++i)if(((on||p.shopList.ofLamp[i]>=0)&&p.shopList.burns(i,q.hour))||(!on&&std::binary_search(p.workLamps.begin(),p.workLamps.end(),i)))c->light.push_back(p.lamps[i]);for(Posed& o:c->all)o.form=my::day(std::move(o.form),q.sun[0].y>=.05||q.sun[1].y>=.02);c->bulbs=c->light.size();glowing(*c);c->spread(place().lamps,known?known->town:nullptr);if(steady()&&!known){auto b=std::make_shared<Posing::Burnt>();b->on=on;b->hour=q.hour;b->light.assign(c->light.begin(),c->light.begin()+std::ptrdiff_t(c->bulbs));b->town=c->town;q.burnt.push_back(std::move(b));}to=std::move(c);}
    return to;
}
static void bake(const View& v);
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
        const auto there=[](const Where& w){const Posing& q=posing();return q.kept&&q.when==w.time&&!my::tubeStale()&&(!steady()||q.madeFor==q.hour);};      // goods and signs depend on the hour too: two hours asked for at one time (the preparation does) are two crowds
        peri::civ::ahead::add({"forms",0,[there](const Where& w)->size_t{if(there(w))return 0;posing().made.assign(place().wishes.size(),nullptr);return std::max<size_t>(1,place().wishes.size());},
            [](const Where& w,size_t i){if(i<place().wishes.size()){const Wish& q=place().wishes[i];posing().made[i]=q.make(q.seed,w.time);}},
            [](const Where& w){sail(w.time);Posing& q=posing();const Place& p=place();auto fresh=std::make_shared<Crowd>();
#ifdef CIV_GLOW
                for(size_t i=0;i<q.made.size();++i)if(q.made[i]&&dynamic_cast<const glow::Bright*>(q.made[i].get())){const int k=p.shopList.near(p.wishes[i].at);if(k>=0&&!dynamic_cast<const civ::glow::Own*>(q.made[i].get())&&!shops::isOpen(p.shopList.all[size_t(k)],q.hour))q.made[i]=std::make_shared<shops::Dark>(std::move(q.made[i]));}      // a sign goes out with its shop
#endif
                {for(size_t i=0;i<p.warePlan.of.size();++i){const shops::Front& f=p.shopList.all[i];const wares::Ware w=p.warePlan.of[i];if(!w.kind||!shops::isOpen(f,q.hour))continue;      // put away when the shop shuts
                    const P in=f.gw*(1/std::sqrt(f.gw.dot(f.gw))),along=f.gu*(1/std::sqrt(f.gu.dot(f.gu)));fresh->add({wares::form(w),f.gate-in*.34-P{0,.25,0},-along.x,along.z});}}
                {static int said=0;const bool say=said<3;said+=say;int up=0;for(const shops::Front& f:p.shopList.all){auto s=shops::stands(f,q.hour);up+=shops::isOpen(f,q.hour);if(s.form)fresh->add({std::move(s.form),s.at,s.c,s.s});}if(say&&!p.shopList.all.empty())std::fprintf(stderr,"PERI_CIV: %d of %zu shops open at %.2f h\n",up,p.shopList.all.size(),q.hour);if(const size_t n=say?p.shopList.upper.size():0){size_t on=0;for(size_t i=0;i<n;++i)on+=p.shopList.upperOn(int(i),q.hour);std::fprintf(stderr,"PERI_CIV: %zu of %zu real upper rooms lit\n",on,n);}}
                for(size_t i=0;i<q.made.size();++i)if(q.made[i])fresh->add({std::move(q.made[i]),p.wishes[i].at,std::cos(p.wishes[i].spin),std::sin(p.wishes[i].spin)});fresh->close();
                q.kept=std::move(fresh);q.burning[0]=q.burning[1]=nullptr;q.when=w.time;q.madeFor=q.hour;},there});
        const auto kept=[](const Where&){return !meansOn()||storing().done.load(std::memory_order_acquire);};
        peri::civ::ahead::add({"means of materials",0,[kept](const Where& w)->size_t{return kept(w)?0:size_t(Stored::walls+Stored::ways+Stored::metals);},
            [](const Where&,size_t n){Stored& s=storing();int i=int(n);if(i<Stored::walls){s.onWall.make(i,weather);return;}i-=Stored::walls;if(i<Stored::ways)s.onWay.make(i,weather);else s.onMetal.make(i-Stored::ways,weather);},
            [](const Where&){storing().done.store(true,std::memory_order_release);},kept});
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
            std::fprintf(stderr,"PERI_CIV: engine time %.0f, local time %.1f h, main sun %.1f and second sun %.1f degrees high, nearest thing in view %.2f m away, material %d%s\n",then,hourOf(p,a),high(a),high(b),best.t,best.mat,best.t<1.5?"  <-- TOO CLOSE TO THE LENS":"");}
    }
    static std::FILE* const probe=[]{const char* n=std::getenv("PERI_CIV_PROBE");return n?std::fopen(n,"a"):nullptr;}();
    const auto sun=[&](const float* q){return p.inside(P{q[0],q[1],q[2]}).unit();};
    // Made ahead, once per picture: prepare() runs for every strip. For stills the other strips wait here, before their first ray.
    aheadParts();
#ifdef CIV_GLOW
    static std::shared_ptr<const glow::Airy> shine;static double wide_=0;std::shared_ptr<const glow::Airy> seenAir;
#endif
    static std::mutex gate;std::shared_ptr<const Crowd> forms;peri::civ::ahead::Where where{{c.nearEye[0]*1e6,c.nearEye[1]*1e6,c.nearEye[2]*1e6},p.box.hi.x-p.box.lo.x,c.preciseTime(),2.*c.tanHalf/c.h};
    const bool makes_=false;      // civ-nextmoment.hpp asks for the things of a moment only
    // Has another strip of this very picture been here already? Then all of it is known, and nobody waits for the making of another moment.
    struct Ready {double time,hour,pixel,share[2];P eye,sun[2];std::shared_ptr<const Crowd> forms;std::shared_ptr<const void> air;};static std::mutex shortly;static std::vector<Ready> ready;const P eye_=p.inside(e),suns_[2]={sun(a),sun(b)};const double hour_=hourOf(p,a),lights_[2]={1,1};std::shared_ptr<const void> air_;
    const auto same=[](P x,P y){return x.x==y.x&&x.y==y.y&&x.z==y.z;};
    if(!boatsSail()){std::lock_guard<std::mutex> hold(shortly);for(const Ready& r:ready)if(r.time==where.time&&r.hour==hour_&&r.pixel==where.pixel&&r.share[0]==lights_[0]&&r.share[1]==lights_[1]&&same(r.eye,eye_)&&same(r.sun[0],suns_[0])&&same(r.sun[1],suns_[1])){forms=r.forms;air_=r.air;break;}}
#ifdef CIV_GLOW
    if(forms)seenAir=std::static_pointer_cast<const glow::Airy>(air_);
#endif
    if(forms&&!makes_){{std::lock_guard<std::mutex> hold(gate);my::skySun=[&]{if(c.nearBody<0)return suns_[0];const double date_=::ephemeris::solarFrame(c).date(c.preciseTime());const auto k=::ephemeris::observe(::ephemeris::positionSolar(c.nearBody,date_),::ephemeris::starsSolar(date_)).key;return p.inside(P{double(k.x),double(k.y),double(k.z)}).unit();}();}}      // as every order does
    if(forms&&makes_)return std::shared_ptr<const View>(std::shared_ptr<const View>(),reinterpret_cast<const View*>(&gate));
    if(!forms){std::lock_guard<std::mutex> hold(gate);posingFor(where.time,hour_);Posing& q=posing();q.sun[0]=suns_[0];q.sun[1]=suns_[1];q.hour=hourOf(p,a);my::skySun=[&]{if(c.nearBody<0)return q.sun[0];const double date_=::ephemeris::solarFrame(c).date(c.preciseTime());const auto k=::ephemeris::observe(::ephemeris::positionSolar(c.nearBody,date_),::ephemeris::starsSolar(date_)).key;return p.inside(P{double(k.x),double(k.y),double(k.z)}).unit();}();ahead(where,makes_?2:int(peri::civ::ahead::cores()));forms=burning(q);if(makes_)return std::shared_ptr<const View>(std::shared_ptr<const View>(),reinterpret_cast<const View*>(&gate));      // made; nothing to draw with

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
    const double hour=hourOf(p,a);
    std::shared_ptr<Kept> sky;std::shared_ptr<void> user;
    if(number("PERI_CIV_EVEN",1)&&number("PERI_CIV_TURN",1)&&number("PERI_CIV_OPEN",6)>0){      // one store per picture, shared by its strips
        const P m=sun(a),q=sun(b);std::vector<double> id{e.x,e.y,e.z,double(c.forward.x),double(c.forward.y),double(c.forward.z),double(c.right.x),double(c.right.y),double(c.right.z),double(c.tanHalf),double(c.w),double(c.h),c.preciseTime(),m.x,m.y,m.z,q.x,q.y,q.z};
        static std::mutex door;static std::vector<std::shared_ptr<Kept>> held;std::lock_guard<std::mutex> hold(door);if(!number("PERI_CIV_FRESH",0))for(const auto& q:held)if(q->key==id)sky=q;      // several cameras may be drawn at once: the last four pictures keep their store
        if(!sky){sky=std::make_shared<Kept>(id,c.w,c.h);static const size_t most=size_t(std::clamp(number("PERI_CIV_HELD",4),1,4));while(held.size()>=most)held.erase(held.begin());held.push_back(sky);}
        if(Kept::letGo()){++sky->users;user=std::shared_ptr<void>(sky.get(),[sky](void*){std::lock_guard<std::mutex> hold(door);if(--sky->users==0)sky->drop();});}}
    // How far rays for shadow, sky and mirrors look: across everything that stands here, the great forms too, not only the houses. The box of this place holds its square alone, 686 m: islands and towers threw no shadow further than that. PERI_CIV_LONGSHADE=0: as before, only to compare.
    Box3 whole_=p.box;if(number("PERI_CIV_LONGSHADE",1)&&forms&&!forms->node.empty())whole_.add(forms->node[0].lo,forms->node[0].hi);const double across_=(whole_.hi-whole_.lo).size();
    auto made=std::make_shared<View>(View{p,p.inside(e),{sun(a),sun(b)},{ra,rb},std::clamp(number("PERI_CIV_OPEN",6),0,64),std::clamp(number("PERI_CIV_SUN",4),1,64),across_,probe,std::move(forms),hour,number("PERI_CIV_MORE",0),number("PERI_CIV_TURN",1)!=0,
        p.inside(P{c.forward.x,c.forward.y,c.forward.z}),p.inside(P{c.right.x,c.right.y,c.right.z}),p.inside(P{c.up.x,c.up.y,c.up.z}),c.h*.5/c.tanHalf,c.w,c.h,std::move(sky)});made->user=std::move(user);
    if(sunlist::Picture<Crowd>::wanted())made->list=sunlist::carved(std::make_shared<sunlist::Picture<Crowd>>(p.kit.lib.f,p.root,made->forms,made->sun,made->radius,made->eye,1/made->scale,made->reach),p.hollows);
#ifdef CIV_GLOW
    made->shine=std::move(seenAir);
#endif
    if(number("PERI_CIV_TEST",0))made->test=int((c.preciseTime()-std::floor(c.preciseTime()))*64+.5);      // 64ths of the engine's time choose the test: several in one run
    if(dark(*made)&&number("PERI_CIV_LAMPS",1)&&!made->forms->all.empty()){      // forms hand over the lamps near this eye; one list per picture, shared by its strips
        static std::mutex door;static std::shared_ptr<const std::vector<LampSpot>> last;static const Crowd* of=nullptr;static P eye{1e30,0,0};std::lock_guard<std::mutex> hold(door);
        if(!last||of!=made->forms.get()||(eye-made->eye).size()>1e-6){auto all=std::make_shared<std::vector<LampSpot>>(made->forms->light);const size_t was=all->size();std::vector<FormLamp> one;
            for(const Posed& q:made->forms->all){one.clear();q.form->lamps(q.into(made->eye-q.at),one);for(const FormLamp& s:one){const P at=q.at+q.back(s.at),aim=q.back(s.aim);LampSpot l;l.at[0]=float(at.x);l.at[1]=float(at.y);l.at[2]=float(at.z);l.aim[0]=float(aim.x);l.aim[1]=float(aim.y);l.aim[2]=float(aim.z);
                l.power[0]=float(s.power.x);l.power[1]=float(s.power.y);l.power[2]=float(s.power.z);l.size=float(s.size);l.edge=float(s.edge);l.full=float(s.full);l.reach=float(s.reach);all->push_back(l);}}
            if(number("PERI_CIV_CHECK",0))std::fprintf(stderr,"PERI_CIV: %zu lamps from forms near this eye, %zu from the place\n",all->size()-was,was);last=std::move(all);of=made->forms.get();eye=made->eye;}
        made->lit=last;}
    if(made->kept&&number("PERI_CIV_STORE",0)){where.view=made.get();std::call_once(made->kept->baked,[&]{std::lock_guard<std::mutex> hold(gate);posingFor(where.time,hour_);Posing& q=posing();q.sun[0]=suns_[0];q.sun[1]=suns_[1];q.hour=hour_;ahead(where);});}      // as in delivery A: only the stored sky is left to make here, and under the lock
    return made;
}
static bool blocked(const View& v,P o,P d,double far){
    Found h;h.t=far;if(v.at.trace(o,d,1e-3,h,true))return true;
    return v.forms->walk(o,d,1e-3,far,[&](const Posed& q){const P a=q.into(o-q.at),b=q.into(d);return q.near(a,b,1e-3,far)&&q.form->blocks(a,b,1e-3,far,0);});
}
// PERI_CIV_SUN8=1: rays to the sun go through the great forms eight at a time (Form::sun8). Same rays, same bodies, same answers as blocked() one by one. All arrays hold 8.
static bool sun8On(){static const bool q=number("PERI_CIV_SUN8",0)!=0;return q;}
static unsigned blocked8(const View& v,const P* o,const P* d,unsigned want){
    unsigned shut=0;for(int j=0;j<8;++j)if(want>>j&1){Found h;h.t=v.reach;if(v.at.trace(o[j],d[j],1e-3,h,true))shut|=1u<<j;}
    if(v.forms->empty())return shut;const Posed* form[8];unsigned of[8];int m=0;
    for(int j=0;j<8;++j)if((want&~shut)>>j&1)if(v.forms->walk(o[j],d[j],1e-3,v.reach,[&](const Posed& q){const P a=q.into(o[j]-q.at),b=q.into(d[j]);if(!q.near(a,b,1e-3,v.reach))return false;if(!q.form->sunWide())return q.form->blocks(a,b,1e-3,v.reach,0);
        int k=0;while(k<m&&form[k]!=&q)++k;if(k==m){if(m==8)return q.form->blocks(a,b,1e-3,v.reach,0);form[m]=&q;of[m++]=0;}of[k]|=1u<<j;return false;}))shut|=1u<<j;
    for(int k=0;k<m;++k){const unsigned ask=of[k]&~shut;if(!ask)continue;const Posed& q=*form[k];P a[8],b[8];const int some=__builtin_ctz(ask);for(int j=0;j<8;++j){const int i=ask>>j&1?j:some;a[j]=q.into(o[i]-q.at);b[j]=q.into(d[i]);}shut|=q.form->sun8(a,b,v.reach,ask)&ask;}
    return shut;}
// Free share of a sun's disc. Fixed points on the disc: nothing flickers, the half shadow has as many steps as rays.
static double thinned(const View& v,P o,P d){                       // share of light that thin layers let through, along the sun's middle
    double f=1;v.forms->walk(o,d,1e-3,v.reach,[&](const Posed& q){const P a=q.into(o-q.at),b=q.into(d);if(q.near(a,b,1e-3,v.reach))f*=q.form->open(a,b,1e-3,v.reach);return f<=0;});return f;
}
static float discOf(const View& v,int k,P from,int rays);
static float disc(const View& v,int k,P from,int rays){
    bool veiled=true;
    const float free=v.list&&v.list->can(rays)?v.list->free(k,from,rays,veiled,[&](P d){return blocked(v,from,d,v.reach);}):discOf(v,k,from,rays);return free>0&&veiled&&!v.forms->empty()?free*float(thinned(v,from,v.sun[k])):free;}
static float discOf(const View& v,int k,P from,int rays){
    const P s=v.sun[k];if(rays<2)return blocked(v,from,s,v.reach)?0.f:1.f;
    const P a=(std::abs(s.y)<.9?P{0,1,0}:P{1,0,0}).cross(s).unit(),b=s.cross(a);int seen=0;
    for(int i=0;i<rays;++i){const double r=v.radius[k]*std::sqrt((i+.5)/rays),q=2.399963*i;seen+=!blocked(v,from,(s+a*(r*std::cos(q))+b*(r*std::sin(q))).unit(),v.reach);}
    return float(seen)/rays;
}
// One ray: true if it leaves our city, else the light of the wall it meets, added to `sky` and `suns`.
static bool look(const View& v,double j1,double j2,P o_,P way,double far,double px_,int q,P& sky,P (&suns)[2],double* first=nullptr,P* land=nullptr,int spread=1,int most_=3){
    // Up to three walls one after the other: a room behind an opening gets its light from its own floor and walls.
    P on=o_,to=way,left{1,1,1};
    for(int turn=0;turn<most_;++turn){
        Found w;w.t=turn?40:far;FormHit g;const bool wall=v.at.trace(on,to,1e-3,w),body=!v.forms->empty()&&meet(v,on,to,1e-3,wall?w.t:turn?40:far,px_,g);
        if(!wall&&!body){if(!turn)return true;P& to_=land&&to.y<0?*land:sky;to_=to_+left;return false;}
        if(!turn&&first)*first=body?g.t:w.t;
        P m=body?g.flat:w.n;if(m.dot(to)>0)m=m*-1.;Surface o;Drape veil_;bool thin_=false;const double run=body?g.t:w.t,wide=std::max(px_,.002)*(px_>.1||turn?1:run);
        if(body)o.colour=g.colour;else if(plain())o=grey(m);else if((thin_=drape(w,wide,veil_)))o=veil_.r.s;else{wall::Cause of;of.house=homeOf(w);v.at.aging(of,on+to*run,m);double wide_=wide;if(const Stored* s=stored()){of.stored(&s->onWall,v.at.above(on+to*run));if(px_>.1||turn)wide_=std::max(wide,wall::Means::to);}o=wall::surface(w.mat,w.local,w.ln.unit(),wide_,w.key,weather,of);}
        const P spot=on+to*run+m*.01,was=left;left={left.x*o.colour.x,left.y*o.colour.y,left.z*o.colour.z};
        for(int k=0;k<2;++k){const double z=m.dot(v.sun[k]);if(z>0&&!blocked(v,spot,v.sun[k],v.reach))suns[k]=suns[k]+left*z;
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
// what the furnished rooms behind a window give back of one lux of day on the pane, mean over uses, houses and directions: for windows from afar and in mirrors
static const P& hallRooms(){static const P mean_=[]{P sum;int n=0;for(int u=0;u<6;++u)for(int f=0;f<16;++f){Solid s_;s_.kind=Box;s_.mat=Pane;s_.c={0,0,0};s_.u={1,0,0};s_.v={0,1,0};s_.w={0,0,1};s_.h={1.39,1.5,.01};Rooms::glaze(s_,f+1,4.5,1.65,9.,u,3,3.3);Found e;e.what=&s_;e.ln={0,0,1};e.local={0,0,.01};e.ax[0]={1,0,0};e.ax[1]={0,1,0};e.ax[2]={0,0,1};e.owner=unsigned(f)*2654435761u+97u*unsigned(u);e.key=unsigned(f)*7919u;e.mat=Pane;
                    for(const P& w:{P{0,0,-1},P{.7,-.25,-.7},P{-.7,-.25,-.7},P{0,-.7,-.7}}){e.ld=w.unit();sum=sum+rooms().look(e,1e3,12.).day;++n;}}return sum*(1./n);}();return mean_;}
static P atNight(const View& v,P o,P to,double far,double pixel,double before,double spread,bool bulbs){
    const Forest& f=v.at.kit.lib.f;Found w;w.t=far;FormHit g;const bool wall=f.trace(v.at.root,o,to,1e-3,w);const double near_=wall?w.t:far,wide=pixel*(1+before/std::max(.3,near_))+spread;
    const bool body=!v.forms->empty()&&meet(v,o,to,1e-3,near_,wide,g);const double run=body?g.t:near_;P sum{0,0,0};
    if(wall||body){
        const P on=o+to*run;P m=body?g.flat:w.n,colour;if(m.dot(to)>0)m=m*-1.;bool matt=true;
        if(body){colour=g.colour;sum=g.glow;if(!bulbs&&.2126*sum.x+.7152*sum.y+.0722*sum.z>25)sum=P{0,0,0};if(dark(v))sum=sum+g.lamp;if(g.windows.glass>0)sum=sum+civ::farwindows::light(rooms(),g.windows,v.hour)*(M_PI/250);}      // a mirror shows what lies in lamp light, too. Over 2000 cd/m2: a bulb of a stall or sign, see glossOf
        else if(w.mat==Lamp){if(bulbs&&v.at.shopList.burnsAt(on,v.hour))sum=v.at.tint(on,w.what?std::max({w.what->h.x,w.what->h.y,w.what->h.z}):0,w.what&&w.what->kind==Cylinder)*(Place::shining*M_PI/250);matt=false;}
        else if(w.mat==Pane||w.mat==Shopfront||w.mat==Workpane){Found look=w;const Inside room=rooms().look(look,std::max(.01,run*wide),v.hour,v.sun);if(room.glass){sum=room.glow*(.92*M_PI/250);matt=false;}else colour={.1,.1,.1};}
        else if(plain())colour={.4,.36,.3};
        else{wall::Cause of;of.house=homeOf(w);double px=std::max(.01,run*wide);if(const Stored* s=stored()){of.stored(&s->onWall,v.at.above(on));px=std::max(px,wall::Means::to);}colour=wall::surface(w.mat,w.local,w.ln.unit(),px,w.key,weather,of).colour;}
        if(matt){
            P all{0,0,0};int asked=0;for(int n:v.forms->nearest(on,true)){const LampSpot& l=v.forms->light[size_t(n)];const P e=P{l.at[0],l.at[1],l.at[2]}-on;const double rr=e.dot(e),r=std::sqrt(rr),c=e.dot(m)/std::max(r,1e-6);if(c<=0||r>l.reach)continue;
                const auto soft_=[](double x){x=std::clamp(x,0.,1.);return x*x*(3-2*x);};const double beam=l.edge<=-1?1:soft_((-(e.x*l.aim[0]+e.y*l.aim[1]+e.z*l.aim[2])/r-l.edge)/std::max(1e-3f,l.full-l.edge)),give=c*beam*soft_((l.reach-r)/(l.reach/3))/(rr+l.size*l.size);if(give*std::max({l.power[0],l.power[1],l.power[2]})<.002)continue;
                if(asked<3){++asked;if(r>l.size+.12&&blocked(v,on+m*.01,e*(1/r),r-l.size-.08))continue;}all=all+P{l.power[0],l.power[1],l.power[2]}*give;}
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
        const LampSpot& l=v.forms->light[size_t(k)];const P e=P{l.at[0],l.at[1],l.at[2]}-from;const double rr=e.dot(e),r=std::sqrt(rr);const P to=e*(1/std::max(r,1e-6));const double nl=n.dot(to);if(nl<=.001||to.dot(flat)<=.001||r>l.reach)continue;
        const auto soft_=[](double x){x=std::clamp(x,0.,1.);return x*x*(3-2*x);};const double beam=l.edge<=-1?1:soft_((-(to.x*l.aim[0]+to.y*l.aim[1]+to.z*l.aim[2])-l.edge)/std::max(1e-3f,l.full-l.edge));if(beam<=0)continue;
        const P h=(to-d).unit();const double nh=std::clamp(n.dot(h),0.,1.),a=std::min(1.,a0+.5*l.size/std::max(r,.1)),q=nh*nh*(a*a-1)+1,D=a0*a0/(M_PI*q*q),V=.5/(nl*std::sqrt(nv*nv*(1-a0*a0)+a0*a0)+nv*std::sqrt(nl*nl*(1-a0*a0)+a0*a0)),c=std::pow(1-std::clamp(h.dot(to),0.,1.),5);
        const double give=M_PI*D*V*nl*beam*soft_((l.reach-r)/(l.reach/3))/(rr+l.size*l.size);const P one{give*l.power[0]*(f.x+(1-f.x)*c),give*l.power[1]*(f.y+(1-f.y)*c),give*l.power[2]*(f.z+(1-f.z)*c)};
        if(std::max({one.x,one.y,one.z})<4e-5)continue;if(r>l.size+.12&&blocked(v,from,to,r-l.size-.08))continue;sum=sum+one;}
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
    static const int order[16]={0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5};const int cell=v.turn?order[place]:0;j1=v.turn?(cell+.5)/16:.5;j2=v.turn?(cell*7%16)/16.:0;
}
// Sky and the walls around: rays spread by the cosine. Where one meets a wall, that wall's own sunlight comes back once.
static bool splitShade(){static const bool on=number("PERI_CIV_SHADE",0)>0;return on;}
static Gathered gather(const View& v,P p,P flat,int place){
    Gathered g;g.p=p;g.flat=flat;g.any=true;double j1,j2;turns(v,place,j1,j2);const P from=p+flat*(.004+1e-9*(p-v.eye).size()),side=(std::abs(flat.y)<.9?P{0,1,0}:P{1,0,0}).cross(flat).unit(),over=flat.cross(side);
    for(int n=v.open;;n=v.more){
        int free=0,upAll=0,upFree=0,downAll=0,downFree=0;P sky{0,0,0},land{0,0,0},toward{0,0,0},back[2]{{0,0,0},{0,0,0}};
        for(int q=0;q<n;++q){
            const double e2=(q+j1)/n,e=std::sqrt(e2),c=std::sqrt(1-e2),a=2.399963*q+.4+6.2831853*j2;const P way=flat*c+side*(e*std::cos(a))+over*(e*std::sin(a));
            ++(way.y<0?downAll:upAll);
            if(!look(v,j1,j2,from,way,40,.4,q,sky,back,nullptr,splitShade()?&land:nullptr))continue;
            ++(way.y<0?downFree:upFree);
#ifdef CIV_HITS_TOWARD
            if(way.y<0){if(!splitShade())sky=sky+P{.15,.2,.13};continue;}                  // what leaves the city downwards meets land, as in sky-2: a guess for its light
#endif
            ++free;toward=toward+way;
        }
        g.up[0]=double(upFree)/n;g.up[1]=double(upAll)/n;g.down[0]=double(downFree)/n;g.down[1]=double(downAll)/n;
        g.seen=double(free)/n;g.toward=toward*(1./n);g.around=sky*(1./n);g.aroundLand=land*(1./n);for(int k=0;k<2;++k)g.back[k]=back[k]*(1./n);
        if(n!=v.open||v.more<=v.open||free==n||(splitShade()&&upFree+downFree==n))return g;              // more rays only where something stands in the way
    }
}
// PERI_CIV_STORE=1: the same light from sky-1, for everything that stands still. Made by the first strip; the others wait: for stills, never for flight.
static void bake(const View& v){
    using namespace peri::civ;const auto start=std::chrono::steady_clock::now();View still=v;{auto none=std::make_shared<Crowd>();none->close();still.forms=std::move(none);}
    auto store=std::make_unique<SkyStore>();store->pixel=float(1/v.scale);SkyBake b;b.scene=&still;b.rays=number("PERI_CIV_CELL",64);b.threads=6;
    b.face=[](const void* s,const double* o,const double* d,double far,double& t,double* n){const View& w=*static_cast<const View*>(s);Found h;h.t=far;if(!w.at.trace({o[0],o[1],o[2]},{d[0],d[1],d[2]},1e-6,h))return false;t=h.t;n[0]=h.n.x;n[1]=h.n.y;n[2]=h.n.z;return true;};
    b.look=[](const void* s,int q,double j1,double j2,const double* o,const double* d,double& first,double* sky,double (*sun)[3]){
        P a{0,0,0},c[2]{{0,0,0},{0,0,0}};const bool out=look(*static_cast<const View*>(s),j1,j2,{o[0],o[1],o[2]},{d[0],d[1],d[2]},40,.4,q,a,c,&first);sky[0]=a.x;sky[1]=a.y;sky[2]=a.z;for(int k=0;k<2;++k){sun[k][0]=c[k].x;sun[k][1]=c[k].y;sun[k][2]=c[k].z;}return out;};
    for(int j=0;j<v.h;++j)for(int i=0;i<v.w;++i){
        const P way=(v.ahead+v.right*((i+.5-v.w*.5)/v.scale)+v.over*((j+.5-v.h*.5)/v.scale)).unit();Found h;h.t=longest();if(!v.at.kit.lib.f.trace(v.at.root,v.eye,way,.02,h))continue;
        const P p=v.eye+way*h.t,n=h.n.dot(way)>0?h.n*-1.:h.n;const float a[3]={float(p.x),float(p.y),float(p.z)},c[3]={float(n.x),float(n.y),float(n.z)};b.want(*store,a,c,float(h.t));
    }
    const double asked=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();b.bake(*store);
    std::fprintf(stderr,"PERI_CIV: stored sky: %zu blocks, %zu cells, %zu of them measured with %d rays, %.2f %% started inside a body, %.1f MB; %.1f s to ask, %.1f s to bake\n",b.result.blocks,b.result.cells,b.result.nodes,b.rays,b.result.inside,store->bytes()/1e6,asked,std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count()-asked);
    v.kept->store=std::move(store);
}
// The pixel's own light, evened out over the 5 x 5 pixels around it, outer ones half: every one of the 16 sets then counts the same.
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
            if(!v.forms->empty()&&(Kept::once()?meetEyed(v,i,j,way,found?h.t:longest(),way.dot(v.ahead)/v.scale,form):meet(v,v.eye,way,.02,found?h.t:longest(),(evenWidth()?way.dot(v.ahead):1.)/v.scale,form,true))){found=true;n=form.flat;t=form.t;}
            if(found){if(n.dot(way)>0)n=n*-1.;entry=gather(v,v.eye+way*t,n,(i&3)|(j&3)<<2);}
            state.store(2,std::memory_order_release);
        }else while(state.load(std::memory_order_acquire)!=2)std::this_thread::yield();      // the maker never waits for anybody
        return entry;
    };
    Gathered sum;sum.p=p;sum.flat=flat;sum.any=true;double all=0;const double foot=(p-v.eye).size()/v.scale;
    for(int j=-2;j<=2;++j)for(int i=-2;i<=2;++i){
        if(x+i<0||y+j<0||x+i>=k.w||y+j>=k.h)continue;const Gathered& g=made(x+i,y+j);if(!g.any||g.flat.dot(flat)<.92)continue;
        const P off=g.p-p;if(std::abs(off.dot(flat))>.2*off.size()+.05*foot+1e-3)continue;      // another surface, a step or an edge
        const double w=(std::abs(i)==2?.5:1.)*(std::abs(j)==2?.5:1.);all+=w;for(int q=0;q<2;++q){sum.up[q]+=g.up[q]*w;sum.down[q]+=g.down[q]*w;}sum.seen+=g.seen*w;sum.around=sum.around+g.around*w;sum.aroundLand=sum.aroundLand+g.aroundLand*w;sum.toward=sum.toward+g.toward*w;for(int q=0;q<2;++q)sum.back[q]=sum.back[q]+g.back[q]*w;
    }
    if(!(all>0))return gather(v,p,flat,place);const double u=1/all;sum.seen*=u;sum.around=sum.around*u;sum.aroundLand=sum.aroundLand*u;sum.toward=sum.toward*u;for(int q=0;q<2;++q)sum.back[q]=sum.back[q]*u;return sum;
}
unsigned trace(const View& v,const Rays& r_,int lanes,Hits& out){
    // Our great bodies ask for the sun after the loop, all lanes together: one direction, neighbouring points. a, b: which point stands for the hit itself and for what is outside its group, -1: turned away.
    struct Waits {int lane;double groups,lit;int a,b;};const bool wide8=sun8On()&&v.rays==1&&!v.list;Waits waits[2][most];P sunAt[2][2*most];int waitN[2]={0,0},sunN[2]={0,0};
    unsigned all=0;const Forest& f=v.at.kit.lib.f;Rays bare;if(v.test&2){bare=r_;for(int i=0;i<lanes;++i)if(bare.far[i]>.05f)bare.far[i]=1e6f;}const Rays& r=v.test&2?bare:r_;      // test 2: as if the engine's land were not there
    const peri::civ::SkyStore* store=v.kept?v.kept->store.get():nullptr;unsigned later=0;alignas(64) float at[3][most]{},up[3][most]{},away_[most]{};
    for(int i=0;i<lanes;++i){
        const P world{r.d[0][i],r.d[1][i],r.d[2][i]};
        if(v.probe&&r.far[i]<1e5f){static std::mutex one;const P q=v.at.origin+v.at.outside(v.eye)+world*double(r.far[i]);std::lock_guard<std::mutex> hold(one);std::fprintf(v.probe,"%.3f %.3f %.3f %.3f\n",q.x,q.y,q.z,double(r.far[i]*r.pixel[i]));}
        // Land at the lens itself: the eye stands lower than the engine's uncut land. In a cut lane or a hall we look on, anywhere else it is land.
        const bool under=!(r.far[i]>.05f);if(under){if(!(r.far[i]>=0))continue;double over=-1e9;const double y=v.at.cut(v.eye.x,v.eye.z,&over);if(!(v.eye.y>y-.05&&v.eye.y<over)&&!v.at.hollows.at(v.eye))continue;}
        const P d=v.at.inside(world);Found h;h.t=r.far[i];double lift=0;bool found,own=false;FormHit form;const Hollow* hall=nullptr;double open_=0,cover=-1e9;      // open_: so far the way is dug free behind the engine's land, cover: height of that land
        {Span s{spent.hit};++spent.rays;found=f.trace(v.at.root,v.eye,d,.02,h);
            // PERI_CIV_DEEPCUT=metres: a town far below the land brings its own closed rock; behind land that is cut away the eye looks on that far, without marching. Unset or 0: as before.
            static const double deep_=number("PERI_CIV_DEEPCUT",0);
            if(deep_>0&&!v.at.cuts.empty()&&r.far[i]<1e9f&&!found){const P p=v.eye+d*double(r.far[i]);double over=-1e9;const double y=v.at.cut(p.x,p.z,&over);if(p.y>y-.05&&p.y<over){open_=double(r.far[i])+deep_;cover=p.y;}}
            else if(!v.at.cuts.empty()&&r.far[i]<1e9f&&60>.5*r.far[i]*r.pixel[i]&&!found){          // the engine's land covers a way here: look through it, but only down to the paving
                const P p=v.eye+d*double(r.far[i]);double over=-1e9;const double y=v.at.cut(p.x,p.z,&over);
                if(p.y>y-.05&&p.y<over){
                    double leave=r.far[i],sunk_=1e9;while(leave<r.far[i]+(under?600:60)){const P q=v.eye+d*leave;const double low_=v.at.cut(q.x,q.z);if(low_>1e8)break;if(sunk_>1e8&&q.y<low_-.1)sunk_=leave;leave+=under?std::max(.2,.01*leave):.2;}
                    Found g;g.t=leave+.6;if(f.trace(v.at.root,v.eye,d,std::max(.02,r.far[i]-.05),g)){h=g;found=true;lift=std::max(0.,p.y-(v.eye+d*g.t).y);}
                    static const bool people_=[]{const char* e=std::getenv("PERI_CIV_THROUGH");return e&&std::atof(e)!=0;}();if(people_){open_=std::min(leave,sunk_);cover=p.y;}
                }
            }
            if(!v.at.hollows.empty()&&!found&&r.far[i]<1e9f)if((hall=v.at.hollows.at(v.eye+d*double(r.far[i])))){      // the land here is the mouth of a hall: look on into it
                Found g;g.t=longest();const bool rock=v.at.hollows.rock(v.eye,d,double(r.far[i]),g,true);Found b;b.t=rock?g.t:double(r.far[i])+hall->front+hall->deep;
                if(f.trace(v.at.root,v.eye,d,std::max(.02,r.far[i]-.05),b)){h=b;found=true;}else if(rock){h=g;found=true;}else hall=nullptr;
            }
            const auto met=[&]{const double far=found?h.t:std::max(open_,under?0.:double(r.far[i]));
                if(Kept::once()&&v.kept&&!under){const double z=d.dot(v.ahead);if(z>0){const double a=d.dot(v.right)/z*v.scale+v.w*.5,b=d.dot(v.over)/z*v.scale+v.h*.5;const int x=int(std::floor(a)),y=int(std::floor(b));
                    if(x>=0&&y>=0&&x<v.kept->w&&y<v.kept->h&&std::abs(a-x-.5)<.02&&std::abs(b-y-.5)<.02){const P way=(v.ahead+v.right*((x+.5-v.w*.5)/v.scale)+v.over*((y+.5-v.h*.5)/v.scale)).unit();const double wide=way.dot(v.ahead)/v.scale;if(std::abs(r.pixel[i]-wide)<1e-3*wide)return meetEyed(v,x,y,way,far,wide,form);}}}
                return meet(v,v.eye,d,.02,far,r.pixel[i],form);};
            if(!v.forms->empty()&&met()){own=found=true;lift=open_>0&&form.t>r.far[i]?std::max(0.,cover-(v.eye+d*form.t).y):0;if(form.t<r.far[i])hall=nullptr;h.t=form.t;h.n=form.flat;}}
        double glassT=0;P glassN{0,1,0};if(found&&v.at.clear>=0&&!(own&&form.pane)){Found g;g.t=h.t;if(f.trace(v.at.clear,v.eye,d,.02,g)){glassT=g.t;glassN=g.n;}}      // the eye looks through it
        if(!found)continue;++spent.hits;
        double closed=0;                                            // the seam between two pieces of a way is no slot: what lies in it is lit as if level with the paving
        const double t=h.t,px=t*r.pixel[i]/std::max(.15,std::abs(h.n.dot(d)));Surface s;wall::Cause cause;way::Ground paved;track::Track soil;soil.kind=0;double seenSoil=0,asked=0,shift=0;bool onWay=false,thin=false,laid=false;sett::Lane lane;const square::Square* ground=nullptr;double gx=0,gz=0,worn=0;const Solid* plate=nullptr;P spot;Drape veil;Piece piece;
        P flat=h.n;if(flat.dot(d)>0)flat=flat*-1.;
        if(own){s.colour=form.colour;s.rough=form.rough;s.metal=form.metal;}
        else if(v.at.standIn(h.what)){s=grey(h.ln.unit());s.colour={.9,.05,.45};}
        else if(plain())s=grey(h.ln.unit());
        else{                                                       // land under the wall is not known here: damp and splashes only above our own bodies
            Span whole{spent.skin};++spent.skins;
            const Stored* means=stored();const double fine=std::max(t*r.pixel[i],px/6);const bool close=!means||wall::Means::details(fine);
            static const bool lean=number("PERI_CIV_CAUSELEAN",0)!=0;const bool unread=lean&&((h.mat==Slab&&h.what&&v.at.ground(h.what))||[&]{const Piece q=pieceOf(h);return q.isWood||q.isMetal;}());
            if(!unread){
            if(close){Span part{spent.cause};cause=wall::causes(v.eye+d*t,flat,{0,1,0},px,[&](P o,P way,double far){Found w;w.t=far;return v.at.trace(o,way,1e-3,w)?w.t:far;});
                if(wall::Means::aged()&&cause.ground<2.9){Found w;w.t=3;const double low=v.at.trace(v.eye+d*t+flat*.42,{0,-1,0},1e-3,w)?w.t:1e9;if(low>cause.ground+.06)cause.ground=low;}}
            double atFoot=1e9;if(!v.at.shores.empty()&&(wall::kind(h.mat)==wall::Render||h.mat==Sand||h.mat==Ashlar)&&std::abs(flat.y)<.3){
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
            cause.house=homeOf(h);if(means)cause.stored(&means->onWall,atFoot<1e8?atFoot:v.at.above(v.eye+d*t));
            if(close){Span part{spent.shade};cause.shade=wall::shaded(flat,{0,1,0},v.at.inside({0,1,0}).unit());}
            v.at.aging(cause,v.eye+d*t,flat);
            }
            if(h.mat==Slab&&h.what)if(const Place::Paved* g=v.at.ground(h.what)){paved=g->g;paved.water=wetness();if(means)paved.far=&means->onWay;paved.shade=std::clamp(1-flat.dot(v.at.inside({0,1,0}).unit()),0.,1.)*.5;onWay=true;      // shade: a stand-in, no neighbours counted
                if(g->as>=0){plate=&f.part[v.at.root].solid[size_t(g->as)];g=v.at.ground(plate);h.ln=plate->v;}else plate=h.what;
                spot=h.local+plate->u*g->phase;
                if(g->kind){soil.kind=g->kind;soil.half=paved.half;soil.use=paved.use;soil.shade=paved.shade;shift=g->shift;if(g->yard>=0)soil.walked=track::tread(v.at.yards[size_t(g->yard)],h.local.x,h.local.z,px);}else soil.kind=0;
                if(setts()&&!paved.stairs&&!g->kind){
                    laid=true;lane=settLane(paved,weather);v.at.layAs(lane);ground=v.at.squareOf(paved.seed);const P l{d.dot(h.ax[0]),d.dot(h.ax[1]),d.dot(h.ax[2])};const double s0=spot.dot(plate->u),t0=(spot-plate->c).dot(plate->w),m=plate->c.dot(plate->u)+g->phase;double s1=s0,t1=t0;
                    if(ground){gx=h.local.x;gz=h.local.z;worn=square::wear(*ground,gx,gz);if(plate==h.what&&h.ln.y>.9){square::sink(*ground,gx,gz,worn,l.x,l.z,l.y,fine);}}else
                    if(plate==h.what&&sett::sink(lane,s1,t1,l.dot(plate->u),l.dot(plate->w),l.dot(plate->v),fine,m-plate->h.x,m+plate->h.x))spot=spot+plate->u*(s1-s0)+plate->w*(t1-t0);
                }
                if(!paved.stairs&&plate==h.what){const Solid& q=*h.what;const bool end=std::abs(h.ln.dot(q.v))<.5;if(!end&&v.at.beneath.count(int(&q-v.at.kit.lib.f.part[v.at.root].solid.data())))closed=.034;else if(end&&std::abs(h.ln.dot(q.u))>.5&&q.h.y-(h.local-q.c).dot(q.v)<.035){closed=.035;h.ln=flat=q.v;}}}
            thin=!onWay&&drape(h,px,veil);
            if(!thin&&!onWay)piece=pieceOf(h);
            if(means)piece.use.far=&means->onMetal;
            const auto skin=[&](P add,double wide){if(onWay&&soil.kind){double c=1;const P q=h.local+add;const Surface o=track::surface(q,(q-plate->c).dot(plate->w)+shift,h.ln.unit(),wide,weather,soil,&c);seenSoil+=c;++asked;return o;}return piece.isWood?wood::surface(piece.body,h.local+add,h.ln.unit(),wide,h.key,weather):piece.isMetal?metal::surface(piece.body,h.local+add,h.ln.unit(),wide,h.key,weather,piece.use):laid&&ground?square::surface(*plate,spot,gx+P(add).x,gz+P(add).z,h.ln.unit(),wide,h.key,weather,*ground,lane.earth):laid?sett::surface(*plate,spot+add,h.ln.unit(),wide,h.key,weather,lane):onWay?way::surface(*plate,spot+add,h.ln.unit(),wide,h.key,weather,paved):wall::surface(h.mat,h.local+add,h.ln.unit(),wide,h.key,weather,cause);};
            // What a pixel covers on a face seen at a low angle is long and narrow. One look with the long side as its width would blur stones away that are many pixels wide:
            // so up to six looks along it, each as wide as the pixel. The width changes smoothly with distance and angle, only the number of looks goes in steps.
            const int looks=thin||looksMost()==1||fine>.7?1:std::clamp(int(std::ceil(px/fine-1e-6)),1,6);
            spent.looks+=looks;
            if(thin)s=veil.r.s;else if(looks==1)s=skin({0,0,0},px);
            else{
                P run=d-flat*d.dot(flat);run=run*(px/std::max(1e-9,run.size()));const P step{run.dot(h.ax[0]),run.dot(h.ax[1]),run.dot(h.ax[2])};P colour{0,0,0},normal{0,0,0};double rough=0,metal=0;
                for(int q=0;q<looks;++q){const Surface one=skin(step*((q+.5)/looks-.5),fine);if(!q)s=one;colour=colour+one.colour;normal=normal+one.normal.unit();rough+=one.rough;metal+=one.metal;}
                s.colour=colour*(1./looks);s.normal=normal.unit();s.rough=rough/looks;s.metal=metal/looks;
            }
        }
        out.bare[i]=0;if(asked>0){                                  // only where land lies close below; over a drop the way keeps its edge
            const double drop=(double(r.far[i])-t)*std::abs(d.y),k=std::clamp((drop-.5)/.7,0.,1.);out.bare[i]=float((1-seenSoil/asked)*(1-k*k*(3-2*k)));}
        // Windows: the room behind the pane. Units there: cd/m2, and cd/m2 per lux. In ours 1 = 250 lux = 250/pi cd/m2, so per lux becomes times pi.
        Inside room;bool pane=false;P hallDay{0,0,0};      // matt share of the rooms behind the glass for the light of a closed hall that falls on it
        if(own&&form.windows.glass>0){                                  // a wall of a form with windows: from afar the mean of the rooms, near the room itself, see civ-farwindows.hpp
            const double far_=civ::farwindows::share(form.windows);civ::farwindows::Look q;
            if(far_>0)form.glow=form.glow+civ::farwindows::light(rooms(),form.windows,v.hour)*(far_*M_PI/250);
            if(far_>0&&form.closed>0){const P mean_=hallRooms();
                const double c_=std::clamp(form.windows.facing,0.,1.);hallDay=hallDay+mean_*(form.windows.glass*(1-(.08+.92*std::pow(1-c_,5)))*far_*M_PI);}
            if(far_<1&&civ::farwindows::pane(form.windows,v.hour,q)){
                static thread_local Solid glass_;glass_=q.s;const P side=P{0,1,0}.cross(flat).unit();Found look=h;look.what=&glass_;look.mat=Pane;look.ax[0]=side;look.ax[1]=flat.cross(side);look.ax[2]=flat;look.ln={0,0,1};look.local=q.local;look.ld={d.dot(side),d.dot(look.ax[1]),d.dot(flat)};look.owner=q.owner;look.key=q.key;look.house=0;
                if(far_<=0){own=false;h=look;form.lamp={0,0,0};s=Surface{};s.normal={0,0,1};form.windows.mixed=false;form.windows.kind=q.kind;}
                else{Inside in_=rooms().look(look,px,q.hour,v.sun);{const P& l_=form.windows.lamps;in_.glow={in_.glow.x*l_.x,in_.glow.y*l_.y,in_.glow.z*l_.z};}form.glow=form.glow+in_.glow*((1-far_)*.9*M_PI/250);hallDay=hallDay+in_.day*((1-far_)*.9*M_PI);s.colour=s.colour*far_+P{.03,.036,.042}*(1-far_);s.rough=s.rough*far_+.25*(1-far_);}
            }
        }
        if(!own&&!plain()&&(h.mat==Pane||h.mat==Shopfront||h.mat==Workpane)){
            Found look=h;room=rooms().look(look,px,form.windows.glass>0&&form.windows.kind==civ::farwindows::Always?11.:v.hour,v.sun);pane=room.glass;if(form.windows.glass>0){const P& l_=form.windows.lamps;room.glow={room.glow.x*l_.x,room.glow.y*l_.y,room.glow.z*l_.z};}
            if(pane){const double f0_=glassMirror()?glassAhead(h.n.unit().dot(d)):.08;s.colour={f0_,f0_,f0_};s.metal=1;s.rough=.03;}      // two faces of clear glass mirror .08 straight on; no matt part
            else s=wall::surface(Dark,h.local,h.ln.unit(),px,h.key,weather,cause);      // bars and frames
        }
        P n=own?form.normal:(h.ax[0]*s.normal.x+h.ax[1]*s.normal.y+h.ax[2]*s.normal.z).unit();if(n.dot(d)>0)n=flat;
        const P p=v.eye+d*t,from=p+flat*(.004+closed+1e-9*t);                      // the hit is 64 bit: no more lift with distance, or contact shadows vanish in binoculars
        const auto put=[&](float (&to)[3][most],P q){to[0][i]=float(q.x);to[1][i]=float(q.y);to[2][i]=float(q.z);};
        if(!own&&!pane)if(const double dust=v.at.shopList.dusty.empty()?0:.85*v.at.shopList.dustAt(p,n)){s.colour=s.colour*(1-dust)+P{.33,.31,.28}*dust;s.rough=s.rough+(.95-s.rough)*dust;s.metal=s.metal*(1-dust);}
        if(!own&&h.mat==Lamp&&((h.what&&h.what->kind==Cylinder)?true:!ShopFronts::on()?dark(v):dark(v)?v.at.shopList.burnsAt(p,v.hour):v.at.shopList.byDay(p,v.hour))){own=true;form.glow=v.at.tint(p,h.what?std::max({h.what->h.x,h.what->h.y,h.what->h.z}):0,h.what&&h.what->kind==Cylinder)*((h.what&&h.what->kind==Cylinder?double(peri::civ::lampvalue::tubeBrightness(float(peri::civ::lampvalue::workTube*(2*h.what->h.y/1.2)),float(h.what->h.x),float(2*h.what->h.y))):Place::shining)*M_PI/250);s.colour={.6,.6,.6};s.metal=0;}      // the body that gives the light
        if(glassT>0){const int how_=glassMirror();const double k=how_==0?glass::through(glassN.dot(d)):how_==3?0.:1-glassBoth(glassN.dot(d));s.colour=s.colour*k;form.glow=form.glow*k;form.lamp=form.lamp*k;}
        put(out.flat,v.at.outside(flat));put(out.normal,v.at.outside(n));put(out.colour,s.colour);put(out.glow,own?dark(v)?form.glow+form.lamp:form.glow:P{0,0,0});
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
            const double clear=glassMirror()?1-glassBoth(h.n.unit().dot(d)):1-(.08+.92*std::pow(1-std::min(1.,std::abs(n.dot(d))),5));put(out.glow,room.glow*(clear*M_PI/250));put(out.day,room.day*(clear*M_PI));if(form.closed>0)hallDay=room.day*(clear*M_PI);
            for(int k=0;k<2;++k)if(room.sun[k].x+room.sun[k].y+room.sun[k].z>0){
                const P o=room.at[k]-h.local;put(out.sunIn[k],room.sun[k]*(clear*M_PI*disc(v,k,p+h.ax[0]*o.x+h.ax[1]*o.y+h.ax[2]*o.z+flat*.01,4)));
            }
        }
        {Span s_{spent.sun};
            const double groups=own?form.groupShare:0;for(int k=0;k<2;++k){      // civ/far: a pixel over many bodies takes the mean shadow of the group and one ray for what stands outside it
                if(wide8&&own){Waits w{i,groups,form.groupLit[k],-1,-1};if(groups<1&&flat.dot(v.sun[k])>0){w.a=sunN[k];sunAt[k][sunN[k]++]=from;}if(groups>0&&n.dot(v.sun[k])>0){w.b=sunN[k];sunAt[k][sunN[k]++]=from+v.sun[k]*form.groupReach;}waits[k][waitN[k]++]=w;(k?out.second:out.main)[i]=0;continue;}
                double free=groups<1&&flat.dot(v.sun[k])>0?disc(v,k,from,k?std::max(1,v.rays/2):v.rays):0.;if(groups>0)free=free*(1-groups)+(n.dot(v.sun[k])>0?form.groupLit[k]*disc(v,k,from+v.sun[k]*form.groupReach,1):0.)*groups;(k?out.second:out.main)[i]=float(free);}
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
            const double shut=own?form.closed:0;Gathered sky_;sky_.seen=1;sky_.toward=flat*(2/3.);if(shut>=1)sky_.seen=0;else if(store&&!own&&!hall){later|=1u<<i;const double q[3]={p.x,p.y,p.z},m[3]={flat.x,flat.y,flat.z};for(int c=0;c<3;++c)at[c][i]=float(q[c]),up[c][i]=float(m[c]);away_[i]=float(t);}else if(v.open)sky_=evened(v,d,p,flat);
            out.mirror[i]=float(sky_.seen);
            // Smooth things show the real street, not only the sky. Duller ones keep the mean over the half space.
            if(s.rough<.3){
                P away=(d-n*(2*n.dot(d))).unit();if(away.dot(flat)<.01)away=(away+flat*(.01-away.dot(flat))).unit();P sky{0,0,0},suns[2]{{0,0,0},{0,0,0}};
                static const int still=std::clamp(number("PERI_MOON_POND",5),1,16);      // the pond: the mirrored wall is met once, the light round it comes from this many fixed directions (before: the whole ray twelve times over, 2.9 to 4.5 s a region)
                out.mirror[i]=(form.closed>=1?!blocked(v,from,away,std::min(1500.,double(v.reach)))&&look(v,j1,j2,from,away,v.reach,r.pixel[i],0,sky,suns,nullptr,nullptr,1,1):look(v,j1,j2,from,away,v.reach,r.pixel[i],0,sky,suns,nullptr,nullptr,own||pane?still:1))?1.f:0.f;put(out.mirrorAround,sky);for(int k=0;k<2;++k)put(out.mirrorLit[k],suns[k]);
            }
            // At night the mirror also shows what shines by itself and what stands under lamps. Wet stone does so up to a much duller finish, less and less.
            if(const double most=onWay&&paved.water>0?.62:.3;s.rough<most&&dark(v)&&number_("PERI_CIV_NIGHT",1)){
                const P l=mirroredNight(v,from,d,n,flat,s.colour,s.metal,std::max(.02,double(s.rough)),r.pixel[i],t)*std::min(1.,(most-s.rough)/(most>.5?.14:.05));out.glow[0][i]+=float(l.x);out.glow[1][i]+=float(l.y);out.glow[2][i]+=float(l.z);}
            // Bare metal has no matt light and the renderer gives it none from lamps: a dull sheet under a lamp was black. Its broad sheen, where the mirror above ends.
            if(s.metal>.05&&s.rough>.25&&!v.forms->light.empty()&&dark(v)&&number_("PERI_CIV_NIGHT",1)){
                const P l=glossOf(v,from,d,n,flat,s.colour,s.rough)*(s.metal*std::min(1.,(s.rough-.25)/.05));out.glow[0][i]+=float(l.x);out.glow[1][i]+=float(l.y);out.glow[2][i]+=float(l.z);}
            if((own&&form.pane)||glassT>0){
                if(glassT>0){form.paneT=glassT;form.paneN=glassN;}P g=form.paneN;if(g.dot(d)>0)g=g*-1.;const P at=v.eye+d*form.paneT+g*.004;P none{0,0,0},no[2]{{0,0,0},{0,0,0}};
                out.pane[i]=1;out.paneT[i]=float(form.paneT);put(out.paneN,v.at.outside(g));
                out.paneMain[i]=g.dot(v.sun[0])>0?disc(v,0,at,v.rays):0.f;out.paneSecond[i]=g.dot(v.sun[1])>0?disc(v,1,at,std::max(1,v.rays/2)):0.f;
                out.paneMirror[i]=(form.closed>=1?!blocked(v,at,(d-g*(2*g.dot(d))).unit(),std::min(1500.,double(v.reach)))&&look(v,j1,j2,at,(d-g*(2*g.dot(d))).unit(),v.reach,r.pixel[i],0,none,no,nullptr,nullptr,1,1):look(v,j1,j2,at,(d-g*(2*g.dot(d))).unit(),v.reach,r.pixel[i],0,none,no,nullptr,nullptr,glassMirror()>0?glassSpread():1))?1.f:0.f;const bool walls_=glassMirror()>0;put(out.paneAround,walls_?none:P{0,0,0});for(int k=0;k<2;++k)put(out.paneLit[k],walls_?no[k]:P{0,0,0});       // a wall mirrored in this glass stays black for now
            }
            out.sky[i]=float(sky_.seen);
            {const double u=sky_.up[1],l=sky_.down[1],both=u+l>0?(sky_.up[0]+sky_.down[0])/(u+l):sky_.seen;      // no ray that way: the joint opening
                out.skySeen[i]=float(u>0?sky_.up[0]/u:both);out.landSeen[i]=float(l>0?sky_.down[0]/l:both);}
            if(shut>0){const float k=float(1-shut);out.sky[i]*=k;out.skySeen[i]*=k;out.landSeen[i]*=k;out.mirror[i]*=k;for(int c=0;c<3;++c)out.mirrorAround[c][i]*=k;sky_.toward=sky_.toward*k;sky_.around=sky_.around*k;sky_.aroundLand=sky_.aroundLand*k;for(P& q:sky_.back)q=q*k;}
#ifdef CIV_HITS_TOWARD
            put(out.toward,v.at.outside(sky_.toward));
#endif
            if(thin){                                               // sky on the other face of a cloth
                const P other=p-flat*(veil.thick+.004);int free=0;for(int j=0;j<8;++j){const double b=.7854*j+.4+6.2831853*j2,r=std::sqrt((j+j1)/8),z=std::sqrt(1-r*r);free+=!blocked(v,other,flat*-z+side*(r*std::cos(b*3))+over*(r*std::sin(b*3)),40);}
                put(out.beyond,veil.r.through*(free/8.));
            }
            put(out.around,sky_.around);put(out.aroundLand,sky_.aroundLand);for(int k=0;k<2;++k)put(out.bounce[k],sky_.back[k]);if(form.closed>0&&hallDay.y>0){const double c_=std::min(1.,form.closed);for(int k=0;k<2;++k){out.sunIn[k][0][i]+=float(hallDay.x*form.bounce[k].x*c_);out.sunIn[k][1][i]+=float(hallDay.y*form.bounce[k].y*c_);out.sunIn[k][2][i]+=float(hallDay.z*form.bounce[k].z*c_);}}if(pane&&form.closed>0){P m_=(d-n*(2*n.dot(d))).unit();if(m_.dot(flat)<.01)m_=(m_+flat*(.01-m_.dot(flat))).unit();const P a_=(std::abs(m_.y)<.9?P{0,1,0}:P{1,0,0}).cross(m_).unit(),b_=m_.cross(a_);const double px_=r.pixel[i];static constexpr double at_[4][2]={{-.125,-.375},{.375,-.125},{.125,.375},{-.375,.125}};
                    for(const auto& c4:at_){const P off_=(a_*c4[0]+b_*c4[1])*px_,to_=(m_+off_).unit();P o_=p+off_*t;o_=o_+flat*(.02-(o_-p).dot(flat));FormHit g_;g_.suns=v.sun;if(!meet(v,o_,to_,1e-3,9000,px_*2,g_))continue;P c_=g_.colour*(1-g_.metal);if(g_.windows.glass>0)c_=c_*(1-g_.windows.glass)+hallRooms()*(g_.windows.glass*.9*M_PI);c_=c_*.25;      // four rays inside the pixel: cables and railings in the glass stay calm
                        for(int k=0;k<2;++k){out.mirrorLit[k][0][i]+=float(c_.x*g_.bounce[k].x);out.mirrorLit[k][1][i]+=float(c_.y*g_.bounce[k].y);out.mirrorLit[k][2][i]+=float(c_.z*g_.bounce[k].z);}}}if(own)for(int k=0;k<2;++k){out.bounce[k][0][i]+=float(form.bounce[k].x);out.bounce[k][1][i]+=float(form.bounce[k].y);out.bounce[k][2][i]+=float(form.bounce[k].z);}if(own&&form.mirrored.size()>0){out.mirrorLit[0][0][i]+=float(form.mirrored.x);out.mirrorLit[0][1][i]+=float(form.mirrored.y);out.mirrorLit[0][2][i]+=float(form.mirrored.z);}}
        all|=1u<<i;
    }
    if(wide8){Span s{spent.sun};for(int k=0;k<2;++k){double seen[2*most];
        for(int a=0;a<sunN[k];a+=8){const int m=std::min(8,sunN[k]-a);P o[8],d[8];for(int j=0;j<8;++j)o[j]=sunAt[k][a+(j<m?j:0)],d[j]=v.sun[k];const unsigned shut=blocked8(v,o,d,(1u<<m)-1);
            for(int j=0;j<m;++j){const float free=shut>>j&1?0.f:1.f;seen[a+j]=free>0&&!v.forms->empty()?free*float(thinned(v,o[j],v.sun[k])):free;}}
        for(int j=0;j<waitN[k];++j){const Waits& w=waits[k][j];double free=w.a>=0?seen[w.a]:0.;if(w.groups>0)free=free*(1-w.groups)+(w.b>=0?w.lit*seen[w.b]:0.)*w.groups;(k?out.second:out.main)[w.lane]=float(free);}}}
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
int veils(const View& v,const Rays& r,int lanes,Veil out[veilsMost]){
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
// The shadow of something high up on the land: the sun is a disc, so 25 km below an island the edge is hundreds of metres broad and cables leave none. Seven looks across the disc; only where they disagree thirty more.
// Taken from the ark (agent a61a9040274ba32fd). Only where the picture allows one sun ray; PERI_CIV_WIDESUN=0: that one ray, as before.
// PERI_CIV_SUNFAN=1: the seven looks go through a form in ONE walk, as a cone that gets wider with distance; the thirty more meet only the bodies found in it. Same rays, same bodies, same answer. 0: ray by ray.
static float broad(const View& v,int k,P from,int rays){
    static const bool on=number("PERI_CIV_WIDESUN",1)!=0,fans=number("PERI_CIV_SUNFAN",0)!=0;if(!on||rays>1)return disc(v,k,from,rays);
    const P s=v.sun[k],a=(std::abs(s.y)<.9?P{0,1,0}:P{1,0,0}).cross(s).unit(),b=s.cross(a);const auto way=[&](double r,double q){return (s+a*(v.radius[k]*r*std::cos(q))+b*(v.radius[k]*r*std::sin(q))).unit();};
    float share;
    if(sun8On()){P o[8],w[8];for(P& q:o)q=from;w[0]=way(0,0);for(int i=0;i<6;++i)w[i+1]=way(.9,i*M_PI/3);w[7]=w[0];const int seen=7-__builtin_popcount(blocked8(v,o,w,127));share=seen?1.f:0.f;
        if(seen&&seen<7){int more=0;for(int a=0;a<30;a+=8){const int m=std::min(8,30-a);for(int j=0;j<8;++j){const int i=a+(j<m?j:0);w[j]=way(std::sqrt((i+.5)/30),2.399963*i);}more+=m-__builtin_popcount(blocked8(v,o,w,(1u<<m)-1));}share=more/30.f;}}
    else if(!fans){const auto free=[&](double r,double q){return !blocked(v,from,way(r,q),v.reach);};
        int seen=free(0,0);for(int i=0;i<6;++i)seen+=free(.9,i*M_PI/3);share=seen?1.f:0.f;
        if(seen&&seen<7){int more=0;for(int i=0;i<30;++i)more+=free(std::sqrt((i+.5)/30),2.399963*i);share=more/30.f;}}
    else{P w[7];w[0]=way(0,0);for(int i=0;i<6;++i)w[i+1]=way(.9,i*M_PI/3);unsigned shut=0;struct Asked {const Posed* form;unsigned shut;bool can;};Asked asked[6];int n=0;const Form* last=nullptr;
        for(int i=0;i<7;++i){Found h;h.t=v.reach;if(v.at.trace(from,w[i],1e-3,h,true)){shut|=1u<<i;continue;}
            if(v.forms->walk(from,w[i],1e-3,v.reach,[&](const Posed& q){const P o=q.into(from-q.at),d=q.into(w[i]);if(!q.near(o,d,1e-3,v.reach))return false;
                Asked* e=nullptr;for(int j=0;j<n&&!e;++j)if(asked[j].form==&q)e=&asked[j];if(!e){if(n==6)return q.form->blocks(o,d,1e-3,v.reach,0);e=&asked[n++];*e={&q,0,false};P l[7];for(int j=0;j<7;++j)l[j]=q.into(w[j]);e->can=q.form->sunFan(o,l,7,v.radius[k]*1.0001+1e-7,v.reach,e->shut);if(e->can)last=q.form.get();}
                return e->can?(e->shut>>i&1)!=0:q.form->blocks(o,d,1e-3,v.reach,0);}))shut|=1u<<i;}
        share=shut==127?0.f:1.f;
        if(shut&&shut!=127){int more=0;for(int i=0;i<30;++i){const P g=way(std::sqrt((i+.5)/30),2.399963*i);Found h;h.t=v.reach;if(v.at.trace(from,g,1e-3,h,true))continue;
            more+=!v.forms->walk(from,g,1e-3,v.reach,[&](const Posed& q){const P o=q.into(from-q.at),d=q.into(g);if(!q.near(o,d,1e-3,v.reach))return false;return q.form.get()==last?q.form->sunMore(o,d,v.reach):q.form->blocks(o,d,1e-3,v.reach,0);});}
            share=more/30.f;}}
    return share>0&&!v.forms->empty()?share*float(thinned(v,from,s)):share;
}
// THE FAR SHADOW, PERI_CIV_FARSHADE=1. What great bodies high up throw on the land is asked once for a cell of the land and kept for the next pictures, not asked again for every pixel.
// A cell lies where the sun's ray crosses a level at the height of the bodies, so it stays right while the sun wanders; the sun is taken in steps of about .0005. Cells are 2 to 4 pixels wide, blended with those of double width, so no size shows as a line.
// An entry depends on its key alone: whichever thread fills it, the same number comes out. Small bodies (craft, people, trains) move and are asked for every pixel, one ray. Below 3 to 5 m a pixel, and with a low sun, the full way takes over softly.
namespace farshade {
static bool on(){static const bool q=number("PERI_CIV_FARSHADE",0)!=0;return q;}
struct Table {static constexpr std::size_t sets=std::size_t(1)<<19;std::unique_ptr<std::atomic<std::uint64_t>[]> slot{new std::atomic<std::uint64_t>[sets*4]()};std::atomic<long long> asked{0},filled{0},direct[2]={},fast[2]={},seen{0};
    ~Table(){if(number("PERI_CIV_CHECK",0))std::fprintf(stderr,"PERI_CIV FARSHADE: %lld corners asked, %lld worked out\n",asked.load(),filled.load());}
    static Table& get(){static Table t;return t;}
    template<class Make> float value(std::uint64_t key,Make make){key^=key>>31;key*=0xBF58476D1CE4E5B9ull;key^=key>>29;key*=0x94D049BB133111EBull;key^=key>>32;
        std::atomic<std::uint64_t>* s=&slot[(key&(sets-1))*4];const std::uint64_t tag=(key>>16|1ull)<<16;static const bool count=number("PERI_CIV_CHECK",0)!=0;if(count)asked.fetch_add(1,std::memory_order_relaxed);
        for(int i=0;i<4;++i){const std::uint64_t e=s[i].load(std::memory_order_relaxed);if((e&~0xFFFFull)==tag)return float(e&0xFFFF)/65535.f;}
        const float made=std::clamp(make(),0.f,1.f);const std::uint64_t e=tag|std::uint64_t(made*65535.f+.5f);if(count)filled.fetch_add(1,std::memory_order_relaxed);
        for(int i=3;i>0;--i)s[i].store(s[i-1].load(std::memory_order_relaxed),std::memory_order_relaxed);s[0].store(e,std::memory_order_relaxed);return float(e&0xFFFF)/65535.f;}};      // the oldest of four goes
static bool shut(const View& v,P o,P d,bool great){if(great){Found h;h.t=v.reach;if(v.at.trace(o,d,1e-3,h,true))return true;}
    return v.forms->walk(o,d,1e-3,v.reach,[&](const Posed& q){if(Crowd::great(q)!=great)return false;const P a=q.into(o-q.at),b=q.into(d);return q.near(a,b,1e-3,v.reach)&&q.form->blocks(a,b,1e-3,v.reach,0);});}
static float open(const View& v,P o,P s,double radius){const P a=(std::abs(s.y)<.9?P{0,1,0}:P{1,0,0}).cross(s).unit(),b=s.cross(a);const auto free=[&](double r,double q){return !shut(v,o,(s+a*(radius*r*std::cos(q))+b*(radius*r*std::sin(q))).unit(),true);};
    int seen=free(0,0);for(int i=0;i<6;++i)seen+=free(.9,i*M_PI/3);float share=seen?1.f:0.f;if(seen&&seen<7){int more=0;for(int i=0;i<30;++i)more+=free(std::sqrt((i+.5)/30),2.399963*i);share=more/30.f;}
    if(share>0){double f=1;v.forms->walk(o,s,1e-3,v.reach,[&](const Posed& q){if(!Crowd::great(q))return false;const P x=q.into(o-q.at),d=q.into(s);if(q.near(x,d,1e-3,v.reach))f*=q.form->open(x,d,1e-3,v.reach);return f<=0;});share*=float(f);}return share;}
// p: the point on the land, wide: metres a pixel covers there.
static float free(const View& v,int k,P p,double wide,double steep,int rays){
    const P s=v.sun[k];const double far=std::clamp((wide-3)/2,0.,1.)*std::clamp((s.y-.02)/.02,0.,1.);
    static const bool count=number("PERI_CIV_CHECK",0)!=0;if(count){Table& t=Table::get();++(far>0&&v.forms->stand?t.fast:t.direct)[k];if(++t.seen%4000000==0)std::fprintf(stderr,"FARSHADE sun %d height %.3f; points by table %lld and %lld, direct %lld and %lld; corners asked %lld, worked out %lld; pixel %.2f m, great bodies up to %.0f m\n",k,s.y,t.fast[0].load(),t.fast[1].load(),t.direct[0].load(),t.direct[1].load(),t.asked.load(),t.filled.load(),wide,v.forms->high);}
    if(!(far>0)||!v.forms->stand)return broad(v,k,p,rays);
    const double turn=.0005*std::exp2(std::round(std::log2(1/s.y)));const long long sx=std::llround(s.x/s.y/turn),sz=std::llround(s.z/s.y/turn);const P way=P{sx*turn,1,sz*turn}.unit();
    const double level=std::min(.4*v.forms->high,15000.),up=(level-p.y)/s.y,x=p.x+s.x*up,z=p.z+s.z*up;const long long floor_=(long long)std::floor(p.y/32)+1;const double from=floor_*32.,down=(level-from)/way.y;
    const double tall=wide/std::max(.03,steep),cell_=std::max(2*wide,std::min(.7*tall,std::max(4*wide,160.)));      // towards the horizon a pixel is long: cells follow the long side, else no two pixels would share one
    const double size=std::max(0.,std::log2(cell_/8));const int low=std::min(14,int(size));const double mix=std::clamp((size-low)*1.6-.3,0.,1.);double sum=0;
    for(int l=0;l<2;++l){const double part=l?mix:1-mix;if(!(part>0))continue;const double cell=8*std::exp2(low+l),u=x/cell,w=z/cell;const long long iu=(long long)std::floor(u),iw=(long long)std::floor(w);const double fu=u-iu,fw=w-iw;
        for(int c=0;c<4;++c){const double q=part*(c&1?fu:1-fu)*(c&2?fw:1-fw);if(!(q>0))continue;const long long cu=iu+(c&1),cw=iw+(c>>1);std::uint64_t key=v.forms->stand^std::uint64_t(reinterpret_cast<std::uintptr_t>(&v.at));for(long long n:{(long long)(k*32+low+l),sx,sz,floor_,cu,cw}){key=(key^std::uint64_t(n))*0x9E3779B97F4A7C15ull;key^=key>>30;}
            sum+=q*Table::get().value(key,[&]{return open(v,P{cu*cell,level,cw*cell}-way*down,way,v.radius[k]);});}}
    float r=float(sum);if(r>0&&shut(v,p,s,false))r=0;
    return far<1?float(r*far+broad(v,k,p,rays)*(1-far)):r;}
}
void shadow(const View& v,const Rays& r,int lanes,unsigned which,float a[],float b[]){
    float* to[2]={a,b};Span s{spent.land};
    for(int i=0;i<lanes;++i){
        static const bool single=number("PERI_CIV_TESTONESUN",0)!=0;      // test only: the land gets nothing from the second sun
        a[i]=1;b[i]=single?0:1;if(!(which>>i&1)||!(r.far[i]>0)||r.far[i]>1e9f||v.reach<2*r.far[i]*r.pixel[i])continue;      // the whole city under two pixels
        // PERI_CIV_LANDHID=1: land that a house or tower hides from this eye is asked for no shadow: one ray from the eye instead of seven for each sun.
        static const bool hides=number("PERI_CIV_LANDHID",0)!=0,tell=number("PERI_CIV_CHECK",0)!=0;if(hides){static std::atomic<long long> asked{0},hidden{0};const bool behind=blocked(v,v.eye,v.at.inside({r.d[0][i],r.d[1][i],r.d[2][i]}).unit(),.998*r.far[i]);if(tell){hidden+=behind;if(++asked%1000000==0)std::fprintf(stderr,"LANDHID %lld land points, %lld of them hidden\n",asked.load(),hidden.load());}if(behind)continue;}
        const P p=v.eye+v.at.inside({r.d[0][i],r.d[1][i],r.d[2][i]})*double(r.far[i])+P{0,.02+2e-7*r.far[i]+.5*r.far[i]*r.pixel[i],0};
        for(int k=0;k<(single?1:2);++k)if(v.sun[k].y>-.05){const int n=k?std::max(1,v.rays/2):v.rays;if(farshade::on())to[k][i]=farshade::free(v,k,p,r.far[i]*r.pixel[i],std::abs(v.at.inside({r.d[0][i],r.d[1][i],r.d[2][i]}).y),n);else to[k][i]=broad(v,k,p,n);}
        if(!v.at.kinds.empty()&&(a[i]<1||b[i]<1)){                  // land just under an unpaved way shows through its edge: it is as bright as the way above it
            Found g;g.t=1.2;if(v.at.trace(p+P{0,1.2,0},{0,-1,0},1e-3,g)&&g.what)if(const Place::Paved* w=v.at.ground(g.what);w&&w->kind){
                const P q=p+P{0,1.2-g.t+.006,0};for(int k=0;k<2;++k)if(v.sun[k].y>-.05)to[k][i]=disc(v,k,q,k?std::max(1,v.rays/2):v.rays);}
        }
        static const float back=float(number("PERI_CIV_THROWNBACK",15)*.001);a[i]=std::max(a[i],back);if(!single)b[i]=std::max(b[i],back);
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
int lamps(const View& v,const LampSpot*& first){const auto& l=v.lit?*v.lit:v.forms->light;first=l.data();return int(l.size());}
bool air(const View& v,const Rays& r,int lanes,float add[3][most]){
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
unsigned blocked(const View& v,const Probe& q,int count){
    unsigned bits=0;for(int i=0;i<count;++i)if(q.far[i]>.002f&&blocked(v,P{q.o[0][i],q.o[1][i],q.o[2][i]},P{q.d[0][i],q.d[1][i],q.d[2][i]},double(q.far[i])))bits|=1u<<i;return bits;
}
void shaded(const View& v,const Probe& q,float radius,int count,float hidden[]){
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
void lampShade(const View& v,const Probe& q,float radius,int count,const float live[],int lamp,float hidden[]){
    static const bool fast=number("PERI_CIV_LAMPRAY",0)!=0&&number("PERI_CIV_CLEAR",0)==0,test=number("PERI_CIV_LAMPTEST",0)!=0;
    const auto old=[&](float* to){Probe w=q,s=q;bool full=false;for(int i=0;i<count;++i){if(live[i]>.75f){w.far[i]=0;full=true;}else{s.far[i]=0;if(!(live[i]>0))w.far[i]=0;}}
        if(full)shaded(v,s,radius,count,to);else for(int i=0;i<count;++i)to[i]=0;const unsigned bits=blocked(v,w,count);for(int i=0;i<count;++i)if(w.far[i]>0)to[i]=bits>>i&1;};
    if(!fast){old(hidden);return;}
    struct Turn {double c[6],s[6],C[32],S[32],R[32];Turn(){for(int j=0;j<6;++j)c[j]=std::cos(1.0471976*j+.3),s[j]=std::sin(1.0471976*j+.3);for(int j=0;j<32;++j)C[j]=std::cos(2.399963*j),S[j]=std::sin(2.399963*j),R[j]=std::sqrt((j+.5)/32);}};
    static const Turn turn;const auto& f=v.at.kit.lib.f;auto& note=lampray::memory().of(&f,std::max(0,lamp));if(note.lamp!=lamp){note.lamp=lamp;note.body.what=nullptr;note.form=-1;}
    // A form that offers it takes all rays to this lamp in one walk (fan); the answer is kept for the single rays.
    static const bool fans=number("PERI_CIV_LAMPFAN",0)!=0;struct Fanned {const Posed* form;unsigned shut;bool can;};Fanned fanned[4];int fannedN=0;const P* fanWay=nullptr;const double* fanFar=nullptr;int fanRays=0;double fanWide=0;
    const auto shuts=[&](const Posed& e,P a,P b,double far,int ray){if(!fans)return e.form->blocks(a,b,1e-3,far,0);
        Fanned* q=nullptr;for(int i=0;i<fannedN&&!q;++i)if(fanned[i].form==&e)q=&fanned[i];
        if(!q){if(fannedN==4)return e.form->blocks(a,b,1e-3,far,0);q=&fanned[fannedN++];*q={&e,0,false};P w[lampray::RAYS];for(int j=0;j<fanRays;++j)w[j]=e.into(fanWay[j]);q->can=e.form->fan(a,w,fanFar,fanRays,fanWide,lamp,q->shut);}
        return !q->can?e.form->blocks(a,b,1e-3,far,0):ray>=0?(q->shut>>ray&1)!=0:fannedN==1?e.form->more(a,b,far):e.form->blocks(a,b,1e-3,far,0);};
    const auto beyond=[&](P o,P d,double far,int ray=-1){           // rock round the halls, and forms: ray by ray as before
        if(!v.at.hollows.empty()){Found g;g.t=far;if(v.at.hollows.rock(o,d,1e-3,g))return true;}
        return !v.forms->empty()&&v.forms->walk(o,d,1e-3,far,[&](const Posed& e){const P a=e.into(o-e.at),b=e.into(d);return e.near(a,b,1e-3,far)&&shuts(e,a,b,far,ray);});};
    // The same for eight rays at once. A form that offers it (Form::eight) gets all its rays in one question, the others ray by ray as before, lane `first` first.
    static const int wide=int(number("PERI_CIV_LAMPWIDE",0));static const bool eights=number("PERI_CIV_LAMPFORMS",1)!=0;      // 1: one body, all rays of a point side by side (civ-lampwide.hpp). 2: the single rays of up to eight pixels together too
    const auto beyond8=[&](const P* o8,const P* d8,const double* far8,unsigned want,int first)->unsigned{
        unsigned shut=0;if(!want)return 0;
        if(!v.at.hollows.empty())for(int j=0;j<8;++j)if(want>>j&1){Found g;g.t=far8[j];if(v.at.hollows.rock(o8[j],d8[j],1e-3,g))shut|=1u<<j;}
        if(v.forms->empty())return shut;
        const Posed* form[24];unsigned of[24];int m=0;
        v.forms->walk8(o8,d8,1e-3,far8,want&~shut,[&](const Posed& e,unsigned some)->unsigned{if(m<24){form[m]=&e;of[m++]=some;return 0u;}
            unsigned s=0;for(int j=0;j<8;++j)if(some>>j&1&&e.form->blocks(e.into(o8[j]-e.at),e.into(d8[j]),1e-3,far8[j],0))s|=1u<<j;shut|=s;return s;});
        for(int k=0;k<m;++k){const unsigned ask=of[k]&~shut;if(!ask)continue;const Posed& e=*form[k];P a[8],b[8];double l[8];const int some=__builtin_ctz(ask);for(int j=0;j<8;++j){const int i=ask>>j&1?j:some;a[j]=e.into(o8[i]-e.at);b[j]=e.into(d8[i]);l[j]=far8[i];}
            unsigned s=0;if(!(eights&&e.form->eight(a,b,l,ask,lamp,s))){s=0;for(int n=0;n<8;++n){const int j=(n+first)&7;if(ask>>j&1&&e.form->blocks(a[j],b[j],1e-3,l[j],0))s|=1u<<j;}}
            if(s&ask)note.form=int(&e-v.forms->all.data());shut|=s&ask;}
        return shut;};
    // PERI_CIV_LAMPFORM: the form that hid this lamp last is asked first. Which rays are shut does not depend on the order.
    static const bool together=lampray::formOn();
    const auto remembered=[&](const P* o8,const P* d8,const double* far8,unsigned want)->unsigned{
        if(!together||!want||note.form<0||size_t(note.form)>=v.forms->all.size())return 0u;const Posed& e=v.forms->all[size_t(note.form)];P a[8],b[8];double l[8];unsigned ask=0;
        for(int j=0;j<8;++j){a[j]=e.into(o8[j]-e.at);b[j]=e.into(d8[j]);l[j]=far8[j];if(want>>j&1&&e.near(a[j],b[j],1e-3,l[j]))ask|=1u<<j;}
        if(!ask)return 0u;const int some=__builtin_ctz(ask);for(int j=0;j<8;++j)if(!(ask>>j&1)){a[j]=a[some];b[j]=b[some];l[j]=l[some];}
        unsigned s=0;return eights&&e.form->eight(a,b,l,ask,lamp,s)?s&ask:0u;};      // only forms that take eight rays in one go
    // Forms may remember their last ray (the beds keep a horizon for rays close together), so they are asked in the old order: first all full discs, rim before middle, then the single rays.
#ifdef CIV_BEDFORGET
    if(test)beds::forget();
#endif
    for(int i=0;i<count;++i)hidden[i]=0;
    for(int pass=0;pass<2;++pass){
      if(pass&&wide>1){                                                 // all lanes with a single ray
        const auto& W=lampray::Wide::get();for(int g=0;g<count;g+=8){lampray::Rays8 o8{},d8{};lampray::V8 far8{};P po[8],pd[8];double pf[8];unsigned want=0;const int most_=std::min(8,count-g);
            for(int j=0;j<8;++j){const int i=g+(j<most_?j:0);po[j]={q.o[0][i],q.o[1][i],q.o[2][i]};pd[j]={q.d[0][i],q.d[1][i],q.d[2][i]};pf[j]=q.far[i];o8.x[j]=po[j].x;o8.y[j]=po[j].y;o8.z[j]=po[j].z;d8.x[j]=pd[j].x;d8.y[j]=pd[j].y;d8.z[j]=pd[j].z;far8[j]=pf[j];if(j<most_&&live[i]>0&&q.far[i]>.002f&&!(live[i]>.75f))want|=1u<<j;}
            if(!want)continue;bool deeper=false;const unsigned first_=remembered(po,pd,pf,want);unsigned shut=first_;if(want&~first_)shut|=W.many(f,v.at.root,o8,d8,far8,want&~first_,note.body,deeper);const unsigned open=want&~shut;
            if(deeper){for(int j=0;j<most_;++j)if(open>>j&1)hidden[g+j]=-1;}else shut|=beyond8(po,pd,pf,open,0);
            for(int j=0;j<most_;++j)if((want&shut)>>j&1)hidden[g+j]=1;}
        break;
      }
      for(int i=0;i<count;++i){
        if(!(live[i]>0)||!(q.far[i]>.002f)||(live[i]>.75f)==(pass==1))continue;
        const P o{q.o[0][i],q.o[1][i],q.o[2][i]},d{q.d[0][i],q.d[1][i],q.d[2][i]};const double far=q.far[i];const bool one=!(live[i]>.75f);
        lampray::Cone cone(f);P way[lampray::RAYS],a,b;const auto aim=[&](double r,double c,double s,double& l){const P to=d*far+a*(r*c)+b*(r*s);l=to.size();return to*(1/l);};
        if(one){cone.rays=1;way[0]=d;cone.far[0]=far;}      // as blocked(): the direction as it came
        else{a=(std::abs(d.y)<.9?P{0,1,0}:P{1,0,0}).cross(d).unit();b=d.cross(a);cone.rays=7;cone.list=true;way[0]=aim(0,1,0,cone.far[0]);for(int j=0;j<6;++j)way[j+1]=aim(radius*.95,turn.c[j],turn.s[j],cone.far[j+1]);}
        if(wide>0&&!one){
            const auto& W=lampray::Wide::get();lampray::Rays8 rays;lampray::V8 far8;P from[8],to[8];double l[8];for(int j=0;j<8;++j){const int k=j<7?j:0;from[j]=o;to[j]=way[k];l[j]=cone.far[k];rays.x[j]=way[k].x;rays.y[j]=way[k].y;rays.z[j]=way[k].z;far8[j]=l[j];}
            unsigned shut=0;bool known=false,over=false,deeper=false;int found=0;W.disc(f,v.at.root,o,rays,far8,radius*1.001+1e-6,note.body,cone.found,found,shut,known,over,deeper);if(known&&test)++lampTest.hint;
            if(deeper){hidden[i]=-1;continue;}
            shut&=127;shut|=beyond8(from,to,l,127&~shut,1);if(shut==0||shut==127){hidden[i]=float(shut&1);continue;}
            int n=0;for(int g=0;g<32;g+=8){for(int j=0;j<8;++j){to[j]=aim(radius*turn.R[g+j],turn.C[g+j],turn.S[g+j],l[j]);rays.x[j]=to[j].x;rays.y[j]=to[j].y;rays.z[j]=to[j].z;far8[j]=l[j];}
                if(over){for(int j=0;j<8;++j)n+=blocked(v,o,to[j],l[j]);continue;}
                unsigned s=W.edge(cone.found,found,o,rays,far8)&255;s|=beyond8(from,to,l,255&~s,0);n+=__builtin_popcount(s);}
            hidden[i]=n/32.f;continue;
        }
        fannedN=0;fanWay=way;fanFar=cone.far;fanRays=cone.rays;fanWide=one?0.:radius*1.001+1e-6;
        if(note.body.what)for(int j=0;j<cone.rays;++j)if(lampray::hits(note.body,o,way[j],cone.far[j]))cone.shut|=1u<<j;
        const bool known=cone.shut==cone.all();if(known&&test)++lampTest.hint;
        if(!known){cone.walk(v.at.root,o,way,one?0.:radius*1.001+1e-6,0);if(cone.last.what)note.body=cone.last;}
        if(cone.deeper){hidden[i]=-1;continue;}
        for(int n=1;n<=cone.rays;++n){const int j=n%cone.rays;if(!(cone.shut>>j&1)&&beyond(o,way[j],cone.far[j],j))cone.shut|=1u<<j;}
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
    if(ask){float was[most];old(was);for(int i=0;i<count;++i){if(hidden[i]<0)hidden[i]=was[i];if(test&&live[i]>0){const long long n=++lampTest.asked;if(was[i]!=hidden[i]){++lampTest.wrong;}if((n&0x3fff)==0)std::fprintf(stderr,"LAMPTEST so far: %lld lamps asked both ways, %lld answers differ\n",n,lampTest.wrong.load());}}}
}
bool taken(const double w[3],double radius){
    const Place& p=place();const P q=p.inside(P{w[0],w[1],w[2]}-p.origin);
    for(const Floor& f:p.floors){const double x=q.x-f.x,z=q.z-f.z;if(q.y>f.low-3&&q.y<f.high+3&&std::abs(x*f.ax+z*f.az)<f.hx+radius&&std::abs(z*f.ax-x*f.az)<f.hz+radius)return true;}
    return false;
}
}
}
