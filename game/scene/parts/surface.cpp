// The material of the ground at a point.
#define PART_SURFACE
#include "heights.hpp"
namespace peri::geo {
#define SURFACE(id,remote) template Surface planetSurface<true,id,remote,false>(const Frame&,V,F,F,F,const PressurePrefix*);
SURFACE(-1,false) SURFACE(0,false) SURFACE(2,false) SURFACE(3,false) SURFACE(4,false)
SURFACE(0,true) SURFACE(2,true) SURFACE(3,true) SURFACE(4,true)
}
