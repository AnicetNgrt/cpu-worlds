#pragma once
// Fine folds in the bands of Aurelia. Science: rules/aurelia.md, "Eddies too small for the cells".
// The weather sheet has cells of 49 km. Below that, the air is folded by a cube of simulated turbulence (simulate/eddies.cpp),
// at 600, 50 and 4 km. The renderer reads the sheet where the air came from, so every fine thread is a stretched piece of a real band.
// 1 unit = 1000 km, as in the game. Included by convection.hpp, after advection.hpp.
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <vector>
namespace peri::met {
struct Folds {
    static constexpr int n=64;                       // cells along the cube; one word a cell: x, y, z in 10 bits each
    std::vector<uint32_t> cube=std::vector<uint32_t>(n*n*n);
    Folds(){
        const char* path=std::getenv("PERI_EDDIES");FILE* f=path?std::fopen(path,"rb"):nullptr;
        const bool ok=f&&std::fread(cube.data(),4,cube.size(),f)==cube.size();if(f)std::fclose(f);
        if(!ok)throw std::runtime_error("PERI_EDDIES not readable");
    }
    static const Folds& get(){static const Folds all;return all;}
    // How far the air at p was carried during one turn of the eddies, in cube widths. p in cube widths.
    inline V moved(V p)const{
        p=p*float(n);const V low(floorF(p.x),floorF(p.y),floorF(p.z)),t=p-low;
        const I one=ivec(1),wrap=ivec(n-1);
        const I x0=toI(low.x)&wrap,y0=toI(low.y)&wrap,z0=toI(low.z)&wrap,x1=addi(x0,one)&wrap,y1=addi(y0,one)&wrap,z1=addi(z0,one)&wrap;
        auto at=[&](I x,I y,I z){
            const I w=_mm512_i32gather_epi32(addi(x,muli(addi(y,muli(z,n)),n)),cube.data(),4);
            return V(toF(w&ivec(1023)),toF(shr(w,10)&ivec(1023)),toF(shr(w,20)&ivec(1023)));
        };
        auto row=[&](I y,I z){return mix(at(x0,y,z),at(x1,y,z),t.x);};
        return (mix(mix(row(y0,z0),row(y1,z0),t.y),mix(row(y0,z1),row(y1,z1),t.y),t.z)-V(511.5f))*(.5f/511.5f);
    }
    // The place on the unit sphere whose sheet the air at n carries. The eddies ride on the two histories of the wind.
    inline V back(V n,const Transport& travel,const Drift& drift,F width)const{
        V p=n*16.f;
        for(float wide:{.0015f,.012f,.1f}){           // the smallest first: they ride on the larger ones
            const F fade=sat(wide/(6.f*width)-1.f);if(!any(fade>0))continue;
            const float turns=1/wide;
            const V m=moved((p-drift.a)*turns)*travel.one+moved((p-drift.b)*turns+V(.38f,.71f,.17f))*travel.two;
            p=p+m*(fade*wide);
        }
        return norm(p);
    }
};
}
