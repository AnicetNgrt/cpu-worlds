#pragma once
// Cloths of a craft: sheets that hang in folds within a box. The surface is a height over the box's flat side; a ray is looked at every few centimetres
// for the place where it changes sides. Eight places at once in f32; only where that is too close to tell, and for the place itself, f64.
// The places asked depend on the ray and the box alone, not on what else the ray has met by then.
#include <immintrin.h>
#include <algorithm>
#include <cmath>
#include "solid.hpp"
namespace craft {
using civ::P;
struct Cloth {
    typedef __m256 F;
    static F all(double x){return _mm256_set1_ps(float(x));}
    static F mul(F a,F b){return _mm256_mul_ps(a,b);} static F add(F a,F b){return _mm256_add_ps(a,b);} static F sub(F a,F b){return _mm256_sub_ps(a,b);}
    static F line(double o,double d,F s){return _mm256_fmadd_ps(all(d),s,all(o));}
    static F sine(F x){
        const F n=_mm256_round_ps(mul(x,all(.318309886183790672)),_MM_FROUND_TO_NEAREST_INT|_MM_FROUND_NO_EXC),r=_mm256_fnmadd_ps(n,_mm256_set1_ps(-8.74227766e-8f),_mm256_fnmadd_ps(n,_mm256_set1_ps(3.14159274f),x)),q=mul(r,r);
        F s=all(2.7557319223985893e-6);for(const double c:{-1.9841269841269841e-4,8.3333333333333333e-3,-1.6666666666666666e-1})s=_mm256_fmadd_ps(s,q,all(c));
        return _mm256_xor_ps(_mm256_fmadd_ps(mul(r,q),s,r),_mm256_castsi256_ps(_mm256_slli_epi32(_mm256_cvtps_epi32(n),31)));}
    // The first crossing on the way from a to b that take(s) agrees to, not beyond `to`. near(s): eight rough distances to the surface at a+s; at(s): the exact one.
    template<class Near,class At,class Take> static bool crossing(double a,double b,double to,int n,const Near& near,const At& at,const Take& take){
        const double h=(b-a)/n;const F steps=_mm256_setr_ps(1,2,3,4,5,6,7,8);
        const auto below=[&](F s,double from,double step){const F f=near(s);int m=_mm256_movemask_ps(f);int close=_mm256_movemask_ps(_mm256_cmp_ps(_mm256_andnot_ps(_mm256_set1_ps(-0.f),f),_mm256_set1_ps(1e-4f),_CMP_LT_OQ));for(;close;close&=close-1){const int k=__builtin_ctz(close);m=m&~(1<<k)|(at(a+from+step*(k+1))<0)<<k;}return m;};
        int last=at(a)<0;
        for(int i=0;i<n&&a+h*i<to;i+=8){
            const int m=below(_mm256_fmadd_ps(steps,all(h),all(h*i)),h*i,h);int turn=(m^(m<<1|last))&255;last=m>>7&1;if(n-i<8)turn&=(1<<(n-i))-1;
            for(;turn;turn&=turn-1){const int k=__builtin_ctz(turn);double lo=h*(i+k),step=h/9;const int side=m>>k&1?0:255,x=(below(_mm256_fmadd_ps(steps,all(step),all(lo)),lo,step)^side)&255,j=x?__builtin_ctz(x):8;      // the side it was on: 0 above, all below
                lo+=step*j;double hi=lo+step,u=at(a+lo),v=at(a+hi),s=lo;if((u<0)!=(v<0))for(int turn=0,kept=0;turn<12;++turn){s=(lo*v-hi*u)/(v-u);const double w=at(a+s);if(std::abs(w)<1e-8||hi-lo<1e-8)break;if((w<0)==(v<0)){hi=s;v=w;if(kept==1)u*=.5;kept=1;}else{lo=s;u=w;if(kept==2)v*=.5;kept=2;}}
                if(take(a+s))return true;}}
        return false;}
    // q: half sizes of the box; a, b, c, d: chances of this cloth's own. to: nothing beyond counts. shade: nobody reads the normal.
    static bool within(const double (&e)[3],const double (&d)[3],const double (&h)[3],double& a,double& b){for(int k=0;k<3;++k){const double i=1/(std::abs(d[k])<1e-14?1e-14:d[k]),lo=(-h[k]-e[k])*i,hi=(h[k]-e[k])*i;a=std::max(a,std::min(lo,hi));b=std::min(b,std::max(lo,hi));}return a<b;}
    // Stretched between two beams: hangs in a bow along z, soft folds between its eyelets.
    template<class Hash> static bool awning(P h,double seed,const Hash& hash,P p,P v,double from,double to,bool shade,double& t,P& ln){
        const double hx=h.x,hz=h.z,S=2*(h.y-.05),a1=6.283*hash(seed,6),k=2*M_PI/(.8+.5*hash(seed,7));double a=from,b=1e30;if(!within({p.x,p.y,p.z},{v.x,v.y,v.z},{hx,h.y,hz},a,b)||a>=to)return false;
        const auto lie=[&](double x,double z){const double t=z/hz,u=x/hx;return h.y-.025-S*(1-t*t)-.022*(1-u*u)+.013*std::sin(k*x+a1+.35*z)*(.35+.65*t*t)+.006*std::sin(1.9*k*x-a1+.6*z);};
        const auto at=[&](double s){return p.y+v.y*s-lie(p.x+v.x*s,p.z+v.z*s);};const int n=int(std::clamp(std::ceil(std::hypot(v.x,v.z)*(b-a)/.09),2.,48.));const P o=p+v*a;
        const auto near=[&](F s){const F x=line(o.x,v.x,s),z=line(o.z,v.z,s),T=mul(z,all(1/hz)),U=mul(x,all(1/hx)),TT=mul(T,T),kx=mul(all(k),x),one=all(1);
            const F rest=sub(line(o.y-(h.y-.025),v.y,s),sub(mul(all(-S),sub(one,TT)),mul(all(.022),sub(one,mul(U,U)))));if(_mm256_movemask_ps(_mm256_cmp_ps(_mm256_andnot_ps(_mm256_set1_ps(-0.f),rest),all(.0195),_CMP_GT_OQ))==255)return rest;      // the folds are at most .019 deep
            return sub(rest,add(mul(mul(all(.013),sine(add(add(kx,all(a1)),mul(all(.35),z)))),add(all(.35),mul(all(.65),TT))),mul(all(.006),sine(add(sub(mul(all(1.9),kx),all(a1)),mul(all(.6),z))))));};
        return crossing(a,b,to,n,near,at,[&](double s){const double x=p.x+v.x*s,z=p.z+v.z*s;if(!(s>from+1e-4&&s<to&&std::abs(x)<hx-.01-.012*std::sin(2.6*z+a1)&&std::abs(z)<hz-.004))return false;t=s;if(shade){ln={0,1,0};return true;}
            const double w=.004;ln=P{-(lie(x+w,z)-lie(x-w,z))/(2*w),1,-(lie(x,z+w)-lie(x,z-w))/(2*w)}.unit();if(ln.dot(v)>0)ln=ln*-1.;return true;});}
    // Hung from a line: the sheet z = fold(x, d), x across, d down from the line.
    template<class Hash> static bool hung(P h,double seed,const Hash& hash,P p,P v,double from,double to,bool shade,double& t,P& ln){
        const bool X=h.x<h.z;const double w=X?h.z:h.x,m=X?h.x:h.z,x0=X?p.z:p.x,dx=X?v.z:v.x,z0=X?p.x:p.z,dz=X?v.x:v.z;double A=from,B=1e30;if(!within({x0,p.y,z0},{dx,v.y,dz},{w,h.y,m},A,B)||A>=to)return false;
        const double L=2*h.y,k1=2*M_PI/(.20+.12*hash(seed,1)),k2=2*M_PI/(.43+.25*hash(seed,2)),a=6.283*hash(seed,3),b=6.283*hash(seed,4),c=6.283*hash(seed,5);
        const auto fold=[&](double x,double d){const double g=.22+.78*std::min(1.,d/.55),e=.9*d+.35*std::sin(2.3*x+c);return .97*m*(.30*std::sin(1.7*x+1.3*d+c)*std::min(1.,d/.4)+g*(.38*std::sin(k1*x+a+e)+.32*std::sin(k2*x+b-1.3*e)));};
        const auto in=[&](double x,double d){const double u=(x+w)/(2*w);if(u<0||u>1)return false;const double p=std::sin(M_PI*u*std::max(1.,std::round(2*w/.45)));return d>.045*p*p&&d<L-.022-.013*std::sin(5*x+a)-.008*std::sin(13*x+b)&&std::abs(x)<w-.012-.010*std::sin(6*d+c);};
        const auto at=[&](double s){return z0+dz*s-fold(x0+dx*s,h.y-p.y-v.y*s);};const int n=int(std::clamp(std::ceil(std::hypot(dx,v.y)*(B-A)/.028),3.,72.));
        const double X0=x0+dx*A,D0=h.y-p.y-v.y*A,Z0=z0+dz*A;const auto near=[&](F s){const F x=line(X0,dx,s),d=line(D0,-v.y,s),one=all(1),G=add(all(.22),mul(all(.78),_mm256_min_ps(one,mul(d,all(1/.55))))),E=add(mul(all(.9),d),mul(all(.35),sine(line(c,2.3,x))));
            const F low=mul(mul(all(.30),sine(add(add(mul(all(1.7),x),mul(all(1.3),d)),all(c)))),_mm256_min_ps(one,mul(d,all(2.5)))),fine=mul(all(.38),sine(add(line(a,k1,x),E))),wide=mul(all(.32),sine(sub(line(b,k2,x),mul(all(1.3),E))));
            return sub(line(Z0,dz,s),mul(all(.97*m),add(low,mul(G,add(fine,wide)))));};
        return crossing(A,B,to,n,near,at,[&](double s){const double x=x0+dx*s,y=h.y-p.y-v.y*s;if(!(s>from+1e-4&&s<to&&in(x,y)))return false;t=s;if(shade){ln={0,1,0};return true;}
            const double w=.002,fx=(fold(x+w,y)-fold(x-w,y))/(2*w),fd=(fold(x,y+w)-fold(x,y-w))/(2*w);ln=(X?P{1,fd,-fx}:P{-fx,fd,1}).unit();if(ln.dot(v)>0)ln=ln*-1.;return true;});}
};
}
