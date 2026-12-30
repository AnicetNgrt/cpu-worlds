// Does the game's fast reader of the valleys give the same as the plain one? valley_check, with PERI_VALLEYS and PERI_CRUST set
#include <cstdio>
#include <random>
#include "core.h"
#include "terrain.hpp"
#include "valleys.hpp"
using namespace peri;
int main() {
  if (!valleys::on()) return fprintf(stderr, "PERI_VALLEYS is missing\n"), 1;
  std::mt19937_64 dice(1); std::normal_distribution<double> any; constexpr double R = 1e7; bool good = true;
  for (double reach : {1., 1e2, 1e4, 1e6, 1e7}) {  // metres from the eye to the points
    double worst = 0, slope = 0, most = 0; int steps = 0;
    for (int e = 0; e < 4000; e++) {
      double c[3] = {any(dice), any(dice), any(dice)}; if (e % 4 == 0) c[1] = c[0] * (1 + 1e-7 * any(dice));  // some on the edge of two faces
      const double k = R / std::hypot(c[0], c[1], c[2]); for (double& x : c) x *= k;
      valleys::Origin eye; eye.init(c[0], c[1], c[2]); alignas(64) float p[3][16], h[16], g[3][16]; double q[16][3];
      for (int i = 0; i < 16; i++) { double s = 0; for (int j = 0; j < 3; j++) q[i][j] = c[j] + reach * any(dice), s += q[i][j] * q[i][j]; for (int j = 0; j < 3; j++) q[i][j] *= R / std::sqrt(s), p[j][i] = float(q[i][j] - c[j]); }
      F layer(0.f); V tilt(0.f); eye.add<true>(V(F(_mm512_load_ps(p[0])), F(_mm512_load_ps(p[1])), F(_mm512_load_ps(p[2]))), F(0.f), layer, tilt);
      _mm512_store_ps(h, layer.v), _mm512_store_ps(g[0], tilt.x.v), _mm512_store_ps(g[1], tilt.y.v), _mm512_store_ps(g[2], tilt.z.v);
      for (int i = 0; i < 16; i++) {
        const double x = c[0] + p[0][i], y = c[1] + p[1][i], z = c[2] + p[2][i], there = valleys::height(x, y, z); worst = std::max(worst, std::fabs(there - eye.rise - h[i])), most = std::max(most, std::fabs(there)), steps += there != 0;
        const double by[3] = {valleys::height(x + 1, y, z) - valleys::height(x - 1, y, z), valleys::height(x, y + 1, z) - valleys::height(x, y - 1, z), valleys::height(x, y, z + 1) - valleys::height(x, y, z - 1)};
        for (int j = 0; j < 3; j++) slope = std::max(slope, std::fabs(by[j] / 2 - g[j][i]));
      }
    }
    printf("points to %.0f m away: height off by %.4f m at most, slope by %.5f; %d of 64000 on new land, up to %.0f m\n", reach, worst, slope, steps, most);
    good &= worst < (reach < 1e5 ? .02 : 2) && slope < .03;
  }
  return puts(good ? "good" : "BAD"), !good;
}
