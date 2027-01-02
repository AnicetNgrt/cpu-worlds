// Build with game.build.SCENE from game/scene plus -DPART_ALL -O1,
// -ffunction-sections -fdata-sections -Wl,--gc-sections. Run with
// the same game data and resolved environment as the drawing worker.
// A block on the old bed must not exclude shoots or restore a stone
// normal through a new landform. Exercise both real survey paths.
#define PERI_ROOTS_ONLY 1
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
int main(){
    using namespace peri;
    constexpr double x=-2.1623114656466456;
    constexpr double y=-4.9534446344188225;
    constexpr double z= 8.422824235576563;
    geo::Frame eye{};
    eye.init(0,x,y,z);
    int covered=0,buried=0,ordinary=0;
    for(int row=0;row<64;++row)for(int col=0;col<64;++col){
        const double a=x+(row-32)*.421e-6,b=y+(col-32)*.417e-6;
        geo::Frame site{};
        site.atSite(0,a,b,z);
        assert(site.islandShare>=0.f&&site.islandShare<=1.f);
        if(site.islandShare==1.f){
            ++covered;
            if(site.layers[10].origin>.05f)++buried;
            assert(site.inheritedBlock()==0.f);
        }
        geo::Frame control{};
        control.atSite(0,-7.6957571749461735+(row-32)*.421e-6,.753033521597585+(col-32)*.417e-6,6.355427328305468);
        if(control.islandShare==0.f){
            ++ordinary;
            assert(control.inheritedBlock()==control.layers[10].origin);
        }
    }
    assert(covered>0&&buried>0&&ordinary>0);
    int observed=0;
    for(float width:{.001f,.015625f,.0625f,.25f,.5f,1.f}){
        for(int row=0;row<32;row++){
            F dx;
            for(int i=0;i<16;++i)dx.v[i]=(i-8)*.25f;
            V p(dx,F((row-16)*.25f),0.f);
            p=p-V(eye.up)*dot(p,V(eye.up));
            const auto bed=geo::planetSurface<true,0>(eye,p,F(17.f),F(width));
            for(int i=0;i<16;++i){
                if(bed.islet.v[i]<1.f)continue;
                assert(bed.standing.v[i]==0.f);
                assert(bed.foldWide.x.v[i]==0.f&&bed.foldWide.y.v[i]==0.f&&bed.foldWide.z.v[i]==0.f);
                assert(bed.foldWorn.x.v[i]==0.f&&bed.foldWorn.y.v[i]==0.f&&bed.foldWorn.z.v[i]==0.f);
                ++observed;
            }
        }
    }
    assert(observed>0);
    std::printf("Island sites %d, original blocks %d, mainland %d, projected samples %d\n",
                covered,buried,ordinary,observed);
}
