// The stack of rock layers, from the bottom up. Which rock lies where follows from one field: bed_height, the height of the ground inside the stack.
#pragma once
#include <cstddef>
namespace cw::beds {
struct Unit { int rock; double thick, bed; };  // number in rocks.def; thickness of the whole unit and of one layer in it, both m
inline constexpr Unit STACK[] = {{3, 1e9, 40}, {4, 2600, 3}, {21, 500, 8}, {5, 1500, .4}, {10, 420, 2.5}, {7, 220, .25}, {8, 60, 1.5}, {7, 250, .25}, {6, 90, 1.5}, {7, 120, .25}, {8, 650, 1.8}, {7, 110, .3}, {8, 50, 1}, {7, 100, .3}, {6, 380, 1.2}, {7, 150, .2}, {8, 210, 1}, {7, 130, .2}, {6, 55, 2}, {7, 160, .2}, {6, 260, 2}, {7, 190, .25}, {6, 520, 1.5}, {9, 1e9, 2.5}};  // gneiss, schist, marble, slate, quartzite, shale, limestone ...
inline constexpr double BASE = -4600;  // the top of the gneiss, m under the foot of the quartzite, where bed_height is 0
// How a river feels each rock of rocks.def: shale gives way some 15 times as fast as quartzite.
inline constexpr double HARD[] = {.5, .95, .8, .85, .4, .3, .5, .06, .7, .4, 1., .75, .85, .7, .15, .6, .8, .35, .1, .08, .1, .45, .1, .04};
struct Bed { int rock; double thick; double hard() const { return HARD[rock]; } };
inline constexpr double OLD = BASE + 2600;  // below this the rock is older than the pile and stands on edge: the same at every depth, but another one some km on (field old_rock)
inline Bed at(double height, int old = 0) { double foot = BASE; if (old && height < OLD) return {old, old == 3 || old == 2 ? 40. : 3.}; if (height < foot) return {STACK[0].rock, STACK[0].bed}; size_t k = 1; while (height >= foot + STACK[k].thick) foot += STACK[k++].thick; return {STACK[k].rock, STACK[k].bed}; }
}  // namespace cw::beds
