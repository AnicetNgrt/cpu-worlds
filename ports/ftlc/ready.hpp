#pragma once
// FTLC calls even a function of one instruction where the caller is large, and each call costs it every vector register. So what its library
// has for vectors is declared here once more, as functions that are always inlined. That is what they are in GCC and Clang.
#include <immintrin.h>
#define READY inline __attribute__((always_inline))

// Intel's functions that are more than one instruction.
#define GATHER(index, lanes, R, I) \
READY R _mm512_mask_##index##gather_##lanes(R, unsigned long long, I, const void*, int); \
READY R _mm512_##index##gather_##lanes(I, const void*, int);
GATHER(i32, epi32, __m512i, __m512i) GATHER(i32, ps, __m512, __m512i) GATHER(i32, epi64, __m512i, __m256i) GATHER(i32, pd, __m512d, __m256i)
GATHER(i64, epi32, __m256i, __m512i) GATHER(i64, ps, __m256, __m512i) GATHER(i64, epi64, __m512i, __m512i) GATHER(i64, pd, __m512d, __m512i)
#undef GATHER
#define FOUR(T) T, T, T, T
READY __m512i _mm512_setr_epi32(FOUR(int), FOUR(int), FOUR(int), FOUR(int));
READY __m512 _mm512_setr_ps(FOUR(float), FOUR(float), FOUR(float), FOUR(float));
#undef FOUR

// The operators of GNU's vectors, for the kinds that the game has.
template<int bytes> struct Gnu { using F = __ftl_gvec<float, bytes>; using D = __ftl_gvec<double, bytes>; using I = __ftl_gvec<int, bytes>; using L = __ftl_gvec<long, bytes>; using Q = __ftl_gvec<long long, bytes>; };
#define BOTH(R, V, T, op) READY R operator op(const V&, const V&); READY R operator op(const V&, T); READY R operator op(T, const V&);
#define NUMBERS(V, M, T) BOTH(V, V, T, +) BOTH(V, V, T, -) BOTH(V, V, T, *) BOTH(V, V, T, /) \
BOTH(M, V, T, ==) BOTH(M, V, T, !=) BOTH(M, V, T, <) BOTH(M, V, T, >) BOTH(M, V, T, <=) BOTH(M, V, T, >=)
#define BITS(V, op, n) template<> READY V V::operator op(const V& b) const { return __builtin_ftl_gvop(n, *this, b); }
#define WHOLE(V, M, T) NUMBERS(V, M, T) BITS(V, &, 4) BITS(V, |, 5) BITS(V, ^, 6)
#define WIDTH(W) NUMBERS(W::F, W::I, float) NUMBERS(W::D, W::L, double) WHOLE(W::I, W::I, int) WHOLE(W::L, W::L, long) WHOLE(W::Q, W::L, long long)
WIDTH(Gnu<32>) WIDTH(Gnu<64>)
#undef WIDTH
#undef WHOLE
#undef BITS
#undef NUMBERS
#undef BOTH
#undef READY
