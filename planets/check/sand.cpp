// Grows dune fields for comparison with real ones. Usage: sand <case> <out folder> [cells] [steps]. Writes <case>.f32 (height), <case>.depth.f32 and prints the balance.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include "../refine/sand.hpp"
#include "../state/sphere.hpp"
using namespace cw;
struct Case { const char* name; double cell, depth, grain, grain_density, speed; int steps, turn; std::vector<Wind> year; };
int main(int argc, char** argv) {
  if (argc < 3) return fprintf(stderr, "usage: sand <case> <folder> [cells] [steps]\n"), 2;
  const double V = 1.6;  // friction speed over the threshold on sand-moving days
  auto spread = [&](double d) { return std::vector<Wind>{{d - 15, 0.25, V}, {d, 0.5, V}, {d + 15, 0.25, V}}; };
  const Case cases[] = {  // name, cell, mean depth, grain, grain density, wind, steps, steps per year of winds, winds. Directions as in the real field beside it
    {"crescent", 2, 4, 0.0004, 2310, V, 5000, 60, spread(20)},                       // White Sands
    {"parabolic", 2, 1.5, 0.0004, 2310, V, 5000, 60, spread(20)},
    {"barchan", 30, 8, 0.0002, 2650, V, 4000, 60, spread(-110)},                     // south-east Rub al Khali
    {"ridges", 30, 60, 0.0002, 2650, V, 4000, 60, spread(-70)},                      // Liwa
    {"linear", 30, 35, 0.0002, 2650, V, 4000, 80, {{-30, 0.5, V}, {90, 0.5, V}}},    // Rub al Khali; sand goes toward 30 degrees
    {"star", 30, 40, 0.0002, 2650, V, 4000, 120, {{10, 0.4, V}, {130, 0.3, V}, {250, 0.3, V}}}};  // Grand Erg Oriental
  for (const Case& c : cases) if (argv[1] == std::string(c.name)) {
    Sand s; s.grain = c.grain; s.grain_density = c.grain_density;
    int n = argc > 3 ? atoi(argv[3]) : 1024, steps = argc > 4 ? atoi(argv[4]) : c.steps; SandPatch p(n, c.cell, s);
    for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) p.depth[size_t(y) * n + x] = float(c.depth + 0.05 * disturbance(7, 0, x, y));
    double before = p.total(); auto t = std::chrono::steady_clock::now(); p.run(c.year, steps, c.turn);
    double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count(); p.settle(200);
    float low = 1e9, high = -1e9; for (float d : p.depth) low = std::min(low, d), high = std::max(high, d);
    printf("%s: %d cells of %g m, %d steps, %.0f years, lag %.2f m, depth %.2f to %.2f m, sand changed by %.2g of all, %.1f ns per cell and step\n", c.name, n, c.cell, steps,
           steps * p.step_sand() / s.flux(c.speed * s.threshold()) / 3.156e7, s.lag(), low, high, p.total() / before - 1, took * 1e9 / steps / n / n);
    for (auto [end, field] : {std::pair{".depth.f32", &p.depth}}) { FILE* f = fopen((argv[2] + ("/" + std::string(c.name)) + end).c_str(), "wb"); if (!f) return 1; fwrite(field->data(), 4, field->size(), f); fclose(f); }
    return 0;
  }
  return fprintf(stderr, "unknown case\n"), 2;
}
