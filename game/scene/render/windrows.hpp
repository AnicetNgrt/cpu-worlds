#pragma once
#include "simd.hpp"
// The one pattern of everything that the wind lays in rows: ripples and streaks of sand, on the land sheet (land-sand.hpp) and on the older dunes (fields.hpp).
// It is drawn on a lattice of knots. Who calls it says where the lattice lies: x, y are the knot below, s, t the way from it to the next ones, 0 to 1.
namespace peri::windrows {
inline F part(I h,int k){return toF(_mm512_and_si512(shr(h,8*k),ivec(255)))*(1.f/256);}
inline I knot(I x,I y,int salt){return hash(addi(addi(muli(x,0x2c1b3c6d),muli(y,0x297a2d39)),ivec(salt*0x3d4d51cb)));}
// Soft patches as wide as the lattice, -1 to 1.
inline F patches(I x,I y,F s,F t,int salt){
    const auto at=[&](int i,int j){return part(knot(addi(x,ivec(i)),addi(y,ivec(j)),salt),0)*2.f-1.f;};const F a=ease(s);
    return mix(mix(at(0,0),at(1,0),a),mix(at(0,1),at(1,1),a),ease(t));
}
// Crests square to the direction fu, fv, of length 1 on the lattice, `waves` of them from knot to knot. Each knot has a place, a phase, a direction and a length of its own and reaches far along the crests but little across them:
// where two disagree a crest forks or ends. Six waves or more from knot to knot keep those places apart; closer together they join to rings and kinks. In between the crests only wander, too gently to close.
struct Crests {F co,si,size;};      // cosine and sine of the wave, 1 and 0 on a crest; size: 0 to 1, small only where a crest ends
inline Crests crests(I x,I y,F s,F t,F fu,F fv,F waves,int salt){
    const F s4=s*4.f,t4=t*4.f,i4=floorF(s4),j4=floorF(t4),wander=.08f*waves*(patches(x,y,s,t,salt+50)+.25f*patches(addi(muli(x,4),toI(i4)),addi(muli(y,4),toI(j4)),s4-i4,t4-j4,salt+51));
    F co(0.f),si(0.f);
    for(int n=0;n<9;n++){
        const int i=n%3-1,j=n/3-1;const I h=knot(addi(x,ivec(i)),addi(y,ivec(j)),salt);
        const F u=s-float(i)-.2f-.6f*part(h,0),v=t-float(j)-.2f-.6f*part(h,1),along=u*fu+v*fv,across=v*fu-u*fv,nigh=hi(0.f,1.f-1.1f*along*along-.59f*across*across);if(!any(nigh>0.f))continue;
        const F more=part(h,3)*16.f,turn=(part(h,3)-.5f)*.12f,length=.95f+.1f*(more-floorF(more)),phase=((along-turn*across)*waves*length+part(h,2)+wander)*6.2831853f,much=nigh*nigh;
        co=co+much*sine(phase+1.5707963f);si=si+much*sine(phase);
    }
    const F sure=sqrtF(co*co+si*si)+1.e-3f;return {co*(1.f/sure),si*(1.f/sure),smooth(0.f,.12f,sure)};
}
// Average a crest over the two projected sample intervals needed to
// resolve it. A full cycle has zero slope. On [0,1] the factorised
// series for sin(pi*x)/(pi*x) is exact at both ends.
inline F aperture(F x){
    const F t=x*x;
    return (1.f-t)*(1.f+t*(-.64493407f+t*(.16680835f+t*(-.02394347f+t*(.00220438f-.00014170f*t)))));
}
// Mean slope of cos(a - lean*cos(a))/2 over the footprint. Integrate
// the slope as the height difference at its ends, a +/- pi*span.
// The sum-to-product form also works at zero width without cancellation.
inline F rise(const Crests& c,F lean,F span){
    const F mid=-lean*c.co*sine(3.1415927f*span+1.5707963f);
    const F stretch=1.f+lean*c.si*aperture(span);
    const F tilt=c.si*sine(mid+1.5707963f)+c.co*sine(mid);
    return c.size*3.1415927f*stretch*aperture(lo(F(1.f),span*stretch))*tilt;
}
}
