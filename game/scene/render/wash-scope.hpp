#pragma once
// What people have built beside the water of this ray: the water shaders ask, civ-wash.hpp answers. Off (no PERI_CIV_WASH): nobody asks and nothing changes.
// near: metres from the point on the water to the nearest wall, pier, post, step or hull. out: level unit direction away from it.
// push: speed of the current against that surface, m/s. slip: speed along it. lee: 0..1, how much the thing keeps the current off this point.
// foam: 0..1, air carried here by the current from where it was driven in. pace: undisturbed speed of the current, m/s.
namespace peri::wash {
struct Touch {F near=F(64.f);V out=V(0);F push=F(0),slip=F(0),lee=F(0),foam=F(0),pace=F(0);V flow=V(0),wake=V(0);F stir=F(0),lost=F(0);};      // wake: slope of the waves behind boats under way; stir: 0..1, their churned strip; lost: variance of slopes too fine for the pixel
using Ask=bool(*)(const void* owner,V p,F width,Touch& out);       // p: metres from the camera. width: what the pixel covers on the water. False: nothing near any lane, out untouched
using Soft=bool(*)(const void* owner,V p,F use,F& main,F& second);      // how much of each sun reaches the water round p, averaged over about two metres: 0..1. False: nobody knows
struct Query {const void* owner=nullptr;Ask ask=nullptr;Soft soft=nullptr;};
struct Scope {
    static inline thread_local Query now{};
    Query before;
    explicit Scope(Query q):before(now){now=q;}
    ~Scope(){now=before;}
    Scope(const Scope&)=delete;Scope& operator=(const Scope&)=delete;
};
// Standing waves where a current of `push` m/s meets something: they stay in place because they run upstream as fast as the water comes. Their length follows from that speed alone,
// 2 pi U U / g; below .23 m/s water has no such wave (surface tension). slope: what this pixel still shows of them; lost: variance of slopes that it no longer shows.
inline F between(F a,F b,F x){const F t=sat((x-a)/(b-a));return t*t*(3.f-2.f*t);}      // smooth() with edges that move
inline F ramp(F a,F b,F x){return ease(sat((x-a)/(b-a)));}
inline F dies(F x){return 1.f/(1.f+x*(1.f+x*(.5f+.25f*x)));}      // falls like exp(-x), never negative
struct Standing {V slope=V(0);F lost=F(0);};
inline Standing standing(const Touch& t,F bend,F width){
    Standing r;const F u=hi(.23f,t.push),strong=smooth(.20f,.42f,t.push);if(!any(strong>0.f))return r;
    const F k=9.81f/(u*u),length=6.2831853f/k,head=u*u*(.5f/9.81f),fade=dies(t.near/(1.1f*length+.10f));
    const F steep=lo(.30f,.62f*head*k)*strong*fade,turn=(k*t.near+bend)*(1.f/6.2831853f),x=turn-floorF(turn+.5f);      // -.5 .. .5 of a wave
    const F y=x*(8.f-16.f*absF(x)),sine=y*(.775f+.225f*absF(y)),seen=ramp(.62f*length,.17f*length,width);
    r.slope=t.out*(steep*seen*sine);r.lost=.5f*steep*steep*(1.f-seen*seen);return r;
}
}
