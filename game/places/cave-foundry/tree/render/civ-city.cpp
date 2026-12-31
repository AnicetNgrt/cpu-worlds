#include <utility>
#include <type_traits>
#include <algorithm>
#include <cstring>
#include <array>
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
#include "rooms.hpp"
#include "cloth.hpp"
#include "wood.hpp"
#include "civ/worlds/engine/metal.hpp"                              // full path: the renderer has a metal.hpp of its own
#include <unordered_map>
#include "civ-daysky.hpp"
#include "civ-widetree.hpp"
#include "civ-form.hpp"
#include "civ-lampray.hpp"
#include "civ-sunlist.hpp"                                         // shadowkeep: PERI_CIV_SUNLIST=1
#include "civ-closed.hpp"                                          // shadowkeep: PERI_CIV_CLOSED=1, 2, 3
#include "civ-ahead.hpp"
#include "civ-means-file.hpp"
#include "civ-turn.hpp"
#include "civ-airtable.hpp"                                       // plants agent: stored values in the air of a town
#include "civ-lakelight.hpp"                                      // rock: light of glowing ground, PERI_ROCK_GLOW
#include "civ-skybake.hpp"                                        // civ/light/sky-1, frozen: the open sky and the light off walls, stored once per picture
#if __has_include("civ-forms.hpp")
#if __has_include("civ/clusters/great.hpp")
#include "civ/clusters/great.hpp"                                 // a20b87f1235b2f508: the great works as copies of the kit
#define CIV_GREAT
#endif
#include "civ-forms.hpp"                                          // static Make maker(const std::string&): the forms known by name
#else
#include <string>
namespace civcity{static Make maker(const std::string&){return nullptr;}}
#endif
#if __has_include("civ/structure/pieces.hpp")
#include "civ/structure/pieces.hpp"                               // a2c83e464e2b0024c: std::vector<civ::Copy> civ::pieces(HouseKit&,const std::string& name,P at,double spin,double size,unsigned seed)
#define CIV_PIECES
#endif
#include "civ-hollow.hpp"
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
inline namespace v9 {
using namespace civ;
static int number(const char* name,int usual){const char* p=std::getenv(name);return p?std::atoi(p):usual;}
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
    std::vector<float> burning;std::vector<Posed> all;std::vector<Node> node;std::vector<LampSpot> light;std::vector<int> airy;      // light: every lamp that is on in this picture; airy: forms that glow in the air
    void add(Posed q){all.push_back(std::move(q));}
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
    void close(){if(all.empty())return;split(0,int(all.size()));if(wide::on()){eight.clear();for(size_t i=0;i<all.size();++i){const Box3 b=around(all[i]);eight.add(int(i),b.lo,b.hi);}eight.close();}}
    bool empty()const{return all.empty();}
    std::shared_ptr<const Crowd> firm;                                 // of these forms only the ones that never move (ground); what is stored for later pictures is made with them alone
    static bool moves(const Posed& q){P a,n;return !q.form->ground((q.form->lo.x+q.form->hi.x)*.5,(q.form->lo.z+q.form->hi.z)*.5,a,n);}
    void settle(){auto f=std::make_shared<Crowd>();for(const Posed& q:all)if(!moves(q))f->add(q);f->close();firm=std::move(f);lively.reset(new Crowd);for(const Posed& q:all)if(moves(q))lively->add(q);if(!lively->all.empty())lively->split(0,int(lively->all.size()));}
    std::unique_ptr<Crowd> lively;
    // Metres from a point to the box of the nearest form that moves; no farther than `most`.
    double gap(P p,double most)const{
        if(!lively||lively->node.empty())return most;const auto off=[&](P lo,P hi){const double x=std::max({lo.x-p.x,0.,p.x-hi.x}),y=std::max({lo.y-p.y,0.,p.y-hi.y}),z=std::max({lo.z-p.z,0.,p.z-hi.z});return x*x+y*y+z*z;};
        double best=most*most;int st[64],n=0;st[n++]=0;while(n){const Node& c=lively->node[size_t(st[--n])];if(off(c.lo,c.hi)>=best)continue;if(c.b>=0){st[n++]=c.a;st[n++]=c.b;continue;}for(int i=c.a;i<c.a-c.b;++i){const Box3 q=around(lively->all[size_t(i)]);best=std::min(best,off(q.lo,q.hi));}}
        return std::sqrt(best);}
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
// PERI_CIV_LAMPCAGE=1: a small lamp (under 20 cm) stands in a drum of its own, 1.95 times its size wide and 1.41 times up and down: its cage. Ribs thinner than the flame behind them never throw a shadow one could see; they only take
// a share of the light, and the lamp's body says how much gets through (s[3], see lampsOf). The cap above and the plate below lie outside the drum and shade as ever. Asked ray by ray, every point near such a lamp counted as the edge of a shadow: 39 rays instead of 7.
static bool caged(float radius){static const bool on=number("PERI_CIV_LAMPCAGE",0)>0;return on&&radius<.2f;}
static double cageOf(P way,float radius){return caged(radius)?std::min(1.95*radius/std::max(1e-6,std::hypot(way.x,way.z)),1.41*radius/std::max(1e-6,std::abs(way.y))):0;}      // from the lamp's middle to the skin of the drum
struct Place {
    std::vector<Wish> wishes;Hollows hollows;                      // hollows: halls carved into the land's rock, see civ-hollow.hpp
    int boxFrom=0,boxTo=0;                                        // PERI_CIV_BOXES=2: these solids of the town's own part are stand-ins, drawn pink
    bool standIn(const Solid* s)const{const auto& all=kit.lib.f.part[root].solid;return boxTo>boxFrom&&s&&s>=all.data()+boxFrom&&s<all.data()+boxTo;}
    // EVERY ray that asks for something of ours goes through here: bodies of the kit, and the rock round our halls.
    bool trace(P o,P d,double from,Found& h,bool any=false,bool root_=false)const{      /*root*/
        const bool hit=kit.lib.f.trace(root,o,d,from,h,any,1,nullptr,root_);if(hollows.empty()||(hit&&any))return hit;
        Found g;g.t=h.t;if(!hollows.rock(o,d,from,g))return hit;h=g;return true;
    }
    std::unordered_map<int,char> beneath;                               // of these: the longer ones 3 cm lower, seen only in the wedge at a bend
    struct Paved {way::Ground g;double phase=0;int as=-1;};              // phase: makes `along` count from the start of the way, whatever the picture's middle; as: a wedge between two pieces wears the pattern of this one
    std::unordered_map<int,Paved> grounds;                        // paving: solid of the town's own part -> its way
    std::unordered_map<long long,std::vector<int>> cutsAt;              // cuts by cells of 16 m
    static long long cell(double x,double z){return (long long)std::floor(x/16)*1000003+(long long)std::floor(z/16);}
    const Paved* ground(const Solid* s)const{
        const auto& all=kit.lib.f.part[root].solid;if(all.empty()||s<all.data()||s>=all.data()+all.size())return nullptr;const auto g=grounds.find(int(s-all.data()));return g==grounds.end()?nullptr:&g->second;
    }
    struct Foot {double x,z,ax,az,hx,hz,level[4];};                    // a house's rectangle and the ground at its corners: front left, front right, back left, back right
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
    struct Block {double x,z,low[2],high[2],ax,az,hx,hz;int mat;};      // STAND-IN for a great work of the plan until its real form exists
    DaySky daySky;std::vector<char> steady;std::unordered_map<long long,std::vector<int>> lampAt;      // steady: by number of the lamp, burns always; lampAt: lamps by cells of 1 m
    // Shop windows and open doors light the street with what is seen in them: the same room, the same hours. Only with PERI_CIV_DAYLAMPS.
    struct Shop {P at,out;double area,wide;const Solid* what;std::shared_ptr<Solid> own;Found seen;};std::vector<Shop> shops;
    void shopsReady(){std::vector<Shop> good;for(Shop& q:shops){const P a=q.out.cross({0,1,0}).unit();bool got=false;for(int i=0;i<6&&!got;++i){const P o=q.at+a*(q.wide*(-.8+.32*i))+P{0,-.13+.05*i,0}+q.out*.3;Found h;h.t=.6;if(!kit.lib.f.trace(root,o,q.out*-1.,1e-3,h)||h.what!=q.what)continue;q.own=std::make_shared<Solid>(*q.what);q.seen=h;q.seen.what=q.own.get();got=true;}if(got)good.push_back(q);}
        if(std::getenv("PERI_CIV_SHOPSAY"))for(const Shop& q:good)std::fprintf(stderr,"SHOP %.2f %.2f %.2f out %.2f %.2f %.2f half %.2f kind %.0f use %.0f\n",q.at.x,q.at.y,q.at.z,q.out.x,q.out.y,q.out.z,q.wide,q.own->s[7],q.own->s[4]);
        std::fprintf(stderr,"PERI_CIV: %zu of %zu shop windows and open doors light the street\n",good.size(),shops.size());shops=std::move(good);}
    static long long small(double x,double y,double z){return ((long long)std::floor(x)*73856093LL)^((long long)std::floor(y)*19349663LL)^((long long)std::floor(z)*83492791LL);}
    int lampOf(P p)const{int best=-1;double least=1.;for(int a=-1;a<2;++a)for(int b=-1;b<2;++b)for(int c=-1;c<2;++c){const auto f=lampAt.find(small(p.x+a,p.y+b,p.z+c));if(f!=lampAt.end())for(int i:f->second){const LampSpot& l=lamps[size_t(i)];const double e=std::hypot(l.at[0]-p.x,l.at[1]-p.y,l.at[2]-p.z);if(e<least){least=e;best=i;}}}return best;}
    void dayReady(){
        if(!DaySky::wanted())return;const auto start=std::chrono::steady_clock::now();const double lo[3]={box.lo.x,box.lo.y,box.lo.z},hi[3]={box.hi.x,box.hi.y,box.hi.z};
        daySky.make(lo,hi,[&](const double* o,const double* d,double from,double far,double& at,double& up){Found h;h.t=far;if(!kit.lib.f.trace(root,{o[0],o[1],o[2]},{d[0],d[1],d[2]},from,h))return false;at=h.t;up=std::abs(h.n.y);return true;});
        for(size_t i=0;i<lamps.size();++i)lampAt[small(lamps[i].at[0],lamps[i].at[1],lamps[i].at[2])].push_back(int(i));
        shopsReady();
        std::fprintf(stderr,"PERI_CIV: sky over the ground: %zu floors in %d x %d cells of %.1f m, %.1f MB, made in %.2f s\n",daySky.all.size(),daySky.nx,daySky.nz,daySky.step,(daySky.all.size()*sizeof(DaySky::Floor)+daySky.first.size()*4)/1e6,std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count());
    }
    std::vector<More> more;std::vector<LampSpot> lamps,within;                  // within: those marked s[7]>0, deep in the rock where it is never day; they burn always, no stronger than others.
    // from PERI_CIV_EXTRA: `lot` per house in the order of place.txt, `lamp` per street lamp
    static constexpr double shining=2500;                               // cd/m2 of a lamp's body, a70b2d80e634ea75e allows 100 to 3000; its light follows from its size
    // Colour and strength of a lamp by kind (large hoods in the street are alike, small ones at houses differ) and age (old ones up to a quarter weaker and redder).
    // Smooth in the planet's own coordinates: the same lamp has the same colour in every picture, wherever that picture's middle lies.
    P tint(P local,double size,double flame=0)const{      // flame 1: oil or gas, warm yellow; 2: the mouth of a furnace. s[5] of the body says it
        const P q=origin+outside(local);const auto wave=[&](double a,double b,double c,double long_){return .5+.5*std::sin((q.x*a+q.y*b+q.z*c)/long_);};
        const double kind=.5*wave(.61,.33,.72,1.9)+.5*wave(-.42,.81,.41,3.1),age=wave(.27,-.55,.79,2.3);const P a=flame>1.5?P{1,.36,.07}:flame>0?P{1,.60,.20}:size>.13?P{1,.69,.39}:P{1,.60,.29},b=flame>1.5?P{1,.42,.09}:flame>0?P{1,.67,.26}:size>.13?P{1,.75,.46}:P{1,.82,.64};
        P c=a+(b-a)*kind;c={c.x,c.y*(1-.06*age),c.z*(1-.14*age)};return c*((1-.25*age)/(.2126*c.x+.7152*c.y+.0722*c.z));
    }
    void lampsOf(int which,P at,P u,P v,P w,int deep=0){                 // every glowing body of the kit, wherever it hangs
        const Part& q=kit.lib.f.part[size_t(which)];
        if(DaySky::lampsBelow()>0)for(const Solid& s:q.solid)if((s.mat==Workpane||s.mat==Shopfront)&&s.s[3]>0&&(int(s.s[4])-1==Rooms::Craft||int(s.s[4])-1==Rooms::Tea||int(s.s[4])-1>=Rooms::Uses)&&s.h.z<s.h.x){
            const auto turn=[&](P e){return u*e.x+v*e.y+w*e.z;};const double k=std::cbrt(u.size()*v.size()*w.size());shops.push_back({at+turn(s.c),turn(s.w).unit()*-1.,4*s.h.x*s.h.y*k*k,s.h.x*k,&s,nullptr,{}});}
        for(const Solid& s:q.solid)if(s.mat==Lamp){
            const double k=std::cbrt(u.size()*v.size()*w.size()),a=s.h.x*k,b=s.h.y*k,c=s.h.z*k;
            const double area=s.kind==Oval?4*M_PI*std::pow((std::pow(a*b,1.6)+std::pow(a*c,1.6)+std::pow(b*c,1.6))/3,1/1.6):8*(a*b+a*c+b*c);
            const P p=at+u*s.c.x+v*s.c.y+w*s.c.z,power=tint(p,std::max({s.h.x,s.h.y,s.h.z}),s.s[5])*(M_PI*shining*area/(4*M_PI)/250*(s.s[5]==1&&s.s[3]>0&&caged(float(std::max({a,b,c})))?double(s.s[3]):s.s[5]==2?8.:1.));      // s[3]: the share of its light that its cage lets through
            lamps.push_back({{float(p.x),float(p.y),float(p.z)},{float(power.x),float(power.y),float(power.z)},float(std::max({a,b,c}))});if(s.s[6]>0)lamps.back().reach=float(s.s[6]*k);steady.push_back(s.s[7]>0);      // s[6]: a small lantern lights no farther than this
            if(s.s[7]>0)within.push_back(lamps.back());
            // Under a hood (Houses2::hood: body .85 r, r, .85 r; opening 2 r wide, .35 r below the middle) the metal inside sends light down too.
            // It catches .59 of the body's light; dark bronze returns about .12 of that, a quarter meets the body again: .2 of the body's own strength straight down. White enamel would give over 1.
            if(s.kind==Oval&&s.h.x==s.h.z&&std::abs(s.h.x-.85*s.h.y)<1e-6){
                const P down=v.unit()*-1.,o=p+down*(.35*b);LampSpot l{{float(o.x),float(o.y),float(o.z)},{float(power.x*.2),float(power.y*.2),float(power.z*.2)},float(1.9*b)};
                l.aim[0]=float(down.x);l.aim[1]=float(down.y);l.aim[2]=float(down.z);l.edge=0;l.full=1;l.reach=12;lamps.push_back(l);steady.push_back(s.s[7]>0);if(s.s[7]>0)within.push_back(l);
            }
        }
        if(deep<12)for(const Copy& c:q.copy){const auto turn=[&](P e){return u*e.x+v*e.y+w*e.z;};lampsOf(c.part,at+turn(c.at),turn(c.u*c.sx),turn(c.v*c.sy),turn(c.w*c.sz),deep+1);}
    }
    // A street lamp: post or wall bracket, arm, hood, and the glowing body under it.
    static void streetLamp(Build& b,P foot,P to,double high,bool post){
        const P top=foot+P{0,high,0},tip=top+to*.6;if(post){b.rod(foot-P{0,.3,0},top,.045,Dark);b.rod(foot-P{0,.1,0},foot+P{0,.35,0},.08,Dark);}
        b.rod(top-(post?P{0,.02,0}:to*.05),tip,.025,Dark);b.rod(top-P{0,.45,0}+(post?P{0,0,0}:to*.0),top+to*.35,.015,Dark);b.rod(tip,tip-P{0,.12,0},.015,Dark);Houses2::hood(b,tip-P{0,.38,0},.14);
    }
    HouseKit kit{1};int root=-1;closed::Town shut;int baseOf=-1;P origin,east,up,north;double zero=0;struct {int number=-1,slab=-1;P end,along;double run=0;} before;std::vector<Floor> floors;std::vector<Cut> cuts,homes;Box3 box;
    P inside(P q)const{return {q.dot(east),q.dot(up),q.dot(north)};}
    P outside(P q)const{return east*q.x+up*q.y+north*q.z;}
    void way(Build& b,P a,P e,double wide,int code){
        const bool stairs=code&1;way::Ground g;g.half=wide/2;g.right=way::Side(code>>1&3);g.left=way::Side(code>>3&3);g.seed=unsigned(code>>5);g.stairs=stairs;   // the plan's left is +w here
        const P d=e-a;const double l=std::hypot(d.x,d.z);if(l<.3)return;const P u{d.x/l,0,d.z/l},w{-u.z,0,u.x};
        const bool on=before.number==code>>5&&(before.end-a).size()<.02;const double run=on?before.run:0;
        // At a bend a wedge stays open on the outer side: from the middle of the way to both outer corners. Both edges are level and meet here, so a level triangle closes it exactly.
        if(!stairs&&on&&before.slab>=0){
            const P turn=u-before.along;const double k=turn.size();if(k>5e-4){
                const P out=turn*(-1/k);const double deep=wide/2*std::sqrt(1-k*k/4)+.001,half=wide/2*k/2+.0008;
                Solid q;q.kind=Loft;q.mat=Slab;q.c={a.x+out.x*deep/2,a.y-.025,a.z+out.z*deep/2};q.v=out;q.w={0,1,0};q.u=q.v.cross(q.w);q.h={half,deep/2,.025};const double form[8]={.5,1,.5,0,0,0,0,0};std::copy(form,form+8,q.s);
                grounds.emplace(int(b.all.size()),Paved{g,0,before.slab});b.all.push_back(q);
            }
        }
        before.number=code>>5;before.end=e;before.along=u;before.run=run+l;before.slab=-1;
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
            for(int k:{-1,1})if((k<0?g.left:g.right)==way::Open)slab((a+e)*.5+w*(k*(wide/2-.12))-upright*.02,{s/2,.07,.12},f,upright,Granite);
        }
        floors.push_back({(a.x+e.x)/2,(a.z+e.z)/2,u.x,u.z,l/2,wide/2,std::min(a.y,e.y)-1.2,std::max(a.y,e.y)});
    }
    // One house of the kit, moved to its place in the picture. With PERI_CIV_PRINTS=FILE: number and fingerprint of every house, to compare two pictures.
    std::vector<Copy> build(const Lot& l,const More* m){
#ifdef CIV_KIT_PLAN
        if(!m||!m->planned)stop("house "+std::to_string(l.seed)+" has no `plan` line: make the place file again");
        Lot q=l;q.plan=true;q.at=m->at;q.low=m->low;q.spin=m->spin;for(int i=0;i<4;++i)q.ground[i]=m->own[i];std::vector<Copy> r=kit.at(q,l.at,l.spin,&baseOf);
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
    double cut(double x,double z,double* over=nullptr)const{
        double low=1e9;const auto near=cutsAt.find(cell(x,z));if(near==cutsAt.end())return low;for(int i:near->second){const Cut& c=cuts[i];const double p=x-c.x,q=z-c.z,a=p*c.ax+q*c.az;if(std::abs(a)<=c.hx&&std::abs(q*c.ax-p*c.az)<=c.hz){low=std::min(low,c.y+c.tilt*a);if(over)*over=std::max(*over,c.y+c.tilt*a+c.over);}}return low;
    }
    Place(){
        const auto start=std::chrono::steady_clock::now();
        const char* name=std::getenv("PERI_CIV_PLACE");if(!name)stop("PERI_CIV_PLACE is not set");std::FILE* f=std::fopen(name,"r");if(!f)stop(std::string("cannot open ")+name);
        char what[32];Build all;int houses=0;
        struct Post {P at,to;double high;bool post;};std::vector<Post> posts;std::vector<End> ends;std::vector<Block> blocks;struct Grand {std::string name;P at;double spin;};std::vector<Grand> grand;
        if(const char* extra=std::getenv("PERI_CIV_EXTRA")){
            std::FILE* g=std::fopen(extra,"r");if(!g)stop(std::string("cannot open ")+extra);
            while(std::fscanf(g,"%31s",what)==1){
                double v[12];const std::string k=what;const auto read=[&](int n){for(int i=0;i<n;++i)if(std::fscanf(g,"%lf",v+i)!=1)stop("bad line "+k+" in "+extra);};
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
                if(k=="great"){char who[32];if(std::fscanf(g,"%31s%lf%lf%lf%lf",who,v,v+1,v+2,v+3)!=5)stop("bad line great in "+std::string(extra));grand.push_back({who,{v[0],v[1],v[2]},v[3]});continue;}      // name, x, underside, z north, spin
                const int n=k=="lot"?6:k=="lamp"?7:k=="plan"?9:k=="block"?11:0;if(!n)stop("unknown word "+k+" in "+extra);for(int i=0;i<n;++i)if(std::fscanf(g,"%lf",v+i)!=1)stop("bad line "+k+" in "+extra);
                if(k=="lot"){More m;m.use=int(v[0]);for(int i=0;i<4;++i)m.ground[i]=v[1+i];m.free=v[5];more.push_back(m);}
                else if(k=="plan"){if(more.empty())stop("plan without lot in "+std::string(extra));More& m=more.back();m.planned=true;m.at={v[0],v[1],v[2]};m.low=v[3];for(int i=0;i<4;++i)m.own[i]=v[4+i];m.spin=v[8];}
                else if(k=="block")blocks.push_back({v[0],v[1],{v[2],v[3]},{v[4],v[5]},v[6],v[7],v[8],v[9],int(v[10])});
                else posts.push_back({{v[0],v[1],v[2]},P{v[3],0,v[4]}.unit(),v[5],v[6]>.5});
            }
            std::fclose(g);
        }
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
        std::vector<std::pair<Make,unsigned>> people;
        while(std::fscanf(f,"%31s",what)==1){
            const std::string k=what;double v[12];const auto read=[&](int n){for(int i=0;i<n;++i)if(std::fscanf(f,"%lf",v+i)!=1)stop("bad line "+k+" in "+name);};
            if(k=="origin"){read(4);origin={v[0],v[1],v[2]};zero=v[3];}
            else if(k=="axes"){read(9);east={v[0],v[1],v[2]};up={v[3],v[4],v[5]};north={v[6],v[7],v[8]};}
            else if(k=="house"){                                     // x, street level, z north, spin, width, depth, low, high, epoch, frame, street, seed
                read(12);Lot l;l.at={v[0],v[1],v[2]};l.spin=v[3];l.wide=v[4];l.deep=v[5];l.low=v[6];l.high=v[7];l.epoch=int(v[8]);l.frame=int(v[9]);l.street=int(v[10]);l.seed=unsigned(v[11]);
                if(!more.empty()){if(size_t(houses)>=more.size())stop("fewer lots than houses in PERI_CIV_EXTRA");const More& m=more[size_t(houses)];l.use=m.use;l.free=m.free;for(int i=0;i<4;++i)l.ground[i]=m.ground[i];}
                const std::vector<Copy> built=build(l,more.empty()?nullptr:&more[size_t(houses)]);all.copies.insert(all.copies.end(),built.begin(),built.end());++houses;shut.add(kit,built,l.low,baseOf);
                floors.push_back({l.at.x,l.at.z,std::cos(l.spin),-std::sin(l.spin),l.wide/2,l.deep/2,l.low,l.at.y+l.high});
                cuts.push_back({l.at.x,l.at.z,std::cos(l.spin),-std::sin(l.spin),l.wide/2,l.deep/2,l.at.y,0,std::max(6.,l.high)});homes.push_back(cuts.back());{Foot t{l.at.x,l.at.z,std::cos(l.spin),-std::sin(l.spin),l.wide/2,l.deep/2,{}};for(int i=0;i<4;++i)t.level[i]=std::isfinite(l.ground[i])?l.ground[i]:l.at.y;feet.push_back(t);}      // no hillside inside a house either: from its street level up
            }else if(k=="way"){read(8);way(all,{v[0],v[1],v[2]},{v[3],v[4],v[5]},v[6],int(v[7]));}
            else if(k=="wall"){read(10);wall(all,v);for(int q=0;q<2;++q)ends.push_back({v[2*q],v[2*q+1],v[4+q],v[6+q],v[8],std::atan2(v[3]-v[1],v[2]-v[0]),v[9]});}
            else if(k=="form"){                                      // name, x, y, z north, spin, seed
                char kind[32];if(std::fscanf(f,"%31s",kind)!=1)stop(std::string("bad line form in ")+name);read(5);
                const Make m=maker(kind);if(!m)stop(std::string("no form is called ")+kind);wishes.push_back({m,{v[0],v[1],v[2]},v[3],unsigned(v[4])});bool folk=false;for(const char* q:{"stander","speaker","worker","seller","bencher","pilot","sweeper","talker","listener"})folk|=!std::strcmp(kind,q);if(folk)people.push_back({m,unsigned(v[4])});else m(unsigned(v[4]),0);      // asked for once now: what it reads from disk is read before the first picture
            }else if(k=="cut"){read(8);cuts.push_back({v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7]});}
            else stop("unknown word "+k+" in "+name);
        }
        {std::atomic<size_t> next{0};std::vector<std::thread> t;const auto work=[&]{for(size_t i;(i=next++)<people.size();)people[i].first(people[i].second,0);};for(size_t k=0;k<std::min<size_t>(8,people.size());++k)t.emplace_back(work);for(auto& q:t)q.join();}      // each head takes .4 s to model: eight at once
        std::fclose(f);if(!houses&&wishes.empty()&&all.copies.empty()&&all.all.empty()&&blocks.empty())stop(std::string("nothing at all in ")+name);
        if(!houses&&all.copies.empty()&&all.all.empty())all.put(Oval,{0,0,0},{.0004,.0004,.0004},Dark);      // a place of forms only: a grain, so that the town itself has a box
        for(size_t i=0;i<cuts.size();++i){
            const Cut& c=cuts[i];const double r=std::hypot(c.hx,c.hz)+.01;
            for(double x=std::floor((c.x-r)/16)*16;x<=c.x+r;x+=16)for(double z=std::floor((c.z-r)/16)*16;z<=c.z+r;z+=16)cutsAt[cell(x+8,z+8)].push_back(int(i));
        }
        for(size_t i=0;i<feet.size();++i){const Foot& c=feet[i];const double r=std::hypot(c.hx,c.hz)+1.5;for(double x=std::floor((c.x-r)/16)*16;x<=c.x+r;x+=16)for(double z=std::floor((c.z-r)/16)*16;z<=c.z+r;z+=16)feetAt[cell(x+8,z+8)].push_back(int(i));}
        finish(all,ends,houses);
        const int boxes=number("PERI_CIV_BOXES",1);boxFrom=int(all.all.size());if(boxes)for(const Block& q:blocks)block(all,q);      // 0: stand-ins left out, 1: grey stone, 2: pink, to find them
        boxTo=boxes==2?int(all.all.size()):boxFrom;if(!blocks.empty())std::fprintf(stderr,"PERI_CIV: %zu plain blocks stand for works that are not built yet: %s\n",blocks.size(),boxes==2?"PINK":boxes?"drawn as they are, NOT for showing":"left out");
        if(!hollows.empty())std::fprintf(stderr,"PERI_CIV: %zu hollows in the rock\n",hollows.all.size());
        for(const Post& q:posts)streetLamp(all,q.at,q.to,q.high,q.post);
        root=kit.lib.f.add(all.take());shut.make(kit,root);lampsOf(root,{0,0,0},{1,0,0},{0,1,0},{0,0,1});box=kit.lib.f.part[root].box;
        std::fprintf(stderr,"PERI_CIV: %d houses, %.0f bodies shown, %zu lamps, %zu of them street lamps, box %.1f %.1f %.1f to %.1f %.1f %.1f\n",houses,kit.lib.f.shown(root),lamps.size(),posts.size(),box.lo.x,box.lo.y,box.lo.z,box.hi.x,box.hi.y,box.hi.z);
        double bytes=0;for(const Part& q:kit.lib.f.part)bytes+=double(q.solid.size()*sizeof(Solid)+q.copy.size()*sizeof(Copy)+q.two.size()*sizeof(Part::Node)+q.wide.size()*sizeof(Part::Wide)+q.order.size()*4);
        std::fprintf(stderr,"PERI_CIV: %zu stored parts, %.1f MB, of these %.1f MB for the town's %zu copies; made in %.2f s\n",kit.lib.f.part.size(),bytes/1e6,kit.lib.f.part[root].copy.size()*sizeof(Copy)/1e6,kit.lib.f.part[root].copy.size(),std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count());
        dayReady();kit.slim();
    }
};
static void joints(const Place&);
static const Weather& weatherOf();
static const Rooms& rooms(){static const Rooms r(5,civ::rock::DoorRooms::all());return r;}
static const Place& place(){static const bool world=(weatherOf(),true);(void)world;static const Place p;static const bool told=(joints(p),true);(void)told;static const bool lit=(rooms(),true);(void)lit;return p;}      // the rooms' light belongs to the preparation (2.6 s on one thread); before 22 Dec 2026, 21:10 the first ray on a window made it and all others waited
// Light from sky and walls at one pixel. Each pixel of a 4 x 4 block has its own directions; their mean over the block's 16 sets,
// taken only from the same surface, has no pattern. Kept per picture, because neighbours are asked before their own turn comes.
struct Gathered {P p,flat;double seen=0;P around,back[2];bool any=false;P toward;float lava[3]{0,0,0};};      // lava: what walls and arches lit by the lava throw back
template<class T> struct Pages {T* p;explicit Pages(size_t n):p(static_cast<T*>(std::calloc(n,sizeof(T)))){if(!p)throw std::bad_alloc();}~Pages(){std::free(p);}Pages(const Pages&)=delete;Pages& operator=(const Pages&)=delete;T& operator[](size_t i){return p[i];}};      // zeroed by the system: a page becomes real only where a strip touches it. As harbour ship and ark have it
static int skySets(){static const int n=number("PERI_CIV_SKYSETS",16)==64?64:16;return n;}      // different sets of sky directions among neighbouring pixels
// PERI_CIV_SKYSETS=64: the sky light of a picture, one record per pixel and one half smoothed row, in pages made where they are needed. Every field of Gathered is in here (sky64.py reads them from it).
// Who reads a block of stored sky light. A reader sets his mark to the present count before he looks a block up and takes it away after the last read; a block taken out gets the next count and is used again
// once every mark that is set is at least that high. One entry per thread, handed on when the thread ends.
struct PageReader {
    struct alignas(64) Mark {std::atomic<unsigned long long> since{0};std::atomic<bool> held{false};Mark* next=nullptr;int deep=0;};
    static std::atomic<unsigned long long>& now(){static std::atomic<unsigned long long> n{1};return n;}
    static std::atomic<Mark*>& all(){static std::atomic<Mark*> m{nullptr};return m;}
    static Mark& mine(){struct Own {Mark* m=nullptr;Own(){for(Mark* q=all().load(std::memory_order_acquire);q;q=q->next){bool no=false;if(q->held.compare_exchange_strong(no,true)){m=q;return;}}m=new Mark;m->held=true;m->next=all().load();while(!all().compare_exchange_weak(m->next,m)){}}~Own(){m->held.store(false,std::memory_order_release);}};static thread_local Own own;return *own.m;}
    static unsigned long long first(){std::atomic_thread_fence(std::memory_order_seq_cst);unsigned long long f=~0ull;for(Mark* q=all().load(std::memory_order_seq_cst);q;q=q->next)if(const auto s=q->since.load(std::memory_order_seq_cst))f=std::min(f,s);return f;}
    Mark& m;PageReader():m(mine()){if(!m.deep++){m.since.store(now().load(std::memory_order_seq_cst),std::memory_order_seq_cst);std::atomic_thread_fence(std::memory_order_seq_cst);}}~PageReader(){if(!--m.deep)m.since.store(0,std::memory_order_release);}
    PageReader(const PageReader&)=delete;PageReader& operator=(const PageReader&)=delete;
};
struct Wide {
    static constexpr int N=16,cw=32,ch=16;
    static void keep(const Gathered& g,float* v){const float f[N]={float(g.seen),float(g.around.x),float(g.around.y),float(g.around.z),float(g.back[0].x),float(g.back[0].y),float(g.back[0].z),float(g.back[1].x),float(g.back[1].y),float(g.back[1].z),float(g.toward.x),float(g.toward.y),float(g.toward.z),float(g.lava[0]),float(g.lava[1]),float(g.lava[2])};std::copy(f,f+N,v);}
    static void read(const double* q,double u,Gathered& g){g.seen=q[0]*u;g.around.x=q[1]*u;g.around.y=q[2]*u;g.around.z=q[3]*u;g.back[0].x=q[4]*u;g.back[0].y=q[5]*u;g.back[0].z=q[6]*u;g.back[1].x=q[7]*u;g.back[1].y=q[8]*u;g.back[1].z=q[9]*u;g.toward.x=q[10]*u;g.toward.y=q[11]*u;g.toward.z=q[12]*u;g.lava[0]=float(q[13]*u);g.lava[1]=float(q[14]*u);g.lava[2]=float(q[15]*u);}
    struct Small {float p[3]{},flat[3]{},v[N]{};bool any=false;};      // p from the eye
    struct Row {float v[N],all;};
    template<class T> struct Page {T value[cw*ch];std::atomic<unsigned char> state[cw*ch];Page(){for(auto& x:state)x.store(0,std::memory_order_relaxed);}};
    // Blocks no strip needs any more go back. gone: which pixels (16 side by side, one row) belong to strips that are done. A block taken out waits in `out` until nobody who might have seen it is still reading.
    template<class T> struct Pool {std::vector<std::unique_ptr<Page<T>>> free;std::vector<std::pair<unsigned long long,std::unique_ptr<Page<T>>>> out;int here=0,most=0;long long made=0;};
    std::mutex gate;std::vector<unsigned char> gone;Pool<Small> smallPool;Pool<Row> rowPool;
    int w,h,across;size_t count;std::unique_ptr<std::atomic<Page<Small>*>[]> smalls;std::unique_ptr<std::atomic<Page<Row>*>[]> rows;
    Wide(int w_,int h_):w(w_),h(h_),across((w_+cw-1)/cw),count(size_t(across)*((h_+ch-1)/ch)),smalls(new std::atomic<Page<Small>*>[count]),rows(new std::atomic<Page<Row>*>[count]){for(size_t i=0;i<count;++i){smalls[i].store(nullptr,std::memory_order_relaxed);rows[i].store(nullptr,std::memory_order_relaxed);}}
    ~Wide(){
#ifdef CIV_WIDECOUNT
        told();
#endif
        for(size_t i=0;i<count;++i){delete smalls[i].load(std::memory_order_relaxed);delete rows[i].load(std::memory_order_relaxed);}}
    Wide(const Wide&)=delete;Wide& operator=(const Wide&)=delete;
    template<class T> Page<T>& page(std::unique_ptr<std::atomic<Page<T>*>[]>& all,int x,int y){auto& slot=all[size_t(y/ch)*across+x/cw];Page<T>* p=slot.load(std::memory_order_acquire);if(!p){std::lock_guard<std::mutex> hold(gate);p=slot.load(std::memory_order_relaxed);if(!p){p=fresh(pool<T>());slot.store(p,std::memory_order_release);}}return *p;}
    static int at(int x,int y){return (y%ch)*cw+x%cw;}
    template<class T> Pool<T>& pool(){if constexpr(std::is_same_v<T,Small>)return smallPool;else return rowPool;}
    template<class T> static Page<T>* fresh(Pool<T>& q){++q.made;q.most=std::max(q.most,++q.here);if(q.free.empty())return new Page<T>;Page<T>* p=q.free.back().release();q.free.pop_back();for(auto& e:p->value)e=T{};for(auto& e:p->state)e.store(0,std::memory_order_relaxed);return p;}
    // The pixels x0..x1, y0..y1 of a strip are done (x1<x0: it asked for nothing).
    void done(int x0,int x1,int y0,int y1){
        if(x1<x0||y1<y0)return;std::vector<std::unique_ptr<Page<Small>>> dropS;std::vector<std::unique_ptr<Page<Row>>> dropR; std::lock_guard<std::mutex> hold(gate);constexpr int far=7;const int cells=(w+15)/16;
        if(gone.empty())gone.assign(size_t(cells)*h,0);
        for(int y=y0;y<=y1;++y)for(int c=x0/16;c<=x1/16;++c)gone[size_t(y)*cells+c]=1;
        bool any=false;constexpr unsigned long long later=~0ull;
        for(int by=std::max(0,y0-far)/ch;by<=std::min(h-1,y1+far)/ch;++by)for(int bx=std::max(0,x0-far)/cw;bx<=std::min(w-1,x1+far)/cw;++bx){
            const size_t k=size_t(by)*across+bx;const auto there=[&](auto& all){return all&&all[k].load(std::memory_order_relaxed);};if(!(there(smalls)||there(rows)))continue;
            bool all=true;
            for(int y=std::max(0,by*ch-far);all&&y<=std::min(h-1,by*ch+ch-1+far);++y)for(int c=std::max(0,bx*cw-far)/16;c<=std::min(w-1,bx*cw+cw-1+far)/16;++c)if(!gone[size_t(y)*cells+c]){all=false;break;}
            if(!all)continue;any=true;
            const auto out=[&](auto& from,auto& q){if(from)if(auto* t=from[k].exchange(nullptr,std::memory_order_seq_cst))q.out.emplace_back(later,std::unique_ptr<std::remove_pointer_t<decltype(t)>>(t));};out(smalls,smallPool);out(rows,rowPool);}
        if(any){const unsigned long long stamp=PageReader::now().fetch_add(1,std::memory_order_seq_cst)+1;const auto mark=[&](auto& q){for(auto& e:q.out)if(e.first==later)e.first=stamp;};mark(smallPool);mark(rowPool);}      // counted only now that they are out: whoever begins to read from here on cannot meet them
        const unsigned long long first=PageReader::first();back(smallPool,first);back(rowPool,first);
        spare(smallPool,dropS);spare(rowPool,dropR);}
    template<class T> static void back(Pool<T>& q,unsigned long long first){size_t n=0;for(auto& e:q.out)if(e.first<=first){q.free.push_back(std::move(e.second));--q.here;}else{if(&q.out[n]!=&e)q.out[n]=std::move(e);++n;}q.out.resize(n);}
    template<class T> static void spare(Pool<T>& q,std::vector<std::unique_ptr<Page<T>>>& drop){while(q.free.size()>128){drop.push_back(std::move(q.free.back()));q.free.pop_back();}}      // no more than 128 lie ready
#ifdef CIV_WIDECOUNT
    void told()const{const double all=smallPool.most*double(sizeof(Page<Small>))+rowPool.most*double(sizeof(Page<Row>));std::fprintf(stderr,"WIDE %d x %d: blocks at most %d and %d at once, %lld and %lld laid out in all, peak %.1f MiB\n",w,h,smallPool.most,rowPool.most,smallPool.made,rowPool.made,all/1048576.);}
#endif
};
// The nearest form on the ray through a pixel's middle (PERI_CIV_ONCE). t: its distance; no form met: up to where was looked.
struct Eyed {double t=0;float v[16];bool met=false;};
struct Kept {
    static unsigned long long newNumber(){static std::atomic<unsigned long long> n{0};return ++n;}const unsigned long long number=newNumber();std::once_flag widened;std::unique_ptr<Wide> wide_;Wide& wide(){std::call_once(widened,[&]{wide_=std::make_unique<Wide>(w,h);});return *wide_;}
    std::vector<double> key;int w=0,h=0;Pages<Gathered> at;Pages<std::atomic<unsigned char>> state;std::once_flag baked;std::unique_ptr<peri::civ::SkyStore> store;      // 0 nobody, 1 being made, 2 ready
    static constexpr int cw=32,ch=16;const int across;const size_t count;      // the pixels' middles lie in blocks, made when first asked
    struct Eyes {Eyed value[cw*ch];std::atomic<unsigned char> state[cw*ch];Eyes(){for(auto& x:state)x.store(0,std::memory_order_relaxed);}};      // 0 untouched, 1 being written, 2 there
    std::unique_ptr<std::atomic<Eyes*>[]> eyed;                         // only with PERI_CIV_ONCE
    Eyes& eyes(int x,int y){auto& slot=eyed[size_t(y/ch)*across+x/cw];Eyes* p=slot.load(std::memory_order_acquire);
        if(!p){std::unique_ptr<Eyes> fresh(new Eyes);if(slot.compare_exchange_strong(p,fresh.get(),std::memory_order_acq_rel,std::memory_order_acquire))p=fresh.release();}return *p;}
    static bool once(){static const bool on=[]{const char* e=std::getenv("PERI_CIV_ONCE"),*w=std::getenv("PERI_CIV_EVENWIDTH");return e&&*e=='1'&&w&&*w=='1';}();return on;}
    Kept(std::vector<double> k,int w_,int h_):key(std::move(k)),w(w_),h(h_),at(size_t(w_)*h_),state(size_t(w_)*h_),across((w_+cw-1)/cw),count(size_t(across)*((h_+ch-1)/ch)){
        if(once()){eyed.reset(new std::atomic<Eyes*>[count]);for(size_t i=0;i<count;++i)eyed[i].store(nullptr,std::memory_order_relaxed);}
    }
    ~Kept(){if(eyed)for(size_t i=0;i<count;++i)delete eyed[i].load(std::memory_order_relaxed);}
};
// The strip this thread is drawing: which pixels asked the stored sky light. When the thread begins another one, they are done.
struct WideStrip {
    std::weak_ptr<Kept> of;const Kept* at=nullptr;int x0=1<<30,x1=-1,y0=1<<30,y1=-1;
    static WideStrip& mine(){static thread_local WideStrip s;return s;}
    void begin(const std::shared_ptr<Kept>& k){if(const auto o=of.lock())o->wide().done(x0,x1,y0,y1);of=k;at=k.get();x0=y0=1<<30;x1=y1=-1;}
    void touch(const Kept* k,int x,int y){if(k!=at)return;x0=std::min(x0,x);x1=std::max(x1,x);y0=std::min(y0,y);y1=std::max(y1,y);}
    ~WideStrip(){if(const auto o=of.lock())o->wide().done(x0,x1,y0,y1);}
};
extern "C" __attribute__((weak)) int civSunGives(int,const double*,double,double);
struct View {const Place& at;P eye,sun[2];double radius[2];int open,rays;double reach;std::FILE* probe;std::shared_ptr<const Crowd> forms;double hour;int more;bool turn;P ahead,right,over;double scale;int w,h;std::shared_ptr<Kept> kept;int test=0,gives=-1;bool gone(int k)const{return gives>=0&&!(gives>>k&1);}std::shared_ptr<const sunlist::Picture<Crowd>> list,shut;
    int cellOf(P d)const{const double z=d.dot(ahead);if(z<=0)return 0;const int x=int(std::floor(d.dot(right)/z*scale+w*.5)),y=int(std::floor(d.dot(over)/z*scale+h*.5));return (x&3)|(y&3)<<2;}};      // place of a pixel in its 4 x 4 block
