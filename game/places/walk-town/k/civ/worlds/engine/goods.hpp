#pragma once
// Goods on a counter, for plain bodies of the kit (Oval, Cylinder, Loft, Box): bread, fruit, baskets, jars. y of the body points up.
// Height in metres and colour come from the same marks: a cut in a crust is deep AND pale, the lip beside it high AND dark.
#include "wall.hpp"
namespace civ::goods {
using namespace wall::part;using wall::sq_;
enum What {Bread,Citrus,Apple,Plum,Basket,Jar};
inline double n3(double x,double y,double z,unsigned k){const int j=int(std::floor(y));const double t=soft(y-j);return noise(x+.37*j,z-.61*j,k+unsigned(j)*7919u)*(1-t)+noise(x+.37*(j+1),z-.61*(j+1),k+unsigned(j+1)*7919u)*t;}
inline double cloud(P p,double size,int n,double px,unsigned k){double s=0,w=.5;for(int i=0;i<n;++i){const double f=keep(size,px);if(f<=0)break;s+=w*f*(n3(p.x/size,p.y/size,p.z/size,k+unsigned(i)*131u)-.5);size*=.47;w*=.62;}return s;}
struct Thing {
    What what;P h;unsigned id;double px,age,dust;P stone;bool longX=true;
    double r(int k)const{return rnd(int(id),k,201);}
    // ---- bread
    struct Cut {double in=0,lip=0,deep=0;};                       // open cut, the raised lip beside it
    double L()const{return longX?h.x:h.z;}double W()const{return longX?h.z:h.x;}
    int shape()const{const double q=r(1);return q<.5?0:q<.75?1:2;}   // 0 slanting cuts, 1 one long cut, 2 rings of the proving basket with a cross
    Cut cut(P p)const{
        Cut c;const double a=longX?p.x:p.z,b=longX?p.z:p.x,top=soft((p.y/h.y-.18)/.35),l=L(),w=W();const int s=shape();const double wide=.17*w*(.7+.6*r(2)),k=keep(1.2*wide,px),wob=.10*w*(n3(p.x/.03,p.y/.03,p.z/.03,id%97+202)-.5);double d=1e9,open=1;
        if(s==0){const int n=3+int(1.9*r(3)+l/.12);const double step=1.72*l/n,u=(a+.62*b*(r(4)<.5?-1:1)+wob)/step,i=std::clamp(std::floor(u+.5*(n%2?1:0))+(n%2?0:.5),-(n-1)/2.,(n-1)/2.);d=(u-i)*step;open=(.65+.6*rnd(int(i*2),int(id),203))*soft((1-std::abs(b)/(.86*w))*4);}
        else if(s==1){d=b+wob+.18*w*std::sin(2.2*a/l+6*r(5));open=soft((1-std::abs(a)/(.82*l))*3.5)*1.35;}
        else{d=std::min(std::abs(a+wob),std::abs(b+wob));open=soft((1-std::hypot(a/l,b/w)/.80)*4)*.8;}
        const double half=std::max(1e-4,.5*wide*open);c.in=top*(k*std::clamp((half-std::abs(d))/std::max(px,.0012)+.5,0.,1.)*(open>.05?1:0)+(1-k)*(s==0?.20:s==1?.13:.16));c.deep=top*k*soft(1-std::abs(d)/half)*std::min(1.,open);
        const double e=d-half*1.0;c.lip=top*k*std::min(1.,open)*std::exp(-sq_((e-.003)/.0035))*(s==2?.4:1);return c;
    }
    double ring(P p)const{const double q=std::hypot(p.x/h.x,p.z/h.z)*.5*(h.x+h.z)/.0115+.35*n3(p.x/.05,0,p.z/.05,id%89+204);return .5+.5*std::cos(6.2832*q);}
    double bread(P p)const{
        const Cut c=cut(p);const double up=p.y/h.y;double y=.0022*cloud(p,.045,3,px,id%83+205)-.0050*c.deep+.0030*c.lip;
        const double crumb=(n3(p.x/.0042,p.y/.0042,p.z/.0042,206)-.5)*keep(.0084,px);y+=c.in*.0030*crumb+(1-c.in)*.0007*(n3(p.x/.0021,p.y/.0021,p.z/.0021,207)-.5)*keep(.0042,px);
        const double bubble=soft((n3(p.x/.0065,p.y/.0065,p.z/.0065,id%79+208)-.60)*3.6)*keep(.013,px);y+=(1-c.in)*.0011*bubble;if(shape()==2)y+=.0013*ring(p)*soft((up-.1)*3)*(1-c.in)*keep(.0115,px);return y;
    }
    wall::Look breadLook(P p,P n)const{
        const Cut c=cut(p);const double up=soft(.5+.62*n.y),bake=.35+.55*r(6),k=keep(.01,px),kc=keep(.06,px);const double heat=std::clamp(.10+.62*up*bake+.55*cloud(p,.05,4,px,id%73+209)+.32*c.lip,0.,1.);
        P col=mix(P{.44,.225,.070},P{.205,.072,.021},heat);const double burnt=soft((heat-.62)*3.2)*kc;col=mix(col,{.075,.030,.013},.55*burnt+.45*c.lip);
        const double bubble=soft((n3(p.x/.0065,p.y/.0065,p.z/.0065,id%79+208)-.60)*3.6)*k;col=mix(col,{.40,.19,.062},.45*bubble);
        const double fine=.55*n3(p.x/.011,p.y/.011,p.z/.011,id%71+210)*keep(.022,px)+.275*(1-keep(.022,px))+.45*n3(p.x/.0026,p.y/.0026,p.z/.0026,211)*keep(.0052,px)+.225*(1-keep(.0052,px));
        double flour=(.15+.65*r(7))*soft((up-.45)*2.2)*std::clamp((fine-.36)*2.6,0.,1.);if(shape()==2)flour=std::min(1.,.25*flour+(.85*(keep(.0115,px)*sq_(ring(p))+(1-keep(.0115,px))*.375))*soft((up-.35)*2.5)*(.35+.9*fine));
        col=mix(col,{.70,.63,.50},.80*flour);
        const double hole=soft((n3(p.x/.0050,p.y/.0050,p.z/.0050,212)-.60)*7)*keep(.010,px)+.115*(1-keep(.010,px));P in=mix(P{.66,.50,.285},P{.40,.235,.095},std::clamp(.25+.5*bake+.6*cloud(p,.02,3,px,213)-.3*c.deep,0.,1.));in=in*(1-.38*hole);col=mix(col,in,c.in);
        const double base=soft((-p.y/h.y-.55)*3);col=mix(col,mix(P{.30,.145,.050},{.62,.54,.42},.35),.7*base);wall::Look l;l.c=col;l.rough=.62+.25*std::max(flour,c.in)-.12*heat;l.lost=.03*(1-keep(.012,px));l.soak=.8;return l;
    }
    // ---- fruit
    double fruit(P p)const{
        if(what==Citrus)return -.00042*soft((n3(p.x/.0017,p.y/.0017,p.z/.0017,id%67+214)-.50)*3.5)*keep(.0034,px)+.0014*cloud(p,.03,2,px,215)-.0035*std::exp(-(sq_(p.x)+sq_(p.z))/sq_(.16*h.x));
        return .0016*cloud(p,.05,2,px,id%67+216)-(what==Apple?.10:.05)*h.y*std::exp(-(sq_(p.x/h.x)+sq_(p.z/h.z))/.045);
    }
    wall::Look fruitLook(P p,P n)const{
        const double t=std::atan2(p.z/h.z,p.x/h.x),q=std::hypot(p.x/h.x,p.z/h.z),pole=std::exp(-q*q/.012)*(p.y>0?1:.7),k=keep(2*h.x,px),kp=k*pole+(1-k)*.004;wall::Look l;l.soak=.05;(void)n;
        if(what==Citrus){P c=mix(P{.72,.285,.022},P{.70,.42,.035},r(8));c=mix(c,{.28,.33,.035},(.25+.6*r(9))*soft((n3(p.x/(1.1*h.x),p.y/(1.1*h.y),p.z/(1.1*h.x),id%61+217)-.48)*2.6)*k+(1-k)*(.25+.6*r(9))*.18);const double pore=soft((n3(p.x/.0017,p.y/.0017,p.z/.0017,id%67+214)-.50)*3.5)*keep(.0034,px)+.28*(1-keep(.0034,px));c=c*(1-.20*pore+.12*cloud(p,.012,3,px,218));c=mix(c,{.16,.15,.045},kp);l.c=c;l.rough=.36;l.lost=.02*(1-keep(.0034,px));}
        else if(what==Apple){const double sun=r(10)*6.28,cheek=soft(.42+.55*std::cos(t-sun)*std::min(1.,q*1.3)+.45*(n3(p.x/(.8*h.x),p.y/(.8*h.y),p.z/(.8*h.x),id%61+219)-.5)+.25*(r(11)-.4)),streak=(noise(t*9,p.y/(1.3*h.y),id%59+220)-.5)*soft(q*3)*keep(h.x/9*2,px)+.6*(noise(t*31,p.y/h.y,id%59+221)-.5)*soft(q*3)*keep(h.x/31*2,px);
            P c=mix(r(12)<.4?P{.36,.42,.055}:P{.55,.40,.085},{.36,.022,.018},std::clamp(cheek+.75*streak*(.3+cheek),0.,1.));const double dot_=soft((n3(p.x/.0032,p.y/.0032,p.z/.0032,222)-.74)*9)*keep(.0064,px)+.080*(1-keep(.0064,px));c=mix(c,{.60,.48,.26},.55*dot_);const double bruise=soft((n3(p.x/.022,p.y/.022,p.z/.022,id%53+223)-.80)*7)*keep(.03,px);c=mix(c,{.20,.10,.035},.6*bruise);c=mix(c,{.17,.12,.05},kp);l.c=c;l.rough=.24+.3*bruise;}
        else{const double bloom=soft(.30+1.1*(n3(p.x/.019,p.y/.019,p.z/.019,id%61+224)-.5)*keep(.038,px)+.5*(n3(p.x/.005,p.y/.005,p.z/.005,225)-.5)*keep(.01,px)+.25*r(13)+.03*(1-keep(.038,px)));P c=mix(P{.055,.014,.045},P{.16,.022,.030},r(14));c=mix(c,{.22,.235,.31},.62*bloom);c=mix(c,{.12,.09,.04},kp);l.c=c;l.rough=.22+.5*bloom;}
        return l;
    }
    // ---- basket: upright stakes, willow rods woven in front of one and behind the next
    struct Weave {double h=0,shade=0;int row=0,stake=0;double around=0;};
    Weave weave(P p)const{
        Weave w;const double R=std::max(.02,.5*(h.x+h.z)),t=std::atan2(p.z/h.z,p.x/h.x),q=std::hypot(p.x,p.z);const bool lid=std::abs(p.y)>.97*h.y&&q<.93*R;const double rod=.0062+.003*r(15);int N=std::max(8,int(6.2832*R/.030+.5));N+=N%2;
        const double y=lid?q:p.y+h.y,v=y/rod,u=(t/6.2832+.5)*N;w.row=int(std::floor(v));w.stake=int(std::floor(u));w.around=t*R;const double f=v-w.row-.5,kr=keep(rod,px),ks=keep(.03,px),round_=std::sqrt(std::max(0.,1-4*f*f)),bow=std::cos(3.14159265*u+(w.row&1?3.14159265:0));
        const bool rim=!lid&&h.y-p.y<.020&&p.y>0;if(rim){const double a=(t*R+(p.y-h.y)*.9)/.019,g=a-std::floor(a)-.5;w.h=.0060*std::sqrt(std::max(0.,1-4*g*g))*keep(.019,px);w.shade=1-std::sqrt(std::max(0.,1-4*g*g));w.row=int(std::floor(a))+977;return w;}      // twisted rim
        w.h=.0024*round_*kr+.0021*bow*ks*(.35+.65*round_);w.shade=std::clamp((1-round_)+.62*soft((.15-bow)*1.1),0.,1.);const double s=u-w.stake-.5;if(bow*(.5)<-.18&&std::abs(s)<.13)w.h=std::max(w.h,.0010*ks);return w;
    }
    wall::Look basketLook(P p)const{
        const Weave w=weave(p);const double kr=keep(.008,px);const double one=rnd(w.row,int(id),226),along=noise(w.around/.11+9*one,w.row*3.1,id%59+227);P c=r(16)<.6?P{.40,.255,.115}:P{.25,.135,.062};c=c*(1+.42*(one-.5)*kr+.34*(along-.5)*kr);c=mix(c,{.20,.10,.045},.5*(kr*(one>.86?1:0)+(1-kr)*.14));
        c=mix(c,{.30,.275,.235},.55*age*(.5+1.2*cloud(p,.12,3,px,228)));const double ks_=keep(.012,px);c=c*(1-ks_*(.70*w.shade*w.shade+.25*w.shade)-(1-ks_)*.33);const double fibre=(noise(w.around/.05,p.y/.0009,229)-.5)*keep(.0018,px);c=c*(1+.25*fibre);
        const double foot=std::exp(-(p.y+h.y)/.03);c=mix(c,stone*.45,.35*age*foot);wall::Look l;l.c=c;l.rough=.62;l.lost=.10*(1-keep(.02,px));l.soak=.9;return l;
    }
    // ---- jars: thrown on a wheel; glazed or bare clay
    bool glazed()const{return r(17)<.65;}
    double glazeEnd(double t)const{return -h.y*(.45+.35*r(18))+.05*h.y*std::sin(3*t+6*r(19))+.10*h.y*sq_(noise(t*3.2,1.5,id%53+230))*-1.;}    // dipped upside down: the glaze stops in a wandering line above the foot
    double jar(P p)const{
        const double t=std::atan2(p.z,p.x),k=keep(.007,px);double y=.00042*std::sin(6.2832*p.y/.0068+.8*std::sin(t+6*r(20)))*k+.0013*cloud(p,.06,2,px,231);if(glazed()){const double e=p.y-glazeEnd(t);y+=.0008*soft(e/.0015+.5)+.0011*std::exp(-sq_((e-.003)/.003))*keep(.006,px);}else y+=.0004*cloud(p,.004,2,px,232);
        const Mark chip=mark(t*.5*(h.x+h.z),h.y-p.y,.055,.050,.30*age,.002,.007,.8,px,id%47+233);return y-.0022*chip.dish*(h.y-p.y<.03?1:0);
    }
    wall::Look jarLook(P p,P n)const{
        static const P tone[5]={{.060,.155,.150},{.43,.41,.345},{.275,.125,.032},{.105,.145,.060},{.050,.070,.135}};const double t=std::atan2(p.z,p.x),R=.5*(h.x+h.z);const P clay=mix(P{.40,.185,.095},P{.46,.33,.20},r(21))*(1+.25*cloud(p,.03,4,px,234));wall::Look l;P c=clay;l.rough=.86;l.soak=.9;
        if(glazed()){const P g=tone[int(4.999*r(22))];const double e=p.y-glazeEnd(t),ko=keep(h.y,px),on=ko*std::clamp(e/std::max(px,.0008)+.5,0.,1.)+(1-ko)*.86,run=(noise(t*R/.021,p.y/.16,id%43+235)-.5)*keep(.042,px),pool=ko*std::exp(-sq_((e-.004)/.006)),lip=std::exp(-std::max(0.,h.y-p.y)/.004)*keep(.01,px);
            P s=g*(1+.55*run+.35*cloud(p,.05,3,px,236)-.35*pool);s=mix(s,clay*.9,.75*lip);const double speck=soft((n3(p.x/.0019,p.y/.0019,p.z/.0019,237)-.76)*10)*keep(.0038,px)+.020*(1-keep(.0038,px));s=mix(s,{.055,.032,.018},.6*speck);
            const double line=std::min(std::abs(n3(p.x/.012,p.y/.012,p.z/.012,238)-.5),std::abs(n3(p.x/.009,p.y/.009,p.z/.009,239)-.5)),craze=soft(1-line/.022)*keep(.0022,px);s=s*(1-.22*age*craze);c=mix(c,s,on);l.rough=mix({.86,0,0},{.13,0,0},on).x;l.soak=.9-.85*on;}
        else{const double lime=soft(.35+2.6*cloud(p,.05,5,px,id%41+240))*age;c=mix(c,{.56,.52,.46},.45*lime);const double damp=soft((.1*h.y-p.y)/(.5*h.y)+.8*(n3(p.x/.06,p.y/.05,p.z/.06,241)-.5));c=c*(1-.28*damp*r(23));}
        const Mark chip=mark(t*R,h.y-p.y,.055,.050,.30*age,.002,.007,.8,px,id%47+233);const double broken=chip.in*(h.y-p.y<.03?1:0);c=mix(c,clay*1.15,.9*broken);l.rough=mix({l.rough,0,0},{.88,0,0},broken).x;const double dirt=.30*dust*soft(n.y*1.4)*(.5+.8*n3(p.x/.02,p.y/.02,p.z/.02,242)*keep(.04,px)+.4*(1-keep(.04,px)));c=mix(c,stone*.9,dirt);l.rough=std::min(.95,l.rough+.5*dirt);l.c=c;return l;
    }
    double height(P p)const{return what==Bread?bread(p):what==Basket?weave(p).h:what==Jar?jar(p):fruit(p);}
    wall::Look look(P p,P n)const{return what==Bread?breadLook(p,n):what==Basket?basketLook(p):what==Jar?jarLook(p,n):fruitLook(p,n);}
};
// local, ln: as Found gives them; id: one number per loaf, fruit, basket or jar.
inline Surface surface(What what,const Solid& q,P local,P ln,double px,unsigned id,const Weather& w){
    Thing t;t.what=what;t.h=q.h;t.id=id%1000003u;t.px=std::max(px,1e-5);t.age=std::clamp(w.age+.4*(rnd(int(id),243,3)-.5),0.,1.);t.dust=w.dust;t.stone=w.stone;t.longX=q.h.x>=q.h.z;const P d=local-q.c,p{d.dot(q.u),d.dot(q.v),d.dot(q.w)},n{ln.dot(q.u),ln.dot(q.v),ln.dot(q.w)};
    const wall::Look l=t.look(p,n);const P a=(std::abs(n.y)<.98?P{0,1,0}:P{1,0,0}).cross(n).unit(),b=n.cross(a);const double e=std::max(.0003,.5*t.px),reach=std::min(e,.25*std::min({q.h.x,q.h.y,q.h.z}));double da=(t.height(p+a*reach)-t.height(p-a*reach))/(2*reach),db=(t.height(p+b*reach)-t.height(p-b*reach))/(2*reach);
    const double lean=std::hypot(da,db);if(lean>1.4){da*=1.4/lean;db*=1.4/lean;}const P m=(n-a*da-b*db).unit();Surface s;s.flat=ln;s.normal=q.u*m.x+q.v*m.y+q.w*m.z;s.colour={std::clamp(l.c.x,.004,.9),std::clamp(l.c.y,.004,.9),std::clamp(l.c.z,.004,.9)};s.rough=std::pow(std::clamp(sq_(sq_(l.rough))+l.lost,1e-5,1.),.25);return s;
}
}
