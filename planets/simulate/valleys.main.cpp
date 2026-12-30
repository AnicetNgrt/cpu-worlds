// Real valleys for a square of land that exists already. Usage: valleys <folder> <level> <face> <x> <y> <side bits> [million years] [m/year]
// Reads ground.f32 (m above the sea) and, when they are there, keep.f32, hardness.f32 and runoff.f32 from the folder. x, y: its first cell, multiples of 256.
// Writes the new ground.f32 and river.f32 (m3/s) to <folder>/new and stored tiles for refine() there, without the outermost ring of tiles.
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include "../refine/refine.hpp"
#include "river_rules.hpp"
#include "rivers.hpp"
using namespace cw;
int main(int argc, char** argv) {
  if (argc < 7) return fprintf(stderr, "usage: valleys <folder> <level> <face> <x> <y> <side bits> [million years] [m/year]\n"), 2;
  const std::string folder = argv[1]; const Grid g(PELAGOS, atoi(argv[2])); const Cell corner{atoi(argv[3]), atoll(argv[4]), atoll(argv[5])}; const int bits = atoi(argv[6]); const int64_t side = int64_t(1) << bits;
  ValleyRules rules; if (argc > 7) rules.years = atof(argv[7]) * 1e6; if (argc > 8) rules.push = atof(argv[8]);
  auto read = [&](const char* name, float missing) {
    std::vector<float> v(size_t(side * side), missing); FILE* f = fopen((folder + "/" + name + ".f32").c_str(), "rb"); if (!f) return v;
    if (fread(v.data(), 4, v.size(), f) != v.size()) throw std::runtime_error(std::string("short file ") + name);
    fclose(f); return v;
  };
  const auto ground = read("ground", -1), hardness = read("hardness", 0.5f), runoff = read("runoff", 0.5f), kept = read("keep", 0); std::vector<uint8_t> keep(kept.begin(), kept.end());
  const Valley v = valleys(g, corner, bits, ground, keep, hardness, runoff, rules);
  double before = 0, after = 0, worn = 0; int64_t land = 0, uphill = 0, ends = 0, lakes = 0;
  for (int64_t i = 0; i < side * side; i++) if (ground[size_t(i)] > 0) {
    const size_t c = size_t(i), r = v.receiver[c]; land++, before += ground[c], after += v.ground[c], worn += std::fabs(v.ground[c] - ground[c]); lakes += v.water[c] > 0; ends += r == c;
    uphill += v.ground[c] + v.water[c] < v.ground[r] + v.water[r] - 0.01f;
  }
  printf("land %.1f%% of the square, mean height %.0f m before and %.0f m after, changed by %.0f m on average. Lakes %.2f%% of the land. Water that runs uphill: %lld cells. Water ends at the edge or at kept ground in %lld cells\n", 100.0 * double(land) / double(side * side), before / double(land), after / double(land), worn / double(land), 100.0 * double(lakes) / double(land), static_cast<long long>(uphill), static_cast<long long>(ends));
  std::filesystem::create_directories(folder + "/new");
  for (auto [name, data] : {std::pair{"ground", &v.ground}, {"river", &v.discharge}, {"water", &v.water}}) { FILE* f = fopen((folder + "/new/" + name + ".f32").c_str(), "wb"); fwrite(data->data(), 4, data->size(), f); fclose(f); }
  const int64_t tiles = side / CELLS;
#pragma omp parallel for schedule(dynamic)
  for (int64_t k = 0; k < tiles * tiles; k++) {
    const int64_t tx = k % tiles, ty = k / tiles; if (tx == 0 || ty == 0 || tx == tiles - 1 || ty == tiles - 1) continue;
    Tile t; t.id = {PELAGOS, uint8_t(corner.face), uint8_t(g.level), uint32_t(corner.x / CELLS + tx), uint32_t(corner.y / CELLS + ty)};
    auto cell = [&](int i) { return size_t((ty * CELLS + i / SIDE - BORDER) * side + tx * CELLS + i % SIDE - BORDER); };
    double low = 1e9; for (int i = 0; i < AREA; i++) low = std::min(low, double(v.ground[cell(i)])); t.base = std::floor(low);
    for (int i = 0; i < AREA; i++) {
      const size_t c = cell(i), r = v.receiver[c]; const int64_t x = corner.x + int64_t(c) % side, y = corner.y + int64_t(c) / side, dx = int64_t(r % side) - int64_t(c % side), dy = int64_t(r / side) - int64_t(c / side);
      int d = 0; while (d < 8 && (Grid::DX[d] != dx || Grid::DY[d] != dy)) d++;
      double deep = 0;  // the simulation knows the height of the stream, a tile also the average ground, which stands higher. A plain laid down by the river lies level with it
      if (d < 8 && !(v.water[c] > 0)) { const V3 a = g.point(g.index({corner.face, x, y})), b = g.point(g.index({corner.face, x + dx, y + dy})); deep = stream_depth(std::max(0.0, double(v.ground[c] - v.ground[r]) / (length(a - b) * g.radius)), std::max(1.0, v.discharge[c] * river::YEAR), hardness[c], t.id.cell_size(), std::max(0.01, double(runoff[c])), rules.gravity) * std::exp(-v.loose[c] / river::COVER); }
      t.set(L::ground, i, v.ground[c] + deep - t.base); t.set(L::river_height, i, v.ground[c] + v.water[c] - t.base); t.set(L::water, i, v.water[c]); t.set(L::loose, i, v.loose[c]); t.set(L::hardness, i, hardness[c]);
      t.set(L::drains_to, i, d); t.set(L::catchment, i, std::log2(std::max(1.f, v.catchment[c])));
      t.set(L::river_x, i, 0.4 * disturbance(101 + g.level, corner.face, x, y)); t.set(L::river_y, i, 0.4 * disturbance(201 + g.level, corner.face, x, y));
    }
    char name[96]; snprintf(name, sizeof name, "/new/%s-%d-%d-%d-%d.tile", NAME[PELAGOS], corner.face, g.level, int(t.id.x), int(t.id.y)); t.write(folder + name);
  }
}
