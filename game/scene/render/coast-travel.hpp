#pragma once
#include "parts.hpp"
#include "shoal.hpp"
#include "screen-size.hpp"
#include "moment-shared.hpp"
#include <unordered_map>
#include <condition_variable>
#include <deque>
#include <thread>
#include <pthread.h>
#include <atomic>
#include <exception>
#include <functional>
// How long a wave still needs to the shore, everywhere near a coast. A wave runs slower in shallow water, so the lines of equal
// travel time ARE the crests of waves that turned towards the beach and got shorter on their way: one field gives direction, length and phase.
// |grad T| = 1/c(depth). Solved on tiles that are fixed in the world, each with a rim wide enough that nothing outside can change it:
// every player and every strip of a picture gets the same waves. Reach: how far out at sea the crests that arrive here have been seen;
// small in a pond, so a pond has no surf.
namespace peri::geo::coastal {
constexpr int side=32,core=128,rim=64,wide=core+2*rim,levels=2,hem=2,extent=core+2*hem;
constexpr double cell[levels]={12.,48.};
constexpr float period[2]={11.f,5.6f};
inline bool on(){static const bool v=[]{const char* q="1";return (q&&std::atoi(q)>0)||screen::by("waves");}();return v;}
struct Key {
    int face=0,level=0,i=0,j=0;
    bool operator==(const Key& k)const{return face==k.face&&level==k.level&&i==k.i&&j==k.j;}
    uint64_t mix()const{return (uint64_t(uint32_t(i))*0x9E3779B97F4A7C15ull)^(uint64_t(uint32_t(j))*0xC2B2AE3D27D4EB4Full)^(uint64_t(face*4+level)*0x165667B19E3779F9ull);}
};
struct Hash {size_t operator()(const Key& k)const{return size_t(k.mix()^(k.mix()>>29));}};
// Work in numbered pieces for the entry this thread is making. Whoever waits for the entry takes pieces too; all are done when this returns.
// The pieces do not depend on each other, so nothing depends on who does them. A piece may ask for other entries: those have teams of their own.
template<class Piece> inline void together(int count,const Piece& piece){
    std::atomic<int> next{0};std::mutex door;std::exception_ptr wrong;
    const std::function<void()> work=[&]{
        momentshared::Team* const before=momentshared::Team::mine();momentshared::Team::mine()=nullptr;
        try{for(int i;(i=next.fetch_add(1,std::memory_order_relaxed))<count;)piece(i);}
        catch(...){std::lock_guard<std::mutex> hold(door);if(!wrong)wrong=std::current_exception();next.store(count);}      // never out of a helper: the maker waits for it
        momentshared::Team::mine()=before;
    };
    if(auto* team=momentshared::Team::mine())team->share(work);else work();
    if(wrong)std::rethrow_exception(wrong);
}
// Each entry is built once, begun by the first who asks; who needs it meanwhile helps with that one entry.
template<class T> struct Store {
    struct Slot {momentshared::Team team;std::atomic<bool> ready{false};std::shared_ptr<const T> value;uint64_t used=0;};
    std::mutex guard;std::unordered_map<Key,std::shared_ptr<Slot>,Hash> map;uint64_t stamp=0;size_t most;
    explicit Store(size_t n):most(n){}
    std::shared_ptr<const T> get(const Key& k){
        for(;;){
        std::shared_ptr<Slot> slot;
        {std::lock_guard<std::mutex> hold(guard);auto& s=map[k];if(!s)s=std::make_shared<Slot>();s->used=++stamp;slot=s;
            if(map.size()>most){auto old=map.end();for(auto p=map.begin();p!=map.end();++p)if(p->second!=slot&&(old==map.end()||p->second->used<old->second->used))old=p;if(old!=map.end())map.erase(old);}}
        if(!slot->ready.load(std::memory_order_acquire)){
            std::exception_ptr wrong;
            slot->team.make([&]{try{slot->value=std::make_shared<const T>(k);slot->ready.store(true,std::memory_order_release);}catch(...){wrong=std::current_exception();}});
            if(!slot->ready.load(std::memory_order_acquire)){      // its maker failed: the entry goes, and whoever waited begins again
                {std::lock_guard<std::mutex> hold(guard);const auto p=map.find(k);if(p!=map.end()&&p->second==slot)map.erase(p);}
                if(wrong)std::rethrow_exception(wrong);
                continue;
            }
        }
        return slot->value;
        }
    }
};
inline void place(double* v,const Key& k,double i,double j){
    const int a=k.face/2,b=(a+1)%3,c=(a+2)%3;const double dx=cell[k.level];
    v[b]=i*dx;v[c]=j*dx;v[a]=(k.face&1?-1.:1.)*std::sqrt(std::max(1.,1.e14-v[b]*v[b]-v[c]*v[c]));
}
// Depth of the still water, 32 x 32 points, positive under water. The same question to the ground as the near shore solver asks.
struct Bed {
    alignas(64) float depth[side*side];
    explicit Bed(const Key& k){
        auto frame=std::make_unique<Frame>();Frame& f=*frame;double c[3];place(c,k,k.i*side+side/2,k.j*side+side/2);
        f.init(0,c[0]*1.e-6,c[1]*1.e-6,c[2]*1.e-6);if(f.chart.active)f.chart.prepare();
        alignas(64) float at[3][side*side];
        for(int y=0;y<side;++y)for(int x=0;x<side;++x){double v[3];place(v,k,k.i*side+x,k.j*side+y);for(int q=0;q<3;++q)at[q][y*side+x]=float(v[q]-c[q]);}
        constexpr int lanes=sizeof(F)/4;const float foot=float(.62*cell[k.level]);
        for(int p=0;p<side*side;p+=lanes){
            auto lane=[&](int q){F w;std::memcpy(&w.v,at[q]+p,sizeof(F));return w;};
            const V point(lane(0),lane(1),lane(2));F metres;
            if(f.chart.active&&any(dot(point,point)>f.chart.empty*f.chart.empty-.0001f)){auto all=evaluate<true>(f,point,len(point),foot);metres=(F(7790.f-f.level)-all.raw)+shoal::channel(f,all);}
            else {auto h=evaluate<false>(f,point,len(point),foot);metres=F(7790.f-f.level)-h.raw;}
            std::memcpy(depth+p,&metres.v,sizeof(F));
        }
    }
};
inline Store<Bed>& beds(){static auto* s=new Store<Bed>(6144);return *s;}      // never destroyed: the thread below may still be at work when the program ends
// Seconds a wave of this period needs for one metre, by depth in steps of 5 cm.
inline const std::array<float,4096>& slowness(int band){
    static const auto table=[]{std::array<std::array<float,4096>,2> t{};
        for(int b=0;b<2;++b)for(int i=0;i<4096;++i){
            const double h=std::max(.12,i*.05),w=6.283185307179586/period[b];double k=std::max(w*w/9.80665,w/std::sqrt(9.80665*h));
            for(int n=0;n<30;++n){const double q=std::tanh(k*h);k-=(9.80665*k*q-w*w)/(9.80665*(q+k*h*(1-q*q)));}
            t[b][i]=float(k/w);}
        return t;}();
    return table[band];
}
enum {swell=0,windsea=1,reach=2,deep=3,limit=4,channels=5};      // limit: metres, the highest wave that is left after all the shallows on its way here
struct Tile {
    bool shore=false;                                             // is there both land and water here
    std::vector<float> data[channels];                            // empty where no shore is near: there the open sea has its own waves
    static void travel(const std::vector<float>& h,int band,double dx,std::vector<float>& T){
        constexpr int n=wide;const auto& table=slowness(band);std::vector<float> slow(n*n);T.assign(n*n,1.e5f);
        for(int p=0;p<n*n;++p){slow[p]=table[std::clamp(int(h[p]*20.f),0,4095)]*float(dx);if(h[p]<=0.f)T[p]=0.f;}
        for(int loop=0;loop<8;++loop){float change=0;
            for(int s=0;s<4;++s){const bool up=s&1,left=s&2;
                for(int y=0;y<n;++y)for(int x=0;x<n;++x){const int j=up?n-1-y:y,i=left?n-1-x:x,p=j*n+i;if(h[p]<=0.f)continue;
                    const float a=std::min(i?T[p-1]:1.e5f,i<n-1?T[p+1]:1.e5f),b=std::min(j?T[p-n]:1.e5f,j<n-1?T[p+n]:1.e5f),q=slow[p],d=std::fabs(a-b);
                    const float t=d>=q?std::min(a,b)+q:.5f*(a+b+std::sqrt(2.f*q*q-d*d));if(t<T[p]){change=std::max(change,std::min(1.e4f,T[p]-t));T[p]=t;}}}
            if(change<.02f)break;}
        // A path that stays inside the rim is certain; longer ones could begin outside. Same limit for every tile, so all tiles agree.
        const int passes=dx>30.?2:14;const float sure=float((rim-passes)*dx)*table[4095];for(float& t:T)t=std::min(t,sure);
        // Behind a rock two fronts meet at a corner; the sea rounds it over about half a wave length. Close to the shore the way stays exact.
        std::vector<float> was,wet(n*n),pull(n*n);for(int p=0;p<n*n;++p){wet[p]=h[p]>0.f?1.f:0.f;pull[p]=std::clamp((h[p]-.5f)*.4f,0.f,1.f);}
        for(int pass=0;pass<passes;++pass){was=T;for(int y=1;y<n-1;++y){const float *a=&was[y*n],*m=&wet[y*n],*g=&pull[y*n];float* o=&T[y*n];
            for(int x=1;x<n-1;++x){const float mass=m[x-n-1]+m[x-n]+m[x-n+1]+m[x-1]+m[x]+m[x+1]+m[x+n-1]+m[x+n]+m[x+n+1],sum=a[x-n-1]*m[x-n-1]+a[x-n]*m[x-n]+a[x-n+1]*m[x-n+1]+a[x-1]*m[x-1]+a[x]*m[x]+a[x+1]*m[x+1]+a[x+n-1]*m[x+n-1]+a[x+n]*m[x+n]+a[x+n+1]*m[x+n+1];
                o[x]=a[x]+g[x]*(sum/std::max(mass,1.f)-a[x]);}}}
    }
    static std::shared_ptr<const Tile> get(const Key& k);
    IN_WATER explicit Tile(const Key& k)
#ifdef PART_WATER
    {
        constexpr int n=wide,many=n/side,first=rim/side;const double dx=cell[k.level];std::vector<float> h(n*n);bool land=false,sea=false;
        together(many*many,[&](int piece){const int v=piece/many,u=piece%many;
            const auto bed=beds().get({k.face,k.level,k.i*(core/side)+u-first,k.j*(core/side)+v-first});
            for(int y=0;y<side;++y)std::memcpy(h.data()+(v*side+y)*n+u*side,bed->depth+y*side,side*4);});
        for(float q:h){land|=q<=0.f;sea|=q>0.f;}
        shore=land&&sea;const float sure=float(rim*dx);
        (void)sure;if(!shore)return;
        // The two bands, and for a fine map the wide ones it reads at the end: up to four, side by side.
        std::vector<float> T[2];Key around[4];int more=0;
        if(!k.level){constexpr int ratio=4;const auto at=[](int c,int e){return int(std::floor(double(c*core+e-hem)/ratio/core));};
            const int i0=at(k.i,0),i1=at(k.i,extent-1),j0=at(k.j,0),j1=at(k.j,extent-1);
            for(int j=j0;j<=j1&&more<4;++j)for(int i=i0;i<=i1&&more<4;++i)around[more++]={k.face,1,i,j};}
        together(2+more,[&](int piece){if(piece<2)travel(h,piece,dx,T[piece]);else (void)get(around[piece-2]);});
        // Reach: how far out at sea the waves that arrive here can come from, through any opening, a bar or a strait too, and weaker with every second of the way behind it.
        // Behind closed shores nothing comes in: a pond only has itself.
        std::vector<float> far(T[0]);const auto& pace=slowness(0);
        for(int loop=0;loop<6;++loop){bool changed=false;for(int s=0;s<4;++s){const bool up=s&1,left=s&2;for(int y=0;y<n;++y)for(int x=0;x<n;++x){const int j=up?n-1-y:y,i=left?n-1-x:x,p=j*n+i;if(h[p]<=0.f)continue;
            float best=0;if(i&&h[p-1]>0.f)best=far[p-1];if(i<n-1&&h[p+1]>0.f)best=std::max(best,far[p+1]);if(j&&h[p-n]>0.f)best=std::max(best,far[p-n]);if(j<n-1&&h[p+n]>0.f)best=std::max(best,far[p+n]);
            best-=.5f*float(dx)*pace[std::clamp(int(h[p]*20.f),0,4095)];if(best>far[p]+.01f){far[p]=best;changed=true;}}}if(!changed)break;}
        for(int pass=0;pass<3;++pass){std::vector<float> was(far);for(int y=1;y<n-1;++y)for(int x=1;x<n-1;++x){const int p=y*n+x;if(h[p]<=0.f)continue;float sum=0,mass=0;for(int j=-1;j<=1;++j)for(int i=-1;i<=1;++i)if(h[p+j*n+i]>0.f){sum+=was[p+j*n+i];mass+=1.f;}far[p]=sum/mass;}}
        // A breaking wave loses height until it is .4 of the depth (Dally, Dean and Dalrymple 1985). So a reef takes the sea at its outer edge and
        // only low waves cross the flat behind it, while on a beach, where every step is shallower than the last, waves break all the way in.
        std::vector<float> left(n*n,4.f);{std::vector<int> order;order.reserve(n*n);for(int p=0;p<n*n;++p)if(h[p]>0.f)order.push_back(p);
            std::sort(order.begin(),order.end(),[&](int a,int b){return T[0][a]!=T[0][b]?T[0][a]>T[0][b]:a<b;});      // from the sea towards the shore
            for(int p:order){const int x=p%n,y=p/n;float sum=0,mass=0;const auto from=[&](int q){const float w=h[q]>0.f?std::max(0.f,T[0][q]-T[0][p]):0.f;sum+=w*left[q];mass+=w;};
                if(x)from(p-1);if(x<n-1)from(p+1);if(y)from(p-n);if(y<n-1)from(p+n);
                const float in=mass>0.f?sum/mass:4.f,rest=.4f*h[p];left[p]=in>rest?rest+(in-rest)*std::exp(-.06f*float(dx)/std::max(.1f,h[p])):in;}
            for(int p=0;p<n*n;++p)if(h[p]<=0.f)left[p]=0.f;}
        // Land next to the water takes the value of its wet neighbours, for the water that runs up the beach.
        for(auto* field:{&far,&left})for(int pass=0;pass<4;++pass){std::vector<float> was(*field);for(int y=1;y<n-1;++y)for(int x=1;x<n-1;++x){const int p=y*n+x;if(h[p]>0.f||was[p]>0.f)continue;float best=0;for(int j=-1;j<=1;++j)for(int i=-1;i<=1;++i)best=std::max(best,was[p+j*n+i]);(*field)[p]=best;}}
        for(auto& d:data)d.resize(extent*extent);
        for(int y=0;y<extent;++y)for(int x=0;x<extent;++x){const int p=(y+rim-hem)*n+x+rim-hem,q=y*extent+x;data[swell][q]=T[0][p];data[windsea][q]=T[1][p];data[reach][q]=far[p];data[deep][q]=h[p];data[limit][q]=left[p];}
        // Whether the open sea reaches in here is known to the wide map; written into the fine one, a pixel near the shore needs only this one.
        if(!k.level){constexpr int ratio=4;std::shared_ptr<const Tile> last;Key at{-1,0,0,0};
            for(int y=0;y<extent;++y)for(int x=0;x<extent;++x){
                const double u=double(k.i*core+x-hem)/ratio,v=double(k.j*core+y-hem)/ratio;const Key w{k.face,1,int(std::floor(u/core)),int(std::floor(v/core))};
                if(!(w==at)){last=get(w);at=w;}if(!last->shore)continue;
                const float a=float(u-w.i*core)+hem,b=float(v-w.j*core)+hem;const int i=int(a),j=int(b);const float s=a-i,t=b-j;const float* r=last->data[reach].data()+j*extent+i;
                const float wide_=(r[0]*(1.f-s)+r[1]*s)*(1.f-t)+(r[extent]*(1.f-s)+r[extent+1]*s)*t;float& own=data[reach][y*extent+x];
                float q=std::clamp((own-6.f)/7.f,0.f,1.f);q=q*q*(3.f-2.f*q);own+=q*std::max(0.f,wide_-own);}}
    }
#else
    ;
#endif
};
inline Store<Tile>& tiles(){static auto* s=new Store<Tile>(640);return *s;}
inline std::shared_ptr<const Tile> Tile::get(const Key& k){return tiles().get(k);}
// The tiles round every player are made ahead by a thread of their own, so that no drawing thread stands still for them. What they contain depends
// on the place only: if one is late the drawing thread waits for it and never draws with another map, so every player sees the same water.
struct Ahead {
    // One entry per fine tile a camera stood over, the newest first, with a mark for each tile round it that was given out. On a long trip only the
    // last few places count: what the camera has passed drops off the end, and a drawing thread that still needs such a tile makes it itself.
    // A place that a drawing thread has left for another one is not worked on until somebody stands there again: nobody needs what lies round it.
    struct Centre {Key key;uint64_t given=0;bool gone=false;};
    static constexpr int kept=8,rings=2,places=(2*rings+1)*(2*rings+1),all=levels*places;
    static_assert(all<64&&levels==2);
    std::mutex guard;std::condition_variable wake;std::deque<Centre> list;bool over=false;
    std::thread worker;
    inline static std::atomic<Ahead*> started{nullptr};
    static void shutdown(){
        if(auto* a=started.load()){
            {std::lock_guard<std::mutex> hold(a->guard);a->over=true;a->list.clear();}
            a->wake.notify_all();
            if(a->worker.joinable())a->worker.join();
        }
    }
    static Ahead& get(){
        static auto* a=[](){
            auto* q=new Ahead;
            q->worker=std::thread([q]{q->work();});
            started.store(q);
            std::atexit(&Ahead::shutdown);
            return q;
        }();
        return *a;
    }
    // The camera stands over this fine tile now, and before that over the other one.
    void ask(const Key& k,const Key& was){
        std::lock_guard<std::mutex> hold(guard);
        if(over)return;
        for(Centre& c:list)if(c.key==was)c.gone=true;
        if(!list.empty()&&list.front().key==k){if(list.front().gone){list.front().gone=false;wake.notify_all();}return;}
        Centre c;c.key=k;
        for(auto p=list.begin();p!=list.end();++p)if(p->key==k){c=*p;c.gone=false;list.erase(p);break;}
        list.push_front(c);if(int(list.size())>kept)list.pop_back();
        wake.notify_all();
    }
    // Ring by ring from the camera outwards, in each ring the wide map first: a fine tile reads it.
    static const std::array<std::array<int,3>,size_t(all)>& order(){
        static const auto table=[]{
            std::array<std::array<int,3>,size_t(all)> t{};size_t n=0;
            for(int ring=0;ring<=rings;++ring)for(int l=levels-1;l>=0;--l)for(int j=-ring;j<=ring;++j)for(int i=-ring;i<=ring;++i)
                if(std::max(std::abs(i),std::abs(j))==ring)t[n++]={l,i,j};
            return t;
        }();
        return table;
    }
    // The next tile to make, with the guard held. False: nothing left to do.
    bool next(Key& k){
        for(Centre& c:list)for(int n=0;n<all&&!c.gone;++n){
            if(c.given>>n&1)continue;
            c.given|=uint64_t(1)<<n;
            const auto& o=order()[size_t(n)];const int down=o[0]?2:0;      // four fine tiles to a wide one
            k={c.key.face,o[0],(c.key.i>>down)+o[1],(c.key.j>>down)+o[2]};
            return true;
        }
        return false;
    }
    void work(){
        pthread_setname_np(pthread_self(),"coast-ahead");      // so that a list of threads says who is at work
        for(;;){
            Key k;
            {
                std::unique_lock<std::mutex> hold(guard);
                wake.wait(hold,[&]{return over||next(k);});
                if(over)return;
            }
            tiles().get(k);
        }
    }
};
struct Look {F time[2],reach,deep,limit,trust;V slope[2];};
inline F fetch(const float* p,I at){
#ifdef __AVX512F__
    return _mm512_i32gather_ps(at,p,4);
#else
    return _mm512_i32gather_ps(p,at,4);
#endif
}
// The map is loaded where the pixel looks, however far from the player that is; which one depends on the size of a pixel on the water alone.
struct Field {
    double eye[3]{};bool ready=false;
    static inline double axis(V v,int k,int lane){return double((k==0?v.x:k==1?v.y:v.z).v[lane]);}
    // One level for all lanes that want it. Quadratic B-spline: value and slope run on without a step from cell to cell.
    bool level(int l,V p,F want,F* sum,V* slope,F& has)const{
        constexpr int lanes=sizeof(F)/4;alignas(64) float todo[lanes];std::memcpy(todo,&want.v,sizeof(F));for(int c=0;c<channels;++c)sum[c]=0;slope[0]=slope[1]=V(0);has=0;bool any_=false;
        struct Near {Key key{-1,0,0,0};std::shared_ptr<const Tile> tile;};static thread_local Near close[8];static thread_local unsigned turn=0;
        const double span=core*cell[l];const float inv=float(1./cell[l]);
        for(int lane=0;lane<lanes;++lane){if(!(todo[lane]>0.f))continue;
            const double at[3]={eye[0]+axis(p,0,lane),eye[1]+axis(p,1,lane),eye[2]+axis(p,2,lane)};
            int a=std::fabs(at[1])>std::fabs(at[0])?1:0;if(std::fabs(at[2])>std::fabs(at[a]))a=2;const int b=(a+1)%3,c=(a+2)%3;
            const Key k{a*2+(at[a]<0.),l,int(std::floor(at[b]/span)),int(std::floor(at[c]/span))};
            const Tile* tile=nullptr;for(auto& q:close)if(q.key==k){tile=q.tile.get();break;}
            if(!tile){auto& q=close[turn++&7];q.tile=tiles().get(k);q.key=k;tile=q.tile.get();}
            const F pa=a==0?p.x:a==1?p.y:p.z,pb=b==0?p.x:b==1?p.y:p.z,pc=c==0?p.x:c==1?p.y:p.z;
            F u=(pb+float(eye[b]-k.i*span))*inv,v=(pc+float(eye[c]-k.j*span))*inv;
            const F side=(pa+float(eye[a]))*(at[a]<0.?-1.f:1.f),other=hi(absF(pb+float(eye[b])),absF(pc+float(eye[c])));
            F in=sel((u>0.f)&(u<float(core))&(v>0.f)&(v<float(core))&(side>other)&(want>0.f),F(1),F(0));in.v[lane]=1.f;
            for(int q=lane;q<lanes;++q)if(in.v[q]>0.f&&todo[q]>0.f)todo[q]=0.f;else in.v[q]=0.f;
            if(!tile->shore)continue;
            any_=true;has=has+in;u=lo(float(core),hi(0.f,u))+float(hem);v=lo(float(core),hi(0.f,v))+float(hem);
            const F i=floorF(u+.5f),j=floorF(v+.5f),x=u-i,y=v-j;
            const F wx[3]={sq(.5f-x)*.5f,.75f-x*x,sq(.5f+x)*.5f},wy[3]={sq(.5f-y)*.5f,.75f-y*y,sq(.5f+y)*.5f},gx[3]={x-.5f,-2.f*x,x+.5f},gy[3]={y-.5f,-2.f*y,y+.5f};
            const I start=toI((i-1.f)+float(extent)*(j-1.f));
            // Near the eye all pixels of a packet lie in one cell: one number for all of them instead of a gather. The same values either way.
            const bool one=!any((in>0.f)&((absF(i-F(i.v[lane]))+absF(j-F(j.v[lane])))>.5f));const int first=(int(i.v[lane])-1)+extent*(int(j.v[lane])-1);
            for(int ch=0;ch<channels;++ch){F s=0,du=0,dv=0;for(int r=0;r<3;++r){F e0=0,e1=0;for(int q=0;q<3;++q){const float* at_=tile->data[ch].data()+r*extent+q;const F e=one?F(at_[first]):fetch(at_,start);e0=e0+wx[q]*e;if(ch<2)e1=e1+gx[q]*e;}s=s+e0*wy[r];if(ch<2){du=du+e1*wy[r];dv=dv+e0*gy[r];}}
                sum[ch]=sum[ch]+in*s;if(ch<2){du=du*in*inv;dv=dv*in*inv;slope[ch]=slope[ch]+(a==0?V(0,du,dv):a==1?V(dv,0,du):V(du,dv,0));}}
        }
        return any_;
    }
    inline bool look(V p,V n,F pixel,Look& out)const{
        // Waves of this kind are 20 to 190 m long: a pixel wider than 60 m sees none of them, only what they are on average.
        const F broad=smooth(60.f,34.f,pixel),fine=smooth(20.f,9.f,pixel);out.trust=0;if(!any(broad>0.f))return false;
        // The fine map cannot see further than its rim: long ways to the shore are for the wide one, and only pixels that need it ask it.
        F s[channels],q[channels],hs=0,hq=0;V gs[2],gq[2];for(int c=0;c<channels;++c)s[c]=q[c]=0;for(int c=0;c<2;++c)gs[c]=gq[c]=V(0);
        const bool close=any(fine>0.f)&&level(0,p,fine,q,gq,hq);F w=0;if(close)w=sel(hq>0.f,fine*smooth(31.f,17.f,q[swell]),F(0));
        const F want=mask(broad,w<1.f);const bool wide=any(want>0.f)&&level(1,p,want,s,gs,hs);if(!wide&&!close)return false;
        const auto alone=(hs<.5f)&(hq>0.f);w=sel(alone,fine,w);out.trust=sel(hs>0.f,broad,w);
        for(int c=0;c<2;++c){const V g=close?gs[c]+(gq[c]-gs[c])*w:gs[c];out.slope[c]=g-n*dot(n,g);out.time[c]=close?mix(s[c],q[c],w):s[c];}
        out.reach=close?mix(s[reach],q[reach],w):s[reach];out.deep=close?mix(s[deep],q[deep],w):s[deep];out.limit=close?mix(s[limit],q[limit],w):s[limit];
        return any(out.trust>0.f);
    }
};
inline const Field* field(const Frame& f){
    if(!on()||f.id!=0)return nullptr;
    struct Last {double at[3]{};Key key{-1,0,0,0};Field field;};static thread_local Last last;Field& q=last.field;
    const double at[3]={f.crust.xyz[0],f.crust.xyz[1],f.crust.xyz[2]};
    if(!q.ready||at[0]!=last.at[0]||at[1]!=last.at[1]||at[2]!=last.at[2]){
        for(int k=0;k<3;++k)last.at[k]=q.eye[k]=at[k];q.ready=true;
        int a=std::fabs(at[1])>std::fabs(at[0])?1:0;if(std::fabs(at[2])>std::fabs(at[a]))a=2;const double u=at[(a+1)%3],v=at[(a+2)%3];
        const double span=core*cell[0];const Key k{a*2+(at[a]<0.),0,int(std::floor(u/span)),int(std::floor(v/span))};
        if(!(k==last.key)){Ahead::get().ask(k,last.key);last.key=k;}
    }
    return &q;
}
} // namespace peri::geo::coastal
