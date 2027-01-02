#pragma once
#ifndef MADV_POPULATE_READ
#define MADV_POPULATE_READ 22  // Linux 5.14, missing in FTLC's headers
#endif
// Sorting that leaves equal elements where GNU's C++ library leaves them. The standard does not say where that is, FTLC's own
// library puts them elsewhere, and then the towns choose other houses, lamps and boxes. Written from the description of the
// methods: introsort with the median of three and runs of 16, heaps with a hole that sinks to the bottom first.
#include <immintrin.h>
#include <cmath>
#include <cstddef>
#include <functional>
#include <iterator>
#include <type_traits>
#include <utility>
#include <vector>
namespace ftl_same {
template<class I> using Way = typename std::iterator_traits<I>::difference_type;
template<class I> using Thing = typename std::iterator_traits<I>::value_type;

template<class I, class T, class L> void rise(I first, Way<I> hole, Way<I> top, T thing, L& less) {
    for (Way<I> parent = (hole - 1) / 2; hole > top && less(first[parent], thing); parent = (hole - 1) / 2) { first[hole] = std::move(first[parent]); hole = parent; }
    first[hole] = std::move(thing);
}
template<class I, class T, class L> void sink(I first, Way<I> hole, Way<I> count, T thing, L& less) {
    const Way<I> top = hole; Way<I> child = hole;
    while (child < (count - 1) / 2) { child = 2 * (child + 1); if (less(first[child], first[child - 1])) --child; first[hole] = std::move(first[child]); hole = child; }
    if (count % 2 == 0 && child == (count - 2) / 2) { child = 2 * (child + 1); first[hole] = std::move(first[child - 1]); hole = child - 1; }
    rise(first, hole, top, std::move(thing), less);
}
template<class I, class L> void heap(I first, I last, L& less) {
    const Way<I> count = last - first;
    if (count > 1) for (Way<I> parent = (count - 2) / 2;; --parent) { Thing<I> thing = std::move(first[parent]); sink(first, parent, count, std::move(thing), less); if (!parent) return; }
}
// The first of the heap goes to `to`, and what stood there into the heap.
template<class I, class L> void take(I first, I last, I to, L& less) { Thing<I> thing = std::move(*to); *to = std::move(*first); sink(first, Way<I>(0), last - first, std::move(thing), less); }
template<class I, class L> void choose(I first, I middle, I last, L& less) { heap(first, middle, less); for (I i = middle; i < last; ++i) if (less(*i, *first)) take(first, middle, i, less); }
template<class I, class L> void partial(I first, I middle, I last, L& less) { choose(first, middle, last, less); for (; middle - first > 1;) { --middle; take(first, middle, middle, less); } }

template<class I, class L> void back(I at, L& less) { Thing<I> thing = std::move(*at); for (I before = at - 1; less(thing, *before); --before) { *at = std::move(*before); at = before; } *at = std::move(thing); }
template<class I, class L> void insertion(I first, I last, L& less) {
    if (first == last) return;
    for (I i = first + 1; i != last; ++i)
        if (less(*i, *first)) { Thing<I> thing = std::move(*i); for (I j = i; j != first; --j) *j = std::move(*(j - 1)); *first = std::move(thing); } else back(i, less);
}
template<class I, class L> I cut(I first, I last, L& less) {
    const I a = first + 1, b = first + (last - first) / 2, c = last - 1;
    std::iter_swap(first, less(*a, *b) ? less(*b, *c) ? b : less(*a, *c) ? c : a : less(*a, *c) ? a : less(*b, *c) ? c : b);
    for (I low = first + 1, high = last;; ++low) {
        while (less(*low, *first)) ++low;
        --high; while (less(*first, *high)) --high;
        if (!(low < high)) return low;
        std::iter_swap(low, high);
    }
}
template<class N> int depth(N count) { int bits = 0; while (count > 1) { count /= 2; ++bits; } return 2 * bits; }
template<class I, class L> void halves(I first, I last, int depth, L& less) {
    while (last - first > 16) { if (!depth--) return partial(first, last, last, less); const I middle = cut(first, last, less); halves(middle, last, depth, less); last = middle; }
}

template<class I, class L = std::less<>> void sort(I first, I last, L less = {}) {
    if (first == last) return;
    halves(first, last, depth(last - first), less);
    if (last - first > 16) { insertion(first, first + 16, less); for (I i = first + 16; i != last; ++i) back(i, less); } else insertion(first, last, less);
}
template<class I, class L = std::less<>> void nth_element(I first, I nth, I last, L less = {}) {
    if (first == last || nth == last) return;
    for (int left = depth(last - first); last - first > 3;) {
        if (!left--) { choose(first, nth + 1, last, less); std::iter_swap(first, nth); return; }
        const I middle = cut(first, last, less);
        if (middle <= nth) first = middle; else last = middle;
    }
    insertion(first, last, less);
}
template<class I, class L = std::less<>> void partial_sort(I first, I middle, I last, L less = {}) { if (first != middle) partial(first, middle, last, less); }
template<class I, class L = std::less<>> void make_heap(I first, I last, L less = {}) { heap(first, last, less); }
template<class I, class L = std::less<>> void push_heap(I first, I last, L less = {}) { Thing<I> thing = std::move(*(last - 1)); rise(first, last - first - 1, Way<I>(0), std::move(thing), less); }
template<class I, class L = std::less<>> void pop_heap(I first, I last, L less = {}) { if (last - first > 1) take(first, last - 1, last - 1, less); }
template<class I, class P> I partition(I first, I last, P chosen) {
    for (;; ++first) {
        while (first != last && chosen(*first)) ++first;
        if (first == last) return first;
        do if (first == --last) return first; while (!chosen(*last));
        std::iter_swap(first, last);
    }
}

// The smallest and the largest, by value. With a reference as the result, FTLC compares numbers in memory, and of a list in brackets
// it makes a loop with jumps: 23 instructions for the largest of four, where Clang needs 4 and FTLC itself 5 from here.
#define FTL_AT_ONCE template<class T> __attribute__((always_inline)) constexpr T
FTL_AT_ONCE min(const T& x, const T& y) { const T a = x, b = y; return b < a ? b : a; }
FTL_AT_ONCE max(const T& x, const T& y) { const T a = x, b = y; return a < b ? b : a; }
// Where the two bounds are crossed, GNU's gives the upper one and FTLC's the lower one.
FTL_AT_ONCE clamp(const T& x, const T& low, const T& high) { return ftl_same::min(ftl_same::max(x, low), high); }
#undef FTL_AT_ONCE
template<class T, class L> constexpr T min(const T& x, const T& y, L less) { return less(y, x) ? y : x; }
template<class T, class L> constexpr T max(const T& x, const T& y, L less) { return less(x, y) ? y : x; }
template<class T, size_t n, size_t... i> __attribute__((always_inline)) constexpr T least(const T (&all)[n], std::index_sequence<i...>) { T m = all[0]; ((m = ftl_same::min<T>(m, all[i + 1])), ...); return m; }
template<class T, size_t n, size_t... i> __attribute__((always_inline)) constexpr T most(const T (&all)[n], std::index_sequence<i...>) { T m = all[0]; ((m = ftl_same::max<T>(m, all[i + 1])), ...); return m; }
template<class T, size_t n> __attribute__((always_inline)) constexpr T min(const T (&all)[n]) { return least(all, std::make_index_sequence<n - 1>()); }
template<class T, size_t n> __attribute__((always_inline)) constexpr T max(const T (&all)[n]) { return most(all, std::make_index_sequence<n - 1>()); }

template<class T, class C = std::vector<T>, class L = std::less<typename C::value_type>> class priority_queue {
    C all; L less;
public:
    priority_queue() = default;
    explicit priority_queue(const L& l) : less(l) {}
    bool empty() const { return all.empty(); }
    size_t size() const { return all.size(); }
    const T& top() const { return all.front(); }
    template<class... A> void emplace(A&&... a) { all.emplace_back(std::forward<A>(a)...); T thing = std::move(all.back()); rise(all.begin(), std::ptrdiff_t(all.size()) - 1, std::ptrdiff_t(0), std::move(thing), less); }
    void push(T thing) { emplace(std::move(thing)); }
    void pop() { if (all.size() > 1) take(all.begin(), all.end() - 1, all.end() - 1, less); all.pop_back(); }
};
}

