// Open water.
#include "inside.hpp"
namespace cw {
Rgb16 Air::water(F16 x, F16 y, F16 z, F16 depth, F16 wind_y, F16 wind_z, F16, Rgb16 ground, F16 sun_shadow, Rgb16 lamps) const {
  const AirState& s = *state; Spot p = s.spot(x, y, z); V16 n = p.up, v = unit(V16{-x, -y, -z}); F16 nv = max(dot(n, v), 0.02f);
  F16 wind = sqrt(wind_y * wind_y + wind_z * wind_z), slope = mad(wind, 0.00512f, 0.003f);  // Cox and Munk: spread of slopes from the wind
  auto fresnel = [](F16 c) { F16 a = F16(1.f) - clamp(c, 0.f, 1.f), b = a * a; return mad(b * b * a, 0.98f, 0.02f); };
  V16 toward{s.sun.x, s.sun.y, s.sun.z}, half = unit(v + toward), r = n * (dot(n, v) * 2.f) - v; F16 nh = max(dot(n, half), 0.05f), nh2 = nh * nh;
  F16 spread = exp(-(F16(1.f) - nh2) / (nh2 * slope)) / (slope * nh2 * nh2 * float(M_PI)), glitter = spread * fresnel(dot(half, v)) / (nv * 4.f) * pick(p.sun > 0.f, F16(1.f), F16(0.f));
  F16 f = fresnel(nv + sqrt(slope) * 0.4f * (F16(1.f) - nv)); Rgb16 light = sun(x, y, z); light = {light.r * sun_shadow, light.g * sun_shadow, light.b * sun_shadow}; Rgb16 up = sky(x, y, z, n.x, n.y, n.z), back = mirror(x, y, z, r.x, r.y, r.z, sqrt(slope));
  const float fade[3] = {0.35f, 0.07f, 0.03f}, body[3] = {0.0015f, 0.010f, 0.022f}; F16 path = max(depth, 0.f) * 2.2f, out[3]; const F16* in[4] = {&light.r, &up.r, &back.r, &ground.r}; const F16* lamp = &lamps.r;
  for (int c = 0; c < 3; c++) {
    F16 through = exp(-path * fade[c]), down = in[0][c] * max(p.sun, 0.f) + in[1][c] + lamp[c];
    out[c] = mad(in[2][c], f, in[0][c] * glitter) + (F16(1.f) - f) * mad(in[3][c], through, down * (F16(1.f) - through) * body[c]);
  }
  return {out[0], out[1], out[2]};
}
}  // namespace cw
