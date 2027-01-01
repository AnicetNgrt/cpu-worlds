// Verify bounded weather-transform storage after visiting a whole world.
// Build with the same headers and flags as cloud_prefix.cpp.
#include <cmath>
#include <cstring>
#include <algorithm>
#include <cstdio>
#include "core.h"
#include "simd.hpp"
#include "daylight.hpp"
#include <atomic>
#include <memory>
#include <mutex>
#include <sched.h>
#include <stdexcept>
#include <string>
#include <vector>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
namespace peri {
#include "airbank.hpp"
#include "near-sky.hpp"
namespace pelagic {
#include "radial.hpp"
}
// Keep the meteorological input fixed while the sample path moves.
namespace nearsky { inline void condensed(I,double,F& low,F& high){low=high=F(1.f);} }
#include "near-sky-read.hpp"
}

using namespace peri;
using namespace peri::nearsky;
int main(){
    if(!nearsky::there()){std::fprintf(stderr,"Set PERI_NEAR_SKY to the worker volume.\n");return 2;}
    const Sky& s=sky();
    long long checked=0,bad=0,reused=0;
    // The full tour necessarily replaces entries in the per-thread
    // table. Every miss and hit must equal direct geometric evaluation.
    #pragma omp parallel reduction(+:checked,bad,reused)
    {
        auto& table=s.shelf();
        #pragma omp for schedule(static)
        for(int i=0;i<s.count();i++)for(int deck=0;deck<2;deck++){
            Piece expected;
            s.make(deck,i,expected);
            const auto& item=s.transform(table,deck,i);
            const auto& again=s.transform(table,deck,i);
            bad+=&item!=&again||std::memcmp(&item,&expected,sizeof(Piece))!=0;
            ++checked;
        }
        // Deliberately alias all the lanes of a packet to one slot.
        // Late loading of a row after the following lookup would duplicate
        // another cell's cloud, despite the transform itself being exact.
        #pragma omp for schedule(dynamic)
        for(int block=0;block<32;block++){
            alignas(64) int ids[16];
            int n=0;
            for(int i=0;i<s.count()&&n<16;i++){
                const auto& value=s.transform(table,block&1,i);
                if(&value==table.values+block)ids[n++]=i;
            }
            if(n!=16)continue;
            Round live(s,s.head.time);
            live.enter(_mm512_load_si512(ids),0xffff);
            const auto& q=live.at(block&1,0,0xffff);
            alignas(64) int kinds[16],turns[16];
            _mm512_store_si512(kinds,q.kind);_mm512_store_si512(turns,q.turn);
            for(int j=0;j<16;j++){
                Piece expected;
                s.make(block&1,ids[j],expected);
                for(int k=0;k<15;k++){
                    const auto* raw=reinterpret_cast<const char*>(&expected);
                    alignas(64) float lanes[16];
                    _mm512_store_ps(lanes,q.q[k].v);
                    if(k==6||k==7){
                        float value;
                        std::memcpy(&value,raw+4*k,4);
                        bad+=lanes[j]!=value;
                    }else bad+=std::memcmp(&lanes[j],raw+4*k,4)!=0;
                }
                bad+=kinds[j]!=int(expected.tag&15)||turns[j]!=int((expected.tag>>4)&15);
                ++reused;
            }
        }
    }
    std::printf("Checked %lld cell transforms, %lld forced packet collisions, %lld mismatches, %zu bytes per worker thread.\n",
                checked,reused,bad,sizeof(Sky::Shelf));
    return checked!=2ll*s.count()||bad||(!reused&&s.count()>int(64*Sky::Shelf::count));
}
