// Cuts a World into stored tiles. Usage: pack <data> <planet> <level> <out> [face x y]   (one tile, or all of them)
// Fields named as in layers.def are packed; the rest of the world stays behind.
#include <cstdio>
#include <cstdlib>
#include "tile.hpp"
#include "world.hpp"
#include "../refine/streams.hpp"
using namespace cw;
int main(int argc, char** argv) {
  if (argc != 5 && argc != 8) return fprintf(stderr, "usage: pack <data> <planet> <level> <out> [face x y]\n"), 2;
  int planet = 0; while (planet < PLANETS && std::string(argv[2]) != NAME[planet]) planet++;
  if (planet == PLANETS) return fprintf(stderr, "no planet %s\n", argv[2]), 2;
  World w(argv[1], Planet(planet), atoi(argv[3])); const Grid& g = w.grid; const int tiles = 1 << g.level;
  std::filesystem::create_directories(argv[4]);
  std::vector<std::pair<L, std::span<float>>> in; for (auto& l : LAYERS) if (w.has(l.name)) in.push_back({l.id, w.field(l.name)});
  auto pack = [&](int face, int tx, int ty) {
    Tile t; t.id = {uint8_t(planet), uint8_t(face), uint8_t(g.level), uint32_t(tx), uint32_t(ty)};
    std::vector<int64_t> from(AREA);
    for (int y = -BORDER; y < CELLS + BORDER; y++) for (int x = -BORDER; x < CELLS + BORDER; x++) from[Tile::at(x, y)] = g.index(wrap(g.n, {face, int64_t(tx) * CELLS + x, int64_t(ty) * CELLS + y}));
    for (auto& [l, f] : in) {
      t.raw<char>(l);
      if (l == L::ground) { float low = f[from[0]]; for (int64_t i : from) low = std::min(low, f[i]); t.base = std::floor(low); }
      for (int i = 0; i < AREA; i++) t.set(l, i, l == L::ground ? f[from[i]] - t.base : f[from[i]]);
    }
    if (planet == PELAGOS) add_streams(w, from, 11.7, t);
    char name[96]; snprintf(name, sizeof name, "/%s-%d-%d-%d-%d.tile", NAME[planet], face, g.level, tx, ty); t.write(argv[4] + std::string(name));
  };
  if (argc == 8) return pack(atoi(argv[5]), atoi(argv[6]), atoi(argv[7])), 0;
#pragma omp parallel for schedule(dynamic)
  for (int k = 0; k < 6 * tiles * tiles; k++) pack(k / (tiles * tiles), k % tiles, k / tiles % tiles);
  printf("%d tiles\n", 6 * tiles * tiles);
}
