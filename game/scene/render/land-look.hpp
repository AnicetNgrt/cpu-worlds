// The surface of a land that was worked out step by step (land-sheet.hpp): the one place that says what it looks like, at every distance. Included by terrain.hpp inside peri::geo, after made-of.hpp.
// A pixel narrower than a cell runs the rules of materials/material.hpp on the state of the cell it stands in. A wider one takes the colour that planets/materials/region.cpp
// made for each cell with the same rules, as a mean over the pixel. A pixel under a hand wide takes only that colour. In between the two change places while they show the same. Snow lies on top at every distance and is in none of the three stored colours, so that it can melt.
#pragma once
namespace landlook {
using landsheet::Layer;
// The sun of this game is warm, and its picture has no white balance: a white sheet comes out as 230, 209, 192. The game's own snow and ground were painted bluer to make up for it.
// The rules give true colours, so they get the same correction here, once and for all of them. It goes when the camera has a white balance.
const V WHITE(.83f,.985f,1.10f);
struct Surface {F share=F(0.f),shape=F(0.f);madeof::Bare bare{V(0.f),V(0.f),F(1.f),F(1.f),F(0.f)};};      // share: how far the colour is that of such a land. shape: how far its small shapes are too
// snowy: share of the pixel that meets snow (land-snow.hpp). high: metres over the sea. up: the local vertical. face: the ground with every shape that the relief draws. drawn, standing: 0 to 1, share of the low plants and of the trees that stand here as shapes of their own.
inline Surface at(const Frame& f,V p,F high,V up,V face,V sun,F width,F drawn,F standing,F snowy){
    namespace rules=cw::material;
    Surface out;const auto here=f.landSheet.at(p,width);if(!any(here.inside>0.f))return out;
    out.share=here.inside;
    // Stony ground that low plants leave open, a gravel bar or a scree, is packed with stones of every size: the rules draw that bed however near it is, and the large ones stand on it as bodies (stones.hpp).
    // Crowns hide nothing of it from below, what grows on it stands there as shapes of the game, and snow buries it.
    const F crowns=here(Layer::tree_cover),low=sat((here(Layer::cover)-crowns)*(1.f/hi(1.f-crowns,.05f)));
    const F stony=smooth(3.f,5.f,here(Layer::grain))*smooth(.02f,.2f,here(Layer::loose))*smooth(.75f,.35f,low)*smooth(.7f,.2f,snowy),hand=hi(smooth(.03f,.10f,width),stony);auto& bare=out.bare;const float cell=float(landsheet::active.list[here.part[0].square].cell);
    const F near=here.has(Layer::red)?smooth(cell*1.5f,cell*.5f,width)*hand:F(0.f),swing=here(Layer::warmth_swing),warmth=here(Layer::warmth);
    // Crowns stand above the snow, and needles hide what lies under them.
    const F woods=here(Layer::tree_cover)*(1.f-standing),white=snowy*(1.f-woods*mix(F(.3f),F(.8f),here(Layer::needle_share)));
    out.shape=here.inside*hi(hi(smooth(.5f,2.f,width),stony),white);      // until the rules draw grass and stones as well as the game does, they stay the game's own up to a metre wide. Snow is ours however near: nothing of the ground below it shows through
    if(any(near<1.f)){
        const V far=here.colour();bare.colour=V(hi(far.x,0.f),hi(far.y,0.f),hi(far.z,0.f));
    }
    if(any(near>0.f)){
        rules::Spot s{};const auto put=[&](rules::F& to,Layer layer){to=here(layer).v;};
        put(s.loose,Layer::loose);put(s.grain,Layer::grain);put(s.sorting,Layer::sorting);put(s.roundness,Layer::roundness);put(s.soil,Layer::soil);put(s.dust,Layer::dust);put(s.wetness,Layer::wetness);put(s.ice,Layer::ice);put(s.rain,Layer::rain);
        put(s.cover,Layer::cover);put(s.plant_health,Layer::plant_health);put(s.lichen,Layer::lichen);s.trees=woods.v;s.cover=s.cover-(here(Layer::tree_cover)-woods).v;put(s.needles,Layer::needle_share);put(s.wind_e,Layer::wind_e);put(s.wind_n,Layer::wind_n);
        put(s.bed_e,Layer::bed_e);put(s.bed_n,Layer::bed_n);put(s.bed_thickness,Layer::bed_thickness);put(s.bed_height,Layer::bed_height);put(s.crack_spacing,Layer::crack_spacing);
        V no;s.bed_height=s.bed_height+(high-float(f.landSheet.own)-here.height<false>(no)).v;      // the beds stay level where the relief inside a cell cuts through them
        s.warmth=warmth.v;s.rock=rules::I(here.id(Layer::rock).kind);s.plant=rules::I(here.id(Layer::plant).kind);s.plants_drawn=hi(drawn,stony*smooth(.10f,.03f,width)).v;s.stones_drawn=madeof::lanes(.45f);
        s.nx=face.x.v;s.ny=face.y.v;s.nz=face.z.v;s.ux=up.x.v;s.uy=up.y.v;s.uz=up.z.v;if(here.has(Layer::sand))rules::sanded(s,here(Layer::sand).v,here(Layer::sand_grass).v);rules::in_season(s,swing.v);
        const madeof::Bare own=madeof::ask(s,f.crust.xyz,p,up,face,width,sun);
        bare={mix(bare.colour,own.colour,near),own.tilt*near,mix(F(1.f),own.sunlit,near),mix(F(1.f),own.open,near),own.rough*near};
    }
    if(any(white>0.f)){
        const auto c=rules::detail::snow_colour((warmth-swing).v,here(Layer::snow_age).v,here(Layer::snow_density).v);
        bare={mix(bare.colour,V(F(c.r),F(c.g),F(c.b)),white),bare.tilt*(1.f-white),mix(bare.sunlit,F(1.f),white),mix(bare.open,F(1.f),white),bare.rough*(1.f-white)};
    }
    const V balanced=bare.colour*WHITE;bare.colour=V(lo(balanced.x,.98f),lo(balanced.y,.98f),lo(balanced.z,.98f));
    return out;
}
}
