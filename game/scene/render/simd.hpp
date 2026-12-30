#pragma once
#include <immintrin.h>
#include <cstdint>
#include <cmath>

namespace peri {
using I = __m512i;
struct F {
    __m512 v;
    F() = default;
    F(float x): v(_mm512_set1_ps(x)) {}
    F(__m512 x): v(x) {}
};
inline F operator+(F a,F b){return _mm512_add_ps(a.v,b.v);}
inline F operator-(F a,F b){return _mm512_sub_ps(a.v,b.v);}
inline F operator*(F a,F b){return _mm512_mul_ps(a.v,b.v);}
inline F operator/(F a,F b){return _mm512_div_ps(a.v,b.v);}
inline F operator-(F a){return _mm512_xor_ps(a.v,_mm512_set1_ps(-0.f));}
using Mask=__mmask16;
inline Mask operator<(F a,F b){return _mm512_cmp_ps_mask(a.v,b.v,_CMP_LT_OQ);}
inline Mask operator>(F a,F b){return b<a;}
inline bool any(Mask a){return a!=0;}
inline bool all(Mask a){return a==0xffff;}
inline Mask unanimous8(Mask a){return ((a&255)==255 ? 255 : 0) | ((a&0xff00)==0xff00 ? 0xff00 : 0);}
inline F sel(Mask m,F a,F b){return _mm512_mask_blend_ps(m,b.v,a.v);}
inline F sat(F a){return _mm512_min_ps(_mm512_max_ps(a.v,_mm512_setzero_ps()),_mm512_set1_ps(1));}
inline F lo(F a,F b){return _mm512_min_ps(a.v,b.v);}
inline F hi(F a,F b){return _mm512_max_ps(a.v,b.v);}
inline F absF(F x){return _mm512_andnot_ps(_mm512_set1_ps(-0.f),x.v);}
inline F floorF(F x){return _mm512_floor_ps(x.v);}
inline F frac(F x){return x-floorF(x);}
inline F sqrtF(F x){return _mm512_sqrt_ps(hi(x,0).v);}
inline F cube(F x){return x*x*x;}
inline F sq(F x){return x*x;}
inline F mask(F x,Mask m){return _mm512_maskz_mov_ps(m,x.v);}
inline F mix(F a,F b,F t){return a+(b-a)*t;}
inline F ease(F x){return sq(x)*(3-2*x);}
inline F smooth(float a,float b,F t){return ease(sat((t-a)*(1.f/(b-a))));}
inline F bell(F d){F v=1+0.2f*sq(d); return 1/(sq(sq(v))*v);}
inline F sine(F a){
    F f=a*0.15915494309f+.5f;
    F x=frac(f)-.5f;
    F s=x*(8-16*absF(x));
    return s*(.775f+.225f*absF(s));
}
inline I toI(F v){return _mm512_cvttps_epi32(v.v);}
inline F toF(I u){return _mm512_cvtepi32_ps(u);}
inline I ivec(int u){return _mm512_set1_epi32(u);}
inline I addi(I a,I b){return _mm512_add_epi32(a,b);}
inline I muli(I a,int b){return _mm512_mullo_epi32(a,ivec(b));}
inline I shr(I x,int n){return _mm512_srli_epi32(x,n);}
inline I xori(I a,I b){return _mm512_xor_si512(a,b);}
inline I hash(I v){
    v=xori(v,shr(v,16)); v=muli(v,0x7feb352d); v=xori(v,shr(v,15)); v=muli(v,0x846ca68b);
    return xori(v,shr(v,16));
}
inline F rand(I seed){return toF(shr(hash(seed),8))*5.960464478e-8f;}
struct V {
    F x,y,z;
    V()=default;
    V(F a,F b,F c): x(a),y(b),z(c) {}
    explicit V(float a): x(a),y(a),z(a) {}
    V(Vec v): x(v.x),y(v.y),z(v.z) {}
};
inline V operator+(V a,V b){return V(a.x+b.x,a.y+b.y,a.z+b.z);}
inline V operator-(V a,V b){return V(a.x-b.x,a.y-b.y,a.z-b.z);}
inline V operator-(V a){return V(-a.x,-a.y,-a.z);}
inline V operator*(V a,V b){return V(a.x*b.x,a.y*b.y,a.z*b.z);}
inline V operator*(V a,F b){return V(a.x*b,a.y*b,a.z*b);}
inline V operator*(F a,V b){return b*a;}
inline V operator*(V a,float b){return a*F(b);}
inline V operator*(float a,V b){return b*F(a);}
inline V mix(V a,V b,F t){return a+(b-a)*t;}
inline V sel(Mask m,V a,V b){return V(sel(m,a.x,b.x),sel(m,a.y,b.y),sel(m,a.z,b.z));}
inline V mask(V x,Mask m){return V(mask(x.x,m),mask(x.y,m),mask(x.z,m));}
inline F dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline V cross(V a,V b){return V(a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x);}
inline F len(V v){return sqrtF(dot(v,v));}
inline V norm(V v){return v*(1/sqrtF(dot(v,v)));}
inline V absV(V v){return V(absF(v.x),absF(v.y),absF(v.z));}
// Trilinear value noise with spatial hashes. A full lane packet moves together.
inline F noise(V p){
    F a=floorF(p.x), b=floorF(p.y), c=floorF(p.z);
    F u=ease(p.x-a),v=ease(p.y-b),w=ease(p.z-c);
    constexpr int dx=501125321, dy=1136930381, dz=1720413743;
    I t=addi(muli(toI(a),dx),ivec(0x6412b95f)), s=muli(toI(b),dy), r=muli(toI(c),dz);
    auto h=[](I q){ q=muli(xori(q,shr(q,15)),0x27d4eb2d);return toF(q); };
    auto row=[&](I q){return mix(h(addi(q,t)),h(addi(addi(q,t),ivec(dx))),u);};
    auto plane=[&](I q){return mix(row(addi(q,s)),row(addi(addi(q,s),ivec(dy))),v);};
    return mix(plane(r),plane(addi(r,ivec(dz))),w)*0x1p-31f;
}
template<int count> inline F fbm(V p){
    F v=noise(p);float g=.51f;
    for(int k=1;k<count;k++){
        p=V(p.y+p.z*.11f,p.z-p.y*.11f,p.x)*2.035f;
        v=v+noise(p)*g;g*=.51f;
    }
    return v;
}
inline void packRGB(uint8_t* out,V c,int n){
    auto byte=[](F x){return _mm512_cvtps_epi32((sat(x)*255.f).v);};
    I r=byte(c.x),g=byte(c.y),b=byte(c.z);
    I rgba=_mm512_or_si512(_mm512_or_si512(r,_mm512_slli_epi32(g,8)),_mm512_slli_epi32(b,16));
    // x86-64-v4 path. Each shuffle emits four 12-byte groups,
    // then compact the three useful dwords in each group.
    I pick=_mm512_broadcast_i32x4(_mm_setr_epi8(0,1,2,4,5,6,8,9,10,12,13,14,-1,-1,-1,-1));
    I sh=_mm512_shuffle_epi8(rgba,pick);
    I rgb=_mm512_permutexvar_epi32(_mm512_setr_epi32(0,1,2,4,5,6,8,9,10,12,13,14,0,0,0,0),sh);
    if(n==16){
        _mm256_storeu_si256((__m256i*)out,_mm512_castsi512_si256(rgb));
        _mm_storeu_si128((__m128i*)(out+32),_mm512_extracti32x4_epi32(rgb,2));
        return;
    }
    const __mmask64 keep=(1ull<<(3*n))-1;
    _mm512_mask_storeu_epi8(out,keep,rgb);

}
}
