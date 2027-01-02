#pragma once
#include <type_traits>
// What `which ? a : b` is between GNU's vectors. FTLC's own takes only two of one type, but a comparison of doubles gives `long`, and the towns
// keep it as `long long`. Declaring a second one hides its own, so this is for all. In a file by itself: at the end of same.hpp the link calls it
// defined twice.
template<class M, class A, class B> inline A __ftl_gvsel(const M& which, const A& a, const B& b) {
    static_assert(sizeof(A) == sizeof(B) && A::__n == B::__n && (std::is_same_v<A, B> || A::__fp == B::__fp));
    if constexpr (sizeof(M) == sizeof(A) && M::__n == A::__n) { const auto all = which != 0; using Bits = std::remove_const_t<decltype(all)>; return (A)(((Bits)a & all) | ((Bits)b & ~all)); }
    else { A r; for (int i = 0; i < A::__n; ++i) r[i] = which[i] ? a[i] : b[i]; return r; }
}
