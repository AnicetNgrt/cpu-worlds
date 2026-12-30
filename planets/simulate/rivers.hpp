// Rivers and slopes over a whole planet: rain runs down, cuts valleys, carries the rock away and lays it down on plains, in
// lakes and in the sea, while the crust rises, sinks and bends under the changing load. The rules: river_rules.hpp.
#pragma once
#include <vector>
#include "../state/world.hpp"
namespace cw {
struct RiverRules { double gravity = 11.7, years = 30e6; };
// In: ground_start, uplift, hardness, runoff. Out: ground, water, receiver, discharge, catchment, flow_e, flow_n, loose, grain,
// roundness, sorting, sediment, wetness, surface_age, cause, cause2, cause_share. Starts on a coarse grid and refines it up to
// the level of the world. Prints how much was moved and where it went.
void rivers(World& world, const RiverRules& rules);

// The same rules on a square piece of land that exists already, such as that of the live game: real ridges and valleys, while the
// country stays. The plates push wherever the land, averaged over `country`, stands lower than it did, but not faster than `push`.
// Sea, cells with `keep` and the edge of the square do not move; water that reaches them is gone. All arrays run over the
// cells of the square, 2^side_bits a side, `corner` first, rows along x; it may reach over the edges of its face, not round a corner of
// the cube. ground: m above the sea. runoff: m/year. start: an earlier result to go on from, or empty.
struct ValleyRules { double gravity = 11.7, years = 10e6, country = 40'000, push = 2e-3; int steps = 100; };  // years, m, m/year
struct Valley { std::vector<float> ground, water, loose, discharge, catchment; std::vector<uint32_t> receiver; };  // m, m, m, m3/s, m2, cell of the square
Valley valleys(const Grid& grid, Cell corner, int side_bits, const std::vector<float>& ground, const std::vector<uint8_t>& keep, const std::vector<float>& hardness, const std::vector<float>& runoff, const ValleyRules& rules, const std::vector<float>& start = {});
}  // namespace cw
