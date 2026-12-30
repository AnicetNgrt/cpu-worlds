// The state of a spot -> colour, roughness, small shape, light let through, glow. 16 spots at a time, no libraries.
// Same input, same output, on every machine (compile with -ffp-contract=off). How it works and where the numbers come from: README.md.
#pragma once
#include <cstdint>
#if defined(__AVX512F__)
#include <immintrin.h>
#else
#include <cmath>
#endif
namespace cw::material {
#define CW_IN inline __attribute__((always_inline))
inline constexpr int LANES = 16;
typedef float F __attribute__((vector_size(64)));
typedef int32_t I __attribute__((vector_size(64)));

// Give every layer in the unit of layers.def (already times scale plus offset). What a tile does not have is 0. {} fills all with 0.
struct Spot {
  F pixel;                    // width of the pixel on the surface, m
  I x, y, z;                  // place in planet axes, in 1/64 m, and
  F fx, fy, fz;               // the rest, 0-1 of 1/64 m. Only used when small shapes can be seen
  F nx, ny, nz, ux, uy, uz;   // normal of the ground without small shapes; direction up
  I rock, plant, cause;       // take the nearest cell, do not blend
  F surface_age, loose, grain, sorting, roundness, soil, dust, wetness, snow, snow_density, snow_age, ice, warmth, rain;
  F cover, plant_health, lichen, heat, sulphur, melt;
  F plants_drawn;             // 0-1, share of the plants that the engine draws as geometry; the rest is mixed into the ground
};
struct Look {
  F red, green, blue;                         // share of light sent back, linear Rec.709, without the mirror part
  F roughness;                                // GGX alpha of the whole pixel, slope_variance included
  F mirror;                                   // reflection when looking straight down (F0)
  F through_red, through_green, through_blue; // light let through (leaves) or spread inside (snow, ice), linear Rec.709
  F spread;                                   // how far light travels inside, m
  F slope_variance;                           // mean of the squared slope of shapes smaller than the pixel
  F glow_red, glow_green, glow_blue;          // light sent out, cd/m2, linear Rec.709
  F nx, ny, nz, height;                       // normal with small shapes; their height above the ground, m
};

namespace detail {
CW_IN F f(float v) { return F{} + v; }
CW_IN F lo(F a, F b) { return a < b ? a : b; }
CW_IN F hi(F a, F b) { return a > b ? a : b; }
CW_IN F clamp(F v, float a, float b) { return lo(hi(v, f(a)), f(b)); }
CW_IN F mix(F a, F b, F t) { return a + (b - a) * t; }
CW_IN F step(F v, float a, float b) { F t = clamp((v - a) * (1 / (b - a)), 0, 1); return t * t * (3 - 2 * t); }
#if defined(__AVX512F__)
CW_IN F root(F v) { return _mm512_sqrt_ps(v); }
CW_IN F pick(const float* table, I i) { return _mm512_permutex2var_ps(_mm512_loadu_ps(table), (__m512i)i, _mm512_loadu_ps(table + 16)); }  // 32 entries
#else
CW_IN F root(F v) { for (int i = 0; i < LANES; i++) v[i] = std::sqrt(v[i]); return v; }
CW_IN F pick(const float* table, I i) { F r; for (int k = 0; k < LANES; k++) r[k] = table[i[k] & 31]; return r; }
#endif
CW_IN F whole(F v) { F t = __builtin_convertvector(__builtin_convertvector(v, I), F); return t > v ? t - 1 : t; }  // floor
CW_IN F exp2(F v) {  // error under 2e-5
  v = clamp(v, -120, 120); F w = whole(v), t = v - w;
  F p = 1 + t * (0.693147f + t * (0.2402265f + t * (0.0554953f + t * (0.0096757f + t * 0.0014555f))));
  return p * (F)((__builtin_convertvector(w, I) + 127) << 23);
}
CW_IN F exp(F v) { return exp2(v * 1.44269504f); }
CW_IN F log2(F v) {  // v > 0, error under 2e-4
  I b = (I)v; F e = __builtin_convertvector((b >> 23) - 127, F), m = (F)((b & 0x7fffff) | 0x3f800000) - 1;
  return e + m * (1.4419735f + m * (-0.7097334f + m * (0.4159837f + m * (-0.1935711f + m * 0.0453474f))));
}
CW_IN F covered(F depth, float full) { return 1 - exp(depth * (-1 / full)); }  // share hidden under a layer; 63% at `full`

struct C { F r, g, b; };
CW_IN C mix(C a, C b, F t) { return {mix(a.r, b.r, t), mix(a.g, b.g, t), mix(a.b, b.b, t)}; }
CW_IN C operator*(C a, F s) { return {a.r * s, a.g * s, a.b * s}; }
CW_IN C operator+(C a, C b) { return {a.r + b.r, a.g + b.g, a.b + b.b}; }

// Kubelka and Munk: k = absorption / scattering. Powders, soils, rock, snow and ice all live in k, where mixing is adding.
constexpr float k_of(float r) { return (1 - r) * (1 - r) / (2 * r); }
CW_IN F back(F k) { return 1 + k - root(k * k + 2 * k); }  // reflectance
CW_IN C back(C k) { return {back(k.r), back(k.g), back(k.b)}; }

enum Stuff {
#define ROCK_COLOUR(...)
#define GLOW(...)
#define STUFF(name, ...) name,
#include "table.def"
#undef STUFF
  STUFFS
};
inline constexpr float STUFF_K[][3] = {
#define STUFF(name, r, g, b) {k_of(r), k_of(g), k_of(b)},
#include "table.def"
#undef STUFF
};
#undef GLOW
#define STUFF(...)
#define GLOW(...) {__VA_ARGS__}
#undef ROCK_COLOUR
#define ROCK_COLOUR(...)
inline constexpr float HOT[6] =
#include "table.def"
;
#undef GLOW
#define GLOW(...)
#undef ROCK_COLOUR
struct RockTable { float k[9][32]; };  // fresh, weathered, sand; r, g, b of each
constexpr RockTable make_rocks() {
  RockTable t{}; int n = 0;
#define ROCK_COLOUR(name, ...) { const float r[9] = {__VA_ARGS__}; for (int i = 0; i < 9; i++) t.k[i][n] = k_of(r[i]); n++; }
#include "table.def"
#undef ROCK_COLOUR
  for (; n < 32; n++) for (int i = 0; i < 9; i++) t.k[i][n] = t.k[i][0];
  return t;
}
#undef STUFF
#undef GLOW
inline constexpr RockTable ROCKS = make_rocks();
inline constexpr int FIRST_ICE = 18, LAST_ICE = 19;  // water_ice, salty_ice in rocks.def

CW_IN C stuff(Stuff s) { return {f(STUFF_K[s][0]), f(STUFF_K[s][1]), f(STUFF_K[s][2])}; }
CW_IN C seen(Stuff s) { return back(stuff(s)); }
CW_IN C rock(int state, I id) { return {pick(ROCKS.k[state * 3], id), pick(ROCKS.k[state * 3 + 1], id), pick(ROCKS.k[state * 3 + 2], id)}; }

// Clear ice swallows this share of light per metre (Warren and Brandt 2008), at the middle of red, green and blue.
inline constexpr float ICE_ABSORBS[3] = {0.134f, 0.052f, 0.006f};
// Snow and bubbly ice: grains of `size` metres (diameter), dirt as kg of dust per kg. R = exp(-3.6 sqrt(absorption * size)) (Kokhanovsky and Zege 2004), so k = 6.5 * absorption * size.
CW_IN C snow_k(F size, F dirt) {
  const float dust[3] = {25, 45, 90};  // m2 swallowed per kg of dust
  auto one = [&](int c) { return 6.5f * size * (ICE_ABSORBS[c] + dirt * (917 * dust[c])); };
  return {one(0), one(1), one(2)};
}
}  // namespace detail

inline void look(const Spot& s, Look& out) {
  using namespace detail;
  const F zero = f(0), one = f(1), kelvin = s.warmth > 1 ? s.warmth : f(280);
  // Rock: a rind grows with time, faster where it is warm and wet. Dry old rock gets a dark varnish.
  const F damp = clamp(s.rain * (1 / 1000.f), 0, 1), warm = step(kelvin, 255, 300);
  const F rind = step(s.surface_age + 3 * damp * warm, 7, 15), varnish = step(s.surface_age, 11, 17) * step(s.rain, 400, 60) * step(kelvin, 265, 285) * 0.7f;
  C rock_k = mix(rock(0, s.rock), rock(1, s.rock), rind);
  // Loose material: stones look like their rock, sand and finer brighten as grains shrink (k grows with size^0.6, USGS size series).
  const F spread = 0.35f + 3.2f * (1 - s.sorting);  // of log2 size
  const F middle = s.grain, stones = 1 / (1 + exp2((1 - middle) * 2.4f / spread));  // area share of grains over 2 mm
  const F fine = lo(middle, one), size_k = exp2((clamp(fine, -7, 1) + 2) * 0.6f);
  // Iron from weathering coats grains: red hematite where it is warm, yellow goethite where it is cool.
  const F iron = rind * (0.25f + 0.75f * damp) * step(kelvin, 262, 296) * 0.05f, red = step(kelvin, 283, 300) * 0.35f;
  C fines_k = rock(2, s.rock) * size_k + (stuff(goethite) * (1 - red) + stuff(hematite) * red) * iron;
  const F humus_share = 0.30f * covered(s.soil, 0.35f);
  fines_k = fines_k + stuff(humus) * humus_share;
  // Water in the pores: light is thrown forward and swallowed more (Twomey 1986).
  const F wet = s.wetness * s.wetness * (3 - 2 * s.wetness);
  auto wetter = [&](C k, F share, float more) { return k * (1 + share * more); };
  C bare = back(wetter(rock_k, wet, 0.8f));
  bare = mix(bare, seen(detail::varnish), varnish * (1 - s.lichen));
  C lichens = mix(mix(seen(lichen_dark), seen(lichen_grey), step(s.rain, 1500, 300)), seen(moss), step(s.rain, 800, 1800));
  bare = mix(bare, lichens, s.lichen);
  C fines = back(wetter(fines_k, wet, 2.2f));
  C loose = mix(fines, bare, stones);
  const F grain_m = exp2(middle) * 0.001f, loose_share = 1 - exp(s.loose / (-0.02f - grain_m)), ground_share = hi(loose_share, covered(s.soil, 0.03f));
  C c = mix(bare, loose, ground_share);
  // Film of water: a flat mirror. Porous ground shows it only when full.
  const F film = step(s.wetness, 0.85f, 1);
  F slope = mix(f(0.16f), mix(f(0.05f), f(0.20f), stones), ground_share), rough = f(0.85f), mirror = f(0.04f);
  slope = mix(slope, slope * 0.35f, film * (1 - stones)); rough = mix(rough, f(0.25f), film * 0.6f); mirror = mix(mirror, f(0.022f), film);
  // Glass on young lava.
  const F glass = s.melt * (1 - rind);
  c = mix(c, back(wetter(stuff(lava_glass), zero, 0)), glass); rough = mix(rough, f(0.45f), glass);
  // Sulphur or salt.
  const I icy = (s.rock >= FIRST_ICE) & (s.rock <= LAST_ICE);
  C crust = mix(seen(sulphur_crust), seen(salt_crust), (icy | ((s.cause != 2) & (s.heat <= 0) & (kelvin < 320))) ? one : zero);
  c = mix(c, crust, s.sulphur);
  // Dust, ash or frost. What it is follows from what made the place.
  const I frost = s.cause == 20;
  const F airless = s.rain + s.wetness > 0 ? zero : one;
  C powder_k = mix(stuff(detail::dust), stuff(ash), s.cause == 2 ? one : zero);
  powder_k = mix(powder_k, stuff(moon_dust), s.cause == 3 ? airless : zero);
  C powder = back(wetter(powder_k, wet, 2.2f));
  const C frost_c = back(snow_k(f(0.0001f), f(2e-6f)));
  const F powder_share = covered(s.dust, 0.0008f);
  c = mix(c, mix(powder, frost_c, frost ? one : zero), powder_share); slope = mix(slope, f(0.03f), powder_share); rough = mix(rough, f(0.95f), powder_share);
  // Plants too small or too far to be drawn as shapes. A closed canopy is darker than its leaves: light is lost between them.
  const I needles = (s.plant == 2), woods = needles | (s.plant == 3) | (s.plant == 4) | (s.plant == 8) | (s.plant == 13), mossy = (s.plant == 1) | (s.plant == 15);
  C green = mix(mix(seen(grass), seen(moss), mossy ? one : zero), seen(leaf), woods ? one : zero);
  green = mix(green, seen(needle), needles ? one : zero);
  C plants = mix(seen(dry_grass), green, s.plant_health) * (woods ? f(0.42f) : f(0.8f));
  const F leaves = s.cover * (1 - s.plants_drawn), litter_share = s.cover * s.plants_drawn * (woods ? f(0.85f) : f(0.5f));
  c = mix(c, back(wetter(stuff(litter), wet, 2.2f)), litter_share);
  c = mix(c, plants, leaves); slope = mix(slope, f(0.35f), leaves); rough = mix(rough, f(0.6f), leaves);
  C through = {c.r * 0, c.g * 0, c.b * 0};
  through = mix(through, green * f(0.9f), leaves * s.plant_health);
  F reach = leaves * 0.0002f;
  // Glacier ice: bubbles 2 cm apart near the surface, further apart in old deep ice, which is blue. Dirt from the ground around.
  const F ice_share = hi(step(s.ice, 0.005f, 0.05f), icy ? one - loose_share : zero), cold_ice = step(s.surface_age, 2, 12);
  const F gap = mix(f(0.006f), f(0.09f), cold_ice * step(s.ice, 1, 60));
  C ice_c = back(snow_k(gap, f(3e-7f)));
  c = mix(c, ice_c, ice_share); slope = mix(slope, f(0.06f), ice_share); rough = mix(rough, mix(f(0.45f), f(0.12f), film), ice_share); mirror = mix(mirror, f(0.018f), ice_share);
  through = mix(through, ice_c, ice_share); reach = mix(reach, gap * 4, ice_share);
  // Snow: grains grow with age, much faster near melting (Warren and Wiscombe 1980; Flanner and Zender 2006), and gather dust.
  const F melting = step(kelvin, 262, 274), snow_grain = 0.00018f + (0.0004f + 0.0012f * melting) * covered(s.snow_age, 25) + (s.snow_density > 350 ? f(0.0005f) : zero);
  const F relief = 0.015f + 0.4f * grain_m * stones * loose_share, snow_share = 1 - exp(-s.snow / relief);
  C snow_c = back(snow_k(snow_grain, 1e-6f + 4e-7f * s.snow_age));
  c = mix(c, snow_c, snow_share); slope = mix(slope, f(0.02f), snow_share); rough = mix(rough, f(0.7f), snow_share); mirror = mix(mirror, f(0.018f), snow_share);
  through = mix(through, snow_c, snow_share); reach = mix(reach, snow_grain * 12, snow_share);
  // Heat. Below 750 K nothing can be seen.
  const F hot = clamp(s.heat, 700, 1900), lit = step(s.heat, 700, 760) * (1 - glass * 0.05f);
  const F glow = lit * exp(HOT[0] + HOT[1] / hot + HOT[2] * hot), kilo = hot * 0.001f;

  out.red = c.r; out.green = c.g; out.blue = c.b;
  out.slope_variance = slope; out.roughness = lo(root(rough * rough + 2 * slope), one); out.mirror = mirror;
  out.through_red = through.r; out.through_green = through.g; out.through_blue = through.b; out.spread = reach;
  out.glow_red = glow; out.glow_green = glow * hi(HOT[3] + kilo * (HOT[4] + kilo * HOT[5]), zero); out.glow_blue = zero;
  out.nx = s.nx; out.ny = s.ny; out.nz = s.nz; out.height = zero;
}
}  // namespace cw::material
