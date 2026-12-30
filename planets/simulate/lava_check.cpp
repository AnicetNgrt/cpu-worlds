// Pours the same lava on a slope turned to several angles. The flow must run straight down, equally far, whatever the grid. Usage: lava_check <cell m>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include "lava.hpp"
using namespace cw;
int main(int argc, char** argv) {
  double cell = argc > 1 ? atof(argv[1]) : 250, shortest = 1e30, longest = 0, bent = 0; int n = int(60000 / cell), bad = 0;
  LavaRules rules; rules.dyke_loss = 1; rules.spatter = 0; rules.swell = 3e6;  // straight up from the store
  for (double slope : {0.01, 0.04}) {
    shortest = 1e30; longest = 0; bent = 0;
    for (int turn = 0; turn <= 45; turn += 9) {
      double a = turn * M_PI / 180, ux = std::cos(a), uy = std::sin(a); Ground g(n, cell);
      for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) g.height[y * n + x] = g.first[y * n + x] = float(3000 - slope * cell * (x * ux + y * uy));
      Volcano v(g, rules, 12000, 12000); Eruption e = v.erupt(1); double mass = 0, along = 0, across = 0, far = 0, wide = 0;
      for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) if (double h = g.thick[y * n + x]; h > 0) {
        double px = (x + 0.5) * cell - e.x, py = (y + 0.5) * cell - e.y, s = px * ux + py * uy, t = py * ux - px * uy; mass += h * cell * cell; along += h * s; across += h * t; far = std::max(far, s); wide += h * t * t; }
      double k = cell * cell / mass, angle = std::atan2(across, along) * 180 / M_PI;
      printf("slope %.2f turned %2d: runs %.1f km, %.2f km wide, %.1f degrees off, %.1f m thick, volume left over %.4f\n", slope, turn, far / 1000, 4 * std::sqrt(wide * k) / 1000, angle, mass / e.area, mass / e.volume - 1);
      shortest = std::min(shortest, far); longest = std::max(longest, far); bent = std::max(bent, std::fabs(angle));
    }
    if (longest > 1.25 * shortest || bent > 3) printf("BROKEN: lengths differ by %.2f, bent by %.1f degrees\n", longest / shortest, bent), bad++;
  }
  return bad;
}