// A number beside one of Intel's vectors stands for a vector full of it, also a float or an int beside doubles: so in g++ and Clang. FTLC has
// only vectors beside vectors, and its message names a later line, where the result is missing. Written out for each kind: of one template
// for all FTLC would take the form of the first unit, and that one is built without AVX-512.
#define FTL_NUMBER(V, FULL, O) \
template<class S> requires std::is_arithmetic_v<S> inline __attribute__((always_inline)) V operator O(V a, S b) { return a O FULL(b); } \
template<class S> requires std::is_arithmetic_v<S> inline __attribute__((always_inline)) V operator O(S a, V b) { return FULL(a) O b; } \
template<class S> requires std::is_arithmetic_v<S> inline __attribute__((always_inline)) V& operator O##=(V& a, S b) { return a = a O FULL(b); }
#define FTL_NUMBERS(V, FULL) FTL_NUMBER(V, FULL, +) FTL_NUMBER(V, FULL, -) FTL_NUMBER(V, FULL, *) FTL_NUMBER(V, FULL, /)
FTL_NUMBERS(__m128, _mm_set1_ps) FTL_NUMBERS(__m128d, _mm_set1_pd) FTL_NUMBERS(__m256, _mm256_set1_ps) FTL_NUMBERS(__m256d, _mm256_set1_pd)
#ifdef __AVX512F__
FTL_NUMBERS(__m512, _mm512_set1_ps) FTL_NUMBERS(__m512d, _mm512_set1_pd)
#endif
#undef FTL_NUMBERS
#undef FTL_NUMBER
// Intel functions with a mask that FTLC does not have.
#define _mm512_maskz_alignr_epi32(M, A, B, N) _mm512_mask_blend_epi32(M, _mm512_setzero_si512(), _mm512_alignr_epi32(A, B, N))
#define _mm512_mask_permutexvar_ps(OLD, M, I, A) _mm512_mask_blend_ps(M, OLD, _mm512_permutexvar_ps(I, A))
#define _mm512_maskz_permutexvar_ps(M, I, A) _mm512_mask_blend_ps(M, _mm512_setzero_ps(), _mm512_permutexvar_ps(I, A))
// Of the compiler's own vectors an Intel function takes none in FTLC. adapt.py puts this round what it is given.
namespace ftl_same {
template<class T> inline __attribute__((always_inline)) auto intel(T x) {
    if constexpr (std::is_scalar_v<T> || !requires { x[0]; }) return x;
    else {
        using L = std::remove_cvref_t<decltype(x[0])>;
        constexpr int kind = std::is_same_v<L, float> ? 0 : std::is_same_v<L, double> ? 1 : 2;
        const auto as = [&]<class V>(V y) __attribute__((always_inline)) { __builtin_memcpy(&y, &x, sizeof y); return y; };
        if constexpr (sizeof x == 16) { if constexpr (!kind) return as(__m128()); else if constexpr (kind == 1) return as(__m128d()); else return as(__m128i()); }
        else if constexpr (sizeof x == 32) { if constexpr (!kind) return as(__m256()); else if constexpr (kind == 1) return as(__m256d()); else return as(__m256i()); }
        else if constexpr (sizeof x == 64) { if constexpr (!kind) return as(__m512()); else if constexpr (kind == 1) return as(__m512d()); else return as(__m512i()); }
    }
}
}

