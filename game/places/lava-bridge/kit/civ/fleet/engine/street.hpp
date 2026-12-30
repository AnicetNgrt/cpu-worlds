#pragma once
// STREET. Five people for the first street: one sweeps, two talk, one carries a rolled carpet up the stairs, one leans at a window.
// Each stands at the origin of its own frame, feet on y = 0, face along -z (the engine looks along +z: turn by half a circle).
// All motion is a smooth function of time; feet on the ground and hands on things stay where they are.
#include "crowd.hpp"
namespace civ::life {
struct Passer {Person p;Figure f;Passer(const Who& w,const Stance& s):p(w,s,false),f(p){}};
inline V across(V v,V axis){return unit(v-axis*dot(v,axis));}
inline Passer sweeper(uint32_t seed,const Place& at,double time){
    Who w=someone(seed,at,54,Gardener);const float k=w.tall/1.72f,t=float(std::fmod(time*2.1+seed%7,6.283185307));Stance s=standing(w,{0,0,0},0,Wait+9,{0,.1f,-1},seed);const Turn g({0,0,0},0);
    const float push=std::cos(t),back=ease(0,1,-std::sin(t)*-1.f);const V head=g(.05f+.36f*push,.045f+.05f*back,.66f),top=g(-.13f*k,1.32f*k,.20f*k),ax=unit(top-head);const float L=len(top-head);
    s.foot[0]=g(.13f,0,-.12f);s.foot[1]=g(-.11f,0,.16f);s.toe[0]=.35f;s.toe[1]=-.10f;s.lean=.26f;s.tilt=.10f;s.twist=.16f*push;s.roll=-.03f*push;s.hips.x=.02f*push;s.look=head;
    const V low=head+ax*(L*.66f),high=head+ax*(L*.95f);
    s.hand[0]=hold(low,across(g.dir(-1,.1f,.35f),ax),across(g.dir(.25f,-.1f,1),ax),.0135f,k,ax);s.hand[0].pole=g.dir(.8f,-1,-.4f);s.hand[1]=hold(high,across(g.dir(1,.1f,.35f),ax),across(g.dir(-.25f,-.1f,1),ax),.0135f,k,ax);s.hand[1].pole=g.dir(-.9f,-.7f,-.4f);settle(w,s);
    Passer q(w,s);q.f.thing(Wood,head,top,.0135f,.0125f);const V side=unit(cross(ax,g.f)),down=unit(ax*-1.f+g.f*.15f);for(int i=0;i<13;++i){const float e=(i-6)/6.f,z=i%2?.014f:-.010f;q.f.thing(Straw,head+ax*.19f+side*(.016f*e)+g.f*(z*.5f),head+down*(.035f+.012f*rnd(i,int(seed)))+side*((.150f+.012f*rnd(int(seed),i))*e)+g.f*z,.0085f,.0135f,true);}q.f.thing(Wood,head+ax*.135f-side*.034f,head+ax*.135f+side*.034f,.0165f,.0165f);q.f.thing(Wood,head+ax*.085f-side*.022f,head+ax*.085f+side*.022f,.021f,.021f);q.f.close();return q;}
inline Passer talker(uint32_t seed,const Place& at,double time,bool speaks){
    const Who w=someone(seed,at,speaks?63.f:31.f);const float turn=float(std::sin(time*.21+seed));Stance s=standing(w,{0,0,0},0,speaks?Tell:Wait,{0,1.52f,-1.05f},seed);if(!speaks)s.smile=.55f;s.twist+=.03f*turn;return Passer(w,living(s,w,time));}
// gait: cycles, two steps each. First: front edge of tread n at n * run ahead of the origin, its top at (n+1) * rise. The person climbs in place in
// this frame; `moved` tells how far ahead and up it has come (add it to the place, or start again below).
inline Passer climber(uint32_t seed,const Place& at,double gait,float run,float rise,V& moved){
    Who w=someone(seed,at,37,Porter);const float k=w.tall/1.72f;const double whole=std::floor(gait);const float c=float(gait-whole),X=2*run*c;Stance s=standing(w,{0,0,0},0,Wait+9,{0,1.75f,-3},seed);const Turn g({0,0,0},0);
    for(int i=0;i<2;++i){float a=c-(i?.5f:0.f);const float n=std::floor(a),t=a-n;const float step=2*n+(i?1:0),sw=sat((t-.62f)/.38f);const float x=run*(step+2*ease(.10f,.95f,sw)),y=rise*(step+1+2*ease(0,.62f,sw))+.045f*std::sin(3.14159265f*sw);s.foot[i]=g((i?-1.f:1.f)*.075f*k,y,x-X+.28f);s.heel[i]=.40f*ease(.46f,.62f,t)*(1-ease(.05f,.6f,sw));s.toe[i]=(i?-1.f:1.f)*.10f;}
    const float up=rise/run*(X-.28f)+rise*1.35f,a=6.2831853f*c;s.hips=g(-.024f*std::cos(a-1.9f),up+Person::hips(w)-.012f,.02f);s.lean=.20f;s.tilt=.07f;s.roll=-.05f+.03f*std::sin(a);s.twist=.05f*std::sin(a);s.look=g(0,up+1.25f,2.2f);settle(w,s);const V carried{0,s.hips.y-Person::hips(w)+.004f*w.tall,0};for(int i=0;i<2;++i)s.hand[i].wrist=s.hand[i].wrist+carried;
    const Person bare(w,s,false);const float R=.105f;const V ax=unit(g.dir(.10f,.16f,1)),mid=bare.sh[0]+g.dir(.030f,.042f*w.tall+R*.92f,-.02f);const V grip=mid+ax*(.33f*k);
    s.hand[0]=rest(grip+V{0,-.03f,0}+g.r*(R+.016f)+ax*(-.06f),unit(ax*.45f+V{0,1,0}-g.r*.25f),g.r*-1.f,.55f);s.hand[0].spread=.16f;s.hand[0].pole=g.dir(.7f,-1,.1f);s.hand[1].wrist=s.hand[1].wrist+V{0,0,.12f*std::sin(a)};
    Passer q(w,s);auto along=[&](float e){return mid+ax*e+V{0,-.085f*e*e/(.78f*.78f),0};};for(int j=0;j<6;++j)q.f.thing(Scarf,along(-.78f+.26f*j),along(-.52f+.26f*j),R,R,j==0||j==5);
    q.f.rolled=R;q.f.end[0]=along(-.78f);q.f.axis[0]=unit(along(-.78f)-along(-.52f));q.f.end[1]=along(.78f);q.f.axis[1]=unit(along(.78f)-along(.52f));for(float e:{-.42f,.50f})for(int j=0;j<2;++j)q.f.thing(Straw,along(e+.012f*j),along(e+.012f*j+.010f),R+.004f,R+.004f,true);q.f.close();if(!w.scarf)q.f.hue[Scarf]={.26f,.06f,.04f};
    // Local height 0 is the ground at the foot of the stairs: the person has risen by what `moved` says beyond this cycle's part.
    moved=g.dir(0,rise*2*float(whole),2*run*float(whole)+X-.13f);return q;}      // -.13: feet come down in the middle of the treads
// Anybody, for the places the house kit marks: age, build, clothes and side of the body all come from the seed.
inline Passer anybody(uint32_t seed,const Place& at,double time,int action,int work=Leisure){const Who w=someone(seed,at,-1,work);return Passer(w,acting(w,action,0,0,time));}
// On the way, and standing still for a while, in one: gait counts cycles, speed in m/s, 0 stands with hanging arms. No jump at any speed. (acting() changes the whole
// pose at .05 m/s, and living() moves the weight only while the feet are near each other: twice a step the hips jumped.)
inline Stance moving(const Who& w,float gait,float speed,double time){const Stance a=walking(w,{0,0,0},0,gait,speed,{0,1.45f,-4});Stance s=living(a,w,time);const float still=(1-ease(.0f,.41f,speed))*(1-ease(.15f,.38f,len(a.foot[0]-a.foot[1])));s.hips=a.hips+(s.hips-a.hips)*still;s.roll=mix(a.roll,s.roll,still);settle(w,s);return s;}
inline Passer walker(uint32_t seed,const Place& at,double time,float speed,int work=Leisure){const Who w=someone(seed,at,-1,work);const double g=time*speed/cycle(speed);return Passer(w,moving(w,float(g-std::floor(g)),speed,time));}
// On a bench without a table: hands in the lap. Origin on the ground under the hips.
inline Passer bencher(uint32_t seed,const Place& at,double time,float seat){const Who w=someone(seed,at);const float k=w.tall/1.72f;Stance s=sitting(w,{0,0,0},0,seat,.72f,.30f,Listen,{seed&1?.9f:-.9f,1.15f,-1.6f},seed);const Turn g({0,0,0},0);
    for(int i=0;i<2;++i){const float e=i?-1.f:1.f;s.hand[i]=rest(g(e*.085f*k,seat+.105f*w.tall,(.17f+.02f*i)*k),g.dir(-e*.75f,-.12f,.8f),{0,-1,0},.5f);s.hand[i].pole=g.dir(e,-.5f,-.6f);}return Passer(w,living(s,w,time));}
// sill: height of the window sill above the floor the person stands on; deep: from the body to its middle.
inline Passer leaner(uint32_t seed,const Place& at,double time,float sill,float deep){const Who w=someone(seed,at,68);Stance s=forearms(w,{0,0,0},0,sill,deep,.012f,{.7f,-.9f,-5},seed);return Passer(w,living(s,w,time));}
}
