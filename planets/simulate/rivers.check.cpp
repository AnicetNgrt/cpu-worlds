// The laws of rivers and slopes, checked on a finished world. Usage: rivers-check <data> <planet> <level>. Fails when one is broken.
#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "../state/world.hpp"
#include "river_rules.hpp"
using namespace cw;
int main(int argc, char** argv) {
  int planet = 0; while (argc > 2 && planet < PLANETS && std::string(argv[2]) != NAME[planet]) planet++;
  if (argc < 4 || planet == PLANETS) return fprintf(stderr, "usage: rivers-check <data> <planet> <level>\n"), 2;
  World w(argv[1], Planet(planet), atoi(argv[3])); const Grid& g = w.grid; int bad = 0;
  auto z = w.field("ground"), water = w.field("water"), to = w.field("receiver"), q = w.field("discharge"), hard = w.field("hardness"), loose = w.field("loose"), rain = w.field("runoff");
  auto law = [&](bool ok, const char* name, double number, const char* unit) { printf("%s  %s: %g %s\n", ok ? "ok    " : "BROKEN", name, number, unit); bad += !ok; };
  auto next = [&](int64_t i) { return int64_t(std::bit_cast<uint32_t>(to[i])); };
  auto sea = [&](int64_t i) { return z[i] <= 0 && next(i) == i && std::fabs(z[i] + water[i]) < 0.02; };  // a salt lake lies at another height
  std::vector<uint8_t> known(g.cells); std::vector<int64_t> path; int64_t land = 0, lost = 0, ends = 0, uphill = 0, steep = 0, not_near = 0; double fell = 0, came = 0, worst = 0;
  for (int64_t i = 0; i < g.cells; i++) {  // known: 1 being walked, 2 ends well, 3 runs in a circle
    if (sea(i)) { known[i] = 2; continue; }
    land++; path.clear(); int64_t c = i;
    while (!known[c]) { known[c] = 1; path.push_back(c); if (next(c) == c) { ends++; known[c] = 2; break; } c = next(c); }
    uint8_t end = known[c] == 1 ? 3 : known[c]; for (int64_t p : path) known[p] = end;
  }
  #pragma omp parallel for reduction(+ : lost, uphill, steep, not_near, fell) reduction(max : worst)
  for (int64_t i = 0; i < g.cells; i++) if (!sea(i)) {
    lost += known[i] == 3; fell += rain[i] * g.area(i) / river::YEAR; int64_t j = next(i); V3 a = g.point(i); bool found = j == i;
    if (j != i) uphill += z[i] + water[i] < z[j] + (sea(j) ? -z[j] : water[j]) - 0.01;
    for (int k = 0; k < 8; k++) {
      int64_t n = g.neighbour(i, k); found |= n == j; if (n == i) continue;
      double run = g.radius * length(g.point(n) - a), s = (z[i] - z[n]) / run; if (sea(n)) s = z[i] / run; worst = std::max(worst, s); steep += s > 1.02 * river::rest_slope(hard[i], loose[i], run);
    }
    not_near += !found;
  }
  for (int64_t i = 0; i < g.cells; i++) if (!sea(i) && (next(i) == i || sea(next(i)))) came += q[i];
  law(lost == 0, "land cells whose water never arrives", double(lost), "cells");
  law(uphill == 0, "land cells whose water runs uphill", double(uphill), "cells");
  law(not_near == 0, "rivers that jump over a cell", double(not_near), "cells");
  law(std::fabs(came / fell - 1) < 1e-3, "water reaching sea or basin against rain", came / fell, "");
  law(steep == 0, "slopes steeper than their material allows", double(steep), "pairs"); printf("        steepest slope %g, land %.3f of the planet, closed basins %ld\n", worst, double(land) / g.cells, long(ends));
  return bad > 0;
}
