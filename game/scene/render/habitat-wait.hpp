#pragma once
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <immintrin.h>

namespace peri {
// One object per construction. Projection and final completion are
// monotone predicates. Both use the same gate and tolerate a wakeup for
// the other predicate. The task counters still publish all render data.
class HabitatWait {
    std::mutex gate;
    std::condition_variable changed;
public:
    template<class T> void until(const std::atomic<T>& state,T target){
        for(unsigned i=0;i<32;++i){
            if(state.load(std::memory_order_acquire)==target)return;
            _mm_pause();
        }
        std::unique_lock<std::mutex> hold(gate);
        changed.wait(hold,[&]{return state.load(std::memory_order_acquire)==target;});
    }
    void publish(){
        // Called after the release store or final acq_rel increment.
        // Lock even if no waiter seems present. A caller testing a stale
        // value under this mutex must enter wait before we notify it.
        std::lock_guard<std::mutex> hold(gate);
        changed.notify_all();
    }
};
}
