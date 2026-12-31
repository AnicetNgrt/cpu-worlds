#include <malloc.h>
#include <type_traits>
#include <cstring>
#include <array>
// The new city behind civ-city.hpp: houses of the kit (civ/structure/house_at.hpp), streets, rays. Compiled on its own.
//   PERI_CIV_PLACE   text written by eng.py from the plan's starter.json; must exist when PERI_CIV=1
//   PERI_CIV_OPEN=n  rays for the visible share of the sky, usual 6     PERI_CIV_SUN=n  rays across the main sun's disc, usual 4
//   PERI_CIV_PROBE=f appends where the engine's land was hit (metres from the planet's centre), to compare heights
#include "civ-city.hpp"
#include "civ-points.hpp"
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
#include <typeinfo>
#include <map>
#include <string>
#include <map>
#include <unordered_map>
#include "civ-form.hpp"
#include "civ-thin.hpp"                                          // PERI_CIV_THIN=1: far-off cables and ribs as unbroken lines
#include "civ-lampray.hpp"
#include "civ-widetree.hpp"
#include "civ-sunlist.hpp"                                         // shadowkeep: PERI_CIV_SUNLIST=1
#include "civ-closed.hpp"                                          // shadowkeep: PERI_CIV_CLOSED=1, 2, 3
#include "civ-ahead.hpp"
#include "civ-clock.hpp"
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
#include "civ/structure/farglow.hpp"                              // lamps and windows finer than a pixel
#include "civ/sea/sea.hpp"                                          // the ocean capital: `sea RECORD SEED` in the extra file
#include "civ/coast/harbour.hpp"                                          // the ocean capital: `sea RECORD SEED` in the extra file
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
    std::vector<Posed> all;std::vector<Node> node;std::vector<LampSpot> light;std::vector<int> airy;      // light: every lamp that is on in this picture; airy: forms that glow in the air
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
    widetree::Tree eight;                                                  // the same boxes, eight to a node: PERI_CIV_WIDE=1
    void close(){if(all.empty())return;split(0,int(all.size()));if(widetree::on()){eight.clear();for(size_t i=0;i<all.size();++i){const Box3 b=around(all[i]);eight.add(int(i),b.lo,b.hi);}eight.close();}}
    bool empty()const{return all.empty();}
    // use(form) for every form whose box may be met; it may shorten far, and ends the walk by returning true.
    template<class Use> bool walk(P o,P d,double from,const double& far,Use use)const{
        if(all.empty())return false;if(eight.ready()&&widetree::Tree::fits(o))return eight.walk(o,d,from,far,[&](int i){return use(all[size_t(i)]);});const auto inv=[](double e){return 1/(std::abs(e)<1e-14?1e-14:e);};const double ix=inv(d.x),iy=inv(d.y),iz=inv(d.z);int st[64],n=0;st[n++]=0;
        while(n){
            const Node& c=node[st[--n]];const double ax=(c.lo.x-o.x)*ix,bx=(c.hi.x-o.x)*ix,ay=(c.lo.y-o.y)*iy,by=(c.hi.y-o.y)*iy,az=(c.lo.z-o.z)*iz,bz=(c.hi.z-o.z)*iz;
            if(std::max({std::min(ax,bx),std::min(ay,by),std::min(az,bz),from})>std::min({std::max(ax,bx),std::max(ay,by),std::max(az,bz),far}))continue;
            if(c.b>=0){st[n++]=c.a;st[n++]=c.b;continue;}
            for(int i=c.a;i<c.a-c.b;++i)if(use(all[i]))return true;
        }
        return false;
    }
};
#include "near-lamps.hpp"
struct Place {
    std::vector<Wish> wishes;Hollows hollows;                      // hollows: halls carved into the land's rock, see civ-hollow.hpp
    int boxFrom=0,boxTo=0;                                        // PERI_CIV_BOXES=2: these solids of the town's own part are stand-ins, drawn pink
    bool standIn(const Solid* s)const{const auto& all=kit.lib.f.part[root].solid;return boxTo>boxFrom&&s&&s>=all.data()+boxFrom&&s<all.data()+boxTo;}
    // EVERY ray that asks for something of ours goes through here: bodies of the kit, and the rock round our halls.
    bool trace(P o,P d,double from,Found& h,bool any=false)const{
        const bool hit=kit.lib.f.trace(root,o,d,from,h,any);if(hollows.empty()||(hit&&any))return hit;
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
    struct Bulb {P at,glow;double r,wide;size_t lamp;};std::vector<Bulb> bulbs;struct Twig {P mid;double r;int a,b,left,right;};std::vector<Twig> twigs;      // light agent: every glowing body for PERI_CIV_POINTS. r: a ball around it, wide: its longest half axis, lamp: its place in `lamps`
    std::vector<More> more;std::vector<LampSpot> lamps;                  // from PERI_CIV_EXTRA: `lot` per house in the order of place.txt, `lamp` per street lamp
    static constexpr double shining=2500;                               // cd/m2 of a lamp's body, a70b2d80e634ea75e allows 100 to 3000; its light follows from its size
    // Colour and strength of a lamp by kind (large hoods in the street are alike, small ones at houses differ) and age (old ones up to a quarter weaker and redder).
    // Smooth in the planet's own coordinates: the same lamp has the same colour in every picture, wherever that picture's middle lies.
    // Lamps with a use of their own (Solid::s[7]): 1 living, warm; 2 squares and market, neutral; 3 workshops and docks, cold white; 4 to 7 signs: red, amber, green, blue. 0: the old mixture by place. Light colours, luminance 1.
    static int useOf(const Solid& s){return s.kind==Box||s.kind==Oval?std::clamp(int(s.s[7]+.5),0,7):0;}
    static P colourOf(int use){static constexpr double c[8][3]={{1,.69,.39},{1,.64,.31},{1,.70,.41},{1,.93,.84},{1,.17,.10},{1,.52,.08},{.22,1,.42},{.22,.50,1}};const double* q=c[use];const double y=.2126*q[0]+.7152*q[1]+.0722*q[2];return {q[0]/y,q[1]/y,q[2]/y};}
    P tint(P local,double size,int use=0)const{
        if(use)return colourOf(use)*.875;
        const P q=origin+outside(local);const auto wave=[&](double a,double b,double c,double long_){return .5+.5*std::sin((q.x*a+q.y*b+q.z*c)/long_);};
        const double kind=.5*wave(.61,.33,.72,1.9)+.5*wave(-.42,.81,.41,3.1),age=wave(.27,-.55,.79,2.3);const P a=size>.13?P{1,.69,.39}:P{1,.60,.29},b=size>.13?P{1,.75,.46}:P{1,.82,.64};
        P c=a+(b-a)*kind;c={c.x,c.y*(1-.06*age),c.z*(1-.14*age)};return c*((1-.25*age)/(.2126*c.x+.7152*c.y+.0722*c.z));
    }
    // Every bed within `reach` metres of the shore square, in the axes of place.txt: x y z  ux uz  half length, half width  soil headroom water care. x y z: middle of the soil surface; u: the longer axis.
    void bedList(const char* to,double reach)const{std::FILE* out=std::fopen(to,"w");if(!out)return;const auto& all=kit.lib.f.part;int n=0;std::fprintf(out,"# x y z  ux uz  halfLength halfWidth  soil headroom water care\n");
        const auto walk=[&](const auto& me,int k,P at,P u,P v,P w,int deep)->void{const Part& q=all[size_t(k)];const P m=(q.box.lo+q.box.hi)*.5,h=(q.box.hi-q.box.lo)*.5,c=at+u*m.x+v*m.y+w*m.z;if((c-seaEye).size()>reach+(u*h.x).size()+(v*h.y).size()+(w*h.z).size())return;const auto turn=[&](P e){return u*e.x+v*e.y+w*e.z;};
            for(const Bed& b:q.bed)if(!b.bare){const P s=at+turn(b.at);if((s-seaEye).size()>reach)continue;P a=turn(b.u),e=turn(b.w);double l=b.hx*a.size(),d=b.hz*e.size();if(l<d){std::swap(l,d);std::swap(a,e);}a=a.unit();std::fprintf(out,"%.3f %.3f %.3f  %.6f %.6f  %.3f %.3f  %.2f %.1f %.2f %.2f\n",s.x,s.y,s.z,a.x,a.z,l,d,b.soil,b.headroom,double(b.water),double(b.care));++n;}
            if(deep<14)for(const Copy& c_:q.copy)me(me,c_.part,at+turn(c_.at),turn(c_.u*c_.sx),turn(c_.v*c_.sy),turn(c_.w*c_.sz),deep+1);};walk(walk,root,{0,0,0},{1,0,0},{0,1,0},{0,0,1},0);std::fclose(out);std::fprintf(stderr,"PERI_CIV: %d beds within %.0f m of the square written\n",n,reach);}
    static inline P seaEye;static constexpr double seaLamps=450;      // sea: lamps are listed only round the first picture's eye, STAND-IN until the light agent's store per quarter exists
    static bool reaches(const Box3& q,P at,P u,P v,P w){const P m=(q.lo+q.hi)*.5,h=(q.hi-q.lo)*.5,c=at+u*m.x+v*m.y+w*m.z;return (c-seaEye).size()<seaLamps+h.x*u.size()+h.y*v.size()+h.z*w.size();}
    static void glowing_(Place&);std::shared_ptr<const NearLamps> nearLamps;std::shared_ptr<const struct Beside> beside;civ::farglow::Tree glows;                                         // PERI_CIV_FARGLOW
    static constexpr double smallLamp=1;                              // metres of half axis: larger bodies stay bodies at every distance
    std::vector<char> lit;                                            // per stored part: a lamp in it or somewhere below it
    void markLamps(){
        const auto& all=kit.lib.f.part;lit.assign(all.size(),0);
        for(bool more=true;more;){more=false;for(size_t i=0;i<all.size();++i)if(!lit[i]){bool on=false;for(const Solid& s:all[i].solid)if(s.mat==Lamp){on=true;break;}if(!on)for(const Copy& c:all[i].copy)if(lit[size_t(c.part)]){on=true;break;}if(on){lit[i]=1;more=true;}}}
    }
    void lampsOf(int which,P at,P u,P v,P w,int deep=0){                 // every glowing body of the kit, wherever it hangs
        const Part& q=kit.lib.f.part[size_t(which)];
        for(const Solid& s:q.solid)if(s.mat==Lamp){
            const double k=std::cbrt(u.size()*v.size()*w.size()),a=s.h.x*k,b=s.h.y*k,c=s.h.z*k;
            const double area=s.kind==Oval?4*M_PI*std::pow((std::pow(a*b,1.6)+std::pow(a*c,1.6)+std::pow(b*c,1.6))/3,1/1.6):8*(a*b+a*c+b*c);
            const P p=at+u*s.c.x+v*s.c.y+w*s.c.z,power=tint(p,std::max({s.h.x,s.h.y,s.h.z}),useOf(s))*(M_PI*shining*area/(4*M_PI)/250);
            lamps.push_back({{float(p.x),float(p.y),float(p.z)},{float(power.x),float(power.y),float(power.z)},float(std::max({a,b,c}))});
            bulbs.push_back({p,tint(p,std::max({s.h.x,s.h.y,s.h.z}),useOf(s))*(shining*M_PI/250),s.kind==Oval?std::max({a,b,c}):std::sqrt(a*a+b*b+c*c),std::max({s.h.x,s.h.y,s.h.z}),lamps.size()-1});
            // Under a hood (Houses2::hood: body .85 r, r, .85 r; opening 2 r wide, .35 r below the middle) the metal inside sends light down too.
            // It catches .59 of the body's light; dark bronze returns about .12 of that, a quarter meets the body again: .2 of the body's own strength straight down. White enamel would give over 1.
            if(s.kind==Oval&&s.h.x==s.h.z&&std::abs(s.h.x-.85*s.h.y)<1e-6){
                const P down=v.unit()*-1.,o=p+down*(.35*b);LampSpot l{{float(o.x),float(o.y),float(o.z)},{float(power.x*.2),float(power.y*.2),float(power.z*.2)},float(1.9*b)};
                l.aim[0]=float(down.x);l.aim[1]=float(down.y);l.aim[2]=float(down.z);l.edge=0;l.full=1;l.reach=12;lamps.push_back(l);
            }
        }
        if(deep<12)for(const Copy& c:q.copy)if(lit[size_t(c.part)]){const auto turn=[&](P e){return u*e.x+v*e.y+w*e.z;};if(seaCity&&!reaches(kit.lib.f.part[size_t(c.part)].box,at+turn(c.at),turn(c.u*c.sx),turn(c.v*c.sy),turn(c.w*c.sz)))continue;lampsOf(c.part,at+turn(c.at),turn(c.u*c.sx),turn(c.v*c.sy),turn(c.w*c.sz),deep+1);}
    }
    int twig(int a,int b){                                          // light agent: halves along the longest side, down to single lamps; order in `bulbs` follows the tree
        const int at=int(twigs.size());twigs.push_back({});P lo=bulbs[size_t(a)].at,hi=lo;for(int i=a;i<b;++i){const P q=bulbs[size_t(i)].at;lo={std::min(lo.x,q.x),std::min(lo.y,q.y),std::min(lo.z,q.z)};hi={std::max(hi.x,q.x),std::max(hi.y,q.y),std::max(hi.z,q.z)};}
        const P mid=(lo+hi)*.5,size=hi-lo;double r=0;for(int i=a;i<b;++i)r=std::max(r,(bulbs[size_t(i)].at-mid).size());int left=-1,right=-1;
        if(b-a>1){
            const int m=(a+b)/2,axis=size.x>=size.y&&size.x>=size.z?0:size.y>=size.z?1:2;const auto of=[&](const Bulb& q){return axis==0?q.at.x:axis==1?q.at.y:q.at.z;};
            std::nth_element(bulbs.begin()+a,bulbs.begin()+m,bulbs.begin()+b,[&](const Bulb& p,const Bulb& q){return of(p)<of(q)||(of(p)==of(q)&&p.lamp<q.lamp);});left=twig(a,m);right=twig(m,b);
        }
        twigs[size_t(at)]={mid,r,a,b,left,right};return at;
    }
    // A street lamp: post or wall bracket, arm, hood, and the glowing body under it.
    static void streetLamp(Build& b,P foot,P to,double high,bool post){
        const P top=foot+P{0,high,0},tip=top+to*.6;if(post){b.rod(foot-P{0,.3,0},top,.045,Dark);b.rod(foot-P{0,.1,0},foot+P{0,.35,0},.08,Dark);}
        b.rod(top-(post?P{0,.02,0}:to*.05),tip,.025,Dark);b.rod(top-P{0,.45,0}+(post?P{0,0,0}:to*.0),top+to*.35,.015,Dark);b.rod(tip,tip-P{0,.12,0},.015,Dark);Houses2::hood(b,tip-P{0,.38,0},.14);
    }
    std::shared_ptr<const Form> thin;int seaPart=-1;      // PERI_CIV_THIN; seaPart: the ocean city's own part, hung into the place without a turn
    bool seaCity=false;double skyFar=40;                           // sea: bodies of kilometres hide the sky over kilometres; houses keep 40 m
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
        // The people of the place (.35 s each, only their own cells) are baked beside the building of the city. The loop below then only picks them up.
        struct Ahead {std::vector<std::pair<Make,unsigned>> list;std::atomic<size_t> next{0};std::vector<std::thread> crew;void end(){for(std::thread& t:crew)t.join();crew.clear();}~Ahead(){end();}} ahead;
        if(number("PERI_CIV_FORMSAHEAD",0)){
            if(std::FILE* g=std::fopen(name,"r")){char line[512],kind[32];double x,y,z,spin,seed;while(std::fgets(line,sizeof line,g))if(std::sscanf(line," form %31s%lf%lf%lf%lf%lf",kind,&x,&y,&z,&spin,&seed)==6)if(const Make m=people::maker(kind))ahead.list.push_back({m,unsigned(seed)});std::fclose(g);}
            const size_t hands=std::min<size_t>(ahead.list.size(),std::max(1u,std::min(4u,std::thread::hardware_concurrency()/2)));
            for(size_t i=0;i<hands;++i)ahead.crew.emplace_back([&ahead]{for(size_t k;(k=ahead.next++)<ahead.list.size();)ahead.list[k].first(ahead.list[k].second,0);});
        }
        struct Post {P at,to;double high;bool post;};std::vector<Post> posts;std::vector<End> ends;std::vector<Block> blocks;struct Grand {std::string name;P at;double spin;};std::vector<Grand> grand;
        if(const char* extra=std::getenv("PERI_CIV_EXTRA")){
            std::FILE* g=std::fopen(extra,"r");if(!g)stop(std::string("cannot open ")+extra);
            while(std::fscanf(g,"%31s",what)==1){
                double v[12];const std::string k=what;const auto read=[&](int n){for(int i=0;i<n;++i)if(std::fscanf(g,"%lf",v+i)!=1)stop("bad line "+k+" in "+extra);};
                if(k=="hollow"){read(12);if(!(v[5]>0&&v[6]>0&&v[7]>0&&v[9]>=0)||(v[8]>.5&&v[6]<v[5]/2))stop(std::string("bad size of a hollow in ")+extra);hollows.all.emplace_back(v);continue;}
                if(k=="stand"){read(8);continue;}if(k=="slab"){char to[64];if(std::fscanf(g,"%63s",to)!=1)stop(std::string("bad line slab in ")+extra);read(11);continue;}if(k=="coast"){char file[512];unsigned seed;if(std::fscanf(g,"%511s%u",file,&seed)!=2)stop(std::string("bad line coast in ")+extra);std::string where=file;if(where[0]!='/'){const std::string e=extra;const auto cut=e.rfind('/');if(cut!=std::string::npos)where=e.substr(0,cut+1)+where;}if(where.back()!='/')where+='/';Copy c;c.part=coast::make(kit,where,seed);c.u={1,0,0};c.v={0,1,0};c.w={0,0,1};all.copies.push_back(c);continue;}
                if(k=="sea"){char file[512];unsigned seed;if(std::fscanf(g,"%511s%u",file,&seed)!=2)stop(std::string("bad line sea in ")+extra);Copy c;std::string where=file;if(where[0]!='/'){const std::string e=extra;const auto cut=e.rfind('/');if(cut!=std::string::npos)where=e.substr(0,cut+1)+where;}c.part=seaPart=sea::make(kit,sea::record(where.c_str()),seed);c.u={1,0,0};c.v={0,1,0};c.w={0,0,1};all.copies.push_back(c);seaCity=true;skyFar=number("PERI_CIV_SEASKY",2500);continue;}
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
                const Make m=maker(kind);if(!m)stop(std::string("no form is called ")+kind);wishes.push_back({m,{v[0],v[1],v[2]},v[3],unsigned(v[4])});m(unsigned(v[4]),0);      // asked for once now: what it reads from disk is read before the first picture
            }else if(k=="cut"){read(8);cuts.push_back({v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7]});}
            else stop("unknown word "+k+" in "+name);
        }
        if(const char* crowd=std::getenv("PERI_CIV_PEOPLE");crowd&&*crowd){      // the people of the place, in a file of their own (people-maker.hpp)
            const std::string bad=people::read(crowd,[&](Make m,double x,double y,double z,double spin,unsigned seed){if(wishes.size()>=16384)stop("too many forms");wishes.push_back({m,{x,y,z},spin,seed});m(seed,0);});if(!bad.empty())stop(bad);}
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
        if(const char* q=std::getenv("PERI_SEA_EYE"))std::sscanf(q,"%lf:%lf:%lf",&seaEye.x,&seaEye.y,&seaEye.z);else if(seaCity)seaEye={5593755.578137,6092246.799845,-5634747.040724};      // the square of the arrival island (record.txt, seed 1): the same for every player and every machine, not where the first camera stood
        seaEye=inside(seaEye-origin);const auto since=[&]{return std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();};
        const double t0=since();root=kit.lib.f.add(all.take());const double t1=since();shut.make(kit,root);const double t2=since();markLamps();const double t3=since();lampsOf(root,{0,0,0},{1,0,0},{0,1,0},{0,0,1});if(!bulbs.empty()&&!seaCity)twig(0,int(bulbs.size()));const double t4=since();if(seaPart>=0&&number("PERI_CIV_THIN",0)){auto bars=std::make_shared<ThinBars>(kit.lib.f.part[size_t(seaPart)].solid);std::fprintf(stderr,"PERI_CIV: %zu pieces of round bar that keep their line from afar\n",bars->bar.size());thin=std::move(bars);}box=kit.lib.f.part[root].box;
        std::fprintf(stderr,"PERI_CIV made in steps: before the root %.2f s, root added %.2f, closed houses %.2f, lamp marks %.2f, lamps %.2f\n",t0,t1-t0,t2-t1,t3-t2,t4-t3);
        std::fprintf(stderr,"PERI_CIV: %d houses, %.0f bodies shown, %zu lamps, %zu of them street lamps, box %.1f %.1f %.1f to %.1f %.1f %.1f\n",houses,kit.lib.f.shown(root),lamps.size(),posts.size(),box.lo.x,box.lo.y,box.lo.z,box.hi.x,box.hi.y,box.hi.z);
        double bytes=0;for(const Part& q:kit.lib.f.part)bytes+=double(q.solid.size()*sizeof(Solid)+q.copy.size()*sizeof(Copy)+q.two.size()*sizeof(Part::Node)+q.wide.size()*sizeof(Part::Wide)+q.order.size()*4);
        std::fprintf(stderr,"PERI_CIV: %zu stored parts, %.1f MB, of these %.1f MB for the town's %zu copies; made in %.2f s\n",kit.lib.f.part.size(),bytes/1e6,kit.lib.f.part[root].copy.size()*sizeof(Copy)/1e6,kit.lib.f.part[root].copy.size(),std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count());
        const auto held=[]{long a=0,b=0;if(std::FILE* q=std::fopen("/proc/self/statm","r")){if(std::fscanf(q,"%ld %ld",&a,&b)!=2)b=0;std::fclose(q);}return b*4096/1048576.;};const double had=held();
        if(number("PERI_CIV_FARGLOW",0)){glowing_(*this);const size_t old_=Forest::dropTwo(kit.lib.f);if(old_)std::fprintf(stderr,"PERI_CIV_TREE8: the old search tree is freed after the light groups, %.1f MB\n",old_/1e6);malloc_trim(0);}      // what the measuring needed goes back
        if(number("PERI_CIV_BYTES",0)){const char* to_=std::getenv("PERI_CIV_FARGLOW_LOG");std::FILE* const out_=to_?std::fopen(to_,"a"):stderr;const double M=1048576;double q[5]={0,0,0,0,0},spare=0;size_t n[5]={0,0,0,0,0},dark=0,darkNodes=0;std::vector<std::pair<double,int>> big;
            for(size_t i=0;i<kit.lib.f.part.size();++i){const Part& p=kit.lib.f.part[i];const double b[5]={p.solid.capacity()*double(sizeof(Solid)),p.copy.capacity()*double(sizeof(Copy)),p.two.capacity()*double(sizeof(Part::Node))+p.wide.capacity()*double(sizeof(Part::Wide)),p.order.capacity()*4.,p.bed.capacity()*double(sizeof(p.bed[0]))};const size_t m[5]={p.solid.size(),p.copy.size(),p.two.size(),p.order.size(),p.bed.size()};double all=0;for(int k=0;k<5;++k){q[k]+=b[k];n[k]+=m[k];all+=b[k];}spare+=(p.solid.capacity()-p.solid.size())*double(sizeof(Solid))+(p.copy.capacity()-p.copy.size())*double(sizeof(Copy))+(p.two.capacity()-p.two.size())*double(sizeof(Part::Node));big.push_back({all,int(i)});if(i<lit.size()&&!lit[i]){++dark;darkNodes+=p.two.size();}}
            const char* what[5]={"bodies","copies","tree","order","beds"};const size_t each[5]={sizeof(Solid),sizeof(Copy),sizeof(Part::Node),4,sizeof(Bed)};for(int k=0;k<5;++k)std::fprintf(out_,"BYTES %s: %.1f MiB, %zu of %zu bytes\n",what[k],q[k]/M,n[k],each[k]);std::fprintf(out_,"BYTES reserved but empty in these: %.1f MiB\n",spare/M);
            std::sort(big.begin(),big.end(),[](const auto& a,const auto& b){return a.first>b.first;});for(size_t i=0;i<std::min<size_t>(12,big.size());++i){const Part& p=kit.lib.f.part[size_t(big[i].second)];std::fprintf(out_,"BYTES part %d: %.1f MiB, %zu bodies, %zu copies%s\n",big[i].second,big[i].first/M,p.solid.size(),p.copy.size(),big[i].second==seaPart?" = the town":"");}
            double g[4]={0,0,0,0};size_t groups=0,small=0,unlit=0;for(size_t i=0;i<glows.node.size();++i){g[0]+=glows.node[i].capacity()*double(sizeof(glows.node[i][0]));g[1]+=glows.leaf[i].capacity()*4.;g[2]+=glows.cell[i].capacity()*double(sizeof(glows.cell[i][0]));for(const auto& m:glows.node[i]){++groups;small+=m.size<1;double s=m.glass;for(float d:m.disc)s+=d;unlit+=!(s>0);}}
            g[3]=glows.big.capacity()*double(sizeof(glows.big[0]))+glows.balance.capacity()*double(sizeof(glows.balance[0]));std::fprintf(out_,"BYTES light groups: %.1f MiB = groups %.1f, places %.1f, boxes %.1f, large and balance %.1f; %zu groups, %zu under 1 m, %zu without any light; near lamps %.1f\n",(g[0]+g[1]+g[2]+g[3])/M,g[0]/M,g[1]/M,g[2]/M,g[3]/M,groups,small,unlit,nearLamps?nearLamps->bytes()/M:0.);
            std::fprintf(out_,"BYTES bulbs %.1f, twigs %.1f, lamps %.1f MiB; %zu parts without lamps hold %zu of the tree's nodes; process %.0f MiB before the light groups, %.0f after\n",bulbs.capacity()*sizeof(Bulb)/M,twigs.capacity()*sizeof(Twig)/M,lamps.capacity()*sizeof(LampSpot)/M,dark,darkNodes,had,held());if(to_&&out_)std::fclose(out_);}
        if(const char* to=std::getenv("PERI_CIV_BEDLIST"))bedList(to,500);
    }
};
static void joints(const Place&);
static const Place& place(){static const Place p;static const bool told=(joints(p),true);(void)told;return p;}
// A stairwell: a flight across the window, a landing with a rail, one lamp under the ceiling that burns all night.
static void stairwell(Rooms::Tools& t,Dice&,int n,double w,double D){
    for(int j=0;j<n;++j){const double x=j*w/n,wide=w/n;for(int i=0;i<9;++i)t.put(x+.35+i*(wide-.9)/9,x+.35+(i+1)*(wide-.9)/9,0,.155*(i+1),D*.45,D*.85,Slab,.004);
        t.b.rod({x+.35,.95,D*.44},{x+wide-.55,2.3,D*.44},.022,Dark);for(int i=0;i<=4;++i){const double q=i/4.;t.b.rod({x+.35+q*(wide-.9),q*1.38,D*.44},{x+.35+q*(wide-.9),.95+q*1.35,D*.44},.012,Dark);}
        for(int i=0;i<8;++i)t.put(x+wide-.45-(i+1)*(wide-.9)/9,x+wide-.45-i*(wide-.9)/9,1.40+.155*i,1.40+.155*(i+1)+.05,D*.87,D*.995,Slab,.004);
        t.b.rod({x+wide-.45,2.25,D*.86},{x+.9,3.4<t.high?3.4:t.high-.02,D*.86},.022,Dark);for(int i=0;i<7;++i)t.b.rod({x+wide-.6-i*(wide-.9)/9,1.55+.155*i,D*.86},{x+wide-.6-i*(wide-.9)/9,std::min(t.high-.02,2.33+.12*i),D*.86},.010,Dark);
        for(double q:{.18,.5,.82})t.put(x+wide*q-.05,x+wide*q+.05,t.high-.13,t.high,.02,D,Timber,.004);t.put(x+.02,x+wide-.02,1.02,1.08,D-.02,D,Timber,.004);
        t.b.rod({x+wide*.36,t.high,D*.3},{x+wide*.36,t.high-.3,D*.3},.008,Dark);t.lamp({x+wide*.36,t.high-.38,D*.3},.075,550,P{1.,.70,.40},0);
        for(int e:{0,1}){const double f=e?x+wide:x,g=e?-1:1;const auto on=[&](double from,double to,double y0,double y1,double z0,double z1,int m){t.put(std::min(f+g*from,f+g*to),std::max(f+g*from,f+g*to),y0,y1,z0,z1,m,.004);};
            const double z=e?.42:.55;on(.0,.07,0,2.16,z-.08,z,Timber);on(.0,.07,0,2.16,z+.88,z+.96,Timber);on(.0,.07,2.08,2.16,z,z+.88,Timber);on(.0,.035,0,2.08,z,z+.88,e?Rust:Sage);for(double y:{.25,1.15})on(.03,.05,y,y+.75,z+.12,z+.76,e?Rust:Sage);on(.03,.09,1.02,1.06,z+.70,z+.82,Bronze);on(.0,.02,2.24,2.38,z+.34,z+.54,Bronze);
            on(.0,.03,1.02,1.08,z+1.,D,Timber);on(.0,.025,0,t.high,D*.62,D*.62+.025,Dark);on(.0,.12,2.02,2.06,z+1.16,z+1.20,Bronze);on(.0,.02,1.94,2.14,z+1.10,z+1.26,Bronze);t.lamp({f+g*.15,2.14,z+1.18},.05,200,P{1.,.70,.40},0);}
        t.put(x+.02,x+.95,2.60,2.68,D*.72,D-.01,Slab,.004);}
}
static const Rooms& rooms(){static const Rooms r(5,{{3.2,2.85,stairwell,Rooms::Always}});return r;}
// Light from sky and walls at one pixel. Each pixel of a 4 x 4 block has its own directions; their mean over the block's 16 sets,
// taken only from the same surface, has no pattern. Kept per picture, because neighbours are asked before their own turn comes.
struct Gathered {P p,flat;double seen=0;P around,back[2];bool any=false;P toward;P rooms{0,0,0};};      // rooms: light that falls out of lit windows
struct Dots {                                                    // PERI_CIV_POINTS: the small lamps of one picture, in tiles of 32 x 32 pixels
    static constexpr int side=32;
    struct Dot {int a,b;float x,y,far,peak,reach;P way,light;float ball=0;};std::vector<Dot> dot;std::unique_ptr<std::atomic<long long>[]> clock;      // a to b: its lamps in `bulbs`; light: of all of them, unhidden, over distance squared
    ~Dots(){tell();}void tell()const;
   std::vector<int> first,list;int nx=0,ny=0;std::unique_ptr<std::atomic<float>[]> seen;      // seen: share of that light that is not hidden, under 0: not asked yet
};
struct Eyed {double t=0;float v[16];bool met=false;};
static int skySets(){static const int n=number("PERI_CIV_SKYSETS",16)==64?64:16;return n;}      // different sets of sky directions among neighbouring pixels
// PERI_CIV_SKYSETS=64: the sky light of a picture, one record per pixel and one half smoothed row, in pages made where they are needed. Every field of Gathered is in here (sky64.py reads them from it).
struct Wide {
    static constexpr int N=16,cw=32,ch=16;
    static void keep(const Gathered& g,float* v){const float f[N]={float(g.seen),float(g.around.x),float(g.around.y),float(g.around.z),float(g.back[0].x),float(g.back[0].y),float(g.back[0].z),float(g.back[1].x),float(g.back[1].y),float(g.back[1].z),float(g.toward.x),float(g.toward.y),float(g.toward.z),float(g.rooms.x),float(g.rooms.y),float(g.rooms.z)};std::copy(f,f+N,v);}
    static void read(const double* q,double u,Gathered& g){g.seen=q[0]*u;g.around.x=q[1]*u;g.around.y=q[2]*u;g.around.z=q[3]*u;g.back[0].x=q[4]*u;g.back[0].y=q[5]*u;g.back[0].z=q[6]*u;g.back[1].x=q[7]*u;g.back[1].y=q[8]*u;g.back[1].z=q[9]*u;g.toward.x=q[10]*u;g.toward.y=q[11]*u;g.toward.z=q[12]*u;g.rooms.x=q[13]*u;g.rooms.y=q[14]*u;g.rooms.z=q[15]*u;}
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
struct Kept {
    std::once_flag widened;std::unique_ptr<Wide> wide_;Wide& wide(){std::call_once(widened,[&]{wide_=std::make_unique<Wide>(w,h);});return *wide_;}
    std::once_flag dotted;std::unique_ptr<Dots> dots;
    std::vector<double> key;int w=0,h=0;std::once_flag baked;
    // Storage only: the same absolute pixel centres, the full 5 x 5 filter across the borders of the pages.
    static constexpr int cw=32,ch=16;
    struct Page {Gathered value[cw*ch];std::atomic<unsigned char> state[cw*ch];Page(){for(auto& x:state)x.store(0,std::memory_order_relaxed);}};
    int across;size_t count;std::unique_ptr<std::atomic<Page*>[]> slots;
    Kept(const Kept&)=delete;Kept& operator=(const Kept&)=delete;
    int users=0;      // PERI_CIV_LETGO=1: strips at work on this picture, counted under the lock of prepare(); with the last one its pages go. A later strip makes the few it shares with others anew, with the same values.
    static bool letGo(){static const bool on=[]{const char* e=std::getenv("PERI_CIV_LETGO");return e&&*e=='1';}();return on;}
    void drop(){for(size_t i=0;i<count;++i){delete slots[i].exchange(nullptr,std::memory_order_relaxed);if(eyed)delete eyed[i].exchange(nullptr,std::memory_order_relaxed);}}
    ~Kept(){drop();}
    Page& page(int x,int y){auto& slot=slots[size_t(y/ch)*across+x/cw];Page* q=slot.load(std::memory_order_acquire);if(!q){std::unique_ptr<Page> fresh(new Page);if(slot.compare_exchange_strong(q,fresh.get(),std::memory_order_acq_rel,std::memory_order_acquire))q=fresh.release();}return *q;}
    struct Eyes {Eyed value[cw*ch];std::atomic<unsigned char> state[cw*ch];Eyes(){for(auto& x:state)x.store(0,std::memory_order_relaxed);}};      // 0 untouched, 1 being written, 2 there
    std::unique_ptr<std::atomic<Eyes*>[]> eyed;                         // only with PERI_CIV_ONCE
    Eyes& eyes(int x,int y){auto& slot=eyed[size_t(y/ch)*across+x/cw];Eyes* p=slot.load(std::memory_order_acquire);
        if(!p){std::unique_ptr<Eyes> fresh(new Eyes);if(slot.compare_exchange_strong(p,fresh.get(),std::memory_order_acq_rel,std::memory_order_acquire))p=fresh.release();}return *p;}
    static bool once(){static const bool on=[]{const char* e=std::getenv("PERI_CIV_ONCE"),*w=std::getenv("PERI_CIV_EVENWIDTH");return e&&*e=='1'&&w&&*w=='1';}();return on;}
    std::unique_ptr<peri::civ::SkyStore> store;      // 0 nobody, 1 being made, 2 ready
    Kept(std::vector<double> k,int w_,int h_):key(std::move(k)),w(w_),h(h_),across((w_+cw-1)/cw),count(size_t(across)*((h_+ch-1)/ch)),slots(new std::atomic<Page*>[count]){for(size_t i=0;i<count;++i)slots[i].store(nullptr,std::memory_order_relaxed);if(once()){eyed.reset(new std::atomic<Eyes*>[count]);for(size_t i=0;i<count;++i)eyed[i].store(nullptr,std::memory_order_relaxed);}}
};
struct View {const Place& at;P eye,sun[2];double radius[2];int open,rays;double reach;std::FILE* probe;std::shared_ptr<const Crowd> forms;double hour;int more;bool turn;P ahead,right,over;double scale;int w,h;std::shared_ptr<Kept> kept;int test=0;std::shared_ptr<const sunlist::Picture<Crowd>> list,shut;
    std::shared_ptr<void> user;      // PERI_CIV_LETGO: this strip counts among the users of `kept` until its view goes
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
// PERI_CIV_EVENWIDTH=1: a neighbour's forms are met with the same width of ray as the eye's (scene.cpp: 2*pixel*dot(d,forward)), not with that of the picture's middle.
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
static const Weather weather{.45,.42,.4,.35,{.43,.335,.235}};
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
static double duskAt(double usual){static const double own=[]{const char* e=std::getenv("PERI_CIV_LAMPSUNS");return e?std::atof(e):0.;}();return own>0?own:usual;}
static bool dark(const View& v){return v.sun[0].y<duskAt(.05)&&v.sun[1].y<duskAt(.02);}         // the lamps come on when both suns are low
static void glowing(Crowd& c){                                      // signs and holograms: their light, and which of them shine in the air
#ifdef CIV_GLOW
    for(size_t i=0;i<c.all.size();++i)if(const auto* b=dynamic_cast<const glow::Bright*>(c.all[i].form.get())){
        const Posed& q=c.all[i];c.airy.push_back(int(i));
        for(const auto& s:b->spots()){const P at=q.at+q.back(s.at),aim=q.back(s.aim);LampSpot l;l.at[0]=float(at.x);l.at[1]=float(at.y);l.at[2]=float(at.z);l.aim[0]=float(aim.x);l.aim[1]=float(aim.y);l.aim[2]=float(aim.z);
            l.power[0]=float(s.power.x);l.power[1]=float(s.power.y);l.power[2]=float(s.power.z);l.size=float(s.size);l.edge=float(s.edge);l.full=float(s.full);l.reach=float(s.reach);c.light.push_back(l);}
    }
#endif
}
static double hourOf(const Place& p,const float* a){const double up[3]={p.up.x,p.up.y,p.up.z},s[3]={a[0],a[1],a[2]};return peri::civ::localHour(up,s);}
// What this file makes ahead of the picture (civ-ahead.hpp): the forms as they stand at this time, and for stills the stored sky.
struct Posing {std::shared_ptr<const Crowd> kept;double when=0;std::vector<std::shared_ptr<const Form>> made;P sun[2];};
static Posing& posing(){static Posing q;return q;}
static void bake(const View& v);
// PERI_CIV_MEANSFILE=PATH (in a package @/means.bin; 0 or missing: off): the stored means come from this file instead of being worked out at every start; they depend on this code alone, not on place, hour or camera.
// The file carries its own check sum. Three rows are still worked out and compared bit by bit; if one differs, or the file does not fit, everything is made as before. PERI_CIV_MEANSWRITE=PATH writes the file after a full start.
struct Shelf {
    static constexpr char mark[8]={'M','E','A','N','S','0','2','\n'};std::atomic<bool> bad{false};
    static constexpr int count=Stored::walls+Stored::ways+Stored::metals;
    static void one(Stored& s,int i){if(i<Stored::walls){s.onWall.make(i,weather);return;}i-=Stored::walls;if(i<Stored::ways)s.onWay.make(i,weather);else s.onMetal.make(i-Stored::ways,weather);}
    static bool checked(int i){return i==int(Brick)||i==Stored::walls||i==Stored::walls+Stored::ways;}
    static bool same(const Stored& a,const Stored& b,int i){
        if(i<Stored::walls)return a.onWall.row[i].on==b.onWall.row[i].on&&!std::memcmp(a.onWall.row[i].at,b.onWall.row[i].at,sizeof a.onWall.row[i].at);i-=Stored::walls;
        if(i<Stored::ways)return a.onWay.on[i]==b.onWay.on[i]&&!std::memcmp(a.onWay.at[i],b.onWay.at[i],sizeof a.onWay.at[i]);i-=Stored::ways;
        return a.onMetal.on[i]==b.onMetal.on[i]&&!std::memcmp(a.onMetal.at[i],b.onMetal.at[i],sizeof a.onMetal.at[i]);}
    template<class F>static bool pieces(Stored& s,F io){return io(&s.onWall,sizeof s.onWall)&&io(&s.onWay,sizeof s.onWay)&&io(&s.onMetal,sizeof s.onMetal);}
    static uint64_t sum(Stored& s){uint64_t k=1469598103934665603ull;pieces(s,[&](void* q,size_t n){for(size_t i=0;i<n;++i)k=(k^static_cast<const unsigned char*>(q)[i])*1099511628211ull;return true;});return k;}
    static bool loaded(){static const bool on=[]{
        static_assert(std::is_trivially_copyable<wall::Means>::value&&std::is_trivially_copyable<way::Means>::value&&std::is_trivially_copyable<metal::Means>::value,"means.bin");
        const char* n=std::getenv("PERI_CIV_MEANSFILE");if(!n||!*n||!std::strcmp(n,"0"))return false;const std::string f=n;
        std::FILE* in=std::fopen(f.c_str(),"rb");if(!in){std::fprintf(stderr,"PERI_CIV: no %s, means are made as before\n",f.c_str());return false;}
        char head[8];uint64_t told=0;auto fresh=std::make_unique<Stored>();bool ok=std::fread(head,1,8,in)==8&&!std::memcmp(head,mark,8)&&std::fread(&told,1,8,in)==8&&pieces(*fresh,[&](void* q,size_t k){return std::fread(q,1,k,in)==k;})&&std::fgetc(in)==EOF&&sum(*fresh)==told;std::fclose(in);
        if(!ok){std::fprintf(stderr,"PERI_CIV: %s does not fit, means are made as before\n",f.c_str());return false;}
        Stored& s=storing();s.onWall=fresh->onWall;s.onWay=fresh->onWay;s.onMetal=fresh->onMetal;return true;}();return on;}
    static Shelf& it(){static Shelf q;return q;}
    void make(int i){
        if(!loaded()){one(storing(),i);return;}
        if(!checked(i))return;auto fresh=std::make_unique<Stored>();one(*fresh,i);if(!same(*fresh,storing(),i))bad=true;}
    void finish(){
        if(loaded()&&bad.exchange(false)){std::fprintf(stderr,"PERI_CIV: means.bin is from other code, means are made as before\n");std::atomic<int> next{0};const auto work=[&]{for(int i;(i=next.fetch_add(1))<count;)one(storing(),i);};std::vector<std::thread> pool;for(int i=0;i<5;++i)pool.emplace_back(work);work();for(auto& t:pool)t.join();}
        else if(loaded())std::fprintf(stderr,"PERI_CIV: stored means read from means.bin, three rows checked\n");
        if(const char* n=std::getenv("PERI_CIV_MEANSWRITE"))if(std::FILE* out=std::fopen(n,"wb")){const uint64_t told=sum(storing());bool ok=std::fwrite(mark,1,8,out)==8&&std::fwrite(&told,1,8,out)==8&&pieces(storing(),[&](void* q,size_t k){return std::fwrite(q,1,k,out)==k;});ok=!std::fclose(out)&&ok;std::fprintf(stderr,"PERI_CIV: means written to %s: %s\n",n,ok?"ok":"FAILED");}
        storing().done.store(true,std::memory_order_release);}
};
static void aheadParts(){
    using peri::civ::ahead::Where;static std::once_flag once;std::call_once(once,[]{
        const auto there=[](const Where& w){const Posing& q=posing();return q.kept&&q.when==w.time;};
        peri::civ::ahead::add({"forms",0,[there](const Where& w)->size_t{if(there(w))return 0;posing().made.assign(place().wishes.size(),nullptr);return std::max<size_t>(1,place().wishes.size());},
            [](const Where& w,size_t i){if(i<place().wishes.size()){const Wish& q=place().wishes[i];posing().made[i]=q.make(q.seed,w.time);}},
            [](const Where& w){Posing& q=posing();const Place& p=place();auto fresh=std::make_shared<Crowd>();for(size_t i=0;i<q.made.size();++i)if(q.made[i])fresh->add({std::move(q.made[i]),p.wishes[i].at,std::cos(p.wishes[i].spin),std::sin(p.wishes[i].spin)});if(p.thin)fresh->add({p.thin,{0,0,0},1,0});fresh->close();
                if(q.sun[0].y<duskAt(.05)&&q.sun[1].y<duskAt(.02)&&number("PERI_CIV_LAMPS",1))fresh->light=p.lamps;glowing(*fresh);q.kept=std::move(fresh);q.when=w.time;},there});      // the suns as in dark() above
        const auto kept=[](const Where&){return !meansOn()||storing().done.load(std::memory_order_acquire);};
        peri::civ::ahead::add({"means of materials",0,[kept](const Where& w)->size_t{return kept(w)?0:size_t(Stored::walls+Stored::ways+Stored::metals);},
            [](const Where&,size_t n){Shelf::it().make(int(n));},
            [](const Where&){Shelf::it().finish();},kept});
        const auto view=[](const Where& w){return static_cast<const View*>(w.view);};const auto wanted=[view](const Where& w){return view(w)&&view(w)->kept&&number("PERI_CIV_STORE",0);};
        peri::civ::ahead::add({"stored sky",1,[=](const Where& w)->size_t{return wanted(w)&&!view(w)->kept->store;},[=](const Where& w,size_t){bake(*view(w));},{},[=](const Where& w){return !wanted(w)||view(w)->kept->store;}});
    });
}
static void ahead(const peri::civ::ahead::Where& w){std::string why;if(!peri::civ::ahead::complete(w,6,why))stop("not ready for this picture: "+why);}
// How far away the place is still drawn, metres: PERI_CIV_REACH, usual 60 km. And how far a ray is followed inside our own part.
static double reach(){static const double r=[]{const char* q=std::getenv("PERI_CIV_REACH");return q?std::atof(q):60000.;}();return r;}
static std::atomic<double> across{0};                           // a place of more than 50 km: seen from 40 times its half width, 5 pixels are left of it there
static double longest(){return std::max({1e6,2*reach(),82*across.load(std::memory_order_relaxed)});}
static double wide(){const Place& p=place();return std::min(400e3,std::max({0.,std::abs(p.box.lo.x),p.box.hi.x,std::abs(p.box.lo.z),p.box.hi.z}));}
bool middle(double (&o)[3]){const P q=place().origin;o[0]=q.x;o[1]=q.y;o[2]=q.z;return true;}
std::shared_ptr<const View> prepare(const Camera& c,const float a[3],const float b[3],float ra,float rb){
    static const bool first=(Place::seaEye=P{c.nearEye[0],c.nearEye[1],c.nearEye[2]}*1e6,true);(void)first;const Place& p=place();const P e=P{c.nearEye[0],c.nearEye[1],c.nearEye[2]}*1e6-p.origin;
    const double wide=civcity::wide();      // the limit counts from the place's edge: a sea city is 260 km wide
    if(std::max(0.,e.size()-wide)*c.tanHalf/.55>(wide>5e4?40*wide:reach()))return {};if(wide>5e4)across=wide;                         // as far as it looks, not metres alone: binoculars bring things nearer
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
    {std::lock_guard<std::mutex> hold(gate);Posing& q=posing();q.sun[0]=sun(a);q.sun[1]=sun(b);{const double up_[3]={p.up.x,p.up.y,p.up.z},s_[3]={a[0],a[1],a[2]};civ::life::dayHour()=peri::civ::localHour(up_,s_);}{static const bool say_=std::getenv("PERI_CIV_SUNSAY")!=nullptr;if(say_)std::fprintf(stderr,"SUNS %.4f %.4f limit %.4f %.4f\n",double(q.sun[0].y),double(q.sun[1].y),duskAt(.05),duskAt(.02));}ahead(where);forms=q.kept;}
    // Local solar time from the main sun's place on its daily circle: 12 when it stands highest, before that it is in the east.
    const double hour=hourOf(p,a);
    std::shared_ptr<Kept> sky;std::shared_ptr<void> user;
    if(number("PERI_CIV_EVEN",1)&&number("PERI_CIV_TURN",1)&&number("PERI_CIV_OPEN",6)>0){      // one store per picture, shared by its strips
        const P m=sun(a),q=sun(b);std::vector<double> id{e.x,e.y,e.z,double(c.forward.x),double(c.forward.y),double(c.forward.z),double(c.right.x),double(c.right.y),double(c.right.z),double(c.tanHalf),double(c.w),double(c.h),c.preciseTime(),m.x,m.y,m.z,q.x,q.y,q.z};
        static std::mutex door;static std::shared_ptr<Kept> last;std::lock_guard<std::mutex> hold(door);if(!last||last->key!=id||number("PERI_CIV_FRESH",0))last=std::make_shared<Kept>(id,c.w,c.h);sky=last;
        if(Kept::letGo()){++sky->users;user=std::shared_ptr<void>(sky.get(),[sky](void*){std::lock_guard<std::mutex> hold(door);if(--sky->users==0)sky->drop();});}}
    auto made=std::make_shared<View>(View{p,p.inside(e),{sun(a),sun(b)},{ra,rb},std::clamp(number("PERI_CIV_OPEN",6),0,64),std::clamp(number("PERI_CIV_SUN",4),1,64),(p.box.hi-p.box.lo).size(),probe,std::move(forms),hour,number("PERI_CIV_MORE",0),number("PERI_CIV_TURN",1)!=0,
        p.inside(P{c.forward.x,c.forward.y,c.forward.z}),p.inside(P{c.right.x,c.right.y,c.right.z}),p.inside(P{c.up.x,c.up.y,c.up.z}),c.h*.5/c.tanHalf,c.w,c.h,std::move(sky)});made->user=std::move(user);
    if(sunlist::Picture<Crowd>::wanted()&&p.hollows.empty())made->list=std::make_shared<sunlist::Picture<Crowd>>(p.kit.lib.f,p.root,made->forms,made->sun,made->radius,made->eye,1/made->scale,made->reach);
    if(p.shut.way&&p.hollows.empty())made->shut=std::make_shared<sunlist::Picture<Crowd>>(p.kit.lib.f,p.shut.root,made->forms,made->sun,made->radius,made->eye,1/made->scale,made->reach,p.shut.boxes(p.kit.lib.f),p.shut.end(p.kit.lib.f));
    if(number("PERI_CIV_TEST",0))made->test=int((c.preciseTime()-std::floor(c.preciseTime()))*64+.5);      // 64ths of the engine's time choose the test: several in one run
    if(made->kept&&number("PERI_CIV_STORE",0)){where.view=made.get();std::call_once(made->kept->baked,[&]{std::lock_guard<std::mutex> hold(gate);ahead(where);});}
    return made;
}
static int pointing(){static const int on=int(number("PERI_CIV_POINTS",0));return on;}      // 1: on. 3, only for measuring: small and large bodies black, no points
static double bodyShare(double wide,double far,double pixel){if(pointing()==3)return 0;const double x=std::clamp(2*wide/(far*pixel)-1.5,0.,1.);return x*x*(3-2*x);}      // how much of a lamp is drawn as a body: 0 under 1.5 pixels, 1 over 2.5
static bool sunk(const View& v,int k,P p){static const bool on=number("PERI_CIV_SUNK",1)!=0;if(!on||v.sun[k].y>.05)return false;
    const P c=v.at.inside(v.at.origin)+p;const double far=c.size(),R=v.at.origin.size()-v.at.zero,q=std::min(1.,R/far);return c.dot(v.sun[k])/far<-(std::sqrt(1-q*q)+v.radius[k]+.021);}
static bool blocked(const View& v,P o,P d,double far){
    Found h;h.t=far;if(v.at.trace(o,d,1e-3,h,true))return true;
    return v.forms->walk(o,d,1e-3,far,[&](const Posed& q){const P a=q.into(o-q.at),b=q.into(d);return q.near(a,b,1e-3,far)&&q.form->blocks(a,b,1e-3,far,0);});
}
// Free share of a sun's disc. Fixed points on the disc: nothing flickers, the half shadow has as many steps as rays.
static double thinned(const View& v,P o,P d){                       // share of light that thin layers let through, along the sun's middle
    double f=1;v.forms->walk(o,d,1e-3,v.reach,[&](const Posed& q){const P a=q.into(o-q.at),b=q.into(d);if(q.near(a,b,1e-3,v.reach))f*=q.form->open(a,b,1e-3,v.reach);return f<=0;});return f;
}
static float discOf(const View& v,int k,P from,int rays);
static float disc(const View& v,int k,P from,int rays){
    if(sunk(v,k,from))return 0.f;bool veiled=true;
    if(v.shut&&v.shut->can(rays)&&(from-v.eye).size()>=v.at.shut.from){
        unsigned open=0;v.shut->free(k,from,rays,veiled,[&](P d){return v.shut->slow(from,d);},&open);if(open)open=v.at.shut.own(v.at.kit.lib.f,from,v.shut->ways(k,rays),open,v.reach);
        const float free=float(__builtin_popcount(open))/std::max(1,rays);return free>0&&veiled&&!v.forms->empty()?free*float(thinned(v,from,v.sun[k])):free;}
    const float free=v.list&&v.list->can(rays)?v.list->free(k,from,rays,veiled,[&](P d){return blocked(v,from,d,v.reach);}):discOf(v,k,from,rays);return free>0&&veiled&&!v.forms->empty()?free*float(thinned(v,from,v.sun[k])):free;}
static float discOf(const View& v,int k,P from,int rays){
    const P s=v.sun[k];if(rays<2)return blocked(v,from,s,v.reach)?0.f:1.f;
    const P a=(std::abs(s.y)<.9?P{0,1,0}:P{1,0,0}).cross(s).unit(),b=s.cross(a);int seen=0;
    for(int i=0;i<rays;++i){const double r=v.radius[k]*std::sqrt((i+.5)/rays),q=2.399963*i;seen+=!blocked(v,from,(s+a*(r*std::cos(q))+b*(r*std::sin(q))).unit(),v.reach);}
    return float(seen)/rays;
}
// One ray: true if it leaves our city, else the light of the wall it meets, added to `sky` and `suns`.
static bool look(const View& v,double j1,double j2,P o_,P way,double far,double px_,int q,P& sky,P (&suns)[2],double* first=nullptr){
    // Up to three walls one after the other: a room behind an opening gets its light from its own floor and walls.
    P on=o_,to=way,left{1,1,1};
    for(int turn=0;turn<3;++turn){
        Found w;w.t=turn?40:far;FormHit g;const bool wall=v.at.trace(on,to,1e-3,w),body=!v.forms->empty()&&meet(v,on,to,1e-3,wall?w.t:turn?40:far,px_,g);
        if(!wall&&!body){if(!turn)return true;sky=sky+left;return false;}
        if(!turn&&first)*first=body?g.t:w.t;
        P m=body?g.flat:w.n;if(m.dot(to)>0)m=m*-1.;Surface o;Drape veil_;bool thin_=false;const double run=body?g.t:w.t,wide=std::max(px_,.002)*(px_>.1||turn?1:run);
        if(body)o.colour=g.colour;else if(sea::ours(w.mat))o=sea::look(w.mat,coast::deckAt(w),w.ln.unit(),wide,w.owner,false).s;else if(plain())o=grey(m);else if((thin_=drape(w,wide,veil_)))o=veil_.r.s;else{wall::Cause of;of.house=homeOf(w);double wide_=wide;if(const Stored* s=stored()){of.stored(&s->onWall,v.at.above(on+to*run));if(px_>.1||turn)wide_=std::max(wide,wall::Means::to);}o=wall::surface(w.mat,w.local,w.ln.unit(),wide_,w.key,weather,of);}
        const P spot=on+to*run+m*.01,was=left;left={left.x*o.colour.x,left.y*o.colour.y,left.z*o.colour.z};
        for(int k=0;k<2;++k){if(sunk(v,k,spot))continue;const double z=m.dot(v.sun[k]);if(z>0&&!blocked(v,spot,v.sun[k],v.reach))suns[k]=suns[k]+left*z;
            if(thin_&&z<0&&!blocked(v,spot-m*(.02+veil_.thick),v.sun[k],v.reach)){const P c=veil_.r.through;suns[k]=suns[k]+P{was.x*c.x,was.y*c.y,was.z*c.z}*-z;}}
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
static P roomsLight(const View& v,P p,P n,int place);
static Gathered gather(const View& v,P p,P flat,int place){
    Gathered g;g.p=p;g.flat=flat;g.any=true;if(!v.at.glows.node.empty()&&dark(v))g.rooms=roomsLight(v,p,flat,place);double j1,j2;turns(v,place,j1,j2);const P from=p+flat*(.004+1e-9*(p-v.eye).size()),side=(std::abs(flat.y)<.9?P{0,1,0}:P{1,0,0}).cross(flat).unit(),over=flat.cross(side);
    for(int n=v.open;;n=v.more){
        int free=0;P sky{0,0,0},toward{0,0,0},back[2]{{0,0,0},{0,0,0}};
        for(int q=0;q<n;++q){
            const double e2=(q+j1)/n,e=std::sqrt(e2),c=std::sqrt(1-e2),a=2.399963*q+.4+6.2831853*j2;const P way=flat*c+side*(e*std::cos(a))+over*(e*std::sin(a));
            if(!look(v,j1,j2,from,way,v.at.skyFar,.4,q,sky,back))continue;
#ifdef CIV_HITS_TOWARD
            if(way.y<0){sky=sky+P{.15,.2,.13};continue;}                  // what leaves the city downwards meets land, as in sky-2: a guess for its light
#endif
            ++free;toward=toward+way;
        }
        g.seen=double(free)/n;g.toward=toward*(1./n);g.around=sky*(1./n);for(int k=0;k<2;++k)g.back[k]=back[k]*(1./n);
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
// The pixel's own light, evened out over the 5 x 5 pixels around it, outer ones half: every one of the 16 sets then counts the same.
// One pixel's own light, seen through its middle, so that it does not matter who asks first; the maker never waits for anybody.
static const Wide::Small& smallAt(const View& v,int i,int j){
    Wide& wide=v.kept->wide();auto& page=wide.page(wide.smalls,i,j);auto& entry=page.value[Wide::at(i,j)];auto& state=page.state[Wide::at(i,j)];
    unsigned char none=state.load(std::memory_order_acquire);if(none==2)return entry;
    if(none==0&&state.compare_exchange_strong(none,1,std::memory_order_acq_rel,std::memory_order_acquire)){
        Gathered g;
        const P way=(v.ahead+v.right*((i+.5-v.w*.5)/v.scale)+v.over*((j+.5-v.h*.5)/v.scale)).unit();Found h;h.t=longest();FormHit form;bool found=v.at.kit.lib.f.trace(v.at.root,v.eye,way,.02,h);P n=h.n;double t=h.t;
            if(!v.forms->empty()&&(Kept::once()&&v.kept?meetEyed(v,i,j,way,found?h.t:longest(),way.dot(v.ahead)/v.scale,form):meet(v,v.eye,way,.02,found?h.t:longest(),(evenWidth()?way.dot(v.ahead):1.)/v.scale,form))){found=true;n=form.flat;t=form.t;}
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
        auto& page=k.page(i,j);const int at=(j%Kept::ch)*Kept::cw+i%Kept::cw;auto& entry=page.value[at];auto& state=page.state[at];unsigned char none=0;
        if(state.compare_exchange_strong(none,1)){
            const P way=(v.ahead+v.right*((i+.5-v.w*.5)/v.scale)+v.over*((j+.5-v.h*.5)/v.scale)).unit();Found h;h.t=longest();FormHit form;bool found=v.at.kit.lib.f.trace(v.at.root,v.eye,way,.02,h);P n=h.n;double t=h.t;
            if(!v.forms->empty()&&(Kept::once()&&v.kept?meetEyed(v,i,j,way,found?h.t:longest(),way.dot(v.ahead)/v.scale,form):meet(v,v.eye,way,.02,found?h.t:longest(),(evenWidth()?way.dot(v.ahead):1.)/v.scale,form))){found=true;n=form.flat;t=form.t;}
            if(found){if(n.dot(way)>0)n=n*-1.;entry=gather(v,v.eye+way*t,n,(i&3)|(j&3)<<2);}
            state.store(2,std::memory_order_release);
        }else while(state.load(std::memory_order_acquire)!=2)std::this_thread::yield();      // the maker never waits for anybody
        return entry;
    };
    Gathered sum;sum.p=p;sum.flat=flat;sum.any=true;double all=0;const double foot=(p-v.eye).size()/v.scale;
    for(int j=-2;j<=2;++j)for(int i=-2;i<=2;++i){
        if(x+i<0||y+j<0||x+i>=k.w||y+j>=k.h)continue;const Gathered& g=made(x+i,y+j);if(!g.any||g.flat.dot(flat)<.92)continue;
        const P off=g.p-p;if(std::abs(off.dot(flat))>.2*off.size()+.05*foot+1e-3)continue;      // another surface, a step or an edge
        const double w=(std::abs(i)==2?.5:1.)*(std::abs(j)==2?.5:1.);all+=w;sum.seen+=g.seen*w;sum.around=sum.around+g.around*w;sum.rooms=sum.rooms+g.rooms*w;sum.toward=sum.toward+g.toward*w;for(int q=0;q<2;++q)sum.back[q]=sum.back[q]+g.back[q]*w;
    }
    if(!(all>0))return gather(v,p,flat,place);const double u=1/all;sum.seen*=u;sum.around=sum.around*u;sum.rooms=sum.rooms*u;sum.toward=sum.toward*u;for(int q=0;q<2;++q)sum.back[q]=sum.back[q]*u;return sum;
}
// PERI_CIV_BODYSMOOTH=1: from close up each of the 16 sets of rays drew the outline of posts and awnings on a face. The same 25 samples, taken further apart: an odd step meets all 16 sets.
static bool bodySmooth(){static const bool on=number("PERI_CIV_BODYSMOOTH",0)>0;return on;}
__attribute__((noinline)) static Gathered evenedBody(const View& v,P d,P p,P flat){
    const double foot_=(p-v.eye).size()/v.scale;const int step=std::clamp(int(.006/std::max(foot_,1e-5)),1,9)|1;if(step<3)return evened(v,d,p,flat);
    const double z=d.dot(v.ahead);const int place=v.cellOf(d);if(!v.kept||z<=0)return gather(v,p,flat,place);
    Kept& k=*v.kept;const int x=int(std::floor(d.dot(v.right)/z*v.scale+v.w*.5)),y=int(std::floor(d.dot(v.over)/z*v.scale+v.h*.5));if(x<0||y<0||x>=k.w||y>=k.h)return gather(v,p,flat,place);if(skySets()==64)return evenedWide(v,x,y,p,flat);
    const auto made=[&](int i,int j)->const Gathered&{              // from the pixel's middle, so that it does not matter who asks first
        auto& page=k.page(i,j);const int at=(j%Kept::ch)*Kept::cw+i%Kept::cw;auto& entry=page.value[at];auto& state=page.state[at];unsigned char none=0;
        if(state.compare_exchange_strong(none,1)){
            const P way=(v.ahead+v.right*((i+.5-v.w*.5)/v.scale)+v.over*((j+.5-v.h*.5)/v.scale)).unit();Found h;h.t=longest();FormHit form;bool found=v.at.kit.lib.f.trace(v.at.root,v.eye,way,.02,h);P n=h.n;double t=h.t;
            if(!v.forms->empty()&&(Kept::once()&&v.kept?meetEyed(v,i,j,way,found?h.t:longest(),way.dot(v.ahead)/v.scale,form):meet(v,v.eye,way,.02,found?h.t:longest(),(evenWidth()?way.dot(v.ahead):1.)/v.scale,form))){found=true;n=form.flat;t=form.t;}
            if(found){if(n.dot(way)>0)n=n*-1.;entry=gather(v,v.eye+way*t,n,(i&3)|(j&3)<<2);}
            state.store(2,std::memory_order_release);
        }else while(state.load(std::memory_order_acquire)!=2)std::this_thread::yield();      // the maker never waits for anybody
        return entry;
    };
    Gathered sum;sum.p=p;sum.flat=flat;sum.any=true;double all=0;const double foot=(p-v.eye).size()/v.scale;
    for(int ring=step;ring>=1;ring=ring>1?(ring/3)|1:0)for(int j=-2;j<=2;++j)for(int i=-2;i<=2;++i){if(ring<step&&!i&&!j)continue;
        if(x+i*ring<0||y+j*ring<0||x+i*ring>=k.w||y+j*ring>=k.h)continue;const Gathered& g=made(x+i*ring,y+j*ring);if(!g.any)continue;const double lean=g.flat.dot(flat);if(lean<=.8)continue;
        const P off=g.p-p;if(std::abs(off.dot(flat))>.35*off.size()+.05*foot+1e-3||off.size()>.06)continue;      // another surface, a step or an edge
        const double w=(std::abs(i)==2?.5:1.)*(std::abs(j)==2?.5:1.)*std::min(1.,(lean-.8)*8);all+=w;sum.seen+=g.seen*w;sum.around=sum.around+g.around*w;sum.rooms=sum.rooms+g.rooms*w;sum.toward=sum.toward+g.toward*w;for(int q=0;q<2;++q)sum.back[q]=sum.back[q]+g.back[q]*w;
    }
    if(!(all>0))return gather(v,p,flat,place);const double u=1/all;sum.seen*=u;sum.around=sum.around*u;sum.rooms=sum.rooms*u;sum.toward=sum.toward*u;for(int q=0;q<2;++q)sum.back[q]=sum.back[q]*u;return sum;
}
// A window of a house at this hour, mean of 1024 flats, in the units of glow. Kept every six minutes of the clock, softly between.
static P windowLight(double hour);
static P windowLight(double hour){
    static std::array<P,240> kept;static std::array<std::once_flag,240> once;const double q=(hour/24-std::floor(hour/24))*240;const int a=int(q)%240,b=(a+1)%240;
    const auto slot=[&](int i){std::call_once(once[size_t(i)],[&]{Solid pane{};pane.c={0,0,0};pane.h={.65,.75,.04};pane.u={1,0,0};pane.v={0,1,0};pane.w={0,0,1};pane.kind=Box;pane.mat=Pane;P sum{0,0,0};int n=0;
        for(int j=0;j<1024;++j){Found h;h.what=&pane;h.mat=Pane;h.owner=unsigned(j)*2654435761u+17;h.key=h.owner*31u;h.ln=h.n={0,0,1};h.ax[0]={1,0,0};h.ax[1]={0,1,0};h.ax[2]={0,0,1};h.ld=P{.5*std::sin(j*2.4),-.25,-1}.unit();h.local={0,0,.04};const Inside r=rooms().look(h,8,i/10.);if(r.glass){sum=sum+r.glow;++n;}}
        kept[size_t(i)]=sum*(.9*M_PI/250/std::max(1,n));});return kept[size_t(i)];};
    const P x=slot(a),y=slot(b);return x+(y-x)*(q-std::floor(q));}
// How much of the lamps' discs is seen from above, level and below, and how much more light their surroundings send on: measured with rays in sea-dots.hpp (SEA_LAMP_PROOF)
static P farLight(const View& v,const civ::farglow::Seen& g){
    const double k=Place::shining*M_PI/250*.875,y=(g.disc+g.thrown)*k,r_=(g.discRed+g.thrownRed)*k,b_=(g.discBlue+g.thrownBlue)*k;const P lamp{r_,std::max(0.,(y-.2126*r_-.0722*b_)/.7152),b_};
    return lamp+windowLight(v.hour)*g.glass;}
// Every flat keeps its own hours, so a small group of windows is lighter or darker than the mean; from 48 flats on it is the mean
static double livelyMade(const View& v,unsigned key,double panes);
static double livelyOf(const View& v,unsigned key,double panes){
    if(!(panes<240))return 1;struct Known {double panes=-1,hour=0,value=0;unsigned key=0;};static thread_local std::vector<Known> known(8192);uint64_t h;std::memcpy(&h,&panes,8);h=(h^key*0x9e3779b97f4a7c15ull)*0xff51afd7ed558ccdull;Known& e=known[h>>51];
    if(e.key!=key||e.panes!=panes||e.hour!=v.hour)e={panes,v.hour,livelyMade(v,key,panes),key};return e.value;}
static double livelyMade(const View& v,unsigned key,double panes){
    if(!(panes<240))return 1;const int n=std::max(1,int(panes/5));const auto on=[&](unsigned flat){const auto q=Rooms::lamps(flat,int(Rooms::rnd(flat,21)*(Rooms::Uses-1.001)),v.hour);return q[0]+.25*q[1];};double sum=0;for(int j=0;j<n;++j)sum+=on((key+unsigned(j))*2654435761u);
    static std::mutex lock;static std::atomic<double> when{-1},mean{1};if(when.load()!=v.hour){std::lock_guard<std::mutex> hold(lock);if(when.load()!=v.hour){double s=0;for(unsigned j=0;j<2048;++j)s+=on(j*2654435761u+5);mean=std::max(.02,s/2048);when=v.hour;}}
    return 1+(sum/n/mean.load()-1)*std::min(1.,2-panes/120);}
// The repeated part a hit lies in, and its own axes: the outermost copy that is not the town itself
// even: the same size in all three directions. Otherwise s holds the three sizes, and scale is their mean, in which lengths are counted; real() turns a way in the piece's own numbers into one of true shape.
struct Quarter {int part=-1;unsigned copy=0;P at,u,v,w;double scale=1;bool even=true;P s{1,1,1};
    static bool stretch(){static const bool on=number("PERI_CIV_LAMPSTRETCH",1)!=0;return on;}
    P in(P q)const{const P e=q-at;if(!even)return {e.dot(u)/s.x,e.dot(v)/s.y,e.dot(w)/s.z};return {e.dot(u)/scale,e.dot(v)/scale,e.dot(w)/scale};}
    P way(P d)const{return {d.dot(u),d.dot(v),d.dot(w)};}
    P out(P q)const{if(!even)return at+u*(q.x*s.x)+v*(q.y*s.y)+w*(q.z*s.z);return at+(u*q.x+v*q.y+w*q.z)*scale;}
    P real(P e)const{return even?e:P{e.x*s.x/scale,e.y*s.y/scale,e.z*s.z/scale};}
    P face(P n)const{return even?n:P{n.x*scale/s.x,n.y*scale/s.y,n.z*scale/s.z}.unit();}
    Quarter into(const Copy& c,unsigned place,bool exact)const{Quarter q;const double low=std::min({c.sx,c.sy,c.sz}),high=std::max({c.sx,c.sy,c.sz});const auto turn=[&](P e){return u*e.x+v*e.y+w*e.z;};
        q.copy=copy*31u+place;q.scale=scale*std::cbrt(c.sx*c.sy*c.sz);
        if(!exact||(even&&high-low<1e-6*high)){q.at=at+turn(c.at)*scale;q.u=turn(c.u);q.v=turn(c.v);q.w=turn(c.w);return q;}
        const P a=even?P{scale,scale,scale}:s;const auto full=[&](P e){return u*(e.x*a.x)+v*(e.y*a.y)+w*(e.z*a.z);};q.even=false;q.at=at+full(c.at);const P x=full(c.u)*c.sx,y=full(c.v)*c.sy,z=full(c.w)*c.sz;q.s={x.size(),y.size(),z.size()};q.u=x*(1/q.s.x);q.v=y*(1/q.s.y);q.w=z*(1/q.s.z);return q;}
};
// Which pieces of town have lamps in reach of a point: their lamps light what stands beside them. Pieces lie in cells of 256 m; the bounds of their lamps, widened by the reach, decide.
struct Beside {
    static constexpr double Side=256;std::vector<Quarter> piece;std::vector<Box3> bound;std::vector<uint64_t> cell;std::vector<uint32_t> from,list;uint64_t mask=0;
    static uint64_t key(P p){const auto q=[](double v){return uint64_t(int64_t(std::floor(v/Side))+(1<<20))&0x1fffff;};return (q(p.x)<<42|q(p.y)<<21|q(p.z))+1;}
    static uint64_t mix(uint64_t k){k^=k>>31;k*=0x9e3779b97f4a7c15ull;return k^k>>29;}
    template<class Do>void round(P p,const Do& go)const{if(!mask)return;const uint64_t k=key(p);for(uint64_t h=mix(k)&mask;cell[h];h=(h+1)&mask)if(cell[h]==k){for(uint32_t i=from[h];i<list.size();++i){const uint32_t v=list[i];const Quarter& q=piece[v&0x7fffffffu];const P a=q.in(p);const Box3& b=bound[size_t(q.part)];if(a.x>b.lo.x&&a.y>b.lo.y&&a.z>b.lo.z&&a.x<b.hi.x&&a.y<b.hi.y&&a.z<b.hi.z)go(q);if(v>>31)return;}}}
    size_t bytes()const{return piece.capacity()*sizeof(Quarter)+bound.capacity()*sizeof(Box3)+cell.capacity()*8+from.capacity()*4+list.capacity()*4;}
    explicit Beside(const Place& p){
        const auto& all=p.kit.lib.f.part;bound.resize(all.size());for(size_t k=0;k<all.size();++k){const auto& L=p.nearLamps->set[k].lamp;P a{1e30,1e30,1e30},b{-1e30,-1e30,-1e30};for(const auto& l:L){a={std::min(a.x,double(l.x)),std::min(a.y,double(l.y)),std::min(a.z,double(l.z))};b={std::max(b.x,double(l.x)),std::max(b.y,double(l.y)),std::max(b.z,double(l.z))};}const double r=NearLamps::Reach;bound[k].lo={a.x-r,a.y-r,a.z-r};bound[k].hi={b.x+r,b.y+r,b.z+r};}
        std::vector<std::pair<uint64_t,uint32_t>> pair;struct Open {int part;Quarter q;};std::vector<Open> open{{p.root,{}}};open[0].q.u={1,0,0};open[0].q.v={0,1,0};open[0].q.w={0,0,1};open[0].q.at={0,0,0};
        while(!open.empty()){const Open o=open.back();open.pop_back();const Part& a=all[size_t(o.part)];for(size_t i=0;i<a.order.size();++i){const int n=a.order[i];if(n>=0)continue;const Copy& c=a.copy[size_t(-1-n)];if(!p.lit[size_t(c.part)])continue;
                Quarter q=o.q.into(c,unsigned(i),Quarter::stretch());if(all[size_t(c.part)].copy.size()>10000){open.push_back({c.part,q});continue;}
                q.part=c.part;if(p.nearLamps->set[size_t(c.part)].lamp.empty())continue;const Box3& b=bound[size_t(c.part)];const P m=q.out((b.lo+b.hi)*.5),h=q.even?(b.hi-b.lo)*(.5*q.scale):P{(b.hi.x-b.lo.x)*.5*q.s.x,(b.hi.y-b.lo.y)*.5*q.s.y,(b.hi.z-b.lo.z)*.5*q.s.z};const auto wide=[&](double x,double y,double z){return std::abs(x)*h.x+std::abs(y)*h.y+std::abs(z)*h.z;};const P e{wide(q.u.x,q.v.x,q.w.x),wide(q.u.y,q.v.y,q.w.y),wide(q.u.z,q.v.z,q.w.z)};
                const auto lo=[](double v){return std::floor(v/Side)*Side+Side/2;};for(double x=lo(m.x-e.x);x-Side/2<=m.x+e.x;x+=Side)for(double y=lo(m.y-e.y);y-Side/2<=m.y+e.y;y+=Side)for(double z=lo(m.z-e.z);z-Side/2<=m.z+e.z;z+=Side)pair.push_back({key({x,y,z}),uint32_t(piece.size())});piece.push_back(q);}}
        std::sort(pair.begin(),pair.end());size_t cells=0;for(size_t i=0;i<pair.size();++i)cells+=!i||pair[i].first!=pair[i-1].first;
        size_t size=16;while(size*5<cells*6)size*=2;mask=size-1;cell.assign(size,0);from.assign(size,0);list.reserve(pair.size());
        for(size_t i=0;i<pair.size();){size_t j=i;uint64_t h=mix(pair[i].first)&mask;while(cell[h])h=(h+1)&mask;cell[h]=pair[i].first;from[h]=uint32_t(list.size());for(;j<pair.size()&&pair[j].first==pair[i].first;++j)list.push_back(pair[j].second);list.back()|=0x80000000u;i=j;}
        piece.shrink_to_fit();{size_t odd=0;double lean=0;for(const Quarter& q:piece)if(!q.even){++odd;lean=std::max({lean,std::abs(q.u.dot(q.v)),std::abs(q.u.dot(q.w)),std::abs(q.v.dot(q.w))});}std::fprintf(stderr,"PERI_CIV: %zu pieces are stretched, their axes at most %.2g off square\n",odd,lean);}std::fprintf(stderr,"PERI_CIV: lamps beside: %zu pieces of town with lamps, %zu cells, %zu entries, %.1f MB\n",piece.size(),cells,list.size(),bytes()/1e6);}
};
static Quarter quarterOf(const Place& at_,const civ::farglow::Path& path);
static Quarter quarterOf(const View& v,const civ::farglow::Path& path){return quarterOf(v.at,path);}
static Quarter quarterOf(const Place& at_,const civ::farglow::Path& path){
    Quarter q;const auto& all=at_.kit.lib.f.part;q.u={1,0,0};q.v={0,1,0};q.w={0,0,1};q.at={0,0,0};
    for(int i=path.n-1;i>0;--i){const Copy& c=*path.s[i].copy;q=q.into(c,unsigned(path.s[i].place),Quarter::stretch()&&at_.beside!=nullptr);
        if(all[size_t(c.part)].copy.size()<=10000){q.part=c.part;break;}}
    return q;}
// Light of the lamps of its own quarter on a point, 1 = 250 lux. All in reach count; the six that give most are asked for shadow, and their mean stands for the rest.
static bool peopleLamps(){static const bool on=number("PERI_CIV_PEOPLELAMPS",0)>0;return on;}      // a body lies in no piece of the town: quarter -1, its axes are the town's, and all its lamps are lamps beside it
static P nearLight(const Place& place_,const Quarter& q,P p,P n,bool skip);
static P nearLight(const View& v,const Quarter& q,P p,P n){return nearLight(v.at,q,p,n,true);}
static P nearLight(const Place& place_,const Quarter& q,P p,P n,bool skip){      // skip: leave out the lamps that the common list has near the square
    if(skip&&(p-Place::seaEye).size()+NearLamps::Reach*q.scale+.01<Place::seaLamps)return {0,0,0};      // every lamp in reach is in the common list
    const NearLamps& L=*place_.nearLamps;const P at=q.in(p),up=q.way(n);const P old_=place_.tint(p,.2);const P old=old_*(1/(.2126*old_.x+.7152*old_.y+.0722*old_.z));struct Best {double e;P d;double far;int use;double r;P up;double thin=0;};P whole{0,0,0};const auto colour=[&](int use){return use?Place::colourOf(use):old;};Best best[6];int m=0;double all=0;
    static const int proof=int(number("PERI_CIV_LAMPPROOF",0));std::vector<Best> every;
    const auto add=[&](double k,P d,double free,int use,double r_,P up_,double thin_=0){if(proof)every.push_back({k,d,free,use,r_,up_,thin_});all+=k;whole=whole+colour(use)*k;const Best b{k,d,free,use,r_,up_,thin_};int j;if(m<6)j=m++;else{if(best[5].e>=k)return;j=5;}while(j>0&&best[j-1].e<k){best[j]=best[j-1];--j;}best[j]=b;};
    const bool hoods_=NearLamps::hoods()&&place_.beside!=nullptr;
    if(q.part>=0)L.round(q.part,at,[&](int i,const NearLamps::One& l){const P e0=P{l.x,l.y,l.z}-at,e=q.real(e0);const double far2=e.x*e.x+e.y*e.y+e.z*e.z,end2=q.even?far2:std::max(far2,e0.dot(e0));if(end2>NearLamps::Reach*NearLamps::Reach||far2<1e-6)return;const double far=std::sqrt(far2),c=e.dot(up)/far;if(c<=0)return;if(!L.burns(q.copy,i,q.part))return;
        const double x=end2/(NearLamps::Reach*NearLamps::Reach),hood_=hoods_&&l.thin<0?NearLamps::underHood(l,e,far):1,k=(1-x*x)*(1-x*x)*l.power*c/std::max(far2,double(l.r)*l.r)*hood_;if(!(k>0))return;if(skip&&(q.out({l.x,l.y,l.z})-Place::seaEye).size()<Place::seaLamps)return;      // those are in the common list
        if(place_.beside&&l.thin>0){const P a_=q.real({l.ax,l.ay,l.az});const double h_=a_.size();add(k,e*(1/far),far-l.thin*1.5,l.use,h_,a_*(1/h_),l.thin);}else add(k,e*(1/far),far-l.r*(hoods_?NearLamps::stop(l,far):1.05),l.use,l.r,{0,1,0});});
    // The lamps of the pieces beside it, in their own axes
    if(place_.beside)place_.beside->round(p,[&](const Quarter& o){if(o.copy==q.copy&&o.part==q.part)return;const P at2=o.in(p),up2=o.way(n);
        L.round(o.part,at2,[&](int i,const NearLamps::One& l){const P e0=P{l.x,l.y,l.z}-at2,e=o.real(e0);const double far2=e.x*e.x+e.y*e.y+e.z*e.z,end2=o.even?far2:std::max(far2,e0.dot(e0));if(end2>NearLamps::Reach*NearLamps::Reach||far2<1e-6)return;const double far=std::sqrt(far2),c=e.dot(up2)/far;if(c<=0||!L.burns(o.copy,i,o.part))return;
            const double x=end2/(NearLamps::Reach*NearLamps::Reach),hood_=hoods_&&l.thin<0?NearLamps::underHood(l,e,far):1,k=(1-x*x)*(1-x*x)*l.power*c/std::max(far2,double(l.r)*l.r)*hood_;if(!(k>0))return;const P to=o.out({l.x,l.y,l.z});if(skip&&(to-Place::seaEye).size()<Place::seaLamps)return;const P d=q.way((to-p).unit());{const double z_=o.scale/q.scale;if(l.thin>0){const P a_=o.real({l.ax,l.ay,l.az});const double h_=a_.size();add(k,d,(far-l.thin*1.5)*z_,l.use,h_*z_,q.way((o.u*a_.x+o.v*a_.y+o.w*a_.z)*(1/h_)),l.thin*z_);}else add(k,d,(far-l.r*(hoods_?NearLamps::stop(l,far):1.05))*z_,l.use,l.r*z_,q.way(o.v));}});});
    if(!(all>0))return {0,0,0};
    if(proof){P sum_{0,0,0};const P o=q.out(at+up*.01);for(const Best& b:every){if(b.thin>0){const P mid=b.d*(b.far+b.thin*1.5);int open=0;for(int i=0;i<proof;++i){const P e=mid+b.up*(b.r*(2*(i+.5)/proof-1));const double l=e.size(),stop=l-b.thin*1.5;if(stop<=.02){++open;continue;}const P w=e*(1/l);Found h;h.t=stop*q.scale;if(!place_.kit.lib.f.trace(place_.root,o,q.u*w.x+q.v*w.y+q.w*w.z,.005,h,true))++open;}sum_=sum_+colour(b.use)*(b.e*open/proof);continue;}const P mid=b.d*(b.far+b.r*1.05),s1=b.d.cross(std::abs(b.d.y)<.9?P{0,1,0}:P{1,0,0}).unit(),s2=b.d.cross(s1);int open=0;for(int i=0;i<proof;++i){const double a=std::sqrt((i+.5)/proof)*.95,g=i*2.39996323;const P e=mid+(s1*std::cos(g)+s2*std::sin(g))*(a*b.r);const double l=e.size(),stop=l-b.r*std::sqrt(1-a*a)-b.r*.05;const P w=e*(1/l);if(stop<=.02){++open;continue;}Found h;h.t=stop*q.scale;if(!place_.kit.lib.f.trace(place_.root,o,q.u*w.x+q.v*w.y+q.w*w.z,.005,h,true))++open;}sum_=sum_+colour(b.use)*(b.e*open/proof);}return sum_*(Place::shining*.875/250);}
    static const int soft_=int(number("PERI_CIV_LAMPBESIDE",3));int alone[6],lone=0;P seen{0,0,0},sum{0,0,0};const P from=at+up*.01;
    static std::FILE* const test_=[]{const char* e=std::getenv("PERI_CIV_SOFTTEST");return e?std::fopen(e,"w"):nullptr;}();struct {bool on=false;double open=0;P before;int j=0,kind=0,count=0;unsigned shut=0;bool full=false;} trial;
    const auto judge=[&]{if(!trial.on)return;trial.on=false;const Best& b=best[trial.j];const P c0=colour(b.use)*b.e;const double old_open=(seen.x-trial.before.x)/c0.x;static std::atomic<long> asked{0},off{0};const long n_=++asked;if(std::abs(old_open-trial.open)>.1){const long k_=++off;if(k_<6000)std::fprintf(test_,"OFF %ld of %ld kind %d r %.3f far %.3f thin %.3f scale %.3f open new %.3f old %.3f shut %u bodies %d full %d share %.3f at %.2f %.2f %.2f up %.2f %.2f %.2f to %.3f %.3f %.3f\n",k_,n_,trial.kind,b.r,b.far,b.thin,q.scale,trial.open,old_open,trial.shut,trial.count,int(trial.full),b.e/all,p.x,p.y,p.z,n.x,n.y,n.z,b.d.x,b.d.y,b.d.z);}else if(n_%100000==0)std::fprintf(test_,"SAME %ld asked, %ld off\n",n_,off.load());};
    // PERI_CIV_LAMPTOP: at most so many lamps a point are asked for their shadow. PERI_CIV_LAMPREST (percent): the strongest first; when those left over
    // give less than this part of the light that really arrives here, they are not asked and follow the others. In a shadow every one is asked.
    static const int top_=std::max(1,int(number("PERI_CIV_LAMPTOP",6)));static const double rest_=number("PERI_CIV_LAMPREST",0)*.01;
    for(int j=0;j<m;++j){if(j>=top_)break;if(test_)judge();const P c_=colour(best[j].use)*best[j].e;sum=sum+c_;const Best& w_=best[j];
        const auto clear=[&](P d,double far)->bool{Found h;h.t=far;if(q.part>=0&&q.even&&place_.kit.lib.f.trace(q.part,from,d,.005,h,true))return false;
            if(place_.beside){Found g;g.t=far*q.scale;if(place_.kit.lib.f.trace(place_.root,q.out(from),q.u*d.x+q.v*d.y+q.w*d.z,.005,g,true))return false;}return true;};
        if(w_.far<=.02){seen=seen+c_;continue;}
        if(soft_==3&&place_.beside){alone[lone++]=j;continue;}      // one ray a lamp, all of them side by side
        if(soft_&&place_.beside){
            const auto world=[&](P d){return q.u*d.x+q.v*d.y+q.w*d.z;};const bool tube=w_.thin>0,round_=!tube&&w_.r>.02&&w_.r>.02*w_.far,small_=!tube&&!round_&&w_.far*q.scale<14&&w_.r>.02;
            if(!tube&&!round_&&!small_&&soft_>1){alone[lone++]=j;continue;}
            if(tube||round_||small_){
                const P to=w_.d*(w_.far+(tube?w_.thin*1.5:w_.r*1.05)),side_=w_.d.cross(w_.up),side=round_?(side_.size()>1e-3?side_.unit():w_.d.cross(P{1,0,0}).unit()):P{0,0,0},over_=round_?side.cross(w_.d):w_.up;
                lampray::Rays8 rays;lampray::V8 far8;double longest_=0;
                const auto aim=[&](int k,P axis,double s){const P e=to+axis*(s*w_.r);const double l=e.size();const P d=world(e*(1/l));rays.x[k]=d.x;rays.y[k]=d.y;rays.z[k]=d.z;const double free=(tube?(l<=w_.thin*1.5+.02?0.:l-w_.thin*1.5):l-w_.r*std::sqrt(std::max(0.,1-s*s))-w_.r*.05)*q.scale;far8[k]=free;longest_=std::max(longest_,free);};
                for(int k=0;k<8;++k)aim(k,over_,0);const double end=tube?.95:round_?.96:.85;aim(1,over_,-end);aim(2,over_,end);if(round_){aim(3,side,-end);aim(4,side,end);}longest_=std::max(longest_,(to.size()+w_.r)*q.scale);
                const unsigned want=small_?6u:tube?7u:31u;const P o_=q.out(from),mark=o_+world(to)*q.scale;const auto cell_=[](double v){return uint64_t(int64_t(std::floor(v*4)));};const int name_=int(((cell_(mark.x)*0x9e3779b97f4a7c15ull^cell_(mark.y))*0xff51afd7ed558ccdull^cell_(mark.z))*0x9e3779b97f4a7c15ull>>33);
                static thread_local lampray::Memory memory_;auto& note=memory_.of(&place_.kit.lib.f,name_);if(note.lamp!=name_){note.lamp=name_;note.body.what=nullptr;}
                static thread_local std::vector<lampray::Body> found_(lampray::MOST);int count=0;unsigned shut=0;bool full=false,deeper=false;const auto& W_=lampray::Wide::get();
                W_.soft(place_.kit.lib.f,place_.root,o_,rays,far8,longest_,w_.r*q.scale*1.001+1e-6,want,note.body,found_.data(),count,shut,full,deeper);
                if(!deeper){
                    // The places where open turns to hidden, all halved together: only the bodies in the cone are asked.
                    struct Cut {P axis;double a,b;bool at_a;};Cut cut[4];int n=0;const auto is=[&](int k){return !(shut>>k&1);};
                    if(tube){if(is(1)!=is(0))cut[n++]={over_,-.95,0,is(1)};if(is(2)!=is(0))cut[n++]={over_,0,.95,is(0)};}
                    else if(small_){if(is(1)!=is(2))cut[n++]={over_,-.85,.85,is(1)};}
                    else for(int k=1;k<5;++k)if(is(k)!=is(0))cut[n++]={k<3?over_:side,0,k&1?-.96:.96,is(0)};
                    if(n)for(int step=0;step<(small_?6:5);++step){for(int k=0;k<8;++k)aim(k,cut[k<n?k:0].axis,(cut[k<n?k:0].a+cut[k<n?k:0].b)*.5);
                        unsigned hid=0;if(full)for(int k=0;k<n;++k){Found h;h.t=far8[k];hid|=unsigned(far8[k]>0&&place_.kit.lib.f.trace(place_.root,o_,{rays.x[k],rays.y[k],rays.z[k]},lampray::FROM,h,true))<<k;}else hid=W_.edge(found_.data(),count,o_,rays,far8);
                        for(int k=0;k<n;++k){const double m=(cut[k].a+cut[k].b)*.5;if(!(hid>>k&1)==cut[k].at_a)cut[k].a=m;else cut[k].b=m;}}
                    double open=0;
                    if(tube){int k=0;if(is(1)==is(0))open+=is(0)?.5:0;else{const double s=(cut[k].a+cut[k].b)*.5;++k;open+=(is(1)?s+1:-s)*.5;}if(is(2)==is(0))open+=is(0)?.5:0;else{const double s=(cut[k].a+cut[k].b)*.5;open+=(is(0)?s:1-s)*.5;}open=std::clamp(open,0.,1.);}
                    else if(small_){if(!n)open=is(1);else{const double s=std::clamp((cut[0].a+cut[0].b)*.5/.85,-1.,1.),below=.5+(s*std::sqrt(1-s*s)+std::asin(s))/M_PI;open=is(1)?below:1-below;}}
                    else{double near_[2]={1e9,1e9};int k=0;for(int e=1;e<5;++e)if(is(e)!=is(0)){double& z=near_[e>2];z=std::min(z,std::abs(cut[k].a+cut[k].b)*.5/.98);++k;}double inv=0;for(double z:near_)if(z<1)inv+=1/std::max(1e-6,z*z);
                        const double s=inv>0?std::min(1.,1/std::sqrt(inv)):1,below=.5+(s*std::sqrt(1-s*s)+std::asin(s))/M_PI;open=is(0)?below:1-below;}
                    if(!test_){seen=seen+c_*open;continue;}trial.on=true;trial.open=open;trial.before=seen;trial.j=j;trial.kind=tube?1:small_?3:2;trial.count=count;trial.shut=shut;trial.full=full;}}}
        // The border under a hood or behind a wall top is as wide as the lamp is high: from its lowest to its highest point, halved until the edge is found.
        if(place_.beside&&w_.thin>0){const P to=w_.d*(w_.far+w_.thin*1.5);const auto sees=[&](double s){const P e=to+w_.up*(s*w_.r);const double l=e.size();return l<=w_.thin*1.5+.02||clear(e*(1/l),l-w_.thin*1.5);};
            const bool one=sees(-.95),mid=sees(0),two=sees(.95);const auto edge=[&](double a,double b,bool at_a){for(int n=0;n<5;++n){const double m=(a+b)*.5;if(sees(m)==at_a)a=m;else b=m;}return (a+b)*.5;};
            double open=0;if(one==mid)open+=mid?.5:0;else{const double s=edge(-.95,0,one);open+=(one?s+1:-s)*.5;}if(two==mid)open+=mid?.5:0;else{const double s=edge(0,.95,mid);open+=(mid?s:1-s)*.5;}seen=seen+c_*std::clamp(open,0.,1.);continue;}
        if(place_.beside&&w_.r>.02&&w_.r>.02*w_.far){const P to=w_.d*(w_.far+w_.r*1.05),side_=w_.d.cross(w_.up),side=side_.size()>1e-3?side_.unit():w_.d.cross(P{1,0,0}).unit(),over=side.cross(w_.d);
            const auto sees=[&](P e_,double s){const P e=to+e_*(s*w_.r);const double l=e.size();return clear(e*(1/l),l-w_.r*std::sqrt(std::max(0.,1-s*s))-w_.r*.05);};
            const bool mid=sees(over,0);double inv=0;for(const P& axis:{over,side}){double near_=1e9;for(const double end:{-.96,.96})if(sees(axis,end)!=mid){double a=0,b=end;for(int n=0;n<5;++n){const double m=(a+b)*.5;if(sees(axis,m)==mid)a=m;else b=m;}near_=std::min(near_,std::abs(a+b)*.5/.98);}if(near_<1)inv+=1/std::max(1e-6,near_*near_);}
            const double s=inv>0?std::min(1.,1/std::sqrt(inv)):1,below=.5+(s*std::sqrt(1-s*s)+std::asin(s))/M_PI;seen=seen+c_*(mid?below:1-below);continue;}
        if(place_.beside&&w_.far*q.scale<14&&w_.r>.02){const P to=w_.d*(w_.far+w_.r*1.05);const auto sees=[&](double s){const P e=to+w_.up*(s*w_.r);const double l=e.size();return clear(e*(1/l),l-w_.r*std::sqrt(std::max(0.,1-s*s))-w_.r*.05);};
            const bool low=sees(-.85),top=sees(.85);if(low==top){if(low)seen=seen+c_;continue;}double a=-.85,b=.85;for(int n=0;n<6;++n){const double m=(a+b)*.5;if(sees(m)==low)a=m;else b=m;}
            const double s=std::clamp((a+b)*.5/.85,-1.,1.),below=.5+(s*std::sqrt(1-s*s)+std::asin(s))/M_PI;seen=seen+c_*(low?below:1-below);continue;}
        const bool open=clear(w_.d,w_.far);if(open)seen=seen+c_;}
    if(test_)judge();
    if(lone){const P o_=q.out(from);int done=0;double left=0,come=0;for(int k=0;k<lone;++k)left+=best[alone[k]].e;
        static thread_local lampray::Body last_;static thread_local const void* town_=nullptr;if(town_!=&place_.kit.lib.f){town_=&place_.kit.lib.f;last_.what=nullptr;}
        while(done<lone){int n=lone-done;if(rest_>0&&!done){double r=left;n=0;while(n<lone&&(!n||r>=rest_*(left-r))){r-=best[alone[n]].e;++n;}}
            lampray::Rays8 o8,d8;lampray::V8 far8;for(int k=0;k<8;++k){const Best& b=best[alone[done+(k<n?k:0)]];const P d=q.u*b.d.x+q.v*b.d.y+q.w*b.d.z;o8.x[k]=o_.x;o8.y[k]=o_.y;o8.z[k]=o_.z;d8.x[k]=d.x;d8.y[k]=d.y;d8.z[k]=d.z;far8[k]=b.far*q.scale;}
            bool deeper=false;const unsigned shut=lampray::Wide::get().many(place_.kit.lib.f,place_.root,o8,d8,far8,(1u<<n)-1,last_,deeper);
            for(int k=0;k<n;++k){const Best& b=best[alone[done+k]];left-=b.e;bool hid=shut>>k&1;if(!hid&&deeper){Found h;h.t=far8[k];hid=place_.kit.lib.f.trace(place_.root,o_,{d8.x[k],d8.y[k],d8.z[k]},lampray::FROM,h,true);}if(!hid){seen=seen+colour(b.use)*b.e;come+=b.e;}}
            done+=n;if(rest_>0&&done<lone&&left<rest_*come){for(int k=done;k<lone;++k)sum=sum-colour(best[alone[k]].use)*best[alone[k]].e;break;}}}
    const double k=Place::shining*.875/250;return {k*whole.x*seen.x/sum.x,k*whole.y*seen.y/sum.y,k*whole.z*seen.z/sum.z};}
static P roomsLight(const View& v,P p,P n,int place){
    static const bool on=number("PERI_CIV_ROOMLIGHT",1)!=0;const double foot=(p-v.eye).size()/v.scale;if(!on||!v.at.beside||foot>.7)return {0,0,0};      // where a pixel is wider, the light of the groups takes over
    struct Best {double e;P to,side,over;};Best best[5];int m=0;constexpr double R=NearLamps::PaneReach;
    v.at.beside->round(p,[&](const Quarter& o){const P at=o.in(p),up=o.way(n);const double reach=R;
        v.at.nearLamps->panes(o.part,at,[&](const NearLamps::Pane_& l){const P e0=P{l.x,l.y,l.z}-at,e=o.real(e0),w=o.face({l.nx,l.ny,l.nz});const double far2=e.x*e.x+e.y*e.y+e.z*e.z,end2=o.even?far2:std::max(far2,e0.dot(e0));if(end2>=reach*reach)return;const double far=std::sqrt(std::max(1e-6,far2)),half=std::sqrt(double(l.area))*.5;
            const double c=(e.dot(up)+half*.6)/(far+half),b=std::abs(e.dot(w))/far;if(c<=0||b<=0)return;const double x=end2/(reach*reach),k=(1-x)*(1-x)*l.area*c*b/(far2+l.area/M_PI);
            const P s_=(std::abs(w.y)<.9?P{0,1,0}:P{1,0,0}).cross(w).unit(),t_=w.cross(s_);const Best q{k,o.out({l.x,l.y,l.z}),(o.u*s_.x+o.v*s_.y+o.w*s_.z)*(half*.8*o.scale),(o.u*t_.x+o.v*t_.y+o.w*t_.z)*(half*.8*o.scale)};int j;if(m<5)j=m++;else{if(best[4].e>=k)return;j=4;}while(j>0&&best[j-1].e<k){best[j]=best[j-1];--j;}best[j]=q;});});
    P sum{0,0,0};if(!m)return sum;double j1,j2;turns(v,place,j1,j2);const double least=m>4?best[4].e:0;const P from=p+n*.01;
    for(int i=0;i<std::min(m,4);++i){const Best& b=best[i];const double r1=2*std::fmod(j1+.37*i,1.)-1,r2=2*std::fmod(j2+.61*i+.03,1.)-1;const P to=b.to+b.side*r1+b.over*r2-from;const double l=to.size();if(!(l>.05))continue;const P d=to*(1/l);const double c=n.dot(d);if(c<=0)continue;
        Found h;h.t=l+.25;if(!v.at.trace(from,d,1e-3,h)||h.t<l-.25||(h.mat!=Pane&&h.mat!=Shopfront&&h.mat!=Workpane))continue;Found look_=h;const Inside room=rooms().look(look_,8,v.hour,v.sun);if(!room.glass)continue;
        const P e=b.to-from;const double mid=e.size();const double k=b.e*(1-least/b.e)*c/std::max(.05,(n.dot(e)+0.)/std::max(1e-6,mid)>.05?n.dot(e)/mid:.05);sum=sum+room.glow*(std::min(k,2*b.e)*.92);}
    return sum*(1/250.);      // glow is cd/m2: times the solid angle that is lux, over 250 our unit
}
static bool lampBurns(const View& v,const Quarter& q,P p){int which=-1;double near=1e30;const P at=q.in(p);v.at.nearLamps->round(q.part,at,[&](int i,const NearLamps::One& l){const double e=(P{l.x,l.y,l.z}-at).size()-l.r;if(e<near){near=e;which=i;}});return which<0||near>.3||v.at.nearLamps->burns(q.copy,which,q.part);}
// PERI_CIV_GLOWSUM=1, only for measuring: the light of every picture as single lamps, and as groups of eight sizes. Printed at the end, one line a picture.
struct GlowSum {
    static constexpr int Sizes=8;static constexpr double size[Sizes]={1,2,3,4,8,16,62,500};struct Row {double hits=0,one[3]={0,0,0},group[Sizes][3]={},tone[3][3]={};};std::mutex lock;std::map<std::array<long long,4>,Row> row;
    static GlowSum* on(){static GlowSum* s=std::getenv("PERI_CIV_GLOWSUM")?new GlowSum:nullptr;static const bool once=[]{if(s)std::atexit([]{GlowSum::on()->print();});return true;}();(void)once;return s;}
    void print(){std::FILE* const out=std::fopen(std::getenv("PERI_CIV_GLOWSUM"),"w");if(!out)return;int n=0;for(auto& [k,r]:row){std::fprintf(out,"GLOWSUM %d %lld %lld hits %.0f single lamps %.4g windows %.4g thrown %.4g",n++,k[0],k[2],r.hits,r.one[0]/r.hits,r.one[1]/r.hits,r.one[2]/r.hits);for(int i=0;i<Sizes;++i)std::fprintf(out," | %.0f m %.4g %.4g %.4g",size[i],r.group[i][0]/r.hits,r.group[i][1]/r.hits,r.group[i][2]/r.hits);std::fprintf(out," | colour true %.4g %.4g %.4g 16 m %.4g %.4g %.4g 62 m %.4g %.4g %.4g\n",r.tone[0][0]/r.hits,r.tone[0][1]/r.hits,r.tone[0][2]/r.hits,r.tone[1][0]/r.hits,r.tone[1][1]/r.hits,r.tone[1][2]/r.hits,r.tone[2][0]/r.hits,r.tone[2][1]/r.hits,r.tone[2][2]/r.hits);}std::fclose(out);}
    void add(const View& v,const Row& q){const std::array<long long,4> k{(long long)std::llround(v.eye.x),(long long)std::llround(v.eye.z),(long long)std::llround(v.ahead.x*1e6),(long long)std::llround(v.ahead.y*1e6)};std::lock_guard<std::mutex> hold(lock);Row& r=row[k];r.hits+=1;for(int c=0;c<3;++c){r.one[c]+=q.one[c];for(int j=0;j<3;++j)r.tone[j][c]+=q.tone[j][c];for(int i=0;i<Sizes;++i)r.group[i][c]+=q.group[i][c];}}
};
static bool mirrorGlows(){static const bool on=number("PERI_CIV_MIRRORGLOW",1)!=0;return on;}
// Own light of what a mirrored ray meets: a burning lamp, the room behind a pane, or the light of the lamps around on a wall.
static P shineIn(const View& v,P o,P d,double far,double pixel,double run){
    if(v.at.glows.node.empty()||!dark(v))return {0,0,0};
    civ::farglow::Path way;Found h;h.t=far;h.path=&way;FormHit g;if(!v.at.kit.lib.f.trace(v.at.root,o,d,1e-3,h)||!h.what||!way.n)return {0,0,0};
    if(!v.forms->empty()&&meet(v,o,d,1e-3,h.t,pixel,g))return {0,0,0};
    const double wide=std::max(.002,pixel*(run+h.t));P flat=h.n;if(flat.dot(d)>0)flat=flat*-1.;const P p=o+d*h.t;const Quarter q=quarterOf(v,way);
    double k=std::clamp(std::log(wide/.12)/std::log(.7/.12),0.,1.);k=k*k*(3-2*k);P afar{0,0,0};      // far groups as their mean, as in the direct view but sooner: a single lamp under a pixel would only sparkle
    if(k>0){afar=farLight(v,v.at.glows.at(way,p,d,std::max(wide,.7),NearLamps::meanShare,NearLamps::meanShare,[&](unsigned c,int part){return v.at.nearLamps->share(c,part);},[&](unsigned key,double panes){return livelyOf(v,key,panes);},true))*k;if(k>=1)return afar;}
    const P near_=[&]()->P{
    if(h.mat==Lamp){if(q.part>=0&&!lampBurns(v,q,p))return {0,0,0};return v.at.tint(p,std::max({h.what->h.x,h.what->h.y,h.what->h.z}),Place::useOf(*h.what))*(Place::shining*M_PI/250);}
    if(!plain()&&(h.mat==Pane||h.mat==Shopfront||h.mat==Workpane)){Found look_=h;const Inside room=rooms().look(look_,wide,v.hour,v.sun);if(room.glass)return room.glow*((1-(.08+.92*std::pow(1-std::min(1.,std::abs(flat.dot(d))),5)))*M_PI/250);}
    if(q.part<0)return {0,0,0};
    P c;if(sea::ours(h.mat))c=sea::look(h.mat,coast::deckAt(h),h.ln.unit(),wide,h.owner,false).s.colour;else if(plain())c=grey(flat).colour;else{wall::Cause of;of.house=homeOf(h);if(const Stored* s=stored())of.stored(&s->onWall,v.at.above(p));c=wall::surface(h.mat,h.local,h.ln.unit(),wide,h.key,weather,of).colour;}
    const P e=nearLight(v.at,q,p+flat*.004,flat,false);return {c.x*e.x,c.y*e.y,c.z*e.z};}();
    return near_*(1-k)+afar;
}
unsigned trace(const View& v,const Rays& r_,int lanes,Hits& out){
    unsigned all=0;const Forest& f=v.at.kit.lib.f;Rays bare;if(v.test&2){bare=r_;for(int i=0;i<lanes;++i)if(bare.far[i]>.05f)bare.far[i]=1e6f;}const Rays& r=v.test&2?bare:r_;      // test 2: as if the engine's land were not there
    const peri::civ::SkyStore* store=v.kept?v.kept->store.get():nullptr;unsigned later=0;alignas(64) float at[3][most]{},up[3][most]{},away_[most]{};
    for(int i=0;i<lanes;++i){
        const P world{r.d[0][i],r.d[1][i],r.d[2][i]};
        if(v.probe&&r.far[i]<1e5f){static std::mutex one;const P q=v.at.origin+v.at.outside(v.eye)+world*double(r.far[i]);std::lock_guard<std::mutex> hold(one);std::fprintf(v.probe,"%.3f %.3f %.3f %.3f\n",q.x,q.y,q.z,double(r.far[i]*r.pixel[i]));}
        // Land at the lens itself: the eye stands lower than the engine's uncut land. In a cut lane or a hall we look on, anywhere else it is land.
        const bool under=!(r.far[i]>.05f);if(under){if(!(r.far[i]>=0))continue;double over=-1e9;const double y=v.at.cut(v.eye.x,v.eye.z,&over);if(!(v.eye.y>y-.05&&v.eye.y<over)&&!v.at.hollows.at(v.eye))continue;}
        const P d=v.at.inside(world);Found h;h.t=r.far[i];civ::farglow::Path way_;const bool glow_=!v.at.glows.node.empty()&&dark(v);if(glow_)h.path=&way_;double lift=0;bool found,own=false;FormHit form;const Hollow* hall=nullptr;
        {Span s{spent.hit};++spent.rays;found=f.trace(v.at.root,v.eye,d,.02,h);
            if(v.at.thin&&found){const auto& own_=f.part[size_t(v.at.seaPart)].solid;const auto slim=[&]{return h.what&&h.what->kind==Limb&&h.what>=own_.data()&&h.what<own_.data()+own_.size()&&2*ThinBars::thick(*h.what)<ThinBars::Least*h.t*r.pixel[i];};
                for(int n_=0;n_<16&&found&&slim();++n_){Found g;g.t=r.far[i];g.path=h.path;found=f.trace(v.at.root,v.eye,d,h.t+2.1*ThinBars::thick(*h.what),g);h=g;}}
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
        if(!found)continue;++spent.hits;
        double closed=0;                                            // the seam between two pieces of a way is no slot: what lies in it is lit as if level with the paving
        const double t=h.t,px=t*r.pixel[i]/std::max(.15,std::abs(h.n.dot(d)));Surface s;wall::Cause cause;way::Ground paved;bool onWay=false,thin=false;const Solid* plate=nullptr;P spot,seaGlow{0,0,0};Drape veil;Piece piece;
        P flat=h.n;if(flat.dot(d)>0)flat=flat*-1.;
        const bool body=own&&peopleLamps()&&v.at.beside;
        if(own){s.colour=form.colour;s.rough=form.rough;s.metal=form.metal;}
        else if(v.at.standIn(h.what)){s=grey(h.ln.unit());s.colour={.9,.05,.45};}
        else if(sea::ours(h.mat)){const sea::Look k=sea::look(h.mat,coast::deckAt(h),h.ln.unit(),px,h.owner,v.sun[0].y<.13&&v.sun[1].y<.13);s=k.s;}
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
            const auto skin=[&](P add,double wide){return piece.isWood?wood::surface(piece.body,h.local+add,h.ln.unit(),wide,h.key,weather):piece.isMetal?metal::surface(piece.body,h.local+add,h.ln.unit(),wide,h.key,weather,piece.use):onWay?way::surface(*plate,spot+add,h.ln.unit(),wide,h.key,weather,paved):wall::surface(h.mat,h.local+add,h.ln.unit(),wide,h.key,weather,cause);};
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
        // Windows: the room behind the pane. Units there: cd/m2, and cd/m2 per lux. In ours 1 = 250 lux = 250/pi cd/m2, so per lux becomes times pi.
        Inside room;bool pane=false;
        if(!own&&!plain()&&(h.mat==Pane||h.mat==Shopfront||h.mat==Workpane)){
            Found look=h;room=rooms().look(look,px,v.hour,v.sun);pane=room.glass;
            if(pane){s.colour={.08,.08,.08};s.metal=1;s.rough=.03;}      // two faces of clear glass mirror .08 straight on; no matt part
            else s=wall::surface(Dark,h.local,h.ln.unit(),px,h.key,weather,cause);      // bars and frames
        }
        P n=own?form.normal:(h.ax[0]*s.normal.x+h.ax[1]*s.normal.y+h.ax[2]*s.normal.z).unit();if(n.dot(d)>0)n=flat;
        const P p=v.eye+d*t,from=p+flat*(.004+closed+1e-9*t);                      // the hit is 64 bit: no more lift with distance, or contact shadows vanish in binoculars
        const auto put=[&](float (&to)[3][most],P q){to[0][i]=float(q.x);to[1][i]=float(q.y);to[2][i]=float(q.z);};
        if(!own&&h.mat==Lamp&&dark(v)){own=true;form.glow=v.at.tint(p,h.what?std::max({h.what->h.x,h.what->h.y,h.what->h.z}):0,h.what?Place::useOf(*h.what):0)*(Place::shining*M_PI/250);s.colour={.6,.6,.6};s.metal=0;
            if(pointing()&&v.kept&&h.what)form.glow=form.glow*bodyShare(std::max({h.what->h.x,h.what->h.y,h.what->h.z}),t,r.pixel[i]);}      // the body that gives the light
        put(out.flat,v.at.outside(flat));put(out.normal,v.at.outside(n));put(out.colour,s.colour);put(out.glow,own?form.glow:seaGlow);
        out.t[i]=float(t);out.rough[i]=float(s.rough);out.metal[i]=float(s.metal);out.height[i]=float(p.y+v.at.zero);
        out.lift[i]=float(lift+(v.test&1?.5:0));                      // test 1: the land's own shadow asked for half a metre higher
        if(!(lift>0)&&(own||h.what))out.lift[i]=own?-0.f:-float(2*(h.what->h.x+h.what->h.y+h.what->h.z-std::min({h.what->h.x,h.what->h.y,h.what->h.z})-std::max({h.what->h.x,h.what->h.y,h.what->h.z})));      // people, vehicles, boats; how wide this piece is: takeOld in places.cpp hands it on
        if(coast::Coats::it().water.washes(v.eye.y+d.y*t)&&!(lift>0))out.lift[i]=-0.f;      // no snow settles where the sea washes the walls and posts
        if(hall)put(out.shift,v.at.outside(hall->at+hall->back({0,hall->tall/2,-hall->front-1})-p));
        if(pane){
            const double clear=1-(.08+.92*std::pow(1-std::min(1.,std::abs(n.dot(d))),5));put(out.glow,room.glow*(clear*M_PI/250));put(out.day,room.day*(clear*M_PI));
            for(int k=0;k<2;++k)if(room.sun[k].x+room.sun[k].y+room.sun[k].z>0){
                const P o=room.at[k]-h.local;put(out.sunIn[k],room.sun[k]*(clear*M_PI*disc(v,k,p+h.ax[0]*o.x+h.ax[1]*o.y+h.ax[2]*o.z+flat*.01,4)));
            }
        }
        if(body){if(glow_&&(p-v.eye).size()*r.pixel[i]<4){Quarter q;q.at={0,0,0};q.u={1,0,0};q.v={0,1,0};q.w={0,0,1};const P e=nearLight(v,q,p+flat*.004,n);
            const double add[3]={s.colour.x*e.x*(1-s.metal),s.colour.y*e.y*(1-s.metal),s.colour.z*e.z*(1-s.metal)};for(int c=0;c<3;++c)out.glow[c][i]+=float(add[c]);}}
        else if(glow_&&h.what&&(!own||h.mat==Lamp)&&way_.n&&!(h.mat==Lamp&&std::max({h.what->h.x,h.what->h.y,h.what->h.z})>Place::smallLamp)){      // from .7 m a pixel on, softly, so that single windows stay to be seen: the light of the group in place of the single hit
            const double width=t*r.pixel[i];double k=std::clamp(std::log(width/.7)/std::log(3/.7),0.,1.);k=k*k*(3-2*k);static const bool none=number("PERI_CIV_FARGLOW",0)==3;      // 3, only for measuring: small lamps and windows black
            const Quarter q=quarterOf(v,way_);const auto covered=[&](double wide,bool thrown_=true){return v.at.glows.at(way_,p,d,wide,NearLamps::meanShare,NearLamps::meanShare,[&](unsigned c,int part){return v.at.nearLamps->share(c,part);},[&](unsigned key,double panes){return livelyOf(v,key,panes);},thrown_);};
            if(GlowSum* const sums=GlowSum::on()){GlowSum::Row w;const auto white=[](P c){return .2126*c.x+.7152*c.y+.0722*c.z;};const double own_=white({out.glow[0][i],out.glow[1][i],out.glow[2][i]});
                if(h.mat==Lamp)w.one[0]=own_*(q.part<0||lampBurns(v,q,p)?1:0.);else if(pane)w.one[1]=own_;else if(q.part>=0){const P e=nearLight(v,q,p+flat*.004,flat);w.one[2]=white({s.colour.x*e.x,s.colour.y*e.y,s.colour.z*e.z})*(1-s.metal);}
                {P t_{out.glow[0][i],out.glow[1][i],out.glow[2][i]};if(h.mat==Lamp&&q.part>=0&&!lampBurns(v,q,p))t_=t_*0.;else if(h.mat!=Lamp&&!pane&&q.part>=0){const P e=nearLight(v,q,p+flat*.004,flat);t_=P{s.colour.x*e.x,s.colour.y*e.y,s.colour.z*e.z}*(1-s.metal);}const P g1=farLight(v,covered(16)),g2=farLight(v,covered(62));const P* all_[3]={&t_,&g1,&g2};for(int j=0;j<3;++j){w.tone[j][0]=all_[j]->x;w.tone[j][1]=all_[j]->y;w.tone[j][2]=all_[j]->z;}}
                const double on=1;for(int j=0;j<GlowSum::Sizes;++j){const civ::farglow::Seen g_=covered(GlowSum::size[j]);civ::farglow::Seen a,b,c;a.disc=g_.disc*on;a.discRed=g_.discRed*on;a.discBlue=g_.discBlue*on;b.glass=g_.glass;b.panes=g_.panes;c.thrown=g_.thrown*on;c.thrownRed=g_.thrownRed*on;c.thrownBlue=g_.thrownBlue*on;w.group[j][0]=white(farLight(v,a));w.group[j][1]=white(farLight(v,b));w.group[j][2]=white(farLight(v,c));}
                sums->add(v,w);}
            if(none){for(int c=0;c<3;++c)out.glow[c][i]=0;}else{
                double kt=std::clamp(std::log(width/4)/std::log(12/4.),0.,1.);kt=kt*kt*(3-2*kt);P pool{0,0,0},afar{0,0,0};      // kt: the same for light on streets and walls, whose pools are wider than a pixel for much longer
                const bool out_=std::min(k,kt)<1&&q.part>=0&&h.mat==Lamp&&(p-Place::seaEye).size()>=Place::seaLamps&&!lampBurns(v,q,p);if(out_)for(int c=0;c<3;++c)out.glow[c][i]=0;
                if(kt<1&&q.part>=0&&(h.mat!=Lamp||out_)&&!pane){const P e=nearLight(v,q,p+flat*.004,flat);if(e.y>0)pool=P{s.colour.x*e.x,s.colour.y*e.y,s.colour.z*e.z}*((1-s.metal)*(1-kt));}
                if(k>0){civ::farglow::Seen a=covered(width,kt>0),b;b.thrown=a.thrown;b.thrownRed=a.thrownRed;b.thrownBlue=a.thrownBlue;a.thrown=a.thrownRed=a.thrownBlue=0;afar=farLight(v,a)*k;if(kt>0)afar=afar+farLight(v,b)*kt;}
                const double to[3]={pool.x+afar.x,pool.y+afar.y,pool.z+afar.z};for(int c=0;c<3;++c)out.glow[c][i]=float(out.glow[c][i]*(1-k)+to[c]);}
        }
        {Span s_{spent.sun};
            out.main[i]=flat.dot(v.sun[0])>0?disc(v,0,from,v.rays):0.f;out.second[i]=flat.dot(v.sun[1])>0?disc(v,1,from,std::max(1,v.rays/2)):0.f;
            if(!own&&!sea::ours(h.mat)&&!plain()&&!thin&&!piece.isWood&&(!piece.isMetal||piece.use.as==metal::Ribbed))for(int k=0;k<2;++k)if(float& free=(k?out.second:out.main)[i];free>0){   // joints and ledges shade the wall they are part of
                const P s_=v.sun[k],in{s_.dot(h.ax[0]),s_.dot(h.ax[1]),s_.dot(h.ax[2])};
                free*=float(piece.isMetal?metal::lit(piece.body,h.local,h.ln.unit(),in,px,h.key,weather,piece.use):onWay&&v.test&4?1.:onWay?way::lit(*plate,spot,h.ln.unit(),in,px,weather,paved):wall::lit(h.mat,h.local,h.ln.unit(),in,px,h.key,weather,cause));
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
            Gathered sky_;sky_.seen=1;sky_.toward=flat*(2/3.);if(store&&!own&&!hall){later|=1u<<i;const double q[3]={p.x,p.y,p.z},m[3]={flat.x,flat.y,flat.z};for(int c=0;c<3;++c)at[c][i]=float(q[c]),up[c][i]=float(m[c]);away_[i]=float(t);}else if(v.open)sky_=own&&bodySmooth()?evenedBody(v,d,p,flat):evened(v,d,p,flat);
            out.mirror[i]=float(sky_.seen);
            // Smooth things show the real street, not only the sky. Duller ones keep the mean over the half space.
            if(s.rough<.3){
                P away=(d-n*(2*n.dot(d))).unit();if(away.dot(flat)<.01)away=(away+flat*(.01-away.dot(flat))).unit();P sky{0,0,0},suns[2]{{0,0,0},{0,0,0}};
                const double c5=std::pow(1-std::clamp(-n.dot(d),.02,1.),5);const auto front=[&](double c){const double f0=.04+(c-.04)*s.metal;return (f0+(1-f0)*c5)*(1-.5*std::max(.045,s.rough));};
                const bool still=mirrorGlows()&&v.turn&&((s.metal<.5&&std::max({s.colour.x,s.colour.y,s.colour.z})<.06)||front(s.colour.y)>.2);
                if(still){bool out_=false;for(int c=0;c<16&&!out_;++c)out_=look(v,(c+.5)/16,(c*7%16)/16.,from,away,v.reach,r.pixel[i],0,sky,suns);out.mirror[i]=out_?1.f:0.f;if(!out_){sky=sky*(1/16.);for(auto& q:suns)q=q*(1/16.);}}
                else out.mirror[i]=look(v,j1,j2,from,away,v.reach,r.pixel[i],0,sky,suns)?1.f:0.f;
                if(mirrorGlows()&&!(out.mirror[i]>0)){const double keep=std::clamp((.3-s.rough)/.15,0.,1.);const P g=shineIn(v,from,away,v.reach,r.pixel[i],t);const double at_[3]={g.x*front(s.colour.x),g.y*front(s.colour.y),g.z*front(s.colour.z)};for(int c=0;c<3;++c)out.glow[c][i]+=float(keep*at_[c]);}
                put(out.mirrorAround,sky);for(int k=0;k<2;++k)put(out.mirrorLit[k],suns[k]);
            }
            if(own&&form.pane){
                P g=form.paneN;if(g.dot(d)>0)g=g*-1.;const P at=v.eye+d*form.paneT+g*.004;P none{0,0,0},no[2]{{0,0,0},{0,0,0}};
                out.pane[i]=1;out.paneT[i]=float(form.paneT);put(out.paneN,v.at.outside(g));
                out.paneMain[i]=g.dot(v.sun[0])>0?disc(v,0,at,v.rays):0.f;out.paneSecond[i]=g.dot(v.sun[1])>0?disc(v,1,at,std::max(1,v.rays/2)):0.f;
                out.paneMirror[i]=look(v,j1,j2,at,(d-g*(2*g.dot(d))).unit(),v.reach,r.pixel[i],0,none,no)?1.f:0.f;       // a wall mirrored in this glass stays black for now
            }
            out.sky[i]=float(sky_.seen);if(!pane&&s.metal<1)for(int c=0;c<3;++c)out.glow[c][i]+=float((1-s.metal)*(c==0?s.colour.x*sky_.rooms.x:c==1?s.colour.y*sky_.rooms.y:s.colour.z*sky_.rooms.z));
#ifdef CIV_HITS_TOWARD
            put(out.toward,v.at.outside(sky_.toward));
#endif
            if(thin){                                               // sky on the other face of a cloth
                const P other=p-flat*(veil.thick+.004);int free=0;for(int j=0;j<8;++j){const double b=.7854*j+.4+6.2831853*j2,r=std::sqrt((j+j1)/8),z=std::sqrt(1-r*r);free+=!blocked(v,other,flat*-z+side*(r*std::cos(b*3))+over*(r*std::sin(b*3)),40);}
                put(out.beyond,veil.r.through*(free/8.));
            }
            put(out.around,sky_.around);for(int k=0;k<2;++k)put(out.bounce[k],sky_.back[k]);}
        // PERI_CIV_SEAFAR=1, stand-in until stored blocks exist: where a pixel is wider than houses, the ocean city's quarters show the mean of roofs, streets and gardens instead of the one wall a ray happens to meet.
        // Means measured at 10:20 on level surfaces: colour .24, .45 of them in full sun where nothing high shades, .48 of the sky. The shadow of roots and blossom is still traced, from above the towers.
        if(static const bool seaFar=number("PERI_CIV_SEAFAR",0)!=0;seaFar&&v.at.seaCity&&!own&&!hall&&p.y+(p.x*p.x+p.z*p.z)/2.e7<1200){
            const double e=std::clamp((std::log(std::max(1e-6,t*r.pixel[i]))-std::log(28.))/(std::log(170.)-std::log(28.)),0.,1.),w=e*e*(3-2*e);
            if(w>0){const auto to=[&](float& q,double m){q=float(q+(m-q)*w);};const P up_{0,1,0},high=p+up_*2300.;
                const P m=(n*(1-w)+up_*w).unit(),g=(flat*(1-w)+up_*w).unit();put(out.normal,v.at.outside(m));put(out.flat,v.at.outside(g));
                to(out.colour[0][i],.258);to(out.colour[1][i],.240);to(out.colour[2][i],.205);to(out.rough[i],1);to(out.metal[i],0);to(out.sky[i],.48);to(out.mirror[i],0);
                for(int k=0;k<2;++k)to((k?out.second:out.main)[i],v.sun[k].y>.02?.45*discOf(v,k,high,1):0.);
                out.share[i]=float(out.share[i]*(1-w));}
        }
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
        for(int k=0;k<2;++k)if(v.sun[k].y>-.05)to[k][i]=disc(v,k,p,k?std::max(1,v.rays/2):v.rays);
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
struct SeaDots;static void seaList(const View& v,Dots& q);static float seaSeen(const View& v,const Dots::Dot& q);
static void dotsOf(const View& v){
    auto made=std::make_unique<Dots>();Dots& q=*made;q.nx=(v.w+Dots::side-1)/Dots::side;q.ny=(v.h+Dots::side-1)/Dots::side;q.first.assign(size_t(q.nx*q.ny+1),0);
    const bool dusk=dark(v),tree=number("PERI_CIV_POINTTREE",1)!=0;std::vector<int> open;if(dusk&&!v.at.twigs.empty())open.push_back(0);
    while(!open.empty()){
        const Place::Twig& t=v.at.twigs[size_t(open.back())];open.pop_back();const double away=(t.mid-v.eye).size();
        if(t.b-t.a>1&&!(tree&&away>t.r&&t.r*v.scale<.5*(away-t.r))){open.push_back(t.right);open.push_back(t.left);continue;}      // together less than one pixel wide?
        P at{0,0,0},light{0,0,0};double all=0,round=0;
        for(int i=t.a;i<t.b;++i){
            const Place::Bulb& b=v.at.bulbs[size_t(i)];
            const P e=b.at-v.eye;const double far=e.size(),z=e.dot(v.ahead);if(!(z>.05)||far<4*b.r)continue;const double k=(1-bodyShare(b.wide,far,z/far/v.scale))*M_PI*b.r*b.r*1.0201;if(!(k>0))continue;
            const P l=b.glow*k;const double w=l.x+l.y+l.z;light=light+l;at=at+b.at*w;all+=w;round=std::max(round,b.r);
        }
        if(!(all>0))continue;
        const P e=at*(1/all)-v.eye;const double far=e.size(),z=e.dot(v.ahead);if(!(z>.05))continue;const double front=z/far;
        const double x=e.dot(v.right)/z*v.scale+v.w*.5,y=v.h*.5-e.dot(v.over)/z*v.scale,reach=std::max(2.,.0031*v.scale/(front*front));      // .0031: how far the halo of the engine's faintest stars goes
        if(x+reach<0||y+reach<0||x-reach>v.w||y-reach>v.h)continue;
        q.dot.push_back({t.a,t.b,float(x),float(y),float(far),float(v.scale*v.scale/(front*front*front)),float(reach),e*(1/far),light*(1/(far*far))});
    }
    if(v.at.seaCity&&dusk)seaList(v,q);                                // a place of repeated quarters: sea-dots.hpp
    const auto tiles=[&](const Dots::Dot& d,auto use){
        const int a=std::max(0,int((d.x-d.reach)/Dots::side)),b=std::min(q.nx-1,int((d.x+d.reach)/Dots::side)),c=std::max(0,int((d.y-d.reach)/Dots::side)),e=std::min(q.ny-1,int((d.y+d.reach)/Dots::side));
        for(int y=c;y<=e;++y)for(int x=a;x<=b;++x)use(size_t(y*q.nx+x));};
    for(const auto& d:q.dot)tiles(d,[&](size_t k){++q.first[k+1];});
    for(size_t k=1;k<q.first.size();++k)q.first[k]+=q.first[k-1];
    q.list.resize(size_t(q.first.back()));std::vector<int> next(q.first.begin(),q.first.end()-1);
    for(size_t i=0;i<q.dot.size();++i)tiles(q.dot[i],[&](size_t k){q.list[size_t(next[k]++)]=int(i);});
    q.seen=std::make_unique<std::atomic<float>[]>(q.dot.size());for(size_t i=0;i<q.dot.size();++i)q.seen[i].store(-1,std::memory_order_relaxed);
    size_t lamps=0;for(const auto& d:q.dot)lamps+=size_t(d.b-d.a);q.clock=std::make_unique<std::atomic<long long>[]>(size_t(q.nx*q.ny));for(int i=0;i<q.nx*q.ny;++i)q.clock[size_t(i)].store(0);
    if(number("PERI_CIV_CHECK",0))std::fprintf(stderr,"PERI_CIV: %zu small lamps drawn as %zu points in this view\n",lamps,q.dot.size());
    v.kept->dots=std::move(made);
}
// Share of a point's light that is not hidden, from the eye. Fixed rays over the balls around its lamps, shared out by their light: the same in every picture from this place, whoever asks and however often.
static float seenShare(const View& v,const Dots::Dot& q){
    const int n=q.b-q.a,rays=std::clamp(12*n,24,96);const bool dusk=dark(v);(void)dusk;
    const auto weight=[&](const Place::Bulb& b){if(false)return 0.;const P e=b.at-v.eye;const double far=e.size();return far<4*b.r?0.:(b.glow.x+b.glow.y+b.glow.z)*b.r*b.r*(1-bodyShare(b.wide,far,e.dot(v.ahead)/far/v.scale));};
    double all=0;for(int i=q.a;i<q.b;++i)all+=weight(v.at.bulbs[size_t(i)]);if(!(all>0))return 0;
    int at=q.a,hit=0;double upto=weight(v.at.bulbs[size_t(at)]);
    for(int j=0;j<rays;++j){
        while(at+1<q.b&&upto<(j+.5)/rays*all)upto+=weight(v.at.bulbs[size_t(++at)]);
        const Place::Bulb& b=v.at.bulbs[size_t(at)];const P e=b.at-v.eye,way=e.unit(),a=(std::abs(way.y)<.9?P{0,1,0}:P{1,0,0}).cross(way).unit(),c=way.cross(a);
        const double r=b.r*1.01,turn=double(b.lamp)*.7548776662,place=n==1?(j+.5)/rays:std::fmod((j+.5)*.6180339887,1.),k=r*std::sqrt(place),w=2.3999632297*j+6.283185307*(turn-std::floor(turn));const P to=e+a*(k*std::cos(w))+c*(k*std::sin(w));const double l=to.size();const P d=to*(1/l);
        Found h;h.t=l+b.r;if(!v.at.kit.lib.f.trace(v.at.root,v.eye,d,.02,h)||h.mat!=Lamp||(v.eye+d*h.t-b.at).size()>b.r*1.05+1e-3)continue;
        FormHit form;if(!v.forms->empty()&&meet(v,v.eye,d,.02,h.t,1/v.scale,form))continue;
        ++hit;
    }
    return float(hit)/rays;
}
#include "sea-dots.hpp"
#include "lamp-weights.hpp"
void Place::glowing_(Place& p){
    LampWeights w(p);const auto began=std::chrono::steady_clock::now();const Forest& f=p.kit.lib.f;civ::farglow::Tree& g=p.glows;
    g.build(f,p.root,[](const Solid& s){return s.mat==Pane||s.mat==Shopfront||s.mat==Workpane;},[&](int part,int k,double (&to)[6],double (&rb)[2]){const Solid& s=f.part[size_t(part)].solid[size_t(k)];if(s.mat!=Lamp)return;w.of(part,k,to);const int use=Place::useOf(s);const P c=use?Place::colourOf(use):P{1.355,.939,.56};rb[0]=c.x;rb[1]=c.z;});p.nearLamps=std::make_shared<NearLamps>(std::move(w.near_));if(const char* e_=std::getenv("PERI_CIV_BESIDE");!e_||*e_!='0')p.beside=std::make_shared<Beside>(p);
    {const auto start_=std::chrono::steady_clock::now();const auto cpu=[]{timespec t;clock_gettime(CLOCK_PROCESS_CPUTIME_ID,&t);return t.tv_sec+t.tv_nsec*1e-9;};const double c0=cpu();const char* file=std::getenv("PERI_CIV_GLOWS");const int asked=int(number("PERI_CIV_GLOWRAYS",6));const uint64_t key=file?g.check(0,NearLamps::meanShare):0;const bool kept=file&&g.load(file,key,p.root);if(file)std::fprintf(glowLog(),"PERI_CIV_FARGLOW: %s: %s\n",file,kept?"read, nothing to measure":"missing or made for another town, measuring");const long long rays=kept?0:g.measure(p.root,asked,2,4,int(std::clamp(std::thread::hardware_concurrency(),1u,4u)),[&](P o,P d,civ::farglow::Path& path,civ::farglow::Tree::Real& real){static_assert(sizeof(Found)<=sizeof(real.more)&&std::is_trivially_copyable_v<Found>);Found h;h.t=2e4;h.path=&path;if(!f.trace(p.root,o,d,0,h))return false;h.path=nullptr;std::memcpy(real.more,&h,sizeof h);real.at=o+d*h.t;real.n=h.n.dot(d)>0?h.n*-1.:h.n;real.path=path;if(h.mat==Lamp&&h.what&&std::max({h.what->h.x,h.what->h.y,h.what->h.z})<=Place::smallLamp)real.lamp=1;if(h.mat==Pane||h.mat==Shopfront||h.mat==Workpane){static const P mean_=windowLight(21);const Inside in_=rooms().look(h,.3,21);if(in_.glass){const double c_=1-(.08+.92*std::pow(1-std::min(1.,std::abs(h.n.unit().dot(d))),5));real.glass=(.2126*in_.glow.x+.7152*in_.glow.y+.0722*in_.glow.z)*c_*M_PI/250/(.2126*mean_.x+.7152*mean_.y+.0722*mean_.z);}}return true;},
        [&](civ::farglow::Tree::Real& real){Found h;std::memcpy(&h,real.more,sizeof h);if(h.mat==Pane||h.mat==Shopfront||h.mat==Workpane||h.mat==Lamp)return;const Quarter q=quarterOf(p,real.path);if(q.part<0||(!p.beside&&p.nearLamps->set[size_t(q.part)].lamp.empty()))return;const P e=nearLight(p,q,real.at+real.n*.004,real.n,false);if(!(e.y>0))return;
            const P c=sea::ours(h.mat)?P(sea::look(h.mat,coast::deckAt(h),h.ln.unit(),.3,h.owner,false).s.colour):civ::surface(h.mat,h.local,h.ln.unit(),.3,h.key,weather).colour;const double k=1/(Place::shining*M_PI/250*.875*p.nearLamps->share(q.copy,q.part));real.thrown[0]=c.x*e.x*k;real.thrown[1]=c.y*e.y*k;real.thrown[2]=c.z*e.z*k;},
        [&](const Copy& c,P at,P u,P v,P w_,P e,int id){const auto& lamps=p.nearLamps->set[size_t(c.part)].lamp;if(lamps.empty())return 0.;const NearLamps::One& l=lamps[size_t(skin::rnd(id,1,95)*(double(lamps.size())-1e-6))];const auto turn=[&](P q){return u*q.x+v*q.y+w_*q.z;};const double s=std::cbrt(c.sx*c.sy*c.sz),r=l.r*s;
            const P m=at+turn(c.at+c.u*(l.x*c.sx)+c.v*(l.y*c.sy)+c.w*(l.z*c.sz)),a=(std::abs(e.y)<.9?P{0,1,0}:P{1,0,0}).cross(e).unit(),b=e.cross(a);const double q=r*std::sqrt(skin::rnd(id,2,95)),g_=6.283185307*skin::rnd(id,3,95);const P from=m+a*(q*std::cos(g_))+b*(q*std::sin(g_))+e*(r*1.02);
            Found h;h.t=r*2.06;if(!f.trace(p.root,from,e*-1.,0,h)||h.mat!=Lamp||!h.what)return 0.;{const P w=h.what->c-h.local,o=h.ax[0]*w.x+h.ax[1]*w.y+h.ax[2]*w.z,hit=from-e*h.t-m;if(std::min((hit+o).size(),(hit+o*s).size())>.2*r+.02)return 0.;}      // a neighbour is not the lamp that was drawn
            Found z;z.t=4000;return f.trace(p.root,from-e*(h.t-.01*r),e,0,z,true)?0.:M_PI*r*r*double(lamps.size());},[](int a,int b){return skin::rnd(a,b,99);});
        std::fprintf(glowLog(),"PERI_CIV_FARGLOW: %zu large groups measured with %lld rays in %.2f s, %.1f thread s\n",g.big.size(),rays,std::chrono::duration<double>(std::chrono::steady_clock::now()-start_).count(),cpu()-c0);
        std::fprintf(glowLog(),"PERI_CIV_FARGLOW: colour of thrown light over the lamps alone: red %.2f, blue %.2f\n",g.townWarm[0],g.townWarm[1]);for(int b=0;b<3&&!kept;++b)std::fprintf(glowLog(),"PERI_CIV_FARGLOW: lamp discs from %d degrees: by lot %.4g m2, by hits %.4g m2 (%.0f hits), said by the 30 m groups %.4g m2\n",b==0?7:b==1?45:80,g.proof[b][0],g.proof[b][1],g.proof[b][3],g.proof[b][2]);
        if(file&&!kept&&number("PERI_CIV_GLOWS_MAKE",0)>0)std::fprintf(glowLog(),"PERI_CIV_FARGLOW: %s\n",g.save(file,key)?"measured figures written":"measured figures could NOT be written");
        const double unit=Place::shining*M_PI/250*.875;const P pane=windowLight(21);for(int b=0;b<3;++b){const auto& t=g.total[b];std::fprintf(glowLog(),"PERI_CIV_FARGLOW: whole town from %d degrees: area %.4g m2; light in units (79.6 cd/m2) x m2, luminance: lamp bodies %.4g, thrown %.4g, windows at 21 h %.4g; true over said: %.2f %.2f %.2f\n",b==0?7:b==1?45:80,t[0],t[1]*unit,t[2]*unit,t[3]*(.2126*pane.x+.7152*pane.y+.0722*pane.z),t[4],t[5],t[6]);}
        for(int c=0;c<3;++c){std::fprintf(glowLog(),"PERI_CIV_FARGLOW: small groups, %s, true over said at 1, 4, 16, 64 m from 7, 45, 80 degrees:",c==0?"lamp bodies":c==1?"thrown":"windows");for(int w=0;w<4;++w)std::fprintf(glowLog(),"  %.2f %.2f %.2f",g.townFine[w][0][c],g.townFine[w][1][c],g.townFine[w][2][c]);std::fprintf(glowLog(),"\n");}}

    std::fprintf(glowLog(),"PERI_CIV_FARGLOW: %.1f MB of groups, %.1f MB of lamps, %.2f s\n",g.bytes()/1e6,p.nearLamps->bytes()/1e6,std::chrono::duration<double>(std::chrono::steady_clock::now()-began).count());
    if(const char* to=std::getenv("PERI_CIV_FARGLOW_LIST"))if(std::FILE* out=std::fopen(to,"w")){
        std::fprintf(out,"ALL discs seen level %.0f, 45 %.0f, above %.0f; thrown %.0f %.0f %.0f; %.1f MB\n",g.all[0],g.all[1],g.all[2],g.all[3],g.all[4],g.all[5],g.bytes()/1e6);
        std::map<int,int> many;std::vector<int> open{p.root};std::vector<char> known(f.part.size(),0);while(!open.empty()){const int k=open.back();open.pop_back();if(known[size_t(k)])continue;known[size_t(k)]=1;for(const Copy& c:f.part[size_t(k)].copy){++many[c.part];if(f.part[size_t(c.part)].copy.size()>10000)open.push_back(c.part);}}
        for(const auto& [k,n]:many)if(!g.node[size_t(k)].empty()&&n>200){const auto& m=g.node[size_t(k)][0];std::fprintf(out,"GLOW PART %d copies %d top %.0f walls %.0f glass %.3f seen %.2f %.2f %.2f thrown %.2f %.2f %.2f size %.0f\n",k,n,double(m.top)*m.area[3]/255,double(m.top)*(m.area[0]+m.area[1]+m.area[4]+m.area[5])/255,m.glass/255.,double(m.disc[0]),double(m.disc[1]),double(m.disc[2]),double(m.disc[3]),double(m.disc[4]),double(m.disc[5]),double(m.size));}std::fclose(out);}
}
static void seaList(const View& v,Dots& q){SeaDots::of(v.at).list(v,q);}
static float seaSeen(const View& v,const Dots::Dot& q){return SeaDots::seen(v,q);}
void Dots::tell()const{
    if(!clock||!number("PERI_CIV_CHECK",0))return;std::vector<std::pair<long long,int>> t;long long all=0;for(int i=0;i<nx*ny;++i){t.push_back({clock[size_t(i)].load(),i});all+=t.back().first;}if(!all)return;std::sort(t.begin(),t.end());
    const auto [most,at]=t.back();std::fprintf(stderr,"PERI_CIV: points, thread milliseconds by tile of 32 x 32 pixels: all %.1f, median tile %.3f, slowest %.3f at pixel %d %d with %d points\n",all/1e6,t[t.size()/2].first/1e6,most/1e6,at%nx*side+side/2,at/nx*side+side/2,first[size_t(at+1)]-first[size_t(at)]);
}
struct DotClock {std::atomic<long long> list{0},area{0},add{0},asked{0};~DotClock(){if(list)std::fprintf(stderr,"PERI_CIV thread milliseconds: small lamps: list %.1f, hidden or not %.1f for %lld points, all of points() %.1f\n",list/1e6,area/1e6,asked.load(),add/1e6);}};
static DotClock dotClock;
bool points(const View& v,const Rays& r,int lanes,unsigned bits,const float back[],bool late,float add[3][most],float metres[most]){
    if(pointing()!=1||!v.kept)return false;
    Span all_{dotClock.add};std::call_once(v.kept->dotted,[&]{Span s{dotClock.list};dotsOf(v);});const Dots& q=*v.kept->dots;if(q.dot.empty())return false;bool any=false;
    const auto spline=[](double t){t=std::abs(t);return t<1?(4+t*t*(3*t-6))/6:t<2?(2-t)*(2-t)*(2-t)/6:0.;};      // the stars' weights: cubic, over 4 pixels, their sum is one
    constexpr double a2=.00145*.00145,most2=.0031*.0031;
    for(int i=0;i<lanes;++i){
        const P d=v.at.inside({r.d[0][i],r.d[1][i],r.d[2][i]});const double z=d.dot(v.ahead);if(!(z>0))continue;
        const double x=d.dot(v.right)/z*v.scale+v.w*.5,y=v.h*.5-d.dot(v.over)/z*v.scale;const auto t0=std::chrono::steady_clock::now();const int tx=int(std::floor(x/Dots::side)),ty=int(std::floor(y/Dots::side));if(tx<0||ty<0||tx>=q.nx||ty>=q.ny)continue;
        P sum{0,0,0};double way=0,weight=0;
        for(int k=q.first[size_t(ty*q.nx+tx)];k<q.first[size_t(ty*q.nx+tx+1)];++k){
            const int id=q.list[size_t(k)];const Dots::Dot& o=q.dot[size_t(id)];const double dx=x-o.x,dy=y-o.y;if(std::abs(dx)>=o.reach||std::abs(dy)>=o.reach)continue;
            if((back[i]>o.far*1.1f)!=late||(!(bits>>i&1)&&r.far[i]<o.far*.997f-1.f))continue;      // second: land in front of it
            const P e=d-o.way;const double chord=e.dot(e),fade=std::clamp((1-chord/most2)*4,0.,1.);
            const double w=.985*o.peak*spline(dx)*spline(dy)+.015*(a2/M_PI)*(1+a2/most2)*fade*fade*(3-2*fade)/((a2+chord)*(a2+chord));if(!(w>0))continue;
            float area=q.seen[size_t(id)].load(std::memory_order_relaxed);if(area<0){Span s{dotClock.area};++dotClock.asked;area=o.a<0?seaSeen(v,o):seenShare(v,o);q.seen[size_t(id)].store(area,std::memory_order_relaxed);}      // two threads may both ask: the answer is the same
            if(area>0){const P l=o.light*(w*area);const double k=l.x+l.y+l.z;sum=sum+l;way+=k*o.far;weight+=k;}
        }
        q.clock[size_t(ty*q.nx+tx)].fetch_add((std::chrono::steady_clock::now()-t0).count(),std::memory_order_relaxed);
        if(sum.x+sum.y+sum.z>0){any=true;add[0][i]=float(sum.x);add[1][i]=float(sum.y);add[2][i]=float(sum.z);metres[i]=float(way/weight);}
    }
    return any;
}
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
void lampShade(const View& v,const Probe& q,float radius,int count,const float live[],int lamp,float hidden[]){
    static const bool fast=number("PERI_CIV_LAMPRAY",1)!=0&&number("PERI_CIV_CLEAR",0)==0,test=number("PERI_CIV_LAMPTEST",0)!=0;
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
