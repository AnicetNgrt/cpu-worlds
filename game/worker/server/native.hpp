#pragma once
#include <immintrin.h>
#include <libyuv/convert.h>
#include <cstring>
namespace native420 {
using byte=uint8_t;
#define PERI_YUV_VECTOR __attribute__((target("avx512f,avx512vl,avx512bw,avx512vbmi,avx512vnni")))
// Duplicate green so the 150 luma coefficient splits into two signed
// weights. The masked load stays inside the last 16-pixel RGB group.
PERI_YUV_VECTOR inline __m512i samples(const byte* p){
    alignas(64) static constexpr byte channel[64]={
        0,1,2,1,3,4,5,4,6,7,8,7,9,10,11,10,
        12,13,14,13,15,16,17,16,18,19,20,19,21,22,23,22,
        24,25,26,25,27,28,29,28,30,31,32,31,33,34,35,34,
        36,37,38,37,39,40,41,40,42,43,44,43,45,46,47,46};
    auto src=_mm512_maskz_loadu_epi8(0xffffffffffffull,p);
    return _mm512_permutexvar_epi8(_mm512_load_si512(channel),src);
}
PERI_YUV_VECTOR inline __m128i pixels(__m512i row,__m512i weights,int bias){
    auto sum=_mm512_dpbusd_epi32(_mm512_set1_epi32(bias),row,weights);
    return _mm512_cvtepi32_epi8(_mm512_srli_epi32(sum,8));
}
PERI_YUV_VECTOR inline void block(const byte* top,const byte* bottom,byte* y0,byte* y1,byte* u,byte* v){
    auto a=samples(top),b=samples(bottom);
    auto y=_mm512_set1_epi32(77|(75<<8)|(29<<16)|(75<<24));
    _mm_storeu_si128(reinterpret_cast<__m128i*>(y0),pixels(a,y,128));
    _mm_storeu_si128(reinterpret_cast<__m128i*>(y1),pixels(b,y,128));
    // Two rounded byte averages, first vertically and then horizontally.
    // Adjacent pixels are then equal and receive alternating U,V weights.
    auto c=_mm512_avg_epu8(a,b);
    auto pair=_mm512_avg_epu8(c,_mm512_shuffle_epi32(c,_MM_PERM_CDAB));
    auto weights=_mm512_broadcast_i32x4(
        _mm_setr_epi8(-43,-84,127,0,127,-107,-20,0,-43,-84,127,0,127,-107,-20,0));
    auto uv=pixels(pair,weights,0x8080);
    auto split=_mm_shuffle_epi8(uv,_mm_setr_epi8(0,2,4,6,8,10,12,14,1,3,5,7,9,11,13,15));
    _mm_storel_epi64(reinterpret_cast<__m128i*>(u),split);
    _mm_storel_epi64(reinterpret_cast<__m128i*>(v),_mm_srli_si128(split,8));
}
PERI_YUV_VECTOR inline void rows(const byte* src,int stride,byte* y,int ys,byte* u,int us,byte* v,int vs,int w,int h){
    for(int row=0;row<h;row+=2){
        for(int x=0;x<w;x+=16)
            block(src+3*x,src+stride+3*x,y+x,y+ys+x,u+x/2,v+x/2);
        src+=2*stride;y+=2*ys;u+=us;v+=vs;
    }
}

#undef PERI_YUV_VECTOR
// The linked libyuv decides the exact conversion convention. Verify
// both a full row and an AVX2 remainder before taking this fast path.
inline bool compatible(){
    if(!__builtin_cpu_supports("avx512f")||!__builtin_cpu_supports("avx512bw")||
       !__builtin_cpu_supports("avx512vl")||!__builtin_cpu_supports("avx512vbmi")||!__builtin_cpu_supports("avx512vnni"))return false;
    constexpr int height=8;
    byte rgb[48*height*3],base[48*height*3/2],test[sizeof(base)];
    uint32_t state=0x16b72c31;
    for(auto& c:rgb){
        state^=state<<13;state^=state>>17;state^=state<<5;
        c=byte(state);
    }
    for(int w:{32,48}){
        const int n=w*height;
        if(libyuv::RAWToJ420(rgb,w*3,base,w,base+n,w/2,base+n+n/4,w/2,w,height))return false;
        rows(rgb,w*3,test,w,test+n,w/2,test+n+n/4,w/2,w,height);
        if(std::memcmp(base,test,n*3/2))return false;
    }
    return true;
}
inline void convert(const byte* src,int stride,byte* y,int ys,byte* u,int us,byte* v,int vs,int w,int h){
    static const bool enabled=compatible();
    if(enabled&&!(w&15)&&!(h&1))rows(src,stride,y,ys,u,us,v,vs,w,h);
    else libyuv::RAWToJ420(src,stride,y,ys,u,us,v,vs,w,h);
}
}
