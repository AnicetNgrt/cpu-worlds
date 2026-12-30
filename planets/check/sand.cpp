// Grows dune fields for comparison with real ones. Usage: sand <case> <out folder> [cells] [later steps]. Writes <case>.depth.f32 and prints the balance.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include "../refine/sand.hpp"
#include "../state/sphere.hpp"
using namespace cw;
struct Case { const char* name; double age, cell, depth, grain, grain_density; std::vector<Wind> year, past; };  // past: an older climate that made the first heaps
int main(int argc, char** argv) {
  if (argc < 3) return fprintf(stderr, "usage: sand <case> <folder> [cells] [later steps]\n"), 2;
  const double V = 1.9;  // friction speed over the threshold on sand-moving days
  const Case cases[] = {  // name, age (how uneven the sand gets on the first cells), cell, mean depth, grain, grain density, winds. Directions as in the real field beside it
    {"crescent", 1.4, 1, 2.1, 0.0004, 2310, {{20, 27, V}, {-90, 6, V}}},                 // White Sands: south-west, and north in winter
    {"barchan", 2, 15, 12, 0.0002, 2650, {{-110, 27, V}}},                     // south-east Rub al Khali
    {"ridges", 0.8, 15, 50, 0.0002, 2650, {{-70, 27, V}, {70, 6, V}}},                 // Liwa: north-west, and south in summer
    {"linear", 0.7, 15, 31, 0.0002, 2650, {{-35, 14, V}, {95, 14, V}}},    // Rub al Khali; sand goes toward 30 degrees
    {"star", 2, 15, 20, 0.0002, 2650, {{10, 12, V}, {130, 9, V}, {250, 9, V}}, {{10, 27, V}}}};  // Grand Erg Oriental
  for (const Case& c : cases) if (argv[1] == std::string(c.name)) {
    Sand s; s.grain = c.grain; s.grain_density = c.grain_density;
    int n = argc > 3 ? atoi(argv[3]) : 1024, first = 0, later = argc > 4 ? atoi(argv[4]) : 200, start = n;
    while (start > 32 && c.cell * n / start < 2 * c.depth) start /= 2;  // the first cells are a twentieth of the spacing that this much sand can reach
    double yearly = 0, years = 0; for (auto& w : c.year) yearly += w.moves;
    SandPatch p(start, c.cell * n / start, s, c.past.empty() ? c.year : c.past);
    std::fill(p.depth.begin(), p.depth.end(), float(c.depth));
    auto disturb = [&] { for (int y = 0; y < p.n; y++) for (int x = 0; x < p.n; x++) p.depth[size_t(y) * p.n + x] *= float(1 + 0.02 * std::min(1.0, p.cell / c.depth) * disturbance(uint64_t(p.n), 0, x, y)); };
    disturb();
    double before = p.total(); auto t = std::chrono::steady_clock::now(); for (; p.uneven() < c.age && first < 6000; first += 20) p.run(20);
    if (!c.past.empty()) p.blow(c.year), p.run(300), first += 300;
    years += first * p.step_sand() / yearly;
    while (p.n < n) p = p.finer(), disturb(), p.run(later), years += later * p.step_sand() / yearly;
    double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count(); p.settle(1500);
    float low = 1e9, high = -1e9; for (float d : p.depth) low = std::min(low, d), high = std::max(high, d);
    printf("%s: %d steps, uneven %.2f, cells from %g to %g m, %.0f years, lag %.2f m, depth %.2f to %.2f m, sand changed by %.2g of all, %.1f s\n", c.name, first, p.uneven(), c.cell * n / start, c.cell, years, s.lag(), low, high, p.total() / before - 1, took);
    FILE* f = fopen((argv[2] + ("/" + std::string(c.name)) + ".depth.f32").c_str(), "wb"); if (!f) return 1;
    fwrite(p.depth.data(), 4, p.depth.size(), f); fclose(f);
    return 0;
  }
  return fprintf(stderr, "unknown case\n"), 2;
}
