#pragma once
// Light agent a70b2d80e634ea75e. The far part of the sky light, made only where it is looked at (PERI_CIV_FARMAP=metres between points close by, 0 or unset: off). For cities of any size: nothing is made at loading, the memory has a limit.
// Points on a grid: 8 m apart up to 320 m from the eye, twice as wide at every doubling of the distance, mixed softly between two grids. Each holds, for 36 directions, what lies BEYOND the near rays (40 m, or PERI_CIV_FARNEAR for the first leg and PERI_CIV_FARLATER for the later ones: then there are two kinds of points, over the same patches):
// how much of it leaves the city, and which patch of far wall fills the rest. The stored rays start that far away from the point. Between points everything is mixed evenly along all three axes.
// A patch is a piece of wall (16 m, farther from the point up to half as wide as it is far, one of six sides): four fixed examples of its surface, colour, light of the sky, eight patches it sees itself. How much of a sun reaches it is kept for net points 6 degrees apart on the sky and mixed evenly between four of them.
// Every number depends only on the city, the suns and its own name, never on who asks first: strips, players and machines get the same light, whether it was kept, thrown away or made anew.
#include <algorithm>
#include <array>
#include <cstring>
#include <immintrin.h>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <mutex>
#include <vector>
namespace peri::civ {
struct FarLight {float open=0,sky[3]{},sun[2][3]{};};                      // share that leaves the city; light of far walls: times the full sky, times each sun's beam
struct FarCity {                                                            // the city behind the map; all three are asked from many threads
    std::function<bool(const double* o,const double* d,double far,double& t,double* n)> wall;      // nearest wall, n against the ray
    std::function<void(const double* o,const double* d,double far,float* colour)> colour;          // of the wall this ray meets
    std::function<bool(const double* o,const double* d)> blocked;                                    // anything between here and the sun
};
class FarStore {
    using u64=std::uint64_t;using u32=std::uint32_t;using u16=std::uint16_t;
    static constexpr int side=6,dirs=side*side,samples=4,links=8,rays=4;
    static constexpr double step=6*M_PI/180;static constexpr float unit=2.f/65535;static constexpr u32 none=~0u;
    struct Point {u64 key;std::atomic<u32> used{0};std::array<u32,dirs> wall;std::array<std::uint8_t,dirs> open;};
    struct Patch {
        u64 name;std::atomic<u32> used{0};float p[samples][3];std::int8_t n[samples][2];int count=0;float tint[3];u64 sees[links];      // sees: names, 0: sky
        std::atomic<int> ready{0};u32 link[links];float sky[3];                     // made at first use, from the patches it sees
        std::atomic<u32> net[16];std::atomic<u64> now[4][3];
        Patch(){for(auto& q:net)q.store(0,std::memory_order_relaxed);for(auto& q:now)for(auto& e:q)e.store(0,std::memory_order_relaxed);}
    };
    struct World {                                                          // all that is kept. Only grows; when it is large a new one takes over what was used lately, and the old one goes with its last picture
        static constexpr u32 pointSlots=1u<<17,patchSlots=1u<<19;std::unique_ptr<std::atomic<Point*>[]> point{new std::atomic<Point*>[pointSlots]};std::unique_ptr<std::atomic<Patch*>[]> patch{new std::atomic<Patch*>[patchSlots]};
        std::atomic<u32> points{0},patches{0},lost{0};u32 startPoints=0,startPatches=0;
        World(){for(u32 i=0;i<pointSlots;++i)point[i].store(nullptr,std::memory_order_relaxed);for(u32 i=0;i<patchSlots;++i)patch[i].store(nullptr,std::memory_order_relaxed);}
        ~World(){for(u32 i=0;i<pointSlots;++i)delete point[i].load(std::memory_order_relaxed);for(u32 i=0;i<patchSlots;++i)delete patch[i].load(std::memory_order_relaxed);}
        size_t bytes()const{return size_t(points)*sizeof(Point)+size_t(patches)*sizeof(Patch)+pointSlots*8+patchSlots*8;}
        static u32 hash(u64 k){k^=k>>31;k*=0x9e3779b97f4a7c15ull;return u32(k>>40);}
        Point* findPoint(u64 k)const{for(u32 i=hash(k)%pointSlots;;i=(i+1)%pointSlots){Point* q=point[i].load(std::memory_order_acquire);if(!q||q->key==k)return q;}}
        Point* keep(std::unique_ptr<Point>& n){                              // null: full, the caller uses its own
            if(points.load(std::memory_order_relaxed)>=100000)return nullptr;
            for(u32 i=hash(n->key)%pointSlots;;i=(i+1)%pointSlots){Point* q=point[i].load(std::memory_order_acquire);if(!q&&point[i].compare_exchange_strong(q,n.get(),std::memory_order_acq_rel,std::memory_order_acquire)){++points;return n.release();}if(q->key==n->key)return q;}}
        int findPatch(u64 k)const{for(u32 i=hash(k)%patchSlots;;i=(i+1)%patchSlots){Patch* q=patch[i].load(std::memory_order_acquire);if(!q)return -1;if(q->name==k)return int(i);}}
        u32 keep(std::unique_ptr<Patch> n){                                  // no room: counted in lost and told, never silent
            if(patches.load(std::memory_order_relaxed)>=400000){++lost;return none;}
            for(u32 i=hash(n->name)%patchSlots;;i=(i+1)%patchSlots){Patch* q=patch[i].load(std::memory_order_acquire);if(!q&&patch[i].compare_exchange_strong(q,n.get(),std::memory_order_acq_rel,std::memory_order_acquire)){++patches;n.release();return i;}if(q->name==n->name)return i;}}
    };
public:
    struct Now {double sun[2][3];u32 epoch=0;bool up[2]{};int id[2][4]{};float w[2][4]{};std::shared_ptr<World> world;};      // one position of both suns
    FarStore(FarCity c,double cell_,double reach_,double fine_,double first_=40,double later_=40):city(std::move(c)),cell(cell_),reach(reach_),fine(fine_),start{first_,later_},world(std::make_shared<World>()){}

