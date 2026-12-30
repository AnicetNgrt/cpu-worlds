// The moon Cinder. cinder <data> <level>                      makes the whole moon
//                  cinder <data> <level> <lon> <lat> <folder>  cuts the tile at a place and refines it down to 25 cm
#include <chrono>
#include <cstdio>
#include "../refine/refine.hpp"
#include "../state/world.hpp"
#include "impacts.hpp"
using namespace cw;
int main(int argc, char** argv) {
  if (argc != 3 && argc != 6) return fprintf(stderr, "usage: cinder <data> <level> [<lon> <lat> <folder>]\n"), 2;
  World world(argv[1], CINDER, atoi(argv[2])); const Grid& g = world.grid;
  if (argc == 3) { impacts(world, {{{3.8, -1500}, {3.5, -900}, {3.1, -700}}, unit(V3{12, -12, -13})}); return 0; }
  double lon = atof(argv[3]) * M_PI / 180, lat = atof(argv[4]) * M_PI / 180; FacePoint p = locate({std::cos(lat) * std::cos(lon), std::cos(lat) * std::sin(lon), std::sin(lat)});
  double fx = (p.a + 1) / 2, fy = (p.b + 1) / 2; Tile t; t.id = {CINDER, uint8_t(p.face), uint8_t(g.level), uint32_t(fx * (1 << g.level)), uint32_t(fy * (1 << g.level))};
  t.base = std::floor(double(world.field("ground")[g.index({p.face, int64_t(t.id.x) * CELLS + CELLS / 2, int64_t(t.id.y) * CELLS + CELLS / 2})]));
  for (int y = -BORDER; y < CELLS + BORDER; y++) for (int x = -BORDER; x < CELLS + BORDER; x++) {
    int64_t i = g.index(wrap(g.n, {p.face, int64_t(t.id.x) * CELLS + x, int64_t(t.id.y) * CELLS + y})); int c = Tile::at(x, y);
    for (auto& l : LAYERS) if (world.has(l.name)) t.set(l.id, c, world.field(l.name)[i] - (l.id == L::ground ? t.base : 0));
  }
  double seconds = 0; int count = 0;
  for (;;) {
    t.write(std::string(argv[5]) + "/cinder-" + std::to_string(t.id.face) + "-" + std::to_string(t.id.level) + "-" + std::to_string(t.id.x) + "-" + std::to_string(t.id.y) + ".tile");
    if (t.id.level == 15) break;
    int next = t.id.level + 1, qx = int(uint32_t(fx * (1 << next)) & 1), qy = int(uint32_t(fy * (1 << next)) & 1); Tile child;
    for (int k = 0; k < 5; k++) { auto start = std::chrono::steady_clock::now(); child = refine(t, qx, qy); seconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count(); count++; }
    printf("level %d: %.1f ms\n", next, 1000 * seconds / count); seconds = 0; count = 0; t = child;
  }
}
