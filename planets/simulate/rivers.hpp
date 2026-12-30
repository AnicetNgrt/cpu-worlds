// Rivers and slopes over a whole planet: rain runs down, cuts valleys, carries the rock away and lays it down on plains, in
// lakes and in the sea, while the crust rises, sinks and bends under the changing load. The rules: river_rules.hpp.
#pragma once
#include "../state/world.hpp"
namespace cw {
struct RiverRules { double gravity = 11.7, years = 30e6; };
// In: ground_start, uplift, hardness, runoff. Out: ground, water, receiver, discharge, catchment, flow_e, flow_n, loose, grain,
// roundness, sorting, sediment, wetness, surface_age, cause, cause2, cause_share. Starts on a coarse grid and refines it up to
// the level of the world. Prints how much was moved and where it went.
void rivers(World& world, const RiverRules& rules);
}  // namespace cw
