#pragma once
// STREET. Five people for the first street: one sweeps, two talk, one carries a rolled carpet up the stairs, one leans at a window.
// Each stands at the origin of its own frame, feet on y = 0, face along -z (the engine looks along +z: turn by half a circle).
// All motion is a smooth function of time; feet on the ground and hands on things stay where they are.
#include "crowd.hpp"
namespace civ::life {
struct Passer {Person p;Figure f;Passer(const Who& w,const Stance& s):p(w,clearArms(w,s),false),f(p){}};
inline V across(V v,V axis){return unit(v-axis*dot(v,axis));}
// Nobody under 18: for all who stay where a player comes close and stands still (doorway, bench, table, stall). A child's body is not good enough for that yet (trial-4).
// Children: circle, pair:1, bun, walker. Place those only in lanes and on squares.
inline Who grownup(uint32_t seed,const Place& at,int work=Leisure){const Who w=someone(seed,at,-1,work);return w.age<18?someone(seed,at,20+40*rnd(int(seed),83),work):w;}
inline Passer sweeper(uint32_t seed,const Place& at,double time){
    Who w=someone(seed,at,54,Gardener);const float k=w.tall/1.72f,t=float(std::fmod(time*2.1+seed%7,6.283185307));Stance s=standing(w,{0,0,0},0,Wait+9,{0,.1f,-1},seed);const Turn g({0,0,0},0);
    const float push=same::cos(t),back=ease(0,1,-same::sin(t)*-1.f);const V head=g(.05f+.36f*push,.045f+.05f*back,.66f),top=g(-.13f*k,1.32f*k,.20f*k),ax=unit(top-head);const float L=len(top-head);
    s.foot[0]=g(.13f,0,-.12f);s.foot[1]=g(-.11f,0,.16f);s.toe[0]=.35f;s.toe[1]=-.10f;s.lean=.26f;s.tilt=.10f;s.twist=.16f*push;s.roll=-.03f*push;s.hips.x=.02f*push;s.look=head;
    const V low=head+ax*(L*.72f),high=head+ax*(L*.95f);
    s.hand[0]=hold(low,across(g.dir(-1,.1f,.35f),ax),across(g.dir(.25f,-.1f,1),ax),.0135f,k,ax);s.hand[0].pole=g.dir(.8f,-1,-.4f);s.hand[1]=hold(high,across(g.dir(1,.1f,.35f),ax),across(g.dir(-.25f,-.1f,1),ax),.0135f,k,ax);s.hand[1].pole=g.dir(-.9f,-.7f,-.4f);settle(w,s);
    Passer q(w,s);q.f.thing(Wood,head,top,.0135f,.0125f);const V side=unit(cross(ax,g.f)),down=unit(ax*-1.f+g.f*.15f);
    if(at.air<-2){      // deep cold: he clears snow. A wooden shovel: a flat blade of boards, a little hollow, its edge near the ground, and a bar across the end of the shaft
        const V flat=unit(g.f*.94f+V{0,-.34f,0}),up=unit(cross(side,flat)),b0=head+ax*.10f;for(int i=0;i<15;++i){const float e=(i-7)/7.f;const V h=side*(.150f*e)+(up.y>0?up:up*-1.f)*(.026f*e*e);q.f.thing(Wood,b0+h,b0+flat*.330f+h,.0125f,.0115f,true);}
        q.f.thing(Wood,b0+flat*.335f-side*.158f,b0+flat*.335f+side*.158f,.0125f,.0125f,true);q.f.thing(Wood,b0-side*.120f+flat*.02f,b0+side*.120f+flat*.02f,.0150f,.0150f,true);q.f.thing(Wood,top-side*.055f,top+side*.055f,.0145f,.0145f,true);q.f.close();return q;}
    for(int i=0;i<13;++i){const float e=(i-6)/6.f,z=i%2?.014f:-.010f;q.f.thing(Straw,head+ax*.19f+side*(.016f*e)+g.f*(z*.5f),head+down*(.035f+.012f*rnd(i,int(seed)))+side*((.150f+.012f*rnd(int(seed),i))*e)+g.f*z,.0085f,.0135f,true);}q.f.thing(Wood,head+ax*.135f-side*.034f,head+ax*.135f+side*.034f,.0165f,.0165f);q.f.thing(Wood,head+ax*.085f-side*.022f,head+ax*.085f+side*.022f,.021f,.021f);q.f.close();return q;}
inline Passer talker(uint32_t seed,const Place& at,double time,bool speaks){
    const float old=rnd(int(faceOf(seed)),83);const Who w=someone(seed,at,newLook()?20+44*old:speaks?63.f:31.f);const float turn=float(same::sin(std::fmod(time*.21+seed,999999996.7)));Stance s=standing(w,{0,0,0},0,speaks?Tell:Wait,{0,1.52f,-1.05f},seed);if(!speaks)s.smile=newLook()?.10f+.80f*rnd(int(seed),84):.55f;s.twist+=.03f*turn;return Passer(w,living(s,w,time,1));}
// gait: cycles, two steps each. First: front edge of tread n at n * run ahead of the origin, its top at (n+1) * rise. The person climbs in place in
// this frame; `moved` tells how far ahead and up it has come (add it to the place, or start again below).
inline Passer climber(uint32_t seed,const Place& at,double gait,float run,float rise,V& moved){
    Who w=someone(seed,at,37,Porter);const float k=w.tall/1.72f;const double whole=std::floor(gait);const float c=float(gait-whole),X=2*run*c;Stance s=standing(w,{0,0,0},0,Wait+9,{0,1.75f,-3},seed);s.firm=false;const Turn g({0,0,0},0);
    for(int i=0;i<2;++i){float a=c-(i?.5f:0.f);const float n=std::floor(a),t=a-n;const float step=2*n+(i?1:0),sw=sat((t-.62f)/.38f);const float x=run*(step+2*ease(.10f,.95f,sw)),y=rise*(step+1+2*ease(0,.62f,sw))+.045f*same::sin(3.14159265f*sw);s.foot[i]=g((i?-1.f:1.f)*.075f*k,y,x-X+.28f);s.heel[i]=.40f*ease(.46f,.62f,t)*(1-ease(.05f,.6f,sw));s.toe[i]=(i?-1.f:1.f)*.10f;}
    const float up=rise/run*(X-.28f)+rise*1.35f,a=6.2831853f*c;s.hips=g(-.024f*same::cos(a-1.9f),up+Person::hips(w)-.012f,.02f);s.lean=.20f;s.tilt=.07f;s.roll=-.05f+.03f*same::sin(a);s.twist=.05f*same::sin(a);s.look=g(0,up+1.25f,2.2f);settle(w,s);const V carried{0,s.hips.y-Person::hips(w)+.004f*w.tall,0};for(int i=0;i<2;++i)s.hand[i].wrist=s.hand[i].wrist+carried;
    const Person bare(w,s,false);const float R=.105f;const V ax=unit(g.dir(.10f,.16f,1)),mid=bare.sh[0]+g.dir(.030f,.042f*w.tall+R*.92f,-.02f);const V grip=mid+ax*(.33f*k);
    s.hand[0]=rest(grip+V{0,-.03f,0}+g.r*(R+.016f)+ax*(-.06f),unit(ax*.45f+V{0,1,0}-g.r*.25f),g.r*-1.f,.55f);s.hand[0].spread=.16f;s.hand[0].pole=g.dir(.7f,-1,.1f);s.hand[1].wrist=s.hand[1].wrist+V{0,0,.12f*same::sin(a)};
    Passer q(w,s);auto along=[&](float e){return mid+ax*e+V{0,-.085f*e*e/(.78f*.78f),0};};for(int j=0;j<6;++j)q.f.thing(Scarf,along(-.78f+.26f*j),along(-.52f+.26f*j),R,R,j==0||j==5);
    q.f.rolled=R;q.f.end[0]=along(-.78f);q.f.axis[0]=unit(along(-.78f)-along(-.52f));q.f.end[1]=along(.78f);q.f.axis[1]=unit(along(.78f)-along(.52f));for(float e:{-.42f,.50f})for(int j=0;j<2;++j)q.f.thing(Straw,along(e+.012f*j),along(e+.012f*j+.010f),R+.004f,R+.004f,true);q.f.close();if(!w.scarf)q.f.hue[Scarf]={.26f,.06f,.04f};
    // Local height 0 is the ground at the foot of the stairs: the person has risen by what `moved` says beyond this cycle's part.
    moved=g.dir(0,rise*2*float(whole),2*run*float(whole)+X-.28f+std::min(.15f,run-.012f-.0905f*w.tall));return q;}      // feet come down in the middle of the treads, on short ones with the toe 12 mm before the next riser
// Anybody, for the places the house kit marks: age, build, clothes and side of the body all come from the seed.
inline Passer anybody(uint32_t seed,const Place& at,double time,int action,int work=Leisure){const Who w=grownup(seed,at,work);return Passer(w,acting(w,action,0,0,time));}
// On the way, and standing still for a while, in one: gait counts cycles, speed in m/s, 0 stands with hanging arms. No jump at any speed. (acting() changes the whole
// pose at .05 m/s, and living() moves the weight only while the feet are near each other: twice a step the hips jumped.)
inline Stance moving(const Who& w,float gait,float speed,double time){const Stance a=walking(w,{0,0,0},0,gait,speed,{0,1.45f,-4});Stance s=living(a,w,time);const float still=(1-ease(.0f,.41f,speed))*(1-ease(.15f,.38f,len(a.foot[0]-a.foot[1])));s.hips=a.hips+(s.hips-a.hips)*still;s.roll=mix(a.roll,s.roll,still);settle(w,s);return s;}
inline Passer walker(uint32_t seed,const Place& at,double time,float speed,int work=Leisure){const Who w=someone(seed,at,-1,work);const double g=time*speed/cycle(speed);return Passer(w,moving(w,float(g-std::floor(g)),speed,time));}
// On a bench without a table: hands in the lap. Origin on the ground under the hips.
// own: sits in a way of his own and looks about. Without it as on a cart: upright, feet and hands close, so that nothing reaches into what stands before or beside the seat.
inline Passer bencher(uint32_t seed,const Place& at,double time,float seat,bool own=false){const Who w=grownup(seed,at);const float k=w.tall/1.72f;Stance s=sitting(w,{0,0,0},0,seat,.72f,.30f,Listen,{seed&1?.9f:-.9f,1.15f,-1.6f},seed);const Turn g({0,0,0},0);
    for(int i=0;i<2;++i){const float e=i?-1.f:1.f;s.hand[i]=rest(g(e*.085f*k,seat+.105f*w.tall,(.17f+.02f*i)*k),g.dir(-e*.75f,-.12f,.8f),{0,-1,0},.5f);s.hand[i].pole=g.dir(e,-.5f,-.6f);}
    // Nobody sits like their neighbour: 0 hands on the thighs, 1 bent forward with the forearms on the thighs, 2 leaning back with the legs out, 3 turned aside with a hand on the bench, 4 one foot drawn back, hands on one knee.
    const int how=own?int(rnd(int(seed),91)*4.99f):0;const float H=w.tall,q=seed&1?-1.f:1.f;const int near_=q>0?0:1;
    if(how==1&&w.age<70){s.lean=.60f;s.tilt=.12f;s.look=g(q*.5f,.75f,1.9f);for(int i=0;i<2;++i){const float e=i?-1.f:1.f;s.foot[i]=g(e*.155f*k,0,(.36f+.05f*i)*k);s.hand[i]=rest(g(e*.052f*k,seat+(.072f+.014f*i)*H,(.415f+.018f*i)*k),g.dir(-e*.62f,-.62f,.48f),g.dir(-e*.45f,-.25f,-.85f),.85f);s.hand[i].spread=0;s.hand[i].pole=g.dir(e*.9f,-.45f,-.5f);}}
    if(how==2){s.lean=-.17f;s.tilt=-.16f;s.look=g(q*.7f,1.35f,3.2f);for(int i=0;i<2;++i){const float e=i?-1.f:1.f;s.foot[i]=g(e*.085f*k,0,(i==near_?.60f:.50f)*k);s.toe[i]=e*.30f;s.hand[i]=rest(g(e*.060f*k,seat+(.098f+.016f*i)*H,(.150f+.022f*i)*k),g.dir(-e*.95f,-.18f,.30f),g.dir(0,-.80f,-.60f),.80f);s.hand[i].spread=0;s.hand[i].pole=g.dir(e,-.35f,-.5f);}}
    if(how==3){s.lean=.02f;s.roll=-q*.07f;s.twist=q*.20f;s.look=g(q*2.2f,1.25f,1.3f);const V at_=g(q*.300f*k,seat+.012f,.010f*k);flat(s,near_,at_,g.dir(q*.35f,0,1),k,g.dir(q*.8f,.1f,-.9f));}
    if(how==4){const float x=q*.125f*k;s.lean=.10f;s.foot[1-near_]=g(-q*.10f*k,0,.13f*k);s.heel[1-near_]=.55f;s.look=g(-q*1.1f,1.20f,1.8f);for(int j=0;j<2;++j){const int i=j?1-near_:near_;const float e=i?-1.f:1.f;s.hand[i]=rest(g(x+e*.020f*k,seat+(.098f+.019f*j)*H,(.255f-.020f*j)*k),g.dir(-e*.55f,-.15f,.82f),{0,-1,0},.62f);s.hand[i].spread=.01f;s.hand[i].pole=g.dir(e,-.45f,-.55f);}}
    return Passer(w,living(s,w,time,0,own?1.f:-1.f));}
// Calm people indoors. Origin on the floor under the hips.
// Reads a book: it rests on nothing, both hands hold its lower outer edges, thumbs before the pages.
inline Passer reader(uint32_t seed,const Place& at,double time,float seat){const Who w=grownup(seed,at);const float k=w.tall/1.72f;Stance s=sitting(w,{0,0,0},0,seat,.72f,.30f,Listen,{0,.7f,-.5f},seed|1);const Turn g({0,0,0},0);
    s.lean=.02f;s.tilt=-.06f;s.twist=0;s.roll=0;s.smile=0;const V up=g.dir(0,.70f,.71f),face=g.dir(0,.71f,-.70f),c=g(0,seat+.30f*k,.31f*k);s.look=c+up*.03f;
    for(int i=0;i<2;++i){const float e=i?-1.f:1.f;s.hand[i]=hold(c+g.r*(e*.135f)-up*.045f,unit(up*.75f-g.r*(e*.55f)),face,.008f,k,up);s.hand[i].pole=g.dir(e*.8f,-1,-.3f);}
    s=living(s,w,time);Passer q(w,s);for(int i=0;i<2;++i){const float e=i?-1.f:1.f;for(int j=0;j<14;++j){const float u=j/13.f;const V o=c+g.r*(e*(.005f+.0105f*j))+face*(.004f+.012f*u-.010f*u*u);q.f.thing(Straw,o-up*.102f,o+up*.102f,.0088f,.0088f,true);}}q.f.book=true;q.f.leaf=face;q.f.top=up;q.f.fold=c;      // one layer: pages on the reader's side, cover on the other (look)
    q.f.hue[Straw]={.62f,.57f,.47f};q.f.cover=mix(w.under,V{.16f,.05f,.04f},.6f);q.f.close();return q;}
// Sits at a table (its edge .30 m ahead) and drinks now and then: the cup goes up and down in 14 s.
inline Passer diner(uint32_t seed,const Place& at,double time,float seat,float table){const Who w=grownup(seed,at);const float k=w.tall/1.72f;const Turn g({0,0,0},0);V high;Stance s=sitting(w,{0,0,0},0,seat,table,.30f,Drink,{.2f,table+.35f,-1.1f},seed,&high,.034f);
    const float u=turnOf(float(std::fmod((time+seed%97)/14.,1.))),lift=ease(.30f,.42f,u)*(1-ease(.56f,.70f,u));const V low=g(.12f,table+.047f,.44f),c=mix(low,high,lift)+V{0,.05f*same::sin(3.14159f*lift),0};
    s.hand[0]=hold(c,g.dir(-.6f,.05f,1),g.dir(-1,0,-.6f),.034f,k,unit(V{0,1,0}+g.f*(-.10f*lift)));s.hand[0].pole=g.dir(.8f,-1,-.2f);s=living(s,w,time);Passer q(w,s);const V ax=unit(V{0,1,0}+g.f*(-.10f*lift));
    q.f.thing(Straw,c-ax*.045f,c+ax*.045f,.030f,.034f,true);q.f.hue[Straw]=mix(V{.50f,.47f,.41f},w.under,.4f);q.f.close();return q;}
// Stands at a worktop and stirs: pot .34 m ahead, one turn in 2.6 s with pauses, the other hand on the pot's rim side of the worktop.
inline Passer cook(uint32_t seed,const Place& at,double time,float top){const Who w=grownup(seed,at,Kitchen);const float k=w.tall/1.72f;Stance s=standing(w,{0,0,0},0,Wait+9,{0,top,-.4f},seed);const Turn g({0,0,0},0);s.lean=.14f;s.tilt=.04f;s.twist=0;
    const double beat=time/2.6+seed%13;const float a=6.2831853f*float(beat-std::floor(beat));const V pot=g(.10f,top,.36f),dip=pot+V{.045f*same::cos(a),.05f,.045f*same::sin(a)},ax=unit(V{.10f+.10f*same::cos(a),1,.16f+.10f*same::sin(a)}),grip=dip+ax*.27f;
    s.look=pot;s.hand[0]=hold(grip,across(g.dir(-.8f,.0f,.7f),ax),across(g.dir(-.6f,-.1f,-.7f),ax),.008f,k,ax);s.hand[0].pole=g.dir(.9f,-.8f,-.3f);flat(s,1,g(-.20f,top,.27f),g.dir(.25f,0,1),k,g.dir(-.9f,-.6f,-.5f));settle(w,s);
    s.look=pot;Passer q(w,s);q.f.thing(Wood,dip,dip+ax*.34f,.0085f,.007f);q.f.thing(Straw,pot,pot+V{0,.125f,0},.108f,.112f,true);q.f.thing(Straw,pot+V{-.15f,.095f,0},pot+V{.15f,.095f,0},.010f,.010f);q.f.hue[Straw]={.13f,.135f,.15f};q.f.close();return q;}
// sill: height of the window sill above the floor the person stands on; deep: from the body to its middle.
inline Passer leaner(uint32_t seed,const Place& at,double time,float sill,float deep){const Who w=someone(seed,at,68);Stance s=forearms(w,{0,0,0},0,sill,deep,.012f,{.7f,-.9f,-5},seed);return Passer(w,living(s,w,time,0,.8f));}
}
