#pragma once
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <algorithm>

namespace supply {
// On Linux a vCPU may be runnable but not scheduled by the host. A job that
// spans such an interval can look expensive despite identical input rays.
// /proc/stat counts steal in the eighth field. The first eight fields already
// include guest time. Never include the last two a second time.
struct Meter {
    using Clock=std::chrono::steady_clock;
    Clock::time_point sampled{};
    uint64_t all=0,lost=0;
    static constexpr unsigned none=63;
    unsigned observe(uint64_t a,uint64_t l,bool stale=false){
        unsigned value=none;
        if(!stale&&all&&a>all&&l>=lost&&l-lost<=a-all){
            value=unsigned((62*(l-lost)+(a-all)/2)/(a-all));
        }
        all=a;lost=l;
        return value;
    }
    unsigned poll(){
#ifdef __linux__
        auto now=Clock::now();
        auto gap=now-sampled;
        if(gap<std::chrono::milliseconds(192))return none;
        sampled=now;
        auto f=std::fopen("/proc/stat","re");
        if(!f){all=0;return none;}
        unsigned long long a,b,c,d,e,g,h,s;
        const int fields=std::fscanf(f,"cpu %llu %llu %llu %llu %llu %llu %llu %llu",&a,&b,&c,&d,&e,&g,&h,&s);
        std::fclose(f);
        if(fields==8)return observe(a+b+c+d+e+g+h+s,s,gap>std::chrono::milliseconds(1400));
        all=0;
#endif
        return none;
    }
};
// A sample travels only on the first strip of a requested command. 26 bits
// retain one-microsecond precision through 67 seconds of aggregate thread time.
inline uint32_t report(uint32_t render,unsigned level){
    return std::min(render,0x03ffffffu)|uint32_t(level<<26);
}
}
