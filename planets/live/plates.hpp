// The plates of the live Pelagos and how they moved. Every place near a border, now or long ago, was pushed or torn there.
// Include after core.h and terrain.hpp of the game. Points are unit vectors in the game's axes, lengths are metres.
#pragma once
#include <algorithm>
#include <vector>
#include "../state/sphere.hpp"
namespace cw::live {
namespace lith = peri::geo::lithosphere;
inline double step(double a, double b, double x) { x = std::clamp((x - a) / (b - a), 0., 1.); return x * x * (3 - 2 * x); }
inline double chance(int seed, int64_t a, int64_t b = 0) { return disturbance(uint64_t(seed), 0, a, b); }
struct Plate { V3 middle, turn; };
inline const std::vector<Plate>& plates() { static const std::vector<Plate> all = [] { std::vector<Plate> v; for (auto& k : lith::knots) v.push_back({unit({double(k[0]), double(k[1]), double(k[2])}), V3{double(k[3]), double(k[4]), double(k[5])} * (1 / 4096.)}); return v; }(); return all; }
// The crust is not equally strong everywhere, so a border wanders. This is the only chance in it: a smooth push, the same on every machine. Each part lies between -1 and 1.
inline V3 wander(V3 d, int seed, double wide) {
  V3 sum{0, 0, 0}; const V3 q = d * (RADIUS[PELAGOS] / wide) + V3{17.3 * seed, 5.1 * seed, 9.7 * seed}; const int64_t i = int64_t(std::floor(q.x)), j = int64_t(std::floor(q.y)), k = int64_t(std::floor(q.z)); const double u = step(0, 1, q.x - double(i)), v = step(0, 1, q.y - double(j)), w = step(0, 1, q.z - double(k));
  for (int c = 0; c < 8; c++) { const int a = c & 1, b = c >> 1 & 1, e = c >> 2; const double share = (a ? u : 1 - u) * (b ? v : 1 - v) * (e ? w : 1 - w); const int64_t n = (k + e) * 4096 + j + b; sum = sum + V3{chance(900 + seed, i + a, n), chance(920 + seed, i + a, n), chance(940 + seed, i + a, n)} * share; }
  return sum;
}
inline V3 uneven(V3 d, double fine = 1) {  // fine: share of the bends under 100 km
  V3 sum{0, 0, 0}; double wide = 1.5e6, far = 2.9e5; for (int o = 0; o < 6; o++, wide *= .47, far *= .55) sum = sum + wander(d, o, wide) * (o > 3 ? fine * far : far);
  return (sum - d * dot(sum, d)) * (1 / RADIUS[PELAGOS]);
}
}  // namespace cw::live
