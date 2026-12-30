#pragma once
#include <cstdlib>
// PEOPLE. One system for every city, tram, ship and room. A person is a set of numbers (Who), stands or sits in a pose with weight
// and purpose (Stance), and is one smooth distance field, finer the closer the eye: nothing is swapped, features smaller than
// a pixel fade into their own mean. Invented people only; every face comes from its numbers and is nobody's likeness.
// Frame: metres, x to the person's right, y up, the face looks along -z. Index 0 is the right side, 1 the left. No dependencies.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include "same.hpp"
namespace civ::life {
struct V {float x=0,y=0,z=0;V operator+(V b)const{return {x+b.x,y+b.y,z+b.z};}V operator-(V b)const{return {x-b.x,y-b.y,z-b.z};}V operator*(float k)const{return {x*k,y*k,z*k};}V operator*(V b)const{return {x*b.x,y*b.y,z*b.z};}};
inline float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline V cross(V a,V b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline float len(V a){return std::sqrt(dot(a,a));}
inline V unit(V a){return a*(1/std::max(1e-9f,len(a)));}
inline float mix(float a,float b,float t){return a+(b-a)*t;}
inline V mix(V a,V b,float t){return a+(b-a)*t;}
inline float sat(float x){return x<0?0:x>1?1:x;}
inline float ease(float a,float b,float x){x=sat((x-a)/(b-a));return x*x*(3-2*x);}
inline float keep(float size,float px){return ease(.35f,1.2f,size/std::max(1e-6f,px)*.5f);}                     // 1: drawn, 0: only its mean
inline float grown(float px){return ease(.0079f,.0060f,px);}      // locks of hair as bodies: flat where the simple form takes over (7.9 mm a picture point: 7.75 m at 1080 rows), full height from 6 mm on; until then they are a direction of the surface only
inline float smin(float a,float b,float k){const float h=std::max(k-std::abs(a-b),0.f)/k;return std::min(a,b)-h*h*k*.25f;}
inline float smax(float a,float b,float k){return -smin(-a,-b,k);}
inline float rnd(int a,int b,int c=0){uint32_t h=uint32_t(a)*0x9e3779b1u^uint32_t(b)*0x85ebca6bu^uint32_t(c)*0xc2b2ae35u;h^=h>>15;h*=0x2c1b3c6du;h^=h>>12;h*=0x297a2d39u;h^=h>>15;return float(h>>8)/16777216.f;}
inline float noise(V p){const float fx=std::floor(p.x),fy=std::floor(p.y),fz=std::floor(p.z);const int i=int(fx),j=int(fy),k=int(fz);float u=p.x-fx,v=p.y-fy,w=p.z-fz;u=u*u*(3-2*u);v=v*v*(3-2*v);w=w*w*(3-2*w);auto g=[&](int c){return mix(mix(rnd(i,j,c),rnd(i+1,j,c),u),mix(rnd(i,j+1,c),rnd(i+1,j+1,c),u),v);};return mix(g(k),g(k+1),w);}
struct Dice {uint32_t s;explicit Dice(uint32_t k):s(k*2654435761u+77){for(int i=0;i<4;++i)of(0,1);}float of(float a,float b){s^=s<<13;s^=s>>17;s^=s<<5;return a+(b-a)*float(s>>8)/16777216.f;}bool odds(float p){return of(0,1)<p;}float bell(float m,float w){const float a=of(-1,1),b=of(-1,1),c=of(-1,1);return m+w*(a+b+c)*.6f;}};
struct Frame {V o,x{1,0,0},y{0,1,0},z{0,0,1};V in(V p)const{const V q=p-o;return {dot(q,x),dot(q,y),dot(q,z)};}V out(V p)const{return o+x*p.x+y*p.y+z*p.z;}V turn(V p)const{return x*p.x+y*p.y+z*p.z;}};
// ---- who -----------------------------------------------------------------------------------------------------------------------
// The place, read from its history record: who came here, how warm it is, what dust there is, which cloths and dyes it has.
struct Place {float melanin=.5f,spread=.32f,warm=.62f,dust=.25f,wet=.2f;int culture=0;V vivid[4]={{.29f,.055f,.036f},{.036f,.070f,.165f},{.42f,.205f,.040f},{.140f,.045f,.070f}};V dye[5]={{.30f,.075f,.045f},{.055f,.10f,.17f},{.46f,.40f,.31f},{.42f,.22f,.045f},{.10f,.125f,.075f}};float air=99;float bright=0;};      // bright: 0 to 1, how many pieces of clothing are dyed beyond the usual share (PEOPLE_BRIGHT). air: degrees where these people are now; 99: not said, dressed as before
enum Work {Leisure,Kitchen,Porter,Gardener,Workshop};
enum Hair {Shaved,Short,Curly,Bob,Long,Bun};
struct Who {
    uint32_t seed=1;float age=35,tall=1.72f,build=.35f,shape=0,melanin=.5f,red=.5f,grey=0;int hair=Short,work=Leisure;float beard=0,recede=0;      // shape: -1 .. 1, broad shoulders to broad hips
    float noseL=1,noseW=1,jaw=1,chin=1,lip=1,eye=1,gap=1,brow=1,cheek=1,ear=1,slant=0,crook=0,fold=0,bridge=0;                   // of the face, 1 is the middle
    V hairHue,iris,top,under,leg,shoe,vestHue;int cut=0,weave=0;float sleeve=1,loose=.5f,wear=.3f;bool vest=false,scarf=false,skirt=false,apron=false,cap=false,shawl=false;      // shawl: a cloth over the shoulders instead of the scarf (scarf is then true too)
    // For the cold. coat: 0 none, else how far down the leg it hangs (.5 the knee, 1 the ankle); front: 0 wrapped with a belt, 1 buttoned, 2 open over a long tunic, 3 quilted; thick: metres.
    float mood=.5f;V scarfHue{.3f,.2f,.1f};      // mood: the face at rest, 0 earnest .. 1 warm
    float coat=0,thick=0;int front=1,hat=0;bool gloves=false,boots=false;V coatHue,trim,hatHue,glove;      // hat: 0 none (or the old cap), 2 knitted cap, 3 headcloth knotted behind, 4 cap with ear flaps, 5 hood with a fur edge
    float full=.35f;      // how full the face is: the body's build, or that of the shared face
    bool veil=false;      // the scarf drawn up over mouth and nose
         // sleeve: share of the arm covered
    float head()const{return age<18?mix(.80f,1.f,ease(0,17,age)):1;}                                             // a child's head is nearly grown
    float young()const{return ease(16,10,age);}                                    // how much of a child's face: all of it up to ten, none at sixteen
    float leg_()const{return age<16?mix(.86f,1.f,ease(3,15,age)):1;}
};
inline bool newLook(){static const bool on=[]{for(const char* n:{"PERI_CIV_PEOPLELOOK","PEOPLE_LOOK"}){const char* e=std::getenv(n);if(e&&*e=='1')return true;}return false;}();return on;}      // PERI_CIV_PEOPLELOOK=1 in a place's settings: every place has its own
inline void wornCloth(Who& w);
// No dye on a person is stronger than on the cloth that hangs in the same place: awnings, washing, sheets have at most .73 between their strongest and weakest colour (1 - least / most), the good dyes had
// .88 to .90 and looked lit from inside. Stronger ones fade to grey of the same brightness until they fit. PEOPLE_DYE=.01 to 1 for a place with other cloth; 1: as strong as they come.
inline V faded(V c){static const float most=[]{const char* e=std::getenv("PEOPLE_DYE");const float v=e?float(std::atof(e)):0;return v>.005f&&v<=1?v:.80f;}();const float M=std::max({c.x,c.y,c.z}),m=std::min({c.x,c.y,c.z}),L=.21f*c.x+.72f*c.y+.07f*c.z,over=(M-m)-most*M;return over<=0?c:mix(c,V{L,L,L},sat(over/std::max(1e-6f,(M-m)+most*(L-M))));}
inline V fleshOf(float melanin,float red,bool fresh=newLook()){return mix(fresh?mix(V{.63f,.445f,.355f},V{.41f,.250f,.160f},ease(0,.5f,melanin)):mix(V{.66f,.42f,.31f},V{.43f,.235f,.135f},ease(0,.5f,melanin)),V{.085f,.043f,.026f},ease(.38f,1.05f,melanin))*V{1+.10f*(red-.5f),1,1-.06f*(red-.5f)};}
// Cloth never in the colour of its wearer's skin: at dusk a brown vest read as a bare belly (fault 80, 22 December). Too near in hue and in brightness: it goes to undyed grey-blue of the same
// brightness, a little lighter on dark skin and darker on fair skin.
// With coloured clothes (PERI_CIV_PEOPLECOLOUR) that made every earth colour a pale blue, in the first steppe town on every second person: there it keeps its warm hue and goes more than one stop away from the skin instead; only what is really near it.
inline bool colours();
inline V apart(V cloth,V skin,float dark,float wide=1){const auto lum=[](V c){return .21f*c.x+.72f*c.y+.07f*c.z;};const float a=std::max(.004f,lum(cloth)),b=std::max(.004f,lum(skin)),sa=cloth.x+cloth.y+cloth.z+1e-4f,sb=skin.x+skin.y+skin.z+1e-4f;
    const float hue=std::abs(cloth.x/sa-skin.x/sb)+std::abs(cloth.z/sa-skin.z/sb),bright=std::abs(same::log(a/b))*1.4427f,near_=(1-ease(.10f*wide,.17f*wide,hue))*(1-ease(1.3f*wide,2.2f*wide,bright));
    if(colours()){if(hue>.085f*std::sqrt(wide)||bright>wide)return cloth;const bool up=a>b?b<.19f:b<.050f;const float r=cloth.x*9173.f+cloth.y*4391.f+skin.y*2711.f;const int i=int((r-std::floor(r))*4.999f);      // not one warm tone for all: undyed, grey, sage, rose, sand above the skin; walnut, charcoal, moss, madder, indigo below it
        static const V high[5]={{1.05f,1,.86f},{.98f,1,1.02f},{.93f,1.03f,.86f},{1.42f,.89f,.80f},{1.09f,1,.76f}},low_[5]={{1.35f,.95f,.62f},{1.02f,1,.98f},{.92f,1.06f,.62f},{2.35f,.66f,.50f},{.58f,.98f,2.05f}};return up?high[i]*std::min(.44f,b*2.6f):low_[i]*(b*.40f);}
    return mix(cloth,V{.80f,1.02f,1.42f}*(a*mix(.75f,1.45f,dark)),near_);}
// The band round a shirt's neck: always told from the skin beside it, light on dark skin, dark on light skin.
inline V collarOf(const Who& w){const auto lum=[](V c){return .21f*c.x+.72f*c.y+.07f*c.z;};const V skin=fleshOf(w.melanin,w.red);const float b=lum(skin);const V light=w.under*.95f,dark=mix(w.leg,w.top,.35f)*.8f;return lum(light)>1.7f*b?light:dark*std::min(1.f,.42f*b/std::max(.004f,lum(dark)));}
// Clothes by one number: the temperature somebody feels. Work, age and each person's own feeling shift it (civ/people/CLOTHES-DESIGN.md).
inline void dress(Who& w,float air,float effort,const V* vivid=nullptr){
    if(air>90)return;Dice d(w.seed*104729u+5);const float felt=air+d.bell(0,2.8f)+effort-(effort<=0?1.f:0.f)-(w.age>62?3.f:0.f)-(w.age<14?1.f:0.f),cold=sat((18-felt)/18);
    // Warm: no wool, no close cap, no gloves; sleeves up, and over 24 degrees a few with a cloth or a brim against the sun.
    if(felt>17.5f){if(newLook()){w.scarf=w.gloves=w.shawl=false;w.coat=0;w.cap=false;w.hat=felt>24&&d.odds(.28f)?3:0;if(w.sleeve>.75f&&d.odds(sat((felt-17)/8)))w.sleeve=d.of(.36f,.70f);if(felt>22)w.vest=false;if(vivid&&d.odds(.45f))w.top=vivid[int(d.of(0,3.99f))]*d.of(.9f,1.15f);if(w.hat)w.hatHue=mix(vivid?vivid[int(d.of(0,3.99f))]:w.under,V{.55f,.52f,.46f},d.of(.2f,.8f));}return;}const bool bitter=felt<-5;if(bitter)w.apron=false;
    // Worn wool: brown, grey, walnut, olive, natural, faded indigo, faded madder, charcoal, sand. One piece of each person is freshly dyed: madder, indigo, saffron or madder over indigo.
    static const V dull[9]={{.125f,.092f,.070f},{.200f,.186f,.168f},{.135f,.082f,.050f},{.105f,.108f,.058f},{.385f,.335f,.255f},{.082f,.098f,.130f},{.180f,.086f,.062f},{.070f,.065f,.062f},{.280f,.228f,.160f}},strong[4]={{.29f,.055f,.036f},{.036f,.070f,.165f},{.42f,.205f,.040f},{.140f,.045f,.070f}};
    const bool kid=w.age<14,he=w.shape<0,old=w.age>62;const float worn=(kid?1.10f:old?.86f:1.f)*d.of(.85f,1.12f);auto pick=[&]{const int i=int(d.of(0,8.99f));const float k=d.of(.85f,1.12f);return dull[i]*k;};const V one=(vivid&&newLook()?vivid:strong)[int(d.of(0,3.99f))]*(old?.85f:1.f);const float where=d.of(0,1);const int piece=where<(kid?.55f:newLook()?.44f:.20f)?0:where<(newLook()?.74f:.62f)?1:2;
    w.coatHue=piece==0?one:pick()*worn;w.hatHue=piece==1?one:pick();w.scarfHue=piece==2?one:pick();w.trim=mix(pick(),V{.40f,.35f,.27f},.45f);w.glove=d.odds(.6f)?V{.085f,.048f,.028f}:pick()*.7f;w.leg=mix(w.leg,dull[int(d.of(0,3.99f))]*.6f,.6f);
    w.sleeve=effort>=3&&d.odds(.6f)?d.of(.58f,.70f):.97f;w.boots=true;w.top=mix(w.top,pick(),.6f);
    if(felt<9.6f&&!w.apron){w.vest=false;w.front=int(d.of(0,3.99f));w.thick=mix(.003f,.012f,cold)*w.tall/1.72f;w.coat=mix(.20f,.76f,sat(cold*.45f+d.of(-.05f,.70f)));if(w.front==3||kid)w.coat=d.of(.20f,.36f);if(old)w.coat=std::max(w.coat,.46f);if(w.front==2)w.coat=std::max(w.coat,.40f);}
    else{w.vest=d.odds(.55f);if(!he&&!kid&&d.odds(old?.75f:.40f))w.shawl=true;if(effort<=0&&!kid&&d.odds(.14f))w.apron=true;}if(!he&&!w.skirt&&d.odds(old?.5f:.22f))w.skirt=true;
    w.scarf=w.shawl||d.odds(old?.85f:w.coat>0?.62f:felt<12?.40f:.18f);w.gloves=d.odds(sat((8-felt)/9));
    if(!w.cap&&d.odds(old?.85f:mix(.80f,.30f,sat(felt/15)))){if(he&&!kid&&d.odds(.40f))w.cap=true;else w.hat=kid?(d.odds(.4f)?4:2):d.odds(he?.10f:.66f)?3:2;}
    // Bitter cold: a hood or something over the ears for everybody, thick long coats, gloves, about half with the scarf over the nose.
    if(bitter){if(d.odds(kid?.75f:.55f))w.cap=false,w.hat=5;else if(w.cap||!w.hat||w.hat==2)w.cap=false,w.hat=4;if(w.front==2)w.front=1;w.thick=d.of(.015f,.021f)*w.tall/1.72f;w.coat=std::max(w.coat,kid?.30f:w.front==3?.34f:.44f);w.loose=std::max(w.loose,.7f);w.sleeve=.97f;w.gloves=true;w.shawl=false;w.scarf=true;w.veil=!kid&&d.odds(.5f);if(w.hat==5)w.hatHue=w.coatHue*.92f,w.trim=mix(V{.30f,.24f,.17f},V{.46f,.43f,.38f},d.of(0,1));}
    if(w.hat&&w.hair==Curly)w.hair=w.age<14||he?Short:Bun;}      // a big head of curls does not fit under it
// CLOTHES WITH COLOUR (A234): the people's own dyes (PEOPLE_CULTURE) on what everybody wears, not only on one good piece. Climate: heat asks for light, thin, sun-bleached cloth, cold for deep dyed wool.
// Trade: gardeners in a smock of the field colour, carriers in a strong waistcoat, workshops in undyed shirts under leather, cooks in light linen. The draws are numbers of their own: nobody's age, face, build or cut changes.
inline bool colours(){static const bool on=[]{const char* e=std::getenv("PERI_CIV_PEOPLECOLOUR");return e&&*e=='1'&&newLook();}();return on;}
inline V atLeast(V c,float l){const float L=.21f*c.x+.72f*c.y+.07f*c.z,M=std::max({c.x,c.y,c.z,1e-4f});return c*std::min(std::max(1.f,l/std::max(.004f,L)),.62f/M);}
inline V undyed(float u){static const V raw[7]={{.58f,.51f,.39f},{.47f,.37f,.23f},{.40f,.28f,.16f},{.33f,.20f,.115f},{.27f,.24f,.17f},{.40f,.33f,.25f},{.21f,.155f,.105f}};return raw[int(std::min(u,.999f)*7)];}      // wool, flax and hides as they grow, tanned or smoked: one pale linen for all looked light blue in the shade
inline void coloured(Who& w,const Place& at,bool feast=false){if(!colours())return;const int s=int(w.seed);const auto r=[&](int i){return rnd(s,400+i);};const float hot=at.air>90?.5f:ease(12,28,at.air);
    const auto blue_=[&](int i){return at.vivid[i].z>1.1f*at.vivid[i].x;};const auto warmer=[&](int i,int n,int not_){if(!blue_(i)||r(n)>.55f)return i;for(int j=1;j<4;++j)if(!blue_((i+j)%4)&&(i+j)%4!=not_)return (i+j)%4;return i;};      // madder, weld and walnut are cheap, indigo is dear: half of the blue ones wear another dye
    const int a0=int(r(0)*3.99f),b0=(a0+1+int(r(1)*2.99f))%4,a=warmer(a0,15,-1),b1=warmer(b0,16,a),b=b1==a?b0==a?(a+1)%4:b0:b1;const V one=at.vivid[a]*mix(.9f,1.2f,r(2)),two=at.vivid[b]*mix(.85f,1.15f,r(3)),linen=undyed(r(4))*(mix(.90f,1.10f,r(14))*mix(.72f,1.f,hot));      // cold country: thick, smoked, greasy wool, half as light as sun-bleached flax
    if(w.sleeve>.47f&&w.sleeve<.68f)w.sleeve=w.sleeve<.57f?.44f:.70f;      // turned up above or below the elbow, never at it: there it tore
    static const V plain[8]={{.52f,.46f,.35f},{.40f,.33f,.23f},{.340f,.275f,.185f},{.245f,.170f,.105f},{.155f,.110f,.075f},{.110f,.090f,.072f},{.33f,.225f,.125f},{.225f,.135f,.075f}};      // sheep and flax as they are: cream, oat, fawn, brown, dark brown, near black, tan, rust; no neutral grey: under a blue sky it read as light blue on everybody
    const auto raw=[&](int i,float light){const int n=int(sat(r(i)*.999f)*8)&7;const V c=plain[n]*(mix(.86f,1.16f,r(i+20))*mix(.72f,1.f,hot));return light>0?mix(c,linen,light):c;};
    const auto washed=[&](V c,float pale,float l){const float blue=ease(1.1f,2.2f,c.z/std::max(.005f,c.x));return atLeast(mix(c,mix(linen,c*1.35f,blue),pale),l*(1-.62f*blue));};      // indigo and woad stay deep: faded they were a pale blue on every third person      // sun and washing: towards linen
    w.under=mix(linen,one,.06f);const float how=r(5);
    w.top=feast||how<.27f+.38f*at.bright?washed(one,feast?.06f:.10f+.14f*r(6)+.14f*at.bright*r(21),mix(.085f,.17f,hot)):how<.45f?washed(r(7)<.5f?one:two,.30f+.24f*r(6),.13f):raw(14,.55f*hot*r(6));      // one in four in a strong dye, one in five in a washed-out one, all others undyed
    const float low=r(8);w.leg=w.skirt?(low<.18f+.42f*at.bright?washed(two,mix(.10f,.22f,hot),mix(.07f,.14f,hot)):low<.36f+.42f*at.bright?washed(two,.55f,.12f):raw(15,.35f*hot)):low<mix(.05f,.26f,hot)?linen*mix(.58f,.85f,r(9)):low<.40f+.35f*at.bright?atLeast(mix(two,V{.10f,.10f,.105f},.74f-.34f*at.bright),.05f):mix(raw(15,0),V{.12f,.105f,.090f},.45f*r(9));
    if(w.coat>0||w.thick>0)w.coatHue=r(10)<.40f+.36f*at.bright?atLeast(mix(one,V{.15f,.125f,.095f},.12f),.055f+.05f*at.bright):r(10)<.74f+.10f*at.bright?raw(16,0):r(10)<.86f?mix(linen,V{.27f,.18f,.10f},.60f)*.8f:atLeast(mix(two,V{.10f,.10f,.10f},.35f),.05f);
    w.scarfHue=r(11)<.34f+.40f*at.bright?washed(two,.10f,.09f):mix(linen,one,.25f);if(w.hat)w.hatHue=r(12)<.22f+.40f*at.bright?washed(two,.12f,.09f):raw(17,.4f*hot);w.trim=mix(linen,at.vivid[(b+1)%4],.35f);w.vestHue=r(18)<.20f+.45f*at.bright?atLeast(mix(two,V{.10f,.085f,.070f},.35f),.06f):mix(raw(19,0),V{.13f,.10f,.075f},.35f);
    if(feast){w.leg=w.skirt?washed(two,.06f,.09f):atLeast(mix(two,V{.08f,.08f,.085f},.30f),.06f);w.scarf=true;w.scarfHue=washed(at.vivid[(a+2)%4],.06f,.11f);w.wear=.05f;return;}
    switch(w.work){case Gardener:w.top=r(13)<.18f?washed(at.vivid[1],.34f,.16f):r(13)<.5f?linen*.92f:raw(14,.2f);w.leg=atLeast(mix(V{.085f,.105f,.145f},two,.20f),.07f);break;
        case Porter:w.top=mix(linen,one,.10f);w.vest=w.coat<=0;w.vestHue=r(18)<.45f?washed(at.vivid[0],.16f,.08f):raw(19,0);break;
        case Workshop:w.top=mix(linen,V{.34f,.29f,.22f},.35f);w.leg=mix(V{.17f,.13f,.09f},two,.15f);break;
        case Kitchen:w.top=mix(linen,two,.12f);break;default:break;}}
// The number's low 16 bits are the face, which is baked once (2.3 MB, .4 s). What stands above them makes another person of it: height, skin, hair, beard, eyes and clothes of their own.
// So a crowd of many needs few heads and yet nobody meets a twin. Numbers below 65536 are as they always were.
inline uint32_t faceOf(uint32_t seed){return seed&0xffffu;}
inline Who someone(uint32_t seed,const Place& at,float age=-1,int work=Leisure,const Who* face=nullptr){
    if(seed>>16&&!face){const Who f=someone(faceOf(seed),at,age,work);return someone(seed,at,age,work,&f);}
    Dice d(seed*7919+13);Who w;w.seed=seed;w.work=work;w.age=age>0?age:d.odds(.16f)?d.of(4,15):d.odds(.22f)?d.of(62,86):d.of(17,61);w.shape=std::clamp(d.odds(.5f)?d.bell(-.6f,.35f):d.bell(.6f,.35f),-1.f,1.f);if(face)w.age=face->age,w.shape=face->shape;
    const float grown=mix(1.79f,1.65f,(w.shape+1)/2)+d.of(-.09f,.09f)-(w.age>60?.0016f*(w.age-60):0);w.tall=w.age<18?grown*mix(.44f,1.f,same::pow(sat((w.age+1.5f)/19.5f),.72f)):grown;
    w.build=sat((d.bell(.34f+(w.age>40?.08f:0),.26f)-.36f)*1.95f+.40f);w.full=w.build;if(face)w.full=face->build,w.build=sat(face->build+d.of(-.30f,.30f));      // from thin to really broad
    w.melanin=sat(d.bell(at.melanin,at.spread));w.red=d.of(.25f,.9f);w.grey=sat((w.age-d.of(34,56))/28);
    for(float* f:{&w.noseL,&w.noseW,&w.jaw,&w.chin,&w.lip,&w.eye,&w.gap,&w.brow,&w.cheek,&w.ear})*f=std::clamp(d.bell(1,f==&w.eye||f==&w.gap?.16f:.31f),.68f,1.36f);w.slant=d.of(-.10f,.18f);w.crook=d.of(-1,1);w.lip*=mix(.88f,1.16f,w.melanin);w.noseW*=mix(.94f,1.10f,w.melanin);if(w.age<14){for(float* f:{&w.noseL,&w.noseW,&w.jaw,&w.chin,&w.lip,&w.brow,&w.cheek})*f=1+(*f-1)*.45f;w.noseL*=.78f;w.jaw*=.88f;w.eye*=1.15f;w.brow*=.6f;}
    if(face)for(float Who::*m:{&Who::noseL,&Who::noseW,&Who::jaw,&Who::chin,&Who::lip,&Who::eye,&Who::gap,&Who::brow,&Who::cheek,&Who::ear,&Who::slant,&Who::crook})w.*m=face->*m;
    const bool he=w.shape<0;w.hair=w.age<14?(d.odds(.4f)?Curly:he?Short:Bob):he?(d.odds(.14f)?Shaved:d.odds(.3f+.4f*w.melanin)?Curly:d.odds(.12f)?Bun:Short):(d.odds(.12f)?Short:d.odds(.2f+.3f*w.melanin)?Curly:d.odds(.35f)?Bun:d.odds(.5f)?Bob:Long);
    w.beard=he&&w.age>21&&d.odds(.45f)?d.of(.25f,1.f):0;w.recede=he&&w.age>32?sat(d.of(-.4f,.5f)+(w.age-32)/60):0;const float dark=sat(w.melanin*1.5f+d.of(-.25f,.35f));w.hairHue=mix(d.odds(.12f)?V{.26f,.075f,.02f}:V{.24f,.15f,.065f},V{.014f,.010f,.008f},ease(.05f,.62f,dark));w.hairHue=mix(w.hairHue,V{.46f,.45f,.43f},w.grey*.92f);
    w.iris=dark<.35f?(d.odds(.5f)?V{.10f,.17f,.22f}:V{.11f,.15f,.07f}):mix(V{.12f,.065f,.022f},V{.035f,.017f,.008f},dark);
    const int a=int(d.of(0,4.99f)),b=(a+1+int(d.of(0,3.99f)))%5;auto dye=[&](int i){const float k=d.of(.75f,1.3f);return at.dye[i]*k;};w.top=dye(a);w.under=mix(dye(2),V{.55f,.52f,.46f},.5f);const V cloth=dye(b);w.leg=mix(cloth,V{.06f,.06f,.065f},d.of(.3f,.8f));w.shoe=mix(V{.10f,.045f,.02f},V{.03f,.03f,.032f},d.of(0,1));
    w.weave=int(d.of(0,3.99f));w.cut=int(d.of(0,2.99f));w.sleeve=at.warm>.55f?(d.odds(.4f)?d.of(.36f,.46f):d.odds(.4f)?d.of(.58f,.72f):.96f):.97f;w.loose=d.of(.2f,1);w.wear=sat(d.of(0,.5f)+(work!=Leisure?.3f:0));w.vest=d.odds(at.warm>.6f?.28f:.6f);w.scarf=d.odds(.22f+(1-at.warm)*.3f);w.skirt=!he&&d.odds(.4f);w.apron=work==Kitchen||work==Workshop;const bool capped=d.odds(.08f);w.cap=work==Porter||capped;
    if(newLook()&&!face)w.eye=std::min(w.eye,w.age<14?1.08f:1.f)-.06f;
    if(!face)w.gap=1+(w.gap-1)*.35f;w.fold=ease(.35f,.95f,d.of(0,1));w.bridge=d.of(-2.2f,2.f)*(w.age<14?.4f:1.f);w.mood=std::clamp(.55f+.45f*(2*rnd(int(seed),81)-1)+(w.age<14?.2f:0.f),.10f,1.f);if(face)w.fold=face->fold,w.bridge=face->bridge,w.mood=face->mood;w.scarfHue=mix(w.under,V{.50f,.16f,.05f},rnd(int(w.seed),5));dress(w,at.air,work==Porter?8.f:work==Gardener?5.f:work!=Leisure?3.f:0.f,at.vivid);w.vestHue=mix(w.leg,w.top,.25f);wornCloth(w);coloured(w,at);if(newLook())for(V* c:{&w.top,&w.under,&w.leg,&w.vestHue,&w.coatHue,&w.scarfHue,&w.hatHue,&w.trim})*c=faded(*c);{const V skin=fleshOf(w.melanin,w.red,false);for(V* c:{&w.top,&w.under,&w.leg,&w.vestHue,&w.coatHue,&w.scarfHue})*c=apart(*c,skin,w.melanin);if(newLook()&&w.shawl)w.scarfHue=apart(w.scarfHue,skin,w.melanin,1.8f);}return w;      // half the eyes' distance: 31.5 mm, at most 3 mm more or less. fold: the lid's crease lies hidden; bridge: height of the nose between the eyes, mm
}
// ---- how they stand ------------------------------------------------------------------------------------------------------------
struct Grip {bool on=false;V a,b;float r=0;};                                     // a round thing in the hand: its axis and radius
struct HandPose {V wrist,f{0,-1,0},n{1,0,0};Grip grip;float curl=.55f,spread=.05f;V pole{0,-1,.4f};bool point=false;float loose=1;float keep()const{return grip.on?0.f:loose;}};     // loose: how far the trunk may push it away: 0 while it grips, in between while a grip opens
    //     // f: along the fingers, n: out of the palm, pole: where the elbow goes
struct Stance {bool firm=false;V hips;float yaw=0,tilt=0,lean=.06f,roll=0,twist=0;V look{0,1.5f,-5};HandPose hand[2];V foot[2];float toe[2]={.16f,-.16f},heel[2]={0,0};float cock=0,smile=.2f,talk=0,blink=0,breath=0;V moved;};     // tilt: of the pelvis; heel: radians, above 0 the heel is off the ground and the toes bend, below 0 the toes are up
struct Bone {V a,b;float ra=0,rb=0;};
inline float bone(V p,const Bone& b,float& t){const V d=b.b-b.a,q=p-b.a;t=sat(dot(q,d)/std::max(1e-9f,dot(d,d)));return len(q-d*t)-mix(b.ra,b.rb,t);}
inline float bone(V p,V a,V b,float ra,float rb){float t;return bone(p,Bone{a,b,ra,rb},t);}
inline float egg(V p,V r){const V a{p.x/r.x,p.y/r.y,p.z/r.z};const float k0=len(a);if(k0<1e-4f)return -std::min({r.x,r.y,r.z});return k0*(k0-1)/len({a.x/r.x,a.y/r.y,a.z/r.z});}
enum Stuff {Nothing,Skin,Eye,Locks,Shirt,Trouser,Shoe,Sole,Button,Vest,Scarf,Apron,Nail,Cap,Coat,Glove,Hood};
// The lower edge of a hat round the head: height in head metres at the depth z (z > 0: the back of the head).
// The hood ends at a leaning plane before the ears: hoodAt above 0 lies under it (head metres).
inline float hoodAt(float y,float z){return z+.200f*y+.035f;}
inline float hatEdge(int hat,float z){return hat==5?-.175f-5.f*z:hat==3?.0060f-.600f*z:hat==2||hat==4?.0340f-.240f*z:.050f-.060f*z;}
inline float turnOf_(float x){return x-std::floor(x);}
// The cloth of trousers and skirt. New look: two in three skirts are plain, and nobody wears a pattern both above and below.
inline int legWeave(const Who& w){if(!w.skirt)return 0;if(!newLook())return 1+w.weave%2;const float r=rnd(int(w.seed),143);return w.weave||r<.66f?0:r<.85f?2:1;}
inline void wornCloth(Who& w){if(!newLook())return;const int s=int(w.seed);const float r=rnd(s,142);w.weave=r<.58f?0:r<.64f?1:r<.70f?2:r<.77f?4:r<.84f?5:r<.89f?7:r<.95f?8:9;w.wear=std::min(1.f,w.wear+.18f*rnd(s,144));
    int n=145;for(V* c:{&w.top,&w.leg,&w.coatHue,&w.vestHue,&w.scarfHue}){const float m=std::max({c->x,c->y,c->z,1e-4f}),deep=1-std::min({c->x,c->y,c->z})/m,a=.38f*rnd(s,n++)*(1-.85f*ease(.55f,.80f,deep)),g=dot(*c,V{.30f,.59f,.11f});*c=mix(*c,V{1.10f,1.f,.86f}*g,a)*(1+.16f*a);}}
// The pattern of shirts, scarves and shoulder cloths in the new look. Everybody's own: kind, second colour, width. Before, every scarf had one and the same stripe, and 253 of 404 people wore a scarf.
// 1 thin stripes, 2 check, 4 broad bands, 5 upright stripes, 7 printed dots, 8 large check of single threads, 9 three stripes across the chest. The mean colour from afar is the same function (px large).
struct Woven {int kind=0;V other;float wide=0,share=0;
    static float line(float x,float per,float share,float px){const float f=std::abs(x/per-std::floor(x/per)-.5f)*per,h=.5f*share*per,s=.0005f+.5f*px,g=keep(.45f*per,px);return mix(share,1-ease(h-s,h+s,f),g);}
    V on(V c,float a,float b,float px)const{float m=0;switch(kind){case 1:case 4:m=line(b,wide,share,px);break;case 5:m=line(a,wide,share,px);break;case 2:m=.5f*(line(a,wide,.5f,px)+line(b,wide,.5f,px));break;
        case 7:{const float row=std::floor(b/wide),x=a/wide+(int(row)&1?.5f:0.f),y=b/wide-row-.5f,z=x-std::floor(x)-.5f,r=std::sqrt(y*y+z*z),s=.03f+.5f*px/wide;m=mix(.126f,1-ease(.2f-s,.2f+s,r),keep(.45f*wide,px));break;}
        case 8:{const float l=.0030f/wide;m=std::max(line(a,wide,l,px),line(b,wide,l,px));break;}
        case 9:if(std::abs(b-.02f)<1.5f*wide)m=line(b-.02f,wide,share,px);break;default:return c;}return mix(c,other,.88f*m);}
    V mean(V c)const{return kind==9?c:on(c,0,0,9);}};
inline Woven wovenOf(const Who& w,bool scarf){Woven o;if(!newLook())return o;const int s=int(w.seed),n=scarf?180:170;int k=w.weave==3?0:w.weave;
    if(scarf){const float r=rnd(s,n);k=k?0:r<.46f?0:r<.56f?1:r<.68f?2:r<.80f?4:r<.88f?7:8;}o.kind=k;if(!k)return o;
    const float r=rnd(s,n+1),v=rnd(s,n+2);o.other=r<.30f?w.under*.9f:r<.55f?w.trim:r<.78f?(scarf?w.top:w.scarfHue):w.leg*1.3f;o.share=mix(.22f,.5f,rnd(s,n+3));
    o.wide=k==1?mix(.013f,.034f,v):k==2?mix(.012f,.040f,v):k==4?mix(.065f,.140f,v):k==5?mix(.012f,.036f,v):k==7?mix(.020f,.042f,v):k==8?mix(.045f,.090f,v):mix(.026f,.040f,v);return o;}
// Measures of a coat, shared by both forms, so that hem, opening and woven border lie at the same place near and far.
struct Tailor {Frame pel,che;V sh[2],el[2],wr[2],end[2];V drop[2];float wide=0,low=-9,H=1.72f,k=1,easy=0,arm=0,cuff=0;int front=1;bool fresh=false,plain=false;float w1=0,w2=0;float sag(V p)const{if(!fresh)return 0;const V a=pel.in(p);return (.010f*same::sin(a.x*9.f+w1)+.007f*same::sin(a.z*14.f+w2))*k;}
    // Below 0: inside the opening in front, where the tunic shows. Metres across the cloth.
    float open(V p)const{const V a=pel.in(p),c=che.in(p);const float up=ease(0,.10f*H,a.y);if(mix(a.z,c.z,up)>-.012f*H||front==3)return .2f;const float x=std::abs(mix(a.x,c.x,up)),y=mix(a.y-.172f*H,c.y,up),v=x-(y-(front==0?.026f:.078f)*H)*.42f;return front==2?std::min(v,x-(.013f+.10f*sat((.10f*H-y)/(.36f*H))*.42f)*H):v;}
    bool onSleeve(V p)const{for(int i=0;i<2;++i){const V d=wr[i]-el[i],q=p-el[i];const float t=dot(q,d)/std::max(1e-6f,dot(d,d));if(t>-.25f&&len(q-d*sat(t))<.030f*H+arm)return true;}return false;}
    // Distance to the edge of a pocket flap, below 0 on it; a, in the pelvis' axes. The flaps lie beside the front, a hand's length under the waist.
    float pocket(V a)const{if(front==2||a.z>-.004f*H)return .2f;const float x=std::abs(std::abs(a.x)-.066f*H)-.031f*H,y=std::abs(a.y+.018f*H+.12f*(std::abs(a.x)-.066f*H))-.0125f*H;return std::max(x,y);}
    // The half belt at the back of a coat, below 0 on it: a, in the pelvis' axes; t: how far round the body, pi behind.
    float strap(V a,float t)const{return t<1.75f?.2f:std::max(std::abs(a.x)-.056f*H,std::abs(a.y-.050f*H)-.0125f*H);}
    // How much of the point is woven border: at the hem, at the cuffs, along an open front. wide: of a picture point.
    float border(V p,bool sleeve,float wide)const{if(plain)return 0;const float s=.004f*k+wide;auto band=[&](float e,float w){return ease(-s,s,e)*(1-ease(w-s,w+s,e));};if(sleeve){float b=0;for(int i=0;i<2;++i)if(len(p-wr[i])<.13f*k)b=std::max(b,band(cuff-dot(p-el[i],unit(wr[i]-el[i])),.030f*k));return b;}
        const float e=open(p);return std::max(band(p.y-low+sag(p)+.004f*k,.046f*k),front==0||front==2?(e<.15f?band(e+.002f*k,.026f*k):0.f):0.f);}
    // A thin line in the cloth, w metres to each side of d = 0; spread over the picture point, so that it fades with distance instead of flickering.
    static float line(float d,float w,float px){const float s=.0004f+.5f*px;return 1-ease(w-s,w+s,std::abs(d));}
    static constexpr float rowTop=.065f,rowStep=.052f,aside=.024f;                 // buttons: first row and distance of rows on the chest, how far beside the middle, all times H
    // The cloth itself: fulled wool, uneven dye, a weave, seams, facing with buttons, quilting, dust at the hem. The same for the fine and the simple form. The pattern runs round the body and along the arm.
    V paint(V hue,V trim,V p,bool arm,int weave,float seed,float wear,float px)const{
        float u,v,turn;int round_;V a,c;if(arm){const int i=len(p-wr[0])+len(p-el[0])<len(p-wr[1])+len(p-el[1])?0:1;const V al=unit(wr[i]-el[i]),q=p-el[i],s=unit(cross(al,che.z)),t=cross(al,s);v=dot(q,al);turn=same::atan2(dot(q,s),dot(q,t));u=turn*.050f*k;round_=4;}
        else{a=pel.in(p);c=che.in(p);const float up=ease(0,.10f*H,a.y);turn=same::atan2(mix(a.x,c.x,up),-mix(a.z,c.z,up));u=turn*.155f*k;v=mix(a.y-.172f*H,c.y,up);round_=13;}
        auto fine=[&](float size){return 1-ease(.35f*size,1.1f*size,px);};
        V h=hue*(1+.10f*(noise(p*11.f+V{seed,0,0})-.5f)+.18f*(noise(V{u*70,v*26,seed})-.5f)*fine(.030f));
        if(weave==1){const float w=.013f*k,col=std::floor(u/w),f=turnOf_((v+(int(col)&1?u:-u))/(.0075f*k));h=h*(1+.34f*(std::abs(f-.5f)*2-.5f)*fine(.0075f));}      // herringbone
        if(weave==2){const float g=turnOf_(turn*round_*.15915494f+.5f)-.5f,step=(arm?.3142f:.974f)*k/round_,j=turnOf_(v/(.078f*k))-.5f;h=mix(h,trim,.42f*std::max(line(g*step,.0022f*k,px),line(j*.078f*k,.0022f*k,px)));}      // a wide check of single threads
        if(weave==3)h=h*(1+.55f*ease(.70f,.80f,noise(p*190.f))*fine(.006f));      // flecks of undyed wool
        if(plain){float e=9;if(arm){for(int i=0;i<2;++i)if(len(p-wr[i])<.13f*k)e=cuff-dot(p-el[i],unit(wr[i]-el[i]))-.022f*k;}else e=p.y-low+sag(p)-.026f*k;h=h*(1-.30f*line(e,.0011f*k,px));}      // the stitches of a turned hem
        if(arm)return h;
        const float t=std::abs(turn);h=h*(1-.34f*std::max(line((t-1.5708f)*.155f*k,.0014f*k,px),line((3.14159265f-t)*.155f*k,.0014f*k,px)));
        for(int i=0;i<2;++i){const V r=p-sh[i];if(const float l=len(r);l<.080f*k)h=h*(1-.36f*ease(.080f*k,.060f*k,l)*line(dot(r,unit(sh[i]-che.o))+.006f*H,.0015f*k,px));}      // the sleeve is set in
        if(front!=0&&t>1.75f){h=h*(1-.30f*line(c.y-.066f*H-.012f*H*same::cos(turn*2),.0014f*k,px));if(front!=3){const float e=strap(a,t);if(e<.02f)h=h*(1-.40f*line(e,.0013f*k,px));if(e<0)h=mix(h,V{.30f,.215f,.125f},line(std::hypot(std::abs(a.x)-.043f*H,a.y-.050f*H),.0095f*k,px));}}
        if(front==3){const float s=same::atan2(a.x,a.z)*3.1830989f;h=h*(1-.12f*line((s-std::round(s))*.050f*k,.0018f*k,px));}
        if(front==1&&t<1.2f){const float x=mix(a.x,c.x,ease(0,.10f*H,a.y))-aside*H;h=mix(h,mix(trim,h,.35f),line(x,.0135f*k,px));const float r=(rowTop*H-c.y)/(rowStep*H),j=std::clamp(std::round(r),0.f,5.f);h=mix(h,V{.30f,.215f,.125f},line(std::hypot(x,(r-j)*rowStep*H),.0100f*k,px));}
        if(const float e=pocket(a);e<.02f)h=h*(1-.42f*line(e,.0014f*k,px));if(front==0&&a.y<.06f*H&&t<1.2f)h=h*(1-.45f*line(a.x-.040f*H,.0016f*k,px));
        const float dust=ease(.26f*k,0,p.y-low)*(.10f+.30f*wear)*(.35f+noise(p*15.f));return mix(h,V{.25f,.205f,.15f},sat(dust));}};
// The lower edge of a shawl, in the chest's axes: a point down the back, short over the arms, crossed in front.
// The woven border of a shawl, 0 to 1: along the lower edge and down the front where one end lies over the other. A plain shawl near the wearer's skin read as a bare chest (23 December).
inline float shawlBorder(V c,float H,float px);
inline V shawlTrim(const Who& w){const auto lum=[](V c){return .21f*c.x+.72f*c.y+.07f*c.z;};const float s=std::max(.004f,lum(w.scarfHue)),t=std::max(.004f,lum(w.trim));return s<.16f?w.trim*std::max(1.f,std::min(.42f,2.6f*s+.10f)/t):w.trim*std::min(1.f,.38f*s/t);}
inline float shawlEdge(V c,float H){const float x=std::abs(c.x);return mix(-.050f*H+.35f*x,-.185f*H+1.15f*x,ease(-.03f*H,.03f*H,c.z));}
inline float shawlBorder(V c,float H,float px){const float e=c.y-shawlEdge(c,H),k=1/std::max(1.f,px*60.f);auto line=[&](float d,float half){return 1-ease(half,half+std::max(.0015f,px),std::abs(d));};const float lap=(c.x+.055f*H)*.91f-(c.y+.12f*H)*.41f;return std::max(std::max(line(e-.015f*H/1.72f,.0060f),line(e-.028f*H/1.72f,.0022f)),c.z<0&&e>0?line(lap,.0045f):0.f)*k;}
struct Near {float d=1e9f;int m=Nothing;void take(float e,int k){if(e<d){d=e;m=k;}}};
struct Look {V hue;V n;float rough=.7f,gloss=.03f,soft=0,through=0;};             // soft: light wandering under the surface (skin); gloss: mirror share seen straight on
#ifdef PEOPLE_COUNT
static long asked=0;
#endif
struct Head;
// PEOPLE_LOOK=1: a visible waist under shirt and coat, the weight clearly on one leg. Off: exactly as before.
struct Person {
    bool fresh=false;float slim=0,cuffR=.026f,narrow=0,tuck=0;                                      // tuck: how much closer a skirt lies when a coat hangs over it
                                          // slim: how much narrower chest and hips are, shares of the height
    float waist=0;                                                                 // 0: the cloth hangs straight from the ribs; 1: it falls in to the body between ribs and hips
    const Head* skin=nullptr;bool grey=false;                                      // skin: the baked head (head.hpp), none: the old one; grey: to judge the form
    Who w;Stance s;float H=1.72f,hs=1,bw=1,k=1;Frame pel,mid,che,hd,foot[2],hand[2];V sh[2],el[2],wr[2],hip[2],kn[2],an[2],neck,fj[2][5][4],btn[6],gaze[2];int btns=0;V lo,hi;float bend[2]={0,0},knee[2]={0,0};
    // Per leg: directions of thigh and shin with two across each, hollow of the knee, the way round the knee; sit: 0 standing, 1 thigh level; the shirt then lies on the thigh for `lap` metres from the hip joint.
    struct Leg {V th,ca,tx,ty,cx,cy,inner,round,up;float sit=0,lap=0;};Leg lg[2];Tailor ct;
    struct Ball {V c;float r;};Ball ball[7];                                       // head, hands, top, legs, feet: skipped while far away
    static Frame frame(V o,float yaw,float pitch,float roll){Frame f;f.o=o;const V fw{-same::sin(yaw),0,-same::cos(yaw)},rt{same::cos(yaw),0,-same::sin(yaw)};f.y=unit(V{0,1,0}*same::cos(pitch)+fw*same::sin(pitch)+rt*roll);f.x=unit(rt-f.y*dot(rt,f.y));f.z=cross(f.x,f.y);return f;}
    static V joint(V a,V& c,float l1,float l2,V pole){V d=c-a;float l=len(d);const float most=(l1+l2)*.997f;if(l>most){c=a+d*(most/l);l=most;d=c-a;}const V u=d*(1/std::max(1e-6f,l));const float x=(l*l+l1*l1-l2*l2)/(2*std::max(1e-6f,l)),h=std::sqrt(std::max(0.f,l1*l1-x*x));V q=pole-u*dot(pole,u);return a+u*x+unit(q)*h;}
    // The foot turns about its heel or about the ball of the toes, whichever is on the ground, so neither slides.
    static Frame sole(const Stance& s,int i,float H,V& ankle){const float a=s.yaw-s.toe[i];const Frame level=frame(s.foot[i],a,0,0);const V pivot{0,0,(s.heel[i]>0?-.055f:.050f)*H};Frame f=frame(s.foot[i],a,s.heel[i],0);f.o=level.out(pivot)-f.turn(pivot);ankle=f.out({0,.045f*H,.030f*H});return f;}
    static float hips(const Who& w){return w.tall*(.54f-.525f*(1-w.leg_()));}      // height of the middle of the pelvis, standing with a little give in the knees
    Person()=default;
    // whole 1: everything; 0: without the buttons (people-form.hpp places them faster); -1: without fingers too, to try out a pose.
    Person(const Who& who,const Stance& st,int whole=1):w(who),s(st){
        if(newLook()){fresh=true;cuffR=.0232f;if(w.age>14){slim=.007f;narrow=.0085f*w.tall*(1-w.build);}}
        if(newLook())waist=(w.age<14?.35f:mix(.60f,1.f,rnd(int(w.seed),121)))*(1-.6f*w.build*w.build)*mix(.45f,1.f,(w.shape+1)/2)*(w.coat>0&&w.front==3?.5f:1.f);if(fresh&&w.coat>0)tuck=.0075f*w.tall;
        s.smile=w.mood;H=w.tall;hs=w.head()*(fresh&&w.age>=18?.975f+.30f*(H-1.72f):(1.f+.02f*(1.72f-H))*(fresh?1.03f:1.f));      // a grown head is .235 m high at 1.79 m and .22 at 1.55 m: 7 to 7.5 heads tall; it did not shrink with the body
        k=H/1.72f;bw=mix(.85f,1.13f,w.build);const float L=w.leg_();pel=frame(s.hips,s.yaw,s.tilt,s.roll*.6f);mid=frame(s.hips+pel.y*(.075f*H),s.yaw-.4f*s.twist,(s.tilt+s.lean)*.5f,-s.roll*.3f);che=frame(mid.o+mid.y*(.095f*H+s.breath),s.yaw-s.twist,s.lean,-s.roll);
        neck=che.out({0,.108f*H,.012f*H});V to=s.look-(neck+V{0,.10f*H,0});const float ty=same::atan2(-to.x,-to.z),tp=same::atan2(-to.y,std::hypot(to.x,to.z));const float dy=std::clamp(std::remainder(ty-(s.yaw-s.twist),6.2831853f),-1.05f,1.05f);
        const float hy=s.yaw-s.twist+dy*.8f;hd=frame({0,0,0},hy,std::clamp(tp*.75f,-.45f,.6f),.03f*w.crook+.06f*s.roll+s.cock);hd.o=neck+unit(che.y*.45f+hd.y*.55f)*((fresh?.037f:.030f)*H)+hd.y*(.105f*hs)+hd.z*(-.018f*hs);
        for(int i=0;i<2;++i){const float e=i?-1.f:1.f;HandPose& h=s.hand[i];h.f=unit(h.f);h.n=unit(h.n-h.f*dot(h.n,h.f));sh[i]=che.out({e*H*(mix(.106f,.095f,(w.shape+1)/2)-1.7f*slim),(.088f-.7f*slim)*H,.004f*H});sh[i]=sh[i]+unit(h.wrist-sh[i])*(.012f*H);wr[i]=h.wrist;el[i]=joint(sh[i],wr[i],.170f*H,.148f*H,h.pole);bend[i]=same::acos(std::clamp(dot(unit(el[i]-sh[i]),unit(wr[i]-el[i])),-1.f,1.f));
            hand[i].o=wr[i];hand[i].y=h.f;hand[i].z=h.n;hand[i].x=cross(h.f,h.n)*e;if(whole>=0)fingers(i);
            hip[i]=pel.out({e*.050f*H*mix(.95f,1.1f,(w.shape+1)/2),-.022f*H,0});Frame& f=foot[i];f=sole(s,i,H,an[i]);
            const V fore=unit(f.z*-1.f+pel.z*-.6f);kn[i]=joint(hip[i],an[i],.245f*H*L,.236f*H*L,fore+pel.x*(e*.12f)+V{0,.15f,0});knee[i]=same::acos(std::clamp(dot(unit(kn[i]-hip[i]),unit(an[i]-kn[i])),-1.f,1.f));
            {Leg& g=lg[i];g.th=unit(kn[i]-hip[i]);g.ca=unit(an[i]-kn[i]);g.tx=unit(pel.x-g.th*dot(pel.x,g.th));g.ty=cross(g.th,g.tx);g.cx=unit(pel.x-g.ca*dot(pel.x,g.ca));g.cy=cross(g.ca,g.cx);g.inner=unit(g.ca-g.th);g.round=unit(g.ca+g.th);g.up=unit(che.y-g.th*dot(che.y,g.th));g.sit=ease(.80f,.45f,-dot(g.th,pel.y));g.lap=mix(-.02f,.045f+.080f*bw,g.sit)*H;}
            const V eye=hd.out(V{e*.0315f*w.gap,.004f,-.0745f}*hs);gaze[i]=unit(hd.in(hd.o+s.look-eye));gaze[i].x=std::clamp(gaze[i].x,-.55f,.55f);gaze[i].y=std::clamp(gaze[i].y,-.35f,.3f);gaze[i]=unit(gaze[i]);}
        if(w.coat>0&&std::max(lg[0].sit,lg[1].sit)>.75f&&s.hips.y<.42f*H){w.coat=0;w.vest=true;}      // seated people have taken the coat off
        ct.H=H;ct.k=k;ct.arm=.012f*k;for(int i=0;i<2;++i)ct.sh[i]=sh[i],ct.el[i]=el[i],ct.wr[i]=wr[i];
        ct.fresh=fresh;if(w.coat>0){Tailor& c=ct;c.pel=pel;c.che=che;c.H=H;c.k=k;c.fresh=fresh;c.plain=fresh&&rnd(int(w.seed),133)<.83f;c.w1=6.283f*rnd(int(w.seed),134);c.w2=6.283f*rnd(int(w.seed),135);c.front=w.front;c.easy=(.0085f+.0060f*w.loose)*k+w.thick;c.arm=(.0050f+.0045f*w.loose)*k+.5f*w.thick;c.cuff=(w.sleeve*.318f-.170f)*H;for(int i=0;i<2;++i){c.sh[i]=sh[i];c.el[i]=el[i];c.wr[i]=wr[i];c.end[i]=w.coat<.5f?mix(hip[i],kn[i],2*w.coat):mix(kn[i],an[i],2*w.coat-1);}c.low=(c.end[0].y+c.end[1].y)*.5f;c.wide=(.061f+.012f*sat(w.coat*1.5f))*H-.5f*narrow;for(int i=0;i<2;++i)c.drop[i]=V{hip[i].x,c.low-.030f*H,hip[i].z}+pel.x*((i?-1.f:1.f)*(.004f+.012f*w.coat)*H);}
        ball[0]={hd.o,.205f*hs+(w.hair==Long?.10f:0)};for(int i=0;i<2;++i)ball[1+i]={hand[i].out({0,.085f*k,.02f*k}),.145f*k},ball[5+i]={foot[i].out({0,.05f*k,-.02f*k}),.19f*k};
        auto wrap=[](std::initializer_list<V> q,float r){V m;for(V v:q)m=m+v*(1.f/q.size());float R=0;for(V v:q)R=std::max(R,len(v-m));return Ball{m,R+r};};ball[3]=wrap({sh[0],sh[1],el[0],el[1],wr[0],wr[1],pel.o,neck},.20f*k*bw);if(w.apron)ball[3]=wrap({sh[0],sh[1],el[0],el[1],wr[0],wr[1],pel.o,neck,kn[0],kn[1]},.20f*k*bw);if(w.coat>0)ball[3]=wrap({sh[0],sh[1],el[0],el[1],wr[0],wr[1],pel.o,neck,ct.end[0],ct.end[1]},.23f*k*bw);ball[4]=wrap({hip[0],hip[1],kn[0],kn[1],an[0],an[1],pel.o},.20f*k*bw);
        lo={1e9f,1e9f,1e9f};hi=lo*-1.f;for(const Ball& b:ball){lo={std::min(lo.x,b.c.x-b.r),std::min(lo.y,b.c.y-b.r),std::min(lo.z,b.c.z-b.r)};hi={std::max(hi.x,b.c.x+b.r),std::max(hi.y,b.c.y+b.r),std::max(hi.z,b.c.z+b.r)};}
        if(whole>0)buttons();
    }
    void buttons(){btns=0;
        if(w.cut<2&&!w.scarf)for(int i=0;i<6;++i){const V from=che.out({0,.065f*H-.052f*H*i,-.25f}),to_=che.z;float t=0;for(int j=0;j<50;++j){const float d=top(from+to_*t,.001f);t+=d;if(d<.0005f)break;}if(t<.3f)btn[btns++]=from+to_*t;}
    }
    // Fingers close joint by joint until they touch what is held. Hands that hold nothing hang a little curled, the little finger most.
    void fingers(int i){
        const HandPose& h=s.hand[i];const Frame& f=hand[i];const float u=k*mix(1.02f,.94f,(w.shape+1)/2);static const float X[4]={.0285f,.0085f,-.0115f,-.0300f},Y[4]={.090f,.094f,.089f,.079f},A[4]={.042f,.047f,.043f,.033f},B[4]={.025f,.029f,.027f,.020f},C[4]={.021f,.022f,.022f,.019f};
        auto hit=[&](V a,V b,float r){if(!h.grip.on)return false;for(int j=1;j<=4;++j){const V p=mix(a,b,j*.25f);if(bone(p,h.grip.a,h.grip.b,h.grip.r,h.grip.r)<r*.86f)return true;}return false;};
        for(int g=0;g<5;++g){const bool thumb=g==4;V at=thumb?f.out(V{.021f,.022f,.010f}*u):f.out(V{X[g],Y[g],0}*u);fj[i][g][0]=at;const float r=thumb?.0100f*u:.0080f*u;float a=thumb?(h.grip.on?-.55f:-.25f):-.12f;const float side=thumb?0:(1.5f-g)*h.spread;
            for(int j=0;j<3;++j){const float l=(thumb?(j==0?.046f:j==1?.034f:.027f):j==0?A[g]:j==1?B[g]:C[g])*u,most=thumb?(j==0?1.25f:.95f):j==0?1.45f:j==1?1.75f:1.0f;const float give=h.grip.on?most:h.point&&g==0?.05f:h.curl*(thumb?.45f:.80f+.17f*g+.22f*(rnd(int(w.seed),g,i)-.5f))*(j==0?.55f:j==1?1.0f:.55f);
                auto dir=[&](float q){return thumb&&h.grip.on?unit(f.z*same::cos(q)+f.y*same::sin(q)+f.x*(.42f-.12f*j)):thumb?unit(f.x*(same::cos(q)*(fresh&&!h.point?.40f:.80f))+f.z*same::sin(q)+f.y*((fresh&&!h.point?.95f:.62f)+.1f*j)):unit(f.y*same::cos(q)+f.z*same::sin(q)+f.x*(side*same::cos(q)));};const float back=thumb&&j&&h.grip.on?.75f:0;a-=back;const float a0=a;if(!h.grip.on)while(a-a0<give+back)a+=.03f;else{const float most_=give+back;while(a-a0+.12f<most_&&!hit(at,at+dir(a+.12f)*l,r)&&!hit(at,at+dir(a+.06f)*l,r))a+=.12f;while(a-a0<most_&&!hit(at,at+dir(a)*l,r))a+=.03f;}at=at+dir(a)*l;fj[i][g][j+1]=at;a+=.02f;}}
    }
    // ---- the field ---------------------------------------------------------------------------------------------------------------
    float torso(V p)const{                                                         // the body under the cloth
        const V a=pel.in(p),b=mid.in(p),c=che.in(p);const float f=(w.shape+1)/2,fat=w.build*w.build;
        float d=egg(a-V{0,-.004f*H,.004f*H},V{mix(.093f,.106f,f)*bw,.066f,mix(.066f,.070f,f)*bw}*H);d=smin(d,egg(b-V{0,0,-.010f*H*fat},V{mix(.079f,.070f,f)*bw,.080f,(.055f+.030f*fat)*bw}*H),.055f*H);
        d=smin(d,egg(c,V{(mix(.095f,.085f,f)-slim)*mix(1,bw,.6f),.112f,mix(.066f,.060f,f)*mix(1,bw,.6f)}*H),.050f*H);const V m{std::abs(c.x),c.y,c.z};if(w.age>14&&f>.5f)d=smin(d,egg(m-V{.043f,.020f,-.048f}*H,V{.036f,.036f,.030f}*(H*mix(.7f,1.15f,w.build+.3f))),.022f*H);if(c.z>0)d=smin(d,egg(m-V{.047f,.040f,.043f}*H,V{.026f,.044f,.0185f}*H),.012f*H)+.0055f*k*same::exp(-same::pow(c.x/(.013f*H),2.f))*ease(0,.03f*H,c.z);
        d=smin(d,bone(p,mix(sh[0],che.o,.10f),mix(sh[1],che.o,.10f),.031f*H,.031f*H),.045f*H);return smin(d,bone(m,V{0,.128f,.012f}*H,V{.075f,.098f,.006f}*H,.026f*H,.024f*H),.03f*H);}
    Bone upper(int i,float e=0)const{const float m=(1-13*slim)*mix(.94f,1.12f,w.build)*mix(1.05f,.92f,(w.shape+1)/2);return {sh[i],el[i],.0278f*H*m+e,.0215f*H*m+e};}
    Bone fore(int i,float e=0)const{const float m=mix(.95f,1.08f,w.build);return {el[i],wr[i],.0215f*H*m+e,.0143f*H+.62f*e};}      // sleeves narrow towards the wrist
    // Cloth lies in folds where a joint squeezes it, hangs from what carries it, and is pulled smooth where it is stretched.
    float folds(V p,V a,V b,float at,float squeeze,V inner,float width,float px)const{
        const V d=unit(b-a);const float along=dot(p-a,d);const V q=p-a-d*along;const float in=dot(unit(q),inner),s_=(along-at)/(.075f*k);float f=0;
        if(squeeze>.12f){const float g=same::exp(-s_*s_)*squeeze*(.55f+.45f*in),L=.029f*k;f+=.0074f*g*keep(L,px)*same::sin(along/L*3.1f+2.2f*noise(p*28.f)+1.6f*std::abs(in));}
        const V r{dot(p,d)*7,dot(p,inner)*26,dot(p,cross(d,inner))*26};const float ridge=1-std::abs(2*noise(r+V{float(w.seed%17),0,0})-1);return (f+(ridge*ridge-.42f)*.0062f*width*keep(.03f,px))*(.55f+.9f*w.loose);}
    // Trousers: long folds along each bone, small ones only in the hollow of the knee; on a level thigh the cloth lies flat on top and tight over the knee.
    float legFolds(V p,int i,float easy,float px)const{const Leg& g=lg[i];const V a=p-hip[i],b=p-kn[i];const float way=dot(b,g.round),shin=ease(-.03f*k,.03f*k,way),in=dot(b,g.inner)/std::max(1e-6f,len(b)),bent=sat(knee[i]/1.5f);float f=0;
        if(bent>.12f){const float s_=len(b)/(.075f*k),L=.029f*k;f=.0064f*same::exp(-s_*s_)*bent*ease(.55f,.95f,in)*keep(L,px)*same::sin(way/L*3.1f+1.5f*noise(b*20.f));}
        const float id=float(w.seed%17),r1=1-std::abs(2*noise(V{dot(a,g.th)*4+id,dot(a,g.tx)*22,dot(a,g.ty)*22})-1),r2=1-std::abs(2*noise(V{dot(b,g.ca)*4+id,dot(b,g.cx)*22,dot(b,g.cy)*22+5})-1);
        const V q=a-g.th*dot(a,g.th);const float top_=g.sit*ease(-.1f,.6f,dot(q,g.up)/std::max(1e-6f,len(q)));f+=mix((r1*r1-.42f)*(1-.8f*top_),(r2*r2-.42f)*(1-.35f*g.sit),shin)*.0065f*keep(.03f,px);
        return f*(.55f+.9f*w.loose)-.25f*easy*g.sit*ease(.6f,-.7f,in)*same::exp(-dot(b,b)/(.0100f*k*k));}
    // The shirt's hem on the lap: a thin cloth on the thigh. below: how far the trousers must stay under it.
    float lapOf(V p,float& below)const{float d=1e9f;if(newLook()){float on=1e9f;for(int i=0;i<2;++i){const Leg& g=lg[i];if(g.sit<=0)continue;const V q=p-hip[i];if(on>1e8f)on=legs(p,.004f)-.0062f*k;d=std::min(d,smax(std::max(on,bone(p,hip[i],kn[i],.075f*H,.065f*H)),-lapEdge(g,q,H),.003f));}return d;}const float easy=(.0055f+.008f*w.loose)*k,m=mix(.92f,1.16f,w.build);for(int i=0;i<2;++i){const Leg& g=lg[i];if(g.sit<=0)continue;const V q=p-hip[i];const float r=bone(p,hip[i],kn[i],.048f*H*m+easy,.0305f*H*m+easy)-.004f*k,edge=lapEdge(g,q,H);d=std::min(d,smax(r,-edge,.003f));below=std::max(below,std::min(r+.005f*k,edge));}return d;}
    static float lapEdge(const Leg& g,V q,float H){return std::min(g.lap-dot(q,g.th)+.004f*same::sin(dot(q,g.tx)*24.f),dot(q,g.up)+.015f*H);}
    // The shirt below the ribs: it hangs, it does not follow the body.
    V hangC()const{return V{0,mix(-.030f,-.058f,waist),.005f}*H;}
    float hangTop()const{return mix(.040f,-.010f,waist);}                          // the same for the rods of the simple form
    V hangR()const{const float f=(w.shape+1)/2;return V{(mix(.097f,.106f,f)-.7f*slim)*bw,mix(.112f,.082f,waist),mix(.070f,.073f,f)*bw}*H;}
    // Radius of the thighs as the shirt lies over them; 0 for somebody who sits: there the cloth ends in the lap.
    float hipR()const{const float in_=std::max(lg[0].sit,lg[1].sit);return in_>=1?0.f:(w.skirt?.062f*H+.006f*k:.048f*H*mix(.92f,1.16f,w.build)+.003f*k)-.030f*H*in_;}
    float draped(V p)const{const float d=smin(torso(p),egg(pel.in(p)-hangC(),hangR()),.012f*H),r=hipR();if(r<=0)return d;float q[2];for(int i=0;i<2;++i)q[i]=bone(p,hip[i],mix(hip[i],kn[i],.45f),r,r*.96f);return smin(d,smin(q[0],q[1],(w.skirt?.16f:.012f)*H),.030f*H);}
    // A coat without a belt falls straight from the chest to below the hips, it does not follow the waist: one rod on each side. from, to: their ends in the frames of chest and hips; r: their radii.
    struct Fall {V from,to;float r0,r1;};
    // Where the coat is drawn in, between the two ends of a Fall: place and radius. Only asked with waist > 0.
    V fallMid(V a,V b,float r0,float r1,float& r)const{const V m=mix(a,b,.52f),o=mid.o-m;r=mix(r0,r1,.52f)-.006f*H*waist;return m+mid.x*(dot(o,mid.x)*std::min(1.f,.55f*waist));}
    Fall fall(float e)const{const float f=(w.shape+1)/2,s=e>0?1.f:-1.f,c=(mix(.091f,.083f,f)-slim)*mix(1,bw,.6f)*H,h=(mix(.094f,.101f,f)-.7f*slim)*bw*H,rc=mix(.064f,.060f,f)*mix(1,bw,.6f)*H,rh=mix(.069f,.070f,f)*bw*H;return {V{s*(c-rc),-.020f*H,.002f*H},V{s*std::max(.002f*H,h-rh),-.075f*H,.004f*H},rc,rh};}
    // Half width of the apron at height y above the hips: today a step, new a slope.
    static float apronWide(bool fresh,float y,float H){return (fresh?mix(.098f,.062f,ease(.01f*H,.13f*H,y)):y>.07f*H?.062f:.098f)*H;}
    V apronHue()const{if(!fresh)return V{.20f,.17f,.13f};const float c=rnd(int(w.seed),136);return c<.4f?V{.33f,.29f,.225f}:c<.7f?V{.105f,.125f,.155f}:V{.19f,.135f,.09f};}
    float apronDirt(V p)const{const V a=pel.in(p);float d=0;for(float e:{1.f,-1.f}){const V q=V{a.x-e*.055f*H,(a.y-.005f*H)*.7f,0}*(1/(.040f*H));d=std::max(d,same::exp(-dot(q,q)));}return d*ease(.30f,.72f,.55f*noise(p*27.f)+.30f*noise(p*61.f)+.15f*noise(p*140.f))*(.25f+.6f*w.wear);}
    float apronFall(V p)const{float q[2];for(int i=0;i<2;++i)q[i]=smin(bone(p,hip[i],kn[i],.052f*H,.040f*H),bone(p,kn[i],mix(kn[i],an[i],.45f),.040f*H,.044f*H),.03f*H);return std::min(smin(q[0],q[1],.16f*H),legs(p,.03f))-.010f*k;}      // the apron below the waist: one cloth over both thighs
    float topRaw(V p,float px,float* arm=nullptr)const{
        const float easy=(.0075f+.007f*w.loose)*k,full=.318f*H,cut=w.sleeve*full,l1=.170f*H,fine=keep(.03f,px);const float body=draped(p)-easy;float raw[2],g[2],over[2],least=body;
        for(int i=0;i<2;++i){float t;const Bone u=upper(i,easy*.95f);float e=bone(p,u,t);g[i]=t*l1;
            if(cut>l1*1.02f){const Bone f=fore(i,easy*.8f);float t2;const float e2=bone(p,f,t2);if(e2<e)g[i]=l1+t2*.148f*H;const V h=p-el[i];const float end=dot(h,unit(wr[i]-el[i]))-(cut-l1),up=std::min(end,.020f*H-dot(h,unit(sh[i]-el[i])));over[i]=e<e2?up:end;raw[i]=smin(smax(e,up,.004f),smax(e2,end,.004f),.022f*H);}else{over[i]=dot(p-sh[i],unit(el[i]-sh[i]))-cut;e-=.010f*k*ease(.3f,1.f,g[i]/std::max(.01f,cut));raw[i]=smax(e,over[i],.004f);}
            least=std::min(least,raw[i]);}
        if(least>.045f){if(arm&&raw[0]<body)*arm=1;if(arm&&raw[1]<std::min(raw[0],body))*arm=2;return least-.032f;}          // whole and far away: a safe lower bound
        auto near_=[&](float e){return 1-ease(.022f,.045f,e);};float d=body;
        if(const float on=fine*near_(body);on>0){const V a=mid.in(p);const float ang=same::atan2(a.x,-a.z),low=ease(.10f*H,-.10f*H,a.y);d-=(.0040f*low*same::sin(ang*9+3*noise({ang*2,a.y*6,3.f}))*(.3f+w.loose)+.0052f*sat(std::abs(s.lean-s.tilt)*1.6f)*same::exp(-a.y*a.y/(.0022f*H))*same::sin(a.y/(.0065f*H)+2*same::cos(ang)))*on;d-=folds(p,pel.o,che.o,.08f*H,0,mid.z*-1.f,.75f,px)*near_(body);}
        for(int i=0;i<2;++i){float e=raw[i];const float on=near_(e);if(on>0){if(cut>l1*1.02f)e-=.0016f*ease(-.052f*k,-.048f*k,over[i])*on;if(fine>0){const V in=unit(unit(sh[i]-el[i])+unit(wr[i]-el[i]));e-=folds(p,sh[i],el[i],l1,sat(bend[i]/1.7f),in,1,px)*on*(colours()&&cut<full*.8f?ease(-.006f*k,-.060f*k,over[i]):1.f);}
                if(cut>l1*1.02f&&cut<full*.8f)e-=.0045f*ease(.045f*k,.01f*k,std::abs(g[i]-cut+.02f*k))*on;}                      // sleeve turned up
            if(arm&&e<d)*arm=float(i+1);d=smin(d,e,.028f*H);}
        return d;}
    // Where clothes end. c: in the frame of the chest, a: of the pelvis. Used by this form and by the simple one (crowd.hpp), so both levels agree.
    static float neckline(V c,float H,int cut){const float deep=cut==2?.030f:.012f;return bone(c,V{0,.170f*H,.020f*H},V{0,(.118f-deep*.4f)*H,-(.030f+deep)*H},.044f*H,cut==2?.034f*H:.040f*H);}
    static constexpr float shirtEnd=-.080f,vestEnd=-.030f;                          // below the pelvis' middle, shares of the height
    static float vestHole(V c,float H,float k){const V m{std::abs(c.x),c.y,c.z};float v=std::min(bone(m,V{.128f,.070f,0}*H,V{.132f,-.01f,0}*H,.052f*H,.040f*H),bone(c,V{0,.17f,0}*H,V{0,-.02f,-.09f}*H,.055f*H,.012f*H));if(c.z<0)v=std::min(v,m.x-.0045f*k-.03f*std::max(0.f,-c.y));return v;}      // below 0: no cloth
    float opening(V p)const{return neckline(che.in(p),H,w.cut);}
    float top(V p,float px)const{float d=topRaw(p,px);if(d>.045f)return d;const V a=pel.in(p);d=smax(d,-.052f*H-a.y+.006f*same::sin(a.x*22),.005f);const float o=opening(p);if(d<.03f)d-=.0028f*k*(1-ease(.010f*k,.014f*k,std::abs(o-.012f*k)))*keep(.02f,px);return smax(d,-o,.004f);}
    float legs(V p,float px,bool bare=false)const{
        const float easy=bare?0:(w.skirt?.010f:.0055f+.008f*w.loose)*k,m=mix(.92f,1.16f,w.build);const V a=pel.in(p);float d=egg(a-V{0,-.012f*H,.004f*H},V{mix(.093f,.107f,(w.shape+1)/2)*bw,.068f,.065f*bw}*H)-easy;float part[2];
        for(int i=0;i<2;++i){float t;const Bone u{hip[i],kn[i],.048f*H*m+easy,.0305f*H*m+easy},f{kn[i],an[i]+(an[i]-kn[i])*.02f,.0300f*H*m+easy*1.2f,(bare||w.skirt?.0185f:cuffR)*H+easy*1.1f};const float e0=bone(p,u,t);float t2;float e=smin(e0,bone(p,f,t2),.020f*H);const float on=1-ease(.022f,.045f,e);
            const V calf=mix(kn[i],an[i],.30f)-unit(cross(unit(an[i]-kn[i]),foot[i].x))*(-.010f*H);if(bare||w.skirt)e=smin(e,egg(foot[i].in(p)-foot[i].in(calf),V{.024f,.055f,.024f}*H),.02f*H);
            if(!bare&&!w.skirt){const V d1=unit(an[i]-kn[i]);const float over=dot(p-an[i],d1)+.004f*k;e=smax(e,over,.004f);if(on>0&&keep(.03f,px)>0){e-=legFolds(p,i,easy,px)*(1.15f*on);const float low=same::exp(-std::max(0.f,-over)/(.05f*k));e-=.0046f*low*same::sin(over/(.0085f*k)+2.5f*noise(p*20.f))*keep(.02f,px)*(.4f+w.loose)*on;}}part[i]=e;}
        float free_=1;for(int i=0;i<2;++i)free_=std::min(free_,1-lg[i].sit*ease(.02f*H,.06f*H,dot(p-hip[i],lg[i].th)));      // a raised thigh is not under the shirt's waist
        return smin(smin(part[0],part[1],.012f*H),d,.05f*H)+(bare?0:tucked(a.y)*(w.skirt?1:free_));}      // union of parts that are all exact near the surface
    // Above its hem the shirt lies over trousers and skirt. A thigh lifted forward comes out from under it: metres the legs may stand proud, 0 upright, any amount when sitting.
    float proud()const{const float f=std::min(dot(unit(hip[0]-kn[0]),pel.y),dot(unit(hip[1]-kn[1]),pel.y)),e=ease(.86f,.66f,f);return .15f*e/(1.0001f-e);}
    float tucked(float y)const{return .014f*k*ease(shirtEnd*H-.004f*H,shirtEnd*H+.020f*H,y);}      // under the shirt trousers lie flat; y in the pelvis' frame
    float skirt(V p,float px)const{                                                // both legs under one cloth
        const float hem=.62f;float d=egg(pel.in(p)-V{0,-.004f*H,0},V{.104f*bw,.064f,.076f*bw}*H)-.010f*k;float q[2];V low=mix(mix(kn[0],an[0],hem),mix(kn[1],an[1],hem),.5f);for(int i=0;i<2;++i){const V e=mix(kn[i],an[i],hem+.05f);q[i]=smin(bone(p,hip[i],kn[i],.062f*H-tuck-.6f*(tuck>0?narrow:0),.060f*H-tuck),bone(p,kn[i],e,.060f*H-tuck,.070f*H-tuck),.05f*H);}
        d=smin(d,smin(q[0],q[1],.16f*H),.06f*H);if(d>=.034f)d-=.024f;else if(keep(.05f,px)>0){const V a=p-low;const float ang=same::atan2(dot(a,pel.x),dot(a,pel.z)),fall=ease(pel.o.y,low.y,p.y);d-=(.013f*fall*same::sin(ang*11+4*noise({ang*1.5f,p.y*3,5}))+.004f*(noise(p*18.f)-.5f))*keep(.05f,px);}return smax(d+tucked(pel.in(p).y),low.y-p.y,.004f);}
    float palm(V p,int i,float px,float* nail)const{                               // hand with five fingers
        const Frame& f=hand[i];const float u=k*mix(1.02f,.94f,(w.shape+1)/2);const V q=f.in(p)*(1/u);float d=1e9f;for(int g=0;g<4;++g){const V b=f.in(fj[i][g][0])*(1/u);d=smin(d,bone(q,{b.x*.52f,.004f,0},b,.0125f,.0098f),.010f);}
        d=smin(d,egg(q-V{.019f,.036f,.009f},{.0135f,.027f,.0125f}),.014f);d=smin(d,egg(q-V{-.021f,.034f,.006f},{.0105f,.028f,.0105f}),.012f);if(keep(.012f,px)<=0){for(int g=0;g<5;++g){d=std::min(d,bone(q,f.in(fj[i][g][0])*(1/u),f.in(fj[i][g][2])*(1/u),.0085f,.0075f));d=std::min(d,bone(q,f.in(fj[i][g][2])*(1/u),f.in(fj[i][g][3])*(1/u),.0075f,.0066f));}return d*u;}
        for(int g=0;g<5;++g){static const float R[5]={.0088f,.0091f,.0086f,.0076f,.0108f};const V a=f.in(fj[i][g][0])*(1/u),b=f.in(fj[i][g][1])*(1/u),c=f.in(fj[i][g][2])*(1/u),e=f.in(fj[i][g][3])*(1/u);const float r=R[g];float t;float h=bone(q,Bone{a,b,r*1.04f,r*.93f},t);h=smin(h,bone(q,Bone{b,c,r*.95f,r*.86f},t),.0035f);h=smin(h,bone(q,Bone{c,e-unit(e-c)*(r*.5f),r*.87f,r*.74f},t),.003f);
            h=smin(h,len(q-b)-r*1.03f,.003f);d=smin(d,h,g==4?.013f:.0055f);if(nail&&keep(.006f,px)>0){const V dn=unit(e-c),z0=g==4?unit(V{.35f,-.1f,-1}):V{0,0,-1},back=unit(z0-dn*dot(z0,dn)),mid_=e-dn*(r*.55f)+back*(r*.66f),sd=cross(dn,back),v=q-mid_;*nail=std::min(*nail,egg({dot(v,sd),dot(v,dn),dot(v,back)},{r*.58f,r*.80f,r*.17f})*u);}}
        return d*u;}
    // The face, in head metres: x to the right, y up, f forward. Zero lies between the ears.
    static float lens(float x,float y,float half,float rise){const float R=(half*half+rise*rise)/(2*rise),dd=R-rise;y=std::abs(y);x=std::abs(x);return x<half?std::hypot(x,y+dd)-R:std::hypot(x-half,y);}
    // Brows lie on the skin: a thin arch of short hairs that thins out towards the temple. Signed distance across the skin, in head metres.
    static float browFoot(const Who& w){return mix(.0225f,.0275f,w.young());}static float browArch(const Who& w){return mix(.0085f,.0042f,w.young());}
    float brow_(V q)const{const float ax=std::abs(q.x),u=(ax-.0125f*w.gap)/(.0285f*w.gap),t=sat(u),y=browFoot(w)+.0025f*s.smile+(browArch(w)+.004f*w.slant)*same::sin(t*2.35f)*(1-.12f*t);const float half=mix(.0036f,.0010f,t*t)*mix(.8f,1.15f,w.brow-.5f>0?sat(w.brow-.5f):0)*mix(1.f,.55f,w.young());return std::hypot(std::max(0.f,std::abs(u-.5f)-.5f)*.0285f,q.y-y)-half;}
    float mouth(float x)const{return -.0640f+(.0045f*s.smile)*(x*x)/(.0225f*.0225f);}
    float skull(V q,float px)const{
        const V m{std::abs(q.x),q.y,q.z};const float old=ease(38,78,w.age),kid=w.young(),fat=w.build;
        float d=egg(q-V{0,.034f,.012f},{.0745f,.0900f,.0955f});d=smin(d,egg(q-V{0,-.030f,-.026f},{.0565f*mix(1,w.jaw,.5f)+.006f*fat,.0790f,.0610f}),.035f);
        d=smin(d,bone(m,{.0475f*w.jaw+.004f*fat,-.052f,-.006f},{.012f,-.0985f-.004f*(w.chin-1)*10*.1f,-.068f},.0165f,.0150f),.032f);d=smin(d,egg(q-V{0,-.0985f,-.0720f-.004f*(w.chin-1)*5*.2f},{.0165f*w.jaw,.0140f,.0140f}),.018f);      // jaw, chin
        d=smin(d,egg(m-V{.0430f,-.0200f,-.0625f},V{.0190f,.0150f+.006f*fat+.005f*kid,.0150f}*mix(1,w.cheek,.6f)),.030f);d=smin(d,bone(m,{.010f,.0240f,-.0860f},{.045f,.0215f,-.0690f},.0072f*w.brow,.0060f*w.brow),.016f);   // cheeks, brows
        if(kid<1)d=smax(d,-(egg(m-V{.052f,-.050f,-.078f},{.012f,.022f,.010f})+.0035f+.004f*(fat+kid)),.028f);                // hollow of the cheek
        d=smax(d,-egg(m-V{.0315f*w.gap,.0035f,-.0990f},{.0185f,.0125f,.0165f}),.014f);                                      // eye sockets
        if(keep(.02f,px)<=0)return smin(d,bone(q,{0,.012f,-.083f},{0,-.030f,-.107f*mix(1,w.noseL,.25f)},.006f,.0095f),.008f);
        const float nl=.0220f*w.noseL,tip=-.0855f-nl;d=smin(d,bone(q,{0,.0140f,-.0835f},{0,-.0225f,tip+.0040f},.0052f,.0072f),.0095f);d=smin(d,len(q-V{.0006f*w.crook,-.0295f,tip+.0015f})-.0088f*mix(1,w.noseW,.5f),.007f);d=smin(d,egg(m-V{.0122f*w.noseW,-.0345f,tip+.0165f},{.0066f*w.noseW,.0070f,.0098f}),.0055f);
        d=smax(d,-egg(m-V{.0062f*w.noseW,-.0415f,tip+.0100f},{.0031f*w.noseW,.0050f,.0044f}),.0025f);                       // nostrils
        d=smin(d,egg(q-V{0,-.0630f,-.0800f},{.0270f,.0200f,.0140f}),.014f);const float y=mouth(q.x),open=.0050f*s.talk,fl=w.lip;      // the round of the teeth, lips on it
        d=smax(d,-bone(q,{0,-.0430f,tip+.0090f},{0,-.0545f,-.0990f},.0016f,.0020f),.0035f);
        d=smin(d,bone(m,{.0035f,y+.0040f*fl,-.0948f},{.0205f,y+.0008f,-.0838f},.0034f*fl,.0014f),.0040f);d=smin(d,bone(m,{0,y-.0052f*fl-open,-.0935f},{.0185f,y-.0010f-open*.4f,-.0835f},.0046f*fl,.0014f),.0042f);
        d=smax(d,-egg({q.x,q.y-y+open*.4f,q.z+.0960f},{.0218f,.0008f+open*.75f,.0120f}),.0020f);
        const V e=m-V{.0315f*w.gap,.0040f,-.0745f};const float sl=e.y-e.x*(w.slant+.05f),R=.0122f,wide=.0150f,hi_=(.0066f*w.eye-.0014f*old)*(1-.93f*s.blink)*(1-.18f*s.smile),half=lens(e.x-.0004f,sl+.0004f,wide,hi_);      // lids: a skin over the eyeball with an almond opening
        float lid=len(e)-(R+.0021f);lid=smax(lid,-half,.0014f);d=smin(d,smax(lid,-e.z*-1.f-.004f,.004f),.0055f);d=smax(d,-(len(e)-(R+.0004f)),.0008f);
        if(sl>0)d-=.0008f*keep(.004f,px)*(1-ease(.0012f,.0030f,std::abs(len(V{e.x*.8f,sl,0})-.0098f)))*ease(-.002f,.002f,sl)*(-1.f);                       // crease of the upper lid
        if(old>0||s.smile>.3f){const float g=std::max(old,.5f*s.smile);d+=.0017f*g*same::exp(-same::pow(bone(m,{.0175f*w.noseW,-.032f,-.090f},{.0310f,-.066f,-.0740f},0,0)/.0032f,2.f));d-=.0016f*old*same::exp(-same::pow(bone(m,{.022f,-.0125f,-.0850f},{.042f,-.0130f,-.0745f},0,0)/.0045f,2.f));}
        return d;}
    float ears(V q)const{const V c{.0745f,-.002f,.010f};V e{std::abs(q.x)-c.x,q.y-c.y,q.z-c.z};const float a=e.x*.960f-e.z*.280f,b=e.x*.280f+e.z*.960f,y=(e.y+b*.18f)/w.ear,z=b/w.ear;       // stands off the head a little, open to the front
        const float r=std::hypot(y/.0290f,z/.0170f),rim=std::hypot((r-1)*.0185f,a-.0030f)-.0030f;float d=smax(egg({a,y,z},{.0052f,.0290f,.0172f}),-egg({a-.0068f,y-.002f,z+.001f},{.0062f,.0205f,.0112f}),.002f);d=smin(d,rim+ease(-.012f,-.026f,y)*.0045f,.0025f);d=smin(d,egg({a-.001f,y+.0255f,z+.004f},{.0042f,.0078f,.0068f}),.004f);return smin(d,egg({a-.0025f,y+.003f,z+.0125f},{.0028f,.0052f,.0036f}),.003f);}
    static float hairline(const Who& w,float x,float f){return mix(mix(-.058f,.010f,ease(-.070f,-.018f,f)),.066f+.026f*w.recede*(1-ease(0,.02f,std::abs(std::abs(x)-.03f))*.5f),ease(.022f,.074f,f));}
    static float bare(const Who& w,float y,float f){return w.recede>.55f?ease(.045f,.095f,y+.40f*std::max(f,-.02f)):0;}      // f forward
    float locks(V q,float px,float face)const{                                                // hair with its line, parted, in strands
        if(w.hair==Shaved&&w.beard<=0&&!w.cap)return 1e9f;const float f=-q.z,line=mix(mix(-.058f,.010f,ease(-.070f,-.018f,f)),.066f+.026f*w.recede*(1-ease(0,.02f,std::abs(std::abs(q.x)-.03f))*.5f),ease(.022f,.074f,f));const float az=same::atan2(q.x,q.z);float d=1e9f;const float shell=egg(q-V{0,.034f,.012f},{.0745f,.0900f,.0955f});if(w.hair<Bob&&w.beard<=0){const float th=w.hair==Curly?.055f:.018f;if(shell>th+.012f)return shell-th;if(q.y<line-.040f)return (line-q.y)*.7f-.020f;}
        if(w.hair!=Shaved){const float th=w.hair==Short?.0075f:w.hair==Curly?.030f:w.hair==Bob?.017f:w.hair==Long?.015f:.0095f;const float cap_=shell;const float clump=noise({az*9,q.y*(w.hair==Curly?60:16),float(w.seed%29)})-.5f,fine=noise({q.x*320,q.y*(w.hair==Curly?320:36),q.z*320})-.5f;
            const float bald=bare(w,q.y,f);const float root=ease(-.002f,.020f,q.y-line);d=cap_-th*(1-bald)*mix(.12f,1.f,root)-(w.hair==Curly?.011f:.0050f)*clump*keep(.02f,px)-(w.hair==Curly?.0045f:.0011f)*fine*keep(.004f,px);d=smax(d,(line-q.y+.009f*(noise({az*55,q.y*20,2})-.5f)+.006f*(noise({az*19,3,2})-.5f))*.7f,w.hair==Curly?.018f:.006f);if(bald>.9f)d=std::max(d,.004f);
            const V m{std::abs(q.x),q.y,q.z};auto strand=[&](float e){const float wave=az*13+1.4f*same::sin(q.y*24+az*2);return e-.0060f*(noise({wave,q.y*5,7})-.5f)*keep(.012f,px)-.0022f*(noise({wave*5,q.y*7,3})-.5f)*keep(.005f,px);};
            if(w.hair==Bob)d=smin(d,strand(smax(bone(m,{.066f,.02f,.018f},{.068f,-.075f,.022f},.022f,.020f),-(q.z+.030f),.012f)),.02f),d=smin(d,strand(egg(q-V{0,-.030f,.062f},{.070f,.065f,.036f})),.02f);
            if(w.hair==Long)d=smin(d,strand(bone({q.x*.62f,q.y,q.z},{0,.0f,.060f},{0,-.190f,.070f},.046f,.030f)),.03f),d=smin(d,strand(bone(m,{.066f,.02f,.018f},{.060f,-.12f,.030f},.020f,.014f)),.02f);
            if(w.hair==Bun)d=smin(d,egg(q-V{0,.055f,.122f},{.034f,.031f,.030f})-.002f*same::sin(az*3+30*same::atan2(q.x,q.y-.055f)*.3f)*keep(.01f,px),.008f);}
        if(w.beard>0&&keep(.012f,px)>0&&face<.05f&&q.y<(newLook()?(w.cap?.050f:.022f):0.f)){const bool jaw_=newLook();const V m{std::abs(q.x),q.y,q.z};const float side=jaw_?ease(.036f,.020f,f)*ease(.046f,.056f,m.x):0.f;float edge=ease(-.030f,-.066f,q.y+.022f*ease(.050f,.015f,m.x)+.010f*(noise({q.x*90,q.y*90,5})-.5f));if(jaw_)edge=std::max(edge,side*.30f)*mix(.30f,1.f,ease(.004f,.044f,f));const float tuft=noise({q.x*130,q.y*45,q.z*130});float b=face-(.0008f+(.0030f+.0100f*w.beard)*edge*(.65f+.7f*tuft))-.0018f*(noise({q.x*520,q.y*120,q.z*520})-.5f)*keep(.003f,px);const float lips=egg({q.x,q.y+.0650f,0},{.0245f,.0098f*w.lip,1});b=smax(b,-lips,.003f);const float up=mix(-.048f,-.036f,ease(.03f,.06f,m.x))+side*(w.cap?.078f:.050f);b=smax(b,(q.y-up)*.8f,.004f);if(jaw_)b=smax(b,(.004f-f+std::max(-.036f-q.y,0.f)*.42f+(noise({q.y*85.f,q.z*60.f,8.f})-.5f)*.009f)*.8f,.004f);else b=smax(b,.004f-f,.006f);b=smax(b,-(std::hypot(m.x,(q.y+.033f)*1.15f)-.0195f),.004f);b=smax(b,(-.118f-q.y+(noise({q.x*70,2,q.z*70})-.5f)*.012f)*.8f,.006f);d=std::min(d,b);}
        return d;}
    float cap_(V q)const{const float a=smax(egg(q-V{0,.036f,.010f},{.0835f,.1000f,.1045f}),.050f-q.y+q.z*-.06f,.006f);return std::min(a,smax(egg(q-V{0,.049f,-.075f},{.066f,.0052f,.070f}),q.z+.045f,.003f));}
    float shoe(V p,int i,float px,int& m)const{V q=foot[i].in(p)*(1/H);m=Shoe;if(s.heel[i]>0&&q.z<-.040f){const float a=s.heel[i]*ease(-.040f,-.064f,q.z),c=same::cos(a),n=same::sin(a),z=q.z+.055f;q={q.x,q.y*c+z*n,z*c-q.y*n-.055f};}                 // toes stay flat while the heel lifts
        const float a=q.z;                    // foot .15 H long, sole on the ground
        const float half=mix(.0195f,.0265f,ease(.05f,-.045f,a))*mix(1,.55f,ease(-.062f,-.098f,a));float up=egg(q-V{0,.0150f,-.052f},{.0265f,.0200f,.0400f});up=smin(up,egg(q-V{0,.020f,.026f},{.0215f,.0300f,.0300f}),.022f);up=smin(up,bone(q,{0,.024f,-.030f},{0,.050f,.016f},.0165f,.0205f),.016f);up=smax(up,q.y-.058f+.1f*q.z,.002f);up=smax(up,.0055f-q.y,.0015f);
        if(q.z<.010f&&q.z>-.045f&&keep(.004f,px)>0&&std::abs(q.x)<.013f){const float s_=(q.z+.040f)/.0085f,e=std::abs(s_-std::round(s_))*.0085f;up-=.0013f*(1-ease(.0010f,.0022f,e))*(1-ease(.009f,.012f,std::abs(q.x)));}
        const V o{std::abs(q.x)-half,std::abs(q.y-.0040f)-.0042f,std::max(-.0905f-a,a-.0560f)};const float sole=std::hypot(std::max(o.x,0.f),std::max(o.y,0.f),std::max(o.z+.012f*ease(.6f,1,std::abs(q.x)/half),0.f))+std::min(0.f,std::max({o.x,o.y,o.z}))-.0012f;if(sole<up){m=Sole;return sole*H;}return up*H;}
    Near field(V p,float px,int parts=127)const{
        Near r;
#ifdef PEOPLE_COUNT
        ++asked;
#endif
        auto far=[&](int i){if(!(parts>>i&1))return true;const float b=len(p-ball[i].c)-ball[i].r;if(b>.025f){r.take(b,Nothing);return true;}return false;};
        if(!far(0)){const V q=hd.in(p)*(1/hs);const float away=egg(q-V{0,-.012f,w.cap?-.02f:.0f},{.110f,.155f,w.cap?.165f:.140f});if(away>.03f&&w.hair<Bob){r.take((away-.012f)*hs,Nothing);}else{float sk=skull(q,px),crown=1e9f;if(w.cap){crown=egg(q-V{0,.036f,.010f},{.0835f,.1000f,.1045f});if(q.y+q.z*.06f>.050f)sk=std::max(sk,crown+.0035f);}r.take((std::abs(q.x)>.052f?smin(sk,ears(q),.004f):sk)*hs,Skin);if(keep(.012f,px)>0){const V m{std::abs(q.x)-.0315f*w.gap,q.y-.0040f,q.z+.0745f};r.take((len(m)-.0122f)*hs,Eye);if(sk<.02f&&q.z<-.03f){const float hair=noise({(std::abs(q.x)+q.y*.7f)*950,q.y*260,3})-.5f;r.take(smax(sk-(.0009f+.0012f*hair*keep(.002f,px)),brow_(q)+.0022f*hair,.0008f)*hs,Locks);}}r.take(w.cap?cap_(q)*hs:1e9f,Cap);float l=locks(q,px,sk);if(w.cap)l=std::max(l,std::max(q.y-.052f,(crown+.0015f-std::max(.052f-q.y,0.f)*.9f)*.55f));r.take(l*hs,Locks);}}
        float under=-1;if(!far(3)){const float t=top(p,px);r.take(t,Shirt);{const V a=pel.in(p);under=std::min(t+.004f*k-proud(),a.y-shirtEnd*H-same::sin(a.x*22.f)*.006f);}bool bare=che.in(p).y>.055f*H||pel.in(p).y<-.030f*H;for(int i=0;i<2&&!bare;++i)bare=dot(p-el[i],unit(wr[i]-el[i]))>(w.sleeve*.318f-.170f)*H-.03f&&len(p-mix(el[i],wr[i],w.sleeve<.6f?.0f:.6f))<.24f*H;if(t<.16f&&bare){float b=torso(p)+.022f*k*ease(.03f*H,-.03f*H,pel.in(p).y);      // below the waist the body keeps under trousers and skirt, which lie closer there (tucked)
            for(int i=0;i<2;++i){const Bone f=fore(i);float q;b=std::min(b,smin(bone(p,f,q),bone(p,upper(i),q),.012f*H));}const float nk=mix(.0345f,.0290f,(w.shape+1)/2)*(1-.10f*w.young())*H*mix(1,bw,.5f);b=smin(b,bone(p,neck-che.y*(.02f*H),hd.out(V{0,-.045f,.012f}*hs),nk*1.12f,nk*.94f),.022f*H);const V c=che.in(p);const V m{std::abs(c.x),c.y,c.z};b=smin(b,bone(m,{.016f*H,.101f*H,-.041f*H},{.080f*H,.106f*H,-.016f*H},.0018f*H,.0018f*H),.008f*H);r.take(b,Skin);}
            if(w.vest){const V c=che.in(p);float v=draped(p)-(.0145f+.007f*w.loose)*k;v-=folds(p,pel.o,che.o,0,0,mid.z*-1.f,.45f,px)*.7f;const V m{std::abs(c.x),c.y,c.z};v=smax(v,-bone(m,V{.128f,.070f,0}*H,V{.132f,-.01f,0}*H,.052f*H,.040f*H),.004f);v=smax(v,-bone(c,V{0,.17f,0}*H,V{0,-.02f,-.09f}*H,.055f*H,.012f*H),.004f);if(c.z<0)v=smax(v,.0045f*k+.03f*std::max(0.f,-c.y)-m.x,.003f);v=smax(v,-.030f*H-pel.in(p).y,.004f);r.take(v,Vest);}
            if(w.apron){const V a=pel.in(p);float v=std::min(draped(p)-(.017f+.007f*w.loose)*k,apronFall(p));v=std::max(v,-(topRaw(p,.03f)-.0004f));v=smax(v,a.z+.015f*H,.004f);v=smax(v,std::abs(a.x)-apronWide(fresh,a.y,H),.004f);v=smax(v,a.y-.175f*H,.004f);v=smax(v,-(p-mix(kn[0],kn[1],.5f)).y-.05f*H,.004f);r.take(v,Apron);}
            if(w.scarf){const V c=che.in(p)-V{0,.118f*H,-.004f*H};const float a=same::atan2(c.x,-c.z),ring=std::hypot(std::hypot(c.x,c.z*1.05f)-.050f*H,(c.y+.016f*H*same::cos(a))*.75f)-.0175f*H;r.take((ring-.0040f*k*same::sin(a*3+same::atan2(c.y,std::hypot(c.x,c.z)-.05f*H)*3+4*noise({a*2,c.y*20,1}))*keep(.02f,px))*.8f,Scarf);const V e=che.in(p);const float u=sat((.100f*H-e.y)/(.13f*H));float z=smax(std::abs(e.x-mix(.0222f,.0311f,u)*H)-mix(.0222f,.0270f,u)*H,draped(p)-((w.vest?.0145f:.0075f)+.007f*w.loose+.010f)*k-.0014f*same::sin(e.x*260)*keep(.012f,px),.004f);z=smax(z,-.036f*H-e.y,.003f);z=smax(z,e.y-.108f*H,.003f);r.take(smax(z,e.z+.02f*H,.003f)*.8f,Scarf);}
            if(keep(.008f,px)>0)for(int i=0;i<btns;++i){const V q=p-btn[i];const float a=dot(q,che.z),b=len(q-che.z*a);r.take(std::max(b-.0055f*k,std::abs(a)-.0022f*k)-.0006f,Button);}}
        if(!far(4)){if(w.skirt){const float a=std::max(skirt(p,px),under);r.take(a,Trouser);r.take(std::max(legs(p,px,true),pel.in(p).y-shirtEnd*H+.020f*k),Skin);}      // bare hips end below the shirt's hem: leaning forward they came out through it
            else{float below=under;const float lap=lapOf(p,below);r.take(std::max(legs(p,px),below),Trouser);r.take(lap,Shirt);}}
        for(int i=0;i<2;++i){if(!far(1+i)){float nail=1e9f;r.take(palm(p,i,px,&nail),Skin);r.take(nail,Nail);}if(!far(5+i)){int m;const float d=shoe(p,i,px,m);r.take(d,m);}}
        return r;}
    // First surface along the ray, if any. px: size of a pixel one metre away.
    bool trace(V o,V d,float most,float px,float& t,int& m,float before=0)const{
        float a=0,b=1e9f;for(int i=0;i<3;++i){const float O=i==0?o.x:i==1?o.y:o.z,D=i==0?d.x:i==1?d.y:d.z,L=i==0?lo.x:i==1?lo.y:lo.z,U=i==0?hi.x:i==1?hi.y:hi.z,iv=1/(std::abs(D)<1e-8f?1e-8f:D);float u=(L-O)*iv,v=(U-O)*iv;if(u>v)std::swap(u,v);a=std::max(a,u);b=std::min(b,v);}
        if(a>b)return false;t=a;float in_[7],out_[7];for(int i=0;i<7;++i){const V q=ball[i].c-o;const float m1=dot(q,d),R=ball[i].r+.020f;const V side=q-d*m1;const float h=R*R-dot(side,side);if(h<=0){in_[i]=1e9f;out_[i]=-1e9f;}else{const float e=std::sqrt(h);in_[i]=m1-e;out_[i]=m1+e;}}
        for(int i=0;i<260&&t<b&&t<most+.001f;++i){int parts=0;float next=1e9f;for(int j=0;j<7;++j){if(t<in_[j])next=std::min(next,in_[j]);else if(t<=out_[j])parts|=1<<j;}if(!parts){if(next>=b)return false;t=next+1e-5f;continue;}
            const float P=px*(t+before);const Near n=field(o+d*t,P,parts);if(n.d<.00025f+std::min(.22f*P,.0012f+.025f*P)&&n.m){m=n.m;return t<most;}t=std::min(t+std::max(n.d*.72f,.0002f+.05f*P),next+1e-5f);}return false;}
    // spread: half width of the cone per metre. False: nothing of the person within the cone. t in: where to begin; out: nothing before it.
    bool approach(V o,V d,float most,float spread,float px,float& t)const{
        float in_[7],out_[7],end=-1;for(int i=0;i<7;++i){const V q=ball[i].c-o;const float m1=dot(q,d),R=ball[i].r+.020f+spread*(std::max(0.f,m1)+ball[i].r);const V side=q-d*m1;const float h=R*R-dot(side,side);if(h<=0){in_[i]=1e9f;out_[i]=-1e9f;}else{const float e=std::sqrt(h);in_[i]=m1-e;out_[i]=m1+e;end=std::max(end,out_[i]);}}end=std::min(end,most);
        for(int i=0;i<120&&t<end;++i){int parts=0;float next=1e9f;for(int j=0;j<7;++j){if(t<in_[j])next=std::min(next,in_[j]);else if(t<=out_[j])parts|=1<<j;}if(!parts){if(next>=end)return false;t=next+1e-5f;continue;}
            const float wide=spread*t,go=(field(o+d*t,px*t,parts).d*.72f-wide)/(1+spread);if(go<std::max(.0006f,wide*.25f))return true;t=std::min(t+go,next+1e-5f);}
        return t<end;}
    V normal(V p,float e)const{const V a{1,-1,-1},b{-1,-1,1},c{-1,1,-1},d{1,1,1};return unit(a*field(p+a*e,e).d+b*field(p+b*e,e).d+c*field(p+c*e,e).d+d*field(p+d*e,e).d);}
    // ---- what it is made of --------------------------------------------------------------------------------------------------------
    static V flesh(float melanin,float red){return fleshOf(melanin,red);}
    Look look(V p,V n,int m,float px,bool own=true)const{
        if(grey&&m==Skin){Look l;l.hue={.42f,.42f,.42f};l.n=n;l.rough=.62f;l.gloss=.028f;return l;}
        Look l;l.n=n;const float se=float(w.seed%97);
        auto grain=[&](float size,float deep){const float g=keep(size,px);if(g<=0)return;const float f=1/size;l.n=unit(l.n+V{noise(p*f)-.5f,noise(p*f+V{9,3,1})-.5f,noise(p*f+V{2,8,5})-.5f}*(deep*g));};
        auto cloth=[&](V base,int weave,V across,V along,float worn,const float* cut=nullptr){                                                 // threads, a woven pattern, sun and rubbing
            const float a=cut?cut[0]:dot(p,across),b=cut?cut[1]:dot(p,along);l.hue=base*(1+.07f*(noise(p*9.f+V{se,0,0})-.5f)+.09f*(noise(p*70.f)-.5f)*keep(.014f,px));if(const bool shirt=m==Shirt;fresh&&(shirt||m==Scarf))l.hue=wovenOf(w,!shirt).on(l.hue,a,b,px);else if(weave==1){const float q=same::sin(b*210);l.hue=mix(l.hue,w.under*.9f,ease(.55f,.8f,q)*keep(.015f,px)*.8f+.2f*(1-keep(.015f,px)));}if(!(fresh&&(m==Shirt||m==Scarf))&&weave==2){const float q=std::max(same::sin(a*150),same::sin(b*150));l.hue=l.hue*(1-.35f*ease(.6f,.9f,q)*keep(.02f,px)-.10f*(1-keep(.02f,px)));}
            const float g=keep(.0022f,px),th=same::sin(a*2850)*same::sin(b*2850+3.14f*std::floor(a*453));l.n=unit(l.n+(across*same::cos(a*2850)+along*same::cos(b*2850))*(.07f*g));l.hue=l.hue*(1+.09f*th*g);l.hue=mix(l.hue,l.hue*1.25f+V{.035f,.032f,.028f},sat(worn)*w.wear);l.rough=.93f;l.gloss=.018f;};
        switch(m){
        case Skin:case Nail:{
            const V q=hd.in(p)*(1/hs);const bool face=len(q)<.16f&&q.y>-.125f;V c=flesh(w.melanin,w.red);float blood=0;const float fair=1-.75f*w.melanin;
            c=c*(1+.10f*(noise(p*38.f+V{se,1,2})-.5f)+.03f*(noise(p*260.f)-.5f)*keep(.004f,px));c=mix(c,c*V{1.07f,.90f,.86f},noise(p*85.f+V{se,4,1})*keep(.012f,px));      // unevenly warm, not grainy
            if(face&&w.hair!=Shaved&&!w.cap&&!w.hat){const float f=-q.z,line=hairline(w,q.x,f),near_=ease(-.017f,.001f,q.y-line);if(near_>0){const float thin=w.recede>.55f?ease(.022f,.100f,q.y+std::max(f,-.02f)*.40f):0.f,u=mix(q.z,q.x,ease(.02f,-.05f,q.z)),st=noise({u*820.f+3.f*noise({u*90.f,q.y*40.f,1.f}),q.y*55.f,se});c=mix(c,w.hairHue*.9f,near_*(1-thin)*mix(.35f*near_,ease(1-.62f*near_,1.04f-.62f*near_,st),keep(.0024f,px)));}}      // single hairs before the hairline
            if(face&&w.beard>0&&!grey&&q.z<.004f&&q.y<-.010f&&q.y>-.125f){const float ax=std::abs(q.x),up=mix(-.048f,-.036f,ease(.03f,.06f,ax)),near_=ease(up+.017f,up-.003f,q.y)*ease(.0165f,.0215f,std::hypot(ax,(q.y+.033f)*1.15f))*ease(1.05f,1.45f,std::hypot(ax*(1/.0245f),(q.y+.0650f)*(1/.0098f))),st=noise({(q.x-q.z)*620.f+2.f*noise({q.y*60.f,ax*60.f,2.f}),q.y*170.f+ax*120.f,se});if(near_>0)c=mix(c,w.hairHue*.9f,near_*mix(.40f*near_,ease(1-.60f*near_,1.06f-.60f*near_,st),keep(.0024f,px)));}      // and single hairs above the edge of the beard, fewer and fewer up the cheek
            if(face){const V a{std::abs(q.x),q.y,q.z};const float patchy=.55f+.9f*noise(q*150.f+V{se,2,7}),aged=ease(44,74,w.age);blood+=patchy*(.75f*same::exp(-same::pow(len(a-V{.043f,-.024f,-.074f})/.021f,2.f))+(.70f+.3f*aged)*same::exp(-same::pow(len(q-V{0,-.030f,-.108f})/.014f,2.f)))+.75f*ease(.066f,.074f,a.x)*ease(.034f,.022f,std::abs(q.y))+.25f*same::exp(-same::pow((q.y+.092f)/.012f,2.f))*ease(.03f,.01f,a.x);
                c=mix(c,c*V{1.02f,.99f,.86f},.55f*ease(.030f,.050f,q.y));c=mix(c,c*V{.95f,1.f,1.03f},.45f*ease(-.045f,-.075f,q.y));                                             // forehead yellower, chin and jaw cooler
                if(aged>0){const V g=q*85.f;const int i=int(std::floor(g.x)),j=int(std::floor(g.y)),h=int(std::floor(g.z)),sd=int(w.seed)+31;const float size=.16f+.26f*rnd(i,j+2,h+sd),off=len(g-V{i+.35f+.3f*rnd(i,j,h+sd+4),j+.35f+.3f*rnd(i,j,h+sd+8),h+.5f})+.10f*(noise(q*600.f)-.5f);if(rnd(i,j,h+sd)<.17f*aged*ease(-.03f,.05f,q.y+.4f*a.x))c=mix(c,c*V{.80f,.70f,.62f},(1-ease(size*.55f,size,off))*(.4f+.5f*rnd(i+3,j,h+sd)));}     // age spots, most at temples and top
                const float y=mouth(q.x),lip=egg({q.x,q.y-y+(q.y<y?.0010f:-.0006f),0},{.0225f,(q.y>y?.0068f:.0088f)*w.lip,1});const float on=ease(.0012f,-.0012f,lip)*ease(-.070f,-.080f,q.z);if(on>0){c=mix(c,c*V{.86f,.60f,.58f}+V{.030f,.004f,.006f}*fair,on*mix(.85f,.55f,w.melanin));l.gloss=mix(l.gloss,.045f,on);l.rough=mix(l.rough,.38f,on);}
                const V e=a-V{.0315f*w.gap,.0040f,-.0745f};const float sl=e.y-e.x*(w.slant+.05f),half=lens(e.x-.0004f,sl+.0004f,.0150f,(.0066f*w.eye-.0014f*ease(38,78,w.age))*(1-.93f*s.blink)*(1-.18f*s.smile));
                if(skin){const float off=len(e)-.0122f;if(e.z<0&&off<.006f&&std::abs(e.x)<.021f){const bool up=e.y>e.x*w.slant*.8f-.0006f;float row=ease(.0004f,.0010f,off)*(1-ease(.0018f,.0030f,off));const float edge=1-ease(.0012f,.0024f,off);      // off: how far the skin lies over the eyeball; the margin is 1.3 mm thick
                        const V lash=mix(w.hairHue*.4f,V{.030f,.023f,.019f},w.grey*.85f);row*=ease(.25f,-.30f,(up?1.f:-1.f)*dot(n,hd.y));if(up)c=mix(c,lash,(colours()?.55f:.85f)*row*keep(.0025f,px)+.25f*(1-keep(.0025f,px))*row);else{c=mix(c,c*V{1.05f,.72f,.68f},.7f*edge);c=mix(c,lash,.30f*row*keep(.0025f,px));l.rough=mix(l.rough,.12f,edge);l.gloss=mix(l.gloss,.045f,edge);}}
                    c=c*(1-.10f*same::exp(-same::pow((e.y+.013f)/.005f,2.f))*ease(.02f,.012f,std::abs(e.x)));}
                else if(e.z<0){const float lash=(1-ease(.0003f,.0014f,half))*(sl>0?.88f:.35f)*keep(.002f,px)+.25f*(1-ease(.0f,.005f,half))*(1-keep(.002f,px));c=mix(c,colours()?mix(w.hairHue*.7f,c,.42f):w.hairHue*.5f,sat(lash));c=c*(1-.13f*same::exp(-same::pow((sl+.010f)/.006f,2.f))*ease(.02f,.012f,std::abs(e.x)));}
                if(q.z<-.06f&&std::abs(q.y+.0415f)<.005f&&a.x<.011f&&n.y<-.2f)c=c*.45f;{const float wide=1+(w.noseW-1)*.8f,mz=q.z+.1000f+(w.noseL-1)*.019f;const V o{a.x-.0078f*wide+mz*.35f,q.y+.0385f,mz};c=c*mix(1.f,.10f,ease(.0009f,-.0003f,egg(o,V{.0032f*wide,.0062f,.0056f})));}const float old=ease(36,76,w.age);if(old>0){const float ln=(q.y+.0045f*(noise({q.x*26,se,2.f})-.5f)+.003f*(noise({q.x*70,se,q.y*40})-.5f)-.038f)/(.0095f+.003f*rnd(int(w.seed),3,1)),row=std::round(ln),of=ln-row,has=ease(.42f,.72f,noise({q.x*24+row*7.3f,row*3.1f,se}))*(row>=0&&row<=2?1.f-.3f*row:0.f);
                    const float wv=-of*9.f*same::exp(-of*of*42)*has*.55f+.45f*same::sin((e.y*.8f+std::abs(e.x)*.25f)*1500)*ease(.014f,.018f,e.x)*ease(.034f,.026f,e.x)*ease(.018f,.010f,std::abs(e.y));l.n=unit(l.n+hd.y*(wv*.22f*old*keep(.005f,px)));c=c*(1-.10f*old*std::max(0.f,-wv)*keep(.005f,px));}
                if(w.shape<0&&w.age>19&&w.beard<.25f){const float b=ease(-.030f,-.052f,q.y+.010f*(noise(q*90.f)-.5f)+.35f*std::max(0.f,.020f-a.x)*ease(-.044f,-.036f,q.y))*ease(.0f,.02f,-q.z)*ease(-.125f,-.100f,q.y)*ease(.0f,.0022f,egg({q.x,q.y-mouth(q.x),0},{.0235f,.0092f*w.lip,1})),dot_=ease(.60f,.74f,noise(q*1150.f+V{se,0,0})),k_=keep(.0016f,px);c=mix(c,c*V{.80f,.83f,.88f},b*(.35f*fair+.12f));c=mix(c,w.hairHue*.8f+c*.15f,b*(.62f*dot_*k_+.10f*(1-k_)));}
                if(w.melanin<.55f){const V g=q*330.f;const int i=int(std::floor(g.x)),j=int(std::floor(g.y)),h=int(std::floor(g.z));const int sd=int(w.seed);const float f=rnd(i,j,h+sd),r=.20f+.22f*rnd(i+5,j,h+sd),off=len(g-V{i+.3f+.4f*rnd(i,j+7,h+sd),j+.3f+.4f*rnd(i,j,h+sd+9),h+.5f});if(f<.09f*ease(.3f,.9f,w.red))c=mix(c,c*V{.86f,.76f,.68f},(1-ease(r*.35f,r,off))*(.35f+.65f*rnd(i,j+3,h+sd))*keep(.0022f,px));}}
            else for(int i=0;i<2;++i)if(len(p-ball[1+i].c)<ball[1+i].r){const V v=hand[i].in(p);const float in=ease(-.2f,.6f,dot(n,hand[i].z))*(colours()?.8f*ease(-.010f*k,.050f*k,dot(p-wr[i],unit(fj[i][2][0]-wr[i]))):1.f);c=mix(c,flesh(w.melanin*.45f,.8f),in*.75f);if(m==Skin)for(int g=0;g<5;++g)for(int j=1;j<4;++j)blood+=.45f*same::exp(-same::pow(len(p-fj[i][g][j])/(.010f*k),2.f));
                for(int g=0;g<5;++g)for(int j=1;j<3;++j){const V a=unit(fj[i][g][j+1]-fj[i][g][j]);const float x=dot(p-fj[i][g][j],a);if(len(p-fj[i][g][j])<.013f*k){const float c0=same::exp(-same::pow(x/.0011f,2.f))+.6f*same::exp(-same::pow((x-.003f)/.0009f,2.f));l.n=unit(l.n+a*(c0*x*190*keep(.003f,px)));c=c*(1-.13f*c0*keep(.003f,px));}}(void)v;}
            c=mix(c,c*V{1.12f,.74f,.70f},sat(blood)*(.25f+.5f*fair)*(fresh?.45f:1.f));l.hue=c;l.soft=1;l.through=.35f;if(l.rough>.6f)l.rough=.58f,l.gloss=.021f;if(!face)l.rough=.64f,l.gloss=.019f;grain(.0011f,.13f);grain(.0024f,face?.07f:.05f);if(face)l.rough=mix(l.rough,l.rough*(.86f+.28f*noise(p*420.f)),keep(.0024f,px));if(m==Nail){l.hue=mix(c,V{.62f,.40f,.34f},.45f);l.rough=.22f;l.gloss=.045f;l.n=n;}break;}
        case Eye:{const V q=hd.in(p)*(1/hs);const int i=q.x>0?0:1;const V c{(i?-1.f:1.f)*.0315f*w.gap,.0040f,-.0745f},u=unit(q-c);const float a=same::acos(std::clamp(dot(u,gaze[i]),-1.f,1.f))*.0122f;const V side=unit(cross(gaze[i],V{0,1,0}));const float az=same::atan2(dot(u,V{0,1,0}),dot(u,side));
            V h=mix(V{.62f,.58f,.53f},V{.48f,.27f,.23f},.45f*ease(.0070f,.0135f,std::abs(q.x-c.x)));const float fib=.72f+.6f*noise({az*7,a*900,se});V ir=w.iris*(1.5f*fib);ir=mix(ir,ir*V{1.7f,1.35f,.9f},ease(.0040f,.0026f,a));ir=ir*(1-.65f*ease(.0048f,.0058f,a));h=mix(ir,h,ease(.0055f,.0062f,a));h=h*ease(.0021f,.0025f,a);const float shade=skin?ease(.0045f+.0035f*(w.eye-1),-.0008f,q.y-c.y)*ease(.0145f,.0095f,std::abs(q.x-c.x)):ease(.0066f,.0015f,q.y-c.y);l.hue=h*mix(skin?.42f:.45f,1.f,shade);l.rough=.03f;l.gloss=.045f;l.n=unit(n+hd.turn(gaze[i])*(.25f*ease(.006f,.003f,a)));l.soft=.25f;break;}
        case Locks:{const V q=hd.in(p);const float u=mix(q.z,q.x,ease(.025f,.075f,q.z))+.0035f*same::sin(q.y*38+q.x*17),st=w.hair==Curly?noise({q.x*900,q.y*500,q.z*900}):noise({u*900,q.y*38,se}),each=noise({same::atan2(q.x,q.z)*60,q.y*4,se});l.hue=w.hairHue*(.62f+.75f*mix(.5f,st,keep(.0022f,px))+.25f*(each-.5f));if(w.grey>.05f&&w.grey<.95f&&st>1-w.grey*.6f)l.hue=mix(l.hue,V{.5f,.49f,.47f},.6f*keep(.002f,px));if(colours()&&q.z<-.055f&&q.y>.012f&&q.y<.044f&&std::abs(q.x)<.052f&&w.hair!=Shaved)l.hue=mix(l.hue,flesh(w.melanin,w.red),mix(.52f,.30f,w.melanin));l.rough=.56f;l.gloss=.036f;l.soft=.15f;const V t=unit(hd.y+hd.x*.1f);l.n=unit(l.n+(hd.x+hd.z)*((st-.5f)*.60f*keep(.0022f,px))+t*((each-.5f)*.25f));break;}
        case Shirt:{float arm=0,cut[2]={dot(p-che.o,che.x),dot(p-che.o,che.y)};topRaw(p,.02f,&arm);const int i=arm>1.5f?1:0;V al=che.y,ac=che.x;float worn=0,seam=1;if(arm>0){const bool low=len(p-wr[i])<len(p-sh[i]);al=unit(low?wr[i]-el[i]:el[i]-sh[i]);ac=unit(cross(al,che.z));{const V u=unit(el[i]-sh[i]),e=unit(wr[i]-el[i]);const float L=len(el[i]-sh[i]),g=dot(p-sh[i],u),h=L+dot(p-el[i],e);cut[1]=dot(sh[i]-che.o,che.y)-mix(g,h,ease(-.05f*k,.05f*k,(g+h)*.5f-L));cut[0]=dot(sh[i]-che.o,che.x)-mix(dot(p-sh[i],unit(cross(u,che.z))),dot(p-el[i],unit(cross(e,che.z))),ease(-.05f*k,.05f*k,(g+h)*.5f-L));}worn=same::exp(-same::pow(len(p-el[i])/(.05f*k),2.f))*ease(-.2f,.6f,-dot(n,unit(wr[i]-el[i]+sh[i]-el[i])));const V r=p-sh[i];seam=std::abs(dot(r,unit(sh[i]-che.o))-.004f*H);if(w.sleeve>.55f){const float over=dot(p-el[i],unit(wr[i]-el[i]))-(w.sleeve*.318f-.170f)*H;seam=std::min({seam,std::abs(over+.050f*k),std::abs(over+.006f)});worn=std::max(worn,ease(.012f,0,std::abs(over)));}else seam=std::min(seam,std::abs(dot(p-sh[i],unit(el[i]-sh[i]))-w.sleeve*.318f*H+.018f*k));}
            else{const V a=pel.in(p),c=che.in(p);seam=std::min(std::abs(a.y+.052f*H-.018f*k),std::abs(opening(p)-.024f*k));if(c.z>0)seam=std::min(seam,std::abs(c.y-.070f*H));else if(w.cut<2&&!w.scarf)seam=std::min(seam,std::abs(std::abs(c.x)-.014f*k));if(std::abs(c.z)<.02f*H)seam=std::min(seam,std::abs(c.z));worn=ease(.03f,.0f,std::abs(opening(p)));}
            cloth(w.top,w.weave,ac,al,worn,cut);if(fresh&&!w.scarf)l.hue=mix(collarOf(w)*(1+.10f*same::sin(opening(p)*(2600.f/k))*keep(.0016f,px)),l.hue,ease(.0125f*k-.5f*px,.0135f*k+.5f*px,opening(p)));const float st=(1-ease(.0004f,.0016f,seam))*keep(.003f,px),dash=.5f+.5f*same::sin((dot(p,al)+dot(p,ac))*1700);l.hue=l.hue*(1-.38f*st*(.5f+.5f*dash));l.n=unit(l.n+al*(.5f*st*dash));if(own&&torso(p)<.004f)l.hue=w.under*.7f;break;}      // own: p lies on this form's own surface, not on the simple one
        case Vest:{const V c=che.in(p);cloth(w.vestHue,3,che.x,che.y,ease(.02f,0,std::abs(std::abs(c.x)-.01f)));const float se_=std::min(std::abs(std::abs(c.x)-.012f*k),std::abs(c.y+.035f*H));l.hue=l.hue*(1-.35f*(1-ease(.0005f,.0018f,se_))*keep(.003f,px));break;}
        case Trouser:{int i=dot(p-pel.o,pel.x)>0?0:1;const bool low=len(p-an[i])<len(p-hip[i]);const V al=unit(low?an[i]-kn[i]:kn[i]-hip[i]);V ac=cross(al,pel.z);ac=len(ac)<.2f?pel.x:unit(ac);const V out=pel.x*(i?-1.f:1.f);float seam=dot(n,out)>.4f?std::abs(dot(p-mix(hip[i],kn[i],.5f),unit(cross(al,out)))):1;const float over=dot(p-an[i],unit(an[i]-kn[i]));if(!w.skirt)seam=std::min(seam,std::abs(over+.026f*k));float worn=.9f*same::exp(-same::pow(len(p-kn[i])/(.055f*k),2.f))*sat(dot(n,foot[i].z*-1.f)*.8f+.4f);worn+=ease(.02f,0,std::abs(over));cloth(w.leg,legWeave(w),ac,al,worn);l.hue=l.hue*(1-.32f*(1-ease(.0005f,.0018f,seam))*keep(.003f,px));const float dirt=ease(.16f,.0f,p.y-foot[i].o.y)*.35f*(.4f+noise(p*30.f));l.hue=mix(l.hue,V{.22f,.18f,.13f},dirt*w.wear);break;}
        case Shoe:{const int i=len(p-ball[5].c)<len(p-ball[6].c)?0:1;const V q=foot[i].in(p)*(1/H);l.hue=w.shoe*(1+.5f*(noise(p*60.f)-.5f));const float cr=same::sin(q.z*1900+3*noise(p*90.f))*same::exp(-same::pow((q.z+.038f)/.010f,2.f))*ease(.012f,.02f,q.y);l.n=unit(l.n+foot[i].z*(cr*.3f*keep(.006f,px)));const float toe=ease(-.070f,-.090f,q.z)*ease(.02f,.008f,q.y);l.hue=mix(l.hue,V{.19f,.15f,.11f},sat(.5f*toe+.5f*ease(.020f,.007f,q.y)*noise(p*45.f))*(.4f+w.wear));l.rough=.45f;l.gloss=.04f;grain(.0015f,.16f);break;}
        case Sole:l.hue=V{.055f,.045f,.038f}*(1+.5f*(noise(p*80.f)-.5f));l.rough=.8f;break;
        case Coat:{const bool arm=ct.onSleeve(p);const float cut[2]={dot(p-che.o,che.x),dot(p-che.o,che.y)};float a[2]={cut[0],cut[1]};V al=che.y,ac=che.x;float worn=0;if(arm){const int i=len(p-wr[0])+len(p-el[0])<len(p-wr[1])+len(p-el[1])?0:1;al=unit(wr[i]-el[i]);ac=unit(cross(al,che.z));a[0]=dot(p-el[i],ac);a[1]=dot(p-el[i],al);worn=same::exp(-same::pow(len(p-el[i])/(.05f*k),2.f));}
            cloth(ct.paint(w.coatHue,w.trim,p,arm,w.weave&3,se,w.wear,px),3,ac,al,worn,a);const float b=ct.border(p,arm,px);if(b>0){const float u=a[0]*120/k,v=(arm?a[1]:p.y-ct.low+ct.sag(p))*120/k,zig=std::abs(turnOf_(u)-.5f)*2,g=keep(.012f,px);const V woven=mix(w.trim,w.under*.9f,mix(.30f,ease(.18f,.30f,std::abs(turnOf_(v*.5f+zig*.5f)-.5f)),g));l.hue=mix(l.hue,woven,b);}
            if(!arm&&w.front==0){const float y=std::abs(mid.in(p).y);if(y<.0165f*k){l.hue=w.shoe*1.2f;l.rough=.5f;l.gloss=.035f;}}
            if(!arm&&(w.front==1||w.front==3)&&che.in(p).z<0){const float x=std::abs(mix(pel.in(p).x,che.in(p).x,ease(0,.10f*H,pel.in(p).y))-.016f*H);l.hue=l.hue*(1-.45f*(1-ease(.0006f,.0026f,x))*keep(.004f,px));}
            const float fuzz=noise(p*640.f)-.5f;l.hue=l.hue*(1+.16f*fuzz*keep(.0016f,px));break;}
        case Glove:{const V v=p*420.f;l.hue=w.glove*(1+.35f*(noise(v)-.5f)*keep(.0024f,px));l.rough=.8f;l.gloss=.022f;grain(.0022f,.18f);break;}
        case Hood:{cloth(w.hatHue,0,hd.x,hd.y,.2f);const V q=hd.in(p)*(1/hs);if(w.hat==5){const float fur=1-ease(.010f,.020f,std::abs(hoodAt(q.y,q.z)));const float back=ease(.02f,.06f,q.z);l.hue=l.hue*(1-back*.36f*Tailor::line(q.x,.0022f,px))*(1-.30f*Tailor::line(q.y+.098f-.10f*q.z,.0022f,px));l.hue=mix(l.hue,w.trim*(1+.7f*(noise(q*230.f)-.5f)*keep(.004f,px)),fur);l.rough=mix(l.rough,.9f,fur);break;}l.hue=mix(l.hue,w.trim*.9f,.8f*Tailor::line(q.y-hatEdge(3,q.z)-.0095f,.0030f,px));break;}
        case Button:l.hue=w.coat>0?V{.30f,.215f,.125f}:mix(w.under,V{.16f,.10f,.06f},.6f);l.rough=.25f;l.gloss=.045f;break;
        case Scarf:cloth(w.scarfHue,1,che.x,che.y,.1f);if(fresh&&w.shawl)l.hue=mix(l.hue,shawlTrim(w)*(l.hue.y/std::max(.004f,w.scarfHue.y)),shawlBorder(che.in(p),H,px));l.through=.1f;break;
        case Apron:cloth(apronHue(),0,pel.x,pel.y,.4f);l.hue=mix(l.hue,V{.10f,.075f,.05f},fresh?apronDirt(p):ease(.62f,.78f,noise(p*17.f))*.5f);break;
        case Cap:{if(w.hat<2){cloth(mix(w.leg,V{.12f,.10f,.08f},.4f),0,hd.x,hd.y,.4f);break;}cloth(w.hatHue,0,hd.x,hd.y,.2f);const V q=hd.in(p)*(1/hs);const float over=q.y-hatEdge(w.hat,q.z);l.hue=mix(l.hue,w.trim,(1-ease(.022f,.026f,std::abs(over-.040f)*2.2f))*.8f);l.hue=l.hue*(1+.18f*same::sin(same::atan2(q.x,q.z)*62)*keep(.006f,px));break;}
        default:l.hue={.5f,.5f,.5f};}
        return l;}
};
// ---- poses with a purpose ----------------------------------------------------------------------------------------------------------
// The things around: seat, table, rail and cup are given; feet stand on the ground, hands reach what they hold.
inline HandPose hold(V centre,V fingers,V palm,float r,float u,V axis){HandPose h;h.f=unit(fingers);h.n=unit(palm-h.f*dot(palm,h.f));h.grip={true,centre-axis*.6f,centre+axis*.6f,r};h.wrist=centre-h.f*(.079f*u)-h.n*(r+.0125f*u);return h;}
inline HandPose rest(V at,V fingers,V palm,float curl){HandPose h;h.wrist=at;h.f=fingers;h.n=palm;h.curl=curl;return h;}
struct Turn {V o,r,f;explicit Turn(V at,float yaw):o(at),r{same::cos(yaw),0,-same::sin(yaw)},f{-same::sin(yaw),0,-same::cos(yaw)}{}V operator()(float x,float y,float a)const{return o+r*x+V{0,y,0}+f*a;}V dir(float x,float y,float a)const{return r*x+V{0,y,0}+f*a;}};   // right, up, ahead
enum Doing {Drink,Listen,Tell,Lean,Carry,Stroll,Wait};
// at: on the ground under the body. seat, table: heights; reach: from the body's middle to the edge of the table.
inline Stance sitting(const Who& w,V at,float yaw,float seat,float table,float reach,int doing,V look,uint32_t seed,V* cup=nullptr,float cupR=.036f){
    Dice d(seed*31+7);const float H=w.tall,k=H/1.72f;Stance s;const Turn g(at,yaw);s.yaw=yaw;s.look=look;s.hips=g(0,seat+.052f*H,.0f);s.tilt=-.10f;const bool in=doing!=Listen||d.odds(.5f);s.lean=in?d.of(.16f,.30f):-.10f;s.roll=d.of(-.05f,.05f);s.twist=d.of(-.10f,.10f);
    const float hang=seat-.03f<.52f*H*w.leg_()*.92f?0:1;for(int i=0;i<2;++i){const float e=i?-1.f:1.f;s.foot[i]=g(e*d.of(.09f,.16f),hang>0?seat-.46f*H*w.leg_():0,(i==int(seed&1)?.30f:.42f)*k);s.toe[i]=e*d.of(.05f,.35f);}if(hang<=0&&d.odds(.4f)){s.foot[seed&1]=g(d.of(-.05f,.05f),0,.14f*k);s.heel[seed&1]=.55f;}
    const V to=g.dir(-.35f,0,1);for(int i=0;i<2;++i){const float e=i?-1.f:1.f;s.hand[i]=rest(g(e*.13f,table+.020f*k,reach+.09f),g.dir(-e*.55f,-.05f,1),{0,-1,.0f},.45f);s.hand[i].pole=g.dir(e*.9f,-.9f,-.35f);}
    if(doing==Drink){const V c=g(.075f,mix(table+.20f,s.hips.y+.50f*H*.62f,.35f),reach*.5f+.13f);s.hand[0]=hold(c,g.dir(-.55f,.10f,1),g.dir(-1,0,-.55f),cupR,k,unit(V{0,1,0}+g.f*-.10f));s.hand[0].pole=g.dir(.75f,-1,-.1f);if(cup)*cup=c;}
    else if(doing==Tell){s.hand[0]=rest(g(.20f,table+.17f,reach+.02f),unit(g.dir(-.12f,.42f,1)),unit(g.dir(-.85f,.55f,.1f)),.58f);s.hand[0].spread=.07f;s.hand[0].pole=g.dir(.7f,-1,-.3f);s.talk=.8f;s.smile=.45f;if(cup){const V c=g(-.15f,table+.045f,reach+.17f);s.hand[1]=hold(c,g.dir(.65f,0,1),g.dir(1,0,-.65f),cupR,k,{0,1,0});s.hand[1].pole=g.dir(-.8f,-.9f,-.3f);*cup=c;}}
    else{if(!in){for(int i=0;i<2;++i){const float e=i?-1.f:1.f;s.hand[i]=rest(g(e*.085f,seat+.105f*H,.17f+.02f*i),g.dir(-e*.75f,-.12f,.8f),{0,-1,0},.5f);s.hand[i].pole=g.dir(e,-.5f,-.6f);}}else if(cup){const V c=g(.05f,table+.045f,reach+.15f);s.hand[0]=hold(c,g.dir(-.75f,0,1),g.dir(-1,0,-.75f),cupR,k,{0,1,0});s.hand[0].pole=g.dir(.9f,-.8f,-.3f);*cup=c;}s.smile=d.of(.1f,.9f);}
    (void)to;return s;}
inline void settle(const Who& w,Stance& s);
// One hand holds the other arm: the fingers close round the sleeve until they touch it, nothing sticks out flat. low: the hands lie on each other before the belly, else the left forearm lies across it and the
// right hand holds it near the elbow. The left arm is set first; where it then lies the right hand takes hold.
// The belly decides how far ahead: both are measured against the trunk and move out together until sleeves and fingers are clear of the cloth.
inline float trunkOf(const Person& p,V v);
inline void clasp(Stance& s,const Who& w,const Turn& g,bool low){const float H=w.tall,k=H/1.72f;float out=w.coat>0?.030f+w.thick:0.f;const V o{0,s.hips.y,0};const auto at=[&](float x,float y,float a){return g(x,0,a)+V{0,y-g.o.y,0}+o;};
    for(int turn=0;turn<6;++turn){
        s.hand[1]=low?rest(at(.004f*k,-.010f*H,.170f*k+out),g.dir(.62f,-.78f,.02f),g.dir(.05f,-.05f,-1),.95f):rest(at(-.018f*k,.022f*H,.168f*k+out),g.dir(1,-.12f,-.22f),g.dir(-.15f,-.10f,-1),.80f);s.hand[1].spread=0;s.hand[1].pole=low?g.dir(-1,-.35f,-.45f):g.dir(-1,-.25f,-.30f);
        s.hand[0].grip.on=false;const Person p(w,s,-1);const V a=p.el[1],b=p.wr[1];const float t=low?.88f:.36f,r=mix(.0265f,.0175f,t)*H*.92f+(w.coat>0?p.ct.arm:.006f*k);const V ax=unit(b-a),c=mix(a,b,t);
        s.hand[0]=hold(c,g.dir(-1,low?-.30f:-.06f,low?.05f:-.22f),low?g.dir(-.10f,-.15f,-1):g.dir(-.10f,-.42f,-1),r,k,ax);s.hand[0].curl=1.05f;s.hand[0].spread=0;s.hand[0].pole=g.dir(1,-.45f,-.30f);
        const Person q(w,s,-1);float need=0;for(int i=0;i<2;++i){const HandPose& h=s.hand[i];const float sleeve=w.coat>0?q.ct.arm*.6f:0.f;
            for(int j=0;j<4;++j){const float e=(.038f-.002f*j)*k+sleeve-trunkOf(q,mix(q.el[i],q.wr[i],.45f+.55f*j/3));need=std::max(need,e);}
            for(int j=1;i==1&&j<3;++j)need=std::max(need,.034f*k-trunkOf(q,q.wr[i]+unit(h.f)*((j==1?.085f:.150f)*k)+unit(h.n)*(j==1?0.f:.052f*k*h.curl)));
            for(int f=0;f<5;++f)for(int j=1;j<4;++j)need=std::max(need,.014f*k-trunkOf(q,q.fj[i][f][j]));}
        if(need<=.0005f)break;out+=need+.001f;}}
// Weight on one leg, the hips over it, the shoulders against it. rail: height and distance ahead of something to lean on.
inline Stance standing(const Who& w,V at,float yaw,int doing,V look,uint32_t seed,float railH=1.08f,float railD=.42f,float railR=.022f){
    Dice d(seed*37+5);const float H=w.tall,k=H/1.72f,wide=w.coat>0?(newLook()?.010f:.030f)+w.thick:0.f;Stance s;const Turn g(at,yaw);s.yaw=yaw;s.look=look;const int on=int(seed&1);const float e=on?-1.f:1.f;s.hips=g(e*.030f*k,Person::hips(w)-.004f*H,0);s.roll=e*-.10f;if(newLook()&&doing!=Lean&&doing!=Stroll&&true){const float o_=w.age<66?1.f:.55f;s.hips=g(e*.058f*k*o_,Person::hips(w)-.001f*H,0);s.roll=e*-.20f*o_;}s.twist=d.of(-.14f,.14f);if(newLook()&&doing!=Lean&&doing!=Stroll){s.twist=s.twist*1.6f+(s.twist<0?-.10f:.10f);s.cock=.20f*(rnd(int(seed),131)-.5f);}s.lean=w.age>66?.16f:d.of(.0f,.06f);if(newLook()&&doing!=Lean&&doing!=Stroll){s.lean+=.035f+.13f*ease(60,84,w.age);s.tilt=-.05f;}
    s.foot[on]=g(e*.075f*k,0,.030f*k);const float out=d.of(.095f,.145f),ahead=d.of(.05f,.13f);s.foot[1-on]=g(-e*out*k,0,ahead*k);s.toe[on]=e*.12f;s.toe[1-on]=-e*d.of(.2f,.55f)*(newLook()?1.45f:1.f);if(newLook()&&doing!=Lean&&doing!=Stroll&&doing!=Carry){const float r=rnd(int(seed),150),q=rnd(int(seed),151),o_=w.age<66?1.f:.45f;if(r<.70f)s.foot[1-on]=g(-e*(.085f+.050f*q)*k,0,(.03f+(.10f+.08f*q)*o_)*k);else{s.foot[1-on]=g(-e*(.085f+.035f*q)*k,0,(.03f-(.09f+.06f*q)*o_)*k);s.heel[1-on]=.30f*o_;}}s.smile=d.of(0,.8f);if(doing!=Lean&&doing!=Stroll){s.firm=true;settle(w,s);}
    for(int i=0;i<2;++i){const float q=i?-1.f:1.f;s.hand[i]=rest(g(q*((newLook()?.200f:.225f)*k+wide),s.hips.y-.065f*H,.035f+d.of(-.03f,.04f)),g.dir(-q*.05f,-1,.16f),g.dir(-q,-.05f,-.12f),.62f);s.hand[i].spread=.015f;s.hand[i].pole=g.dir(q*(newLook()?.10f:.35f),-.1f,-1);}
    if(doing==Lean){s.lean=.40f;s.tilt=.10f;s.hips=g(e*.03f,Person::hips(w)-.012f*H,-.02f);for(int i=0;i<2;++i){const float q=i?-1.f:1.f;const V c=g(q*(.17f+.06f*i),railH,railD);s.hand[i]=hold(c,unit(g.dir(-q*.2f,-.25f,1)),{0,-1,0},railR,k,g.r);s.hand[i].pole=g.dir(q,-.6f,-.3f);}}
    if(doing==Tell){s.talk=.7f;const int how=newLook()?int(rnd(int(seed),160)*7.99f):0,a=int(seed>>2&1);const float q=a?-1.f:1.f;HandPose& h=s.hand[a];HandPose& o=s.hand[1-a];      // the open palm; a hand on the breast; both hands apart, as if they held the thing; a fist on the hip; one hand low, palm in; both hands hang and only the head speaks
        if(how<2){h=rest(g(q*.31f*k,s.hips.y+.070f*H,.20f*k),g.dir(q*.34f,.10f,1),g.dir(-q*.55f,.83f,.1f),.66f);h.spread=.02f;h.pole=g.dir(q*.5f,-1,-.6f);}
        else if(how==2){h=rest(g(q*.125f*k,s.hips.y+.165f*H,.175f*k+wide),g.dir(-q*.86f,.42f,-.10f),g.dir(-q*.1f,.05f,-1),.42f);h.spread=.05f;h.pole=g.dir(q*.8f,-.8f,-.2f);}
        else if(how==3){for(int i=0;i<2;++i){const float e_=i?-1.f:1.f;HandPose& b=s.hand[i];b=rest(g(e_*.165f*k,s.hips.y+(i==a?.095f:.070f)*H,.235f*k+wide),g.dir(-e_*.22f,.18f,1),g.dir(-e_,.12f,.1f),.72f);b.spread=.04f;b.pole=g.dir(e_*.6f,-1,-.5f);}}
        else if(how<6){if(how==5){h=rest(g(q*.245f*k,s.hips.y+.030f*H,.205f*k+wide*.5f),g.dir(-q*.10f,-.16f,1),g.dir(-q,.10f,.05f),.85f);h.spread=.01f;h.pole=g.dir(q*.35f,-1,-.7f);}
            else{h=rest(g(q*.235f*k,s.hips.y+.125f*H,.215f*k+wide*.5f),g.dir(-q*.18f,.62f,.75f),g.dir(-q*.75f,.10f,-.55f),1.02f);h.spread=.01f;h.pole=g.dir(q*.45f,-1,-.4f);}
            o=rest(g(-q*(.190f*k+wide),s.hips.y+.040f*H,.030f*k),g.dir(q*.35f,-.60f,.72f),g.dir(q,-.10f,-.25f),1.25f);o.spread=0;o.pole=g.dir(-q,-.05f,-.75f);}}
    const float held=newLook()&&(doing==Wait||doing>Wait)?rnd(int(seed),130):-1;       // what the hands of somebody who waits do: folded, one in the pocket, both, behind the back, hanging
    if(doing==Wait){const bool low=d.odds(.62f);if(held<.30f)clasp(s,w,g,low);}
    if(held>=.30f||(held>=0&&doing!=Wait)){for(int i=0;i<2;++i){const float q=i?-1.f:1.f;HandPose& h=s.hand[i];h.curl=.92f;h.spread=0;
        if(held<.52f&&(i==int(seed>>1&1)||held<.36f)){h=rest(g(q*(.150f*k+wide*.8f),s.hips.y-.004f*H,.050f*k),g.dir(-q*.30f,-1,.12f),g.dir(-q,-.05f,-.2f),1.2f);h.grip.on=true;h.pole=g.dir(q*.55f,-.1f,-1);}
        else if(held>=.52f&&held<.74f){h=rest(g(q*.050f*k,s.hips.y+(i?.022f:.034f)*H,-(.158f+.012f*i)*k-wide),g.dir(-q,-.45f,-.05f),g.dir(q*.1f,.1f,-1),1.1f);h.grip.on=true;h.pole=g.dir(q,-.2f,-.75f);}}}
    if(doing==Carry){s.lean=-.10f;for(int i=0;i<2;++i){const float q=i?-1.f:1.f;s.hand[i]=rest(g(q*.185f*k,s.hips.y+.06f*H,.30f*k),g.dir(-q*.45f,-.25f,1),g.dir(-q*.6f,1,0),.55f);s.hand[i].pole=g.dir(q*.4f,-1,-.5f);}}
    if(doing==Stroll){const float st=.175f*H*w.leg_();s.hips=g(0,Person::hips(w)-.010f*H,0);s.roll=0;s.lean=.07f;s.foot[on]=g(e*.045f,0,st);s.heel[on]=0;s.foot[1-on]=g(-e*.045f,0,-st);s.heel[1-on]=.55f;s.toe[1-on]=-e*.1f;for(int i=0;i<2;++i){const float q=i?-1.f:1.f,sw=i==on?-1.f:1.f;s.hand[i]=rest(g(q*.20f*k,s.hips.y-.045f*H,sw*.20f*k),g.dir(-q*.1f,-1,sw*.45f+.15f),g.dir(-q,0,-.2f),.5f);s.hand[i].pole=g.dir(q*.25f,-.1f,-1);}}
    return s;}
// ---- hands and bodies that work: change a Stance made above ----------------------------------------------------------------------
inline void pointing(Stance& s,int i,V from,V to){HandPose h;h.f=unit(to-from);h.wrist=from;const V side=cross(h.f,V{0,1,0});h.n=unit(V{0,-1,0}+side*(i?.35f:-.35f));h.curl=1.25f;h.point=true;h.pole={0,-1,0};s.hand[i]=h;}
// The palm lies on a flat top at `at` (middle of the palm), fingers along f, the heel of the hand a little up.
inline void flat(Stance& s,int i,V at,V f,float u,V pole){HandPose h;h.f=unit(V{f.x,-.06f,f.z});h.n={0,-1,0};h.curl=.07f;h.spread=.16f;h.wrist=at-h.f*(.055f*u)+V{0,.0155f*u,0};h.pole=pole;s.hand[i]=h;}
// Forearms on a rail: the elbows lie on it, the back bends until the shoulders are an upper arm away from them, the hips stay behind the feet.
inline Stance forearms(const Who& w,V at,float yaw,float railH,float railD,float railR,V look,uint32_t seed){
    Stance s=standing(w,at,yaw,Lean,look,seed,railH,railD,railR);const float H=w.tall,k=H/1.72f;const Turn g(at,yaw);const float y=railH+railR+.0225f*H;s.hips=g((seed&1?-1.f:1.f)*.03f,Person::hips(w)-.016f*H,-.05f);float best=9;Stance out=s;
    for(int j=0;j<26;++j){s.lean=.25f+.035f*j;s.tilt=.12f+.35f*s.lean*.5f;for(int i=0;i<2;++i){const float e=i?-1.f:1.f;s.hand[i]=rest(g(e*.055f*k,y+.006f,railD+.20f*k+.025f*i),g.dir(-e*.65f,-.35f,.75f),g.dir(-e*.35f,-1,0),.45f);s.hand[i].pole=g.dir(e*.8f,-.55f,-.7f);}
        const Person p(w,s,-1);float miss=0;for(int i=0;i<2;++i){const V m=mix(p.el[i],p.wr[i],.35f);miss+=std::abs(m.y-y)+.5f*std::abs(dot(m-at,g.f)-railD);}if(miss<best){best=miss;out=s;}}
    return out;}
// A load in one hand: the body leans away from it, the arm hangs straight. grip: middle of the handle at the hand's height, returned for the thing.
inline void carrying(Stance& s,const Who& w,int i,float out,float r,V* grip){const float H=w.tall,k=H/1.72f,e=i?-1.f:1.f;const Turn g({s.hips.x,0,s.hips.z},s.yaw);s.roll=-e*.11f;s.twist*=.4f;const V c=g(e*(.17f*k+out),s.hips.y-.105f*H,.03f);s.hand[i]=hold(c,V{0,-1,0}+g.r*(-e*.02f),g.r*(-e),r,k,g.f);s.hand[i].pole=g.dir(e*.2f,-.1f,-1);if(grip)*grip=c;}
// Both hands on the end handles of a heavy box on the ground: knees bent, back long, one foot ahead. a, b: the handles, right then left.
inline Stance lifting(const Who& w,V at,float yaw,V a,V b,float r,V look,uint32_t seed){
    Stance s=standing(w,at,yaw,Wait+9,look,seed);s.firm=false;const float H=w.tall,k=H/1.72f;const Turn g(at,yaw);const V h[2]={a,b};float best=9;Stance out=s;for(int j=0;j<30;++j)for(int q=0;q<6;++q){s.hips=g(0,Person::hips(w)*(.92f-.017f*j),-.16f-.02f*q);s.lean=.45f+.09f*q;s.tilt=s.lean*.55f;s.roll=0;s.twist=0;
        for(int i=0;i<2;++i){const float e=i?-1.f:1.f;s.foot[i]=g(e*.17f*k,0,i==int(seed&1)?.10f:-.08f);s.toe[i]=e*.32f;s.heel[i]=0;const V along=unit(V{g.f.x,0,g.f.z});s.hand[i]=hold(h[i],V{0,-1,0}+g.r*(-e*.25f),g.r*(-e)+V{0,.25f,0},r,k,along);s.hand[i].pole=g.dir(e*.5f,-.1f,-1);}
        const Person p(w,s,-1);float miss=.10f*std::abs(s.lean-.65f);for(int i=0;i<2;++i)miss+=len(p.wr[i]-s.hand[i].wrist)*4+.4f*std::abs(len(p.wr[i]-p.sh[i])-.300f*H);if(miss<best){best=miss;out=s;}}
    return out;}
// ---- movement ----------------------------------------------------------------------------------------------------------------------
// The step comes from the engine's own rule (habitat-gait.hpp, step): gait counts cycles of one leg, and during the first 60% of a cycle
// the foot moves back exactly as fast as the body goes ahead, so on the ground it stands still. New here: toes that bend, hips and arms.
inline float cycle(float speed){return std::clamp(.57f+.57f*speed,.85f,1.48f);}      // metres per cycle, as the simulator counts them
inline float turnOf(float x){return x-std::floor(x);}
inline void footfall(float t,float speed,float H,float& ahead,float& up,float& heel){const float w=ease(0,.41f,speed),sw=sat((t-.6f)/.4f),k=H/1.81f,lift=same::sin(sw*3.14159265f);ahead=(.268f-t+ease(0,1,sw))*cycle(speed)*w;up=.080f*lift*lift*k*w;heel=t>.6f?.53f-.751f*ease(.14f,.946f,sw):-.221f*(1-ease(0,.087f,t))+.53f*ease(.413f,.600f,t);heel*=w;}
// Nobody stands on legs that are too long: the hips come down until both feet are within reach.
// firm: somebody who stands. The knee of the bearing leg is then nearly straight, and calling this again changes nothing (each call used to take 9 mm off: everybody stood as if about to sit down).
inline void settle(const Who& w,Stance& s){const float H=w.tall,l=.481f*H*w.leg_()*(s.firm&&w.age<64?.9965f:.985f),soft=(s.firm?.006f:.022f)*H;const Frame p=Person::frame(s.hips,s.yaw,s.tilt,s.roll*.6f);float low=s.firm?1e6f:s.hips.y;for(int i=0;i<2;++i){V a;Person::sole(s,i,H,a);const V h=p.turn({(i?-1.f:1.f)*.050f*H*mix(.95f,1.1f,(w.shape+1)/2),-.022f*H,0});const float x=s.hips.x+h.x-a.x,z=s.hips.z+h.z-a.z,y=a.y+std::sqrt(std::max(.01f,l*l-x*x-z*z))-h.y;low=low>1e5f?y:smin(low,y,soft);}s.hips.y=low;}
inline Stance walking(const Who& w,V at,float yaw,float gait,float speed,V look){
    const float H=w.tall,k=H/1.72f,go=ease(0,.41f,speed),old=ease(62,84,w.age);Stance s;const Turn g(at,yaw);s.yaw=yaw;s.look=look;float reach[2],late[2];for(int i=0;i<2;++i){const float e=i?-1.f:1.f;float up,heel;footfall(turnOf(gait+(i?0:.5f)),speed,H,reach[i],up,heel);s.foot[i]=g(e*mix(.062f,.046f,go)*k,up,reach[i]);s.heel[i]=heel;s.toe[i]=e*mix(.14f,.07f,go);float u1,h1;footfall(turnOf(gait+(i?0:.5f)-.035f),speed,H,late[i],u1,h1);}
    const float a=6.2831853f*gait,sway=.018f*same::sin(a)*go*k;s.hips=g(-sway,Person::hips(w)-.004f*H-.012f*go*k*(1+same::cos(2*a-.63f))*.5f,0);s.roll=-.045f*same::sin(a)*go;s.twist=.24f*std::clamp((late[0]-late[1])/.6f,-1.f,1.f);s.lean=mix(.03f,.075f,go)+.16f*old;s.tilt=.03f;s.smile=.15f;
    for(int i=0;i<2;++i){const float e=i?-1.f:1.f,sw=(late[1-i]-late[i])*.36f*(1-.35f*old);s.hand[i]=rest(g(e*((.215f-.05f*std::max(0.f,sw))*k+(w.coat>0?.030f+w.thick:0.f)),s.hips.y-.050f*H+.42f*sw*sw+.10f*std::max(0.f,sw),.03f+sw),g.dir(-e*.10f,-1,.18f+1.1f*sw),g.dir(-e,0,-.2f),.42f);s.hand[i].pole=g.dir(e*.28f,-.1f,-1);}
    settle(w,s);return s;}
// What nobody notices until it is missing: breath, lids, quick eyes, the mouth and hand of a speaker, the slow change of weight.
// Everything is a smooth function of time and of the person's own number; feet and hands that hold something stay where they are.
// free: 1 for somebody who stands without holding on to anything but himself. Every 5 to 9 s the weight goes over to the other leg or back, now and then the head
// turns to something else (glance: only that, for people who sit or lean). Hands and what they hold go along; `moved` says how far, for things drawn at a place of their own.
inline Stance living(Stance s,const Who& w,double time,float free=0,float glance=-1){if(glance<0)glance=free;const float speaks=sat(s.talk*1.43f);      // as given: further down the voice falls to nothing between words, and the head jumped
    const double c=time+double(w.seed%1121)*.321;const auto wave=[&](float f,float p){return float(same::sin(c*f+p+w.seed%13));};      // the clock is never wound back: at 4096 s everybody jumped by up to 9 mm, a hand by 50
    s.breath=.0034f*wave(1.41f,0)*w.tall/1.72f;
    const float beat=turnOf(float(std::fmod(c*(.21+.0021*(w.seed%31)),1.)));s.blink=std::max(s.blink,1-ease(0,1,std::abs(beat-.52f)*40));const double scan=c*(1.15+.03*(w.seed%17));const double whole=std::floor(scan);const int n=int(std::fmod(whole,1e9));const float f=ease(.86f,1.f,float(scan-whole));
    auto spot=[&](int j,int q){return rnd(j,int(w.seed),q)-.5f;};const float far=len(s.look-s.hips);s.look=s.look+V{mix(spot(n,1),spot(n+1,1),f),mix(spot(n,2),spot(n+1,2),f)*.6f,mix(spot(n,3),spot(n+1,3),f)}*(.13f*far);
    if(s.talk>0){const float some=sat(s.talk*2.5f),say=sat(.5f+.8f*wave(.55f,1));s.talk*=say*sat(.50f+.33f*wave(16.7f,0)+.20f*wave(23.9f,2));const float m=some*say*(.6f+.4f*wave(1.9f,0));const int up=s.hand[1].wrist.y>s.hand[0].wrist.y+.05f&&!s.hand[1].grip.on?1:0;const float hung=newLook()&&s.hand[up].wrist.y<s.hips.y-.02f?.15f:1.f;if(HandPose& h=s.hand[up];!h.grip.on){h.wrist=h.wrist+V{.030f*some*wave(1.7f,0),.045f*m,.020f*some*wave(2.3f,1)}*hung;h.f=unit(h.f+V{0,.35f*m*hung,0});h.curl*=1-.35f*m*hung;}s.look.y+=.05f*far*.3f*wave(2.1f,0)*say*some;}
    const int me=int(w.seed);const auto every=[&](double length,int q_,int& n_){const double at=c/length+rnd(me,q_)*50.,whole_=std::floor(at);n_=int(std::fmod(whole_,1e9));return float(at-whole_);};
    if(s.hips.y>.44f*w.tall&&len(s.foot[0]-s.foot[1])<.40f){const Turn g(s.hips,s.yaw);const float q=wave(.37f,0)+.5f*wave(.23f,1);s.hips=s.hips+g.r*(.009f*q)+g.f*(.005f*wave(.31f,2));s.roll+=.018f*q;settle(w,s);
        if(free>0){int m=0;const float long_=5+4*rnd(me,101),u=every(long_,102,m),from=rnd(m,me,103),next=rnd(m+1,me,103),over=mix(from,next,ease(1-1.5f/long_,1,u))*free;const V was=s.hips,to=(s.foot[0]+s.foot[1])*.5f-s.hips;const float side=dot(to,g.r),ahead=dot(to,g.f);
            s.hips=s.hips+g.r*(1.05f*side*over+.007f*free*wave(.93f,3))+g.f*(.25f*ahead*over+.006f*free*wave(.71f,4));const float bend=.5f;/* the same for all: hands that hold on do not give way to the cloth, and a grip that opens must not turn the trunk */s.roll*=1-.95f*bend*over;s.twist*=1-.8f*bend*over;settle(w,s);s.moved=s.hips-was;for(int i=0;i<2;++i){HandPose& h=s.hand[i];h.wrist=h.wrist+s.moved;h.grip.a=h.grip.a+s.moved;h.grip.b=h.grip.b+s.moved;}
        }}
    if(glance>0){int l=0;const float gap=3.6f+3*rnd(me,104),v=every(gap,105,l),stay=.7f+1.1f*rnd(l,me,106),some=rnd(l,me,107)<.75f?1.5f:0.f,where=rnd(l,me,108)-.5f;
        const float turn=some*where*(1-.55f*speaks)*glance*ease(.4f/gap,.95f/gap,v)*(1-ease((.95f+stay)/gap,(1.55f+stay)/gap,v));
        const V d=s.look-s.hips;const float co=same::cos(turn),si=same::sin(turn);s.look=s.hips+V{d.x*co+d.z*si,d.y,d.z*co-d.x*si};}
    return s;}
// The trunk with what hangs on it, without arms: distance, for keeping hands and forearms out of the cloth.
inline float trunkOf(const Person& p,V v){const float H=p.H;const Tailor& c=p.ct;float d=p.draped(v)-(p.w.coat>0?c.easy:.012f*p.k);if(p.w.coat>0){float q[2];for(int i=0;i<2;++i)q[i]=p.w.coat<.5f?bone(v,p.hip[i],c.end[i],.069f*H-p.narrow,.072f*H-.5f*p.narrow):smin(bone(v,p.hip[i],p.kn[i],.069f*H-p.narrow,.070f*H),bone(v,p.kn[i],c.end[i],.070f*H,.076f*H),.05f*H);for(int i=0;i<2;++i)q[i]=smin(q[i],bone(v,p.hip[i],c.drop[i],.066f*H-p.narrow,c.wide),.03f*H);d=smin(d,smin(q[0],q[1],.16f*H)-p.w.thick*.6f,.06f*H);}
    if(p.w.skirt)for(int i=0;i<2;++i)d=std::min(d,bone(v,p.hip[i],p.kn[i],.070f*H,.070f*H));else for(int i=0;i<2;++i)d=std::min(d,bone(v,p.hip[i],p.kn[i],.055f*H,.045f*H));return d;}
// Arms that hold nothing give way to the cloth: hand and elbow move outwards as far as needed, a smooth answer to a smooth pose.
inline Stance clearArms(const Who& w,Stance s){const float k=w.tall/1.72f;for(int turn=0;turn<4;++turn){const Person p(w,s,-1);bool any_=false;for(int i=0;i<2;++i){HandPose& h=s.hand[i];if(h.grip.on)continue;float need=0;V way;
            const V at[5]={mix(p.el[i],p.wr[i],.45f),mix(p.el[i],p.wr[i],.75f),p.wr[i],p.wr[i]+unit(h.f)*(.085f*k),p.wr[i]+unit(h.f)*(.150f*k)+unit(h.n)*(.052f*k*h.curl)};const float room[5]={.034f,.032f,.028f,.030f,.030f};
            for(int j=0;j<5;++j){const float e=room[j]*k+(j<3&&w.coat>0?p.ct.arm*.6f:0.f)-trunkOf(p,at[j]);if(e>0){V o=at[j]-p.pel.o;o=o-p.pel.y*dot(o,p.pel.y);way=way+unit(o)*e;need=std::max(need,e);}}
            if(need>0){any_=true;const V u=unit(way);const float push=need*h.loose;h.wrist=h.wrist+u*(push*.95f);h.pole=unit(h.pole)+p.pel.x*((i?-1.f:1.f)*push*(newLook()?2.f:6.f));}}if(!any_)break;}return s;}
// From the engine's record of a person (civic::Actor): the same action, step and clock that the simulator gives. The engine looks along +z,
// this file along -z: turn the frame by half a circle about y. Actions in the engine's order.
enum Act {Travel,Waits,Talks,Boards,Sits,Carries,Inspects,Directs,Cranes,Repairs};
inline Stance acting(const Who& w,int action,float gait,float speed,double time,float seat=.444f){
    const V ahead{0,1.45f,-4};Stance s;if(action==Sits)s=sitting(w,{0,0,0},0,seat,.72f,.30f,w.seed%3?Listen:Tell,{(w.seed&1?.8f:-.8f),1.15f,-.9f},w.seed);else if(speed>.05f)s=walking(w,{0,0,0},0,gait,speed,ahead);else s=standing(w,{0,0,0},0,action==Talks?Tell:action==Waits?(w.seed%3?Wait:Stroll+9):Wait+9,action==Talks?V{(w.seed&2?.7f:-.7f),1.5f,-1.1f}:ahead,w.seed);
    if(action==Carries){const float k=w.tall/1.72f;for(int i=0;i<2;++i){const float e=i?-1.f:1.f;s.hand[i]=rest({e*.185f*k,s.hips.y+.06f*w.tall,-.30f*k},{-e*.45f,-.25f,-1},{-e*.6f,1,0},.55f);s.hand[i].pole={e*.4f,-1,.5f};}s.lean=-.08f;s.twist*=.3f;}
    if(action==Directs){s.hand[0]=rest({.42f,1.02f*w.tall*.98f,-.16f},{.1f,1,-.1f},{0,0,-1},.15f);s.hand[0].pole={1,-.6f,0};}
    if(action==Inspects||action==Repairs||action==Cranes){s.look={0,1.0f,-.55f};s.lean=.16f;for(int i=0;i<2;++i){const float e=i?-1.f:1.f;s.hand[i]=rest({e*.12f,.62f*w.tall,-.34f},{-e*.35f,.35f,-1},{-e,.3f,.2f},.6f);s.hand[i].pole={e*.7f,-1,.2f};const double beat=time*(1.15+.3*rnd(int(w.seed),111))+rnd(int(w.seed),112)*6.283+i*2.1;s.hand[i].wrist=s.hand[i].wrist+V{.030f*float(same::sin(beat)),.018f*float(same::sin(beat*1.7+1)),.026f*float(same::cos(beat))};}}
    if(action!=Sits)settle(w,s);const float calm=1-ease(0,.05f,speed);return living(s,w,time,action==Waits||action==Talks||action==Inspects||action==Repairs?calm:0.f,action==Sits?1.f:-1.f);}
}
