#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <immintrin.h>

namespace packed420 {
using Byte=std::uint8_t;
constexpr uint32_t request=0x80000000u,flag=0x40000000u,magic=0x31504152u; // RAP1
struct Header {uint32_t tag;uint16_t w,h;uint32_t length[3];};
static_assert(sizeof(Header)==20);
inline bool available(){
    return __builtin_cpu_supports("avx512f")&&__builtin_cpu_supports("avx512bw")&&
        __builtin_cpu_supports("avx512vbmi2")&&__builtin_cpu_supports("popcnt");
}
inline unsigned bound(unsigned n){return n+n/64+sizeof(Header);}
inline unsigned first(unsigned w,unsigned n){return std::min(n,(63/w+1)*w);}

// Each 64-sample group predicts from the preceding row (or whole rows
// at least 64 samples behind for narrow crops). Signed byte residuals
// wrap modulo 256. The low nibble selects the dense bit width, bit 4
// adds an exception mask and literal residuals in sample order.
inline bool validPlane(const Byte* src,unsigned length,unsigned w,unsigned h){
    unsigned n=w*h,skip=first(w,n);
    if(length<skip||length>n+n/64)return false;
    const Byte *p=src+skip,*end=src+length;
    for(unsigned i=skip;i+64<=n;i+=64){
        if(p==end)return false;
        const unsigned tag=*p++,width=tag&15;
        if((tag&1)||tag>20||width>8||end-p<8*width)return false;
        p+=8*width;
        if(tag&16){
            if(end-p<8)return false;
            uint64_t mask;
            std::memcpy(&mask,p,8);
            unsigned bits=__builtin_popcountll(mask);
            if(!bits||bits>(width==4?23:8)||end-p<8+bits)return false;
            p+=8+bits;
        }
    }
    return end-p==(n-skip)%64;
}
// Validate all three independent spans before writing any destination.
inline bool valid(const Byte* src,unsigned length,unsigned w,unsigned h){
    if(w<32||w>1920||w%16||h<32||h>1080||h%2||length<sizeof(Header)||length>=w*h*3/2)return false;
    Header header;
    std::memcpy(&header,src,sizeof(header));
    if(header.tag!=magic||header.w!=w||header.h!=h)return false;
    src+=sizeof(header);length-=sizeof(header);
    for(unsigned k=0;k<3;k++){
        unsigned s=k?2:1,bytes=header.length[k];
        if(bytes>length||!validPlane(src,bytes,w/s,h/s))return false;
        src+=bytes;length-=bytes;
    }
    return length==0;
}

#pragma GCC push_options
#pragma GCC target("avx512f,avx512bw,avx512vbmi2,popcnt")
using Vec=__m512i;
inline Vec load(const Byte* p){return _mm512_loadu_si512(p);}
inline void write(Byte* out,Vec v){_mm512_storeu_si512(out,v);}
inline Vec splat(int x){return _mm512_set1_epi8(char(x));}
inline Vec zig(Vec d){
    return _mm512_xor_si512(_mm512_add_epi8(d,d),_mm512_maskz_set1_epi8(_mm512_movepi8_mask(d),-1));
}
inline Vec unzig(Vec z){
    const auto odd=_mm512_test_epi8_mask(z,splat(1));
    return _mm512_xor_si512(_mm512_and_si512(_mm512_srli_epi16(z,1),splat(127)),_mm512_maskz_set1_epi8(odd,-1));
}
inline void put4(Byte* p,Vec z){
    auto pair=_mm512_maddubs_epi16(_mm512_and_si512(z,splat(15)),_mm512_set1_epi16(0x1001));
    _mm256_storeu_si256(reinterpret_cast<__m256i*>(p),_mm512_cvtepi16_epi8(pair));
}
inline Vec get4(const Byte* p){
    auto v=_mm512_cvtepu8_epi16(_mm256_loadu_si256(reinterpret_cast<const __m256i*>(p)));
    return _mm512_and_si512(_mm512_or_si512(v,_mm512_slli_epi16(v,4)),splat(15));
}
inline void put2(Byte* p,Vec z){
    auto pair=_mm512_maddubs_epi16(_mm512_and_si512(z,splat(3)),_mm512_set1_epi16(0x401));
    auto quad=_mm512_madd_epi16(pair,_mm512_set1_epi32(0x100001));
    _mm_storeu_si128(reinterpret_cast<__m128i*>(p),_mm512_cvtepi32_epi8(quad));
}
inline Vec get2(const Byte* p){
    auto v=_mm512_cvtepu8_epi32(_mm_loadu_si128(reinterpret_cast<const __m128i*>(p)));
    auto pairs=_mm512_and_si512(_mm512_or_si512(v,_mm512_slli_epi32(v,12)),_mm512_set1_epi16(0x000f));
    return _mm512_and_si512(_mm512_or_si512(pairs,_mm512_slli_epi16(pairs,6)),splat(3));
}
inline Byte* exceptions(Byte* p,__mmask64 mask,Vec z){
    std::memcpy(p,&mask,8);
    _mm512_mask_compressstoreu_epi8(p+8,mask,z);
    return p+8+__builtin_popcountll(mask);
}
// dst has at least bound(w*h*3/2) bytes. Every group emits at most 65.
inline unsigned pack(const Byte* src,Byte* dst,unsigned w,unsigned h){
    Header header{magic,uint16_t(w),uint16_t(h),{}};
    Byte* p=dst+sizeof(header);
    for(unsigned k=0;k<3;k++){
        const unsigned s=k?2:1,n=(w/s)*(h/s),lag=first(w/s,n);
        Byte* start=p;
        std::memcpy(p,src,lag);p+=lag;
        unsigned i=lag;
        for(;i+64<=n;i+=64){
            auto v=load(src+i),z=zig(_mm512_sub_epi8(v,load(src+i-lag)));
            auto m0=_mm512_test_epi8_mask(z,z);
            if(!m0){*p++=0;continue;}
            if(__builtin_popcountll(m0)<=8){*p++=16;p=exceptions(p,m0,z);continue;}
            auto m2=_mm512_test_epi8_mask(z,splat(0xfc));
            if(!m2){*p++=2;put2(p,z);p+=16;continue;}
            if(__builtin_popcountll(m2)<=8){*p++=18;put2(p,z);p=exceptions(p+16,m2,z);continue;}
            auto m4=_mm512_test_epi8_mask(z,splat(0xf0));
            if(!m4){*p++=4;put4(p,z);p+=32;continue;}
            auto m6=_mm512_test_epi8_mask(z,splat(0xc0));
            if(__builtin_popcountll(m4)<=(m6?23:8)){*p++=20;put4(p,z);p=exceptions(p+32,m4,z);continue;}
            if(!m6){*p++=6;put4(p,z);put2(p+32,_mm512_srli_epi16(z,4));p+=48;}
            else{*p++=8;write(p,v);p+=64;}
        }
        std::memcpy(p,src+i,n-i);p+=n-i;
        header.length[k]=unsigned(p-start);
        src+=n;
    }
    std::memcpy(dst,&header,sizeof(header));
    return unsigned(p-dst);
}
inline Vec residual(const Byte*& p,unsigned tag){
    unsigned width=tag&15;
    Vec z=_mm512_setzero_si512();
    if(width==2)z=get2(p);
    if(width>=4){
        z=get4(p);
        if(width==6)z=_mm512_or_si512(z,_mm512_slli_epi16(get2(p+32),4));
    }
    p+=8*width;
    if(tag&16){
        __mmask64 mask;
        std::memcpy(&mask,p,8);
        z=_mm512_mask_expandloadu_epi8(z,mask,p+8);
        p+=8+__builtin_popcountll(mask);
    }
    return unzig(z);
}
// A guarded or narrow region is restored to private contiguous memory.
// Normal regions can be restored directly into a complete camera, with
// masked spans when a 64-byte group crosses a row boundary.
template<bool direct> inline void restore(const Byte* src,Byte* dst,unsigned pitch,unsigned w,unsigned h){
    const unsigned n=w*h,lag=first(w,n);
    std::memcpy(dst,src,lag);
    src+=lag;
    Byte* out=dst+(direct?pitch:lag);
    unsigned x=0,i=lag;
    for(;i+64<=n;i+=64){
        unsigned tag=*src++;
        Vec v;
        if(tag==8){v=load(src);src+=64;}
        else v=residual(src,tag);
        if(direct&&x+64>w){
            const __mmask64 a=(uint64_t(1)<<(w-x))-1;
            if(tag!=8){
                auto prior=_mm512_maskz_loadu_epi8(a,out-pitch);
                prior=_mm512_mask_loadu_epi8(prior,~a,out-w);
                v=_mm512_add_epi8(prior,v);
            }
            _mm512_mask_storeu_epi8(out,a,v);
            _mm512_mask_storeu_epi8(out+pitch-w,~a,v);
        }else{
            if(tag!=8)v=_mm512_add_epi8(load(out-(direct?pitch:lag)),v);
            write(out,v);
        }
        out+=64;
        if(direct){
            x+=64;
            if(x>=w&&i+64<n){x-=w;out+=pitch-w;}
        }
    }
    if(i<n)std::memcpy(out,src,n-i);
}
#pragma GCC pop_options
}
