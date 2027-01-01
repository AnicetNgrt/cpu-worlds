// Build with game.build.SCENE from game/scene plus -DPART_ALL -O1,
// -ffunction-sections -fdata-sections -Wl,--gc-sections. Run with
// the same game data and resolved environment as the drawing worker.
// Alter all legacy optical records. A saved seed is the only input a
// regenerated projection may inherit from the previous representation.
#include "core.h"
#include "terrain.hpp"
#include "habitat-window.hpp"
#include "aurelia.hpp"
#include "iris.hpp"
#include "ring-path.hpp"
#include "bounds.hpp"
#include "garden.hpp"
#include <cassert>
#include <chrono>
#include <cstdio>

// The native unit fixture runs a wilderness patch without the optional
// city dynamic library. Full-frame tests keep the published city index.
namespace civcity {
bool ready(){return false;}
bool placeAt(int,int&,double(&)[3],double&){return false;}
}
using namespace peri;
using G=peri::geo::Garden;
using Forms=G::CrownForms;


int main(){
    using namespace peri;
    using namespace peri::cover;
    const auto& map=cover::active;
    if(!map.head){std::fprintf(stderr,"Supply the Pelagos inventory to run this check.\n");return 2;}
    assert(map.current&&map.projected()&&map.grouped()&&map.heath());
    const auto* stock=reinterpret_cast<const Parent*>(map.head+1);
    const auto* live=map.roots;
    assert(live!=stock&&live==map.current.get());
    constexpr int n=cover::size,lanes=sizeof(F)/sizeof(float);
    for(size_t i=0;i<size_t(n)*n;i++)assert(live[i].seed==stock[i].seed);
    std::vector<uint8_t> regional(size_t(n)*n);
    for(const auto p:geo::newland::rootCells())regional[p.x+p.y*n]=1;
    unsigned checked=0;
    for(int y=0;y<n;y+=37)for(int x=0;x<n;x+=lanes*9){
        Index block[lanes];
        Parent unlit[lanes],bright[lanes],a[lanes],b[lanes];
        for(int k=0;k<lanes;k++){
            block[k]={x+k,y};
            unlit[k]=bright[k]=stock[y*n+x+k];
            for(unsigned j=0;j<species;j++){
                unlit[k].color[j]={{0,0,0}};
                bright[k].color[j]={{255,255,255}};
            }
            unlit[k].reserve=0;
            bright[k].reserve=255;
        }
        geo::newland::rootsAt<true>(block,lanes,a,nullptr,nullptr,unlit);
        geo::newland::rootsAt<true>(block,lanes,b,nullptr,nullptr,bright);
        for(int k=0;k<lanes;k++){
            assert(!std::memcmp(a+k,b+k,sizeof(Parent)));
            if(!regional[y*n+x+k])assert(!std::memcmp(a+k,live+y*n+x+k,sizeof(Parent)));
            checked++;
        }
    }
    const auto& mip=cover::orbit();
    for(int i=1;i<bits;i++){
        const int pitch=n>>i,side=pitch/2;
        const auto& in=mip.mip[i-1];
        const auto& out=mip.mip[i];
        for(int y=0;y<side;y+=23)for(int x=0;x<side;x+=13){
            const int a=2*(y*pitch+x);
            auto avg=footprint::mean(in.get(a),in.get(a+1),in.get(a+pitch),in.get(a+pitch+1));
            const auto v=out.get(y*side+x);
            for(unsigned j=0;j<4;j++){
                assert(avg.area[j]==v.area[j]);
                assert(avg.power[j]==v.power[j]);
                assert(avg.crown[j]==v.crown[j]);
            }
        }
    }
    std::printf("%d root addresses, %u optical substitutions, %d levels passed.\n",n*n,checked,bits);
}
