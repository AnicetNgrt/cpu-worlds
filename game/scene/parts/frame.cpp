// The ground under the eye, in double precision, and the tables that all ground shares.
#define PART_FRAME
#include "terrain.hpp"
namespace peri::geo {
#define FRAME(rooting,point) template void Frame::init<rooting,void,point>(int,double,double,double,const nursery::Roots*,int);
FRAME(false,false) FRAME(false,true) FRAME(true,true)
}
namespace peri::geo::terrestrial {
template Column sample<false>(V,const climate::Air&,const ecology::Field&,const province::Groundwater&,bool,const BedWater*);
template Column sample<true>(V,const climate::Air&,const ecology::Field&,const province::Groundwater&,bool,const BedWater*);
}
template double peri::geo::hydro::datum<false>(double,double,double);
template double peri::geo::hydro::datum<true>(double,double,double);
