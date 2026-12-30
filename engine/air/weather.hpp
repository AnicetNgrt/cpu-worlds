// A stand-in for weather until contracts/planet-state.md has clouds. To replace: give cover, base and top for any direction and time.
// Everything here is a smooth function of place; the wind turns the whole cloud sky slowly around the planet's axis.
#pragma once
#include "../shared/core.hpp"
#include "tables.hpp"
namespace cw {
// Where a planet keeps its clouds, as data. Heights and sizes in metres.
struct CloudKind {
  float low, high;       // no cloud below or above; 0, 0: none
  float cover, bands;    // average share of sky covered; how much it follows latitude
  float streak;          // how much longer clouds are along the wind than across: 1 round, more for bands
  float size;            // width of a typical large cloud
  float thick;           // light lost per metre inside
  float wind;            // metres per second at the equator, eastward
  float color[3];        // share of light a drop gives back
};
inline constexpr CloudKind CLOUDS[PLANETS] = {
  {900, 5200, 0.30f, 0.5f, 1, 2400, 0.045f, 9, {1, 1, 1}},
  {20000, 95000, 0.62f, 0.4f, 5, 26000, 0.0012f, 60, {0.998f, 0.990f, 0.965f}},
  {0, 0, 0, 0, 1, 1000, 0, 0, {1, 1, 1}},
  {2500, 11000, 0.55f, 0.3f, 1, 3500, 0.02f, 14, {0.985f, 0.975f, 0.96f}},
  {500, 3200, 0.36f, 0.4f, 1, 1100, 0.03f, 7, {1, 1, 1}},
};
inline F16 value_noise(V16 p, int seed) {  // smooth, -1 to 1, one bump per metre of p
  F16 ix = floor(p.x), iy = floor(p.y), iz = floor(p.z), fx = p.x - ix, fy = p.y - iy, fz = p.z - iz; I16 x = to_int(ix), y = to_int(iy), z = to_int(iz);
  auto fade = [](F16 t) { return t * t * t * mad(t, mad(t, 6.f, -15.f), 10.f); };
  auto corner = [&](int a, int b, int c) {
    I16 h = (x + I16(a)) * I16(int(0x8da6b343)) ^ (y + I16(b)) * I16(int(0xd8163841)) ^ (z + I16(c)) * I16(int(0xcb1ab31f)) ^ I16(int(seed * 0x9e3779b9)); h = (h ^ (h >> 15)) * I16(0x2c1b3c6d); h = (h ^ (h >> 12)) * I16(0x297a2d39); h = h ^ (h >> 15);
    auto g = [&](int s) { return mad(to_float((h >> s) & I16(1023)), 2 / 1023.f, -1.f); }; return mad(g(0), fx - float(a), mad(g(10), fy - float(b), g(20) * (fz - float(c))));
  };
  F16 u = fade(fx), v = fade(fy), w = fade(fz);
  return mix(mix(mix(corner(0, 0, 0), corner(1, 0, 0), u), mix(corner(0, 1, 0), corner(1, 1, 0), u), v), mix(mix(corner(0, 0, 1), corner(1, 0, 1), u), mix(corner(0, 1, 1), corner(1, 1, 1), u), v), w);
}
struct Weather { F16 cover, base, top; };  // cover 0..1; base and top as a share of the planet's cloud heights
inline Weather weather(const CloudKind& k, V16 d) {  // d: unit direction in the turning frame of the clouds
  F16 bx = value_noise(d * 2.3f, 1), by = value_noise(d * 2.3f, 2), bz = value_noise(d * 2.3f, 3); V16 bend{bx, by, bz}, p = d + bend * 0.35f;
  V16 q = p + V16{value_noise(p * 7.f, 4), value_noise(p * 7.f, 5), value_noise(p * 7.f, 6)} * 0.12f;  // twice bent, so fronts curl
  { float l = 1 / std::sqrt(k.streak); q = {q.x * l, q.y * l, q.z * (l * k.streak)}; }
  F16 sum = 0.f, gain = 0.5f, scale = 3.1f; for (int o = 0; o < 9; o++) { sum = mad(value_noise(q * scale, 10 + o), gain, sum); gain = gain * 0.68f; scale = scale * 2.03f; }
  F16 lat = abs(d.z), belt = exp((lat - 0.08f) * (lat - 0.08f) * -90.f) * 0.5f + exp((lat - 0.78f) * (lat - 0.78f) * -14.f) * 0.55f - 0.32f;  // rain at the equator, storms at 50 degrees, dry between
  if (k.streak > 1) belt = belt + value_noise({0.5f, 0.5f, d.z * 11.f + bend.z * 0.5f}, 40) * 1.4f;  // a planet drawn out into bands has many
  F16 cover = clamp(F16(k.cover) + sum * 1.9f + belt * k.bands, 0.f, 1.f), kind = clamp(value_noise(q * 9.f, 30) * 1.3f + sum * 0.8f + 0.42f, 0.f, 1.f);
  return {cover, clamp(value_noise(q * 5.f, 31) * 0.12f + 0.08f, 0.f, 0.3f), mad(kind * kind, 0.62f, 0.38f)};
}
}  // namespace cw
