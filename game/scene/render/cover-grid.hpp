#pragma once
#include "../core.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <immintrin.h>

namespace peri::geo {
// Project a ray's footprint onto the planet's seed grid. A ray contributes
// the same screen bounds and nearest distance to every cell it visits.
// The caller unions these marks, so their order and multiplicity do not matter.
template<class Mark>
inline void coverGrid(const double* eye,Vec ray,float far,Vec side,Vec along,double radius,double cell,
                      double width,double length,int nw,int nl,Mark mark){
    const double centre[]={eye[0]+double(ray.x)*far,eye[1]+double(ray.y)*far,eye[2]+double(ray.z)*far};
    auto face=[](double x,double y,double z){
        return x>y?(x>z?0:2):(y>z?1:2);
    };
#ifdef __AVX512F__
    // Keep an entire footprint in one chart only if no point can reach
    // either neighbouring face. Include a millimetre for rounding at
    // planetary radii. At a seam, select the face separately below.
    const int axis=face(std::abs(centre[0]),std::abs(centre[1]),std::abs(centre[2]));
    const int u=(axis+1)%3,v=(axis+2)%3;
    auto span=[](Vec d){return std::max({std::abs(d.x),std::abs(d.y),std::abs(d.z)});};
    const double margin=std::abs(centre[axis])-std::max(std::abs(centre[u]),std::abs(centre[v]));
    if(margin>2.*(width*span(side)+length*span(along))+.001){
        // Keep the double operations in order, even the division before
        // scaling a direction. A single cell can decide a blade of grass.
        const bool back=centre[axis]<0.;
        for(int p=-nw;p<=nw;p+=8){
            const auto across=_mm512_add_pd(_mm512_set1_pd(p),_mm512_setr_pd(0,1,2,3,4,5,6,7));
            const auto a=_mm512_set1_pd(width)*across/_mm512_set1_pd(nw);
            const __m512d base[]={_mm512_set1_pd(centre[0])+a*side.x,_mm512_set1_pd(centre[1])+a*side.y,
                                  _mm512_set1_pd(centre[2])+a*side.z};
            const unsigned active=(1u<<std::min(8,nw-p+1))-1u;
            __m512i prev=_mm512_setzero_si512();
            for(int q=-nl;q<=nl;q++){
                const double b=length*q/nl;
                const __m512d pt[]={base[0]+along.x*b,base[1]+along.y*b,base[2]+along.z*b};
                const auto r=_mm512_sqrt_pd(pt[0]*pt[0]+pt[1]*pt[1]+pt[2]*pt[2]);
                const auto scale=_mm512_set1_pd(radius)/(_mm512_set1_pd(cell)*r);
                auto index=[&](int k){
                    return _mm512_cvt_roundpd_epi32(pt[k]*scale,_MM_FROUND_TO_NEG_INF|_MM_FROUND_NO_EXC);
                };
                const auto i=index(u),j=index(v);
                // Screen bounds are identical for this ray. Emit a cell
                // only once in a horizontal run and skip vertical repeats.
                const auto cells=_mm512_or_si512(_mm512_cvtepu32_epi64(i),_mm512_slli_epi64(_mm512_cvtepu32_epi64(j),32));
                const auto left=_mm512_alignr_epi64(cells,cells,7);
                unsigned fresh=active&(1u|_mm512_cmpneq_epi64_mask(cells,left));
                if(q!=-nl)fresh&=_mm512_cmpneq_epi64_mask(cells,prev);
                prev=cells;
                alignas(32) int x[8],y[8];
                _mm256_store_si256(reinterpret_cast<__m256i*>(x),i);
                _mm256_store_si256(reinterpret_cast<__m256i*>(y),j);
                for(;fresh;fresh&=fresh-1){
                    int lane=__builtin_ctz(fresh);
                    mark(axis,back,x[lane],y[lane]);
                }
            }
        }
        return;
    }
#endif
    for(int q=-nl;q<=nl;q++)for(int p=-nw;p<=nw;p++){
        const double a=width*p/nw,b=length*q/nl;
        const double at[]={centre[0]+side.x*a+along.x*b,centre[1]+side.y*a+along.y*b,centre[2]+side.z*a+along.z*b};
        const double scale=radius/(cell*std::sqrt(at[0]*at[0]+at[1]*at[1]+at[2]*at[2]));
        const int k=face(std::abs(at[0]),std::abs(at[1]),std::abs(at[2]));
        mark(k,at[k]<0,int(std::floor(at[(k+1)%3]*scale)),int(std::floor(at[(k+2)%3]*scale)));
    }
}
}
