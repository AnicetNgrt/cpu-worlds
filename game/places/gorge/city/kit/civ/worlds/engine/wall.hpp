#pragma once
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <array>
#include <memory>
// Wall materials for all cities: plaster, brick, stone, cast concrete, corrugated and folded sheet, boards, ceramic.
// A material is a HEIGHT in metres over the wall plus a colour. Tilt, relief shadow and lost gloss all come from that one height, so they agree.
// No light in here. Each feature fades into its own mean once finer than a pixel; the tilt it loses goes into the roughness.
// Uses the types of civ/structure/skin.hpp; materials not covered go to civ::surface() there.
#include "../../structure/skin.hpp"
#include "nature.hpp"
namespace civ::wall {
enum Kind {None,Render,Bricks,Stones,CastBoards,Corrugated,Folded,Boards,Tiles,Rammed,Colossal,Plates,Painted};      // Painted: only through Cause::as
struct Means;
// Where dirt comes from. Unknown distances stay at 1e9 and then nothing is drawn for them.
struct Cause {
    double under=1e9,out=0;                      // metres below the edge above, and how far that edge sticks out
    double ground=1e9;                           // metres above the ground, a terrace or a wide ledge
    double hand=0;                               // 0..1: people touch this wall (door, stair, bench within about a metre)
    P scale{1,1,1};                              // real metres per metre of the part, along its axes (Found::scale): keeps bricks brick-sized in stretched houses
    double corner=1e9;                           // metres to the nearest outer upright edge of the house
    double rain=.5;                              // 0..1: how much of the driven rain this side gets, 1 the weather side
    double shade=.5;                             // 0 sun most of the day, 1 hardly ever: such walls stay damp and green, see shaded()
    double water=0;                              // 0..1: rain lying on it now; engine: d=nimbus::deposit(...).c, water=d/(2.2+d)
    double seen=1;                               // fades the marks of the causes out when they are not looked for any more, see causes()
    Kind as=None;                                // force a kind, for sheet metal
    int only=-1;                                 // only for making the means: folded sheet all brown (0) or all green (1); hull plates (0) in one mixed paint
    double quay=0,gap=1e9;                       // quay: 0..1, a wall by the water: damp climbs higher, salt blooms; gap: metres to the side of a door or window, rubbed there
    double age=-1,damp=-1;                       // of this house, 0..1 and 0..1.2, the shady side already counted in damp; below 0: the place's own weather, no lichen. Near and stored looks use the same two values
    bool old=false;                              // set by surface() itself: age and damp come from the house
    double run=0,runX=0,runHalf=0,runDown=0,runLen=1;      // water that leaves the stone above: how much 0..1, metres beside the middle of the outlet, half its width, metres below it, how far it runs
    unsigned house=0;                            // one number for the whole house: tone and age are shared by all its parts
    double rim=1e9,low=1e9,across=0;             // level faces: metres to the nearest edge, to the low side, and across the flow; wall-close.hpp, runoff()
    double street=1e9;                           // metres above the street at the foot of the house; set by stored()
    // Stored means, mixed in from a pixel of 6 cm on and alone from .9 m on; without this call everything is computed as before. The height has no default on purpose:
    // the lowest metre is darker, and without it up to one house in six is more than 5 % off. No ray needed: height of the point minus height of the house's foot; 1e9: really unknown.
    // Call it after causes(): the near look then keeps the terrace or ledge that a ray has found, the means only know the street.
    Cause& stored(const Means* m,double metresAboveStreet){far_=m;street=metresAboveStreet;ground=std::min(ground,street);return *this;}
    const Means* far()const{return far_;}
    bool blended=false;                          // set by surface() itself: this look is being mixed with the means, which do the fading
private:const Means* far_=nullptr;
};
// Rust is structural steel and Copper pipes and tanks in the kit, so sheet metal is chosen by hand: Cause::as = Corrugated or Folded.
inline Kind kind(int mat){switch(mat){case Ochre:case Rose:case Pale:case Sage:case White:case Plaster:return Render;case Brick:return Bricks;case Ashlar:case Granite:return Stones;
    case Lime:case Sand:case Rock:case Concrete:return CastBoards;case Earth:case Clay:case Bone:case Tuff:return Rammed;case Cast:case Sinter:return Colossal;case Timber:case Bark:return Boards;case Ceramic:return Tiles;case Plate:return Plates;default:return None;}}
namespace part {
using namespace skin;
// Share of a pixel of width px, d away from the middle of a line, that a line of width g covers. Exact, so its mean is right at any distance.
inline double cover(double d,double g,double px){px=std::max(px,1e-5);return std::max(0.,std::min(d+px/2,g/2)-std::max(d-px/2,-g/2))/px;}
// 1 for pixels under lo, 0 over hi, in between even per factor of pixel size. For contrasts that keep() would switch too fast.
inline double fade(double lo,double hi,double px){if(px<=lo)return 1;if(px>=hi)return 0;return 1-std::log(px/lo)/std::log(hi/lo);}
// Share of an area where a noise passes a threshold: 0 at x=0, 1 at x=w near by. lost: standard deviations of the parts of that noise that are finer than the
// pixel by now. The threshold gets wider by them, so this is the average of the RESULT; a threshold on a noise that has faded out jumps and is wrong on average.
inline double share(double x,double w,double lost,double lost2=0){return soft(.5+(x-.5*w)/std::sqrt(w*w+20*(lost*lost+lost2*lost2)));}
inline double gone_(double amplitude,double k){return .2145*amplitude*std::sqrt(std::max(0.,1-k*k));}       // what noise()*amplitude has lost once faded to k
// The same with a pixel that has soft edges: a thin line does not start to fade all at once when the pixel gets wider than it. The mean stays exact.
inline double line_(double d,double g,double px){return .1*cover(d,g,.5*px)+.2*cover(d,g,.7*px)+.4*cover(d,g,px)+.2*cover(d,g,1.4*px)+.1*cover(d,g,2*px);}
// Share of the pixel that a small round spot of radius r covers, d from its middle; soft edge of a pixel, but the area stays that of the spot however wide the pixel gets.
inline double dot_(double r,double d,double px){const double R=r+px/2,area=r>=px/2?r*r/(r*r+px*px/12):3*r*r*px/(R*R*R);return area*std::clamp((r-d)/px+.5,0.,1.);}
// What grows from the ground, averaged over the height of the pixel instead of taken at its middle: exp(-g/L). Below the ground the wall is mirrored, as in Means.
inline double lowExp(double g,double L,double px){if(px<.02*L)return std::exp(-std::max(0.,g)/L);const auto sum=[&](double x){return x<0?-L*(1-std::exp(x/L)):L*(1-std::exp(-x/L));};return (sum(std::max(0.,g)+px/2)-sum(std::max(0.,g)-px/2))/px;}
// Rows of uneven height with pieces of uneven length. x,y: metres; W,H: usual size; vary: 0 machine-made .. .5 rubble; bond: shift from row to row.
struct Piece {int i=0,j=0;double u=0,v=0,w=1,h=1,du=0,dv=0;};   // u,v: from the lower left; du,dv: signed distance to the nearest joint line across and along
#ifdef __AVX512VL__
// Hash four consecutive edges together. The row or column can move
// by just one place in the original course(), so these four include
// both ends of every possible result, including a staggered row.
inline Piece course(double x,double y,double W,double H,double vary,double bond,unsigned k){
    Piece p;
    auto fill=[](double x){return _mm256_set1_pd(x);};
    auto edges=[&](int i,int j,unsigned key){
        auto index=_mm_add_epi32(_mm_set1_epi32(i),_mm_setr_epi32(-1,0,1,2));
        auto h=_mm_xor_si128(_mm_mullo_epi32(index,_mm_set1_epi32(0x9e3779b1u)),_mm_set1_epi32(unsigned(j)*0x85ebca6bu^key*0xc2b2ae35u));
        h=_mm_mullo_epi32(_mm_xor_si128(h,_mm_srli_epi32(h,15)),_mm_set1_epi32(0x2c1b3c6d));
        h=_mm_mullo_epi32(_mm_xor_si128(h,_mm_srli_epi32(h,12)),_mm_set1_epi32(0x297a2d39));
        h=_mm_xor_si128(h,_mm_srli_epi32(h,15));
        return _mm256_cvtepi32_pd(index)+fill(vary*.8)*(_mm256_cvtepu32_pd(h)*fill(0x1p-32)-fill(.5));
    };
    int j=int(std::floor(y/H));
    auto row=edges(j,31,k)*fill(H);
    const int dy=y<row[1]?0:y>=row[2]?2:1;
    p.j=(j-1)+dy;
    const double y0=row[dy],y1=row[dy+1],at=x/W-bond*p.j-(vary>0?rnd(p.j,7,k):0);
    int i=int(std::floor(at));
    auto col=edges(i,p.j,k+1);
    const int dx=at<col[1]?0:at>=col[2]?2:1;
    p.i=(i-1)+dx;
    const double x0=col[dx],x1=col[dx+1];
    p.w=(x1-x0)*W;p.h=y1-y0;p.u=(at-x0)*W;p.v=y-y0;
    p.du=p.u<p.w/2?p.u:p.u-p.w;p.dv=p.v<p.h/2?p.v:p.v-p.h;
    return p;
}
#else
inline Piece course(double x,double y,double W,double H,double vary,double bond,unsigned k){
    Piece p;auto line=[&](int j){return (j+vary*.8*(rnd(j,31,k)-.5))*H;};p.j=int(std::floor(y/H));if(y<line(p.j))--p.j;else if(y>=line(p.j+1))++p.j;
    const double y0=line(p.j),y1=line(p.j+1),at=x/W-bond*p.j-(vary>0?rnd(p.j,7,k):0);auto post=[&](int i){return i+vary*.8*(rnd(i,p.j,k+1)-.5);};
    p.i=int(std::floor(at));if(at<post(p.i))--p.i;else if(at>=post(p.i+1))++p.i;const double x0=post(p.i),x1=post(p.i+1);
    p.w=(x1-x0)*W;p.h=y1-y0;p.u=(at-x0)*W;p.v=y-y0;p.du=p.u<p.w/2?p.u:p.u-p.w;p.dv=p.v<p.h/2?p.v:p.v-p.h;return p;
}
#endif
inline double seam(const Piece& p,double g,double px){return 1-(1-cover(p.du,g,px))*(1-cover(p.dv,g,px));}
// Relief shadow once the relief is finer than a pixel: its mean, measured by shade-check at sun slopes (sideways per upwards) of .5, 1, 2, 4, 8. In percent.
inline double faded(const double* m,double t){if(t<=.5)return m[0]*t*.02;const double x=std::min(3.9999,std::log2(t)+1);const int i=int(x);return .01*(m[i]+(m[i+1]-m[i])*(x-i));}
// Rare single marks (repairs, holes, dents), at most one in a cell of W x H. in: 1 inside, fading over the pixel; dish: 1 in the middle, 0 at the rim.
struct Mark {double in=0,dish=0,r=0,x=0,y=0,tone=0;};
inline Mark mark(double a,double b,double W,double H,double odds,double r0,double r1,double rag,double px,unsigned k){
    Mark m;const double seen=keep(2*r1,px),mid=(r0+r1)/2,mean=odds*3.1416*(mid*mid+(r1-r0)*(r1-r0)/12)*.8/(W*H);m.in=(1-seen)*mean;if(seen<=0)return m;
    const int i=int(std::floor(a/W)),j=int(std::floor(b/H));if(rnd(i,j,k)>=odds)return m;
    const double r=r0+(r1-r0)*rnd(i,j,k+1),flatness=.6+.4*rnd(i,j,k+2),room=std::min(1.,.5*std::min(W,H)/(r*1.25)),R=r*room;
    const double cx=(i+.5)*W+(W/2-R*1.25)*(2*rnd(i,j,k+3)-1),cy=(j+.5)*H+(H/2-R*1.25)*(2*rnd(i,j,k+4)-1);m.x=a-cx;m.y=b-cy;m.r=R;m.tone=rnd(i,j,k+5)-.5;
    double q=std::hypot(m.x,m.y/flatness);if(q>R*1.3)return m;if(rag>0)q+=rag*R*(noise(a/(R*.45),b/(R*.45),k+6)-.5);
    m.in+=seen*std::clamp((R-q)/std::max(px,R*.06)+.5,0.,1.);m.dish=seen*soft(1-q/R);return m;
}
inline double wood(double along,double across,double px,unsigned k){return (noise(across/.0045,along/.55,k)-.5)*keep(.009,px)+.8*(noise(across/.021,along/1.4,k+1)-.5)*fade(.006,.06,px);}
}
using namespace part;
#include "wall-fine.hpp"
inline double sq_(double x){return x*x;}
inline unsigned house_(unsigned id){return id%251;}
inline double climbOf(double a,double px,double corner){const double k1=fade(.05,.8,px),k2=fade(.012,.15,px),f=1-2*std::abs(noise(a/.62,5.9,373)-.5);
    return .16+.52*noise(a/1.7,3.1,361)+.42*(f*f*k1+.40*(1-k1))+.15*(noise(a/.21,7.7,362)-.5)*k1+.05*(noise(a/.05,2.3,376)-.5)*k2+(corner<3?.42*std::exp(-std::max(0.,corner)/.28):0);}
// Water from a spout (narrow) or a coping (wide), as the caller's `wet` lines say. dark: share of the light it takes; far: only the mean of it.
struct Track {double dark=0,salt=0,moss=0;};
inline Track track(const Cause& q,double a,double b,double px,bool far){
    Track t;const double D=q.runDown,L=std::max(.1,q.runLen);if(q.run<=0||D<=0||D>L*1.1)return t;
    if(q.runHalf<.4){const double wide=q.runHalf*(.75+1.0*std::sqrt(std::min(D,3.))),k=fade(.02,.4,px),x=std::abs(q.runX+(.07*(noise(b/.45,3.3,441)-.5)+.03*(noise(b/.11,8.1,442)-.5))*k),e=std::max(.02+.03*std::min(D,2.),px),thin=std::min(1.,2*wide/std::max(px,1e-5)),end=1-soft((D/L-.45)/.6);
        t.dark=.60*q.run*thin*end*soft(.5+(wide-x)/(2*e))*(far?1:.65+.7*(noise(a/.03,b/.6,443)*k+.5*(1-k)));if(far)return t;
        const double s=std::max(.016,px*.6);t.salt=.55*q.run*end*.016/s*std::exp(-sq_((x-wide-.025)/s))*(.2+1.4*(noise(a/.09,b/.16,444)*k+.5*(1-k)));t.moss=q.run*end*thin*std::exp(-sq_((x-.7*wide)/std::max(.06,px)))*share(noise(a/.07,b/.12,445)*k+.5*(1-k)-.40,.25,gone_(1,k));return t;}
    const double k=far?0:fade(.04,.7,px),k3=far?0:fade(.4,5,px),gather=sq_(noise(a/1.4,9.1,433))*k3+.29*(1-k3),reach=L*(.10+1.05*gather),strand=share(noise(a/.17,b/2.9,431)*.65*k+.325*(1-k)+noise(a/.045,b/1.3,432)*.35*k+.175*(1-k)-.42,.24,gone_(.65,k),gone_(.35,k));
    t.dark=std::min(.6,1.5*q.run)*strand*(1-soft((D/reach-.25)/.75));return t;}
struct Look {P c;double rough=.9,metal=0,lost=0,soak=1,porous=1;};         // lost: slope variance of relief that is too fine to see here; porous: share of the area that takes up water at all (damp, salt, moss)
struct Wall {
    Kind k;int mat;unsigned id,house;double px,age,wet;P stone;
    double foot=1e9,foot0=0,under=1e9,out=0,corner=1e9,rain=.5;int only=-1;bool blended=false;double quay=0;bool lip=false;                          // the causes at height foot0 on the wall, set by set()
    void set(const Cause& q,double b){foot=q.ground;foot0=b;under=q.under;out=q.out;corner=q.corner;rain=q.rain;only=q.only;blended=q.blended;quay=q.quay;lip=q.quay>0||q.old;}
    static constexpr double brickW=.25,brickH=.077,joint=.011;
    // What lies under plaster and what a brick wall is.
    double ragged(double a,double b,double deep_)const{return closeUp(16)&&px<closeNone?closeShare(px)*deep_*(.55*(noise(a/.031,b/.031,641)-.5)+.45*(noise(a/.009,b/.009,642)-.5)+.5*std::min(0.,noise(a/.055,b/.055,643)-.36)):0;}
    double nearJoint(double j,const Piece& p,double g,double rag,double soft_)const{if(!closeUp(16)||px>=closeNone)return j;const double d=std::min(std::abs(p.du),std::abs(p.dv))+rag,t=closeShare(px);return j*(1-t)+t*(1-soft((d-g/2)/std::max(soft_,px)));}
    double bricks(double a,double b)const{
        const Piece p=course(a,b,brickW,brickH,.035,.5,house%97+3);const double rag=(px>=.04?0:.004*(noise(a/.02,b/.02,41)-.5)*keep(.04,px))+ragged(a,b,.0060),d=std::min(std::abs(p.du),std::abs(p.dv))+rag,e=.0025;
        const double face=soft((d-joint/2)/e),deep=.004+.005*rnd(p.i,p.j,43);double h=.0025*(rnd(p.i,p.j,44)-.5)+.004*(rnd(p.i,p.j,45)-.5)*(p.u/p.w-.5);
        if(rnd(p.i,p.j,46)<.03*age)h-=.012*soft((d-.004)/.012);     // face burst off by frost
        const double more=closeUp(16)&&px<closeNone?fine(Bricks,mat,a,b,px,1).h*face+mortar(a,b,px).h*(1-face):0;return h*face-deep*(1-face)+.0007*grain(a,b,.012,3,px,47)+more;
    }
    Look brickLook(double a,double b)const{
        const Piece p=course(a,b,brickW,brickH,.035,.5,house%97+3);const double s=fade(.008,.14,px),j=nearJoint(mix({0,0,0},{seam(p,joint,px),0,0},s).x+(1-s)*joint*(1/brickW+1/brickH),p,joint,.004*(noise(a/.02,b/.02,41)-.5)*keep(.04,px)+ragged(a,b,.0060),.0025);
        const double r=rnd(p.i,p.j,48)-.5,fire=rnd(p.j,p.i,49);P c=mix({.27,.108,.063},{.215,.088,.060},.5+r*s);c=c*(1+.22*(rnd(p.i,p.j,50)-.5)*s);
        c=mix(c,{.115,.062,.055},(fire<.10?.75:0.)*s+.075*(1-s));c=mix(c,{.33,.17,.10},(fire>.93?.7:0.)*s+.049*(1-s));                                      // overburnt and pale ones, single bricks, not areas
        c=c*(1+.5*grain(a,b,.05,4,px,51));const double burst=(rnd(p.i,p.j,46)<.03*age?1:0)*s+.03*age*(1-s);c=mix(c,{.36,.16,.09},.6*burst);
        const Mark fresh=mark(a,b,2.7,2.2,.25*age+.05,.25,.7,.5,px,house%89+200);P mortar=mix(P{.285,.262,.225}*(.72+.56*(noise(a/.55,b/.4,174)*keep(.8,px)+.5*(1-keep(.8,px)))),{.44,.42,.375},.8*fresh.in)*(1+.3*grain(a,b,.03,3,px,52));                       // repointed area
        if(closeUp(16)&&px<closeNone){c=c*(1+fine(Bricks,mat,a,b,px,2).c);mortar=mortar*(1+civ::wall::mortar(a,b,px).c);}Look l;l.c=mix(c,mortar,j);l.rough=.9;l.lost=.05*(1-keep(.03,px));return l;
    }
    double stones(double a,double b)const{
        const bool rough=mat==Granite;const double W=rough?.62:.95,H=rough?.31:.42,g=rough?.018:.008;const Piece p=course(a,b,W,H,rough?.42:.14,.5,house%97+5);
        const double rag=px>=.11?0:(rough?.018:.003)*(noise(a/.07,b/.07,61)-.5)*keep(.14,px),d=std::min(std::abs(p.du),std::abs(p.dv))+rag,face=soft((d-g/2)/(rough?.022:.006)),turn_=rnd(p.i,p.j,62)*3.1416;
        double tool=0;
        if(px<.02){const double x=a*std::cos(turn_)+b*std::sin(turn_);tool=(noise(x/.011,(b*std::cos(turn_)-a*std::sin(turn_))/.16,63)-.5)*keep(.022,px);}
        double h=(rough?.014:.003)*(rnd(p.i,p.j,64)-.5)+(rough?.03:.0025)*grain(a,b,rough?.24:.4,4,px,65+p.i%5)+(rough?.0012:.0016)*tool+.0016*grain(a,b,.012,2,px,66);
        const Mark chip=mark(a,b,.9,.8,.35*age,.015,.05,.8,px,house%89+210);h-=.012*chip.dish;if(closeUp(16)&&px<closeNone)h+=fine(Stones,mat,a,b,px,1).h;const double more=closeUp(16)&&px<closeNone?mortar(a,b,px).h*(1-face):0;return h*face-(rough?.016:.006)*(1-face)+more;
    }
    Look stoneLook(double a,double b)const{
        const bool rough=mat==Granite;const double W=rough?.62:.95,H=rough?.31:.42,g=rough?.018:.008;const Piece p=course(a,b,W,H,rough?.42:.14,.5,house%97+5);const double s=keep(H,px),j=nearJoint(s*seam(p,g,px)+(1-s)*g*(1/W+1/H),p,g,(rough?.018:.003)*(noise(a/.07,b/.07,61)-.5)*keep(.14,px),rough?.006:.004);
        const P base=rough?P{.225,.225,.215}:stone;const double r=rnd(p.i,p.j,67)-.5,q=rnd(p.j,p.i,68)-.5;P c=base*(1+.26*r*s);c=P{c.x*(1+.10*q*s),c.y,c.z*(1-.12*q*s)};                             // warmer and cooler stones of one quarry
        const double bed=noise(a/2.3,b/.045+3*noise(a/.5,b/.3,p.i),p.i%13+69)-.5;c=c*(1+.14*bed*keep(.09,px)*s+.5*grain(a,b,.22,6,px,70+p.j%7)+(closeUp(16)?(rough?.3375:.099)*sand(a,b,.007,px,71):(rough?.75:.22)*(noise(a/.005,b/.005,71)-.5)*fade(.002,.03,px))+(rough?.45:.15)*(noise(a/.05,b/.05,172)-.5)*keep(.1,px));
        double sandy=1;if(closeUp(16)&&px<closeNone){c=c*(1+fine(Stones,mat,a,b,px,2).c);sandy+=mortar(a,b,px).c;}Look l;l.c=mix(c,mix(base,{.30,.28,.24},.6)*sandy*(.62+.5*noise(a/.4,b/.4,173)*keep(.8,px)+.25*(1-keep(.8,px))-.25),j);l.rough=.88;l.lost=(rough?.09:.03)*(1-keep(.1,px));return l;
    }
    // How far water has worked on the plaster here: thrown up at the foot, running down where a gutter or sill leaks, driven at the corners. 0 nearly everywhere.
    double worked(double a,double b)const{
        if(level)return 0;const double g=foot+b-foot0,u=under-(b-foot0);double d=0;const double k=fade(.6,6,px);
        if(g<2.2){const double high=.10+.62*sq_(noise(a/1.9,house+.7,221)*k+.5*(1-k));d+=1.05*std::exp(-sq_(std::max(0.,g)/high));}
        if(u<4){const double leak=soft((noise(a/1.35,house+3.3,222)-.66)*7)*k+.10*(1-k),drip=u-out*.6;d+=(drip<0?0:leak*(.95*std::exp(-drip/.55))+.30*.05/std::hypot(.05,.5*px)*std::exp(-drip/std::hypot(.05,.5*px)));}
        if(corner<.8+2*px){const double kb=fade(.15,1.5,px),wide=std::hypot(.08,.5*px);d+=.95*.08/wide*std::exp(-std::max(0.,corner)/wide)*(.10+1.0*(soft((noise(b/1.1,house+5.1,223)-.52)*5)*kb+.42*(1-kb)));}
        if(quay>0&&g<2){const double top=climbOf(a,px,corner);d+=1.5*quay*std::exp(-sq_((g-.72*top)/.22))*(soft((noise(a/.75,b/.6,367)-.50)*5)*k+.45*(1-k));}      // salt pushes the plaster off where the damp dries
        return d*(.45+.75*age)*(.70+.60*rain);
    }
    struct Bare {double wash=0,off=0,broken=0;};                                 // limewash gone, and further in the plaster itself
    Bare bare(double a,double b)const{
        const double d=worked(a,b);if(d<.03)return {};const double some=soft((d-.03)/.09);const double k0=blended?fade(.3,6,px):fade(.06,2.0,px),k1=fade(.015,.8,px),k2=fade(.006,.14,px);
        const double n=.5+.95*((noise(a/.45,b/.38,224)-.5)*k0+.50*(noise(a/.12,b/.12,225)-.5)*k1+.26*(noise(a/.03,b/.03,226)-.5)*k2);
        const double lost=.95*(.155*(1-k0)+.030*(1-k1)+.012*(1-k2)),w=.035+3.2*lost+std::min(.12,2.*px);const auto over=[&](double x){return soft((x-n)/w*.6667+.5);};if(closeUp(16)&&px<.05){      // changes over where a piece is only a few pixels wide: two patterns at once would show two outlines
            const double t=1-soft((px-.012)/.038),ax=a+.0030*(noise(a/.028,b/.028,661)-.5)+.0034*(noise(a/.006,b/.006,662)-.5),by=b+.0030*(noise(a/.028,b/.028,663)-.5)+.0034*(noise(a/.006,b/.006,664)-.5);const Cell c=cells(ax,by,.125,665);
            const auto at=[&](double x,double y,double& o,double& l){const double e=worked(x,y),m=.5+1.05*((noise(x/.45,y/.38,224)-.5)*k0+.10*(noise(x/.14,y/.14,225)-.5)*k1);o=e>.03&&e>m?1:0;l=e>.03&&1.12*e+.01>m?1:0;};
            double o1,l1,o2,l2;at(c.x,c.y,o1,l1);at(c.x2,c.y2,o2,l2);const double in=soft(.5+c.rim/std::max(.0012,1.2*px)),face_=(1-o1)*o2*(1-soft((c.rim-.0030)/.0016));Bare g{(l1+l2)/2+(l1-l2)/2*(2*in-1),(o1+o2)/2+(o1-o2)/2*(2*in-1),closeShare(px)*face_};
            g.wash=some*over(1.45*d+.02)*(1-t)+g.wash*t;g.off=some*over(d)*(1-t)+g.off*t;return g;}
        return {some*over(1.45*d+.02),some*over(d)};
    }
    double render_(double a,double b,Bare* off=nullptr)const{

        if(px>=.06){
            const Bare gone=bare(a,b);
            if(off)*off=gone;
            const Mark fix=mark(a,b,5.3,4.1,.05+.14*age,.10,.40,.35,px,house%89+230);
            double h=.004*grain(a,b,.7,3,px,73);
            const double lift=b/1.85+.04*noise(a/.8,0,76),e=lift-std::floor(lift);
            h+=.0014*soft(e*1.85/.02)*(1-e);
            h+=.0022*fix.in;h-=.0007*gone.wash;
            return h*(1-gone.off)+(gone.off>0?gone.off*(bricks(a,b)-.014):0.);
        }
        const Bare gone=bare(a,b);const Mark fix=mark(a,b,5.3,4.1,.05+.14*age,.10,.40,.35,px,house%89+230);if(off)*off=gone;
        const int i=int(std::floor(a/.42)),j=int(std::floor(b/.36));const double t=rnd(i,j,72)*3.1416,x=a*std::cos(t)+b*std::sin(t),y=b*std::cos(t)-a*std::sin(t);
        double h=.004*grain(a,b,.7,3,px,73)+.0005*(noise(x/.4,y/.016,74)-.5)*keep(.032,px)*soft(4*std::min({a/.42-i,i+1-a/.42,b/.36-j,j+1-b/.36}))+.0009*grain(a,b,.006,2,px,75);                 // hand of the plasterer, strokes of the float, sand
        const double lift=b/1.85+.04*noise(a/.8,0,76),e=lift-std::floor(lift);h+=.0014*soft(e*1.85/.02)*(1-e);                                                                                    // where one day's work meets the next
        h+=.0022*fix.in;const double line=std::abs(noise(a/.55,b/.8,77)-.5)*.55,gate=soft((noise(a/1.7,b/2.1,78)-.62)*6);h-=.0016*age*gate*std::max(0.,1-line/std::max(.0012,px))*keep(.01,px)+.0007*gone.wash;    // cracks; the coat of wash
        return h*(1-gone.off)+(gone.off>0?gone.off*(bricks(a,b)-.014):0);
    }
    P plain()const{return mat==Ochre?P{.53,.36,.17}:mat==Rose?P{.47,.255,.185}:mat==Pale?P{.62,.59,.50}:mat==Sage?P{.34,.375,.285}:mat==White?P{.66,.64,.585}:mix(stone*1.25,{.62,.44,.30},.4);}
    Look renderLook(double a,double b)const{
        P base=mat==Ochre?P{.53,.36,.17}:mat==Rose?P{.47,.255,.185}:mat==Pale?P{.62,.59,.50}:mat==Sage?P{.34,.375,.285}:mat==White?P{.66,.64,.585}:mix(stone*1.25,{.62,.44,.30},.4);
        const Bare off=bare(a,b);const double cloud=grain(a,b,1.9,7,px,79),wash=(noise(a/.09,b/1.3,80)-.5)*keep(.18,px),bleach=.22*age;P c=mix(base,{.57,.54,.48},bleach)*(1+.20*cloud+.05*wash);        // limewash gone thin
        const Mark fix=mark(a,b,5.3,4.1,.05+.14*age,.10,.40,.35,px,house%89+230);c=mix(c,mix(base,{.45,.42,.37},.35)*(1+.20*fix.tone),.75*fix.in);c=mix(c,mix(base,{.40,.355,.29},.62)*(1+.25*grain(a,b,.05,3,px,227)),.85*off.wash);c=c*(1+.18*grain(a,b,.008,2,px,81));
        if(off.broken>0)c=mix(c,mix(base,{.60,.56,.48},.75)*(1+.4*grain(a,b,.006,2,px,666)),.85*off.broken);Look l{c,.92};if(off.off>0){const Look u=brickLook(a,b);l.c=mix(l.c,u.c,off.off);if(lip&&px<.012){const double t=fade(.003,.012,px),over=off.off-std::min(off.off,bare(a,b+.013).off),side=off.off-std::min({off.off,bare(a-.009,b).off,bare(a+.009,b).off});l.c=l.c*(1-t*std::min(.72,.70*over+.28*side));}}l.lost=.012*(1-keep(.012,px));return l;
    }
    double cast(double a,double b)const{

        if(px>=.06){
            double h=0;
            const double weight=keep(.16,px);
            if(weight>0){
                const Piece p=course(a,b,3.1,.16,.12,.37,house%97+7);
                h=.0026*(rnd(p.j,p.i,82)-.5)*weight;
            }
            h+=.003*grain(a,b,.9,3,px,84);
            const Mark nest=mark(a,b,2.9,2.56,.22+.2*age,.05,.22,1.,px,house%89+240);
            return h-nest.in*.004;
        }
        const Piece p=course(a,b,3.1,.16,.12,.37,house%97+7);const double lift=std::fabs(std::fmod(b+800*2.56,2.56)-1.28)-1.28;        // 0 at the joint between two pours
        double h=.0026*(rnd(p.j,p.i,82)-.5)*keep(.16,px)+.0016*(std::max(0.,1-std::abs(p.dv)/.003)*keep(.012,px)+.6*std::max(0.,1-std::abs(p.du)/.003)*keep(.012,px))+.0011*wood(a,b,px,83+unsigned(p.j)%7)+.003*grain(a,b,.9,3,px,84);
        h-=.005*std::max(0.,1-std::abs(lift)/.007)*keep(.02,px);const double tx=std::floor(a/.92+.5),ty=std::floor((b+800*1.28)/1.28),x=a-tx*.92-.05*(rnd(int(tx),int(ty),93)-.5),y=b+800*1.28-(ty+.5)*1.28-.04*(rnd(int(ty),int(tx),94)-.5),r=std::hypot(x,y);h-=.011*(1-soft((r-.010)/.002))*keep(.022,px);      // hole of the tie rod
        const Mark pore=mark(a,b,.05,.045,.30,.0008,.0045,.3,px,85),nest=mark(a,b,2.9,2.56,.22+.2*age,.05,.22,1.,px,house%89+240);h-=.0022*pore.dish+nest.in*(.004+.016*(.5-grain(a,b,.03,2,px,86))*keep(.03,px));return h;
    }
    Look castLook(double a,double b)const{
        const P base=mat==Concrete?P{.335,.33,.31}:mat==Lime?mix(stone,{.58,.55,.485},.55):stone;const Piece p=course(a,b,3.1,.16,.12,.37,house%97+7);const int pour=int(std::floor(b/2.56));const double s=keep(.16,px);
        P c=base*(1+.13*(rnd(pour,int(house%31),87)-.5)*keep(2.56,px)+.09*(rnd(p.j,p.i,88)-.5)*s+.30*grain(a,b,1.3,7,px,89)+.16*wood(a,b,px,83+unsigned(p.j)%7));
        const double tx=std::floor(a/.92+.5),ty=std::floor((b+800*1.28)/1.28),x=a-tx*.92-.05*(rnd(int(tx),int(ty),93)-.5),y=b+800*1.28-(ty+.5)*1.28-.04*(rnd(int(ty),int(tx),94)-.5),r=std::hypot(x,y),t=keep(.022,px);c=c*(1-.45*(1-soft((r-.010)/std::max(.002,px)))*t);
        const double tail=(rnd(int(std::floor(a/.92+.5)),int(std::floor(b/1.28)),90)<.3*age?1.:0.)*std::max(0.,1-std::abs(x)/(.012+.01*noise(b/.1,a/.3,91)))*(y<0?std::exp(y/.16):0)*keep(.03,px);c=mix(c,{.22,.115,.06},.5*tail);  // rust runs out of some holes
        const double lift=std::fabs(std::fmod(b+800*2.56,2.56)-1.28)-1.28,below=std::fmod(b+800*2.56,2.56),drip=soft((noise(a/.07,b/3,92)-.62)*7)*std::exp(-(2.56-below)/.5)*keep(.14,px);c=mix(c,{.56,.55,.52},.45*drip*age);c=c*(1-.35*cover(lift,.010,px)*keep(2.56,px));
        const Mark nest=mark(a,b,2.9,2.56,.22+.2*age,.05,.22,1.,px,house%89+240);c=mix(c,base*(.72+.7*grain(a,b,.03,2,px,86)),.8*nest.in);Look l{c,.87};l.lost=.006*(1-keep(.012,px));return l;
    }
    static constexpr double pitch=.076,deep=.018,sheetW=.836,sheetL=2.35;
    double corrugated(double a,double b)const{
        const Piece p=course(a,b,sheetW,sheetL,0,0,3);const double wave=.5*deep*std::cos(2*M_PI*a/pitch)*keep(pitch,px);double h=wave;
        h+=.0011*((p.u<.055?1:0)*(1-p.u/.055*.2)+(p.v<.11?1:0))*keep(.05,px);                         // one sheet lies over the next, to the side and below
        const Mark dent=mark(a,b,.75,.9,.25+.35*age,.04,.16,.2,px,house%89+250);h-=.011*dent.dish;h+=.003*grain(a,b,.6,2,px,93);
        const double x=a-std::floor(a/(2*pitch)+.5)*2*pitch,y=std::fmod(b+800*1.175,1.175)-.95,r=std::hypot(x,y);h+=.0035*(1-soft((r-.0055)/.0015))*keep(.012,px)+.0012*(1-soft((r-.0095)/.001))*keep(.02,px);return h;
    }
    Look corrugatedLook(double a,double b)const{
        const Piece p=course(a,b,sheetW,sheetL,0,0,3);const double s=keep(sheetW,px),x=a-std::floor(a/(2*pitch)+.5)*2*pitch,y=std::fmod(b+800*1.175,1.175)-.95,r=std::hypot(x,y),f=fade(.004,.30,px),kb=fade(.10,1.2,px),kn=fade(.015,.18,px);
        const double one=rnd(int(std::floor(a/(2*pitch)+.5)),int(std::floor((b+800*1.175)/1.175)),house%97+228),bleeds=.15+.95*one*one,edge=.35+1.0*soft((noise(a/.7,b/.9,house%97+229)-.3)*2.5);
        const double from=std::max({bleeds*std::exp(-std::max(0.,r-.008)/.025),y<0?bleeds*std::exp(y/(.06+.55*one*one))*std::max(0.,1-std::abs(x)/.02):0.,.9*edge*std::exp(-p.v/.06),.6*edge*std::exp(-(sheetL-p.v)/.05),.5*edge*std::exp(-std::abs(p.du)/.02)});
        const double g=foot+b-foot0,u=under-(b-foot0),damp=std::max(g<2?std::exp(-sq_(std::max(0.,g)/.45)):0.,u>=0&&u<2?.6*std::exp(-u/.35):0.),old=-.03+.85*age+.65*damp+.22*(rnd(p.i,p.j,house%97+94)-.5)*s,big=noise(a/.35,b/.8,95)*.5*kb+.25*(1-kb),n=big+noise(a/.05,b/.11,96)*.3*kn+.15*(1-kn)+.1+.2*grain(a,b,.02,2,px,97),
            x_=n+old*.75-1.02,l1=gone_(.5,kb),l2=gone_(.3,kn),rust=f*share(x_+.9*from,.3125,l1,l2)+(1-f)*(.92*share(x_,.3125,l1,l2)+.08*share(x_+.5,.3125,l1,l2));       // blend AFTER the threshold: a threshold on a fading value jumps
        const int gx=int(std::floor(a/.011+.6*noise(a/.02,b/.02,98))),gy=int(std::floor(b/.013+.6*noise(b/.02,a/.02,99)));P zinc=P{.40,.41,.415}*(1+.16*(rnd(gx,gy,100)-.5)*fade(.003,.05,px)+.10*(rnd(p.i,p.j,101)-.5)*s-.12*age);         // flowers of the zinc
        P red=mix({.235,.095,.042},{.115,.052,.032},.5+1.3*grain(a,b,.09,5,px,102));Look l;l.c=mix(zinc,red,rust);l.metal=.85*(1-rust);l.rough=.42+.45*rust;l.soak=.35+.5*rust;l.porous=rust;
        l.lost=.5*sq_(M_PI*deep/pitch)*(1-sq_(keep(pitch,px)));return l;
    }
    static constexpr double trayW=.53,trayL=2.9;
    double folded(double a,double b)const{
        const int i=int(std::floor(a/trayW));const double u=a-(i+.5)*trayW,d=trayW/2-std::abs(u),y=b+trayL*(i%2?.5:0),v=y-std::floor(y/trayL)*trayL;
        double h=.025*(1-soft((d-.003)/.0025))*keep(.02,px)+.0009*(v<.03?1:0)*keep(.03,px);h+=.0045*(noise(u/.33+.5,b/.42,unsigned(i&63)+103)-.5)*soft(d/.09)*keep(.6,px);                              // thin sheet never lies flat: it buckles between the seams
        const Mark dent=mark(a,b,.9,1.3,.15+.2*age,.02,.07,.1,px,house%89+260);return h-.004*dent.dish;
    }
    Look foldedLook(double a,double b,double open)const{
        const int i=int(std::floor(a/trayW));const double u=a-(i+.5)*trayW,d=trayW/2-std::abs(u),s=keep(trayW,px),k1=fade(.014,.16,px),k2=fade(.14,1.6,px),run=noise(a/.05,b/2.2,104)*.5*k1+.25*(1-k1)+noise(a/.7,b/1.6,105)*.5*k2+.25*(1-k2);
        const double green=only>=0?only:share(run+.9*age*open+.25*wet-.95,.3125,gone_(.5,k1),gone_(.5,k2));const P brown=mix({.30,.155,.085},{.115,.075,.052},soft(.3+age))*(1+.14*(rnd(i,int(std::floor(b/trayL)),106)-.5)*s+.4*grain(a,b,.12,5,px,107));
        Look l;l.c=mix(brown,P{.185,.315,.255}*(1+.35*grain(a,b,.3,5,px,108)),green);l.metal=.8*(1-green)*(1-.5*age);l.rough=.40+.42*green;l.soak=.45;l.porous=0;const double worn=cover(d,.006,px)*s;l.c=mix(l.c,{.42,.22,.12},.35*worn*(1-green));l.lost=.02*(1-keep(.02,px));return l;
    }
    static constexpr double boardW=.142,boardL=2.7;
    double boards(double a,double b)const{

        if(px>=.06){
            double k=keep(boardW,px);
            if(k==0)return 0;
            const Piece p=course(b,a,boardL,boardW,.16,.41,house%97+9);
            const double x=p.v/p.h-.5;
            return .0032*(rnd(p.j,p.i,109)-.5)*k-.0028*x*x*4*(rnd(p.i,p.j,110)-.3)*k;
        }
        const Piece p=course(b,a,boardL,boardW,.16,.41,house%97+9);const double s=keep(boardW,px),x=p.v/p.h-.5,d=std::abs(p.dv),e=std::abs(p.du);
        double h=.0032*(rnd(p.j,p.i,109)-.5)*s-.0028*x*x*4*(rnd(p.i,p.j,110)-.3)*s+.0010*(.4+age)*wood(b,a,px,111+unsigned(p.j)%11);                         // boards stand unevenly and cup; soft wood wears back between the rings
        const Mark knot=mark(a,b,boardW,.62,.4,.007,.018,.2,px,house%89+270);h+=.0009*knot.dish;const double y=std::fmod(b+800*.62,.62)-.31,q=std::hypot(std::abs(p.v-p.h/2)-p.h*.29,y);h-=.0015*(1-soft((q-.0035)/.0012))*keep(.008,px);
        const double gap=std::max(1-soft((d-.0018)/.0016),1-soft((e-.001)/.0014));return h-.014*gap*keep(.008,px);
    }
    Look boardLook(double a,double b,double open)const{
        const Piece p=course(b,a,boardL,boardW,.16,.41,house%97+9);const double s=keep(boardW,px),ring=wood(b,a,px,111+unsigned(p.j)%11),r=rnd(p.i,p.j,112)-.5;
        const Mark knot=mark(a,b,boardW,.62,.4,.007,.018,.2,px,house%89+270);const P fresh=mat==Timber?P{.31,.185,.095}:P{.19,.105,.06};const double grey=std::clamp((.15+.85*age)*open+.18*r*s+.25*grain(a,b,.5,4,px,113),0.,1.);
        P c=mix(fresh,{.225,.215,.20},.9*grey)*(1+.24*(rnd(p.j,p.i,114)-.5)*s+.62*ring*(1-.3*grey));c=mix(c,{.075,.04,.025},.7*knot.in);const double y=std::fmod(b+800*.62,.62)-.31,x=std::abs(p.v-p.h/2)-p.h*.29,q=std::hypot(x,y),f=keep(.01,px);
        c=mix(c,{.07,.045,.035},(.8*(1-soft((q-.0032)/std::max(.001,px)))+.35*age*std::max(0.,1-std::abs(x)/.006)*(y<0?std::exp(y/.07):0))*f);const double g=s*std::max(cover(p.dv,.0036,px),cover(p.du,.002,px))+(1-s)*.0036/boardW;c=mix(c,c*.18,g);
        Look l{c,.70+.2*grey};l.lost=.012*(1-keep(.02,px));return l;
    }
    static constexpr double tileW=.24,tileH=.12;
    bool tileGone(const Piece& p)const{return rnd(p.i,p.j,house%97+115)<.02*age*(rnd(p.i/5,p.j/6,116)<.25?4:.3);}
    double tilesUp(double a,double b)const{
        const Piece p=course(a,b,tileW,tileH,0,.5,3);const double s=keep(tileH,px),d=std::min(std::abs(p.du),std::abs(p.dv)),face=soft((d-.002)/.0022);if(tileGone(p))return s*(-.011+.0016*std::sin(2*M_PI*(a+.3*b)/.011)*keep(.011,px));       // bed combed with the trowel
        double h=((rnd(p.i,p.j,117)-.5)*.011*(p.u-p.w/2)+(rnd(p.j,p.i,118)-.5)*.013*(p.v-p.h/2)+.0008*(rnd(p.i,p.j,119)-.5))*s+.00022*(noise(a/.028,b/.028,120)-.5)*keep(.056,px)-.0007*(1-soft((d-.002)/.009))*s;return h*face-.0022*(1-face)*s;
    }
    Look tileLook(double a,double b)const{
        const Piece p=course(a,b,tileW,tileH,0,.5,3);const double s=fade(.015,.17,px),d=std::min(std::abs(p.du),std::abs(p.dv)),j=s*seam(p,.004,px)+(1-s)*.004*(1/tileW+1/tileH),r=rnd(p.i,p.j,121)-.5,gone=(tileGone(p)?1:0)*s+.0245*age*(1-s);
        P c=mix({.085,.19,.165},{.125,.225,.175},.5+r*s)*(1+.34*(rnd(p.j,p.i,122)-.5)*s+.35*grain(a,b,.05,3,px,123));c=mix(c,{.21,.175,.11},.55*(s*(1-soft((d-.002)/.0045))+(1-s)*.11));                                  // the glaze runs thin over the edge, clay shows through
        const double craze=std::max(0.,1-std::abs(noise(a/.017,b/.017,124)-.5)*.05/std::max(.0004,px))*keep(.004,px);c=c*(1-.25*age*craze);
        Look l;l.c=mix(mix(c,{.30,.285,.25},j),{.33,.30,.255},gone);l.rough=.17+.10*age+.6*std::max(j,gone);l.soak=.15+.8*std::max(j,gone);l.porous=std::max(j,gone);l.lost=.00004*(1-s);return l;
    }
    // Earth rammed or printed in layers of a hand's width between boards: every layer its own mix, thickness and firmness; edges crumble, pebbles show.
    static constexpr double layer=.115,liftH=.92,boxW=2.05;bool level=false;                                       // level: top of a wall or a floor, where no layers can show
    struct Bed {int j=0,id=0;double v=0,h=1,edge=0,lift=0;};
    // Every box holds seven to nine whole layers; they wander inside it and end at its joints.
    Bed bedOf(double a,double b)const{
        Bed q;int B=0;box(a,b,&B);const double l=b/liftH,t=l-std::floor(l);const int n=7+int(2.99*rnd(B,185,house%97));q.lift=(t<.5?t:t-1)*liftH;
        const double y=std::clamp(t*n+4*t*(1-t)*(.55*(noise(a/2.6,b/.9,140)-.5)+.16*(noise(a/.4,b/.5,141)-.5)),0.,n-1e-9);auto line=[&](int j){return j<=0?0.:j>=n?double(n):j+.18*(rnd(j+1009*B,142,house%97)-.5);};
        q.j=int(y);if(y<line(q.j))--q.j;else if(y>=line(q.j+1))++q.j;const double from=line(q.j),h=line(q.j+1)-from;q.v=(y-from)/h;q.h=h*liftH/(n*layer);q.edge=std::min(q.v,1-q.v)*q.h*layer;q.id=q.j+1009*B;return q;
    }
    // Upright joint between two boxes of formwork: distance to it. Share of the wall's foot that is worn: 1 at the ground, gone above a metre.
    double box(double a,double b,int* which=nullptr)const{const int j=int(std::floor(b/liftH));const double x=a/boxW+.5*(j&1)+.08*(rnd(j,178,house%97)-.5);if(which)*which=int(std::floor(x))*61+j;return (x-std::floor(x+.5))*boxW;}
    double worn(double a,double b)const{const double g=foot+b-foot0;return g>1.6?0:std::exp(-sq_(std::max(0.,g)/.55))*(.55+.9*(noise(a/.6,b/.35,179)*keep(1.2,px)+.5*(1-keep(1.2,px)))-.0);}
    double rammed(double a,double b)const{

        if(px>=.09){
            double h=.010*grain(a,b,1.1,3,px,143);
            if(level)return h;
            const double w_=worn(a,b);
            if(w_!=0)h-=w_*(.009+.016*grain(a,b,.22,4,px,180));
            const Mark gone=mark(a,b,2.6,1.9,.12+.35*age,.06,.24,1.1,px,house%89+280);
            const Mark fix=mark(a,b,3.7,2.9,.12+.2*age,.12,.4,.4,px,house%89+290);
            h+=-(closeUp(16)?soft(1.6*gone.dish):gone.in)*.010+(closeUp(16)?.0006:.002)*fix.in;
            return h;
        }
        double h=.010*grain(a,b,1.1,3,px,143)+.0022*grain(a,b,.03,3,px,144);if(level)return h;const Bed q=bedOf(a,b);const double s=keep(layer,px),firm=rnd(q.id,145,house%97);
        h+=s*(.0045*(rnd(q.id,146,house%97)-.5)-.0035*(1-firm)*std::exp(-q.v*q.h*layer/.012)-.0020*(1-firm)*grain(a,b,.05,2,px,147));                                                            // the loose foot of a layer washes out first
        h-=(.004*std::max(0.,1-std::abs(q.lift)/.008)+.0045*std::max(0.,1-std::abs(box(a,b))/.006))*keep(.02,px)*(.4+1.2*noise(a/.3,b/.3,148));const double w_=worn(a,b);h-=w_*(.009+.016*grain(a,b,.22,4,px,180));const Mark stone_=mark(a,b,.13,.085,.35,.003,.011,.3,px,149),gone=mark(a,b,2.6,1.9,.12+.35*age,.06,.24,1.1,px,house%89+280),fix=mark(a,b,3.7,2.9,.12+.2*age,.12,.4,.4,px,house%89+290);
        h+=(.0025+.0045*w_)*stone_.dish*(1-fix.in)-(closeUp(16)?soft(1.6*gone.dish):gone.in)*(.010+.010*grain(a,b,.06,3,px,150))+(closeUp(16)?.0006:.002)*fix.in;const double tx=std::floor(a/1.02),x=a-(tx+.5+.10*(rnd(int(tx),int(std::floor(b/liftH)),170)-.5))*1.02,r=rnd(int(tx),int(std::floor(b/liftH)),184)<.36?1:std::hypot(x,q.lift-.20-.06*rnd(int(tx),7,171));return h-.02*(1-soft((r-.014)/.004))*keep(.03,px);          // holes of the formwork ties
    }
    Look rammedLook(double a,double b)const{
        const P base=mat==Earth?P{.445,.300,.170}:mat==Clay?P{.40,.215,.130}:mat==Bone?P{.575,.50,.385}:P{.375,.335,.27};P c=base*(1+.26*grain(a,b,2.7,8,px,151)+.24*grain(a,b,.02,3,px,152));Look l;l.rough=.95;l.lost=.02*(1-keep(.05,px));
        if(!level){
            const Bed q=bedOf(a,b);const double s=keep(layer,px),r=rnd(q.id,153,house%97)-.5,t=rnd(q.id,154,house%97)-.5;c=P{c.x*(1+s*(.15*r+.06*t)),c.y*(1+s*.15*r),c.z*(1+s*(.15*r-.10*t))};                                       // mixes differ from layer to layer, never sharply
            c=c*(1-.22*s*(1-soft(q.edge/std::max(.012,px)))*rnd(q.id,145,house%97)*.6);const Mark stone_=mark(a,b,.13,.085,.35,.003,.011,.3,px,149),gone=mark(a,b,2.6,1.9,.12+.35*age,.06,.24,1.1,px,house%89+280),fix=mark(a,b,3.7,2.9,.12+.2*age,.12,.4,.4,px,house%89+290);
            c=mix(c,mix(stone,{.30,.29,.27},.5)*(1+.5*stone_.tone),.7*stone_.in);c=mix(c,base*(.80+.9*grain(a,b,.06,4,px,175)),.75*(closeUp(16)?soft(1.6*gone.dish):gone.in));c=mix(c,mix(base,{.55,.50,.43},closeUp(16)?.12:.35)*(1+.2*fix.tone),(closeUp(16)?.45*soft(1.4*fix.dish):.7*fix.in));const double edge_=.004+.003*rnd(int(std::floor(a/.7)),q.j,181);c=c*(1-.26*(keep(liftH,px)*cover(q.lift,.010,px)+(1-keep(liftH,px))*.010/liftH)-.30*(keep(boxW,px)*cover(box(a,b),2*edge_,px)+(1-keep(boxW,px))*.011/boxW));
            const double w_=worn(a,b);c=mix(c,base*(.90+.8*grain(a,b,.09,4,px,182)),.55*std::min(1.,w_));
            const double tx=std::floor(a/1.02),x=a-(tx+.5+.10*(rnd(int(tx),int(std::floor(b/liftH)),170)-.5))*1.02,h=rnd(int(tx),int(std::floor(b/liftH)),184)<.36?1:std::hypot(x,q.lift-.20-.06*rnd(int(tx),7,171));c=c*(1-.55*(1-soft((h-.014)/std::max(.004,px)))*keep(.03,px));
        }l.c=c;return l;
    }
    // Hull plates of the ship used again as a wall. Rows with a reason: a belt where each floor is fixed to the wall, three rows of plates between two belts,
    // every plate lapping over the one below. Two related paints per house; a plate of another colour is a repair and rare.
    static constexpr double beltH=.42,plateW=1.9,rivet=.11,swapped=.055;
    struct Strake {int i=0,j=0;bool belt=false;double u=0,v=0,w=1,h=1;};      // u,v from the lower left corner
    Strake strake(double a,double b)const{
        Strake s;double y0=0;if(level){s.h=1.1;s.j=int(std::floor(b/s.h));y0=s.j*s.h;}
        else{double S=3.8,base=0;int n=0;if(b<0||b>=3.8){const double o=b<0?0:3.8;S=3.3;n=int(std::floor((b-o)/S));base=o+n*S;if(b>=3.8)++n;}       // floors of the kit: 3.8 m, then every 3.3 m
            const double y=b-base,r=(S-beltH)/3;if(y<beltH){s.belt=true;s.h=beltH;s.j=4*n;y0=base;}else{const int k=std::min(2,int((y-beltH)/r));s.h=r;s.j=4*n+1+k;y0=base+beltH+k*r;}}
        s.w=s.belt?1.5*plateW:plateW;const double x=a/s.w+(s.j&1?.5:0)+.37*rnd(int(house%997),41,186);s.i=int(std::floor(x));s.u=(x-s.i)*s.w;s.v=b-y0;return s;
    }
    static P paintOf(unsigned house,int n){                          // 0 field, 1 belt, 2 primer, 3 bare zinc
        static const P two[6][2]={{{.40,.385,.34},{.27,.275,.26}},{{.33,.335,.32},{.235,.13,.085}},{{.235,.27,.275},{.37,.36,.32}},{{.375,.285,.165},{.25,.215,.17}},{{.27,.285,.225},{.38,.365,.315}},{{.42,.41,.375},{.215,.25,.26}}};
        return n==2?P{.235,.105,.065}:n==3?P{.33,.335,.33}:two[int(rnd(int(house%9973),42,187)*5.999)][n];
    }
    static double eaten(double a,double n){a=std::clamp(a,0.,1.);if(a<=0)return 0;const double t=soft((n-.18)/.64),w=.10*std::min(1.,8*a*(1-a)+.15);return std::clamp((a-t)/(2*w)+.5,0.,1.);}
    double plates(double a,double b)const{

        if(px>=.06){
            const auto s=strake(a,b);
            const double kp=keep(.8,px);
            double result=.007*(1-s.v/s.h)*keep(.4,px);
            if(kp>0){
                const double bay=s.w/(s.belt?5:3),f=s.u/bay-std::floor(s.u/bay),g=s.v/s.h;
                result-=(.0018+.0040*rnd(s.i*3+int(s.u/bay),s.j,188))*(1-std::cos(2*M_PI*f))*.5*(1-std::cos(2*M_PI*g))*.5*kp;
            }
            if(px>=.2)return result;
            const Mark dent=mark(a,b,1.3,1.1,.12+.3*age,.03,.13,.2,px,house%89+310);
            return result-.007*dent.dish;
        }
        const Strake s=strake(a,b);const double side=std::min(s.u,s.w-s.u),kp=keep(.8,px);double h=.007*(1-s.v/s.h)*keep(.4,px);                         // leans out over the plate below
        const double bay=s.w/(s.belt?5:3),f=s.u/bay-std::floor(s.u/bay),g=s.v/s.h;h-=(.0018+.0040*rnd(s.i*3+int(s.u/bay),s.j,188))*(1-std::cos(2*M_PI*f))*.5*(1-std::cos(2*M_PI*g))*.5*kp;              // sheet sinks in between the frames behind it
        h-=.0045*std::max(0.,1-side/.0035)*keep(.012,px);const double x=s.u-(std::floor(s.u/rivet)+.5)*rivet,y=s.v-(std::floor(s.v/rivet)+.5)*rivet,r=std::min(std::hypot(x,s.v-.040),std::hypot(side-.034,y));
        const double q=std::max(0.,1-sq_(r/.0105));h+=.0050*std::sqrt(q)*keep(.021,px);const Mark dent=mark(a,b,1.3,1.1,.12+.3*age,.03,.13,.2,px,house%89+310);return h-.007*dent.dish+.0004*grain(a,b,.03,3,px,189);
    }
    Look plateLook(double a,double b)const{
        const Strake s=strake(a,b);const double kb=fade(.05,.9,px),kp=fade(.10,1.7,px),share=level?0:beltH/3.3,old=.25+.75*age;P field=paintOf(house,0),belt=paintOf(house,1);if(only>=0)field=belt=mix(field,belt,share);
        P c=mix(mix(field,belt,share),s.belt?belt:field,kb);const double pick=rnd(s.i,s.j,house%997+190),kind_=pick/swapped;                                                        // which plates were replaced, and by what
        const P other=kind_<.45?paintOf(house,2):kind_<.75?paintOf(house,3):s.belt?field:belt,usual=paintOf(house,2)*.45+paintOf(house,3)*.30+mix(belt,field,share)*.25;const bool new_=pick<swapped;c=mix(c,mix(usual,other,kp),.85*(kp*(new_?1:0)+(1-kp)*swapped));
        c=c*(1+.13*(rnd(s.j,s.i,house%991+191)-.5)*kp+(only>=0?0:.07)*(rnd(s.j,43,house%991)-.5)*kp);const double chalk=std::clamp((.10+.30*age)*(1+1.2*grain(a,b*.5,.9,5,px,192)),0.,.6);c=mix(c,{.43,.42,.385},chalk*.55)*(1+.22*grain(a,b*.4,.7,6,px,193));
        // Paint goes first at the edges, then rust follows; water draws it down from the rivets of the row above.
        const double e=std::min({s.u,s.w-s.u,s.v,s.h-s.v}),n=.5+.45*(noise(a/.06,b/.05,194)-.5)+.35*(noise(a/.017,b/.015,195)-.5)*fade(.005,.08,px)+.20*(noise(a/.005,b/.005,196)-.5)*fade(.002,.03,px),ke=fade(.004,.25,px),worn=.95*old,amount=worn*std::exp(-e/.012)+.35*worn*std::exp(-e/.05)*soft((noise(a/.7,b/.6,197)-.45)*3),usual_=worn*3.15*(.012+.35*.05*.42);          // blended after the threshold
        const double bare=ke*eaten(amount,n)+(1-ke)*usual_,odds=.06+.30*age,ks=fade(.004,.25,px),below=s.h-s.v;double run=(1-ks)*odds*.0145;if(ks>0){const int i=int(std::floor(s.u/rivet));if(rnd(i+37*s.i,s.j,198)<odds){const double u=rnd(i+37*s.i,s.j,199),L=.08+.5*u*u,w=.006+.010*u,x=s.u-(i+.5)*rivet-.008*(noise(b/.07,i,200)-.5);if(below<L)run+=ks*(1-below/L)*soft(1-std::abs(x)/w);}}
        const P red=mix({.205,.092,.045},{.105,.055,.036},.5+1.2*grain(a,b,.05,4,px,201));c=mix(c,{.20,.095,.050},.75*run);c=mix(c,red,bare);
        const double kj=fade(.003,.10,px),kg=fade(.003,.06,px),lap=kj*std::exp(-below/.010)+(1-kj)*.010/.98,gap=kg*cover(std::min(s.u,s.w-s.u),.005,px)+(1-kg)*.005/plateW;c=c*(1-.45*lap)*(1-.7*gap);
        Look l;l.c=c;const double zinc=kp*(new_&&kind_>=.45&&kind_<.75?1:0)+(1-kp)*swapped*.30;l.metal=.45*zinc*(1-bare);l.rough=.46+.18*chalk+.34*bare;l.soak=.35+.4*bare;l.porous=bare;l.lost=.004*(1-keep(.021,px));return l;
    }
    // Bodies of hundreds of metres: pours of about six metres, panels of formwork inside them, and only then the marks a hand could make.
    double colossal(double a,double b)const{
        const Piece p=course(a,b,17,6.2,.22,.37,house%7+11),q=course(a,b,2.4,1.2,.05,.5,house%7+12);double h=.03*(rnd(p.i,p.j,155)-.5)*keep(6,px)-.05*std::max(0.,1-std::min(std::abs(p.du),std::abs(p.dv))/.05)*keep(.1,px);
        if(mat==Cast){h+=.006*(rnd(q.i,q.j,156)-.5)*keep(1.2,px)-.006*std::max(0.,1-std::min(std::abs(q.du),std::abs(q.dv))/.008)*keep(.02,px);const double r=std::hypot(std::abs(q.u-q.w/2)-.6,q.v-q.h/2);h-=.03*(1-soft((r-.03)/.005))*keep(.06,px);}
        else h+=.10*grain(a,b*2.2,3.4,6,px,157)+.012*(noise(a/.9,b/.05+2*noise(a/2,b/.7,158),159)-.5)*keep(.1,px);const Mark gone=mark(a,b,7,6.2,.25*age+.08,.15,.9,1.,px,house%89+300);return h+.0012*grain(a,b,.012,3,px,160)+.010*grain(a,b,.5,4,px,161)-.035*gone.in*(1+grain(a,b,.08,3,px,162));
    }
    Look colossalLook(double a,double b)const{
        const Piece p=course(a,b,17,6.2,.22,.37,house%7+11),q=course(a,b,2.4,1.2,.05,.5,house%7+12);const double s=keep(6,px),t=keep(1.2,px);P c=mat==Cast?P{.42,.385,.325}:P{.31,.205,.14};c=c*(1+.18*(rnd(p.i,p.j,163)-.5)*s+(mat==Cast?.10*(rnd(q.i,q.j,164)-.5)*t:0)+.42*grain(a,b*1.4,13,10,px,165));
        if(mat==Sinter)c=c*(1+.20*(noise(a/6,b/.8+4*noise(a/14,b/5,166),167)-.5)*keep(1.6,px));const double tear=noise(a/.9,b/38,168)*.6+noise(a/.22,b/17,169)*.4*keep(.44,px)+.2*(1-keep(.44,px)),run=soft((tear-.52)*4.5);c=mix(c,P{.13,.12,.10},.38*run*(.4+.6*age)*keep(1.8,px)+.38*.33*(.4+.6*age)*(1-keep(1.8,px)));   // water has drawn long dark tears
        const Mark gone=mark(a,b,7,6.2,.25*age+.08,.15,.9,1.,px,house%89+300);c=mix(c,c*.78,gone.in);c=c*(1-.5*(s*seam(p,.05,px)+(1-s)*.05*(1/17.+1/6.2)));if(mat==Cast)c=c*(1-.3*(t*seam(q,.007,px)+(1-t)*.007*(1/2.4+1/1.2)));Look l{c,.9};l.lost=(mat==Cast?.01:.05)*(1-keep(.3,px));return l;
    }
    double height(double a,double b)const{const double fine_=closeUp(16)&&px<closeNone&&k!=Bricks&&k!=Stones&&k!=Painted?fine(k,mat,a,b,px,1).h:0;return fine_+height_(a,b);}
    double height_(double a,double b)const{switch(k){case Painted:return paint(a,b,age,px).h;case Plates:return plates(a,b);case Rammed:return rammed(a,b);case Colossal:return colossal(a,b);case Render:return render_(a,b);case Bricks:return bricks(a,b);case Stones:return stones(a,b);case CastBoards:return cast(a,b);case Corrugated:return corrugated(a,b);case Folded:return folded(a,b);case Boards:return boards(a,b);default:return tilesUp(a,b);}}
    Look look(double a,double b,double open)const{Look l=look_(a,b,open);if(closeUp(16)&&px<closeNone&&k!=Bricks&&k!=Stones&&k!=Painted)l.c=l.c*std::max(.1,1+fine(k,mat,a,b,px,2).c);return l;}
    Look look_(double a,double b,double open)const{switch(k){case Painted:{Look l=renderLook(a,b);const double g=std::clamp(paint(a,b,age,px).c,0.,1.);l.c=mix(plain()*(1+.10*(noise(a/.6,b/.9,806)-.5)*keep(.9,px)-.10*age),mix(P{.10,.075,.06},P{.20,.085,.04},noise(a/.02,b/.02,807)),g);l.rough=.42+.40*g;l.lost=0;l.soak=.1;l.porous=g;return l;}case Plates:return plateLook(a,b);case Rammed:return rammedLook(a,b);case Colossal:return colossalLook(a,b);case Render:return renderLook(a,b);case Bricks:return brickLook(a,b);case Stones:return stoneLook(a,b);case CastBoards:return castLook(a,b);case Corrugated:return corrugatedLook(a,b);case Folded:return foldedLook(a,b,open);case Boards:return boardLook(a,b,open);default:return tileLook(a,b);}}
};
#ifdef __AVX512VL__
// Evaluate the four taps of a relief derivative together. No texel is
// interpolated from its neighbors. The four positions retain their own
// row, column, chisel direction and octave keys, including across a joint.
struct Relief {
    using V=__m256d;
    using I=__m128i;
    const Wall& m;
    V x,y;
    static V f(double x){return _mm256_set1_pd(x);}
    static I id(unsigned x){return _mm_set1_epi32(x);}
    static V real(I i){return _mm256_cvtepi32_pd(i);}
    static V zero(){return _mm256_setzero_pd();}
    static V abs(V v){return _mm256_andnot_pd(f(-0.),v);}
    static V ramp(V v){
        v=_mm256_min_pd(_mm256_max_pd(v,zero()),f(1));
        return v*v*(f(3)-f(2)*v);
    }
    static V sample(I i,I j,I k){
        auto h=_mm_xor_si128(_mm_xor_si128(_mm_mullo_epi32(i,id(0x9e3779b1u)),
                     _mm_mullo_epi32(j,id(0x85ebca6bu))),_mm_mullo_epi32(k,id(0xc2b2ae35u)));
        h=_mm_mullo_epi32(_mm_xor_si128(h,_mm_srli_epi32(h,15)),id(0x2c1b3c6d));
        h=_mm_mullo_epi32(_mm_xor_si128(h,_mm_srli_epi32(h,12)),id(0x297a2d39));
        h=_mm_xor_si128(h,_mm_srli_epi32(h,15));
        return _mm256_cvtepu32_pd(h)*f(0x1p-32);
    }
    V noise4(double w,double h,int key)const{
        return skin::octaveCells(x/f(w),y/f(h),id(key));
    }
    V grain4(double size,int n,I key)const{
        auto sum=zero();
        double w=.5;
        for(int i=0;i<n;++i){
            double k=keep(size,m.px);
            if(k<=0)break;
            sum+=f(w*k)*(skin::octaveCells(x/f(size),y/f(size),_mm_add_epi32(key,id(i)))-f(.5));
            size*=.47;w*=.62;
        }
        return sum;
    }
    struct Tile {I i,j;V u,w,d;};
    Tile tile(double W,double H,double vary,unsigned key)const{
        auto indices=[](V z){return _mm256_cvttpd_epi32(_mm256_floor_pd(z));};
        auto offset=[&](I i,I j,I k){return real(i)+f(vary*.8)*(sample(i,j,k)-f(.5));};
        auto edges=[](V u,I i,auto edge,V& low,V& high){
            low=edge(i);high=edge(_mm_add_epi32(i,id(1)));
            auto before=_mm256_cmp_pd_mask(u,low,_CMP_LT_OQ);
            auto after=_mm256_cmp_pd_mask(u,high,_CMP_GE_OQ);
            if(before|after){
                i=_mm_mask_sub_epi32(i,before,i,id(1));
                i=_mm_mask_add_epi32(i,after,i,id(1));
                auto other=edge(_mm_mask_add_epi32(i,after,i,id(1)));
                auto a=_mm256_mask_mov_pd(low,after,high);
                auto b=_mm256_mask_mov_pd(high,before,low);
                low=_mm256_mask_mov_pd(a,before,other);
                high=_mm256_mask_mov_pd(b,after,other);
            }
            return i;
        };
        V y0,y1,x0,x1;
        auto j=edges(y,indices(y/f(H)),[&](I j){return offset(j,id(31),id(key))*f(H);},y0,y1);
        auto at=(x/f(W)-f(.5)*real(j))-sample(j,id(7),id(key));
        auto i=edges(at,indices(at),[&](I i){return offset(i,j,id(key+1));},x0,x1);
        auto distance=[](V u,V w){return abs(_mm256_mask_sub_pd(u,_mm256_cmp_pd_mask(u,w/f(2),_CMP_GE_OQ),u,w));};
        auto u=(at-x0)*f(W),w=(x1-x0)*f(W);
        return {i,j,u,w,_mm256_min_pd(distance(u,w),distance(y-y0,y1-y0))};
    }
    V bricks()const{
        auto a=tile(Wall::brickW,Wall::brickH,.035,m.house%97+3);
        auto rag=m.px>=.04?zero():f(.004)*(noise4(.02,.02,41)-f(.5))*f(keep(.04,m.px));
        bool close=closeUp(16)&&m.px<closeNone;
        if(close){
            auto texture=f(.55)*(noise4(.031,.031,641)-f(.5))+f(.45)*(noise4(.009,.009,642)-f(.5))+
                         f(.5)*_mm256_min_pd(zero(),noise4(.055,.055,643)-f(.36));
            rag+=f(closeShare(m.px)*.0060)*texture;
        }
        auto d=a.d+rag;
        auto face=ramp((d-f(Wall::joint/2))/f(.0025)),deep=f(.004)+f(.005)*sample(a.i,a.j,id(43));
        auto h=f(.0025)*(sample(a.i,a.j,id(44))-f(.5))+f(.004)*(sample(a.i,a.j,id(45))-f(.5))*(a.u/a.w-f(.5));
        auto burst=_mm256_cmp_pd_mask(sample(a.i,a.j,id(46)),f(.03*m.age),_CMP_LT_OQ);
        h=_mm256_mask_sub_pd(h,burst,h,f(.012)*ramp((d-f(.004))/f(.012)));
        auto more=zero();
        if(close)for(int j=0;j<4;j++)more[j]=fine(Bricks,m.mat,x[j],y[j],m.px,1).h*face[j]+mortar(x[j],y[j],m.px).h*(1-face[j]);
        return h*face-deep*(f(1)-face)+f(.0007)*grain4(.012,3,id(47))+more;
    }
    V stones()const{
        bool rough=m.mat==Granite;
        auto p=tile(rough?.62:.95,rough?.31:.42,rough?.42:.14,m.house%97+5);
        auto rag=m.px>=.11?zero():f(rough?.018:.003)*(noise4(.07,.07,61)-f(.5))*f(keep(.14,m.px));
        auto d=p.d+rag,face=ramp((d-f((rough?.018:.008)/2))/f(rough?.022:.006));
        auto tool=zero();
        if(m.px<.02){
            auto turn=sample(p.i,p.j,id(62))*f(3.1416);
            V co,si;
            for(int j=0;j<4;j++){
                if(j&&turn[j]==turn[0]){co[j]=co[0];si[j]=si[0];}
                else{co[j]=std::cos(turn[j]);si[j]=std::sin(turn[j]);}
            }
            tool=(skin::octaveCells((x*co+y*si)/f(.011),(y*co-x*si)/f(.16),id(63))-f(.5))*f(keep(.022,m.px));
        }
        alignas(16) int i[4];
        _mm_store_si128(reinterpret_cast<I*>(i),p.i);
        I key=_mm_setr_epi32(65+i[0]%5,65+i[1]%5,65+i[2]%5,65+i[3]%5);
        V h=f(rough?.014:.003)*(sample(p.i,p.j,id(64))-f(.5))+f(rough?.03:.0025)*grain4(rough?.24:.4,4,key)+
            f(rough?.0012:.0016)*tool+f(.0016)*grain4(.012,2,id(66));
        auto more=zero();
        if(keep(.1,m.px)>0)for(int j=0;j<4;j++)
            h[j]-=.012*mark(x[j],y[j],.9,.8,.35*m.age,.015,.05,.8,m.px,m.house%89+210).dish;
        if(closeUp(16)&&m.px<closeNone)for(int j=0;j<4;j++){
            h[j]+=fine(Stones,m.mat,x[j],y[j],m.px,1).h;
            more[j]=mortar(x[j],y[j],m.px).h*(1-face[j]);
        }
        return h*face-f(rough?.016:.006)*(f(1)-face)+more;
    }
};
#endif
inline void derivatives(const Wall& m,double a,double b,double e,double& x,double& y){
#ifdef __AVX512VL__
    if(m.k==Stones||m.k==Bricks){
        Relief tap{m,_mm256_setr_pd(a+e,a-e,a,a),_mm256_setr_pd(b,b,b+e,b-e)};
        auto v=Relief::zero()+(m.k==Stones?tap.stones():tap.bricks());
        x=-(v[0]-v[1])/(2*e);
        y=-(v[2]-v[3])/(2*e);
        return;
    }
#endif
    x=-(m.height(a+e,b)-m.height(a-e,b))/(2*e);
    y=-(m.height(a,b+e)-m.height(a,b-e))/(2*e);
}
struct Chart {P along,up;double a,b;bool flat;};
inline Chart chart(P p,P n){Chart c;c.flat=std::abs(n.y)>.7;const P u=c.flat?P{0,0,1}:P{0,1,0};c.along=u.cross(n).unit();c.up=n.cross(c.along);c.a=p.dot(c.along);c.b=p.dot(c.up);return c;}
inline Wall wall(Kind k,int mat,double px,unsigned id,const Weather& w,const Cause& q){const unsigned h=q.house?q.house:k==Plates?1:id;return {k,mat,id,h,px,std::clamp(w.age+.3*(rnd(int(h),21,5)-.5),0.,1.),w.wet,w.stone};}
inline double toneOf(unsigned house,unsigned id){return 1+.12*(rnd(int(house),23,6)-.5)+.03*(rnd(int(id),24,6)-.5);}
// Water running down below an edge: share of dirt at this point, below: metres under the drip line.
inline double runs(double a,double b,double below,double px,unsigned k){
    if(below<0)return 0;constexpr double W=.085;const double s=keep(.05,px),mantle=.5*std::exp(-below/.22)*(.3+1.4*(noise(a/.33,b/.7,k)*keep(.66,px)+.5*(1-keep(.66,px)))),far=.19*sq_(std::max(0.,1-below/2.7));double r=0;
    if(s>0){const int i=int(std::floor(a/W));for(int j=i-1;j<=i+1;++j){const double q=rnd(j,1,k);if(q>.62)continue;const double L=.15+2.6*sq_(rnd(j,2,k)),u=below/L;if(u>1)continue;
        const double wide=(.009+.030*sq_(rnd(j,3,k)))*(1-.55*u),x=a-(j+.15+.7*rnd(j,4,k))*W-.022*(noise(b/.23,j,k+5)-.5)-.008*(noise(b/.05,j,k+6)-.5),t=std::max(wide,px*.6);
        r=std::max(r,soft(1-std::abs(x)/t)*std::min(1.,wide/t)*(1-u)*(.45+.75*noise(b/.16,j,k+7)));}}
    return std::min(1.,mantle+s*r+(1-s)*far);
}
// Lichen: flat round crusts of 1 to 15 cm, three sizes of them, in clumps. Most are pale grey-green, some ochre, some nearly white; the bigger ones are darker inside with a pale rim.
// much 0..1. One crust at most in each cell of each size; finer than the pixel each size fades into its share of the area times its mean colour.
inline P lichen(double a,double b,double much,double px,unsigned house,P col){
    static constexpr double cell[3]={.046,.128,.37},least[3]={.10,.12,.09},most[3]={.33,.30,.205},often[3]={.52,.50,.42};const double k0=keep(1.5,px);
    for(int l=2;l>=0;--l){
        const double C=cell[l],near_=fade(.22*C,.9*C,px),mid=(most[l]*most[l]+most[l]*least[l]+least[l]*least[l])/3,clump=1.7*sq_(noise(a/(1.05+.3*l),b/(.85+.2*l),int(house%89)+401+l))*k0+.59*(1-k0),p=std::min(.95,often[l]*much*clump);
        const auto tint=[&](double q){return q<.60?P{.335,.365,.285}:q<.82?P{.385,.245,.070}:P{.455,.455,.415};};
        if(near_<1){const double t=(1-near_)*p*M_PI*mid*.68;col=mix(col,P{.365,.355,.262},t);}
        if(near_<=0)continue;
        const double u=a/C+l*17.31,v=b/C+l*9.77;const int i0=int(std::floor(u-.5)),j0=int(std::floor(v-.5));double best=0,in=0;P what;
        for(int i=i0;i<i0+2;++i)for(int j=j0;j<j0+2;++j){const int s=411+l*7+int(house%61);if(rnd(i,j,s)>=p)continue;const double big=least[l]+(most[l]-least[l])*rnd(i,j,s+1),room=.5-big*1.12,x=u-(i+.5)-room*(2*rnd(i,j,s+2)-1),y=v-(j+.5)-room*(2*rnd(i,j,s+3)-1),r=std::hypot(x,y),turn_=std::atan2(y,x);
            const double R=big*(1+.07*std::sin(3*turn_+6.3*rnd(i,j,s+4))+.05*std::sin(7*turn_+6.3*rnd(j,i,s+5))),e=std::max(.0012,.5*px)/C,full=soft(.5+(R-r)/(2*e));if(full>best){best=full;in=r/R;what=tint(rnd(j,i,s+6))*(.86+.28*rnd(i,j,s+7));}}
        if(best>0){const double fine=fade(.0015,.012,px),crust=1+.35*(noise(a/.0035,b/.0035,421)-.5)*fine,rim=l?1-.26*soft((.86-in)/.30)*fade(.1*C,.5*C,px):1;col=mix(col,what*(crust*rim),best*near_*.68*(.85+.3*noise(a/.011,b/.011,423)*fade(.004,.03,px)+.15*(1-fade(.004,.03,px))));}
    }
    return col;
}
inline void real(P& p,P& n,const Cause& q){p={p.x*q.scale.x,p.y*q.scale.y,p.z*q.scale.z};n=P{n.x/q.scale.x,n.y/q.scale.y,n.z/q.scale.z}.unit();}
// Means for a wall whose pixel is wider than its details: colour, gloss and metal per material, age and wetness, sampled from the detailed form on a front with sills, eaves and a foot.
// They depend on the weather and the local stone only: make them once per city before the flight, piece by piece in any order; afterwards they are only read.
// The caller needs neither causes() nor shaded() once details() is false.
struct Means {
    static constexpr int mats=48,rows=mats+9,ages=9;static constexpr double from=.06,to=.90,foot=1.1,soil=.17,eave=.5;static constexpr int zones=5;                       // rows: materials, corrugated, folded brown, six pairs of hull paint, folded green
    struct Mean {float c[3]={},rough=.9f,metal=0;};static constexpr int wets=3;static double soaked(double water){return std::clamp(water/.8,0.,1.)*(wets-1);}struct Row {bool on=false;Mean at[zones][wets][ages];} row[rows];           // [upper wall far below an edge, lowest 1.1 m without mud, flat, the same with all the mud of the ground line, upper wall right under an edge][water 0, .4, .8][age]
    static bool details(double px){return px<to;}
    // The same means for houses with an age and damp of their own, with lichen: four steps of damp, straight lines between them.
    static constexpr int damps=4;static constexpr double dampest=1.2;static bool& aged(){static bool on=false;return on;}      // aged(): set before make(); off: not made, not needed
    static bool grows(Kind k){return k==Render||k==Bricks||k==Stones||k==CastBoards||k==Tiles||k==Rammed;}
    std::unique_ptr<std::array<Row,damps>[]> grown{new std::array<Row,damps>[rows]};
    // Share of the means at this pixel: even per factor of distance, so no stretch of the way changes faster than another.
    static double toward(double px){return px<=from?0:px>=to?1:std::log(px/from)/std::log(to/from);}
    static int paint(unsigned house){return int(rnd(int(house%9973),42,187)*5.999);}
    static int rowOf(int mat,Kind k,unsigned house){return k==Corrugated?mats:k==Folded?mats+1:k==Plates?mats+2+paint(house):mat;}
    static bool has(Kind k){return k!=None&&k!=Colossal&&k!=Corrugated;}                                                            // corrugated: held back, one house in 100 is 7 % off; colossal bodies have joints and stains of many metres: always computed
    void make(int i,const Weather& w);
    void make(const Weather& w){for(int i=0;i<rows;++i)make(i,w);}
    bool read(int mat,Kind k,P p,P n,double px,unsigned id,const Weather& w,const Cause& q,Surface& s)const{
        const unsigned h=q.house?q.house:k==Plates?1:id;const Row& r=row[rowOf(mat,k,h)];if(!r.on)return false;
        const bool flat=std::abs(n.y)>.7;const double age=std::clamp(w.age+.3*(rnd(int(h),21,5)-.5),0.,1.)*(ages-1),wet=soaked(q.water);const int i=std::min(ages-2,int(age)),u=std::min(wets-2,int(wet));const double t=age-i;double v[5]={0,0,0,0,0};
        const auto below=[&](double h){return flat?0:q.street>1e8?h/6.6:std::max(0.,std::min(q.street+px/2,h)-std::max(q.street-px/2,-h))/px;};const auto sum_=[](double g,double L){return g<0?-L*(1-std::exp(g/L)):L*(1-std::exp(-g/L));};const double low=below(foot),mud=flat?0:q.street>1e8?soil/6.6:std::min(low,(sum_(q.street+px/2,soil)-sum_(q.street-px/2,soil))/px),
            near_=q.under>1e8?0:fade(.2,to,px),top=flat?0:(1-low)*(eave/3.3*(1-near_)+(near_>0?near_*std::min(1.,(sum_(q.under+px/2,eave)-sum_(q.under-px/2,eave))/px):0)),zone[zones]={flat?0:1-low-top,low-mud,flat?1.:0.,mud,top};                    // Cause::ground: metres above the street if the caller knows it without a ray; share of the pixel that lies in the foot
        double green=0;if(k==Folded){if(!row[mats+8].on)return false;const double a=flat?-p.x:p.x*n.z-p.z*n.x,b=flat?p.z:p.y,old=age/(ages-1);
            for(int e=0;e<9;++e)for(int f=0;f<2;++f)green+=(f?.1:.9)/9*share(.25+noise((a+(e%3-1)*px/3)/.7,(b+(e/3-1)*px/3)/1.6,105)*.5+.9*old*(f&&!flat?.3:1)+.25*w.wet-.95,.3125,gone_(.5,0));}
        // An aged row replaces the ordinary means, including all five
        // accumulated channels. Select that row before interpolation.
        // RGB and roughness have identical weights, so combine them in
        // parallel and keep the original sequence of additions per channel.
        if(green==0&&wet==0&&!q.old&&q.under>1e8&&q.street>1e8){
            const auto add=[&](int z){
                const double w0=zone[z]*(1-t),w1=zone[z]*t;
                const Mean& a=r.at[z][0][i];const Mean& b=r.at[z][0][i+1];
                for(int c=0;c<3;c++){v[c]+=w0*a.c[c];v[c]+=w1*b.c[c];}
                v[3]+=w0*a.rough;v[3]+=w1*b.rough;
                v[4]+=w0*a.metal;v[4]+=w1*b.metal;
            };
            if(flat)add(2);else{add(0);add(1);add(3);add(4);}
        }else{
            auto accumulate=[&](double weight,const Row& list){
                if(weight==0)return;
                for(int z=0;z<zones;++z){
                    if(zone[z]==0)continue;
                    for(int a=0;a<2;++a){
                        double pair=weight*zone[z]*(a?wet-u:1-wet+u);
                        if(pair<=0)continue;
                        for(int b=0;b<2;++b){
                            double fraction=pair*(b?t:1-t);
                            if(fraction<=0)continue;
                            const Mean& m=list.at[z][u+a][i+b];
                            for(int c=0;c<3;c++)v[c]+=fraction*m.c[c];
                            v[3]+=fraction*m.rough;v[4]+=fraction*m.metal;
                        }
                    }
                }
            };
            if(q.old&&grown[size_t(rowOf(mat,k,h))][0].on){
                const auto& G=grown[size_t(rowOf(mat,k,h))];
                const double D=std::clamp(w.wet/dampest,0.,1.)*(damps-1);
                const int d0=std::min(damps-2,int(D));
                accumulate(1-D+d0,G[size_t(d0)]);
                accumulate(D-d0,G[size_t(d0+1)]);
            }else{
                accumulate(1-green,r);
                if(green>0)accumulate(green,row[mats+8]);
            }
        }
        if(k==Plates&&!flat){Wall m{k,mat,id,h,px,0,0,w.stone};const P one=Wall::paintOf(h,0),two=Wall::paintOf(h,1),mid=mix(one,two,Wall::beltH/3.3);P s_{0,0,0};const double a=p.x*n.z-p.z*n.x,rows_=fade(4,8,px),wide=std::min(px,8.);
            for(double y_=p.y-wide/2,end=p.y+wide/2;y_<end&&rows_>0;){const auto r_=m.strake(a,y_);const double top_=std::min(end,y_+std::max(1e-6,r_.h-r_.v));s_=s_+(r_.belt?two:one)*((1+.07*(rnd(r_.j,43,h%991)-.5))*(top_-y_)/wide);y_=top_+1e-9;}s_=s_*rows_+mid*(1-rows_);const double part=.72,f[3]={s_.x/mid.x,s_.y/mid.y,s_.z/mid.z};for(int c=0;c<3;++c)v[c]*=1+part*(f[c]-1);}       // part: how much of the colour is still paint, not chalk or rust
        const double big=keep(5.2,px),x=flat?p.x:p.x*n.z-p.z*n.x,y=flat?p.z:p.y,pour=k==CastBoards&&!flat?1+.13*keep(2.56,px)*(rnd(int(std::floor(y/2.56)),int(h%31),87)-.5):1,tone=(q.quay>0?1-q.quay*(q.old?.14:.25)*below(.5):1)*toneOf(h,id)*(q.run>0?1-track(q,x,y,px,true).dark:1)*pour*(1+(big>0?.14*big*(noise(x/2.6,y/2.6,int(h%97)+231)-.5):0));                                         // clouds of several metres and the pours of concrete stay
        s.flat=n;s.normal=n;s.colour={std::clamp(v[0]*tone,.004,.9),std::clamp(v[1]*tone,.004,.9),std::clamp(v[2]*tone,.004,.9)};s.rough=v[3];s.metal=v[4];return true;}
};
// PWC99 exact footprints and directional relief, ABI unchanged.


template<bool albedo=false> inline Surface footprintDetail99(Kind k,int mat,P p,P n,double px,unsigned id,
                                    const Weather& w,const Cause& q){
    Wall m=wall(k,mat,px,id,w,q);const Chart c=chart(p,n);
    m.level=c.flat; const double a=c.a,b=c.b; m.set(q,b);
    const double open=1.;
    double da=0,db=0;
    if constexpr(!albedo){
        const double e=std::max(.0006,.5*px);
        derivatives(m,a,b,e,da,db);
    }
    Look l=m.look(a,b,open);Surface s;s.flat=n;const double tone=toneOf(m.house,id);P col=l.c*tone;double rough=l.rough,soft_=1;
    if(!c.flat){
        if(l.porous>0&&k!=Boards){const double low=q.ground<3?lowExp(q.ground,.7,px):0,need=w.wet*(.05+1.0*q.shade)*open+.75*low*w.wet,m1=fade(.15,1.8,px),m2=fade(.017,.2,px),spot=noise(a/.55,b/.8,house_(id)+176)*.6*m1+.3*(1-m1)+noise(a/.06,b/.06,177)*.3*m2+.15*(1-m2);
            const double g=(q.quay>0?.12+.88*lowExp(std::max(0.,q.ground),.16,px):1)*share(spot+need-.92,.3125,gone_(.6,m1),gone_(.3,m2))*(1-.8*q.hand)*l.porous;col=mix(col,P{.085,.105,.045},nature::grown()*.6*g*(.4+.6*w.age));rough=std::min(1.,rough+nature::grown()*.1*g);}
    }else if(n.y>0){col=mix(col,w.stone*.8,.5*w.dust*(.6+.8*(noise(a/1.9,b/1.9,138)-.5)*keep(1.9,px)));
    }
    s.colour={std::clamp(col.x,.004,.9),std::clamp(col.y,.004,.9),std::clamp(col.z,.004,.9)};s.metal=l.metal;
    if constexpr(albedo)return s;
    double x=da*soft_,y=db*soft_;const double lean=std::hypot(x,y),most=1.7;if(lean>most){x*=most/lean;y*=most/lean;}s.normal=(n+c.along*x+c.up*y).unit();
    s.rough=std::pow(std::clamp(sq_(sq_(rough))+l.lost,1e-5,1.),.25);return s;

}
template<bool albedo=false> inline Surface footprint99(Kind k,int mat,P p,P n,double px,unsigned id,const Weather& w,Cause q){
    real(p,n,q);
    if(q.far()&&px>Means::from&&Means::has(k)){
        Surface s;
        if(q.far()->read(mat,k,p,n,px,id,w,q,s)){
            double t=Means::toward(px);if(t>=1)return s;
            Cause near_=q;near_.stored(nullptr,q.ground);near_.blended=true;
            Surface d=footprintDetail99<albedo>(k,mat,p,n,px,id,w,near_);
            d.colour={d.colour.x*std::pow(s.colour.x/d.colour.x,t),d.colour.y*std::pow(s.colour.y/d.colour.y,t),d.colour.z*std::pow(s.colour.z/d.colour.z,t)};
            if constexpr(albedo)return d;
            d.rough=d.rough+(s.rough-d.rough)*t;d.metal=d.metal+(s.metal-d.metal)*t;d.normal=mix(d.normal,s.normal,t).unit();
            return d;
        }
    }
    return footprintDetail99<albedo>(k,mat,p,n,px,id,w,q);
}

// Same call as civ::surface(), with the causes. p and n in the part's own metres; px: pixel on the surface in metres.
template<bool albedo=false> inline Surface surface(int mat,P p,P n,double px,unsigned id,const Weather& w,const Cause& q={}){
    if(q.age>=0){Weather own=w;own.age=std::clamp(q.age,0.,1.);own.wet=std::clamp(q.damp,0.,Means::dampest);Cause r=q;r.age=-1;r.old=true;r.shade=.5;return surface<albedo>(mat,p,n,px,id,own,r);}
    const Kind k=q.as!=None?q.as:kind(mat);if(k==None)return civ::surface(mat,p,n,px,id,w,q.under<1e8?q.under:6);
    // Existing unoccluded dry path. At shorter distances, near sources
    // of dirt, a changed coating or active close-up, use the full solver.
    if(px>=.06&&q.age<0&&!q.old&&q.as==None&&q.ground>=3&&q.under>1e8&&
       q.water==0&&q.run==0&&q.quay==0&&q.hand==0&&!closeUp(16)&&!closeUp(32))
        return footprint99<albedo>(k,mat,p,n,px,id,w,q);
    if(q.far()&&px>Means::from&&Means::has(k)){P p_=p,n_=n;real(p_,n_,q);Surface s;if(q.far()->read(mat,k,p_,n_,px,id,w,q,s)){const double t=Means::toward(px);if(t>=1)return s;
        Cause near_=q;near_.stored(nullptr,q.ground);near_.blended=true;Surface d=surface<albedo>(mat,p,n,px,id,w,near_);d.colour={d.colour.x*std::pow(s.colour.x/d.colour.x,t),d.colour.y*std::pow(s.colour.y/d.colour.y,t),d.colour.z*std::pow(s.colour.z/d.colour.z,t)};if constexpr(albedo)return d;
            d.rough=d.rough+(s.rough-d.rough)*t;d.metal=d.metal+(s.metal-d.metal)*t;d.normal=mix(d.normal,s.normal,t).unit();return d;}}
    real(p,n,q);px=std::max(px,1e-5);Wall m=wall(k,mat,px,id,w,q);const Chart c=chart(p,n);m.level=c.flat;const double a=c.a,b=c.b;m.set(q,b);
    // Rain reaches the wall only below the shelter of the edge above it.
    const double dry=c.flat||q.under>1e8?0:q.seen*(1-soft((q.under-1.1*q.out-.22*(noise(a/.35,b/.6,house_(id)+129)-.5)*std::min(1.,q.out/.2)*keep(.7,px))/(.25+.5*q.out))),open=1-dry;
    double da=0,db=0;
    if constexpr(!albedo){
        const double e=std::max(.0006,.5*px);
        derivatives(m,a,b,e,da,db);
    }
    Look l=m.look(a,b,open);Surface s;s.flat=n;const double tone=toneOf(m.house,id);P col=l.c*tone;double rough=l.rough,soft_=1;
    if(!c.flat){
        // Below an edge water runs down in strands that thin out; dust stays where no rain comes.
        if(q.under<1e8){
            const double run=(q.run>0?.35:1)*runs(a,b,q.under-q.out*.6,px,id%251+130)*open*(.35+.65*w.wet)*(.4+.6*l.soak)*q.seen*1.5;
            col=mix(col,k==Corrugated||k==Plates?P{.17,.085,.045}:P{.085,.082,.068},std::min(.75,.62*run));rough=std::min(1.,rough+.06*run);col=mix(col,mix(w.stone,{.42,.38,.32},.6),.22*dry*(.4+w.dust));
        }
        // At the ground: rain throws up soil in drops, damp climbs and leaves salt where it dries.
        if(q.ground<2.5){
            const double k1=fade(.003,.04,px),k2=fade(.015,.25,px),drops=share(noise(a/.009,b/.009,132)*.6*k1+.3*(1-k1)+noise(a/.05,b/.05,133)*.4*k2+.2*(1-k2)-.42,1/6.,gone_(.6,k1),gone_(.4,k2)),mud=q.seen*lowExp(q.ground,.17,px);col=mix(col,w.stone*.55,std::min(.9,.8*mud*(.25+.75*drops)));
            if(l.porous>0&&!(q.quay>0)){const double top=.28+.45*w.wet*noise(a/.9,1.7,134)+.05*noise(a/.12,5.1,135)+.10*(noise(a/2.7,house_(id),148)-.5);const auto sum_=[](double x){return x<=0?0.:x<1?x*x*x*(1-.5*x):x-.5;};const double g=std::max(0.,q.ground),wide=std::max(px,1e-4);const auto part_=[&](double y){return y<0?y+.1*sum_((-y-top)/.1):y-.1*sum_((y-top)/.1);};const double damp=l.porous*q.seen*(part_(g+wide/2)-part_(g-wide/2))/wide,ws=std::sqrt(.0025+px*px/6),salt=l.porous*q.seen*.05/ws*std::exp(-sq_((g-top-.05)/ws));col=col*(1-.24*damp);col=mix(col,{.60,.585,.55},.22*salt*w.age*noise(a/.2,b/.1,136));}
            rough=std::min(1.,rough+.2*mud*(rough<.6));
        }
        // By the water (0 everywhere else): damp climbs to the knee or the hip, uneven from metre to metre, dries in tide lines, and salt blooms and lifts the paint above it.
        if(q.quay>0&&q.ground<2.6&&k!=Boards){
            const double k1=fade(.05,.8,px),k2=fade(.012,.15,px),climb=climbOf(a,px,q.corner),g=std::max(0.,q.ground),g_=g+.13*(noise(a/.14,b/.11,375)-.5)*k1+.04*(noise(a/.035,b/.03,377)-.5)*k2;
            const double w_=std::max(.03+.30*sq_(noise(a/.85,4.4,374)),px),wet_=q.quay*q.seen*soft(.5+(climb-g_)/(2*w_)),patchy=.35+1.3*(noise(a/.42,b/.30,372)*k1+.5*(1-k1));
            col=col*(1-wet_*patchy*(q.old?.62:1.)*(.17+.20*(1-soft(g/std::max(.2,climb)))));rough=rough-(rough-.55)*.35*wet_*(1-soft(g/.35));
            for(int l=0;l<3;++l){const double y=climb*(1.03-.30*l)+.03*(noise(a/.23,l*5.3,363)-.5),s=std::max(.013+.007*l,px*.6);col=mix(col,{.62,.60,.56},std::min(.8,q.quay*q.seen*(l?.20-.06*l:.62)*(.013+.007*l)/s*std::exp(-sq_((g_-y)/s))*(.10+1.5*sq_(noise(a/.45,l*3.7,364)*k1+.5*(1-k1)))));}
            const double bloom=q.quay*q.seen*std::exp(-sq_((g_-climb-.05)/.13))*share(noise(a/.19,b/.14,365)*.6*k1+.3*(1-k1)+noise(a/.021,b/.017,366)*.4*k2+.2*(1-k2)-.50,.22,gone_(.6,k1),gone_(.4,k2));col=mix(col,{.62,.60,.56},.55*bloom);
        }
        // Sides of doors: rubbed by shoulders, barrels and carts, the paint gone at the very edge.
        if(q.gap<.30&&q.ground<1.9){const double k1=fade(.02,.25,px),high=soft((1.75-q.ground)/.5),at=high*std::exp(-q.gap/.055)*(.35+1.3*noise(q.gap/.03,b/.085,371)*k1+.65*(1-k1)),grime_=high*std::exp(-q.gap/.13)*.35;col=col*(1-grime_);col=mix(col,w.stone*.95,std::clamp(at,0.,1.)*.75);rough=rough-(rough-.5)*.5*std::clamp(at,0.,1.);}
        // Hands: grease darkens, polishes and wears the relief down, between hip and shoulder.
        if(q.hand>0&&q.ground<2.2){const double at=q.hand*std::exp(-sq_((q.ground-1.08)/.27))*(.45+1.1*noise(a/.11,b/.09,137)*keep(.2,px)+.55*(1-keep(.2,px)))*.8,t=std::clamp(at,0.,1.);col=mix(col,P{col.x*.62,col.y*.56,col.z*.48},.75*t);rough=mix({rough,0,0},{std::min(rough,.42),0,0},.8*t).x;soft_=1-.6*t;}
        // Green film and moss: only on mineral walls that stay damp, first low down and in the runs, never where hands or the sun keep it dry.
        if(l.porous>0&&k!=Boards){const double low=q.ground<3?lowExp(q.ground,.7,px):0,need=w.wet*(.05+1.0*q.shade)*open+.75*low*w.wet,m1=fade(.15,1.8,px),m2=fade(.017,.2,px),spot=noise(a/.55,b/.8,house_(id)+176)*.6*m1+.3*(1-m1)+noise(a/.06,b/.06,177)*.3*m2+.15*(1-m2);
            const double g=(q.quay>0?.12+.88*lowExp(std::max(0.,q.ground),.16,px):1)*share(spot+need-.92,.3125,gone_(.6,m1),gone_(.3,m2))*(1-.8*q.hand)*l.porous;col=mix(col,P{.085,.105,.045},nature::grown()*.6*g*(.4+.6*w.age));rough=std::min(1.,rough+nature::grown()*.1*g);}
    }else if(n.y>0){col=mix(col,w.stone*.8,.5*w.dust*(.6+.8*(noise(a/1.9,b/1.9,138)-.5)*keep(1.9,px)));
        if(closeUp(32)&&px<.25){
            const double f=keep(.33,px),f2=keep(.12,px),cloud=.55*(noise(a/.62,b/.62,651)-.5)+.30*(noise(a/.21,b/.21,652)-.5)*f2;double dirt=.10+.30*cloud;
            if(q.rim<1e8){const double hem=.012+.030*noise(q.across/.27,3.7,655);dirt+=.42*std::exp(-q.rim/hem)*(.4+1.2*noise(a/.09,b/.09,656));
                const double bent=q.across+.05*(noise(q.across/.23,q.low/.11,659)-.5),here=soft((noise(q.across/1.3,5.1,660)-.42)*4),reach=.04+.22*noise(q.across/.19,8.3,667),strand=soft((noise(bent/.11,q.low/.5,657)*.7+noise(bent/.43,q.low/.9,658)*.5-.54)*3);dirt+=.46*here*std::exp(-q.low/reach)*strand+.16*std::exp(-q.low/.10)*(.3+1.4*noise(q.across/.37,2.9,668));}
            const Mark pool=mark(a,b,1.9,1.6,.5,.06,.19,.55,px,653);const double tide=std::exp(-sq_((pool.dish-.16)/.10))*(pool.dish>0?1:0);
            col=mix(col,mix(w.stone*.42,P{.115,.105,.085},.6),std::clamp(f*(.62*dirt+.13*tide),0.,.72));col=col*(1+.22*f*grain(a,b,.05,4,px,654));
        }}
    if(q.old&&l.porous>0&&Means::grows(k)){
        if(c.flat&&n.y>0){const double m1=fade(.15,1.8,px),m2=fade(.017,.2,px),spot=noise(a/.55,b/.8,house_(id)+176)*.6*m1+.3*(1-m1)+noise(a/.06,b/.06,177)*.3*m2+.15*(1-m2),g=share(spot+.72*w.wet-.92,.3125,gone_(.6,m1),gone_(.3,m2))*l.porous;col=mix(col,P{.085,.105,.045},nature::grown()*.6*g*(.4+.6*w.age));rough=std::min(1.,rough+nature::grown()*.1*g);}      // moss on old roofs and ledges
        const double much=l.porous*(1-.85*q.hand)*soft((m.age-.38)/.5)*(.40+.60*std::min(1.,w.wet/.8))*(k==Stones?1.:k==CastBoards?.8:k==Tiles?.6:k==Rammed?.5:k==Bricks?.45:.14)*(q.ground<.4?soft(q.ground/.4):1);
        if(much>.004&&!nature::on()){const P grown_=lichen(a,b,much,px,m.house,col);rough=std::min(1.,rough+.05*(std::abs(grown_.x-col.x)+std::abs(grown_.y-col.y)));col=grown_;}
    }
    if(q.run>0&&!c.flat){const Track t=track(q,a,b,px,false);col=col*(1-t.dark);col=mix(col,P{.075,.10,.04},std::min(.8,.7*nature::grown()*t.moss*l.porous));col=mix(col,P{.62,.60,.56},std::min(.8,t.salt));rough=rough-(rough-.5)*.4*std::min(1.,2*t.dark);}
    // Rain now: pores fill and go dark, then a film closes over them and shines.
    if(q.water>0){const double wetted=std::clamp(q.water*open*1.25+.35*(noise(a/.6,b/.9,139)-.5)*q.water*keep(1.2,px),0.,1.),soak=wetted*l.soak;col=P{std::pow(std::max(1e-6,col.x),1+.45*soak),std::pow(std::max(1e-6,col.y),1+.42*soak),std::pow(std::max(1e-6,col.z),1+.38*soak)};rough=mix({rough,0,0},{.14,0,0},soft(wetted*1.5-.35)).x;}
    s.colour={std::clamp(col.x,.004,.9),std::clamp(col.y,.004,.9),std::clamp(col.z,.004,.9)};s.metal=l.metal;
    if constexpr(albedo)return s;
    double x=da*soft_,y=db*soft_;const double lean=std::hypot(x,y),most=1.7;if(lean>most){x*=most/lean;y*=most/lean;}s.normal=(n+c.along*x+c.up*y).unit();
    s.rough=std::pow(std::clamp(sq_(sq_(rough))+l.lost,1e-5,1.),.25);return s;
}
inline void Means::make(int i,const Weather& w0){
    const Kind as=i==mats?Corrugated:i==mats+1||i==mats+8?Folded:None;const int mat=i<mats?i:as!=None?int(Rust):int(Plate);const Kind k=as!=None?as:kind(mat);if(!has(k)||(k==Plates&&i<mats))return;
    unsigned houses[48];for(unsigned h=1,n=0;n<48;++h)if(k!=Plates||paint(h)==i-mats-2)houses[n++]=h;constexpr int N=4800;
    for(int own=-1;own<(aged()&&i<mats&&grows(k)?damps:0);++own){Row& to_=own<0?row[i]:grown[size_t(i)][size_t(own)];
    for(int zone=0;zone<zones;++zone)for(int wet=0;wet<wets;++wet)for(int g=0;g<ages;++g){if(zone>2)continue;double v[5]={0,0,0,0,0},vm[3]={0,0,0},m1=0,m2=0,m3=0;const int n_=zone<2?2*N:N;
        for(int j=0;j<n_;++j){Cause q;q.as=as;q.only=as==Folded?i==mats+8:k==Plates?0:-1;q.house=houses[j%48];q.water=.8*wet/(wets-1);Weather w=w0;w.age=g/double(ages-1)-.3*(rnd(int(q.house),21,5)-.5);if(own>=0){q.old=true;w.wet=dampest*own/(damps-1);}const unsigned id=unsigned(j)*7+1;const double x=60*rnd(j,1,881),y_=(j+rnd(j,2,881))/n_,y=zone==1?foot*y_:foot+(6.6-foot)*y_;const bool flat=zone==2;
            if(!flat){q.under=3.3-std::fmod(y,3.3);q.out=.12;q.ground=y;}const P p=flat?P{x,0,60*rnd(j,3,881)}:P{x,y,0},n=flat?P{0,1,0}:P{0,0,1};const Surface a=surface(mat,p,n,.02,id,w,q);const double t=1/(n_*toneOf(q.house,id)),mud=zone==1?std::exp(-y/soil):zone==0?std::exp(-q.under/eave):0,by=zone==1?mud*mud*mud:mud;vm[0]+=a.colour.x*t*by;vm[1]+=a.colour.y*t*by;vm[2]+=a.colour.z*t*by;m1+=mud/n_;m2+=mud*mud/n_;m3+=by/n_;
            v[0]+=a.colour.x*t;v[1]+=a.colour.y*t;v[2]+=a.colour.z*t;if(j%4==0)v[3]+=surface(mat,p,n,1.,id,w,q).rough*4/n_;v[4]+=a.metal/n_;}
        Mean& m=to_.at[zone][wet][g];for(int c=0;c<3;++c)m.c[c]=float(v[c]);m.rough=float(v[3]);m.metal=float(v[4]);
        if(zone<2){Mean& s=to_.at[zone?3:4][wet][g];s=m;for(int c=0;c<3;++c){if(zone==1){const double all=vm[c]/m3;s.c[c]=float(all);m.c[c]=float((v[c]-all*m1)/(1-m1));continue;}const double slope=(vm[c]-v[c]*m1)/(m2-m1*m1);m.c[c]=float(v[c]-slope*m1);s.c[c]=float(v[c]-slope*m1+slope);}}}     // a straight line through colour against mud: keeps the mean of the strip exactly
    to_.on=true;}}
// Share of a sun's light that the wall's own relief lets through at this point: joints, waves and ledges of a few centimetres cast real shadows.
// sun: direction in the same frame as p and n. Multiply it with the free share of the sun's disc, NOT with skylight. 1 when the relief is too fine to see.
inline double fullRelief99(int mat,P p,P n,P sun,double px,unsigned id,const Weather& w,const Cause& q={}){
    const Kind k=q.as!=None?q.as:kind(mat);real(p,n,q);const double up=sun.dot(n);if(k==None||up<=0)return 1;Wall m=wall(k,mat,px,id,w,q);const Chart c=chart(p,n);m.level=c.flat;m.set(q,c.b);const double x=sun.dot(c.along),y=sun.dot(c.up),side=std::hypot(x,y);if(side<1e-6)return 1;
    // size: the relief that throws most of the shadow; from there on its mean takes over, so nothing drops out at a distance.
    static const double mean[12][5]={{},{.01,.02,.03,.05,.08},{1.73,5.27,10.42,15.8,20.3},{0,.38,1.49,3.38,4.32},{0,.15,.52,1.37,2.69},{0,.04,12.75,35.3,51.7},{1.43,2.34,4.93,8.12,9.7},{2.58,3.51,3.67,4.47,4.71},{.01,.09,.77,2.34,4.35},{.06,.08,.33,1.32,2.11},{.07,.15,1.08,2.02,5.6},{.15,.45,1.03,2.07,3.85}},granite[5]={0,1.15,5.76,11.77,20.3},size[12]={1,.010,.028,.035,.010,.026,.035,.012,.012,.014,.050,.030};
    const double fade=keep(size[k],px),ribs=k==Corrugated||k==Folded?2*sq_(x/side):1,lost=m.level&&k==Rammed?0:std::min(.95,ribs*faded(mat==Granite?granite:mean[k],side/up));if(fade<=0)return 1-lost;
    const double most=k==Corrugated?.020:k==Folded?.027:k==Stones?.03:k==Boards?.017:k==Render?.016:k==Plates?.012:.013,h0=m.height(c.a,c.b),far=std::min(.12,most*side/up);double free=1;
    for(int i=0;i<9;++i){const double t=(i+.6)/9,d=far*t*t+std::max(.0008,px*.5),rise=m.height(c.a+x/side*d,c.b+y/side*d)-h0-d*up/side,blur=.0003+.02*d+.25*px;free=std::min(free,std::clamp(1-rise/blur,0.,1.));}
    return 1-fade*(1-std::min(1.,free))-(1-fade)*lost;
}
// All tabulated wall relief bands have size <=.05 m. For px>=.06 m
// keep() is identically zero. Only the chart axes, normal, material and
// light direction remain in lit(); position, weather, key and px have
// dropped out. Memoize only that closed expression, with exact inputs.
// This does not store a visibility decision or an image sample.
inline double lit(int mat,P p,P n,P sun,double px,unsigned id,const Weather& w,const Cause& q={}){
    if(q.as==None&&px>=.06&&q.scale.x==1&&q.scale.y==1&&q.scale.z==1){
        const auto k=kind(mat);
        if(k==None)return 1.;
        if(k<=Plates){
            struct Slot {P n,d;int mat=0;double v=0;bool valid=false;};
            static thread_local Slot slots[128]{};
            static_assert(sizeof(P)==24);
            std::uint64_t t[6];std::memcpy(t,&n,24);std::memcpy(t+3,&sun,24);
            auto h=(t[0]^7*t[1]^17*t[2]^23*t[3]^29*t[4]^43*t[5]^unsigned(mat))*0x9e3779b97f4a7c15ULL;
            auto& m=slots[h>>57];
            if(m.valid&&m.mat==mat&&!std::memcmp(&n,&m.n,sizeof(P))&&!std::memcmp(&sun,&m.d,sizeof(P)))return m.v;
            const double v=fullRelief99(mat,p,n,sun,px,id,w,q);
            m={n,sun,mat,v,true};return v;
        }
    }
    return fullRelief99(mat,p,n,sun,px,id,w,q);
}
// Finds edge and ground by three short rays, so no house has to store them. at: point hit, flat: true normal, up: away from the ground, all in one frame.
// ahead(from, direction, far): metres to the next body, or far. land: metres above bare land if the caller knows it, for ground that is no body.
template<class Ahead> Cause causes(P at,P flat,P up,double px,Ahead ahead,double land=1e9){
    Cause q;q.ground=land;if(std::abs(flat.dot(up))>.7)return q;q.seen=skin::keep(3,px);if(q.seen<=0)return q;
    const P side=(up-flat*up.dot(flat)).unit(),o=at+flat*.05;const double a=ahead(o,side,9);
    if(a<9){q.under=a;q.out=.10;const double b=ahead(at+flat*.35,side,a+.6);if(b<a+.6)q.out=.45;}      // a sill, or a roof and a balcony
    q.ground=std::min(q.ground,ahead(at+flat*.07,side*-1.,3));if(q.ground>=3)q.ground=1e9;return q;
}
// Hands at a door: along: metres sideways from the middle of the opening, half: half its width.
inline double hands(double along,double half){return std::clamp(1.35-std::abs(std::abs(along)-half-.12)/.45,0.,1.);}
// Share of the day a wall lies in shade, from its outward direction and the sun's daily circle: axis: the planet's axis, up: away from the ground,
// lift: sine of the sun's height above the equator today (0 as a mean over the year). Terrain and neighbours not counted.
inline double shadedOver(P flat,P up,P axis,double lift){
    const P e=(std::abs(axis.dot(flat))<.99?axis.cross(flat):axis.cross(up)).unit(),f=axis.cross(e);const double c=std::sqrt(std::max(0.,1-lift*lift));double day=0,sun=0;
    for(int i=0;i<48;++i){const double t=i*2*M_PI/48;const P q=axis*lift+(e*std::cos(t)+f*std::sin(t))*c;const double h=q.dot(up);if(h<=0)continue;day+=h;sun+=std::max(0.,q.dot(flat))*std::min(1.,h*4);}
    return day>0?std::clamp(1-1.5*sun/day,0.,1.):1;
}
inline double shadedOnce(P flat,P up,P axis,double lift){
    struct Turn {double c[48],s[48];};static const Turn turn=[]{Turn q;for(int i=0;i<48;++i){volatile double t=i*2*M_PI/48;q.c[i]=std::cos(t);q.s[i]=std::sin(t);}return q;}();
    const P e=(std::abs(axis.dot(flat))<.99?axis.cross(flat):axis.cross(up)).unit(),f=axis.cross(e);const double c=std::sqrt(std::max(0.,1-lift*lift));double day=0,sun=0;
    for(int i=0;i<48;++i){const P q=axis*lift+(e*turn.c[i]+f*turn.s[i])*c;const double h=q.dot(up);if(h<=0)continue;day+=h;sun+=std::max(0.,q.dot(flat))*std::min(1.,h*4);}
    return day>0?std::clamp(1-1.5*sun/day,0.,1.):1;
}
inline double shaded(P flat,P up,P axis,double lift=0){
    static const bool keep=[]{const char* p=std::getenv("PERI_CIV_SHADEKEEP");return p&&*p=='1';}();if(!keep)return shadedOver(flat,up,axis,lift);
    struct Kept {std::uint64_t in[10];double out;bool full;};static thread_local Kept kept[256]{};
    const double now[10]={flat.x,flat.y,flat.z,up.x,up.y,up.z,axis.x,axis.y,axis.z,lift};std::uint64_t in[10],h=0;std::memcpy(in,now,sizeof in);for(std::uint64_t q:in){h=(h^q)*0x9E3779B97F4A7C15ull;h^=h>>29;}
    Kept& k=kept[h&255];if(k.full&&!std::memcmp(k.in,in,sizeof in))return k.out;
    k.out=shadedOnce(flat,up,axis,lift);std::memcpy(k.in,in,sizeof in);k.full=true;return k.out;
}
}
