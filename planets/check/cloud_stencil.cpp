// Compare the compact four-corner table with complete material transforms.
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
// Rank inputs are indexed by the weather cell, independently of
// which corner supplies the physical transform. cloud_transforms
// checks their four-corner stencil on the entire bordered grid.
static bool sameTransform(const Piece& p,const Piece& q){
    return !std::memcmp(&p,&q,offsetof(Piece,tag))&&((p.tag^q.tag)&~0x3f00u)==0;
}
int main(){
    const Sky& s=sky();
    if(!s.data)return 2;
    const int row=s.line(),n=s.head.weather;
    long long checked=0,different=0,merged=0,geometry=0,edges=0;
    #pragma omp parallel for schedule(dynamic) reduction(+:checked,different,merged,geometry,edges)
    for(int line=0;line<6*(n+1);line++){
        const int f=line/(n+1),y=line%(n+1);
        for(int deck=0;deck<2;deck++){
            std::vector<Piece> p(2*row);
            const int start=(f*row+y)*row;
            for(int i=0;i<2*row;i++)s.make(deck,start+i,p[i]);
            for(int x=0;x<=n;x++){
                const unsigned tab=s.stencil[start+x];
                if(x==0||y==0||x==n||y==n){
                    ++edges;
                    different+=tab!=255u;
                    continue;
                }
                const bool combined=(tab>>(24+deck))&1u;
                const int index=deck*4;
                for(int direction=0;direction<4;direction++){
                    unsigned expected=0,measured=0;
                    for(int k=0;k<4;k++){
                        const auto& q=p[x+(k&1)+(k>>1)*row];
                        const bool movedX=(direction^k)&1,movedY=(direction^k)&2;
                        if(q.rise>0.f&&!(movedX&&(q.tag&TileSupport::across(k)))&&
                           !(movedY&&(q.tag&TileSupport::down(k))))expected|=1u<<k;
                        const unsigned bit=1u<<(index+k);
                        if((tab&bit)&&!(movedX&&(tab&(bit<<8)))&&
                           !(movedY&&(tab&(bit<<16))))measured|=1u<<k;
                        if(!direction&&combined&&k){
                            ++merged;
                            geometry+=!sameTransform(p[x],q);
                        }
                    }
                    ++checked;
                    if(combined)different+=expected!=(1u<<direction)||measured!=1u;
                    else different+=measured!=expected;
                }
            }
        }
    }
    std::printf("Corners %lld, cube edges %lld, merged owners %lld, bad masks %lld, changed charts %lld.\n",
                checked,edges,merged,different,geometry);
    return checked>0&&edges>0&&different==0&&geometry==0?0:1;
}
