// Plants of a child tile. The parent says how much grows, the shape of the finer land says where exactly.
// Trees leave cliffs and water, follow hollows and streams where it is dry, leave wet hollows, and climb higher on sunny and low ground where it is cold.
// v becomes v + v(1 - v)w, with |w| <= 1 and zero on average over a parent cell: so the average stays, nothing leaves 0-1, and every step makes the patches clearer.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include "../state/tile.hpp"
namespace cw::green {
inline float ramp(float x, float a, float b) { x = std::clamp((x - a) / (b - a), 0.f, 1.f); return x * x * (3 - 2 * x); }
// What a community likes, to decide where two of them meet: warmer ground (1/K), wetter ground (for each step of the wetness index), steep ground.
struct Taste { float warm, wet, steep; };
inline constexpr Taste TASTE[16] = {{0, 0, 1}, {-1, 0, 0}, {-0.6f, 0, 0.3f}, {0.6f, 0.1f, 0}, {-0.1f, 0.1f, 0.1f}, {0.2f, -0.2f, -0.3f}, {0.2f, -0.4f, 0}, {0.3f, -0.2f, -0.2f}, {0.3f, 0.3f, 0}, {0.3f, -0.4f, 0.4f}, {0.3f, -0.6f, 0.3f}, {0, 1.2f, -2}, {-0.8f, 0, 0}, {0.5f, 1, -1}, {0, -0.3f, 0}, {-0.8f, 0.2f, 0.3f}};

inline constexpr int W = SIDE + 2 * BORDER, HALF = W / 2;  // the child with a margin, as refine() works on it, and its parents
// Takes away from each cell the average over its parent cell, as a sloping plane and not as a step.
inline void center(std::vector<float>& v) {
  static thread_local std::vector<float> mean(size_t(HALF) * HALF);
  for (int y = 3; y < HALF - 3; y++) for (int x = 3; x < HALF - 3; x++) { const float* a = &v[size_t(2 * y) * W + 2 * x]; mean[size_t(y) * HALF + x] = (a[0] + a[1] + a[W] + a[W + 1]) * 0.25f; }
  for (int y = 4; y < HALF - 4; y++) for (int s = 0; s < 2; s++) { float* a = &v[size_t(2 * y + s) * W]; const float* m = &mean[size_t(y) * HALF];
    for (int x = 4; x < HALF - 4; x++) { const float up = (m[x + HALF] - m[x - HALF]) * (s ? 0.125f : -0.125f), side = (m[x + 1] - m[x - 1]) * 0.125f; a[2 * x] -= m[x] + up - side; a[2 * x + 1] -= m[x] + up + side; } }
}

// smooth: the parent's land drawn smoothly. change: what refine() adds to it, right within 2 cells of the child. area: m2 that drain through each cell. All W x W.
inline void refine_plants(const Tile& parent, int qx, int qy, Tile& child, const float* smooth, const float* change, const float* area) {
  if (!parent.has(L::plant) || !parent.has(L::cover)) return;
  static thread_local std::vector<float> index(size_t(W) * W), warmer(size_t(W) * W), steep(size_t(W) * W); const float cell = float(child.id.cell_size());
  // Where the noon sun stands: at points 16 cells apart, counted from the corner of the face, with straight lines between.
  const double n = double(int64_t(CELLS) << child.id.level); constexpr int GAP = 16, POINTS = W / GAP + 2; float sun_x[POINTS][POINTS], sun_y[POINTS][POINTS];
  const int64_t fx = int64_t(child.id.x) * CELLS - 2 * BORDER, fy = int64_t(child.id.y) * CELLS - 2 * BORDER;  // multiples of GAP
  for (int j = 0; j < POINTS; j++) for (int i = 0; i < POINTS; i++) {
    const double a = 2 * double(fx + i * GAP) / n - 1, b = 2 * double(fy + j * GAP) / n - 1; const V3 up = direction(child.id.face, a, b), u = unit(direction(child.id.face, a + 1e-4, b) - up), v = unit(direction(child.id.face, a, b + 1e-4) - up);
    sun_x[j][i] = float(-u.z * up.z); sun_y[j][i] = float(-v.z * up.z);  // away from the pole; stronger in high latitudes, turned round in the south
  }
  for (int y = 6; y < W - 6; y++) {
    const int j = y / GAP; const float t = float(y % GAP) / GAP;
    for (int x = 6; x < W - 6; x++) {
      const int at = y * W + x, i = x / GAP; const float s = float(x % GAP) / GAP, *g = smooth + at, dx = (g[1] - g[-1]) / (2 * cell), dy = (g[W] - g[-W]) / (2 * cell);
      const float sx = (sun_x[j][i] * (1 - s) + sun_x[j][i + 1] * s) * (1 - t) + (sun_x[j + 1][i] * (1 - s) + sun_x[j + 1][i + 1] * s) * t, sy = (sun_y[j][i] * (1 - s) + sun_y[j][i + 1] * s) * (1 - t) + (sun_y[j + 1][i] * (1 - s) + sun_y[j + 1][i + 1] * s) * t;
      const float round = (g[1] + g[-1] + g[W] + g[-W]) * 0.25f - g[0]; steep[at] = std::sqrt(dx * dx + dy * dy);
      index[at] = std::log(area[at] / (cell * std::max(steep[at], 0.01f))) - std::clamp((change[at] - round) / (0.1f * cell), -6.f, 6.f);  // wetness index of Beven and Kirkby 1979; bumps are drier
      warmer[at] = -0.0065f * (g[0] + change[at]) + 8 * std::clamp(-dx * sx - dy * sy, -0.7f, 0.7f);  // K. Slopes that face the sun live like places a few degrees warmer
    }
  }
  center(index); center(warmer);
  const uint8_t* id = parent.raw<uint8_t>(L::plant); auto bytes = [&](L l) { return child.has(l) ? child.raw<uint8_t>(l) : nullptr; }; auto floats = [&](L l) { return child.has(l) ? child.raw<float>(l) : nullptr; };
  const float *water = floats(L::water), *loose = floats(L::loose), *ground = floats(L::ground), *bed = floats(L::river_height); const int16_t* warmth = child.has(L::warmth) ? child.raw<int16_t>(L::warmth) : nullptr;
  uint8_t *plant = bytes(L::plant), *cover = bytes(L::cover), *trees = bytes(L::tree_cover), *soil = bytes(L::soil), *wet = bytes(L::wetness), *age = bytes(L::plant_age); const uint8_t* health = bytes(L::plant_health);
  const uint64_t salt = mix(uint64_t(child.id.level) * 0x9e3779b97f4a7c15ull);
  auto stored = [](float v) { return uint8_t(std::clamp(v, 0.f, 255.f) + 0.5f); }; auto shift = [](float v, float w) { return v + v * (255 - v) * (1 / 255.f) * std::clamp(w, -1.f, 1.f); };
  for (int y = 0; y < SIDE; y++) for (int x = 0; x < SIDE; x++) {
    const int c = y * SIDE + x, at = (y + BORDER) * W + x + BORDER; const float d = std::clamp(index[at], -4.f, 4.f), slope = steep[at];
    // Which community: the four nearest parents ask for the place, the nearer the stronger, and what suits it decides.
    const int up = (qy * CELLS / 2 + (y + BORDER) / 2) * SIDE + qx * CELLS / 2 + (x + BORDER) / 2, ox = x & 1 ? 1 : -1, oy = y & 1 ? SIDE : -SIDE; const uint8_t near[4] = {id[up], id[up + ox], id[up + oy], id[up + ox + oy]}; uint8_t best = near[0];
    if (near[1] != best || near[2] != best || near[3] != best) {
      constexpr float NEAR[4] = {0, -1.1f, -1.1f, -2.2f}; float most = -1e9f; const Cell w = wrap(int64_t(n), {child.id.face, fx + BORDER + x, fy + BORDER + y}); const uint64_t h = mix(uint64_t(w.x) * 0x9e3779b97f4a7c15ull ^ mix(uint64_t(w.y) + salt + uint64_t(w.face)));
      for (int q = 0; q < 4; q++) { const Taste& a = TASTE[near[q] & 15]; const float seeds = float(h >> (q * 16) & 65535) / 65536 * 1.6f, score = NEAR[q] + seeds + a.warm * warmer[at] + a.wet * d + a.steep * slope; if (score > most) most = score, best = near[q]; }
    }
    plant[c] = best;
    const float cold = warmth ? 1 - ramp(warmth[c] * 0.01f + 273.15f, 270, 281) : 0, dry = health ? 1 - ramp(health[c] / 255.f, 0.35f, 0.85f) : 0, wetland = wet ? ramp(wet[c] / 255.f, 0.6f, 0.9f) : 0;  // what growth lacks most
    const float want = 0.35f * (dry - 0.6f * wetland) * d + 1.2f * cold * warmer[at], room = water && water[c] > 0.05f && best != 11 && best != 13 ? 0 : 1 - ramp(slope, 0.8f, 1.8f);
    const float all = std::min(shift(cover[c], want), 255 * room); cover[c] = stored(all); trees[c] = stored(std::min(shift(trees[c], 1.6f * want), std::min(all, 255 * room * (loose ? 0.2f + 0.8f * ramp(loose[c], 0.03f, 0.5f) : 1))));
    if (soil) { const float v = soil[c] * (1 + std::clamp(0.15f * d, -0.6f, 0.6f)) * (1 - 0.7f * ramp(slope, 0.6f, 1.4f)); soil[c] = stored(loose ? std::min(v, 100 * loose[c]) : v); }
    if (wet) wet[c] = stored(shift(wet[c], 0.2f * d));
    if (age && bed && cell < 4000) {  // floods renew the plants beside a river: every few years at its edge, hardly ever above its highest water
      const float flow = area[at] * 1e-6f; if (flow < 1) continue;
      const float high = 0.35f * std::pow(flow, 0.3f), over = std::max(0.f, ground[c] - bed[c]) / high; if (over < 1) age[c] = uint8_t(std::min(float(age[c]), 16 * (1 + 7 * over)));  // m, as rivers deepen with the km2 they drain
    }
  }
}
}  // namespace cw::green
