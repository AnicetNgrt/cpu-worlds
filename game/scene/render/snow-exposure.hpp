#pragma once
// Snow drifts and the soil visible between them. The chart is
// independent of vegetation, and never records a foreground layer.
namespace snowbed {
// Liquid-equivalent depth in the season ledger, the 14 mm e-fold of
// season::detail::cover and the soil skin from jointbed::evaluate.
inline constexpr float settled=.00285f,skin=.0065f;
// Move along the axis between this soil and this snow in *linear*
// reflectance. Do not recover the colour of the snow from the ratio
// of two small differences, independently for each channel. Soil may
// already contain red litter, a painted leaf or a layer of rock.
inline V separate(V rho,V base,V clean,F mean,F snow,F& drift){
    const F melt=sat((mean-snow)/hi(.025f,1.f-mean));
    // Removing a small amount of snow must not strip the soil pigment.
    // Interpolate to the exposed soil as a single material.
    const F lost=lo(sat((mean-snow)/hi(.18f,mean)),melt*3.35f);
    drift=sat((snow-mean)/hi(.002f,1.f-mean));
    return mix(mix(rho,base,lost),clean,drift);
}
// The compacted snow above a buried root screens the lower stem.
// The weather ledger stores mm of liquid water, not metres of snow.
inline F buried(F cover,F mm,F length){
    const F snowDepth=hi(0.f,mm)*settled;
    return lo(1.3f*length,snowDepth)*smooth(.015f,.62f,cover);
}

// Resolve the thinner layer where snow meets the substrate. Use the
// existing signed joint relief in metres. Only the mixed area changes,
// so dry gaps stay open and a continuous firn blanket stays covered.
struct Margin {
    F cover,soilGain;
    Margin(F area,F support,F chip,F mm,F airC,F moisture,F wet)
        :cover(area),soilGain(1.f){
        const F depth=settled*hi(0.f,mm);
        const F tip=chip/sqrtF(sq(chip)+sq(skin));
        const F opaque=depth/sqrtF(sq(depth)+sq(skin));
        const F rim=support*area*(1.f-area);
        cover=area-rim*mix(F(1.f),tip,opaque);
        // Only liquid melt wets an uncovered pore. Account for the wet
        // fraction already charged by seedbedLight::receive exactly once.
        const F thaw=smooth(-3.f,.5f,airC)*sat(moisture);
        const F addition=4.f*rim*(1.f-opaque)*hi(0.f,thaw-wet);
        soilGain=sq(1.f-.26f*addition/hi(.74f,1.f-.26f*wet));
    }
};
    inline F expose(const Frame& f,const Intersection& hit,V ng,F width,
        const terrestrial::Column& c,F height,F rock,F resolved,V& receiver,seedbedLight::Patch& film,
        alpine::Fragment& strata,F footprint,F roots,F shore,F wet){
        const F maskSoil=mask(sat(roots)*(1.f-sat(film.exposed))*
            (1.f-sat(hit.field.riverWet+hit.field.jet))*smooth(.09f,.74f,shore),resolved>0.f);
        if(!any((maskSoil>0.f)&(c.grass+c.trees>0.f)))return sat(c.frost);
        const F span=sqrtF(hi(1.e-10f,width*footprint));
        if(!any(span<2.35f))return sat(c.frost);
        const F frost=sat(c.frost);
        const F bare=maskSoil*smooth(0.f,.12f,c.grass+c.trees);
        F snow=frost;
        F soilGain=1.f;
        const F support=bare*smooth(.41f,.097f,span);
        if(any((support>0.f)&(snow>0.f)&(snow<1.f))){
            const auto pack=season::field(hit.up,height-7790.f,ephemeris::seasonStands);
            const F tip=hit.field.jointChip*smooth(.093f,.016f,span);
            const Margin edge(snow,support,tip,pack.snowMm,pack.airC,pack.moisture,wet);
            snow=edge.cover;
            soilGain=edge.soilGain;
        }
        const auto vary=(absF(snow-frost)>1.e-7f)&(resolved>0.f)&(bare>0.f);
        if(any(vary)){
            // Removing snow reveals the mineral share of the same column.
            const F stone=sat(c.rock/hi(.0001f,1.f-frost));
            const V base=mix(c.soil*c.soil*soilGain,c.bedrock*c.bedrock,stone);
            // Archived rays can carry a premixed floor without the
            // terrestrial palette. They use the neutral granular limit.
            const V clean=sel(c.snow.y>.3f,c.snow,V(.903f,.909f,.917f));
            F drift;
            V rho=separate(receiver*receiver,base,clean*clean,frost,snow,drift);
            const F remain=1.f-mask(drift,vary);
            // Bury the colour transfer of duff and lichen as well as
            // their visible area. The exposed mineral above stays.
            film.coverage=film.coverage*remain;
            film.transfer=film.transfer*remain;
            film.carpet=film.carpet*remain;
            strata.gain=mix(V(1.f),strata.gain,remain);
            receiver=sel(vary,terrestrial::rootPower(rho),receiver);
        }

        const F stone=hi(sat(rock),sat(c.rock));
        const F soil=smooth(.68f,.86f,dot(ng,hit.up))*smooth(7790.5f,7793.5f,height)*
            smooth(.4f,.05f,hit.field.riverWet)*(1.f-smooth(.62f,.97f,stone));
        const F free=maskSoil*soil*smooth(.05f,.36f,c.grass+.55f*c.trees)*
            (1.f-snow)*forestFloor::herbs;
        if(landMaterial::enabled()&&any((free>0.f)&(span<1.37f)))
            underleaf::lay(f,hit,ng,c,free,wet,width,footprint,receiver,film);
        return sat(snow);
    }
} // namespace snowbed
