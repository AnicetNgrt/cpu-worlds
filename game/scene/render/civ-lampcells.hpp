#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <vector>
#include "core.h"
// Lamps of a city by cells of 16 m, each filled when a picture first asks for it. For cities of any size: nobody ever lists all lamps.
// What a cell holds depends on its place alone, never on the eye, on earlier pictures or on who else is playing: throwing it out and filling it again gives the same bits.
// The store belongs to its place and goes with it. A picture holds the cells it has used until it is finished. One limit in MB for all places together, longest unused first.
namespace peri::civ {
// What a cell gets, in two calls: choose(), then remainder(). Both see only the lamps and the cell's place: never the eye, the hour, the thread or the order of filling.
template<class Lamp> struct LampRules {
    static constexpr double cell=16;static constexpr int most=24;
    using Near=std::vector<Lamp>;                                              // EVERY lamp of this list with power whose reach touches the cell, in the list's own rising order. The lamps themselves: a large city has no list to point into
    using Ask=std::function<float(const double from[3],const double to[3])>;   // 1: nothing fixed stands between. Empty where the place cannot say. A lamp's own body hides it: stop short of it by its size
    struct Soft {Vec at{0,0,0},power{0,0,0};float size=0,rank=1;};             // one light for all that were dropped; no power: none. rank as in Lamp: above 1.5 it dims with the hour (dusk::gain)
    using Softs=std::array<Soft,2>;                                            // [0]: lamps of rank up to 1.5, [1]: those that dim with the hour
    using Choose=void(*)(const int c[3],const Near& near,const Ask& open,std::vector<int>& out,std::vector<int>& dropped);      // places in near: out at most "most", strongest first; the others that give anything into dropped
    using Remainder=Softs(*)(const int c[3],const Near& near,const std::vector<int>& dropped,const Ask& open);
    Choose choose=today;Remainder remainder=nullptr;bool quarters=false;       // quarters: the plain average by four quarters, until remainder() takes over
    struct Best {float w;int n;};
    // The strongest first; one gives way only to "most" stronger ones that burn at least as long (rank from 8 on: goes out in the night, civ-dusk.hpp).
    static void divide(const Near& near,const std::vector<Best>& best,float least,std::vector<int>& out,std::vector<int>& dropped){
        std::vector<float> until;for(const Best& b:best){const float r=near[size_t(b.n)].rank,mine=r<8?1e9f:8*std::floor(r/8)+8*(r-std::floor(r));int longer=0;if(best.size()>size_t(most))for(float u:until)longer+=u>=mine;if(longer<most&&b.w>=least&&out.size()<255){out.push_back(b.n);until.push_back(mine);}else dropped.push_back(b.n);}}
    static void order(std::vector<Best>& b){std::sort(b.begin(),b.end(),[](const Best& x,const Best& y){return x.w!=y.w?x.w>y.w:x.n<y.n;});}
    static double strong(const Lamp& l){return std::max({l.power.x,l.power.y,l.power.z});}
    static double smooth(double a,double b,double x){const double u=std::clamp((x-a)/(b-a),0.,1.);return u*u*(3-2*u);}
    // Its light at a point, with beam and fading as in LampLight::gather, without the surface's own direction.
    static double gives(const Lamp& l,const double* at,double soft){const double t[3]={l.at.x-at[0],l.at.y-at[1],l.at.z-at[2]},rr=t[0]*t[0]+t[1]*t[1]+t[2]*t[2],r=std::sqrt(std::max(1e-6,rr)),co=-(t[0]*l.aim.x+t[1]*l.aim.y+t[2]*l.aim.z)/r;return (l.edge<=-1?1.:smooth(l.edge,l.full,co))*smooth(l.reach,l.reach*(2./3),r)/(rr+double(l.size)*l.size+soft);}
    // Weight and order exactly as in LampTown::lists().
    static void today(const int c[3],const Near& near,const Ask&,std::vector<int>& out,std::vector<int>& dropped){
        std::vector<Best> best;const float size=float(cell);const auto off=[&](int e,float v){const float a=e*size;return std::max(0.f,std::max(a-v,v-a-size));};
        for(size_t n=0;n<near.size();++n){const Lamp& l=near[n];const float p=std::max({l.power.x,l.power.y,l.power.z}),dx=off(c[0],l.at.x),dy=off(c[1],l.at.y),dz=off(c[2],l.at.z);best.push_back({p/(dx*dx+dy*dy+dz*dz+16),int(n)});}
        order(best);divide(near,best,-1.f,out,dropped);
    }
    // Its largest share of all light at any of 27 points of the cell, or where the cell comes closest to it. Under one hundredth everywhere: no lamp of its own.
    static void byShare(const int c[3],const Near& near,const Ask&,std::vector<int>& out,std::vector<int>& dropped){
        const double lo[3]={c[0]*cell,c[1]*cell,c[2]*cell};double point[27][3],all[27]{};for(int e=0;e<27;++e){point[e][0]=lo[0]+cell*(e%3)/2;point[e][1]=lo[1]+cell*(e/3%3)/2;point[e][2]=lo[2]+cell*(e/9)/2;}
        std::vector<std::array<float,27>> give(near.size());for(size_t n=0;n<near.size();++n)for(int e=0;e<27;++e){const double g=strong(near[n])*gives(near[n],point[e],1);give[n][size_t(e)]=float(g);all[e]+=g;}
        std::vector<Best> best;for(size_t n=0;n<near.size();++n){const Lamp& l=near[n];double top=0;for(int e=0;e<27;++e)if(all[e]>0)top=std::max(top,give[n][size_t(e)]/all[e]);
            const double close[3]={std::clamp(double(l.at.x),lo[0],lo[0]+cell),std::clamp(double(l.at.y),lo[1],lo[1]+cell),std::clamp(double(l.at.z),lo[2],lo[2]+cell)};int e=0;for(int a=0,m=1;a<3;++a,m*=3)e+=m*int(std::lround((close[a]-lo[a])/cell*2));const double g=strong(l)*gives(l,close,1);if(g>0)top=std::max(top,g/(all[e]-give[n][size_t(e)]+g));if(top>0)best.push_back({float(top),int(n)});}      // nothing at all: its beam points elsewhere
        order(best);divide(near,best,.01f,out,dropped);
    }
};
template<class Lamp> class LampCells:public std::enable_shared_from_this<LampCells<Lamp>> {
public:
    static constexpr double cell=16;static constexpr int most=24,shards=64;
    // All lamps whose light can reach into the box, always in the same order. Called from several threads at once.
    using Who=std::shared_ptr<const void>;      // what the picture that asks draws from (its view); whoever searches holds it, so the city cannot go meanwhile
    using Find=std::function<void(const void* who,const double lo[3],const double hi[3],std::vector<Lamp>& out)>;
    // 1 where nothing that never moves stands between the two points, else 0. Only for the averaged light.
    using Open=std::function<float(const void* who,const double from[3],const double to[3])>;
    using Rules=LampRules<Lamp>;
    struct Cell {std::vector<Lamp> lamp,rest;typename Rules::Softs soft{};size_t bytes()const{return sizeof(Cell)+96+(lamp.capacity()+rest.capacity())*sizeof(Lamp);}};      // lamp: the strongest, strongest first; rest: up to four in place of all others
    using Held=std::shared_ptr<const Cell>;
    static int64_t keyOf(int i,int j,int k){return (int64_t(i+(1<<20))<<42)|(int64_t(j+(1<<20))<<21)|int64_t(k+(1<<20));}
    static void placeOf(int64_t n,int& i,int& j,int& k){i=int(n>>42&0x1fffff)-(1<<20);j=int(n>>21&0x1fffff)-(1<<20);k=int(n&0x1fffff)-(1<<20);}
    LampCells(Find f,Open o,Rules r):find(std::move(f)),open(std::move(o)),rules(r){}
    ~LampCells(){size_t b=0;for(Shard& s:shard)for(const auto& e:s.cell)if(e.second.cell)b+=e.second.cell->bytes();all().bytes-=b;}
    LampCells(const LampCells&)=delete;LampCells& operator=(const LampCells&)=delete;

    Held get(int i,int j,int k,const void* who=nullptr){
        const int64_t name=keyOf(i,j,k);Shard& s=shard[size_t(uint64_t(name)*0x9e3779b97f4a7c15ull>>58)];
        {std::unique_lock<std::mutex> hold(s.lock);
            for(;;){const auto e=s.cell.find(name);if(e==s.cell.end())break;if(e->second.cell){e->second.used=all().now.load(std::memory_order_relaxed);return e->second.cell;}++waits;s.ready.wait(hold);}      // someone is filling it
            s.cell.emplace(name,Entry{});}
        Held made;
        try{made=fill(i,j,k,who);}catch(...){{std::lock_guard<std::mutex> hold(s.lock);s.cell.erase(name);}s.ready.notify_all();throw;}      // the next one who waits tries it himself
        all().bytes+=made->bytes();
        {std::lock_guard<std::mutex> hold(s.lock);Entry& e=s.cell[name];e.cell=made;e.used=all().now.load(std::memory_order_relaxed);}
        s.ready.notify_all();if(all().bytes>std::max(all().limit.load(),all().next.load()))sweep();return made;
    }
    // The cells of one picture. Its own small table: after the first look no lock and no counting.
    class Picture {
    public:
        explicit Picture(std::shared_ptr<LampCells> s,Who w=nullptr):store(std::move(s)),who(std::move(w)),slot(new Slot[size_t(1)<<bits]){++all().now;}
        ~Picture(){size_t w=all().widest;while(mine.size()>w&&!all().widest.compare_exchange_weak(w,mine.size())){}
            if(!all().end.load()&&ahead()&&mine.size()<=near_&&all().bytes<all().limit/10*8){std::vector<int64_t> want;for(const auto& q:mine)want.push_back(q.first);all().ask(store,who,std::move(want));}
            slot.reset();mine.clear();if(all().bytes>all().limit)sweep();}      // now its cells may go
        const Cell& near(int i,int j,int k){
            const int64_t name=keyOf(i,j,k);size_t at=size_t(uint64_t(name)*0x9e3779b97f4a7c15ull>>(64-bits));
            for(int t=0;t<64;++t,at=(at+1)&((size_t(1)<<bits)-1)){const int64_t n=slot[at].name.load(std::memory_order_acquire);if(n==name)return *slot[at].cell;if(n==none)break;}
            Held c=store->get(i,j,k,who.get());std::lock_guard<std::mutex> hold(lock);const auto e=mine.emplace(name,c);if(!e.second)return *e.first->second;
            for(int t=0;t<64;++t,at=(at+1)&((size_t(1)<<bits)-1))if(slot[at].name.load(std::memory_order_relaxed)==none){slot[at].cell=c.get();slot[at].name.store(name,std::memory_order_release);break;}      // full: the map below the lock answers
            return *c;
        }
        size_t cells()const{return mine.size();}
    private:
        static constexpr int bits=17;static constexpr size_t near_=20000;      // a picture with more cells than that looks from far away: no neighbours for it
        static constexpr int64_t none=-1;struct Slot {std::atomic<int64_t> name{none};const Cell* cell=nullptr;};
        std::shared_ptr<LampCells> store;Who who;std::unique_ptr<Slot[]> slot;std::mutex lock;std::unordered_map<int64_t,Held> mine;
    };
    std::atomic<long long> kept{0},filled{0},spent{0},worst{0},waits{0},thrown{0},reached{0};      // for the log: cells, nanoseconds, the longest, how often someone waited, thrown out, lamps looked at
    static size_t bytes(){return all().bytes;}static void limit(size_t b){all().limit=b;}
    void tell(const char* what)const{std::fprintf(stderr,"LAMPCELLS %s: %lld cells filled, %.1f us each, longest %.2f ms, %.1f lamps looked at and %.1f kept each, %lld waits, %lld thrown out, all places %.1f MB, cleared out %lld times, most cells in one picture %zu\n",what,filled.load(),spent.load()/1e3/std::max(1ll,filled.load()),worst.load()/1e6,double(reached)/std::max(1ll,filled.load()),double(kept)/std::max(1ll,filled.load()),waits.load(),thrown.load(),all().bytes.load()/1048576.,all().swept.load(),all().widest.load());}
private:
    struct Entry {Held cell;uint64_t used=0;};
    struct Shard {std::mutex lock;std::condition_variable ready;std::unordered_map<int64_t,Entry> cell;};
    Shard shard[shards];Find find;Open open;Rules rules;
    static bool ahead(){static const bool yes=[]{const char* q="1";return !q||std::atoi(q)!=0;}();return yes;}
    // Shared by all places: only numbers and weak references, so it keeps no place alive.
    struct All {
        std::atomic<size_t> bytes{0},limit{[]{const char* q=std::getenv("PERI_CIV_LAMPMB");return size_t((q?std::max(0.,std::atof(q)):256.)*1048576);}()};std::atomic<uint64_t> now{1};
        std::atomic<size_t> next{0};                                           // no clearing out before this many bytes: what pictures hold cannot go, so asking again for every new cell would only cost time
        std::atomic<long long> swept{0};std::atomic<size_t> widest{0};std::mutex lock,sweeping;std::vector<std::weak_ptr<LampCells>> store;
        // The neighbours of what pictures have used, filled by one thread beside them.
        std::condition_variable work;struct Job {std::weak_ptr<LampCells> store;Who who;std::vector<int64_t> want;};std::deque<Job> todo;std::atomic<bool> end{false};std::thread hand;
        void ask(const std::shared_ptr<LampCells>& s,Who w,std::vector<int64_t> want){std::deque<Job> late;{std::lock_guard<std::mutex> hold(lock);if(end)return;while(todo.size()>=2){late.push_back(std::move(todo.front()));todo.pop_front();}/* at most two views wait here: a view is large */todo.push_back({s,std::move(w),std::move(want)});if(!hand.joinable()){hand=std::thread([this]{run();});std::atexit([]{all().stop();});}}work.notify_one();}
        void run(){
            for(;;){
                Job job;{std::unique_lock<std::mutex> hold(lock);work.wait(hold,[&]{return end||!todo.empty();});if(end)return;job=std::move(todo.front());todo.pop_front();}
                for(const int64_t n:job.want){int i,j,k;placeOf(n,i,j,k);for(int a=0;a<6;++a){if(end||bytes>limit/10*8)break;const auto s=job.store.lock();if(!s)break;const int c[3]={i+(a==0)-(a==1),j+(a==2)-(a==3),k+(a==4)-(a==5)};if(!s->has(c[0],c[1],c[2]))try{s->get(c[0],c[1],c[2],job.who.get());}catch(...){}}}      // a place that has gone is not held: lock() for one cell at a time
            }
        }
        void stop(){
            {std::lock_guard<std::mutex> hold(lock);end=true;}
            work.notify_all();
            if(hand.joinable())hand.join();
            // Last release of a queued view can itself release pictures.
            // Neither join nor destroy their references under the queue lock.
            todo.clear();
        }
    };
    // Never destroyed: pictures that live until the program closes let go of their cells after everything made later has gone.
    inline static std::atomic<All*> started{nullptr};
    static All& all(){
        static All* a=[](){auto* q=new All;started.store(q);return q;}();
        return *a;
    }
    bool has(int i,int j,int k){const int64_t name=keyOf(i,j,k);Shard& s=shard[size_t(uint64_t(name)*0x9e3779b97f4a7c15ull>>58)];std::lock_guard<std::mutex> hold(s.lock);return s.cell.count(name)!=0;}
public:
    static void shutdown(){if(auto* q=started.load())q->stop();}
    static std::shared_ptr<LampCells> make(Find f,Open o,Rules r){auto s=std::make_shared<LampCells>(std::move(f),std::move(o),r);All& a=all();std::lock_guard<std::mutex> hold(a.lock);a.store.erase(std::remove_if(a.store.begin(),a.store.end(),[](const auto& w){return w.expired();}),a.store.end());a.store.push_back(s);return s;}
private:
    // Down to nine tenths of the limit. Cells a picture holds stay: they are in use, and their memory would not come back.
    static void sweep(){
        All& a=all();std::unique_lock<std::mutex> only(a.sweeping,std::try_to_lock);if(!only)return;std::vector<std::shared_ptr<LampCells>> live;{std::lock_guard<std::mutex> hold(a.lock);for(const auto& w:a.store)if(auto s=w.lock())live.push_back(std::move(s));}
        struct Old {uint64_t used;int64_t name;LampCells* s;int shard;size_t bytes;};std::vector<Old> old;
        for(const auto& s:live)for(int n=0;n<shards;++n){Shard& q=s->shard[n];std::lock_guard<std::mutex> hold(q.lock);for(const auto& e:q.cell)if(e.second.cell&&e.second.cell.use_count()==1)old.push_back({e.second.used,e.first,s.get(),n,e.second.cell->bytes()});}
        std::sort(old.begin(),old.end(),[](const Old& x,const Old& y){return x.used!=y.used?x.used<y.used:x.name<y.name;});const size_t aim=a.limit/10*9;
        for(const Old& o:old){if(a.bytes<=aim)break;Shard& q=o.s->shard[o.shard];std::lock_guard<std::mutex> hold(q.lock);const auto e=q.cell.find(o.name);if(e==q.cell.end()||!e->second.cell||e->second.cell.use_count()!=1)continue;a.bytes-=e->second.cell->bytes();q.cell.erase(e);++o.s->thrown;}a.next=a.bytes>a.limit?a.bytes+std::max(a.limit/10,size_t(4)<<20):0;++a.swept;      // copies are only made under this lock: 1 means nobody else has it
    }
    Held fill(int i,int j,int k,const void* who){
        const auto began=std::chrono::steady_clock::now();const double lo[3]={i*cell,j*cell,k*cell},hi[3]={lo[0]+cell,lo[1]+cell,lo[2]+cell};std::vector<Lamp> near;find(who,lo,hi,near);const size_t looked=near.size();const int at_[3]={i,j,k};
        {const float size=float(cell);const auto off=[&](int e,float v){const float a=e*size;return std::max(0.f,std::max(a-v,v-a-size));};near.erase(std::remove_if(near.begin(),near.end(),[&](const Lamp& l){const float dx=off(i,l.at.x),dy=off(j,l.at.y),dz=off(k,l.at.z);return !(std::max({l.power.x,l.power.y,l.power.z})>0&&dx*dx+dy*dy+dz*dz<l.reach*l.reach);}),near.end());}
        typename Rules::Ask ask;if(open)ask=[&](const double a[3],const double b[3]){return open(who,a,b);};std::vector<int> out,dropped;rules.choose(at_,near,ask,out,dropped);
        auto c=std::make_shared<Cell>();c->lamp.reserve(out.size());for(int n:out)c->lamp.push_back(near[size_t(n)]);
        if(rules.remainder&&!dropped.empty())c->soft=rules.remainder(at_,near,dropped,ask);
        const auto gives=&Rules::gives;
        if(rules.quarters&&!dropped.empty()){
            // The others: one lamp for each quarter round the cell, where their light comes from on average; in the middle of the cell it gives what they give together. Seen from four points of the cell; those too weak for rays of their own count like the mean of their quarter.
            struct Sum {double w=0,at[3]{},power[3]{},spread=0,free=0,asked=0,rank=0,step=0;};Sum q[8];const double mid[3]={lo[0]+cell/2,lo[1]+cell/2,lo[2]+cell/2};size_t rays=0;
            const auto part=[&](const Lamp& l){return (l.at.x>mid[0]?1:0)|(l.at.z>mid[2]?2:0)|(l.rank>=8?4:0);};std::vector<double> share(dropped.size());
            for(size_t n=0;n<dropped.size();++n){const Lamp& l=near[size_t(dropped[n])];Sum& s=q[part(l)];const double g=gives(l,mid,16),w=share[n]=g*std::max({l.power.x,l.power.y,l.power.z});if(!(w>0))continue;s.w+=w;s.at[0]+=w*l.at.x;s.at[1]+=w*l.at.y;s.at[2]+=w*l.at.z;s.power[0]+=g*l.power.x;s.power[1]+=g*l.power.y;s.power[2]+=g*l.power.z;{const double n_=l.rank>=8?std::floor(l.rank/8.):0;s.rank+=w*(l.rank-8*n_);s.step+=w*n_;}
                if(ask&&rays<64){double seen=0;for(int e=0;e<4;++e){const double from[3]={mid[0]+(e&1?4.:-4.),mid[1]+((e==0||e==3)?4.:-4.),mid[2]+(e&2?4.:-4.)},way[3]={l.at.x-from[0],l.at.y-from[1],l.at.z-from[2]},long_=std::sqrt(way[0]*way[0]+way[1]*way[1]+way[2]*way[2]),part_=std::max(0.,1-(l.size+.05)/std::max(1e-6,long_)),to[3]={from[0]+way[0]*part_,from[1]+way[1]*part_,from[2]+way[2]*part_};seen+=ask(from,to)/4;}++rays;s.free+=w*seen;s.asked+=w;}}
            for(size_t n=0;n<dropped.size();++n)if(share[n]>0){const Lamp& l=near[size_t(dropped[n])];Sum& s=q[part(l)];const double d[3]={l.at.x-s.at[0]/s.w,l.at.y-s.at[1]/s.w,l.at.z-s.at[2]/s.w};s.spread+=share[n]*(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]);}
            for(const Sum& s:q)if(s.w>0){const double free=s.asked>0?s.free/s.asked:ask?0:1,a[3]={s.at[0]/s.w,s.at[1]/s.w,s.at[2]/s.w},size2=s.spread/s.w+16,rr=(a[0]-mid[0])*(a[0]-mid[0])+(a[1]-mid[1])*(a[1]-mid[1])+(a[2]-mid[2])*(a[2]-mid[2]),k_=free*(rr+size2);if(!(k_>0))continue;
                Lamp l;l.at={float(a[0]),float(a[1]),float(a[2])};l.power={float(s.power[0]*k_),float(s.power[1]*k_),float(s.power[2]*k_)};if(!(std::max({l.power.x,l.power.y,l.power.z})>0))continue;l.size=float(std::sqrt(size2));l.edge=-1;l.full=-.99f;l.reach=1000;l.rank=float(s.rank/s.w+8*std::floor(s.step/s.w+.5));c->rest.push_back(l);}
        }
        c->lamp.shrink_to_fit();c->rest.shrink_to_fit();const long long t=(std::chrono::steady_clock::now()-began).count();++filled;kept+=(long long)c->lamp.size();spent+=t;reached+=(long long)looked;long long w=worst;while(t>w&&!worst.compare_exchange_weak(w,t)){}return c;
    }
};
}
