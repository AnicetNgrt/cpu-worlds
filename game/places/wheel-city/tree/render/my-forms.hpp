#pragma once
#include <array>
#include <map>
#include <memory>
#include <mutex>
#include <string>
// Forms of the cloud cities that are not made of kit solids. civ-forms.hpp asks civcity::my::maker(name).
#include "civ-form.hpp"
#include "mega-city.hpp"
#include <algorithm>
#include <immintrin.h>
#include <cmath>
#include <mutex>
#include <thread>
#include <string>
#if __has_include("ephemeris.hpp")
#include "ephemeris.hpp"
#else
#include "render/ephemeris.hpp"
#endif
#if __has_include("people-form.hpp")
#include "people-form.hpp"
#else
#include "civ/fleet/engine/people-form.hpp"
#endif
#if __has_include("hand-board.hpp")
#include "hand-board.hpp"
#define CLOUDS_HAND
#elif __has_include("hand1/hand-board.hpp")
#include "hand1/hand-board.hpp"
#define CLOUDS_HAND
#endif
namespace civcity::my {
// The kit asks this for every form (its v11 source): by day lamps are out. Ours look after that themselves.
inline std::shared_ptr<const Form> day(std::shared_ptr<const Form> f,bool){return f;}
// The glass over the ring street: upper half of a torus, R to the middle of the street, a half its width, its foot at height y0.
// A thin layer: what it mirrors by angle, a little dust, the rest passes.
#define CIV_MY_FORMS_LENT 1
// One house library for all forms of a place: forms only read from it where their beds, people and pools lie. Place gives it back when it stands (done()); who asks later gets one of his own for the moment.
struct Lent {
    static bool on(){static const bool o=[]{const char* e=std::getenv("PERI_CIV_ONEKIT");return e&&std::atoi(e)>0;}();return o;}
    static std::unique_lock<std::recursive_mutex> gate(){static std::recursive_mutex m;return std::unique_lock<std::recursive_mutex>(m);}
    static std::shared_ptr<civ::HouseKit>& one(){static std::shared_ptr<civ::HouseKit> k;return k;}
    static bool& over(){static bool o=false;return o;}
    template<int N> static std::shared_ptr<civ::HouseKit> get(){
        if(!on()){static const auto own=std::make_shared<civ::HouseKit>(1);return own;}
        if(over())return std::make_shared<civ::HouseKit>(1);
        if(!one())one()=std::make_shared<civ::HouseKit>(1);return one();
    }
    static void done(){if(!on())return;const auto hold=gate();over()=true;one().reset();}
    // A library kept for a few bodies of its own keeps only these.
    static void only(civ::HouseKit& kit,std::vector<int> todo){if(!on())return;auto& all=kit.lib.f.part;std::vector<char> used(all.size(),0);
        while(!todo.empty()){const size_t k=size_t(todo.back());todo.pop_back();if(used[k])continue;used[k]=1;for(const civ::Copy& c:all[k].copy)todo.push_back(c.part);}
        for(size_t k=0;k<all.size();++k)if(!used[k]){auto& q=all[k];std::decay_t<decltype(q.solid)>().swap(q.solid);std::decay_t<decltype(q.copy)>().swap(q.copy);std::decay_t<decltype(q.node)>().swap(q.node);std::decay_t<decltype(q.order)>().swap(q.order);}}
};
struct Vault final:Form {
    double R,a,y0;int hoops=0;P stone{.62,.60,.55};              // hoops: ribs round the whole ring that this form carries itself (0: the maker built them as bodies)
    Vault(double R_,double a_,double y,int hoops_=0):R(R_),a(a_),y0(y),hoops(hoops_){lo={-R-a-1,y0-.1,-R-a-1};hi={R+a+1,y0+a+.1,R+a+1};}
    double f(P o,P d,double t)const{const double x=o.x+d.x*t,y=o.y+d.y*t-y0,z=o.z+d.z*t,q=std::sqrt(x*x+z*z)-R;return q*q+y*y-a*a;}
    // Crossings of the shell between from and far, nearest first.
    int cross(P o,P d,double from,double far,double* out,int most)const{
        if(std::abs(d.y)>1e-12){double s=(y0-o.y)/d.y,e=(y0+a-o.y)/d.y;if(s>e)std::swap(s,e);from=std::max(from,s);far=std::min(far,e);}else if(o.y<y0||o.y>y0+a)return 0;
        if(!(from<far))return 0;
        const double A=d.x*d.x+d.z*d.z,B=o.x*d.x+o.z*d.z,C=o.x*o.x+o.z*o.z;double part[2][2];int parts=0;
        const auto inside=[&](double r,double& s,double& e){const double q=B*B-A*(C-r*r);if(A<1e-14){s=from;e=C<r*r?far:from;return C<r*r;}if(q<=0)return false;const double w=std::sqrt(q);s=(-B-w)/A;e=(-B+w)/A;return true;};
        double s,e,g,h;if(!inside(R+a,s,e))return 0;s=std::max(s,from);e=std::min(e,far);if(!(s<e))return 0;
        if(inside(R-a,g,h)&&h>s&&g<e){if(g>s){part[parts][0]=s;part[parts++][1]=g;}if(h<e){part[parts][0]=h;part[parts++][1]=e;}}else{part[parts][0]=s;part[parts++][1]=e;}
        int n=0;constexpr int steps=20;
        for(int k=0;k<parts;++k){
            double t0=part[k][0],v0=f(o,d,t0);const double w=(part[k][1]-t0)/steps;
            for(int i=1;i<=steps&&n<most;++i){
                const double t1=part[k][0]+w*i,v1=f(o,d,t1);
                if((v0<0)!=(v1<0)){double u=t0,v=t1;for(int j=0;j<34;++j){const double m=(u+v)/2;if((f(o,d,m)<0)==(v0<0))u=m;else v=m;}out[n++]=(u+v)/2;}
                t0=t1;v0=v1;
            }
        }
        return n;
    }
    P normal(P p)const{const double r=std::max(1e-9,std::hypot(p.x,p.z)),k=(r-R)/r;return P{p.x*k,p.y-y0,p.z*k}.unit();}
    // Ribs. Same measures as the bodies they replace: a hoop every 6.5 m, .5 thick and .35 deep, every fourth 1.1 and .9; seven bars of 18 cm along the street. A pixel sees either a whole body or a share of
    // cover, never a row of dots: where a hoop is narrower than two pixels it goes over to the thin layer in veils(), worked out over the pixel's own width.
    static constexpr double Out=22,Bar=.09,BarAt=21.7;
    double gap()const{return 2*M_PI*R/hoops;}
    static bool big(long k){return (k&3)==0;}
    double seen(bool b,double dn,double ds)const{return (b?.9:.35)*dn+(b?1.1:.5)*ds;}      // width as the eye sees it; dn, ds: share of the ray through the shell and along the street
    double rho(P p)const{return std::hypot(std::sqrt(p.x*p.x+p.z*p.z)-R,p.y-y0);}
    bool ribs(P o,P d,double from,double far,double pixel,FormHit* h)const{      // h null: any body will do
        if(!hoops)return false;
        if(std::abs(d.y)>1e-12){double s=(y0-o.y)/d.y,e=(y0+Out-o.y)/d.y;if(s>e)std::swap(s,e);from=std::max(from,s);far=std::min(far,e);}else if(o.y<y0||o.y>y0+Out)return false;
        if(!(from<far))return false;if(far-from<200&&rho(o+d*from)<Out-1.2&&rho(o+d*far)<Out-1.2)return false;      // stays in the hollow of the tube
        Vault in(R,Out-1.15,y0),ex(R,Out,y0);double t[12];int n=0;t[n++]=from;n+=in.cross(o,d,from,far,t+n,4);n+=ex.cross(o,d,from,far,t+n,4);t[n++]=far;std::sort(t,t+n);
        for(int j=0;j+1<n;++j){const double t0=t[j],t1=t[j+1];if(!(t1-t0>1e-6))continue;const double mid=rho(o+d*((t0+t1)*.5));if(mid<Out-1.15||mid>Out)continue;      // 5 cm inside the thickest hoop: a bound exactly on its under side left the choice of face to rounding (specks)
            const P p0=o+d*t0,p1=o+d*t1;const double g=2*M_PI/hoops,q0=std::atan2(p0.x,p0.z);double q1=std::atan2(p1.x,p1.z);if(q1-q0>M_PI)q1-=2*M_PI;if(q0-q1>M_PI)q1+=2*M_PI;
            const long a_=long(std::floor(q0/g)),b_=long(std::floor(q1/g)),go=b_>=a_?1:-1;if(std::labs(b_-a_)>400)continue;double best=t1;P face{0,0,0};bool hit=false;
            for(long k=a_-go;k!=b_+2*go&&!hit;k+=go){const double q=(k+.5)*g;const bool wide=big(((k%hoops)+hoops)%hoops);const double thick=wide?1.1:.5,half=wide?.45:.175;const P u{std::cos(q),0,-std::sin(q)},c{R*std::sin(q),0,R*std::cos(q)};const double v=u.dot(d),w=u.dot(o-c);double s=t0,e=t1;
                if(std::abs(v)>1e-12){double x=(-half-w)/v,y=(half-w)/v;if(x>y)std::swap(x,y);s=std::max(s,x);e=std::min(e,y);}else if(std::abs(w)>half)continue;if(!(s<e))continue;
                if(h){const P m=normal(o+d*s);if(seen(wide,std::abs(m.dot(d)),std::abs(v))<2*pixel*s)continue;}      // too fine for this pixel: veils()
                if(rho(o+d*s)>Out-thick){if(s<=t0&&j==0&&from==t0&&rho(o+d*t0)>Out-thick&&std::abs(w+v*t0)<half)continue;best=s;hit=true;const P m=normal(o+d*s);face=std::abs(rho(o+d*s)-Out)<.02&&m.dot(d)<0?m:std::abs(v)>1e-12?u*(v>0?-1.:1.):m*-1.;}
                else if(rho(o+d*e)>Out-thick){double x=s,y=e;for(int i=0;i<30;++i){const double z=(x+y)/2;(rho(o+d*z)>Out-thick?y:x)=z;}best=(x+y)/2;hit=true;face=normal(o+d*best)*-1.;}
                if(hit&&!h)return true;}
            if(hit&&best>from&&best<far){if(h){h->t=best;h->flat=face.dot(d)>0?face*-1.:face;h->normal=h->flat;const P p=o+d*best;const double px=std::max(.0005,pixel*best),r=std::atan2(p.x,p.z)*R,l=std::atan2(p.y-y0,std::hypot(p.x,p.z)-R)*Out;h->colour=stone*(1+.16*civ::skin::grain(r,l,.9,4,px,17)-.10*civ::skin::soft((civ::skin::grain(r*.3,l,2.2,3,px,31)-.1)*3));h->glow={0,0,0};h->rough=.78;h->metal=0;}return true;}
        }
        return false;
    }
    // The seven bars along the street, where they are wider than two pixels: round bars bent with the ring.
    bool bars(P o,P d,double from,double far,double pixel,FormHit* h)const{
        if(!hoops)return false;double t[4];const Vault at(R,BarAt,y0);const int n=at.cross(o,d,from,far,t,4);
        for(int i=0;i<n;++i){const P p=o+d*t[i];const P m=normal(p);const double q=std::atan2(p.y-y0,std::hypot(p.x,p.z)-R),k=std::round(q/(M_PI/8)),off=(q-k*M_PI/8)*BarAt;if(k<1||k>7)continue;const double r=std::hypot(p.x,p.z);const P along{p.z/r,0,-p.x/r};const P side=along.cross(m);
            const double dn=std::abs(m.dot(d)),dc=std::abs(side.dot(d)),w=Bar*std::sqrt(1+(dc/std::max(.05,dn))*(dc/std::max(.05,dn)));if(std::abs(off)>w)continue;if(h&&2*Bar<2*pixel*t[i])continue;if(!h)return true;
            const double x=std::clamp(off/w,-1.,1.);P f=(m*(m.dot(d)>0?-1.:1.)*std::sqrt(1-x*x)+side*(x*(side.dot(normal(p))>=0?1.:1.))).unit();if(f.dot(d)>0)f=m*(m.dot(d)>0?-1.:1.);h->t=t[i]-Bar;h->flat=h->normal=f;h->colour={.115,.118,.12};h->glow={0,0,0};h->rough=.5;h->metal=.3;return true;}
        return false;
    }
    bool trace(P o,P d,double from,double far,double pixel,FormHit& h)const override{if(!hoops)return false;bool hit=ribs(o,d,from,far,pixel,&h);FormHit g;if(bars(o,d,from,hit?h.t:far,pixel,&g)){h=g;hit=true;}return hit;}
    bool blocks(P o,P d,double from,double far,double)const override{return hoops&&(ribs(o,d,from,far,0,nullptr)||bars(o,d,from,far,0,nullptr));}
    // Metres of hoop between the start of the ring's count and s, every hoop w[big] wide; only those the pixel is too coarse for.
    double under(double s,const double (&w)[2])const{const double g=gap(),four=4*g,n=std::floor(s/four);double x=s-n*four,sum=n*(w[1]+3*w[0]);for(int k=0;k<4;++k){const double c=(k+.5)*g,b=w[k==0];sum+=std::clamp(x-(c-b/2),0.,b);}return sum;}
    double cover(P p,P d,double t,double pixel)const{      // share of this pixel that ribs and bars too fine for trace() hide
        const P m=normal(p);const double r=std::hypot(p.x,p.z);const P u{p.z/r,0,-p.x/r},side=u.cross(m);const double dn=std::max(.02,std::abs(m.dot(d))),ds=std::abs(u.dot(d)),dc=std::abs(side.dot(d)),px=pixel*t;double w[2];
        for(int b=0;b<2;++b)w[b]=seen(b,dn,ds)<2*px?std::min(gap()*.98,(b?.9:.35)+(b?1.1:.5)*ds/dn):0;
        const double foot=px*std::sqrt(1+ds*ds/(dn*dn)),q=std::atan2(p.x,p.z),s=(q<0?q+2*M_PI:q)*R;double hide=w[0]+w[1]>0?std::clamp((under(s+foot/2,w)-under(s-foot/2,w))/foot,0.,1.):0;
        if(2*Bar<2*px){const double f=px*std::sqrt(1+dc*dc/(dn*dn)),b=2*Bar*std::sqrt(1+dc*dc/(dn*dn)),step=BarAt*M_PI/8,l=std::atan2(p.y-y0,std::hypot(p.x,p.z)-R)*BarAt;const double k=std::clamp(std::round(l/step),1.,7.),off=std::abs(l-k*step);const double over=f>=step?b/step:std::clamp((std::min(off+f/2,b/2)-std::max(off-f/2,-b/2))/f,0.,1.);hide=1-(1-hide)*(1-std::min(1.,over));}
        return hide;
    }
    int veils(P o,P d,double from,double far,double pixel,FormVeil* out,int most)const override{
        double t[4];int n=cross(o,d,from,far,t,std::min(hoops?most/2:most,4));
        if(hoops){int k=0;for(int i=0;i<n;++i){const P p=o+d*t[i];const double hide=cover(p,d,t[i],pixel);P f=normal(p);if(f.dot(d)>0)f=f*-1.;const double c=std::abs(f.dot(d)),m=1-c;
                FormVeil rib,q;rib.t=t[i]-.02;rib.share=std::min(.995,hide);rib.flat=f;rib.colour=stone*.94;rib.rough=.8;rib.metal=0;const bool inside=rho(o+d*(t[i]-1))<a;q.t=t[i];q.flat=f;q.share=std::min(.96,.10+.86*m*m*m*m*m);q.colour={.93,.95,.94};q.metal=1;q.rough=.05;      // the ribs stand inside the glass
                if(!inside){out[k++]=q;rib.t=t[i]+.02;}if(hide>.002)out[k++]=rib;if(inside)out[k++]=q;}return k;}
        for(int i=0;i<n;++i){
            FormVeil q;q.t=t[i];q.flat=normal(o+d*t[i]);if(q.flat.dot(d)>0)q.flat=q.flat*-1.;const double c=std::abs(q.flat.dot(d)),m=1-c;
            q.share=std::min(.96,.10+.86*m*m*m*m*m);q.colour={.93,.95,.94};q.metal=1;q.rough=.05;out[i]=q;      // two faces of a pane at a right angle: 8 %, and 2 % dust
        }
        return n;
    }
    double open(P o,P d,double from,double far)const override{double t[4],k=1;const int n=cross(o,d,from,far,t,4);for(int i=0;i<n;++i){const double c=std::abs(normal(o+d*t[i]).dot(d)),m=1-c;k*=.88*(1-m*m*m*m*m);}return k;}
};
// The wheel's glass roof between the side walls (inner half of an elliptic torus) and its river (a cylinder whose level sinks at every weir). Thin layers.
struct Turned final:Form {
    using D=civ::sky::Drift;
    bool water;double c=1630,a=117,b=234,w=24;
    explicit Turned(bool wet):water(wet){const double R=wet?1756:1632,y=wet?w:b;lo={-R,-y-.1,-R};hi={R,y+.1,R};}
    static double depth(P p){double q=std::atan2(p.x,p.z)/(2*M_PI);q-=std::floor(q);const int n=D::pieces_;return D::level((int(std::floor(q*n-.5))+n)%n);}
    struct Bay {double s0=std::sin(2*M_PI*21/D::pieces_),c0=std::cos(2*M_PI*21/D::pieces_),s1=std::sin(2*M_PI*22/D::pieces_),c1=std::cos(2*M_PI*22/D::pieces_);};static const Bay& bay(){static const Bay q;return q;}      // the two planes the bay lies between: no angle has to be worked out
    static bool raised(P p){const Bay& q=bay();return p.x*q.c0-p.z*q.s0>0&&p.z*q.s1-p.x*q.c1>0;}      // the bay renewed eight years ago stands 16 m higher
    // Drift::level increments after pieces 9,29,...,109. Test the
    // original angular sectors with half planes, falling back to the
    // original floor(atan2()) right on a boundary.
    static bool inReach(P p,int s,double L){
        struct Sectors {
            double sn[D::spokes_],cs[D::spokes_];
            Sectors(){
                constexpr int span=D::pieces_/D::spokes_;
                for(int j=0;j<D::spokes_;++j){
                    const double a_=2*M_PI*(j*span-span/2+.5)/D::pieces_;
                    sn[j]=std::sin(a_);cs[j]=std::cos(a_);
                }
            }
        };
        static const Sectors q;
        const int j=s+1==D::spokes_?0:s+1;
        const double left=p.x*q.cs[s]-p.z*q.sn[s],right=p.z*q.sn[j]-p.x*q.cs[j];
        const double tol=1e-10*(1+std::abs(p.x)+std::abs(p.z));
        if(left>tol&&right>tol)return true;
        if(left< -tol||right< -tol)return false;
        return std::abs(depth(p)-L)<.01;
    }
    double f(P o,P d,double t)const{const P p=o+d*t;const double r=std::hypot(p.x,p.z)-c,y=p.y/b,h=raised(p)?a+16:a;return r*r/(h*h)+y*y-1;}
    // Glass and air call this on the very same eye ray. The clip at
    // the sides is different, so only reuse exact clipped intervals.
    struct RoofRecord {
        P o,d;double lo,hi,c,a,b,t[6];int limit,n;
    };
    int eyeCross(P o,P d,double from,double far,double* out,int most)const{
        static thread_local RoofRecord prior{};
        return solve(o,d,from,far,out,most,most>0&&most<=6?&prior:nullptr);
    }
    int cross(P o,P d,double from,double far,double* out,int most)const{
        return solve(o,d,from,far,out,most,nullptr);
    }
    int solve(P o,P d,double from,double far,double* out,int most,RoofRecord* memo)const{
        int n=0;const double A=d.x*d.x+d.z*d.z,B=o.x*d.x+o.z*d.z,C=o.x*o.x+o.z*o.z;if(A<1e-14)return 0;
        if(water){
            for(int s=0;s<D::spokes_&&n<most;++s){
                const double L=-.6-.5*s,R=D::rim-L,q=B*B-A*(C-R*R);if(q<=0)continue;const double e=std::sqrt(q);
                for(double t:{(-B-e)/A,(-B+e)/A}){if(t<=from||t>=far||n>=most)continue;const P p=o+d*t;if(std::abs(p.y)<w&&inReach(p,s,L))out[n++]=t;}
            }
            std::sort(out,out+n);return n;
        }
        double s0=from,s1=far;
        if(std::abs(d.y)>1e-12){double s=(-b-o.y)/d.y,e=(b-o.y)/d.y;if(s>e)std::swap(s,e);s0=std::max(s0,s);s1=std::min(s1,e);}else if(std::abs(o.y)>b)return 0;
        const double R=c+.01,q=B*B-A*(C-R*R);if(q<=0)return 0;const double e=std::sqrt(q);s0=std::max(s0,(-B-e)/A);s1=std::min(s1,(-B+e)/A);if(!(s0<s1))return 0;
        if(memo&&memo->limit&&(memo->n<memo->limit||memo->limit>=most)&&
           memo->lo==s0&&memo->hi==s1&&memo->c==c&&memo->a==a&&memo->b==b&&
           memo->o.x==o.x&&memo->o.y==o.y&&memo->o.z==o.z&&
           memo->d.x==d.x&&memo->d.y==d.y&&memo->d.z==d.z){
            n=std::min(memo->n,most);
            for(int i=0;i<n;++i)out[i]=memo->t[i];
            return n;
        }
        // Every ray that leaves a floor asks this, shadow rays too: four steps at a time, no angle, no hypot. Same steps as before, the crossing itself found by false position.
        const int steps=std::clamp(int((s1-s0)/35),24,120);const Bay& by=bay();const double low=1/(a*a),tall=1/((a+16)*(a+16)),flat_=1/(b*b),wide_=(s1-s0)/steps;alignas(32) double v[124];
        // The entire roof lies outside c-a-16. The inner cylinder is
        // convex, so any complete interval inside has positive samples.
        // Retain a true positive sample at either end for root refinement.
        int skipLo=steps+1,skipHi=0;
        if(steps>=40&&s0>=0&&s1<1e6&&C<1e12&&A>.000001&&A<4){
            const double r=c-a-17,h=B*B-A*(C-r*r);
            if(h>0){
                const double e0=std::sqrt(h);
                const double u=std::max(s0,(-B-e0)/A),v_=std::min(s1,(-B+e0)/A);
                if(u<v_){
                    skipLo=(int((u-s0)/wide_)+5)&~3;
                    skipHi=int((v_-s0)/wide_)&~3;
                }
            }
        }
        unsigned inside[4]={};
        {const __m256d ox=_mm256_set1_pd(o.x),oy=_mm256_set1_pd(o.y),oz=_mm256_set1_pd(o.z),dx=_mm256_set1_pd(d.x),dy=_mm256_set1_pd(d.y),dz=_mm256_set1_pd(d.z),zero=_mm256_setzero_pd(),mid=_mm256_set1_pd(c),kl=_mm256_set1_pd(low),kt=_mm256_set1_pd(tall),kf=_mm256_set1_pd(flat_),one=_mm256_set1_pd(1),at0=_mm256_set1_pd(s0),w_=_mm256_set1_pd(wide_);__m256d i_=_mm256_set_pd(3,2,1,0);
            for(int i=0;i<=steps;i+=4,i_=_mm256_add_pd(i_,_mm256_set1_pd(4))){
                if(i>=skipLo&&i<skipHi)continue;
                const __m256d t=_mm256_add_pd(at0,_mm256_mul_pd(w_,i_)),x=_mm256_add_pd(ox,_mm256_mul_pd(dx,t)),y=_mm256_add_pd(oy,_mm256_mul_pd(dy,t)),z=_mm256_add_pd(oz,_mm256_mul_pd(dz,t)),r=_mm256_sub_pd(_mm256_sqrt_pd(_mm256_add_pd(_mm256_mul_pd(x,x),_mm256_mul_pd(z,z))),mid);
                const __m256d in=_mm256_and_pd(_mm256_cmp_pd(_mm256_sub_pd(_mm256_mul_pd(x,_mm256_set1_pd(by.c0)),_mm256_mul_pd(z,_mm256_set1_pd(by.s0))),zero,_CMP_GT_OQ),_mm256_cmp_pd(_mm256_sub_pd(_mm256_mul_pd(z,_mm256_set1_pd(by.s1)),_mm256_mul_pd(x,_mm256_set1_pd(by.c1))),zero,_CMP_GT_OQ));
                const __m256d value=_mm256_sub_pd(_mm256_add_pd(_mm256_mul_pd(_mm256_mul_pd(r,r),_mm256_blendv_pd(kl,kt,in)),_mm256_mul_pd(_mm256_mul_pd(y,y),kf)),one);
                _mm256_store_pd(v+i,value);
                const unsigned mask=_mm256_movemask_pd(_mm256_cmp_pd(value,zero,_CMP_LT_OQ));
                inside[i>>5]|=mask<<(i&31);
            }
        }
        const auto g=[&](double t){const double x=o.x+d.x*t,y=o.y+d.y*t,z=o.z+d.z*t,r=std::sqrt(x*x+z*z)-c;return r*r*(x*by.c0-z*by.s0>0&&z*by.s1-x*by.c1>0?tall:low)+y*y*flat_-1;};
        // Adjacent sign changes in increasing sample order. In
        // particular, -0.0 stays outside just as with the old comparison.
        for(int word=0;word<=steps/32&&n<most;++word){
            const unsigned flags=inside[word];
            const unsigned prior=word?inside[word-1]>>31:flags&1u;
            for(unsigned change=flags^((flags<<1)|prior);change&&n<most;change&=change-1){
                const int i=word*32+__builtin_ctz(change);
                if(i>steps)break;
                double u=s0+wide_*(i-1),e_=s0+wide_*i,fu=v[i-1],fe=v[i];int side=0;
            for(int j=0;j<60&&e_-u>1e-6;++j){double m=j%4==3?(u+e_)/2:u+(e_-u)*(fu/(fu-fe));if(!(m>u&&m<e_))m=(u+e_)/2;const double fm=g(m);if(std::abs(fm)<1e-13){u=e_=m;break;}if((fm<0)==(v[i-1]<0)){u=m;fu=fm;if(side==1)fe*=.5;side=1;}else{e_=m;fe=fm;if(side==2)fu*=.5;side=2;}}
                out[n++]=(u+e_)/2;
            }
        }
        if(memo){
            memo->o=o;memo->d=d;memo->lo=s0;memo->hi=s1;
            memo->c=c;memo->a=a;memo->b=b;memo->limit=most;memo->n=n;
            for(int i=0;i<n;++i)memo->t[i]=out[i];
        }
        return n;
    }
    P normal(P p)const{
        const double r=std::max(1e-9,std::hypot(p.x,p.z));if(!water){const double h=raised(p)?a+16:a,k=(r-c)/(h*h)/r;return P{p.x*k,p.y/(b*b),p.z*k}.unit();}
        const double q=std::atan2(p.x,p.z)*1750,s=.022*std::sin(q*1.3+p.y*.7)+.017*std::sin(q*2.9-p.y*2.1)+.012*std::sin(p.y*4.7+q*.9);return (P{-p.x/r,.6*s,-p.z/r}+P{p.z/r,0,-p.x/r}*s).unit();
    }
    // The river is a real surface: the engine mirrors the city only in surfaces, a thin layer gets the sky alone.
    bool trace(P o,P d,double from,double far,double pixel,FormHit& h)const override{
        if(!water)return false;double t[4];if(!cross(o,d,from,far,t,4))return false;const P p=o+d*t[0];const double r=std::max(1e-9,std::hypot(p.x,p.z));const P in{-p.x/r,0,-p.z/r};const double side=in.dot(d)>0?-1:1;
        const double calm=1/(1+t[0]*pixel*25);h.t=t[0];h.flat=in*side;h.normal=((in+(normal(p)-in)*calm)*side).unit();if(h.normal.dot(d)>0)h.normal=h.flat;h.colour={.022,.040,.034};h.glow={0,0,0};h.rough=.04+.10*(1-calm);h.metal=0;return true;
    }
    bool blocks(P o,P d,double from,double far,double)const override{double t[4];return water&&cross(o,d,from,far,t,1)>0;}
    int veils(P o,P d,double from,double far,double,FormVeil* out,int most)const override{
        if(water)return 0;double t[4];const int n=eyeCross(o,d,from,far,t,std::min(most,4));
        for(int i=0;i<n;++i){
            FormVeil q;q.t=t[i];q.flat=normal(o+d*t[i]);if(q.flat.dot(d)>0)q.flat=q.flat*-1.;const double e=1-std::abs(q.flat.dot(d)),m=e*e*e*e*e;q.rough=.05;
            if(water){q.share=std::min(.985,.86+.125*m);q.colour={.022,.040,.034};}else if(raised(o+d*t[i])){q.share=std::min(.96,.12+.84*m);q.colour={.62,.86,.72};q.metal=1;}else{q.share=std::min(.96,.035+.92*m);q.colour={.93,.95,.94};q.metal=1;}
            out[i]=q;
        }
        return n;
    }
    double open(P o,P d,double from,double far)const override{if(water)return 1;double t[4],k=1;const int n=cross(o,d,from,far,t,4);for(int i=0;i<n;++i){const double e=1-std::abs(normal(o+d*t[i]).dot(d));k*=(water?.14:.93)*(1-e*e*e*e*e);}return k;}
};
// Everything that grows in a place: the maker's own beds, planted. Single leaves in a lattice inside many small bodies; far away the lattice gets coarser, never finer than a pixel.
// A search tree with eight children a node, gathered from a tree of two. Boxes are widened a hair to floats, so nothing the old tree finds is missed; the leaf itself is tested as before.
struct Wide8 {
    struct alignas(32) Node {float lo[3][8],hi[3][8];int to[8];};      // to >= 0: node here; < 0: leaf ~to of the old tree; empty places have lo > hi
    std::vector<Node> node;
    static bool on(){static const bool yes=[]{const char* e=std::getenv("PERI_CIV_WIDEFORMS");return e&&std::atoi(e)>0;}();return yes;}
    template<class Old> void make(const std::vector<Old>& old){node.clear();if(!old.empty()&&on())gather(old,0);}
    static double at_(const P& p,int k){return k==0?p.x:k==1?p.y:p.z;}
    static double at_(const float* p,int k){return p[k];}
    template<class Old> static double lo(const Old& q,int k){return at_(q.lo,k);}
    template<class Old> static double hi(const Old& q,int k){return at_(q.hi,k);}
    template<class Old> int gather(const std::vector<Old>& old,int root){
        int c[8],n=0;c[n++]=root;
        while(n<8){int best=-1;double most=-1;for(int i=0;i<n;++i){const Old& q=old[size_t(c[i])];if(q.b<0)continue;const double x=hi(q,0)-lo(q,0),y=hi(q,1)-lo(q,1),z=hi(q,2)-lo(q,2),s=x*y+y*z+z*x;if(s>most){most=s;best=i;}}if(best<0)break;const Old q=old[size_t(c[best])];c[best]=q.a;c[n++]=q.b;}
        const int me=int(node.size());node.push_back({});for(int i=0;i<8;++i){int to=-1;if(i<n)to=old[size_t(c[i])].b<0?~c[i]:gather(old,c[i]);Node& q=node[size_t(me)];q.to[i]=to;for(int k=0;k<3;++k){const double l=i<n?lo(old[size_t(c[i])],k):0,h=i<n?hi(old[size_t(c[i])],k):0;q.lo[k][i]=i<n?std::nextafterf(std::nextafterf(float(l),-1e38f),-1e38f):1e30f;q.hi[k][i]=i<n?std::nextafterf(std::nextafterf(float(h),1e38f),1e38f):-1e30f;}}
        return me;
    }
    // use(leaf of the old tree) true: stop. far may shrink on the way. Nearest children first is not needed for right answers; the order helps a search for the nearest.
    template<class Use> void walk(P o,P d,double from,const double& far,Use use)const{
        if(node.empty())return;const auto inv=[](double e){return 1/(std::abs(e)<1e-14?1e-14:e);};const double iv[3]={inv(d.x),inv(d.y),inv(d.z)},ov[3]={o.x,o.y,o.z};__m256d I[3],O[3];for(int k=0;k<3;++k){I[k]=_mm256_set1_pd(iv[k]);O[k]=_mm256_set1_pd(ov[k]);}
        struct Wait {int to;double t;};Wait st[256];int n=0;st[n++]={0,from};const __m256d F=_mm256_set1_pd(from),slack=_mm256_set1_pd(1e-6);
        while(n){const Wait w=st[--n];if(w.t>far+1e-6)continue;if(w.to<0){if(use(~w.to))return;continue;}const Node& q=node[size_t(w.to)];double at[8];int bits=0;const __m256d E=_mm256_set1_pd(far);
            for(int half=0;half<2;++half){__m256d a=F,b=E;for(int k=0;k<3;++k){const __m256d l=_mm256_mul_pd(_mm256_sub_pd(_mm256_cvtps_pd(_mm_load_ps(q.lo[k]+4*half)),O[k]),I[k]),h=_mm256_mul_pd(_mm256_sub_pd(_mm256_cvtps_pd(_mm_load_ps(q.hi[k]+4*half)),O[k]),I[k]);a=_mm256_max_pd(a,_mm256_min_pd(l,h));b=_mm256_min_pd(b,_mm256_max_pd(l,h));}
                bits|=_mm256_movemask_pd(_mm256_cmp_pd(a,_mm256_add_pd(b,slack),_CMP_LE_OQ))<<(4*half);_mm256_storeu_pd(at+4*half,a);}
            const int first=n;while(bits){const int i=__builtin_ctz(unsigned(bits));bits&=bits-1;if(q.lo[0][i]>q.hi[0][i])continue;Wait e{q.to[i],at[i]};int j=n++;while(j>first&&st[j-1].t<e.t){st[j]=st[j-1];--j;}st[j]=e;}}      // farthest at the bottom
    }
};
// The same search with small boxes: each side is at + step * (0..255), never inside the true box. A leaf names its bodies itself: ~(first * 8 + bodies - 1).
struct Small8 {
    struct Node {float at[3],step[3];std::uint8_t box[6][8];int to[8];};static_assert(sizeof(Node)==104);static constexpr int none=-2147483647-1;
    std::vector<Node> node;
    static float side(const Node& q,int s,int i){const int k=s%3;return q.at[k]+q.step[k]*float(q.box[s][i]);}
    template<class Old> void make(const std::vector<Old>& old){node.clear();if(!old.empty())gather(old,0);node.shrink_to_fit();}
    template<class Old> int gather(const std::vector<Old>& old,int root){
        int c[8],n=0;c[n++]=root;
        while(n<8){int best=-1;double most=-1;for(int i=0;i<n;++i){const Old& q=old[size_t(c[i])];if(q.b<0)continue;const double x=double(q.hi[0])-q.lo[0],y=double(q.hi[1])-q.lo[1],z=double(q.hi[2])-q.lo[2],s=x*y+y*z+z*x;if(s>most){most=s;best=i;}}if(best<0)break;const Old q=old[size_t(c[best])];c[best]=q.a;c[n++]=q.b;}
        const int me=int(node.size());node.push_back({});Node w{};
        for(int i=0;i<8;++i)w.to[i]=none;
        for(int k=0;k<3;++k){float lo[8],hi[8],L=1e38f,H=-1e38f;for(int i=0;i<n;++i){const Old& q=old[size_t(c[i])];lo[i]=std::nextafterf(std::nextafterf(q.lo[k],-1e38f),-1e38f);hi[i]=std::nextafterf(std::nextafterf(q.hi[k],1e38f),1e38f);L=std::min(L,lo[i]);H=std::max(H,hi[i]);}
            w.at[k]=L;w.step[k]=std::max((H-L)/255.f,1e-12f);while(w.at[k]+w.step[k]*255.f<H)w.step[k]=std::nextafterf(w.step[k]*1.0000001f,1e38f);
            for(int i=0;i<n;++i){int a=std::clamp(int((lo[i]-L)/w.step[k])+1,0,255),b=std::clamp(int((hi[i]-L)/w.step[k])-1,0,255);w.box[k][i]=std::uint8_t(a);while(a>0&&side(w,k,i)>lo[i])w.box[k][i]=std::uint8_t(--a);w.box[k+3][i]=std::uint8_t(b);while(b<255&&side(w,k+3,i)<hi[i])w.box[k+3][i]=std::uint8_t(++b);
                if(side(w,k,i)>lo[i]||side(w,k+3,i)<hi[i]){std::fprintf(stderr,"GREEN FAULT: a box is smaller than what it holds\n");std::abort();}}}
        for(int i=0;i<n;++i){const Old q=old[size_t(c[i])];w.to[i]=q.b<0?~(q.a*8-q.b-1):gather(old,c[i]);}
        node[size_t(me)]=w;return me;
    }
    // use(first body, how many) true: stop. far may shrink on the way.
    template<class Use> void walk(P o,P d,double from,const double& far,Use use)const{
        if(node.empty())return;const auto inv=[](double e){return 1/(std::abs(e)<1e-14?1e-14:e);};const double iv[3]={inv(d.x),inv(d.y),inv(d.z)},ov[3]={o.x,o.y,o.z};__m256d I[3],O[3];for(int k=0;k<3;++k){I[k]=_mm256_set1_pd(iv[k]);O[k]=_mm256_set1_pd(ov[k]);}
        struct Wait {int to;double t;};Wait st[256];int n=0;st[n++]={0,from};const __m256d F=_mm256_set1_pd(from),slack=_mm256_set1_pd(1e-6);
        while(n){const Wait w=st[--n];if(w.t>far+1e-6)continue;if(w.to<0){const int e=~w.to;if(use(e>>3,(e&7)+1))return;continue;}const Node& q=node[size_t(w.to)];double at[8];int bits=0;const __m256d E=_mm256_set1_pd(far);__m256 s[6];
            for(int k=0;k<6;++k)s[k]=_mm256_add_ps(_mm256_set1_ps(q.at[k%3]),_mm256_mul_ps(_mm256_set1_ps(q.step[k%3]),_mm256_cvtepi32_ps(_mm256_cvtepu8_epi32(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(q.box[k]))))));
            for(int half=0;half<2;++half){const auto wide=[&](const __m256& v){return _mm256_cvtps_pd(half?_mm256_extractf128_ps(v,1):_mm256_castps256_ps128(v));};__m256d a=F,b=E;for(int k=0;k<3;++k){const __m256d l=_mm256_mul_pd(_mm256_sub_pd(wide(s[k]),O[k]),I[k]),h=_mm256_mul_pd(_mm256_sub_pd(wide(s[k+3]),O[k]),I[k]);a=_mm256_max_pd(a,_mm256_min_pd(l,h));b=_mm256_min_pd(b,_mm256_max_pd(l,h));}
                bits|=_mm256_movemask_pd(_mm256_cmp_pd(a,_mm256_add_pd(b,slack),_CMP_LE_OQ))<<(4*half);_mm256_storeu_pd(at+4*half,a);}
            const int first=n;while(bits){const int i=__builtin_ctz(unsigned(bits));bits&=bits-1;if(q.to[i]==none)continue;Wait e{q.to[i],at[i]};int j=n++;while(j>first&&st[j-1].t<e.t){st[j]=st[j-1];--j;}st[j]=e;}}
    }
};
struct Green final:Form {
    struct Bush {float c[3],r,tall,b[3];unsigned seed;int kind;};              // kind 0: leaves within an ellipsoid c, r wide, tall high along the axis b (up of its bed: towards the axis in a wheel); 1: stem from c to b, radius r
    struct Node {float lo[3],hi[3];int a,b;};
    std::vector<Bush> all;std::vector<Node> node;
    Small8 small_;struct Way {float x,y,z;};struct Short {float c[3],r,tall;unsigned seed,way;};static_assert(sizeof(Short)==28);      // way: which entry of ways is b, the kind in its two highest bits
    std::vector<Short> body_;std::vector<Way> ways;
    Bush whole(size_t i)const{const Short& s=body_[i];const Way& w=ways[s.way&0x3fffffffu];return {{s.c[0],s.c[1],s.c[2]},s.r,s.tall,{w.x,w.y,w.z},s.seed,int(s.way>>30)};}
    void shorten(){std::map<std::array<unsigned,3>,unsigned> known;body_.reserve(all.size());for(const Bush& q:all){unsigned at;const auto fresh=[&]{ways.push_back({q.b[0],q.b[1],q.b[2]});return unsigned(ways.size()-1);};
            if(q.kind)at=fresh();else{std::array<unsigned,3> k;std::memcpy(k.data(),q.b,12);const auto it=known.find(k);if(it!=known.end())at=it->second;else{at=fresh();known.emplace(k,at);}}
            body_.push_back({{q.c[0],q.c[1],q.c[2]},q.r,q.tall,q.seed,at|unsigned(q.kind)<<30});}
        if(ways.size()>=0x40000000u||body_.size()>=0x0fffffffu){std::fprintf(stderr,"GREEN FAULT: too many plants\n");std::abort();}ways.shrink_to_fit();std::vector<Bush>().swap(all);std::vector<Node>().swap(node);}
    static double rnd(unsigned a,unsigned b=0){return civ::skin::rnd(int(a),int(b),7);}
    P up{0,1,0};
    void bush(P c,double r,double tall,unsigned seed){all.push_back({{float(c.x),float(c.y),float(c.z)},float(r),float(tall),{float(up.x),float(up.y),float(up.z)},seed,0});}
    void stem(P a,P b,double r,unsigned seed){all.push_back({{float(a.x),float(a.y),float(a.z)},float(r),0,{float(b.x),float(b.y),float(b.z)},seed,1});}
    // Land under one cover. care 3: meadow; 4: a wood with edge, ferns and a path; 5 grain, 6 leaf vegetables, 7 tall crop, 8 orchard. Sorts 40..49: grasses (blades), see foliage().
    static double swell(double x,double z,unsigned k){const double a=std::floor(x),b=std::floor(z),u=x-a,v=z-b,p=u*u*(3-2*u),q=v*v*(3-2*v);const auto at=[&](int i,int j){return rnd(unsigned(int(a)+i)*7919u+k,unsigned(int(b)+j));};return (at(0,0)*(1-p)+at(1,0)*p)*(1-q)+(at(0,1)*(1-p)+at(1,1)*p)*q;}
    void tree(P foot,P a,P b,double H,unsigned s,civ::Dice& d){
        const auto off=[&](double x,double y,double z){return a*x+up*y+b*z;};const auto draw1_=d.of(-.4,.4);const auto draw0_=d.of(-.4,.4);const P top=foot+off(draw1_,H*.6,draw0_);stem(foot-up*.1,top,.03+.016*H,s);const int n=int(7+H*.8);
        for(int i=0;i<n;++i){const double q=2*M_PI*d.of(0,1),R=H*.27*std::sqrt(d.of(0,1)),y=d.of(.42,.95);const P c=foot+off(R*std::cos(q)*(1.35-y),H*y,R*std::sin(q)*(1.35-y));stem(top-up*(d.of(0,.25)*H),c,.012+.004*H,s);const auto draw4_=H*d.of(.11,.17);const auto draw3_=H*d.of(.07,.12);const auto draw2_=s+unsigned(d.of(0,999));bush(c,draw4_,draw3_,draw2_);}
    }
    void land(const civ::Bed& q,P at,P u,P w,unsigned key){
        const double X=u.size(),Z=w.size();const P a=u*(1/X),b=w*(1/Z);civ::Dice d(key*7919ull+23);const auto off=[&](double x,double y,double z){return a*x+up*y+b*z;};const int kind=int(q.care+.5f);const auto s_=[&](int sort){return unsigned(sort)*1000u+unsigned(d.of(0,999));};
        const P o=at;const double px=o.dot(a),pz=o.dot(b);                       // patches run on from bed to bed
        const auto grass=[&](double step,double low){for(double x=-X+step*.3;x<X;x+=step)for(double z=-Z+std::min(Z,step*.3);z<Z;z+=step){const double e=std::min(X-.25,std::max(-X+.25,x+d.of(-.3,.3)*step)),f=std::min(Z-.25,std::max(-Z+.25,z+d.of(-.3,.3)*step)),n=swell((px+e)/9,(pz+f)/9,3),m=swell((px+e)/5,(pz+f)/5,11);
                const double tall=low*(.5+1.5*n*n)*d.of(.8,1.2);bush(at+off(e,tall*.5,f),step*d.of(.68,.9),tall,s_(m>.70?44+int(n*2.99):40+int(3.99*swell((px+e)/14,(pz+f)/14,29))));}};
        if(kind==3){grass(1.1,.30);if(q.headroom>8)for(double x=-X+1.5;x<X-1;x+=d.of(3,6)){const double f=d.of(-.5,.5)*Z,n=swell((px+x)/17,(pz+f)/17,51);if(n>.64)tree(at+off(x,0,f),a,b,d.of(4.5,11),(30u+unsigned(n*50)%5)*1000u,d);else if(n>.56)for(int i=0;i<3;++i){const double r=d.of(.5,1.1);const auto draw6_=x+d.of(-.6,.6);const auto draw5_=f+d.of(-.6,.6);bush(at+off(draw6_,r*.6,draw5_),r,r*.9,s_(int(n*400)%12));}}return;}
        if(kind==4){const auto way=[&](double x){return 9*std::sin(34*(x+X)/(2*X)*.33);};
            for(double x=-X+2;x<X-1;x+=5)for(double z=-Z+2;z<Z-1;z+=5){const double e=x+d.of(-1.6,1.6),f=z+d.of(-1.6,1.6),edge=std::min({Z-std::abs(f),std::abs(f-way(e))+1.5});if(std::abs(f-way(e))<2.2||d.odds(.10)||e>X-.8||e<-X+.8||std::abs(f)>Z-.8)continue;const double H=std::min(q.headroom*.95,d.of(10,18.5)*std::min(1.,.42+edge*.085)),n=swell((px+e)/22,(pz+f)/22,51);tree(at+off(e,0,f),a,b,H,(30u+unsigned(d.odds(.75)?int(n*4.99):int(d.of(0,4.99))))*1000u,d);}
            for(double x=-X+.6;x<X;x+=1.25)for(double z=-Z+.6;z<Z;z+=1.25){const double e=std::min(X-.3,x+d.of(-.5,.5)),f=std::min(Z-.3,z+d.of(-.5,.5)),far_=std::abs(f-way(e)),edge=Z-std::abs(f);if(far_<1.5)continue;const double n=swell((px+e)/7,(pz+f)/7,5);const bool rim=edge<3.4||far_<2.8;if(!rim&&n<.36)continue;const double r=rim?d.of(.6,1.25):d.of(.45,.85),tall=rim?d.of(.4,1.2):d.of(.2,.55);bush(at+off(e,tall*.55,f),r,tall,s_(rim?int(n*11.9):1+2*int(n*5.9)));}
            return;}
        if(kind==5){for(double x=-X+.4;x<X;x+=.95)for(double z=-Z+.4;z<Z;z+=.95){const auto draw10_=std::min(X-.3,x+d.of(-.1,.1));const auto draw9_=std::min(Z-.3,z+d.of(-.1,.1));const auto draw8_=at+off(draw10_,.36,draw9_);const auto draw7_=.42*d.of(.88,1.1);bush(draw8_,.74,draw7_,s_(47));}return;}
        if(kind==8){grass(1.2,.16);const unsigned s=(30u+unsigned(d.of(0,4.99)))*1000u;for(double x=-X+2.6;x<X-2;x+=5.2)for(double z=-Z+2.6;z<Z-2;z+=5.2)if(!d.odds(.06)){const auto draw14_=x+d.of(-.2,.2);const auto draw13_=z+d.of(-.2,.2);const auto draw12_=at+off(draw14_,0,draw13_);const auto draw11_=d.of(3.8,5.4);tree(draw12_,a,b,draw11_,s,d);}return;}
        const double row=kind==6?.95:1.25,step=kind==6?.72:.8;for(double z=-Z+row*.5;z<Z;z+=row)for(double x=-X+.4;x<X;x+=step){if(d.odds(.05))continue;const double r=kind==6?d.of(.26,.36):d.of(.38,.5),tall=kind==6?r*.75:d.of(.8,1.05);const auto draw16_=x+d.of(-.06,.06);const auto draw15_=z+d.of(-.05,.05);bush(at+off(draw16_,tall*.9,draw15_),r,tall,s_(kind==6?48:41));}
    }
    void plant(const civ::Bed& q,P at,P u,P w,unsigned key){                   // at: middle of the soil; u, w: half sizes along and across
        const double X=u.size(),Z=w.size(),head=q.headroom,area=4*X*Z;if(!(q.soil>0)||area<.05)return;if(q.care>2.5f){land(q,at,u,w,key);return;}civ::Dice d(key*7919ull+11);const P a=u*(1/X),b=w*(1/Z);const auto off=[&](double x,double y,double z){return a*x+up*y+b*z;};
        const double step=std::max(.32,std::min(1.1,Z*1.3));const int kinds=int(d.of(1,3.99));const unsigned sort[3]={unsigned(d.of(0,11.99)),unsigned(d.of(0,11.99)),unsigned(d.of(0,11.99))};
        for(double x=-X+step*.4;x<X;x+=step*d.of(.7,1.2))for(double z=-Z+std::min(Z,step*.45);z<Z;z+=step*d.of(.8,1.2)){if(d.odds(.10))continue;const unsigned s=sort[int(d.of(0,kinds-.01))];const double r=step*d.of(.45,.8),tall=std::min(head*.4,step*d.of(.35,1.0));bush(at+off(x,tall*.55,z),r,tall,s*1000u+unsigned(d.of(0,999)));}
        if(q.soil>.6&&head>4&&Z>.9)for(double x=-X+d.of(1,2.5);x<X-.8;x+=d.of(3.5,7)){                                        // small trees
            const double H=std::min(head*.9,d.of(3.2,8));const P foot=at+a*x+b*d.of(-.3,.3)*Z;const double leanX=d.of(-.25,.25),leanZ=d.of(-.25,.25);const P top=foot+off(leanX,H*.55,leanZ);const unsigned s=(30u+unsigned(d.of(0,4.99)))*1000u;stem(foot-up*.1,top,.035+.012*H,s);const int n=int(5+H);
            for(int i=0;i<n;++i){const double q_=2*M_PI*d.of(0,1),R=H*.24*std::sqrt(d.of(0,1));const P c=foot+off(R*std::cos(q_),H*d.of(.5,.93),R*std::sin(q_));stem(top-up*(d.of(0,.2)*H),c,.016+.003*H,s);const auto draw19_=H*d.of(.10,.17);const auto draw18_=H*d.of(.07,.12);const auto draw17_=s+unsigned(d.of(0,999));bush(c,draw19_,draw18_,draw17_);}}
        if(q.hangs)for(int side=0;side<2;++side){const bool both=q.side>3.5,plus=q.side>2.5&&q.side<3.5,minus=q.side<2.5;if(!(both||(side?plus:minus)))continue;const unsigned s=(20u+unsigned(d.of(0,5.99)))*1000u;const double most=std::min(q.side>1?4.5:1.7,head*1.2);double fall=most*d.of(.3,1);
            for(double x=-X+.1;x<X;x+=d.of(.16,.30)){fall=std::clamp(fall+most*d.of(-.25,.25),.15,most);if(d.odds(.12))continue;const P o=at+a*x+b*((side?1:-1)*(Z+.10));for(double y=0;y<fall;y+=.34){const auto draw23_=d.of(-.04,.04);const auto draw22_=d.of(-.04,.04);const auto draw21_=o+off(draw23_,.05-y,draw22_);const auto draw20_=s+unsigned(d.of(0,999));bush(draw21_,.17*(1-.5*y/fall),.24,draw20_);}}}
        if(up.y>.9999&&!q.hangs&&area>2){                                          // dark soil just above the bed's own, and low leaves along its edge
            const P m=at+up*.012,e=a*X;all.push_back({{float(m.x),float(m.y),float(m.z)},float(Z),0,{float(e.x),float(e.y),float(e.z)},unsigned(key%100003u),2});
            for(int side=0;side<4;++side){const double far_=side<2?X:Z,rim=side<2?Z:X;for(double s=-far_+.12;s<far_-.05;s+=d.of(.22,.42)){if(d.odds(.22))continue;const double r=d.of(.12,.24);const double tall=d.of(.09,.20);const double in=rim-d.of(.06,.26);const double g=side%2?in:-in;const unsigned n=sort[int(d.of(0,kinds-.01))]*1000u+unsigned(d.of(0,999));bush(side<2?off(s,tall*.5,g)+at:off(g,tall*.5,s)+at,r,tall,n);}}}
    }
    void collect(const civ::Forest& f,int which,P at,P u,P v,P w,unsigned key,int deep=0){
        const civ::Part& q=f.part[size_t(which)];const auto turn=[&](P e){return u*e.x+v*e.y+w*e.z;};up=turn({0,1,0}).unit();int k=0;for(const civ::Bed& b:q.bed)if(!b.bare)plant(b,at+turn(b.at),turn(b.u*b.hx),turn(b.w*b.hz),key*31u+unsigned(++k));
        k=0;if(deep<12)for(const civ::Copy& c:q.copy)collect(f,c.part,at+turn(c.at),turn(c.u*c.sx),turn(c.v*c.sy),turn(c.w*c.sz),key*2654435761u+unsigned(++k)+c.seed,deep+1);
    }
    static void box(const Bush& q,float* l,float* h){if(q.kind==2){const float n=std::hypot(q.b[0],q.b[2]),e[3]={std::abs(q.b[0])+q.r*std::abs(q.b[2])/n,.004f,std::abs(q.b[2])+q.r*std::abs(q.b[0])/n};for(int i=0;i<3;++i)l[i]=q.c[i]-e[i],h[i]=q.c[i]+e[i];return;}for(int i=0;i<3;++i){if(q.kind){l[i]=std::min(q.c[i],q.b[i])-q.r;h[i]=std::max(q.c[i],q.b[i])+q.r;}else{const float e=std::sqrt(q.r*q.r+(q.tall*q.tall-q.r*q.r)*q.b[i]*q.b[i])*1.0001f;l[i]=q.c[i]-e;h[i]=q.c[i]+e;}}}
    int split(int a,int e){
        const int me=int(node.size());node.push_back({});Node n;for(int i=0;i<3;++i)n.lo[i]=1e30f,n.hi[i]=-1e30f;for(int i=a;i<e;++i){float l[3],h[3];box(all[size_t(i)],l,h);for(int k=0;k<3;++k)n.lo[k]=std::min(n.lo[k],l[k]),n.hi[k]=std::max(n.hi[k],h[k]);}
        if(e-a<=4){n.a=a;n.b=-(e-a);node[size_t(me)]=n;return me;}int k=0;for(int i=1;i<3;++i)if(n.hi[i]-n.lo[i]>n.hi[k]-n.lo[k])k=i;const int m=(a+e)/2;std::nth_element(all.begin()+a,all.begin()+m,all.begin()+e,[k](const Bush& x,const Bush& y){return x.c[k]<y.c[k];});
        n.a=split(a,m);n.b=split(m,e);node[size_t(me)]=n;return me;
    }
    explicit Green(const std::string& name,unsigned seed){
        const auto hold=Lent::gate();const auto lent=Lent::get<1>();civ::HouseKit& kit=*lent;const auto made=(civ::isMega(name)?civ::megaPieces(kit,name,{0,0,0},0,1,seed):civ::hungPieces(kit,name,{0,0,0},0,1,seed));
        if(made.size()==1)collect(kit.lib.f,made[0].part,{0,0,0},{1,0,0},{0,1,0},{0,0,1},seed);else for(size_t j_=0;j_<made.size();++j_){const civ::Copy& q=made[j_];collect(kit.lib.f,q.part,q.at,q.u*q.sx,q.v*q.sy,q.w*q.sz,seed*31u+unsigned(j_));}up={0,1,0};if(all.empty())bush({0,0,0},.01,.01,0);node.reserve(all.size());split(0,int(all.size()));small_.make(node);lo={node[0].lo[0],node[0].lo[1],node[0].lo[2]};hi={node[0].hi[0],node[0].hi[1],node[0].hi[2]};
        shorten();std::fprintf(stderr,"PERI_CIV: green of %s: %zu bodies of leaves and stems, %.0f MB (%zu ways, %zu nodes)\n",name.c_str(),body_.size(),(body_.size()*sizeof(Short)+ways.size()*sizeof(Way)+small_.node.size()*sizeof(Small8::Node))/1e6,ways.size(),small_.node.size());
    }
    static P colour(unsigned seed,double a,double b){                            // linear; sorts: 0..11 low plants, some in flower, 20..25 hanging, 30..34 trees
        static const P leaf[8]={{.045,.095,.025},{.070,.120,.030},{.035,.075,.035},{.095,.130,.040},{.055,.085,.050},{.040,.100,.045},{.080,.105,.025},{.060,.075,.030}},bloom[6]={{.62,.20,.24},{.70,.55,.12},{.62,.60,.55},{.34,.16,.48},{.66,.28,.10},{.55,.12,.10}};
        const unsigned sort=seed/1000;if(sort>=40){static const P blade[10]={{.060,.115,.030},{.075,.135,.034},{.110,.130,.046},{.048,.092,.030},{.062,.112,.032},{.070,.118,.034},{.085,.125,.040},{.33,.24,.09},{.10,.18,.09},{.06,.10,.03}};if(sort>43&&sort<47&&b<.13)return bloom[(sort*5+3)%6]*(.8+.4*a);return blade[sort-40]*(.65+.7*a);}const bool flowers=sort<12?sort%2==0:sort<26&&sort%3==0;if(flowers&&b<.16)return bloom[(sort*5+3)%6]*(.8+.4*a);return leaf[(sort*3+1)%8]*(.65+.75*a);
    }
    template<bool Any=false> bool leaves(const Bush& q,P o,P d,double from,double far,double pixel,FormHit& h)const{      // in the bush's own axes, y = its up
        const P v{q.b[0],q.b[1],q.b[2]};if(v.y>.99999)return foliage<Any>(q,o-P{q.c[0],q.c[1],q.c[2]},d,from,far,pixel,h);
        const P u=(std::abs(v.y)<.9?P{v.z,0,-v.x}:P{v.y,-v.x,0}).unit(),w=u.cross(v),e=o-P{q.c[0],q.c[1],q.c[2]};if(!foliage<Any>(q,{e.dot(u),e.dot(v),e.dot(w)},{d.dot(u),d.dot(v),d.dot(w)},from,far,pixel,h))return false;if(Any)return true;
        h.flat=h.normal=(u*h.normal.x+v*h.normal.y+w*h.normal.z).unit();return true;
    }
    // Leaves, three to a small cube. Each is a blade with a stalk end and a tip, .48 to 1.43 of the usual length, folded along its midrib, arched, turned its own way with the face more out and up than not.
    // One in twenty is brown and one in ten browning; young ones are paler; flowers are small and sit outside. Leaves are shorter than their cube, so only a rare tip is cut off.
    struct Askew {unsigned seed;P X,Y,Z;};
    static const Askew& askew(unsigned seed){thread_local Askew kept[64];thread_local bool full[64]={};const unsigned at=(seed*2654435769u)>>26;Askew& k=kept[at];if(full[at]&&k.seed==seed)return k;
        const double yaw=6.2832*rnd(seed,31),lean=.5+.35*rnd(seed,32),cy=std::cos(yaw),sy=std::sin(yaw),cl=std::cos(lean),sl=std::sin(lean);const P X=P{cy,sl*.7,sy}.unit(),Y0{-sl*cy+.45*sy,cl,-sl*sy-.45*cy},Y=(Y0-X*X.dot(Y0)).unit(),Z=X.cross(Y);k.seed=seed;k.X=X;k.Y=Y;k.Z=Z;full[at]=true;return k;}
    static __m256i draw8(__m256i a,unsigned b){__m256i h=_mm256_xor_si256(_mm256_mullo_epi32(a,_mm256_set1_epi32(int(0x9e3779b1u))),_mm256_set1_epi32(int(b*0x85ebca6bu^7u*0xc2b2ae35u)));h=_mm256_xor_si256(h,_mm256_srli_epi32(h,15));h=_mm256_mullo_epi32(h,_mm256_set1_epi32(0x2c1b3c6d));h=_mm256_xor_si256(h,_mm256_srli_epi32(h,12));h=_mm256_mullo_epi32(h,_mm256_set1_epi32(0x297a2d39));return _mm256_xor_si256(h,_mm256_srli_epi32(h,15));}
    static __m256 rnd8(__m256i a,unsigned b){return _mm256_mul_ps(_mm256_cvtepi32_ps(_mm256_srli_epi32(draw8(a,b),1)),_mm256_set1_ps(0x1p-31f));}
    // Which of three leaves in each of eight cubes may be met. Never says no to one that is met: every bound has a margin far above float's error. p, d: the ray in the cubes' axes, up: the plant's up in them.
    static void maybe8(unsigned seed,const int i[3][8],float cell,const float p[3],const float d[3],const float up[3],float kx,float ky,unsigned out[3]){
        const auto F=[](float x){return _mm256_set1_ps(x);};const auto load=[&](int k){return _mm256_loadu_si256(reinterpret_cast<const __m256i*>(i[k]));};const __m256i a=load(0),b=load(1),c=load(2);
        const auto mix=[&](unsigned s,__m256i x,__m256i y,__m256i z){return _mm256_xor_si256(_mm256_xor_si256(_mm256_set1_epi32(int(s)),_mm256_mullo_epi32(x,_mm256_set1_epi32(19349663))),_mm256_xor_si256(_mm256_mullo_epi32(y,_mm256_set1_epi32(83492791)),_mm256_mullo_epi32(z,_mm256_set1_epi32(50331653))));};
        const __m256i cube=mix(seed*73856093u,a,b,c);const __m256 twig=_mm256_add_ps(F(.40f),_mm256_mul_ps(F(.75f),rnd8(mix(seed*2246822519u,_mm256_srai_epi32(a,1),_mm256_srai_epi32(b,1),_mm256_srai_epi32(c,1)),21)));
        const __m256 at[3]={_mm256_cvtepi32_ps(a),_mm256_cvtepi32_ps(b),_mm256_cvtepi32_ps(c)};const float one=1/(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]);
        for(unsigned two=0;two<3;++two){const __m256i key=_mm256_add_epi32(cube,_mm256_set1_epi32(int(two*2654435769u)));const __m256 L=_mm256_min_ps(F(.72f),_mm256_mul_ps(F(.55f),_mm256_add_ps(F(.48f),_mm256_mul_ps(F(.95f),rnd8(key,10))))),a0=_mm256_mul_ps(F(.48f),L),a1=_mm256_sub_ps(F(1),_mm256_add_ps(a0,a0));
            __m256 u[3],w[3],along=F(0),my=F(0),rr=F(0);for(int k=0;k<3;++k){u[k]=_mm256_mul_ps(_mm256_add_ps(at[k],_mm256_add_ps(a0,_mm256_mul_ps(a1,rnd8(key,unsigned(k)+1)))),F(cell));w[k]=_mm256_sub_ps(u[k],F(p[k]));along=_mm256_add_ps(along,_mm256_mul_ps(w[k],F(d[k])));my=_mm256_add_ps(my,_mm256_mul_ps(u[k],F(up[k])));rr=_mm256_add_ps(rr,_mm256_mul_ps(u[k],u[k]));}
            along=_mm256_mul_ps(along,F(one));__m256 off=F(0);for(int k=0;k<3;++k){const __m256 x=_mm256_sub_ps(w[k],_mm256_mul_ps(along,F(d[k])));off=_mm256_add_ps(off,_mm256_mul_ps(x,x));}
            const __m256 yy=_mm256_mul_ps(my,my),in=_mm256_add_ps(_mm256_mul_ps(_mm256_sub_ps(rr,yy),F(kx)),_mm256_mul_ps(yy,F(ky))),reach=_mm256_add_ps(_mm256_mul_ps(_mm256_mul_ps(L,L),F(.3255f*cell*cell)),F(1e-5f));
            const __m256 yes=_mm256_and_ps(_mm256_cmp_ps(off,reach,_CMP_LT_OQ),_mm256_and_ps(_mm256_cmp_ps(in,F(.981f),_CMP_LT_OQ),_mm256_cmp_ps(rnd8(key,4),_mm256_add_ps(_mm256_mul_ps(_mm256_add_ps(F(.45f),_mm256_mul_ps(F(.47f),in)),twig),F(1e-3f)),_CMP_LT_OQ)));out[two]=unsigned(_mm256_movemask_ps(yes));}
    }
    template<bool Any=false> bool leafage(const Bush& q,P e,P d,double from,double far,double pixel,FormHit& h)const{
        const double kx=1/(double(q.r)*q.r),ky=1/(double(q.tall)*q.tall),A=(d.x*d.x+d.z*d.z)*kx+d.y*d.y*ky,B=(e.x*d.x+e.z*d.z)*kx+e.y*d.y*ky,D=B*B-A*((e.x*e.x+e.z*e.z)*kx+e.y*e.y*ky-1);if(D<=0)return false;const double w=std::sqrt(D);double s=std::max(from,(-B-w)/A);const double end=std::min(far,(-B+w)/A);if(s>=end)return false;
        const unsigned sort=q.seed/1000;double cell=(sort>=30&&sort<40?.090+.012*(sort%3):sort==48?.095:sort>=20?.060:.062+.014*(sort%4))*1.3;const double need=pixel*s*1.3;while(cell<need)cell*=2;const double big=std::min(double(q.r),double(q.tall));if(cell>big)cell=std::max(big*.9,.02);
        const double broad=sort>=30&&sort<40?.26+.05*(sort%3):.30+.035*(sort%4);const bool flowers=sort<12?sort%2==0:sort<26&&sort%3==0;
        // The cubes stand askew, for every plant another way: upright ones would lay the leaves in level rows.
        const Askew& K=askew(q.seed);const P X=K.X,Y=K.Y,Z=K.Z;const auto to=[&](P a){return P{X.dot(a),Y.dot(a),Z.dot(a)};};
        const P p=to(e+d*s),dl=to(d);int i[3]={int(std::floor(p.x/cell)),int(std::floor(p.y/cell)),int(std::floor(p.z/cell))},go[3];double next[3],dt[3];const double pv[3]={p.x,p.y,p.z},dv[3]={dl.x,dl.y,dl.z};for(int k=0;k<3;++k){go[k]=dv[k]>0?1:-1;dt[k]=std::abs(dv[k])<1e-12?1e30:cell/std::abs(dv[k]);next[k]=std::abs(dv[k])<1e-12?1e30:s+((i[k]+(dv[k]>0))*cell-pv[k])/dv[k];}
        const float p8[3]={float(p.x),float(p.y),float(p.z)},d8[3]={float(dl.x),float(dl.y),float(dl.z)},up8[3]={float(X.y),float(Y.y),float(Z.y)};
        for(int n=0;n<200&&s<end;){
            int way8[3][8];int many=0;for(;many<8&&n<200&&s<end;++many,++n){for(int k=0;k<3;++k)way8[k][many]=i[k];const int k=next[0]<next[1]?(next[0]<next[2]?0:2):(next[1]<next[2]?1:2);s=next[k];next[k]+=dt[k];i[k]+=go[k];}
            for(int j=many;j<8;++j)for(int k=0;k<3;++k)way8[k][j]=way8[k][0];unsigned maybe[3];maybe8(q.seed,way8,float(cell),p8,d8,up8,float(kx),float(ky),maybe);
            for(unsigned left=(maybe[0]|maybe[1]|maybe[2])&((1u<<many)-1);left;left&=left-1){const int j=__builtin_ctz(left);const int i[3]={way8[0][j],way8[1][j],way8[2][j]};
            const unsigned cube=q.seed*73856093u^unsigned(i[0]*19349663)^unsigned(i[1]*83492791)^unsigned(i[2]*50331653);double best=far;bool hit=false;
            const double twig=.40+.75*rnd(q.seed*2246822519u^unsigned((i[0]>>1)*19349663)^unsigned((i[1]>>1)*83492791)^unsigned((i[2]>>1)*50331653),21);      // fuller and barer spots, two cubes wide: with every cube alike one saw the grid
            const double most=(.45+.47*.98)*twig;      // no leaf of this cube has a larger chance
            for(unsigned two=0;two<3;++two){if(!(maybe[two]>>j&1))continue;
                const unsigned key=cube+two*2654435769u;const double stands=rnd(key,4);if(stands>=most)continue;const double long_=std::min(.72,.55*(.48+.95*rnd(key,10))),a0=.48*long_,a1=1-2*a0;const P m=X*((i[0]+a0+a1*rnd(key,1))*cell)+Y*((i[1]+a0+a1*rnd(key,2))*cell)+Z*((i[2]+a0+a1*rnd(key,3))*cell);      // short leaves anywhere in their cube, long ones nearer its middle
                const double in=(m.x*m.x+m.z*m.z)*kx+m.y*m.y*ky;if(in>=.98||stands>=(.45+.47*in)*twig)continue;      // denser outside, dark gaps inside
                const P out=P{m.x*kx,m.y*ky,m.z*kx}*(1/std::sqrt(std::max(1e-9,in*std::max(kx,ky))));P face=(out*.7+P{rnd(key,5)-.5,rnd(key,6)-.12,rnd(key,7)-.5}*1.9).unit();const double v=face.dot(d);if(std::abs(v)<.03)continue;const double t=face.dot(m-e)/v;if(t<=from||t>=best)continue;const P x=e+d*t-m;
                const bool bloom=flowers&&in>.45&&rnd(key,9)<.09;const double fate=rnd(key,12),old_=fate<.05?.75+.25*rnd(key,13):fate<.15?.15+.35*rnd(key,13):0,size=bloom?.34:(.48+.95*rnd(key,10))*(old_>.6?.75:1),len=std::min(.72,.55*size)*cell;if(x.dot(x)>.25*len*len*1.3)continue;
                P way=out*.6+P{rnd(key,14)-.5,rnd(key,15)-.75,rnd(key,16)-.5}*1.7;way=way-face*way.dot(face);if(way.dot(way)<1e-6)continue;way=way.unit();const P side=way.cross(face);
                const double u=x.dot(way)/len+.5;if(u<=0||u>=1)continue;const double bend=.35*(rnd(key,17)-.5),y=x.dot(side)/len-bend*(4*u*(1-u)-.6)*.5,half=bloom?std::sqrt(u*(1-u)):.964*std::sqrt(4*u*(1-u))*(1.118-.376*u)*broad*(old_>.6?.6:1);if(std::abs(y)>half)continue;
                if(Any)return true;      // who only asks whether light gets through needs neither the nearest leaf nor its colour
                best=t;hit=true;const double fine=civ::skin::keep(.10*len,pixel*t),arch=(old_>.6?.9:.10+.5*rnd(key,18))*(u-.5)*1.4,fold=(bloom?0:.30)*(y>0?1:-1)*civ::skin::keep(.4*len,pixel*t);const P bent=(face-way*arch*-1.+side*fold).unit();const bool back=v>0;h.t=t;h.flat=back?face*-1.:face;h.normal=back?bent*-1.:bent;if(h.normal.dot(d)>0)h.normal=h.flat;
                P c=colour(sort*1000u+3u,.15+.7*rnd(key,8),.5);if(bloom)c=colour(q.seed,rnd(key,8),0);else {if(size<.75)c=P{c.x*1.25+.012,c.y*1.22+.012,c.z*1.05};if(old_>0)c=civ::skin::mix(c,P{.115,.070,.030},old_);const double rib=std::max(0.,1-std::abs(y)/.028)*fine;c=c*(1+.55*rib);if(back)c=civ::skin::mix(c,P{.10,.13,.08},.35);}
                h.colour=c;h.through=P{h.colour.x*.58,h.colour.y*.82,h.colour.z*.30};h.glow={0,0,0};h.rough=bloom?.8:.42;h.metal=0;
            }
            if(hit)return true;
            }
        }
        return false;
    }
    template<bool Any=false> bool foliage(const Bush& q,P e,P d,double from,double far,double pixel,FormHit& h)const{
        if(q.seed/1000<40||q.seed/1000==48)return leafage<Any>(q,e,d,from,far,pixel,h);
        const double kx=1/(double(q.r)*q.r),ky=1/(double(q.tall)*q.tall),A=(d.x*d.x+d.z*d.z)*kx+d.y*d.y*ky,B=(e.x*d.x+e.z*d.z)*kx+e.y*d.y*ky,D=B*B-A*((e.x*e.x+e.z*e.z)*kx+e.y*e.y*ky-1);if(D<=0)return false;const double w=std::sqrt(D);double s=std::max(from,(-B-w)/A);const double end=std::min(far,(-B+w)/A);if(s>=end)return false;
        const unsigned sort=q.seed/1000;const bool blade=sort>=40&&sort!=48;double cell=blade?.075:sort>=30&&sort<40?.17:.095;const double need=pixel*s*1.3;while(cell<need)cell*=2;const double big=std::min(double(q.r),double(q.tall));if(cell>big)cell=std::max(big*.9,.02);
        const P p=e+d*s;int i[3]={int(std::floor(p.x/cell)),int(std::floor(p.y/cell)),int(std::floor(p.z/cell))},go[3];double next[3],dt[3];const double pv[3]={p.x,p.y,p.z},dv[3]={d.x,d.y,d.z};for(int k=0;k<3;++k){go[k]=dv[k]>0?1:-1;dt[k]=std::abs(dv[k])<1e-12?1e30:cell/std::abs(dv[k]);next[k]=std::abs(dv[k])<1e-12?1e30:s+((i[k]+(dv[k]>0))*cell-pv[k])/dv[k];}
        for(int n=0;n<96&&s<end;++n){
            const unsigned key=q.seed*73856093u^unsigned(i[0]*19349663)^unsigned(i[1]*83492791)^unsigned(i[2]*50331653);const P m{(i[0]+.3+.4*rnd(key,1))*cell,(i[1]+.3+.4*rnd(key,2))*cell,(i[2]+.3+.4*rnd(key,3))*cell};const double in=(m.x*m.x+m.z*m.z)*kx+m.y*m.y*ky;
            if(in<.98&&rnd(key,4)<(blade?.93-.2*in:.74-.35*in)){const P n_=blade?P{rnd(key,5)-.5,.35*(rnd(key,6)-.5),rnd(key,7)-.5}.unit():(P{m.x*kx,m.y*ky,m.z*kx}*(.5/std::sqrt(std::max(1e-9,in*std::min(kx,ky))))+P{rnd(key,5)-.5,rnd(key,6)-.2,rnd(key,7)-.5}*1.6).unit();const double v=n_.dot(d);if(std::abs(v)>.03){const double t=n_.dot(m-e)/v;const P x=e+d*t-m;const double long_=blade?x.dot((P{0,1,0}-n_*n_.y).unit()):x.dot(P{n_.z,0,-n_.x}.unit()),r2=x.dot(x);
                if(t>from&&t<far&&r2+(blade?17.:2.6)*(r2-long_*long_)<(blade?1.05:.66)*cell*cell){h.t=t;h.flat=h.normal=v>0?n_*-1.:n_;h.colour=colour(q.seed,rnd(key,8),rnd(key,9));h.through=P{h.colour.x*.58,h.colour.y*.82,h.colour.z*.30};h.glow={0,0,0};h.rough=.55;h.metal=0;return true;}}}
            const int k=next[0]<next[1]?(next[0]<next[2]?0:2):(next[1]<next[2]?1:2);s=next[k];next[k]+=dt[k];i[k]+=go[k];
        }
        return false;
    }
    // Soil of a level bed: c its middle, b half its length, r half its width. Dark crumbs, a few pale ones, dead leaves; the crumbs fade out before they are smaller than a pixel.
    static bool ground(const Bush& q,P o,P d,double from,double far,double pixel,FormHit& h){
        if(std::abs(d.y)<1e-9)return false;const double t=(q.c[1]-o.y)/d.y;if(t<=from||t>=far)return false;const P x=o+d*t;const double n=std::hypot(q.b[0],q.b[2]),ux=q.b[0]/n,uz=q.b[2]/n,ex=x.x-q.c[0],ez=x.z-q.c[2],a=ex*ux+ez*uz,b=ex*uz-ez*ux;if(std::abs(a)>n||std::abs(b)>q.r)return false;
        const unsigned id=q.seed;const auto lump=[&](double s,unsigned k){const double fine=civ::skin::keep(s,pixel*t);if(fine<=0)return P{0,0,0};const double e=.25*s,m=swell(a/s,b/s,id+k);return P{(swell((a+e)/s,b/s,id+k)-m)*fine,(m-.5)*fine,(swell(a/s,(b+e)/s,id+k)-m)*fine};};
        const P p=lump(.022,1),r=lump(.075,2),w=lump(.6,3);const double sx=1.5*p.x+1.7*r.x,sz=1.5*p.z+1.7*r.z;h.t=t;h.flat=P{0,d.y>0?-1.:1.,0};h.normal=(h.flat-P{ux,0,uz}*sx-P{uz,0,-ux}*sz).unit();if(h.normal.dot(d)>0)h.normal=h.flat;
        P c=P{.042,.028,.018}*std::max(.3,1+.9*p.y+.8*r.y+.6*w.y);const double s=.06,fine=civ::skin::keep(s,pixel*t);if(fine>0){const int i=int(std::floor(a/s)),j=int(std::floor(b/s));const unsigned k=id+unsigned(i)*7919u+unsigned(j)*104729u;if(rnd(k,1)<.10){const double g=6.2832*rnd(k,2),u=a/s-i-.5,v=b/s-j-.5,m=(u*std::cos(g)+v*std::sin(g))/.42,l=(v*std::cos(g)-u*std::sin(g))/.17;if(m*m+l*l<1)c=civ::skin::mix(c,P{.13,.075,.032}*(.6+.8*rnd(k,3)),fine);}}
        h.colour=c;h.glow={0,0,0};h.rough=.95;h.metal=0;return true;
    }
    static bool bar(const Bush& q,P o,P d,double from,double far,FormHit& h){
        const P a{q.c[0],q.c[1],q.c[2]},b{q.b[0],q.b[1],q.b[2]},x=(b-a).unit(),e=o-a,p=d-x*d.dot(x),r=e-x*e.dot(x);const double A=p.dot(p),B=p.dot(r),D=B*B-A*(r.dot(r)-double(q.r)*q.r);if(A<1e-12||D<=0)return false;const double t=(-B-std::sqrt(D))/A;if(t<=from||t>=far)return false;const double y=(e+d*t).dot(x);if(y<0||y>(b-a).size())return false;
        h.t=t;h.flat=h.normal=(r+p*t).unit();h.colour={.13,.10,.07};h.glow={0,0,0};h.rough=.9;h.metal=0;return true;
    }
    bool walk(P o,P d,double from,double far,double pixel,FormHit& out,bool any)const{
        const auto inv=[](double e){return 1/(std::abs(e)<1e-14?1e-14:e);};const double x=inv(d.x),y=inv(d.y),z=inv(d.z);bool found=false;
        small_.walk(o,d,from,far,[&](int at,int many){Bush m[8];Node q;for(int k=0;k<3;++k)q.lo[k]=1e30f,q.hi[k]=-1e30f;for(int i=0;i<many;++i){m[i]=whole(size_t(at+i));float l[3],h[3];box(m[i],l,h);for(int k=0;k<3;++k)q.lo[k]=std::min(q.lo[k],l[k]),q.hi[k]=std::max(q.hi[k],h[k]);}      // the exact box of the group, as it was made in split()
            const double ax=(q.lo[0]-o.x)*x,bx=(q.hi[0]-o.x)*x,ay=(q.lo[1]-o.y)*y,by=(q.hi[1]-o.y)*y,az=(q.lo[2]-o.z)*z,bz=(q.hi[2]-o.z)*z;const double a=std::max({std::min(ax,bx),std::min(ay,by),std::min(az,bz),from}),b=std::min({std::max(ax,bx),std::max(ay,by),std::max(az,bz),far});if(a>b)return false;
            for(int i=0;i<many;++i){const Bush& s=m[i];if(!s.kind&&std::max(s.r,s.tall)<.25*pixel*a)continue;FormHit h;if(s.kind==2?ground(s,o,d,from,far,pixel,h):s.kind?bar(s,o,d,from,far,h):any?leaves<true>(s,o,d,from,far,pixel,h):leaves(s,o,d,from,far,pixel,h)){far=h.t;out=h;found=true;if(any)return true;}}return false;});
        return found;
    }
    bool trace(P o,P d,double from,double far,double pixel,FormHit& h)const override{return walk(o,d,from,far,pixel,h,false);}
    bool blocks(P o,P d,double from,double far,double pixel)const override{FormHit h;return walk(o,d,from,far,std::max(pixel,.002),h,true);}
};
// Many small things in one form: a tree of boxes, so that a ray asks only those near its way. Order of asking does not change what is nearest.
struct BoxTree {
    struct Box {P lo,hi;};struct Node {P lo,hi;int a,b;};std::vector<Node> node;std::vector<int> item;Wide8 wide_;
    void make(const std::vector<Box>& all){item.resize(all.size());for(size_t i=0;i<item.size();++i)item[i]=int(i);node.clear();if(!all.empty())split(all,0,int(item.size()));wide_.make(node);}
    int split(const std::vector<Box>& all,int a,int e){
        const int me=int(node.size());node.push_back({});Node n;n.lo={1e30,1e30,1e30};n.hi={-1e30,-1e30,-1e30};for(int i=a;i<e;++i){const Box& q=all[size_t(item[size_t(i)])];n.lo={std::min(n.lo.x,q.lo.x),std::min(n.lo.y,q.lo.y),std::min(n.lo.z,q.lo.z)};n.hi={std::max(n.hi.x,q.hi.x),std::max(n.hi.y,q.hi.y),std::max(n.hi.z,q.hi.z)};}
        if(e-a<=2){n.a=a;n.b=-(e-a);node[size_t(me)]=n;return me;}const P w=n.hi-n.lo;const int k=w.x>w.y?(w.x>w.z?0:2):(w.y>w.z?1:2);const auto mid=[&](int i){const Box& q=all[size_t(i)];return k==0?q.lo.x+q.hi.x:k==1?q.lo.y+q.hi.y:q.lo.z+q.hi.z;};
        const int m=(a+e)/2;std::nth_element(item.begin()+a,item.begin()+m,item.begin()+e,[&](int x,int y){const double p=mid(x),q=mid(y);return p!=q?p<q:x<y;});n.a=split(all,a,m);n.b=split(all,m,e);node[size_t(me)]=n;return me;
    }
    template<class Use> void walk(P o,P d,double from,const double& far,Use use)const{      // use(i): true ends the walk; far may shrink on the way
        if(node.empty())return;const auto inv=[](double e){return 1/(std::abs(e)<1e-14?1e-14:e);};const double x=inv(d.x),y=inv(d.y),z=inv(d.z);int st[64],n=0;st[n++]=0;
        if(!wide_.node.empty()){wide_.walk(o,d,from,far,[&](int leaf){const Node& q=node[size_t(leaf)];const double ax=(q.lo.x-o.x)*x,bx=(q.hi.x-o.x)*x,ay=(q.lo.y-o.y)*y,by=(q.hi.y-o.y)*y,az=(q.lo.z-o.z)*z,bz=(q.hi.z-o.z)*z;
                const double a=std::max(std::max(std::min(ax,bx),std::min(ay,by)),std::max(std::min(az,bz),from)),b=std::min(std::min(std::max(ax,bx),std::max(ay,by)),std::min(std::max(az,bz),far));if(a>b+1e-6)return false;for(int i=0;i<-q.b;++i)if(use(item[size_t(q.a+i)]))return true;return false;});return;}
        while(n){const Node& q=node[size_t(st[--n])];const double ax=(q.lo.x-o.x)*x,bx=(q.hi.x-o.x)*x,ay=(q.lo.y-o.y)*y,by=(q.hi.y-o.y)*y,az=(q.lo.z-o.z)*z,bz=(q.hi.z-o.z)*z;
            const double a=std::max(std::max(std::min(ax,bx),std::min(ay,by)),std::max(std::min(az,bz),from)),b=std::min(std::min(std::max(ax,bx),std::max(ay,by)),std::min(std::max(az,bz),far));if(a>b+1e-6)continue;
            if(q.b<0){for(int i=0;i<-q.b;++i)if(use(item[size_t(q.a+i)]))return;}else{st[n++]=q.b;st[n++]=q.a;}}
    }
};
#include "mirrors.hpp"
// The air of the wheel: a tube 237 m high between floor and glass, nothing beyond it. Computed, not painted: what the mirrors' beam scatters towards the eye on the way, and what the lit floor adds.
// Air molecules at 100 kPa (5.8, 13.5, 33.1 per million metres for red, green, blue) and moist haze, which is ASSUMED: one sees 20 km. Shadows of houses in the haze are left out.
struct WheelAir final:Form {
    Turned roof{false};Mirrors sun;static constexpr double haze=1.365e-4,g=.65;
    WheelAir(double time,unsigned lost):sun(time,lost){lo={-1751,-231,-1751};hi={1751,231,1751};}
    static bool in(P p){const double r=std::hypot(p.x,p.z);if(r>1750||std::abs(p.y)>230)return false;const double h=Turned::raised(p)?133:117;return r>1630||(r-1630)*(r-1630)/(h*h)+p.y*p.y/(234.*234)<1;}
    bool trace(P,P,double,double,double,FormHit&)const override{return false;}bool blocks(P,P,double,double,double)const override{return false;}
    int veils(P o,P d,double from,double far,double,FormVeil* out,int most)const override{
        double s0=from,s1=far;if(std::abs(d.y)>1e-12){double a=(-230-o.y)/d.y,b=(230-o.y)/d.y;if(a>b)std::swap(a,b);s0=std::max(s0,a);s1=std::min(s1,b);}else if(std::abs(o.y)>230)return 0;
        {const double A=d.x*d.x+d.z*d.z,B=o.x*d.x+o.z*d.z,D=B*B-A*(o.x*o.x+o.z*o.z-1750.*1750);if(A<1e-12||D<=0)return 0;const double e=std::sqrt(D);s0=std::max(s0,(-B-e)/A);s1=std::min(s1,(-B+e)/A);}if(!(s1>s0+1))return 0;
        double c[8];int n=roof.eyeCross(o,d,s0,s1,c+1,6);c[0]=s0;c[n+1]=s1;int k=0;
        for(int i=0;i<=n&&k<most&&k<3;++i){const double a=c[i],L=c[i+1]-a;if(L<2||!in(o+d*(a+L/2)))continue;constexpr int N=6;double S[3]={0,0,0};static constexpr double air[3]={5.8e-6,13.5e-6,33.1e-6};
            for(int j=0;j<N;++j){const double t=a+L*(j+.5)/N;P w[3];double l[2];const double gain=.93*sun.guide(o+d*t,w,l);if(!(gain>0))continue;const double u=w[0].dot(d),mie=(1-g*g)/(4*M_PI*std::pow(1+g*g-2*g*u,1.5)),ray=3/(16*M_PI)*(1+u*u);
                for(int q=0;q<3;++q){const double b=air[q]+haze;S[q]+=gain*(M_PI*(air[q]*ray+haze*mie)+.10*b)*std::exp(-b*(t-a))*L/N;}}      // .10: a floor that throws back a fifth fills half of all directions
            FormVeil v;v.t=a+L*.5;v.share=1-std::exp(-(air[1]+haze)*L);v.metal=2;v.rough=0;v.colour={1,1,1};v.flat=d*-1.;v.lit=P{S[0],S[1],S[2]}*(1/v.share);out[k++]=v;}
        return k;
    }
};
// Matt white plates of 1.2 m on the valley floor, reflecting exactly .8: what they send back, divided by .8, is the light on the ground. Three on the bank, one 200 m up the side.
struct WhitePlate final:Form {
    P at[4],face[4];double wide[4]={.6,.6,.6,6};explicit WhitePlate(double time){at[3]=Mirrors::sunAt(time)*2000.;face[3]=at[3].unit();for(int i=0;i<3;++i){const double q=2*M_PI*(.0667+.0004*i);at[i]=P{std::sin(q)*1749.4,28.5,std::cos(q)*1749.4};face[i]=P{-at[i].x,0,-at[i].z}.unit();}lo=hi=at[0];for(const P& a:at){lo={std::min(lo.x,a.x-7),std::min(lo.y,a.y-7),std::min(lo.z,a.z-7)};hi={std::max(hi.x,a.x+7),std::max(hi.y,a.y+7),std::max(hi.z,a.z+7)};}}      // the fourth hangs outside in plain sunlight, facing it: the measure for the other three
    bool trace(P o,P d,double from,double far,double,FormHit& h)const override{bool any=false;for(int i=0;i<4;++i){const P a=at[i],n=face[i];const double s=d.dot(n);if(std::abs(s)<1e-9)continue;const double t=(a-o).dot(n)/s;if(t<=from||t>=far||(o+d*t-a).size()>wide[i])continue;far=t;h.t=t;h.flat=h.normal=n*(s<0?1.:-1.);h.colour={.8,.8,.8};h.glow={0,0,0};h.rough=1;h.metal=0;any=true;}return any;}
    bool blocks(P o,P d,double from,double far,double x)const override{FormHit h;return trace(o,d,from,far,x,h);}
};
// People on the river walk of the wheel: civ/life's own people, each on the floor of its own spot, so all lean towards the axis as they must.
struct Folk final:Form {
    struct One {std::shared_ptr<const Form> form;P at,u,v,w;double r;P mid;};std::vector<One> all;
    static P turn(const One& q,P e){return q.u*e.x+q.v*e.y+q.w*e.z;}
    static P into(const One& q,P e){return {e.dot(q.u),e.dot(q.v),e.dot(q.w)};}
    Folk(unsigned seed,double time){
        civ::Dice d(seed*7717ull+3);static const char* const name[4]={"stander","sweeper","speaker","listener"};lo={1e30,1e30,1e30};hi={-1e30,-1e30,-1e30};
        // Sixteen people, made once on threads, each standing in several places: a body costs time and memory, a place costs none.
        static const int first[4]={0,8,9,12},many[4]={8,1,3,4};std::vector<std::shared_ptr<const Form>> made(16);{std::vector<std::thread> work;for(int j=0;j<16;++j)work.emplace_back([&,j]{const int k=j<8?0:j<9?1:j<12?2:3;made[size_t(j)]=civ::life::streetPerson(name[k],unsigned(j*31+seed),time+j*1.7);});for(auto& w:work)w.join();}
        const auto put=[&](int kind,double q,double z,double face){const P out{std::sin(q),0,std::cos(q)},along{out.z,0,-out.x},v=out*-1.,a{0,1,0};One o;o.form=made[size_t(first[kind]+int(d.of(0,many[kind]-.01)))];o.at=out*1749.99+P{0,z,0};o.v=v;o.w=along*std::cos(face)+a*std::sin(face);o.u=v.cross(o.w);
            const P c=(o.form->lo+o.form->hi)*.5;o.r=(o.form->hi-o.form->lo).size()/2;o.mid=o.at+turn(o,c);lo={std::min(lo.x,o.mid.x-o.r),std::min(lo.y,o.mid.y-o.r),std::min(lo.z,o.mid.z-o.r)};hi={std::max(hi.x,o.mid.x+o.r),std::max(hi.y,o.mid.y+o.r),std::max(hi.z,o.mid.z+o.r)};all.push_back(std::move(o));};
        for(double q=2*M_PI*.045;q<2*M_PI*.115;q+=d.of(1.5,11)/1750){const int e=d.odds(.5)?1:-1;const double z=e*d.of(26.3,32),f=d.of(0,2*M_PI);if(d.odds(.34)){put(2,q,z,f);put(3,q+.95*std::cos(f)/1750,z+.95*std::sin(f),f+M_PI);if(d.odds(.3))put(3,q+.8*std::cos(f+1.1)/1750,z+.8*std::sin(f+1.1),f+1.1+M_PI);}else {const auto draw25_=d.odds(.07)?1:0;const auto draw24_=d.odds(.6)?(d.odds(.5)?0.:M_PI)+d.of(-.3,.3):f;put(draw25_,q,z,draw24_);}}
        plant();
    }
    BoxTree tree;void plant(){std::vector<BoxTree::Box> b;for(const One& q:all)b.push_back({q.mid-P{q.r,q.r,q.r},q.mid+P{q.r,q.r,q.r}});tree.make(b);}
    template<class Use> void each(P o,P d,double from,const double& far,Use use)const{tree.walk(o,d,from,far,[&](int i){const One& q=all[size_t(i)];const P e=q.mid-o;const double t=e.dot(d);if(t+q.r<from||t-q.r>far||e.dot(e)-t*t>q.r*q.r)return false;return bool(use(q));});}
    bool trace(P o,P d,double from,double far,double pixel,FormHit& h)const override{bool any=false;double best=far;each(o,d,from,best,[&](const One& q){FormHit g=h;if(q.form->trace(into(q,o-q.at),into(q,d),from,best,pixel,g)&&g.t<best){best=g.t;h=g;h.flat=turn(q,g.flat);h.normal=turn(q,g.normal);any=true;}return false;});return any;}
    bool blocks(P o,P d,double from,double far,double pixel)const override{bool any=false;each(o,d,from,far,[&](const One& q){return any=q.form->blocks(into(q,o-q.at),into(q,d),from,far,pixel);});return any;}
};
// A form of the wheel, made round the y axis, stood on edge exactly as hungPieces() stands the wheel.
struct Edgewise final:Form {
    std::shared_ptr<const Form> in;double c=std::cos(civ::WheelPhase),s=std::sin(civ::WheelPhase);
    P out(P p)const{return {p.x*c-p.z*s,-(p.x*s+p.z*c),p.y};}
    P into(P p)const{return {p.x*c-p.y*s,p.z,-p.x*s-p.y*c};}
    explicit Edgewise(std::shared_ptr<const Form> f):in(std::move(f)){lo={1e30,1e30,1e30};hi={-1e30,-1e30,-1e30};for(int i=0;i<8;++i){const P p=out({i&1?in->hi.x:in->lo.x,i&2?in->hi.y:in->lo.y,i&4?in->hi.z:in->lo.z});lo={std::min(lo.x,p.x),std::min(lo.y,p.y),std::min(lo.z,p.z)};hi={std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};}}
    bool trace(P o,P d,double from,double far,double pixel,FormHit& h)const override{if(!in->trace(into(o),into(d),from,far,pixel,h))return false;h.flat=out(h.flat);h.normal=out(h.normal);return true;}
    bool blocks(P o,P d,double from,double far,double pixel)const override{return in->blocks(into(o),into(d),from,far,pixel);}
    double guide(P p,P (&way)[3],double (&len)[2])const override{const double g=in->guide(into(p),way,len);if(g>0)for(P& w:way)w=out(w);return g;}
    int veils(P o,P d,double from,double far,double pixel,FormVeil* q,int most)const override{const int n=in->veils(into(o),into(d),from,far,pixel,q,most);for(int i=0;i<n;++i)q[i].flat=out(q[i].flat);return n;}
    double open(P o,P d,double from,double far)const override{return in->open(into(o),into(d),from,far);}
};
// Steam of the baths and kitchens at the posts of the ring city: soft puffs that rise, grow, thin out and all lean the same way, with the wind. Layers of air, no surface.
struct Steam final:Form {
    struct Puff {P c;double r,thick;int seed;};std::vector<Puff> all;std::vector<std::pair<P,double>> plume;static constexpr int each=11;
    Steam(double L,int bags,unsigned seed){
        civ::Dice d(seed*977ull+5);const P wind=P{.88,0,.47}.unit();lo={1e30,1e30,1e30};hi={-1e30,-1e30,-1e30};
        for(int i=0;i<bags;++i)for(int v=0;v<2;++v){const double q=2*M_PI*i/bags+(v?d.of(.05,.2):0);const P at=v?P{(L+d.of(-45,45))*std::sin(q),d.of(26,34),(L+0.)*std::cos(q)}:P{L*std::sin(q),410,L*std::cos(q)};const double k=v?.42:1;P mid{0,0,0};
            for(int j=0;j<each;++j){const double g=j+d.of(0,.6),R=k*(5+g*8.5);const P c=at+wind*(k*(3*g+2.6*g*g))+P{d.of(-1,1),0,d.of(-1,1)}*(R*.25)+P{0,k*(6+15*g-.45*g*g),0};all.push_back({c,R,1.35*std::exp(-g*.27),int(d.of(0,9999))});mid=mid+c*(1./each);}
            double far=0;for(size_t j=all.size()-each;j<all.size();++j)far=std::max(far,(all[j].c-mid).size()+all[j].r);plume.push_back({mid,far});lo={std::min(lo.x,mid.x-far),std::min(lo.y,mid.y-far),std::min(lo.z,mid.z-far)};hi={std::max(hi.x,mid.x+far),std::max(hi.y,mid.y+far),std::max(hi.z,mid.z+far)};}
    }
    bool trace(P,P,double,double,double,FormHit&)const override{return false;}
    bool blocks(P,P,double,double,double)const override{return false;}
    int veils(P o,P d,double from,double far,double,FormVeil* out,int most)const override{
        FormVeil best[32];int n=0;
        for(size_t g=0;g<plume.size();++g){const P e=plume[g].first-o;const double m=e.dot(d);if(e.dot(e)-m*m>plume[g].second*plume[g].second||m+plume[g].second<from||m-plume[g].second>far)continue;
            for(size_t j=g*each;j<(g+1)*each&&n<32;++j){const Puff& q=all[j];const P f=q.c-o;const double b=f.dot(d),h=q.r*q.r-(f.dot(f)-b*b);if(h<=0)continue;const double w=std::sqrt(h),t0=std::max(from,b-w),t1=std::min(far,b+w);if(t1<=t0)continue;
                const P m_=o+d*((t0+t1)/2)-q.c;const double x=m_.x/q.r,y=m_.y/q.r,z=m_.z/q.r,cloud=.55*civ::skin::noise(x*2.1+y*1.3,z*2.1-y*1.7,q.seed)+.3*civ::skin::noise(x*4.7-y*3.1,z*4.3+y*2.9,q.seed+1)+.15*civ::skin::noise(x*9.1+y*7.3,z*9.7-y*6.1,q.seed+2);
                const double share=1-std::exp(-q.thick*(t1-t0)/(2*q.r)*(h/(q.r*q.r))*std::clamp(3.2*(cloud-.30),0.,1.8));if(share<.004)continue;FormVeil v;v.t=std::max((t0+t1)/2,from+1e-3);v.share=share;v.flat=(m_*(1/q.r)-d*.7+P{0,.35,0}).unit();v.colour={.86,.87,.88};v.rough=1;v.metal=0;best[n++]=v;}}
        std::sort(best,best+n,[](const FormVeil& a,const FormVeil& b){return a.t<b.t;});
        while(n>most){int k=0;double least=1e9;for(int i=0;i+1<n;++i){const double c=best[i].share+best[i+1].share;if(c<least)least=c,k=i;}best[k].share=1-(1-best[k].share)*(1-best[k+1].share);for(int i=k+1;i+1<n;++i)best[i]=best[i+1];--n;}      // too many: the two thinnest neighbours become one, no light is lost
        std::copy(best,best+n,out);return n;
    }
    double open(P o,P d,double from,double far)const override{FormVeil v[8];const int n=veils(o,d,from,far,.001,v,8);double k=1;for(int i=0;i<n;++i)k*=1-.8*v[i].share;return k;}
};
// Falling water, where the maker listed a bed with soil -2: width 2 hx, height = headroom, its foot at the bed. A strand is as old as its fall, so the pattern runs down
// with the speed of a free fall, stretches and tears on the way. Real surfaces with gaps, because thin layers get no light from the mirrors.
struct Falls final:Form {
    struct Fall {P foot,u,v,w;double half,tall;P lo,hi;unsigned key;};std::vector<Fall> all;double time,pull;
    // Waterfalls were collected in rim order. Keep that order so equal
    // depths pick the same sheet. A missed range jumps over its descendants.
    struct Range {P low,high;int first,past,jump;};
    std::vector<Range> ranges;
    int group(int first,int past){
        const int here=int(ranges.size());
        ranges.emplace_back();
        Range node{{1e30,1e30,1e30},{-1e30,-1e30,-1e30},first,first,0};
        const auto add=[&](P a,P b){
            node.low={std::min(node.low.x,a.x),std::min(node.low.y,a.y),std::min(node.low.z,a.z)};
            node.high={std::max(node.high.x,b.x),std::max(node.high.y,b.y),std::max(node.high.z,b.z)};
        };
        if(past-first<=6){
            node.past=past;
            for(int i=first;i<past;++i)add(all[size_t(i)].lo,all[size_t(i)].hi);
        }else{
            const int mid=first+(past-first)/2;
            const int a=group(first,mid);
            const int b=group(mid,past);
            add(ranges[size_t(a)].low,ranges[size_t(a)].high);
            add(ranges[size_t(b)].low,ranges[size_t(b)].high);
        }
        node.jump=int(ranges.size());ranges[size_t(here)]=node;
        return here;
    }
    void collect(const civ::Forest& f,int which,P at,P u,P v,P w,int deep=0){
        const civ::Part& q=f.part[size_t(which)];const auto turn=[&](P e){return u*e.x+v*e.y+w*e.z;};
        for(const civ::Bed& b:q.bed)if(b.soil<-1.5){Fall g{at+turn(b.at),turn(b.u).unit(),v.unit(),{},b.hx*turn(b.u).size(),b.headroom*v.size(),{1e30,1e30,1e30},{-1e30,-1e30,-1e30},unsigned(all.size()*7919+3)};g.w=g.u.cross(g.v);
            for(int i=0;i<8;++i){const P c=g.foot+g.u*(i&1?g.half:-g.half)+g.v*(i&2?g.tall:0)+g.w*(i&4?1.2:-1.2);g.lo={std::min(g.lo.x,c.x),std::min(g.lo.y,c.y),std::min(g.lo.z,c.z)};g.hi={std::max(g.hi.x,c.x),std::max(g.hi.y,c.y),std::max(g.hi.z,c.z)};}all.push_back(g);}
        if(deep<12)for(const civ::Copy& c:q.copy)collect(f,c.part,at+turn(c.at),turn(c.u*c.sx),turn(c.v*c.sy),turn(c.w*c.sz),deep+1);
    }
    // Asked for at every new time: where the water falls is found once per name and seed, only the time is new.
    static std::shared_ptr<const Form> at(const std::string& name,unsigned seed,double time_,double pull_){
        static std::mutex one;static std::map<std::pair<std::string,unsigned>,std::shared_ptr<const Falls>> made;std::lock_guard<std::mutex> hold(one);auto& q=made[{name,seed}];if(!q)q=std::make_shared<Falls>(name,seed,0.,pull_);
        auto now=std::make_shared<Falls>(*q);now->time=time_;now->pull=pull_;return now;
    }
    Falls(const std::string& name,unsigned seed,double time_,double pull_):time(time_),pull(pull_){
        const auto hold=Lent::gate();const auto lent=Lent::get<2>();civ::HouseKit& kit=*lent;const auto made=civ::hungPieces(kit,name,{0,0,0},0,1,seed);const civ::Forest& f=kit.lib.f;
        for(const civ::Copy& c:f.part[size_t(made.at(0).part)].copy)collect(f,c.part,c.at,c.u*c.sx,c.v*c.sy,c.w*c.sz);
        lo={1e30,1e30,1e30};hi={-1e30,-1e30,-1e30};for(const Fall& g:all){lo={std::min(lo.x,g.lo.x),std::min(lo.y,g.lo.y),std::min(lo.z,g.lo.z)};hi={std::max(hi.x,g.hi.x),std::max(hi.y,g.hi.y),std::max(hi.z,g.hi.z)};}if(all.empty())lo=hi={0,0,0};
        if(!all.empty())group(0,int(all.size()));
        std::fprintf(stderr,"PERI_CIV: %zu falls of water\n",all.size());
    }
    static double noise(double x,double y,unsigned key){const double a=std::floor(x),b=std::floor(y);double u=x-a,v=y-b;u=u*u*(3-2*u);v=v*v*(3-2*v);const auto r=[&](double i,double j){return civ::skin::rnd(int(i),int(j),int(key&0xffff));};return (r(a,b)*(1-u)+r(a+1,b)*u)*(1-v)+(r(a,b+1)*(1-u)+r(a+1,b+1)*u)*v;}
    // Three sheets, 12 cm apart at the foot, each with other strands
    bool trace(P o,P d,double from,double far,double pixel,FormHit& h)const override{
        bool any=false;
        // These are the same divisions and parallel-ray tolerance for
        // parent boxes as for the original individual waterfall boxes.
        const auto reaches=[&](const P& low,const P& high){
            double a=from,b=far;const double q[3]={o.x,o.y,o.z},e[3]={d.x,d.y,d.z},l[3]={low.x,low.y,low.z},m[3]={high.x,high.y,high.z};for(int k=0;k<3&&a<=b;++k){if(std::abs(e[k])<1e-12){if(q[k]<l[k]||q[k]>m[k])b=-1;continue;}double x=(l[k]-q[k])/e[k],y=(m[k]-q[k])/e[k];if(x>y)std::swap(x,y);a=std::max(a,x);b=std::min(b,y);}
            return !(a>b);
        };
        for(int i=0;i<int(ranges.size());){
            const Range& node=ranges[size_t(i)];
            if(!reaches(node.low,node.high)){i=node.jump;continue;}
            ++i;
            for(int j=node.first;j<node.past;++j){
                const Fall& g=all[size_t(j)];
                if(!reaches(g.lo,g.hi))continue;
                const P c=o-g.foot;const double cz=c.dot(g.w),dz=d.dot(g.w);if(std::abs(dz)<1e-6)continue;
                for(int s=0;s<3;++s){const double t=((s-1)*.06-cz)/dz;if(t<=from||t>=far)continue;const P r=c+d*t;const double y=r.dot(g.v),x=r.dot(g.u);if(y<0||y>g.tall)continue;const double age=std::sqrt(2*(g.tall-y)/pull),speed=age*pull,wide=g.half*(.80+.07*age);if(std::abs(x)>wide)continue;
                    const double px=t*pixel,blur=std::clamp(px/.10,0.,1.),edge=std::abs(x)/wide,n=.6*noise(x*5.5+s*17,(age-time)*5,g.key+unsigned(s))+.4*noise(x*16+s*31,(age-time)*11,g.key+7u+unsigned(s)),gap=.18+.16*std::min(1.5,speed/12)+.35*edge*edge*edge;
                    if(n<gap*(1-blur)+blur*(edge>.9?.6:0))continue;const double white=std::clamp(.25+speed/14,0.,1.)*(.75+.25*n);far=t;any=true;h.t=t;h.flat=g.w*(dz>0?-1.:1.);const double tip=(noise(x*9,(age-time)*7,g.key+5)-.5)*(1-blur);h.normal=(h.flat+g.u*tip).unit();if(h.normal.dot(d)>0)h.normal=h.flat;
                    const double k=.22+.55*white;h.colour={k*.97,k,k*1.0};h.glow={0,0,0};h.rough=.35+.4*white;h.metal=0;}
            }
        }
        return any;
    }
    bool blocks(P,P,double,double,double)const override{return false;}         // spray lets the light through
};
// The boulders of a village: rock.hpp, the same function the doors were set on. Grain down to the size of a pixel.
struct Rocks final:Form {
    struct One {civ::sky::RockAt q;const civ::sky::RockShape* shape;double most;};std::vector<One> all;double ice=0;
    Rocks(const std::string& name,unsigned seed){
        const auto hold=Lent::gate();const auto lent=Lent::get<3>();civ::HouseKit& kit=*lent;civ::sky::Drift* keep=nullptr;civ::hungPieces(kit,name,{0,0,0},0,1,seed,&keep);ice=name=="village-ice"?.55:.16;
        lo={1e30,1e30,1e30};hi={-1e30,-1e30,-1e30};for(const auto& q:keep->rocks_){const auto& s=civ::sky::Drift::rockShape(q.shape);const double r=q.s*(s.most+.03);all.push_back({q,&s,r});lo={std::min(lo.x,q.c.x-r),std::min(lo.y,q.c.y-r),std::min(lo.z,q.c.z-r)};hi={std::max(hi.x,q.c.x+r),std::max(hi.y,q.c.y+r),std::max(hi.z,q.c.z+r)};}
        std::fprintf(stderr,"PERI_CIV: %zu boulders for %s\n",all.size(),name.c_str());
    }
    static double out(const One& g,P p,double fine){const double r=p.size();if(r<1e-6)return -1;const P n=p*(1/r);const double c=r-g.shape->coarse(n);return std::abs(c)>.05||fine>.03?c:r-g.shape->radius(n,fine);}      // in units of the rock
    static bool hit(const One& g,P o,P d,double from,double far,double pixel,double& t,double finest){
        const P e=o-g.q.c;const double b=e.dot(d),D=b*b-e.dot(e)+g.most*g.most;if(D<=0)return false;const double w=std::sqrt(D);double s=std::max(from,-b-w);const double end=std::min(far,-b+w);if(s>=end)return false;
        const double k=1/g.q.s;const auto in=[&](P v){return P{v.dot(g.q.u),v.dot(g.q.v),v.dot(g.q.w)}*k;};const P a=in(e),v=in(d);double was=s,f=0;
        for(int i=0;i<220&&s<end;++i){const double fine=std::max(finest*k,s*pixel*k);f=out(g,a+v*s,fine);if(f<std::max(2e-5,fine*.25)){if(f<0&&i){double x=was,y=s;for(int j=0;j<14;++j){const double m=(x+y)/2;if(out(g,a+v*m,fine)<0)y=m;else x=m;}s=y;}t=s;return s>from;}was=s;s+=std::min(g.shape->step,std::max(f*.55,fine*.4))*g.q.s;}
        return false;
    }
    bool trace(P o,P d,double from,double far,double pixel,FormHit& h)const override{
        const One* best=nullptr;double t=far;for(const One& g:all){double s;if(hit(g,o,d,from,t,pixel,s,.004)){t=s;best=&g;}}if(!best)return false;
        const auto& q=best->q;const double k=1/q.s,fine=std::max(.004,t*pixel)*k,e=std::max(fine*1.2,3e-5);const auto in=[&](P v){return P{v.dot(q.u),v.dot(q.v),v.dot(q.w)};};const P p=in(o+d*t-q.c)*k;const auto slope=[&](double w,double f){const P g{out(*best,p+P{w,0,0},f)-out(*best,p-P{w,0,0},f),out(*best,p+P{0,w,0},f)-out(*best,p-P{0,w,0},f),out(*best,p+P{0,0,w},f)-out(*best,p-P{0,0,w},f)};const P n=g.unit();return (q.u*n.x+q.v*n.y+q.w*n.z).unit();};
        h.t=t;h.normal=slope(e,fine);h.flat=slope(std::max(e*4,.004),.04);if(h.flat.dot(d)>0)h.flat=d*-1.;if(h.normal.dot(d)>0)h.normal=h.flat;h.glow={0,0,0};h.metal=0;
        using R=civ::sky::RockShape;const P m=p*q.s;const double big=R::noise(p*3.1,77),bed=R::noise(P{p.x*2,p.y*17,p.z*2}+P{big*3,big*2,0},78),grain=t*pixel<.25?R::noise(m*3.7,79):.5,speck=t*pixel<.04?R::noise(m*21,80):.5;
        double c=.115+.075*big+.045*(bed-.5)+.05*(grain-.5)+.05*(speck-.5);P col{c*1.06,c,c*.93};const double vein=std::clamp((R::noise(p*5.3,81)*.7+bed*.3-(.72-.34*ice))*9,0.,1.);col=col*(1-vein*.8)+P{.56,.62,.66}*(vein*.8);h.colour=col;h.rough=.92-.5*vein;return true;      // dark ore and dust, ice where it broke along a bed
    }
    bool blocks(P o,P d,double from,double far,double pixel)const override{for(const One& g:all){double s;if(hit(g,o,d,from,far,pixel,s,.05))return true;}return false;}
};
// The wheel of the pump house, 30 m across, over the river at 30 degrees: 24 buckets lift the water by what the wheel's turning gives them to do. One turn in 40 s. Bodies of the kit, turned by the clock.
struct Lifter final:Form {
    static civ::HouseKit& own(){static civ::HouseKit k(1);return k;}
    civ::HouseKit& kit=own();int part=0;P c,u,v,w;double cs,sn;static constexpr double R=15;
    explicit Lifter(double time){
        static const int built=[]{const int k=body();Lent::only(own(),{k});return k;}();part=built;place(time);
    }
    static int body(){
        civ::Build b;for(int e:{-1,1}){for(int i=0;i<24;++i){const double a=2*M_PI*i/24,g=2*M_PI*(i+1)/24;const auto at=[&](double q,double r,double z){return P{r*std::cos(q),r*std::sin(q),z};};for(double r:{R-.35,R-2.3})b.rod(at(a,r,e*2.1),at(g,r,e*2.1),r>13?.26:.2,civ::Timber);b.rod(at(a,R-2.3,e*2.1),at(a,R-.3,e*2.1),.16,civ::Timber);if(i%2==0){b.rod(at(a,.8,e*3.4),at(a,R-2.4,e*2.1),.24,civ::Timber);b.rod(at(a,6.5,e*2.8),at(a+M_PI/6,6.5,e*2.8),.15,civ::Timber);}}b.rod({0,0,e*2.6},{0,0,e*4.2},1.15,civ::Bronze);}
        for(int i=0;i<24;++i){const double a=2*M_PI*(i+.5)/24;const P n{std::cos(a),std::sin(a),0},s{-n.y,n.x,0};const auto plate=[&](P m,P half,int mat){civ::Solid& q=b.put(civ::Box,m,half,mat);q.u=s;q.v=n;q.w={0,0,1};};plate(n*(R-1.3)+s*.75,{.05,1.05,2.0},civ::Copper);plate(n*(R-.3),{.8,.05,2.0},civ::Copper);plate(n*(R-2.3)-s*.1,{.9,.05,2.0},civ::Copper);for(int e:{-1,1})plate(n*(R-1.3)+P{0,0,e*2.0},{.78,1.05,.05},civ::Copper);}
        b.rod({0,0,-6.2},{0,0,6.2},.62,civ::Timber);return own().lib.f.add(b.take());
    }
    void place(double time){
        const double q=2*M_PI*10.5/120;const P o{std::sin(q),0,std::cos(q)};v=o*-1.;w={0,1,0};u=v.cross(w);c=o*(1750-11.9)+u*-36.5;const double a=2*M_PI*std::fmod(time/40,1.);cs=std::cos(a);sn=std::sin(a);lo=c-P{18,8,18};hi=c+P{18,8,18};
    }
    P in(P e)const{const double x=e.dot(u),y=e.dot(v);return {x*cs+y*sn,-x*sn+y*cs,e.dot(w)};}
    P back(P e)const{return u*(e.x*cs-e.y*sn)+v*(e.x*sn+e.y*cs)+w*e.z;}
    bool trace(P o,P d,double from,double far,double pixel,FormHit& h)const override{civ::Found f;f.t=far;const P a=in(o-c),b=in(d);if(!kit.lib.f.trace(part,a,b,from,f,false))return false;const P p=a+b*f.t;const double height=(back(p)).dot(v),n=civ::skin::rnd(int(std::floor(p.x*2.1)),int(std::floor(p.y*2.1)),int(std::floor(p.z*1.3))),wet=std::clamp((-6-height)/6,0.,1.);
        h.t=f.t;h.flat=back(f.n).unit();if(h.flat.dot(d)>0)h.flat=h.flat*-1.;h.normal=h.flat;h.glow={0,0,0};h.metal=0;if(f.mat==civ::Copper||f.mat==civ::Bronze){const double worn=.35+.65*n;h.colour=P{.62,.30,.17}*(worn*(1-.5*wet))+P{.10,.20,.15}*(.5*(1-worn)+.4*wet);h.metal=.75*(1-.5*wet);h.rough=.38+.2*n-.15*wet;}else{h.colour=P{.105,.068,.042}*(.7+.6*n)*(1-.45*wet)+P{.02,.035,.012}*wet;h.rough=.75-.4*wet;}return true;}
    bool blocks(P o,P d,double from,double far,double)const override{civ::Found f;f.t=far;return kit.lib.f.trace(part,in(o-c),in(d),from,f,false);}
};
// What moves in a shipyard: carriers that bring one plate from the stores to the edge of the skin, small craft on their rounds outside the ribs, sleds with two people along the hull, gantries that creep round the ribs.
// Every place on its way is worked out from the clock alone, so all players see the same. Bodies of the kit; `yard-life` line in place.txt, without it nothing.
struct YardLife final:Form {
    static civ::HouseKit& own(){static civ::HouseKit k(1);return k;}
    enum {Craft,Carrier,Sled,Gantry,Kinds};
    struct One {int part;P c,u,v,w;double r;};std::vector<One> all;
    static int body(int kind){
        using namespace civ;Build b;
        if(kind==Craft){b.shuttle({0,0,0},0);b.put(Oval,{10.4,0,0},{.35,.35,.35},Lamp);for(int e:{-1,1})b.put(Oval,{-7,-.6,3.5*e},{.22,.22,.22},Lamp);}      // bow along x
        if(kind==Carrier){b.box(-1.6,1.6,-1.2,1.2,-4.6,-2.2,Ochre);b.box(-1.2,1.2,-.4,.9,-2.25,-2.1,Pane);for(int e:{-1,1})for(int f:{-1,1}){b.rod({e*1.4,f*1.,-2.4},{e*3.4,f*4.2,.2},.12,Dark);b.rod({e*1.5,f*1.1,-4.4},{e*2.6,f*1.9,-5.2},.22,Bronze);}for(int e:{-1,1})b.put(Oval,{e*1.3,1.3,-2.2},{.24,.24,.24},Lamp);b.box(-4.4,4.4,-5.9,5.9,.2,.75,Sage);b.box(-4.4,4.4,-5.6,-5.2,.76,.82,Rust);}      // the plate lies before it, z ahead
        if(kind==Sled){b.box(-2.4,2.4,-.12,.12,-.8,.8,Plate);for(int e:{-1,1}){b.rod({-2.4,.12,.75*e},{-2.4,1.1,.75*e},.04,Dark);b.rod({2.4,.12,.75*e},{2.4,1.1,.75*e},.04,Dark);b.rod({-2.4,1.1,.75*e},{2.4,1.1,.75*e},.04,Saffron);}for(double x:{-.9,1.1}){b.put(Oval,{x,1.72,0},{.18,.19,.18},White);b.put(Oval,{x+.07,1.73,0},{.12,.12,.13},Pane);b.put(Oval,{x,1.2,0},{.19,.37,.25},White);b.box(x-.38,x-.13,.95,1.55,-.21,.21,Ochre);for(int e:{-1,1}){b.rod({x,.95,.12*e},{x,.15,.14*e},.09,White);b.rod({x,1.42,.24*e},{x+.42,1.12,.2*e},.07,White);}}b.box(-2.2,-1.4,.12,.6,-.4,.4,Ochre);b.put(Oval,{2.5,.5,0},{.2,.2,.2},Lamp);}
        if(kind==Gantry){for(int e:{-1,1}){b.box(-4,4,-.5,1.1,e*8.6-.6,e*8.6+.6,Ochre);for(int f:{-1,1}){b.rod({f*3.4,1.,e*8.6},{f*2.2,9.5,e*7.8},.32,Ochre);b.drum(f*3.,e*8.6,-.9,-.4,.7,.7,Dark);}}b.box(-2.6,2.6,9.3,10.5,-9,9,Ochre);b.box(-1.8,1.8,7.4,9.3,1.4,4.6,Plate);b.box(-1.5,1.5,7.8,9.,4.6,4.72,Pane);b.rod({0,9.3,-4},{0,3.2,-4},.06,Dark);b.box(-1.7,1.7,2.6,3.2,-5.4,-2.6,Hull);for(double z:{-8.,0.,8.})b.put(Oval,{0,9.1,z},{.42,.2,.42},Lamp);}      // y out from the rib, z along the yard's axis
        return own().lib.f.add(b.take());
    }
    static double ease(double x){x=std::clamp(x,0.,1.);return x*x*(3-2*x);}
    explicit YardLife(unsigned seed,double time){
        using D=civ::sky::Drift;static const std::array<int,Kinds> part=[]{std::array<int,Kinds> p{body(Craft),body(Carrier),body(Sled),body(Gantry)};Lent::only(own(),std::vector<int>(p.begin(),p.end()));return p;}();const auto R=[&](unsigned a,unsigned b){return civ::skin::rnd(int(a+seed*101u),int(b),23);};const auto add=[&](int k,P c,P u,P v,double r){u=u.unit();v=(v-u*u.dot(v)).unit();all.push_back({part[size_t(k)],c,u,v,u.cross(v),r});};
        const double y0=-D::ribGap*(D::ribs_-1)/2,from=y0+140,L=2140,edge=from+.46*L;const auto clock=[&](double period,double first){double q=time/period+first;return q-std::floor(q);};
        for(unsigned i=0;i<9;++i){const double A=700+500*R(i,1),B=26+40*R(i,2),out=D::ribR+95+150*R(i,3),turn=2*M_PI*(i+.6*R(i,4))/9,mid=-120+240*R(i,5),pace=16+12*R(i,6),q=2*M_PI*clock(4.2*A/pace,R(i,7));const P n=D::around_(turn,1,0),s{n.z,0,-n.x},y{0,1,0};      // rounds along the yard: up on one side, back on the other
            const P c=n*out+y*(mid+A*std::sin(q))+s*(B*std::cos(q)),go=y*(A*std::cos(q))-s*(B*std::sin(q));add(Craft,c,go,n,14);}
        for(unsigned i=0;i<7;++i){const double t=clock(260+90*R(i,11),R(i,12)),turn=2*M_PI*(i+.7*R(i,13))/7;const int k=int((edge-y0)/D::ribGap)-2+int(i%4);const double y=y0+D::ribGap*(k+.5),far=D::ribR+80,near_=D::hullAt((y-from)/L)+9;const double f=t<.34?ease(t/.34):t<.62?1:t<.96?1-ease((t-.62)/.34):0;const P n=D::around_(turn,1,0);add(Carrier,n*(far+(near_-far)*f)+P{0,y+3*std::sin(2*M_PI*t),0},P{n.z,0,-n.x},{0,1,0},9);}      // z of the carrier looks at the hull
        for(unsigned i=0;i<12;++i){const double t=clock(300+140*R(i,21),R(i,22)),turn=2*M_PI*(i+.8*R(i,23))/12,y=edge-190+330*R(i,24)+46*std::sin(2*M_PI*t),dir=std::cos(2*M_PI*t);const P n=D::around_(turn,1,0);add(Sled,n*(D::hullAt((y-from)/L)+8.2+2*R(i,25))+P{0,y,0},{0,dir>=0?1.:-1.,0},n,4);}
        for(unsigned i=0;i<10;++i){const int k=2+int(i*2);const double turn=2*M_PI*R(i,31)+.5*std::sin(2*M_PI*clock(900+300*R(i,32),R(i,33)));const P n=D::around_(turn,1,0),s{n.z,0,-n.x};add(Gantry,n*(D::ribR+2.2)+P{0,y0+D::ribGap*k,0},s,n,14);}
        lo={1e9,1e9,1e9};hi={-1e9,-1e9,-1e9};for(const One& q:all){lo={std::min(lo.x,q.c.x-q.r),std::min(lo.y,q.c.y-q.r),std::min(lo.z,q.c.z-q.r)};hi={std::max(hi.x,q.c.x+q.r),std::max(hi.y,q.c.y+q.r),std::max(hi.z,q.c.z+q.r)};}
    }
    static P in(const One& q,P e){return {e.dot(q.u),e.dot(q.v),e.dot(q.w)};}
    bool nearest(P o,P d,double from,double& far,civ::Found& best,const One** who,bool any)const{
        bool hit=false;for(const One& q:all){const P e=q.c-o;const double t=e.dot(d);if(t+q.r<from||t-q.r>far||e.dot(e)-t*t>q.r*q.r)continue;civ::Found f;f.t=far;if(!own().lib.f.trace(q.part,in(q,o-q.c),in(q,d),from,f,any))continue;if(any)return true;best=f;far=f.t;*who=&q;hit=true;}return hit;
    }
    bool trace(P o,P d,double from,double far,double,FormHit& h)const override{
        civ::Found f;const One* q=nullptr;if(!nearest(o,d,from,far,f,&q,false))return false;h=FormHit{};h.t=f.t;P n=(q->u*f.n.x+q->v*f.n.y+q->w*f.n.z).unit();if(n.dot(d)>0)n=n*-1.;h.flat=h.normal=n;h.rough=.6;
        switch(f.mat){case civ::Lamp:h.colour={.8,.78,.7};h.glow=P{1.,.86,.66}*9.;break;case civ::Pane:h.colour={.03,.035,.04};h.rough=.1;break;case civ::Dark:h.colour={.05,.05,.052};break;case civ::Ochre:case civ::Saffron:h.colour={.56,.33,.08};h.rough=.5;break;case civ::Sage:h.colour={.33,.41,.31};break;case civ::Rust:h.colour={.24,.12,.07};h.rough=.9;break;case civ::Bronze:h.colour={.50,.34,.18};h.metal=.8;h.rough=.35;break;case civ::White:h.colour={.78,.78,.75};break;case civ::Coat:h.colour={.30,.32,.36};break;default:h.colour={.50,.50,.48};h.metal=.3;h.rough=.45;}
        return true;
    }
    bool blocks(P o,P d,double from,double far,double)const override{civ::Found f;const One* q=nullptr;return nearest(o,d,from,far,f,&q,true);}
};
// Bowed glass before the yard's row of models: 60 m long, 12 m high, standing 3.2 m out in the middle.
struct BowGlass final:Form {
    P c,n,s;static constexpr double Y=-180;BowGlass(){const double q=M_PI*1.25;n=P{-std::sin(q),0,-std::cos(q)};s=P{std::cos(q),0,-std::sin(q)};c=n*-159.+P{0,Y,0};const P a=c-s*31.-P{12,7,12},b=c+s*31.+P{12,7,12};lo={std::min(a.x,b.x)-24,Y-7,std::min(a.z,b.z)-24};hi={std::max(a.x,b.x)+24,Y+7,std::max(a.z,b.z)+24};}
    bool trace(P,P,double,double,double,FormHit&)const override{return false;}bool blocks(P,P,double,double,double)const override{return false;}
    // out from the rib's inner side: 6 + 3.2 (1 - (y/6)^2), less the bend of the rib (a sagitta of x^2 / 318)
    int veils(P o,P d,double from,double far,double,FormVeil* out,int most)const override{
        const P e=o-c;const double x=e.dot(s),y=e.y,z=e.dot(n),dx=d.dot(s),dy=d.y,dz=d.dot(n);const double A=3.2/36*dy*dy-dx*dx/318,B=dz+2*3.2/36*y*dy-2*x*dx/318,C=z-9.2+3.2/36*y*y-x*x/318;double t[2];int n_=0,k=0;
        if(std::abs(A)<1e-12){if(std::abs(B)>1e-12)t[n_++]=-C/B;}else{const double D=B*B-4*A*C;if(D<0)return 0;const double q=std::sqrt(D);t[0]=(-B-q)/(2*A);t[1]=(-B+q)/(2*A);if(t[0]>t[1])std::swap(t[0],t[1]);n_=2;}
        for(int i=0;i<n_&&k<most;++i){if(t[i]<=from||t[i]>=far)continue;const double X=x+dx*t[i],W=y+dy*t[i];if(std::abs(X)>30||std::abs(W)>6)continue;FormVeil v;v.t=t[i];v.flat=(n+P{0,2*3.2/36*W,0}-s*(2*X/318)).unit();if(v.flat.dot(d)>0)v.flat=v.flat*-1.;const double g=1-std::abs(v.flat.dot(d));v.share=std::min(.96,.07+.88*g*g*g*g*g);v.colour={.93,.95,.94};v.metal=1;v.rough=.05;out[k++]=v;}
        return k;
    }
    double open(P,P,double,double)const override{return .9;}
};
// The clear shell of the deserted street: half an ellipse over it, 280 m long, panes of 10 m in 14 strips. A good third of them are gone: that is how the air went. The hoops stand in void-city.hpp, street(); same numbers.
struct StreetShell final:Form {
    static constexpr double X=140,A=25.6,B=22,Y0=-1.2;StreetShell(){lo={-X,Y0,-A};hi={X,Y0+B,A};}
    static bool gone(double x,double q){const int i=int(std::floor((x+X)/10)),j=int(std::floor(q/M_PI*14));const double u=civ::skin::rnd(i*31+j,7,3),n=civ::skin::rnd(i/3,j/3,11);return u<(n>.6?.8:.16);}      // holes in groups
    bool trace(P,P,double,double,double,FormHit&)const override{return false;}bool blocks(P,P,double,double,double)const override{return false;}
    int veils(P o,P d,double from,double far,double,FormVeil* out,int most)const override{
        const double y=(o.y-Y0)/B,z=o.z/A,v=d.y/B,w=d.z/A,a=v*v+w*w,b=y*v+z*w,D=b*b-a*(y*y+z*z-1);if(a<1e-14||D<=0)return 0;const double e=std::sqrt(D),t[2]={(-b-e)/a,(-b+e)/a};int k=0;
        for(double s:t){if(s<=from||s>=far||k>=most)continue;const P p=o+d*s;if(std::abs(p.x)>X||p.y<Y0||gone(p.x,std::atan2((p.y-Y0)/B,p.z/A)))continue;FormVeil f;f.t=s;f.flat=P{0,(p.y-Y0)/(B*B),p.z/(A*A)}.unit();if(f.flat.dot(d)>0)f.flat=f.flat*-1.;const double g=1-std::abs(f.flat.dot(d)),dust=.05+.10*civ::skin::rnd(int(std::floor((p.x+X)/10)),int(s>0),5);f.share=std::min(.96,.05+dust+.80*g*g*g*g*g);f.colour={.90,.92,.93};f.metal=1;f.rough=.05;out[k++]=f;}
        return k;
    }
    double open(P,P,double,double)const override{return .88;}
};
// Water of ponds and wells: round mirrors where the maker listed a bed with soil -1. Sorted by angle round the wheel, so that a ray asks few of them.
struct Pools final:Form {
    struct Pool {P at,up;double r;};std::vector<Pool> all;struct Box_ {P lo,hi;int a,b;};std::vector<Box_> groups;
    void collect(const civ::Forest& f,int which,P at,P u,P v,P w,int deep=0){
        const civ::Part& q=f.part[size_t(which)];const auto turn=[&](P e){return u*e.x+v*e.y+w*e.z;};for(const civ::Bed& b:q.bed)if(b.soil<0&&b.soil>-1.5)all.push_back({at+turn(b.at),v.unit(),std::min(b.hx,b.hz)});
        if(deep<12)for(const civ::Copy& c:q.copy)collect(f,c.part,at+turn(c.at),turn(c.u*c.sx),turn(c.v*c.sy),turn(c.w*c.sz),deep+1);
    }
    Pools(const std::string& name,unsigned seed){
        const auto hold=Lent::gate();const auto lent=Lent::get<4>();civ::HouseKit& kit=*lent;const auto made=civ::hungPieces(kit,name,{0,0,0},0,1,seed);const civ::Forest& f=kit.lib.f;
        for(const civ::Copy& c:f.part[size_t(made.at(0).part)].copy)collect(f,c.part,c.at,c.u*c.sx,c.v*c.sy,c.w*c.sz);
        std::sort(all.begin(),all.end(),[](const Pool& a,const Pool& b){return std::atan2(a.at.x,a.at.z)<std::atan2(b.at.x,b.at.z);});lo={1e30,1e30,1e30};hi={-1e30,-1e30,-1e30};
        for(int i=0;i<int(all.size());i+=8){Box_ g{{1e30,1e30,1e30},{-1e30,-1e30,-1e30},i,std::min(i+8,int(all.size()))};for(int j=g.a;j<g.b;++j){const Pool& q=all[size_t(j)];g.lo={std::min(g.lo.x,q.at.x-q.r),std::min(g.lo.y,q.at.y-q.r),std::min(g.lo.z,q.at.z-q.r)};g.hi={std::max(g.hi.x,q.at.x+q.r),std::max(g.hi.y,q.at.y+q.r),std::max(g.hi.z,q.at.z+q.r)};}
            lo={std::min(lo.x,g.lo.x),std::min(lo.y,g.lo.y),std::min(lo.z,g.lo.z)};hi={std::max(hi.x,g.hi.x),std::max(hi.y,g.hi.y),std::max(hi.z,g.hi.z)};groups.push_back(g);}
        {std::vector<BoxTree::Box> b;for(const Pool& q:all){const P w{q.r,q.r,q.r};b.push_back({q.at-w,q.at+w});}tree.make(b);}
        if(all.empty())lo=hi={0,0,0};std::fprintf(stderr,"PERI_CIV: %zu ponds and wells\n",all.size());
    }
    BoxTree tree;
    int cross(P o,P d,double from,double far,double* t,int* which,int most)const{
        int n=0;if(all.empty())return 0;double end=far;tree.walk(o,d,from,end,[&](int i){const Pool& q=all[size_t(i)];const double s=q.up.dot(d);if(std::abs(s)<1e-9)return false;const double e=q.up.dot(q.at-o)/s;if(e<=from||e>=far)return false;const P m=o+d*e-q.at;if(m.dot(m)>q.r*q.r)return false;
            int at;if(n<most)at=n++;else{if(t[most-1]<=e)return false;at=most-1;}while(at>0&&t[at-1]>e){t[at]=t[at-1];which[at]=which[at-1];--at;}t[at]=e;which[at]=i;if(n==most)end=t[most-1];return false;});
        return n;
    }
    bool trace(P o,P d,double from,double far,double pixel,FormHit& h)const override{
        double t[1];int w[1]={-1};if(cross(o,d,from,far,t,w,1)<1)return false;const Pool& q=all[size_t(w[0])];const P p=o+d*t[0]-q.at,a=(std::abs(q.up.y)<.9?P{0,1,0}:P{1,0,0}).cross(q.up).unit(),b=q.up.cross(a);
        const double x=p.dot(a),z=p.dot(b),calm=1/(1+t[0]*pixel*40),s=calm*(.012*std::sin(x*3.1+z*1.7)+.009*std::sin(z*5.3-x*2.2)),c=calm*(.011*std::sin(z*2.7-x*1.1)+.008*std::sin(x*6.1+z*.7)),side=q.up.dot(d)>0?-1:1;
        h.t=t[0];h.flat=q.up*side;h.normal=((q.up+a*s+b*c)*side).unit();if(h.normal.dot(d)>0)h.normal=h.flat;h.colour={.024,.044,.036};h.glow={0,0,0};h.rough=.04;h.metal=0;return true;
    }
    bool blocks(P o,P d,double from,double far,double)const override{double t[1];int w[1];return cross(o,d,from,far,t,w,1)>0;}
    int veils(P o,P d,double from,double far,double pixel,FormVeil* out,int most)const override{
        return 0;double t[2];int w[2]={-1,-1};const int n=cross(o,d,from,far,t,w,std::min(most,2));
        for(int i=0;i<n;++i){const Pool& q=all[size_t(w[i])];const P p=o+d*t[i]-q.at,a=(std::abs(q.up.y)<.9?P{0,1,0}:P{1,0,0}).cross(q.up).unit(),b=q.up.cross(a);const double x=p.dot(a),z=p.dot(b),calm=1/(1+t[i]*pixel*40),s=calm*(.012*std::sin(x*3.1+z*1.7)+.009*std::sin(z*5.3-x*2.2)),c=calm*(.011*std::sin(z*2.7-x*1.1)+.008*std::sin(x*6.1+z*.7));
            FormVeil v;v.t=t[i];v.flat=(q.up+a*s+b*c).unit();if(v.flat.dot(d)>0)v.flat=v.flat*-1.;const double e=1-std::abs(v.flat.dot(d)),m=e*e*e*e*e;v.share=std::min(.98,.74+.24*m);v.colour={.022,.042,.034};v.rough=.05;out[i]=v;}
        return n;
    }
};
template<int K> static std::shared_ptr<const Form> megaGreen(unsigned n,double){static const char* const f[8]={"hang","stack","fleet","axle","braid","lattice","beads","slips"};return std::make_shared<Green>("mega-"+std::string(f[K])+"-"+std::to_string(n),1u);}      // plants in the beds of the great works; the form's seed is their number
template<int K> static std::shared_ptr<const Form> green(unsigned seed,double){static const char* const n[6]={"ring","ring-small","ring-old","ring-high","ring-wide","ring-pale"};return std::make_shared<Green>(n[K],seed);}
template<int K> static std::shared_ptr<const Form> wheelGreen(unsigned seed,double){static const char* const n[3]={"wheel","wheel-old","wheel-pale"};return std::make_shared<Edgewise>(std::make_shared<Green>(n[K],seed));}
template<int K> static std::shared_ptr<const Form> wheelPools(unsigned seed,double){static const char* const n[3]={"wheel","wheel-old","wheel-pale"};return std::make_shared<Edgewise>(std::make_shared<Pools>(n[K],seed));}
// Glass of the terrace glasshouses, seed 0..5: the numbers of Maker::piece.
template<int R> static std::shared_ptr<const Form> glasshouse(unsigned seed,double){using M=civ::sky::Maker;const int k=int(seed%3),e=seed<3?1:-1;return std::make_shared<Vault>(R+e*(100.+34*k-M::GlassAway),M::GlassHalf,-12.-20*k-(e<0?6:0)+.5);}
// People of a place without ground, by rule: the maker marks where somebody stands (Maker::person), the bodies are the townspeople of the streets. Every place has them by the line `form NAME-folk`; without it nothing.
struct Crowd final:Form {
    struct One {const Form* form;P at,u,v,w;double r;P mid;int kind=0;unsigned key=0;};std::vector<One> all;std::vector<std::shared_ptr<const Form>> made;BoxTree tree;
    static P turn(const One& q,P e){return q.u*e.x+q.v*e.y+q.w*e.z;}
    static P into(const One& q,P e){return {e.dot(q.u),e.dot(q.v),e.dot(q.w)};}
    static constexpr int kinds=8;
    void collect(const civ::Forest& f,int which,P at,P u,P v,P w,unsigned key,int deep=0){
        const civ::Part& q=f.part[size_t(which)];const auto turn_=[&](P e){return u*e.x+v*e.y+w*e.z;};int k=0;
        for(const civ::Bed& b:q.bed)if(b.soil<=-10){const unsigned s=key*31u+unsigned(++k);const int kind=std::clamp(int(-b.soil-10+.5),0,kinds-1);One o;o.form=made[size_t(kind*2+int((s*2654435761u)>>31))].get();o.at=at+turn_(b.at);o.v=v.unit();P z=turn_(b.w);o.w=(z-o.v*z.dot(o.v)).unit();o.u=o.v.cross(o.w);o.kind=kind;o.key=s;all.push_back(o);}
        k=0;if(deep<12)for(const civ::Copy& c:q.copy)collect(f,c.part,at+turn_(c.at),turn_(c.u*c.sx),turn_(c.v*c.sy),turn_(c.w*c.sz),key*2654435761u+unsigned(++k)+c.seed,deep+1);
    }
    // The nearest body of the place on a ray given in the place's own metres.
    static double reach(const civ::Forest& f,const std::vector<civ::Copy>& top,P o,P d,double far){for(const civ::Copy& c:top){const P e=o-c.at;civ::Found h;h.t=far;if(f.trace(c.part,{e.dot(c.u)/c.sx,e.dot(c.v)/c.sy,e.dot(c.w)/c.sz},{d.dot(c.u)/c.sx,d.dot(c.v)/c.sy,d.dot(c.w)/c.sz},0,h)&&h.t<far)far=h.t;}return far;}
    // Whoever walks needs a free way: the common rule of all places (free-way.hpp). Where there is none he stands.
    void findWay(const civ::Forest& f,const std::vector<civ::Copy>& top,One& q,int& turned,int& still)const{if(q.kind!=0)return;const auto r=civ::life::freeWay<P>([&](P o,P d,double far){return reach(f,top,o,d,far);},q.at,q.v,q.w);
        if(r.free){if(r.turn!=0){++turned;const P w=q.w,side=q.v.cross(w);q.w=(w*std::cos(r.turn)+side*std::sin(r.turn)).unit();q.u=q.v.cross(q.w);}return;}++still;q.kind=1;q.form=made[size_t(2+int((q.key*2654435761u)>>31))].get();}
    Crowd(const std::string& name,double time){
        static const char* const who[kinds]={"walker","stander","speaker","listener","seller","sweeper","worker","elder"};made.resize(2*kinds);{std::vector<std::thread> work;for(int j=0;j<2*kinds;++j)work.emplace_back([&,j]{made[size_t(j)]=civ::life::streetPerson(who[j/2],unsigned(j*31+7),time+j*1.7);});for(auto& w:work)w.join();}
        const auto hold=Lent::gate();const auto lent=Lent::get<5>();civ::HouseKit& kit=*lent;const auto top=civ::isMega(name)?civ::megaPieces(kit,name,{0,0,0},0,1,1u):civ::hungPieces(kit,name,{0,0,0},0,1,1u);
        for(const civ::Copy& c:top)collect(kit.lib.f,c.part,c.at,c.u*c.sx,c.v*c.sy,c.w*c.sz,c.seed);
        {std::atomic<size_t> next{0};std::atomic<int> turned{0},still{0};std::vector<std::thread> work;for(int j=0;j<8;++j)work.emplace_back([&]{int a=0,b=0;for(size_t i;(i=next++)<all.size();)findWay(kit.lib.f,top,all[i],a,b);turned+=a;still+=b;});for(auto& w:work)w.join();int walkers=0;for(One& q:all){walkers+=q.kind==0;const P c=(q.form->lo+q.form->hi)*.5;q.r=(q.form->hi-q.form->lo).size()/2;q.mid=q.at+turn(q,c);}
        std::fprintf(stderr,"PERI_CIV: walkers of %s: %d go, %d of them turned to a free way, %d stand because there is none\n",name.c_str(),walkers,int(turned),int(still));}
        std::vector<BoxTree::Box> b;lo={1e30,1e30,1e30};hi={-1e30,-1e30,-1e30};for(const One& q:all){const P e{q.r,q.r,q.r};b.push_back({q.mid-e,q.mid+e});lo={std::min(lo.x,b.back().lo.x),std::min(lo.y,b.back().lo.y),std::min(lo.z,b.back().lo.z)};hi={std::max(hi.x,b.back().hi.x),std::max(hi.y,b.back().hi.y),std::max(hi.z,b.back().hi.z)};}
        if(all.empty())lo=hi={0,0,0};tree.make(b);std::fprintf(stderr,"PERI_CIV: people of %s: %zu\n",name.c_str(),all.size());
    }
    template<class Use> void each(P o,P d,double from,const double& far,Use use)const{if(all.empty())return;tree.walk(o,d,from,far,[&](int i){const One& q=all[size_t(i)];const P e=q.mid-o;const double t=e.dot(d);if(t+q.r<from||t-q.r>far||e.dot(e)-t*t>q.r*q.r)return false;return bool(use(q));});}
    bool trace(P o,P d,double from,double far,double pixel,FormHit& h)const override{bool any=false;double best=far;each(o,d,from,best,[&](const One& q){FormHit g=h;if(q.form->trace(into(q,o-q.at),into(q,d),from,best,pixel,g)&&g.t<best){best=g.t;h=g;h.flat=turn(q,g.flat);h.normal=turn(q,g.normal);any=true;}return false;});return any;}
    bool blocks(P o,P d,double from,double far,double pixel)const override{bool any=false;each(o,d,from,far,[&](const One& q){return any=q.form->blocks(into(q,o-q.at),into(q,d),from,far,pixel);});return any;}
};
template<int K> static std::shared_ptr<const Form> megaFolk(unsigned n,double time){static const char* const f[8]={"hang","stack","fleet","axle","braid","lattice","beads","slips"};return std::make_shared<Crowd>("mega-"+std::string(f[K])+"-"+std::to_string(n),time);}
template<int K> static std::shared_ptr<const Form> folkOf(unsigned,double time){static const char* const n[5]={"mast","mast-short","mast-old","mast-pale","village-street"};return std::make_shared<Crowd>(n[K],time);}
template<int K> static std::shared_ptr<const Form> greenOf(unsigned,double){static const char* const n[5]={"mast","mast-short","mast-old","mast-pale","village-street"};return std::make_shared<Green>(n[K],1u);}
static Make maker(const std::string& name){
    if(name=="mega-hang-folk")return &megaFolk<0>;if(name=="mega-stack-folk")return &megaFolk<1>;if(name=="mega-fleet-folk")return &megaFolk<2>;if(name=="mega-axle-folk")return &megaFolk<3>;if(name=="mega-braid-folk")return &megaFolk<4>;if(name=="mega-lattice-folk")return &megaFolk<5>;if(name=="mega-beads-folk")return &megaFolk<6>;if(name=="mega-slips-folk")return &megaFolk<7>;if(name=="mast-folk")return &folkOf<0>;if(name=="mast-short-folk")return &folkOf<1>;if(name=="mast-old-folk")return &folkOf<2>;if(name=="mast-pale-folk")return &folkOf<3>;if(name=="village-street-folk")return &folkOf<4>;if(name=="mast-green")return &greenOf<0>;if(name=="mast-short-green")return &greenOf<1>;if(name=="mast-old-green")return &greenOf<2>;if(name=="mast-pale-green")return &greenOf<3>;if(name=="village-street-green")return &greenOf<4>;
    if(name=="wheel-roof")return [](unsigned,double)->std::shared_ptr<const Form>{return std::make_shared<Edgewise>(std::make_shared<Turned>(false));};
    if(name=="wheel-river")return [](unsigned,double)->std::shared_ptr<const Form>{return std::make_shared<Edgewise>(std::make_shared<Turned>(true));};
    if(name=="wheel-old-green")return &wheelGreen<1>;if(name=="wheel-pale-green")return &wheelGreen<2>;if(name=="wheel-old-pools")return &wheelPools<1>;if(name=="wheel-pale-pools")return &wheelPools<2>;
    if(name=="ring-pale-green")return &green<5>;if(name=="ring-pale-glass")return &glasshouse<4000>;if(name=="ring-pale-vault")return [](unsigned,double)->std::shared_ptr<const Form>{return std::make_shared<Vault>(4000,22.15,24);};
    if(name=="village-pale-green")return [](unsigned s,double)->std::shared_ptr<const Form>{return std::make_shared<Green>("village-pale",s);};
    if(name=="wheel-mirrors")return [](unsigned,double time)->std::shared_ptr<const Form>{return std::make_shared<Edgewise>(std::make_shared<Mirrors>(time,0u));};
    if(name=="wheel-old-mirrors")return [](unsigned,double time)->std::shared_ptr<const Form>{return std::make_shared<Edgewise>(std::make_shared<Mirrors>(time,0x30c0u));};      // four of 24 sectors lost: there the valley lies in shade
    if(name=="wheel-folk")return [](unsigned s,double time)->std::shared_ptr<const Form>{return std::make_shared<Edgewise>(std::make_shared<Folk>(s,time));};
    if(name=="wheel-falls")return [](unsigned s,double time)->std::shared_ptr<const Form>{return std::make_shared<Edgewise>(Falls::at("wheel",s,time,7.8));};
    if(name=="wheel-lifter")return [](unsigned,double time)->std::shared_ptr<const Form>{return std::make_shared<Edgewise>(std::make_shared<Lifter>(time));};
    if(name=="village-street-shell")return [](unsigned,double)->std::shared_ptr<const Form>{return std::make_shared<StreetShell>();};
    if(name=="yard-life")return [](unsigned s,double time)->std::shared_ptr<const Form>{return std::make_shared<YardLife>(s,time);};
    if(name=="yard-glass")return [](unsigned,double)->std::shared_ptr<const Form>{return std::make_shared<BowGlass>();};
#define VILLAGE(end) if(name=="village" end "-rocks")return [](unsigned s,double)->std::shared_ptr<const Form>{return std::make_shared<Rocks>("village" end,s);};
    VILLAGE("")VILLAGE("-old")VILLAGE("-pale")VILLAGE("-large")VILLAGE("-ice")VILLAGE("-domes")VILLAGE("-ropes")VILLAGE("-cells")VILLAGE("-street")VILLAGE("-pilots")
#undef VILLAGE
    if(name=="wheel-air")return [](unsigned,double time)->std::shared_ptr<const Form>{return std::make_shared<Edgewise>(std::make_shared<WheelAir>(time,0u));};
    if(name=="wheel-plate")return [](unsigned,double time)->std::shared_ptr<const Form>{return std::make_shared<Edgewise>(std::make_shared<WhitePlate>(time));};      // for measuring only, one test picture
#ifdef CLOUDS_HAND
    if(name=="handboard")return [](unsigned s,double)->std::shared_ptr<const Form>{return std::make_shared<HandBoard>(s);};      // a2716aafb23dbe1df's reference for left and right, for one test picture
#endif
    if(name=="ring-steam")return [](unsigned s,double)->std::shared_ptr<const Form>{return std::make_shared<Steam>(4000.,12,s);};
    if(name=="wheel-pools")return [](unsigned s,double)->std::shared_ptr<const Form>{return std::make_shared<Edgewise>(std::make_shared<Pools>("wheel",s));};
    if(name=="wheel-green")return [](unsigned s,double)->std::shared_ptr<const Form>{return std::make_shared<Edgewise>(std::make_shared<Green>("wheel",s));};
    if(name=="yard-green")return [](unsigned s,double)->std::shared_ptr<const Form>{return std::make_shared<Green>("yard",s);};
    if(name=="mega-hang-green")return &megaGreen<0>;if(name=="mega-stack-green")return &megaGreen<1>;if(name=="mega-fleet-green")return &megaGreen<2>;if(name=="mega-axle-green")return &megaGreen<3>;if(name=="mega-braid-green")return &megaGreen<4>;if(name=="mega-lattice-green")return &megaGreen<5>;if(name=="mega-beads-green")return &megaGreen<6>;if(name=="mega-slips-green")return &megaGreen<7>;
    if(name=="ring-green")return &green<0>;if(name=="ring-small-green")return &green<1>;if(name=="ring-old-green")return &green<2>;if(name=="ring-high-green")return &green<3>;if(name=="ring-wide-green")return &green<4>;
    if(name=="ring-glass"||name=="ring-old-glass")return &glasshouse<4000>;if(name=="ring-small-glass")return &glasshouse<1500>;if(name=="ring-high-glass")return &glasshouse<3000>;if(name=="ring-wide-glass")return &glasshouse<6000>;
    if(name=="ring-vault")return [](unsigned,double)->std::shared_ptr<const Form>{return std::make_shared<Vault>(4000,22.15,24,240*16);};      // with its ribs: Record::glassRibs
    if(name=="ring-small-vault")return [](unsigned,double)->std::shared_ptr<const Form>{return std::make_shared<Vault>(1500,22.15,24);};
    if(name=="ring-old-vault")return [](unsigned,double)->std::shared_ptr<const Form>{return std::make_shared<Vault>(4000,22.15,24);};
    if(name=="ring-high-vault")return [](unsigned,double)->std::shared_ptr<const Form>{return std::make_shared<Vault>(3000,22.15,24);};
    if(name=="ring-wide-vault")return [](unsigned,double)->std::shared_ptr<const Form>{return std::make_shared<Vault>(6000,22.15,24);};
    return nullptr;
}
}
