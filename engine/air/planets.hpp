// The air of each planet, as data. Per metre at the ground, for red, green and blue light.
#pragma once
#include "../shared/core.hpp"
namespace cw {
struct Gas {
  float top;                          // metres where the air ends; 0: no air
  float sun;                          // sunlight above the air, compared with Pelagos
  float thin[3], thin_scale;          // scattering by gas (Rayleigh) and the height over which it falls to 1/e
  float haze[3], haze_dark[3], haze_scale, haze_forward;  // scattering and absorption by haze; forward: 0 even, 1 all forward
  float absorb[3], absorb_at, absorb_wide;                // a layer that only absorbs (ozone)
  float ground[3];                    // average colour of the planet, for light bounced into the air
};
inline constexpr float SUNLIGHT[3] = {134000, 127000, 119000};  // lux above the air at Pelagos
inline constexpr float SUN_RADIUS = 0.00465f;                   // radians
inline constexpr float NIGHT[3] = {1.6e-4f, 2.0e-4f, 2.6e-4f};  // cd/m2 of the air's own glow and unresolved stars
inline constexpr Gas GAS[PLANETS] = {
  {100000, 1, {5.802e-6f, 13.558e-6f, 33.1e-6f}, 8000, {6e-6f, 6e-6f, 6e-6f}, {0.7e-6f, 0.7e-6f, 0.7e-6f}, 1200, 0.8f, {0.65e-6f, 1.881e-6f, 0.085e-6f}, 25000, 15000, {0.06f, 0.08f, 0.1f}},
  {260000, 0.088f, {2.2e-6f, 4.8e-6f, 10e-6f}, 27000, {9e-6f, 8e-6f, 6e-6f}, {0.2e-6f, 0.9e-6f, 2.4e-6f}, 18000, 0.7f, {0, 0, 0}, 25000, 15000, {0.5f, 0.42f, 0.3f}},
  {0, 1, {0, 0, 0}, 8000, {0, 0, 0}, {0, 0, 0}, 1200, 0.8f, {0, 0, 0}, 25000, 15000, {0.1f, 0.1f, 0.1f}},
  {120000, 2.8f, {4e-6f, 8.5e-6f, 19e-6f}, 9500, {26e-6f, 20e-6f, 14e-6f}, {2e-6f, 4e-6f, 7e-6f}, 3500, 0.72f, {0, 0, 0}, 25000, 15000, {0.06f, 0.05f, 0.05f}},
  {80000, 0.28f, {3.4e-6f, 8e-6f, 19.6e-6f}, 6500, {2e-6f, 2e-6f, 2e-6f}, {0.1e-6f, 0.1e-6f, 0.1e-6f}, 1500, 0.8f, {0.3e-6f, 0.9e-6f, 0.04e-6f}, 22000, 12000, {0.6f, 0.65f, 0.7f}},
};
}  // namespace cw
