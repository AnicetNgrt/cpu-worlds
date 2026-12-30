// Walks the tree of bricks with 16 packets of 16 rays at once, for the camera (rays from one point) and for the sun (parallel rays).
// Every step down keeps a mask of the packets that still care, so one instruction drops what is beside or behind.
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
struct alignas(64) Dots { float t[16], share[16]; int look[16]; float open[16]; };  // what filtered bricks cover of a pixel, nearest first; solid ones have ~look; open: what is still open behind each
struct Entry { float t; uint32_t child; int frame, frames; M16 who; };
inline constexpr float SAMPLE[4][2] = {{-0.125f, -0.375f}, {0.375f, -0.125f}, {-0.375f, 0.125f}, {0.125f, 0.375f}};
inline const F16 PX = _mm512_setr_ps(-1.5f, -.5f, .5f, 1.5f, -1.5f, -.5f, .5f, 1.5f, -1.5f, -.5f, .5f, 1.5f, -1.5f, -.5f, .5f, 1.5f), PY = _mm512_setr_ps(-1.5f, -1.5f, -1.5f, -1.5f, -.5f, -.5f, -.5f, -.5f, .5f, .5f, .5f, .5f, 1.5f, 1.5f, 1.5f, 1.5f);
inline constexpr float FULL = 0.04f;  // a pixel with less than this still open is done; what covers it takes the rest
inline constexpr int LAND = 1 << 20;  // sample numbers from here on mean ground, by root

