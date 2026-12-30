#pragma once
// COOLED LAVA CRUST as one drawn surface: plates that froze, broke and were pushed over each other, ropes where the skin was still soft,
// climbing against what stands in its way. One height field per place; the maker of the city and the picture use the same plan.
#include "ground.hpp"
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
namespace civ::rock {
#ifdef __AVX2__
// The eight corners of the last few cells: one point asks for the same cell again and again (slopes, the search for the surface). A key holds the whole question, so a kept answer is the answer.
struct Corners {int64_t i=0,j=0,k=0;uint64_t seed=~0ull;alignas(32) double lo[4],hi[4];};
inline const Corners& cornersAt(int64_t i,int64_t j,int64_t k,unsigned seed){
    static thread_local Corners kept[512];Corners& c=kept[(uint32_t(i)*0x9e3779b1u^uint32_t(j)*0x85ebca6bu^uint32_t(k)*0xc2b2ae35u^seed*0x27d4eb2fu)>>23];if(c.i==i&&c.j==j&&c.k==k&&c.seed==seed)return c;
    const uint64_t A=0x9e3779b97f4a7c15ull,B=0xc2b2ae3d27d4eb4full,C=0x165667b19e3779f9ull,x0=uint64_t(i)*A,x1=x0+A,y0=uint64_t(j)*B,y1=y0+B,z0=uint64_t(k)*C^uint64_t(seed)*0x27d4eb2f165667c5ull,z1=(uint64_t(k)*C+C)^uint64_t(seed)*0x27d4eb2f165667c5ull;
    const auto h=[](uint64_t q){q=(q^(q>>31))*0xbf58476d1ce4e5b9ull;q^=q>>29;q*=0x94d049bb133111ebull;return double((q^(q>>32))>>11)*0x1p-53;};
    c.i=i;c.j=j;c.k=k;c.seed=seed;c.lo[0]=h(x0^y0^z0);c.lo[1]=h(x0^y0^z1);c.lo[2]=h(x0^y1^z0);c.lo[3]=h(x0^y1^z1);c.hi[0]=h(x1^y0^z0);c.hi[1]=h(x1^y0^z1);c.hi[2]=h(x1^y1^z0);c.hi[3]=h(x1^y1^z1);return c;
}
#endif
inline double noise3(double x,double y,double z,unsigned seed){      // smooth, 0..1, one wave per metre
#ifdef __AVX2__
    {const double fx=std::floor(x),fy=std::floor(y),fz=std::floor(z);const auto e=[](double t){return t*t*(3-2*t);};const double a=e(x-fx),b=e(y-fy),c=e(z-fz);const Corners& q=cornersAt(int64_t(fx),int64_t(fy),int64_t(fz),seed);
    const __m256d lo=_mm256_load_pd(q.lo),r=_mm256_add_pd(lo,_mm256_mul_pd(_mm256_sub_pd(_mm256_load_pd(q.hi),lo),_mm256_set1_pd(a)));const __m128d u=_mm256_castpd256_pd128(r),v=_mm_add_pd(u,_mm_mul_pd(_mm_sub_pd(_mm256_extractf128_pd(r,1),u),_mm_set1_pd(b)));
    const double p=_mm_cvtsd_f64(v),s=_mm_cvtsd_f64(_mm_unpackhi_pd(v,v));return p+(s-p)*c;}
#endif
    const auto h=[&](int64_t i,int64_t j,int64_t k){uint64_t q=uint64_t(i)*0x9e3779b97f4a7c15ull^uint64_t(j)*0xc2b2ae3d27d4eb4full^uint64_t(k)*0x165667b19e3779f9ull^uint64_t(seed)*0x27d4eb2f165667c5ull;q=(q^(q>>31))*0xbf58476d1ce4e5b9ull;q^=q>>29;q*=0x94d049bb133111ebull;return double((q^(q>>32))>>11)*0x1p-53;};
    const double fx=std::floor(x),fy=std::floor(y),fz=std::floor(z);const auto e=[](double t){return t*t*(3-2*t);};const double a=e(x-fx),b=e(y-fy),c=e(z-fz);const int64_t i=int64_t(fx),j=int64_t(fy),k=int64_t(fz);const auto m=[](double p,double q,double t){return p+(q-p)*t;};
    return m(m(m(h(i,j,k),h(i+1,j,k),a),m(h(i,j+1,k),h(i+1,j+1,k),a),b),m(m(h(i,j,k+1),h(i+1,j,k+1),a),m(h(i,j+1,k+1),h(i+1,j+1,k+1),a),b),c);
}
// Relief of the frozen skin at one point, metres, mean near 0. Plates of about `size`; how: 0 broken plates, 1 ropes.
struct Skin {double h=0,crack=0,rope=0,pick=0,edge=0,x=0,z=0,along=0;};      // pick: this plate's own number; edge: metres to its rim; x, z: from its middle; along: its slope
inline Skin skinAt(double x,double z,double size,double wave,unsigned seed,double ropes_=-1,double down=0){      // ropes_ 0..1: how far ropes grew here, pushed towards the angle down; negative: as the big floes have it, by lot
    const double X=x+size*.55*(noise3(x/size*.8,1.5,z/size*.8,seed)-.5)+.16*size*(noise3(x/size*3.7,2.5,z/size*3.7,seed)-.5),Z=z+size*.55*(noise3(x/size*.8,7.5,z/size*.8,seed)-.5)+.16*size*(noise3(x/size*3.7,8.5,z/size*3.7,seed)-.5);
    const int I=int(std::floor(X/size)),J=int(std::floor(Z/size));const auto r=[&](int i,int j,unsigned k){uint32_t q=uint32_t(i)*0x9e3779b1u^uint32_t(j)*0x85ebca6bu^(k*31+seed)*0xc2b2ae35u;q^=q>>15;q*=0x2c1b3c6du;q^=q>>12;q*=0x297a2d39u;q^=q>>15;return q/4294967296.;};
    double best=1e9,next=1e9,x0=0,z0=0;int ci=0,cj=0;for(int j=J-1;j<=J+1;++j)for(int i=I-1;i<=I+1;++i){const double a=X-(i+.12+.76*r(i,j,1))*size,b=Z-(j+.12+.76*r(j,i,2))*size,near_=std::sqrt(a*a+b*b);if(near_>next*(1+1e-12))continue;const double d=std::hypot(a,b);if(d<best){next=best;best=d;x0=a;z0=b;ci=i;cj=j;}else next=std::min(next,d);}
    Skin s;s.pick=r(ci,cj,9);s.x=x0;s.z=z0;s.edge=(next-best)*.5;const double edge=(next-best)*.5,tilt=6.2832*r(ci,cj,3),lean=.03+.17*std::pow(r(ci,cj,4),2.),along=x0*std::cos(tilt)+z0*std::sin(tilt);s.along=along;
    s.h=along*lean+size*.07*(r(ci,cj,5)-.45);const double wide=size*(.018+.035*r(cj,ci,6));s.crack=std::exp(-edge/wide);
    s.h+=size*.055*std::exp(-std::pow((edge-3*wide)/(2.2*wide),2))*r(ci,cj,7)-size*.10*s.crack;                       // rims pushed up, and the gap between
    if(ropes_>=0){const double way=down+.8*(r(ci,cj,3)-.5),w=wave*(.55+1.3*r(ci,cj,11)),across=-x0*std::sin(way)+z0*std::cos(way),run=x0*std::cos(way)+z0*std::sin(way),g=(run+.55*across*across/size+.9*w*(noise3(x/w*.35,3.5,z/w*.35,seed)-.5))/w,f=2*std::abs(g-std::floor(g)-.5),bundle_=std::clamp(1.6+1.2*r(ci,cj,12)-std::abs(run+.55*across*across/size-.5*size*(r(ci,cj,13)-.5))/w,0.,1.),k=(r(ci,cj,14)<.6)*bundle_*ropes_*std::clamp(edge/(size*.09)-.4,0.,1.)*std::clamp(1.4-2.2*std::abs(across)/size,0.,1.);s.rope=k*(std::sqrt(std::max(0.,1-f*f))-.785);s.h+=.30*w*s.rope;}
    else if(r(ci,cj,8)<.55){const double across=-x0*std::sin(tilt)+z0*std::cos(tilt),g=(along+1.1*across*across/size+.9*wave*(noise3(x/wave*.35,3.5,z/wave*.35,seed)-.5))/wave,f=2*std::abs(g-std::floor(g)-.5),k=std::clamp(edge/(size*.09)-.4,0.,1.)*std::clamp(1.4-2.2*std::abs(across)/size,0.,1.);s.rope=k*(std::sqrt(std::max(0.,1-f*f))-.785);s.h+=.30*wave*s.rope;}
    return s;
}
// Broken slabs: every one a tilted plane with straight sides, reaching a little over the crack, so the higher lies on the lower. Metres, mean near 0; gap: 0 on a slab .. 1 where none lies.
inline double slabsAt(double x,double z,double size,double lean,unsigned seed,double* gap=nullptr){
    const auto r=[&](int i,int j,unsigned k){uint32_t q=uint32_t(i)*0x9e3779b1u^uint32_t(j)*0x85ebca6bu^(k*31+seed)*0xc2b2ae35u;q^=q>>15;q*=0x2c1b3c6du;q^=q>>12;q*=0x297a2d39u;q^=q>>15;return q/4294967296.;};
    const int I=int(std::floor(x/size)),J=int(std::floor(z/size));double X[25],Z[25],D[25];int n=0;for(int j=J-2;j<=J+2;++j)for(int i=I-2;i<=I+2;++i,++n){X[n]=x-(i+.08+.84*r(i,j,1))*size;Z[n]=z-(j+.08+.84*r(j,i,2))*size;D[n]=X[n]*X[n]+Z[n]*Z[n];}
    double least=1e18;for(int k=0;k<25;++k)least=std::min(least,D[k]);const double reach=std::sqrt(least)+.5*size;double top=-1e9;
    for(int k=0;k<25;++k){if(D[k]>reach*reach)continue;const int i=I-2+k%5,j=J-2+k/5;double in=1e9;for(int m=0;m<25&&in>-.2*size;++m)if(m!=k){const double a=X[k]-X[m],b=Z[k]-Z[m];in=std::min(in,(D[m]-D[k])/(2*std::sqrt(a*a+b*b)));}
        in+=size*(.20*r(i,j,3)-.07);if(in<=0)continue;      // some lie over their neighbours, some leave a gap
        const double turn=6.2832*r(i,j,4),tilt=lean*(.15+1.7*std::pow(r(i,j,5),2.)),h=(X[k]*std::cos(turn)+Z[k]*std::sin(turn))*tilt+size*.11*(r(i,j,6)-.5);top=std::max(top,h-.10*size*(1-std::min(1.,in/std::min(.8,.12*size))));}
    if(gap)*gap=top<-1e8;return top<-1e8?-.10*size:std::max(top,-.16*size);
}
// A floe's side: it rises over a few cells of the grid. A jump from one cell to the next would stand there as a comb of spikes.
inline double rimUp(double in,double wide){const double t=std::clamp(in/wide,0.,1.);return t*t*(3-2*t);}
// Set while a ray only wants to know which colour and true slope it meets (light from the walls and ground around): the fine normal and the glow are then not worked out. Colour and slope stay the same numbers.
inline thread_local bool colourOnly=false;
struct ColourOnly {bool was=colourOnly;ColourOnly(){colourOnly=true;}~ColourOnly(){colourOnly=was;}};
// Set while a ray only wants to know where it meets something and which way that faces: no colour either.
inline thread_local bool placeOnly=false;
struct PlaceOnly {bool was=placeOnly;explicit PlaceOnly(bool on){placeOnly=on;}~PlaceOnly(){placeOnly=was;}};
struct Crust {
    int N;double cell,half,cx,cz;std::vector<float> h,old;struct Range {float lo,hi;};std::vector<std::vector<Range>> level;double top=-1e9,low=1e9;unsigned seed;
    std::vector<float> roof,over;      // never less than the finished surface, relief and all: over 2 x 2 cells, and over a leaf of 4 x 4. A point above it is not under, without asking the sixteen heights round it

