#pragma once
#include <atomic>
#include <cstdlib>
// One craft as exact solids, for the engine's render(). Reads what craft-out.mjs wrote. No light and no sky in here:
// trace() says what a ray meets, look() what it is made of; the engine's one light call does the rest.
//   craft::Craft c=craft::Craft::load(file);
//   craft::Seen s; if(c.trace(o,d,1e-3,s)) { craft::Look k=c.look(s,o+d*s.t,px); ... }
//   c.blocked(o,d,from,to)      shadow and openness; clear glass lets light pass
// o, d in the craft's own metres: x starboard, y up, z to the bow, 0 0 0 pad level under the middle.
// Round things are solved on the true curve (no facets); boxes have round edges of the radius their material takes.
#include "solid.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <memory>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>
#include <immintrin.h>
namespace craft {
struct Tally {long long n=0,cycles=0,evals=0,nets=0;};inline thread_local Tally parts[32];inline thread_local long phase[8]={};      // only for measuring: evaluations of a hull: 0 start, 1 approach, 2 halving after a step into matter, 3 last halving, 4 careful turn; 5 to 7 how often 2, 3 and 4

inline thread_local long steps[2]={0,0};      // only for measuring: nodes entered, parts tried
using civ::P;using civ::Solid;
inline P mul(P a,P b){return {a.x*b.x,a.y*b.y,a.z*b.z};}
inline P mix(P a,P b,double t){return a+(b-a)*t;}
inline double mix(double a,double b,double t){return a+(b-a)*t;}
inline double step(double a,double b,double x){x=std::clamp((x-a)/(b-a),0.,1.);return x*x*(3-2*x);}
struct Frame {P b,x{1,0,0},y{0,1,0},z{0,0,1};P in(P p)const{p=p-b;return {p.dot(x),p.dot(y),p.dot(z)};}P turn(P d)const{return {d.dot(x),d.dot(y),d.dot(z)};}P out(P d)const{return x*d.x+y*d.y+z*d.z;}};
struct Sec {double x=0,y=0,w=1,t=1,b=1,n=2;};
enum Shape {RoundBox,Exact,Hull,Shell,Rib};
// Smooth bodies: superellipse sections along z, a smooth curve between them.
inline thread_local long work[4]={0,0,0,0};                                // counts for tests: curve evaluations, solids tried, safety net asked, net out of steps too
inline thread_local bool stepwise=false;                                 // for tests: shells by steps, as before
inline thread_local int why=0;                                          // for tests, why a smooth body was not met: 0 never entered its box, 1 out of steps, 2 passed by the careful turn, 3 careful turn not asked, 5 begins in matter and never leaves it, 6 begins in matter and left it, 7 hit out of range
// Four powers x^n at once, x > 0, relative error below 1e-11. The same instructions on every machine, so the same bits.
inline __m256d powers(__m256d x,__m256d n){
    const __m256d one=_mm256_set1_pd(1);x=_mm256_max_pd(x,_mm256_set1_pd(1e-90));
    const __m256i bits=_mm256_castpd_si256(x),half=_mm256_set1_epi64x(0x3fe6a09e667f3bcdLL),shift=_mm256_sub_epi64(bits,half);      // mantissa between sqrt(1/2) and sqrt(2)
    const __m256i e=_mm256_and_si256(shift,_mm256_set1_epi64x((long long)0xfff0000000000000ULL));const __m256d m=_mm256_castsi256_pd(_mm256_sub_epi64(bits,e));
    const __m256i magic=_mm256_castpd_si256(_mm256_set1_pd(6755399441055744.));      // the exponent as a double: arithmetic shift by 52 through 32 bit halves
    const __m256i hi=_mm256_srai_epi32(_mm256_shuffle_epi32(e,_MM_SHUFFLE(3,3,1,1)),20);const __m256i ex=_mm256_blend_epi32(hi,_mm256_srai_epi32(hi,31),0xaa);
    const __m256d k=_mm256_sub_pd(_mm256_castsi256_pd(_mm256_add_epi64(ex,magic)),_mm256_castsi256_pd(magic));
    const __m256d s=_mm256_div_pd(_mm256_sub_pd(m,one),_mm256_add_pd(m,one)),z=_mm256_mul_pd(s,s);constexpr double L=2.8853900817779268;      // 2/ln 2
    __m256d q=_mm256_set1_pd(L/15);for(double w:{L/13,L/11,L/9,L/7,L/5,L/3,L})q=_mm256_fmadd_pd(q,z,_mm256_set1_pd(w));
    __m256d y=_mm256_mul_pd(n,_mm256_fmadd_pd(q,s,k));y=_mm256_min_pd(_mm256_max_pd(y,_mm256_set1_pd(-1000)),_mm256_set1_pd(1000));
    const __m256d whole=_mm256_add_pd(y,_mm256_castsi256_pd(magic)),r=_mm256_mul_pd(_mm256_sub_pd(y,_mm256_sub_pd(whole,_mm256_castsi256_pd(magic))),_mm256_set1_pd(.69314718055994531));
    __m256d p=_mm256_set1_pd(1/3628800.);for(double w:{1/362880.,1/40320.,1/5040.,1/720.,1/120.,1/24.,1/6.,.5,1.,1.})p=_mm256_fmadd_pd(p,r,_mm256_set1_pd(w));
    return _mm256_castsi256_pd(_mm256_add_epi64(_mm256_castpd_si256(p),_mm256_slli_epi64(_mm256_castpd_si256(whole),52)));
}
// The same in single precision, relative error below 1e-6: for steps that are still far from the hull.
inline __m128 powersf(__m128 x,__m128 n){
    const __m128 one=_mm_set1_ps(1);x=_mm_max_ps(x,_mm_set1_ps(1e-30f));const __m128i bits=_mm_castps_si128(x),shift=_mm_sub_epi32(bits,_mm_set1_epi32(0x3f3504f3)),e=_mm_and_si128(shift,_mm_set1_epi32(int(0xff800000)));
    const __m128 m=_mm_castsi128_ps(_mm_sub_epi32(bits,e)),k=_mm_cvtepi32_ps(_mm_srai_epi32(e,23)),s=_mm_div_ps(_mm_sub_ps(m,one),_mm_add_ps(m,one)),z=_mm_mul_ps(s,s);constexpr float L=2.88539008f;
    const __m128 z2=_mm_mul_ps(z,z),q=_mm_fmadd_ps(_mm_fmadd_ps(_mm_set1_ps(L/7),z,_mm_set1_ps(L/5)),z2,_mm_fmadd_ps(_mm_set1_ps(L/3),z,_mm_set1_ps(L)));
    const __m128 y=_mm_min_ps(_mm_max_ps(_mm_mul_ps(n,_mm_fmadd_ps(q,s,k)),_mm_set1_ps(-120)),_mm_set1_ps(120));const __m128i w=_mm_cvtps_epi32(y);
    const __m128 r=_mm_mul_ps(_mm_sub_ps(y,_mm_cvtepi32_ps(w)),_mm_set1_ps(.693147181f)),r2=_mm_mul_ps(r,r);
    const __m128 a=_mm_fmadd_ps(r,_mm_set1_ps(1),one),b=_mm_fmadd_ps(r,_mm_set1_ps(1/6.f),_mm_set1_ps(.5f)),d=_mm_fmadd_ps(r,_mm_set1_ps(1/120.f),_mm_set1_ps(1/24.f)),p=_mm_fmadd_ps(_mm_fmadd_ps(_mm_fmadd_ps(_mm_set1_ps(1/720.f),r2,d),r2,b),r2,a);
    return _mm_castsi128_ps(_mm_add_epi32(_mm_castps_si128(p),_mm_slli_epi32(w,23)));
}
inline const bool exactly=[]{const char* e=std::getenv("CRAFT_CUT");return e&&(std::atoi(e)&(64|256|512|1024));}();      // for measuring: double precision all the way
inline const bool slowly=[]{const char* e=std::getenv("CRAFT_CUT");return e&&(std::atoi(e)&(64|256));}();      // for measuring: the arithmetic as it was
inline const bool twice=[]{const char* e=std::getenv("CRAFT_CUT");return e&&(std::atoi(e)&(64|512));}();      // for measuring: the second careful turn and the last halving as they were
// A closed skin of flat triangles that lies outside a hull everywhere, by a few millimetres. What misses it misses the hull; what meets it starts the exact search right in front of the hull.
struct Cover {
    struct alignas(32) Eight {float a[3][8],u[3][8],v[3][8];};
    struct alignas(32) Node {float lo[3][8],hi[3][8];int to[8];};                 // to: >=0 a node, <0 the packet ~to
    std::vector<Eight> tri;std::vector<Node> node;float gap=0;
    bool empty()const{return node.empty();}
    size_t bytes()const{return tri.capacity()*sizeof(Eight)+node.capacity()*sizeof(Node);}
    void close(std::vector<std::array<P,3>> all){                             // sorted into packets of neighbours, then boxes eight by eight
        const auto mid=[](const std::array<P,3>& t,int k){const auto g=[&](const P& p){return k==0?p.x:k==1?p.y:p.z;};return g(t[0])+g(t[1])+g(t[2]);};
        struct Do {std::vector<std::array<P,3>>& all;Cover& c;decltype(mid)& m;
            int halve(int a,int b,int unit){double lo[3]={1e30,1e30,1e30},hi[3]={-1e30,-1e30,-1e30};for(int i=a;i<b;++i)for(int k=0;k<3;++k)lo[k]=std::min(lo[k],m(all[i],k)),hi[k]=std::max(hi[k],m(all[i],k));int x=0;for(int k=1;k<3;++k)if(hi[k]-lo[k]>hi[x]-lo[x])x=k;
                const int units=(b-a+unit-1)/unit,at=a+units/2*unit;std::nth_element(all.begin()+a,all.begin()+at,all.begin()+b,[&](const auto& p,const auto& q){return m(p,x)<m(q,x);});return at;}
            int build(int a,int b){const int me=int(c.node.size());c.node.push_back({});int unit=8;while((b-a+unit-1)/unit>8)unit*=8;std::vector<std::pair<int,int>> part{{a,b}};
                for(;;){int pick=-1,most=unit;for(size_t i=0;i<part.size();++i)if(part[i].second-part[i].first>most)most=part[i].second-part[i].first,pick=int(i);if(pick<0)break;const auto [x,y]=part[pick];const int at=halve(x,y,unit);part[pick]={x,at};part.push_back({at,y});}
                Node n;for(int i=0;i<8;++i){n.to[i]=0;for(int k=0;k<3;++k)n.lo[k][i]=HUGE_VALF,n.hi[k][i]=-HUGE_VALF;}
                for(size_t i=0;i<part.size();++i){const auto [x,y]=part[i];for(int j=x;j<y;++j)for(const P& p:all[j]){const double g[3]={p.x,p.y,p.z};for(int k=0;k<3;++k)n.lo[k][i]=std::min(n.lo[k][i],float(g[k]-1e-4)),n.hi[k][i]=std::max(n.hi[k][i],float(g[k]+1e-4));}
                    if(unit>8)n.to[i]=build(x,y);else{Eight e;for(int j=0;j<8;++j){const auto& t=all[std::min(x+j,y-1)];const P u=t[1]-t[0],v=t[2]-t[0];const double A[3]={t[0].x,t[0].y,t[0].z},U[3]={u.x,u.y,u.z},V[3]={v.x,v.y,v.z};for(int k=0;k<3;++k)e.a[k][j]=float(A[k]),e.u[k][j]=float(U[k]),e.v[k][j]=float(V[k]);}n.to[i]=~int(c.tri.size());c.tri.push_back(e);}}
                c.node[me]=n;return me;}};
        Do{all,*this,mid}.build(0,int(all.size()));tri.shrink_to_fit();node.shrink_to_fit();
    }
    // Crossings beyond `from`: the first, whether it leads in, and the last. false: none.
    bool cross(P p,P d,double from,double& first,double& last,bool& in)const{
        const P q=p+d*from;const __m256 ox=_mm256_set1_ps(float(q.x)),oy=_mm256_set1_ps(float(q.y)),oz=_mm256_set1_ps(float(q.z)),dx=_mm256_set1_ps(float(d.x)),dy=_mm256_set1_ps(float(d.y)),dz=_mm256_set1_ps(float(d.z));
        const auto inv=[](double e){return _mm256_set1_ps(float(1/(std::abs(e)<1e-12?(e<0?-1e-12:1e-12):e)));};const __m256 ix=inv(d.x),iy=inv(d.y),iz=inv(d.z),zero=_mm256_setzero_ps(),eps=_mm256_set1_ps(-1e-4f),one=_mm256_set1_ps(1+1e-4f);const bool nx=d.x<0,ny=d.y<0,nz=d.z<0;
        float near=HUGE_VALF,far=-HUGE_VALF;int st[64],n=0;st[n++]=0;
        while(n){const int w=st[--n];
            if(w>=0){const Node& b=node[w];const auto at=[](const float* e,__m256 o,__m256 i){return _mm256_mul_ps(_mm256_sub_ps(_mm256_load_ps(e),o),i);};
                const __m256 a=_mm256_max_ps(_mm256_max_ps(at(nx?b.hi[0]:b.lo[0],ox,ix),at(ny?b.hi[1]:b.lo[1],oy,iy)),_mm256_max_ps(at(nz?b.hi[2]:b.lo[2],oz,iz),zero)),c=_mm256_min_ps(_mm256_min_ps(at(nx?b.lo[0]:b.hi[0],ox,ix),at(ny?b.lo[1]:b.hi[1],oy,iy)),at(nz?b.lo[2]:b.hi[2],oz,iz));
                for(unsigned m=unsigned(_mm256_movemask_ps(_mm256_cmp_ps(a,c,_CMP_LE_OQ)));m;m&=m-1)st[n++]=b.to[__builtin_ctz(m)];continue;}
            const Eight& e=tri[~w];const __m256 ux=_mm256_load_ps(e.u[0]),uy=_mm256_load_ps(e.u[1]),uz=_mm256_load_ps(e.u[2]),vx=_mm256_load_ps(e.v[0]),vy=_mm256_load_ps(e.v[1]),vz=_mm256_load_ps(e.v[2]);
            const __m256 hx=_mm256_fmsub_ps(dy,vz,_mm256_mul_ps(dz,vy)),hy=_mm256_fmsub_ps(dz,vx,_mm256_mul_ps(dx,vz)),hz=_mm256_fmsub_ps(dx,vy,_mm256_mul_ps(dy,vx)),det=_mm256_fmadd_ps(ux,hx,_mm256_fmadd_ps(uy,hy,_mm256_mul_ps(uz,hz))),r=_mm256_div_ps(_mm256_set1_ps(1),det);
            const __m256 sx=_mm256_sub_ps(ox,_mm256_load_ps(e.a[0])),sy=_mm256_sub_ps(oy,_mm256_load_ps(e.a[1])),sz=_mm256_sub_ps(oz,_mm256_load_ps(e.a[2])),U=_mm256_mul_ps(r,_mm256_fmadd_ps(sx,hx,_mm256_fmadd_ps(sy,hy,_mm256_mul_ps(sz,hz))));
            const __m256 qx=_mm256_fmsub_ps(sy,uz,_mm256_mul_ps(sz,uy)),qy=_mm256_fmsub_ps(sz,ux,_mm256_mul_ps(sx,uz)),qz=_mm256_fmsub_ps(sx,uy,_mm256_mul_ps(sy,ux)),V=_mm256_mul_ps(r,_mm256_fmadd_ps(dx,qx,_mm256_fmadd_ps(dy,qy,_mm256_mul_ps(dz,qz)))),T=_mm256_mul_ps(r,_mm256_fmadd_ps(vx,qx,_mm256_fmadd_ps(vy,qy,_mm256_mul_ps(vz,qz))));
            const __m256 ok=_mm256_and_ps(_mm256_and_ps(_mm256_cmp_ps(U,eps,_CMP_GE_OQ),_mm256_cmp_ps(V,eps,_CMP_GE_OQ)),_mm256_and_ps(_mm256_cmp_ps(_mm256_add_ps(U,V),one,_CMP_LE_OQ),_mm256_cmp_ps(T,zero,_CMP_GE_OQ)));
            unsigned m=unsigned(_mm256_movemask_ps(ok));if(!m)continue;const unsigned front=unsigned(_mm256_movemask_ps(_mm256_cmp_ps(det,zero,_CMP_GT_OQ)));alignas(32) float t[8];_mm256_store_ps(t,T);
            for(;m;m&=m-1){const int i=__builtin_ctz(m);if(t[i]<near)near=t[i],in=front>>i&1;far=std::max(far,t[i]);}}
        if(near==HUGE_VALF)return false;first=from+near;last=from+far;return true;
    }
};
inline const bool creeping=[]{const char* e=std::getenv("CRAFT_CUT");return e&&(std::atoi(e)&(64|256|512|1024|2048|4096));}();      // for measuring: the last millimetres step by step
inline const bool bare=[]{const char* e=std::getenv("CRAFT_CUT");return e&&(std::atoi(e)&(64|256|512|1024|2048));}();      // for measuring: hulls without their skin
inline const bool marching=[]{const char* e=std::getenv("CRAFT_CUT");return e&&(std::atoi(e)&(64|256|512|1024|2048|4096|32768));}();      // for measuring: shadow rays march like all others
inline const bool stepping=[]{const char* e=std::getenv("CRAFT_CUT");return e&&(std::atoi(e)&(64|256|512|1024|2048|4096|65536));}();      // for measuring: straight stretches step by step too
inline const bool creepy=[]{const char* e=std::getenv("CRAFT_CUT");return e&&(std::atoi(e)&(64|256|512|1024|2048|4096|131072));}();      // for measuring: through every hollow step by step
struct Bent {
    Cover cover;
    struct Pieces {int n=0;std::array<std::array<float,2>,14> at{};int of(double z)const{for(int k=0;k<n;++k)if(z>at[k][0]&&z<at[k][1])return k;return -1;}};Pieces bowl,egg;      // stretches along z whose face has no dents: of the hollow, of the outside
    static constexpr std::array<double,2> Soft{.998,.97};std::array<Pieces,2> soft;      // the hollow with small dents: straight lines within this share of it are free
    // Has the face, less: that much further in, no dent between a and b? share below 1: is at least the convex cover of that share of it within the face?
    bool round(double less,double a,double b,double share=1)const{
        constexpr int A=64,Aa=32;const double node=(z1-z0)/N;if(!(b-a>.02))return false;const int Z=std::clamp(int((b-a)/node*8),8,128),Za=std::clamp(int((b-a)/node*2),4,48);std::vector<float> X,Y,W;const size_t n=size_t(A)*(Z+1);X.reserve(n);Y.reserve(n);W.reserve(n);
        std::array<double,A> ca,sa;for(int j=0;j<A;++j)ca[j]=std::cos(2*M_PI*j/A),sa[j]=std::sin(2*M_PI*j/A);
        const auto on=[&](const Sec& o,double c,double s,double z){const double w=o.w-less,h=(s>0?o.t:o.b)-less;return P{o.x+w*std::copysign(std::pow(std::abs(c),2/o.n),c),o.y+h*std::copysign(std::pow(std::abs(s),2/o.n),s),z};};
        for(int i=0;i<=Z;++i){const double z=a+(b-a)*i/Z;const Sec o=at(z);if(!(o.n>=1)||std::min({o.w,o.t,o.b})-less<.05)return false;for(int j=0;j<A;++j){const P p=on(o,ca[j],sa[j],z);X.push_back(float(o.x+(p.x-o.x)*share));Y.push_back(float(o.y+(p.y-o.y)*share));W.push_back(float(p.z));}}
        for(int i=0;i<=Za;++i)for(int j=0;j<Aa;++j){const double z=a+(b-a)*i/Za,angle=2*M_PI*(j+.37)/Aa,e=1e-4,z2=std::min(z+e,b),z3=std::max(z-e,a);const Sec o=at(z);const P p=on(o,std::cos(angle),std::sin(angle),z);
            P g{gauge(o,p.x+e,p.y,less)-gauge(o,p.x-e,p.y,less),gauge(o,p.x,p.y+e,less)-gauge(o,p.x,p.y-e,less),(gauge(at(z2),p.x,p.y,less)-gauge(at(z3),p.x,p.y,less))*2*e/(z2-z3)};if(!(g.size()>1e-12))return false;g=g.unit();      // at the edge of a piece only over half the distance
            const float u=float(g.x),v=float(g.y),w=float(g.z);const __m256 U=_mm256_set1_ps(u),V=_mm256_set1_ps(v),Q=_mm256_set1_ps(w);__m256 most=_mm256_set1_ps(-1e30f);size_t k=0;for(;k+8<=n;k+=8)most=_mm256_max_ps(most,_mm256_fmadd_ps(U,_mm256_loadu_ps(&X[k]),_mm256_fmadd_ps(V,_mm256_loadu_ps(&Y[k]),_mm256_mul_ps(Q,_mm256_loadu_ps(&W[k])))));
            alignas(32) float m[8];_mm256_store_ps(m,most);if(*std::max_element(m,m+8)>p.dot(g)+5e-5)return false;}
        return true;}
    // The pieces, as long as they can be, in steps of half a node.
    Pieces pieces(double less,double a,double b,double share=1)const{Pieces q;const double dz=(z1-z0)/N/2;constexpr int M=2*N;const auto z=[&](int i){return std::clamp(z0+dz*i,a,b);};const auto good=[&](int i,int j){return round(less,z(i),z(j),share);};
        for(int i=0;i<M&&q.n<int(q.at.size());){int j=i+1;if(!good(i,j)){++i;continue;}int bad=M+1;while(j<M&&bad>M){const int k=std::min(M,i+(j-i)*2);if(good(i,k))j=k;else bad=k;}while(bad<=M&&bad-j>1){const int k=(j+bad)/2;if(good(i,k))j=k;else bad=k;}q.at[q.n++]={float(z(i)),float(z(j))};i=j;}
        return q;}
    void dents(){double size=0;for(const Sec& o:s)size=std::max(size,std::min({o.w,o.t,o.b}));if(size<.25)return;egg=pieces(0,z0,z1);if(wall>0){const double a=z0+(open?0:wall),b=z1-(open?0:wall);bowl=pieces(wall,a,b);if(bowl.n!=1||bowl.at[0][1]-bowl.at[0][0]<b-a-1e-3)for(int k=0;k<2;++k)soft[k]=pieces(wall,a,b,Soft[k]);}}
    // p in the hollow: how far the ray may go at once, 0: not from here.
    double across(P p,P d,double most)const{
        if(floor>-90&&p.y<=floor+1e-3)return 0;const auto G=[&](double x,double y,double& g,double& h){++work[0];const P q=p+d*x,r=p+d*y;two(at(q.z),q.x,q.y,at(r.z),r.x,r.y,wall,g,h);};      // two places at once cost as much as one
        const auto reach=[&](int l){const Pieces& w=l?soft[l-1]:bowl;const int k=w.of(p.z);if(k<0)return 0.;const double lo_=std::max(double(w.at[k][0]),z0+(open?0:wall)+1e-4),hi_=std::min(double(w.at[k][1]),z1-(open?0:wall)-1e-4);return std::abs(d.z)>1e-12?std::min(most,((d.z>0?hi_:lo_)-p.z)/d.z+2e-6):most;};
        double L=reach(0),RIM=.9992;if(L<most)for(int l=1;l<3;++l)if(const double x=reach(l);x>L*1.3)L=x,RIM=Soft[l-1];
        if(floor>-90&&d.y<0)L=std::min(L,(floor+1e-3-p.y)/d.y);if(!(L>2e-3))return 0;
        double ga,gb;G(0,L,ga,gb);if(ga>(RIM>.999?1:RIM)){if(RIM>.999||ga>1)return 0;L=std::min(L,reach(0));RIM=.9992;if(!(L>2e-3))return 0;double no;G(L,L,gb,no);}
        if(gb<=RIM)return L;double a=0,b=L;
        // Nearer from both sides: a stays inside, b outside. The gauge along the ray is close to a parabola or its root, so the first guess is on its square; the two places stand on both sides of the guess.
        for(int n=0;n<5&&b-a>8e-3;++n){const double q=ga*ga,r=gb*gb,w=b-a,k=std::clamp(n?(RIM-ga)/(gb-ga):.5+.5*(RIM*RIM-q)/std::max(1e-9,r-q),.04,.96),o=n?std::max(.06,3e-3/w):.13,x=a+w*std::max(.02,k-o),y=a+w*std::min(.98,k+o*.7);double g,h;G(x,y,g,h);
            if(g>RIM)b=x,gb=g;else if(h>RIM)a=x,ga=g,b=y,gb=h;else a=y,ga=h;}
        return a;}
    // Outside a good piece: farther and farther away, or nearer. A face without dents is entered only once, so with one place outside and one inside the entry lies between them. How far the ray may go, 0: no answer.
    double beside(P p,P d,double most)const{
        const int k=egg.of(p.z);if(k<0)return 0;constexpr double e=1e-4,RIM=1.0002;++work[0];const Sec o=at(p.z),c=at(p.z+d.z*e);double g,h;two(o,p.x,p.y,c,p.x+d.x*e,p.y+d.y*e,0,g,h);if(!(g>1.0003))return 0;
        const double L=std::abs(d.z)<1e-12?most:std::min(most,((d.z>0?egg.at[k][1]:egg.at[k][0])-p.z)/d.z);if(h>g+1e-9)return L+2e-6;if(!(L>.02&&h<g))return 0;
        const auto G=[&](double x,double y,double& g,double& h){++work[0];const P q=p+d*x,r=p+d*y;two(at(q.z),q.x,q.y,at(r.z),r.x,r.y,0,g,h);};
        double a=0,ga=g,b=std::min(L,1.6*(g-1)*e/(g-h)+1e-3),b2=std::min(L,2.5*b),gb,gc;G(b,b2,gb,gc);if(gb>1){if(gc>1)return 0;a=b;ga=gb;b=b2;gb=gc;if(ga<RIM)return 0;}
        for(int n=0;n<4&&b-a>8e-3;++n){const double w=b-a,k=std::clamp((ga-RIM)/(ga-gb),.04,.96),o=n?std::max(.06,3e-3/w):.13,x=a+w*std::max(.02,k-o),y=a+w*std::min(.98,k+o);double q,r;G(x,y,q,r);
            if(q<RIM){if(q>1)break;b=x,gb=q;}else if(r<RIM){a=x;ga=q;if(r>1)break;b=y,gb=r;}else a=y,ga=r;}
        return a;}
    double za=0,zb=-1,cutLow=0,cutHigh=0;Sec outer,inner;bool roomy=false;      // the stretch along z; zb<za: none. cut: lowest and highest place of the cut plane of a half hull, on its own side. roomy: inner is there
    static double plain(const Sec& c,double x,double y){const double X=std::abs(x)/c.w,Y=std::abs(y)/(y>0?c.t:c.b),m=std::max(X,Y);return m<=0?0:m*std::pow(std::pow(X/m,c.n)+std::pow(Y/m,c.n),1/c.n);}
    void straighten(){za=0;zb=-1;roomy=false;const double dz=(z1-z0)/N,end=open?0:std::max(0.,wall);
        for(int a=0;a<N;++a){double lo[6],hi[6];for(int k=0;k<6;++k)lo[k]=hi[k]=(&s[a].x)[k];int b=a;
            for(;b<N;++b){bool ok=true;double l[6],h[6];for(int k=0;k<6;++k){const double v=(&s[b+1].x)[k];l[k]=std::min(lo[k],v);h[k]=std::max(hi[k],v);ok&=h[k]-l[k]<=(k==5?.12:.012);}if(!ok)break;std::copy(l,l+6,lo);std::copy(h,h+6,hi);}
            const double u=std::max(z0+dz*a,z0+end+1e-4),v=std::min(z0+dz*b,z1-end-1e-4);if(b-a>=6&&v-u>zb-za)za=u,zb=v;}
        if(!(zb>za))return;
        // Finely sampled, widened by what the curve can change between two samples.
        double lo[6],hi[6],slack=0;for(int k=0;k<6;++k)lo[k]=1e30,hi[k]=-1e30;const int M=int(std::ceil((zb-za)/dz*16));
        for(int i=0;i<=M;++i){const double z=za+(zb-za)*i/M;const Sec o=at(z);const int n=std::clamp(int((z-z0)/dz+.5),0,N);slack=std::max(slack,(wide[n]+high[n]+tilt[n])*dz/16);for(int k=0;k<6;++k)lo[k]=std::min(lo[k],(&o.x)[k]),hi[k]=std::max(hi[k],(&o.x)[k]);}
        slack+=1e-5;const double dx=(hi[0]-lo[0])/2+slack,dy=(hi[1]-lo[1])/2+slack;outer={(lo[0]+hi[0])/2,(lo[1]+hi[1])/2,hi[2]+slack,hi[3]+slack,hi[4]+slack,hi[5]+.01};
        const auto off=[&](const Sec& c){return std::max(plain(c,dx,dy),plain(c,dx,-dy));};const double more=1+off(outer);outer.w*=more;outer.t*=more;outer.b*=more;      // a gauge of a sum is at most the sum of the gauges
        cutLow=half?std::min((lo[1]-slack)*half,(hi[1]+slack)*half):0;cutHigh=half?std::max((lo[1]-slack)*half,(hi[1]+slack)*half):0;
        if(wall>0){inner={outer.x,outer.y,lo[2]-wall-slack,lo[3]-wall-slack,lo[4]-wall-slack,std::max(1.,lo[5]-.01)};if(std::min({inner.w,inner.t,inner.b})>.05){const double less=1-off(inner);if(less>.8)roomy=true,inner.w*=less,inner.t*=less,inner.b*=less;}}}
    // The gauge of a section that does not change, and its slope along the ray.
    static void steep(const Sec& c,P y,P d,double& G,double& D){
        const double x0=y.x-c.x,y0=y.y-c.y,iw=1/c.w,ih=1/(y0>0?c.t:c.b),X=std::abs(x0)*iw,Y=std::abs(y0)*ih,ex=(x0<0?-d.x:d.x)*iw,ey=(y0<0?-d.y:d.y)*ih;++work[0];
        const double m=std::max(X,Y);if(!(m>1e-12)){G=0;D=0;return;}const double i=X/m,j=Y/m;
        alignas(32) double r[4];_mm256_store_pd(r,powers(_mm256_setr_pd(i,j,1,1),_mm256_set1_pd(c.n-1)));const double e=r[0]*i+r[1]*j;alignas(32) double q[4];_mm256_store_pd(q,powers(_mm256_set1_pd(e),_mm256_set1_pd(1/c.n)));G=m*q[0];D=(r[0]*ex+r[1]*ey)*q[0]/e;}
    // p: a place free of matter within the stretch, id: as free() gave it (from 2 on: in the hollow). How far the ray may go at least without meeting matter; `most`: nothing is met before.
    double ahead(P p,P d,int id,double most)const{
        const double L=std::min(most,std::abs(d.z)<1e-12?1e30:((d.z>0?zb:za)-p.z)/d.z);if(!(L>0))return 0;double G,D;constexpr double bit=1e-6;const double side=p.y*half,rise=d.y*half;
        if(id<2){double lo=0,hi=L;
            if(half){if(side<cutLow){if(rise<=1e-12)return L;lo=(cutLow-side)/rise;if(lo>=L)return L;}else if(rise<0)hi=std::min(hi,(side-cutLow)/-rise);if(hi<=lo)return hi==L?L:0;}
            for(int n=0;n<9;++n){steep(outer,p+d*lo,d,G,D);if(G<=1)return std::max(0.,lo-bit);if(D>=0)return L;const double go=(G-1)/-D;lo+=go;if(lo>=hi)return L;if(go<5e-4)break;}
            return std::max(0.,lo-bit);}
        if(!roomy)return 0;steep(inner,p,d,G,D);if(G>=1)return 0;
        double out=L;if(half){if(side<=cutHigh)return 0;if(rise<0)out=std::min(out,(side-cutHigh)/-rise);}if(floor>-90&&d.y<0)out=std::min(out,(floor+.002-p.y)/d.y);if(!(out>0))return 0;
        double x=out;for(int n=0;n<12;++n){steep(inner,p+d*x,d,G,D);if(G<=1)return n?std::max(0.,x-1e-4):x==L?L:std::max(0.,x-bit);if(!(D>0))return 0;const double go=(G-1)/D;x-=go;if(x<=0)return 0;if(go<5e-4)return std::max(0.,x-1e-4);}
        return 0;}
    // Clearly behind the outer face, whatever is there: matter or hollow.
    bool deep(P y)const{if(y.z<z0+1e-5||y.z>z1-1e-5)return false;const Sec m=at(y.z);if(half&&(y.y-m.y)*half<1e-5)return false;++work[0];return gauge(m,y.x,y.y)<1-1e-5;}
    // Clearly in the hollow, clear of every wall and of the floor.
    bool hollow(P y)const{if(wall<=0||y.z<z0+wall+1e-5||y.z>z1-wall-1e-5||floor>-90&&y.y<floor+1e-5)return false;++work[0];return gauge(at(y.z),y.x,y.y,wall)<1-1e-5;}
    // The ray enters the skin at a (or starts within it: !in) and has left it for good at c. true: it meets matter before `to`, for certain.
    bool shades(P p,P d,double from,double a,double c,bool in,double to)const{
        if(in){if(wall>0&&(open||half))return false;const double e=std::min(c,to);for(const double k:{.5,.25,.75})if(deep(p+d*(a+(e-a)*k)))return true;return false;}
        return wall>0&&!open&&!half&&c<to&&hollow(p+d*from);}
    P skin(double z,double angle)const{const Sec o=at(z);const double c=std::cos(angle),s=std::sin(angle);return {o.x+o.w*std::copysign(std::pow(std::abs(c),2/o.n),c),o.y+(s>0?o.t:o.b)*std::copysign(std::pow(std::abs(s),2/o.n),s),z};}
    // The skin: rings of points on the hull, pushed outwards until every true point between them lies inside. Finer until it is 5 mm close or 32 by 32.
    void dress(){
        for(const int fine:{8,16,32}){
            const int A=fine,Z=fine;const double a0=half<0?-M_PI:0,a1=half?a0+M_PI:2*M_PI;const int across=half?A+1:A;      // points a ring; a half hull is closed by its flat side
            const auto way=[&](int j){return a0+(a1-a0)*j/A;};const auto depth=[&](double i){return z0+(z1-z0)*i/Z;};
            const auto id=[&](int i,int j){return i*across+(half?j:j%A);};std::vector<P> on((Z+1)*across),out((Z+1)*across,P{0,0,0});for(int i=0;i<=Z;++i)for(int j=0;j<across;++j)on[id(i,j)]=skin(depth(i),way(j));
            const int sides=half?A+1:A;const auto next=[&](int j){return half?(j+1)%(A+1):(j+1)%A;};
            const auto facets=[&](const std::vector<P>& v){std::vector<std::array<P,3>> t;for(int i=0;i<Z;++i)for(int j=0;j<sides;++j){const P a=v[i*across+j],b=v[i*across+next(j)],c=v[(i+1)*across+next(j)],d=v[(i+1)*across+j];t.push_back({a,b,c});t.push_back({a,c,d});}return t;};
            {const auto t=facets(on);for(int i=0,k=0;i<Z;++i)for(int j=0;j<sides;++j,k+=2)for(int q=0;q<2;++q){P n=(t[k+q][1]-t[k+q][0]).cross(t[k+q][2]-t[k+q][0]);if(!(n.size()>1e-14))continue;n=n.unit();const int at[2][3]={{i*across+j,i*across+next(j),(i+1)*across+next(j)},{i*across+j,(i+1)*across+next(j),(i+1)*across+j}};for(int w:at[q])out[w]=out[w]+n;}}
            for(P& n:out)n=n.size()>1e-9?n.unit():P{0,1,0};
            double push=5e-4;bool good=false;std::vector<std::array<P,3>> t;std::vector<P> v;
            for(int turn=0;turn<24&&!good;++turn,push*=1.4){v=on;for(size_t i=0;i<v.size();++i)v[i]=v[i]+out[i]*push;for(int j=0;j<across;++j)v[j].z=z0-1e-3,v[Z*across+j].z=z1+1e-3;t=facets(v);good=true;
                for(int i=0,k=0;i<Z&&good;++i)for(int j=0;j<sides&&good;++j,k+=2)for(int e=0;e<=6&&good;++e)for(int f=0;f<=6;++f){const double x=e/6.,y=f/6.;const P p=half&&j==A?skin(depth(i+y),a1)*(1-x)+skin(depth(i+y),a0)*x:skin(depth(i+y),way(j)+(a1-a0)/A*x);
                    const auto& q=t[k+(y>x?1:0)];P n=(q[1]-q[0]).cross(q[2]-q[0]);if(!(n.size()>1e-14))continue;if((p-q[0]).dot(n.unit())>-1e-4){good=false;break;}}}
            if(!good||push>.012&&fine<32)continue;
            for(int end=0;end<2;++end){const int i=end*Z;P m{0,0,0};for(int j=0;j<across;++j)m=m+v[i*across+j]*(1./across);for(int j=0;j<sides;++j){const P a=v[i*across+j],b=v[i*across+next(j)];if(end)t.push_back({m,a,b});else t.push_back({m,b,a});}}
            cover={};cover.gap=float(push);cover.close(std::move(t));return;}
    }
    static constexpr int N=64;std::array<Sec,N+1> s;std::array<double,N+1> hold{};double z0=0,z1=1,grow=0,wall=0,floor=-99,r=0;int half=0;bool open=false;
    Sec at(double z)const{return slowly?slow(z):fast(z);}
    Sec fast(double z)const{
        const double q=std::clamp((z-z0)/(z1-z0),0.,1.)*N;const int i=std::min(N-1,int(q));const double t=q-i,t2=t*t,t3=t2*t;const double *a=&s[std::max(0,i-1)].x,*b=&s[i].x,*c=&s[i+1].x,*d=&s[std::min(N,i+2)].x;
        const double A=.5*(-t+2*t2-t3),B=.5*(2-5*t2+3*t3),C=.5*(t+4*t2-3*t3),D=.5*(t3-t2);Sec o;
        const __m256d u=_mm256_fmadd_pd(_mm256_set1_pd(A),_mm256_loadu_pd(a),_mm256_fmadd_pd(_mm256_set1_pd(B),_mm256_loadu_pd(b),_mm256_fmadd_pd(_mm256_set1_pd(C),_mm256_loadu_pd(c),_mm256_mul_pd(_mm256_set1_pd(D),_mm256_loadu_pd(d)))));      // x y w t
        const __m128d v=_mm_fmadd_pd(_mm_set1_pd(A),_mm_loadu_pd(a+4),_mm_fmadd_pd(_mm_set1_pd(B),_mm_loadu_pd(b+4),_mm_fmadd_pd(_mm_set1_pd(C),_mm_loadu_pd(c+4),_mm_mul_pd(_mm_set1_pd(D),_mm_loadu_pd(d+4)))));      // b n
        alignas(32) double U[4];alignas(16) double V[2];_mm256_store_pd(U,u);_mm_store_pd(V,v);
        o.x=U[0];o.y=U[1];o.w=std::max(.002,U[2])+grow;o.t=std::max(.002,U[3])+grow;o.b=std::max(.002,V[0])+grow;o.n=V[1];return o;
    }
    static void twof(const Sec& a,double xa,double ya,const Sec& b,double xb,double yb,double& A,double& B){
        if(a.n==2&&b.n==2){A=gauge(a,xa,ya);B=gauge(b,xb,yb);return;}
        const __m128 n=_mm_setr_ps(float(a.n),float(a.n),float(b.n),float(b.n)),q=_mm_setr_ps(float(std::abs(xa-a.x)),float(std::abs(ya-a.y)),float(std::abs(xb-b.x)),float(std::abs(yb-b.y))),w=_mm_max_ps(_mm_setr_ps(float(a.w),float(ya>a.y?a.t:a.b),float(b.w),float(yb>b.y?b.t:b.b)),_mm_set1_ps(1e-3f));
        const __m128 p=powersf(_mm_div_ps(q,w),n),r=powersf(_mm_hadd_ps(p,p),_mm_div_ps(_mm_set1_ps(1),_mm_shuffle_ps(n,n,_MM_SHUFFLE(3,1,2,0))));A=_mm_cvtss_f32(r);B=_mm_cvtss_f32(_mm_shuffle_ps(r,r,1));
    }
    // The gauge at two places at once.
    static void two(const Sec& a,double xa,double ya,const Sec& b,double xb,double yb,double less,double& A,double& B){
        if(slowly||a.n==2&&b.n==2){A=gauge(a,xa,ya,less);B=gauge(b,xb,yb,less);return;}
        const auto X=[&](const Sec& s,double x){return std::abs(x-s.x)/std::max(1e-3,s.w-less);};const auto Y=[&](const Sec& s,double y){return std::abs(y-s.y)/std::max(1e-3,(y>s.y?s.t:s.b)-less);};
        const __m256d n=_mm256_setr_pd(a.n,a.n,b.n,b.n),p=powers(_mm256_setr_pd(X(a,xa),Y(a,ya),X(b,xb),Y(b,yb)),n),h=_mm256_hadd_pd(p,p),r=powers(h,_mm256_div_pd(_mm256_set1_pd(1),n));
        A=_mm256_cvtsd_f64(r);B=_mm_cvtsd_f64(_mm256_extractf128_pd(r,1));
    }
    Sec slow(double z)const{
        const double q=std::clamp((z-z0)/(z1-z0),0.,1.)*N;const int i=std::min(N-1,int(q));const double t=q-i;const Sec &a=s[std::max(0,i-1)],&b=s[i],&c=s[i+1],&d=s[std::min(N,i+2)];
        const auto f=[&](double Sec::*m){const double A=a.*m,B=b.*m,C=c.*m,D=d.*m;return .5*(2*B+(C-A)*t+(2*A-5*B+4*C-D)*t*t+(3*B-A-3*C+D)*t*t*t);};
        Sec o{f(&Sec::x),f(&Sec::y),std::max(.002,f(&Sec::w)),std::max(.002,f(&Sec::t)),std::max(.002,f(&Sec::b)),f(&Sec::n)};o.w+=grow;o.t+=grow;o.b+=grow;return o;
    }
    // Bounds near each node (four segments to both sides), from the largest slope and the smallest size of the curve itself:
    // hold: change of the gauge with z, per unit of gauge; tilt: slope of the middle line; wide, high: change of the half sizes with
    // their middle; bend: share of the changing exponent; lowW, lowH: smallest half sizes.
    std::array<double,N+1> tilt{},wide{},high{},bend{},lowW{},lowH{};
    void settle(){const double dz=(z1-z0)/N;struct Cut {double w=0,h=0,x=0,y=0,n=0,W=1e9,H=1e9,E=1e9;};std::array<Cut,N> cut;
        for(int i=0;i<N;++i){const Sec &a=s[std::max(0,i-1)],&b=s[i],&c=s[i+1],&d=s[std::min(N,i+2)];
            const auto steep=[&](double Sec::*m){const double A=a.*m,B=b.*m,C=c.*m,D=d.*m,p=C-A,q=2*(2*A-5*B+4*C-D),r=3*(3*B-A-3*C+D);const auto f=[&](double t){return std::abs(.5*(p+q*t+r*t*t))/dz;};double v=std::max(f(0),f(1));if(std::abs(r)>1e-15){const double t=-q/(2*r);if(t>0&&t<1)v=std::max(v,f(t));}return v;};
            Cut& k=cut[i];k.w=steep(&Sec::w);k.h=std::max(steep(&Sec::t),steep(&Sec::b));k.x=steep(&Sec::x);k.y=steep(&Sec::y);k.n=steep(&Sec::n);
            for(int j=0;j<=16;++j){const Sec o=at(z0+dz*(i+j/16.));k.W=std::min(k.W,o.w);k.H=std::min({k.H,o.t,o.b});k.E=std::min(k.E,o.n);}
            k.W=std::max(.002,k.W-k.w*dz/32);k.H=std::max(.002,k.H-k.h*dz/32);}
        for(int i=0;i<=N;++i){lowW[i]=lowH[i]=1e9;for(int j=std::max(0,i-4);j<=std::min(N-1,i+3);++j){const Cut& k=cut[j];const double e=.7*k.n/(k.E*k.E);
            hold[i]=std::max(hold[i],((k.w+k.x)/k.W+(k.h+k.y)/k.H+e)*1.02);tilt[i]=std::max(tilt[i],k.y*1.02);wide[i]=std::max(wide[i],(k.w+k.x)*1.02);high[i]=std::max(high[i],(k.h+k.y)*1.02);bend[i]=std::max(bend[i],e);lowW[i]=std::min(lowW[i],k.W);lowH[i]=std::min(lowH[i],k.H);}}}
    // Tight boxes round 16 short pieces: x and y from the finely sampled curve, widened by what it can change between two samples.
    static constexpr int Cuts=16;std::array<std::array<double,4>,Cuts> room{};
    void cutup(){const double dz=(z1-z0)/N;for(int c=0;c<Cuts;++c){auto& q=room[c];q={1e30,-1e30,1e30,-1e30};for(int i=c*N/Cuts*16;i<=(c+1)*N/Cuts*16;++i){const double z=z0+dz*i/16.;const Sec o=at(z);const int n=std::clamp(i/16,0,N);const double X=wide[n]*dz/16+1e-3,Y=(high[n]+tilt[n])*dz/16+1e-3;
        q[0]=std::min(q[0],o.x-o.w-X);q[1]=std::max(q[1],o.x+o.w+X);q[2]=std::min(q[2],(half>0?o.y:o.y-o.b)-Y);q[3]=std::max(q[3],(half<0?o.y:o.y+o.t)+Y);}}}
    bool reach(P p,P d,double& a,double& c)const{const double ix=1/(std::abs(d.x)<1e-14?1e-14:d.x),iy=1/(std::abs(d.y)<1e-14?1e-14:d.y),iz=1/(std::abs(d.z)<1e-14?1e-14:d.z),dz=(z1-z0)/Cuts;double in=1e300,out=-1e300;
        for(int i=0;i<Cuts;++i){const auto& q=room[i];const double z=z0+dz*i,A=(z-(i?0:1e-3)-p.z)*iz,B=(z+dz+(i<Cuts-1?0:1e-3)-p.z)*iz,C=(q[0]-p.x)*ix,D=(q[1]-p.x)*ix,G=(q[2]-p.y)*iy,H=(q[3]-p.y)*iy;const double n=std::max({a,std::min(A,B),std::min(C,D),std::min(G,H)}),m=std::min({c,std::max(A,B),std::max(C,D),std::max(G,H)});if(n<=m){in=std::min(in,n);out=std::max(out,m);}}
        if(in>out)return false;a=in;c=out;return true;}
    static double gauge(const Sec& s,double x,double y,double less=0){const double X=std::abs(x-s.x)/std::max(1e-3,s.w-less),Y=std::abs(y-s.y)/std::max(1e-3,(y>s.y?s.t:s.b)-less);return s.n==2?std::sqrt(X*X+Y*Y):std::pow(std::pow(X,s.n)+std::pow(Y,s.n),1/s.n);}
    struct Term {double v,rate;int id;};
    // How far a ray at p with direction d may go without meeting matter; 0 inside matter. id: which face is next.
    double free(P p,P d,int& id,bool sure=false,bool* leap=nullptr)const{
        ++work[0];        const Sec s=at(p.z);const double adz=std::abs(d.z),h=half>0?s.t:half<0?s.b:std::min(s.t,s.b),slope=hold[std::clamp(int((p.z-z0)/(z1-z0)*N+.5),0,N)];const int node=std::clamp(int((p.z-z0)/(z1-z0)*N+.5),0,N);const double W=sure?lowW[node]:s.w,H=sure?lowH[node]:h;constexpr double e=1e-5,E=2e-3;Sec s2=s;double G=0,Ge=0,D=0;bool rough=false;
        if(!sure&&!exactly){double Gb;twof(s,p.x,p.y,at(p.z-d.z*E),p.x-d.x*E,p.y-d.y*E,G,Gb);if(G>1.004)rough=true,D=(G-Gb)/E;}      // slope from the step behind: never flatter than the true one, so the tangent stays short
        if(!rough){if(!sure)s2=at(p.z+d.z*e);two(s,p.x,p.y,s2,p.x+d.x*e,p.y+d.y*e,0,G,Ge);D=(Ge-G)/e;}
        const double cell=(z1-z0)/N*3.5/std::max(1e-9,adz);double go=0;
        const auto thin=[&](double go){return std::min(p.z-z0,z1-p.z)<.12+adz*go||half&&wall>0&&std::abs(p.y-s.y)<2*wall+std::abs(d.y)*go;};
        const double v=G-1;if(v>0){go=v/(std::abs(d.x)/W+std::abs(d.y)/H+adz*slope*std::max(1.,G)+1e-9);id=0;const double held=go;if(!sure){
            // The section is convex, so the tangent along the ray never lies beyond the first meeting with a constant section.
            const double tip=open||adz<1e-9?1e9:std::max(5e-4,.3*(d.z>0?z1-p.z:p.z-z0)/adz),most=std::min(tip,open||wall<=0?1e9:wall*.9);if(D<-1e-6)go=std::max(go,std::min(most,-v/D));else go=std::max(go,std::min(most,.03));if(leap&&go>held*1.01&&thin(go)){if(twice)*leap=true;else go=std::min(go,v/(std::abs(d.x)/lowW[node]+std::abs(d.y)/lowH[node]+adz*slope*std::max(1.,G)+1e-9));}}}      // near thin matter the sure step instead of the tangent, so no second turn is needed   // where the section changes: never further than the wall is thick
        if(half){const double q=half>0?s.y-p.y:p.y-s.y;if(q>0){const double g=q/(std::abs(d.y)+adz*tilt[node]+1e-9);if(g>go)go=g,id=1;}}
        if(go>0)return std::min(go*.92,cell);
        if(wall<=0)return 0;
        double g,ge;two(s,p.x,p.y,s2,p.x+d.x*e,p.y+d.y*e,wall,g,ge);const double a=std::max(1e-3,W-wall),c=std::max(1e-3,H-wall);if(g>=1)return 0;
        double most=(1-g)/(std::abs(d.x)/a+std::abs(d.y)/c+adz*(wide[node]/a+high[node]/c+bend[node])+1e-9);id=2;
        if(!sure){const double held=most,D=(ge-g)/e;if(D>1e-6)most=std::max(most,std::min(wall,(1-g)/D));if(leap&&most>held*1.01&&thin(most)){if(twice)*leap=true;else{const double a1=std::max(1e-3,lowW[node]-wall),c1=std::max(1e-3,lowH[node]-wall);most=std::min(most,(1-g)/(std::abs(d.x)/a1+std::abs(d.y)/c1+adz*(wide[node]/a1+high[node]/c1+bend[node])+1e-9));}}}             // a step no longer than the wall is thick cannot jump it
        const auto room=[&](double q,double rate,int n){if(q<=0)return false;const double e=q/(rate+1e-9);if(e<most)most=e,id=n;return true;};
        if(floor>-90&&!room(p.y-floor,std::abs(d.y),3))return 0;
        if(!open&&(!room(p.z-z0-wall,adz,4)||!room(z1-wall-p.z,adz,5)))return 0;
        return std::min(most*.92,cell);
    }
    // The full solid hull is a sweep of cubic superellipses. A shadow
    // starting inside it still has to find the first free probe, since
    // it may then enter another lobe of the same hull. Certify a block
    // of probes together when the entire segment stays inside.
    bool solidRun(P a,P b,double error)const{
        if(wall>0.||half||!(z1>z0))return false;
        const double lo=std::min(a.z,b.z)-error,hi=std::max(a.z,b.z)+error;
        if(!(lo>=z0&&hi<=z1))return false;
        const int first=std::clamp(int((lo-z0)/(z1-z0)*N),0,N-1);
        const int last=std::clamp(int((hi-z0)/(z1-z0)*N),0,N-1);
        if(last>first+4)return false;
        const double x0=std::min(a.x,b.x)-error,x1=std::max(a.x,b.x)+error;
        const double y0=std::min(a.y,b.y)-error,y1=std::max(a.y,b.y)+error;
        for(int i=first;i<=last;++i){
            // On just the traversed interval of this cubic section, bound
            // each coefficient by its Taylor expansion about the midpoint.
            // There are no higher terms for a Catmull-Rom cubic.
            const double start=std::max(0.,(lo-z0)/(z1-z0)*N-i);
            const double finish=std::min(1.,(hi-z0)/(z1-z0)*N-i);
            const double m=.5*(start+finish),r=.5*(finish-start);
            const auto limits=[&](double Sec::*term){
                const double A=s[std::max(0,i-1)].*term,B=s[i].*term;
                const double C=s[i+1].*term,D=s[std::min(N,i+2)].*term;
                const double u=.5*(C-A),v=.5*(2*A-5*B+4*C-D),w=.5*(3*B-A-3*C+D);
                const double value=B+m*(u+m*(v+m*w));
                const double pad=1.e-11*(1.+std::abs(A)+std::abs(B)+std::abs(C)+std::abs(D));
                const double e=pad+r*(std::abs(u+m*(2*v+3*m*w))+r*(std::abs(v+3*m*w)+r*std::abs(w)));
                return std::pair<double,double>{value-e,value+e};
            };
            const auto x=limits(&Sec::x),y=limits(&Sec::y),n=limits(&Sec::n);
            if(!(n.first>=1.&&n.second<16.))return false;
            const auto width=[&](double Sec::*term){
                return std::max(.001,std::max(.002,limits(term).first)+grow-1.e-11*(1.+std::abs(grow)));
            };
            const double X=std::max(x.second-x0,x1-x.first)/width(&Sec::w);
            const double Y=std::max((y.second-y0)/width(&Sec::b),(y1-y.first)/width(&Sec::t));
            if(!(X>=0.&&Y>=0.&&X<1.&&Y<1.))return false;
            // Reduce the exponent, increasing both non-negative terms.
            // Leave a margin for the native single and double precision
            // gauges. All probes near a surface use the ordinary solver.
            const auto upper=[&](double t){
                if(n.first>=3.)return t*t*t;
                if(n.first>=2.)return t*t;
                if(n.first>=1.5)return t*std::sqrt(t);
                return t;
            };
            if(!(upper(X)+upper(Y)<.9999)&&
               !(std::pow(X,n.first)+std::pow(Y,n.first)<.9999))return false;
        }
        return true;
    }
    void leaveSolid(P p,P v,double& distance,double limit,double& gap,int& id,bool sure)const{
        for(int n=0;n<400&&gap==0.&&distance<limit;){
            if(wall<=0.&&!half&&n<=368){
                double end=distance;
                // Keep exactly the increasing sequence of binary64
                // positions used by the point solver after the skip.
                for(int j=0;j<32;++j)end+=.002;
                const double margin=1.e-10*(1.+std::abs(p.x)+std::abs(p.y)+std::abs(p.z)+std::abs(end));
                if(end<limit&&solidRun(p+v*distance,p+v*end,margin)){
                    distance=end;n+=32;continue;
                }
            }
            const int stop=std::min(400,n+16);
            for(;n<stop&&gap==0.&&distance<limit;++n){
                distance+=.002;
                const P point=p+v*distance;
                if(wall<=0.&&!half){
                    const Sec section=at(point.z);
                    if(section.n>=1.&&section.n<16.&&gauge(section,point.x,point.y)<.99999)continue;
                }
                gap=free(point,v,id,sure);
            }
        }
    }


