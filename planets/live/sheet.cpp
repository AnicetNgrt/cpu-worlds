// Writes the sheet that tells the game what a land is (PERI_LAND, format: game/scene/render/land-sheet.hpp) from the plain layers of a region.
// sheet <out> <latitude> <longitude> <cells across> <cell in m> <folder> [the same five for a finer square inside, ...]
// A folder holds <layer>.f32 (values in the unit of planets/state/layers.def) or <layer>.u8 (numbers as stored there), row by row, as in squares.hpp.
#include <filesystem>
#include <map>
#include <numeric>
#include <string_view>
#include "squares.hpp"
#include "core.h"
#include "terrain.hpp"
#include "land-sheet.hpp"
using namespace cw::live; namespace sheet = peri::landsheet;
struct Def { int number; std::string_view name, type; double scale, offset; std::string_view unit; };
constexpr Def DEFS[] = {
#define LAYER(number, name, type, scale, offset, unit, ...) {number, #name, #type, scale, offset, #unit},
#include "../state/layers.def"
#undef LAYER
};
constexpr int number(std::string_view name) { for (const Def& d : DEFS) if (d.name == name) return d.number; return -1; }
#define SAME(name) static_assert(number(#name) == sheet::name, "land-sheet.hpp and layers.def disagree");
SAME(ground) SAME(water) SAME(ice) SAME(rock) SAME(hardness) SAME(bed_e) SAME(bed_n) SAME(bed_thickness) SAME(bed_height) SAME(crack_direction) SAME(crack_spacing) SAME(loose) SAME(grain) SAME(sorting) SAME(roundness) SAME(soil) SAME(dust)
SAME(flow_e) SAME(flow_n) SAME(catchment) SAME(wetness) SAME(wave_height) SAME(tide) SAME(snow) SAME(snow_age) SAME(ice_flow_e) SAME(ice_flow_n) SAME(crevasse) SAME(crevasse_direction) SAME(warmth) SAME(warmth_swing) SAME(rain) SAME(wind_e) SAME(wind_n) SAME(wind_turn) SAME(sunlight)
SAME(plant) SAME(cover) SAME(plant_height) SAME(plant_health) SAME(lichen) SAME(tree_cover) SAME(needle_share) SAME(shrub_share) SAME(shore) SAME(wash) SAME(beach) SAME(cliff) SAME(red) SAME(green) SAME(blue)
constexpr int CARRIED[] = {1, 2, 3, 10, 11, 12, 13, 14, 15, 16, 17, 20, 21, 22, 23, 24, 25, 30, 31, 32, 33, 34, 36, 40, 42, 43, 44, 47, 48, 50, 51, 52, 53, 54, 55, 56, 60, 61, 62, 63, 65, 66, 67, 68, 91, 93, 94, 95, 96, 97, 98};

