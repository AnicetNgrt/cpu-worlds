#pragma once
// What belongs to the planet is not painted by the town. PERI_CIV_NATURE=1: no moss, film or lichen colour of our own, and every soil (joints, trodden
// paths, dug beds, dirt on a square) is the same ground as outside the town. PERI_CIV_GROUND="r g b": the bare soil of this place as the planet draws it,
// measured, until the scene can be asked point by point; soil() is the only place that has to change then.
#include "../../structure/skin.hpp"
#include <cstdio>
#include <cstdlib>
namespace civ::nature {
inline bool on(){static const bool v=[]{const char* e=std::getenv("PERI_CIV_NATURE");return e&&*e=='1';}();return v;}
inline double grown(){return on()?0.:1.;}                             // share of our own green that stays
inline const P* measured(){static const P* v=[]()->const P*{const char* e=on()?std::getenv("PERI_CIV_GROUND"):nullptr;static P c;return e&&std::sscanf(e,"%lf %lf %lf",&c.x,&c.y,&c.z)==3&&c.x>0&&c.x<1&&c.y>0&&c.y<1&&c.z>0&&c.z<1?&c:nullptr;}();return v;}
inline P soil(P own){const P* m=measured();return m?*m:own;}
}
