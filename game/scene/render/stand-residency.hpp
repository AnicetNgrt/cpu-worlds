#pragma once
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <memory_resource>
#include <mutex>
#include <new>
#include <sys/mman.h>
#include <unordered_map>
#include <utility>
#include <vector>

namespace peri::geo {
// Roots used for the optical continuation of individual stems. Their
// observer-independent source is the fully generated tile. Keep exactly
// the fields the optical integrator reads. No positions, collars, light,
// weather or camera objects survive on this path.
template<class Tile,unsigned shift=7,unsigned slices=8,size_t bytes=(512u<<10)>
class StandResidency {
    using Tree=typename decltype(Tile::trees)::value_type;
    using Climate=typename decltype(Tile::climates)::value_type;
    struct Saved {
        int axis,side,i,j;
        double anchor[3];
        std::pmr::vector<Tree> trees;
        std::pmr::vector<Climate> climates;
        Saved(const Tile& t,std::pmr::memory_resource* arena):
            axis(t.axis),side(t.side),i(t.i),j(t.j),
            anchor{t.anchor[0],t.anchor[1],t.anchor[2]},
            trees(t.trees.begin(),t.trees.end(),arena),climates(t.climates.begin(),t.climates.end(),arena){}
        bool matches(int ax,int s,int x,int y)const{return axis==ax&&side==s&&i==x&&j==y;}
    };
    // Index, payload and allocator slack all come from the same mapping.
    // On release the complete range goes straight back to the OS.
    struct Mapping {
        void* const data;
        Mapping():data(::mmap(nullptr,bytes,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0)){
            if(data==MAP_FAILED)throw std::bad_alloc();
        }
        Mapping(const Mapping&)=delete;
        ~Mapping(){::munmap(data,bytes);}
    };
    struct Slice {
        Mapping space;
        std::pmr::monotonic_buffer_resource arena{space.data,bytes,std::pmr::null_memory_resource()};
        std::pmr::unordered_map<uint64_t,Saved> index{&arena};
        uint64_t touched=0;
        bool fill(uint64_t tag,const Tile& t,uint64_t now){
            try{
                index.try_emplace(tag,t,&arena);
                touched=now;
                return true;
            }catch(const std::bad_alloc&){return false;}
        }
    };
    struct Shard {
        std::mutex guard;
        std::array<std::shared_ptr<Slice>,slices> pages;
        size_t newest=0;
    };
    static_assert(shift>0&&shift<32&&slices>0);
    static constexpr unsigned count=1u<<shift;
    Shard parts[count];
    std::atomic<uint64_t> frame{0};
    std::atomic<bool> enabled{false};
    Shard& shard(uint64_t tag){return parts[(tag*0x9e3779b97f4a7c15ull)>>(64-shift)];}
public:
    // Borrow either source without copying it. A reader pins the source
    // through the last tree, including while another core retires its page.
    struct Roots {
        std::shared_ptr<const void> owner;
        const double* anchor=nullptr;
        struct Trees {
            const Tree* first=nullptr;
            size_t n=0;
            size_t size()const{return n;}
            bool empty()const{return !n;}
            const Tree* begin()const{return first;}
            const Tree* end()const{return n?first+n:first;}
        } trees;
        const Climate* climates=nullptr;
        explicit operator bool()const{return bool(owner);}
        Roots()=default;
        template<class T> explicit Roots(const std::shared_ptr<const T>& t):
            owner(t),anchor(t->anchor),trees{t->trees.data(),t->trees.size()},climates(t->climates.data()){}
    };
    static constexpr size_t capacity=size_t(count)*slices*bytes;
    // At beam admission, drop all pages on pressure and retire pages no
    // camera has needed for twelve commands. A busy reader remains valid.
    void advance(bool allow){
        const auto now=frame.fetch_add(1,std::memory_order_relaxed)+1;
        if(!allow)enabled.store(false,std::memory_order_release);
        for(auto& part:parts){
            std::lock_guard<std::mutex> lock(part.guard);
            for(auto& p:part.pages)if(p&&(!allow||now-p->touched>=12))p.reset();
        }
        if(allow)enabled.store(true,std::memory_order_release);
    }
    Roots find(uint64_t tag,int axis,int sign,int x,int y){
        if(!enabled.load(std::memory_order_acquire))return {};
        auto& b=shard(tag);
        std::lock_guard<std::mutex> lock(b.guard);
        for(auto& p:b.pages)if(p){
            const auto it=p->index.find(tag);
            if(it!=p->index.end()&&it->second.matches(axis,sign,x,y)){
                p->touched=frame.load(std::memory_order_relaxed);
                return Roots(std::shared_ptr<const Saved>(p,&it->second));
            }
        }
        return {};
    }
    void admit(uint64_t tag,const Tile& tile){
        if(tile.trees.empty()||!enabled.load(std::memory_order_acquire))return;
        if(tile.trees.size()*sizeof(Tree)+tile.climates.size()*sizeof(Climate)+sizeof(Saved)>bytes)return;
        auto& b=shard(tag);
        std::lock_guard<std::mutex> lock(b.guard);
        if(!enabled.load(std::memory_order_acquire))return;
        const auto now=frame.load(std::memory_order_relaxed);
        for(auto& p:b.pages)if(p&&p->index.count(tag))return;
        auto& last=b.pages[b.newest];
        if(last&&last->fill(tag,tile,now))return;
        // Never allocate past the bound to replace a pinned page. A miss
        // has already produced a complete result for the current reader.
        for(unsigned n=1;n<=slices;n++){
            const size_t j=(b.newest+n)%slices;
            auto& p=b.pages[j];
            if(p&&p.use_count()>1)continue;
            p.reset();
            try{p=std::make_shared<Slice>();}catch(const std::bad_alloc&){return;}
            if(p->fill(tag,tile,now))b.newest=j;
            else p.reset();
            return;
        }
    }
};
}
