// Build with game.build.SCENE from game/scene plus -DPART_ALL -O1,
// -ffunction-sections -fdata-sections -Wl,--gc-sections. Run with
// the same game data and resolved environment as the drawing worker.
// Terminal crown projection and retained volume.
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
    using Stand=geo::Garden::Sward;
    auto now=[](){return std::chrono::steady_clock::now();};
    const auto t0=now();
    for(int k=0;k<Stand::variants;k++){
        Stand plant{};
        plant.grow(k);
        const auto frac=plant.field.projected,alpha=plant.field.packing;
        std::printf("form %2d culms %4d projected %.6f packing %.6f\n",k,plant.count,frac,alpha);
        assert(frac>0.f&&alpha>0.f);
        int n=plant.count;
        plant.count=n/2;
        plant.observe();
        assert(plant.field.projected<frac&&plant.field.packing<alpha);
        plant.count=0;
        plant.observe();
        assert(plant.field.projected==0.f&&plant.field.packing==0.f);
        plant.count=n;
        plant.observe();
        assert(plant.field.projected==frac&&plant.field.packing==alpha);
    }
    const auto t1=now();
    std::printf("all crown round trips %.5g s\n",std::chrono::duration<double>(t1-t0).count());
}
