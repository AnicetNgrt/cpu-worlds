#pragma once
#include <array>
#include <atomic>
#include <cstring>
#include <memory>
#include <mutex>
#include <type_traits>

// Loaded by the generated 16-wide split kernel. Each V slot contains either
// the radiance for 16 rays, or the final RGB bytes of 64 unobstructed rays.
#define PERI_PACKED_SKY 1
namespace peri {
static_assert(sizeof(V)==192 && std::is_trivially_copyable_v<V>);

struct SkyKey {
    int w,h;
    float tanHalf;
    Vec forward,right,up;
    bool same(const SkyKey& b)const{
        static_assert(sizeof(SkyKey)==48);
        return std::memcmp(this,&b,sizeof(SkyKey))==0;
    }
    bool supportsSpans()const{return w>=64 && w<=4096;}
};

struct SkyEntry {
    struct Row {std::atomic_flag lock=ATOMIC_FLAG_INIT;};
    const size_t stride,span;
    const bool compact;
    std::unique_ptr<Row[]> rows;
    std::unique_ptr<V[]> colors;
    std::unique_ptr<uint8_t[]> valid;
    static size_t packets(const SkyKey& k){return size_t((k.w+15)/16)*k.h;}
    static size_t slots(const SkyKey& k,bool packed){return packed?size_t((k.w+63)/64)*k.h:packets(k);}
    static size_t estimate(const SkyKey& k,bool packed=false){
        return slots(k,packed)*sizeof(V)+packets(k)+k.h*sizeof(Row);
    }
    explicit SkyEntry(const SkyKey& k,bool packed):
        stride((k.w+15)/16),span(packed?(stride+3)/4:stride),compact(packed),
        rows(new Row[k.h]),colors(new V[slots(k,packed)]),valid(new uint8_t[packets(k)]{}){}
};

// A raw entry also saves the linear radiance for partially occupied spans.
// Under pressure, keep only the RGB of entirely unobstructed spans in a
// smaller entry. A miss always takes the ordinary floating-point path.
inline std::shared_ptr<SkyEntry> skyCache(const Camera& c){
    if(ephemeris::enabled())return {};
    struct Slot {
        SkyKey key{};
        uint64_t touch=0;
        float timestamp=0;
        std::shared_ptr<SkyEntry> entry;
        bool idle()const{return !entry || entry.use_count()==1;}
        bool shrinkable()const{return entry && !entry->compact && key.supportsSpans();}
        size_t bytes()const{return entry?SkyEntry::estimate(key,entry->compact):0;}
    };
    static std::array<Slot,16> slots;
    static std::mutex guard;
    static uint64_t serial=0;
    constexpr size_t budget=128ull*1024*1024;
    SkyKey key{c.w,c.h,c.tanHalf,c.forward,c.right,c.up};
    size_t bytes=SkyEntry::estimate(key);
    if(bytes>budget)return {};
    std::lock_guard<std::mutex> l(guard);
    Slot *oldest=nullptr,*found=nullptr;
    size_t resident=0;
    for(Slot& s:slots){
        if(s.idle() && (!oldest || s.touch<oldest->touch))oldest=&s;
        resident+=s.bytes();
        if(s.key.same(key))found=&s;
    }
    // A one-frame panning direction never allocates a radiance buffer.
    if(!found){
        if(oldest)*oldest={key,++serial,c.time,{}};
        return {};
    }
    if(found->timestamp==c.time)return found->entry;
    found->timestamp=c.time;
    found->touch=++serial;
    if(found->entry && (!found->entry->compact || !found->idle()))return found->entry;

    // Drop stale views before promoting compact entries. The age counts
    // changes of a key's camera time and ignores additional row tasks.
    for(Slot& s:slots){
        if(!s.entry || !s.idle() || serial-s.touch<=20)continue;
        resident-=s.bytes();
        s={};
    }
    if(found->entry){
        resident-=found->bytes();
        if(resident+bytes>budget)return found->entry;
        found->entry.reset();
    }
    bool packed=resident+bytes>budget && key.supportsSpans();
    if(packed)bytes=SkyEntry::estimate(key,true);
    while(resident+bytes>budget) {
        Slot* victim=nullptr;
        for(Slot& s:slots){
            if(!s.entry || !s.idle())continue;
            if(!victim || (s.shrinkable()==victim->shrinkable() ?
                    s.touch<victim->touch : s.shrinkable()))victim=&s;
        }
        if(!victim)return {};
        resident-=victim->bytes();
        if(victim->shrinkable()){
            victim->entry.reset();
            victim->entry=std::make_shared<SkyEntry>(victim->key,true);
            resident+=victim->bytes();
        }else *victim={};
    }
    found->entry=std::make_shared<SkyEntry>(key,packed);
    return found->entry;
}

struct SkyRow {
    // valid is null for compact entries, disabling all raw loads and stores.
    // Tags are 0 for absent, 1 for linear radiance and 4 for a packed span.
    V* colors=nullptr;
    uint8_t* valid=nullptr;
    uint8_t* tags=nullptr;
    V* slot(int i)const{return colors+(valid?i:i/4);}
    std::atomic_flag* lock=nullptr;
    SkyRow(SkyEntry* table,int y) {
        if(!table)return;
        auto& bit=table->rows[y].lock;
        if(bit.test_and_set(std::memory_order_acquire))return;
        lock=&bit;
        colors=table->colors.get()+y*table->span;
        tags=table->valid.get()+y*table->stride;
        if(!table->compact)valid=tags;
    }
    SkyRow(const SkyRow&)=delete;
    ~SkyRow(){if(lock)lock->clear(std::memory_order_release);}
};
}
