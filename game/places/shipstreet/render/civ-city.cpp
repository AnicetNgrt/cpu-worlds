#define PERI_CIV_PRIME_ROOM 1
// sign_word.py was here
// The new city behind civ-city.hpp: houses of the kit (civ/structure/house_at.hpp), streets, rays. Compiled on its own.
//   PERI_CIV_PLACE   text written by eng.py from the plan's starter.json; must exist when PERI_CIV=1
//   PERI_CIV_OPEN=n  rays for the visible share of the sky, usual 6     PERI_CIV_SUN=n  rays across the main sun's disc, usual 4
//   PERI_CIV_PROBE=f appends where the engine's land was hit (metres from the planet's centre), to compare heights
#include "civ-city.hpp"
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
#include "civ-curtain.hpp"
#include "wood.hpp"
#include "civ/worlds/engine/metal.hpp"                              // full path: the renderer has a metal.hpp of its own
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
#include <atomic>
#include <thread>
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
#include "civ/worlds/engine/hullplate.hpp"                           // styles: plates of a ship used again, PERI_CIV_HULLPLATE=1
#include "civ-lampvalue.hpp"
#include "civ-waylamps.hpp"
#include "civ-shops.hpp"                                          // rooms: hours, shutters and dust of the shops
#include "civ/structure/bath-house.hpp"
#include <atomic>
#include <functional>
#include <array>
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
    int split(int a,int e){
        const int me=int(node.size());node.push_back({});Box3 r;for(int i=a;i<e;++i){const Box3 q=around(all[i]);r.add(q.lo,q.hi);}
        Node n{r.lo-P{.001,.001,.001},r.hi+P{.001,.001,.001},a,a-e};
        if(e-a>2){
            const bool x=r.hi.x-r.lo.x>r.hi.z-r.lo.z;const int m=(a+e)/2;
            std::nth_element(all.begin()+a,all.begin()+m,all.begin()+e,[&](const Posed& p,const Posed& q){return x?p.at.x<q.at.x:p.at.z<q.at.z;});n.a=split(a,m);n.b=split(m,e);
        }
        node[me]=n;return me;
    }
    wide::Tree eight;                                                  // the same boxes, eight to a node: PERI_CIV_WIDE=1
    int core=0;bool away(P,double)const{return true;}      // core: forms in the tree, here all of them
    void close(){core=int(all.size());if(all.empty())return;split(0,int(all.size()));if(wide::on()){eight.clear();for(size_t i=0;i<all.size();++i){const Box3 b=around(all[i]);eight.add(int(i),b.lo,b.hi);}eight.close();}}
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
static bool stairBlocks(){static const bool on=[]{const char* n=std::getenv("PERI_CIV_STAIR");return n&&*n=='1';}();return on;}      // steps as blocks of their own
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
    // PERI_CIV_COPING=1: the stones on walls, piers and stairs are single stones up to 1.1 m long that follow the wall, 8 mm apart; 0: one long box with a pattern along the compass.
    static bool coping(){static const bool on=number("PERI_CIV_COPING",0)!=0;return on;}
    // PERI_CIV_PLASTER=1: walls along an edge that the place file calls Quarry wear real plaster (Quarry has no surface of its own in wall.hpp), kerbs are stone; their foot is known from the
    // place file (its low end lies 1.3 m under the ground), so damp and splashes also show where land and not paving meets them; a corner gets a body under its cap stone.
    static bool plastered(){static const bool on=number("PERI_CIV_PLASTER",0)!=0;return on;}
    static bool blocks(){static const bool on=number("PERI_CIV_STEPS",0)!=0;return on;}      // PERI_CIV_STEPS=1: the steps of a path are solid blocks, without the sloping slab and cheeks that stick out at the lowest step
    static int wears(double mat,double thick){return plastered()&&int(mat)==Quarry?thick<.25?int(Granite):int(Plaster):int(mat);}
    std::unordered_map<int,std::array<double,6>> footings;              // solid -> x, z of both ends, height of the ground there
    double footOf(const Solid* s,P p)const{
        if(footings.empty()||!s)return -1e9;const auto& all=kit.lib.f.part[root].solid;if(s<all.data()||s>=all.data()+all.size())return -1e9;const auto q=footings.find(int(s-all.data()));if(q==footings.end())return -1e9;
        const auto& f=q->second;const double dx=f[2]-f[0],dz=f[3]-f[1],l=dx*dx+dz*dz,k=l<1e-6?0:std::clamp(((p.x-f[0])*dx+(p.z-f[1])*dz)/l,0.,1.);return f[4]+(f[5]-f[4])*k;}
    mutable std::unordered_map<int,int> single;                         // solid of the town's own part -> number of its stone
    int stoneOf(const Solid* s)const{if(single.empty()||!s)return 0;const auto& all=kit.lib.f.part[root].solid;if(s<all.data()||s>=all.data()+all.size())return 0;const auto p=single.find(int(s-all.data()));return p==single.end()?0:p->second;}
    static int stoneNumber(P c){return 1+int(30000*skin::rnd(int(std::floor(c.x*50)),int(std::floor(c.z*50)),911));}
    void cope(Build& b,const Solid& whole,double over)const{      // over: how far the long box runs on past its end; single stones stop 4 mm short of it instead
        if(!coping()){b.all.push_back(whole);return;}
        Solid q=whole;q.h.x=std::max(.01,q.h.x-over-.004);const double l=2*q.h.x;const int n=std::max(1,int(std::ceil(l/1.02)));const int k=stoneNumber(q.c);const auto line=[&](int i){return i<=0?-q.h.x:i>=n?q.h.x:-q.h.x+l*(i+.2*(skin::rnd(i,k,912)-.5))/n;};
        for(int i=1;i<n;++i)joints.push_back(q.c+q.u*line(i));
        for(int i=0;i<n;++i){const double from=line(i)+(i?.004:0),to=line(i+1)-(i+1<n?.004:0);Solid s=q;s.c=q.c+q.u*((from+to)/2);s.h.x=(to-from)/2;single.emplace(int(b.all.size()),stoneNumber(s.c));b.all.push_back(s);}
    }
    std::unordered_map<int,char> beneath;                               // of these: the longer ones 3 cm lower, seen only in the wedge at a bend
    struct Paved {way::Ground g;double phase=0;int as=-1,kind=0;double shift=0;int yard=-1;double from=0,len=0,bend[2]={0,0};int next[2]={-1,-1};};std::vector<std::vector<std::array<double,4>>> yards;              // phase: makes `along` count from the start of the way, whatever the picture's middle; as: a wedge between two pieces wears the pattern of this one
    std::unordered_map<int,Paved> grounds;                        // paving: solid of the town's own part -> its way
    std::unordered_map<long long,std::vector<int>> cutsAt;              // cuts by cells of 16 m
    static long long cell(double x,double z){return (long long)std::floor(x/16)*1000003+(long long)std::floor(z/16);}
    const Paved* ground(const Solid* s)const{
        const auto& all=kit.lib.f.part[root].solid;if(all.empty()||s<all.data()||s>=all.data()+all.size())return nullptr;const auto g=grounds.find(int(s-all.data()));return g==grounds.end()?nullptr:&g->second;
    }
    // How far below a point the ground is when the ray down met p on body s: on a stair the slope line, see rule 53.
    double downTo(const Solid* s,P p,double t)const{const Paved* q=ground(s);if(!q||!q->g.step||q->g.going<.08)return t;const way::Ground& g=q->g;double off=std::clamp((p.dot(s->u)+q->phase-g.mid)*g.front,-g.going/2,g.going/2);if(g.level)off=std::max(0.,off);return std::max(0.,t+off*g.drop/(g.going-.03));}
    struct Foot {double x,z,ax,az,hx,hz,level[4];};                    // a house's rectangle and the ground at its corners: front left, front right, back left, back right
    // Age and damp of each house, from `aged AGE DAMP` lines in the order of the houses; `old x z(north) spin half depth low high AGE DAMP` for anything else, a wall or a part of a house: a rectangle placed as `front`, from low to high; the smallest one wins. See civ/worlds/ready-aged-745.
    struct Aged {double age=-1,damp=0;};std::vector<Aged> aged;struct Old {double x,z,s,c,half,deep,low,high;Aged a;int next[2]={-1,-1};bool fresh()const{return deep<=.3&&a.age<.125&&a.damp<=.05;}};std::vector<Old> olds;std::unordered_map<long long,std::vector<int>> oldAt;
    // `wet x z(north) spin half y_top length amount`: water leaves the stone here, a spout (half under .4) or a coping, a leaking gutter.
    struct Wet {double x,z,s,c,half,top,len,amount,rise=0;};std::vector<Wet> wets;std::unordered_map<long long,std::vector<int>> wetAt;
    void wetting(wall::Cause& q,P p,P n)const{
        const auto it=wetAt.find(cell(p.x,p.z));if(it==wetAt.end()||std::abs(n.y)>.7)return;
        for(int i:it->second){const Wet& w=wets[size_t(i)];const double dx=p.x-w.x,dz=p.z-w.z,x=dx*w.c-dz*w.s,z=dx*w.s+dz*w.c,D_=w.top+w.rise*x-p.y,D=w.half>=.4&&D_>-.25?std::max(D_,.001):D_;if(D<=0||D>w.len*1.1||std::abs(z)>.30+.2*D||std::abs(x)>w.half+.5||n.x*w.s+n.z*w.c>-.5||w.amount*(w.half<.4?2:1)<=q.run*(q.runHalf<.4?2:1))continue;q.run=w.amount;q.runX=x;q.runHalf=w.half;q.runDown=D;q.runLen=w.len;}}
    void closeAges(){for(size_t i=0;i<olds.size();++i){const Old& c=olds[i];const double r=std::hypot(c.half,c.deep);for(double x=std::floor((c.x-r)/16)*16;x<=c.x+r;x+=16)for(double z=std::floor((c.z-r)/16)*16;z<=c.z+r;z+=16)oldAt[cell(x+8,z+8)].push_back(int(i));}
        for(size_t i=0;i<wets.size();++i){const Wet& c=wets[i];const double r=c.half+3;for(double x=std::floor((c.x-r)/16)*16;x<=c.x+r;x+=16)for(double z=std::floor((c.z-r)/16)*16;z<=c.z+r;z+=16)wetAt[cell(x+8,z+8)].push_back(int(i));}}
    // How much this side lies in the shade, by its direction: 32 directions round, 9 slopes, made once.
    double shady(P n)const{
        static const std::array<float,33*9> t=[&]{std::array<float,33*9> q{};const P axis=inside({0,1,0}).unit();for(int i=0;i<=32;++i)for(int j=0;j<9;++j){const double a=2*M_PI*i/32,y=std::clamp(j/4.-1,-.999,.999),r=std::sqrt(1-y*y);q[size_t(j*33+i)]=float(wall::shaded({r*std::cos(a),y,r*std::sin(a)},{0,1,0},axis));}return q;}();
        double u=std::atan2(n.z,n.x)/(2*M_PI);u=(u-std::floor(u))*32;const double v=(std::clamp(n.y,-1.,1.)+1)*4;const int i=std::min(31,int(u)),j=std::min(7,int(v));const double a=u-i,b=v-j;const auto at=[&](int x,int y){return double(t[size_t(y*33+x)]);};
        return (at(i,j)*(1-a)+at(i+1,j)*a)*(1-b)+(at(i,j+1)*(1-a)+at(i+1,j+1)*a)*b;}
    // Walls of several pieces, in the order of the place file. at: metres from the wall's beginning to this piece's, for its two faces.
    struct Run {double x,z,ux,uz,len,half,top,rise,at[2];unsigned key,tone=0;};std::vector<Run> runs;std::unordered_map<long long,std::vector<int>> runAt;
    void runOn(const double* v,P u,double l,double rise){
        Run r{v[0],v[1],u.x,u.z,l,v[8]/2,v[6],rise,{0,0},2+2*unsigned(stoneNumber({v[0],v[4],v[1]}))};
        if(!runs.empty()){const Run& o=runs.back();const double c=o.ux*r.ux+o.uz*r.uz;if(c>.5&&std::abs(o.half-r.half)<.001&&std::hypot(o.x+o.ux*o.len-r.x,o.z+o.uz*o.len-r.z)<.02){const double e=r.half*(o.ux*r.uz-o.uz*r.ux)/(1+c);r.at[0]=o.at[0]+o.len-2*e;r.at[1]=o.at[1]+o.len+2*e;r.key=o.key;}}
        runs.push_back(r);}
    struct Pier {double x,z,ux,uz,r;unsigned tone;};std::vector<Pier> piers;std::unordered_map<long long,std::vector<int>> pierAt;                 // one tone all round, that of the wall nearest to its middle
    void pier(double x,double z,P u,double r){double best=1.2;unsigned tone=0;const auto it=runAt.find(cell(x,z));if(it!=runAt.end())for(int i:it->second){const Run& w=runs[size_t(i)];if(w.half<.15)continue;const double t=std::clamp((x-w.x)*w.ux+(z-w.z)*w.uz,0.,w.len),d=std::hypot(x-w.x-t*w.ux,z-w.z-t*w.uz);if(d<best-1e-6){best=d;tone=w.tone;}}if(!tone)return;const int me=int(piers.size());piers.push_back({x,z,u.x,u.z,r,tone});const double R=1.5*r;long long was[4];for(int k=0;k<4;++k){was[k]=cell(x+(k&1?R:-R),z+(k&2?R:-R));bool have=false;for(int j=0;j<k;++j)have|=was[j]==was[k];if(!have)pierAt[was[k]].push_back(me);}}
    void running(wall::Cause& q,P p,P n)const{
        const auto it=runAt.find(cell(p.x,p.z));if(it==runAt.end())return;double best=.06,near_=.4;
        for(int i:it->second){const Run& r=runs[size_t(i)];const double dx=p.x-r.x,dz=p.z-r.z,a=dx*r.ux+dz*r.uz,b=std::abs(dz*r.ux-dx*r.uz),out=std::max({-a,a-r.len,0.});if(r.half<.15||b>r.half+.15||out>.32)continue;const double off=out+std::abs(b-r.half);if(off<near_-1e-6){near_=off;q.hue=r.tone;}}      // the face it lies on; what stands a little off wears the nearest one
        if(const auto there=pierAt.find(cell(p.x,p.z));there!=pierAt.end())for(int i:there->second){const Pier& c=piers[size_t(i)];const double dx=p.x-c.x,dz=p.z-c.z,a=std::abs(dx*c.ux+dz*c.uz),b=std::abs(dz*c.ux-dx*c.uz);if(std::abs(std::max(a,b)-c.r)<.012){q.hue=c.tone;break;}}
        if(std::abs(n.y)>.3)return;
        for(int i:it->second){const Run& r=runs[size_t(i)];const double dx=p.x-r.x,dz=p.z-r.z,a=dx*r.ux+dz*r.uz,b=dz*r.ux-dx*r.uz,out=std::max({-a,a-r.len,0.});const int s=b>0?1:-1;
            if(out>=best||std::abs(std::abs(b)-r.half)>.006||s*(n.z*r.ux-n.x*r.uz)<.9||p.y>r.top+r.rise*a)continue;
            best=out;q.run_=r.key+unsigned(s>0);q.slide=s*(r.at[s>0?0:1]-r.x*r.ux-r.z*r.uz);}}
    // The slices of one wall: which one comes next on either side.
    void closeSlices(){
        for(size_t i=0;i<olds.size();++i){Old& a=olds[i];if(a.half>.35||a.fresh())continue;double best[2]={1e9,1e9};const auto it=oldAt.find(cell(a.x,a.z));if(it==oldAt.end())continue;
            for(int j:it->second){const Old& b=olds[size_t(j)];if(size_t(j)==i||b.half>.35||b.fresh()||a.s*b.s+a.c*b.c<.95||std::abs(a.low-b.low)>.8)continue;const double dx=b.x-a.x,dz=b.z-a.z,x=dx*a.c-dz*a.s,z=dx*a.s+dz*a.c,d=std::abs(x);if(std::abs(z)>.15||d<.02||d>a.half+b.half+.08||d>=best[x>0])continue;best[x>0]=d;a.next[x>0]=j;}}}
    mutable std::vector<P> joints;                                      // between the stones of the copings: there water gets through
    // One tone for a whole wall: pieces that touch (30 cm) belong together, whatever their thickness; only two walls longer than 1.2 m that meet at an angle keep their own.
    void closeTones(){
        struct C {std::vector<int> r;double len=0,ux=0,uz=0;int up;};std::vector<C> c;for(size_t i=0;i<runs.size();++i){Run& r=runs[i];r.tone=r.key;if(r.half<.15)continue;if(c.empty()||runs[size_t(c.back().r.back())].key!=r.key){c.emplace_back();c.back().up=int(c.size())-1;}C& q=c.back();q.r.push_back(int(i));q.len+=r.len;q.ux+=r.ux*r.len;q.uz+=r.uz*r.len;}
        const auto top=[&](int i){while(c[size_t(i)].up!=i)i=c[size_t(i)].up;return i;};
        const auto away=[&](double x,double z,const C& q){double best=9;for(int i:q.r){const Run& r=runs[size_t(i)];const double t=std::clamp((x-r.x)*r.ux+(z-r.z)*r.uz,0.,r.len);best=std::min(best,std::hypot(x-r.x-t*r.ux,z-r.z-t*r.uz));}return best;};
        const auto near=[&](const C& a,const C& b){const Run& f=runs[size_t(a.r.front())];const Run& l=runs[size_t(a.r.back())];return std::min(away(f.x,f.z,b),away(l.x+l.ux*l.len,l.z+l.uz*l.len,b))<=.3;};
        for(size_t i=0;i<c.size();++i)for(size_t j=0;j<i;++j){const C& a=c[i];const C& b=c[j];if(!near(a,b)&&!near(b,a))continue;
            if(a.len>1.2&&b.len>1.2&&std::abs(a.ux*b.ux+a.uz*b.uz)<.8*std::hypot(a.ux,a.uz)*std::hypot(b.ux,b.uz))continue;const int x=top(int(i)),y=top(int(j));c[size_t(std::max(x,y))].up=std::min(x,y);}
        for(size_t i=0;i<c.size();++i)for(int k:c[i].r)runs[size_t(k)].tone=runs[size_t(c[size_t(top(int(i)))].r.front())].key;}
    void closeRuns(){int joined=0,sloped=0,placed=0;closeSlices();closeTones();
        for(size_t i=0;i<runs.size();++i){const Run& r=runs[i];joined+=i&&runs[i-1].key==r.key;const double x0=std::min(r.x,r.x+r.ux*r.len)-1,x1=std::max(r.x,r.x+r.ux*r.len)+1,z0=std::min(r.z,r.z+r.uz*r.len)-1,z1=std::max(r.z,r.z+r.uz*r.len)+1;
            for(double x=std::floor(x0/16)*16;x<=x1;x+=16)for(double z=std::floor(z0/16)*16;z<=z1;z+=16)runAt[cell(x+8,z+8)].push_back(int(i));}
        for(Wet& w:wets){const auto it=runAt.find(cell(w.x,w.z));if(it==runAt.end())continue;double best=.3;
            for(int i:it->second){const Run& r=runs[size_t(i)];const double dx=w.x-r.x,dz=w.z-r.z,a=dx*r.ux+dz*r.uz,b=std::abs(dz*r.ux-dx*r.uz),off=std::abs(r.top+r.rise*a-w.top);if(a<-.05||a>r.len+.05||b>r.half+.1||off>=best)continue;best=off;w.rise=r.rise*(r.ux*w.c-r.uz*w.s);}
            if(w.half<.4){const Run* r=nullptr;double off_=.3;for(int i:it->second){const Run& o=runs[size_t(i)];const double dx=w.x-o.x,dz=w.z-o.z,a=dx*o.ux+dz*o.uz,b=std::abs(dz*o.ux-dx*o.uz),off=std::abs(o.top+o.rise*a-w.top);if(a<-.05||a>o.len+.05||b>o.half+.1||off>=off_)continue;off_=off;r=&o;}
                if(r){double near_=.62,by=0;for(const P& g:joints){const double dx=g.x-r->x,dz=g.z-r->z,a=dx*r->ux+dz*r->uz;if(std::abs(dz*r->ux-dx*r->uz)>.03||a<.05||a>r->len-.05||std::abs(g.y-w.top)>.6)continue;const double d=a-((w.x-r->x)*r->ux+(w.z-r->z)*r->uz);if(std::abs(d)<near_){near_=std::abs(d);by=d;}}
                    if(near_<.62){w.x+=r->ux*by;w.z+=r->uz*by;w.top+=r->rise*by;++placed;}}}
            sloped+=std::abs(w.rise)>.01;}
        std::fprintf(stderr,"PERI_CIV: %zu wall pieces, %d of them run on from the one before, %d water marks on a slope, %d under a joint of the coping\n",runs.size(),joined,sloped,placed);}
    void aging(wall::Cause& q,P p,P n)const{
        if(!runs.empty())running(q,p,n);
        if(!wets.empty())wetting(q,p,n);
        if(aged.empty()&&olds.empty())return;const Aged* a=nullptr;Aged between;const Old* on_=nullptr;double best=1e9;const long long here=cell(p.x,p.z);
        if(oldAt.count(here))for(int i:oldAt.at(here)){const Old& c=olds[size_t(i)];const double x=p.x-c.x,z=p.z-c.z;if(c.half*c.deep<best&&p.y>c.low&&p.y<c.high&&std::abs(x*c.c-z*c.s)<c.half*(c.fresh()?.80+.36*wall::noise(p.y/.16,.7*i,887):1)&&std::abs(x*c.s+z*c.c)<c.deep){best=c.half*c.deep;a=&c.a;on_=&c;}}
        if(on_&&on_->fresh()){}
        else if(on_){const double x=(p.x-on_->x)*on_->c-(p.z-on_->z)*on_->s;const int n_=on_->next[x>0];if(n_>=0){const Old& o=olds[size_t(n_)];const double far=std::hypot(o.x-on_->x,o.z-on_->z),t=std::min(.5,std::abs(x)/std::max(.01,far));between={on_->a.age+(o.a.age-on_->a.age)*t,on_->a.damp+(o.a.damp-on_->a.damp)*t};a=&between;}}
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
            const P p=at+u*s.c.x+v*s.c.y+w*s.c.z,power=(civ::curtain::lampMark(s)?P{s.s[0],s.s[1],s.s[2]}:tint(p,std::max({s.h.x,s.h.y,s.h.z})))*(M_PI*shining*area/(4*M_PI)/250);
            Cluster_* const group=s.kind==Oval?clusterAt(p):nullptr;const size_t had_=lamps.size();P give=power;if(s.kind==Cylinder){workLamps.push_back(lamps.size());give=tint(p,std::max({s.h.x,s.h.y,s.h.z}))*(peri::civ::lampvalue::workTube*(2*b/1.2)/(4*M_PI)/250);}if(!group)lamps.push_back({{float(p.x),float(p.y),float(p.z)},{float(give.x),float(give.y),float(give.z)},float(std::max({a,b,c}))});
            else if(group->lamp<0){const P m=group->at,g=give*double(group->n);group->lamp=int(lamps.size());lamps.push_back({{float(m.x),float(m.y),float(m.z)},{float(g.x),float(g.y),float(g.z)},float(.21+std::max({a,b,c}))});}
            if(const bool path_=pathBody(s),beamed_=path_||s.kind==Oval&&s.h.x==s.h.z&&std::abs(s.h.x-.85*s.h.y)<1e-6;beamed_&&lamps.size()>had_){LampSpot& l=lamps.back();const P down=v.unit()*-1.;l.aim[0]=float(down.x);l.aim[1]=float(down.y);l.aim[2]=float(down.z);l.edge=path_?.574f:group?-.25f:-.30f;l.full=path_?.866f:group?.83f:.54f;}      // only where the hood is open
            if(pointing()){                                             // the same brightness as the body has in trace()
                const bool tube=s.kind==Cylinder;const P face=(civ::curtain::lampMark(s)?P{s.s[0],s.s[1],s.s[2]}:tint(p,std::max({s.h.x,s.h.y,s.h.z})))*((tube?double(peri::civ::lampvalue::tubeBrightness(float(peri::civ::lampvalue::workTube*(2*s.h.y/1.2)),float(s.h.x),float(2*s.h.y))):shining)*M_PI/250),half=v*s.h.y;const double r=s.kind==Oval?std::max({a,b,c}):std::sqrt(a*a+b*b+c*c);
                pointStore->bulb.push_back({{float(p.x),float(p.y),float(p.z)},{float(face.x),float(face.y),float(face.z)},{float(half.x),float(half.y),float(half.z)},float(r),float(std::max({s.h.x,s.h.y,s.h.z})),float(tube?M_PI*a*b:M_PI*r*r*1.0201),group?group->lamp:int(lamps.size()-1),tube});
            }
            // Under a hood (Houses2::hood: body .85 r, r, .85 r; opening 2 r wide, .35 r below the middle) the metal inside sends light down too.
            // It catches .59 of the body's light; dark bronze returns about .12 of that, a quarter meets the body again: .2 of the body's own strength straight down. White enamel would give over 1.
            if(const bool path_=pathBody(s);path_||s.kind==Oval&&s.h.x==s.h.z&&std::abs(s.h.x-.85*s.h.y)<1e-6){
                if(group&&group->down>=0)continue;const double all=path_?.17:group?.2*group->n:.2;if(group)group->down=int(lamps.size());
                const P down=v.unit()*-1.,o=(group?group->at:p)+down*((path_?3.130:.35)*b);LampSpot l{{float(o.x),float(o.y),float(o.z)},{float(power.x*all),float(power.y*all),float(power.z*all)},float(group?.21+1.9*b:path_?2.818*b:1.9*b)};
                l.aim[0]=float(down.x);l.aim[1]=float(down.y);l.aim[2]=float(down.z);l.edge=0;l.full=1;l.reach=12;lamps.push_back(l);
            }
        }
        if(deep<12)for(const Copy& c:q.copy){const auto turn=[&](P e){return u*e.x+v*e.y+w*e.z;};lampsOf(c.part,at+turn(c.at),turn(c.u*c.sx),turn(c.v*c.sy),turn(c.w*c.sz),deep+1);}
    }
    // A street lamp: post or wall bracket, arm, hood, and the glowing body under it.
    // Lumens of a hood lamp of size r at the brightness `shining`: 4 pi * shining * area / 4 with area = 10.17 r r for its body.
    static double lampSize(double lumens){return lumens>0?std::sqrt(lumens/(M_PI*shining*10.17)):.14;}
    std::unordered_map<int,int> kinds;                                  // ways that are not paved: number, kind
    static bool castPost(){static const bool q=[]{const char* v=std::getenv("PERI_CIV_LAMPPOST");return v&&*v&&*v!='0';}();return q;}
    // Several slim heads on one low post are one lamp for the light: the first body that is met brings the light of all, the others are only seen.
    static int headsOf(double high,double lumens){return high<=3.41&&lumens>2000?std::min(3,int(std::ceil(lumens/2000-1e-9))):1;}
    struct Cluster_ {P at;int n;int lamp=-1,down=-1;};std::unordered_map<long long,std::vector<Cluster_>> clusters;static long long clusterCell(double x,double z){return (long long)std::floor(x)*1000003+(long long)std::floor(z);}
    void gather(P foot,P to,double high,double lumens){const int n=headsOf(high,lumens);if(n<2)return;const P c=foot+P{0,high-.12-1.857143*lampSize(lumens/n),0}+to*.6;clusters[clusterCell(c.x,c.z)].push_back({c,n});}
    Cluster_* clusterAt(P q){if(clusters.empty())return nullptr;for(int i=-1;i<2;++i)for(int j=-1;j<2;++j){const auto c=clusters.find(clusterCell(q.x+i,q.z+j));if(c!=clusters.end())for(Cluster_& k:c->second)if((k.at-q).size()<.24)return &k;}return nullptr;}
    static bool pathBody(const Solid& s){return s.kind==Oval&&s.h.x==s.h.z&&std::abs(s.h.x-.83*s.h.y)<1e-6;}
    static void pathHood(Build& b,P c,double r){b.dome(c.x,c.z,c.y-r*3.130,c.y+r*1.45,r*2.958,r*4.580,r*.14,Bronze);b.drum(c.x,c.z,c.y+r*1.35,c.y+r*1.9,r*.5,r*.5,Dark);b.drum(c.x,c.z,c.y+r*.7,c.y+r*1.35,r*.42,r*.42,Bone);b.put(Oval,c,{r*.83,r,r*.83},Lamp);}
    static void streetLamp(Build& b,P foot,P to,double high,bool post,double lumens=0){
        const P top=foot+P{0,high,0},tip=top+to*.6;if(post&&castPost()){      // stone, cast base with two rings, two tubes with a sleeve where they meet, a cap; the lower tube is rusty, the upper one still painted
            const auto up_=[&](double y){return foot+P{0,y,0};};b.box(foot.x-.17,foot.x+.17,foot.y-.3,foot.y+.09,foot.z-.17,foot.z+.17,Granite);
            b.rod(up_(.05),up_(.13),.135,Rust);b.rod(up_(.12),up_(.62),.082,Rust);b.rod(up_(.60),up_(.655),.098,Dark);b.rod(up_(.20),up_(.235),.095,Dark);
            b.rod(up_(.6),up_(1.72),.054,Rust);b.rod(up_(1.66),up_(1.80),.063,Dark);b.rod(up_(1.7),top+P{0,.02,0},.044,Plate);b.rod(top-P{0,.03,0},top+P{0,.055,0},.056,Dark);b.rod(top-P{0,.50,0},top-P{0,.41,0},.055,Rust);
        }else if(post){b.rod(foot-P{0,.3,0},top,.045,Dark);b.rod(foot-P{0,.1,0},foot+P{0,.35,0},.08,Dark);}
        b.rod(top-(post?P{0,.02,0}:to*.05),tip,.025,Dark);b.rod(top-P{0,.45,0}+(post?P{0,0,0}:to*.0),top+to*.35,.015,Dark);b.rod(tip,tip-P{0,.12,0},.015,Dark);const double r=lampSize(lumens);const int n=headsOf(high,lumens);if(n<2&&post&&lumens>0&&high<=3.005){const double w=r*1.0157;pathHood(b,tip-P{0,.12+1.857143*w,0},w);return;}if(n<2){Houses2::hood(b,tip-P{0,lumens>0?.12+1.857143*r:.38,0},r);return;}
        const double e=lampSize(lumens/n);const P mid=tip-P{0,.12,0},side{-to.z,0,to.x};for(int i=0;i<n;++i){const double a=2*M_PI*i/n;const P at=mid+(n==2?side*(i?-.2:.2):to*(.21*std::cos(a))+side*(.21*std::sin(a)));b.rod(mid,at,.012,Dark);const P c=at-P{0,1.857143*e,0};b.dome(c.x,c.z,c.y-e*.7,c.y+e*1.45,e*1.15,e*2.15,e*.12,Bronze);b.drum(c.x,c.z,c.y+e*1.35,c.y+e*1.9,e*.4,e*.4,Dark);b.drum(c.x,c.z,c.y+e*.7,c.y+e*1.35,e*.36,e*.36,Bone);b.put(Oval,c,{e*.85,e,e*.85},Lamp);}
    }
    civ::curtain::Lamps behind;HouseKit kit{1};civ::Fleet fleet;int root=-1,clear=-1;P origin,east,up,north;double zero=0;struct {int number=-1,slab=-1;P end,along;double run=0;unsigned seed=0;int edge[2]={-1,-1};double wide=0;} before;std::vector<Floor> floors;std::vector<Cut> cuts,homes;Box3 box;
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
            const P turn=u-before.along;const double k=turn.size();if(k>5e-4&&(turn.dot(w)>0?g.left:g.right)!=way::Flush){
                const P out=turn*(-1/k);const double deep=wide/2*std::sqrt(1-k*k/4)+.001,half=wide/2*k/2+.0008;
                Solid q;q.kind=Loft;q.mat=Slab;q.c={a.x+out.x*deep/2,a.y-.025,a.z+out.z*deep/2};q.v=out;q.w={0,1,0};q.u=q.v.cross(q.w);q.h={half,deep/2,.025};const double form[8]={.5,1,.5,0,0,0,0,0};std::copy(form,form+8,q.s);
                grounds.emplace(int(b.all.size()),Paved{g,0,before.slab});b.all.push_back(q);
                if(!kind){const P was{-before.along.z,0,before.along.x};const int side=out.dot(w)>0?1:-1;if((side<0?g.left:g.right)==way::Open){const P from=a+was*(side*(wide/2-.11)),to=a+w*(side*(wide/2-.11)),d2=to-from;const double far=std::hypot(d2.x,d2.z);
                    if(far>.02){const P along{d2.x/far,0,d2.z/far};Solid z;z.kind=Box;z.mat=Granite;z.c={(from.x+to.x)/2,a.y-.022,(from.z+to.z)/2};z.u=along;z.v={0,1,0};z.w={-along.z,0,along.x};z.h={far/2+.02,.07,.13};if(coping())single.emplace(int(b.all.size()),stoneNumber(z.c));b.all.push_back(z);}}}
            }
        }
        double lead[2]={0,0};
        if(!stairs&&!kind&&on&&before.slab>=0){const P turn=u-before.along;const double k=turn.size();if(k>5e-4&&k<1){const int inner=turn.dot(w)>0?1:0;const int q=before.edge[inner];const double off=(wide/2-.11)*(k/2)/std::sqrt(1-k*k/4)-.01;
            if(q>=0&&off>0&&off<l*.4){Solid& z=b.all[q];const double less=std::min(off,2*z.h.x-.05);if(less>0){z.c=z.c-z.u*(less/2);z.h.x-=less/2;}lead[inner]=off;}}}
        if(stairs&&on&&before.slab>=0){const double q=w.dot(before.along),c=u.dot(before.along);const Solid was=b.all[before.slab];const int side=q>0?1:-1;const double T=c>.7?wide/2*std::abs(q)/c:0;
            if(T>.02&&2*was.h.x>T+.5&&was.kind==Box){
                for(int i:{before.slab,before.slab+1}){Solid& z=b.all[i];const double less=T+(z.c-was.c).dot(was.u)+z.h.x-was.h.x;z.c=z.c-z.u*(less/2);z.h.x-=less/2;}
                const double M=std::max(1.5*T,.55);Solid z;z.kind=Loft;z.mat=Slab;z.u=was.u;z.v=was.w*double(side);z.w=z.u.cross(z.v);z.c=was.c+was.u*(was.h.x-T/2);z.h={M,wide/2,M};const double form[8]={.5*T/M,.5/M,.5*T/M,0,.5*T/M,0,0,0};std::copy(form,form+8,z.s);
                const auto g0=grounds.find(before.slab);if(g0!=grounds.end()){const Paved p{g0->second.g,0,before.slab};grounds.emplace(int(b.all.size()),p);}b.all.push_back(z);
                const double k=T*(wide/2-.11)/(wide/2);for(int i:{0,1})if(before.edge[i]>=0){Solid& e_=b.all[before.edge[i]];const double more=(i==(side>0))?k:-std::min(k,2*e_.h.x-.05);e_.c=e_.c+e_.u*(more/2);e_.h.x+=more/2;}}}
        const int bent=!stairs&&!kind&&on&&before.slab>=0&&before.seed==g.seed&&std::abs(before.wide-wide)<.001?before.slab:-1;const P was_=before.along;
        before.wide=wide;before.edge[0]=before.edge[1]=-1;before.number=code>>5;before.seed=g.seed;before.end=e;before.along=u;before.run=run+l;const int hidden_=on&&before.slab>=0?before.slab+1:-1;before.slab=-1;
        const auto slab=[&](P c,P half,P along,P upright,int mat){Solid q;q.kind=Box;q.mat=mat;q.c=c;q.u=along;q.v=upright;q.w=w;q.h=half;if(mat==Granite){cope(b,q,stairs?.02:0);return;}if(mat==Slab)grounds.emplace(int(b.all.size()),Paved{g,(g.step?g.mid:run+l/2)-c.dot(along),-1});b.all.push_back(q);};
        // A step: one body, and on it a cap for every block. c: middle of the step at its top.
        const auto step=[&](P c,double top,double low,double hx){
            if(!g.step||top-low<.12){slab({c.x,(top+low)/2,c.z},{hx,(top-low)/2,wide/2},u,{0,1,0},Slab);return;}
            const double sink=.045;g.sunk=sink;slab({c.x,(top-sink+low)/2,c.z},{hx,(top-sink-low)/2,wide/2},u,{0,1,0},Slab);g.sunk=0;
            const way::Way m=way::make(g,1e-3,Weather{});const double half=wide/2,feet=.30*half*(wall::noise(g.mid/5.5,3.1,int(g.seed%53+18))-.5),broad=std::max(.35,.42*half);
            const auto worn=[&](double x){return std::exp(-(x-feet)*(x-feet)/(broad*broad));};
            for(double x=-half;x<half-.02;){
                const way::Slab_ s=m.block(g.mid,x+.012);const double to=std::min(half,std::max(x+.05,x+.012-s.u+s.w/2));const int parts=to-x>.62?2:1;const double used=worn((x+to)/2);
                for(int k=0;k<parts;++k){const double a_=x+(to-x)*k/parts,b_=x+(to-x)*(k+1)/parts,ya=.005-.016*worn(a_),yb=.005-.016*worn(b_),lean=std::atan2(yb-ya,b_-a_),co=std::cos(lean),si=std::sin(lean);
                    const double cut=.007+.022*used+.007*wall::rnd(s.i,g.step,913),more=1+cut/hx/4,H=(sink+.0015+(ya+yb)/2+std::abs(yb-ya)/2)/2,mid=(a_+b_)/2;
                    Solid q;q.kind=Loft;q.mat=Slab;q.u=u;q.v=P{0,co,0}-w*si;q.w=w*co+P{0,si,0};q.h={hx*more,H,(b_-a_)/2/co+.0006};
                    q.c=P{c.x,top+(ya+yb)/2,c.z}+w*mid-q.v*H-u*(g.front*(cut/4-.0045));const double f_=cut/hx/4/more;const double form[8]={(1-cut/hx/4)/more,1,-f_,0,-f_*g.front,0,0,0};std::copy(form,form+8,q.s);
                    Paved p{g,g.mid-q.c.dot(u),-1};p.shift=mid;p.g.cut=cut;p.g.cap=2*H;grounds.emplace(int(b.all.size()),p);b.all.push_back(q);}
                x=to;}};
        if(stairs){
            const int n=std::max(1,int(std::ceil(std::abs(d.y)/.17)));
            if(kinds.count(code>>5)&&blocks()){const double low=std::min(a.y,e.y)-.35;for(int i=0;i<n;++i){const double q=(i+.5)/n,top=a.y+d.y*(d.y>0?(i+1.)/n:double(i)/n);if(stairBlocks()){g.step=i+1;g.mid=run+l*q;g.going=l/n+.03;g.front=d.y>0?-1:1;g.level=d.y>0?i==n-1:!i;g.drop=std::abs(d.y)/n;}step({a.x+d.x*q,top,a.z+d.z*q},top,low,l/n/2+.015);}g.step=0;}else{
            for(int i=0;i<n;++i){const double q=(i+.5)/n,top=a.y+d.y*(d.y>0?(i+1.)/n:double(i)/n);if(stairBlocks()){g.step=i+1;g.mid=run+l*q;g.going=l/n+.03;g.front=d.y>0?-1:1;g.level=d.y>0?i==n-1:!i;g.drop=std::abs(d.y)/n;}step({a.x+d.x*q,top,a.z+d.z*q},top,top-.3,l/n/2+.015);}
            g.step=0;                                                    // the numbers above are for the treads only
            // A sloping slab carries the steps, and a stone cheek on each side closes them: no jagged underside, no gaps.
            const double s=d.size(),rise=std::abs(d.y)/n*(l/s);const P f_=d*(1/s),v=w.cross(f_),over=v.y>0?v:v*-1.;
            slab((a+e)*.5-over*.185,{s/2,.165,wide/2},f_,over,Slab);
            for(int k:{-1,1})slab((a+e)*.5+w*(k*(wide/2-.06))+over*((rise+.08-.36)/2),{s/2+.02,(rise+.08+.36)/2,.07},f_,over,Granite);}
        }else{
            const double s=d.size();const P f=d*(1/s),v=w.cross(f);const P upright=v.y>0?v:v*-1.;const int under=hidden_;before.slab=int(b.all.size());
            slab((a+e)*.5-upright*.5,{s/2,.5,wide/2},f,upright,Slab);beneath.emplace(int(b.all.size()),1);slab((a+e)*.5-upright*.53,{s/2+.4,.5,wide/2},f,upright,Slab);
            if(on&&under>=0){const P v0=b.all[under].u;const double was_=v0.y/std::hypot(v0.x,v0.z),now_=f.y/std::hypot(f.x,f.z),drop=was_-now_;      // the way gets flatter here: both hidden plates would come out
                if(drop*.4>.02){const double less=.4-.02/drop;Solid& z=b.all[before.slab+1];z.c=z.c+z.u*(less/2);z.h.x-=less/2;Solid& y=b.all[under];y.c=y.c-y.u*(less/2);y.h.x-=less/2;}}      // tops meet edge to edge; the longer one, 3 cm lower, closes the wedge at a bend
            for(int i:{before.slab,before.slab+1})if(const auto p=grounds.find(i);p!=grounds.end()){p->second.from=run;p->second.len=l;}
            if(bent>=0){const P w0{-was_.z,0,was_.x};const double T=w0.dot(u)/(1+w0.dot(w));
                if(std::abs(T)>1e-4&&std::abs(T)*wide<.8*l&&std::abs(T)*wide<.8*grounds[bent].len){for(int i:{bent,bent+1})if(const auto p=grounds.find(i);p!=grounds.end()){p->second.bend[1]=-T;p->second.next[1]=before.slab;}for(int i:{before.slab,before.slab+1})if(const auto p=grounds.find(i);p!=grounds.end()){p->second.bend[0]=T;p->second.next[0]=bent;}}}
            if(kind)banks(b,a,e,f,upright,w,wide,g,run,kind);else for(int k:{-1,1})if((k<0?g.left:g.right)==way::Open){const int q=k>0;slab((a+e)*.5+f*(lead[q]/2)+w*(k*(wide/2-.11))-upright*.02,{s/2-lead[q]/2,.07,.13},f,upright,Granite);before.edge[q]=int(b.all.size())-1;}
        }
        if(kind)for(size_t i=first;i<b.all.size();++i)if(const auto p=grounds.find(int(i));p!=grounds.end())p->second.kind=kind;
        floors.push_back({(a.x+e.x)/2,(a.z+e.z)/2,u.x,u.z,l/2,kind?wide*.36:wide/2,std::min(a.y,e.y)-1.2,std::max(a.y,e.y)});
    }
    // One house of the kit, moved to its place in the picture. With PERI_CIV_PRINTS=FILE: number and fingerprint of every house, to compare two pictures.
    std::vector<Copy> build(const Lot& l,const More* m){
#ifdef CIV_KIT_PLAN
        if(!m||!m->planned)stop("house "+std::to_string(l.seed)+" has no `plan` line: make the place file again");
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
    // PERI_CIV_COPING: where two walls meet at an angle one square stone covers both copings; where their ends miss each other by up to 45 cm a corner pier fills the gap.
    void corners(Build& b,const std::vector<End>& ends){
        const auto cell=[](double x,double z){return (long long)std::floor(x)*1000003+(long long)std::floor(z);};std::unordered_map<long long,std::vector<size_t>> by;for(size_t i=0;i<ends.size();++i)if(ends[i].thick>=.25)by[cell(ends[i].x,ends[i].z)].push_back(i);
        std::vector<char> done(ends.size(),0);int caps=0,stood=0;
        for(size_t i=0;i<ends.size();++i){
            const End& e=ends[i];if(done[i]||e.thick<.25)continue;std::vector<size_t> with;double far=0,turn=0,high=e.top,least=e.top,low=e.low,x=e.x,z=e.z;
            for(int g=0;g<9;++g)if(const auto there=by.find(cell(e.x+g%3-1,e.z+g/3-1));there!=by.end())for(size_t j:there->second){
                const End& o=ends[j];const double apart=std::hypot(o.x-e.x,o.z-e.z);if(j==i||j==(i^1)||done[j]||apart>=.45||std::abs(o.top-e.top)>=.6)continue;
                with.push_back(j);far=std::max(far,apart);turn=std::max(turn,std::abs(std::sin(o.turn-e.turn)));high=std::max(high,o.top);least=std::min(least,o.top);low=std::min(low,o.low);x+=o.x;z+=o.z;}
            if(with.empty()||(turn<.2&&far<.06&&high-least<.05))continue;
            done[i]=1;for(size_t j:with)done[j]=1;
            const double n=double(with.size()+1),half=e.thick/2+.07+far/2,top=high+.15;x/=n;z/=n;const P u{std::cos(e.turn),0,std::sin(e.turn)},w{-u.z,0,u.x};
            const auto box=[&](double from,double to,double r,int mat){Solid q;q.kind=Box;q.mat=mat;q.c={x,(from+to)/2,z};q.u=u;q.v={0,1,0};q.w=w;q.h={r,(to-from)/2,r};b.all.push_back(q);};
            if(far>=.06||high-least>.1||(plastered()&&turn>=.2)){if(plastered())footings[int(b.all.size())]={x,z,x,z,low+1.3,low+1.3};pier(x,z,u,half-.035);box(low,high+.03,half-.035,int(e.mat));++stood;}
            single.emplace(int(b.all.size()),stoneNumber({x,top,z}));box(std::max(high-.02,least-.02),top,half,Granite);++caps;}
        std::fprintf(stderr,"PERI_CIV: %d corner stones, %d of them on a corner pier\n",caps,stood);
    }
    void finish(Build& b,const std::vector<End>& ends,int){
        mitre(b,ends);if(coping())corners(b,ends);
        int made=0;std::unordered_map<long long,std::vector<size_t>> by;const auto cell=[](double x,double z){return (long long)std::floor(x)*1000003+(long long)std::floor(z);};for(size_t i=0;i<ends.size();++i)by[cell(ends[i].x,ends[i].z)].push_back(i);
        for(size_t i=0;i<ends.size();++i){
            const End& e=ends[i];bool open=true;for(int g=0;g<9&&open;++g)if(const auto there=by.find(cell(e.x+g%3-1,e.z+g/3-1));there!=by.end())for(size_t j:there->second)if((j^1)!=i&&j!=i&&std::hypot(ends[j].x-e.x,ends[j].z-e.z)<.45&&std::abs(ends[j].top-e.top)<.6)open=false;
            for(const Cut& c:homes){if(!open)break;const double p=e.x-c.x,q=e.z-c.z;if(std::abs(p*c.ax+q*c.az)<c.hx+.12&&std::abs(q*c.ax-p*c.az)<c.hz+.12)open=false;}
            if(!open||(coping()&&e.thick<.25))continue;++made;const P u{std::cos(e.turn),0,std::sin(e.turn)},w{-u.z,0,u.x};const double r=e.thick/2+.06,top=e.top+.17;
            const auto box=[&](double low,double high,double half,int mat){Solid q;q.kind=Box;q.mat=mat;q.c={e.x,(low+high)/2,e.z};q.u=u;q.v={0,1,0};q.w=w;q.h={half,(high-low)/2,half};b.all.push_back(q);};
            if(plastered())footings[int(b.all.size())]={e.x,e.z,e.x,e.z,e.low+1.3,e.low+1.3};pier(e.x,e.z,u,r);box(std::min(e.low,e.top-.5),top,r,int(e.mat));if(coping())single.emplace(int(b.all.size()),stoneNumber({e.x,top,e.z}));box(top,top+.09,r+.045,Granite);
        }
        std::fprintf(stderr,"PERI_CIV: %zu wall ends, %d of them free, each with a pier\n",ends.size(),made);
    }
    // Wall along an edge: foot and head at both ends, thickness, material.
    std::vector<std::array<int,3>> built;                               // of each wall: its body, its first and its last coping stone
    static void reach(Solid& q,P out,double more){const bool loft=q.kind==Loft;const P a=loft?q.v:q.u;double& h=loft?q.h.y:q.h.x;if(h+more/2<.01)return;q.c=q.c+a*((a.dot(out)>0?1:-1)*more/2);h+=more/2;}
    mutable std::unordered_map<int,int> joined;                         // body of a wall -> which ends run on into another wall: 1 its start, 2 its end
    // The long face of a wall whose nearer end runs on: no rim there.
    // What the direction of a wall's face gains near a bend, half of the way to the next piece at the joint itself.
    P bend(const Solid* s,P p,P n)const{
        P more{0,0,0};if(joined.empty()||!s||std::abs(n.y)>.3)return more;const auto& all=kit.lib.f.part[root].solid;if(s<all.data()||s>=all.data()+all.size()||!joined.count(int(s-all.data())))return more;
        const auto it=runAt.find(cell(p.x,p.z));if(it==runAt.end())return more;double best=.06;int on=-1,side=1;double along=0;
        for(int i:it->second){const Run& r=runs[size_t(i)];const double dx=p.x-r.x,dz=p.z-r.z,a=dx*r.ux+dz*r.uz,b=dz*r.ux-dx*r.uz,out=std::max({-a,a-r.len,0.});const int k=b>0?1:-1;
            if(out>=best||std::abs(std::abs(b)-r.half)>.02||k*(n.z*r.ux-n.x*r.uz)<.9)continue;best=out;on=i;side=k;along=a;}
        if(on<0)return more;const Run& r=runs[size_t(on)];const double R=std::min(.30,r.len/2);
        for(int e:{-1,1}){const int j=on+e;if(j<0||j>=int(runs.size())||runs[size_t(j)].key!=r.key)continue;const Run& o=runs[size_t(j)];if(o.ux*r.ux+o.uz*r.uz<.9)continue;
            const double off=std::clamp((e>0?r.len-along:along)/R,0.,1.);if(off>=1)continue;const double k=.5*(1-off*off*(3-2*off))*side;more=more+P{-(o.uz-r.uz)*k,0,(o.ux-r.ux)*k};}
        return more;}
    bool runsOn(const Solid* s,P p,P n)const{
        if(joined.empty()||!s)return false;const auto& all=kit.lib.f.part[root].solid;if(s<all.data()||s>=all.data()+all.size())return false;const auto q=joined.find(int(s-all.data()));if(q==joined.end())return false;
        const P a=s->kind==Loft?s->v:s->u;return std::abs(n.dot(a))<.3&&std::abs(n.y)<.3&&(q->second&((p-s->c).dot(a)>0?2:1));}
    void mitre(Build& b,const std::vector<End>& ends)const{
        if(built.size()*2!=ends.size()){std::fprintf(stderr,"PERI_CIV: %zu walls but %zu ends, corners stay as they are\n",built.size(),ends.size());return;}
        const auto cell=[](double x,double z){return (long long)std::floor(x)*1000003+(long long)std::floor(z);};std::unordered_map<long long,std::vector<size_t>> by;for(size_t i=0;i<ends.size();++i)by[cell(ends[i].x,ends[i].z)].push_back(i);int made=0;
        for(size_t i=0;i<ends.size();++i){const End& e=ends[i];if(e.thick<.25||built[i/2][0]<0)continue;int met=0;size_t other=0;
            for(int g=0;g<9;++g)if(const auto there=by.find(cell(e.x+g%3-1,e.z+g/3-1));there!=by.end())for(size_t j:there->second)if(j/2!=i/2&&std::hypot(ends[j].x-e.x,ends[j].z-e.z)<.003){++met;other=j;}
            if(met!=1||built[other/2][0]<0||std::abs(ends[other].thick-e.thick)>.001)continue;
            const auto out=[&](size_t k){const double q=k&1?1:-1;return P{q*std::cos(ends[k].turn),0,q*std::sin(ends[k].turn)};};const P mine=out(i);const double c=-mine.dot(out(other)),s=std::sqrt(std::max(0.,1-c*c));if(c>.9)joined[built[i/2][0]]|=i&1?2:1;if(c<=0||s<.009||s>=.2)continue;
            const double half=s/(1+c);reach(b.all[built[i/2][0]],mine,e.thick/2*half-.01);if(coping()&&std::abs(ends[other].top-e.top)<.02)reach(b.all[built[i/2][i&1?2:1]],mine,(e.thick/2+.04)*half+.004);++made;}
        std::fprintf(stderr,"PERI_CIV: %d wall ends cut to their corner\n",made);
    }
    void wall(Build& b,const double* v){
        built.push_back({-1,-1,-1});const int body=int(b.all.size());
        const double dx=v[2]-v[0],dz=v[3]-v[1],l=std::hypot(dx,dz);if(l<.05)return;const P u{dx/l,0,dz/l},w{-u.z,0,u.x};
        const double low=std::min(v[4],v[5]),top=(v[6]+v[7])/2,s=(v[7]-v[6])/l;runOn(v,u,l,s);Solid q;q.kind=Box;q.mat=wears(v[9],v[8]);if(plastered()&&v[8]>=.25)footings[int(b.all.size())]={v[0],v[1],v[2],v[3],v[4]+1.3,v[5]+1.3};if(std::abs(v[7]-v[6])<.02){q.c={(v[0]+v[2])/2,(low+top)/2,(v[1]+v[3])/2};q.u=u;q.v={0,1,0};q.w=w;q.h={l/2+.01,(top-low)/2,v[8]/2};b.all.push_back(q);}
        else{                                                            // sloping top: one loft along the wall, an upright section at either end, both on the same level foot
            const double a=(v[6]-low)/2,e=(v[7]-low)/2,M=std::max(a,e)+std::abs(e-a)/2,t=v[8]/2;Solid r;r.kind=Loft;r.mat=q.mat;r.c={(v[0]+v[2])/2,low+(a+e)/2,(v[1]+v[3])/2};r.u={0,1,0};r.v=u;r.w=r.u.cross(r.v);r.h={M,l/2+.01,M};
            const double form[8]={(a+e)/2/M,t/M,(e-a)/2/M,0,(e-a)/2/M,0,0,0};std::copy(form,form+8,r.s);b.all.push_back(r);
        }
        const P f=P{u.x,s,u.z}.unit(),n=P{-u.x*s,1,-u.z*s}.unit();q.w=w;q.c={(v[0]+v[2])/2,top,(v[1]+v[3])/2};
        q.h={l/2*std::sqrt(1+s*s)+.01,.06+std::abs(s)*.05,v[8]/2+.04};q.c.y=top+.11-q.h.y*std::sqrt(1+s*s);q.u=f;q.v=n;q.mat=Granite;cope(b,q,.01);built.back()={body,body+1,int(b.all.size())-1};      // coping stone
    }
    // Paving level where the plan cuts into the land at (x,z), else a very large number.
    // How far on (in units of the ray) x,z stays inside one of the cuts it lies in now; -1: it lies in none. Held back by a little, so rounding cannot matter.
    double cutOn(double x,double z,double dx,double dz)const{
        double on=-1;
        const auto one=[&](const Cut& c){const double p=x-c.x,q=z-c.z,a=p*c.ax+q*c.az,b=q*c.ax-p*c.az;if(!(std::abs(a)<=c.hx&&std::abs(b)<=c.hz))return;
            const double u=dx*c.ax+dz*c.az,w=dz*c.ax-dx*c.az;double far=1e9;constexpr double back=1e-6;
            if(u>1e-12)far=std::min(far,(c.hx-back-a)/u);else if(u<-1e-12)far=std::min(far,(-c.hx+back-a)/u);else if(std::abs(a)>c.hx-back)far=0;
            if(w>1e-12)far=std::min(far,(c.hz-back-b)/w);else if(w<-1e-12)far=std::min(far,(-c.hz+back-b)/w);else if(std::abs(b)>c.hz-back)far=0;
            on=std::max(on,std::max(0.,far));};
        const auto near=cutsAt.find(cell(x,z));if(near!=cutsAt.end())for(int i:near->second)one(cuts[i]);return on;
    }
    double cut(double x,double z,double* over=nullptr)const{
        double low=1e9;const auto near=cutsAt.find(cell(x,z));if(near==cutsAt.end())return low;for(int i:near->second){const Cut& c=cuts[i];const double p=x-c.x,q=z-c.z,a=p*c.ax+q*c.az;if(std::abs(a)<=c.hx&&std::abs(q*c.ax-p*c.az)<=c.hz){low=std::min(low,c.y+c.tilt*a);if(over)*over=std::max(*over,c.y+c.tilt*a+c.over);}}return low;
    }
    Place(){
        const auto start=std::chrono::steady_clock::now();
        const char* name=std::getenv("PERI_CIV_PLACE");if(!name)stop("PERI_CIV_PLACE is not set");std::FILE* f=std::fopen(name,"r");if(!f)stop(std::string("cannot open ")+name);
        char what[32];Build all;int houses=0;
        struct Post {P at,to;double high;bool post;double lumens=0;};std::vector<Post> posts;std::vector<civ::waylamps::Way> walked;std::vector<End> ends;std::vector<Block> blocks;struct Grand {std::string name;P at;double spin;};std::vector<Grand> grand;double clear=6;std::unique_ptr<civ::QuayKit> shore;std::unique_ptr<civ::ShoreUse> use;std::unique_ptr<civ::TerraceKit> high;
        if(const char* extra=std::getenv("PERI_CIV_EXTRA")){
            std::FILE* g=std::fopen(extra,"r");if(!g)stop(std::string("cannot open ")+extra);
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
                const std::vector<Copy> made=civ::pieces(kit,kind,{v[0],v[1],v[2]},v[3],v[4],unsigned(v[5]));if(made.empty())stop(std::string("no piece is called ")+kind);all.copies.insert(all.copies.end(),made.begin(),made.end());
#else
                stop("this program has no civ/structure/pieces.hpp");
#endif
                continue;}
                if(k=="arch"){read(10);if(!(v[3]>v[2]&&v[4]>v[6]&&v[5]>0&&v[6]>0&&v[7]>0))stop(std::string("bad size of an arch in ")+extra);all.arch(v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7],Kit::Round,int(v[9]),v[8]);continue;}      // x, z north, springing line, top, half width, half depth, opening: half width and rise, spin, material
                if(k=="quay"){for(int i=0;i<10;++i)if(std::fscanf(g,"%lf",v+i)!=1)stop("bad line quay in "+std::string(extra));if(!shore)shore=std::make_unique<civ::QuayKit>(kit);shore->piece(all,v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7],int(v[8]),unsigned(v[9]));for(const auto& q:shore->paved){way::Ground w;w.half=q.half;w.left=w.right=way::Open;w.seed=q.seed;w.use=.7;grounds.emplace(q.at,Paved{w,0,-1});}shore->paved.clear();continue;}
                if(k=="clear"){if(std::fscanf(g,"%lf",v)!=1)stop("bad line clear in "+std::string(extra));clear=v[0];continue;}
                if(k=="front"){for(int i=0;i<10;++i)if(std::fscanf(g,"%lf",v+i)!=1)stop("bad line front in "+std::string(extra));if(!shore)shore=std::make_unique<civ::QuayKit>(kit);if(!high)high=std::make_unique<civ::TerraceKit>(kit,*shore);high->front(all,v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7],int(v[8]),unsigned(v[9]));{const double c=std::cos(v[2]),s=std::sin(v[2]),y=(v[6]+v[7])/2;if(v[5]-.3-y>6)cuts.push_back({v[0]+s*1.24,v[1]+c*1.24,c,-s,v[3],1.36,y,(v[7]-v[6])/2/v[3],v[5]-.3-y});}continue;}
                if(k=="climb"){for(int i=0;i<8;++i)if(std::fscanf(g,"%lf",v+i)!=1)stop("bad line climb in "+std::string(extra));if(!shore)shore=std::make_unique<civ::QuayKit>(kit);if(!high)high=std::make_unique<civ::TerraceKit>(kit,*shore);high->climb(all,v[0],v[1],v[2],v[3],v[4],v[5],v[6],unsigned(v[7]));continue;}
                if(k=="laid"){                                      // a thing on sloping ground: what x y z spin seed, then how much the ground rises per metre to x and to z
                    for(int i=0;i<8;++i)if(std::fscanf(g,"%lf",v+i)!=1)stop("bad line laid in "+std::string(extra));if(!use)use=std::make_unique<civ::ShoreUse>(kit);const int what=int(v[0]);if(what<0||what>=int(civ::ShoreUse::Things))stop("unknown laid in "+std::string(extra));
                    all.place(use->thing[what],{v[1],v[2],v[3]},v[4],1,1,1,unsigned(v[5]));auto& c=all.copies.back();const P up=P{-v[6],1,-v[7]}.unit(),along=c.u;c.u=(along-up*along.dot(up)).unit();c.v=up;c.w=c.u.cross(c.v);continue;}
                if(k=="solid"||k=="thing"||k=="boat"){const int n=k=="solid"?11:k=="thing"?6:11;for(int i=0;i<n;++i)if(std::fscanf(g,"%lf",v+i)!=1)stop("bad line "+k+" in "+std::string(extra));if(k=="solid"){if(plastered()&&v[8]<.3&&v[9]<.3)single.emplace(int(all.all.size()),stoneNumber({v[0],v[4],v[1]}));block(all,Block{v[0],v[1],{v[2],v[3]},{v[4],v[5]},v[6],v[7],v[8],v[9],int(v[10])});continue;}if(!use)use=std::make_unique<civ::ShoreUse>(kit);const int what=int(v[0]);if(what<0||what>=(k=="boat"?int(civ::ShoreUse::Boats):int(civ::ShoreUse::Things)))stop("unknown "+k+" in "+std::string(extra));const int made=k=="boat"?use->vessel(what,unsigned(std::abs(v[1])*100+std::abs(v[3])*37)):use->thing[what];all.place(made,{v[1],v[2],v[3]},v[4],1,1,1,unsigned(k=="boat"?std::abs(v[1])*100:v[5]));civ::Fleet::Boat afloat_;if(k=="boat"){afloat_.part=made;afloat_.at={v[1],v[2],v[3]};afloat_.spin=v[4];afloat_.hull={use->longest,use->broad,use->draught,what};afloat_.cut=int(cuts.size());afloat_.rim=use->rim;}if(k=="boat")use->dry(what,[&](double m,double hx,double hz,double up){const double c=std::cos(v[4]),n=-std::sin(v[4]);cuts.push_back({v[1]+c*m,v[3]+n*m,c,n,hx,hz,v[2]+up,0,1.6});afloat_.mid.push_back(m);afloat_.level.push_back(up);++afloat_.cuts;});if(k=="boat"&&civ::Fleet::on()){for(int e:{0,1}){civ::Fleet::Line l;l.from={v[5+3*e],v[6+3*e],v[7+3*e]};l.to={(e?-.44:.46)*use->longest,.62,0};l.mat=Wool;fleet.line(kit.lib.f,afloat_,l);}fleet.boat.push_back(afloat_);}else if(k=="boat")for(int e:{0,1}){const double bow=(e?-.44:.46)*use->longest;const P p{v[1]+std::cos(v[4])*bow,v[2]+.62,v[3]-std::sin(v[4])*bow},q{v[5+3*e],v[6+3*e],v[7+3*e]};all.tube(p,(p+q)*.5-P{0,.5,0},q,.016,Wool);}continue;}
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
                const int n=k=="lot"?6:k=="lamp"?7:k=="plan"?9:k=="block"?11:0;if(!n)stop("unknown word "+k+" in "+extra);for(int i=0;i<n;++i)if(std::fscanf(g,"%lf",v+i)!=1)stop("bad line "+k+" in "+extra);
                if(k=="lot"){More m;m.use=int(v[0]);for(int i=0;i<4;++i)m.ground[i]=v[1+i];m.free=v[5];more.push_back(m);}
                else if(k=="plan"){if(more.empty())stop("plan without lot in "+std::string(extra));More& m=more.back();m.planned=true;m.at={v[0],v[1],v[2]};m.low=v[3];for(int i=0;i<4;++i)m.own[i]=v[4+i];m.spin=v[8];}
                else if(k=="block")blocks.push_back({v[0],v[1],{v[2],v[3]},{v[4],v[5]},v[6],v[7],v[8],v[9],int(v[10])});
                else posts.push_back({{v[0],v[1],v[2]},P{v[3],0,v[4]}.unit(),v[5],v[6]>.5});
            }
            std::fclose(g);
        }
        civ::WorksFile worksFile;if(!worksFile.fault.empty())stop(worksFile.fault);
        for(const auto& q:worksFile.great)grand.push_back({q.name,q.at,q.spin});
        worksFile.clear(blocks,kinds);
        worksFile.build(kit,all);
        if(!grand.empty()){                                          // before the houses: the works add their parts to the kit
#ifdef CIV_GREAT
            const char* works=std::getenv("PERI_CIV_WORKS");if(!works)stop("PERI_CIV_WORKS is not set");const auto begun=std::chrono::steady_clock::now();const civ::Great great(kit,works);
            for(const Grand& q:grand){size_t i=0;while(i<great.work.size()&&great.work[i].name!=q.name)++i;if(i==great.work.size())stop("no great work "+q.name+" in "+works);
                const std::vector<Copy> c=great.at(int(i),q.at,q.spin);all.copies.insert(all.copies.end(),c.begin(),c.end());
                std::fprintf(stderr,"PERI_CIV: great work %s, %zu pieces, %d houses, built in %.2f s\n",q.name.c_str(),c.size(),great.work[i].houses,std::chrono::duration<double>(std::chrono::steady_clock::now()-begun).count());}
#else
            stop("this program has no great works");
#endif
        }
        while(std::fscanf(f,"%31s",what)==1){
            const std::string k=what;double v[12];const auto read=[&](int n){for(int i=0;i<n;++i)if(std::fscanf(f,"%lf",v+i)!=1)stop("bad line "+k+" in "+name);};
            if(k=="origin"){read(4);origin={v[0],v[1],v[2]};zero=v[3];}
            else if(k=="axes"){read(9);east={v[0],v[1],v[2]};up={v[3],v[4],v[5]};north={v[6],v[7],v[8]};}
            else if(k=="house"){                                     // x, street level, z north, spin, width, depth, low, high, epoch, frame, street, seed
                read(12);Lot l;l.at={v[0],v[1],v[2]};l.spin=v[3];l.wide=v[4];l.deep=v[5];l.low=v[6];l.high=v[7];l.epoch=int(v[8]);l.frame=int(v[9]);l.street=int(v[10]);l.seed=unsigned(v[11]);
                {bool fine=l.wide>.5&&l.wide<400&&l.deep>.5&&l.deep<400&&l.high>=2&&l.high<900&&l.at.y+l.high-l.low>=2&&l.at.y+l.high-l.low<1500;for(int i=0;i<12;++i)fine=fine&&std::isfinite(v[i]);      // written so that a NaN fails
                    if(!fine){static int bad=0;if(++bad<=20)std::fprintf(stderr,"PERI_CIV: house %d (seed %u, at %.1f %.1f %.1f, %.2f x %.2f m, floor to roof %.2f, foot to roof %.2f) left out: impossible size in %s%s\n",houses,l.seed,v[0],v[1],v[2],l.wide,l.deep,l.high,l.at.y+l.high-l.low,name,bad==20?"; further ones are not named":"");++houses;continue;}}
                if(!more.empty()){if(size_t(houses)>=more.size())stop("fewer lots than houses in PERI_CIV_EXTRA");const More& m=more[size_t(houses)];l.use=m.use;l.free=m.free;for(int i=0;i<4;++i)l.ground[i]=m.ground[i];}
                const int bath_=bathLot(l.at,l.wide,l.deep);const std::vector<Copy> built=bath_==0?bathHouse(kit,l.at,l.spin,1,14967):bath_==1?std::vector<Copy>{}:build(l,more.empty()?nullptr:&more[size_t(houses)]);all.copies.insert(all.copies.end(),built.begin(),built.end());++houses;
                floors.push_back({l.at.x,l.at.z,std::cos(l.spin),-std::sin(l.spin),l.wide/2,l.deep/2,l.low,l.at.y+l.high});
                cuts.push_back({l.at.x,l.at.z,std::cos(l.spin),-std::sin(l.spin),l.wide/2,l.deep/2,l.at.y,0,std::max(6.,l.high)});homes.push_back(cuts.back());{Foot t{l.at.x,l.at.z,std::cos(l.spin),-std::sin(l.spin),l.wide/2,l.deep/2,{}};for(int i=0;i<4;++i)t.level[i]=std::isfinite(l.ground[i])?l.ground[i]:l.at.y;feet.push_back(t);}      // no hillside inside a house either: from its street level up
            }else if(k=="way"){read(8);worksFile.nextWay(v);way(all,{v[0],v[1],v[2]},{v[3],v[4],v[5]},v[6],int(v[7]));walked.push_back({{v[0],v[1],v[2]},{v[3],v[4],v[5]},v[6],int(v[7])});}
            else if(k=="wall"){read(10);if(!worksFile.nextWall())continue;wall(all,v);for(int q=0;q<2;++q)ends.push_back({v[2*q],v[2*q+1],v[4+q],v[6+q],v[8],std::atan2(v[3]-v[1],v[2]-v[0]),double(wears(v[9],v[8]))});}
            else if(k=="form"){                                      // name, x, y, z north, spin, seed
                char kind[32];if(std::fscanf(f,"%31s",kind)!=1)stop(std::string("bad line form in ")+name);read(5);
                const Make m=maker(kind);if(!m)stop(std::string("no form is called ")+kind);wishes.push_back({m,{v[0],v[1],v[2]},v[3],unsigned(v[4])});m(unsigned(v[4]),0);      // asked for once now: what it reads from disk is read before the first picture
            }else if(k=="cut"){read(8);cuts.push_back({v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7],clear});}
            else stop("unknown word "+k+" in "+name);
        }
        if(const char* crowd=std::getenv("PERI_CIV_PEOPLE");crowd&&*crowd){      // the people of the place, in a file of their own: lines `form name x y z spin seed`
            const std::string bad=people::read(crowd,[&](Make m,double x,double y,double z,double spin,unsigned seed){if(wishes.size()>=16384)stop("too many forms");wishes.push_back({m,{x,y,z},spin,seed});m(seed,0);});if(!bad.empty())stop(bad);}
        std::fclose(f);if(!houses&&wishes.empty()&&all.copies.empty()&&all.all.empty()&&blocks.empty())stop(std::string("nothing at all in ")+name);
        if(!houses&&all.copies.empty()&&all.all.empty())all.put(Oval,{0,0,0},{.0004,.0004,.0004},Dark);      // a place of forms only: a grain, so that the town itself has a box
        for(size_t i=0;i<cuts.size();++i){
            const Cut& c=cuts[i];const double r=std::hypot(c.hx,c.hz)+.01;
            for(double x=std::floor((c.x-r)/16)*16;x<=c.x+r;x+=16)for(double z=std::floor((c.z-r)/16)*16;z<=c.z+r;z+=16)cutsAt[cell(x+8,z+8)].push_back(int(i));
        }
        if(!aged.empty()&&aged.size()!=feet.size())stop("PERI_CIV_EXTRA: `aged` lines and houses differ in number");closeAges();closeRuns();
        for(size_t i=0;i<feet.size();++i){const Foot& c=feet[i];const double r=std::hypot(c.hx,c.hz)+1.5;for(double x=std::floor((c.x-r)/16)*16;x<=c.x+r;x+=16)for(double z=std::floor((c.z-r)/16)*16;z<=c.z+r;z+=16)feetAt[cell(x+8,z+8)].push_back(int(i));}
        finish(all,ends,houses);
        const int boxes=number("PERI_CIV_BOXES",1);boxFrom=int(all.all.size());if(boxes)for(const Block& q:blocks)block(all,q);      // 0: stand-ins left out, 1: grey stone, 2: pink, to find them
        boxTo=boxes==2?int(all.all.size()):boxFrom;if(!blocks.empty())std::fprintf(stderr,"PERI_CIV: %zu plain blocks stand for works that are not built yet: %s\n",blocks.size(),boxes==2?"PINK":boxes?"drawn as they are, NOT for showing":"left out");
        hollows.plant();if(!hollows.empty())std::fprintf(stderr,"PERI_CIV: %zu hollows in the rock\n",hollows.all.size());
        if(posts.empty())civ::waylamps::plan(walked,[&](double x,double y,double z,double tx,double tz,double high){posts.push_back({{x,y,z},{tx,0,tz},high,true});});
        for(const Post& q:posts)streetLamp(all,q.at,q.to,q.high,q.post,q.lumens),gather(q.at,q.to,q.high,q.lumens);
        if(const char* n=std::getenv("PERI_CIV_MYBEDS")){std::FILE* o=std::fopen(n,"w");if(!o)stop(std::string("cannot write ")+n);for(const auto& q:all.beds)std::fprintf(o,"%.4f %.4f %.4f %.6f %.6f %.6f %.6f %.6f %.6f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %d %d\n",q.at.x,q.at.y,q.at.z,q.u.x,q.u.y,q.u.z,q.w.x,q.w.y,q.w.z,q.hx,q.hz,double(q.soil),double(q.headroom),double(q.side),double(q.water),double(q.care),int(q.hangs),int(q.climbs));std::fclose(o);}
        if(civ::Fleet::on())fleet.room(kit.lib.f,all);root=kit.lib.f.add(all.take());if(civ::Fleet::on())fleet.settle(kit.lib.f,{root});lampsOf(root,{0,0,0},{1,0,0},{0,1,0},{0,0,1});behind.make(lamps);if(ShopFronts::on()){std::vector<P> where;for(const LampSpot& l:lamps)where.push_back({l.at[0],l.at[1],l.at[2]});shopList.find(kit,root,{0,0,0},{1,0,0},{0,1,0},{0,0,1});shopList.lamps(where);if(wares::on())warePlan.make(shopList.all,int(shops::lane()));size_t in=0;for(int i:shopList.ofLamp)in+=i>=0;std::fprintf(stderr,"PERI_CIV: %zu shops with hours of their own, %zu of them empty, %zu lamps in them\n",shopList.all.size(),shopList.dusty.size(),in);}box=kit.lib.f.part[root].box;{std::vector<Copy> g;glass::gather<HouseKit,P,Copy>(kit,root,{0,0,0},{1,0,0},{0,1,0},{0,0,1},g);if(!g.empty()){Build b;b.copies=std::move(g);const size_t n=b.copies.size();const int panes_=kit.lib.f.add(b.take());this->clear=panes_;std::fprintf(stderr,"PERI_CIV: clear glass before the rooms of %zu blocks\n",n);}}
        std::fprintf(stderr,"PERI_CIV: %d houses, %.0f bodies shown, %zu lamps, %zu of them street lamps, box %.1f %.1f %.1f to %.1f %.1f %.1f\n",houses,kit.lib.f.shown(root),lamps.size(),posts.size(),box.lo.x,box.lo.y,box.lo.z,box.hi.x,box.hi.y,box.hi.z);
        double bytes=0;for(const Part& q:kit.lib.f.part)bytes+=double(q.solid.size()*sizeof(Solid)+q.copy.size()*sizeof(Copy)+q.two.size()*sizeof(Part::Node)+q.wide.size()*sizeof(Part::Wide)+q.order.size()*4);
        std::fprintf(stderr,"PERI_CIV: %zu stored parts, %.1f MB, of these %.1f MB for the town's %zu copies; made in %.2f s\n",kit.lib.f.part.size(),bytes/1e6,kit.lib.f.part[root].copy.size()*sizeof(Copy)/1e6,kit.lib.f.part[root].copy.size(),std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count());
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
// The nearest form on the ray through a pixel's middle (once.py). t: its distance; no form met: up to where was looked.
struct Eyed {double t=0;float v[16];bool met=false;};
static int skySets(){static const int n=number("PERI_CIV_SKYSETS",16)==64?64:16;return n;}      // different sets of sky directions among neighbouring pixels
// PERI_CIV_SKYSETS=64: the sky light of a picture, one record per pixel and one half smoothed row, in pages made where they are needed. Every field of Gathered is in here (sky64.py reads them from it).
struct Wide {
    static constexpr int N=20,cw=32,ch=16;
    static void keep(const Gathered& g,float* v){const float f[N]={float(g.up[0]),float(g.up[1]),float(g.down[0]),float(g.down[1]),float(g.seen),float(g.around.x),float(g.around.y),float(g.around.z),float(g.aroundLand.x),float(g.aroundLand.y),float(g.aroundLand.z),float(g.back[0].x),float(g.back[0].y),float(g.back[0].z),float(g.back[1].x),float(g.back[1].y),float(g.back[1].z),float(g.toward.x),float(g.toward.y),float(g.toward.z)};std::copy(f,f+N,v);}
    static void read(const double* q,double u,Gathered& g){g.up[0]=q[0]*u;g.up[1]=q[1]*u;g.down[0]=q[2]*u;g.down[1]=q[3]*u;g.seen=q[4]*u;g.around.x=q[5]*u;g.around.y=q[6]*u;g.around.z=q[7]*u;g.aroundLand.x=q[8]*u;g.aroundLand.y=q[9]*u;g.aroundLand.z=q[10]*u;g.back[0].x=q[11]*u;g.back[0].y=q[12]*u;g.back[0].z=q[13]*u;g.back[1].x=q[14]*u;g.back[1].y=q[15]*u;g.back[1].z=q[16]*u;g.toward.x=q[17]*u;g.toward.y=q[18]*u;g.toward.z=q[19]*u;}
    struct Small {float p[3]{},flat[3]{},v[N]{};bool any=false;};      // p from the eye
    struct Row {float v[N],all;};
    template<class T> struct Page {T value[cw*ch];std::atomic<unsigned char> state[cw*ch];Page(){for(auto& x:state)x.store(0,std::memory_order_relaxed);}};
    int w,h,across;size_t count;std::unique_ptr<std::atomic<Page<Small>*>[]> smalls;std::unique_ptr<std::atomic<Page<Row>*>[]> rows;
    Wide(int w_,int h_):w(w_),h(h_),across((w_+cw-1)/cw),count(size_t(across)*((h_+ch-1)/ch)),smalls(new std::atomic<Page<Small>*>[count]),rows(new std::atomic<Page<Row>*>[count]){for(size_t i=0;i<count;++i){smalls[i].store(nullptr,std::memory_order_relaxed);rows[i].store(nullptr,std::memory_order_relaxed);}}
    ~Wide(){for(size_t i=0;i<count;++i){delete smalls[i].load(std::memory_order_relaxed);delete rows[i].load(std::memory_order_relaxed);}}
    Wide(const Wide&)=delete;Wide& operator=(const Wide&)=delete;
    template<class T> Page<T>& page(std::unique_ptr<std::atomic<Page<T>*>[]>& all,int x,int y){auto& slot=all[size_t(y/ch)*across+x/cw];Page<T>* p=slot.load(std::memory_order_acquire);if(!p){std::unique_ptr<Page<T>> fresh(new Page<T>);if(slot.compare_exchange_strong(p,fresh.get(),std::memory_order_acq_rel,std::memory_order_acquire))p=fresh.release();}return *p;}
    static int at(int x,int y){return (y%ch)*cw+x%cw;}
};
struct Dots;
struct Kept {
    std::once_flag widened;std::unique_ptr<Wide> wide_;Wide& wide(){std::call_once(widened,[&]{wide_=std::make_unique<Wide>(w,h);});return *wide_;}
    std::once_flag dotted;std::shared_ptr<Dots> dots;                   // PERI_CIV_POINTS: the small lamps of this picture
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
    static bool once(){static const bool on=[]{const char* e=std::getenv("PERI_CIV_ONCE"),*w=std::getenv("PERI_CIV_EVENWIDTH");return e&&*e=='1'&&w&&*w=='1';}();return on;}
    Kept(std::vector<double> k,int width,int height):key(std::move(k)),w(width),h(height),
        across((w+cw-1)/cw),count(size_t(across)*((h+ch-1)/ch)),slots(new std::atomic<Page*>[count]){
        for(size_t i=0;i<count;++i)slots[i].store(nullptr,std::memory_order_relaxed);
        if(once()){eyed.reset(new std::atomic<Eyes*>[count]);for(size_t i=0;i<count;++i)eyed[i].store(nullptr,std::memory_order_relaxed);}
    }
    // A caller holds the view, and hence this Kept, from lookup through the last read.
    ~Kept(){for(size_t i=0;i<count;++i){delete slots[i].load(std::memory_order_relaxed);if(eyed)delete eyed[i].load(std::memory_order_relaxed);}}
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
struct View {const Place& at;P eye,sun[2];double radius[2];int open,rays;double reach;std::FILE* probe;std::shared_ptr<const Crowd> forms;double hour;int more;bool turn;P ahead,right,over;double scale;int w,h;std::shared_ptr<Kept> kept;int test=0;std::shared_ptr<const sunlist::Picture<Crowd>> list;
#ifdef CIV_GLOW
    std::shared_ptr<const glow::Airy> shine;                            // what shines in the air, sorted by direction from this eye
#endif
    int cellOf(P d)const{const double z=d.dot(ahead);if(z<=0)return 0;const int x=int(std::floor(d.dot(right)/z*scale+w*.5)),y=int(std::floor(d.dot(over)/z*scale+h*.5));return (x&3)|(y&3)<<2;}};      // place of a pixel in its 4 x 4 block
static bool meet(const View& v,P o,P d,double from,double far,double pixel,FormHit& best){
    bool any=false;
    v.forms->walk(o,d,from,far,[&](const Posed& q){
        const P a=q.into(o-q.at),b=q.into(d);FormHit h;
        if(q.near(a,b,from,far)&&q.form->trace(a,b,from,far,pixel,h)&&h.t<far){far=h.t;best=h;best.flat=q.back(h.flat);best.normal=q.back(h.normal);best.paneN=q.back(h.paneN);any=true;}
        return false;
    });
    return any;
}
// As meet() for the ray through the middle of pixel i j, searched once. Kept rounded, and the one who searched gets it rounded too: all see the same.
static bool meetEyed(const View& v,int i,int j,P way,double far,double pixel,FormHit& h){
    bool there=false;v.forms->walk(v.eye,way,.02,far,[&](const Posed& q){there=there||q.near(q.into(v.eye-q.at),q.into(way),.02,far);return there;});if(!there)return false;      // most of the picture: no box on the way, nothing to keep
    Kept& k=*v.kept;auto& page=k.eyes(i,j);const int at=(j%Kept::ch)*Kept::cw+i%Kept::cw;Eyed& e=page.value[at];auto& state=page.state[at];
    const auto give=[&](const Eyed& e){if(!e.met||!(e.t<far))return false;const float* a=e.v;h=FormHit{};h.t=e.t;h.flat={a[0],a[1],a[2]};h.normal={a[3],a[4],a[5]};h.colour={a[6],a[7],a[8]};h.glow={a[9],a[10],a[11]};h.rough=a[12];h.metal=a[13];h.soft=a[14];return true;};
    if(state.load(std::memory_order_acquire)==2&&(e.met||far<=e.t))return give(e);
    FormHit g;const bool met=meet(v,v.eye,way,.02,far,pixel,g);if(met&&g.pane){h=g;return true;}      // clear glass is never kept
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
static bool softWays(){static const bool on=number("PERI_CIV_SOFTWAYS",0)!=0;return on;}      // 1: pieces of a gravel or earth way have no rounded ends, so no straight line where two meet
static const Weather weather=[]{Weather w{.45,.42,.4,.35,{.43,.335,.235}};if(const char* v=std::getenv("PERI_CIV_STONE")){P c;if(std::sscanf(v,"%lf %lf %lf",&c.x,&c.y,&c.z)!=3||!(c.x>0&&c.x<1&&c.y>0&&c.y<1&&c.z>0&&c.z<1))stop("bad PERI_CIV_STONE");w.stone=c;}return w;}();      // colour of the place's own rock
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
    q.age=sett::wornWays()?.6+.4*skin::rnd(int(g.seed),5,77):.25+.6*skin::rnd(int(g.seed),5,77);q.kind=g.half>3.2?sett::Slab:g.half>2.3?sett::Main:g.half>1.9?sett::Market:g.half<1.1||g.seed%5==0?sett::Poor:sett::Plain;
    q.flush=g.right==way::Flush?1:g.left==way::Flush?-1:0;q.drain=g.half<.75?0:g.right==way::House?1:g.left==way::House?-1:g.half>1?(q.flush>0?-1:1):0;return q;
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
static bool dark(const View& v){return v.sun[0].y<.05&&v.sun[1].y<.02;}         // the lamps come on when both suns are low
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
static double hourOf(const Place& p,const float* a){const double up[3]={p.up.x,p.up.y,p.up.z},s[3]={a[0],a[1],a[2]};const double h=peri::civ::localHour(up,s);if(!steady())return h;const double d=std::fmod(h+24,24.);if(d>=23.5||d<6.5)return 2.5;if(static const bool late_=number("PERI_CIV_LATE",0)!=0;late_&&d>=22.4)return 23.;return d<19&&up[0]*s[0]+up[1]*s[1]+up[2]*s[2]>=.05?12.5:21.;}
// What this file makes ahead of the picture (civ-ahead.hpp): the forms as they stand at this time, and for stills the stored sky.
struct Posing {std::shared_ptr<const Crowd> kept,burning[2];double when=0,madeFor=-1;std::vector<std::shared_ptr<const Form>> made;P sun[2];double hour=12,litAt[2]={-1,-1};
    struct Burnt {bool on;double hour;std::vector<LampSpot> light;std::shared_ptr<const Crowd::Nearby> town;};std::vector<std::shared_ptr<const Burnt>> burnt;};      // PERI_CIV_HOURS=1: the lamps of a time of day, sorted once
static Posing& posing(){static Posing q;return q;}
// The kept forms with the lamps that burn under these suns: [0] street lamps off, [1] on. The forms themselves are shared, not made again. The caller holds the gate.
static std::shared_ptr<const Crowd> burning(Posing& q){
    const bool on=q.sun[0].y<.05&&q.sun[1].y<.02&&number("PERI_CIV_LAMPS",1);auto& to=q.burning[on?1:0];auto& at_=q.litAt[on?1:0];const Place& p=place();      // the suns as in dark() above
    if(to&&at_!=q.hour){std::vector<int> turned;p.shopList.switched(at_,q.hour,turned);if(!turned.empty())to=nullptr;at_=q.hour;}
    if(!to){at_=q.hour;auto c=std::make_shared<Crowd>(*q.kept);c->light.clear();c->airy.clear();std::shared_ptr<const Posing::Burnt> known;if(steady())for(const auto& b:q.burnt)if(b->on==on&&b->hour==q.hour)known=b;
        if(known)c->light=known->light;else if(!ShopFronts::on()){if(on)c->light=p.lamps;else if(number("PERI_CIV_LAMPS",1))for(size_t i:p.workLamps)c->light.push_back(p.lamps[i]);}else if(number("PERI_CIV_LAMPS",1))for(size_t i=0;i<p.lamps.size();++i)if(((on||p.shopList.ofLamp[i]>=0)&&p.shopList.burns(i,q.hour))||(!on&&std::binary_search(p.workLamps.begin(),p.workLamps.end(),i)))c->light.push_back(p.lamps[i]);for(Posed& o:c->all)o.form=my::day(std::move(o.form),q.sun[0].y>=.05||q.sun[1].y>=.02);c->bulbs=c->light.size();glowing(*c);c->spread(place().lamps,known?known->town:nullptr);if(steady()&&!known){auto b=std::make_shared<Posing::Burnt>();b->on=on;b->hour=q.hour;b->light.assign(c->light.begin(),c->light.begin()+std::ptrdiff_t(c->bulbs));b->town=c->town;q.burnt.push_back(std::move(b));}to=std::move(c);}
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
        const auto there=[](const Where& w){const Posing& q=posing();return q.kept&&q.when==w.time&&(!steady()||q.madeFor==q.hour);};      // goods and signs depend on the hour too: two hours asked for at one time (the preparation does) are two crowds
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
        peri::civ::ahead::add({"means of materials",0,[kept](const Where& w)->size_t{if(!kept(w)&&civ::meansfile::load(storing(),civ::meansfile::agedOf<wall::Means>(0),PERI_CIV_MEANS_SOURCE))storing().done.store(true,std::memory_order_release);return kept(w)?0:size_t(Stored::walls+Stored::ways+Stored::metals);},
            [](const Where&,size_t n){Stored& s=storing();int i=int(n);if(i<Stored::walls){s.onWall.make(i,weather);return;}i-=Stored::walls;if(i<Stored::ways)s.onWay.make(i,weather);else s.onMetal.make(i-Stored::ways,weather);},
            [](const Where&){if(!storing().done.load(std::memory_order_acquire))civ::meansfile::save(storing(),civ::meansfile::agedOf<wall::Means>(0),PERI_CIV_MEANS_SOURCE);storing().done.store(true,std::memory_order_release);},kept});
        const auto view=[](const Where& w){return static_cast<const View*>(w.view);};const auto wanted=[view](const Where& w){return view(w)&&view(w)->kept&&number("PERI_CIV_STORE",0);};
        peri::civ::ahead::add({"stored sky",1,[=](const Where& w)->size_t{return wanted(w)&&!view(w)->kept->store;},[=](const Where& w,size_t){bake(*view(w));},{},[=](const Where& w){return !wanted(w)||view(w)->kept->store;}});
    });
}
static void ahead(const peri::civ::ahead::Where& w){std::string why;if(!peri::civ::ahead::complete(w,6,why))stop("not ready for this picture: "+why);}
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
    {std::lock_guard<std::mutex> hold(gate);Posing& q=posing();q.sun[0]=sun(a);q.sun[1]=sun(b);{const double up_[3]={p.up.x,p.up.y,p.up.z},s_[3]={a[0],a[1],a[2]};civ::life::dayHour()=peri::civ::localHour(up_,s_);}q.hour=hourOf(p,a);ahead(where);forms=burning(q);
#ifdef CIV_GLOW
        // One to two ms for a street, once per eye and moment, before the first ray; strips of the same picture share it.
        static std::shared_ptr<const Crowd> of;static P from{1e30,0,0};const P eye=p.inside(e);if(of!=forms||(from-eye).size()>1e-9||wide_!=where.pixel){auto list=std::make_shared<glow::Airy>();for(int i:forms->airy){const Posed& a=forms->all[size_t(i)];list->add(a.form.get(),a.at,std::atan2(a.s,a.c));}list->set(eye,where.pixel);shine=std::move(list);of=forms;from=eye;wide_=where.pixel;}
        seenAir=shine;
#endif
    }
    // Local solar time from the main sun's place on its daily circle: 12 when it stands highest, before that it is in the east.
    const double hour=hourOf(p,a);
    std::shared_ptr<Kept> sky;
    if(number("PERI_CIV_EVEN",1)&&number("PERI_CIV_TURN",1)&&number("PERI_CIV_OPEN",6)>0){      // one store per picture, shared by its strips
        const P m=sun(a),q=sun(b);std::vector<double> id{e.x,e.y,e.z,double(c.forward.x),double(c.forward.y),double(c.forward.z),double(c.right.x),double(c.right.y),double(c.right.z),double(c.tanHalf),double(c.w),double(c.h),c.preciseTime(),m.x,m.y,m.z,q.x,q.y,q.z};
        static std::mutex door;static std::vector<std::shared_ptr<Kept>> held;std::lock_guard<std::mutex> hold(door);if(!number("PERI_CIV_FRESH",0))for(const auto& q:held)if(q->key==id)sky=q;      // several cameras may be drawn at once: the last four pictures keep their store
        if(!sky){sky=std::make_shared<Kept>(id,c.w,c.h);static const size_t most=size_t(std::clamp(number("PERI_CIV_HELD",4),1,4));while(held.size()>=most)held.erase(held.begin());held.push_back(sky);}}
    auto made=std::make_shared<View>(View{p,p.inside(e),{sun(a),sun(b)},{ra,rb},std::clamp(number("PERI_CIV_OPEN",6),0,64),std::clamp(number("PERI_CIV_SUN",4),1,64),(p.box.hi-p.box.lo).size(),probe,std::move(forms),hour,number("PERI_CIV_MORE",0),number("PERI_CIV_TURN",1)!=0,
        p.inside(P{c.forward.x,c.forward.y,c.forward.z}),p.inside(P{c.right.x,c.right.y,c.right.z}),p.inside(P{c.up.x,c.up.y,c.up.z}),c.h*.5/c.tanHalf,c.w,c.h,std::move(sky)});
    if(sunlist::Picture<Crowd>::wanted())made->list=sunlist::carved(std::make_shared<sunlist::Picture<Crowd>>(p.kit.lib.f,p.root,made->forms,made->sun,made->radius,made->eye,1/made->scale,made->reach),p.hollows);
