// Where each tree stands. Seeds fall, trees grow, shade each other, thin out and die for as long as the place was left alone, up to 175 years.
// Every step reads only nearby trees, so a square asked for alone holds the same trees, bit for bit, as inside a larger one.
#pragma once
#include <functional>
#include "tree.hpp"
namespace cw::plants {
inline constexpr int STAND_LEVEL = 15;     // a seed place for each cell of this level, 1.87 m on Pelagos
inline constexpr float PLACE = 1.873f;     // m
inline constexpr int GROUP = 64;           // the cover is right over squares of this many places, 120 m
struct Land { uint8_t community = 2; float trees = 0.8f, height = 20, age = 200, wetness = 0.4f; };  // from the layers plant, tree_cover, plant_height, plant_age, wetness
enum Life : uint8_t { ALIVE, SNAG, LOG };  // living, dead and standing, fallen
struct Stem {
  float x, y; uint8_t kind; Life life;     // places from the first corner; number in species.def
  float height, crown, trunk, years, crowd;  // m, radius in m, radius in m, years of growth or since death, 0 free to 1 closed in
  uint32_t seed; Site site() const { return {height, crowd}; }
};
// Trees that stand on places x0 .. x0+n-1, y0 .. y0+n-1 of a cube face. x0, y0 and n are multiples of GROUP.
std::vector<Stem> stand(uint64_t seed, int face, int64_t x0, int64_t y0, int n, const std::function<Land(int64_t x, int64_t y)>& land);
float tallest(int kind);  // m, of a species
}  // namespace cw::plants
