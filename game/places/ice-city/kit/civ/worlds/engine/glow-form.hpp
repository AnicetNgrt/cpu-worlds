#pragma once
// glow.hpp, screen.hpp and holo.hpp as Forms of civ/engine/render/civ-form.hpp: names for maker(), spots for the lamp source, volumes for the light in the air.
//   sign-tubes, sign-board, sign-tram          origin on the wall, z = 0 the wall, z > 0 the street, y = 0 middle of the sign
//   screen-arrivals (1.3 m), screen-tide (2 m)  the same
//   holo-stall (1.2 m), holo-tide (48 m, rings), holo-tram (7 m, over a stop), holo-hand (14 m high, festival)   origin on the ground or roof the projector stands on
#include "civ-form.hpp"
#include "glow.hpp"
#include "holo.hpp"
#include "screen.hpp"
namespace civcity::glow {
// What a glowing form has besides its body. Ask with dynamic_cast<const Bright*>(form).
struct Bright {virtual ~Bright()=default;virtual std::vector<civ::glow::Spot> spots()const=0;
    virtual bool volume(P& lo,P& hi)const{(void)lo;(void)hi;return false;}                                                     // box of the light in the air, in the form's axes
    virtual P air(P o,P d,double from,double far,double pixel)const{(void)o;(void)d;(void)from;(void)far;(void)pixel;return {0,0,0};}};   // to add to whatever lies at `far`, linear, before the film
template<class S> struct Lit final:Form,Bright {
    S sign;template<class... A> explicit Lit(A... a):sign(a...){lo=sign.lo;hi=sign.hi;}
    bool trace(P o,P d,double from,double far,double pixel,FormHit& h)const override{civ::glow::Shine s;if(!sign.trace(o,d,from,far,pixel,s))return false;h=FormHit{};h.t=s.t;h.flat=s.flat;h.normal=s.normal;h.colour=s.colour;h.glow=s.glow;h.rough=s.rough;h.metal=s.metal;return true;}
    bool blocks(P o,P d,double from,double far,double)const override{civ::Hit h;h.t=far;return sign.body.tree->trace(o,d,from,h,true);}
    const civ::Tree* solids()const override{return sign.body.tree.get();}
    std::vector<civ::glow::Spot> spots()const override{return sign.spots;}
};
template<class M> struct Holo final:Form,Bright {
    civ::glow::Hologram<M> light;civ::glow::RingProjector box;P lift;
    Holo(double size,unsigned seed,double now,bool tide):light(size,seed,now,tide),box(size,seed,civ::glow::even({.10,.80,1.})),lift{0,box.foot(),0}{lo=box.lo+lift;hi=box.hi+lift;}
    bool trace(P o,P d,double from,double far,double pixel,FormHit& h)const override{civ::glow::Shine s;if(!box.trace(o-lift,d,from,far,pixel,s))return false;h=FormHit{};h.t=s.t;h.flat=s.flat;h.normal=s.normal;h.colour=s.colour;h.glow=s.glow;h.rough=s.rough;h.metal=s.metal;return true;}
    bool blocks(P o,P d,double from,double far,double)const override{civ::Hit h;h.t=far;return box.body.tree->trace(o-lift,d,from,h,true);}
    std::vector<civ::glow::Spot> spots()const override{auto a=light.spots();for(auto& q:a)q.at=q.at+lift;return a;}
    bool volume(P& a,P& b)const override{a=light.lo+lift;b=light.hi+lift;return true;}
    P air(P o,P d,double from,double far,double pixel)const override{return light.light(o-lift,d,from,far,pixel);}
};
struct Board final:Form,Bright {
    civ::glow::Screen sign;Board(unsigned id,double now,civ::glow::Screen::What what,double pitch):sign(id,now,what,pitch){lo=sign.lo;hi=sign.hi;}
    bool trace(P o,P d,double from,double far,double pixel,FormHit& h)const override{civ::glow::Shine s;if(!sign.trace(o,d,from,far,pixel,s))return false;h=FormHit{};h.t=s.t;h.flat=s.flat;h.normal=s.normal;h.colour=s.colour;h.glow=s.glow;h.rough=s.rough;h.metal=s.metal;return true;}
    bool blocks(P o,P d,double from,double far,double)const override{civ::Hit h;h.t=far;return sign.body.tree->trace(o,d,from,h,true);}
    const civ::Tree* solids()const override{return sign.body.tree.get();}
    std::vector<civ::glow::Spot> spots()const override{return sign.spots;}
};
inline Make maker(const std::string& name){
    if(name=="sign-tubes")return [](unsigned seed,double t)->std::shared_ptr<const Form>{return std::make_shared<Lit<civ::glow::Tubes>>(seed,t);};
    if(name=="sign-board")return [](unsigned seed,double t)->std::shared_ptr<const Form>{return std::make_shared<Lit<civ::glow::Painted>>(seed,t);};
    if(name=="sign-tram")return [](unsigned seed,double t)->std::shared_ptr<const Form>{return std::make_shared<Lit<civ::glow::LightBox>>(seed,t);};
    if(name=="screen-arrivals")return [](unsigned seed,double t)->std::shared_ptr<const Form>{return std::make_shared<Board>(seed,t,civ::glow::Screen::Arrivals,.010);};
    if(name=="screen-tide")return [](unsigned seed,double t)->std::shared_ptr<const Form>{return std::make_shared<Board>(seed,t,civ::glow::Screen::Tide,.016);};
    if(name=="holo-stall")return [](unsigned seed,double t)->std::shared_ptr<const Form>{return std::make_shared<Holo<civ::glow::Creature>>(.62,seed,t,false);};
    if(name=="holo-tide")return [](unsigned seed,double t)->std::shared_ptr<const Form>{return std::make_shared<Holo<civ::glow::Creature>>(24.,seed,t,true);};
    if(name=="holo-tram")return [](unsigned seed,double t)->std::shared_ptr<const Form>{return std::make_shared<Holo<civ::glow::Cabin>>(2.4,seed,t,false);};
    if(name=="holo-hand")return [](unsigned seed,double t)->std::shared_ptr<const Form>{return std::make_shared<Holo<civ::glow::Hand>>(6.5,seed,t,false);};
    return nullptr;
}
}