static bool meet(const View& v,P o,P d,double from,double far,double pixel,FormHit& best){
    bool any=false;
    v.forms->walk(o,d,from,far,[&](const Posed& q){
        const P a=q.into(o-q.at),b=q.into(d);FormHit h;
        if(q.near(a,b,from,far)&&q.form->trace(a,b,from,far,pixel,h)&&h.t<far){far=h.t;best=h;best.flat=q.back(h.flat);best.normal=q.back(h.normal);best.paneN=q.back(h.paneN);if(best.still&&!(q.at.x==0&&q.at.y==0&&q.at.z==0&&q.back({1,0,0}).x>1-1e-12))best.still=nullptr;any=true;}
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
// With PERI_CIV_ONCE: the wall behind a pixel's middle, found when a neighbour asked for that pixel's light, is still at hand when the pixel's own turn comes a row or two later. Each thread keeps its own last few rows;
// what is not there any more is searched again and comes out the same, so nobody can tell who asked first.
struct WallSeen {const void* of=nullptr;unsigned long long picture=0;int x=-1,y=-1;bool any=false;Found h;};
static WallSeen& wallSeen(int x,int y){static thread_local std::unique_ptr<WallSeen[]> all(new WallSeen[8192]);return all[size_t(y&3)*2048+(x&2047)];}
static bool wallAt(const View& v,int x,int y,P way,Found& h){      // h.t longest() on the way in
    WallSeen& k=wallSeen(x,y);if(k.of==v.kept.get()&&k.picture==v.kept->number&&k.x==x&&k.y==y){if(k.any)h=k.h;return k.any;}
    const bool any=v.at.kit.lib.f.trace(v.at.root,v.eye,way,.02,h);k.of=v.kept.get();k.picture=v.kept->number;k.x=x;k.y=y;k.any=any;if(any)k.h=h;return any;
}
static bool evenWidth(){static const bool on=number("PERI_CIV_EVENWIDTH",0)>0;return on;}
// Where the time goes, summed over all threads; printed when the program ends.
struct Clock {std::atomic<long long> hit{0},sun{0},sky{0},stored{0},land{0},rays{0},hits{0},skin{0},cause{0},shade{0},looks{0},skins{0};~Clock(){if(skins)std::fprintf(stderr,"PERI_CIV thread seconds: materials %.2f, of these causes %.2f and shaded %.2f; %lld hits with a material, %.2f looks each\n",skin/1e9,cause/1e9,shade/1e9,skins.load(),double(looks)/skins);if(rays)std::fprintf(stderr,"PERI_CIV thread seconds: nearest hit %.1f, suns on houses %.1f, sky and walls around %.1f, looking up the stored sky %.1f, shadow on land and plants %.1f; %lld rays, %lld hits\n",hit/1e9,sun/1e9,sky/1e9,stored/1e9,land/1e9,rays.load(),hits.load());}};
static Clock spent;
inline bool untimed(){static const bool on=[]{const char* q=std::getenv("PERI_CIV_UNTIMED");return q&&*q=='1';}();return on;}
struct Span {std::atomic<long long>& to;std::chrono::steady_clock::time_point t=untimed()?std::chrono::steady_clock::time_point{}:std::chrono::steady_clock::now();~Span(){if(!untimed())to+=(std::chrono::steady_clock::now()-t).count();}};
static double radiusOf(int m,const Solid& s){                       // metres, a guess by material; 0 for large pieces, because a wall is often several of them side by side
    if(std::max({s.h.x,s.h.y,s.h.z})>1.6)return 0;
    switch(m){case Timber:case Bark:return .002;case Hull:case Coat:case Dark:case Plate:case Rust:case Copper:case Bronze:return .001;case Granite:case Ashlar:case Lime:case Sand:case Pave:case Concrete:return .008;case Slab:return .014;case Pane:case Shopfront:case Workpane:case Lamp:return 0;default:return .004;}
}
static const Weather& weatherOf(){static const Weather q=[]{const char* b=std::getenv("PERI_CIV_BODY");civ::lavaWorld=b&&std::atoi(b)==3;wall::lifeless=b&&(std::atoi(b)==3||std::atoi(b)==4);const char* w=std::getenv("PERI_CIV_FROST");civ::iceWorld=b&&std::atoi(b)==4&&w&&std::atoi(w)==1;return Weather{.45,civ::lavaWorld?.12:.42,.4,.35,civ::lavaWorld?P{.115,.104,.096}:P{.43,.335,.235}};}();return q;}      // at the first use: place() asks before anything is drawn
#define weather weatherOf()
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
static bool snowMark(){static const bool on=number("PERI_CIV_SNOW",0)==1;return on;}      // the scene lights snow like the engine's ground; without that part of the scene leave it off
// Where a street sees little sky people make it pale: limewash on the walls, in the shade of the house's own choice, thin and worn, dirty at the foot; light stone in the paving. The relief stays.
static void limed(const View& v,int mat,unsigned house,P p,P flat,double px,Surface& s){
    const double most=DaySky::limed();if(most<=0||!v.at.daySky.ready())return;const bool floor_=flat.y>.8&&(mat==Slab||mat==Pave||mat==Granite||mat==Ashlar||mat==Cast||mat==Quarry||mat==Rock||mat==Concrete||mat==Brick||mat==Sand||mat==Lime);      // every stone people walk on: with slabs alone the bands between them stayed black like painted stripes
    const bool wall_=std::abs(flat.y)<.6&&(mat==WallLow||mat==WallUp||mat==Ashlar||mat==Brick||mat==Concrete||mat==Plaster||mat==Ochre||mat==Rose||mat==Pale||mat==Sage||mat==White||mat==Lime||mat==Sand||mat==Cast||mat==Earth||mat==Clay||mat==Tuff);if(!floor_&&!wall_)return;
    const P q=floor_?p:p+flat*2.5;const DaySky::Seen g=v.at.daySky.at(q.x,q.y,q.z,floor_?1.:45.,false);if(!g.any||(floor_&&std::abs(g.y-p.y)>.2))return;const double k=1-DaySky::soft(.9*most,1.4*most,g.sky);if(k<=0)return;
    const double light=.2126*s.colour.x+.7152*s.colour.y+.0722*s.colour.z;const auto cloud=[&](double a,double b,unsigned n){return cloud3(p.x/a,p.y/b,p.z/a,n);};
    if(floor_){const double l=std::clamp(light/.10,.45,1.7);s.colour=civ::skin::mix(s.colour,P{.33,.31,.275}*l,.85*k*(.75+.5*cloud(5,5,907)));return;}
#ifdef CIV_LOTS
    if(!lots().all.empty()){const P in=p-flat*.3;house=lots().of(in.x,in.y,in.z);if(!house)return;}      // one number for every house, although the town is a single piece; towers, halls and bridge piers keep their stone
#endif
    unsigned n=house*2654435761u;n^=n>>15;n*=2246822519u;n^=n>>13;const double pick=(n&1023)/1023.,shade=(n>>10&1023)/1023.,own=(n>>20&255)/255.;const bool bare=pick>.84;      // some owners show their brick
    const P tone=(bare?P{.40,.25,.18}:shade<.40?P{.63,.60,.53}:shade<.72?P{.60,.46,.27}:shade<.90?P{.58,.42,.35}:P{.55,.55,.50})*(.88+.2*own);      // warm white, ochre, pale rose, grey lime
    const double high=std::max(0.,p.y-g.y),keep=civ::skin::keep(.6,px),patch=cloud(2.6,3.4,911),fine=cloud(.55,.8,919)*keep+.5*(1-keep),run=cloud(.5,9,929);
    double cover=std::clamp(1.25-1.5*std::max(0.,patch*.6+fine*.4-.42)-.55*std::exp(-high/.45)-.25*std::max(0.,run-.55)*2,.12,.95);      // rubbed off by hands and carts, washed out in runs
    const double l=std::clamp(1+.35*(light/.10-1),.62,1.25);s.colour=civ::skin::mix(s.colour,tone*(l*(.80+.2*DaySky::soft(0,2.2,high))),k*cover);s.rough=std::max(s.rough,.9);
    // Soot: rises from the street, and hangs in runs under pipes, ledges and hoods. The ledge is asked by a short ray upward, only near by.
    double soot=.50*std::exp(-high/.55)*(.55+.9*patch);const double near_=civ::skin::keep(.35,px);
    if(near_>0){Found u;u.t=1.7;const P o=p+flat*(.09+.05*fine);if(v.at.trace(o,{0,1,0},.02,u))soot+=near_*.62*std::exp(-u.t/.55)*std::clamp(.35+1.1*run+.5*(fine-.5),0.,1.);}
    const double kept=1-k*std::clamp(soot,0.,.82);s.colour={s.colour.x*(kept+.035*(1-kept)),s.colour.y*(kept+.03*(1-kept)),s.colour.z*(kept+.025*(1-kept))};
}
static Surface grey(P n){Surface s;s.colour={.4,.36,.3};s.rough=.9;s.metal=0;s.normal=n;return s;}
static bool dark(const View& v){return v.sun[0].y<.05&&v.sun[1].y<.02;}         // the lamps come on when both suns are low
static void glowing(Crowd& c){                                      // signs and holograms: their light, and which of them shine in the air
#ifdef CIV_GLOW
    for(size_t i=0;i<c.all.size();++i)if(const auto* b=dynamic_cast<const glow::Bright*>(c.all[i].form.get())){
        const Posed& q=c.all[i];c.airy.push_back(int(i));
        for(const auto& s:b->spots()){const P at=q.at+q.back(s.at),aim=q.back(s.aim);LampSpot l;l.at[0]=float(at.x);l.at[1]=float(at.y);l.at[2]=float(at.z);l.aim[0]=float(aim.x);l.aim[1]=float(aim.y);l.aim[2]=float(aim.z);
            l.power[0]=float(s.power.x);l.power[1]=float(s.power.y);l.power[2]=float(s.power.z);l.size=float(s.size);l.edge=float(s.edge);l.full=float(s.full);l.reach=float(s.reach);c.light.push_back(l);}
    }
#endif
}
static double hourOf(const Place& p,const float* a){const double up[3]={p.up.x,p.up.y,p.up.z},s[3]={a[0],a[1],a[2]};return peri::civ::localHour(up,s,number("PERI_CIV_BODY",0),number("PERI_CIV_OWNAXIS",0)!=0);}
// What this file makes ahead of the picture (civ-ahead.hpp): the forms as they stand at this time, and for stills the stored sky.
struct Posing {std::shared_ptr<const Crowd> kept;double when=0;std::vector<std::shared_ptr<const Form>> made;P sun[2];};
static Posing& posing(){static Posing q;return q;}
static double shopHour(const Place& p,P sun){const P o=p.outside(sun);const float a[3]={float(o.x),float(o.y),float(o.z)};return hourOf(p,a);}
static void bake(const View& v);
static void aheadParts(){
    using peri::civ::ahead::Where;static std::once_flag once;std::call_once(once,[]{
        const auto there=[](const Where& w){const Posing& q=posing();return q.kept&&q.when==w.time;};
        peri::civ::ahead::add({"forms",0,[there](const Where& w)->size_t{if(there(w))return 0;posing().made.assign(place().wishes.size(),nullptr);return std::max<size_t>(1,place().wishes.size());},
            [](const Where& w,size_t i){if(i<place().wishes.size()){const Wish& q=place().wishes[i];posing().made[i]=q.make(q.seed,w.time);}},
            [](const Where& w){Posing& q=posing();const Place& p=place();auto fresh=std::make_shared<Crowd>();for(size_t i=0;i<q.made.size();++i)if(q.made[i])fresh->add({std::move(q.made[i]),p.wishes[i].at,std::cos(p.wishes[i].spin),std::sin(p.wishes[i].spin)});fresh->close();fresh->settle();
                if(number("PERI_CIV_LAMPS",1)){fresh->light=q.sun[0].y<.05&&q.sun[1].y<.02?p.lamps:p.within;
                    if(DaySky::lampsBelow()>0&&p.daySky.ready()&&!(q.sun[0].y<.05&&q.sun[1].y<.02)){const double s[2][3]={{q.sun[0].x,q.sun[0].y,q.sun[0].z},{q.sun[1].x,q.sun[1].y,q.sun[1].z}};fresh->light.clear();fresh->burning.assign(p.lamps.size(),0);int lit=0;
                        for(size_t i=0;i<p.lamps.size();++i){const LampSpot& l=p.lamps[i];const double k=p.steady[i]?1:p.daySky.burns(l.at[0],l.at[1],l.at[2],s);if(k<=.002)continue;fresh->burning[i]=float(k);LampSpot m=l;for(float& e:m.power)e*=float(k*(p.steady[i]?1:DaySky::power(s)));fresh->light.push_back(m);lit+=!p.steady[i];}
                        static std::atomic<int> told{0};if(told++<12)std::fprintf(stderr,"PERI_CIV: by day %d of %zu lamps burn, suns %.2f %.2f high\n",lit,p.lamps.size(),q.sun[0].y,q.sun[1].y);}
                    if(DaySky::lampsBelow()>0&&p.daySky.ready()){const bool night=q.sun[0].y<.05&&q.sun[1].y<.02;const double s[2][3]={{q.sun[0].x,q.sun[0].y,q.sun[0].z},{q.sun[1].x,q.sun[1].y,q.sun[1].z}};const float a[3]={0,0,0};(void)a;const double hour=shopHour(p,q.sun[0]);int lit=0;
                        for(const auto& e:p.shops){const double k=night?1:p.daySky.burns(e.at.x,e.at.y,e.at.z,s);if(k<=.002)continue;const P g=rooms().look(e.seen,1000,hour).glow*(e.area*k/250);if(g.x+g.y+g.z<=1e-5)continue;const P o=e.at+e.out*.45;LampSpot l{{float(o.x),float(o.y),float(o.z)},{float(g.x),float(g.y),float(g.z)},float(std::sqrt(e.area)*.5)};
                            l.aim[0]=float(e.out.x);l.aim[1]=float(e.out.y);l.aim[2]=float(e.out.z);l.edge=0;l.full=1;l.reach=14;fresh->light.push_back(l);++lit;}
                        static std::atomic<int> said{0};if(said++<12)std::fprintf(stderr,"PERI_CIV: lamps burn in %d shops, local time %.1f h\n",lit,hour);}}glowing(*fresh);q.kept=std::move(fresh);q.when=w.time;},there});      // the suns as in dark() above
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
bool middle(double (&o)[3]){const P q=place().origin;o[0]=q.x;o[1]=q.y;o[2]=q.z;return true;}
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
    aheadParts();static std::mutex gate;std::shared_ptr<const Crowd> forms;peri::civ::ahead::Where where{{c.nearEye[0]*1e6,c.nearEye[1]*1e6,c.nearEye[2]*1e6},p.box.hi.x-p.box.lo.x,c.preciseTime(),2.*c.tanHalf/c.h};
    {std::lock_guard<std::mutex> hold(gate);Posing& q=posing();q.sun[0]=sun(a);q.sun[1]=sun(b);ahead(where);forms=q.kept;}
    // Local solar time from the main sun's place on its daily circle: 12 when it stands highest, before that it is in the east.
    const double hour=hourOf(p,a);
    std::shared_ptr<Kept> sky;
    if(number("PERI_CIV_EVEN",1)&&number("PERI_CIV_TURN",1)&&number("PERI_CIV_OPEN",6)>0){      // one store per picture, shared by its strips
        const P m=sun(a),q=sun(b);std::vector<double> id{e.x,e.y,e.z,double(c.forward.x),double(c.forward.y),double(c.forward.z),double(c.right.x),double(c.right.y),double(c.right.z),double(c.tanHalf),double(c.w),double(c.h),c.preciseTime(),m.x,m.y,m.z,q.x,q.y,q.z};
        static std::mutex door;static std::shared_ptr<Kept> last;std::lock_guard<std::mutex> hold(door);if(!last||last->key!=id||number("PERI_CIV_FRESH",0))last=std::make_shared<Kept>(id,c.w,c.h);sky=last;}
    auto made=std::make_shared<View>(View{p,p.inside(e),{sun(a),sun(b)},{ra,rb},std::clamp(number("PERI_CIV_OPEN",6),0,64),std::clamp(number("PERI_CIV_SUNHERE",number("PERI_CIV_SUN",4)),1,64),(p.box.hi-p.box.lo).size(),probe,std::move(forms),hour,number("PERI_CIV_MORE",0),number("PERI_CIV_TURN",1)!=0,
        p.inside(P{c.forward.x,c.forward.y,c.forward.z}),p.inside(P{c.right.x,c.right.y,c.right.z}),p.inside(P{c.up.x,c.up.y,c.up.z}),c.h*.5/c.tanHalf,c.w,c.h,std::move(sky)});
    if(made->kept&&skySets()==64)WideStrip::mine().begin(made->kept);
    
    if((sunlist::Picture<Crowd>::wanted()||sunlist::Picture<Crowd>::edges())&&p.hollows.empty())made->list=std::make_shared<sunlist::Picture<Crowd>>(p.kit.lib.f,p.root,made->forms,made->sun,made->radius,made->eye,1/made->scale,made->reach);
    if(p.shut.way&&p.hollows.empty())made->shut=std::make_shared<sunlist::Picture<Crowd>>(p.kit.lib.f,p.shut.root,made->forms,made->sun,made->radius,made->eye,1/made->scale,made->reach,p.shut.boxes(p.kit.lib.f),p.shut.end(p.kit.lib.f));
    if(number("PERI_CIV_TEST",0))made->test=int((c.preciseTime()-std::floor(c.preciseTime()))*64+.5);      // 64ths of the engine's time choose the test: several in one run
    if(static const int ask_=number("PERI_CIV_SUNGIVES",0);ask_&&civSunGives){const P o_=p.origin,size_=p.box.hi-p.box.lo;const double R=o_.size(),half=.5*std::hypot(size_.x,size_.z)+std::hypot(.5*(p.box.hi.x+p.box.lo.x),.5*(p.box.hi.z+p.box.lo.z))+500,up_[3]={o_.x/R,o_.y/R,o_.z/R};made->gives=civSunGives(c.nearBody,up_,p.zero+std::max(0.,p.box.hi.y)+300+half*half/(2*R),half/R);
        if(static const bool say_=number("PERI_CIV_SUNGIVESSAY",0)!=0;say_)std::fprintf(stderr,"SUNGIVES %.0f: suns %.2f %.2f degrees, gives %d\n",c.preciseTime(),std::asin(made->sun[0].y)*57.2957795,std::asin(made->sun[1].y)*57.2957795,made->gives);}
    if(made->kept&&number("PERI_CIV_STORE",0)){where.view=made.get();std::call_once(made->kept->baked,[&]{std::lock_guard<std::mutex> hold(gate);ahead(where);});}      // only the stored sky is left to make here. Without the lock a picture of another moment could make the shared forms anew at the same time: a crash
    return made;
}
static bool blocked(const View& v,P o,P d,double far){
    Found h;h.t=far;if(v.at.trace(o,d,1e-3,h,true))return true;
    return v.forms->walk(o,d,1e-3,far,[&](const Posed& q){const P a=q.into(o-q.at),b=q.into(d);return q.near(a,b,1e-3,far)&&q.form->blocks(a,b,1e-3,far,0);});
}
// Free share of a sun's disc. Fixed points on the disc: nothing flickers, the half shadow has as many steps as rays.
static double thinned(const View& v,P o,P d){                       // share of light that thin layers let through, along the sun's middle
    double f=1;v.forms->walk(o,d,1e-3,v.reach,[&](const Posed& q){const P a=q.into(o-q.at),b=q.into(d);if(q.near(a,b,1e-3,v.reach))f*=q.form->open(a,b,1e-3,v.reach);return f<=0;});return f;
}
static float discOf(const View& v,int k,P from,int rays);
// PERI_CIV_SUNSOFT=n: where the few rays disagree, the edge of a shadow runs through the sun's disc: only there n rays. With 4 the edge of a shadow 20 m long lay on the snow as four hard steps (22 Dec 2026).
static float discFew(const View& v,int k,P from,int rays);
// PERI_CIV_SUNSET=1: a sun more than three degrees below the horizon lights nothing, so no ray asks for it. Before, every wall that faced it asked all night. The land has had this rule all along (shadow()).
static bool sunk(const View& v,int k){if(v.gives>=0)return false;static const bool on=number("PERI_CIV_SUNSET",0)==1;return on&&v.sun[k].y<-.05;}
static float discHere(const View& v,int k,P from,int rays);
static float disc(const View& v,int k,P from,int rays){return v.gone(k)?0.f:discHere(v,k,from,rays);}
static float discLand(const View& v,int k,P from,int rays){static const bool too=number("PERI_CIV_SUNGIVES",0)>1;return too?disc(v,k,from,rays):discHere(v,k,from,rays);}
static float discHere(const View& v,int k,P from,int rays){if(sunk(v,k))return 0;static const int fine=int(number("PERI_CIV_SUNSOFT",0));const float few=discFew(v,k,from,rays);return fine>rays&&few>0&&few<1?discOf(v,k,from,fine)*(v.forms->empty()?1.f:float(thinned(v,from,v.sun[k]))):few;}
static float discFew(const View& v,int k,P from,int rays){
    bool veiled=true;
    if(v.shut&&v.shut->can(rays)&&(from-v.eye).size()>=v.at.shut.from){
        unsigned open=0;v.shut->free(k,from,rays,veiled,[&](P d){return v.shut->slow(from,d);},&open);if(open)open=v.at.shut.own(v.at.kit.lib.f,from,v.shut->ways(k,rays),open,v.reach);
        const float free=float(__builtin_popcount(open))/std::max(1,rays);return free>0&&veiled&&!v.forms->empty()?free*float(thinned(v,from,v.sun[k])):free;}
    const float free=v.list&&(sunlist::Picture<Crowd>::edges()||v.list->can(rays))?v.list->free(k,from,sunlist::Picture<Crowd>::edges()?-sunlist::Picture<Crowd>::edges():rays,veiled,[&](P d){return blocked(v,from,d,v.reach);}):discOf(v,k,from,rays);return free>0&&veiled&&!v.forms->empty()?free*float(thinned(v,from,v.sun[k])):free;}
static float discOf(const View& v,int k,P from,int rays){
    const P s=v.sun[k];if(rays<2)return blocked(v,from,s,v.reach)?0.f:1.f;
    const P a=(std::abs(s.y)<.9?P{0,1,0}:P{1,0,0}).cross(s).unit(),b=s.cross(a);int seen=0;
    for(int i=0;i<rays;++i){const double r=v.radius[k]*std::sqrt((i+.5)/rays),q=2.399963*i;seen+=!blocked(v,from,(s+a*(r*std::cos(q))+b*(r*std::sin(q))).unit(),v.reach);}
    return float(seen)/rays;
}
// PERI_CIV_LAVABACK=1: walls lit by the lava light what stands opposite. The rays that look for the sky already meet those walls; here they also take along the lava light that lies on them (from the stored light, no rays of its own).
// A ray that finds nothing within `far` counts as sky as before, but goes on to 400 m for this: the great arches over a street hang higher than 40 m.
static P lavaOn(const View& v,P at,P flat);
static bool lavaBack(){static const bool on=number("PERI_CIV_LAVABACK",0)>0;return on&&!peri::civcitydraw::lakeLight().empty();}
static P lavaFar(const View& v,P on,P to,double from){
    Found w;w.t=400;if(!v.at.trace(on,to,from,w))return {0,0,0};P m=w.n;if(m.dot(to)>0)m=m*-1.;const P at=on+to*w.t;const P g=lavaOn(v,at+m*.01,m);if(g.x+g.y+g.z<=1e-5)return {0,0,0};
    Surface o;if(plain())o=grey(m);else{wall::Cause of;of.house=homeOf(w);if(const Stored* s=stored())of.stored(&s->onWall,v.at.above(at));o=wall::surface(ofStone(w.mat),w.local,w.ln.unit(),std::max(.4,double(wall::Means::to)),w.key,weather,of);ofWorld(w.mat,o);limed(v,w.mat,homeOf(w),at,m,.4,o);}
    const double k=1-o.metal;return {o.colour.x*g.x*k,o.colour.y*g.y*k,o.colour.z*g.z*k};
}
// One ray: true if it leaves our city, else the light of the wall it meets, added to `sky` and `suns`; `lava`: see above.
static bool look(const View& v,double j1,double j2,P o_,P way,double far,double px_,int q,P& sky,P (&suns)[2],double* first=nullptr,P* lava=nullptr){
    // Up to three walls one after the other: a room behind an opening gets its light from its own floor and walls.
    P on=o_,to=way,left{1,1,1};const ::civ::rock::ColourOnly only;
    for(int turn=0;turn<3;++turn){
        Found w;w.t=turn?40:far;FormHit g;const bool wall=v.at.trace(on,to,1e-3,w,false,true),body=!v.forms->empty()&&meet(v,on,to,1e-3,wall?w.t:turn?40:far,px_,g);
        if(!wall&&!body){if(!turn){if(lava)*lava=*lava+lavaFar(v,on,to,far);return true;}sky=sky+left;return false;}
        if(!turn&&first)*first=body?g.t:w.t;
        P m=body?g.flat:w.n;if(m.dot(to)>0)m=m*-1.;Surface o;Drape veil_;bool thin_=false;const double run=body?g.t:w.t,wide=std::max(px_,.002)*(px_>.1||turn?1:run);
        if(body)o.colour=g.colour;else if(plain())o=grey(m);else if((thin_=drape(w,wide,veil_)))o=veil_.r.s;else{wall::Cause of;of.house=homeOf(w);double wide_=wide;if(const Stored* s=stored()){of.stored(&s->onWall,v.at.above(on+to*run));if(px_>.1||turn)wide_=std::max(wide,wall::Means::to);}o=wall::surface(ofStone(w.mat),w.local,w.ln.unit(),wide_,w.key,weather,of);ofWorld(w.mat,o);wornStone(w.mat,on+to*run,m,wide,o);limed(v,w.mat,homeOf(w),on+to*run,m,wide,o);}
        const P spot=on+to*run+m*.01,was=left;left={left.x*o.colour.x,left.y*o.colour.y,left.z*o.colour.z};
        if(lava&&turn<2){const P g=lavaOn(v,spot,m);const double k=1-o.metal;*lava=*lava+P{left.x*g.x*k,left.y*g.y*k,left.z*g.z*k};}
        for(int k=0;k<2;++k){if(v.gone(k))continue;const double z=m.dot(v.sun[k]);if(z>0&&!sunk(v,k)&&!blocked(v,spot,v.sun[k],v.reach))suns[k]=suns[k]+left*z;
            if(thin_&&z<0&&!sunk(v,k)&&!blocked(v,spot-m*(.02+veil_.thick),v.sun[k],v.reach)){const P c=veil_.r.through;suns[k]=suns[k]+P{was.x*c.x,was.y*c.y,was.z*c.z}*-z;}}
        const P mu=(std::abs(m.y)<.9?P{0,1,0}:P{1,0,0}).cross(m).unit(),mv=m.cross(mu);      // fixed by pixel and ray, never by chance: a still picture stays still
        const double r1=std::fmod(.5+.7548776662*(q+1)+.31*turn+j1,1.),r2=6.2831853*std::fmod(.5+.5698402910*(q+1)+.47*turn+j2,1.),e=std::sqrt(r1);
        on=spot;to=m*std::sqrt(1-r1)+mu*(e*std::cos(r2))+mv*(e*std::sin(r2));
    }
    return false;
}
static void turns(const View& v,int place,double& j1,double& j2){
    // Every pixel of a 4 x 4 block has its own set of directions: with one set for all, each blocker drew a sharp outline per direction.
    if(place&64){j1=.5;j2=0;if(v.turn){int m=0;for(int k=0;k<3;++k){const int a=place>>k&1,b=place>>(3+k)&1;m|=((a^b)<<1|b)<<(4-2*k);}j1=(m+.5)/64;j2=(m*19%64)/64.;}}      // one of 64 sets; every 4 x 4 pixels already spread over all heights and all sides
    else{static const int order[16]={0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5};const int cell=v.turn?order[place]:0;j1=v.turn?(cell+.5)/16:.5;j2=v.turn?(cell*7%16)/16.:0;}
}
// Sky and the walls around: rays spread by the cosine. Where one meets a wall, that wall's own sunlight comes back once.
static Gathered gather(const View& v,P p,P flat,int place){
    Gathered g;g.p=p;g.flat=flat;g.any=true;double j1,j2;turns(v,place,j1,j2);const P from=p+flat*(.004+1e-9*(p-v.eye).size()),side=(std::abs(flat.y)<.9?P{0,1,0}:P{1,0,0}).cross(flat).unit(),over=flat.cross(side);
    for(int n=v.open;;n=v.more){
        int free=0;P sky{0,0,0},lava{0,0,0},toward{0,0,0},back[2]{{0,0,0},{0,0,0}};
        for(int q=0;q<n;++q){
            const double e2=(q+j1)/n,e=std::sqrt(e2),c=std::sqrt(1-e2),a=2.399963*q+.4+6.2831853*j2;const P way=flat*c+side*(e*std::cos(a))+over*(e*std::sin(a));
            if(!look(v,j1,j2,from,way,40,.4,q,sky,back,nullptr,lavaBack()?&lava:nullptr))continue;
#ifdef CIV_HITS_TOWARD
            if(way.y<0){sky=sky+P{.15,.2,.13};continue;}                  // what leaves the city downwards meets land, as in sky-2: a guess for its light
#endif
            ++free;toward=toward+way;
        }
        g.seen=double(free)/n;g.toward=toward*(1./n);g.around=sky*(1./n);g.lava[0]=float(lava.x/n);g.lava[1]=float(lava.y/n);g.lava[2]=float(lava.z/n);for(int k=0;k<2;++k)g.back[k]=back[k]*(1./n);
        if(n!=v.open||v.more<=v.open||free==n)return g;              // more rays only where something stands in the way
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
// The rock of a hall on the ray through a pixel's middle, if it lies nearer than the body found there. From the first point that lies in a hall or in the space before its mouth, wherever the ray comes in.
// Before the mouth (z < 0) there is no rock of the hall, only the cut land.
static bool vaultAt(const View& v,P way,Found& h){
    if(v.at.hollows.empty())return false;double first=longest();
    for(const Hollow& q:v.at.hollows.all){
        const P o=q.into(v.eye),d=q.turn(way);if(q.holds(o,-q.front,0)){first=.02;break;}
        const auto enters=[&](double s){if(s>.02&&s<first&&q.holds(o+d*(s+1e-4),-q.front,1e-6))first=s+1e-4;};
        if(std::abs(d.z)>1e-12)enters((-q.front-o.z)/d.z);if(std::abs(d.y)>1e-12){enters(-o.y/d.y);enters((q.tall-o.y)/d.y);}if(std::abs(d.x)>1e-12)for(double e:{-q.half,q.half})enters((e-o.x)/d.x);
        if(q.arch){const double y=o.y-q.spring(),A=d.x*d.x+d.y*d.y,B=o.x*d.x+y*d.y,C=o.x*o.x+y*y-q.half*q.half,D=B*B-A*C;if(A>1e-18&&D>0)enters((-B-std::sqrt(D))/A);}
    }
    if(first>=h.t)return false;Found g;g.t=h.t;if(!v.at.hollows.rock(v.eye,way,first,g,true)||g.local.z<0)return false;h=g;return true;
}
// PERI_CIV_SKYHALF=1: only every second pixel, as on a chess board, asks for its sky and walls; the mean over 5 x 5 pixels then has 12 or 13 answers instead of 25. The 16 sets of directions are laid out anew over the asked pixels.
static bool skyHalf(){static const bool on=number("PERI_CIV_SKYHALF",0)==1;return on;}
// The pixel's own light, evened out over the 5 x 5 pixels around it, outer ones half: every one of the 16 sets then counts the same.
// PERI_CIV_EVENWIDTH=1: a neighbour's forms are met with the same width of ray as the eye's (scene.cpp: 2*pixel*dot(d,forward)), not with that of the picture's middle.
// One pixel's own light, seen through its middle, so that it does not matter who asks first; the maker never waits for anybody.
static const Wide::Small& smallAt(const View& v,int i,int j){
    Wide& wide=v.kept->wide();auto& page=wide.page(wide.smalls,i,j);auto& entry=page.value[Wide::at(i,j)];auto& state=page.state[Wide::at(i,j)];
    unsigned char none=state.load(std::memory_order_acquire);if(none==2)return entry;
    if(none==0&&state.compare_exchange_strong(none,1,std::memory_order_acq_rel,std::memory_order_acquire)){
        Gathered g;
        const P way=(v.ahead+v.right*((i+.5-v.w*.5)/v.scale)+v.over*((j+.5-v.h*.5)/v.scale)).unit();Found h;h.t=longest();FormHit form;bool found=Kept::once()?wallAt(v,i,j,way,h):v.at.kit.lib.f.trace(v.at.root,v.eye,way,.02,h);found=vaultAt(v,way,h)||found;P n=h.n;double t=h.t;
            if(const ::civ::rock::PlaceOnly only(!Kept::once());!v.forms->empty()&&(Kept::once()?meetEyed(v,i,j,way,found?h.t:longest(),way.dot(v.ahead)/v.scale,form):meet(v,v.eye,way,.02,found?h.t:longest(),(evenWidth()?way.dot(v.ahead):1.)/v.scale,form))){found=true;n=form.flat;t=form.t;}
            if(found){if(n.dot(way)>0)n=n*-1.;g=gather(v,v.eye+way*t,n,64|(i&7)|(j&7)<<3);}
        if(g.any){const P o=g.p-v.eye;entry.p[0]=float(o.x);entry.p[1]=float(o.y);entry.p[2]=float(o.z);entry.flat[0]=float(g.flat.x);entry.flat[1]=float(g.flat.y);entry.flat[2]=float(g.flat.z);Wide::keep(g,entry.v);entry.any=true;}
        state.store(2,std::memory_order_release);
    }else while(state.load(std::memory_order_acquire)!=2)std::this_thread::yield();
    return entry;
}
static bool sameFace(const Wide::Small& g,P p,P flat,double foot){if(!g.any||P{g.flat[0],g.flat[1],g.flat[2]}.dot(flat)<.92)return false;const P off=P{g.p[0],g.p[1],g.p[2]}-p;return std::abs(off.dot(flat))<=.2*off.size()+.05*foot+1e-3;}
// The tent over 15 x 15 pixels, first along the row, then down the column.
static Gathered evenedWide(const View& v,int x,int y,P p,P flat){
    constexpr int wide=8;Wide& k=v.kept->wide();WideStrip::mine().touch(v.kept.get(),x,y);const PageReader reading;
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
// soft: cloth, skin, crust. Its folds turn faster than a wall, and the eye's own ray and the one through the pixel's middle meet it a few millimetres apart: with a wall's measure every neighbour was refused and one raw ray a pixel stood on skirts and coats as a net of black dots (24 Dec 2026).
static Gathered evened(const View& v,P d,P p,P flat,bool soft=false){
    const double z=d.dot(v.ahead);const int place=v.cellOf(d);if(!v.kept||z<=0)return gather(v,p,flat,place);
    Kept& k=*v.kept;const int x=int(std::floor(d.dot(v.right)/z*v.scale+v.w*.5)),y=int(std::floor(d.dot(v.over)/z*v.scale+v.h*.5));if(x<0||y<0||x>=k.w||y>=k.h)return gather(v,p,flat,place);if(skySets()==64)return evenedWide(v,x,y,p,flat);
    const auto made=[&](int i,int j)->const Gathered&{              // from the pixel's middle, so that it does not matter who asks first
        const size_t at=size_t(j)*k.w+i;unsigned char none=0;
        if(k.state[at].compare_exchange_strong(none,1)){
            const P way=(v.ahead+v.right*((i+.5-v.w*.5)/v.scale)+v.over*((j+.5-v.h*.5)/v.scale)).unit();Found h;h.t=longest();FormHit form;bool found=Kept::once()?wallAt(v,i,j,way,h):v.at.kit.lib.f.trace(v.at.root,v.eye,way,.02,h);found=vaultAt(v,way,h)||found;P n=h.n;double t=h.t;
            if(const ::civ::rock::PlaceOnly only(!Kept::once());!v.forms->empty()&&(Kept::once()?meetEyed(v,i,j,way,found?h.t:longest(),way.dot(v.ahead)/v.scale,form):meet(v,v.eye,way,.02,found?h.t:longest(),(evenWidth()?way.dot(v.ahead):1.)/v.scale,form))){found=true;n=form.flat;t=form.t;}
            if(found){if(n.dot(way)>0)n=n*-1.;k.at[at]=gather(v,v.eye+way*t,n,skyHalf()?((i+j)>>1&3)|((i-j)>>1&3)<<2:(i&3)|(j&3)<<2);}
            k.state[at].store(2,std::memory_order_release);
        }else while(k.state[at].load(std::memory_order_acquire)!=2)std::this_thread::yield();      // the maker never waits for anybody
        return k.at[at];
    };
    Gathered sum;sum.p=p;sum.flat=flat;sum.any=true;double all=0;const double foot=(p-v.eye).size()/v.scale;
    for(int j=-2;j<=2;++j)for(int i=-2;i<=2;++i){
        if(x+i<0||y+j<0||x+i>=k.w||y+j>=k.h||(skyHalf()&&((x+i+y+j)&1)))continue;const Gathered& g=made(x+i,y+j);if(!g.any||g.flat.dot(flat)<(soft?.6:.92))continue;
        const P off=g.p-p;if(std::abs(off.dot(flat))>(soft?.6:.2)*off.size()+(soft?.5:.05)*foot+(soft?6e-3:1e-3))continue;      // another surface, a step or an edge
        const double w=(std::abs(i)==2?.5:1.)*(std::abs(j)==2?.5:1.);all+=w;for(int q=0;q<3;++q)sum.lava[q]+=float(g.lava[q]*w);sum.seen+=g.seen*w;sum.around=sum.around+g.around*w;sum.toward=sum.toward+g.toward*w;for(int q=0;q<2;++q)sum.back[q]=sum.back[q]+g.back[q]*w;
    }
    if(!(all>0))return gather(v,p,flat,place);const double u=1/all;for(float& q:sum.lava)q=float(q*u);sum.seen*=u;sum.around=sum.around*u;sum.toward=sum.toward*u;for(int q=0;q<2;++q)sum.back[q]=sum.back[q]*u;return sum;
}
// THE LAVA LIGHT, STORED. How much of each of the thirteen bundles below is free, in a grid of the air near every surface; what stands still is worked out once. Brightness and colour stay live.
//   PERI_ROCK_GLOWMAKE=FILE  makes the file with the first picture of this program, PERI_ROCK_GLOWSTEP=2 metres across (half of that up);  PERI_ROCK_GLOWTABLE=FILE  reads it. Without both: rays, as before.
static P bundleOf(int k,double& a,double& part){const int ring=k==0?0:k<7?1:2;a=k*1.0471976+(ring==1?.35:.87);const double y=ring==0?-1:ring==1?-.53:-.13,s=std::sqrt(1-y*y);part=(ring==0?1.131:ring==1?.5655:.2723)/3.14159265;return {s*std::cos(a),y,s*std::sin(a)};}
static P bundle(int k,double& a,double& part){struct All {P to[13];double a[13],part[13];All(){for(int k=0;k<13;++k)to[k]=bundleOf(k,a[k],part[k]);}};static const All all;a=all.a[k];part=all.part[k];return all.to[k];}      // thirteen fixed ways, worked out once
static double freeShare(const View& v,P from,P to,double a,double far,int rays,int k){
    const P aside=P{-std::sin(a),0,std::cos(a)},over=aside.cross(to);int n=0;for(int j=0;j<rays;++j){const double r=.25*std::sqrt((j+.5)/rays),b=2.399963*j+1.1*k;const P way=to+aside*(r*std::cos(b))+over*(r*std::sin(b));const double l=way.size();n+=blocked(v,from,way*(1/l),l*far*.98);}
    return 1-double(n)/rays;
}
static uint64_t townMark(const View& v){                             // walls can change without any file changing: a few thousand fixed rays, solids only, to the centimetre
    uint64_t h=1469598103934665603ull;const double half=number("PERI_PLACE_HALF",270);for(int i=0;i<4096;++i){const double x=half*(2*std::fmod(.5+.7548776662*i,1.)-1),z=half*(2*std::fmod(.5+.5698402910*i,1.)-1),a=2.399963*i;Found f;f.t=2000;const bool hit=v.at.kit.lib.f.trace(v.at.root,{x,i&1?300.:60.*std::fmod(.618034*i,1.)-20,z},i&1?P{0,-1,0}:P{std::cos(a),0,std::sin(a)},.01,f);h=(h^uint64_t(hit?std::llround(f.t*100):-1))*1099511628211ull;}
    // and the files the place stands on, byte by byte: measured ground, map of the lava, extra parts, where it stands on the planet. A table made for other ground is refused, and rays do the work.
    const civ::rock::SiteFiles s=civ::rock::site();const char* where=std::getenv("PERI_CIV_PLACE");for(const std::string& name:{s.ground,s.glow,s.extra,std::string(where?where:"")}){h=(h^0x9eull)*1099511628211ull;std::FILE* f=name.empty()?nullptr:std::fopen(name.c_str(),"rb");if(!f){h=(h^0x101ull)*1099511628211ull;continue;}
        unsigned char part[65536];for(size_t n;(n=std::fread(part,1,sizeof part,f))>0;)for(size_t i=0;i<n;++i)h=(h^part[i])*1099511628211ull;std::fclose(f);}
    return h;
}
static const peri::civ::AirTable* glowTable(const View& v){
    static peri::civ::AirTable t;static const bool good=[&]{
        const char* from=std::getenv("PERI_ROCK_GLOWTABLE");const char* to=std::getenv("PERI_ROCK_GLOWMAKE");const auto& lake=peri::civcitydraw::lakeLight();if(lake.empty())return false;
        const auto start=std::chrono::steady_clock::now();const auto since=[&]{return std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();};
        if(to&&*to){
            const double step=number("PERI_ROCK_GLOWSTEP",4),half=number("PERI_ROCK_GLOWHALF",number("PERI_PLACE_HALF",270));      // GLOWHALF: a place reaches further than its middle; the bow city was seen from 310 m and the first table ended at 270
            t=peri::civ::AirTable(13,8,step,step/2);
            const auto first=[&](P o,P d,double far,P& n){Found f;f.t=far;const bool a=v.at.trace(o,d,1e-3,f);FormHit g;const bool b=!v.forms->empty()&&meet(v,o,d,1e-3,a?f.t:far,.2,g);if(b){n=g.flat;return g.t;}if(a){n=f.n;return f.t;}return 2*far+1;};
            std::vector<std::vector<P>> found(8);std::vector<std::thread> pool;const double every=2;const int m=int(half/every);
            for(int w=0;w<8;++w)pool.emplace_back([&,w]{const auto along=[&](P o,P d,double far){for(int q=0;q<24&&far>.5;++q){P n;const double at=first(o,d,far,n);if(at>far)return;found[size_t(w)].push_back(o+d*at);o=o+d*(at+.3);far-=at+.3;}};
                for(int i=-m+w;i<=m;i+=8){for(int j=-m;j<=m;++j)along({i*every,420,j*every},{0,-1,0},700);
                    for(int j=-60;j<150;++j){along({-half,j*every,i*every},{1,0,0},2*half);along({i*every,j*every,-half},{0,0,1},2*half);}}});
            for(auto& q:pool)q.join();size_t many=0;for(const auto& l:found)for(const P& q:l){const double p[3]={q.x,q.y,q.z};bool lit=false;for(int k=0;k<13&&!lit;++k){double a,part;const P d=bundle(k,a,part);const double o[3]={q.x,std::fmax(q.y,lake.level(q.x,q.z)+.2),q.z},e[3]={d.x,d.y,d.z};float w[3];double far;lake.below(o,e,w,far);lit=w[0]+w[1]+w[2]>1e-4f;}
                if(lit&&q.y>lake.level(q.x,q.z)-1){t.want(p,.7);++many;}}const double searched=since();
            // Neither the soil nor the inside of a rock is air: a height field is only met from outside, so from a point within, every way looked free and the lava shone out at the foot of the walls.
            // Within: a form lies above the point as seen from the sky, yet looking up from the point none is met. Under an overhang or a ship one is.
            const auto land=civ::rock::Record::open();const auto within=[&](P o){if(o.y<=lake.level(o.x,o.z)+.05||o.y<land.at(o.x,o.z)-.3)return true;if(v.forms->empty())return false;FormHit g;
                return meet(v,{o.x,900,o.z},{0,-1,0},1e-3,900-o.y,.2,g)&&!meet(v,o,{0,1,0},1e-3,900,.2,g);};
            t.fill(8,[&](const double o[3],const double d[3],double far){if(within({o[0],o[1],o[2]}))return peri::civ::AirTable::Reach{.01,true};P n;const P to{d[0],d[1],d[2]};const double at=first({o[0],o[1],o[2]},to,far,n);return peri::civ::AirTable::Reach{at,at<=far&&n.dot(to)>0};},
                [&](const double o[3],float* out){for(int k=0;k<13;++k){double a,part;const P d=bundle(k,a,part);const double e[3]={d.x,d.y,d.z};float w[3];double far;lake.below(o,e,w,far);out[k]=float(freeShare(v,{o[0],o[1],o[2]},d,a,w[0]+w[1]+w[2]>0?far:150,16,k));}});
            const bool kept=t.save(to,townMark(v));std::fprintf(stderr,"PERI_ROCK lava light: %zu surface points, %zu blocks, %.1f MB, searched %.1f s, made %.1f s in all, %s\n",many,t.blocks(),t.bytes()/1e6,searched,since(),kept?"saved":"NOT SAVED");return true;}
        if(!from||!*from)return false;const bool fine=t.load(from,townMark(v));std::fprintf(stderr,"PERI_ROCK lava light: %s %s, %.1f MB, %.2f s\n",from,fine?"read":"refused, rays instead",t.bytes()/1e6,since());return fine;}();
    return good?&t:nullptr;
}
// PERI_ROCK_GLOWWIDE=1: the real rays of the lava light eight at a time (civ-lampwide.hpp), rays of all bundles of a pixel together. The same rays as shaded() and the short ones below, so the same answer.
//   PERI_ROCK_GLOWSIDE=1: points of the grid that lie behind a wall, and are not used for the answer, raise no doubt either.
//   PERI_ROCK_GLOWLEAST=30, thousandths: a doubtful bundle that could bring less than that share of all the lava light here keeps the stored value. 0: every one is asked.
struct GlowRay {P o,d;double far;};
static void glowAsk(const View& v,const GlowRay* q,int n,bool* shut){
    const auto& f=v.at.kit.lib.f;const auto& W=lampray::Wide::get();auto& note=lampray::memory().of(&f,1013);if(note.lamp!=1013){note.lamp=1013;note.body.what=nullptr;}
    for(int g=0;g<n;g+=8){const int m=std::min(8,n-g);lampray::Rays8 o{},d{};lampray::V8 far{};for(int j=0;j<8;++j){const GlowRay& r=q[g+(j<m?j:0)];o.x[j]=r.o.x;o.y[j]=r.o.y;o.z[j]=r.o.z;d.x[j]=r.d.x;d.y[j]=r.d.y;d.z[j]=r.d.z;far[j]=r.far;}
        bool deeper=false;const unsigned hit=W.many(f,v.at.root,o,d,far,(1u<<m)-1,note.body,deeper);
        for(int j=0;j<m;++j){const GlowRay& r=q[g+j];if(hit>>j&1){shut[g+j]=true;continue;}if(deeper){shut[g+j]=blocked(v,r.o,r.d,r.far);continue;}
            bool b=false;if(!v.at.hollows.empty()){Found h;h.t=r.far;b=v.at.hollows.rock(r.o,r.d,1e-3,h);}
            shut[g+j]=b||(!v.forms->empty()&&v.forms->walk(r.o,r.d,1e-3,r.far,[&](const Posed& e){const P a=e.into(r.o-e.at),w=e.into(r.d);return e.near(a,w,1e-3,r.far)&&e.form->blocks(a,w,1e-3,r.far,0);}));}}
}
struct GlowCount {std::atomic<long long> places{0},some{0},bundles{0},doubtful{0},skipped{0},edges{0},rays{0},off[2][4]{},place[5]{},freed{0};~GlowCount(){if(freed||off[0][0])std::fprintf(stderr,"PERI_ROCK lava light: stored against real share of the doubtful bundles, within .05 / .15 / .3 / more: %lld %lld %lld %lld; of those doubtful only for points behind a wall: %lld %lld %lld %lld; places by how wrong all their lava light would be without real rays, under 2 / 5 / 10 / 20 %% / more: %lld %lld %lld %lld %lld\n",off[0][0].load(),off[0][1].load(),off[0][2].load(),off[0][3].load(),off[1][0].load(),off[1][1].load(),off[1][2].load(),off[1][3].load(),place[0].load(),place[1].load(),place[2].load(),place[3].load(),place[4].load());if(places)std::fprintf(stderr,"PERI_ROCK lava light: %lld places, %.1f %% with a doubtful bundle; %lld lit bundles, %.1f %% doubtful, %.1f %% kept as stored, %.1f %% at an edge; %.1f rays a place\n",places.load(),100.*some/places,bundles.load(),100.*doubtful/std::max(1ll,bundles.load()),100.*skipped/std::max(1ll,bundles.load()),100.*edges/std::max(1ll,bundles.load()),double(rays)/places);}};
static GlowCount glowCount;
static P glowWide(const View& v,P from,P flat,const float* share,const float* apart,float doubt,int shorts,double reach,double faint,int check,const float* side){
    struct Turn {double c[6],s[6],C[32],S[32];Turn(){for(int j=0;j<6;++j)c[j]=std::cos(1.0471976*j+.3),s[j]=std::sin(1.0471976*j+.3);for(int j=0;j<32;++j)C[j]=std::cos(2.399963*j),S[j]=std::sin(2.399963*j);}};static const Turn turn;
    static const double least=number("PERI_ROCK_GLOWLEAST",0)/1000.;const auto& lake=peri::civcitydraw::lakeLight();const double o[3]={from.x,from.y,from.z};
    struct One {P light,o,d,a,b;double part,open,far;float shut,radius;int k,first,rays;bool unsure;int most=0,left=0,hits=0;} one[13];GlowRay ray[13*32];bool shut[13*32];int m=0,n=0;double all=0;
    int who[13],ways=0;double way13[13][3],far13[13];float rgb13[13][3];for(int k=0;k<13;++k){double a,part;const P to=bundle(k,a,part);if(flat.dot(to)<=.01||(share[k]<=0&&!(doubt>0&&apart[k]>doubt)))continue;who[ways]=k;way13[ways][0]=to.x;way13[ways][1]=to.y;way13[ways++][2]=to.z;}
    lake.many(o,way13,ways,rgb13,far13);
    for(int q=0;q<ways;++q){const int k=who[q];double a,part;const P to=bundle(k,a,part);const double c=flat.dot(to);const bool unsure=doubt>0&&apart[k]>doubt;const float* w=rgb13[q];const double far=far13[q];if(w[0]+w[1]+w[2]<=0)continue;
        One& e=one[m++];e.light={w[0],w[1],w[2]};e.part=c*part;e.open=share[k];e.far=far;e.unsure=unsure;e.shut=0;e.k=k;e.first=0;e.rays=0;all+=e.part*e.open*(w[0]+w[1]+w[2]);}
    int doubtful=0,kept=0,edges=0,asked=0;
    for(int i=0;i<m;++i){One& e=one[i];double a,part;const P to=bundle(e.k,a,part);const double sum=e.light.x+e.light.y+e.light.z;
        if(e.unsure&&least>0&&e.part*sum<least*all){e.unsure=false;++kept;}
        if(e.unsure){++doubtful;e.o={double(float(from.x)),double(float(from.y)),double(float(from.z))};e.d={double(float(to.x)),double(float(to.y)),double(float(to.z))};const float length=float(e.far*.98);e.radius=.25f*length;if(!(length>.002f))continue;
            e.far=length;e.a=(std::abs(e.d.y)<.9?P{0,1,0}:P{1,0,0}).cross(e.d).unit();e.b=e.d.cross(e.a);e.first=n;e.rays=7;const double r=e.radius*.95;
            for(int j=0;j<7;++j){const P w=j<6?e.d*e.far+e.a*(r*turn.c[j])+e.b*(r*turn.s[j]):e.d*e.far+e.a*0.+e.b*0.;const double l=w.size();ray[n++]={e.o,w*(1/l),l};}}
        else if(shorts>0&&e.far>0&&e.part*e.open*sum>faint){const P aside=P{-std::sin(a),0,std::cos(a)},over=aside.cross(to);e.first=n;e.rays=std::min(shorts,32);
            // The least number of closed rays that would change the stored share: while so many cannot be reached any more, the others need not be asked.
            e.most=1;while(e.most<e.rays&&!(1-double(e.most)/shorts<e.open))++e.most;e.left=e.most-1;
            for(int j=0;j<e.rays-e.left;++j){const double r=.25*std::sqrt((j+.5)/shorts),b=2.399963*j+1.1*e.k;const P way=to+aside*(r*std::cos(b))+over*(r*std::sin(b));const double l=way.size();ray[n++]={from,way*(1/l),std::min(reach,l*e.far*.98)};}}}
    asked+=n;glowAsk(v,ray,n,shut);int more=0;
    for(int i=0;i<m;++i){One& e=one[i];if(!e.rays)continue;int hit=0;for(int j=0;j<e.rays-(e.unsure?0:e.left);++j)hit+=shut[e.first+j];
        if(!e.unsure){e.hits=hit;if(hit+e.left<e.most)continue;if(!e.left){e.open=std::min(e.open,1-double(hit)/shorts);continue;}
            double a,part;const P to=bundle(e.k,a,part),aside=P{-std::sin(a),0,std::cos(a)},over=aside.cross(to);e.first=more;
            for(int j=e.rays-e.left;j<e.rays;++j){const double r=.25*std::sqrt((j+.5)/shorts),b=2.399963*j+1.1*e.k;const P way=to+aside*(r*std::cos(b))+over*(r*std::sin(b));const double l=way.size();ray[more++]={from,way*(1/l),std::min(reach,l*e.far*.98)};}
            continue;}
        if(hit==0||hit==7){e.shut=float(hit==7);continue;}
        ++edges;e.first=more;e.rays=32;for(int j=0;j<32;++j){const double r=e.radius*std::sqrt((j+.5)/32);const P w=e.d*e.far+e.a*(r*turn.C[j])+e.b*(r*turn.S[j]);const double l=w.size();ray[more++]={e.o,w*(1/l),l};}}
    if(more){bool late[13*32];glowAsk(v,ray,more,late);asked+=more;for(int i=0;i<m;++i){One& e=one[i];if(!e.unsure&&e.rays&&e.left&&e.hits+e.left>=e.most){int hit=e.hits;for(int j=0;j<e.left;++j)hit+=late[e.first+j];e.open=std::min(e.open,1-double(hit)/shorts);continue;}if(!e.unsure||e.rays!=32)continue;int hit=0;for(int j=0;j<32;++j)hit+=late[e.first+j];e.shut=hit/32.f;}}
    if(check){++glowCount.places;glowCount.some+=doubtful>0;glowCount.bundles+=m;glowCount.doubtful+=doubtful;glowCount.skipped+=kept;glowCount.edges+=edges;glowCount.rays+=asked;if(check>2){double real=0,without=0;for(int i=0;i<m;++i){const One& e=one[i];const double w=e.part*(e.light.x+e.light.y+e.light.z),q=e.unsure?double(1-e.shut):e.open;real+=w*q;without+=w*(e.unsure?double(share[e.k]):q);if(e.unsure){const double d=std::abs(share[e.k]-q);const int h=d<.05?0:d<.15?1:d<.3?2:3;++glowCount.off[0][h];if(!(side[e.k]>doubt))++glowCount.off[1][h];}}if(doubtful&&real+without>0){const double d=std::abs(real-without)/std::max(real,without);++glowCount.place[d<.02?0:d<.05?1:d<.1?2:d<.2?3:4];}}if(check==2)return {edges*1.,doubtful*1.,m*.1};}
    P sum{0,0,0};for(int i=0;i<m;++i){const One& e=one[i];sum=sum+e.light*(e.part*(e.unsure?double(1-e.shut):e.open));}return sum;
}
// Glowing ground: thirteen bundles of rays over the lower half of what the point can see, each a soft disc that decks and piers may hide. Per unit of colour; added to what the surface sends out.
static P fromBelow(const View& v,P at,P flat){
    // PERI_ROCK_GLOWRAYS: rays per bundle, always the same ones. 0 is the old way, 7 to 39 a bundle, up to 500 a pixel: three quarters of the time of a slow region in the bow city (22 Dec 2026).
    static const int few=int(number("PERI_ROCK_GLOWRAYS",0));       // 5 was twice as fast and threw hard-edged patches on smooth walls (gl0bow against gl5bow): not for use
    P sum{0,0,0};const auto& lake=peri::civcitydraw::lakeLight();const P from=at+flat*.03;const double o[3]={from.x,from.y,from.z};
    static const int shorts=int(number("PERI_ROCK_GLOWNEAR",0));static const double reach=number("PERI_ROCK_GLOWREACH",5),faint=number("PERI_ROCK_GLOWFAINT",0)/1000.;      // GLOWFAINT, thousandths: bundles that bring less light get no short rays
    static const int check=number("PERI_ROCK_GLOWCHECK",0);           // a test only: 1 shows where the table had no answer
    static std::atomic<long long> asked{0},had{0};struct Tell {~Tell(){if(asked)std::fprintf(stderr,"PERI_ROCK lava light: the table answered %.1f %% of %lld places\n",100.*had/asked,asked.load());}};static Tell tell;
    if(const peri::civ::AirTable* t=glowTable(v)){if(check)++asked;const P ask=at+flat*.12;const double p[3]={ask.x,ask.y,ask.z};float share[13],apart[13]{};static const float doubt=number("PERI_ROCK_GLOWDOUBT",0)/100.f;if(t->read(p,0,13,share,doubt>0?apart:nullptr)){if(check)++had;
        static const bool wide8=number("PERI_ROCK_GLOWWIDE",0)!=0&&shorts<=32;if(wide8){float side[13]{};static const bool own=number("PERI_ROCK_GLOWSIDE",0)!=0;if(own||check>2){float again[13];t->read(p,0,13,again,side,true);if(own)std::copy(side,side+13,apart);}return glowWide(v,from,flat,share,apart,doubt,shorts,reach,faint,check,side);}
        for(int k=0;k<13;++k){double a,part;const P to=bundle(k,a,part);const double c=flat.dot(to);const bool unsure=doubt>0&&apart[k]>doubt;if(c<=.01||(share[k]<=0&&!unsure))continue;const double d[3]={to.x,to.y,to.z};float w[3];double far;lake.below(o,d,w,far);if(w[0]+w[1]+w[2]<=0)continue;double open=share[k];
            // PERI_ROCK_GLOWDOUBT=50, percent (number() knows whole numbers only): where the grid points round the place disagree by more than that, an edge runs between them: this bundle gets its real rays.
            if(unsure){Probe q;for(int m=0;m<3;++m){q.o[m][0]=float(o[m]);q.d[m][0]=float(d[m]);}q.far[0]=float(far*.98);float shut[most];shaded(v,q,.25f*q.far[0],1,shut);sum=sum+P{w[0],w[1],w[2]}*(c*part*(1-shut[0]));continue;}
            // PERI_ROCK_GLOWNEAR=6: that many short rays a bundle. A beam or a deck edge within a few metres is finer than the grid; what it hides, the table cannot know. The less of the two holds.
            if(shorts>0&&far>0&&c*part*open*(w[0]+w[1]+w[2])>faint){const P aside=P{-std::sin(a),0,std::cos(a)},over=aside.cross(to);int n=0;for(int j=0;j<shorts;++j){const double r=.25*std::sqrt((j+.5)/shorts),b=2.399963*j+1.1*k;const P way=to+aside*(r*std::cos(b))+over*(r*std::sin(b));const double l=way.size();n+=blocked(v,from,way*(1/l),std::min(reach,l*far*.98));}
                open=std::min(open,1-double(n)/shorts);}
            sum=sum+P{w[0],w[1],w[2]}*(c*part*open);}return sum;}
        if(check)return {0,40,0};}
    for(int k=0;k<13;++k){                                              // straight down, a ring half way, a flat ring just under the horizon: gentle slopes see the glow only there
        const int ring=k==0?0:k<7?1:2;const double a=k*1.0471976+(ring==1?.35:.87),y=ring==0?-1:ring==1?-.53:-.13,s=std::sqrt(1-y*y),part=(ring==0?1.131:ring==1?.5655:.2723)/3.14159265;const P to{s*std::cos(a),y,s*std::sin(a)};
        const double c=flat.dot(to);if(c<=.01)continue;const double d[3]={to.x,to.y,to.z};float w[3];double far;lake.below(o,d,w,far);if(w[0]+w[1]+w[2]<=0)continue;
        if(few>0){
            const P aside=P{-std::sin(a),0,std::cos(a)},over=aside.cross(to);int n=0;for(int j=0;j<few;++j){const double r=.25*std::sqrt((j+.5)/few),b=2.399963*j+1.1*k;const P way=to+aside*(r*std::cos(b))+over*(r*std::sin(b));const double l=way.size();n+=blocked(v,from,way*(1/l),l*far*.98);}
            sum=sum+P{w[0],w[1],w[2]}*(c*part*(1-double(n)/few));continue;}
        Probe q;for(int m=0;m<3;++m){q.o[m][0]=float(o[m]);q.d[m][0]=float(d[m]);}q.far[0]=float(far*.98);float shut[most];shaded(v,q,.25f*q.far[0],1,shut);sum=sum+P{w[0],w[1],w[2]}*(c*part*(1-shut[0]));
    }
    return sum;
}
static P lavaOn(const View& v,P at,P flat){
    const peri::civ::AirTable* t=glowTable(v);if(!t)return {0,0,0};const P ask=at+flat*.12,from=at+flat*.03;const double p[3]={ask.x,ask.y,ask.z},o[3]={from.x,from.y,from.z};float share[13];if(!t->read(p,0,13,share,nullptr))return {0,0,0};
    P sum{0,0,0};const auto& lake=peri::civcitydraw::lakeLight();int ways=0;double d[13][3],far[13],much[13];float w[13][3];for(int k=0;k<13;++k){if(share[k]<=0)continue;double a,part;const P to=bundle(k,a,part);const double c=flat.dot(to);if(c<=.01)continue;d[ways][0]=to.x;d[ways][1]=to.y;d[ways][2]=to.z;much[ways++]=c*part*share[k];}
    lake.many(o,d,ways,w,far);for(int k=0;k<ways;++k)sum=sum+P{w[k][0],w[k][1],w[k][2]}*much[k];
    return sum;
}
// THE LAVA LIGHT, KEPT ON THE WALLS. PERI_ROCK_GLOWKEEP=25, centimetres: fromBelow() is worked out once for each point of a net on a flat face, with the same rays as ever, and every pixel mixes the four points round it.
// The lava stands still and so do the walls, so a point holds for all later pictures and all players. What it holds follows from its own place in the net alone, never from the pixel or the player that asked first.
// Where the four disagree (the edge of a shadow, a corner where a point of the net lies in the next wall) the pixel gets its own rays, blended in, so no edge is softened. 0: off, every pixel its own rays.
struct GlowNet {      // PERI_ROCK_GLOWSLOTS=23: 2 to that many points, 16 bytes each; 22: 64 MB. Two threads writing one slot at once: check no longer fits, the point is worked out again
    struct Slot {std::atomic<uint64_t> check{0},value{0};};const size_t mask=(size_t(1)<<std::clamp(int(number("PERI_ROCK_GLOWSLOTS",22)),16,26))-1;std::unique_ptr<Slot[]> slot{new Slot[mask+1]};
    std::atomic<long long> asked{0},made{0},own{0};~GlowNet(){if(asked)std::fprintf(stderr,"PERI_ROCK lava light: %lld pixels from the net on the walls, %.2f points made for each, %.1f %% got rays of their own\n",asked.load(),double(made)/asked,100.*own/asked);}
    static uint64_t mix(uint64_t x){x^=x>>30;x*=0xbf58476d1ce4e5b9ull;x^=x>>27;x*=0x94d049bb133111ebull;return x^x>>31;}
    static uint64_t pack(P q){const __m128i h=_mm_cvtps_ph(_mm_setr_ps(float(q.x),float(q.y),float(q.z),0),0);return uint64_t(_mm_cvtsi128_si64(h));}
    static P open(uint64_t b){alignas(16) float f[4];_mm_store_ps(f,_mm_cvtph_ps(_mm_cvtsi64_si128((long long)b)));return {f[0],f[1],f[2]};}
};
static bool broad(const Found& h){       // a flat face wide enough for the net: rods, rails and round things keep their own rays
    if(!h.what)return false;const Solid& q=*h.what;if(q.kind!=Box&&q.kind!=Loft&&q.kind!=Arch&&q.kind!=Groin)return false;const P n=h.ln.unit();const double a=std::abs(n.dot(q.u)),b=std::abs(n.dot(q.v)),c=std::abs(n.dot(q.w)),wide=.35;
    return a>=b&&a>=c?q.h.y>wide&&q.h.z>wide:b>=c?q.h.x>wide&&q.h.z>wide:q.h.x>wide&&q.h.y>wide;}
static GlowNet& glowNet(){static GlowNet net;return net;}
static bool glowTold(){static const bool on=number("PERI_ROCK_GLOWCHECK",0)>0;return on;}
static double glowCell(){static const double cell=number("PERI_ROCK_GLOWKEEP",0)/100.;return cell;}
static uint64_t placeKey(const View& v){uint64_t k=0;for(double q:{double(v.at.origin.x),double(v.at.origin.y),double(v.at.origin.z)}){uint64_t b;std::memcpy(&b,&q,8);k=GlowNet::mix(k^b);}return k;}      // two towns in one program never share a point
// p, q: the two coordinates of the net. corner(p,q): the light at that point of the surface. own(): the pixel's own rays.
// PERI_ROCK_GLOWFINE=1: where the four points disagree the net gets twice as fine, again and again, down to the size of the pixel itself. Only what is still an edge there, a pixel or two wide, asks its own rays.
template<class Corner,class Own> static P glowMixed(uint64_t face,double p,double q,double foot,const Corner& corner,const Own& mine){
    static const bool finer=number("PERI_ROCK_GLOWFINE",0)>0;static const double least_=number("PERI_ROCK_GLOWEDGE",12)/100.,step_=1.5*least_;GlowNet& net=glowNet();const bool count=glowTold();
    int level=0;double size=glowCell();while(foot*3>size){size*=2;++level;}
    P sum_{0,0,0};double left=1;if(count)++net.asked;
    for(;;size*=.5,--level){
        const uint64_t here=GlowNet::mix(face^uint64_t(level+8)*0x9e3779b97f4a7c15ull);const double x=p/size,y=q/size,x0=std::floor(x),y0=std::floor(y),fx=x-x0,fy=y-y0;P mixed{0,0,0};double most=0,least=1e30;
        for(int c=0;c<4;++c){const double w=(c&1?fx:1-fx)*(c&2?fy:1-fy);const long ci=long(x0)+(c&1),cj=long(y0)+(c>>1);const uint64_t key=GlowNet::mix(here^(uint64_t(ci+(1l<<24))|uint64_t(cj+(1l<<24))<<32))|1;
            const size_t spot=size_t(key>>1)&net.mask;uint64_t value=0;bool there=false,free_=false;size_t to=spot;
            for(size_t k:{spot,spot^1}){const uint64_t got=net.slot[k].value.load(std::memory_order_acquire),check=net.slot[k].check.load(std::memory_order_acquire);if((check^got)==key){value=got;there=true;break;}if(!check&&!free_){to=k;free_=true;}}
            if(!there){if(!free_&&(key>>40&1))to=spot^1;value=GlowNet::pack(corner(ci*size,cj*size));net.slot[to].value.store(value,std::memory_order_release);net.slot[to].check.store(value^key,std::memory_order_release);if(count)++net.made;}
            const P g=GlowNet::open(value);const double sum=g.x+g.y+g.z;most=std::max(most,sum);least=std::min(least,sum);mixed=mixed+g*w;}
        const double apart=(most-least)/(most+.004),own=std::clamp((apart-least_)/step_,0.,1.);if(own<=0||left*own<.004)return sum_+mixed*left;
        sum_=sum_+mixed*(left*(1-own));left*=own;
        if(finer&&size*.5>=foot&&level>-5)continue;
        // PERI_ROCK_GLOWEND=1: down to a cell no wider than a pixel, and what that says holds: then nothing here ever asks rays again. A cell of 2 mm is the end, closer than that the pixel asks itself.
        static const bool end=number("PERI_ROCK_GLOWEND",0)>0;if(end&&finer){if(size>foot&&level>-7)continue;if(size<=foot)return sum_+mixed*left;}
        if(count)++net.own;return sum_+mine()*left;}
}
// How much of a pixel's light comes from its own rays because somebody who moves is near: all within .7 m of him, none beyond 1.4 m.
static double beside(const View& v,P at){return v.forms->empty()?0:std::clamp((1.4-v.forms->gap(at,1.4))/.7,0.,1.);}
static P glowKept(const View& v,P at,P flat,double foot){
    const double cell=glowCell();if(!(cell>0)||foot*3>cell*8)return fromBelow(v,at,flat);
    const double a[3]={flat.x,flat.y,flat.z},p[3]={at.x,at.y,at.z};const int k=std::abs(a[0])>=std::abs(a[1])&&std::abs(a[0])>=std::abs(a[2])?0:std::abs(a[1])>=std::abs(a[2])?1:2,i=(k+1)%3,j=(k+2)%3;
    const int ni=int(std::lround(a[i]*256)),nj=int(std::lround(a[j]*256));double n[3];n[i]=ni/256.;n[j]=nj/256.;n[k]=std::copysign(std::sqrt(std::max(.05,1-n[i]*n[i]-n[j]*n[j])),a[k]);
    constexpr double layer=.02;const long d=std::lround((p[0]*n[0]+p[1]*n[1]+p[2]*n[2])/layer+.25);const P normal{n[0],n[1],n[2]};
    const uint64_t face=placeKey(v)^GlowNet::mix(uint64_t(d+(1l<<20))|uint64_t(ni+512)<<22|uint64_t(nj+512)<<33|uint64_t(k)<<44|uint64_t(a[k]<0)<<46);
    const double live=beside(v,at);if(live>=1)return fromBelow(v,at,flat);
    const P kept=glowMixed(face,p[i],p[j],foot,[&](double x,double y){double q[3];q[i]=x;q[j]=y;q[k]=(d*layer-n[i]*x-n[j]*y)/n[k];View still=v;if(still.forms->firm)still.forms=still.forms->firm;return fromBelow(still,{q[0],q[1],q[2]},normal);},[&]{return fromBelow(v,at,flat);});
    return live>0?kept*(1-live)+fromBelow(v,at,flat)*live:kept;
}
// The same on ground that is a form (cooled lava): a net over x and z. PERI_ROCK_GLOWGROUND=1.
static P glowGround(const View& v,const Form& g,P at,P flat,double foot){
    const double cell=glowCell();static const bool on=number("PERI_ROCK_GLOWGROUND",0)>0;P a,n;if(!on||!(cell>0)||foot*3>cell*8||!g.ground(at.x,at.z,a,n))return fromBelow(v,at,flat);
    const double rim=2*std::max(cell,foot*6),live=beside(v,at);if(live>=1)return fromBelow(v,at,flat);for(double x:{-rim,rim})for(double z:{-rim,rim})if(!g.ground(at.x+x,at.z+z,a,n))return fromBelow(v,at,flat);      // at the rim of the form a point of the net would have no ground of its own
    const P kept=glowMixed(placeKey(v)^0x5b1d6f7c3a2e9481ull,at.x,at.z,foot,[&](double x,double z){P q=at,m=flat;g.ground(x,z,q,m);View still=v;if(still.forms->firm)still.forms=still.forms->firm;return fromBelow(still,q,m);},[&]{return fromBelow(v,at,flat);});
    return live>0?kept*(1-live)+fromBelow(v,at,flat)*live:kept;
}
unsigned trace(const View& v,const Rays& r_,int lanes,Hits& out){
    unsigned all=0;const Forest& f=v.at.kit.lib.f;Rays bare;if(v.test&2){bare=r_;for(int i=0;i<lanes;++i)if(bare.far[i]>.05f)bare.far[i]=1e6f;}const Rays& r=v.test&2?bare:r_;      // test 2: as if the engine's land were not there
    const peri::civ::SkyStore* store=v.kept?v.kept->store.get():nullptr;unsigned later=0;alignas(64) float at[3][most]{},up[3][most]{},away_[most]{};
    for(int i=0;i<lanes;++i){
        const P world{r.d[0][i],r.d[1][i],r.d[2][i]};
        if(v.probe&&r.far[i]<1e5f){static std::mutex one;const P q=v.at.origin+v.at.outside(v.eye)+world*double(r.far[i]);std::lock_guard<std::mutex> hold(one);std::fprintf(v.probe,"%.3f %.3f %.3f %.3f\n",q.x,q.y,q.z,double(r.far[i]*r.pixel[i]));}
        // Land at the lens itself: the eye stands lower than the engine's uncut land. In a cut lane or a hall we look on, anywhere else it is land.
        const bool under=!(r.far[i]>.05f);if(under){if(!(r.far[i]>=0))continue;double over=-1e9;const double y=v.at.cut(v.eye.x,v.eye.z,&over);if(!(v.eye.y>y-.05&&v.eye.y<over)&&!v.at.hollows.at(v.eye))continue;}
        P d=v.at.inside(world);int px_=-1,py_=-1;      // the pixel, when this ray goes through its middle
        if(Kept::once()&&v.kept&&!under){const double z=d.dot(v.ahead);if(z>0){const double a=d.dot(v.right)/z*v.scale+v.w*.5,b=d.dot(v.over)/z*v.scale+v.h*.5;const int x=int(std::floor(a)),y=int(std::floor(b));
            if(x>=0&&y>=0&&x<v.kept->w&&y<v.kept->h&&std::abs(a-x-.5)<.02&&std::abs(b-y-.5)<.02){px_=x;py_=y;d=(v.ahead+v.right*((x+.5-v.w*.5)/v.scale)+v.over*((y+.5-v.h*.5)/v.scale)).unit();}}}
        Found h;h.t=r.far[i];double lift=0;bool found,own=false;FormHit form;const Hollow* hall=nullptr;
        {Span s{spent.hit};++spent.rays;if(px_<0)found=f.trace(v.at.root,v.eye,d,.02,h);else{Found w;w.t=longest();found=wallAt(v,px_,py_,d,w)&&w.t<h.t;if(found)h=w;}
            if(!v.at.cuts.empty()&&r.far[i]<1e9f&&60>.5*r.far[i]*r.pixel[i]&&!found){          // the engine's land covers a way here: look through it, but only down to the paving
                const P p=v.eye+d*double(r.far[i]);double over=-1e9;const double y=v.at.cut(p.x,p.z,&over);
                if(p.y>y-.05&&p.y<over){
                    double leave=r.far[i];while(leave<r.far[i]+(under?600:60)){const P q=v.eye+d*leave;if(v.at.cut(q.x,q.z)>1e8)break;leave+=under?std::max(.2,.01*leave):.2;}
                    Found g;g.t=leave+.6;if(f.trace(v.at.root,v.eye,d,std::max(.02,r.far[i]-.05),g)){h=g;found=true;lift=std::max(0.,p.y-(v.eye+d*g.t).y);}
                }
            }
            if(!v.at.hollows.empty()&&!found&&r.far[i]<1e9f)if((hall=v.at.hollows.at(v.eye+d*double(r.far[i])))){      // the land here is the mouth of a hall: look on into it
                Found g;g.t=longest();const bool rock=v.at.hollows.rock(v.eye,d,double(r.far[i]),g,true);Found b;b.t=rock?g.t:double(r.far[i])+hall->front+hall->deep;
                if(f.trace(v.at.root,v.eye,d,std::max(.02,r.far[i]-.05),b)){h=b;found=true;}else if(rock){h=g;found=true;}else hall=nullptr;
            }
            const auto met=[&]{const double far=found?h.t:under?0.:double(r.far[i]);
                if(px_>=0){const double wide=d.dot(v.ahead)/v.scale;if(std::abs(r.pixel[i]-wide)<1e-3*wide)return meetEyed(v,px_,py_,d,far,wide,form);}
                return meet(v,v.eye,d,.02,far,r.pixel[i],form);};
            if(!v.forms->empty()&&met()){own=found=true;lift=0;if(form.t<r.far[i])hall=nullptr;h.t=form.t;h.n=form.flat;}}
        if(!found)continue;++spent.hits;
        double closed=0;                                            // the seam between two pieces of a way is no slot: what lies in it is lit as if level with the paving
        const double t=h.t,px=t*r.pixel[i]/std::max(.15,std::abs(h.n.dot(d)));Surface s;wall::Cause cause;way::Ground paved;bool onWay=false,thin=false;const Solid* plate=nullptr;P spot;Drape veil;Piece piece;
        P flat=h.n;if(flat.dot(d)>0)flat=flat*-1.;
        if(own){s.colour=form.colour;s.rough=form.rough;s.metal=form.metal;}
        else if(v.at.standIn(h.what)){s=grey(h.ln.unit());s.colour={.9,.05,.45};}
        else if(plain())s=grey(h.ln.unit());
        else{                                                       // land under the wall is not known here: damp and splashes only above our own bodies
            Span whole{spent.skin};++spent.skins;
            const Stored* means=stored();const double fine=std::max(t*r.pixel[i],px/6);const bool close=!means||wall::Means::details(fine);
            if(close){Span part{spent.cause};cause=wall::causes(v.eye+d*t,flat,{0,1,0},px,[&](P o,P way,double far){Found w;w.t=far;return v.at.trace(o,way,1e-3,w)?w.t:far;});}
            cause.house=homeOf(h);if(means)cause.stored(&means->onWall,v.at.above(v.eye+d*t));
            if(close){Span part{spent.shade};cause.shade=wall::shaded(flat,{0,1,0},v.at.inside({0,1,0}).unit());}
            if(h.mat==Slab&&h.what)if(const Place::Paved* g=v.at.ground(h.what)){paved=g->g;if(means)paved.far=&means->onWay;paved.shade=std::clamp(1-flat.dot(v.at.inside({0,1,0}).unit()),0.,1.)*.5;onWay=true;      // shade: a stand-in, no neighbours counted
                if(g->as>=0){plate=&f.part[v.at.root].solid[size_t(g->as)];g=v.at.ground(plate);h.ln=plate->v;}else plate=h.what;
                spot=h.local+plate->u*g->phase;
                if(!paved.stairs&&plate==h.what){const Solid& q=*h.what;const bool end=std::abs(h.ln.dot(q.v))<.5;if(!end&&v.at.beneath.count(int(&q-v.at.kit.lib.f.part[v.at.root].solid.data())))closed=.034;else if(end&&std::abs(h.ln.dot(q.u))>.5&&q.h.y-(h.local-q.c).dot(q.v)<.035){closed=.035;h.ln=flat=q.v;}}}
            thin=!onWay&&drape(h,px,veil);
            if(!thin&&!onWay)piece=pieceOf(h);
            if(means)piece.use.far=&means->onMetal;
            const auto skin=[&](P add,double wide){return piece.isWood?wood::surface(piece.body,h.local+add,h.ln.unit(),wide,h.key,weather):piece.isMetal?metal::surface(piece.body,h.local+add,h.ln.unit(),wide,h.key,weather,piece.use):onWay?way::surface(*plate,spot+add,h.ln.unit(),wide,h.key,weather,paved):wall::surface(ofStone(h.mat),h.local+add,h.ln.unit(),wide,h.key,weather,cause);};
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
        if(!own&&!thin){ofWorld(h.mat,s);wornStone(h.mat,v.eye+d*t,flat,px,s);limed(v,h.mat,homeOf(h),v.eye+d*t,flat,px,s);}
        // Windows: the room behind the pane. Units there: cd/m2, and cd/m2 per lux. In ours 1 = 250 lux = 250/pi cd/m2, so per lux becomes times pi.
        Inside room;bool pane=false;
        if(!own&&!plain()&&(h.mat==Pane||h.mat==Shopfront||h.mat==Workpane)){
            Found look=h;room=rooms().look(look,px,v.hour,v.sun);pane=room.glass;
            if(pane&&h.what&&h.what->s[7]==2){s.colour={0,0,0};s.metal=0;s.rough=1;}      // an open door: the room, no glass
            else if(pane){s.colour={.08,.08,.08};s.metal=1;s.rough=.03;}      // two faces of clear glass mirror .08 straight on; no matt part
            else s=wall::surface(Dark,h.local,h.ln.unit(),px,h.key,weather,cause);      // bars and frames
        }
        P n=own?form.normal:(h.ax[0]*s.normal.x+h.ax[1]*s.normal.y+h.ax[2]*s.normal.z).unit();if(n.dot(d)>0)n=flat;
        const P p=v.eye+d*t,from=p+flat*(.004+closed+1e-9*t);                      // the hit is 64 bit: no more lift with distance, or contact shadows vanish in binoculars
        const auto put=[&](float (&to)[3][most],P q){to[0][i]=float(q.x);to[1][i]=float(q.y);to[2][i]=float(q.z);};
        const double burning=!own&&h.mat==Lamp?(dark(v)||(h.what&&h.what->s[7]>0)?1:v.forms->burning.empty()?0:[&]{const int i=v.at.lampOf(v.eye+d*t);return i<0?0.:double(v.forms->burning[size_t(i)]);}()):0;
        if(burning>0){own=true;form.glow=v.at.tint(p,h.what?std::max({h.what->h.x,h.what->h.y,h.what->h.z}):0,h.what?h.what->s[5]:0)*(Place::shining*M_PI/250*burning*(h.what&&h.what->s[5]>0?.045:1));      // a flame behind glass: the glass is seen in its colour, not burnt out to white
           if(h.what&&h.what->s[5]==1){      // a flame, not a disc: deep amber glass at the rim, a pale tongue in the middle, narrower towards its tip. Only how the lamp itself looks: the light it throws stays
               const P e=h.local-h.what->c;const double up=e.dot(h.what->v)/h.what->h.y,mid=std::abs(h.ln.unit().dot(h.ld.unit())),slim=1-.55*std::clamp(.5+.5*up,0.,1.),core=std::exp(-std::pow((1-mid)/(.10*slim),2)*.5)*std::clamp(1.35-1.1*std::abs(up+.15),0.,1.);
               const P g=form.glow;form.glow={g.x*(.16+2.6*core),g.y*(.10+2.7*core),g.z*(.05+2.9*core)};}
                       else if(h.what&&h.what->s[5]==2){      // a furnace mouth: white-hot only deep in the middle, orange, then dull red where the bricks begin
                const P e=h.local-h.what->c;const double x=e.dot(h.what->u)/h.what->h.x,y=e.dot(h.what->v)/h.what->h.y,r=std::min(1.,std::hypot(x,y+.25)/1.15),k=std::pow(1-r,1.4);const P g=form.glow;form.glow={g.x*(.30+1.3*k),g.y*(.12+1.25*k),g.z*(.05+1.1*k)};}
            s.colour={.6,.6,.6};s.metal=0;}      // the body that gives the light
        put(out.flat,v.at.outside(flat));put(out.normal,v.at.outside(n));put(out.colour,s.colour);put(out.glow,own?form.glow:P{0,0,0});
        out.t[i]=float(t);out.rough[i]=!own&&h.mat==Snow&&snowMark()?1.5f:float(s.rough);out.metal[i]=float(s.metal);out.height[i]=float(p.y+v.at.zero);
        out.lift[i]=float(lift+(v.test&1?.5:0));                      // test 1: the land's own shadow asked for half a metre higher
        if(!(lift>0)&&(own||h.what))out.lift[i]=own?-0.f:-float(2*(h.what->h.x+h.what->h.y+h.what->h.z-std::min({h.what->h.x,h.what->h.y,h.what->h.z})-std::max({h.what->h.x,h.what->h.y,h.what->h.z})));      // people, vehicles, boats; how wide this piece is: takeOld in places.cpp hands it on
        if(hall)put(out.shift,v.at.outside(hall->at+hall->back({0,hall->tall/2,-hall->front-1})-p));
        if(pane){
            const double clear=1-(.08+.92*std::pow(1-std::min(1.,std::abs(n.dot(d))),5));put(out.glow,room.glow*(clear*M_PI/250));put(out.day,room.day*(clear*M_PI));
            for(int k=0;k<2;++k)if(room.sun[k].x+room.sun[k].y+room.sun[k].z>0){
                const P o=room.at[k]-h.local;put(out.sunIn[k],room.sun[k]*(clear*M_PI*disc(v,k,p+h.ax[0]*o.x+h.ax[1]*o.y+h.ax[2]*o.z+flat*.01,4)));
            }
        }
        {Span s_{spent.sun};
            out.main[i]=flat.dot(v.sun[0])>0?disc(v,0,from,v.rays):0.f;out.second[i]=flat.dot(v.sun[1])>0?disc(v,1,from,std::max(1,v.rays/2)):0.f;
            if(!own&&!plain()&&!thin&&!piece.isWood&&(!piece.isMetal||piece.use.as==metal::Ribbed))for(int k=0;k<2;++k)if(float& free=(k?out.second:out.main)[i];free>0){   // joints and ledges shade the wall they are part of
                const P s_=v.sun[k],in{s_.dot(h.ax[0]),s_.dot(h.ax[1]),s_.dot(h.ax[2])};
                free*=float(piece.isMetal?metal::lit(piece.body,h.local,h.ln.unit(),in,px,h.key,weather,piece.use):onWay&&v.test&4?1.:onWay?way::lit(*plate,spot,h.ln.unit(),in,px,weather,paved):wall::lit(ofStone(h.mat),h.local,h.ln.unit(),in,px,h.key,weather,cause));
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
            Gathered sky_;sky_.seen=1;sky_.toward=flat*(2/3.);if(store&&!own&&!hall){later|=1u<<i;const double q[3]={p.x,p.y,p.z},m[3]={flat.x,flat.y,flat.z};for(int c=0;c<3;++c)at[c][i]=float(q[c]),up[c][i]=float(m[c]);away_[i]=float(t);}else if(v.open)sky_=evened(v,d,p,flat,own);
            out.mirror[i]=float(sky_.seen);
            // Smooth things show the real street, not only the sky. Duller ones keep the mean over the half space.
            if(s.rough<.3){
                P away=(d-n*(2*n.dot(d))).unit();if(away.dot(flat)<.01)away=(away+flat*(.01-away.dot(flat))).unit();P sky{0,0,0},suns[2]{{0,0,0},{0,0,0}};
                out.mirror[i]=look(v,j1,j2,from,away,v.reach,r.pixel[i],0,sky,suns)?1.f:0.f;put(out.mirrorAround,sky);for(int k=0;k<2;++k)put(out.mirrorLit[k],suns[k]);
            }
            if(own&&form.pane){
                P g=form.paneN;if(g.dot(d)>0)g=g*-1.;const P at=v.eye+d*form.paneT+g*.004;P none{0,0,0},no[2]{{0,0,0},{0,0,0}};
                out.pane[i]=1;out.paneT[i]=float(form.paneT);put(out.paneN,v.at.outside(g));
                out.paneMain[i]=g.dot(v.sun[0])>0?disc(v,0,at,v.rays):0.f;out.paneSecond[i]=g.dot(v.sun[1])>0?disc(v,1,at,std::max(1,v.rays/2)):0.f;
                out.paneMirror[i]=look(v,j1,j2,at,(d-g*(2*g.dot(d))).unit(),v.reach,r.pixel[i],0,none,no)?1.f:0.f;       // a wall mirrored in this glass stays black for now
            }
            out.sky[i]=float(sky_.seen);
#ifdef CIV_HITS_TOWARD
            put(out.toward,v.at.outside(sky_.toward));
#endif
            if(thin){                                               // sky on the other face of a cloth
                const P other=p-flat*(veil.thick+.004);int free=0;for(int j=0;j<8;++j){const double b=.7854*j+.4+6.2831853*j2,r=std::sqrt((j+j1)/8),z=std::sqrt(1-r*r);free+=!blocked(v,other,flat*-z+side*(r*std::cos(b*3))+over*(r*std::sin(b*3)),40);}
                put(out.beyond,veil.r.through*(free/8.));
            }
            if(s.metal<1)for(int c=0;c<3;++c)out.glow[c][i]+=float((c==0?s.colour.x:c==1?s.colour.y:s.colour.z)*(1-s.metal)*sky_.lava[c]);
            put(out.around,sky_.around);for(int k=0;k<2;++k)put(out.bounce[k],sky_.back[k]);}
        if(s.metal<1&&!peri::civcitydraw::lakeLight().empty()){static const int only=int(number("PERI_ROCK_GLOWONLY",0));      // a count, never for a picture: 1 forms get none, 2 forms and what the net does not take get none, 3 nothing gets any
            const bool net=!own&&(onWay?h.ln.unit().size()>0&&(h.what->kind==Box||h.what->kind==Loft):broad(h));const P g=only==3||(only&&own)||(only==2&&!net)?P{0,0,0}:net?glowKept(v,v.eye+d*t,flat,t*r.pixel[i]):own&&form.still?glowGround(v,*form.still,v.eye+d*t,flat,t*r.pixel[i]):fromBelow(v,v.eye+d*t,flat);const double m=1-s.metal;out.glow[0][i]+=float(s.colour.x*m*g.x);out.glow[1][i]+=float(s.colour.y*m*g.y);out.glow[2][i]+=float(s.colour.z*m*g.z);}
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
        for(int i=0;i<lanes;++i)if(later>>i&1){out.sky[i]=sky[i];if(!(out.rough[i]<.3f))out.mirror[i]=sky[i];for(int c=0;c<3;++c){out.around[c][i]=round[c][i];for(int k=0;k<2;++k)out.bounce[k][c][i]=back[k][c][i];}}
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
        for(int k=0;k<2;++k)if(v.sun[k].y>-.05)to[k][i]=discLand(v,k,p,k?std::max(1,v.rays/2):v.rays);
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
bool air(const View& v,const Rays& r,int lanes,float add[3][most]){
#ifdef CIV_GLOW
    bool any=false;if(v.forms->airy.empty())return false;
    for(int i=0;i<lanes;++i){const P d=v.at.inside({r.d[0][i],r.d[1][i],r.d[2][i]});P sum{0,0,0};
        for(int k:v.forms->airy){const Posed& q=v.forms->all[size_t(k)];const P o=q.into(v.eye-q.at),w=q.into(d);sum=sum+dynamic_cast<const glow::Bright&>(*q.form).air(o,w,.02,r.far[i],r.pixel[i]);}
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
static void shadedTo(const View& v,const Probe& q,float radius,int count,float hidden[],double clear,float size=0);
void shaded(const View& v,const Probe& q,float radius,int count,float hidden[]){static const double clear=number("PERI_CIV_CLEAR",0)*.01;shadedTo(v,q,radius,count,hidden,clear);}      // CLEAR: a test only: what stands within so many cm of a lamp throws no shadow
static void shadedTo(const View& v,const Probe& q,float radius,int count,float hidden[],double clear,float size){
    for(int i=0;i<count;++i){
        hidden[i]=0;if(!(q.far[i]>.002f))continue;
        const P o{q.o[0][i],q.o[1][i],q.o[2][i]},d{q.d[0][i],q.d[1][i],q.d[2][i]},a=(std::abs(d.y)<.9?P{0,1,0}:P{1,0,0}).cross(d).unit(),b=d.cross(a);const double far=q.far[i];
        const auto shut=[&](double r,double turn){const P to=d*far+a*(r*std::cos(turn))+b*(r*std::sin(turn));const double l=to.size();const P u=to*(1/l);const double off=size>0?std::max(clear,cageOf(u,size)):clear;return l>off&&blocked(v,o,u,l-off);};
        int n=0;for(int j=0;j<6;++j)n+=shut(radius*.95,1.0471976*j+.3);const bool middle=shut(0,0);      // rim and middle first: most points see all of it or nothing
        if((n==0&&!middle)||(n==6&&middle)){hidden[i]=middle;continue;}
        n=0;for(int j=0;j<32;++j)n+=shut(radius*std::sqrt((j+.5)/32),2.399963*j);hidden[i]=n/32.f;
    }
}
// PERI_CIV_LAMPRAY=0: every ray through the whole tree, as before. PERI_CIV_LAMPTEST=1: both ways for every lamp, counts any difference (slow).
struct LampTest {std::atomic<long long> asked{0},wrong{0},hint{0};~LampTest(){if(asked)std::fprintf(stderr,"LAMPTEST: %lld lamps asked both ways, %lld answers differ, %lld settled by the remembered body\n",asked.load(),wrong.load(),hint.load());}};
static LampTest lampTest;
struct Laid {alignas(64) double x[8],y[8],z[8];void to(lampray::Rays8& r)const{std::memcpy(&r.x,x,64);std::memcpy(&r.y,y,64);std::memcpy(&r.z,z,64);}};      // eight rays as plain numbers, then into the registers in one go
void lampShade(const View& v,const Probe& q,float radius,int count,const float live_[],int lamp,float hidden[]){
    // Until this function came, the picture code asked shaded() for every lamp of this place: a whole disc, however weak the lamp. That stays so, or a hundredth of all pixels changes at night.
    // PERI_CIV_LAMPONE=1: weak lamps by a single ray, as the gorge city does.
    static const bool single=number("PERI_CIV_LAMPONE",0)!=0;float live[most];for(int i=0;i<count;++i)live[i]=single?live_[i]:live_[i]>0?1.f:0.f;
    static const bool fast=number("PERI_CIV_LAMPRAY",0)!=0&&number("PERI_CIV_CLEAR",0)==0,test=number("PERI_CIV_LAMPTEST",0)!=0;
    // `radius` is the same small ball for every lamp; how big this one really is, and so its cage, stands in the list. The number is a hint and is checked against where the rays go.
    float size=9;{int i=0;while(i<count&&!(q.far[i]>.002f))++i;if(i<count&&caged(.1f)){const double e[3]={q.o[0][i]+double(q.d[0][i])*q.far[i],q.o[1][i]+double(q.d[1][i])*q.far[i],q.o[2][i]+double(q.d[2][i])*q.far[i]};
        const auto is=[&](const LampSpot& l){return std::abs(l.at[0]-e[0])<.03&&std::abs(l.at[1]-e[1])<.03&&std::abs(l.at[2]-e[2])<.03;};const auto& all=v.forms->light;
        if(lamp>=0&&size_t(lamp)<all.size()&&is(all[size_t(lamp)]))size=all[size_t(lamp)].size;else if(const int k=v.at.lampOf({e[0],e[1],e[2]});k>=0&&is(v.at.lamps[size_t(k)]))size=v.at.lamps[size_t(k)].size;}}
    const bool cage=caged(size);static const double clear_=number("PERI_CIV_CLEAR",0)*.01;
    const auto old=[&](float* to){Probe w=q,s=q;bool full=false;for(int i=0;i<count;++i){if(live[i]>.75f){w.far[i]=0;full=true;}else{s.far[i]=0;if(!(live[i]>0))w.far[i]=0;}}
        if(full)shadedTo(v,s,radius,count,to,clear_,cage?size:0.f);else for(int i=0;i<count;++i)to[i]=0;Probe short_=w;if(cage)for(int i=0;i<count;++i)if(w.far[i]>0)short_.far[i]=float(std::max(0.,w.far[i]-cageOf({w.d[0][i],w.d[1][i],w.d[2][i]},size)));const unsigned bits=blocked(v,short_,count);for(int i=0;i<count;++i)if(w.far[i]>0)to[i]=bits>>i&1;};
    if(!fast){old(hidden);return;}
    struct Turn {double c[6],s[6],C[32],S[32],R[32];Turn(){for(int j=0;j<6;++j)c[j]=std::cos(1.0471976*j+.3),s[j]=std::sin(1.0471976*j+.3);for(int j=0;j<32;++j)C[j]=std::cos(2.399963*j),S[j]=std::sin(2.399963*j),R[j]=std::sqrt((j+.5)/32);}};
    static const Turn turn;const auto& f=v.at.kit.lib.f;auto& note=lampray::memory().of(&f,std::max(0,lamp));if(note.lamp!=lamp){note.lamp=lamp;note.body.what=nullptr;note.form=-1;}
    static const int grains=int(number("PERI_CIV_LAMPGRAIN",0));      // rays at the forms coarser than the lamp: 1 its middle, 2 its upper and lower rim, 3 three points of its rim. Do they disagree, a soft edge lies there and every ray is asked. which: 0 every form, 1 only those finer than the lamp, 2 only the coarser ones
    const auto coarse=[&](const Posed& e){const double g=e.form->coarseShadow();return g>0&&g>=radius;};
    const auto beyond=[&](P o,P d,double far,int which=0){                      // rock round the halls, and forms: ray by ray as before
        if(which<2&&!v.at.hollows.empty()){Found g;g.t=far;if(v.at.hollows.rock(o,d,1e-3,g))return true;}
        return !v.forms->empty()&&v.forms->walk(o,d,1e-3,far,[&](const Posed& e){if(which&&coarse(e)!=(which==2))return false;const P a=e.into(o-e.at),b=e.into(d);return e.near(a,b,1e-3,far)&&e.form->blocks(a,b,1e-3,far,0);});};
    // Forms may remember their last ray (the beds keep a horizon for rays close together), so they are asked in the old order: first all full discs, rim before middle, then the single rays.
#ifdef CIV_BEDFORGET
    if(test)beds::forget();
#endif
    for(int i=0;i<count;++i)hidden[i]=0;
#define LAMPCOUNT(n,k) ((void)0)
#define LAMPKIND(f,s) ((void)0)
    // 3: the moving forms are looked up once for eight rays; then each ray asks those it meets, in the order of beyond()
    constexpr int crowdMost=96;int seen[crowdMost];unsigned char asks[crowdMost];int near_=0;
    const auto rock=[&](P o,P d,double far){if(v.at.hollows.empty())return false;Found g;g.t=far;return v.at.hollows.rock(o,d,1e-3,g);};
    const auto rest=[&](int j,P o,P d,double far){if(near_<0)return beyond(o,d,far);if(rock(o,d,far))return true;for(int k=0;k<near_;++k)if(asks[k]>>j&1){const Posed& e=v.forms->all[size_t(seen[k])];if(e.form->blocks(e.into(o-e.at),e.into(d),1e-3,far,0))return true;}return false;};
    // PERI_CIV_LAMPFORM: the form that hid this lamp last is asked first, and forms made of solids answer eight rays in one go. Which rays are shut does not depend on the order.
    static const bool together=lampray::formOn();LAMPCOUNT(calls,1);
    const auto formShut=[&](const Posed& e,const lampray::Rays8& o8,const lampray::Rays8& d8,const lampray::V8& far8,unsigned want){       // e.form->solids() is there
        lampray::Rays8 a8,b8;{Laid o_,d_,a_,b_;std::memcpy(o_.x,&o8.x,64);std::memcpy(o_.y,&o8.y,64);std::memcpy(o_.z,&o8.z,64);std::memcpy(d_.x,&d8.x,64);std::memcpy(d_.y,&d8.y,64);std::memcpy(d_.z,&d8.z,64);for(int j=0;j<8;++j){const P a=e.into(P{o_.x[j],o_.y[j],o_.z[j]}-e.at),b=e.into(P{d_.x[j],d_.y[j],d_.z[j]});a_.x[j]=a.x;a_.y[j]=a.y;a_.z[j]=a.z;b_.x[j]=b.x;b_.y[j]=b.y;b_.z[j]=b.z;}a_.to(a8);b_.to(b8);}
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
            {Laid a_,b_;alignas(64) double l_[8];for(int j=0;j<8;++j){const int i=g+(j<most_?j:0);a_.x[j]=q.o[0][i];a_.y[j]=q.o[1][i];a_.z[j]=q.o[2][i];b_.x[j]=q.d[0][i];b_.y[j]=q.d[1][i];b_.z[j]=q.d[2][i];l_[j]=cage?std::max(.002,q.far[i]-cageOf({q.d[0][i],q.d[1][i],q.d[2][i]},size)):double(q.far[i]);if(j<most_&&live[i]>0&&q.far[i]>.002f&&!(live[i]>.75f))want|=1u<<j;}a_.to(o8);b_.to(d8);std::memcpy(&far8,l_,64);}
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
        lampray::Cone cone(f);P way[lampray::RAYS],a,b;const auto aim=[&](double r,double c,double s,double& l){const P to=d*far+a*(r*c)+b*(r*s);l=to.size();const P u=to*(1/l);l=std::max(.002,l-(cage?cageOf(u,size):0.));return u;};
        if(one){cone.rays=1;way[0]=d;cone.far[0]=std::max(.002,far-(cage?cageOf(d,size):0.));}      // as blocked(): the direction as it came
        else{a=(std::abs(d.y)<.9?P{0,1,0}:P{1,0,0}).cross(d).unit();b=d.cross(a);cone.rays=7;cone.list=true;way[0]=aim(0,1,0,cone.far[0]);for(int j=0;j<6;++j)way[j+1]=aim(radius*.95,turn.c[j],turn.s[j],cone.far[j+1]);}
        if(wide>0&&!one){
            const auto& W=lampray::Wide::get();lampray::Rays8 rays;lampray::V8 far8;{Laid a_;alignas(64) double l_[8];for(int j=0;j<8;++j){const int k=j<7?j:0;a_.x[j]=way[k].x;a_.y[j]=way[k].y;a_.z[j]=way[k].z;l_[j]=cone.far[k];}a_.to(rays);std::memcpy(&far8,l_,64);}
            unsigned shut=0;bool known=false,over=false,deeper=false;int count_=0;W.disc(f,v.at.root,o,rays,far8,radius*1.001+1e-6,note.body,cone.found,count_,shut,known,over,deeper);if(known&&test)++lampTest.hint;
            if(deeper){hidden[i]=-1;continue;}
            const auto all8=[&](P e){lampray::Rays8 to;to.x=lampray::same8(e.x);to.y=lampray::same8(e.y);to.z=lampray::same8(e.z);return to;};LAMPCOUNT(discs,1);
            if(together){if(127&~shut)shut|=crowdShut(all8(o),rays,far8,127&~shut,1);}
            else{near_=wide>2?lampray::crowd8(*v.forms,o,rays,far8,127&~shut,seen,asks,crowdMost):-1;for(int n=1;n<=7;++n){const int j=n%7;if(!(shut>>j&1)&&rest(j,o,way[j],cone.far[j]))shut|=1u<<j;}}
            if(shut==0||shut==127){hidden[i]=float(shut&1);continue;}
            int n=0;for(int g=0;g<32;g+=8){P to[8];double l[8];{Laid a_;for(int j=0;j<8;++j){to[j]=aim(radius*turn.R[g+j],turn.C[g+j],turn.S[g+j],l[j]);a_.x[j]=to[j].x;a_.y[j]=to[j].y;a_.z[j]=to[j].z;}a_.to(rays);std::memcpy(&far8,l,64);}
                bool deep_=false;const unsigned s=over?(together?W.many(f,v.at.root,all8(o),rays,far8,255,note.body,deep_):0u):W.edge(cone.found,count_,o,rays,far8);if(together&&!deep_){n+=__builtin_popcount(s|(s==255?0u:crowdShut(all8(o),rays,far8,255&~s,0)));continue;}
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
#undef LAMPCOUNT
#undef LAMPKIND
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
