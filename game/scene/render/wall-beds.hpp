#pragma once
// Included after canyon-strata.hpp inside peri::geo. The ledges of a bare canyon wall, 3 m to a third of a metre thick: each bed stands out by its own hardness, its upper edge takes light, below it is an undercut in shade.
// Tilt and light only; the shape of the land stays. One function for the land and for whatever is carved into it (a1e7's towns), so that both show the same beds.
#include "fine-beds.hpp"
namespace wallbeds {
struct Ledges {F tilt=F(0.f),light=F(1.f);};      // tilt: up the wall, as a slope; light: factor
// z: metres above the sea along the beds, bent as canyonstrata::sway bends them; p: the point without its height, solid: with it; wide: pixel on the ground, high: pixel along the height
inline Ledges ledges(const Frame& f,V solid,F z,F wide,F high){
    Ledges o;if(!any(high<2.2f))return o;
    const auto at=[&](double metres,int salt){return landcover9::field(f,solid,metres,salt,wide);};
    // beds of uneven thickness: the height is stretched and squeezed before it is cut, never folded over
    const auto wave=[](F x){const F t=x-floorF(x),h=t-.5f;return sel(h<0.f,16.f*t*(.5f-t),16.f*h*(h-.5f));};
    const F uneven=z+.55f*wave(z*(1.f/7.3f))+.16f*wave(z*(1.f/2.1f)+.31f)+.34f*at(9.4,170)+.12f*at(2.6,171)+.04f*at(.7,172);
    const finebeds::Level level{uneven,0.};
    // a ledge runs on for some tens of metres, then it has broken off
    const F lastA=smooth(-.40f,.20f,at(43.,173)),lastB=smooth(-.30f,.30f,at(14.,174)),lastC=smooth(-.25f,.35f,at(4.7,175));
    // Every bed: rim, the lit edge at its top, a tenth of its height; under, the shade below the bed above when that one stands out further: as high as that one is deep, softer downwards.
    const auto bed=[&](double metres,int salt,F deep){
        struct {F rim=F(0.f),under=F(0.f),own=F(0.f);} r;const F seen=smooth(float(metres)*.7f,float(metres)*.15f,high);if(!any(seen>0.f))return r;
        const F q=finebeds::turns(level,metres),i=floorF(q),t=q-i;const I n=toI(i);
        const auto one=[&](int k){I h=addi(muli(addi(n,ivec(k)),0x1f123bb5),ivec(salt*0x3d4d51cb));h=muli(addi(h,shr(h,15)),0x5bd1e995);h=addi(h,shr(h,13));return toF(shr(muli(h,0x2545f491),12))*(2.f/1048575.f)-1.f;};
        const F me=one(0),above=one(1),soft=high*float(1.2/metres);
        r.own=me*seen;r.rim=sat((me-above)*.9f)*sat(1.f-(1.f-t)/(.10f+soft))*(.10f/(.10f+soft))*seen;
        const F over=sat((above-me)*.75f)*deep,tall=.06f+.42f*over;      // height of the shade as a share of the bed
        r.under=smooth(0.f,.25f,over)*sat((t-(1.f-tall))/(tall*.55f+soft))*seen;return r;};
    const auto a=bed(3.1,176,.35f+.65f*lastA),b=bed(1.07,177,.25f+.75f*lastB),c=bed(.36,178,lastC);
    o.tilt=lastA*(1.3f*a.rim-.5f*a.under)+lastB*(1.0f*b.rim-.4f*b.under)+lastC*(.6f*c.rim-.3f*c.under);
    o.light=(1.f+.12f*a.own+.08f*lastB*b.own+.16f*a.rim)*(1.f-.55f*a.under)*(1.f-.42f*b.under)*(1.f-.28f*c.under);
    return o;
}
}
