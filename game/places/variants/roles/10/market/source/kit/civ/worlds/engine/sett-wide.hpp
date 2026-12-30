// sett-wide.hpp   paving for eight points of ONE lane in one call: civ::sett::height (shadow test and relief search) and civ::sett::surface (the looks of a pixel). Included at the end of sett.hpp. Every operation as in find, tread, relief and at, and in their order, in each lane: same answers to the last bit.
// Lanes that lie in the gutter or in a mended strip get their stone from find() itself; leaves and sand come from litter() itself. PERI_CIV_PAVEWIDE=1 switches it on.
#pragma once
#include "civ/worlds/engine/lanes8.hpp"
namespace civ::sett {
inline bool paveWide(){static const bool on=[]{const char* q=std::getenv("PERI_CIV_PAVEWIDE");return q&&*q=='1'&&lanes::able();}();return on;}
CIV_LANES_BEGIN
namespace wide {
using namespace lanes;
struct Edge8 {D8 lo,hi;I8 i;};
PAVE Edge8 cut8(D8 x,double pitch,double jump,I8 row,unsigned k){
    const U8 K=seed(k);const auto edge=[&](I8 n)__attribute__((always_inline)){return (real(n)+jump*(rnd8(n,row,K)-.5))*pitch;};I8 i=whole(down(x/pitch));D8 lo=edge(i),hi=edge(i+1);
    const M8 under=x<lo,over=~under&(x>=hi);if(bits(under|over)){const D8 more=edge(picki(under,i-1,i+2));const D8 a=pick(under,more,pick(over,hi,lo)),b=pick(under,lo,pick(over,more,hi));lo=a;hi=b;i=i+__builtin_convertvector(under,I8)-__builtin_convertvector(over,I8);}
    return {lo,hi,i};
}
struct Stone8 {D8 u,v,w,h,du,dv,gap;I8 i,j;M8 drain,mend;};
inline __attribute__((noinline)) D8 tread8(const Lane& q,D8 s,D8 t){
    const D8 one=all(1.);
    // tread
    D8 walked;if(q.worn>=0)walked=all(q.worn);else{const D8 m=.25*q.half*(noise8(s/5.5,all(3.1),seed(q.seed+18))-.5),x=(t-m)/std::max(.35,.45*q.half),y=-x*x;alignas(64) double a[8];_mm512_store_pd(a,(__m512d)y);for(double& v:a)v=std::exp(v);walked=least(one,q.use*1.2*(D8)_mm512_load_pd(a));}
    return walked;
}
inline __attribute__((noinline)) void find8(const Lane& q,D8 s,D8 t,Stone8& o_){
    const Bond& b=bond(q.kind);const unsigned k=q.seed*7u;
    // findStone, the common case
    double lo=-q.half,hi=q.half;if(q.drain>0)hi-=gutter;else if(q.drain<0)lo+=gutter;
    M8 drain=M8{};if(q.drain>0)drain=t>hi;else if(q.drain<0)drain=t<lo;
    const double d_=b.ds,big=std::clamp((d_-.25)/.13,0.,1.),calm=q.worn>=0?.6:1;
    const D8 bent=s+calm*((.05-.028*big)*(wave8(t,s,1.1,seed(k+4))-.5)+(.42*d_*(1-big)+.034*big)*(wave8(t,s,.62,seed(k+24))-.5));
    const Edge8 c=cut8(bent,b.ds,b.jump,alli(0),k+1);I8 ci=c.i;M8 patched=M8{};
    if(q.worn<0){const int n=int(17/b.ds);const I8 a=whole(down(real(ci)/double(n))),m=ci-a*n,from=whole((D8)_mm512_roundscale_pd((__m512d)((.15+.65*rnd8(a,alli(3),seed(k+40)))*double(n)),_MM_FROUND_TO_ZERO|_MM_FROUND_NO_EXC));
        const D8 M=real(m),F=real(from),G=real(from+strip(b));patched=(rnd8(a,alli(4),seed(k+41))<opened(q))&(M>=F)&(M<G);}
    const D8 shift=b.dt*rnd8(ci,alli(7),seed(k+5));Edge8 a=cut8(t+shift,b.dt,b.jump,ci,k+2);a.lo-=shift;a.hi-=shift;const double least_=.36*b.dt;
    {const M8 left=a.hi<lo+least_,right=~left&(a.lo>hi-least_);if(bits(left|right)){const I8 i=picki(left,a.i+1,picki(right,a.i-1,a.i)),n=picki(left,i+1,i);const D8 e=(real(n)+b.jump*(rnd8(n,ci,seed(k+2))-.5))*b.dt-shift;
        const D8 l=pick(left,a.hi,pick(right,e,a.lo)),h=pick(left,e,pick(right,a.lo,a.hi));a.lo=l;a.hi=h;a.i=i;}}
    a.lo=pick(a.lo<lo+least_,all(lo),a.lo);a.hi=pick(a.hi>hi-least_,all(hi),a.hi);
    D8 cw=c.hi-c.lo,ch=a.hi-a.lo,u=bent-(c.lo+c.hi)/2.,v=t-(a.lo+a.hi)/2.,du=least(bent-c.lo,c.hi-bent),dv=least(t-a.lo,a.hi-t),gap=b.gap*(.6+.8*rnd8(ci,a.i,seed(k+6)));I8 cj=a.i;dv=pick(q.rim<dv,all(std::max(0.,q.rim)),dv);
    M8 mend=M8{};
    if(unsigned odd=bits(drain|patched)){                             // by the rule itself
        alignas(64) double S[8],T[8],f[7][8];alignas(64) long long g[8],m[8];alignas(32) int I[8],J[8];_mm512_store_pd(S,(__m512d)s);_mm512_store_pd(T,(__m512d)t);_mm256_store_si256((__m256i*)I,(__m256i)ci);_mm256_store_si256((__m256i*)J,(__m256i)cj);
        const D8* in[7]={&cw,&ch,&u,&v,&du,&dv,&gap};for(int n=0;n<7;++n)_mm512_store_pd(f[n],(__m512d)*in[n]);for(int l=0;l<8;++l)g[l]=m[l]=0;
        while(odd){const int l=__builtin_ctz(odd);odd&=odd-1;const Stone o=find(q,S[l],T[l]);f[0][l]=o.w;f[1][l]=o.h;f[2][l]=o.u;f[3][l]=o.v;f[4][l]=o.du;f[5][l]=o.dv;f[6][l]=o.gap;I[l]=o.i;J[l]=o.j;g[l]=o.gutter?-1:0;m[l]=o.mended?-1:0;}
        cw=(D8)_mm512_load_pd(f[0]);ch=(D8)_mm512_load_pd(f[1]);u=(D8)_mm512_load_pd(f[2]);v=(D8)_mm512_load_pd(f[3]);du=(D8)_mm512_load_pd(f[4]);dv=(D8)_mm512_load_pd(f[5]);gap=(D8)_mm512_load_pd(f[6]);ci=(I8)_mm256_load_si256((const __m256i*)I);cj=(I8)_mm256_load_si256((const __m256i*)J);
        drain=(M8)_mm512_load_si512(g);mend=(M8)_mm512_load_si512(m);
    }else drain=M8{};
    o_={u,v,cw,ch,du,dv,gap,ci,cj,drain,mend};
}
inline __attribute__((noinline)) D8 heights(const Lane& q,D8 s,D8 t){
    const Bond& b=bond(q.kind);const Bond& small=bond(Mended);const unsigned k=q.seed*7u;const D8 zero=all(0.),one=all(1.),walked=tread8(q,s,t);Stone8 o_;find8(q,s,t,o_);
    const D8 u=o_.u,v=o_.v,cw=o_.w,ch=o_.h,du=o_.du,dv=o_.dv,gap=o_.gap;const I8 ci=o_.i,cj=o_.j;const M8 drain=o_.drain,mend=o_.mend;
    // relief, the height alone
    const double low=sunk(b);M8 there=~M8{};
    if(!(q.town>=1)){const D8 x=size(t)/q.half;there=rnd8(ci,cj,seed(k+12))<clamp01(q.town*1.25-(1-q.town)*(.25+.7*x*x));}
    const auto of=[&](double Bond::*m)__attribute__((always_inline)){return pick(mend,all(small.*m),all(b.*m));};const auto r=[&](unsigned n)__attribute__((always_inline)){return rnd8(ci,cj,seed(k+n));};
    const D8 x1=2.*u/cw,x2=2.*v/ch,tilt=of(&Bond::tilt),tu=tilt*(r(7)-.5)*2.,tv=tilt*(r(8)-.5)*2.,dome=pick(drain,all(.001),of(&Bond::dome)*(1.-.5*walked));
    D8 h=of(&Bond::settle)*(r(9)-.5)-low+tu*u+tv*v-dome*(x1*x1+x2*x2)/2.-.003*walked;h=pick(drain,h-deep*(1.-x2*x2),h);
    {const M8 m=(walked>.02)&~drain;const D8 e=.006*walked*(.3+r(42)),e1=1.-x1*x1,e2=1.-x2*x2;h=pick(m,h-e*e1*e2,h);}
    h+=.0016*(1.-.7*walked)*(wave8(s,t,.035,seed(k+10)+(U8)(ci&3))-.5);
    const bool fs=finestone();const D8 left=1.-.85*walked;const M8 strokes=r(43)<.65;
    if(const unsigned w=bits(strokes&there)){
        D8 x,y;turned(.9*(r(44)-.5)+pick(rnd8(cj,ci,seed(k+45))<.3,all(1.5708),zero),w,x,y);const D8 pitch=.014+.012*r(46),row=(u*x+v*y)/pitch+(fs?.35:2.2)*wave8(s,t,.09,seed(k+47)),line=down(row),f=6.2832*(row-line);const I8 L=whole(line);
        const D8 far=(v*x-u*y)/(.05+.05*rnd8(L,cj,seed(k+55)))+7.*rnd8(L,ci,seed(k+56)),cell=down(far),in=far-cell,hit=rnd8((I8)((U8)L*53u+(U8)whole(cell)),(I8)((U8)ci*31u+(U8)cj),seed(k+48)),patch=clamp01((wave8(s,t,.17,seed(k+57))-.30)*3.2),
            e=(fs?.0007:.0021)*left*patch*pick(hit<.22,zero,.35+.65*hit)*least(one,5.*in*(1.-in));
        const M8 on=strokes&there&(e!=0.);D8 cf,sf;turned(f,bits(on),cf,sf);h=pick(on,h-e*(1.-cf)/2.,h);}
    if(const unsigned w=bits(~strokes&there)){
        if(fs){D8 x,y;turned(6.2832*r(58),w,x,y);const D8 A=u*x+v*y,B=v*x-u*y,much=.4+1.2*r(59);D8 g=h-.0005*left*much*wave8(A,B,.006,seed(k+49));g=g-.0010*left*much*wave8(A,B,.017,seed(k+49));h=pick(~strokes,g,h);}
        else h=pick(~strokes,h-.0024*left*wave8(s,t,.013,seed(k+49)),h);}
    {const M8 m=there&~drain&~mend&(r(50)<.04+.16*q.age);if(const unsigned w=bits(m)){D8 x,y;turned(3.1416*r(51),w,x,y);const D8 e=size(u*x+v*y+.035*(wave8(s,t,.07,seed(k+52))-.5)+.2*ch*(r(53)-.5));h=pick(m&(e<.0022),h-.003*(1.-e/.0022),h);}}
    const D8 lip=of(&Bond::lip)*(.7+.6*walked),R=.6*lip+.004,e=R+gap/2.-du,f=R+gap/2.-dv;D8 d=least(du,dv);d=pick((e>0.)&(f>0.),R+gap/2.-hypot8(e,f),d);
    {const D8 m=most(zero,wave8(s,t,.055,seed(k+54))-.60)/.40,g=(.010+.016*q.age)*pick(drain,zero,all(flush()?.3:1));d=pick(d<.05,d-g*m*m,d);}
    const D8 x=clamp01((d-gap/2.)/lip),rr=rnd8(cj,ci,seed(k+11)),fill=-low-(flush()?.0015+.0025*rr:.008+.006*rr)-pick(drain,deep*(1.-x2*x2),zero),face=1.-(1.-x)*(1.-x);h=fill+(h-fill)*face;
    if(bits(there)!=255)h=pick(there,h,-.006-.010*wave8(s,t,.11,seed(k+30))-low);
    return h;
}
// relief() in full: slopes, crack, corner and what the pixel hides; px: the width of each lane's pixel
struct Relief8 {D8 s,t,lost,crack,corner;};
PAVE D8 drained8(const Lane& q,D8 t,D8 px){if(!q.drain)return all(0.);const D8 x=q.drain>0?t:-t,a=most(x-px/2.,all(q.half-gutter)),b=least(x+px/2.,all(q.half)),whole_=least(x+px/2.,all(q.half))-most(x-px/2.,all(-q.half));return clamp8((b-a)/most(all(1e-6),whole_),0.,1.);}
inline __attribute__((noinline)) void relief8(const Lane& q,const Stone8& o_,D8 s,D8 t,D8 px,D8 walked,M8 there,Relief8& r_){
    const Bond& b=bond(q.kind);const Bond& small=bond(Mended);const unsigned k=q.seed*7u;const D8 zero=all(0.),one=all(1.),u=o_.u,v=o_.v,cw=o_.w,ch=o_.h,du=o_.du,dv=o_.dv,gap=o_.gap;const I8 ci=o_.i,cj=o_.j;const M8 drain=o_.drain,mend=o_.mend;
    const auto of_=[&](double Bond::*m)__attribute__((always_inline)){return pick(mend,all(small.*m),all(b.*m));};const auto r=[&](unsigned n)__attribute__((always_inline)){return rnd8(ci,cj,seed(k+n));};
    const D8 dsk=keep8(b.ds,px),dtk=keep8(b.dt,px),msk=keep8(small.ds,px),mtk=keep8(small.dt,px),ks=least(pick(mend,msk,dsk),pick(mend,mtk,dtk)),kg=keep8(.03,px),kd=keep8(gutter,px),kt=keep8(.016,px),kj=keep8(.05,px);
    const double low=sunk(b);const D8 x1=2.*u/cw,x2=2.*v/ch,tilt=of_(&Bond::tilt),tu=tilt*(r(7)-.5)*2.,tv=tilt*(r(8)-.5)*2.,dome=pick(drain,all(.001),of_(&Bond::dome)*(1.-.5*walked));
    D8 h=of_(&Bond::settle)*(r(9)-.5)-low+tu*u+tv*v-dome*(x1*x1+x2*x2)/2.-.003*walked,hs=(tu-2.*dome*x1/cw)*ks,ht=(tv-2.*dome*x2/ch)*ks;h=pick(drain,h-deep*(1.-x2*x2),h);ht=pick(drain,ht+4*deep*x2/ch*kd,ht);
    {const M8 m=(walked>.02)&~drain;const D8 e=.006*walked*(.3+r(42)),e1=1.-x1*x1,e2=1.-x2*x2;h=pick(m,h-e*e1*e2,h);hs=pick(m,hs+4.*e*x1/cw*e2*ks,hs);ht=pick(m,ht+4.*e*x2/ch*e1*ks,ht);}
    {const M8 m=kg>0.;if(bits(m)){const D8 e=.0016*(1.-.7*walked);const Wave8 n=waves8(s,t,.035,seed(k+10)+(U8)(ci&3));h=pick(m,h+e*(n.h-.5),h);hs=pick(m,hs+e*n.s*kg,hs);ht=pick(m,ht+e*n.t*kg,ht);}}
    const bool fs=finestone();const double much_=fs?.35:2.2;const M8 tooled_=there&(kt>0.);const D8 left=1.-.85*walked;const M8 strokes=r(43)<.65;
    if(const unsigned w=bits(strokes&tooled_)){
        D8 x,y;turned(.9*(r(44)-.5)+pick(rnd8(cj,ci,seed(k+45))<.3,all(1.5708),zero),w,x,y);const D8 pitch=.014+.012*r(46);const Wave8 n=waves8(s,t,.09,seed(k+47));const D8 row=(u*x+v*y)/pitch+much_*n.h,line=down(row),f=6.2832*(row-line);const I8 L=whole(line);
        const D8 far=(v*x-u*y)/(.05+.05*rnd8(L,cj,seed(k+55)))+7.*rnd8(L,ci,seed(k+56)),cell=down(far),in=far-cell,hit=rnd8((I8)((U8)L*53u+(U8)whole(cell)),(I8)((U8)ci*31u+(U8)cj),seed(k+48)),patch=clamp01((wave8(s,t,.17,seed(k+57))-.30)*3.2),
            e=(fs?.0007:.0021)*left*patch*pick(hit<.22,zero,.35+.65*hit)*least(one,5.*in*(1.-in));
        const M8 m=strokes&tooled_;D8 cf,sf;turned(f,w,cf,sf);h=pick(m,h-e*(1.-cf)/2.,h);const D8 g=-e*3.1416*sf*kt;hs=pick(m,hs+g*(x/pitch+much_*n.s),hs);ht=pick(m,ht+g*(y/pitch+much_*n.t),ht);}
    if(const unsigned w=bits(~strokes&tooled_)){const M8 m=~strokes&tooled_;
        if(fs){D8 x,y;turned(6.2832*r(58),w,x,y);const D8 A=u*x+v*y,B=v*x-u*y,much=.4+1.2*r(59);
            for(const double size_:{.006,.017}){const D8 kp=keep8(size_,px);const M8 m2=m&(kp>0.);if(!bits(m2))continue;const D8 e=(size_<.01?.0005:.0010)*left*much;const Wave8 n=waves8(A,B,size_,seed(k+49));h=pick(m2,h-e*n.h,h);hs=pick(m2,hs-e*kp*(n.s*x-n.t*y),hs);ht=pick(m2,ht-e*kp*(n.s*y+n.t*x),ht);}}
        else{const D8 e=.0024*left;const Wave8 n=waves8(s,t,.013,seed(k+49));h=pick(m,h-e*n.h,h);hs=pick(m,hs-e*n.s*kt,hs);ht=pick(m,ht-e*n.t*kt,ht);}}
    r_.crack=zero;{const M8 m=there&~drain&~mend&(r(50)<.04+.16*q.age);if(const unsigned w=bits(m)){D8 x,y;turned(3.1416*r(51),w,x,y);const D8 e=u*x+v*y+.035*(wave8(s,t,.07,seed(k+52))-.5)+.2*ch*(r(53)-.5),A=most(e-px/2.,all(-.0011)),Z=least(e+px/2.,all(.0011)),E=size(e);r_.crack=pick(m,most(zero,Z-A)/px,zero);h=pick(m&(px<.003)&(E<.0022),h-.003*(1.-E/.0022),h);}}
    const D8 lip=of_(&Bond::lip)*(.7+.6*walked),R=.6*lip+.004,e=R+gap/2.-du,f=R+gap/2.-dv,toS=pick(u>0.,all(-1.),one),toT=pick(v>0.,all(-1.),one);const M8 along=du<dv;D8 d=least(du,dv),ns=pick(along,toS,zero),nt=pick(along,zero,toT);r_.corner=zero;
    {const M8 m=(e>0.)&(f>0.);if(bits(m)){const D8 l=hypot8(e,f);d=pick(m,R+gap/2.-l,d);ns=pick(m,e/l*toS,ns);nt=pick(m,f/l*toT,nt);r_.corner=pick(m&(l>R),keep8(.02,px),zero);}}
    {const M8 m=d<.05;if(bits(m)){const Wave8 n=waves8(s,t,.055,seed(k+54));const D8 g=most(zero,n.h-.60)/.40,c=(.010+.016*q.age)*pick(drain,zero,all(flush()?.3:1));d=pick(m,d-c*g*g,d);ns=pick(m,ns-2.*c*g/.40*n.s,ns);nt=pick(m,nt-2.*c*g/.40*n.t,nt);}}
    const D8 x=clamp01((d-gap/2.)/lip),rr=rnd8(cj,ci,seed(k+11)),fill=-low-(flush()?.0015+.0025*rr:.008+.006*rr)-pick(drain,deep*(1.-x2*x2),zero),face=1.-(1.-x)*(1.-x);
    r_.s=hs*face;r_.t=ht*face;{const M8 m=(x<1.)&(x>0.)&(kj>0.);const D8 g=least(all(flush()?.8:1.35),(h-fill)*2.*(1.-x)/lip)*kj;r_.s=pick(m,r_.s+g*ns,r_.s);r_.t=pick(m,r_.t+g*nt,r_.t);}
    const Fit& F=fit(q.kind);const Fit& M=fit(Mended);r_.lost=pick(mend,all(M.joint),all(F.joint))*(1.-kj*kj)+pick(mend,all(M.stone),all(F.stone))*(1.-ks*ks)+grainy*(1.-kg*kg)+tooled*(1.-kt*kt)+hollow*(1.-kd*kd)*drained8(q,t,px);
    if(bits(there)!=255){const Wave8 n=waves8(s,t,.11,seed(k+30));r_.s=pick(there,r_.s,-.010*n.s*ks);r_.t=pick(there,r_.t,-.010*n.t*ks);r_.lost=pick(there,r_.lost,zero);r_.crack=pick(there,r_.crack,zero);r_.corner=pick(there,r_.corner,zero);}
}
PAVE D8 inside8(D8 d,D8 gap,D8 px){const D8 a=most(d-px/2.,-gap/2.),b=least(d+px/2.,gap/2.);return most(all(0.),b-a)/px;}
PAVE D8 fine8(const Stone8& c,D8 px,unsigned k){
    D8 X,Y;turned(6.2832*rnd8(c.i,c.j,seed(k+1)),255,X,Y);const D8 A=c.u*X+c.v*Y,B=c.v*X-c.u*Y,much=.5+rnd8(c.i,c.j,seed(k+2)),zero=all(0.);D8 sum=zero;
    for(int e=0;e<3;++e){const double size_=e==0?.0017:e==1?.0039:.0083;const D8 on=keep8(size_,px);if(!bits(on>0.))continue;
        const D8 x=A/size_-.5,y=B/size_-.5;const I8 I=whole(down(x)),J=whole(down(y));const U8 n=k+7u+unsigned(e)*31u+(U8)(c.i&7)*5u;D8 best=all(1e9),g=all(.5);
        for(int m=0;m<4;++m){const I8 i=I+(m&1),j=J+(m>>1);const D8 p=x-real(i)+.5-(.18+.64*rnd8(i,j,n+7u)),q=y-real(j)+.5-(.18+.64*rnd8(i,j,n+8u)),d=p*p+q*q;const M8 less=d<best;best=pick(less,d,best);g=pick(less,rnd8(i,j,n),g);}
        sum=pick(on>0.,sum+on*(e==0?.17:e==1?.13:.07)*pick(g<.2,all(-1.),pick(g>.8,all(1.),zero)),sum);}
    return sum*much;}
PAVE D8 grains8(D8 s,D8 t,D8 px,U8 k){D8 sum=all(0.);for(const double size_:{.0042,.011}){const D8 on=keep8(size_,px);if(!bits(on>0.))continue;const D8 y=t/size_,fy=down(y),g=rnd8(whole(down(s/size_+.35*(y-fy))),whole(fy),k+unsigned(size_*1e4));sum=pick(on>0.,sum+on*pick(g<.14,all(-.30),pick(g>.86,all(.30),all(0.))),sum);}return sum;}
inline bool alike(const Lane& a,const Lane& b){return a.half==b.half&&a.seed==b.seed&&a.kind==b.kind&&a.drain==b.drain&&a.use==b.use&&a.shade==b.shade&&a.town==b.town&&a.age==b.age&&a.rim==b.rim&&a.worn==b.worn&&a.earth.x==b.earth.x&&a.earth.y==b.earth.y&&a.earth.z==b.earth.z;}      // may share a call
// surface(): n points of one lane on the upper face of q; local, px: one each. The caller has looked that the face is the upper one.
inline __attribute__((noinline)) void surfaces(const Solid& q,const P* local,P ln,const double* wide_,int n,const Weather& w,const Lane& lane,Surface* out){
    alignas(64) double S[8],T[8],W[8];for(int l=0;l<8;++l){const P& p=local[l<n?l:0];S[l]=p.dot(q.u);T[l]=(p-q.c).dot(q.w);W[l]=std::max(wide_[l<n?l:0],1e-5);}
    const Bond& b=bond(lane.kind);const Bond& small=bond(Mended);const unsigned k=lane.seed*7u;const double from=std::max(.375,.76*b.ds);bool near=true;for(int l=0;l<n;++l)near&=W[l]<from;
    if(!near){for(int l=0;l<n;++l)out[l]=surface(q,local[l],ln,wide_[l],0,w,lane);return;}      // finer than nothing any more: no stone is looked for there
    const D8 s=(D8)_mm512_load_pd(S),t=(D8)_mm512_load_pd(T),px=(D8)_mm512_load_pd(W),zero=all(0.),one=all(1.),walked=tread8(lane,s,t);Stone8 c;find8(lane,s,t,c);const auto r=[&](unsigned n)__attribute__((always_inline)){return rnd8(c.i,c.j,seed(k+n));};
    const D8 ks=least(pick(c.mend,keep8(small.ds,px),keep8(b.ds,px)),pick(c.mend,keep8(small.dt,px),keep8(b.dt,px)));D8 p=one;M8 there=~M8{};if(!(lane.town>=1)){const D8 x=size(t)/lane.half;p=clamp01(lane.town*1.25-(1-lane.town)*(.25+.7*x*x));there=(p>=1.)|(r(12)<p);}
    Relief8 rel;relief8(lane,c,s,t,px,walked,there,rel);
    const D8 a=ks*pick(there,one,zero)+(1.-ks)*p;const P stone=mix(w.stone,{.255,.250,.235},.55),newer=mix(w.stone,{.40,.385,.35},.5);const double fresh=.05+.04*w.age;const D8 swap=ks*pick(r(13)<fresh,one,zero)+(1.-ks)*fresh,r1=(r(14)-.5)*ks,r2=(r(15)-.5)*ks;
    P8 body=mix8(of(stone),of(newer),swap)*(1.+.42*r1);body={body.x*(1.+.12*r2),body.y,body.z*(1.-.15*r2)};
    body=body*(1.+.09*(wave8(s,t,.045,seed(k+16)+(U8)(c.j&3))-.5)*keep8(.045,px)+.22*(noise8(s/1.3,t/.9,seed(k+20))-.5)*keep8(1.3,px)+(finestone()?fine8(c,px,k+90):grains8(s,t,px,seed(k+90)+(U8)(c.i&3))));
    const D8 kp=keep8(.55,px),over=kp*pick(c.mend,one,zero)+(1.-kp)*mendedShare(lane);const auto open=[](const Bond& b){return 1-(1-b.gap/b.ds)*(1-b.gap/b.dt);};const D8 faJoint=open(b)+(open(small)-open(b))*over,faCreep=creeping(b)+(creeping(small)-creeping(b))*over;
    const D8 wet=drained8(lane,t,px),side=1.-walked,damp=clamp8((.25+.55*lane.shade+wet*.25)*(1.-.8*walked),0.,.8),moss=nature::grown()*damp*(1.+.5*(noise8(s/.5,t/.5,seed(k+21))-.5)*keep8(.5,px));
    body=body*(.92+.22*walked)*(1.-.18*side*(1.+.5*wet))*(1.-.12*over);
    const D8 k2=keep8(.02,px),rim=keep8(2*creep,px);const P8 soil=of(lane.earth)*(.72+.36*(wave8(s,t,.02,seed(k+22))*k2+.5*(1.-k2)));const P green{.070,.095,.030};D8 edge=zero;
    if(const unsigned m=bits(rim>0.))edge=pick(rim>0.,each(-most(zero,least(c.du-c.gap/2.,c.dv-c.gap/2.))/creep,m,[](double x){return std::exp(x);}),zero);
    body=mix8(body,of(green*1.3),least(all(.75),(.14+rim*edge+(1.-rim)*faCreep)*moss*side));
    const D8 mean=wet*.04+(1.-wet)*faJoint,line=most(1.-(1.-inside8(c.du,c.gap,px))*(1.-inside8(c.dv,c.gap,px)),rel.corner);body=body*(1.-.55*rel.crack);
    const D8 joint=ks*line+(1.-ks)*mean,k3=keep8(.3,px);const P8 fill=mix8(soil,of(green),moss),bare=of(lane.earth)*(1.+.25*walked)*(.9+.2*(noise8(s/.3,t/.3,seed(k+23))*k3+.5*(1.-k3))),colour=mix8(bare,mix8(body,fill,joint),a);
    const D8 rough=.93+(pick(c.mend,all(small.rough),all(b.rough))-pick(c.mend,all(small.polish),all(b.polish))*walked-.93)*(1.-joint)*a,lost=rel.lost*a,z=rough*rough;
    D8 A=-rel.s,B=-rel.t;const D8 lean=hypot8(A,B);{const M8 m=lean>1.4;A=pick(m,A*(1.4/lean),A);B=pick(m,B*(1.4/lean),B);}
    const D8 nx=q.v.x+q.u.x*A+q.w.x*B,ny=q.v.y+q.u.y*A+q.w.y*B,nz=q.v.z+q.u.z*A+q.w.z*B,one_=1./most(all(1e-18),(D8)_mm512_sqrt_pd((__m512d)(nx*nx+ny*ny+nz*nz)));const D8 deep_=clamp8(z*z+lost,1e-5,1.);
    alignas(64) double o[9][8];const D8 res[9]={colour.x,colour.y,colour.z,nx*one_,ny*one_,nz*one_,deep_,walked,s};for(int i=0;i<9;++i)_mm512_store_pd(o[i],(__m512d)res[i]);
    for(int l=0;l<n;++l){Surface f;f.flat=ln;f.colour=strewn({o[0][l],o[1][l],o[2][l]},litter(lane,S[l],T[l],W[l],o[7][l]),lane.earth);f.normal={o[3][l],o[4][l],o[5][l]};f.rough=std::pow(o[6][l],.25);f.metal=0;out[l]=f;}
}
}
// lit(): the point itself and all six towards the sun at once; then the same walk over them.
inline __attribute__((noinline)) double litWide(const Lane& q,double s,double t,double as,double at_,double up,double px){
    const double side=std::hypot(as,at_);if(up<=0)return 1;if(side<1e-6)return 1;const double fade=keep(.05,px),lost=1-std::exp(-fit(q.kind).shade*side/up);if(fade<=0)return 1-lost;
    const double far=std::min(.25,.032*side/up);alignas(64) double S[8],T[8],H[8],D[6];S[0]=S[7]=s;T[0]=T[7]=t;for(int i=0;i<6;++i){const double x=(i+.6)/6,d=far*x*x+std::max(.0008,px*.5);D[i]=d;S[i+1]=s+as/side*d;T[i+1]=t+at_/side*d;}
    _mm512_store_pd(H,(__m512d)wide::heights(q,(wide::D8)_mm512_load_pd(S),(wide::D8)_mm512_load_pd(T)));
    const double h0=H[0];const double top=highest(bond(q.kind))-h0;double free=1;
    for(int i=0;i<6&&free>0;++i){const double d=D[i],blur=.0003+.01*d+.25*px;if(d*up/side>=top)break;const double rise=H[i+1]-h0-d*up/side;free=std::min(free,std::clamp(1-rise/blur,0.,1.));}
    return 1-fade*(1-free)-(1-fade)*lost;
}
// sink(): the start and seven steps at once, the last three only if the ray is still above the stones.
inline __attribute__((noinline)) bool sinkWide(const Lane& q,double& s,double& t,double ds,double dt,double dh,double px,double s0,double s1){
    const double k=(1-std::clamp((px-.0012)/.0024,0.,1.))*std::clamp((-dh-.05)/.05,0.,1.);if(k<=0)return false;const auto room=[](double x,double d,double lo,double hi){return d>1e-9?(hi-x)/d:d<-1e-9?(lo-x)/d:1e9;};
    const double run=std::min({.16,.080/-dh,room(t,dt,-q.half,q.half),room(s,ds,s0,s1)});constexpr int n=10;if(run<=0)return false;
    alignas(64) double S[16],T[16],H[16];S[0]=s;T[0]=t;for(int i=1;i<16;++i){const double l=run*std::min(i,n)/n;S[i]=s+ds*l;T[i]=t+dt*l;}
    const auto ask=[&](int i){_mm512_store_pd(H+i,(__m512d)wide::heights(q,(wide::D8)_mm512_load_pd(S+i),(wide::D8)_mm512_load_pd(T+i)));};ask(0);
    double a=0,ga=-H[0]*k;if(ga<=0)return false;
    for(int i=1;i<=n;++i){if(i==8)ask(8);const double l=run*i/n,g=l*dh-k*H[i];if(g<=0){const double z=a+(l-a)*ga/(ga-g);s+=ds*z;t+=dt*z;return true;}a=l;ga=g;}
    s+=ds*a;t+=dt*a;return true;
}
CIV_LANES_END
}
