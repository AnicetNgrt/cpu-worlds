// Puts the river tree of a simulated planet into a stored tile, so that refine() can go on with it. For state/pack.cpp.
// Needs the fields receiver, discharge, catchment and ground. The simulation knows one height for a cell of kilometres: that of its stream. The average
// ground stands higher by the depth of the valley.
#pragma once
#include <bit>
#include "../simulate/river_rules.hpp"
#include "../state/world.hpp"
#include "refine.hpp"
namespace cw {
inline void add_streams(World& w, const std::vector<int64_t>& from, double gravity, Tile& t) {  // from: number of each cell of the tile in the world
  if (!w.has("receiver") || !w.has("discharge") || !w.has("catchment")) return;
  const Grid& g = w.grid; auto ground = w.field("ground"), receiver = w.field("receiver"), discharge = w.field("discharge");
  const bool hard = w.has("hardness"), rains = w.has("runoff"), wet = w.has("water"); const double cell = t.id.cell_size();
  for (int i = 0; i < AREA; i++) {
    const int64_t c = from[i], r = std::bit_cast<uint32_t>(receiver[c]), x = int64_t(t.id.x) * CELLS + i % SIDE - BORDER, y = int64_t(t.id.y) * CELLS + i / SIDE - BORDER;
    int k = 0; while (k < 8 && g.index(wrap(g.n, {t.id.face, x + Grid::DX[k], y + Grid::DY[k]})) != r) k++;  // along the axes of this tile, also beyond the edge of its face
    const float water = wet ? w.field("water")[c] : 0; if (r == c) k = 8;
    const Cell at = g.cell(c); const double runoff = std::max(rains ? double(w.field("runoff")[c]) : 1.0, 0.01), flow = std::max(double(discharge[c]) * river::YEAR, 1.0);
    double deep = 0; if (k < 8 && !(water > 0)) deep = stream_depth(std::max(0.0, double(ground[c] - ground[r]) / (length(g.point(c) - g.point(r)) * g.radius)), flow, hard ? w.field("hardness")[c] : 0.5, cell, runoff, gravity);
    t.set(L::drains_to, i, k); t.set(L::river_x, i, 0.4 * disturbance(101 + g.level, at.face, at.x, at.y)); t.set(L::river_y, i, 0.4 * disturbance(201 + g.level, at.face, at.x, at.y));
    t.set(L::river_height, i, ground[c] + water - t.base); t.set(L::ground, i, ground[c] + deep - t.base);
  }
}
}  // namespace cw
