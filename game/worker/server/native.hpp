extern "C" void peri_live_convert(const uint8_t*,int,uint8_t*,int,uint8_t*,int,uint8_t*,int,int,int);
#pragma once
#include <immintrin.h>
#include <libyuv/convert.h>
#include <memory>
#include <map>
#include <algorithm>
#include <vector>
#include "cut.hpp"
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

// The 4:2:0 picture of one strip, Y, U and V without gaps. Render tasks convert an even number of rows while they are hot in L2.
// Each owns complete 2x2 chroma footprints.
class Lane {
    int rows,columns;
public:
    struct Image {uint8_t* plane[3];int i_stride[3];};
    std::vector<uint8_t> planes;
    cut::Past past;                                           // PERI_SHARE_CUT only
    uint64_t stamp=0;
    Lane(int height,int width):rows(height),columns(width),planes(size_t(width)*height*3/2+64){}
    Image image(){
        const int n=rows*columns;auto* p=planes.data();
        return {{p,p+n,p+n+n/4},{columns,columns/2,columns/2}};
    }
    // Rows y0 to y1 of a rectangle that kept old pixels (Y, U, V without gaps).
    void putOld(const cut::Kept& b,unsigned y0,unsigned y1){
        const auto m=image();const uint8_t* p=b.data.data();
        for(int k=0;k<3;++k){const unsigned d=k?2:1;for(unsigned r=(y0-b.y)/d;r<(y1-b.y)/d;++r)std::memcpy(m.plane[k]+size_t(b.y/d+r)*m.i_stride[k]+b.x/d,p+size_t(r)*(b.w/d),b.w/d);p+=size_t(b.w/d)*(b.h/d);}
    }
    bool matches(int height,int width)const{return width==columns&&height==rows;}
    void convert(const uint8_t* src,int offset,int h){
        const auto m=image();
        peri_live_convert(src,columns*3,m.plane[0]+offset*m.i_stride[0],m.i_stride[0],
            m.plane[1]+offset/2*m.i_stride[1],m.i_stride[1],
            m.plane[2]+offset/2*m.i_stride[2],m.i_stride[2],columns,h);
    }
    // A rectangle that is 4:2:0 already; x, row, w and h even.
    void place(const uint8_t* y,const uint8_t* u,const uint8_t* v,int w,int x,int row,int h){
        const auto m=image();
        for(int r=0;r<h;++r)std::memcpy(m.plane[0]+(row+r)*m.i_stride[0]+x,y+r*w,w);
        for(int r=0;r<h/2;++r){
            std::memcpy(m.plane[1]+(row/2+r)*m.i_stride[1]+x/2,u+r*(w/2),w/2);
            std::memcpy(m.plane[2]+(row/2+r)*m.i_stride[2]+x/2,v+r*(w/2),w/2);
        }
    }
};
// The strips this connection draws, by number. The one not used for longest goes first.
struct NativePool {
    std::map<unsigned,std::unique_ptr<Lane>> streams;
    uint64_t sequence=0;
    Lane* get(unsigned stream,int height,int width){
        if(!streams.count(stream)&&streams.size()>=12)
            streams.erase(std::min_element(streams.begin(),streams.end(),[](auto& a,auto& b){
                return a.second->stamp<b.second->stamp;
            }));
        auto& l=streams[stream];
        if(!l||!l->matches(height,width))l=std::make_unique<Lane>(height,width);
        l->stamp=++sequence;
        return l.get();
    }
};
