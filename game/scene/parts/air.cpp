// Air, haze and clouds.
#define PART_AIR
#include "terrain.hpp"
#include "aurelia.hpp"
#include "catalogue.hpp"
#include "spacetime.hpp"
#include "orbit-map.hpp"
#include "iris.hpp"
namespace peri {
#define CONDENSED(frost) template void Weather::condensed<frost>(V,F,F,F,V&,F&,F&,F,F,bool,bool)const;
CONDENSED(true) CONDENSED(false)
#define COLUMN(direct,separate,terminal,focus) template void pelagic::Medium::column<direct,separate,terminal,focus>(V,F,F,F,V&,F&,F&,Flux*,F,F,F,int,F)const;
COLUMN(false,false,false,false) COLUMN(true,false,false,false) COLUMN(false,false,true,false) COLUMN(false,false,false,true)
#define PARCEL(anchored,extinction) template pelagic::Medium::Parcel pelagic::Medium::parcel<anchored,extinction>(V,F,F,F,const Motion&,const Guide*)const;
PARCEL(false,false) PARCEL(false,true) PARCEL(true,false) PARCEL(true,true)
template F radiometry::visibility<0>(V,F,V,double,const pelagic::Eclipse*);
template F radiometry::visibility<3>(V,F,V,double,const pelagic::Eclipse*);
template F radiometry::visibility<4>(V,F,V,double,const pelagic::Eclipse*);
}
