#pragma once
// The split renderer has already proved that a 64-pixel span is unobstructed.
// Native assembly supplies radiance only. Keep the camera, light and film code.
#if defined(PERI_PACKED_SKY) && defined(__AVX512F__) && defined(__x86_64__) && defined(__ELF__) && defined(__GNUC__) && !defined(__FAST_MATH__) && !defined(PERI_SKY_ASM_OFF)
#define PERI_SKY_ASM_READY 1
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <immintrin.h>
#include "sky-native.hpp"
namespace peri::sky_worker {
extern "C" void worker_peri_atlas16(const void*,void*,size_t,const void*);
extern "C" void worker_peri_starsincident16(const void*,void*,size_t,const void*,const void*);
extern "C" void worker_peri_stars16(const void*,void*,size_t,const void*);
extern "C" void worker_peri_giant16(const void*,void*,size_t,const void*);

inline bool enabled(){
    static const bool available=[](){
        
        // GCC and Clang include operating-system support for extended state.
        __builtin_cpu_init();
        return __builtin_cpu_supports("avx512f")&&__builtin_cpu_supports("avx512dq")&&
               __builtin_cpu_supports("avx512bw")&&__builtin_cpu_supports("avx512vl")&&
               __builtin_cpu_supports("avx512cd")&&__builtin_cpu_supports("avx2");
    }();
    // Require round-to-nearest, gradual underflow and masked exceptions.
    return available&&(_mm_getcsr()&0xffc0u)==0x1f80u;
}

struct Ray { V d; F width; };
struct Incident { V d; F width; V background; };
struct Index { const uint32_t *offsets,*ids; const void* table; };
struct Raster {
    Index index;
    int x,y;
    unsigned stride,mode;
    float forward[3],side[3],up[3],focal;
};
static_assert(sizeof(Ray)==256&&sizeof(Material)==256&&sizeof(V)==192);
static_assert(sizeof(Incident)==448&&offsetof(Incident,background)==256);
static_assert(sizeof(Index)==24&&sizeof(Raster)==80&&offsetof(Raster,focal)==76);

inline void xyz(float* dst,const V& v){
    dst[0]=v.x.v[0];dst[1]=v.y.v[0];dst[2]=v.z.v[0];
}

template<class Stars,class Eye,class Sheet>
inline bool span(const Atlas<4096>& map,const Stars& stars,const Eye* eye,const Sheet* sheet,
                 V row,V forward,V right,F lanes,int x,int w,float pixel,int y,Incident* out){
    static_assert(sizeof(stars.census.objects[0])==48);
    static_assert(sizeof(sheet->response[0])==76&&Sheet::rows==1&&Sheet::lanes==16);
    if(w!=1920||x<0||x>w-64||!(pixel>0&&pixel<=.55f/1080)||!enabled())return false;
    // The full detector without a prepared star sheet can need a sorted
    // union of several cells. Keep that uncommon path in the renderer.
    if(bool(eye)!=bool(sheet))return false;
    if(sheet&&(x<sheet->box.left||x+64>sheet->box.right||y<sheet->box.top||
               y>=sheet->box.bottom||(x-sheet->box.left)%16))return false;
    alignas(64) Ray ray[4];
    alignas(64) V dirs[4],original[4];
    alignas(64) Material texel[4];
    for(int i=0;i<4;i++){
        const V d=norm(row+right*((lanes+F(2*(x+i*16)-w))*pixel));
        const V sky=inertial(d);
        const F width=2*pixel*dot(d,forward);
        if(!sheet){
            const V delta=sky-V(sky.x.v[8],sky.y.v[8],sky.z.v[8]);
            if(any(dot(delta,delta)>sq(F(.00825f))))return false;
        }
        original[i]=d;dirs[i]=sky;ray[i]={sky,width};
    }
    worker_peri_atlas16(dirs,texel,4,map.map);
    if(!sheet){
        const Index grid{stars.index.offsets.data(),stars.index.ids.data(),stars.census.objects.data()};
        worker_peri_starsincident16(ray,out,4,&grid,texel);
        for(int i=0;i<4;i++)out[i].d=original[i];
    }else{
        const int address=(x-sheet->box.left)/16+(y-sheet->box.top)*sheet->stride;
        const void* table=sheet->calibrated?static_cast<const void*>(sheet->response.data()):
                                           static_cast<const void*>(stars.census.objects.data());
        Raster view{{sheet->offsets.data()+address,sheet->ids.data(),table},x,y,4,sheet->calibrated?2u:1u,
                    {},{},{},eye->focal};
        xyz(view.forward,eye->forward);xyz(view.side,eye->side);xyz(view.up,eye->up);
        alignas(64) V light[4];
        worker_peri_stars16(ray,light,4,&view);
        for(int i=0;i<4;i++)out[i]={original[i],ray[i].width,photometry::diffuse(texel[i].c)+light[i]};
    }
    return true;
}

template<class Giant>
inline bool procedural(const Giant& g,V d,F pixel,V& color,F& depth,F rings){
    if(!enabled())return false;
    // The worker has already rejected active pressure fields and computed
    // ring shadow in the live frame. Scene parameters are broadcast vectors.
    alignas(64) float params[16];
    xyz(params,g.o);xyz(params+3,g.axis);xyz(params+6,g.k);
    xyz(params+9,g.u);xyz(params+12,g.v);params[15]=g.time;
    struct Packet { V direction; F width; V rgb; F depth,rings; };
    struct Output { V rgb; F depth; };
    static_assert(sizeof(Packet)==576&&sizeof(Output)==256);
    const Packet in{d,pixel,color,depth,rings};
    Output result;
    worker_peri_giant16(&in,&result,1,params);
    color=result.rgb;depth=result.depth;
    return true;
}
}
#endif

