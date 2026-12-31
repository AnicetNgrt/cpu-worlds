#pragma once
// Include exactly once, in the native worker executable. The backing store lives
// until process exit so a global render cache may release its last page at teardown.
// Objects keep normal C++ lifetimes. Only explicitly released storage is reused.
#include <cstddef>
#include <cstdint>
#include <atomic>
#include <new>
#include <mutex>
#include <algorithm>
#include <cstring>
#include <cstdlib>
#include <map>
#include <set>
#include <thread>
#include <utility>
#include <vector>
#include <sys/mman.h>
#include <pthread.h>
#include <time.h>
#include <omp.h>
extern "C" int placeTook(void*)noexcept __attribute__((weak));   // place-store.cpp
namespace worker_memory {
using Byte=unsigned char;
constexpr unsigned shards=8, classes=168;
struct alignas(64) Bin {
    std::mutex guard;
    Byte* free=nullptr;
    Byte* next=nullptr;
    size_t remains=0;
};
struct Prefix {
    uint32_t bin;
    uint32_t back;
};
struct Heap {
    Byte* start=nullptr;
    size_t limit=0;
    std::atomic<size_t> next{0};
    std::atomic<unsigned> threads{0};
    // Reserve for scene and traversal buffers. Tiny objects stay on
    // the system heap, blocks from 64 KiB on come from Large.
    static constexpr size_t smallest=128,largest=65535;
    Bin bins[shards*classes];
    Byte* reserve(size_t n)noexcept{
        auto current=next.load(std::memory_order_relaxed);
        while(n<=limit-current){
            if(next.compare_exchange_weak(current,current+n,std::memory_order_relaxed))
                return start+current;
        }
        return nullptr;
    }
    void* take(size_t n,size_t align)noexcept{
        if(n<smallest||n>largest||align>4096)return nullptr;
        align=std::max<size_t>(16,align);
        // A block starts on a 16-byte boundary. One full alignment
        // covers the prefix and any extra padding for an over-aligned T.
        // Round up to eighths of powers of two to bound internal waste.
        size_t bytes=n+align;
        unsigned level=63u-unsigned(__builtin_clzll((unsigned long long)(bytes-1)));
        auto step=size_t(1)<<(level-3);
        auto count=unsigned((bytes+step-1)/step);
        auto span=step*count;
        unsigned group=(level-7)*8+count-9;
        if(group>=classes)return nullptr;
        // Spread frequent small requests across lanes. The prefix points
        // to the originating bin even if another thread frees the block.
        static thread_local unsigned lane=threads.fetch_add(1,std::memory_order_relaxed)&(shards-1);
        unsigned id=group*shards+(span<32768?lane:0);
        auto& bin=bins[id];
        Byte* entry;
        {
            std::lock_guard<std::mutex> hold(bin.guard);
            entry=bin.free;
            if(entry){
                std::memcpy(&bin.free,entry,sizeof(Byte*));
            }else if(bin.remains){
                entry=bin.next;
                bin.next+=span;--bin.remains;
            }else{
                // Refill in small groups to avoid one shared counter
                // increment per first allocation. The budget is strict.
                auto batch=std::max<size_t>(1,16384/span);
                entry=reserve(span*batch);
                if(!entry)return nullptr;
                bin.next=entry+span;
                bin.remains=batch-1;
            }
        }
        auto p=(reinterpret_cast<uintptr_t>(entry)+sizeof(Prefix)+align-1)&~(align-1);
        Prefix stamp{id,uint32_t(p-reinterpret_cast<uintptr_t>(entry))};
        std::memcpy(reinterpret_cast<void*>(p-sizeof stamp),&stamp,sizeof stamp);
        return reinterpret_cast<void*>(p);
    }
    bool give(void* p)noexcept{
        if(uintptr_t(p)-uintptr_t(start)>=limit)return false;
        Prefix stamp;
        auto raw=static_cast<Byte*>(p);
        std::memcpy(&stamp,raw-sizeof stamp,sizeof stamp);
        auto* entry=raw-stamp.back;
        auto& bin=bins[stamp.bin];
        std::lock_guard<std::mutex> hold(bin.guard);
        std::memcpy(entry,&bin.free,sizeof bin.free);
        bin.free=entry;
        return true;
    }
};
// Pages are only asked for, never written: the part in question may already be in use.
static bool wantPages(unsigned char* p,size_t n)noexcept{return ::madvise(p,n,23)==0;}      // MADV_POPULATE_WRITE; a system without it gives the pages at the first use
// Blocks of 64 KiB and more that pictures need and give back, for the scene and for all towns. The system would clear every
// page of such a block when it is touched, and stop all processors for a moment when it is given back, while the other
// threads wait. So a free block keeps its pages and is used again. Free memory is ready (has its pages) or bare (has none).
// All threads make `first` bytes ready at the start. After that one thread, beside the pictures, always keeps some ready,
// and gives back what nobody needed for five seconds: much at once is needed only on arrival. Beyond `limit` a block comes
// from where it came from before. The bytes of a new block are not zero.
struct Large {
    static constexpr size_t page=4096,smallest=65536,limit=size_t(8)<<30,piece=size_t(16)<<20,crumb=size_t(1)<<20,
        first=size_t(1)<<30,least=size_t(128)<<20,most=size_t(256)<<20;      // ready and free: made up to `least`, kept up to `most`
    struct Free {
        std::map<size_t,size_t> byPlace;                   // offset -> length. Neighbours are one
        std::set<std::pair<size_t,size_t>> bySize;         // length, offset
        size_t all=0;
        void cut(std::map<size_t,size_t>::iterator i){all-=i->second;bySize.erase({i->second,i->first});byPlace.erase(i);}
        void put(size_t at,size_t n){byPlace.emplace(at,n);bySize.emplace(n,at);all+=n;}
        void add(size_t at,size_t n){
            const auto after=byPlace.lower_bound(at);
            if(after!=byPlace.begin()){const auto before=std::prev(after);if(before->first+before->second==at){at=before->first;n+=before->second;cut(before);}}
            if(after!=byPlace.end()&&after->first==at+n){n+=after->second;cut(after);}
            put(at,n);
        }
        // The smallest that is long enough. False: there is none.
        bool take(size_t n,size_t& at){
            const auto q=bySize.lower_bound({n,0});if(q==bySize.end())return false;
            const size_t length=q->first;at=q->second;
            cut(byPlace.find(at));if(length>n)put(at+n,length-n);
            return true;
        }
    };
    Byte* start=nullptr;
    std::mutex guard;
    Free ready,bare;
    size_t unused=0;                                       // the least that was ready and free since the thread looked last
    std::vector<uint32_t> pages=std::vector<uint32_t>(limit/page);      // of the block that begins here
    bool ours(const void* p)const noexcept{return uintptr_t(p)-uintptr_t(start)<limit;}
    void* take(size_t n){
        n=(n+page-1)&~(page-1);
        std::lock_guard<std::mutex> hold(guard);
        size_t at;if(!ready.take(n,at)&&!bare.take(n,at))return nullptr;
        unused=std::min(unused,ready.all);
        pages[at/page]=uint32_t(n/page);
        return start+at;
    }
    void give(void* p){
        const size_t at=uintptr_t(p)-uintptr_t(start);
        std::lock_guard<std::mutex> hold(guard);
        ready.add(at,size_t(pages[at/page])*page);
    }
    bool open(int workers){
        auto* memory=static_cast<Byte*>(::mmap(nullptr,limit,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE,-1,0));
        if(memory==MAP_FAILED)return false;
        std::atomic<size_t> next{0};std::vector<std::thread> all;
        for(int k=0;k<workers;++k)all.emplace_back([&]{for(size_t at;(at=next.fetch_add(piece))<first;)wantPages(memory+at,piece);});
        for(auto& t:all)t.join();
        start=memory;ready.put(0,first);bare.put(first,limit-first);return true;
    }
    // A stretch is out of both lists while its pages come or go, so nobody else can have it.
    void tend(){
        for(unsigned round=1;;++round){
            size_t at=0,surplus=0;bool more=false;
            {
                std::lock_guard<std::mutex> hold(guard);
                more=ready.all<least&&bare.take(piece,at);
                if(!more&&round%1000==0){surplus=unused>most?(unused-most)&~(page-1):0;unused=ready.all;}      // every five seconds
            }
            if(more){
                if(!wantPages(start+at,piece))return;
                std::lock_guard<std::mutex> hold(guard);ready.add(at,piece);continue;
            }
            while(surplus>=crumb){                         // the longest first: what is free lies in many parts
                size_t n;
                {
                    std::lock_guard<std::mutex> hold(guard);
                    if(ready.all<=most)break;
                    n=std::min({piece,surplus,ready.bySize.rbegin()->first});
                    if(n<crumb||!ready.take(n,at))break;
                }
                ::madvise(start+at,n,MADV_DONTNEED);surplus-=n;
                {std::lock_guard<std::mutex> hold(guard);bare.add(at,n);}
                rest();
            }
            rest();
        }
    }
    static void rest(){timespec t{0,5000000};nanosleep(&t,nullptr);}
};
static std::atomic<Heap*> pool{nullptr};
static std::atomic<Large*> large{nullptr};
static size_t lazyAhead=0;
static void* fillAhead(void* v){
    auto* h=static_cast<Heap*>(v);
    for(size_t done=lazyAhead;done<h->limit;){
        const size_t want=std::min(h->limit,h->next.load(std::memory_order_relaxed)+lazyAhead);
        while(done<want){const size_t n=std::min<size_t>(want-done,1u<<20);if(!wantPages(h->start+done,n))return nullptr;done+=n;}
        timespec t{0,5000000};nanosleep(&t,nullptr);
    }
    return nullptr;
}
// Called once before the worker advertises capacity. A missing, zero
// or malformed PERI_FLIGHT_MIB leaves allocations on the system heap.
// Value 1 selects the automatic per-worker cap, larger values request
// a specific number of MiB, constrained to that same limit.
static void prepare(int workers){
    const char* text=std::getenv("PERI_FLIGHT_MIB");
    if(!text)return;
    unsigned mib=0;
    for(;*text;++text){
        if(*text<'0'||*text>'9'||mib>2048)return;
        mib=10*mib+unsigned(*text-'0');
    }
    if(!mib||mib>2048||pool.load(std::memory_order_relaxed))return;
    const unsigned cap=workers>=8?1792u:workers>=4?768u:512u;
    mib=mib==1?cap:std::min(cap,mib);
    size_t n=size_t(mib)<<20;
    auto* memory=static_cast<Byte*>(::mmap(nullptr,n,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0));
    if(memory==MAP_FAILED)return;
    alignas(Heap) static Byte state[sizeof(Heap)];
    auto* p=new(&state)Heap;
    p->start=memory;p->limit=n;
    lazyAhead=std::min<size_t>(n,size_t(128)<<20);      // MiB kept ready beyond what was handed out
    wantPages(memory,lazyAhead);
    pthread_t t;if(!pthread_create(&t,nullptr,fillAhead,p))pthread_detach(t);
    auto* blocks=new Large;
    if(blocks->open(workers)){large.store(blocks,std::memory_order_release);std::thread([blocks]{blocks->tend();}).detach();}
    else delete blocks;
    pool.store(p,std::memory_order_release);
}
static void* allocate(size_t n,size_t align=alignof(std::max_align_t),bool fail=false){
    if(n>=Large::smallest&&align<=Large::page)
        if(auto* p=large.load(std::memory_order_acquire))
            if(auto* q=p->take(n))return q;
    if(auto* p=pool.load(std::memory_order_acquire))
        if(auto* q=p->take(n,align))return q;
    if(!n)n=1;
    for(;;){
        void* q=nullptr;
        if(align<=alignof(std::max_align_t))q=std::malloc(n);
        else if(posix_memalign(&q,align,n))q=nullptr;
        if(q)return q;
        auto fn=std::get_new_handler();
        if(!fn){
#ifdef __cpp_exceptions
            if(fail)return nullptr;
            throw std::bad_alloc();
#else
            if(fail)return nullptr;
            std::abort();
#endif
        }
        fn();
    }
}
static void* attempt(size_t n,size_t align=alignof(std::max_align_t))noexcept{
#ifdef __cpp_exceptions
    try{return allocate(n,align,true);}catch(...){return nullptr;}
#else
    return allocate(n,align,true);
#endif
}
static void dispose(void* ptr)noexcept{
    if(!ptr)return;
    if(auto* p=large.load(std::memory_order_acquire))
        if(p->ours(ptr)){p->give(ptr);return;}
    if(placeTook&&placeTook(ptr))return;
    if(auto* p=pool.load(std::memory_order_acquire))
        if(p->give(ptr))return;
    std::free(ptr);
}
}
// For the towns (place-store.cpp): a block they need after the start, or nothing when there is none.
extern "C" void* largeBlock(std::size_t n)noexcept{auto* p=worker_memory::large.load(std::memory_order_acquire);return p?p->take(n):nullptr;}
void* operator new(std::size_t n){return worker_memory::allocate(n);}
void* operator new[](std::size_t n){return worker_memory::allocate(n);}
void* operator new(std::size_t n,std::align_val_t a){return worker_memory::allocate(n,std::size_t(a));}
void* operator new[](std::size_t n,std::align_val_t a){return worker_memory::allocate(n,std::size_t(a));}
void operator delete(void* p)noexcept{worker_memory::dispose(p);}
void operator delete[](void* p)noexcept{worker_memory::dispose(p);}
void operator delete(void* p,std::size_t)noexcept{worker_memory::dispose(p);}
void operator delete[](void* p,std::size_t)noexcept{worker_memory::dispose(p);}
void operator delete(void* p,std::align_val_t)noexcept{worker_memory::dispose(p);}
void operator delete[](void* p,std::align_val_t)noexcept{worker_memory::dispose(p);}
void operator delete(void* p,std::size_t,std::align_val_t)noexcept{worker_memory::dispose(p);}
void operator delete[](void* p,std::size_t,std::align_val_t)noexcept{worker_memory::dispose(p);}
void* operator new(std::size_t n,const std::nothrow_t&)noexcept{return worker_memory::attempt(n);}
void* operator new[](std::size_t n,const std::nothrow_t&)noexcept{return worker_memory::attempt(n);}
void* operator new(std::size_t n,std::align_val_t a,const std::nothrow_t&)noexcept{return worker_memory::attempt(n,std::size_t(a));}
void* operator new[](std::size_t n,std::align_val_t a,const std::nothrow_t&)noexcept{return worker_memory::attempt(n,std::size_t(a));}
void operator delete(void* p,const std::nothrow_t&)noexcept{worker_memory::dispose(p);}
void operator delete[](void* p,const std::nothrow_t&)noexcept{worker_memory::dispose(p);}
void operator delete(void* p,std::align_val_t,const std::nothrow_t&)noexcept{worker_memory::dispose(p);}
void operator delete[](void* p,std::align_val_t,const std::nothrow_t&)noexcept{worker_memory::dispose(p);}