template <bool SUN> struct Walk {
  static constexpr int FRAMES = 4096, STACK = 8192, SEEN = 32768;
  const World* world = nullptr; const Meadow* meadow = nullptr; Frame frames[FRAMES]; Entry stack[STACK]; int frame_count = 0, depth = 0; long bricks = 0, parts = 0, sets = 0, flats = 0, stamps = 0, dots = 0, lost = 0;
  float pixel = 1, limit = 1;                 // camera: size of a pixel at distance 1. sun: size of a point's footprint. limit: bricks below this many pixels are filtered
  float hx = 8, hy = 8; F16 cx, cy, wx, wy;   // the block's half size; each packet's middle and half size
  // Camera: 4 x 4 packets of 4 x 4 pixels. All arrays are packet by packet.
  alignas(64) float near[4][256]; int who[4][256]; float left[256], first[256], deep[256], bar[256]; __m512 sum[2][256]; F16 covered; int many[256];  // bar, covered: 1 / distance behind which a pixel, a packet sees nothing
  __m512 seen[SEEN]; Dots dot[256]; int seen_count = 0;           // looks of what was drawn; many: dots of each pixel
  // Sun: up to 16 packets of 16 points.
  F16 px[16], py[16], start[16], open[16]; M16 blocked[4][16], want[16]; F16 begin; float begins = 0, stop = 1e30f; M16 alive = 0xffff;

  void camera_begin() {
    memset(near, 0, sizeof near); memset(who, -1, sizeof who); memset(sum, 0, sizeof sum); for (int i = 0; i < 256; i += 16) F16(1.f).store(left + i), F16(1e30f).store(first + i), F16(0.f).store(deep + i), F16(0.f).store(bar + i); memset(many, 0, sizeof many); covered = 0.f; seen_count = frame_count = depth = 0; hx = hy = 8; alive = 0xffff;
    cx = PX * 4.f; cy = PY * 4.f; wx = wy = 2.f;
  }
  // Points are in packets [0, count): px, py, start and want are set. Finds the bounds.
  void sun_begin(int count) {
    frame_count = depth = 0; alive = M16((1u << count) - 1); alignas(64) float q[5][16] = {}; float ax = 1e30f, bx = -1e30f, ay = 1e30f, by = -1e30f; begins = 1e30f; const float half = pixel * 0.5f;
    for (int i = 0; i < count; i++) {
      M16 w = want[i]; auto lo = [&](F16 v) { return _mm512_mask_reduce_min_ps(w, v.v); }; auto hi = [&](F16 v) { return _mm512_mask_reduce_max_ps(w, v.v); }; float x0 = lo(px[i]) - half, x1 = hi(px[i]) + half, y0 = lo(py[i]) - half, y1 = hi(py[i]) + half;
      q[0][i] = (x0 + x1) / 2; q[1][i] = (y0 + y1) / 2; q[2][i] = (x1 - x0) / 2; q[3][i] = (y1 - y0) / 2; q[4][i] = lo(start[i]); ax = std::min(ax, x0); bx = std::max(bx, x1); ay = std::min(ay, y0); by = std::max(by, y1); begins = std::min(begins, q[4][i]); open[i] = 1.f; for (auto& b : blocked) b[i] = M16(~w);
    }
    cx = F16::load(q[0]); cy = F16::load(q[1]); wx = F16::load(q[2]); wy = F16::load(q[3]); begin = F16::load(q[4]); hx = std::max(-ax, bx); hy = std::max(-ay, by);
  }
  void first_frame(F3 u, F3 v, F3 d, float mx, float my) {  // the sun's axes, with the block's middle at mx, my
    Frame& f = frames[frame_count++]; f.rows = _mm512_setr_ps(u.x, u.y, u.z, -mx, v.x, v.y, v.z, -my, d.x, d.y, d.z, 0, 0, 0, 0, 0); f.turn[0] = f.turn[1] = f.turn[2] = _mm_setzero_ps(); f.tint = _mm512_set1_ps(1); f.tree = &world->tree; f.wind = nullptr; f.scale = 1; f.seed = 0; f.root = 0;
  }
  void settle(int s) {  // after packet s changed
    if constexpr (SUN) { if (M16((open[s] < FULL) | (blocked[0][s] & blocked[1][s] & blocked[2][s] & blocked[3][s])) == 0xffff) alive &= ~(1u << s); }
    else { int o = s * 16; F16 b = min(min(F16::load(near[0] + o), F16::load(near[1] + o)), min(F16::load(near[2] + o), F16::load(near[3] + o))); b = pick(F16::load(left + o) < FULL, max(b, F16::load(deep + o)), b); b.store(bar + o); float c = _mm512_reduce_min_ps(b.v); covered = _mm512_mask_mov_ps(covered.v, M16(1u << s), _mm512_set1_ps(c)); }
  }
  void run() {
    while (depth && alive) {
      Entry e = stack[--depth]; frame_count = e.frames; e.who &= alive; if constexpr (!SUN) e.who &= covered * e.t <= 1.f; if (!e.who) continue;
      const Frame& f = frames[e.frame]; uint32_t number = e.child & NUMBER;
      switch (e.child >> 29) {
        case INNER: node(e.frame, number, e.who); break;
        case GROUND: ground(e.frame, number, e.who); break;
        case INSTANCE: {
          if (frame_count >= FRAMES) { lost++; break; } const Instance& in = f.tree->instances[number]; float m[12]; const float* use = in.m;
          if (f.wind) { memcpy(m, in.m, sizeof m); const Wind& w = *f.wind; int i = std::clamp(int((m[3] / w.side + 0.5f) * w.n), 0, w.n - 1), j = std::clamp(int((m[7] / w.side + 0.5f) * w.n), 0, w.n - 1); const float* a = w.lean[j * w.n + i]; m[2] += a[0] * 0.18f * m[10]; m[6] += a[1] * 0.18f * m[10]; use = m; }
          Frame& g = frames[frame_count]; g = enter(f, use, in.tree, in.scale, in.tint);
          if (f.tree == &world->tree) { g.wind = world->winds[number].n ? &world->winds[number] : nullptr; g.seed = world->seeds[number]; g.root = int(number); g.tint = _mm512_mask_mul_ps(g.tint, 0x7000, g.tint, _mm512_set1_ps(world->glow[number])); }
          parts++; node(frame_count++, 0, e.who); break;
        }
      }
    }
  }
  void node(int frame, uint32_t index, M16 from) {
    const Frame& f = frames[frame]; const Node& n = f.tree->nodes[index]; alignas(64) float r[16]; _mm512_store_ps(r, f.rows); bricks++;
    const F16 mx = F16::load(n.c[0]), my = F16::load(n.c[1]), mz = F16::load(n.c[2]), ex = F16::load(n.e[0]), ey = F16::load(n.e[1]), ez = F16::load(n.e[2]);
    auto middle = [&](int k) { return mad(mx, r[k], mad(my, r[k + 1], mad(mz, r[k + 2], r[k + 3]))); }; auto half = [&](int k) { return mad(ex, std::fabs(r[k]), mad(ey, std::fabs(r[k + 1]), ez * std::fabs(r[k + 2]))); };
    F16 X = middle(0), Y = middle(4), T = middle(8), EX = half(0), EY = half(4), ET = half(8), far = T + ET, close = max(T - ET, 0.f); I16 child = I16::load(n.child); M16 in = _mm512_test_epi32_mask(child.v, child.v);
    if constexpr (SUN) in &= (abs(X) <= EX + hx) & (abs(Y) <= EY + hy) & (far > begins) & (close < stop); else in &= (abs(X) <= mad(far, hx, EX)) & (abs(Y) <= mad(far, hy, EY)) & (far > 0.f);
    if (!in) return;
    const F16 most = limit * f.tree->soft * pixel / f.scale;
    M16 small = in & (SUN ? F16::load(n.size) < most : F16::load(n.size) < most * close);
    if (small) filter(f, n, index, small, from, X, Y, T, EX, EY, close, r);
    in &= ~small; if (!in) return;
    if (M16 flat = in & (I16(_mm512_srli_epi32(child.v, 29)) == I16(POLYGONS))) { const Polygons& p = f.tree->polygons[n.child[__builtin_ctz(flat)] & NUMBER]; F16 v[4][3]; corners(f, p, v); polygons<4>(v, flat, p.two_sided, &p, frame, from); in &= ~flat; if (!in) return; }
    alignas(64) float qx[16], qy[16], qt[16], qw[16], qh[16], qd[16], t[16]; X.store(qx); Y.store(qy); T.store(qt); EX.store(qw); EY.store(qh); ET.store(qd); close.store(t);
    uint64_t key[16]; M16 care[16]; int count = 0;
    for (; in; in &= in - 1) {
      int i = __builtin_ctz(in); M16 c = from;
      if constexpr (SUN) c &= (abs(cx - qx[i]) <= wx + qw[i]) & (abs(cy - qy[i]) <= wy + qh[i]) & (begin < F16(qt[i] + qd[i]));
      else { F16 l = cx - wx, h = cx + wx, u = cy - wy, d = cy + wy; F16 T1 = qt[i], D = qd[i]; c &= (l * T1 - abs(l) * D <= F16(qx[i] + qw[i])) & (mad(h, T1, abs(h) * D) >= F16(qx[i] - qw[i])) & (u * T1 - abs(u) * D <= F16(qy[i] + qh[i])) & (mad(d, T1, abs(d) * D) >= F16(qy[i] - qh[i])) & (covered * t[i] <= 1.f); }
      if (!c) continue; care[i] = c; uint32_t b; memcpy(&b, &t[i], 4); uint64_t k = uint64_t(b) << 32 | uint32_t(i); int j = count++; while (j > 0 && key[j - 1] < k) key[j] = key[j - 1], j--; key[j] = k;
    }
    if (depth + count > STACK) { lost++; return; }
    for (int k = 0; k < count; k++) { int i = int(key[k] & 15); stack[depth++] = {t[i], n.child[i], frame, frame_count, care[i]}; }  // the nearest on top
  }
  // Bricks smaller than a pixel: the share of each pixel their box covers, times how full the box is.
  void filter(const Frame& f, const Node& n, uint32_t index, M16 small, M16 from, F16 X, F16 Y, F16 T, F16 EX, F16 EY, F16 close, const float* r) {
    F16 inv = SUN ? F16(1 / pixel) : F16(1.f) / T, x = X * inv, y = Y * inv, w = max(EX * inv, 1e-4f), h = max(EY * inv, 1e-4f);
    auto cross = [&](int a, int b) { return std::fabs(r[a] * r[4 + b] - r[b] * r[4 + a]); };
    F16 area = mad(F16::load(n.a[0]), cross(1, 2), mad(F16::load(n.a[1]), cross(2, 0), F16::load(n.a[2]) * cross(0, 1))) * inv * inv, full = min(area / (w * h * 4.f), 1.f);
    alignas(64) float x0[16], x1[16], y0[16], y1[16], qf[16], qt[16], qx[16], qy[16], qw[16], qh[16]; full.store(qf); T.store(qt); uint64_t key[16]; int count = 0; (x - w).store(x0); (x + w).store(x1); (y - h).store(y0); (y + h).store(y1);
    if constexpr (SUN) {
      X.store(qx); Y.store(qy); EX.store(qw); EY.store(qh); const float g = 1 / pixel;
      for (; small; small &= small - 1) {
        int i = __builtin_ctz(small); M16 c = from & (abs(cx - qx[i]) <= wx + qw[i]) & (abs(cy - qy[i]) <= wy + qh[i]) & (begin < F16(qt[i]));
        for (; c; c &= c - 1) { int s = __builtin_ctz(c); F16 u = px[s] * g, v = py[s] * g, a = max(min(F16(x1[i]), u + 0.5f) - max(F16(x0[i]), u - 0.5f), 0.f), b = max(min(F16(y1[i]), v + 0.5f) - max(F16(y0[i]), v - 0.5f), 0.f), share = pick(start[s] < F16(qt[i]), a * b * qf[i], 0.f); open[s] = n.child[i] & SOLID ? max(open[s] - share, 0.f) : open[s] * (F16(1.f) - share); settle(s); }
      }
    } else {
      alignas(64) float t[16]; close.store(t); for (M16 m = small; m; m &= m - 1) { int i = __builtin_ctz(m); uint32_t b; memcpy(&b, &t[i], 4); uint64_t k = uint64_t(b) << 32 | uint32_t(i); int j = count++; while (j > 0 && key[j - 1] > k) key[j] = key[j - 1], j--; key[j] = k; }
      uint32_t touched = 0; alignas(64) float cov[16]; covered.store(cov);
      for (int k = 0; k < count; k++) {
        int i = int(key[k] & 15), ax = std::max(0, int(x0[i] + 8)), bx = std::min(15, int(std::floor(x1[i] + 8))), ay = std::max(0, int(y0[i] + 8)), by = std::min(15, int(std::floor(y1[i] + 8))), look = -1; const float z = 1 / qt[i]; const bool solid = n.child[i] & SOLID;
        if (ax > bx || ay > by || z <= std::min({cov[ay / 4 * 4 + ax / 4], cov[ay / 4 * 4 + bx / 4], cov[by / 4 * 4 + ax / 4], cov[by / 4 * 4 + bx / 4]})) continue;
        for (int v = ay / 4; v <= by / 4; v++) for (int u = ax / 4; u <= bx / 4; u++) {  // the packets it touches
          const int q = v * 4 + u, c0 = std::max(ax - u * 4, 0), c1 = std::min(bx - u * 4, 3), r0 = std::max(ay - v * 4, 0), r1 = std::min(by - v * 4, 3);
          for (M16 m = M16(((2u << c1) - (1u << c0)) * 0x1111) & M16((16u << r1 * 4) - (1u << r0 * 4)) & (F16::load(bar + q * 16) < z); m; m &= m - 1) {
            const int l = __builtin_ctz(m), p = q * 16 + l; const float a = float(u * 4 + l % 4 - 8), b = float(v * 4 + l / 4 - 8), share = (std::min(y1[i], b + 1) - std::max(y0[i], b)) * (std::min(x1[i], a + 1) - std::max(x0[i], a)) * qf[i]; if (share < 0.002f) continue;
            if (look < 0) { if (seen_count == SEEN) { lost++; seen_count--; } look = seen_count++; seen[look] = shown(f, &f.tree->looks[index * 16 + i].v[0]); }
            cover(p, qt[i], z, share, look, solid, touched);
          }
        }
      }
      for (; touched; touched &= touched - 1) settle(__builtin_ctz(touched));
    }
  }
  static inline const std::vector<uint8_t> PLACE = [] { std::vector<uint8_t> v(256); for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) v[y * 16 + x] = uint8_t((y / 4 * 4 + x / 4) * 16 + y % 4 * 4 + x % 4); return v; }();
  // Something filtered covers a share of pixel p. Kept until everything is known; what covers all of the pixel counts as a surface.
  void cover(int p, float t, float z, float share, int look, bool solid, uint32_t& touched) {
    dots++; touched |= 1u << (p >> 4); if (share > 0.97f) { for (int q = 0; q < 4; q++) if (near[q][p] < z) near[q][p] = z, who[q][p] = look; bar[p] = std::max(bar[p], z); return; }
    Dots& d = dot[p]; int n = many[p], look2 = solid ? ~look : look; const __m512 ts = _mm512_load_ps(d.t); const M16 have = M16((1u << n) - 1); const int at = __builtin_popcount(have & _mm512_cmp_ps_mask(ts, _mm512_set1_ps(t), _CMP_LE_OQ));
    if (at == 16) { d.share[15] = 1 - (1 - d.share[15]) * (1 - share); at_end(p, 15, 16); return; }
    if (n == 16) { d.share[14] = 1 - (1 - d.share[14]) * (1 - d.share[15]); n = 15; }
    const M16 room = M16(~(1u << at)); _mm512_store_ps(d.t, _mm512_mask_expand_ps(_mm512_set1_ps(t), room, ts)); _mm512_store_ps(d.share, _mm512_mask_expand_ps(_mm512_set1_ps(share), room, _mm512_load_ps(d.share))); _mm512_store_si512(d.look, _mm512_mask_expand_epi32(_mm512_set1_epi32(look2), room, _mm512_load_si512(d.look)));
    at_end(p, at, n + 1);
  }
  void at_end(int p, int from, int n) {  // dots from `from` on changed: what is open behind them, and where the pixel is full
    Dots& d = dot[p]; float open = from ? d.open[from - 1] : 1; for (int k = from; k < n; k++) { open = d.look[k] < 0 ? std::max(0.f, open - d.share[k]) : open * (1 - d.share[k]); d.open[k] = open; if (open < FULL) { n = k + 1; deep[p] = 1 / d.t[k]; bar[p] = std::max(bar[p], deep[p]); } }
    many[p] = n; left[p] = open;
  }
  // Joins what covers a pixel, nearest first.
  void blend(int p) {
    float best = std::max({near[0][p], near[1][p], near[2][p], near[3][p]}), open = 1; if (best > 0) first[p] = 1 / best; const Dots& d = dot[p]; const int n = many[p]; if (n) first[p] = std::min(first[p], d.t[0]);
    for (int k = 0; k < n && open > 0.004f; k++) {
      const float z = 1 / d.t[k], share = d.share[k] * 0.25f * ((near[0][p] < z) + (near[1][p] < z) + (near[2][p] < z) + (near[3][p] < z)), take = d.look[k] < 0 ? std::min(share, open) : share * open; if (take < 0.001f) continue;
      open -= take; add(p, take, d.t[k], seen[d.look[k] < 0 ? ~d.look[k] : d.look[k]]);
    }
    if (open > 0 && open < FULL && n) { for (auto& layer : sum) layer[p] = _mm512_mul_ps(layer[p], _mm512_set1_ps(1 / (1 - open))); open = 0; }
    left[p] = open; if (best <= 0 || open < 0.002f) return;
    for (int q = 0; q < 4; q++) {
      int id = who[q][p]; if (id < 0 || id >= LAND) continue; float z = near[q][p]; int m = 1; for (int e = q + 1; e < 4; e++) if (who[e][p] == id) m++, z += near[e][p], who[e][p] = -2;
      add(p, open * 0.25f * m, m / z, seen[id]);
    }
  }
  // A look in the planet's axes, tinted.
  static __m512 shown(const Frame& f, const float* look) {
    __m512 v = _mm512_load_ps(look); __m128 n = _mm512_extractf32x4_ps(v, 1), t = _mm_fmadd_ps(f.turn[0], _mm_permute_ps(n, 0x00), _mm_fmadd_ps(f.turn[1], _mm_permute_ps(n, 0x55), _mm_mul_ps(f.turn[2], _mm_permute_ps(n, 0xaa))));
    return _mm512_mask_mov_ps(_mm512_mul_ps(_mm512_insertf32x4(v, _mm_blend_ps(t, n, 8), 1), f.tint), 1 << WEIGHT, _mm512_set1_ps(1));
  }
  void add(int p, float weight, float t, __m512 look) {  // into the near or the far layer of a pixel
    __m512& s = sum[t > first[p] * 1.08f + 0.2f][p]; s = _mm512_fmadd_ps(_mm512_mask_mov_ps(look, 1 << DEPTH, _mm512_set1_ps(t)), _mm512_set1_ps(weight), s);
  }
  static void corners(const Frame& f, const Polygons& p, F16 (&v)[4][3]) {
    alignas(64) float r[16]; _mm512_store_ps(r, f.rows); for (int k = 0; k < 4; k++) { F16 x = F16::load(p.v[k][0]), y = F16::load(p.v[k][1]), z = F16::load(p.v[k][2]); for (int a = 0; a < 3; a++) v[k][a] = mad(x, r[a * 4], mad(y, r[a * 4 + 1], mad(z, r[a * 4 + 2], r[a * 4 + 3]))); }
  }
  // 16 flat pieces of E corners, given in X, Y, T, against every sample of the packets that care.
  template <int E> void polygons(const F16 (&v)[E][3], M16 m, M16 two_sided, const Polygons* from, int frame, M16 care) {
    sets++; F16 a[E + 1], b[E + 1], c[E + 1], u[3], w[3], n[3]; for (int k = 0; k < 3; k++) u[k] = v[1][k] - v[0][k], w[k] = v[2][k] - v[0][k];
    for (int k = 0; k < 3; k++) n[k] = u[(k + 1) % 3] * w[(k + 2) % 3] - u[(k + 2) % 3] * w[(k + 1) % 3];
    const F16 plane = mad(n[0], v[0][0], mad(n[1], v[0][1], n[2] * v[0][2])), face = SUN ? n[2] : plane; m &= (face < 0.f) | ((SUN ? M16(0xffff) : two_sided) & (face > 0.f)); if (!m) return;
    const __m512 flip = _mm512_and_ps(face.v, _mm512_set1_ps(-0.f)); const F16 inv = F16(1.f) / face;
    for (int i = 0; i < E; i++) {
      const F16 *p = v[i], *q = v[(i + 1) % E]; a[i] = SUN ? p[1] - q[1] : p[1] * q[2] - q[1] * p[2]; b[i] = SUN ? q[0] - p[0] : p[2] * q[0] - q[2] * p[0]; c[i] = p[0] * q[1] - q[0] * p[1];
      a[i] = _mm512_xor_ps(a[i].v, flip); b[i] = _mm512_xor_ps(b[i].v, flip); c[i] = _mm512_xor_ps(c[i].v, flip); m &= mad(abs(a[i]), hx, mad(abs(b[i]), hy, c[i])) >= 0.f;
    }
    if constexpr (SUN) a[E] = -n[0] * inv, b[E] = -n[1] * inv, c[E] = plane * inv; else a[E] = n[0] * inv, b[E] = n[1] * inv, c[E] = n[2] * inv;
    m &= mad(abs(a[E]), hx, mad(abs(b[E]), hy, c[E])) > F16(SUN ? begins : 0.f); if (!m) return;
    alignas(64) float A[E + 1][16], B[E + 1][16], C[E + 1][16]; for (int i = 0; i <= E; i++) a[i].store(A[i]), b[i].store(B[i]), c[i].store(C[i]);
    uint32_t touched = 0;
    for (; m; m &= m - 1) {
      int k = __builtin_ctz(m), id = -1; F16 at[E + 1]; M16 in = care & alive;
      for (int i = 0; i <= E; i++) { at[i] = mad(cx, A[i][k], mad(cy, B[i][k], C[i][k])); F16 most = mad(wx, std::fabs(A[i][k]), mad(wy, std::fabs(B[i][k]), at[i])); in &= i < E ? most >= 0.f : SUN ? most > begin : most > covered; }
      flats++; stamps += __builtin_popcount(in); if (!in) continue; alignas(64) float mid[E + 1][16]; if constexpr (!SUN) for (int i = 0; i <= E; i++) at[i].store(mid[i]);
      for (; in; in &= in - 1) {
        int s = __builtin_ctz(in); F16 e[E + 1]; for (int i = 0; i <= E; i++) e[i] = SUN ? mad(px[s], A[i][k], mad(py[s], B[i][k], C[i][k])) : mad(PX, A[i][k], mad(PY, B[i][k], mid[i][s]));
        for (int q = 0; q < 4; q++) {
          const float ox = SAMPLE[q][0] * (SUN ? pixel : 1), oy = SAMPLE[q][1] * (SUN ? pixel : 1); auto on = [&](int i) { return e[i] + F16(A[i][k] * ox + B[i][k] * oy); }; F16 edge = min(min(on(0), on(1)), on(2)); if constexpr (E == 4) edge = min(edge, on(3)); M16 h = edge >= 0.f; if (!h) continue; F16 z = on(E);
          if constexpr (SUN) { h &= (z > start[s]) & (z < stop); blocked[q][s] |= h; if (h) touched |= 1u << s; }
          else if ((h &= z > F16::load(near[q] + s * 16))) { if (id < 0) id = note(from, k, frame); _mm512_mask_store_ps(near[q] + s * 16, h, z.v); _mm512_mask_store_epi32(who[q] + s * 16, h, _mm512_set1_epi32(id)); touched |= 1u << s; }
        }
      }
    }
    for (; touched; touched &= touched - 1) settle(__builtin_ctz(touched));
  }
  int note(const Polygons* p, int k, int frame) {
    const Frame& f = frames[frame]; if (f.tree->ground) return LAND + f.root; if (seen_count == SEEN) { lost++; return SEEN - 1; }
    alignas(64) float look[16]; memcpy(look, f.tree->materials[p->look[k]].v, 64); for (int e = 0; e < 3; e++) look[NORMAL + e] = p->normal[e][k]; look[OPEN] = p->open[k]; seen[seen_count] = shown(f, look); return seen_count++;
  }
  void ground(int frame, uint32_t number, M16 care) {
    const Frame& f = frames[frame]; const Ground& g = *f.tree->ground; const Corners& c = g.leaves[number]; alignas(64) float r[16]; _mm512_store_ps(r, f.rows); F16 lo[3], hi[3];
    F16 x0 = F16::load(c.v[0]), x1 = F16::load(c.v[0] + 16), y0 = F16::load(c.v[1]), y1 = F16::load(c.v[1] + 16), z0 = F16::load(c.v[2]), z1 = F16::load(c.v[2] + 16);
    for (int a = 0; a < 3; a++) lo[a] = mad(x0, r[a * 4], mad(y0, r[a * 4 + 1], mad(z0, r[a * 4 + 2], r[a * 4 + 3]))), hi[a] = mad(x1, r[a * 4], mad(y1, r[a * 4 + 1], mad(z1, r[a * 4 + 2], r[a * 4 + 3])));
    struct Order { I16 at[2][3]; Order() { alignas(64) int q[2][3][16]; for (int s = 0; s < 16; s++) { int o = s / 4 * 5 + s % 4, t[6] = {o, o + 1, o + 6, o, o + 6, o + 5}; for (int k = 0; k < 6; k++) q[k / 3][k % 3][s] = t[k]; } for (int h = 0; h < 2; h++) for (int k = 0; k < 3; k++) at[h][k] = I16::load(q[h][k]); } }; static const Order order;
    for (int h = 0; h < 2; h++) { F16 v[3][3]; for (int k = 0; k < 3; k++) for (int a = 0; a < 3; a++) v[k][a] = _mm512_permutex2var_ps(lo[a].v, order.at[h][k].v, hi[a].v); polygons<3>(v, 0xffff, 0, nullptr, frame, care); }
    if (SUN || !g.grassy || g.grass[number] <= 8 || !(care & alive)) return;
    // A square of meadow stands on this brick: leaned by the wind, laid along the slope, lower far away until the ground's own colour takes over.
    auto at = [&](int i) { return F3{c.v[0][i], c.v[1][i], c.v[2][i]}; }; F3 m = (at(0) + at(4) + at(20) + at(24)) * 0.25f, u = (at(4) - at(0) + at(24) - at(20)) * (0.5f / GRASS_SIDE), w = (at(20) - at(0) + at(24) - at(4)) * (0.5f / GRASS_SIDE);
    float t = r[8] * m.x + r[9] * m.y + r[10] * m.z + r[11], fade = std::clamp((world->grass_until - t) / (world->grass_until - world->grass_from), 0.f, 1.f), high = g.grass[number] * 0.005f * fade; if (high < 0.04f) return;
    uint64_t chance = cw::mix(f.seed ^ number * 0x9e3779b97f4a7c15ull); for (unsigned k = chance >> 8 & 3; k; k--) { F3 o = u; u = w; w = o * -1; }
    const float* lean = f.wind ? f.wind->lean[number] : nullptr; float lx = lean ? lean[0] : 0, ly = lean ? lean[1] : 0, dry = 0.85f + 0.3f * float(chance >> 16 & 255) / 255, tint[3] = {dry, 0.95f + 0.05f * dry, dry}, q[12] = {u.x, w.x, lx, m.x, u.y, w.y, ly, m.y, u.z, w.z, 1, m.z};
    parts++; blades(enter(f, q, f.tree, 1, tint), meadow[chance & 3], high, std::max(t - 1.2f, 0.05f), care);
  }
  // Blades of grass as curves that grow thinner to the tip, with the exact share of each pixel they cover. Far away there are fewer and wider ones,
  // and the last ones shrink to nothing, so nobody sees them go.
  void blades(const Frame& f, const Meadow& g, float grown, float t, M16 care) {
    alignas(64) float r[16]; _mm512_store_ps(r, f.rows); const float fat = std::max(1.f, pixel * t * 0.55f / 0.0048f), count = Meadow::BLADES / fat; const int parts = t < 3 ? 5 : t < 8 ? 3 : 2, last = std::min(Meadow::BLADES, int(count) + 1); uint32_t touched = 0;
    for (int from = 0; from < last; from += 16) {
      const F16 bx = F16::load(g.x + from), by = F16::load(g.y + from), high = F16::load(g.high + from) * grown, ex = F16::load(g.bend_x + from) * grown, ey = F16::load(g.bend_y + from) * grown; F16 X[6], Y[6], Z[6], lx = 1e30f, hx2 = -1e30f, ly = 1e30f, hy2 = -1e30f; M16 in = 0xffff;
      for (int k = 0; k <= parts; k++) {  // points along the curve on the picture
        const float q = float(k) / parts; F16 px = mad(ex, q * q, bx), py = mad(ey, q * q, by), pz = high * (q * (1.25f - 0.25f * q)) - 0.02f; auto on = [&](int o) { return mad(px, r[o], mad(py, r[o + 1], mad(pz, r[o + 2], r[o + 3]))); };
        F16 T = on(8); in &= T > 0.06f; Z[k] = F16(1.f) / T; X[k] = on(0) * Z[k]; Y[k] = on(4) * Z[k]; lx = min(lx, X[k]); hx2 = max(hx2, X[k]); ly = min(ly, Y[k]); hy2 = max(hy2, Y[k]);
      }
      const F16 side = abs(mad(F16::load(g.side_x + from), r[0], F16::load(g.side_y + from) * r[1])) * pixel, rank = clamp((F16(count) - to_float(STEPS) - float(from)) * (6 / count), 0.f, 1.f), half = F16::load(g.wide + from) * (mad(side, 0.65f, 0.35f) * rank) * (fat / pixel), reach = half * max(Z[0], Z[parts]) + 0.5f;
      in &= (lx - reach < 8.f) & (hx2 + reach > -8.f) & (ly - 0.5f < 8.f) & (hy2 + 0.5f > -8.f) & (half > 0.f); if (!in) continue;
      alignas(64) float qx[6][16], qy[6][16], qz[6][16], qh[16]; for (int k = 0; k <= parts; k++) X[k].store(qx[k]), Y[k].store(qy[k]), Z[k].store(qz[k]); half.store(qh);
      for (; in; in &= in - 1) {
        const int i = __builtin_ctz(in); flats++; const __m512 look = blade_look(f, g, from + i);
        for (int k = parts - 1; k >= 0; k--) {
          float x0 = qx[k][i], y0 = qy[k][i], x1 = qx[k + 1][i], y1 = qy[k + 1][i]; const bool wide = std::fabs(x1 - x0) > std::fabs(y1 - y0); if (wide) std::swap(x0, y0), std::swap(x1, y1);  // steps go along the longer way
          float d = y1 - y0; if (std::fabs(d) < 1e-3f) continue; const float slope = (x1 - x0) / d, stretch = std::sqrt(1 + slope * slope), top = std::min(y0, y1) + 8, end = std::max(y0, y1) + 8;
          for (int row = std::max(0, int(std::floor(top))), stop_row = std::min(15, int(std::floor(end))); row <= stop_row; row++) {
            const float a = std::max(top, float(row)), b = std::min(end, row + 1.f), y = (a + b) * 0.5f - 8, along = (y - y0) / d, q = (k + along) / parts, z = qz[k][i] + (qz[k + 1][i] - qz[k][i]) * along, w = qh[i] * z * stretch * (1 - q * q * 0.95f), x = x0 + slope * (y - y0) + 8;
            const int l = std::max(0, int(std::floor(x - w))), h = std::min(15, int(std::floor(x + w))); if (l > h) continue; int id = -1;
            for (int c = l; c <= h; c++) {
              const int p = PLACE[wide ? c * 16 + row : row * 16 + c]; const float share = (std::min(x + w, c + 1.f) - std::max(x - w, float(c))) * (b - a); if (!(care >> (p >> 4) & 1) || share < 0.01f || z <= bar[p]) continue;
              if (id < 0) { if (seen_count == SEEN) { lost++; seen_count--; } id = seen_count++; seen[id] = _mm512_mask_mul_ps(look, 1 << OPEN | 1 << SUNNY, look, _mm512_set1_ps(0.12f + 0.88f * q * std::sqrt(q))); }
              cover(p, 1 / z, z, share, id, false, touched);
            }
          }
        }
      }
    }
    for (; touched; touched &= touched - 1) settle(__builtin_ctz(touched));
  }
  static __m512 blade_look(const Frame& f, const Meadow& g, int i) {  // looks up and a little to the side it bends to
    alignas(64) float v[16]; memcpy(v, g.looks[g.tint[i]].v, 64); F3 n = unit(F3{-g.side_y[i] * 0.7f, g.side_x[i] * 0.7f, 0.75f}); v[NORMAL] = n.x; v[NORMAL + 1] = n.y; v[NORMAL + 2] = n.z; v[OPEN] = 1; return shown(f, v);
  }
};
}  // namespace cw::vox
