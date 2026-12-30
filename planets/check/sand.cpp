// Grows dune fields for comparison with real ones. Usage: sand <case> <out folder> [cells] [first steps] [later steps]. Writes <case>.f32 (height), <case>.depth.f32 and prints the balance.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include "../refine/sand.hpp"
#include "../state/sphere.hpp"
using namespace cw;
struct Case { const char* name; double cell, depth, grain, grain_density, speed; std::vector<Wind> year; };
int main(int argc, char** argv) {
  if (argc < 3) return fprintf(stderr, "usage: sand <case> <folder> [cells] [steps]\n"), 2;
  const double V = 1.4;  // friction speed over the threshold on sand-moving days
  auto spread = [&](double d) { return std::vector<Wind>{{d - 25, 9, V}, {d, 9, V}, {d + 25, 9, V}}; };
  auto second = [&](double d, double turn) { auto y = spread(d); y.push_back({d + turn, 6, V}); return y; };  // and a weaker season from elsewhere
  const Case cases[] = {  // name, cell, mean depth, grain, grain density, wind, winds. Directions as in the real field beside it
    {"crescent", 2, 2.1, 0.0004, 2310, V, second(20, -110)},                 // White Sands: south-west, and north in winter
    {"barchan", 30, 12, 0.0002, 2650, V, spread(-110)},                     // south-east Rub al Khali
    {"ridges", 30, 50, 0.0002, 2650, V, second(-70, 140)},                 // Liwa: north-west, and south in summer
    {"linear", 30, 31, 0.0002, 2650, V, {{-50, 7, V}, {-20, 7, V}, {80, 7, V}, {110, 7, V}}},    // Rub al Khali; sand goes toward 30 degrees
    {"star", 30, 40, 0.0002, 2650, V, {{10, 12, V}, {130, 9, V}, {250, 9, V}}}};  // Grand Erg Oriental
  for (const Case& c : cases) if (argv[1] == std::string(c.name)) {
    Sand s; s.grain = c.grain; s.grain_density = c.grain_density;
    int n = argc > 3 ? atoi(argv[3]) : 512, first = argc > 4 ? atoi(argv[4]) : 1000, later = argc > 5 ? atoi(argv[5]) : 200, start = n;
    while (start > 32 && c.cell * n / start < 2 * c.depth) start /= 2;  // the first cells are a twentieth of the spacing that this much sand can reach
    double yearly = 0, years = 0; for (auto& w : c.year) yearly += w.moves;
    SandPatch p(start, c.cell * n / start, s, c.year);
    std::fill(p.depth.begin(), p.depth.end(), float(c.depth));
    auto disturb = [&] { for (int y = 0; y < p.n; y++) for (int x = 0; x < p.n; x++) p.depth[size_t(y) * p.n + x] *= float(1 + 0.02 * std::min(1.0, p.cell / c.depth) * disturbance(uint64_t(p.n), 0, x, y)); };
    disturb();
    double before = p.total(); auto t = std::chrono::steady_clock::now(); p.run(first); years += first * p.step_sand() / yearly;
    while (p.n < n) p = p.finer(), disturb(), p.run(later), years += later * p.step_sand() / yearly;
    double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count(); p.settle(60);
    float low = 1e9, high = -1e9; for (float d : p.depth) low = std::min(low, d), high = std::max(high, d);
    printf("%s: cells from %g to %g m, %.0f years, lag %.2f m, depth %.2f to %.2f m, sand changed by %.2g of all, %.1f s\n", c.name, c.cell * n / start, c.cell, years, s.lag(), low, high, p.total() / before - 1, took);
    FILE* f = fopen((argv[2] + ("/" + std::string(c.name)) + ".depth.f32").c_str(), "wb"); if (!f) return 1;
    fwrite(p.depth.data(), 4, p.depth.size(), f); fclose(f);
    return 0;
  }
  return fprintf(stderr, "unknown case\n"), 2;
}
