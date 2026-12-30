#pragma once
#include <cstdlib>
// Metal: ribbed roof sheets that overlap, painted pieces with chipped edges, bare steel, copper and bronze.
// Rust always starts somewhere: at screws, cut edges, chips in the paint. From there it runs down. Every part of it has its exact mean for far away.
#include "wall.hpp"
namespace civ::metal {
using namespace wall::part;using wall::sq_;
enum Kind {Auto,Ribbed,Painted,Bare,Bronze_};                    // Ribbed: a plain flat box becomes a roof of sheets, u across, w along the fall (downwards)
struct Use {
    Kind as=Auto;P paint{-1,0,0};                                // paint.x<0: by material and id
    double hand=0,open=.7,water=0;                               // touched; 0 under a roof .. 1 in the rain; rain now
    const struct Means* far=nullptr;                             // stored means for wide pixels, see wall::Means
    unsigned house=0;                                            // one number for the whole house: its hull plate pieces share the two paints of its walls
    bool even=false;                                             // only for making the means: all sheets of a roof in the same paint
};
// Share of a surface that something has eaten: crisp near by, exactly `a` on average, and `a` itself once the spots are finer than a pixel.
inline double eat(double a,double n,double k){a=std::clamp(a,0.,1.);if(a<=0)return 0;const double t=soft((n-.18)/.64),w=.10*std::min(1.,8*a*(1-a)+.05);return k*std::clamp((a-t)/(2*w)+.5,0.,1.)+(1-k)*a;}
struct Skin_ {
    unsigned id;int mat;Kind k;double px,age;Use use;P stone;
    double A=1,B=1;bool falls=true,ends=false;                   // half sizes of the face; falls: water runs towards -b; ends: only the ends are edges (round pieces)
    static constexpr double pitch=.19,deep=.026,sheetW=.95,sheetL=1.72,rows=.86;
    // ---- roof sheets: b runs up the roof
    struct Sheet_ {int i=0,j=0;double u=0,v=0,lap=0,side=0;};
    Sheet_ sheet(double a,double b)const{Sheet_ s;s.i=int(std::floor(a/sheetW));const double shift=.04*(rnd(s.i,int(id),1)-.5);s.j=int(std::floor((b+shift)/sheetL));s.u=a-s.i*sheetW;s.v=b+shift-s.j*sheetL;return s;}      // v: height above the lower edge of this sheet
    static double rib(double a){const double x=std::abs(a-std::floor(a/pitch+.5)*pitch)/pitch;return x<.14?1:x<.27?1-(x-.14)/.13:0;}                                                             // flat crown, steep flanks, flat pan
    double screw(double a,double b,double* x=nullptr,double* y=nullptr)const{const double X=a-(std::floor(a/(2*pitch)+.5))*2*pitch,q=(b-.10)/rows,Y=(q-std::floor(q+.5))*rows;if(x)*x=X;if(y)*y=Y;return std::hypot(X,Y);}
    double roof(double a,double b)const{
        const Sheet_ s=sheet(a,b);const double kr=keep(pitch,px),r=screw(a,b);double h=deep*rib(a)*kr+.0016*std::exp(-s.v/.35)*keep(.2,px)+(s.u<.05?.0012:0)*keep(.03,px);                       // the lower end of each sheet lies on the next one
        const double bent=rnd(s.i,s.j,id%997+2);if(bent<.18+.25*age){const double x=s.u/sheetW-(bent*40-std::floor(bent*40));h+=.012*std::exp(-s.v/.16)*std::exp(-sq_(x/.22))*keep(.2,px);}                 // wind has lifted a corner
        h+=.0030*(noise(a/.31,b/.55,id%991+3)-.5)*keep(.6,px);const Mark dent=mark(a,b,.8,.95,.25+.4*age,.04,.15,.25,px,id%983+4);h-=.013*dent.dish;
        return h+.0040*(1-soft((r-.0060)/.0015))*keep(.012,px)+.0013*(1-soft((r-.0110)/.001))*keep(.022,px);
    }
    // Colour of one sheet before age and dirt; about one in eight came from elsewhere. sheets(): their average over a pixel.
    P sheetPaint(int i,int j)const{const double one=rnd(i,j,id%977+5),two=rnd(j,i,id%977+6);return one<.13?two<.5?P{.40,.40,.385}:P{.26,.29,.30}:paint()*(1+.22*(two-.5));}
    P meanPaint()const{return paint()*.87+P{.33,.345,.3425}*.13;}
    P sheets(double a,double b,double wide)const{
        const double k=fade(3,6,wide);P c=meanPaint()*(1-k);if(k<=0)return c;double all=0;P s{0,0,0};const int i0=int(std::floor((a-wide/2)/sheetW)),i1=int(std::floor((a+wide/2)/sheetW));
        for(int i=i0;i<=i1;++i){const double x=std::min(a+wide/2,(i+1)*sheetW)-std::max(a-wide/2,i*sheetW),y=b+.04*(rnd(i,int(id),1)-.5);const int j0=int(std::floor((y-wide/2)/sheetL)),j1=int(std::floor((y+wide/2)/sheetL));
            for(int j=j0;j<=j1;++j){const double f=std::max(0.,x)*std::max(0.,std::min(y+wide/2,(j+1)*sheetL)-std::max(y-wide/2,j*sheetL));s=s+sheetPaint(i,j)*f;all+=f;}}
        return all>0?c+s*(k/all):c+sheetPaint(i0,int(std::floor(b/sheetL)))*k;}
    wall::Look roofLook(double a,double b)const{
        const Sheet_ s=sheet(a,b);const double two=rnd(s.j,s.i,id%977+6);
        P c=use.even?paint():sheets(a,b,px);                                       // some sheets came from elsewhere
        const double chalk=std::clamp((.10+.50*age)*use.open*(1+.8*grain(a,b*.4,.7,4,px,id%971+7)),0.,.8);c=mix(c,mix(P{1,1,1}*(.35*c.x+.5*c.y+.15*c.z),{.50,.47,.42},.5)*1.15,chalk);
        c=c*(1-.13*(keep(pitch,px)*(rib(a)<.02?1:0)+(1-keep(pitch,px))*.46)*(.5+noise(a/.3,b/1.4,id%967+8)*keep(.6,px)+.5*(1-keep(.6,px))));                                                                    // dirt lies in the pans
        double x,y;const double r=screw(a,b,&x,&y),ka=fade(.012,.25,px),old=(.25+.75*age)*use.open,which=rnd(int(std::floor(a/(2*pitch)+.5)),int(std::floor((b-.10)/rows+.5)),id%953+9),L=.10+.5*which*which;
        const double cell=2*pitch*rows,bad=soft((which-.35)*2.2),spot=ka*bad*(1.5*std::exp(-std::max(0.,r-.010)/.016)+(y<0?1.25*std::exp(-sq_(x/(.010+.014*std::min(1.,-y/.2))))*std::exp(y/L):0))+(1-ka)*.0173/cell;
        const double kc=fade(.02,.4,px),ks=fade(.008,.16,px),kw=fade(.12,2.5,px),cut=kc*(.95*std::exp(-s.v/(.02+.07*two)))+(1-kc)*.95*.055/sheetL,seam_=ks*.45*std::exp(-s.u/.018)+(1-ks)*.45*.018/sheetW,where=soft((.7*noise(a/.75,b/1.6,id%947+10)+.3*noise(a/.2,b/.4,id%947+110)-.50)*3.2),broad=.62*old*(where*kw+.150*(1-kw));
        const double n=.46*noise(a/.055,b/.11,id%941+11)+.34*noise(a/.016,b/.026,id%941+111)+.20*noise(a/.005,b/.007,id%937+12),amount=std::min(.97,old*(1.1*spot+cut+seam_)+broad),rust=eat(amount,n,fade(.006,.16,px));
        const P red=mix({.27,.115,.045},{.105,.050,.033},fade(.012,.25,px)*noise(a/.05,b/.07,id%929+13)+.5*(1-fade(.012,.25,px)))*(1+.4*grain(a,b,.02,3,px,id%919+14));c=mix(c,red,rust);
        const double head=fade(.004,.06,px)*(1-soft((r-.0062)/.0014));c=mix(c,mix(P{.42,.42,.41},red,bad*old),head);const double kl=fade(.003,.12,px),lap=kl*std::exp(-s.v/.0035)+(1-kl)*.0035/sheetL;c=c*(1-.6*lap);
        wall::Look l;l.c=c;l.rough=.50+.30*std::max(rust,chalk);l.metal=0;l.soak=.35+.5*rust;l.lost=.040*(1-keep(pitch,px));return l;
    }
    static P tone(int id){static const P c[6]={{.33,.105,.055},{.26,.30,.29},{.44,.40,.33},{.17,.215,.235},{.42,.25,.10},{.24,.27,.17}};return c[int(rnd(id,15,3)*5.999)];}
    P paint()const{if(use.paint.x>=0)return use.paint;if(k==Ribbed)return tone(int(id));const double r=rnd(int(id),34,3);
        return mat==Coat?mix({.60,.165,.035},{.55,.27,.045},r):mat==Hull?mix({.56,.56,.52},{.47,.50,.49},r):mat==Dark?P{.070,.078,.082}:wall::Wall::paintOf(use.house?use.house:1,r<.55?0:r<.93?1:2);}
    bool redPrimer()const{return rnd(int(id),37,3)<.6;}
    // ---- painted and bare pieces
    double edge(double a,double b)const{return ends?B-std::abs(b):std::min(A-std::abs(a),B-std::abs(b));}
    double alongEdge(double a,double b)const{return ends||B-std::abs(b)<A-std::abs(a)?a+(b>0?5.3:0):b+(a>0?2.7:9.1);}
    struct Chip {double gone=0,rust=0,run=0,dish=0;};            // paint gone (primer or steel shows); rusted share; rust water below
    Chip chip(double a,double b)const{
        Chip c;const double odds=std::min(.9,.15+.62*age+.25*use.hand),small=std::max(.004,std::min(A,B)),room=std::min(1.,small/.03);constexpr double W=.019;
        const double wide=std::max(px,.0008),kc=fade(.003*room,.10*room,px),r0=.0011*room,r1=.0135*room,mean=odds*1.5708*(r0*r0+r0*r1/2+r1*r1/7)*.86/1.2/W*(ends?1/B:1/A+1/B);double in=0,deep_=0;
        if(kc>0){const double s=alongEdge(a,b),e=edge(a,b);const int i0=int(std::floor(s/W));for(int i=i0-1;i<=i0+1;++i){if(rnd(i,int(id),16)>=odds)continue;const double u=rnd(i,int(id),17),r=r0+r1*u*u*u,d=std::hypot(s-(i+.2+.6*rnd(i,int(id),18))*W,e*1.2)+.95*r*(noise(a/(.45*r),b/(.45*r),19)-.5);in=std::max(in,wall::part::dot_(r,d,wide));deep_=std::max(deep_,std::clamp(1-d/r,0.,1.));}}
        const double kr=1;(void)kr;constexpr double CW=.13,CH=.27;const double oddsF=.05+.40*age,kf=fade(.003,.15,px);const int i=int(std::floor(a/CW)),j=int(std::floor(b/CH));double inF=0,run=0;
        const double r2=.0010*.0010+.0010*.0125/2+.0125*.0125/7;if(kf>0&&rnd(i,j,id%911+20)<oddsF){const double u=rnd(i,j,21),r=.0010+.0125*u*u*u,cx=(i+.12+.76*rnd(i,j,22))*CW,cy=(j+.62+.25*rnd(i,j,23))*CH,d=std::hypot(a-cx,b-cy)+1.1*r*(noise(a/(.5*r),b/(.5*r),24)-.5),L=.03+.14*rnd(i,j,25),t=(cy-b)/L;
            inF=wall::part::dot_(r,d,wide);deep_=std::max(deep_,std::clamp(1-d/r,0.,1.));if(falls&&t>0&&t<1){const double w=r*.55*(1-.6*t);run=(1-t)*std::clamp((w-std::abs(a-cx-.006*(noise(b/.05,i,26)-.5)))/std::max(px,.0025)+.5,0.,1.);}}
        const double meanF=oddsF*3.1416*r2*.95/(CW*CH),meanR=falls?oddsF*.0041*1.1*.40*.10/(CW*CH):0;c.gone=std::min(1.,std::max(kc*in,kf*inF)+(1-kc)*std::min(.8,mean)+(1-kf)*meanF);c.run=kf*run+(1-kf)*meanR;c.dish=deep_;
        const double inner=soft((deep_-.12)/.35);c.rust=std::max(kc*in,kf*inF)*inner+((1-kc)*std::min(.8,mean)+(1-kf)*meanF)*.52;return c;
    }
    double piece(double a,double b)const{
        double h=.0010*(noise(a/.28,b/.24,id%907+27)-.5)*keep(.5,px);const Mark dent=mark(a,b,.42,.38,.15+.35*age+.2*use.hand,.008,.045,.2,px,id%887+28);h-=.0034*dent.dish*std::min(1.,std::min(A,B)/.06);
        if(k==Painted){const Chip c=chip(a,b);h-=.00045*c.gone;h+=.00018*(noise(a/.0021,b/.0021,29)-.5)*keep(.004,px);if(c.rust>0)h+=.0009*c.rust*(noise(a/.004,b/.004,30)-.3)*keep(.008,px);}
        else if(k==Bare)h+=.0016*grain(a,b,.02,4,px,31);return h;
    }
    static bool patina(){static const bool v=[]{const char* e=std::getenv("PERI_CIV_PATINA");return e&&*e=='1';}();return v;}
    wall::Look pieceLook(double a,double b)const{
        wall::Look l;const double e=edge(a,b),m=std::max(.004,ends?B:std::min(A,B)),kw=keep(2*m,px),w=.0030+.004*rnd(int(id),32,3),rag=e+.004*(noise(a/.02,b/.02,id%883+33)-.5)*keep(.04,px),pw=std::max(px,.0015),rub=(kw*std::max(0.,std::min(rag+pw/2,w)-std::max(rag-pw/2,-w))/pw+(1-kw)*std::min(1.,w/m))*(.3+.6*use.hand);
        if(k==Painted){
            P p=paint();
            const double chalk=std::clamp((.06+.40*age)*use.open*(1+1.1*grain(a,b*.5,.5,5,px,id%881+35)),0.,.7);p=mix(p,P{1,1,1}*(.35*p.x+.5*p.y+.15*p.z)*1.2+P{.05,.05,.045},chalk)*(1+.12*grain(a,b,1.2,4,px,id%877+36));
            const Chip c=chip(a,b);const P prime=rnd(int(id),37,3)<.6?P{.235,.075,.045}:P{.34,.335,.29},red=P{.17,.072,.036}*(1+.7*grain(a,b,.012,3,px,38));p=mix(p,p*.55,.35*rub);p=mix(p,{.21,.095,.042},.62*c.run*use.open);p=mix(p,prime,c.gone);p=mix(p,red,c.rust*(.35+.65*use.open));
            const double grime=.30*age*(kw*std::exp(-std::max(0.,e-.002)/.018)+(1-kw)*std::min(1.,.018/m))*(1-c.gone);p=mix(p,stone*.35,grime);l.c=p;l.rough=.34+.30*chalk+.35*std::max(c.gone,c.run*.5)-.05*use.hand;l.soak=.2+.6*c.rust;return l;
        }
        if(k==Bare){const double n=.4*noise(a/.16,b/.12,id%863+39)+.3*noise(a/.035,b/.04,id%863+139)+.3*noise(a/.008,b/.009,id%859+40),a_=std::clamp(.42+.50*age*use.open-.35*use.hand,0.,.97),rust=eat(a_,n,keep(.1,px));P red=mix({.225,.095,.043},{.095,.050,.036},.5+1.1*grain(a,b,.12,5,px,41));
            const double bright=rub*(1-.5*rust);l.c=mix(mix(P{.115,.095,.082}*(1+.5*grain(a,b,.2,5,px,47)),red,rust*.85),{.42,.41,.40},bright);l.metal=.45*(1-rust)+.4*bright;l.rough=.42+.42*rust-.12*bright;l.soak=.2+.6*rust;return l;}
        const P bright_=mat==Copper?P{.72,.36,.21}:P{.62,.41,.19},brown=mat==Copper?P{.25,.125,.072}:P{.185,.125,.065};const bool own=patina()&&use.house;const int hs=int(use.house%1000003u);const double z=own?std::exp(-1.1+2.*rnd(hs,51,3)+.3*(rnd(int(id),52,3)-.5)):1,most=own?.12+1.4*std::pow(rnd(hs,53,3),1.3)+.25*(rnd(int(id),54,3)-.5):1,down=own?1+2.2*rnd(hs,55,3):1;      // size, amount and run of the green: the house decides
        const double n=.6*noise(a/(.10*z),b/(.22*z*down),id%857+42)+.4*noise(a/(.02*std::sqrt(z)),b/(.03*std::sqrt(z)*down),id%853+43),hollow=kw*std::exp(-std::max(0.,e)/.02)+(1-kw)*std::min(1.,.02/m),wet=!own?1.:falls?.30+1.05*std::exp(-std::max(0.,B-b)/(.035*down+.02)):1.15,many=(own?std::max(0.,most)*wet:1.)*use.open*(.04+.42*age)*(.7+.5*std::min(1.,hollow))*(1-.8*use.hand),kn=keep(.2*z,px),green=own?(many<=0?0.:std::clamp(many*(1-kn)+kn*soft((many*1.35-.17-soft((n-.18)/.64))/.34+.5),0.,.92)):eat(many,n,keep(.2,px)),dull=std::clamp(.55+.6*age-.5*use.hand+.5*grain(a,b,.2,5,px,44),0.,1.);
        const double shine=rub*(1-green);l.c=mix(mix(mix(bright_,brown,dull),P{.165,.29,.235}*(1+.4*grain(a,b,.05,4,px,45)),green),bright_,shine);l.metal=(.95-.25*dull)*(1-green);l.rough=.24+.22*dull*(1-shine)+.45*green;l.soak=.15+.6*green;return l;
    }
    double height(double a,double b)const{return k==Ribbed?roof(a,b):piece(a,b);}
    wall::Look look(double a,double b)const{return k==Ribbed?roofLook(a,b):pieceLook(a,b);}
};
struct Face {Skin_ m;P ex,ey;double a=0,b=0;};
inline Face face(const Solid& q,P local,P ln,double px,unsigned id,const Weather& w,const Use& use){
    Face f;Skin_& m=f.m;const P p0=local-q.c,ax[3]={q.u,q.v,q.w};const double p[3]={p0.dot(q.u),p0.dot(q.v),p0.dot(q.w)},n[3]={ln.dot(q.u),ln.dot(q.v),ln.dot(q.w)},H[3]={q.h.x,q.h.y,q.h.z};m.id=id;m.mat=q.mat;m.px=std::max(px,1e-5);m.age=std::clamp(w.age+.4*(rnd(int(id),46,3)-.5),0.,1.);m.use=use;m.stone=w.stone;
    m.k=use.as!=Auto?use.as:q.mat==Copper||q.mat==civ::Bronze?Bronze_:q.mat==Rust?Bare:Painted;int N=std::abs(n[0])>std::abs(n[1])?0:1;if(std::abs(n[2])>std::abs(n[N]))N=2;
    if(m.k==Ribbed&&N!=1)m.k=Painted;if(m.k==Ribbed){f.ex=q.u;f.ey=q.w*-1.;f.a=p[0];f.b=-p[2];m.A=H[0];m.B=H[2];return f;}
    if(q.kind==Cylinder&&N!=1){const double t=std::atan2(p[2],p[0]);f.ex=q.w*std::cos(t)-q.u*std::sin(t);f.ey=q.v;f.a=t*H[0];f.b=p[1];m.A=3.14159265*H[0];m.B=H[1];m.ends=true;}
    else{int s=(N+1)%3,t=(N+2)%3;if(std::abs(ax[s].y)>std::abs(ax[t].y))std::swap(s,t);f.ex=ax[s];f.ey=ax[t];f.a=p[s];f.b=p[t];m.A=H[s];m.B=H[t];}
    if(f.ey.y<0){f.ey=f.ey*-1.;f.b=-f.b;}m.falls=f.ey.y>.3;return f;
}
// Stored means: roof sheets; painted pieces with red and with grey primer; bare steel; copper; bronze. Three sizes, because chips and grime sit at edges.
// Paint enters every colour linearly, so a cell holds what the paint is multiplied with, not a colour: any paint works, also Use::paint.
struct Means {
    static constexpr int rows=6,sizes=3,ages=9;struct Cell{float own[3]={},grey=0,plus[3]={},rough=.5f,metal=0;};static constexpr int wets=wall::Means::wets;Cell at[rows][sizes][wets][ages];bool on[rows]={};
    static constexpr double edges[sizes]={1.5,6,25};                                                                 // metres of edge per half square metre, as size() gives it
    static double size(const Skin_& m){return m.ends?.5/m.B:.5*(1/m.A+1/m.B);}
    static int rowOf(const Skin_& m){return m.k==Ribbed?0:m.k==Painted?(m.redPrimer()?1:2):m.k==Bare?3:m.mat==Copper?4:5;}
    void make(int i,const Weather& w);
    void make(const Weather& w){for(int i=0;i<rows;++i)make(i,w);}
    bool read(const Solid& q,P local,P ln,double px,unsigned id,const Weather& w,const Use& use,Surface& s)const{
        const Face f=face(q,local,ln,px,id,w,use);const Skin_& m=f.m;const int r=rowOf(m);if(!on[r])return false;
        const double age=m.age*(ages-1),wet=wall::Means::soaked(use.water),e=std::clamp(size(m),edges[0],edges[sizes-1]);const int i=std::min(ages-2,int(age)),z=r==0||e<edges[1]?0:1,u=std::min(wets-2,int(wet));const double t=age-i,y=r==0?0:(e-edges[z])/(edges[z+1]-edges[z]);
        const P p=r==0?m.sheets(f.a,f.b,px):r<3?m.paint():P{0,0,0};const double in[3]={p.x,p.y,p.z},g=.35*p.x+.5*p.y+.15*p.z;double v[5]={0,0,0,0,0};
        for(int a=0;a<2;++a)for(int b=0;b<2;++b)for(int d=0;d<2;++d){const double k_=(a?wet-u:1-wet+u)*(b?t:1-t)*(d?y:1-y);if(k_<=0)continue;const Cell& c=at[r][z+d][u+a][i+b];for(int n=0;n<3;++n)v[n]+=k_*(c.own[n]*in[n]+c.grey*g+c.plus[n]);v[3]+=k_*c.rough;v[4]+=k_*c.metal;}
        const double k=r==0?keep(5.2,px):0,big=k>0?1+.12*k*(noise(f.a/2.6,f.b/2.6,id%97+232)-.5):1;
        s.flat=s.normal=ln;s.colour={std::clamp(v[0]*big,.004,.9),std::clamp(v[1]*big,.004,.9),std::clamp(v[2]*big,.004,.9)};s.rough=v[3];s.metal=v[4];return true;}
};
// local, ln: as Found gives them. id: one number per piece; for a roof one per roof.
inline Surface surface(const Solid& q,P local,P ln,double px,unsigned id,const Weather& w,const Use& use={}){
    if(use.far&&px>wall::Means::from){Surface s;if(use.far->read(q,local,ln,px,id,w,use,s)){const double t=wall::Means::toward(px);if(t>=1)return s;
        Use near_=use;near_.far=nullptr;Surface d=surface(q,local,ln,px,id,w,near_);d.colour={d.colour.x*std::pow(s.colour.x/d.colour.x,t),d.colour.y*std::pow(s.colour.y/d.colour.y,t),d.colour.z*std::pow(s.colour.z/d.colour.z,t)};d.rough+=(s.rough-d.rough)*t;d.metal+=(s.metal-d.metal)*t;d.normal=mix(d.normal,s.normal,t).unit();return d;}}
    const Face f=face(q,local,ln,px,id,w,use);px=f.m.px;wall::Look l=f.m.look(f.a,f.b);const double e=std::max(.0004,.5*px);double dx=(f.m.height(f.a+e,f.b)-f.m.height(f.a-e,f.b))/(2*e),dy=(f.m.height(f.a,f.b+e)-f.m.height(f.a,f.b-e))/(2*e);
    if(use.water>0){const double s=std::min(1.,use.water*1.3);const P c=l.c;const double k=.45*l.soak*s;l.c={std::pow(std::max(1e-6,c.x),1+k),std::pow(std::max(1e-6,c.y),1+k),std::pow(std::max(1e-6,c.z),1+k)};l.rough=mix({l.rough,0,0},{.10,0,0},soft(s*1.3-.2)*(ln.y>.5?1:.6)).x;}
    const double lean=std::hypot(dx,dy);if(lean>1.7){dx*=1.7/lean;dy*=1.7/lean;}Surface s;s.flat=ln;s.normal=(ln-f.ex*dx-f.ey*dy).unit();s.colour={std::clamp(l.c.x,.004,.9),std::clamp(l.c.y,.004,.9),std::clamp(l.c.z,.004,.9)};s.metal=l.metal;s.rough=std::pow(std::clamp(sq_(sq_(l.rough))+l.lost,1e-5,1.),.25);return s;
}
inline void Means::make(int i,const Weather& w0){
    Solid q;q.c={0,0,0};q.u={1,0,0};q.v={0,1,0};q.w={0,0,1};q.kind=Box;Use u;const bool sheet=i==0,painted=i<3;q.mat=i==4?int(Copper):i==5?int(civ::Bronze):i==1||i==2?int(Coat):int(Rust);if(sheet)u.as=Ribbed,u.even=true;constexpr int N=3072;
    for(int z=0;z<(sheet?1:sizes);++z){const double h=sheet?30:1/edges[z];q.h={h,sheet?.02:h,h};
        for(int wet=0;wet<wets;++wet)for(int g=0;g<ages;++g){double v[3][3]={},rough=0,metal=0;unsigned id=0;
            for(int j=0;j<N;++j){if(j%32==0){Skin_ m;do m.id=++id;while((i==1||i==2)&&m.redPrimer()!=(i==1));}
                Weather w=w0;w.age=g/double(ages-1)-.4*(rnd(int(id),46,3)-.5);u.water=.8*wet/(wets-1);const P n=sheet||j%3==0?P{0,1,0}:P{0,0,1};const double a=2*rnd(j,1,882)-1,b=2*rnd(j,2,882)-1;const P p=n.y>.5?P{a*q.h.x,q.h.y,b*q.h.z}:P{a*q.h.x,b*q.h.y,q.h.z};
                for(int c=0;c<(painted?3:1);++c){if(painted)u.paint=c==0?P{.1,.1,.1}:c==1?P{.5,.5,.5}:P{.5,.1,.1};const Surface s=surface(q,p,n,sheet?.01:.002,id,w,u);v[c][0]+=s.colour.x/N;v[c][1]+=s.colour.y/N;v[c][2]+=s.colour.z/N;if(c==0)metal+=s.metal/N;}
                if(j%4==0)rough+=surface(q,p,n,1.,id,w,u).rough*4/N;}
            Cell& e=at[i][z][wet][g];const double grey=painted?((v[2][1]-v[0][1])+(v[2][2]-v[0][2]))/(2*.4*.35):0;e.grey=float(grey);for(int c=0;c<3;++c){const double all=painted?(v[1][c]-v[0][c])/.4:0;e.own[c]=float(all-grey);e.plus[c]=float(v[0][c]-.1*all);}e.rough=float(rough);e.metal=float(metal);}}
    on[i]=true;}
// Shadow of the ribs and laps on the roof itself; multiply with the sun's disc only. sun: in the frame of local.
inline double lit(const Solid& q,P local,P ln,P sun,double px,unsigned id,const Weather& w,const Use& use={}){
    const double up=sun.dot(ln);if(up<=0)return 1;const Face f=face(q,local,ln,px,id,w,use);if(f.m.k!=Ribbed)return 1;const double x=sun.dot(f.ex),y=sun.dot(f.ey),side=std::hypot(x,y);if(side<1e-6)return 1;static const double mean[5]={0,1.15,12.6,28.5,47.7};const double fade=keep(.060,px),lost=std::min(.95,2*sq_(x/side)*wall::part::faded(mean,side/up));if(fade<=0)return 1-lost;
    const double h0=f.m.height(f.a,f.b),far=std::min(.25,.045*side/up);double free=1;for(int i=0;i<10;++i){const double t=(i+.6)/10,d=far*t*t+std::max(.0008,px*.5),rise=f.m.height(f.a+x/side*d,f.b+y/side*d)-h0-d*up/side;free=std::min(free,std::clamp(1-rise/(.0003+.015*d+.25*px),0.,1.));}
    return 1-fade*(1-free)-(1-fade)*lost;
}
}
