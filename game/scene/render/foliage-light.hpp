#pragma once
#include "core.h"
#include "simd.hpp"
// Shared by wild and cultivated leaves. Both inputs are the incident
// powers a perfectly diffuse white surface would return on each side.
// Albedo is the pigment's square-root display value. Output is power.
namespace peri::foliage {
inline V saturate(V c){return V(sat(c.x),sat(c.y),sat(c.z));}
inline V positive(V c){return V(hi(0.f,c.x),hi(0.f,c.y),hi(0.f,c.z));}
inline V display(V power){
    return V(sqrtF(hi(0.f,power.x)),sqrtF(hi(0.f,power.y)),sqrtF(hi(0.f,power.z)));
}
struct Membrane { V reflected,transmitted; };
inline Membrane membrane(V color,F incidence,F damp,F wax){
    V pigment=saturate(color);
    // Both paths cross tissue. Making transmission proportional to
    // reflectance, not its square root, keeps dark veins dark in
    // silhouette. A longer oblique path absorbs more of the free flux.
    V rho=pigment*pigment;
    F wet=sat(damp),gloss=sat(wax);
    F edge=pow4(1.f-incidence)*(1.f-incidence);
    F coat=(.042f+.039f*wet+.184f*edge)*gloss;
    F path=(.383f+.617f*incidence)*(1.f-.226f*wet);
    // The green in a living leaf tints what comes through. Where red is over green that pigment is gone, and straw lets through its own colour.
    const V sieve=mix(V(.560f,.530f,.440f),V(.429f,.739f,.301f),smooth(-.050f,0.f,pigment.y-pigment.x));
    V tau=(V(1)-rho)*rho*sieve*(path*(1.f-coat));
    return {rho*(1.f-coat)+V(1)*(coat*(.44f+.56f*edge)),tau};
}
// Averaged pigment is already an area-weighted diffuse material.
// The same physical plate is used at the tip, in a clump, and on a crown.
inline Membrane tissue(V color,F incidence,F damp,F wax){
    return membrane(color,incidence,damp,wax);
}
// Integral for a light arriving from one side of a leaf. The longer
// path at glancing incidence absorbs more of the incident back beam.
// The front and rear cosines never contribute to the same contact.
inline F leafPath(F cosine){
    const F c=sat(cosine);
    return c*(.383f+.617f*c);
}
// Apply the same incident path to the rear hemisphere of diffuse light.
// For radiance A + B mu, the cosine integral is A + 2B/3 and the
// cosine-squared integral is 2A/3 + B/2. The opposite face recovers
// the odd moment, so the latter is (2/3) back + (back-front)/24.
inline V diffusePath(V front,V back){
    V second=positive(back*(2.f/3.f)+(back-front)*(1.f/24.f));
    return back*.383f+second*.617f;
}
inline V beam(const Membrane& sheet,F cosine){
    return sheet.reflected*sat(cosine)+sheet.transmitted*leafPath(-cosine);
}
inline V respond(V color,V normal,V view,V front,V back,F damp,F wax){
    auto leaf=membrane(color,sat(absF(dot(normal,view))),damp,wax);
    return front*leaf.reflected+back*leaf.transmitted;
}
}
