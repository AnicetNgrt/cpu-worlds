// A double whose a*b+c is one step, as GCC compiles it for a processor with FMA. Of two products that are added the first is the fused one.
#include "glibc.h"
namespace ftl_fused {
struct N; struct Product;
struct N { double v; N() = default; constexpr N(double x) : v(x) {} constexpr operator double() const { return v; } inline N(Product p); };
struct Product { double a, b; operator double() const { return a * b; } };
inline N::N(Product p) : v(p.a * p.b) {}
template<class T> struct Plain { static constexpr bool is = false; };
template<> struct Plain<N> { static constexpr bool is = true; }; template<> struct Plain<double> { static constexpr bool is = true; };
template<> struct Plain<int> { static constexpr bool is = true; }; template<> struct Plain<float> { static constexpr bool is = true; };
template<class T> struct Any { static constexpr bool is = Plain<T>::is; }; template<> struct Any<Product> { static constexpr bool is = true; };
template<bool> struct If {}; template<> struct If<true> { typedef int go; };
template<class T> struct Own { static constexpr bool is = false; }; template<> struct Own<N> { static constexpr bool is = true; }; template<> struct Own<Product> { static constexpr bool is = true; };
template<class T> struct IsP { static constexpr bool is = false; }; template<> struct IsP<Product> { static constexpr bool is = true; };
#define FTL_TWO(A, B) template<class A, class B, typename If<Any<A>::is && Any<B>::is && (Own<A>::is || Own<B>::is)>::go = 0>
#define HERE inline __attribute__((always_inline))
FTL_TWO(A, B) HERE Product operator*(A a, B b) { return {double(a), double(b)}; }
FTL_TWO(A, B) HERE N operator/(A a, B b) { return double(a) / double(b); }
FTL_TWO(A, B) HERE N operator+(A a, B b) { if constexpr (IsP<A>::is) return __builtin_fma(a.a, a.b, double(b)); else if constexpr (IsP<B>::is) return __builtin_fma(b.a, b.b, double(a)); else return double(a) + double(b); }
FTL_TWO(A, B) HERE N operator-(A a, B b) { if constexpr (IsP<A>::is) return __builtin_fma(a.a, a.b, -double(b)); else if constexpr (IsP<B>::is) return __builtin_fma(-b.a, b.b, double(a)); else return double(a) - double(b); }
FTL_TWO(A, B) HERE bool operator<(A a, B b) { return double(a) < double(b); }
FTL_TWO(A, B) HERE bool operator>(A a, B b) { return double(a) > double(b); }
FTL_TWO(A, B) HERE bool operator<=(A a, B b) { return double(a) <= double(b); }
FTL_TWO(A, B) HERE bool operator>=(A a, B b) { return double(a) >= double(b); }
FTL_TWO(A, B) HERE bool operator==(A a, B b) { return double(a) == double(b); }
FTL_TWO(A, B) HERE bool operator!=(A a, B b) { return double(a) != double(b); }
HERE N operator-(N a) { return -a.v; } HERE Product operator-(Product a) { return {-a.a, a.b}; }
template<class B> HERE N& operator+=(N& a, B b) { return a = N(a + b); } template<class B> HERE N& operator-=(N& a, B b) { return a = N(a - b); }
template<class B> HERE N& operator*=(N& a, B b) { return a = N(double(a) * double(b)); } template<class B> HERE N& operator/=(N& a, B b) { return a = N(double(a) / double(b)); }
}
extern "C" int ftl_branred(double, double*, double*);
namespace ftl_fused {
static inline int branred(N x, N* a, N* b) { return ftl_branred(x, &a->v, &b->v); }
HERE N fabs(N x) { return __builtin_fabs(x.v); } HERE N fabs(Product x) { return __builtin_fabs(double(x)); } HERE N copysign(N x, N y) { return __builtin_copysign(x.v, y.v); }
}
#undef HERE
// The tables give the halves of a double as unsigned numbers.
namespace ftl_fused {
struct Word { int v; Word() = default; constexpr Word(int x) : v(x) {} constexpr Word(unsigned x) : v(int(x)) {} constexpr operator int() const { return v; } };
typedef Word int4; typedef union { int4 i[2]; N x; N d; } mynumber;
}
#define MY_H
#define max(x, y) (((y) > (x)) ? (y) : (x))
#define min(x, y) (((y) < (x)) ? (y) : (x))