#ifdef CIV_GLOW
    made->shine=std::move(seenAir);
#endif
    if(number("PERI_CIV_TEST",0))made->test=int((c.preciseTime()-std::floor(c.preciseTime()))*64+.5);      // 64ths of the engine's time choose the test: several in one run
    if(made->kept&&number("PERI_CIV_STORE",0)){where.view=made.get();std::call_once(made->kept->baked,[&]{std::lock_guard<std::mutex> hold(gate);ahead(where);});}
    return made;
}
// Metres from the end of a lamp's own body to the outside of its hood; 0: no hood. The beams are those given in lampsOf, one group of slim heads has .21 m on its size.
static double hoodOut(const LampSpot& l){return l.edge==-.30f?1.2*l.size+.02:l.edge==-.25f?.4*std::max(0.,l.size-.21)+.02:l.edge==.574f?3.35*l.size+.02:0;}
static bool blocked(const View& v,P o,P d,double far,double near=1e-3){
    Found h;h.t=far;if(v.at.trace(o,d,near,h,true))return true;
    return v.forms->walk(o,d,1e-3,far,[&](const Posed& q){const P a=q.into(o-q.at),b=q.into(d);return q.near(a,b,1e-3,far)&&q.form->blocks(a,b,1e-3,far,0);});
}
// Free share of a sun's disc. Fixed points on the disc: nothing flickers, the half shadow has as many steps as rays.
static double thinned(const View& v,P o,P d){                       // share of light that thin layers let through, along the sun's middle
    double f=1;v.forms->walk(o,d,1e-3,v.reach,[&](const Posed& q){const P a=q.into(o-q.at),b=q.into(d);if(q.near(a,b,1e-3,v.reach))f*=q.form->open(a,b,1e-3,v.reach);return f<=0;});return f;
}
static float discOf(const View& v,int k,P from,int rays);
static float disc(const View& v,int k,P from,int rays){
    bool veiled=true;
    const float free=v.list&&v.list->can(rays)?v.list->free(k,from,rays,veiled,[&](P d){return blocked(v,from,d,v.reach,1e-7);}):discOf(v,k,from,rays);return free>0&&veiled&&!v.forms->empty()?free*float(thinned(v,from,v.sun[k])):free;}
