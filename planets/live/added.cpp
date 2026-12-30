// What the file of squares (PERI_RANGES) adds to a place, read by the live game's own ranges.hpp. Built in the game's scene folder, needs no other data.
// added <latitude> <longitude> <cells across> <cell in m> <out.f32> [foot in m]   with a foot: as a ray of that width sees it
#include <cstdio>
#include <memory>
#include "core.h"
namespace peri { using namespace std; }
#include "simd.hpp"
#include "ranges.hpp"
#include "squares.hpp"
int main(int argc, char** argv) {
  if (argc < 6) return fprintf(stderr, "see the top of added.cpp\n"), 2;
  const auto s = cw::live::square(atof(argv[1]), atof(argv[2]), atoi(argv[3]), atof(argv[4])); const int n = s.n; const float foot = argc > 6 ? float(atof(argv[6])) : 0; std::vector<float> out(size_t(n) * n);
#pragma omp parallel for schedule(dynamic)
  for (int y = 0; y < n; y++) {
    if (!foot) { for (int x = 0; x < n; x++) { double p[3]; s.point(x, y, p); out[size_t(y) * n + x] = float(peri::ranges::height(0, p[0], p[1], p[2])); } continue; }
    static thread_local auto eye = std::make_unique<peri::ranges::Origin>();
    for (int x = 0; x < n; x += 16) {  // 16 rays from an eye above their middle
      double o[3], p[3]; s.point(x + 8, y, o); const double rise = eye->init(0, o[0], o[1], o[2]); peri::V d; peri::F layer(0.f); peri::V slope(0.f);
      for (int k = 0; k < 16; k++) { s.point(x + k, y, p); d.x.v[k] = float(p[0] - o[0]), d.y.v[k] = float(p[1] - o[1]), d.z.v[k] = float(p[2] - o[2]); }
      eye->add<false>(d, peri::F(foot), layer, slope); for (int k = 0; k < 16; k++) out[size_t(y) * n + x + k] = float(rise + layer.v[k]);
    }
  }
  FILE* f = fopen(argv[5], "wb"); return !f || fwrite(out.data(), 4, out.size(), f) != out.size() || fclose(f);
}
