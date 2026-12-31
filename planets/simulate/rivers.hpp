// Rivers and slopes over a whole planet: rain runs down, cuts valleys, carries the rock away and lays it down on plains, in
// lakes and in the sea, while the crust rises, sinks and bends under the changing load. The rules: river_rules.hpp.
#pragma once
#include <map>
#include <string>
#include <vector>
#include "../state/world.hpp"
#include "river_rules.hpp"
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
struct ValleyRules { double gravity = 11.7, years = 10e6, country = 40'000, push = 2e-3; int steps = 100; double smooth = 0, widest = 1500; std::vector<river::Bed> beds = {}; };  // years, m, m/year; smooth: m, shapes finer than this are taken away first, so that water makes them all; widest: m, a region starts at cells of this size or more
struct Valley { std::vector<float> ground, water, loose, discharge, catchment; std::vector<uint32_t> receiver; };  // m, m, m, m3/s, m2, cell of the square
Valley valleys(const Grid& grid, Cell corner, int side_bits, const std::vector<float>& ground, const std::vector<uint8_t>& keep, const std::vector<float>& hardness, const std::vector<float>& runoff, const ValleyRules& rules, const std::vector<float>& start = {});

// A whole region from its big shape: valleys, floodplains, salt lakes and deltas, on a plain square of 2^side_bits cells a side, rows along x, y north.
// In: ground, keep (1: stays), hardness, buried (m of loose material), runoff, storm and thirst (m/year; storm: short floods from hills; thirst: what a lake loses to the air beyond its rain). Out: the same fields as above.
// stack (m, may be missing): the place of height 0 in the pile of rock beds; heights plus this tell which of the rules' `beds` lies there. solid (may be missing): 1 where the rock is the same at any depth.
// shift_e, shift_n (m, added to when they are there): the rock and the big shape of each place come from this far to the east and north.
// A square inside a larger one also has inflow (m3/year of water), inflow_load (m3/year of sand and mud) and inflow_area (m2) where rivers come in; its edge stays, and so does bed (m, 1e9 where none), the height of the larger one's main rivers. Between them the land is made anew, only its mean over `country` is kept.
// A piece that goes on from a coarser level has start and start_loose (its ground and loose) and start_shift_e, start_shift_n, all on the wider cells of that level, over the same window. Where another piece's land lies in the window, other is 1 and ground is that of the coarser level: it stays, as with keep, but the land bends over its border as if there were none.
// free (0 stays, above 0 is made anew): then ground with keep holds its height, but rivers and mud go on over it, the land close round it passes over into it, and rivers cut their way out of its hollows.
// A piece of a world has piece (whose land each cell is, by the wider cells of start) and the window says which number is its own and which pieces wait below it. The borders bend with the land; piece comes back as they lie now. Water crosses only into a piece below.
// start_piece, start_to (cell of the window that the water runs to) and start_flow (m3/s) on the cells of start draw the border: a river holds its valley open. A cell that is done belongs to the piece that did it.
// done (m, 1e9 where none): ground of the pieces above that is finished; it stays, and inflow is what comes from there.
// passing (m3/year), passing_load, passing_area: the same for rivers of other pieces that come into the strip that is worked out around a piece.
// Starts at wide cells and refines. Sea floor stays except where a river builds its delta.
using Fields = std::map<std::string, std::vector<float>>;
struct Window { int bits; double cell; const Grid* globe = nullptr; Cell corner{0, 0, 0}; bool whole = false; float piece = 0; std::vector<float> below = {}; };  // whole: all six faces, 2^bits cells wide each. Else 2^bits cells a side, m a cell. Without a globe a flat square with y to the north. On the globe the corner is a multiple of 2^(steps from wide to narrow cells); chance then belongs to the cell of the globe, so any window gives the same
void rivers(Fields& fields, const Window& window, const ValleyRules& rules);
}  // namespace cw
