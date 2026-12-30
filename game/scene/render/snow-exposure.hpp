#pragma once
// Snow drifts and the soil visible between them. The chart is
// independent of vegetation, and never records a foreground layer.
namespace snowbed {
// Tread support on a broken wall. A planar face keeps its existing
// adhesion curve. A flatter local facet recovers part of the projected
// tread from the fall-line gradient it interrupts. Both gradients come
// from the common contact solve. This partitions area, never snow mass.
inline F release(F bed,F local,F variance){
    constexpr float start=.95f;
    const F span=hi(.0001f,bed-start);
    auto shed=[&](F slope){
        const F ledge=sat((bed-slope)/span)*newland::tread(bed,start);
        return smooth(start,1.45f,slope)*(1.f-ledge);
    };
    // Integrate unresolved fall-line slope about the local facet. For
    // isotropic unresolved slopes this component has half the variance.
    const F spread=sqrtF(1.5f*variance);
    const F centre=shed(local);
    return sat(centre+(shed(absF(local-spread))+shed(local+spread)-2.f*centre)*(1.f/6.f));
}
    struct Chart {
        double x=1.e300,y=0,z=0;
        community::Grain patch{0,0,0},tuft{0,0,0};
        void set(const double* p){
            x=p[0];y=p[1];z=p[2];
            patch=community::Grain(x/23.,y/23.,z/23.);
            tuft=community::Grain(x/3.1,y/3.1,z/3.1);
        }
    };
// Liquid-equivalent depth in the season ledger, the 14 mm e-fold of
// season::detail::cover and the soil skin from jointbed::evaluate.
inline constexpr float settled=.00285f,skin=.0065f;
inline F contact(F r,F rank,F half){
    // Integrate the unresolved relief at both ends of [0,1]. Reflection
    // preserves the area integral for uniform ranks. Clipping the width
    // to the nearest end instead leaves a razor edge on isolated islands.
    F rate=.5f/half;
    auto cdf=[&](F q){return ease(sat(.5f+q*rate));};
    F area=cdf(r-rank)-cdf(-r-rank)+cdf(r+rank-2.f);
    return sel(r>0.f,sel(r<1.f,sat(area),F(1.f)),F(0.f));
}
inline F boundary(F r,F terrain,F tuft,F heap,F crystal,F width,F axes=0.f){
    // For independent corners and h(t)=t*t*(3-2*t), the mean of
    // h*h+(1-h)*(1-h) is 26/35 and that of h'*h' is 6/5.
    // Approximate the projected autocovariance by a Gaussian with the
    // same curvature at the origin. Each pixel axis contributes length^2/12
    // variance on each tangent axis. Fold residual power into the edge.
    constexpr float var1=26.f/35.f;
    constexpr float proj=1.2f/(6.f*var1);
    auto keep=[&](float length){
        // Preserve the actual projected covariance at grazing angles.
        // For axes a,b and w^2=ab the determinant is
        // (1+k*w^2)^2 + k*(a-b)^2. A root has zero axis difference.
        const F q=width*(1.f/length),d=axes*(1.f/length);
        return smooth(2.f*length,length,width)/sqrtF(sq(1.f+sq(q)*proj)+sq(d)*proj);
    };
    const F rough=keep(.71f),small=keep(.157f);
    const F relief=terrain*.33f+tuft*.62f+heap*(rough*.45f)+crystal*(small*.23f);
    const F z=relief*1.83f;
    const F den=sqrtF(.426f+z*z);
    const F rank=.5f+.5f*z/den;
    constexpr float micro=(skin/(14.f*settled))*(skin/(14.f*settled))*(5.f/12.f);
    constexpr float var3=var1*var1*var1/3.f;
    // The two broadest scales are longer than the 2.35 m cutoff.
    // Use their small-footprint limit to the same order in width^2.
    const F grain=.45f*.45f*(1.f-sq(rough))+.23f*.23f*(1.f-sq(small))
        +(sq(width)+.5f*sq(axes))*((.62f*.62f/(3.1f*3.1f)+.33f*.33f/(23.f*23.f))*2.f*proj);
    const F jac=(.5f*.426f*1.83f)/(den*sq(den));
    // Thin snow has no cut edge: over about a hand's breadth it thins out
    // between the blades. The covered area stays the same.
    constexpr float frayed=.13f*.13f;
    const F span=lo(.50f,sqrtF(micro+frayed+sq(jac)*grain*(5.f*var3)));
    return mix(r,contact(r,rank,span),smooth(2.35f,.71f,width));
}
struct Banks {
    double x,y,z;
    community::Grain heap,crystal;
    explicit Banks(const double* v):x(v[0]),y(v[1]),z(v[2]),
      heap(x/.71,y/.71,z/.71),crystal(x/.157,y/.157,z/.157){}
};
inline F blanket(const Chart& q,V at,F share,F pixel,F axes=0.f){
    if(!any((share>0.f)&(share<1.f)&(pixel<2.35f)))return sat(share);
    const double v[3]={q.x,q.y,q.z};
    static thread_local Banks s(v);
    if(!(s.x==q.x&&s.y==q.y&&s.z==q.z))s=Banks(v);
    const F small=any(pixel<.314f)?s.crystal.along(at*(1.f/.157f)):F(0);
    const F heap=any(pixel<1.42f)?s.heap.along(at*(1.f/.71f)):F(0);
    return boundary(sat(share),q.patch.along(at*(1.f/23.f)),q.tuft.along(at*(1.f/3.1f)),heap,small,pixel,axes);
}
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
        const auto* o=f.crust.xyz;
        static thread_local Chart q;
        if(q.x!=o[0]||q.y!=o[1]||q.z!=o[2])q.set(o);
        const F frost=sat(c.frost);
        const F bare=maskSoil*smooth(0.f,.12f,c.grass+c.trees);
        F snow=mix(frost,blanket(q,hit.dp,frost,span,footprint-width),bare);
        F soilGain=1.f;
        const F support=bare*smooth(.41f,.097f,span);
        if(any((support>0.f)&(snow>0.f)&(snow<1.f))){
            const auto pack=season::field(hit.up,height-7790.f,ephemeris::solarTime());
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
            const V clean=sel(c.snow.y>.3f,c.snow,V(.865f,.916f,.962f));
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
