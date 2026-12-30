// Gusts that travel with the wind, for everything that bends: grass, leaves, branches, reeds, snow on ridges.
// Eddies of 4 to 500 m ride along with the mean wind (Taylor 1938), larger ones stronger, as in turbulence (Kolmogorov 1941: speed goes with size^1/3). Small ones change sooner.
// A function of place and time only: no memory, the same on every machine, and it joins itself every 1024 m, so places can be counted from any multiple of that.
#pragma once
#include "shape.hpp"
namespace cw::plants {
struct Eddy { int8_t x, y; float strong, own; };  // waves in 1024 m along both axes; share of the mean speed; own change, 1/s
inline constexpr Eddy EDDIES[] = {{2, 1, .130f, .05f}, {-1, 3, .125f, .06f}, {5, -2, .105f, .08f}, {4, 7, .092f, .11f}, {-9, 6, .083f, .13f}, {13, 11, .071f, .18f}, {-7, 23, .063f, .23f}, {31, -17, .055f, .30f}, {29, 43, .049f, .39f}, {-71, 37, .043f, .51f}, {83, 91, .038f, .68f}, {-109, 103, .034f, .79f}};
// Wind at a place against the mean wind: 1 on average, 0.75 to 1.25 most of the time. wx, wy: mean wind in m/s along the axes.
inline float gust(double x, double y, double time, float wx, float wy) {
  const double u = (x - wx * time) / 1024, v = (y - wy * time) / 1024, own = time / 6.283185307179586; float sum = 1; int i = 0;
  for (const Eddy& e : EDDIES) { const double turns = e.x * u + e.y * v + e.own * own + 0.382 * i++; const float t = float(turns - std::floor(turns)) - 0.5f; sum -= e.strong * 16 * t * (0.5f - std::fabs(t)); }  // two parabolas, close to a sine
  return sum;
}
// How far a stem leans, in radians: drag grows with the square of the speed, and a bent stem catches less. `limp`: radians at 1 m/s for a straight stem; grass 0.03, reeds 0.02, birch twigs 0.015, oak branches 0.001.
inline float lean(float speed, float limp) { const float push = limp * speed * speed; return push / (1 + push); }
// Stems swing back at their own pace around the lean. pace: swings a second; grass 2 to 3, twigs 1, a tree 0.3. seed: which stem.
inline float swing(double time, float pace, float push, uint64_t seed) { return 0.18f * push * float(std::sin(6.283185307179586 * pace * time * (0.85 + 0.3 * rank(seed, 1)) + 6.2831853f * rank(seed, 2))); }
}  // namespace cw::plants
