// wall-four.hpp   the four heights round one look at a wall (a+e, a-e, b+e, b-e) in ONE call, four lanes of 256 bit. wall::surface() needs them for the slope; kind, pixel width and causes are the same for all four, only the place differs.
// Every function does the same operations in the same order as its plain twin in wall.hpp and skin.hpp, so each lane gives the same number to the last bit. Library functions are asked lane by lane; hypot is the C library's own sequence (as in lanes8.hpp).
// Included by wall.hpp behind struct Wall, inside civ::wall. Plaster, bricks and stones; heights() says false for everything else, for curved stone and by the water: the plain functions go on then.
// Switch: PERI_CIV_WALLFOUR=1. Needs AVX2 only, which every build has.
namespace four {
inline bool on(){static const bool v=[]{const char* e=std::getenv("PERI_CIV_WALLFOUR");return e&&*e=='1';}();return v;}
#ifdef __AVX2__
typedef double D4 __attribute__((vector_size(32)));typedef long long M4 __attribute__((vector_size(32)));typedef int I4 __attribute__((vector_size(16)));typedef unsigned U4 __attribute__((vector_size(16)));
#define FOUR inline __attribute__((always_inline))
FOUR D4 all(double v){return D4{v,v,v,v};}
FOUR U4 seed(unsigned k){return U4{k,k,k,k};}
FOUR D4 pick(M4 m,D4 a,D4 b){return m?a:b;}
FOUR int bits(M4 m){return _mm256_movemask_pd((__m256d)m);}
FOUR D4 most(D4 a,D4 b){return pick(a<b,b,a);}                          // std::max(a,b)
FOUR D4 least(D4 a,D4 b){return pick(b<a,b,a);}                         // std::min(a,b)
FOUR D4 size(D4 v){return (D4)_mm256_andnot_pd(_mm256_set1_pd(-0.),(__m256d)v);}
FOUR D4 root(D4 v){return (D4)_mm256_sqrt_pd((__m256d)v);}
FOUR D4 down(D4 v){return (D4)_mm256_floor_pd((__m256d)v);}
FOUR I4 whole(D4 v){return (I4)_mm256_cvttpd_epi32((__m256d)v);}
FOUR D4 real(I4 v){return (D4)_mm256_cvtepi32_pd((__m128i)v);}
FOUR D4 clamp01(D4 v){const D4 z=all(0.),o=all(1.);return pick(v<z,z,pick(o<v,o,v));}
FOUR D4 soft4(D4 x){x=clamp01(x);return x*x*(3.-2.*x);}
FOUR I4 step(I4 v,M4 m){return v+(I4)_mm256_castsi256_si128(_mm256_permutevar8x32_epi32((__m256i)m,_mm256_setr_epi32(0,2,4,6,0,2,4,6)));}      // one less where m
FOUR I4 step1(I4 v,M4 m){return v-(I4)_mm256_castsi256_si128(_mm256_permutevar8x32_epi32((__m256i)m,_mm256_setr_epi32(0,2,4,6,0,2,4,6)));}     // one more where m
FOUR D4 rnd4(U4 a,U4 b,U4 c){U4 h=a*0x9e3779b1u^b*0x85ebca6bu^c*0xc2b2ae35u;h^=h>>15;h*=0x2c1b3c6du;h^=h>>12;h*=0x297a2d39u;h^=h>>15;
    const __m256d big=_mm256_set1_pd(0x1p52);return (D4)_mm256_sub_pd(_mm256_or_pd(_mm256_castsi256_pd(_mm256_cvtepu32_epi64((__m128i)h)),big),big)/4294967296.;}      // the whole number becomes a double exactly
FOUR D4 rnd4(I4 a,I4 b,unsigned c){return rnd4((U4)a,(U4)b,seed(c));}
FOUR D4 noise4(D4 x,D4 y,U4 k){const D4 fx=down(x),fy=down(y);const U4 i=(U4)whole(fx),j=(U4)whole(fy);const D4 u=soft4(x-fx),v=soft4(y-fy);return (rnd4(i,j,k)*(1.-u)+rnd4(i+1u,j,k)*u)*(1.-v)+(rnd4(i,j+1u,k)*(1.-u)+rnd4(i+1u,j+1u,k)*u)*v;}
FOUR D4 noise4(D4 x,D4 y,unsigned k){return noise4(x,y,seed(k));}
inline D4 grain4(D4 a,D4 b,double size_,int n,double px,U4 k){D4 s=all(0.);double w=.5;for(int i=0;i<n;++i){const double f=keep(size_,px);if(f<=0)break;s+=w*f*(noise4(a/size_,b/size_,k+unsigned(i))-.5);size_*=.47;w*=.62;}return s;}
FOUR D4 cloud4(D4 a,D4 b,double sa,double sb,double more,unsigned k){return noise4(a/sa+more,b/sb,k);}
FOUR D4 hypot4(D4 x,D4 y){x=size(x);y=size(y);const M4 turn=x<y;const D4 ax=pick(turn,y,x),ay=pick(turn,x,y);D4 h=root(ax*ax+ay*ay);const M4 near=h<=2.*ay;
    const D4 p=h-ay,q=h-ax,t1=pick(near,ax*(2.*p-ax),2.*q*(ax-2.*ay)),t2=pick(near,(p-2.*(ax-ay))*p,(4.*q-ay)*ay+q*q);h-=(t1+t2)/(2.*h);return pick(ay<=ax*0x1p-54,ax+ay,h);}
FOUR D4 exp4(D4 v,int want){for(;want;want&=want-1){const int l=__builtin_ctz(want);v[l]=std::exp(v[l]);}return v;}
FOUR void turned(D4 angle,D4& c,D4& s){for(int l=0;l<4;++l){int m=0;while(m<l&&angle[m]!=angle[l])++m;if(m<l){c[l]=c[m];s[l]=s[m];}else{double x,y;::sincos(angle[l],&y,&x);c[l]=x;s[l]=y;}}}      // most often all four lie on one stone
struct Piece4 {I4 i,j;D4 u,w,du,dv;};
FOUR Piece4 course4(D4 x,D4 y,double W,double H,double vary,double bond,unsigned k){
    Piece4 p;const double swing=vary*.8;const I4 seven={7,7,7,7},row={31,31,31,31};const auto line=[&](I4 j)__attribute__((always_inline)){return (real(j)+swing*(rnd4(j,row,k)-.5))*H;};
    p.j=whole(down(y/H));{const M4 less=y<line(p.j),more=~less&(y>=line(p.j+1));p.j=step1(step(p.j,less),more);}
    const D4 y0=line(p.j),y1=line(p.j+1),at=x/W-bond*real(p.j)-(vary>0?rnd4(p.j,seven,k):all(0.));const auto post=[&](I4 i)__attribute__((always_inline)){return real(i)+swing*(rnd4(i,p.j,k+1)-.5);};
    p.i=whole(down(at));{const M4 less=at<post(p.i),more=~less&(at>=post(p.i+1));p.i=step1(step(p.i,less),more);}
    const D4 x0=post(p.i),x1=post(p.i+1),h=y1-y0,v=y-y0;p.w=(x1-x0)*W;p.u=(at-x0)*W;p.du=pick(p.u<p.w/2.,p.u,p.u-p.w);p.dv=pick(v<h/2.,v,v-h);return p;
}
struct Mark4 {D4 in,dish;};
inline Mark4 mark4(D4 a,D4 b,double W,double H,double odds,double r0,double r1,double rag,double px,unsigned k){
    Mark4 m;const double seen=keep(2*r1,px),mid=(r0+r1)/2,mean=odds*3.1416*(mid*mid+(r1-r0)*(r1-r0)/12)*.8/(W*H);m.in=all((1-seen)*mean);m.dish=all(0.);if(seen<=0)return m;
    const I4 i=whole(down(a/W)),j=whole(down(b/H));const M4 there=rnd4(i,j,k)<odds;if(!bits(there))return m;
    const D4 r=r0+(r1-r0)*rnd4(i,j,k+1),flatness=.6+.4*rnd4(i,j,k+2),room=least(all(1.),.5*std::min(W,H)/(r*1.25)),R=r*room;
    const D4 cx=(real(i)+.5)*W+(W/2-R*1.25)*(2.*rnd4(i,j,k+3)-1.),cy=(real(j)+.5)*H+(H/2-R*1.25)*(2.*rnd4(i,j,k+4)-1.),x=a-cx,y=b-cy;
    D4 q=hypot4(x,y/flatness);const M4 on_=there&~(q>R*1.3);if(!bits(on_))return m;if(rag>0)q+=rag*R*(noise4(a/(R*.45),b/(R*.45),k+6)-.5);
    m.in=pick(on_,m.in+seen*clamp01((R-q)/most(all(px),R*.06)+.5),m.in);m.dish=pick(on_,seen*soft4(1.-q/R),m.dish);return m;
}
inline D4 bricks4(const Wall& m,D4 a,D4 b){
    const double px=m.px;const Piece4 p=course4(a,b,Wall::brickW,Wall::brickH,.035,.5,m.house%97+3);const D4 rag=.004*(cloud4(a,b,.02,.02,0,41)-.5)*keep(.04,px),d=least(size(p.du),size(p.dv))+rag;const double e=.0025;
    const D4 face=soft4((d-Wall::joint/2)/e),deep=.004+.005*rnd4(p.i,p.j,43);D4 h=.0025*(rnd4(p.i,p.j,44)-.5)+.004*(rnd4(p.i,p.j,45)-.5)*(p.u/p.w-.5);
    {const M4 burst=rnd4(p.i,p.j,46)<.03*m.age;if(bits(burst))h=pick(burst,h-.012*soft4((d-.004)/.012),h);}
    return h*face-deep*(1.-face)+.0007*grain4(a,b,.012,3,px,seed(47));
}
inline D4 stones4(const Wall& m,D4 a,D4 b){
    const double px=m.px;const bool rough=m.mat==Granite,dressed=Wall::dressed();const double W=rough?.62:.95,H=rough?.31:.42,g=rough?.018:.008;const Piece4 p=course4(a,b,W,H,rough?.42:.14,.5,m.house%97+5);
    const D4 rag=(rough?.018:.003)*(cloud4(a,b,.07,.07,0,61)-.5)*keep(.14,px),d=least(size(p.du),size(p.dv))+rag,face=soft4((d-g/2)/(rough?.022:.006)),r=rnd4(p.i,p.j,62);D4 c,s;turned(dressed?.95+.16*(r-.5):r*3.1416,c,s);
    const D4 x=a*c+b*s,tool=(noise4(x/.011,(b*c-a*s)/(dressed?.035:.16),63u)-.5)*keep(.022,px)*(dressed?.45:1.);
    D4 h=(rough?.014:.003)*(rnd4(p.i,p.j,64)-.5)+(rough?.03:.0025)*grain4(a,b,rough?.24:.4,4,px,(U4)(65+p.i%5))+(rough?.0012:.0016)*tool+.0016*grain4(a,b,.012,2,px,seed(66));
    const Mark4 chip=mark4(a,b,.9,.8,.35*m.age,.015,.05,.8,px,m.house%89+210);h-=.012*chip.dish;return h*face-(rough?.016:.006)*(1.-face);
}
// worked() without the water's edge
inline D4 worked4(const Wall& m,D4 a,D4 b){
    if(m.level)return all(0.);const double px=m.px,k=fade(.6,6,px);const D4 g=m.foot+b-m.foot0,u=m.under-(b-m.foot0),zero=all(0.);D4 d=zero;
    {const M4 low=g<2.2;if(const int w=bits(low)){const D4 n=noise4(a/1.9,all(m.house+.7),221)*k+.5*(1-k),high=.10+.62*(n*n),q=most(zero,g)/high;d=pick(low,d+1.05*exp4(-(q*q),w),d);}}
    {const M4 near_=u<4.;if(bits(near_)){const D4 leak=soft4((noise4(a/1.35,all(m.house+3.3),222)-.66)*7.)*k+.10*(1-k),drip=u-m.out*.6;const M4 wet_=near_&~(drip<0.);const int w=bits(wet_);const double wide=std::hypot(.05,.5*px);
        if(w)d=pick(wet_,d+(leak*(.95*exp4(-drip/.55,w))+.30*.05/wide*exp4(-drip/wide,w)),d);}}
    if(m.corner<.8+2*px){const double kb=fade(.15,1.5,px),wide=std::hypot(.08,.5*px);d+=.95*.08/wide*std::exp(-std::max(0.,m.corner)/wide)*(.10+1.0*(soft4((noise4(b/1.1,all(m.house+5.1),223)-.52)*5.)*kb+.42*(1-kb)));}
    return d*(.45+.75*m.age)*(.70+.60*m.rain);
}
inline D4 render4(const Wall& m,D4 a,D4 b){
    const double px=m.px,age=m.age;const D4 zero=all(0.),one=all(1.);D4 wash=zero,off=zero;
    {const D4 d=worked4(m,a,b);const M4 is=~(d<.03);if(bits(is)){const D4 some=soft4((d-.03)/.09);const double k0=m.blended?fade(.3,6,px):fade(.06,2.0,px),k1=fade(.015,.8,px),k2=fade(.006,.14,px);
        const D4 n=.5+.95*((cloud4(a,b,.45,.38,0,224)-.5)*k0+.50*(cloud4(a,b,.12,.12,0,225)-.5)*k1+.26*(cloud4(a,b,.03,.03,0,226)-.5)*k2);
        const double lost=.95*(.155*(1-k0)+.030*(1-k1)+.012*(1-k2)),w=.035+3.2*lost+std::min(.12,2.*px);const auto over=[&](D4 x)__attribute__((always_inline)){return soft4((x-n)/w*.6667+.5);};wash=pick(is,some*over(1.45*d+.02),zero);off=pick(is,some*over(d),zero);}}
    const Mark4 fix=mark4(a,b,5.3,4.1,.05+.14*age,.10,.40,.35,px,m.house%89+230);
    const D4 A=a/.42,B=b/.36;const I4 i=whole(down(A)),j=whole(down(B));D4 c,s;turned(rnd4(i,j,72)*3.1416,c,s);const D4 x=a*c+b*s,y=b*c-a*s;
    D4 h=.004*grain4(a,b,.7,3,px,seed(73))+.0005*(noise4(x/.4,y/.016,74u)-.5)*keep(.032,px)*soft4(4.*least(least(least(A-real(i),real(i+1)-A),B-real(j)),real(j+1)-B))+.0009*grain4(a,b,.006,2,px,seed(75));
    const D4 lift=b/1.85+.04*noise4(a/.8,zero,76),e=lift-down(lift);h+=.0014*soft4(e*1.85/.02)*(1.-e);
    h+=.0022*fix.in;const D4 line=size(cloud4(a,b,.55,.8,0,77)-.5)*.55,gate=soft4((cloud4(a,b,1.7,2.1,0,78)-.62)*6.);h-=.0016*age*gate*most(zero,1.-line/std::max(.0012,px))*keep(.01,px)+.0007*wash;
    const M4 gone=off>0.;return h*(1.-off)+(bits(gone)?pick(gone,off*(bricks4(m,a,b)-.014),zero):zero);
}
// out: height at (a+e,b), (a-e,b), (a,b+e), (a,b-e)
inline __attribute__((noinline)) bool heights(const Wall& m,double a,double b,double e,double* out){
    if(m.lie.round>0||m.quay>0)return false;const D4 A={a+e,a-e,a,a},B={b,b,b+e,b-e};D4 h;
    switch(m.k){case Render:h=render4(m,A,B);break;case Bricks:h=bricks4(m,A,B);break;case Stones:h=stones4(m,A,B);break;default:return false;}
    _mm256_storeu_pd(out,(__m256d)h);return true;
}
#undef FOUR
#else
inline bool heights(const Wall&,double,double,double,double*){return false;}
#endif
}
