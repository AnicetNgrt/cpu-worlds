// Ice, moon dust, lava, cut land, and the stones that lie on the ground.
#define PART_ROCKS
#include "terrain.hpp"
#include "vents.hpp"
#include "bounds.hpp"
#include "outcrops.hpp"
#include "ice-tiles.hpp"
namespace peri::geo::igneous {
#define LAVA(only) template V lava<only>(const Frame&,const Intersection&,V,V,F,F,F,F,F,F,F,F,F,F,F,F,F,F,F,F,const Horizon*,F*,Ember*,F,F);
LAVA(false) LAVA(true)
}
namespace peri::geo::banquise::tiles {
template bool Scene::covers<pelagic::Eclipse>(V,F,F,V&,F&,const pelagic::Eclipse*,float,Held&)const;
template void Scene::draw<pelagic::Eclipse>(V,F,V&,F&,const pelagic::Eclipse*,float,Held&)const;
}
