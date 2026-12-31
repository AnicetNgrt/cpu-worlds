#include <optional>
#include <immintrin.h>
extern "C" __attribute__((weak)) int peri_still_sample(const float* forward,double time);
#ifdef __linux__
#include <malloc.h>
#endif
#include <cstdint>
#include <cstring>
// The new city behind civ-city.hpp: houses of the kit (civ/structure/house_at.hpp), streets, rays. Compiled on its own.
//   PERI_CIV_PLACE   text written by eng.py from the plan's starter.json; must exist when PERI_CIV=1
//   PERI_CIV_OPEN=n  rays for the visible share of the sky, usual 6     PERI_CIV_SUN=n  rays across the main sun's disc, usual 4
//   PERI_CIV_PROBE=f appends where the engine's land was hit (metres from the planet's centre), to compare heights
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
#include "rooms.hpp"
#include "cloth.hpp"
#include "wood.hpp"
#include "civ/worlds/engine/metal.hpp"                              // full path: the renderer has a metal.hpp of its own
#include <unordered_map>
#include "civ-widetree.hpp"
#include "civ-form.hpp"
#include "civ-lampray.hpp"
#include "civ-lakelight.hpp"                                      // light of glowing ground, PERI_ROCK_GLOW
#include "civ-airtable.hpp"
#include "civ/rock/ground.hpp"
#include "civ-sunlist.hpp"                                         // shadowkeep: PERI_CIV_SUNLIST=1
#include "civ-closed.hpp"                                          // shadowkeep: PERI_CIV_CLOSED=1, 2, 3
#include "civ-points.hpp"                                          // PERI_CIV_POINTS=1: lamps smaller than a pixel
#include "civ-ahead.hpp"
#include "civ-means-file.hpp"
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
static int pointing(){static const int on=number("PERI_CIV_POINTS",0);return on;}
static bool pointView(){static const bool on=number("PERI_CIV_POINTVIEW",1)>0;return on;}      // 0: lamps seen directly stay with the rays, the list serves the water alone
      // lamps smaller than a pixel. 1: on. 3, only for measuring: small and large bodies black, no points
struct ShopFronts {static bool on(){return false;}};struct NoHours {std::vector<int> ofLamp;bool burns(size_t,double)const{return true;}};      // this place knows no shop hours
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
    struct Shine {int form;P lo,hi;};std::vector<Shine> shining;            // forms with lamps of their own (Form::litBox), and what those can reach, in the form's axes
    void shine_(){shining.clear();for(size_t i=0;i<all.size();++i){Shine s{int(i),{},{}};if(all[i].form->litBox(s.lo,s.hi))shining.push_back(s);}}
    void close(){close_();shine_();}
    wide::Tree eight;                                                  // the same boxes, eight to a node: PERI_CIV_CROWDWIDE=1
    void close_(){if(all.empty())return;split(0,int(all.size()));if([]{static const bool q=[]{const char* n=std::getenv("PERI_CIV_CROWDWIDE");return n&&*n=='1';}();return q;}()){eight.clear();for(size_t i=0;i<all.size();++i){const Box3 b=around(all[i]);eight.add(int(i),b.lo,b.hi);}eight.close();}}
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
    std::shared_ptr<pts::Store> small=std::make_shared<pts::Store>();NoHours shopList;std::vector<More> more;std::vector<LampSpot> lamps;                  // from PERI_CIV_EXTRA: `lot` per house in the order of place.txt, `lamp` per street lamp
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
            lamps.push_back({{float(p.x),float(p.y),float(p.z)},{float(power.x),float(power.y),float(power.z)},float(std::max({a,b,c}))});
            if(pointing()){                                             // the same brightness as the body has in trace()
                const P face=tint(p,std::max({s.h.x,s.h.y,s.h.z}))*(shining*M_PI/250);const double r=s.kind==Oval?std::max({a,b,c}):std::sqrt(a*a+b*b+c*c);
                small->bulb.push_back({{float(p.x),float(p.y),float(p.z)},{float(face.x),float(face.y),float(face.z)},{0,0,0},float(r),float(std::max({s.h.x,s.h.y,s.h.z})),float(M_PI*r*r*1.0201),int(lamps.size()-1),false});
            }
            // Under a hood (Houses2::hood: body .85 r, r, .85 r; opening 2 r wide, .35 r below the middle) the metal inside sends light down too.
            // It catches .59 of the body's light; dark bronze returns about .12 of that, a quarter meets the body again: .2 of the body's own strength straight down. White enamel would give over 1.
            if(s.kind==Oval&&s.h.x==s.h.z&&std::abs(s.h.x-.85*s.h.y)<1e-6){
                const P down=v.unit()*-1.,o=p+down*(.35*b);LampSpot l{{float(o.x),float(o.y),float(o.z)},{float(power.x*.2),float(power.y*.2),float(power.z*.2)},float(1.9*b)};
                l.aim[0]=float(down.x);l.aim[1]=float(down.y);l.aim[2]=float(down.z);l.edge=0;l.full=1;l.reach=12;lamps.push_back(l);
            }
        }
        if(deep<12)for(const Copy& c:q.copy){const auto turn=[&](P e){return u*e.x+v*e.y+w*e.z;};lampsOf(c.part,at+turn(c.at),turn(c.u*c.sx),turn(c.v*c.sy),turn(c.w*c.sz),deep+1);}
    }
    // A street lamp: post or wall bracket, arm, hood, and the glowing body under it.
    static void streetLamp(Build& b,P foot,P to,double high,bool post){
        const P top=foot+P{0,high,0},tip=top+to*.6;if(post){b.rod(foot-P{0,.3,0},top,.045,Dark);b.rod(foot-P{0,.1,0},foot+P{0,.35,0},.08,Dark);}
        b.rod(top-(post?P{0,.02,0}:to*.05),tip,.025,Dark);b.rod(top-P{0,.45,0}+(post?P{0,0,0}:to*.0),top+to*.35,.015,Dark);b.rod(tip,tip-P{0,.12,0},.015,Dark);Houses2::hood(b,tip-P{0,.38,0},.14);
    }
    HouseKit kit{1};int root=-1;closed::Town shut;int baseOf=-1;P origin,east,up,north;double zero=0;struct {int number=-1,slab=-1;P end,along;double run=0;} before;std::vector<Floor> floors;std::vector<Cut> cuts,homes;Box3 box;struct Ball {P c;double r;bool lit;std::string kind;};std::vector<Ball> balls;      // one round every form, for all times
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
        if(!m||!m->planned){fair::once("plan","house "+std::to_string(l.seed)+" has no `plan` line, left out");return {};}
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
        const char* name=std::getenv("PERI_CIV_PLACE");if(!name)stop("PERI_CIV_PLACE is not set");std::FILE* f=std::fopen(name,"r");if(!f)stop(std::string("cannot open ")+name);{bool lost=false;f=fair::open(f,name,true,[](const char* q){return maker(q)!=nullptr;},&lost);if(lost)stop(std::string("no origin or axes in ")+name);}
        char what[32];Build all;int houses=0;
        struct Post {P at,to;double high;bool post;};std::vector<Post> posts;std::vector<End> ends;std::vector<Block> blocks;struct Grand {std::string name;P at;double spin;};std::vector<Grand> grand;
        if(const char* extra=std::getenv("PERI_CIV_EXTRA")){
            std::FILE* g=std::fopen(extra,"r");if(!g)stop(std::string("cannot open ")+extra);g=fair::open(g,extra,false,[](const char*){return true;});
            while(std::fscanf(g,"%31s",what)==1){
                double v[12];const std::string k=what;const auto read=[&](int n){for(int i=0;i<n;++i)if(std::fscanf(g,"%lf",v+i)!=1)stop("bad line "+k+" in "+extra);};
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
                if(k=="great"){char who[32];if(std::fscanf(g,"%31s%lf%lf%lf%lf",who,v,v+1,v+2,v+3)!=5)stop("bad line great in "+std::string(extra));grand.push_back({who,{v[0],v[1],v[2]},v[3]});continue;}      // name, x, underside, z north, spin
                const int n=k=="lot"?6:k=="lamp"?7:k=="plan"?9:k=="block"?11:0;if(!n){fair::once("word in extra","unknown word "+k+" in "+extra+", line left out");fair::skipLine(g);continue;}for(int i=0;i<n;++i)if(std::fscanf(g,"%lf",v+i)!=1)stop("bad line "+k+" in "+extra);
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
            for(const Grand& q:grand){size_t i=0;while(i<great.work.size()&&great.work[i].name!=q.name)++i;if(i==great.work.size()){fair::once("great","no great work "+q.name+" in "+works+", left out");continue;}
                const std::vector<Copy> c=great.at(int(i),q.at,q.spin);all.copies.insert(all.copies.end(),c.begin(),c.end());
                std::fprintf(stderr,"PERI_CIV: great work %s, %zu pieces, %d houses, built in %.2f s\n",q.name.c_str(),c.size(),great.work[i].houses,std::chrono::duration<double>(std::chrono::steady_clock::now()-begun).count());}
#else
            stop("this program has no great works");
#endif
        }
        while(std::fscanf(f,"%31s",what)==1){
            const std::string k=what;double v[12];const auto read=[&](int n){for(int i=0;i<n;++i)if(std::fscanf(f,"%lf",v+i)!=1)stop("bad line "+k+" in "+name);};
            if(k=="gone"){read(1);const int w=int(v[0]);if(w==0){++houses;}else if(w==1){}else{}}      // a line that could not be read: its neighbours keep their numbers
            else if(k=="origin"){read(4);origin={v[0],v[1],v[2]};zero=v[3];}
            else if(k=="axes"){read(9);east={v[0],v[1],v[2]};up={v[3],v[4],v[5]};north={v[6],v[7],v[8]};}
            else if(k=="house"){                                     // x, street level, z north, spin, width, depth, low, high, epoch, frame, street, seed
                read(12);Lot l;l.at={v[0],v[1],v[2]};l.spin=v[3];l.wide=v[4];l.deep=v[5];l.low=v[6];l.high=v[7];l.epoch=int(v[8]);l.frame=int(v[9]);l.street=int(v[10]);l.seed=unsigned(v[11]);
                if(!more.empty()){if(size_t(houses)>=more.size()){fair::once("lots","fewer lots than houses in PERI_CIV_EXTRA");more.resize(size_t(houses)+1);}const More& m=more[size_t(houses)];l.use=m.use;l.free=m.free;for(int i=0;i<4;++i)l.ground[i]=m.ground[i];}
                const std::vector<Copy> built=build(l,more.empty()?nullptr:&more[size_t(houses)]);all.copies.insert(all.copies.end(),built.begin(),built.end());++houses;shut.add(kit,built,l.low,baseOf);
                floors.push_back({l.at.x,l.at.z,std::cos(l.spin),-std::sin(l.spin),l.wide/2,l.deep/2,l.low,l.at.y+l.high});
                cuts.push_back({l.at.x,l.at.z,std::cos(l.spin),-std::sin(l.spin),l.wide/2,l.deep/2,l.at.y,0,std::max(6.,l.high)});homes.push_back(cuts.back());{Foot t{l.at.x,l.at.z,std::cos(l.spin),-std::sin(l.spin),l.wide/2,l.deep/2,{}};for(int i=0;i<4;++i)t.level[i]=std::isfinite(l.ground[i])?l.ground[i]:l.at.y;feet.push_back(t);}      // no hillside inside a house either: from its street level up
            }else if(k=="way"){read(8);way(all,{v[0],v[1],v[2]},{v[3],v[4],v[5]},v[6],int(v[7]));}
            else if(k=="wall"){read(10);wall(all,v);for(int q=0;q<2;++q)ends.push_back({v[2*q],v[2*q+1],v[4+q],v[6+q],v[8],std::atan2(v[3]-v[1],v[2]-v[0]),v[9]});}
            else if(k=="form"){                                      // name, x, y, z north, spin, seed
                char kind[32];if(std::fscanf(f,"%31s",kind)!=1)stop(std::string("bad line form in ")+name);read(5);
                const Make m=maker(kind);if(!m)stop(std::string("no form is called ")+kind);wishes.push_back({m,{v[0],v[1],v[2]},v[3],unsigned(v[4])});{const auto made=m(unsigned(v[4]),0);balls.push_back({{v[0],v[1],v[2]},made?made->ball():0.,made&&made->lit(),kind});}      // asked for once now: what it reads from disk is read before the first picture
            }else if(k=="cut"){read(8);cuts.push_back({v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7]});}
            else{fair::once("word in place","unknown word "+k+" in "+name+", line left out");fair::skipLine(f);}
        }
        if(const char* crowd=std::getenv("PERI_CIV_PEOPLE");crowd&&*crowd){const size_t before=wishes.size();      // the people of the place, in a file of their own (people-maker.hpp)
            const std::string bad=people::read(crowd,[&](Make m,double x,double y,double z,double spin,unsigned seed){if(wishes.size()>=16384)stop("too many forms");wishes.push_back({m,{x,y,z},spin,seed});});if(!bad.empty())stop(bad);civ::life::warmHeads(wishes.size()-before,[&](size_t i){const auto& q=wishes[before+i];q.make(q.seed,0);});}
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
        double bytes=0;for(const Part& q:kit.lib.f.part)bytes+=double(q.solid.size()*sizeof(Solid)+q.copy.size()*sizeof(Copy)+q.node.size()*sizeof(Part::Node)+q.order.size()*4);
        std::fprintf(stderr,"PERI_CIV: %zu stored parts, %.1f MB, of these %.1f MB for the town's %zu copies; made in %.2f s\n",kit.lib.f.part.size(),bytes/1e6,kit.lib.f.part[root].copy.size()*sizeof(Copy)/1e6,kit.lib.f.part[root].copy.size(),std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count());
        kit.slim();
    }
};
static void joints(const Place&);
static const Place& place(){static const Place p;static const bool told=(joints(p),true);(void)told;return p;}
static const Rooms& rooms(){static const Rooms r;return r;}
// Light from sky and walls at one pixel. Each pixel of a 4 x 4 block has its own directions; their mean over the block's 16 sets,
// taken only from the same surface, has no pattern. Kept per picture, because neighbours are asked before their own turn comes.
struct Gathered {P p,flat;double up[2]{0,0},down[2]{0,0};double seen=0;P around,aroundLand,back[2];bool any=false;P toward;int rays=0;};
struct GatheredSmall {P p,flat,around,back[2],toward;float land[3];unsigned char upFree,upAll,downFree,downAll,free,rays,any;      // keepsmall-patch.py: Gathered as the picture's store keeps it
    static unsigned char count(double share,int n){return static_cast<unsigned char>(std::lround(share*n));}
    void keep(const Gathered& g){p=g.p;flat=g.flat;around=g.around;back[0]=g.back[0];back[1]=g.back[1];toward=g.toward;land[0]=float(g.aroundLand.x);land[1]=float(g.aroundLand.y);land[2]=float(g.aroundLand.z);
        const int n=g.rays;upFree=count(g.up[0],n);upAll=count(g.up[1],n);downFree=count(g.down[0],n);downAll=count(g.down[1],n);free=count(g.seen,n);rays=static_cast<unsigned char>(n);any=g.any;}
    double seen()const{return double(free)/rays;}
    void split(double up[2],double down[2])const{const double n=rays;up[0]=upFree/n;up[1]=upAll/n;down[0]=downFree/n;down[1]=downAll/n;}};
