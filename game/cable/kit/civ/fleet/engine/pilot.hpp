#pragma once
// PILOT. Somebody seated at the controls. Origin: on the cabin floor straight under the hips, face along -z (as a form: along +z).
// The cabin gives the measures, the body fits itself to them: hands on what is there, feet flat on the floor.
#include "street.hpp"
namespace civ::life {
struct Cabin {
    float seat=.435f,back=.15f;                      // top of the cushion above the floor; how far the backrest leans, in radians
    struct Grip {bool on=false;float side=.29f,up=.72f,ahead=.285f,r=.0225f;V axis{0,1,0};};      // side: outwards from the middle; axis in people's axes
    Grip right{},left{true};                         // usual: the working craft of the fleet, one ball lever at the pilot's left
    float rest=.60f;                                 // top of the armrests, for a hand that holds nothing
    float feet=.62f;                                 // how far ahead the feet are
    V look{0,1.12f,-6};                              // what the pilot watches
};
inline Passer pilot(uint32_t seed,const Place& at,double time,const Cabin& c={}){
    const Who w=someone(seed,at,22+float(seed*7919u%43u),Workshop);const float H=w.tall,k=H/1.72f;Stance s;const Turn g({0,0,0},0);s.yaw=0;s.look=c.look;
    s.hips=g(0,c.seat+.052f*H,0);s.tilt=-c.back;s.lean=-c.back*.55f;s.roll=(seed&1?.012f:-.012f);s.twist=c.left.on&&!c.right.on?.05f:c.right.on&&!c.left.on?-.05f:0;s.smile=.12f;
    for(int i=0;i<2;++i){const float e=i?-1.f:1.f;const Cabin::Grip& q=i?c.left:c.right;s.foot[i]=g(e*.115f,0,std::min(c.feet,std::sqrt(std::max(.04f,.21f*H*H*w.leg_()*w.leg_()-(c.seat+.03f*H-.045f*H)*(c.seat+.03f*H-.045f*H)))-.03f*H)-(i==int(seed&1)?.05f:0));s.toe[i]=e*.14f;
        if(q.on)s.hand[i]=hold(g(e*q.side,q.up,q.ahead),across(g.dir(-e*.35f,.10f,1),q.axis),across(g.dir(-e,0,-.35f),q.axis),q.r,k,unit(q.axis));
        else s.hand[i]=rest(g(e*.262f,c.rest+.022f*k,.10f*k),g.dir(-e*.10f,-.10f,1),{0,-1,0},.38f);
        s.hand[i].pole=g.dir(e*.55f,-1,-.45f);}
    return Passer(w,living(s,w,time));}
}
