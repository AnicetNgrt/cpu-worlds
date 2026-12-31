// The surface of the sea and of rivers.
#define PART_WATER
#include "terrain.hpp"
namespace peri::geo::littoral {
template Offshore swellOpen<false,false,false>(const Frame&,V,V,V,F,F,F,const Anchorage*,const SeaParcel::Wind*,const F*);
}
