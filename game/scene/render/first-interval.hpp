#pragma once
// Each radial column stores the running skyline. Its first visible
// interval already belongs to this ray. Neighbouring spokes may select
// different ridges. An independently interpolated estimate loses its
// weight within two detector pitches of that first interval.
// Keep the two endpoint brackets, guess, slope and fraction together.
template<class Root>
inline Root firstInterval(const Root& coarse,const Root& fine,F pixel){
    const F outside=hi(coarse.a-fine.x,fine.x-coarse.b);
    if(!any(outside>0.f))return fine;
    const F reach=hi(.00001f,coarse.x*(2.f*pixel));
    const F use=ease(sat(1.f-outside/reach));
    auto select=[&](F old,F next){
        return sel(outside>0.f,
                   sel(outside<reach,mix(old,next,use),old),next);
    };
    return {select(coarse.a,fine.a),select(coarse.b,fine.b),
            select(coarse.x,fine.x),select(coarse.d,fine.d),
            select(coarse.f,fine.f)};
}