// A 0 of any type, for a vector from Intel's own function. Written as {}, or not at all, it may overwrite a register that is in use: see order.cpp.
// The same text in every unit, also in those without AVX-512, where nothing asks for 64 bytes: two forms would be two functions at the link.
namespace ftl_same {
template<class T> __attribute__((always_inline)) inline constexpr std::remove_cv_t<T> zero() {
    using U = std::remove_cv_t<T>;
    constexpr size_t part = alignof(U) < 64 ? alignof(U) : 64;
    if constexpr (part < 16 || sizeof(U) % part || !std::is_trivially_default_constructible_v<U> || !std::is_trivially_copyable_v<U>) return U{};
    else {
        if (std::is_constant_evaluated()) return U{};
        U x;
        for (size_t i = 0; i < sizeof x / part; ++i) {
            if constexpr (part == 64) { const __m512i none = _mm512_setzero_si512(); __builtin_memcpy(reinterpret_cast<char*>(&x) + 64 * i, &none, 64); }
            else if constexpr (part == 32) { const __m256i none = _mm256_setzero_si256(); __builtin_memcpy(reinterpret_cast<char*>(&x) + 32 * i, &none, 32); }
            else { const __m128i none = _mm_setzero_si128(); __builtin_memcpy(reinterpret_cast<char*>(&x) + 16 * i, &none, 16); }
        }
        return x;
    }
}
struct Zero { template<class T> __attribute__((always_inline)) constexpr operator T() const { return zero<T>(); } };
}

