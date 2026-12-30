// Air, clouds and water, for either drawing method. All light in real units: lux for light arriving, cd/m2 for light seen.
// Directions and positions are in the planet's axes. `x, y, z` of a pixel are metres from the camera, 32-bit.
// Everything computed in begin() depends on the view alone, so every VM gets the same values.
#pragma once
#include <memory>
#include "../shared/core.hpp"
#include "../shared/method.hpp"
#include "../shared/simd.hpp"
namespace cw {
struct Rgb16 { F16 r, g, b; };
struct AirState;
// Water as someone else's waves describe it, for example planets/materials/water.hpp.
struct Water16 { F16 nx, ny, nz; F16 spread, foam, depth; Rgb16 absorb, scatter; };  // normal; mean squared slope of waves smaller than the pixel; share under foam; metres; per metre
struct Air {
  std::shared_ptr<AirState> state;
  void open(int planet, Pool& pool);            // tables that depend on the planet only
  void begin(const View& view, Pool& pool);     // once per picture, before any pixel
  // Sunlight on a surface facing the sun, after air and cloud shadow, in lux. The method multiplies by its own shadow and the angle.
  Rgb16 sun(F16 x, F16 y, F16 z) const;
  // Light from the whole sky and clouds on a surface with this normal and nothing in the way, in lux.
  Rgb16 sky(F16 x, F16 y, F16 z, F16 nx, F16 ny, F16 nz) const;
  // Light seen along a direction from the camera with nothing in front: air, clouds, sun disc, stars. Unit directions.
  // px, py: pixel coordinates, so coarse steps line up between tiles.
  Rgb16 beyond(F16 dx, F16 dy, F16 dz, F16 px, F16 py) const;
  // Light seen in a mirror at x, y, z looking along d: cheap, smooth, no sun disc. rough 0..1.
  Rgb16 mirror(F16 x, F16 y, F16 z, F16 dx, F16 dy, F16 dz, F16 rough) const;
  // Where clouds let nothing of this surface through: no need to light it, between() will not look at `seen`.
  M16 hidden(F16 x, F16 y, F16 z, F16 px, F16 py) const;
  // Puts air and clouds between the camera and a surface: seen = seen * through + added.
  void between(F16 x, F16 y, F16 z, F16 px, F16 py, Rgb16& seen) const;
  // Colour of open water. Surface point, water depth below it and wind in m/s; the ground seen through it when shallow (cd/m2 as if dry),
  // sun_shadow 0..1, other light in lux from lamps. `width` is the size of a pixel at that distance, across the view: waves smaller than that become roughness.
  Rgb16 water(F16 x, F16 y, F16 z, F16 depth, F16 wind_y, F16 wind_z, F16 width, Rgb16 ground, F16 sun_shadow, Rgb16 lamps) const;
  Rgb16 water(F16 x, F16 y, F16 z, const Water16& surface, Rgb16 ground, F16 sun_shadow, Rgb16 lamps) const;  // the same light on given waves
};
}  // namespace cw