    struct Hit {double t;P at,flat,normal;double old,fine;};
    // thick(x,z,age): height of the finished surface; age 0 fresh .. 1 old and grey. Below the ground or the lake it is simply not seen.
    Crust(int n,double half_,double x,double z,unsigned s,const std::function<double(double,double,double&)>& height):N(n),cell(2*half_/n),half(half_),cx(x),cz(z),h(size_t(n)*n),old(size_t(n)*n),seed(s){
        const auto part=[&](int a,int e){for(int j=a;j<e;++j)for(int i=0;i<N;++i){double age=0;h[size_t(j)*N+i]=float(height(cx-half+i*cell,cz-half+j*cell,age));old[size_t(j)*N+i]=float(age);}};
        std::vector<std::thread> t;for(int k=0;k<8;++k)t.emplace_back(part,N*k/8,N*(k+1)/8);for(auto& q:t)q.join();
        int m=N/4;std::vector<Range> leaf(size_t(m)*m);for(int j=0;j<m;++j)for(int i=0;i<m;++i){Range r{1e9f,-1e9f};for(int b=-1;b<6;++b)for(int a=-1;a<6;++a){const float v=h[size_t(std::clamp(4*j+b,0,N-1))*N+std::clamp(4*i+a,0,N-1)];r.lo=std::min(r.lo,v);r.hi=std::max(r.hi,v);}const float more=.27f*(r.hi-r.lo)+.25f;leaf[size_t(j)*m+i]={r.lo-more,r.hi+more};top=std::max(top,double(r.hi+more));low=std::min(low,double(r.lo-more));}
        {   // Each cell's cubic as sixteen control points: the surface never leaves their hull.
            const double relief=.5*.16*std::max(.5,2*cell)/(1-.47)+.004;const int H=(N+1)/2;std::vector<float> one(size_t(H)*H,-1e9f);const auto hull=[&](int a,int e){for(int J=a;J<e;++J)for(int j=std::max(1,2*J);j<std::min(N-2,2*J+2);++j)for(int i=1;i<N-2;++i){
                double c[4][4];for(int q=0;q<4;++q){const float* p=&h[size_t(j+q-1)*N+i-1];c[q][0]=p[1];c[q][1]=p[1]+(double(p[2])-p[0])/6;c[q][2]=p[2]-(double(p[3])-p[1])/6;c[q][3]=p[2];}
                double most=-1e9;for(int k=0;k<4;++k){const double u=c[1][k],v=c[2][k];most=std::max({most,u,v,u+(v-c[0][k])/6,v-(c[3][k]-u)/6});}float& to=one[size_t(J)*H+i/2];to=std::max(to,float(most+relief));}};
            std::vector<std::thread> w;for(int k=0;k<8;++k)w.emplace_back(hull,H*k/8,H*(k+1)/8);for(auto& q:w)q.join();
            over.assign(size_t(m)*m,-1e9f);for(int j=0;j<m;++j)for(int i=0;i<m;++i){float t=-1e9f;for(int b=-1;b<3;++b)for(int a=-1;a<3;++a)t=std::max(t,one[size_t(std::clamp(2*j+b,0,H-1))*H+std::clamp(2*i+a,0,H-1)]);over[size_t(j)*m+i]=t;}
            for(int j=0;j<H;++j)for(int i=0;i<H;++i)if(one[size_t(j)*H+i]<-1e8f)one[size_t(j)*H+i]=1e9f;roof=std::move(one);}
        level.push_back(std::move(leaf));for(m/=2;m>=1;m/=2){const auto& p=level.back();std::vector<Range> q(size_t(m)*m);for(int j=0;j<m;++j)for(int i=0;i<m;++i){Range r{1e9f,-1e9f};for(int b=0;b<2;++b)for(int a=0;a<2;++a){const Range& e=p[size_t(2*j+b)*2*m+2*i+a];r.lo=std::min(r.lo,e.lo);r.hi=std::max(r.hi,e.hi);}q[size_t(j)*m+i]=r;}level.push_back(std::move(q));}
    }
    double grid(double x,double z,double* gx=nullptr,double* gz=nullptr,double* age=nullptr)const{
        const double a=std::clamp((x-cx+half)/cell,1.,N-2.001),b=std::clamp((z-cz+half)/cell,1.,N-2.001);const int i=int(a),j=int(b);const double u=a-i,v=b-j;if(age)*age=old[size_t(j)*N+i];
        const auto w=[](double t,double* q,double* g){q[0]=((2-t)*t-1)*t/2;q[1]=((3*t-5)*t*t+2)/2;q[2]=((4-3*t)*t+1)*t/2;q[3]=(t-1)*t*t/2;g[0]=(4*t-3*t*t-1)/2;g[1]=(9*t*t-10*t)/2;g[2]=(8*t-9*t*t+1)/2;g[3]=(3*t*t-2*t)/2;};
        double wu[4],gu[4],wv[4],gv[4];w(u,wu,gu);w(v,wv,gv);double y=0,dx=0,dz=0;for(int q=0;q<4;++q){const float* p=&h[size_t(j+q-1)*N+i-1];double r=0,s=0;for(int k=0;k<4;++k){r+=p[k]*wu[k];s+=p[k]*gu[k];}y+=r*wv[q];dx+=s*wv[q];dz+=r*gv[q];}
        if(gx)*gx=dx/cell;if(gz)*gz=dz/cell;return y;
    }
    // Finer than the grid: broken edges and blisters. Every octave leaves when it is finer than the pixel.
    // Edges and pits in turn at every size, never soft bumps: rounded ones read as wet clay. Always within -.5 .. .5.
    // grid() without the slope: the same sums in the same order.
    double height(double x,double z)const{
#ifdef __AVX2__
        const double a=std::clamp((x-cx+half)/cell,1.,N-2.001),b=std::clamp((z-cz+half)/cell,1.,N-2.001);const int i=int(a),j=int(b);const double u=a-i,v=b-j;
        const auto w=[](double t,double* q){q[0]=((2-t)*t-1)*t/2;q[1]=((3*t-5)*t*t+2)/2;q[2]=((4-3*t)*t+1)*t/2;q[3]=(t-1)*t*t/2;};double wu[4],wv[4];w(u,wu);w(v,wv);
        const float* p=&h[size_t(j-1)*N+i-1];__m128 r0=_mm_loadu_ps(p),r1=_mm_loadu_ps(p+N),r2=_mm_loadu_ps(p+2*size_t(N)),r3=_mm_loadu_ps(p+3*size_t(N));_MM_TRANSPOSE4_PS(r0,r1,r2,r3);
        const auto part=[&](__m128 q,int k){return _mm256_mul_pd(_mm256_cvtps_pd(q),_mm256_set1_pd(wu[k]));};alignas(32) double y[4];_mm256_store_pd(y,_mm256_mul_pd(_mm256_add_pd(_mm256_add_pd(_mm256_add_pd(part(r0,0),part(r1,1)),part(r2,2)),part(r3,3)),_mm256_loadu_pd(wv)));return y[0]+y[1]+y[2]+y[3];
#else
        return grid(x,z);
#endif
    }
    static double broken(double n,int i){const double e=.5-std::abs(2*n-1);return i<2||i%2==0?e:-e;}
    double rough(P p,double px)const{double s=0,size=std::max(.5,2*cell),a=.16*size;for(int i=0;i<7&&size>.006;++i){const double keep=std::clamp(1.6-2.2*px/size,0.,1.);if(keep<=0)break;const double n=noise3(p.x/size+i*13.7,p.y/size,p.z/size,seed+unsigned(i));s+=keep*a*broken(n,i);size*=.45;a*=.47;}return s;}
    double gap(P p,double px)const{const double y=p.y-height(p.x,p.z);return std::abs(y)>.45?y:y-rough(p,px);}
    // gap(p,px)<=0, the same answer without the whole relief: an octave is only computed while those still missing could turn it round. Every one lies within half its strength.
    bool under(P p,double px)const{
        {const int i=int(std::clamp((p.x-cx+half)/cell,1.,N-2.001)),j=int(std::clamp((p.z-cz+half)/cell,1.,N-2.001));if(p.y>roof[size_t(j>>1)*((N+1)/2)+(i>>1)])return false;}
        const double y=p.y-height(p.x,p.z);if(std::abs(y)>.45)return y<=0;
        double size=std::max(.5,2*cell),a=.16*size,part[7],wide[7],rest=0;int n=0;for(int i=0;i<7&&size>.006;++i){const double keep=std::clamp(1.6-2.2*px/size,0.,1.);if(keep<=0)break;part[n]=keep*a;wide[n++]=size;rest+=keep*a*.5;size*=.45;a*=.47;}
        double s=0;for(int i=0;i<n;++i){if(y>s+rest+1e-9)return false;if(y<s-rest-1e-9)return true;const double k=noise3(p.x/wide[i]+i*13.7,p.y/wide[i],p.z/wide[i],seed+unsigned(i));s+=part[i]*broken(k,i);rest-=part[i]*.5;}
        return y-s<=0;
    }
    bool trace(P o,P d,double from,double far,double pixel,Hit* out)const{
        struct Item {int l,i,j;double a,b;};Item st[96];int n=0;const int top_=int(level.size())-1;const int M=N/4;const auto span=[&](int l,int i,int j,double& a,double& b){
            const double s=4*cell*(1<<l);const Range& r=level[size_t(l)][size_t(j)*(M>>l)+i];const double lo[3]={cx-half+i*s,r.lo,cz-half+j*s},hi[3]={cx-half+(i+1)*s,r.hi,cz-half+(j+1)*s},p[3]={o.x,o.y,o.z},v[3]={d.x,d.y,d.z};a=from;b=far;
            for(int k=0;k<3;++k){if(std::abs(v[k])<1e-12){if(p[k]<lo[k]||p[k]>hi[k])return false;continue;}double e=(lo[k]-p[k])/v[k],f=(hi[k]-p[k])/v[k];if(e>f)std::swap(e,f);a=std::max(a,e);b=std::min(b,f);}return a<=b;};
        const float* const over_=over.data();const auto inverse=[](double v){return 1/(std::abs(v)<1e-12?std::copysign(1e-12,v):v);};const double ix=inverse(d.x),iy=inverse(d.y),iz=inverse(d.z);Item root{top_,0,0,0,0};if(!span(top_,0,0,root.a,root.b))return false;st[n++]=root;const bool above=!under(o+d*from,pixel*from);
        while(n){
            Item q=st[--n];if(q.l>0){
                // The four boxes below share their planes: three across x and three across z, one reciprocal each. A hair wider than exact; what a leaf really covers is asked exactly.
                const int l=q.l-1;const double s=4*cell*(1<<l);double x[3],z[3];for(int k=0;k<3;++k){x[k]=(cx-half+(2*q.i+k)*s-o.x)*ix;z[k]=(cz-half+(2*q.j+k)*s-o.z)*iz;}
                const Range* const at=&level[size_t(l)][size_t(2*q.j)*(M>>l)+2*q.i];Item c[4];int m=0;for(int k=0;k<4;++k){
                    const int i=k&1,j=k>>1;const Range& r=at[size_t(j)*(M>>l)+i];const double y0=(r.lo-o.y)*iy,y1=(r.hi-o.y)*iy;
                    const double e=std::max(std::max(std::min(x[i],x[i+1]),std::min(z[j],z[j+1])),std::max(std::min(y0,y1),from)),f=std::min(std::min(std::max(x[i],x[i+1]),std::max(z[j],z[j+1])),std::min(std::max(y0,y1),far));
                    if(e<=f+1e-9*(1+std::abs(f))){int w=m++;while(w>0&&c[w-1].a<e){c[w]=c[w-1];--w;}c[w]=Item{l,2*q.i+i,2*q.j+j,e,f};}}
                for(int k=0;k<m;++k)st[n++]=c[k];continue;}
            if(!span(0,q.i,q.j,q.a,q.b))continue;if(std::min(o.y+d.y*q.a,o.y+d.y*q.b)>over_[size_t(q.j)*M+q.i]+1e-3)continue;
            const double px=std::max(out?.002:.12,pixel*q.a);const int steps=out?std::clamp(int((q.b-q.a)/std::max(cell*.5,px))+2,3,px>.3?6:18):std::clamp(int((q.b-q.a)/(1.5*cell))+1,2,5);double a=q.a;bool ua=under(o+d*a,px);
            if(above&&ua&&q.a>from+1e-6){if(out)fill(*out,o+d*a,a,px);return true;}     // came in below the surface: between two cells, so this is it
            for(int k=1;k<=steps;++k){const double b=q.a+(q.b-q.a)*k/steps;const bool ub=under(o+d*b,px);
                if(!ua&&ub){if(!out)return true;double p=a,r=b,gp=gap(o+d*a,px),gr=gap(o+d*b,px);for(int m=0;m<7;++m){const double t=p+(r-p)*std::clamp(gp/(gp-gr),.08,.92),g=gap(o+d*t,px);if(g>0){p=t;gp=g;}else{r=t;gr=g;}}if(out)fill(*out,o+d*r,r,px);return true;}
                a=b;ua=ub;}
        }
        return false;
    }
    // A short ray need not start at the top: the finest level of which four boxes hold its whole way from a to b. Those it passes above are left out; none left: it is free.
    int start(P o,P d,double a,double b,int (*to)[2],int& many)const{
        const double w=2e-3+1e-9*std::abs(b),x0=std::min(o.x+d.x*a,o.x+d.x*b)-w-cx+half,x1=std::max(o.x+d.x*a,o.x+d.x*b)+w-cx+half,z0=std::min(o.z+d.z*a,o.z+d.z*b)-w-cz+half,z1=std::max(o.z+d.z*a,o.z+d.z*b)+w-cz+half,y=std::min(o.y+d.y*a,o.y+d.y*b)-w,wide=std::max(x1-x0,z1-z0);
        int l=0;double s=4*cell;while(l+1<int(level.size())&&s<wide)s*=2,++l;const int M=(N/4)>>l;const auto at=[&](double v){return int(std::clamp(std::floor(v/s),0.,double(M-1)));};const int i0=at(x0),i1=at(x1),j0=at(z0),j1=at(z1);
        many=0;for(int j=j0;j<=j1;++j)for(int i=i0;i<=i1;++i)if(y<=level[size_t(l)][size_t(j)*M+i].hi){to[many][0]=i;to[many++][1]=j;}return l;
    }
    // Yes or no: is anything in the way? The same answer as trace(...,nullptr), for the nine of ten rays that only ask for shadow. The order does not matter, so
    // the leaf that stopped the last ray of a similar direction comes first, and a ray that dips below everything a box holds has met its surface without looking further down.
    bool blocks(P o,P d,double from,double far,double pixel)const{
        const int M=N/4,top_=int(level.size())-1;const float* const over_=over.data();const auto inverse=[](double v){return 1/(std::abs(v)<1e-12?std::copysign(1e-12,v):v);};const double ix=inverse(d.x),iy=inverse(d.y),iz=inverse(d.z);
        double m0=0,m1=0;{const double x0=(cx-half-o.x)*ix,x1=(cx+half-o.x)*ix,z0=(cz-half-o.z)*iz,z1=(cz+half-o.z)*iz,y0=(low-o.y)*iy,y1=(top-o.y)*iy;const double e=std::max(std::max(std::min(x0,x1),std::min(z0,z1)),std::max(std::min(y0,y1),from)),f=std::min(std::min(std::max(x0,x1),std::max(z0,z1)),std::min(std::max(y0,y1),far));if(e>f+1e-9*(1+std::abs(f)))return false;m0=e;m1=f;}
        int near_[4][2],many=0;const int from_=start(o,d,m0,m1,near_,many);if(!many)return false;
        const bool above=!under(o+d*from,pixel*from);
        const auto leaf=[&](int i,int j){
            const double s=4*cell;const Range& r=level[0][size_t(j)*M+i];const double lo[3]={cx-half+i*s,r.lo,cz-half+j*s},hi[3]={cx-half+(i+1)*s,r.hi,cz-half+(j+1)*s},p[3]={o.x,o.y,o.z},v[3]={d.x,d.y,d.z};double a=from,b=far;
            for(int k=0;k<3;++k){if(std::abs(v[k])<1e-12){if(p[k]<lo[k]||p[k]>hi[k])return false;continue;}double e=(lo[k]-p[k])/v[k],f=(hi[k]-p[k])/v[k];if(e>f)std::swap(e,f);a=std::max(a,e);b=std::min(b,f);}if(a>b)return false;if(std::min(o.y+d.y*a,o.y+d.y*b)>over_[size_t(j)*M+i]+1e-3)return false;
            const double px=std::max(.12,pixel*a);const int steps=std::clamp(int((b-a)/(1.5*cell))+1,2,5);bool ua=under(o+d*a,px);if(above&&ua&&a>from+1e-6)return true;
            for(int k=1;k<=steps;++k){const bool ub=under(o+d*(a+(b-a)*k/steps),px);if(!ua&&ub)return true;ua=ub;}return false;};
        struct Last {const Crust* of=nullptr;int i=0,j=0;};static thread_local Last last[64];Last& was=last[(d.x>0)|(d.z>0)<<1|(std::abs(d.x)>std::abs(d.z))<<2|std::clamp(int(d.y*8),0,7)<<3];
        if(was.of==this&&was.i<M&&was.j<M&&leaf(was.i,was.j))return true;
        struct Item {int l,i,j;};Item st[96];int n=0;for(int k=0;k<many;++k)st[n++]={from_,near_[k][0],near_[k][1]};
        while(n){
            const Item q=st[--n];if(!q.l){if(leaf(q.i,q.j)){was={this,q.i,q.j};return true;}continue;}
            const int l=q.l-1;const double s=4*cell*(1<<l);double x[3],z[3];for(int k=0;k<3;++k){x[k]=(cx-half+(2*q.i+k)*s-o.x)*ix;z[k]=(cz-half+(2*q.j+k)*s-o.z)*iz;}
            const Range* const at=&level[size_t(l)][size_t(2*q.j)*(M>>l)+2*q.i];for(int k=0;k<4;++k){
                const int i=k&1,j=k>>1;const double e=std::max(std::max(std::min(x[i],x[i+1]),std::min(z[j],z[j+1])),from),f=std::min(std::min(std::max(x[i],x[i+1]),std::max(z[j],z[j+1])),far);if(e>f+1e-9*(1+std::abs(f)))continue;
                const Range& r=at[size_t(j)*(M>>l)+i];const double ye=o.y+d.y*e,yf=o.y+d.y*f,least=std::min(ye,yf);if(least>r.hi+1e-6)continue;
                if(least<r.lo-1e-6){if(above&&e<=f)return true;if(std::max(ye,yf)<r.lo-1e-6)continue;}
                st[n++]={l,2*q.i+i,2*q.j+j};}
        }
        return false;
    }
    void fill(Hit& q,P p,double t,double px)const{
        double gx,gz;grid(p.x,p.z,&gx,&gz,&q.old);q.t=t;q.at=p;q.flat=P{-gx,1,-gz}.unit();const double e=std::max(.008,px*.6),r=placeOnly?0:rough(p,px);q.fine=r;if(colourOnly||placeOnly){q.normal=q.flat;return;}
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
// Where the wall's drains have cut the bank below it: nine gullies on each side, and the menders' way down to the lava. The rock and what stands on it ask the same rule. o: metres out from the wall.
struct Gully {double x,deep,wide,turn;};
constexpr int GULLIES=9;
inline Gully gullyOf(const BowPlan& p,unsigned s,int e,int k){const auto r=[&](int q){return noise3(k,e+5,q,s+41);};return {p.L*(.045+.60*(k+.15+.7*r(1))/GULLIES),1.2+2.6*r(2),1.5+1.6*r(3),(r(4)-.5)*.5};}
inline double gullyX(const Gully& q,unsigned s,int k,double o){return q.x+q.turn*o+5*(noise3(o/8.,k*3.3+.2,1.5,s+43)-.5)*std::min(1.,o/8);}
struct WayDown {double x0,x1;};
inline WayDown wayDown(const BowPlan& p,unsigned s,int e){const double a=p.L*(.19+.07*noise3(3,e+5,2,s+47));return {a,a+112};}
inline double wayOut(const WayDown& q,unsigned s,int e,double x){return 2.6+(x-q.x0)*.41+4*(noise3(x/13.,e*2.7+.4,.5,s+53)-.5)*std::clamp((x-q.x0)/14,0.,1.);}
// Thickness of what the flow left round the wedge, above the open lava. x downstream from the tip, z across.
inline double bowThick(const BowPlan& p,double x,double z,unsigned s,double& age){
    const double L=p.L,az=std::abs(z),bend=26*(noise3(x/70,z/70,.5,s)-.5)+9*(noise3(x/19,z/19,1.5,s)-.5);const auto smooth=[](double t){t=std::clamp(t,0.,1.);return t*t*(3-2*t);};
    const double w=x<L?p.wide(std::max(0.,x)):p.wide(L)*std::max(.12,1-.80*(x/L-1)/.75),off=x<0?std::hypot(x,az):az-w;
    const double far=std::max(0.,std::sqrt(std::pow(std::max(0.,off+bend*.6),2)+400)-20),pile=42*std::exp(-far/(L*.062))*(x<0?1:std::exp(-x/(L*.17)));                              // pushed up against the stem, higher than any house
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
        if(much>0){const Skin a=skinAt(x,z,24,3.2,s+3),b=skinAt(x,z,8.5,1.5,s+4);r=(a.h*(.7+.02*std::max(0.,T))+.8*b.h)*much*(x>p->L*.10&&x<p->L*.95&&std::abs(z)<p->wide(x)-5?.35:1);
            // The town's strip and what is walked along it keep their ground; beyond it the skin lies broken.
            const double along=std::max({0.,-x-p->L*.03,x-p->L*1.02}),bow_=22*std::clamp((p->L*.24-x)/(p->L*.14),0.,1.),out=std::clamp((std::max(off-bow_,along-6)-9)/7,0.,1.),far=out*out*(3-2*out);
            if(far>0){double g=0,g2=0;const double big=slabsAt(x+3*(noise3(x/60,z/60,4.5,s)-.5),z,22,.16,s+21,&g),mid=slabsAt(x,z,8,.21,s+22,&g2),small_=slabsAt(x,z,2.9,.26,s+23);
                r=r*(1-far)+far*much*((.80+.012*std::max(0.,T))*big+(1.0+.4*g)*mid+(.75+.5*std::max(g,g2))*small_);}
        }
        // The bank froze in layers, one flow on the other: treads and steep risers. Water from the drains has cut through them; the way down is trodden flat across both.
        if(T>1.5&&off>1.5&&off<64&&x>0&&x<L*.78){const auto soft=[](double t){t=std::clamp(t,0.,1.);return t*t*(3-2*t);};const int e=z<0?-1:1;const double in=soft((off-2)/6)*soft((64-off)/14)*soft((T-1.5)/3)*soft((L*.78-x)/20);
            const double q=(T+2.4*(noise3(x/31,z/31,9.5,s)-.5)+.9*(noise3(x/7,z/7,3.5,s)-.5))/3.1,f=q-std::floor(q);r=r*(1-.45*in)+in*.85*3.1*(soft((f-.5)/.5)-f);
            double cut=0;for(int k=0;k<GULLIES;++k){const Gully u=gullyOf(*p,s,e,k);if(std::abs(x-u.x)>45)continue;const double w_=u.wide+.045*off,d_=(x-gullyX(u,s,k,off))/w_;cut=std::max(cut,u.deep*soft(off/4)*std::exp(-d_*d_));}r-=in*std::min(cut,T*.5);
            const WayDown v=wayDown(*p,s,e);if(x>v.x0-1&&x<v.x1){const double m=soft(1.6-std::abs(off-wayOut(v,s,e,x))*.93/1.15);r=r*(1-m)-.2*m;}}
        return std::max(floe,p->land(x,z)+T+r);});
}
}
