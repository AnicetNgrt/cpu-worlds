// The height of the ground at a point.
#define PART_BED
#include "heights.hpp"
namespace peri::geo {
#define BED(id,remote) template Bed planetSurface<false,id,remote,false>(const Frame&,V,F,F,F,const PressurePrefix*);
BED(-1,false) BED(0,false) BED(2,false) BED(3,false) BED(4,false)
BED(0,true) BED(2,true) BED(3,true) BED(4,true)
#define PRESSURE(id) template void pressurePair<id>(const Frame&,const PressureRay&,const PressureRay&,F&,F&);
PRESSURE(2) PRESSURE(3) PRESSURE(4)
}
