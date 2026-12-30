#pragma once
// SNOW THAT LIES, as one surface: on round roofs, in drifts beside what stands in the wind, round the feet of posts. Every piece is a small map of depths over its own ground,
// so its rim runs out thin and ragged. Until 22 Dec 2026, 23:00 it was flat round bodies: wherever one ended there was a clear white disc.
// The maker of the town lays the pieces down, the form `snow` draws them; both know each other by the place's ground file and seed, as crag and ropes do.
#include "crust.hpp"
#include <array>
#include <atomic>
#include <immintrin.h>
namespace civ::rock {
inline bool snowQuick(){static const bool on=[]{const char* q=std::getenv("PERI_ROCK_SNOWQUICK");return !q||std::atoi(q)!=0;}();return on;}      // 0: the slower search of before 23 Dec 2026, 03:40
// The angle to a hundred thousandth, without the library: two roofs' snow asks for it at every step of a ray.
inline double quickAngle(double y,double x){const double a=std::abs(x),b=std::abs(y),big=std::max(a,b);if(big<1e-300)return 0;const double q=std::min(a,b)/big,s=q*q;double r=q*(.99997726+s*(-.33262347+s*(.19354346+s*(-.11643287+s*(.05265332-s*.01172120)))));if(b>a)r=M_PI/2-r;if(x<0)r=M_PI-r;return y<0?-r:r;}
struct SnowCover {
    struct Hit {double t=0;P at,normal;double deep=0,dirt=0,lie=1;bool field=false,ground=false,roof=false;};      // field: deep counts from the ice between the snow, FLOOR above the measured ground
    static constexpr double FLOOR=.05;P wind{1,0,0};
    // One piece. Own axes u,v,w about c. round: over a roof's ellipse, i along the ridge, j the angle from the lee eaves over the ridge; else over the ground, i and j along u and w, heights in base.
    struct Piece {
        bool round=false,field=false,shade=false;P c,u,v,w;double Z=1,R=1,x0=0,z0=0,step=.1,turn0=0,turn=.05;int nx=0,nz=0;std::vector<float> deep,base;std::vector<uint8_t> dirt;P lo,hi;double outer=0;      // lo,hi: box in its own axes
        P in(P p)const{return {p.dot(u),p.dot(v),p.dot(w)};}
        double map(const std::vector<float>& m,double a,double b)const{a=std::clamp(a,0.,nx-1.001);b=std::clamp(b,0.,nz-1.001);const int i=int(a),j=int(b);const double s=a-i,t=b-j;const size_t q=size_t(j)*nx+i;return (m[q]*(1-s)+m[q+1]*s)*(1-t)+(m[q+nx]*(1-s)+m[q+nx+1]*s)*t;}
        // Smooth over three points each way: straight between points, every slanting rim of the snow became a saw.
        double soft(double a,double b)const{a=std::clamp(a,1.,nx-2.001);b=std::clamp(b,1.,nz-2.001);const int i=int(a+.5),j=int(b+.5);const double s=a-i,t=b-j,u_[3]={.5*(.5-s)*(.5-s),.75-s*s,.5*(.5+s)*(.5+s)},v_[3]={.5*(.5-t)*(.5-t),.75-t*t,.5*(.5+t)*(.5+t)};double r=0;for(int k=0;k<3;++k){const float* q=&deep[size_t(j+k-1)*nx+i-1];r+=v_[k]*(q[0]*u_[0]+q[1]*u_[1]+q[2]*u_[2]);}return r;}
        double depth(P p)const{if(field)return soft((p.x-x0)/step,(p.z-z0)/step)-FLOOR;if(round)return map(deep,(p.x-x0)/step,(std::atan2(p.z/Z,p.y/R)-turn0)/turn);return map(deep,(p.x-x0)/step,(p.z-z0)/step);}
        // Height above the snow, about in metres; negative inside.
        // The plain ground pieces and the roofs do the same sums as below side by side, in the same order: the same number to the last bit.
        double over(P p)const{return !round&&!field?overGround(p):overOther(p);}
        __attribute__((always_inline)) inline double overGround(P p)const{
                const __m128d a=_mm_div_pd(_mm_sub_pd(_mm_set_pd(p.z,p.x),_mm_set_pd(z0,x0)),_mm_set1_pd(step)),c=_mm_min_pd(_mm_max_pd(a,_mm_setzero_pd()),_mm_set_pd(nz-1.001,nx-1.001));const __m128i k=_mm_cvttpd_epi32(c);
                const __m128d s=_mm_sub_pd(c,_mm_cvtepi32_pd(k)),r=_mm_sub_pd(_mm_set1_pd(1.),s),along=_mm_unpacklo_pd(r,s),across=_mm_unpackhi_pd(r,s);const size_t q=size_t(_mm_extract_epi32(k,1))*nx+_mm_cvtsi128_si32(k);
                const auto four=[&](size_t at){return _mm256_cvtps_pd(_mm_loadh_pi(_mm_loadl_pi(_mm_setzero_ps(),reinterpret_cast<const __m64*>(base.data()+at)),reinterpret_cast<const __m64*>(deep.data()+at)));};
                const __m256d A=_mm256_set_m128d(along,along),h=_mm256_mul_pd(_mm256_hadd_pd(_mm256_mul_pd(four(q),A),_mm256_mul_pd(four(q+nx),A)),_mm256_set_m128d(across,across));const __m128d both=_mm_hadd_pd(_mm256_castpd256_pd128(h),_mm256_extractf128_pd(h,1));
                return p.y-_mm_cvtsd_f64(both)-_mm_cvtsd_f64(_mm_unpackhi_pd(both,both));}
        double overOther(P p)const{
            if(!round){const double a=(p.x-x0)/step,b=(p.z-z0)/step;return p.y-map(base,a,b)-(field?soft(a,b):map(deep,a,b));}
            if(snowQuick()){const __m128d size=_mm_set_pd(R,Z),ab=_mm_div_pd(_mm_set_pd(p.y,p.z),size),ce=_mm_div_pd(ab,size),rg=_mm_sqrt_pd(_mm_hadd_pd(_mm_mul_pd(ab,ab),_mm_mul_pd(ce,ce)));const double a=_mm_cvtsd_f64(ab),b=_mm_cvtsd_f64(_mm_unpackhi_pd(ab,ab)),r=_mm_cvtsd_f64(rg),g=_mm_cvtsd_f64(_mm_unpackhi_pd(rg,rg));return r<1e-6?-1:(r-1)*r/std::max(1e-6,g)-map(deep,(p.x-x0)/step,(quickAngle(a,b)-turn0)/turn);}
            const double r=std::hypot(p.z/Z,p.y/R),g=std::hypot(p.z/(Z*Z),p.y/(R*R));return r<1e-6?-1:(r-1)*r/std::max(1e-6,g)-depth(p);}
        // How much of the ice a drift hides at p, 0 to 1: thin snow lies in streaks along the wind, and where hardly any is left there is none. So a drift has no rim. (Own axes: x runs with the wind.)
        double lying(P p,double px)const{const double a=p.x+c.x,b=p.z+c.z,k1=std::clamp(1.6-px/.10,0.,1.),k2=std::clamp(1.6-px/.35,0.,1.),n=.6*k2*(noise3(a/2.1,11.5,b/.34,85)-.5)+.4*k1*(noise3(a/.55,12.5,b/.10,86)-.5),t=std::clamp((depth(p)+.24*n-.004)/.36,0.,1.),l=t*t*(3-2*t),sharp=1+5*std::clamp(1.4-px/.12,0.,1.);return std::clamp(.42+(l-.42)*sharp,0.,1.);}
        // ---- The same search without the steps that cannot end in snow. Every short cut errs to the side of searching.
        std::vector<float> cap,most;int nb=0,mb=0,frame=0;      // squares of eight by eight cells: what no snow in one rises above, and its greatest depth there (roofs: depth alone). frame: pieces with the same axes
        void squares(){
            nb=(nx+6)/8;mb=(nz+6)/8;cap.assign(size_t(nb)*mb,0.f);most=cap;const int more=field?1:0;      // one cell more on every side, so that rounding at a border does not matter
            for(int J=0;J<mb;++J)for(int I=0;I<nb;++I){double g=-1e30,t=-1e30,both=-1e30;
                for(int j=std::max(0,8*J-1-more);j<=std::min(nz-1,8*J+9+more);++j)for(int i=std::max(0,8*I-1-more);i<=std::min(nx-1,8*I+9+more);++i){const size_t q=size_t(j)*nx+i;const double e=round?0.:double(base[q]),f=deep[q];g=std::max(g,e);t=std::max(t,f);both=std::max(both,e+f);}
                cap[size_t(J)*nb+I]=float(field?g+t:both)+.002f;most[size_t(J)*nb+I]=float(t)+1e-6f;}
        }
        // True only if lying() is under .04 for every noise: snow no deeper than `deep`, a pixel between p0 and p1 metres.
        static bool bare(double deep,double p0,double p1){const double k1=std::clamp(1.6-p0/.10,0.,1.),k2=std::clamp(1.6-p0/.35,0.,1.),t=std::clamp((deep+.12*(.6*k2+.4*k1)-.004)/.36,0.,1.),l=t*t*(3-2*t),sharp=1+5*std::clamp(1.4-p1/.12,0.,1.);return l<.42&&.42+(l-.42)*sharp<.0399;}
        // True only if no step between t0 and t1 can end in snow. seen: also past ground where a drift is too thin to be drawn, because a search that ends there finds nothing.
        bool clear(P o,P d,double t0,double t1,double pixel,bool seen)const{
            if(round){
                const double az=(o.z+d.z*t0)/Z,ay=(o.y+d.y*t0)/R,bz=d.z/Z,by=d.y/R,L=t1-t0,A=bz*bz+by*by,s=A>1e-24?std::clamp(-(az*bz+ay*by)/A,0.,L):0.,cz=az+bz*s,cy=ay+by*s,r2=cz*cz+cy*cy;if(!(r2>1.))return false;
                double g0=quickAngle(az,ay),g1=quickAngle(az+bz*L,ay+by*L);if(std::abs(g0-g1)>M_PI-.01)return false;if(g0>g1)std::swap(g0,g1);double xa=o.x+d.x*t0,xb=o.x+d.x*t1;if(xa>xb)std::swap(xa,xb);
                const auto cell=[](double v,int n){return int(std::clamp(v,0.,n-2.))>>3;};const int i0=cell((xa-x0)/step,nx),i1=cell((xb-x0)/step,nx),j0=cell((g0-turn0)/turn,nz),j1=cell((g1-turn0)/turn,nz);
                float m=0;for(int j=j0;j<=j1;++j)for(int i=i0;i<=i1;++i)m=std::max(m,most[size_t(j)*nb+i]);const double lim=1+m/std::min(Z,R)+1e-6;return r2>lim*lim;}
            const double size=8*step,ux=d.x/size,uz=d.z/size,ax=(o.x-x0)/size,az=(o.z-z0)/size;int I=int(std::clamp(ax+ux*t0,0.,nb-1.)),J=int(std::clamp(az+uz*t0,0.,mb-1.));const int sx=ux<0?-1:1,sz=uz<0?-1:1;
            double tx=ux>0?(I+1-ax)/ux:ux<0?(I-ax)/ux:1e300,tz=uz>0?(J+1-az)/uz:uz<0?(J-az)/uz:1e300,t=t0;const double gx=ux==0?0.:1/std::abs(ux),gz=uz==0?0.:1/std::abs(uz);
            for(int n=0;n<4096;++n){
                const double e=std::max(t,std::min({tx,tz,t1})),y=std::min(o.y+d.y*t,o.y+d.y*e);const size_t k=size_t(J)*nb+I;if(y<=cap[k]&&!(seen&&!field&&bare(most[k],pixel*t,pixel*e)))return false;
                if(e>=t1)return true;
                if(tx<=tz){I+=sx;if(I<0||I>=nb){I-=sx;tx=1e300;}else tx+=gx;}else{J+=sz;if(J<0||J>=mb){J-=sz;tz=1e300;}else tz+=gz;}t=e;}
            return false;
        }
        // For yes/no rays over the plain ground pieces: true only if every point between t0 and t1 lies above the snow, so that no step can end in it. Squares first, as in clear(); under a doubtful square its cells:
        // there the height above the snow is a parabola along the ray, and its lowest point is known. A ray that starts on the snow itself is never told off by the squares and took all its steps.
        bool above(P o,P d,double t0,double t1)const{
            if(!(t0<=t1))return true;
            const auto walk=[&](double size,int ni,int nj,double from,double to,const auto& use)->bool{
                const double ux=d.x/size,uz=d.z/size,ax=(o.x-x0)/size,az=(o.z-z0)/size;int I=int(std::clamp(ax+ux*from,0.,ni-1.)),J=int(std::clamp(az+uz*from,0.,nj-1.));const int sx=ux<0?-1:1,sz=uz<0?-1:1;
                double tx=ux>0?(I+1-ax)/ux:ux<0?(I-ax)/ux:1e300,tz=uz>0?(J+1-az)/uz:uz<0?(J-az)/uz:1e300,t=from;const double gx=ux==0?0.:1/std::abs(ux),gz=uz==0?0.:1/std::abs(uz);
                for(int n=0;n<4096;++n){const double e=std::max(t,std::min({tx,tz,to}));if(!use(I,J,t,e))return false;if(e>=to)return true;
                    if(tx<=tz){I+=sx;if(I<0||I>=ni){I-=sx;tx=1e300;}else tx+=gx;}else{J+=sz;if(J<0||J>=nj){J-=sz;tz=1e300;}else tz+=gz;}t=e;}
                return false;};
            const double iu=d.x/step,iw=d.z/step,ia=(o.x-x0)/step,ib=(o.z-z0)/step;
            const auto cell=[&](int i,int j,double t,double e)->bool{
                const size_t q=size_t(j)*nx+i;const double h0=double(base[q])+deep[q],h1=double(base[q+1])+deep[q+1],h2=double(base[q+nx])+deep[q+nx],h3=double(base[q+nx+1])+deep[q+nx+1],y=o.y+d.y*t,L=e-t;
                if(std::min(y,y+d.y*L)>std::max({h0,h1,h2,h3})+1e-6)return true;if(i>=nx-2||j>=nz-2)return false;      // over() holds the last thousandth of the last cell still
                const double s=ia+iu*t-i,r=ib+iw*t-j,A=h1-h0,B=h2-h0,C=h3-h1-B,g=y-h0-A*s-B*r-C*s*r,k=d.y-A*iu-B*iw-C*(s*iw+r*iu),c=-C*iu*iw;
                double low=std::min(g,g+L*(k+L*c));if(c>0&&k<0&&-k<2*c*L)low=g-k*k/(4*c);return low>1e-6;};
            return walk(8*step,nb,mb,t0,t1,[&](int I,int J,double t,double e)->bool{return std::min(o.y+d.y*t,o.y+d.y*e)>cap[size_t(J)*nb+I]||walk(step,nx-1,nz-1,t,e,cell);});
        }
        struct Found {double t=0,s=0,deep=0,lie=1;};      // s: the step that first stood in the snow; t: the surface, between the step before and s
        // trace() below, step for step. lim: snow is known up to there; what can only lie behind it is not looked for.
        bool find(P o,P d,double from,double far,double pixel,bool seen,double lim,Found& h)const{
            double t0=from,t1=far;{const __m256d O=_mm256_set_pd(0.,o.z,o.y,o.x),D=_mm256_set_pd(1.,d.z,d.y,d.x),L=_mm256_set_pd(-1.,lo.z,lo.y,lo.x),H=_mm256_set_pd(1.,hi.z,hi.y,hi.x),still=_mm256_cmp_pd(_mm256_andnot_pd(_mm256_set1_pd(-0.),D),_mm256_set1_pd(1e-12),_CMP_LT_OQ);
                if(_mm256_movemask_pd(_mm256_and_pd(still,_mm256_or_pd(_mm256_cmp_pd(O,L,_CMP_LT_OQ),_mm256_cmp_pd(O,H,_CMP_GT_OQ)))))return false;
                const __m256d W=_mm256_blendv_pd(D,_mm256_set1_pd(1.),still),e=_mm256_div_pd(_mm256_sub_pd(L,O),W),f=_mm256_div_pd(_mm256_sub_pd(H,O),W);double a[4],b[4];_mm256_storeu_pd(a,_mm256_blendv_pd(_mm256_min_pd(e,f),_mm256_set1_pd(-1e300),still));_mm256_storeu_pd(b,_mm256_blendv_pd(_mm256_max_pd(e,f),_mm256_set1_pd(1e300),still));
                for(int i=0;i<3;++i){t0=std::max(t0,a[i]);t1=std::min(t1,b[i]);}if(t0>t1)return false;}
            if(round&&snowQuick()){const double az=o.z/Z,ay=o.y/R,bz=d.z/Z,by=d.y/R,A=bz*bz+by*by,B=az*bz+ay*by,C=az*az+ay*ay-outer*outer;if(A<1e-12){if(C>0)return false;}else{const double q=B*B-A*C;if(q<=0)return false;const double e=std::sqrt(q);t0=std::max(t0,(-B-e)/A);t1=std::min(t1,(-B+e)/A);if(t0>t1)return false;}}
            if(t0>lim||clear(o,d,t0,t1,pixel,seen))return false;
            // For the eye on plain ground the height is worked out in place: a call at every step sent the point through memory. Light rays take fewer steps and gain nothing by it.
            return seen&&!round&&!field?steps(o,d,t0,t1,from,pixel,seen,lim,h,[&](P p)__attribute__((always_inline)){return overGround(p);}):steps(o,d,t0,t1,from,pixel,seen,lim,h,[&](P p)__attribute__((always_inline)){return over(p);});
        }
        template<class Over> __attribute__((always_inline)) inline bool steps(P o,P d,double t0,double t1,double from,double pixel,bool seen,double lim,Found& h,const Over& over)const{
            double t=t0,was=t0,f=over(o+d*t),fw=f;if(f<=0){if(t0>from+1e-9){if(!seen)return true;}else{t+=.02;f=over(o+d*t);if(f<=0)return false;}}
            if(!seen&&!round&&!field){
#ifdef CIV_SUNTEST
                ++shadeTest().rays;if(above(o,d,t,t1)){++shadeTest().told;double T=t,F=f;for(int n=0;n<96&&F>0;++n){T+=std::max(F*.62,.004+.5*pixel*T);if(T>t1)break;F=over(o+d*T);}if(F<=0)++shadeTest().wrong;return false;}
#else
                if(above(o,d,t,t1))return false;
#endif
            }
            for(int n=0;n<96&&f>0;++n){was=t;if(was>lim)return false;fw=f;t+=std::max(f*.62,.004+.5*pixel*t);if(t>t1)return false;f=over(o+d*t);}
            if(f>0)return false;if(!seen)return true;h.s=t;
            if(snowQuick()){double a=fw,b=f;for(int n=0;n<5;++n){const double m=was+(t-was)*std::clamp(a/std::max(1e-12,a-b),.08,.92),y=over(o+d*m);if(y>0){was=m;a=y;}else{t=m;b=y;}if(std::abs(y)<2e-4)break;}}
            else for(int n=0;n<12;++n){const double m=.5*(was+t);(over(o+d*m)>0?was:t)=m;}
            const P p=o+d*t;h.t=t;h.deep=depth(p);h.lie=1;if(!round&&!field){const double px=pixel*t;if(bare(h.deep,px,px))return false;h.lie=lying(p,px);if(h.lie<.04)return false;}return true;
        }
        // What trace() says about a hit, only for the one that is seen.
        void tell(P o,P d,double pixel,const Found& q,Hit* h)const{
            const double t=q.t;const P p=o+d*t;const double e=std::max(.035,.8*pixel*t);h->t=t;h->at=p;h->deep=q.deep;h->field=field;h->ground=!round&&!field;h->roof=round;h->lie=q.lie;
            if(!dirt.empty()){const double a=std::clamp((p.x-x0)/step,0.,nx-1.001),b=std::clamp((p.z-z0)/step,0.,nz-1.001);const int i=int(a),j=int(b);const double s=a-i,t_=b-j;const uint8_t* g=&dirt[size_t(j)*nx+i];h->dirt=((g[0]*(1-s)+g[1]*s)*(1-t_)+(g[nx]*(1-s)+g[nx+1]*s)*t_)/255;}
            h->normal=P{over(p+P{e,0,0})-over(p-P{e,0,0}),over(p+P{0,e,0})-over(p-P{0,e,0}),over(p+P{0,0,e})-over(p-P{0,0,e})}.unit();
        }
        bool trace(P o,P d,double from,double far,double pixel,Hit* h)const{      // step by step, as it always was: for the few rays where two pieces run into each other
            double t0=from,t1=far;const double a[3]={o.x,o.y,o.z},b[3]={d.x,d.y,d.z},l[3]={lo.x,lo.y,lo.z},k[3]={hi.x,hi.y,hi.z};
            for(int i=0;i<3;++i){if(std::abs(b[i])<1e-12){if(a[i]<l[i]||a[i]>k[i])return false;continue;}double e=(l[i]-a[i])/b[i],f=(k[i]-a[i])/b[i];if(e>f)std::swap(e,f);t0=std::max(t0,e);t1=std::min(t1,f);if(t0>t1)return false;}
            if(round&&snowQuick()){const double az=o.z/Z,ay=o.y/R,bz=d.z/Z,by=d.y/R,A=bz*bz+by*by,B=az*bz+ay*by,C=az*az+ay*ay-outer*outer;if(A<1e-12){if(C>0)return false;}else{const double q=B*B-A*C;if(q<=0)return false;const double e=std::sqrt(q);t0=std::max(t0,(-B-e)/A);t1=std::min(t1,(-B+e)/A);if(t0>t1)return false;}}      // the thickest snow lies inside this ellipse
            double t=t0,was=t0,f=over(o+d*t),fw=f;if(f<=0){if(t0>from+1e-9){if(!h)return true;}else{t+=.02;f=over(o+d*t);if(f<=0)return false;}}      // begins on the snow itself: a ray that leaves it
            for(int n=0;n<96&&f>0;++n){was=t;fw=f;t+=std::max(f*.62,.004+.5*pixel*t);if(t>t1)return false;f=over(o+d*t);}
            if(f>0)return false;if(!h)return true;
            if(snowQuick()){double a=fw,b=f;for(int n=0;n<5;++n){const double m=was+(t-was)*std::clamp(a/std::max(1e-12,a-b),.08,.92),y=over(o+d*m);if(y>0){was=m;a=y;}else{t=m;b=y;}if(std::abs(y)<2e-4)break;}}
            else for(int n=0;n<12;++n){const double m=.5*(was+t);(over(o+d*m)>0?was:t)=m;}
            const P p=o+d*t;const double e=std::max(.035,.8*pixel*t);h->t=t;h->at=p;h->deep=depth(p);h->field=field;h->ground=!round&&!field;h->roof=round;h->lie=1;if(h->ground){h->lie=lying(p,pixel*t);if(h->lie<.04)return false;}if(!dirt.empty()){const double a=std::clamp((p.x-x0)/step,0.,nx-1.001),b=std::clamp((p.z-z0)/step,0.,nz-1.001);const int i=int(a),j=int(b);const double s=a-i,t_=b-j;const uint8_t* q=&dirt[size_t(j)*nx+i];h->dirt=((q[0]*(1-s)+q[1]*s)*(1-t_)+(q[nx]*(1-s)+q[nx+1]*s)*t_)/255;}h->normal=P{over(p+P{e,0,0})-over(p-P{e,0,0}),over(p+P{0,e,0})-over(p-P{0,e,0}),over(p+P{0,0,e})-over(p-P{0,0,e})}.unit();return true;
        }
    };
    std::vector<Piece> piece;
    struct Node {P lo,hi;int a=0,b=0,left=-1,right=-1;};struct Wide {float lo[3][8],hi[3][8];int kid[8];};struct Tree {std::vector<Node> node;std::vector<int> order;std::vector<Wide> wide;};      // wide: eight boxes met at once; kid < 0: the piece ~kid itself
    std::once_flag once;
    // Two trees: all that can be seen, and the few high drifts that throw a shadow. Snow on a roof lies on what already shuts out the light; with everything in one tree a lamp's ray cost four times a town without snow (22 Dec 2026).
    Tree seen,shades;
    void add(Piece p){piece.push_back(std::move(p));}
    // ---- Laying it down
    // A round roof: c the middle of its ellipse, u along the ridge, v up, w to windward. heat: x of the stove pipes. The wind comes over +w: there it is torn and thin, at the ridge thin, on the lee side deep, over the eaves a lip.
    void roof(P c,P u,P v,P w,double x0,double x1,double Z,double R,const std::vector<double>& heat,double heatZ,double deep,unsigned seed){
        Piece q;q.round=true;q.c={c.dot(u),c.dot(v),c.dot(w)};q.u=u;q.v=v;q.w=w;q.Z=Z;q.R=R;q.x0=x0;q.step=.07;q.nx=int((x1-x0)/q.step)+2;q.step=(x1-x0)/(q.nx-1);q.turn0=-1.78;q.nz=128;q.turn=(1.35-q.turn0)/(q.nz-1);q.deep.assign(size_t(q.nx)*q.nz,-.06f);double most=0;
        for(int j=0;j<q.nz;++j){const double th=q.turn0+j*q.turn,z=Z*std::sin(th),y=R*std::cos(th);const auto s=[](double a,double b,double x){x=std::clamp((x-a)/(b-a),0.,1.);return x*x*(3-2*x);};
            for(int i=0;i<q.nx;++i){const double x=x0+i*q.step,n1=noise3(x/1.7,1.5,th*Z/1.3,seed),n2=noise3(x/.55,3.5,th*Z/.45,seed),n3=noise3(x/3.4,5.5,th*Z/2.8,seed),edge=noise3(x/.8,7.5,.5,seed);
                const double body=(.16+1.05*s(-.05,-.85,th)+.14*(1-s(0,.35,std::abs(th)))+.42*s(-.1,.2,th)*(1-s(.70,1.12+.12*edge,th)))*(.55+.60*n1+.30*n2)*(1+.30*(noise3(x/2.1,13.5,.5,seed)-.5)*s(-.55,-1.05,th));
                const double at_=x/1.9+.45*noise3(x/.7,17.5,.5,seed);const bool broken=noise3(std::floor(at_)*7.3+.5,41.5,.5,seed)>.60;const double slid=broken?.20+.32*noise3(std::floor(at_)*5.1+.5,43.5,.5,seed)+.10*(noise3(x/.23,45.5,.5,seed)-.5):0;      // a piece that broke off: straight sides, a ragged upper edge
                double t=0;for(int k=0;k<3;++k){const double share=k==0?.50:k==1?.30:.20,low=-.98-.26*noise3(x/(1.3-.25*k),19.5+3*k,.5,seed)-.05*(noise3(x/.21,20.5+3*k,.5,seed)-.5)+(k<2?slid*(1+.35*k):slid*.8),high=1.10-.24*k-.50*noise3(x/(1.6-.3*k),31.5+3*k,.5,seed)-.07*(noise3(x/.24,32.5+3*k,.5,seed)-.5);
                    t+=share*deep*body*(1-s(high,high+.05+.05*k,th))*(1-s(low,low-.045,th));}
                t-=deep*s(-.1,.55,th)*(.02+.42*n3);                      // lee, ridge, windward
                double warm=0;for(double h:heat){const double a=x-h,b=z-heatZ;warm=std::max(warm,std::exp(-(a*a+(b<0?.35:1.)*b*b)/.30));}t-=deep*1.7*warm;                      // the pipe melts a hole, and a run below it
                const double end=std::min(x-x0,x1-x);t-=1.6*deep*(1-std::sqrt(std::clamp((end+.03*n2)/.16,0.,1.)));t-=.02;
                q.deep[size_t(j)*q.nx+i]=float(std::max(-.06,t));most=std::max(most,t);(void)y;}}
        const double m=most+.02;q.outer=1+m/std::min(Z,R);q.lo={x0,-R*.25,-Z-m};q.hi={x1,R+m,Z+.02};add(std::move(q));
    }
    // A drift on the ground about at: hx along the wind, hz across it, high at its crest; steep and near the thing it lies against upwind, a tail downwind. ground: height at x,z.
    void drift(P at,P wind,double hx,double hz,double high,unsigned seed,const std::function<double(double,double)>& ground,bool tail=false){      // tail: what the wind lays down behind a block: hollow close to it, then a ridge with a sharp crest that thins out downwind
        Piece q;const P v{0,1,0},w=wind.cross(v);q.c={at.dot(wind),0,at.dot(w)};q.u=wind;q.v=v;q.w=w;const double room=!tail&&high>.25?1.5:1;q.step=std::clamp(std::min(hx,hz)/9,.045,.16);q.nx=int(2*hx*room/q.step)+2;q.nz=int(2*hz*room/q.step)+2;q.x0=-.5*(q.nx-1)*q.step;q.z0=-.5*(q.nz-1)*q.step;q.deep.resize(size_t(q.nx)*q.nz);q.base=q.deep;
        q.shade=false;double low=1e9,top=-1e9;const double size=std::min(hx,hz);for(int j=0;j<q.nz;++j)for(int i=0;i<q.nx;++i){
            const double x=q.x0+i*q.step,z=q.z0+j*q.step;const P p=at+wind*x+w*z;const double X=x/hx+.30*(noise3(p.x/size*1.1,1.5,p.z/size*1.1,seed)-.5),Y=z/hz+.42*(noise3(p.x/size*1.1,5.5,p.z/size*1.1,seed)-.5);
            const double a=(X+.35)/(X<-.35?.55:1.25),torn=1+.95*std::max(0.,noise3(p.x/size*1.9,17.5,p.z/size*1.9,seed)-.38)+.55*std::max(0.,noise3(p.x/size*5.3,19.5,p.z/size*5.3,seed)-.40)+.35*std::max(0.,noise3(p.x/.31,21.5,p.z/.31,seed)-.45),r=std::sqrt(a*a+Y*Y*(1+.5*std::max(0.,X)))*torn,k=std::clamp(1-r*r,0.,1.);double t=high*1.12*std::pow(k,2.3)*(.62+.8*noise3(p.x/size*2.3,9.5,p.z/size*2.3,seed));      // torn: the wind eats bays into it; smooth ellipses lay there like a row of pillows (23 Dec 2026)
            
            if(tail){const double s=std::clamp(.5*(x/hx+1),0.,1.),mid=.30*(noise3(s*2.1,1.5,.5,seed)-.5)*2*s,off=(z/hz-mid)*(seed&1?1:-1),wide=(.92-.66*s)*(off>0?1:.52)*(.85+.3*noise3(s*5,3.5,off>0?.5:2.5,seed));
                const double back=s<.24?.30+.70*std::pow(s/.24,1.6):std::pow(std::max(0.,(1-s)/.76),1.15),across=std::max(0.,1-std::abs(off)/wide);t=high*back*std::pow(across,off>0?1.45:1.1)*(.86+.28*noise3(s*4,7.5,.5,seed));}
            else t+=.05*high*k*std::sin(9*X+3*noise3(p.x/size,13.5,p.z/size,seed));t-=.05*high+.012;if(room>1){const double s=1-r*r/3.1;t=std::max(t,s>0?.30*std::pow(s,1.6)*(.55+.9*noise3(p.x/1.3,23.5,p.z/1.3,seed))-.012:-.3);}else if(!tail)t-=.3*std::clamp((r-1.02)*3,0.,1.);      // a big bank runs out in a wide thin skirt
            const double g=ground(p.x,p.z);                         // shallow ripples across the wind; the rim lies under the ice
            const size_t n=size_t(j)*q.nx+i;q.deep[n]=float(t);q.base[n]=float(g);if(t>0){low=std::min(low,g);top=std::max(top,g+t);}}
        // Loose snow slides once it is steeper than about 37 degrees: no walls of snow, and a person can walk up every bank. Passes from both corners carry the limit over the whole piece.
        if(top-low>.12){const auto up=[&](size_t n){return double(q.base[n])+std::max(double(q.deep[n]),-.012);};
            for(int pass=0;pass<4;++pass)for(int m=0;m<q.nx*q.nz;++m){const int n=pass&1?q.nx*q.nz-1-m:m,i=n%q.nx,j=n/q.nx;double most=1e18;
                for(int b=-1;b<=1;++b)for(int a=-1;a<=1;++a){if(!a&&!b||i+a<0||j+b<0||i+a>=q.nx||j+b>=q.nz)continue;most=std::min(most,up(size_t(j+b)*q.nx+i+a)+.75*q.step*std::hypot(a,b));}
                if(most<q.base[size_t(n)]+double(q.deep[size_t(n)]))q.deep[size_t(n)]=float(most-q.base[size_t(n)]);}
            top=-1e9;for(size_t n=0;n<q.deep.size();++n)if(q.deep[n]>0)top=std::max(top,double(q.base[n])+q.deep[n]);if(top<low)return;}
        if(top<low)return;q.lo={q.x0,low-.02,q.z0};q.hi={-q.x0,top+.01,-q.z0};add(std::move(q));
    }
    // The snow round a town, as wind and feet leave it: long low waves of hard snow, torn on the windward side, pressed tracks with raised rims, bare ice between. In tiles, so that every box is flat.
    // tracks: where runners went, each from a to b, bent by c; half: half the gauge. Depths of the thin snow and of the tracks are ASSUMED, no measurement.
    struct Track {P a,b,c;double half,wide;};
    std::vector<std::array<double,4>> walls;                                 // x,z to x,z: feet of walls the wind banks snow against: a scoop close to the stone, a crest, a long slope outwards
    void field(double x0,double x1,double z0,double z1,P wind,const std::vector<Track>& tracks,unsigned seed,const std::function<double(double,double)>& ground,const std::function<double(double,double)>& much,double step=.16,double size=16){      // step, size: grid and tile, metres
        this->wind=wind;std::vector<std::array<double,5>> line;for(const auto& t:tracks){P was=t.a;for(int i=1;i<=8;++i){const double s=i/8.,m=1-s;const P p=t.a*(m*m)+t.c*(2*m*s)+t.b*(s*s);line.push_back({was.x,was.z,p.x,p.z,double(&t-tracks.data())});was=p;}}
        const int n=int(size/step+.5)+1,I=int((x1-x0)/size+.999),J=int((z1-z0)/size+.999);std::vector<Piece> all(size_t(I)*J);const P side=wind.cross({0,1,0});
        const auto one=[&](int k){
            const double cx=x0+(k%I+.5)*size,cz=z0+(k/I+.5)*size;bool any=false;for(int j=0;j<9&&!any;++j)for(int i=0;i<9&&!any;++i)any=much(cx+(i-4)*size/8,cz+(j-4)*size/8)>0;if(!any)return;      // nothing lies here: not worked out
            Piece q;q.c={cx,0,cz};q.u={1,0,0};q.v={0,1,0};q.w={0,0,1};q.step=step;q.nx=q.nz=n;q.x0=q.z0=-.5*(n-1)*step;q.deep.resize(size_t(n)*n);q.base=q.deep;double low=1e9,top=-1e9;const double r=size/2;std::vector<std::array<double,4>> near;std::vector<std::array<double,5>> here;
            for(const auto& l:walls)if(std::max(l[0],l[2])>cx-r-7&&std::min(l[0],l[2])<cx+r+7&&std::max(l[1],l[3])>cz-r-7&&std::min(l[1],l[3])<cz+r+7)near.push_back(l);
            for(const auto& l:line)if(std::max(l[0],l[2])>cx-r-6&&std::min(l[0],l[2])<cx+r+6&&std::max(l[1],l[3])>cz-r-6&&std::min(l[1],l[3])<cz+r+6)here.push_back(l);
            for(int j=0;j<n;++j)for(int i=0;i<n;++i){const double x=cx+q.x0+i*step,z=cz+q.z0+j*step,a=x*wind.x+z*wind.z,b=x*side.x+z*side.z,bend=1.6*(noise3(a/9,1.5,b/9,seed)-.5),lie=much(x,z);double t=-.3;
                if(lie>0){const double patch=noise3(a/17,3.5,b/9,seed)*.62+noise3(a/5.5,5.5,b/2.6,seed)*.38,wave=noise3(a/2.9+bend,7.5,b/.75+bend,seed);t=.17+.46*(patch-.5)+.30*(std::min(lie,1.)-1)+.08*(lie>1?lie-1:0)+.13*(wave-.5);
                    {const double saw=a/1.9+2.2*noise3(a/4,11.5,b/3,seed),e=saw-std::floor(saw);t+=.045*(1-e)*std::clamp(3*(t+.05)/.1,0.,1.);}      // steps the wind cuts: steep to windward
                    double press=0,rim=0;for(const auto& l:here){const double ex=l[2]-l[0],ez=l[3]-l[1],L=std::max(1e-6,ex*ex+ez*ez),s=((x-l[0])*ex+(z-l[1])*ez)/L;if(s<-.01||s>1.01)continue;const double off=std::abs((x-l[0])*ez-(z-l[1])*ex)/std::sqrt(L);const Track& r_=tracks[size_t(l[4])];
                        const double e=std::abs(off-r_.half),wide=std::max(r_.wide,.15),worn=(.55+.45*noise3(x/2.3,15.5,z/2.3,seed+7))*std::clamp(t/.10,0.,1.);press=std::max(press,worn*std::clamp((wide+.12-e)/.14,0.,1.));rim=std::max(rim,worn*std::exp(-std::pow((e-wide-.24)/.17,2.)));if(off<r_.half)press=std::max(press,.30*worn);}
                    t=t*(1-.72*press)+.10*rim*(1-press);t=std::min(t,.42);}      // the runner presses the snow down and throws a soft rim up on either side; between the runners it is only packed
                double bank=0,d=1e9;for(const auto& l:near){const double ex=l[2]-l[0],ez=l[3]-l[1],s=std::clamp(((x-l[0])*ex+(z-l[1])*ez)/std::max(1e-6,ex*ex+ez*ez),0.,1.);d=std::min(d,std::hypot(x-l[0]-s*ex,z-l[1]-s*ez));}
                if(d<7){const double n1=noise3(x/5.2,23.5,z/5.2,seed),n2=noise3(x/1.3,25.5,z/1.3,seed),H=.26+1.45*std::pow(std::clamp(1.5*n1-.22,0.,1.),1.3)+.22*n2,d0=.30+.55*n2,L=.9+2.6*H;bank=H*(d<d0?.60+.40*std::pow(d/d0,1.6):std::pow(std::max(0.,1-(d-d0)/L),1.7));if(bank>.02)t=std::max(t,bank);}
                const double g=ground(x,z);const size_t m=size_t(j)*n+i;q.deep[m]=float(t);q.base[m]=float(g);if(t>0){low=std::min(low,g);top=std::max(top,g+t);if(t>.5)q.shade=true;}}
            if(top<low)return;q.lo={q.x0,low-.02,q.z0};q.hi={-q.x0,top+.01,-q.z0};all[size_t(k)]=std::move(q);};
        std::atomic<int> next{0};std::vector<std::thread> t;for(int i=0;i<4;++i)t.emplace_back([&]{for(int k;(k=next++)<int(all.size());)one(k);});for(auto& q:t)q.join();int many=0;for(auto& q:all)if(q.nx){add(std::move(q));++many;}std::fprintf(stderr,"rock: snow round the ways in %d tiles\n",many);
    }
    // ---- Looking at it
    void around(const Piece& q,P& lo,P& hi)const{lo={1e9,1e9,1e9};hi=lo*-1.;for(int i=0;i<8;++i){const P p{q.c.x+(i&1?q.hi.x:q.lo.x),q.c.y+(i&2?q.hi.y:q.lo.y),q.c.z+(i&4?q.hi.z:q.lo.z)},a=q.u*p.x+q.v*p.y+q.w*p.z;lo={std::min(lo.x,a.x),std::min(lo.y,a.y),std::min(lo.z,a.z)};hi={std::max(hi.x,a.x),std::max(hi.y,a.y),std::max(hi.z,a.z)};}}
    static int build(Tree& g,int a,int b,const std::vector<P>& l,const std::vector<P>& h){
        auto& node=g.node;auto& order=g.order;        const int me=int(node.size());node.push_back({});Node n;n.lo={1e9,1e9,1e9};n.hi=n.lo*-1.;n.a=a;n.b=b;for(int i=a;i<b;++i){const P p=l[size_t(order[size_t(i)])],q=h[size_t(order[size_t(i)])];n.lo={std::min(n.lo.x,p.x),std::min(n.lo.y,p.y),std::min(n.lo.z,p.z)};n.hi={std::max(n.hi.x,q.x),std::max(n.hi.y,q.y),std::max(n.hi.z,q.z)};}
        if(b-a>3){const bool x=n.hi.x-n.lo.x>n.hi.z-n.lo.z;const int m=(a+b)/2;std::nth_element(order.begin()+a,order.begin()+m,order.begin()+b,[&](int p,int q){const double e=x?l[size_t(p)].x+h[size_t(p)].x:l[size_t(p)].z+h[size_t(p)].z,f=x?l[size_t(q)].x+h[size_t(q)].x:l[size_t(q)].z+h[size_t(q)].z;return e<f||(e==f&&p<q);});n.left=build(g,a,m,l,h);n.right=build(g,m,b,l,h);}
        node[size_t(me)]=n;return me;
    }
    // The same order of pieces, halved three times for each node. The boxes stand 2 mm out, more than floats lose here.
    static int widen(Tree& g,int a,int b,const std::vector<P>& l,const std::vector<P>& h){
        const int me=int(g.wide.size());g.wide.push_back({});std::array<std::array<int,2>,8> r{};int n=1;r[0]={a,b};for(int pass=0;pass<3;++pass)for(int k=0,m=n;k<m;++k){const int p=r[size_t(k)][0],q=r[size_t(k)][1];if(q-p<2)continue;const int c=(p+q)/2;r[size_t(k)]={p,c};r[size_t(n++)]={c,q};}
        Wide w;for(int k=0;k<8;++k){w.kid[k]=0;P lo{1e30,1e30,1e30},hi=lo*-1.;if(k<n){const int p=r[size_t(k)][0],q=r[size_t(k)][1];for(int i=p;i<q;++i){const P& e=l[size_t(g.order[size_t(i)])];const P& f=h[size_t(g.order[size_t(i)])];lo={std::min(lo.x,e.x),std::min(lo.y,e.y),std::min(lo.z,e.z)};hi={std::max(hi.x,f.x),std::max(hi.y,f.y),std::max(hi.z,f.z)};}w.kid[k]=q-p<2?~g.order[size_t(p)]:widen(g,p,q,l,h);}
            const double e[3]={lo.x,lo.y,lo.z},f[3]={hi.x,hi.y,hi.z};for(int x=0;x<3;++x){w.lo[x][k]=float(e[x])-.002f;w.hi[x][k]=float(f[x])+.002f;}}
        g.wide[size_t(me)]=w;return me;
    }
    void ready(){std::call_once(once,[&]{{std::vector<int> kind;for(size_t i=0;i<piece.size();++i){Piece& q=piece[i];q.squares();const auto same=[](P a,P b){return a.x==b.x&&a.y==b.y&&a.z==b.z;};size_t k=0;for(;k<kind.size();++k){const Piece& e=piece[size_t(kind[k])];if(same(e.u,q.u)&&same(e.v,q.v)&&same(e.w,q.w))break;}if(k==kind.size())kind.push_back(int(i));q.frame=int(k);}}
        std::vector<P> l(piece.size()),h(piece.size());for(size_t i=0;i<piece.size();++i){around(piece[i],l[i],h[i]);seen.order.push_back(int(i));if(piece[i].shade)shades.order.push_back(int(i));}for(Tree* g:{&seen,&shades})if(!g->order.empty()){build(*g,0,int(g->order.size()),l,h);widen(*g,0,int(g->order.size()),l,h);}size_t bytes=0;for(const auto& q:piece)bytes+=4*(q.deep.size()+q.base.size());std::fprintf(stderr,"rock: snow lies in %zu pieces, %.1f MB\n",piece.size(),bytes/1e6);});}
    // Height of the lying snow at x,z for feet, from the same maps the eye sees; none where there is none. Roofs are left out.
    double floorAt(double x,double z,double none)const{
        double best=none;for(const Piece& q:piece){if(q.round)continue;const P p=q.in({x,0,z})-q.c;const double a=(p.x-q.x0)/q.step,b=(p.z-q.z0)/q.step;if(a<0||b<0||a>q.nx-1.001||b>q.nz-1.001)continue;
            const double t=q.field?q.soft(a,b):q.map(q.deep,a,b);if(t>0)best=std::max(best,q.map(q.base,a,b)+t);}
        return best;
    }
    static double enters(const Node& n,P o,P i,double from,double far){const double ax=(n.lo.x-o.x)*i.x,bx=(n.hi.x-o.x)*i.x,ay=(n.lo.y-o.y)*i.y,by=(n.hi.y-o.y)*i.y,az=(n.lo.z-o.z)*i.z,bz=(n.hi.z-o.z)*i.z;const double a=std::max({std::min(ax,bx),std::min(ay,by),std::min(az,bz),from}),b=std::min({std::max(ax,bx),std::max(ay,by),std::max(az,bz),far});return a<=b?a:1e30;}
#ifdef CIV_SUNTEST
    struct ShadeTest {std::atomic<long long> rays{0},told{0},wrong{0};~ShadeTest(){std::fprintf(stderr,"SNOWSHADE: %lld yes/no rays close over snow, %lld told free without a step, %lld answers differ\n",rays.load(),told.load(),wrong.load());}};
    static ShadeTest& shadeTest(){static ShadeTest t;return t;}
#endif
    // Which piece wins does not depend on the order in which they are asked, as long as the winner's last step ends before every other hit begins. Where two run into each other, asked() decides as it always did.
    bool trace(P o,P d,double from,double far,double pixel,Hit* h){
        ready();static const bool all_=[]{const char* v=std::getenv("PERI_ROCK_SNOWSHADE");return v&&std::atoi(v)==1;}();const Tree& g=h||all_?seen:shades;if(g.node.empty())return false;
        const auto turn=[](double v){return 1/(std::abs(v)<1e-12?std::copysign(1e-12,v):v);};const P i{turn(d.x),turn(d.y),turn(d.z)};const double s0=enters(g.node[0],o,i,from,far);if(s0>1e29)return false;      // floats count from where the ray enters the box of all snow
        const double from3[3]={o.x+d.x*s0,o.y+d.y*s0,o.z+d.z*s0},turn3[3]={i.x,i.y,i.z};__m256 O[3],I[3];for(int x=0;x<3;++x){O[x]=_mm256_set1_ps(float(from3[x]));I[x]=_mm256_set1_ps(float(turn3[x]));}
        struct Go {float t;int id;};Go st[192];int n=0;st[n++]={0.f,0};double lim=1e300;float reach=float(std::min(far-s0,1e29))*1.000001f+.001f;Piece::Found best;int who=-1,frame=-1;P a,b;
        while(n){const Go q=st[--n];if(q.t>reach)continue;
            if(q.id<0){const Piece& p=piece[size_t(~q.id)];if(p.frame!=frame){a=p.in(o);b=p.in(d);frame=p.frame;}Piece::Found f;if(!p.find(a-p.c,b,from,far,pixel,h!=nullptr,lim,f))continue;if(!h)return true;
                if(who<0||f.s<best.t){best=f;who=~q.id;lim=f.s;reach=std::min(reach,float(f.s-s0)*1.000001f+.001f);}else if(!(best.s<f.t))return asked(g,o,d,from,far,pixel,h);continue;}
            const Wide& w=g.wide[size_t(q.id)];__m256 in=_mm256_setzero_ps(),out=_mm256_set1_ps(reach);for(int x=0;x<3;++x){const bool back=turn3[x]<0;in=_mm256_max_ps(in,_mm256_mul_ps(_mm256_sub_ps(_mm256_loadu_ps(back?w.hi[x]:w.lo[x]),O[x]),I[x]));out=_mm256_min_ps(out,_mm256_mul_ps(_mm256_sub_ps(_mm256_loadu_ps(back?w.lo[x]:w.hi[x]),O[x]),I[x]));}
            unsigned met=unsigned(_mm256_movemask_ps(_mm256_cmp_ps(in,out,_CMP_LE_OQ)));if(!met)continue;float t[8];_mm256_storeu_ps(t,in);const int low=n;
            for(;met;met&=met-1){const int k=__builtin_ctz(met);int at=n++;for(;at>low&&st[at-1].t<t[k];--at)st[at]=st[at-1];st[at]={t[k],w.kid[k]};}}      // the nearest on top
        if(who<0)return false;const Piece& p=piece[size_t(who)];Hit r;p.tell(p.in(o)-p.c,p.in(d),pixel,best,&r);*h=r;h->normal=p.u*r.normal.x+p.v*r.normal.y+p.w*r.normal.z;h->at=o+d*r.t;return true;
    }
    bool asked(const Tree& g,P o,P d,double from,double far,double pixel,Hit* h)const{
        const auto& node=g.node;const auto& order=g.order;const auto turn=[](double v){return 1/(std::abs(v)<1e-12?std::copysign(1e-12,v):v);};const P i{turn(d.x),turn(d.y),turn(d.z)};int st[48],n=0;st[n++]=0;bool any=false;
        while(n){const Node& q=node[size_t(st[--n])];if(enters(q,o,i,from,far)>1e29)continue;
            if(q.left<0){for(int k=q.a;k<q.b;++k){const Piece& p=piece[size_t(order[size_t(k)])];Hit r;if(!p.trace(p.in(o)-p.c,p.in(d),from,far,pixel,h?&r:nullptr))continue;if(!h)return true;far=r.t;*h=r;h->normal=p.u*r.normal.x+p.v*r.normal.y+p.w*r.normal.z;h->at=o+d*r.t;any=true;}continue;}
            const double a=enters(node[size_t(q.left)],o,i,from,far),b=enters(node[size_t(q.right)],o,i,from,far);const bool first=a<=b;if((first?b:a)<1e29)st[n++]=first?q.right:q.left;if((first?a:b)<1e29)st[n++]=first?q.left:q.right;}
        return any;
    }
};
inline std::shared_ptr<SnowCover> snowOf(unsigned seed){static std::mutex one;static std::map<std::string,std::shared_ptr<SnowCover>> all;std::lock_guard<std::mutex> hold(one);auto& q=all[siteKey(seed)];if(!q)q=std::make_shared<SnowCover>();return q;}
}
