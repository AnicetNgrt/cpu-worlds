// Squares of simulated lava for the live game: the shape goes into PERI_RANGES, age, ash, heat and sulphur of the rock into PERI_VOLCANO.
// lava_squares <data> <level> <places> <ranges> <volcanoes> <new ranges> <new volcanoes> <squares> <cells> <metres a cell>
// Run it with the maps the game runs with: a square holds our land minus all that the game would draw there. It takes the busiest regions of the planet.
#include "core.h"
#include "terrain.hpp"
#include <cstdio>
#include <map>
#include <set>
#include "../refine/refine.hpp"
#include "vesper.hpp"
using namespace live;
namespace {
constexpr double EDGE = 8e3, SPREAD = 60e3, STEP = 0.05;  // m over which a square fades in; reach within which volcanoes count as one region; m, finest height in the file
uint32_t sum(const std::vector<uint32_t>& w) { uint32_t s = 0x811c9dc5; for (size_t k = 4; k < w.size(); k++) s = (s ^ w[k]) * 0x01000193; return s; }

// A file of squares: 16 words, then one record for each square, then the data.
struct Book {
  size_t size; std::vector<std::vector<uint32_t>> record, data; uint32_t magic, version;
  Book(const char* path, uint32_t magic, uint32_t version, size_t size) : size(size), magic(magic), version(version) {
    std::ifstream f(path, std::ios::binary | std::ios::ate); if (!f) return;  // none yet: begin a new one
    std::vector<uint32_t> w(size_t(f.tellg()) / 4); f.seekg(0); if (!f.read(reinterpret_cast<char*>(w.data()), std::streamsize(w.size() * 4)) || w.size() < 16 || w[0] != magic || w[1] != version) throw std::runtime_error(std::string("not a file of squares: ") + path);
    for (size_t k = 0; k < w[2]; k++) { record.emplace_back(w.begin() + int64_t(16 + k * size), w.begin() + int64_t(16 + (k + 1) * size)); size_t end = w.size(); for (size_t j = 0; j < w[2]; j++) { size_t a = w[16 + j * size + 3]; if (a > record[k][3]) end = std::min(end, a); } data.emplace_back(w.begin() + record[k][3], w.begin() + int64_t(end)); }
  }
  void write(const char* path) {
    std::vector<uint32_t> w(16 + record.size() * size); w[0] = magic; w[1] = version; w[2] = uint32_t(record.size());
    for (size_t k = 0; k < record.size(); k++) { record[k][3] = uint32_t(w.size()); std::copy(record[k].begin(), record[k].end(), w.begin() + int64_t(16 + k * size)); w.insert(w.end(), data[k].begin(), data[k].end()); }
    w[3] = sum(w); std::ofstream f(path, std::ios::binary); if (!f.write(reinterpret_cast<const char*>(w.data()), std::streamsize(w.size() * 4))) throw std::runtime_error(std::string("cannot write ") + path);
  }
};
struct Square { cw::V3 c, e, f; int n; double cell; cw::V3 at(double u, double v) const { double w = std::sqrt(RADIUS_M * RADIUS_M - u * u - v * v); return (c * w + e * u + f * v) * (1 / RADIUS_M); } };

// Our land at every cell of a square, refined from the stored planet to cells as wide as its own.
struct Fine { std::vector<float> height, age, sulphur; };
Fine refined(Land& land, const Square& s) {
  using namespace cw; int level = land.g.level; while (TileId{uint8_t(VESPER), 0, uint8_t(level), 0, 0}.cell_size() > 1.1 * s.cell) level++;
  const double n = double(int64_t(256) << level); const size_t all = size_t(s.n) * s.n; std::vector<std::set<std::array<uint32_t, 3>>> need(level + 1); std::vector<FacePoint> spot(all);
#pragma omp parallel for
  for (size_t k = 0; k < all; k++) spot[k] = locate(swapped(s.at((double(k % s.n) + 0.5 - s.n / 2.0) * s.cell, (double(k / s.n) + 0.5 - s.n / 2.0) * s.cell)));
  auto tile = [&](const FacePoint& p) { return std::array<uint32_t, 3>{uint32_t(p.face), uint32_t(std::clamp((p.a + 1) / 2 * n, 0.0, n - 1)) / CELLS, uint32_t(std::clamp((p.b + 1) / 2 * n, 0.0, n - 1)) / CELLS}; };
  for (size_t y = 0; y < size_t(s.n); y += 16) for (size_t x = 0; x < size_t(s.n); x += 16) need[level].insert(tile(spot[y * s.n + x])); for (size_t k = 0; k < all; k += 7) need[level].insert(tile(spot[k]));
  for (int l = level; l > land.g.level; l--) for (auto [f, x, y] : need[l]) need[l - 1].insert({f, x / 2, y / 2});
  std::map<std::array<uint32_t, 3>, Tile> have;
  for (int l = land.g.level; l <= level; l++) {
    std::vector<std::array<uint32_t, 3>> id(need[l].begin(), need[l].end()); std::vector<Tile> made(id.size());
    if (l == land.g.level) for (auto& layer : LAYERS) if (land.world.has(layer.name)) land.world.field(layer.name);
#pragma omp parallel for schedule(dynamic)
    for (size_t k = 0; k < id.size(); k++) { auto [f, x, y] = id[k]; Tile& t = made[k];
      if (l > land.g.level) { t = refine(have.at({f, x / 2, y / 2}), int(x % 2), int(y % 2)); continue; }
      t.id = {uint8_t(VESPER), uint8_t(f), uint8_t(l), x, y};
      for (auto& layer : LAYERS) { if (!land.world.has(layer.name)) continue; std::span<float> from;
#pragma omp critical
        from = land.world.field(layer.name);
        for (int j = -BORDER; j < CELLS + BORDER; j++) for (int i = -BORDER; i < CELLS + BORDER; i++) t.set(layer.id, Tile::at(i, j), from[size_t(land.g.index(wrap(land.g.n, {int(f), int64_t(x) * CELLS + i, int64_t(y) * CELLS + j})))]); } }
    have.clear(); for (size_t k = 0; k < id.size(); k++) have.emplace(id[k], std::move(made[k]));
  }
  Fine out{std::vector<float>(all), std::vector<float>(all), std::vector<float>(all)};
#pragma omp parallel for schedule(dynamic, 4096)
  for (size_t k = 0; k < all; k++) { auto id = tile(spot[k]); const Tile& t = have.at(id); double x = (spot[k].a + 1) / 2 * n - 0.5 - double(id[1]) * CELLS, y = (spot[k].b + 1) / 2 * n - 0.5 - double(id[2]) * CELLS, i = std::floor(x), j = std::floor(y), h[3] = {};
    for (int q = 0; q < 4; q++) { double w = (q % 2 ? x - i : 1 - x + i) * (q / 2 ? y - j : 1 - y + j); int a = Tile::at(int(i) + q % 2, int(j) + q / 2); h[0] += w * t.height(a); h[1] += w * t.get(L::surface_age, a); h[2] += w * t.get(L::sulphur, a); }
    out.height[k] = float(h[0] + land.raise); out.age[k] = float(h[1]); out.sulphur[k] = float(h[2]); }
  printf("  %zu tiles of level %d\n", have.size(), level); return out;
}
void words(std::vector<uint32_t>& record, size_t at, std::initializer_list<double> values) { for (double v : values) memcpy(&record[at], &v, 8), at += 2; }
}  // namespace

