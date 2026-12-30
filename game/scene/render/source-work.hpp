#pragma once
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <array>
#include <memory>
#include <cstdint>

namespace peri::source_work {
// A frame-local set of independent records followed by one ordered
// reduction. Existing renderer threads claim work on their way through.
// A single caller can complete the entire operation on its own.
struct Batch {
    std::atomic<unsigned> next{0},remaining{0};
    std::atomic<bool> complete{false};
    std::mutex guard;
    std::condition_variable done;
    unsigned tasks=0;
    void publish(unsigned count){
        tasks=count?count:1;
        remaining.store(tasks,std::memory_order_relaxed);
    }
    template<class Item,class Finish>
    void run(Item item,Finish finish){
        if(complete.load(std::memory_order_acquire))return;
        for(unsigned j=next.fetch_add(1,std::memory_order_relaxed);j<tasks;
            j=next.fetch_add(1,std::memory_order_relaxed)){
            item(j);
            // The final reducer acquires the distinct writes made by
            // all earlier producers. Keep its additions in source order.
            if(remaining.fetch_sub(1,std::memory_order_acq_rel)==1){
                finish();
                {
                    std::lock_guard<std::mutex> hold(guard);
                    complete.store(true,std::memory_order_release);
                }
                done.notify_all();
                return;
            }
        }
        if(!complete.load(std::memory_order_acquire)){
            std::unique_lock<std::mutex> hold(guard);
            done.wait(hold,[this]{return complete.load(std::memory_order_acquire);});
        }
    }
};

// Fixed-capacity immutable terrain/climate table. Exact keys are checked
// under the shard lock. Expensive generation runs outside it and may race
// a second identical miss. Readers own their copy, including during LRU
// eviction or when their own illumination changes.
template<class Record,unsigned Size=4096>
struct Archive {
    static_assert(Size>=64&&(Size&(Size-1))==0);
    struct Bucket {Record slot[2]{};unsigned next=0;};
    std::unique_ptr<Bucket[]> storage{new Bucket[Size]};
    std::array<std::mutex,64> locks;
    template<class Equal,class Create>
    Record get(uint32_t address,Equal same,Create create){
        auto& lock=locks[address&63];
        auto& bucket=storage[address&(Size-1)];
        {
            std::lock_guard<std::mutex> hold(lock);
            for(auto& slot:bucket.slot)if(same(slot))return slot;
        }
        Record value=create();
        std::lock_guard<std::mutex> hold(lock);
        for(auto& slot:bucket.slot)if(same(slot))return slot;
        bucket.slot[bucket.next]=value;
        bucket.next^=1;
        return value;
    }
};
}
