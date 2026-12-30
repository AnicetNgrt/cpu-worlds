#pragma once
// BUILDING COLOUR, one function for walls, roofs, wood, paint and paving of every place (A234). Interface and rules: civ/colour/BUILDING.md
// Values are linear reflectance of the clean dry thing by daylight, no light in them. Only + - * / and sqrt: the same number on every machine.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
namespace building_ {
struct C {double x=0,y=0,z=0;template<class V> operator V()const{return V{x,y,z};}};
inline C operator*(C a,double k){return {a.x*k,a.y*k,a.z*k};}
inline C mix(C a,C b,double t){return {a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t};}
inline double lum(C a){return .2126*a.x+.7152*a.y+.0722*a.z;}
inline double fit(double x){return x<0?0:x>1?1:x;}
inline double soft(double x){x=fit(x);return x*x*(3-2*x);}
inline unsigned hash(unsigned a,unsigned b){unsigned h=a*0x9e3779b1u^b*0x85ebca6bu;h^=h>>15;h*=0x2c1b3c6du;h^=h>>12;h*=0x297a2d39u;return h^h>>15;}
inline double luck(unsigned a,unsigned b){return hash(a,b)/4294967296.;}
// ---- what the ground gives. The names are common with the ground (aed957).
enum Rock {Granite,Gneiss,Schist,Slate,Basalt,Tuff,Limestone,Chalk,Marble,Sandstone,RedSandstone,Shale,Clay,Coral,Laterite,Regolith,Sulphur,Loess,Rocks};
struct Stone {const char* name;C cut,skin;double lime,iron,clay;};      // cut: freshly dressed; skin: after a century in the open; lime: burns to plaster; iron: gives red and yellow earth; clay: gives brick and tile
inline const Stone& stone(int r){static const Stone t[Rocks]={
    {"granite",{.400,.375,.345},{.300,.285,.268},.05,.15,.3},{"gneiss",{.300,.298,.295},{.205,.208,.205},.05,.2,.2},{"schist",{.265,.275,.255},{.180,.190,.170},.05,.35,.25},{"slate",{.168,.177,.190},{.140,.147,.154},0,.15,.3},
    {"basalt",{.120,.120,.126},{.070,.068,.070},0,.3,.2},{"tuff",{.440,.385,.295},{.300,.262,.200},.1,.45,.3},{"limestone",{.600,.560,.465},{.420,.405,.355},1,.25,.3},{"chalk",{.760,.745,.690},{.620,.600,.535},1,.05,.2},
    {"marble",{.740,.730,.705},{.560,.560,.535},.9,.1,.1},{"sandstone",{.500,.385,.245},{.330,.262,.175},.2,.55,.5},{"redsandstone",{.455,.265,.175},{.330,.170,.108},.15,.9,.6},{"shale",{.200,.190,.175},{.150,.145,.132},.1,.3,.8},
    {"clay",{.450,.315,.170},{.390,.265,.125},.15,.6,1},{"coral",{.680,.625,.520},{.500,.475,.405},.95,.1,.05},{"laterite",{.400,.185,.095},{.280,.135,.075},0,1,.8},{"regolith",{.200,.185,.165},{.150,.140,.127},.05,.3,0},{"sulphur",{.560,.480,.170},{.360,.300,.150},.1,.8,.2},{"loess",{.530,.445,.300},{.480,.395,.255},.45,.4,.9}};return t[r<0||r>=Rocks?0:r];}
enum Wood {NoWood,Birch,Pine,Larch,Oak,Cedar,Palm,Bamboo,Drift,Woods};
struct Timber {const char* name;C fresh,grey;};
inline const Timber& timber(int w){static const Timber t[Woods]={{"none",{.42,.42,.41},{.33,.31,.28}},{"birch",{.600,.460,.290},{.390,.375,.345}},{"pine",{.560,.390,.205},{.345,.330,.300}},{"larch",{.480,.280,.130},{.300,.290,.270}},{"oak",{.350,.230,.125},{.270,.258,.232}},
    {"cedar",{.370,.185,.105},{.310,.300,.280}},{"palm",{.430,.310,.175},{.340,.320,.275}},{"bamboo",{.540,.440,.210},{.420,.385,.290}},{"drift",{.360,.330,.285},{.400,.390,.360}}};return t[w<0||w>=Woods?0:w];}
inline int hard(int rock){switch(rock){case Granite:case Gneiss:case Basalt:return 3;case Slate:case Schist:case Limestone:case Marble:case Sandstone:case RedSandstone:return 2;default:return 1;}}      // carts wear soft stone out: streets take the harder of the two (rule by a8ee)
// ---- pigments people can dig, burn or buy
enum Pigment {Limewash,YellowEarth,RedEarth,Umber,GreenEarth,Soot,Copperblue,Woad,Saffron,Oxblood,Pigments};
struct Paint {const char* name;C c;double iron,price,cold,hot;};        // iron: needs iron in the rock; price: below this wealth nobody has it; cold, hot: how much people of cold and of hot places like it on a wall
inline const Paint& paint(int p){static const Paint t[Pigments]={{"lime",{.780,.755,.690},0,0,.7,1.5},{"yellowearth",{.610,.425,.165},.4,0,1.1,.7},{"redearth",{.430,.165,.095},.5,0,1.2,.35},{"umber",{.260,.180,.115},.2,0,.5,.1},{"greenearth",{.330,.400,.265},.15,.2,.7,.4},
    {"soot",{.060,.058,.055},0,0,.5,0},{"copperblue",{.165,.365,.395},0,.5,.5,.6},{"woad",{.120,.185,.330},0,.35,.6,.5},{"saffron",{.660,.360,.070},.2,.55,.2,.5},{"oxblood",{.215,.050,.038},.3,.1,.9,.1}};return t[p<0||p>=Pigments?0:p];}
// ---- the place
struct Site {
    bool on=false;int rock=Granite,rock2=Slate,wood=Pine;      // rock: under the town; rock2: the second one within a day's cart, for roofs and dressings
    double warm=9,rain=800,sun=.5,snow=.2,salt=0;              // yearly mean C, mm a year, 0..1 clear sky, 0..1 of the year under snow, 0..1 sea spray
    double iron=-1;                                            // 0..1 rust in the SOIL round the place (ochre and red earth are dug there, not from the rock); -1: only what the rock gives
    double wealth=.4,age=.5;                                   // 0..1
    unsigned culture=1;                                        // the people: decides taste and order, never the material
    int air=1;                                                 // 0: no open air (moon, ark, tube): nothing bleaches, no rain marks, no moss
    double plate=0;                                            // 0..1: share of ship's plate and metal among the walls (settlers)
};
enum Part {Wall,Plastered,Bricks,Dressing,Roof,Frame,Door,Pave,Kerb,Cloth,Parts};
enum Order {EachHouse,EachStreet,OneTown};                     // who chooses the colour: the household, the lane together, the council
// Trodden soil of yards and lanes: weathered rock of the place, browner with iron, darker with rain.
inline C soilOf(const Site& s){const Stone& r=stone(s.rock);return mix(r.skin,{.275,.205,.128},.42+.3*std::max(r.iron,s.iron))*(1-.22*fit(s.rain/1400)*(s.air?1:0));}
inline int order(const Site& s){return int(luck(s.culture,901)*2.999);}
struct Coat {C c;double rough=.9;int pigment=-1,kind=0;};      // kind: which of the few choices of this part it is (for makers that change the form with it)
inline C varied(C c,unsigned house,unsigned piece,double much){const double a=luck(house,17)-.5,b=luck(piece,house^71u)-.5,h=luck(house,29)-.5;const double k=1+much*(.7*a+.5*b);return {c.x*k*(1+.10*much*h/.3),c.y*k,c.z*k*(1-.13*much*h/.3)};}
// Which pigment a household puts on its walls. Weighted by what the ground gives, the purse, the climate and the people's taste.
inline int choice(const Site& s,unsigned who,bool wood,double white=1){
    const Stone& r=stone(s.rock);const Stone& r2=stone(s.rock2);const double iron=std::max({r.iron,.6*r2.iron,s.iron}),lime=std::max({r.lime,.7*r2.lime,.55*s.wealth}),hot=fit((s.warm-4)/20);double w[Pigments],all=0;
    for(int p=0;p<Pigments;++p){const Paint& q=paint(p);double v=(q.cold+(q.hot-q.cold)*hot)*(p==Limewash?.35+1.2*lime:1)*(q.iron>iron?.12:1)*fit((s.wealth-q.price)*4+.12)*(.25+1.9*luck(s.culture,40u+unsigned(p)));
        if(p==Soot||p==Oxblood||p==Umber)v*=wood?1.6:.12;if(p==Copperblue||p==Woad||p==Saffron)v*=wood?1.7:.55;if(p==Limewash)v*=wood?.45:3.2*white;w[p]=v;all+=v;}
    double t=luck(who,53)*all;for(int p=0;p<Pigments;++p){t-=w[p];if(t<0)return p;}return Limewash;}
// How much of a pigment goes into the lime of a front: earths are cheap and take well; rose, green and blue stay pale.
inline double body(int p){switch(p){case YellowEarth:return .88;case RedEarth:return .62;case Umber:return .50;case GreenEarth:return .50;case Copperblue:case Woad:return .40;case Saffron:return .44;default:return .30;}}
inline unsigned chooser(const Site& s,unsigned house,unsigned street){const int o=order(s);if(o==EachStreet&&!street)return house;return luck(house,61)<.14?house*3u+1u:o==EachStreet?street*7u+s.culture:o==OneTown?s.culture*13u+unsigned(luck(house,67)*2.6):house;}      // one in seven does as it likes
// THE FUNCTION. house: one number a house; street: one number a lane (0 if unknown); piece: stone, sheet or board group.
// street: for Wall, Plastered, Bricks the lane (two houses in three follow it); for Roof the quarter (seven in eight take its covering). 0: every house for itself, as before.
inline Coat coat(const Site& s,int part,unsigned house,unsigned street=0,unsigned piece=0){
    const Stone& r=stone(s.rock);const Stone& r2=stone(s.rock2);const Timber& w=timber(s.wood);const double old=fit(s.age+.35*(luck(house,83)-.5)),bleach=s.air?.32*old*(.35+.9*s.sun):.05*old;const double purse=fit(s.wealth+.6*(luck(house,15)-.5)),tidy=street?.5+.5*(1-purse):1;const unsigned who=street?(luck(house,61)<.66?street*7u+s.culture:house*3u+1u):chooser(s,house,street);const bool washed=street&&luck(street,93)<.46+.55*s.wealth;Coat o;
    switch(part){
    case Wall:{      // bare stone: mostly the rock under the town, some houses from the second quarry; the skin grows with age
        const bool other=luck(house,5)<.10+.25*s.wealth;const Stone& q=other?r2:r;o.c=varied(mix(q.cut,q.skin,s.air?.85*old:.2*old),house,piece,.22);o.kind=other;
        if(luck(who,7)<(lum(r.cut)<.2?.8:.45)*std::max({r.lime,.7*r2.lime,.55*s.wealth})*(.4+.6*fit(s.rain/900))){o.c=mix(o.c,paint(Limewash).c,.72-.45*old);o.kind=2;o.pigment=Limewash;}
        if(washed&&luck(house,95)<.86){const int p=choice(s,who,false,.30);const C lime=mix(paint(Limewash).c,r.cut,.2),wash=p==Limewash?lime:mix(lime,paint(p).c,body(p)*(.70+.45*purse));o.c=varied(mix(mix(q.cut,q.skin,.5*old),wash,fit(.95-.42*old*tidy)),house,piece,.10);o.kind=2;o.pigment=p;}break;}      // a lane that washes its fronts: one pigment, thin where nobody pays for a new coat      // limewash against the rain, worn thin
    case Plastered:{const int p=choice(s,who,false,street?.30:1);o.pigment=o.kind=p;const C lime=mix(paint(Limewash).c,r.cut,.22);const double strong=p==Limewash?1:street?body(p)*(.70+.35*purse+.16*luck(who,11)):.30+.30*s.wealth+.16*luck(who,11);o.c=varied(mix(mix(lime,paint(p).c,strong),mix(lime,{.60,.575,.52},.5),bleach*tidy),house,piece,.13);break;}
    case Bricks:{const Stone& q=r.clay>=r2.clay?r:r2;const double hot=luck(who,13);const C red{.390,.150,.085},buff{.520,.380,.215},dark{.185,.088,.070};o.c=mix(red,buff,fit(1.6*q.lime));if(hot>.80){o.c=mix(o.c,dark,.7);o.kind=1;}else if(hot<.22){o.c=mix(o.c,buff,.45);o.kind=2;}o.c=varied(mix(o.c,mix(o.c,{.42,.38,.33},.5),.6*bleach),house,piece,.20);
        if(luck(who,71)<std::clamp(.22+(.5-q.clay),.08,.5)){const int p=choice(s,who,false,street?.45:1);o.kind=3;o.pigment=p;const C lime=mix(paint(Limewash).c,r.cut,.25);o.c=varied(mix(p==Limewash?lime:mix(lime,paint(p).c,.28+.25*s.wealth),{.50,.46,.40},.35*old),house,house,.12);}break;}      // where clay is scarce, brick is thin and soft: it gets limewash, some of it tinted
    case Dressing:{const Stone& q=lum(r2.cut)>lum(r.cut)?r2:r;o.c=varied(mix(q.cut,q.skin,s.air?.6*old:.1),house,piece,.10);break;}
    case Roof:{      // split stone, tile, shingle, reed, turf (soil and what the planet sows on it), sheet
        const double tile=std::max(r.clay,r2.clay)*(1-.6*s.snow),split=(s.rock==Slate||s.rock2==Slate||s.rock==Schist||s.rock2==Schist||s.rock==Gneiss)?1.2:.1,wood=s.wood==NoWood?0:s.wood==Palm||s.wood==Bamboo?.1:.7*fit(s.rain/700),reed=fit((s.warm-12)/8)*fit(s.rain/900)*(1-s.wealth),turf=s.air?fit((10-s.warm)/10)*fit(s.rain/500)*(1-.7*s.wealth):0,sheet=.16+.3*s.wealth+s.plate+(s.air?0:1);
        double v[6]={split,tile,wood,reed,turf,sheet},all=0;for(int i=0;i<6;++i){v[i]*=.5+luck(s.culture,70u+unsigned(i));all+=v[i];}const unsigned kin=street&&luck(house,89)<.88?street*11u+5u:house;double t=luck(kin,19)*all;int k=0;for(;k<5;++k){t-=v[k];if(t<0)break;}o.kind=k;
        const Stone& q=s.rock==Slate||s.rock==Schist||s.rock==Gneiss?r:r2;const C sheets[4]={{.33,.33,.32},{.20,.23,.25},{.27,.125,.08},{.19,.28,.23}};
        o.c=k==0?mix(q.cut,q.skin,.7*old):k==1?mix(C{.320,.160,.105},C{.400,.285,.190},luck(kin,23)*.7+.4*bleach):k==2?mix(w.fresh,w.grey,s.air?fit(.25+old):.1):k==3?mix(C{.46,.35,.18},C{.27,.245,.20},old):k==4?C{.200,.165,.092}:mix(sheets[int(luck(kin,31)*3.99)],C{.42,.41,.38},.4*bleach);o.c=varied(o.c,house,piece,.18);o.rough=k==5?.5:.9;break;}
    case Frame:{o.c=varied(mix(w.fresh,w.grey,s.air?fit(.12+old*(.55+.7*s.sun)+.2*fit(s.rain/1500)):.1*old),house,piece,.22);if(luck(who,37)<.32*fit(s.rain/1000)*(1-fit((s.warm-14)/8))){o.c=mix(o.c,paint(luck(s.culture,39)<.5?int(Soot):int(Oxblood)).c,.72);o.kind=1;}break;}      // tar and oxblood where it rains
    case Door:{const int p=choice(s,hash(house,97),true);o.pigment=o.kind=p;o.c=varied(mix(paint(p).c,mix(w.grey,paint(p).c,.4),.8*bleach),house,piece,.10);o.rough=.6;break;}
    case Pave:{const int h=hard(s.rock),h2=hard(s.rock2);const Stone& q=h2>h||(h2==h&&lum(r.cut)<.20&&lum(r2.cut)>lum(r.cut))?r2:r;o.c=varied(mix(q.cut,q.skin,.25+.35*old),piece,piece,.24);if(luck(piece,41)<.12)o.c=varied(mix(r2.cut,r2.skin,.4),piece,piece,.1);break;}
    case Kerb:{const Stone& q=s.rock==Granite||s.rock==Basalt||s.rock==Gneiss?r:r2;o.c=varied(mix(q.cut,q.skin,.5),piece,piece,.16);break;}
    case Cloth:{const int p=choice(s,hash(house,103),true);o.pigment=o.kind=p;const C raw{.56,.50,.40};o.c=varied(mix(raw,paint(p).c,p==Limewash?.6:.78),house,piece,.12);o.c=mix(o.c,{.58,.54,.47},bleach);o.rough=.95;break;}
    }
    o.c={std::clamp(o.c.x,.02,.86),std::clamp(o.c.y,.02,.86),std::clamp(o.c.z,.02,.86)};return o;}
// ---- wear, for makers that do not draw through wall.hpp, way.hpp or wood.hpp (those have it already: do not add it twice)
struct Where {double foot=9,sill=9,edge=9,hand=0,up=0,sunny=.5,spot=.5;};      // metres above the ground, below the ledge or sill above, to the nearest outer edge; hand 0..1; up: 1 roof, 0 wall; sunny 0..1; spot: YOUR smooth noise 0..1 of about .7 m that already fades to .5 below two pixels
inline C worn(const Site& s,int part,C c,const Where& q){
    const Stone& r=stone(s.rock);const bool wood=part==Frame||part==Door;const double wet=s.air?fit(s.rain/1400):0,a=.35+.65*s.age,n=.45+1.1*q.spot;
    const auto fall=[](double d,double l){const double x=d<0?0:d/l;return 1/(1+x+.5*x*x+x*x*x/6);};
    if(s.air){c=mix(c,mix(c,{.62,.59,.53},.55),fit(.42*s.sun*s.age*(q.up>.5?1:.55)*(.35+1.3*q.sunny)*(wood?1.2:1)));                  // the sun takes the colour, more on roofs and on the sunny side
        c=c*(1-.34*wet*a*n*fall(q.sill,.55)*(1-q.up));c=mix(c,{.075,.095,.036},fit(.75*wet*(1-q.sunny)*a*(1.6*q.spot-.45))*(q.up>.5?.8:fall(q.foot,.8)));}      // runs under sills; moss where it is wet and dark
    c=mix(c,mix(r.skin,{.10,.085,.062},.5),fit(.62*(s.air?.3+.7*wet:.35)*n*fall(q.foot,.22))*(1-q.up));                                 // splashed soil at the foot, in the colour of the ground here
    if(s.salt>0)c=mix(c,{.62,.61,.58},fit(.35*s.salt*n*fall(std::fabs(q.foot-.5),.25))*(1-q.up));                                      // salt line
    const C under=wood?timber(s.wood).grey:mix(r.cut,r.skin,.4);c=mix(c,under,fit(.8*a*(.3+1.1*q.spot)*fall(q.edge,.018)));               // paint and skin gone at the edge: what is below shows
    return mix(c,{c.x*.62,c.y*.56,c.z*.48},.6*fit(q.hand));}
// ---- one line in the settings of a place:  PERI_CIV_TONE="rock=sandstone rock2=slate wood=larch warm=3 rain=900 sun=.6 snow=.4 salt=0 wealth=.4 age=.6 culture=7 air=1 plate=0"
inline bool read(const char* e,Site& s){
    if(!e||!*e)return false;
    s=Site{};s.on=true;char k[24],v[24];int n=0;while(*e){while(*e==' '||*e==',')++e;if(!*e)break;if(std::sscanf(e,"%23[^= ,]=%23[^ ,]%n",k,v,&n)<2)return false;e+=n;bool ok=true;const double x=std::atof(v);
    const auto rock_=[&](int& to){for(int i=0;i<Rocks;++i)if(!std::strcmp(v,stone(i).name)){to=i;return true;}return false;};
    if(!std::strcmp(k,"rock"))ok=rock_(s.rock);else if(!std::strcmp(k,"rock2"))ok=rock_(s.rock2);else if(!std::strcmp(k,"wood")){ok=false;for(int i=0;i<Woods;++i)if(!std::strcmp(v,timber(i).name)){s.wood=i;ok=true;}}
    else if(!std::strcmp(k,"warm"))s.warm=x;else if(!std::strcmp(k,"rain"))s.rain=x;else if(!std::strcmp(k,"sun"))s.sun=x;else if(!std::strcmp(k,"snow"))s.snow=x;else if(!std::strcmp(k,"salt"))s.salt=x;else if(!std::strcmp(k,"iron"))s.iron=x;else if(!std::strcmp(k,"wealth"))s.wealth=x;else if(!std::strcmp(k,"age"))s.age=x;
    else if(!std::strcmp(k,"culture"))s.culture=unsigned(x);else if(!std::strcmp(k,"air"))s.air=int(x);else if(!std::strcmp(k,"plate"))s.plate=x;else ok=false;if(!ok)return false;}return true;}
}
