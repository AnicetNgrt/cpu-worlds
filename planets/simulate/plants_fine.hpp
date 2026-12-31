// The law of soil and plants on ground that is known step by step. Rules and sources: rules/pelagos.md, "Plants". On the whole globe, with fire and seeds that travel: simulate/plants.cpp.
#pragma once
#include <functional>
#include <vector>
#include "../world/piece.hpp"
#include "plants.hpp"
namespace cw {
namespace life {
// A window of cells and what is known of them; an empty field is not known. direction: from the middle of the world to a cell, for its latitude.
struct Land {
  int n = 0; float cell = 0; Sun sun; float year = 0;  // m; s
  std::function<float(size_t)> latitude;               // radians
  std::function<bool(size_t)> wanted;                  // cells to work out; the others are only looked at. None: all
  std::vector<float> ground, rain, warmth, swing, light, water, wet, shore, wash, loose, grain, worn, up, flow_e, flow_n, ice, snow, density;  // units of layers.def
};
struct Cover { std::vector<float> plant, cover, trees, height, health, age, soil, lichen, needles, shrubs; double land = 0, shares[KINDS] = {}; };  // land: cells that are neither water nor ice; shares: of the kinds on it, summed
Cover grow(const Land& l);
}  // namespace life
// In: ground, rain, warmth; and where they are there warmth_swing, sunlight, water, wetness, shore, wash, loose, grain, roundness, catchment, flow_e, flow_n, ice, snow, snow_density.
// Out: plant, cover, tree_cover, plant_height, plant_health, plant_age, soil, lichen, needle_share, shrub_share. A world without life gets nothing.
// Reach: 11 km, the way that seeds travel; 4 km on cells under 100 m, for sliding snow and the banks of great rivers.
void plants_fine(Piece& p, const Facts& f);
}  // namespace cw