static_assert(sizeof(GatheredSmall)==168);
struct Shares {float seen[2][most],land[3][most];};static thread_local Shares shares_;      // shares-patch.py: what the hits of this thread's last trace() see of the sky and of the land, each 1 in the open; land that comes over walls
static bool splitShade(){static const bool on=number("PERI_CIV_SHADE",0)>0;return on;}
// Zeroed memory page by page as it is touched: a store for every pixel costs nothing where nobody asks (150 MB a picture before).
template<class T> struct Pages {T* p;explicit Pages(size_t n):p(static_cast<T*>(std::calloc(n,sizeof(T)))){if(!p)throw std::bad_alloc();}~Pages(){std::free(p);}Pages(const Pages&)=delete;Pages& operator=(const Pages&)=delete;T& operator[](size_t i){return p[i];}};
struct Glint {float free,sky[3],sun[2][3],shine[3],n[3],high,any;};                    // what the mirror rays of one water pixel met; all zero: no water there
struct Met {float at[3],odds;std::uint32_t sky,sun[2],shine;};             // one mirror ray: the point it met, seen from the eye; how likely its own pixel was to choose it (below 0: nothing met, open sky); light as three numbers with one exponent
struct Fit {static constexpr int most=6;float p[3],n[3],t,var,high;int many,open;Met ray[most];};      // the rays of one water pixel; many 0: no water there
static std::uint32_t tight(const P& c){const double m=std::max({c.x,c.y,c.z});if(!(m>0))return 0;int e;std::frexp(m,&e);e=std::clamp(e,-15,16);const double k=std::ldexp(511.,-e);const auto q=[&](double x){return std::uint32_t(std::clamp(x*k+.5,0.,511.));};return q(c.x)|q(c.y)<<9|q(c.z)<<18|std::uint32_t(e+15)<<27;}
struct Powers {float of[32];Powers(){for(int e=0;e<32;++e)of[e]=std::ldexp(1.f/511,e-15);}};static const Powers powers;      // the same numbers as ldexp() each time
static inline void loose(std::uint32_t c,float f,float* o){if(!c)return;const float k=f*powers.of[c>>27];o[0]+=k*float(c&511);o[1]+=k*float(c>>9&511);o[2]+=k*float(c>>18&511);}
// The rays of 16 x 8 pixels. The whole program holds a fixed number of these blocks, whatever the number of players and pictures; a block that had to make way is made again and comes out the same, as it hangs on picture and pixel alone.
struct FitBlock {static constexpr int across=16,down=8;unsigned long long mark=0;int at=-1;std::atomic<unsigned char> made[across*down]{};Fit fit[across*down]{};struct Head {P n,flat;double t,spread;};std::atomic<unsigned char> known[across*down]{};Head head[across*down]{};};      // head: the water at the pixel middle, if the light from the sky found it first
static unsigned long long markOf(const std::vector<double>& k){unsigned long long h=0x9E3779B97F4A7C15ull;for(double x:k){unsigned long long q;std::memcpy(&q,&x,8);h^=q;h*=0xBF58476D1CE4E5B9ull;h^=h>>29;h*=0x94D049BB133111EBull;h^=h>>32;}return h;}
struct Dots;
static int skySets(){static const int n=number("PERI_CIV_SKYSETS",16)==64?64:16;return n;}      // different sets of sky directions among neighbouring pixels
// PERI_CIV_SKYSETS=64: the sky light of a picture, one record per pixel and one half smoothed row, in pages made where they are needed. Every field of Gathered is in here (sky64.py reads them from it).
struct Wide {
    static constexpr int N=21,cw=32,ch=16;
    static void keep(const Gathered& g,float* v){const float f[N]={float(g.up[0]),float(g.up[1]),float(g.down[0]),float(g.down[1]),float(g.seen),float(g.around.x),float(g.around.y),float(g.around.z),float(g.aroundLand.x),float(g.aroundLand.y),float(g.aroundLand.z),float(g.back[0].x),float(g.back[0].y),float(g.back[0].z),float(g.back[1].x),float(g.back[1].y),float(g.back[1].z),float(g.toward.x),float(g.toward.y),float(g.toward.z),float(g.rays)};std::copy(f,f+N,v);}
    static void read(const double* q,double u,Gathered& g){g.up[0]=q[0]*u;g.up[1]=q[1]*u;g.down[0]=q[2]*u;g.down[1]=q[3]*u;g.seen=q[4]*u;g.around.x=q[5]*u;g.around.y=q[6]*u;g.around.z=q[7]*u;g.aroundLand.x=q[8]*u;g.aroundLand.y=q[9]*u;g.aroundLand.z=q[10]*u;g.back[0].x=q[11]*u;g.back[0].y=q[12]*u;g.back[0].z=q[13]*u;g.back[1].x=q[14]*u;g.back[1].y=q[15]*u;g.back[1].z=q[16]*u;g.toward.x=q[17]*u;g.toward.y=q[18]*u;g.toward.z=q[19]*u;g.rays=int(std::lround(q[20]*u));}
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
    int sample=0;                                                      // which picture of a standing camera: turns the ray pattern, 0 = as ever
    std::once_flag dotted;std::shared_ptr<Dots> dots;                   // PERI_CIV_POINTS: the small lamps of this picture
    std::vector<double> key;int w=0,h=0;Pages<GatheredSmall> at;Pages<std::atomic<unsigned char>> state;Pages<Glint> glint;Pages<std::atomic<unsigned char>> drawn;const unsigned long long mark=markOf(key);struct LampTile {unsigned long long mark=0;int block=-1;bool water=false;int many=0;std::vector<float> at[11];std::vector<int> twig;};      // lamps the water of 8 x 8 pixels can mirror at all: place from the eye, half size, colour times candela, 1 for a single lamp; its group in the tree
    std::once_flag baked;std::unique_ptr<peri::civ::SkyStore> store;      // 0 nobody, 1 being made, 2 ready
    Kept(std::vector<double> k,int w_,int h_):key(std::move(k)),w(w_),h(h_),at(size_t(w_)*h_),state(size_t(w_)*h_),glint(size_t(w_)*h_),drawn(size_t(w_)*h_){}
};
// What of a place counts in a picture. giant: a form that reaches well beyond the town; without one everything goes the town's usual way.
struct Counts {bool town=true,giant=false,quick=true;P middle{0,0,0};double half=0;std::vector<std::pair<P,double>> big;
    // Could one of the giants stand between here and a sun? Their balls against a cone wider than any sun's disc; nearly all land answers no without a single ray.
    bool between(P p,const P* sun)const{for(const auto& b:big)for(int k=0;k<2;++k){const P c=b.first-p;const double t=c.dot(sun[k]);if(t>-b.second&&(c-sun[k]*t).size()<b.second+.05*std::max(t,0.))return true;}return false;}
    // Does a look from p along d pass one of the giants at all? wide: half a pixel at one metre.
    bool past(P p,P d,double wide)const{for(const auto& b:big){const P c=b.first-p;const double t=c.dot(d);if(c.size()<=b.second||(t>0&&(c-d*t).size()<=b.second+2*wide*t))return false;}return true;}};
struct View {const Place& at;P eye,sun[2];double radius[2];int open,rays;double reach;std::FILE* probe;std::shared_ptr<const Crowd> forms;double hour;int more;bool turn;P ahead,right,over;double scale;int w,h;std::shared_ptr<Kept> kept;int test=0;std::shared_ptr<const sunlist::Picture<Crowd>> list,shut;Counts what;double now=0;
    bool hits(P o,P d,double from,Found& h,bool any=false)const{return what.town&&at.trace(o,d,from,h,any);}
    int cellOf(P d)const{const double z=d.dot(ahead);if(z<=0)return 0;const int x=int(std::floor(d.dot(right)/z*scale+w*.5)),y=int(std::floor(d.dot(over)/z*scale+h*.5));return (x&3)|(y&3)<<2;}};      // place of a pixel in its 4 x 4 block
// PERI_CIV_GUESTLIGHT=1: a ship's lamps light what stands on it, and that throws its shadow in their light.
static bool guestLight(){static const bool on=[]{const char* e=std::getenv("PERI_CIV_GUESTLIGHT");return e&&std::atoi(e)>0;}();return on;}
struct GuestsOf {                                                 // for as long as it lives, shadow rays to the lamps of `ship` also meet all other forms
    const Crowd& all;const Posed& ship;civcity::Guests was=civcity::guests;
    GuestsOf(const Crowd& a,const Posed& s):all(a),ship(s){civcity::guests={this,[](const void* w,P o,P d,double from,double far){const GuestsOf& g=*static_cast<const GuestsOf*>(w);const P O=g.ship.back(o)+g.ship.at,D=g.ship.back(d);
        return g.all.walk(O,D,from,far,[&](const Posed& e){if(&e==&g.ship)return false;const P a=e.into(O-e.at),b=e.into(D);return e.near(a,b,from,far)&&e.form->blocks(a,b,from,far,0);});}};}
    ~GuestsOf(){civcity::guests=was;}
    GuestsOf(const GuestsOf&)=delete;};
static bool shines(const Crowd& all,const Posed& q){for(const auto& s:all.shining)if(&q==&all.all[size_t(s.form)])return true;return false;}
// Light of all ships' lamps on a white surface at p towards m (axes of the place); px: a pixel there in metres, angle: per metre of distance.
static P lampsOnGuest(const View& v,P p,P m,double px,double angle){
    struct Back {civcity::Lens was=civcity::lens;~Back(){civcity::lens=was;}} back;P sum{0,0,0};
    for(const auto& s:v.forms->shining){const Posed& q=v.forms->all[size_t(s.form)];const P a=q.into(p-q.at);if(!(a.x>=s.lo.x&&a.x<=s.hi.x&&a.y>=s.lo.y&&a.y<=s.hi.y&&a.z>=s.lo.z&&a.z<=s.hi.z))continue;
        civcity::lens={q.into(v.eye-q.at),1/v.scale,{q.into(v.sun[0]),q.into(v.sun[1])},v.hour,civcity::evening(v.sun[0].y,v.sun[1].y,v.hour),v.now};const GuestsOf hold(*v.forms,q);sum=sum+q.form->lamplight(a,q.into(m),px,angle);}
    return sum;}
