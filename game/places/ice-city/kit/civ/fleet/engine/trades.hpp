#pragma once
// TRADES. Three workers for a town on ropes (Glacia, 24 December): hauler, baler, mender. Each stands or sits at the origin of its own frame like the people of street.hpp. A smooth function of time; feet and things stay where they are.
#include "groups.hpp"
namespace civ::life {
// Pulls a line in hand over hand. It comes from a wheel wheelUp above the floor and wheelOut ahead, passes over a rail .60 m ahead, and its free end falls into a coil at the feet. One hand always holds.
inline Passer hauler(uint32_t seed,const Place& at,double time,float wheelUp=2.28f,float wheelOut=2.10f){
    const Who w=grownup(seed,at,Porter);const float H=w.tall,k=H/1.72f;const Turn g({0,0,0},0);const float out=w.coat>0?w.thick+.02f:0.f,low=1.14f*k,r=.014f;
    const V a=g(0,low,.21f*k+out),wheel=g(0,wheelUp,wheelOut),ax=unit(wheel-a);const float swing=.32f*k;
    const double turns=time/2.8+rnd(int(seed),150);const float c=float(turns-std::floor(turns));const float sway=same::sin(6.2831853f*2*c);
    Stance s=easyStand(w,{0,0,0},0,wheel,seed);s.foot[0]=g(.11f*k,0,-.13f*k);s.foot[1]=g(-.10f*k,0,.20f*k);s.toe[0]=.42f;s.toe[1]=-.10f;s.lean=.02f+.035f*sway;s.tilt=0;s.roll=0;s.twist=.13f*same::cos(6.2831853f*c);s.hips=g(0,Person::hips(w)-.022f*k,.015f+.012f*sway);s.smile=0;settle(w,s);
    s=living(s,w,time,0,.3f);
    for(int i=0;i<2;++i){const float e=i?-1.f:1.f;float t=c+(i?.5f:0.f);t-=std::floor(t);      // 0 to .6: holds and draws the line in at one speed; then opens, goes back beside the line, takes it again
        const float back=sat((t-.6f)/.4f),along=t<.6f?1-t/.6f:ease(.12f,.88f,back),off=ease(0,.22f,back)*(1-ease(.78f,1,back));const V p=a+ax*(swing*along);
        const V f=across(g.dir(-e*.95f,.10f,.25f),ax),n=across(g.dir(-e*.15f,-.55f,1),ax);HandPose h=hold(p,f,n,r,k,ax);h.pole=g.dir(e*.75f,-1,-.35f);
        if(off>0){HandPose o=rest(h.wrist+g.dir(e*.060f*k,-.030f*k,-.015f*k),h.f,h.n,.45f);o.pole=h.pole;h=between(h,o,off);}s.hand[i]=h;}
    Passer q(w,s);q.f.hue[Straw]={.105f,.078f,.046f};q.f.thing(Straw,a,wheel,r,r);
    const V foot=g(.26f*k,.030f,.30f*k);V last=a;for(int j=1;j<=7;++j){const float u=j/7.f;const V p=mix(a,foot,u)+V{0,-.17f*k*u*(1-u)*4*.55f,0}+g.r*(.05f*u*(1-u)*4);q.f.thing(Straw,last,p,r,r);last=p;}
    for(int turn=0;turn<2;++turn){const float R=.150f-.022f*turn;V b=foot+g.dir(-R,-.014f+.026f*turn,0);for(int j=1;j<=9;++j){const float t=j*.6981317f+.35f*turn;const V p=foot+g.dir(-R*same::cos(t),-.014f+.026f*turn+.004f*same::sin(3*t),R*same::sin(t));q.f.thing(Straw,b,p,r,r);b=p;}}
    q.f.close();return q;}
// Waits a moment under a bale of felt, bent forward: two straps over the shoulders, both hands on them. Bale .60 m wide, .40 m thick, corded twice.
inline Passer baler(uint32_t seed,const Place& at,double time){
    Who w=grownup(seed,at,Porter);w.shawl=false;const float H=w.tall,k=H/1.72f;const Turn g({0,0,0},0);Stance s=easyStand(w,{0,0,0},0,{.9f*float(same::sin(time*.19+seed%7)),1.05f,-2.6f},seed);s.lean=.34f;s.tilt=.10f;s.roll*=.35f;settle(w,s);s=living(s,w,time,.2f,.6f);s.lean+=.0f;
    const Person b(w,s,false);const float o_=(.066f*mix(1,b.bw,.6f)+.010f)*H+(w.coat>0?w.thick:0.f);
    for(int i=0;i<2;++i){const float e=i?-1.f:1.f;const V p=b.che.out(V{e*.062f*H,.020f*H,-o_-.012f});s.hand[i]=hold(p,unit(b.che.y*.75f-b.che.x*(e*.5f)-b.che.z*.2f),unit(b.che.z),.012f,k,b.che.y);s.hand[i].pole=g.dir(e*.7f,-1,-.1f);}
    Passer q(w,s);const Frame& c=q.p.che;const float R=.185f,half=.29f;const V m=c.out(V{0,.030f*H,o_+R*.96f}),x=c.x;const V bale=mix(V{.30f,.235f,.155f},V{.17f,.125f,.085f},rnd(int(seed),151));
    q.f.hue[Straw]=bale;q.f.hue[Straw]=bale*1.12f;q.f.hue[Wood]={.085f,.062f,.038f};
    for(int j=0;j<3;++j){const float u=(j-1)*.200f;q.f.thing(Straw,m+x*(u-.062f),m+x*(u+.062f),R+.012f*rnd(int(seed)+j,154),R+.012f*rnd(int(seed)+j,155));}q.f.thing(Straw,m-x*half,m+x*half,R*.93f,R*.93f,true);{const V d=unit(c.y*.6f-c.z);q.f.thing(Straw,m-x*(half-.02f)+d*(R*.93f),m+x*(half-.05f)+d*(R*.90f),.030f,.024f);}for(float e:{1.f,-1.f}){q.f.thing(Wood,m+x*(e*.100f-.007f),m+x*(e*.100f+.007f),R+.007f,R+.007f,true);
        const V p0=c.out(V{e*.058f*H,.112f*H,o_*.55f}),p1=c.out(V{e*.060f*H,.120f*H,-.012f*H}),p2=c.out(V{e*.062f*H,.020f*H,-o_-.010f}),p3=c.out(V{e*.082f*H,-.085f*H,-o_*.55f});q.f.thing(Wood,p0,p1,.012f,.012f);q.f.thing(Wood,p1,p2,.012f,.012f);q.f.thing(Wood,p2,p3,.012f,.012f);}
    q.f.close();return q;}
// Sits and mends a sheet of felt that lies over both knees and hangs down in front. seat: height of the stool (.45) or of a step; one hand holds the cloth, the other draws the thread up and goes back.
inline Passer mender(uint32_t seed,const Place& at,double time,float seat=.45f){
    const Who w=grownup(seed,at);const float H=w.tall,k=H/1.72f;const Turn g({0,0,0},0);Stance s=sitting(w,{0,0,0},0,seat,.72f,.30f,Listen,{0,.55f,-.45f},seed|1);s.lean=.20f;s.tilt=.02f;s.roll=0;s.twist=0;s.smile=0;
    const float top=seat+.090f*H+(w.coat>0?w.thick:0.f);const V stitch=g(-.045f*k,top+.050f,.300f*k);const double turns=time/3.4+rnd(int(seed),152);const float c=float(turns-std::floor(turns)),pull=ease(.18f,.58f,c)*(1-ease(.70f,.97f,c));
    const V needle=stitch+g.dir((.045f+.150f*pull)*k,(.018f+.205f*pull)*k,-.030f*pull*k);s.look=stitch;s=living(s,w,time);
    s.hand[1]=rest(stitch+g.dir(-.085f*k,.032f*k,-.050f*k),g.dir(.85f,-.18f,.50f),g.dir(.10f,-1,.05f),.42f);s.hand[1].spread=.01f;s.hand[1].pole=g.dir(-.9f,-.6f,-.3f);
    s.hand[0]=rest(needle+g.dir(.060f*k,.030f*k,-.055f*k),g.dir(-.62f,-.32f,.70f),g.dir(-.55f,-.65f,-.40f),.70f);s.hand[0].spread=0;s.hand[0].pole=g.dir(.9f,-.55f,-.3f);
    Passer q(w,s);q.f.hue[Straw]=mix(V{.27f,.075f,.045f},V{.31f,.23f,.125f},rnd(int(seed),153));q.f.hue[Wood]={.42f,.36f,.25f};
    const float knee=.455f*k;for(int j=0;j<17;++j){const float x=(j-8)*.0350f,fold=same::sin(j*1.05f+seed%7),wave=.007f*fold,d=.030f*same::sin(j*.41f+.7f)+.012f*fold;const V p0=g(x,top+wave*.5f,.12f*k),p1=g(x,top+.004f+wave,knee),p2=g(x*1.05f,seat-.175f+d-.050f*std::abs(x)/.29f,knee+.012f+.030f*fold);q.f.thing(Straw,p0,p1,.0275f,.0275f);q.f.thing(Straw,p1,p2,.0275f,.0260f);}
    q.f.thing(Wood,stitch-V{0,.03f,0},needle,.0012f,.0012f);if(seat>.2f)q.f.thing(Wood,g(0,.0f,0),g(0,seat-.012f,0),.150f,.165f,true);
    q.f.close();return q;}
}
