// What the parts of engine/air share. Not for callers: they use air.hpp.
#pragma once
#include "air.hpp"
#include "clouds.hpp"
#include "planets.hpp"
namespace cw {
// Open sea as a sum of waves with random directions, from 200 m to 5 cm long. Each wave belongs to a field of the planet and fades out at its border.
struct Waves {
  static constexpr int COUNT = 72;
  struct Wave { float k, share, turn; F3 way; float phase, strength, east, north; } wave[COUNT]; F3 east, north;  // 1/m; its share of ln k; direction; now at the camera; 0..1
  void open(int planet);
  void begin(const AirState& s);
};
struct Spot { V16 up; F16 h, r, sun; };  // local up, height above the planet's radius, distance from its centre, sine of the sun's height
struct AirState {
  int planet = 0; Gas gas{}; float R = 1, span = 1;  // span: height covered by the tables
  Rows through;  // sun's height, height: sunlight left after the air, then light scattered more than once
  Rows light;    // sun's height, height: light from the whole sky: even part, part along the sun's side, part from above
  Rows glow;     // side, height above the horizon, sun's height: the sky seen from the ground
  Rows view;     // side, height around the horizon, distance: air seen from the camera
  Camera camera; F3 up, sun, side; float h = 0, r = 1, sun_up = 0, horizon = 0, highest = 1, pixel = 0, hour = 12;

  Clouds clouds; Waves waves;

  V16 ray(F16 px, F16 py) const {  // unit direction through these pixel coordinates
    F16 a = (px - WIDTH / 2.f) * pixel, b = (F16(HEIGHT / 2.f) - py) * pixel; const V3 &e = camera.right, &u = camera.up, &k = camera.back;
    return unit(V16{mad(a, float(e.x), mad(b, float(u.x), float(-k.x))), mad(a, float(e.y), mad(b, float(u.y), float(-k.y))), mad(a, float(e.z), mad(b, float(u.z), float(-k.z)))});
  }
  Spot spot(F16 x, F16 y, F16 z) const {  // of a point relative to the camera
    F16 q = mad(F16(2 * r), mad(x, up.x, mad(y, up.y, z * up.z)), mad(x, x, mad(y, y, z * z)));
    F16 far = sqrt(max(F16(r * r) + q, 1.f)), k = F16(1.f) / far;
    V16 u{(x + up.x * r) * k, (y + up.y * r) * k, (z + up.z * r) * k};
    return {u, q / (far + r) + h, far, mad(u.x, sun.x, mad(u.y, sun.y, u.z * sun.z))};
  }
  void sun_row(F16 sun_height, F16 h, F16 out[16]) const;
  void light_row(F16 sun_height, F16 h, F16 out[16]) const;
  void air_row(F16 dx, F16 dy, F16 dz, F16 distance, F16 out[16]) const;  // distance below 0: to the end
};
// Share of light scattered toward an angle with cosine c by haze (Cornette-Shanks), per steradian.
inline F16 haze_phase(F16 c, F16 g) {
  F16 g2 = g * g, b = max(F16(1.f) + g2 - g * c * 2.f, 1e-5f);
  return F16(0.119366f) * (F16(1.f) - g2) * (F16(1.f) + c * c) / ((F16(2.f) + g2) * b * sqrt(b));
}
}  // namespace cw
