// Every supported material profile must fit its spatial skip envelope.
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
    const Sky& s=sky();
    if(!s.data)return 2;
    const int n=s.head.weather,w=n/4;
    long long checked=0,under=0,over=0,wrongDeck=0;
    float worstBelow=0,worstAbove=0,belowOwner=0,aboveOwner=0;
    #pragma omp parallel for collapse(2) reduction(+:checked,under,over,wrongDeck) reduction(max:worstBelow,worstAbove,belowOwner,aboveOwner) schedule(static)
    for(int f=0;f<6;f++)for(int y=0;y<n;y++)for(int x=0;x<n;x++){
        const auto& cell=s.place(f,x,y);
        for(int deck=0;deck<2;deck++){
            const int k=deck?cell.kind>>4:cell.kind&15;
            if(k==15||!s.head.kind[k].n)continue;
            const auto& kind=s.head.kind[k];
            const int span=std::max(1,kind.span);
            Piece q{};
            s.profile(q,f,deck,k,x/span*span+span/2,y/span*span+span/2,span);
            const float top=q.base+(float(kind.m)-s.inside[k])/q.rise;
            const float height=(s.first[k]<s.inside[k]&&!deck)?s.inside[k]/q.base:q.rise;
            const float base=std::max(0.f,q.base+(s.first[k]-s.inside[k])/height);
            // Any square touching the horizontal support may need this layer.
            for(int j=std::max(0,y-1)/4;j<=std::min(n-1,y+1)/4;j++)
                for(int i=std::max(0,x-1)/4;i<=std::min(n-1,x+1)/4;i++){
                    const int id=(f*w+j)*w+i;
                    const uint32_t room=s.room[id],layers=s.clearance[id];
                    const float below=(room&65535)*4.f-base*1.e6f;
                    const float above=top*1.e6f-(room>>16)*4.f;
                    const float limit=deck?(layers>>16)*4.f-base*1.e6f:top*1.e6f-(layers&65535)*4.f;
                    checked++;under+=below>.01f;over+=above>.01f;wrongDeck+=limit>.01f;
                    worstBelow=std::max(worstBelow,below);worstAbove=std::max(worstAbove,above);
                    if(i==x/4&&j==y/4){
                        belowOwner=std::max(belowOwner,below);
                        aboveOwner=std::max(aboveOwner,above);
                    }
                }
        }
    }
    std::printf("Verified %lld weather envelopes. Below %lld (%.2f m), above %lld (%.2f m), deck %lld, owner misses %.2f and %.2f m.\n",
        checked,under,worstBelow,over,worstAbove,wrongDeck,belowOwner,aboveOwner);
    return checked>0&&!under&&!over&&!wrongDeck?0:1;
}
