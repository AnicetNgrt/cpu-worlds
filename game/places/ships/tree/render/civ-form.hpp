#pragma once
// A form with its own ray function (a person, a craft, a lamp housing), beside the house kit's tree. Only civ-city.cpp and the
// form's own file include this; scene.cpp never sees it, so a new form needs `eng.py build city` and nothing else.
// Everything is in the form's OWN axes, metres, double: x right, y up, z ahead or into it, as you like; Stand turns it into the city.
// You give surface properties, never light. Light, both suns, sky, haze, film and shadows in both directions come from outside.
// All functions are const and are called from several threads at once: no statics that change, no caches without a lock.
#include "solid.hpp"
#include "civ-fixture.hpp"
#include <algorithm>
#include <memory>
#include <vector>
namespace civcity {
using civ::P;
struct FormHit {
    double t=1e30;                                             // distance along the unit direction
    P flat{0,1,0},normal{0,1,0};                                // true outward normal; fine one with folds and grain. Unit length
    P colour{.5,.5,.5},glow{0,0,0};                             // linear reflectance; own light, linear
    double rough=.8,metal=0;                                    // .04 is mirrored when looked at straight on (metal: its colour)
    bool pane=false;double paneT=0;P paneN{0,1,0};              // clear glass on the way to this hit: distance, true normal. Dim colour and glow behind it yourself.
                                                               // Its mirror image and sun glint are added outside. Glass with nothing behind it: not possible yet
    double out[2]{1,1},wide=1;                                 // a point behind the face of its body (house fronts): does each sun get in there, and the share of sky it sees
    bool guest=false;double spread=-1;                                         // water: variance of the slopes too small to be seen one by one; -1 = no water
    bool room=false;                                           // a lit window stands at this very spot
    P opening{0,0,0};                                          // the part of glow that comes out of an opening in a wall (a lit window). Seen small it is drawn as a point, and civ-city.cpp takes it out of glow
    double bulb=0;                                            // this is a lamp's own body: its longest half side, metres (PERI_CIV_POINTS); 0: no
    double soft=0;                                            // 0..1: light wandering under the skin. Taken along, NOT used in the light yet
};
// Something thin or quickly turning: rotor discs, cages, cables. It hides `share` of what lies behind it.
#define CIV_VEILS
struct FormVeil {double t=0,share=0;P flat{0,1,0},colour{.5,.5,.5},glow{0,0,0};double rough=.8,metal=0;};
// A lamp of a form, in the form's axes. glow: of its body as trace() gives it; axis: half a tube's length; r: a ball that holds it; wide: longest half side; area: what is seen of it from afar, m2; id: the form's own number for it.
struct FormBulb {P at,glow,axis;double r=0,wide=0,area=0;int id=0;bool tube=false;};
// A cell of a wall with windows, in the form's axes. at: its middle, out: its normal, across: level direction in it, half: half its width and height.
struct FormWall {P at,out,across;double half[2]{0,0};int id=0;};
struct FormLight {P at,light,across;double tall;};              // a lit opening: its middle; brightness times area, square to it; half its width as a vector, half its height
struct Form {
    // The local frame and the day state are the ones used by trace().
    using Placement=::peri::civ::fixture::Placement<P>;
    virtual void emitters(const Placement&,bool)const{}
    virtual void walls(std::vector<FormWall>& to)const{(void)to;}   // walls whose lit openings may be drawn as points when smaller than a pixel. Only for forms that never move
    virtual void lights(int id,P d,double hour,bool dark,std::vector<FormLight>& to)const{(void)id;(void)d;(void)hour;(void)dark;(void)to;}      // the lit openings of wall cell `id` as seen along d; to is added to
    virtual bool burns(int id,bool dark)const{(void)id;(void)dark;return true;}      // is lamp `id` on? dark: both suns are low
    virtual void bulbs(std::vector<FormBulb>& to)const{(void)to;}   // lamps that may be drawn as points when they are smaller than a pixel. Only for forms that never move
    virtual double shows(P o,P d,double from,double far,int id)const{(void)o;(void)d;(void)from;(void)far;(void)id;return 1e30;}      // distance if the nearest thing on this ray is lamp `id`, else 1e30
    P lo,hi;                                                   // box around everything trace() can hit
    virtual ~Form()=default;
    // Radius round the form's own origin that holds it at EVERY time. A form that moves about must give it; for the others the box is enough.
    virtual double ball()const{double r=0;for(int i=0;i<8;++i)r=std::max(r,P{i&1?hi.x:lo.x,i&2?hi.y:lo.y,i&4?hi.z:lo.z}.size());return r*1.02;}
    // Has it lamps? Then it is seen from farther. Unless a form says no, yes is assumed: that costs a few rays and loses no light.
    virtual bool lit()const{return true;}
    // Nearest surface with from < t < far. pixel: width of one pixel per metre, so t*pixel is what a pixel covers there:
    // leave out, or better average, whatever is finer. o may lie inside the box or behind it. False: nothing hit, out untouched.
    virtual bool trace(P o,P d,double from,double far,double pixel,FormHit& out)const=0;
    // Foreground ownership must also be retained on a dark contact. A
    // form with no separate received-light channel can use its whole trace.
    // A material probe consumes only t, flat, normal, spread and colour.
    // Forms that also compute outgoing light can avoid that independent work.
    virtual bool reflectance(P o,P d,double from,double far,double pixel,FormHit& out)const{
        return trace(o,d,from,far,pixel,out);
    }
    virtual bool direct(P o,P d,double from,double far,double pixel,FormHit& out)const{
        return trace(o,d,from,far,pixel,out);
    }
    // Anything at all between from and far? Shadow rays; may be simpler than trace, but never larger or smaller to the eye.
    virtual bool blocks(P o,P d,double from,double far,double pixel)const{FormHit h;return trace(o,d,from,far,pixel,h);}
    // Thin layers along the ray, nearest first, at most `most`; returns how many. And the share of light let through between from and far, exactly 1 when free.
    virtual int veils(P o,P d,double from,double far,double pixel,FormVeil* out,int most)const{(void)o;(void)d;(void)from;(void)far;(void)pixel;(void)out;(void)most;return 0;}
    virtual double open(P o,P d,double from,double far)const{(void)o;(void)d;(void)from;(void)far;return 1;}
    // Lamps of its own that light it and what stands on it. litBox: the box of all points they can reach; false: none. lamplight: their light on a white surface at x, towards n,
    // px: a pixel at x in metres, angle: a pixel per metre of distance. The same functions as in trace(), so a plant and the ground under it agree.
    virtual bool litBox(P& a,P& b)const{(void)a;(void)b;return false;}
    virtual P lamplight(P x,P n,double px,double angle)const{(void)x;(void)n;(void)px;(void)angle;return {0,0,0};}
    // The whole form when it is only a few pixels: mean colour as seen along d, and the share of its box's outline it fills.
    // NOT asked yet: a share of a pixel needs a change in scene.cpp first. Until then trace() is always asked.
    virtual bool average(P d,FormHit& out,double& share)const{(void)d;(void)out;(void)share;return false;}
};
// Where one stands: at = the form's origin in the city's chart (x east, y height above the sea, z NORTH), spin about the upright:
// 0: the form's z looks north, its x east. One Form may stand in many places.
struct Stand {std::shared_ptr<const Form> form;P at;double spin=0;};
// Write one such function per kind of form; civ-city.cpp calls it for a line `form NAME x y z spin seed` in place.txt.
// time: seconds; called once per picture time, so a form that moves returns a new pose. Still things ignore it.
using Make=std::shared_ptr<const Form>(*)(unsigned seed,double time);
}
