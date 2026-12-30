// rings <folder>: spreads the ring for its whole life, with the pull of its moons, and writes <folder>/rings.f32: kg/m2 every 2 km.
#include "rings.hpp"
#include <chrono>
#include <cstdio>
#include <string>
namespace cw {
void Rings::simulate() {
  const double wide = 4000; const int64_t n = int64_t((outer - inner) / wide); std::vector<double> m(n), push(n + 1);
  // The torn moon left most of its ice where it broke, at 1.95 radii. It spread as a broad heap.
  auto at = [&](int64_t i) { return inner + (double(i) + 0.5) * wide; };
  for (int64_t i = 0; i < n; i++) { double q = (at(i) - 31e6) / 6.5e6; m[i] = 2200 * std::exp(-q * q); }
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
}  // namespace cw
int main(int argc, char** argv) {
  using namespace cw;
  if (argc != 2) return fprintf(stderr, "rings <folder>\n"), 2;
  Rings r; r.simulate();
  FILE* f = fopen((std::string(argv[1]) + "/rings.f32").c_str(), "wb"); if (!f) return perror(argv[1]), 1;
  const double fine = 500; std::vector<float> line; for (double x = r.inner; x < r.outer; x += fine) line.push_back(float(r.sample(x, 0, 0, fine)));
  fwrite(line.data(), 4, line.size(), f); fclose(f);
  bool in = false; for (size_t i = 0; i < r.sheet.size(); i++) if ((r.sheet[i] > 20) != in) { in = !in; printf("%s at %.0f km\n", in ? "ring starts" : "ring ends", (r.inner + double(i) * r.step) / 1e3); }
  for (double km = 21000; km < 46000; km += 1500) { double s = r.sheet[size_t((km * 1e3 - r.inner) / r.step)]; printf("%.0f km: %.0f kg/m2, shade %.2f, clumps every %.0f m\n", km, s, s * r.cover(), 4 * Rings::PI * Rings::PI * Rings::G * s / std::pow(r.turn(km * 1e3), 2)); }
  auto t0 = std::chrono::steady_clock::now(); double sum = 0; const int many = 4'000'000; uint64_t h = 1;
  for (int i = 0; i < many; i++) { h = h * 6364136223846793005ull + 1442695040888963407ull; sum += r.sample(r.inner + double(h >> 40) * (r.outer - r.inner) / (1 << 24), double(h & 1023), 0, 100); }
  printf("one sample: %.0f ns (%.1f)\n", std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() * 1e9 / many, sum / many);
}
