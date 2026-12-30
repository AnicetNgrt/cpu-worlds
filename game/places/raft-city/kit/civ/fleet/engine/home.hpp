#pragma once
// HOME. Somebody who sits at a table by day, gets up in the evening, carries the bowl home and goes in at an open door; in the morning the same way back.
// Everything follows from the local solar hour (set once per picture) and the game's time: no memory, the same for every player, nobody appears or vanishes but behind the door.
// Getting up: what stands on the table goes into the bowl, the body turns on the seat away from the neighbour, one leg after the other comes over the bench, then up and off.
#include "table.hpp"
#include "circuit.hpp"
#include "groups.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <vector>
namespace civ::life {
inline double& dayHour(){static double h=12;return h;}                              // local solar hour, 0 to 24; the engine sets it before the people are made
struct Home {
    static constexpr double Hour=20.66,Up=8.0;                                       // seconds of game time in an hour of the day; seconds from the seat to the first step
    int how=0;bool right=false;unsigned seed=0;float seat=.45f;double leave=20,back=7;std::shared_ptr<const Circuit> out,in;double from[2]={0,0},to[2]={0,0};      // out, in: metres along the route
    using Points=std::vector<std::array<double,3>>;
    // A row of points and, beyond its end, a way nobody walks: straight on for eyes and next steps, then far aside back to its start. The row's own part comes first.
    static std::shared_ptr<const Circuit> closed(Points q,double v){const size_t n=q.size();const std::array<double,3> a=q[n-2],b=q[n-1],s=q[0],o=q[1];const double l=std::max(1e-6,std::hypot(b[0]-a[0],b[2]-a[2])),m=std::max(1e-6,std::hypot(o[0]-s[0],o[2]-s[2]));
        const double dx=(b[0]-a[0])/l*.5,dz=(b[2]-a[2])/l*.5,ex=(o[0]-s[0])/m*.5,ez=(o[2]-s[2])/m*.5;for(int i=1;i<=16;++i)q.push_back({b[0]+dx*i,b[1],b[2]+dz*i});const std::array<double,3> e=q.back(),f{s[0]-ex*12,s[1],s[2]-ez*12};
        const int k=std::max(4,int(std::hypot(f[0]-e[0],f[2]-e[2])*2));for(int i=1;i<k;++i){const double u=double(i)/k;q.push_back({e[0]+(f[0]-e[0])*u,e[1]+(f[1]-e[1])*u,e[2]+(f[2]-e[2])*u});}for(int i=0;i<12;++i)q.push_back({f[0]+ex*i,f[1],f[2]+ez*i});return std::make_shared<const Circuit>(q,v);}
    static double nearest(const Circuit& r,const std::array<double,3>& p,double low,double high){double best=low,least=1e18;for(double s=low;s<=high;s+=.01){const Circuit::At a=r.at(s);const double d=(a.x-p[0])*(a.x-p[0])+(a.z-p[2])*(a.z-p[2]);if(d<least){least=d;best=s;}}return best;}
    // points: from beside the seat to where nobody sees them any more, in the seat's own form axes (x to the person's left, z the way they face), about .5 m apart.
    Home()=default;
    Home(const Who& w,int how_,bool right_,unsigned seed_,double leave_,double back_,double v,const Points& p):how(how_),right(right_),seed(seed_),leave(leave_),back(back_){
        double far=0;for(size_t i=1;i<p.size();++i)far+=std::hypot(p[i][0]-p[i-1][0],p[i][2]-p[i-1][2]);
        // They start with one foot just set down (a tenth of a cycle) and arrive the same way: for that the way back begins a little further in, behind the door.
        out=closed(p,v);from[0]=.1*out->cycleOf(w);to[0]=nearest(*out,p.back(),std::max(0.,far-3),far+1);
        Points r(p.rbegin(),p.rend());const std::array<double,3> a=r[0],b=r[1];const double l=std::max(1e-6,std::hypot(a[0]-b[0],a[2]-b[2]));double more=.2;
        for(int turn=0;turn<8;++turn){r[0]={a[0]+(a[0]-b[0])/l*more,a[1],a[2]+(a[2]-b[2])/l*more};in=closed(r,v);from[1]=more;to[1]=nearest(*in,p.front(),std::max(0.,far+more-3),far+more+1);
            const double c=in->cycleOf(w),off=to[1]/c-.1;const double miss=(off-std::round(off))*c;if(std::abs(miss)<.012)break;more-=miss;if(more<.05)more+=c;}}
};
inline std::vector<Home>& homes(){static std::vector<Home> all;return all;}
namespace homeward {
inline Stance shifted(Stance s,V d){s.hips=s.hips+d;s.look=s.look+d;for(int i=0;i<2;++i){s.foot[i]=s.foot[i]+d;s.hand[i].wrist=s.hand[i].wrist+d;s.hand[i].grip.a=s.hand[i].grip.a+d;s.hand[i].grip.b=s.hand[i].grip.b+d;}return s;}
inline V bowlAt(const Who& w,const Stance& s){const float H=w.tall;const Turn g({s.hips.x,0,s.hips.z},s.yaw);return g(0,s.hips.y+.125f*H-.030f,.300f*H/1.72f);}
inline void bothHands(const Who& w,Stance& s,V c,float yaw,HandPose (&h)[2]){(void)s;const Turn g({0,0,0},yaw);(void)w;for(int i=0;i<2;++i){const float q=i?-1.f:1.f;h[i]=rest(c+V{0,-.004f,0}+g.r*(q*.080f)-g.f*.055f,g.dir(-q*.35f,.10f,1),g.dir(-q*.75f,.60f,0),.55f);h[i].pole=g.dir(q*.6f,-1,-.4f);}}
struct Load {V bowl,cup,cax,bread;};
inline Passer drawn(const Meal& m,const Stance& s,const Load& l){Passer q(m.w,s);if(!m.holds)return q;const V up{0,1,0};bowl(q.f,l.bowl,.079f,m.filled);if(m.mug)mugOf(q.f,l.cup,l.cax);if(m.piece)q.f.thing(Crust,l.bread-m.crumb,l.bread+m.crumb,.043f,.036f);(void)up;q.f.hue[Straw]=m.ware;q.f.hue[Wood]=m.food;q.f.close();return q;}
inline Load inBowl(const Meal& m,V o){return {o,o+V{.024f,.092f,0},V{0,1,0},o+V{-.030f,.078f,.012f}};(void)m;}
// On the way: metres s along the route. The answer stands at the route's point; `at` says where that is, in own axes.
// alone: how much of the carrying one hand does by itself (0 both, 1 one), side: which hand; the other arm swings. word: they turn to their neighbour and say something.
struct Manner {float alone=0;int side=0;float word=0,aside=1;};
inline Manner manner(unsigned seed,bool right,double metres){Manner m;const float a=rnd(int(seed),171),d=float(metres);m.side=a<.62f?0:1;m.alone=a<.28f||a>.72f?ease(.5f,2.1f,d)*1.f:0.f;const float from=.6f+3.f*rnd(int(seed),172);m.word=rnd(int(seed),173)<.6f?ease(from,from+.8f,d)*(1-ease(from+3.2f,from+4.4f,d)):0.f;m.aside=right?-1.f:1.f;return m;}
inline V bowlAt(const Who& w,const Stance& s,const Manner& m){const V both=bowlAt(w,s);if(m.alone<=0)return both;const float H=w.tall,k=H/1.72f;const Turn g({s.hips.x,0,s.hips.z},s.yaw);return mix(both,g((m.side?-1.f:1.f)*.185f*k,s.hips.y+.105f*H,.285f*k),m.alone);}
inline Stance onWay(const Who& w,const Circuit& r,double s,double time,V& at,bool holds=true,const Manner& m={}){const Circuit::At o=r.at(s);at=V{-float(o.x),float(o.y),-float(o.z)};Stance q=lapping(w,r,s,time);if(!holds)return q;const V c=bowlAt(w,q,m);HandPose h[2];bothHands(w,q,c,q.yaw,h);
    if(m.alone>0){const Turn g({0,0,0},q.yaw);const int i=m.side;const float e=i?-1.f:1.f,k=w.tall/1.72f;HandPose u=rest(c+V{0,-.040f*k,0}-g.f*(.070f*k),g.dir(-e*.12f,.10f,1),{0,1,0},.32f);u.pole=g.dir(e*.45f,-1,-.45f);h[i]=between(h[i],u,m.alone);h[1-i]=between(h[1-i],q.hand[1-i],m.alone);}
    if(m.word>0){const Turn g({q.hips.x,0,q.hips.z},q.yaw);q.look=mix(q.look,g(m.aside*1.5f,1.45f*w.tall/1.72f,1.5f),m.word*.85f);q.talk=.7f*m.word;}
    for(int i=0;i<2;++i)q.hand[i]=h[i];q.twist*=mix(.35f,.7f,m.alone);return q;}
// Metres after t seconds, from standing: a second and a half until the full pace.
inline double road(double t,double v){return t<=0?0:t<1.5?v*t*t*t/2.25*(1-t/3):v*(t-.75);}
// Somebody who stood at the table turns and takes the two steps to where the way begins, in the last 3 s of the same time.
inline Passer turning(const Meal& m,const Stance& end,float all){const float u=sat((all-.62f)/.38f);const Who& w=m.w;const float k=w.tall/1.72f;Stance s=m.s;float by=end.yaw-m.s.yaw;by-=6.2831853f*std::round(by/6.2831853f);const int lead=by>0?1:0;      // the foot on the side they turn to goes first
    const float a=ease(0,.85f,u);s.yaw=m.s.yaw+by*a;const auto part=[&](float x,float y){return mix(x,y,a);};s.tilt=part(s.tilt,end.tilt);s.lean=part(s.lean,end.lean);s.roll=part(s.roll,end.roll);s.twist=part(s.twist,end.twist);s.cock=part(s.cock,end.cock);s.smile=part(s.smile,end.smile);s.talk*=1-ease(0,.2f,u);s.breath=part(s.breath,end.breath);
    for(int n=0;n<2;++n){const int i=n?1-lead:lead;const float v=n?ease(.48f,1.f,u):ease(.04f,.54f,u),head=m.s.yaw-m.s.toe[i];float d=end.yaw-end.toe[i]-head;d-=6.2831853f*std::round(d/6.2831853f);s.foot[i]=mix(m.s.foot[i],end.foot[i],v)+V{0,.08f*k*same::sin(3.14159265f*v),0};s.toe[i]=s.yaw-(head+d*v);s.heel[i]=mix(m.s.heel[i],end.heel[i],v);}
    s.hips=mix(m.s.hips,end.hips,ease(.05f,.95f,u));{Stance t=s;settle(w,t);s.hips.y=std::min(s.hips.y,t.hips.y);s.hips.y=mix(s.hips.y,end.hips.y,ease(.85f,1.f,u));}
    const Turn g({s.hips.x,0,s.hips.z},s.yaw);s.look=mix(mix(m.s.look,g(0,1.45f,3),ease(0,.3f,u)),end.look,ease(.5f,1.f,u));const float z=ease(0,.9f,u);Load l{m.dish,m.dish,V{0,1,0},m.dish};
    if(m.holds){l.bowl=mix(m.dish,bowlAt(w,s),ease(0,.25f,u));HandPose h[2];bothHands(w,s,l.bowl,s.yaw,h);for(int i=0;i<2;++i)s.hand[i]=between(between(m.s.hand[i],h[i],ease(0,.15f,u)),end.hand[i],ease(.92f,1.f,u));}
    else{const Turn o({m.s.hips.x,0,m.s.hips.z},m.s.yaw),e({end.hips.x,0,end.hips.z},end.yaw);const auto carried=[&](HandPose h,const Turn& f){const V v=h.wrist-f.o,p=h.pole,q=h.f,r=h.n;const auto to=[&](V x){return g.r*dot(x,f.r)+V{0,x.y,0}+g.f*dot(x,f.f);};h.wrist=g.o+to(v);h.pole=to(p);h.f=to(q);h.n=to(r);h.loose=h.keep();h.grip.on=false;return h;};for(int i=0;i<2;++i)s.hand[i]=between(carried(m.s.hand[i],o),carried(end.hand[i],e),z);}      // both ends seen from the turning body
    return drawn(m,s,l);}
// u from 0, seated, to 1, ready for the first step. m: how they sit now; end: the first step, in the seat's axes.
inline Passer rising(const Meal& m,const Stance& end,float u,bool right){
    const Who& w=m.w;const float H=w.tall,k=H/1.72f,side=right?-1.f:1.f;Stance s=m.s;                       // the neighbour sits on the right: turn over the left, and the other way round
    const int near=side>0?0:1,far=1-near;constexpr float seat=.46f;const float around=ease(.20f,.62f,u),yaw0=-side*3.14159265f*around;      // to the right is negative
    float last=end.yaw+side*3.14159265f;last-=6.2831853f*std::round(last/6.2831853f);s.yaw=yaw0+last*ease(.76f,1.f,u);
    const Turn o({0,0,0},0);const auto ring=[&](float a,float r,float x,float y){const Turn t({0,0,0},-side*a);return t(x,y,r);};           // a: how far round, r: ahead there
    const float reach=.40f*k;const V wide[2]={ring(3.14159f,.33f*k,(near==0?.10f:.10f)*k*(near==0?1.f:-1.f),0),ring(3.14159f,.33f*k,.10f*k*(far==0?1.f:-1.f),0)};
    for(int n=0;n<2;++n){const int i=n?far:near;const float from=n?.36f:.20f,to=n?.60f:.44f,t=ease(from,to,u),a0=0.f,lift=same::sin(3.14159265f*sat((u-from-.03f)/(to-from-.04f)));
        const V start=m.s.foot[i];const float turnBy=3.14159265f*t;const float up=(seat+.085f)*lift*(n?1.f:1.f);const V mid=ring(turnBy,reach,(i==0?.09f:-.09f)*k,0);V f=mix(mix(start,mid,ease(0.f,.30f,t)),wide[n],ease(.70f,1.f,t));f.y=mix(start.y,0.f,t)+up;(void)a0;
        float head=-m.s.toe[i]+(-side*turnBy);                                        // where the foot points: yaw less toe
        const float a=n?.90f:.78f,z=n?1.f:.89f,v=ease(a,z,u);f=mix(f,end.foot[i],v);f.y+=.07f*k*same::sin(3.14159265f*v);const float goal=end.yaw-end.toe[i];float d=goal-head;d-=6.2831853f*std::round(d/6.2831853f);head+=d*v;
        s.foot[i]=f;s.toe[i]=s.yaw-head;s.heel[i]=mix(m.s.heel[i]*(1-ease(0,.25f,t))-.75f*lift*lift,end.heel[i],v);      // toes up over the bench: that also keeps the knee on top
        }
    const float rise=ease(.60f,.79f,u),go=ease(.78f,1.f,u);const V feet=(wide[0]+wide[1])*.5f;V hips=mix(m.s.hips,V{feet.x,Person::hips(w),feet.z}*1.f,rise);hips.x=mix(hips.x,mix(feet.x,m.s.hips.x,.10f),rise);hips.x=mix(hips.x,end.hips.x,go);hips.z=mix(hips.z,end.hips.z,go);
    const float bow=same::sin(3.14159265f*sat((u-.52f)/.26f)),swing=same::sin(3.14159265f*sat((u-.20f)/.42f));const float still=ease(.0f,.16f,u);
    s.tilt=mix(mix(m.s.tilt,.0f,rise),end.tilt,go);s.lean=mix(mix(m.s.lean,.02f,still),end.lean,go)+.42f*bow-.10f*swing;s.roll=mix(m.s.roll*(1-still),end.roll,go);s.twist=mix(m.s.twist*(1-still),end.twist,go);s.cock=m.s.cock*(1-still);s.talk=m.s.talk*(1-still);s.smile=mix(m.s.smile,.2f,still);
    s.hips=hips;if(rise>0){Stance t=s;t.hips.y=Person::hips(w);settle(w,t);s.hips.y=mix(m.s.hips.y,t.hips.y,rise);}s.hips.y=mix(s.hips.y,std::min(s.hips.y+1.f,end.hips.y),go);
    const Turn g({s.hips.x,0,s.hips.z},s.yaw);s.look=mix(mix(m.s.look,m.dish+V{0,.03f,0},ease(0,.06f,u)),g(0,mix(s.hips.y,.4f,.5f),1.6f),ease(.18f,.34f,u));s.look=mix(s.look,end.look,go);
    // The bowl is held high while the knees come up. The table is cleared into the bowl: the hand on the free side takes the cup, the other the bread; then both take the bowl.
    const Load in=inBowl(m,m.dish);const float c=ease(.045f,.10f,u),b=ease(.05f,.105f,u);Load l{m.dish,mix(m.cup,in.cup,c)+V{0,.11f*same::sin(3.14159265f*c),0},unit(mix(m.ax,V{0,1,0},c)),mix(m.bread,in.bread,b)+V{0,.10f*same::sin(3.14159265f*b),0}};
    const float high=ease(.17f,.25f,u)*(1-ease(.60f,.74f,u));const V held=bowlAt(w,s);const float take=ease(.15f,.26f,u);if(take>0){const V at=mix(m.dish,held,take)+V{0,.07f*same::sin(3.14159265f*take)+.44f*k*high,0};const V d=at-l.bowl;l.bowl=at;l.cup=l.cup+d;l.bread=l.bread+d;}
    {HandPose both[2];bothHands(w,s,l.bowl,s.yaw*take,both);const int hc=m.cup.x*o.r.x>=0?0:1,hb=1-hc;const float e=hc?-1.f:1.f;HandPose cup=hold(l.cup,o.dir(-e*.6f,0,1),o.dir(-e,0,-.6f),.034f,k,l.cax);cup.pole=o.dir(e*.9f,-.8f,-.3f);
        HandPose crust=rest(l.bread+V{0,.050f,0}-o.f*(.085f*k),o.dir(e*.2f,-.35f,1),{0,-1,0},.7f);crust.pole=o.dir(-e*.9f,-.6f,-.3f);
        const float give=ease(.105f,.15f,u),get=ease(0,.042f,u);s.hand[hc]=between(m.mug?between(m.s.hand[hc],cup,get):m.s.hand[hc],both[hc],m.mug?give:ease(.02f,.15f,u));s.hand[hb]=between(m.piece?between(m.s.hand[hb],crust,get):m.s.hand[hb],both[hb],m.piece?give:ease(.02f,.15f,u));}
    if(u>.94f){const float z=ease(.94f,1.f,u);for(int i=0;i<2;++i)s.hand[i]=between(s.hand[i],end.hand[i],z);s.breath=mix(s.breath,end.breath,z);s.blink=end.blink;}
    return drawn(m,s,l);}
}
// The meal stands still while they get up or sit down: a cup on its way to the mouth would change hands.
inline double mealAt(double time,int state,double t){return state==1?time-t:state==5?time+t:time;}
// The others who go home. how 10: sat on a bench, 11: stood and talked, 12: has a basket of loaves in both arms, which goes along.
enum Leaves {FromBench=10,FromTalk=11,WithBasket=12};
namespace homeward {
inline void basketHands(const Who& w,Stance& s){const float H=w.tall,k=H/1.72f,R=.205f*k;const Turn g({s.hips.x,0,s.hips.z},s.yaw);s.lean=std::min(s.lean,-.05f);const V c=g(0,s.hips.y+.085f*H,(w.coat>0?.140f+w.thick:.125f)*k+R);for(int i=0;i<2;++i){const float e=i?-1.f:1.f;s.hand[i]=rest(c+g.dir(e*(R*.93f+.017f),-.075f*k,-.055f*k),g.dir(-e*.12f,-.18f,1),g.dir(-e,.25f,0),.55f);s.hand[i].pole=g.dir(e*.75f,-1,-.5f);}s.twist*=.35f;}
inline Passer finished(const Meal& m,const Stance& s,int how,unsigned seed){Passer q(m.w,s);if(how==WithBasket){const float k=m.w.tall/1.72f;const Turn g({0,0,0},s.yaw);drawHamper(q,(s.hand[0].wrist+s.hand[1].wrist)*.5f+V{0,.075f*k,0}+g.f*(.055f*k),g,seed);}return q;}
inline Stance strolling(const Who& w,const Circuit& r,double s,double time,V& at,int how){Stance q=onWay(w,r,s,time,at,false);if(how==WithBasket)basketHands(w,q);return q;}
// From the bench: the feet come under, the trunk leans forward, up. to: how they stand then.
inline Stance offBench(const Who& w,const Stance& a,const Stance& b,float v){const float k=w.tall/1.72f;Stance s=a;const float up=ease(.34f,.86f,v),on=ease(.12f,.66f,v),bow=same::sin(3.14159265f*sat((v-.16f)/.66f));
    for(int n=0;n<2;++n){const float t=n?ease(.10f,.34f,v):ease(0,.24f,v);s.foot[n]=mix(a.foot[n],b.foot[n],t)+V{0,.035f*k*same::sin(3.14159265f*t),0};s.toe[n]=mix(a.toe[n],b.toe[n],t);s.heel[n]=mix(a.heel[n],b.heel[n],t);}
    s.hips.x=mix(a.hips.x,b.hips.x,on);s.hips.z=mix(a.hips.z,b.hips.z,on);{Stance t=b;t.hips.x=s.hips.x;t.hips.z=s.hips.z;t.foot[0]=s.foot[0];t.foot[1]=s.foot[1];settle(w,t);s.hips.y=mix(a.hips.y,std::min(b.hips.y,t.hips.y),up);}
    const float z=ease(.05f,.90f,v);s.lean=mix(a.lean,b.lean,z)+.46f*bow*(1-.6f*sat(a.lean/.6f));s.tilt=mix(a.tilt,b.tilt,z);s.roll=mix(a.roll,b.roll,z);s.twist=mix(a.twist,b.twist,z);s.cock=mix(a.cock,b.cock,z);s.smile=mix(a.smile,b.smile,z);s.talk=mix(a.talk,b.talk,z);s.breath=mix(a.breath,b.breath,z);s.look=mix(mix(a.look,V{0,.55f,-2.f},ease(0,.3f,v)),b.look,ease(.55f,1.f,v));
    const float r=ease(.02f,.74f,v);for(int i=0;i<2;++i){const float e=i?-1.f:1.f;s.hand[i]=between(a.hand[i],b.hand[i],r);s.hand[i].wrist=s.hand[i].wrist+V{e*.11f*k*same::sin(3.14159265f*r),0,.03f*k*same::sin(3.14159265f*r)};}
    return s;}
inline Stance upright(const Who& w,unsigned seed){const float k=w.tall/1.72f;Stance s=easyStand(w,{0,0,-.33f*k},0,{0,1.35f,-4},seed);const float H=w.tall,out=w.coat>0?.010f+w.thick:0.f;const Turn g({s.hips.x,0,s.hips.z},0);for(int i=0;i<2;++i){const float e=i?-1.f:1.f;s.hand[i]=rest(g(e*(.200f*k+out),s.hips.y-.065f*H,.040f),g.dir(-e*.05f,-1,.16f),g.dir(-e,-.05f,-.12f),.62f);s.hand[i].spread=0;s.hand[i].pole=g.dir(e*.10f,-.1f,-1);}return s;}
}
// Where somebody is at this hour: 0 at the table, 1 getting up, 2 on the way home, 3 inside, 4 on the way back, 5 sitting down. since: seconds in that state (4, 5: seconds left).
inline int whereabouts(const Home& h,double hour,double& since){
    const auto after=[&](double from){double d=std::fmod(hour-from,24.);if(d<0)d+=24;return d*Home::Hour;};const double t=after(h.leave),day=24*Home::Hour,b=day-after(h.back),v=h.out->speed;                    // b: seconds until they sit again
    const double go=(h.to[0]-h.from[0])/v+.75,come=(h.to[1]-h.from[1])/v+.75,night=day-std::fmod(std::fmod(h.leave-h.back+24,24.),24.)*Home::Hour;
    if(t>=night){since=t;return 0;}since=t;if(t<Home::Up)return 1;if(t<Home::Up+go){since=t-Home::Up;return 2;}since=b;if(b<Home::Up)return 5;if(b<Home::Up+come){since=b-Home::Up;return 4;}return 3;}
}
