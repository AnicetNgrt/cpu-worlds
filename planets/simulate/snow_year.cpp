// The snow of each month on the land of one level: snow_year <planet> <data> <level>
// Reads ground and twelve months of warmth and rain at that level. Writes snow_1 to snow_12, mm of water, and snow_share_1 to snow_share_12, the part of the ground it covers.
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "../world/facts.hpp"
#include "../state/world.hpp"
#include "snow_year.hpp"
using namespace cw;
int main(int argc, char** argv) {
  if (argc != 4) return fprintf(stderr, "usage: snow_year <planet> <data> <level>\n"), 2;
  int planet = 0; while (planet < PLANETS && std::string(argv[1]) != NAME[planet]) planet++;
  if (planet == PLANETS || !facts(Planet(planet)).rains()) return fprintf(stderr, "%s has no rain\n", argv[1]), 2;
  const Facts& f = facts(Planet(planet)); World w(argv[2], Planet(planet), atoi(argv[3])); const auto ground = w.field("ground");
  std::vector<std::span<float>> warmth, rain, lies, share; for (int m = 1; m <= 12; m++) { const std::string s = std::to_string(m); warmth.push_back(w.field("warmth_" + s)); rain.push_back(w.field("rain_" + s)); lies.push_back(w.field("snow_" + s)); share.push_back(w.field("snow_share_" + s)); }
#pragma omp parallel for schedule(static)
  for (int64_t c = 0; c < w.grid.cells; c++) {
    double t[12], r[12], level[12]; for (size_t m = 0; m < 12; m++) t[m] = warmth[m][size_t(c)] - f.liquid.freezes, r[m] = rain[m][size_t(c)], level[m] = 1;
    const SnowYear s = ground[size_t(c)] > 0 ? snow_year(t, r, level, f.year) : SnowYear{};
    for (size_t m = 0; m < 12; m++) lies[m][size_t(c)] = float(s.lies[m]), share[m][size_t(c)] = float(s.share[m]);
  }
}
