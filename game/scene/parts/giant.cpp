// The clouds of Aurelia.
#define PART_GIANT
#include "terrain.hpp"
#include "aurelia.hpp"
namespace peri {
template void Aurelia::traverse<Aurelia::Outer>(V,F,V&,F&,Transfer*,const Transfer*,const Span*,int,bool)const;
}