    std::shared_ptr<const Now> now(const double* a,const double* b){
        std::lock_guard<std::mutex> hold(gate);for(const auto& q:held)if(same(q->sun[0],a)&&same(q->sun[1],b))return q;
        auto n=std::make_shared<Now>();n->epoch=++epoch;const double* s[2]={a,b};for(int k=0;k<2;++k){std::copy(s[k],s[k]+3,n->sun[k]);n->up[k]=s[k][1]>=-.12;if(n->up[k])net(s[k],n->id[k],n->w[k]);}
        if(say)told_();renew();n->world=world;most=std::max(most,world->bytes());if(held.size()>=6)held.erase(held.begin());held.push_back(n);return n;}
    // far: metres from the eye to p. leg: 0 the first, 1 a later one
    FarLight at(const Now& t,const double* p,const double* d,double far,int leg=0){
        if(start[0]==start[1])leg=0;
        const double l=std::max(0.,std::log2(std::max(1.,far)/fine));int g=std::min(6,int(l));double f=g>=6?0:std::clamp((l-g-.6)/.4,0.,1.);f=f*f*(3-2*f);FarLight s=on(t,p,d,g,leg);
        if(f>0){const FarLight c=on(t,p,d,g+1,leg);const float a=float(f),b=1-a;s.open=s.open*b+c.open*a;for(int i=0;i<3;++i){s.sky[i]=s.sky[i]*b+c.sky[i]*a;for(int k=0;k<2;++k)s.sun[k][i]=s.sun[k][i]*b+c.sun[k][i]*a;}}return s;}
    bool say=false;                                                         // tells its numbers at every new position of the suns
    void told(){std::lock_guard<std::mutex> hold(gate);told_();}
private:
    void told_(){std::fprintf(stderr,"FARMAP: %u points and %u patches kept now, most %.1f MB; made in all %llu points, %llu patches, %llu net points; renewed %u times, %u positions of the suns; %u patches found no room; %.1f ms of one core for making points\n",world->points.load(),world->patches.load(),std::max(most,world->bytes())/1e6,(unsigned long long)madePoints.load(),(unsigned long long)madePatches.load(),(unsigned long long)madeNets.load(),renewed,epoch-3,lostBefore+world->lost.load(),madeTime.load()/1e6);}
    static bool same(const double* a,const double* b){return std::abs(a[0]-b[0])+std::abs(a[1]-b[1])+std::abs(a[2]-b[2])<1e-9;}
    static constexpr int half=1<<18;static u64 pack(int high,int x,int y,int z){return u64(high)<<57|u64(x+half)<<38|u64(y+half)<<19|u64(z+half);}
    static void unpack(u64 k,int& high,int* c){high=int(k>>57);c[0]=int(k>>38&0x7ffff)-half;c[1]=int(k>>19&0x7ffff)-half;c[2]=int(k&0x7ffff)-half;}
    // Directions: a square folded round the sphere.
    static int wayName(const double* d){const double s=std::abs(d[0])+std::abs(d[1])+std::abs(d[2]);double a=d[0]/s,b=d[2]/s;if(d[1]<0){const double q=(1-std::abs(b))*(a<0?-1:1);b=(1-std::abs(a))*(b<0?-1:1);a=q;}
        const auto k=[](double e){const int i=int((e*.5+.5)*side);return i<0?0:i>=side?side-1:i;};return k(b)*side+k(a);}
    static void fold(double a,double b,double* d){const double h=1-std::abs(a)-std::abs(b);double x=a,z=b;if(h<0){x=(1-std::abs(b))*(a<0?-1:1);z=(1-std::abs(a))*(b<0?-1:1);}const double k=1/std::sqrt(x*x+h*h+z*z);d[0]=x*k;d[1]=h*k;d[2]=z*k;}
    static void wayOf(int n,double u,double v,double* d){fold((n%side+u)/side*2-1,(n/side+v)/side*2-1,d);}
    static void spread(const double* m,double a,double b,double* d){const double x[3]={std::abs(m[1])<.9?0.:1.,std::abs(m[1])<.9?1.:0.,0};double u[3]={x[1]*m[2]-x[2]*m[1],x[2]*m[0]-x[0]*m[2],x[0]*m[1]-x[1]*m[0]};const double l=std::sqrt(u[0]*u[0]+u[1]*u[1]+u[2]*u[2]);for(double& q:u)q/=l;
        const double v[3]={m[1]*u[2]-m[2]*u[1],m[2]*u[0]-m[0]*u[2],m[0]*u[1]-m[1]*u[0]},r=std::sqrt(a),c=std::sqrt(1-a);for(int k=0;k<3;++k)d[k]=m[k]*c+u[k]*r*std::cos(2*M_PI*b)+v[k]*r*std::sin(2*M_PI*b);}
    static double wide(int size){return 16.*(1<<size);}
    static int sizeFor(int grid,double away){int k=std::clamp(grid-1,0,5);while(k<5&&wide(k+1)<=away*.5)++k;return k;}      // patches: 16 m near by, half as wide as they are far from the point, never finer than its grid
    static u64 nameOf(const double* p,const double* n,int size){int f=0;for(int a=1;a<3;++a)if(std::abs(n[a])>std::abs(n[f])+1e-6)f=a;const int s=f*2+(n[f]<0);int c[3];for(int a=0;a<3;++a)c[a]=int(std::floor((p[a]+n[a]*.05)/wide(size)));return pack((size*6+s)+1,c[0],c[1],c[2]);}

