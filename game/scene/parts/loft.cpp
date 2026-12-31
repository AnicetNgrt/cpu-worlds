// What floats over the ground: dust, mist, showers, meteors, polar light.
#define PART_LOFT
#include "terrain.hpp"
#include "ship.hpp"
#include "habitat-window.hpp"
#include "vents.hpp"
#include "aurelia.hpp"
#include "iris.hpp"
#include "ring-path.hpp"
#include "bounds.hpp"
#include "garden.hpp"
#include "caverns.hpp"
#include "outcrops.hpp"
#include "loft.hpp"
#include "meteor.hpp"
#include "valley.hpp"
#include "showers.hpp"
#include "aurora.hpp"
#include "parhelia.hpp"
namespace peri::geo {
#define FRAME(rooting,point) extern template void Frame::init<rooting,void,point>(int,double,double,double,const nursery::Roots*,int);
FRAME(false,false) FRAME(false,true) FRAME(true,true)
template void Frame::init<false,valley::Tributaries,false>(int,double,double,double,const nursery::Roots*,int);
}
