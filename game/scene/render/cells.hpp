#pragma once
#include "simd.hpp"
namespace peri::met {
// A periodic basis for sub-grid convection. The table contains only a smooth
// distance to lobes in a 3D packing. Density, erosion, advection, extent and
// optical response are evaluated at the world point on each ray.
inline F packing(V p){
    // Body-centred close packing. Distance to the two neighbouring
    // sublattices, smoothly joined in their narrow overlap.
    V d=V(frac(p.x),frac(p.y),frac(p.z))-V(.5f);
    V other=absV(d)-V(.5f);
    F a=dot(d,d)-.133f,b=dot(other,other)-.118f;
    F join=hi(0,.039f-absF(a-b));
    return (sq(join)*6.4102564f-lo(a,b))*7.72f;
}
struct Lobes {
    static constexpr int side=64,period=8;
    struct Seed {float x,y,z,r;};
    alignas(64) float field[side*side*side];
    Lobes(){
        uint32_t s=0x1e2376fu;
        auto value=[&](){
            s=(s^(s>>13))*0x5bd1e995u+0x9e3779b9u;
            return (s>>9)*(1.f/8388608);
        };
        Seed cells[period][period][period];
        for(auto& row:cells)for(auto& col:row)for(auto& a:col)
            a={.109f+.782f*value(),.109f+.782f*value(),.109f+.782f*value(),.382f+.276f*value()};
        for(int z=0;z<side;z++)for(int y=0;y<side;y++)for(int x=0;x<side;x++){
            int i=x/8,j=y/8,k=z/8;
            float ax=x*.125f-i,ay=y*.125f-j,az=z*.125f-k;
            float a=2.f,b=2.f;
            for(int w=-1;w<=1;w++)for(int v=-1;v<=1;v++)for(int u=-1;u<=1;u++){
                const auto& c=cells[(w+k)&7][(v+j)&7][(u+i)&7];
                float dx=c.x+u-ax,dy=c.y+v-ay,dz=c.z+w-az;
                float d=dx*dx+dy*dy+dz*dz-c.r*c.r;
                if(d<a){b=a;a=d;}else if(d<b)b=d;
            }
            float q=std::max(.0f,.133f-b+a);
            float h=a-q*q*(.25f/.133f);
            field[x+64*y+4096*z]=std::clamp(-3.01f*h,-1.f,1.f);
        }
    }
    inline F sample(V p)const{
        auto wrap=[](I x){return x&ivec(63);};
        auto read=[&](I n){
#if defined(__AVX512F__)
            return F(_mm512_i32gather_ps(n,field,4));
#else
            return F(_mm512_i32gather_ps(field,n,4));
#endif
        };
        F ax=floorF(p.x),ay=floorF(p.y),az=floorF(p.z);
        I x=toI(ax),y=toI(ay),z=toI(az),one=ivec(1);
        I x0=wrap(x),x1=wrap(addi(x,one));
        I y0=muli(wrap(y),64),y1=muli(wrap(addi(y,one)),64);
        F u=p.x-ax,v=p.y-ay,w=p.z-az;
        auto pair=[&](I n){return mix(read(addi(n,x0)),read(addi(n,x1)),u);};
        auto face=[&](I k){
            I b=muli(wrap(k),4096);
            return mix(pair(addi(b,y0)),pair(addi(b,y1)),v);
        };
        return mix(face(z),face(addi(z,one)),w);
    }
};
inline const Lobes& lobes(){
    static const Lobes instance;
    return instance;
}
}
