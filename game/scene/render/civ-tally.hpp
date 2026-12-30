#pragma once
// Where the time of beds and plants goes. Nothing at all unless compiled with -DPERI_CIV_COUNT; then one line per job when the program ends.
#ifdef PERI_CIV_COUNT
#include <atomic>
#include <chrono>
#include <cstdio>
#include <x86intrin.h>
namespace civtally {
enum {View,Sky,Sun,Roots,Vines,jobs};
struct Book {
    std::atomic<long long> calls[jobs]{},asked[jobs]{},hits[jobs]{},ticks[jobs]{};unsigned long long t0=__rdtsc();std::chrono::steady_clock::time_point c0=std::chrono::steady_clock::now();
    ~Book(){
        const double second=double(__rdtsc()-t0)/std::max(1e-9,std::chrono::duration<double>(std::chrono::steady_clock::now()-c0).count());
        static const char* name[jobs]={"bed ground, rays from the eye","bed ground, sky rays","bed ground, sun rays and free-sky tests","small plants, set up","climbers and edges, set up"};
        for(int k=0;k<jobs;++k)std::fprintf(stderr,"PERI_CIV_COUNT %s: %.3f thread s, %lld calls, %lld beds or plants asked, %lld hits\n",name[k],ticks[k]/second,calls[k].load(),asked[k].load(),hits[k].load());
    }
};
inline Book& book(){static Book b;return b;}
struct Note {int job;long long asked=0,hits=0;unsigned long long t=__rdtsc();Note(int j):job(j){}~Note(){auto& b=book();b.ticks[job]+=(long long)(__rdtsc()-t);++b.calls[job];b.asked[job]+=asked;b.hits[job]+=hits;}};
}
#define CIV_NOTE(job) civtally::Note civnote(civtally::job)
#define CIV_ASKED(n) civnote.asked+=(n)
#define CIV_HIT(n) civnote.hits+=(n)
#else
#define CIV_NOTE(job)
#define CIV_ASKED(n)
#define CIV_HIT(n)
#endif
