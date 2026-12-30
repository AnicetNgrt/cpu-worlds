#pragma once
#include "simd.hpp"
#include <vector>
#include <algorithm>
namespace peri {

// Each packed height entry contains all four corners of its cell, so
// bilinear sampling needs only one vector gather during tracing.
struct Relief {
    static constexpr int N=1024;
    alignas(64) int map[N*N];
    alignas(64) int detail[N*N];

    static F noise2(F x,F y,int period){
        F u=x*period,v=y*period;
        F i=floorF(u),j=floorF(v),s=ease(u-i),t=ease(v-j);
        auto wrap=[=](I v){return _mm512_and_si512(v,ivec(period-1));};
        auto h=[](I x,I y){
            I b=addi(muli(x,13933),muli(y,519547));
            return toF(hash(addi(b,ivec(0x75afcda5))))*4.65661287e-10f;
        };
        I ia=wrap(toI(i)), ja=wrap(toI(j)),ib=wrap(addi(ia,ivec(1))),jb=wrap(addi(ja,ivec(1)));
        return mix(mix(h(ia,ja),h(ib,ja),s),mix(h(ia,jb),h(ib,jb),s),t);
    }
    void init(){
        const F lane=_mm512_setr_ps(0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15);
        std::vector<float> z(N*N), detailZ(N*N);
        #ifdef _OPENMP
        #pragma omp parallel for schedule(static)
        #endif
        for(int y=0;y<N;y++){
            for(int x=0;x<N;x+=16){
                F u=(lane+x)*(1.f/N),v=y*(1.f/N);
                F f=noise2(u,v,8)*.026f+noise2(u+.0935f,v+.582f,32)*.0057f;
                F a=u+f, b=v-.79f*f;
                F broad=noise2(a,b,8)*.46f+noise2(a+.023f,b+.067f,16)*.213f;
                F ridge=noise2(a,b,16)+noise2(a,b,32)*.46f+noise2(a,b,64)*.23f;
                F erosion=noise2(a,b,128)*.51f+noise2(a,b,256)*.28f+noise2(a,b,512)*.16f;
                F field=.517f+broad*.49f-.28f*absF(ridge)+erosion*.033f;
                F h=sat(field);
                F rough=field+erosion*.086f+.038f*noise2(u,v,512);
                _mm512_storeu_ps(z.data()+y*N+x,h.v);
                _mm512_storeu_ps(detailZ.data()+y*N+x,rough.v);
            }
        }
        #ifdef _OPENMP
        #pragma omp parallel for schedule(static)
        #endif
        for(int y=0;y<N;++y){
            for(int x=0;x<N;++x){
                int a=y*N+x,b=y*N+((x+1)&(N-1)),c=(a+N)&(N*N-1),d=(b+N)&(N*N-1);
                auto byte=[](float v){return unsigned(std::clamp(v*255.f+.5f,0.f,255.f));};
                map[a]=byte(z[a])|(byte(z[b])<<8)|(byte(z[c])<<16)|(byte(z[d])<<24);
                float rx=detailZ[b]-detailZ[y*N+((x-1)&(N-1))];
                float ry=detailZ[c]-detailZ[(a-N)&(N*N-1)];
                detail[a]=byte(.5f+rx*2.7f)|(byte(.5f+ry*2.7f)<<8)|(byte(detailZ[a])<<16)|(byte(z[a])<<24);
            }
        }
    }
    static inline I index(F x,F y){
        I i=_mm512_and_si512(toI(x),ivec(N-1));
        I j=_mm512_and_si512(toI(y),ivec(N-1));
        return addi(i,muli(j,N));
    }
    static inline F un(I val,int shift){
        return toF(_mm512_and_si512(shr(val,shift),ivec(255)))*(1.f/255.f);
    }
    inline F height(F u,F v)const{
        F x=floorF(u),y=floorF(v),tx=u-x,ty=v-y;
        I h=_mm512_i32gather_epi32(index(x,y),map,4);
        return mix(mix(un(h,0),un(h,8),tx),mix(un(h,16),un(h,24),tx),ty);
    }
    inline V normals(F u,F v)const{
        F x=floorF(u),y=floorF(v),tx=u-x,ty=v-y;
        I a=_mm512_i32gather_epi32(index(x,y),detail,4), b=_mm512_i32gather_epi32(index(x+1,y),detail,4);
        I c=_mm512_i32gather_epi32(index(x,y+1),detail,4), d=_mm512_i32gather_epi32(index(x+1,y+1),detail,4);
        auto get=[&](int bit){
            return mix(mix(un(a,bit),un(b,bit),tx),mix(un(c,bit),un(d,bit),tx),ty);
        };
        return V(get(0)-.5f,get(8)-.5f,get(16));
    }
};
}