    // Ends of the stretch of a ray inside a constant section, taken less by `less`: from a (outside) towards b. 1e300: the ray passes it.
    double edge(P p,P d,double less,double a,double b)const{
        const Sec& c=s[0];const double w=std::max(1e-3,c.w+grow-less),t=std::max(1e-3,c.t+grow-less),u=std::max(1e-3,c.b+grow-less),way=b>a?1:-1,dx=d.x/w;double s_=a;
        for(int n=0;n<80;++n){const double x=(p.x+d.x*s_-c.x)/w,y0=p.y+d.y*s_-c.y,h=y0>0?t:u,y=y0/h,X=std::abs(x),Y=std::abs(y),ex=x<0?-dx:dx,ey=(y<0?-d.y:d.y)/h;double G,D;
            if(c.n==2){G=std::sqrt(X*X+Y*Y);D=(X*ex+Y*ey)/std::max(1e-300,G);}else{const double m=std::max(X,Y),i=X/m,j=Y/m,pi=std::pow(i,c.n-1),pj=std::pow(j,c.n-1),q=std::pow(pi*i+pj*j,1/c.n);G=m*q;D=(pi*ex+pj*ey)*q/(pi*i+pj*j);}
            if(G<=1+1e-13)return s_;
            if(D*way>=0)return 1e300;const double go=(G-1)/-D;s_+=go;if((b-s_)*way<0)return 1e300;if(std::abs(go)<1e-11*std::max(1.,std::abs(s_)))return s_;}
        return s_;
    }
    bool within(P p,double less)const{const Sec& c=s[0];const double x=std::abs(p.x-c.x)/std::max(1e-3,c.w+grow-less),y0=p.y-c.y,y=std::abs(y0)/std::max(1e-3,(y0>0?c.t:c.b)+grow-less);return c.n==2?x*x+y*y<=1:std::pow(x,c.n)+std::pow(y,c.n)<=1;}
    // First entry into the wall at or after `from`. id as in normal(), 6: an end face.
    bool shell(P p,P d,double a,double b,double from,double to,double& t,int& id)const{
        double lo=a,hi=b;id=0;{const double i=1/(std::abs(d.z)<1e-14?1e-14:d.z),x=(z0-p.z)*i,y=(z1-p.z)*i;if(std::min(x,y)>=lo-1e-5)lo=std::min(x,y),id=6;hi=std::min(hi,std::max(x,y));}
        if(half){const double g=(p.y-s[0].y)*half,r=d.y*half;if(std::abs(r)<1e-14){if(g<0)return false;}else{const double x=-g/r;if(r>0){if(x>=lo-1e-5)lo=x,id=1;}else hi=std::min(hi,x);}}
        if(lo>=hi||hi<=from||lo>=to)return false;
        if(!within(p+d*lo,0)){lo=edge(p,d,0,lo,hi);if(lo>1e299)return false;id=0;}
        const bool hollow=wall>0&&within(p+d*lo,wall);
        if(!hollow&&lo>=from){t=lo;return lo<to;}
        if(!within(p+d*hi,0))hi=edge(p,d,0,hi,lo);
        if(wall<=0||within(p+d*hi,wall))return false;                       // leaves through the open end, or no hollow
        const double back=edge(p,d,wall,hi,lo);if(back>1e299||back<from||back>=to||back>=hi)return false;t=back;id=2;return true;
    }
    // From close by straight to the outer (or, from within, the inner) face by tangents. false: grazing, an edge or another face in between; then the steps decide.
    bool land(P p,P d,double s_,bool inner,double& t)const{
        const double less=inner?wall:0,from=s_;constexpr double e=1e-5;if(inner&&wall<=0)return false;
        for(int n=0;n<5;++n){const P x=p+d*s_;if(x.z<z0||x.z>z1)return false;const Sec a=at(x.z);if(half&&(x.y-a.y)*half<1e-5)return false;double G,H;++work[0];two(a,x.x,x.y,at(x.z+d.z*e),x.x+d.x*e,x.y+d.y*e,less,G,H);
            const double D=(H-G)/e;if(inner?D<.15:D>-.15)return false;const double go=(1-G)/D;if(std::abs(go)>.03)return false;s_+=go;if(s_<from-1e-6)return false;
            if(std::abs(go)<2e-6){const P y=p+d*s_;if(inner&&(floor>-90&&y.y<=floor+1e-5||!open&&(y.z<=z0+wall+1e-5||y.z>=z1-wall-1e-5)))return false;if(y.z<=z0+1e-5||y.z>=z1-1e-5)return false;t=std::max(from,s_-1.5e-6);return true;}}
        return false;
    }
    P normal(P p,int id)const{
        const double e=2e-5;const auto slope=[&](auto f){return P{f(P{p.x+e,p.y,p.z})-f(P{p.x-e,p.y,p.z}),f(P{p.x,p.y+e,p.z})-f(P{p.x,p.y-e,p.z}),f(P{p.x,p.y,p.z+e})-f(P{p.x,p.y,p.z-e})}.unit();};
        if(id==1){const double z=std::clamp(p.z,z0+e,z1-e);return P{0,double(-half),half*(at(z+e).y-at(z-e).y)/(2*e)}.unit();}      // the cut plane follows the middle line, which may slope
        if(id==3)return {0,1,0};
        if(id==4)return {0,0,1};
        if(id==5)return {0,0,-1};
        const double less=id==2?wall:0,z=std::clamp(p.z,z0+e,z1-e);P n;
        if(slowly)n=slope([&](P q){return gauge(at(z+q.z-p.z),q.x,q.y,less);});
        else if(!creeping){                                         // on the face itself the gauge is 1: its slope across is a plain power, only along z it is measured
            const Sec m=at(z);const double w=std::max(1e-3,m.w-less),k=std::max(1e-3,(p.y>m.y?m.t:m.b)-less),X=std::abs(p.x-m.x)/w,Y=std::abs(p.y-m.y)/k;double g,h,a=X,b=Y;two(at(z+e),p.x,p.y,at(z-e),p.x,p.y,less,g,h);
            if(m.n!=2){alignas(16) float r[4];_mm_store_ps(r,powersf(_mm_setr_ps(float(X),float(Y),1,1),_mm_set1_ps(float(m.n-1))));a=r[0];b=r[1];}n=P{std::copysign(a/w,p.x-m.x),std::copysign(b/k,p.y-m.y),(g-h)/(2*e)}.unit();}
        else{const Sec m=at(z);double a,b,c,f,g,h;two(m,p.x+e,p.y,m,p.x-e,p.y,less,a,b);two(m,p.x,p.y+e,m,p.x,p.y-e,less,c,f);two(at(z+e),p.x,p.y,at(z-e),p.x,p.y,less,g,h);n=P{a-b,c-f,g-h}.unit();}
        return id==2?n*-1.:n;
    }
    // Round bar along a section: distance, true near the bar and never too long outside.
    double bar(P p)const{
        ++work[0];        const Sec& s=this->s[0];if(s.n==2&&!stepwise){const double y0=p.y-s.y,iw=1/std::max(1e-3,s.w),ih=1/std::max(1e-3,y0>0?s.t:s.b),X=std::abs(p.x-s.x)*iw,Y=std::abs(y0)*ih,G=std::sqrt(X*X+Y*Y);double e=(G-1)*std::min({s.w,s.t,s.b});
            if(G>1||s.w==s.t&&s.w==s.b&&G>.3){const double a=X*iw,b=Y*ih;e=(G-1)*G/std::max(1e-9,std::sqrt(a*a+b*b));}double v=std::sqrt(e*e+p.z*p.z)-r;if(half)v=std::max(v,(s.y-p.y)*half);return v;}
        const double w=s.w,h=p.y>s.y?s.t:s.b,X=std::abs(p.x-s.x)/w,Y=std::abs(p.y-s.y)/h,G=gauge(s,p.x,p.y);double e=(G-1)*std::min({s.w,s.t,s.b});
        if(G>1||s.n==2&&s.w==s.t&&s.w==s.b&&G>.3){const double k=std::pow(G,1-s.n),a=k*std::pow(X,s.n-1)/w,b=k*std::pow(Y,s.n-1)/h;e=(G-1)/std::max(1e-9,std::hypot(a,b));}
        double v=std::hypot(e,p.z)-r;if(half)v=std::max(v,(s.y-p.y)*half);return v;
    }
};
// Every shape of hull is kept once for all craft: of 7,562 hulls in the gorge 691 differ, the others are the same ring or shell in another place (Piece::f says where). Two are the same when every number they are made from is the same, bit for bit.
struct Hulls {
    std::vector<std::shared_ptr<const Bent>> of;
    const Bent& operator[](size_t i)const{return *of[i];}
    size_t size()const{return of.size();}
    static bool same(const Bent& a,const Bent& b){return !std::memcmp(&a.s,&b.s,sizeof a.s)&&!std::memcmp(&a.z0,&b.z0,sizeof(double))&&!std::memcmp(&a.z1,&b.z1,sizeof(double))&&!std::memcmp(&a.grow,&b.grow,sizeof(double))&&!std::memcmp(&a.wall,&b.wall,sizeof(double))&&!std::memcmp(&a.floor,&b.floor,sizeof(double))&&!std::memcmp(&a.r,&b.r,sizeof(double))&&a.half==b.half&&a.open==b.open;}
    // b: as read, not yet settled. closed: a full hull, which also gets its boxes and its cover.
    void add(Bent&& b,bool closed){
        static std::mutex gate;static std::unordered_map<std::uint64_t,std::vector<std::weak_ptr<const Bent>>> known;static size_t next=4096,held=0;
        std::uint64_t key=closed?1469598103934665603ull:1099511628211ull;const auto eat=[&](const void* p,size_t n){const char* c=static_cast<const char*>(p);for(size_t i=0;i<n;i+=8){std::uint64_t w;std::memcpy(&w,c+i,8);key=(key^w)*1099511628211ull;key^=key>>29;}};
        eat(&b.s,sizeof b.s);for(const double x:{b.z0,b.z1,b.grow,b.wall,b.floor,b.r,double(b.half),double(b.open)})eat(&x,8);
        const auto look=[&]()->std::shared_ptr<const Bent>{const auto k=known.find(key);if(k!=known.end())for(const auto& w:k->second)if(auto q=w.lock();q&&same(*q,b))return q;return nullptr;};
        {std::lock_guard<std::mutex> hold(gate);if(auto q=look()){of.push_back(std::move(q));return;}}
        auto fresh=std::make_shared<Bent>(b);fresh->settle();if(closed){fresh->straighten();fresh->dents();fresh->cutup();fresh->dress();}
        std::lock_guard<std::mutex> hold(gate);if(auto q=look()){of.push_back(std::move(q));return;}      // another thread was quicker
        if(++held>next){for(auto k=known.begin();k!=known.end();){auto& v=k->second;v.erase(std::remove_if(v.begin(),v.end(),[](const auto& w){return w.expired();}),v.end());k=v.empty()?known.erase(k):std::next(k);}held=known.size();next=std::max<size_t>(4096,held*2);}      // shapes nobody uses any more
        known[key].push_back(fresh);of.push_back(std::move(fresh));}
};
struct Piece {Shape shape=Exact;Frame f;P h;double r=0;Solid s;int bent=-1;int kind=0;P tint;double glow=0;unsigned id=0;P mid,reach;int thin=0;double girth=0;};      // thin: 0 no, -1 a wire of its own, n the cage of disc n; girth: radius of the bar
// A turning rotor: n blades given by four stations (distance from the hub, half width, angle), smeared over the circle. Frame: y along the shaft, blades at y 0.
struct Disc {Frame f;int n=5;double turn=0,R=1,H=.13;std::array<std::array<double,3>,4> at{};int kind=0;P tint;unsigned id=0;std::vector<int> bars;
    bool blade(double q,double& half,double& angle)const{if(q<at[0][0]||q>=at[3][0])return false;int i=0;while(i<2&&q>=at[i+1][0])++i;const double t=(q-at[i][0])/(at[i+1][0]-at[i][0]);half=mix(at[i][1],at[i+1][1],t);angle=(at[i][2]+at[i+1][2])*.5;return true;}
    // Share of the light along v (unit, own frame) that the blades stop at x in their plane, mean over a turn: their width against the circle, times how much
    // broader or narrower a leaf tilted about its length looks from there. face: the side of the blade.
    double cover(P x,P v,P& face)const{const double rad=std::hypot(x.x,x.z);double half,tilt;if(!blade(rad,half,tilt))return 0;const P round=P{x.z,0,-x.x}*(1/rad);face=P{0,std::cos(tilt),0}-round*std::sin(tilt);const double thick=.0065,A=std::abs(face.dot(v)),B=std::abs((round*std::cos(tilt)+P{0,std::sin(tilt),0}).dot(v)),wide=std::max(half*A+thick*.5*B,half*.5*A+thick*B);return std::min(.95,n*wide/(M_PI*rad)/std::max(.02,std::abs(v.y)));}
    // The same at one moment of the film. The shutter of the renderer stays open 1/120 s (spindle-view.hpp); at 130 m/s at the tips a blade
    // sweeps an arc in that time. share: mean over a turn. Every blade gives an even band as wide as its sweep plus itself, soft at both ends.
    static constexpr double Shutter=1/50.,Tip=130;      // 1/50 s, about what an eye takes in: the blades run into one another, an even clear disc with a faint shimmer
    double during(double share,double phi,double time)const{if(n<1||!(share>0))return share;const double w=2*M_PI*share/n,rate=Tip/at[3][0],S=rate*Shutter,step=2*M_PI/n,now=turn+std::fmod(rate*time,2*M_PI);double x=std::remainder(phi-now,step),sum=0;
        const double top=std::min(1.,w/S),flat=std::abs(S-w)/2,foot=(S+w)/2;const int K=std::min(12,int(foot/step)+1);for(int k=-K;k<=K;++k){const double e=std::abs(x+k*step);sum+=e<=flat?top:e<foot?top*(foot-e)/std::max(1e-9,foot-flat):0;}return std::min(.95,sum);}};
struct Layer {double t=0,share=0;P flat,colour;double rough=.6,metal=0;};      // a sheet that hides only a share of what lies behind it
// Share of a pixel w wide, its middle e off the axis, that a bar of radius r covers: exact for a straight bar and a square pixel along it.
inline double covers(double e,double r,double w){return std::clamp((std::min(e+w*.5,r)-std::max(e-w*.5,-r))/std::max(w,1e-12),0.,1.);}
struct Seen {double t=1e30;P n,local,ln;int piece=-1,face=0;double through=1;bool pane=false;double paneT=0;P paneN;};      // n: outward; pane: clear glass in front of it, its first surface
struct Look {P colour,normal,tint{1,1,1};double rough=.6,metal=0,glow=0;bool glass=false;};                                   // linear; glow: 1 = an ordinary small lamp, the light code sets its level
struct Kind {const char* name;double cl,ch,joint,bond,rough,metal,grain;P bare,old,run;double rivet;bool holes,fine;};
inline const Kind kinds[]={
    {"raw_concrete",4.8,2.4,.012,0,.92,0,.16,{.56,.53,.48},{.25,.23,.19},{.13,.12,.10},0,true,false},{"smooth_concrete",6,3,.008,0,.70,0,.07,{.60,.57,.52},{.30,.27,.23},{.15,.13,.11},0,false,false},
    {"basalt",1.6,.62,.007,.5,.80,0,.22,{.34,.33,.32},{.15,.14,.10},{.42,.41,.38},0,false,false},{"limestone",2.2,.78,.008,.5,.88,0,.13,{.68,.62,.52},{.30,.25,.18},{.17,.14,.10},0,false,false},
    {"brick",.25,.077,.006,.5,.90,0,.20,{.66,.42,.30},{.28,.16,.11},{.60,.56,.50},0,false,false},{"ceramic",1.2,.9,.005,0,.28,0,.03,{.42,.36,.30},{.50,.47,.38},{.20,.17,.13},0,false,false},
    {"steel",4,1.8,.004,.5,.42,1,.05,{.62,.62,.62},{.22,.15,.10},{.26,.12,.05},.28,false,false},{"rusted_steel",3,1.5,.005,.5,.86,.4,.24,{.46,.44,.42},{.20,.09,.05},{.24,.10,.04},.22,false,false},
    {"bronze",1.6,1.,.004,0,.40,1,.06,{.64,.46,.22},{.16,.24,.19},{.20,.34,.27},.32,false,false},{"copper",.62,3.4,.014,0,.55,.7,.08,{.68,.36,.22},{.24,.42,.35},{.30,.50,.42},0,false,false},
    {"wood",3.6,.19,.005,.37,.74,0,.30,{.55,.42,.27},{.34,.32,.29},{.10,.08,.06},0,false,false},{"hull_plate",5.4,2.6,.006,.5,.50,.2,.05,{.60,.60,.60},{.30,.27,.24},{.24,.13,.07},.34,false,false},
    {"fabric",1.5,9,.012,0,.96,0,.10,{.62,.58,.50},{.46,.41,.33},{.28,.24,.19},0,false,false},{"hull_plate_small",1.25,2.2,.0022,0,.46,.03,.045,{.52,.52,.53},{.20,.19,.18},{.18,.13,.10},0,false,false},
    {"glass",1.6,1.8,.018,0,.06,0,0,{.30,.32,.32},{.07,.075,.07},{.16,.15,.13},0,false,false},{"laminate",.014,2.4,.0006,.37,.34,0,.10,{.52,.36,.20},{.16,.09,.045},{.2,.12,.06},0,false,true},
    {"fitting",9,9,0,0,.24,1,.05,{.66,.45,.22},{.12,.085,.05},{.2,.2,.1},0,false,true},{"enamel",9,9,0,0,.38,0,.05,{.42,.42,.41},{.10,.06,.045},{.2,.1,.05},0,false,true},
    {"hide",9,9,0,0,.66,0,.17,{.30,.19,.11},{.045,.03,.02},{.1,.07,.04},0,false,true},{"cord",9,9,0,0,.92,0,.20,{.55,.48,.36},{.20,.16,.11},{.2,.15,.1},0,false,true},{"soil",1e5,1e5,0,0,1,0,.45,{.20,.15,.10},{.09,.07,.04},{.08,.06,.04},0,false,false},
    {"rubber",9,9,0,0,.72,0,.10,{.06,.06,.06},{.03,.028,.026},{.03,.03,.03},0,false,true},{"skin",9,9,0,0,.55,0,.04,{.5,.3,.2},{.4,.24,.16},{.3,.2,.1},0,false,true},
    {"glasspane",9,9,0,0,.05,0,0,{.3,.3,.3},{.1,.1,.1},{.1,.1,.1},0,false,true},{"lamp",9,9,0,0,.5,0,0,{.8,.8,.8},{.8,.8,.8},{.8,.8,.8},0,false,true},{"screen",9,9,0,0,.12,0,0,{.05,.05,.05},{.05,.05,.05},{.05,.05,.05},0,false,true}};
constexpr int count=sizeof kinds/sizeof*kinds,Glass=23,Lamp=24,Screen=25,Fabric=12,Cord=19,Rubber=21,Laminate=15,Wood=10;
// The same numbers as hash() in stuff.mjs.
template<class... A> double hash(A... a){unsigned h=2166136261u;((h^=unsigned(int(std::int64_t(std::floor(double(a))))),h*=16777619u,h^=h>>13),...);h=(h^h>>15)*2246822507u;return (h^h>>13)/4294967296.;}
inline double frac(double x){return x-std::floor(x);}
inline double noise(double x,double y,double s){const double i=std::floor(x),j=std::floor(y),a=x-i,b=y-j,p=a*a*(3-2*a),q=b*b*(3-2*b);return mix(mix(hash(i,j,s),hash(i+1,j,s),p),mix(hash(i,j+1,s),hash(i+1,j+1,s),p),q);}
struct Mark {Frame f;P m,h,c;int kind=1;};                                // painted by hand, seen along the frame's z
struct Rub {Frame f;P m,h;int way=0;double k=1;};
struct Post {P at;double seat=.435,back=.15,rest=.6,feet=.62;struct Lever {double side=0,up=0,ahead=0,r=0;} plus,minus;};      // somebody at the controls: cabin floor under the hips; levers beside +x and -x, r 0: none
class Craft {
    struct Node {float lo[3],hi[3];int a,b;};
    std::vector<Node> node;std::vector<int> order;int panesAt=-1;             // panesAt: root of a second tree over the clear glass alone
    struct Bunch {P mid,reach;int a,b;};std::vector<Bunch> bunches;           // ropes and rails in the order of the file, eight and eight, each lot with its bounds
    // The same trees once more, eight boxes to a node, asked all at once in single precision. to: >=0 a node, <0 the piece ~to; clear, thin: which of the eight are glass or a thin bar.
    struct alignas(32) Wide {float lo[3][8],hi[3][8];int to[8];unsigned clear=0,thin=0;};
    std::vector<Wide> wide;int wideAt=-1,widePanesAt=-1,wideHair=-1;
    int widen(int root){
        struct Item {int node,piece;float lo[3],hi[3];double size()const{const double x=hi[0]-lo[0],y=hi[1]-lo[1],z=hi[2]-lo[2];return x*y+y*z+z*x;}};
        const auto asNode=[&](int i){Item q;q.node=i;q.piece=-1;for(int k=0;k<3;++k)q.lo[k]=node[i].lo[k],q.hi[k]=node[i].hi[k];return q;};
        const auto asPiece=[&](int i){Item q;q.node=-1;q.piece=i;const Piece& p=piece[i];const double m[3]={p.mid.x,p.mid.y,p.mid.z},e[3]={p.reach.x,p.reach.y,p.reach.z};for(int k=0;k<3;++k)q.lo[k]=float(m[k]-e[k]-1e-4),q.hi[k]=float(m[k]+e[k]+1e-4);return q;};
        const int me=int(wide.size());wide.push_back({});std::vector<Item> all{asNode(root)};
        for(;;){int pick=-1;double most=-1;for(size_t i=0;i<all.size();++i)if(all[i].node>=0){const Node& q=node[all[i].node];const int more=q.b<0?-q.b-1:1;if(int(all.size())+more<=8&&all[i].size()>most)most=all[i].size(),pick=int(i);}
            if(pick<0)break;const Node q=node[all[pick].node];all.erase(all.begin()+pick);if(q.b<0)for(int i=q.a;i<q.a-q.b;++i)all.push_back(asPiece(order[i]));else{all.push_back(asNode(q.a));all.push_back(asNode(q.b));}}
        Wide w;for(int i=0;i<8;++i){w.to[i]=0;for(int k=0;k<3;++k)w.lo[k][i]=HUGE_VALF,w.hi[k][i]=-HUGE_VALF;}
        for(size_t i=0;i<all.size();++i){for(int k=0;k<3;++k)w.lo[k][i]=all[i].lo[k],w.hi[k][i]=all[i].hi[k];
            if(all[i].node>=0)w.to[i]=widen(all[i].node);else{w.to[i]=~all[i].piece;if(piece[all[i].piece].kind==Glass)w.clear|=1u<<i;if(piece[all[i].piece].thin)w.thin|=1u<<i;}}
        wide[me]=w;return me;
    }
    int build(int a,int b,int depth=0){
        const int me=int(node.size());node.push_back({});Node n{};double lo[3]={1e30,1e30,1e30},hi[3]={-1e30,-1e30,-1e30},cl[3]={1e30,1e30,1e30},ch[3]={-1e30,-1e30,-1e30};
        for(int i=a;i<b;++i){const Piece& p=piece[order[i]];const double c[3]={p.mid.x,p.mid.y,p.mid.z},e[3]={p.reach.x,p.reach.y,p.reach.z};for(int k=0;k<3;++k){lo[k]=std::min(lo[k],c[k]-e[k]);hi[k]=std::max(hi[k],c[k]+e[k]);cl[k]=std::min(cl[k],c[k]);ch[k]=std::max(ch[k],c[k]);}}
        for(int k=0;k<3;++k){n.lo[k]=float(lo[k]-1e-4);n.hi[k]=float(hi[k]+1e-4);}
        if(b-a<=2){n.a=a;n.b=a-b;}else{
            const auto at=[&](int i,int k){const P& c=piece[i].mid;return k==0?c.x:k==1?c.y:c.z;};const auto sort=[&](int k){std::sort(order.begin()+a,order.begin()+b,[&](int x,int y){const double p=at(x,k),q=at(y,k);return p<q||p==q&&x<y;});};
            int axis=0,m=(a+b)/2;for(int j=1;j<3;++j)if(ch[j]-cl[j]>ch[axis]-cl[axis])axis=j;
            if(depth<40){double least=1e300;const int l=b-a;std::vector<double> right(l);
                struct Room {double lo[3]={1e30,1e30,1e30},hi[3]={-1e30,-1e30,-1e30},work=0;void add(const Piece& p){const double c[3]={p.mid.x,p.mid.y,p.mid.z},e[3]={p.reach.x,p.reach.y,p.reach.z};for(int k=0;k<3;++k){lo[k]=std::min(lo[k],c[k]-e[k]);hi[k]=std::max(hi[k],c[k]+e[k]);}work+=p.shape==Hull?8:p.shape==Shell||p.shape==Rib?4:1;}double cost()const{const double x=hi[0]-lo[0],y=hi[1]-lo[1],z=hi[2]-lo[2];return (x*y+y*z+z*x)*work;}};
                for(int k=0;k<3;++k){sort(k);Room r;for(int i=l-1;i>0;--i){r.add(piece[order[a+i]]);right[i]=r.cost();}Room q;for(int i=1;i<l;++i){q.add(piece[order[a+i-1]]);const double c=q.cost()+right[i];if(c<least)least=c,axis=k,m=a+i;}}}
            sort(axis);const int u=build(a,m,depth+1),v=build(m,b,depth+1);n.a=u;n.b=v;}
        node[me]=n;return me;
    }
public:
    std::vector<Piece> piece;Hulls bent;std::vector<Rub> rubs;std::vector<Mark> marks;std::vector<Post> crew;std::vector<Disc> discs;std::vector<int> wires,glowing,hairs;std::string people,flies;double age=.4;int rules=1;      // rules: 2 where the file's first line ends in "rules 2": boards without plank joints, ash, cabin light on the crew; without it nothing changes
    
