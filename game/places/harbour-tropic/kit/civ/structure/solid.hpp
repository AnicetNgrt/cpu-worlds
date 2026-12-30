#pragma once
// Exact solids for structures. The first five kinds are those of the game's
// render/habitat-geometry.hpp with the same eight shape numbers. The last three
// are new and hollow: a convex body less one or two convex voids. Every kind lies in
// its own box (centre c, unit axes u v w, half sizes h), so the search tree
// needs nothing new, and the record stays as large as it is.
#include <algorithm>
#include <cmath>
#include <vector>
#ifdef __AVX2__
#include <immintrin.h>
#define CIV_FOUR
#endif
namespace civ {
struct P {
    double x=0,y=0,z=0;
    P operator+(P b)const{return {x+b.x,y+b.y,z+b.z};}
    P operator-(P b)const{return {x-b.x,y-b.y,z-b.z};}
    P operator*(double k)const{return {x*k,y*k,z*k};}
    double dot(P b)const{return x*b.x+y*b.y+z*b.z;}
    P cross(P b)const{return {y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x};}
    double size()const{return std::sqrt(dot(*this));}
    P unit()const{return *this*(1./std::max(1e-18,size()));}
};
enum Kind {
    Box,Cylinder,Oval,Loft,Curve,           // as in the game; cylinder and curve run along v
    Arch,                                   // box, within an outer ellipse if s[6]>0, less an inner ellipse; both run along w
    Groin,                                  // box less a barrel along w and a barrel along u
    Shell,                                  // box within an outer ellipsoid less an inner one
    Flare                                   // box within Curve's formula with s[3]<0: thin below, opening out above, square or round on top
    ,Limb=20                             // sea: as Tube, but thinner towards one end: radius s[6] at the start, s[7] at the end
    ,Tube=9                                   // round bar along a parabola in the plane u v: ends s[0..1], s[4..5], control point s[2..3], radius s[6], all in metres from c
};
// Arch without an outer ellipse (s[6]=0): s[4]>0 makes the void pointed, the common part of two ellipses that far
// left and right of s[0]. s[5]>0 makes it parabolic: half width s[2] at height s[1], top s[3] above that.
struct Solid {
    P c,u,v,w,h;int kind=Box,mat=0;double s[8]{};
    P reach()const{
        return {std::abs(u.x)*h.x+std::abs(v.x)*h.y+std::abs(w.x)*h.z,std::abs(u.y)*h.x+std::abs(v.y)*h.y+std::abs(w.y)*h.z,
                std::abs(u.z)*h.x+std::abs(v.z)*h.y+std::abs(w.z)*h.z};
    }
};
// Nearest point of the parabola (quadratic Bezier curve) k to x, y: its parameter. Exact, by the cubic of the closest point.
inline double nearest(const double* k,double x,double y){
    const double ax=k[2]-k[0],ay=k[3]-k[1],bx=k[4]-2*k[2]+k[0],by=k[5]-2*k[3]+k[1],dx=k[0]-x,dy=k[1]-y,bb=bx*bx+by*by;const auto far=[&](double t){const double X=dx+t*(2*ax+t*bx),Y=dy+t*(2*ay+t*by);return X*X+Y*Y;};
    if(bb<1e-14*(ax*ax+ay*ay)){return std::clamp(-(ax*dx+ay*dy)/(2*(ax*ax+ay*ay)),0.,1.);}
    const double a=(ax*bx+ay*by)/bb,b=(2*(ax*ax+ay*ay)+dx*bx+dy*by)/(3*bb),c=(dx*ax+dy*ay)/bb,p=b-a*a,q=a*(2*a*a-3*b)+c,D=q*q+4*p*p*p;
    if(D>=0){const double h=std::sqrt(D),e=std::cbrt((h-q)/2),f=std::cbrt((-h-q)/2);return std::clamp(e+f-a,0.,1.);}
    const double z=std::sqrt(-p),v=std::acos(std::clamp(q/(2*p*z),-1.,1.))/3,m=std::cos(v),n=std::sin(v)*1.7320508075688772,t0=std::clamp((m+m)*z-a,0.,1.),t1=std::clamp((-n-m)*z-a,0.,1.);return far(t0)<far(t1)?t0:t1;
}
struct Hit {double t=1e30;P n;int id=-1;};
struct Span {
    double a=-1e30,b=1e30;P n;              // from, to, outward normal at the start in the unit box
    bool ok()const{return b>a;}
    void plane(P m,double room,P p,P d){       // m.q <= room
        const double v=m.dot(d),r=room-m.dot(p);
        if(std::abs(v)<1e-15){if(r<0)b=-1e30,a=1e30;return;}
        const double t=r/v;
        if(v<0){if(t>a)a=t,n=m;}else b=std::min(b,t);
    }
};
// Interval inside an ellipse or ellipsoid. A radius of zero leaves that axis out.
struct Quad {
    P m,q;                                  // centre, 1/r^2
    Quad(P centre,P r):m(centre),q{r.x>0?1/(r.x*r.x):0,r.y>0?1/(r.y*r.y):0,r.z>0?1/(r.z*r.z):0}{}
    P grad(P p)const{return {(p.x-m.x)*q.x,(p.y-m.y)*q.y,(p.z-m.z)*q.z};}
    bool span(P p,P d,double& a,double& b)const{
        const P e=p-m;const double A=d.x*d.x*q.x+d.y*d.y*q.y+d.z*d.z*q.z,B=d.x*e.x*q.x+d.y*e.y*q.y+d.z*e.z*q.z;
        if(A<1e-28){if(e.x*e.x*q.x+e.y*e.y*q.y+e.z*e.z*q.z>=1)return false;a=-1e30;b=1e30;return true;}
        const double mid=-B/A;const P o=e+d*mid;                      // stable: measured at the closest point
        const double left=1-(o.x*o.x*q.x+o.y*o.y*q.y+o.z*o.z*q.z);
        if(left<=0)return false;
        const double half=std::sqrt(left/A);a=mid-half;b=mid+half;return true;
    }
};
inline void slabs(Span& s,P p,P d){
    s.plane({1,0,0},1,p,d);s.plane({-1,0,0},1,p,d);s.plane({0,1,0},1,p,d);s.plane({0,-1,0},1,p,d);s.plane({0,0,1},1,p,d);s.plane({0,0,-1},1,p,d);
}
#ifdef CIV_FOUR
// Four numbers at once. Same operations in the same order as the plain lines, so the same bits; the fourth lane is never read.
namespace four {
inline __m256d three(const P& p,double fourth){return _mm256_blend_pd(_mm256_permute4x64_pd(_mm256_loadu_pd(&p.x-1),0x39),_mm256_set1_pd(fourth),8);}      // needs a number of the same record before p
// (a.u, a.v, a.w) for three axes that lie one after another, with something of the same record behind them
struct Axes {__m256d x,y,z;explicit Axes(const P& u){const double* k=&u.x;const __m256d a=_mm256_loadu_pd(k),b=_mm256_loadu_pd(k+3),c=_mm256_loadu_pd(k+6);const __m256d ab0=_mm256_unpacklo_pd(a,b),ab1=_mm256_unpackhi_pd(a,b),ab2=_mm256_permute2f128_pd(a,b,0x31);
        x=_mm256_insertf128_pd(ab0,_mm256_castpd256_pd128(c),1);y=_mm256_permute2f128_pd(ab1,_mm256_permute_pd(c,5),0x20);z=_mm256_permute2f128_pd(_mm256_unpacklo_pd(ab2,_mm256_permute2f128_pd(b,b,0x31)),c,0x30);}
    __m256d of(const P& a)const{return _mm256_add_pd(_mm256_add_pd(_mm256_mul_pd(_mm256_set1_pd(a.x),x),_mm256_mul_pd(_mm256_set1_pd(a.y),y)),_mm256_mul_pd(_mm256_set1_pd(a.z),z));}};
}
// A plain box: the general lines below, written out for its six planes.
inline bool meetBox(const Solid& q,const P& o,const P& dir,double from,double to,double& t,P& normal){
    const four::Axes A(q.u);const __m256d h=four::three(q.h,1),p=_mm256_div_pd(A.of(o-q.c),h),d=_mm256_div_pd(A.of(dir),h),one=_mm256_set1_pd(1),none=_mm256_setzero_pd(),minus=_mm256_set1_pd(-0.);
    const __m256d r=_mm256_sub_pd(one,p),l=_mm256_add_pd(one,p),flat=_mm256_cmp_pd(_mm256_andnot_pd(minus,d),_mm256_set1_pd(1e-15),_CMP_LT_OQ);
    if(_mm256_movemask_pd(_mm256_and_pd(flat,_mm256_or_pd(_mm256_cmp_pd(r,none,_CMP_LT_OQ),_mm256_cmp_pd(l,none,_CMP_LT_OQ))))&7)return false;
    const __m256d x=_mm256_div_pd(r,d),y=_mm256_div_pd(l,_mm256_xor_pd(d,minus)),in=_mm256_blendv_pd(_mm256_blendv_pd(y,x,d),_mm256_set1_pd(-1e30),flat),out=_mm256_blendv_pd(_mm256_blendv_pd(x,y,d),_mm256_set1_pd(1e30),flat);
    alignas(32) double i[4],e[4];_mm256_store_pd(i,in);_mm256_store_pd(e,out);double a=-1e30;int k=-1;for(int j=0;j<3;++j)if(i[j]>a){a=i[j];k=j;}const double b=std::min(std::min(e[0],e[1]),std::min(e[2],1e30));
    if(!(b>a)||b<=from||a>=to||!(a>from)||k<0)return false;
    alignas(32) double w[4];_mm256_store_pd(w,d);P n;const double s=w[k]<0?1:-1;(k==0?n.x:k==1?n.y:n.z)=s;t=a;normal=(q.u*(n.x/q.h.x)+q.v*(n.y/q.h.y)+q.w*(n.z/q.h.z)).unit();return true;
}
#endif
// First entry into the solid after `from`. A ray that starts inside solid matter finds nothing.
inline bool meet(const Solid& q,P o,P dir,double from,double to,double& t,P& normal){
#ifdef CIV_FOUR
    if(q.kind==Box)return meetBox(q,o,dir,from,to,t,normal);
#endif
    const P e=o-q.c,p{e.dot(q.u)/q.h.x,e.dot(q.v)/q.h.y,e.dot(q.w)/q.h.z},d{dir.dot(q.u)/q.h.x,dir.dot(q.v)/q.h.y,dir.dot(q.w)/q.h.z};
    const double* k=q.s;Span s;
    if(q.kind==Limb){                                             // steps by the distance to the bar, shortened for its taper
        slabs(s,p,d);if(!s.ok()||s.b<=from||s.a>=to)return false;const P g{dir.dot(q.u),dir.dot(q.v),dir.dot(q.w)},f{e.dot(q.u),e.dot(q.v),e.dot(q.w)};const double len=g.size(),end=std::min(s.b,to),R=std::max(k[6],k[7]),L=std::hypot(k[4]-k[0],k[5]-k[1]),slope=std::abs(k[7]-k[6])/std::max(1e-9,L),safe=1/std::sqrt(1+4*slope*slope);double at=std::max(s.a,from);
        for(int i=0;i<128&&at<=end;++i){const P x=f+g*at;const double v=nearest(k,x.x,x.y),w=1-v,X=x.x-(w*w*k[0]+2*w*v*k[2]+v*v*k[4]),Y=x.y-(w*w*k[1]+2*w*v*k[3]+v*v*k[5]),r=std::sqrt(X*X+Y*Y+x.z*x.z),gap=r-(k[6]+(k[7]-k[6])*v);
            if(gap<R*2e-5+1e-4){const P m=P{X,Y,x.z}*(1/std::max(1e-9,r));if(m.dot(g)>=0){if(gap<-R*.01)return false;at+=R*1e-3/len;continue;}if(at<=from)return false;t=at;normal=(q.u*m.x+q.v*m.y+q.w*m.z).unit();return true;}
            at+=std::max(gap*safe,1e-4)/len;}
        return false;
    }
    if(q.kind==Tube){                                             // step along by the distance to the bar; the distance is exact, so nothing is jumped over
        slabs(s,p,d);if(!s.ok()||s.b<=from||s.a>=to)return false;const P g{dir.dot(q.u),dir.dot(q.v),dir.dot(q.w)},f{e.dot(q.u),e.dot(q.v),e.dot(q.w)};const double len=g.size(),end=std::min(s.b,to);double at=std::max(s.a,from);
        for(int i=0;i<96&&at<=end;++i){const P x=f+g*at;const double v=nearest(k,x.x,x.y),w=1-v,X=x.x-(w*w*k[0]+2*w*v*k[2]+v*v*k[4]),Y=x.y-(w*w*k[1]+2*w*v*k[3]+v*v*k[5]),r=std::sqrt(X*X+Y*Y+x.z*x.z),gap=r-k[6];
            if(gap<k[6]*2e-4){if((X*g.x+Y*g.y+x.z*g.z)>=0){if(gap<-k[6]*.01)return false;at+=k[6]*1e-3/len;continue;}if(at<=from)return false;t=at;normal=(q.u*X+q.v*Y+q.w*x.z).unit();return true;}
            at+=gap/len;}
        return false;
    }
    auto outer=[&](const Quad& r){double a,b;if(!r.span(p,d,a,b)){s.b=-1e30;return;}if(a>s.a)s.a=a,s.n=r.grad(p+d*a);s.b=std::min(s.b,b);};
    switch(q.kind){
    case Cylinder:s.plane({0,1,0},1,p,d);s.plane({0,-1,0},1,p,d);outer(Quad({0,0,0},{1,0,1}));break;
    case Oval:outer(Quad({0,0,0},{1,1,1}));break;
    case Loft:
        s.plane({0,1,0},1,p,d);s.plane({0,-1,0},1,p,d);
        for(int i:{-1,1}){
            s.plane({double(i),-k[2]-k[4]*i,0},k[0],p,d);s.plane({0,-k[3]-k[5]*i,double(i)},k[1],p,d);
            if(k[6]>0||k[7]!=0)for(int j:{-1,1})s.plane({double(i),-k[2]-k[3]+k[7]-k[4]*i-k[5]*j,double(j)},k[0]+k[1]-k[6],p,d);
        }
        break;
    case Curve:{
        s.plane({0,1,0},1,p,d);s.plane({0,-1,0},1,p,d);if(!s.ok())return false;
        auto chart=[&](P v){return P{(v.x-v.y*k[4])*k[0],v.y,(v.z-v.y*k[5])*k[1]};};
        const P a=chart(p),b=chart(d);const double A=b.x*b.x+b.z*b.z+k[3]*b.y*b.y,B=((.5*k[2]-k[3]*a.y)*b.y-a.x*b.x-a.z*b.z)/std::max(1e-28,A);
        const P c=a+b*B;const double left=k[6]+c.y*(k[2]-k[3]*c.y)-c.x*c.x-c.z*c.z;
        if(left<=0)return false;
        const double half=std::sqrt(left/A);
        if(B-half>s.a){s.a=B-half;const P g=a+b*s.a;const double x=g.x*k[0],z=g.z*k[1];s.n={x,k[3]*g.y-.5*k[2]-(k[4]*x+k[5]*z),z};}
        s.b=std::min(s.b,B+half);break;}
    default:
        slabs(s,p,d);
        if(q.kind==Arch&&k[6]>0)outer(Quad({k[4],k[5],0},{k[6],k[7],0}));
        if(q.kind==Shell&&k[5]>0)outer(Quad({0,k[4],0},{k[5],k[6],k[7]}));
    }
    if(!s.ok()||s.b<=from||s.a>=to)return false;
    double at=s.a;P n=s.n;bool open=s.a>from;
    if(!open)at=from;
    if(q.kind>=Arch&&q.kind<=Flare){
        double a[2],b[2];bool has[2]={false,false};
        const bool plain=q.kind==Arch&&k[6]<=0,rise=plain&&k[5]>0,point=plain&&!rise&&k[4]>0;
        const Quad left=q.kind==Shell?Quad({0,k[0],0},{k[1],k[2],k[3]}):Quad({k[0]-(point?k[4]:0),k[1],0},{k[2],k[3],0});
        const Quad right=q.kind==Groin?Quad({0,k[5],k[4]},{0,k[7],k[6]}):Quad({k[0]+k[4],k[1],0},{k[2],k[3],0});
        const auto chart=[&](P v){return P{(v.x-v.y*k[4])*k[0],v.y,(v.z-v.y*k[5])*k[1]};};
        if(q.kind==Flare||rise){
            // Matter where C + 2 B t - A t^2 >= 0. Its gaps are the voids.
            double A,B,C;
            if(rise){const double x=p.x-k[0],r=1/(k[2]*k[2]),g=1/k[3];A=-d.x*d.x*r;B=x*d.x*r+.5*d.y*g;C=x*x*r+(p.y-k[1])*g-1;}
            else{const P u=chart(p),w=chart(d);A=w.x*w.x+w.z*w.z+k[3]*w.y*w.y;B=(.5*k[2]-k[3]*u.y)*w.y-u.x*w.x-u.z*w.z;C=k[6]+u.y*(k[2]-k[3]*u.y)-u.x*u.x-u.z*u.z;}
            if(std::abs(A)<1e-18){
                if(std::abs(B)<1e-18){if(C<0)return false;}
                else{const double r=-.5*C/B;has[0]=true;a[0]=B>0?-1e30:r;b[0]=B>0?r:1e30;}
            }else{
                const double D=B*B+A*C;
                if(D<=0){if(A>0)return false;}
                else{
                    const double e=B+(B<0?-std::sqrt(D):std::sqrt(D));double r0=e/A,r1=e==0?0:-C/e;if(r0>r1)std::swap(r0,r1);
                    if(A<0){has[0]=true;a[0]=r0;b[0]=r1;}else{has[0]=has[1]=true;a[0]=-1e30;b[0]=r0;a[1]=r1;b[1]=1e30;}
                }
            }
        }else{
            has[0]=left.span(p,d,a[0],b[0]);
            if(q.kind==Groin)has[1]=right.span(p,d,a[1],b[1]);
            if(point){
                has[0]=has[0]&&right.span(p,d,a[1],b[1]);
                if(has[0]){a[0]=std::max(a[0],a[1]);b[0]=std::min(b[0],b[1]);has[0]=b[0]>a[0];}
            }
        }
        const auto face=[&](int i,P v){
            if(rise)return P{(v.x-k[0])*-2/(k[2]*k[2]),-1/k[3],0};
            if(q.kind==Flare){const P u=chart(v);const double x=u.x*k[0],z=u.z*k[1];return P{x,k[3]*u.y-.5*k[2]-(k[4]*x+k[5]*z),z};}
            if(point)return (v.x<k[0]?right:left).grad(v)*-1.;
            return (i?right:left).grad(v)*-1.;
        };
        for(int turn=0;turn<3;++turn){
            bool moved=false;
            for(int i=0;i<2;++i)if(has[i]&&a[i]<=at+1e-9&&b[i]>at+1e-9){at=b[i];n=face(i,p+d*at);open=moved=true;}
            if(!moved)break;
        }
    }
    if(!open||at<=from||at>=to||at>=s.b)return false;
    t=at;normal=(q.u*(n.x/q.h.x)+q.v*(n.y/q.h.y)+q.w*(n.z/q.h.z)).unit();return true;
}
// Is this point in solid matter? The slow reference for tests, written straight from the definitions.
inline bool within(const Solid& q,P o){
    const P e=o-q.c,p{e.dot(q.u)/q.h.x,e.dot(q.v)/q.h.y,e.dot(q.w)/q.h.z};const double* k=q.s;
    auto ell=[](double a,double b,double c){return a*a+b*b+c*c<1;};
    if(std::max({std::abs(p.x),std::abs(p.y),std::abs(p.z)})>1&&q.kind!=Loft&&q.kind!=Curve)return false;
    const double x=(p.x-p.y*k[4])*k[0],z=(p.z-p.y*k[5])*k[1];
    switch(q.kind){
    case Box:return true;
    case Cylinder:return ell(p.x,p.z,0);
    case Oval:return ell(p.x,p.y,p.z);
    case Tube:{const double x_=e.dot(q.u),y_=e.dot(q.v),z_=e.dot(q.w),v=nearest(k,x_,y_),m=1-v;return std::hypot(x_-(m*m*k[0]+2*m*v*k[2]+v*v*k[4]),y_-(m*m*k[1]+2*m*v*k[3]+v*v*k[5]),z_)<k[6];}
    case Loft:{const double X=std::abs(p.x-k[4]*p.y),Z=std::abs(p.z-k[5]*p.y);
        return std::abs(p.y)<1&&X<k[0]+k[2]*p.y&&Z<k[1]+k[3]*p.y&&(!(k[6]>0||k[7]!=0)||X+Z<k[0]+k[1]-k[6]+(k[2]+k[3]-k[7])*p.y);}
    case Curve:case Flare:return std::abs(p.y)<1&&x*x+z*z<k[6]+p.y*(k[2]-k[3]*p.y);
    case Arch:
        if(k[6]>0)return ell((p.x-k[4])/k[6],(p.y-k[5])/k[7],0)&&!ell((p.x-k[0])/k[2],(p.y-k[1])/k[3],0);
        if(k[5]>0){const double g=(p.x-k[0])/k[2];return g*g+(p.y-k[1])/k[3]>1;}
        return !(ell((p.x-k[0]-k[4])/k[2],(p.y-k[1])/k[3],0)&&ell((p.x-k[0]+k[4])/k[2],(p.y-k[1])/k[3],0));
    case Groin:return !ell((p.x-k[0])/k[2],(p.y-k[1])/k[3],0)&&!ell((p.z-k[4])/k[6],(p.y-k[5])/k[7],0);
    default:return (k[5]<=0||ell(p.x/k[5],(p.y-k[4])/k[6],p.z/k[7]))&&!ell(p.x/k[1],(p.y-k[0])/k[2],p.z/k[3]);
    }
}
class Tree {
public:
    struct Node {float lo[3],hi[3];int a,b;};           // b<0: leaf of -b solids from a
    const std::vector<Node>& nodes()const{return node;}const std::vector<int>& sorted()const{return order;}
private:
    std::vector<Node> node;std::vector<int> order;
    int build(const std::vector<Solid>& f,std::vector<P>& r,int a,int b){
        const int me=int(node.size());node.push_back({});Node n{};double lo[3]={1e30,1e30,1e30},hi[3]={-1e30,-1e30,-1e30},cl[3]={1e30,1e30,1e30},ch[3]={-1e30,-1e30,-1e30};
        for(int i=a;i<b;++i){
            const int j=order[i];const double c[3]={f[j].c.x,f[j].c.y,f[j].c.z},e[3]={r[j].x,r[j].y,r[j].z};
            for(int k=0;k<3;++k){lo[k]=std::min(lo[k],c[k]-e[k]);hi[k]=std::max(hi[k],c[k]+e[k]);cl[k]=std::min(cl[k],c[k]);ch[k]=std::max(ch[k],c[k]);}
        }
        for(int k=0;k<3;++k){n.lo[k]=float(lo[k]-.01);n.hi[k]=float(hi[k]+.01);}
        if(b-a<=2){n.a=a;n.b=a-b;}
        else{
            int k=0;for(int j=1;j<3;++j)if(ch[j]-cl[j]>ch[k]-cl[k])k=j;
            const int m=(a+b)/2;auto at=[&](int i){return k==0?f[i].c.x:k==1?f[i].c.y:f[i].c.z;};
            std::nth_element(order.begin()+a,order.begin()+m,order.begin()+b,[&](int x,int y){return at(x)<at(y);});
            n.a=build(f,r,a,m);n.b=build(f,r,m,b);
        }
        node[me]=n;return me;
    }
public:
    const std::vector<Solid>& all;
    explicit Tree(const std::vector<Solid>& f):all(f){
        std::vector<P> r;for(size_t i=0;i<f.size();++i){order.push_back(int(i));r.push_back(f[i].reach());}
        if(!f.empty())build(f,r,0,int(f.size()));
    }
    // any: stop at the first solid, for shadows
    bool trace(P o,P d,double from,Hit& h,bool any=false)const{
        if(node.empty())return false;
        const double ix=1/(std::abs(d.x)<1e-12?1e-12:d.x),iy=1/(std::abs(d.y)<1e-12?1e-12:d.y),iz=1/(std::abs(d.z)<1e-12?1e-12:d.z);
        int st[64],n=0;st[n++]=0;bool found=false;
        while(n){
            const Node& q=node[st[--n]];
            const double ax=(q.lo[0]-o.x)*ix,bx=(q.hi[0]-o.x)*ix,ay=(q.lo[1]-o.y)*iy,by=(q.hi[1]-o.y)*iy,az=(q.lo[2]-o.z)*iz,bz=(q.hi[2]-o.z)*iz;
            const double a=std::max({std::min(ax,bx),std::min(ay,by),std::min(az,bz),from}),b=std::min({std::max(ax,bx),std::max(ay,by),std::max(az,bz),h.t});
            if(a>b)continue;
            if(q.b<0){for(int i=q.a;i<q.a-q.b;++i){double t;P m;if(meet(all[order[i]],o,d,from,h.t,t,m)){h.t=t;h.n=m;h.id=order[i];found=true;if(any)return true;}}}
            else{st[n++]=q.a;st[n++]=q.b;}
        }
        return found;
    }
};
}
