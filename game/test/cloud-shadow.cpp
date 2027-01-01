// On an AVX-512 build VM at the repository root:
// c++ -std=c++17 -O3 -march=x86-64-v4 -ffp-contract=off game/test/cloud-shadow.cpp -o /tmp/cloud-shadow && /tmp/cloud-shadow
#ifdef NDEBUG
#error Enable assertions for this test
#endif
#include "../scene/core.h"
#include "../scene/render/simd.hpp"
#include <cassert>
#include <random>
namespace peri::nearsky {
#include "../scene/render/cloud-shadow.hpp"
}

using namespace peri;
int main(){
    std::mt19937 rng(37);
    uint8_t data[77*1024];
    for(auto& x:data)x=uint8_t(rng());
    // Each dimension can wrap independently. Change one address term
    // at a time, including in the last lane, which must keep its own taps.
    for(int trial=0;trial<4096;trial++){
        const Mask live=trial%3?Mask(0xffff):Mask(rng());
        alignas(64) int base[16],dx[16],dy[16],dz[16];
        F u,v,w;
        for(int i=0;i<16;i++){
            base[i]=77*256+3*(trial%25);
            dx[i]=(trial&1)?-7:1;
            dy[i]=(trial&2)?-56:8;
            dz[i]=64;
            if(i==trial%16){
                switch((trial/16)%6){
                    case 1:base[i]+=3;break;
                    case 2:dx[i]=-15;break;
                    case 3:dy[i]=-240;break;
                    case 4:dz[i]=256;break;
                    case 5:if(!(live>>i&1))base[i]=1<<30;break;
                }
            }
            u.v[i]=(rng()%257)/256.f;
            v.v[i]=(rng()%257)/256.f;
            w.v[i]=(rng()%257)/256.f;
        }
        const F got=nearsky::shadowLoss(data,_mm512_load_si512(base),_mm512_load_si512(dx),
            _mm512_load_si512(dy),_mm512_load_si512(dz),u,v,w,live);
        for(int i=0;i<16;i++){
            float expected=0;
            if(live>>i&1)for(int k=0;k<8;k++){
                const int step=(k&1?dx[i]:0)+(k&2?dy[i]:0)+(k&4?dz[i]:0);
                float t=data[base[i]+77*step]*(1.f/255.f);
                t*=t;t*=t;t*=t;
                const float weight=(k&1?u.v[i]:1.f-u.v[i])*(k&2?v.v[i]:1.f-v.v[i])*(k&4?w.v[i]:1.f-w.v[i]);
                expected+=weight*(1.f-t);
            }
            assert(got.v[i]==expected);
        }
    }
    assert(all(nearsky::shadowLoss(nullptr,ivec(0),ivec(1),ivec(8),ivec(64),0,0,0,0)<1.f));
}
