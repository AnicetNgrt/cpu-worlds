// Tables whose entries are rows of 16 numbers, read with linear blending for 16 pixels at a time.
#pragma once
#include <algorithm>
#include <vector>
#include "../shared/simd.hpp"
namespace cw {
struct V16 { F16 x, y, z; };
inline F16 dot(V16 a, V16 b) { return mad(a.x, b.x, mad(a.y, b.y, a.z * b.z)); }
inline V16 operator*(V16 a, F16 s) { return {a.x * s, a.y * s, a.z * s}; }
inline V16 operator+(V16 a, V16 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V16 operator-(V16 a, V16 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V16 unit(V16 a) { return a * (F16(1.f) / sqrt(max(dot(a, a), 1e-30f))); }
inline F16 smooth(F16 a, F16 b, F16 x) { F16 t = clamp((x - a) / (b - a), 0.f, 1.f); return t * t * mad(t, -2.f, 3.f); }
inline F16 signed_sqrt(F16 x) { F16 s = sqrt(abs(x)); return pick(x < 0.f, -s, s); }

// 16 rows of 16 to 16 columns of 16.
inline void turn(const __m512* r, F16* out) {
  __m512 a[16], b[16];
  for (int i = 0; i < 16; i += 2) a[i] = _mm512_unpacklo_ps(r[i], r[i + 1]), a[i + 1] = _mm512_unpackhi_ps(r[i], r[i + 1]);
  for (int i = 0; i < 16; i += 4) for (int k = 0; k < 2; k++) {
    __m512d p = _mm512_castps_pd(a[i + k]), q = _mm512_castps_pd(a[i + 2 + k]);
    b[i + 2 * k] = _mm512_castpd_ps(_mm512_unpacklo_pd(p, q)); b[i + 2 * k + 1] = _mm512_castpd_ps(_mm512_unpackhi_pd(p, q));
  }
  for (int i = 0; i < 4; i++) {
    __m512 p = _mm512_shuffle_f32x4(b[i], b[i + 4], 0x88), q = _mm512_shuffle_f32x4(b[i], b[i + 4], 0xdd), s = _mm512_shuffle_f32x4(b[i + 8], b[i + 12], 0x88), t = _mm512_shuffle_f32x4(b[i + 8], b[i + 12], 0xdd);
    out[i] = _mm512_shuffle_f32x4(p, s, 0x88); out[i + 4] = _mm512_shuffle_f32x4(q, t, 0x88); out[i + 8] = _mm512_shuffle_f32x4(p, s, 0xdd); out[i + 12] = _mm512_shuffle_f32x4(q, t, 0xdd);
  }
}
struct Rows {
  int nx = 1, ny = 1, nz = 1; std::vector<F16> rows;
  void size(int x, int y, int z = 1) { nx = x, ny = y, nz = z; rows.assign(size_t(x) * y * z, F16(0.f)); }
  F16& at(int x, int y, int z = 0) { return rows[(size_t(z) * ny + y) * nx + x]; }
  // x, y, z in entries from 0; clamped to the table. out[c][lane] is number c of the row.
  void read(F16 x, F16 y, F16 z, F16 out[16]) const {
    alignas(64) int first[16]; alignas(64) float wx[16], wy[16], wz[16]; __m512 r[16];
    auto split = [](F16 a, int n, float* w) { a = clamp(a, 0.f, float(n - 1)); F16 f = min(floor(a), float(std::max(n - 2, 0))); (a - f).store(w); return to_int(f); };
    I16 ix = split(x, nx, wx), iy = split(y, ny, wy), iz = split(z, nz, wz); (ix + I16(nx) * (iy + I16(ny) * iz)).store(first);
    int right = nx > 1 ? 1 : 0, down = ny > 1 ? nx : 0, deep = nz > 1 ? nx * ny : 0;
    for (int i = 0; i < 16; i++) {
      const F16* p = &rows[first[i]]; F16 a = wx[i], b = wy[i];
      F16 v = mix(mix(p[0], p[right], a), mix(p[down], p[down + right], a), b);
      if (deep) { p += deep; v = mix(v, mix(mix(p[0], p[right], a), mix(p[down], p[down + right], a), b), F16(wz[i])); }
      r[i] = v.v;
    }
    turn(r, out);
  }
};
}  // namespace cw
