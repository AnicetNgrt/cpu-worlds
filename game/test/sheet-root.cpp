// Build with game.build.SCENE from game/scene plus -DPART_ALL -O1,
// -ffunction-sections -fdata-sections -Wl,--gc-sections. Run with
// the same game data and resolved environment as the drawing worker.
// Test the soil aperture against a zero-footprint ground ray.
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
    using namespace peri::geo;
    using std::abs;
    auto site=[](double x,double y,double z){
        Frame frame{};
        const double inv=1./std::sqrt(x*x+y*y+z*z);
        const double radius=planets[0][0]*1.e6;
        frame.up=Vec{float(x*inv),float(y*inv),float(z*inv)};
        frame.landSheet.init(radius*x*inv,radius*y*inv,radius*z*inv);
        landsheet::settle(frame.landSheet,frame.up);
        const auto layer=snow::deposit(frame);
        if(layer.known>0.f){
            const auto eye=frame.landSheet.at(V(0.f),F(0.f));
            V slope(0.f);
            const F h=eye.height<true>(slope)+float(frame.landSheet.own)-eye.lakes();
            const auto sample=landsheet::detail<true>(eye,frame.landSheet,V(0.f),V(frame.up),F(0.f),F(0.f),slope,h);
            assert(abs(layer.cover-sample.snow.v[0])<1.e-6f);
            assert(abs(layer.depth-sample.depth.v[0])<1.e-6f);
        }
        return layer;
    };
    // These are direction vectors of a test flight. They never enter
    // the layer, which is queried at arbitrary radial positions.
    const auto sample=site(8.648026743,-4.202354937,2.788236893);
    std::printf("measured snow, covered %.9g white %.9g depth %.9g m\n",sample.known,sample.cover,sample.depth);
    assert(sample.known>0.f&&sample.cover>0.f&&sample.depth>0.f);
    const auto revisit=site(8.648026743,-4.202354937,2.788236893);
    assert(revisit.known==sample.known&&revisit.cover==sample.cover&&revisit.depth==sample.depth);
    const snow::Deposit outside{},crossing{.5f},inside{1.f};
    assert(outside.blend(.25f,.75f)==.25f&&crossing.blend(.25f,.75f)==.5f&&inside.blend(.25f,.75f)==.75f);
    for(int layer=0;layer<=5;layer++){
        assert(Garden::snowExposure(0.f,layer)==1.f);
        assert(Garden::snowExposure(3.f,layer)==0.f);
    }
}
