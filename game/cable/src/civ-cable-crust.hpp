#pragma once
// COPY of civ/rock/share/rock-1951 (crust.hpp up to struct Crust, broken() of lip.hpp), released for the ring by ad7378fe48484eefe on 22 December 2026. Needs P and skin of the kit.
// COOLED LAVA CRUST as one drawn surface: plates that froze, broke and were pushed over each other, ropes where the skin was still soft,
// climbing against what stands in its way. One height field per place; the maker of the city and the picture use the same plan.
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <immintrin.h>
namespace civ::rock {
inline double noise3(double x,double y,double z,unsigned seed){      // smooth, 0..1, one wave per metre
    const auto h=[&](int64_t i,int64_t j,int64_t k){uint64_t q=uint64_t(i)*0x9e3779b97f4a7c15ull^uint64_t(j)*0xc2b2ae3d27d4eb4full^uint64_t(k)*0x165667b19e3779f9ull^uint64_t(seed)*0x27d4eb2f165667c5ull;q=(q^(q>>31))*0xbf58476d1ce4e5b9ull;q^=q>>29;q*=0x94d049bb133111ebull;return double((q^(q>>32))>>11)*0x1p-53;};
    const double fx=std::floor(x),fy=std::floor(y),fz=std::floor(z);const auto e=[](double t){return t*t*(3-2*t);};const double a=e(x-fx),b=e(y-fy),c=e(z-fz);const int64_t i=int64_t(fx),j=int64_t(fy),k=int64_t(fz);const auto m=[](double p,double q,double t){return p+(q-p)*t;};
    return m(m(m(h(i,j,k),h(i+1,j,k),a),m(h(i,j+1,k),h(i+1,j+1,k),a),b),m(m(h(i,j,k+1),h(i+1,j,k+1),a),m(h(i,j+1,k+1),h(i+1,j+1,k+1),a),b),c);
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
    if(r(ci,cj,8)<.55){const double across=-x0*std::sin(tilt)+z0*std::cos(tilt),g=(along+1.1*across*across/size+.9*wave*(noise3(x/wave*.35,3.5,z/wave*.35,seed)-.5))/wave,f=2*std::abs(g-std::floor(g)-.5),k=std::clamp(edge/(size*.09)-.4,0.,1.)*std::clamp(1.4-2.2*std::abs(across)/size,0.,1.);s.rope=k*(std::sqrt(std::max(0.,1-f*f))-.785);s.h+=.30*wave*s.rope;}
    return s;
}
// A floe's side: it rises over a few cells of the grid. A jump from one cell to the next would stand there as a comb of spikes.
inline double rimUp(double in,double wide){const double t=std::clamp(in/wide,0.,1.);return t*t*(3-2*t);}
struct Crust {
    int N;double cell,half,cx,cz;std::vector<float> h,old;struct Range {float lo,hi;};std::vector<std::vector<Range>> level;double top=-1e9,low=1e9;unsigned seed;
    struct Hit {double t;P at,flat,normal;double old,fine;};
    // thick(x,z,age): height of the finished surface; age 0 fresh .. 1 old and grey. Below the ground or the lake it is simply not seen.
    Crust(int n,double half_,double x,double z,unsigned s,const std::function<double(double,double,double&)>& height):N(n),cell(2*half_/n),half(half_),cx(x),cz(z),h(size_t(n)*n),old(size_t(n)*n),seed(s){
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
    // Finer than the grid: broken edges and blisters. Every octave leaves when it is finer than the pixel.
    double rough(P p,double px)const{double s=0,size=std::max(.5,2*cell),a=.16*size;for(int i=0;i<7&&size>.006;++i){const double keep=std::clamp(1.6-2.2*px/size,0.,1.);if(keep<=0)break;const double n=noise3(p.x/size+i*13.7,p.y/size,p.z/size,seed+unsigned(i));s+=keep*a*(i<2?.5-std::abs(2*n-1):n-.5);size*=.45;a*=.47;}return s;}
    double gap(P p,double px)const{const double y=p.y-grid(p.x,p.z);return std::abs(y)>.45?y:y-rough(p,px);}
    // The height alone: the same sums in the same order as grid(), so the same number to the last bit.
    double plain(double x,double z)const{
        const double a=std::clamp((x-cx+half)/cell,1.,N-2.001),b=std::clamp((z-cz+half)/cell,1.,N-2.001);const int i=int(a),j=int(b);const double u=a-i,v=b-j;
        const auto w=[](double t,double* q){q[0]=((2-t)*t-1)*t/2;q[1]=((3*t-5)*t*t+2)/2;q[2]=((4-3*t)*t+1)*t/2;q[3]=(t-1)*t*t/2;};
        double wu[4],wv[4];w(u,wu);w(v,wv);double y=0;for(int q=0;q<4;++q){const float* p=&h[size_t(j+q-1)*N+i-1];double r=0;for(int k=0;k<4;++k)r+=p[k]*wu[k];y+=r*wv[q];}return y;
    }
    // gap(p,px)>0, without the octaves of rough() that can no longer change the answer: octave i moves it by at most half its size, and `rest` is what all the following ones could still add.
    bool over(P p,double px)const{
        const double y=p.y-plain(p.x,p.z);if(std::abs(y)>.45)return y>0;
        double s=0,size=std::max(.5,2*cell),a=.16*size,rest=a*.5/(1-.47)*1.0001+1e-9;if(std::abs(y)>rest)return y>0;
        for(int i=0;i<7&&size>.006;++i){const double keep=std::clamp(1.6-2.2*px/size,0.,1.);if(keep<=0)break;const double n=noise3(p.x/size+i*13.7,p.y/size,p.z/size,seed+unsigned(i));s+=keep*a*(i<2?.5-std::abs(2*n-1):n-.5);size*=.45;a*=.47;rest=a*.5/(1-.47)*1.0001+1e-9;if(std::abs(y-s)>rest)return y-s>0;}
        return y-s>0;
    }
    static bool quick(){static const bool yes=[]{const char* e=std::getenv("PERI_CIV_CABLE_QUICK");return !(e&&*e=='0');}();return yes;}      // 0: the old search, only for comparing
    // Same surface, same steps, same answer as slow() below: only signs are needed until the ray has crossed.
    // Starts at the cells the ray can reach (at most two by two of the smallest size that spans it) instead of at the top, and looks at the four children of a cell together: the same quotients and comparisons, so the same cells in the same order.
    // bareHit: only the distance and the place are wanted.
    bool trace(P o,P d,double from,double far,double pixel,Hit* out,bool bareHit=false)const{
        if(!quick())return slow(o,d,from,far,pixel,out);
        struct Item {int l,i,j;double a,b;};Item st[96];int n=0;const int top_=int(level.size())-1;const int M=N/4;
        const auto give=[&](P p,double t,double px){if(bareHit){out->t=t;out->at=p;}else fill(*out,p,t,px);};
        const bool level_=std::abs(d.x)<1e-12||std::abs(d.y)<1e-12||std::abs(d.z)<1e-12;const auto span=[&](int l,int i,int j,double& a,double& b){
            const double s=4*cell*(1<<l);const Range& r=level[size_t(l)][size_t(j)*(M>>l)+i];const double lo[3]={cx-half+i*s,r.lo,cz-half+j*s},hi[3]={cx-half+(i+1)*s,r.hi,cz-half+(j+1)*s},p[3]={o.x,o.y,o.z},v[3]={d.x,d.y,d.z};a=from;b=far;
            for(int k=0;k<3;++k){if(std::abs(v[k])<1e-12){if(p[k]<lo[k]||p[k]>hi[k])return false;continue;}double e=(lo[k]-p[k])/v[k],f=(hi[k]-p[k])/v[k];if(e>f)std::swap(e,f);a=std::max(a,e);b=std::min(b,f);if(a>b)return false;}return true;};
        const auto sorted=[](Item* c,int m){for(int k=1;k<m;++k){const Item v=c[k];int e=k;while(e>0&&v.a>c[e-1].a){c[e]=c[e-1];--e;}c[e]=v;}};      // farthest first
        Item root{top_,0,0,0,0};if(!span(top_,0,0,root.a,root.b))return false;int above=-1;
        {   // the part of the ray inside the whole box, on the ground plan
            const double x0=o.x+d.x*root.a-cx+half,x1=o.x+d.x*root.b-cx+half,z0=o.z+d.z*root.a-cz+half,z1=o.z+d.z*root.b-cz+half,g=1e-6;const double xa=std::min(x0,x1)-g,xb=std::max(x0,x1)+g,za=std::min(z0,z1)-g,zb=std::max(z0,z1)+g,need=std::max(xb-xa,zb-za);
            int l=0;while(l<top_&&4*cell*(1<<l)<need)++l;
            if(l>=top_-1)st[n++]=root;else{const double s=4*cell*(1<<l);const int m=(M>>l)-1,ia=std::clamp(int(std::floor(xa/s)),0,m),ib=std::clamp(int(std::floor(xb/s)),0,m),ja=std::clamp(int(std::floor(za/s)),0,m),jb=std::clamp(int(std::floor(zb/s)),0,m);
                for(int j=ja;j<=jb;++j)for(int i=ia;i<=ib;++i){Item e{l,i,j,0,0};if(span(l,i,j,e.a,e.b))st[n++]=e;}if(out)sorted(st,n);}
        }
        const __m256d dx=_mm256_set1_pd(d.x),dy=_mm256_set1_pd(d.y),dz=_mm256_set1_pd(d.z),ox=_mm256_set1_pd(o.x),oy=_mm256_set1_pd(o.y),oz=_mm256_set1_pd(o.z),near4=_mm256_set1_pd(from),far4=_mm256_set1_pd(far);
        while(n){
            const Item q=st[--n];if(q.l>0){Item c[4];int m=0;
                if(level_){for(int k=0;k<4;++k){Item e{q.l-1,2*q.i+(k&1),2*q.j+(k>>1),0,0};if(span(e.l,e.i,e.j,e.a,e.b))c[m++]=e;}}
                else{const int l=q.l-1,i=2*q.i,j=2*q.j,w=M>>l;const double s=4*cell*(1<<l),X0=cx-half+i*s,X1=cx-half+(i+1)*s,X2=cx-half+(i+2)*s,Z0=cz-half+j*s,Z1=cz-half+(j+1)*s,Z2=cz-half+(j+2)*s;
                    const float *r0=&level[size_t(l)][size_t(j)*w+i].lo,*r1=&level[size_t(l)][size_t(j+1)*w+i].lo;const __m128 a_=_mm_loadu_ps(r0),b_=_mm_loadu_ps(r1);
                    const __m256d ylo=_mm256_cvtps_pd(_mm_shuffle_ps(a_,b_,_MM_SHUFFLE(2,0,2,0))),yhi=_mm256_cvtps_pd(_mm_shuffle_ps(a_,b_,_MM_SHUFFLE(3,1,3,1)));
                    const auto cut=[](__m256d lo,__m256d hi,__m256d p,__m256d v,__m256d& a,__m256d& b){const __m256d e=_mm256_div_pd(_mm256_sub_pd(lo,p),v),f=_mm256_div_pd(_mm256_sub_pd(hi,p),v);a=_mm256_max_pd(a,_mm256_min_pd(e,f));b=_mm256_min_pd(b,_mm256_max_pd(e,f));};
                    __m256d a=near4,b=far4;cut(_mm256_setr_pd(X0,X1,X0,X1),_mm256_setr_pd(X1,X2,X1,X2),ox,dx,a,b);cut(ylo,yhi,oy,dy,a,b);cut(_mm256_setr_pd(Z0,Z0,Z1,Z1),_mm256_setr_pd(Z1,Z1,Z2,Z2),oz,dz,a,b);
                    int yes=_mm256_movemask_pd(_mm256_cmp_pd(a,b,_CMP_LE_OQ));alignas(32) double A[4],B[4];_mm256_store_pd(A,a);_mm256_store_pd(B,b);while(yes){const int k=__builtin_ctz(unsigned(yes));yes&=yes-1;c[m++]={l,i+(k&1),j+(k>>1),A[k],B[k]};}}
                if(out)sorted(c,m);for(int k=0;k<m;++k)st[n++]=c[k];continue;}      // a shadow only asks whether, not where first
            const double px=std::max(out?.002:.12,pixel*q.a);const int steps=out?std::clamp(int((q.b-q.a)/std::max(cell*.5,px))+2,3,px>.3?6:18):std::clamp(int((q.b-q.a)/(1.5*cell))+1,2,5);double a=q.a;bool sa=over(o+d*a,px);
            if(!sa&&q.a>from+1e-6){if(above<0)above=over(o+d*from,pixel*from);if(above){if(out)give(o+d*a,a,px);return true;}}
            for(int k=1;k<=steps;++k){const double b=q.a+(q.b-q.a)*k/steps;const bool sb=over(o+d*b,px);
                if(sa&&!sb){if(!out)return true;double p=a,r=b,gp=gap(o+d*a,px),gr=gap(o+d*b,px);for(int m=0;m<7;++m){const double t=p+(r-p)*std::clamp(gp/(gp-gr),.08,.92),g=gap(o+d*t,px);if(g>0){p=t;gp=g;}else{r=t;gr=g;}}if(out)give(o+d*r,r,px);return true;}
                a=b;sa=sb;}
        }
        return false;
    }
    bool slow(P o,P d,double from,double far,double pixel,Hit* out)const{
        struct Item {int l,i,j;double a,b;};Item st[96];int n=0;const int top_=int(level.size())-1;const int M=N/4;const auto span=[&](int l,int i,int j,double& a,double& b){
            const double s=4*cell*(1<<l);const Range& r=level[size_t(l)][size_t(j)*(M>>l)+i];const double lo[3]={cx-half+i*s,r.lo,cz-half+j*s},hi[3]={cx-half+(i+1)*s,r.hi,cz-half+(j+1)*s},p[3]={o.x,o.y,o.z},v[3]={d.x,d.y,d.z};a=from;b=far;
            for(int k=0;k<3;++k){if(std::abs(v[k])<1e-12){if(p[k]<lo[k]||p[k]>hi[k])return false;continue;}double e=(lo[k]-p[k])/v[k],f=(hi[k]-p[k])/v[k];if(e>f)std::swap(e,f);a=std::max(a,e);b=std::min(b,f);}return a<=b;};
        Item root{top_,0,0,0,0};if(!span(top_,0,0,root.a,root.b))return false;st[n++]=root;const bool above=gap(o+d*from,pixel*from)>0;
        while(n){
            const Item q=st[--n];if(q.l>0){Item c[4];int m=0;for(int k=0;k<4;++k){Item e{q.l-1,2*q.i+(k&1),2*q.j+(k>>1),0,0};if(span(e.l,e.i,e.j,e.a,e.b))c[m++]=e;}std::sort(c,c+m,[](const Item& a,const Item& b){return a.a>b.a;});for(int k=0;k<m;++k)st[n++]=c[k];continue;}
            const double px=std::max(out?.002:.12,pixel*q.a);const int steps=out?std::clamp(int((q.b-q.a)/std::max(cell*.5,px))+2,3,px>.3?6:18):std::clamp(int((q.b-q.a)/(1.5*cell))+1,2,5);double a=q.a,ga=gap(o+d*a,px);
            if(above&&ga<=0&&q.a>from+1e-6){if(out)fill(*out,o+d*a,a,px);return true;}     // came in below the surface: between two cells, so this is it
            for(int k=1;k<=steps;++k){const double b=q.a+(q.b-q.a)*k/steps,gb=gap(o+d*b,px);
                if(ga>0&&gb<=0){if(!out)return true;double p=a,r=b,gp=ga,gr=gb;for(int m=0;m<7;++m){const double t=p+(r-p)*std::clamp(gp/(gp-gr),.08,.92),g=gap(o+d*t,px);if(g>0){p=t;gp=g;}else{r=t;gr=g;}}if(out)fill(*out,o+d*r,r,px);return true;}
                a=b;ga=gb;}
        }
        return false;
    }
    void fill(Hit& q,P p,double t,double px)const{
        double gx,gz;grid(p.x,p.z,&gx,&gz,&q.old);q.t=t;q.at=p;q.flat=P{-gx,1,-gz}.unit();const double e=std::max(.008,px*.6),r=rough(p,px);q.fine=r;
        const P g{(rough({p.x+e,p.y,p.z},px)-r)/e,(rough({p.x,p.y+e,p.z},px)-r)/e,(rough({p.x,p.y,p.z+e},px)-r)/e};q.normal=P{-gx-g.x,1-g.y,-gz-g.z}.unit();
    }
};
// Broken rock: every block a plane of its own lean and depth; they meet in edges and steps, without the raised rims and open cracks that lava skin has.
inline double broken(double x,double y,double size,unsigned seed){
    const double X=x+size*.7*(noise3(x/size*.6,1.5,y/size*.6,seed)-.5),Y=y*1.35+size*.7*(noise3(x/size*.6,7.5,y/size*.6,seed)-.5);const int I=int(std::floor(X/size)),J=int(std::floor(Y/size));const auto r=[&](int i,int j,unsigned k){return skin::rnd(i,j,seed+k*131);};
    double best=1e9,a=0,b=0;int ci=0,cj=0;for(int j=J-1;j<=J+1;++j)for(int i=I-1;i<=I+1;++i){const double p=X-(i+r(i,j,1))*size,q=Y-(j+r(j,i,2))*size,d=std::max(std::abs(p*.8+q*.6),std::abs(q*.8-p*.6))+.35*std::hypot(p,q);if(d<best){best=d;a=p;b=q;ci=i;cj=j;}}
    return size*.30*(r(ci,cj,5)-.5)+a*.85*(r(ci,cj,3)-.5)+b*.75*(r(cj,ci,4)-.42);
}
}
