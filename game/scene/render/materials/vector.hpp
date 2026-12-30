// 16 numbers at a time, for any compiler target. AVX-512 where there is any, plain code elsewhere, the same bits on both.
#pragma once
#include <cstdint>
#if defined(__AVX512F__)
#include <immintrin.h>
#endif
#include <cmath>
namespace cw::material {
#define CW_IN inline __attribute__((always_inline))
inline constexpr int LANES = 16;
typedef float F __attribute__((vector_size(64)));
typedef int32_t I __attribute__((vector_size(64)));
typedef uint32_t U __attribute__((vector_size(64)));
namespace detail {
CW_IN F f(float v) { return F{} + v; }
CW_IN F lo(F a, F b) { return a < b ? a : b; }
CW_IN F hi(F a, F b) { return a > b ? a : b; }
CW_IN F clamp(F v, float a, float b) { return lo(hi(v, f(a)), f(b)); }
CW_IN F size(F v) { return hi(v, -v); }
CW_IN F step(F v, float a, float b) { F t = clamp((v - a) * (1 / (b - a)), 0, 1); return t * t * (3 - 2 * t); }
#if defined(__AVX512F__)
CW_IN F mad(F a, F b, F c) { return _mm512_fmadd_ps(a, b, c); }  // a * b + c, rounded once
CW_IN F root(F v) { return _mm512_sqrt_ps(v); }
CW_IN F pick(const float* table, I i) { return _mm512_permutex2var_ps(_mm512_loadu_ps(table), (__m512i)i, _mm512_loadu_ps(table + 16)); }  // 32 entries
CW_IN bool any(I mask) { return _mm512_test_epi32_mask((__m512i)mask, (__m512i)mask); }
#else
CW_IN F mad(F a, F b, F c) { for (int i = 0; i < LANES; i++) a[i] = std::fma(a[i], b[i], c[i]); return a; }
CW_IN F root(F v) { for (int i = 0; i < LANES; i++) v[i] = std::sqrt(v[i]); return v; }
CW_IN F pick(const float* table, I i) { F r; for (int k = 0; k < LANES; k++) r[k] = table[i[k] & 31]; return r; }
CW_IN bool any(I mask) { int r = 0; for (int i = 0; i < LANES; i++) r |= mask[i]; return r; }
#endif
CW_IN F mix(F a, F b, F t) { return mad(b - a, t, a); }
CW_IN F real(I v) { return __builtin_convertvector(v, F); }
CW_IN F whole(F v) { F t = real(__builtin_convertvector(v, I)); return t > v ? t - 1 : t; }  // floor
CW_IN F exp2(F v) {  // error under 2e-5
  v = clamp(v, -120, 120); F w = whole(v), t = v - w;
  F p = mad(t, mad(t, mad(t, mad(t, mad(t, f(0.0014555f), f(0.0096757f)), f(0.0554953f)), f(0.2402265f)), f(0.693147f)), f(1));
  return p * (F)((__builtin_convertvector(w, I) + 127) << 23);
}
CW_IN F exp(F v) { return exp2(v * 1.44269504f); }
CW_IN F log2(F v) {  // v > 0, error under 2e-4
  I b = (I)v; F e = real((b >> 23) - 127), m = (F)((b & 0x7fffff) | 0x3f800000) - 1;
  return e + m * (1.4419735f + m * (-0.7097334f + m * (0.4159837f + m * (-0.1935711f + m * 0.0453474f))));
}
struct C { F r, g, b; };
CW_IN C mix(C a, C b, F t) { return {mix(a.r, b.r, t), mix(a.g, b.g, t), mix(a.b, b.b, t)}; }
CW_IN C operator*(C a, F s) { return {a.r * s, a.g * s, a.b * s}; }
CW_IN C operator+(C a, C b) { return {a.r + b.r, a.g + b.g, a.b + b.b}; }
}  // namespace detail
}  // namespace cw::material
