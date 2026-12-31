#pragma once
#include "parts.hpp"
// PERI_CIV_WASH=1: water and what people built in it act on each other. Included by civ-city-draw.hpp, renderer side. Off by default: no call, no memory, the same picture to the bit.
// No list of places and nothing set by hand. Where a wall, pier, step, post or hull cuts the water is found by asking the city itself with short level rays at the height of the water
// (civcity::blocked, the same in every interface version); how fast and from where the current comes is read from the engine's own river at that point.
//   The height of the water is one function of the place, read from the engine's own water at points of one grid that all squares share; walls are looked for from there, never at a height of the city's flat map.
//   Page   16 x 16 m of water, points where something stands out of the surface, 25 cm apart, each pinned down to 1 cm. Depends on the place and the page's number alone: every machine and every strip finds the same.
//   Field  the same square with what follows from it: nearest cut per node, shelter behind things, air driven in at them and carried off by the current.
// Both are made when the first ray asks and kept, newest first, up to PERI_CIV_WASHMB (usual 24).
#include "wash-scope.hpp"
#include "wash-track.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <vector>
namespace peri::civwash {
constexpr int lanes=int(sizeof(F)/sizeof(float));
inline bool on(){static const bool q=[]{const char* p="1";return p&&*p&&*p!='0';}();return q;}
// The city marks what lies inside a boat's hull by a roughness below zero: read it, and give the true roughness back. Without the switch there is no such mark.
template<int N>inline void sheltered(float (&rough)[N],F& inside){if(on())for(int i=0;i<lanes&&i<N;++i)if(rough[i]<0){rough[i]=-rough[i]-.001f;inside.v[i]=1;}}
inline size_t limit(){static const size_t n=[]{const char* p=std::getenv("PERI_CIV_WASHMB");const int k=p?std::atoi(p):24;return size_t(k<4?4:k>400?400:k)<<20;}();return n;}
constexpr int N=64,M=32,D=N+2*M,G=D/M+1;constexpr double cell=.25,side=N*cell,bank=8,out_=.06,stretch=2;      // G: readings of the water a side, M nodes apart, on lines that neighbours share; bank: rivers this far one above the other are kept apart; out_: so far above the still water a thing must stand to count; stretch: how far a ray goes level before it follows the water again
//      // nodes of a page, margin of a field, its whole width; metres; height of one layer of pages
struct Cut {float x,z,nx=0,nz=0,half=.2f;};                      // in the city's metres from the page's corner; direction out of the thing's side, both ways meant; half its length
struct Page {std::vector<Cut> cut;};
struct Flow {float x=0,z=0,level=0,wet=0,run=0;};                  // run: 0..1, how far this is water on its way down from the drainage map, not water that stands at one level (sea, lake)
struct Field {
    std::vector<Cut> cut;std::vector<uint16_t> near;std::vector<uint8_t> lee,foam;std::array<Flow,G*G> flow{};Flow mean;bool empty=true;      // cuts from the field's own corner
    size_t bytes()const{return sizeof *this+cut.capacity()*sizeof(Cut)+near.capacity()*2+lee.capacity()+foam.capacity();}
    inline Flow at(double x,double z)const;
};
struct Clock {std::atomic<long long> pages{0},fields{0},rays{0},pageTime{0},fieldTime{0},asked{0},askTime{0},gone{0};~Clock(){if(fields||pages)std::fprintf(stderr,"WASH: %lld pages %.1f ms each with %lld rays, %lld fields %.1f ms each, %lld packets asked %.2f us each, %lld put away\n",pages.load(),pageTime/1e6/std::max(1ll,pages.load()),rays.load(),fields.load(),fieldTime/1e6/std::max(1ll,fields.load()),asked.load(),askTime/1e3/std::max(1ll,asked.load()),gone.load());}};
inline Clock clock;
inline int chosen(const char* name,int usual){const char* p=std::getenv(name);return p&&*p?std::atoi(p):usual;}
inline int kinds(){static const int q=chosen("PERI_CIV_WASHKIND",1);return q;}              // 1: inland water, rivers and lakes, not the open sea (surf there); 2: only running water of the drainage map; 0: all water
inline bool tells(){static const bool q=chosen("PERI_CIV_WASHTELL",0)!=0;return q;}
inline bool timed(){static const bool q=std::getenv("PERI_CIV_WASHCLOCK")!=nullptr;return q;}
inline long long stamp(){return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();}
struct Key {int place,x,z,y;bool operator==(const Key& k)const{return place==k.place&&x==k.x&&z==k.z&&y==k.y;}};
struct Mix {size_t operator()(const Key& k)const{unsigned long long h=(unsigned long long)(unsigned(k.x))*0x9E3779B97F4A7C15ull^(unsigned long long)(unsigned(k.z))*0xC2B2AE3D27D4EB4Full^(unsigned long long)(unsigned(k.y*31+k.place))*0x165667B19E3779F9ull;return size_t(h^h>>29);}};
// Each entry is made once; others who want it wait for that one only.
template<class T> struct Shelf {
    struct Slot {std::once_flag once;std::shared_ptr<const T> it;std::atomic<bool> done{false};std::atomic<long long> used{0};size_t bytes=0;};
    struct Part {std::mutex gate;std::unordered_map<Key,std::shared_ptr<Slot>,Mix> map;};
    std::array<Part,32> part;std::atomic<size_t> bytes{0};
    template<class Make> std::shared_ptr<const T> get(const Key& k,size_t most,Make make){
        std::shared_ptr<Slot> s;{Part& p=part[Mix()(k)>>7&31];std::lock_guard<std::mutex> hold(p.gate);auto& q=p.map[k];if(!q)q=std::make_shared<Slot>();s=q;}
        std::call_once(s->once,[&]{s->it=make();s->bytes=s->it->bytes()+160;bytes+=s->bytes;s->done.store(true,std::memory_order_release);});s->used.store(stamp(),std::memory_order_relaxed);
        if(bytes>most)shrink(most);return s->it;
    }
    void shrink(size_t most){                                      // drops the longest unused down to three quarters; whoever still reads one keeps it alive
        static std::mutex one;if(!one.try_lock())return;std::lock_guard<std::mutex> hold(one,std::adopt_lock);std::vector<std::pair<long long,std::pair<int,Key>>> all;
        for(int i=0;i<32;++i){std::lock_guard<std::mutex> h(part[size_t(i)].gate);for(const auto& e:part[size_t(i)].map)if(e.second->done.load(std::memory_order_acquire))all.push_back({e.second->used.load(),{i,e.first}});}
        std::sort(all.begin(),all.end(),[](const auto& a,const auto& b){return a.first<b.first;});
        for(const auto& e:all){if(bytes<=most*3/4)break;Part& p=part[size_t(e.second.first)];std::lock_guard<std::mutex> h(p.gate);const auto q=p.map.find(e.second.second);if(q!=p.map.end()){bytes-=q->second->bytes;p.map.erase(q);++clock.gone;}}
    }
};
struct Place {                                                    // what a field needs to know about the picture that asks for it first
    const civcity::View* view=nullptr;const geo::Frame* frame=nullptr;int number=0;double eye[3]{},origin[3]{};bool still=false;V east=V(0),up=V(0),north=V(0);civcity::Chart axes{};
    V toPoint(const double (&x)[lanes],const double (&y)[lanes],const double (&z)[lanes])const{F a,b,c;for(int i=0;i<lanes;++i){a.v[i]=float(x[i]-eye[0]);b.v[i]=float(y[i]-eye[1]);c.v[i]=float(z[i]-eye[2]);}return east*a+up*b+north*c;}
    // The nearest fixed thing along a level ray. People and boats under way are not seen: what is found here is kept.
    bool fixed(double x,double y,double z,bool turned,double far,double& t)const{
        double a[3],n[3];const double d[3]={turned?axes.north[0]:axes.east[0],turned?axes.north[1]:axes.east[1],turned?axes.north[2]:axes.east[2]};for(int k=0;k<3;++k)a[k]=origin[k]+x*axes.east[k]+y*axes.up[k]+z*axes.north[k];bool holds;return civcity::touch(a,d,far,t,n,holds);}
};
struct PageBox:Page {size_t bytes()const{return sizeof *this+cut.capacity()*sizeof(Cut);}};
inline Shelf<PageBox>& pages(){static auto* q=new Shelf<PageBox>;return *q;}
inline Shelf<Field>& fields(){static auto* q=new Shelf<Field>;return *q;}
inline void tell(const Key& k,const PageBox& q,long long rays){
    static std::atomic<int> said{0};if(!timed()||q.cut.empty()||said++>=60)return;float a=99,b=-99,c=99,d=-99;for(const Cut& e:q.cut){a=std::min(a,e.x);b=std::max(b,e.x);c=std::min(c,e.z);d=std::max(d,e.z);}
    std::fprintf(stderr,"WASH page: place %d tile %d %d height %.2f: %zu cuts x %.1f..%.1f z %.1f..%.1f, %lld rays\n",k.place,k.x,k.z,(k.y+.5)*bank,q.cut.size(),a,b,c,d,rays);
}
// The engine's own river at up to `lanes` points: local metres to east and north a second, height of the still water over the datum (Pelagos: 7790), share of water.
inline void river(const geo::Frame& f,V p,Flow (&out)[lanes],V east,V north,float (*more)[lanes]=nullptr){
    const F t=len(p);const V d=p*(1.f/hi(.01f,t));geo::Ray ray(f,d,F(f.pixelScale()*1.e-3f));const geo::Point at=ray.at(t);const geo::Surface s=geo::evaluate<true>(f,at.dp,t,F(.25f));
    if(timed()){static std::atomic<int> said{0};if(said++<10)std::fprintf(stderr,"WASH look: eye level %.2f raw %.2f low %.2f lake %.2f river wet %.2f cover %.2f margin %.1f chart active %d empty %.1f clearance %.1f | t %.2f wet %.2f cover %.2f margin %.1f raw %.3f lake %.3f stream %.2f projection %.6f\n",
        double(f.level),double(f.raw),double(f.low),double(f.lakeStage),double(f.riverWet),double(f.riverCover),double(f.riverMargin),int(f.chart.active),double(f.chart.empty),double(f.clearance),double(t.v[0]),double(s.riverWet.v[0]),double(s.riverCover.v[0]),double(s.margin.v[0]),double(s.raw.v[0]),double(s.lake.v[0]),double(len(s.stream).v[0]),double(f.projection));}
    const V up=norm(V(f.up)+at.dp*(1/f.r)),v=s.stream-up*dot(up,s.stream);const F x=dot(v,east),z=dot(v,north),level=(f.level-7790.f)+s.raw;
    const F sea=(f.level-7790.f-s.lake)+s.raw,open=smooth(.05f,-.35f,sea),wet=hi(sat(s.riverWet),open);const F y=sel(open>.5f,s.lake,level);
    const F flows=len(v),run=kinds()==2?sat(s.riverWet)*smooth(.02f,.10f,flows):hi(sat(s.riverWet),mask(open,s.lake>.05f));
    for(int i=0;i<lanes;++i)out[i]={x.v[i],z.v[i],y.v[i],wet.v[i],run.v[i]};
    if(more)for(int i=0;i<lanes;++i){more[0][i]=s.riverWet.v[i];more[1][i]=open.v[i];more[2][i]=s.lake.v[i];more[3][i]=level.v[i];more[4][i]=flows.v[i];}
}
// The river round a page at G x G points, for the current and for the height of the still water. deep: a height near the water, only to stand about there when asking.
struct Stream {std::array<Flow,G*G> flow{};Flow mean;bool dry=true;size_t bytes()const{return sizeof *this;}};
inline Shelf<Stream>& streams(){static auto* q=new Shelf<Stream>;return *q;}
// A frame that looks straight down on a point, at rest at time 0: what is read with it does not depend on the picture that asked first.
inline std::unique_ptr<geo::Frame> above(const double (&at)[3]){
    auto f=std::make_unique<geo::Frame>();Camera c{};c.w=1920;c.h=1080;c.tanHalf=.55f;c.time=0;c.nearBody=0;for(int k=0;k<3;++k)c.nearEye[k]=at[k]*1e-6;c.pos={world[0].pos.x+float(c.nearEye[0]),world[0].pos.y+float(c.nearEye[1]),world[0].pos.z+float(c.nearEye[2])};f->camera(0,c);f->riverTime=0;f->drift(0);return f;
}
inline std::shared_ptr<const Stream> stream(const Place& w,int kx,int kz,double deep){
    const Key k{w.number,kx,kz,int(std::floor(deep/bank))};return streams().get(k,size_t(64)<<20,[&]{
        auto s=std::make_shared<Stream>();constexpr int all_=G*G;auto& all=s->flow;Place own=w;own.eye[0]=(kx+.5)*side;own.eye[1]=(k.y+.5)*bank+30;own.eye[2]=(kz+.5)*side;double eye[3];for(int m=0;m<3;++m)eye[m]=w.origin[m]+own.eye[0]*w.axes.east[m]+own.eye[1]*w.axes.up[m]+own.eye[2]*w.axes.north[m];const auto from=above(eye);
        for(int n=0;n<all_;n+=lanes){double x[lanes],y[lanes],z[lanes];for(int i=0;i<lanes;++i){const int m=std::min(all_-1,n+i);x[i]=kx*side+(m%G-1)*M*cell;z[i]=kz*side+(m/G-1)*M*cell;y[i]=(k.y+.5)*bank;}Flow o[lanes];river(*from,own.toPoint(x,y,z),o,w.east,w.north);for(int i=0;i<lanes&&n+i<all_;++i){Flow& q=all[size_t(n+i)];q=o[i];q.wet*=q.wet;
                // The water follows the planet, the city's map is flat: kilometres from its middle the two lie metres apart.
                double g=0,h=0;for(int m=0;m<3;++m){const double c=w.origin[m],e=c+x[i]*w.axes.east[m]+z[i]*w.axes.north[m];g+=c*c;h+=e*e;}q.level-=float((h-g)/(std::sqrt(h)+std::sqrt(g)));}}
        float n=0;Flow& a=s->mean;for(const Flow& q:all){a.x+=q.wet*q.x;a.z+=q.wet*q.z;a.level+=q.wet*q.level;a.run+=q.wet*q.run;n+=q.wet;}
        s->dry=n<.02f;n=std::max(n,1e-6f);a.x/=n;a.z/=n;a.level/=n;a.run/=n;a.wet=n/all_;return std::shared_ptr<const Stream>(s);});
}
// x, z in nodes of the page. Only readings with water in them count, and on a border only the readings on it: both squares get the same. wet is 0 where none of the four has water: then the mean of the square stands in, for whoever looks for walls there.
inline Flow between(const std::array<Flow,G*G>& flow,const Flow& mean,double x,double z){
    const double u=std::clamp((x+M)/M,0.,G-1-1e-9),v=std::clamp((z+M)/M,0.,G-1-1e-9);const int i=int(u),j=int(v);const double a=u-i,b=v-j;double n=0,X=0,Z=0,L=0,R=0;
    for(int q=0;q<4;++q){const Flow& f=flow[size_t((j+(q>>1))*G+i+(q&1))];const double g=(q&1?a:1-a)*(q>>1?b:1-b)*f.wet;n+=g;X+=g*f.x;Z+=g*f.z;L+=g*f.level;R+=g*f.run;}
    if(n<1e-6){Flow r=mean;r.wet=0;return r;}return {float(X/n),float(Z/n),float(L/n),float(n),float(R/n)};
}
inline Flow between(const Stream& s,double x,double z){return between(s.flow,s.mean,x,z);}
inline Flow Field::at(double x,double z)const{return between(flow,mean,x,z);}
// Rays just above the still water, along the lines of a grid: they go level for a stretch, then start again from the water there. What stays below the surface is not met.
inline std::shared_ptr<const PageBox> makePage(const Place& w,const Key& k){
    const auto water=stream(w,k.x,k.z,(k.y+.5)*bank);auto page=std::make_shared<PageBox>();if(water->dry)return page;const long long t0=stamp();const double x0=k.x*side,z0=k.z*side;long long rays=0;
    const auto high=[&](double line,double run,bool turned){return double(between(*water,(turned?line:run)/cell,(turned?run:line)/cell).level)+out_;};
    if(w.still){
        for(int j=0;j<N;++j)for(bool turned:{false,true}){const double line=(j+.5)*cell;double run=0;
            for(int n=0;n<200&&run<side-.004;++n){const double end=std::min(side,(std::floor(run/stretch+1e-6)+1)*stretch),y=high(line,.5*(run+end),turned);double t;++rays;if(end-run<.004||!w.fixed(x0+(turned?line:run),y,z0+(turned?run:line),turned,end-run,t)){run=end;continue;}run+=t;page->cut.push_back(turned?Cut{float(line),float(run)}:Cut{float(run),float(line)});run+=.03;}}
        page->cut.shrink_to_fit();clock.rays+=rays;++clock.pages;clock.pageTime+=stamp()-t0;tell(k,*page,rays);return page;
    }
    const civcity::View& view=*w.view;                            // a second place in the same view: only this question reaches it, moving things included
    struct Part {float a,b;short line;bool turned;};std::vector<Part> now,next;now.reserve(256);
    for(int j=0;j<N;++j)for(bool turned:{false,true})for(int s=0;s<int(side/stretch);++s)now.push_back({float(s*stretch),float((s+1)*stretch),short(j),turned});
    const auto ask=[&](const std::vector<Part>& all,std::vector<uint8_t>& hit){
        hit.assign(all.size(),0);for(size_t n=0;n<all.size();n+=size_t(civcity::most)){
            civcity::Probe p;const int m=int(std::min(all.size()-n,size_t(civcity::most)));
            for(int i=0;i<civcity::most;++i){const Part& q=all[n+size_t(std::min(i,m-1))];const double line=(q.line+.5)*cell;p.o[0][i]=x0+(q.turned?line:q.a);p.o[1][i]=high(line,(std::floor(double(q.a)/stretch+1e-4)+.5)*stretch,q.turned);p.o[2][i]=z0+(q.turned?q.a:line);p.d[0][i]=q.turned?0.f:1.f;p.d[1][i]=0;p.d[2][i]=q.turned?1.f:0.f;p.far[i]=i<m?q.b-q.a:0.f;}
            const unsigned bits=civcity::blocked(view,p,m);rays+=m;for(int i=0;i<m;++i)hit[n+size_t(i)]=bits>>i&1;}
    };
    std::vector<uint8_t> hit;
    for(int level=0;level<8&&!now.empty();++level){              // 2 m halved eight times: 8 mm
        ask(now,hit);next.clear();const bool fine=level>=3;
        for(size_t i=0;i<now.size();++i)if(hit[i]){const Part& q=now[i];const float m=(q.a+q.b)*.5f;if(!fine){next.push_back({q.a,m,q.line,q.turned});next.push_back({m,q.b,q.line,q.turned});}else next.push_back({q.a,m,q.line,q.turned});}
        if(fine){                                                 // below 25 cm only one cut per piece is looked for: the first half if it is there, else the second
            for(size_t i=0,n=0;i<now.size();++i)if(hit[i])next[n++]=now[i];
            std::vector<Part> half=next;for(auto& q:half)q.b=(q.a+q.b)*.5f;ask(half,hit);for(size_t i=0;i<next.size();++i){const float m=(next[i].a+next[i].b)*.5f;if(hit[i])next[i].b=m;else next[i].a=m;}
        }
        now.swap(next);
    }
    for(const Part& q:now){const float a=(q.a+q.b)*.5f,line=float((q.line+.5)*cell);page->cut.push_back(q.turned?Cut{line,a}:Cut{a,line});}
    page->cut.shrink_to_fit();clock.rays+=rays;++clock.pages;clock.pageTime+=stamp()-t0;tell(k,*page,rays);return page;
}
inline float step01(float a,float b,float x){float t=(x-a)/(b-a);t=t<0?0:t>1?1:t;return t*t*(3-2*t);}
inline std::shared_ptr<const Field> makeField(const Place& w,const Key& k){
    const auto run=stream(w,k.x,k.z,(k.y+.5)*bank);if(run->dry){++clock.fields;return std::make_shared<Field>();}
    std::array<std::shared_ptr<const PageBox>,9> by;for(int j=-1;j<=1;++j)for(int i=-1;i<=1;++i){const Key q{k.place,k.x+i,k.z+j,k.y};by[size_t((j+1)*3+i+1)]=pages().get(q,limit()/4,[&]{return makePage(w,q);});}
    const long long t0=stamp();auto f=std::make_shared<Field>();constexpr float reach=float(D*cell);
    for(int j=-1;j<=1;++j)for(int i=-1;i<=1;++i)for(Cut c:by[size_t((j+1)*3+i+1)]->cut){c.x+=float(i*side+M*cell);c.z+=float(j*side+M*cell);if(c.x>=0&&c.z>=0&&c.x<reach&&c.z<reach)f->cut.push_back(c);}
    if(f->cut.empty()||f->cut.size()>65000){f->cut.clear();++clock.fields;clock.fieldTime+=stamp()-t0;return f;}
    f->empty=false;auto& cut=f->cut;
    {   // the direction of each cut: the line through its neighbours within 45 cm
        constexpr int B=int(D/2);std::vector<int> head(size_t(B*B),-1),next(cut.size(),-1);const auto box=[&](float v){return std::clamp(int(v*2),0,B-1);};
        for(size_t i=0;i<cut.size();++i){int& h=head[size_t(box(cut[i].z)*B+box(cut[i].x))];next[i]=h;h=int(i);}
        for(size_t i=0;i<cut.size();++i){double sx=0,sz=0,xx=0,xz=0,zz=0,n=0;const int bx=box(cut[i].x),bz=box(cut[i].z);
            for(int b=std::max(0,bz-1);b<=std::min(B-1,bz+1);++b)for(int a=std::max(0,bx-1);a<=std::min(B-1,bx+1);++a)for(int q=head[size_t(b*B+a)];q>=0;q=next[size_t(q)]){const double x=cut[size_t(q)].x-cut[i].x,z=cut[size_t(q)].z-cut[i].z,r=(x*x+z*z)/(.45*.45);if(r>=1)continue;const double g=(1-r)*(1-r);sx+=g*x;sz+=g*z;xx+=g*x*x;xz+=g*x*z;zz+=g*z*z;n+=g;}
            sx/=n;sz/=n;xx=xx/n-sx*sx;xz=xz/n-sx*sz;zz=zz/n-sz*sz;const double turn=.5*std::atan2(2*xz,xx-zz),tx=std::cos(turn),tz=std::sin(turn),mean=(xx+zz)/2,diff=std::sqrt((xx-zz)*(xx-zz)/4+xz*xz),thin=(mean-diff)/std::max(1e-9,mean+diff);
            cut[i].nx=float(-tz);cut[i].nz=float(tx);cut[i].half=xx+zz<1e-5?.02f:thin<.12?.19f:.05f;}      // single posts and corners stay points
    }
    // nearest cut of every node: two sweeps over the grid
    f->near.assign(size_t(D*D),65535);std::vector<float> dist(size_t(D*D),1e9f);const auto away=[&](int i,int j,int q){const float x=(i+.5f)*float(cell)-cut[size_t(q)].x,z=(j+.5f)*float(cell)-cut[size_t(q)].z;return x*x+z*z;};
    const auto offer=[&](int i,int j,int q){const float d=away(i,j,q);const size_t at=size_t(j*D+i);if(d<dist[at]){dist[at]=d;f->near[at]=uint16_t(q);}};
    for(size_t q=0;q<cut.size();++q){const int i=int(cut[q].x/float(cell)),j=int(cut[q].z/float(cell));for(int b=std::max(0,j-1);b<=std::min(D-1,j+1);++b)for(int a=std::max(0,i-1);a<=std::min(D-1,i+1);++a)offer(a,b,int(q));}
    const auto from=[&](int i,int j,int a,int b){if(a<0||b<0||a>=D||b>=D)return;const int q=f->near[size_t(b*D+a)];if(q!=65535)offer(i,j,q);};
    for(int j=0;j<D;++j){for(int i=0;i<D;++i){from(i,j,i-1,j);from(i,j,i,j-1);from(i,j,i-1,j-1);from(i,j,i+1,j-1);}for(int i=D;i--;)from(i,j,i+1,j);}
    for(int j=D;j--;){for(int i=D;i--;){from(i,j,i+1,j);from(i,j,i,j+1);from(i,j,i+1,j+1);from(i,j,i-1,j+1);}for(int i=0;i<D;++i)from(i,j,i-1,j);}
    f->flow=run->flow;f->mean=run->mean;
    // Upstream from every node of the page, along the bent current: what stands in the way shelters it, and where the water ran against something it took air in.
    f->lee.assign(size_t((N+1)*(N+1)),0);f->foam.assign(size_t((N+1)*(N+1)),0);
    for(int j=0;j<=N;++j)for(int i=0;i<=N;++i){
        const float px=(i+M)*float(cell),pz=(j+M)*float(cell);if(dist[size_t(std::min(D-1,j+M)*D+std::min(D-1,i+M))]>8.2f*8.2f)continue;
        const Flow v=f->at(i,j);const float speed=std::sqrt(v.x*v.x+v.z*v.z);if(speed<.03f)continue;const float ux=v.x/speed,uz=v.z/speed;float lee=0,air=0,s=0,x=px,z=pz;
        for(int n=0;n<26&&s<7.8f;++n){
            const int a=int(x/float(cell)),b=int(z/float(cell));if(a<0||b<0||a>=D||b>=D)break;const Cut& c=cut[f->near[size_t(b*D+a)]];float dx=x-c.x,dz=z-c.z;const float t=std::clamp(-dx*c.nz+dz*c.nx,-c.half,c.half);dx+=t*c.nz;dz-=t*c.nx;
            const float d=std::sqrt(dx*dx+dz*dz),nx=dx/std::max(d,.001f),nz=dz/std::max(d,.001f),into=-(ux*nx+uz*nz),left=1-s/7.8f;
            const float wide=.12f+.055f*s;if(into<.15f&&s>0)lee=std::max(lee,(1-step01(wide*.35f,wide+.14f,d))*step01(.15f,-.35f,into)*left*left);
            const float hits=speed*std::max(0.f,into);const float in=(step01(.30f,1.3f,hits)+.22f*step01(.6f,2.2f,speed)*(1-std::abs(into)))*(1-step01(.05f,.42f,d));
            const float go=std::clamp(.6f*d,.16f,.5f);air+=in*go*1.5f*std::exp(-s/(.35f+1.2f*speed));
            const float bend=std::max(0.f,into)*(1-step01(0.f,1.3f,d));float wx=ux+nx*bend,wz=uz+nz*bend;const float l=std::max(.35f,std::sqrt(wx*wx+wz*wz));x-=wx/l*go;z-=wz/l*go;s+=go;
            if(d<.07f&&n>1&&into<0){lee=std::max(lee,left*left);break;}                      // the way back upstream ends at a wall
        }
        f->lee[size_t(j*(N+1)+i)]=uint8_t(std::lround(255*std::min(1.f,lee)));f->foam[size_t(j*(N+1)+i)]=uint8_t(std::lround(255*(1-std::exp(-air))));
    }
    if(tells())for(int e=0;e<4;++e)for(int n=0;n<=N;n+=4){const int i=e==0?0:e==1?N:n,j=e==2?0:e==3?N:n;const Flow v=f->at(i,j);const int q=f->near[size_t(std::min(D-1,j+M)*D+std::min(D-1,i+M))];float d=9;if(q!=65535){const Cut& c=cut[size_t(q)];d=std::min(9.f,std::hypot((i+M)*float(cell)-c.x,(j+M)*float(cell)-c.z));}
        std::fprintf(stderr,"EDGE %d %d %d %d %d level %.4f x %.4f z %.4f run %.3f wet %.3f near %.3f lee %d foam %d\n",k.x*N+i,k.z*N+j,k.x,k.z,k.y,v.level,v.x,v.z,v.run,v.wet,d,int(f->lee[size_t(j*(N+1)+i)]),int(f->foam[size_t(j*(N+1)+i)]));}
    cut.shrink_to_fit();++clock.fields;clock.fieldTime+=stamp()-t0;return f;
}
// Boats under way in the pictures of one time, told by the city (wash-track.hpp).
struct Fleet {double time=0;std::vector<washtrack::Track> all;};
inline std::mutex& fleetGate(){static auto* q=new std::mutex;return *q;}
inline std::vector<std::shared_ptr<const Fleet>>& fleets(){static auto* q=new std::vector<std::shared_ptr<const Fleet>>;return *q;}
struct Trail {                                                    // where one boat has been, for this picture: metres from the camera
    static constexpr int most=44;static constexpr float pace=1.f;static constexpr int piece=4,pieces=most/piece;V at[most+1];V side[most];V ball[pieces];float round[pieces],wide[pieces];V middle=V(0);float reach=0,speed=1,beam=1,length=1;
};
// The wake at p behind one boat. X: metres back along its way, Y: to the side. Lord Kelvin's pattern: inside 19.5 degrees two families of waves that keep up with the boat, their phase k(X cos + Y sin)/cos^2 for the one direction in which it stands still.
struct Behind {V slope=V(0);F stir=F(0),lost=F(0);};
// width: a pixel across the line of sight. level, longer: the level direction of sight and how much longer the pixel lies along it (less 1, squared): waves that come towards the eye blur first.
inline Behind behind(const Trail& t,V p,V up,F width,V level,F longer,bool strip){
    Behind r;const V off=p-t.middle;if(!any(dot(off,off)<sq(F(t.reach))))return r;F best=1e9f,X=0,Y=0;V way(0);
    F least[Trail::pieces],bound=1e18f;bool meets=false;              // no wake reaches p, or: which pieces can hold the nearest point
    for(int j=0;j<Trail::pieces;++j){const V m=p-t.ball[j];const F d=sqrtF(dot(m,m));least[j]=hi(F(0),d-F(t.round[j]));bound=lo(bound,d+F(t.round[j]));meets|=any(least[j]<F(t.wide[j]));}
    if(!meets)return r;bound=sq(bound*1.001f+.01f);
    for(int i=0;i<Trail::most;++i){if(i%Trail::piece==0&&!any(sq(least[i/Trail::piece])<bound)){i+=Trail::piece-1;continue;}const V a=t.at[i],e=t.at[i+1]-a,q=p-a;const F l2=dot(e,e),s=sat(dot(q,e)/l2);const V m=q-e*s;const F d=dot(m,m);const auto nearer=d<best;if(!any(nearer))continue;best=sel(nearer,d,best);X=sel(nearer,(F(float(i))+s)*F(t.speed*Trail::pace),X);Y=sel(nearer,dot(m,t.side[i]),Y);way=sel(nearer,e*(1.f/sqrtF(l2)),way);}
    const F y=absF(Y),astern=smooth(0.f,.35f*t.length,X),age=X*(1.f/t.speed),far=1.f-smooth(.72f*Trail::most,.97f*Trail::most,age);
    const V over=cross(up,way);const F sign=sel(Y>0.f,F(1),F(-1));
    if(strip){const F half=.50f*t.beam+.24f*sqrtF(t.beam*X);r.stir=wash::ramp(half*1.25f,half*.45f,y)*wash::dies(age*.16f)*astern*far;}
    const float k0=9.81f/(t.speed*t.speed),high=.32f*t.speed*t.speed/19.62f*std::sqrt(t.beam/2.f);const F ratio=y/hi(.3f,X),inside=smooth(.372f,.335f,ratio);
    if(any((inside*astern)>0.f)){
        const F root_=sqrtF(sat(1.f-8.f*sq(ratio))),spread=1.f/sqrtF(1.f+X*(1.f/t.length));
        for(int family=0;family<2;++family){                      // across the way; and the slanting ones that make the arms
            const F T=(family?1.f+root_:1.f-root_)/(4.f*hi(.02f,ratio)),sec=sqrtF(1.f+sq(T)),wave=F(k0)*sec;      // T: tangent of the direction the waves run, away from the way
            const F turn=wave*(X-y*T)*(1.f/6.2831853f),c=turn+.25f,x=c-floorF(c+.5f),cosine=x*(8.f-16.f*absF(x)),number=wave*sec,length=6.2831853f/number;
            const V run=way*(1.f/sec)-over*(sign*T/sec);const F lies=width*sqrtF(1.f+longer*sq(dot(run,level))),seen=wash::ramp(.27f*length,.07f*length,lies),weight=(family?smooth(.10f,.30f,ratio):F(.45f))*inside*astern*far*spread*wash::dies(.04f*age*sqrtF(number)),steep=lo(.26f,number*high*weight)*smooth(.10f,.35f,length);
            r.slope=r.slope+run*(steep*seen*cosine);r.lost=r.lost+.5f*steep*steep*(1.f-seen*seen);
        }
    }
    return r;
}
// Soft shade on cloudy water: the sun is asked once per node of a grid on the still water, 40 cm apart and fixed to the place, never per pixel. Raw: what each sun gives a node. Shade: the mean round each node.
// It holds for one picture (its time and eye) and follows from them alone, so every strip reads the same; pictures drawn side by side keep apart by their number.
constexpr double grain=.4;constexpr int B=8;
struct Raw {std::array<uint8_t,B*B> sun[2];bool known=false;size_t bytes()const{return sizeof *this;}};
struct Shade {std::array<uint16_t,(B+1)*(B+1)> sun[2];bool known=false;size_t bytes()const{return sizeof *this;}};
inline Shelf<Raw>& raws(){static auto* q=new Shelf<Raw>;return *q;}
inline Shelf<Shade>& shades(){static auto* q=new Shelf<Shade>;return *q;}
inline int pictureNumber(int place,double time,const double (&eye)[3]){
    struct One {int place;double time,x,y,z;int number;};static std::mutex gate;static std::vector<One> all;static int next=0;std::lock_guard<std::mutex> hold(gate);
    for(const One& q:all)if(q.place==place&&q.time==time&&q.x==eye[0]&&q.y==eye[1]&&q.z==eye[2])return q.number;
    if(all.size()>=32)all.erase(all.begin());all.push_back({place,time,eye[0],eye[1],eye[2],++next});return next;
}
// One picture's way to the fields. A thread remembers the last few it used.
struct Reader:Place {
    geo::WaterBoundary before{};
    std::vector<Trail> trail;
    int picture=0;
    std::shared_ptr<const Raw> raw(int bx,int bz,double deep)const{
        return raws().get({picture,bx,bz,0},size_t(1)<<20,[&]{
            auto r=std::make_shared<Raw>();constexpr int tiles=int(side/(grain*B)+.5);const auto down=[](int a,int b){return a>=0?a/b:-((-a+b-1)/b);};const int kx=down(bx,tiles),kz=down(bz,tiles);const Stream* s=tile(kx,kz,deep);if(s->dry)return std::shared_ptr<const Raw>(r);
            r->known=true;for(int n=0;n<B*B;n+=lanes){
                double x[lanes],y[lanes],z[lanes];const int m=std::min(lanes,B*B-n);
                for(int i=0;i<lanes;++i){const int q=n+std::min(i,m-1);x[i]=(bx*B+q%B)*grain;z[i]=(bz*B+q/B)*grain;y[i]=between(*s,(x[i]-kx*side)/cell,(z[i]-kz*side)/cell).level;}
                const V p=toPoint(x,y,z);const F far=hi(.01f,len(p));const V d=p*(1.f/far);civcity::Rays q{};for(int i=0;i<lanes;++i){q.d[0][i]=d.x.v[i];q.d[1][i]=d.y.v[i];q.d[2][i]=d.z.v[i];q.far[i]=far.v[i];q.pixel[i]=5e-4f;}
                alignas(64) float a[civcity::most],b[civcity::most];civcity::shadow(*view,q,lanes,(1u<<m)-1,a,b);for(int i=0;i<m;++i){r->sun[0][size_t(n+i)]=uint8_t(std::lround(255*std::clamp(a[i],0.f,1.f)));r->sun[1][size_t(n+i)]=uint8_t(std::lround(255*std::clamp(b[i],0.f,1.f)));}
            }
            return std::shared_ptr<const Raw>(r);});
    }
    std::shared_ptr<const Shade> shade(int bx,int bz,double deep)const{
        return shades().get({picture,bx,bz,0},size_t(2)<<20,[&]{
            struct Weight {int x,z;float w;};static const std::vector<Weight> near=[]{std::vector<Weight> q;for(int z=-5;z<=5;++z)for(int x=-5;x<=5;++x){const float far=float(grain)*std::sqrt(float(x*x+z*z)),w=std::exp(-far/.42f)*(1-step01(1.5f,2.1f,far));if(w>0)q.push_back({x,z,w});}return q;}();
            std::shared_ptr<const Raw> r[9];for(int i=0;i<9;++i)r[i]=raw(bx+i%3-1,bz+i/3-1,deep);auto o=std::make_shared<Shade>();o->known=true;
            for(int j=0;j<=B;++j)for(int i=0;i<=B;++i){float a=0,b=0,n=0;for(const Weight& w:near){const int x=i+w.x+B,z=j+w.z+B;const Raw& q=*r[z/B*3+x/B];if(!q.known)continue;const size_t e=size_t(z%B*B+x%B);a+=w.w*q.sun[0][e];b+=w.w*q.sun[1][e];n+=w.w;}
                const float k=n>0?257.f/n:0.f;const size_t e=size_t(j*(B+1)+i);o->sun[0][e]=uint16_t(std::lround(n>0?a*k:65535.f));o->sun[1][e]=uint16_t(std::lround(n>0?b*k:65535.f));}
            return std::shared_ptr<const Shade>(o);});
    }
    IN_CITYLIGHT static bool soft(const void* o,V p,F use,F& main,F& second)
#ifdef PART_CITYLIGHT
    {
        const Reader& r=*static_cast<const Reader*>(o);if(!r.picture)return false;static thread_local std::array<std::pair<Key,std::shared_ptr<const Shade>>,16> held;const F a=dot(p,r.east),b=dot(p,r.up),c=dot(p,r.north);
        for(int i=0;i<lanes;++i)if(use.v[i]>0){
            const double x=(r.eye[0]+a.v[i])/grain,z=(r.eye[2]+c.v[i])/grain;const int bx=int(std::floor(x/B)),bz=int(std::floor(z/B));const Key k{r.picture,bx,bz,0};auto& h=held[size_t((bx&3)|(bz&3)<<2)];if(!h.second||!(h.first==k))h={k,r.shade(bx,bz,r.eye[1]+b.v[i])};
            const float u=float(x-double(bx)*B),v=float(z-double(bz)*B);const int m=std::clamp(int(u),0,B-1),n=std::clamp(int(v),0,B-1);const float fu=std::clamp(u-m,0.f,1.f),fv=std::clamp(v-n,0.f,1.f);
            const auto four=[&](const std::array<uint16_t,(B+1)*(B+1)>& q){const uint16_t* e=q.data()+n*(B+1)+m;return ((e[0]*(1-fu)+e[1]*fu)*(1-fv)+(e[B+1]*(1-fu)+e[B+2]*fu)*fv)*(1/65535.f);};main.v[i]=four(h.second->sun[0]);second.v[i]=four(h.second->sun[1]);
        }
        return true;
    }
#else
    ;
#endif
    void boats(double time){                                       // the boats of this time, each with the last 44 seconds of its way
        std::shared_ptr<const Fleet> f;{std::lock_guard<std::mutex> hold(fleetGate());for(const auto& q:fleets())if(q->time==time)f=q;}if(!f)return;
        for(const washtrack::Track& b:f->all){
            double m[3],e[3];for(int k=0;k<3;++k)e[k]=origin[k]+eye[0]*axes.east[k]+eye[1]*axes.up[k]+eye[2]*axes.north[k];for(int k=0;k<3;++k)m[k]=b.c[k]-e[k];if(m[0]*m[0]+m[1]*m[1]+m[2]*m[2]>3000.*3000.)continue;
            Trail t;t.speed=float(b.speed);t.beam=float(b.beam);t.length=float(b.length);const V up_=up;V lo_(0);float far=0;
            for(int i=0;i<=Trail::most;++i){const auto q=washtrack::at(b,time-i*double(Trail::pace));float v[3];for(int k=0;k<3;++k)v[k]=float(m[k]+(q.x+q.cx*.46*b.length)*b.a[k]+(q.z+q.cz*.46*b.length)*b.o[k]);t.at[i]=V(F(v[0]),F(v[1]),F(v[2]));lo_=lo_+t.at[i]*(1.f/(Trail::most+1));}
            for(int i=0;i<Trail::most;++i)t.side[i]=norm(cross(up_,t.at[i+1]-t.at[i]));t.middle=lo_;for(int i=0;i<=Trail::most;++i)far=std::max(far,len(t.at[i]-lo_).v[0]);t.reach=far+.4f*float(b.speed)*Trail::most+2;
            for(int j=0;j<Trail::pieces;++j){V c(0);float q=0;for(int i=0;i<=Trail::piece;++i)c=c+t.at[j*Trail::piece+i]*(1.f/(Trail::piece+1));for(int i=0;i<=Trail::piece;++i)q=std::max(q,len(t.at[j*Trail::piece+i]-c).v[0]);
                const float back=(j+1)*Trail::piece*Trail::pace*t.speed;t.ball[j]=c;t.round[j]=q+.01f;t.wide[j]=1.15f*std::max(.372f*std::max(.3f,back),1.25f*(.50f*t.beam+.24f*std::sqrt(t.beam*back)))+.5f;}
            trail.push_back(t);
        }
    }
    // near: what stands close by throws the waves back, as if the boat were behind it.
    bool wakes(V p,F width,wash::Touch& t)const{
        if(trail.empty())return false;bool any_=false;const F far_=hi(.01f,len(p)),down=hi(.02f,absF(dot(p,up))/far_),longer=1.f/sq(down)-1.f;const V flat=p-up*dot(p,up),level=flat*(1.f/hi(.01f,len(flat)));const auto close=t.near<8.f;
        for(const Trail& b:trail){
            const Behind r=behind(b,p,up,width,level,longer,true);if(any(r.stir>0.f)||any(absF(r.slope.x)+absF(r.slope.y)+absF(r.slope.z)+r.lost>0.f)){any_=true;t.wake=t.wake+r.slope;t.stir=hi(t.stir,r.stir);t.lost=t.lost+r.lost;}
            if(any(close)){const Behind e=behind(b,p-t.out*(2.f*t.near),up,width,level,longer,false);const F share=mask(.7f*smooth(8.f,2.f,t.near),close);if(any((absF(e.slope.x)+absF(e.slope.y)+absF(e.slope.z))*share>0.f)){any_=true;t.wake=t.wake+(e.slope-t.out*(2.f*dot(t.out,e.slope)))*share;t.lost=t.lost+e.lost*sq(share);}}
        }
        return any_;
    }
    struct Held {const void* of=nullptr;Key k{-1,0,0,0};std::shared_ptr<const Field> it;};
    IN_NEWCITY const Field* field(int x,int z,int y)const
#ifdef PART_NEWCITY
    {                      // a plain pointer: the thread holds the field; counting owners for every ray would make all threads wait for each other
        static thread_local std::array<Held,16> held;const Key k{number,x,z,y};Held& h=held[size_t((x&3)|(z&3)<<2)];if(h.it&&h.k==k)return h.it.get();h.it=fields().get(k,limit()*3/4,[&]{return makeField(*this,k);});h.k=k;return h.it.get();}
#else
    ;
#endif
    const Stream* tile(int kx,int kz,double y)const{                 // the river of a tile, remembered by the thread
        static thread_local std::array<std::pair<Key,std::shared_ptr<const Stream>>,16> held;const Key k{number,kx,kz,int(std::floor(y/8))};auto& h=held[size_t((kx&3)|(kz&3)<<2)];if(!h.second||!(h.first==k))h={k,stream(*this,kx,kz,y)};return h.second.get();}
    struct Near {float d=9.f,nx=0,nz=0,foam=0,lee=0;bool any=false;};
    Near nearest(int kx,int kz,int ky,double x,double z)const{
        Near r;const Field* f=field(kx,kz,ky);if(f->empty)return r;
        const double u=(x-kx*side)/cell,v=(z-kz*side)/cell;const float px=float((u+M)*cell),pz=float((v+M)*cell);const int a=std::clamp(int(std::floor(u+M-.5)),0,D-2),b=std::clamp(int(std::floor(v+M-.5)),0,D-2);
        float best=1e9f,bx=0,bz=0;unsigned last=65536;for(int q:{b*D+a,b*D+a+1,b*D+a+D,b*D+a+D+1}){const unsigned n=f->near[size_t(q)];if(n==65535||n==last)continue;last=n;const Cut& c=f->cut[n];float dx=px-c.x,dz=pz-c.z;const float s=std::clamp(-dx*c.nz+dz*c.nx,-c.half,c.half);dx+=s*c.nz;dz-=s*c.nx;const float d=dx*dx+dz*dz;if(d<best){best=d;bx=dx;bz=dz;}}
        const float d=std::sqrt(best);if(!(d<9.f))return r;r.any=true;r.d=d;r.nx=bx/std::max(d,.001f);r.nz=bz/std::max(d,.001f);
        const int p=std::min(N-1,int(u)),e_=std::min(N-1,int(v));const float fu=float(u-p),fv=float(v-e_);const auto four=[&](const std::vector<uint8_t>& m){const uint8_t* e=m.data()+e_*(N+1)+p;return ((e[0]*(1-fu)+e[1]*fu)*(1-fv)+(e[N+1]*(1-fu)+e[N+2]*fu)*fv)*(1/255.f);};
        r.lee=four(f->lee);r.foam=four(f->foam);return r;
    }
    bool look(const double (&x)[lanes],const double (&y)[lanes],const double (&z)[lanes],unsigned which,wash::Touch& t,V& out)const{
        bool any=false;F ox(0),oz(0),fx(0),fz(0);
        for(int i=0;i<lanes;++i)if(which>>i&1){
            const int kx=int(std::floor(x[i]/side)),kz=int(std::floor(z[i]/side));const Stream* s0=tile(kx,kz,y[i]);if(s0->dry)continue;      // waves lift the water through the layers: the still height decides
            const Flow w=between(*s0,(x[i]-kx*side)/cell,(z[i]-kz*side)/cell);const float run=kinds()?step01(.15f,.6f,w.run):1.f;if(!(run>0))continue;
            if(!(w.wet>0))continue;const Near q=nearest(kx,kz,int(std::floor(y[i]/bank)),x[i],z[i]);
            if(!q.any)continue;const float d=q.d+9.f*(1-run);if(!(d<9.f))continue;any=true;const float into=-(w.x*q.nx+w.z*q.nz);
            t.near.v[i]=d;ox.v[i]=q.nx;oz.v[i]=q.nz;fx.v[i]=w.x;fz.v[i]=w.z;t.push.v[i]=run*std::max(0.f,into);t.slip.v[i]=run*std::abs(w.x*q.nz-w.z*q.nx);t.pace.v[i]=std::sqrt(w.x*w.x+w.z*w.z);t.lee.v[i]=run*q.lee;t.foam.v[i]=run*q.foam;
        }
        if(any){out=east*ox+north*oz;t.flow=east*fx+north*fz;}return any;
    }
    // How wet a built surface is that a ray meets at p (metres from the camera): 1 at the water, 0 above what waves and spray reach. The reach follows from the speed of the current there.
    // Smooth chance over the city's own metres, the same on every machine: no sine, so no row of equal scallops.
    static float chance(int a,int b,unsigned c){unsigned h=unsigned(a)*0x9E3779B1u^unsigned(b)*0x85EBCA77u^c*0xC2B2AE3Du;h^=h>>15;h*=0x2C1B3C6Du;h^=h>>12;h*=0x297A2D39u;h^=h>>15;return float(h>>8)*(1.f/16777216.f);}
    static float rough(double u,double v,unsigned c){const double a=std::floor(u),b=std::floor(v);const float s=step01(0,1,float(u-a)),t=step01(0,1,float(v-b));const int i=int(a),j=int(b);return (chance(i,j,c)*(1-s)+chance(i+1,j,c)*s)*(1-t)+(chance(i,j+1,c)*(1-s)+chance(i+1,j+1,c)*s)*t;}
    F damp(V p,F width,unsigned bits)const{
        F r(0);const F a=dot(p,east),b=dot(p,up),c=dot(p,north);
        for(int i=0;i<lanes;++i)if(bits>>i&1&&width.v[i]<gone){
            const double x=eye[0]+a.v[i],y=eye[1]+b.v[i],z=eye[2]+c.v[i];const int kx=int(std::floor(x/side)),kz=int(std::floor(z/side));
            const Stream* s0=tile(kx,kz,y);if(s0->dry)continue;Flow w=between(*s0,(x-kx*side)/cell,(z-kz*side)/cell);const float run=kinds()?step01(.15f,.6f,w.run):1.f;if(!(run>0))continue;const float over=float(y-w.level);if(over>1.2f||over<-3.f)continue;
            // Turned grids of 2.6, .74 and .19 m: how high the last waves reached here. What a pixel cannot show goes to its mean.
            const float wide=width.v[i],k2=1-step01(.2f,.5f,wide),k3=1-step01(.05f,.13f,wide);
            const float rag=.46f*rough((x*.83+z*.56)/2.6,(z*.83-x*.56)/2.6,1)+.32f*(.5f+k2*(rough((x*.34-z*.94)/.74,(z*.34+x*.94)/.74,2)-.5f))+.22f*(.5f+k3*(rough((x*.97+z*.24)/.19+y*2.1,(z*.97-x*.24)/.19-y*1.7,3)-.5f));
            const float speed2=w.x*w.x+w.z*w.z,top=(.27f-.17f*step01(.1f,.6f,std::sqrt(speed2))+.045f*std::sqrt(speed2)+.6f*speed2/19.62f)*(.35f+1.3f*rag),half=.5f*wide;
            // Full of water at the bottom, drying upwards: one soft fade over the whole reach, and the fainter rim of the last wave on top of it.
            const float rim=1-step01(top*.86f-half,top*1.08f+half+.004f,over),soak=1-step01(-half,top*.92f+half,over);
            r.v[i]=run*(.36f*rim+.64f*soak)*(1-step01(.4f*gone,gone,wide));
        }
        return r;
    }
    static constexpr float gone=.9f;                              // a pixel that covers more water than this shows none of it
    void say()const{if(!tells())return;static std::atomic<int> said{0};if(said++>=4)return;std::fprintf(stderr,"PLACE %d eye %.3f %.3f %.3f origin %.4f %.4f %.4f east %.9f %.9f %.9f up %.9f %.9f %.9f north %.9f %.9f %.9f\n",number,eye[0],eye[1],eye[2],origin[0],origin[1],origin[2],axes.east[0],axes.east[1],axes.east[2],axes.up[0],axes.up[1],axes.up[2],axes.north[0],axes.north[1],axes.north[2]);}
    IN_NEWCITY static bool touch(const void* o,V p,F width,wash::Touch& t)
#ifdef PART_NEWCITY
    {
        const Reader& r=*static_cast<const Reader*>(o);r.say();const F across=width;width=width/sqrtF(hi(.03f,absF(dot(p,r.up))/hi(.01f,len(p))));const auto fine=width<gone;if(!any(width<(r.trail.empty()?gone:3.f)))return false;(void)fine;const long long t0=timed()?stamp():0;unsigned which=0;double x[lanes],y[lanes],z[lanes];const F a=dot(p,r.east),b=dot(p,r.up),c=dot(p,r.north);
        for(int i=0;i<lanes;++i){which|=unsigned(width.v[i]<gone&&p.x.v[i]==p.x.v[i])<<i;x[i]=r.eye[0]+a.v[i];y[i]=r.eye[1]+b.v[i];z[i]=r.eye[2]+c.v[i];}
        bool q=r.look(x,y,z,which,t,t.out);q|=r.wakes(p,across,t);if(q){const F keep=smooth(gone,.45f*gone,width);t.foam=t.foam*keep;t.lee=t.lee*keep;t.push=t.push*keep;t.stir=t.stir*smooth(3.f,1.2f,width);}if(timed()){++clock.asked;clock.askTime+=stamp()-t0;}return q;
    }
#else
    ;
#endif
    // The same for the sea and for lakes, in the words of the engine's own piers (fields.hpp, Anchorage). What the game's older harbours answer comes first.
    static geo::Anchorage ask(const void* o,V p,F width){
        const Reader& r=*static_cast<const Reader*>(o);geo::Anchorage q=r.before?r.before.sample(r.before.data,p,width):geo::Anchorage{};wash::Touch t;if(!touch(o,p,width,t))return q;
        const auto nearer=t.near<q.range;q.range=sel(nearer,t.near,q.range);q.out=sel(nearer,t.out,q.out);const F high=r.eye[1]>1e5?F(1e9f):F(float(r.eye[1]))+dot(p,r.up);      // the open sea throws its swell back from walls and has surf there; a lake does not
        q.coupling=sel(nearer,.75f*smooth(6.f,.39f,width)*smooth(9.f,1.f,t.near)*smooth(9.f,5.f,high),q.coupling);static const float calm=[]{const char* e=std::getenv("PERI_CIV_WASHSURF");return e&&*e?float(std::atof(e)):1.f;}();if(calm<1.f)q.surf=sel(nearer,calm*smooth(.8f,.18f,width),q.surf);
        const auto s=wash::standing(t,F(0),width);q.wakeGradient=q.wakeGradient+s.slope+t.wake;q.ours=hi(t.foam,.86f*t.stir);q.beside=wash::ramp(F(1.1f),F(.04f),t.near)*smooth(.9f,.35f,width);q.current=t.flow;q.seep=smooth(4.f,2.6f,t.near)*smooth(.5f,.2f,width);return q;
    }
};
}
