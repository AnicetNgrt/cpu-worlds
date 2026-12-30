// Clouds of a whole planet, from the moving air of climate.hpp. Fine sheets of water and heat ride on its winds: stirring draws them into
// fronts, spirals and streaks; where air is lifted and cools it fills up, and cloud appears at that height. Method: rules/pelagos.md.
#pragma once
#include "climate.hpp"
namespace cw {
struct CloudRules {
  double drop = 10e-6, crystal = 35e-6;  // m, radius of cloud drops and of ice crystals
  double uneven = 0.08;                  // vapour differs by this share inside one cell, so a cell can be partly cloudy
  double hold = 1.5 * 86400;             // s, how fast the sheets lean back to the coarse air
};
// Reads ground, water and the files `first` to `last` of weather(). Writes cloud_thick (optical thickness straight down), cloud_top (m), and for every tile of
// this level the air blocks <planet>/<level>/air-<face>-<x>-<y>-<number>.air (see state/air.hpp) at the last `keep` moments.
void clouds(World& world, const ClimateRules& climate, const CloudRules& rules, int first, int last, int keep);
inline std::string air_path(const World& world, int face, int64_t x, int64_t y, int number) {
  return std::filesystem::path(world.path("air")).replace_filename("air-" + std::to_string(face) + "-" + std::to_string(x) + "-" + std::to_string(y) + "-" + std::to_string(number) + ".air");
}
}  // namespace cw
