#include <malloc.h>
#include <cstring>
#include "fixed-27.hpp"
#define PERI_CIV_PRIME_ROOM 1
#define CIV_KIT_PLAN
#include <atomic>
#include <chrono>
#include <memory>
#include <cstdio>
#include <vector>
#include <string>
#include <algorithm>
#include <cstdlib>
#include <cmath>
#include <thread>
#include "way.hpp"
#include "civ/worlds/engine/metal.hpp"
#include "tone-kit.hpp"
#include "civ-means-file.hpp"
#include <cassert>
namespace civcity {
inline namespace v11 {
using namespace civ;
static const Weather weather=[]{Weather w{.45,.42,.4,.35,{.43,.335,.235}};if(building::here().on)w.stone=P(building::ground());return w;}();
struct Stored {wall::Means onWall;way::Means onWay;metal::Means onMetal;std::atomic<bool> done{false};static constexpr int walls=wall::Means::rows,ways=way::Means::rows,metals=metal::Means::rows;};
static void test(){
    auto start=std::chrono::steady_clock::now();
    auto elt=std::make_unique<Stored>();
    Stored& s=*elt;
    const int n=Stored::walls+Stored::ways+Stored::metals;
    printf("rows %d %d %d aged %d\n",s.walls,s.ways,s.metals,int(civ::meansfile::agedOf<wall::Means>(0)));
    std::atomic<int> next{0};
    const auto work=[&]{for(int k;(k=next.fetch_add(1))<n;){
        if(k<Stored::walls)s.onWall.make(k,weather);
        else if(k<Stored::walls+Stored::ways)s.onWay.make(k-Stored::walls,weather);
        else s.onMetal.make(k-Stored::walls-Stored::ways,weather);
    }};
    std::thread other(work);work();other.join();
    const auto lap=std::chrono::steady_clock::now();auto v=civ::meansfile::flat(s,civ::meansfile::agedOf<wall::Means>(0));
    const auto h=civ::meansfile::head(PERI_CIV_MEANS_SOURCE,civ::meansfile::agedOf<wall::Means>(0),v);
    printf("generated %zu bytes in %.4f s, check %llx\n",sizeof(h)+v.size()*4,std::chrono::duration<double>(lap-start).count(),(unsigned long long)h.sum);
    auto f=std::fopen("bench.out","wb");assert(f&&std::fwrite(&h,sizeof h,1,f)==1&&std::fwrite(v.data(),4,v.size(),f)==v.size());assert(!std::fclose(f));
}
}}
int main(){civcity::test();}
