#pragma once
// Beside the interface v9, only for trees that draw lamp points (PERI_CIV_POINTS=1): not part of tonight's common tree.
#include "civ-city.hpp"
namespace civcity {
inline namespace v9 {
// Lamp bodies smaller than about two pixels, as the engine draws stars: linear light, white = 1, to be ADDED. r.far: the land. bits: rays that meet the city first.
// back: metres to what the pixel shows now. late false: only lamps with that close behind them, before plants and air. late true: the others, after the air; metres: how far away they are.
bool points(const View& v,const Rays& r,int lanes,unsigned bits,const float back[],bool late,float add[3][most],float metres[most]);
}
}
