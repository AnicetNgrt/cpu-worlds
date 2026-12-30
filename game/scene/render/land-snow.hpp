#pragma once
// Snow on shapes finer than the cells of the sheet: the last of the fine shapes, over rock, stones and sand (land-detail.hpp). The sheet says how deep it lies in a cell, by planets/refine/snow.hpp.
// Here it fills small hollows level and thins over what stands up, the wind lays it in drifts across its way, walls shed it, and where it is thin the ground looks through.
namespace peri::landsheet {
constexpr int DRIFTS=3;
constexpr float DRIFT[DRIFTS]={14.f,3.6f,.9f},DRIFT_TALL[DRIFTS]={.045f,.04f,.03f};      // width of the drifts, and their height for each metre of width. The wind sets their direction, but half as strictly as water sets that of furrows
template<bool grad> inline Detail snowed(const Spot& at,Detail out){      // out: the bare ground, with rock, stones and sand
    const bool near=any(at.footprint<DRIFT[0]*.4f);
    if constexpr(!grad)if(!near&&!any(absF(out.height)>0.f))return out;
    const F lies=at.here(Layer::snow);if(!any(lies>.002f))return out;
    const F deep=lo(hi(lies,0.f),4.f),h=out.height,under=1.f/sqrtF(h*h+deep*deep+1.e-4f);
    F depth=deep*(1.f-h*under);V lean=out.slope*(-deep*(deep*deep+1.e-4f)*under*under*under);      // level where the shapes are lower than the snow is deep, bare on top of taller ones
    F unseen(0.f),blur(0.f);
    if(near||grad){
        const F e=at.here(Layer::wind_e),n=at.here(Layer::wind_n),speed=sqrtF(e*e+n*n+.01f);
        const V across=(V(at.eye.local[0].e)*e+V(at.eye.local[0].f)*n)*(.5f/speed);const F blown=sat(speed*(1.f/9.f));
        for(int k=0;k<DRIFTS;k++){
            const F tall=lo(.3f*depth,F(DRIFT[k]*DRIFT_TALL[k]))*blown,seen=smooth(DRIFT[k]*.4f,DRIFT[k]*.14f,at.footprint);
            if constexpr(grad){const F gone=1.f-seen*seen;unseen=unseen+.35f*tall*tall*gone;blur=blur+sq(tall*(3.f/DRIFT[k]))*gone;}
            if(!any(seen*tall>0.f))continue;
            const erosion::Cut q=erosion::furrows<grad>(at.eye.places.xyz,at.p,across,DRIFT[k],230+k);
            depth=depth+tall*seen*q.value;if constexpr(grad)lean=lean+(q.grad-at.up*dot(at.up,q.grad))*(tall*seen);
        }
    }
    out.height=h+depth-deep;
    if constexpr(grad){
        // White or not. A narrow ray sees the edge itself, a wide one the share measured on the 16 m snow of a mountain inside cells of 128 m. Walls over some 50 degrees hold nothing.
        const V wall=at.slope+out.slope;const F steep=sqrtF(dot(wall,wall)+.5f*out.rough),holds=1.f-ease(sat((steep-1.2f)/(.35f+1.4f*sqrtF(out.rough))+.5f));
        const F close=smooth(3.f,.4f,at.footprint),x=depth*(1.f/.07f),wide=1.f-1.f/(1.f+x*sqrtF(x)*(.75f+x)),edge=.02f+sqrtF(unseen);
        out.depth=depth*holds;out.snow=holds*mix(wide,sat((depth-.035f)*(.5f/edge)+.5f),close);
        out.slope=out.slope+lean*holds;const F grain=.04f+.08f*at.footprint;out.rough=mix(out.rough,out.rough*sq(grain/(grain+depth))+blur,out.snow);
    }
    return out;
}
}
