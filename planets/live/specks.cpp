// Counts specks on the coasts of the live Pelagos: islets and ponds of the sea of fewer than 4 pixels in a picture straight down. specks <latitude,longitude>...
// Reads the game's data files as the game does. A pixel is as wide as in a 1920 x 1080 picture of the game from 5,000, 2,500 and 1,000 km.
#include <fstream>
#include "core.h"
#include "terrain.hpp"
#include "squares.hpp"
#include <vector>
int main(int argc, char** argv) {
  constexpr int W = 1920, H = 1080; namespace hydro = peri::geo::hydro; size_t total[3] = {};
  for (int a = 1; a < argc; a++) { double lat = 0, lon = 0; if (std::sscanf(argv[a], "%lf,%lf", &lat, &lon) != 2) return 2; printf("%-16s", argv[a]);
    for (int k = 0; k < 3; k++) { const double far = (k == 0 ? 5e6 : k == 1 ? 2.5e6 : 1e6), pixel = far * 2 * .55 / W; const auto grid = cw::live::square(lat, lon, W, pixel); std::vector<char> land(size_t(W) * H);
#pragma omp parallel for schedule(dynamic, 8)
      for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { double d[3]; grid.point(x, y + (W - H) / 2, d); land[size_t(y) * W + size_t(x)] = hydro::datum<true>(d[0], d[1], d[2]) > hydro::sea; }
      std::vector<char> seen(land.size()); size_t ponds = 0, islets = 0; std::vector<int> all; for (int s = 0; s < W * H; s++) if (!seen[size_t(s)]) { all.assign(1, s); seen[size_t(s)] = 1; bool edge = false; for (size_t n = 0; n < all.size(); n++) { const int x = all[n] % W, y = all[n] / W; edge |= !x || !y || x == W - 1 || y == H - 1; for (int e = 0; e < 4; e++) { const int i = x + (e == 0) - (e == 1), j = y + (e == 2) - (e == 3); if (i < 0 || j < 0 || i >= W || j >= H) continue; const int q = j * W + i; if (!seen[size_t(q)] && land[size_t(q)] == land[size_t(s)]) seen[size_t(q)] = 1, all.push_back(q); } }
          if (all.size() < 4 && !edge) (land[size_t(s)] ? islets : ponds)++; }
      total[k] += ponds + islets; printf("  %4.0f km: %5zu islets %5zu ponds", far / 1e3, islets, ponds); }
    printf("\n"); }
  printf("specks from 5,000, 2,500 and 1,000 km: %zu %zu %zu\n", total[0], total[1], total[2]);
}
