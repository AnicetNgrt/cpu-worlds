// The step from a tile to one of its four children, twice as fine. Same input, same output, on every machine.
// quarter_x, quarter_y: which child, 0 or 1. The child's border is exact when the parent's border is.
#pragma once
#include "../state/tile.hpp"
namespace cw {
Tile refine(const Tile& parent, int quarter_x, int quarter_y);

// For the makers of stored tiles. A tile gets valleys and streams when it has drains_to, catchment, river_x, river_y and river_height.
// A big simulation knows one height for a cell. This is how far the bed of its stream lies under that average, in m: a V-shaped valley
// whose sides creep down as fast as the stream cuts. slope: of the stream. flow: m3/year. cell: m. runoff: m/year. gravity: m/s2.
double stream_depth(double slope, double flow, double hardness, double cell, double runoff, double gravity);
}