int main(int argc, char** argv) {
  if (argc != 11) return fprintf(stderr, "usage: lava_squares <data> <level> <places> <ranges> <volcanoes> <new ranges> <new volcanoes> <squares> <cells> <metres a cell>\n"), 2;
  Land land(argv[1], atoi(argv[2])); const Places places(argv[3]); Book shape(argv[4], 0x31474e52, 1, 32), rock(argv[5], 0x314c4f56, 2, 16); const int many = atoi(argv[8]), n = atoi(argv[9]); const double cell = atof(argv[10]), half = n * cell / 2; const size_t all = size_t(n) * n; int levels = 1; while (n >> levels >= 4 && levels < 13) levels++;
  struct Store { cw::V3 d; double melt; }; std::vector<Store> stores; { std::ifstream f(land.world.path("stores").substr(0, land.world.path("stores").size() - 3) + "csv"); long long c; char comma; for (double m; f >> c >> comma >> m;) stores.push_back({swapped(land.g.middle(c)), m}); } if (stores.empty()) return fprintf(stderr, "no stores.csv\n"), 1;
  std::vector<double> busy(stores.size());
#pragma omp parallel for schedule(dynamic, 256)
  for (size_t k = 0; k < stores.size(); k++) for (auto& s : stores) { double d = cw::length(s.d - stores[k].d) * RADIUS_M / SPREAD; if (d < 3) busy[k] += s.melt * std::exp(-d * d); }
  std::vector<Square> chosen; auto free = [&](cw::V3 d) { for (auto& p : places.all) if (places.far(p, d) < p.radius + 1.5 * half) return false; for (auto& s : chosen) if (cw::length(s.c - d) * RADIUS_M < 2.9 * half) return false; return true; };
  while (int(chosen.size()) < many) {
    size_t best = stores.size(); for (size_t k = 0; k < stores.size(); k++) if ((best == stores.size() || busy[k] > busy[best]) && free(stores[k].d)) best = k; if (best == stores.size()) break;
    cw::V3 c = stores[best].d, e = cw::unit(cw::cross(std::abs(c.y) < 0.9 ? cw::V3{0, 1, 0} : cw::V3{1, 0, 0}, c)), f = cw::cross(c, e); chosen.push_back({c, e, f, n, cell});
    printf("square at %.6f %.6f %.6f: %.2f km3 a year around it\n", c.x, c.y, c.z, busy[best] / 1e9); fflush(stdout);
  }
  for (auto& s : chosen) {
    Fine fine = refined(land, s); std::vector<float> more(all), fade(all), form(all);
#pragma omp parallel
    { auto frame = std::make_unique<peri::geo::Frame>();
#pragma omp for schedule(dynamic, 8)
      for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) { const size_t k = size_t(y) * n + x; const double u = (x + 0.5) * cell - half, v = (y + 0.5) * cell - half; const cw::V3 d = s.at(u, v); const double r = RADIUS_M * 1e-6 + 0.02;
        frame->init(BODY, d.x * r, d.y * r, d.z * r); fade[k] = float(smooth((half - std::max(std::abs(u), std::abs(v)) - 4 * cell) / EDGE) * (1 - places.keeps(d))); more[k] = float(fade[k] * (fine.height[k] - frame->scalarHeight * 1e6)); } }
    // The game draws a smooth curve near the cells, not through them. Lift each cell by what the curve misses.
    std::vector<float> knot(more), next(all);
    for (int pass = 0; pass < 6; pass++) {
#pragma omp parallel for
      for (int y = 1; y < n - 1; y++) for (int x = 1; x < n - 1; x++) { const float* p = &knot[size_t(y) * n + x]; float t = 0; for (int j = -1; j < 2; j++) t += (j ? 1.f : 4.f) * (p[j * n - 1] + 4 * p[j * n] + p[j * n + 1]); const size_t k = size_t(y) * n + x; next[k] = knot[k] + more[k] - t / 36; }
      knot.swap(next);
    }
    // What stands out over the ground 3 cells around, in shares of what is usual: crests and fronts above, gaps between flows below.
    const int R = 3; double usual = 0;
#pragma omp parallel for reduction(+ : usual)
    for (int y = R; y < n - R; y++) for (int x = R; x < n - R; x++) { const size_t k = size_t(y) * n + x; float m = 0; for (int j = -R; j <= R; j += R) for (int i = -R; i <= R; i += R) m += fine.height[k + int64_t(j) * n + i]; form[k] = fine.height[k] - m / 9; usual += double(form[k]) * form[k]; }
    usual = std::sqrt(usual / double(all)); float top = 0; for (float h : knot) top = std::max(top, std::abs(h)); const double step = std::max(STEP, top / 32000.0);
    std::vector<int16_t> heights; std::vector<uint32_t> marks; std::vector<std::array<float, 5>> now(all);
#pragma omp parallel for
    for (size_t k = 0; k < all; k++) { const double years = std::exp2(fine.age[k]), age = 0.8 * unit(fine.age[k] / 19); now[k] = {float(1 - fade[k] * (1 - age)), 0.05f, float(fade[k] * std::exp(-years / 2)), float(fade[k] * unit(fine.sulphur[k])), float(unit(0.5 + 0.25 * form[k] / usual))}; }
    for (int l = 0, w = n; l < levels; l++, w /= 2) {
      const float full[5] = {255, 255, 31, 15, 127}; const int shift[5] = {0, 8, 16, 21, 25};
      for (size_t k = 0; k < size_t(w) * w; k++) { heights.push_back(int16_t(std::lround(knot[k] / step))); uint32_t m = 0; for (int c = 0; c < 5; c++) m |= uint32_t(std::lround(now[k][c] * full[c])) << shift[c]; marks.push_back(m); }
      for (int y = 0; y < w / 2; y++) for (int x = 0; x < w / 2; x++) { const size_t to = size_t(y) * (w / 2) + x, a = size_t(2 * y) * w + 2 * x, b = a + w; knot[to] = (knot[a] + knot[a + 1] + knot[b] + knot[b + 1]) / 4; for (int c = 0; c < 5; c++) now[to][c] = (now[a][c] + now[a + 1][c] + now[b][c] + now[b + 1][c]) / 4; }
    }
    if (heights.size() % 2) heights.push_back(0);
    std::vector<uint32_t> r(32), v(16), packed(heights.size() / 2); memcpy(packed.data(), heights.data(), heights.size() * 2); r[0] = v[0] = BODY; r[1] = v[1] = uint32_t(n); r[2] = v[2] = uint32_t(levels); r[27] = 3;  // no beds of its own; kind 3: land that comes whole
    words(r, 4, {cell, step, s.c.x, s.c.y, s.c.z, s.e.x, s.e.y, s.e.z, s.f.x, s.f.y, s.f.z}); words(v, 4, {cell, s.c.x, s.c.y, s.c.z});
    shape.record.push_back(r); shape.data.push_back(std::move(packed)); rock.record.push_back(v); rock.data.push_back(std::move(marks)); printf("  height steps of %.3f m, up to %.0f m\n", step, top); fflush(stdout);
  }
  shape.write(argv[6]); rock.write(argv[7]);
}
