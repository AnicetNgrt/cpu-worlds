#pragma once
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <new>
#include <type_traits>

// Reuse a stationary pose's geometric contact. All atmospheric transfer,
// moving wet surfaces, foliage, shadows and shading still run every frame.
// The key retains the same immutable bed samples and exact camera basis.
// This layer owns no game state and makes no temporal approximation.
namespace peri::geo::contact_cache {
constexpr int lanes=sizeof(F)/sizeof(float), group=128, count=group/lanes;
static_assert(std::is_trivially_copyable_v<Intersection>);
struct Block {
    std::atomic<uint32_t> states[count];
    alignas(64) unsigned char storage[sizeof(Intersection)*count];
    F rawDistance[count];
    DrySample support[count];
    Block() {for(auto& s:states)s.store(0,std::memory_order_relaxed);}
};
inline std::atomic<size_t> blocks{0};
inline size_t allowance(){
    static const size_t budget=[](){
        const auto* env=std::getenv("PERI_CONTACT_MB");
        long mib=env?std::strtol(env,nullptr,10):256;
        return size_t(std::clamp(mib,0L,1024L))*(1u<<20)/sizeof(Block);
    }();
    return budget;
}
struct Record {
    Camera eye;
    std::weak_ptr<void> owner;
    static std::weak_ptr<void> identity(const std::shared_ptr<Horizon>& h){
        if(h->relief)return h->relief;
        return h;
    }
    uint64_t stamp;
    uint32_t generation=4;
    float touched;
    int pitch,size;
    std::unique_ptr<std::atomic<Block*>[]> pages;
    Record(const Camera& c,const std::shared_ptr<Horizon>& horizon):eye(c),owner(identity(horizon)),
        pitch((c.w+group-1)/group),size(c.h*pitch){}
    Record(const Record&)=delete;
    bool same(const Camera& c,const std::shared_ptr<Horizon>& horizon)const{
        return eye.w==c.w&&eye.h==c.h&&eye.tanHalf==c.tanHalf&&eye.nearBody==c.nearBody&&
               !std::memcmp(&eye.forward,&c.forward,sizeof(Vec)*3)&&
               !std::memcmp(eye.nearEye,c.nearEye,sizeof(eye.nearEye))&&
               !owner.owner_before(identity(horizon))&&!identity(horizon).owner_before(owner);
    }
    // All clients outside the index hold a lease while reading a page.
    // Once the index is its only owner the old camera is quiescent.
    // Advance a generation rather than zeroing hundreds of megabytes.
    bool take(Record& donor){
        if(!donor.pages||size!=donor.size||donor.generation>0xfffffff0u)return false;
        generation=donor.generation+4;
        pages=std::move(donor.pages);return true;
    }
    void begin(){
        auto p=std::make_unique<std::atomic<Block*>[]>(size);
        for(int i=0;i<size;i++)p[i].store(nullptr,std::memory_order_relaxed);
        pages=std::move(p);
    }
    ~Record(){
        if(!pages)return;
        size_t released=0;
        for(int i=0;i<size;i++)if(auto* p=pages[i].load(std::memory_order_relaxed)){
            delete p;++released;
        }
        if(released)blocks.fetch_sub(released,std::memory_order_relaxed);
    }
    Block* allocate(std::atomic<Block*>& cell)const {
        if(blocks.load(std::memory_order_relaxed)>=allowance())return nullptr;
        if(blocks.fetch_add(1,std::memory_order_relaxed)>=allowance()){
            blocks.fetch_sub(1,std::memory_order_relaxed);
            return nullptr;
        }
        Block* b=new(std::nothrow) Block,*old=nullptr;
        if(b&&cell.compare_exchange_strong(old,b,std::memory_order_acq_rel))return b;
        delete b;
        blocks.fetch_sub(1,std::memory_order_relaxed);return old;
    }
    static Intersection ripple(const Frame& f,V d,F pixel,Intersection hit,F raw){
        // Re-run the entire transient path with the unrounded metre
        // distance. Never infer this value from hit.t in megametres.
        auto shift=brook::displace(f,hit.dp,d,hit.up,raw,hit.field);
        F x=hi(.00001f,raw+shift);
        hit.t=x*1.e-6f;
        hit.dp=Ray(f,d,pixel).at(x).dp;
        return hit;
    }
    __attribute__((noinline)) Intersection trace(const Frame& f,V d,F pixel,Horizon* horizon,int x,int y,DrySample*& dry)const{
        const int offset=x%group/lanes;
        auto& cell=pages[y*pitch+x/group];
        Block* b=cell.load(std::memory_order_acquire);
        if(!b)b=allocate(cell);
        if(!b)return geo::trace(f,d,pixel,horizon,x,y);
        auto& state=b->states[offset];
        auto* slot=b->storage+sizeof(Intersection)*offset;
        uint32_t seen=state.load(std::memory_order_acquire);
        if(seen==generation+2){
            dry=&b->support[offset];
            Intersection hit;std::memcpy(&hit,slot,sizeof(hit));
            if(horizon->relief)hit.light=any(hit.coverage>0)?horizon->relight(hit.az,hit.rank,hit.light):F(1);
            return hit;
        }
        if(seen==generation+3){
            Intersection hit;std::memcpy(&hit,slot,sizeof(hit));
            if(horizon->relief)hit.light=horizon->relight(hit.az,hit.rank,hit.light);
            return ripple(f,d,pixel,hit,b->rawDistance[offset]);
        }
        if((seen&~3u)==generation)return geo::trace(f,d,pixel,horizon,x,y);
        F raw=0,fraction=0;
        auto hit=geo::polarTrace(f,*horizon,d,pixel,&raw,horizon->relief?&fraction:nullptr,x,y);
        bool wet=any((hit.field.riverWet>0)&(raw<126.f));
        if(state.compare_exchange_strong(seen,generation+1,std::memory_order_acq_rel)){
            F current=hit.light;
            if(horizon->relief)hit.light=fraction;
            std::memcpy(slot,&hit,sizeof(hit));
            hit.light=current;
            if(wet){
                b->rawDistance[offset]=raw;
                state.store(generation+3,std::memory_order_release);
            }else{
                dry=&b->support[offset];
                dry->state.store(0,std::memory_order_relaxed);
                state.store(generation+2,std::memory_order_release);
            }
        }
        return wet?ripple(f,d,pixel,hit,raw):hit;
    }
};
inline std::shared_ptr<Record> acquire(const Camera& c,const std::shared_ptr<Horizon>& horizon,int left){
    if(c.nearBody!=0||!horizon||horizon->frame.altitude>105000.f||c.w>4096||c.h>2304||
       left%lanes||!allowance())return {};
    static std::mutex guard;
    static uint64_t clock=0;
    static std::array<std::shared_ptr<Record>,4> index;
    std::shared_ptr<Record> old;
    std::lock_guard<std::mutex> hold(guard);
    auto* slot=&index[0];
    for(auto& row:index){
        if(row&&row->same(c,horizon)){
            row->stamp=++clock;row->touched=c.time;
            if(row->pages)return row;
            if(row->eye.time==c.time)return {};
            // A second frame, not another band from this frame.
            if(8*blocks.load(std::memory_order_relaxed)>7*allowance()){
                Record* donor=nullptr;
                for(auto& prev:index){
                    if(!prev||!prev->pages||prev.get()==row.get()||prev.use_count()!=1)continue;
                    if(!prev->owner.expired()&&std::abs(prev->touched-c.time)<.31f&&
                       prev->stamp+128>clock)continue;
                    if(!donor||prev->stamp<donor->stamp)donor=prev.get();
                }
                if(donor&&row->take(*donor))return row;
            }
            row->begin();return row;
        }
        if(!row||(row->owner.expired())||(*slot&&row->stamp<(*slot)->stamp))slot=&row;
    }
    old=std::move(*slot);
    auto p=std::make_shared<Record>(c,horizon);
    p->stamp=++clock;p->touched=c.time;*slot=std::move(p);
    return {};
}
} // namespace peri::geo::contact_cache
