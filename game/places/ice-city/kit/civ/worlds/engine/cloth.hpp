#pragma once
// Cloth: weave, seams, hems, stripes, mending, sun, water and dust; and the light that comes through. Shape in sag.hpp.
// Every feature fades into its own mean once finer than a pixel. No light in here.
#include "wall.hpp"
#include "sag.hpp"
namespace civ::cloth {
using namespace wall::part;using wall::sq_;
struct Result {
    Surface s;                                                   // colour: light sent back on the side that is looked at; normal and flat in the box's axes (x along u, y along v, z along w), towards the viewer
    P through;                                                   // light let through, scattered. Add to the matt light: through x (sun and sky that fall on the OTHER side), same units as colour
};
// Share of repeating bands: pitch W, band of width g around `at`.
inline double band(double x,double W,double at,double g,double px){const double k=keep(W,px),d=x-at-std::floor((x-at)/W+.5)*W;return k*std::min(1.,cover(d,g,px)+cover(d-W,g,px)+cover(d+W,g,px))+(1-k)*g/W;}
inline P dye(int mat,unsigned k){switch(mat){case Saffron:return {.50,.235,.055};case Indigo:return {.070,.105,.20};case Wool:return {.54,.475,.375};case Olive:return {.20,.21,.105};case Clay:return {.43,.17,.085};
    default:{const double r=skin::rnd(int(k),6,1);return r<.4?P{.44,.085,.05}:r<.7?P{.53,.34,.10}:P{.095,.15,.225};}}}
struct Sheet {
    sag::Hang h;int mat;unsigned id;double px,age,dust;P stone;
    static constexpr double panel=.82,hem=.030,lap=.020;
    double edge(double x,double z)const{return std::min(h.X-std::abs(x),h.Z-std::abs(z));}
    double seamAt(double x)const{return x+panel*rnd(int(id),61,7);}                     // cloth comes in widths, sewn side by side
    struct Patch {double in=0,rim=0,tone=0;};
    Patch patch(double x,double z)const{                          // mended with a square of another cloth
        constexpr double W=1.25,H=.95;const double odds=.10+.35*age,k=keep(.2,px);Patch p;p.in=(1-k)*odds*.026/(W*H);p.rim=(1-k)*odds*.0038/(W*H);if(k<=0)return p;
        const int i=int(std::floor(x/W)),j=int(std::floor(z/H));if(rnd(i,j,id%991+62)>=odds)return p;const double a=.055+.05*rnd(i,j,63),b=.055+.05*rnd(j,i,64),t=.5*(rnd(i,j,65)-.5),X=x-(i+.25+.5*rnd(i,j,66))*W,Y=z-(j+.25+.5*rnd(j,i,67))*H,u=X*std::cos(t)+Y*std::sin(t),v=Y*std::cos(t)-X*std::sin(t),d=std::min(a-std::abs(u),b-std::abs(v));
        p.in+=k*std::clamp(d/std::max(px,1e-5)+.5,0.,1.);p.rim+=k*cover(d-.006,.004,px)*(d>-px?1:0);p.tone=rnd(i,j,68)-.5;return p;
    }
    double relief(double x,double z)const{                        // what is sewn and woven on top of the shape, metres
        const double e=edge(x,z),sx=seamAt(x),d=sx-std::floor(sx/panel+.5)*panel;double r=.0011*(1-soft((e-hem)/.002))*keep(.03,px)+.0010*(1-soft((std::abs(d)-lap/2)/.002))*keep(lap,px);
        const double run=std::abs(d)<.03?z:h.X-std::abs(x)<h.Z-std::abs(z)?z:x,st=.5+.5*std::cos(6.2832*run/.0065);                                                                             // stitches draw the cloth in
        r-=.0007*st*(std::exp(-sq((e-hem+.004)/.0016))+std::exp(-sq((std::abs(d)-lap/2+.003)/.0016)))*keep(.0065,px);r+=.0012*patch(x,z).in*keep(.03,px);
        r+=.0006*(noise(x/.012,z/.18,id%97+69)-.5+noise(z/.012,x/.16,id%97+70)-.5)*keep(.024,px);                                                                                              // threads under unequal pull
        return r+.00016*std::sin(6.2832*x/.0019)*std::sin(6.2832*z/.0019)*keep(.0019,3*px)+.00014*slub(x,z);
    }
    static double sq(double x){return x*x;}
    double slub(double x,double z)const{const double k=keep(.0034,3*px);return k<=0?0:k*(soft((noise(x/.0017,z/.085,id%89+71)-.70)*4)+soft((noise(z/.0017,x/.07,id%89+72)-.70)*4)-.18);}      // thick places in hand-spun thread
    Result look(double x,double z,int side,double water)const{
        const double e=edge(x,z),sx=seamAt(x);const int w=int(std::floor(sx/panel));const double kp=keep(panel,px),d=sx-std::floor(sx/panel+.5)*panel;
        P c=dye(mat,id);const double r=rnd(w,int(id),73)-.5;c=c*(1+.10*r*kp);
        if(!h.hung&&rnd(int(id),74,1)<.5){const P other=rnd(int(id),75,1)<.6?P{.56,.50,.40}:c*.45;const double broad=band(x,.41,.10,.115,px),thin=band(x,.41,.245,.018,px);c=mix(c,other,std::min(1.,broad+thin));}       // woven stripes
        const Patch m=patch(x,z);c=mix(c,mix(dye(m.tone>.1?Wool:m.tone>-.2?Olive:Clay,id),c,.45),.85*m.in);
        const bool top=side>0;const double cloud=noise(x/.9,z/1.2,id%97+76)*keep(1.8,px)+.5*(1-keep(1.8,px)),out=h.hung?1:.35+.65*soft((z+h.Z)/(1.1*h.Z)),covered=(1-soft((e-.002)/hem))*.5;                     // less sun close to the wall
        const double bleach=std::clamp((top?.08+.42*age:.02+.12*age)*out*(.55+.9*cloud)*(1-covered),0.,.8);const double grey=.30*c.x+.55*c.y+.15*c.z;c=mix(c,mix(c*1.5+P{grey,grey,grey}*.35,{.52,.47,.385},.42),bleach);
        P t{std::pow(c.x,1.28)*.47,std::pow(c.y,1.28)*.47,std::pow(c.z,1.28)*.47};
        const double thick=slub(x,z),fine=grain(x,z*.4,.05,4,px,id%83+77);c=c*(1+.17*thick+.24*fine);t=t*(1-.55*thick+.30*fine);
        // twice the cloth in hems, seams and patches: dark lines against the light
        const double whole=keep(std::min(h.X,h.Z),px),hems=whole*std::clamp((hem-e)/px+.5,0.,1.)+(1-whole)*(1-std::max(0.,1-hem/h.X)*std::max(0.,1-hem/h.Z)),seams=band(sx,panel,0,lap,px),two=std::min(1.,std::max(hems,seams)+m.in);t=t*(1-.60*two);c=c*(1-.05*two-.22*std::min(1.,m.rim));
        const int fold_=int(std::floor((z-.13)/.23+.5));const double kf=keep(.23,px),roll=(kf*(rnd(fold_,int(id),82)<.5?1:0)*cover(z-.13-(fold_+.5*(rnd(fold_,int(id),83)-.5))*.23,.010,px)+(1-kf)*.5*.010/.23)*(.4+1.2*noise(x/.5,z/.46,id%79+78)*keep(1,px)+.6*(1-keep(1,px)));c=c*(1-.10*roll);                                                         // creases of being folded away
        // dust lies in the sag, water wicks up from the lower edge and leaves a rim
        if(top&&!h.hung){const double q=(z/(2*h.Z)+.5)*h.spans,s=q-std::floor(q),low=4*s*(1-s);c=mix(c,stone*.95,.42*dust*low*(.4+1.2*cloud));}
        const double from=h.Z-z,small=std::min(1.,h.Z/.5),line=small*(.05+.15*noise(x/.42,3.5,id%71+79)*keep(.8,px)+.075*(1-keep(.8,px))),wick=whole*std::clamp((line-from)/std::max(px,.012)+.5,0.,1.)+(1-whole)*small*.125/(2*h.Z),rim=whole*cover(from-line,.007,px)+(1-whole)*.007/(2*h.Z),low_=whole*std::exp(-from/.025)+(1-whole)*.025/(2*h.Z)*(1-std::exp(-80*h.Z));
        const P dirt=mix(stone*.45,{.16,.13,.09},.5);c=mix(c,dirt,age*(.30*wick+.42*rim+.35*low_));t=t*(1-age*(.25*wick+.35*rim));
        const Mark old=mark(x,z,1.1,.9,.35*age,.04,.17,.8,px,id%67+80);const double ring=old.in*(1-soft(old.dish*5))*keep(.1,px);c=mix(c,dirt*1.4,age*(.16*old.in+.35*ring));
        if(top&&!h.hung){const Mark bird=mark(x,z,.7,.6,.16,.006,.017,.7,px,id%61+81);c=mix(c,{.62,.61,.56},.85*bird.in);t=t*(1-.8*bird.in);}
        if(water>0){const double k=std::min(1.,water*1.4);c=P{std::pow(std::max(1e-6,c.x),1+.40*k),std::pow(std::max(1e-6,c.y),1+.40*k),std::pow(std::max(1e-6,c.z),1+.40*k)};t=t*(1+.30*k);}
        Result o;o.s.colour={std::clamp(c.x,.004,.85),std::clamp(c.y,.004,.85),std::clamp(c.z,.004,.85)};o.through={std::max(0.,t.x),std::max(0.,t.y),std::max(0.,t.z)};o.s.rough=.94-.25*std::min(1.,water*1.4);o.s.through=(o.through.x+o.through.y+o.through.z)/3;return o;
    }
};
// h: from sag::hang; x, z, side: from sag::meet; px: pixel on the cloth in metres; id: one number per cloth; water: rain now, 0..1.
inline Result surface(const sag::Hang& h,int mat,double x,double z,int side,double px,unsigned id,const Weather& w,double water=0){
    px=std::max(px,1e-5);const Sheet q{h,mat,id,px,std::clamp(w.age+.35*(rnd(int(id),60,5)-.5),0.,1.),w.dust,w.stone};Result r=q.look(x,z,side,water);
    const P n=h.normal(x,z,px);const double e=std::max(.0004,.5*px),a=(q.relief(x+e,z)-q.relief(x-e,z))/(2*e),b=(q.relief(x,z+e)-q.relief(x,z-e))/(2*e);
    r.s.flat=h.normal(x,z,0)*double(side);r.s.normal=P{n.x/n.y-a,1,n.z/n.y-b}.unit()*double(side);
    const double l=h.hung?.135:.52,lost=.5*sq_(h.folds*(h.hung?.021:.015)*6.2832/l*.8)*(1-keep(l,px))+.14*(1-keep(.0019,3*px));r.s.rough=std::pow(std::clamp(sq_(sq_(r.s.rough))+lost,1e-5,1.),.25);return r;
}
}
