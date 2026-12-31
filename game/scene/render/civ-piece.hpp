#pragma once
// What the weather (civ-settled.hpp) wants to know of the piece that a ray hit, in one number below 0: before the point its width in centimetres (the middle one of its three sizes, 1 to 9999)
// and 10000 for every half metre it lies behind the mouth of a hall in the rock (at most 31), after the point how far below the next edge above it the hit lies: u/(1+u) of the metres, .999 where no edge is near.
// A sill, a joint of storeys, a balcony or the eaves is such an edge. 0: nothing is known of it; the rock of a hall itself counts as a wide piece.
#include <algorithm>
#include <cmath>
namespace civ::piece {
template<class S> inline float mark(const S& what,double under,double into=0){      // what: a pointer to the piece, or what a town uses as one
    const bool known=what?true:false;if(!known&&!(into>0))return 0;double wide=9999;if(known){const auto& h=what->h;wide=200*(h.x+h.y+h.z-std::min({h.x,h.y,h.z})-std::max({h.x,h.y,h.z}));}
    return -float(std::clamp(std::floor(wide),1.,9999.)+10000*std::clamp(std::ceil(2*into),0.,31.)+(under<9?std::max(0.,under)/(1+std::max(0.,under)):.999));
}
}
