#pragma once
// The forms known by name: one include and one line per kind. Read by civ-city.cpp only.
#include "civ-form.hpp"
#include "people-maker.hpp"                                     // trial people of a14d58416c3677b58
#include "civ-bedtree.hpp"                                        // all beds as one form
#include "civ-bedform.hpp"
#include "craft-form.hpp"                                         // civ/fleet/engine: the parked freight craft
#include <string>
#if __has_include("civ/worlds/engine/glow-form.hpp")
#include "civ/worlds/engine/glow-form.hpp"                       // signs and holograms
#define CIV_GLOW
#endif
#if __has_include("holo-land.hpp")
#include "holo-land.hpp"                                         // large holograms (A058)
#define CIV_LAND
#endif
#if __has_include("my-forms.hpp")
#include "my-forms.hpp"                                          // an agent's own forms: civcity::my::maker(name). See civ/engine/example
#define CIV_MY
#endif
#include "civ-carts.hpp"                                        // vehicles on the ways, PERI_CIV_CARTS
#define CIV_CARTS
#include "air-cars.hpp"
#include "air-traffic.hpp"                                        // ships in the air and with a pilot; after the glowing forms, which it uses
namespace civcity {
// A matt grey card, 3 x 3 m, reflectance .30, for measuring light. seed: tilt in tenths of a degree, falling towards its z.
struct Card final:Form {
    P n;explicit Card(double a):n{0,std::cos(a),std::sin(a)}{lo={-1.5,-1.6,-1.6};hi={1.5,1.6,1.6};}
    bool trace(P o,P d,double from,double far,double,FormHit& h)const override{
        const double q=d.dot(n);if(std::abs(q)<1e-9)return false;const double t=-o.dot(n)/q;if(!(t>from&&t<far))return false;
        const P p=o+d*t;if(std::abs(p.x)>1.5||p.dot(p)-p.x*p.x>2.25)return false;h=FormHit{};h.t=t;h.flat=h.normal=n;h.colour={.3,.3,.3};h.rough=1;return true;
    }
    static std::shared_ptr<const Form> make(unsigned seed,double){return std::make_shared<Card>(seed*M_PI/1800);}
};
static Make maker(const std::string& name){
#ifdef CIV_MY
    if(const Make m=my::maker(name))return m;
#endif
    if(name=="bed")return &beds::make;
    if(name=="beds")return &beds::town;
    if(name=="card")return &Card::make;
    if(const auto m=people::maker(name))return m;
    if(const Make m=ships::maker(name))return m;
    if(name=="cars")return &ships::flock;
    if(name=="craft-vault")return &craft::vault;
#ifdef CIV_LAND
    if(const Make m=land::maker(name))return m;
#endif
#ifdef CIV_GLOW
    if(const Make m=glow::maker(name))return m;
#endif
    return nullptr;
}
}
