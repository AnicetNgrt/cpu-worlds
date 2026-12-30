#pragma once
// Ripples of blown sand. Included by land-detail.hpp. The dunes themselves are in the sheet (planets/simulate/dunes.cpp).
namespace peri::landsheet {
// How far the ground here is dry, bare sand that the wind moves: 0 to 1.
inline F blown(const Here& here){
    const F out=smooth(.1f,.5f,here(Layer::sand));if(!any(out>0.f))return out;
    return out*smooth(.4f,.1f,here(Layer::sand_grass))*smooth(.6f,.4f,here(Layer::wetness))*smooth(.04f,0.f,here(Layer::snow));
}
constexpr float WAVE=.12f;      // metres from ripple to ripple
template<bool grad> inline void ripples(const Spot& at,Detail& out){
    const float limit=.5f*WAVE;if constexpr(!grad)if(!any(at.footprint<limit))return;
    const F clean=blown(at.here);if(!any(clean>0.f))return;
    const Eye::Local& wide=at.eye.local[0];const V blows=V(wide.e)*at.here(Layer::wind_e)+V(wide.f)*at.here(Layer::wind_n),level=blows-at.up*dot(at.up,blows);const F speed=len(level);const V wind=level*(1.f/hi(speed,.1f));
    // Ripples: long gentle side toward the wind, short steep side behind the crest. The slope turns them downhill (Howard 1977), behind a crest they are lower and closer, and a sliding face has none.
    const F lee=smooth(.05f,.35f,at.steep*dot(at.fall,wind)),there=clean*smooth(1.f,3.f,speed)*smooth(.58f,.5f,at.steep),seen=there*smooth(limit,.35f*limit,at.footprint);
    const float size=.055f;      // height of a ripple against its length
    if constexpr(grad)out.rough=out.rough+(there-there*seen)*sq(size*3.1416f)*.6f;
    if(!any(seen>0.f))return;
    const V along=wind+at.fall*at.steep,flow=along*(1.f/hi(len(along),.1f));const F often=(1.f+.6f*lee)*(1.f/WAVE);      // waves for each metre
    // Knots a metre apart, each with a place and a phase of its own; between them crests join or end.
    const float knots=float(active.list[0].cell);const F du=dot(V(wide.e),at.p)*(wide.inv[0]*knots)+wide.part[0][0]*knots,dv=dot(V(wide.f),at.p)*(wide.inv[0]*knots)+wide.part[1][0]*knots,i=floorF(du),j=floorF(dv),s=du-i,t=dv-j;
    const F left=sel(s<.5f,F(-1.f),F(0.f)),low=sel(t<.5f,F(-1.f),F(0.f));const I x=addi(toI(i+left),ivec(int(wide.whole[0][0])*int(knots))),y=addi(toI(j+low),ivec(int(wide.whole[1][0])*int(knots)));
    const F fu=dot(V(wide.e),flow),fv=dot(V(wide.f),flow);F co(0.f),si(0.f);
    for(int n=0;n<4;n++){
        const I h=hash(addi(muli(addi(x,ivec(n&1)),0x2c1b3c6d),muli(addi(y,ivec(n>>1)),0x297a2d39)));const auto part=[&](int k){return toF(_mm512_and_si512(shr(h,8*k),ivec(255)))*(1.f/256);};
        const F u=s-left-float(n&1)-.4f-.2f*part(0),v=t-low-float(n>>1)-.4f-.2f*part(1),lean=(part(3)-.5f)*.3f,phase=((u*(fu-lean*fv)+v*(fv+lean*fu))*often+part(2))*6.2831853f,nigh=sq(hi(0.f,1.f-1.23f*(u*u+v*v)));
        co=co+nigh*sine(phase+1.5707963f);si=si+nigh*sine(phase);
    }
    const F strong=sqrtF(co*co+si*si)+1.e-3f;co=co*(1.f/strong);si=si*(1.f/strong);const F high=seen*smooth(0.f,.35f,strong)*(1.f-.5f*lee)*(.5f*size);
    out.height=out.height+high*(co+.5f*si*co)*(1.f/often);
    if constexpr(grad)out.slope=out.slope+flow*(high*6.2831853f*(.5f*(co*co-si*si)-si));
}
}
