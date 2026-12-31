#pragma once
#include "parts.hpp"
// The land that a place's plan takes away (its `cut` lines and house lots) is taken away for the eye too.
// The renderer finds the uncut land first. Where that hit lies in a cut, the search goes on from the end of the cut, at most ROUNDS times.
// Off unless a place in view sets PERI_CIV_LANDCUT: 1 sight, 2 shadow, 3 both. A hit outside every cut stays as it was, bit for bit.
// Shadow: what stands in a cut asks the land's shadow above the land that is gone, along the way to each sun.
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <vector>
namespace peri::cutland {
constexpr int LANES=int(sizeof(F)/sizeof(float)),ROUNDS=4,STEPS=200;
struct Rect {double x,z,ax,az,hx,hz,y,tilt,over,from=-1e9;};              // middle, axis, half sizes, level of the paving there, slope along the axis, how far above it land goes
struct Cuts {
    std::vector<Rect> all;std::unordered_map<long long,std::vector<int>> at;      // by cells of 16 m, as in civ-city.cpp
    static long long cell(double x,double z){return (long long)(std::floor(x/16))*4000037LL+(long long)(std::floor(z/16));}
    const std::vector<int>* wide(double x,double z)const{const auto q=at.find(cell(x,z));return q==at.end()?nullptr:&q->second;}
    // The cuts that can reach a point. A cell of 16 m holds up to 900 of them, and a way to a sun asks a dozen points: each thread keeps, for the square metres it asked last, only those that reach into them.
    struct Few {const int* a;int n;const int* begin()const{return a;}const int* end()const{return a+n;}};
    struct Metre {const Cuts* of=nullptr;int x=0,z=0,n=0,id[27];};
    Few near(double x,double z)const{
        static thread_local std::unique_ptr<Metre[]> kept;if(!kept)kept=std::make_unique<Metre[]>(4096);
        const double u=std::floor(x),v=std::floor(z);const int i=int(u),j=int(v);Metre& m=kept[size_t((unsigned(i)*73856093u^unsigned(j)*19349663u)>>7&4095u)];
        if(m.of==this&&m.x==i&&m.z==j)return {m.id,m.n};
        const auto* q=wide(x,z);if(!q)return {nullptr,0};
        int n=0;const double p=u+.5,w=v+.5;m.of=nullptr;
        for(int k:*q){const Rect& r=all[size_t(k)];const double e=p-r.x,g=w-r.z;if(std::abs(e*r.ax+g*r.az)>r.hx+.7072||std::abs(g*r.ax-e*r.az)>r.hz+.7072)continue;if(n==27)return {q->data(),int(q->size())};m.id[n++]=k;}
        m.of=this;m.x=i;m.z=j;m.n=n;return {m.id,n};
    }
    static bool in(const Rect& c,double x,double z){const double p=x-c.x,q=z-c.z;return std::abs(p*c.ax+q*c.az)<=c.hx&&std::abs(q*c.ax-p*c.az)<=c.hz;}
    explicit Cuts(const char* name){
        std::FILE* f=std::fopen(name,"r");if(!f)return;char line[512];double clear=6;
        while(std::fgets(line,sizeof line,f)){
            double v[12];Rect c;
            if(!std::strncmp(line,"clear ",6)){if(std::sscanf(line+6,"%lf",v)==1)clear=v[0];}
            else if(!std::strncmp(line,"cut ",4)&&std::sscanf(line+4,"%lf%lf%lf%lf%lf%lf%lf%lf",v,v+1,v+2,v+3,v+4,v+5,v+6,v+7)==8)all.push_back({v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7],clear});
            else if(!std::strncmp(line,"house ",6)&&std::sscanf(line+6,"%lf%lf%lf%lf%lf%lf%lf%lf",v,v+1,v+2,v+3,v+4,v+5,v+6,v+7)==8)all.push_back({v[0],v[2],std::cos(v[3]),-std::sin(v[3]),v[4]/2,v[5]/2,v[1],0,std::max(6.,v[7])});
        }
        std::fclose(f);
        for(size_t i=0;i<all.size();++i){const Rect& c=all[i];const double r=std::hypot(c.hx,c.hz)+.01;
            for(double x=std::floor((c.x-r)/16)*16;x<=c.x+r;x+=16)for(double z=std::floor((c.z-r)/16)*16;z<=c.z+r;z+=16)at[cell(x+8,z+8)].push_back(int(i));}
        // An opening in the roof of a hall: a cut that lies wholly in one of 60 x 60 m or more, with at least 1 m of roof on every side, and at least 60 m above its floor. Two cuts of one size over each other are one deep pit: all between them goes. Who stands below it is in the hall, not in an open pit: the opening counts from its own floor up, and not at all when it ends under the ground.
        for(Rect& r:all)if(const auto* q=wide(r.x,r.z))for(int k:*q){const Rect& h=all[size_t(k)];if(h.hx<30||h.hz<30||r.y<h.y+std::max(60.,h.over))continue;bool whole=true;
            for(int c=0;c<4;++c){const double a=c&1?r.hx:-r.hx,b=c&2?r.hz:-r.hz,x=r.x+a*r.ax-b*r.az-h.x,z=r.z+a*r.az+b*r.ax-h.z;whole=whole&&std::abs(x*h.ax+z*h.az)<=h.hx-1&&std::abs(z*h.ax-x*h.az)<=h.hz-1;}
            if(whole)r.from=r.y+r.over<0?1e9:r.y-.05;}
    }
    static std::shared_ptr<const Cuts> of(const char* name){             // read once per process; whoever wants another place's file does not wait for this one
        struct Slot {std::once_flag once;std::shared_ptr<const Cuts> it;};static std::mutex door;static std::map<std::string,std::shared_ptr<Slot>> held;
        std::shared_ptr<Slot> s;{std::lock_guard<std::mutex> hold(door);auto& q=held[name];if(!q)q=std::make_shared<Slot>();s=q;}
        std::call_once(s->once,[&]{s->it=std::make_shared<const Cuts>(name);});return s->it;
    }
};
struct Site {bool sight=false,shade=false;std::shared_ptr<const Cuts> cuts;double eye[3];float ax[3][3];};      // the eye in the place's metres (x, up, z north), its axes in the planet's
// built: how far off the first solid thing of the city is along each ray of a packet (metres; 1e30: none), asked with the same width as it is drawn with.
struct Sites {int body=0;bool sight=false,shade=false;std::vector<Site> all;std::function<void(V,F,F,float*)> built;unsigned long long stamp=0;};
inline thread_local const Sites* now=nullptr;
struct Scope {const Sites* was;explicit Scope(const Sites* s):was(now){now=s;}~Scope(){now=was;}Scope(const Scope&)=delete;Scope& operator=(const Scope&)=delete;};
enum Way {Outside,Left,Sunk};
inline bool face(){static const bool q=[]{const char* t="1";return t&&*t=='1';}();return q;}
// The hit at distance t: not in a cut; else t becomes where the ray leaves the cuts, or where it goes under their floor (the paving is ours, so 10 cm below it).
// nx, nz: the direction square to the last edge it crossed, outwards, in the place's plan.
inline Way leave(const Cuts& c,const double (&o)[3],const double (&d)[3],double& t,double& nx,double& nz){
    double s=t;bool first=true;const Rect* from=nullptr;double back=0;
    const auto turn=[&]{if(!face()||!from)return;const double x=o[0]+d[0]*back+nx*.02,z=o[2]+d[2]*back+nz*.02;bool open=false;for(int i:c.near(x,z))open=open||Cuts::in(c.all[size_t(i)],x,z);if(!open)return;const double along=nx*from->ax+nz*from->az;double ux=from->ax,uz=from->az;if(std::abs(along)>.5){ux=-from->az;uz=from->ax;}if(d[0]*ux+d[2]*uz<0){ux=-ux;uz=-uz;}nx=ux;nz=uz;};
    for(int n=0;n<256;++n){
        const double x=o[0]+d[0]*s,y=o[1]+d[1]*s,z=o[2]+d[2]*s;const auto near=c.near(x,z);
        // Of all cuts over this point the one that lets the ray go on farthest counts: a town's streets lie over each other many times, and going from edge to edge of each of them took most of the time.
        const Rect* best=nullptr;double low=1e9,over=-1e9,on=-1,ex=nx,ez=nz;bool any_=false,under=false;
        for(int i:near){
            const Rect& r=c.all[size_t(i)];if(!Cuts::in(r,x,z)||y<r.from)continue;any_=true;
            const double p=x-r.x,q=z-r.z,a=p*r.ax+q*r.az,b=q*r.ax-p*r.az,da=d[0]*r.ax+d[2]*r.az,db=d[2]*r.ax-d[0]*r.az,floor_=r.y+r.tilt*a;
            if(first){low=std::min(low,floor_);over=std::max(over,floor_+r.over);}
            double out=1e9,ux=nx,uz=nz;
            if(da!=0){const double e=(std::copysign(r.hx,da)-a)/da;if(e<out){out=e;ux=da>0?r.ax:-r.ax;uz=da>0?r.az:-r.az;}}
            if(db!=0){const double e=(std::copysign(r.hz,db)-b)/db;if(e<out){out=e;ux=db>0?-r.az:r.az;uz=db>0?r.ax:-r.ax;}}
            out=std::max(0.,out);const double gap=y-floor_+.1,fall=d[1]-r.tilt*da,sink=gap<=0?0.:fall<0?gap/-fall:1e9;
            if(std::min(out,sink)>on){on=std::min(out,sink);under=sink<=out;ex=ux;ez=uz;best=&r;}
        }
        if(first){if(!any_||!(y>low-.05&&y<over))return Outside;first=false;}
        else if(!any_){turn();t=s;return Left;}
        if(under){t=s+on;return Sunk;}
        nx=ex;nz=ez;from=best;back=s+on;s+=on+.01;if(s>t+4000){t=s;return Left;}
    }
    t=s;return Left;
}
template<class T> inline void blend(T& to,const T& from,F take){         // lane by lane; every member is a packet of floats
    static_assert(std::is_trivially_copyable<T>::value&&sizeof(T)%sizeof(F)==0,"packets only");
    F a,b;const auto on=take>.5f;for(size_t i=0;i<sizeof(T);i+=sizeof(F)){std::memcpy(&a,reinterpret_cast<const char*>(&to)+i,sizeof a);std::memcpy(&b,reinterpret_cast<const char*>(&from)+i,sizeof b);a=sel(on,b,a);std::memcpy(reinterpret_cast<char*>(&to)+i,&a,sizeof a);}
}
// PERI_GROUND_INSIDE=1: the eye itself may stand in a cut, below the natural ground.
inline bool inside(){static const bool q=[]{const char* t="1";return t&&*t=='1';}();return q;}
inline bool eyeInCut(){for(const Site& s:now->all){const double e[3]={0,1,0};double at=0,nx=0,nz=0;if(leave(*s.cuts,s.eye,e,at,nx,nz)!=Outside)return true;}return false;}
inline V clear(V at,V flat,V sun,F asked,F& found);
// 1 where a cut has taken the land away at this point of the plan: no hill stands there any more.
inline F dugAway(V at,F asked){
    alignas(64) float p[3][LANES],on[LANES],yes[LANES]{};std::memcpy(p[0],&at.x,sizeof at.x);std::memcpy(p[1],&at.y,sizeof at.y);std::memcpy(p[2],&at.z,sizeof at.z);std::memcpy(on,&asked,sizeof asked);
    for(int i=0;i<LANES;++i)if(on[i]>.5f)for(const Site& s:now->all){
        double q[3];for(int k=0;k<3;++k){q[k]=s.eye[k];for(int j=0;j<3;++j)q[k]+=double(p[j][i])*s.ax[k][j];}
        for(int c:s.cuts->near(q[0],q[2]))if(Cuts::in(s.cuts->all[size_t(c)],q[0],q[2])){yes[i]=1;break;}
        if(yes[i]>0)break;
    }
    F v;std::memcpy(&v,yes,sizeof v);return v;
}
// An eye below the natural ground has no horizon (polar.hpp, horizonFor), so no hill threw a shadow for it. Here the land towards the sun is asked directly: from the point at, height metres over the same zero as the bed.
inline F beyond(const geo::Frame& f,V at,V seen,F height,V sun,F range,F reach,F want){      // want: 1 where the answer counts, 0 elsewhere (0 comes back). at: from the land frame; seen: the same point from the eye
    const V n=norm(V(f.up)+at*(1/f.r));const F mu=dot(n,sun),c=.5f*(1.f-mu*mu)/f.r;const V level=sun-n*mu;F visible=want;
    for(const float s:{6.f,21.f,75.f,260.f,900.f,3100.f}){
        const F under=height+(mu+.02f)*s;if(!any((visible>0.f)&(under<f.high+2.f)))continue;
        const F bed=geo::evaluate<false>(f,at+level*s-n*(c*(s*s)),hi(range,F(s*.2f)),hi(reach,F(s*.011f))).bed;const F free=smooth(-.02f,.02f,mu+(height-bed)*(1.f/s)+c*s);if(!any((visible>0.f)&(free<1.f)))continue;visible=lo(visible,hi(free,dugAway(seen+level*s,mask(F(1.f),free<1.f))));
    }
    return visible;
}
// True: some lanes of `hit` were changed.
IN_ROCKS bool through(const geo::Frame& f,V d,F pixel,geo::Intersection& hit,const geo::Horizon* horizon=nullptr)
#ifdef PART_ROCKS
{
    if(!now||now->body!=f.id)return false;
    const bool within=f.clearance<0.f&&inside()&&eyeInCut();if(!now->sight&&!within)return false;
    alignas(64) float t[LANES],cover[LANES],way[3][LANES],wide[LANES],x[LANES],from[LANES],moved[LANES]{},open[LANES]{},go[LANES],side[3][LANES]{},deep[LANES]{},edge[LANES]{},keep[LANES]{},foot[LANES];for(float& q:foot)q=99;
    const auto give=[](float* p,F v){std::memcpy(p,&v,sizeof v);};const auto take=[](const float* p){F v;std::memcpy(&v,p,sizeof v);return v;};
    give(t,hit.t*1.e6f);give(cover,hit.coverage);give(way[0],d.x);give(way[1],d.y);give(way[2],d.z);give(wide,pixel);std::memcpy(x,t,sizeof x);
    // From below the ground the search found no true point: all rays start at the eye.
    if(within)for(int i=0;i<LANES;++i){t[i]=x[i]=1.e-4f;cover[i]=1;}
    bool wait[LANES]{};bool some=false;
    for(int i=0;i<LANES;++i){wait[i]=cover[i]>.0001f&&t[i]>=0&&t[i]<1.e6f&&t[i]*wide[i]<120;some|=wait[i];}
    if(!some)return false;
    geo::Ray ray(f,d,pixel);const auto above=[&](F at){const auto p=ray.at(at);return f.clearance+p.delta-geo::evaluate<false>(f,p.dp,at,ray.footprint(at)).bed;};
    bool changed=false,asked=false,shown=false;alignas(64) float wall[LANES];bool hidden[LANES]{};for(float& w:wall)w=1.e30f;
    // Land behind a house is never seen: the search ends at the first thing the city has built there. Such a lane keeps its field and only moves back behind the wall.
    const auto hide=[&](int i,float back){hidden[i]=true;keep[i]=back;x[i]=back;deep[i]=0;go[i]=0;wait[i]=false;};
    for(int round=0;round<ROUNDS;++round){
        bool search=false;
        for(int i=0;i<LANES;++i){
            go[i]=0;if(!wait[i])continue;Way w=Outside;
            for(const Site& s:now->all){
                if(!s.sight&&!within)continue;double e[3];for(int k=0;k<3;++k)e[k]=double(way[0][i])*s.ax[k][0]+double(way[1][i])*s.ax[k][1]+double(way[2][i])*s.ax[k][2];
                double at=x[i],nx=0,nz=0;w=leave(*s.cuts,s.eye,e,at,nx,nz);if(w==Outside)continue;
                {const double q=std::max(0.,at-.03),o[3]={s.eye[0]+e[0]*q,s.eye[1]+e[1]*q,s.eye[2]+e[2]*q};double low=1e9;for(int j:s.cuts->near(o[0],o[2])){const Rect& r=s.cuts->all[size_t(j)];if(Cuts::in(r,o[0],o[2]))low=std::min(low,r.y+r.tilt*((o[0]-r.x)*r.ax+(o[2]-r.z)*r.az));}if(low<1e8)foot[i]=float(o[1]-low);}      // above the lowest floor: where cuts lie over each other the deepest is the open one
                for(int k=0;k<3;++k)side[k][i]=float(nx*s.ax[0][k]+nz*s.ax[2][k]);
                x[i]=float(at);moved[i]=1;changed=true;break;
            }
            if(w!=Left){wait[i]=false;if(w==Sunk)keep[i]=0;}else{go[i]=1;search=true;keep[i]=x[i]+.6f;}
        }
        if(!search)break;
        if(!asked&&now->built){asked=true;now->built(d,pixel,sel(take(go)>.5f,hi(F(4000.f),take(x)*1.5f),hit.t*1.e6f),wall);}
        if(asked){search=false;for(int i=0;i<LANES;++i)if(go[i]>0){if(wall[i]<=x[i]+.6f)hide(i,x[i]+.6f);else search=true;}if(!search)break;}
        // Still under the land at the end of the cut: its side shows there. What the city has built on this very edge, a wall or a step, must win before any land: up to .6 m behind the edge, as in civ-city.cpp (keep).
        std::memcpy(from,x,sizeof from);F s=take(x),was=s;F gap=above(s+.02f);alignas(64) float g[LANES];give(g,gap);bool run=false;
        for(int i=0;i<LANES;++i)if(go[i]>0){if(g[i]<=0){deep[i]=-g[i];edge[i]=x[i];go[i]=0;wait[i]=false;}else run=true;}
        if(run){
            const F on=take(go),house=take(wall);F left=on,found(0);
            for(int n=0;n<(within?900:STEPS)&&any(left>.5f);++n){
                const F step=hi(hi(F(.05f),s*.02f),gap*.6f),next=sel(left>.5f,s+step,s);gap=sel(left>.5f,above(next),gap);
                was=sel(left>.5f,s,was);s=next;
                found=sel((left>.5f)&(gap<1.e-6f),F(1),found);
                const auto p=ray.at(s);left=sel((gap<1.e-6f)|(p.delta+f.clearance>f.high)|(s>60000.f)|(s>house),F(0),left);
            }
            F a=was,b=s;for(int n=0;n<8;++n){const F m=(a+b)*.5f;const auto up=above(m)>0.f;a=sel(up,m,a);b=sel(up,b,m);}
            alignas(64) float at[LANES],yes[LANES],last[LANES];give(at,b);give(yes,found);give(last,s);
            for(int i=0;i<LANES;++i)if(go[i]>0){if(yes[i]>0)x[i]=at[i];else if(last[i]>wall[i])hide(i,wall[i]+.6f);else{open[i]=1;wait[i]=false;}}
        }
    }
    if(!changed)return false;
    alignas(64) float back[LANES]{};for(int i=0;i<LANES;++i){if(hidden[i]){back[i]=1;moved[i]=0;}shown|=moved[i]>0;}
    hit.t=sel(take(back)>.5f,hi(hit.t,take(keep)*1.e-6f),hit.t);if(!shown)return false;
    // The side of a cut is as steep as a wall, and the ground is painted from above: its colours are taken from the land behind the edge, .8 m on for every metre down, square to the edge, so that they do not run down in streaks (and do not move with the eye).
    const F far=take(x),down=take(deep);const auto bank=down>0.f;auto p=ray.at(far);{const V at=ray.at(take(edge)).dp+V{take(side[0]),take(side[1]),take(side[2])}*(down*.8f);p.dp={sel(bank,at.x,p.dp.x),sel(bank,at.y,p.dp.y),sel(bank,at.z,p.dp.z)};}geo::Intersection fresh=hit;fresh.t=hi(far,take(keep))*1.e-6f;
    fresh.field=geo::evaluate<true>(f,p.dp,far,ray.footprint(far),1+.83f*smooth(.65f,.129f,absF(ray.cosine)));
    if(any(bank)){const auto real=ray.at(far);const V g=geo::evaluate<true>(f,real.dp,far,hi(ray.footprint(far),F(5.f))).bedGradient,u=norm(ray.up+real.dp*(1/f.r));const V level=g-u*dot(u,g);fresh.cutLean=sqrtF(dot(level,level));}
    // The ground record holds the rise of the land: into the bank it is steep. .3 m below the edge the face is fully there.
    if(any(bank)){const F stay=1.f-smooth(0.f,.12f,hi(F(0.f),down));fresh.field.normal=fresh.field.normal*stay;fresh.field.bedGradient=fresh.field.bedGradient*stay;}      // the small bumps of the grass above are not on the wall
    if(face()&&any(bank)){const F steep=2.2f*smooth(0.f,.3f,down);const V into=V{take(side[0]),take(side[1]),take(side[2])}*steep;fresh.field.normal=fresh.field.normal+into;fresh.field.bedGradient=fresh.field.bedGradient+into;fresh.field.raw=fresh.field.raw-hi(down,F(0.f));fresh.field.bed=fresh.field.bed-hi(down,F(0.f));}
    if(any(bank)){const auto real=ray.at(far);const V n=norm(ray.up+real.dp*(1/f.r));fresh.cutAt=real.dp+n*(F(f.clearance)+real.delta-F(f.low));fresh.cutSide=V{take(side[0]),take(side[1]),take(side[2])};fresh.cutDown=sel(bank,down,F(-1.f));fresh.cutFoot=hi(F(0.f),take(foot));}
    fresh.up=norm(ray.up+p.dp*(1/f.r));fresh.dp=p.dp;fresh.coverage=sel(take(open)>.5f,F(0),F(1));
    if(within&&horizon)fresh.light=horizon->directLight(p.dp,fresh.field.bed,far);
    {       // asked 2 cm before the hit: there the ray was in the open, while a point in the very corner of two walls can lie a hair outside of both (a dotted line of light)
                          // from the true point to where the way to the main sun leaves the cuts: under the land there is shadow, above it the land beyond is asked
        const auto real=ray.at(far);const V up=norm(ray.up+real.dp*(1/f.r)),into=V{take(side[0]),take(side[1]),take(side[2])};F in(0);
        const auto faces=mask(F(1.f),bank&(dot(into,peri::key())>0.f))<.5f;const F ask=sel(faces,take(moved),F(0.f));      // a side that turns its back to the sun is dark whatever stands beyond: not asked
        const V way=clear(d*hi(far*.9f,far-.02f),V{sel(bank,into.x,up.x),sel(bank,into.y,up.y),sel(bank,into.z,up.z)},peri::key(),ask,in);const auto on=(in>.5f)&faces;
        if(any(on)){
            const V out=real.dp+way;const F height=f.clearance+real.delta+dot(way,up),reach=ray.footprint(far),over=geo::evaluate<false>(f,out,far,reach).bed-height,edge_=.02f+.006f*sqrtF(dot(way,way))+reach;      // the sun is a disc: the edge of the shadow is as wide as it is far away
            const F high=height+hi(F(0.f),over);fresh.light=sel(on,(horizon?horizon->directLight(out,high,far):beyond(f,out,d*far+way,high,peri::key(),far,reach,mask(F(1.f),on&(over<edge_))))*(1.f-smooth(0.f,1.f,over/edge_)),fresh.light);
        }
        fresh.light=sel(bank&(dot(into,peri::key())>0.f),F(0.f),fresh.light);      // a side that turns its back to the sun stays dark: the way out may lead through a thin wall into the next cut
    }
    blend(hit,fresh,take(moved));return true;
}
#else
;
#endif
// The way from the point `at` (metres from the eye, planet's axes) towards a sun until it is out of the cuts: there the land's shadow is asked.
// found: 1 where the point lies in a cut, below the land it takes away (or .3 m behind its face does, for a wall on the edge). A slit of uncut land up to 1.2 m wide between two cuts is passed.
inline V clear(V at,V flat,V sun,F asked,F& found){
    alignas(64) float p[3][LANES],n[3][LANES],d[3][LANES],on[LANES],yes[LANES]{},way[3][LANES]{};
    const auto give=[](float* q,F v){std::memcpy(q,&v,sizeof v);};const auto take=[](const float* q){F v;std::memcpy(&v,q,sizeof v);return v;};
    give(p[0],at.x);give(p[1],at.y);give(p[2],at.z);give(n[0],flat.x);give(n[1],flat.y);give(n[2],flat.z);give(d[0],sun.x);give(d[1],sun.y);give(d[2],sun.z);give(on,asked);
    for(int i=0;i<LANES;++i)if(on[i]>.5f)for(const Site& s:now->all){
        double q[3],e[3],m[3];
        for(int k=0;k<3;++k){q[k]=s.eye[k];e[k]=m[k]=0;for(int j=0;j<3;++j){const double a=s.ax[k][j];q[k]+=double(p[j][i])*a;e[k]+=double(d[j][i])*a;m[k]+=double(n[j][i])*a;}}
        const auto in=[&](const double (&o)[3],double& low){               // low: the lowest paving there
            low=1e9;double over=-1e9;
            for(int c:s.cuts->near(o[0],o[2])){const Rect& r=s.cuts->all[size_t(c)];if(!Cuts::in(r,o[0],o[2])||o[1]<r.from)continue;const double y=r.y+r.tilt*((o[0]-r.x)*r.ax+(o[2]-r.z)*r.az);low=std::min(low,y);over=std::max(over,y+r.over);}
            return o[1]<over;};
        double o[3]={q[0],q[1],q[2]},low=0,t=0,nx=0,nz=0;
        if(!in(o,low)){for(int k=0;k<3;++k)o[k]=q[k]-.3*m[k];if(!in(o,low))continue;}
        o[1]=std::max(o[1],low);
        for(int part=0;part<8;++part){
            if(leave(*s.cuts,o,e,t,nx,nz)!=Left)break;
            bool more=false;
            for(const double step:{.3,.6,1.2}){const double a=t+step,u[3]={o[0]+e[0]*a,o[1]+e[1]*a,o[2]+e[2]*a};double floor_=0;if(in(u,floor_)&&u[1]>floor_-.05){t=a;more=true;break;}}
            if(!more)break;
        }
        for(int j=0;j<3;++j){double v=0;for(int k=0;k<3;++k)v+=(o[k]+e[k]*t-q[k])*s.ax[k][j];way[j][i]=float(v);}
        yes[i]=1;break;
    }
    found=take(yes);return {take(way[0]),take(way[1]),take(way[2])};
}
}
