#pragma once
#include "land-river.hpp"
#include "erosion.hpp"
#include "rock-walls.hpp"
// Shapes finer than the cells of the sheet, down to 30 cm. They follow from the cell they stand in: its slope, its rock and beds, its loose ground, its plants, its water. No pattern that knows nothing of the land, and
// nothing wider than a cell: that is in the sheet. Every shape averages to nothing over its own width, so the cell keeps its height and a wide ray sees the cell. What a ray is too wide to see stays as roughness.
namespace peri::landsheet {
// What each kind of shape is told. Everything about rock, snow and stones comes from the sheet: at.here(bed_thickness), at.here(snow), at.here.id(rock).
struct Spot {
    const Here& here;const Eye& eye;
    V p,up;F footprint;      // metres from the eye's foot; the vertical; the width of the ray here, in metres
    F distance;              // from the eye to p, metres
    V slope;F height;        // of the sheet's ground, without any fine shape: metres for a metre; metres over the sea or lake
    F steep;V fall;          // the size of that slope and the level direction straight downhill, of length 1 (0 on level ground)
    mutable F u,v;mutable bool placed=false;      // where p is on the eye's grid (Eye::Grid), for shapes that stand still while the eye moves: only after place(), because most ground has no such shape
    void place()const{if(!placed)eye.across(p,u,v),placed=true;}
};
struct Detail {F height=0.f;V slope=V(0.f);F rough=0.f,snow=0.f,depth=0.f,sand=0.f,wet=0.f,dune=0.f;walls::Face wall{};};      // metres, metres for a metre, the mean square of the slopes that are too fine to draw; how much of the ray meets snow, and how deep that is, metres; share of open beach sand, and how wet it is (snow and depth only with grad, the last two without it only near); share of blown sand (only with grad)
// All fine shapes together. One function for each kind, in a file of its own, called here in the order in which nature makes them: rock faces, stones, sand, and snow over all.
//     template<bool grad> inline void add(const Spot& at,Detail& out);      // grad: slope and rough are asked for as well; the height must be the same to the bit without it
// The first line of each one leaves at once where no ray can see it, by footprint, or where the cell has nothing of it.
}
#include "land-shore.hpp"
#include "land-sand.hpp"
#include "land-snow.hpp"
namespace peri::landsheet {
// Rock faces: ground too steep to hold soil or snow, by the one rule for steep rock (rock-walls.hpp), with the rock, the beds and the cracks that the sheet has for this spot.
template<bool grad> inline void faces(const Spot& at,Detail& out){
    if(!any(hi(walls::bared(at.steep),walls::aprons(at.steep))>0.f)||!at.here.has(bed_start))return;
    const F share=smooth(.45f,.05f,at.here(loose));if(!any(share>0.f))return;
    walls::Rock here;here.hard=at.here(hardness);here.thick=at.here(bed_thickness);here.turn=at.here(crack_direction)*(1.f/22.5f);
    const I kind=at.here.id(rock).kind;const auto is=[&](int k){return _mm512_cmpeq_epi32_mask(kind,ivec(k));};      // rock from the melt has no beds, lava lies in sheets
    here.bedded=1.f-mask(F(.9f),is(1)|is(12)|is(13)|is(16))-mask(F(.5f),is(2)|is(3)|is(11));
    here.dip=at.here.way(bed_e,bed_n,at.up);here.start=at.here(bed_start)-dot(here.dip,at.p);      // the sheet has the height of the beds at every spot, dip and all
    out.wall=walls::stand<grad>(at.eye.places.xyz,at.p,at.up,at.height,walls::Lean{at.slope,F(0.f),F(40.f),F(40.f)},at.slope,F(0.f),V(0.f),at.footprint,here,share);
    out.height=out.height+out.wall.height;if constexpr(grad){out.slope=out.slope+out.wall.slope;out.rough=out.rough+out.wall.rough;}
}
template<bool grad> inline Detail detail(const Spot& at){Detail out;faces<grad>(at,out);strand<grad>(at,out);ripples<grad>(at,out);return snowed<grad>(at,out);}
template<bool grad> inline Detail detail(const Here& here,const Eye& eye,V p,V up,F footprint,F distance,V slope,F height){
    const V level=slope-up*dot(up,slope);const F steep=sqrtF(dot(level,level));
    return detail<grad>(Spot{here,eye,p,up,footprint,distance,level,height,steep,level*(-1.f/hi(steep,1.e-6f))});
}
// The eye stands on the fine shapes too, and on the water of a lake or river.
inline void settle(Eye& eye,Vec up){
    if(eye.inside<=0)return;
    const auto here=eye.at(V(0.f),F(0.f));V land(0.f);const F base=here.height<true>(land),lake=here.lakes();F all=base+detail<false>(here,eye,V(0.f),V(up),F(0.f),F(0.f),land,F(float(eye.own))-lake).height;
    const Reach river=rivers<false>(here,all,land);const Mask flows=river.flows(lake);const auto one=[](F v){return _mm512_cvtss_f32(v.v);};
    eye.fine=one(all-base);const float stage=one(sel(flows,river.level,lake));eye.water=stage>0.f?std::max(0.f,float(double(stage)-eye.ground())):0.f;eye.river=(flows&1)&&eye.water>0.f?one(river.away):1.e6f;
}
}
