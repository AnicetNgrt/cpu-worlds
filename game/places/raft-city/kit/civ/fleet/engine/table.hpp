#pragma once
// PEOPLE AT TABLES, each with what they eat from. diner:HS, H = 0..8 how, S = l or r: the side on which their neighbour sits or whom they talk to.
//   0 drinks, bowl beside   1 eats with a spoon   2 turned to the neighbour, telling   3 leans on both forearms, looks across   4 chin in the hand, listens to the neighbour
//   5 leans back, cup on the table, other hand in the lap   6 breaks bread   7 stands at the table, one hand on it, bent to those who sit   8 stands with a full bowl in both hands
// Seat .46, table top .75, its edge .32 ahead (0 to 6). For 7 the edge is .30 ahead. Origin on the ground under the hips, faces along -z like all of street.hpp.
// Children from seven on sit here too: at a table the body below is hidden, and the head has been made anew since trial-4.
#include "street.hpp"
namespace civ::life {
inline Who tabler(uint32_t seed,const Place& at,bool stands){const Who w=someone(seed,at,-1,Leisure);const float least=stands?15.f:7.f;return w.age<least?someone(seed,at,stands?20+40*rnd(int(seed),83):least+4*rnd(int(seed),84),Leisure):w;}
// A bowl with a rim that stands above what is in it, and a cup with something to drink: `up` its axis, o the middle of its foot.
inline void bowl(Figure& f,V o,float r,bool filled){const V up{0,1,0};f.thing(Straw,o,o+up*.054f,r*.58f,r,true);for(int i=0;i<16;++i){const float a=i*.3926991f,b=a+.3926991f;f.thing(Straw,o+V{same::cos(a)*r,.059f,same::sin(a)*r},o+V{same::cos(b)*r,.059f,same::sin(b)*r},.0042f,.0042f);}if(filled)f.thing(Wood,o+up*.050f,o+up*.0562f,r-.003f,r-.003f,true);}
inline void mugOf(Figure& f,V c,V ax){f.thing(Straw,c-ax*.045f,c+ax*.045f,.029f,.034f,true);f.thing(Broth,c+ax*.040f,c+ax*.0462f,.0290f,.0290f,true);}
// What lies at somebody's place, for whoever gets up from there (home.hpp).
struct Meal {Who w;Stance s;V dish,cup,ax,bread,crumb;bool mug=false,piece=false,filled=true,holds=true;V ware,food;};
inline Passer atTable(uint32_t seed,const Place& at,double time,int how,bool right,Meal* tell=nullptr){
    constexpr float seat=.46f,top=.75f,edge=.32f;const Who w=tabler(seed,at,how>6);const float H=w.tall,k=H/1.72f,e=right?1.f:-1.f;const Turn g({0,0,0},0);const int by=right?0:1,off=1-by;const bool small=k<.88f;
    const float far=small?.43f:.50f;const V dish=g(how==0||how==5?-e*.17f:0.f,top,far);const V mate=g(e*.80f,seat+.72f,.06f),across=g((rnd(int(seed),140)-.5f)*.9f,seat+.70f,1.42f);
    const double beat=time/(4.6+1.7*rnd(int(seed),141))+rnd(int(seed),142)*17.;const float u=float(beat-std::floor(beat));const int round_=int(std::fmod(std::floor(beat),1e6));      // one bite; now and then a rest
    if(how>6){Stance s=standing(w,{0,0,0},0,how==7?Listen:Wait+9,how==7?g(e*.35f,seat+.74f,.95f):g(0,top+.10f,.85f),seed);
        if(how==7){s.lean=.34f;s.tilt=.14f;s.hips=s.hips+g.f*-.08f;s.smile=.55f;settle(w,s);flat(s,by,g(e*.20f*k,top,.37f),g.dir(-e*.20f,0,1),k,g.dir(e*.7f,.1f,-.8f));
            const V hip=g(-e*.17f*k,s.hips.y+.030f*H,.045f*k);s.hand[off]=rest(hip,g.dir(e*.55f,-.45f,.70f),g.dir(e*.75f,-.1f,-.55f),.75f);s.hand[off].pole=g.dir(-e,.05f,-.55f);const Stance l=living(s,w,time,0,.8f);if(tell){tell->w=w;tell->s=l;tell->holds=false;}return Passer(w,l);}
        s=living(s,w,time);const V c=g(0,s.hips.y+.125f*H,.300f*k)+V{s.moved.x,0,s.moved.z};for(int i=0;i<2;++i){const float q=i?-1.f:1.f;s.hand[i]=rest(c+g.r*(q*.088f)-V{0,.034f,0}-g.f*.055f,g.dir(-q*.35f,.10f,1),g.dir(-q*.75f,.60f,0),.55f);s.hand[i].pole=g.dir(q*.6f,-1,-.4f);}
        Passer q(w,s);bowl(q.f,c-V{0,.030f,0},.088f,true);
        q.f.hue[Straw]=mix(V{.47f,.44f,.38f},w.under,.3f);q.f.hue[Wood]=V{.26f,.125f,.040f};q.f.close();if(tell){tell->w=w;tell->s=s;tell->dish=c-V{0,.030f,0};tell->ware=q.f.hue[Straw];tell->food=q.f.hue[Wood];}return q;}
    V cup;Stance s=sitting(w,{0,0,0},0,seat,top,edge,Listen,across,seed);s.lean=.16f+.08f*rnd(int(seed),143);const auto lap=[&](int i){const float q=i?-1.f:1.f;s.hand[i]=rest(g(q*.095f*k,seat+.105f*H,.18f*k),g.dir(-q*.70f,-.12f,.8f),{0,-1,0},.5f);s.hand[i].pole=g.dir(q,-.5f,-.6f);};
    const auto lie=[&](int i,float x,float a,V f){flat(s,i,g(x,top,a),f,k,g.dir(i?-.9f:.9f,-.35f,-.35f));};const float reach=small?.40f:.44f;
    bool spoon=false,loaf=false,drinks=false,mug=how!=6;V tip,grip,bread,c=g(e*.20f,top+.047f,far-.02f);
    if(how==0){drinks=true;const float t=turnOf(float(std::fmod((time+seed%97)/14.,1.))),lift=ease(.30f,.42f,t)*(1-ease(.56f,.70f,t));s.look=mix(across,mate,ease(.0f,.12f,t)*(1-ease(.24f,.32f,t)));
        const Person b(w,s,-1);const V lip=b.hd.out(V{0,-.050f,-.128f}*b.hs);c=mix(g(e*.13f,top+.047f,far-.05f),lip+V{0,-.030f,0},lift)+V{0,.05f*same::sin(3.14159f*lift),0};const V ax=unit(V{0,1,0}+g.f*(-.22f*lift));
        s.hand[by]=hold(c,g.dir(-e*.6f,.05f,1),g.dir(-e,0,-.6f),.034f,k,ax);s.hand[by].pole=g.dir(e*.35f,-1,-.15f);lie(off,-e*.16f*k,reach-.03f,g.dir(e*.7f,0,1));}
    if(how==1){spoon=true;const bool pause=rnd(round_,int(seed),144)<.22f;const float lift=pause?0.f:ease(.34f,.52f,u)*(1-ease(.66f,.86f,u)),dip=pause?0.f:same::sin(3.14159f*sat(u/.30f));s.lean=.27f;s.look=mix(dish+V{0,.05f,0},across,pause?ease(.1f,.3f,u)*(1-ease(.75f,.95f,u)):0.f);
        const Person b(w,s,-1);const V lip=b.hd.out(V{0,-.058f,-.103f}*b.hs);tip=mix(dish+V{.018f*dip,.062f-.004f*dip,0},lip,lift)+V{0,.035f*same::sin(3.14159f*lift),0};const V ax=unit(g.r*(e*mix(.55f,.80f,lift))+V{0,mix(.62f,.10f,lift),0}-g.f*mix(.30f,-.55f,lift));grip=tip+ax*.125f;
        s.hand[by]=hold(grip,unit(cross(ax,g.r*e)*-.2f+g.f*.8f-g.r*(e*.45f)),g.dir(-e*.35f,-.75f,-.2f),.007f,k,ax);s.hand[by].pole=g.dir(e*.38f,-1,-.15f);lie(off,-e*.150f*k,far-.055f,g.dir(e*.45f,0,1));c=g(-e*.24f,top+.047f,far+.03f);}
    if(how==2){s.look=mate;s.twist=e*-.42f;s.lean=.13f;s.smile=.6f;s.talk=.8f;const int h=0;s.hand[h]=rest(g(.17f*k,top+.17f,reach-.10f),unit(g.dir(e*.25f,.40f,1)),unit(g.dir(-.7f,.6f,.1f)),.55f);s.hand[h].spread=.06f;s.hand[h].pole=g.dir(.8f,-1,-.3f);lie(1,-.17f*k,reach-.05f,g.dir(.65f,0,1));if(!right)c=g(.24f,top+.047f,far+.02f);}
    if(how==3){s.look=across;s.lean=.40f;s.tilt=.02f;s.smile=.45f;for(int i=0;i<2;++i){const float q=i?-1.f:1.f;s.hand[i]=rest(g(q*.030f*k,top+.030f*k+.024f*i,reach-.01f+.035f*i),g.dir(-q,-.06f,.22f),{0,-1,0},.35f);s.hand[i].pole=g.dir(q*.9f,-.25f,-.45f);}}
    if(how==4){s.look=mate+g.f*.25f;s.lean=.30f;s.tilt=.05f;s.roll=-e*.05f;s.twist=-e*.10f;s.smile=.35f;Person b(w,s,-1);const V jaw=b.hd.out(V{-e*.040f,-.108f,-.052f}*b.hs);      // the elbow on the table under the jaw, the fist against it
        s.hand[off]=rest(jaw-V{0,.062f*k,0}+g.r*(-e*.012f),unit(g.dir(e*.22f,1,-.05f)),unit(g.dir(e*.75f,.1f,-.65f)),1.15f);s.hand[off].pole=g.dir(-e*.25f,-1,.75f);lie(by,e*.12f*k,reach-.05f,g.dir(-e*.8f,0,.8f));}
    if(how==5){s.lean=-.13f;s.tilt=-.15f;s.look=mix(across,mate,.5f+.5f*same::sin(float(std::fmod(time*.13+seed%7,6.283185307))));s.smile=.5f;lap(off);c=g(e*.12f,top+.047f,edge+.085f);s.hand[by]=hold(c,g.dir(-e*.6f,0,1),g.dir(-e,0,-.6f),.034f,k,{0,1,0});s.hand[by].pole=g.dir(e*.9f,-.8f,-.3f);}
    if(how==6){loaf=true;s.lean=.22f;s.look=g(0,top+.10f,.40f);bread=g(0,top+.165f,.355f);const float pull=.010f*(1+same::sin(float(std::fmod(time*1.3+seed%9,6.283185307))));for(int i=0;i<2;++i){const float q=i?-1.f:1.f;s.hand[i]=hold(bread+g.r*(q*(.052f+pull)),g.dir(-q*.30f,-.25f,1),g.dir(-q*.75f,-.55f,-.1f),.026f,k,g.r);s.hand[i].pole=g.dir(q*.8f,-1,-.25f);}}
    s=living(s,w,time,0,how==1||how==6?.4f:1.f);Passer q(w,s);const V up{0,1,0};
    bowl(q.f,dish,.079f,!loaf||seed&2);
    if(mug){const V ax=drinks?unit(up+g.f*-.10f):up;mugOf(q.f,c,ax);}
    if(spoon){const V ax=unit(grip-tip);q.f.thing(Straw,tip-ax*.012f,tip+ax*.012f,.0130f,.0125f);q.f.thing(Straw,tip+ax*.012f,grip+ax*.050f,.0040f,.0050f);}
    if(loaf){for(int i=0;i<2;++i){const float m=i?-1.f:1.f;const float pull=.010f*(1+same::sin(float(std::fmod(time*1.3+seed%9,6.283185307))));q.f.thing(Crust,bread+g.r*(m*(.018f+pull)),bread+g.r*(m*(.066f+pull)),.036f,.026f);}}
    else if(seed&1){const float z=rnd(int(seed),146)*3.f;const V b=g(e*.34f,top+.030f,far-.08f),d=V{same::cos(z),0,same::sin(z)}*.026f;if(tell)tell->piece=true,tell->bread=b,tell->crumb=d;q.f.thing(Crust,b-d,b+d,.043f,.036f);}      // a piece of bread on the table
    static const V food[4]={{.30f,.145f,.050f},{.23f,.105f,.045f},{.33f,.20f,.085f},{.27f,.16f,.065f}};q.f.hue[Straw]=mix(V{.47f,.44f,.38f},w.under,.35f*rnd(int(seed),145));q.f.hue[Wood]=food[seed>>3&3];q.f.close();if(tell){Meal& m=*tell;m.w=w;m.s=s;m.dish=dish;m.cup=c;m.ax=drinks?unit(up+g.f*-.10f):up;m.mug=mug;m.filled=!loaf||seed&2;m.ware=q.f.hue[Straw];m.food=q.f.hue[Wood];}return q;}
}