static float discOf(const View& v,int k,P from,int rays){
    const P s=v.sun[k];if(rays<2)return blocked(v,from,s,v.reach,1e-7)?0.f:1.f;
    const P a=(std::abs(s.y)<.9?P{0,1,0}:P{1,0,0}).cross(s).unit(),b=s.cross(a);int seen=0;
    for(int i=0;i<rays;++i){const double r=v.radius[k]*std::sqrt((i+.5)/rays),q=2.399963*i;seen+=!blocked(v,from,(s+a*(r*std::cos(q))+b*(r*std::sin(q))).unit(),v.reach,1e-7);}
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
        if(body)o.colour=g.colour;else if(plain())o=grey(m);else if((thin_=drape(w,wide,veil_)))o=veil_.r.s;else{wall::Cause of;of.house=homeOf(w);v.at.aging(of,on+to*run,m);double wide_=wide;if(const Stored* s=stored()){of.stored(&s->onWall,v.at.above(on+to*run));if(px_>.1||turn)wide_=std::max(wide,wall::Means::to);}o=hullplate::takes(w.what,w.mat)?hullplate::surface(*w.what,w.local,w.ln.unit(),wide_,homeOf(w),weather):wall::surface(w.mat,w.local,w.ln.unit(),wide_,w.key,weather,of);}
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
static P atNight(const View& v,P o,P to,double far,double pixel,double before,double spread,bool bulbs){
    const Forest& f=v.at.kit.lib.f;Found w;w.t=far;FormHit g;const bool wall=f.trace(v.at.root,o,to,1e-3,w);const double near_=wall?w.t:far,wide=pixel*(1+before/std::max(.3,near_))+spread;
    const bool body=!v.forms->empty()&&meet(v,o,to,1e-3,near_,wide,g);const double run=body?g.t:near_;P sum{0,0,0};
    if(wall||body){
        const P on=o+to*run;P m=body?g.flat:w.n,colour;if(m.dot(to)>0)m=m*-1.;bool matt=true;
        if(body){colour=g.colour;sum=g.glow;if(!bulbs&&.2126*sum.x+.7152*sum.y+.0722*sum.z>25)sum=P{0,0,0};}      // over 2000 cd/m2: a bulb of a stall or sign, see glossOf
        else if(w.mat==Lamp){if(bulbs&&v.at.shopList.burnsAt(on,v.hour))sum=v.at.tint(on,w.what?std::max({w.what->h.x,w.what->h.y,w.what->h.z}):0)*(Place::shining*M_PI/250);matt=false;}
        else if(w.mat==Pane||w.mat==Shopfront||w.mat==Workpane){Found look=w;const Inside room=rooms().look(look,std::max(.01,run*wide),v.hour,v.sun);if(room.glass){sum=room.glow*(.92*M_PI/250);matt=false;}else colour={.1,.1,.1};}
        else if(plain())colour={.4,.36,.3};
        else{wall::Cause of;of.house=homeOf(w);double px=std::max(.01,run*wide);if(const Stored* s=stored()){of.stored(&s->onWall,v.at.above(on));px=std::max(px,wall::Means::to);}colour=hullplate::takes(w.what,w.mat)?hullplate::surface(*w.what,w.local,w.ln.unit(),px,homeOf(w),weather).colour:wall::surface(w.mat,w.local,w.ln.unit(),px,w.key,weather,of).colour;}
        if(matt){
            P all{0,0,0};int asked=0;for(int n:v.forms->nearest(on,true)){const LampSpot& l=v.forms->light[size_t(n)];const P e=P{l.at[0],l.at[1],l.at[2]}-on;const double rr=e.dot(e),r=std::sqrt(rr),c=e.dot(m)/std::max(r,1e-6);if(c<=0||r>l.reach)continue;
                const auto soft_=[](double x){x=std::clamp(x,0.,1.);return x*x*(3-2*x);};const double beam=l.edge<=-1?1:soft_((-(e.x*l.aim[0]+e.y*l.aim[1]+e.z*l.aim[2])/r-l.edge)/std::max(1e-3f,l.full-l.edge)),give=c*beam*soft_((l.reach-r)/(l.reach/3))/(rr+l.size*l.size);if(give*std::max({l.power[0],l.power[1],l.power[2]})<.002)continue;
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
        const LampSpot& l=v.forms->light[size_t(k)];const P e=P{l.at[0],l.at[1],l.at[2]}-from;const double rr=e.dot(e),r=std::sqrt(rr);const P to=e*(1/std::max(r,1e-6));const double nl=n.dot(to);if(nl<=.001||to.dot(flat)<=.001||r>l.reach)continue;
        const auto soft_=[](double x){x=std::clamp(x,0.,1.);return x*x*(3-2*x);};const double beam=l.edge<=-1?1:soft_((-(to.x*l.aim[0]+to.y*l.aim[1]+to.z*l.aim[2])-l.edge)/std::max(1e-3f,l.full-l.edge));if(beam<=0)continue;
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
    if(place&64){j1=.5;j2=0;if(v.turn){int m=0;for(int k=0;k<3;++k){const int a=place>>k&1,b=place>>(3+k)&1;m|=((a^b)<<1|b)<<(4-2*k);}j1=(m+.5)/64;j2=(m*19%64)/64.;}}      // one of 64 sets; every 4 x 4 pixels already spread over all heights and all sides
    else{static const int order[16]={0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5};const int cell=v.turn?order[place]:0;j1=v.turn?(cell+.5)/16:.5;j2=v.turn?(cell*7%16)/16.:0;}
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
// PERI_CIV_EVENWIDTH=1: a neighbour's forms are met with the same width of ray as the eye's (scene.cpp: 2*pixel*dot(d,forward)), not with that of the picture's middle.
static bool evenWidth(){static const bool on=number("PERI_CIV_EVENWIDTH",0)>0;return on;}
// One pixel's own light, seen through its middle, so that it does not matter who asks first; the maker never waits for anybody.
static const Wide::Small& smallAt(const View& v,int i,int j){
    Wide& wide=v.kept->wide();auto& page=wide.page(wide.smalls,i,j);auto& entry=page.value[Wide::at(i,j)];auto& state=page.state[Wide::at(i,j)];
    unsigned char none=state.load(std::memory_order_acquire);if(none==2)return entry;
    if(none==0&&state.compare_exchange_strong(none,1,std::memory_order_acq_rel,std::memory_order_acquire)){
        Gathered g;
        const P way=(v.ahead+v.right*((i+.5-v.w*.5)/v.scale)+v.over*((j+.5-v.h*.5)/v.scale)).unit();Found h;h.t=longest();FormHit form;bool found=v.at.kit.lib.f.trace(v.at.root,v.eye,way,.02,h);P n=h.n;double t=h.t;
            if(!v.forms->empty()&&(Kept::once()?meetEyed(v,i,j,way,found?h.t:longest(),way.dot(v.ahead)/v.scale,form):meet(v,v.eye,way,.02,found?h.t:longest(),(evenWidth()?way.dot(v.ahead):1.)/v.scale,form))){found=true;n=form.flat;t=form.t;}
            if(found){if(n.dot(way)>0)n=n*-1.;g=gather(v,v.eye+way*t,n,64|(i&7)|(j&7)<<3);}
        if(g.any){const P o=g.p-v.eye;entry.p[0]=float(o.x);entry.p[1]=float(o.y);entry.p[2]=float(o.z);entry.flat[0]=float(g.flat.x);entry.flat[1]=float(g.flat.y);entry.flat[2]=float(g.flat.z);Wide::keep(g,entry.v);entry.any=true;}
        state.store(2,std::memory_order_release);
    }else while(state.load(std::memory_order_acquire)!=2)std::this_thread::yield();
    return entry;
}
static bool sameFace(const Wide::Small& g,P p,P flat,double foot){if(!g.any||P{g.flat[0],g.flat[1],g.flat[2]}.dot(flat)<.92)return false;const P off=P{g.p[0],g.p[1],g.p[2]}-p;return std::abs(off.dot(flat))<=.2*off.size()+.05*foot+1e-3;}
// The tent over 15 x 15 pixels, first along the row, then down the column.
static Gathered evenedWide(const View& v,int x,int y,P p,P flat){
    constexpr int wide=8;Wide& k=v.kept->wide();
    const auto row=[&](int i,int j)->const Wide::Row*{
        const Wide::Small& own=smallAt(v,i,j);if(!own.any)return nullptr;const P ownP{own.p[0],own.p[1],own.p[2]},ownFlat{own.flat[0],own.flat[1],own.flat[2]};auto& page=k.page(k.rows,i,j);auto& entry=page.value[Wide::at(i,j)];auto& state=page.state[Wide::at(i,j)];
        unsigned char none=state.load(std::memory_order_acquire);if(none==2)return &entry;
        if(none==0&&state.compare_exchange_strong(none,1,std::memory_order_acq_rel,std::memory_order_acquire)){
            double q[Wide::N]{},all=0;const double foot=ownP.size()/v.scale;
            for(int a=1-wide;a<wide;++a){if(i+a<0||i+a>=k.w)continue;const Wide::Small& g=smallAt(v,i+a,j);if(!sameFace(g,ownP,ownFlat,foot))continue;const double w=double(wide-std::abs(a))/wide;all+=w;for(int c=0;c<Wide::N;++c)q[c]+=g.v[c]*w;}
            for(int c=0;c<Wide::N;++c)entry.v[c]=float(q[c]);entry.all=float(all);state.store(2,std::memory_order_release);
        }else while(state.load(std::memory_order_acquire)!=2)std::this_thread::yield();      // its maker waits only for makers of single pixels, and those wait for nobody
        return &entry;
    };
    double q[Wide::N]{},all=0;const double foot=(p-v.eye).size()/v.scale;
    for(int b=1-wide;b<wide;++b){if(y+b<0||y+b>=k.h||!sameFace(smallAt(v,x,y+b),p-v.eye,flat,foot))continue;const Wide::Row* r=row(x,y+b);if(!r)continue;const double w=double(wide-std::abs(b))/wide;all+=r->all*w;for(int c=0;c<Wide::N;++c)q[c]+=r->v[c]*w;}
    if(!(all>0))return gather(v,p,flat,64|(x&7)|(y&7)<<3);Gathered g;g.p=p;g.flat=flat;g.any=true;Wide::read(q,1/all,g);return g;
}
static Gathered evened(const View& v,P d,P p,P flat){
    const double z=d.dot(v.ahead);const int place=v.cellOf(d);if(!v.kept||z<=0)return gather(v,p,flat,place);
    Kept& k=*v.kept;const int x=int(std::floor(d.dot(v.right)/z*v.scale+v.w*.5)),y=int(std::floor(d.dot(v.over)/z*v.scale+v.h*.5));if(x<0||y<0||x>=k.w||y>=k.h)return gather(v,p,flat,place);if(skySets()==64)return evenedWide(v,x,y,p,flat);
    const auto made=[&](int i,int j)->const Gathered&{              // from the pixel's middle, so that it does not matter who asks first
        auto& page=k.page(i,j);const int at=(j%Kept::ch)*Kept::cw+i%Kept::cw;
        auto& entry=page.value[at];auto& state=page.state[at];
        unsigned char none=state.load(std::memory_order_acquire);
        if(none==2)return entry;
        if(none==0&&state.compare_exchange_strong(none,1,std::memory_order_acq_rel,std::memory_order_acquire)){
            const P way=(v.ahead+v.right*((i+.5-v.w*.5)/v.scale)+v.over*((j+.5-v.h*.5)/v.scale)).unit();Found h;h.t=longest();FormHit form;bool found=v.at.kit.lib.f.trace(v.at.root,v.eye,way,.02,h);P n=h.n;double t=h.t;
            if(!v.forms->empty()&&(Kept::once()?meetEyed(v,i,j,way,found?h.t:longest(),way.dot(v.ahead)/v.scale,form):meet(v,v.eye,way,.02,found?h.t:longest(),(evenWidth()?way.dot(v.ahead):1.)/v.scale,form))){found=true;n=form.flat;t=form.t;}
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
// PERI_CIV_BODYSMOOTH=1: from close up each of the 16 sets of rays drew the outline of posts and awnings on a face. The same 25 samples, taken further apart: an odd step meets all 16 sets.
static bool bodySmooth(){static const bool on=number("PERI_CIV_BODYSMOOTH",0)>0;return on;}
__attribute__((noinline)) static Gathered evenedBody(const View& v,P d,P p,P flat){
    const double foot_=(p-v.eye).size()/v.scale;const int step=std::clamp(int(.006/std::max(foot_,1e-5)),1,9)|1;if(step<3)return evened(v,d,p,flat);
    const double z=d.dot(v.ahead);const int place=v.cellOf(d);if(!v.kept||z<=0)return gather(v,p,flat,place);
    Kept& k=*v.kept;const int x=int(std::floor(d.dot(v.right)/z*v.scale+v.w*.5)),y=int(std::floor(d.dot(v.over)/z*v.scale+v.h*.5));if(x<0||y<0||x>=k.w||y>=k.h)return gather(v,p,flat,place);if(skySets()==64)return evenedWide(v,x,y,p,flat);
    const auto made=[&](int i,int j)->const Gathered&{              // from the pixel's middle, so that it does not matter who asks first
        auto& page=k.page(i,j);const int at=(j%Kept::ch)*Kept::cw+i%Kept::cw;
        auto& entry=page.value[at];auto& state=page.state[at];
        unsigned char none=state.load(std::memory_order_acquire);
        if(none==2)return entry;
        if(none==0&&state.compare_exchange_strong(none,1,std::memory_order_acq_rel,std::memory_order_acquire)){
            const P way=(v.ahead+v.right*((i+.5-v.w*.5)/v.scale)+v.over*((j+.5-v.h*.5)/v.scale)).unit();Found h;h.t=longest();FormHit form;bool found=v.at.kit.lib.f.trace(v.at.root,v.eye,way,.02,h);P n=h.n;double t=h.t;
            if(!v.forms->empty()&&(Kept::once()?meetEyed(v,i,j,way,found?h.t:longest(),way.dot(v.ahead)/v.scale,form):meet(v,v.eye,way,.02,found?h.t:longest(),(evenWidth()?way.dot(v.ahead):1.)/v.scale,form))){found=true;n=form.flat;t=form.t;}
            if(found){if(n.dot(way)>0)n=n*-1.;entry=gather(v,v.eye+way*t,n,(i&3)|(j&3)<<2);}
            state.store(2,std::memory_order_release);
        }else while(state.load(std::memory_order_acquire)!=2)std::this_thread::yield();      // the maker never waits for anybody
        return entry;
    };
    Gathered sum;sum.p=p;sum.flat=flat;sum.any=true;double all=0;const double foot=(p-v.eye).size()/v.scale;
    for(int ring=step;ring>=1;ring=ring>1?(ring/3)|1:0)for(int j=-2;j<=2;++j)for(int i=-2;i<=2;++i){if(ring<step&&!i&&!j)continue;
        if(x+i*ring<0||y+j*ring<0||x+i*ring>=k.w||y+j*ring>=k.h)continue;const Gathered& g=made(x+i*ring,y+j*ring);if(!g.any)continue;const double lean=g.flat.dot(flat);if(lean<=.8)continue;
        const P off=g.p-p;if(std::abs(off.dot(flat))>.35*off.size()+.05*foot+1e-3||off.size()>.06)continue;      // another surface, a step or an edge
        const double w=(std::abs(i)==2?.5:1.)*(std::abs(j)==2?.5:1.)*std::min(1.,(lean-.8)*8);all+=w;for(int q=0;q<2;++q){sum.up[q]+=g.up[q]*w;sum.down[q]+=g.down[q]*w;}sum.seen+=g.seen*w;sum.around=sum.around+g.around*w;sum.aroundLand=sum.aroundLand+g.aroundLand*w;sum.toward=sum.toward+g.toward*w;for(int q=0;q<2;++q)sum.back[q]=sum.back[q]+g.back[q]*w;
    }
    if(!(all>0))return gather(v,p,flat,place);const double u=1/all;sum.seen*=u;sum.around=sum.around*u;sum.aroundLand=sum.aroundLand*u;sum.toward=sum.toward*u;for(int q=0;q<2;++q)sum.back[q]=sum.back[q]*u;return sum;
}
static double bodyShare(double wide,double far,double pixel){if(pointing()==3)return 0;const double x=std::clamp(2*wide/(far*pixel)-1.5,0.,1.);return x*x*(3-2*x);}      // how much of a lamp is drawn as a body: 0 under 1.5 pixels, 1 over 2.5
unsigned trace(const View& v,const Rays& r_,int lanes,Hits& out){
    unsigned all=0;const Forest& f=v.at.kit.lib.f;Rays bare;if(v.test&2){bare=r_;for(int i=0;i<lanes;++i)if(bare.far[i]>.05f)bare.far[i]=1e6f;}const Rays& r=v.test&2?bare:r_;      // test 2: as if the engine's land were not there
    const peri::civ::SkyStore* store=v.kept?v.kept->store.get():nullptr;unsigned later=0;alignas(64) float at[3][most]{},up[3][most]{},away_[most]{};
    for(int i=0;i<lanes;++i){
        const P world{r.d[0][i],r.d[1][i],r.d[2][i]};
        if(v.probe&&r.far[i]<1e5f){static std::mutex one;const P q=v.at.origin+v.at.outside(v.eye)+world*double(r.far[i]);std::lock_guard<std::mutex> hold(one);std::fprintf(v.probe,"%.3f %.3f %.3f %.3f\n",q.x,q.y,q.z,double(r.far[i]*r.pixel[i]));}
        // Land at the lens itself: the eye stands lower than the engine's uncut land. In a cut lane or a hall we look on, anywhere else it is land.
        const bool under=!(r.far[i]>.05f);if(under){if(!(r.far[i]>=0))continue;double over=-1e9;const double y=v.at.cut(v.eye.x,v.eye.z,&over);if(!(v.eye.y>y-.05&&v.eye.y<over)&&!v.at.hollows.at(v.eye))continue;}
        const P d=v.at.inside(world);Found h;h.t=r.far[i];double lift=0;bool found,own=false;FormHit form;const Hollow* hall=nullptr;
        {Span s{spent.hit};++spent.rays;found=f.trace(v.at.root,v.eye,d,.02,h);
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
            const auto met=[&]{const double far=found?h.t:under?0.:double(r.far[i]);
                if(Kept::once()&&v.kept&&!under){const double z=d.dot(v.ahead);if(z>0){const double a=d.dot(v.right)/z*v.scale+v.w*.5,b=d.dot(v.over)/z*v.scale+v.h*.5;const int x=int(std::floor(a)),y=int(std::floor(b));
                    if(x>=0&&y>=0&&x<v.kept->w&&y<v.kept->h&&std::abs(a-x-.5)<.02&&std::abs(b-y-.5)<.02){const P way=(v.ahead+v.right*((x+.5-v.w*.5)/v.scale)+v.over*((y+.5-v.h*.5)/v.scale)).unit();const double wide=way.dot(v.ahead)/v.scale;if(std::abs(r.pixel[i]-wide)<1e-3*wide)return meetEyed(v,x,y,way,far,wide,form);}}}
                return meet(v,v.eye,d,.02,far,r.pixel[i],form);};
            if(!v.forms->empty()&&met()){own=found=true;lift=0;if(form.t<r.far[i])hall=nullptr;h.t=form.t;h.n=form.flat;}}
        double glassT=0;P glassN{0,1,0};if(found&&v.at.clear>=0&&!(own&&form.pane)){Found g;g.t=h.t;if(f.trace(v.at.clear,v.eye,d,.02,g)){glassT=g.t;glassN=g.n;}}      // the eye looks through it
        bool air=false;if(!found&&v.at.clear>=0){Found g;g.t=std::min(double(r.far[i]),1e5);if(f.trace(v.at.clear,v.eye,d,.02,g)){h=g;found=air=true;lift=0;hall=nullptr;}}      // rooms: a pane with only sky or land behind it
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
            if(close){Span part{spent.cause};cause=wall::causes(v.eye+d*t,flat,{0,1,0},px,[&](P o,P way,double far){Found w;w.t=far;return v.at.trace(o,way,1e-3,w)?way.y<-.9?v.at.downTo(w.what,o+way*w.t,w.t):w.t:far;});
                if(wall::Means::aged()&&cause.ground<2.9){Found w;w.t=3;const P o_=v.eye+d*t+flat*.42;const double low=v.at.trace(o_,{0,-1,0},1e-3,w)?v.at.downTo(w.what,o_-P{0,w.t,0},w.t):1e9;if(low>cause.ground+.06)cause.ground=low;}}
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
            cause.house=homeOf(h);cause.whole=v.at.stoneOf(h.what);if(close&&std::abs(flat.y)<.5)if(const double low=v.at.footOf(h.what,v.eye+d*t);low>-1e8)cause.ground=std::min(cause.ground,std::max(0.,(v.eye+d*t).y-low));{static const bool soil=number("PERI_CIV_SOIL",0)!=0;cause.soil=soil;}if(means)cause.stored(&means->onWall,atFoot<1e8?atFoot:v.at.above(v.eye+d*t));
            if(close){Span part{spent.shade};cause.shade=wall::shaded(flat,{0,1,0},v.at.inside({0,1,0}).unit());}
            v.at.aging(cause,v.eye+d*t,flat);
            }
            if(h.mat==Slab&&h.what)if(const Place::Paved* g=v.at.ground(h.what)){paved=g->g;paved.water=wetness();if(means)paved.far=&means->onWay;paved.shade=std::clamp(1-flat.dot(v.at.inside({0,1,0}).unit()),0.,1.)*.5;onWay=true;      // shade: a stand-in, no neighbours counted
                if(g->as>=0){plate=&f.part[v.at.root].solid[size_t(g->as)];g=v.at.ground(plate);h.ln=plate->v;}else plate=h.what;
                spot=h.local+plate->u*g->phase+plate->w*(paved.step?g->shift:0.);
                if(g->kind){soil.kind=g->kind;soil.half=paved.half;soil.use=paved.use;soil.shade=paved.shade;shift=g->shift;if(g->yard>=0)soil.walked=track::tread(v.at.yards[size_t(g->yard)],h.local.x,h.local.z,px);}else soil.kind=0;
                if(setts()&&!paved.stairs&&!g->kind){
                    laid=true;bool turned=false;const auto along_=[&]{return spot.dot(plate->u);};const auto over_=[&]{return (spot-plate->c).dot(plate->w);};
                    for(int k=0;k<2;++k){const double s_=along_(),t_=over_();const int side=g->next[1]>=0&&s_>g->from+g->len+t_*g->bend[1]?1:g->next[0]>=0&&s_<g->from+t_*g->bend[0]?0:-1;if(side<0)break;
                        const Solid* other=&f.part[v.at.root].solid[size_t(g->next[side])];const Place::Paved* og=v.at.ground(other);if(!og)break;plate=other;g=og;spot=h.local+plate->u*g->phase;turned=true;}
                    double squeeze=1,shear=0;if(g->len>0&&(g->bend[0]!=0||g->bend[1]!=0)){const double s_=along_(),t_=over_(),lo=g->from+t_*g->bend[0],L=g->len+t_*(g->bend[1]-g->bend[0]),r_=(s_-lo)/L;squeeze=g->len/L;shear=-squeeze*(g->bend[0]+r_*(g->bend[1]-g->bend[0]));spot=spot+plate->u*(g->from+g->len*r_-s_);}
                    lane=settLane(paved,weather);v.at.layAs(lane);ground=v.at.squareOf(paved.seed);const P l{d.dot(h.ax[0]),d.dot(h.ax[1]),d.dot(h.ax[2])};const double s0=spot.dot(plate->u),t0=(spot-plate->c).dot(plate->w),m=plate->c.dot(plate->u)+g->phase;double s1=s0,t1=t0;
                    if(ground){gx=h.local.x;gz=h.local.z;worn=square::wear(*ground,gx,gz);if(plate==h.what&&h.ln.y>.9){square::sink(*ground,gx,gz,worn,l.x,l.z,l.y,fine);}}else
                    if((plate==h.what||turned)&&sett::sink(lane,s1,t1,l.dot(plate->u)*squeeze+l.dot(plate->w)*shear,l.dot(plate->w),l.dot(plate->v),fine,m-plate->h.x,m+plate->h.x))spot=spot+plate->u*(s1-s0)+plate->w*(t1-t0);
                }
                if(paved.step&&paved.cut>0&&plate==h.what&&h.ln.dot(h.what->v)<-.5)h.ln=flat=h.what->u*paved.front;
                if(!paved.stairs&&plate==h.what){const Solid& q=*h.what;const bool end=std::abs(h.ln.dot(q.v))<.5;if(!end&&v.at.beneath.count(int(&q-v.at.kit.lib.f.part[v.at.root].solid.data())))closed=.034;else if(end&&std::abs(h.ln.dot(q.u))>.5&&q.h.y-(h.local-q.c).dot(q.v)<.035){closed=.035;h.ln=flat=q.v;}}}
            thin=!onWay&&drape(h,px,veil);
            if(!thin&&!onWay)piece=pieceOf(h);
            if(means)piece.use.far=&means->onMetal;
            const auto skin=[&](P add,double wide){if(onWay&&soil.kind){double c=1;const P q=h.local+add;const Surface o=track::surface(q,(q-plate->c).dot(plate->w)+shift,h.ln.unit(),wide,weather,soil,&c);seenSoil+=c;++asked;return o;}return piece.isWood?wood::surface(piece.body,h.local+add,h.ln.unit(),wide,h.key,weather):piece.isMetal?metal::surface(piece.body,h.local+add,h.ln.unit(),wide,h.key,weather,piece.use):laid&&ground?square::surface(*plate,spot,gx+P(add).x,gz+P(add).z,h.ln.unit(),wide,h.key,weather,*ground,lane.earth):laid?sett::surface(*plate,spot+add,h.ln.unit(),wide,h.key,weather,lane):onWay?way::surface(*plate,spot+add,h.ln.unit(),wide,h.key,weather,paved):hullplate::takes(h.what,h.mat)?hullplate::surface(*h.what,h.local+add,h.ln.unit(),wide,homeOf(h),weather):wall::surface(h.mat,h.local+add,h.ln.unit(),wide,h.key,weather,cause);};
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
        Inside room;bool pane=false;
        if(air){s.colour={1,1,1};s.metal=1;s.rough=.03;s.normal=h.ln.unit();out.bare[i]=float(glass::through(h.n.unit().dot(d)));}      // the mirrored share is ours, the rest is what lies behind
        if(!own&&!air&&!plain()&&(h.mat==Pane||h.mat==Shopfront||h.mat==Workpane)){
            Found look=h;room=rooms().look(look,px,v.hour,v.sun);pane=room.glass;
            if(pane){const double f0_=glassMirror()?glassAhead(h.n.unit().dot(d)):.08;s.colour={f0_,f0_,f0_};s.metal=1;s.rough=.03;}      // two faces of clear glass mirror .08 straight on; no matt part
            else s=wall::surface(Dark,h.local,h.ln.unit(),px,h.key,weather,cause);      // bars and frames
        }
        const bool curtain_=!own&&h.hit&&civ::curtain::is(h.what);P through_{0,0,0};if(curtain_)s.normal=s.normal+civ::curtain::round(*h.what,h.local,h.ln.unit())-h.ln.unit();
        P n=own?form.normal:(h.ax[0]*s.normal.x+h.ax[1]*s.normal.y+h.ax[2]*s.normal.z).unit();if(n.dot(d)>0)n=flat;if(!own&&!onWay&&!air&&h.what){const P k_=v.at.bend(h.what,v.eye+d*t,flat);if(k_.x!=0||k_.z!=0){const P m_=(n+k_).unit();if(m_.dot(d)<0)n=m_;}}
        const P p=v.eye+d*t,from=p+flat*(.004+closed+1e-9*t);                      // the hit is 64 bit: no more lift with distance, or contact shadows vanish in binoculars
        if(curtain_){const P e_=v.at.behind.behind(v.at.lamps,p,flat,[&](int i){return v.at.shopList.burns(size_t(i),v.hour);},[&](P o,P to,double far){return !blocked(v,o,to,far);});through_=P{e_.x*s.colour.x,e_.y*s.colour.y,e_.z*s.colour.z}*(civ::curtain::THROUGH/.45);
            if(glassT>0)through_=through_*glass::through(glassN.dot(d));}
        const auto put=[&](float (&to)[3][most],P q){to[0][i]=float(q.x);to[1][i]=float(q.y);to[2][i]=float(q.z);};
        if(!own&&!pane)if(const double dust=v.at.shopList.dusty.empty()?0:.85*v.at.shopList.dustAt(p,n)){s.colour=s.colour*(1-dust)+P{.33,.31,.28}*dust;s.rough=s.rough+(.95-s.rough)*dust;s.metal=s.metal*(1-dust);}
        if(!own&&h.mat==Lamp&&((h.what&&h.what->kind==Cylinder)?true:!ShopFronts::on()?dark(v):dark(v)?v.at.shopList.burnsAt(p,v.hour):v.at.shopList.byDay(p,v.hour))){own=true;form.glow=(h.what&&civ::curtain::lampMark(*h.what)?P{h.what->s[0],h.what->s[1],h.what->s[2]}:v.at.tint(p,h.what?std::max({h.what->h.x,h.what->h.y,h.what->h.z}):0))*((h.what&&h.what->kind==Cylinder?double(peri::civ::lampvalue::tubeBrightness(float(peri::civ::lampvalue::workTube*(2*h.what->h.y/1.2)),float(h.what->h.x),float(2*h.what->h.y))):Place::shining)*M_PI/250);if(pointing()&&v.kept&&h.what&&(pointing()==3||v.at.pointStore->ready))form.glow=form.glow*bodyShare(std::max({h.what->h.x,h.what->h.y,h.what->h.z}),t,r.pixel[i]);s.colour={.6,.6,.6};s.metal=0;}      // the body that gives the light
        if(glassT>0){const int how_=glassMirror();const double k=how_==0?glass::through(glassN.dot(d)):how_==3?0.:1-glassBoth(glassN.dot(d));s.colour=s.colour*k;form.glow=form.glow*k;}
        put(out.flat,v.at.outside(flat));put(out.normal,v.at.outside(n));put(out.colour,s.colour);put(out.glow,own?form.glow:through_);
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
            for(int k=0;k<2;++k)if(room.sun[k].x+room.sun[k].y+room.sun[k].z>0){
                const P o=room.at[k]-h.local;put(out.sunIn[k],room.sun[k]*(clear*M_PI*disc(v,k,p+h.ax[0]*o.x+h.ax[1]*o.y+h.ax[2]*o.z+flat*.01,4)));
            }
        }
        {Span s_{spent.sun};
            out.main[i]=flat.dot(v.sun[0])>0?disc(v,0,from,v.rays):0.f;out.second[i]=flat.dot(v.sun[1])>0?disc(v,1,from,std::max(1,v.rays/2)):0.f;
            if(!own&&!plain()&&!thin&&!piece.isWood&&(!piece.isMetal||piece.use.as==metal::Ribbed))for(int k=0;k<2;++k)if(float& free=(k?out.second:out.main)[i];free>0){   // joints and ledges shade the wall they are part of
                const P s_=v.sun[k],in{s_.dot(h.ax[0]),s_.dot(h.ax[1]),s_.dot(h.ax[2])};
                free*=float(piece.isMetal?metal::lit(piece.body,h.local,h.ln.unit(),in,px,h.key,weather,piece.use):onWay&&(v.test&4||soil.kind)?1.:laid&&ground?square::lit(*ground,gx,gz,worn,in.x,in.z,in.y,px):laid?sett::lit(lane,spot.dot(plate->u),(spot-plate->c).dot(plate->w),in.dot(plate->u),in.dot(plate->w),in.dot(plate->v),px):onWay?way::lit(*plate,spot,h.ln.unit(),in,px,weather,paved):wall::lit(h.mat,h.local,h.ln.unit(),in,px,h.key,weather,cause));
            }
            Edge e=!own&&h.what?roundedAt(*h.what,h.local,h.ln.unit(),px,(soil.kind&&softWays())||v.at.runsOn(h.what,h.local,h.ln.unit())?0:radiusOf(h.mat,*h.what)):Edge{};
            if(e.share>0&&laid&&!paved.stairs&&flat.y>.7){P o_=h.ax[0]*e.normal.x+h.ax[1]*e.normal.y+h.ax[2]*e.normal.z-flat;o_=o_-flat*o_.dot(flat);if(const double l_=o_.size();l_>1e-6){Found w_;w_.t=.12;if(v.at.trace(p+o_*((.03+2*px)/l_)+flat*.08,flat*-1.,1e-3,w_)&&w_.t>.04)e=Edge{};}}
            out.share[i]=float(e.share);out.variance[i]=float(e.variance);
            if(e.share>0){
                const P g=e.normal+(s.normal-h.ln.unit());P m=(h.ax[0]*g.x+h.ax[1]*g.y+h.ax[2]*g.z).unit();if(m.dot(d)>-.001)m=(m-d*(m.dot(d)+.001)).unit();put(out.edge,v.at.outside(m));
                for(int k=0;k<2;++k)(k?out.edgeSecond:out.edgeMain)[i]=m.dot(v.sun[k])<=0?0.f:flat.dot(v.sun[k])>0?(k?out.second:out.main)[i]:disc(v,k,p+(flat+m)*.006,k?std::max(1,v.rays/2):v.rays);
            }}
        // Sun on the other face of a cloth comes through and is scattered: the underside of an awning glows.
        if(thin){const P other=p-flat*(veil.thick+.004);for(int k=0;k<2;++k)if(const double z=-flat.dot(v.sun[k]);z>0)put(out.sunIn[k],veil.r.through*(z*disc(v,k,other,k?std::max(1,v.rays/2):v.rays)));}
        {Span s_{spent.sky};
            const P side=(std::abs(flat.y)<.9?P{0,1,0}:P{1,0,0}).cross(flat).unit(),over=flat.cross(side);double j1,j2;turns(v,v.cellOf(d),j1,j2);
            Gathered sky_;sky_.seen=1;sky_.toward=flat*(2/3.);if(store&&!own&&!hall){later|=1u<<i;const double q[3]={p.x,p.y,p.z},m[3]={flat.x,flat.y,flat.z};for(int c=0;c<3;++c)at[c][i]=float(q[c]),up[c][i]=float(m[c]);away_[i]=float(t);}else if(v.open)sky_=own&&bodySmooth()?evenedBody(v,d,p,flat):evened(v,d,p,flat);
            out.mirror[i]=float(sky_.seen);
            // Smooth things show the real street, not only the sky. Duller ones keep the mean over the half space.
            if(s.rough<.3){
                P away=(d-n*(2*n.dot(d))).unit();if(away.dot(flat)<.01)away=(away+flat*(.01-away.dot(flat))).unit();P sky{0,0,0},suns[2]{{0,0,0},{0,0,0}};
                out.mirror[i]=look(v,j1,j2,from,away,v.reach,r.pixel[i],0,sky,suns)?1.f:0.f;put(out.mirrorAround,sky);for(int k=0;k<2;++k)put(out.mirrorLit[k],suns[k]);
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
                out.paneMirror[i]=look(v,j1,j2,at,(d-g*(2*g.dot(d))).unit(),v.reach,r.pixel[i],0,none,no,nullptr,nullptr,glassMirror()>0?glassSpread():1)?1.f:0.f;const bool walls_=glassMirror()>0;put(out.paneAround,walls_?none:P{0,0,0});for(int k=0;k<2;++k)put(out.paneLit[k],walls_?no[k]:P{0,0,0});       // a wall mirrored in this glass stays black for now
            }
            out.sky[i]=float(sky_.seen);
            {const double u=sky_.up[1],l=sky_.down[1],both=u+l>0?(sky_.up[0]+sky_.down[0])/(u+l):sky_.seen;      // no ray that way: the joint opening
                out.skySeen[i]=float(u>0?sky_.up[0]/u:both);out.landSeen[i]=float(l>0?sky_.down[0]/l:both);}
#ifdef CIV_HITS_TOWARD
            put(out.toward,v.at.outside(sky_.toward));
#endif
            if(thin){                                               // sky on the other face of a cloth
                const P other=p-flat*(veil.thick+.004);int free=0;for(int j=0;j<8;++j){const double b=.7854*j+.4+6.2831853*j2,r=std::sqrt((j+j1)/8),z=std::sqrt(1-r*r);free+=!blocked(v,other,flat*-z+side*(r*std::cos(b*3))+over*(r*std::sin(b*3)),40);}
                put(out.beyond,veil.r.through*(free/8.));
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
void shadow(const View& v,const Rays& r,int lanes,unsigned which,float a[],float b[]){
    float* to[2]={a,b};Span s{spent.land};
    for(int i=0;i<lanes;++i){
        a[i]=b[i]=1;if(!(which>>i&1)||!(r.far[i]>0)||r.far[i]>1e9f||v.reach<2*r.far[i]*r.pixel[i])continue;      // the whole city under two pixels
        const P p=v.eye+v.at.inside({r.d[0][i],r.d[1][i],r.d[2][i]})*double(r.far[i])+P{0,.02+2e-7*r.far[i]+.5*r.far[i]*r.pixel[i],0};
        for(int k=0;k<2;++k)if(v.sun[k].y>-.05)to[k][i]=disc(v,k,p,k?std::max(1,v.rays/2):v.rays);
        if(!v.at.kinds.empty()&&(a[i]<1||b[i]<1)){                  // land just under an unpaved way shows through its edge: it is as bright as the way above it
            Found g;g.t=1.2;if(v.at.trace(p+P{0,1.2,0},{0,-1,0},1e-3,g)&&g.what)if(const Place::Paved* w=v.at.ground(g.what);w&&w->kind){
                const P q=p+P{0,1.2-g.t+.006,0};for(int k=0;k<2;++k)if(v.sun[k].y>-.05)to[k][i]=disc(v,k,q,k?std::max(1,v.rays/2):v.rays);}
        }
    }
}
bool touch(const double a[3],const double b[3],double far,double& t,double normal[3],bool& holds){
    const Place& p=place();const P d=p.inside(P{b[0],b[1],b[2]});Found h;h.t=far;
    if(!p.trace(p.inside(P{a[0],a[1],a[2]}-p.origin),d,1e-3,h))return false;
    P n=h.n;if(n.dot(d)>0)n=n*-1.;const P w=p.outside(n);t=h.t;normal[0]=w.x;normal[1]=w.y;normal[2]=w.z;holds=false;
    for(int m:{Lime,Sand,Rock,Ashlar,Granite,Ochre,Rose,Pale,Sage,Brick,Concrete,White,Plaster,Earth,Clay,Bone,Tuff,Cast,Sinter,Timber})holds|=h.mat==m;
    static const bool every=number("PERI_CIV_HOLDALL",0)!=0;if(every)for(int m:{Quarry,WallLow,WallUp,LavaStone,AshBrick,Slag,YoungLava,CastBasalt,PaleSinter,Envelope})holds|=h.mat==m;      // PERI_CIV_HOLDALL=1: every wall of stone or brick, not only the older ones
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
#include "civ-points-draw.hpp"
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
#include "civ-lampone.hpp"
void lampShade(const View& v,const Probe& all_,float radius,int count,const float live[],int lamp,float hidden[]){
    Probe cut_;const Probe* use_=&all_;      // the ray ends outside the hood (put-hoodend.py); only where it really goes to this lamp
    if(lamp>=0&&size_t(lamp)<v.forms->light.size()){const LampSpot& l=v.forms->light[size_t(lamp)];if(const double out=hoodOut(l);out>0){cut_=all_;use_=&cut_;const double near_=l.size+.15;
        for(int i=0;i<count;++i)if(cut_.far[i]>.002f){const double x=all_.o[0][i]+all_.d[0][i]*double(all_.far[i])-l.at[0],y=all_.o[1][i]+all_.d[1][i]*double(all_.far[i])-l.at[1],z=all_.o[2][i]+all_.d[2][i]*double(all_.far[i])-l.at[2];if(x*x+y*y+z*z<near_*near_)cut_.far[i]=float(std::max(0.,all_.far[i]-out));}}}
    const Probe& q=*use_;
    // live below 0: only people, vehicles and other placed forms, -.75 and above one ray, down to -1 the disc as in shaded(). -2: only the fixed things, one ray. -9: "do you know this?", answered with .625.
    if(count>0&&live[0]<-8.f){hidden[0]=.625f;return;}
    {bool crowd=false;for(int i=0;i<count;++i)crowd|=live[i]<0;if(crowd){
        const auto meets=[&](P o,P d,double far){return v.forms->walk(o,d,1e-3,far,[&](const Posed& e){const P a=e.into(o-e.at),b=e.into(d);return e.near(a,b,1e-3,far)&&e.form->blocks(a,b,1e-3,far,0);});};
        for(int i=0;i<count;++i){hidden[i]=0;if(!(live[i]<0)||!(q.far[i]>.002f)||(live[i]>-1.5f&&v.forms->empty()))continue;const P o{q.o[0][i],q.o[1][i],q.o[2][i]},d{q.d[0][i],q.d[1][i],q.d[2][i]};const double far=q.far[i];if(live[i]<-1.5f){Found h;h.t=far;hidden[i]=v.at.trace(o,d,1e-3,h,true);continue;}if(live[i]>=-.75f){hidden[i]=meets(o,d,far);continue;}
            const P a=(std::abs(d.y)<.9?P{0,1,0}:P{1,0,0}).cross(d).unit(),b=d.cross(a);const auto aim=[&](double r,double turn){return d*far+a*(r*std::cos(turn))+b*(r*std::sin(turn));};const auto shut=[&](double r,double turn){const P to=aim(r,turn);const double l=to.size();return meets(o,to*(1/l),l);};
            {lampray::Rays8 w;lampray::V8 l8;for(int j=0;j<8;++j){const P to=j<6?aim(radius*.95,1.0471976*j+.3):aim(0,0);const double l=to.size();w.x[j]=to.x/l;w.y[j]=to.y/l;w.z[j]=to.z/l;l8[j]=l;}int seen[96];unsigned char asks[96];if(lampray::crowd8(*v.forms,o,w,l8,127,seen,asks,96)==0)continue;}
            int n=0;for(int j=0;j<6;++j)n+=shut(radius*.95,1.0471976*j+.3);const bool middle=shut(0,0);if((n==0&&!middle)||(n==6&&middle)){hidden[i]=middle;continue;}
            n=0;for(int j=0;j<32;++j)n+=shut(radius*std::sqrt((j+.5)/32),2.399963*j);hidden[i]=n/32.f;}
        return;}}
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
    static const bool together=lampray::formOn();LAMPCOUNT(calls,1);
    const auto formShut=[&](const Posed& e,const lampray::Rays8& o8,const lampray::Rays8& d8,const lampray::V8& far8,unsigned want){       // e.form->solids() is there
        lampray::Rays8 a8,b8;for(int j=0;j<8;++j){const P a=e.into(P{o8.x[j],o8.y[j],o8.z[j]}-e.at),b=e.into(P{d8.x[j],d8.y[j],d8.z[j]});a8.x[j]=a.x;a8.y[j]=a.y;a8.z[j]=a.z;b8.x[j]=b.x;b8.y[j]=b.y;b8.z[j]=b.z;}
        unsigned shut=lampray::Wide::get().tree(*e.form->solids(),a8,b8,far8,want);LAMPCOUNT(trees,1);
        for(int j=0;j<8;++j)if((want&~shut)>>j&1)if(e.form->others({a8.x[j],a8.y[j],a8.z[j]},{b8.x[j],b8.y[j],b8.z[j]},1e-3,far8[j]))shut|=1u<<j;return shut;};
    const auto remembered=[&](const lampray::Rays8& o8,const lampray::Rays8& d8,const lampray::V8& far8,unsigned want){
        if(note.form<0||size_t(note.form)>=v.forms->all.size())return 0u;const Posed& e=v.forms->all[size_t(note.form)];if(!e.form->solids())return 0u;const unsigned s=formShut(e,o8,d8,far8,want);LAMPCOUNT(noted,__builtin_popcount(s));return s;};
    // All moving forms and the rock, for the rays `want`.
    const auto crowdShut=[&](const lampray::Rays8& o8,const lampray::Rays8& d8,const lampray::V8& far8,unsigned want,int first){
        unsigned shut=0;if(v.forms->empty()&&v.at.hollows.empty())return shut;const auto ray=[&](int j,P& o,P& d){o={o8.x[j],o8.y[j],o8.z[j]};d={d8.x[j],d8.y[j],d8.z[j]};};P o,d;
        const int near=lampray::crowd8(*v.forms,o8,d8,far8,want,seen,asks,crowdMost);LAMPCOUNT(boxes,near);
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
            for(int j=0;j<8;++j){const int i=g+(j<most_?j:0);o8.x[j]=q.o[0][i];o8.y[j]=q.o[1][i];o8.z[j]=q.o[2][i];d8.x[j]=q.d[0][i];d8.y[j]=q.d[1][i];d8.z[j]=q.d[2][i];far8[j]=q.far[i];if(j<most_&&live[i]>0&&q.far[i]>.002f&&!(live[i]>.75f))want|=1u<<j;}
            if(!want)continue;bool deeper=false;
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
        if(one){cone.rays=1;way[0]=d;cone.far[0]=far;}      // as blocked(): the direction as it came
        else{a=(std::abs(d.y)<.9?P{0,1,0}:P{1,0,0}).cross(d).unit();b=d.cross(a);cone.rays=7;cone.list=true;way[0]=aim(0,1,0,cone.far[0]);for(int j=0;j<6;++j)way[j+1]=aim(radius*.95,turn.c[j],turn.s[j],cone.far[j+1]);}
        if(wide>0&&!one){
            const auto& W=lampray::Wide::get();lampray::Rays8 rays;lampray::V8 far8;for(int j=0;j<8;++j){const int k=j<7?j:0;rays.x[j]=way[k].x;rays.y[j]=way[k].y;rays.z[j]=way[k].z;far8[j]=cone.far[k];}
            unsigned shut=0;bool known=false,over=false,deeper=false;int count_=0;W.disc(f,v.at.root,o,rays,far8,radius*1.001+1e-6,note.body,cone.found,count_,shut,known,over,deeper);if(known&&test)++lampTest.hint;
            if(deeper){hidden[i]=-1;continue;}
            const auto all8=[&](P e){lampray::Rays8 to;for(int j=0;j<8;++j)to.x[j]=e.x,to.y[j]=e.y,to.z[j]=e.z;return to;};LAMPCOUNT(discs,1);
            // One walk for the point: every form in the cone round all its rays and, of forms made of solids, every solid in that cone. All rays then ask this list. The cone holds every ray, so nothing can be missed.
            if(one::on()){hidden[i]=[&]()->float{
                static thread_local std::vector<const Solid*> solid;static thread_local std::vector<one::Near> near;bool have=false;
                const auto collect=[&]{one::gather(*v.forms,o,way[0],cone.far[0],radius*1.001+1e-6,near,solid);have=true;};
                const auto ask=[&](unsigned want,int first)->unsigned{
                    unsigned s=0;
                    for(const one::Near& g:near)if(g.solids&&g.to>g.from){
                        if(!(want&~s))return s;
                        const Posed& e=v.forms->all[size_t(g.form)];const lampray::V8 c8=lampray::same8(e.c),s8=lampray::same8(e.s);lampray::Rays8 to;to.x=rays.x*c8-rays.z*s8;to.y=rays.y;to.z=rays.x*s8+rays.z*c8;
                        const unsigned hit=W.some(solid.data()+g.from,g.to-g.from,g.o,to,far8,want&~s);s|=hit;if(hit)note.form=g.form;}
                    for(int n=0;n<8;++n){
                        const int j=(n+first)%8;if(!((want&~s)>>j&1))continue;const P d{rays.x[j],rays.y[j],rays.z[j]};bool in=rock(o,d,far8[j]);
                        for(size_t k=0;k<near.size()&&!in;++k){const one::Near& g=near[k];if(!g.rest)continue;const Posed& e=v.forms->all[size_t(g.form)];const P b=e.into(d);if(e.near(g.o,b,1e-3,far8[j]))in=g.solids?e.form->othersOf(g.rest,g.o,b,1e-3,far8[j]):e.form->blocks(g.o,b,1e-3,far8[j],0);}
                        if(in)s|=1u<<j;}
                    return s;};
                if(127&~shut)shut|=remembered(all8(o),rays,far8,127&~shut);
                if(127&~shut){collect();shut|=ask(127&~shut,1);}
                if(shut==0||shut==127)return float(shut&1);
                if(!have)collect();
                int n=0;for(int g=0;g<32;g+=8){
                    P to[8];double l[8];for(int j=0;j<8;++j){to[j]=aim(radius*turn.R[g+j],turn.C[g+j],turn.S[g+j],l[j]);rays.x[j]=to[j].x;rays.y[j]=to[j].y;rays.z[j]=to[j].z;far8[j]=l[j];}
                    if(over){for(int j=0;j<8;++j)n+=blocked(v,o,to[j],l[j]);continue;}
                    const unsigned s=W.edge(cone.found,count_,o,rays,far8);n+=__builtin_popcount(s|(s==255?0u:ask(255&~s,0)));}
                return n/32.f;}();continue;}
            
            if(together){if(127&~shut)shut|=crowdShut(all8(o),rays,far8,127&~shut,1);}
            else{near_=wide>2?lampray::crowd8(*v.forms,o,rays,far8,127&~shut,seen,asks,crowdMost):-1;for(int n=1;n<=7;++n){const int j=n%7;if(!(shut>>j&1)&&rest(j,o,way[j],cone.far[j]))shut|=1u<<j;}}
            if(shut==0||shut==127){hidden[i]=float(shut&1);continue;}
            int n=0;for(int g=0;g<32;g+=8){P to[8];double l[8];for(int j=0;j<8;++j){to[j]=aim(radius*turn.R[g+j],turn.C[g+j],turn.S[g+j],l[j]);rays.x[j]=to[j].x;rays.y[j]=to[j].y;rays.z[j]=to[j].z;far8[j]=l[j];}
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
