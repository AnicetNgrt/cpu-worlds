// A tile from above after `steps` refinements: plants in their colours, shaded by the land. With 2 m cells or finer, single trees from stand().
// land <tile> <steps> <out.ppm> [at x y: part of the tile, 0-1] [layer: draw one layer in grey instead]
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "../refine/refine.hpp"
#include "stand.hpp"
using cw::L; using cw::Tile;
int main(int argc, char** argv) {
  if (argc < 4) return fprintf(stderr, "usage: land <tile> <steps> <out.ppm> [x y] [layer]\n"), 2;
  Tile first = Tile::read(argv[1]); const int steps = atoi(argv[2]); const double ax = argc > 5 ? atof(argv[4]) : 0.5, ay = argc > 5 ? atof(argv[5]) : 0.5; const char* layer = argc > 6 ? argv[6] : nullptr;
  // Down to the last two steps only the one tile around the place is kept; then all sixteen.
  Tile t = first; double x = ax, y = ay, seconds = 0; int made = 0; auto now = [] { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); };
  for (int k = 0; k < steps - 2; k++) { int qx = x >= 0.5, qy = y >= 0.5; double a = now(); t = refine(t, qx, qy); seconds += now() - a; made++; x = 2 * x - qx; y = 2 * y - qy; }
  std::vector<Tile> now4(4), now16(16); for (int q = 0; q < 4; q++) now4[q] = refine(t, q & 1, q >> 1);
#pragma omp parallel for
  for (int q = 0; q < 16; q++) now16[q] = refine(now4[(q >> 3) * 2 + (q >> 1 & 1)], q & 1, q >> 2 & 1);
  constexpr int N = 4 * cw::CELLS; const float cell = float(now16[0].id.cell_size()); std::vector<uint8_t> out(size_t(N) * N * 3);
  static const float COLOUR[16][3] = {{.30f, .26f, .21f}, {.17f, .15f, .08f}, {.022f, .045f, .020f}, {.045f, .085f, .022f}, {.075f, .115f, .035f}, {.10f, .14f, .04f}, {.21f, .19f, .09f}, {.17f, .16f, .06f}, {.025f, .065f, .018f}, {.11f, .11f, .05f}, {.26f, .20f, .13f}, {.06f, .09f, .03f}, {.09f, .12f, .04f}, {.03f, .06f, .025f}, {.20f, .21f, .11f}, {.12f, .12f, .05f}};
  double low = 1e30, high = -1e30, trees = 0, cover = 0;
  for (int yy = 0; yy < N; yy++) for (int xx = 0; xx < N; xx++) {
    const Tile& q = now16[yy / cw::CELLS * 4 + xx / cw::CELLS]; const int i = Tile::at(xx % cw::CELLS, yy % cw::CELLS); const float* g = q.raw<float>(L::ground);
    const float dx = (g[i + 1] - g[i - 1]) / (2 * cell), dy = (g[i + cw::SIDE] - g[i - cw::SIDE]) / (2 * cell), lit = std::max(0.05f, (0.55f * dx - 0.45f * dy + 0.7f) / std::sqrt(1 + dx * dx + dy * dy)) * 1.35f;
    const float c = float(q.get(L::cover, i)), tc = float(q.get(L::tree_cover, i)); const float* k = COLOUR[int(q.get(L::plant, i)) & 15]; trees += tc; cover += c; float rgb[3];
    const bool wood = int(q.get(L::plant, i)) >= 2; for (int a = 0; a < 3; a++) { const float grass = COLOUR[5][a] * 0.7f + COLOUR[6][a] * 0.3f; rgb[a] = (c * (wood ? k[a] * std::min(1.f, tc / std::max(c, 0.01f)) + grass * (1 - std::min(1.f, tc / std::max(c, 0.01f))) : k[a]) + (1 - c) * COLOUR[0][a]) * lit; }
    if (q.get(L::water, i) > 0.02) rgb[0] = 0.01f, rgb[1] = 0.03f, rgb[2] = 0.06f;
    if (layer) for (auto& l : cw::LAYERS) if (!strcmp(l.name, layer)) { double v = q.get(l.id, i); low = std::min(low, v), high = std::max(high, v); rgb[0] = rgb[1] = rgb[2] = float(v); }
    for (int a = 0; a < 3; a++) out[size_t((N - 1 - yy) * N + xx) * 3 + a] = layer ? 0 : uint8_t(std::min(255.f, std::pow(rgb[a] * 1.5f, 0.4545f) * 255));
    if (layer) for (int a = 0; a < 3; a++) out[size_t((N - 1 - yy) * N + xx) * 3 + a] = uint8_t(std::clamp(rgb[0], 0.f, 1.f) * 255);
  }
  printf("%s, cells of %.2f m, picture %.1f km wide: cover %.3f, trees %.3f; %.1f ms to refine a tile", argv[1], cell, N * cell / 1000, cover / (double(N) * N), trees / (double(N) * N), seconds * 1e3 / std::max(made, 1)); if (layer) printf("; %s %.3g to %.3g", layer, low, high); puts("");
  FILE* f = fopen(argv[3], "wb"); if (!f) return perror(argv[3]), 1; fprintf(f, "P6\n%d %d\n255\n", N, N); fwrite(out.data(), 1, out.size(), f); fclose(f);
}
