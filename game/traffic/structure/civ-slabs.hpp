#pragma once
#include <algorithm>
#include <cmath>
#include <limits>
#ifdef __AVX2__
#include <immintrin.h>
#endif

namespace civ {
namespace boxframe {
// The other shapes also use the unit box before cutting arches and rooms
// out of it. Keep the same ordered face tests for nonfinite coordinates.
template<class Span,class P>
inline void planes(Span& s,P p,P d){
    s.plane({1,0,0},1,p,d);s.plane({-1,0,0},1,p,d);
    s.plane({0,1,0},1,p,d);s.plane({0,-1,0},1,p,d);
    s.plane({0,0,1},1,p,d);s.plane({0,0,-1},1,p,d);
}

#ifdef __AVX2__
template<bool Box=false,class Span>
inline bool clip(Span& s,__m256d pos,__m256d ray,double from=0,double to=0){
    const auto one=_mm256_set1_pd(1.),sign=_mm256_set1_pd(-0.);
    const auto speed=_mm256_andnot_pd(sign,ray),offset=_mm256_andnot_pd(sign,pos);
    const auto limit=_mm256_set1_pd(std::numeric_limits<double>::max());
    const auto finite=_mm256_and_pd(_mm256_cmp_pd(speed,limit,_CMP_LE_OQ),_mm256_cmp_pd(offset,limit,_CMP_LE_OQ));
    if(_mm256_movemask_pd(finite)!=15)return false;
    const auto parallel=_mm256_cmp_pd(speed,_mm256_set1_pd(1e-15),_CMP_LT_OQ);
    if(_mm256_movemask_pd(_mm256_and_pd(parallel,_mm256_cmp_pd(offset,one,_CMP_GT_OQ)))){
        s.a=1e30;s.b=-1e30;
        return true;
    }
    // Turn the axis with the ray so the negative face is always nearer.
    // Parallel axes impose no limit and never divide by zero.
    const auto side=_mm256_xor_pd(pos,_mm256_and_pd(ray,sign));
    if constexpr(Box){
        if(from>=0&&_mm256_movemask_pd(_mm256_cmp_pd(side,one,_CMP_GT_OQ))){
            s.a=1e30;s.b=-1e30;
            return true;
        }
    }
    const auto div=_mm256_blendv_pd(speed,one,parallel);
    const auto a=_mm256_div_pd(_mm256_add_pd(one,side),_mm256_or_pd(sign,div));
    const auto b=_mm256_div_pd(_mm256_sub_pd(one,side),div);
    alignas(32) double lo[4],hi[4];
    _mm256_store_pd(lo,_mm256_blendv_pd(a,_mm256_set1_pd(-1e30),parallel));
    _mm256_store_pd(hi,_mm256_blendv_pd(b,_mm256_set1_pd(1e30),parallel));
    s.b=std::min({s.b,hi[0],hi[1],hi[2]});
    if constexpr(Box){
        // A plain box cannot reveal another surface after its entrance.
        // Leave the normal untouched when this ray will reject it.
        const double t=std::max({s.a,lo[0],lo[1],lo[2]});
        if(!(t>from&&t<s.b)||t>=to){s.a=t;return true;}
    }
    // A tie at an edge keeps the X, Y, Z priority of the face tests.
    const int first=lo[0]>=lo[1]?0:1;
    const int k=lo[first]>=lo[2]?first:2;
    if(lo[k]>s.a){
        s.a=lo[k];
        const double n=(_mm256_movemask_pd(ray)>>k)&1?1.:-1.;
        s.n={k==0?n:0.,k==1?n:0.,k==2?n:0.};
    }
    return true;
}
#endif
}

template<class Span,class P>
inline void slabs(Span& s,P p,P d){
#ifdef __AVX2__
    if(boxframe::clip(s,_mm256_setr_pd(p.x,p.y,p.z,0.),_mm256_setr_pd(d.x,d.y,d.z,0.)))return;
#endif
    boxframe::planes(s,p,d);
}

// All structural primitives start with the same ray in unit coordinates.
// Divide after each dot product to preserve the original rounding order.
template<class P> struct LocalRay {
#ifdef __AVX2__
    __m256d p,d;
    static P unpack(__m256d value){
        alignas(32) double x[4];
        _mm256_store_pd(x,value);
        return {x[0],x[1],x[2]};
    }
#else
    P p,d;
    static P unpack(P value){return value;}
#endif
    template<class Body> LocalRay(const Body& q,P e,P dir){
#ifdef __AVX2__
        const auto x=_mm256_setr_pd(q.u.x,q.v.x,q.w.x,0.);
        const auto y=_mm256_setr_pd(q.u.y,q.v.y,q.w.y,0.);
        const auto z=_mm256_setr_pd(q.u.z,q.v.z,q.w.z,0.);
        const auto h=_mm256_setr_pd(q.h.x,q.h.y,q.h.z,1.);
        const auto local=[&](P v){
            const auto a=_mm256_mul_pd(x,_mm256_set1_pd(v.x));
            const auto b=_mm256_mul_pd(y,_mm256_set1_pd(v.y));
            const auto c=_mm256_mul_pd(z,_mm256_set1_pd(v.z));
            return _mm256_div_pd(_mm256_add_pd(_mm256_add_pd(a,b),c),h);
        };
#else
        const auto local=[&](P v){return P{v.dot(q.u)/q.h.x,v.dot(q.v)/q.h.y,v.dot(q.w)/q.h.z};};
#endif
        p=local(e);d=local(dir);
    }
    P origin()const{return unpack(p);}
    P direction()const{return unpack(d);}
};

template<class Span,class Body,class P>
inline bool boxEntry(const Body& q,const LocalRay<P>& local,double from,double to,double& t,P& normal){
    Span s;
#ifdef __AVX2__
    if(!boxframe::clip<true>(s,local.p,local.d,from,to))
#endif
        boxframe::planes(s,local.origin(),local.direction());
    if(!s.ok()||!(s.a>from)||s.a>=to)return false;
    t=s.a;
    const P n=s.n;
    normal=(q.u*(n.x/q.h.x)+q.v*(n.y/q.h.y)+q.w*(n.z/q.h.z)).unit();
    return true;
}
}
