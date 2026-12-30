#pragma once
// Holograms as thin sheets of light that lie inside each other: a skin, ribs, a middle sheet with skeleton and fins, wings. A ray is only worked on where it
// crosses a sheet; what is painted there has parts at every size, down to the points of light it is drawn with. Six beams from a ring of lenses, seen by dust and rain.
// A motif gives: box lo, hi; field(q,f): up to 4 signed distances; paint(i,q,px,&dense): colour of sheet i (1 = `shell` cd/m2 seen square on) and how closely its points stand.
// Units inside: S (half the length of the motif); its own light never blocks, and it is not a surface.
#include "glow.hpp"
namespace civ::glow {
constexpr double tau_=6.283185307179586;
inline double band(double x,double half,double px){const double w=std::max(px,half*.35);return std::clamp((half+w*.5-std::abs(x))/std::min(w,2*half),0.,1.)*std::min(1.,2*half/w);}     // a line of half width `half` seen through a pixel: its area stays 2 half
inline double wave_(double u){return u-std::floor(u)-.5;}
// ---- the tide creature: a long blunt swimmer of the drowned gorge, with a sail, two wings, a forked tail; bones, heart and rows of light organs.
struct Creature {
    static constexpr int sheets=4;static constexpr double up=1.10,flux=.91;P lo{-1.42,-.42,-.72},hi{1.04,.52,.72};double w;unsigned id;double beat,flap,ry_[65],rz_[65];
    Creature(unsigned id_,double now,double S):w(now*1.6/std::sqrt(S/.6)),id(id_){
        for(int i=0;i<65;++i){const double s=sq_(i/64.);ry_[i]=.50*std::pow(s,.46)*std::pow(1-s,1.15)+.012;rz_[i]=(.42-.10*s)*std::pow(s,.44)*std::pow(1-s,1.25)+.009;}
        const double b=std::fmod(w*.35,1.);beat=.45+.9*std::exp(-sq_((b-.15)/.07))+.6*std::exp(-sq_((b-.34)/.09));flap=.30*std::sin(w*.5);}
    static double at_(const double* a,double s){const double u=std::sqrt(std::clamp(s,0.,1.))*64;const int i=std::min(63,int(u));return a[i]+(a[i+1]-a[i])*(u-i);}
    double sway(double s)const{return .15*(.10+.90*s*s)*std::sin(4.6*s-w);}
    double lift(double s)const{return .040*std::sin(3*s-.6*w+1);}
    void field(P q,double* f)const{
        const double s=(1-q.x)/2,y=q.y-lift(s),z=q.z-sway(s),ry=at_(ry_,s),rz=at_(rz_,s),a=y/ry,b=z/rz,k=std::sqrt(a*a+b*b)+1e-9,g=std::sqrt(a*a/(ry*ry)+b*b/(rz*rz))/k+1e-9,over=std::max({0.,-2*s,2*(s-1)});
        f[0]=(k-1)/g+over;f[1]=f[0]+.30*std::min(ry,rz)+(s<.17||s>.80?1:0);f[2]=z;const double e=std::abs(z)/.62;f[3]=(y+.045-.62*(flap*e+.25*flap*e*e)+.10*e*e)*.9+(s<.12||s>.80?1:0);
    }
    P paint(int i,P q,double px,double& dense)const{
        const double s=(1-q.x)/2,y=q.y-lift(s),z=q.z-sway(s),ry=at_(ry_,s),rz=at_(rz_,s);const P sea=even({.10,.80,1.}),deep=even({.06,.42,1.}),bone=even({.62,.95,1.}),warm=even({1.,.55,.12});dense=1;
        if(i==0){                                                    // skin
            if(s<0||s>1)return {0,0,0};const double a=std::atan2(z/rz,y/ry),aa=std::abs(a);double v=.30+.16*std::exp(-s*6);const double tail=soft((s-.80)/.2);
            const double n=22,row=s*30,col=a/tau_*n+.5*std::floor(row),u=row-std::floor(row),c=wave_(col),arc=u-.86+1.4*c*c,size=2./30;        // scales, their edges, growth lines
            const double seen=keep(size,px)*soft((s-.16)/.06);v+=seen*(1.15*band(arc,.07,px/size)-.16)+seen*keep(size*.2,px)*.16*std::cos(tau_*5*(arc))+keep(.3,px)*.18*(noise(s*9,a*2+7,int(id%997))-.5);
            if(aa>2.05&&s<.46&&s>.05){const double t=(aa-2.05)*8.5;v+=keep(.045,px)*(.55*band(wave_(t),.10,px/(.12*ry*3+.01))-.10);}                                                    // folds of the throat
            P r=mix(sea,deep,.7*soft((aa-1.2)/1.2))*(v*(1-.35*tail));
            const double os=s*24,oe=wave_(os);if(s>.14&&s<.93){const double r2=sq_(oe/12.)+sq_((aa-1.86)*ry);const double big=.010*(1+.5*(int(std::floor(os))%4==0)),rr=std::max(big*big,.3*px*px);r=r+warm*(5.5*std::exp(-r2/rr)*big*big/rr*(.55+.45*std::sin(w*1.1-s*14)));}          // light organs, a wave runs along them
            const double ex=2*(s-.115),ey=(aa-1.22)*ry,ee=std::hypot(ex,ey);r=r+bone*(2.4*band(ee-.026,.005,px)+3.2*band(ee,.010,px));                      // eye
            r=r+bone*(1.0*band((aa-1.62-.9*sq_(s/.16))*ry,.004,px)*soft((.17-s)/.03));dense=1-.65*tail-.25*soft((.05-s)/.05);return r;}                // mouth
        if(i==1){const double h=y/ry,u=(s-.17)*30+1.5*h*h-.8*h,no=std::floor(u+.5),open=-.62-.22*rnd(int(no),int(id),886)+.5*soft((s-.45)/.3),t=(1-soft((s-.60)/.18))*soft((h-open)/.12),c=band(wave_(u+.5),.055+.035*(h>0?1-h:1),px*15);return bone*(1.15*t*(keep(.035,px)*(c-.15)+.15)*(.75+.5*rnd(int(no),int(id),887)));}         // ribs
        if(i==3){                                                    // wings: long rays that fork, a bright leading edge, dissolving towards the tip
            const double e=std::abs(z)/.62;if(e>1.12||std::abs(z)<rz*.7)return {0,0,0};const double lead=.42-.52*std::pow(e,1.5),chord=.30*std::pow(std::max(0.,1.08-e),.6)*(1-.25*e),t=(lead-q.x)/std::max(.02,chord);if(t<-.05||t>1.12)return {0,0,0};
            const double rays=t*9*(1+(e>.55)),line=band(wave_(rays),.10,px*9/std::max(.05,chord)),seen=keep(chord/9,px),web=.26+seen*(.9*line-.18)+keep(.05,px)*.12*std::cos(e*95);
            dense=std::clamp(1.25-soft((e-.45)/.6)-.8*soft((t-.6)/.45),0.05,1.);return mix(sea,deep,e)*(web*soft((1.12-t)/.10)*soft((1.12-e)/.10))+bone*(1.6*band((t-.02)*chord,.006,px));}
        // The middle sheet: skeleton inside, sail and tail outside.
        P r{0,0,0};
        if(s>0&&s<1.02&&std::abs(y)<ry*1.02){const double sp=s*46;r=r+bone*(1.5*band(y,.007+.006*std::abs(std::cos(M_PI*sp)),px)*soft((s-.13)/.03));
            if(s>.16&&s<.9)r=r+bone*(.6*(keep(.03,px)*(band(wave_(sp-std::abs(y)*22),.09,px*23)-.18)+.18)*soft((ry*.72-std::abs(y))/.015)*soft((std::abs(y)-.012)/.004));
            if(s<.19){const double X=2*s,crown=.60*ry+.03*std::sin(X*19),brow=.02+.20*X,cheek=-.10*ry-.35*sq_(X-.16),jaw=-.52*ry+.55*sq_(X-.30)-.02;const double in=soft((X-.05)/.03)*soft((.36-X)/.03);r=r+bone*(in*(.8*band(y-crown,.004,px)+.7*band(y-cheek,.004,px)+.9*band(y-jaw,.005,px)+.14*(y<crown&&y>cheek))+.7*band(X-.05-.25*sq_(y-brow+.02),.004,px)*(y<crown&&y>cheek)+.5*band(std::hypot(X-.235,y-.30*ry)-.045,.004,px));}
            const double h=std::hypot(2*(s-.265),(y+.34*ry)*1.25)/.036;if(h<3)r=r+even({1.,.16,.06})*(3.4*beat*std::exp(-h*h));}
        const auto fin=[&](double along,double out,double high,double count,double lean){      // along 0..1 at the root, out: distance from the root, high: height there
            const double t=out/std::max(.01,high);if(t<0||t>1.1)return;const double u=(along+lean*t)*count,line=band(wave_(u),.09,px*count*1.6),seen=keep(1/(count*1.6),px),edge=soft((1.08-t-.10*std::abs(wave_(u))*2)/.08);
            dense=std::clamp(1.3-1.15*soft((t-.35)/.7),.05,1.);r=r+mix(sea,deep,.5*t)*((.30+seen*(1.1*line-.20)+keep(.035,px)*.14*std::cos(out*170))*edge)+bone*(.7*band((t-1+.05)*high,.004,px)*(1-seen*.5));};
        if(s>.24&&s<.80){const double t=(s-.24)/.56,high=.30*std::pow(std::max(0.,std::sin(M_PI*std::pow(t,.62))),.8)*(1-.35*t);if(y>ry*.98)fin(t,y-ry*.98,high,24,-.18);if(s>.56&&y<-ry*.98)fin((s-.56)/.24,-y-ry*.98,.11*std::sin(M_PI*(s-.56)/.24),12,-.2);}
        if(s>.955){const double g=(s-.955)/.23,e=std::abs(y),top=.03+.40*std::pow(g,.75),cut=.36*std::pow(std::max(0.,(g-.30)/.78),1.35);if(e<top&&e>cut&&g<1.12){const double u=e/std::max(.03,top)*11,line=band(wave_(u),.10,px*30),seen=keep(.03,px);dense=std::clamp(1.35-soft((g-.35)/.7),.05,1.);r=r+mix(sea,bone,.25)*((.34+seen*(1.1*line-.22))*soft((e-cut)/.02))+bone*(1.4*band(top-e-.006,.006,px));}}
        return r;
    }
};
// ---- the cable tram that is due: it glides in on its rope, stands, and goes; the people in it are outlines, the carriage wheels turn.
struct Cabin {
    static constexpr int sheets=2;static constexpr double up=1.0,flux=1.0;P lo{-1.45,-.50,-.36},hi{1.45,.66,.36};unsigned id;double run,at,swing;
    static constexpr double A=.60,H=.33,C=.29,R=.10;
    Cabin(unsigned id_,double now,double):id(id_){const double c=std::fmod(now/36+rnd(int(id_),1,888),1.),in=std::min(1.,c/.30),out=std::max(0.,(c-.80)/.20);run=-1.75*std::pow(1-in,2.2)+1.75*std::pow(out,2.2);at=run;swing=.05*std::sin(now*1.7)*(std::exp(-std::max(0.,c-.30)*22)*(c>.3)+(c<=.3?in:0));}
    P into(P q)const{const double x=q.x-at,y=q.y-.52;return {x+swing*y,q.y-swing*x*.3,q.z};}                                              // hangs from the rope at y = .52
    void field(P q,double* f)const{const P p=into(q);const double a=std::abs(p.x)-A+R,b=std::abs(p.y+.10)-H+R,c=std::abs(p.z)-C+R;f[0]=std::sqrt(sq_(std::max(a,0.))+sq_(std::max(b,0.))+sq_(std::max(c,0.)))+std::min(std::max({a,b,c}),0.)-R;f[1]=q.z;}
    P paint(int i,P q,double px,double& dense)const{
        const P sea=even({.10,.80,1.}),bone=even({.62,.95,1.}),warm=even({1.,.55,.12});const P p=into(q);const double y=p.y+.10,far=std::abs(q.x);dense=std::clamp(1.35-1.3*soft((far-.85)/.55),.04,1.);const double gone=soft((1.45-far)/.25);P r{0,0,0};
        if(i==0){const double ax=std::abs(p.x),az=std::abs(p.z);const bool end=ax>A-R*.35,top=std::abs(y)>H-R*.35;double v=.26;
            if(top){v=.24+.5*keep(.05,px)*(band(wave_(p.x/.075),.10,px/.075)-.2)+.8*band(az-C*.55,.004,px);}
            else{const double u=end?az-.0:std::abs(wave_(p.x/.30)*.30),w=end?.20:.118,g=plate_(end?p.z:u,y-.075,w,.135,.03);v=g<0?.10:.42;v+=1.5*band(g,.005,px)+.7*band(y+.12,.004,px)+.5*band(y+.24,.003,px);
                if(!end){v+=.9*band(ax-.004,.0035,px)*(y<.25)+.8*band(std::abs(p.x)-.15,.004,px);v+=keep(.012,px)*.5*(y<-.13&&y>-.23)*band(wave_(p.x/.02),.18,px/.02);const double e=std::hypot(wave_(p.x/.15)*.15,y+.27);r=r+warm*(2.2*band(e-.008,.004,px));}
                else r=r+warm*(3.0*band(std::hypot(az-.17,y+.17)-.030,.010,px));}
            v+=1.1*band(std::max(ax-A,az-C)+R*.30,.006,px)*(top?0:1);return (r+sea*v)*gone;}
        // Middle: rope, carriage, arm, and the travellers.
        const double Y=q.y-.52;r=r+bone*(1.8*(band(Y,.006,px))*(1+.3*keep(.02,px)*std::cos((q.x*3+Y*9)*140)));const double t=at*28;for(double c:{-.21,-.07,.07,.21}){const double x=p.x-c,y1=q.y-.565,d=std::hypot(x,y1);if(d<.06){r=r+bone*(1.6*band(d-.040,.005,px)+.9*band(d,.009,px)+.7*(d<.036)*band(std::sin(2*(std::atan2(y1,x)+t))*d*.5,.0035,px));}}
        r=r+bone*(1.2*band(plate_(p.x,q.y-.565,.27,.020,.018),.004,px)+1.3*band(std::max(std::abs(p.x+.10*(p.y-.24)/.3),std::abs(p.y-.385)-.15),.013,px));
        if(std::abs(p.x)<A-.05&&std::abs(y)<H-.03){const double cell=.155;const int k=int(std::floor(p.x/cell));const double h1=rnd(k,int(id),889);if(h1<.78){const auto w=[&](int j){return rnd(k,int(id),900+j);};const double side=w(1)<.5?-1:1,tall=.34+.12*w(2),yy=y+H-.05,g=yy/tall,x=side*(wave_(p.x/cell)*cell-.03*(w(3)-.5))-.012*(1-g)*w(4);      // side: which way they look
                const auto limb=[&](double x0,double y0,double x1,double y1,double a,double b){const double dx=x1-x0,dy=(y1-y0)*tall,t=std::clamp(((x-x0)*dx+(g-y0)*tall*dy)/(dx*dx+dy*dy),0.,1.);return std::hypot(x-x0-dx*t,(g-y0)*tall-dy*t)-(a+(b-a)*t);};const double fat=.85+.4*w(5),coat=w(6);
                double body=std::hypot((x-.012)*1.08,(g-.925)*tall*.86)-.0235;body=std::min(body,limb(.004,.80,.009,.88,.011,.010));if(w(7)<.35)body=std::min(body,limb(-.018,.985,.030,.965,.007,.004));else if(w(7)<.65)body=std::min(body,std::hypot(x+.014,(g-.92)*tall)-.018);      // hat or hair
                body=std::min({body,limb(.000,.76,.004,.56,.030*fat,.027*fat),limb(.004,.56,-.002,coat<.45?.22:.46,.027*fat,(coat<.45?.036:.030)*fat),limb(-.006,.46,-.016-.01*w(8),.03,.0155,.0095),limb(.008,.46,.014+.02*w(8),.03,.0155,.0095),limb(.014+.02*w(8),.018,.034+.02*w(8),.012,.008,.006),limb(-.016-.01*w(8),.018,.004-.01*w(8),.012,.008,.006)});
                double arm;if(h1<.34)arm=std::min(limb(.004,.75,.040,.88,.0125,.009),limb(.040,.88,.046,1.10,.009,.007));else{arm=std::min(limb(-.004,.75,.004,.55,.0125,.010),limb(.004,.55,.030,.47,.009,.007));if(w(9)<.5)arm=std::min(arm,std::max(std::abs(x-.032)-.022,std::abs((g-.36)*tall)-.026));}const double e=std::min(body,arm);r=r+warm*(.42*std::clamp(.5-e/std::max(px,.002),0.,1.)*std::min(1.,.035/px)+.45*band(e,.0022,px)+.25*band(arm,.0016,px));}
            r=r+sea*(.6*band(y+H-.055,.004,px));}
        return r*gone;
    }
};
// ---- the founder's hand, for the day the first rope was fixed: it opens and closes around a rope. Skin outside, bones inside.
struct Hand {
    static constexpr int sheets=3;static constexpr double up=1.35,flux=1.55;P lo{-.72,-1.05,-.52},hi{.72,1.10,.80};unsigned id;struct Bone {P a,b;double r0,r1;};Bone all[24];int n=0;double grip;struct Group {int from,to;P c;double r;};Group group[8];int groups=0;
    void close(int from){P a{1e9,1e9,1e9},b{-1e9,-1e9,-1e9};for(int i=from;i<n;++i)for(const P& q:{all[i].a,all[i].b}){a={std::min(a.x,q.x),std::min(a.y,q.y),std::min(a.z,q.z)};b={std::max(b.x,q.x),std::max(b.y,q.y),std::max(b.z,q.z)};}const P c=(a+b)*.5;double e=0;for(int i=from;i<n;++i)e=std::max({e,(all[i].a-c).size()+all[i].r0,(all[i].b-c).size()+all[i].r1});group[groups++]={from,n,c,e};}
    Hand(unsigned id_,double now,double):id(id_){
        const double c=.5+.5*std::sin(now*.21);grip=soft(c*1.2-.1);const auto put=[&](P a,P b,double r0,double r1){all[n++]={a,b,r0,r1};};
        put({-.06,-1.0,0},{-.055,-.52,.01},.100,.100);put({.09,-1.0,0},{.075,-.52,.01},.095,.092);close(0);for(double x:{-.20,-.07,.07,.19})put({x*.55,-.42,0},{x*1.12,.10-.10*std::abs(x-.02),.02},.125,.105);close(2);
        const double len[4]={.62,.72,.67,.52},spread[4]={-.12,-.02,.06,.15};
        for(int f=0;f<4;++f){const double x0=-.225+.145*f,base=.10-.35*sq_(x0-.02);P p{x0,base,.02};double turn=.10+(.95+.08*f)*grip;const double k=len[f];for(int j=0;j<3;++j){const double l=k*(j==0?.46:j==1?.31:.23);const P d=P{spread[f]*std::cos(turn),std::cos(turn),std::sin(turn)}.unit();const P e=p+d*l;put(p,e,.082-.008*j-.006*(f==3),.074-.009*j-.006*(f==3));p=e;turn+=(j==0?1.10:.75)*grip+.07;}close(n-3);}
        P p{-.20,-.38,.05};double a=.95-.45*grip,fwd=.25+.85*grip;for(int j=0;j<3;++j){const double l=j==0?.30:j==1?.25:.20;const P d=P{-std::sin(a),std::cos(a),fwd*.8}.unit(),e=p+d*l;put(p,e,.112-.018*j,.092-.014*j);p=e;a-=.35+.75*grip;fwd+=.35*grip;}close(n-3);}
    static double seg(P q,const Bone& b,double& t){const P d=b.b-b.a,e=q-b.a;t=std::clamp(e.dot(d)/d.dot(d),0.,1.);return (e-d*t).size();}
    void field(P q,double* f)const{
        double skin=1e9,bone=1e9;for(int G=0;G<groups;++G){const Group& u=group[G];const double away=(q-u.c).size()-u.r;if(away>std::min(skin,bone)+.07){continue;}for(int i=u.from;i<u.to;++i){double t;const double l=seg(q,all[i],t),r=all[i].r0+(all[i].r1-all[i].r0)*t,d=l-r,k=.065,h=std::max(0.,k-std::abs(skin-d));skin=std::min(skin,d)-h*h/(4*k);bone=std::min(bone,l-r*(.26+.16*sq_(2*t-1)*sq_(2*t-1)));}}
        for(int c=0;c<6;++c)bone=std::min(bone,(q-P{-.115+.075*(c%3)+.02*(c/3),-.485+.07*(c/3),.01}).size()-.036);
        f[0]=skin;f[1]=bone;f[2]=std::hypot(q.y-.09,q.z-.26)-.060;}
    P paint(int i,P q,double px,double& dense)const{
        const P sea=even({.10,.80,1.}),bone=even({.62,.95,1.}),warm=even({1.,.55,.12});dense=1;if(i==2){const double x=std::abs(q.x);if(x>.70)return {0,0,0};dense=std::clamp(1.4-1.4*soft((x-.35)/.35),.05,1.);const double a=std::atan2(q.y-.09,q.z-.26);return warm*(.55+.65*keep(.03,px)*std::cos(a*3+q.x*70)+.25*keep(.006,px)*std::cos(a*21+q.x*90));}      // the rope, laid from three strands
        double best=1e9,t0=0;int k=0;for(int j=0;j<n;++j){double t;const double l=seg(q,all[j],t)-(all[j].r0+(all[j].r1-all[j].r0)*t);if(l<best)best=l,t0=t,k=j;}
        const double wrist=soft((q.y+1.02)/.45);dense=std::clamp(.05+wrist*1.1,.05,1.);if(i==1)return bone*(.40*wrist*(.8+1.1*band(std::min(t0,1-t0)-.02,.02,px)));
        const Bone& b=all[k];const double l=(b.b-b.a).size(),along=t0*l;double v=.32;const bool finger=k>=6;if(finger){const double joint=std::min(along,l-along);v+=keep(.02,px)*(.9*band(joint-.006,.0025,px)+.6*band(joint-.018,.002,px)+.5*band(joint-.028,.002,px));}
        const double fine=.0085,g=noise(q.x*4,q.y*4,892)*7+(q.y*.8+q.x*.5+q.z*.7)/fine/6.3;v+=.42*keep(fine*6,px)*(band(wave_(g),.13,px/(fine*6.3))-.26);
        if(!finger&&q.z>.05&&k>1){const double p1=q.y+.05+.35*sq_(q.x+.25),p2=q.y+.17+.30*q.x-.4*sq_(q.x),p3=q.x+.10-.45*sq_(q.y+.45);v+=.9*(band(p1,.005,px)+band(p2,.005,px)+band(p3,.005,px));}
        return sea*(v*wrist);
    }
};
// The ring of lenses and what it hangs in, metres. foot(): height of the lens ring over the ground.
struct RingProjector final:Sign {
    double K;static double scale(double S){return .30*std::pow(S,.62);}static double ring(double S){return .27*scale(S);}double foot()const{return 1.42*K;}
    RingProjector(double S,unsigned id,P hue):K(scale(S)){
        body.id=id;const Body::Skin drum{Hull,id%2?P{.13,.14,.135}:P{.17,.12,.06}},iron{Dark},steel{Hull,{.30,.30,.29},{},.35},glass{Hull,{.05,.06,.07},hue*(1500*unit_),.05},rubber{Dark,{.02,.02,.021},{},.6};
        const auto rod=[&](P a,P b,double r,Body::Skin s){body.rod(a*K,b*K,r*K,s);};const auto dir=[](double a){return P{std::cos(a),0,std::sin(a)};};
        rod({0,-.86,0},{0,-.24,0},.36,drum);rod({0,-.24,0},{0,-.17,0},.40,iron);rod({0,-.90,0},{0,-.86,0},.30,iron);rod({0,-.17,0},{0,-.10,0},.13,iron);                            // housing, collar, boss in the middle
        for(int i=0;i<20;++i)body.add(Box,(dir(i*tau_/20)*.385+P{0,-.60,0})*K,{.035*K,.19*K,.007*K},iron,{0,1,0},dir(i*tau_/20));
        for(int i=0;i<6;++i){const P r=dir(i*tau_/6+.26)*.27;rod(r+P{0,-.17,0},r+P{0,-.035,0},.082,steel);rod(r+P{0,-.035,0},r+P{0,.005,0},.092,iron);body.add(Oval,(r+P{0,-.005,0})*K,{.070*K,.030*K,.070*K},glass);rod(dir(i*tau_/6+.78)*.355+P{0,-.17,0},dir(i*tau_/6+.78)*.355+P{0,-.150,0},.018,steel);}
        for(int s:{-1,1}){body.box(P{s>0?.40:-.46,-1.10,-.06}*K,P{s>0?.46:-.40,-.42,.06}*K,iron);rod({s*.35,-.50,0},{s*.50,-.50,0},.055,steel);}body.box(P{-.46,-1.16,-.075}*K,P{.46,-1.10,.075}*K,iron);     // the fork it tilts in
        rod({0,-1.30,0},{0,-1.16,0},.11,iron);for(int i=0;i<3;++i){const P r=dir(i*tau_/3+.5);rod(r*.06+P{0,-1.22,0},r*.62+P{0,-1.385,0},.032,iron);rod(r*.62+P{0,-1.42,0},r*.62+P{0,-1.375,0},.080,iron);}
        body.box(P{-.13,-.74,.33}*K,P{.13,-.44,.47}*K,drum);for(int k=0;k<4;++k)body.box(P{-.09,-.70+.055*k,.468}*K,P{.09,-.675+.055*k,.474}*K,{Dark,{.01,.01,.01}});
        body.cable(P{.06,-.74,.40}*K,P{.34,-1.36,.72}*K,.10*K,.020*K,rubber);body.cable(P{.34,-1.36,.72}*K,P{1.25,-1.39,1.05}*K,.012*K,.020*K,rubber);body.close();bounds();
    }
    bool trace(P o,P d,double from,double far,double pixel,Shine& s)const override{int i;return body.trace(o,d,from,far,pixel,s,i);}
};
template<class M> struct Hologram {
    double S,time;unsigned id;M motif;bool rings;double shell,rain,r0;static constexpr double up=M::up,flux=M::flux;P lo,hi;static constexpr double cell=.017;      // cell: height of one layer; rain 0..1
    Hologram(double size,unsigned seed,double now,bool tide,double wet=0):S(size),time(now),id(seed),motif(seed,now,size),rings(tide),shell(size<3?46:18),rain(wet),r0(RingProjector::ring(size)/size){
        const double r=rings?1.30:0;lo={std::min(motif.lo.x,-r)*S,0,std::min(motif.lo.z,-r)*S};hi={std::max(motif.hi.x,r)*S,(up+motif.hi.y)*S,std::max(motif.hi.z,r)*S};}
    double flicker()const{return 1-.05*noise(time*7,double(id%97),831)-.05*soft((noise(time*1.7,double(id%89),832)-.78)/.04);}
    P torn(P q,int tick)const{const int j=int(std::floor(q.y/(cell*4)));if(rnd(j,tick,int(id%997)+871)<.010)q.x+=.10*(rnd(j,tick,872)-.5);return q;}
    // Layers and the points they consist of; mean 1 for dense 1.
    double weave(P q,double dense,double px,int tick)const{
        const double v=q.y/cell,kl=keep(cell,px);double r=1+.75*kl*std::cos(tau_*v);const double k=keep(cell*.8,px);if(k>0||dense<1){
            const int j=int(std::floor(v));const double u=(q.x*.93+q.z*.61)/(cell*.55)+.5*(j&1);const int i=int(std::floor(u));const double a=wave_(u)*.55,b=wave_(v),here=rnd(i,j,int(id%991)+873),on=std::clamp((dense-here)/.12+.5*dense,0.,1.),spark=.75+.5*rnd(i,j*7+tick%64,874);r=mix1(dense*r,on*spark*(.25*r+.75*std::exp(-(a*a+b*b)/.055)*3.18),k);}
        return r;}
    static double mix1(double a,double b,double t){return a+(b-a)*t;}
    P sheets(P e,P d,double a,double b,double px)const{
        const double l[3]={motif.lo.x,motif.lo.y,motif.lo.z},h[3]={motif.hi.x,motif.hi.y,motif.hi.z},p[3]={e.x,e.y,e.z},q_[3]={d.x,d.y,d.z};for(int i=0;i<3;++i){if(std::abs(q_[i])<1e-12){if(p[i]<l[i]||p[i]>h[i])return {0,0,0};continue;}const double u=(l[i]-p[i])/q_[i],v=(h[i]-p[i])/q_[i];a=std::max(a,std::min(u,v));b=std::min(b,std::max(u,v));}if(a>=b)return {0,0,0};
        constexpr int N=M::sheets;double f[N],g[N],low=1e9;const int tick=int(std::floor(time*18));const double least=std::max({.009,(b-a)/60,.45*px});P skin{0,0,0},rest{0,0,0},q=torn(e+d*a,tick),near_=q;motif.field(q,f);double t=a;low=f[0];int crossed=0;
        while(t<b){double s=1e9;for(double v:f)s=std::min(s,std::abs(v));s=std::min(std::clamp(.8*s,least,.16),b-t+1e-9);const P w=torn(e+d*(t+s),tick);motif.field(w,g);if(g[0]<low)low=g[0],near_=w;
            for(int i=0;i<N;++i)if((f[i]<0)!=(g[i]<0)&&std::abs(g[i]-f[i])<.7){const P c=mix(q,w,f[i]/(f[i]-g[i]));double dense=1;P v=motif.paint(i,c,px,dense);v={std::max(v.x,0.),std::max(v.y,0.),std::max(v.z,0.)};if(!(v.x+v.y+v.z>0))continue;v=v*(weave(c,dense,px,tick)/std::max(.17,std::min(1.,std::abs(g[i]-f[i])/s)));if(i)rest=rest+v;else skin=skin+v,++crossed;}
            t+=s;q=w;std::copy(g,g+N,f);}
        const double cover=std::clamp(.5-low/std::max(px,.002),0.,1.);if(!crossed&&cover>0){double dense=1;P v=motif.paint(0,near_,px,dense);v={std::max(v.x,0.),std::max(v.y,0.),std::max(v.z,0.)};skin=v*(6*weave(near_,dense,px,tick));}      // the outline: half a pixel of it lies outside
        return skin*cover+rest;
    }
    // Six beams. Seen only because of dust: thin veils, single grains, and falling streaks when it rains.
    P beams(P e,P d,double a,double b,double px)const{
        double sum=0;const P base{0,-up,0};for(int i=0;i<6;++i){const double g=i*tau_/6+.26;const P l=base+P{std::cos(g)*r0,0,std::sin(g)*r0},goal{motif.hi.x*(.77-.32*i)+.10*std::sin(time*.37+2*i),std::max(-.10,motif.lo.y*.8),.10*std::cos(g*1.7+time*.23)},ax=goal-l;const double len=ax.size();const P u=ax*(1/len),m=e-l;
            const double ud=u.dot(d),den=std::max(1e-4,1-ud*ud),t=std::clamp((u.dot(m)*ud-m.dot(d))/den,a,b),h=(m+d*t).dot(u);if(h<-.02||h>len)continue;const P c=e+d*t;const double off=(c-l-u*h).size(),wide=.35*r0+.085*h,edge=off/wide;if(edge>2)continue;
            const double body=std::exp(-edge*edge*edge*edge),far_=px>.02,veil=far_?.90:(.35+1.1*noise(c.x*5+time*.05,c.y*6-time*.04+3*c.z,875))*(.45+1.1*noise(c.x*31+c.z*17+5*i,h*2-time*.2,876));double v=veil;
            const double grain=.012;const double x=c.x+.7*c.z,y=c.y+time*.012;const int ix=int(std::floor(x/grain)),iy=int(std::floor(y/grain));if(rnd(ix,iy,i+877)<.05&&!far_){const double r=std::hypot(wave_(x/grain),wave_(y/grain))*grain,w=std::max(.0010,.5*px);v+=7*std::exp(-r*r/(w*w))*sq_(.0010/w);}
            if(rain>0){const double X=x/.009,Y=(c.y+time*5/S)/.10+7*rnd(int(std::floor(X)),i,884);if(rnd(int(std::floor(X)),int(std::floor(Y)),885)<.35*rain)v+=5*band(wave_(X)*.009,.0009,px)*soft((.35-std::abs(wave_(Y)))/.2);}
            sum+=body*v*soft((len-h)/(.25*len))*.055/(wide*std::sqrt(den)+.02)*.16;}
        return even({.12,.78,1.})*sum;
    }
    P light(P o,P d,double from,double far,double pixel)const{
        double a=from,b=far;{const double p[3]={o.x,o.y,o.z},q[3]={d.x,d.y,d.z},l[3]={lo.x,lo.y,lo.z},h[3]={hi.x,hi.y,hi.z};for(int i=0;i<3;++i){if(std::abs(q[i])<1e-12){if(p[i]<l[i]||p[i]>h[i])return {0,0,0};continue;}const double u=(l[i]-p[i])/q[i],v=(h[i]-p[i])/q[i];a=std::max(a,std::min(u,v));b=std::min(b,std::max(u,v));}if(a>=b)return {0,0,0};}
        const double k=1/S;const P e{o.x*k,o.y*k-up,o.z*k};a*=k;b*=k;const double px=std::max(1e-5,(a+b)*.5*pixel);P r{0,0,0};
        const int n=px<.030?1:2;if(n==1)r=sheets(e,d,a,b,px);else{const P s=(std::abs(d.y)<.9?P{0,1,0}:P{1,0,0}).cross(d).unit(),v=d.cross(s);for(int i=0;i<n*n;++i)r=r+sheets(e,(d+s*(pixel*((i%n+.5)/n-.5))+v*(pixel*((i/n+.5)/n-.5))).unit(),a,b,px/n);r=r*(1./(n*n));}      // small in the picture: few pixels, several rays each
        r=r+beams(e,d,a,b,px);
        if(rings&&std::abs(d.y)>1e-6){const int now=2+int(rnd(int(std::floor(time/600)),int(id),842)*2.999);for(int i=0;i<5;++i){const double y=-.86+.09*i,t=(y-e.y)/d.y;if(t<=a||t>=b)continue;const double x=e.x+d.x*t,z=e.z+d.z*t,q=std::hypot(x,z);if(std::abs(q-1.17)>.06+px*20)continue;const double slant=std::max(.05,std::abs(d.y)),t_=.0040,wide=std::hypot(t_,.6*px/slant*std::abs(x*d.x+z*d.z)/std::max(q,1e-6)+.4*px),g=std::atan2(z,x),dot=keep(.02,px),marks=keep(.03,px)*band(wave_(g*12/tau_)*tau_/12*1.17,.005,px)*band(q-1.145,.022,px)*1.6;
            const double p=(std::exp(-sq_((q-1.17)/wide))*t_/wide*(1+.8*dot*std::cos(g*430))+marks)/std::min(1.,slant*3);r=r+(i==now?even({1.,.42,.07})*(2.6*p):even({.10,.80,1.})*((i<now?1.3:.45)*p));}}
        return r*(shell*flicker()*unit_);
    }
    std::vector<Spot> spots()const{std::vector<Spot> o;for(int i=-1;i<2;++i){Spot q;q.at={.5*i*S,up*S,0};q.size=.30*S;q.reach=std::clamp(26*std::sqrt(S),20.,170.);q.power=even({.10,.80,1.})*(flux*shell*S*S/250*(i==0?.44:.28));o.push_back(q);}return o;}
};
}