    size_t bytes()const{size_t b=sizeof(*this)+node.capacity()*sizeof(Node)+wide.capacity()*sizeof(Wide)+order.capacity()*sizeof(int)+piece.capacity()*sizeof(Piece)+bent.of.capacity()*sizeof(bent.of[0])+rubs.capacity()*sizeof(Rub)+marks.capacity()*sizeof(Mark)+discs.capacity()*sizeof(Disc)+(wires.capacity()+glowing.capacity()+hairs.capacity())*sizeof(int);for(const auto& q:bent.of)b+=(sizeof(Bent)+q->cover.bytes())/size_t(std::max(1l,q.use_count()));for(const Disc& d:discs)b+=d.bars.capacity()*sizeof(int);return b;}
    P low()const{return {node[0].lo[0],node[0].lo[1],node[0].lo[2]};}
    P high()const{return {node[0].hi[0],node[0].hi[1],node[0].hi[2]};}
    // First entry into one piece. ln: normal in its own frame.
    // Only for measuring: every kind of part by itself, met or not. Measuring costs about 20 ns a call.
    bool meet(const Piece& q,P o,P d,double from,double to,double& t,P& ln,int& face,bool any=false)const{
        return meetIt(q,o,d,from,to,t,ln,face,any);}
    bool meetIt(const Piece& q,P o,P d,double from,double to,double& t,P& ln,int& face,bool any=false)const{      // any: a shadow ray, only whether
        ++work[1];if(q.shape==Exact){P n;if(!civ::meet(q.s,o,d,from,to,t,n))return false;ln={n.dot(q.s.u),n.dot(q.s.v),n.dot(q.s.w)};return true;}
        const P p=q.f.in(o),v=q.f.turn(d);
        if(q.shape==RoundBox){
            const double e[3]={p.x,p.y,p.z},g[3]={v.x,v.y,v.z},h[3]={q.h.x,q.h.y,q.h.z},r=q.r;double tN=-1e30,tF=1e30;
            for(int k=0;k<3;++k){const double i=1/(std::abs(g[k])<1e-14?1e-14:g[k]),a=(-h[k]-e[k])*i,b=(h[k]-e[k])*i;tN=std::max(tN,std::min(a,b));tF=std::min(tF,std::max(a,b));}
            if(tN>tF||tF<from||tN>=to)return false;
            double O[3],D[3],C[3],best=tN;int beyond=0;for(int k=0;k<3;++k){const double s=e[k]+g[k]*tN<0?-1:1;O[k]=e[k]*s;D[k]=g[k]*s;C[k]=h[k]-r;beyond+=O[k]+D[k]*tN>C[k];}
            if(beyond>1&&r>0){best=1e30;double A=0,B=0,Q=-r*r;for(int k=0;k<3;++k){const double c=O[k]-C[k];A+=D[k]*D[k];B+=c*D[k];Q+=c*c;}
                double w=B*B-A*Q;if(w>0)best=(-B-std::sqrt(w))/A;
                for(int k=0;k<3;++k){const int i=(k+1)%3,j=(k+2)%3;const double ci=O[i]-C[i],cj=O[j]-C[j],a=D[i]*D[i]+D[j]*D[j],b=ci*D[i]+cj*D[j],c=ci*ci+cj*cj-r*r,m=b*b-a*c;if(m>0&&a>1e-18){const double s=(-b-std::sqrt(m))/a;if(s>=tN&&s<best&&std::abs(O[k]+D[k]*s)<C[k])best=s;}}
                if(best>1e29||best>tF)return false;}
            if(best<=from||best>=to)return false;
            t=best;double n[3],l=0;for(int k=0;k<3;++k){const double x=e[k]+g[k]*t;n[k]=std::max(0.,std::abs(x)-C[k])*(x<0?-1:1);l+=n[k]*n[k];}
            if(l<1e-24){int k=0;double m=-1e30;for(int i=0;i<3;++i){const double x=std::abs(e[i]+g[i]*t)-h[i];if(x>m)m=x,k=i;}n[0]=n[1]=n[2]=0;n[k]=e[k]+g[k]*t<0?-1:1;}
            ln=P{n[0],n[1],n[2]}.unit();return true;
        }
        const Bent& b=bent[q.bent];const double e[3]={p.x-q.h.x,p.y-q.h.y,p.z-q.h.z},g[3]={v.x,v.y,v.z},*r=&b.s[0].x;(void)r;double a=-1e30,c=1e30;int cap=2;const double ext[3]={q.reach.x,q.reach.y,q.reach.z};(void)ext;
        const double half[3]={q.s.h.x,q.s.h.y,q.s.h.z};for(int k=0;k<3;++k){const double i=1/(std::abs(g[k])<1e-14?1e-14:g[k]),x=(-half[k]-e[k])*i,y=(half[k]-e[k])*i;if(std::min(x,y)>a)a=std::min(x,y),cap=k;c=std::min(c,std::max(x,y));}
        double skip=-1e300;const bool skin=q.shape==Hull&&!stepwise&&!bare&&!b.cover.empty();
        if(skin){double t1,t2;bool in=false;if(!b.cover.cross(p,v,std::max(from,a-.05),t1,t2,in))return false;if(any&&!marching&&b.shades(p,v,std::max(from,a-.05),t1,t2,in,to)){t=std::max(from,t1);ln={0,0,1};face=0;return true;}if(in)skip=t1-2e-4;c=std::min(c,t2+2e-4);if(skip>a+2e-3)cap=0;}
        else if(q.shape==Hull&&!stepwise){double A=std::max(a,from),C=c;if(!b.reach(p,v,A,C))return false;if(A>std::max(a,from)+1e-9)a=A,cap=0;c=C;}
        const double leave=c;c=std::min(c,to);const bool outside=a>from;double s=std::max({a,from,skip});if(s>=c)return false;
        if(q.shape==Rib){
            double k=b.bar(p+v*s);if(k>c-s)return false;bool in=k<0;for(int n=0;n<400&&s<c;++n){if(n)k=b.bar(p+v*s);if(in){if(k>0)in=false;s+=std::max(1e-4,std::abs(k));continue;}
                if(k<4e-6){const P x=p+v*s;const double w=2e-5;ln=P{b.bar({x.x+w,x.y,x.z})-b.bar({x.x-w,x.y,x.z}),b.bar({x.x,x.y+w,x.z})-b.bar({x.x,x.y-w,x.z}),b.bar({x.x,x.y,x.z+w})-b.bar({x.x,x.y,x.z-w})}.unit();t=s;face=0;return s>from;}s+=k*.95;}
            return false;
        }
        if(q.shape==Shell&&!stepwise){int id;if(!b.shell(p,v,a,leave,from,to,t,id))return false;face=id;if(id==6)ln={0,0,v.z>0?-1.:1.};else{ln=b.normal(p+v*t,id);if(ln.dot(v)>0)ln=(ln-v*(ln.dot(v)+1e-3)).unit();}return true;}
        const double begin=s;bool leapt=false,spent=false,held=false,cut=false;double T=0,end=leave;P L;int F=0;for(int turn=0;turn<2;++turn){const bool sure=turn;s=begin;phase[7]+=turn;
        int id=0,asks=sure||stepping||!(b.zb>b.za)?0:4,rest=0;++phase[0];bool first=!stepping,long_=false;double k=b.free(p+v*s,v,id,sure,first?&long_:nullptr);
        if(k==0){if(outside&&cap==2){t=s;ln={0,0,v.z>0?-1.:1.};face=6;return true;}
            b.leaveSolid(p,v,s,c,k,id,sure);first=false;if(k==0){why=5;return false;}if(!sure)why=6;}                        // started within matter: leave it first
        double was=s;bool clear=k>0,tried=false;int crossed=0;                                                    // was: last place known to be free
        const int most=sure?4000000:400;int n=0;for(;n<most&&s<end;++n){
            bool far=false;int next=id;++phase[sure?4:1];double m;if(first)m=k,far=long_,first=false;else m=b.free(p+v*s,v,next,sure,&far);leapt|=far;
            if(m==0&&clear&&s-was>2e-6){++phase[5];double hi=s;while(hi-was>1e-6){++phase[2];const double mid=(was+hi)/2;int f=id;if(b.free(p+v*mid,v,f)==0)hi=mid;else was=mid,id=f;}s=hi;}
            // The limit is looked at only here, after the place itself: the last step may have gone into matter that begins before it.
            if(s>=to){cut=true;break;}
            if(m>0)was=s,clear=true;
            if(!creeping&&!sure&&!tried&&m>0&&m<.02&&(next==0||next==2)){double x;if(b.land(p,v,s,next==2,x)){if(x>=to){cut=true;break;}t=x;face=next;ln=b.normal(p+v*x,next);if(ln.dot(v)>0)ln=(ln-v*(ln.dot(v)+1e-3)).unit();return x>=from;}tried=m<.002;}
            // Close to a face is not yet a hit: behind the cut plane of a hollow half body there is only its opening.
            if(m>0&&m<3e-6){int f=next;if(b.free(p+v*(s+2e-5),v,f)>0){id=next;s+=2e-5;continue;}double hi=s+2e-5;++phase[6];if(twice)for(int j=0;j<7;++j){++phase[3];const double mid=(s+hi)/2;int g=next;if(b.free(p+v*mid,v,g)==0)hi=mid;else s=mid,next=g;}}if(m<3e-6){if(m>0)id=next;const P x=p+v*s;ln=b.normal(x,id);if(ln.dot(v)>0){int f=id;if(b.free(p+v*(s+2e-5),v,f)>0){s+=2e-5;continue;}ln=(ln-v*(ln.dot(v)+1e-3)).unit();}if(!sure&&leapt){held=true;T=s;L=ln;F=id;end=s;break;}t=s;face=id;if(!(s>=from&&s<to))why=7;return s>=from&&s<to;}
            id=next;if(!sure&&!creepy&&m>0){if(next>=2){if(b.bowl.n&&crossed<8){const double j=b.across(p+v*s,v,leave-s+1e-6);if(j>0)++crossed,tried=false;m=std::max(m,j);}}else if(next==0&&b.egg.n&&n%3==0)m=std::max(m,b.beside(p+v*s,v,leave-s+1e-6));}
            if(asks&&m>0&&--rest<0){const double z=p.z+v.z*s;if(z>b.za&&z<b.zb)--asks,rest=2,m=std::max(m,b.ahead(p+v*s,v,id,leave-s+1e-6));}s+=sure?std::max(m,1e-5):m;}
        spent=n>=most;if(sure){work[3]+=spent;why=why==6?6:spent?1:2;if(held){t=T;ln=L;face=F;return T>=from&&T<to;}return false;}if(why!=6)why=3;if(!spent&&!held&&(b.open&&!cut||!leapt))return false;++work[2];}   // safety net: no hit, but out of steps or a long step where matter is thin
        return false;
    }
    // Nearest thing. Clear glass is noted (first surface, share let through) and looked through.
    // pixel: width of a pixel per metre. Negative: no layers, everything solid. 0: only ropes and cages are left out (shadow rays, `open` has them).
    static bool fine(const Piece& p,P o,double pixel){return p.thin&&(pixel==0||(p.mid-o).size()*pixel*1.5>2*p.girth);}
    // Walk through the eight-wide tree. base: where the ray enters the whole craft; from there on single precision is exact to a hundredth of a millimetre, the boxes are a tenth larger all round.
    template<bool filtered=false,class Try> void eight(int root,const double O[3],P d,const double inv[3],double base,double start,const double& t,bool any,unsigned skipClear,Try use,double padding=0.)const{
        const __m256 lens=_mm256_set1_ps(float(padding));
        const __m256 ox=_mm256_set1_ps(float(O[0]+d.x*base)),oy=_mm256_set1_ps(float(O[1]+d.y*base)),oz=_mm256_set1_ps(float(O[2]+d.z*base)),ix=_mm256_set1_ps(float(inv[0])),iy=_mm256_set1_ps(float(inv[1])),iz=_mm256_set1_ps(float(inv[2])),in=_mm256_set1_ps(float(start-base)-1e-5f);
        const bool nx=inv[0]<0,ny=inv[1]<0,nz=inv[2]<0;// The SAH split can be arbitrarily uneven for 40 levels. The
        // median rule afterwards adds at most 31 levels. Each expansion
        // can leave seven siblings to visit.
        struct Wait {int to;float a;} st[1+7*(40+31)];int n=0;st[n++]={root,-1e30f};
        while(n){const Wait w=st[--n];const float end=float(std::min(t-base,1e9))+1e-5f;if(w.a>end)continue;if(w.to<0){if(use(~w.to))return;continue;}
            ++steps[0];const Wide& q=wide[w.to];const auto at=[&](const float* p,__m256 o,__m256 i,__m256 extra){
                __m256 v=_mm256_mul_ps(_mm256_sub_ps(_mm256_load_ps(p),o),i);
                if constexpr(filtered){
                    const auto mag=_mm256_andnot_ps(_mm256_set1_ps(-0.f),i);
                    v=_mm256_add_ps(v,_mm256_mul_ps(mag,extra));
                }
                return v;
            };
            const auto back=_mm256_sub_ps(_mm256_setzero_ps(),lens);
            const __m256 a=_mm256_max_ps(_mm256_max_ps(at(nx?q.hi[0]:q.lo[0],ox,ix,back),at(ny?q.hi[1]:q.lo[1],oy,iy,back)),_mm256_max_ps(at(nz?q.hi[2]:q.lo[2],oz,iz,back),in));
            const __m256 b=_mm256_min_ps(_mm256_min_ps(at(nx?q.lo[0]:q.hi[0],ox,ix,lens),at(ny?q.lo[1]:q.hi[1],oy,iy,lens)),_mm256_min_ps(at(nz?q.lo[2]:q.hi[2],oz,iz,lens),_mm256_set1_ps(end)));
            unsigned m=unsigned(_mm256_movemask_ps(_mm256_cmp_ps(a,b,_CMP_LE_OQ)));if(skipClear==1)m&=~q.clear;if(!m)continue;alignas(32) float A[8];_mm256_store_ps(A,a);
            const int first=n;for(;m;m&=m-1){const int i=__builtin_ctz(m);Wait x{q.to[i],A[i]};int j=n++;if(!any)while(j>first&&st[j-1].a<x.a){st[j]=st[j-1];--j;}st[j]=x;}      // the nearest on top
        }
    }
    static bool filament(const Piece& p){
        return p.shape==Exact&&p.s.kind==civ::Cylinder&&p.kind!=Glass
            &&p.s.h.x==p.s.h.z&&p.s.h.y>p.s.h.x;
    }
    static double unresolved(const Piece& p,P o,P d,double pixel,double go){
        const double foot=((p.s.c-o).dot(d)+go)*pixel;
        if(!(foot>0.))return 0.;
        return 1.-step(.65,1.5,2.*p.s.h.x/foot);
    }
    static bool filter(const Piece& p,P o,P d,double pixel,double go){
        return go<0.?fine(p,o,pixel):filament(p)&&unresolved(p,o,d,pixel,go)>0.;
    }
    // Cross-section of the unit disk in the oriented rectangle [0,x]x[0,y].
    static double quadrant(double x,double y){
        const double u=std::min(std::abs(x),1.),v=std::min(std::abs(y),1.);
        if(u*u+v*v<=1.)return std::copysign(u*v,x*y);
        const auto arc=[](double t){return std::asin(t)+t*std::sqrt(std::max(0.,1.-t*t));};
        return std::copysign(.5*(arc(u)+arc(v)-M_PI/2),x*y);
    }
    // Orthogonal projection of a cylinder is a rectangle plus two half
    // ellipses. Integrate both caps as the axis turns towards the lens.
    static double cylinder(double a,double b,double r,double h,double cos,double w){
        const double x=a-.5*w,X=a+.5*w,y=b-.5*w,Y=b+.5*w;
        if(X<=-h-r||x>=h+r||Y<=-r||y>=r)return 0.;
        double area=std::max(0.,std::min(X,h)-std::max(x,-h))*
                    std::max(0.,std::min(Y,r)-std::max(y,-r));
        const double l=std::abs(cos)*r;
        if(l>0.)for(double sign:{-1.,1.}){
            const double lo=std::max(0.,(a*sign-.5*w-h)/l),hi=std::min(1.,(a*sign+.5*w-h)/l);
            if(hi>lo)area+=r*l*(quadrant(hi,Y/r)-quadrant(lo,Y/r)-quadrant(hi,y/r)+quadrant(lo,y/r));
        }
        return std::clamp(area/(w*w),0.,1.);
    }
    template<class Receive> void filaments(P o,P d,double pixel,double go,double far,double bound,const Receive& receive)const{
        if(wideHair<0)return;
        // The entire beam through the craft fits within this expansion.
        // Intersect against the actual members only in the surviving leaves.
        const double lens=std::sqrt(.5)*pixel*bound+1.e-4;
        const double eye[3]={o.x,o.y,o.z};
        const auto inverse=[](double t){return std::abs(t)<1.e-12?1.e12:1./t;};
        const double inv[3]={inverse(d.x),inverse(d.y),inverse(d.z)};
        const auto observe=[&](int i){
            const Piece& p=piece[i];const auto& s=p.s;
            const double mix=unresolved(p,o,d,pixel,go);
            if(!(mix>0.))return false;
            const P delta=s.c-o;
            const double z=delta.dot(d),a=s.v.dot(d),h=s.h.y,r=s.h.x;
            if(z-h*std::abs(a)-r>=far)return false;
            const double w=(z+go)*pixel;
            const double l=std::sqrt(std::max(0.,1.-a*a));
            const P u=l>1.e-9?(s.v-d*a)*(1./l):s.u,b=d.cross(u);
            const double along=delta.dot(u),beside=delta.dot(b);
            if(std::abs(beside)>=r+.5*w||std::abs(along)>=h*l+r+.5*w)return false;
            double cover=cylinder(along,beside,r,h*l,a,w);
            if(!(cover>0.))return false;
            Seen q;q.piece=i;
            if(mix<1.){
                double t;P n;int id=0;
                if(meet(p,o,d,0.,far,t,n,id)){
                    const P x=o+d*t-s.c;
                    q.t=t;q.ln=n;q.face=id;
                    q.local={s.u.dot(x),s.v.dot(x),s.w.dot(x)};
                    q.n=(s.u*n.x+s.v*n.y+s.w*n.z).unit();
                    receive(q,o+d*t,1.-mix+mix*cover);
                    return false;
                }
            }
            const double at=l>1.e-9?std::clamp(-along/l,-h,h):0.;
            const P normal=((u*a-d*l)*(2*h*l)+s.v*(-M_PI*.5*r*a)).unit();
            const P x=s.c+s.v*at+normal*r,rel=x-s.c;
            q.t=(x-o).dot(d);
            if(!(q.t>0.&&q.t<far))return false;
            q.n=normal;
            q.local={s.u.dot(rel),s.v.dot(rel),s.w.dot(rel)};
            q.ln={s.u.dot(normal),s.v.dot(normal),s.w.dot(normal)};
            receive(q,x,mix*cover);
            return false;
        };
        // Only clip the member after integrating its silhouette. A
        // slanted bar can straddle the nearest background contact even
        // when the centre line of the broad-phase beam is behind it.
        const double finish=bound-go;
        eight<true>(wideHair,eye,d,inv,0.,0.,finish,true,0,observe,lens);
    }


