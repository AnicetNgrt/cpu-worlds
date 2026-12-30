// What the burning method paints: a slope with grain, different in every picture, so one old or missing tile is found.
#pragma once
#include "../shared/method.hpp"
namespace cw {
inline uint32_t burn_seed(double time) { uint64_t b; memcpy(&b, &time, 8); return uint32_t(b * 0x9e3779b97f4a7c15u >> 32); }
inline uint8_t burn_tint(double time, int y) { return uint8_t(64 + (burn_seed(time) >> 8 & 63) + y / 16); }
inline void burn_row(double time, int y, int x0, int x1, uint8_t* to) {
  uint32_t s = burn_seed(time);
  for (int x = x0; x < x1; x++) { uint32_t h = (uint32_t(x) * 0x2127599bu ^ uint32_t(y) * 0x9e3779b9u) + s; h = (h ^ h >> 15) * 0x2c1b3c6du; to[x - x0] = uint8_t(24 + (s & 63) + (x + y) / 32 + (h >> 29)); }
}
}  // namespace cw
