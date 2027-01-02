#pragma once
// Comparing and choosing in GNU's vectors. The processor compares 64 bytes into a mask register. FTLC takes the mask through a normal register and
// back before it makes the vector that a comparison is in C++, and does all that once more for a `?:`. `a<b?a:b` of eight numbers is 11 instructions
// that wait for each other, 11 ns, where g++ has one. order.cpp writes `a <ftl_same::less> b` for `a<b`, and the smaller of two as least(a,b).
#include <immintrin.h>
#include <type_traits>
#define FTL_NOW inline __attribute__((always_inline))
namespace ftl_same {
template<class V> struct Lanes_of { using type = void; static constexpr int bytes = 0; };
template<class T, int n> struct Lanes_of<__ftl_gvec<T, n>> { using type = T; static constexpr int bytes = n; };
template<class To, class V> FTL_NOW To same_bits(const V& v) { static_assert(sizeof(To) == sizeof(V)); To t; __builtin_memcpy(&t, &v, sizeof t); return t; }
template<class T> constexpr bool whole = std::is_same_v<T, int> || std::is_same_v<T, long> || std::is_same_v<T, long long>;
template<class T> constexpr bool known = whole<T> || std::is_same_v<T, float> || std::is_same_v<T, double>;
template<class T, class V> FTL_NOW auto filled(const V& v) {
    if constexpr (std::is_arithmetic_v<V>) { if constexpr (std::is_same_v<T, double>) return _mm512_set1_pd(v); else if constexpr (std::is_same_v<T, float>) return _mm512_set1_ps(v); else if constexpr (sizeof(T) == 4) return _mm512_set1_epi32(v); else return _mm512_set1_epi64(v); }
    else if constexpr (std::is_same_v<T, double>) return same_bits<__m512d>(v); else if constexpr (std::is_same_v<T, float>) return same_bits<__m512>(v); else return same_bits<__m512i>(v);
}

// How: the number of the comparison for whole numbers and for the others, where one with a NaN is never true, but for !=.
template<int how> struct Than { static constexpr int number = how; };
constexpr Than<1> less; constexpr Than<6> more; constexpr Than<2> upto; constexpr Than<5> from; constexpr Than<0> even; constexpr Than<4> odd;
template<class A, int how> struct Compared { const A& a; };
#define FTL_LEFT(O) template<class A, int how> FTL_NOW constexpr Compared<A, how> operator O(const A& a, Than<how>) { return {a}; }
FTL_LEFT(<) FTL_LEFT(>) FTL_LEFT(<=) FTL_LEFT(>=) FTL_LEFT(==) FTL_LEFT(!=)
#undef FTL_LEFT
template<int how, class A, class B> FTL_NOW constexpr auto compare(const A& a, const B& b) {
    using L = Lanes_of<A>; using R = Lanes_of<B>; using T = std::conditional_t<L::bytes == 64, typename L::type, typename R::type>;
    if constexpr ((L::bytes == 64 || R::bytes == 64) && known<T> && (std::is_same_v<A, B> || std::is_arithmetic_v<A> || std::is_arithmetic_v<B>)) {
        constexpr int real = how == 1 ? _CMP_LT_OQ : how == 6 ? _CMP_GT_OQ : how == 2 ? _CMP_LE_OQ : how == 5 ? _CMP_GE_OQ : how == 0 ? _CMP_EQ_OQ : _CMP_NEQ_UQ;
        const auto x = filled<T>(a); const auto y = filled<T>(b); const __m512i none = _mm512_setzero_si512(), all = _mm512_set1_epi32(-1); // chosen by the mask itself it stays where it is
        if constexpr (std::is_same_v<T, double>) return same_bits<__ftl_gvec<long, 64>>(_mm512_mask_blend_epi64(_mm512_cmp_pd_mask(x, y, real), none, all));
        else if constexpr (std::is_same_v<T, float>) return same_bits<__ftl_gvec<int, 64>>(_mm512_mask_blend_epi32(_mm512_cmp_ps_mask(x, y, real), none, all));
        else if constexpr (sizeof(T) == 4) return same_bits<__ftl_gvec<int, 64>>(_mm512_mask_blend_epi32(_mm512_cmp_epi32_mask(x, y, how), none, all));
        else return same_bits<__ftl_gvec<long, 64>>(_mm512_mask_blend_epi64(_mm512_cmp_epi64_mask(x, y, how), none, all));
    }
    else if constexpr (how == 1) return a < b; else if constexpr (how == 6) return a > b; else if constexpr (how == 2) return a <= b;
    else if constexpr (how == 5) return a >= b; else if constexpr (how == 0) return a == b; else return a != b;
}
#define FTL_RIGHT(O) template<class A, int how, class B> FTL_NOW constexpr auto operator O(Compared<A, how> l, const B& b) { return compare<how>(l.a, b); }
FTL_RIGHT(<) FTL_RIGHT(>) FTL_RIGHT(<=) FTL_RIGHT(>=) FTL_RIGHT(==) FTL_RIGHT(!=)
#undef FTL_RIGHT

// x<y?x:y and x>y?x:y, to the last bit: also the processor gives the second where one is no number or both are 0.
#define FTL_ONE(NAME, O, DO) template<class V> FTL_NOW V NAME(const V& x, const V& y) { \
    using T = typename Lanes_of<V>::type; constexpr int n = Lanes_of<V>::bytes; \
    if constexpr (n == 64 && std::is_same_v<T, double>) return same_bits<V>(_mm512_##DO##_pd(filled<T>(x), filled<T>(y))); \
    else if constexpr (n == 64 && std::is_same_v<T, float>) return same_bits<V>(_mm512_##DO##_ps(filled<T>(x), filled<T>(y))); \
    else if constexpr (n == 32 && std::is_same_v<T, double>) return same_bits<V>(_mm256_##DO##_pd(same_bits<__m256d>(x), same_bits<__m256d>(y))); \
    else if constexpr (n == 32 && std::is_same_v<T, float>) return same_bits<V>(_mm256_##DO##_ps(same_bits<__m256>(x), same_bits<__m256>(y))); \
    else return x O y ? x : y; }
FTL_ONE(least, <, min) FTL_ONE(most, >, max)
#undef FTL_ONE
// V{x,x,x,x,x,x,x,x}: FTLC writes eight numbers down and reads them as one vector, for which the processor waits.
template<class V, class S> FTL_NOW V full(const S& x) {
    using T = typename Lanes_of<V>::type;
    if constexpr (Lanes_of<V>::bytes == 64 && known<T>) return same_bits<V>(filled<T>(x));
    else if constexpr (Lanes_of<V>::bytes == 32 && std::is_same_v<T, double>) return same_bits<V>(_mm256_set1_pd(x));
    else if constexpr (Lanes_of<V>::bytes == 32 && std::is_same_v<T, float>) return same_bits<V>(_mm256_set1_ps(x));
    else { V v; for (int i = 0; i < V::__n; ++i) v[i] = x; return v; }
}
}
// `-v`: its own goes through the numbers one by one.
#define FTL_MINUS(T, bytes, REGISTER, FLIP, SIGN) template<> FTL_NOW __ftl_gvec<T, bytes> __ftl_gvec<T, bytes>::operator-() const { return ftl_same::same_bits<__ftl_gvec<T, bytes>>(FLIP(ftl_same::same_bits<REGISTER>(*this), SIGN)); }
FTL_MINUS(double, 64, __m512i, _mm512_xor_si512, _mm512_set1_epi64(1ll << 63)) FTL_MINUS(float, 64, __m512i, _mm512_xor_si512, _mm512_set1_epi32(1 << 31))
FTL_MINUS(double, 32, __m256i, _mm256_xor_si256, _mm256_set1_epi64x(1ll << 63)) FTL_MINUS(float, 32, __m256i, _mm256_xor_si256, _mm256_set1_epi32(1 << 31))
#undef FTL_MINUS
// What `which ? a : b` is to FTLC, for all kinds: declaring one of this name hides its own. That one wants a and b of one type, but a comparison
// of doubles gives `long`, and the towns keep it as `long long`.
template<class M, class A, class B> FTL_NOW A __ftl_gvsel(const M& which, const A& a, const B& b) {
    static_assert(sizeof(A) == sizeof(B) && A::__n == B::__n && (std::is_same_v<A, B> || A::__fp == B::__fp));
    if constexpr (sizeof(M) == 64 && sizeof(A) == 64 && M::__n == A::__n && M::__n <= 16) {
        const __m512i m = ftl_same::same_bits<__m512i>(which), x = ftl_same::same_bits<__m512i>(a), y = ftl_same::same_bits<__m512i>(b);
        if constexpr (M::__n == 8) return ftl_same::same_bits<A>(_mm512_mask_blend_epi64(_mm512_test_epi64_mask(m, m), y, x)); else return ftl_same::same_bits<A>(_mm512_mask_blend_epi32(_mm512_test_epi32_mask(m, m), y, x));
    } else if constexpr (sizeof(M) == sizeof(A) && M::__n == A::__n) { const auto all = which != 0; using Bits = std::remove_const_t<decltype(all)>; return (A)(((Bits)a & all) | ((Bits)b & ~all)); }
    else { A r; for (int i = 0; i < A::__n; ++i) r[i] = which[i] ? a[i] : b[i]; return r; }
}
#undef FTL_NOW
