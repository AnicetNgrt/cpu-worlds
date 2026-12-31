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
