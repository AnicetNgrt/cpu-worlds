#pragma once
#include <algorithm>
#include <cmath>
#include <limits>
#ifdef __AVX2__
#include <immintrin.h>
#endif

namespace civ {
// Intersect the ray with the six faces of a unit box in its local frame.
// Every solid supplies this same interval type, including those that
// subsequently cut arches and rooms out of it.
template<class Span,class P>
inline void slabs(Span& s,P p,P d){
#ifdef __AVX2__
    const auto one=_mm256_set1_pd(1.);
    const auto sign=_mm256_set1_pd(-0.);
    const auto ray=_mm256_setr_pd(d.x,d.y,d.z,1.);
    const auto pos=_mm256_setr_pd(p.x,p.y,p.z,0.);
    const auto speed=_mm256_andnot_pd(sign,ray);
    const auto offset=_mm256_andnot_pd(sign,pos);
    const auto limit=_mm256_set1_pd(std::numeric_limits<double>::max());
    const auto finite=_mm256_and_pd(_mm256_cmp_pd(speed,limit,_CMP_LE_OQ),_mm256_cmp_pd(offset,limit,_CMP_LE_OQ));
    if(_mm256_movemask_pd(finite)==15){
        // A parallel ray either misses the entire slab or contributes no
        // restriction. Do not divide by zero, even in a discarded lane.
        const auto parallel=_mm256_cmp_pd(speed,_mm256_set1_pd(1e-15),_CMP_LT_OQ);
        if(_mm256_movemask_pd(_mm256_and_pd(parallel,_mm256_cmp_pd(offset,one,_CMP_GT_OQ)))){
            s.a=1e30;s.b=-1e30;
            return;
        }
        const auto div=_mm256_blendv_pd(ray,one,parallel);
        const auto a=_mm256_div_pd(_mm256_sub_pd(one,pos),div);
        const auto b=_mm256_div_pd(_mm256_add_pd(one,pos),_mm256_xor_pd(sign,div));
        alignas(32) double lo[4],hi[4];
        _mm256_store_pd(lo,_mm256_blendv_pd(_mm256_min_pd(a,b),_mm256_set1_pd(-1e30),parallel));
        _mm256_store_pd(hi,_mm256_blendv_pd(_mm256_max_pd(a,b),_mm256_set1_pd(1e30),parallel));
        s.b=std::min({s.b,hi[0],hi[1],hi[2]});
        // At a corner keep the original X, Y, Z priority. The normal goes
        // on to determine the material, direct light and reflected rays.
        const int first=lo[0]>=lo[1]?0:1;
        const int k=lo[first]>=lo[2]?first:2;
        if(lo[k]>s.a){
            s.a=lo[k];
            const double n=(_mm256_movemask_pd(ray)>>k)&1?1.:-1.;
            s.n=P{k==0?n:0.,k==1?n:0.,k==2?n:0.};
        }
        return;
    }
#endif
    // Also covers a degenerate solid with a nonfinite local coordinate.
    s.plane({1,0,0},1,p,d);s.plane({-1,0,0},1,p,d);
    s.plane({0,1,0},1,p,d);s.plane({0,-1,0},1,p,d);
    s.plane({0,0,1},1,p,d);s.plane({0,0,-1},1,p,d);
}
}