// The length in three dimensions: GNU's C++ library divides by the largest part first, FTLC's does not, and the last bit differs.
namespace ftl_same {
template<class T> inline T length(T x, T y, T z) {
    x = std::abs(x); y = std::abs(y); z = std::abs(z);
    const T most = x < y ? y < z ? z : y : x < z ? z : x;
    return most ? most * std::sqrt((x / most) * (x / most) + (y / most) * (y / most) + (z / most) * (z / most)) : T{};
}
}
namespace std {
inline double ftl_hypot(double x, double y) { return hypot(x, y); }
inline float ftl_hypot(float x, float y) { return hypot(x, y); }
template<class A, class B> inline double ftl_hypot(A x, B y) { return hypot(double(x), double(y)); }
inline double ftl_hypot(double x, double y, double z) { return ftl_same::length(x, y, z); }
inline float ftl_hypot(float x, float y, float z) { return ftl_same::length(x, y, z); }
template<class A, class B, class C> inline double ftl_hypot(A x, B y, C z) { return ftl_same::length(double(x), double(y), double(z)); }
}
using std::ftl_hypot;
#define hypot ftl_hypot
// Clang makes a root of std::pow(x, .5). g++ and FTLC do not, and the last bit differs. as_clang() in build.py writes this for std::pow.
#define FTL_POW(X, ...) ftl_same::power<(__builtin_constant_p(__VA_ARGS__) && (__VA_ARGS__) == .5)>(X, __VA_ARGS__)
namespace ftl_same {
template<bool half, class A, class B> inline auto power(A x, B y) {
    using T = decltype(std::pow(x, y));
    if constexpr (half) return T(x) == -T(INFINITY) ? T(INFINITY) : std::abs(std::sqrt(T(x))); else return std::pow(x, y);
}
// FTLC writes these with floats lane by lane into memory and reads the whole back, which makes the processor wait. The same with whole
// numbers is one instruction.
#ifdef __AVX512F__
#undef _mm512_insertf32x4
#undef _mm512_insertf32x8
#undef _mm512_insertf64x4
#undef _mm512_inserti32x8
#undef _mm512_extractf32x4_ps
#undef _mm512_extractf32x8_ps
#undef _mm512_extractf64x4_pd
#undef _mm512_extracti32x8_epi32
#define _mm512_insertf32x4(a, b, n) _mm512_castsi512_ps(_mm512_inserti32x4(_mm512_castps_si512(a), _mm_castps_si128(b), n))
#define _mm512_insertf32x8(a, b, n) _mm512_castsi512_ps(_mm512_inserti64x4(_mm512_castps_si512(a), _mm256_castps_si256(b), n))
#define _mm512_insertf64x4(a, b, n) _mm512_castsi512_pd(_mm512_inserti64x4(_mm512_castpd_si512(a), _mm256_castpd_si256(b), n))
#define _mm512_inserti32x8(a, b, n) _mm512_inserti64x4(a, b, n)
#define _mm512_extractf32x4_ps(a, n) _mm_castsi128_ps(_mm512_extracti32x4_epi32(_mm512_castps_si512(a), n))
#define _mm512_extractf32x8_ps(a, n) _mm256_castsi256_ps(_mm512_extracti64x4_epi64(_mm512_castps_si512(a), n))
#define _mm512_extractf64x4_pd(a, n) _mm256_castsi256_pd(_mm512_extracti64x4_epi64(_mm512_castpd_si512(a), n))
#define _mm512_extracti32x8_epi32(a, n) _mm512_extracti64x4_epi64(a, n)
#define _mm512_broadcast_f32x4(a) _mm512_castsi512_ps(_mm512_broadcast_i32x4(_mm_castps_si128(a)))
#define _mm512_broadcast_f32x8(a) _mm512_castsi512_ps(_mm512_broadcast_i64x4(_mm256_castps_si256(a)))
#define _mm512_cvtss_f32(a) _mm_cvtss_f32(_mm512_castps512_ps128(a))
#define _mm512_cvtsd_f64(a) _mm256_cvtsd_f64(_mm512_castpd512_pd256(a))
#define _mm512_cvtsi512_si32(a) _mm_cvtsi128_si32(_mm512_castsi512_si128(a))
#endif
// A float that does not fit into an unsigned number, a negative one too: with AVX-512 g++ and Clang take the processor's own step, which
// gives the largest number there. FTLC goes by way of a signed one and wraps round, as they do without AVX-512. A macro, since of a function
// that is one thing in the units with AVX-512 and another in the rest FTLC takes the first for all.
#ifdef __AVX512F__
#define FTL_WHOLE ftl_same::whole
template<class F> struct Whole {
    F x;
    template<class T> constexpr operator T() const {
        if constexpr (std::is_floating_point_v<F> && std::is_unsigned_v<T> && sizeof(T) >= 4) if (!__builtin_is_constant_evaluated()) {
            if constexpr (sizeof(T) == 8 && sizeof(F) == 8) return T(_mm_cvttsd_u64(_mm_set_sd(x)));
            else if constexpr (sizeof(T) == 8) return T(_mm_cvttss_u64(_mm_set_ss(x)));
            else if constexpr (sizeof(F) == 8) return T(_mm_cvttsd_u32(_mm_set_sd(x)));
            else return T(_mm_cvttss_u32(_mm_set_ss(x)));
        }
        return T(x);
    }
};
template<class F> constexpr Whole<F> whole(F x) { return {x}; }
#else
#define FTL_WHOLE
#endif
}
