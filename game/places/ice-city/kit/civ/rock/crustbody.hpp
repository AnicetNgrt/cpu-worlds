#pragma once
// The crust of cooled lava as a field of heights with finer relief on it, and how a ray finds it: Crust::trace() and Crust::blocks().
// Included from the place's crust.hpp, which says before how its relief looks: `crustEdges` (edges and pits at every size, or bumps below the second)
// and `crustNear` (how near to the surface the search for a hit may end, in pixels).
// A ray goes through a tree of boxes, four at a time. In a leaf of 4 x 4 cells it is asked at a few places whether it is under the surface. All of them
// have the same pixel, so what the relief leaves out there is worked out once a leaf, and four places at a time are compared with a roof over
// the finished surface: only those below it need the sixteen heights round them. Every step that decides is in f64, in the order it always had.
#include <immintrin.h>
#include <algorithm>
#include <cmath>
#include <functional>
#include <thread>
#include <vector>
namespace civ::rock {
// Set while a ray only wants to know which colour and true slope it meets (light from the walls and ground around): the fine normal and the glow are then not worked out. Colour and slope stay the same numbers.
inline thread_local bool colourOnly=false;
struct ColourOnly {bool was=colourOnly;ColourOnly(){colourOnly=true;}~ColourOnly(){colourOnly=was;}};
// Set while a ray only wants to know where it meets something and which way that faces: no colour either.
inline thread_local bool placeOnly=false;
struct PlaceOnly {bool was=placeOnly;explicit PlaceOnly(bool on){placeOnly=on;}~PlaceOnly(){placeOnly=was;}};
struct Crust {
    int N;double cell,half,cx,cz;std::vector<float> h,old;struct Range {float lo,hi;};std::vector<std::vector<Range>> level;double top=-1e9,low=1e9,crest=0;unsigned seed;
    std::vector<float> roof,over;      // never less than the finished surface, relief and all: over 2 x 2 cells, and over a leaf of 4 x 4. A point above it is not under, without asking the sixteen heights round it

