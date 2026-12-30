#pragma once
// GROUPS AND TRADES. People who have to do with each other, and hands that hold something.
// A group has one origin and one number (the seed); every member is a form of its own at that same origin, turned the same way:
//   circle:N:I   member I of N who stand and talk (N 2 to 5, .95 to 1.3 m from neighbour to neighbour)
//   counter:0    keeper behind a counter whose middle is the origin (.90 m high, .48 m deep; other sizes: counterPerson() in people-form.hpp); counter:1 the customer in front (towards -z of the form); counter:2 the next one waiting
//   pair:0/1     a grown-up and a child hand in hand
//   elder        both hands on a stick;  hamper: a basket of loaves in both arms;  bun: a child eating
// All of it is a smooth function of game time; whoever speaks changes by a rule that every member knows, so all heads turn to the same person.
#include "street.hpp"
namespace civ::life {
struct Round {
    uint32_t g;int n;
    V spot(int i)const{const float R=n<=2?.56f:n==3?.68f:n==4?.80f:.94f,a=6.2831853f*(i+.20f*(rnd(int(g),i,41)-.5f))/n,r=R*(.95f+.12f*rnd(int(g),i,42));return {same::sin(a)*r,0,same::cos(a)*r};}
    uint32_t seed(int i)const{return g*17+uint32_t(i)*5+3;}
    float age(int i)const{const float d=rnd(int(faceOf(g)),i,43);return i==n-1&&n>2&&rnd(int(faceOf(g)),0,44)<.40f?7+6*d:d<.24f?63+17*d/.24f:19+38*(d-.24f)/.76f;}
    int speaker(long turn)const{const int a=int(rnd(int(turn),int(g),45)*n);return std::min(a,n-1);}
    // 0..1: how much member i has the word. Hands over within a second, no jumps.
    float says(int i,double time)const{const double t=time/6.7+rnd(int(g),0,46)*50;const long m=long(std::floor(t));const float f=ease(0,.16f,float(t-std::floor(t)));return (speaker(m-1)==i?1-f:0.f)+(speaker(m)==i?f:0.f);}
    // Neighbours who met on their way: some come straight from work and are dressed for it.
    int work(int i)const{const float a=age(i),d=rnd(int(g),i,58);return a<16||a>66?Leisure:d<.13f?Porter:d<.29f?Workshop:d<.40f?Kitchen:d<.50f?Gardener:Leisure;}
    Who who(int i,const Place& at)const{return someone(seed(i),at,age(i),work(i));}
};
inline HandPose between(const HandPose& a,const HandPose& b,float t){HandPose h=t<.5f?a:b;h.wrist=mix(a.wrist,b.wrist,t);h.f=unit(mix(a.f,b.f,t));h.n=unit(mix(a.n,b.n,t));h.curl=mix(a.curl,b.curl,t);h.spread=mix(a.spread,b.spread,t);h.pole=unit(mix(unit(a.pole),unit(b.pole),t));if(t>0&&t<1){h.loose=mix(a.keep(),b.keep(),t);h.grip.on=false;}return h;}
// Weight on one leg, that knee nearly straight, the other foot set aside and a little ahead; hips and shoulders tilt against each other.
inline Stance easyStand(const Who& w,V at,float yaw,V look,uint32_t seed){
    Stance s=standing(w,at,yaw,Wait+9,look,seed);const float H=w.tall,k=H/1.72f;const Turn g(at,yaw);const int on=int(seed&1);const float e=on?-1.f:1.f;Dice d(seed*53+9);
    s.hips=g(e*.056f*k,Person::hips(w),0);s.roll=e*-.16f;s.lean=(w.age>66?.17f:.015f)+d.of(0,.04f);s.foot[on]=g(e*.080f*k,0,.030f*k);const float out=d.of(.090f,.140f),ahead=d.of(.06f,.12f);s.foot[1-on]=g(-e*out*k,0,ahead*k);s.twist=e*.09f;s.toe[on]=e*.10f;s.toe[1-on]=-e*d.of(.30f,.60f);settle(w,s);return s;}
// A cup in the right hand, held before the chest.
struct Cup {V c,axis;};
inline Cup cup(Stance& s,const Who& w,const Turn& g,float lift){const float H=w.tall,k=H/1.72f,out=w.coat>0?.025f+w.thick:0.f;const V c=g(.105f*k,s.hips.y-g.o.y+(.185f+.150f*lift)*H,(.235f-.035f*lift)*k+out),ax=unit(V{0,1,0}-g.f*(.42f*lift));s.hand[0]=hold(c,g.dir(-.70f,.02f,.80f),g.dir(-.80f,0,-.60f),.034f,k,ax);s.hand[0].pole=g.dir(.75f,-1,-.25f);return {c,ax};}
inline void drawCup(Passer& q,const Cup& c){q.f.thing(Straw,c.c-c.axis*.050f,c.c+c.axis*.064f,.0285f,.0338f,true);q.f.hue[Straw]=mix(V{.34f,.20f,.12f},V{.46f,.43f,.37f},rnd(int(q.p.w.seed),61));q.f.close();}
// A basket hanging from the bent left forearm, the hand closed before the belt.
inline void armBasket(Stance& s,const Who& w,const Turn& g){const float H=w.tall,k=H/1.72f,out=w.coat>0?.030f+w.thick:0.f;s.hand[1]=rest(g(-.140f*k-out,s.hips.y-g.o.y+.150f*H,.262f*k+out),g.dir(.42f,.10f,1),g.dir(1,-.05f,-.42f),1.05f);s.hand[1].pole=g.dir(-.75f,-1,-.35f);s.roll+=.03f;}
inline void drawBasket(Passer& q,const Turn& g,bool full){
    const Person& p=q.p;const float k=p.k;const V m=mix(p.el[1],p.wr[1],.50f)+V{0,p.w.coat>0?.040f:.030f,0},out=unit(g.dir(-1,0,.25f)),in=unit(cross(out,V{0,1,0})),rim=m+out*(.110f*k)-V{0,.225f*k,0};const float R=.125f*k;
    for(float e:{1.f,-1.f}){const V a=rim+in*(e*R*.98f),b=mix(a,m,.55f)+in*(e*R*.42f);q.f.thing(Wood,a,b,.0065f,.0065f);q.f.thing(Wood,b,m+in*(e*.012f),.0065f,.0070f);}
    q.f.thing(Straw,rim-V{0,.150f*k,0},rim,R*.74f,R,true);q.f.thing(Wood,rim-V{0,.007f,0},rim+V{0,.007f,0},R*1.05f,R*1.05f,true);
    if(full)for(int i=0;i<4;++i){const float a=i*1.57f+p.w.seed%5;const V c=rim+out*(same::cos(a)*R*.45f)+in*(same::sin(a)*R*.45f)+V{0,.012f,0};q.f.thing(Scarf,c-in*.030f,c+in*.030f,.034f*k,.030f*k);}
    q.f.hue[Straw]={.36f,.25f,.115f};q.f.hue[Wood]={.24f,.14f,.065f};if(full&&!p.w.scarf)q.f.hue[Scarf]={.42f,.23f,.085f};q.f.close();}
// A bundle in the left hand, arm hanging.
inline V sack(Stance& s,const Who& w){V grip;carrying(s,w,1,(w.coat>0?.120f:.090f),.011f,&grip);return grip;}
inline void drawSack(Passer& q,V grip,const Turn& g){const float k=q.p.k;const V d=unit(V{0,-1,0}+g.r*-.05f);q.f.thing(Scarf,grip-g.f*.045f,grip+g.f*.045f,.0110f,.0110f);for(float e:{1.f,-1.f})q.f.thing(Scarf,grip+g.f*(e*.045f),grip+d*(.085f*k)+g.f*(e*.018f),.0110f,.0230f);q.f.thing(Scarf,grip+d*(.080f*k),grip+d*(.150f*k),.030f*k,.078f*k);q.f.thing(Scarf,grip+d*(.150f*k),grip+d*(.255f*k),.078f*k,.088f*k);if(!q.p.w.scarf)q.f.hue[Scarf]=mix(V{.23f,.19f,.125f},V{.115f,.12f,.075f},rnd(int(q.p.w.seed),66));q.f.close();}
// The hand on the hip, elbow out.
inline HandPose onHip(const Stance& s,const Who& w,const Turn& g,int i){const float H=w.tall,k=H/1.72f,e=i?-1.f:1.f,bw=mix(.85f,1.13f,w.build),x=.112f*bw*H+(w.coat>0?.040f+w.thick:.028f);HandPose h=rest(g(e*(x+.022f*k),s.hips.y-g.o.y+.050f*H,-.020f*k),g.dir(-e*.06f,-.30f,1),g.dir(-e,0,-.06f),.46f);h.spread=.012f;h.pole=g.dir(e,.05f,-.55f);return h;}
enum Holds {Clasped,Mug,Basket,Bundle,Hip,Bare};
inline Passer circle(uint32_t group,int n,int i,const Place& at,double time){
    const Round r{group,n};const Who w=r.who(i,at);const V o=r.spot(i);const float yaw=same::atan2(o.x,o.z)+.35f*(rnd(int(group),i,47)-.5f),H=w.tall,k=H/1.72f;const Turn g(o,yaw);const float mine=r.says(i,time);
    V look{0,0,0};float all=0;for(int j=0;j<n;++j)if(j!=i){const Who q=r.who(j,at);const float to=.5f+.5f*float(same::sin(time*.8+j*6.2831853/n+group%7)),a=r.says(j,time)*(1-mine)+mine*to*to*to*to*to*to+.004f;look=look+(r.spot(j)+V{0,.93f*q.tall,0})*a;all+=a;}look=look*(1/all);
    Stance s=easyStand(w,o,yaw,look,w.seed);s.smile=.15f+.6f*rnd(int(group),i,48);const bool child=w.age<14;const int hold_=child?Bare:int(rnd(int(group),i,49)*4.99f);Cup c{};V grip{};
    if(hold_==Clasped)clasp(s,w,g,rnd(int(group),i,59)<.62f);
    if(hold_==Mug){const double t=time/11.+rnd(int(group),i,50);const float u=float(t-std::floor(t)),lift=ease(.30f,.40f,u)*(1-ease(.52f,.63f,u))*(1-mine);c=cup(s,w,g,lift);if(rnd(int(group),i,51)<.4f)s.hand[1]=onHip(s,w,g,1);}
    if(hold_==Basket)armBasket(s,w,g);
    if(hold_==Bundle)grip=sack(s,w);
    if(hold_==Hip)s.hand[1]=onHip(s,w,g,1);
    if(child)s.hand[1]=rest(g(-.05f*k,s.hips.y+.10f*H,.185f*k+(w.coat>0?.03f+w.thick:0.f)),g.dir(.9f,.1f,-.1f),g.dir(0,0,-1),.6f),s.hand[1].pole=g.dir(-1,-.8f,0);
    if(hold_!=Mug){Stance t=s;t.hand[0]=rest(g((.27f+(w.coat>0?.03f:0.f))*k,s.hips.y+.085f*H,.215f*k),g.dir(.30f,.12f,1),g.dir(-.50f,.85f,.1f),.62f);t.hand[0].spread=.03f;t.hand[0].pole=g.dir(.5f,-1,-.6f);
        s.hand[0]=between(s.hand[0],t.hand[0],mine);s.hand[0].wrist=s.hand[0].wrist+g.dir(.07f,0,.06f)*(4*mine*(1-mine));}      // the hands part on their way, they do not pass through each other
    s.cock=(1-mine)*.12f*float(same::sin(time*.23+w.seed%9))+mine*.05f*float(same::sin(time*.8+w.seed%5));s.talk=.7f*mine;s.lean+=.03f*mine;s=living(s,w,time,1);c.c=c.c+s.moved;grip=grip+s.moved;Passer q(w,s);if(hold_==Mug)drawCup(q,c);if(hold_==Basket)drawBasket(q,g,rnd(int(group),i,52)<.6f);if(hold_==Bundle)drawSack(q,grip,g);return q;}
// Behind a market stall, its table about .4 m ahead: hands stay above 1 m or on the own body, whatever lies there. Five ways, by the person's own number: sorting goods, holding one out,
// talking across, putting things straight now and then, one hand on the hip.
inline Passer keeper(uint32_t seed,const Place& at,double time){
    const Who w=grownup(seed,at,Kitchen);const float H=w.tall,k=H/1.72f,out=w.coat>0?.03f:0.f;const Turn g({0,0,0},0);const int way=int(rnd(int(seed),0,91)*4.99f);const float side=rnd(int(seed),1,91)-.5f,t=float(std::fmod(time*.55+rnd(int(seed),2,91)*40.,6.283185307179586));
    Stance s=easyStand(w,g(0,0,0),0,g(side*2.4f,1.50f,2.6f),seed);const auto over=[&](float x,float y,float a,float e){HandPose h=rest(g(x*k,y*H,a*k+out),g.dir(-e*.30f,-.42f,1),g.dir(-e*.35f,-1,-.2f),.70f);h.pole=g.dir(e*.7f,-1,-.2f);return h;};
    // A hand at work: it lies on something, is lifted over to the next thing, lies there. Both hands take turns.
    const float beat=1.35f+.5f*rnd(int(seed),4,91),start=rnd(int(seed),5,91);
    const auto pick=[&](int i,float slow){const double at_=time/(double(beat)*slow)+start*40.+.5*i,whole=std::floor(at_);const int n=int(std::fmod(whole,1e9)),q=int(seed)+i*7919;const float f=ease(1-.62f/slow,1,float(at_-whole)),e=i?-1.f:1.f;
        const float x0=rnd(n,q,92),x1=rnd(n+1,q,92),z0=rnd(n,q,93),z1=rnd(n+1,q,93);return over(e*(.075f+.145f*mix(x0,x1,f)),.608f+.13f*f*(1-f),.235f+.115f*mix(z0,z1,f),e);};
    if(way==0){s.look=g(side*.30f,.98f,.75f);s.lean+=.13f;for(int i=0;i<2;++i)s.hand[i]=pick(i,1);}
    if(way==2){s=standing(w,g(0,0,0),0,Tell,g(side*1.6f,1.5f,1.8f),seed);s.hand[1]=pick(1,1.6f);}
    if(way==3){s.look=g(side*1.2f,1.25f,1.6f);for(int i=0;i<2;++i)s.hand[i]=pick(i,2.2f);}
    if(way==4){s.hand[1]=onHip(s,w,g,1);s.hand[0]=pick(0,1.2f);}
    V c{0,0,0};const V ax=unit(g.dir(1,.15f,.25f));if(way==1){c=g((.10f+.045f*same::sin(t*2))*k,(.665f+.020f*same::sin(t*3+.7f))*H,(.33f+.03f*same::cos(t*2))*k+out);s.look=g(side*.9f,1.45f,1.7f);s.hand[0]=hold(c,unit(g.dir(-.35f,.12f,1)),g.dir(-.25f,1,.1f),.036f,k,ax);s.hand[0].pole=g.dir(.7f,-1,-.3f);s.hand[1]=pick(1,1.3f);}
    s=living(s,w,time,1);c=c+s.moved;Passer q(w,s);if(way==1){q.f.thing(Straw,c-ax*.045f,c+ax*.045f,.034f,.030f);q.f.hue[Straw]=mix(V{.46f,.25f,.09f},V{.42f,.12f,.05f},rnd(int(seed),3,91));q.f.close();}return q;}
// Trade over a counter: top .90 m, .55 m deep, its middle at the origin. The keeper hands a loaf over, the customer takes it: together once in 16 s.
inline Passer counter(uint32_t group,int i,const Place& at,double time,float top=.90f,float deep=.48f){
    const Round r{group,3};const Who w=someone(r.seed(i),at,i==0?30+30*rnd(int(faceOf(group)),0,53):r.age(i)<18?20+40*rnd(int(faceOf(group)),i,83):r.age(i),i==0?Kitchen:Leisure);const float H=w.tall,k=H/1.72f,side=.16f*(rnd(int(group),0,54)-.5f);
    const V o=i==0?V{side,0,.5f*deep+.21f}:i==1?V{-side,0,-.5f*deep-.30f}:V{.68f,0,-.92f};const float yaw=i==0?0.f:i==1?3.14159265f:3.14159265f+.35f;const Turn g(o,yaw);
    const double t=time/16+rnd(int(group),0,55);const float u=float(t-std::floor(t)),give=ease(.18f,.30f,u)*(1-ease(.44f,.56f,u)),take=ease(.24f,.34f,u)*(1-ease(.42f,.54f,u));const V goods{0,top+.17f,0};
    const V other=i==0?V{-side,1.50f,-.5f}:i==1?V{side,1.52f,.45f}:V{0,1.45f,.1f};Stance s=easyStand(w,o,yaw,mix(other,goods,i==2?.4f:.75f*std::max(give,take)),w.seed);s.smile=.45f;
    if(i==0){s.lean=.10f+.10f*give;s.tilt=.05f;flat(s,1,V{o.x-.27f*k,top,.12f},g.dir(.15f,0,1),k,g.dir(-.9f,-.5f,-.5f));const V rest_=V{o.x+.15f*k,top+.075f,.06f},at_=mix(rest_,goods+V{.02f,-.02f,.06f},give);s.hand[0]=rest(at_,g.dir(-.25f,.05f,1),g.dir(-.35f,1,0),.55f);s.hand[0].pole=g.dir(.8f,-.9f,-.4f);settle(w,s);s=living(s,w,time);
        Passer q(w,s);const Frame& h=q.p.hand[0];const V m=h.out({0,.080f*k,.052f*k});if(true)for(int j=0;j<2;++j)q.f.thing(Straw,m-h.x*(.055f-.030f*j),m+h.x*(.055f-.030f*j),.036f+.004f*j,.036f+.004f*j);q.f.hue[Straw]={.40f,.21f,.075f};q.f.close();return q;}
    if(i==1){armBasket(s,w,g);const V low=g((.225f+(w.coat>0?.03f:0.f))*k,s.hips.y-.05f*H,.06f),high{-.105f,top+.155f,-.115f};HandPose a=rest(low,g.dir(-.05f,-1,.25f),g.dir(-1,0,-.2f),.42f),b=rest(high,g.dir(-.45f,.12f,1),g.dir(-.5f,.85f,.1f),.40f);a.pole=g.dir(.3f,-.2f,-1);b.pole=g.dir(.7f,-1,-.4f);s.hand[0]=between(a,b,take);s.hand[0].wrist=s.hand[0].wrist+V{0,.17f,-.10f}*(4*take*(1-take));s.lean+=.08f*take;s.cock=.07f*float(same::sin(time*.27+group%9));settle(w,s);s=living(s,w,time);Passer q(w,s);drawBasket(q,g,true);return q;}
    const V grip=sack(s,w);s.hand[0]=onHip(s,w,g,0);s=living(s,w,time);Passer q(w,s);drawSack(q,grip,g);return q;}
// A grown-up and a child, hand in hand; they look at the same thing ahead, now and then at each other.
inline Passer pair(uint32_t group,int i,const Place& at,double time){
    const Round r{group,2};const float turn=.5f+.5f*float(same::sin(time*.31+group%9));const Who a=someone(r.seed(0),at,24+30*rnd(int(faceOf(group)),0,56)),b=someone(r.seed(1),at,4.5f+4*rnd(int(faceOf(group)),0,57));const V pa{-.35f,0,0},pb{.32f,0,-.04f};const float kb=b.tall/1.72f;
    const V meet{.035f,.535f*a.tall-.070f,-.05f},far{.4f,.9f,-3.f};const Who& w=i?b:a;const float k=w.tall/1.72f;const V o=i?pb:pa;const Turn g(o,0);const V face=i?pa+V{0,.93f*a.tall,0}:pb+V{0,.93f*b.tall,0};
    Stance s=easyStand(w,o,i?.10f:-.06f,mix(far,face,ease(.55f,.85f,i?turn:1-turn)),w.seed);s.hips.x=o.x+(s.hips.x-o.x)*.62f;s.roll*=.8f;settle(w,s);s.smile=.5f;s.cock=(i?-.05f:.05f)*ease(.55f,.85f,i?turn:1-turn);
    if(i==0){s.hand[0]=rest(meet+V{-.012f,.070f,0},V{.12f,-1,-.12f},V{1,0,0},.75f);s.hand[0].pole={.35f,-.1f,1};}
    else{s.hand[1]=rest(meet+V{.022f*kb,-.045f*kb,0},V{-.20f,1,-.10f},V{-1,-.1f,0},.80f);s.hand[1].pole={.5f,-1,.4f};}
    s=living(s,w,time);(void)k;return Passer(w,s);}
// Somebody who waits alone. New look: more than half have something with them, a basket on the arm, a bundle or a cup; the others keep their empty hands.
inline Passer lone(uint32_t seed,const Place& at,double time){
    const Who w=grownup(seed,at);Stance s=acting(w,Waits,0,0,time);const float has=newLook()?rnd(int(seed),137):1.f;if(has>=.58f)return Passer(w,s);
    const float H=w.tall,k=H/1.72f,out=w.coat>0?.010f+w.thick:0.f;const Turn g({0,0,0},0);Cup c{};V grip{};
    s.hand[0]=rest(g(.200f*k+out,s.hips.y-.065f*H,.040f),g.dir(-.05f,-1,.16f),g.dir(-1,-.05f,-.12f),.92f);s.hand[0].spread=0;s.hand[0].pole=g.dir(.10f,-.1f,-1);
    if(has<.24f)armBasket(s,w,g);else if(has<.44f)grip=sack(s,w);
    else{const double t=time/12.+rnd(int(seed),138);const float u=float(t-std::floor(t));s.hand[1]=onHip(s,w,g,1);if(rnd(int(seed),139)<.6f){s.hand[1]=rest(g(-.200f*k-out,s.hips.y-.065f*H,.040f),g.dir(.05f,-1,.16f),g.dir(1,-.05f,-.12f),.92f);s.hand[1].spread=0;s.hand[1].pole=g.dir(-.10f,-.1f,-1);}c=cup(s,w,g,ease(.30f,.40f,u)*(1-ease(.52f,.63f,u)));}
    s=clearArms(w,s);Passer q(w,s);if(has<.24f)drawBasket(q,g,rnd(int(seed),140)<.6f);else if(has<.44f)drawSack(q,grip,g);else drawCup(q,c);return q;}
// Old, resting on a stick with both hands.
inline Passer elder(uint32_t seed,const Place& at,double time){
    const Who w=someone(seed,at,69+13*rnd(int(faceOf(seed)),62));const float H=w.tall,k=H/1.72f,out=w.coat>0?w.thick+.03f:0.f;const Turn g({0,0,0},0);Stance s=easyStand(w,{0,0,0},0,{1.2f*float(same::sin(time*.17+seed%7)),1.35f,-3},seed);s.lean=.20f;s.tilt=.06f;s.roll*=.4f;s.foot[0]=g(.10f*k,0,0);s.foot[1]=g(-.10f*k,0,.05f);s.toe[0]=.25f;s.toe[1]=-.25f;
    const V top=g(0,.545f*H,.29f*k+out),tip=g(.02f,0,.36f*k+out),ax=unit(top-tip);
    s.hand[0]=hold(top-ax*.020f,across(g.dir(-.75f,-.10f,.8f),ax),across(g.dir(-.9f,0,-.5f),ax),.0125f,k,ax);s.hand[0].pole=g.dir(.8f,-1,-.3f);HandPose h=rest(s.hand[0].wrist+V{0,.052f*k,0}+g.r*(-.085f*k)+g.f*.020f,g.dir(.85f,-.08f,.40f),g.dir(.05f,-1,-.1f),.55f);h.pole=g.dir(-.8f,-1,-.3f);s.hand[1]=h;settle(w,s);
    Stance l=living(s,w,time,.6f,1);for(int i=0;i<2;++i)l.hand[i]=s.hand[i];l.foot[0]=s.foot[0];l.foot[1]=s.foot[1];Passer q(w,l);q.f.thing(Wood,tip,top+ax*.012f,.0095f,.0125f);q.f.thing(Wood,top+ax*.012f-g.f*.012f,top+ax*.014f+g.f*.012f,.0165f,.0165f);q.f.close();return q;}
// The basket of loaves itself, c its middle.
inline void drawHamper(Passer& q,V c,const Turn& g,uint32_t seed){const Who& w=q.p.w;const float k=w.tall/1.72f,R=.205f*k;q.f.thing(Straw,c-V{0,.115f*k,0},c+V{0,.075f*k,0},R*.82f,R,true);q.f.thing(Wood,c+V{0,.066f*k,0},c+V{0,.084f*k,0},R*1.045f,R*1.045f,true);
    for(int i=0;i<6;++i){const float a=i*1.0472f+seed%7,z=.5f*R*(i%2?1.f:.72f);const V m=c+g.dir(same::cos(a)*z,.085f*k+.012f*(i%3),same::sin(a)*z),d=g.dir(-same::sin(a+.4f),0,same::cos(a+.4f));if(newLook()){Frame at;at.o=m;at.x=d;at.y=V{0,1,0};at.z=cross(at.x,at.y);q.f.oval(Crust,at,{},V{.094f+.008f*(i%3),.040f,.046f}*k);{Prim& e_=q.f.q[q.f.n-1];e_.a=e_.b=m;e_.ra=e_.rb=.105f*k;}q.f.from[8]=q.f.n;q.f.loaves=true;}else q.f.thing(Scarf,m-d*.050f,m+d*.050f,.040f*k,.036f*k);}
    q.f.hue[Straw]={.35f,.245f,.115f};if(newLook())q.f.hue[Crust]=mix(V{.31f,.155f,.058f},V{.21f,.095f,.036f},rnd(int(seed),83));else if(!w.scarf)q.f.hue[Scarf]={.41f,.215f,.075f};q.f.close();}
// A wide basket of loaves in both arms, the back leaning away from it.
inline Passer hamper(uint32_t seed,const Place& at,double time){
    const Who w=someone(seed,at,20+38*rnd(int(faceOf(seed)),63),Porter);const float H=w.tall,k=H/1.72f;const Turn g({0,0,0},0);Stance s=easyStand(w,{0,0,0},0,{.8f*float(same::sin(time*.23+seed%5)),1.35f,-2.5f},seed);s.lean=-.09f;s.roll*=.85f;settle(w,s);
    const float R=.205f*k;V c=g(0,s.hips.y+.085f*H,(w.coat>0?.140f+w.thick:.125f)*k+R);for(int i=0;i<2;++i){const float e=i?-1.f:1.f;s.hand[i]=rest(c+g.dir(e*(R*.93f+.017f),-.075f*k,-.055f*k),g.dir(-e*.12f,-.18f,1),g.dir(-e,.25f,0),.55f);s.hand[i].pole=g.dir(e*.75f,-1,-.5f);}
    Stance l=living(s,w,time,1);for(int i=0;i<2;++i){l.hand[i]=s.hand[i];l.hand[i].wrist=l.hand[i].wrist+l.moved;}c=c+l.moved;Passer q(w,l);drawHamper(q,c,g,seed);return q;}
// A child with a bun in both hands, bites now and then.
inline Passer bun(uint32_t seed,const Place& at,double time){
    const Who w=someone(seed,at,5+6*rnd(int(faceOf(seed)),64));const float H=w.tall,k=H/1.72f;const Turn g({0,0,0},0);const double t=time/7.5+rnd(int(seed),65);const float u=float(t-std::floor(t)),bite=ease(.25f,.36f,u)*(1-ease(.48f,.60f,u));Stance s=easyStand(w,{0,0,0},0,mix(V{.5f,1.25f,-1.4f},V{0,.6f*H,-.4f},.45f*bite),seed);
    V c=g(0,s.hips.y+(.170f+.085f*bite)*H,(.215f+.01f*bite)*k+(w.coat>0?.03f+w.thick:0.f));for(int i=0;i<2;++i){const float e=i?-1.f:1.f;s.hand[i]=rest(c+g.dir(e*(.052f+.016f*k),-.060f*k,-.030f*k),g.dir(-e*.15f,.75f,.65f),g.dir(-e,.1f,.1f),.60f);s.hand[i].pole=g.dir(e*.8f,-1,-.2f);}
    Stance l=living(s,w,time,1);for(int i=0;i<2;++i){l.hand[i]=s.hand[i];l.hand[i].wrist=l.hand[i].wrist+l.moved;}c=c+l.moved;Passer q(w,l);q.f.thing(Straw,c-g.r*.008f,c+g.r*.008f,.040f,.040f);q.f.hue[Straw]={.43f,.23f,.08f};q.f.close();return q;}
}
