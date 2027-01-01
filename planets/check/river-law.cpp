// Scalar checks for the same channel law that the renderer and land contact use.
// c++ -std=c++17 -O2 planets/check/river-law.cpp -o /tmp/river-law && /tmp/river-law
#include <algorithm>
#include <cassert>
#include <cmath>
#include <type_traits>

namespace {
struct F;
inline double fade(double t) {
    t=std::clamp(t,0.,1.);
    return t*t*(3.-2.*t);
}
#include "../../game/scene/render/river-law.hpp"
}

int main() {
    using namespace law;
    // Same supply on flat and steep ground. An existing stream runs on
    // across a plain even when its water would not start a new channel.
    Basin plain,steep;
    plain.route(1.,40.,.005);
    steep.route(1.,40.,.03);
    assert(plain.channel==0. && steep.channel==1.);
    for(int i=0;i<100;i++) {
        steep.route(.75,40.,0.);
        assert(steep.channel==1.);
    }
    Basin right=steep,left=plain;
    left.join(steep);
    right.join(plain);
    assert(left.rain==77. && right.rain==left.rain);
    assert(left.channel==right.channel && right.channel==1.);
    assert(section(40.,0.,left).open==40.);
    assert(section(40.,0.,plain).open==1.);
    // Additional catchment cannot shrink the section. The tide widens
    // the mouth without creating or consuming the river's supply.
    for(double q=14.;q<1.e6;q*=1.07) {
        double previous=0.;
        for(double rain=q;rain<128.*q;rain*=1.1) {
            const Basin source{rain,1.};
            auto inland=section(q,80.,source),mouth=section(q,0.,source);
            assert(previous<=inland.width && inland.width<=mouth.width && mouth.width<=1.);
            assert(inland.discharge>0. && inland.discharge<=1.);
            assert(inland.discharge==mouth.discharge && mouth.open==q);
            previous=inland.width;
        }
    }
    // A 160 m reach leaves a low bank for a submarine receiver.
    // Deepening the sea cannot supply the energy to start a channel.
    for(double offshore : {0.,.5,2.,20.,200.}) {
        const double bank=.4,drop=bank+offshore,grade=incisionGrade(drop/160.,drop,bank);
        assert(std::abs(grade-bank/160.)<1.e-14);
        Basin beach,river=steep;
        beach.route(1.,220.,grade);
        river.route(1.,220.,grade);
        assert(section(220.,0.,beach).open==1.);
        assert(section(220.,0.,river).open==220.);
    }
    // A real fall still cuts its own channel, even at the shore.
    Basin cliff;
    cliff.route(1.,220.,incisionGrade(12./160.,12.,4.));
    assert(cliff.channel==1.);
    assert(incisionGrade(.01,1.,2.)==.01);
    assert(incisionGrade(1.e-9,0.,0.)==1.e-9);
    assert(incisionGrade(.01,1.,0.)==0.);
    // A steepening reach opens from the same section that entered
    // it. The next reach gets the entire cut even on level ground.
    Basin incoming{300.,.08},bend;
    bend.join(incoming);
    bend.route(1.,180.,.02);
    const auto arriving=section(180.,1.,incoming),enter=section(180.,1.,bend.inlet()),leave=section(180.,1.,bend);
    assert(arriving.open==enter.open && enter.open<17. && leave.open==180.);
    assert(enter.width==leave.width && enter.discharge==leave.discharge);
    Basin flat;
    flat.join(bend);
    flat.route(1.,180.,0.);
    assert(section(180.,0.,flat.inlet()).open==leave.open);
    assert(section(180.,0.,flat).open==leave.open);
    // Geometry-only fallbacks keep the existing channel at both ends.
    assert(section(180.,0.,Basin{180.,1.}.inlet()).open==180.);
    // A vanishing gradient must not shrink the routed catchment.
    Basin tributary;
    for(int i=0;i<1000;i++) {
        auto previous=tributary;
        tributary.route(1.,i+1.,i<500 ? .001*i/64. : 0.);
        assert(tributary.channel>=previous.channel && tributary.channel<=1.);
        assert(tributary.rain==i+1.);
    }
    assert(tributary.channel==1.);
}
