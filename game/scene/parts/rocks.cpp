// Ice, moon dust, lava, cut land, and the stones that lie on the ground.
#define PART_ROCKS
#include "terrain.hpp"
#include "vents.hpp"
#include "bounds.hpp"
#include "outcrops.hpp"
namespace peri::geo::igneous {
#define LAVA(only) template V lava<only>(const Frame&,const Intersection&,V,V,F,F,F,F,F,F,F,F,F,F,F,F,F,F,F,F,const Horizon*,F*,Ember*,F,F);
LAVA(false) LAVA(true)
}
namespace peri::geo::banquise {
template void draw<pelagic::Eclipse>(const Frame&,const View&,V,F,V&,F&,const pelagic::Eclipse*,float);
}
