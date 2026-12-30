// Volcanoes on Vesper, built flow by flow from almost flat ground.
// Usage: volcano <folder> <width m> <cell m> <km3> [km3...] [in <width m> <km3>...]
// Each further amount of lava runs on cells half as wide as before. "in" goes on with only a square around the first volcano.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <string>
#include "../state/sphere.hpp"
#include "lava.hpp"
using namespace cw;
int main(int argc, char** argv) {
  if (argc < 5) return puts("volcano <folder> <width m> <cell m> <km3> [km3...] [in <width m> <km3>...]"), 1;
  std::string folder = argv[1]; double width = atof(argv[2]), cell = atof(argv[3]); int n = int(width / cell);
  Ground g(n, cell); LavaRules rules;
  for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) g.height[y * n + x] = g.first[y * n + x] = float(0.5 * disturbance(7, 0, int64_t(x * cell / 1000), int64_t(y * cell / 1000)));  // half a metre, all the chance there is
  Crust crust(g, rules);
  // Magma gathers where a little more of it rises; what one store takes is missing around it.
  const int m = 40; std::vector<double> melt(m * m, 1); std::vector<Volcano> volcanoes; std::vector<double> share;
  for (int k = 0; k < m * m; k++) melt[k] += 0.02 * disturbance(11, 0, k % m, k / m);
  for (;;) {
    int best = 0; double most = 0;
    for (int k = 0; k < m * m; k++) { double x = (k % m + 0.5) / m, y = (k / m + 0.5) / m, edge = std::min({x, 1 - x, y, 1 - y}) * width; if (edge > 0.6 * rules.spacing && melt[k] > most) most = melt[k], best = k; }
    if (most < rules.late) break;
    double x = (best % m + 0.5) * width / m, y = (best / m + 0.5) * width / m;
    for (int k = 0; k < m * m; k++) { double d = std::hypot((k % m + 0.5) * width / m - x, (k / m + 0.5) * width / m - y) / rules.spacing; melt[k] -= most * std::exp(-d * d); }
    volcanoes.emplace_back(g, rules, x, y); share.push_back(most * most); printf("store at %.0f %.0f km, share %.2f\n", x / 1000, y / 1000, share.back());
  }
  auto save = [&](const char* name, const std::vector<float>& f) { FILE* o = fopen((folder + "/" + name + ".f32").c_str(), "wb"); if (!o) { perror(name); exit(1); } fwrite(f.data(), 4, f.size(), o); fclose(o); };
  FILE* log = fopen((folder + "/eruptions.csv").c_str(), "w"); if (!log) return perror("eruptions.csv"), 1;
  fputs("number,x,y,volume,away,area,fallen\n", log); auto start = std::chrono::steady_clock::now(); auto spent = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count(); };
  double total = 0, lava = 0, shown = 0; int count = 0;
  bool whole = true;
  for (int stage = 4; stage < argc; stage++) {
    if (argv[stage] == std::string("in")) {
      if (stage + 2 >= argc) return puts("in <width m> <km3>"), 1;
      int before = g.n, m = int(atof(argv[stage + 1]) / g.cell), x = std::clamp(int(volcanoes[0].x0 / g.cell) - m / 2, 0, before - m), y = std::clamp(int(volcanoes[0].y0 / g.cell) - m / 2, 0, before - m);
      while (volcanoes.size() > 1) volcanoes.pop_back();
      g.crop(x, y, m); volcanoes[0].crop(before, x, y); whole = false; stage += 2;
    }
  if (stage > 4) { g.refine(); for (auto& v : volcanoes) v.refine(); }
    for (total += atof(argv[stage]) * 1e9; lava < total;) {
      size_t next = 0; for (size_t k = 1; k < volcanoes.size(); k++) if (volcanoes[k].erupted / share[k] < volcanoes[next].erupted / share[next]) next = k;  // the one with most magma waiting
      Eruption e = volcanoes[next].erupt(++count); lava += e.volume; if (whole && count % 20 == 0) crust.sink();
      fprintf(log, "%d,%.0f,%.0f,%.4g,%.0f,%.4g,%.4g\n", e.number, e.x, e.y, e.volume, e.away, e.area, e.fallen);
      if (spent() > shown + 20 || lava >= total) {
        shown = spent(); float top = 0; for (float h : g.height) top = std::max(top, h);
        printf("%.0f m cells: %d eruptions, %.0f km3, top %.0f m, %.0f s\n", g.cell, count, lava / 1e9, top, shown); fflush(stdout); fflush(log);
        for (auto [name, f] : {std::pair{"height", &g.height}, {"born", &g.born}, {"thick", &g.thick}, {"way_x", &g.way_x}, {"way_y", &g.way_y}, {"loose", &g.loose}}) save(name, *f);
      }
    }
  }
  fclose(log);
}
