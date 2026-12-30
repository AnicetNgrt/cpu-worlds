// What a patterned surface looks like at one spot: stones with joints, boards, plates, corrugated sheet, grain and rough-hewn faces.
// Numbers on a material (extras.pattern in scene.md), worked out per pixel. No pictures are stored, and there is no light or shadow in here.
// Proposed by platform, owned by engine. The city exporter, its viewer and the engine use this same file.
//
// It never changes the mean: seen from afar the colour is exactly the material's baseColorFactor, and every detail fades out
// before it gets finer than a pixel. So coarse levels need nothing but the base colour.
//
//   Pattern p = read(material["extras"]["pattern"], base);            // once per material
//   Spot s = look(p, base, x, y, pixel);                              // x, y: TEXCOORD_0 in metres. pixel: its width on the surface in metres
//   normal = unit(normal - X * s.slope[0] - Y * s.slope[1]);          // X, Y: directions on the surface in which x and y grow
#pragma once
#include <cmath>
#include <cstdint>
namespace cw::pattern {

struct Layer {            // cloudy noise, `octaves` times over, each about half as large as the one before
  float size[2] = {1, 1}; // metres along x and y. Wood is a layer much longer than high
  int octaves = 0;
  float colour = 0;       // how much brighter or darker, as a share
  float relief = 0;       // height in metres
};
struct Pattern {
  float size[2] = {0, 0};       // length and height of one stone in metres. 0: no stones, only layers
  float uneven = 0;             // 0 machine-made .. 0.5 rubble
  float shift = 0;              // how far each row moves on, in stones
  float joint = 0, depth = 0;   // width of the joint and how far it lies back, metres
  float round = .002f;          // how wide the edge of a stone is rounded, metres
  float wobble = 0;             // how far a hewn edge wanders, metres
  float joint_colour[3] = {};   // linear, 0 to 1
  float vary = 0, warm = 0;     // stones differ in brightness and from cool to warm, each up to half of this either way
  float odd[2] = {0, 1};        // share of stones that stand out, and their brightness against the others
  float tilt = 0;               // stones lie askew: slope, up to half of this either way
  float wave[2] = {0, 0};       // corrugated along x: from crest to crest, and depth, metres
  Layer layer[6];
  int layers = 0;
  uint32_t seed = 0;
  float stone[3] = {};          // worked out by settle(): colour of the stones that gives the wanted mean with these joints
};
struct Spot {
  float colour[3];              // linear base colour here
  float slope[2];               // how steeply the surface rises along x and y
  float height;                 // metres over the flat surface, below 0 in a joint
  float joint;                  // 0 on a stone, 1 in a joint: joints are rough
};

inline float chance(int a, int b, uint32_t c) {
  uint32_t h = uint32_t(a) * 0x9e3779b1u ^ uint32_t(b) * 0x85ebca6bu ^ c * 0xc2b2ae35u;
  h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; h ^= h >> 15; return float(int32_t(h >> 8)) * (1.f / 16777216);
}
inline float clamp(float x, float a, float b) { x = x > a ? x : a; return x < b ? x : b; }
inline float soft(float x) { x = clamp(x, 0, 1); return x * x * (3 - 2 * x); }
inline float keep(float size, float pixel) { return soft(1.5f - 2 * pixel / size); }                              // 1: seen, 0: finer than the pixel
inline float cover(float d, float wide, float pixel) {                                                            // share of the pixel that a line covers, d from its middle
  const float a = d - pixel * .5f, b = d + pixel * .5f, h = wide * .5f, lo = a > -h ? a : -h, hi = b < h ? b : h; return hi > lo ? (hi - lo) / pixel : 0;
}
struct Noise { float value, dx, dy; };                                                                            // -0.5 .. 0.5 with its slope
inline Noise noise(float x, float y, uint32_t k) {
  const float fx = std::floor(x), fy = std::floor(y), u = x - fx, v = y - fy, su = u * u * (3 - 2 * u), sv = v * v * (3 - 2 * v), du = 6 * u * (1 - u), dv = 6 * v * (1 - v); const int i = int(fx), j = int(fy);
  const float a = chance(i, j, k), b = chance(i + 1, j, k), c = chance(i, j + 1, k), d = chance(i + 1, j + 1, k), p = b - a, q = c - a, r = a - b - c + d;
  return {a + p * su + q * sv + r * su * sv - .5f, (p + r * sv) * du, (q + r * su) * dv};
}
inline float joints(const Pattern& p) { return p.size[0] > 0 && p.joint > 0 ? clamp(p.joint * (1 / p.size[0] + 1 / p.size[1]), 0, .5f) : 0; }

// The stones' own colour, so that stones and joints together give the mean. Call it once, when the material is read.
inline void settle(Pattern& p, const float mean[3]) {
  const float j = joints(p), o = 1 + p.odd[0] * (p.odd[1] - 1);
  for (int c = 0; c < 3; c++) { const float most = j > 0 ? .9f * mean[c] / j : 1; if (p.joint_colour[c] > most) p.joint_colour[c] = most; p.stone[c] = (mean[c] - j * p.joint_colour[c]) / ((1 - j) * o); }
}

inline Spot look(const Pattern& p, const float mean[3], float x, float y, float pixel) {
  Spot s{{mean[0], mean[1], mean[2]}, {0, 0}, 0, 0}; pixel = pixel > 1e-5f ? pixel : 1e-5f;
  float light = 1, warm = 0, sx = 0, sy = 0, h = 0, line = 0, seen = 0; int i = 0, j = 0; const bool stones = p.size[0] > 0;
  if (stones) {
    const float W = p.size[0], H = p.size[1], u = p.uneven * .8f; const uint32_t k = p.seed * 3;
    auto row = [&](int n) { return (float(n) + u * (chance(n, 31, k) - .5f)) * H; };
    float fall = 0, side = 0, wx = 0, wy = 0; if (p.wobble > 0) { const Noise a = noise(x * 14, y * 14, k + 2), b = noise(x * 14 + 9, y * 14, k + 2); wx = p.wobble * 2 * a.value, wy = p.wobble * 2 * b.value; }
    const float X = x + wx, Y = y + wy; j = int(std::floor(Y / H)); j += Y < row(j) ? -1 : Y >= row(j + 1) ? 1 : 0; const float y0 = row(j), y1 = row(j + 1), at = X / W - p.shift * float(j) - (u > 0 ? chance(j, 7, k) : 0);
    auto post = [&](int n) { return float(n) + u * (chance(n, j, k + 1) - .5f); }; i = int(std::floor(at)); i += at < post(i) ? -1 : at >= post(i + 1) ? 1 : 0; const float x0 = post(i) * W, x1 = post(i + 1) * W, a = at * W;
    const float l = a - x0, r = x1 - a, b = Y - y0, t = y1 - Y, dx = l < r ? l : r, dy = b < t ? b : t; seen = keep(W < H ? W : H, pixel);
    line = seen * (1 - (1 - cover(dx, p.joint, pixel)) * (1 - cover(dy, p.joint, pixel))) + (1 - seen) * joints(p);
    // The edge falls off to the joint over `round`: a pixel wider than that sees less of it.
    const float edge = p.round > pixel ? p.round : pixel, d = dx < dy ? dx : dy, f = clamp((d - p.joint * .5f) / edge, 0, 1); fall = d > p.joint * .5f && f < 1 ? 6 * f * (1 - f) * p.depth / edge * seen : 0; side = dx < dy ? (l < r ? 1.f : -1.f) : 0;
    sx += fall * side; sy += side == 0 ? fall * (b < t ? 1.f : -1.f) : 0; h -= p.depth * (1 - soft(f)) * seen;
    const float odd = chance(i, j, k + 5) < p.odd[0] ? p.odd[1] : 1; light = 1 + p.vary * (chance(i, j, k + 3) - .5f) * seen; light *= odd * seen + (1 + p.odd[0] * (p.odd[1] - 1)) * (1 - seen); warm = p.warm * (chance(j, i, k + 4) - .5f) * seen;
    sx += p.tilt * (chance(i, j, k + 6) - .5f) * seen; sy += p.tilt * (chance(i, j, k + 7) - .5f) * seen;
  }
  float grain = 0, gx = 0, gy = 0;
  for (int n = 0; n < p.layers; n++) {
    const Layer& q = p.layer[n]; float a = q.size[0], b = q.size[1], weight = .5f; const float own = stones && b < p.size[1] ? 1.f : 0.f;      // fine grain belongs to its stone and ends at the joint
    const float ox = own * 57.3f * chance(i, j, p.seed + 11), oy = own * 57.3f * chance(j, i, p.seed + 12);
    for (int o = 0; o < q.octaves; o++) {
      const float small = a < b ? a : b, f = keep(small, pixel); if (f <= 0) break; const Noise e = noise(x / a + ox, y / b + oy, p.seed * 7 + uint32_t(n * 16 + o)); const float w = weight * f;
      grain += w * q.colour * e.value; h += w * q.relief * e.value; gx += w * q.relief * e.dx / a; gy += w * q.relief * e.dy / b; a *= .47f; b *= .47f; weight *= .62f; }
  }
  if (p.wave[0] > 0) { const float t = 6.2831853f * x / p.wave[0], f = keep(p.wave[0], pixel) * p.wave[1] * .5f; h += f * std::cos(t); gx -= f * 6.2831853f / p.wave[0] * std::sin(t); }
  light *= clamp(1 + grain, .2f, 3); const float open = 1 - line, tone[3] = {1 + warm, 1, 1 - warm};
  for (int c = 0; c < 3; c++) { const float e = (stones ? p.stone[c] : mean[c]) * light * tone[c]; s.colour[c] = clamp(e * open + p.joint_colour[c] * line, 0, .95f); }
  s.slope[0] = sx + gx * open; s.slope[1] = sy + gy * open; s.height = h; s.joint = line; return s;
}

// J: any JSON value with has("name"), ["name"], [index], num(otherwise) and list.
template <class J> Pattern read(const J& j, const float mean[3]) {
  Pattern p; auto f = [&](const char* k, float& to) { to = float(j[k].num(to)); }; auto two = [&](const char* k, float* to) { if (j.has(k)) for (int i = 0; i < 2; i++) to[i] = float(j[k][i].num(0)); };
  two("size", p.size); two("odd", p.odd); two("wave", p.wave); f("uneven", p.uneven); f("shift", p.shift); f("joint", p.joint); f("depth", p.depth); f("round", p.round); f("wobble", p.wobble); f("vary", p.vary); f("warm", p.warm); f("tilt", p.tilt); p.seed = uint32_t(j["seed"].num(0));
  if (j.has("joint_colour")) for (int c = 0; c < 3; c++) p.joint_colour[c] = float(j["joint_colour"][c].num(0));
  if (j.has("layers")) for (auto& l : j["layers"].list) if (p.layers < 6) p.layer[p.layers++] = {{float(l[0].num(1)), float(l[1].num(1))}, int(l[2].num(1)), float(l[3].num(0)), float(l[4].num(0))};
  settle(p, mean); return p;
}
}  // namespace cw::pattern
