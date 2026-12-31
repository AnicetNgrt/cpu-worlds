// Aurelia: its clouds, its rings and what flies in them. The space round the black hole.
#define PART_GIANT
#include "terrain.hpp"
#include "aurelia.hpp"
#include "catalogue.hpp"
#include "spacetime.hpp"
#include "star-raster.hpp"
#include "orbit-map.hpp"
#include "ring-path.hpp"
#include "bounds.hpp"
#include "debris.hpp"
#include "sleet.hpp"
#include "kestrel.hpp"
namespace peri {
template void Aurelia::traverse<Aurelia::Outer>(V,F,V&,F&,Transfer*,const Transfer*,const Span*,int,bool)const;
template V gr::Observer::trace<false,false>(const Maps&,V,F,V,gr::BeamPlate::Pixel*,const gr::IntegratedDisk*,F*)const;
}
