// Plants and soil of a whole planet: seeds everywhere, then centuries of growth, competition and fire. plants <data> <level> [years]
#include "plants.hpp"
#include <cstdio>
#include <vector>
namespace cw {
using namespace life;
void plants(World& w, int years) {
  const Grid& g = w.grid; const int64_t n = g.cells; const float cell = float(1.5708 * g.radius / g.n); const Sun sun; constexpr int STEP = 5; constexpr float REACH = 11e3f;  // years; m a fire runs from where it starts
  const float reach = REACH / cell, fire = std::max(1.f, 1.1f * reach * reach); const bool single = reach > 1.2f;  // cells one fire takes. In larger cells fires are smaller than a cell: each burns its share every year
  auto maybe = [&](const char* name) { return w.has(name) ? w.field(name) : std::span<float>{}; };
  auto at = [](std::span<float> f, int64_t i, float other) { return f.empty() ? other : f[i]; };
  auto ground = w.field("ground"), warmth = w.field("warmth"), swing = w.field("warmth_swing"), rain = w.field("rain"), rain_swing = maybe("rain_swing"), sunlight = maybe("sunlight"), water = maybe("water"), ice = maybe("ice"), loose = maybe("loose"), up = maybe("catchment");
  std::vector<std::span<float>> months[2];
  if (rain_swing.empty()) for (int m = 1; m <= 12; m++) for (int k = 0; k < 2; k++) if (std::string f = (k ? "rain_" : "warmth_") + std::to_string(m); w.has(f)) months[k].push_back(w.field(f));
  auto season = [&](int64_t i) {  // the wave of a year in the rain, along the wave in the warmth
    if (!rain_swing.empty()) return rain_swing[i];
    if (months[0].size() < 12 || months[1].size() < 12) return 0.f;
    float mean = 1e-6f, wave[2][2] = {}; for (int m = 0; m < 12; m++) { mean += months[1][m][i] / 12; for (int k = 0; k < 2; k++) wave[k][0] += months[k][m][i] * std::cos(0.5235988f * m) / 6, wave[k][1] += months[k][m][i] * std::sin(0.5235988f * m) / 6; }
    return std::clamp((wave[0][0] * wave[1][0] + wave[0][1] * wave[1][1]) / (std::hypot(wave[0][0], wave[0][1]) + 1e-6f) / mean, -1.f, 1.f);
  };
  std::vector<Place> place(n); std::vector<Climate> climate(n); std::vector<Stand> stand(n); std::vector<float> fuel(n), age(n, 0.f); std::vector<uint8_t> burning(n), next(n);
  auto dry_land = [&](int64_t i) { return at(water, i, ground[i] < 0 ? 1.f : 0.f) < 0.3f && at(ice, i, 0) < 1; };
#pragma omp parallel for schedule(dynamic, 4096)
  for (int64_t i = 0; i < n; i++) {
    if (!dry_land(i)) continue;
    float steep = 0; bool shore = false; for (int k = 0; k < 8; k += 2) { int64_t j = g.neighbour(i, k); steep = std::max(steep, std::fabs(ground[j] - ground[i]) / cell); shore |= !dry_land(j) && ground[j] < 0; }
    float lat = float(Grid::latitude(g.middle(i))), valley = up.empty() ? 0 : step(0.1f * (std::log(2.f) * up[i] - std::log(cell * std::max(steep, 1e-4f))) - 0.5f, 0.2f, 1);  // water gathers where much land drains through gentle ground (Beven and Kirkby 1979)
    place[i] = {warmth[i], swing[i], rain[i], at(sunlight, i, 340 * std::cos(lat) * 0.55f), lat, at(loose, i, 1), steep, valley, shore && ground[i] < 2 ? 1.f : 0.f, season(i)};
    climate[i] = year(place[i], sun); for (float& s : stand[i].share) s = 0.02f;
  }
  // Weather is chaotic: a tiny difference at the start decides, years later, where lightning strikes. One chaotic map for each place.
  std::vector<uint32_t> sky(n); std::vector<float> front(n);
#pragma omp parallel for schedule(static)
  for (int64_t i = 0; i < n; i++) { Cell c = g.cell(i); sky[i] = uint32_t(int32_t(disturbance(61, c.face, c.x, c.y) * 0x1p31)); }
  double burnt = 0;
  for (int y = 0; y < years; y += STEP) {
    int64_t lit = 0; double part = 0;
#pragma omp parallel for schedule(dynamic, 4096) reduction(+ : lit, part)
    for (int64_t i = 0; i < n; i++) if (climate[i].used > 0) {
      const float rate = fire_rate(stand[i], climate[i]); live(stand[i], climate[i], STEP, single ? 0 : rate); age[i] += STEP;
      if (!single) { age[i] /= 1 + STEP * rate; if (y >= years / 2) part += rate * STEP * g.area(i); continue; }
      fuel[i] = std::min(1.f, fuel[i] + STEP * std::max(0.02f, 2 * rate));  // litter gathers again
      sky[i] = sky[i] * 1664525u + 1013904223u;
      float chance = STEP * rate / fire;
      front[i] = sky[i] * 0x1p-32f < chance && fuel[i] > 0.3f ? (burning[i] = 1, lit++, reach) : 0.f;
    }
    for (int pass = 0; pass <= int(reach) && lit; pass++) {
#pragma omp parallel for schedule(static)
      for (int64_t i = 0; i < n; i++) {
        next[i] = burning[i]; if (burning[i] || fuel[i] < 0.3f || climate[i].used <= 0) continue;
        V3 here = g.point(i); for (int k = 0; k < 8; k++) { int64_t j = g.neighbour(i, k); if (burning[j] && front[j] > 0) { float left = front[j] - float(length(g.point(j) - here) * g.radius / cell) / std::max(0.3f, 3 * std::sqrt(fire_rate(stand[i], climate[i])) * fuel[i]); if (left > 0 && (!next[i] || left > front[i])) next[i] = 1, front[i] = left; } }
      }
      burning.swap(next);
    }
    double area = part;
#pragma omp parallel for schedule(static) reduction(+ : area)
    for (int64_t i = 0; i < n; i++) if (burning[i]) { for (int k = 0; k < KINDS; k++) stand[i].share[k] *= 1 - KIND_LIST[k].burns; age[i] = fuel[i] = 0; burning[i] = 0; if (y >= years / 2) area += g.area(i); }
    burnt += area;
  }
  const char* names[] = {"plant", "cover", "plant_height", "plant_health", "plant_age", "soil", "lichen", "wetness", "tree_cover"}; std::span<float> out[9]; for (int k = 0; k < 9; k++) out[k] = w.field(names[k]);
  double land = 0, area[16] = {};
#pragma omp parallel for schedule(static) reduction(+ : land, area[:16])
  for (int64_t i = 0; i < n; i++) {
    if (climate[i].used <= 0) { for (int k = 0; k < 9; k++) if (k != 7) out[k][i] = k == 2 ? -6.f : 0.f; continue; }
    const Climate& c = climate[i]; const Place& p = place[i]; Seen s = seen(stand[i], c, age[i]); Community id = name(stand[i], c, p); double a = g.area(i); land += a; area[id] += a;
    out[0][i] = float(id); out[1][i] = s.cover; out[8][i] = s.trees; out[2][i] = std::log2(std::max(s.height, 0.016f)); out[3][i] = s.health; out[4][i] = std::log2(std::max(age[i], 1.f)); out[5][i] = humus(stand[i], c, p, age[i]);
    out[6][i] = step(c.used, 0.15f, 0.7f) * (1 - std::exp(-age[i] / 120)) * step(p.warmth, 250, 262);  // crusts on rock grow a millimetre a year or less and need damp air
    out[7][i] = std::max(p.wetness, std::clamp(0.08f + 0.6f * c.used * step(c.spare, -200, 900), 0.f, 1.f));
  }
  static const char* const NAMES[] = {
#define PLANT(number, name) #name,
#include "../state/plants.def"
#undef PLANT
  };
  printf("plants: %.3g million km2 of land; %.1f%% burns in a year\n", land / 1e12, 100 * burnt / (land * (years - years / 2)));
  for (int k = 0; k < 16; k++) if (area[k] > 0) printf("  %-17s %5.1f%%\n", NAMES[k], 100 * area[k] / land);
}
}  // namespace cw
int main(int argc, char** argv) {
  if (argc < 3) return fprintf(stderr, "usage: plants <data> <level> [years]\n"), 2;
  cw::World w(argv[1], cw::PELAGOS, atoi(argv[2])); for (const char* f : {"ground", "warmth", "warmth_swing", "rain"}) if (!w.has(f)) return fprintf(stderr, "missing %s\n", w.path(f).c_str()), 1;
  cw::plants(w, argc > 3 ? atoi(argv[3]) : 600);
}
