// Build with game.build.SCENE from game/scene plus -DPART_ALL -O1,
// -ffunction-sections -fdata-sections -Wl,--gc-sections. Run with
// the same game data and resolved environment as the drawing worker.
// Exercise the same emitter as planting, not a copied distribution.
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

int main(){
    using namespace peri;
    using namespace geo::bladeSense;
    using Garden=geo::Garden;
    using Crown=Garden::Sprays;
    using std::abs;
    // The branch code can occur in two physically distinct families.
    // Building the second tree must not mutate the first crown.
    using Forms=Garden::CrownForms;
    const auto birchFamily=std::uint8_t(geo::birch::line|geo::crownPopulation::ecotype);
    const auto form=geo::birch::form();
    const auto* native=Forms::pick(form,3u,0);
    const auto* local=Forms::pick(form,3u,birchFamily);
    assert(native!=local&&native->values!=local->values);
    assert(Forms::pick(form,3u,0)==native);
    assert(Forms::pick(form,3u,birchFamily)==local);
    assert(std::memcmp(native->values,local->values,bladeBank::words*sizeof(uint32_t))!=0);
    assert(Garden::terminalSpan(0)!=Garden::terminalSpan(birchFamily));
    const auto now=std::chrono::steady_clock::now();
    for(int form=0;form<int(std::size(Crown::shape));form++){
        const auto& base=observe(form);
        Inventory partial;
        const Vec dye{.77f,1.15f,.63f};
        const auto bare=partial.close(form).at(.756f,dye);
        assert(bare.rms.x==0.f&&bare.rms.y==0.f&&bare.rms.z==0.f);
        partial.shoot(form,0);
        const auto one=partial.close(form).at(.756f,dye);
        assert(partial.mass>0.);
        const auto mass=partial.mass;
        for(int i=1;i<Crown::variants;i++)partial.shoot(form,i);
        assert(partial.mass>mass);
        const auto sum=partial.close(form);
        const auto evolved=sum.at(.756f,dye);
        assert(one.rms.y!=evolved.rms.y||one.rms.x!=evolved.rms.x);
        assert(base.at(.756f,dye).rms.y==evolved.rms.y);
        assert(evolved.rms.z>0.f&&evolved.rms.y>0.f&&evolved.rms.x>0.f);
        const auto altered=base.at(.756f,{1.f,.23f,.25f});
        assert(altered.rms.y<evolved.rms.y);
        const auto again=observe(form).at(.756f,dye);
        assert(evolved.rms.x==again.rms.x&&evolved.rms.y==again.rms.y&&evolved.rms.z==again.rms.z);
        assert(base.branch.sky>0.f&&base.branch.sky<=1.f&&base.branch.pole>=0.f&&base.branch.pole<=1.f);
        assert(base.branch.mean>0.f&&std::isfinite(base.branch.linear)&&std::isfinite(base.branch.square));
        for(int a=0;a<3;a++)for(int b=0;b<3;b++){
            const float tint=a*.5f,v=b*.5f;
            const auto response=base.at(tint,{v,v,v});
            const auto energy=base.tissue[a][b].second;
            assert(abs(response.rms.x*response.rms.x-energy.x)<1.e-6f);
            assert(abs(response.rms.y*response.rms.y-energy.y)<1.e-6f);
            assert(abs(response.rms.z*response.rms.z-energy.z)<1.e-6f);
        }
        const auto fresh=paint(form,.5f,0.f,0);
        const auto dry=paint(form,.5f,1.f,0);
        const auto& b=base.branch;
        std::printf("form %d visible %.6g fresh %.3f %.3f %.3f dry %.3f %.3f %.3f sky %.3f pole %.3f direct %.3f %.3f %.3f\n",
                    form,partial.mass,fresh.x,fresh.y,fresh.z,dry.x,dry.y,dry.z,b.sky,b.pole,b.mean,b.linear,b.square);
    }
    std::printf("all shoots and a second independent inventory in %.6f seconds\n",
                std::chrono::duration<double>(std::chrono::steady_clock::now()-now).count());
}
