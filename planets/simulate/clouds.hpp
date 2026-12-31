// Clouds of a whole planet, from the moving air of climate.hpp. Fine sheets of water and heat ride on its winds: stirring draws them into
// fronts, spirals and streaks; where air is lifted and cools it fills up, and cloud appears at that height. Method: rules/pelagos.md.
#pragma once
#include "climate.hpp"
namespace cw {
struct CloudRules {
  double drop = 10e-6, crystal = 35e-6;  // m, radius of cloud drops and of ice crystals
  double uneven = 0.07;                  // vapour differs by this share inside one cell, so a cell can be partly cloudy
  double hold = 1.5 * 86400;             // s, how fast the sheets lean back to the coarse air
  std::vector<double> heights;           // m above the sea. When given, also the mean water between each two of them, small heaps included: drops_<k> and ice_<k> in g/m3, and rain in mm/h and the height where it is 0 C, as shower and thaw. And the DECKS
  std::function<void(int number, double second)> each = {};  // when given, it is called after every file, with the fields of that moment written, and no blocks are made
};
// Two decks of cloud over each cell, under and over 5 km above the sea: share of the cell under cloud, base and top in m above the sea, optical thickness of the cloudy part;
// wind to the east and north in m/s at the base and the top of the low deck and in the middle of the high one, rain in mm/h, the strongest step of heat from sheet to sheet in the lowest 4 km, in K, and the height in m above the sea over which it snows.
inline const std::vector<std::string> DECKS = {"low_cover", "low_base", "low_top", "low_thick", "high_cover", "high_base", "high_top", "high_thick", "base_east", "base_north", "top_east", "top_north", "high_east", "high_north", "deck_rain", "deck_lid", "deck_thaw"};
// Reads ground, water and the files `first` to `last` of weather(). Writes cloud_thick (optical thickness straight down), cloud_top (m), and for every tile of
// this level the air blocks <planet>/<level>/air-<face>-<x>-<y>-<number>.air (see state/air.hpp) at the last `keep` moments. Fields of kept moments end in _<number>.
// The sheets are kept as cloud_state. When they belong to the moment of file `first`, the next call goes on from them.
void clouds(World& world, const ClimateRules& climate, const CloudRules& rules, int first, int last, int keep);
double clouds_second(World& world);  // of the kept sheets, -1 without any
inline std::string air_path(const World& world, int face, int64_t x, int64_t y, int number) {
  return std::filesystem::path(world.path("air")).replace_filename("air-" + std::to_string(face) + "-" + std::to_string(x) + "-" + std::to_string(y) + "-" + std::to_string(number) + ".air");
}
}  // namespace cw