template <class T> std::vector<T> load(const std::string& path) {
  FILE* f = fopen(path.c_str(), "rb"); if (!f) throw std::runtime_error("cannot read " + path);
  fseek(f, 0, SEEK_END); std::vector<T> v(size_t(ftell(f)) / sizeof(T)); rewind(f); const bool ok = fread(v.data(), sizeof(T), v.size(), f) == v.size(); fclose(f); if (!ok) throw std::runtime_error("cannot read " + path); return v;
}
int main(int argc, char** argv) try {
  if (argc < 7 || (argc - 2) % 5) return fprintf(stderr, "usage: sheet <out> <latitude> <longitude> <cells> <cell in m> <folder> [...]\n"), 2;
  std::vector<uint32_t> head(16); std::vector<sheet::Row> rows; std::string part = std::string(argv[1]) + ".part", body = part + ".data"; FILE* data = fopen(body.c_str(), "wb"); if (!data) throw std::runtime_error("cannot write"); uint64_t at = 0;
  const auto put = [&](const void* p, size_t bytes) { if (fwrite(p, 1, bytes, data) != bytes) throw std::runtime_error("cannot write"); at += bytes; };
  const auto align = [&](size_t to) { static const char zero[4096]{}; put(zero, (to - at % to) % to); };
  const int squares = (argc - 2) / 5; head[0] = sheet::MAGIC, head[1] = sheet::VERSION, head[2] = uint32_t(squares);
  for (int k = 0; k < squares; k++) {
    char** a = argv + 2 + 5 * k; const Square s = square(atof(a[0]), atof(a[1]), atoi(a[2]), atof(a[3])); const std::string folder = a[4]; const uint32_t first = uint32_t(rows.size());
    for (const int number : CARRIED) {
      const Def& d = *std::find_if(std::begin(DEFS), std::end(DEFS), [&](const Def& q) { return q.number == number; }); const std::string name = folder + "/" + std::string(d.name);
      std::vector<float> v; const bool kind = d.unit == "id";
      if (std::filesystem::exists(name + ".f32")) v = load<float>(name + ".f32");
      else if (std::filesystem::exists(name + ".u8")) { const auto b = load<uint8_t>(name + ".u8"); v.resize(b.size()); for (size_t i = 0; i < b.size(); i++) v[i] = kind ? b[i] : float(d.scale * (d.type == "i8" ? int8_t(b[i]) : b[i]) + d.offset); }
      else continue;
      const int n = int(std::lround(std::sqrt(double(v.size())))); if (size_t(n) * n != v.size() || n < 4 || n > s.n || s.n % n || (n & (n - 1))) throw std::runtime_error(name + ": not a square of cells that fits " + a[2]);
      size_t bad = 0; float low = 1e30f, high = -1e30f; for (float x : v) if (std::isfinite(x)) low = std::min(low, x), high = std::max(high, x); else bad++;
      if (bad) throw std::runtime_error(name + ": " + std::to_string(bad) + " cells are not numbers");
      sheet::Row r{}; r.layer = uint32_t(number), r.n = uint32_t(n), r.scale = float(d.scale), r.offset = float(d.offset); r.type = number == 1 ? sheet::F32 : d.type == "u8" ? sheet::U8 : d.type == "i8" ? sheet::I8 : d.type == "u16" ? sheet::U16 : sheet::I16;
      if (kind) r.type = sheet::U8, r.scale = 1, r.offset = 0;
      if (d.type == "f32" && number != 1) r.offset = (low + high) / 2, r.scale = std::max(1e-6f, (high - low) / 65000);  // whole steps over the range that is there
      if (number == 1) {
#pragma omp parallel for
        for (int y = 0; y < n; y++) solve(&v[size_t(y) * n], n, 1);
#pragma omp parallel for
        for (int x = 0; x < n; x++) solve(&v[x], n, n);
      }
      align(4096); r.at = at;
      for (int m = n; m >= 4 && r.levels < uint32_t(sheet::LEVELS); m /= 2) {
        r.start[r.levels++] = at - r.at; const double lo = r.type == sheet::U8 || r.type == sheet::U16 ? 0 : r.type == sheet::I8 ? -128 : -32768, hi = r.type == sheet::U8 ? 255 : r.type == sheet::I8 ? 127 : r.type == sheet::U16 ? 65535 : 32767;
        const auto whole = [&](float x) { return std::clamp(std::round((double(x) - r.offset) / r.scale), lo, hi); };
        if (r.type == sheet::F32) put(v.data(), v.size() * 4);
        else if (r.type <= sheet::I8) { std::vector<uint8_t> b(v.size()); for (size_t i = 0; i < v.size(); i++) b[i] = uint8_t(int(whole(v[i]))); put(b.data(), b.size()); }
        else { std::vector<uint16_t> b(v.size()); for (size_t i = 0; i < v.size(); i++) b[i] = uint16_t(int(whole(v[i]))); put(b.data(), b.size() * 2); }
        align(64); std::vector<float> half(size_t(m / 2) * (m / 2));
#pragma omp parallel for
        for (int y = 0; y < m / 2; y++) for (int x = 0; x < m / 2; x++) {
          const float *p = &v[size_t(2 * y) * m + 2 * x], c[4] = {p[0], p[1], p[m], p[m + 1]}; float& o = half[size_t(y) * (m / 2) + x];
          if (kind) { int most = 0; for (int i = 0; i < 4; i++) { int same = 0; for (int j = 0; j < 4; j++) same += c[j] == c[i]; if (same > most) most = same, o = c[i]; } } else o = (c[0] + c[1] + c[2] + c[3]) / 4;
        }
        v.swap(half);
      }
      rows.push_back(r); printf("%s: %d x %d, %.4g to %.4g %s\n", name.c_str(), n, n, low, high, std::string(d.unit).c_str());
    }
    std::vector<uint32_t> w(32); w[0] = uint32_t(s.n), w[1] = first, w[2] = uint32_t(rows.size()) - first; const double g[10] = {s.cell, s.c[0], s.c[1], s.c[2], s.e[0], s.e[1], s.e[2], s.f[0], s.f[1], s.f[2]}; std::memcpy(&w[4], g, sizeof g); head.insert(head.end(), w.begin(), w.end());
  }
  align(4096); if (fclose(data)) throw std::runtime_error("cannot write"); head[3] = uint32_t(rows.size());
  const size_t front = head.size() * 4 + rows.size() * sizeof(sheet::Row), begin = (front + 4095) / 4096 * 4096; for (auto& r : rows) r.at += begin;
  std::vector<char> top(begin); std::memcpy(top.data(), head.data(), head.size() * 4), std::memcpy(top.data() + head.size() * 4, rows.data(), rows.size() * sizeof(sheet::Row));
  FILE *out = fopen(part.c_str(), "wb"), *in = fopen(body.c_str(), "rb"); if (!out || !in || fwrite(top.data(), 1, begin, out) != begin) throw std::runtime_error("cannot write");
  std::vector<char> block(1 << 24); for (size_t got; (got = fread(block.data(), 1, block.size(), in)) > 0;) if (fwrite(block.data(), 1, got, out) != got) throw std::runtime_error("cannot write");
  if (fclose(out) || fclose(in) || std::rename(part.c_str(), argv[1])) throw std::runtime_error("cannot write"); std::remove(body.c_str());
  return printf("%s: %d squares, %zu layers, %.0f MB\n", argv[1], squares, rows.size(), double(begin + at) / 1e6), 0;
} catch (const std::exception& e) { return fprintf(stderr, "%s\n", e.what()), 1; }
