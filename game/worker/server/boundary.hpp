#pragma once
#include <cstdint>
#include <immintrin.h>
#include <vector>
// One cache per independent AVC reference chain. Adjacent render windows
// overlap by 16 pixels on each side. Compare that whole guard and eight
// extra visible pixels. The edge grades are evidence, not reconstructed
// pixels. Fresh encoders and geometry changes cannot claim continuity.
class BoundaryHistory {
    std::vector<uint8_t> data;
    bool valid=false;
    static uint32_t grade(const uint8_t* src,int pitch,uint8_t* history,
                          int count,int rows){
        __m128i maximum=_mm_setzero_si128();
        unsigned last=0;
        for(int y=0;y<rows;y++,src+=pitch,history+=count){
            int x=0;
            for(;x+16<=count;x+=16){
                const __m128i a=_mm_loadu_si128(reinterpret_cast<const __m128i*>(src+x));
                const __m128i b=_mm_loadu_si128(reinterpret_cast<const __m128i*>(history+x));
                _mm_storeu_si128(reinterpret_cast<__m128i*>(history+x),a);
                const __m128i delta=_mm_or_si128(_mm_subs_epu8(a,b),_mm_subs_epu8(b,a));
                maximum=_mm_max_epu8(maximum,delta);
            }
            for(;x<count;x++){
                const unsigned a=src[x],b=history[x],d=a>b?a-b:b-a;
                if(d>last)last=d;
                history[x]=a;
            }
        }
        maximum=_mm_max_epu8(maximum,_mm_srli_si128(maximum,8));
        maximum=_mm_max_epu8(maximum,_mm_srli_si128(maximum,4));
        maximum=_mm_max_epu8(maximum,_mm_srli_si128(maximum,2));
        maximum=_mm_max_epu8(maximum,_mm_srli_si128(maximum,1));
        const unsigned m=_mm_cvtsi128_si32(maximum)&255;
        const unsigned peak=m>last?m:last;
        return (peak>1)+(peak>6)+(peak>15);
    }
public:
    void forget(){valid=false;}
    uint32_t measure(const uint8_t* pixels,int w,int h,bool key){
        if(w<32||h<32){forget();return 255;}
        constexpr int size=24;
        const int pitch=w*3,side=h*size*3,cap=size*pitch;
        const size_t total=size_t(side+cap)*2;
        if(data.size()!=total){data.resize(total);valid=false;}
        auto* p=data.data();
        const uint32_t left=grade(pixels,pitch,p,size*3,h);
        const uint32_t right=grade(pixels+pitch-size*3,pitch,p+side,size*3,h);
        const uint32_t top=grade(pixels,pitch,p+2*side,cap,1);
        const uint32_t bottom=grade(pixels+pitch*(h-size),pitch,p+2*side+cap,cap,1);
        const uint32_t mask=key||!valid?255:left|(right<<2)|(top<<4)|(bottom<<6);
        valid=true;
        return mask;
    }
};
