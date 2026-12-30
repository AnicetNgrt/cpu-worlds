// lanes8.hpp   the common part for shading EIGHT points in one call: several looks of one pixel, or rays gathered from a packet. Every function does the same operations in the same order as its plain twin (civ::skin::rnd, soft, keep, noise; sett::wave; std::max, min, clamp, hypot), so each lane gets the same answer to the last bit.
// Use: put the points into D8 (one number per lane), shade, take the lanes out again; lanes that are not wanted repeat a wanted one. Library functions without a proven twin (sincos, exp, pow) are asked lane by lane, and only for the lanes named in a bit mask.
// Everything here may only be called behind lanes::on(), which asks the processor. Needs clang (vector types, attribute pragma), as civ-lampwide.hpp does.
#pragma once
#include <cmath>
#include <cstdlib>
#include <immintrin.h>
#include "civ/structure/skin.hpp"
namespace civ::lanes {
inline bool able(){static const bool v=__builtin_cpu_supports("avx512f")&&__builtin_cpu_supports("avx512dq")&&__builtin_cpu_supports("avx512vl")&&![]{const char* q=std::getenv("PERI_CIV_LANES");return q&&*q=='0';}();return v;}      // PERI_CIV_LANES=0: as on a processor without them, for tests
#define CIV_LANES_BEGIN _Pragma("clang attribute push(__attribute__((target(\"avx2,fma,avx512f,avx512dq,avx512vl\"))),apply_to=function)")
#define CIV_LANES_END _Pragma("clang attribute pop")
CIV_LANES_BEGIN
typedef double D8 __attribute__((vector_size(64)));typedef long long M8 __attribute__((vector_size(64)));typedef int I8 __attribute__((vector_size(32)));typedef unsigned U8 __attribute__((vector_size(32)));
#define PAVE inline __attribute__((always_inline))
PAVE D8 all(double v){return D8{v,v,v,v,v,v,v,v};}
PAVE I8 alli(int v){return I8{v,v,v,v,v,v,v,v};}
PAVE D8 pick(M8 m,D8 a,D8 b){return m?a:b;}
PAVE I8 picki(M8 m,I8 a,I8 b){const I8 n=__builtin_convertvector(m,I8);return (n&a)|(~n&b);}
PAVE unsigned bits(M8 m){return unsigned(_mm512_movepi64_mask((__m512i)m));}
// std::max(a,b) is a unless a<b; std::min(a,b) is a unless b<a: also for the two zeros
PAVE D8 most(D8 a,D8 b){return pick(a<b,b,a);}
PAVE D8 least(D8 a,D8 b){return pick(b<a,b,a);}
PAVE D8 clamp01(D8 v){const D8 z=all(0.),o=all(1.);return pick(v<z,z,pick(o<v,o,v));}
PAVE D8 size(D8 v){return (D8)_mm512_abs_pd((__m512d)v);}
PAVE D8 down(D8 v){return (D8)_mm512_roundscale_pd((__m512d)v,_MM_FROUND_TO_NEG_INF|_MM_FROUND_NO_EXC);}
PAVE I8 whole(D8 v){return (I8)_mm512_cvttpd_epi32((__m512d)v);}                       // of a number that is whole already
PAVE D8 real(I8 v){return (D8)_mm512_cvtepi32_pd((__m256i)v);}
PAVE D8 rnd8(I8 a,I8 b,U8 c){U8 h=(U8)a*0x9e3779b1u^(U8)b*0x85ebca6bu^c*0xc2b2ae35u;h^=h>>15;h*=0x2c1b3c6du;h^=h>>12;h*=0x297a2d39u;h^=h>>15;return (D8)_mm512_cvtepu32_pd((__m256i)h)/4294967296.;}
PAVE U8 seed(unsigned c){return U8{c,c,c,c,c,c,c,c};}
PAVE D8 soft8(D8 x){x=clamp01(x);return x*x*(3.-2.*x);}
PAVE D8 noise8(D8 x,D8 y,U8 k){const D8 fx=down(x),fy=down(y);const I8 i=whole(fx),j=whole(fy);const D8 u=soft8(x-real(i)),v=soft8(y-real(j));return (rnd8(i,j,k)*(1.-u)+rnd8(i+1,j,k)*u)*(1.-v)+(rnd8(i,j+1,k)*(1.-u)+rnd8(i+1,j+1,k)*u)*v;}
// wave().h
PAVE D8 wave8(D8 s,D8 t,double size_,U8 k){const D8 x=s/size_,y=t/size_;const I8 i=whole(down(x)),j=whole(down(y));const D8 a=x-real(i),b=y-real(j),u=a*a*(3.-2.*a),v=b*b*(3.-2.*b),A=rnd8(i,j,k),B=rnd8(i+1,j,k),C=rnd8(i,j+1,k),D=rnd8(i+1,j+1,k),e=B-A,f=C-A,g=A-B-C+D;return A+e*u+f*v+g*u*v;}
// std::hypot of the C library (2.35 and later, the version without fused operations that every processor gets) for sizes between 1e-140 and 1e140; checked against the library by sett-wide-test.cpp
PAVE D8 hypot8(D8 x,D8 y){x=size(x);y=size(y);const M8 turn=x<y;const D8 ax=pick(turn,y,x),ay=pick(turn,x,y);D8 h=(D8)_mm512_sqrt_pd((__m512d)(ax*ax+ay*ay));const M8 near=h<=2.*ay;
    const D8 p=h-ay,q=h-ax,t1=pick(near,ax*(2.*p-ax),2.*q*(ax-2.*ay)),t2=pick(near,(p-2.*(ax-ay))*p,(4.*q-ay)*ay+q*q);h-=(t1+t2)/(2.*h);return pick(ay<=ax*0x1p-54,ax+ay,h);}
PAVE void turned(D8 angle,unsigned want,D8& c,D8& s){alignas(64) double a[8],x[8]={},y[8]={};_mm512_store_pd(a,(__m512d)angle);while(want){const int l=__builtin_ctz(want);want&=want-1;::sincos(a[l],&y[l],&x[l]);}c=(D8)_mm512_load_pd(x);s=(D8)_mm512_load_pd(y);}
// skin::keep(size,px).  std::clamp(v,lo,hi)
PAVE D8 keep8(double size_,D8 px){return soft8(1.5-2.*px/size_);}
PAVE D8 clamp8(D8 v,double lo,double hi){const D8 a=all(lo),b=all(hi);return pick(v<a,a,pick(b<v,b,v));}
struct Wave8 {D8 h,s,t;};                                              // sett::wave with its slope
PAVE Wave8 waves8(D8 s,D8 t,double size_,U8 k){const D8 x=s/size_,y=t/size_;const I8 i=whole(down(x)),j=whole(down(y));const D8 a=x-real(i),b=y-real(j),u=a*a*(3.-2.*a),v=b*b*(3.-2.*b),A=rnd8(i,j,k),B=rnd8(i+1,j,k),C=rnd8(i,j+1,k),D=rnd8(i+1,j+1,k),e=B-A,f=C-A,g=A-B-C+D;
    return {A+e*u+f*v+g*u*v,6.*a*(1.-a)*(e+g*v)/size_,6.*b*(1.-b)*(f+g*u)/size_};}
struct P8 {D8 x,y,z;};
PAVE P8 of(const P& p){return {all(p.x),all(p.y),all(p.z)};}
PAVE P8 operator*(const P8& p,D8 k){return {p.x*k,p.y*k,p.z*k};}
PAVE P8 mix8(const P8& a,const P8& b,D8 t){return {a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t};}
template<class F>PAVE D8 each(D8 v,unsigned want,F f){alignas(64) double a[8];_mm512_store_pd(a,(__m512d)v);while(want){const int l=__builtin_ctz(want);want&=want-1;a[l]=f(a[l]);}return (D8)_mm512_load_pd(a);}      // a library function lane by lane; the others keep v
CIV_LANES_END
}
