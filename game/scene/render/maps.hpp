#pragma once
#include "relief.hpp"
#include "directional-power.hpp"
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
#include "galaxy.hpp"

// Only the source vertices are serialised. Both a cache hit and a fresh
// integration produce the very same immutable, measured field.
template<int N> class Atlas {
    alignas(64) int map[N*N];
    footprint::DirectionalPower<N> light;
    void init(){
        const F lane=_mm512_setr_ps(0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15);
        #ifdef _OPENMP
        #pragma omp parallel for schedule(static)
        #endif
        for(int y=0;y<N;y++){
            for(int x=0;x<N;x+=16){
                V n=octDirection((lane+x)*(2.f/(N-1))-1,y*(2.f/(N-1))-1);
                Material m=dust(n);
                auto byte=[](F x){return _mm512_cvtps_epi32((sat(x)*255.f).v);};
                I r=byte(m.c.x),g=byte(m.c.y),b=byte(m.c.z),a=byte(m.param);
                I low=_mm512_or_si512(r,_mm512_slli_epi32(g,8));
                I high=_mm512_or_si512(_mm512_slli_epi32(b,16),_mm512_slli_epi32(a,24));
                _mm512_store_si512((I*)(map+y*N+x),_mm512_or_si512(low,high));
            }
        }
    }
    #ifdef PERI_SKY_REV
    uint32_t checksum()const{
        uint64_t value=PERI_SKY_REV;
        for(size_t i=0;i<sizeof(map)/sizeof(int);i+=2){
            uint64_t x;
            std::memcpy(&x,map+i,8);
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
            bool ok=std::fread(map,sizeof(map),1,file)==1&&
                    std::fread(&expected,4,1,file)==1&&std::fgetc(file)==EOF&&checksum()==expected;
            std::fclose(file);
            if(ok)return true;
        }
        init();
        std::snprintf(temp,sizeof(temp),"%s.%d.tmp",name,int(getpid()));
        file=std::fopen(temp,"wbx");
        if(file){
            auto sum=checksum();
            bool done=std::fwrite(map,sizeof(map),1,file)==1&&std::fwrite(&sum,4,1,file)==1;
            if(std::fclose(file)!=0||!done||std::rename(temp,name)!=0)unlink(temp);
        }
        return true;
    }
    #endif
    auto& vertices(){
        #ifdef PERI_SKY_REV
        if(const char* root=std::getenv("PERI_SKY_CACHE");root&&*root&&cached(root))return map;
        #endif
        init();
        return map;
    }
public:
    Atlas():light(vertices()){}
    Atlas(const Atlas&)=delete;
    Atlas& operator=(const Atlas&)=delete;
    const auto& packed()const{return map;}
    V sample(V n,F width)const{
        F u,v;octEncode(n,u,v);
        V power=light.read(u,v,absF(n.x)+absF(n.y)+absF(n.z),sq(width));
        return V(sqrtF(power.x),sqrtF(power.y),sqrtF(power.z));
    }
};

struct Maps {
    Relief relief;
    Atlas<4096> sky;
    Maps(){relief.init();}
};
}
