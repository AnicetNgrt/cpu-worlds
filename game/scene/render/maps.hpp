#pragma once
#include "relief.hpp"
#include "ephemeris.hpp"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unistd.h>
namespace peri {
inline V lightVector(ephemeris::Vector v){
    return V(float(v.x),float(v.y),float(v.z));
}
inline V uniform(Vec v){
    float r=1.f/std::sqrt(v.x*v.x+v.y*v.y+v.z*v.z);
    return V(v.x*r,v.y*r,v.z*r);
}
inline V sunlight(){
    if(ephemeris::enabled())return lightVector(ephemeris::sun().amber);
    return uniform(sunDir);
}
inline V key(){
    if(ephemeris::enabled())return lightVector(ephemeris::sun().key);
    return uniform({-.82f,.34f,-.085f});
}
}
#include "nightfall.hpp"
#include "night-ground.hpp"
namespace peri {
inline V inertial(V d){
    if(!ephemeris::enabled())return d;
    // The survey maps and the point catalogue are in the same inertial
    // frame. Texture coordinates never depend on the receiver's sun angle.
    const auto& f=ephemeris::axes(ephemeris::body(),ephemeris::time());
    return lightVector(f.x)*d.x+lightVector(f.y)*d.y+lightVector(f.z)*d.z;
}
inline V ringAxis(){return uniform(ringNormal);}
inline V ortho(V n){return V(-n.y,n.x,0);}
inline F maxComp(V v){return hi(v.x,hi(v.y,v.z));}
inline F signCopy(F scale,F x){return _mm512_xor_ps(_mm512_and_ps(x.v,_mm512_set1_ps(-0.f)),scale.v);}
inline F pow4(F x){return sq(sq(x));}
inline F pow8(F x){return sq(pow4(x));}
inline F pow16(F x){return sq(pow8(x));}
inline F pow32(F x){return sq(pow16(x));}
inline V clamp(V x){return V(sat(x.x),sat(x.y),sat(x.z));}
// Folding an octahedron maps normalized directions to a single 2D chart.
// End texels at the fold have the same normal from both adjacent faces.
inline V octDirection(F x,F y){
    F z=1-absF(x)-absF(y), t=hi(-z,0);
    return norm(V(x-signCopy(t,x),y-signCopy(t,y),z));
}
inline void octEncode(V n,F& u,F& v){
    F inv=1/(absF(n.x)+absF(n.y)+absF(n.z));
    F x=n.x*inv,y=n.y*inv;
    u=sel(n.z<0,signCopy(1-absF(y),x),x);
    v=sel(n.z<0,signCopy(1-absF(x),y),y);
}
struct Material {V c; F param;};
template<int N> struct Atlas {
    alignas(64) int map[N*N];
    template<class Shader> void init(Shader shader) {
        const F lane=_mm512_setr_ps(0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15);
        #ifdef _OPENMP
        #pragma omp parallel for schedule(static)
        #endif
        for(int y=0;y<N;y++){
            for(int x=0;x<N;x+=16){
                V n=octDirection((lane+x)*(2.f/(N-1))-1,y*(2.f/(N-1))-1);
                Material m=shader(n);
                auto byte=[](F x){return _mm512_cvtps_epi32((sat(x)*255.f).v);};
                I r=byte(m.c.x),g=byte(m.c.y),b=byte(m.c.z),a=byte(m.param);
                I low=_mm512_or_si512(r,_mm512_slli_epi32(g,8));
                I high=_mm512_or_si512(_mm512_slli_epi32(b,16),_mm512_slli_epi32(a,24));
                _mm512_store_si512((I*)(map+y*N+x),_mm512_or_si512(low,high));
            }
        }
    }
    void downsample(const Atlas<N*2>& fine) {
        for(int y=0;y<N;y++){
            for(int x=0;x<N;x++){
                const int* p=&fine.map[(y*2)*(N*2)+x*2];
                unsigned int a=p[0], b=p[1], c=p[N*2], d=p[N*2+1];
                auto average=[&](int shift) {
                    const unsigned int rb=0x00ff00ffu;
                    return (((((a>>shift)&rb)+((b>>shift)&rb)+((c>>shift)&rb)+((d>>shift)&rb)+0x20002u)>>2)&rb)<<shift;
                };
                map[y*N+x]=average(0)|average(8);
            }
        }
    }
    inline Material sample(V n)const{
        F u,v;octEncode(n,u,v);
        F x=sat(.5f+.5f*u)*(N-1),y=sat(.5f+.5f*v)*(N-1);
        I ix=toI(lo(x,N-2)),iy=toI(lo(y,N-2));
        F tx=x-toF(ix),ty=y-toF(iy);
        I index=addi(ix,muli(iy,N));
        auto get=[&](int off){return _mm512_i32gather_epi32(index,map+off,4);};
        I a=get(0),b=get(1),c=get(N),d=get(N+1);
        auto ch=[&](int s){
            auto un=[&](I i){return toF(_mm512_and_si512(shr(i,s),ivec(255)));};
            return mix(mix(un(a),un(b),tx),mix(un(c),un(d),tx),ty)*(1.f/255.f);
        };
        return {V(ch(0),ch(8),ch(16)),ch(24)};
    }
};

#include "galaxy.hpp"

// The only projected field is the integrated distant galactic radiance.
// Planet geometry, albedo, weather and light are evaluated in world space.
struct Maps {
    Relief relief;
    Atlas<4096> sky;
    #ifdef PERI_SKY_REV
    uint32_t checksum()const{
        uint64_t value=PERI_SKY_REV;
        for(size_t i=0;i<sizeof(sky.map)/sizeof(int);i+=2){
            uint64_t x;
            std::memcpy(&x,sky.map+i,8);
            value=_mm_crc32_u64(value,x);
        }
        return uint32_t(value);
    }
    bool cached(const char* root){
        char name[4096],temp[4128];
        int n=std::snprintf(name,sizeof(name),"%s/milky-%016llx.bin",root,PERI_SKY_REV);
        if(n<1||n>=int(sizeof(name)))return false;
        std::FILE* file=std::fopen(name,"rb");
        if(file){
            uint32_t expected=0;
            bool ok=std::fread(sky.map,sizeof(sky.map),1,file)==1&&
                    std::fread(&expected,4,1,file)==1&&std::fgetc(file)==EOF&&checksum()==expected;
            std::fclose(file);
            if(ok)return true;
        }
        sky.init(dust);
        std::snprintf(temp,sizeof(temp),"%s.%d.tmp",name,int(getpid()));
        file=std::fopen(temp,"wbx");
        if(file){
            auto sum=checksum();
            bool done=std::fwrite(sky.map,sizeof(sky.map),1,file)==1&&std::fwrite(&sum,4,1,file)==1;
            if(std::fclose(file)!=0||!done||std::rename(temp,name)!=0)unlink(temp);
        }
        return true;
    }
    #endif
    Maps(){
        relief.init();
        #ifdef PERI_SKY_REV
        if(const char* root=std::getenv("PERI_SKY_CACHE");root&&*root&&cached(root))return;
        #endif
        sky.init(dust);
    }
};
}
