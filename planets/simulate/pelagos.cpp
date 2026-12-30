// Builds whole Pelagos in nature's order: plates, then air and rain, then rivers, and air and rivers again until the land settles.
// Usage: pelagos <data> <level> [most rounds]. Goes on with the crust it finds. Rain shapes the mountains and mountains shape the rain.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "climate.hpp"
#include "crust.hpp"
#include "rivers.hpp"
using namespace cw;
int main(int argc, char** argv) {
  if (argc < 3) return fprintf(stderr, "usage: pelagos <data> <level> [most rounds]\n"), 2;
  World w(argv[1], PELAGOS, atoi(argv[2])); const int most = argc > 3 ? atoi(argv[3]) : 4;
  auto minutes = [t = std::chrono::steady_clock::now()] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count() / 60; };
  if (!w.has("ground_start")) crust(w, {}), printf("crust done after %.1f minutes\n", minutes());
  auto start = w.field("ground_start"), ground = w.field("ground"), water = w.field("water"), rain = w.field("runoff");
  for (int64_t i = 0; i < w.grid.cells; i++) ground[i] = start[i], water[i] = std::max(0.f, -start[i]);
  climate(w, {}, 21, 3); printf("first climate after %.1f minutes\n", minutes());
  for (int round = 1; round <= most; round++) {
    std::vector<float> before(ground.begin(), ground.end()), wet(rain.begin(), rain.end());
    rivers(w, {});
    climate(w, {}, 21, 1, round == most);
    double moved = 0, high = 0, wetter = 0, all = 0;
    for (int64_t i = 0; i < w.grid.cells; i++) if (ground[i] > 0) { double a = w.grid.area(i); moved += a * std::fabs(ground[i] - before[i]), high += a * ground[i], wetter += a * std::fabs(rain[i] - wet[i]), all += a * rain[i]; }
    printf("round %d after %.1f minutes: land differs by %.1f%% of its height from the round before, runoff by %.1f%%\n", round, minutes(), 100 * moved / high, 100 * wetter / all); fflush(stdout);
  }
}
