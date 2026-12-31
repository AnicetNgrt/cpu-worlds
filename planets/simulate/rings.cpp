// rings <out.rings> <pieces of each density> <piece.blocks>...: the ring for the game, one file of about 14 MB. Spreads the ice for its whole life, with the pull of its moons;
// gives it the fine structure of its zones; adds the simulated pieces of ring_blocks.cpp, from thin to dense.
#include "../state/sphere.hpp"
#include "rings.hpp"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
namespace cw {
void Rings::simulate() {
  const double wide = 4000; const int64_t n = int64_t((outer - inner) / wide); std::vector<double> m(n), push(n + 1);
  // The torn moon left most of its ice where it broke, at 1.7 radii. It spread as a broad heap.
  auto at = [&](int64_t i) { return inner + (double(i) + 0.5) * wide; };
  for (int64_t i = 0; i < n; i++) { double q = (at(i) - 27e6) / 4.2e6; m[i] = 2200 * std::exp(-q * q); }
  // Pull of the moons, per kg/m2 of sheet, on every edge between two cells: N m / m. (Goldreich and Tremaine 1980)
  for (auto& s : moons) {
    const double ratio2 = std::pow(s.mass / planet, 2), hill = s.orbit * std::cbrt(s.mass / planet / 3);
    for (int64_t i = 0; i <= n; i++) {
      double r = inner + double(i) * wide, x = r - s.orbit;
      if (s.orbit < outer && std::fabs(x) < 0.02 * s.orbit) push[i] += (x > 0 ? 1 : -1) * 2.5 * ratio2 * std::pow(turn(r) * r * r, 2) * std::pow(r / std::max(std::fabs(x), 2 * hill), 4) / r;
    }
    for (int k = 2; k < 60; k++) {
      double r = s.orbit * std::pow((k - 1.0) / k, 2 / 3.0), total = 8.46 * k * k * ratio2 * std::pow(turn(r) * r * r, 2), w = 12e3;
      if (r < inner || r > outer || (s.orbit < outer && s.orbit - r < 0.02 * s.orbit)) continue;
      for (int64_t i = 0; i <= n; i++) { double q = (inner + double(i) * wide - r) / w; if (std::fabs(q) < 5) push[i] -= total * std::exp(-0.5 * q * q) / (w * 2.5066); }
    }
  }
  double start = 0; for (int64_t i = 0; i < n; i++) start += m[i] * 2 * PI * at(i) * wide;
  // Implicit steps: the new sheet everywhere at once, so that long steps stay stable and nothing goes below zero.
  double time = 0, dt = 1e9; int64_t steps = 0; std::vector<double> twist(n), lo(n), mid(n), hi(n), old;
  while (time < age) {
    dt = std::min({dt * 1.03, age / 4000, age - time}); old = m;
    for (int round = 0; round < 3; round++) {
      for (int64_t i = 0; i < n; i++) { double r = at(i); twist[i] = 3 * PI * stir(r, m[i]) * turn(r) * r * r / wide; lo[i] = hi[i] = 0; mid[i] = 2 * PI * r * wide / dt; }
      for (int64_t i = 0; i < n; i++) {  // kg/s outward through the edge between i - 1 and i = a * m[i - 1] - b * m[i]
        double r = inner + double(i) * wide, k = 1 / (0.5 * r * turn(r)), a = i ? k * (twist[i - 1] + std::max(push[i], 0.0)) : 0, b = k * (twist[i] + std::max(-push[i], 0.0));
        mid[i] += b; lo[i] -= a; if (i) mid[i - 1] += a, hi[i - 1] -= b; else mid[n - 1] += twist[n - 1] / (0.5 * outer * turn(outer));  // free at both ends: the inner rim falls into the planet's air
      }
      std::vector<double> c(n), d(n);
      for (int64_t i = 0; i < n; i++) { double q = mid[i] - (i ? lo[i] * c[i - 1] : 0); c[i] = hi[i] / q; d[i] = (old[i] * 2 * PI * at(i) * wide / dt - (i ? lo[i] * d[i - 1] : 0)) / q; }
      for (int64_t i = n - 1; i >= 0; i--) d[i] -= i + 1 < n ? c[i] * d[i + 1] : 0;
      for (int64_t i = 0; i < n; i++) m[i] = 0.5 * (round == 0 ? d[i] + d[i] : m[i] + d[i]);
    }
    time += dt; steps++;
  }
  double left = 0; for (int64_t i = 0; i < n; i++) left += m[i] * 2 * PI * at(i) * wide;
  sheet.resize(size_t((outer - inner) / step));
  for (size_t i = 0; i < sheet.size(); i++) { double x = (double(i) + 0.5) * step / wide - 0.5; int64_t k = std::clamp<int64_t>(int64_t(x), 0, n - 2); sheet[i] = float(std::max(0.0, m[k] + (x - double(k)) * (m[k + 1] - m[k]))); }
  // Spiral waves: Shu 1984. Their strength is the pull that starts them, their end is the stirring of the sheet.
  for (auto& s : moons) for (int k = 2; k < 200; k++) {
    double r = s.orbit * std::pow((k - 1.0) / k, 2 / 3.0); if (r < inner || r > outer - 1e5) continue;
    double mass = 0; for (int j = 1; j <= 20; j++) mass += sheet[size_t((r - inner) / step) + j] / 20;
    if (mass < 20) continue;
    double w = turn(r), D = 3 * (k - 1) * w * w, total = 8.46 * k * k * std::pow(s.mass / planet, 2) * std::pow(w * r * r, 2) * mass;
    Wave v{r, double(k), turn(s.orbit), D / (4 * PI * G * mass * r), 0, 0};
    v.height = std::sqrt(total / (k * r * PI * PI * G)) / mass;
    v.fade = std::cbrt(2.3 * stir(r, mass) * std::pow(2 * v.speed, 2) / 3 * w / (PI * G * mass));
    v.height = std::min(v.height, 0.8 * v.fade / (2 * v.speed) * 1.6);  // a wave cannot dig deeper than the sheet
    waves.push_back(v);
  }
  std::sort(waves.begin(), waves.end(), [](const Wave& a, const Wave& b) { return a.r < b.r; });
  printf("%lld steps, ice %.3g kg, %.1f%% fell into the planet, %zu spiral waves\n", (long long)steps, left, 100 * (1 - left / start), waves.size());
}
// The live game wins: where its zones begin and end (km) and how much ice lies in them. Thin inner ring, dense ring up to the moon that goes round
// once in two turns, a dark division, the outer ring with two gaps kept open by moons, a last narrow ringlet.
struct Part { double from, to, a, b, edge, bands, wide, share; };  // kg/m2 at both ends, width of the rim, strength, usual width (km) and share of its dense bands
const Part parts[] = {
  {19010, 21508, 12, 70, 300, .3, 160, .3}, {21508, 23889, 75, 150, 30, .55, 130, .28}, {24162, 26300, 560, 1100, 6, .75, 60, .5}, {26300, 29276, 1100, 1800, 1, .85, 110, .52},
  {29290, 30733, 60, 120, 2, .8, 60, .35}, {30733, 32741, 420, 520, 1, .48, 35, .5}, {32839, 33925, 360, 380, 2, .5, 30, .5}, {33977, 34417, 300, 270, 2, .5, 30, .5}, {34717, 34761, 190, 190, 14, .2, 8, .5}};
// A sheet that is stable only when dense or when thin parts by itself into bands (Cahn and Hilliard 1958; for rings Salo and Schmidt 2010). Bands swallow their neighbours and grow.
std::vector<double> bands(int64_t n, double share, int seed) {
  std::vector<double> c(n), p(n); const double mean = 2 * share - 1;
  for (int64_t i = 0; i < n; i++) c[i] = mean + 0.3 * cw::disturbance(5, 1, i, seed);
  for (int s = 0; s < 90000; s++) {
#pragma omp simd
    for (int64_t i = 1; i < n - 1; i++) p[i] = c[i] * c[i] * c[i] - c[i] - (c[i + 1] - 2 * c[i] + c[i - 1]);
    p[0] = p[1]; p[n - 1] = p[n - 2];
#pragma omp simd
    for (int64_t i = 1; i < n - 1; i++) c[i] += 0.05 * (p[i + 1] - 2 * p[i] + p[i - 1]);
  }
  return c;
}
double ease(double x) { x = std::clamp(x, 0., 1.); return x * x * (3 - 2 * x); }
}  // namespace cw
int main(int argc, char** argv) {
  using namespace cw;
  if (argc < 4) return fprintf(stderr, "rings <out.rings> <pieces of each density> <piece.blocks>...\n"), 2;
  Rings ring; ring.simulate();
  const int64_t n = 1 << 16; const double left = 18.75e6, step = 16.5e6 / double(n); std::vector<double> ice(n);
  int seed = 0;
  for (auto& p : parts) {
    // Bands of three sizes, each from its own run: wide ones, and finer ones on them.
    std::vector<double> fine[3]; for (int k = 0; k < 3; k++) fine[k] = bands(3000, p.share, ++seed);
    // How long the bands had time to grow differs from place to place, so their width does: from a third to three times the usual.
    double way = 0;
    for (int64_t i = 0; i < n; i++) {
      const double km = (left + (double(i) + .5) * step) / 1e3; if (km < p.from - 160 || km > p.to + 160) continue;
      auto slow = [&](double wide, int k) { const double q = (km - p.from) / wide + 9, e = q - std::floor(q); const double a = disturbance(5, 2, int64_t(q), 40 * seed + k), z = disturbance(5, 2, int64_t(q) + 1, 40 * seed + k); return a + (z - a) * ease(e); };
      way += step / 1e3 * std::exp(-1.1 * (slow(3.1 * p.wide, 1) + .7 * slow(1.13 * p.wide, 2)));
      const double in = ease((km - p.from) / p.edge + .5) * (1 - ease((km - p.to) / std::min(p.edge, 1.) + .5)); if (in <= 0) continue;
      // Four sizes. Where dense meets thin the edge is sharp, some hundred metres to a few km; busy stretches lie beside calm ones.
      double b = 0; const double strength[4] = {.55, .42, .34, .26}, size[4] = {1, .29, .083, .023};
      for (int k = 0; k < 4; k++) {
        const double x = way / (p.wide * size[k]) * 22 + 37 * k, w = std::fmod(x, 2990.); const int64_t j = int64_t(w); const double v = fine[k % 3][j] + (w - double(j)) * (fine[k % 3][j + 1] - fine[k % 3][j]);
        const double busy = k ? 1.7 * ease(.5 + .8 * slow(p.wide * size[k] * 2.7, 3 + k)) : 1; b += strength[k] * busy * (.7 * std::tanh(5 * v) + .3 * v);
      }
      ice[i] += in * (p.a + (p.b - p.a) * (km - p.from) / (p.to - p.from)) * (1 + p.bands * b > .4 ? 1 + p.bands * b : .4 * std::exp((.6 + p.bands * b) / .4));  // never quite empty
    }
  }
  // Spiral waves of the moons, with the ice that lies there: sharp crests, flat troughs, shorter and shorter until bumps end them (Shu 1984).
  std::vector<double> crest(n, 1); int many = 0;
  for (auto& s : ring.moons) for (int m = 2; m < 220; m++) {
    const double r = s.orbit * std::pow((m - 1.) / m, 2 / 3.); if (r < left || r > left + step * double(n) - 1e5 || (s.orbit < 35.3e6 && s.orbit - r < 5e4)) continue;
    double mass = 0; const int64_t at = int64_t((r - left) / step); for (int j = 4; j < 84; j++) mass += ice[std::min(n - 1, at + j)] / 80; if (mass < 15 || ice[at] < 15) continue;
    const double w = ring.turn(r), speed = 3 * (m - 1) * w * w / (4 * Rings::PI * Rings::G * mass * r), total = 8.46 * m * m * std::pow(s.mass / ring.planet, 2) * std::pow(w * r * r, 2) * mass;
    const double grow = std::sqrt(total / (m * r * Rings::PI * Rings::PI * Rings::G)) / mass, fade = std::cbrt(2.3 * std::min(ring.stir(r, mass), .012) * std::pow(2 * speed, 2) / 3 * w / (Rings::PI * Rings::G * mass)); many++;
    for (int64_t i = at; i < n; i++) {
      const double d = left + (double(i) + .5) * step - r, x = d * fade; if (x > 2) break; if (d < 0) continue;
      const double k = 2 * speed * d, seen = 1 / (1 + .05 * k * k * step * step), high = std::min(.82, grow * k * std::exp(-x * x * x) * seen), c = std::cos(speed * d * d);
      crest[i] *= std::sqrt(1 - high * high) / (1 - high * c);
    }
  }
  // Bending waves: a moon on a tilted path lifts the sheet up and down where blocks bob in step with it. They run inward, tighter and tighter (Shu,
  // Cuzzi and Lissauer 1983). Under a low sun their slopes are bright and dark. Lift by the moon's mass and tilt, measured by the one of Mimas.
  std::vector<double> lean(n, 0); const double tilt[] = {0, 0, .004, .026};  // chosen: sine of each moon's tilt
  for (size_t k = 0; k < ring.moons.size(); k++) for (int m = 2; m < 60 && tilt[k] > 0; m++) {
    const auto& s = ring.moons[k]; const double r = s.orbit * std::pow((m - 1.) / (m + 1), 2 / 3.); if (r < left + 1e6 || r > left + step * double(n) - 1e5) continue;
    const int64_t at = int64_t((r - left) / step); double mass = 0; for (int j = 4; j < 84; j++) mass += ice[at - j] / 80; if (mass < 15) continue;
    const double w = ring.turn(r), speed = 3 * (m - 1) * w * w / (4 * Rings::PI * Rings::G * mass * r), fade = std::cbrt(2.3 * std::min(ring.stir(r, mass), .012) * std::pow(2 * speed, 2) / 3 * w / (Rings::PI * Rings::G * mass));
    const double high = std::min(.1, .06 * s.mass / 1.8e18 * tilt[k] / .026 * std::sqrt(m / 4. * 400 / mass));
    for (int64_t i = at; i >= 0; i--) { const double d = r - left - (double(i) + .5) * step, x = d * fade; if (x > 2) break; if (d < 0) continue; const double turn = 2 * speed * d * step; lean[i] += high * 1.6 * x * std::exp(-x * x * x) / (1 + .1 * turn * turn) * std::cos(speed * d * d); }
  }
  FILE* f = fopen(argv[1], "wb"); if (!f) return perror(argv[1]), 1;
  const int head[3] = {int(n), argc - 3, atoi(argv[2])}; fwrite("RINGS004", 1, 8, f); fwrite(head, 4, 3, f);
  std::vector<double> inside; for (auto& m : ring.moons) if (m.orbit < 35.3e6) inside.insert(inside.end(), {m.orbit, m.mass / ring.planet});  // the drawing lets these pull the edges of their gaps into waves
  const int near = int(inside.size() / 2); fwrite(&near, 4, 1, f); fwrite(inside.data(), 8, inside.size(), f);
  std::vector<uint16_t> line(4 * size_t(n)); double total = 0;
  for (int64_t i = 0; i < n; i++) {
    const double r = left + (double(i) + .5) * step, sheet = ice[i] * std::clamp(crest[i], .15, 3.), shade = std::min(5.9, sheet * ring.cover()); total += sheet * 2 * Rings::PI * r * step;
    // Dark dust falls from space evenly everywhere: the thinner the ice, the larger its share and the browner the blocks. The finest ice powder is swept up where blocks are many, and stays in gaps.
    const double clean = ice[i] / (ice[i] + 500), halo = ease((r - 18.85e6) / 4e5) * (1 - ease((r - 34.7e6) / 3.5e5)), powder = halo * (.0009 + .006 * shade / (1 + 4 * shade)) + .010 * ease(1 - std::fabs(r - 34.739e6) / 3e4);
    line[4 * i] = uint16_t(shade / 6 * 65535 + .5); line[4 * i + 1] = uint16_t(clean * 65535 + .5); line[4 * i + 2] = uint16_t(std::min(1., powder * 50) * 65535 + .5); line[4 * i + 3] = uint16_t(std::clamp(lean[i] * 2 + .5, 0., 1.) * 65535 + .5);
  }
  fwrite(line.data(), 2, line.size(), f); printf("%d waves, %.3g kg of ice\n", many, total);
  for (int k = 3; k < argc; k++) {  // each piece: blocks, how far its neighbour outward has slipped, then x y z radius
    FILE* g = fopen(argv[k], "rb"); double h[6]; if (!g || fread(h, 8, 6, g) != 6) return perror(argv[k]), 1;
    std::vector<float> b(size_t(h[5]) * 4), keep; if (fread(b.data(), 4, b.size(), g) != b.size()) return fprintf(stderr, "%s is cut short\n", argv[k]), 1; fclose(g);
    for (size_t i = 0; i < b.size(); i += 4) if (std::fabs(b[i + 2]) < 28) keep.insert(keep.end(), &b[i], &b[i] + 4);  // a few blocks fly far off and come back
    const int blocks = int(keep.size() / 4); const float slip = float(h[2]); fwrite(&blocks, 4, 1, f); fwrite(&slip, 4, 1, f); fwrite(keep.data(), 4, keep.size(), f); printf("%s: %d blocks of %zu\n", argv[k], blocks, b.size() / 4);
  }
  fclose(f);
}
