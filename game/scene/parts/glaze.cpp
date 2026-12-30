// Walls, windows and lamps of the older towns.
#define PART_GLAZE
#include "terrain.hpp"
#include "ship.hpp"
#include "station.hpp"
#include "civ-old.hpp"
#include "habitat-drydock.hpp"
#include "aurelia.hpp"
#include "catalogue.hpp"
#include "spacetime.hpp"
#include "orbit-map.hpp"
#include "iris.hpp"
#include "ring-path.hpp"
#include "bounds.hpp"
#include "garden.hpp"
#include "habitat.hpp"
#include "city-lights.hpp"
#include "ship-points.hpp"
#include "habitat-prime.hpp"
#include "spindle-view.hpp"
#include "habitat-skyline.hpp"
namespace peri::colonies::nursery {
#define TRACE(filtered,cover,projection) template Record Spray::trace<filtered,cover,projection>(Vec,float,V,V,F,F,F);
TRACE(false,false,false) TRACE(true,false,true) TRACE(true,true,false)
}
