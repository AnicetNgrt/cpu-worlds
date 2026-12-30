#pragma once
// Single pieces of wood: beams, posts, counters, crates, lattice bars, barrels, table tops. (Boarded walls stay in wall.hpp.)
// The tree is a solid: yearly rings around a heart that lies in or beside the piece. Long grain, flames and end grain all come from that one body.
// The grain runs along the longest side. Wide pieces are made of several boards, bulky ones (crates) of boards on every face.
#include <cstdlib>
#include "wall.hpp"
namespace civ::wood {
using namespace wall::part;using wall::sq_;
struct Use {
    double hand=.2;                                              // 0..1: how much it is touched (counter, rail, door)
    double open=.5;                                              // 0 under a roof .. 1 rain and sun reach it
    double water=0;                                              // rain now, 0..1
};
inline double line(double x,unsigned k){const int i=int(std::floor(x));const double u=soft(x-i);return rnd(i,3,k)*(1-u)+rnd(i+1,3,k)*u;}
// Boards side by side on -H..H, about `wide` each, uneven. gap: distance to the nearest joint, large when there is none.
struct Board {int i=0,n=1;double mid=0,half=1,gap=1;};
inline Board board(double x,double H,double wide,unsigned k){
    Board b;b.n=std::max(1,int(2*H/wide+.5));if(b.n==1){b.half=H;return b;}const auto at=[&](int j){return -H+2*H/b.n*(j+(j>0&&j<b.n?.26*(rnd(j,b.n,k)-.5):0));};
    int i=std::clamp(int(std::floor((x+H)/(2*H)*b.n)),0,b.n-1);if(i>0&&x<at(i))--i;else if(i<b.n-1&&x>=at(i+1))++i;const double l=at(i),r=at(i+1);b.i=i;b.mid=(l+r)/2;b.half=(r-l)/2;b.gap=std::min(i>0?x-l:1.,i<b.n-1?r-x:1.);return b;
}
inline bool poles(){static const bool q=[]{const char* e=std::getenv("PERI_CIV_FINE");return !e||*e!='0';}();return q;}
struct Piece_ {
    // A stake or rail is a young stem, not a strip sawn out of a trunk: heart in the middle, only its last ring to be seen, knots and splits spread over the round surface.
    bool pole()const{return round&&!boards&&face!=0&&A<.09&&poles();}
    double arc(double a,double b)const{return std::atan2(b,a)*A;}
    unsigned id;double px,age,wet;Use use;P stone;bool dark=false,bark=false;
    double G=1,A=.1,B=.1;                                        // half sizes: along the grain, across, through
    int face=2;                                                  // the face looked at: 0 cut end, 1 the narrow side (normal along A), 2 the broad side (normal along B)
    double side=1,wide=.17;bool boards=false,up=false,box=false,round=false; // side: which of the two; up: faces the sky; box: boards on every face, nailed
    // g, a, b: point in the piece; two of the three move on this face.
    struct Ring {double v=0,size=1,r=0,turn=0;Board b;};
    Ring ring(double g,double a,double b)const{
        Ring q;q.b=boards?board(a,A,wide,id%997+1):Board{0,1,0,A,1};const unsigned k=id%4099*31u+unsigned(q.b.i)*7u;const double hy=q.b.half,x=a-q.b.mid,r1=rnd(int(k),1,90),r2=rnd(int(k),2,90),r3=rnd(int(k),3,90);
        const bool heart=!boards&&!box&&(std::min(A,B)>.035||round&&poles());const double y0=heart?.7*(r1-.5)*A:1.2*(r1-.5)*hy,z0=heart?.7*(r2-.5)*B:(r3<.5?-1:1)*(std::min(B,.05)+.012+.10*r2*r2);
        const double y=x-y0+.022*(line(g/.62,k+1)-.5)+.006*(line(g/.17,k+2)-.5),z=b-z0+.022*(line(g/.71,k+3)-.5)+.006*(line(g/.19,k+4)-.5);q.r=std::hypot(y,z);q.turn=std::atan2(z,y);
        const double pitch=.0030+.0035*rnd(int(k),4,90),u=q.r/pitch+1.1*line(q.r/.021,k+5)+.35*std::sin(2*q.turn+6*r1),lean=face==0?1:std::max(.05,std::abs(face==2?y:z)/std::max(1e-6,q.r));
        q.size=pitch/lean;const double f=u-std::floor(u);q.v=(f<.86?f*f*f*1.57:(1-f)/.14)-.285;q.v*=keep(q.size,px)*(pole()?.30:1);return q;      // pale early wood, a dark line of late wood, then a sudden end; mean 0
    }
    // Splits from drying: on side faces one long wandering split, on cut ends short ones from the rim inwards. 0..1 and its depth.
    double split(double g,double a,double b,const Ring& q)const{
        const unsigned k=id%4099*31u+unsigned(q.b.i)*7u;const double small=std::min(A,B),odds=small<.02?.15:.35+.5*age;
        if(face==0){if(small<.012)return 0;const double n=5,t=q.turn*n/6.2832+line(q.r/.012,k+8)*.12,i=std::floor(t+.5);if(rnd(int(i),int(k),91)>odds)return 0;const double wide_=.0022*std::min(1.,q.r/.03)*rnd(int(i),int(k),92),d=std::abs(t-i)*6.2832*q.r/n;return std::min(1.,cover(d,wide_,px))*soft(q.r/.012-.4);}
        const bool stem=pole();const double c=stem?arc(a,b):face==2?a-q.b.mid:b,H=stem?2.6*A:face==2?q.b.half:B;double s=0;for(int j=0;j<(stem?4:2);++j){if(rnd(int(k)+face,j,93)>odds)continue;const double end=rnd(int(k)+face,j,94)<.6?(rnd(int(k)+face,j,95)<.5?-G:G):(rnd(int(k)+face,j,95)-.5)*1.4*G,L=std::min(G*1.2,.12+1.1*sq_(rnd(int(k)+face,j,96))),w=soft(1-std::abs(g-end)/L)*(.0007+.0032*rnd(int(k)+face,j,97)*std::min(1.,small/.05));if(w<=0)continue;
            const double at=(rnd(int(k)+face,j,98)-.5)*1.2*H+.05*H*(line(g/.09,k+10+j)-.5)+.10*H*(line(g/.4,k+12+j)-.5);s=std::max(s,cover(c-at,w,px));}
        return s;
    }
    Mark knot(double g,double a,double b,const Ring& q)const{if(face==0)return {};
        if(pole()){const double H=3.14159265*A/std::max(1.,std::floor(3.14159265*A/.07+.5));return mark(g+.37*double(id%61),arc(a,b),.17,H,.34,.0035,std::min(.010,.24*A),.30,px,id%887+160);}
        const double c=face==2?a:b;return mark(g+7.3*q.b.i,c+.031*double(id%53),.72,.115,.42,.005,.015,.25,px,id%887+100+face);}
    double edge(double g,double a,double b)const{if(round)return face==0?A-std::hypot(a,b):G-std::abs(g);const double x=face==0?A-std::abs(a):G-std::abs(g),y=face==2?A-std::abs(a):B-std::abs(b);return std::min(x,y);}
    double nail(double g,double a,const Ring& q,double* streak=nullptr)const{if(streak)*streak=0;if(!(boards||box)||face==0||B<.004)return 0;const double k=keep(.012,px);if(k<=0)return 0;const double x=G-std::abs(g)-.035,y=std::abs(a-q.b.mid)-.55*q.b.half,d=std::hypot(x,y);if(streak)*streak=k*std::max(0.,1-std::abs(y)/.007)*std::exp(-std::abs(x)/.045);return k*std::clamp((.0032-d)/std::max(px,.0006)+.5,0.,1.);}
    // Bark that was left on, in long shreds: 0..1.
    double rind(double g,double a,double b)const{if(!pole())return 0;const double k=keep(.030,px),n=.75*noise(g/.31+a/.09,b/.026+3*double(id%17),id%701+9)+.25*noise(g/.045,(a+b)/.008,id%701+10)*keep(.008,px)+.125*(1-keep(.008,px));return k*soft((n-.60)*9)+(1-k)*.17;}
    double height(double g,double a,double b)const{
        const Ring q=ring(g,a,b);const double rough=.25+.75*age*use.open,c=face==1?b:a,worn=soft(1-edge(g,a,b)/.02);double h=.0011*rough*q.v*(face==0?.8:1)*(1-.6*use.hand);
        h-=.0045*split(g,a,b,q)*std::min(1.,std::min(A,B)/.03);if(face)h+=(.0008*(line(g/.0065+.4*line(c/.03,id%89),id%83+7)-.5)*keep(.013,px)*(1-.7*use.hand)*(1-.6*age)+.00035*(noise(g/.05,c/.0011,id%79)-.5)*keep(.0022,px));      // marks of the saw, fibres
        h+=.0012*knot(g,a,b,q).dish;if(boards)h-=.010*(1-soft((q.b.gap-.0012)/.0018))*keep(.005,px)-.0022*(rnd(q.b.i,int(id),99)-.5)*keep(q.b.half,px);
        const double bite=soft((noise(g/.034,c/.034,id%73+20)-.58)*5)*worn*keep(.03,px);h-=.0028*bite*(.3+.7*age);h-=.0011*nail(g,a,q);h+=.0011*rind(g,a,b);const Mark dent=mark(g,c,.31,.17,.25*use.hand+.1,.004,.016,.4,px,id%71+130);return h-.0013*dent.dish;
    }
    wall::Look look(double g,double a,double b)const{
        const Ring q=ring(g,a,b);const unsigned k=id%4099*31u+unsigned(q.b.i)*7u;const double c=face==1?b:a,kind_=rnd(int(id),100,2);const P fresh=bark?P{.15,.095,.055}:kind_<.35?P{.385,.245,.125}:kind_<.75?P{.285,.170,.085}:P{.185,.095,.050};
        const double kb=boards?keep(q.b.half*2,px):1;P w=fresh*(1+.24*(rnd(int(k),101,2)-.5)*kb+.62*q.v+.35*grain(g*.12,c,.03,4,px,id%67+30)+.20*(noise(g/.05,c/.0011,id%79)-.5)*keep(.0022,px));      // fibres run far along and close across
        const double e=edge(g,a,b),m=std::max(.004,round&&face?G:face==0?std::min(A,B):face==2?std::min(G,A):std::min(G,B)),kw=keep(2*m,px),grey=std::clamp(use.open*(.10+.80*age)*(up?1.15:.85)*(1+.7*grain(g*.3,c,.25,4,px,id%61+40)),0.,.9);
        w=mix(w,P{.255,.24,.215}*(1+.45*q.v),grey);if(face==0)w=w*.70;                                                                                                    // sun and rain turn it silver; cut ends drink and darken
        const double ends=face==0?0:std::exp(-(G-std::abs(g))/.05)*use.open*.35;w=w*(1-ends*keep(.1,px));
        const Mark n=knot(g,a,b,q);w=mix(w,fresh*.30,.8*n.in);
        if(pole()){const double s=arc(a,b);w=w*1.10*(1+.30*(noise(g/.030,s/.0016,id%83+40)-.5)*keep(.0032,px)+.26*(noise(g/.22,s/.011,id%83+41)-.5)*keep(.022,px));w=mix(w,P{.115,.080,.052}*(1+.8*(noise(g/.012,s/.004,id%83+42)-.5)*keep(.008,px)),.85*rind(g,a,b));}w=w*(1-.80*split(g,a,b,q));
        // hands: grease goes in at the edges and on top, dark and smooth; the edges themselves rub pale
        const double near=kw*std::exp(-std::max(0.,e)/.05)+(1-kw)*std::min(1.,.05/m),patch=noise(g/.21,c/.13,id%59+50)*keep(.26,px)+.5*(1-keep(.26,px)),greasy=std::clamp(use.hand*(.25+.75*near)*(.45+1.1*patch),0.,1.);w=mix(w,P{w.x*.55,w.y*.47,w.z*.38},.75*greasy);
        const double width=.0035+.006*age,ragged=e+.006*(noise(g/.03,c/.03,id%53+60)-.5)*keep(.06,px),rub=kw*std::clamp((width-ragged)/std::max(px,.002)+.5,0.,1.)*(.35+.65*patch)+(1-kw)*std::min(1.,width/m)*.675;w=mix(w,fresh*1.45,.50*rub*(.4+.6*use.hand));
        const Mark ring_=mark(g,c,.62,.41,face==2&&up?.55*use.hand:0,.03,.055,.12,px,id%47+140);const double stain=ring_.in*(.25+.75*(1-soft(ring_.dish*7))*keep(.05,px)+.75*.2*(1-keep(.05,px)));w=w*(1-.42*stain);                                   // jars stood here
        if(boards){const double kg=keep(q.b.half*2,px),gap=kg*cover(q.b.gap,.0050,px)+(1-kg)*.0025/q.b.half;w=w*(1-.85*std::min(1.,gap));}
        double streak=0;const double head=nail(g,a,q,&streak);w=mix(w,P{.06,.045,.04},.45*age*use.open*streak);w=mix(w,{.13,.085,.06},head);
        double rough_=.80+.12*grey-.38*greasy;if(use.water>0){const double s=std::min(1.,use.water*(up?1.5:.9));w=P{std::pow(std::max(1e-6,w.x),1+.42*s),std::pow(std::max(1e-6,w.y),1+.42*s),std::pow(std::max(1e-6,w.z),1+.42*s)};rough_=mix({rough_,0,0},{.18,0,0},soft(s*1.4-.4)*(up?1:.5)).x;}
        wall::Look l;l.c=w;l.rough=rough_;l.lost=.006*(1-keep(.01,px));return l;
    }
};
// local, ln: point and normal in the frame the Solid lies in, as Found gives them. id: one number per piece.
inline Surface surface(const Solid& q,P local,P ln,double px,unsigned id,const Weather& w,const Use& use={}){
    const P p0=local-q.c,axes[3]={q.u,q.v,q.w};const double p[3]={p0.dot(q.u),p0.dot(q.v),p0.dot(q.w)},n[3]={ln.dot(q.u),ln.dot(q.v),ln.dot(q.w)},H[3]={q.h.x,q.h.y,q.h.z};px=std::max(px,1e-5);
    Piece_ m;m.id=id;m.px=px;m.age=std::clamp(w.age+.4*(rnd(int(id),102,3)-.5),0.,1.);m.wet=w.wet;m.use=use;m.stone=w.stone;m.bark=q.mat==Bark;m.up=ln.y>.6;
    P eg,ea,eb;double g,a,b;const bool round=q.kind==Cylinder;
    if(round&&H[1]<1.5*H[0]&&H[0]>.10){                              // barrel or table: staves around, boards across the top
        const double R=H[0];if(std::abs(n[1])>.7){eg=q.u;ea=q.w;eb=q.v;g=p[0];a=p[2];b=p[1];m.G=std::sqrt(std::max(1e-6,R*R-a*a));m.A=R;m.B=H[1];m.boards=true;m.wide=.16;m.face=2;}
        else{const double t=std::atan2(p[2],p[0]);eg=q.v;ea=(q.w*std::cos(t)-q.u*std::sin(t));eb=q.u*std::cos(t)+q.w*std::sin(t);g=p[1];a=t*R;b=.012;m.G=H[1];m.A=3.14159265*R;m.B=.012;m.boards=true;m.wide=.11;m.face=2;}
    }else{
        int N=std::abs(n[0])>std::abs(n[1])?0:1;if(std::abs(n[2])>std::abs(n[N]))N=2;int L=1;if(!round){L=0;for(int k=1;k<3;++k)if(H[k]>H[L]*1.001)L=k;}
        const int o1=(L+1)%3,o2=(L+2)%3,wide_=H[o1]>=H[o2]?o1:o2,thin=wide_==o1?o2:o1;const bool bulky=!round&&2*H[thin]>.24;
        if(bulky){int s=(N+1)%3,t=(N+2)%3;if(H[t]*(std::abs(axes[t].y)>.7?.8:1)>H[s]*(std::abs(axes[s].y)>.7?.8:1))std::swap(s,t);eg=axes[s];ea=axes[t];eb=axes[N];g=p[s];a=p[t];b=.010;m.G=H[s];m.A=H[t];m.B=.011;m.face=2;m.box=m.boards=true;m.wide=.125;m.id=id*3u+unsigned(N)*2u+(n[N]>0);}
        else{eg=axes[L];ea=axes[wide_];eb=axes[thin];g=p[L];a=p[wide_];b=p[thin];m.G=H[L];m.A=H[wide_];m.B=H[thin];m.boards=2*m.A>.24;m.wide=.19;m.face=N==L?0:N==wide_?1:2;if(round){m.round=true;m.boards=false;m.face=N==1?0:2;}}
    }
    const wall::Look l=m.look(g,a,b);const double e=std::max(.0004,.5*px);
    P x=eg,y=ea;double dx,dy;if(m.face==0){x=ea;y=eb;dx=(m.height(g,a+e,b)-m.height(g,a-e,b))/(2*e);dy=(m.height(g,a,b+e)-m.height(g,a,b-e))/(2*e);}
    else if(m.face==1){y=eb;dx=(m.height(g+e,a,b)-m.height(g-e,a,b))/(2*e);dy=(m.height(g,a,b+e)-m.height(g,a,b-e))/(2*e);}
    else if(round&&!m.boards){const P s=(eg.cross(ln)).unit();y=s;const double sa=s.dot(ea),sb=s.dot(eb);dx=(m.height(g+e,a,b)-m.height(g-e,a,b))/(2*e);dy=(m.height(g,a+sa*e,b+sb*e)-m.height(g,a-sa*e,b-sb*e))/(2*e);}
    else{dx=(m.height(g+e,a,b)-m.height(g-e,a,b))/(2*e);dy=(m.height(g,a+e,b)-m.height(g,a-e,b))/(2*e);}
    const double lean=std::hypot(dx,dy);if(lean>1.3){dx*=1.3/lean;dy*=1.3/lean;}Surface s;s.flat=ln;s.normal=(ln-x*dx-y*dy).unit();s.colour={std::clamp(l.c.x,.004,.9),std::clamp(l.c.y,.004,.9),std::clamp(l.c.z,.004,.9)};s.rough=std::pow(std::clamp(sq_(sq_(l.rough))+l.lost,1e-5,1.),.25);return s;
}
}
