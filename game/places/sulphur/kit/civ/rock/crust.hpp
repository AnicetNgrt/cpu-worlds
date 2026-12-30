#pragma once
// COOLED LAVA CRUST as one drawn surface: plates that froze, broke and were pushed over each other, ropes where the skin was still soft,
// climbing against what stands in its way. One height field per place; the maker of the city and the picture use the same plan.
#include "ground.hpp"
#include <cstring>
#include <functional>
#include <immintrin.h>
#include <memory>
#include <mutex>
#include <thread>
#ifndef CRUST_NEAR
#define CRUST_NEAR .05      // how near to the surface the search for the hit ends, in pixels
#endif
namespace civ::rock {
// The eight corners of the cube are hashed side by side: the same steps in the same order as one after another, so the same number to the last bit.
__attribute__((target("avx512f,avx512dq"))) inline double noise3(double x,double y,double z,unsigned seed){      // smooth, 0..1, one wave per metre
    const uint64_t A=0x9e3779b97f4a7c15ull,B=0xc2b2ae3d27d4eb4full,C=0x165667b19e3779f9ull;
    const double fx=std::floor(x),fy=std::floor(y),fz=std::floor(z);const auto e=[](double t){return t*t*(3-2*t);};const double a=e(x-fx),b=e(y-fy),c=e(z-fz);
    const uint64_t i=uint64_t(int64_t(fx))*A,j=uint64_t(int64_t(fy))*B,k=uint64_t(int64_t(fz))*C^uint64_t(seed)*0x27d4eb2f165667c5ull,l=(uint64_t(int64_t(fz))*C+C)^uint64_t(seed)*0x27d4eb2f165667c5ull,I=i+A,J=j+B;
    // Lanes 0..3 the near corners in x, 4..7 the far ones; in each four: y, y+1, y, y+1 at z, z, z+1, z+1.
    __m512i q=_mm512_xor_si512(_mm512_setr_epi64(i,i,i,i,I,I,I,I),_mm512_xor_si512(_mm512_setr_epi64(j,J,j,J,j,J,j,J),_mm512_setr_epi64(k,k,l,l,k,k,l,l)));
    q=_mm512_mullo_epi64(_mm512_xor_si512(q,_mm512_srli_epi64(q,31)),_mm512_set1_epi64(0xbf58476d1ce4e5b9ull));q=_mm512_mullo_epi64(_mm512_xor_si512(q,_mm512_srli_epi64(q,29)),_mm512_set1_epi64(0x94d049bb133111ebull));
    const __m512d h=_mm512_mul_pd(_mm512_cvtepu64_pd(_mm512_srli_epi64(_mm512_xor_si512(q,_mm512_srli_epi64(q,32)),11)),_mm512_set1_pd(0x1p-53));
    const __m256d p=_mm512_castpd512_pd256(h),r=_mm256_add_pd(p,_mm256_mul_pd(_mm256_sub_pd(_mm512_extractf64x4_pd(h,1),p),_mm256_set1_pd(a)));
    alignas(32) double s[4];_mm256_store_pd(s,r);const double u=s[0]+(s[1]-s[0])*b,v=s[2]+(s[3]-s[2])*b;return u+(v-u)*c;
}
// Relief of the frozen skin at one point, metres, mean near 0. Plates of about `size`; how: 0 broken plates, 1 ropes.
struct Skin {double h=0,crack=0,rope=0,pick=0,edge=0,x=0,z=0,along=0;};      // pick: this plate's own number; edge: metres to its rim; x, z: from its middle; along: its slope
inline Skin skinAt(double x,double z,double size,double wave,unsigned seed){
    const double X=x+size*.55*(noise3(x/size*.8,1.5,z/size*.8,seed)-.5)+.16*size*(noise3(x/size*3.7,2.5,z/size*3.7,seed)-.5),Z=z+size*.55*(noise3(x/size*.8,7.5,z/size*.8,seed)-.5)+.16*size*(noise3(x/size*3.7,8.5,z/size*3.7,seed)-.5);
    const int I=int(std::floor(X/size)),J=int(std::floor(Z/size));const auto r=[&](int i,int j,unsigned k){uint32_t q=uint32_t(i)*0x9e3779b1u^uint32_t(j)*0x85ebca6bu^(k*31+seed)*0xc2b2ae35u;q^=q>>15;q*=0x2c1b3c6du;q^=q>>12;q*=0x297a2d39u;q^=q>>15;return q/4294967296.;};
    double best=1e9,next=1e9,x0=0,z0=0;int ci=0,cj=0;for(int j=J-1;j<=J+1;++j)for(int i=I-1;i<=I+1;++i){const double a=X-(i+.12+.76*r(i,j,1))*size,b=Z-(j+.12+.76*r(j,i,2))*size,d=std::hypot(a,b);if(d<best){next=best;best=d;x0=a;z0=b;ci=i;cj=j;}else next=std::min(next,d);}
    Skin s;s.pick=r(ci,cj,9);s.x=x0;s.z=z0;s.edge=(next-best)*.5;const double edge=(next-best)*.5,tilt=6.2832*r(ci,cj,3),lean=.03+.17*std::pow(r(ci,cj,4),2.),along=x0*std::cos(tilt)+z0*std::sin(tilt);s.along=along;
    s.h=along*lean+size*.07*(r(ci,cj,5)-.45);const double wide=size*(.018+.035*r(cj,ci,6));s.crack=std::exp(-edge/wide);
    s.h+=size*.055*std::exp(-std::pow((edge-3*wide)/(2.2*wide),2))*r(ci,cj,7)-size*.10*s.crack;                       // rims pushed up, and the gap between
    if(r(ci,cj,8)<.46){wave*=.55+1.5*std::pow(r(cj,ci,10),1.6);const double bow=2.6*(r(ci,cj,11)-.42),skew=.8*(r(cj,ci,12)-.5),torn=std::clamp((noise3(x/(size*.33),z/(size*.33),6.5,seed+77)-.36)*5,0.,1.),across=-x0*std::sin(tilt)+z0*std::cos(tilt),g=(along+bow*across*across/size+skew*across+1.7*wave*(noise3(x/wave*.35,3.5,z/wave*.35,seed)-.5))/wave,f=2*std::abs(g-std::floor(g)-.5),k=std::clamp(edge/(size*.09)-.4,0.,1.)*std::clamp(1.4-2.2*std::abs(across)/size,0.,1.)*torn;s.rope=k*(std::sqrt(std::max(0.,1-f*f))-.785);s.h+=.30*wave*s.rope;}
    return s;
}
// A floe's side: it rises over a few cells of the grid. A jump from one cell to the next would stand there as a comb of spikes.
inline double rimUp(double in,double wide){const double t=std::clamp(in/wide,0.,1.);return t*t*(3-2*t);}
struct Crust {
    int N;double cell,half,cx,cz;std::vector<float> h,old;struct Range {float lo,hi;};std::vector<std::vector<Range>> level;double most=.45,spare=0;      // most: no octave reaches further than this from the grid. spare: so much higher are the boxes drawn than the surface can stand; a ray that stays above that meets nothing
    double top=-1e9,low=1e9;unsigned seed;
    struct Hit {double t;P at,flat,normal;double old,fine;};
    // thick(x,z,age): height of the finished surface; age 0 fresh .. 1 old and grey. Below the ground or the lake it is simply not seen.
    Crust(int n,double half_,double x,double z,unsigned s,const std::function<double(double,double,double&)>& height):N(n),most(std::min(.45,.151*std::max(.5,4*half_/n)+1e-6)),spare(std::max(0.,.24-most)),cell(2*half_/n),half(half_),cx(x),cz(z),h(size_t(n)*n),old(size_t(n)*n),seed(s){
        const auto part=[&](int a,int e){for(int j=a;j<e;++j)for(int i=0;i<N;++i){double age=0;h[size_t(j)*N+i]=float(height(cx-half+i*cell,cz-half+j*cell,age));old[size_t(j)*N+i]=float(age);}};
        std::vector<std::thread> t;for(int k=0;k<8;++k)t.emplace_back(part,N*k/8,N*(k+1)/8);for(auto& q:t)q.join();
        int m=N/4;std::vector<Range> leaf(size_t(m)*m);for(int j=0;j<m;++j)for(int i=0;i<m;++i){Range r{1e9f,-1e9f};for(int b=-1;b<6;++b)for(int a=-1;a<6;++a){const float v=h[size_t(std::clamp(4*j+b,0,N-1))*N+std::clamp(4*i+a,0,N-1)];r.lo=std::min(r.lo,v);r.hi=std::max(r.hi,v);}const float more=.27f*(r.hi-r.lo)+.25f;leaf[size_t(j)*m+i]={r.lo-more,r.hi+more};top=std::max(top,double(r.hi+more));low=std::min(low,double(r.lo-more));}
        level.push_back(std::move(leaf));for(m/=2;m>=1;m/=2){const auto& p=level.back();std::vector<Range> q(size_t(m)*m);for(int j=0;j<m;++j)for(int i=0;i<m;++i){Range r{1e9f,-1e9f};for(int b=0;b<2;++b)for(int a=0;a<2;++a){const Range& e=p[size_t(2*j+b)*2*m+2*i+a];r.lo=std::min(r.lo,e.lo);r.hi=std::max(r.hi,e.hi);}q[size_t(j)*m+i]=r;}level.push_back(std::move(q));}
    }
    double grid(double x,double z,double* gx=nullptr,double* gz=nullptr,double* age=nullptr)const{
        const double a=std::clamp((x-cx+half)/cell,1.,N-2.001),b=std::clamp((z-cz+half)/cell,1.,N-2.001);const int i=int(a),j=int(b);const double u=a-i,v=b-j;if(age)*age=old[size_t(j)*N+i];
        const auto w=[](double t,double* q,double* g){q[0]=((2-t)*t-1)*t/2;q[1]=((3*t-5)*t*t+2)/2;q[2]=((4-3*t)*t+1)*t/2;q[3]=(t-1)*t*t/2;g[0]=(4*t-3*t*t-1)/2;g[1]=(9*t*t-10*t)/2;g[2]=(8*t-9*t*t+1)/2;g[3]=(3*t*t-2*t)/2;};
        double wu[4],gu[4],wv[4],gv[4];w(u,wu,gu);w(v,wv,gv);double y=0,dx=0,dz=0;for(int q=0;q<4;++q){const float* p=&h[size_t(j+q-1)*N+i-1];double r=0,s=0;for(int k=0;k<4;++k){r+=p[k]*wu[k];s+=p[k]*gu[k];}y+=r*wv[q];dx+=s*wv[q];dz+=r*gv[q];}
        if(gx)*gx=dx/cell;if(gz)*gz=dz/cell;return y;
    }
    // The height alone, for the yes-or-no questions and every step of a search: the same spline, four columns at a time, without the slopes.
    typedef double Four __attribute__((vector_size(32)));
    double value(double x,double z)const{
        const double a=std::clamp((x-cx+half)/cell,1.,N-2.001),b=std::clamp((z-cz+half)/cell,1.,N-2.001);const int i=int(a),j=int(b);const double t=a-i,v=b-j;const float* p=&h[size_t(j-1)*N+i-1];
        // The same products and sums in the same order as grid(), so the same number to the last bit: one lane a row.
        typedef float Half __attribute__((vector_size(16)));const auto row=[&](int q){Half f;std::memcpy(&f,p+size_t(q)*N,16);return __builtin_convertvector(f,Four);};const Four a0=row(0),a1=row(1),a2=row(2),a3=row(3);
        const Four l0=__builtin_shufflevector(a0,a1,0,4,2,6),l1=__builtin_shufflevector(a0,a1,1,5,3,7),l2=__builtin_shufflevector(a2,a3,0,4,2,6),l3=__builtin_shufflevector(a2,a3,1,5,3,7);
        const Four r=__builtin_shufflevector(l0,l2,0,1,4,5)*(((2-t)*t-1)*t/2)+__builtin_shufflevector(l1,l3,0,1,4,5)*(((3*t-5)*t*t+2)/2)+__builtin_shufflevector(l0,l2,2,3,6,7)*(((4-3*t)*t+1)*t/2)+__builtin_shufflevector(l1,l3,2,3,6,7)*((t-1)*t*t/2);
        return r[0]*(((2-v)*v-1)*v/2)+r[1]*(((3*v-5)*v*v+2)/2)+r[2]*(((4-3*v)*v+1)*v/2)+r[3]*((v-1)*v*v/2);
    }
    // Finer than the grid: broken edges and blisters. Every octave leaves when it is finer than the pixel.
    double rough(P p,double px)const{double s=0,size=std::max(.5,2*cell),a=.16*size;for(int i=0;i<7&&size>.006;++i){const double keep=std::clamp(1.6-2.2*px/size,0.,1.);if(keep<=0)break;const double n=noise3(p.x/size+i*13.7,p.y/size,p.z/size,seed+unsigned(i));s+=keep*a*(i<2?.5-std::abs(2*n-1):n-.5);size*=.45;a*=.47;}return s;}
    double gap(P p,double px)const{const double y=p.y-value(p.x,p.z);return std::abs(y)>.45?y:y-rough(p,px);}
    // gap(p,px)<=0, the same answer without the whole relief: an octave is only computed while those still missing could turn it round. Every one lies within half its strength.
    bool under(P p,double px)const{
        const double y=p.y-value(p.x,p.z);if(std::abs(y)>most)return y<=0;
        double size=std::max(.5,2*cell),a=.16*size,part[7],wide[7],rest=0;int n=0;for(int i=0;i<7&&size>.006;++i){const double keep=std::clamp(1.6-2.2*px/size,0.,1.);if(keep<=0)break;part[n]=keep*a;wide[n++]=size;rest+=keep*a*.5;size*=.45;a*=.47;}
        double s=0;for(int i=0;i<n;++i){if(y>s+rest+1e-9)return false;if(y<s-rest-1e-9)return true;const double k=noise3(p.x/wide[i]+i*13.7,p.y/wide[i],p.z/wide[i],seed+unsigned(i));s+=part[i]*(i<2?.5-std::abs(2*k-1):k-.5);rest-=part[i]*.5;}
        return y-s<=0;
    }
    bool trace(P o,P d,double from,double far,double pixel,Hit* out)const{
        struct Item {int l,i,j;double a,b;};Item st[96];int n=0;const int top_=int(level.size())-1;const int M=N/4;const auto span=[&](int l,int i,int j,double& a,double& b){
            const double s=4*cell*(1<<l);const Range& r=level[size_t(l)][size_t(j)*(M>>l)+i];const double lo[3]={cx-half+i*s,r.lo,cz-half+j*s},hi[3]={cx-half+(i+1)*s,r.hi,cz-half+(j+1)*s},p[3]={o.x,o.y,o.z},v[3]={d.x,d.y,d.z};a=from;b=far;
            for(int k=0;k<3;++k){if(std::abs(v[k])<1e-12){if(p[k]<lo[k]||p[k]>hi[k])return false;continue;}double e=(lo[k]-p[k])/v[k],f=(hi[k]-p[k])/v[k];if(e>f)std::swap(e,f);a=std::max(a,e);b=std::min(b,f);}return a<=b;};
        const auto over=[](double v){return 1/(std::abs(v)<1e-12?std::copysign(1e-12,v):v);};const double ix=over(d.x),iy=over(d.y),iz=over(d.z);Item root{top_,0,0,0,0};if(!span(top_,0,0,root.a,root.b))return false;
        // As in blocks(): not from the whole field down, but from the finest boxes of which two by two hold the ray's way through it. Most rays are short. Nearest last on the pile.
        {const double s=4*cell,in=root.a,end=root.b,xa=(std::min(o.x+d.x*in,o.x+d.x*end)-cx+half-1e-6)/s,xb=(std::max(o.x+d.x*in,o.x+d.x*end)-cx+half+1e-6)/s,za=(std::min(o.z+d.z*in,o.z+d.z*end)-cz+half-1e-6)/s,zb=(std::max(o.z+d.z*in,o.z+d.z*end)-cz+half+1e-6)/s;const auto cut=[&](double v){return int(std::clamp(v,0.,M-1.));};
            int l0=0,i0=cut(xa),i1=cut(xb),j0=cut(za),j1=cut(zb);while(l0<top_&&(i1-i0>1||j1-j0>1)){++l0;i0>>=1;i1>>=1;j0>>=1;j1>>=1;}
            for(int j=j0;j<=j1;++j)for(int i=i0;i<=i1;++i){Item c{l0,i,j,0,0};if(!span(l0,i,j,c.a,c.b)||std::min(o.y+d.y*c.a,o.y+d.y*c.b)>level[size_t(l0)][size_t(j)*(M>>l0)+i].hi-spare+1e-9)continue;int w=n++;while(w>0&&st[w-1].a<c.a){st[w]=st[w-1];--w;}st[w]=c;}
            if(!n)return false;}
        const bool above=!under(o+d*from,pixel*from);
        while(n){
            Item q=st[--n];if(q.l>0){
                // The four boxes below share their planes: three across x and three across z, one reciprocal each. A hair wider than exact; what a leaf really covers is asked exactly.
                const int l=q.l-1;const double s=4*cell*(1<<l);double x[3],z[3];for(int k=0;k<3;++k){x[k]=(cx-half+(2*q.i+k)*s-o.x)*ix;z[k]=(cz-half+(2*q.j+k)*s-o.z)*iz;}
                const Range* const at=&level[size_t(l)][size_t(2*q.j)*(M>>l)+2*q.i];Item c[4];int m=0;for(int k=0;k<4;++k){
                    const int i=k&1,j=k>>1;const Range& r=at[size_t(j)*(M>>l)+i];const double y0=(r.lo-o.y)*iy,y1=(r.hi-o.y)*iy;
                    const double e=std::max(std::max(std::min(x[i],x[i+1]),std::min(z[j],z[j+1])),std::max(std::min(y0,y1),from)),f=std::min(std::min(std::max(x[i],x[i+1]),std::max(z[j],z[j+1])),std::min(std::max(y0,y1),far));
                    if(e<=f+1e-9*(1+std::abs(f))&&std::min(o.y+d.y*e,o.y+d.y*f)<=r.hi-spare){int w=m++;while(w>0&&c[w-1].a<e){c[w]=c[w-1];--w;}c[w]=Item{l,2*q.i+i,2*q.j+j,e,f};}}
                for(int k=0;k<m;++k)st[n++]=c[k];continue;}
            if(!span(0,q.i,q.j,q.a,q.b))continue;if(std::min(o.y+d.y*q.a,o.y+d.y*q.b)>level[0][size_t(q.j)*M+q.i].hi-spare)continue;
            const double px=std::max(out?.002:.12,pixel*q.a);const int steps=out?std::clamp(int((q.b-q.a)/std::max(cell*.5,px))+2,3,px>.3?6:18):std::clamp(int((q.b-q.a)/(1.5*cell))+1,2,5);double a=q.a;bool ua=under(o+d*a,px);
            if(above&&ua&&q.a>from+1e-6){if(out)fill(*out,o+d*a,a,px);return true;}     // came in below the surface: between two cells, so this is it
            for(int k=1;k<=steps;++k){const double b=q.a+(q.b-q.a)*k/steps;const bool ub=under(o+d*b,px);
                if(!ua&&ub){if(!out)return true;double p=a,r=b,gp=gap(o+d*a,px),gr=gap(o+d*b,px);for(int m=0;m<7;++m){const double t=p+(r-p)*std::clamp(gp/(gp-gr),.08,.92),g=gap(o+d*t,px);if(std::abs(g)<CRUST_NEAR*px){r=t;break;}if(g>0){p=t;gp=g;}else{r=t;gr=g;}}if(out)fill(*out,o+d*r,r,px);return true;}
                a=b;ua=ub;}
        }
        return false;
    }
    // Yes or no: is anything in the way? The same answer as trace(...,nullptr), for the nine of ten rays that only ask for shadow. The order does not matter, so
    // the leaf that stopped the last ray of a similar direction comes first, and a ray that dips below everything a box holds has met its surface without looking further down.
    bool blocks(P o,P d,double from,double far,double pixel)const{
        const int M=N/4,top_=int(level.size())-1;const auto over=[](double v){return 1/(std::abs(v)<1e-12?std::copysign(1e-12,v):v);};const double ix=over(d.x),iy=over(d.y),iz=over(d.z);
        double in,end;{const double x0=(cx-half-o.x)*ix,x1=(cx+half-o.x)*ix,z0=(cz-half-o.z)*iz,z1=(cz+half-o.z)*iz,y0=(low-o.y)*iy,y1=(top-o.y)*iy;const double e=std::max(std::max(std::min(x0,x1),std::min(z0,z1)),std::max(std::min(y0,y1),from)),f=std::min(std::min(std::max(x0,x1),std::max(z0,z1)),std::min(std::max(y0,y1),far));if(e>f+1e-9*(1+std::abs(f)))return false;in=e;end=f;}
        // Not from the whole field down: from the finest boxes of which two by two hold the ray's way through it. Most rays that ask are far above the crust (lamps, walls, people): they end here.
        struct Item {int l,i,j;};Item st[96];int n=0;double low_[4];int l0=0;
        {const double s=4*cell,xa=(std::min(o.x+d.x*in,o.x+d.x*end)-cx+half-1e-6)/s,xb=(std::max(o.x+d.x*in,o.x+d.x*end)-cx+half+1e-6)/s,za=(std::min(o.z+d.z*in,o.z+d.z*end)-cz+half-1e-6)/s,zb=(std::max(o.z+d.z*in,o.z+d.z*end)-cz+half+1e-6)/s;const auto cut=[&](double v){return int(std::clamp(v,0.,M-1.));};
            int i0=cut(xa),i1=cut(xb),j0=cut(za),j1=cut(zb);while(l0<top_&&(i1-i0>1||j1-j0>1)){++l0;i0>>=1;i1>>=1;j0>>=1;j1>>=1;}
            const double S=s*(1<<l0),y0=o.y+d.y*in,y1=o.y+d.y*end;if(std::min(y0,y1)>top)return false;
            for(int j=j0;j<=j1;++j)for(int i=i0;i<=i1;++i){const Range& r=level[size_t(l0)][size_t(j)*(M>>l0)+i];const double x0=(cx-half+i*S-o.x)*ix,x1=(cx-half+(i+1)*S-o.x)*ix,z0=(cz-half+j*S-o.z)*iz,z1=(cz-half+(j+1)*S-o.z)*iz,e=std::max(std::max(std::min(x0,x1),std::min(z0,z1)),from),f=std::min(std::min(std::max(x0,x1),std::max(z0,z1)),far);if(e>f+1e-9*(1+std::abs(f)))continue;
                const double least=std::min(o.y+d.y*e,o.y+d.y*f);if(least>r.hi-spare+1e-6)continue;low_[n]=e<=f&&least<r.lo-1e-6;st[n++]={l0,i,j};}}
        if(!n)return false;
        const bool above=!under(o+d*from,pixel*from);if(above)for(int k=0;k<n;++k)if(low_[k])return true;
        const auto leaf=[&](int i,int j){
            const double s=4*cell;const Range& r=level[0][size_t(j)*M+i];const double lo[3]={cx-half+i*s,r.lo,cz-half+j*s},hi[3]={cx-half+(i+1)*s,r.hi,cz-half+(j+1)*s},p[3]={o.x,o.y,o.z},v[3]={d.x,d.y,d.z};double a=from,b=far;
            for(int k=0;k<3;++k){if(std::abs(v[k])<1e-12){if(p[k]<lo[k]||p[k]>hi[k])return false;continue;}double e=(lo[k]-p[k])/v[k],f=(hi[k]-p[k])/v[k];if(e>f)std::swap(e,f);a=std::max(a,e);b=std::min(b,f);}if(a>b||std::min(o.y+d.y*a,o.y+d.y*b)>r.hi-spare)return false;
            const double px=std::max(.12,pixel*a);const int steps=std::clamp(int((b-a)/(1.5*cell))+1,2,5);bool ua=under(o+d*a,px);if(above&&ua&&a>from+1e-6)return true;
            for(int k=1;k<=steps;++k){const bool ub=under(o+d*(a+(b-a)*k/steps),px);if(!ua&&ub)return true;ua=ub;}return false;};
        struct Last {const Crust* of=nullptr;int i=0,j=0;};static thread_local Last last[64];Last& was=last[(d.x>0)|(d.z>0)<<1|(std::abs(d.x)>std::abs(d.z))<<2|std::clamp(int(d.y*8),0,7)<<3];
        if(was.of==this&&was.i<M&&was.j<M&&leaf(was.i,was.j))return true;
        while(n){
            const Item q=st[--n];if(!q.l){if(leaf(q.i,q.j)){was={this,q.i,q.j};return true;}continue;}
            const int l=q.l-1;const double s=4*cell*(1<<l);double x[3],z[3];for(int k=0;k<3;++k){x[k]=(cx-half+(2*q.i+k)*s-o.x)*ix;z[k]=(cz-half+(2*q.j+k)*s-o.z)*iz;}
            const Range* const at=&level[size_t(l)][size_t(2*q.j)*(M>>l)+2*q.i];for(int k=0;k<4;++k){
                const int i=k&1,j=k>>1;const double e=std::max(std::max(std::min(x[i],x[i+1]),std::min(z[j],z[j+1])),from),f=std::min(std::min(std::max(x[i],x[i+1]),std::max(z[j],z[j+1])),far);if(e>f+1e-9*(1+std::abs(f)))continue;
                const Range& r=at[size_t(j)*(M>>l)+i];const double ye=o.y+d.y*e,yf=o.y+d.y*f,least=std::min(ye,yf);if(least>r.hi-spare+1e-6)continue;
                if(least<r.lo-1e-6){if(above&&e<=f)return true;if(std::max(ye,yf)<r.lo-1e-6)continue;}
                st[n++]={l,2*q.i+i,2*q.j+j};}
        }
        return false;
    }
    void fill(Hit& q,P p,double t,double px)const{
        double gx,gz;grid(p.x,p.z,&gx,&gz,&q.old);q.t=t;q.at=p;q.flat=P{-gx,1,-gz}.unit();const double e=std::max(.008,px*.6),r=rough(p,px);q.fine=r;
        const P g{(rough({p.x+e,p.y,p.z},px)-r)/e,(rough({p.x,p.y+e,p.z},px)-r)/e,(rough({p.x,p.y,p.z+e},px)-r)/e};q.normal=P{-gx-g.x,1-g.y,-gz-g.z}.unit();
    }
};
// ---- the two feet of the lava bridge. Same numbers, in the same order, as the bridge itself draws them.
struct BridgePlan {
    Dice d;double W,half,rib,zr,big,l,x1,x2,wall,foot;
    BridgePlan(const Record& g,unsigned s):d(s*7919ull+3){W=g.wide;half=d.of(27,33);rib=std::clamp(W/110,13.,22.);zr=half+rib/2+1.5;wall=std::min(g.left,g.right);big=W*d.of(.40,.47);l=(W-big)*d.of(.42,.58);x1=-W/2+l;x2=x1+big;foot=std::max(16.,big/18);}
};
inline std::shared_ptr<Crust> bridgeCrust(const Record& g,unsigned seed,int which){
    const BridgePlan p(g,seed);const double x0=which?p.x2:p.x1,hx=p.foot*.5,hz=p.zr-p.rib*.4+p.rib*.5;const unsigned s=seed*31+unsigned(which)*7+3;
    const auto land=std::make_shared<Record>(g);
    return std::make_shared<Crust>(1024,172.,x0,0.,s,[=](double x,double z,double& age){
        const double a=std::max(0.,std::abs(x-x0)-hx),b=std::max(0.,std::abs(z)-hz),d=std::hypot(a,b),w=std::atan2(z/hz,(x-x0)/hx);
        const double R=42+34*noise3(1.6*std::cos(w)+5,1.6*std::sin(w)+5,which*3.+.5,s)+16*noise3(5*std::cos(w)+9,5*std::sin(w)+9,which*3.+.5,s+3)+7*(noise3(x/9,z/9,.5,s+4)-.5),t=d/R;age=std::clamp(1.15-t,0.,1.);
        const double plate=8.0*(1-std::pow(std::min(t,1.6),3))+1.2,climb=11*std::exp(-d/9),steps=1.5*(std::floor(2.6*(1-t)+.6*noise3(x/14,z/14,1.5,s+5))*.5);const Skin q=skinAt(x,z,7.5,.85,s+6);
        // It ends in floes. A plate is there or it has gone, as a whole; towards the rim the gaps grow wide and the lake itself glows in them. Against the pier the plates stand on end.
        const double c=std::hypot(std::max(0.,std::abs(x-q.x-x0)-hx),std::max(0.,std::abs(z-q.z)-hz))/R,gone=c+.55*(q.pick-.5),gap=.10+2.3*std::pow(std::clamp(c-.25,0.,1.),1.6),low=land->at(x,z);
        if(d>2&&gone>1.02)return low-2.2;
        const double calm=std::clamp((1.25-t)*3,0.,1.),stand=1.9*std::exp(-d/13)+.5*std::clamp(c-.5,0.,1.),floe=std::clamp((c-.50)*3,0.,1.),whole=low+plate+climb+steps*calm*std::clamp(d/9,0.,1.);
        const double H=whole*(1-floe)+(low+.45+1.1*q.pick)*floe+q.h*std::max(calm,.6)+q.along*stand*.35+1.6*(noise3(x/19,z/19,3.5,s+7)-.5)*calm;
        return d>2?H-std::clamp((c-.25)*8,0.,1.)*std::min(H-low+2.2,1.2+14*std::clamp((c-.5)*2.5,0.,1.))*(1-rimUp(q.edge-gap*.5+.5*(noise3(x/1.7,z/1.7,6.5,s+8)-.5),1.1)):H;});
}
// ---- the bow city: which way the flow comes, how long and wide the wedge is
struct BowPlan {
    Record g;Dice d;double yaw=0,cx=1,cz=0,L,W;
    BowPlan(Record r,unsigned s):g(std::move(r)),d(s*2903ull+31){
        double best=-1e9;for(int i=0;i<48;++i){const double a=i*M_PI/24,rise=g.at(220*std::cos(a),220*std::sin(a))-g.at(-220*std::cos(a),-220*std::sin(a));if(rise>best){best=rise;cx=-std::cos(a);cz=-std::sin(a);}}      // downstream
        yaw=std::atan2(-cz,cx);L=std::min(d.of(430,560),(g.nx-1)*.5*g.step*1.3);W=L*d.of(.19,.25);
    }
    double land(double x,double z)const{const double q=x-L*.42;return g.at(cx*q-cz*z,cz*q+cx*z);}       // x,z in the local frame; the site's middle lies .42 L behind the tip
    double wide(double x)const{const double t=std::clamp(x/L,0.,1.);return W*(t<.38?std::pow(t/.38,.80):1-.62*std::pow((t-.38)/.62,1.7));}      // half width: sharp bow, longest in the shelter
};
// Thickness of what the flow left round the wedge, above the open lava. x downstream from the tip, z across.
inline double bowThick(const BowPlan& p,double x,double z,unsigned s,double& age){
    const double L=p.L,az=std::abs(z),bend=26*(noise3(x/70,z/70,.5,s)-.5)+9*(noise3(x/19,z/19,1.5,s)-.5);const auto smooth=[](double t){t=std::clamp(t,0.,1.);return t*t*(3-2*t);};
    const double w=x<L?p.wide(std::max(0.,x)):p.wide(L)*std::max(.12,1-.80*(x/L-1)/.75),off=x<0?std::hypot(x,az):az-w;
    const double far=std::max(0.,std::sqrt(std::pow(std::max(0.,off+bend*.6),2)+400)-20),pile=70*std::exp(-far/(L*.062))*(x<0?1:std::exp(-x/(L*.17)));                              // pushed up against the stem, higher than any house
    const double run=std::clamp((x+20)/(L*.12),0.,1.)*smooth((L*1.72-x)/(L*.3)),bank=(8+15*std::exp(-std::max(0.,x)/(L*.55)))*std::exp(-std::pow((off-15+bend*.5)/(x<L?21:17),2))*run;      // the banks it froze between
    const double wake=5.5*smooth((x-L*.60)/(L*.25))*smooth((w+16-az+bend*.7)/26)*smooth((L*1.70-x+3*bend)/(L*.22));                    // the cooled land in the lee, where the next quay will stand
    const bool town=x>L*.10&&x<L*.95&&az<w-5;const double all=std::max({pile,bank,wake})+.35*std::min(pile,bank);age=std::clamp(.25+.6*wake/5.5+.35*bank/20-.5*pile/74+.5*(noise3(x/45,z/45,2.5,s)-.5),0.,1.);
    return town?std::max(1.1,std::min(all-4,1.6)):all-2.2-6*(1-smooth(all/2.5));
}
inline std::shared_ptr<Crust> bowCrust(const Record& g,unsigned seed){
    const auto p=std::make_shared<BowPlan>(g,seed);const double mid=p->L*.33,x0=p->cx*mid,z0=p->cz*mid;const unsigned s=seed*37+11;
    return std::make_shared<Crust>(2048,p->L*1.05,x0,z0,s,[p,s](double X,double Z,double& age){
        const double x=X*p->cx+Z*p->cz+p->L*.42,z=-X*p->cz+Z*p->cx,T=bowThick(*p,x,z,s,age);double r=0,floe=-1e9;const double L=p->L,az=std::abs(z),w=x<L?p->wide(std::max(0.,x)):p->wide(L)*std::max(.12,1-.80*(x/L-1)/.75),off=x<0?std::hypot(x,az):az-w;
        // The flow parts: skin that broke on the stem drifts past in rows of floes, close together near the wedge, thinner outwards and downstream; the lava shows between them.
        if(T<1&&off>8&&off<L*.36&&x>-L*.30&&x<L*1.35){const Skin q=skinAt(x,z,13,1.6,s+9);const double mx=x-q.x,mz=z-q.z,mo=mx<0?std::hypot(mx,mz):std::abs(mz)-(mx<L?p->wide(mx):p->wide(L)*std::max(.12,1-.80*(mx/L-1)/.75)),o=mo+14*(noise3(mx/80,mz/80,5.5,s)-.5)-std::max(0.,mx)*.045,row=.5+.5*std::cos(6.2832*o/31),share=std::exp(-std::max(0.,mo-25)/(L*.13))*(.18+1.0*row)*std::clamp((L*1.35-mx)/(L*.5),0.,1.);      // all taken at the floe's middle: it is there or not, as a whole
            const double up=q.pick<share?rimUp(q.edge-.35-1.1*(1-share)+.9*(noise3(x/2.6,z/2.6,6.5,s)-.5),1.6):0;if(up>0){const double top=.5+1.3*q.pick+q.h+q.along*.10*(1+row);age=.1+.2*row;floe=p->land(x,z)-2.2+(top+2.2)*up;}}
        const double much=std::clamp((T+1.5)/3,0.,1.);
        if(much>0){const Skin a=skinAt(x,z,24,3.2,s+3),b=skinAt(x,z,8.5,1.5,s+4);r=(a.h*(.7+.02*std::max(0.,T))+.8*b.h)*much*(x>p->L*.10&&x<p->L*.95&&std::abs(z)<p->wide(x)-5?.35:1);}return std::max(floe,p->land(x,z)+T+r);});
}
}