static bool meet(const View& v,P o,P d,double from,double far,double pixel,FormHit& best){
    bool any=false;const bool guests=guestLight()&&!v.forms->shining.empty();
    v.forms->walk(o,d,from,far,[&](const Posed& q){
        const P a=q.into(o-q.at),b=q.into(d);civcity::lens={q.into(v.eye-q.at),1/v.scale,{q.into(v.sun[0]),q.into(v.sun[1])},v.hour,civcity::evening(v.sun[0].y,v.sun[1].y,v.hour),v.now};FormHit h;
        const bool ship=guests&&shines(*v.forms,q);std::optional<GuestsOf> hold;if(ship)hold.emplace(*v.forms,q);
        if(q.near(a,b,from,far)&&q.form->trace(a,b,from,far,pixel,h)&&h.t<far){far=h.t;best=h;best.guest=guests&&!ship;best.flat=q.back(h.flat);best.normal=q.back(h.normal);best.paneN=q.back(h.paneN);any=true;}
        return false;
    });
    return any;
}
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
static bool dark(const View& v){return civcity::evening(v.sun[0].y,v.sun[1].y,v.hour);}         // the lamps come on when both suns are low
static void glowing(Crowd& c){                                      // signs and holograms: their light, and which of them shine in the air
#ifdef CIV_GLOW
    for(size_t i=0;i<c.all.size();++i)if(const auto* b=dynamic_cast<const glow::Bright*>(c.all[i].form.get())){
        const Posed& q=c.all[i];c.airy.push_back(int(i));
        for(const auto& s:b->spots()){const P at=q.at+q.back(s.at),aim=q.back(s.aim);LampSpot l;l.at[0]=float(at.x);l.at[1]=float(at.y);l.at[2]=float(at.z);l.aim[0]=float(aim.x);l.aim[1]=float(aim.y);l.aim[2]=float(aim.z);
            l.power[0]=float(s.power.x);l.power[1]=float(s.power.y);l.power[2]=float(s.power.z);l.size=float(s.size);l.edge=float(s.edge);l.full=float(s.full);l.reach=float(s.reach);c.light.push_back(l);}
    }
#endif
}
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
static double hourOf(const Place& p,const float* a,const float* b){const double far_=p.origin.size();const int body_=far_<5e6?2:far_<10.5e6?0:far_<12.5e6?4:far_<15e6?3:1;const double up[3]={p.up.x,p.up.y,p.up.z},s[3]={a[0],a[1],a[2]};return living::hour(up,a,b,body_);}
// What this file makes ahead of the picture (civ-ahead.hpp): the forms as they stand at this time, and for stills the stored sky.
struct Posing {size_t town=0;std::shared_ptr<const Crowd> kept;double when=0;std::vector<std::shared_ptr<const Form>> made;P sun[2];};
static Posing& posing(){static Posing q;return q;}
static void bake(const View& v);
static void aheadParts(){
    using peri::civ::ahead::Where;static std::once_flag once;std::call_once(once,[]{
        const auto there=[](const Where& w){const Posing& q=posing();return q.kept&&q.when==w.time;};
        peri::civ::ahead::add({"forms",0,[there](const Where& w)->size_t{if(there(w))return 0;posing().made.assign(place().wishes.size(),nullptr);return std::max<size_t>(1,place().wishes.size());},
            [](const Where& w,size_t i){if(i<place().wishes.size()){const Wish& q=place().wishes[i];posing().made[i]=q.make(q.seed,w.time);}},
            [](const Where& w){Posing& q=posing();const Place& p=place();auto fresh=std::make_shared<Crowd>();for(size_t i=0;i<q.made.size()&&i<p.balls.size();++i)if(q.made[i]){      // whoever moves out of the ball it gave would vanish too early: say so, once per kind
                    static std::vector<std::string> told;const double r=q.made[i]->Form::ball()/1.02;if(r>p.balls[i].r+1e-6&&std::find(told.begin(),told.end(),p.balls[i].kind)==told.end()){told.push_back(p.balls[i].kind);
                        std::fprintf(stderr,"PERI_CIV: form %s leaves its ball: %.2f m instead of %.2f m at time %.0f. It moves and must override Form::ball()\n",p.balls[i].kind.c_str(),r,p.balls[i].r,w.time);}}
                for(size_t i=0;i<q.made.size();++i)if(q.made[i])fresh->add({std::move(q.made[i]),p.wishes[i].at,std::cos(p.wishes[i].spin),std::sin(p.wishes[i].spin)});fresh->close();
                if(civcity::evening(q.sun[0].y,q.sun[1].y,0)&&number("PERI_CIV_LAMPS",1))fresh->light=p.lamps;q.town=fresh->light.size();glowing(*fresh);q.kept=std::move(fresh);q.when=w.time;},there});      // the suns as in dark() above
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
static bool farOn(){static const bool on=[]{const char* q=std::getenv("PERI_CIV_SEE");return !q||std::atoi(q);}();return on;}
static bool pastOn(){static const bool on=[]{const char* q=std::getenv("PERI_CIV_PAST");return !q||std::atoi(q);}();return on;}      // 0: only for measuring what the quick way out saves
static double longest(){return farOn()?1e9:std::max(1e6,2*reach());}
// PERI_CIV_TURNS=1, only for measuring: quarters of the picture's second choose the variant, so that they take turns within one program. 0 no giants, 1 no quick way out, 2 as in the game.
static int turnOf(double time){static const bool on=std::getenv("PERI_CIV_TURNS")!=nullptr;return on?int((time-std::floor(time))*4+.5)%4:2;}
static Counts counts(const Place& p,P eye,double pixel,bool town,double time){
    Counts c;c.town=town;const int turn=turnOf(time);if(!farOn()||turn==0)return c;c.quick=pastOn()&&turn!=1;
    P lo{1e30,1e30,1e30},hi{-1e30,-1e30,-1e30};const auto add=[&](P a,P b){lo={std::min(lo.x,a.x),std::min(lo.y,a.y),std::min(lo.z,a.z)};hi={std::max(hi.x,b.x),std::max(hi.y,b.y),std::max(hi.z,b.z)};};
    const P m=(p.box.lo+p.box.hi)*.5;const double whole=(p.box.hi-p.box.lo).size();if(town)add(p.box.lo,p.box.hi);
    for(const auto& b:p.balls){const double d=(b.c-eye).size();if(d>b.r&&2*b.r<pixel*d*(b.lit?.03125:.25))continue;if(town&&(b.c-m).size()+b.r<=std::max(300.,whole*1.5))continue;
        c.giant=true;c.big.push_back({b.c,b.r});const P r{b.r,b.r,b.r};add(b.c-r,b.c+r);}
    if(c.giant){c.middle=(lo+hi)*.5;c.half=(hi-lo).size()*.5;}return c;}
bool middle(double (&o)[3]){const P q=place().origin;o[0]=q.x;o[1]=q.y;o[2]=q.z;return true;}
std::shared_ptr<const View> prepare(const Camera& c,const float a[3],const float b[3],float ra,float rb){
    const Place& p=place();const P e=P{c.nearEye[0],c.nearEye[1],c.nearEye[2]}*1e6-p.origin;
    const P in=p.inside(e);const P off{std::max({p.box.lo.x-in.x,0.,in.x-p.box.hi.x}),std::max({p.box.lo.y-in.y,0.,in.y-p.box.hi.y}),std::max({p.box.lo.z-in.z,0.,in.z-p.box.hi.z})};
    const bool nearby=!((farOn()?off.size():e.size())*c.tanHalf/.55>reach());      // from the place's edge, not its middle: a sea city is 260 km wide
    const Counts what=counts(p,p.inside(e),2.*c.tanHalf/c.h,nearby,c.preciseTime());
    if(!nearby&&!what.giant)return {};                         // as far as it looks, not metres alone: binoculars bring things nearer
    if(number("PERI_CIV_CHECK",0)){                                     // is something of ours right in front of the lens?
        static std::mutex one;static P last{1e30,0,0};static double then=-1;std::lock_guard<std::mutex> hold(one);const P at=p.inside(e);
        if((at-last).size()>1e-6||then!=c.preciseTime()){last=at;then=c.preciseTime();const auto high=[&](const float* q){return std::asin(std::clamp(p.inside(P{q[0],q[1],q[2]}).unit().y,-1.,1.))*180/M_PI;};const P f{c.forward.x,c.forward.y,c.forward.z},r{c.right.x,c.right.y,c.right.z},u{c.up.x,c.up.y,c.up.z};Found best;best.t=longest();
            for(int j=-6;j<=6;++j)for(int i=-10;i<=10;++i){Found h;h.t=best.t;const P d=p.inside((f+r*(c.tanHalf*c.w/c.h*i/10.)+u*(c.tanHalf*j/6.)).unit());if(p.trace(at,d,1e-4,h)&&h.t<best.t)best=h;}
            std::fprintf(stderr,"PERI_CIV: engine time %.0f, local time %.1f h, main sun %.1f and second sun %.1f degrees high, nearest thing in view %.2f m away, material %d%s\n",then,hourOf(p,a,b),high(a),high(b),best.t,best.mat,best.t<1.5?"  <-- TOO CLOSE TO THE LENS":"");}
    }
    static std::FILE* const probe=[]{const char* n=std::getenv("PERI_CIV_PROBE");return n?std::fopen(n,"a"):nullptr;}();
    const auto sun=[&](const float* q){return p.inside(P{q[0],q[1],q[2]}).unit();};
    // Made ahead, once per picture: prepare() runs for every strip. For stills the other strips wait here, before their first ray.
    aheadParts();static std::mutex gate;std::shared_ptr<const Crowd> forms;peri::civ::ahead::Where where{{c.nearEye[0]*1e6,c.nearEye[1]*1e6,c.nearEye[2]*1e6},p.box.hi.x-p.box.lo.x,c.preciseTime(),2.*c.tanHalf/c.h};
    {std::lock_guard<std::mutex> hold(gate);Posing& q=posing();q.sun[0]=sun(a);q.sun[1]=sun(b);ahead(where);forms=q.kept;}
    // Local solar time from the main sun's place on its daily circle: 12 when it stands highest, before that it is in the east.
    const double hour=hourOf(p,a,b);
    std::shared_ptr<Kept> sky;
    if(number("PERI_CIV_EVEN",1)&&number("PERI_CIV_TURN",1)&&number("PERI_CIV_OPEN",6)>0){      // one store per picture, shared by its strips
        const P m=sun(a),q=sun(b);std::vector<double> id{e.x,e.y,e.z,double(c.forward.x),double(c.forward.y),double(c.forward.z),double(c.right.x),double(c.right.y),double(c.right.z),double(c.tanHalf),double(c.w),double(c.h),c.preciseTime(),m.x,m.y,m.z,q.x,q.y,q.z};
        static const int forced=number("PERI_CIV_PATTERN",0);const float ahead_[3]={float(c.forward.x),float(c.forward.y),float(c.forward.z)};const int sample=forced?forced:peri_still_sample?peri_still_sample(ahead_,c.preciseTime()):0;if(sample)id.push_back(sample);
        static std::mutex door;static std::shared_ptr<Kept> last;std::lock_guard<std::mutex> hold(door);if(!last||last->key!=id||number("PERI_CIV_FRESH",0))last=std::make_shared<Kept>(id,c.w,c.h),last->sample=sample;sky=last;}
    if(static const bool say=std::getenv("PERI_CIV_SUNPRINT")!=nullptr;say)std::fprintf(stderr,"PERI_CIV rays %.0f m, giant %d\n",what.giant?2*what.half:(p.box.hi-p.box.lo).size(),int(what.giant));auto made=std::make_shared<View>(View{p,p.inside(e),{sun(a),sun(b)},{ra,rb},std::clamp(number("PERI_CIV_OPEN",6),0,64),std::clamp(number("PERI_CIV_SUN",4),1,64),what.giant?2*what.half:(p.box.hi-p.box.lo).size(),probe,std::move(forms),hour,number("PERI_CIV_MORE",0),number("PERI_CIV_TURN",1)!=0,
        p.inside(P{c.forward.x,c.forward.y,c.forward.z}),p.inside(P{c.right.x,c.right.y,c.right.z}),p.inside(P{c.up.x,c.up.y,c.up.z}),c.h*.5/c.tanHalf,c.w,c.h,std::move(sky)});
    made->what=what;made->now=c.preciseTime();
    if(what.town&&sunlist::Picture<Crowd>::wanted()&&p.hollows.empty())made->list=std::make_shared<sunlist::Picture<Crowd>>(p.kit.lib.f,p.root,made->forms,made->sun,made->radius,made->eye,1/made->scale,made->reach);
    if(what.town&&p.shut.way&&p.hollows.empty())made->shut=std::make_shared<sunlist::Picture<Crowd>>(p.kit.lib.f,p.shut.root,made->forms,made->sun,made->radius,made->eye,1/made->scale,made->reach,p.shut.boxes(p.kit.lib.f),p.shut.end(p.kit.lib.f));
    if(number("PERI_CIV_TEST",0))made->test=int((c.preciseTime()-std::floor(c.preciseTime()))*64+.5);      // 64ths of the engine's time choose the test: several in one run
    if(made->kept&&number("PERI_CIV_STORE",0)){where.view=made.get();std::call_once(made->kept->baked,[&]{std::lock_guard<std::mutex> hold(gate);ahead(where);});}
    return made;
}
static bool blocked(const View& v,P o,P d,double far){
    Found h;h.t=far;if(v.hits(o,d,1e-3,h,true))return true;
    return v.forms->walk(o,d,1e-3,far,[&](const Posed& q){const P a=q.into(o-q.at),b=q.into(d);civcity::lens={q.into(v.eye-q.at),1/v.scale,{q.into(v.sun[0]),q.into(v.sun[1])},v.hour,civcity::evening(v.sun[0].y,v.sun[1].y,v.hour),v.now};return q.near(a,b,1e-3,far)&&q.form->blocks(a,b,1e-3,far,0);});
}
// Free share of a sun's disc. Fixed points on the disc: nothing flickers, the half shadow has as many steps as rays.
static double thinned(const View& v,P o,P d,double far=0){if(!(far>0))far=v.reach;                       // share of light that thin layers let through, along the sun's middle
    double f=1;v.forms->walk(o,d,1e-3,far,[&](const Posed& q){const P a=q.into(o-q.at),b=q.into(d);if(q.near(a,b,1e-3,far))f*=q.form->open(a,b,1e-3,far);return f<=0;});return f;
}
static float discOf(const View& v,int k,P from,int rays,double far=0);
static float disc(const View& v,int k,P from,int rays){
    bool veiled=true;
    if(v.shut&&v.shut->can(rays)&&(from-v.eye).size()>=v.at.shut.from){
        unsigned open=0;v.shut->free(k,from,rays,veiled,[&](P d){return v.shut->slow(from,d);},&open);if(open)open=v.at.shut.own(v.at.kit.lib.f,from,v.shut->ways(k,rays),open,v.reach);
        const float free=float(__builtin_popcount(open))/std::max(1,rays);return free>0&&veiled&&!v.forms->empty()?free*float(thinned(v,from,v.sun[k])):free;}
    const float free=v.list&&v.list->can(rays)?v.list->free(k,from,rays,veiled,[&](P d){return blocked(v,from,d,v.reach);}):discOf(v,k,from,rays);return free>0&&veiled&&!v.forms->empty()?free*float(thinned(v,from,v.sun[k])):free;}
static float discOf(const View& v,int k,P from,int rays,double far){
    if(!(far>0))far=v.reach;const P s=v.sun[k];if(rays<2)return blocked(v,from,s,far)?0.f:1.f;
    const P a=(std::abs(s.y)<.9?P{0,1,0}:P{1,0,0}).cross(s).unit(),b=s.cross(a);int seen=0;
    for(int i=0;i<rays;++i){const double r=v.radius[k]*std::sqrt((i+.5)/rays),q=2.399963*i;seen+=!blocked(v,from,(s+a*(r*std::cos(q))+b*(r*std::sin(q))).unit(),v.reach);}
    return float(seen)/rays;
}
static double bodyShare(double wide,double far,double pixel);
static bool lakeLamps(const View& v);
static P mirroredLamps(const View& v,P p,P d,P flat,P n,double t,double spread,double pix);
static const Fit& fitAt(const View& v,int i,int j);
static constexpr double SkyRay=600;      // m
// One ray: true if it leaves our city, else the light of the wall it meets, added to `sky` and `suns`.
static bool look(const View& v,double j1,double j2,P o_,P way,double far,double px_,int q,P& sky,P (&suns)[2],double* first=nullptr,P* shine=nullptr,P* land=nullptr){      // land: takes what leaves downwards after a wall. shine: for water, one wall only, with an even share of sky instead of one chance ray, and its own light
    // Up to three walls one after the other: a room behind an opening gets its light from its own floor and walls.
    struct Mark{bool was=civcity::waterRay;~Mark(){civcity::waterRay=was;}} mark;civcity::waterRay=shine!=nullptr;
    P on=o_,to=way,left{1,1,1};
    for(int turn=0;turn<3;++turn){
        Found w;w.t=turn?40:far;FormHit g;const bool wall=v.hits(on,to,1e-3,w),body=!v.forms->empty()&&meet(v,on,to,1e-3,wall?w.t:turn?40:far,px_,g);
        if(!wall&&!body){if(!turn)return true;if(blocked(v,on+to*40,to,SkyRay-40))return false;P& to_=land&&to.y<0?*land:sky;to_=to_+left;return false;}
        if(!turn&&first)*first=body?g.t:w.t;
        P m=body?g.flat:w.n;if(m.dot(to)>0)m=m*-1.;Surface o;Drape veil_;bool thin_=false;const double run=body?g.t:w.t,wide=std::max(px_,.002)*(px_>.1||turn?1:run);
        if(body)o.colour=g.colour;else if(plain())o=grey(m);else if((thin_=drape(w,wide,veil_)))o=veil_.r.s;else{wall::Cause of;of.house=homeOf(w);double wide_=wide;if(const Stored* s=stored()){of.stored(&s->onWall,v.at.above(on+to*run));if(px_>.1||turn)wide_=std::max(wide,wall::Means::to);}o=wall::surface(w.mat,w.local,w.ln.unit(),wide_,w.key,weather,of);}
        const P spot=on+to*run+m*.01,was=left;left={left.x*o.colour.x,left.y*o.colour.y,left.z*o.colour.z};
        if(shine){if(body)*shine=*shine+(g.bulb>0&&lakeLamps(v)?g.glow*bodyShare(g.bulb,run,px_):g.glow);sky=sky+left*(.42+.26*m.y);}
        for(int k=0;k<2;++k){const double z=m.dot(v.sun[k]);if(z>0&&!blocked(v,spot,v.sun[k],v.reach))suns[k]=suns[k]+left*z;
            if(thin_&&z<0&&!blocked(v,spot-m*(.02+veil_.thick),v.sun[k],v.reach)){const P c=veil_.r.through;suns[k]=suns[k]+P{was.x*c.x,was.y*c.y,was.z*c.z}*-z;}}
        if(shine)return false;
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
    if(v.kept&&v.kept->sample){j1=std::fmod(j1+v.kept->sample*.7548776662,1.);j2=std::fmod(j2+v.kept->sample*.5698402910,1.);}
}
// Sky and the walls around: rays spread by the cosine. Where one meets a wall, that wall's own sunlight comes back once.
static Gathered gather(const View& v,P p,P flat,int place){
    Gathered g;g.p=p;g.flat=flat;g.any=true;double j1,j2;turns(v,place,j1,j2);const P from=p+flat*(.004+1e-9*(p-v.eye).size()),side=(std::abs(flat.y)<.9?P{0,1,0}:P{1,0,0}).cross(flat).unit(),over=flat.cross(side);
    for(int n=v.open;;n=v.more){
        int free=0,upAll=0,upFree=0,downAll=0,downFree=0;P sky{0,0,0},land{0,0,0},toward{0,0,0},back[2]{{0,0,0},{0,0,0}};
        for(int q=0;q<n;++q){
            const double e2=(q+j1)/n,e=std::sqrt(e2),c=std::sqrt(1-e2),a=2.399963*q+.4+6.2831853*j2;const P way=flat*c+side*(e*std::cos(a))+over*(e*std::sin(a));
            ++(way.y<0?downAll:upAll);if(!look(v,j1,j2,from,way,SkyRay,.4,q,sky,back,nullptr,nullptr,splitShade()?&land:nullptr))continue;
            ++(way.y<0?downFree:upFree);
#ifdef CIV_HITS_TOWARD
            if(way.y<0){if(!splitShade())sky=sky+P{.15,.2,.13};continue;}                  // what leaves the city downwards meets land, as in sky-2: a guess for its light
#endif
            ++free;toward=toward+way;
        }
        g.up[0]=double(upFree)/n;g.up[1]=double(upAll)/n;g.down[0]=double(downFree)/n;g.down[1]=double(downAll)/n;g.aroundLand=land*(1./n);
        g.rays=n;g.seen=double(free)/n;g.toward=toward*(1./n);g.around=sky*(1./n);for(int k=0;k<2;++k)g.back[k]=back[k]*(1./n);
        if(n!=v.open||v.more<=v.open||free==n||(splitShade()&&upFree+downFree==n))return g;              // more rays only where something stands in the way
    }
}
// PERI_CIV_STORE=1: the same light from sky-1, for everything that stands still. Made by the first strip; the others wait: for stills, never for flight.
static void bake(const View& v){
    using namespace peri::civ;const auto start=std::chrono::steady_clock::now();View still=v;{auto none=std::make_shared<Crowd>();none->close();still.forms=std::move(none);}
    auto store=std::make_unique<SkyStore>();store->pixel=float(1/v.scale);SkyBake b;b.scene=&still;b.rays=number("PERI_CIV_CELL",64);b.threads=6;
    b.face=[](const void* s,const double* o,const double* d,double far,double& t,double* n){const View& w=*static_cast<const View*>(s);Found h;h.t=far;if(!w.hits({o[0],o[1],o[2]},{d[0],d[1],d[2]},1e-6,h))return false;t=h.t;n[0]=h.n.x;n[1]=h.n.y;n[2]=h.n.z;return true;};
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
static void fitHead(const View& v,int i,int j,const FormHit& w);
// One pixel's own light, seen through its middle, so that it does not matter who asks first; the maker never waits for anybody.
static const Wide::Small& smallAt(const View& v,int i,int j){
    static const bool lake=number("PERI_CIV_LAKEFIT",0)>0;Wide& wide=v.kept->wide();auto& page=wide.page(wide.smalls,i,j);auto& entry=page.value[Wide::at(i,j)];auto& state=page.state[Wide::at(i,j)];
    unsigned char none=state.load(std::memory_order_acquire);if(none==2)return entry;
    if(none==0&&state.compare_exchange_strong(none,1,std::memory_order_acq_rel,std::memory_order_acquire)){
        Gathered g;
        const P way=(v.ahead+v.right*((i+.5-v.w*.5)/v.scale)+v.over*((j+.5-v.h*.5)/v.scale)).unit();Found h;h.t=longest();FormHit form;bool found=v.at.kit.lib.f.trace(v.at.root,v.eye,way,.02,h);P n=h.n;double t=h.t;
            if(!v.forms->empty()&&meet(v,v.eye,way,.02,found?h.t:longest(),1/v.scale,form)){found=true;n=form.flat;t=form.t;if(lake&&v.what.town&&form.spread>=0)fitHead(v,i,j,form);}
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
    static const int edge=std::clamp(number("PERI_CIV_EDGE",0),0,16);
    if(edge>0)for(int n=1;n<=16&&all<4*edge-1e-9;++n){float o[Wide::N];Wide::keep(gather(v,p,flat,64|((x&7|(y&7)<<3)+29*n&63)),o);all+=4;for(int c=0;c<Wide::N;++c)q[c]+=o[c]*4.;}
    if(!(all>0))return gather(v,p,flat,64|(x&7)|(y&7)<<3);Gathered g;g.p=p;g.flat=flat;g.any=true;Wide::read(q,1/all,g);return g;
}
static const GatheredSmall& gatheredAt(const View& v,int i,int j){
        static const bool lake=number("PERI_CIV_LAKEFIT",0)>0;
        Kept& k=*v.kept;const size_t at=size_t(j)*k.w+i;unsigned char none=0;
        if(k.state[at].compare_exchange_strong(none,1)){
            const P way=(v.ahead+v.right*((i+.5-v.w*.5)/v.scale)+v.over*((j+.5-v.h*.5)/v.scale)).unit();Found h;h.t=longest();FormHit form;bool found=v.at.kit.lib.f.trace(v.at.root,v.eye,way,.02,h);P n=h.n;double t=h.t;
            if(!v.forms->empty()&&meet(v,v.eye,way,.02,found?h.t:longest(),1/v.scale,form)){found=true;n=form.flat;t=form.t;if(lake&&v.what.town&&form.spread>=0)fitHead(v,i,j,form);}
            if(found){if(n.dot(way)>0)n=n*-1.;k.at[at].keep(gather(v,v.eye+way*t,n,(i&3)|(j&3)<<2));}
            k.state[at].store(2,std::memory_order_release);
        }else while(k.state[at].load(std::memory_order_acquire)!=2)std::this_thread::yield();      // the maker never waits for anybody
        return k.at[at];
}
static Gathered evened(const View& v,P d,P p,P flat){
    const double z=d.dot(v.ahead);const int place=v.cellOf(d);if(!v.kept||z<=0)return gather(v,p,flat,place);
    Kept& k=*v.kept;const int x=int(std::floor(d.dot(v.right)/z*v.scale+v.w*.5)),y=int(std::floor(d.dot(v.over)/z*v.scale+v.h*.5));if(x<0||y<0||x>=k.w||y>=k.h)return gather(v,p,flat,place);if(skySets()==64)return evenedWide(v,x,y,p,flat);
    const auto made=[&](int i,int j)->const GatheredSmall&{return gatheredAt(v,i,j);};
    Gathered sum;sum.p=p;sum.flat=flat;sum.any=true;double all=0;const double foot=(p-v.eye).size()/v.scale;
    for(int j=-2;j<=2;++j)for(int i=-2;i<=2;++i){
        if(x+i<0||y+j<0||x+i>=k.w||y+j>=k.h)continue;const GatheredSmall& g=made(x+i,y+j);if(!g.any||g.flat.dot(flat)<.92)continue;
        const P off=g.p-p;if(std::abs(off.dot(flat))>.2*off.size()+.05*foot+1e-3)continue;      // another surface, a step or an edge
        const double w=(std::abs(i)==2?.5:1.)*(std::abs(j)==2?.5:1.);all+=w;if(splitShade()){double up_[2],down_[2];g.split(up_,down_);for(int q=0;q<2;++q){sum.up[q]+=up_[q]*w;sum.down[q]+=down_[q]*w;}sum.aroundLand=sum.aroundLand+P{g.land[0],g.land[1],g.land[2]}*w;}sum.seen+=g.seen()*w;sum.around=sum.around+g.around*w;sum.toward=sum.toward+g.toward*w;for(int q=0;q<2;++q)sum.back[q]=sum.back[q]+g.back[q]*w;
    }
    static const int edge=std::clamp(number("PERI_CIV_EDGE",0),0,16);
    if(edge>0)for(int q=1;q<=16&&all<edge;++q){const Gathered g=gather(v,p,flat,(place+7*q)&15);++all;for(int k=0;k<2;++k){sum.up[k]+=g.up[k];sum.down[k]+=g.down[k];}sum.aroundLand=sum.aroundLand+g.aroundLand;sum.seen+=g.seen;sum.around=sum.around+g.around;sum.toward=sum.toward+g.toward;for(int k=0;k<2;++k)sum.back[k]=sum.back[k]+g.back[k];}
    if(!(all>0))return gather(v,p,flat,place);const double u=1/all;for(int q=0;q<2;++q){sum.up[q]*=u;sum.down[q]*=u;}sum.aroundLand=sum.aroundLand*u;sum.seen*=u;sum.around=sum.around*u;sum.toward=sum.toward*u;for(int q=0;q<2;++q)sum.back[q]=sum.back[q]*u;return sum;
}
static Glint glint(const View& v,P d,P flat,P n,double t,double spread,double pix,int place){
    static const int many=std::clamp(number("PERI_CIV_LAKE",6),1,256);double j1,j2;turns(v,place,j1,j2);const double wide=std::sqrt(spread*.5);P sky{0,0,0},suns[2]{{0,0,0},{0,0,0}},shine{0,0,0};int free=0;
    const P su=(std::abs(d.y)<.9?P{0,1,0}:P{1,0,0}).cross(d).unit(),sv=d.cross(su),lu=(P{d.x,0,d.z}+P{1e-9,0,0}).unit(),lv{-lu.z,0,lu.x};const double cone=std::min(.09,pix+1.6*wide/std::sqrt(double(many)));
    for(int q=0;q<many;++q){
        const double e=(q+.5*(.5+j2))/many,rad=wide*std::sqrt(-2*std::log(1-std::min(e,.995))),a=2.399963*q+6.2831853*j1,x=std::fmod(.5+.7548776662*(q+1)+j1,1.)-.5,y=std::fmod(.5+.5698402910*(q+1)+j2,1.)-.5;
        const P way=(d+su*(x*pix)+sv*(y*pix)).unit();const double run=t*d.dot(flat)/std::min(way.dot(flat),-1e-6);const P at=v.eye+way*std::min(run,t*3)+flat*(.004+1e-9*t),m=(n+lu*(rad*std::cos(a))+lv*(rad*std::sin(a))).unit();
        P away=(way-m*(2*m.dot(way))).unit();if(away.dot(flat)<.004)away=(away+flat*(.008-2*away.dot(flat)+std::abs(away.dot(flat)))).unit();
        if(look(v,j1,j2,at,away,v.reach,cone,q,sky,suns,nullptr,&shine))++free;
    }
    const float u=1.f/many;const auto f=[&](P p,float* o){o[0]=float(p.x)*u;o[1]=float(p.y)*u;o[2]=float(p.z)*u;};Glint g{};g.free=free*u;f(sky,g.sky);f(suns[0],g.sun[0]);f(suns[1],g.sun[1]);f(shine,g.shine);g.n[0]=float(n.x);g.n[1]=float(n.y);g.n[2]=float(n.z);g.high=float((v.eye+d*t).dot(flat));g.any=1;return g;
}
static Glint glints(const View& v,P d,P flat,P n,double t,double spread){
    const double z=d.dot(v.ahead),pix=1/v.scale;const int place=v.cellOf(d);if(!v.kept||z<=0)return glint(v,d,flat,n,t,spread,pix,place);
    Kept& k=*v.kept;const int x=int(std::floor(d.dot(v.right)/z*v.scale+v.w*.5)),y=int(std::floor(d.dot(v.over)/z*v.scale+v.h*.5));if(x<0||y<0||x>=k.w||y>=k.h)return glint(v,d,flat,n,t,spread,pix,place);
    const auto made=[&](int i,int j)->const Glint&{                 // from the pixel's middle, as in evened()
        const size_t at=size_t(j)*k.w+i;unsigned char none=0;
        if(k.drawn[at].compare_exchange_strong(none,1)){
            const P way=(v.ahead+v.right*((i+.5-v.w*.5)/v.scale)+v.over*((j+.5-v.h*.5)/v.scale)).unit();Found h;h.t=longest();FormHit form;const bool found=v.what.town&&v.at.kit.lib.f.trace(v.at.root,v.eye,way,.02,h);
            if(!v.forms->empty()&&meet(v,v.eye,way,.02,found?h.t:longest(),1/v.scale,form)&&form.spread>=0)k.glint[at]=glint(v,way,form.flat.dot(way)>0?form.flat*-1.:form.flat,form.normal,form.t,form.spread,pix,(i&3)|(j&3)<<2);
            k.drawn[at].store(2,std::memory_order_release);
        }else while(k.drawn[at].load(std::memory_order_acquire)!=2)std::this_thread::yield();
        return k.glint[at];
    };
    Glint sum{};double all=0;const double lean=2*(.5*spread+pix*pix)+1e-7;const float high=float((v.eye+d*t).dot(flat));
    for(int j=-2;j<=2;++j)for(int i=-2;i<=2;++i){
        if(x+i<0||y+j<0||x+i>=k.w||y+j>=k.h)continue;const Glint& g=made(x+i,y+j);if(!(g.any>0)||std::abs(g.high-high)>.05f)continue;
        const double a=g.n[0]-n.x,b=g.n[1]-n.y,c=g.n[2]-n.z,w=(std::abs(i)==2?.5:1.)*(std::abs(j)==2?.5:1.)*std::exp(-(a*a+b*b+c*c)/(2*lean));if(w<1e-3)continue;all+=w;const float f=float(w);
        sum.free+=g.free*f;for(int q=0;q<3;++q)sum.sky[q]+=g.sky[q]*f,sum.sun[0][q]+=g.sun[0][q]*f,sum.sun[1][q]+=g.sun[1][q]*f,sum.shine[q]+=g.shine[q]*f;
    }
    if(!(all>.05))return glint(v,d,flat,n,t,spread,pix,place);
    const float u=float(1/all);sum.free*=u;for(int q=0;q<3;++q)sum.sky[q]*=u,sum.sun[0][q]*=u,sum.sun[1][q]*=u,sum.shine[q]*=u;return sum;
}
// How likely water at p (seen from the eye, wave normal n, slopes too small to see with variance var) mirrors the eye's ray to the point x: per square metre there, up to its own tilt, which is the same for all neighbours.
static float odds(const float* p,const float* n,float t,float var,float pix,const float* x){
    const float ex=x[0]-p[0],ey=x[1]-p[1],ez=x[2]-p[2],r2=ex*ex+ey*ey+ez*ez,r=std::sqrt(r2);if(!(ey>0)||!(r>1e-4f))return 0;const float i=1/r,k=1/t,dx=p[0]*k,dy=p[1]*k,dz=p[2]*k;
    float hx=ex*i-dx,hy=ey*i-dy,hz=ez*i-dz;const float hl=1/std::sqrt(hx*hx+hy*hy+hz*hz+1e-20f);hx*=hl;hy*=hl;hz*=hl;const float dh=std::max(1e-3f,std::abs(dx*hx+dy*hy+dz*hz));if(!(hy>1e-3f))return 0;
    const float z=n[1]/hy,mx=hx*z-n[0],mz=hz*z-n[2],l=1/std::sqrt(dx*dx+dz*dz+1e-12f),lx=dx*l,lz=dz*l,u=mx*lx+mz*lz,w=mz*lx-mx*lz,own=.1443f*pix*(t+r)*i,va=var+own*own,vb=var+own*own/(dh*dh),q=u*u/va+w*w/vb;if(q>30)return 0;
    return std::exp(-.5f*q)*n[1]*n[1]/(6.2831853f*std::sqrt(va*vb)*4*dh*hy*hy*hy*r2);
}
typedef float F8 __attribute__((vector_size(32)));typedef int I8 __attribute__((vector_size(32)));
static inline F8 all8(float x){return F8{x,x,x,x,x,x,x,x};}
static inline F8 pick8(I8 m,F8 a,F8 b){return F8((m&I8(a))|(~m&I8(b)));}
static inline F8 root8(F8 a){return __builtin_elementwise_sqrt(a);}
static inline F8 exp8(F8 x){      // e^x for x <= 0, error under 2e-5
    F8 y=x*all8(1.44269504f);y=pick8(y<all8(-120),all8(-120),y);const F8 f=__builtin_elementwise_floor(y),r=y-f;const F8 p=all8(1)+r*(all8(.693147f)+r*(all8(.2402265f)+r*(all8(.0555041f)+r*(all8(.0096181f)+r*all8(.0013333f)))));return F8(__builtin_convertvector(f,I8)*(1<<23)+I8(p));}
// odds() for eight pairs of water and point at once. k: 1/t; ok: lanes that count.
static inline F8 odds8(F8 px,F8 py,F8 pz,F8 nx,F8 ny,F8 nz,F8 t,F8 var,float pix,F8 xx,F8 xy,F8 xz){
    const F8 one=all8(1),ex=xx-px,ey=xy-py,ez=xz-pz,r2=ex*ex+ey*ey+ez*ez+all8(1e-12f),r=root8(r2),i=one/r,k=one/t,dx=px*k,dy=py*k,dz=pz*k;F8 hx=ex*i-dx,hy=ey*i-dy,hz=ez*i-dz;const F8 hl=one/root8(hx*hx+hy*hy+hz*hz+all8(1e-20f));hx*=hl;hy*=hl;hz*=hl;
    F8 dh=dx*hx+dy*hy+dz*hz;dh=pick8(dh<all8(0),-dh,dh);dh=pick8(dh<all8(1e-3f),all8(1e-3f),dh);const I8 good=(ey>all8(0))&(r>all8(1e-4f))&(hy>all8(1e-3f));const F8 safe=pick8(good,hy,one),z=ny/safe,mx=hx*z-nx,mz=hz*z-nz,l=one/root8(dx*dx+dz*dz+all8(1e-12f)),lx=dx*l,lz=dz*l,u=mx*lx+mz*lz,w=mz*lx-mx*lz,own=all8(.1443f*pix)*(t+r)*i,va=var+own*own,vb=var+own*own/(dh*dh),q=u*u/va+w*w/vb;
    const I8 in=good&(q<=all8(30));if(!__builtin_reduce_or(in))return all8(0);const F8 o=exp8(all8(-.5f)*q)*ny*ny/(all8(6.2831853f)*root8(va*vb)*all8(4)*dh*safe*safe*safe*r2);return pick8(in,o,all8(0));
}

namespace wide8 {
typedef float V __attribute__((vector_size(32)));typedef int I __attribute__((vector_size(32)));
#define HERE  static inline __attribute__((always_inline))
HERE V all(float x){return V{}+x;}
HERE V get(const float* p){V o;__builtin_memcpy(&o,p,sizeof o);return o;}
HERE void put(float* p,V a){__builtin_memcpy(p,&a,sizeof a);}
HERE V pick(I m,V a,V b){return V((m&I(a))|(~m&I(b)));}
HERE V root(V a){return __builtin_elementwise_sqrt(a);}
HERE V power(V x){V y=x*1.44269504f;y=pick(y<all(-120),all(-120),y);const V f=__builtin_elementwise_floor(y),r=y-f;const V p=1.f+r*(.693147f+r*(.2402265f+r*(.0555041f+r*(.0096181f+r*.0013333f))));return V(__builtin_convertvector(f,I)*(1<<23)+I(p));}      // e^x for x <= 0
struct Water {V p[3],n[3],t,var,d[3],lx,lz;};
HERE void lean(Water& w){const V k=1.f/w.t;for(int c=0;c<3;++c)w.d[c]=w.p[c]*k;const V l=1.f/root(w.d[0]*w.d[0]+w.d[2]*w.d[2]+1e-12f);w.lx=w.d[0]*l;w.lz=w.d[2]*l;}
// the slope that mirrors x: q = its distance from the wave in the lobe, squared; rest = everything of the density but the exponential
HERE void slope(const Water& w,V spot,float pix,V X,V Y,V Z,float cut,V& run,V& away,I& in,V& q,V& rest){
    const V ex=X-w.p[0],ey=Y-w.p[1],ez=Z-w.p[2],r2=ex*ex+ey*ey+ez*ez+1e-12f,i=1.f/root(r2),r=r2*i;V hx=ex*i-w.d[0],hy=ey*i-w.d[1],hz=ez*i-w.d[2];const V hl=1.f/root(hx*hx+hy*hy+hz*hz+1e-20f);hx*=hl;hy*=hl;hz*=hl;
    V dh=w.d[0]*hx+w.d[1]*hy+w.d[2]*hz;dh=pick(dh<all(0),-dh,dh);dh=pick(dh<all(1e-3f),all(1e-3f),dh);const I good=(ey>all(0))&(r>all(1e-4f))&(hy>all(1e-3f));const V safe=pick(good,hy,all(1)),both=1.f/(safe*dh),iy=both*dh,id=both*safe,z=w.n[1]*iy,mx=hx*z-w.n[0],mz=hz*z-w.n[2],u=mx*w.lx+mz*w.lz,s=mz*w.lx-mx*w.lz;
    const V a=.1443f*pix*(w.t+r)*i,b=spot*i,own=a*a+b*b,va=w.var+own,vb=w.var+own*id*id,ab=va*vb,num=u*u*vb+s*s*va;in=good&(num<=cut*ab);run=r;away=i;if(!__builtin_reduce_or(in)){q=rest=all(0);return;}
    const V o=1.f/root(ab);q=num*o*o;rest=w.n[1]*w.n[1]*.039788736f*o*id*iy*iy*iy*i*i;
}
HERE V odds(const Water& w,float pix,V X,V Y,V Z){V run,i,q,rest;I in;slope(w,all(0),pix,X,Y,Z,30,run,i,in,q,rest);if(!__builtin_reduce_or(in))return all(0);return pick(in,power(-.5f*q)*rest,all(0));}
HERE Water one(const float* o){Water w;for(int c=0;c<3;++c)w.p[c]=all(o[c]),w.n[c]=all(o[3+c]);w.t=all(o[6]);w.var=all(o[7]);lean(w);return w;}
// sum of count / (C * chance under each of the waters + o), for each of the pixel's own rays
 static void ownRays(const float (*N)[32],int some,float pix,float C,const float (*ray)[4],int rays,float* out){
    Water w[32/8];for(int a=0;a<some;a+=8){Water& g=w[a/8];for(int c=0;c<3;++c)g.p[c]=get(N[c]+a),g.n[c]=get(N[3+c]+a);g.t=get(N[6]+a);g.var=get(N[7]+a);lean(g);}
    for(int q=0;q<rays;++q){const V X=all(ray[q][0]),Y=all(ray[q][1]),Z=all(ray[q][2]);alignas(64) float r[32];float sum[8]{};for(int a=0;a<some;a+=8)put(r+a,get(N[8]+a)/(C*odds(w[a/8],pix,X,Y,Z)+ray[q][3]));for(int a=0;a<some;++a)sum[a&7]+=r[a];out[q]=((sum[0]+sum[4])+(sum[2]+sum[6]))+((sum[1]+sum[5])+(sum[3]+sum[7]));}
}
// weight of every neighbour's ray at my pixel
 static void nextRays(const float* mine,const float* own,float pix,float C,const float (*R)[24*Fit::most+16],int rays,float* out){
    const Water a=one(mine),b=one(own?own:mine);for(int c=0;c<rays;c+=8){const V X=get(R[0]+c),Y=get(R[1]+c),Z=get(R[2]+c),m=odds(a,pix,X,Y,Z),o=own?odds(b,pix,X,Y,Z):m;put(out+c,get(R[4]+c)*m/(C*get(R[3]+c)+o));}
}
// lamps of a block's list that this water mirrors: their numbers, distances and densities
 static int lampsMet(const float* const* at,int many,const float* mine,float pix,float cone,int* who,float* run,float* value){
    const Water w=one(mine);int n=0;for(int c=0;c<many;c+=8){
        const int left=many-c;V x[5];if(left>=8){for(int e=0;e<4;++e)x[e]=get(at[e]+c);x[4]=get(at[7]+c);}else for(int e=0;e<5;++e){alignas(64) float o[8]{};__builtin_memcpy(o,at[e<4?e:7]+c,sizeof(float)*size_t(left));x[e]=get(o);}
        V r,i,q,rest;I in;slope(w,.29f*x[3],pix,x[0],x[1],x[2],18,r,i,in,q,rest);if(!__builtin_reduce_or(in))continue;V body=x[3]*i*(2/cone)-1.5f;body=pick(body<all(0),all(0),pick(body>all(1),all(1),body));body=body*body*(3.f-body-body)*x[4];
        alignas(64) float r_[8],v_[8];alignas(64) int in_[8];put(r_,r);put(v_,power(-.5f*q)*rest*(1.f-body));__builtin_memcpy(in_,&in,sizeof in);for(int l=0;l<8&&l<left;++l)if(in_[l]){who[n]=c+l;run[n]=r_[l];value[n++]=v_[l];}
    }
    return n;
}
// the slope every lamp needs, seen from the block's middle (at 0) and four corners; room: how far from it a pixel's wave may be, without the pixel's own lobe
 static void lampNeeds(const float* const* at,const float* wide,int many,const float (*P)[4],float ball,float pix,float least,float* sx,float* sz,float* room){
    for(int c=0;c<many;c+=8){V mx=all(0),mz=all(0),away=all(0),low=all(1e9f),far0=all(1),dh0=all(1);I bad=I{};
        for(int k=0;k<5;++k){const float u=1/P[k][3];const V dx=all(P[k][0]*u),dy=all(P[k][1]*u),dz=all(P[k][2]*u),ex=get(at[0]+c)-P[k][0],ey=get(at[1]+c)-P[k][1],ez=get(at[2]+c)-P[k][2],far=root(ex*ex+ey*ey+ez*ez+1e-12f),i=1.f/far,hx=ex*i-dx,hy=ey*i-dy,hz=ez*i-dz,len=root(hx*hx+hy*hy+hz*hz+1e-20f);
            const I off=(hy<.05f*len)|(ey<all(0));bad|=off;const V o=1.f/pick(off,all(1),hy),x=hx*o,z=hz*o;low=pick(far<low,far,low);
            if(!k){mx=x;mz=z;far0=far;V dh=(dx*hx+dy*hy+dz*hz)/len;dh=pick(dh<all(0),-dh,dh);dh0=pick(dh<all(2e-3f),all(2e-3f),dh);}else{const V a=x-mx,b=z-mz,r=root(a*a+b*b);away=pick(r>away,r,away);}}
        const V r=1.25f*away+4.2427f*(.1443f*pix*1.3f*(P[0][3]+far0)+.29f*1.3f*get(wide+c))/(far0*(.5f*dh0)*least)+1e-3f;put(sx+c,mx);put(sz+c,mz);put(room+c,pick(bad|(low<1.5f*ball),all(1e6f),r));}
}
// numbers of the lamps whose slope lies within reach of this wave
 static int lampsNear(const float* sx,const float* sz,const float* room,int many,float x,float z,float reach,int* who){
    int n=0;for(int c=0;c<many;c+=8){const V a=get(sx+c)-x,b=get(sz+c)-z,r=get(room+c)+reach;const I in=a*a+b*b<=r*r;unsigned m=unsigned(_mm256_movemask_ps((__m256)in));if(many-c<8)m&=(1u<<(many-c))-1;while(m){who[n++]=c+__builtin_ctz(m);m&=m-1;}}return n;
}
 static bool anyNear(const float* X,const float* Z,const float* reach,int many,float x,float z,float room){for(int c=0;c<many;c+=8){const V a=get(X+c)-x,b=get(Z+c)-z,r=get(reach+c)+room;if(__builtin_reduce_or(I(a*a+b*b<=r*r)))return true;}return false;}
// lampsMet() for the lamps in near only
 static int lampsMetOf(const float* const* at,const int* near,int many,const float* mine,float pix,float cone,int* who,float* run,float* value){
    const Water w=one(mine);int n=0;for(int c=0;c<many;c+=8){
        const int left=many-c<8?many-c:8;V x[5];for(int e=0;e<5;++e){alignas(64) float o[8]{};const float* q=at[e<4?e:7];for(int l=0;l<left;++l)o[l]=q[near[c+l]];x[e]=get(o);}
        V r,i,q,rest;I in;slope(w,.29f*x[3],pix,x[0],x[1],x[2],18,r,i,in,q,rest);if(!__builtin_reduce_or(in))continue;V body=x[3]*i*(2/cone)-1.5f;body=pick(body<all(0),all(0),pick(body>all(1),all(1),body));body=body*body*(3.f-body-body)*x[4];
        alignas(64) float r_[8],v_[8];alignas(64) int in_[8];put(r_,r);put(v_,power(-.5f*q)*rest*(1.f-body));__builtin_memcpy(in_,&in,sizeof in);for(int l=0;l<left;++l)if(in_[l]){who[n]=near[c+l];run[n]=r_[l];value[n++]=v_[l];}
    }
    return n;
}
#undef HERE
}

namespace wide16 {
typedef float V __attribute__((vector_size(64)));typedef int I __attribute__((vector_size(64)));
#define HERE __attribute__((target("avx512f,avx512vl,avx512bw,avx512dq"))) static inline __attribute__((always_inline))
HERE V all(float x){return V{}+x;}
HERE V get(const float* p){V o;__builtin_memcpy(&o,p,sizeof o);return o;}
HERE void put(float* p,V a){__builtin_memcpy(p,&a,sizeof a);}
HERE V pick(I m,V a,V b){return V((m&I(a))|(~m&I(b)));}
HERE V root(V a){return __builtin_elementwise_sqrt(a);}
HERE V power(V x){V y=x*1.44269504f;y=pick(y<all(-120),all(-120),y);const V f=__builtin_elementwise_floor(y),r=y-f;const V p=1.f+r*(.693147f+r*(.2402265f+r*(.0555041f+r*(.0096181f+r*.0013333f))));return V(__builtin_convertvector(f,I)*(1<<23)+I(p));}      // e^x for x <= 0
struct Water {V p[3],n[3],t,var,d[3],lx,lz;};
HERE void lean(Water& w){const V k=1.f/w.t;for(int c=0;c<3;++c)w.d[c]=w.p[c]*k;const V l=1.f/root(w.d[0]*w.d[0]+w.d[2]*w.d[2]+1e-12f);w.lx=w.d[0]*l;w.lz=w.d[2]*l;}
// the slope that mirrors x: q = its distance from the wave in the lobe, squared; rest = everything of the density but the exponential
HERE void slope(const Water& w,V spot,float pix,V X,V Y,V Z,float cut,V& run,V& away,I& in,V& q,V& rest){
    const V ex=X-w.p[0],ey=Y-w.p[1],ez=Z-w.p[2],r2=ex*ex+ey*ey+ez*ez+1e-12f,i=1.f/root(r2),r=r2*i;V hx=ex*i-w.d[0],hy=ey*i-w.d[1],hz=ez*i-w.d[2];const V hl=1.f/root(hx*hx+hy*hy+hz*hz+1e-20f);hx*=hl;hy*=hl;hz*=hl;
    V dh=w.d[0]*hx+w.d[1]*hy+w.d[2]*hz;dh=pick(dh<all(0),-dh,dh);dh=pick(dh<all(1e-3f),all(1e-3f),dh);const I good=(ey>all(0))&(r>all(1e-4f))&(hy>all(1e-3f));const V safe=pick(good,hy,all(1)),both=1.f/(safe*dh),iy=both*dh,id=both*safe,z=w.n[1]*iy,mx=hx*z-w.n[0],mz=hz*z-w.n[2],u=mx*w.lx+mz*w.lz,s=mz*w.lx-mx*w.lz;
    const V a=.1443f*pix*(w.t+r)*i,b=spot*i,own=a*a+b*b,va=w.var+own,vb=w.var+own*id*id,ab=va*vb,num=u*u*vb+s*s*va;in=good&(num<=cut*ab);run=r;away=i;if(!__builtin_reduce_or(in)){q=rest=all(0);return;}
    const V o=1.f/root(ab);q=num*o*o;rest=w.n[1]*w.n[1]*.039788736f*o*id*iy*iy*iy*i*i;
}
HERE V odds(const Water& w,float pix,V X,V Y,V Z){V run,i,q,rest;I in;slope(w,all(0),pix,X,Y,Z,30,run,i,in,q,rest);if(!__builtin_reduce_or(in))return all(0);return pick(in,power(-.5f*q)*rest,all(0));}
HERE Water one(const float* o){Water w;for(int c=0;c<3;++c)w.p[c]=all(o[c]),w.n[c]=all(o[3+c]);w.t=all(o[6]);w.var=all(o[7]);lean(w);return w;}
// sum of count / (C * chance under each of the waters + o), for each of the pixel's own rays
__attribute__((target("avx512f,avx512vl,avx512bw,avx512dq"))) static void ownRays(const float (*N)[32],int some,float pix,float C,const float (*ray)[4],int rays,float* out){
    Water w[32/16];for(int a=0;a<some;a+=16){Water& g=w[a/16];for(int c=0;c<3;++c)g.p[c]=get(N[c]+a),g.n[c]=get(N[3+c]+a);g.t=get(N[6]+a);g.var=get(N[7]+a);lean(g);}
    for(int q=0;q<rays;++q){const V X=all(ray[q][0]),Y=all(ray[q][1]),Z=all(ray[q][2]);alignas(64) float r[32];float sum[8]{};for(int a=0;a<some;a+=16)put(r+a,get(N[8]+a)/(C*odds(w[a/16],pix,X,Y,Z)+ray[q][3]));for(int a=0;a<some;++a)sum[a&7]+=r[a];out[q]=((sum[0]+sum[4])+(sum[2]+sum[6]))+((sum[1]+sum[5])+(sum[3]+sum[7]));}
}
// weight of every neighbour's ray at my pixel
__attribute__((target("avx512f,avx512vl,avx512bw,avx512dq"))) static void nextRays(const float* mine,const float* own,float pix,float C,const float (*R)[24*Fit::most+16],int rays,float* out){
    const Water a=one(mine),b=one(own?own:mine);for(int c=0;c<rays;c+=16){const V X=get(R[0]+c),Y=get(R[1]+c),Z=get(R[2]+c),m=odds(a,pix,X,Y,Z),o=own?odds(b,pix,X,Y,Z):m;put(out+c,get(R[4]+c)*m/(C*get(R[3]+c)+o));}
}
// lamps of a block's list that this water mirrors: their numbers, distances and densities
__attribute__((target("avx512f,avx512vl,avx512bw,avx512dq"))) static int lampsMet(const float* const* at,int many,const float* mine,float pix,float cone,int* who,float* run,float* value){
    const Water w=one(mine);int n=0;for(int c=0;c<many;c+=16){
        const int left=many-c;V x[5];if(left>=16){for(int e=0;e<4;++e)x[e]=get(at[e]+c);x[4]=get(at[7]+c);}else for(int e=0;e<5;++e){alignas(64) float o[16]{};__builtin_memcpy(o,at[e<4?e:7]+c,sizeof(float)*size_t(left));x[e]=get(o);}
        V r,i,q,rest;I in;slope(w,.29f*x[3],pix,x[0],x[1],x[2],18,r,i,in,q,rest);if(!__builtin_reduce_or(in))continue;V body=x[3]*i*(2/cone)-1.5f;body=pick(body<all(0),all(0),pick(body>all(1),all(1),body));body=body*body*(3.f-body-body)*x[4];
        alignas(64) float r_[16],v_[16];alignas(64) int in_[16];put(r_,r);put(v_,power(-.5f*q)*rest*(1.f-body));__builtin_memcpy(in_,&in,sizeof in);for(int l=0;l<16&&l<left;++l)if(in_[l]){who[n]=c+l;run[n]=r_[l];value[n++]=v_[l];}
    }
    return n;
}
// the slope every lamp needs, seen from the block's middle (at 0) and four corners; room: how far from it a pixel's wave may be, without the pixel's own lobe
__attribute__((target("avx512f,avx512vl,avx512bw,avx512dq"))) static void lampNeeds(const float* const* at,const float* wide,int many,const float (*P)[4],float ball,float pix,float least,float* sx,float* sz,float* room){
    for(int c=0;c<many;c+=16){V mx=all(0),mz=all(0),away=all(0),low=all(1e9f),far0=all(1),dh0=all(1);I bad=I{};
        for(int k=0;k<5;++k){const float u=1/P[k][3];const V dx=all(P[k][0]*u),dy=all(P[k][1]*u),dz=all(P[k][2]*u),ex=get(at[0]+c)-P[k][0],ey=get(at[1]+c)-P[k][1],ez=get(at[2]+c)-P[k][2],far=root(ex*ex+ey*ey+ez*ez+1e-12f),i=1.f/far,hx=ex*i-dx,hy=ey*i-dy,hz=ez*i-dz,len=root(hx*hx+hy*hy+hz*hz+1e-20f);
            const I off=(hy<.05f*len)|(ey<all(0));bad|=off;const V o=1.f/pick(off,all(1),hy),x=hx*o,z=hz*o;low=pick(far<low,far,low);
            if(!k){mx=x;mz=z;far0=far;V dh=(dx*hx+dy*hy+dz*hz)/len;dh=pick(dh<all(0),-dh,dh);dh0=pick(dh<all(2e-3f),all(2e-3f),dh);}else{const V a=x-mx,b=z-mz,r=root(a*a+b*b);away=pick(r>away,r,away);}}
        const V r=1.25f*away+4.2427f*(.1443f*pix*1.3f*(P[0][3]+far0)+.29f*1.3f*get(wide+c))/(far0*(.5f*dh0)*least)+1e-3f;put(sx+c,mx);put(sz+c,mz);put(room+c,pick(bad|(low<1.5f*ball),all(1e6f),r));}
}
// numbers of the lamps whose slope lies within reach of this wave
__attribute__((target("avx512f,avx512vl,avx512bw,avx512dq"))) static int lampsNear(const float* sx,const float* sz,const float* room,int many,float x,float z,float reach,int* who){
    int n=0;for(int c=0;c<many;c+=16){const V a=get(sx+c)-x,b=get(sz+c)-z,r=get(room+c)+reach;const I in=a*a+b*b<=r*r;unsigned m=unsigned(_mm512_movepi32_mask((__m512i)in));if(many-c<16)m&=(1u<<(many-c))-1;while(m){who[n++]=c+__builtin_ctz(m);m&=m-1;}}return n;
}
__attribute__((target("avx512f,avx512vl,avx512bw,avx512dq"))) static bool anyNear(const float* X,const float* Z,const float* reach,int many,float x,float z,float room){for(int c=0;c<many;c+=16){const V a=get(X+c)-x,b=get(Z+c)-z,r=get(reach+c)+room;if(__builtin_reduce_or(I(a*a+b*b<=r*r)))return true;}return false;}
// lampsMet() for the lamps in near only
__attribute__((target("avx512f,avx512vl,avx512bw,avx512dq"))) static int lampsMetOf(const float* const* at,const int* near,int many,const float* mine,float pix,float cone,int* who,float* run,float* value){
    const Water w=one(mine);int n=0;for(int c=0;c<many;c+=16){
        const int left=many-c<16?many-c:16;V x[5];for(int e=0;e<5;++e){alignas(64) float o[16]{};const float* q=at[e<4?e:7];for(int l=0;l<left;++l)o[l]=q[near[c+l]];x[e]=get(o);}
        V r,i,q,rest;I in;slope(w,.29f*x[3],pix,x[0],x[1],x[2],18,r,i,in,q,rest);if(!__builtin_reduce_or(in))continue;V body=x[3]*i*(2/cone)-1.5f;body=pick(body<all(0),all(0),pick(body>all(1),all(1),body));body=body*body*(3.f-body-body)*x[4];
        alignas(64) float r_[16],v_[16];alignas(64) int in_[16];put(r_,r);put(v_,power(-.5f*q)*rest*(1.f-body));__builtin_memcpy(in_,&in,sizeof in);for(int l=0;l<left;++l)if(in_[l]){who[n]=near[c+l];run[n]=r_[l];value[n++]=v_[l];}
    }
    return n;
}
#undef HERE
}
static bool lake512(){static const bool on=number("PERI_CIV_LAKE512",1)>0&&__builtin_cpu_supports("avx512f")&&__builtin_cpu_supports("avx512vl")&&__builtin_cpu_supports("avx512bw")&&__builtin_cpu_supports("avx512dq");return on;}
static void send(const View& v,P d,P flat,P n,double t,double spread,double pix,int place,Fit& out){      // the rays of one pixel, as in glint(), but over the whole range of slopes and each for itself
    static const int many=std::clamp(number("PERI_CIV_LAKE",6),1,Fit::most);double j1,j2;turns(v,place,j1,j2);const double wide=std::sqrt(spread*.5);const P su=(std::abs(d.y)<.9?P{0,1,0}:P{1,0,0}).cross(d).unit(),sv=d.cross(su),lu=(P{d.x,0,d.z}+P{1e-9,0,0}).unit(),lv{-lu.z,0,lu.x};const double cone=std::min(.09,pix+1.6*wide/std::sqrt(double(many)));
    const P mid=d*t;out.p[0]=float(mid.x);out.p[1]=float(mid.y);out.p[2]=float(mid.z);out.n[0]=float(n.x);out.n[1]=float(n.y);out.n[2]=float(n.z);out.t=float(t);out.var=float(spread*.5);out.high=float((v.eye+mid).dot(flat));
    for(int q=0;q<many;++q){
        const double e=(q+(j2<.96875?j2+.03125:j2-.96875))/many,rad=wide*std::sqrt(-2*std::log(1-std::min(e,.9995))),a=2.399963*q+6.2831853*j1,x=std::fmod(.5+.7548776662*(q+1)+j1,1.)-.5,y=std::fmod(.5+.5698402910*(q+1)+j2,1.)-.5;
        const P way=(d+su*(x*pix)+sv*(y*pix)).unit();const double run=std::min(t*d.dot(flat)/std::min(way.dot(flat),-1e-6),t*3);const P at=v.eye+way*run+flat*(.004+1e-9*t),m=(n+lu*(rad*std::cos(a))+lv*(rad*std::sin(a))).unit();
        P away=(way-m*(2*m.dot(way))).unit();if(away.dot(flat)<.004)away=(away+flat*(.008-2*away.dot(flat)+std::abs(away.dot(flat)))).unit();
        P sky{0,0,0},suns[2]{{0,0,0},{0,0,0}},shine{0,0,0};double far=1e5;const bool open=look(v,j1,j2,at,away,v.reach,cone,q,sky,suns,&far,&shine);if(open)far=1e5;
        Met& g=out.ray[q];const P x_=at-v.eye+away*far;g.at[0]=float(x_.x);g.at[1]=float(x_.y);g.at[2]=float(x_.z);g.odds=std::max(1e-30f,odds(out.p,out.n,out.t,out.var,float(pix),g.at));if(open)g.odds=-g.odds;else{g.sky=tight(sky);g.sun[0]=tight(suns[0]);g.sun[1]=tight(suns[1]);g.shine=tight(shine);}
    }
    out.many=many;out.open=1;for(int q=0;q<many;++q)if(!(out.ray[q].odds<0))out.open=0;
}
static FitBlock& fitBlock(const View& v,int i,int j,int& in){      // the block of pixel i, j
    const Kept& k=*v.kept;const int bx=i/FitBlock::across,by=j/FitBlock::down,wide=(k.w+FitBlock::across-1)/FitBlock::across,at=by*wide+bx;in=(j%FitBlock::down)*FitBlock::across+i%FitBlock::across;
    // Each thread keeps hold of the blocks around it (8 x 4), so a block it reads stays there even if the store has given its place away.
    static thread_local std::shared_ptr<FitBlock> mine[32];std::shared_ptr<FitBlock>& b=mine[(by&3)<<3|(bx&7)];
    if(!b||b->at!=at||b->mark!=k.mark){
        // Eight places for every number; the block not asked for the longest gives way, so blocks still being drawn stay, however many players draw at once.
        struct Shelf {std::mutex gate;std::shared_ptr<FitBlock> block[8];unsigned long long used[8]{};};static const size_t many=size_t(std::clamp(number("PERI_CIV_LAKESTORE",512),64,65536))/8;static Shelf* const store=new Shelf[many];static std::atomic<unsigned long long> clock_{1};
        unsigned long long s_=k.mark^(unsigned long long)(at)*0x9E3779B97F4A7C15ull;s_^=s_>>31;s_*=0xBF58476D1CE4E5B9ull;s_^=s_>>29;Shelf& q=store[size_t(s_%many)];
        std::lock_guard<std::mutex> hold(q.gate);int here=-1,old=0;for(int c=0;c<8&&here<0;++c){if(q.block[c]&&q.block[c]->at==at&&q.block[c]->mark==k.mark)here=c;else if(q.used[c]<q.used[old])old=c;}
        if(here<0){here=old;auto fresh=std::make_shared<FitBlock>();fresh->mark=k.mark;fresh->at=at;q.block[here]=std::move(fresh);}q.used[here]=clock_.fetch_add(1,std::memory_order_relaxed);b=q.block[here];
    }
    return *b;
}
static void fitHead(const View& v,int i,int j,const FormHit& w){int in;FitBlock& f=fitBlock(v,i,j,in);unsigned char none=0;if(f.known[in].compare_exchange_strong(none,1)){f.head[in]={w.normal,w.flat,w.t,w.spread};f.known[in].store(2,std::memory_order_release);}}
static const Fit& fitAt(const View& v,int i,int j){                    // the rays of pixel i, j (j from below), from its middle, as in evened()
    int in;    FitBlock& f=fitBlock(v,i,j,in);unsigned char none=0;
    if(f.made[in].compare_exchange_strong(none,1)){
        const P way=(v.ahead+v.right*((i+.5-v.w*.5)/v.scale)+v.over*((j+.5-v.h*.5)/v.scale)).unit();FormHit form;double end=longest();bool any=true;
        if(v.what.town&&v.open&&!v.kept->store){const bool wide64=skySets()==64;const Wide::Small* s_=wide64?&smallAt(v,i,j):nullptr;const GatheredSmall* g_=wide64?nullptr:&gatheredAt(v,i,j);any=wide64?s_->any:g_->any;if(any)end=(wide64?P{s_->p[0],s_->p[1],s_->p[2]}:g_->p-v.eye).size()*(wide64?1+2e-7:1.)*(1+1e-9)+1e-6;}else{Found h;h.t=longest();if(v.what.town&&v.at.kit.lib.f.trace(v.at.root,v.eye,way,.02,h))end=h.t;}
        bool wet=false;if(any&&f.known[in].load(std::memory_order_acquire)==2){const FitBlock::Head& w=f.head[in];form.normal=w.n;form.flat=w.flat;form.t=w.t;form.spread=w.spread;wet=true;}else wet=any&&!v.forms->empty()&&meet(v,v.eye,way,.02,end,1/v.scale,form)&&form.spread>=0;
        if(wet)send(v,way,form.flat.dot(way)>0?form.flat*-1.:form.flat,form.normal,form.t,form.spread,1/v.scale,(i&3)|(j&3)<<2,f.fit[in]);
        f.made[in].store(2,std::memory_order_release);
    }else while(f.made[in].load(std::memory_order_acquire)!=2)std::this_thread::yield();
    return f.fit[in];
}
typedef float F4 __attribute__((vector_size(16)));typedef std::uint32_t U4 __attribute__((vector_size(16)));
static inline F4 loose4(std::uint32_t c,float f){const float k=f*powers.of[c>>27];return __builtin_convertvector((U4{c,c,c,0}>>U4{0,9,18,0})&U4{511,511,511,0},F4)*F4{k,k,k,k};}      // loose(), three colours at once
static Glint fitted(const View& v,P d,P flat,P n,double t,double spread){
    const double z=d.dot(v.ahead);const float pix=float(1/v.scale);const int place=v.cellOf(d);const auto alone=[&]{return glint(v,d,flat,n,t,spread,1/v.scale,place);};if(!v.kept||z<=0)return alone();
    Kept& k=*v.kept;const int x=int(std::floor(d.dot(v.right)/z*v.scale+v.w*.5)),y=int(std::floor(d.dot(v.over)/z*v.scale+v.h*.5));if(x<0||y<0||x>=k.w||y>=k.h)return alone();
    FitBlock* near_[4]{};const auto made=[&](int i,int j)->const Fit&{      // 5 x 5 pixels lie in four blocks at most
        const int bx=i/FitBlock::across,by=j/FitBlock::down,in=(j%FitBlock::down)*FitBlock::across+i%FitBlock::across;FitBlock*& b=near_[(by&1)<<1|(bx&1)];int same_;if(!b)b=&fitBlock(v,i,j,same_);return b->made[in].load(std::memory_order_acquire)==2?b->fit[in]:fitAt(v,i,j);};
    const P mid=d*t;const float high=float((v.eye+mid).dot(flat)),p_[3]={float(mid.x),float(mid.y),float(mid.z)},n_[3]={float(n.x),float(n.y),float(n.z)},t_=float(t),var=float(spread*.5);
    const Fit& own=made(x,y);if(!own.many||std::abs(own.high-high)>.05f)return alone();
    const bool same=std::abs(own.p[0]-p_[0])+std::abs(own.p[1]-p_[1])+std::abs(own.p[2]-p_[2])<.02f*pix*t_;      // an extra eye ray beside the pixel's middle has its own odds
    const Fit* next[24];float count[24];int some=0;float C=0;int clear=own.open;
    for(int j=-2;j<=2;++j)for(int i=-2;i<=2;++i){if((!i&&!j)||x+i<0||y+j<0||x+i>=k.w||y+j>=k.h)continue;const Fit& g=made(x+i,y+j);if(!g.many||std::abs(g.high-high)>.05f)continue;clear&=g.open;next[some]=&g;C+=count[some++]=(std::abs(i)==2?.5f:1.f)*(std::abs(j)==2?.5f:1.f);}      // the ring half: every pattern of the 4 x 4 block then counts the same
    Glint sum{};static const bool tell_=number("PERI_CIV_LAKEFITSHOW",0)>0;if(clear&&!tell_){sum.free=1;return sum;}      // nothing but open sky around: whatever the weights, their sum is one
    F4 got[4]{};float all=0,square=0;const auto add=[&](const Met& g,float w){all+=w;square+=w*w;if(g.odds<0){sum.free+=w;return;}if(g.sky)got[0]+=loose4(g.sky,w);if(g.sun[0])got[1]+=loose4(g.sun[0],w);if(g.sun[1])got[2]+=loose4(g.sun[1],w);if(g.shine)got[3]+=loose4(g.shine,w);};
    const bool big=lake512();const float over=C>0?1/C:0,mineAt[8]={p_[0],p_[1],p_[2],n_[0],n_[1],n_[2],t_,var},ownAt[8]={own.p[0],own.p[1],own.p[2],own.n[0],own.n[1],own.n[2],own.t,own.var};
    // empty lanes hold weight 0
    alignas(64) float N[9][32];for(int a=0;a<some;++a){const Fit& g=*next[a];const float q[9]={g.p[0],g.p[1],g.p[2],g.n[0],g.n[1],g.n[2],g.t,g.var,count[a]};for(int c=0;c<9;++c)N[c][a]=q[c];}for(int a=some;a<((some+15)&~15);++a)for(int c=0;c<9;++c)N[c][a]=c==4||c==6||c==7?1.f:0.f;
    float ray[Fit::most][4],mineOdds[Fit::most],w_[Fit::most];int seen=0;const Met* which[Fit::most];for(int q=0;q<own.many;++q){const Met& g=own.ray[q];const float o=std::abs(g.odds),m=same?o:odds(p_,n_,t_,var,pix,g.at);if(!(m>0))continue;ray[seen][0]=g.at[0];ray[seen][1]=g.at[1];ray[seen][2]=g.at[2];ray[seen][3]=o;mineOdds[seen]=m;which[seen++]=&g;}
    if(some)(big?wide16::ownRays:wide8::ownRays)(N,some,pix,C,ray,seen,w_);for(int q=0;q<seen;++q)add(*which[q],some?mineOdds[q]*w_[q]*over:mineOdds[q]/ray[q][3]);
    alignas(64) float R[5][24*Fit::most+16],W[24*Fit::most+16];const Met* who[24*Fit::most];int rays=0;for(int a=0;a<some;++a)for(int q=0;q<next[a]->many;++q){const Met& g=next[a]->ray[q];R[0][rays]=g.at[0];R[1][rays]=g.at[1];R[2][rays]=g.at[2];R[3][rays]=std::abs(g.odds);R[4][rays]=count[a];who[rays++]=&g;}
    for(int c=rays;c<((rays+15)&~15);++c)R[0][c]=0,R[1][c]=-1e6f,R[2][c]=0,R[3][c]=1,R[4][c]=0;
    (big?wide16::nextRays:wide8::nextRays)(mineAt,same?nullptr:ownAt,pix,C,R,rays,W);for(int q=0;q<rays;++q)if(W[q]>0)add(*who[q],W[q]);
    if(!(all>1e-6f))return alone();
    static const bool show=number("PERI_CIV_LAKEFITSHOW",0)>0;if(show){const float real=all*all/square;Glint g{};g.shine[0]=real<24?1.f:0.f;g.shine[1]=real<6?0.f:1.f;return g;}
    const float u=1/all;sum.free*=u;for(int q=0;q<3;++q)sum.sky[q]=got[0][q]*u,sum.sun[0][q]=got[1][q]*u,sum.sun[1][q]=got[2][q]*u,sum.shine[q]=got[3][q]*u;return sum;
}
static bool lampPoints(){static const bool on=(number("PERI_CIV_LAMPPOINTS",1)>0&&pointView())||pointing()==3;return on;}      // 0: lamps stay with the rays, only windows are points
static constexpr double OpeningHalf=1.8;      // m: every opening of every place counts as this large for the change from rays to points, so both sides know it
static double bodyShare(double wide,double far,double pixel){if(pointing()==3)return 0;const double x=std::clamp(2*wide/(far*pixel)-1.5,0.,1.);return x*x*(3-2*x);}      // how much of a lamp is drawn as a body: 0 under 1.5 pixels, 1 over 2.5
// THE LAVA LIGHT, STORED. How much of each of the thirteen bundles below is free, in a grid of the air near every surface; what stands still is worked out once. Brightness and colour stay live.
//   PERI_ROCK_GLOWMAKE=FILE  makes the file with the first picture of this program, PERI_ROCK_GLOWSTEP=2 metres across (half of that up);  PERI_ROCK_GLOWTABLE=FILE  reads it. Without both: rays, as before.
static P bundle(int k,double& a,double& part){const int ring=k==0?0:k<7?1:2;a=k*1.0471976+(ring==1?.35:.87);const double y=ring==0?-1:ring==1?-.53:-.13,s=std::sqrt(1-y*y);part=(ring==0?1.131:ring==1?.5655:.2723)/3.14159265;return {s*std::cos(a),y,s*std::sin(a)};}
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
            const double low=number("PERI_ROCK_GLOWLOW",-120),high=number("PERI_ROCK_GLOWHIGH",300),sky=high+600;      // metres under and over the origin in which surfaces are searched
            t=peri::civ::AirTable(13,8,step,step/2);
            const auto first=[&](P o,P d,double far,P& n){Found f;f.t=far;const bool a=v.at.trace(o,d,1e-3,f);FormHit g;const bool b=!v.forms->empty()&&meet(v,o,d,1e-3,a?f.t:far,.2,g);if(b){n=g.flat;return g.t;}if(a){n=f.n;return f.t;}return 2*far+1;};
            std::vector<std::vector<P>> found(8);std::vector<std::thread> pool;const double every=2;const int m=int(half/every);
            for(int w=0;w<8;++w)pool.emplace_back([&,w]{const auto along=[&](P o,P d,double far){for(int q=0;q<24&&far>.5;++q){P n;const double at=first(o,d,far,n);if(at>far)return;found[size_t(w)].push_back(o+d*at);o=o+d*(at+.3);far-=at+.3;}};
                for(int i=-m+w;i<=m;i+=8){for(int j=-m;j<=m;++j)along({i*every,high+120,j*every},{0,-1,0},high-low+280);
                    for(int j=int(low/every);j<int(high/every);++j){along({-half,j*every,i*every},{1,0,0},2*half);along({i*every,j*every,-half},{0,0,1},2*half);}}});
            for(auto& q:pool)q.join();size_t many=0;for(const auto& l:found)for(const P& q:l){const double p[3]={q.x,q.y,q.z};bool lit=false;for(int k=0;k<13&&!lit;++k){double a,part;const P d=bundle(k,a,part);const double o[3]={q.x,std::fmax(q.y,lake.level(q.x,q.z)+.2),q.z},e[3]={d.x,d.y,d.z};float w[3];double far;lake.below(o,e,w,far);lit=w[0]+w[1]+w[2]>1e-4f;}
                if(lit&&q.y>lake.level(q.x,q.z)-1){t.want(p,.7);++many;}}const double searched=since();
            // Neither the soil nor the inside of a rock is air: a height field is only met from outside, so from a point within, every way looked free and the lava shone out at the foot of the walls.
            // Within: a form lies above the point as seen from the sky, yet looking up from the point none is met. Under an overhang or a ship one is.
            const auto land=civ::rock::Record::open();const auto within=[&](P o){if(o.y<=lake.level(o.x,o.z)+.05||o.y<land.at(o.x,o.z)-.3)return true;if(v.forms->empty())return false;FormHit g;
                return meet(v,{o.x,sky,o.z},{0,-1,0},1e-3,sky-o.y,.2,g)&&!meet(v,o,{0,1,0},1e-3,sky,.2,g);};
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
            shut[g+j]=b||(!v.forms->empty()&&v.forms->walk(r.o,r.d,1e-3,r.far,[&](const Posed& e){const P a=e.into(r.o-e.at),w=e.into(r.d);civcity::lens={e.into(v.eye-e.at),1/v.scale,{e.into(v.sun[0]),e.into(v.sun[1])},v.hour,civcity::evening(v.sun[0].y,v.sun[1].y,v.hour),v.now};return e.near(a,w,1e-3,r.far)&&e.form->blocks(a,w,1e-3,r.far,0);}));}}
}
struct GlowCount {std::atomic<long long> places{0},some{0},bundles{0},doubtful{0},skipped{0},edges{0},rays{0},off[2][4]{},place[5]{},freed{0};~GlowCount(){if(freed||off[0][0])std::fprintf(stderr,"PERI_ROCK lava light: stored against real share of the doubtful bundles, within .05 / .15 / .3 / more: %lld %lld %lld %lld; of those doubtful only for points behind a wall: %lld %lld %lld %lld; places by how wrong all their lava light would be without real rays, under 2 / 5 / 10 / 20 %% / more: %lld %lld %lld %lld %lld\n",off[0][0].load(),off[0][1].load(),off[0][2].load(),off[0][3].load(),off[1][0].load(),off[1][1].load(),off[1][2].load(),off[1][3].load(),place[0].load(),place[1].load(),place[2].load(),place[3].load(),place[4].load());if(places)std::fprintf(stderr,"PERI_ROCK lava light: %lld places, %.1f %% with a doubtful bundle; %lld lit bundles, %.1f %% doubtful, %.1f %% kept as stored, %.1f %% at an edge; %.1f rays a place\n",places.load(),100.*some/places,bundles.load(),100.*doubtful/std::max(1ll,bundles.load()),100.*skipped/std::max(1ll,bundles.load()),100.*edges/std::max(1ll,bundles.load()),double(rays)/places);}};
static GlowCount glowCount;
static P glowWide(const View& v,P from,P flat,const float* share,const float* apart,float doubt,int shorts,double reach,double faint,int check,const float* side){
    struct Turn {double c[6],s[6],C[32],S[32];Turn(){for(int j=0;j<6;++j)c[j]=std::cos(1.0471976*j+.3),s[j]=std::sin(1.0471976*j+.3);for(int j=0;j<32;++j)C[j]=std::cos(2.399963*j),S[j]=std::sin(2.399963*j);}};static const Turn turn;
    static const double least=number("PERI_ROCK_GLOWLEAST",0)/1000.;const auto& lake=peri::civcitydraw::lakeLight();const double o[3]={from.x,from.y,from.z};
    struct One {P light,o,d,a,b;double part,open,far;float shut,radius;int k,first,rays;bool unsure;} one[13];GlowRay ray[13*32];bool shut[13*32];int m=0,n=0;double all=0;
    for(int k=0;k<13;++k){double a,part;const P to=bundle(k,a,part);const double c=flat.dot(to);const bool unsure=doubt>0&&apart[k]>doubt;if(c<=.01||(share[k]<=0&&!unsure))continue;const double d[3]={to.x,to.y,to.z};float w[3];double far;lake.below(o,d,w,far);if(w[0]+w[1]+w[2]<=0)continue;
        One& e=one[m++];e.light={w[0],w[1],w[2]};e.part=c*part;e.open=share[k];e.far=far;e.unsure=unsure;e.shut=0;e.k=k;e.first=0;e.rays=0;all+=e.part*e.open*(w[0]+w[1]+w[2]);}
    int doubtful=0,kept=0,edges=0,asked=0;
    for(int i=0;i<m;++i){One& e=one[i];double a,part;const P to=bundle(e.k,a,part);const double sum=e.light.x+e.light.y+e.light.z;
        if(e.unsure&&least>0&&e.part*sum<least*all){e.unsure=false;++kept;}
        if(e.unsure){++doubtful;e.o={double(float(from.x)),double(float(from.y)),double(float(from.z))};e.d={double(float(to.x)),double(float(to.y)),double(float(to.z))};const float length=float(e.far*.98);e.radius=.25f*length;if(!(length>.002f))continue;
            e.far=length;e.a=(std::abs(e.d.y)<.9?P{0,1,0}:P{1,0,0}).cross(e.d).unit();e.b=e.d.cross(e.a);e.first=n;e.rays=7;const double r=e.radius*.95;
            for(int j=0;j<7;++j){const P w=j<6?e.d*e.far+e.a*(r*turn.c[j])+e.b*(r*turn.s[j]):e.d*e.far+e.a*0.+e.b*0.;const double l=w.size();ray[n++]={e.o,w*(1/l),l};}}
        else if(shorts>0&&e.far>0&&e.part*e.open*sum>faint){const P aside=P{-std::sin(a),0,std::cos(a)},over=aside.cross(to);e.first=n;e.rays=std::min(shorts,32);
            for(int j=0;j<e.rays;++j){const double r=.25*std::sqrt((j+.5)/shorts),b=2.399963*j+1.1*e.k;const P way=to+aside*(r*std::cos(b))+over*(r*std::sin(b));const double l=way.size();ray[n++]={from,way*(1/l),std::min(reach,l*e.far*.98)};}}}
    asked+=n;glowAsk(v,ray,n,shut);int more=0;
    for(int i=0;i<m;++i){One& e=one[i];if(!e.rays)continue;int hit=0;for(int j=0;j<e.rays;++j)hit+=shut[e.first+j];
        if(!e.unsure){e.open=std::min(e.open,1-double(hit)/shorts);continue;}
        if(hit==0||hit==7){e.shut=float(hit==7);continue;}
        ++edges;e.first=more;e.rays=32;for(int j=0;j<32;++j){const double r=e.radius*std::sqrt((j+.5)/32);const P w=e.d*e.far+e.a*(r*turn.C[j])+e.b*(r*turn.S[j]);const double l=w.size();ray[more++]={e.o,w*(1/l),l};}}
    if(more){bool late[13*32];glowAsk(v,ray,more,late);asked+=more;for(int i=0;i<m;++i){One& e=one[i];if(!e.unsure||e.rays!=32)continue;int hit=0;for(int j=0;j<32;++j)hit+=late[e.first+j];e.shut=hit/32.f;}}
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
    P sum{0,0,0};const auto& lake=peri::civcitydraw::lakeLight();for(int k=0;k<13;++k){if(share[k]<=0)continue;double a,part;const P to=bundle(k,a,part);const double c=flat.dot(to);if(c<=.01)continue;const double d[3]={to.x,to.y,to.z};float w[3];double far;lake.below(o,d,w,far);sum=sum+P{w[0],w[1],w[2]}*(c*part*share[k]);}
    return sum;
}
static unsigned traceOne(const View& v,const Rays& r_,int lanes,Hits& out){
    unsigned all=0;const Forest& f=v.at.kit.lib.f;Rays bare;if(v.test&2){bare=r_;for(int i=0;i<lanes;++i)if(bare.far[i]>.05f)bare.far[i]=1e6f;}const Rays& r=v.test&2?bare:r_;      // test 2: as if the engine's land were not there
    const peri::civ::SkyStore* store=v.kept?v.kept->store.get():nullptr;unsigned later=0;if(v.what.giant&&!v.what.town&&v.what.quick){bool any=false;for(int i=0;i<lanes&&!any;++i)any=!v.what.past(v.eye,v.at.inside({r_.d[0][i],r_.d[1][i],r_.d[2][i]}),r_.pixel[i]);if(!any)return 0;}      // only giants count and none lies this way
    alignas(64) float at[3][most]{},up[3][most]{},away_[most]{};
    for(int i=0;i<lanes;++i){
        const P world{r.d[0][i],r.d[1][i],r.d[2][i]};
        if(v.probe&&r.far[i]<1e5f){static std::mutex one;const P q=v.at.origin+v.at.outside(v.eye)+world*double(r.far[i]);std::lock_guard<std::mutex> hold(one);std::fprintf(v.probe,"%.3f %.3f %.3f %.3f\n",q.x,q.y,q.z,double(r.far[i]*r.pixel[i]));}
        // Land at the lens itself: the eye stands lower than the engine's uncut land. In a cut lane or a hall we look on, anywhere else it is land.
        const bool under=!(r.far[i]>.05f);if(under){if(!(r.far[i]>=0))continue;double over=-1e9;const double y=v.at.cut(v.eye.x,v.eye.z,&over);if(!(v.eye.y>y-.05&&v.eye.y<over)&&!v.at.hollows.at(v.eye))continue;}
        const P d=v.at.inside(world);Found h;h.t=r.far[i];double lift=0;bool found,own=false;FormHit form;const Hollow* hall=nullptr;
        {Span s{spent.hit};++spent.rays;found=v.what.town&&f.trace(v.at.root,v.eye,d,.02,h);
            if(v.what.town&&!v.at.cuts.empty()&&r.far[i]<1e9f&&60>.5*r.far[i]*r.pixel[i]&&!found){          // the engine's land covers a way here: look through it, but only down to the paving
                const P p=v.eye+d*double(r.far[i]);double over=-1e9;const double y=v.at.cut(p.x,p.z,&over);
                if(p.y>y-.05&&p.y<over){
                    double leave=r.far[i];static const bool walk=number("PERI_CIV_CUTWALK",0)!=0;
                    if(walk)for(const double end=r.far[i]+(under?600:60);leave<end;){const P q=v.eye+d*leave;const double on=v.at.cutOn(q.x,q.z,d.x,d.z);if(on<0)break;const double sure=leave+on;do leave+=under?std::max(.2,.01*leave):.2;while(leave<end&&leave<sure);}
                    else while(leave<r.far[i]+(under?600:60)){const P q=v.eye+d*leave;if(v.at.cut(q.x,q.z)>1e8)break;leave+=under?std::max(.2,.01*leave):.2;}
                    Found g;g.t=leave+.6;if(f.trace(v.at.root,v.eye,d,std::max(.02,r.far[i]-.05),g)){h=g;found=true;lift=std::max(0.,p.y-(v.eye+d*g.t).y);}
                }
            }
            if(v.what.town&&!v.at.hollows.empty()&&!found&&r.far[i]<1e9f)if((hall=v.at.hollows.at(v.eye+d*double(r.far[i])))){      // the land here is the mouth of a hall: look on into it
                Found g;g.t=longest();const bool rock=v.at.hollows.rock(v.eye,d,double(r.far[i]),g,true);Found b;b.t=rock?g.t:double(r.far[i])+hall->front+hall->deep;
                if(f.trace(v.at.root,v.eye,d,std::max(.02,r.far[i]-.05),b)){h=b;found=true;}else if(rock){h=g;found=true;}else hall=nullptr;
            }
            if(!v.forms->empty()&&meet(v,v.eye,d,.02,found?h.t:under?0.:double(r.far[i]),r.pixel[i],form)){own=found=true;lift=0;if(form.t<r.far[i])hall=nullptr;h.t=form.t;h.n=form.flat;}}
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
            if(close){Span part{spent.cause};cause=wall::causes(v.eye+d*t,flat,{0,1,0},px,[&](P o,P way,double far){Found w;w.t=far;return v.hits(o,way,1e-3,w)?w.t:far;});}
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
        if(own&&form.bulb>0&&pointing()&&lampPoints()&&v.kept&&(pointing()==3||v.at.small->ready))form.glow=form.glow*bodyShare(form.bulb,t,r.pixel[i]);
        if(own&&v.kept&&v.at.small&&v.at.small->ready&&!v.at.small->wall.empty()&&form.opening.x+form.opening.y+form.opening.z>0){const P q=form.glow-form.opening*(1-bodyShare(OpeningHalf,t,r.pixel[i]));form.glow={std::max(0.,q.x),std::max(0.,q.y),std::max(0.,q.z)};}
        if(!own&&h.mat==Lamp&&dark(v)){own=true;form.glow=v.at.tint(p,h.what?std::max({h.what->h.x,h.what->h.y,h.what->h.z}):0)*(Place::shining*M_PI/250);if(pointing()&&lampPoints()&&v.kept&&h.what&&(pointing()==3||v.at.small->ready))form.glow=form.glow*bodyShare(std::max({h.what->h.x,h.what->h.y,h.what->h.z}),t,r.pixel[i]);s.colour={.6,.6,.6};s.metal=0;}      // the body that gives the light
        if(own&&form.guest){const P w=lampsOnGuest(v,p,n.dot(flat)>.2?n:flat,t*r.pixel[i],r.pixel[i])*(1-.7*s.metal);form.glow=form.glow+P{w.x*s.colour.x,w.y*s.colour.y,w.z*s.colour.z};}      // as the ship lights its own parts
        put(out.flat,v.at.outside(flat));put(out.normal,v.at.outside(n));put(out.colour,s.colour);put(out.glow,own?form.glow:P{0,0,0});
        out.t[i]=float(t);out.rough[i]=float(s.rough);out.metal[i]=float(s.metal);out.height[i]=float(p.y+v.at.zero);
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
            out.main[i]=flat.dot(v.sun[0])>0?disc(v,0,from,v.rays):0.f;out.second[i]=flat.dot(v.sun[1])>0?disc(v,1,from,std::max(1,v.rays/2)):0.f;if(own)out.main[i]*=float(form.out[0]),out.second[i]*=float(form.out[1]);
            if(!own&&!plain()&&!thin&&!piece.isWood&&(!piece.isMetal||piece.use.as==metal::Ribbed))for(int k=0;k<2;++k)if(float& free=(k?out.second:out.main)[i];free>0){   // joints and ledges shade the wall they are part of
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
            Gathered sky_;sky_.seen=1;sky_.toward=flat*(2/3.);if(store&&!own&&!hall){later|=1u<<i;const double q[3]={p.x,p.y,p.z},m[3]={flat.x,flat.y,flat.z};for(int c=0;c<3;++c)at[c][i]=float(q[c]),up[c][i]=float(m[c]);away_[i]=float(t);}else if(v.open)sky_=evened(v,d,p,flat);
            if(own&&form.wide<1)sky_.up[0]*=form.wide,sky_.down[0]*=form.wide,sky_.aroundLand=sky_.aroundLand*form.wide,sky_.seen*=form.wide,sky_.around=sky_.around*form.wide,sky_.toward=sky_.toward*form.wide;
            out.mirror[i]=float(sky_.seen);
            // Smooth things show the real street, not only the sky. Duller ones keep the mean over the half space.
            static const bool lakeFit=number("PERI_CIV_LAKEFIT",0)>0,lakeEven=number("PERI_CIV_LAKEEVEN",0)>0||lakeFit;
            if(own&&form.spread>=0&&lakeEven){
                const Glint g=lakeFit?fitted(v,d,flat,n,t,form.spread):glints(v,d,flat,n,t,form.spread);const double f=.02+.98*std::pow(1-std::min(1.,std::abs(n.dot(d))),5);const auto p3=[](const float* q){return P{q[0],q[1],q[2]};};
                out.mirror[i]=g.free;put(out.mirrorAround,p3(g.sky));for(int k=0;k<2;++k)put(out.mirrorLit[k],p3(g.sun[k]));P own_=form.glow+p3(g.shine)*f;if(lakeLamps(v))own_=own_+mirroredLamps(v,d*t,d,flat,n,t,form.spread,1/v.scale)*f;put(out.glow,own_);
            }else if(own&&form.spread>=0){                                     // water: rays over what the pixel covers and over the slopes it no longer shows
                static const int many=std::clamp(number("PERI_CIV_LAKE",6),1,256);const double wide=std::sqrt(form.spread*.5),pix=r.pixel[i];P sky{0,0,0},suns[2]{{0,0,0},{0,0,0}},shine{0,0,0};int free=0;
                const P su=(std::abs(d.y)<.9?P{0,1,0}:P{1,0,0}).cross(d).unit(),sv=d.cross(su),lu=(P{d.x,0,d.z}+P{1e-9,0,0}).unit(),lv{-lu.z,0,lu.x};const double cone=std::min(.09,pix+1.6*wide/std::sqrt(double(many)));
                static const int more=std::clamp(number("PERI_CIV_LAKEMORE",0),0,256);int total=many,sort=-1;bool mixed=false;
                for(int q=0;q<total;++q){
                    const double e=q<many?(q+.5)/many:(q-many+.5)/more,rad=wide*std::sqrt(-2*std::log(1-e)),a=2.399963*q+6.2831853*j1,x=std::fmod(.5+.7548776662*(q+1)+j1,1.)-.5,y=std::fmod(.5+.5698402910*(q+1)+j2,1.)-.5;
                    const P way=(d+su*(x*pix)+sv*(y*pix)).unit();const double run=t*d.dot(flat)/std::min(way.dot(flat),-1e-6);const P at=v.eye+way*std::min(run,t*3)+flat*(.004+1e-9*t),m=(n+lu*(rad*std::cos(a))+lv*(rad*std::sin(a))).unit();
                    P away=(way-m*(2*m.dot(way))).unit();if(away.dot(flat)<.004)away=(away+flat*(.008-2*away.dot(flat)+std::abs(away.dot(flat)))).unit();
                    const double sun0=suns[0].x+suns[0].y+suns[0].z,sun1=suns[1].x+suns[1].y+suns[1].z,own0=shine.x+shine.y+shine.z;const bool open=look(v,j1,j2,at,away,v.reach,cone,q,sky,suns,nullptr,&shine);free+=open;
                    if(q<many){const int is=open?0:1+(suns[0].x+suns[0].y+suns[0].z>sun0+.02)+2*(suns[1].x+suns[1].y+suns[1].z>sun1+.02)+4*(shine.x+shine.y+shine.z>own0+1e-4);mixed|=sort>=0&&is!=sort;sort=is;if(q==many-1&&mixed)total=many+more;}
                }
                const double each=1./total,f=.02+.98*std::pow(1-std::min(1.,std::abs(n.dot(d))),5);out.mirror[i]=float(free*each);put(out.mirrorAround,sky*each);for(int k=0;k<2;++k)put(out.mirrorLit[k],suns[k]*each);
                const P g=form.glow+shine*(each*f);put(out.glow,g);
            }else if(s.rough<.3){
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
            {const double u=sky_.up[1],l=sky_.down[1],both=u+l>0?(sky_.up[0]+sky_.down[0])/(u+l):sky_.seen;      // no ray that way: the joint opening
                shares_.seen[0][i]=float(u>0?sky_.up[0]/u:both);shares_.seen[1][i]=float(l>0?sky_.down[0]/l:both);shares_.land[0][i]=float(sky_.aroundLand.x);shares_.land[1][i]=float(sky_.aroundLand.y);shares_.land[2][i]=float(sky_.aroundLand.z);}
#ifdef CIV_HITS_TOWARD
            put(out.toward,v.at.outside(sky_.toward));
#endif
            if(thin){                                               // sky on the other face of a cloth
                const P other=p-flat*(veil.thick+.004);int free=0;for(int j=0;j<8;++j){const double b=.7854*j+.4+6.2831853*j2,r=std::sqrt((j+j1)/8),z=std::sqrt(1-r*r);free+=!blocked(v,other,flat*-z+side*(r*std::cos(b*3))+over*(r*std::sin(b*3)),40);}
                put(out.beyond,veil.r.through*(free/8.));
            }
            put(out.around,sky_.around);for(int k=0;k<2;++k)put(out.bounce[k],sky_.back[k]);
            static const bool shine=number("PERI_CIV_PLANETSHINE",0)>0;static const double white=[]{const char* q=std::getenv("PERI_CIV_PLANETWHITE");return q?std::atof(q):.30;}();
            if(const double high=shine?std::clamp((p.y+v.at.zero-15000)/25000,0.,1.):0;high>0){                              // the half space under us is the planet: its share of what this face sees, as far as our own ship leaves it open
                const double free=sky_.seen*(1-n.y)*.5*high;const P more{std::max(0.,white*1.03-.087),std::max(0.,white*.98-.142),std::max(0.,white-.063)};
                for(int k=0;k<2;++k)if(v.sun[k].y>0)put(out.bounce[k],sky_.back[k]+more*(free*v.sun[k].y));}}
        if(s.metal<1&&!peri::civcitydraw::lakeLight().empty()){const P g=fromBelow(v,v.eye+d*t,flat);const double m=1-s.metal;out.glow[0][i]+=float(s.colour.x*m*g.x);out.glow[1][i]+=float(s.colour.y*m*g.y);out.glow[2][i]+=float(s.colour.z*m*g.z);}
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
        for(int i=0;i<lanes;++i)if(later>>i&1){out.sky[i]=shares_.seen[0][i]=shares_.seen[1][i]=sky[i];shares_.land[0][i]=shares_.land[1][i]=shares_.land[2][i]=0;if(!(out.rough[i]<.3f))out.mirror[i]=sky[i];for(int c=0;c<3;++c){out.around[c][i]=round[c][i];for(int k=0;k<2;++k)out.bounce[k][c][i]=back[k][c][i];}}
    }
    return all;
}
static unsigned traceMany(const View& v,const Rays& r_,int lanes,Hits& out){
    static const bool on=number("PERI_CIV_FARLOOK",0)>0;if(!on||!v.what.giant)return traceOne(v,r_,lanes,out);
    const double foot=(v.eye-v.what.middle).size()*r_.pixel[0];static const double start=[]{const char* q=std::getenv("PERI_CIV_FARFROM");return q?std::atof(q):100.;}();
    const int n=foot<=start?1:foot<100?std::clamp(2+int(3*(foot-start)/start),2,4):std::clamp(std::max(start<100?4:1,1+int((foot-100)/14)),1,foot>400?16:8);if(n==1)return traceOne(v,r_,lanes,out);
    {bool any=false;for(int i=0;i<lanes&&!any;++i)any=!v.what.past(v.eye,v.at.inside({r_.d[0][i],r_.d[1][i],r_.d[2][i]}),r_.pixel[i]);if(!any)return traceOne(v,r_,lanes,out);}
    constexpr int fields=int(sizeof(Hits)/sizeof(float))/most;static_assert(sizeof(Hits)==sizeof(float)*size_t(fields)*size_t(most));
    float all[fields*most]{};constexpr int parts=int(sizeof(Shares)/sizeof(float))/most;float split[parts*most]{};int count[most]{};double lit[2][most]{};const P R=v.at.outside(v.right),U=v.at.outside(v.over),sun[2]{v.at.outside(v.sun[0]),v.at.outside(v.sun[1])};
    for(int q=0;q<n;++q){
        Rays r=r_;const double x=std::fmod(.5+.7548776662*q,1.)-.5,y=std::fmod(.5+.5698402910*q,1.)-.5;
        for(int i=0;i<lanes;++i){const double w=r_.pixel[i];const P d=(P{r_.d[0][i],r_.d[1][i],r_.d[2][i]}+R*(x*w)+U*(y*w)).unit();r.d[0][i]=float(d.x);r.d[1][i]=float(d.y);r.d[2][i]=float(d.z);}
        Hits one;std::memset(&one,0,sizeof one);const unsigned bits=traceOne(v,r,lanes,one);if(!bits)continue;float from[fields*most];std::memcpy(from,&one,sizeof one);
        for(int i=0;i<lanes;++i)if(bits>>i&1){++count[i];for(int k=0;k<fields;++k)all[k*most+i]+=from[k*most+i];for(int k=0;k<parts;++k)split[k*most+i]+=(&shares_.seen[0][0])[k*most+i];
            const P m{one.normal[0][i],one.normal[1][i],one.normal[2][i]};lit[0][i]+=one.main[i]*std::max(0.,m.dot(sun[0]));lit[1][i]+=one.second[i]*std::max(0.,m.dot(sun[1]));}
    }
    unsigned bits=0;float to[fields*most];std::memcpy(to,&out,sizeof out);
    for(int i=0;i<lanes;++i)if(count[i]*2>=n&&count[i]>0){bits|=1u<<i;for(int k=0;k<fields;++k)to[k*most+i]=all[k*most+i]/float(count[i]);for(int k=0;k<parts;++k)(&shares_.seen[0][0])[k*most+i]=split[k*most+i]/float(count[i]);}
    std::memcpy(&out,to,sizeof out);
    for(int i=0;i<lanes;++i)if(bits>>i&1){
        const P back{-r_.d[0][i],-r_.d[1][i],-r_.d[2][i]};P m{out.normal[0][i],out.normal[1][i],out.normal[2][i]};m=m.size()>.05?m.unit():back;      // a mean normal, leant towards the main sun until the mean sunlight fits under it
        const double want[2]={lit[0][i]/count[i],lit[1][i]/count[i]};for(int k=0;k<12&&m.dot(sun[0])<want[0];++k)m=(m+sun[0]*.15).unit();
        const float a=float(std::min(1.,want[0]/std::max(1e-3,m.dot(sun[0])))),b=float(std::min(1.,want[1]/std::max(1e-3,m.dot(sun[1]))));out.main[i]=m.dot(sun[0])>0?a:0.f;out.second[i]=m.dot(sun[1])>0?b:0.f;
        const double at[3]={m.x,m.y,m.z};for(int c=0;c<3;++c)out.normal[c][i]=out.flat[c][i]=float(at[c]);out.share[i]=out.variance[i]=out.pane[i]=0;out.edge[1][i]=1;}
    return bits;
}
// PERI_CIV_LOWSUN=d: on a giant the direct light of a sun fades out between d and d-2 degrees over the level plane. Unset: as before.
unsigned trace(const View& v,const Rays& r,int lanes,Hits& out){
    static const double low=[]{const char* q=std::getenv("PERI_CIV_LOWSUN");return q?std::atof(q):-99.;}();const unsigned bits=traceMany(v,r,lanes,out);if(low<-90||!v.what.giant||!bits)return bits;
    for(int k=0;k<2;++k){const double q=std::clamp((std::asin(std::clamp(v.sun[k].y,-1.,1.))*180/M_PI-low)/2+1,0.,1.);const float f=float(q*q*(3-2*q));if(f>=1)continue;
        for(int i=0;i<lanes;++i)if(bits>>i&1){(k?out.second:out.main)[i]*=f;(k?out.edgeSecond:out.edgeMain)[i]*=f;(k?out.paneSecond:out.paneMain)[i]*=f;for(int c=0;c<3;++c)out.sunIn[k][c][i]*=f;}}
    return bits;
}
bool shares(const View&,float seen[2][most],float land[3][most]){if(!splitShade())return false;std::memcpy(seen,shares_.seen,sizeof shares_.seen);std::memcpy(land,shares_.land,sizeof shares_.land);return true;}
int veils(const View& v,const Rays& r,int lanes,Veil out[veilsMost]){
    int used=0;if(v.forms->empty())return 0;
    for(int i=0;i<lanes;++i){
        if(!(r.far[i]>.05f))continue;const P d=v.at.inside({r.d[0][i],r.d[1][i],r.d[2][i]});FormVeil all[veilsMost];int n=0;const double far=std::min(double(r.far[i]),longest());
        v.forms->walk(v.eye,d,.02,far,[&](const Posed& q){
            const P a=q.into(v.eye-q.at),b=q.into(d);FormVeil one[veilsMost];if(!q.near(a,b,.02,far))return false;civcity::lens={q.into(v.eye-q.at),1/v.scale,{q.into(v.sun[0]),q.into(v.sun[1])},v.hour,civcity::evening(v.sun[0].y,v.sun[1].y,v.hour),v.now};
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
// A giant's shadow on the land, up to hundreds of kilometres away: the sun is a disc, so the edge is broad and small parts leave none. Seven looks across the disc;
// only where they disagree, in the half shadow, thirty more. PERI_CIV_WIDESUN=0: one ray to the middle, as before.
static float broad(const View& v,int k,P from,double far){
    static const bool on=[]{const char* q=std::getenv("PERI_CIV_WIDESUN");return !q||std::atoi(q);}();if(!on)return discOf(v,k,from,1,far);
    const P s=v.sun[k],a=(std::abs(s.y)<.9?P{0,1,0}:P{1,0,0}).cross(s).unit(),b=s.cross(a);const auto free=[&](double r,double q){return !blocked(v,from,(s+a*(v.radius[k]*r*std::cos(q))+b*(v.radius[k]*r*std::sin(q))).unit(),far);};
    int seen=free(0,0);for(int i=0;i<6;++i)seen+=free(.9,i*M_PI/3);if(seen==0||seen==7)return seen?1.f:0.f;
    int more=0;for(int i=0;i<30;++i)more+=free(std::sqrt((i+.5)/30),2.399963*i);return more/30.f;
}
void shadow(const View& v,const Rays& r,int lanes,unsigned which,float a[],float b[]){
    float* to[2]={a,b};Span s{spent.land};
    for(int i=0;i<lanes;++i){
        a[i]=b[i]=1;if(!(which>>i&1)||!(r.far[i]>0)||r.far[i]>1e9f||(v.what.giant?2*v.what.half:v.reach)<2*r.far[i]*r.pixel[i])continue;      // the whole city under two pixels
        const P p=v.eye+v.at.inside({r.d[0][i],r.d[1][i],r.d[2][i]})*double(r.far[i])+P{0,.02+2e-7*r.far[i]+.5*r.far[i]*r.pixel[i],0};
        const int rays[2]={v.rays,std::max(1,v.rays/2)};
        if(v.what.giant&&!v.what.town&&!v.what.between(p,v.sun))continue;
        if(v.what.giant&&v.what.between(p,v.sun)){                      // from here to the far end of everything that counts; the sun list knows only one length for all
            const double l=(p-v.what.middle).size()+v.what.half;for(int k=0;k<2;++k)if(v.sun[k].y>-.3)to[k][i]=(rays[k]<2?broad(v,k,p,l):discOf(v,k,p,rays[k],l))*float(v.forms->empty()?1.:thinned(v,p,v.sun[k],l));continue;}
        for(int k=0;k<2;++k)if(v.sun[k].y>-.05)to[k][i]=disc(v,k,p,rays[k]);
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
bool hasLampsAt(const View& v){return v.forms&&!v.forms->shining.empty();}
void lampsAt(const View& v,int count,const float x[3][most],const float n[3][most],const float px[most],float rgb[3][most]){
    for(int k=0;k<3;++k)for(int i=0;i<count;++i)rgb[k][i]=0;
    if(!hasLampsAt(v))return;
    struct Back {civcity::Lens was=civcity::lens;~Back(){civcity::lens=was;}} back;       // this thread may be in the middle of a ray of its own
    for(int i=0;i<count;++i){
        const P p{x[0][i],x[1][i],x[2][i]},m{n[0][i],n[1][i],n[2][i]};P sum{0,0,0};
        for(const auto& s:v.forms->shining){
            const Posed& q=v.forms->all[size_t(s.form)];const P a=q.into(p-q.at);if(!(a.x>=s.lo.x&&a.x<=s.hi.x&&a.y>=s.lo.y&&a.y<=s.hi.y&&a.z>=s.lo.z&&a.z<=s.hi.z))continue;
            civcity::lens={q.into(v.eye-q.at),1/v.scale,{q.into(v.sun[0]),q.into(v.sun[1])},v.hour,civcity::evening(v.sun[0].y,v.sun[1].y,v.hour),v.now};
            sum=sum+q.form->lamplight(a,q.into(m),px[i],1/v.scale);
        }
        rgb[0][i]=float(sum.x);rgb[1][i]=float(sum.y);rgb[2][i]=float(sum.z);
    }
}
int lamps(const View& v,const LampSpot*& first){
    if(!v.what.town){const size_t n=posing().town;if(v.forms->light.size()<n)return 0;first=v.forms->light.data()+n;return int(v.forms->light.size()-n);}      // the forms' own lamps stand behind the town's
    first=v.forms->light.data();return int(v.forms->light.size());}
#define CIV_POINT_NEAR 1
#include "civ-points-draw.hpp"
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
void lampShade(const View& v,const Probe& q,float radius,int count,const float live[],int lamp,float hidden[]){
    static const bool fast=number("PERI_CIV_LAMPRAY",1)!=0&&number("PERI_CIV_CLEAR",0)==0,test=number("PERI_CIV_LAMPTEST",0)!=0;
    const auto old=[&](float* to){Probe w=q,s=q;bool full=false;for(int i=0;i<count;++i){if(live[i]>.75f){w.far[i]=0;full=true;}else{s.far[i]=0;if(!(live[i]>0))w.far[i]=0;}}
        if(full)shaded(v,s,radius,count,to);else for(int i=0;i<count;++i)to[i]=0;const unsigned bits=blocked(v,w,count);for(int i=0;i<count;++i)if(w.far[i]>0)to[i]=bits>>i&1;};
    if(!fast){old(hidden);return;}
    struct Turn {double c[6],s[6],C[32],S[32],R[32];Turn(){for(int j=0;j<6;++j)c[j]=std::cos(1.0471976*j+.3),s[j]=std::sin(1.0471976*j+.3);for(int j=0;j<32;++j)C[j]=std::cos(2.399963*j),S[j]=std::sin(2.399963*j),R[j]=std::sqrt((j+.5)/32);}};
    static const Turn turn;const auto& f=v.at.kit.lib.f;auto& note=lampray::memory().of(&f,std::max(0,lamp));if(note.lamp!=lamp){note.lamp=lamp;note.body.what=nullptr;}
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
    static const int wide=int(number("PERI_CIV_LAMPWIDE",0));           // 1: one body, all rays of a point side by side (civ-lampwide.hpp). 2: the single rays of up to eight pixels together too
    for(int pass=0;pass<2;++pass){
      if(pass&&wide>1){                                                 // all lanes with a single ray
        const auto& W=lampray::Wide::get();for(int g=0;g<count;g+=8){lampray::Rays8 o8{},d8{};lampray::V8 far8{};unsigned want=0;const int most_=std::min(8,count-g);
            for(int j=0;j<8;++j){const int i=g+(j<most_?j:0);o8.x[j]=q.o[0][i];o8.y[j]=q.o[1][i];o8.z[j]=q.o[2][i];d8.x[j]=q.d[0][i];d8.y[j]=q.d[1][i];d8.z[j]=q.d[2][i];far8[j]=q.far[i];if(j<most_&&live[i]>0&&q.far[i]>.002f&&!(live[i]>.75f))want|=1u<<j;}
            if(!want)continue;bool deeper=false;const unsigned shut=W.many(f,v.at.root,o8,d8,far8,want,note.body,deeper);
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
            near_=wide>2?lampray::crowd8(*v.forms,o,rays,far8,127&~shut,seen,asks,crowdMost):-1;for(int n=1;n<=7;++n){const int j=n%7;if(!(shut>>j&1)&&rest(j,o,way[j],cone.far[j]))shut|=1u<<j;}
            if(shut==0||shut==127){hidden[i]=float(shut&1);continue;}
            int n=0;for(int g=0;g<32;g+=8){P to[8];double l[8];for(int j=0;j<8;++j){to[j]=aim(radius*turn.R[g+j],turn.C[g+j],turn.S[g+j],l[j]);rays.x[j]=to[j].x;rays.y[j]=to[j].y;rays.z[j]=to[j].z;far8[j]=l[j];}
                const unsigned s=over?0:W.edge(cone.found,count_,o,rays,far8);near_=wide>2&&!over?lampray::crowd8(*v.forms,o,rays,far8,255&~s,seen,asks,crowdMost):-1;for(int j=0;j<8;++j)n+=over?blocked(v,o,to[j],l[j]):(s>>j&1)||rest(j,o,to[j],l[j]);}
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