    // Keep what the last pictures used, drop the rest. Called at a new position of the suns only, so at most once a picture.
    void renew();

    FarLight on(const Now&,const double*,const double*,int,int);
    void direction(World& w,Point* r,int n){
        const u64 key=r->key;
        // Only a finished count (0..4) publishes its matching wall slot.
        static std::mutex bins[512];
        std::lock_guard<std::mutex> hold(bins[(World::hash(key)^u32(n)*13u)&511u]);
        if(__atomic_load_n(&r->open[size_t(n)],__ATOMIC_ACQUIRE)!=255)return;
        const auto t0=std::chrono::steady_clock::now();int grid,c[3];unpack(key,grid,c);const double nearEnd=start[grid>>3];grid&=7;const double m=cell*(1<<grid),p[3]={c[0]*m,c[1]*m,c[2]*m};u32 h=World::hash(key)*2654435761u;
        for(int j=0;j<n;++j)h=h*1664525u+1013904223u;
        {int open=0,hits=0;u64 name[rays];for(int k=0;k<rays;++k){double d[3],o[3],g[3],t=0;wayOf(n,k&1?.75:.25,k&2?.75:.25,d);for(int a=0;a<3;++a)o[a]=p[a]+d[a]*nearEnd;if(!city.wall(o,d,reach-nearEnd,t,g)){++open;continue;}double q[3];for(int a=0;a<3;++a)q[a]=o[a]+d[a]*t;name[hits++]=nameOf(q,g,sizeFor(grid,nearEnd+t));}
            h=h*1664525u+1013904223u;r->wall[size_t(n)]=hits?patchOf(w,name[(h>>16)%u32(hits)]):none;
            __atomic_store_n(&r->open[size_t(n)],std::uint8_t(open),__ATOMIC_RELEASE);}
        madeTime+=u64(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-t0).count());}

