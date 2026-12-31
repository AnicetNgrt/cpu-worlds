// Which plants live at a spot, from warmth, water, light, soil, fire and each other. The same rule for the whole planet and for refinement.
// Formulas, sources and the test on Earth: rules/pelagos.md, "Plants".
#pragma once
#include <algorithm>
#include <cmath>
#include "../state/world.hpp"
namespace cw::life {
struct Kind { const char* name; float tallest, coldest, chill, warm_sum, warmest, dry, moist, logged, rank, grown, lives, burns; };
inline constexpr Kind KIND_LIST[] = {
#define KIND(name, ...) {#name, __VA_ARGS__},
#include "../plants/kinds.def"
#undef KIND
};
enum { needle, birch, broad, evergreen, dry_tree, hard_shrub, cool_grass, hot_grass, cold_shrub, moss, desert_bush, KINDS };
static_assert(sizeof KIND_LIST / sizeof KIND_LIST[0] == KINDS);
enum Community { BARE, TUNDRA, NEEDLE_FOREST, BROADLEAF_FOREST, BIRCH_WOOD, GRASSLAND, STEPPE, SAVANNA, RAINFOREST, DRY_SHRUB, DESERT_PLANTS, MARSH, ALPINE_MEADOW, MANGROVE, DUNE_GRASS, MOSS_HEATH };  // plants.def

struct Sun { float tilt = 0.4189f, year_days = 380, pressure = 1.2e5f, thrift = 1; };  // radians, Earth days, Pa, water that leaves lose against Earth's
// Air rich in carbon dioxide lets leaves keep their pores nearer to shut: a fifth less water at 567 ppm than at 366 (Ainsworth and Rogers 2007), and three quarters of that for ground and leaves together.
inline float thrift(double carbon) { return carbon > 0 ? float(std::pow(carbon / 350, -0.43)) : 1; }
struct Place { float warmth, swing, rain, sunlight, latitude, depth, slope, wetness, salt, rain_swing, supply = 1e9f; };  // K, K, mm/year, W/m2 yearly mean, radians, m of loose ground, m/m, 0-1 from ground water, 0-1 washed by the sea, -1 all rain in the cold half of the year to 1 all in the warm half, mm/year that rivers and hollows bring here
struct Climate { float used, warm_sum, coldest, warmest, growth[KINDS], dry_season, spare, wet; };  // wet: 0-1, as wetness, where water enough comes to keep the ground full. used: water used / wanted. growth: 0-1. dry_season: 0-1, how long and hard. spare: water left for rivers, mm/year

inline float step(float x, float a, float b) { x = std::clamp((x - a) / (b - a), 0.f, 1.f); return x * x * (3 - 2 * x); }

// A year of twelve steps, run twice so that the water in the ground settles.
inline Climate year(const Place& p, const Sun& sun) {
  Climate c{}; const float days = sun.year_days / 12, hold = 25 + 147 * std::min(1.f, p.depth), lat = std::fabs(p.latitude);
  float light[12], mean = 0, water = hold * 0.5f, snow = 0, used = 0, wanted = 0; c.coldest = p.warmth - 273.15f - p.swing; c.warmest = p.warmth - 273.15f + p.swing;
  for (int m = 0; m < 12; m++) {  // sunlight above the air, month 0 is midwinter
    float d = -sun.tilt * std::cos(6.2831853f * m / 12), x = std::clamp(-std::tan(std::min(lat, 1.5f)) * std::tan(d), -1.f, 1.f), h = std::acos(x);
    light[m] = std::max(0.f, h * std::sin(lat) * std::sin(d) + std::cos(lat) * std::cos(d) * std::sin(h)); mean += light[m] / 12;
  }
  float ratio[12], warm[12];
  for (int turn = 0; turn < 2; turn++) {
    used = wanted = c.spare = c.dry_season = 0;
    for (int m = 0; m < 12; m++) {
      float t = p.warmth - 273.15f - p.swing * std::cos(6.2831853f * (m - 0.7f) / 12), s = p.sunlight * light[m] / std::max(mean, 1e-4f); warm[m] = t;  // warmth lags the sun by three weeks
      float full = 1340 * 0.31831f * light[m], clear = std::clamp((s / std::max(full, 1.f) - 0.25f) * 2, 0.f, 1.f);
      float net = std::max(0.f, (0.83f - 0.38f * std::min(1.f, snow / 10)) * s - (0.2f + 0.8f * clear) * (107 - t)), rise = 2.503e6f * std::exp(17.27f * t / (t + 237.3f)) / ((t + 237.3f) * (t + 237.3f)), gamma = 66 * sun.pressure / 1.013e5f;  // Priestley and Taylor 1972
      float want = t > -5 ? sun.thrift * 1.26f * rise / (rise + gamma) * net * 86400 * days / 2.45e6f : 0, fall = p.rain / 12 * (1 - p.rain_swing * std::cos(6.2831853f * (m - 0.7f) / 12)), melt = std::min(snow, std::max(0.f, t) * 3 * days);
      if (t < -1) snow += fall, fall = 0; else snow -= melt, fall += melt;
      fall += std::min(p.supply / 12, p.wetness * std::max(0.f, want - fall));  // roots in a wet valley floor reach ground water
      float use; if (fall >= want) { use = want; water += fall - want; } else { float draw = water * (1 - std::exp(-(want - fall) / hold)); water -= draw; use = fall + draw; }
      if (water > hold) c.spare += water - hold, water = hold;
      ratio[m] = want > 1 ? use / want : 1; used += use; wanted += want; if (t > 8) c.dry_season += step(0.55f - ratio[m], 0, 0.45f) / 12;
    }
  }
  c.used = wanted > 1 ? used / wanted : 1; c.wet = p.wetness * std::min(1.f, (p.rain + p.supply) / std::max(1.f, wanted));
  for (int m = 0; m < 12; m++) c.warm_sum += std::max(0.f, warm[m] - 5) * days;
  for (int k = 0; k < KINDS; k++) {
    const Kind& q = KIND_LIST[k];
    float g = step(c.used, q.dry, q.moist) * step(c.warm_sum, q.warm_sum * 0.75f, q.warm_sum * 1.35f + 30) * step(c.warmest, q.warmest - 1.5f, q.warmest + 1.5f) * step(c.coldest, q.coldest - 2, q.coldest + 2) * (1 - step(c.coldest, q.chill - 2, q.chill + 3));
    g *= 1 - (1 - q.logged) * step(c.wet, 0.6f, 0.95f); if (q.tallest > 5) g *= step(p.depth, 0.03f, 0.4f); g *= 1 - 0.8f * step(p.slope, 0.6f, 1.3f); g *= 1 - p.salt;
    c.growth[k] = g;
  }
  return c;
}

struct Stand { float share[KINDS]; };  // of the ground, 0-1. Taller kinds stand over lower ones, so the sum may pass 1
// Chance of fire in a year. Needs something to burn, a dry season, and grass or needles that carry it.
inline float fire_rate(const Stand& s, const Climate& c) {
  float fine = 1.3f * s.share[hot_grass] + s.share[cool_grass] * 0.8f + 0.7f * s.share[hard_shrub] + 0.45f * s.share[needle] + 0.4f * s.share[dry_tree] + 0.15f * (s.share[broad] + s.share[birch] + s.share[evergreen]);
  return 0.29f * std::min(1.f, fine) * step(c.dry_season, 0.04f, 0.57f) + 0.004f * s.share[needle];
}
// Kinds compete for ground: a kind of higher rank grows over lower ones, never the other way (Tilman 1994). fires: chance in a year, burnt smoothly.
inline float room(const Climate& c) { return std::clamp(1.7f * c.used, 0.f, 1.f); }  // share of the ground that the water can keep covered
inline void live(Stand& s, const Climate& c, float years, float fires) {
  float power[KINDS], gain[KINDS], over[KINDS] = {}, pushed[KINDS] = {}; const float free = room(c);
  for (int k = 0; k < KINDS; k++) power[k] = KIND_LIST[k].rank * std::sqrt(c.growth[k]) + 1e-6f, gain[k] = c.growth[k] * 4 / KIND_LIST[k].grown;
  for (int j = 0; j < KINDS; j++) {
    const float p = power[j], share = s.share[j], strength = gain[j] * share; if (share < 1e-5f) continue;
    for (int k = 0; k < KINDS; k++) { float w = p / (p + power[k]) * (1 / 0.3f) - 0.35f / 0.3f; w = w < 0 ? 0 : w > 1 ? 1 : w; w = w * w * (3 - 2 * w); over[k] += w * share; pushed[k] += w * strength; }
    over[j] += 0.5f * share; pushed[j] -= 0.5f * strength;  // a kind is always in its own way, and never pushes itself out
  }
  for (int k = 0; k < KINDS; k++) {  // logistic growth solved for the end of the step, so any step length is stable
    const Kind& q = KIND_LIST[k]; float die = 1 / q.lives + fires * q.burns + 0.8f * pushed[k] + (c.growth[k] < 0.02f ? 0.2f : 0);
    float n = (s.share[k] + years * gain[k] * 0.002f) * (1 + years * gain[k] * free) / (1 + years * (gain[k] * over[k] + die)); s.share[k] = n > 1 ? 1 : n < 1e-5f ? 0 : n;
  }
}
inline Community name(const Stand& s, const Climate& c, const Place& p) {
  float tree = s.share[needle] + s.share[birch] + s.share[broad] + s.share[evergreen] + s.share[dry_tree], grass = s.share[cool_grass] + s.share[hot_grass], low = grass + s.share[hard_shrub] + s.share[cold_shrub] + s.share[moss] + s.share[desert_bush];
  if (p.salt > 0.5f && c.coldest > 16 && c.warmest > 20) return MANGROVE;
  if (tree + low < 0.03f) return BARE;
  if (c.wet > 0.9f && tree < 0.4f && c.warm_sum > 300) return MARSH;
  float hot = s.share[evergreen] + s.share[dry_tree];
  if (hot > 0.08f && hot >= 0.5f * tree) return s.share[evergreen] > 0.4f ? RAINFOREST : SAVANNA;
  if (tree > 0.39f) return s.share[needle] >= s.share[birch] && s.share[needle] >= s.share[broad] ? NEEDLE_FOREST : s.share[broad] >= s.share[birch] ? BROADLEAF_FOREST : BIRCH_WOOD;
  if (s.share[hard_shrub] > 0.25f && s.share[hard_shrub] > 0.6f * grass) return DRY_SHRUB;
  if (s.share[hot_grass] > 0.15f && s.share[hot_grass] >= s.share[cool_grass]) return SAVANNA;
  if (s.share[cool_grass] > 0.22f) return c.warm_sum < 700 ? (c.coldest > -14 ? ALPINE_MEADOW : TUNDRA) : c.used > 0.5f ? GRASSLAND : STEPPE;
  if (s.share[cold_shrub] + s.share[moss] > 0.05f && c.warm_sum < 900) return s.share[moss] > s.share[cold_shrub] ? MOSS_HEATH : TUNDRA;
  return s.share[desert_bush] > 0.02f || grass > 0.02f ? DESERT_PLANTS : BARE;
}
// The settled mix without a map: seeds of every kind, 600 years, fire as a steady chance.
inline Stand settled(const Climate& c) { Stand s; for (float& x : s.share) x = 0.02f; for (int i = 0; i < 120; i++) live(s, c, 5, fire_rate(s, c));
  // Warm grassland is never without trees: with the water they thicken evenly, from none in the desert to a quarter of the ground under crowns where grass begins to lose (Sankaran and others 2005, 854 places in Africa).
  s.share[dry_tree] = std::max(s.share[dry_tree], 1.8f * std::clamp(c.used - 0.06f, 0.f, 0.32f) * step(c.coldest, 2, 11) * std::max(0.f, 1 - s.share[needle] - s.share[birch] - s.share[broad] - s.share[evergreen])); return s;
}
// The same for a stretch of some kilometres. No such place is even: water varies by a fifth in it and warmth by a degree, so zones fade into each other. Also the share of the water that is used.
inline Stand mixed(const Place& p, const Sun& sun, float& used) {
  constexpr float away[5] = {-1.8f, -0.9f, 0, 0.9f, 1.8f}, part[5] = {0.08f, 0.24f, 0.36f, 0.24f, 0.08f}; Stand mean{}; used = 0;
  for (int w = 0; w < 5; w++) for (int t = 0; t < 5; t++) {
    Place q = p; q.rain *= std::exp(0.2f * away[w]); q.warmth += 1.2f * away[t]; const Climate c = year(q, sun); const Stand s = settled(c); const float a = part[w] * part[t];
    used += a * c.used; for (int k = 0; k < KINDS; k++) mean.share[k] += a * s.share[k]; }
  return mean;
}
// What the layers need from a stand. age: years since the last fire.
struct Seen { float cover, height, health, trees; };  // 0-1, m, 0-1, 0-1
inline Seen seen(const Stand& s, const Climate& c, float age) {
  Seen r{0, 0, 0, 0}; float all = 1e-6f;
  for (int k = 0; k < KINDS; k++) { const Kind& q = KIND_LIST[k]; r.cover += s.share[k]; float w = s.share[k] * q.tallest * q.tallest; if (q.tallest > 5) r.trees += s.share[k] * (k == dry_tree ? 0.45f : 1.f);  // roots in dry ground reach wider than crowns. The height is that of the tall ones
    all += w; r.height += w * q.tallest * std::sqrt(c.growth[k]) * (1 - std::exp(-2.5f * std::max(age, 1.f) / q.grown)); }
  r.cover = std::min(r.cover, room(c)); r.trees = std::min(r.trees, r.cover); r.height /= all; r.health = std::clamp(0.25f + 0.75f * step(c.used, 0.1f, 0.75f) - 0.25f * c.dry_season, 0.f, 1.f); return r;
}
// Humus: litter falls, warmth and water rot it (twice as fast for each 10 K), steep ground loses it. Grass roots bury it deep. m, after `age` undisturbed years.
inline float humus(const Stand& s, const Climate& c, const Place& p, float age) {
  float litter = 0; for (int k = 0; k < KINDS; k++) litter += s.share[k] * c.growth[k] * (k == cool_grass || k == hot_grass ? 1.8f : k == cold_shrub || k == moss ? 0.5f : 1.f);
  float rot = std::exp2((p.warmth - 283) / 10) * (0.3f + 0.7f * c.used) * (1 - 0.8f * step(c.wet, 0.7f, 1)), full = 0.35f * litter / std::max(rot, 0.12f);
  return std::min({full * (1 - std::exp(-(age + 200) * 0.004f * std::max(rot, 0.12f))) * std::exp(-2 * p.slope), p.depth, 2.5f});
}
}  // namespace cw::life

namespace cw {
// Reads ground, warmth, warmth_swing, rain; and if present rain_swing, sunlight, water, ice, loose, catchment.
// Writes plant, cover, tree_cover, plant_height, plant_health, plant_age, soil, lichen, wetness. Runs `years` of growth and fire.
void plants(World& w, int years);
}
