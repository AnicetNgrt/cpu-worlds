// 16 numbers at a time. A thin name for AVX-512 so the core stays readable and portable to other languages.
// Never use the approximate instructions (rcp14, rsqrt14): their result differs between makers of CPUs.
#pragma once
#include <immintrin.h>
#include <cstdint>
namespace cw {
using M16 = __mmask16;
struct I16 {
  __m512i v;
  I16() = default;
  I16(__m512i a) : v(a) {}
  I16(int a) : v(_mm512_set1_epi32(a)) {}
  static I16 load(const void* p) { return _mm512_loadu_si512(p); }
  void store(void* p) const { _mm512_storeu_si512(p, v); }
};
struct F16 {
  __m512 v;
  F16() = default;
  F16(__m512 a) : v(a) {}
  F16(float a) : v(_mm512_set1_ps(a)) {}
  static F16 load(const float* p) { return _mm512_loadu_ps(p); }
  void store(float* p) const { _mm512_storeu_ps(p, v); }
};
inline F16 operator+(F16 a, F16 b) { return _mm512_add_ps(a.v, b.v); }
inline F16 operator-(F16 a, F16 b) { return _mm512_sub_ps(a.v, b.v); }
inline F16 operator*(F16 a, F16 b) { return _mm512_mul_ps(a.v, b.v); }
inline F16 operator/(F16 a, F16 b) { return _mm512_div_ps(a.v, b.v); }
inline F16 operator-(F16 a) { return _mm512_xor_ps(a.v, _mm512_set1_ps(-0.f)); }
inline M16 operator<(F16 a, F16 b) { return _mm512_cmp_ps_mask(a.v, b.v, _CMP_LT_OQ); }
inline M16 operator<=(F16 a, F16 b) { return _mm512_cmp_ps_mask(a.v, b.v, _CMP_LE_OQ); }
inline M16 operator>(F16 a, F16 b) { return b < a; }
inline M16 operator>=(F16 a, F16 b) { return b <= a; }
inline F16 mad(F16 a, F16 b, F16 c) { return _mm512_fmadd_ps(a.v, b.v, c.v); }  // a * b + c
inline F16 min(F16 a, F16 b) { return _mm512_min_ps(a.v, b.v); }
inline F16 max(F16 a, F16 b) { return _mm512_max_ps(a.v, b.v); }
inline F16 sqrt(F16 a) { return _mm512_sqrt_ps(a.v); }
inline F16 abs(F16 a) { return _mm512_abs_ps(a.v); }
inline F16 floor(F16 a) { return _mm512_roundscale_ps(a.v, _MM_FROUND_TO_NEG_INF | _MM_FROUND_NO_EXC); }
inline F16 pick(M16 m, F16 yes, F16 no) { return _mm512_mask_blend_ps(m, no.v, yes.v); }
inline F16 clamp(F16 a, float lo, float hi) { return min(max(a, lo), hi); }
inline F16 mix(F16 a, F16 b, F16 t) { return mad(b - a, t, a); }
inline I16 operator+(I16 a, I16 b) { return _mm512_add_epi32(a.v, b.v); }
inline I16 operator-(I16 a, I16 b) { return _mm512_sub_epi32(a.v, b.v); }
inline I16 operator*(I16 a, I16 b) { return _mm512_mullo_epi32(a.v, b.v); }
inline I16 operator^(I16 a, I16 b) { return _mm512_xor_si512(a.v, b.v); }
inline I16 operator&(I16 a, I16 b) { return _mm512_and_si512(a.v, b.v); }
inline I16 operator|(I16 a, I16 b) { return _mm512_or_si512(a.v, b.v); }
inline I16 operator>>(I16 a, int n) { return _mm512_srl_epi32(a.v, _mm_cvtsi32_si128(n)); }
inline I16 operator<<(I16 a, int n) { return _mm512_sll_epi32(a.v, _mm_cvtsi32_si128(n)); }
inline M16 operator==(I16 a, I16 b) { return _mm512_cmpeq_epi32_mask(a.v, b.v); }
inline M16 operator<(I16 a, I16 b) { return _mm512_cmplt_epi32_mask(a.v, b.v); }
inline I16 pick(M16 m, I16 yes, I16 no) { return _mm512_mask_blend_epi32(m, no.v, yes.v); }
inline F16 to_float(I16 a) { return _mm512_cvtepi32_ps(a.v); }
inline I16 to_int(F16 a) { return _mm512_cvttps_epi32(a.v); }  // toward zero
inline F16 gather(const float* p, I16 i) { return _mm512_i32gather_ps(i.v, p, 4); }
inline I16 gather(const int* p, I16 i) { return _mm512_i32gather_epi32(i.v, p, 4); }
inline const I16 STEPS = _mm512_setr_epi32(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15);
// exp2 with a fixed polynomial: same bits everywhere. Relative error below 3e-7 on [-126, 127].
inline F16 exp2(F16 x) {
  x = clamp(x, -126.f, 127.f);
  F16 k = _mm512_roundscale_ps(x.v, _MM_FROUND_TO_NEAREST_INT | _MM_FROUND_NO_EXC), f = x - k;
  F16 p = mad(f, 1.535336188319500e-4f, 1.339887440266574e-3f);
  p = mad(p, f, 9.618437357674640e-3f); p = mad(p, f, 5.550332471162809e-2f);
  p = mad(p, f, 2.402264791363012e-1f); p = mad(p, f, 6.931472028550421e-1f); p = mad(p, f, 1.f);
  return _mm512_castsi512_ps(_mm512_add_epi32(_mm512_castps_si512(p.v), _mm512_slli_epi32(_mm512_cvtps_epi32(k.v), 23)));
}
inline F16 exp(F16 x) { return exp2(x * 1.4426950408889634f); }
// log2 for positive normal numbers. Absolute error below 1e-5.
inline F16 log2(F16 x) {
  __m512i b = _mm512_castps_si512(x.v), e = _mm512_srai_epi32(_mm512_sub_epi32(b, _mm512_set1_epi32(0x3f3504f3)), 23);
  F16 m = _mm512_castsi512_ps(_mm512_sub_epi32(b, _mm512_slli_epi32(e, 23))), t = (m - 1.f) / (m + 1.f), s = t * t;
  F16 p = mad(s, 0.4118f, 0.5770f); p = mad(p, s, 0.96179669f); p = mad(p, s, 2.88539810f);
  return mad(p, t, _mm512_cvtepi32_ps(e));
}
inline F16 pow(F16 x, F16 y) { return exp2(log2(max(x, 1e-30f)) * y); }
}  // namespace cw
