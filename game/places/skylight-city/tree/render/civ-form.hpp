#pragma once
// A form with its own ray function (a person, a craft, a lamp housing), beside the house kit's tree. Only civ-city.cpp and the
// form's own file include this; scene.cpp never sees it, so a new form needs `eng.py build city` and nothing else.
// Everything is in the form's OWN axes, metres, double: x right, y up, z ahead or into it, as you like; Stand turns it into the city.
// You give surface properties, never light. Light, both suns, sky, haze, film and shadows in both directions come from outside.
// All functions are const and are called from several threads at once: no statics that change, no caches without a lock.
#include "solid.hpp"
#include "civ-fixture.hpp"
#include "civ-farwindows.hpp"
#include <memory>
#include <vector>
namespace civcity {
using civ::P;
struct FormHit {
    bool luminous=true; // Legacy forms report aggregate light. Indexed forms identify emitting hits.
    const P* suns=nullptr;double groupLit[2]={1,1},groupShare=0,groupReach=0;                         // civ/far: asked with the suns in the form's own axes; how much of the group of bodies a pixel covers lies in the sun, and how far from the hit the ray to the sun starts so that it meets only what stands outside the group
    double t=1e30;                                             // distance along the unit direction
    P flat{0,1,0},normal{0,1,0};                                // true outward normal; fine one with folds and grain. Unit length
    P colour{.5,.5,.5},glow{0,0,0};                             // linear reflectance; own light, linear
    P mirrored;                                                // smooth things: what they mirror of the hall under the first sun, colour x share of that sun (agent moon)
    double closed=0;                                           // 0..1: this point lies in a closed hall whose form works out all its light: no sky and no sunlit land from outside, no rays for them (agent moon)
    double rough=.8,metal=0;                                    // .04 is mirrored when looked at straight on (metal: its colour)
    float piece=-0.f;                                           // for the weather, see civ-piece.hpp: -0 a body that moves or land that has its own dust, 0 a building, below 0 its piece
    bool pane=false;double paneT=0;P paneN{0,1,0};              // clear glass on the way to this hit: distance, true normal. Dim colour and glow behind it yourself.
                                                               // Its mirror image and sun glint are added outside. Glass with nothing behind it: not possible yet
    P lamp{0,0,0};                                             // light of lamps thrown back here; counts only while the lamps burn (added by agent moon)
    civ::farwindows::Wall windows;                             // a wall with windows finer than a pixel: the engine adds the mean light of the rooms behind them. glass=0: none
    P down;                                                    // light that falls straight down in a hall, colour x share of the first sun: kept apart until it is known whether another form stands in it (agent moon, tube-town)
    P bounce[2];                                               // light of each sun that comes back from lit ground and walls far off: colour x share of that sun's beam (agent moon, tube-town)
    double soft=0;                                            // 0..1: light wandering under the skin. Taken along, NOT used in the light yet
};
// Something thin or quickly turning: rotor discs, cages, cables. It hides `share` of what lies behind it.
#define CIV_VEILS
struct FormVeil {double t=0,share=0;P flat{0,1,0},colour{.5,.5,.5},glow{0,0,0};double rough=.8,metal=0;};
struct FormLamp {P at,power,aim{0,-1,0};double size=.1,edge=-1,full=-.99,reach=60;};      // as LampSpot in civ-city.hpp, in the frame of the form
struct Form {
    P lo,hi;                                                   // box around everything trace() can hit
    virtual ~Form()=default;
    using Emitters=::peri::civ::fixture::Placement<P>;
    // Return true for a complete stream. Other forms keep their existing
    // lamp support unless they have no lamp near this eye.
    virtual bool emitterBounds(const Emitters&)const{return false;}
    // Nearest surface with from < t < far. pixel: width of one pixel per metre, so t*pixel is what a pixel covers there:
    // leave out, or better average, whatever is finer. o may lie inside the box or behind it. False: nothing hit, out untouched.
    virtual bool trace(P o,P d,double from,double far,double pixel,FormHit& out)const=0;
    // Anything at all between from and far? Shadow rays; may be simpler than trace, but never larger or smaller to the eye.
    virtual bool blocks(P o,P d,double from,double far,double pixel)const{FormHit h;return trace(o,d,from,far,pixel,h);}
    // Thin layers along the ray, nearest first, at most `most`; returns how many. And the share of light let through between from and far, exactly 1 when free.
    virtual int veils(P o,P d,double from,double far,double pixel,FormVeil* out,int most)const{(void)o;(void)d;(void)from;(void)far;(void)pixel;(void)out;(void)most;return 0;}
    virtual void lamps(P eye,std::vector<FormLamp>& out)const{(void)eye;(void)out;}      // lamps near the eye, for the engine's one list of lamps
    // Is a lamp hidden? Up to 7 rays from one point into one narrow cone (way[0] its middle, r its widest radius): bit i of shut = ray i is blocked, the same answer as blocks() for each. False: not offered, ask blocks().
    // more(): one more ray inside the cone fan() was asked for last on this thread. (added by agent moon; PERI_CIV_LAMPFAN)
    virtual bool fan(P o,const P* way,const double* far,int rays,double r,int lamp,unsigned& shut)const{(void)o;(void)way;(void)far;(void)rays;(void)r;(void)lamp;(void)shut;return false;}
    virtual bool more(P o,P d,double far)const{return blocks(o,d,1e-3,far,0);}
    // Up to 8 single rays to one lamp at once (all arrays hold 8, also the lanes that are not wanted): bit i of shut = ray i is blocked, the same answer as blocks(o,d,1e-3,far,0). False: not offered. (agent moon; PERI_CIV_LAMPWIDE)
    virtual bool eight(const P* o,const P* d,const double* far,unsigned want,int lamp,unsigned& shut)const{(void)o;(void)d;(void)far;(void)want;(void)lamp;(void)shut;return false;}
    // The sun as a disc: up to 7 rays from one point, all within the angle `spread` (radians) of way[0]. Bit i of shut = ray i is blocked, the same answer as blocks(o,way[i],1e-3,far,0). False: not offered.
    // sunMore(): one more ray inside the cone sunFan() was asked for last on this thread. (agent moon; PERI_CIV_SUNFAN)
    virtual bool sunFan(P o,const P* way,int rays,double spread,double far,unsigned& shut)const{(void)o;(void)way;(void)rays;(void)spread;(void)far;(void)shut;return false;}
    virtual bool sunMore(P o,P d,double far)const{return blocks(o,d,1e-3,far,0);}
    // Up to 8 rays to the sun at once, each from its own point (all arrays hold 8, also the lanes that are not wanted): the wanted rays that are blocked, each as blocks(o,d,1e-3,far,0) says. Asked only where sunWide() is true. (agent moon; PERI_CIV_SUN8)
    virtual bool sunWide()const{return false;}
    virtual unsigned sun8(const P* o,const P* d,double far,unsigned want)const{unsigned s=0;for(int i=0;i<8;++i)if(want>>i&1&&blocks(o[i],d[i],1e-3,far,0))s|=1u<<i;return s;}
    virtual double open(P o,P d,double from,double far)const{(void)o;(void)d;(void)from;(void)far;return 1;}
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
