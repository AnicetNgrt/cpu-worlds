#pragma once
// PROPOSAL 3. Light for people from about 8 m on, without any stored picture or table. FormHit stays as it is: everything is asked here, after the hit.
// Why: ten light rays per pixel make 300 people in a square four times as dear as finding them. What the CITY covers is asked at 8 spots per
// person; what the person covers of itself, and of the ground beside it, is worked out from its simple bodies (quick-light.hpp).
// Nothing is built at the first ray and nothing is locked. Every worker gets the same from pose, place and time.
//
// In the engine, for a pixel on a FarForm:
//   OwnLight a;form.own(at,normal,seen,a);            seen: distance as it would look without zoom, t*pixel/.001019
//   weight a.stored: 0 all by rays as before, 1 nothing but this, between: both, mixed
//   sun k = sum(a.mix*Around.sun[k]) * (form.blocks(at,sun k) ? 0 : 1)
//   sky   = a.sky * sum(a.mix * share(open,toward,normal)),   bounce and walls with a.mix likewise
// For a pixel on anything else whose ray towards a sun or whose place comes near a FarForm:
//   sun k *= 1-form.covers(at,sun k,...)              one look instead of the rays across the disc
//   sky   *= form.beside(at,normal)                   contact shadow; the sky rays then leave FarForms out
#include "civ-form.hpp"
namespace civcity {
constexpr int spots=8;                                          // feet, hip, chest, head; each first in front, then behind, 5 cm outside the body
// What one spot sees of the CITY, without any form. Directions in the form's own axes. Filled by the engine before the threads start, for the people
// in view; sky and walls from the store (LIGHT), or by rays as the truth to compare with; suns by one ray each.
struct Around {
    float open[spots]={};                                      // share of the whole sphere's sky that is free, 0..1
    P toward[spots]={};                                        // mean free direction times its strength (length 0..1): gives the share for any normal
    P walls[spots]={};                                         // light from walls and ground for a sky of brightness 1, linear
    P bounce[2][spots]={};                                     // the same for each sun at strength 1
    float sun[2][spots]={};                                    // free share of each sun's disc
};
struct OwnLight {
    float stored=0;                                            // weight, see above
    float sky=1;                                               // share of the sky over the normal left free by the person's own body
    float mix[spots]={};                                       // weights of the spots, sum 1, smooth over the body
    float free[6]={1,1,1,1,1,1};                               // shaded(): share of the light from +x -x +y -y +z -z of the city that the body itself lets through
};
struct FarForm : Form {
    virtual void places(P (&at)[spots])const=0;                // the 8 spots, form's axes
    virtual void own(P at,P normal,double seen,OwnLight& out)const=0;
    // Stored light, at every distance (agreed with a70b2d80e634ea75e and a07f699a73cf02d89). side: the city's x east, y up, z north, unit, seen in the form's
    // axes. Fills mix and free, writes nothing else. Light = sum over the sides the normal n points to of n*n * sum(mix*colour of that side at the spot) * free.
    virtual void shaded(P,P,const P (&)[3],OwnLight& out)const{for(float& m:out.mix)m=1.f/spots;for(float& f:out.free)f=1;}
    // Share of a cone round d that the form covers, 0..1, and the colour of what covers it. wide: tangent of the cone's half angle, at least half a
    // pixel. Several forms on one ray: free shares are multiplied. Only what lies ahead of o counts.
    virtual double covers(P o,P d,double from,double far,double wide,P& colour)const=0;
    virtual double beside(P at,P normal)const=0;               // share of the sky over the normal that the form leaves free at a place outside it
};
}
// Accepted when the same crowd with this and with rays looks the same at 8, 15, 40 and 118 m, and in a slow walk through the change.
