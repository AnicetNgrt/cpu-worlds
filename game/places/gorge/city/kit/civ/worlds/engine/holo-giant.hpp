#pragma once
// The festival giant, 200 m: the thing the small tide fish are the young of. Long as an eel, heavy in front as a whale; four pairs of fins that beat one after the other, a low fin
// along the whole back, a tail of light threads, and small ones that swim with it. Rich at every size: seen from a bridge only a part of it fits into the view.
#include "gorge_route.hpp"
#include "festival.hpp"
#include "giant-far.hpp"
namespace civ::glow {
struct Leviathan {
    static constexpr int sheets=5,young=7;static constexpr double up=.62,flux=.55,rim=2.4;P lo{-1.34,-.32,-.70},hi{1.03,.36,.70};Tone tone;unsigned id;double w,beat,ry_[65],rz_[65];struct Young {P c;double l,turn;};Young small[young];
    struct Blob {P c;double s2,share;int part;};static constexpr int blobs=60,parts=19;Blob blob[blobs];      // far form: soft spots that move with the body
    Leviathan(unsigned id_,double now,double,Tone t_):tone(t_),id(id_),w(now*.42){
        for(int i=0;i<65;++i){const double s=sq_(i/64.),b=std::pow(s,.50)*std::pow(1-s,.95)/.394;ry_[i]=.108*b*(1-.10*std::sin(s*9))+.004;rz_[i]=.098*b*(1-.25*s)+.0035;}
        beat=.75+.45*std::sin(w*1.9);      // one slow swell: two beats would look like the signal for "closing soon"
        for(int i=0;i<young;++i){const double r1=rnd(i,int(id),1101),r2=rnd(i,int(id),1102),a=2.4*i+.10*w,R=.20+.15*r1,x=.80-1.55*(i+.6*r2)/young+.05*std::sin(w*.35+2*i);small[i]={{x,.75*R*std::cos(a),R*std::sin(a)+.7*sway((1-x)/1.8)},.026+.024*rnd(i,int(id),1103),.22*std::cos(w*.35+2*i)};}
        int n=0;for(int i=0;i<26;++i){const double s=(i+.5)/26,r=.55*.5*(at_(ry_,s)+at_(rz_,s));blob[n++]={{1-1.8*s,lift(s),sway(s)},r*r+.0009,.5,i/2};}
        for(int i=0;i<3;++i){const double s=1.02+.08*i;blob[n++]={{1-1.8*s,lift(s),sway(s)},.0010+.0010*i,(3-i)/6.,13};}
        static const double from[4]={.17,.36,.53,.68},length[4]={.60,.42,.32,.23},chord[4]={.135,.10,.075,.055};for(int k=0;k<4;++k)for(int i=0;i<6;++i){const double e=.22+.27*(i/2),z=(i&1?-1:1)*e*length[k],a=std::abs(z),wide=chord[k]*std::pow(1.06-e,.55),s=from[k]+(.26*std::pow(e,1.35)+.05*std::sin(w*.9-2-e*2)*e)*length[k]+.42*wide;blob[n++]={{1-1.8*s,lift(s)-.025+a*raise(s)*(1+.7*a)-.35*a*a,sway(s)+z},sq_(.30*wide*1.8)+sq_(.11*length[k]),(.25-.06*(i/2-1))/1.5,14+k};}
        double all=0;for(const Young& y:small)all+=y.l*y.l;for(const Young& y:small)blob[n++]={y.c,sq_(.42*y.l),y.l*y.l/all,18};}
    // Sum of what each spot sends along the ray; row: one number for each part, for the fit.
    template<class F> void sum(P e,P d,double px,F add)const{for(const Blob& q:blob){const P m=q.c-e;const double dd=d.dot(d),t=m.dot(d)/dd,v=q.s2+px*px/12;const P w=m-d*t;const double x=w.dot(w)/(2*v);if(x<9)add(q.part,q.share*std::exp(-x)/(tau_*v));}}
    P coarse(P e,P d,double px)const{P o{0,0,0};sum(e,d,px,[&](int k,double v){v*=.91;      // .91: the fit came out brighter than the near form at the distance where one takes over from the other (giant-check)
o=o+P{giantFar[k][0],giantFar[k][1],giantFar[k][2]}*v;});return {o.x*tone.main.x/giantTone[0],o.y*tone.main.y/giantTone[1],o.z*tone.main.z/giantTone[2]};}
    static double at_(const double* a,double s){const double u=std::sqrt(std::clamp(s,0.,1.))*64;const int i=std::min(63,int(u));return a[i]+(a[i+1]-a[i])*(u-i);}
    double sway(double s)const{s=std::clamp(s,0.,1.3);return .105*(.07+.93*s*s)*std::sin(5.4*s-w);}
    double lift(double s)const{return .030*std::sin(3.2*std::clamp(s,0.,1.3)-.6*w+1);}
    double raise(double s)const{return .36*std::sin(w*.9-4.6*s);}                // the beat runs from the first pair of fins to the last
    unsigned meets(P e,P d,double px)const{unsigned m=0;for(int i=0;i<young;++i){const P q=small[i].c-e;const double t=q.dot(d)/d.dot(d),R=small[i].l*1.25+.01+px;const P off=q-d*t;if(off.dot(off)<R*R)m|=1u<<i;}return m;}
    P own(int i,P q)const{const Young& y=small[i];const P p=(q-y.c)*(1/y.l);const double c=std::cos(y.turn),s=std::sin(y.turn);P r{p.x*c+p.z*s,p.y,p.z*c-p.x*s};r.z-=.20*sq_(std::clamp((1-r.x)/2,0.,1.))*std::sin(3.5*(1-r.x)/2-w*5-i);return r;}
    static double fish(P p){const double s=std::clamp((1-p.x)/2,1e-4,1.),tail=soft((s-.80)/.18),ry=.62*std::pow(s,.55)*std::pow(std::max(0.,.93-s),.8)+.03+.24*tail,rz=.30*std::pow(s,.5)*std::pow(std::max(0.,.93-s),.9)+.025,k=std::hypot(p.y/ry,p.z/rz);return (k-1)*rz*.8+std::max(0.,std::abs(p.x)-1);}
    void field(P q,double* f,unsigned mask)const{
        const double s=(1-q.x)/1.8,y=q.y-lift(s),z=q.z-sway(s),ry=at_(ry_,s),rz=at_(rz_,s),a=y/ry,b=z/rz,k=std::sqrt(a*a+b*b)+1e-9,g=std::sqrt(a*a/(ry*ry)+b*b/(rz*rz))/k+1e-9,over=std::max({0.,-1.8*s,1.8*(s-1)});
        f[0]=(k-1)/g+over;f[1]=f[0]+.32*std::min(ry,rz)+(s<.10||s>.84?1:0);f[2]=z;const double e=std::abs(z),fl=raise(s);f[3]=(y+.025-e*fl*(1+.7*e)+.35*e*e)*.9+(s<.06||s>.86?1:0);
        f[4]=1e9;for(int i=0;i<young;++i)if(mask>>i&1)f[4]=std::min(f[4],fish(own(i,q))*small[i].l);
    }
    P paint(int i,P q,double px,double& dense)const{
        const double s=(1-q.x)/1.8,y=q.y-lift(s),z=q.z-sway(s),ry=at_(ry_,s),rz=at_(rz_,s);const P& sea=tone.main,&deep=tone.deep,&bone=tone.pale,&warm=tone.spark;dense=1;
        if(i==4){int n=0;double best=1e9;for(int k=0;k<young;++k){const double d=(q-small[k].c).size()/small[k].l;if(d<best)best=d,n=k;}const P p=own(n,q);const double t=(1-p.x)/2,p_=px/small[n].l,stripe=band(wave_(t*9+.4*std::abs(p.y)),.12,p_*4.5);dense=1-.5*soft((t-.8)/.2);
            return mix(sea,bone,.25)*(.50+keep(.2,p_)*(.9*stripe-.2)+.5*band(p.y,.03,p_))+warm*(3.*hoop(std::hypot(p.x-.68,p.y-.05),.05,.03,p_)+.9*std::exp(-sq_((t-std::fmod(w*.4+n*.3,1.4))/.08)));}
        if(i==0){                                                    // skin, from metres down to hands
            if(s<0||s>1)return {0,0,0};const double a=std::atan2(z/rz,y/ry),aa=std::abs(a),tail=soft((s-.78)/.22);double v=.24+.12*std::exp(-s*7);
            const double size=.052,row=s*1.8/size,n=13,col=a/tau_*n+.5*std::floor(row),u=row-std::floor(row),c=wave_(col),arc=u-.88+1.5*c*c,on=soft((s-.13)/.05)*soft((2.5-aa)/.3);                                        // plates 9 m long
            v+=on*keep(size,px)*(.95*band(arc,.045,px/size)-.09)+on*keep(size*.2,px)*.20*std::cos(tau_*6*arc)*soft((arc+.75)/.2);
            const double tide=noise(s*11,a*1.3,int(id%997)+3)*7+s*16;v+=keep(.05,px)*(.42*band(wave_(tide),.045,px*16)-.04)+keep(.25,px)*.16*(noise(s*8,a*2+7,int(id%997))-.5);          // current lines
            const double fine=noise(s*60,a*7,int(id%997)+5)*4+s*70;v+=keep(.012,px)*(.30*band(wave_(fine),.10,px*70)-.06);
            if(aa>1.95&&s<.50&&s>.03){const double t=(aa-1.95)*10;v+=soft((.50-s)/.12)*keep(.03,px)*(.75*band(wave_(t),.10,px/(.10*ry+.008))-.12);}                                   // long folds of the throat
            P o=mix(sea,deep,.75*soft((aa-1.1)/1.3))*(v*(1-.3*tail));
            const double mark=s*1.8/.011;const int m=int(std::floor(mark));if(s>.16&&s<.86){const double h=(aa-1.52)*ry,len=.010*(.35+.65*rnd(m,int(id),1104)),g=std::max(std::abs(wave_(mark))*.011-.0016,std::abs(h)-len);o=o+bone*(1.1*keep(.012,px)*std::clamp(.5-g/std::max(px,1e-4),0.,1.)*(rnd(m,int(id),1105)<.8));o=o+bone*(.5*(band(h-.013,.0007,px)+band(h+.013,.0007,px)));}      // tally along the side: one mark for every flood that is remembered
            const double os=s*17,oe=wave_(os);if(s>.12&&s<.92){const double e=std::hypot(oe/17*1.8,(aa-1.84)*ry),big=.0075*(1+.45*(int(std::floor(os))%4==0)),rr=std::max(big*big,.3*px*px),pulse=.5+.5*std::sin(w*2.2-s*13);o=o+warm*((4.2*std::exp(-e*e/rr)*big*big/rr)*(.4+.6*pulse)+1.2*hoop(e,big*1.9,.0011,px)+.5*hoop(e,big*2.6,.0007,px));}
            const double ee=std::hypot(1.8*(s-.075),(aa-1.50)*ry);o=o+bone*(2.6*hoop(ee,.0125,.0022,px)+1.2*hoop(ee,.018,.0010,px)+3.4*hoop(ee,.003,.003,px));
            o=o+bone*(1.1*band((aa-1.75-2.2*sq_(s-.03)*10)*ry,.0022,px)*soft((.15-s)/.03));dense=1-.60*tail;return o;}
        if(i==1){const double h=y/ry,u=(s-.10)*44+1.3*h*h-.7*h;const int no=int(std::floor(u+.5));const double open=-.55-.25*rnd(no,int(id),886),t=(1-soft((s-.62)/.20))*soft((h-open)/.15),c=band(wave_(u+.5),.07,px*24),run=wave_(s*1.4-w*.22);return bone*(.62*t*(keep(.03,px)*(c-.14)+.14)*(.6+.8*rnd(no,int(id),887)))+sea*(.85*std::exp(-sq_(run/.055))*(1-s));}      // ribs, and the light that runs back through it with every beat
        if(i==3){                                                    // four pairs of fins
            const double e0=std::abs(z);if(e0<rz*.75)return {0,0,0};static const double from[4]={.17,.36,.53,.68},length[4]={.60,.42,.32,.23},chord[4]={.135,.10,.075,.055};
            for(int k=0;k<4;++k){const double e=e0/length[k];if(e>1.06)continue;const double lead=from[k]+(.26*std::pow(e,1.35)+.05*std::sin(w*.9-2-e*2)*e)*length[k],wide=chord[k]*std::pow(std::max(.02,1.06-e),.55),t=(s-lead)/wide;if(t<-.04||t>1.1)continue;
                const double count=k<2?11:8,ray=t*count*(1+(e>.45)+(e>.78)),near_=wide*1.8/count,line=band(wave_(ray),.09,px/std::max(.002,near_)),seen=keep(near_,px),cross=keep(.012,px)*.20*std::cos(e0*tau_/.011)+keep(.05,px)*.10*std::cos(e0*tau_/.05);dense=std::clamp(1.25-soft((e-.45)/.6)-.8*soft((t-.55)/.5),.04,1.);
                const double bead=std::exp(-sq_(wave_(e*3-w*.35-k*.2)/.10));return mix(sea,deep,.9*e)*((.20+seen*(.85*line-.15)+cross)*soft((1.1-t)/.12)*soft((1.06-e)/.08))+bone*(1.5*band((t-.02)*wide*1.8,.0035,px)*(.7+.9*bead));}
            return {0,0,0};}
        P o{0,0,0};                                                  // middle sheet: spine and heart, the fin on the back, threads behind
        if(s>0&&s<1.0&&std::abs(y)<ry*1.02){const double sp=s*70;o=o+bone*(1.1*band(y,.0035+.0035*std::abs(std::cos(M_PI*sp)),px)*soft((s-.08)/.03));if(s>.10&&s<.9)o=o+bone*(.35*(keep(.02,px)*(band(wave_(sp-std::abs(y)*30),.08,px*39)-.16)+.16)*soft((ry*.65-std::abs(y))/.01));const double h=std::hypot(1.8*(s-.21),(y+.25*ry)*1.2)/.026;if(h<3)o=o+tone.spark*(2.8*beat*std::exp(-h*h));}
        if(s>.12&&s<.97&&y>ry*.98){const double t=(s-.12)/.85,high=(.030+.060*std::pow(std::sin(M_PI*std::pow(t,.6)),.8))*(1+.12*std::sin(s*40-w*2)),out=(y-ry*.98)/high;if(out<1.1){const double u=(s*1.8+.35*(y-ry))/.016,line=band(wave_(u),.09,px/.016),seen=keep(.016,px);dense=std::clamp(1.3-1.1*soft((out-.4)/.7),.05,1.);o=o+mix(sea,deep,.5*out)*(.24+seen*(1.0*line-.18))*soft((1.08-out)/.1)+bone*(.8*band((out-.96)*high,.0025,px));}}
        if(s>.86){const double g=(s-.86)/.44;if(g<1){double v=0;for(int k=0;k<11;++k){const double r1=rnd(k,int(id),1106),end=.45+.55*r1,yk=(k-5)*.0125*(.25+2.6*g)+.030*g*std::sin(7*s-1.5*w+k*1.9);if(g>end)continue;const double d=y-yk,run=wave_(s*3.1-w*.30+r1);v+=(.8+2.4*std::exp(-sq_(run/.05)))*band(d,.0016,px)*soft((end-g)/.12);}dense=std::clamp(1.25-1.1*g,.10,1.);o=o+mix(sea,bone,.35)*(v*soft(g/.10));}}
        return o;
    }
};
// The giant on its way through the gorge. `origin` is the lens ring of its projector on the quay; it swims one way, dissolves, and comes back.
struct Passage {
    static constexpr double S=88,speed=3;P at,X,Y{0,1,0},Z;Hologram<Leviathan> h;P lo,hi;
    static double total(){double l=0;for(int i=1;i<gorge::routes;++i)l+=(gorge::route[i]-gorge::route[i-1]).size();return l;}
    static P along(double u){const int n=gorge::routes;const double v=std::clamp(u,0.,1.)*(n-1);const int i=std::min(n-2,int(v));const double t=v-i;const auto p=[&](int k){return k<0?gorge::route[0]*2-gorge::route[1]:k>=n?gorge::route[n-1]*2-gorge::route[n-2]:gorge::route[k];};const P a=p(i-1),b=p(i),c=p(i+1),d=p(i+2);return (b*2+(c-a)*t+(a*2-b*5+c*4-d)*(t*t)+(b*3-a-c*3+d)*(t*t*t))*.5;}
    // f: from the festival clock (festival-suns.hpp, City::at); clear: 1, goes to 0 in 5 s when a rescue craft has to pass.
    Passage(unsigned id,double now,festival::State f,double wet=0,double clear=1):h(S,id,now,false,Water,wet){
        const double u=f.pass<0?1.:f.along;const bool home=f.back;const double c_=.5+(u-.5)*f.part,v=home?1-c_:c_;at=along(v);P d=along(std::min(1.,v+.01))-along(std::max(0.,v-.01));if(home)d=d*-1.;d.y*=.5;X=d.unit();Z=X.cross({0,1,0}).unit();Y=Z.cross(X);
        h.gather=f.pass<0?0.:soft(u/.10)*soft((1-u)/.10)*std::clamp(clear,0.,1.);const P b=P{0,0,0}-at;h.aim(P{b.dot(X),b.dot(Y),b.dot(Z)}*(1/S));P a{1e9,1e9,1e9},e{-1e9,-1e9,-1e9};for(int k=0;k<8;++k){const P q=out({k&1?h.hi.x:h.lo.x,k&2?h.hi.y:h.lo.y,k&4?h.hi.z:h.lo.z});a={std::min(a.x,q.x),std::min(a.y,q.y),std::min(a.z,q.z)};e={std::max(e.x,q.x),std::max(e.y,q.y),std::max(e.z,q.z)};}lo=a;hi=e;}
    P out(P q)const{q.y-=Leviathan::up*S;return at+X*q.x+Y*q.y+Z*q.z;}
    P into(P q)const{q=q-at;return {q.dot(X),q.dot(Y)+Leviathan::up*S,q.dot(Z)};}
    P light(P o,P d,double from,double far,double pixel)const{if(h.gather<=0)return {0,0,0};return h.light(into(o),{d.dot(X),d.dot(Y),d.dot(Z)},from,far,pixel);}
    std::vector<Spot> spots()const{std::vector<Spot> a=h.spots();for(Spot& q:a)q.at=out(q.at),q.power=q.power*h.gather;return a;}
};
}
