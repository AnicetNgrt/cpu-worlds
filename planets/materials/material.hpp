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
  F surface_age, loose, grain, sorting, roundness, soil, dust, wetness, snow, snow_density, snow_age, ice, warmth, rain;
  F cover, plant_health, lichen, heat, sulphur, melt;
  F wind_e, wind_n;           // strongest usual wind, m/s
  F bed_e, bed_n, bed_thickness, bed_height, crack_direction, crack_spacing;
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
inline constexpr int FIRST_ICE = 18, LAST_ICE = 19;  // water_ice, salty_ice in rocks.def

CW_IN C stuff(Stuff s) { const float* c = STUFF_COLOUR[s]; return {f(k_of(c[0])), f(k_of(c[1])), f(k_of(c[2]))}; }
CW_IN C pigment(const float* p, F percent) { return {percent * p[0], percent * p[1], percent * p[2]}; }
CW_IN C seen(Stuff s) { return {f(STUFF_COLOUR[s][0]), f(STUFF_COLOUR[s][1]), f(STUFF_COLOUR[s][2])}; }
CW_IN C rock(int state, I id) { return {pick(ROCKS.k[state * 3], id), pick(ROCKS.k[state * 3 + 1], id), pick(ROCKS.k[state * 3 + 2], id)}; }

// Clear ice swallows this share of light per metre (Warren and Brandt 2008), at the middle of red, green and blue.
inline constexpr float ICE_ABSORBS[3] = {0.134f, 0.052f, 0.006f};
// Snow and bubbly ice: grains of `size` metres (diameter), dirt as kg of dust per kg. R = exp(-3.6 sqrt(absorption * size)) (Kokhanovsky and Zege 2004), so k = 6.5 * absorption * size.
CW_IN C snow_k(F size, F dirt) {
  const float dust[3] = {25, 45, 90};  // m2 swallowed per kg of dust
  auto one = [&](int c) { return 6.5f * size * (ICE_ABSORBS[c] + dirt * (917 * dust[c])); };
  return {one(0), one(1), one(2)};
}
// Shares of the ground hidden by the stones of one class when `filled` of its cells hold one. Measured by check.cpp.
CW_IN F packing(F roundness) { return mix(f(0.219f), f(0.344f), roundness); }
inline constexpr int SMALLEST = -10, LARGEST = 1, CLASSES = LARGEST - SMALLEST + 1;       // classes of stones: 1 mm to 2 m
inline constexpr float LEDGE_DROP = 0.45f;  // greatest step between two plates of broken rock, for its width
inline constexpr int SMALL_FACES = -4;  // the largest faces of loose ground, 2^k m
inline constexpr float CLODS[CLASSES] = {0.26f, 0.37f, 0.42f, 0.37f, 0.26f, 0.14f, 0.06f, 0.02f, 0, 0, 0, 0};  // usual share of each size in crumbly soil
inline constexpr float LEDGE_SLOPE = 0.067f, FACET_SLOPE = 0.35f, RIPPLE_SLOPE = 0.037f, LAVA_OPEN = 0.168f;  // mean squared slopes, measured by check.cpp
CW_IN F stone_slope(F roundness) { return mix(f(0.735f), f(1.045f), roundness); }

// Share of a pixel `wide` at `from` metres from the middle of a crack that the crack fills, `half` on each side.
CW_IN F cut_by(F from, F half, F wide) { return clamp((lo(from + 0.5f * wide, half) - hi(from - 0.5f * wide, -half)) / wide, 0, 1); }
}  // namespace detail

