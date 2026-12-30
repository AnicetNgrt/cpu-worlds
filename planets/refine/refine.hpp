// The step from a tile to one of its four children, twice as fine. Same input, same output, on every machine.
// quarter_x, quarter_y: which child, 0 or 1. The child's border is exact when the parent's border is.
#pragma once
#include "../state/tile.hpp"
namespace cw {
Tile refine(const Tile& parent, int quarter_x, int quarter_y);
}
