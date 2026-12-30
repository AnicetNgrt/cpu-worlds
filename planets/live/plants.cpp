// Soil and plants of a square of land, from its own layers. live_plants <folder with the layers> <latitude> <longitude> <cells> <cell in m> [the same five of a wider square ...]
// A layer that the square does not have comes from the first wider one that has it; warmth then follows the finer ground.
// Reads ground, rain, warmth, and if there: warmth_swing, sunlight, water, wetness, loose, grain, roundness, catchment, flow_e, flow_n, ice, snow, snow_density, shore, wash. Plain rows, .f32 or as in layers.def.
// Writes plant, cover, tree_cover, plant_height, plant_health, plant_age, soil, lichen, needle_share, shrub_share as .u8.
#include <cstdio>
#include <cstring>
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
// A layer of a wider square at the cells of this one, straight between its cells.
std::vector<float> wider(const std::string& from, const live::Square& wide, const char* name, const live::Square& square, const std::string& folder) {
  const size_t many = size_t(wide.n) * wide.n, all = size_t(square.n) * square.n; const std::vector<float> f = read(from, name, many, false); if (f.empty()) return {};
  const bool lapse = !std::strcmp(name, "warmth"); const float whole = !std::strncmp(name, "flow_", 5) ? float(wide.cell / square.cell) : 1.f;  // water through a whole cell
  const std::vector<float> high = lapse ? read(from, "ground", many, true) : std::vector<float>(), low = lapse ? read(folder, "ground", all, true) : std::vector<float>(); std::vector<float> out(all);
#pragma omp parallel for
  for (int y = 0; y < square.n; y++) for (int x = 0; x < square.n; x++) {
    double p[3], u = 0, v = 0; square.point(x, y, p); for (int k = 0; k < 3; k++) u += p[k] * wide.e[k], v += p[k] * wide.f[k];
    const double a = std::clamp(u / wide.cell + 0.5 * wide.n - 0.5, 0., wide.n - 1.001), b = std::clamp(v / wide.cell + 0.5 * wide.n - 0.5, 0., wide.n - 1.001); const size_t i = size_t(b) * wide.n + size_t(a); const float s = float(a - std::floor(a)), t = float(b - std::floor(b));
    auto mean = [&](const std::vector<float>& q) { return (1 - t) * ((1 - s) * q[i] + s * q[i + 1]) + t * ((1 - s) * q[i + wide.n] + s * q[i + wide.n + 1]); };
    const size_t o = size_t(y) * square.n + x; out[o] = whole * mean(f); if (lapse) out[o] += 0.0055f * (std::max(0.f, mean(high)) - std::max(0.f, low[o]));  // K for a metre
  }
  return out;
}
}  // namespace
int main(int argc, char** argv) try {
  if (argc < 6) return 2;
  using namespace life; const std::string folder = argv[1]; const int n = atoi(argv[4]); const double cell = atof(argv[5]); const live::Square square = live::square(atof(argv[2]), atof(argv[3]), n, cell); const size_t all = size_t(n) * n;
  auto get = [&](const char* name, bool must = false) {
    std::vector<float> own = read(folder, name, all, false);
    for (int k = 6; own.empty() && k + 4 < argc; k += 5) own = wider(argv[k], live::square(atof(argv[k + 1]), atof(argv[k + 2]), atoi(argv[k + 3]), atof(argv[k + 4])), name, square, folder);
    if (must && own.empty()) throw std::runtime_error(folder + " has no " + name);
    return own;
  };
  const auto ground = get("ground", true), rain = get("rain", true), warmth = get("warmth", true), swing = get("warmth_swing"), light = get("sunlight"), water = get("water"), wet = get("wetness"), shore = get("shore"), wash = get("wash"), loose = get("loose"), grain = get("grain"), worn = get("roundness"), up = get("catchment"), flow_e = get("flow_e"), flow_n = get("flow_n"), ice = get("ice"), snow = get("snow"), density = get("snow_density");
  auto at = [](const std::vector<float>& f, size_t i, float other) { return f.empty() ? other : f[i]; };
  const ClimateRules rules = live::climate_rules(); const Sun sun{float(rules.tilt * M_PI / 180), float(rules.year / 86400), float(rules.pressure)};
  auto bank = [](float river) { return 60 + 120 * std::sqrt(river); };  // m of ground whose roots reach the water of a river of so many m3/s
  std::vector<float> beside_river(flow_e.empty() ? 0 : all);  // the greatest river whose bank reaches this cell
  std::vector<float> washed(flow_e.empty() ? 0 : all);        // share of the cell that floods turn over each year. Bed 10 m wide for the root of 1 m3/s, twice that where it rolls gravel
  if (!flow_e.empty()) for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
    const size_t i = size_t(y) * n + x; const float river = float(std::hypot(flow_e[i], flow_n[i]) * cell); if (river < 1e-4f) continue;
    const int far = std::min(12, int(0.5 * bank(river) / cell));
    for (int b = std::max(0, y - far); b <= std::min(n - 1, y + far); b++) for (int a = std::max(0, x - far); a <= std::min(n - 1, x + far); a++) if ((a - x) * (a - x) + (b - y) * (b - y) <= far * far) { float& r = beside_river[size_t(b) * n + a]; r = std::max(r, river); }
    const float half = 5 * std::sqrt(river) * (1 + step(at(worn, i, 0), 0.2f, 0.6f) * step(at(grain, i, 0), 0, 3)); const int wide = int(half / cell + 0.5);
    for (int b = std::max(0, y - wide); b <= std::min(n - 1, y + wide); b++) for (int a = std::max(0, x - wide); a <= std::min(n - 1, x + wide); a++) {
      const float here = a == x && b == y ? std::min(1.f, 2 * half / float(cell)) : std::clamp(half / float(cell) + 0.5f - float(std::hypot(a - x, b - y)), 0.f, 1.f); float& w = washed[size_t(b) * n + a]; w = std::max(w, here);
    }
  }
  auto grade = [&](size_t i) { const size_t x = i % n, l = i - (x > 0), r = i + (x + 1 < size_t(n)), a = i >= size_t(n) ? i - n : i, b = i + n < all ? i + n : i;
    return float(std::hypot((ground[r] - ground[l]) / (cell * std::max<size_t>(1, r - l)), (ground[b] - ground[a]) / (cell * std::max<size_t>(1, (b - a) / n)))); };
  // Deep snow slides off slopes of 29 to 48 degrees, runs down the gullies and breaks what stands there. slides: m of such slope above a place, by the way the snow takes.
  std::vector<float> slides(snow.empty() ? 0 : all);
  if (!snow.empty()) {
    std::vector<uint32_t> order; for (size_t i = 0; i < all; i++) if (ground[i] > 0 && snow[i] > 0.3f) order.push_back(uint32_t(i)); std::sort(order.begin(), order.end(), [&](uint32_t a, uint32_t b) { return ground[a] > ground[b]; });
    for (const uint32_t i : order) {
      const int x = int(i % n), y = int(i / n); if (x < 1 || y < 1 || x > n - 2 || y > n - 2) continue;
      const float slope = grade(i); slides[i] += float(cell) * step(snow[i], 0.5f, 1.5f) * step(slope, 0.5f, 0.62f) * (1 - step(slope, 1.f, 1.25f));
      size_t to = i; float fall = 0; for (int b = -1; b <= 1; b++) for (int a = -1; a <= 1; a++) if (a || b) { const size_t j = i + int64_t(b) * n + a; const float f = (ground[i] - ground[j]) / (a && b ? 1.4142f : 1.f); if (f > fall) fall = f, to = j; }
      if (to != i) slides[to] += slides[i] * std::exp(-float(cell) * (0.0007f + 0.02f * (1 - step(slope, 0.17f, 0.45f))));      // it loses mass on the way and stops where the ground is gentle
    }
  }
  constexpr int LAYERS = 10; std::vector<float> out[LAYERS]; for (auto& v : out) v.assign(all, 0); double sums[KINDS + 3] = {0};
