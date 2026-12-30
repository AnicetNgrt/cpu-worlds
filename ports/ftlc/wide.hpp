// The clang vector helpers that FTLC does not have.
#ifndef FTL_WIDE
#define FTL_WIDE
#include <immintrin.h>
template<class V> inline __attribute__((always_inline)) V ftl_sqrt(V x){
    if constexpr(sizeof(V)<=8)return __builtin_sqrt(x);
    else{constexpr bool d=sizeof(x[0])==8;V r;
        if constexpr(sizeof(V)==64&&d){__m512d a;__builtin_memcpy(&a,&x,64);a=_mm512_sqrt_pd(a);__builtin_memcpy(&r,&a,64);}
        else if constexpr(sizeof(V)==64){__m512 a;__builtin_memcpy(&a,&x,64);a=_mm512_sqrt_ps(a);__builtin_memcpy(&r,&a,64);}
        else if constexpr(sizeof(V)==32&&d){__m256d a;__builtin_memcpy(&a,&x,32);a=_mm256_sqrt_pd(a);__builtin_memcpy(&r,&a,32);}
        else if constexpr(sizeof(V)==32){__m256 a;__builtin_memcpy(&a,&x,32);a=_mm256_sqrt_ps(a);__builtin_memcpy(&r,&a,32);}
        else if constexpr(d){__m128d a;__builtin_memcpy(&a,&x,16);a=_mm_sqrt_pd(a);__builtin_memcpy(&r,&a,16);}
        else{__m128 a;__builtin_memcpy(&a,&x,16);a=_mm_sqrt_ps(a);__builtin_memcpy(&r,&a,16);}
        return r;}}
template<class V> inline __attribute__((always_inline)) V ftl_floor(V x){
    if constexpr(sizeof(V)<=8)return __builtin_floor(x);
    else{constexpr bool d=sizeof(x[0])==8;V r;
        if constexpr(sizeof(V)==32&&d){__m256d a;__builtin_memcpy(&a,&x,32);a=_mm256_floor_pd(a);__builtin_memcpy(&r,&a,32);}
        else if constexpr(sizeof(V)==32){__m256 a;__builtin_memcpy(&a,&x,32);a=_mm256_floor_ps(a);__builtin_memcpy(&r,&a,32);}
        else if constexpr(sizeof(V)==16&&d){__m128d a;__builtin_memcpy(&a,&x,16);a=_mm_floor_pd(a);__builtin_memcpy(&r,&a,16);}
        else if constexpr(sizeof(V)==16){__m128 a;__builtin_memcpy(&a,&x,16);a=_mm_floor_ps(a);__builtin_memcpy(&r,&a,16);}
        else if constexpr(d){__m512d a;__builtin_memcpy(&a,&x,64);a=_mm512_floor_pd(a);__builtin_memcpy(&r,&a,64);}
        else{__m512 a;__builtin_memcpy(&a,&x,64);a=_mm512_floor_ps(a);__builtin_memcpy(&r,&a,64);}
        return r;}}
template<class V> inline __attribute__((always_inline)) auto ftl_any(V x){auto r=x[0];for(unsigned i=1;i<sizeof(V)/sizeof(x[0]);++i)r|=x[i];return r;}
template<class V> inline __attribute__((always_inline)) auto ftl_most(V x){auto r=x[0];for(unsigned i=1;i<sizeof(V)/sizeof(x[0]);++i)if(x[i]>r)r=x[i];return r;}
template<class V> inline __attribute__((always_inline)) auto ftl_least(V x){auto r=x[0];for(unsigned i=1;i<sizeof(V)/sizeof(x[0]);++i)if(x[i]<r)r=x[i];return r;}
#endif