    std::unique_ptr<Point> makePoint(World& w,u64 key){
        ++madePoints;const auto t0=std::chrono::steady_clock::now();auto r=std::make_unique<Point>();r->key=key;int grid,c[3];unpack(key,grid,c);const double nearEnd=start[grid>>3];grid&=7;const double m=cell*(1<<grid),p[3]={c[0]*m,c[1]*m,c[2]*m};u32 h=World::hash(key)*2654435761u;
        for(int n=0;n<dirs;++n){int open=0,hits=0;u64 name[rays];for(int k=0;k<rays;++k){double d[3],o[3],g[3],t=0;wayOf(n,k&1?.75:.25,k&2?.75:.25,d);for(int a=0;a<3;++a)o[a]=p[a]+d[a]*nearEnd;if(!city.wall(o,d,reach-nearEnd,t,g)){++open;continue;}double q[3];for(int a=0;a<3;++a)q[a]=o[a]+d[a]*t;name[hits++]=nameOf(q,g,sizeFor(grid,nearEnd+t));}
            h=h*1664525u+1013904223u;r->open[size_t(n)]=std::uint8_t(open);r->wall[size_t(n)]=hits?patchOf(w,name[(h>>16)%u32(hits)]):none;}
        madeTime+=u64(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-t0).count());return r;}
    u32 patchOf(World& w,u64 name);
    // Always the same examples: straight looks at the piece from its open side, at sixteen fixed spots, the first four that meet a surface facing this way.
    std::unique_ptr<Patch> makePatch(u64 name){
        ++madePatches;auto r=std::make_unique<Patch>();r->name=name;int high,c[3];unpack(name,high,c);const int size=(high-1)/6,s=(high-1)%6,f=s>>1;const double w=wide(size),sign=s&1?-1:1;double sum[3]{};
        for(int k=0;k<16&&r->count<samples;++k){const int e=(f+1)%3,g=(f+2)%3,i=k*5%16;double o[3],d[3]{},n[3],t=0;o[e]=(c[e]+((i&3)+.5)/4)*w;o[g]=(c[g]+((i>>2)+.5)/4)*w;o[f]=(c[f]+(sign>0?1:0))*w;d[f]=-sign;
            if(!city.wall(o,d,w,t,n))continue;int m=0;for(int a=1;a<3;++a)if(std::abs(n[a])>std::abs(n[m])+1e-6)m=a;if(m!=f||n[f]*sign<=0)continue;
            float t_[3]={.35f,.33f,.3f};city.colour(o,d,t+.05,t_);for(int a=0;a<3;++a){r->p[r->count][a]=float(o[a]+d[a]*t);sum[a]+=t_[a];}
            const double l=std::abs(n[0])+std::abs(n[1])+std::abs(n[2]);double x=n[0]/l,z=n[2]/l;if(n[1]<0){const double q=(1-std::abs(z))*(x<0?-1:1);z=(1-std::abs(x))*(z<0?-1:1);x=q;}r->n[r->count][0]=std::int8_t(std::lround(x*127));r->n[r->count][1]=std::int8_t(std::lround(z*127));++r->count;}
        if(!r->count){for(int a=0;a<3;++a){r->p[0][a]=float((c[a]+.5)*w);sum[a]=.33;}double n[3]{};n[f]=sign;const double x=n[1]<0?1.:n[0],z=n[1]<0?1.:n[2];r->n[0][0]=std::int8_t(std::lround(x*127));r->n[0][1]=std::int8_t(std::lround(z*127));r->count=1;}      // only slivers here: its middle, middling grey
        for(int a=0;a<3;++a)r->tint[a]=float(sum[a]/r->count);
        for(int k=0;k<links;++k){double p[3],n[3],o[3],d[3],t=0,g[3];example(*r,k%r->count,p,n);spread(n,(k+.5)/links,std::fmod(k*.618034+.137*double(name%97),1.),d);for(int a=0;a<3;++a)o[a]=p[a]+n[a]*.03;r->sees[k]=0;if(city.wall(o,d,reach,t,g)){double q[3];for(int a=0;a<3;++a)q[a]=o[a]+d[a]*t;r->sees[k]=nameOf(q,g,std::max(1,std::min(5,size+1)));}}
        return r;}
    static void example(const Patch& q,int k,double* p,double* n){fold(q.n[k][0]/127.,q.n[k][1]/127.,n);for(int a=0;a<3;++a)p[a]=q.p[k][a];}
    static float openSky(const Patch& q){int n=0;for(u64 e:q.sees)n+=!e;return float(n)/links;}
    void ready(World& w,Patch& q){                                         // may be done twice at the same time: the same numbers
        u32 link[links];float sky[3];const float own=openSky(q);for(int a=0;a<3;++a)sky[a]=own;
        for(int k=0;k<links;++k){link[k]=none;if(!q.sees[k])continue;link[k]=patchOf(w,q.sees[k]);if(link[k]==none)continue;const Patch& e=*w.patch[link[k]].load(std::memory_order_acquire);const float o=openSky(e);for(int a=0;a<3;++a)sky[a]+=e.tint[a]*o/links;}
        int zero=0;if(q.ready.compare_exchange_strong(zero,1,std::memory_order_acq_rel)){std::copy(link,link+links,q.link);for(int a=0;a<3;++a)q.sky[a]=sky[a]*q.tint[a];q.ready.store(2,std::memory_order_release);}else while(q.ready.load(std::memory_order_acquire)!=2){}}
    // The net over the sky: 60 columns round, rows every 6 degrees. Neighbours differ in the last bit of row or column, so the four in use never share a drawer.
    static void net(const double* s,int* id,float* w){const double h=std::asin(std::clamp(s[1],-1.,1.))/step+15,a=(std::atan2(s[2],s[0])/(2*M_PI)+1)*60;const int j=std::clamp(int(std::floor(h)),0,29),i=int(std::floor(a));const float v=float(std::clamp(h-j,0.,1.)),u=float(a-i);
        for(int k=0;k<4;++k){id[k]=(j+(k>>1))*60+(i+(k&1))%60;w[k]=(k&1?u:1-u)*(k>>1?v:1-v);}}
    float sunAt(Patch& q,int id,int k){
        auto& e=q.net[((id/60)&1)|(id%60&1)<<1|k<<2|(id%60>>1&1)<<3];const u32 v=e.load(std::memory_order_relaxed);if(v>>8==u32(id+1))return float(v&255)/255;
        ++madeNets;const double h=(id/60-15)*step,a=(id%60)*step,d[3]={std::cos(h)*std::cos(a),std::sin(h),std::cos(h)*std::sin(a)};double s=0;for(int i=0;i<q.count;++i){double p[3],n[3],o[3];example(q,i,p,n);const double z=n[0]*d[0]+n[1]*d[1]+n[2]*d[2];if(z<=0)continue;for(int c=0;c<3;++c)o[c]=p[c]+n[c]*.03;if(!city.blocked(o,d))s+=z;}
        const u32 m=u32(s*255/q.count+.5);e.store(u32(id+1)<<8|m,std::memory_order_relaxed);return float(m)/255;}
    float direct(const Now& t,Patch& q,int k){float s=0;if(t.up[k])for(int i=0;i<4;++i)if(t.w[k][i]>0)s+=t.w[k][i]*sunAt(q,t.id[k][i],k);return s;}
    void light(const Now& t,u32 id,float* out);

    const FarCity city;const double cell,reach,fine,start[2];std::mutex gate;std::shared_ptr<World> world;std::vector<std::shared_ptr<const Now>> held;u32 epoch=3,renewed=0,lostBefore=0;size_t most=0;std::atomic<u64> madePoints{0},madePatches{0},madeNets{0},madeTime{0};
};
}
