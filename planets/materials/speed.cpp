// Time of look() on one core for well-known grounds, at four pixel sizes.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <memory>
#include "grounds.hpp"
using namespace cw::material;
int main() {
  const float pixels[] = {0.0003f, 0.003f, 0.03f, 3}; const int N = 512; auto spots = std::make_unique<Spot[]>(N); auto looks = std::make_unique<Look[]>(N);
  printf("%-14s", "ns per pixel"); for (float p : pixels) printf("%9g m", double(p)); puts("");
  for (const char* name : GROUNDS) {
    printf("%-14s", name);
    for (float pixel : pixels) {
      for (int k = 0; k < N; k++) {
        Spot s{}; ground(name, s); s.pixel += pixel;
        for (int i = 0; i < LANES; i++) {  // rows of 16 pixels beside each other, far from the next row
          double at = (i + 97. * k) * double(pixel) * 64; s.x[i] = int(at); s.fx[i] = float(at - int(at)); s.y[i] = 1000 + 7 * k; s.z[i] = 640'000'000;
          s.nx[i] = s.ux[i] = 0.36f; s.ny[i] = s.uy[i] = 0.48f; s.nz[i] = s.uz[i] = 0.8f; s.sx[i] = 0.6f; s.sz[i] = 0.8f;
        }
        spots[k] = s;
      }
      double best = 1e9;
      for (int round = 0; round < 12; round++) {
        auto t = std::chrono::steady_clock::now();
        for (int i = 0; i < N; i++) { look(spots[i], looks[i]); asm volatile("" : : "r"(looks.get()) : "memory"); }
        best = std::min(best, std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - t).count() / (N * LANES));
      }
      printf("%11.1f", best);
    }
    puts("");
  }
}
