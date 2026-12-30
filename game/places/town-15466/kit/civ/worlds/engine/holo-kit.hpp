#pragma once
// Holograms of shops and squares, from a hand high to a house high, and pictures thrown on walls, on paving and on mist.
// Each hologram is a few sheets a ray meets by formula (cylinders, ellipsoids, bowls, discs), so nothing is stepped through and near costs no more than far.
// Lines of the layers, single points of light, slow flicker, sight through all sheets, a projector below: as in holo-work.hpp. Smaller than five pixels: by its share of the pixel.
#include "sign-kit.hpp"
namespace civ::glow {
inline double shareOf(double half,double off,double px){return std::max(0.,std::min(off+px/2,half)-std::max(off-px/2,-half))/px;}
struct Dotted {                                                   // how a sheet's light is spread on layers and points; its mean is `dense`
    double cell=.017;unsigned id=1;int tick=0;
    double at(P q,double dense,double px)const{
        const double k0=keep(cell,px);if(k0<=0&&dense>=1)return 1;const double lines=dense*(1+.75*k0*std::cos(tau_*q.y/cell)),k=keep(cell*.8,px);if(k<=0&&dense>=1)return lines;
        const double v=q.y/cell,u=(q.x*.93+q.z*.61)/(cell*.55)+.5*(int(std::floor(v))&1),b=wave_(v),dot=.055+.90*sq_(std::min(1.,px/cell));const int j=int(std::floor(v)),i=int(std::floor(u)),side=wave_(u)<0?-1:1;double sum=0;
        for(int n:{i,i+side}){const double a=(u-n-.5)*.55,here=rnd(n,j,int(id%991)+873),on=std::clamp((dense-here)/.12+.5*dense,0.,1.);if(on>0)sum+=on*(.90+.2*rnd(n,j*7+tick%64,874))*std::exp(-(a*a+b*b)/dot);}return mix_(lines,.25*lines+.75*3.18*.055/dot*sum,std::max(k,dense<1?.6*k0:0.));}
};
// One ray in the motif's units, and where it gathers light.
struct Beam {P e,d;double a,b,px;const Dotted& dots;P sum{0,0,0};
    void put(P c,P light,double slant,double dense=1){if(light.x+light.y+light.z>0&&dense>0)sum=sum+light*(dots.at(c,dense,px)/std::max(.20,slant));}
    P at(double t)const{return e+d*t;}bool in(double t)const{return t>a&&t<b;}
    // Glow of a thin thing around the point nearest to an upright line.
    double nearUpright(double x,double z)const{const double r=d.x*d.x+d.z*d.z;return r<1e-9?a:std::clamp(((x-e.x)*d.x+(z-e.z)*d.z)/r,a,b);}
};
inline int quad(double A,double B,double C,double* t){const double D=B*B-A*C;if(D<=0||std::abs(A)<1e-12)return 0;const double s=std::sqrt(D);t[0]=(-B-s)/A;t[1]=(-B+s)/A;if(t[0]>t[1])std::swap(t[0],t[1]);return 2;}
enum Motif_ {Bowl,Sayings,Wheels,Shoal,Blossom,motifs};
struct Thing {                                                    // what does not move: strokes of its word and picture, and how bright it is all round
    int motif,trade,script;unsigned who;Ink word[2],sign;P lo,hi;P mean{0,0,0},from[5];double area=1;      // from: light sent, seen from -.9, -.5, 0, .5, .9 of straight up
    Thing(int m,const Owner& o):motif(m),trade(o.trade),script(o.script),who(o.who){
        int n=0;if(m==Sayings){glow::word(word[0].s,script,0,0,2.3,.27,900u+17u*unsigned(trade),.011,n);glow::word(word[1].s,script,0,0,1.5,.16,40000u+who,.007,n);word[0].close(1.25,.17,.09);word[1].close(.85,.11,.07);emblem(sign.s,trade,0,0,.92);sign.close(.52,.52,.14);}
        static const P a[motifs]={{-.86,-.70,-.86},{-1.02,-.62,-1.02},{-.98,-.66,-.66},{-1.12,-.52,-1.12},{-.98,-.62,-.98}},b[motifs]={{.86,.98,.86},{1.02,.62,1.02},{.98,.66,.66},{1.12,.62,1.12},{.98,.60,.98}};lo=a[m];hi=b[m];}
    void light(Beam& r,double w,const Tone& c)const{
        double t[2];const P& e=r.e;const P& d=r.d;const double px=r.px;
        switch(motif){
        case Bowl:{
            const double spin=.25*w;for(int s=0;s<2;++s){const double R=s?.735:.80,H=s?.60:.66,y0=.10,k=sq_(R/H);const int n=quad(d.x*d.x+d.z*d.z+k*d.y*d.y,e.x*d.x+e.z*d.z+k*(e.y-y0)*d.y,e.x*e.x+e.z*e.z+k*sq_(e.y-y0)-R*R,t);for(int i=0;i<n;++i){if(!r.in(t[i]))continue;const P q=r.at(t[i]);if(q.y>y0||q.y<-.50)continue;const P g=P{q.x,k*(q.y-y0),q.z}.unit();const double a=std::atan2(q.z,q.x)+spin,low=y0-q.y;double v=s?.16:.30;
                    if(!s){const double x=wave_(a*18/tau_)*tau_/18*R,y=low-.13;v+=1.3*(band(low-.045,.006,px)+band(low-.215,.005,px))+1.2*band(std::abs(x)+std::abs(y)-.055,.006,px)+.9*band(std::hypot(x,y)-.018,.006,px)+.55*band(wave_(a*36/tau_)*tau_/36*R,.003,px)*soft((low-.25)/.05);}r.put(q,mix(c.main,c.deep,soft(low/.6))*v,std::abs(g.dot(d)));}}
            {const int n=quad(d.x*d.x+d.z*d.z,e.x*d.x+e.z*d.z,e.x*e.x+e.z*e.z-.09,t);for(int i=0;i<n;++i)if(r.in(t[i])){const P q=r.at(t[i]);if(q.y<-.50&&q.y>-.66)r.put(q,c.main*(.35+1.2*band(q.y+.65,.006,px)),std::hypot(d.x,d.z)*std::abs(q.x*d.x+q.z*d.z)/.3/std::max(1e-6,std::hypot(d.x,d.z)));}}
            if(std::abs(d.y)>1e-6){const double T=(.10-e.y)/d.y;if(r.in(T)){const P q=r.at(T);const double R=std::hypot(q.x,q.z);if(R<.84)r.put(q,c.pale*(2.2*band(R-.768,.030,px)),std::abs(d.y)*3);}const double Q=(-.02-e.y)/d.y;if(r.in(Q)){const P q=r.at(Q);const double R=std::hypot(q.x,q.z);if(R<.74){const double g=spin*.6,X=q.x*std::cos(g)+q.z*std::sin(g),Z=q.z*std::cos(g)-q.x*std::sin(g),bend=Z+.10*std::sin(X*5+1)+.05*std::sin(X*11);double v=.16+keep(.09,px)*1.0*band(wave_(bend/.075)*.075,.010,px)*soft((.62-std::hypot(X+.12,Z))/.1);P l=mix(c.main,c.pale,.4)*v;for(int k=0;k<3;++k){const double u=std::hypot(X-.30-.13*k,Z-.12+.16*k);l=l+c.spark*(1.6*band(u-.135,.010,px)+.35*(u<.135)+.9*band(u-.05,.008,px));}r.put(q,l,std::abs(d.y));}}}
            for(int k=0;k<3;++k){const double x0=-.30+.30*k,z0=.16*((k&1)*2-1);const double T=r.nearUpright(x0,z0);const P q=r.at(T);const double h=(q.y-.12)/.84;if(h<0||h>1)continue;const double sx=x0+.11*h*std::sin(q.y*7-w*1.1+2*k)+.03*std::sin(q.y*17-w*2),sz=z0+.09*h*std::cos(q.y*6-w*.9+k),off=std::hypot(q.x-sx,q.z-sz),wide=.022+.05*h;r.put(q,c.pale*(1.1*std::exp(-sq_(off/std::hypot(wide,.5*px)))*wide/std::hypot(wide,.5*px)*(1-h)*soft(h/.08)),1,std::clamp(1.3-1.1*h,.1,1.));}
            break;}
        case Sayings:{
            for(int s=0;s<2;++s){const double R=s?.60:.98,tilt=s?.22:-.13,turn=(s?.31:-.17)*w,H=s?.115:.185;const double c0=std::cos(tilt),s0=std::sin(tilt);const P E{e.x*c0+e.y*s0,e.y*c0-e.x*s0,e.z},D{d.x*c0+d.y*s0,d.y*c0-d.x*s0,d.z};const int n=quad(D.x*D.x+D.z*D.z,E.x*D.x+E.z*D.z,E.x*E.x+E.z*E.z-R*R,t);const int times_=s?2:2;
                for(int i=0;i<n;++i){if(!r.in(t[i]))continue;const P q=E+D*t[i];const double y=q.y;if(std::abs(y)>H+.02)continue;const double a=std::atan2(q.x,q.z)+turn,u=wave_(a*times_/tau_)*tau_/times_*R;int k=0;const double half=s?.007:.0115,f=word[s].near(u,y,k),slant=std::abs((q.x*D.x+q.z*D.z)/R);double v=.10+2.3*band(f,half,px)+1.0*(band(y-H,.0045,px)+band(y+H,.0045,px))+.35*keep(.05,px)*band(wave_(a*72/tau_)*tau_/72*R,.002,px)*(std::abs(y)>H*.86);r.put(P{q.x,q.y,q.z},(s?c.deep*.6+c.main*.5:c.main)*v,slant);}}
            // The trade's picture in the middle: three thin plates behind each other, turning slowly.
            const double g=.45*std::sin(w*.35),cs=std::cos(g),sn=std::sin(g);const P N{sn,0,cs},X{cs,0,-sn};const double dn=d.dot(N);if(std::abs(dn)>.03)for(int k=-1;k<2;++k){const double T=(.045*k-e.dot(N))/dn;if(!r.in(T))continue;const P q=r.at(T);const double x=q.dot(X),y=q.y;if(std::abs(x)>.52||std::abs(y)>.52)continue;int j=0;const double f=sign.near(x,y,j);r.put(q,(k?c.main*.55:c.pale)*(k?1.5*band(f,.012,px):2.0*band(f,.017,px)+.5*band(f-.045,.004,px)),std::abs(dn));}
            break;}
        case Wheels:{
            const double open=.62+.38*soft(.5+.9*std::sin(w*.23));struct Disc_ {double x,r,hole;int teeth,arms;double speed;};static const Disc_ all[6]={{-.86,.30,.07,0,0,.9},{-.55,.58,.13,24,5,.9},{-.22,.36,.10,15,0,-1.44},{.10,.62,.20,0,7,.35},{.44,.46,.12,19,3,.9},{.80,.24,.08,11,0,-1.96}};
            if(std::abs(d.x)>1e-5)for(const Disc_& g:all)for(int k=0;k<2;++k){const double T=(g.x*open+(k?.028:-.028)-e.x)/d.x;if(!r.in(T))continue;const P q=r.at(T);const double R=std::hypot(q.y,q.z);if(R>g.r+.05)continue;const double a=std::atan2(q.z,q.y)+g.speed*w*.6;const double tooth=g.teeth?.026*std::clamp((.25-std::abs(wave_(a*g.teeth/tau_)))/.10,-1.,1.):0,edge=R-g.r-tooth;
                    double v=(edge<0&&R>g.hole?.045:0)+1.3*band(edge,.006,px)+.9*band(R-g.hole,.005,px)+.7*band(R-g.r*.80,.004,px);if(g.arms){const double q_=std::remainder(a,tau_/g.arms);v+=(R<g.r*.78&&R>g.hole)*(.9*band(std::abs(R*std::sin(q_))-.035,.005,px));}else v+=.8*band(std::hypot(R*std::sin(std::remainder(a,tau_/6)),R*std::cos(std::remainder(a,tau_/6))-g.r*.60)-.028,.004,px);
                    r.put(q,(k?c.main:mix(c.main,c.pale,.5))*v,std::abs(d.x),1);}
            for(double R:{.045,.075}){const int n=quad(d.y*d.y+d.z*d.z,e.y*d.y+e.z*d.z,e.y*e.y+e.z*e.z-R*R,t);for(int i=0;i<n;++i)if(r.in(t[i])){const P q=r.at(t[i]);if(std::abs(q.x)<.96*open+.02&&(R<.05||wave_(q.x*3)<0)){const double a=std::atan2(q.z,q.y)+w*.54;r.put(q,c.spark*(.30+.9*keep(.03,px)*band(wave_(q.x/.03+a/tau_)*.03,.003,px)),std::abs((q.y*d.y+q.z*d.z)/R));}}}
            for(int k=0;k<4;++k){const double g=k*tau_/4+.4,y=.60*std::cos(g),z=.60*std::sin(g),A=d.y*d.y+d.z*d.z;if(A<1e-9)continue;const double T=std::clamp(((y-e.y)*d.y+(z-e.z)*d.z)/A,r.a,r.b);const P q=r.at(T);if(std::abs(q.x)<.9*open)r.put(q,c.deep*(1.6*band(std::hypot(q.y-y,q.z-z),.0035,px)*(wave_(q.x/.06)<.1?1:.0)),1);}
            break;}
        case Shoal:{
            for(int k=0;k<11;++k){const double h1=rnd(k,int(who),1401),h2=rnd(k,int(who),1402),R=.55+.40*h1,s=k%4==3?-1:1,g=s*(.40+.14*h2)*w*.8+k*2.39996,y0=.36*(rnd(k,int(who),1403)-.5)*2+.05*std::sin(w*.7+k),L=.17+.09*h2;const P m{R*std::cos(g),y0,R*std::sin(g)};const P u=m-e;const double T=u.dot(d);if(u.dot(u)-T*T>sq_(L*1.75+px)||T<r.a-L*2||T>r.b+L*2)continue;
                const P f{-s*std::sin(g),.10*std::cos(w*.7+k),s*std::cos(g)},F=f.unit(),side=P{0,1,0}.cross(F).unit(),up=F.cross(side);const auto in=[&](P q){return P{q.dot(F),q.dot(up),q.dot(side)};};const P E=in(e-m)*(1/L),D=in(d)*(1/L);const double beat=w*(4.5+h1)+k,ax=1,ay=.42,az=.20,P_=px/L;
                const double A=sq_(D.x/ax)+sq_(D.y/ay)+sq_(D.z/az),B=E.x*D.x/(ax*ax)+E.y*D.y/(ay*ay)+E.z*D.z/(az*az),C=sq_(E.x/ax)+sq_(E.y/ay)+sq_(E.z/az)-1;const P hue=k%5==0?c.spark:k%2?c.main:mix(c.main,c.pale,.45);const int n=quad(A,B,C,t);
                for(int i=0;i<n;++i)if(r.in(t[i])){const P q=E+D*t[i];const P g_=P{q.x/(ax*ax),q.y/(ay*ay),q.z/(az*az)}.unit();const double row=q.x*9,cc=wave_(q.y*7+.5*(int(std::floor(row))&1)),seen=keep(.12,P_)*soft((.45-q.x)/.1);double v=.28+seen*(.75*band(wave_(row)-.9*cc*cc+.1,.09,P_*9)-.14)+.9*band(q.x-.56+.3*q.y*q.y,.018,P_);v+=1.1*band(q.z>0?q.y-.02:q.y-.02,.016,P_)*soft((.4-q.x)/.2)*keep(.1,P_);r.put(m+(F*q.x+up*q.y+side*q.z)*L,hue*v+c.pale*(3*hoop(std::hypot(q.x-.74,q.y-.08),.055,.022,P_)),std::abs(g_.dot(D.unit())));}
                // Tail and back fin lie in the fish's upright plane; the tail swings.
                const double swing=.42*std::sin(beat),dz=D.z+swing*D.x,ez=E.z+swing*(E.x+.8);if(std::abs(dz)>1e-6){const double T1=-ez/dz;if(r.in(T1)){const P q=E+D*T1;const double x=-q.x-.88;if(x>0&&x<.72){const double top=.10+.62*x,cut=.55*std::max(0.,x-.25);if(std::abs(q.y)<top&&std::abs(q.y)>cut)r.put(m+(F*q.x+up*q.y+side*q.z)*L,hue*(.28+keep(.08,P_)*.8*band(wave_(q.y/std::max(.05,top)*5),.10,P_*8)),std::max(.3,std::abs(D.unit().z)),std::clamp(1.5-1.5*x,.1,1.));}
                        const double b=(q.x+.55)/1.0;if(b>0&&b<1){const double r0=ay*std::sqrt(std::max(0.,1-q.x*q.x)),h=.26*std::sin(M_PI*std::pow(b,.7));if(q.y>r0*.97&&q.y<r0+h)r.put(m+(F*q.x+up*q.y)*L,c.deep*(.5+keep(.08,P_)*.8*band(wave_(b*9+q.y),.10,P_*9)),std::max(.3,std::abs(D.unit().z)));}}}}
            break;}
        default:{                                                 // Blossom: three rings of petals, each a bowl cut into tongues; they open and close
            const double open=.5+.5*std::sin(w*.19);for(int s=0;s<3;++s){const int n=s==0?9:s==1?7:5;const double reach=(.94-.20*s)*(.80+.20*open),k=(.30+.42*s)*(1.7-1.1*open)/reach,y0=-.44+.04*s,turn=s*.31+.05*w;const double A=k*(d.x*d.x+d.z*d.z),B=k*(e.x*d.x+e.z*d.z)-.5*d.y,C=k*(e.x*e.x+e.z*e.z)-(e.y-y0);const int m=quad(A,B,C,t);
                for(int i=0;i<m;++i)if(r.in(t[i])){const P q=r.at(t[i]);const double R=std::hypot(q.x,q.z);if(R>reach+.02)continue;const double a=std::atan2(q.z,q.x)+turn,p=R/reach,off=std::abs(wave_(a*n/tau_))*tau_/n*R,wide=reach*tau_/n*.52*std::pow(std::max(0.,std::sin(M_PI*std::pow(std::min(1.,p),.72))),.7);if(p>1)continue;const P g=P{2*k*q.x,-1,2*k*q.z}.unit();const double in=off-wide;if(in>px)continue;const double veins=keep(.05,px)*(.5*band(wave_(off/(.055*(.3+p)))*.05,.004,px));
                    r.put(q,mix(mix(c.pale,c.main,soft(p*1.8)),c.deep,soft((p-.45)/.55)*(s==0?1:.5))*((in<0)*(.24+veins+.5*band(off,.005,px))+1.3*band(in,.007,px)),std::abs(g.dot(d)),std::clamp(1.7-1.0*p,.1,1.));}}
            for(int k=0;k<9;++k){const double g=k*2.39996+.05*w,R=.05+.012*k,h=-.10+.22*rnd(k,int(who),1404)+.05*open;const P m{R*1.5*std::cos(g),h,R*1.5*std::sin(g)},u=m-e;const double T=u.dot(d);if(!r.in(T))continue;const P q=r.at(T);const double off=(q-m).size();if(off<.05+px)r.put(m,c.spark*(3.2*std::exp(-sq_(off/std::hypot(.016,.5*px)))*sq_(.016/std::hypot(.016,.5*px))),1);const double T2=r.nearUpright(m.x*.5,m.z*.5);const P p=r.at(T2);if(p.y>-.42&&p.y<h)r.put(p,c.pale*(.7*band(std::hypot(p.x-m.x*(p.y+.42)/(h+.42),p.z-m.z*(p.y+.42)/(h+.42)),.0035,px)),1);}
            }
        }
    }
};
// A shop's number (sign-kit.hpp Owner, from 2^31 on) has trades 0 to 28, of which 14 to 28 lay past the end of this table. 0 to 13 as before; from there the motif of the nearest older trade:
// engines, potter, baskets, instruments, soup, tea, bakehouse, games, fuel, grain, barrels, rope, fish and ice, freight, a home.
inline int motifOf(int trade){static const int m[29]={Shoal,Bowl,Blossom,Sayings,Wheels,Bowl,Blossom,Bowl,Wheels,Sayings,Sayings,Sayings,Sayings,Sayings, Wheels,Bowl,Blossom,Sayings,Bowl,Bowl,Bowl,Sayings,Wheels,Bowl,Sayings,Wheels,Shoal,Wheels,Sayings};return m[std::clamp(trade,0,28)];}
inline Tone vivid(unsigned who,double t){Tone c=Tone::of(Trade,who,t);const double k=1.75;for(P* p:{&c.main,&c.deep,&c.spark}){const double l=lum(*p);*p={std::max(.02,l+(p->x-l)*k),std::max(.02,l+(p->y-l)*k),std::max(.02,l+(p->z-l)*k)};}c.pale=mix(c.pale,c.main,.45);return c;}      // trade is loud
struct Quick {                                                    // S: half its width in metres; origin: the ring of lenses; up: middle of the motif over it, in S
    std::shared_ptr<const Thing> thing;Owner own;double S,now,shell,up=1.02,flick;Tone tone;Dotted dots;P lo,hi;double r0;std::vector<Spot> spots;P aimed{0,0,0};
    Quick(double size,int motif,unsigned raw,double t):own(raw),S(size),now(t),shell(size<.3?26:size<1?18:size<2?12:9),tone(vivid(own.who,t)),r0(RingProjector::ring(size)/size){
        const int m=motif<0?motifOf(own.trade):motif;dots.cell=size<.3?.030:size<4?.017:.011;dots.id=own.who;dots.tick=int(std::floor(t*18));const double w=t*.9/std::sqrt(std::max(.35,size));
        thing=keptBy<Thing>(uint64_t(raw)<<4|unsigned(m),[&]{auto q=std::make_shared<Thing>(m,own);const Tone c=vivid(own.who,0);const Dotted plain{.017,own.who,0};P all{0,0,0};const double R=(q->hi-q->lo).size()*.5;const P mid=(q->hi+q->lo)*.5;const int V=20,N=30;for(P& p:q->from)p={0,0,0};for(int k=0;k<V;++k){static const double high[5]={-.9,-.5,0,.5,.9};const double h=high[k%5],v=std::sqrt(1-h*h),g=k*2.39996;const P d{v*std::cos(g),h,v*std::sin(g)},u=P{0,1,0}.cross(d).unit(),x=d.cross(u);for(int j=0;j<N;++j)for(int i=0;i<N;++i){Beam b{mid+u*(R*(2*(i+.5)/N-1))+x*(R*(2*(j+.5)/N-1))-d*(3*R),d,0,1e6,.02,plain};q->light(b,3.+k,c);all=all+b.sum;q->from[k%5]=q->from[k%5]+b.sum*(4*R*R/(N*N)*5./V);}}const double per=4*R*R/(V*N*N);const P H=(q->hi-q->lo)*.5;q->area=M_PI*.6*std::hypot(H.x,H.z)/1.414*H.y*1.6;q->mean=all*(per/q->area);return q;});
        lo={thing->lo.x*S,0,thing->lo.z*S};hi={thing->hi.x*S,(up+thing->hi.y)*S,thing->hi.z*S};flick=1-.05*noise(t*7,double(own.who%97),831)-.06*soft((noise(t*1.7,double(own.who%89),832)-.78)/.04);
        const int n=S>2?3:1;for(int i=0;i<n;++i){Spot q;const double g=i*2.0944;q.at={n>1?.45*S*std::cos(g):0,up*S,n>1?.45*S*std::sin(g):0};q.size=.45*S;q.power=thing->mean*(thing->area*shell*S*S/250/n);q.reach=std::clamp(std::sqrt(std::max({q.power.x,q.power.y,q.power.z})/.0012),3.,60.);spots.push_back(q);}
        phase=w;
    }
    double phase=0;
    P light(P o,P d,double from,double far,double pixel)const{
        const P m{0,up*S,0};const double T=(m-o).dot(d),half=std::min(hi.x,.5*(hi.y))*1.0,big=T*pixel,wide=2*half/std::max(1e-9,big),g=std::clamp((7-wide)/3,0.,1.);P sum{0,0,0};
        if(g>0&&T>from&&T<far+S){const P off=o+d*T-m;const double side=std::hypot(off.x,off.z),k=std::sqrt(thing->area/M_PI)*S*.8862;const double u=std::clamp((d.y<0?-1:1)*-std::abs(d.y),-.9,.9),v=u<-.5?(u+.9)/.4:u<0?1+(u+.5)/.5:u<.5?2+u/.5:3+(u-.5)/.4;const int i=std::min(3,int(v));sum=mix(thing->from[i],thing->from[i+1],v-i)*(g/(4*k*k/(S*S))*shareOf(k,side,big)*shareOf(k,off.y,big));}
        if(g<1){double a=from,b=far;const double p[3]={o.x,o.y,o.z},q[3]={d.x,d.y,d.z},l[3]={lo.x,lo.y,lo.z},h[3]={hi.x,hi.y,hi.z};bool in=true;for(int i=0;i<3&&in;++i){if(std::abs(q[i])<1e-12){in=p[i]>=l[i]&&p[i]<=h[i];continue;}const double u=(l[i]-p[i])/q[i],v=(h[i]-p[i])/q[i];a=std::max(a,std::min(u,v));b=std::min(b,std::max(u,v));}
            if(in&&a<b){const double k=1/S;const P e{o.x*k,o.y*k-up,o.z*k};a*=k;b*=k;const double px=std::max(1e-5,.5*(a+b)*pixel);const double y=e.y+d.y*.5*(a+b);const int j=int(std::floor(y/(dots.cell*4)));const int n=wide<18?3:wide<45?2:1;const P s0=(std::abs(d.y)<.9?P{0,1,0}:P{1,0,0}).cross(d).unit(),v0=d.cross(s0);Beam r{e,d,a,b,px/n,dots};if(rnd(j,dots.tick,int(own.who%997)+871)<.006)r.e.x+=.08*(rnd(j,dots.tick,872)-.5);for(int i=0;i<n*n;++i){Beam q=r;if(n>1)q.d=(d+s0*(pixel*((i%n+.5)/n-.5))+v0*(pixel*((i/n+.5)/n-.5))).unit();thing->light(q,phase,tone);sum=sum+q.sum*((1-g)/(n*n));}
                // The beams that carry it, seen by the dust in them: a cone from the lenses to the motif.
                if(px<.05&&d.y*d.y<.98){const double T1=r.nearUpright(0,0);const P q1=r.at(T1);const double h=(q1.y+up)/(up+thing->lo.y+.35);if(h>0&&h<1){const double R=std::hypot(q1.x,q1.z),wide=r0+h*.42;if(R<wide)sum=sum+tone.main*(.030*(1-g)*std::sqrt(1-sq_(R/wide))*(1-.6*h)*(.5+1.0*noise(q1.x*9+T1,q1.y*7-now*.1,875)));}}}}
        return sum*(shell*flick*unit_);
    }
};
// ---- light thrown on a surface: a projector on an arm, its picture on the wall, on the paving, or on falling mist
struct Picture_ {Ink ink;Means means;double A,B;P tint,second;};
struct Throw {
    enum Where {OnWall,Aside,OnPaving,OnMist,OnSteam};
    int where;Owner own;double now,L;Panel at;P lens;std::shared_ptr<const Picture_> pic;Body body;std::vector<Spot> spots;P lo,hi,bodyLo,bodyHi;double blink=1;double thick=0;
    Throw(int w,unsigned raw,double t):where(w),own(raw),now(t){
        blink=1-.04*noise(now*6,double(own.who%83),833);const double big=.9+.3*own.odds(51);double A=.85*big,B=.62*big;if(w==Aside)A=1.0*big,B=.5*big;if(w==OnPaving)A=.62*big,B=.62*big;if(w==OnMist)A=1.35,B=1.05;if(w==OnSteam)A=.42,B=.80;L=w==OnMist?20:w==OnSteam?22:w==OnPaving?12:22;
        const double sgn=own.odds(52)<.5?-1:1;
        if(w==OnWall){at={{0,-1.25-B*.4,0},{1,0,0},{0,1,0},{0,0,1}};lens={0,0,1.05};}else if(w==Aside){at={{sgn*1.9,-.75,0},{1,0,0},{0,1,0},{0,0,1}};lens={0,0,.80};}
        else if(w==OnPaving){at={{0,-2.75,1.15},{1,0,0},{0,0,-1},{0,1,0}};lens={0,0,.55};}else{at={{0,-B-.10,w==OnMist?1.4:.8},{0,0,w==OnMist?0.:-1.},{0,1,0},{0,0,0}};if(w==OnMist)at.right={0,0,-1};at.out=at.right.cross(at.up);at.c.z=w==OnMist?A+.25:A+.35;lens={1.25,-B*.3,at.c.z+.3};thick=w==OnMist?.10:.24;}
        pic=keptBy<Picture_>(uint64_t(raw)<<8|unsigned(240+w),[&]{auto q=std::make_shared<Picture_>();q->A=A;q->B=B;auto& o=q->ink.s;int n=0;const double half=.036*std::min(A,B);if(w==OnPaving){emblem(o,own.trade,0,.10*B,1.15*B);for(double r:{.93,.80})o.push_back(bow(0,0,r*B,0,tau_,1,n++));}
            else if(w==OnSteam){emblem(o,own.trade,0,B*.48,A*1.6);word(o,own.script,0,-B*.42,A*1.7,B*.70,900u+17u*unsigned(own.trade),half,n);}else{emblem(o,own.trade,-A+B*.86,0,1.6*B);word(o,own.script,B*.86,.18*B,2*(A-B*.86)*.94,1.05*B,900u+17u*unsigned(own.trade),half,n);const size_t m=o.size();word(o,own.script,B*.86,-.66*B,2*(A-B*.86)*.7,.36*B,40000u+own.who,half,n);for(size_t i=m;i<o.size();++i)o[i].tint=1;}
            q->ink.close(A,B,3.2*half);const Tone c=vivid(own.who+5,0);q->tint=c.main;q->second=c.spark;const double ts=std::max(A,B)/140;q->means.fill(A,B,ts,[&](double x,double y,Look& k){k.glow=sharp(*q,x,y,ts,half);return 1.;});return q;});
        body.id=raw|1u;const Body::Skin iron{Dark},box{Hull,own.who%2?P{.13,.14,.135}:P{.17,.12,.06}},steel{Hull,{.30,.30,.29},{},.35},glass{Hull,{.05,.06,.07},pic->tint*(1500*unit_),.05},rubber{Dark,{.02,.02,.021},{},.6},wet{Hull,{.33,.36,.36},{},.22};
        const P aim=(at.c-lens).unit(),up=std::abs(aim.y)>.9?P{0,0,1}:P{0,1,0};body.rod(lens-aim*.30,lens-aim*.05,.068,box);body.rod(lens-aim*.05,lens-aim*.012,.050,steel);body.add(Oval,lens-aim*.012,{.040,.012,.040},glass,aim);for(int k=0;k<5;++k)body.rod(lens-aim*(.27-.022*k),lens-aim*(.262-.022*k),.074,iron);
        const P hold=lens-aim*.17;if(w<=OnPaving){const P root{hold.x,hold.y+.20,0};body.box(root-P{.045,.07,0},root+P{.045,.07,.010},iron);body.rod(root,{root.x,root.y,hold.z},.013,iron);body.rod({root.x,root.y,hold.z},hold+P{0,.06,0},.010,iron);body.rod(root+P{0,-.055,.01},{root.x,root.y-.01,std::min(.30,hold.z*.6)},.008,iron);body.cable({root.x+.02,root.y+.05,.01},{root.x+.01,root.y+.015,hold.z},.0,.0045,rubber);body.cable({root.x+.01,root.y+.015,hold.z},lens-aim*.30,.09,.0045,rubber);}
        else{const P root{hold.x,0,0};body.box(root-P{.05,.05,0},root+P{.05,.05,.01},iron);body.rod(root,{hold.x,0,hold.z},.015,iron);body.rod({hold.x,0,hold.z},hold+P{0,.06,0},.012,iron);
            // Pipe with nozzles above, trough with a grating where the water goes.
            const double z0=at.c.z-A-.05,z1=at.c.z+A+.05;if(w==OnMist){body.rod({0,0,0},{0,0,z1},.021,wet);for(int k=0;k<18;++k){const double z=z0+(z1-z0)*(k+.5)/18;body.rod({0,-.042,z},{0,-.016,z},.0065,{Bronze});}body.rod({0,0,z1},{0,0,z1+.03},.028,iron);body.box({-.03,-.05,0},{.03,.05,.012},iron);body.rod({0,.34,.01},{0,.01,z1*.7},.005,iron);}
            else{body.box({-.24,at.c.y-B-.10,z0+.1},{.24,at.c.y-B-.05,z1-.1},iron);for(int k=0;k<9;++k)body.box({-.22+.05*k,at.c.y-B-.05,z0+.13},{-.20+.05*k,at.c.y-B-.02,z1-.13},steel);}}
        body.close();bodyLo=body.lo;bodyHi=body.hi;/* lo, hi: the picture alone */lo={1e9,1e9,1e9};hi=lo*-1.;for(int i=0;i<8;++i){const P q=at.c+at.right*(i&1?A:-A)*1.02+at.up*(i&2?B:-B)*1.02+at.out*((i&4?1:-1)*(thick>0?thick*1.02:.35));lo={std::min(lo.x,q.x),std::min(lo.y,q.y),std::min(lo.z,q.z)};hi={std::max(hi.x,q.x),std::max(hi.y,q.y),std::max(hi.z,q.z)};}
        const double got=thick>0?.45:.40;Spot q;q.at=at.c+at.out*.08;q.aim=at.out;q.size=.6*std::min(A,B);if(thick<=0)q.edge=-.05,q.full=.8;q.power=pic->means.whole*(L*4*A*B*got/.40/250*(thick>0?.5:1));q.reach=std::clamp(std::sqrt(std::max({q.power.x,q.power.y,q.power.z})/.0012),3.,20.);spots.push_back(q);
    }
    static P sharp(const Picture_& q,double x,double y,double px,double half){int w=0;const double e=q.ink.near(x,y,w),frame=std::min(q.A-std::abs(x),q.B-std::abs(y));const P c=q.ink.s[size_t(w)].tint?q.second:q.tint;const double line_=keep(.02,px)*.12*std::cos(y*tau_/.012);return (q.tint*(.014*soft(frame/.30))+c*(1.15*inkAt(e-half,std::max(px,.006))+.30*std::exp(-sq_(std::max(0.,e-half)/(half*1.4)))))*(1+line_)*soft(frame/.05);}
    P image(double x,double y,double px)const{const Picture_& q=*pic;if(std::abs(x)>q.A||std::abs(y)>q.B)return {0,0,0};const double n=wall::part::fade(.8*q.means.texel,1.6*q.means.texel,px);Look k;if(n<1)q.means.get(x,y,px,k);return n>0?mix(k.glow,sharp(q,x,y,px,.036*std::min(q.A,q.B)),n):k.glow;}
    P light(P o,P d,double from,double far,double pixel)const{
        const P a=at.into(o),b=at.turn(d);const Picture_& q=*pic;const double flick=blink;
        const double T0=(at.c-o).dot(d),big=std::max(1e-6,T0*pixel),su=std::hypot(d.x,d.z);const P s0=su>.02?P{d.z/su,0,-d.x/su}:P{1,0,0},h0=d.cross(s0);
        // Half its width and height as seen: the plane may lie any way round, so both of its sides count.
        const double k=std::max(.05*q.A,std::hypot(q.A*at.right.dot(s0),q.B*at.up.dot(s0))),v=q.A*q.B*std::max(thick>0?.15:.01,std::abs(b.z))/k,g=std::clamp((5-2*std::min(k,v)/big)/2.5,0.,1.);P sum{0,0,0};
        if(g>0&&T0>from&&(T0<far+.6+big||(thick<=0&&std::abs(a.z+b.z*far)<.35))&&(b.z<0||thick>0)){const P off=o+d*T0-at.c;const double u=off.dot(s0);sum=q.means.whole*((where==OnSteam?.49:1.)*g*shareOf(k,u,big)*shareOf(v,off.dot(h0),big));}
        if(g<1){
            if(thick<=0){const P c=a+b*far;if(c.z>-.35&&c.z<.35&&std::abs(c.x)<q.A*1.6&&std::abs(c.y)<q.B*1.6){const P l=at.into(lens);const double s=l.z/std::max(.05,l.z-c.z);const double x=l.x+(c.x-l.x)*s,y=l.y+(c.y-l.y)*s,px=far*pixel/std::max(.25,std::abs(b.z));sum=sum+image(x,y,px)*((1-g)*s*s*soft((.35-std::abs(c.z))/.15));}}
            else{double t0=from,t1=far;const double p[3]={a.x,a.y,a.z},v[3]={b.x,b.y,b.z},h[3]={q.A,q.B,thick};bool in=true;for(int i=0;i<3&&in;++i){if(std::abs(v[i])<1e-12){in=std::abs(p[i])<=h[i];continue;}const double x=(-h[i]-p[i])/v[i],y=(h[i]-p[i])/v[i];t0=std::max(t0,std::min(x,y));t1=std::min(t1,std::max(x,y));}
                if(in&&t0<t1){const int n=where==OnMist?3:2;const double step=(t1-t0)/n,fall=where==OnMist?1.5:-.55;P s{0,0,0};for(int i=0;i<n;++i){const P c=a+b*(t0+step*(i+.5));const double px=(t0+t1)*.5*pixel,dn=(q.B-c.y)/(2*q.B),across=1-sq_(c.z/thick);const double cloud=(.35+1.3*noise(c.x*(where==OnMist?9:4)+.8*c.z*7,(c.y+now*fall)*(where==OnMist?1.3:2.2),own.who+881))*(.45+1.1*noise(c.x*23+c.z*31,(c.y+now*fall)*5,own.who+882));const double thin=where==OnMist?1-.45*dn:std::max(0.,.25+.75*dn)*soft((1-std::abs(c.x)/q.A)/.4);const double brim=soft((q.A-std::abs(c.x))/.22)*soft((c.y+q.B)/.35);
                            const double shift=.03*(noise(c.x*5,c.y*5+now*fall*2,own.who+883)-.5);s=s+image(c.x+shift,c.y+shift,std::max(px,.012))*(cloud*thin*brim*across*step/(2*thick*.66));}sum=sum+s*(1-g);}}}
        return sum*(L*flick*unit_);
    }
    bool trace(P o,P d,double from,double far,double pixel,Shine& s)const{int i;return body.trace(o,d,from,far,pixel,s,i);}
};
}
