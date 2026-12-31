#pragma once
#include "windrows.hpp"
// Ripples of blown sand. Included by land-detail.hpp. The dunes themselves are in the sheet (planets/simulate/dunes.cpp).
namespace peri::landsheet {
// How far the ground here is dry, bare sand that the wind moves: 0 to 1.
inline F blown(const Here& here){
    const F out=smooth(.1f,.5f,here(Layer::sand));if(!any(out>0.f))return out;
    return out*smooth(.4f,.1f,here(Layer::sand_grass))*smooth(.6f,.4f,here(Layer::wetness))*smooth(.04f,0.f,here(Layer::snow));
}
// The lattice of windrows.hpp on the widest square of the sheet, `knots` along one of its cells.
struct Lattice {I x,y;F s,t;float cell;V e,f;};
inline Lattice lattice(const Eye& eye,V p,float knots){
    const Eye::Local& wide=eye.local[0];const F du=dot(V(wide.e),p)*(wide.inv[0]*knots)+wide.part[0][0]*knots,dv=dot(V(wide.f),p)*(wide.inv[0]*knots)+wide.part[1][0]*knots,i=floorF(du),j=floorF(dv);
    return {addi(toI(i),ivec(int(wide.whole[0][0])*int(knots))),addi(toI(j),ivec(int(wide.whole[1][0])*int(knots))),du-i,dv-j,float(active.list[0].cell)/knots,V(wide.e),V(wide.f)};
}
inline F patches(const Eye& eye,V p,float knots,int salt){const Lattice q=lattice(eye,p,knots);return windrows::patches(q.x,q.y,q.s,q.t,salt);}
inline windrows::Crests crests(const Eye& eye,V p,V flow,F often,float knots,int salt){const Lattice q=lattice(eye,p,knots);return windrows::crests(q.x,q.y,q.s,q.t,dot(q.e,flow),dot(q.f,flow),often*q.cell,salt);}
struct Blow {V wind;F speed,climbs,lee;};      // level, of length 1; m/s; how steeply the ground rises with it; 0 to 1, how far this is the side behind a crest
inline Blow blow(const Here& here,const Eye& eye,V up,V slope){
    const Eye::Local& wide=eye.local[0];const V blows=V(wide.e)*here(Layer::wind_e)+V(wide.f)*here(Layer::wind_n),level=blows-up*dot(up,blows);const F speed=len(level);const V wind=level*(1.f/hi(speed,.1f));const F climbs=dot(slope,wind);
    return {wind,speed,climbs,smooth(.05f,.35f,0.f-climbs)};
}
template<bool grad> inline void ripples(const Spot& at,Detail& out){
    constexpr float LONGEST=.17f,HIGH=1.f/15.f,LEAN=.8f;      // metres from crest to crest; height against that; how much steeper the lee side is
    if constexpr(!grad)if(!any(at.footprint<.1f*LONGEST))return;
    const F open=blown(at.here),clean=hi(open,out.sand*smooth(.35f,.05f,out.wet));if(!any(clean>0.f))return;      // the dry sand of a beach too
    if constexpr(grad)out.dune=open;
    // Long gentle side toward the wind, short steep side behind the crest. The slope turns them downhill (Howard 1977). Wind is faster up a dune and grains jump farther, coarse grains more so: there ripples are longer.
    // Behind the crest of a dune the air is slack and they are faint, and a sliding face has none.
    const Blow b=blow(at.here,at.eye,at.up,at.slope);const F there=clean*smooth(1.f,3.f,b.speed)*smooth(.52f,.42f,at.steep);
    F patch(0.f),gusts(1.f);if(any(at.footprint<.5f*LONGEST)){patch=patches(at.eye,at.p,40.f,300);gusts=smooth(-.7f,.2f,patches(at.eye,at.p,90.f,301));}      // 13 m: grains and wind are not the same everywhere; 6 m
    const F wave=lo(LONGEST,hi(.06f,.025f*b.speed*(1.f+2.f*hi(b.climbs,0.f))*(1.f-.4f*b.lee)*(1.f+.4f*patch)*(1.f+.35f*hi(at.here(Layer::grain)+2.f,0.f)))),often=1.f/wave,strong=HIGH*(1.f-.85f*b.lee)*(.35f+.65f*gusts);
    const V along=b.wind+at.fall*at.steep,flow=along*(1.f/hi(len(along),.1f));
    const F tall=smooth(.1f,.04f,at.footprint*often);F seen=0.f,lean=0.f;
    if constexpr(grad){
        // A pixel covers more ground along the view. What counts is its width from crest to crest: four to a wave and all is drawn, two and nothing is. The steep side is a wave of half the length.
        const V flat=at.p-at.up*dot(at.up,at.p);const F down=sqrtF(hi(0.f,at.distance*at.distance-dot(flat,flat))),runs=dot(flat,flow)-down*dot(at.slope,flow),meets=hi(down+dot(flat,at.slope),.02f*at.distance);
        const F fits=wave/(at.footprint*sqrtF(1.f+sq(runs/meets)));seen=there*smooth(2.f,4.f,fits);lean=LEAN*smooth(4.f,8.f,fits);
        out.rough=out.rough+(there*there-seen*seen)*sq(strong*3.1416f)*.61f;
    }
    const F high=there*tall;if(!any((seen>0.f)|(high>0.f)))return;
    const auto c=crests(at.eye,at.p,flow,often,500.f,302);
    out.height=out.height+high*c.size*strong*.5f*wave*c.co;
    if constexpr(grad)out.slope=out.slope-flow*(seen*strong*windrows::rise(c,lean));
}
// Share of the ground covered by dark heavy grains, magnetite and garnet: the wind carries the light quartz off first and leaves them in thin lines along the crests of the windward side.
inline F heavy(const Here& here,const Eye& eye,V p,V up,V slope,F width){
    const F near=smooth(.3f,.08f,width);if(!any(near>0.f))return F(0.f);
    const Blow b=blow(here,eye,up,slope);const F there=near*smooth(-.05f,.05f,b.climbs)*smooth(1.f,3.f,b.speed)*smooth(-.1f,.6f,patches(eye,p,50.f,303));if(!any(there>0.f))return F(0.f);
    const auto c=crests(eye,p,b.wind,F(1.f/.9f),80.f,304);return there*smooth(.55f,1.f,c.co*c.size);
}
// Open sand at one point, 0 to 1, on a beach or a dune, for a plant or a stone that asks for its place.
inline float openSand(const Eye& eye){
    if(eye.inside<=0)return 0.f;
    const auto here=eye.at(V(0.f),F(0.f));const float wind=here.has(Layer::sand)?blown(here).v[0]:0.f;F far;if(!shoreNear(here,far))return wind;
    return std::max(wind,Strand(here,far).open(F(float(eye.ground()))).v[0]);
}
}
