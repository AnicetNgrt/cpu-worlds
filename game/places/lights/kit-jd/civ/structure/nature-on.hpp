#pragma once
// PERI_CIV_NATURE=1: what belongs to the planet is neither painted nor built by us. Read once.
#include <cstdlib>
namespace civ::nature {
inline bool on(){static const bool v=[]{const char* e=std::getenv("PERI_CIV_NATURE");return e&&*e=='1';}();return v;}
inline double grown(){return on()?0.:1.;}                             // share of our own green that stays
// PERI_CIV_NEWHOUSES=1: damp stone, old marks and the things of a square lose our own moss and lichen too. Off: they keep it, as in the program that is live.
inline double grownToo(){static const double v=[]{const char* e=std::getenv("PERI_CIV_NEWHOUSES");return e&&*e=='1'?grown():1.;}();return v;}
}
