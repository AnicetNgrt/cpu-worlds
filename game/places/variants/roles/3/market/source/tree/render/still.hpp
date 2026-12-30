#pragma once
// still.hpp   A camera that stands still: what a pixel's answer needs and no clock changes is kept from picture to picture. Knows nothing of the town or its tree walk, so it can be moved to another place.
// Kept: the material at the eye's hit, the eye's ray (what it hits, and the glass before it), the ray to a pixel's middle for the light from around, the sky rays from there with the walls they meet. Always; there is no switch.
// Proofs (put-still.py --proof writes the line CIV_STILL_PROOF, a release does not have it): PERI_CIV_STILL_CHECK=1 works everything out as well, compares and tells differences by kind; 2 reads what is kept and works it out all the same (what does asking cost?); PERI_CIV_STILL_TELL=1 tells memory and refusals at every picture.
// PERI_CIV_STILL_MB     upper limit of all stores of this town, 32 unless set (every town of a program has its own store). Full: the rest is worked out as before. The eye's rays save least per byte and are written a picture later than the rest: they take the room that is left.
// PERI_CIV_STILL_IDLE   seconds after which a store nobody has asked for is given back, 1.5 unless set (slow proofs set more).
// PERI_CIV_STILL_WAIT   how many pictures with exactly the same pose pass before the first is written down, 2 unless set.
// When: a store belongs to one camera pose. It exists only after that wait (another picture is another moment): walking, turning and a halt of one picture never pay for writing.
// Validity does not hang on the pose alone: a record carries the question it answers (64 bits mixed from everything the answer depends on). A form that steps in front, another area, another player: another question or no question, never a wrong record.
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <type_traits>
#include <unordered_map>
#include <vector>
namespace civ { namespace still {
#ifdef CIV_STILL_PROOF
inline bool check(){static const bool on=[]{const char* q=std::getenv("PERI_CIV_STILL_CHECK");return q&&*q=='1';}();return on;}
#else
inline constexpr bool check(){return false;}
#endif
#ifdef CIV_STILL_PROOF
inline bool idly(){static const bool on=[]{const char* q=std::getenv("PERI_CIV_STILL_CHECK");return q&&*q=='2';}();return on;}
#else
inline constexpr bool idly(){return false;}
#endif
template<class T> void read(const T& a){asm volatile(""::"r"(&a):"memory");std::uint64_t s=0,u;for(size_t i=0;i+8<=sizeof(T);i+=8){std::memcpy(&u,reinterpret_cast<const char*>(&a)+i,8);s+=u;}asm volatile(""::"r"(s));}
inline size_t limit(){static const size_t n=[]{const char* q=std::getenv("PERI_CIV_STILL_MB");const long v=q?std::atol(q):32;return size_t(v<8?8:v)<<20;}();return n;}
inline int waits(){static const int n=[]{const char* q=std::getenv("PERI_CIV_STILL_WAIT");const int v=q?std::atoi(q):2;return v<1?1:v;}();return n;}
inline double idle(){static const double n=[]{const char* q=std::getenv("PERI_CIV_STILL_IDLE");return q?std::atof(q):1.5;}();return n;}
#ifdef CIV_STILL_PROOF
inline bool tells(){static const bool on=[]{const char* q=std::getenv("PERI_CIV_STILL_TELL");return q&&*q=='1';}();return on;}
#else
inline constexpr bool tells(){return false;}
#endif
// The sum of all sources this program was built from, written in by put-still.py and told at the start: a run stops if it is not the one it asked for.
__attribute__((used)) inline const char* const sum="f6c0bc190c-nocount";
inline const bool sumTold=[]{if(tells())std::fprintf(stderr,"PERI_CIV_STILL_SUM %s\n",sum);return true;}();
inline std::atomic<long long>& refused(){static std::atomic<long long> n{0};return n;}      // how often there was no room, since the start
inline std::atomic<size_t>& used(){static std::atomic<size_t> n{0};return n;}
// Counted only with the check on: read, written, no room, another question, differences.
struct Tally {std::atomic<long long> read{0},written{0},full{0},other{0},wrong{0};const char* what;static std::vector<Tally*>& all(){static std::vector<Tally*> a;return a;}explicit Tally(const char* w):what(w){all().push_back(this);}
    // Told at every new picture of a camera that stands: a worker is ended from outside, so nothing can wait for its end. Sums since the start.
    static void tell(){for(Tally* t:all())if(t->read||t->written||t->other||t->full)std::fprintf(stderr,"PERI_CIV_STILL %s: %lld kept answers compared, %lld DIFFERENT, %lld written, %lld found no room, %lld times another question; memory now %.1f MB\n",t->what,t->read.load(),t->wrong.load(),t->written.load(),t->full.load(),t->other.load(),double(used().load())/1048576);}};
struct Mix {std::uint64_t k=0x9e3779b97f4a7c15ull;Mix& operator()(std::uint64_t u){k=(k^u)*0xd6e8feb86659fd93ull;k^=k>>32;return *this;}Mix& operator()(double x){std::uint64_t u;std::memcpy(&u,&x,8);return (*this)(u);}Mix& operator()(const void* p){return (*this)(std::uint64_t(reinterpret_cast<std::uintptr_t>(p)));}};
// The material at the eye's hit: the finished look, and what rays have found out about the place of the wall.
struct Material {std::uint64_t ask;double colour[3],normal[3],rough,metal,under,ground,gap,corner,seen,atFoot,seenSoil;float asked;unsigned char out,quay;};      // out: 0, 1 = .10, 2 = .45
// What a ray to a pixel's middle hits. t < 0: nothing.
struct Middle {double t,n[3];};
// One wall a sky ray meets, and all walls of one pixel's sky rays: at, ray after ray, n[q] of them for ray q. Fewer than the most: the last way was open.
struct Wall {double t,n[3],colour[3];};
struct Walls {std::uint64_t ask;const Wall* at;unsigned char n[8];};
// How one sky ray is followed: along walls that are known (at), or writing down what it meets (put). lost: something that moves stood in the way, or a cloth.
struct Follow {const Wall* at=nullptr;int count=0;Wall* put=nullptr;int made=0;bool lost=false;};
// One record a pixel, in small pages that are made when the first of their pixels is written.
struct Any {virtual ~Any()=default;};
template<class T> struct Sheet:Any {
    static constexpr int cw=16,ch=8;struct Page {std::atomic<unsigned char> state[cw*ch];T value[cw*ch];Page(){for(auto& x:state)x.store(0,std::memory_order_relaxed);}};      // 0 empty, 1 being written, 2 there for good
    int w,h,across;size_t count,own;std::unique_ptr<std::atomic<Page*>[]> slot;bool there;
    Sheet(int w_,int h_):w(w_),h(h_),across((w_+cw-1)/cw),count(size_t(across)*size_t((h_+ch-1)/ch)),own(count*sizeof(slot[0])){there=take(own);if(!there)return;slot.reset(new std::atomic<Page*>[count]);for(size_t i=0;i<count;++i)slot[i].store(nullptr,std::memory_order_relaxed);}
    ~Sheet()override{if(!there)return;for(size_t i=0;i<count;++i)if(Page* p=slot[i].load(std::memory_order_relaxed)){delete p;used().fetch_sub(sizeof(Page));}used().fetch_sub(own);}
    Sheet(const Sheet&)=delete;Sheet& operator=(const Sheet&)=delete;
    static bool take(size_t n){size_t was=used().load(std::memory_order_relaxed);do if(was+n>limit()){return false;}while(!used().compare_exchange_weak(was,was+n));return true;}
    bool in(int x,int y)const{return there&&x>=0&&y>=0&&x<w&&y<h;}static int at(int x,int y){return (y%ch)*cw+x%cw;}
    const T* find(int x,int y)const{if(!in(x,y))return nullptr;const Page* p=slot[size_t(y/ch)*size_t(across)+size_t(x/cw)].load(std::memory_order_acquire);return p&&p->state[at(x,y)].load(std::memory_order_acquire)==2?&p->value[at(x,y)]:nullptr;}
    // A place to write one record, or nothing (somebody writes it, it is there, no room). done() makes it readable.
    T* claim(int x,int y,bool* full=nullptr){
        if(!in(x,y))return nullptr;auto& s=slot[size_t(y/ch)*size_t(across)+size_t(x/cw)];Page* p=s.load(std::memory_order_acquire);
        if(!p){if(!take(sizeof(Page))){if(full)*full=true;return nullptr;}Page* fresh=new Page;if(s.compare_exchange_strong(p,fresh,std::memory_order_acq_rel,std::memory_order_acquire))p=fresh;else{delete fresh;used().fetch_sub(sizeof(Page));}}
        unsigned char none=0;return p->state[at(x,y)].compare_exchange_strong(none,1,std::memory_order_acq_rel,std::memory_order_relaxed)?&p->value[at(x,y)]:nullptr;}
    void done(int x,int y){slot[size_t(y/ch)*size_t(across)+size_t(x/cw)].load(std::memory_order_acquire)->state[at(x,y)].store(2,std::memory_order_release);}
};
// Room for records of different length, handed out from blocks and given back all at once.
struct Room {
    static constexpr size_t block=size_t(1)<<17;std::mutex door;std::atomic<bool> dry{false};std::vector<std::unique_ptr<double[]>> held;size_t left=0;double* next=nullptr;
    ~Room(){used().fetch_sub(held.size()*block);}
    template<class T> T* get(size_t n){static_assert(std::is_trivially_copyable_v<T>&&alignof(T)==8&&sizeof(T)%8==0);const size_t k=n*sizeof(T)/8;if(dry.load(std::memory_order_relaxed)&&used().load(std::memory_order_relaxed)+block>limit()){return nullptr;}      // full: nobody waits at the lock
        std::lock_guard<std::mutex> hold(door);
        if(left<k){if(k*8>block||!Sheet<Wall>::take(block)){dry.store(true,std::memory_order_relaxed);return nullptr;}held.emplace_back(new double[block/8]);next=held.back().get();left=block/8;}double* a=next;next+=k;left-=k;return reinterpret_cast<T*>(a);}
};
// The axes a hit part lies along, 72 bytes each: all pixels of one house share them.
struct Axes {
    std::mutex door;std::unordered_multimap<std::uint64_t,const double*> known;size_t own=0;const std::uint64_t name=[]{static std::atomic<std::uint64_t> n{0};return ++n;}();
    ~Axes(){used().fetch_sub(own);}
    const double* get(Room& room,const double* a){
        static thread_local std::uint64_t whose=0;static thread_local const double* last=nullptr;if(whose==name&&!std::memcmp(last,a,72))return last;      // neighbours mostly lie in the same house
        Mix k;for(int i=0;i<9;++i)k(a[i]);const auto keep=[&](const double* q){whose=name;last=q;return q;};
        std::lock_guard<std::mutex> hold(door);const auto r=known.equal_range(k.k);for(auto i=r.first;i!=r.second;++i)if(!std::memcmp(i->second,a,72))return keep(i->second);
        if(!Sheet<Wall>::take(64))return nullptr;own+=64;double* q=room.get<double>(9);if(!q)return nullptr;std::memcpy(q,a,72);known.emplace(k.k,q);return keep(q);}
};
struct Store {
    std::vector<double> pose;int w,h;double moment;std::atomic<int> pictures{0};std::chrono::steady_clock::time_point last;std::unique_ptr<Sheet<Material>> material;std::unique_ptr<Any> eye;std::unique_ptr<Sheet<Middle>> middle;std::unique_ptr<Sheet<Walls>> walls;Room room;Axes axes;      // eye: a sheet of the caller's own kind of hit
    Store(std::vector<double> p,int w_,int h_,double m):pose(std::move(p)),w(w_),h(h_),moment(m){}
};
// The store of this pose, or nothing: the first picture of a pose only leaves its name. Strips of one picture come with the same moment and count once.
template<class Eye> std::shared_ptr<Store> open(std::vector<double> pose,int w,int h,double moment){
    static std::mutex door;static std::vector<std::shared_ptr<Store>> held;std::vector<std::shared_ptr<Store>> gone;      // emptied after the lock is given back
    const auto now=std::chrono::steady_clock::now();std::lock_guard<std::mutex> hold(door);std::shared_ptr<Store> mine;
    for(size_t i=0;i<held.size();){if(held[i]->w==w&&held[i]->h==h&&held[i]->pose.size()==pose.size()&&!std::memcmp(held[i]->pose.data(),pose.data(),pose.size()*sizeof(double)))mine=held[i];else if(now-held[i]->last>std::chrono::milliseconds(long(1000*idle()*(held[i]->pictures?1:2.7)))){gone.push_back(std::move(held[i]));held.erase(held.begin()+long(i));continue;}++i;}
    const auto said=[&](int n){if(tells())std::fprintf(stderr,"PERI_CIV_STILL_ROOM picture %d of its pose, %zu stores, %.1f MB held, %lld refusals so far\n",n,held.size(),double(used().load())/1048576,refused().load());};
    if(!mine){gone.clear();said(0);if(held.size()>=64){size_t old=0;for(size_t i=1;i<held.size();++i)if(held[i]->last<held[old]->last)old=i;gone.push_back(std::move(held[old]));held.erase(held.begin()+long(old));}mine=std::make_shared<Store>(std::move(pose),w,h,moment);mine->last=now;held.push_back(std::move(mine));return nullptr;}
    mine->last=now;if(mine->moment!=moment){mine->moment=moment;++mine->pictures;said(int(mine->pictures));if(check())Tally::tell();}if(mine->pictures<waits())return nullptr;
    if(!mine->material)mine->material=std::make_unique<Sheet<Material>>(w,h);
    if(!mine->eye)mine->eye=std::make_unique<Sheet<Eye>>(w,h);
    if(!mine->middle)mine->middle=std::make_unique<Sheet<Middle>>(w,h);
    if(!mine->walls)mine->walls=std::make_unique<Sheet<Walls>>(w,h);
    return mine;
}
}}