    struct Hit {double t;P at,flat,normal;double old,fine;};
    // thick(x,z,age): height of the finished surface; age 0 fresh .. 1 old and grey. Below the ground or the lake it is simply not seen.
    Crust(int n,double half_,double x,double z,unsigned s,const std::function<double(double,double,double&)>& height):N(n),cell(2*half_/n),half(half_),cx(x),cz(z),h(size_t(n)*n),old(size_t(n)*n),seed(s){
        const auto part=[&](int a,int e){for(int j=a;j<e;++j)for(int i=0;i<N;++i){double age=0;h[size_t(j)*N+i]=float(height(cx-half+i*cell,cz-half+j*cell,age));old[size_t(j)*N+i]=float(age);}};
        std::vector<std::thread> t;for(int k=0;k<8;++k)t.emplace_back(part,N*k/8,N*(k+1)/8);for(auto& q:t)q.join();
        int m=N/4;std::vector<Range> leaf(size_t(m)*m);for(int j=0;j<m;++j)for(int i=0;i<m;++i){Range r{1e9f,-1e9f};for(int b=-1;b<6;++b)for(int a=-1;a<6;++a){const float v=h[size_t(std::clamp(4*j+b,0,N-1))*N+std::clamp(4*i+a,0,N-1)];r.lo=std::min(r.lo,v);r.hi=std::max(r.hi,v);}const float more=.27f*(r.hi-r.lo)+.25f;leaf[size_t(j)*m+i]={r.lo-more,r.hi+more};top=std::max(top,double(r.hi+more));low=std::min(low,double(r.lo-more));}
        level.push_back(std::move(leaf));for(m/=2;m>=1;m/=2){const auto& p=level.back();std::vector<Range> q(size_t(m)*m);for(int j=0;j<m;++j)for(int i=0;i<m;++i){Range r{1e9f,-1e9f};for(int b=0;b<2;++b)for(int a=0;a<2;++a){const Range& e=p[size_t(2*j+b)*2*m+2*i+a];r.lo=std::min(r.lo,e.lo);r.hi=std::max(r.hi,e.hi);}q[size_t(j)*m+i]=r;}level.push_back(std::move(q));}
        roofs();
    }
    // Each cell's cubic as sixteen control points: the surface never leaves their hull.
    void roofs(){
        const int m=N/4;const double relief=.5*.16*std::max(.5,2*cell)/(1-.47)+.004;const int H=(N+1)/2;std::vector<float> one(size_t(H)*H,-1e9f);const auto hull=[&](int a,int e){for(int J=a;J<e;++J)for(int j=std::max(1,2*J);j<std::min(N-2,2*J+2);++j)for(int i=1;i<N-2;++i){
            double c[4][4];for(int q=0;q<4;++q){const float* p=&h[size_t(j+q-1)*N+i-1];c[q][0]=p[1];c[q][1]=p[1]+(double(p[2])-p[0])/6;c[q][2]=p[2]-(double(p[3])-p[1])/6;c[q][3]=p[2];}
            double most=-1e9;for(int k=0;k<4;++k){const double u=c[1][k],v=c[2][k];most=std::max({most,u,v,u+(v-c[0][k])/6,v-(c[3][k]-u)/6});}float& to=one[size_t(J)*H+i/2];to=std::max(to,float(most+relief));}};
        std::vector<std::thread> w;for(int k=0;k<8;++k)w.emplace_back(hull,H*k/8,H*(k+1)/8);for(auto& q:w)q.join();
        over.assign(size_t(m)*m,-1e9f);for(int j=0;j<m;++j)for(int i=0;i<m;++i){float t=-1e9f;for(int b=-1;b<3;++b)for(int a=-1;a<3;++a)t=std::max(t,one[size_t(std::clamp(2*j+b,0,H-1))*H+std::clamp(2*i+a,0,H-1)]);over[size_t(j)*m+i]=t;}
        for(int j=0;j<H;++j)for(int i=0;i<H;++i)if(one[size_t(j)*H+i]<-1e8f)one[size_t(j)*H+i]=1e9f;roof=std::move(one);
        // The boxes above the leaves need not be higher than the roof under them. What a leaf's own box covers decides where its ray is asked: that stays.
        for(size_t l=1;l<level.size();++l){const int M=m>>l;for(int j=0;j<M;++j)for(int i=0;i<M;++i){float t=-1e9f;for(int k=0;k<4;++k){const size_t at=size_t(2*j+(k>>1))*2*M+2*i+(k&1);t=std::max(t,l==1?over[at]+.003f:level[l-1][at].hi);}float& hi=level[l][size_t(j)*M+i].hi;hi=std::min(hi,t);}}
        crest=level.back()[0].hi;
    }
    double grid(double x,double z,double* gx=nullptr,double* gz=nullptr,double* age=nullptr)const{
        const double a=std::clamp((x-cx+half)/cell,1.,N-2.001),b=std::clamp((z-cz+half)/cell,1.,N-2.001);const int i=int(a),j=int(b);const double u=a-i,v=b-j;if(age)*age=old[size_t(j)*N+i];
        const auto w=[](double t,double* q,double* g){q[0]=((2-t)*t-1)*t/2;q[1]=((3*t-5)*t*t+2)/2;q[2]=((4-3*t)*t+1)*t/2;q[3]=(t-1)*t*t/2;g[0]=(4*t-3*t*t-1)/2;g[1]=(9*t*t-10*t)/2;g[2]=(8*t-9*t*t+1)/2;g[3]=(3*t*t-2*t)/2;};
        double wu[4],gu[4],wv[4],gv[4];w(u,wu,gu);w(v,wv,gv);double y=0,dx=0,dz=0;for(int q=0;q<4;++q){const float* p=&h[size_t(j+q-1)*N+i-1];double r=0,s=0;for(int k=0;k<4;++k){r+=p[k]*wu[k];s+=p[k]*gu[k];}y+=r*wv[q];dx+=s*wv[q];dz+=r*gv[q];}
        if(gx)*gx=dx/cell;if(gz)*gz=dz/cell;return y;
    }
    // Finer than the grid: broken edges and blisters. Every octave leaves when it is finer than the pixel. Always within -.5 .. .5.
    // With crustEdges, edges and pits in turn at every size, never soft bumps: rounded ones read as wet clay.
    static double broken(double n,int i){const double e=.5-std::abs(2*n-1);if(i<2)return e;return crustEdges?(i%2==0?e:-e):n-.5;}
    // The octaves that a pixel of this size still shows: strength and width of each, and how far all together may reach.
    struct Grain {int n=0;double rest=0,part[7],wide[7];};
    Grain grain(double px)const{Grain g;double size=std::max(.5,2*cell),a=.16*size;for(int i=0;i<7&&size>.006;++i){const double keep=std::clamp(1.6-2.2*px/size,0.,1.);if(keep<=0)break;g.part[g.n]=keep*a;g.wide[g.n++]=size;g.rest+=keep*a*.5;size*=.45;a*=.47;}return g;}
    double octave(P p,const Grain& g,int i)const{return g.part[i]*broken(noise3(p.x/g.wide[i]+i*13.7,p.y/g.wide[i],p.z/g.wide[i],seed+unsigned(i)),i);}
    double rough(P p,const Grain& g)const{double s=0;for(int i=0;i<g.n;++i)s+=octave(p,g,i);return s;}
    // grid() without the slope: the same sums in the same order.
    double height(double x,double z)const{
        const double a=std::clamp((x-cx+half)/cell,1.,N-2.001),b=std::clamp((z-cz+half)/cell,1.,N-2.001);const int i=int(a),j=int(b);
        const auto w=[](double t,double* q){q[0]=((2-t)*t-1)*t/2;q[1]=((3*t-5)*t*t+2)/2;q[2]=((4-3*t)*t+1)*t/2;q[3]=(t-1)*t*t/2;};double wu[4],wv[4];w(a-i,wu);w(b-j,wv);
        const float* p=&h[size_t(j-1)*N+i-1];__m128 r0=_mm_loadu_ps(p),r1=_mm_loadu_ps(p+N),r2=_mm_loadu_ps(p+2*size_t(N)),r3=_mm_loadu_ps(p+3*size_t(N));_MM_TRANSPOSE4_PS(r0,r1,r2,r3);
        const auto part=[&](__m128 q,int k){return _mm256_mul_pd(_mm256_cvtps_pd(q),_mm256_set1_pd(wu[k]));};alignas(32) double y[4];_mm256_store_pd(y,_mm256_mul_pd(_mm256_add_pd(_mm256_add_pd(_mm256_add_pd(part(r0,0),part(r1,1)),part(r2,2)),part(r3,3)),_mm256_loadu_pd(wv)));return y[0]+y[1]+y[2]+y[3];
    }
    // A pixel's grain, worked out when the first place asks for it.
    struct Fine {const Crust& c;double px;Grain g;bool has=false;Fine(const Crust& c_,double px_):c(c_),px(px_){}const Grain& operator()(){if(!has){g=c.grain(px);has=true;}return g;}};
    double gap(P p,Fine& fine)const{const double y=p.y-height(p.x,p.z);return std::abs(y)>.45?y:y-rough(p,fine());}
    // gap(p)<=0 without the whole relief: an octave is only computed while those still missing could turn it round. Every one lies within half its strength.
    bool under(P p,Fine& fine)const{
        const double y=p.y-height(p.x,p.z);if(std::abs(y)>.45)return y<=0;const Grain& g=fine();
        double s=0,rest=g.rest;for(int i=0;i<g.n;++i){if(y>s+rest+1e-9)return false;if(y<s-rest-1e-9)return true;s+=octave(p,g,i);rest-=g.part[i]*.5;}
        return y-s<=0;
    }
    struct Ray {
        P o,d;double ix,iy,iz;__m256d O,D;bool level;      // level: along an axis or two, where no reciprocal helps
        Ray(P o_,P d_):o(o_),d(d_),O(_mm256_setr_pd(o_.x,o_.y,o_.z,0)),D(_mm256_setr_pd(d_.x,d_.y,d_.z,1)),level(std::abs(d_.x)<1e-12||std::abs(d_.y)<1e-12||std::abs(d_.z)<1e-12){
            const auto over=[](double v){return 1/(std::abs(v)<1e-12?std::copysign(1e-12,v):v);};ix=over(d.x);iy=over(d.y);iz=over(d.z);}
        P at(double t)const{return o+d*t;}
    };
    // Which of the places 0 to n on the way from a to b lie below the roof: one bit each. The others are not under.
    unsigned below(const Ray& r,double a,double b,int n)const{
        const auto all=[](double v){return _mm256_set1_pd(v);};const __m256d A=all(a),W=all(b-a),S=all(n),one=all(1),last=all(N-2.001),c=all(cell),H=all(half);const __m128i wide=_mm_set1_epi32((N+1)/2);unsigned in=0;
        for(int k=0;k<=n;k+=4){
            const __m256d t=_mm256_add_pd(A,_mm256_div_pd(_mm256_mul_pd(W,_mm256_setr_pd(k,k+1,k+2,k+3)),S));const auto at=[&](double o,double d){return _mm256_add_pd(all(o),_mm256_mul_pd(all(d),t));};
            const auto cellOf=[&](__m256d x,double mid){return _mm256_cvttpd_epi32(_mm256_min_pd(_mm256_max_pd(_mm256_div_pd(_mm256_add_pd(_mm256_sub_pd(x,all(mid)),H),c),one),last));};
            const __m128i i=cellOf(at(r.o.x,r.d.x),cx),j=cellOf(at(r.o.z,r.d.z),cz),q=_mm_add_epi32(_mm_mullo_epi32(_mm_srai_epi32(j,1),wide),_mm_srai_epi32(i,1));
            in|=(unsigned(_mm256_movemask_pd(_mm256_cmp_pd(at(r.o.y,r.d.y),_mm256_cvtps_pd(_mm_i32gather_ps(roof.data(),q,4)),_CMP_GT_OQ)))^15u)<<k;}
        return in&((2u<<n)-1);
    }
    // The part of the ray within the box of a leaf, exactly.
    bool span(const Ray& r,int i,int j,double from,double far,double& a,double& b)const{
        const double s=4*cell;const Range& q=level[0][size_t(j)*(N/4)+i];const double lo[3]={cx-half+i*s,q.lo,cz-half+j*s},hi[3]={cx-half+(i+1)*s,q.hi,cz-half+(j+1)*s};
        if(r.level){const double p[3]={r.o.x,r.o.y,r.o.z},v[3]={r.d.x,r.d.y,r.d.z};a=from;b=far;
            for(int k=0;k<3;++k){if(std::abs(v[k])<1e-12){if(p[k]<lo[k]||p[k]>hi[k])return false;continue;}double e=(lo[k]-p[k])/v[k],f=(hi[k]-p[k])/v[k];if(e>f)std::swap(e,f);a=std::max(a,e);b=std::min(b,f);}return a<=b;}
        const __m256d e=_mm256_div_pd(_mm256_sub_pd(_mm256_setr_pd(lo[0],lo[1],lo[2],from),r.O),r.D),f=_mm256_div_pd(_mm256_sub_pd(_mm256_setr_pd(hi[0],hi[1],hi[2],far),r.O),r.D),x=_mm256_min_pd(e,f),y=_mm256_max_pd(e,f);
        const __m128d p=_mm_max_pd(_mm256_castpd256_pd128(x),_mm256_extractf128_pd(x,1)),q_=_mm_min_pd(_mm256_castpd256_pd128(y),_mm256_extractf128_pd(y,1));a=_mm_cvtsd_f64(_mm_max_sd(p,_mm_unpackhi_pd(p,p)));b=_mm_cvtsd_f64(_mm_min_sd(q_,_mm_unpackhi_pd(q_,q_)));return a<=b;
    }
    // The four boxes below box i, j: where the ray enters and leaves their walls, a hair wider than exact, and their lowest and highest places. They share their planes: three across x and three across z.
    struct Four {__m256d in,out,lo,hi;int hit;};
    Four four(const Ray& r,int l,int i,int j,__m256d from,__m256d far)const{
        const double s=4*cell*(1<<l);const int M=(N/4)>>l;const auto all=[](double v){return _mm256_set1_pd(v);};Four q;
        const auto planes=[&](int a,double mid,double o,double inverse){return _mm256_mul_pd(_mm256_sub_pd(_mm256_add_pd(all(mid-half),_mm256_mul_pd(_mm256_setr_pd(a,a+1,a+2,a+2),all(s))),all(o)),all(inverse));};
        const __m256d x=planes(2*i,cx,r.o.x,r.ix),z=planes(2*j,cz,r.o.z,r.iz),x1=_mm256_permute4x64_pd(x,0x39),z1=_mm256_permute4x64_pd(z,0x39);
        q.in=_mm256_max_pd(_mm256_max_pd(_mm256_permute4x64_pd(_mm256_min_pd(x,x1),0x44),_mm256_permute4x64_pd(_mm256_min_pd(z,z1),0x50)),from);
        q.out=_mm256_min_pd(_mm256_min_pd(_mm256_permute4x64_pd(_mm256_max_pd(x,x1),0x44),_mm256_permute4x64_pd(_mm256_max_pd(z,z1),0x50)),far);
        const Range* const at=&level[size_t(l)][size_t(2*j)*M+2*i];const __m128 u=_mm_loadu_ps(&at[0].lo),v=_mm_loadu_ps(&at[M].lo);q.lo=_mm256_cvtps_pd(_mm_shuffle_ps(u,v,0x88));q.hi=_mm256_cvtps_pd(_mm_shuffle_ps(u,v,0xdd));q.hit=hits(q.in,q.out);return q;
    }
    static int hits(__m256d in,__m256d out){return _mm256_movemask_pd(_mm256_cmp_pd(in,_mm256_add_pd(out,_mm256_mul_pd(_mm256_set1_pd(1e-9),_mm256_add_pd(_mm256_set1_pd(1),_mm256_andnot_pd(_mm256_set1_pd(-0.),out)))),_CMP_LE_OQ));}
    // The part of the ray within the box round everything.
    bool whole(const Ray& r,double from,double far,double& a,double& b)const{
        const double x0=(cx-half-r.o.x)*r.ix,x1=(cx+half-r.o.x)*r.ix,z0=(cz-half-r.o.z)*r.iz,z1=(cz+half-r.o.z)*r.iz,y0=(low-r.o.y)*r.iy,y1=(crest-r.o.y)*r.iy;
        a=std::max(std::max(std::min(x0,x1),std::min(z0,z1)),std::max(std::min(y0,y1),from));b=std::min(std::min(std::max(x0,x1),std::max(z0,z1)),std::min(std::max(y0,y1),far));return a<=b+1e-9*(1+std::abs(b));
    }
    // A leaf that the ray passes above, as far as the box test can tell: in and out are a hair wider than what it covers.
    bool above(const Ray& r,int i,int j,double in,double out)const{return std::min(r.o.y+r.d.y*in,r.o.y+r.d.y*out)>over[size_t(j)*(N/4)+i]+2e-3;}
    // Goes through a leaf from a to b: at the first place under the surface after one that is not, hit(place before, place, pixel); if the ray begins there under the surface, begun(). True ends it.
    template<class Found,class Begun> __attribute__((always_inline)) bool leaf(const Ray& r,double a,double b,int steps,Fine& fine,const Found& hit,const Begun& begun)const{
        const auto at=[&](int k){return k?a+(b-a)*k/steps:a;};int last=-2;bool was=false;
        for(unsigned in=below(r,a,b,steps);in;in&=in-1){const int k=__builtin_ctz(in);const bool now=under(r.at(at(k)),fine);if(now&&!(last==k-1&&was)){if(!k){if(begun())return true;}else if(hit(at(k-1),at(k)))return true;}last=k;was=now;}
        return false;
    }
    bool trace(P o,P d,double from,double far,double pixel,Hit* out)const{
        if(!out)return blocks(o,d,from,far,pixel);
        const Ray r(o,d);double m0=0,m1=0;if(!whole(r,from,far,m0,m1))return false;const int M=N/4;struct Item {int l,i,j;double a,b;};Item st[96];int n=0;
        {int to[4][2],many=0;const int l=start(o,d,m0,m1,to,many);const double s=4*cell*(1<<l);for(int k=0;k<many;++k){const int i=to[k][0],j=to[k][1];const Range& q=level[size_t(l)][size_t(j)*(M>>l)+i];
            const double x0=(cx-half+i*s-o.x)*r.ix,x1=(cx-half+(i+1)*s-o.x)*r.ix,z0=(cz-half+j*s-o.z)*r.iz,z1=(cz-half+(j+1)*s-o.z)*r.iz,y0=(q.lo-o.y)*r.iy,y1=(q.hi-o.y)*r.iy,e=std::max(std::max(std::min(x0,x1),std::min(z0,z1)),std::max(std::min(y0,y1),from)),f=std::min(std::min(std::max(x0,x1),std::max(z0,z1)),std::min(std::max(y0,y1),far));
            if(e>f+1e-9*(1+std::abs(f)))continue;int w=n++;while(w>0&&st[w-1].a<e){st[w]=st[w-1];--w;}st[w]={l,i,j,e,f};}}
        int free=-1;const auto outside=[&]{if(free<0){Fine f(*this,pixel*from);free=!inside(o+d*from,f);}return free;};      // does the ray begin above the surface? Few ask
        const __m256d A=_mm256_set1_pd(from),B=_mm256_set1_pd(far),y=_mm256_set1_pd(o.y),iy=_mm256_set1_pd(r.iy);
        while(n){
            const Item q=st[--n];if(q.l>0){
                Four c=four(r,q.l-1,q.i,q.j,A,B);const __m256d y0=_mm256_mul_pd(_mm256_sub_pd(c.lo,y),iy),y1=_mm256_mul_pd(_mm256_sub_pd(c.hi,y),iy);c.in=_mm256_max_pd(c.in,_mm256_min_pd(y0,y1));c.out=_mm256_min_pd(c.out,_mm256_max_pd(y0,y1));
                alignas(32) double e[4],f[4];_mm256_store_pd(e,c.in);_mm256_store_pd(f,c.out);const int first=n;
                for(int hit=hits(c.in,c.out);hit;hit&=hit-1){const int k=__builtin_ctz(hit),i=2*q.i+(k&1),j=2*q.j+(k>>1);if(q.l==1&&above(r,i,j,e[k],f[k]))continue;int w=n++;while(w>first&&st[w-1].a<e[k]){st[w]=st[w-1];--w;}st[w]={q.l-1,i,j,e[k],f[k]};}
                continue;}
            double a,b;if(!span(r,q.i,q.j,from,far,a,b)||std::min(o.y+d.y*a,o.y+d.y*b)>over[size_t(q.j)*M+q.i]+1e-3)continue;
            const double px=std::max(.002,pixel*a);const int steps=std::clamp(int((b-a)/std::max(cell*.5,px))+2,3,px>.3?6:18);Fine fine(*this,px);
            if(leaf(r,a,b,steps,fine,[&](double p,double q){
                    double gp=gap(o+d*p,fine),gq=gap(o+d*q,fine);for(int m=0;m<7;++m){const double t=p+(q-p)*std::clamp(gp/(gp-gq),.08,.92),g=gap(o+d*t,fine);if(std::abs(g)<crustNear*px){q=t;break;}if(g>0){p=t;gp=g;}else{q=t;gq=g;}}
                    fill(*out,o+d*q,q,px,fine());return true;},
                [&]{if(a<=from+1e-6||!outside())return false;fill(*out,o+d*a,a,px,fine());return true;}))return true;      // came in below the surface: between two cells, so this is it
        }
        return false;
    }
    // Is a place under the surface? As under(), but asks the roof first.
    bool inside(P p,Fine& fine)const{const int i=int(std::clamp((p.x-cx+half)/cell,1.,N-2.001)),j=int(std::clamp((p.z-cz+half)/cell,1.,N-2.001));return p.y<=roof[size_t(j>>1)*((N+1)/2)+(i>>1)]&&under(p,fine);}
    // A short ray need not start at the top: the finest level of which four boxes hold its whole way from a to b. Those it passes above are left out; none left: it is free.
    int start(P o,P d,double a,double b,int (*to)[2],int& many)const{
        const double w=2e-3+1e-9*std::abs(b),x0=std::min(o.x+d.x*a,o.x+d.x*b)-w-cx+half,x1=std::max(o.x+d.x*a,o.x+d.x*b)+w-cx+half,z0=std::min(o.z+d.z*a,o.z+d.z*b)-w-cz+half,z1=std::max(o.z+d.z*a,o.z+d.z*b)+w-cz+half,y=std::min(o.y+d.y*a,o.y+d.y*b)-w,wide=std::max(x1-x0,z1-z0);
        int l=0;double s=4*cell;while(l+1<int(level.size())&&s<wide)s*=2,++l;const int M=(N/4)>>l;const auto at=[&](double v){return int(std::clamp(std::floor(v/s),0.,double(M-1)));};const int i0=at(x0),i1=at(x1),j0=at(z0),j1=at(z1);
        many=0;for(int j=j0;j<=j1;++j)for(int i=i0;i<=i1;++i)if(y<=(l?level[size_t(l)][size_t(j)*M+i].hi:over[size_t(j)*M+i]+.003f)){to[many][0]=i;to[many++][1]=j;}return l;
    }
    // Yes or no: is anything in the way? The same answer as trace() with a hit to fill, for the nine of ten rays that only ask for shadow. The order does not matter, so
    // the leaf that stopped the last ray of a similar direction comes first, and a ray that dips below everything a box holds has met its surface without looking further down.
    bool blocks(P o,P d,double from,double far,double pixel)const{
        const Ray r(o,d);double m0=0,m1=0;if(!whole(r,from,far,m0,m1))return false;const int M=N/4;int to[4][2],many=0;const int first=start(o,d,m0,m1,to,many);if(!many)return false;
        int free=-1;const auto outside=[&]{if(free<0){Fine f(*this,pixel*from);free=!inside(o+d*from,f);}return free;};
        const auto stops=[&](int i,int j){
            double a,b;if(!span(r,i,j,from,far,a,b)||std::min(o.y+d.y*a,o.y+d.y*b)>over[size_t(j)*M+i]+1e-3)return false;Fine fine(*this,std::max(.12,pixel*a));
            return leaf(r,a,b,std::clamp(int((b-a)/(1.5*cell))+1,2,5),fine,[](double,double){return true;},[&]{return a>from+1e-6&&outside();});};
        struct Last {const Crust* of=nullptr;int i=0,j=0;};static thread_local Last last[64];Last& was=last[(d.x>0)|(d.z>0)<<1|(std::abs(d.x)>std::abs(d.z))<<2|std::clamp(int(d.y*8),0,7)<<3];
        if(was.of==this&&was.i<M&&was.j<M&&stops(was.i,was.j))return true;
        const auto all=[](double v){return _mm256_set1_pd(v);};const __m256d A=all(from),B=all(far),y=all(o.y),v=all(d.y),hair=all(1e-6);
        struct Item {int l,i,j;};Item st[96];int n=0;const double s=4*cell*(1<<first);
        for(int k=0;k<many;++k){const int i=to[k][0],j=to[k][1];const Range& q=level[size_t(first)][size_t(j)*(M>>first)+i];const double x0=(cx-half+i*s-o.x)*r.ix,x1=(cx-half+(i+1)*s-o.x)*r.ix,z0=(cz-half+j*s-o.z)*r.iz,z1=(cz-half+(j+1)*s-o.z)*r.iz,e=std::max(std::max(std::min(x0,x1),std::min(z0,z1)),from),f=std::min(std::min(std::max(x0,x1),std::max(z0,z1)),far);
            if(e>f+1e-9*(1+std::abs(f)))continue;const double least=std::min(o.y+d.y*e,o.y+d.y*f);if(least>q.hi+1e-6)continue;if(least<q.lo-1e-6&&e<=f&&outside())return true;st[n++]={first,i,j};}
        while(n){
            const Item q=st[--n];if(!q.l){if(stops(q.i,q.j)){was={this,q.i,q.j};return true;}continue;}
            const Four c=four(r,q.l-1,q.i,q.j,A,B);const __m256d ye=_mm256_add_pd(y,_mm256_mul_pd(v,c.in)),yf=_mm256_add_pd(y,_mm256_mul_pd(v,c.out)),least=_mm256_min_pd(ye,yf),floor=_mm256_sub_pd(c.lo,hair);
            const auto bits=[](__m256d m){return _mm256_movemask_pd(m);};int hit=c.hit&~bits(_mm256_cmp_pd(least,_mm256_add_pd(c.hi,hair),_CMP_GT_OQ));const int dips=hit&bits(_mm256_cmp_pd(least,floor,_CMP_LT_OQ));
            if(dips){if(dips&bits(_mm256_cmp_pd(c.in,c.out,_CMP_LE_OQ))&&outside())return true;hit&=~(dips&bits(_mm256_cmp_pd(_mm256_max_pd(ye,yf),floor,_CMP_LT_OQ)));}
            for(;hit;hit&=hit-1){const int k=__builtin_ctz(hit),i=2*q.i+(k&1),j=2*q.j+(k>>1);alignas(32) double w[4];if(q.l==1){_mm256_store_pd(w,least);if(w[k]>over[size_t(j)*M+i]+2e-3)continue;}st[n++]={q.l-1,i,j};}
        }
        return false;
    }
    void fill(Hit& q,P p,double t,double px,const Grain& g)const{
        double gx,gz;grid(p.x,p.z,&gx,&gz,&q.old);q.t=t;q.at=p;q.flat=P{-gx,1,-gz}.unit();const double e=std::max(.008,px*.6),r=placeOnly?0:rough(p,g);q.fine=r;if(colourOnly||placeOnly){q.normal=q.flat;return;}
        const P s{(rough({p.x+e,p.y,p.z},g)-r)/e,(rough({p.x,p.y+e,p.z},g)-r)/e,(rough({p.x,p.y,p.z+e},g)-r)/e};q.normal=P{-gx-s.x,1-s.y,-gz-s.z}.unit();
    }
};
}
