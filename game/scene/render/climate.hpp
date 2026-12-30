#pragma once
#include "rainfall.hpp"
#include "voxel.hpp"

namespace peri::geo::climate {
struct Air {
    F rain,temperature,sediment,convergence;
    Air lerp(Air b,F t)const{
        return {mix(rain,b.rain,t),mix(temperature,b.temperature,t),
                mix(sediment,b.sediment,t),mix(convergence,b.convergence,t)};
    }
};
inline Air interpolate(F u,F v,F latitude){
    constexpr int width=Planet::width,height=Planet::height,stride=Planet::stride;
    const auto& grid=annual().grid;
    F x=u*width;
    F y=v*(height-1);
    F ix=lo(floorF(x),width-1),iy=lo(floorF(y),height-2);
    I index=addi(toI(ix),muli(toI(iy),stride));
    auto get=[&](int k){
        I word=met::word(grid.data(),addi(index,ivec(k)));
        return Air{toF(word&ivec(255)),toF(shr(word,8)&ivec(255)),
                   toF(shr(word,16)&ivec(255)),toF(shr(word,24))};
    };
    Air a=get(0).lerp(get(1),x-ix).lerp(get(stride).lerp(get(stride+1),x-ix),y-iy);
    F cap=smooth(.99999f,.9961f,absF(latitude));
    constexpr float inv=1.f/255.f;
    return {mix(.24f,a.rain*inv,cap),a.temperature*inv,a.sediment*(cap*inv),mix(.52f,a.convergence*inv,cap)};
}
inline Air sample(V n){
    F u=frac(.5f+met::angle(n.x,n.z)*.15915494309f);
    F v=sat(.5f+met::angle(n.y,sqrtF(sq(n.x)+sq(n.z)))*.31830988618f);
    return interpolate(u,v,n.y);
}
}