#pragma omp parallel for schedule(dynamic, 8) reduction(+ : sums)
  for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
    const size_t i = size_t(y) * n + x, l = i - (x > 0), r = i + (x + 1 < n), a = y ? i - n : i, b = y + 1 < n ? i + n : i;
    if (at(water, i, ground[i] < 0 ? 1.f : 0.f) > 0.3f || at(ice, i, 0) > 1) continue;
    double p[3]; square.point(x, y, p); const V3 d = unit(V3{p[0], p[1], p[2]});
    const float slope = grade(i);
    const float gather = up.empty() ? 0 : step(0.1f * (std::log(2.f) * up[i] - std::log(float(cell) * std::max(slope, 1e-4f))) - 0.5f, 0.2f, 1);  // water gathers where much land drains through gentle ground (Beven and Kirkby 1979)
    // Where nothing was laid down, rock itself rots into about a metre of soil if the slope lets it lie, slower in the cold.
    const float depth = std::max(at(loose, i, 0), 1.1f * (1 - step(slope, 0.42f, 1.08f)) * (0.15f + 0.85f * step(warmth[i], 268, 284))), coarse = grain.empty() ? 0.f : step(grain[i], -3.5f, -1.f);  // sand from 0.09 mm, all sand at half a millimetre
    const float latitude = float(Grid::latitude(live::from_game(d)));
    // Growth waits until the snow has melted: 4.5 mm of water for each day and degree above 0. season: days above 5 degrees after that.
    float melt = snow.empty() ? 0 : snow[i] * (density.empty() ? 350 : density[i]) / 4.5f, season = 0;
    for (int k = 0; k < 24; k++) { const float t = warmth[i] - 273.15f - at(swing, i, 8) * std::cos(0.2618f * (k + 0.5f)), days = sun.year_days / 24; if (melt > 0) melt -= std::max(0.f, t) * days; else season += t > 5 ? days : 0; }
    // Wood needs ground to hold in, a season of three to four months (Koerner and Paulsen 2004), and peace from sliding snow. Over 40 degrees there is rock.
    // Where floods turn the gravel over each year there is no soil and next to nothing grows.
    // On a beach grass begins at the foot of the dunes, behind the reach of the waves.
    const float reach = at(wash, i, 0), foot = shore.empty() || reach <= 0 ? 1 : step((-shore[i] - reach / 0.075f - 12 - 5 * reach) / float(cell), -0.5f, 0.5f);
    const float still = foot * (1 - 0.95f * at(washed, i, 0)), wood = still * step(season, 75, 135) * (1 - step(slope, 0.7f, 1.f)) * (slides.empty() ? 1 : 1 - step(slides[i], 120, 450)), low = still * step(season, 15, 60) * (1 - step(slope, 0.85f, 1.4f));
    // A cell is not even: ridges are dry and thin of soil, hollows gather both. Five such parts make edges that thin out as real ones do.
    static constexpr float PART[5] = {0.1f, 0.23f, 0.34f, 0.23f, 0.1f}, AWAY[5] = {-1.6f, -0.7f, 0, 0.7f, 1.6f}; const float uneven = float(0.05 * std::log2(cell / 4));
    // Beside a river roots drink what it carries, up to a fifth of it, over a strip that widens with the river. Elsewhere there is only the rain.
    const float river = flow_e.empty() ? 0 : beside_river[i], strip = flow_e.empty() ? 1 : river > 0 ? std::min(1.f, bank(river) / float(cell)) : 0; float wetter = 1;
    Stand mean{}; Climate usual{}; Place at_mean{}; float sum[7] = {0};
    for (int part = 0; part < 5; part++) {
      const float more = std::exp(uneven * AWAY[part]); wetter -= PART[part]; const float beside = std::clamp((strip - wetter) / PART[part], 0.f, 1.f), supply = flow_e.empty() ? 1e9f : beside * 0.2f * river * float(rules.year / (cell * std::max(bank(river), float(cell)))) * 1000;
      // Sand and gravel keep 40% of the water that loam keeps for roots (FAO), so it works like less depth.
      const Place place{warmth[i], at(swing, i, 8), rain[i] * more, at(light, i, 220), latitude, depth * more * more * (1 - 0.6f * coarse), slope, std::min(1.f, std::max(at(wet, i, 0), gather) * more), 0, 0, supply};
      Climate c = year(place, sun);
      Stand s = settled(c); const float roots = wood * step(place.depth, 0.08f, 0.55f); const float bed = 0.2f + 0.8f * step(place.depth, 0.03f, 0.3f); float gone = 0;
      for (int k = 0; k < KINDS; k++) if (KIND_LIST[k].tallest > 5) gone += s.share[k] * (1 - roots), s.share[k] *= roots; else s.share[k] *= low * bed;
      s.share[cool_grass] += 0.4f * low * bed * gone; s.share[cold_shrub] += 0.15f * low * bed * gone; const float rate = fire_rate(s, c), age = std::min(200.f, 1 / std::max(rate, 1e-3f)); const Seen v = seen(s, c, age);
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
