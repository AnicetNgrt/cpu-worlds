// The surface of a land that was worked out step by step (land-sheet.hpp): the one place that says what it looks like, at every distance. Included by terrain.hpp inside peri::geo, after made-of.hpp.
// A pixel narrower than a cell runs the rules of materials/material.hpp on the state of the cell it stands in. A wider one takes the colour that planets/materials/region.cpp
// made for each cell with the same rules, as a mean over the pixel, or the same rules where none is stored. A pixel under a hand wide takes only that colour. In between the two change places while they show the same. Snow lies on top at every distance and is in none of the three stored colours, so that it can melt.
#pragma once
namespace landlook {
using landsheet::Layer;
struct Surface {F share=F(0.f),shape=F(0.f),dune=F(0.f);madeof::Bare bare{V(0.f),V(0.f),F(1.f),F(1.f),F(0.f)};};      // share: how far the colour is that of such a land. shape: how far its small shapes are too. dune: open blown sand
// snowy: share of the pixel that meets snow (land-snow.hpp). high: metres over the sea. up: the local vertical. face: the ground with every shape that the relief draws. drawn: 0 to 1, share of the low plants that stand here as shapes of their own.
// Crowns are never painted here: this is the floor of the wood, and the wood itself is drawn over it at every distance (stands.hpp near, stand-optics.hpp farther, seedbed-light.hpp beyond).
inline Surface at(const Frame& f,V p,F high,V up,V face,V sun,F width,F drawn,F snowy,const landsheet::Bank& bank){
    namespace rules=cw::material;
    Surface out;const auto here=f.landSheet.at(p,width);if(!any(here.inside>0.f))return out;
    out.share=here.inside;out.dune=here.inside*landsheet::blown(here);
    // Stony ground that low plants leave open, a gravel bar or a scree, is packed with stones of every size: the rules draw that bed however near it is, and the large ones stand on it as bodies (stones.hpp).
    // Crowns hide nothing of it from below, what grows on it stands there as shapes of the game, and snow buries it.
    const F crowns=here(Layer::tree_cover),low=sat((here(Layer::cover)-crowns)*(1.f/hi(1.f-crowns,.05f)))*(1.f-bank.bare);
    // A river washes the fine grains out of its bars and rolls the rest: pebbles as wide as a thumb or wider. A cut bank is the earth of the valley floor, and it holds however steep it is.
    const F grain=mix(here(Layer::grain),hi(here(Layer::grain),5.f)+bank.size,bank.gravel),loose=mix(here(Layer::loose),hi(here(Layer::loose),1.f),bank.bare),round=mix(here(Layer::roundness),F(.8f),bank.gravel),soil=here(Layer::soil)*(1.f-bank.gravel);
    // Where no river washes it off, soil deeper than the stones buries them.
    const F earth=soil*hi(0.f,1.f-2.f*round)*F(rules::detail::exp2((9.9658f-grain).v));
    const F stony=smooth(3.f,5.f,grain)*smooth(1.6f,.4f,earth)*smooth(.02f,.2f,loose)*smooth(.75f,.35f,low)*smooth(.7f,.2f,snowy),hand=hi(smooth(.03f,.10f,width),stony);auto& bare=out.bare;const F cell=here.cell();
    const F near=here.has(Layer::red)?smooth(1.5f,.5f,width/cell)*hi(hand,out.dune):F(1.f),swing=here(Layer::warmth_swing)*landplants::half(up),warmth=here(Layer::warmth);
    const F white=snowy;
    out.shape=here.inside*hi(hi(hi(smooth(.5f,2.f,width),stony),white),out.dune);      // until the rules draw grass and stones as well as the game does, they stay the game's own up to a metre wide. Snow is ours however near: nothing of the ground below it shows through
    if(any(near<1.f)){
        // The stored mean of a cell holds its crowns too, in the colour that materials/material.hpp gives them. What is left without them is the floor.
        const F needles=here(Layer::needle_share);F held=lo(crowns,.85f);const auto crown=[](int k){const float* c=rules::detail::STUFF_COLOUR[k];return V(.42f*c[0],.42f*c[1],.42f*c[2]);};const F twigs=smooth(289.f,277.f,warmth-swing)*(1.f-needles);held=held*(1.f-.3f*twigs);const V far=here.colour(),wood=mix(mix(crown(rules::detail::leaf),V(.110f,.087f,.066f),twigs),crown(rules::detail::needle),needles);
        const auto floor=[&](F all,F tree){return hi(.70f*hi(all,0.f),(all-held*tree)*(1.f/(1.f-held)));};
        bare.colour=V(floor(far.x,wood.x),floor(far.y,wood.y),floor(far.z,wood.z));
    }
    if(any(near>0.f)){
        rules::Spot s{};const auto put=[&](rules::F& to,Layer layer){to=here(layer).v;};
        s.loose=loose.v;s.grain=grain.v;s.sorting=mix(here(Layer::sorting),F(.5f),bank.gravel).v;s.roundness=round.v;s.soil=soil.v;s.dust=(here(Layer::dust)*(1.f-hi(bank.gravel,bank.damp))).v;s.wetness=hi(here(Layer::wetness)*(1.f-bank.gravel),bank.damp).v;put(s.ice,Layer::ice);put(s.rain,Layer::rain);
        put(s.cover,Layer::cover);put(s.plant_health,Layer::plant_health);s.lichen=(here(Layer::lichen)*(1.f-bank.bare)).v;s.trees=madeof::lanes(0.f);s.cover=((F(s.cover)-crowns)*(1.f-bank.bare)).v;put(s.needles,Layer::needle_share);put(s.shrubs,Layer::shrub_share);put(s.wind_e,Layer::wind_e);put(s.wind_n,Layer::wind_n);
        put(s.bed_e,Layer::bed_e);put(s.bed_n,Layer::bed_n);put(s.bed_thickness,Layer::bed_thickness);put(s.bed_height,Layer::bed_height);put(s.crack_spacing,Layer::crack_spacing);
        V no;s.bed_height=s.bed_height+(high-float(f.landSheet.own)-here.height<false>(no)).v;      // the beds stay level where the relief inside a cell cuts through them
        s.warmth=warmth.v;{const auto rock=here.id(Layer::rock);s.rock=rules::I(rock.kind);s.next_rock=rules::I(rock.next);s.beside=rock.beside.v;}s.plant=rules::I(here.id(Layer::plant).kind);s.plants_drawn=hi(drawn,stony*smooth(.10f,.03f,width)).v;s.stones_drawn=madeof::lanes(.45f);
        const V laid=norm(mix(face,up,.8f*bank.bare));s.nx=laid.x.v;s.ny=laid.y.v;s.nz=laid.z.v;s.ux=up.x.v;s.uy=up.y.v;s.uz=up.z.v;rules::in_season(s,swing.v);if(here.has(Layer::sand))rules::sanded(s,here(Layer::sand).v,here(Layer::sand_grass).v);
        s.cover=s.cover*(1.f-out.dune*smooth(.3f,.03f,width)).v;      // the few plants of open sand stand on it as shapes: near by none is painted on the ground
        madeof::Bare own=madeof::ask(s,f.crust.xyz,p,up,face,width,sun);
        if(any(out.dune>0.f)){V lies;(void)here.height<true>(lies);own.colour=own.colour*mix(V(1.f,1.f,1.f),V(.74f,.70f,.70f),out.dune*landsheet::heavy(here,f.landSheet,p,up,lies-up*dot(up,lies),width));}
        bare={mix(bare.colour,own.colour,near),own.tilt*near,mix(F(1.f),own.sunlit,near),mix(F(1.f),own.open,near),own.rough*near};
    }
    if(any(white>0.f)){
        // The law is that of a smooth sheet. Drifts and grains swallow a tenth of the light in their own hollows; weeks of thaw pit the snow and bring out needles and dust: a quarter.
        const auto c=rules::detail::snow_colour((warmth-swing).v,here(Layer::snow_age).v,here(Layer::snow_density).v);const F keeps=.9f-.15f*smooth(5.f,40.f,here(Layer::snow_age))*smooth(262.f,274.f,warmth-swing);
        bare={mix(bare.colour,V(F(c.r),F(c.g),F(c.b))*keeps,white),bare.tilt*(1.f-white),mix(bare.sunlit,F(1.f),white),mix(bare.open,F(1.f),white),bare.rough*(1.f-white)};
    }
    bare.colour=V(lo(bare.colour.x,.98f),lo(bare.colour.y,.98f),lo(bare.colour.z,.98f));
    return out;
}
}
