#pragma once
// Ripples of blown sand. Included by land-detail.hpp. The dunes themselves are in the sheet (planets/simulate/dunes.cpp).
namespace peri::landsheet {
// How far the ground here is dry, bare sand that the wind moves: 0 to 1.
inline F blown(const Here& here){
    const F out=smooth(.1f,.5f,here(Layer::sand));if(!any(out>0.f))return out;
    return out*smooth(.4f,.1f,here(Layer::sand_grass))*smooth(.6f,.4f,here(Layer::wetness))*smooth(.04f,0.f,here(Layer::snow));
}
template<bool grad> inline void ripples(const Spot& at,Detail& out){
    constexpr float LONGEST=.15f,HIGH=1.f/15.f,LEAN=.5f;      // metres from crest to crest; height against that; how much steeper the lee side is
    if constexpr(!grad)if(!any(at.footprint<.1f*LONGEST))return;
    const F clean=blown(at.here);if(!any(clean>0.f))return;
    if constexpr(grad)out.dune=clean;
    const Eye::Local& wide=at.eye.local[0];const V blows=V(wide.e)*at.here(Layer::wind_e)+V(wide.f)*at.here(Layer::wind_n),level=blows-at.up*dot(at.up,blows);const F speed=len(level);const V wind=level*(1.f/hi(speed,.1f));
    // Long gentle side toward the wind, short steep side behind the crest. The slope turns them downhill (Howard 1977). Wind is faster up a dune and grains jump farther: ripples grow toward its crest. Behind it they are lower and closer, and a sliding face has none.
    const F climbs=dot(at.slope,wind),lee=smooth(.05f,.35f,0.f-climbs),there=clean*smooth(1.f,3.f,speed)*smooth(.58f,.5f,at.steep);
    const F wave=lo(LONGEST,hi(.07f,.025f*speed*(1.f+2.f*hi(climbs,0.f))*(1.f-.4f*lee))),often=1.f/wave,strong=HIGH*(1.f-.5f*lee);
    const V along=wind+at.fall*at.steep,flow=along*(1.f/hi(len(along),.1f));
    const F tall=smooth(.1f,.04f,at.footprint*often);F seen=0.f,lean=0.f;
    if constexpr(grad){
        // A pixel covers more ground along the view. What counts is its width from crest to crest: four to a wave and all is drawn, two and nothing is. The steep side is a wave of half the length.
        const V flat=at.p-at.up*dot(at.up,at.p);const F down=sqrtF(hi(0.f,at.distance*at.distance-dot(flat,flat))),runs=dot(flat,flow)-down*dot(at.slope,flow),meets=hi(down+dot(flat,at.slope),.02f*at.distance);
        const F fits=wave/(at.footprint*sqrtF(1.f+sq(runs/meets)));seen=there*smooth(2.f,4.f,fits);lean=LEAN*smooth(4.f,8.f,fits);
        out.rough=out.rough+(there*there-seen*seen)*sq(strong*3.1416f)*.54f;
    }
    const F high=there*tall;if(!any((seen>0.f)|(high>0.f)))return;
    // Knots two metres apart, each with a place and a phase of its own. Between them crests fork or end.
    const float knots=.5f*float(active.list[0].cell);const F du=dot(V(wide.e),at.p)*(wide.inv[0]*knots)+wide.part[0][0]*knots,dv=dot(V(wide.f),at.p)*(wide.inv[0]*knots)+wide.part[1][0]*knots,i=floorF(du),j=floorF(dv),s=du-i,t=dv-j;
    const F left=sel(s<.5f,F(-1.f),F(0.f)),low=sel(t<.5f,F(-1.f),F(0.f));const I x=addi(toI(i+left),ivec(int(wide.whole[0][0])*int(knots))),y=addi(toI(j+low),ivec(int(wide.whole[1][0])*int(knots)));
    const F fu=dot(V(wide.e),flow),fv=dot(V(wide.f),flow);F co(0.f),si(0.f);
    for(int n=0;n<4;n++){
        const I h=hash(addi(muli(addi(x,ivec(n&1)),0x2c1b3c6d),muli(addi(y,ivec(n>>1)),0x297a2d39)));const auto part=[&](int k){return toF(_mm512_and_si512(shr(h,8*k),ivec(255)))*(1.f/256);};
        const F u=s-left-float(n&1)-.4f-.2f*part(0),v=t-low-float(n>>1)-.4f-.2f*part(1),turn=(part(3)-.5f)*.12f,phase=((u*(fu-turn*fv)+v*(fv+turn*fu))*(2.f*often)+part(2))*6.2831853f,nigh=sq(hi(0.f,1.f-1.23f*(u*u+v*v)));
        co=co+nigh*sine(phase+1.5707963f);si=si+nigh*sine(phase);
    }
    const F sure=sqrtF(co*co+si*si)+1.e-3f;co=co*(1.f/sure);si=si*(1.f/sure);const F size=smooth(0.f,.35f,sure)*strong*.5f;
    out.height=out.height+high*size*wave*co;
    if constexpr(grad){      // the wave cos(a - lean cos a): gentle up, steep down, and it averages to nothing
        const F bent=0.f-lean*co,c=sine(bent+1.5707963f),z=sine(bent);
        out.slope=out.slope-flow*(seen*size*6.2831853f*(1.f+lean*si)*(si*c+co*z));
    }
}
// Open sand at one point, 0 to 1, on a beach or a dune, for a plant or a stone that asks for its place.
inline float openSand(const Eye& eye){
    if(eye.inside<=0)return 0.f;
    const auto here=eye.at(V(0.f),F(0.f));const float wind=here.has(Layer::sand)?blown(here).v[0]:0.f;F far;if(!shoreNear(here,far))return wind;
    return std::max(wind,Strand(here,far).open(F(float(eye.ground()))).v[0]);
}
}
