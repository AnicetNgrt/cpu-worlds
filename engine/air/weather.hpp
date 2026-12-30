// A stand-in for weather until planets/simulate has clouds. To replace: give a Weather for any direction.
// Everything here is a smooth function of place; the wind turns the whole cloud sky slowly around the planet's axis.
#pragma once
#include "../shared/core.hpp"
#include "tables.hpp"
namespace cw {
// Where a planet keeps its clouds, as data. Heights and sizes in metres.
struct CloudKind {
  float low, high;       // no thick cloud below or above; 0, 0: none
  float cover, bands;    // average share of sky covered; how much it follows latitude
  float streak;          // how much longer clouds are along the wind than across
  float size;            // width of a typical single cloud
  float thick;           // light lost per metre inside
  float wind;            // metres per second at the equator, eastward
  float decks, streets, veils;  // how common closed layers, streets along the wind and thin ice clouds are, 0 to 1
  float color[3];        // share of light a drop gives back
};
inline constexpr CloudKind CLOUDS[PLANETS] = {
  {800, 9500, 0.40f, 0.6f, 2, 2200, 0.045f, 9, 0.8f, 0.8f, 0.8f, {1, 1, 1}},
  {20000, 95000, 0.62f, 0.4f, 5, 26000, 0.0012f, 60, 0.6f, 0.3f, 0.6f, {0.998f, 0.990f, 0.965f}},
  {0, 0, 0, 0, 1, 1000, 0, 0, 0, 0, 0, {1, 1, 1}},
  {2500, 13000, 0.60f, 0.3f, 2, 3500, 0.02f, 14, 0.9f, 0.4f, 0.5f, {0.985f, 0.975f, 0.96f}},
  {500, 5000, 0.42f, 0.4f, 2, 1300, 0.03f, 7, 0.9f, 1.0f, 0.9f, {1, 1, 1}},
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
// cover: -1 no cloud, 0 half the sky, 1 closed. base, top: a share of the planet's cloud heights, or metres. deck: 0 single heaps, 1 a flat closed layer.
// street: 0 to 1, rows along the wind. bend: how far the wind has carried this place north, -1 to 1. veil: thin ice cloud high above, 0 to 1.
struct Weather { F16 cover, base, top, deck, street, bend, veil; };
inline Weather weather(const CloudKind& k, V16 d) {  // d: unit direction in the turning frame of the clouds
  F16 bx = value_noise(d * 2.3f, 1), by = value_noise(d * 2.3f, 2), bz = value_noise(d * 2.3f, 3); V16 bend{bx, by, bz}, p = d + bend * 0.35f;
  V16 q = p + V16{value_noise(p * 7.f, 4), value_noise(p * 7.f, 5), value_noise(p * 7.f, 6)} * 0.12f;  // twice bent, so fronts curl
  float l = 1 / std::sqrt(k.streak); V16 long_way{q.x * l, q.y * l, q.z * (l * k.streak)};
  F16 sum = 0.f, gain = 0.5f, scale = 3.1f; for (int o = 0; o < 9; o++) { sum = mad(value_noise(long_way * scale, 10 + o), gain, sum); gain = gain * 0.68f; scale = scale * 2.03f; }
  F16 lat = abs(d.z), belt = exp((lat - 0.08f) * (lat - 0.08f) * -90.f) * 0.5f + exp((lat - 0.78f) * (lat - 0.78f) * -14.f) * 0.55f - 0.32f;  // rain at the equator, storms at 50 degrees, dry between
  if (k.streak > 3) belt = belt + value_noise({0.5f, 0.5f, d.z * 11.f + bend.z * 0.5f}, 40) * 1.4f;  // a planet drawn out into bands has many
  F16 front = smooth(0.90f, 0.99f, F16(1.f) - abs(value_noise(p * 3.7f, 41))) * smooth(0.35f, 0.6f, lat) * smooth(-0.1f, 0.3f, value_noise(p * 5.f, 42));  // long arcs where cold air pushes under warm
  F16 wet = clamp(F16(k.cover) + sum * 1.7f + belt * k.bands + front * 0.5f, 0.f, 1.f);
  F16 calm = smooth(0.02f, 0.28f, value_noise(q * 3.3f, 43) - belt * 0.3f) * k.decks * (F16(1.f) - front), lift = clamp(value_noise(q * 9.f, 30) * 1.1f + sum * 1.1f + front * 0.4f + belt * 0.5f, 0.f, 1.f);
  F16 base = clamp(value_noise(q * 5.f, 31) * 0.05f + 0.04f, 0.f, 0.2f), top = base + mix(mad(lift, 0.75f, 0.13f), F16(0.07f), calm);
  F16 street = smooth(0.f, 0.3f, value_noise(q * 4.1f, 44)) * k.streets * (F16(1.f) - lift);
  F16 veil = clamp(value_noise(long_way * 5.f, 45) * 1.2f + front * 0.6f + lift * 0.6f + value_noise(long_way * 21.f, 46) * 0.5f, 0.f, 1.f) * k.veils;
  return {clamp((wet - 0.5f) * 1.25f + calm * 0.2f, -1.f, 1.f), base, clamp(top, 0.f, 1.f), calm, street, clamp(bz + value_noise(d * 5.1f, 47) * 0.4f, -1.f, 1.f), veil};
}
}  // namespace cw
