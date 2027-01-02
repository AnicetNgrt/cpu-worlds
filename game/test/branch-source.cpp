// Build with game.build.SCENE from game/scene plus -DPART_ALL -O1,
// -ffunction-sections -fdata-sections -Wl,--gc-sections. Run with
// the same game data and resolved environment as the drawing worker.
// A stand's exact inheritance is visible in the individual terminals,
// the projected crown and the geometry used to cast a shadow.
#define PERI_ROOTS_ONLY 1
#include "core.h"
#include "terrain.hpp"
#include "habitat-window.hpp"
#include "aurelia.hpp"
#include "iris.hpp"
#include "ring-path.hpp"
#include "bounds.hpp"
#include "garden.hpp"
#include <filesystem>
#include <map>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <thread>
#include <atomic>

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
    auto g=std::make_unique<G>();
    unsigned checked=0,terminals=0;
    for(int k=0;k<G::Scaffold::models/Forms::perKind;k++){
        const int species=std::min(k,Forms::kinds-1);
        const uint8_t family=k>=Forms::kinds?geo::birch::line|geo::crownPopulation::ecotype:0;
        const float h=15.f;
        const float spread=h*Forms::meanSpread*G::Scaffold::breadth(species,family);
        const float type=(species&3)==0?.11f:(species&3)==2?.96f:.437f;
        const double root[3]={10.,9331.,double(1+k)};
        g->leafFamily=family;
        g->stress=.12f;
        // Hold the original stem seed and exact world address constant.
        // Every replacement habit requires its own live source and cache entry.
        G::TreeRange::Bough placed{};
        placed.branchKey=0x64421875u;placed.hue=.671f;placed.form=species;
        placed.up={0,1,0};placed.height=h;placed.girth=.233f;placed.amount=.527f;
        placed.spread=spread;placed.aridity=g->stress;placed.family=family;
        placed.pine=type<.266f;placed.fan=type>.81f;
        std::shared_ptr<const G::TreeKeep::Buds> first;
        std::shared_ptr<G::CrownKeep> start;
        for(int i=0;i<Forms::perKind;i++){
            placed.code=0x5cbd6u*Forms::perKind+i;
            const auto born=placed.source();
            auto actual=g->stillTree(root,born);
            assert(actual&&G::TreeKeep::find(root,born)==actual);
            bool mine=false;
            auto crown=G::CrownKeep::take(root,born,14,mine);
            assert(crown&&mine);
            G::CrownKeep::settle(crown,true);
            if(!i){first=actual;start=crown;}
            else assert(actual!=first&&crown!=start);
            Forms::Anatomy f;
            f.grow(species,i,family);
            int next=0;
            for(const auto& part:*actual){
                if(!part.code)continue;
                assert(next<f.tips);
                const auto& expected=f.atoms[next++];
                assert(expected.values==G::Sprays::brick(species,int(part.code&7u))->values);
                assert(std::abs(expected.radius-part.r/h)<1.e-6f);
                assert(std::abs(expected.height-part.h/h)<1.e-6f);
                terminals++;
            }
            assert(next==f.tips);
            assert(g->stillTree(root,born)==actual);
            assert(G::CrownKeep::take(root,born,14,mine)==crown&&!mine);
            auto taller=born;
            taller.spread*=1.125f;
            assert(!G::TreeKeep::find(root,taller));
            auto revised=g->stillTree(root,taller);
            assert(revised!=actual&&G::TreeKeep::find(root,born)==actual);
            assert(std::abs(revised->back().r/actual->back().r-1.125f)<1.e-6f);
            auto replaced=G::CrownKeep::take(root,taller,14,mine);
            assert(replaced&&mine&&replaced!=crown);
            G::CrownKeep::settle(replaced,true);
            assert(G::CrownKeep::take(root,born,14,mine)==crown&&!mine);
            checked++;
        }
    }
    std::printf("Matched %u projected and emitted crowns, %u terminal shapes, two independent caches\n",checked,terminals);
}
