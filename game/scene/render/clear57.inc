// Gen4 host adapter. Include once at file scope immediately after sensor81.inc.
// Invoke only for a cache miss within the original group==first && clear.
// The caller supplies unmodified metering bytes for the complete strip.
#pragma once
#include <cstdint>
extern "C" void* peri_rt_create();
extern "C" void peri_rt_drop(void*);
extern "C" int peri_rt_draw(void*,const uint8_t*,int,int,int,int,uint8_t*,int);
namespace peri::rt57 {
struct SpanWorker {
    void* lane=peri_rt_create();
    ~SpanWorker(){if(lane)peri_rt_drop(lane);}
};
struct SpanCounts { uint64_t pixels=0, deferred=0; };
inline thread_local SpanCounts clearCounts;
inline bool drawClear(const uint8_t* meter,int x,int y,uint8_t* dst) {
    if(!meter || !dst || x<0 || x>2240 || (x&63) || y<0 || y>=1336)return false;
    static thread_local SpanWorker owner;
    if(owner.lane && peri_rt_draw(owner.lane,meter,x,x+64,y,y+1,dst,INT32_MIN+64)==1){
        clearCounts.pixels+=64;
        return true;
    }
    clearCounts.deferred+=64;
    return false;
}
}
