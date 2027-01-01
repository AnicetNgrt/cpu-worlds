// Build with game.build.SCENE from game/scene plus -DPART_ALL -O1,
// -ffunction-sections -fdata-sections -Wl,--gc-sections. Run with
// the same game data and resolved environment as the drawing worker.
// A projected address belongs to the source root, including the heights
// of the land sheet and the raised terraces published by towns.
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
    using Garden=geo::Garden;
    using Zone=Garden::TreeRange::Inhabited;
    using View=Garden::StandOptics;
    constexpr double R=View::R;
    auto garden=std::make_unique<Garden>();
    assert(R==peri::civ::RADIUS[0]);
    unsigned count=0;
    for(int face=0;face<6;face++){
        const int axis=face/2,d=face%2?1:-1;
        for(int s=0;s<257;s++){
            auto zone=Zone{};
            const double site=geo::Frame::surfaceFloor(0)+
                (geo::Frame::surfaceCeiling-geo::Frame::surfaceFloor(0))*s/256.;
            assert(zone.touches(R+site,0.));
            const double extra=geo::Frame::surfaceCeiling+32.*(1+s);
            assert(!zone.touches(R+extra,0.)||extra<=geo::Frame::surfaceCeiling+geo::tallestTree);
            zone.include(R+extra,.75);
            assert(zone.touches(R+extra+geo::tallestTree,0.));
            assert(!zone.above(float(extra+geo::tallestTree),0.f));
            for(double altitude:{site,extra}){
                for(int i=0;i<3;i++)garden->view.nearEye[i]=i==axis?d*(R+altitude)*1.e-6:0.;
                View::Context context(*garden);
                assert(context.axis==axis&&context.sign==d);
                View::Address address;
                address.project(context,V(0.f));
                for(int i=0;i<View::Address::lanes;i++){
                    assert(address.x[i]==0&&address.y[i]==0&&address.index[i]==0);
                    count++;
                }
                View::Strip strip;
                strip.resolve(context,{0.f,0.f,0.f},{0.f,0.f,0.f},1,1.f);
                for(int i=0;i<View::Strip::lanes;i++){
                    assert(strip.x[i]==0&&strip.y[i]==0&&strip.u[i]==0&&strip.v[i]==0);
                    count++;
                }
            }
        }
    }
    std::printf("%u root addresses on all faces, including extensions beyond the ground\n",count);
}