    bool trace(P o,P d,double from,Seen& out,bool any=false,double pixel=-1,bool panes=false,double go=-1.)const{
        const double lim=out.t;double start=from,beyond=from;int glazed=-1;Seen best;P one[3];const double inv[3]={1/(std::abs(d.x)<1e-12?1e-12:d.x),1/(std::abs(d.y)<1e-12?1e-12:d.y),1/(std::abs(d.z)<1e-12?1e-12:d.z)},O[3]={o.x,o.y,o.z};(void)one;
        for(int turn=0;turn<6;++turn){
            double t=lim;int hit=-1,face=0;P ln;struct Wait {int node;double a;} st[96];int n=0;const bool was=cut(64);if(panes&&panesAt<0&&!was)return false;const auto enter=[&](int i){const Node& q=node[i];double a=start,b=t;for(int k=0;k<3;++k){const double x=(q.lo[k]-O[k])*inv[k],y=(q.hi[k]-O[k])*inv[k];a=std::max(a,std::min(x,y));b=std::min(b,std::max(x,y));}return a>b?1e300:a;};{const int root=panes&&!was?panesAt:0;const double a=enter(root);if(a<1e300)st[n++]={root,a};}
            const auto take=[&](int i){const Piece& p=piece[i];if(any&&p.kind==Glass||panes&&p.kind!=Glass||pixel>=0&&filter(p,o,d,pixel,go))return false;double s;P m;int f=0;++steps[1];if(meet(p,o,d,i==glazed?beyond:start,t,s,m,f,any)){t=s;hit=i;ln=m;face=f;return any;}return false;};
            if(!was){if(n)eight(panes?widePanesAt:wideAt,O,d,inv,st[0].a,start,t,any,any?1:0,take);if(any&&hit>=0){out.t=t;out.piece=hit;return true;}}
            else while(n){const Wait w=st[--n];if(w.a>t)continue;++steps[0];const Node& q=node[w.node];                    // the nearer box first; what lies beyond the hit is dropped
                if(q.b<0){for(int i=q.a;i<q.a-q.b;++i){const Piece& p=piece[order[i]];if(any&&p.kind==Glass||panes&&p.kind!=Glass||pixel>=0&&filter(p,o,d,pixel,go))continue;double s;P m;int f=0;++steps[1];if(meet(p,o,d,order[i]==glazed?beyond:start,t,s,m,f)){t=s;hit=order[i];ln=m;face=f;if(any){out.t=s;out.piece=hit;return true;}}}}
                else{Wait x{q.a,enter(q.a)},y{q.b,enter(q.b)};if(x.a<y.a)std::swap(x,y);if(x.a<1e300)st[n++]=x;if(y.a<1e300)st[n++]=y;}}
            if(hit<0){out.through=best.through;out.pane=best.pane;out.paneT=best.paneT;out.paneN=best.paneN;return false;}
            const Piece& p=piece[hit];const P world=(p.shape==Exact?p.s.u*ln.x+p.s.v*ln.y+p.s.w*ln.z:p.f.out(ln)).unit();
            if(panes){const P x=o+d*t;out={t,world,p.shape==Exact?P{(x-p.s.c).dot(p.s.u),(x-p.s.c).dot(p.s.v),(x-p.s.c).dot(p.s.w)}:p.f.in(x),ln,hit,face};return true;}
            if(p.kind==Glass){const double c=std::max(.05,std::abs(world.dot(d))),f=.04+.96*std::pow(1-c,5);if(!best.pane)best.pane=true,best.paneT=t,best.paneN=world;best.through*=(1-f)*(1-f)*std::pow(.93,1/std::sqrt(1-(1-c*c)/2.31));start=t;beyond=t+.010/std::max(.2,c);glazed=hit;continue;}
            const double th=best.through,pt=best.paneT;const bool pane=best.pane;const P pn=best.paneN;const P x=o+d*t;out={t,world,p.shape==Exact?P{(x-p.s.c).dot(p.s.u),(x-p.s.c).dot(p.s.v),(x-p.s.c).dot(p.s.w)}:p.f.in(x),ln,hit,face,th,pane,pt,pn};return true;
        }
        out.through=best.through;out.pane=best.pane;return false;
    }
    bool blocked(P o,P d,double from,double to,double pixel=-1)const{Seen s;s.t=to;return trace(o,d,from,s,true,pixel);}
    // One bar against a pixel (or, for shadows, against the sun's disc): its share, distance and the side it shows.
    bool bar(const Piece& p,P o,P d,double from,double far,double pixel,double& t,double& share,P& n)const{
        P c,a;double r=p.girth,half=0;
        if(p.shape==Rib){const P q=p.f.in(o),v=p.f.turn(d);if(std::abs(v.z)<1e-6)return false;t=-q.z/v.z;if(t<=from||t>=far)return false;const P x=q+v*t;const Bent& b=bent[p.bent];const Sec& s=b.s[0];if(b.half&&(x.y-s.y)*b.half<0)return false;
            const double e=1e-5,g=Bent::gauge(s,x.x,x.y);if(g<.2)return false;P out{(Bent::gauge(s,x.x+e,x.y)-g)/e,(Bent::gauge(s,x.x,x.y+e)-g)/e,0};const double slope=out.size();if(slope<1e-9)return false;out=out*(1/slope);const double off=(g-1)/slope;c=p.f.b+p.f.out(x-out*off);a=p.f.out(P{-out.y,out.x,0}).unit();half=1e9;}
        else{c=p.s.c;a=p.s.v;half=p.s.h.y;}
        const P side0=a.cross(d);const double l=side0.size();if(l<1e-6)return false;const P side=side0*(1/l),w=o-c;const double miss=w.dot(side),ad=a.dot(d);t=(ad*w.dot(a)-w.dot(d))/(l*l);if(t<=from||t>=far)return false;
        const double foot=std::max(t*pixel,1e-6);if(std::abs(miss)>r+foot*.5)return false;const double along=w.dot(a)+t*ad;share=covers(miss,r,foot);if(half<1e8)share*=std::clamp((half+foot*.5-std::abs(along))/foot,0.,1.);if(!(share>0))return false;
        const double k=std::clamp(miss/r,-.7,.7);const P face=(d*-1.+a*ad).unit();n=(face*std::sqrt(1-k*k)+side*k).unit();return true;
    }
    // Where a ray meets the plane of a rotor: share of blades and, once its bars are far below a pixel, of the two cages; exact circles, no steps.
    static double old(double foot){return step(.030,.065,foot);}                                // 0: cage bar by bar, 1: cage as an even grating
    // May a ray, as wide as its pixel grows on the way, touch a lot of ropes at all?
    static bool passes(const Bunch& u,P o,P d,double far,double pixel){if(cut(64))return true;
        const P m=u.mid-o;const double w=u.reach.size(),g=std::min(far,m.size()+w)*std::max(pixel,0.)*.75+1e-4,r=w+g,along=std::clamp(m.dot(d),0.,far);return (m-d*along).dot(m-d*along)<=r*r;}
    // For measuring only: CRAFT_CUT is a sum of steps to leave out. 1 dust, 2 mirrored glass, 4 ropes, 8 cabin light, 16 shadows of craft, 32 all layers.
    // 4096: the last millimetres of a hull in steps. 2048: hulls without their skin. 1024: hulls in double precision all the way. 512: hulls with a second careful turn as before. 256: hull arithmetic as it was.  64: the way it was before (glass searched in the whole tree, second trace always, ropes one by one).
    static inline std::atomic<int> cuts{[]{const char* e=std::getenv("CRAFT_CUT");return e?std::atoi(e):0;}()};
    static bool cut(int bit){return cuts.load(std::memory_order_relaxed)&bit;}
    // Layers along a ray, nearest first, at most one a rotor: rotors, wires, dirt on the first pane.
    int layers(P o,P d,double from,double far,double pixel,Layer* out,int most,double time=0)const{
        int n=0;const auto give=[&](const Layer& l){if(!(l.share>.002))return;int i=n<most?n++:l.t<out[most-1].t?most-1:-1;if(i<0)return;for(;i>0&&out[i-1].t>l.t;--i)out[i]=out[i-1];out[i]=l;};
        for(const Disc& g:discs){
            const P q=g.f.in(o),v=g.f.turn(d);const double R=g.R+.06,H=g.H+.08;                 // the flat can round it
            double a=from,b=far;{const double A=v.x*v.x+v.z*v.z,B=q.x*v.x+q.z*v.z,C=q.x*q.x+q.z*q.z-R*R;if(A>1e-12){const double w=B*B-A*C;if(w<=0)continue;const double s=std::sqrt(w);a=std::max(a,(-B-s)/A);b=std::min(b,(-B+s)/A);}else if(C>0)continue;const double i=1/(std::abs(v.y)<1e-9?1e-9:v.y),x=(-H-q.y)*i,y=(H-q.y)*i;a=std::max(a,std::min(x,y));b=std::min(b,std::max(x,y));if(a>=b)continue;}
            double keep=1,all=0;Layer l;P normal{0,0,0};const auto add=[&](double s,double t,P n,P colour,double rough,double metal){if(!(s>0))return;keep*=1-s;all+=s;l.t+=t*s;normal=normal+n*s;l.colour=l.colour+colour*s;l.rough+=rough*s;l.metal+=metal*s;};l.rough=0;l.colour={0,0,0};
            const double away=(g.f.b-o).size(),even=g.bars.empty()?1:old(away*pixel);const Kind& W=kinds[g.kind];
            if(std::abs(v.y)>1e-6){const double t=-q.y/v.y;const P x=q+v*t;const double rad=std::hypot(x.x,x.z);P n;if(const double s=t>from&&t<far?g.cover(x,v,n):0;s>0){
                // Blades: width over the length of the circle; seen at a slant their twist shows more of them. Where on the circle they are: during().
                const double phi=std::atan2(x.x,x.z);
                const double part=g.during(s,phi,time),band=step(g.at[3][0]*.905,g.at[3][0]*.925,rad);      // tips painted light, as a warning to people on the pad
                // Edge of the disc soft by a pixel.
                const double foot=std::max(1e-6,t*pixel),rim=std::clamp((g.at[3][0]-rad)/foot+.5,0.,1.);add(part*rim,t,g.f.out(n.dot(v)>0?n*-1.:n),mix(g.tint*.92,P{.62,.58,.46},band),.88,0);}}
            if(even<1)for(int i:g.bars){const Piece& p=piece[i];if(!fine(p,o,pixel))continue;double t,s;P m;if(!bar(p,o,d,from,far,pixel,t,s,m))continue;const Kind& K=kinds[p.kind];Seen seen;seen.t=t;seen.n=m;seen.ln=P{m.dot(p.s.u),m.dot(p.s.v),m.dot(p.s.w)};if(p.shape==Rib)seen.ln=p.f.turn(m);seen.piece=i;const P x=o+d*t;seen.local=p.shape==Exact?P{(x-p.s.c).dot(p.s.u),(x-p.s.c).dot(p.s.v),(x-p.s.c).dot(p.s.w)}:p.f.in(x);const P c=s>.04&&pixel>0?look(seen,x,std::max(t*pixel,1e-4)).colour:p.tint;add(s*(1-even),t,m,c,K.rough,K.metal);}
            if(even>0&&std::abs(v.y)>1e-6)for(int side:{-1,1}){const double t=(side*g.H-q.y)/v.y;if(t<=from||t>=far)continue;const P x=q+v*t;const double rad=std::hypot(x.x,x.z),foot=t*pixel;if(rad>g.R+foot*.5)continue;
                const double bars=16*2*.0065/(2*M_PI*std::max(.17,rad)),hoops=4*2*.0045/(g.R*.75),low=std::abs(v.y),open=std::clamp((g.R-rad)/std::max(foot,1e-6)+.5,0.,1.);const P up=g.f.out(P{0,v.y>0?-1.:1.,0});add(std::min(.9,(g.bars.empty()?1-(1-.0011/.050)*(1-.0011/.050):1-(1-bars)*(1-hoops))*2/(1+low))*even*open,t,up,g.bars.empty()?P{.3,.3,.3}:piece[g.bars[0]].tint,.85,.25);}
            if(all>0){const double i=1/all;l.t*=i;l.colour=l.colour*i;l.rough*=i;l.metal*=i;l.flat=normal.size()>1e-6?normal.unit():d*-1.;l.share=1-keep;give(l);}
        }
        if(!cut(4))for(const Bunch& u:bunches)if(passes(u,o,d,far,pixel))for(int w=u.a;w<u.b;++w){const int i=wires[w];const Piece& p=piece[i];if(!fine(p,o,pixel))continue;Layer l;if(!bar(p,o,d,from,far,pixel,l.t,l.share,l.flat))continue;l.colour=p.tint;l.rough=kinds[p.kind].rough;l.metal=kinds[p.kind].metal;give(l);}
        if(pixel>0&&(panesAt>=0||cut(64))){Layer l;if(!cut(1)&&dirt(o,d,from,far,pixel,l))give(l);if(!cut(2))mirrors(o,d,from,far,pixel,give);}
        return n;
    }
    // Share of light that rotors, cages and ropes let through; the sun's disc softens them. Exactly 1 where nothing is in the way.
    double open(P o,P d,double from,double far)const{
        constexpr double Sun=.0093;double keep=1;
        for(const Disc& g:discs){
            const P q=g.f.in(o),v=g.f.turn(d);const double R=g.R+.06,H=g.H+.08;const double i=1/(std::abs(v.y)<1e-9?1e-9:v.y),x0=(-H-q.y)*i,x1=(H-q.y)*i,a=std::max(from,std::min(x0,x1)),b=std::min(far,std::max(x0,x1));if(a>=b)continue;
            const double A=v.x*v.x+v.z*v.z,B=q.x*v.x+q.z*v.z,C=q.x*q.x+q.z*q.z-R*R,w=B*B-A*C;if(A>1e-12?(w<=0||(-B-std::sqrt(w))/A>=b||(-B+std::sqrt(w))/A<=a):C>0)continue;
            const double even=g.bars.empty()?1:old((g.f.b-o).size()*Sun);
            const double t=-q.y*i,low=std::abs(v.y);const P x=q+v*t;P face;
            if(t>from&&t<far)keep*=1-g.cover(x,v,face);
            if(even<1)for(int k:g.bars){double s,u;P m;if(bar(piece[k],o,d,from,far,Sun,u,s,m))keep*=1-s*(1-even);}
            if(even>0)for(int side:{-1,1}){const double u=(side*g.H-q.y)*i;if(u<=from||u>=far)continue;const P y=q+v*u;const double r=std::hypot(y.x,y.z);if(r>g.R)continue;const double bars=16*2*.0065/(2*M_PI*std::max(.17,r)),hoops=4*2*.0045/(g.R*.75);keep*=1-std::min(.9,(g.bars.empty()?1-(1-.0011/.050)*(1-.0011/.050):1-(1-bars)*(1-hoops))*2/(1+low))*even;}
        }
        if(!cut(4))for(const Bunch& c:bunches)if(passes(c,o,d,far,Sun))for(int w=c.a;w<c.b;++w){double s,u;P m;if(bar(piece[wires[w]],o,d,from,far,Sun,u,s,m))keep*=1-s;}
        return keep;
    }
    // What clear glass mirrors. The engine adds it only where a part of the same craft lies behind the pane; with sky or land behind there was nothing,
    // so a glass dome looked like bare bars. Here: the first pane when nothing of the craft is behind it, and a second pane further on always.
    // The mirrored ray is sent through the craft: outside it shows the sky, from within the cabin it shows the cabin, much darker than the day.
    template<class Give> void mirrors(P o,P d,double from,double far,double pixel,const Give& give)const{
        double start=from;bool mine=false;const auto behind=[&]{Seen whole;whole.t=far*1.0005+.003;return trace(o,d,from,whole,false,pixel);};const bool was=cut(64);if(was)mine=behind();
        for(int k=0;k<3;++k){
            Seen s;s.t=far;if(!trace(o,d,start,s,false,-1,true))return;const double c=std::max(.03,std::abs(s.n.dot(d)));start=s.t+.014/std::max(.12,c);if(k==0){if(!was)mine=behind();if(mine){const double f=.018+.30*std::pow(1-c,3);Layer l;l.t=s.t;l.flat=s.n.dot(d)>0?s.n*-1.:s.n;l.share=f;l.colour={1,1,1};l.rough=.06;l.metal=1;give(l);continue;}}
            const double f=.065+.935*std::pow(1-c,5);const P n=s.n.dot(d)>0?s.n*-1.:s.n,to=(d-n*(2*n.dot(d))).unit(),x=o+d*s.t+n*.006;
            Layer l;l.t=s.t;l.flat=n;l.share=2*f/(1+f)*(k?.35:1);Seen back;back.t=30;                          // two faces of one pane
            if(trace(x,to,1e-3,back)){const Look q=look(back,x+to*back.t,back.t*std::max(pixel,.002));l.colour=q.colour*.25;l.rough=1;l.metal=0;}else{l.colour={1,1,1};l.rough=.05;l.metal=1;}
            give(l);}
    }
    // What lies on a pane: a thin film, dust gathered in the corners, the track of the wiper with its rim, hair lines the way it is wiped.
    bool dirt(P o,P d,double from,double far,double pixel,Layer& l)const{
        Seen s;s.t=far;if(!trace(o,d,from,s,false,-1,true))return false;const Piece& p=piece[s.piece];const P x=o+d*s.t;const double px=s.t*pixel,id=p.id&4095;const P e=s.local;double edge=1e3,low=0,u=e.x,v=e.y;
        if(p.shape==Exact&&p.s.kind==civ::Loft){const double*k=p.s.s;const P h=p.s.h;const double Y=e.y/h.y,half=(k[0]+k[2]*Y)*h.x;edge=std::max(0.,std::min(half-std::abs(e.x),h.y-std::abs(e.y)));low=1-std::clamp((e.y+h.y)/.22,0.,1.);}
        else if(p.shape==RoundBox){edge=std::max(0.,std::min(p.h.x-std::abs(e.x),p.h.y-std::abs(e.y)));}else if(p.shape==Exact)edge=std::max(0.,p.s.h.x-std::hypot(e.x,e.z));else{u=e.z;v=e.x;}
        for(const Mark& m:marks)if(m.kind==8){const P q=m.f.in(x)-m.m;if(std::abs(q.x)<m.h.x&&std::abs(q.y)<m.h.y)edge=std::min(edge,std::max(0.,std::abs(q.z)-m.h.z));}      // a frame lies here: the edge of bent glass
        const auto F=[&](double w){return px<w*.3?1.:1-step(.3,1,px/w);};const double cloud=.5+F(.3)*(noise(u/.21,v/.17,id+61)-.5),fleck=.5+F(.05)*(noise(u/.03,v/.026,id+62)-.5);
        double film=.018+.030*step(.35,.85,cloud),dust=(.50*std::exp(-edge/.026)+.17*std::exp(-edge/.085)*(1+1.6*low))*(.45+1.1*fleck*cloud),hair=0;
        for(const Mark& m:marks)if(m.kind==5){const P q=m.f.in(x);if(std::abs(q.z)>.16)continue;const double r=std::hypot(q.x,q.y),a=std::atan2(q.x,q.y),w=std::max(px,.0015);const double out=std::max({m.h.y-r,r-m.h.x,(std::abs(a)-m.h.z)*r});const double in=1-step(-w,w,out);film*=1-.75*in;dust*=1-.8*in;dust+=.16*std::exp(-std::pow(std::max(0.,out)/.020,2))*step(-.5*w,.5*w,out)*(.6+.8*fleck);
            // Streaks along the way of the rubber, only inside the track.
            film+=in*.030*F(.012)*step(.62,.9,noise(r/.006,a/1.3,id+63));}
        for(int i=0;i<3;++i){const double g=.35+.9*i+.4*hash(id,i,71),c=std::cos(g),q=std::sin(g),A=u*c+v*q,B=v*c-u*q,row=std::floor(B/.055),on=hash(row,std::floor(A/.17),id,72+i);if(on>.30)continue;const double off=std::abs(B/.055-row-.5-(hash(row,id,75+i)-.5)*.7)*.055,len=std::abs(frac(A/.17)-.5);if(len<.36)hair+=covers(off,.00016,std::max(px,1e-5))*.5;}
        l.t=s.t;l.share=std::clamp(film+dust+hair,0.,.75)/std::max(.30,std::abs(s.n.dot(d)))*.9;l.share=std::min(l.share,.80);l.flat=s.n.dot(d)>0?s.n*-1.:s.n;l.colour={.44,.38,.30};l.rough=.95;l.metal=0;return true;
    }
    static double height(const Kind& K,int kind,double u,double v,double id,double px){
        const double row=std::floor(v/K.ch),uu=u/K.cl+(int64_t(row)&1?K.bond:0),du=std::min(frac(uu),1-frac(uu))*K.cl,dv=std::min(frac(v/K.ch),1-frac(v/K.ch))*K.ch,jd=std::min(du,dv);double h=0;
        if(K.joint>0&&px<K.joint*4)h-=K.joint*.8*(1-step(K.joint*.6,K.joint*1.5,jd));
        if(K.rivet>0&&px<.03){const double a=frac((du<dv?v:u)/K.rivet)-.5,b=(jd-.07)/K.rivet;h+=.006*(1-step(.008,.016,std::hypot(a,b)*K.rivet));}
        if(px<.05)h+=K.grain*(kind==10?.006*noise(u/.9,v/.012,id):.010*noise(u/.045,v/.045,id)+.02*noise(u/.21,v/.21,id));
        if(kind==Cord&&px<.004)h+=.0006*std::abs(std::sin(u/.0021))*std::abs(std::sin(v/.0034));
        if(kind==Fabric&&px<.02)h+=.0045*noise(u/.11,v/.028,id+6)+.0012*noise(u/.022,v/.016,id+7);
        if(K.fine)return h;
        if(px<1)h+=(K.metal>0?.004:.003)*hash(std::floor(uu),row,id,6)*step(K.joint,K.joint*3,jd)+(K.metal>0?.010*noise(u/.8,v/.7,id):0);
        return h;
    }
    // One board, slat or rail of wood: a wall of planks has joints, a single piece has none, and its grain runs along it.
    static P half(const Piece& q){return q.shape==RoundBox?q.h:q.s.h;}
    static bool single(const Piece& q){if(q.shape!=RoundBox&&q.shape!=Exact)return false;const P h=half(q);return std::max(std::min(h.x,h.y),std::min(std::max(h.x,h.y),h.z))<.17;}
    static const Kind& oneBoard(){static const Kind k=[]{Kind b=kinds[Wood];b.ch=1e5;b.cl=1e5;b.joint=0;return b;}();return k;}
    // What the surface is made of at a point. px: width of a pixel there in metres (distance x angle), so detail goes by angle.
    Look look(const Seen& s,P world,double px)const{
        const Piece& q=piece[s.piece];const bool board=rules>1&&q.kind==Wood&&single(q);const Kind& K=board?oneBoard():kinds[q.kind];Look o;o.normal=s.n;P c=q.tint;double rough=K.rough,metal=K.metal;
        if(q.kind==Lamp||q.kind==Screen){o.colour=q.kind==Lamp?P{.75,.72,.66}:P{.02,.025,.03};o.tint=q.tint;o.glow=q.glow;o.rough=K.rough;
            if(q.kind==Screen){const double f=1-step(.3,1,px/.006),row=frac(s.local.y/.012)<.5&&hash(std::floor(s.local.x/.009),std::floor(s.local.y/.012),q.id&4095)>.45?1:0;o.glow*=mix(.3,row,f)*.4;}return o;}
        // Chart: u, v in metres and their directions; edge: metres to the nearest edge of the part.
        double u,v,edge=1e3,below=1e3;P U,V;const P p=s.local,n=s.ln;const double ax=std::abs(n.x),ay=std::abs(n.y),az=std::abs(n.z);P bend{};
        const bool rod=q.shape==Exact&&(q.s.kind==civ::Cylinder||q.s.kind==civ::Flare);
        if(rod){const double R=q.s.h.x,rho=std::hypot(p.x,p.z);if(ay<.95){u=std::atan2(p.x,p.z)*R;v=p.y;V={0,1,0};U=V.cross(n).unit();edge=q.s.h.y-std::abs(p.y);bend={0,p.y<0?-1.:1.,0};}else{u=p.x;v=p.z;U={1,0,0};V={0,0,1};edge=R-rho;bend=P{p.x,0,p.z}.unit();}below=edge;}
        else if(q.shape==Hull||q.shape==Shell||q.shape==Rib){const Sec& m=bent[q.bent].s[Bent::N/2];if(az<.9){const double R=.5*(m.w+.5*(m.t+m.b));u=p.z;v=std::atan2(p.y-m.y,p.x-m.x)*R;U={0,0,1};V=U.cross(n).unit();U=n.cross(V);}else{u=p.x;v=p.y;U={1,0,0};V={0,1,0};}}
        else{const bool side=ax>az||ay>.8,flat=ay>.8;u=side?p.z:p.x;v=flat?p.x:p.y;U=side?P{0,0,1}:P{1,0,0};V=flat?P{1,0,0}:P{0,1,0};
            if(q.shape==RoundBox||q.s.kind==civ::Loft){const P h=q.shape==RoundBox?q.h:q.s.h;const P a=q.shape==RoundBox?p:P{p.x,p.y,p.z};const double hu=side?h.z:h.x,hv=flat?h.x:h.y,pu=side?a.z:a.x,pv=flat?a.x:a.y;edge=std::max(0.,std::min(hu-std::abs(pu),hv-std::abs(pv)));below=std::max(0.,hv-pv);
                if(q.s.kind==civ::Loft&&q.shape==Exact){const double*k=q.s.s;const P e{p.x/h.x,p.y/h.y,p.z/h.z};P first,second;double s0=1e30,s1=1e30;const auto plane=[&](P m,double room){const P g{m.x/h.x,m.y/h.y,m.z/h.z};const double l=g.size(),d=(room-m.dot(e))/l;if(d<s0){s1=s0;second=first;s0=d;first=g*(1/l);}else if(d<s1){s1=d;second=g*(1/l);}};
                    plane({0,1,0},1);plane({0,-1,0},1);for(int i:{-1,1}){plane({double(i),-k[2]-k[4]*i,0},k[0]);plane({0,-k[3]-k[5]*i,double(i)},k[1]);for(int j:{-1,1})plane({double(i),-k[2]-k[3]+k[7]-k[4]*i-k[5]*j,double(j)},k[0]+k[1]-k[6]);}edge=std::max(0.,s1);bend=second;}}}
        if(board){bool turn=rod;if(!rod){const P h=half(q);turn=(ay>.8?h.x:h.y)>((ax>az||ay>.8)?h.z:h.x);}if(turn){std::swap(u,v);std::swap(U,V);}}
        const double id=q.id&4095;const auto F=[&](double w){return px<w*.3?1.:1-step(.3,1,px/w);};
        const Kind& k=K;const double grow=age*1;const double row=std::floor(v/k.ch),uu=u/k.cl+(int64_t(row)&1?k.bond:0),col=std::floor(uu);double t=1;
        for(const auto& [m,a]:{std::pair{1.,.09},std::pair{5.,.07},std::pair{23.,.07}}){const double f=F(std::min(k.cl,k.ch*2)*m);if(f>0)t+=f*a*2*(hash(col/m,row/m,id,m)-.5);}
        const double cloud=noise(u/1.6,v/1.3,id+1)*.45*F(1.6)+noise(u/.35,v/.3,id+2)*.35*F(.35)+noise(u/.07,v/.06,id+3)*.2*F(.07)+.5*(1-.45*F(1.6)-.35*F(.35)-.2*F(.07));
        const double soft=k.fine?.16:(k.rivet>0||q.kind==5||q.kind==12||q.kind==13)?.30:.68;c=mix(c,k.old,grow*soft*step(.42,.78,cloud));
        const double g=k.grain;t+=g*(F(.045)*(noise(u/(q.kind==10?.9:.02),v/.02,id)-.5)+F(.3)*.8*(noise(u/(q.kind==10?2:.14),v/.14,id+3)-.5))*2+std::max(.05,g*.5)*F(.007)*(noise(u/.004,v/.004,id+20)-.5)*2;
        if(q.kind==Laminate)t+=F(.014)*.36*(hash(std::floor(u/.014),id,90)-.5)+F(.004)*.34*(noise(u/.0022,v/.35,id+31)-.5);
        if(k.rivet>0||q.kind==13)for(const auto& [w,l]:{std::pair{.31,.0011},std::pair{.83,.0018}}){const double i=std::floor(u/w),j=std::floor(v/(w*.7)),m=hash(i,j,id,51);if(m<.45*grow){const double a=(frac(u/w)-.5)*w,b=(frac(v/(w*.7))-.5)*w*.7,e=std::abs(b-(hash(i,j,id,52)-.5)*1.6*a-a*a*(hash(i,j,id,53)-.5)*3),x=(1-step(l*.4,l,e))*(1-step(w*.25,w*.36,std::abs(a)))*F(l*3);c=mix(c,k.bare,.6*x);rough=mix(rough,.3,x);}}
        if(k.joint>0){const double du=std::min(frac(uu),1-frac(uu))*k.cl,dv=std::min(frac(v/k.ch),1-frac(v/k.ch))*k.ch,jd=std::min(du,dv),f=F(k.joint*3),share=1-(1-2.2*k.joint/k.cl)*(1-2.2*k.joint/k.ch);t*=1-.62*mix(share,1-step(k.joint*.7,k.joint*1.5,jd),f);}
        const double chip=(k.fine?(1-step(0,.0008+.004*noise(u/.02,v/.02,id+4),edge))*F(.006)*(k.metal>0?.9:1.6):(1-step(0,.004+.05*std::pow(noise(u/.13,v/.13,id+4),2),edge))*F(.06))*grow;c=mix(c,k.bare,std::min(1.,.75*chip));if(k.metal>0)rough=mix(rough,.3,chip);
        if(s.n.y<.6&&!k.fine){const double w=noise(u/.16,v/9,id+5)*.55*F(.32)+.225*F(.32)+.5*(1-F(.32));c=mix(c,k.run,grow*.5*step(.46,.76,w)*std::exp(-below/1.5));}
        c=c*std::max(.25,t);
        // Signs and borders: brushed on, so their edges waver and they have worn thin.
        for(const Mark& r:marks){if(r.kind==5||r.kind==8||k.fine&&r.kind!=6)continue;const P e=r.f.in(world)-r.m;const double more=r.kind==7&&!cut(2097152)?px*.5:0;if(std::abs(e.x)>r.h.x+more||std::abs(e.y)>r.h.y+more||std::abs(e.z)>r.h.z)continue;
            // painted lines by their share of the pixel, once they are only a few pixels wide
            double afar=0,held=0;if(more>0){const double a=std::max(1e-4,r.h.x-.006),b=std::max(1e-4,r.h.y-.006);afar=step(.25,.5,px/std::min(a,b));if(afar>0)held=covers(e.x,a,px)*covers(e.y,b,px);if(std::abs(e.x)>r.h.x||std::abs(e.y)>r.h.y){if(afar*held>0)c=mix(c,r.c,.92*afar*held);continue;}}
            const double waver=(noise(e.x/.013,e.y/.013,r.kind+7)-.5)*.005,x=e.x+waver,y=e.y+waver;double d=-1;                    // d: metres inside the paint
            if(r.kind==6){const double rad=std::hypot(e.x/r.h.x,e.y/r.h.y),spots=noise(e.x/.045,e.y/.06,23)*.6+noise(e.x/.013,e.y/.015,24)*.4,a=(1-step(.25,1,rad+.55*(spots-.5)))*.78*grow/std::max(.4,age);c=mix(c,r.c,std::min(.85,a));rough=mix(rough,.9,.6*a);continue;}
            if(r.kind==7)d=std::min(r.h.x-std::abs(x),r.h.y-std::abs(y))-.006;
            else if(r.kind>=1000&&rules>1){                                      // number in the makers' script: base six, highest digit on the reader's left, all on one ground beam; strokes and spacing from civ/worlds/n2/script.hpp
                int digit[8],many=0;for(int n=r.kind-1000;(n>0||!many)&&many<8;n/=6)digit[many++]=n%6;const double all=.5*many,H=std::min(r.h.y*1.72,r.h.x*2/all),X=x/H+all/2,Y=y/H+.46,w=.0375,gap=.04;      // units: height of a digit; gap: bridges of the stencil
                const auto bar=[&](double x0,double x1,double y0,double y1){d=std::max(d,H*std::min({X-x0,x1-X,Y-y0,y1-Y}));};bar(0,all,-w,w);
                const int i=int(std::floor(X/.5));if(i>=0&&i<many){const int q=digit[many-1-i];const double p=.10+.5*i,low=w+gap;
                    if(q==0){bar(p-w,p+w,low,.55-w-gap);bar(p+.28-w,p+.28+w,low,.55-w-gap);bar(p-.05,p+.33,.55-w,.55+w);}
                    else{bar(p-w,p+w,low,1);for(int j=0;j<q;++j)bar(p+w+gap,p+.29,.94-.17*j-w,.94-.17*j+w);}}}
            else if(r.kind>=1000){                                              // stencilled figures, three or four
                const int n=r.kind-1000,many=n>999?4:3;const double wide=r.h.x*2/many,i=std::floor((x+r.h.x)/wide),X=(frac((x+r.h.x)/wide)-.5)*wide,H=r.h.y*.86,B=std::min(wide*.32,H*.62),s=H*.115;if(i>=0&&i<many){static constexpr int on[10]={0x77,0x24,0x5D,0x6D,0x2E,0x6B,0x7B,0x25,0x7F,0x6F};const int back=many-1-int(i),q=on[(back==3?n/1000:back==2?n/100:back==1?n/10:n)%10];
                    const auto flat=[&](double Y){d=std::max(d,std::min(s-std::abs(y-Y),B-s*.4-std::abs(X)));};const auto tall=[&](double Z,double Y){d=std::max(d,std::min(s-std::abs(X-Z),H*.5-s*.55-std::abs(y-Y)));};const double T=H-s,E=B;if(q&1)flat(T);if(q&2)tall(-E,T/2);if(q&4)tall(E,T/2);if(q&8)flat(0);if(q&16)tall(-E,-T/2);if(q&32)tall(E,-T/2);if(q&64)flat(-T);}}
            else if(r.kind==1){const double tooth=std::abs(frac(x/.095)*2-1),Y=(y+r.h.y)/(2*r.h.y);d=std::max((tooth-1.25*Y)*.04,.004-std::abs(y-r.h.y*.86));}
            else if(r.kind==2){const double z=r.h.y,l=y>-z*.1?std::hypot(x,y+z*.1):std::abs(x);if(y>-z*.86)for(double R:{.86,.55})d=std::max(d,z*.095-std::abs(l-z*R));d=std::max(d,z*.17-std::hypot(x,y+z*.1));d=std::max(d,z*.06-std::abs(y+z*.86));}
            else{const double w=.0165,i=std::floor((e.x+r.h.x)/w);if(i<14&&int(i)%6!=5)d=.0042-std::abs(frac((x+r.h.x)/w)-.5)*w-(std::abs(y+(hash(i,3)-.5)*.012)>r.h.y*.72?1:0);if(int((e.x+r.h.x)/w)<5)d=std::max(d,.0036-std::abs(y-(e.x+r.h.x-.04)*.55));}
            const double lay=r.kind>=7?step(-std::max(.0012,px*.5),std::max(.0012,px*.5),d)*(1-.8*grow*step(.66,.86,noise(e.x/.05,e.y/.04,r.kind+5))*F(.05)):step(-std::max(.0012,px*.5),std::max(.0012,px*.5),d)*(.55+.45*step(.25,.6,noise(e.x/.03,e.y/.03,r.kind+3)))*(1-.75*grow*step(.55,.8,noise(e.x/.07,e.y/.05,r.kind+5)));c=mix(c,r.c,.92*(afar>0?mix(lay,held*(1-.8*grow*step(.66,.86,noise(e.x/.05,e.y/.04,r.kind+5))*F(.05)),afar):lay));}
        // The sun bleaches what faces it, dust and splashes climb from below.
        if(!k.fine&&q.kind!=Glass){const double A=noise(world.x/.5+world.z/.7,world.y/.4,id+14);c=mix(c,c*.88+P{.085,.075,.060},grow*.8*step(.15,.95,s.n.y)*(.35+.65*A));
            const double low=step(1.0,.18,world.y+(A-.5)*.45)*(s.n.y>.5?.5:s.n.y<-.5?.30:1);c=mix(c,P{.23,.165,.105},grow*.55*low);rough=mix(rough,.92,.7*low);}
        // Dirt of the place it flies in.
        const double A=noise(u/2.6,v/2,id+9)*F(2.6)+.5*(1-F(2.6)),fine=noise(u/.11,v/.13,id+10)*F(.2)+.5*(1-F(.2));const auto lay=[&](P d,double x,double r){x=std::clamp(x,0.,.92);c=mix(c,d,x);rough=mix(rough,r,x);metal*=1-x;};
        const double out_=s.pane?0:1;if(flies=="salt")lay({.76,.76,.72},out_*grow*.40*step(.36,.92,A*.75+fine*.25)*(.35+.65*std::exp(-below/2.2)),.95);
        if(flies=="dust")lay({.47,.34,.20},out_*grow*(s.n.y>.5?.7*step(.12,.6,A):.26*step(.25,.9,A*.8+fine*.2)),1);
        if(flies=="ice")lay({.80,.87,.93},out_*grow*(s.n.y>.4?.8:.2)*step(.30,.80,A*.75+fine*.25),.3);
        if(flies=="soot")lay({.045,.04,.037},out_*grow*.45*step(.35,.8,A),.97);
        // Ash of the same air: it lies on what faces up, runs down from upper edges in thin tails, and is thickest near the ground. world: point in the craft's axes, y over the ground.
        if(rules>1&&flies=="soot"){const double up=step(.30,.75,s.n.y),wall=1-step(.35,.75,std::abs(s.n.y)),tail=noise(u/.055,v/1.3,id+21)*F(.055)+.5*(1-F(.055)),low=std::exp(-std::max(0.,world.y)/1.1);
            lay({.150,.140,.130},out_*std::min(1.,grow*1.6)*(.78*up*step(.05,.50,A*.7+fine*.3)+wall*(.60*step(.42,.80,tail)*std::exp(-below/.75)+.45*low*step(.15,.7,A*.6+fine*.4))),1);}
        // Worn places: lines the way things slide.
        if(px<.12&&q.kind!=Rubber&&q.kind!=Cord&&q.kind!=Fabric)for(const Rub& r:rubs){const P e=r.f.in(world)-r.m;const double w=std::max({std::abs(e.x)/r.h.x,std::abs(e.y)/r.h.y,std::abs(e.z)/r.h.z});if(w>1.15)continue;
            const double l=r.way==0?e.x:r.way==1?e.y:e.z,x=(r.way==0?e.y:e.x)+(r.way==2?e.y:e.z)*.7,f=F(.004)*(noise(x/.0022,l/.22,3)-.5)+F(.02)*.8*(noise(x/.012,l/.5,5)-.5),spots=F(.2)*(noise(x/.11,l/.35,9)-.5),a=r.k*(1-step(.75,1.15,w+.35*spots))*step(-.22,.42,f+spots*.9),deep=a*step(.30,.62,f+.35);
            const P bare=q.kind==Laminate?P{.50,.35,.20}:k.metal>0?P{.50,.485,.46}:c*1.45+P{.03,.03,.03};c=mix(mix(c,c*.72,.35*a),bare,std::min(.9,.35*a+.6*deep));rough=mix(rough,std::max(.22,rough-.2),deep);}
        // Fine slopes: grain and joints; and the round of an edge too small to be its own surface.
        P m=n;if(px<.05){const double e=std::max(.0015,px),h0=height(k,q.kind,u,v,id,px),a=std::clamp((height(k,q.kind,u+e,v,id,px)-h0)/e,-.6,.6),b=std::clamp((height(k,q.kind,u,v+e,id,px)-h0)/e,-.6,.6);m=(m-U*a-V*b).unit();}
        const double lip=q.kind==Rubber?.003:.0018,rim=std::max(lip,px);if(bend.size()>.5&&edge<rim)m=(m+bend*(.9*(1-edge/rim)*lip/rim)).unit();
        o.normal=q.shape==Exact?q.s.u*m.x+q.s.v*m.y+q.s.w*m.z:q.f.out(m);o.normal=o.normal.unit();if(rules>1&&metal>.2)rough=std::max(rough,.31);      // below .30 the engine mirrors with one sharp ray, above with the mean: dust on bronze straddled that line and made dots that flicker
        o.colour=c;o.rough=std::clamp(rough,.08,1.);o.metal=metal;return o;
    }
    static Craft load(const std::string& file){std::ifstream in(file);if(!in)throw std::runtime_error("no craft "+file);return read(in,file);}
    static Craft read(std::istream& in,const std::string& file){
        Craft c;std::string line,word;std::vector<std::pair<int,int>> held;std::getline(in,line);int want=0;{std::istringstream q(line);int version=0;std::string seed;q>>word>>version>>c.people>>seed>>word>>c.age>>word>>c.flies>>word>>want;if(!q||version!=1)throw std::runtime_error("not a craft: "+file);if(q>>word&&word=="rules")q>>c.rules;}
        const auto P3=[](std::istringstream& q){P p;q>>p.x>>p.y>>p.z;return p;};const auto axes=[&](std::istringstream& q){Frame f;f.b=P3(q);f.x=P3(q).unit();f.y=P3(q).unit();f.z=P3(q).unit();return f;};
        while(std::getline(in,line)){if(line.empty())continue;std::istringstream q(line);q>>word;if(word=="mark"){Mark r;r.f=axes(q);r.m=P3(q);r.h=P3(q);q>>r.kind;r.c=P3(q);if(!q)throw std::runtime_error("bad line "+line);c.marks.push_back(r);continue;}
            if(word=="crew"){Post r;r.at=P3(q);q>>r.seat>>r.back>>r.rest>>r.feet;for(auto* l:{&r.plus,&r.minus})q>>l->side>>l->up>>l->ahead>>l->r;if(!q)throw std::runtime_error("bad line "+line);c.crew.push_back(r);continue;}
            if(word=="rub"){Rub r;r.f=axes(q);r.m=P3(q);r.h=P3(q);q>>r.way>>r.k;if(!q)throw std::runtime_error("bad line "+line);c.rubs.push_back(r);continue;}
            Piece p;q>>p.kind;p.tint=P3(q);q>>p.glow>>p.id;if(p.kind<0||p.kind>=count)throw std::runtime_error("bad matter");
            if(word=="disc"){Disc g;g.f=axes(q);q>>g.n>>g.turn>>g.R>>g.H;for(auto& s:g.at)for(double& x:s)q>>x;if(!q)throw std::runtime_error("bad line "+line);g.kind=p.kind;g.tint=p.tint;g.id=p.id;c.discs.push_back(g);--want;continue;}
            const auto around=[&](const Frame& f,P m,P h){p.mid=f.b+f.out(m);p.reach={std::abs(f.x.x)*h.x+std::abs(f.y.x)*h.y+std::abs(f.z.x)*h.z,std::abs(f.x.y)*h.x+std::abs(f.y.y)*h.y+std::abs(f.z.y)*h.z,std::abs(f.x.z)*h.x+std::abs(f.y.z)*h.y+std::abs(f.z.z)*h.z};};
            if(word=="box"){p.shape=RoundBox;p.f=axes(q);p.h=P3(q);q>>p.r;around(p.f,{},p.h);}
            else if(word=="rod"){const P a=P3(q),b=P3(q);double r=0,e=0;q>>r>>e;const double R=std::max({r,e,1e-5}),l=(b-a).size();if(l<1e-6)continue;Solid& s=p.s;s.c=(a+b)*.5;s.v=(b-a)*(1/l);s.u=(std::abs(s.v.y)<.9?P{0,1,0}:P{1,0,0}).cross(s.v).unit();s.w=s.u.cross(s.v);s.h={R,l/2,R};
                if(std::abs(r-e)<1e-9)s.kind=civ::Cylinder;else{s.kind=civ::Flare;const double m=(r+e)/(2*R),d=(e-r)/(2*R);s.s[0]=s.s[1]=1;s.s[2]=2*m*d;s.s[3]=-d*d;s.s[6]=m*m;}p.mid=s.c;p.reach=s.reach();}
            else if(word=="egg"){const Frame f=axes(q);Solid& s=p.s;s.kind=civ::Oval;s.c=f.b;s.u=f.x;s.v=f.y;s.w=f.z;s.h=P3(q);p.mid=s.c;p.reach=s.reach();}
            else if(word=="loft"){const Frame f=axes(q);double e[6],g[6];for(double& x:e)q>>x;for(double& x:g)q>>x;const double X=std::max(e[3],g[3])+.5*std::abs(g[1]-e[1]),Z=std::max(e[4],g[4])+.5*std::abs(g[2]-e[2]);Solid& s=p.s;s.kind=civ::Loft;s.u=f.x;s.v=f.z;s.w=f.y;s.h={X,.5*(g[0]-e[0]),Z};s.c=f.b+f.out({.5*(e[1]+g[1]),.5*(e[2]+g[2]),.5*(e[0]+g[0])});
                const double l=e[5]*std::min(e[3]/X,e[4]/Z),r=g[5]*std::min(g[3]/X,g[4]/Z);s.s[0]=.5*(g[3]+e[3])/X;s.s[1]=.5*(g[4]+e[4])/Z;s.s[2]=.5*(g[3]-e[3])/X;s.s[3]=.5*(g[4]-e[4])/Z;s.s[4]=.5*(g[1]-e[1])/X;s.s[5]=.5*(g[2]-e[2])/Z;s.s[6]=.5*(l+r);s.s[7]=.5*(r-l);p.mid=s.c;p.reach=s.reach();}
            else if(word=="hull"||word=="shell"||word=="rib"){p.f=axes(q);Bent b;std::vector<std::array<double,7>> ring;const auto read=[&]{std::array<double,7> r{};for(double& x:r)q>>x;ring.push_back(r);};
                if(word=="hull"){int n=0;q>>b.half>>b.wall>>b.floor>>n;for(int i=0;i<n;++i)read();p.shape=Hull;}
                else if(word=="shell"){q>>b.half>>b.wall>>b.z0>>b.z1;read();b.grow=b.wall;b.open=true;p.shape=Shell;}
                else{q>>b.half>>b.r;read();p.shape=Rib;b.z0=ring[0][0]-b.r;b.z1=ring[0][0]+b.r;p.f.b=p.f.b+p.f.z*ring[0][0];b.z0=-b.r;b.z1=b.r;}
                if(!q)throw std::runtime_error("bad line "+line);
                if(p.shape!=Hull)b.s.fill({ring[0][1],ring[0][2],ring[0][3],ring[0][4],ring[0][5],ring[0][6]});
                else{                                                         // the generator's curve through the rings, set out evenly along z
                    std::vector<std::array<double,7>> fine;const int n=int(ring.size());for(int i=0;i+1<n;++i)for(int j=0;j<64;++j){const double t=j/64.;std::array<double,7> r{};for(int k=0;k<7;++k){const double A=ring[std::max(0,i-1)][k],B=ring[i][k],C=ring[i+1][k],D=ring[std::min(n-1,i+2)][k],x=.5*(2*B+(C-A)*t+(2*A-5*B+4*C-D)*t*t+(3*B-A-3*C+D)*t*t*t);r[k]=k>2&&k<6?std::max(.004,x):x;}fine.push_back(r);}fine.push_back(ring[n-1]);
                    b.z0=fine.front()[0];b.z1=fine.back()[0];size_t at=0;for(int i=0;i<=Bent::N;++i){const double z=b.z0+(b.z1-b.z0)*i/Bent::N;while(at+2<fine.size()&&fine[at+1][0]<z)++at;const auto&A=fine[at],&B=fine[at+1];const double t=std::clamp((z-A[0])/std::max(1e-12,B[0]-A[0]),0.,1.);const auto f=[&](int k){return mix(A[k],B[k],t);};b.s[i]={f(1),f(2),f(3),f(4),f(5),f(6)};}
                }
                for(Sec& s:b.s){if(b.half>0)s.b=s.t;if(b.half<0)s.t=s.b;}                 // half bodies: the same radius on the side cut away, so the step length holds there too
                double x0=1e30,x1=-1e30,y0=1e30,y1=-1e30;for(const Sec& s:b.s){const double g=b.grow+(p.shape==Rib?b.r:0);x0=std::min(x0,s.x-s.w-g);x1=std::max(x1,s.x+s.w+g);y0=std::min(y0,b.half>0?s.y:s.y-s.b-g);y1=std::max(y1,b.half<0?s.y:s.y+s.t+g);}
                const double slack=p.shape==Hull?.003:1e-6;p.h={(x0+x1)/2,(y0+y1)/2,(b.z0+b.z1)/2};p.s.h={(x1-x0)/2+slack,(y1-y0)/2+slack,(b.z1-b.z0)/2};around(p.f,p.h,p.s.h);p.bent=int(c.bent.size());c.bent.add(std::move(b),p.shape==Hull);}
            else throw std::runtime_error("unknown solid "+word);
            if(!q)throw std::runtime_error("bad line "+line);
            if(q>>word&&word=="thin"){q>>p.thin;p.girth=p.shape==Rib?c.bent[p.bent].r:std::max(p.s.h.x,p.s.h.z);const int me=int(c.piece.size());if(p.thin<0)c.wires.push_back(me);else held.push_back({p.thin,me});}
            if(filament(p))c.hairs.push_back(int(c.piece.size()));
            else if(p.glow>0.)c.glowing.push_back(int(c.piece.size()));
            c.piece.push_back(p);}
        if(int(c.piece.size())!=want)throw std::runtime_error("solids missing in "+file);
        // Rotors that stand still have no disc: their cage bars count as single wires.
        for(auto [g,i]:held){if(g>=1&&g<=int(c.discs.size()))c.discs[g-1].bars.push_back(i);else c.wires.push_back(i);}
        for(size_t i=0;i<c.piece.size();++i)c.order.push_back(int(i));c.node.reserve(c.piece.size()*2);c.build(0,int(c.piece.size()));
        const int all=int(c.order.size());for(int i=0;i<all;++i)if(c.piece[i].kind==Glass)c.order.push_back(i);if(int(c.order.size())>all)c.panesAt=c.build(all,int(c.order.size()));
        c.wideAt=c.widen(0);if(c.panesAt>=0)c.widePanesAt=c.widen(c.panesAt);
        if(!c.hairs.empty()){
            const int start=int(c.order.size());
            c.order.insert(c.order.end(),c.hairs.begin(),c.hairs.end());
            c.wideHair=c.widen(c.build(start,int(c.order.size())));
        }
        c.wide.shrink_to_fit();
        for(int a=0;a<int(c.wires.size());a+=8){const int b=std::min(a+8,int(c.wires.size()));P lo{1e30,1e30,1e30},hi{-1e30,-1e30,-1e30};for(int i=a;i<b;++i){const Piece& p=c.piece[c.wires[i]];const double g=p.girth;lo={std::min(lo.x,p.mid.x-p.reach.x-g),std::min(lo.y,p.mid.y-p.reach.y-g),std::min(lo.z,p.mid.z-p.reach.z-g)};hi={std::max(hi.x,p.mid.x+p.reach.x+g),std::max(hi.y,p.mid.y+p.reach.y+g),std::max(hi.z,p.mid.z+p.reach.z+g)};}c.bunches.push_back({(lo+hi)*.5,(hi-lo)*.5,a,b});}
        c.piece.shrink_to_fit();c.order.shrink_to_fit();c.node.shrink_to_fit();c.bent.of.shrink_to_fit();c.marks.shrink_to_fit();c.rubs.shrink_to_fit();c.wires.shrink_to_fit();c.glowing.shrink_to_fit();c.hairs.shrink_to_fit();return c;
    }
};
}
