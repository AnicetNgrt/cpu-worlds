#pragma once
// Exact solids for structures. The first five kinds are those of the game's
// render/habitat-geometry.hpp with the same eight shape numbers. The last three
// are new and hollow: a convex body less one or two convex voids. Every kind lies in
// its own box (centre c, unit axes u v w, half sizes h), so the search tree
// needs nothing new, and the record stays as large as it is.
#include "sure.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <vector>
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
    ,Tube                                   // round bar along a parabola in the plane u v: ends s[0..1], s[4..5], control point s[2..3], radius s[6], all in metres from c
};
// Arch without an outer ellipse (s[6]=0): s[4]>0 makes the void pointed, the common part of two ellipses that far
// left and right of s[0]. s[5]>0 makes it parabolic: half width s[2] at height s[1], top s[3] above that.
// A lasting number for a thing from where it stands, in whole millimetres, and two numbers of its own. Never 0. In a part: the part's own frame.
// In the town's own part (walls, ways, lamps): the PLAN's metres, never metres from the middle of a picture.
// nameAt64: all 64 bits, for whoever needs to tell things apart. nameAt: its upper 31 bits, enough for wear and stains; over a whole city two things may share one by chance.
inline std::uint64_t nameAt64(P at,unsigned a=0,unsigned b=0){
    const auto mix=[](std::uint64_t h,std::uint64_t v){h=(h^v)*0x9e3779b97f4a7c15ull;return h^(h>>29);};const auto mm=[](double v){return std::uint64_t(std::int64_t(std::floor(v*1000+.5)));};
    std::uint64_t h=mix(0x51f2c3a9d7b4e681ull,mm(at.x));h=mix(h,mm(at.y));h=mix(h,mm(at.z));h=mix(h,(std::uint64_t(a)<<32)|b);return mix(h,h>>32);
}
inline unsigned nameAt(P at,unsigned a=0,unsigned b=0){return unsigned(nameAt64(at,a,b)>>32)|1u;}
struct Solid {
    P c,u,v,w,h;std::int16_t kind=Box,mat=0;unsigned name=0;double s[8]{};      // name: which body this is, for wear, stains, rooms and lamps; the same in every picture and every later plan. 0: made from its place in the part (Forest::finish)
    P reach()const{
        return {std::abs(u.x)*h.x+std::abs(v.x)*h.y+std::abs(w.x)*h.z,std::abs(u.y)*h.x+std::abs(v.y)*h.y+std::abs(w.y)*h.z,
                std::abs(u.z)*h.x+std::abs(v.z)*h.y+std::abs(w.z)*h.z};
    }
};
// PERI_CIV_LEAN=1: a finished body in 64 bytes instead of 192. Axes and shape numbers stand on shelves shared by all bodies of a place, bit for bit as they were; most bodies stand upright and have no shape numbers at all.
// Only for parts nobody writes to any more (pack(), steps.hpp). The shelves only grow and their pages never move, so what was read once stays right while another place is still being made.
struct Lean {P c,h;std::int16_t kind=Box,mat=0;unsigned name=0,axes=0,shape=0;};static_assert(sizeof(Lean)==64);
struct Axes {P u,v,w;};struct Shape {double s[8];};
template<class T> struct Shelf {
    static constexpr std::size_t BITS=12,PAGE=std::size_t(1)<<BITS,PAGES=std::size_t(1)<<14;static inline T* page[PAGES]{};static inline std::size_t used=0;
    static const T& at(unsigned i){return page[i>>BITS][i&(PAGE-1)];}
    static unsigned put(const T& t){if((used>>BITS)>=PAGES){std::fprintf(stderr,"PERI_CIV_LEAN: shelf full\n");std::exit(3);}T*& p=page[used>>BITS];if(!p)p=new T[PAGE];p[used&(PAGE-1)]=t;return unsigned(used++);}
};
struct Body {const P &c,&u,&v,&w,&h;std::int16_t kind,mat;unsigned name;const double* s;};      // either kind of body, read in place
inline Body bodyOf(const Lean& q){const Axes& a=Shelf<Axes>::at(q.axes);return {q.c,a.u,a.v,a.w,q.h,q.kind,q.mat,q.name,Shelf<Shape>::at(q.shape).s};}
inline Body bodyOf(const Solid& q){return {q.c,q.u,q.v,q.w,q.h,q.kind,q.mat,q.name,q.s};}
// Points to a body of either kind, in 8 bytes. As a plain pointer it is the whole Solid or, for a lean body, nullptr: whoever counts places in the town's own part gets "not one of these", which is true, because that part is never packed.
class What {
    std::uintptr_t p=0;const Lean& lean()const{return *reinterpret_cast<const Lean*>(p-1);}const Solid& solid()const{return *reinterpret_cast<const Solid*>(p);}
public:
    struct Arrow {Body b;const Body* operator->()const{return &b;}};
    What()=default;What(std::nullptr_t){}What(const Solid* q):p(reinterpret_cast<std::uintptr_t>(q)){}What(const Lean* q):p(reinterpret_cast<std::uintptr_t>(q)+1){}
    explicit operator bool()const{return p!=0;}
    operator const Solid*()const{return p&1?nullptr:reinterpret_cast<const Solid*>(p);}
    Body view()const{return p&1?bodyOf(lean()):bodyOf(solid());}
    Arrow operator->()const{return {view()};}
    Solid operator*()const{if(!(p&1))return solid();const Body b=bodyOf(lean());Solid r;r.c=b.c;r.u=b.u;r.v=b.v;r.w=b.w;r.h=b.h;r.kind=b.kind;r.mat=b.mat;r.name=b.name;std::copy(b.s,b.s+8,r.s);return r;}
};
// Nearest point of the parabola (quadratic Bezier curve) k to x, y: its parameter. Exact, by the cubic of the closest point.
inline double nearest(const double* k,double x,double y){
    const double ax=k[2]-k[0],ay=k[3]-k[1],bx=k[4]-2*k[2]+k[0],by=k[5]-2*k[3]+k[1],dx=k[0]-x,dy=k[1]-y,bb=bx*bx+by*by;const auto far=[&](double t){const double X=dx+t*(2*ax+t*bx),Y=dy+t*(2*ay+t*by);return X*X+Y*Y;};
    if(bb<1e-14*(ax*ax+ay*ay)){return std::clamp(-(ax*dx+ay*dy)/(2*(ax*ax+ay*ay)),0.,1.);}
    const double a=(ax*bx+ay*by)/bb,b=(2*(ax*ax+ay*ay)+dx*bx+dy*by)/(3*bb),c=(dx*ax+dy*ay)/bb,p=b-a*a,q=a*(2*a*a-3*b)+c,D=q*q+4*p*p*p;
    if(D>=0){const double h=std::sqrt(D),e=sure::cbrt((h-q)/2),f=sure::cbrt((-h-q)/2);return std::clamp(e+f-a,0.,1.);}
    const double z=std::sqrt(-p),v=sure::acos(std::clamp(q/(2*p*z),-1.,1.))/3,m=sure::cos(v),n=sure::sin(v)*1.7320508075688772,t0=std::clamp((m+m)*z-a,0.,1.),t1=std::clamp((-n-m)*z-a,0.,1.);return far(t0)<far(t1)?t0:t1;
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
// Where a ray first comes within R of the parabola k, after `at` and up to `end`; for rays that run so close along a bar that stepping does not get there. Ends always.
// The bar is all balls round points v of its curve. How far a ball's middle lies from the ray, squared, is a polynomial H of degree four in v, so H < R*R holds on two stretches of v at most,
// and on each of them the balls cover ONE stretch of the ray, which starts at the smallest entry into a ball. f: the ray at t=0, g: its direction, in metres of the frame u v w.
inline bool bar(const double* k,double R,P f,P g,double at,double end,double& t,double& where){
    const double A=g.dot(g);const P o=f+g*at,c[3]={P{k[0],k[1],0}-o,{2*(k[2]-k[0]),2*(k[3]-k[1]),0},{k[0]-2*k[2]+k[4],k[1]-2*k[3]+k[5],0}};double b[3];P q[3];for(int i=0;i<3;++i){b[i]=c[i].dot(g)/A;q[i]=c[i]-g*b[i];}
    const double e0=q[0].dot(q[1]),e1=q[1].dot(q[1])+2*q[0].dot(q[2]),e2=3*q[1].dot(q[2]),e3=2*q[2].dot(q[2]);                                      // half of H'
    const auto H=[&](double v){const P p=q[0]+q[1]*v+q[2]*(v*v);return p.dot(p);};const auto slope=[&](double v){return e0+v*(e1+v*(e2+v*e3));};
    const auto zero=[](const auto& y,double lo,double hi){const bool up=y(hi)>0;for(int i=0;i<54;++i){const double m=(lo+hi)/2;((y(m)>0)==up?hi:lo)=m;}return (lo+hi)/2;};                // y changes its sign between lo and hi
    double cut[8];int n=0;cut[n++]=0;{double turn[2];int m=0;const double D=e2*e2-3*e3*e1;if(D>0){const double w=-(e2+(e2<0?-std::sqrt(D):std::sqrt(D)));if(e3!=0)turn[m++]=w/(3*e3);if(w!=0)turn[m++]=e1/w;if(m==2&&turn[0]>turn[1])std::swap(turn[0],turn[1]);}      // H' is monotone between these
        double lo=0;for(int i=0;i<=m;++i){const double hi=i<m?turn[i]:1.;if(!(hi>lo&&hi<=1))continue;if((slope(lo)>0)!=(slope(hi)>0))cut[n++]=zero(slope,lo,hi);lo=hi;}}
    cut[n++]=1;std::sort(cut,cut+n);bool found=false;const double RR=R*R;const auto level=[&](double v){return H(v)-RR;};const auto entry=[&](double v){return b[0]+v*(b[1]+v*b[2])-std::sqrt(std::max(0.,RR-H(v))/A);};
    const auto steep=[&](double v){return (b[1]+2*v*b[2])*std::sqrt(std::max(0.,RR-H(v))*A)+slope(v);};                                       // sign of entry'
    double from=-1;for(int i=0;i<n;++i){                                                    // H is monotone between two cuts: every stretch begins and ends in here
        const bool in=level(cut[i])<0;if(in&&from<0)from=i&&level(cut[i-1])>=0?zero(level,cut[i-1],cut[i]):cut[i];if(from<0||(in&&i+1<n))continue;
        const double to=in?cut[i]:zero(level,cut[i-1],cut[i]);double best=1e300,v0=from;constexpr int N=16;const auto look=[&](double v){const double e=entry(v);if(e<best)best=e,v0=v;};look(from);look(to);
        for(int j=0;j<N;++j){const double lo=from+(to-from)*j/N,hi=j+1<N?from+(to-from)*(j+1)/N:to;look(hi);if(!(steep(lo)>0)&&steep(hi)>0)look(zero(steep,lo,hi));}
        from=-1;if(best<=0&&best>-1e-6*R/std::sqrt(A))best=0;                                 // stepping ended right at the start of it
        if(!(best>=0&&at+best<=end)||(found&&at+best>=t))continue;                    // it begins behind us: we are leaving it, or have passed it
        const P x=o+g*best;const double w=nearest(k,x.x,x.y),m=1-w,X=x.x-(m*m*k[0]+2*w*m*k[2]+w*w*k[4]),Y=x.y-(m*m*k[1]+2*w*m*k[3]+w*w*k[5]);if(X*X+Y*Y+x.z*x.z<RR*(1-1e-6))continue;      // still inside the other stretch
        found=true;t=at+best;where=v0;
    }
    return found;
}
// First entry into the solid after `from`. A ray that starts inside solid matter finds nothing.
template<class Any> inline bool meetAny(const Any& q,P o,P dir,double from,double to,double& t,P& normal){
    const P e=o-q.c,p{e.dot(q.u)/q.h.x,e.dot(q.v)/q.h.y,e.dot(q.w)/q.h.z},d{dir.dot(q.u)/q.h.x,dir.dot(q.v)/q.h.y,dir.dot(q.w)/q.h.z};
    const double* k=q.s;Span s;
    if(q.kind==Tube){                                             // step along by the distance to the bar; the distance is exact, so nothing is jumped over
        slabs(s,p,d);if(!s.ok()||s.b<=from||s.a>=to)return false;const P g{dir.dot(q.u),dir.dot(q.v),dir.dot(q.w)},f{e.dot(q.u),e.dot(q.v),e.dot(q.w)};const double len=g.size(),end=std::min(s.b,to);double at=std::max(s.a,from);
        for(int i=0;i<96&&at<=end;++i){const P x=f+g*at;const double v=nearest(k,x.x,x.y),w=1-v,X=x.x-(w*w*k[0]+2*w*v*k[2]+v*v*k[4]),Y=x.y-(w*w*k[1]+2*w*v*k[3]+v*v*k[5]),r=std::sqrt(X*X+Y*Y+x.z*x.z),gap=r-k[6];
            if(gap<k[6]*2e-4){if((X*g.x+Y*g.y+x.z*g.z)>=0){if(gap<-k[6]*.01)return false;at+=k[6]*1e-3/len;continue;}if(at<=from)return false;t=at;normal=(q.u*X+q.v*Y+q.w*x.z).unit();return true;}
            at+=gap/len;}
        if(at>end)return false;                                              // still on the way after 96 steps: solved in one go, ends always
        const double R=k[6]*(1+2e-4);double v=0,t_,v_;bool hit=bar(k,R,f,g,at,end,t,v);const P y=f+g*at;const double z=nearest(k,y.x,y.y),m=1-z,Y=y.x-(m*m*k[0]+2*m*z*k[2]+z*z*k[4]),Z=y.y-(m*m*k[1]+2*m*z*k[3]+z*z*k[5]);
        if(Y*Y+Z*Z+y.z*y.z<R*R&&bar(k,k[6],f,g,at,end,t_,v_)&&(!hit||t_<t)){hit=true;t=t_;v=v_;}       // leaving, but the bar bends back into the ray's way
        if(!hit)return false;const P x=f+g*t;const double w=1-v;normal=(q.u*(x.x-(w*w*k[0]+2*w*v*k[2]+v*v*k[4]))+q.v*(x.y-(w*w*k[1]+2*w*v*k[3]+v*v*k[5]))+q.w*x.z).unit();return true;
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
    if(q.kind>=Arch){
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
inline bool meet(const Solid& q,P o,P dir,double from,double to,double& t,P& normal){return meetAny(q,o,dir,from,to,t,normal);}
inline bool meet(const Lean& q,P o,P dir,double from,double to,double& t,P& normal){return meetAny(bodyOf(q),o,dir,from,to,t,normal);}
inline bool meet(const What& q,P o,P dir,double from,double to,double& t,P& normal){return meetAny(q.view(),o,dir,from,to,t,normal);}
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
    case Tube:{const double x_=e.dot(q.u),y_=e.dot(q.v),z_=e.dot(q.w),v=nearest(k,x_,y_),m=1-v;return sure::hypot(x_-(m*m*k[0]+2*m*v*k[2]+v*v*k[4]),y_-(m*m*k[1]+2*m*v*k[3]+v*v*k[5]),z_)<k[6];}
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