namespace detail {
inline F look_on(const Spot& s, Look& out, bool other) {  // on one of two lattices; returns how sure that lattice is
  const F zero = f(0), one = f(1), per_m = 1 / s.pixel, kelvin = s.warmth > 1 ? s.warmth : f(280);
  // Rock: a rind grows with time, faster where it is warm and wet. Dry old rock gets a dark varnish.
  const F damp = clamp(s.rain * (1 / 1000.f), 0, 1), warm = step(kelvin, 255, 300);
  const F rind = step(s.surface_age + 3 * damp * warm, 7, 15), varnish = step(s.surface_age, 11, 17) * step(s.rain, 400, 60) * step(kelvin, 265, 285) * 0.7f;
  const I icy = (s.rock >= FIRST_ICE) & (s.rock <= LAST_ICE);
  C rock_k = mix(rock(0, s.rock), rock(1, s.rock), rind);
  // Loose material: stones look like their rock, sand and finer brighten as grains shrink (k grows with size^0.6, USGS size series).
  const F spread = 0.35f + 3.2f * (1 - s.sorting);  // of log2 size
  const F middle = s.grain, stony = 1 / (1 + exp2((1 - middle) * 2.4f / spread));  // area share of grains over 2 mm
  const F size_k = exp2((clamp(middle, -4, 1) + 2) * 0.6f);
  // Iron from weathering coats grains: red hematite where it is warm, yellow goethite where it is cool. Up to 5% in old warm wet ground.
  const F iron = rind * (0.35f + 0.65f * damp) * step(kelvin, 250, 298) * 5, red = 0.12f + step(kelvin, 285, 300) * 0.6f;
  C fines_k = rock(2, s.rock) * size_k + pigment(GOETHITE, iron * (1 - red)) + pigment(HEMATITE, iron * red) + stuff(humus) * (0.30f * covered(s.soil, 0.35f));
  // Without air the sun's wind darkens old dust (nanometre iron).
  const F airless = s.rain + s.wetness > 0 ? zero : one, tanned = airless * step(s.surface_age, 15, 28);
  fines_k = fines_k + C{f(0.9f), f(1.0f), f(1.15f)} * (tanned * 1.6f);
  rock_k = rock_k + pigment(GOETHITE, iron * 0.35f * (1 - red)) + pigment(HEMATITE, iron * 0.35f * red);
  // Water in the pores: light is thrown forward and swallowed more (Twomey 1986).
  const F wet = s.wetness * s.wetness * (3 - 2 * s.wetness), film = step(s.wetness, 0.85f, 1);
  auto wetter = [&](C k, float more) { return k * (1 + wet * more); };
  C bare = mix(back(wetter(rock_k, 0.8f)), seen(detail::varnish), varnish);
  // Round stones have travelled, so they come from several rocks: quartzite, basalt, sandstone.
  const F foreign = s.roundness * 0.5f; const I others[3] = {I{} + 10, I{} + 2, I{} + 6}; C guest[3] = {bare, bare, bare}, pebble = bare;
  if (any((foreign > 0) & (s.loose > 0))) { for (int i = 0; i < 3; i++) guest[i] = back(wetter(rock(1, others[i]), 0.8f)); pebble = mix(bare, (guest[0] + guest[1] + guest[2]) * f(1 / 3.f), foreign); }
  const C fines = back(wetter(fines_k, 2.2f)), loose = mix(fines, pebble, stony);
  const F grain_m = exp2(middle) * 0.001f, loose_share = 1 - exp(s.loose / (-0.02f - grain_m)), ground_share = hi(loose_share, covered(s.soil, 0.03f));

  const F snowed = 1 - exp(-s.snow / (0.015f + 0.4f * grain_m * stony * loose_share));  // share of the ground under snow
  // ---- Small shapes. Each class of things fades from single things to its average as pixels grow, so the average never changes.
  F s1 = zero, s2 = zero, hidden = zero, height = zero, sunlit = one, open = one, rank = f(0.5f), stones_left = one;  // slopes; slope variance too small to see; place in the order from low to high, 0-1; ground without drawn stones
  Frame g{}; g.sure = one; const bool near = any((s.pixel < 1.7f) & (s.cover * (1 - s.plants_drawn) < 0.995f));
  const F ice_share = hi(step(s.ice, 0.005f, 0.05f), icy ? 1 - ground_share : zero); const bool bare_near = near && any((snowed < 0.995f) & (ice_share < 0.995f));
  if (near) g = make_frame(s.x, s.y, s.z, s.fx, s.fy, s.fz, V{s.nx, s.ny, s.nz}, V{s.ux, s.uy, s.uz}, other);
  // Broken rock: ledges and faces at every size, following the main cracks where the rock has any. Weathering and ice wear them down.
  F d1 = one, d2 = zero, w1 = one, w2 = zero; const F square = s.crack_spacing != 0 ? f(0.8f) : zero;
  if (near) {  // east, turned by the crack direction toward north, laid flat on the ground
    F el = 1 / root(s.ux * s.ux + s.uy * s.uy + 1e-9f), ex = -s.uy * el, ey = s.ux * el, nx = -s.uz * ey, ny = s.uz * ex, nz = s.ux * ey - s.uy * ex, turn = s.crack_direction * (1 / 360.f);
    auto wave = [&](F t) { t = t - whole(t + 0.5f); F y = t * (8 - 16 * size(t)); return y * (0.775f + 0.225f * size(y)); };  // sine of whole turns
    F si = wave(turn), co = wave(turn + 0.25f), wx = ex * co + nx * si, wy = ey * co + ny * si, wz = nz * si;
    d1 = wx * g.ax + wy * g.ay + wz * g.az; d2 = wx * g.bx + wy * g.by + wz * g.bz; F dl = 1 / root(d1 * d1 + d2 * d2 + 1e-6f); d1 *= dl; d2 *= dl;
    wx = ex * s.wind_e + nx * s.wind_n; wy = ey * s.wind_e + ny * s.wind_n; wz = nz * s.wind_n;
    w1 = wx * g.ax + wy * g.ay + wz * g.az; w2 = wx * g.bx + wy * g.by + wz * g.bz; dl = 1 / root(w1 * w1 + w2 * w2 + 1e-6f); w1 *= dl; w2 *= dl;
  }
  // The broken surface, from small faces to large. broken[n]: all sizes below 2^(n + FINEST) m.
  constexpr int FINEST = -10, FACES = 10; Rough broken[FACES + 1]; broken[0] = {zero, zero, zero, zero, zero}; F faint = zero, faint_small = zero, spots = f(1e-12f), small_spots = spots, bumps_size = f(1e-9f), grit = zero, fine_grit = zero;
  const F solid = 1 - ground_share, worn = mix(one, f(0.7f), rind) * (s.cause == 9 ? f(0.35f) : one);
  for (int n = 0; n < FACES; n++) {
    const int k = n + FINEST; const float c = cell_size(k), steep = std::exp2(-0.2f * float(k + 5)) * 0.28f; const F v = step(c * per_m, 1.5f, 3.5f); Rough& r = broken[n + 1]; r = broken[n];
    if (near && any(v > 0)) { Rough h = facets(g, k, r); F a = v * steep, ac = a * c; r.s1 += h.s1 * a; r.s2 += h.s2 * a; r.height += h.height * ac; r.p1 += h.p1 * (v * c * 0.45f); r.p2 += h.p2 * (v * c * 0.45f); grit += h.height * v; }
    faint += steep * steep * FACET_SLOPE * (1 - v * v); if (k <= SMALL_FACES) { faint_small = faint; fine_grit = grit; } spots += v * v * (c * c * 0.0101f); if (k <= -3) small_spots = spots;
    if (k >= -5) bumps_size += v * v * (steep * steep * c * c * 0.05f);
  }
  const Rough& all_faces = broken[FACES]; const Rough& small_faces = broken[SMALL_FACES - FINEST + 1];
  // Stains and lichen grow in patches. Two numbers that follow the same breaks as the surface but are free of its height, mean 0, usual size 1.
  const F patch = clamp(broken[-2 - FINEST].p1 / root(small_spots), -2, 2), rust = clamp(all_faces.p2 / root(spots), -2, 2);
  F rock_tone = (1 + 0.16f * grit) * (1 + 0.07f * rust), stain = 0.35f * grit + 0.25f * rust; bumps_size *= worn * worn; F bumps = (all_faces.height - broken[-5 - FINEST].height) * worn;
  s1 = all_faces.s1 * worn; s2 = all_faces.s2 * worn; height = all_faces.height * worn; hidden = faint * worn * worn;
  for (int k = 0; k >= -3; k -= 3) {
    const float c = cell_size(k); const F v = visible(c * per_m) * step(solid, 0, 0.1f);
    if (bare_near && any(v > 0)) {
      Ledges h = ledges(g, k, square, d1, d2, worn * LEDGE_DROP, broken[k - 2 - FINEST]); s1 += h.slope1 * v; s2 += h.slope2 * v; height += h.height * v * c; bumps += h.height * v * c * 0.3f; bumps_size += v * (c * c * 0.0009f);
      rock_tone *= 1 + h.tone * v * 0.09f; stain += h.stain * v * 0.35f;
    }
    hidden += worn * (LEDGE_SLOPE * (1 - v * v));
  }
  bumps_size = root(bumps_size);
  rank = 1 / (1 + exp(bumps / bumps_size * -1.7f)); open = clamp(0.94f + 0.06f * bumps / bumps_size, 0.6f, 1);
  // Low places fill with loose material first.
  const F sharp = clamp(0.02f / s.pixel, 0, 6), loose_here = mix(ground_share, clamp((ground_share - rank) * (1 + sharp) + ground_share + (0.5f - ground_share) * clamp(sharp, 0, 1), 0, 1), clamp(sharp, 0, 1) * step(ground_share, 0, 0.05f) * step(ground_share, 1, 0.95f));
  // Loose ground is lower and finer: crumbs of soil, dust shaken by impacts. Clean sand is smooth but for its ripples.
  const F uneven = mix(f(0.06f), f(0.7f), hi(covered(s.soil, 0.1f), step(s.sorting, 0.85f, 0.5f))) * step(s.wetness, 1.1f, 0.5f) + airless * 0.35f;
  if (near) { s1 = mix(s1, small_faces.s1 * uneven, loose_here); s2 = mix(s2, small_faces.s2 * uneven, loose_here); height = mix(height, small_faces.height * uneven, loose_here); }
  hidden = mix(hidden, faint_small * uneven * uneven, ground_share);
  // Wind ripples, in clean dry sand: 300 grains apart, further where the wind is strong.
  const F blown = step(size(middle + 1.6f), 1.9f, 1.1f) * step(s.sorting, 0.55f, 0.8f) * step(s.wetness, 0.35f, 0.15f) * covered(s.loose, 0.05f) * step(s.cover, 0.4f, 0.1f) * step(s.soil, 0.03f, 0.005f) * step(s.wind_e * s.wind_e + s.wind_n * s.wind_n, 16, 49) * (1 - airless) * step(s.nx * s.ux + s.ny * s.uy + s.nz * s.uz, 0.75f, 0.87f);
  if (any(blown > 0)) {
    const F wave = 0.3f * exp2(middle) * (0.6f + 0.05f * root(s.wind_e * s.wind_e + s.wind_n * s.wind_n)), v = visible(wave * per_m) * blown;
    if (bare_near && any(v > 0)) { Ripples r = ripples(g, -1, w1, w2, wave * 2); s1 += r.slope * w1 * v * loose_here; s2 += r.slope * w2 * v * loose_here; height += r.height * wave * v * loose_here; bumps += r.height * wave * v * 8; }
    hidden += blown * ground_share * (RIPPLE_SLOPE * (1 - v * v));
  }
  // Stones, by size. Soil sticks together in crumbs and clods, which are drawn the same way but have the colour of the soil.
  const F crumbs = hi(covered(s.soil, 0.08f) * step(s.wetness, 1, 0.4f), airless * 0.12f) * (1 - stony);
  F full[CLASSES], share[CLASSES], earth[CLASSES], all = one; C drawn = {zero, zero, zero}, between = loose;
  const F coarse_skin = 0.9f - 0.8f * s.roundness, stone_rough = stone_slope(s.roundness) + 0.25f * coarse_skin * coarse_skin, narrow = 1 / spread, pack = packing(s.roundness) * (near ? g.lean : one), most = 1 - exp(-pack);
  for (int i = 0; i < CLASSES; i++) {  // a bell curve of sizes, with a longer tail of small stones that fill the gaps
    F x = (float(i + SMALLEST) + 9.65f - middle) * narrow, t = hi(1 - x * x * (x < 0 ? f(1 / 24.f) : f(1 / 12.f)), zero), t3 = t * t * t;
    full[i] = lo(t3 * t3 * (0.4f * narrow), f(0.5f)); if (i > 0) all *= 1 - full[i];
  }
  const F keep = lo(one, 0.95f * stony / hi(1 - all, f(1e-4f)));  // never more stones than there are
  for (int i = 0; i < CLASSES; i++) {
    F want = full[i] * (i > 0 ? keep : 1 - stony), clod = crumbs * CLODS[i]; share[i] = lo(want + clod, most); stones_left *= 1 - share[i];
    if (!near) continue;
    earth[i] = i > 0 ? clod / (clod + want + 1e-6f) : one; F w = share[i]; full[i] = lo(w * (1 + w * (0.5f + w * (0.333f + w * 0.4f))) / pack, one); drawn = mix(drawn, mix(pebble, fines, earth[i]), w);
  }
  if (near) { F rest = 1 / stones_left; between = {hi((loose.r - drawn.r) * rest, fines.r * 0.2f), hi((loose.g - drawn.g) * rest, fines.g * 0.2f), hi((loose.b - drawn.b) * rest, fines.b * 0.2f)}; }
  // From large to small: a large stone hides the small ones under it, so most pixels are done after a few sizes.
  C on_loose = loose;
  if (bare_near) {
    Shadow shadows[CLASSES]; I own_class = I{} - 99; bool shown[CLASSES] = {}; F lx = zero, ly = zero; const bool sun = any((s.sx != 0) | (s.sy != 0) | (s.sz != 0));
    if (sun) { F up = 1 / hi(s.sx * s.nx + s.sy * s.ny + s.sz * s.nz, f(0.08f)); lx = (s.sx * g.ax + s.sy * g.ay + s.sz * g.az) * up; ly = (s.sx * g.bx + s.sy * g.by + s.sz * g.bz) * up; }
    F seams = zero, left = one, bare_left = one, crowd = zero, crowd_left = one, t1 = zero, t2 = zero, th = zero; on_loose = {zero, zero, zero};  // share not yet covered; share without a stone that can be seen; usual height of the stones around
    auto add = [&](C c, F w) { on_loose = {on_loose.r + c.r * w, on_loose.g + c.g * w, on_loose.b + c.b * w}; };
    const bool some = any(loose_here > 0);
    for (int i = CLASSES - 1; i >= 0; i--) {
      const int k = i + SMALLEST; const float c = cell_size(k); const F v = step(c * 0.7f * per_m, 1.5f, 4), part = share[i] * (1 - v); const C colour = mix(pebble, fines, earth[i]); F covers = part;
      shown[i] = some && any((v > 0) & (share[i] > 0.004f) & (left > 0.02f) & (loose_here > 0));
      add(colour, left * part);
      if (shown[i]) {
        Stones t = stones(g, k, full[i], s.roundness, s.pixel, lx, ly, broken[std::max(0, std::min(k - 2 - FINEST, FACES))], shadows[i]);
        const Rough& skin = broken[std::max(0, std::min(k - 1 - FINEST, FACES))];
        // Which rock it is: its own, or one of three others. Then lighter or darker, warmer or cooler, with a mean of 1.
        F m = t.mask * v, tone = (1 + t.tone * mix(f(0.42f), f(0.12f), earth[i])) * (1 + 0.10f * grit), hue = t.hue * mix(f(0.10f), f(0.02f), earth[i]), lot = t.lot * 3 / hi(foreign, f(1e-3f));
        C one_stone = bare; one_stone = mix(one_stone, guest[0], lot < 1 ? one : zero); one_stone = mix(one_stone, guest[1], (lot >= 1) & (lot < 2) ? one : zero); one_stone = mix(one_stone, guest[2], (lot >= 2) & (lot < 3) ? one : zero);
        one_stone = mix(one_stone, fines, earth[i]);
        add({one_stone.r * tone * (1 + hue), one_stone.g * tone, one_stone.b * tone * (1 - hue)}, left * m); covers += m;
        F w = bare_left * m * loose_here; t1 += (t.slope1 + skin.s1 * coarse_skin) * w; t2 += (t.slope2 + skin.s2 * coarse_skin) * w; th += t.height * w; seams += t.seam * w;
        own_class = (m * bare_left > 0.5f) & (own_class < -90) ? I{} + k : own_class; bare_left *= 1 - m;
      } else { add(colour, left * share[i] * v); covers += share[i] * v; }
      left *= 1 - covers; crowd += crowd_left * share[i] * v * (0.24f * c); crowd_left *= 1 - share[i] * v;
      hidden = mix(hidden, stone_rough, share[i] * ground_share * (1 - v * v));
    }
    { const F mixed = mix(f(0.30f), f(0.10f), s.sorting) * fine_grit; add({between.r * (1 + 1.2f * mixed), between.g * (1 + mixed), between.b * (1 + 0.7f * mixed)}, left); }  // grains of many rocks and sizes
    F keep_ground = mix(one, bare_left, loose_here); s1 = s1 * keep_ground + t1; s2 = s2 * keep_ground + t2; height = height * keep_ground + th;
    F seen_stones = 1 - crowd_left; crowd = hi(crowd, f(1e-5f));
    F reach = lo(height / crowd, f(2)); open = mix(open, clamp(0.5f + 0.4f * reach, 0, 1), loose_here * seen_stones) * (1 - 0.5f * seams); sunlit = 1 - 0.6f * seams;
    rank = mix(rank, bare_left < 0.5f ? crowd_left + seen_stones * clamp(reach * 0.6f, 0, 1) : rank * crowd_left, loose_here);
    if (sun) for (int i = 0; i < CLASSES; i++) if (shown[i]) sunlit *= mix(one, past_stones(shadows[i], i + SMALLEST, hi(height, zero), own_class == i + SMALLEST), visible(cell_size(i + SMALLEST) * per_m) * loose_here);
  } else hidden = mix(hidden, stone_rough, (1 - stones_left) * ground_share);
  { const F shade = 1 / (1 + 0.46f * hidden); sunlit *= shade; open *= 1 - 0.75f * (1 - shade); }  // shapes too small to see still shade each other
  // Solid rock: crystals, layers, blocks between cracks.
  C on_rock = bare;
  if (bare_near && any(ground_share < 0.98f)) {
    const float SPECK[32] = {0, 4, 0, 3, 2, 0, .5f, 0, 0, 8, .7f, 1, 3, 2, 0, 0, 4, 6};   // crystals, mm
    const float DARK[32] = {0, .16f, 0, .24f, .3f, 0, .1f, 0, 0, .3f, .1f, .3f, .4f, .2f, 0, 0, .08f, .35f};  // share of dark ones
    F speck = pick(SPECK, s.rock) * 0.001f, dark = pick(DARK, s.rock);
    for (int k = -11; k <= -7; k++) {
      F c = f(1 / float(1 << -k)), here = clamp(1 - size(log2(hi(speck, f(1e-5f))) - float(k)), 0, 1) * visible(c * per_m) * (1 - 0.6f * rind) * (1 - ground_share);
      if (!any(here > 0.01f)) continue;
      Plates t = plates(g, k, zero, one, zero, 77, broken[0]); F tone = (t.a < dark ? f(0.35f) : (1 - 0.35f * dark) / hi(1 - dark, f(0.1f)));
      on_rock = on_rock * mix(one, tone, here);
    }
    // Layers: every bed has its own tone. Seen where the ground cuts them.
    const I layered = (s.rock >= 4) & (s.rock <= 8);
    if (any(layered & (s.bed_height != 0))) {
      const F bed = exp2(nearest(s.bed_thickness)), at = (s.bed_height + all_faces.p1 * 0.5f) / bed, index = whole(at), part = at - index;
      auto tone_of = [&](F n, uint32_t salt, int which) { return byte(shuffle(key_of(__builtin_convertvector(n, I), s.rock, salt)), which) - 0.5f; };
      const F tone = tone_of(index, 5, 0), fine = tone_of(whole(at * 7), 9, 1), here = layered & (s.bed_height != 0) ? visible(bed * per_m) : zero;
      on_rock = on_rock * (1 + here * (0.6f * tone + 0.3f * fine * visible(bed * 0.14f * per_m)));
      // Hard layers stand out, soft ones are worn back.
      const F up1 = s.ux * g.ax + s.uy * g.ay + s.uz * g.az, up2 = s.ux * g.bx + s.uy * g.by + s.uz * g.bz;  // long on cliffs, 0 on flat ground
      const F above = tone_of(index + 1, 5, 0) - tone, below = tone - tone_of(index - 1, 5, 0), edge = 2.2f * here * (above * step(part, 0.75f, 1) + below * step(part, 0.25f, 0)); s1 += up1 * edge; s2 += up2 * edge;
      open *= 1 + clamp(edge, -0.6f, 0) * 0.6f;
    }
    const F gap = exp2(s.crack_spacing); const I cracked = (s.crack_spacing != 0) & (gap > s.pixel * 2) & (ground_share < 0.98f);
    for (int k = -6; k <= 4; k++) {
      I mine = cracked & (whole(s.crack_spacing + 0.5f) == float(k)); if (!any(mine)) continue;
      F here = mine ? (1 - loose_here) * visible(gap * per_m) : zero; Plates t = plates(g, k, square, d1, d2, 47, broken[std::max(0, std::min(k - 2 - FINEST, FACES))]);
      F width = gap * (0.002f + 0.009f * t.other * t.other * t.other), cut = cut_by(t.edge * cell_size(k), width, s.pixel) * here;
      open *= 1 - 0.8f * cut; sunlit *= 1 - 0.9f * cut; s1 += (t.b - 0.5f) * 0.2f * here; s2 += (t.c - 0.5f) * 0.2f * here; rock_tone *= 1 + 0.2f * (t.a - 0.5f) * here;
    }
  }
  on_rock = {on_rock.r * rock_tone * (1 + 0.08f * stain), on_rock.g * rock_tone, on_rock.b * rock_tone * (1 - 0.2f * stain)};
  C lichens = mix(mix(seen(lichen_dark), seen(lichen_grey), step(s.rain, 1500, 300)), seen(moss), step(s.rain, 800, 1800));
  { const F low = 1 / (1 + exp(patch * -1.7f)), grown = clamp((s.lichen - low) * 14 + 0.5f, 0, 1); on_rock = mix(on_rock, lichens, mix(s.lichen, grown, clamp(0.02f * per_m, 0, 1) * step(s.lichen, 0, 0.12f) * step(s.lichen, 1, 0.88f))); }
  C c = mix(on_rock, on_loose, loose_here);
  // Dried mud splits into plates.
  const F mud = step(middle, -3.5f, -5) * step(s.wetness, 0.5f, 0.2f) * step(s.loose, 0.02f, 0.1f) * step(s.soil, 0.1f, 0) * step(s.cover, 0.3f, 0) * (s.cause == 5 ? one : zero);
  if (any(mud > 0.001f)) {
    F c_tone = one;
    const F wide = clamp(s.loose * 0.4f, 0.04f, 0.4f), unseen = mud * (1 - visible(wide * per_m)); sunlit *= 1 - 0.13f * unseen; open *= 1 - 0.12f * unseen;
    const F plate = whole(log2(wide) + 0.5f);
    if (bare_near) for (int k = -5; k <= -1; k++) {
      F here = plate == float(k) ? mud * visible(wide * per_m) : zero; if (!any(here > 0.01f)) continue;
      Plates t = plates(g, k, zero, one, zero, 53, broken[k - 2 - FINEST]), small = plates(g, k - 2, zero, one, zero, 59, broken[k - 4 - FINEST]); const float c = cell_size(k);
      F cut = cut_by(t.edge * c, c * (0.010f + 0.05f * t.other), s.pixel), fine_cut = cut_by(small.edge * c * 0.25f, c * 0.012f * step(small.other, 0.6f, 1), s.pixel);
      cut = hi(cut, fine_cut * 0.7f) * here; F curl = step(t.edge, 0.13f, 0.03f) * 0.35f * here * (1 - cut);  // edges dry first and curl up
      s1 += curl * t.to1 + (t.b - 0.5f) * 0.1f * here; s2 += curl * t.to2 + (t.c - 0.5f) * 0.1f * here;
      open *= 1 - 0.85f * cut; sunlit *= 1 - 0.95f * cut; c_tone = c_tone * (1 + 0.12f * (t.a - 0.5f) * here);
    }
    c = c * c_tone;
  }

  // ---- What lies on top. Low places fill first: a layer that hides `share` of the ground hides the lowest `share` of it.
  const F crisp = clamp(0.01f / s.pixel, 0, 1);
  auto lies = [&](F part) { return mix(part, clamp((part - rank) * 8 + 0.5f, 0, 1), crisp * step(part, 0, 0.08f) * step(part, 1, 0.92f)); };
  F top = zero, flat = zero, rough = f(0.85f), mirror = f(0.04f), base = mix(f(0.06f), f(0.03f), ground_share);
  auto cover_with = [&](C colour, F part, float slope, F roughness, float reflect) {
    c = mix(c, colour, part); flat = mix(flat, one, part); base = mix(base, f(slope), part); rough = mix(rough, roughness, part); mirror = mix(mirror, f(reflect), part);
  };
  C through = {zero, zero, zero}; F reach = zero, glass = zero;
  if (any(s.melt > 0)) {  // glass on young lava
    glass = s.melt * (1 - rind); c = mix(c, seen(lava_glass), glass); rough = mix(rough, f(0.45f), glass);
  }
  if (any(film > 0)) {  // a film of water: a flat mirror. Porous ground shows it only when full
    const F puddle = lies(film * 0.5f); rough = mix(rough, f(0.2f), puddle); mirror = mix(mirror, f(0.022f), film); flat = mix(flat, one, puddle);
  }
  if (any(s.sulphur > 0)) c = mix(c, mix(seen(sulphur_crust), seen(salt_crust), (icy | ((s.cause != 2) & (s.heat <= 0) & (kelvin < 320))) ? one : zero), lies(s.sulphur));
  if (any(s.dust > 0)) {  // dust, ash or frost: what it is follows from what made the place
    C powder_k = mix(stuff(detail::dust), stuff(ash), s.cause == 2 ? one : zero); powder_k = mix(powder_k, stuff(moon_dust), s.cause == 3 ? airless : zero);
    C powder = mix(back(wetter(powder_k, 2.2f)), back(snow_k(f(0.0001f), f(2e-6f))), s.cause == 20 ? one : zero);
    cover_with(powder, lies(covered(s.dust, 0.0008f)), 0.03f, f(0.95f), 0.04f);
  }
  if (any(s.cover > 0)) {  // plants too small or too far to be drawn as shapes. A closed canopy is darker than its leaves: light is lost between them
    const I needles = (s.plant == 2), woods = needles | (s.plant == 3) | (s.plant == 4) | (s.plant == 8) | (s.plant == 13), mossy = (s.plant == 1) | (s.plant == 15);
    C green = mix(mix(seen(grass), seen(moss), mossy ? one : zero), seen(leaf), woods ? one : zero); green = mix(green, seen(needle), needles ? one : zero);
    c = mix(c, back(wetter(stuff(litter), 2.2f)), lies(s.cover * s.plants_drawn * (woods ? f(0.85f) : f(0.5f))));
    const F leaves = s.cover * (1 - s.plants_drawn); cover_with(mix(seen(dry_grass), green, s.plant_health) * (woods ? f(0.42f) : f(0.8f)), leaves, 0.35f, f(0.6f), 0.04f);
    through = green * (leaves * s.plant_health * 0.9f); reach = leaves * 0.0002f;
  }
  // Glacier ice: bubbles close together near the surface, further apart in old deep ice, which is blue.
  if (any(ice_share > 0)) {
    const F gap = mix(f(0.006f), f(0.09f), step(s.surface_age, 2, 12) * step(s.ice, 1, 60)); const C ice_c = back(snow_k(gap, f(3e-7f)));
    cover_with(ice_c * (1 + 0.05f * grit), ice_share, 0.05f, mix(f(0.45f), f(0.12f), film), 0.018f); top = mix(top, f(0.35f), ice_share); through = mix(through, ice_c, ice_share); reach = mix(reach, gap * 4, ice_share);
  }
  // Snow: grains grow with age, much faster near melting (Warren and Wiscombe 1980; Flanner and Zender 2006), and gather dust.
  if (any(s.snow > 0)) {
    const F melting = step(kelvin, 262, 274), size = 0.00018f + (0.0004f + 0.0012f * melting) * covered(s.snow_age, 25) + (s.snow_density > 350 ? f(0.0005f) : zero);
    const F share_here = lies(snowed); const C snow_c = back(snow_k(size, 1e-6f + 4e-7f * s.snow_age));
    cover_with(snow_c, share_here, 0.02f, f(0.7f), 0.018f); top = mix(top, f(0.22f), share_here); through = mix(through, snow_c, share_here); reach = mix(reach, size * 12, share_here);
  }
  // Glow. Lava grows a dark crust within seconds; it breaks into plates and the hot inside shows between them.
  F glow = zero, glow_green = zero;
  if (any(s.heat > 700)) {  // below 750 K nothing can be seen
    auto shine = [&](F kelvins, F w) {
      const F kilo = clamp(kelvins, 700, 1900) * 0.001f, red_light = step(kelvins, 700, 760) * (1 - glass * 0.05f) * exp(HOT[0] + HOT[1] * 0.001f / kilo + HOT[2] * 1000 * kilo) * w;
      glow += red_light; glow_green += red_light * hi(HOT[3] + kilo * (HOT[4] + kilo * HOT[5]), zero);
    };
    F open_share = f(LAVA_OPEN); const F v = visible(0.5f * per_m);
    if (near && any(v > 0)) { Plates t = plates(g, -1, zero, one, zero, 61, broken[-3 - FINEST]); F seen = 1 - step(t.edge, 0, 0.09f); open_share = mix(open_share, seen, v); c = c * (1 + 0.3f * (t.a - 0.5f) * v); }
    shine(s.heat * 0.78f, 1 - open_share); shine(lo(s.heat * 1.1f, hi(s.heat, f(1480))), open_share);
  }

  const F left = 1 - flat; s1 = s1 * left + small_faces.s1 * top; s2 = s2 * left + small_faces.s2 * top;  // snow and ice have a low broken surface of their own
  out.red = lo(c.r, one); out.green = lo(c.g, one); out.blue = lo(c.b, one);
  out.slope_variance = base + hidden * left + faint_small * top * top; out.roughness = lo(root(rough * rough + 2 * out.slope_variance), one); out.mirror = mirror;
  out.through_red = through.r; out.through_green = through.g; out.through_blue = through.b; out.spread = reach;
  out.glow_red = glow; out.glow_green = glow_green; out.glow_blue = zero;
  F nx = s.nx - s1 * g.ax - s2 * g.bx, ny = s.ny - s1 * g.ay - s2 * g.by, nz = s.nz - s1 * g.az - s2 * g.bz, nl = 1 / root(nx * nx + ny * ny + nz * nz);
  out.nx = nx * nl; out.ny = ny * nl; out.nz = nz * nl; out.height = height * left;
  out.sunlit = mix(sunlit, one, flat); out.open = mix(open, one, flat);
  return g.sure;
}
}  // namespace detail

inline void look(const Spot& s, Look& out) {
  using namespace detail;
  const F sure = detail::look_on(s, out, false); if (!any(sure < 1)) return;
  Look b; detail::look_on(s, b, true); const F t = clamp(sure * 3 - 1 + clamp((out.height - b.height) * 20, -1, 1), 0, 1);
  F *to = &out.red, *from = &b.red; for (size_t n = 0; n < sizeof(Look) / sizeof(F); n++) to[n] = mix(from[n], to[n], t);
}
}  // namespace cw::material
