// The state of a spot -> colour, roughness, small shape, light let through, glow. 16 spots at a time, no libraries.
// Same input, same output, on every machine (compile with -ffp-contract=off). How it works and where the numbers come from: README.md.
#pragma once
#include <algorithm>
#include <cmath>
#include "shapes.hpp"
#include "table.hpp"
namespace cw::material {
// Give every layer in the unit of layers.def (already times scale plus offset). What a tile does not have is 0. {} fills all with 0.
struct Spot {
  F pixel;                    // width of the pixel on the surface, m
  I x, y, z;                  // place in planet axes, in 1/64 m, and
  F fx, fy, fz;               // the rest, 0-1 of 1/64 m. Only used when small shapes can be seen
  F nx, ny, nz, ux, uy, uz;   // normal of the ground without small shapes; direction up
  I rock, plant, cause;       // take the nearest cell, do not blend
  I next_rock; F beside;      // the rock across a border close by and its share here, 0-0.5: soil and sand of both mix, bare rock does not
  F surface_age, loose, grain, sorting, roundness, soil, dust, wetness, snow, snow_density, snow_age, ice, water, warmth, swing, rain;  // swing: K from the mean of the year down to the time that is shown, for snow. ice under 12 m thick with water below it is sea ice
  F cover, plant_health, lichen, heat, sulphur, melt;
  F wind_e, wind_n;           // strongest usual wind, m/s
  F bed_e, bed_n, bed_thickness, bed_height, crack_spacing;
  F trees, needles, bare_trees;  // share of the ground under tree crowns, a part of cover; share of the crowns with needles; share of the others without leaves. With trees at 0 the kind of plant says what the cover is
  F shrubs;                   // share of the low plants that are shrubs
  F worn;                     // 0-1, share of the sand that the wind has carried for so long that hardly a dark grain is left in it
  F stones_drawn;             // m: stones from this size up are drawn by the engine; 0 for none
  F plants_drawn;             // 0-1, share of the plants that the engine draws as geometry; the rest is mixed into the ground
  F sx, sy, sz;               // direction to the main light, for the shadows of stones; 0 0 0 for none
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
  F sunlit, open;                             // 0-1: main light and sky that get past the small shapes
};

namespace detail {
CW_IN F covered(F depth, float full) { return 1 - exp(depth * (-1 / full)); }  // share hidden under a layer; 63% at `full`

// Kubelka and Munk: k = absorption / scattering. Powders, soils, rock, snow and ice all live in k, where mixing is adding.
constexpr float k_of(float r) { return (1 - r) * (1 - r) / (2 * r); }
CW_IN F back(F k) { return 1 + k - root(k * k + 2 * k); }  // reflectance
CW_IN C back(C k) { return {back(k.r), back(k.g), back(k.b)}; }

struct RockTable { float k[9][32]; };  // fresh, weathered, sand; r, g, b of each
constexpr RockTable make_rocks() {
  RockTable t{}; const int count = sizeof ROCK_COLOUR / sizeof ROCK_COLOUR[0];
  for (int n = 0; n < 32; n++) for (int i = 0; i < 9; i++) t.k[i][n] = k_of(ROCK_COLOUR[n < count ? n : 0][i]);
  return t;
}
inline constexpr RockTable ROCKS = make_rocks();
// How much rust a rock can make as it weathers, by the iron it holds: basalt has 11% iron oxide, granite 3, limestone 0.5, chalk 0.2. In slate and shale carbon hides part of it.
inline constexpr float RUSTS[32] = {.8f, .5f, 1, .6f, .9f, .4f, .6f, .6f, .25f, .6f, .2f, 1, 1, 1, .6f, .5f, .1f, .5f, 0, 0, 0, .1f, .06f, 0};
inline constexpr float IRON[32] = {0, 0, 0, 0, .12f, .06f, 1, .6f, .12f, .9f, .25f, 0, 0, 0, .3f};          // how much of the iron below each rock holds
inline constexpr float KIND_GOETHITE[32] = {5, 16, 22, 8}, KIND_HEMATITE[32] = {0, 0, 2.5f, 3.5f};           // percent, for pale, yellow, orange and red formations
// How each rock breaks. ROUGH: height of its broken faces. COLUMNS: 1 where lava shrank into columns, the others break into blocks. SPLIT: how well it splits along its layers.
// LEAF: thickness of its thinnest sheets, log2 m. HOLES: share of its cells that hold a gas hole. CRYSTAL: log2 m of its crystals, 0 too fine to see. DARK: share of dark ones.
//                                    -   granite basalt gneiss schist slate sandst shale limest congl quartz andes gabbro perid tuff obsid anorth breccia ice ice sulph marble chalk salt
inline constexpr float ROUGH[32] =  {1,   .85f, .70f, .90f, .75f, .30f, .55f, .55f, .75f, 1.1f, .75f, .80f, .85f, .9f, .8f, .25f, .85f, 1.2f, .4f, .4f, .7f, .60f, .5f, .5f};
inline constexpr float COLUMNS[32] = {0, 0,   1,    0,    0,    0,    0,    0,    0,    0,    0,    1,    0,    0,   0,   1};
inline constexpr float SPLIT[32] =  {0,   0,    0,    .30f, .80f, 1,    .60f, .90f, .45f, .2f,  .15f, 0,    0,    0,   .3f, 0,    0,    0,    0,   0,   .1f, .10f, .2f, .5f};
inline constexpr float LEAF[32] =   {0,   0,    0,    -5,   -6,   -7,   -5,   -7,   -4,   -3,   -4,   0,    0,    0,   -4,  0,    0,    0,    0,   0,   -5,  -5,   -4,  -5};
inline constexpr float HOLES[32] =  {0,   0,    .60f, 0,    0,    0,    0,    0,    .04f, 0,    0,    .30f, 0,    0,   .4f, 0,    0,    .1f,  0,   0,   .2f, 0,    0,   0};
inline constexpr float CRYSTAL[32] = {0,  -7,   0,    -8,   -9,   0,    0,    0,    0,    -7,   0,    -10,  -7,   -9,  0,   0,    -7,   -7,   0,   0,   0,   -10,  0,   -9};
inline constexpr float DARK[32] =   {0,   .20f, 0,    .26f, .15f, 0,    .08f, 0,    0,    .3f,  .05f, .3f,  .4f,  .2f, 0,   0,    .08f, .35f, 0,   0,   0,   .05f, 0,   0};
inline constexpr int FIRST_ICE = 18, LAST_ICE = 19;  // water_ice, salty_ice in rocks.def

CW_IN C stuff(Stuff s) { const float* c = STUFF_COLOUR[s]; return {f(k_of(c[0])), f(k_of(c[1])), f(k_of(c[2]))}; }
CW_IN C pigment(const float* p, F percent) { return {percent * p[0], percent * p[1], percent * p[2]}; }
CW_IN C seen(Stuff s) { return {f(STUFF_COLOUR[s][0]), f(STUFF_COLOUR[s][1]), f(STUFF_COLOUR[s][2])}; }
CW_IN C rock(int state, I id) { return {pick(ROCKS.k[state * 3], id), pick(ROCKS.k[state * 3 + 1], id), pick(ROCKS.k[state * 3 + 2], id)}; }

// Clear ice swallows this share of light per metre (Warren and Brandt 2008), at the middle of red, green and blue.
inline constexpr float ICE_ABSORBS[3] = {0.134f, 0.052f, 0.006f};
// Snow and bubbly ice: grains of `size` metres (diameter), dirt as kg of dust per kg. R = exp(-3.6 sqrt(absorption * size)) (Kokhanovsky and Zege 2004), so k = 6.5 * absorption * size.
CW_IN C snow_k(F size, F dirt) {
  const float dust[3] = {60, 70, 85};  // m2 swallowed per kg of dust
  auto one = [&](int c) { return 6.5f * size * (ICE_ABSORBS[c] + dirt * (917 * dust[c])); };
  return {one(0), one(1), one(2)};
}
// Width of the grains of snow, m, and its colour. Grains grow with age, much faster near melting (Warren and Wiscombe 1980; Flanner and Zender 2006), and gather dust.
CW_IN F snow_grain(F kelvin, F days, F density) { return 0.00018f + (0.0004f + 0.0012f * step(kelvin, 262, 274)) * covered(days, 25) + (density > 350 ? f(0.0005f) : f(0)); }
CW_IN C snow_colour(F kelvin, F days, F density) { return back(snow_k(snow_grain(kelvin, days, density), 5e-7f + days * (3e-8f + 1.5e-7f * step(kelvin, 262, 274)))); }  // 1 part in a million in fresh snow, 10 after two mild months
// Share of the ground under snow of this mean depth, m: half at 6 cm, 95% at 25 cm (measured in cells of 16 m inside cells of 128 m). It slides off where it is steeper than 50 to 60 degrees.
// Crowns stand above it, and needles hide what lies under them.
CW_IN F snow_share(F depth, F level, F trees, F needles) { return (1 - exp(-exp2(1.6f * log2(hi(depth, f(1e-5f)) * (1 / 0.07f))))) * step(level, 0.466f, 0.64f) * (1 - trees * mix(f(0.3f), f(0.8f), needles)); }
// Shares of the ground hidden by the stones of one class when `filled` of its cells hold one. Measured by check.cpp.
CW_IN F packing(F roundness) { return mix(f(0.219f), f(0.344f), roundness); }
inline constexpr int SMALLEST = -10, LARGEST = 1, CLASSES = LARGEST - SMALLEST + 1;       // classes of stones: 1 mm to 2 m
inline constexpr int SMALL_FACES = -4;  // the largest faces of loose ground, 2^k m
inline constexpr int FINEST = -10, FACES = 10;  // sizes of broken faces: 1 mm to 0.5 m
inline constexpr float STEEP[FACES] = {.5600f, .4875f, .4244f, .3695f, .3216f, .2800f, .2437f, .2122f, .1847f, .1608f};  // how steep each is: 0.28 * 2^(-0.2 (k + 5))
inline constexpr float FACET_SLOPE = 0.2915f;
inline constexpr int LARGEST_JOINT = 5;  // 32 m
constexpr float slopes_up_to(int k) { float s = 0; for (int n = 0; n <= k - FINEST; n++) s += STEEP[n] * STEEP[n]; return s * FACET_SLOPE; }
inline constexpr float ALL_FACES = slopes_up_to(FINEST + FACES - 1), LOOSE_FACES = slopes_up_to(SMALL_FACES);
inline constexpr float CLODS[CLASSES] = {0.26f, 0.37f, 0.42f, 0.37f, 0.26f, 0.14f, 0.06f, 0.02f, 0, 0, 0, 0};  // usual share of each size in crumbly soil
inline constexpr float RIPPLE_SLOPE = 0.037f, JOINT_SLOPE = 0.03f, LAYER_SLOPE = 0.4f, HOLE_SLOPE = 0.10f, STONE_SHADE = 0.20f, STONE_GLOOM = 0.39f, LEAD_LENGTH = 3.7f, LAVA_OPEN = 0.168f;  // mean squared slopes, measured by check.cpp
// Light on a rough surface seen from above, as a share of the light on a flat one: 1 / sqrt(1 + slope^2), averaged, for a mean squared slope. Fitted to facets() within 0.5%.
//   level = (1 + 0.66 slope2) / (1 + 1.16 slope2)
// Slopes hide the sun from each other when it is low, so a rough surface never catches more light than falls on it (Smith 1967, as in Walter 2007). low2: slope2 * tan^2 of the sun from straight up.
//   caught = 1 / (1 + (r^2 - 1.259 r + 0.396) / (3.535 r + 2.181)), r^2 = 0.9 low2, from r = 0.625 on
struct Shade { F sun, sky; };  // for shapes with a mean squared slope `all`, of which `seen` are drawn. Drawn or not, the mean light stays the same
CW_IN Shade shade(F all, F seen, F tan2) {  // sun = level(all) / level(seen) * caught(seen * tan2), sky = (1 + level(all)) / (1 + level(seen))
  const F a1 = 1 + 0.66f * all, a2 = 1 + 1.16f * all, s1 = 1 + 0.66f * seen, s2 = 1 + 1.16f * seen, r2 = 0.9f * seen * tan2, r = root(r2), open = 3.535f * r + 2.181f, hides = r > 0.625f ? r2 - 1.259f * r + 0.396f : f(0);
  return {a1 * s2 * open / (a2 * s1 * (open + hides)), (a1 + a2) * s2 / (a2 * (s1 + s2))};
}
CW_IN F stone_slope(F roundness) { return mix(f(0.795f), f(1.11f), roundness); }

// Share of a pixel `wide` at `from` metres from the middle of a crack that the crack fills, `half` on each side.
CW_IN F cut_by(F from, F half, F wide) { return clamp((lo(from + 0.5f * wide, half) - hi(from - 0.5f * wide, -half)) / wide, 0, 1); }
}  // namespace detail

namespace detail {
constexpr int QUARTZITE = 10;  // in ROCK_COLOUR: 96% quartz
inline F look_on(const Spot& s, Look& out, bool other) {  // on one of two lattices; returns how sure that lattice is
  const F zero = f(0), one = f(1), per_m = 1 / s.pixel, kelvin = s.warmth > 1 ? s.warmth : f(280);
  // Rock: a rind grows with time, faster where it is warm and wet. Dry old rock gets a dark varnish.
  const F damp = clamp(s.rain * (1 / 1000.f), 0, 1), warm = step(kelvin, 255, 300);
  const F rind = step(s.surface_age + 3 * damp * warm, 7, 15), varnish = step(s.surface_age, 11, 17) * step(s.rain, 400, 60) * step(kelvin, 265, 285) * 0.7f;
  C rock_k = mix(rock(0, s.rock), rock(1, s.rock), rind);
  // Loose material: stones look like their rock, sand and finer brighten as grains shrink (k grows with size^0.6, USGS size series).
  const F spread = 0.35f + 3.2f * (1 - s.sorting);  // of log2 size
  const F middle = s.grain, stony = 1 / (1 + exp2((1 - middle) * 2.4f / spread));  // area share of grains over 2 mm
  const F size_k = exp2((clamp(middle - 3 * (1 - s.sorting), -3, 1) + 2) * 0.6f);  // in mixed ground the fine grains lie between the coarse ones and give the colour
  // Iron from weathering coats grains: red hematite where it is warm, yellow goethite where it is cool. Up to 26% in old warm wet ground.
  const F carried = covered(s.loose, 0.5f);  // deep loose ground was brought here from many rocks. Where it stays full of water the iron dissolves and the ground turns grey
  F rusts = pick(RUSTS, s.rock), own_iron = pick(IRON, s.rock), soil_iron = own_iron; C ground_down = rock(2, s.rock); const bool border = any(s.beside > 0);
  if (border) { rusts = mix(rusts, pick(RUSTS, s.next_rock), s.beside); soil_iron = mix(own_iron, pick(IRON, s.next_rock), s.beside); ground_down = mix(ground_down, rock(2, s.next_rock), s.beside); }
  const F iron = rind * (0.25f + 0.95f * damp * damp) * step(kelvin, 255, 300) * (20 * mix(rusts, f(0.45f), carried)) * mix(one, f(0.12f), step(s.wetness, 0.55f, 0.95f)), red = 0.03f + step(kelvin, 287, 303) * 0.5f;
  C fines_k = mix(mix(ground_down, rock(2, I{}), carried), rock(0, I{} + QUARTZITE), s.worn) * size_k + pigment(GOETHITE, iron * (1 - red)) + pigment(HEMATITE, iron * red) + stuff(humus) * (covered(s.soil, 0.35f) * mix(f(0.75f), f(0.25f), step(kelvin, 283, 300)) * mix(f(0.25f), one, step(s.rain, 300, 1300)));  // humus rots fast where it is warm, and little grows where it is dry
  // Without air the sun's wind darkens old dust (nanometre iron).
  const F airless = s.rain + s.wetness > 0 ? zero : one, tanned = airless * step(s.surface_age, 15, 28);
  fines_k = fines_k + C{f(0.9f), f(1.0f), f(1.15f)} * (tanned * 1.6f);
  rock_k = rock_k + pigment(GOETHITE, iron * 0.15f * (1 - red)) + pigment(HEMATITE, iron * 0.15f * red);
  const I icy = (s.rock >= FIRST_ICE) & (s.rock <= LAST_ICE), layered = (s.rock >= 4) & (s.rock <= 9) & ((s.bed_height != 0) | (s.bed_thickness != 0)); const F bed = exp2(nearest(s.bed_thickness));
  const F grain_m = exp2(middle) * 0.001f, level_n = s.nx * s.ux + s.ny * s.uy + s.nz * s.uz,  // 1 flat, 0 a wall. Stones and sand roll off above about 40 degrees, soil held by roots above about 55
    loose_share = (1 - exp(s.loose / (-0.02f - grain_m))) * step(level_n, 0.68f, 0.80f), ground_share = hi(loose_share, covered(s.soil, 0.03f) * step(level_n, 0.5f, 0.65f));

  const F snowed = snow_share(s.snow, level_n, s.trees * (1 - s.plants_drawn), s.needles); const bool patchy = any((snowed > 0.01f) & (snowed < 0.99f) & (s.pixel < 32)) || any((s.cover > 0) & (s.pixel < 0.5f));
  // ---- Small shapes. Each class of things fades from single things to its average as pixels grow, so the average never changes.
  F s1 = zero, s2 = zero, height = zero, open = one, rank = f(0.5f), stones_left = one;  // slopes; place in the order from low to high, 0-1; ground without drawn stones
  Frame g{}; g.sure = one; const I afloat = (s.water > 0.2f) & (s.ice > 0) & (s.ice < 12); const F cracks_seen = clamp(exp2(s.crack_spacing + 3) * 0.33f, 1.7f, 8);
  const bool near = any((s.pixel < (afloat ? f(32) : step(level_n, 0.95f, 0.9f) > 0 ? cracks_seen : f(1.7f))) & (s.cover * (1 - s.plants_drawn) < 0.995f));
  const F ice_share = afloat ? one : hi(step(s.ice, 0.005f, 0.05f), icy ? 1 - ground_share : zero); const bool bare_near = near && any((snowed < 0.995f) & (ice_share < 0.995f));
  if (near || patchy) g = make_frame(s.x, s.y, s.z, s.fx, s.fy, s.fz, V{s.nx, s.ny, s.nz}, V{s.ux, s.uy, s.uz}, other);
  const bool sun = any((s.sx != 0) | (s.sy != 0) | (s.sz != 0)); const F sun_up = s.sx * s.nx + s.sy * s.ny + s.sz * s.nz, tan2 = sun ? 1 / hi(sun_up * sun_up, f(0.0064f)) - 1 : one;
  F w1 = one, w2 = zero, up1 = zero, up2 = zero, upn = one;  // wind; how fast the layers of the rock rise along the ground and out of it
  if (near) {  // east and north, laid flat on the ground
    F el = 1 / root(s.ux * s.ux + s.uy * s.uy + 1e-9f), ex = -s.uy * el, ey = s.ux * el, nx = -s.uz * ey, ny = s.uz * ex, nz = s.ux * ey - s.uy * ex, wx = ex * s.wind_e + nx * s.wind_n, wy = ey * s.wind_e + ny * s.wind_n, wz = nz * s.wind_n;
    w1 = wx * g.ax + wy * g.ay + wz * g.az; w2 = wx * g.bx + wy * g.by + wz * g.bz; F dl = 1 / root(w1 * w1 + w2 * w2 + 1e-6f); w1 *= dl; w2 *= dl;
    wx = s.ux - ex * s.bed_e - nx * s.bed_n; wy = s.uy - ey * s.bed_e - ny * s.bed_n; wz = s.uz - nz * s.bed_n; dl = 1 / root(wx * wx + wy * wy + wz * wz);
    up1 = (wx * g.ax + wy * g.ay + wz * g.az) * dl; up2 = (wx * g.bx + wy * g.by + wz * g.bz) * dl; upn = (wx * s.nx + wy * s.ny + wz * s.nz) * dl;
  }
  // The broken surface, from small faces to large. broken[n]: all sizes below 2^(n + FINEST) m.
  Rough broken[FACES + 1]; broken[0] = {zero, zero, zero, zero, zero}; F clear_faces = zero, clear_small = zero, spots = f(1e-12f), small_spots = spots, bumps_size = f(1e-9f), grit = zero, fine_grit = zero;
  const F solid = 1 - ground_share; const bool rocky = bare_near && any(solid > 0.02f); const F worn = pick(ROUGH, s.rock) * mix(one, f(0.75f), rind) * (s.cause == 9 ? f(0.5f) : one);
  if (!near) for (int n = 0; n < FACES; n++) broken[n + 1] = broken[0];
  else for (int n = 0; n < FACES; n++) {
    const int k = n + FINEST; const float c = cell_size(k), steep = STEEP[n]; const F v = step(c * per_m, 1.5f, 3.5f); Rough& r = broken[n + 1]; r = broken[n];
    if ((k <= SMALL_FACES || rocky) && any(v > 0)) { Rough h = facets(g, k, r); F a = v * steep, ac = a * c; r.s1 += h.s1 * a; r.s2 += h.s2 * a; r.height += h.height * ac; r.p1 += h.p1 * (v * c * 0.45f); r.p2 += h.p2 * (v * c * 0.45f); grit += h.height * v * (k < -3 ? 1.f : 0.4f); }
    clear_faces += steep * steep * FACET_SLOPE * v * v; if (k <= SMALL_FACES) { clear_small = clear_faces; fine_grit = grit; } spots += v * v * (c * c * 0.0084f); if (k <= -3) small_spots = spots;
    if (k >= -5) bumps_size += v * v * (steep * steep * c * c * 0.0416f);
  }
  const Rough& all_faces = broken[FACES]; const Rough& small_faces = broken[SMALL_FACES - FINEST + 1];
  // Stains and lichen grow in patches. Two numbers that follow the same breaks as the surface but are free of its height, mean 0, usual size 1.
  const F patch = clamp(broken[-2 - FINEST].p1 / root(small_spots), -2, 2), rust = clamp(all_faces.p1 / root(spots), -2, 2);
  F rock_tone = (1 + 0.16f * grit) * (1 + 0.07f * rust), stain = 0.35f * grit + 0.25f * rust; bumps_size *= worn * worn; F bumps = (all_faces.height - broken[-5 - FINEST].height) * worn;
  s1 = all_faces.s1 * worn; s2 = all_faces.s2 * worn; height = all_faces.height * worn; F rock_all = ALL_FACES * worn * worn, rock_seen = clear_faces * worn * worn;  // mean squared slopes
  // Layers follow the larger faces; the small ones stay on them and fray their edges.
  const F in_stack = s.bed_height + (all_faces.height - small_faces.height) * worn * upn + small_faces.p1 * 0.4f, large1 = (all_faces.s1 - small_faces.s1) * worn, large2 = (all_faces.s2 - small_faces.s2) * worn;
  // The build of the rock: joints and columns, layers, gas holes, crystals.
  C crystals = {one, one, one}; F rock_open = one, rock_sun = one;
  const F split = pick(SPLIT, s.rock), holes = pick(HOLES, s.rock);
  if (rocky) {
    const I columnar = pick(COLUMNS, s.rock) > 0, tall = columnar & (level_n < 0.6f);
    for (int set = 0; set < 2; set++) for (int k = -6; k <= LARGEST_JOINT; k++) {  // the joints of single blocks, and master joints 8 times as far apart that cut whole cliffs
      const F far_apart = s.crack_spacing + 3.f * set, gap = exp2(far_apart), size_k = clamp(whole(far_apart + 0.5f), -6, LARGEST_JOINT), v = visible(gap * per_m);
      const I mine = (size_k == float(k)) & (v > 0); if (!any(mine)) continue; const float lean = set ? 0.06f : 0.16f;
      const Rough& ragged = broken[std::max(0, std::min(k - 2 - FINEST, FACES))]; Plates t{}; if (any(mine & ~columnar)) t = blocks(upright(g, k, I{}), k, set, 47 + set, ragged);
      if (any(mine & columnar)) { const Plates p = plates(upright(g, k, tall), k, 47 + set, ragged); t = {columnar ? p.edge : t.edge, columnar ? p.to1 : t.to1, columnar ? p.to2 : t.to2, columnar ? p.a : t.a, columnar ? p.b : t.b, columnar ? p.c : t.c, columnar ? p.other : t.other}; }
      const F c = f(cell_size(k)), here = mine ? v : zero;
      // Blocks stand a little higher or lower and lean. Old edges are rounded. Between them runs a crack.
      F rise = t.other - t.a; rise = rise * rise * rise * (columnar ? f(0.5f) : f(0.3f)); const F face = clamp((size(rise) * 0.4f - t.edge) * c * per_m + 0.5f, 0, 1) * step(size(rise), 0.004f, 0.02f), round_off = step(t.edge, 0.10f, 0) * rind * 0.5f * (1 - split) * (1 - face);
      const F push = (rise < 0 ? f(-1.1f) : f(1.1f)) * face - round_off, cut = cut_by(t.edge * c, gap * (0.0015f + 0.018f * t.a * t.a * t.other * t.other), s.pixel) * here;
      s1 += (push * t.to1 + (t.b - 0.5f) * lean) * here; s2 += (push * t.to2 + (t.c - 0.5f) * lean) * here; if (!set) { bumps += (t.a - 0.5f) * 0.1f * c * here; bumps_size += here * (c * c * 0.0009f); } height += (t.a - 0.5f) * 0.1f * c * here;
      rock_open *= 1 - 0.8f * cut; rock_sun *= 1 - 0.9f * cut; rock_tone *= 1 + 0.06f * (t.a - 0.5f) * here;
    }
    if (any(split > 0)) {
      auto level_of = [&](F thick, F strong, uint32_t salt, float tint) {
        const F q1 = up1 + large1 * upn, q2 = up2 + large2 * upn, q = root(q1 * q1 + q2 * q2) + 0.03f, blur = q / (thick * per_m), v = step(blur, 0.5f, 0.2f) * strong, flat = upn * upn;
        const F more = strong * LAYER_SLOPE * flat * (up1 * up1 + up2 * up2 + (ALL_FACES - LOOSE_FACES) * worn * worn); if (any(v > 0)) {
          const Layers l = layers(in_stack / thick, q, blur, s.rock, salt); const F f1 = (flat * l.steeper * 0.8f + (1 - flat) * l.hard * 2.5f) * v;
          s1 += clamp(q1 * f1, -1.4f, 1.4f); s2 += clamp(q2 * f1, -1.4f, 1.4f); rock_tone *= 1 + tint * l.tone * v; stain += l.tone * v * 0.8f; rock_seen += more * v * v;
        }
        rock_all += more;
      };
      level_of(bed, layered ? split : zero, 5, 0.6f); level_of(exp2(pick(LEAF, s.rock)), split, 9, 0.3f);
    }
    if (any(holes > 0)) for (int k = -8; k <= -5; k++) {  // bubbles of gas, frozen in, in swarms
      const F v = step(cell_size(k) * 0.4f * per_m, 1, 3), many = holes * (1 + 0.8f * clamp(patch, -1, 1)); if (!any((v > 0) & (holes > 0))) continue;
      const Round r = rounds(g, k, 83, broken[std::max(0, k - 2 - FINEST)]); const F in = r.chance < many ? step(r.far, 1, 0.75f) * v : zero; s1 += r.x * in * 1.3f; s2 += r.y * in * 1.3f; rock_open *= 1 - 0.5f * in; rock_sun *= 1 - 0.35f * in;
    }
    const F size_c = pick(CRYSTAL, s.rock), dark = pick(DARK, s.rock);
    for (int k = -11; k <= -7; k++) {
      const F here = size_c == float(k) ? step(cell_size(k) * per_m, 1, 3) * (1 - 0.3f * rind) * (1 - varnish) : zero; if (!any(here > 0.01f)) continue;
      const Plates t = plates(place(g, k), k, 77, broken[0]); const F ink = 0.18f + 0.4f * dark, light = 1 / (1 - (1 - ink) * dark); const I black = t.a < dark, grey = t.b < 0.35f, pink = t.b > 0.72f;
      const C own = {black ? ink * light : grey ? 0.80f * light : pink ? 1.22f * light : 1.055f * light, black ? ink * light : grey ? 0.84f * light : pink ? 1.00f * light : 1.13f * light, black ? ink * light : grey ? 0.90f * light : pink ? 0.88f * light : 1.16f * light};
      crystals = mix(crystals, own, here);
    }
  }
  { // what is too small to see of all that
    // From so close that the next joint is out of sight, joints are no roughness.
    for (int set = 0; set < 2; set++) { const F gap = exp2(s.crack_spacing + 3.f * set) * per_m, gap_v = visible(gap), many = JOINT_SLOPE * step(gap, 6000, 700); rock_all += many; rock_seen += rocky ? many * gap_v * gap_v : zero; rock_sun *= 1 - 0.012f * (rocky ? 1 - gap_v : one); }
    for (int k = -8; k <= -5; k++) { const F v = rocky ? step(cell_size(k) * 0.4f * per_m, 1, 3) : zero; rock_all += holes * HOLE_SLOPE; rock_seen += holes * HOLE_SLOPE * v * v; rock_sun *= 1 - 0.35f * 0.75f * ROUND_SHARE * holes * (1 - v); rock_open *= 1 - 0.5f * 0.75f * ROUND_SHARE * holes * (1 - v); }
  }
  // ---- Colour. Water in the pores: light is thrown forward and swallowed more (Twomey 1986).
  const F wet = s.wetness * s.wetness * (3 - 2 * s.wetness), film = step(s.wetness, 0.85f, 1);
  auto wetter = [&](C k, float more) { return k * (1 + wet * more); };
  C bare = back(wetter(rock_k, 0.8f)), scree = bare;  // solid rock; stones that broke from it
  // Layered rock has the iron of the time when it was laid down. It is pale, yellow, orange or red, by formation: a stack of 16 layers.
  if (any(own_iron + soil_iron > 0)) {
    const F known = layered ? step(s.pixel / bed, 32, 8) : zero; const I kind = (I)(shuffle(key_of(__builtin_convertvector(whole(in_stack / (bed * 16)), I), s.rock, 21)) >> 30);
    auto stained = [&](F goethite, F hematite) { return back(wetter(rock_k + pigment(GOETHITE, goethite * own_iron) + pigment(HEMATITE, hematite * own_iron), 0.8f)); };
    const F g = pick(KIND_GOETHITE, kind), h = pick(KIND_HEMATITE, kind), fresh = known * exp(s.soil * -4) * (1 - 2 * s.beside);  // thin soil has the colour of the layer below it. Deep soil has crept in from many layers, and near a border from both rocks
    const C one_layer = stained(g, h); bare = scree = one_layer;
    if (any(fresh < 1)) { C mean = {zero, zero, zero}; for (int n = 0; n < 4; n++) mean = mean + stained(f(KIND_GOETHITE[n]), f(KIND_HEMATITE[n])) * f(0.25f); bare = mix(mean, one_layer, known); scree = mix(mean, one_layer, fresh); }
    fines_k = fines_k + pigment(GOETHITE, mix(f(13.5f), g, fresh) * soil_iron * 0.06f) + pigment(HEMATITE, mix(f(2), h, fresh) * soil_iron * 0.06f);  // moving grains rub it off
  }
  if (border) {
    const F iron2 = pick(IRON, s.next_rock); const C across = mix(rock(0, s.next_rock), rock(1, s.next_rock), rind) + pigment(GOETHITE, iron * 0.15f * (1 - red) + 13.5f * iron2) + pigment(HEMATITE, iron * 0.15f * red + 2 * iron2);
    scree = mix(scree, back(wetter(across, 0.8f)), s.beside);
  }
  bare = mix(bare, seen(detail::varnish), varnish); scree = mix(scree, seen(detail::varnish), varnish);
  // Round stones have travelled, so they come from several rocks: quartzite, basalt, sandstone.
  const F foreign = hi(s.roundness * 0.5f, 0.85f * carried); const I others[3] = {I{} + 10, I{} + 2, I{} + 6}; C guest[3] = {scree, scree, scree}, pebble = scree;
  if (any((foreign > 0) & (s.loose > 0))) { for (int i = 0; i < 3; i++) guest[i] = back(wetter(rock(1, others[i]), 0.8f)); pebble = mix(scree, (guest[0] + guest[1] + guest[2]) * f(1 / 3.f), foreign); }
  const C fines = back(wetter(fines_k, 1.5f)), loose = mix(fines, pebble, stony);
  bumps_size = root(bumps_size);
  rank = 1 / (1 + exp(bumps / bumps_size * -1.7f)); open = clamp(0.94f + 0.06f * bumps / bumps_size, 0.6f, 1);
  // Low places fill with loose material first.
  const F sharp = clamp(0.02f / s.pixel, 0, 6), loose_here = mix(ground_share, clamp((ground_share - rank) * (1 + sharp) + ground_share + (0.5f - ground_share) * clamp(sharp, 0, 1), 0, 1), clamp(sharp, 0, 1) * step(ground_share, 0, 0.05f) * step(ground_share, 1, 0.95f));
  // Loose ground is lower and finer: crumbs of soil, dust shaken by impacts. Clean sand is smooth but for its ripples.
  const F uneven = mix(mix(f(0.06f), f(0.7f), hi(covered(s.soil, 0.1f), step(s.sorting, 0.85f, 0.5f))) * step(s.wetness, 1.1f, 0.5f), f(0.54f), airless);  // dust of the Moon: 17 degrees from 1 mm to 6 cm
  if (near) { s1 = mix(s1, small_faces.s1 * uneven, loose_here); s2 = mix(s2, small_faces.s2 * uneven, loose_here); height = mix(height, small_faces.height * uneven, loose_here); }
  F loose_all = LOOSE_FACES * uneven * uneven, loose_seen = clear_small * uneven * uneven;
  // Wind ripples, in clean dry sand: 300 grains apart, further where the wind is strong.
  const F blown = step(size(middle + 1.6f), 1.9f, 1.1f) * step(s.sorting, 0.55f, 0.8f) * step(s.wetness, 0.35f, 0.15f) * covered(s.loose, 0.05f) * step(s.cover, 0.4f, 0.1f) * step(s.soil, 0.03f, 0.005f) * step(s.wind_e * s.wind_e + s.wind_n * s.wind_n, 16, 49) * (1 - airless) * step(level_n, 0.75f, 0.87f) * (1 - s.worn);  // who lays dunes draws their ripples too
  if (any(blown > 0)) {
    const F wave = 0.3f * exp2(middle) * (0.6f + 0.05f * root(s.wind_e * s.wind_e + s.wind_n * s.wind_n)), v = visible(wave * per_m) * blown;
    if (bare_near && any(v > 0)) { Ripples r = ripples(g, -1, w1, w2, wave * 2); s1 += r.slope * w1 * v * loose_here; s2 += r.slope * w2 * v * loose_here; height += r.height * wave * v * loose_here; bumps += r.height * wave * v * 8; }
    loose_all += blown * RIPPLE_SLOPE; loose_seen += near ? v * v * RIPPLE_SLOPE : zero;
  }
  // Stones, by size. Soil sticks together in crumbs and clods, which are drawn the same way but have the colour of the soil.
  const bool dusty = any((ground_share > 0) & (snowed < 0.995f) & (ice_share < 0.995f));  // else there is nothing loose to see
  const F crumbs = hi(covered(s.soil, 0.08f) * step(s.wetness, 1, 0.4f), airless * 0.12f) * (1 - stony);
  F full[CLASSES], share[CLASSES], earth[CLASSES], all = one; C drawn = {zero, zero, zero}, between = loose;
  const F coarse_skin = 0.9f - 0.8f * s.roundness, stone_rough = stone_slope(s.roundness) + 0.25f * coarse_skin * coarse_skin, narrow = 1 / spread, pack = packing(s.roundness) * (near ? g.lean : one), most = 1 - exp(-pack);
  if (dusty) for (int i = 0; i < CLASSES; i++) {  // a bell curve of sizes, with a longer tail of small stones that fill the gaps
    F x = (float(i + SMALLEST) + 9.65f - middle) * narrow, t = hi(1 - x * x * (x < 0 ? f(1 / 24.f) : f(1 / 12.f)), zero), t3 = t * t * t;
    full[i] = lo(t3 * t3 * (0.4f * narrow), f(0.5f)); if (i > 0) all *= 1 - full[i];
  }
  F seen_share = zero, all_share = f(1e-4f), clear[CLASSES], stone_sun = one, stone_sky = one;
  const F keep = lo(one, 0.95f * stony / hi(1 - all, f(1e-4f)));  // never more stones than there are
  if (dusty) for (int i = 0; i < CLASSES; i++) {
    F want = full[i] * (i > 0 ? keep : 1 - stony) * ((s.stones_drawn > 0) & (cell_size(i + SMALLEST) * 0.5f >= s.stones_drawn) ? zero : one), clod = crumbs * CLODS[i]; share[i] = lo(want + clod, most); stones_left *= 1 - share[i];
    if (!near) continue;
    earth[i] = i > 0 ? clod / (clod + want + 1e-6f) : one; F w = share[i]; full[i] = lo(w * (1 + w * (0.5f + w * (0.333f + w * 0.4f))) / pack, one); drawn = mix(drawn, mix(pebble, fines, earth[i]), w);
  }
  // Stones fade all together: when those that can be seen hide too little of the ground, they go as well, or a few would lie on bare smooth ground.
  if (dusty) for (int i = 0; i < CLASSES; i++) { clear[i] = step(cell_size(i + SMALLEST) * 0.7f * per_m, 1, 3); seen_share += share[i] * clear[i]; all_share += share[i]; }
  { const F together = step(seen_share / all_share, 0.08f, 0.3f); if (dusty) for (F& v : clear) v *= together; }
  if (near) { F rest = 1 / stones_left; between = {hi((loose.r - drawn.r) * rest, fines.r * 0.2f), hi((loose.g - drawn.g) * rest, fines.g * 0.2f), hi((loose.b - drawn.b) * rest, fines.b * 0.2f)}; }
  F unseen = 1 - stones_left, unseen_slope = unseen, between_stones = stones_left;  // shares of the loose ground
  // From large to small: a large stone hides the small ones under it, so most pixels are done after a few sizes.
  C on_loose = loose;
  if (bare_near && dusty) {
    Shadow shadows[CLASSES]; I own_class = I{} - 99; bool shown[CLASSES] = {}; F lx = zero, ly = zero; 
    if (sun) { F up = 1 / hi(sun_up, f(0.08f)); lx = (s.sx * g.ax + s.sy * g.ay + s.sz * g.az) * up; ly = (s.sx * g.bx + s.sy * g.by + s.sz * g.bz) * up; }
    F seams = zero, left = one; unseen = unseen_slope = zero; F bare_left = one, crowd = zero, crowd_left = one, t1 = zero, t2 = zero, th = zero; on_loose = {zero, zero, zero};  // share not yet covered; share without a stone that can be seen; usual height of the stones around
    auto add = [&](C c, F w) { on_loose = {on_loose.r + c.r * w, on_loose.g + c.g * w, on_loose.b + c.b * w}; };
    const bool some = any(loose_here > 0);
    for (int i = CLASSES - 1; i >= 0; i--) {
      const int k = i + SMALLEST; const float c = cell_size(k); const F v = clear[i], part = share[i] * (1 - v); const C colour = mix(pebble, fines, earth[i]); F covers = part;
      shown[i] = some && any((v > 0) & (share[i] > 0.006f) & (left > 0.04f) & (loose_here > 0));
      add(colour, left * part);
      if (shown[i]) {
        Stones t = stones(g, k, full[i], s.roundness, s.pixel, lx, ly, broken[std::max(0, std::min(k - 2 - FINEST, FACES))], shadows[i]);
        const Rough& skin = broken[std::max(0, std::min(k - 1 - FINEST, FACES))];
        // Which rock it is: its own, or one of three others. Then lighter or darker, warmer or cooler, with a mean of 1.
        F m = t.mask * v, tone = (1 + t.tone * mix(f(0.42f), f(0.12f), earth[i])) * (1 + 0.10f * grit), hue = t.hue * mix(f(0.10f), f(0.02f), earth[i]), lot = t.lot * 3 / hi(foreign, f(1e-3f));
        C one_stone = scree; one_stone = mix(one_stone, guest[0], lot < 1 ? one : zero); one_stone = mix(one_stone, guest[1], (lot >= 1) & (lot < 2) ? one : zero); one_stone = mix(one_stone, guest[2], (lot >= 2) & (lot < 3) ? one : zero);
        one_stone = mix(one_stone, fines, earth[i]);
        add({one_stone.r * tone * (1 + hue), one_stone.g * tone, one_stone.b * tone * (1 - hue)}, left * m); covers += m;
        F w = bare_left * m * loose_here; t1 += (t.slope1 + skin.s1 * coarse_skin) * w; t2 += (t.slope2 + skin.s2 * coarse_skin) * w; th += t.height * w; seams += t.seam * w;
        own_class = (m * bare_left > 0.5f) & (own_class < -90) ? I{} + k : own_class; bare_left *= 1 - m;
      } else { add(colour, left * share[i] * v); covers += share[i] * v; }
      unseen += left * part; unseen_slope += left * share[i] * (1 - v * v); left *= 1 - covers; crowd += crowd_left * share[i] * v * (0.24f * c); crowd_left *= 1 - share[i] * v;
    }
    { const F mixed = mix(f(0.30f), f(0.10f), s.sorting) * fine_grit; add({between.r * (1 + 1.2f * mixed), between.g * (1 + mixed), between.b * (1 + 0.7f * mixed)}, left); }  // grains of many rocks and sizes
    between_stones = left; F keep_ground = mix(one, left, loose_here); s1 = s1 * keep_ground + t1; s2 = s2 * keep_ground + t2; height = height * keep_ground + th;
    F seen_stones = 1 - crowd_left; crowd = hi(crowd, f(1e-5f));
    F reach = lo(height / crowd, f(2)); stone_sky = mix(one, clamp(0.56f - 0.06f * s.roundness + 0.4f * reach, 0, 1), seen_stones) * (1 - 0.5f * seams); stone_sun = 1 - 0.6f * seams;
    rank = mix(rank, bare_left < 0.5f ? crowd_left + seen_stones * clamp(reach * 0.6f, 0, 1) : rank * crowd_left, loose_here);
    const F tall = mix(f(0.55f), f(0.88f), s.roundness);  // broken stones have flat tops
    if (sun) for (int i = 0; i < CLASSES; i++) if (shown[i]) stone_sun *= mix(one, past_stones(shadows[i], i + SMALLEST, hi(height, zero), own_class == i + SMALLEST, tall), clear[i]);
  }
  // Shapes too small to see still shade each other, so nothing changes its brightness when they come into sight.
  const Shade of_rock = shade(rock_all, rock_seen, tan2), of_loose = shade(loose_all, loose_seen, tan2); const F on_seen = 1 - unseen - between_stones;
  F sunlit = mix(rock_sun * of_rock.sun, stone_sun * (on_seen + between_stones * of_loose.sun + unseen * (1 - STONE_SHADE)), loose_here);
  open *= mix(rock_open * of_rock.sky, stone_sky * (on_seen + between_stones * of_loose.sky + unseen * (1 - STONE_GLOOM)), loose_here);
  const F hidden = mix(rock_all - rock_seen, between_stones * (loose_all - loose_seen) + unseen_slope * stone_rough, near ? loose_here : ground_share);  // mean squared slope of what is too small to see
  const C on_rock_bare = {bare.r * crystals.r, bare.g * crystals.g, bare.b * crystals.b};
  C on_rock = {on_rock_bare.r * rock_tone * (1 + 0.08f * stain), on_rock_bare.g * rock_tone, on_rock_bare.b * rock_tone * (1 - 0.2f * stain)};
  // Moss fills the wet lows. Lichens grow outward as round patches, each of one kind.
  if (any(s.lichen > 0)) {
    const F mossy = s.lichen * step(s.rain, 900, 2000) * 0.6f, low = 1 / (1 + exp((bumps / bumps_size * 0.6f + patch * 0.8f) * -1.7f)), grown = clamp((mossy - low) * 14 + 0.5f, 0, 1);
    F crust = (s.lichen - mossy) / (1 - mossy + 1e-3f); const C kinds = seen(lichen_grey) * f(0.44f) + seen(lichen_dark) * f(0.28f) + seen(lichen_yellow) * f(0.2f) + seen(lichen_orange) * f(0.08f);
    auto one_kind = [&](F n) { C c = mix(seen(lichen_grey), seen(lichen_dark), n > 0.44f ? one : zero); c = mix(c, seen(lichen_yellow), n > 0.72f ? one : zero); return mix(c, seen(lichen_orange), n > 0.92f ? one : zero); };
    for (int k = -3; k >= -6 && any(crust > 0.01f); k--) {
      const float c = cell_size(k); const F v = step(c * 0.6f * per_m, 1.5f, 4), part = lo(crust * 0.5f, f(ROUND_SHARE)), chance = part * (1 / ROUND_SHARE); C kind = kinds; F in = part;
      if (bare_near && any(v > 0)) {
        const Round r = rounds(g, k, 101, broken[std::max(0, k - 1 - FINEST)]); const F seen_in = r.chance < chance ? (1 - step(r.far, 0.92f, 1)) * (0.7f + 0.3f * step(r.far, 0.2f, 0.75f)) * 1.07f : zero; in = mix(part, seen_in, v);
        kind = mix(kinds, one_kind(r.kind), v);
      }
      on_rock = mix(on_rock, kind, in); crust = (crust - part) / (1 - part);
    }
    // Where they cover much, they grow until they meet.
    crust = clamp(crust, 0, 1); C kind = kinds; F in = crust; const F v = visible(cell_size(-5) * per_m);
    if (bare_near && any((crust > 0.02f) & (v > 0))) { const Plates t = plates(place(g, -5), -5, 107, broken[-5 - FINEST]); in = mix(crust, t.a < crust ? step(t.edge, 0, 0.04f) : zero, v); kind = mix(kinds, one_kind(t.b), v) * (1 + 0.15f * grit); }
    on_rock = mix(on_rock, kind, in);
    on_rock = mix(on_rock, seen(moss) * (1 + 0.25f * grit + 0.12f * rust), mix(mossy, grown, clamp(0.02f * per_m, 0, 1) * step(mossy, 0, 0.12f) * step(mossy, 1, 0.88f)));
  }
  C c = mix(on_rock, on_loose, loose_here);
  // Dried mud splits into plates.
  const F mud = step(middle, -3.5f, -5) * step(s.wetness, 0.5f, 0.2f) * step(s.loose, 0.02f, 0.1f) * step(s.soil, 0.1f, 0) * step(s.cover, 0.3f, 0) * (s.cause == 5 ? one : zero);
  if (any(mud > 0.001f)) {
    F c_tone = one;
    const F wide = clamp(s.loose * 0.4f, 0.04f, 0.4f), unseen = mud * (1 - visible(wide * per_m)); sunlit *= 1 - 0.13f * unseen; open *= 1 - 0.12f * unseen;
    const F plate = whole(log2(wide) + 0.5f);
    if (bare_near) for (int k = -5; k <= -1; k++) {
      F here = plate == float(k) ? mud * visible(wide * per_m) : zero; if (!any(here > 0.01f)) continue;
      Plates t = plates(place(g, k), k, 53, broken[k - 2 - FINEST]), small = plates(place(g, k - 2), k - 2, 59, broken[k - 4 - FINEST]); const float c = cell_size(k);
      F cut = cut_by(t.edge * c, c * (0.010f + 0.10f * t.a * t.other), s.pixel), fine_cut = cut_by(small.edge * c * 0.25f, c * 0.012f * step(size(small.a - small.other), 0.25f, 0.7f), s.pixel);
      cut = hi(cut, fine_cut * 0.7f) * here; F curl = step(t.edge, 0.13f, 0.03f) * 0.35f * here * (1 - cut);  // edges dry first and curl up
      s1 += curl * t.to1 + (t.b - 0.5f) * 0.1f * here; s2 += curl * t.to2 + (t.c - 0.5f) * 0.1f * here;
      open *= 1 - 0.85f * cut; sunlit *= 1 - 0.95f * cut; c_tone = c_tone * (1 + 0.12f * (t.a - 0.5f) * here);
    }
    c = c * c_tone;
  }

  // ---- What lies on top. Low places fill first: a layer that hides `share` of the ground hides the lowest `share` of it.
  const F crisp = clamp(0.01f / s.pixel, 0, 1);
  auto lies = [&](F part) { return mix(part, clamp((part - rank) * (8 + 32 * crisp) + 0.5f, 0, 1), crisp * step(part, 0, 0.08f) * step(part, 1, 0.92f)); };
  // Snow fills what lies low, tufts stand on what is high. `part` of the ground is taken by the lowest places (way -1) or the highest (way 1), counted over rises of 2^from down to 2^to m and then the stones.
  // Heights too small to see make the edge soft, so the mean stays the same at every distance.
  F tuft1 = zero, tuft2 = zero, tuft = zero;  // slopes and height of what was counted last
  auto patches = [&](F part, int from, int to, float way) {
    tuft1 = tuft2 = tuft = zero; if (!any((part > 0.01f) & (part < 0.99f) & (s.pixel < 0.5f * cell_size(from)))) return part;
    const float each = 0.8f / float(from - to + 1); F known = zero;
    for (int k = from; k >= to; k--) {
      const float c = cell_size(k), a = std::sqrt(each) / 0.204f; const F v = visible(c * per_m); if (!any(v > 0)) break;
      const Rough h = facets(g, k, broken[std::max(0, std::min(k - 2 - FINEST, FACES))]); tuft += h.height * v * a; tuft1 += h.s1 * v * a; tuft2 += h.s2 * v * a; known += v * v * each;
    }
    const F small = clamp(0.03f / s.pixel, 0, 1) * 0.4f, place = clamp(rank, 0.01f, 0.99f), p = clamp(part, 0.002f, 0.998f); known += small * small;
    const F stands = tuft + log2(place / (1 - place)) * (0.41f * small), taken = 1 / (1 + exp((stands * way + log2(p / (1 - p)) * 0.41f) * -1.7f / root(1 - known)));
    return mix(part, taken, step(part, 0, 0.02f) * step(part, 1, 0.98f));
  };
  F top = zero, flat = zero, rough = f(0.85f), mirror = f(0.04f), base = mix(f(0.06f), f(0.03f), ground_share);
  auto cover_with = [&](C colour, F part, float slope, F roughness, float reflect) {
    c = mix(c, colour, part); flat = mix(flat, one, part); base = mix(base, f(slope), part); rough = mix(rough, roughness, part); mirror = mix(mirror, f(reflect), part);
  };
  C through = {zero, zero, zero}; F reach = zero, glass = zero, tilt1 = zero, tilt2 = zero, shaded = one;  // tilts and light of the shapes of what lies on top
  if (any(s.melt > 0)) {  // glass on young lava
    glass = s.melt * (1 - rind); c = mix(c, seen(lava_glass), glass); rough = mix(rough, f(0.45f), glass);
  }
  if (any(film > 0)) {  // a film of water: a flat mirror. Porous ground shows it only when full
    const F puddle = lies(film * 0.5f); rough = mix(rough, f(0.2f), puddle); mirror = mix(mirror, f(0.022f), film); flat = mix(flat, one, puddle);
  }
  if (any(s.sulphur > 0)) c = mix(c, mix(seen(sulphur_crust), seen(salt_crust), (icy | ((s.cause != 2) & (s.heat <= 0) & (kelvin < 320))) ? one : zero),
                                    mix(s.sulphur, clamp((s.sulphur - 1 / (1 + exp(patch * -1.7f))) * 8 + 0.5f, 0, 1), crisp * step(s.sulphur, 0, 0.08f) * step(s.sulphur, 1, 0.92f)));
  if (any(s.dust > 0)) {  // dust, ash or frost: what it is follows from what made the place
    C powder_k = mix(stuff(detail::dust), stuff(ash), s.cause == 2 ? one : zero); powder_k = mix(powder_k, stuff(moon_dust), s.cause == 3 ? airless : zero);
    C powder = mix(back(wetter(powder_k, 1.5f)), back(snow_k(f(0.0001f), f(2e-6f))), s.cause == 20 ? one : zero);
    cover_with(powder, lies(covered(s.dust, 0.0008f)), 0.03f, f(0.95f), 0.04f);
  }
  if (any(s.cover > 0)) {  // plants too small or too far to be drawn as shapes. A closed canopy is darker than its leaves: light is lost between them
    const I needles = (s.plant == 2) & (s.trees <= 0), woods = needles | (((s.plant == 3) | (s.plant == 4) | (s.plant == 8) | (s.plant == 13)) & (s.trees <= 0)), mossy = (s.plant == 1) | (s.plant == 15);
    C green = mix(mix(seen(grass), seen(moss), mossy ? one : zero), seen(leaf), woods ? one : zero); green = mix(green, seen(needle), needles ? one : zero);
    // Crowns belong to trees. From so near that a pixel is smaller than a crown the ground under them is seen: last year's leaves, one by one.
    const F below = s.trees * step(s.pixel, 3, 0.3f), leaves = s.cover * (1 - s.plants_drawn), crowns = lo(s.trees * (1 - s.plants_drawn), s.trees - below), low = clamp((leaves - s.trees * (1 - s.plants_drawn)) / hi(1 - s.trees * (1 - s.plants_drawn), f(0.05f)), 0, 1);
    const F fallen = hi(s.cover * s.plants_drawn * (woods ? f(0.85f) : f(0.5f)), below * (s.soil > 0.02f ? f(0.9f) : f(0.5f)));
    if (any(fallen > 0)) {
      F tone = one, warmer = zero, lean1 = zero, lean2 = zero, lit = one;
      if (near) for (int k = -4; k >= -6; k--) {  // leaves of 6 to 1.5 cm in three layers, the small ones are broken pieces that show between the others
        const float c0 = cell_size(k); const F v = visible(c0 * per_m); if (!any((v > 0) & (fallen > 0))) break;
        const Plates p = plates(place(g, k), k, 167 + k, broken[std::max(0, k - 1 - FINEST)]); const F on = k == -6 ? one : p.other + p.a > 0.9f ? v : zero, edge = step(p.edge * c0 * per_m, 1.2f, 0) * v;
        tone = mix(tone, 0.55f + 0.9f * p.b, on * v); warmer = mix(warmer, p.c - 0.5f, on * v); lean1 = mix(lean1, (p.a - 0.5f) * 0.9f, on * v); lean2 = mix(lean2, (p.b - 0.5f) * 0.9f, on * v); lit = lit * (1 - 0.35f * edge * on);
      }
      C leaf_c = back(wetter(stuff(litter), 1.5f)) * tone; leaf_c = {leaf_c.r * (1 + 0.25f * warmer), leaf_c.g, leaf_c.b * (1 - 0.35f * warmer)};
      const F part = lies(fallen); cover_with(leaf_c, part, 0.12f, f(0.7f), 0.04f); tilt1 += lean1 * part; tilt2 += lean2 * part; shaded = mix(shaded, lit, part);
    }
    // Grass and herbs stand in tufts, darker between them.
    const F tufts = patches(low, 0, -7, 1), high = clamp(1 + 0.35f * (tuft - 1 + low), 0.3f, 1.7f), seen_tufts = tufts * step(s.pixel, 0.12f, 0.03f);
    // Dead grass is gold where it is hot, pale where it is dry and cool, red-brown on cold heights, dark in a marsh. The climate says which, not the kind of plant: kinds have borders.
    // Shrubs keep small hard leaves: grey-green where it is dry, olive where they drink, grey twigs where the winter is cold.
    const F hot = step(kelvin, 286, 295), arid = step(s.rain, 700, 250), cold = step(kelvin, 277, 270) * step(s.rain, 1, 50);
    C tint = mix(mix(C{one, one, one}, C{f(0.95f), f(1.03f), f(1.16f)}, arid), C{f(1.12f), f(1.02f), f(0.80f)}, hot); tint = mix(tint, C{f(0.68f), f(0.63f), f(0.72f)}, cold); green = mix(green, seen(moss), cold * 0.6f);
    const F soaked = 1 - 0.3f * step(s.wetness, 0.35f, 0.8f); const C dead = seen(dry_grass) * soaked, straw = {dead.r * tint.r, dead.g * tint.g, dead.b * tint.b};
    const C hard = mix(C{f(0.125f), f(0.122f), f(0.088f)}, C{f(0.058f), f(0.070f), f(0.038f)}, s.plant_health), shrub = mix(hard, C{f(0.115f), f(0.100f), f(0.082f)}, s.bare_trees * 0.8f);
    cover_with(mix(mix(straw, green, s.plant_health), shrub, s.shrubs) * (woods ? f(0.42f) : mix(f(0.95f), f(0.8f), s.plant_health)) * mix(one, high, step(s.pixel, 0.12f, 0.03f)), tufts, 0.35f, f(0.6f), 0.04f);
    tilt1 = mix(tilt1, tuft1 * 0.08f, seen_tufts); tilt2 = mix(tilt2, tuft2 * 0.08f, seen_tufts);
    cover_with(mix(mix(seen(leaf) * f(0.42f), C{f(0.110f), f(0.087f), f(0.066f)}, s.bare_trees), seen(needle) * f(0.42f), s.needles), crowns * mix(f(1), f(0.7f), s.bare_trees * (1 - s.needles)), 0.35f, f(0.6f), 0.04f);  // twigs without leaves let the ground show
    through = green * (leaves * s.plant_health * 0.9f); reach = leaves * 0.0002f;
  }
  // Sea ice: floes drift apart and press together. Wide leads around floes of 64 m, narrower cracks every 16 m. Thin ice lets the dark sea shine through.
  F lead = zero;
  if (any(afloat)) {
    const F here = afloat ? one : zero, part = mix(f(0.055f), f(0.010f), step(s.ice, 0.1f, 2)) * (1 + step(kelvin, 266, 273)); lead = 1 - (1 - part * LEAD_LENGTH) * (1 - 0.3f * part * LEAD_LENGTH); F tone = one;
    if (near) {
      Rough torn = {zero, zero, zero, zero, zero}; const Rough& fine = all_faces; F rough1 = fine.s1 * 1.6f, rough2 = fine.s2 * 1.6f; lead = zero;
      for (int k = 0; k <= 3; k++) { const float c = cell_size(k); const F v = visible(c * per_m) * here; if (!any(v > 0)) continue; const Rough h = facets(g, k, fine); rough1 += h.s1 * v; rough2 += h.s2 * v; torn.p1 += h.p1 * (v * c * 0.6f); torn.p2 += h.height * (v * c * 0.6f); }
      for (int k = 6; k >= 4; k -= 2) {
        const float c = cell_size(k); const F v = visible(c * per_m) * here, open_mean = part * (k == 6 ? LEAD_LENGTH : 0.3f * LEAD_LENGTH); F cut = open_mean;
        if (any(v > 0)) {
          const Plates t = plates(place(g, k), k, 131, torn); const F both = t.a * t.other; cut = cut_by(t.edge * c, c * part * (k == 6 ? 0.3f + 2.8f * both : 0.6f * step(both, 0.3f, 0.45f) * 2.38f), s.pixel);
          // Where two floes were pressed together, blocks pile up beside the edge.
          const F pile = step(both, 0.22f, 0.1f) * step(t.edge * c, 0.05f * c, 0.01f * c) * v * (1 - cut); tilt1 += (rough1 * 0.55f + 0.2f * t.to1) * pile; tilt2 += (rough2 * 0.55f + 0.2f * t.to2) * pile; height += pile * 0.012f * c;
          cut = mix(open_mean, cut, v); tone *= 1 + (k == 6 ? 0.35f : 0.12f) * (t.b - 0.5f) * v;
        }
        lead += (1 - lead) * cut;
      }
      const F small = visible(per_m) * 0.4f;  // broken pieces float in the leads
      if (any((lead > 0) & (small > 0) & afloat)) { const Plates p = plates(place(g, 0), 0, 137, broken[7]); lead *= 1 - small * (p.a < 0.4f ? step(p.edge, 0.02f, 0.05f) : zero); }
    }
    const C sea = {f(0.02f), f(0.035f), f(0.045f)}, floe = mix(sea, back(snow_k(f(0.1f), f(2e-7f))), covered(s.ice, 0.35f)) * tone;
    cover_with(mix(floe, sea, lead), here, 0.03f, mix(f(0.4f), f(0.15f), lead), 0.02f); top = mix(top, 0.35f * (1 - lead), here); through = mix(through, floe * f(0.5f), here); reach = mix(reach, f(0.05f), here);
  }
  // Glacier ice: bubbles close together near the surface, further apart in old deep ice, which is blue.
  if (const F glacier = afloat ? zero : ice_share; any(glacier > 0)) {
    const F gap = mix(f(0.006f), f(0.09f), step(s.surface_age, 2, 12) * step(s.ice, 1, 60)); const C ice_c = back(snow_k(gap, f(3e-7f)));
    cover_with(ice_c * (1 + 0.05f * grit), glacier, 0.05f, mix(f(0.45f), f(0.12f), film), 0.018f); top = mix(top, f(0.35f), glacier); through = mix(through, ice_c, glacier); reach = mix(reach, gap * 4, glacier);
  }
  // Snow.
  if (any(s.snow > 0)) {
    const F now = kelvin - s.swing, size = snow_grain(now, s.snow_age, s.snow_density), share_here = patches(snowed, 5, -3, -1) * (1 - lead); const C snow_c = snow_colour(now, s.snow_age, s.snow_density);
    cover_with(snow_c, share_here, 0.02f, f(0.7f), 0.018f); top = mix(top, f(0.22f), share_here); through = mix(through, snow_c, share_here); reach = mix(reach, size * 12, share_here); shaded = mix(shaded, one, share_here); tilt1 *= 1 - share_here; tilt2 *= 1 - share_here;
    if (near) for (int k = -10; k <= -9; k++) {  // single crystals lie flat enough to flash like small mirrors
      const F v = step(cell_size(k) * 0.4f * per_m, 0.7f, 2) * share_here; if (!any(v > 0)) continue;
      const Round r = rounds(g, k, 149, broken[0]); const F in = r.far < 1 ? v * 0.9f : zero; tilt1 += (byte(r.name, 0) - 0.5f) * 1.2f * in; tilt2 += (byte(r.name, 1) - 0.5f) * 1.2f * in; rough = mix(rough, f(0.12f), in);
    }
  }
  // Glow. Lava grows a dark crust within seconds; it breaks into plates and the hot inside shows between them.
  F glow = zero, glow_green = zero;
  if (any(s.heat > 700)) {  // below 750 K nothing can be seen
    auto shine = [&](F kelvins, F w) {
      const F kilo = clamp(kelvins, 700, 1900) * 0.001f, red_light = step(kelvins, 700, 760) * (1 - glass * 0.05f) * exp(HOT[0] + HOT[1] * 0.001f / kilo + HOT[2] * 1000 * kilo) * w;
      glow += red_light; glow_green += red_light * hi(HOT[3] + kilo * (HOT[4] + kilo * HOT[5]), zero);
    };
    F open_share = f(LAVA_OPEN); const F v = visible(0.5f * per_m);
    if (near && any(v > 0)) { Plates t = plates(place(g, -1), -1, 61, broken[-3 - FINEST]); F seen = 1 - step(t.edge, 0, 0.09f); open_share = mix(open_share, seen, v); c = c * (1 + 0.3f * (t.a - 0.5f) * v); }
    shine(s.heat * 0.78f, 1 - open_share); shine(lo(s.heat * 1.1f, hi(s.heat, f(1480))), open_share);
  }

  // Drops stand on wet rock and leaves, 1 to 5 mm wide.
  if (near && any((s.wetness > 0.5f) & (film < 1))) for (int k = -8; k <= -7; k++) {
    const F v = step(cell_size(k) * 0.4f * per_m, 1, 3) * step(s.wetness, 0.5f, 0.8f) * (1 - film) * (1 - flat) * (1 - loose_here); if (!any(v > 0)) continue;
    const Round r = rounds(g, k, 151, broken[0]); const F in = (r.chance < 0.7f ? step(r.far, 1, 0.9f) : zero) * v; tilt1 += r.x * in * -0.9f; tilt2 += r.y * in * -0.9f; rough = mix(rough, f(0.05f), in); mirror = mix(mirror, f(0.02f), in); c = c * (1 - 0.25f * in * r.far);
  }

  const F left = 1 - flat; s1 = s1 * left + small_faces.s1 * top + tilt1; s2 = s2 * left + small_faces.s2 * top + tilt2;  // snow and ice have a low broken surface of their own
  out.red = lo(c.r, one); out.green = lo(c.g, one); out.blue = lo(c.b, one);
  out.slope_variance = base + hidden * left + (LOOSE_FACES - clear_small) * top * top; out.roughness = lo(root(rough * rough + 2 * out.slope_variance), one); out.mirror = mirror;
  out.through_red = through.r; out.through_green = through.g; out.through_blue = through.b; out.spread = reach;
  out.glow_red = glow; out.glow_green = glow_green; out.glow_blue = zero;
  F nx = s.nx - s1 * g.ax - s2 * g.bx, ny = s.ny - s1 * g.ay - s2 * g.by, nz = s.nz - s1 * g.az - s2 * g.bz, nl = 1 / root(nx * nx + ny * ny + nz * nz);
  out.nx = nx * nl; out.ny = ny * nl; out.nz = nz * nl; out.height = height * left;
  out.sunlit = mix(sunlit, shaded, flat); out.open = mix(open, shaded, flat);
  return g.sure;
}
}  // namespace detail

inline void look(const Spot& s, Look& out) {
  using namespace detail;
  const F sure = detail::look_on(s, out, false); if (!any(sure < 1)) return;
  Look b; detail::look_on(s, b, true); const F t = clamp(sure * 3 - 1 + clamp((out.height - b.height) * 20, -1, 1), 0, 1);
  F *to = &out.red, *from = &b.red; for (size_t n = 0; n < sizeof(Look) / sizeof(F); n++) to[n] = mix(from[n], to[n], t);
}
// Sand that the wind laid, m deep: grains of nearly one size, a quarter to half a millimetre, from the rocks of a whole country, so a dune has its own pale colour and not that of the rock below.
CW_IN void sanded(Spot& s, F depth, F grass) {  // grass: 0-1, share of it that plants hide
  const F w = detail::covered(depth, 0.8f);  // a mean over a wide cell: thin sand lies in patches
  const F high = detail::step(depth, 1, 12);  // fine pale sand climbs the dunes, coarser sand with more dark grains stays between them
  s.loose = detail::mix(s.loose, depth + 3, w); s.grain = detail::mix(s.grain, -1.2f - 0.9f * high, w); s.sorting = detail::mix(s.sorting, detail::f(0.9f), w);
  s.roundness = detail::mix(s.roundness, detail::f(0.75f), w); s.soil *= 1 - w;
  const F stands = 1 - w * (1 - grass); s.cover *= stands; s.trees *= stands; s.shrubs *= 1 - w; s.lichen *= 1 - w;
  s.worn = w * (0.7f + 0.3f * high);
  s.surface_age = detail::mix(s.surface_age, detail::f(9), w);  // grains go round in a dune for centuries and get a thin coat of iron, on its flat parts as on its steep ones
}
// What a sheet of a region does not say, from what it says: how old the surface is, and how the plants stand in the season that the game shows.
// swing: half the difference between the warmest and the coldest month, K. The game shows late winter: where it is cold then, grass is straw and broad leaves are off.
CW_IN void in_season(Spot& s, F swing) {
  using namespace detail; const F level = clamp(s.nx * s.ux + s.ny * s.uy + s.nz * s.uz, 0.05f, 1), steep = root(1 / (level * level) - 1), mild = step(s.warmth - swing, 277, 289);
  s.loose *= covered(s.loose, 0.5f);  // a mean over a wide cell too: where the cover is thin it has holes
  s.surface_age = 14 - 6 * step(steep, 0.4f, 1.1f) - (3 + 6 * exp(s.soil * -25)) * step(steep, 0.12f, 0.02f) * step(s.loose, 0.5f, 4);  // log2 years: walls lose their skin soon, rivers bring new ground to the plains, and where no soil has grown yet it is a few years old
  s.plant = s.plant > 0 ? I{} + 5 : s.plant;  // a sheet knows the shares of trees and shrubs and the climate: between the trees stands grass
  s.swing = swing; s.bare_trees = 1 - mild; s.plant_health = hi(s.plant_health * (0.15f + 0.85f * mild), 0.5f * step(s.wetness, 0.6f, 0.9f) * step(s.warmth - swing, 270, 276));  // over ground water it wakes first
}
}  // namespace cw::material
