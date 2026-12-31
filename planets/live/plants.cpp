// Soil and plants of a square of land, from its own layers. live_plants <folder with the layers> <latitude> <longitude> <cells> <cell in m> [the same five of a wider square ...]
// A layer that the square does not have comes from the first wider one that has it; warmth then follows the finer ground.
// Reads ground, rain, warmth, and if there: warmth_swing, sunlight, water, wetness, loose, grain, roundness, catchment, flow_e, flow_n, ice, snow, snow_density, shore, wash. Plain rows, .f32 or as in layers.def.
// Writes plant, cover, tree_cover, plant_height, plant_health, plant_age, soil, lichen, needle_share, shrub_share as .u8.
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>
#include "../simulate/plants_fine.hpp"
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
  const Facts& f = facts(PELAGOS); Land land; land.n = n; land.cell = float(cell); land.year = float(f.year * 86400); land.sun = {float(f.tilt * M_PI / 180), float(f.year), float(f.pressure), thrift(f.carbon)};
  land.latitude = [&](size_t i) { double p[3]; square.point(int(i % size_t(n)), int(i / size_t(n)), p); return float(Grid::latitude(live::from_game(unit(V3{p[0], p[1], p[2]})))); };
  land.ground = get("ground", true), land.rain = get("rain", true), land.warmth = get("warmth", true), land.swing = get("warmth_swing"), land.light = get("sunlight"), land.water = get("water"), land.wet = get("wetness"), land.shore = get("shore"), land.wash = get("wash"), land.loose = get("loose"), land.grain = get("grain"), land.worn = get("roundness"), land.up = get("catchment"), land.flow_e = get("flow_e"), land.flow_n = get("flow_n"), land.ice = get("ice"), land.snow = get("snow"), land.density = get("snow_density");
  const Cover made = grow(land); auto mean = [&](const std::vector<float>& v) { double sum = 0; for (float x : v) sum += x; return sum / std::max(1., made.land); };
  write(folder, "plant", made.plant), write(folder, "cover", made.cover), write(folder, "tree_cover", made.trees), write(folder, "plant_height", made.height), write(folder, "plant_health", made.health), write(folder, "plant_age", made.age), write(folder, "soil", made.soil), write(folder, "lichen", made.lichen), write(folder, "needle_share", made.needles), write(folder, "shrub_share", made.shrubs);
  printf("dry land %.0f km2, covered %.2f, under trees %.2f:", made.land * cell * cell / 1e6, mean(made.cover), mean(made.trees)); for (int k = 0; k < KINDS; k++) printf(" %s %.2f", KIND_LIST[k].name, made.shares[k] / std::max(1., made.land)); printf("\n");
} catch (const std::exception& e) { fprintf(stderr, "%s\n", e.what()); return 1; }
