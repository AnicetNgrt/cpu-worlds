// c++ -std=c++17 -O3 -march=x86-64-v4 -ffp-contract=off game/test/terrain-patch.cpp -o /tmp/patch && /tmp/patch
#ifdef NDEBUG
#error Assertions required
#endif
#include <cassert>
#include <random>
#include "../scene/core.h"
#include "../scene/render/land-sheet.hpp"
using namespace peri;
using namespace peri::landsheet;

// Shift one lane at a time to force the gather path. Every other
// ray should agree bit-for-bit with the shared patch, even when the
// coefficient origin is unaligned and its apron has negative indices.
static void check(F a,F b,int changed){
    assert((_mm512_cmpneq_epi32_mask(_mm512_castps_si512(a.v),_mm512_castps_si512(b.v))&~(1u<<changed))==0);
}
int main(){
    std::mt19937 rnd(19);
    constexpr int n=29;
    char data[4097];
    for(int i=0;i<1024;i++){
        const float h=int(rnd()%2000000)*.001f-1000.f;
        std::memcpy(data+1+4*i,&h,4);
    }
    const char* mid=data+2049;
    for(int p=0;p<8192;p++){
        const int base=int(rnd()%511)-255,lane=p%16;
        const I a=ivec(base),b=_mm512_mask_set1_epi32(a,1u<<lane,base+1);
        assert(onePatch(a)&&!onePatch(b));
        alignas(64) float x[16],y[16];
        for(int i=0;i<16;i++){x[i]=(rnd()%1025)/1024.f;y[i]=(rnd()%1025)/1024.f;}
        const F t=_mm512_load_ps(x),v=_mm512_load_ps(y);
        for(unsigned type:{U8,I8,U16,I16})
            check(nine(mid,type,a,n,t-.5f,v-.5f),nine(mid,type,b,n,t-.5f,v-.5f),lane);
        F u1,v1,u2,v2;
        const F h1=sixteen<true>(mid,a,n,t,v,201.3f,u1,v1),h2=sixteen<true>(mid,b,n,t,v,201.3f,u2,v2);
        check(h1,h2,lane);check(u1,u2,lane);check(v1,v2,lane);
        check(sixteen<false>(mid,a,n,t,v,0.f,u1,v1),sixteen<false>(mid,b,n,t,v,0.f,u2,v2),lane);
    }
}
