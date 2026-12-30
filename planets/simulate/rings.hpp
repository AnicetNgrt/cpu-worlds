// Rings of ice blocks around a planet. Science and numbers: rules/aurelia.md.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
namespace cw {
struct Moon { double orbit, mass; };  // m, kg
struct Rings {
  // Chosen: planet mass, edges at the start, ice density, block sizes, age. The rest follows.
  double planet = 1.7156e25, inner = 18.75e6, outer = 37e6, ice = 600, smallest = 0.01, largest = 8, age = 3.15e15;
  std::vector<Moon> moons{{32.79e6, 2e14}, {33.95e6, 6e13}, {38.15e6, 5e16}, {46.46e6, 1.8e18}};  // 4, 3, 27 and 90 km in radius
  double step = 2000;            // m between two values of `sheet`
  std::vector<float> sheet;      // kg of ice per m2, average around the ring
  struct Wave { double r, m, rate, speed, height, fade; };  // where it starts, arms, turns of the pattern, D / (4 pi G sigma r), growth, damping
  std::vector<Wave> waves;

  static constexpr double G = 6.674e-11, PI = 3.14159265358979323846;
  double turn(double r) const { return std::sqrt(G * planet / (r * r * r)); }  // rad/s
  double thickness(double r, double mass) const { return std::max(2 * largest, 2 * PI * G * mass / (turn(r) * turn(r))); }  // m
  // Shadow of 1 kg of ice: blocks from smallest to largest, numbers falling as size^-3.
  double cover() const { return 0.75 * std::log(largest / smallest) / (ice * (largest - smallest)); }  // m2/kg
  double stir(double r, double mass) const {  // m2/s, clumps push the sheet apart (Daisaka and others 2001) plus plain bumping
    double hill = 0.5 * r * std::cbrt(8 * PI * ice / (9 * planet)), g = G * mass, w = turn(r);
    return 26 * std::pow(hill, 5) * g * g / (w * w * w) + w * mass * mass / (ice * ice);
  }
  void simulate();  // fills sheet and waves

  // kg/m2 at distance r and angle a (rad) at time t (s), averaged over `size` metres. About 20 to 60 ns.
  double sample(double r, double a, double t, double size) const {
    double x = (r - inner) / step - 0.5; int64_t n = int64_t(sheet.size());
    if (x < 0 || x >= double(n - 1)) return 0;
    int64_t i = int64_t(x); double f = x - double(i), mass = sheet[i] + f * (sheet[i + 1] - sheet[i]);
    if (size > 2 * step) { int64_t h = std::min<int64_t>(int64_t(size / step / 2), 8); mass = 0; for (int64_t k = -h; k <= h; k++) mass += sheet[std::clamp<int64_t>(i + k * int64_t(std::max(1.0, size / step / 2 / double(h))), 0, n - 1)]; mass /= double(2 * h + 1); }
    double ripple = 0;
    auto w = std::upper_bound(waves.begin(), waves.end(), r, [](double q, const Wave& v) { return q < v.r; });  // a wave runs outward from its start
    for (int k = 0; k < 6 && w != waves.begin(); k++) {
      --w; double d = r - w->r, near = d * w->fade; if (near > 2) continue;
      double k1 = 2 * w->speed * d, seen = 1 / (1 + 0.1 * k1 * k1 * size * size);
      ripple += w->height * k1 * std::exp(-near * near * near) * seen * std::cos(w->speed * d * d + w->m * (a - w->rate * t));
    }
    return mass * std::max(0.05, 1 + ripple);
  }
};
}  // namespace cw
