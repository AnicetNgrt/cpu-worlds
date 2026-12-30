// Time of look() on one core, on spots that differ from pixel to pixel. Also prints the colour of a few well-known grounds.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "material.hpp"
using namespace cw::material;
int main() {
  std::vector<Spot> spots(256); std::vector<Look> looks(256);
  auto chance = [] { return float(rand()) / float(RAND_MAX); };
  for (auto& s : spots) for (int i = 0; i < LANES; i++) {
    s = i ? s : Spot{};
    s.pixel[i] = 0.002f; s.nz[i] = s.uz[i] = 1; s.x[i] = rand(); s.y[i] = rand(); s.z[i] = rand(); s.rock[i] = rand() % 24; s.plant[i] = rand() % 16; s.surface_age[i] = 20 * chance();
    s.loose[i] = chance() * 0.1f; s.grain[i] = chance() * 14 - 5; s.sorting[i] = chance(); s.roundness[i] = chance(); s.soil[i] = chance(); s.wetness[i] = chance(); s.snow[i] = chance() * 0.03f;
    s.snow_age[i] = 60 * chance(); s.warmth[i] = 250 + 50 * chance(); s.rain[i] = 1500 * chance(); s.cover[i] = chance(); s.plant_health[i] = chance(); s.lichen[i] = chance(); s.heat[i] = 1800 * chance();
  }
  double best = 1e9;
  for (int round = 0; round < 200; round++) {
    auto t = std::chrono::steady_clock::now();
    for (int k = 0; k < 20; k++) for (size_t i = 0; i < spots.size(); i++) { look(spots[i], looks[i]); asm volatile("" : : "r"(looks.data()) : "memory"); }
    best = std::min(best, std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - t).count() / (20. * double(spots.size()) * LANES));
  }
  printf("%.2f ns per pixel\n", best);
  auto show = [](const char* name, auto set) {
    Spot s{}; s.pixel += 1.f; s.nz += 1; s.uz += 1; s.warmth += 285; set(s); Look l; look(s, l);
    printf("%-28s %.3f %.3f %.3f  rough %.2f  slope %.3f  mirror %.3f  through %.2f %.2f %.2f  glow %.3g %.3g\n", name, l.red[0], l.green[0], l.blue[0], l.roughness[0], l.slope_variance[0], l.mirror[0], l.through_red[0], l.through_green[0], l.through_blue[0], l.glow_red[0], l.glow_green[0]);
  };
  show("fresh granite", [](Spot& s) { s.rock += 1; });
  show("old granite, rain", [](Spot& s) { s.rock += 1; s.surface_age += 15; s.rain += 900; s.lichen += 0.3f; });
  show("old basalt, desert", [](Spot& s) { s.rock += 2; s.surface_age += 17; s.rain += 30; s.warmth += 10; });
  auto sand = [](Spot& s) { s.rock += 6; s.loose += 5; s.grain -= 2; s.sorting += 0.9f; s.surface_age += 5; };
  show("dune sand", sand); show("wet beach sand", [&](Spot& s) { sand(s); s.wetness += 0.8f; }); show("red desert sand", [&](Spot& s) { sand(s); s.surface_age += 12; s.warmth += 13; s.rain += 100; });
  show("black beach", [](Spot& s) { s.rock += 2; s.loose += 5; s.grain -= 1; s.sorting += 0.9f; });
  auto soil = [](Spot& s) { s.rock += 7; s.loose += 1; s.soil += 0.3f; s.grain -= 5; s.sorting += 0.4f; s.surface_age += 13; s.rain += 800; };
  show("garden soil", soil); show("wet garden soil", [&](Spot& s) { soil(s); s.wetness += 0.8f; }); show("grass", [&](Spot& s) { soil(s); s.plant += 5; s.cover += 0.95f; s.plant_health += 1; });
  show("spruce wood", [&](Spot& s) { soil(s); s.plant += 2; s.cover += 0.95f; s.plant_health += 1; });
  show("new snow", [](Spot& s) { s.rock += 1; s.snow += 0.5f; s.warmth -= 20; }); show("old wet snow", [](Spot& s) { s.rock += 1; s.snow += 0.5f; s.snow_age += 60; s.warmth -= 12; s.snow_density += 400; });
  show("glacier ice", [](Spot& s) { s.rock += 1; s.ice += 100; s.surface_age += 12; }); show("moon", [](Spot& s) { s.rock += 17; s.loose += 5; s.grain -= 4; s.sorting += 0.3f; s.dust += 0.05f; s.cause += 3; });
  show("lava 1400 K", [](Spot& s) { s.rock += 2; s.melt += 1; s.heat += 1400; }); show("sulphur", [](Spot& s) { s.rock += 2; s.sulphur += 1; s.cause += 2; });
}
