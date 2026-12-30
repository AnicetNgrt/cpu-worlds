// Accuracy of the deep air of the gas planet (simulate/gas_deep.hpp) against two exact answers.
#include <cstdio>
#include "../simulate/gas_deep.hpp"
int main() {
  using namespace cw; const double R = 1.6e7, turn = 2 * M_PI / 28800, day = 28800, speed = 30; bool good = true;
  // A wave with one degree l on the turning sphere keeps its shape and drifts by -2 turn / (l (l + 1)) per second (Haurwitz 1940).
  const int l = 5; auto wave = [&](V3 d, double time) { double a = std::atan2(d.y, d.x) + 2 * turn / (l * (l + 1)) * time, s = std::hypot(d.x, d.y); return speed * R / l * s * s * s * s * d.z * std::cos(4 * a); };
  double last[2] = {1, 1};
  for (int n : {64, 128, 256}) {
    Deep air(n, R, turn); auto each = [&](auto f) { for (int q = 0; q < 6; q++) for (int64_t j = 0; j < n; j++) for (int64_t i = 0; i < n; i++) f(size_t(q * air.W * air.W + air.at(i, j)), air.s->dir(q, i, j)); };
    auto off = [&](const std::vector<float>& a, double time, double scale) { double mean = 0, e = 0, t = 0; each([&](size_t c, V3 d) { mean += a[c] - scale * wave(d, time); }); mean /= 6. * n * n; each([&](size_t c, V3 d) { double w = scale * wave(d, time), x = a[c] - w - mean; e += x * x; t += w * w; }); return std::sqrt(e / t); };
    const double scale = -l * (l + 1) / (R * R); each([&](size_t c, V3 d) { air.spin[c] = float(scale * wave(d, 0)); });
    air.wind(12); const double e0 = off(air.stream, 0, 1);
    std::vector<float> still(air.spin.size(), 0.f); const int steps = 24 * n / 64; for (int k = 0; k < steps; k++) air.step(day / steps, still, 0);
    const double e1 = off(air.spin, day, scale); const bool ok = e0 < last[0] / 2 && e1 < last[1] / 1.3; good &= ok; last[0] = e0; last[1] = e1;
    printf("%3d cells: wind from spin off by %.1e, wave after one rotation off by %.1f%%  %s\n", n, e0, 100 * e1, ok ? "ok" : "TOO LARGE");
  }
  return good ? 0 : 1;
}
