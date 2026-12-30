// Soil and plants of a square of land, from its own layers. live_plants <folder with the layers> <latitude> <longitude> <cells> <cell in m>
// Reads ground, rain, warmth, and if there: warmth_swing, sunlight, water, wetness, loose, grain, catchment, flow_e, flow_n, snow, ice. Plain rows, .f32 or as in layers.def.
// Writes plant, cover, tree_cover, plant_height, plant_health, plant_age, soil, lichen, needle_share, shrub_share as .u8.
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>
#include "../simulate/plants.hpp"
#include "frame.hpp"
#include "squares.hpp"
using namespace cw;
namespace {
struct Packing { const char* name; const char* as; double scale, offset; };
constexpr Packing PACKING[] = {
#define LAYER(number, name, stored, scale, offset, unit, meaning) {#name, #stored, scale, offset},
#include "../state/layers.def"
#undef LAYER
};
const Packing& packing(const std::string& name) { for (const Packing& p : PACKING) if (name == p.name) return p; throw std::runtime_error("no such layer: " + name); }
std::vector<float> read(const std::string& folder, const std::string& name, size_t cells, bool must) {
  std::vector<float> out; const Packing& p = packing(name);
  auto take = [&]<class T>(T, const char* type, double scale, double offset) {
    std::ifstream f(folder + "/" + name + "." + type, std::ios::binary); if (!f || !out.empty()) return;
    std::vector<T> raw(cells); if (!f.read(reinterpret_cast<char*>(raw.data()), std::streamsize(cells * sizeof(T)))) throw std::runtime_error(name + ": too short");
    out.resize(cells); for (size_t i = 0; i < cells; i++) out[i] = float(raw[i] * scale + offset);
  };
  take(float{}, "f32", 1, 0); take(uint8_t{}, "u8", p.scale, p.offset); take(uint16_t{}, "u16", p.scale, p.offset);
  if (must && out.empty()) throw std::runtime_error(folder + " has no " + name);
  return out;
}
void write(const std::string& folder, const std::string& name, const std::vector<float>& v) {
  const Packing& p = packing(name); std::vector<uint8_t> raw(v.size()); for (size_t i = 0; i < v.size(); i++) raw[i] = uint8_t(std::clamp(std::lround((v[i] - p.offset) / p.scale), 0L, 255L));
  std::ofstream(folder + "/" + name + ".u8", std::ios::binary).write(reinterpret_cast<const char*>(raw.data()), std::streamsize(raw.size()));
}
}  // namespace
int main(int argc, char** argv) try {
  if (argc < 6) return 2;
  using namespace life; const std::string folder = argv[1]; const int n = atoi(argv[4]); const double cell = atof(argv[5]); const live::Square square = live::square(atof(argv[2]), atof(argv[3]), n, cell); const size_t all = size_t(n) * n;
  auto get = [&](const char* name, bool must = false) { return read(folder, name, all, must); };
  const auto ground = get("ground", true), rain = get("rain", true), warmth = get("warmth", true), swing = get("warmth_swing"), light = get("sunlight"), water = get("water"), wet = get("wetness"), loose = get("loose"), grain = get("grain"), up = get("catchment"), flow_e = get("flow_e"), flow_n = get("flow_n"), snow = get("snow"), ice = get("ice");
  auto at = [](const std::vector<float>& f, size_t i, float other) { return f.empty() ? other : f[i]; };
  const ClimateRules rules = live::climate_rules(); const Sun sun{float(rules.tilt * M_PI / 180), float(rules.year / 86400), float(rules.pressure)};
  constexpr int LAYERS = 10; std::vector<float> out[LAYERS]; for (auto& v : out) v.assign(all, 0); double sums[KINDS + 3] = {0};
#pragma omp parallel for schedule(dynamic, 8) reduction(+ : sums)
  for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
    const size_t i = size_t(y) * n + x, l = i - (x > 0), r = i + (x + 1 < n), a = y ? i - n : i, b = y + 1 < n ? i + n : i;
    if (at(water, i, ground[i] < 0 ? 1.f : 0.f) > 0.3f || at(ice, i, 0) > 1) continue;
    double p[3]; square.point(x, y, p); const V3 d = unit(V3{p[0], p[1], p[2]});
    const float slope = float(std::hypot((ground[r] - ground[l]) / (cell * std::max<size_t>(1, r - l)), (ground[b] - ground[a]) / (cell * std::max<size_t>(1, (b - a) / n))));
    const float gather = up.empty() ? 0 : step(0.1f * (std::log(2.f) * up[i] - std::log(float(cell) * std::max(slope, 1e-4f))) - 0.5f, 0.2f, 1);  // water gathers where much land drains through gentle ground (Beven and Kirkby 1979)
    // Where nothing was laid down, rock itself rots into about a metre of soil if the slope lets it lie.
    const float depth = std::max(at(loose, i, 0), 1.1f * (1 - step(slope, 0.35f, 1.1f))), coarse = grain.empty() ? 0.f : step(grain[i], -3.5f, -1.f);  // sand from 0.09 mm, all sand at half a millimetre
    const float latitude = float(Grid::latitude(live::from_game(d)));
    // A cell is not even: ridges are dry and thin of soil, hollows gather both. Five such parts make edges that thin out as real ones do.
    static constexpr float PART[5] = {0.1f, 0.23f, 0.34f, 0.23f, 0.1f}, AWAY[5] = {-1.6f, -0.7f, 0, 0.7f, 1.6f}; const float uneven = float(0.05 * std::log2(cell / 4));
    // Beside a river roots drink what it carries, up to a fifth of it, over a strip that widens with the river. Elsewhere there is only the rain.
    const float river = flow_e.empty() ? 0 : float(std::hypot(flow_e[i], flow_n[i]) * cell), strip = flow_e.empty() ? 1 : std::min(1.f, float((60 + 120 * std::sqrt(river)) / cell)); float wetter = 1;
    Stand mean{}; Climate usual{}; Place at_mean{}; float sum[7] = {0};
    for (int part = 0; part < 5; part++) {
      const float more = std::exp(uneven * AWAY[part]); wetter -= PART[part]; const float beside = std::clamp((strip - wetter) / PART[part], 0.f, 1.f), supply = flow_e.empty() ? 1e9f : beside * 0.2f * river * float(rules.year / (cell * cell * strip)) * 1000;
      // Sand and gravel keep 40% of the water that loam keeps for roots (FAO), so it works like less depth.
      const Place place{warmth[i], at(swing, i, 8), rain[i] * more, at(light, i, 220), latitude, depth * more * more * (1 - 0.6f * coarse), slope, std::min(1.f, std::max(at(wet, i, 0), gather) * more), 0, 0, supply};
      Climate c = year(place, sun); const float buried = step(at(snow, i, 0), 0.3f, 1.5f); for (float& g : c.growth) g *= 1 - buried;
      const Stand s = settled(c); const float rate = fire_rate(s, c), age = std::min(200.f, 1 / std::max(rate, 1e-3f)); const Seen v = seen(s, c, age);
      const float values[7] = {v.cover, v.trees, std::log2(std::max(v.height, 0.02f)), v.health, std::log2(std::max(age, 1.f)), humus(s, c, place, age), step(c.used, 0.15f, 0.7f) * (1 - std::exp(-age / 120)) * step(warmth[i], 250, 262)};
      for (int k = 0; k < 7; k++) sum[k] += PART[part] * values[k]; for (int k = 0; k < KINDS; k++) mean.share[k] += PART[part] * s.share[k];
      if (part == 2) usual = c, at_mean = place;
    }
    const auto& m = mean.share; const float leaves = m[birch] + m[broad] + m[evergreen] + 0.45f * m[dry_tree], shrubs = m[hard_shrub] + m[cold_shrub] + m[desert_bush], blades = m[cool_grass] + m[hot_grass] + m[moss];
    const float values[LAYERS] = {float(name(mean, usual, at_mean)), sum[0], sum[1], sum[2], sum[3], sum[4], sum[5], sum[6], m[needle] / std::max(1e-4f, m[needle] + leaves), shrubs / std::max(1e-4f, shrubs + blades)};
    for (int k = 0; k < LAYERS; k++) out[k][i] = values[k];
    const Stand& s = mean; const struct { float cover, trees; } v{sum[0], sum[1]};
    for (int k = 0; k < KINDS; k++) sums[k] += s.share[k];
    sums[KINDS] += 1; sums[KINDS + 1] += v.cover; sums[KINDS + 2] += v.trees;
  }
  const char* names[LAYERS] = {"plant", "cover", "tree_cover", "plant_height", "plant_health", "plant_age", "soil", "lichen", "needle_share", "shrub_share"}; for (int k = 0; k < LAYERS; k++) write(folder, names[k], out[k]);
  printf("dry land %.0f km2, covered %.2f, under trees %.2f:", sums[KINDS] * cell * cell / 1e6, sums[KINDS + 1] / std::max(1., sums[KINDS]), sums[KINDS + 2] / std::max(1., sums[KINDS])); for (int k = 0; k < KINDS; k++) printf(" %s %.2f", KIND_LIST[k].name, sums[k] / std::max(1., sums[KINDS])); printf("\n");
} catch (const std::exception& e) { fprintf(stderr, "%s\n", e.what()); return 1; }
