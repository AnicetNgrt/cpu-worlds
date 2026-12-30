// Draws triangles into a square of 64 x 64 pixels with 16 samples each: nearest depth and identity only. One vector is one pixel.
// The camera uses scattered samples; shadow pages use the same code with an even 4 x 4 pattern, so there a "pixel" is 4 x 4 texels.
#pragma once
#include "../shared/core.hpp"
#include "../shared/simd.hpp"
namespace cw::tri {
inline constexpr int N = 64;
// Where we look from. View space: x right, y down, z forward, relative to the eye. w is larger when nearer: 1/z, or -z for parallel light.
struct Eye {
  V3 at{}; F3 right, down, ahead;
  float scale = 1;           // pixels per unit at distance 1 (or per metre for parallel light)
  bool parallel = false;
  F3 turn(F3 p) const { return {dot(right, p), dot(down, p), dot(ahead, p)}; }
};
inline constexpr float NEAR = 0.03f, NOTHING = -1e30f;
struct Arena {  // vertices of everything drawn into one square, in view space, with two free numbers each
  std::vector<float> x, y, z, u, v; int used = 0;
  float* at(std::vector<float>& a, int i) { return a.data() + i; }
  void need(int n) { if (size_t(used + n + 32) > x.size()) for (auto* a : {&x, &y, &z, &u, &v}) a->resize(std::max<size_t>(65536, (used + n + 32) * 2)); }
};
struct Square {
  alignas(64) float depth[N * N][16]; alignas(64) uint32_t id[N * N][16];
  float far[64]; uint64_t dirty = 0; F16 fx, fy; I16 ix, iy; int lo = 0, hi = 0;  // samples in pixels and in 1/256 pixel
  float cx = 0, cy = 0; const Eye* eye = nullptr; uint64_t drawn = 0; float firm = 1;             // cx, cy: where the view axis hits, from this square's corner. firm: what lies in the same plane does not flicker through
  void start(const Eye& e, float axis_x, float axis_y) {
    eye = &e; firm = e.parallel ? 1 : 1.000004f; cx = axis_x; cy = axis_y; drawn = 0; dirty = 0; F16 none = NOTHING; for (auto& d : depth) none.store(d); for (float& f : far) f = NOTHING;
    if (e.parallel) { ix = ((STEPS & I16(3)) << 6) + I16(32); iy = ((STEPS >> 2) << 6) + I16(32); lo = 32; hi = 224; }
    else { ix = _mm512_setr_epi32(136, 104, 72, 168, 40, 200, 88, 232, 120, 56, 184, 24, 216, 8, 152, 248); iy = (STEPS << 4) + I16(8); lo = 8; hi = 248; }
    fx = to_float(ix) * (1 / 256.f); fy = to_float(iy) * (1 / 256.f);
  }
  // True when everything at depth w or farther is hidden inside these pixels.
  bool hidden(int x0, int y0, int x1, int y1, float w) {
    for (int by = y0 >> 3; by <= y1 >> 3; by++) for (int bx = x0 >> 3; bx <= x1 >> 3; bx++) {
      int b = by * 8 + bx; if (dirty >> b & 1) refresh(b);
      if (far[b] < w) return false;
    }
    return true;
  }
  // Draws triangles whose vertices lie in the arena from `first`. Identity of triangle i is id0 + i. Corners are packed as a | b << 8 | c << 16.
  bool draw(const Arena& a, int first, int verts, const uint32_t* corners, int count, uint32_t id0, bool two_sided);
 private:
  void refresh(int b) {
    F16 m = 1e30f; for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) m = min(m, F16::load(depth[((b >> 3) * 8 + y) * N + (b & 7) * 8 + x]));
    far[b] = _mm512_reduce_min_ps(m.v); dirty &= ~(1ull << b);
  }
  void large(V3 a, V3 b, V3 c, uint32_t name, bool two_sided);
  void clipped(F3 a, F3 b, F3 c, uint32_t name, bool two_sided);
};
// A triangle that is big on the screen or reaches behind the eye: projected in 64 bits, drawn 8 x 8 pixels at a time.
inline void Square::clipped(F3 a, F3 b, F3 c, uint32_t name, bool two_sided) {
  V3 p[4]; int n = 0; F3 in[3] = {a, b, c}; double s = eye->scale;
  auto put = [&](double x, double y, double z) { p[n++] = eye->parallel ? V3{cx + s * x, cy + s * y, -z} : V3{cx + s * x / z, cy + s * y / z, 1 / z}; };
  for (int i = 0; i < 3; i++) {
    F3 q = in[i], r = in[(i + 1) % 3]; bool qi = eye->parallel || q.z >= NEAR, ri = eye->parallel || r.z >= NEAR;
    if (qi) put(q.x, q.y, q.z);
    if (qi != ri) { double t = (double(NEAR) - q.z) / (double(r.z) - q.z); put(q.x + t * (double(r.x) - q.x), q.y + t * (double(r.y) - q.y), NEAR); }
  }
  for (int i = 2; i < n; i++) large(p[0], p[i - 1], p[i], name, two_sided);
}
inline void Square::large(V3 p0, V3 p1, V3 p2, uint32_t name, bool two_sided) {
  std::swap(p1, p2); double area = (p1.x - p0.x) * (p2.y - p0.y) - (p1.y - p0.y) * (p2.x - p0.x);
  if (area < 0 && two_sided) std::swap(p1, p2), area = -area;
  if (!(area > 1e-9)) return;
  double lox = std::min({p0.x, p1.x, p2.x}), hix = std::max({p0.x, p1.x, p2.x}), loy = std::min({p0.y, p1.y, p2.y}), hiy = std::max({p0.y, p1.y, p2.y});
  if (hix <= 0 || hiy <= 0 || lox >= N || loy >= N) return;
  int bx0 = int(std::max(lox, 0.0)) >> 3, bx1 = int(std::min(hix, N - 1.0)) >> 3, by0 = int(std::max(loy, 0.0)) >> 3, by1 = int(std::min(hiy, N - 1.0)) >> 3;
  double A[3], B[3], C[3]; const V3* q[4] = {&p0, &p1, &p2, &p0};
  for (int i = 0; i < 3; i++) { A[i] = q[i]->y - q[i + 1]->y; B[i] = q[i + 1]->x - q[i]->x; C[i] = -(A[i] * q[i]->x + B[i] * q[i]->y); if (!(A[i] > 0 || (A[i] == 0 && B[i] > 0))) C[i] -= 1e-12 * (std::fabs(C[i]) + 1); }
  double inv = 1 / area, w1 = p1.z - p0.z, w2 = p2.z - p0.z, gx = (w1 * (p2.y - p0.y) - w2 * (p1.y - p0.y)) * inv, gy = (w2 * (p1.x - p0.x) - w1 * (p2.x - p0.x)) * inv, g0 = p0.z - gx * p0.x - gy * p0.y;
  F16 wlo = float(std::min({p0.z, p1.z, p2.z})), whi = float(std::max({p0.z, p1.z, p2.z})), dw = mad(fx, float(gx), fy * float(gy)); I16 me = int(name);
  for (int by = by0; by <= by1; by++) for (int bx = bx0; bx <= bx1; bx++) {
    double x = bx * 8, y = by * 8; bool full = true, out = false; float e0[3];
    for (int i = 0; i < 3; i++) { double e = A[i] * x + B[i] * y + C[i], l = e + std::min(A[i] * 8, 0.0) + std::min(B[i] * 8, 0.0), h = e + std::max(A[i] * 8, 0.0) + std::max(B[i] * 8, 0.0); e0[i] = float(e); out |= h < 0; full &= l >= 0; }
    if (out) continue;
    int b = by * 8 + bx; double w0 = g0 + gx * x + gy * y, top = std::min(w0 + std::max(gx * 8, 0.0) + std::max(gy * 8, 0.0), std::max({p0.z, p1.z, p2.z}));
    if (dirty >> b & 1) refresh(b);
    if (top <= far[b]) continue;
    F16 s[3]; if (!full) for (int i = 0; i < 3; i++) s[i] = mad(fx, float(A[i]), mad(fy, float(B[i]), e0[i]));
    uint64_t wrote = 0;
    for (int j = 0; j < 8; j++) for (int i = 0; i < 8; i++) {
      int k = (by * 8 + j) * N + bx * 8 + i; M16 in = 0xffff;
      if (!full) { for (int e = 0; e < 3; e++) in &= (s[e] + float(A[e] * i + B[e] * j)) >= 0.f; if (!in) continue; }
      F16 w = min(max(dw + float(w0 + gx * i + gy * j), wlo), whi);
      M16 m = _mm512_mask_cmp_ps_mask(in, w.v, (F16::load(depth[k]) * firm).v, _CMP_GT_OQ); if (!m) continue;
      _mm512_mask_store_ps(depth[k], m, w.v); _mm512_mask_store_epi32(id[k], m, me.v); wrote++;
    }
    if (wrote) dirty |= 1ull << b, drawn += wrote;
  }
}
inline bool Square::draw(const Arena& a, int first, int verts, const uint32_t* corners, int count, uint32_t id0, bool two_sided) {
  alignas(64) int sx[272], sy[272]; alignas(64) float sw[272]; const float *X = a.x.data() + first, *Y = a.y.data() + first, *Z = a.z.data() + first; uint64_t before = drawn;
  const F16 limit = 1e6f, bias = firm; float k = eye->scale * 256;
  for (int i = 0; i < verts; i += 16) {
    F16 x = F16::load(X + i), y = F16::load(Y + i), z = F16::load(Z + i), w = -z; M16 behind = 0;
    if (!eye->parallel) { behind = z < NEAR; w = F16(1.f) / max(z, NEAR); x = x * w; y = y * w; }
    x = pick(behind, limit * 64.f, min(max(mad(x, k, cx * 256), -limit), limit)); y = min(max(mad(y, k, cy * 256), -limit), limit);
    _mm512_store_si512(sx + i, _mm512_cvtps_epi32(x.v)); _mm512_store_si512(sy + i, _mm512_cvtps_epi32(y.v)); w.store(sw + i);
  }
  auto lo3 = [](I16 p, I16 q, I16 r) { return I16(_mm512_min_epi32(p.v, _mm512_min_epi32(q.v, r.v))); }; auto hi3 = [](I16 p, I16 q, I16 r) { return I16(_mm512_max_epi32(p.v, _mm512_max_epi32(q.v, r.v))); };
  for (int t = 0; t < count; t += 16) {
    M16 on = count - t >= 16 ? 0xffff : M16((1 << (count - t)) - 1);
    I16 c = I16::load(corners + t), i0 = c & I16(255), i2 = (c >> 8) & I16(255), i1 = (c >> 16) & I16(255);  // swapped: our y points down
    I16 x0 = gather(sx, i0), x1 = gather(sx, i1), x2 = gather(sx, i2), y0 = gather(sy, i0), y1 = gather(sy, i1), y2 = gather(sy, i2);
    I16 xl = lo3(x0, x1, x2), xh = hi3(x0, x1, x2), yl = lo3(y0, y1, y2), yh = hi3(y0, y1, y2);
    I16 px0 = _mm512_max_epi32(_mm512_srai_epi32((xl + I16(255 - hi)).v, 8), _mm512_setzero_si512()), px1 = _mm512_min_epi32(_mm512_srai_epi32((xh - I16(lo)).v, 8), _mm512_set1_epi32(N - 1));
    I16 py0 = _mm512_max_epi32(_mm512_srai_epi32((yl + I16(255 - hi)).v, 8), _mm512_setzero_si512()), py1 = _mm512_min_epi32(_mm512_srai_epi32((yh - I16(lo)).v, 8), _mm512_set1_epi32(N - 1));
    M16 big = (I16(100 * 256) < (xh - xl)) | (I16(100 * 256) < (yh - yl));
    M16 near = big; if (big) near &= (I16(20000000) < xh) | ((xl < I16(N * 256)) & (I16(-1) < xh) & (yl < I16(N * 256)) & (I16(-1) < yh));
    for (M16 m = near & on; m; m &= m - 1) {
      int i = __builtin_ctz(m); uint32_t q = corners[t + i]; int p[3] = {int(q & 255), int(q >> 8 & 255), int(q >> 16 & 255)};
      clipped({X[p[0]], Y[p[0]], Z[p[0]]}, {X[p[1]], Y[p[1]], Z[p[1]]}, {X[p[2]], Y[p[2]], Z[p[2]]}, id0 + t + i, two_sided);
    }
    M16 live = on & ~big & ~(px1 < px0) & ~(py1 < py0); if (!live) continue;
    I16 dx1 = x1 - x0, dy1 = y1 - y0, dx2 = x2 - x0, dy2 = y2 - y0, area = dx1 * dy2 - dx2 * dy1;
    M16 back = area < I16(0); F16 w0 = gather(sw, i0), w1 = gather(sw, i1), w2 = gather(sw, i2);
    if (two_sided) { auto swap = [&](auto& p, auto& q) { auto o = p; p = pick(back, q, p); q = pick(back, o, q); }; swap(x1, x2); swap(y1, y2); swap(dx1, dx2); swap(dy1, dy2); swap(w1, w2); area = I16(_mm512_abs_epi32(area.v)); } else live &= ~back;
    live &= ~(area == I16(0)); if (!live) continue;
    { I16 b0 = ((py0 >> 3) << 3) + (px0 >> 3), b1 = ((py1 >> 3) << 3) + (px1 >> 3); M16 one = live & (b0 == b1); F16 known = _mm512_mask_i32gather_ps(_mm512_set1_ps(NOTHING), one, b0.v, far, 4); live &= ~(one & (max(w0, max(w1, w2)) <= known)); if (!live) continue; }
    F16 inv = F16(1.f) / to_float(area), d1 = w1 - w0, d2 = w2 - w0, fx1 = to_float(dx1), fy1 = to_float(dy1), fx2 = to_float(dx2), fy2 = to_float(dy2), gx = (d1 * fy2 - d2 * fy1) * inv, gy = (d2 * fx1 - d1 * fx2) * inv;
    alignas(64) int A[3][16], B[3][16], C[3][16], X0[16], X1[16], Y0[16], Y1[16]; alignas(64) float GX[16], GY[16], G0[16], WL[16], WH[16], EM[3][16], IA[3][16];
    auto edge = [&](int e, I16 ax, I16 ay, I16 bx, I16 by) {
      I16 p = ay - by, q = bx - ax, r = p * ((px0 << 8) - ax) + q * ((py0 << 8) - ay); M16 owner = (I16(0) < p) | ((p == I16(0)) & (I16(0) < q)); r = r - pick(owner, I16(0), I16(1));
      p.store(A[e]); q.store(B[e]); r.store(C[e]);
      to_float(r + I16(_mm512_max_epi32((p * I16(lo)).v, (p * I16(hi)).v)) + I16(_mm512_max_epi32((q * I16(lo)).v, (q * I16(hi)).v))).store(EM[e]); (F16(-1 / 256.f) / to_float(p)).store(IA[e]);
    };
    edge(0, x0, y0, x1, y1); edge(1, x1, y1, x2, y2); edge(2, x2, y2, x0, y0);
    px0.store(X0); px1.store(X1); py0.store(Y0); py1.store(Y1); gx.store(GX); gy.store(GY); mad(gx, to_float((px0 << 8) - x0), mad(gy, to_float((py0 << 8) - y0), w0)).store(G0);
    min(w0, min(w1, w2)).store(WL); max(w0, max(w1, w2)).store(WH);
    for (M16 m = live; m; m &= m - 1) {
      int i = __builtin_ctz(m); I16 e0 = ix * I16(A[0][i]) + iy * I16(B[0][i]) + I16(C[0][i]), e1 = ix * I16(A[1][i]) + iy * I16(B[1][i]) + I16(C[1][i]), e2 = ix * I16(A[2][i]) + iy * I16(B[2][i]) + I16(C[2][i]);
      F16 w = mad(to_float(ix), GX[i], mad(to_float(iy), GY[i], G0[i])), lo = WL[i], hi = WH[i], wx = GX[i] * 256, wy = GY[i] * 256; I16 me = int(id0 + t + i);
      I16 a0 = A[0][i] * 256, a1 = A[1][i] * 256, a2 = A[2][i] * 256, b0 = B[0][i] * 256, b1 = B[1][i] * 256, b2 = B[2][i] * 256;
      const bool wide = X1[i] - X0[i] >= 3; float reach[3] = {EM[0][i], EM[1][i], EM[2][i]};
      for (int y = Y0[i]; y <= Y1[i]; y++) {
        int from = X0[i], to = X1[i];
        if (wide) {  // only the pixels of this row that all three edges can touch; long thin blades fill little of their box
          float a = 0, b = float(to - from); for (int e = 0; e < 3; e++) { float t = reach[e] * IA[e][i]; if (A[e][i] > 0) a = std::max(a, t - 0.01f); else if (A[e][i] < 0) b = std::min(b, t + 0.01f); else if (reach[e] < 0) b = -1; reach[e] += float(B[e][i]) * 256; }
          to = b < a ? from - 1 : from + int(b); from += int(std::ceil(a));
        }
        const int skip = from - X0[i]; I16 f0 = e0 + a0 * I16(skip), f1 = e1 + a1 * I16(skip), f2 = e2 + a2 * I16(skip); F16 v = mad(wx, float(skip), w);
        for (int x = from; x <= to; x++) {
          M16 out = _mm512_movepi32_mask((f0 | f1 | f2).v);
          if (out != 0xffff) {
            int p = y * N + x; F16 d = min(max(v, lo), hi); M16 in = _mm512_mask_cmp_ps_mask(M16(~out), d.v, (F16::load(depth[p]) * bias).v, _CMP_GT_OQ);
            if (in) { _mm512_mask_store_ps(depth[p], in, d.v); _mm512_mask_store_epi32(id[p], in, me.v); dirty |= 1ull << ((y >> 3) * 8 + (x >> 3)); drawn++; }
          }
          f0 = f0 + a0; f1 = f1 + a1; f2 = f2 + a2; v = v + wx;
        }
        e0 = e0 + b0; e1 = e1 + b1; e2 = e2 + b2; w = w + wy;
      }
    }
  }
  return drawn != before;
}
}  // namespace cw::tri
