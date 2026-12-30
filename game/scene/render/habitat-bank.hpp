#pragma once
#include "plate-store.hpp"
namespace peri::harbor {
// The foundation is a cut-and-fill shelf. Skip trees at their actual
// roots in both near and far stand generation, and in pilot collision.
// Values correspond to server/habitat-coast.mjs, survey lot 4.
inline bool cleared(const double* dir){
    if(std::abs(dir[0]+.5952848253336052)>.00021||!plates::pelagos().bed)return false;
    constexpr double r=10007790.;
    double x=r*(-.7651284953298113*dir[0]-.6299742284498497*dir[1]-.1330821442694533*dir[2]);
    if(x<=-1070.||x>=686.||std::abs(dir[1]-.6133398817011537)>.00021)return false;
    double z=r*(-.24538614949071244*dir[0]+.4763891906874371*dir[1]-.8442979193592096*dir[2]);
    return z>-742.&&z<211.&&std::abs(dir[2]-.5190858948597564)<.00021;
}
}
