#pragma once
// Eight places at once. F8 behaves like float and W like V (people.hpp, which includes this after its own small functions), so one template
// serves both; where float code would branch, a mask chooses with sel().
#include "same.hpp"
#include <immintrin.h>
namespace civ::life {
struct M8 {__m256 v;};
struct F8 {
    __m256 v;
    F8():v(_mm256_setzero_ps()){}
    F8(float a):v(_mm256_set1_ps(a)){}
    F8(__m256 a):v(a){}
    float at(int i)const{alignas(32) float a[8];_mm256_store_ps(a,v);return a[i];}
};
inline F8 operator+(F8 a,F8 b){return _mm256_add_ps(a.v,b.v);}
inline F8 operator-(F8 a,F8 b){return _mm256_sub_ps(a.v,b.v);}
inline F8 operator*(F8 a,F8 b){return _mm256_mul_ps(a.v,b.v);}
inline F8 operator/(F8 a,F8 b){return _mm256_div_ps(a.v,b.v);}
inline F8 operator-(F8 a){return _mm256_xor_ps(a.v,_mm256_set1_ps(-0.f));}
inline F8& operator+=(F8& a,F8 b){return a=a+b;}
inline F8& operator-=(F8& a,F8 b){return a=a-b;}
inline F8& operator*=(F8& a,F8 b){return a=a*b;}
inline M8 operator<(F8 a,F8 b){return {_mm256_cmp_ps(a.v,b.v,_CMP_LT_OQ)};}
inline M8 operator>(F8 a,F8 b){return b<a;}
inline M8 operator&(M8 a,M8 b){return {_mm256_and_ps(a.v,b.v)};}
inline M8 operator|(M8 a,M8 b){return {_mm256_or_ps(a.v,b.v)};}
inline int bits(M8 m){return _mm256_movemask_ps(m.v);}
inline bool any(M8 m){return bits(m)!=0;}
inline bool all(M8 m){return bits(m)==255;}
inline F8 sel(M8 m,F8 a,F8 b){return _mm256_blendv_ps(b.v,a.v,m.v);}
inline F8 min_(F8 a,F8 b){return _mm256_min_ps(a.v,b.v);}
inline F8 max_(F8 a,F8 b){return _mm256_max_ps(a.v,b.v);}
inline F8 abs_(F8 a){return _mm256_andnot_ps(_mm256_set1_ps(-0.f),a.v);}
inline F8 sqrt_(F8 a){return _mm256_sqrt_ps(a.v);}
inline F8 floor_(F8 a){return _mm256_floor_ps(a.v);}
inline F8 round_(F8 a){return _mm256_round_ps(a.v,_MM_FROUND_TO_NEAREST_INT|_MM_FROUND_NO_EXC);}
inline F8 sin_(F8 x){
    x=x-F8(6.283185307f)*round_(x*F8(.1591549431f));const F8 a=abs_(x),f=min_(a,F8(3.141592654f)-a),y=f*f;
    const F8 s=f*(F8(1)+y*(F8(-.1666665668f)+y*(F8(.0083330251f)+y*F8(-.0001950727f))));return _mm256_xor_ps(s.v,_mm256_and_ps(x.v,_mm256_set1_ps(-0.f)));
}
inline F8 cos_(F8 x){return sin_(x+F8(1.570796327f));}
inline F8 exp_(F8 x){
    x=max_(x,F8(-80.f))*F8(1.442695041f);const F8 n=floor_(x),f=x-n;
    const F8 p=F8(1)+f*(F8(.6931530732f)+f*(F8(.2401536118f)+f*(F8(.0558263180f)+f*(F8(.0089893397f)+f*F8(.0018775767f)))));
    return p*F8(_mm256_castsi256_ps(_mm256_slli_epi32(_mm256_add_epi32(_mm256_cvtps_epi32(n.v),_mm256_set1_epi32(127)),23)));
}
inline F8 atan2_(F8 y,F8 x){
    const F8 ax=abs_(x),ay=abs_(y),q=min_(ax,ay)/max_(max_(ax,ay),F8(1e-12f)),s=q*q;
    F8 r=q*(F8(.99997726f)+s*(F8(-.33262347f)+s*(F8(.19354346f)+s*(F8(-.11643287f)+s*(F8(.05265332f)+s*F8(-.01172120f))))));
    r=sel(ay>ax,F8(1.570796327f)-r,r);r=sel(x<F8(0),F8(3.141592654f)-r,r);return _mm256_or_ps(r.v,_mm256_and_ps(y.v,_mm256_set1_ps(-0.f)));
}
// The same names for a single place.
inline bool any(bool m){return m;}
inline bool all(bool m){return m;}
inline float sel(bool m,float a,float b){return m?a:b;}
inline float min_(float a,float b){return a<b?a:b;}
inline float max_(float a,float b){return a>b?a:b;}
inline float abs_(float a){return std::fabs(a);}
inline float sqrt_(float a){return std::sqrt(a);}
inline float floor_(float a){return std::floor(a);}
inline float round_(float a){return std::nearbyint(a);}
inline float sin_(float a){return same::sin(a);}
inline float cos_(float a){return same::cos(a);}
inline float exp_(float a){return same::exp(a);}
inline float atan2_(float y,float x){return same::atan2(y,x);}
struct W {F8 x,y,z;W(){}W(F8 a,F8 b,F8 c):x(a),y(b),z(c){}W(V a):x(a.x),y(a.y),z(a.z){}};
inline W operator+(W a,W b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
inline W operator-(W a,W b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline W operator*(W a,F8 k){return {a.x*k,a.y*k,a.z*k};}
inline W operator*(W a,W b){return {a.x*b.x,a.y*b.y,a.z*b.z};}
inline F8 dot(W a,W b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline F8 len(W a){return sqrt_(dot(a,a));}
inline F8 mix(F8 a,F8 b,F8 t){return a+(b-a)*t;}
inline F8 sat(F8 x){return min_(max_(x,F8(0)),F8(1));}
inline F8 ease(float a,float b,F8 x){x=sat((x-F8(a))*F8(1/(b-a)));return x*x*(F8(3)-F8(2)*x);}
inline F8 smin(F8 a,F8 b,float k){const F8 h=max_(F8(k)-abs_(a-b),F8(0))*F8(1/k);return min_(a,b)-h*h*F8(k*.25f);}
inline F8 smax(F8 a,F8 b,float k){return -smin(-a,-b,k);}
// Bit for bit the lattice of people.hpp's noise().
inline F8 noise(W p){
    const F8 fx=floor_(p.x),fy=floor_(p.y),fz=floor_(p.z);F8 u=p.x-fx,v=p.y-fy,w=p.z-fz;u=u*u*(F8(3)-F8(2)*u);v=v*v*(F8(3)-F8(2)*v);w=w*w*(F8(3)-F8(2)*w);
    const __m256i ka=_mm256_set1_epi32(int(0x9e3779b1u)),kb=_mm256_set1_epi32(int(0x85ebca6bu)),kc=_mm256_set1_epi32(int(0xc2b2ae35u)),k1=_mm256_set1_epi32(0x2c1b3c6d),k2=_mm256_set1_epi32(0x297a2d39);
    const __m256i a0=_mm256_mullo_epi32(_mm256_cvtps_epi32(fx.v),ka),b0=_mm256_mullo_epi32(_mm256_cvtps_epi32(fy.v),kb),c0=_mm256_mullo_epi32(_mm256_cvtps_epi32(fz.v),kc);
    const __m256i a1=_mm256_add_epi32(a0,ka),b1=_mm256_add_epi32(b0,kb),c1=_mm256_add_epi32(c0,kc);
    const auto r=[&](__m256i a,__m256i b,__m256i c){
        __m256i h=_mm256_xor_si256(_mm256_xor_si256(a,b),c);h=_mm256_mullo_epi32(_mm256_xor_si256(h,_mm256_srli_epi32(h,15)),k1);h=_mm256_mullo_epi32(_mm256_xor_si256(h,_mm256_srli_epi32(h,12)),k2);
        h=_mm256_xor_si256(h,_mm256_srli_epi32(h,15));return F8(_mm256_cvtepi32_ps(_mm256_srli_epi32(h,8)))*F8(1/16777216.f);};
    const auto g=[&](__m256i c){return mix(mix(r(a0,b0,c),r(a1,b0,c),u),mix(r(a0,b1,c),r(a1,b1,c),u),v);};return mix(g(c0),g(c1),w);
}
template<class T> using Of=decltype(T::x);
}
