#pragma once
// A form with its own ray function (a person, a craft, a lamp housing), beside the house kit's tree. Only civ-city.cpp and the
// form's own file include this; scene.cpp never sees it, so a new form needs `eng.py build city` and nothing else.
// Everything is in the form's OWN axes, metres, double: x right, y up, z ahead or into it, as you like; Stand turns it into the city.
// You give surface properties, never light. Light, both suns, sky, haze, film and shadows in both directions come from outside.
// All functions are const and are called from several threads at once: no statics that change, no caches without a lock.
#include "solid.hpp"
#include <memory>
#include <vector>
namespace civcity {
using civ::P;
struct Form;
struct FormHit {
    double t=1e30;                                             // distance along the unit direction
    P flat{0,1,0},normal{0,1,0};                                // true outward normal; fine one with folds and grain. Unit length
    P colour{.5,.5,.5},glow{0,0,0};                             // linear reflectance; own light, linear
    double rough=.8,metal=0;                                    // .04 is mirrored when looked at straight on (metal: its colour)
    bool pane=false,massif=false;double paneT=0;P paneN{0,1,0};              // clear glass on the way to this hit: distance, true normal. Dim colour and glow behind it yourself.
                                                               // Its mirror image and sun glint are added outside. Glass with nothing behind it: not possible yet
    const Form* still=nullptr;                                  // a form that never moves and knows its own surface over x and z, see Form::ground(): light on it may be kept
    double soft=0;                                            // 0..1: light wandering under the skin. Taken along, NOT used in the light yet
};
// Something thin or quickly turning: rotor discs, cages, cables. It hides `share` of what lies behind it.
#define CIV_VEILS
struct FormVeil {double t=0,share=0;P flat{0,1,0},colour{.5,.5,.5},glow{0,0,0};double rough=.8,metal=0;};
struct Form {
    P lo,hi;                                                   // box around everything trace() can hit
    virtual ~Form()=default;
    // Nearest surface with from < t < far. pixel: width of one pixel per metre, so t*pixel is what a pixel covers there:
    // leave out, or better average, whatever is finer. o may lie inside the box or behind it. False: nothing hit, out untouched.
    virtual bool trace(P o,P d,double from,double far,double pixel,FormHit& out)const=0;
    // Anything at all between from and far? Shadow rays; may be simpler than trace, but never larger or smaller to the eye.
    virtual bool blocks(P o,P d,double from,double far,double pixel)const{FormHit h;return trace(o,d,from,far,pixel,h);}
    virtual double coarseShadow()const{return 0;}      // the finest thing its shadow can show, metres (0: exact). A lamp smaller than that gets one ray at this form, not one for every point of its disc: PERI_CIV_LAMPGRAIN=1
    // For PERI_CIV_LAMPFORM: blocks() is exactly "some solid of solids(), or others()". Eight rays then go down that tree together. nullptr: always ask blocks().
    virtual const civ::Tree* solids()const{return nullptr;}
    virtual bool others(P o,P d,double from,double far)const{(void)o;(void)d;(void)from;(void)far;return false;}
    // Thin layers along the ray, nearest first, at most `most`; returns how many. And the share of light let through between from and far, exactly 1 when free.
    virtual int veils(P o,P d,double from,double far,double pixel,FormVeil* out,int most)const{(void)o;(void)d;(void)from;(void)far;(void)pixel;(void)out;(void)most;return 0;}
    virtual double open(P o,P d,double from,double far)const{(void)o;(void)d;(void)from;(void)far;return 1;}
    // The whole form when it is only a few pixels: mean colour as seen along d, and the share of its box's outline it fills.
    // NOT asked yet: a share of a pixel needs a change in scene.cpp first. Until then trace() is always asked.
    // The surface over x,z and its smooth normal, for light kept on a net over the ground. False: no such surface.
    virtual bool ground(double x,double z,P& at,P& flat)const{(void)x;(void)z;(void)at;(void)flat;return false;}
    virtual bool average(P d,FormHit& out,double& share)const{(void)d;(void)out;(void)share;return false;}
};
// Where one stands: at = the form's origin in the city's chart (x east, y height above the sea, z NORTH), spin about the upright:
// 0: the form's z looks north, its x east. One Form may stand in many places.
struct Stand {std::shared_ptr<const Form> form;P at;double spin=0;};
// Write one such function per kind of form; civ-city.cpp calls it for a line `form NAME x y z spin seed` in place.txt.
// time: seconds; called once per picture time, so a form that moves returns a new pose. Still things ignore it.
using Make=std::shared_ptr<const Form>(*)(unsigned seed,double time);
}
