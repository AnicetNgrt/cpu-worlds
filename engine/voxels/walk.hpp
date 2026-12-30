// Walks the tree of bricks with 16 rays at a time, for the camera (rays from one point) and for the sun (parallel rays).
// A Frame maps a tree's axes to X, Y (across the rays) and T (along them), so placing a part is one small multiplication and the rays never change.
// Bricks below the size limit cover pixels by the area they share; nothing is sampled that is smaller than a pixel.
#pragma once
#include "ground.hpp"
namespace cw::vox {
struct Wind { const float (*lean)[2]; int n; float side; };  // how far things lean per metre of height, on a grid over a root
struct Frame {
  __m512 rows;        // X, Y, T: four numbers each
  __m128 turn[3];     // columns from the tree's axes to the planet's axes, for normals
  __m512 tint; const Tree* tree; const Wind* wind; float scale; uint64_t seed; int root;
};
struct World { Tree tree; std::vector<Wind> winds; std::vector<uint64_t> seeds; std::vector<float> glow; float grass_from = 0, grass_until = 0; };  // the picture's roots, relative to the camera
inline __m512 place(__m512 r, const float* m) {
  __m512 a = _mm512_mul_ps(_mm512_permute_ps(r, 0x00), _mm512_broadcast_f32x4(_mm_loadu_ps(m)));
  a = _mm512_fmadd_ps(_mm512_permute_ps(r, 0x55), _mm512_broadcast_f32x4(_mm_loadu_ps(m + 4)), a); a = _mm512_fmadd_ps(_mm512_permute_ps(r, 0xaa), _mm512_broadcast_f32x4(_mm_loadu_ps(m + 8)), a);
  return _mm512_mask_add_ps(a, 0x8888, a, r);
}
inline Frame enter(const Frame& up, const float* m, const Tree* tree, float scale, const float* tint) {
  Frame f; f.rows = place(up.rows, m); f.tree = tree; f.wind = nullptr; f.scale = up.scale * scale; f.seed = up.seed; f.root = up.root; float s = 1 / scale;
  for (int j = 0; j < 3; j++) f.turn[j] = _mm_fmadd_ps(up.turn[0], _mm_set1_ps(m[j] * s), _mm_fmadd_ps(up.turn[1], _mm_set1_ps(m[4 + j] * s), _mm_mul_ps(up.turn[2], _mm_set1_ps(m[8 + j] * s))));
  f.tint = tint ? _mm512_mul_ps(up.tint, _mm512_setr_ps(tint[0], tint[1], tint[2], 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1)) : up.tint; return f;
}
struct Hit { const float* look; F3 normal; float open; int frame; bool ground; };
struct Entry { float t; uint32_t child; int frame; };
inline constexpr float SAMPLE[4][2] = {{-0.125f, -0.375f}, {0.375f, -0.125f}, {-0.375f, 0.125f}, {0.125f, 0.375f}};
inline const F16 PX = _mm512_setr_ps(-1.5f, -.5f, .5f, 1.5f, -1.5f, -.5f, .5f, 1.5f, -1.5f, -.5f, .5f, 1.5f, -1.5f, -.5f, .5f, 1.5f), PY = _mm512_setr_ps(-1.5f, -1.5f, -1.5f, -1.5f, -.5f, -.5f, -.5f, -.5f, .5f, .5f, .5f, .5f, 1.5f, 1.5f, 1.5f, 1.5f);
inline float least(F16 a) { return _mm512_reduce_min_ps(a.v); }
inline float most(F16 a) { return _mm512_reduce_max_ps(a.v); }

template <bool SUN> struct Walk {
  static constexpr int FRAMES = 2048, STACK = 4096, HITS = 512;
  const World* world = nullptr; Frame frames[FRAMES]; Entry stack[STACK]; int frame_count = 0, depth = 0;
  float pixel = 1, limit = 1;    // camera: size of a pixel at distance 1. sun: size of a point's footprint. limit: bricks below this many pixels are filtered
  F16 left;                      // share of each pixel that is still open
  long bricks = 0, parts = 0;
  // Camera: 4 x 4 pixels around the packet's middle.
  F16 near[4]; I16 who[4]; Hit hits[HITS]; int hit_count = 0; F16 first; __m512 sum[2][16]; float covered = 0;  // covered: 1 / distance behind which nothing is seen
  // Sun: 16 points.
  F16 px, py, start; float hx = 2, hy = 2, begin = 0, stop = 1e30f; M16 blocked[4], want = 0xffff;

  void camera_begin() { for (int s = 0; s < 4; s++) near[s] = 0.f, who[s] = -1; left = 1.f; hit_count = 0; first = 1e30f; memset(sum, 0, sizeof sum); covered = 0; frame_count = depth = 0; hx = hy = 2; }
  void sun_begin() { left = 1.f; for (auto& b : blocked) b = 0; frame_count = depth = 0; }
  bool finished() {
    if constexpr (SUN) return M16((left < 0.02f) | (blocked[0] & blocked[1] & blocked[2] & blocked[3]) | M16(~want)) == 0xffff;
    F16 b = min(min(near[0], near[1]), min(near[2], near[3])); b = pick(left < 0.015f, F16(1e30f), b); covered = least(b); return covered >= 1e30f;
  }
  void push(float t, uint32_t child, int frame) { if (depth < STACK) stack[depth++] = {t, child, frame}; }
  void run() {
    while (depth) {
      Entry e = stack[--depth]; if (!SUN && e.t * covered > 1) continue;
      const Frame& f = frames[e.frame]; uint32_t number = e.child & NUMBER;
      switch (e.child >> 29) {
        case INNER: node(e.frame, number); break;
        case POLYGONS: { const Polygons& p = f.tree->polygons[number]; F16 v[3][3]; corners(f, p, v); polygons(v, (1u << p.count) - 1, p.two_sided, &p, e.frame); break; }
        case GROUND: ground(e.frame, number); break;
        case INSTANCE: {
          if (frame_count >= FRAMES) break; const Instance& in = f.tree->instances[number]; float m[12]; const float* use = in.m;
          if (f.wind) { memcpy(m, in.m, sizeof m); const Wind& w = *f.wind; int i = std::clamp(int((m[3] / w.side + 0.5f) * w.n), 0, w.n - 1), j = std::clamp(int((m[7] / w.side + 0.5f) * w.n), 0, w.n - 1); const float* a = w.lean[j * w.n + i]; m[2] += a[0] * 0.18f * m[10]; m[6] += a[1] * 0.18f * m[10]; use = m; }
          Frame& g = frames[frame_count]; g = enter(f, use, in.tree, in.scale, in.tint);
          if (f.tree == &world->tree) { g.wind = world->winds[number].n ? &world->winds[number] : nullptr; g.seed = world->seeds[number]; g.root = int(number); g.tint = _mm512_mask_mul_ps(g.tint, 0x7000, g.tint, _mm512_set1_ps(world->glow[number])); }
          parts++; node(frame_count++, 0); break;
        }
      }
      if (finished()) break;
    }
  }
  void node(int frame, uint32_t index) {
    const Frame& f = frames[frame]; const Node& n = f.tree->nodes[index]; alignas(64) float r[16]; _mm512_store_ps(r, f.rows); bricks++;
    const F16 cx = F16::load(n.c[0]), cy = F16::load(n.c[1]), cz = F16::load(n.c[2]), ex = F16::load(n.e[0]), ey = F16::load(n.e[1]), ez = F16::load(n.e[2]);
    auto middle = [&](int k) { return mad(cx, r[k], mad(cy, r[k + 1], mad(cz, r[k + 2], r[k + 3]))); }; auto half = [&](int k) { return mad(ex, std::fabs(r[k]), mad(ey, std::fabs(r[k + 1]), ez * std::fabs(r[k + 2]))); };
    F16 X = middle(0), Y = middle(4), T = middle(8), EX = half(0), EY = half(4), ET = half(8), far = T + ET, close = max(T - ET, 0.f); I16 child = I16::load(n.child); M16 in = _mm512_test_epi32_mask(child.v, child.v);
    if constexpr (SUN) in &= (abs(X) <= EX + hx) & (abs(Y) <= EY + hy) & (far > begin) & (close < stop); else in &= (abs(X) <= mad(far, hx, EX)) & (abs(Y) <= mad(far, hy, EY)) & (far > 0.f) & (close * covered <= 1.f);
    if (!in) return;
    M16 small = in & (SUN ? F16::load(n.size) * f.scale < F16(pixel * limit) : F16::load(n.size) * (f.scale / (pixel * limit)) < close);
    alignas(64) float t[16]; close.store(t); uint64_t key[16]; int count = 0;
    for (M16 m = in; m; m &= m - 1) { int i = __builtin_ctz(m); uint32_t b; memcpy(&b, &t[i], 4); uint64_t k = uint64_t(b) << 32 | uint32_t(i); int j = count++; while (j > 0 && key[j - 1] > k) key[j] = key[j - 1], j--; key[j] = k; }
    if (small) filter(f, n, index, small, key, count, X, Y, T, EX, EY, r);
    for (int i = count - 1; i >= 0; i--) { int c = int(key[i] & 15); if (!(small >> c & 1)) push(t[c], n.child[c], frame); }
  }
  // Bricks smaller than a pixel: the share of each pixel their box covers, times how full the box is.
  void filter(const Frame& f, const Node& n, uint32_t index, M16 small, const uint64_t* key, int count, F16 X, F16 Y, F16 T, F16 EX, F16 EY, const float* r) {
    F16 inv = SUN ? F16(1 / pixel) : F16(1.f) / T, x = X * inv, y = Y * inv, wx = max(EX * inv, 1e-4f), wy = max(EY * inv, 1e-4f);
    auto cross = [&](int a, int b) { return std::fabs(r[a] * r[4 + b] - r[b] * r[4 + a]); };
    F16 area = mad(F16::load(n.a[0]), cross(1, 2), mad(F16::load(n.a[1]), cross(2, 0), F16::load(n.a[2]) * cross(0, 1))) * inv * inv, full = min(area / (wx * wy * 4.f), 1.f);
    alignas(64) float qx[16], qy[16], qw[16], qh[16], qf[16], qt[16]; x.store(qx); y.store(qy); wx.store(qw); wy.store(qh); full.store(qf); T.store(qt);
    const __m128 cell = _mm_setr_ps(-2, -1, 0, 1), next = _mm_setr_ps(-1, 0, 1, 2), none = _mm_setzero_ps(); static const __m512i rows = _mm512_setr_epi32(0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3);
    for (int k = 0; k < count; k++) {
      int i = int(key[k] & 15); if (!(small >> i & 1)) continue; F16 share;
      if constexpr (SUN) {
        F16 a = max(min(F16(qx[i] + qw[i]), px * (1 / pixel) + 0.5f) - max(F16(qx[i] - qw[i]), px * (1 / pixel) - 0.5f), 0.f), b = max(min(F16(qy[i] + qh[i]), py * (1 / pixel) + 0.5f) - max(F16(qy[i] - qh[i]), py * (1 / pixel) - 0.5f), 0.f);
        share = pick(start < F16(qt[i]), a * b * qf[i], 0.f);
      } else {
        __m128 a = _mm_max_ps(_mm_sub_ps(_mm_min_ps(_mm_set1_ps(qx[i] + qw[i]), next), _mm_max_ps(_mm_set1_ps(qx[i] - qw[i]), cell)), none), b = _mm_max_ps(_mm_sub_ps(_mm_min_ps(_mm_set1_ps(qy[i] + qh[i]), next), _mm_max_ps(_mm_set1_ps(qy[i] - qh[i]), cell)), none);
        share = F16(_mm512_broadcast_f32x4(a)) * F16(_mm512_permutexvar_ps(rows, _mm512_castps128_ps512(b))) * qf[i];
        if (hit_count) { F16 z = 1 / qt[i], behind = 0.f; for (int s = 0; s < 4; s++) behind = _mm512_mask_add_ps(behind.v, near[s] < z, behind.v, _mm512_set1_ps(0.25f)); share = share * behind; }
      }
      F16 take = n.child[i] & SOLID ? min(share, left) : share * left; left = left - take;
      if constexpr (!SUN) if (M16 m = take > 0.002f) add(m, take, F16(qt[i]), shown(f, &f.tree->looks[index * 16 + i].v[0]));
    }
  }
  // A look in the planet's axes, tinted.
  static __m512 shown(const Frame& f, const float* look) {
    __m512 v = _mm512_load_ps(look); __m128 n = _mm512_extractf32x4_ps(v, 1), t = _mm_fmadd_ps(f.turn[0], _mm_permute_ps(n, 0x00), _mm_fmadd_ps(f.turn[1], _mm_permute_ps(n, 0x55), _mm_mul_ps(f.turn[2], _mm_permute_ps(n, 0xaa))));
    return _mm512_mul_ps(_mm512_insertf32x4(v, _mm_blend_ps(t, n, 8), 1), f.tint);
  }
  void add(M16 m, F16 weight, F16 t, __m512 look) {
    alignas(64) float w[16], d[16]; weight.store(w); t.store(d); first = pick(m & (t < first), t, first); M16 behind = t > first * 1.08f + 0.2f; look = _mm512_mask_mov_ps(look, 1 << WEIGHT, _mm512_set1_ps(1));
    for (; m; m &= m - 1) { int p = __builtin_ctz(m); __m512& s = sum[behind >> p & 1][p]; s = _mm512_fmadd_ps(_mm512_mask_mov_ps(look, 1 << DEPTH, _mm512_set1_ps(d[p])), _mm512_set1_ps(w[p]), s); }
  }
  static void corners(const Frame& f, const Polygons& p, F16 (&v)[3][3]) {
    alignas(64) float r[16]; _mm512_store_ps(r, f.rows); for (int k = 0; k < 3; k++) { F16 x = F16::load(p.v[k][0]), y = F16::load(p.v[k][1]), z = F16::load(p.v[k][2]); for (int a = 0; a < 3; a++) v[k][a] = mad(x, r[a * 4], mad(y, r[a * 4 + 1], mad(z, r[a * 4 + 2], r[a * 4 + 3]))); }
  }
  // 16 flat triangles, given in X, Y, T, against every sample of the packet.
  void polygons(const F16 (&v)[3][3], M16 valid, bool two_sided, const Polygons* from, int frame) {
    F16 a[4], b[4], c[4], det = 0.f; a[3] = b[3] = c[3] = 0.f;
    for (int i = 0; i < 3; i++) {
      const F16 *p = v[(i + 1) % 3], *q = v[(i + 2) % 3];
      if constexpr (SUN) a[i] = p[1] - q[1], b[i] = q[0] - p[0], c[i] = p[0] * q[1] - q[0] * p[1], det = det + c[i];
      else a[i] = p[1] * q[2] - q[1] * p[2], b[i] = p[2] * q[0] - q[2] * p[0], c[i] = p[0] * q[1] - q[0] * p[1];
    }
    if constexpr (!SUN) det = mad(v[0][0], a[0], mad(v[0][1], b[0], v[0][2] * c[0]));
    M16 m = valid & (SUN || two_sided ? M16(det < 0.f) | M16(det > 0.f) : M16(det < 0.f)); if (!m) return;
    F16 inv = F16(1.f) / det;
    for (int i = 0; i < 3; i++) { a[i] = a[i] * inv; b[i] = b[i] * inv; c[i] = c[i] * inv; m &= mad(abs(a[i]), hx, mad(abs(b[i]), hy, c[i])) >= 0.f; F16 k = SUN ? v[i][2] : F16(1.f); a[3] = mad(a[i], k, a[3]); b[3] = mad(b[i], k, b[3]); c[3] = mad(c[i], k, c[3]); }
    m &= mad(abs(a[3]), hx, mad(abs(b[3]), hy, c[3])) > F16(SUN ? begin : covered); if (!m) return;
    alignas(64) float A[4][16], B[4][16], C[4][16]; for (int i = 0; i < 4; i++) a[i].store(A[i]), b[i].store(B[i]), c[i].store(C[i]);
    for (; m; m &= m - 1) {
      int k = __builtin_ctz(m); F16 e[4]; for (int i = 0; i < 4; i++) e[i] = mad(SUN ? px : PX, A[i][k], mad(SUN ? py : PY, B[i][k], C[i][k])); int id = -1;
      for (int s = 0; s < 4; s++) {
        const float ox = SAMPLE[s][0] * (SUN ? pixel : 1), oy = SAMPLE[s][1] * (SUN ? pixel : 1); auto on = [&](int i) { return e[i] + F16(A[i][k] * ox + B[i][k] * oy); };
        M16 h = (on(0) >= 0.f) & (on(1) >= 0.f) & (on(2) >= 0.f); F16 z = on(3);
        if constexpr (SUN) blocked[s] |= h & (z > start) & (z < stop);
        else if (M16 w = h & (z > near[s])) { if (id < 0) id = note(from, k, frame); near[s] = pick(w, z, near[s]); who[s] = pick(w, I16(id), who[s]); }
      }
    }
  }
  int note(const Polygons* p, int k, int frame) {
    bool land = frames[frame].tree->ground; if (land) for (int i = hit_count - 1; i >= 0; i--) if (hits[i].ground && hits[i].frame == frame) return i;
    if (hit_count == HITS) return HITS - 1;
    if (land) hits[hit_count] = {nullptr, {}, 1, frame, true}; else hits[hit_count] = {frames[frame].tree->materials[p->look[k]].v, {p->normal[0][k], p->normal[1][k], p->normal[2][k]}, p->open[k], frame, false};
    return hit_count++;
  }
  void ground(int frame, uint32_t number) {
    const Frame& f = frames[frame]; const Ground& g = *f.tree->ground; const Corners& c = g.leaves[number]; alignas(64) float r[16]; _mm512_store_ps(r, f.rows); F16 lo[3], hi[3];
    F16 x0 = F16::load(c.v[0]), x1 = F16::load(c.v[0] + 16), y0 = F16::load(c.v[1]), y1 = F16::load(c.v[1] + 16), z0 = F16::load(c.v[2]), z1 = F16::load(c.v[2] + 16);
    for (int a = 0; a < 3; a++) lo[a] = mad(x0, r[a * 4], mad(y0, r[a * 4 + 1], mad(z0, r[a * 4 + 2], r[a * 4 + 3]))), hi[a] = mad(x1, r[a * 4], mad(y1, r[a * 4 + 1], mad(z1, r[a * 4 + 2], r[a * 4 + 3])));
    struct Order { I16 at[2][3]; Order() { alignas(64) int q[2][3][16]; for (int s = 0; s < 16; s++) { int o = s / 4 * 5 + s % 4, t[6] = {o, o + 1, o + 6, o, o + 6, o + 5}; for (int k = 0; k < 6; k++) q[k / 3][k % 3][s] = t[k]; } for (int h = 0; h < 2; h++) for (int k = 0; k < 3; k++) at[h][k] = I16::load(q[h][k]); } }; static const Order order;
    for (int h = 0; h < 2; h++) { F16 v[3][3]; for (int k = 0; k < 3; k++) for (int a = 0; a < 3; a++) v[k][a] = _mm512_permutex2var_ps(lo[a].v, order.at[h][k].v, hi[a].v); polygons(v, 0xffff, false, nullptr, frame); }
    if (SUN || !g.grassy || g.grass[number] <= 8 || frame_count >= FRAMES) return;
    // A square of meadow stands on this brick: leaned by the wind, laid along the slope, lower far away until the ground's own colour takes over.
    if (finished()) return;
    auto at = [&](int i) { return F3{c.v[0][i], c.v[1][i], c.v[2][i]}; }; F3 m = (at(0) + at(4) + at(20) + at(24)) * 0.25f, u = (at(4) - at(0) + at(24) - at(20)) * (0.5f / GRASS_SIDE), w = (at(20) - at(0) + at(24) - at(4)) * (0.5f / GRASS_SIDE);
    float t = r[8] * m.x + r[9] * m.y + r[10] * m.z + r[11], fade = std::clamp((world->grass_until - t) / (world->grass_until - world->grass_from), 0.f, 1.f), high = g.grass[number] * 0.005f * fade; if (high < 0.04f) return;
    uint64_t chance = cw::mix(f.seed ^ number * 0x9e3779b97f4a7c15ull); for (unsigned k = chance >> 8 & 3; k; k--) { F3 o = u; u = w; w = o * -1; }
    const float* lean = f.wind ? f.wind->lean[number] : nullptr; float lx = lean ? lean[0] : 0, ly = lean ? lean[1] : 0, dry = 0.88f + 0.24f * float(chance >> 16 & 255) / 255, tint[3] = {dry, 0.95f + 0.05f * dry, dry}, q[12] = {u.x, w.x, lx * high, m.x, u.y, w.y, ly * high, m.y, u.z, w.z, high, m.z};
    Frame& n = frames[frame_count]; n = enter(f, q, meadow[chance & 3], 1, tint); parts++; node(frame_count++, 0);
  }
  const Tree* meadow[4] = {};
};
}  // namespace cw::vox
