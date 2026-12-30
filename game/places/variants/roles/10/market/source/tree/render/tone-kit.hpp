#pragma once
// The kit's materials (civ/structure/bodies.hpp) through the one building colour. A look that is already drawn (joints, stains, wear, near or stored) keeps all of that:
// only its base colour is exchanged, by the ratio new to old. So near and far stay the same thing, and light, reflections and bounced light take the same colour.
// Include behind civ/structure/bodies.hpp and wall.hpp.
#include <type_traits>
#include "tone-building.hpp"
namespace building {
inline const Site& here(){static const Site s=[]{Site q;const char* e=std::getenv("PERI_CIV_TONE");if(e&&*e&&!read(e,q)){std::fprintf(stderr,"bad PERI_CIV_TONE: %s\n",e);std::exit(2);}return q;}();return s;}
inline C ground(){const Stone& r=stone(here().rock);return mix(r.cut,r.skin,.35*(.4+here().age));}      // Weather::stone of the place
template<class P> inline P yard(P c,P was){if(!here().on)return c;const C to=soilOf(here());return P{std::min(.86,c.x*to.x/std::max(.01,double(was.x))),std::min(.86,c.y*to.y/std::max(.01,double(was.y))),std::min(.86,c.z*to.z/std::max(.01,double(was.z)))};}      // was: the kit's own yard soil
template<class P> inline P floorOf(P c){if(!here().on)return c;const C to=soilOf(here());const double k=std::clamp(lum({double(c.x),double(c.y),double(c.z)})/.33,.45,1.35);return P{to.x*k,to.y*k,to.z*k};}      // rammed floor of a yard that belongs to a house
inline int partOf(int mat){switch(mat){case civ::WallLow:case civ::WallUp:case civ::Lime:case civ::Sand:case civ::Rock:case civ::Ashlar:case civ::Quarry:return Wall;case civ::Granite:return Dressing;case civ::Ochre:case civ::Rose:case civ::Pale:case civ::Sage:case civ::White:case civ::Plaster:case civ::Clay:case civ::Bone:case civ::Tuff:return Plastered;case civ::Brick:return Bricks;
    case civ::Timber:case civ::Bark:return Frame;case civ::Coat:return Door;case civ::Wool:case civ::Indigo:case civ::Saffron:case civ::Olive:return building::Cloth;case civ::Pave:return building::Pave;default:return -1;}}
inline C old(int mat){const C s=ground();switch(mat){case civ::Lime:return mix(s,{.58,.55,.485},.55);case civ::Quarry:return mix(s,{.33,.30,.25},.5);case civ::Granite:return {.225,.225,.215};case civ::Ochre:return {.53,.36,.17};case civ::Rose:return {.47,.255,.185};case civ::Pale:return {.62,.59,.50};case civ::Sage:return {.34,.375,.285};
    case civ::White:return {.66,.64,.585};case civ::Plaster:return mix(s*1.25,{.62,.44,.30},.4);case civ::Clay:return {.40,.215,.130};case civ::Bone:return {.575,.50,.385};case civ::Tuff:return {.375,.335,.27};case civ::Brick:return {.31,.13,.08};case civ::Timber:return {.345,.260,.180};case civ::Bark:return {.215,.180,.145};case civ::Coat:return {.70,.19,.035};
    case civ::Wool:return {.52,.46,.37};case civ::Indigo:return {.075,.11,.19};case civ::Saffron:return {.47,.235,.075};case civ::Olive:return {.20,.21,.11};case civ::Pave:return mix(s,{.255,.250,.235},.58);default:return s;}}
// coat() depends on its numbers alone, and neighbouring pixels ask for the same house: each thread keeps the last answers.
inline const Coat& kept(const Site& s,int part,unsigned house,unsigned street,unsigned piece){
    struct Slot {unsigned part=~0u,house=0,street=0,piece=0;Coat c;};static thread_local Slot slot[256];Slot& q=slot[hash(house*13u+unsigned(part),street^piece*3u)&255u];
    if(q.part!=unsigned(part)||q.house!=house||q.street!=street||q.piece!=piece){q.c=coat(s,part,house,street,piece);q.part=unsigned(part);q.house=house;q.street=street;q.piece=piece;}return q.c;}
// lane, height and quarter may be numbers or functions; a function is asked only when its answer counts.
template<class T> inline auto answer(const T& t){if constexpr(std::is_invocable_v<const T&>)return t();else return t;}
// house: one number a house. key: this part or copy. way: street paving and its edge stones.
template<class P,class L=unsigned> inline P dressed(P c,int mat,unsigned house,unsigned key,bool way=false,const L& lane=L{}){
    const Site& s=here();if(!s.on)return c;const int part=way?int(building::Pave):partOf(mat);if(part<0)return c;const C from=old(way?int(civ::Pave):mat);
    // plaster, clay and cloth of one house in up to three colours: the kit's own name is a second number, so what was two colours stays two
    const unsigned who=part==Plastered&&(mat==civ::White||mat==civ::Pale||mat==civ::Bone)?house*5u+3u:part==building::Cloth?house*31u+unsigned(mat):house;
    const Coat made=kept(s,part,who,part==Wall||part==Plastered||part==Bricks?unsigned(answer(lane)):0u,part==Frame?key:house);const C to=made.c;
    if(part==Bricks&&made.pigment>=0){const double q=lum({double(c.x),double(c.y),double(c.z)})/std::max(lum(from),.01),f=std::clamp(.74+.26*q,.45,1.12);return P{to.x*f,to.y*f,to.z*f};}      // a wash over brick: the bond shows only faintly
    const double body=soft((lum({double(c.x),double(c.y),double(c.z)})/std::max(lum(from),.01)-.15)/.35);const auto k=[body](double a,double b){return 1+(std::clamp(a/std::max(b,.01),.08,6.)-1)*body;};      // joints, soot and holes, far darker than the thing itself, stay what they are
    return P{std::min(.88,double(c.x)*k(to.x,from.x)),std::min(.88,double(c.y)*k(to.y,from.y)),std::min(.88,double(c.z)*k(to.z,from.z))};}
// ---- ROOFS. Most pitched roofs of the kit are Slab, stone of one tone for every house, so a roof gets its whole colour here: what covers it is the house's choice from coat(Roof), its courses lie in the roof's own plane.
inline double cell(int i,int j,unsigned k){return luck(unsigned(i)*73856093u^unsigned(j)*19349663u,k);}
inline double cloud(double x,double y,unsigned k){const double a=std::floor(x),b=std::floor(y);const int i=int(a),j=int(b);const double u=soft(x-a),v=soft(y-b);return (cell(i,j,k)*(1-u)+cell(i+1,j,k)*u)*(1-v)+(cell(i,j+1,k)*(1-u)+cell(i+1,j+1,k)*u)*v;}
inline double seen(double size,double px){return soft((size/std::max(px,1e-6)-1.2)/2.2);}      // 1: drawn, 0: finer than the pixel, only its mean is left
inline bool covering(int mat){switch(mat){case civ::RoofTile:case civ::RoofSlate:case civ::Slab:case civ::Quarry:case civ::Granite:case civ::Lime:case civ::Ashlar:case civ::Sand:case civ::Plate:case civ::Rust:case civ::Hull:case civ::Copper:case civ::Ceramic:case civ::Clay:case civ::Sheet:case civ::SheetOchre:case civ::SheetSlate:case civ::SheetRed:case civ::SheetBare:case civ::Timber:case civ::Bark:case civ::Indigo:case civ::Olive:return true;default:return false;}}
// A town's parts by where a house stands (its middle, in metres): cells of about `size`, borders bent, never through a house.
inline unsigned district(double x,double z,double size,unsigned key){const int i=int(std::floor(x/size)),j=int(std::floor(z/size));double best=1e30;unsigned id=1;for(int a=i-1;a<=i+1;++a)for(int b=j-1;b<=j+1;++b){const double u=(a+.15+.7*cell(a,b,key))*size-x,v=(b+.15+.7*cell(a,b,key+1u))*size-z,d=u*u+v*v;if(d<best){best=d;id=hash(unsigned(a)*73856093u^unsigned(b)*19349663u,key+2u)|1u;}}return id;}
// pos, n: town metres, y up. above: metres over the foot of the house. half: half sizes of the body. shade 0..1: how little sun this side gets. True: colour, rough and metal are the roof's.
template<class P,class A,class Q=unsigned> inline bool roofed(P& colour,double& rough,double& metal,int mat,unsigned house,unsigned key,P pos,P n,double px,const A& above,P half,double shade,const Q& quarter_=Q{}){
    const Site& s=here();if(!s.on||!house||n.y<.12)return false;const bool level=n.y>.975;const double wide=level?std::min(half.x,half.z):std::max({half.x,half.y,half.z});
    if(level?wide<.9||mat==civ::Leaf||mat==civ::Earth||mat==civ::Cloth||mat==civ::Pane:!(covering(mat)||partOf(mat)==Wall||partOf(mat)==Plastered||partOf(mat)==Bricks)||wide<.35)return false;
    double q0=half.x,q1=half.y,q2=half.z;if(q0>q1)std::swap(q0,q1);if(q1>q2)std::swap(q1,q2);if(q0>q1)std::swap(q0,q1);
    if(!level&&((q0>.42&&q1<1.)||(n.y<.45&&q0>.42)))return false;      // a leaning pier or a battered wall is no roof; a thin shell is covered from its spring up, so its eaves run level
    if(double(answer(above))<2.3)return false;const unsigned quarter=answer(quarter_);
    double lx=n.z,lz=-n.x,l=std::sqrt(lx*lx+lz*lz);if(level||l<1e-6){const double t=luck(house,301)*.9;lx=1-t*.3;lz=t;l=std::sqrt(lx*lx+lz*lz);}lx/=l;lz/=l;      // a: along the eaves, b: up the slope
    const double up=level?0:std::sqrt(std::max(1e-6,1-n.y*n.y)),a=pos.x*lx+pos.z*lz,b=level?pos.z*lx-pos.x*lz:pos.y/up;
    const Stone& r=stone(s.rock);const Stone& r2=stone(s.rock2);Coat o=kept(s,Roof,house,quarter,0);const unsigned kin=quarter&&luck(house,89)<.88?quarter*11u+5u:house;int kind=o.kind;C c=o.c;const double old=fit(s.age+.35*(luck(house,83)-.5)),wet=s.air?fit(s.rain/1200):0;
    if(level){const Stone& flag=lum(r2.cut)>lum(r.cut)?r2:r;const double t=luck(kin,311);kind=t<.34?10:t<.60?11:t<.78?12:t<.90?5:13;if(kind==5){Site z=s;z.plate=50;c=coat(z,Roof,house,quarter).c;}
        else c=kind==10?mix(flag.cut,flag.skin,.6):kind==11?mix(mix(r.cut,r2.cut,.35),{.40,.37,.31},.4):kind==12?C{.085,.083,.080}:timber(s.wood).grey;c=varied(c,house,1,.18);}
    // built courses (strips of slate, tile or board) stay small pieces: no reed, sod or seamed sheet on them, and their own edges are the joints
    const bool strip=!level&&q1<.5;
    if(strip&&(kind==3||kind==4||kind==5)){const double split=stone(s.rock).clay<.35||stone(s.rock2).clay<.35?1:0;kind=luck(kin,307)<.5&&s.wood!=NoWood?2:luck(kin,309)<split*.7?0:1;const Stone& q=s.rock==Slate||s.rock==Schist||s.rock==Gneiss?r:r2;c=varied(kind==0?mix(q.cut,q.skin,.7*old):kind==1?mix(C{.320,.160,.105},C{.400,.285,.190},luck(house,23)*.7):mix(timber(s.wood).fresh,timber(s.wood).grey,s.air?fit(.25+old):.1),house,1,.18);}
    double W=.4,H=.3,gap=.012,each=.3;switch(kind){case 0:W=.42;H=.27;gap=.014;each=.42;break;case 1:W=.22;H=.33;gap=.022;each=.30;break;case 2:W=.13;H=.19;gap=.010;each=.46;break;case 3:W=.05;H=.34;gap=.03;each=.30;break;case 5:W=.62;H=3.1;gap=.022;each=.10;break;case 10:W=1.1;H=.74;gap=.014;each=.26;break;case 12:W=1.;H=7.;gap=.03;each=.14;break;case 13:W=.15;H=3.6;gap=.010;each=.34;break;default:W=H=.5;gap=0;each=0;}
    const double fb=b/H,row=std::floor(fb),rowed=strip?double(key&4095u):row,shift=kind==5||kind==12||kind==13?0:cell(int(rowed),7,house&1023u),fa=a/W+shift,col=std::floor(fa),kp=seen(std::min(W,H),px);
    if(each>0){const double e=cell(int(col),int(rowed),house|1u)-.5,h=cell(int(rowed),int(col),house*3u+1u)-.5;const double f=1+each*e*kp;c={c.x*f*(1+.14*h*kp),c.y*f,c.z*f*(1-.18*h*kp)};      // each its own, warmer or colder
        const double da=std::min(fa-col,col+1-fa)*W,db=(fb-row)*H,w=std::max(gap,.7*px);const double ja=da<w?(1-da/w)*std::min(1.,gap/w):0,jb=db<w*1.6?(1-db/(w*1.6))*std::min(1.,gap*1.6/w):0;      // open joints, and the shadow under each course
        c=c*(1-.55*std::max(strip||kind==5||kind==12||kind==13?0:jb,ja));if(kind==1){const double x=(fa-col)*2-1;c=c*(1+.18*kp*(1-3*x*x*.5));}}
    if(kind==4){const double g=cloud(a/.8,b/.8,house),f=cloud(a/.11,b/.16,house+5u);c=c*(1+.5*(g-.5)*seen(.8,px)+.5*(f-.5)*seen(.11,px));c=mix(c,{.250,.215,.105},.6*g*seen(.8,px)+.3*(1-seen(.8,px)));}      // sods, dry on top
    if(kind==11){const double f=cloud(a/.03,b/.03,house),g=cloud(a/1.9,b/1.9,house+3u);c=c*(1+.7*(f-.5)*seen(.03,px)+.25*(g-.5)*seen(1.9,px));}
    const double big=cloud(a/2.6,b/3.7,house+11u)-.5,mid=cloud(a/.55,b/.9,house+13u);c=c*(1+.22*big*seen(2.6,px));
    if(kind==5){const double run=cloud(a/.16,b/2.4,house+17u)*.6+mid*.4,eat=fit((run-.60+.30*old)*3.2)*old,k=seen(.3,px);c=mix(c,{.215,.098,.048},.85*(eat*k+.30*old*(1-k)));metal=.12*(1-eat);rough=.58+.32*eat;}else{metal=0;rough=kind==0?.72:.92;}      // rust where the coat has gone, in runs down the slope
    if(s.air){const double fine=seen(.28,px),wash=fine>0?cloud(a/.28,b/6.,house+19u):0;c=c*(1-.24*wet*(wash*fine+.5*(1-seen(.28,px))));      // rain runs
        if(kind!=5&&kind!=12){const double damp=wet*(.25+.75*fit(shade))*(level?.6:1)*(.4+.6*old),t=fit((.62*mid+.55*(big+.5)-.62+.45*damp)*3.4)*damp,k=seen(.55,px);c=mix(c,{.120,.130,.062},.70*(t*k+.42*damp*damp*(1-k)));      // moss on the damp side
            const double near=seen(.019,px),spot=near>0?cloud(a/.019,b/.019,house+23u):0,herd=fit((mid-.35)*2.);c=mix(c,{.46,.45,.37},.30*old*herd*fit((spot-.70)*6)*near+.035*old*herd*(1-near));}      // lichen
        const double soot=fit((cloud(a/1.5,b/5.,house+29u)-.74)*4)*seen(1.5,px);c=c*(1-.38*soot);}
    colour=P{std::clamp(c.x,.02,.86),std::clamp(c.y,.02,.86),std::clamp(c.z,.02,.86)};return true;}
}
