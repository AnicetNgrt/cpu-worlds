// Ice, moon dust, lava, and the stones that lie on the ground.
#define PART_ROCKS
#include "terrain.hpp"
#include "bounds.hpp"
#include "outcrops.hpp"
namespace peri::geo::igneous {
#define LAVA(only) template V lava<only>(const Frame&,const Intersection&,V,V,F,F,F,F,F,F,F,F,F,F,F,F,F,F,F,F,const Horizon*,F*,Ember*,F,F);
LAVA(false) LAVA(true)
}
