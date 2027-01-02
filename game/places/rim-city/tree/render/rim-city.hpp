#pragma once
// civ/places/cinder: CITIES ON A CRATER WALL. One rule, many places: `form rim-city 0 0 0 SPIN SEED` and `form rim-mirrors 0 0 0 SPIN SEED`; seed = row of rim-sites.inc (found by wall-site.mjs).
// Own axes: x along the crest, y up over the place's zero, z out over the crater. The land is the engine's own; nothing here flattens it.
// Load: rooms are vaults of 6 m, houses stand on decks, decks on arches, arches on piers, piers on the slope. Air pushes the glass of the covered streets up: steel ribs hold it down to the walls beside.
// Light: suns, shadow and lamps are the engine's. The mirrors on the crest throw real sun: a surface is lit by a mirror only where it lies inside that mirror's beam and nothing stands between.
#include <unordered_map>
#include "rim-sites.inc"
#include "land-shade.hpp"
#include "far-land.hpp"
#include "seat-street.hpp"
#include <cstring>
#include <atomic>
#include "civ-lampray.hpp"
namespace civcity { namespace my {
#ifdef RIM_CLOCK
struct RimClock{static inline std::atomic<unsigned long long> t[2][8]{},n[2][8]{};static inline thread_local unsigned tick=0;static inline thread_local bool on=false;static inline thread_local int wide=0;
    ~RimClock(){static const char* const name[8]={"whole ray","bodies","nets","yards","surface","far lamps","mirrors","shadow ray"};for(int w=0;w<2;++w)for(int k=0;k<8;++k)std::fprintf(stderr,"RIMCLOCK %s %-10s calls %llu ns each %.0f, total thread s %.1f\n",w?"bounced":"seen",name[k],n[w][k].load()*64,n[w][k]?double(t[w][k])/n[w][k]:0.,double(t[w][k])*64e-9);}
    template<class F> static auto run(int k,F f){if(!on)return f();const auto a=std::chrono::steady_clock::now();auto r=f();t[wide][k]+=(unsigned long long)std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-a).count();++n[wide][k];return r;}};
inline RimClock rimClock;
#define RIM_T(k,...) RimClock::run(k,[&]{return __VA_ARGS__;})
#else
#define RIM_T(k,...) (__VA_ARGS__)
#endif
inline P rimSun{0,1,0},rimMade{0,-2,0};inline double rimPower=1;inline bool rimBeam(){static const bool on=[]{const char* q=getenv("PERI_CIV_RIMBEAM");return q&&*q=='1';}();return on;}inline bool rimGlint(){static const bool on=[]{const char* q=getenv("PERI_CIV_RIMGLINT");return !(q&&*q=='0');}();return on;}      // PERI_CIV_RIMGLINT=0: no light from the mast mirrors at all, for comparisons
inline double rimWatts(double angle){const double q=149597870700./(1.33*695700000.)*std::sin(angle);return 2.13*q*q;}inline bool rimTurning=false;      // main sun of this picture in the axes of the place; the one the mirrors were turned to
inline thread_local bool rimBounce=false;      // the ray to the sun starts on a wall that throws light back, not on what the eye sees
inline bool rimStale(){return rimTurning&&(rimMade-rimSun).size()>0;}
struct RimCity;inline const RimCity* rimTown=nullptr;      // the city of this picture, for light that comes over from the far wall
struct RimCity final: ::peri::civ::fixture::FixedForm<Form,RimCity,civ::Oval,civ::Cylinder> {
    FarLand over;
    enum Mat {Wall=300,Trim,Deck,Cast,Metal,Shine,Front,Pane_,Dust,Paint,Silver,Hall,Track,Spoil,Suit,Cloth,Skin,Floor,Beacon,Ember,Wood,Gloss,Case,Tile,Frost,Leaf,Face,Rail,Stop,Go,ShineW,EmberW,FrostW,Ballast,OreCar,Iron,Banded,Slat,Plate};static bool lamp(int m){return m==Shine||m==Ember||m==Frost||m==Stop||m==Go||wallLamp(m);}
    // the lamps in a hood on a wall: they shine down and away from the wall (the local z of the lamp body), so nothing behind the wall asks for them
    static bool wallLamp(int m){return m==ShineW||m==EmberW||m==FrostW;}static int onWall(int m){static const bool on=[]{const char* q=getenv("PERI_CIV_RIMWALL");return q&&*q=='1';}();return !on?m:m==Shine?ShineW:m==Ember?EmberW:m==Frost?FrostW:m;}static int plain(int m){return m==ShineW?Shine:m==EmberW?Ember:m==FrostW?Frost:m;}static constexpr double wallEdge=.28,wallFull=.85;static P wallAim(P out){return P{0,-.9,0}+out*.436;}static P signalHue(bool stop){const P q=City::hue(City::Warm);const double y=.2126*q.x+.7152*q.y+.0722*q.z;return (stop?P{3.1,.42,.14}:P{.22,1.18,.62})*y;}static P frostHue(){const P q=City::hue(City::Warm);const double y=.2126*q.x+.7152*q.y+.0722*q.z;return P{.90,1.01,1.20}*y;}static P hueOf(int k){return k==1?emberHue():k==2?frostHue():k>2?signalHue(k==3):City::hue(City::Warm);}static P emberHue(){const P q=City::hue(City::Warm);return {q.x*1.18,q.y*.84,q.z*.46};}
    static constexpr double Bay=6,Storey=4.2;
    static ::peri::civ::fixture::Emission emission(int m){
        return {lamp(m)?peri::civ::lampvalue::listGlow(2500.f):
            m==Beacon?peri::civ::lampvalue::listGlow(6000.f):0.,m==Beacon};
    }
    // ---- the land under the city, sampled once
    struct Land {static constexpr int N=241,M=281;static constexpr double Cell=20,X0=-2400,Z0=-1000;std::vector<float> h;double ca=1,sa=0;
        void take(const moon::Site& s,double spin){ca=std::cos(spin);sa=std::sin(spin);h.resize(size_t(N)*M);std::vector<std::thread> t;for(int w=0;w<8;++w)t.emplace_back([&,w]{for(int k=w;k<M;k+=8){double y=1e300;for(int i=0;i<N;++i){const double x=X0+i*Cell,z=Z0+k*Cell;y=s.foot(x*ca+z*sa,z*ca-x*sa,y,true);h[size_t(k)*N+size_t(i)]=float(y);}}});for(auto& q:t)q.join();}
        double operator()(double x,double z)const{const double u=std::clamp((x-X0)/Cell,0.,N-1.001),v=std::clamp((z-Z0)/Cell,0.,M-1.001);const int i=int(u),k=int(v);const double a=u-i,b=v-k;const auto q=[&](int e,int f){return double(h[size_t(k+f)*N+size_t(i+e)]);};return (q(0,0)*(1-a)+q(1,0)*a)*(1-b)+(q(0,1)*(1-a)+q(1,1)*a)*b;}
    } land;
    // The ground itself, every stone of it: the plan reads the calm land above, but what stands or walks takes its height from here.
    moon::Site site{0,0,0};double rock(double x,double z)const{return site.foot(x*land.ca+z*land.sa,z*land.ca-x*land.sa,land(x,z));}
    double rockUnder(P p,P q,double half)const{const double L=std::hypot(q.x-p.x,q.z-p.z);const P s=L>.01?P{-(q.z-p.z)/L,0,(q.x-p.x)/L}:P{1,0,0};const int n=std::max(1,int(std::ceil(L/1.5))),m=std::max(1,int(std::ceil(half/1.5)));double y=-1e300;for(int i=0;i<=n;++i)for(int k=-m;k<=m;++k){const P v=p+(q-p)*(double(i)/n)+s*(half*k/m);y=std::max(y,rock(v.x,v.z));}return y;}      // the highest under a strip from p to q
    Forest f,g;int root=-1,panes=-1;std::vector<char> lampIn;double crestY=0,spin=0;std::vector<P> aims;struct Mast {P at;double w,h;};std::vector<Mast> masts;
    // LATTICE of the masts, apart from everything else: solid while a rod is wider than 2.5 pixels, else a thin layer in veils()
    struct Lace {P a,b;double r;};struct LaceSet {P lo{1e30,1e30,1e30},hi{-1e30,-1e30,-1e30};std::vector<Lace> rod;};std::vector<LaceSet> laces;Forest net;int netRoot=-1;static constexpr double solidFrom=2.5;
    // STEPS lie on boards of their own a hand deeper, in a tree of their own: where a step is less than a pixel high the eye gets the boards, and no light asks for them
    Build tread;Forest treads;int treadRoot=-1;
    // A shadow ray still meets solid rods in the ordinary forest. The
    // subpixel pass asks the very same analytic segment equations in four
    // columns, folding their coverage in the order the rods were made.
    struct Loom {
        using Four=double __attribute__((vector_size(32)));
        using Tags=long long __attribute__((vector_size(32)));
        struct Box {
            Four lo[3],hi[3],mid[3];
            unsigned spans(P o,P d,double from,double far,double pixel)const{
                const double eye[3]={o.x,o.y,o.z},way[3]={d.x,d.y,d.z};
                const Four zero{};
                Four center=zero;
                for(int k=0;k<3;++k)center+=(mid[k]-eye[k])*way[k];
                const Four g=(2.*pixel)*(center>0?center:zero)+1.;
                Four a=zero+from,b=zero+far;
                Tags valid={-1,-1,-1,-1};
                for(int k=0;k<3;++k){
                    if(std::abs(way[k])<1e-12){
                        valid&=~((eye[k]<lo[k]-g)|(eye[k]>hi[k]+g));
                        continue;
                    }
                    const Four x=(lo[k]-g-eye[k])/way[k],y=(hi[k]+g-eye[k])/way[k];
                    const Four left=x>y?y:x,right=x>y?x:y;
                    a=left>a?left:a;b=right<b?right:b;
                }
                valid&=~(a>b);
                return unsigned(_mm256_movemask_pd((__m256d)valid));
            }
        };
        struct Rod {
            Four x,y,z,u,v,w,r,ee;
            unsigned sample(P o,P d,double dd,double from,double far,double pixel,Four& share,Four& at)const{
                const Four gx=o.x-x,gy=o.y-y,gz=o.z-z;
                const Four ed=(u*d.x+v*d.y)+w*d.z;
                const Four A=ee*dd-ed*ed;
                const Four eg=(u*gx+v*gy)+w*gz;
                const Four gd=(gx*d.x+gy*d.y)+gz*d.z;
                const Four zero{},one=zero+1.;
                const auto usable=A>1e-12*ee*dd;
                const Four t=usable?(eg*dd-ed*gd)/(usable?A:one):zero+.5;
                const Four mid=t<0.?zero:(t>1.?one:t);
                const Four cx=x+u*mid,cy=y+v*mid,cz=z+w*mid;
                at=(((cx-o.x)*d.x+(cy-o.y)*d.y)+(cz-o.z)*d.z)/dd;
                const Four p=pixel*at;
                const Tags wanted=(at>from)&(at<far)&(2.*r<solidFrom*p);
                if(!_mm256_movemask_pd((__m256d)wanted))return 0;
                const Four dx=o.x+d.x*at-cx,dy=o.y+d.y*at-cy,dz=o.z+d.z*at-cz;
                const Four off=(Four)_mm256_sqrt_pd((dx*dx+dy*dy)+dz*dz);
                const Four top=off+p/2.,bottom=off-p/2.;
                share=((top>r?r:top)-(bottom<-r?-r:bottom))/(wanted?p:one);
                return unsigned(_mm256_movemask_pd((__m256d)(wanted&(share>0.))));
            }
        };
        std::vector<Box> boxes;
        std::vector<Rod> rods;
        std::vector<size_t> first;
        void compile(const std::vector<LaceSet>& list){
            boxes.clear();rods.clear();first.clear();
            boxes.resize((list.size()+3)/4);
            for(size_t i=0;i<list.size();++i){
                auto& s=list[i];auto& row=boxes[i/4];
                const double lo[3]={s.lo.x,s.lo.y,s.lo.z},hi[3]={s.hi.x,s.hi.y,s.hi.z};
                for(int j=0;j<3;j++){
                    row.lo[j][i%4]=lo[j];row.hi[j][i%4]=hi[j];
                    row.mid[j][i%4]=(lo[j]+hi[j])/2.;
                }
                first.push_back(rods.size());
                for(size_t j=0;j<s.rod.size();j+=4){
                    Rod q{};
                    for(size_t k=0;k<4;k++){
                        const auto& a=s.rod[std::min(j+k,s.rod.size()-1)];
                        const P e=a.b-a.a;
                        q.x[k]=a.a.x;q.y[k]=a.a.y;q.z[k]=a.a.z;
                        q.u[k]=e.x;q.v[k]=e.y;q.w[k]=e.z;q.r[k]=a.r;q.ee[k]=e.dot(e);
                    }
                    rods.push_back(q);
                }
            }
        }
    } loom;

    bool laceHit(P o,P d,double from,double far,double pixel,civ::Found& h)const{if(netRoot<0)return false;for(int k=0;k<8;++k){civ::Found q;q.t=far;if(!net.trace(netRoot,o,d,from,q))return false;const P s=q.what->h;const double wide=2*std::min({s.x,s.y,s.z});if(wide>=solidFrom*pixel*q.t){h=q;return true;}from=q.t+wide+.01;if(from>=far)return false;}return false;}
    // the masts carry warning bands, 22 m of each: the ropeway passes between them. One rule for near rods and for those thinner than a pixel
    static P mastPaint(P e,double w){const double red=std::clamp(.5+4*std::sin(e.y*2*M_PI/44)/(1+w*.15),0.,1.),old_=std::clamp(.35+.8*n3(e.x,e.y,e.z,3.5,251)*std::clamp(1.2-w/3.,0.,1.),0.,1.);const P c=P{.60,.585,.55}*(1-red)+P{.44,.085,.045}*red;return c*(1-.35*old_)+P{.24,.215,.19}*(.35*old_);}
    int laceVeils(P o,P d,double from,double far,double pixel,FormVeil* out,int most)const{
        int m=0;const double dd=d.dot(d);
        for(size_t first=0;first<laces.size();first+=4){
            unsigned bits=loom.boxes[first/4].spans(o,d,from,far,pixel);
            for(;bits;bits&=bits-1){
                const size_t i=first+__builtin_ctz(bits);
                if(i>=laces.size())break;
                const auto& s=laces[i];
                double open=1,near=1e30,best=0,thick=0;P flat{0,1,0};
                for(size_t j=0;j<s.rod.size();j+=4){
                    const auto& row=loom.rods[loom.first[i]+j/4];Loom::Four share,at;
                    unsigned mask=row.sample(o,d,dd,from,far,pixel,share,at);
                    for(;mask;mask&=mask-1){
                        const unsigned k=__builtin_ctz(mask);
                        if(j+k>=s.rod.size())break;
                        const double fraction=share[k];
                        open*=1.-std::min(1.,fraction);near=std::min(near,double(at[k]));
                        if(fraction>best){
                            const auto& q=s.rod[j+k];best=fraction;thick=q.r;
                            const P e=q.b-q.a,n=d*-1.+e*(e.dot(d)/e.dot(e));
                            if(n.size()>1e-6)flat=n.unit();
                        }
                    }
                }
            if(1-open<.004)continue;FormVeil v{};v.t=near;v.share=1-open;v.flat=flat;if(thick>.2){v.colour=mastPaint(o+d*near,pixel*near);v.rough=.86;v.metal=0;}else{v.colour={.29,.285,.275};v.rough=.42;v.metal=.65;}
            if(m==most){if(v.t>=out[m-1].t)continue;--m;}int j=m++;for(;j>0&&out[j-1].t>v.t;--j)out[j]=out[j-1];out[j]=v;}
        }
        return m;}
    struct Yard {static constexpr int N=37,M=29;static constexpr double Cell=5;double x0,z0,lo_=1e9,hi_=-1e9;std::vector<float> h;
        double at(double x,double z)const{const double u=std::clamp((x-x0)/Cell,0.,N-1.001),v=std::clamp((z-z0)/Cell,0.,M-1.001);const int i=int(u),k=int(v);const double a=u-i,b=v-k;const auto q=[&](int e,int f){return double(h[size_t(k+f)*N+size_t(i+e)]);};return (q(0,0)*(1-a)+q(1,0)*a)*(1-b)+(q(0,1)*(1-a)+q(1,1)*a)*b;}
        bool hit(P o,P d,double from,double far,double& t)const{double a=from,b=far;const double c[3]={o.x,o.y,o.z},v[3]={d.x,d.y,d.z},l[3]={x0,lo_,z0},g[3]={x0+(N-1)*Cell,hi_,z0+(M-1)*Cell};for(int k=0;k<3;++k){if(std::abs(v[k])<1e-12){if(c[k]<l[k]||c[k]>g[k])return false;continue;}double x=(l[k]-c[k])/v[k],y=(g[k]-c[k])/v[k];if(x>y)std::swap(x,y);a=std::max(a,x);b=std::min(b,y);if(a>b)return false;}
            const auto gap=[&](double s){const P p=o+d*s;return p.y-at(p.x,p.z);};double s=a,was=a;if(gap(s)<0)return false;for(int n=0;n<200&&s<b;++n){was=s;s=std::min(b,s+std::clamp(gap(s)*.55,.6,60.));if(gap(s)<0){double p=was,q=s;for(int k=0;k<16;++k){const double m=(p+q)/2;(gap(m)<0?q:p)=m;}t=q;return true;}if(s>=b)break;}return false;}
        P normal(double x,double z)const{return P{-(at(x+2,z)-at(x-2,z))/4,1,-(at(x,z+2)-at(x,z-2))/4}.unit();}};
    std::vector<Yard> yards;std::vector<P> spots;std::vector<char> given;std::vector<P> slide;
    void yard(const moon::Site& s,P at){Yard y;y.x0=at.x-90;y.z0=at.z-70;y.h.resize(size_t(Yard::N)*Yard::M);const double ca=std::cos(spin),sa=std::sin(spin);for(int k=0;k<Yard::M;++k){double g=1e300;for(int i=0;i<Yard::N;++i){const double x=y.x0+i*Yard::Cell,z=y.z0+k*Yard::Cell;g=s.foot(x*ca+z*sa,z*ca-x*sa,g);const double rim=std::min({i,k,Yard::N-1-i,Yard::M-1-k})/3.,v=g+.6-2.4*(1-std::min(1.,rim));y.h[size_t(k)*Yard::N+size_t(i)]=float(v);y.lo_=std::min(y.lo_,v-.1);y.hi_=std::max(y.hi_,v+.1);}}yards.push_back(std::move(y));}
    bool yardHit(P o,P d,double from,double far,double pixel,FormHit& out)const{const Yard* best=nullptr;double t=far;for(const Yard& y:yards){double q;if(y.hit(o,d,from,t,q)){t=q;best=&y;}}if(!best)return false;const P e=o+d*t;const double w=std::max(1e-4,t*pixel);const auto see=[&](double a){return std::clamp(a/(3*w)-.6,0.,1.);};
        P n=best->normal(e.x,e.z);out=FormHit{};out.t=t;out.flat=n;P m=n;for(double a:{4.,1.1,.3})if(const double v=see(a*.7);v>0)m=m+P{n3(e.x,e.y,e.z,a,95),0,n3(e.x+300,e.y,e.z,a,95)}*(.16*v);out.normal=m.unit();if(out.normal.dot(d)>-.02)out.normal=(out.normal-d*(out.normal.dot(d)+.02)).unit();
        P c=P{.30,.275,.24}*(1+.16*see(12)*n3(e.x,0,e.z,15,91)+.12*see(2)*n3(e.x,0,e.z,2.2,92)+.14*see(.2)*n3(e.x,e.y,e.z,.21,93));for(int k=0;k<3;++k){const double way=e.z+9*std::sin(e.x*.021+k*2.1)-best->z0-32-34*k,g=std::abs(std::abs(way)-1.1);c=c*(1-.30*see(.5)*std::exp(-g*g/.09));}      // wheel ruts of three tracks
        out.colour={std::clamp(c.x,.02,.8),std::clamp(c.y,.02,.8),std::clamp(c.z,.02,.8)};out.rough=.96;out.metal=0;return true;}
    double crest(double x)const{double best=-1e9,at=0;for(double z=-700;z<=700;z+=20){const double y=land(x,z);if(y>best){best=y;at=z;}}return at;}
    double line(double x,double y)const{for(double z=crest(x);z<4400;z+=8)if(land(x,z)<=y)return z;return 1e9;}      // where the slope passes the height y
    // ---- what ground is taken: 10 m squares
    struct Taken {static constexpr int W=480,H=570;std::vector<char> q=std::vector<char>(size_t(W)*H,0);
        char* at(double x,double z){const int i=int((x+2400)/10),k=int((z+1000)/10);return i<0||k<0||i>=W||k>=H?nullptr:&q[size_t(k)*W+size_t(i)];}
        bool claim(P o,double yaw,double x0,double x1,double z0,double z1,bool ask){const double c=std::cos(yaw),s=std::sin(yaw);for(int pass=ask?0:1;pass<2;++pass)for(double x=x0;;x+=6){x=std::min(x,x1);for(double z=z0;;z+=6){z=std::min(z,z1);char* k=at(o.x+x*c+z*s,o.z+z*c-x*s);if(pass)  {if(k)*k=1;}else if(!k||*k)return false;if(z>=z1)break;}if(x>=x1)break;}return true;}
    } taken;
    P fall(double x,double z)const{return {-(land(x+15,z)-land(x-15,z))/30,0,-(land(x,z+15)-land(x,z-15))/30};}      // down the slope; its length is the steepness
    struct Stand {P c;double dx,dz,half,wide,slope;};std::vector<Stand> stands;void stand(P p,P q,double wide,double up){const double L=std::hypot(q.x-p.x,q.z-p.z);if(L<.8)return;stands.push_back({(p+q)*.5+P{0,up,0},(q.x-p.x)/L,(q.z-p.z)/L,L/2,wide,(q.y-p.y)/L});}
    static void slab(Build& b,P p,P q,double half,double thick,int mat){P w=q-p;const double L=w.size();if(L<.1)return;w=w*(1/L);const P u=P{0,1,0}.cross(w).unit(),v=w.cross(u);Solid& s=b.put(civ::Box,(p+q)*.5-v*(thick/2),{half,thick/2,L/2+.25},mat);s.u=u;s.v=v;s.w=w;}
    // A way for feet from p to q: flat boards, or steps on them where it is steeper than a ramp may be
    void walk(Build& b,P p,P q,double half){const bool stairs=std::abs(q.y-p.y)>seat::Ramp*std::hypot(q.x-p.x,q.z-p.z);slab(b,p-P{0,stairs?.11:0.,0},q-P{0,stairs?.11:0.,0},half,half>1?2.4:1.,Deck);if(stairs)seat::steps({p.x,p.y,p.z},{q.x,q.y,q.z},[&](seat::At u,seat::At v){const double L=std::hypot(v.x-u.x,v.z-u.z);if(L<.02)return;Solid& s=tread.put(civ::Box,{(u.x+v.x)/2,u.y-.12,(u.z+v.z)/2},{half,.12,L/2},Trim);s.w={(v.x-u.x)/L,0,(v.z-u.z)/L};s.v={0,1,0};s.u=s.v.cross(s.w);});stand(p,q,half-.2,0);}
    // ---- parts. A cell: one vault of 6 x 4.2 m seen from its open end; front at z = 0, the room behind it
    int cell[9];int posts[4][3]{};int crate=-1,cart=-1,digger=-1;std::vector<int> low,mid,high,drum,hall;std::vector<double> lowW,midW,hallW;
    static void barrel(Build& b,double x,double y,double z,double half,double rise,double deep,int mat,double turn_=0,double thick=0){Solid& s=b.put(civ::Arch,{x,y+rise/2,z},{half,rise/2,deep},mat,turn_);const double in=thick>0?1-thick/half:.004,iny=thick>0?2*(rise-thick)/rise:.004;const double v[8]={0,-1,in,iny,0,-1,1,2};std::copy(v,v+8,s.s);}
    void cells(){
        for(int v=0;v<9;++v){Build b;const double w=Bay/2;b.box(-w,-w+.55,0,1.75,-1.7,0,Wall);b.box(w-.55,w,0,1.75,-1.7,0,Wall);b.arch(0,-.85,1.75,Storey,w,.85,w-.55,2.05,civ::Kit::Round,Wall);
            const auto glass=[&](double z){b.box(-w+.4,w-.4,.1,3.9,z-.3,z,Front);for(double x:{-1.2,0.,1.2})b.box(x-.045,x+.045,.1,3.85,z,z+.09,Metal);b.box(-w+.5,w-.5,2.35,2.45,z,z+.09,Metal);b.box(-w+.5,w-.5,.0,.75,z,z+.16,Trim);};
            if(v==0)glass(-1.3);
            else if(v==1){glass(-1.5);b.box(-w+.5,w-.5,-.05,.16,-1.6,.75,Trim);b.box(-w+.5,w-.5,1.05,1.13,.66,.74,Metal);for(double x=-w+.6;x<w-.5;x+=.42)b.box(x-.018,x+.018,.16,1.05,.68,.72,Metal);}
            else if(v==2){b.box(-w+.4,w-.4,0,3.95,-.9,-.45,Trim);b.box(-.95,.95,1.0,2.6,-.5,-.36,Metal);b.box(-.75,.75,1.2,2.4,-.42,-.33,Front);}
            else if(v==3){b.box(-w+.4,w-.4,0,3.95,-1.4,-1.,Wall);b.box(-1.85,1.85,.55,3.2,-1.,1.25,Front);b.box(-2.,2.,.2,.6,-1.,1.42,Trim);b.box(-2.05,2.05,3.2,3.5,-1.,1.5,Paint);for(double x:{-1.88,-.62,.62,1.88})b.box(x-.05,x+.05,.6,3.2,1.22,1.33,Metal);for(int e:{-1,1})b.loft(-.6,.22,{e*1.3,-.2,.12,.12,.02},{e*1.3,.55,.12,.75,.02},Metal);}
            else if(v==4){b.box(-w+.4,w-.4,0,3.95,-.95,-.6,Trim);b.box(-w+.5,w-.5,.14,3.9,-.6,-.563,Slat);b.box(-w+.5,w-.5,.14,.26,-.6,-.53,Metal);b.box(-.35,.35,1.0,1.05,-.57,-.52,Metal);b.box(-w+.3,w-.3,-.02,.14,-.6,.3,Trim);}
            else if(v==5){b.box(-w+.4,w-.4,0,3.95,-1.2,-.8,Trim);Solid& q=b.put(civ::Cylinder,{0,1.4,-.62},{1.28,.2,1.28},Metal);q.v={0,0,1};q.u={1,0,0};q.w={0,-1,0};Solid& r=b.put(civ::Cylinder,{0,1.4,-.5},{1.05,.2,1.05},Paint);r.v={0,0,1};r.u={1,0,0};r.w={0,-1,0};b.box(-.3,.3,1.6,2.1,-.32,-.27,Metal);b.box(.55,.62,.9,1.7,-.32,-.22,Metal);b.box(-.35,.35,3.0,3.16,-.8,-.35,Metal);b.box(-.25,.25,2.94,3.0,-.72,-.42,Shine);b.box(-1.7,1.7,-.02,.2,-.8,.9,Trim);}
            else if(v==7){b.box(-w+.4,w-.4,0,3.95,-.8,-.28,Wall);Solid& q=b.put(civ::Cylinder,{.5,2.1,-.27},{.50,.02,.50},Front);q.v={0,0,1};q.u={1,0,0};q.w={0,-1,0};for(int i=0;i<16;++i){const double a=2*M_PI*(i+.5)/16;Solid& r=b.put(civ::Box,{.5+.53*std::cos(a),2.1+.53*std::sin(a),-.19},{.105,.118,.09},Metal);r.u={std::cos(a),std::sin(a),0};r.v={-std::sin(a),std::cos(a),0};r.w={0,0,1};if(i%2){Solid& k=b.put(civ::Box,{.5+.56*std::cos(a),2.1+.56*std::sin(a),-.09},{.022,.022,.018},Metal);k.u=r.u;k.v=r.v;k.w=r.w;}}}
            else if(v==8){b.box(-w+.4,w-.4,0,3.95,-.8,-.4,Wall);b.box(-1.5,1.5,1.35,2.35,-.42,-.36,Front);b.box(-.1,1.9,1.15,2.55,-.34,-.16,Metal);b.box(-2.1,2.1,2.6,2.75,-.4,-.1,Trim);b.box(-2.1,2.1,.95,1.1,-.4,-.1,Trim);}
            else{glass(-1.5);b.box(-w+.5,w-.5,.0,.18,-1.5,.0,Trim);b.rod({-1.9,.1,-.3},{-1.9,3.6,-.3},.11,Metal);b.rod({-1.6,.1,-.3},{-1.6,3.4,-.3},.07,Paint);b.box(.7,2.1,.2,1.3,-1.1,-.3,Metal);}
            cell[v]=f.add(b.take());}
        for(int hue=0;hue<4;++hue)for(int v=0;v<3;++v){const double H=v==0?3.3:v==1?4.6:6.6,r=v==2?.085:.06;const int m=hue==0?Shine:hue==1?Ember:hue==2?Frost:Front;Build b;b.drum(0,0,0,.3,.24,.24,Cast);b.rod({0,.2,0},{0,H,0},r,Metal);
            if(v==0){b.box(-.24,.24,H-.02,H+.10,-.24,.24,Metal);b.box(-.17,.17,H-.08,H-.02,-.17,.17,m);}
            else{const double out=v==1?.95:1.5;b.rod({0,H-.05,0},{0,H+.2,out},.04,Metal);b.box(-.17,.17,H+.06,H+.2,out-.35,out+.2,Metal);b.box(-.13,.13,H+.02,H+.06,out-.29,out+.15,m);if(v==2){b.rod({0,H-.05,0},{0,H+.2,-out},.04,Metal);b.box(-.17,.17,H+.06,H+.2,-out-.2,-out+.35,Metal);b.box(-.13,.13,H+.02,H+.06,-out-.15,-out+.29,m);}}
            posts[hue][v]=f.add(b.take());}
        {Build b;b.box(-1.2,1.2,.12,2.4,-3,3,Paint);for(int i=-2;i<=2;++i)b.box(-1.26,1.26,.1,2.45,1.35*i-.08,1.35*i+.08,Metal);b.box(1.6,3.4,.05,1.3,-1.4,.4,Metal);b.drum(2.5,2.2,.05,1.7,.75,.75,Paint);b.drum(2.7,3.8,.05,1.7,.75,.75,Metal);crate=f.add(b.take());}
        {Build b;for(int e:{-1,1})for(double z:{-1.7,1.7}){Solid& q=b.put(civ::Cylinder,{e*1.15,.62,z},{.62,.22,.62},Metal);q.v={1,0,0};q.u={0,1,0};q.w={0,0,1};}b.box(-1.0,1.0,.75,1.15,-2.6,2.6,Metal);b.loft(1.15,2.5,{0,-1.,1.05,1.5,.3},{0,-1.,1.3,1.75,.3},Paint);b.box(-.9,.9,1.15,1.3,.9,2.5,Trim);b.box(-.8,.8,1.3,2.9,.8,2.2,Front);b.box(-.95,.95,2.9,3.05,.7,2.4,Paint);cart=f.add(b.take());}
        // a loader on crawlers: cab with a pressure hull, arm over the front, its two work lamps
        {Build b;for(int e:{-1,1}){b.loft(.0,1.5,{e*2.1,0,.55,3.4,.5},{e*2.1,0,.55,2.9,.5},Metal);for(int i=-3;i<=3;++i)b.box(e*2.1-.62,e*2.1+.62,1.46,1.56,i*.85-.12,i*.85+.12,Metal);}b.box(-1.7,1.7,1.1,2.0,-2.6,2.4,Metal);b.loft(2.0,3.9,{0,-1.3,1.8,1.6,.3},{0,-1.3,1.5,1.2,.3},Paint);b.loft(2.0,4.4,{-.7,1.0,.95,1.1,.4},{-.7,.9,.7,.8,.4},Trim);b.box(-1.3,-.1,3.1,3.9,1.9,2.02,Front);
            b.rod({1.,2.4,.6},{1.,5.6,4.2},.28,Paint);b.rod({1.,5.6,4.2},{1.,2.2,7.0},.22,Paint);b.rod({1.,3.1,2.2},{1.,5.1,4.4},.13,Metal);b.loft(.5,2.3,{1.,7.3,1.1,.5,.2},{1.,7.0,1.3,1.0,.2},Metal);b.box(-1.5,.1,4.4,4.6,1.2,1.5,Metal);b.box(-1.4,0,4.33,4.4,1.22,1.48,Shine);b.box(.8,1.2,5.5,5.6,3.9,4.5,Metal);b.box(.85,1.15,5.43,5.5,3.95,4.45,Shine);digger=f.add(b.take());}
    }
    std::vector<int> bayUse[5],middle[5];std::vector<double> middleL[5];int pendant=-1,tug=-1,wagon=-1,rack=-1,racks[3]={-1,-1,-1},cloth[4];
    // Crops: leaves on ribs, stems and canes, each kind in three growths
    std::vector<int> crop[5];
    void crops(){Dice d(5519);const auto leaf=[](Build& b,P at,P to,double r){P w=to-at;const double L=w.size();if(L<.01)return;w=w*(1/L);const P side=(std::abs(w.y)>.95?P{1,0,0}:P{0,1,0}).cross(w).unit(),up=w.cross(side);Solid& s=b.put(civ::Cylinder,(at+to)*.5,{L/2,.004,r},Leaf);s.u=w;s.v=up;s.w=side;};
        for(int v=0;v<3;++v){
            {Build b;const int n=13+3*v;for(int i=0;i<n;++i){const double a=2.4*i,q=double(i)/n,out=.10+.24*(1-q),h=.12+.34*q;const P at{.03*std::cos(a),.05+.12*q,.03*std::sin(a)},mid{out*.6*std::cos(a),h,out*.6*std::sin(a)},end{out*1.5*std::cos(a),h-.05+.09*q,out*1.5*std::sin(a)};b.rod(at,mid,.007,Leaf);leaf(b,at+(mid-at)*.5,end,d.of(.05,.085));}crop[0].push_back(f.add(b.take()));}      // cabbage
            {Build b;b.rod({0,0,0},{.02,2.05,0},.011,Wood);for(int i=0;i<30+4*v;++i){const double y=.12+1.85*i/(30+4.*v),a=2.1*i+d.of(-.4,.4),r=d.of(.09,.17);const P at{.02*std::cos(a),y,.02*std::sin(a)},k{r*std::cos(a),y+d.of(-.03,.05),r*std::sin(a)};b.rod(at,k,.004,Leaf);leaf(b,k,k+P{.12*std::cos(a),-.05,.12*std::sin(a)},.045);}crop[1].push_back(f.add(b.take()));}      // beans on a cane
            {Build b;const double H=d.of(1.1,1.4);b.rod({0,0,0},{.03,H,.02},.035,Wood);for(int i=0;i<9;++i){const double a=2.4*i,y=H*(.55+.05*i),r=.75-.05*i;const P at{.02,y,.01},k{r*std::cos(a),y+.45,r*std::sin(a)};b.rod(at,k,.014,Wood);for(int j=0;j<9;++j){const double q=.35+.075*j,g=a+2.2*j;const P p=at+(k-at)*q;leaf(b,p,p+P{.13*std::cos(g),d.of(-.05,.09),.13*std::sin(g)},.034);}}crop[2].push_back(f.add(b.take()));}      // a dwarf fruit tree
            {Build b;for(int i=0;i<26;++i){const double a=2.4*i,r=.03+.17*std::sqrt(i/26.),h=d.of(.65,.95),l=d.of(.05,.2);const P at{r*std::cos(a),0,r*std::sin(a)},k{at.x+l*std::cos(a),h,at.z+l*std::sin(a)};b.rod(at,k,.0045,Leaf);if(i%2)b.rod(k,k+(k-at)*(.12/h),.011,Wood);if(i%3==0)leaf(b,at+(k-at)*.4,at+(k-at)*.4+P{.16*std::cos(a+1),.12,.16*std::sin(a+1)},.012);}crop[3].push_back(f.add(b.take()));}      // grain
            {Build b;for(int i=0;i<16;++i){const double a=2.4*i,r=.02+.15*std::sqrt(i/16.),h=d.of(.16,.34);const P at{r*std::cos(a)*.5,0,r*std::sin(a)*.5},k{r*std::cos(a)*1.3,h,r*std::sin(a)*1.3};b.rod(at,k,.004,Leaf);for(int j=0;j<3;++j)leaf(b,at+(k-at)*(.5+.2*j),at+(k-at)*(.5+.2*j)+P{.07*std::cos(a+2*j),.02,.07*std::sin(a+2*j)},.022);}crop[4].push_back(f.add(b.take()));}}}      // roots and herbs
    void plant_(Build& b,Dice& d,double x0,double x1,double y,double z0,double z1){static constexpr double gap[5]={.52,.42,1.5,.34,.33};int last=-1;for(double x=x0;x<x1-.3;){int k=int(d.of(0,4.99));if(k==last)k=(k+1)%5;last=k;const double e=std::min(x1,x+d.of(1.6,3.2));for(double q=x+gap[k]/2;q<e-.05;q+=gap[k])for(double z=z0+gap[k]/2;z<z1-.1;z+=gap[k]){if(d.odds(.07))continue;const double s=d.of(.78,1.18);b.place(crop[k][size_t(d.of(0,2.99))],{q+d.of(-.06,.06),y-.01,z+d.of(-.06,.06)},d.of(0,6.28),s,s*d.of(.85,1.1),s,unsigned(d.of(0,1)*1e6));}x=e+.12;}}
    void uses(){crops();Dice d(90210);
        const auto hang=[](Build& b,double x,double y,double z,double half){b.box(x-half-.05,x+half+.05,y,y+.1,z-.11,z+.11,Metal);b.box(x-half,x+half,y-.04,y,z-.08,z+.08,Ember);};
        const auto table=[](Build& b,double x,double z,double y0){b.drum(x,z,y0,y0+.70,.05,.05,Metal);b.drum(x,z,y0+.70,y0+.75,.42,.42,Wood);for(int i=0;i<3;++i){const double a=2.1*i+x;b.drum(x+.72*std::cos(a),z+.72*std::sin(a),y0,y0+.45,.17,.17,i%2?Gloss:Cloth);}};
        for(int v=0;v<4;++v){
            {Build b;b.box(-2.55,2.55,0,.92,.95,1.35,Gloss);b.box(-2.65,2.65,.92,1.,.85,1.5,Wood);for(double y:{.95,1.5,2.05})b.box(-2.5,2.5,y,y+.04,.04,.42,Metal);for(double x:{-2.5,0.,2.5})b.box(x-.03,x+.03,0,2.5,.04,.42,Metal);
                for(double y:{.99,1.54,2.09})for(double x=-2.4;x<2.3;x+=d.of(.22,.6)){if(d.odds(.25))continue;const double w=d.of(.09,.2),h=d.of(.14,.40);if(d.odds(.4))b.drum(x,.23,y,y+h,w*.7,w*.7,d.odds(.5)?Cloth:Gloss);else b.box(x-w,x+w,y,y+h,.08,.38,d.odds(.5)?Cloth:Gloss);}
                for(double x=-2.3;x<2.2;x+=d.of(.4,.9))b.box(x-.15,x+.15,1.,1.+d.of(.08,.26),1.,1.35,d.odds(.6)?Cloth:Wood);
                slab(b,{0,3.25,.15},{0,2.65,d.of(1.7,2.2)},2.75,.05,Cloth);const double w=d.of(1.3,2.4),x=d.of(-.4,.4);b.box(x-w,x+w,3.5,4.4,.2,.32,Gloss);b.box(x-w-.06,x+w+.06,3.44,3.5,.16,.36,Metal);b.box(x-w-.06,x+w+.06,4.4,4.46,.16,.36,Metal);hang(b,-1.2,2.5,.75,.28);hang(b,1.3,2.5,.75,.28);bayUse[0].push_back(f.add(b.take()));}
            {Build b;b.box(-2.6,2.6,.82,.92,.1,.95,Wood);for(double x:{-2.5,-.8,.9,2.5})b.box(x-.05,x+.05,0,.82,.15,.9,Metal);b.box(-2.6,2.6,1.3,2.7,.03,.09,Wood);for(double x=-2.4;x<2.4;x+=d.of(.18,.42)){const double y=d.of(2.0,2.55),l=d.of(.25,.65);b.rod({x,y,.14},{x,y-l,.14},.018,Metal);b.box(x-.05,x+.05,y-l-.09,y-l,.11,.17,d.odds(.4)?Gloss:Metal);}
                b.drum(-1.6,.5,.92,1.25,.2,.2,Metal);b.box(.3,.9,.92,1.35,.3,.75,Gloss);b.rod({.6,1.35,.5},{.6,1.8,.5},.05,Metal);b.box(1.5,2.3,0,.6,1.15,1.8,Metal);b.drum(-2.1,1.5,0,.9,.28,.28,Gloss);for(int i=0;i<3;++i)b.rod({d.of(-1.,1.),.03,1.25+.1*i},{d.of(1.,2.4),.03,1.3+.1*i},.035,Metal);hang(b,d.of(-.8,.8),2.75,.6,.6);bayUse[1].push_back(f.add(b.take()));}
            {Build b;b.box(-2.65,2.65,0,3.5,.05,.2,Gloss);for(int i=0;i<14;++i)b.box(-2.6,2.6,.1+.24*i,.16+.24*i,.2,.24,Metal);b.box(-2.75,2.75,3.5,3.9,.0,.42,Metal);for(int e:{-1,1})b.box(e*2.7-.08,e*2.7+.08,0,3.5,.0,.32,Metal);if(v%2)b.box(-1.9,-.6,0,.75,.35,1.3,Wood);bayUse[2].push_back(f.add(b.take()));}
            {Build b;b.box(-2.75,2.75,0,.16,.05,2.3,Wood);table(b,-1.45,1.3,.16);table(b,1.35,1.2,.16);b.box(-2.5,2.5,.6,.68,.05,.45,Cloth);b.box(-2.5,2.5,.16,.6,.05,.4,Wood);for(double x=-2.5;x<2.4;x+=.62)if(d.odds(.8))b.box(x,x+.54,d.of(2.1,2.5),3.6,2.24,2.27,Cloth);b.rod({-2.75,3.62,2.25},{2.75,3.62,2.25},.03,Metal);for(int e:{-1,1})b.box(e*2.7-.05,e*2.7+.05,.16,3.66,2.2,2.3,Metal);b.box(-.35,.35,.68,1.25,.1,.4,Metal);b.drum(0,.25,1.25,1.5,.16,.16,Gloss);hang(b,-1.4,2.3,1.3,.2);hang(b,1.35,2.45,1.2,.2);bayUse[3].push_back(f.add(b.take()));}
            {Build b;for(int i=0;i<6;++i){const double x=-2.4+.42*i+d.of(0,.1),r=d.of(.05,.14);b.rod({x,0,.25},{x,7.4,.25},r,i%3==1?Gloss:Metal);b.drum(x,.25,1.1+.2*(i%2),1.16+.2*(i%2),r+.06,r+.06,Metal);}Solid& q=b.put(civ::Cylinder,{-1.5,1.35,.55},{.24,.03,.24},Gloss);q.v={0,0,1};q.u={1,0,0};q.w={0,-1,0};b.box(.7,2.4,.2,2.1,.05,.6,Gloss);b.box(.85,1.5,1.2,1.8,.6,.63,Metal);b.box(1.7,2.2,.4,1.9,.6,.63,Metal);bayUse[4].push_back(f.add(b.take()));}
            // middle row, z from -1.8 to 1.8
            {Build b;b.box(-1.9,1.9,0,.16,-1.5,1.5,Wood);for(int e:{-1,1}){b.box(-1.8,1.8,.16,1.0,e*1.4-.06,e*1.4+.06,Gloss);b.box(-1.9,1.9,1.,1.07,e*1.4-.25,e*1.4+.25,Wood);for(double x=-1.6;x<1.5;x+=d.of(.35,.8))b.box(x-.13,x+.13,1.07,1.07+d.of(.1,.32),e*1.4-.16,e*1.4+.14,d.odds(.6)?Cloth:Gloss);for(int g:{-1,1})b.box(g*1.8-.05,g*1.8+.05,.16,2.7,e*1.4-.05,e*1.4+.05,Metal);slab(b,{0,3.15,0},{0,2.65,e*2.2},2.15,.05,Cloth);}b.box(-1.0,1.0,2.3,2.52,-.25,.25,Metal);b.box(-1.5,1.5,3.15,3.85,-.06,.06,Gloss);hang(b,0,2.55,.8,.35);hang(b,0,2.55,-.8,.35);middle[0].push_back(f.add(b.take()));middleL[0].push_back(4.4);}
            {Build b;const double h=d.of(2.2,3.6);b.box(-h,h,.44,.50,-.62,-.14,Wood);b.box(-h,h,.44,.50,.14,.62,Wood);b.box(-h,h,.5,1.02,-.05,.05,Wood);for(double x=-h+.3;x<=h-.2;x+=(2*h-.6)/2)b.box(x-.06,x+.06,0,.46,-.6,.6,Cast);b.drum(h+.6,0,0,.8,.26,.26,Gloss);middle[1].push_back(f.add(b.take()));middleL[1].push_back(2*h+2);}
            {Build b;const double h=d.of(3,5.5);for(double x=-h+.5;x<=h-.4;x+=(2*h-1)/2){b.box(x-.08,x+.08,0,1.9,-.9,-.74,Metal);b.box(x-.08,x+.08,0,1.9,.74,.9,Metal);for(double y:{.6,1.8})b.box(x-.06,x+.06,y-.1,y,-.9,.9,Metal);}for(double y:{.6,1.8})for(int i=0;i<4;++i){const double r=d.of(.08,.17);b.rod({-h,y+r,-.6+.4*i},{h,y+r,-.6+.4*i},r,(i+v)%3?Metal:Gloss);}for(int i=0;i<4;++i)for(int e:{-1,1})for(int k:{0,1}){const double r=.12,z=-.6+.4*i,y=(k?1.8:.6)+r,x=e*(h+.04+.34*k);b.rod({e*h,y,z},{x,y,z},r,(i+v)%3?Metal:Gloss);b.rod({x,y+r*.7,z},{x,0,z},r,(i+v)%3?Metal:Gloss);b.drum(x,z,0,.05,.2,.2,Metal);}
                Solid& wheel=b.put(civ::Cylinder,{h*.4,2.25,.0},{.19,.02,.19},Gloss);(void)wheel;b.rod({h*.4,1.9,0},{h*.4,2.25,0},.025,Metal);middle[2].push_back(f.add(b.take()));middleL[2].push_back(2*h+1.6);}
            {Build b;const double h=3.4;for(int e:{-1,1})b.box(-h-6,h+6,.0,.05,e*.6-.04,e*.6+.04,Metal);for(double x:{-2.3,2.3})for(int e:{-1,1}){Solid& q=b.put(civ::Cylinder,{x,.33,e*.62},{.32,.07,.32},Metal);q.v={0,0,1};q.u={1,0,0};q.w={0,-1,0};}b.box(-h,h,.4,.62,-1.05,1.05,Metal);b.box(-h+.04,h-.04,.62,.66,-1.0,1.0,Wood);
                for(int e:{-1,1}){for(int g:{-1,1}){const double x0=g>0?.68:-h,x1=g>0?h:-.68;b.box(x0,x1,.30,1.38,e*1.02-.035,e*1.02+.035,Gloss);b.box(x0,x1,1.38,1.43,e*1.0-.07,e*1.0+.07,Wood);b.box(x0,x1,.98,1.03,e*1.06-.015,e*1.06+.015,Metal);for(double x:{.68,2.04,3.36})b.box(g*x-.04,g*x+.04,.62,2.86,e*1.0-.04,e*1.0+.04,Gloss);b.box(g*.98-.30,g*.98+.30,.70,2.70,e*.93-.012,e*.93+.012,Metal);b.box(g*.98-.05,g*.98+.05,1.5,1.56,e*.90-.03,e*.90+.03,Wood);
                        b.rod({g*.55,.66,e*.42},{g*.55,2.84,e*.42},.022,Metal);for(double x:{1.55,2.35}){b.box(g*x-.21,g*x+.21,1.06,1.11,e*.36,e*.94,Wood);b.box(g*x-.03,g*x+.03,.66,1.06,e*.60,e*.68,Metal);b.box(g*(x+.21)-.02,g*(x+.21)+.02,1.15,1.62,e*.36,e*.94,Wood);b.rod({g*(x+.21),1.66,e*.36},{g*(x+.21),1.66,e*.94},.018,Metal);}}
                    b.box(-.62,.62,.24,.30,std::min(e*1.03,e*1.30),std::max(e*1.03,e*1.30),Metal);b.box(-h,h,2.80,2.86,e*1.0-.05,e*1.0+.05,Metal);}
                for(int g:{-1,1}){b.box(g*h-.04,g*h+.04,.30,1.46,-1.02,1.02,Gloss);b.box(g*h-.03,g*h+.03,1.46,2.86,-.03,.03,Metal);b.box(g*(h+.08)-.05,g*(h+.08)+.05,.46,.58,-.9,.9,Metal);b.box(g*(h+.06)-.03,g*(h+.06)+.03,1.02,1.16,-.62,-.42,Ember);b.box(g*(h+.06)-.03,g*(h+.06)+.03,1.02,1.16,.42,.62,Ember);b.box(g*(h+.02)-.03,g*(h+.02)+.03,2.56,2.80,-.62,.62,Paint);}
                b.box(h-.42,h-.06,.66,1.46,-.55,.55,Metal);b.box(h-.46,h-.06,1.46,1.50,-.6,.6,Wood);b.rod({h-.34,1.50,-.3},{h-.46,1.78,-.3},.016,Metal);b.drum(h-.28,.25,1.50,1.56,.10,.10,Paint);b.loft(2.86,3.10,{0,0,h+.12,1.12,.4},{0,0,h-.35,.72,.4},Gloss);b.box(-1.3,-.5,3.10,3.24,-.3,.3,Metal);
                for(double x:{-2.3,0.,2.3}){b.box(x-.42,x+.42,2.80,2.86,-.09,.09,Metal);b.box(x-.36,x+.36,2.77,2.80,-.06,.06,Ember);}
                middle[3].push_back(f.add(b.take()));middleL[3].push_back(8.4);}
            {Build b;const double h=d.of(1.6,2.6);for(double x=-h;x<h;x+=1.5)for(int e:{0,1}){const double z0=e?.08:-1.1,z1=e?1.1:-.08,kind=d.of(0,1);
                if(kind<.42){const double y=d.odds(.5)?1.05:.6;b.box(x,x+1.25,.08,y,z0,z1,Wood);for(double q:{x+.12,x+1.13}){b.box(q-.07,q+.07,.0,y+.025,z0-.025,z1+.025,Wood);}}
                else if(kind<.70){const double y=d.odds(.5)?.95:.55;b.box(x,x+1.2,.05,y,z0,z1,Case);b.box(x-.015,x+1.215,y-.12,y-.09,z0-.015,z1+.015,Metal);for(double q:{x+.3,x+.9})b.box(q-.03,q+.03,y-.2,y-.02,e?z1:z0-.03,e?z1+.03:z0,Metal);}
                else if(kind<.86)for(double q:{x+.3,x+.92})for(double z:{z0+.27,z1-.27}){b.drum(q,z,0,.88,.25,.25,Case);b.ring(q,z,.42,.46,.262,.262,.03,Metal);}
                else for(int k=0;k<3;++k)b.loft(.24*k,.24*k+.25,{x+.6+.05*(k%2),(z0+z1)/2,.55-.06*k,.44-.05*k,.16},{x+.62,(z0+z1)/2+.03,.50-.06*k,.38-.05*k,.18},Cloth);}
                b.drum(h+.8,.62,0,.88,.25,.25,Case);middle[4].push_back(f.add(b.take()));middleL[4].push_back(2*h+2.4);}
            {Build b;const double w=d.of(.45,.8),l=d.of(1.6,3.2);b.rod({-w-.1,0,0},{w+.1,0,0},.03,Metal);const int n=std::max(5,int(2*w/.13));for(int i=0;i<n;++i){const double turn=(.42+.22*std::sin(1.7*i+v))*(i%2?1:-1),hw=w/n/std::cos(turn)+.004;b.at={-w+(i+.5)*2*w/n,0,0};b.yaw=turn;b.box(-hw,hw,-l+.05*std::sin(.9*i+2*v)-.03*std::sin(2.3*i),-.02,-.010,.010,Cloth);}b.at={0,0,0};b.yaw=0;cloth[v]=f.add(b.take());}}
        {Build b;b.rod({0,.25,0},{0,5.9,0},.012,Metal);b.loft(0.,.26,{0,0,.34,.34,.2},{0,0,.09,.09,.08},Paint);b.box(-.17,.17,-.03,.0,-.17,.17,Ember);pendant=f.add(b.take());}
        {Build b;for(double x:{-1.2,1.2})for(int e:{-1,1}){const auto disc=[&](double z,double r_,double half,int m){Solid& q=b.put(civ::Cylinder,{x,.36,z},{r_,half,r_},m);q.v={0,0,1};q.u={1,0,0};q.w={0,-1,0};};disc(e*.80,.36,.055,Iron);disc(e*.735,.395,.013,Iron);disc(e*.86,.10,.05,Iron);for(int s=0;s<5;++s){const double a=2*M_PI*s/5+.7*x;Solid& k=b.put(civ::Box,{x+.20*std::cos(a),.36+.20*std::sin(a),e*.86},{.115,.028,.018},Iron);k.u={std::cos(a),std::sin(a),0};k.v={-std::sin(a),std::cos(a),0};k.w={0,0,1};}}for(int e:{-1,1}){b.box(-1.98,1.98,.52,.70,e*.70-.012,e*.70+.012,Iron);b.box(-1.98,1.98,.70,.72,e*.70-.05,e*.70+.05,Iron);b.box(-1.98,1.98,.50,.52,e*.70-.05,e*.70+.05,Iron);for(int i=0;i<9;++i){const double x=-1.76+.44*i;b.box(x-.012,x+.012,.52,.70,e*.70-.045,e*.70+.045,Iron);}
                b.box(e*2.0-.014,e*2.0+.014,.51,.71,-.78,.78,Iron);b.box(e*1.96-.05,e*1.96+.05,.71,.725,-.78,.78,Iron);for(int i=0;i<7;++i)for(double y:{.545,.675})b.box(e*2.02-.010,e*2.02+.010,y-.013,y+.013,-.70+.2333*i-.013,-.70+.2333*i+.013,Iron);}for(double x:{-1.55,-.75,.0,.75,1.55})b.box(x-.035,x+.035,.53,.69,-.69,.69,Iron);b.loft(.72,1.9,{0,0,1.5,.75,.1},{0,0,2.0,1.15,.1},OreCar);for(double x:{-1.2,0.,1.2})b.box(x-.06,x+.06,.8,1.95,-1.18,1.18,Iron);for(int e:{-1,1}){b.box(-2.05,2.05,1.86,1.95,e*1.14-.045,e*1.14+.045,Iron);b.box(e*1.99-.045,e*1.99+.045,1.86,1.95,-1.1,1.1,Iron);for(double x:{-1.2,1.2}){b.loft(.27,.46,{x,e*.93,.115,.065,.02},{x,e*.93,.085,.055,.02},Iron);{Solid& q=b.put(civ::Cylinder,{x,.36,e*1.00},{.062,.012,.062},Iron);q.v={0,0,1};q.u={1,0,0};q.w={0,-1,0};}for(int g:{-1,1}){b.box(x+g*.135-.014,x+g*.135+.014,.26,.62,e*.93-.05,e*.93+.05,Iron);b.rod({x+g*.40,.53,e*.93},{x+g*.43,.66,e*.93},.016,Iron);b.rod({x+g*.045,.45,e*.985},{x+g*.045,.60,e*.985},.010,Iron);for(int k:{-1,1})b.box(x+g*.075-.010,x+g*.075+.010,.36+k*.06-.010,.36+k*.06+.010,e*.985,e*1.008,Iron);}for(int l=0;l<5;++l){const double q=.41-.075*l;b.box(x-q,x+q,.525-.017*l,.539-.017*l,e*.93-.035,e*.93+.035,Iron);}b.box(x-.05,x+.05,.445,.55,e*.93-.045,e*.93+.045,Iron);}for(int g:{-1,1}){b.rod({g*2.0,.62,e*.55},{g*2.22,.62,e*.55},.05,Iron);for(int l=0;l<3;++l){const double q0=l==0?2.05:l==1?2.215:2.235,q1=l==0?.085:l==1?.095:.125,q2=l==0?.035:l==1?.012:.014;Solid& q=b.put(civ::Cylinder,{g*q0,.62,e*.55},{q1,q2,q1},Iron);q.v={double(g),0,0};q.u={0,1,0};q.w=q.u.cross(q.v);}}}b.loft(1.7,2.35,{.1,0,1.85,1.02,.3},{.2,0,.7,.35,.2},Spoil);b.box(-2.35,2.35,.52,.62,-.08,.08,Iron);for(int e:{-1,1}){b.rod({e*2.12,1.09,-.56},{e*2.12,1.09,.56},.021,Iron);for(int g:{-1,1}){b.box(e*2.12-.035,e*2.12+.035,1.055,1.125,g*.54-.02,g*.54+.02,Iron);b.rod({e*2.05,.62,g*.46},{e*2.12,1.09,g*.46},.022,Iron);b.rod({e*2.0,.70,g*.46},{e*2.0,.70,g*.74},.018,Iron);b.box(e*2.0-.03,e*2.0+.07,.52,.72,g*.46-.07,g*.46+.07,Iron);for(int k:{-1,1})b.box(e*2.07-.012,e*2.07+.012,.62+k*.06-.013,.62+k*.06+.013,g*.46-.055,g*.46-.03,Iron);}b.rod({e*2.30,.57,0},{e*2.44,.55,0},.026,Iron);b.rod({e*2.44,.55,0},{e*2.46,.62,0},.020,Iron);for(int g:{-1,1})b.rod({e*2.36,.55,g*.035},{e*2.38,.30,g*.035},.011,Iron);b.rod({e*2.38,.30,-.04},{e*2.38,.30,.04},.012,Iron);}wagon=f.add(b.take());}
        {Build b;b.box(-1.35,1.35,.30,.45,-.62,.62,Iron);for(int e:{-1,1}){b.rod({1.35,.38,e*.42},{1.52,.38,e*.42},.022,Iron);b.rod({1.52,.38,e*.42},{1.52,.74,e*.42},.022,Iron);}for(double y:{.38,.74})b.rod({1.52,y,-.56},{1.52,y,.56},.026,Iron);{Solid& q=b.put(civ::Cylinder,{-.86,.74,.28},{.15,.20,.15},Cast);q.v={0,0,1};q.u={1,0,0};q.w={0,-1,0};for(int g:{-1,1}){Solid& k=b.put(civ::Cylinder,{-.86,.74,.28+g*.21},{.22,.012,.22},Paint);k.v={0,0,1};k.u={1,0,0};k.w={0,-1,0};}}for(double x:{-.88,.88})for(int e:{-1,1}){Solid& q=b.put(civ::Cylinder,{x,.34,e*.74},{.34,.11,.34},Cast);q.v={0,0,1};q.u={1,0,0};q.w={0,-1,0};Solid& r=b.put(civ::Cylinder,{x,.34,e*.76},{.17,.11,.17},Metal);r.v={0,0,1};r.u={1,0,0};r.w={0,-1,0};b.box(x-.40,x+.40,.70,.74,e*.74-.13,e*.74+.13,Paint);}      // an open work car: motor in front, driver on a seat with two levers, load behind
            b.loft(.45,1.08,{1.03,0,.32,.52,.08},{.98,0,.26,.46,.08},OreCar);for(int i=0;i<5;++i)b.box(1.30,1.36,.56+.09*i,.60+.09*i,-.36,.36,Metal);b.box(-.20,.22,.45,.86,-.20,.20,Metal);b.box(-.24,.24,.86,.93,-.24,.24,Cloth);for(int e:{-1,1}){b.rod({.45,.45,e*.25},{.45,1.38,e*.25},.019,Metal);b.rod({-.52,.45,e*.33},{-.52,2.42,e*.55},.028,Paint);b.rod({.66,.45,e*.55},{.60,2.42,e*.55},.028,Paint);b.rod({-.52,2.42,e*.55},{.60,2.42,e*.55},.028,Paint);b.rod({-.52,1.30,e*.45},{.63,1.05,e*.56},.018,Metal);}for(double x:{-.52,.60})b.rod({x,2.42,-.55},{x,2.42,.55},.028,Paint);b.box(-.56,.64,2.44,2.465,-.58,.58,Metal);
            b.box(-1.34,-.62,.45,.50,-.60,.60,Iron);for(int e:{-1,1})b.box(-1.34,-.62,.50,.78,e*.585-.015,e*.585+.015,Paint);b.box(-1.35,-1.32,.50,.78,-.60,.60,Paint);b.box(-1.24,-.82,.50,.92,-.44,-.04,Case);b.drum(-1.17,.34,.50,1.02,.11,.11,Metal);b.box(-1.44,-1.35,.34,.42,-.07,.07,Metal);tug=f.add(b.take());}
        {for(int i=0;i<9;++i){d.of(0,1);d.odds(.5);}for(int v=0;v<3;++v){Dice g(8800+v);Build b;b.box(-1.9,1.9,0,.1,-.5,.5,Metal);for(double x:{-1.85,1.85})b.box(x-.05,x+.05,0,2.1,-.05,.05,Metal);b.box(-1.9,1.9,1.95,2.05,-.05,.05,Metal);b.box(-1.9,1.9,1.1,1.16,-.05,.05,Metal);for(double x=-1.65+g.of(0,.2);x<1.7;x+=g.of(.13,.31)){const double k=g.of(0,1),l=g.of(1.05,1.55),z=.10+g.of(0,.05),lean=g.of(-.06,.06);if(k<.10)continue;      // an empty hook
                b.rod({x-.02,1.99,.05},{x-.02,1.99,z+.05},.009,Metal);b.rod({x-.02,1.99,z+.05},{x-.02,2.03,z+.06},.009,Metal);if(k<.80){const double y=1.98-l,xe=x+lean,zz=z+.05;const int m=g.odds(.6)?Wood:Trim;const double th=g.of(.020,.027);b.rod({x,1.98,z},{x+lean*.5,1.98-l*.5,z+.03},th,m);b.rod({x+lean*.5,1.98-l*.5,z+.03},{xe,y,zz},th*1.08,m);
                    if(k<.33){const double w=g.of(.12,.165),h=g.of(.29,.40);const bool square=g.odds(.45);b.rod({xe,y+.14,zz},{xe,y-.04,zz+.01},.030,Metal);b.loft(y-h,y,{xe,zz+.035,square?w:w*.45,.010,.01},{xe,zz+.01,w,.030,.02},g.odds(.3)?Paint:Metal);for(int e:{-1,1})b.rod({x,1.90,z},{x+e*.055,1.98,z},.013,m);b.rod({x-.065,1.98,z},{x+.065,1.98,z},.016,m);}      // shovel, pointed or square, grip like a D
                    else if(k<.45){const double w=g.of(.085,.125),h=g.of(.065,.09);b.loft(y-h,y+h,{xe-w,zz,.055,h*.8,.02},{xe-w,zz,.055,h*.8,.02},Metal);b.box(xe-w,xe+w,y-h*.75,y+h*.75,zz-h*.7,zz+h*.7,Metal);b.loft(y-h,y+h,{xe+w,zz,.055,h*.8,.02},{xe+w,zz,.055,h*.8,.02},Metal);}      // sledge
                    else if(k<.57){const double w=g.of(.24,.33);b.box(xe-.05,xe+.05,y-.05,y+.05,zz-.035,zz+.035,Metal);for(int e:{-1,1}){b.rod({xe+e*.04,y,zz},{xe+e*w*.6,y-.035,zz},.024,Metal);b.rod({xe+e*w*.6,y-.035,zz},{xe+e*w,y-.12,zz},.015,Metal);}}      // pick
                    else if(k<.65){b.rod({xe,y+.10,zz},{xe,y-.10,zz},.026,Metal);b.rod({xe,y-.10,zz},{xe+.07,y-.20,zz+.03},.022,Metal);b.box(xe+.04,xe+.11,y-.25,y-.18,zz+.015,zz+.045,Metal);}      // crowbar with a claw
                    else if(k<.72){b.box(xe-.035,xe+.035,y-.10,y+.16,zz-.02,zz+.02,Paint);b.box(xe-.035,xe+.11,y-.16,y-.10,zz-.025,zz+.025,Metal);b.box(xe+.01,xe+.11,y-.26,y-.21,zz-.025,zz+.025,Metal);b.box(xe-.035,xe+.015,y-.26,y-.10,zz-.025,zz+.025,Metal);}      // big wrench
                    else{const double w=g.of(.17,.26);b.box(xe-w,xe+w,y-.045,y,zz-.03,zz+.04,Wood);for(int s=0;s<7;++s){const double q=xe-w+w*2*(s+.5)/7;b.loft(y-.15-g.of(0,.03),y-.045,{q+g.of(-.01,.01),zz+.01,w/6,.045,.02},{q,zz+.005,w/7.5,.030,.02},Cloth);}}}      // broom
                else{const int turns=3+int(g.of(0,2.99)),m=g.odds(.5)?Cast:g.odds(.5)?Cloth:Paint;const double w=g.of(.11,.17),h=g.of(.30,.50),rr=g.of(.013,.019);std::vector<std::array<double,4>> q;for(int c=0;c<=turns;++c)q.push_back({w*g.of(.75,1.2),h*g.of(.78,1.2),g.of(-.035,.035),z+.02+g.of(0,.075)});
                    // one hose laid over the hook in several turns: narrow above, heavy below, no turn like the other, the end hangs free
                    P was{x,1.985,z+.03};const int S=18;for(int s=1;s<=S*turns;++s){const double u=double(s)/S;const int c=std::min(turns-1,int(u));const double f_=u-c,a=6.28318*f_;const auto& A=q[size_t(c)];const auto& B=q[size_t(c+1)];const auto at=[&](int i){return A[size_t(i)]+(B[size_t(i)]-A[size_t(i)])*f_;};const double low=(1-std::cos(a))*.5;const P now{x+at(2)*low+at(0)*std::sin(a)*(.42+.75*low),1.985-at(1)*std::pow(low,.85),at(3)+.02*std::sin(a)*((c&1)?-1:1)};b.rod(was,now,rr,m);was=now;}
                    const double e_=g.of(.35,.75);b.rod(was,{x+.05,1.90,z+.10},rr,m);b.rod({x+.05,1.90,z+.10},{x+.07,1.98-e_,z+.11},rr,m);b.rod({x+.07,1.98-e_,z+.11},{x+.072,1.90-e_,z+.11},rr*1.7,Metal);x+=.12;}}      // hose
            {b.box(-1.8,1.8,1.17,1.94,-.045,-.025,v==1?Metal:Paint);for(int e=0;e<4;++e)b.box(-1.8+e*1.2-.02,-1.8+e*1.2+.02,1.17,1.94,-.025,-.005,Metal);b.box(-1.8,1.8,.38,.42,-.42,.02,Metal);for(double q:{-1.75,0.,1.75})b.box(q-.03,q+.03,.10,.38,-.42,-.36,Metal);      // a board behind the tools and a shelf low behind them
                for(double q=-1.62;q<1.55;){const double w=g.of(.14,.30),k=g.of(0,1),h=g.of(.16,.42);if(k<.18){q+=w;continue;}if(k<.55){b.box(q,q+w*1.5,.42,.42+h,-.38,-.38+g.of(.24,.34),k<.36?Case:Paint);b.box(q-.008,q+w*1.5+.008,.42+h-.04,.42+h,-.388,-.03,Metal);q+=w*1.5;}else if(k<.85){b.drum(q+w*.5,-.20,.42,.42+h*1.15,w*.5,w*.5,k<.7?Cast:Silver);b.drum(q+w*.5,-.20,.42+h*1.15,.45+h*1.15,w*.22,w*.22,Metal);q+=w;}else{b.box(q,q+w,.42,.42+h*.5,-.36,-.06,Cloth);q+=w;}q+=g.of(.02,.16);}}
            b.drum(2.6,.1,0,1.45,.3,.3,Paint);b.drum(3.3,.1,0,1.45,.3,.3,Silver);b.box(-3.,-2.1,0,.7,-.4,.5,Paint);racks[v]=f.add(b.take());}rack=racks[0];}
    }
    int track=-1,reel=-1,spare=-1;std::vector<std::array<double,5>> gang;      // gang: more people in suits, named after all others so nobody else changes
    static void railAt(Build& b,double x0,double x1,double y,double z){b.box(x0,x1,y,y+.014,z-.07,z+.07,Rail);b.box(x0,x1,y+.014,y+.094,z-.009,z+.009,Rail);b.box(x0,x1,y+.094,y+.13,z-.034,z+.034,Rail);}      // foot, web, head
    void yardParts(){Dice d(60606);
        {Build b;for(double z:{-.8,.8}){railAt(b,.006,5.994,.0,z);for(int e:{-1,1})b.box(-.24,.24,.03,.08,z+e*.02-.009,z+e*.02+.009,Metal);}
            for(int i=0;i<8;++i){const double x=.375+.75*i,k=d.of(-.03,.03);if(!i)b.box(0,6,-.14,-.012,-1.30,1.30,Ballast);(void)k;for(double z:{-.8,.8}){b.box(x-.09,x+.09,-.03,.002,z-.17,z+.17,Iron);for(int e:{-1,1})b.box(x-.03,x+.03,.0,.032,z+e*.10-.03,z+e*.10+.03,Metal);}
                }
            track=f.add(b.take());}
        {Build b;for(int e:{-1,1}){Solid& q=b.put(civ::Cylinder,{0,.95,e*.55},{.95,.045,.95},Wood);q.v={0,0,1};q.u={1,0,0};q.w={0,-1,0};}Solid& q=b.put(civ::Cylinder,{0,.95,0},{.62,.5,.62},Cast);q.v={0,0,1};q.u={1,0,0};q.w={0,-1,0};for(int i=0;i<9;++i){Solid& r=b.put(civ::Cylinder,{0,.95,-.46+.115*i},{.66,.05,.66},i%2?Cast:Metal);r.v={0,0,1};r.u={1,0,0};r.w={0,-1,0};}b.loft(0.,.16,{.62,0,.16,.6,.02},{.80,0,.03,.6,.01},Trim);reel=f.add(b.take());}
        {Build b;for(double x:{-1.9,0.,1.9})b.box(x-.1,x+.1,0,.14,-.7,.7,Wood);for(int k=0;k<2;++k)for(int i=0;i<5-k;++i){const double z=-.5+.24*i+.12*k,x=d.of(-.25,.25);railAt(b,-2.8+x,2.8+x,.14+.14*k,z);}spare=f.add(b.take());}
        for(int v=0;v<3;++v){Build b;const double w=1.1+.25*v,top=4.7+.45*v,z0=-3.7;for(double x:{-w,w})for(double z:{z0-1.2,z0+1.2}){b.rod({x,0,z},{x,3.2,z},.085,Metal);b.box(x-.2,x+.2,-.02,.05,z-.2,z+.2,Metal);}
            for(double x:{-w,w})b.rod({x,.3,z0-1.2},{x,2.9,z0+1.2},.04,Metal);for(double z:{z0-1.2,z0+1.2})b.rod({-w,.3,z},{w,2.9,z},.04,Metal);
            b.loft(2.75,3.6,{0,z0+.35,.35,.35,.05},{0,z0,w+.2,1.4,.08},Plate);b.loft(3.6,top,{0,z0,w+.2,1.4,.08},{0,z0,w+.25,1.45,.08},Plate);for(double x=-w+.25;x<w;x+=.74)for(int e:{-1,1})b.box(x-.022,x+.022,3.7,top-.1,z0+e*1.45-.035,z0+e*1.45+.035,Iron);for(double y:{3.6,top-.1})b.box(-w-.31,w+.31,y,y+.1,z0-1.51,z0+1.51,Metal);b.loft(top-.1,top+.3+.25*v,{0,z0,w+.1,1.3,.3},{d.of(-.3,.3),z0,.45,.4,.2},Spoil);
            slab(b,{0,2.86,z0+.3},{0,2.62,-.55},.42,.05,Metal);for(int e:{-1,1})b.rod({e*.42,2.98,z0+.3},{e*.42,2.74,-.55},.04,Metal);b.rod({w,2.2,z0+1.2},{w+.05,1.2,z0+1.75},.03,Paint);
            for(int e:{-1,1}){b.rod({-w-.82+e*.225,.0,z0-.3},{-w-.82+e*.225,top+.5,z0-.3},.025,Metal);for(double y:{2.95,top-.05})b.rod({-w-.82+e*.225,y,z0-.3},{-w-.2,y,z0-.45},.018,Metal);}for(int i=1;i*.3<top+.3;++i)b.rod({-w-1.045,i*.3,z0-.3},{-w-.595,i*.3,z0-.3},.018,Metal);
            b.rod({w,3.1,z0+1.2},{w,4.2+.2*v,-1.6},.035,Metal);sconce(b,w,4.15+.2*v,-1.9,Frost,1.9);b.rod({-w,3.1,z0+1.2},{-w,4.0+.2*v,-1.7},.035,Metal);sconce(b,-w,3.95+.2*v,-2.0,Frost,1.4);sconce(b,.2,2.7,z0-1.55,Frost,1.);
            for(int e=0;e<2;++e){const double x0=e?-2.3:1.9,x1=e?-.7:3.4,z=e?1.5:-1.4;b.rod({x0,1.05,z},{x1,1.05,z},.021,Metal);b.rod({x0,.55,z},{x1,.55,z},.015,Metal);for(double x:{x0,x1})b.rod({x,0,z},{x,1.05,z},.025,Paint);}b.box(3.0,3.3,.75,1.02,-1.36,-1.26,Paint);
            b.loft(-.03,.30,{1.2,-1.75,.9,.45,.25},{1.3,-1.8,.25,.15,.1},Spoil);b.loft(-.03,.16,{-.9,1.65,.7,.4,.2},{-.9,1.65,.2,.12,.08},Spoil);for(int i=0;i<9;++i){const double r=d.of(.04,.10),x=d.of(-2.4,2.6),z=(i%3?-1:1)*d.of(1.35,2.3);b.loft(-.02,r*1.3,{x,z,r,r*.8,r*.4},{x,z,r*.6,r*.5,r*.3},Spoil);}
            loading[v]=f.add(b.take());}
        for(int v=0;v<2;++v){Build b;b.loft(-.02,.09,{0,0,.23,.23,.05},{0,0,.19,.19,.04},Cast);b.box(-.13,.13,.09,.105,-.13,.13,Metal);b.drum(0,0,.105,.20,.075,.075,Metal);for(int e:{-1,1})for(int g:{-1,1}){b.drum(e*.10,g*.10,.105,.135,.016,.016,Metal);b.rod({e*.07,.105,0},{e*.045,.30,0},.010,Metal);}b.rod({.0,.12,-.20},{.0,.12,-.075},.018,Cast);b.rod({0,0,0},{0,2.75,0},.05,Paint);for(int g=0;g<2;++g){const double y=2.05+.42*g;b.box(-.10,.10,y-.17,y+.17,-.15,.15,Metal);for(int e:{-1,1}){b.box(e*.17-.07,e*.17+.07,y+.13,y+.16,-.13,.13,Metal);b.box(e*.115-.012,e*.115+.012,y-.06,y+.06,-.06,.06,g==v?(v?Stop:Go):Cast);}}b.box(-.12,.12,1.0,1.32,-.09,.09,Paint);signal[v]=f.add(b.take());}}
    int signal[2]={-1,-1};      // 0 the way is free, 1 stop: somebody loads
    int loading[3]={-1,-1,-1};std::unordered_map<long long,float> frontOf;static long long deckKey(P c){return std::lround(c.x*8)*10000019ll+std::lround(c.y*8)*100003ll+std::lround(c.z*8);}      // how far the house fronts stand from the open edge, per deck
    std::vector<int> folk,suited,goods;
    mutable int people_=0;void person(const Build& b,const char* kind,double x,double y,double z,double turn)const{const double c=std::cos(b.yaw),s=std::sin(b.yaw);std::fprintf(stderr,"rim-city PERSON %s %.3f %.3f %.3f %.4f %d\n",kind,b.at.x+x*c+z*s,b.at.y+y,b.at.z+z*c-x*s,b.yaw+turn,7001+13*people_++);}
    void people(Dice& d){
        for(int v=0;v<14;++v){Build b;const bool suit=v>=8;const double s=v%3==0?.03:d.of(.2,.34),k=suit?1.45:1,tall=suit?1.03:d.of(.92,1.04);const int A=suit?Suit:Cloth,L=suit?Suit:Cloth;
            for(int e:{-1,1}){const double z=e*s;b.rod({e*.1,.92*tall,0},{e*.11*k,.5*tall,z*.4+.05},.075*k,L);b.rod({e*.11*k,.5*tall,z*.4+.05},{e*.11*k,.1,z},.055*k,L);b.box(e*.11*k-.055*k,e*.11*k+.055*k,0,.11,z-.09,z+.19,Metal);
                b.rod({e*.22*k,1.42*tall,0},{e*.27*k,1.15*tall,-z*.35},.05*k,A);b.rod({e*.27*k,1.15*tall,-z*.35},{e*.24*k,.95*tall,-z*.8+.12},.042*k,A);b.box(e*.24*k-.04,e*.24*k+.04,.86*tall,.96*tall,-z*.8+.09,-z*.8+.17,suit?Metal:Skin);}
            b.loft((v%4==1&&!suit?.55:.88)*tall,1.2*tall,{0,0,.18*k,.12*k,.07*k},{0,0,.165*k,.105*k,.06*k},A);b.loft(1.2*tall,1.48*tall,{0,0,.165*k,.105*k,.06*k},{0,0,.20*k,.10*k,.06*k},A);
            if(suit){b.box(-.21,.21,.98,1.62,-.42,-.15,v%2?Suit:Paint);b.loft(1.5,1.68,{0,.02,.13,.14,.07},{0,.02,.17,.18,.09},Suit);b.loft(1.68,1.86,{0,.02,.17,.18,.09},{0,.0,.10,.11,.05},Suit);b.box(-.105,.105,1.6,1.76,.15,.215,Silver);}
            else{b.rod({0,1.45*tall,0},{0,1.56*tall,.01},.05,Skin);b.loft(1.54*tall,1.66*tall,{0,.02,.055,.075,.03},{0,.015,.075,.095,.04},Skin);b.loft(1.66*tall,1.78*tall,{0,.0,.08,.10,.045},{0,-.01,.045,.06,.03},Cloth);if(v%3==1)b.box(-.2,.2,.95,1.2,.16,.42,Trim);}
            (suit?suited:folk).push_back(f.add(b.take()));}
        for(int v=0;v<6;++v){Build b;if(v<3){b.box(-1.3,1.3,.72,.8,-.45,.45,Wood);for(double x:{-1.2,1.2})for(double z:{-.35,.35})b.box(x-.04,x+.04,0,.72,z-.04,z+.04,Metal);for(int i=0;i<7;++i){const double x=d.of(-1.1,1.1),z=d.of(-.25,.25),r=d.of(.09,.2);if(i%2)b.box(x-r,x+r,.8,.8+d.of(.1,.35),z-r*.8,z+r*.8,Cloth);else b.drum(x,z,.8,.8+d.of(.15,.4),r*.6,r*.6,i%4?Metal:Wood);}if(v){for(double x:{-1.25,1.25})b.rod({x,0,-.45},{x,2.3,-.45},.03,Metal);slab(b,{-1.4,2.3,-.5},{1.4,2.3,-.5},.6,.04,Cloth);}}
            else for(int i=0;i<4+v;++i){const double x=d.of(-.9,.9),z=d.of(-.5,.5),h=d.of(.35,.8);if(i%3==2)b.drum(x,z,0,h+.2,.27,.27,Metal);else b.box(x-.35,x+.35,0,h,z-.28,z+.28,i%3?Wood:Case);}
            goods.push_back(f.add(b.take()));}
    }
int pick(Dice& d,bool ground,bool work){const double q=d.of(0,1);if(ground)return q<.16?5:q<.30?4:q<.62?7:q<.88?8:0;if(work)return q<.35?4:q<.7?7:8;return q<.27?7:q<.55?8:q<.68?2:q<.83?3:0;}
    // LAMPS were put up quarter by quarter: each has its own colour and height; single ones were replaced later, some are broken, some are gone
    static int hueAt(P w){const int a=int(std::floor(w.x/150)),c=int(std::floor(w.y/48)),i=int(std::floor(w.x*2)),k=int(std::floor(w.z*2));if(rnd(i,k,51)<.07)return 3;const double q=rnd(i,k,52)<.80?rnd(a,c,53):rnd(i,k,54);return q<.46?0:q<.74?1:2;}
    void light(Build& b,P at,double turn_=0){const P w=b.at+b.turn(at);const int i=int(std::floor(w.x*2)),k=int(std::floor(w.z*2));if(rnd(i,k,55)<.06)return;const double q=rnd(int(std::floor(w.x/150)),int(std::floor(w.y/48)),56);const int v=rnd(i,k,57)<.8?(q<.3?0:q<.75?1:2):int(rnd(i,k,58)*2.99);b.place(posts[hueAt(w)][v],at,turn_+(rnd(i,k,59)-.5)*.3);}
    // Light on the fronts: hooded lamps over the vaults and between the slots, fewer higher up; boards with a name, lit from their own hood. Own dice: the houses stay as they are
    static int lampOf(Dice& e){const double q=e.of(0,1);return q<.55?Ember:q<.85?Shine:Frost;}
    static void sconce(Build& b,double x,double y,double z,int m,double k=1){b.box(x-.05,x+.05,y-.08,y+.08,z-.05,z+.30,Metal);b.box(x-.21*k,x+.21*k,y+.04,y+.11,z+.08,z+.42,Metal);b.box(x-.16*k,x+.16*k,y-.03,y+.04,z+.13,z+.37,onWall(m));for(int e:{-1,1})b.box(x+e*.185*k-.02,x+e*.185*k+.02,y-.045,y+.04,z+.09,z+.41,Metal);b.box(x-.2*k,x+.2*k,y-.005,y+.04,z+.385,z+.41,Metal);}
    static void board(Build& b,Dice& e,double x,double y,double z,double most,int m){const int n=2+int(e.of(0,3.99));const double h=e.of(.42,.72),step=h*.78,w=std::min(most,n*step+.35);b.box(x-w/2,x+w/2,y,y+h+.3,z,z+.09,e.odds(.6)?Paint:Trim);b.box(x-w/2-.05,x+w/2+.05,y+h+.30,y+h+.36,z-.05,z+.48,Metal);const double l=std::min(w/2-.1,.42);b.box(x-l,x+l,y+h+.25,y+h+.30,z+.34,z+.43,m);
        for(int i=0;i<n;++i){const double a=x-w/2+.2+i*step,c=a+step*.68,t=h*.055;if(c>x+w/2-.08)break;const int k=1+int(e.of(0,30.99));const auto bar=[&](double p,double q,double r,double o){b.box(p,q,r,o,z+.09,z+.105,Silver);};const double lo_=y+.15,hi_=lo_+h,mid_=lo_+h*e.of(.35,.65);if(k&1)bar(a,a+2*t,lo_,hi_);if(k&2)bar(c-2*t,c,lo_,hi_);if(k&4)bar(a,c,hi_-2*t,hi_);if(k&8)bar(a,c,mid_-t,mid_+t);if(k&16)bar(a,c,lo_,lo_+2*t);}}
    static void fronts(Build& b,unsigned seed,int n,int storeys,bool vault){Dice e(seed);const int m=lampOf(e);const double often=e.of(.38,.75);bool any=false;
        for(int k=0;k<storeys;++k)for(int i=0;i<n;++i){if(!e.odds(k==0?often:k==1?.44:.36))continue;const double x=vault?(i+.5)*Bay:i*Bay+e.of(.9,1.6),y=k*Storey+(vault?3.96:3.45);sconce(b,x,y,0,e.odds(.93)?m:Front,e.of(.8,1.3));any=any||k==0;}
        if(!any)sconce(b,vault?Bay*.5:Bay+.9,vault?3.96:3.45,0,m);if(e.odds(.55)){const int i=int(e.of(0,n-.01));board(b,e,(i+.5)*Bay,vault?4.35:3.0,.02,vault?2.6:3.4,lampOf(e));}}
    // A house of vaults: every bay has its own height, dust lies on the last vault, fins take the push of the end bays
    void vaults(Build& b,Dice& d,int n,int storeys,double deep,bool back){
        const bool work=d.odds(.22);int was=storeys;for(int i=0;i<n;++i){int s=std::max(1,was+int(std::floor(d.of(-1.3,2.3))));s=std::min(s,storeys+2);was=std::max(1,(s+storeys)/2);const double x=(i+.5)*Bay,H=s*Storey;b.box(x-3,x+3,-1,H,-deep,-1.65,Wall);for(int k=0;k<s;++k)b.place(cell[pick(d,k==0,work)],{x,k*Storey,0});
            if(back)for(int k=0;k<std::min(s,3);++k)b.place(cell[pick(d,k==0,k==0)],{x,k*Storey,-deep-1.6},M_PI);
            const double q=d.of(0,1);if(q<.72){barrel(b,x,H,-deep/2-.6,3.0,2.5,deep/2+.2,Wall);barrel(b,x,H+.05,-deep/2-.9,3.25,3.05,deep/2-1.,Dust);}else{b.box(x-3,x+3,H,H+1.1,-.4,0,Wall);b.box(x-3,x-2.7,H,H+1.1,-deep,0,Wall);b.box(x+2.7,x+3,H,H+1.1,-deep,0,Wall);if(q<.86){b.drum(x,-deep*.55,H,H+d.of(2,4.4),1.7,1.7,d.odds(.5)?Paint:Metal);}else for(int j=0;j<5;++j)b.box(x-2.2+1.1*j-.05,x-2.2+1.1*j+.05,H+.4,H+3.6,-deep+1,-2.5,Silver);}
            if(d.odds(.16))b.rod({x+1,H,-deep*.4},{x+1,H+d.of(6,15),-deep*.4},.09,Metal);}
        for(int i=0;i<=n;++i)if(i==0||i==n||d.odds(.33)){const double h=storeys*Storey*d.of(.45,.85);b.loft(-1,h,{i*Bay,.2,.55,1.7,.1},{i*Bay,-.6,.45,.55,.1},Cast);}
        if(storeys>2&&d.odds(.5)){const double x=Bay*(1+int(d.of(0,n-1.01)));b.rod({x-.35,0,.5},{x-.35,storeys*Storey+2,.5},.16,Metal);b.rod({x+.05,0,.5},{x+.05,storeys*Storey+1,.5},.10,Paint);}
    }
    static void bank(Build& b,Dice& d,double w,double H,double deep){const double top=H*d.of(.72,1.02),e=d.of(3.5,7);b.loft(-1.5,top,{w/2,-deep/2-2.6,w/2+e,deep/2+1.2,2},{w/2+d.of(-.8,.8),-deep/2-1.4,w/2-.4,deep/2-1.6,1.4},Dust);if(top>H*.9)b.loft(top-.4,top+d.of(1.2,2.6),{w/2,-deep/2-1.4,w/2-.6,deep/2-1.8,1.4},{w/2,-deep/2-1.4,w/2-3,deep/2-4.4,.8},Dust);}
    // What stands along the front edge of a roof: flues with a cap, tanks on a cradle, a cooler of plates, a hut over the hatch; pipes join them
    static void crown(Build& b,Dice& d,double W,double H){double x=d.of(.8,2.6),was=-1;const double z=-1.05;while(x<W-1.2){const double q=d.of(0,1);double w=1;
            if(q<.36){const double h=d.of(1.6,4.8),r=d.of(.24,.46);b.drum(x,z,H,H+h,r,r,d.odds(.5)?Wall:Metal);b.drum(x,z,H+h+.18,H+h+.30,r*1.5,r*1.5,Metal);b.rod({x,H+h-.1,z},{x,H+h+.2,z},.05,Metal);}
            else if(q<.62){const double l=d.of(1.3,2.4),r=d.of(.55,.85);w=l;Solid& s=b.put(civ::Cylinder,{x+l/2,H+r+.5,z},{r,l,r},d.odds(.55)?Paint:Silver);s.v={1,0,0};s.u={0,1,0};s.w={0,0,1};for(double e:{.2,.8})b.box(x+l*e-.12-l*.0,x+l*e+.12,H,H+.7,z-r*.8,z+r*.8,Cast);}
            else if(q<.80){w=2.2;for(int i=0;i<6;++i)b.box(x+.4*i-.03,x+.4*i+.03,H+.5,H+2.1,z-.6,z+.6,Silver);b.box(x-.1,x+2.1,H+.3,H+.5,z-.1,z+.1,Metal);}
            else{w=2.4;b.box(x,x+2.4,H,H+2.3,z-.6,z+.9,Trim);b.box(x-.15,x+2.55,H+2.3,H+2.5,z-.75,z+1.1,Paint);b.box(x+.7,x+1.7,H+.9,H+1.7,z+.9,z+.95,Front);}
            if(was>0&&d.odds(.7))b.rod({was,H+.42,z+.3},{x+w*.5,H+.42,z+.3},.09,d.odds(.4)?Paint:Metal);was=x+w*.5;x+=w+d.of(1.4,6.5);}}
    // A wall of blocks two paces thick, with slots; behind it rooms under a bank of dust
    void slotted(Build& b,Dice& d,int n,int storeys,double deep){
        const double W=n*Bay;b.box(0,W,-1,storeys*Storey,-deep,-1.5,Wall);const double pace=d.of(.34,.60);
        for(int k=0;k<storeys;++k){const double y=k*Storey;for(int i=0;i<n;++i){const double x=i*Bay,q=d.of(0,1);if(k==0&&q<.2){b.place(cell[5],{x+3,y,0});continue;}if(q<pace){b.box(x,x+Bay,y,y+Storey,-1.6,0,Wall);continue;}
                const double w=d.of(.7,3.4),h=w>2?d.of(.7,1.2):d.of(1.1,2.2),l=x+d.of(.7,Bay-.7-w),lo_=y+d.of(.9,1.5);b.box(x,l,y,y+Storey,-1.6,0,Wall);b.box(l+w,x+Bay,y,y+Storey,-1.6,0,Wall);b.box(l,l+w,y,lo_,-1.6,0,Wall);b.box(l,l+w,lo_+h,y+Storey,-1.6,0,Wall);b.box(l,l+w,lo_,lo_+h,-1.2,-1.1,Front);b.box(l-.1,l+w+.1,lo_-.16,lo_,-1.1,.12,Trim);
                if(d.odds(.55)){const double s=l+w*d.of(.25,.9);b.box(s,std::min(s+w,x+Bay+1.),lo_-.12,lo_+h+.12,.02,.18,d.odds(.2)?Paint:Metal);}}
            if(k&&d.odds(.6))b.box(-.1,W+.1,y-.14,y+.14,-.4,.22,Trim);}
        b.box(-.2,W+.2,storeys*Storey,storeys*Storey+d.of(.5,1.3),-1.7,.15,Trim);for(int i=0;i<=n;++i)if(i==0||i==n||d.odds(.4))b.loft(-1,storeys*Storey*d.of(.5,.95),{i*Bay,.3,.6,1.9,.1},{i*Bay,-.6,.5,.6,.1},Cast);
        crown(b,d,W,storeys*Storey);bank(b,d,W,storeys*Storey,deep);if(d.odds(.4))b.rod({W*.7,storeys*Storey,-deep*.5},{W*.7,storeys*Storey+d.of(4,9),-deep*.5},.09,Metal);
    }
    // A mound: rooms wholly under dust; a cut with two cheeks leads to the pressure door, a few thick lights look out
    void mound(Build& b,Dice& d,double r){
        const double H=r*d.of(.42,.62),c=-r-.5;b.loft(-2,H*.62,{r+2,c,r*1.02,r*1.02,r*.55},{r+2,c,r*.74,r*.72,r*.4},Dust);b.loft(H*.6,H,{r+2,c,r*.75,r*.73,r*.4},{r+2,c,r*.36,r*.34,r*.18},Dust);
        b.box(r-.8,r+4.8,-1,3.7,-r*.8,-1.3,Wall);b.place(cell[5],{r+2,-.1,-1.3});for(int e:{-1,1})b.loft(-1,3.4,{r+2+e*3.4,-1.2,.5,3.2,.1},{r+2+e*3.4,-2.6,.4,1.6,.1},Cast);b.box(r-1.6,r+5.6,3.6,4.1,-4.4,-.6,Trim);
        for(int i=0;i<3;++i){const double a=d.of(-1.1,1.1),R=r*.80,x=r+2+R*std::sin(a),z=c+R*std::cos(a),y=H*.32;if(std::abs(a)<.35)continue;b.box(x-.9,x+.9,y-.7,y+.8,z-1.8,z+.75,Trim);b.box(x-.6,x+.6,y-.35,y+.4,z+.7,z+.78,Front);}
        b.drum(r+2,c,H-.3,H+.7,r*.2,r*.2,Trim);b.dome(r+2,c,H+.7,H+.7+r*.09,r*.18,r*.09,.3,Metal);b.drum(r*1.5+2,c-r*.2,H*.5,H+d.of(1.5,3.5),.45,.45,Metal);
    }
    void tower(Build& b,Dice& d,int storeys){      // cells round a core, set back twice or three times, the lift outside in its cage
        int n=3+int(d.of(0,1.99));double y=0;int left=storeys;while(left>0&&n>0){const int s=std::min(left,4+int(d.of(0,7)));const double r=n*Bay/2,H=s*Storey;b.box(-r+1.6,r-1.6,y-1,y+H,-r+1.6,r-1.6,Wall);for(int e=0;e<4;++e){b.yaw=e*M_PI/2;for(int i=0;i<n;++i)for(int k=0;k<s;++k)if(d.odds(.94))b.place(cell[pick(d,y<1&&k==0,false)],{(i-(n-1)*.5)*Bay,y+k*Storey,r});b.box(r-.8,r+.9,y-1,y+H+1.2,r-.8,r+.9,Cast);}b.yaw=0;b.box(-r-.7,r+.7,y+H,y+H+.8,-r-.7,r+.7,Trim);
            for(int i=0;i<3;++i)b.drum(d.of(-r+2,r-2),d.of(-1,1)>0?r-2:-r+2,y+H+.8,y+H+d.of(2.5,5),1.2,1.2,i?Metal:Paint);y+=H+.8;left-=s;if(d.odds(.75))--n;}
        const double r=std::max(1,n)*Bay/2;b.dome(0,0,y,y+r*.9,r,r*.9,.7,Dust);b.drum(0,0,y,y+r*.5,r*.8,r*.8,Wall);b.rod({0,y,0},{0,y+d.of(16,40),0},.22,Metal);
        const double x=Bay*1.5+4;for(int e:{-1,1})for(int k:{-1,1})b.rod({x+e*1.6,0,k*1.6},{x+e*1.6,y*.8,k*1.6},.16,Metal);for(double q=0;q<y*.8-6;q+=6)for(int k:{-1,1}){b.rod({x-1.6,q,k*1.6},{x+1.6,q+6,k*1.6},.08,Metal);b.rod({x-1.6,q+6,k*1.6},{x+1.6,q+6,k*1.6},.08,Metal);}{const double c=y*d.of(.1,.7);b.box(x-1.3,x+1.3,c,c+3,-1.3,1.3,Paint);}
    }
    void workhall(Build& b,Dice& d,int n){      // one large vault: furnace, foundry or market; the end wall is glass between ribs
        const double w=n*Bay/2,H=w*d.of(.75,1.05),y=d.of(5,9),deep=d.of(16,24);for(int e:{-1,1})b.box(e>0?w-2.4:-w,e>0?w:-w+2.4,-1,y,-deep,0,Cast);barrel(b,0,y,-deep/2,w,H,deep/2,Cast,0,2.4);barrel(b,0,y+.8,-deep/2-1,w+.3,H+.6,deep/2-2.2,Dust);
        b.box(-w+2.3,w-2.3,-1,y+.1,-3.4,-3,Hall);barrel(b,0,y,-3.2,w-2.3,H-2.2,.2,Hall);for(double x=-w+4.4;x<w-3;x+=4.2){const double u=x/(w-2.4),top=y+(H-2.4)*std::sqrt(std::max(0.,1-u*u));b.box(x-.16,x+.16,0,top,-3.05,-2.3,Metal);}for(double q=5;q<y+H*.8;q+=5)if(q>y){const double u=(q-y)/(H-2.4),r=(w-2.4)*std::sqrt(std::max(0.,1-u*u));b.box(-r,r,q-.1,q+.1,-3.05,-2.5,Metal);}else b.box(-w+2.4,w-2.4,q-.1,q+.1,-3.05,-2.5,Metal);
        const double door=w*.42;b.box(-door,door,0,6.4,-3.,-2.1,Paint);for(int i=0;i<7;++i)b.box(-door,door,.5+.9*i,.62+.9*i,-2.1,-1.95,Metal);b.box(-door-.5,door+.5,6.4,7.1,-3.,-1.2,Trim);b.box(-1,1,7.1,7.35,-1.9,-1.4,Metal);b.box(-.8,.8,7.02,7.1,-1.85,-1.45,Shine);for(int e:{-1,1})sconce(b,e*(door+1.),5.6,-2.4,Ember,2.);for(int i=0;i<2;++i){const double x=d.of(-w*.5,w*.5);b.drum(x,-deep*.6,y+H*.6,y+H+d.of(5,14),1.5,1.5,i?Metal:Cast);}
    }
    void houses(Dice& d){
        for(int v=0;v<44;++v){Build b;const int n=2+int(d.of(0,4.99));if(v%11<3){const int s=1+int(d.of(0,2.5));vaults(b,d,n,s,12,true);fronts(b,7100u+v,n,s,true);bank(b,d,n*Bay,s*Storey+1.5,12);lowW.push_back(n*Bay);}else if(v%11<7){const int s=1+int(d.of(0,3.4));slotted(b,d,n,s,12);fronts(b,7100u+v,n,s,false);lowW.push_back(n*Bay);}else{const double r=d.of(7,14);mound(b,d,r);lowW.push_back(2*r+4);}low.push_back(f.add(b.take()));}
        for(int v=0;v<40;++v){Build b;const int n=2+int(d.of(0,5.99)),s=2+int(d.of(0,4.6));if(v%5==0){vaults(b,d,n,s,16,false);fronts(b,7200u+v,n,s,true);bank(b,d,n*Bay,s*Storey,16);}else{slotted(b,d,n,s,16);fronts(b,7200u+v,n,s,false);}midW.push_back(n*Bay);mid.push_back(f.add(b.take()));}
        for(int v=0;v<16;++v){Build b;tower(b,d,14+int(d.of(0,22)));high.push_back(f.add(b.take()));}
        for(int v=0;v<10;++v){Build b;Dice lit(7300u+v);const int hue_=lampOf(lit);const int n=7+int(d.of(0,4)),s=3+int(d.of(0,8));const double r=Bay/2/std::tan(M_PI/n),H=s*Storey;b.drum(0,0,-1,H,r-1.4,r-1.4,Wall);for(int i=0;i<n;++i){b.yaw=2*M_PI*i/n;for(int k=0;k<s;++k)b.place(cell[pick(d,k==0,false)],{0,k*Storey,r});for(int k=0;k<s;++k)if(lit.odds(k==0?.6:k==1?.38:.24))sconce(b,0,k*Storey+3.96,r,lit.odds(.93)?hue_:Front);b.loft(-1,H*.7,{Bay/2,r,.5,1.7,.1},{Bay/2,r-.8,.4,.5,.1},Cast);}b.yaw=0;b.drum(0,0,H,H+.9,r+.9,r+.9,Trim);b.dome(0,0,H+.9,H+.9+r*.62,r*.96,r*.62,.8,Dust);b.rod({0,H,0},{0,H+r+6,0},.14,Metal);drum.push_back(f.add(b.take()));}
        for(int v=0;v<10;++v){Build b;const int n=4+int(d.of(0,4.99));workhall(b,d,n);hallW.push_back(n*Bay);hall.push_back(f.add(b.take()));}
    }
    std::vector<unsigned short> streetOf{0};unsigned short now_=0;unsigned names_=0;void set(Build& b,int part,P at,double turn_=0){b.place(part,at,turn_,1,1,1,++names_*7u);b.copies.back().house=names_;streetOf.push_back(now_);}
    int decks=0,built=0;
    // One piece of street between two ribs: b.at is its back corner on the deck, x runs along it, z out
    static double inset(double yaw,int end){return Inset+std::max(0.,(end?39:-39)*std::sin(yaw));}      // a slanted street meets that building later at one of its ends, its corner turned towards the lock
    static constexpr double Inset=23;      // from the joint of two streets to the glass: the building on the joint is up to 16.4 m wide to each side
    void street(Build& b,Build& glass,Dice& d,double L,double W,int level,double busy,double cut){
        const auto G=[&](double x,double z){const P q=b.at+b.turn({x,0,z});return land(q.x,q.z)-b.at.y;};
        b.box(-3,L+3,-3.2,0,-cut-14,W,Cast);b.box(-2,L+2,0,.14,-cut-10,W-.7,Deck);frontOf[deckKey(b.at+b.turn({L/2,.07,(W-.7-cut-10)/2}))]=float(W-.7-(W>56?53:40.6));b.box(-3,L+3,-3.6,-.2,W,W+.9,Trim);
        // arches: two rows, spans as the slope allows
        const int spans=std::max(1,int(std::lround(L/d.of(58,115))));std::vector<double> cutAt{0};for(int i=1;i<spans;++i)cutAt.push_back(L*(i+d.of(-.13,.13))/spans);cutAt.push_back(L);
        for(double z:{W-5.,W*.52})for(int i=0;i<spans;++i){const double xa=cutAt[size_t(i)],xb=cutAt[size_t(i)+1],xm=(xa+xb)/2,half=(xb-xa)/2;double foot=0;for(double t=0;t<=1;t+=.125)for(double e:{-4.,4.})foot=std::min(foot,G(xa+(xb-xa)*t,z+e));const double H=-foot;if(H<9){b.box(xa,xb,-H-6,-3,z-4,z+4,Cast);continue;}
            const double rise=std::min(H-6,half*.95);if(rise<14){int m=std::max(2,int(half*2/15));const double w=half*2/m;for(int j=0;j<m;++j){const double x=xa+w*(j+.5);b.arch(x,z,-H*.55-3,-3,w/2,4,w/2-1.4,std::min(H*.55-1.2,w*.5),civ::Kit::Round,Cast);b.box(x-w/2-.01,x-w/2+1.4,-H-8,-H*.55-3,z-4,z+4,Cast);b.box(x+w/2-1.4,x+w/2+.01,-H-8,-H*.55-3,z-4,z+4,Cast);}continue;}
            b.arch(xm,z,-rise-4,-3,half,4,half-3.4,rise-2.2,civ::Kit::Rise,Cast);for(int e:{-1,1}){const double x=e<0?xa:xb,deep=G(x,z)-10;if(deep<-rise-4)b.loft(deep,-rise-3.9,{x,z,5.4,7.5,1.2},{x,z,3.5,4.4,.8},Cast);}
            const double lit_=d.of(0,1);for(double g:{-.42,.42})if(g<0?(lit_>.30&&lit_<.60)||lit_>.86:lit_>.60){const double lx=xm+g*half,ly=-4.6-rise*(1-std::sqrt(1-g*g))-.6,lz=z-5.2,r=d.of(.34,.80);const int u=hueAt(b.at+b.turn({lx,ly,lz}));b.rod({lx,ly+.1,lz},{lx,-3.1,lz},.07,Metal);b.box(lx-r-.1,lx+r+.1,ly,ly+.25,lz-r-.1,lz+r+.1,Metal);b.box(lx-r,lx+r,ly-.06,ly,lz-r,lz+r,u==1?Ember:u==2?Frost:u==3?Front:Shine);}
            for(int e:{-1,1})b.box(xm+e*(half-1.7)-1.2,xm+e*(half-1.7)+1.2,-rise-4,-3,z+4,z+5.1,Trim);}
        // base wall: where the slope comes up to the slab, a wall closes the gap before it is too low to stand in; it follows the slope in steps and is closed at both ends
        {const auto G=[&](double x,double z){const P q=b.at+b.turn({x,0,z});return rock(q.x,q.z)-b.at.y;};const int n=std::max(1,int(std::lround((L+6)/5)));const double w=(L+6)/n,back=-cut-13;double was=back;for(int i=0;i<=n;++i){const double xa=-3+i*w;double front=back;if(i<n)for(double z=W-.1;z>back;z-=.7){double gap=1e9;for(double q=0;q<=1;q+=.25)gap=std::min(gap,-3.2-G(xa+q*w,z));if(gap<2.8){front=z;break;}}
            const auto wall=[&](double x0,double x1,double z0,double z1){double low_=1e9;for(double q:{0.,.5,1.})for(double v=0;v<=1;v+=.125)low_=std::min(low_,G(x0+(x1-x0)*q,z0+(z1-z0)*v));b.box(x0,x1,low_-1.5,-3.1,z0,z1,Cast);};
            if(front>back)wall(xa-.02,xa+w+.02,front-.8,front);if(std::abs(front-was)>.01)wall(xa-.4,xa+.4,std::min(front,was)-.8,std::max(front,was));was=front;}}
        // the covered street: glass on steel ribs between two rows of houses; it begins past the buildings that stand on the joints, so its locks open onto the deck
        const double whole=L;const P home=b.at;const double in0=inset(b.yaw,0),in1=inset(b.yaw,1);if(whole>=in0+in1+18){const double L=whole-in0-in1+8;b.at=glass.at=home+b.turn({in0-4,0,0});
        const double za=21,zb=37,spring=9.5;b.box(4,L-4,0,.3,za,zb,Trim);b.box(4,L-4,.3,.34,za+.4,zb-.4,Floor);for(int e:{-1,1}){const double z=e<0?za:zb;b.box(4,L-4,spring-.8,spring,z-.5,z+.5,Metal);}
        for(double x=4;x<=L-3;x+=6){barrel(b,x,spring,(za+zb)/2,(zb-za)/2+.35,8.35,.22,Metal,M_PI/2,.5);for(double z:{za+.2,zb-.2})b.box(x-.3,x+.3,.3,spring,z-.3,z+.3,Metal);b.box(x-.14,x+.14,spring+3.4,spring+3.55,za+1,zb-1,Metal);if(int(std::lround((x-4)/6))%3==1){b.box(x-1.1,x+1.1,spring+3.15,spring+3.4,(za+zb)/2-.18,(za+zb)/2+.18,Metal);b.box(x-1.05,x+1.05,spring+3.08,spring+3.15,(za+zb)/2-.14,(za+zb)/2+.14,Shine);}
            if(x>8&&x<L-8&&d.odds(.7)){const double z=d.odds(.5)?d.of(23.4,25.4):d.of(32.6,34.6);b.place(cloth[size_t(d.of(0,3.99))],{x,d.of(7.6,8.6),z},M_PI/2,1,1,1,unsigned(d.of(0,1)*1e6));}}
        const double ze=(za+zb)/2;std::vector<double> doors[2];
        for(double t:{.5,1.,1.57,2.14,2.64})b.rod({4,spring+8.2*std::sin(t),(za+zb)/2+8.2*std::cos(t)},{L-4,spring+8.2*std::sin(t),(za+zb)/2+8.2*std::cos(t)},.10,Metal);
        barrel(glass,L/2,spring,(za+zb)/2,(zb-za)/2,8,L/2-4,Pane_,M_PI/2,.06);for(double z:{za,zb})glass.box(4,L-4,1.1,spring-.8,z-.03,z+.03,Pane_);
        for(double x=6;x<L-4;x+=2)if(int(x-4)%6)barrel(b,x,spring,(za+zb)/2,(zb-za)/2+.12,8.12,.05,Metal,M_PI/2,.16);
        for(int e:{-1,1}){const double z=e<0?za:zb;b.box(4,L-4,.3,1.04,z-.22,z+.22,Tile);b.box(4,L-4,1.04,1.1,z-.25,z+.25,Wood);b.box(4,L-4,5.0,5.14,z-.09,z+.09,Metal);}
        for(double x:{4.,L-4.}){const int o=x<L/2?-1:1;barrel(b,x,spring,(za+zb)/2,8.5,8.5,.5,Wall,M_PI/2,0);
            // end wall and its lock: a chamber of cast basalt one can walk through, 2.2 m wide and 2.7 high, its two leaves slid aside along the wall
            const double xe=x+o*3.5,x1=std::min(x,xe),x2=std::max(x,xe);b.box(x-.5,x+.5,0,spring,za-.5,27.9,Wall);b.box(x-.5,x+.5,0,spring,30.1,zb+.5,Wall);b.box(x-.5,x+.5,3.05,spring,27.9,30.1,Wall);
            b.box(x1,x2,0,3.9,26.4,27.9,Cast);b.box(x1,x2,0,3.9,30.1,31.6,Cast);b.box(x1,x2,3.05,3.9,27.9,30.1,Cast);b.box(std::min(x-o*.5,xe),std::max(x-o*.5,xe),0,.34,27.9,30.1,Floor);b.box(x1+.9,x2-.9,2.98,3.05,28.85,29.15,Ember);
            for(double w:{xe+o*.10,x-o*.62}){b.box(w-.09,w+.09,.30,3.12,30.12,32.4,Paint);b.box(w-.13,w+.13,3.1,3.24,27.7,32.5,Metal);b.box(w-.12,w+.12,1.5,1.62,30.5,32.,Metal);b.box(w-.14,w+.14,.0,3.1,27.62,27.88,Trim);}
            {const P a=b.at+b.turn({x+o*4.9,.14,50}),c=b.at+b.turn({x+o*4.9,.14,29}),e=b.at+b.turn({x+o*1.5,.34,29}),g=b.at+b.turn({x-o*4,.34,29});std::fprintf(stderr,"rim-city ENTER lock-%d-%c %.2f %.2f %.2f %.2f %.2f %.2f %.2f %.2f %.2f %.2f %.2f %.2f\n",level,o<0?'a':'b',a.x,a.y,a.z,c.x,c.y,c.z,e.x,e.y,e.z,g.x,g.y,g.z);}}
        for(double q=d.of(9,16);q<L-9;q+=d.of(15,27))for(int e:{-1,1}){const double a=e<0?za-2.2:zb-.3,c=e<0?za+.3:zb+3.4;b.box(q-1.4,q+1.4,.2,3.2,a,c,Wall);const double in=e<0?c:a;b.box(q-.75,q+.75,.34,2.6,in-.06,in+.06,Trim);b.box(q-.95,q+.95,2.6,2.8,in-.12,in+.12,Metal);doors[e>0].push_back(q);}
        // each bay between two ribs has its own use, some stay open to the view
        struct Use {double x;int side,what;};std::vector<Use> used;for(int e=0;e<2;++e){int last=-1;for(double x=7;x<L-7;x+=6){bool free=x>9&&x<L-9;for(double q:doors[e])free&=std::abs(q-x)>4.6;if(!free||d.odds(.24))continue;const double w=d.of(0,1);int k=w<.36?0:w<.56?1:w<.70?2:w<.88?3:4;if(k==last&&k!=0)k=(k+2)%5;last=k;b.place(bayUse[k][size_t(d.of(0,3.99))],{x,.34,e?zb-.3:za+.3},e?M_PI:0,1,1,1,unsigned(d.of(0,1)*1e6));used.push_back({x,e,k});}}
        for(const Use& q:used){const auto at=[&](double out){return q.side?zb-.3-out:za+.3+out;};const double in=q.side?M_PI:0;if(q.what==0){if(d.odds(.8))person(b,"seller",q.x+d.of(-1.5,1.5),.34,at(.68),in+M_PI);const int n=int(d.of(0,3.4));for(int k=0;k<n;++k)person(b,d.odds(.5)?"stander":d.odds(.6)?"hamper":"talker",q.x-1.5+1.15*k+d.of(-.2,.2),.34,at(2.0+.25*(k%2)),in+d.of(-.4,.4));}else if(q.what==1&&d.odds(.7))person(b,"worker",q.x+d.of(-1.4,1.0),.34,at(1.5),in+d.of(-.2,.2));else if(q.what==3){person(b,"reader",q.x+d.of(-.3,.3),.5,at(1.9),in+M_PI+d.of(-.6,.6));if(d.odds(.6))person(b,"talker",q.x+2.2,.5,at(1.7),in+M_PI/2);}}
        // the middle row: kiosks, benches, pipes, a small tram, goods, planting beds; gaps to cross between them
        {int last=-1;double x=9.5;while(x<L-12){const double w=d.of(0,1);int k=w<.24?0:w<.44?1:w<.58?2:w<.68?3:w<.82?4:5;if(k==last)k=(k+1)%6;last=k;
            if(k==5){const double l=std::min(d.of(5,10),L-10-x);if(l<3)break;b.box(x,x+l,.34,.86,ze-1.5,ze+1.5,Trim);b.box(x+.2,x+l-.2,.80,.90,ze-1.3,ze+1.3,Dust);plant_(b,d,x+.3,x+l-.3,.90,ze-1.25,ze+1.25);for(double q=x+1.2;q<x+l-.6;q+=2.4)b.place(pendant,{q,3.5,ze});x+=l+d.of(2.4,5);continue;}
            const size_t v=size_t(d.of(0,3.99));const double l=middleL[k][v];if(x+l>L-9)break;const double way_=d.odds(.5)?0:M_PI;b.place(middle[k][v],{x+l/2,.34,ze},way_,1,1,1,unsigned(d.of(0,1)*1e6));if(k==3)person(b,"stander",x+l/2+std::cos(way_)*2.72,1.0,ze,way_-M_PI/2);if(k==0){person(b,"seller",x+l/2+d.of(-.5,.5),.5,ze+.85,M_PI);person(b,"stander",x+l/2+d.of(-1,1),.34,ze-2.3,M_PI+d.of(-.3,.3));}if(k==1){b.place(pendant,{x+l/2,3.3,ze});if(d.odds(.6))person(b,"reader",x+l/2-1,.34,ze+1.5,d.of(-.5,.5));}if(k==4&&d.odds(.7))person(b,"worker",x+l/2,.34,ze+1.9,d.of(-.3,.3));x+=l+d.of(2.4,5.5);}}
        for(int e:{-1,1})for(double q=d.of(6,11);q<L-6;q+=d.of(8,14))b.place(pendant,{q,d.of(3.3,4.3),ze+e*d.of(4.2,5.2)});
        for(double q=10;q<L-10;q+=d.of(16,42)){if(std::abs(q-.3*L)<5)continue;const double z=d.odds(.5)?d.of(24.7,26.2):d.of(31.8,33.3),gap=d.of(.42,.6);person(b,"talker",q-gap,.34,z,-M_PI/2+d.of(-.25,.25));person(b,"listener",q+gap,.34,z+d.of(-.15,.15),M_PI/2+d.of(-.25,.25));if(d.odds(.35))person(b,"listener",q+d.of(-.2,.2),.34,z+d.of(.75,.95),d.of(-.3,.3));}
        for(double q=8;q<L-8;q+=d.of(3.5,13)){if(std::abs(q-.3*L)<3.5)continue;const double w=d.of(0,1);const double z=w<.5?d.of(24.2,26.6):d.of(31.4,33.8);static const char* const kinds[6]={"stander","talker","listener","stander","worker","hamper"};person(b,kinds[int(d.of(0,5.99))],q,.34,z,(d.odds(.5)?1:-1)*M_PI/2+d.of(-.9,.9));}
        for(double x=7;x<L-7;x+=6)for(int e=0;e<2;++e){bool free=x>9&&x<L-9&&d.odds(.45);for(double q:doors[e])free&=std::abs(q-x)>4.6;for(const Use& q:used)free&=!(q.side==e&&std::abs(q.x-x)<1);if(free)b.place(goods[size_t(d.of(0,double(goods.size())-.01))],{x,.34,e?35.:23.},e?M_PI:0);}
        b.at=glass.at=home;}
        const bool glazed=whole>=in0+in1+18;const auto off=[&](double x,double r){if(glazed)for(double l:{in0-4.9,L-in1+4.9})if(std::abs(x-l)<r+1.3)return l+(x<l?-1:1)*(r+1.3);return x;};      // nothing stands on the way from the open edge to a lock
        for(int j=0;j<3;++j){const double X=L*(.2+.3*j),w=d.of(0,1);for(int e:{-1,1})light(b,{off(X+e*7,.4),.14,W-4.4});
            if(w<.55){const int n=2+int(d.of(0,2.99));for(int k=0;k<n;++k)b.place(wagon,{off(X+4.8*(k-(n-1)*.5),2.4),.30,W-8.2},d.odds(.5)?0:M_PI,1,1,1,unsigned(d.of(0,1)*1e6));person(b,"suit",off(X+d.of(-4,4),.5),.14,W-6.1,d.of(-.3,.3));if(d.odds(.7))person(b,"suitcarry",off(X+d.of(-6,6),.6),.14,W-10.2,M_PI+d.of(-.4,.4));b.place(crate,{off(X+d.of(-8,8),1.),.14,W-14.5},d.of(-.3,.3),1,1,1,unsigned(d.of(0,1)*1e6));}
            else if(w<.8){b.place(racks[int(std::abs(X)*7)%3],{off(X,2.6),.14,W-11.9},0,1,1,1,unsigned(d.of(0,1)*1e6));for(double q:{-1.1,1.4})if(d.odds(.8))person(b,"suit",off(X+q,.5),.14,W-10.6,d.of(-.4,.4));b.place(crate,{off(X+7,1.),.14,W-13.6},d.of(-.3,.3),1,1,1,unsigned(d.of(0,1)*1e6));if(d.odds(.6))person(b,"suitcarry",off(X+d.of(3,6),.6),.14,W-10.4,-M_PI/2+d.of(-.4,.4));}
            else{b.place(cart,{off(X,2.8),.14,W-11.4},M_PI/2+d.of(-.1,.1),1,1,1,unsigned(d.of(0,1)*1e6));for(double q:{-6.,5.5})b.place(crate,{off(X+q,1.),.14,W-14.},d.of(-.3,.3),1,1,1,unsigned(d.of(0,1)*1e6));person(b,"suit",off(X+d.of(2.5,4),.5),.14,W-9.8,-M_PI/2+d.of(-.4,.4));if(d.odds(.7))person(b,"suitcarry",off(X-d.of(3,4.5),.6),.14,W-10.8,M_PI/2+d.of(-.4,.4));}}
        for(double g:{W-10.9,W-12.6})for(double q=d.of(1,14);q<L-9;){const double w=std::min(L-1-q,d.of(9,34));q+=w+d.of(0,9);}
        for(double q=d.of(2,8);q<L-9;q+=d.of(4,13)){const double v=d.of(0,1),z=W-d.of(4.4,15.2);
            if(v<.26)b.box(q,q+d.of(2.2,6.5),.08,.146,z-d.of(.8,1.9),z+d.of(.8,1.9),d.odds(.6)?Track:Cast);
            else if(v<.56){const double r=d.of(1.4,4.2),w=d.of(.5,1.3);b.loft(.06,.14+d.of(.03,.10),{q+r,z,r,w,.4},{q+r+d.of(-.3,.3),z,r*.55,w*.4,.15},Dust);}
            else if(v>.93)b.place(racks[int(std::abs(q)*7)%3],{off(q+1,2.6),.14,W-14.6},d.of(-.08,.08),1,1,1,unsigned(d.of(0,1)*1e6));else{const int n=1+int(d.of(0,3.9));for(int k=0;k<n;++k)b.place(crate,{off(q+1.9*k,1.),.14,W-d.of(13.6,15.4)},d.of(-.4,.4),1,1,1,unsigned(d.of(0,1)*1e6));}}
        for(double q=d.of(0,9);q<L-6;q+=d.of(5,21)){const double r=d.of(1.2,4);b.loft(.06,.14+d.of(.10,.34),{q+r,W-1.1,r,.8,.3},{q+r,W-.85,r*.6,.2,.1},Dust);}      // dust lies against the parapet
        for(double q=d.of(4,12);q<L-4;q+=d.of(13,27))light(b,{q,.14,W-1.8},M_PI);
        {const double front=(W>56?53:40.6)+d.of(2.4,3.2);if(front<W-9)for(double q=d.of(5,15);q<L-6;q+=d.of(15,33))light(b,{off(q,.4),.14,front},M_PI);}      // lamps before the house fronts
        for(double q=9;q<L-6;q+=d.of(28,56))person(b,d.odds(.35)?"suitcarry":"suit",q,.14,W-d.of(2.6,3.6),(d.odds(.5)?1:-1)*M_PI/2+d.of(-.5,.5));
        // rows of houses
        const auto choose=[&](const std::vector<int>& of,const std::vector<double>& w,double room){for(int t=0;t<9;++t){const size_t i=size_t(d.of(0,double(of.size())-.01));if(w[i]<=room)return int(i);}return -1;};
        double x=5;while(x<L-17){const double q=d.of(0,1);if(q<.05&&level<9&&L-x>32){set(b,high[size_t(d.of(0,double(high.size())-.01))],{x+14,.14,5},0);x+=32;++built;continue;}if(q<.20&&L-x>56){const int i=choose(hall,hallW,L-x-6);if(i>=0){const double w=hallW[size_t(i)];set(b,hall[size_t(i)],{x+w/2,.14,19.5});x+=w+2;++built;continue;}}
            const bool tall=d.of(0,1)<busy;const int i=choose(tall?mid:low,tall?midW:lowW,L-x-5);if(i<0)break;const double w=(tall?midW:lowW)[size_t(i)];set(b,(tall?mid:low)[size_t(i)],{x,.14,20-d.of(0,1.4)});if(!tall)b.box(x,x+w,-1,5,-cut-8,7,Wall);else b.box(x+.3,x+w-.3,-1,d.of(12,17),-cut-8,2,Wall);x+=w+(d.odds(.12)?d.of(3,8):.2);++built;}
        if(W>56){x=std::max(24.,in0+1);const double end=std::max(23.,in1);while(x<L-end-15){const double q=d.of(0,1);if(q<.22){x+=d.of(10,26);continue;}if(q<.32&&L-x>end+23){set(b,drum[size_t(d.of(0,double(drum.size())-.01))],{x+11,.14,48});x+=25;++built;continue;}int i=choose(low,lowW,L-x-end);for(int g=0;g<12&&i>=0&&i%11>6;++g)i=choose(low,lowW,L-x-end);if(i<0)break;const double w=lowW[size_t(i)];if(i%11>6){x+=w+.2;continue;}set(b,low[size_t(i)],{x,.14,53});x+=w+.2;++built;}}
        // the open side: people in suits, carts, a rail for the ore
        const double p=W-1.;b.box(0,L,.1,1.15,p-.35,p,Wall);b.box(0,L,1.15,1.27,p-.45,p+.1,Trim);for(double q=0;q+6<=L+.01;q+=6)b.place(track,{q,.17,p-7.2});{const double r=L-6*std::floor(L/6+.002);if(r>.3)for(double z:{-.8,.8})railAt(b,L-r,L,.17,p-7.2+z);}
        // what a mining town leaves on its edge: more strings of ore wagons, reels of cable, spare rails, racks of tools, gangs at work
        {Dice e(unsigned(std::floor(std::abs(b.at.x)*5))*37u+unsigned(std::floor(std::abs(b.at.z)*3))*11u+unsigned(level)*7u+8111u);const auto clear=[&](double q,double r){return q>r+3&&q<L-r-3&&std::abs(off(q,r)-q)<.01;};
            // loading places: ore comes down from the bins behind the houses into one wagon; the men beside it, more of them before the house doors. Own dice
            std::vector<double> load;Dice m(unsigned(std::floor(std::abs(b.at.x)*7))*53u+unsigned(std::floor(std::abs(b.at.z)*3))*17u+unsigned(level)*5u+5417u);const auto man=[&](double q,double z,double turn,double kind=0){const P w=b.at+b.turn({q,.14,z});gang.push_back({w.x,w.y,w.z,b.yaw+turn,kind});};
            for(double c:{.35,.65,.08,.92}){const double X=L*c+m.of(-3,3),a=m.of(0,1),v=m.of(0,2.99),n1=m.of(0,1),t1=m.of(-.4,.4),t2=m.of(-.5,.5);if(a>(load.empty()?.9:.45)||!clear(X,4))continue;bool ok=true;for(double k:{.2,.5,.8})ok&=std::abs(X-L*k)>8.5;if(!ok)continue;load.push_back(X);
                b.place(loading[int(v)],{X,.14,p-7.2},0,1,1,1,unsigned(n1*1e6));b.place(wagon,{X,.30,p-7.2},0,1,1,1,unsigned(m.of(0,1)*1e6));if(clear(X+4.8,2.4))b.place(wagon,{X+4.8,.30,p-7.2},M_PI,1,1,1,unsigned(m.of(0,1)*1e6));{const P w=b.at+b.turn({X,0,p-7.2});std::fprintf(stderr,"rim-city LOADING at %.1f %.1f %.1f\n",w.x,w.y,w.z);}
                {const double wide_=1.1+.25*int(v);const auto at_=[&](double q,double y,double z,double turn,double kind){const P w=b.at+b.turn({q,y,z});gang.push_back({w.x,w.y,w.z,b.yaw+turn,kind});};at_(X-wide_-.82,.44,p-7.2-4.0+.32,M_PI,4);if(clear(X+4.8,2.4))at_(X+4.8+2.12+.55,.15,p-7.2,-M_PI/2,5);if(clear(X-4.5,1.7)){b.place(tug,{X-4.5,.14,p-11.1},0,1,1,1,unsigned(n1*7e5));at_(X-4.5,.59,p-11.1,M_PI/2,6);}}      // at work: one climbs to the bin, one pushes the second wagon, one drives
                man(X+2.55,p-9.0,0,1);man(X-1.5,p-5.3,M_PI,1);if(n1<.75)man(X+1.6,p-4.7,M_PI+.5+t1,3);if(m.odds(.6))man(X-4.2,p-8.9,M_PI/2+t1,2);if(m.odds(.45))man(X+6.2,p-5.0,-M_PI/2+t1,2);if(clear(X-8,1))b.place(signal[1],{X-8,.14,p-5.6});if(clear(X+11,1))b.place(signal[1],{X+11,.14,p-5.6});if(m.odds(.5))man(X+m.of(5,8),p-4.4,-M_PI/2+t2);}
            for(double q=m.of(8,30);q<L-4;q+=m.of(38,70)){bool near=false;for(double x:load)near|=std::abs(q-x)<17;if(!near&&clear(q,1))b.place(signal[0],{q,.14,p-5.6});}
            const double door_=(W>56?53:40.6);if(door_+4<p-13)for(double q=m.of(4,16);q<L-5;q+=m.of(11,34)){const double z=door_+m.of(.9,2.4);man(off(q,.6),z,m.odds(.5)?M_PI+m.of(-.6,.6):(m.odds(.5)?1:-1)*M_PI/2+m.of(-.4,.4));if(m.odds(.35))man(off(q+m.of(.9,1.3),.6),z+m.of(-.3,.3),-M_PI/2+m.of(-.4,.4));}
            const auto busy_=[&](double q,double r){for(double x:load)if(std::abs(q-x-1.5)<r+4.5)return true;return false;};
            for(double c:{.05,.35,.65,.93})if(e.odds(.62)){const int n=2+int(e.of(0,3.9));const double X=L*c+e.of(-5,5);const int hue=int(e.of(0,1)*1e6);for(int k=0;k<n;++k){const double q=X+4.8*(k-(n-1)*.5);if(clear(q,2.4)&&!busy_(q,2.6)&&std::abs(q-L*.2)>9&&std::abs(q-L*.5)>9&&std::abs(q-L*.8)>9)b.place(wagon,{q,.30,p-7.2},e.odds(.5)?0:M_PI,1,1,1,unsigned(e.odds(.7)?hue:int(e.of(0,1)*1e6)));}}
            for(double q=e.of(4,16);q<L-6;q+=e.of(9,26)){const double v=e.of(0,1),z=p-e.of(10.6,12.4);if(!clear(q,3)||busy_(q,2.5))continue;
                if(v<.34){const int n=1+int(e.of(0,2.6));for(int k=0;k<n;++k)b.place(reel,{q+2.1*k,.14,z+e.of(-.15,.15)},e.of(-.25,.25)+(e.odds(.3)?M_PI/2:0),1,1,1,unsigned(e.of(0,1)*1e6));}
                else if(v<.56)b.place(spare,{q,.14,z},e.of(-.05,.05));else if(v<.74)b.place(racks[int(std::abs(q)*7)%3],{q,.14,z},e.of(-.1,.1),1,1,1,unsigned(e.of(0,1)*1e6));else b.place(crate,{q,.14,z},e.of(-.4,.4),1,1,1,unsigned(e.of(0,1)*1e6));
                if(e.odds(.4)){const P w=b.at+b.turn({q+e.of(-1.5,1.5),.14,z+1.7});gang.push_back({w.x,w.y,w.z,b.yaw+M_PI+e.of(-.5,.5)});if(e.odds(.5)){const P w2=b.at+b.turn({q+e.of(1.8,2.8),.14,z+1.5});gang.push_back({w2.x,w2.y,w2.z,b.yaw-M_PI/2+e.of(-.6,.6)});}}}}
        // light along the parapet: long low lamps under its cap, in runs, one colour to a run, some dead; and small lamps over the rails on the house side
        {Dice e(unsigned(std::floor(std::abs(b.at.x)*3))*31u+unsigned(std::floor(std::abs(b.at.y)*3))*7u+unsigned(level)+4603u);for(double q=e.of(2,9);q<L-3;){const int n=2+int(e.of(0,5.9));const double step=e.of(3.6,6.8),half=e.of(.28,.62);const int u=hueAt(b.at+b.turn({q,1,p}));const int m=u==1?Ember:u==2?Frost:u==3?Front:Shine;for(int i=0;i<n&&q<L-3;++i,q+=step)if(!e.odds(.10)){b.box(q-half-.06,q+half+.06,1.04,1.15,p-.49,p-.33,Metal);for(int g:{-1,1})b.box(q+g*(half+.035)-.025,q+g*(half+.035)+.025,.95,1.04,p-.48,p-.33,Metal);{Solid& g=b.put(civ::Box,{q,1.0025,p-.40},{half,.0375,.055},onWall(m));g.w=g.w*-1;g.u=g.u*-1;}}q+=e.odds(.3)?e.of(9,26):e.of(1,5);}}
        for(int i=0;i<2;++i)if(d.odds(.7)){const double q=off(d.of(12,L-12),2.3);b.box(q-5,q+5,.14,.16+d.of(0,.02),p-9.3,p-9.1,Trim);b.drum(q,p-13,.14,d.of(5,9),2.1,2.1,i?Metal:Paint);}
        ++decks;const auto far=[&](double x_,double z_){return b.at+b.turn({x_,0,z_});};stand(far(0,W*.5-6),far(L,W*.5-6),W*.5+5,.14);if(L>=in0+in1+18)stand(far(in0+1,29),far(L-in1-1,29),6.6,.34);
    }
    explicit RimCity(unsigned seed){
        const auto t0=std::chrono::steady_clock::now();const bool was=Forest::bare;Forest::bare=false;const RimSite& at=rimSites[seed%(sizeof(rimSites)/sizeof(rimSites[0]))];spin=at.faces*M_PI/180;Dice d(seed*9176ull+11);rimTown=this;
        site=moon::Site(at.lat,at.lon,at.zero);land.take(site,spin);
        shade.build(Land::X0,Land::Z0,Land::X0+4800,Land::Z0+5600,40,[&](double x,double z){return land(x,z);});cells();uses();yardParts();houses(d);Build b,glass;const double cz=crest(0);crestY=land(0,cz);double floorY=1e9;for(double z=cz;z<4400;z+=40)floorY=std::min(floorY,land(0,z));const double drop=crestY-floorY;
        double highest=crestY;for(double x=-1500;x<=1500;x+=100)highest=std::max(highest,land(x,crest(x)));
        {const moon::Site far(at.lat,at.lon,at.zero);const double c=std::cos(spin),s=std::sin(spin);over.build(-16000,-2000,16000,30000,400,[&](double x,double z){return far.foot(x*c+z*s,z*c-x*s,1e300,true);},[&](double y){return std::min(4300.,line(0,y));},floorY,highest,1500,[&](double x,double z){return land(x,z);});}
        people(d);struct Knot {double x,y,z;};std::vector<std::vector<Knot>> knots;struct Piece {P A;double yaw,L,W;int k;};std::vector<Piece> pieces;std::vector<int> count;std::vector<double> ys;
        for(double y=highest-d.of(26,40);y>floorY+90;y-=d.of(84,120))ys.push_back(y);const int levels=int(ys.size());const double wave=d.of(330,560),turn0=d.of(0,6.28);
        const double hx=d.of(-90,90);struct Heart {double x,f,sx,sf,w;};const Heart hearts[3]={{hx+d.of(-60,60),d.of(.17,.24),d.of(400,480),.135,1.},{hx-d.of(480,680),d.of(.47,.56),d.of(230,300),.10,.9},{hx+d.of(380,560),d.of(.72,.80),d.of(210,280),.085,.85}};
        const double bend_=d.of(0,6.28);const auto dense=[&](double x,double y){double fade=std::clamp((crestY-y)/std::max(300.,crestY-floorY),0.,1.);x+=70*std::sin(y*.019+bend_)+38*std::sin(y*.053+2*bend_);fade+=.030*std::sin(x*.0115+bend_)+.016*std::sin(x*.031+3*bend_);double best=0;for(const Heart& h:hearts)best=std::max(best,h.w*std::exp(-std::pow((x-h.x)/h.sx,2)-std::pow((fade-h.f)/h.sf,2)));return best;};
        // one street leads from every heart to the haulway
        const auto lead=[&](double x,double y,double step){const double fade=(crestY-y)/std::max(300.,crestY-floorY);for(const Heart& h:hearts)if(std::abs(fade-h.f)*(crestY-floorY)<step*.5&&(x-h.x)*(x-hx)<=0)return true;return false;};
        // THE HAULWAY: a dam of cast basalt from the crest to the mine, straight down; it bridges the hollows on arches
        int way_=1;std::vector<P> haul;double hz=crest(hx)-30;{while(hz<4250&&land(hx,hz)>floorY+18){haul.push_back({hx,land(hx,hz)+3,hz});hz+=40;}haul.push_back({hx,land(hx,hz)+3,hz});for(int r=0;r<60;++r)for(size_t i=1;i+1<haul.size();++i)haul[i].y=std::max(haul[i].y,std::min(land(hx,haul[i].z)+55,(haul[i-1].y+haul[i+1].y)/2));
            const auto side=[](double x){return P{x,0,0};};for(size_t i=0;i+1<haul.size();++i){double more=0;for(double w=0;w<=1;w+=.05){const P v=haul[i]+(haul[i+1]-haul[i])*w;more=std::max(more,rockUnder(v-P{19,0,0},v+P{19,0,0},1)+.3-v.y);}haul[i].y+=more;haul[i+1].y+=more;}for(size_t i=0;i+1<haul.size();++i){const P p=haul[i],q=haul[i+1];slab(b,p,q,19,5,Cast);stand(p,q,16,.12);slab(b,p+P{0,.12,0},q+P{0,.12,0},16.5,.2,Track);for(int e:{-1,1}){slab(b,p+side(e*18.4)+P{0,1.4,0},q+side(e*18.4)+P{0,1.4,0},.6,1.9,Wall);for(double g:{3.2,11.8})slab(b,p+side(e*g)+P{0,.42,0},q+side(e*g)+P{0,.42,0},.16,.34,Metal);}
                const double low=std::min(land(hx-18,p.z),land(hx+18,p.z));if(p.y-low>9)for(int e:{-1,1})b.loft(low-8,p.y-4.5,{hx+e*12,p.z,7,5.5,1},{hx+e*12,p.z,5,3.4,.6},Cast);if(i%2==0)for(int e:{-1,1}){const P m=p+side(e*17);b.rod(m,m+P{0,9,0},.13,Metal);b.box(m.x-.5-(e>0?1.2:0),m.x+.5+(e<0?1.2:0),p.y+8.9,p.y+9.1,m.z-.3,m.z+.3,Metal);b.box(m.x-.4-(e>0?1.2:0),m.x+.4+(e<0?1.2:0),p.y+8.82,p.y+8.9,m.z-.24,m.z+.24,Shine);}
                if(i%7==3){const int e=i%2?-1:1;const P w=(q-p).unit(),c=(p+q)*.5+side(e*7.5);slab(b,c-w*13+P{0,2.3,0},c+w*13+P{0,2.3,0},4.6,1.2,Metal);slab(b,c-w*12+P{0,8,0},c+w*12+P{0,8,0},5,5.6,Paint);slab(b,c-w*10.5+P{0,9.2,0},c+w*10.5+P{0,9.2,0},4,1.6,Spoil);for(double g:{-9.,-3.,3.,9.})slab(b,c+w*(g-.3)+P{0,8.2,0},c+w*(g+.3)+P{0,8.2,0},5.25,6,Metal);}
                {const P by=side(14.9)+P{0,.55,0};P was;for(const seat::At& t:seat::zigzag({p.x+by.x,p.y+by.y,p.z},{q.x+by.x,q.y+by.y,q.z},1.5,way_)){const P at{t.x,t.y,t.z};if(!was.size()){was=at;continue;}walk(b,was,at,.6);b.box(at.x-.6,at.x+.6,at.y-1.2,at.y,at.z-.6,at.z+.6,Trim);was=at;}}      // beside the rails, for feet
                taken.claim({hx,0,p.z},0,-25,25,-4,44,false);}
            const P h=haul.front();b.box(hx-34,hx+34,h.y-24,h.y+1,h.z-60,h.z+6,Cast);for(int e:{-1,1})b.box(e>0?hx+20:hx-34,e>0?hx+34:hx-20,h.y,h.y+58,h.z-52,h.z-8,Wall);b.box(hx-34,hx+34,h.y+34,h.y+58,h.z-52,h.z-8,Wall);barrel(b,hx,h.y+58,h.z-30,34,17,22,Dust);b.box(hx-36,hx+36,h.y+32.5,h.y+34.2,h.z-54,h.z-5,Trim);for(int i=0;i<9;++i)b.box(hx-30+i*7,hx-27+i*7,h.y+39,h.y+48,h.z-8.2,h.z-7.7,Front);}
        const P mine{hx,land(hx,hz+90),hz+90};
        for(int k=0;k<levels;++k){
            const double fade=std::clamp((crestY-ys[size_t(k)])/std::max(300.,crestY-floorY),0.,1.),gate=30;(void)fade;std::vector<double> joint{d.of(-1560,-1420)};bool passed=false;while(joint.back()<1450){double x=joint.back()+d.of(88,235);if(!passed&&x>hx-gate-60){x=hx-gate;if(x-joint.back()<60)joint.back()=x;else joint.push_back(x);joint.push_back(hx+gate);passed=true;continue;}joint.push_back(x);}const int n=int(joint.size());std::vector<double> Y,z(size_t(n),0.);
            for(int i=0;i+1<n;++i){const double x=(joint[size_t(i)]+joint[size_t(i)+1])/2;Y.push_back(ys[size_t(k)]+26*std::sin(x/wave+turn0+k*.7)+d.of(-3,3));if(i)Y[size_t(i)]=std::clamp(Y[size_t(i)],Y[size_t(i)-1]-7.5,Y[size_t(i)-1]+7.5);}
            const auto lowAt=[&](int i){return std::min(Y[size_t(std::max(0,i-1))],Y[size_t(std::min(n-2,i))]);};
            for(int i=0;i<n;++i)for(double q=-40;q<=40;q+=20)z[size_t(i)]=std::max(z[size_t(i)],line(joint[size_t(i)]+q,lowAt(i)));
            for(int r=0;r<4;++r)for(int i=0;i+1<n;++i){double more=0;for(double q=.1;q<.95;q+=.1){const double x=joint[size_t(i)]+(joint[size_t(i)+1]-joint[size_t(i)])*q;more=std::max(more,line(x,Y[size_t(i)])-(z[size_t(i)]*(1-q)+z[size_t(i)+1]*q));}z[size_t(i)]+=more*.6;z[size_t(i)+1]+=more*.6;}
            std::vector<char> on(size_t(n),0);int c=0;
            for(int i=0;i+1<n;++i){const P A{joint[size_t(i)],Y[size_t(i)],z[size_t(i)]},C{joint[size_t(i)+1],Y[size_t(i)],z[size_t(i)+1]},e=C-A;const double xm=(A.x+C.x)/2,D=dense(xm,A.y);if(A.y>std::min(land(A.x,crest(A.x)),land(C.x,crest(C.x)))-14||std::max(A.z,C.z)>4300||std::abs(e.z)>1.3*std::abs(e.x))continue;if(std::abs(xm-hx)<5)continue;const bool way_=lead(xm,A.y,102);if(D<.20&&!way_)continue;if(D<.4&&!way_&&d.odds(.15))continue;
                const double L=e.size(),yaw=std::atan2(-e.z,e.x),W=d.of(66,78)+14*D;double cut=0;for(double q=0;q<=1;q+=.1){const P m=A+e*q;cut=std::max(cut,m.z-line(m.x,A.y));}cut=std::min(cut,70.);
                if(!taken.claim(A,yaw,16,L-16,4,W-24,true))continue;taken.claim(A,yaw,-6,L+6,-cut-16,W+8,false);on[size_t(i)]=1;++c;now_=(unsigned short)(1+pieces.size()/2);
                b.at=glass.at=A;b.yaw=glass.yaw=yaw;street(b,glass,d,L,W,k,std::clamp(.12+.8*D+d.of(-.15,.15),.05,.95),cut);b.at=glass.at={0,0,0};b.yaw=glass.yaw=0;pieces.push_back({A,yaw,L,W,k});}
            count.push_back(c);knots.emplace_back();
            for(int i=0;i<n;++i){const bool l=i>0&&on[size_t(i)-1],r=i+1<n&&on[size_t(i)];if(!l&&!r)continue;const double yl=l?Y[size_t(i)-1]:Y[size_t(i)],yr=r?Y[size_t(i)]:yl,y=std::min(yl,yr),yu=std::max(yl,yr),x=joint[size_t(i)],zz=z[size_t(i)]+29,G=std::min(land(x-14,zz+14),land(x+14,zz+14))-y,R=d.of(12,15),H=yu-y+d.of(19,36);
                b.at={0,y,0};b.loft(G-10,.1,{x,zz,R+4,R+4,(R+4)*.58},{x,zz,R+.8,R+.8,(R+.8)*.58},Cast);b.at={0,0,0};const int kind=yu-y>.4?int(d.of(0,2.6)):d.odds(.22)?int(d.of(0,2.99)):3;const double w=R*.95;now_=0;
                if(kind==0){b.drum(x,zz,y,y+H,R,R,Wall);for(double q=4.2;q<H-2;q+=4.2)b.ring(x,zz,y+q-.25,y+q+.25,R+.35,R+.35,.6,Trim);b.drum(x,zz,y+H,y+H+1,R+1,R+1,Trim);b.dome(x,zz,y+H+1,y+H+1+R*.7,R,R*.7,.8,Dust);b.rod({x,y+H,zz},{x,y+H+R+d.of(6,20),zz},.16,Metal);
                for(int s=0;s<10;++s){const double a=2*M_PI*s/10+.2;b.loft(y-1,y+H*.8,{x+(R+.6)*std::cos(a),zz+(R+.6)*std::sin(a),.8,.8,.2},{x+(R-.1)*std::cos(a),zz+(R-.1)*std::sin(a),.5,.5,.1},Cast);if(s%3==1)b.place(cell[5],{x+(R+.4)*std::cos(a+.31),y+.14,zz+(R+.4)*std::sin(a+.31)},M_PI/2-a-.31);}}
                else if(kind==1){      // a hoist: a slab of wall with its headframe on top, goods go up outside
                    const double T=H*d.of(1.05,1.5),dz=R*d.of(.55,.8);b.box(x-w,x+w,y-1,y+T,zz-dz,zz+dz,Wall);for(int e:{-1,1})for(int g:{-1,1})b.loft(y-1,y+T*.9,{x+e*w,zz+g*dz,1.8,1.8,.2},{x+e*w,zz+g*dz,.8,.8,.2},Cast);b.box(x-w-.6,x+w+.6,y+T,y+T+1.4,zz-dz-.6,zz+dz+.6,Trim);
                    for(double q=9;q<T-3;q+=d.of(5,11)){const double s=x+d.of(-.7,.4)*w;b.box(s,s+d.of(1.5,4),y+q,y+q+1.1,zz+dz-.1,zz+dz+.08,Front);}for(int e:{-1,1})b.rod({x+e*4.,y+T+1,zz},{x+e*1.,y+T+11,zz+dz+4},.35,Metal);b.box(x-1.6,x+1.6,y+T+10.4,y+T+11.6,zz+dz+2.6,zz+dz+5.4,Paint);b.rod({x,y+.2,zz+dz+4},{x,y+T+10.4,zz+dz+4},.08,Metal);b.box(x-2.4,x+2.4,y+T*.4,y+T*.4+3,zz+dz+2.2,zz+dz+5.8,Paint);
                    b.place(cell[5],{x-w*.5,y+.14,zz+dz+.05});b.place(cell[5],{x,y+.14,zz-dz-.05},M_PI);}
                else if(kind==2){      // stairs in the rock's own shape: three steps under dust
                    double lo_=y-1,s=1;for(int k=0;k<3;++k){const double hi_=y+H*(.36+.27*k)*d.of(.9,1.1);b.box(x-w*s,x+w*s,lo_,hi_,zz-R*.8*s,zz+R*.8*s,k==1?Cast:Wall);b.box(x-w*s-.4,x+w*s+.4,hi_-.5,hi_,zz-R*.8*s-.4,zz+R*.8*s+.4,Trim);if(k<2)b.loft(hi_,hi_+d.of(1.2,2.4),{x,zz,w*s,R*.8*s,1.5},{x,zz,w*s*.72,R*.8*s*.72,1},Dust);lo_=hi_;s*=.68;}
                    for(int k=0;k<4;++k){const double q=x+d.of(-.75,.6)*w,u=y+d.of(5,H*.3);b.box(q,q+1.6,u,u+1.,zz+R*.8-.1,zz+R*.8+.08,Front);}b.place(cell[5],{x,y+.14,zz+R*.8+.05});}
                else{      // no lift needed: a low gate under a bank of dust
                    b.box(x-w,x+w,y-1,y+9.5,zz-R*.8,zz+R*.8,Wall);b.loft(y+3,y+13,{x,zz-2,w+3.5,R*.8+1,3},{x,zz-2,w*.55,R*.4,2},Dust);b.box(x-w-.3,x+w+.3,y+8.6,y+9.8,zz+R*.8-1.2,zz+R*.8+.9,Trim);b.place(cell[5],{x-w*.4,y+.14,zz+R*.8+.05});b.place(cell[5],{x+w*.4,y+.14,zz+R*.8+.05});}
                b.box(x-22,x+22,y-3,y+.1,zz-22,zz+44,Cast);taken.claim({x,0,zz},0,-20,20,-20,42,false);
                if(l&&r&&yu-y>.4){const Piece& q=pieces[pieces.size()-size_t(yl<yr?0:0)-1];(void)q;const double rise=yu-y,run=rise*5+2;const int o=yl<yr?-1:1;const double a=yl<yr?(i>0?std::atan2(-(z[size_t(i)]-z[size_t(i)-1]),x-joint[size_t(i)-1]):0):std::atan2(-(z[size_t(i)+1]-z[size_t(i)]),joint[size_t(i)+1]-x);      // a ramp for feet and carts up to the higher street
                    const P top{x+o*3+31*std::sin(a),yu+.14,z[size_t(i)]+57.5*std::cos(a)},foot{x+o*(3+run)*std::cos(a)+31*std::sin(a),y+.1,z[size_t(i)]+57.5*std::cos(a)-o*(3+run)*std::sin(a)};slab(b,foot,top,2.1,.5,Deck);for(int e:{-1,1})for(int s=0;s<4;++s){const P u=foot+(top-foot)*(s/4.),v=foot+(top-foot)*((s+1)/4.);slab(b,u+P{2.1*e*std::sin(a),1.05,2.1*e*std::cos(a)},v+P{2.1*e*std::sin(a),1.05,2.1*e*std::cos(a)},.05,.08,Metal);b.rod(u+P{2.1*e*std::sin(a),0,2.1*e*std::cos(a)},u+P{2.1*e*std::sin(a),1.05,2.1*e*std::cos(a)},.03,Metal);}for(int s=1;s<4;++s){const P u=foot+(top-foot)*(s/4.);b.box(u.x-.4,u.x+.4,y,u.y-.4,u.z-1.6,u.z+1.6,Cast);}}
                if(k>0&&!knots[size_t(k)-1].empty()){const Knot* up=nullptr;for(const Knot& q:knots[size_t(k)-1])if(std::abs(q.x-x)<130&&(!up||std::abs(q.x-x)<std::abs(up->x-x)))up=&q;if(up&&d.odds(.6)){const P from{up->x,up->y,up->z+38},here{x,y,zz-26};P q=from;int m=std::max(1,int((here-from).size()/14));for(double w=0;w<=1;w+=.02){const P v=from+(here-from)*w;for(const Piece& e:pieces){const double dx=v.x-e.A.x,dz=v.z-e.A.z,c=std::cos(e.yaw),s=std::sin(e.yaw),u=dx*c-dz*s,g=dx*s+dz*c;if(u>Inset-3&&u<e.L-Inset+3&&g>17&&g<41&&std::abs(v.y-e.A.y)<24)m=0;}}for(int s=1;s<=m;++s){const double w=double(s)/m;P v=from+(here-from)*w;v.y=std::max(land(v.x,v.z)+4.5,v.y);if(s==m)v=here;for(int e:{-1,1}){b.rod(q+P{e*1.5,0,0},v+P{e*1.5,0,0},.22,Metal);b.rod({v.x+e*2.2,land(v.x,v.z)-3,v.z},v+P{e*1.5,-.2,0},.45,Cast);}b.box(v.x-2.6,v.x+2.6,v.y-.8,v.y-.2,v.z-.5,v.z+.5,Cast);if(s==m/2+1){b.box(v.x-2.2,v.x+2.2,v.y+.3,v.y+4.2,v.z-3.4,v.z+3.4,Paint);b.box(v.x-2.3,v.x+2.3,v.y+1.6,v.y+3.2,v.z-3.,v.z+3.,Front);}q=v;}}}
                knots.back().push_back({x,y,zz});}
        }
        // TRACKS: from the pits to the crest, one metre up in ten, turning back at the ends; where a street stands over them they run below it
        int tracks=0,terraces=0,heaps=0,tanks=0;
        for(int r=0;r<3;++r){const double left=-1250+850*r+d.of(-120,120),right=left+d.of(420,760);double x=(left+right)/2,zt=crest(x);while(zt<4300&&land(x,zt)>floorY+70)zt+=20;int way=r%2?1:-1;P p{x,rock(x,zt)+.5,zt};
            for(int s=0;s<900;++s){const P g=fall(p.x,p.z);const double steep=std::max(.02,g.size());if(p.y>highest-30||p.z<crest(p.x)+20)break;const P dn=g*(1/steep),along{dn.z*way,0,-dn.x*way};const double si=std::min(.95,.105/steep),co=std::sqrt(1-si*si);P q=p+(along*co-dn*si)*22;q.y=rockUnder(p+(q-p)*.5,q+(q-p)*.5,5.2)+.3;if((q.x>right&&along.x>0)||(q.x<left&&along.x<0)){way=-way;const P w=p-dn*16;p={w.x,rock(w.x,w.z)+.5,w.z};continue;}
                const char* k=taken.at((p.x+q.x)/2,(p.z+q.z)/2);if(k&&!*k){slab(b,p,q,5.2,2.6,Track);++tracks;if(s%3==1){const P m=p+dn*4.4;b.rod(m-P{0,1,0},m+P{0,3.4,0},.07,Metal);b.box(m.x-.22,m.x+.22,m.y+3.4,m.y+3.5,m.z-.22,m.z+.22,Metal);b.box(m.x-.2,m.x+.2,m.y+3.32,m.y+3.4,m.z-.2,m.z+.2,Shine);}if(s%9==4)b.place(cart,(p+q)*.5,std::atan2(q.x-p.x,q.z-p.z));}
                p=q;}
        }
        // (the tracks are claimed after all three are laid, so that they may cross)
        for(const Solid& s:b.all)if(s.mat==Track)taken.claim(s.c,0,-6,6,-6,6,false);
        // CABLE LINES: ore up, goods down; over a street they hang clear of its roofs
        const auto roof=[&](double x,double z,double z0,double z1,double up){double m=-1e9;for(const Piece& q:pieces){const double dx=x-q.A.x,dz=z-q.A.z,c=std::cos(q.yaw),s=std::sin(q.yaw),u=dx*c-dz*s,v=dx*s+dz*c;if(u>-3&&u<q.L+3&&v>z0&&v<z1)m=std::max(m,q.A.y+up);}return m;};
        for(int r=0;r<5;++r){const double x=-1200+590.*r+d.of(-120,120);double z=crest(x)+30;P last{0,0,0};bool have=false;int s=0;while(z<4300&&land(x,z)>floorY+40){double h=d.of(26,44);const double y=land(x,z);const char* k=taken.at(x,z);if(k&&*k){z+=20;continue;}if(have){bool clear=false;for(;h<110;h+=4){const P to{x,y+h,z};const double sag=(to-last).size()*.02;clear=true;for(double w=.03;w<1&&clear;w+=.03){const P v=last+(to-last)*w;clear=v.y-4*sag*w*(1-w)-4.8>roof(v.x-5,v.z,-6,64,31)&&v.y-4*sag*w*(1-w)-4.8>roof(v.x+5,v.z,-6,64,31);}if(clear)break;}if(!clear){have=false;h=30;}}
                for(int e:{-1,1})for(int g=-1;g<=1;g+=2)b.rod({x+e*4,y-4,z+g*4.},{x+e*1.,y+h,z+g*.8},.28,Metal);for(double q=h*.3;q<h;q+=h*.3)b.box(x-4+3*q/h,x+4-3*q/h,y+q-.12,y+q+.12,z-.15,z+.15,Metal);b.box(x-5.5,x+5.5,y+h,y+h+.7,z-.6,z+.6,Metal);b.box(x-5.5,x+5.5,y-5,y+.5,z-5.5,z+5.5,Cast);if(s%2==0)light(b,{x+4.6,y+.5,z+4.6},-2.2);taken.claim({x,0,z},0,-6,6,-6,6,false);
                const P now{x,y+h,z};if(have){const double L=(now-last).size(),sag=L*.02;for(int e:{-1,1}){P q=last+P{e*5.,0,0};for(int j=1;j<=6;++j){const double w=j/6.;P v=last+(now-last)*w+P{e*5.,-4*sag*w*(1-w),0};b.rod(q,v,.07,Metal);if((j+s)%3==e+1){b.rod(v,v-P{0,2.4,0},.06,Metal);b.loft(v.y-4.4,v.y-2.4,{v.x,v.z,.9,1.3,.2},{v.x,v.z,1.1,1.6,.2},Paint);}q=v;}}}
                last=now;have=true;++s;z+=d.of(120,210);}}
        // TERRACES between the streets: a wall with rooms in it, a row of houses, a path, and floor as far as into the recesses of their doors; thick in the middle of the city, single ones at its edge
        std::vector<P> row_;
        struct Down {P from;unsigned short now;};std::vector<Down> downs;      // from the end of a terrace, at its back where it is level with the rock, somebody goes down to what lies below it
        P end_,left_,right_;const auto terrace=[&](double x,double z,double L,double inset)->bool{const double y=land(x,z);const P g=fall(x,z);const double steep=g.size();if(steep<.1||steep>.85)return false;const double yaw=std::atan2(g.x,g.z),c=std::cos(yaw),sn=std::sin(yaw);const P o{x,0,z};if(!taken.claim(o,yaw,inset,L-inset,2,25,true))return false;
            double y0=-1e9,lo_=1e9,hi_=-1e9;for(double q=0;q<=L;q+=L/6){y0=std::max(y0,land(x+q*c,z-q*sn));const double w=land(x+q*c+24*sn,z-q*sn+24*c);lo_=std::min(lo_,w);hi_=std::max(hi_,w);}y0+=.3;const double H=y0-lo_,h=y0-hi_;if(H>34||h<1)return false;double low_=lo_;for(double q=0;q<=L;q+=L/6)low_=std::min(low_,land(x+q*c+40*sn,z-q*sn+40*c));{const auto on=[&](double q,double g){return P{x+q*c+g*sn,0,z-q*sn+g*c};};y0=rockUnder(on(0,1),on(L,1),2)+.2;for(double g:{8.,16.,24.,32.,40.})for(double q=0;q<=L;q+=3){const P v=on(q,g);const double w=rock(v.x,v.z);if(g<=24)y0=std::max(y0,w+.2);low_=std::min(low_,w);}}const double base=y0-low_+4;taken.claim(o,yaw,-1,L+1,-1,25,false);++terraces;now_=(unsigned short)(1+pieces.size()+size_t(std::max(0.,(x+1700)/170))*40+size_t(std::max(0.,(crestY-y)/60)));
            b.at={x,y0,z};b.yaw=yaw;const int rows=std::min(4,int((h-1.2)/Storey));b.box(0,L,-base,0,-1,rows>0?22.2:24,Cast);b.box(-.3,L+.3,0,.14,-1,23.4,Deck);for(const auto& [mid,wide]:{std::pair{19.2,3.6},std::pair{13.2,2.4}})stand(b.at+b.turn({0,0,mid}),b.at+b.turn({L,0,mid}),wide,.14);b.box(-.4,L+.4,-1,.0,22,24.4,Trim);if(rows>0)b.box(0,L,-base,-1-rows*Storey,22,24,Cast);
            {int i=0;const int bays=int(L/Bay);while(i<bays){const bool open=d.odds(.30);const int m=std::min(bays-i,open?1+int(d.of(0,1.9)):2+int(d.of(0,3.9)));
                if(open)for(int j=i;j<i+m;++j)for(int k=0;k<rows;++k){const double q=d.of(0,1);b.place(cell[k==rows-1&&q<.25?5:q<.52?7:q<.88?8:2],{(j+.5)*Bay,-1-(k+1)*Storey,24});}
                else{const double out=std::min(12.,(H+4)*.75),mid_=(i+m*.5)*Bay,top=-d.of(1.3,2.6);if(rows>0)b.box(i*Bay,(i+m)*Bay,-1-rows*Storey,-1,22,23.9,Cast);b.loft(-base,top,{mid_,23.9+out*.5,m*Bay*.5+d.of(.5,2.5),out*.5+.4,1.5},{mid_,24.3,std::max(1.,m*Bay*.5-d.of(.8,2.4)),.8,.4},Dust);}
                i+=m;}}for(int i=0;i<=int(L/Bay);i+=2)b.loft(-base,-.9,{i*Bay,24.3,.7,1.9,.1},{i*Bay,23.9,.5,.8,.1},Cast);
            double p=d.of(0,5);for(int tries=0;tries<14&&p<L-11;++tries){const size_t i=size_t(d.of(0,double(low.size())-.01));if(lowW[i]>L-p)continue;set(b,low[i],{p,.14,15.4-d.of(0,2.8)});p+=lowW[i]+(d.odds(.3)?d.of(2,7):.2);++built;}
            b.box(0,L,.1,1.1,23.1,23.4,Wall);light(b,{L*d.of(.2,.8),.14,21.4},M_PI);if(d.odds(.15))person(b,"suit",d.of(2,L-2),.14,20,M_PI/2);if(d.odds(.3))b.place(crate,{d.of(4,L-4),.14,19.4},.2);for(double q=L*d.of(.08,.45);q<L-2;q+=d.of(12,38)){const double y=-d.of(1.1,std::clamp(h*.55,1.3,5.)),o=d.of(.6,1.3),r=d.of(.2,.34);const int u=hueAt(b.at+b.turn({q,y,24}));b.rod({q,y-.4,24.0},{q,y,24+o},.05,Metal);b.box(q-r-.06,q+r+.06,y-.04,y+.08,23.7+o,24.2+o,Metal);b.box(q-r,q+r,y-.08,y-.04,23.75+o,24.15+o,u==1?Ember:u==2?Frost:u==3?Front:Shine);}b.rod({0,3.7,15.75},{p-.4,3.7,15.75},.13,Metal);b.rod({0,3.35,15.7},{p-.4,3.35,15.7},.08,Paint);b.at={0,0,0};b.yaw=0;
            {const auto down=[&](double q,double g){const double X=x+q*c+g*sn,Z=z-q*sn+g*c;return P{X,rock(X,Z)+.55,Z};};const int parts=std::max(1,int(std::lround(L/12)));for(int i=0;i<parts;++i){const double q=L*(i+.5)/parts;P a=down(q,23);for(double g:{34.,45.,56.}){const P e=down(q,g);const char* k=taken.at(e.x,e.z);if(k&&*k)break;slab(b,a,e,L/parts/2+.15,3,g<40?Track:Dust);a=e;}
                    if(i%2==0){const P l=down(q,27.5);const char* k=taken.at(l.x,l.z);if(!k||!*k)light(b,l,yaw+M_PI);}}}
            end_={x+L*c,0,z-L*sn};left_={x+20*sn,y0+.12,z+20*c};right_={x+L*c+20*sn,y0+.12,z-L*sn+20*c};row_.push_back({x+L/2*c+14*sn,y0,z-L/2*sn+14*c});
            if(d.odds(.9))downs.push_back({{x+(L+1.8)*c+sn,y0+.12,z-(L+1.8)*sn+c},now_});return true;};
        // a lane: level with both ends, never under the ground, a rail on the open side, a lamp every 24 m
        const auto laid=[&](P a,P c,double half){std::vector<P> way;const double run=std::hypot(c.x-a.x,c.z-a.z),most=seat::Stair*1.01;if(run<1.5||run>170||std::abs(c.y-a.y)>most*run)return way;const int n=std::max(1,int(run/8));way.resize(size_t(n)+1);for(int i=0;i<=n;++i)way[size_t(i)]=a+(c-a)*(double(i)/n);
            {std::vector<double> top(size_t(n)+1,-1e300);for(int i=0;i<n;++i){const double y=rockUnder(way[size_t(i)],way[size_t(i)+1],half)+.12;for(int e:{0,1})top[size_t(i+e)]=std::max(top[size_t(i+e)],y);}for(int i=1;i<n;++i)way[size_t(i)].y=std::max(way[size_t(i)].y-3,top[size_t(i)]);}
            for(int i=1;i<n;++i)way[size_t(i)].y=std::max(way[size_t(i)].y,way[size_t(i)-1].y-.3*run/n);for(int i=n-1;i>0;--i)way[size_t(i)].y=std::max(way[size_t(i)].y,way[size_t(i)+1].y-.3*run/n);      // where the rock falls faster, the lane lies on a dam
            for(int i=0;i<n;++i)if(std::abs(way[size_t(i)+1].y-way[size_t(i)].y)>most*run/n)way.clear(),i=n;return way;};      // a hump of rock before its end: no way for feet
        int lanes_=0;const auto lay=[&](const std::vector<P>& way,double half){double dark=16;for(size_t i=1;i<way.size();++i){const P p1=way[i-1],q=way[i],g=fall(q.x,q.z);const double m=std::max(.05,g.size());const P out{g.x/m*(half-.2),0,g.z/m*(half-.2)};walk(b,p1,q,half);b.rod(p1+out+P{0,1.05,0},q+out+P{0,1.05,0},.035,Metal);b.rod(q+out,q+out+P{0,1.05,0},.035,Metal);dark+=(q-p1).size();if(dark>24)dark=0,light(b,q-out*.9,std::atan2(g.x,g.z));}lanes_+=!way.empty();};
        const auto lane=[&](P a,P c){lay(laid(a,c,2.1),2.1);};
        // THE OPEN CUT: on the free side of the upper city the ore lies in the wall itself. Benches along the slope, each with its rail, lamps and loaders; waste goes over the edge
        {int laid=0,faces_=0;const double side=hearts[0].x>hx?1:-1;for(double e:{side,-side}){const double xc=hearts[0].x+e*(hearts[0].sx*1.25+d.of(210,300)),wide=d.of(230,330),y0=crestY-(crestY-floorY)*d.of(.10,.16);const int steps=6+int(d.of(0,2.99));double y=y0;Dice cut_(8800u+(e>0?1u:0u));std::fprintf(stderr,"rim-city PIT at %.0f %.0f %.0f wide %.0f steps %d\n",xc,y0,line(xc,y0),wide,steps);
            for(int j=0;j<steps;++j){const double w=wide*(1-.45*std::pow((j-steps*.45)/(steps*.6),2))*d.of(.7,1.1),next=y-d.of(16,40);P was;bool have=false;int run=0;for(double x=xc-w+d.of(-30,30);x<=xc+w;x+=22){const double yy=y+5*std::sin(x*.011+j),z=line(x,yy);const char* k=taken.at(x,z);if(z>4100||z<crest(x)+25||(k&&*k)){have=false;continue;}const P p{x,yy+.6,z};
                    if(have&&std::abs(p.z-was.z)<30){bool step_=false;{const double X=(was.x+p.x)/2,Y=(was.y+p.y)/2-.35,Zi=(was.z+p.z)/2,low_=j+1<steps?next+5*std::sin(X*.011+j+1):Y-22.,zn=line(X,low_),deep=std::clamp(zn-Zi-9,7.,46.)+2.6*std::sin(X*.047+j*1.9)+1.3*std::sin(X*.13+j)+cut_.of(-.5,.5),yaw=std::atan2(-(p.z-was.z),p.x-was.x),L=(p-was).size();const double foot=std::min(low_,land(X,Zi+deep+5))-5;const char* q=taken.at(X,Zi+deep);if(!(q&&*q)&&Zi+deep<4090&&Y-foot>6){const double h=Y-foot,lean=std::min(6.,h*cut_.of(.12,.24));b.at={X,0,Zi};b.yaw=yaw;b.loft(foot,Y,{0,(deep+lean-9)/2,L/2+4.6,(deep+lean+9)/2,1.2},{cut_.of(-.3,.3),(deep-9)/2,L/2+3.9,(deep+9)/2,.5},Face);if(cut_.odds(.34)){const double x0=cut_.of(-L*.4,L*.4),o=1.9,r=cut_.of(.35,.6);b.rod({x0,Y-.3,deep-.6},{x0,Y+1.1,deep+o},.06,Metal);b.box(x0-r-.06,x0+r+.06,Y+1.02,Y+1.16,deep+o-.4,deep+o+.3,Metal);b.box(x0-r,x0+r,Y+.96,Y+1.02,deep+o-.34,deep+o+.24,cut_.odds(.7)?Frost:Ember);}for(int r=0;r<3;++r)if(cut_.odds(.55)){const double x0=cut_.of(-L*.45,L*.45),a=cut_.of(1.2,4.4),t=foot+h*cut_.of(.30,.85);b.loft(foot-1,t,{x0,deep+lean*.7,a*1.7,a*1.25,.4},{x0+cut_.of(-.8,.8),deep-.4,a*.6,a*.5,.3},Face);}if(cut_.odds(.6)){const double x0=cut_.of(-L*.4,L*.4),a=cut_.of(3,8),t=foot+6+a*.55;b.loft(foot-2,t,{x0,deep+lean+1,a*1.9,a*1.5,a*.8},{x0,deep-.6,a*.25,a*.2,.1},Spoil);}b.at={0,0,0};b.yaw=0;step_=true;++faces_;for(double g=0;g<=deep-13;g+=6)taken.claim({X,0,Zi+g},yaw,-L/2,L/2,-3,3,false);}}slab(b,was,p,7,step_?.9:7,Track);const P t=(p-was).unit(),o{-t.z*(t.x>0?1:-1),0,std::abs(t.x)};for(double g:{1.2,2.8})slab(b,was+o*g+P{0,.16,0},p+o*g+P{0,.16,0},.06,.14,Metal);++laid;const P m=(was+p)*.5;
                        if(d.odds(.42)){const double r=d.of(7,17),X=m.x+d.of(-6,6),Z=m.z+6+r*.55,g=land(X,Z),top=std::min(m.y-.6,g+r*.62),R=(top-g+14)/.68;if(top>g+1.5&&!step_){b.loft(g-14,top,{X,Z,R,R*1.15,R*.58},{X,Z-r*.3,r*.16,r*.12,r*.08},Spoil);taken.claim({X,0,Z},0,-r,r,-r*.5,r,false);}}
                        if(d.odds(.09)){const double hy=m.y+d.of(9,15);b.rod(m-o*6,{m.x-o.x*6,hy,m.z-o.z*6},.14,Metal);const P l{m.x-o.x*5,hy+.1,m.z-o.z*5};b.box(l.x-.7,l.x+.7,l.y,l.y+.2,l.z-.5,l.z+.5,Metal);b.box(l.x-.6,l.x+.6,l.y-.06,l.y,l.z-.4,l.z+.4,Frost);}
                        if(run%2==0)light(b,m-o*5.4,0);if(d.odds(.16))b.place(digger,m-o*2.2,(t.x>0?1:-1)*M_PI/2+d.of(-.5,.5));else if(d.odds(.34))for(int q=0;q<2+int(d.of(0,2.9));++q)b.place(wagon,m+o*2.+t*(4.8*q-5),std::atan2(-t.z,t.x),1,1,1,unsigned(d.of(0,1)*1e6));if(d.odds(.12))person(b,"suit",m.x-o.x*3,m.y+.02,m.z-o.z*3,d.of(0,6.2));
                        for(double q=0;q<=1;q+=.25){const P v=was+(p-was)*q;taken.claim({v.x,0,v.z},0,-6,6,-9,9,false);}}
                    was=p;have=true;++run;}
                y=next;}
            }std::fprintf(stderr,"rim-city cut: %d pieces of bench, %d with a face\n",laid,faces_);}
        // side lanes: from the haulway along the slope at one height, house against house while the city is dense, thinning out to nothing
        for(double y=highest-45;y>floorY+60;y-=d.of(21,30))for(int e:{-1,1}){double x=hx+e*d.of(20,26);int fails=0;P last{hx+e*19,0,line(hx+e*19,y)};{size_t i=0;while(i+2<haul.size()&&haul[i+1].z<last.z)++i;const double u=std::clamp((last.z-haul[i].z)/std::max(1.,haul[i+1].z-haul[i].z),0.,1.);last.y=haul[i].y*(1-u)+haul[i+1].y*u;}while(std::abs(x-hx)<1500&&fails<40){const double D=dense(x,y);if(D<.015){x+=e*40;continue;}const bool lone=D<.24;if(!d.odds(lone?.10+2.2*D:std::min(.98,.42+1.1*D))){x+=e*(lone?d.of(22,75):d.of(10,38)/(.4+D));continue;}
            const double L=6*std::floor(lone?d.of(2.99,3.99):d.of(3,5.9+3*D)),xs=e>0?x:x-L,z=line(xs,y);if(z>4200||z<crest(xs)+25){x+=e*30;++fails;continue;}if(terrace(xs,z,L,9)){x=e>0?end_.x+.1:xs-.1;fails=0;lane(last,e>0?left_:right_);last=e>0?right_:left_;}else{x+=e*12;++fails;}}}
        // DOWN from the terraces, now that everything else lies: to the next thing below, round what is steeper than stairs. A way that would end on bare rock, cross a house or need a high dam is not built
        {int none=0,high=0,crossed=0;for(const Down& w:downs){P to=w.from;bool out=false,there=false;for(int i=0;i<40&&!there;++i){const P g=fall(to.x,to.z);const double m=g.size();if(m<.05)break;to=to+g*(6/m);const char* k=taken.at(to.x,to.z);if(!k)break;out|=!*k;there=out&&*k;}if(!there){++none;continue;}
            const auto way=seat::street([&](double x,double z){return rock(x,z);},{w.from.x,w.from.y,w.from.z},{to.x,rock(to.x,to.z)+.15,to.z},1.2,.5,[&](double x,double z){const char* k=taken.at(x,z);return (!k||*k)&&std::hypot(x-w.from.x,z-w.from.z)>28&&std::hypot(x-to.x,z-to.z)>20;});bool good=true;std::vector<P> at;for(const auto& q:way.at){const P v{q.x,q.y,q.z};const char* k=taken.at(v.x,v.z);if(v.y-rock(v.x,v.z)>4)good=false,++high;else if((!k||*k)&&std::hypot(v.x-w.from.x,v.z-w.from.z)>30&&std::hypot(v.x-to.x,v.z-to.z)>22)good=false,++crossed;if(!good)break;at.push_back(v);}
            if(good)now_=w.now,lay(at,1.2);}std::fprintf(stderr,"rim-city downs: %zu; not built: %d end on bare rock, %d on a high dam, %d cross something\n",downs.size(),none,high,crossed);}
        // the patches of sun: where most rows lie, at least 280 m apart
        std::sort(row_.begin(),row_.end(),[&](P a,P c){return dense(a.x,a.y)>dense(c.x,c.y);});for(const P& r:row_){bool far=true;for(const P& s:spots)far&=(r-s).size()>280;if(far)spots.push_back(r);if(spots.size()==8)break;}
        {const moon::Site ground(at.lat,at.lon,at.zero);for(const P& s:spots)yard(ground,s);}
        // TANKS of water, oxygen and metal powder, on pads cut into the slope
        for(int s=0;s<700&&tanks<46;++s){const double x=d.of(-1600,1600),z=d.of(0,3500),y=land(x,z);if(z<crest(x)+30||!d.odds(.15+.8*dense(x,y)))continue;const P g=fall(x,z);const double yaw=std::atan2(g.x,g.z),r=d.of(3.5,8.5);const int n=2+int(d.of(0,3.99));const double L=n*(2*r+2);if(g.size()>.7||!taken.claim({x,0,z},yaw,-2,L+2,-2,2*r+6,true))continue;taken.claim({x,0,z},yaw,-2,L+2,-2,2*r+6,false);++tanks;const double c=std::cos(yaw),sn=std::sin(yaw);double y0=-1e9;for(double q=0;q<=L;q+=L/4)y0=std::max(y0,land(x+q*c,z-q*sn));
            b.at={x,y0+.3,z};b.yaw=yaw;b.box(0,L,-(2*r+4)*g.size()-14,0,-1,2*r+4,Cast);const bool ball=d.odds(.45);const int mat=d.odds(.6)?Metal:Silver;for(int i=0;i<n;++i){const double q=(i+.5)*(2*r+2);if(ball){b.drum(q,r+1.5,0,r*.9,r*.55,r*.55,Cast);b.dome(q,r+1.5,r*1.1,r*2.1,r,r,.3,mat);b.loft(r*.35,r*1.12,{q,r+1.5,r*.62,r*.62,r*.36},{q,r+1.5,r*.98,r*.98,r*.57},mat);b.ring(q,r+1.5,r*1.0,r*1.12,r*1.12,r*1.12,.9,Metal);}else{const double h=r*d.of(1.6,3);b.drum(q,r+1.5,0,h,r,r,mat);b.dome(q,r+1.5,h,h+r*.35,r,r*.35,.3,mat);for(double w=2;w<h;w+=2.4)b.ring(q,r+1.5,w,w+.15,r+.12,r+.12,.2,Metal);b.box(q-r-.02,q+r+.02,h*.72,h*.8,r+1.5-.4,r+1.5+.4,Paint);}
                if(i)b.rod({q-2*r-2,1,2*r+3},{q,1,2*r+3},.25,Metal);}b.rod({L,1,2*r+3},{L+14,-14*g.size(),2*r+16},.25,Metal);light(b,{L*d.of(.2,.8),0,2*r+3.6},M_PI);b.at={0,0,0};b.yaw=0;}
        {const auto yard=[&](double x,double z){return land(x,z);};b.box(hx-70,hx+70,mine.y-14,mine.y+2,mine.z-60,mine.z+70,Cast);taken.claim({hx,0,mine.z},0,-74,74,-60,74,false);
            for(int i=0;i<3;++i){const double x=hx-46+46*i,z=mine.z+26-9*(i%2),H=d.of(62,104),y=mine.y+2;for(int e:{-1,1})for(int g:{-1,1}){b.rod({x+e*11,y,z+g*11},{x+e*3,y+H,z+g*3},.75,Metal);for(int s=0;s<7;++s){const double u=s/7.,v=(s+1)/7.,p=11-8*u,q=11-8*v;b.rod({x+e*p,y+H*u,z+g*p},{x-e*q,y+H*v,z+g*q},.28,Metal);b.rod({x+e*p,y+H*u,z+g*p},{x+e*q,y+H*v,z-g*q},.28,Metal);}}b.box(x-6,x+6,y+H,y+H+7,z-6,z+6,Paint);b.box(x-2,x+2,y+H+7,y+H+7.5,z-2,z+2,Metal);b.drum(x,z,y+H+7.5,y+H+9.2,.9,.9,Beacon);b.box(x-9,x+9,y,y+11,z-9,z+9,Wall);b.rod({x,y+H+3,z-6},{x,y+14,z-52},.12,Metal);b.box(x-7,x+7,y,y+13,z-62,z-48,Wall);}
            for(int e:{-1,1})for(int i=0;i<3;++i){const double x=hx+e*(112+i*74),z=mine.z+d.of(-30,40),y=yard(x,z);const size_t k=size_t(d.of(0,double(hall.size())-.01));b.box(x-32,x+32,y-10,y+1.2,z-28,z+14,Cast);set(b,hall[k],{x,y+1.2,z},0);taken.claim({x,0,z},0,-36,36,-30,40,false);const P p{x-e*30,y+14,z-10},q{x-e*78,(i?yard(x-e*74,z):mine.y)+26,z-10};slab(b,p,q,2.2,3.4,Metal);b.rod({(p.x+q.x)/2,yard((p.x+q.x)/2,z-10)-3,z-10},(p+q)*.5,.5,Metal);}
            for(int i=0;i<9;++i){const double a=-1.25+2.5*i/8.+d.of(-.08,.08),R=d.of(260,520),r=d.of(48,120),x=mine.x+R*std::sin(a),z=std::min(4480.,mine.z+R*std::cos(a)*.8),g=yard(x,z),top=g+r*.62;b.loft(g-30,top,{x,z,(top-g+30)/.66,(top-g+30)/.66,(top-g+30)/.66*.58},{x,z,r*.10,r*.10,r*.05},Spoil);taken.claim({x,0,z},0,-r,r,-r,r,false);if(i%2==0){const P from{mine.x+70*std::sin(a),mine.y+18,mine.z+60*std::cos(a)},to{x,top+8,z};slab(b,from,to,1.8,2.6,Metal);for(double u=.25;u<.95;u+=.25){const P m=from+(to-from)*u;b.rod({m.x,yard(m.x,m.z)-4,m.z},m,.45,Metal);}b.drum(x,z,top+8,top+9,.6,.6,Beacon);}}}
        // SPOIL: thrown down the slope where the streets end and below the tracks, lying as steep as dust lies
        std::vector<P> way;for(const Solid& s:b.all)if(s.mat==Track)way.push_back(s.c);
        for(int s=0;s<900&&heaps<44&&!way.empty();++s){const P w=way[size_t(d.of(0,double(way.size())-.01))],f0=fall(w.x,w.z),d0=f0*(1/std::max(.05,f0.size()));const double off=d.of(24,44),x=w.x+d0.x*off,z=w.z+d0.z*off,y=land(x,z);const double D=dense(x,y);if(z<crest(x)+40||d.odds(D*1.6))continue;const P g=fall(x,z);const double r=d.of(12,26);if(g.size()>.6||!taken.claim({x,0,z},0,-r,r,-r,r,true))continue;taken.claim({x,0,z},0,-r,r,-r,r,false);++heaps;const P dn=g*(1/std::max(.05,g.size()));for(int j=0;j<4;++j){const P c{x+dn.x*r*.55*j+d.of(-.2,.2)*r,0,z+dn.z*r*.55*j+d.of(-.2,.2)*r};const double q=r*(1-.12*j),top=land(c.x,c.z)+q*(.42-.05*j),base=land(c.x,c.z)-q*.9;const double R=(top-base)/.68;b.loft(base,top,{c.x,c.z,R,R,R*.58},{c.x,c.z,1.5,1.5,.8},Spoil);}
            {const double a=std::atan2(dn.x,dn.z),px=x-dn.x*(r+7),pz=z-dn.z*(r+7);double top=-1e9;for(double e:{-4.,0.,4.})for(double q:{-4.,0.,4.})top=std::max(top,land(px+e,pz+q));b.box(px-5.5,px+5.5,top-6,top+.25,pz-5.5,pz+5.5,Spoil);b.place(digger,{px,top+.25,pz},a+d.of(-.6,.6));if(d.odds(.5))light(b,{px+4.6,top+.25,pz-4.6},a);}}
        std::fprintf(stderr,"rim-city lanes: %d\n",lanes_);std::fprintf(stderr,"rim-city fill: %d slabs of track, %d terraces, %d groups of tanks, %d heaps\n",tracks,terraces,tanks,heaps);now_=0;
        // THE CREST: towers in full sun, works behind it, and the masts of the mirrors
        for(double x=-1500;x<1500;x+=d.of(70,190)){const double z=crest(x)-d.of(10,60),y=land(x,z)-1;if(!d.odds(.12+.9*dense(x,y-.2*(crestY-floorY))))continue;if(std::abs(x-hx)<70)continue;if(d.odds(.4)){const int i=int(d.of(0,double(high.size())-.01));b.box(x-20,x+20,y-14,y+2,z-20,z+20,Cast);set(b,high[size_t(i)],{x,y+2,z},d.of(0,6.28));}else{const int i=int(d.of(0,double(hall.size())-.01));b.box(x-32,x+32,y-16,y+1.5,z-26,z+8,Cast);set(b,hall[size_t(i)],{x,y+1.5,z},d.odds(.5)?0:M_PI);}}
        Build knit;const auto lace=[&](P a,P c,double r,int m){knit.rod(a,c,r,m);LaceSet& s=laces.back();for(const P& q:{a,c}){s.lo={std::min(s.lo.x,q.x-r),std::min(s.lo.y,q.y-r),std::min(s.lo.z,q.z-r)};s.hi={std::max(s.hi.x,q.x+r),std::max(s.hi.y,q.y+r),std::max(s.hi.z,q.z+r)};}s.rod.push_back({a,c,r});};
        for(double x=-1560;x<1600;x+=d.of(70,150)){const double z=crest(x)-d.of(60,230),y=land(x,z),H=d.of(300,640)*(1-.35*std::abs(x)/1600),w=d.of(26,44),h=w*d.of(.8,1.3);laces.push_back({});masts.push_back({{x,y+H,z},w,h});masts.push_back({{x+d.of(-2,2),y+H*.62,z+9},w*.8,h*.8});masts.push_back({{x+d.of(-2,2),y+H*.40,z+14},w*.8,h*.8});for(double q:{H*.33,H*.8,H+h+3}){b.drum(x,z,y+q,y+q+1.3,q>H?.9:.6,q>H?.9:.6,Beacon);}lace({x,y+H-4,z},{x,y+H+h+3,z},.45,Banded);const double t=H*.028+2;b.loft(y-10,y+16,{x,z,t*2.6,t*2.6,t},{x,z,t*1.9,t*1.9,t*.8},Cast);const int legs=3;for(int i=0;i<legs;++i){const double a=2*M_PI*i/legs+x;P q{x+t*1.6*std::cos(a),y+10,z+t*1.6*std::sin(a)},c{x+1.6*std::cos(a),y+H-4,z+1.6*std::sin(a)};lace(q,c,.6+H*.0022,Banded);for(int s=0;s<int(H/46);++s){const double v=double(s)/int(H/46),v2=double(s+1)/int(H/46);const double a2=a+2*M_PI/legs;const P q2{x+t*1.6*std::cos(a2),y+10,z+t*1.6*std::sin(a2)},c2{x+1.6*std::cos(a2),y+H-4,z+1.6*std::sin(a2)};lace(q+(c-q)*v,q2+(c2-q2)*v2,.34+H*.0006,Banded);lace(q+(c-q)*v2,q2+(c2-q2)*v2,.34+H*.0006,Banded);}
                const double r=H*.55;const P foot{x+r*std::cos(a),land(x+r*std::cos(a),z+r*std::sin(a)),z+r*std::sin(a)};lace(foot,{x,y+H*.82,z},.14,Metal);b.box(foot.x-3,foot.x+3,foot.y-6,foot.y+1.5,foot.z-3,foot.z+3,Cast);}
            aims.push_back({0,0,0});aims.push_back({0,0,0});aims.push_back({0,0,0});}
        // the floor: pads for ships and the road to the pits
        for(int i=0;i<5;++i){const double x=-900+430.*i+d.of(-90,90);double z=cz;while(z<4200&&land(x,z)>floorY+60)z+=20;z+=d.of(120,420);const double y=land(x,z);b.drum(x,z,y-8,y+1.6,46,46,Cast);b.drum(x,z,y+1.6,y+1.75,44,44,Deck);b.ring(x,z,y+1.75,y+1.8,31,31,1.4,Paint);for(int k=0;k<9;++k)light(b,{x+43*std::cos(k*.698),y+1.7,z+43*std::sin(k*.698)});if(i%2==0){set(b,hall[size_t(i)],{x+90,y+.5,z-30},.4*i);b.box(x+55,x+125,y-8,y+.5,z-60,z-20,Cast);}}
        const auto lamps_=[&]{lampIn.clear();for(const auto& q:f.part){bool l=false;for(const Solid& s:q.solid)l|=lamp(s.mat);for(const Copy& c:q.copy)l|=lampIn[size_t(c.part)]!=0;lampIn.push_back(l);}};
        loom.compile(laces);root=f.add(b.take());panes=g.add(glass.take());netRoot=net.add(knit.take());treadRoot=treads.add(tread.take());Forest::bare=was;lamps_();spread();{Build n;for(size_t i=0;i<gang.size();++i)person(n,gang[i][4]==4?"suitclimb":gang[i][4]==5?"suitpush":gang[i][4]==6?"suitsit":gang[i][4]==1?"suitrail":gang[i][4]==2||(gang[i][4]==0&&i%4==1)?"suitcarry":"suit",gang[i][0],gang[i][1],gang[i][2],gang[i][3]);}
        indexSources();
        // each mirror serves one place on an open street edge to which its beam finds a free way through the finished city and over the ground; none is served twice while others are left
        given.assign(masts.size(),0);slide.assign(masts.size(),P{0,0,0});for(size_t k=0;k<spots.size();++k){std::vector<std::pair<double,size_t>> near;for(size_t i=0;i<masts.size();++i)if(!given[i])near.push_back({(masts[i].at-spots[k]).size(),i});std::sort(near.begin(),near.end());int n=0;for(const auto& q:near){if(n==3)break;const size_t i=q.second;const P m=spots[k]+P{0,3,0},w=masts[i].at-m;const double r=w.size();bool clear=true;for(double u=.03;u<.98&&clear;u+=.01){const P p=m+w*u;clear=land(p.x,p.z)<p.y-1;}if(!clear)continue;aims[i]=m;given[i]=1;++n;}std::fprintf(stderr,"rim-city PATCH %zu at %.0f %.0f %.0f: %d mirrors\n",k,spots[k].x,spots[k].y,spots[k].z,n);}
        {std::vector<int> served(pieces.size()*3,0);int free=0,ground=0;for(size_t i=0;i<masts.size();++i){if(given[i])continue;const P a=masts[i].at;std::vector<std::pair<double,int>> order;for(int j=0;j<int(pieces.size())*3;++j){const Piece& q=pieces[size_t(j/3)];const P m=q.A+P{q.L*(.2+.3*(j%3))*std::cos(q.yaw),0,-q.L*(.2+.3*(j%3))*std::sin(q.yaw)};order.push_back({std::abs(m.x-a.x)+(m-a).size()*.3+served[size_t(j)]*5000+rnd(j,int(i),91)*900,j});}std::sort(order.begin(),order.end());
            aims[i]=a+P{0,40,400};for(const auto& o:order){const int j=o.second;const Piece& q=pieces[size_t(j/3)];const double x=q.L*(.2+.3*(j%3)),z=q.W-9,c=std::cos(q.yaw),s=std::sin(q.yaw);const P m{q.A.x+x*c+z*s,q.A.y+1.2,q.A.z-x*s+z*c},w=a-m;const double r=w.size();bool clear=true;for(double u=.02;u<.98&&clear;u+=.01){const P k=m+w*u;clear=land(k.x,k.z)<k.y-1;}if(!clear)continue;++ground;
                civ::Found h;h.t=r-masts[i].w-masts[i].h-4;if(f.trace(root,m,w*(1/r),1e-3,h,true))continue;aims[i]=m;slide[i]=P{c,0,-s}*14;++served[size_t(j)];++free;std::fprintf(stderr,"rim-city BEAM mast %zu to level %d: %.1f %.1f %.1f, %.0f m\n",i,q.k,m.x,m.y,m.z,r);break;}}
            std::fprintf(stderr,"rim-city beams: %d of %zu mirrors have a free way to a street (%d ways over the ground were tried)\n",free,masts.size(),ground);}
        const auto& e=f.part[size_t(root)].box;lo=e.lo;hi=e.hi;
        // SEAT_TREE=FILE: the finished bodies, the panes and the masts as one tree, turned into the axes of place.txt, for the walls that places/seat/seat writes
        if(const char* file=std::getenv("SEAT_TREE")){Forest w=f;Build top;top.place(root,{0,0,0},spin);const auto join=[&](const Forest& o,int r){const int n=int(w.part.size());for(auto p:o.part){for(auto& c:p.copy)c.part+=n;w.part.push_back(std::move(p));}top.place(r+n,{0,0,0},spin);};join(g,panes);join(net,netRoot);join(treads,treadRoot);const int whole=w.add(top.take());
            if(std::FILE* o=std::fopen(file,"wb")){const auto put=[&](const auto& v){using T=typename std::decay_t<decltype(v)>::value_type;const size_t n=v.size(),one=sizeof(T);std::fwrite(&n,8,1,o);std::fwrite(&one,8,1,o);if(n)std::fwrite(v.data(),one,n,o);};const size_t n=w.part.size(),r=size_t(whole);std::fwrite("RIMTREE1",8,1,o);std::fwrite(&n,8,1,o);std::fwrite(&r,8,1,o);size_t s=0,c=0;for(const auto& p:w.part){put(p.solid);put(p.copy);put(p.node);put(p.order);std::fwrite(&p.box,sizeof p.box,1,o);s+=p.solid.size();c+=p.copy.size();}std::fclose(o);std::fprintf(stderr,"rim-city TREE %zu parts, root %zu, %zu bodies, %zu copies, box %zu\n",n,r,s,c,sizeof(w.part[0].box));}}
        for(int k=0;k<levels;++k)std::fprintf(stderr,"rim-city LEVEL %d y %.1f pieces %d\n",k,ys[size_t(k)],count[size_t(k)]);
        // RIM_CLEAR=1: what stands in the walking lanes of the glass streets that should be free from end to end
        if(getenv("RIM_CLEAR"))for(size_t i=0;i<pieces.size();++i){const Piece& q=pieces[i];const double c=std::cos(q.yaw),s_=std::sin(q.yaw);std::map<const Solid*,int> seen;for(double z:{24.6,25.6,26.6,31.4,32.4,33.4,23.1,27.8,30.2,34.9})for(double y:{.7,1.5,2.3,3.0,5.6,7.5,11.,14.5}){const bool lane=y<3.1&&z!=23.1&&z!=27.8&&z!=30.2&&z!=34.9;if(!lane&&y<5)continue;const double in=inset(q.yaw,0)+1;const P o{q.A.x+in*c+z*s_,q.A.y+y,q.A.z+z*c-in*s_},d{c,0,-s_};double from=0;for(int k=0;k<90;++k){civ::Found h;h.t=q.L-in-inset(q.yaw,1)-1;if(h.t<5)break;if(!f.trace(root,o,d,from,h))break;if((lane||h.what->mat==Wall||h.what->mat==Cast||h.what->mat==Dust||h.what->mat==Track)&&!seen[h.what]++){const Solid& w=*h.what;std::fprintf(stderr,"rim-city BLOCKED street %zu level %d x %.1f z %.1f y %.1f mat %d kind %d half %.2f %.2f %.2f owner %u name %u\n",i,q.k,h.t+in,z,y,int(w.mat),int(w.kind),w.h.x,w.h.y,w.h.z,unsigned(h.owner),unsigned(w.name));}from=h.t+.3;}}}
        if(getenv("RIM_CLEAR"))for(const Piece& q:pieces){const double in0=inset(q.yaw,0),in1=inset(q.yaw,1),c=std::cos(q.yaw),s_=std::sin(q.yaw);if(q.L<in0+in1+18)continue;for(double l:{in0-4.9,q.L-in1+4.9}){std::map<const Solid*,int> seen;for(double g:{-.6,0.,.6})for(double y:{.6,1.3,2.0})for(int way=0;way<2;++way){const double x=l+g,z=way?29.:50.;const P o{q.A.x+x*c+z*s_,q.A.y+y,q.A.z+z*c-x*s_},v{way?s_:-s_,0,way?c:-c};civ::Found h;h.t=21;if(f.trace(root,o,v,0,h)&&!seen[h.what]++){const Solid& w=*h.what;std::fprintf(stderr,"rim-city LOCKWAY level %d-%c z %.1f y %.1f W %.1f mat %d kind %d half %.2f %.2f %.2f owner %u name %u\n",q.k,l<q.L/2?'a':'b',way?29+h.t:50-h.t,y,q.W,int(w.mat),int(w.kind),w.h.x,w.h.y,w.h.z,unsigned(h.owner),unsigned(w.name));}}}}
        // cameras on the axis of a street: in the glass, on the open edge, and from outside
        for(const Piece& q:pieces)if(std::abs(q.A.x)<650&&q.L>110){const auto at_=[&](double x,double y,double z){return P{q.A.x+x*std::cos(q.yaw)+z*std::sin(q.yaw),q.A.y+y,q.A.z+z*std::cos(q.yaw)-x*std::sin(q.yaw)};};const auto say=[&](const char* what,P e,P a){std::fprintf(stderr,"rim-city VIEW %s %d %.2f %.2f %.2f %.2f %.2f %.2f\n",what,q.k,e.x,e.y,e.z,a.x,a.y,a.z);};{const double g=inset(q.yaw,0)-4+.3*(q.L-inset(q.yaw,0)-inset(q.yaw,1)+8);say("glass",at_(g,2.05,25.3),at_(g+40,3.4,27.6));};say("edge",at_(.3*q.L,1.9,q.W-4.9),at_(.3*q.L+60,5,q.W-16));say("near",at_(.5*q.L+42,30,q.W+75),at_(.5*q.L-15,4,32));}
        for(const Stand& q:stands)std::fprintf(stderr,"rim-city STAND %.3f %.3f %.3f %.5f %.5f %.3f %.3f %.5f\n",q.c.x,q.c.y,q.c.z,q.dx,q.dz,q.half,q.wide,q.slope);
        size_t s=0,c=0;for(const auto& q:f.part)s+=q.solid.size(),c+=q.copy.size();std::fprintf(stderr,"rim-city %u: crest %.1f at z %.0f, floor %.1f (wall of %.0f m), %d pieces of street, %d houses, %zu masts, %zu bodies and %zu copies stored, shown %.0f, %.2f s\n",seed,crestY,cz,floorY,drop,decks,built,masts.size(),s,c,double(f.shown(root)),std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count());
    }
    // ---- mirrors: each stands half-way between the sun and its street
    struct Blade {
        P at,n,u,v,to;double w,h;bool lit;
        lampray::Rays8 center{},edge[3]{};
        // Built once with this thread's Sun and mirror orientations.
        void aim(){
            const auto way=[&](double x,double y){return (to*-1+u*(x*.0110)+v*(y*.0110)).unit();};
            const P w[5]={way(0,0),way(.9,0),way(-.9,0),way(0,.9),way(0,-.9)};
            for(int j=0;j<8;++j){
                const auto& q=w[j<5?j:0];
                center.x[j]=q.x;center.y[j]=q.y;center.z[j]=q.z;
            }
            for(int k=0;k<24;++k){
                const double r=std::sqrt((k+.5)/24),theta=2.399963*k;
                const auto d=way(r*std::cos(theta),r*std::sin(theta));
                auto& row=edge[k/8];
                row.x[k%8]=d.x;row.y[k%8]=d.y;row.z[k%8]=d.z;
            }
        }
    };struct Eight {lampray::V8 x{},y{},z{},tx{},ty{},tz{},a{},b{};};struct Fan {P sun;std::vector<Blade> all;std::vector<Eight> pack;};
    const unsigned long long serial=[]{static std::atomic<unsigned long long> n{0};return ++n;}();      // what a thread remembers belongs to this city, not to its address: a later city may stand where a freed one stood
    std::shared_ptr<const Fan> fan_(P sun)const{static thread_local std::shared_ptr<const Fan> mine;static thread_local unsigned long long whose=0;if(mine&&whose==serial&&(mine->sun-sun).size()==0)return mine;auto q=std::make_shared<Fan>();q->sun=sun;
        q->all.reserve(masts.size());
        for(size_t i=0;i<masts.size();++i){Blade b;b.at=masts[i].at;b.w=masts[i].w;b.h=masts[i].h;P aim=aims[i];if(i<slide.size())aim=aim+slide[i]*sun.x;if(i<given.size()&&given[i]){aim.x+=42*sun.x;aim.z+=18*sun.z;aim.y+=land(aim.x,aim.z)-land(aims[i].x,aims[i].z);}b.to=(aim-b.at).unit();b.lit=sun.y>.01;for(double q=40;b.lit&&q<2400;q+=40){const P m=b.at+sun*q;if(std::abs(m.x)<2380&&m.z>-980&&land(m.x,m.z)>m.y)b.lit=false;}b.n=b.lit?(b.to+sun).unit():P{0,1,0};const P up=std::abs(b.n.y)>.98?P{0,0,1}:P{0,1,0};b.u=up.cross(b.n).unit();b.v=b.n.cross(b.u);if(b.lit)b.aim();q->all.push_back(b);}
        // for mirrored(): a beam is never wider than the blade's half width and height and its soft edge; a blade in shade gets a width below nothing
        q->pack.resize((q->all.size()+7)/8);for(auto& e:q->pack)e.a=e.a-1e9;for(size_t i=0;i<q->all.size();++i){const Blade& b=q->all[i];Eight& e=q->pack[i/8];const int j=int(i%8);const double cn=std::max(1e-6,std::abs(b.n.dot(b.to)));e.x[j]=b.at.x;e.y[j]=b.at.y;e.z[j]=b.at.z;e.tx[j]=b.to.x;e.ty[j]=b.to.y;e.tz[j]=b.to.z;e.a[j]=b.lit?b.w+b.h+1.01/cn+.1:-1e9;e.b[j]=b.lit?.0168/cn:0;}
        whose=serial;return mine=q;}
    // PERI_CIV_RIMSOFT=1: soft edges of the mirrors' light also where a look round from another point meets a wall (as in 67 to 76), 0 (as handed over): there one ray to the middle of the disc, as in 57; what the eye itself sees has the soft edge always
    static bool softAll(){static const bool on=[]{const char* q=getenv("PERI_CIV_RIMSOFT");return q&&*q=='1';}();return on;}
    using Shade=lampray::Body;struct Shades {unsigned long long whose=0;std::vector<Shade> all;Shade& of(unsigned long long city,size_t mirror,size_t many){if(whose!=city||all.size()!=many){whose=city;all.assign(many,Shade{});}return all[mirror];}};static Shades& shades(){static thread_local Shades q;return q;}
    P mirrored(P e,P n,P flat,P sun,double t,bool eye)const{P sum{0,0,0};if(sun.y<=.01)return sum;const auto q=fan_(sun);for(size_t g=0;g<q->pack.size();++g){const Eight& w8=q->pack[g];const lampray::V8 lx=e.x-w8.x,ly=e.y-w8.y,lz=e.z-w8.z,r8=lx*w8.tx+ly*w8.ty+lz*w8.tz,wide=w8.a+w8.b*r8;const lampray::M8 may=(r8>=4.99)&(wide>0.)&(lx*lx+ly*ly+lz*lz-r8*r8<=wide*wide*1.0001+.01);long long any[8];std::memcpy(any,&may,64);if(!(any[0]|any[1]|any[2]|any[3]|any[4]|any[5]|any[6]|any[7]))continue;for(int j8=0;j8<8;++j8){if(!any[j8])continue;const Blade& b=q->all[g*8+size_t(j8)];if(!b.lit)continue;const P l=e-b.at;const double r=l.dot(b.to);if(r<5)continue;const double a=-n.dot(b.to);if(a<=0||flat.dot(b.to)>=0)continue;const double blur=.5+r*.0110;      // the beam: the blade seen along it, its edge as soft as the sun is wide
            const P x=l-b.to*r;const double cu=b.u.dot(b.to),cv=b.v.dot(b.to),cn=std::abs(b.n.dot(b.to));(void)cu;(void)cv;const double k=-x.dot(b.n)/(b.to.dot(b.n)),pu=std::abs((x+b.to*k).dot(b.u)),pv=std::abs((x+b.to*k).dot(b.v));const double in=moonfield::soft(blur,-blur,(pu-b.w)*cn)*moonfield::soft(blur,-blur,(pv-b.h)*cn);if(in<=.002)continue;
            const P o=e+flat*(.01+1e-6*t);const double far=r*.993-b.w-b.h-4;const auto open_=[&](P w){civ::Found h;h.t=far;return !f.trace(root,o,w,lampray::FROM,h,true);};
            // thin sheet mirrors are never quite flat, so the sun in them is a disc twice as wide: where its rim is not all free or all hidden, 24 fixed rays over the disc give the soft edge, the same for every player and in motion
            // A blade and Sun determine all 29 directions. The receiver only
            // moves their origin and endpoint. Intersect the actual rays in
            // packets, including each rim packet on partially lit surfaces.
            const auto& W=lampray::Wide::get();
            auto& note=shades().of(serial,g*8+size_t(j8),q->all.size());
            const lampray::Rays8 start{lampray::V8{}+o.x,lampray::V8{}+o.y,lampray::V8{}+o.z};
            const lampray::V8 reach=lampray::V8{}+far;
            auto visible=[&](const lampray::Rays8& line,unsigned want){
                bool deeper=false;
                const unsigned blocked=W.many(f,root,start,line,reach,want,note,deeper);
                if(!deeper)return __builtin_popcount(want&~blocked);
                int open=0;
                for(unsigned bits=want;bits;bits&=bits-1){
                    int j=__builtin_ctz(bits);
                    open+=open_({line.x[j],line.y[j],line.z[j]});
                }
                return open;
            };
            const bool soft=eye||softAll();
            int seen=soft?visible(b.center,31):5*visible(b.center,1);
            if(!seen){static const bool who=getenv("RIM_GLINTWHO")!=nullptr;if(who){static std::atomic<unsigned> no{0};if(no++%2000==0){civ::Found w0;w0.t=r*.993-b.w-b.h-4;if(f.trace(root,o,b.to*-1,1e-3,w0,false))std::fprintf(stderr,"GLINTWHO at %.1f %.1f %.1f cut after %.1f m of %.0f by mat %d kind %d half %.2f %.2f %.2f owner %u name %u\n",e.x,e.y,e.z,w0.t,r,w0.mat,w0.what?int(w0.what->kind):-1,w0.what?w0.what->h.x:0.,w0.what?w0.what->h.y:0.,w0.what?w0.what->h.z:0.,unsigned(w0.owner),w0.what?unsigned(w0.what->name):0u);}}continue;}
            double free_=1;
            if(seen<5){
                int m=0;
                for(const auto& edge:b.edge)m+=visible(edge,255u);
                free_=m/24.;
            }
            sum=sum+P{.90,.91,.92}*(in*a*free_);}}
        return sum;}
    // ---- surfaces
    template<class F> static double lazy(double k,F f){return k>0?k*f():0;}      // grain finer than the ray is wide is not computed
    // distance from the pen's way of a painted digit, 1 wide and 1.6 high
    static double digit(int k,double x,double y){static constexpr double way[10][12][2]={{{.5,1.6},{.82,1.42},{.95,.8},{.82,.18},{.5,0},{.18,.18},{.05,.8},{.18,1.42},{.5,1.6},{-1,0}},{{.2,1.3},{.55,1.6},{.55,0},{-1,0}},{{.05,1.2},{.2,1.5},{.5,1.6},{.8,1.5},{.9,1.2},{.8,.9},{.05,0},{.95,0},{-1,0}},{{.05,1.45},{.38,1.6},{.72,1.5},{.86,1.2},{.7,.94},{.4,.86},{.75,.76},{.93,.42},{.75,.1},{.4,0},{.05,.15},{-1,0}},{{.7,0},{.7,1.6},{.05,.5},{.98,.5},{-1,0}},{{.85,1.6},{.17,1.6},{.12,.9},{.5,1.02},{.85,.82},{.94,.46},{.76,.1},{.4,0},{.05,.15},{-1,0}},{{.8,1.52},{.5,1.6},{.2,1.3},{.06,.7},{.12,.22},{.45,0},{.8,.12},{.94,.45},{.78,.82},{.42,.9},{.1,.62},{-1,0}},{{.05,1.6},{.95,1.6},{.4,0},{-1,0}},{{.5,.86},{.18,1.05},{.18,1.42},{.5,1.6},{.82,1.42},{.82,1.05},{.18,.62},{.08,.2},{.5,0},{.92,.2},{.82,.62},{.5,.86}},{{.2,.08},{.5,0},{.8,.3},{.94,.9},{.88,1.38},{.55,1.6},{.2,1.48},{.06,1.15},{.22,.78},{.58,.7},{.9,.98},{-1,0}}};
        double best=9;for(int i=0;i<11&&way[k][i+1][0]>=0;++i){const double ax=way[k][i][0],ay=way[k][i][1],bx=way[k][i+1][0]-ax,by=way[k][i+1][1]-ay,q=std::clamp(((x-ax)*bx+(y-ay)*by)/(bx*bx+by*by),0.,1.);best=std::min(best,std::hypot(x-ax-bx*q,y-ay-by*q));}return best;}
    static double n3(double x,double y,double z,double s,unsigned key){return City::grain({x/s,y/s,z/s},key)*2-1;}
    P stoneAt(unsigned house)const{const unsigned st=house<streetOf.size()?streetOf[house]:0;const int a=ageOf(house);static constexpr double c[3][3]={{.255,.205,.165},{.43,.355,.27},{.56,.535,.48}};const P own=st?stone(st*131u+5):stone(house);const double k=(c[a][0]+c[a][1]+c[a][2])/std::max(.05,own.x+own.y+own.z);return (P{c[a][0],c[a][1],c[a][2]}*.75+own*(.25*k))*(.90+.2*rnd(int(house),9,75));}
    int ageOf(unsigned house)const{const unsigned st=house<streetOf.size()?streetOf[house]:0;const double q=st&&rnd(int(house),8,75)<.5?rnd(int(st),3,75):rnd(int(house),10,75);return q<.36?0:q<.74?1:2;}      // 0 the first houses, dark lava; 1 dust sintered in the sun; 2 the new pale castings
    P paintAt(unsigned house,unsigned key)const{const unsigned st=house<streetOf.size()?streetOf[house]:0;if(!st)return enamel(key&3);return enamel(rnd(int(key),4,72)<.78?st*7u:st*7u+3);}
    static P stone(unsigned house){      // what the walls of a house are made of; most are dust, sintered in the sun, of the pit that was open when it was built
        static constexpr double c[9][3]={{.47,.42,.34},{.40,.37,.32},{.55,.51,.44},{.33,.25,.18},{.13,.125,.13},{.37,.18,.11},{.16,.17,.18},{.50,.40,.26},{.44,.40,.35}};const int k=int(rnd(int(house),6,75)*8.99);const double v=.86+.26*rnd(int(house),5,71);return P{c[k][0],c[k][1],c[k][2]}*v;}
    static P enamel(unsigned key){static constexpr double c[8][3]={{.38,.15,.07},{.12,.22,.19},{.44,.31,.11},{.44,.43,.40},{.13,.17,.24},{.30,.10,.07},{.21,.26,.17},{.42,.35,.23}};const int k=int(rnd(int(key),2,72)*7.99);return P{c[k][0],c[k][1],c[k][2]}*(.8+.3*rnd(int(key),3,72));}
    bool trace(P o,P d,double from,double far,double pixel,FormHit& out)const override{
#ifdef RIM_CLOCK
        RimClock::on=(++RimClock::tick&63)==0;RimClock::wide=pixel>=.05;const bool r=RimClock::run(0,[&]{return trace_(o,d,from,far,pixel,out);});RimClock::on=false;return r;}
#else
        return trace_(o,d,from,far,pixel,out);}
#endif
    bool trace_(P o,P d,double from,double far,double pixel,FormHit& out)const{const P* suns=out.suns;const double power=out.mainPower;P s[2];if(suns)s[0]=suns[0],s[1]=suns[1];if(!met(o,d,from,far,pixel,out))return false;if(pixel<.05&&out.t>lampFar()-50&&out.glow.size()<=0){const P q=RIM_T(5,farLamps(o,o+d*out.t,out.normal));if(q.size()>0){const double k=1-out.metal;out.glow=out.glow+P{q.x*out.colour.x*k,q.y*out.colour.y*k,q.z*out.colour.z*k};out.thrown=true;}}if(suns&&rimGlint()&&!rimBeam()&&out.metal<.9){const P q=RIM_T(6,mirrored(o+d*out.t,out.normal,out.flat,s[0],out.t,pixel<.05));if(q.size()>0){const double k=power*(1-out.metal)*moonfield::soft(-.115,.047,s[0].y);out.mirror=P{q.x*out.colour.x,q.y*out.colour.y,q.z*out.colour.z}*((1-out.metal)*moonfield::soft(-.115,.047,s[0].y));out.glow=out.glow+P{q.x*out.colour.x*1.084*k,q.y*out.colour.y*1.032*k,q.z*out.colour.z*.978*k};out.thrown=true;}}return true;}
    bool met(P o,P d,double from,double far,double pixel,FormHit& out)const{
        civ::Found h;h.t=far;bool body_=RIM_T(1,f.trace(root,o,d,from,h));{civ::Found q;q.t=std::min(h.t,seat::Rise/pixel);if(q.t>from&&treads.trace(treadRoot,o,d,from,q))h=q,body_=true;}const bool any_=RIM_T(2,laceHit(o,d,from,body_?h.t:far,pixel,h))||body_;if(!yards.empty()&&pixel<.1&&RIM_T(3,yardHit(o,d,from,any_?h.t:far,pixel,out)))return true;if(!any_)return false;return RIM_T(4,surface(o,d,pixel,h,out));}
    bool surface(P o,P d,double pixel,const civ::Found& h,FormHit& out)const{out=FormHit{};out.t=h.t;const P e=o+d*h.t;const double w=std::max(1e-4,h.t*pixel);P n=h.n;if(n.dot(d)>0)n=n*-1;out.flat=out.normal=n;const Solid& s=*h.what;const unsigned key=h.owner*2654435761u^s.name,house=h.house?h.house:unsigned(int(std::floor(e.x/160))*31+7);const double steep=std::abs(n.y);
        const auto see=[&](double a){return std::clamp(a/(3*w)-.6,0.,1.);};const auto joint=[&](double a,double pitch,double width){const double q=std::abs(a-pitch*std::floor(a/pitch+.5));return std::clamp((width+w*.5-q)/std::max(w,.004),0.,std::min(1.,2*width/std::max(w,.004)));};
        {static const bool who_=getenv("RIM_LAMPWHO")!=nullptr;if(who_&&h.mat==OreCar&&pixel<.05){static std::atomic<unsigned> no{0};if(no++%4000==0){std::vector<Bulb> all;bulbs(root,e,40,all);const P from=e+n*.01;for(const Bulb& q:all){const P go=q.c-from;const double L=go.size(),lean=n.dot(go)/L,give=q.area*std::max(0.,lean)*q.beam(go*(-1/L))/(L*L+.01);if(give<2e-5)continue;civ::Found b;b.t=L-.05;const bool shut=f.trace(root,from,go*(1/L),1e-3,b,false);
            std::fprintf(stderr,"LAMPWHO %u at %.2f %.2f %.2f lamp %.2f %.2f %.2f off %.2f area %.4f hue %d give %.6f %s %.2f mat %d kind %d half %.3f %.3f %.3f\n",no.load(),e.x,e.y,e.z,q.c.x,q.c.y,q.c.z,L,q.area,q.hue,give,shut?"cut":"free",shut?L-b.t:0.,shut?b.mat:0,shut&&b.what?int(b.what->kind):-1,shut&&b.what?b.what->h.x:0.,shut&&b.what?b.what->h.y:0.,shut&&b.what?b.what->h.z:0.);}}}}      // RIM_LAMPWHO=1, trials only: which lamps reach the wagons and what cuts them
        P c{.4,.4,.4};double rough=.88,metal=0,relief=0,swept=0;const double u=h.local.x*h.ln.z-h.local.z*h.ln.x;
        const double emitted=emission(h.mat).value;
        out.luminous=emitted>0.;
        if(h.mat==Beacon){
            c={.3,.05,.03};out.glow={emitted,emitted*.06,emitted*.02};
        }else if(out.luminous){
            const int kind_=plain(h.mat);
            c={.55,.55,.55};rough=.3;
            const P hue=kind_==Ember?emberHue():kind_==Frost?frostHue():h.mat==Stop||h.mat==Go?signalHue(h.mat==Stop)*.035:City::hue(City::Warm);
            const P q=h.local-s.c;
            const double x[3]={q.dot(s.u),q.dot(s.v),q.dot(s.w)};
            const double m[3]={std::abs(h.ln.dot(s.u)),std::abs(h.ln.dot(s.v)),std::abs(h.ln.dot(s.w))};
            const double r[3]={s.h.x,s.h.y,s.h.z};
            double value=emitted;
            for(int i=0;i<3;++i)if(m[i]<.5)
                value*=::peri::civ::fixture::frosted(x[i],r[i],w,r[i]>=r[0]&&r[i]>=r[1]&&r[i]>=r[2]);
            out.glow=hue*value;
        }else switch(h.mat){
        case Wall:{c=stoneAt(house);const double r=std::floor(h.local.y/.6),b=std::floor((u+.75*(int(r)&1))/1.5);if(steep<.6){const double j=std::max(joint(h.local.y,.6,.008),joint(u+.75*(int(r)&1),1.5,.008));const double q=rnd(int(r)+int(house)*13,int(b),73);c=c*(1+.20*see(.6)*(q-.5));if(q>.93){const P o_=stone(house*7u+(q>.965?3u:11u));c=c*(1-.8*see(.6))+o_*(.8*see(.6));}c=c*(1-.38*j);
                const double tall=s.reach().y,below=s.c.y+tall-h.local.y,over_=h.local.y-(s.c.y-tall);
                if(s.kind==civ::Box&&see(.3)>0){for(int g=0;g<2;++g){const double wide_=g?.61:.23,i=std::floor(u/wide_+.37*g),r0=rnd(int(i)+int(key&1023)*5,g,151);if(r0<(g?.34:.30)){const double l_=(g?1.7:.5)*(.35+r0*3.2),at_=u/wide_+.37*g-i-.5-.16*n3(u,h.local.y*.6,g*7,.5,152);c=c*(1-(g?.34:.48)*std::exp(-below/l_)*std::clamp(1.4-std::abs(at_)*(3.2+1.5*below/l_),0.,1.)*see(wide_));}}      // run-off under the coping
                    const double salt=std::max(joint(h.local.y,.6,.045),joint(u+.75*(int(r)&1),1.5,.045))*std::clamp(1.9*n3(e.x,e.y,e.z,.8,153)-.35,0.,1.)*see(.05);c=c*(1-.55*salt)+P{.56,.54,.50}*(.55*salt);
                    if(over_<1.1){const double knee=std::exp(-std::pow((over_-.47)/.16,2))*std::clamp(2.6*n3(u*.22,over_*3.1,0,.13,154)-.5,0.,1.)*see(.05);c=c*(1-.5*knee);const double kick=std::exp(-over_/.13)*see(.13);c=c*(1-.45*kick)+P{.30,.27,.23}*(.35*kick);}
                    const P o_=h.local-s.c;const double x[3]={o_.dot(s.u),o_.dot(s.v),o_.dot(s.w)},m_[3]={std::abs(h.ln.dot(s.u)),std::abs(h.ln.dot(s.v)),std::abs(h.ln.dot(s.w))},r_[3]={s.h.x,s.h.y,s.h.z};double edge=9;for(int k=0;k<3;++k)if(m_[k]<.5)edge=std::min(edge,r_[k]-std::abs(x[k]));const double chip=std::clamp((.10*n3(e.x,e.y,e.z,.21,155)+.05*n3(e.x,e.y,e.z,.07,156)-.028-edge)/(.008+w),0.,1.)*see(.06);c=c*(1+.42*chip);}
                if(h.house&&s.kind==civ::Box&&see(.8)>0){const double pw=3.0,ph=1.8,i=std::floor(u/pw),k=std::floor(h.local.y/ph);const int a_=ageOf(house);const double g=rnd(int(i)+int(house)*29,int(k)+int(key&255)*3,157);if(g<(a_==0?.115:a_==1?.06:.02)){const double lx=u-i*pw,ly=h.local.y-k*ph,x0=.15+.7*rnd(int(i),int(k)+int(house),158),x1=pw-.15-.7*rnd(int(i),int(k)+int(house),159),y0=.6*std::floor(1.9*rnd(int(i),int(k)+int(house),160));const bool sheet=rnd(int(i)*3+1,int(k)+int(house),161)<.4;
                    const double tooth=sheet?0:.11*(int(std::floor(ly/.15))&1),e_=std::min(std::min(lx-x0-tooth,x1-tooth-lx),ly-y0),in_=std::clamp(e_/(.006+w)+.5,0.,1.)*see(.8);if(in_>0){P f_;if(sheet){const double ex=std::min(lx-x0,x1-lx),ey=std::min(ly-y0,ph-ly);const double seam=joint(lx-x0,.9,.006),rivet=std::min(ex,ey)<.07&&std::min(ex,ey)>.03&&std::abs(std::fmod(lx+ly,.18)-.09)<.018?1.:0.;f_=P{.27,.265,.255}*(1-.5*seam)*(1+.4*rivet*see(.03));const double rust=std::clamp(1.8*n3(e.x,e.y*.35,e.z,.5,162)-.3,0.,1.);f_=f_*(1-.6*rust)+P{.26,.13,.065}*(.6*rust);}
                        else{const double row=std::floor(h.local.y/.075),bu=u+.11*(int(row)&1),jj=std::max(joint(h.local.y,.075,.006),joint(bu,.22,.006));const double t_=rnd(int(row)*7+int(i),int(std::floor(bu/.22)),163);f_=P{.31,.165,.105}*(.72+.5*t_*see(.2)+.25*(1-see(.2)));f_=f_*(1-.55*jj*see(.05))+P{.30,.28,.25}*(.3*jj*see(.05));}
                        const double rim=std::clamp(1-e_/.03,0.,1.)*see(.04);c=c*(1-in_)+f_*(1-.45*rim)*in_;if(sheet){rough=.88-.35*in_;metal=.35*in_;}}}}
            if(s.kind==civ::Box&&std::abs(s.h.z-.175)<1e-6&&std::abs(s.h.y-.525)<1e-6&&see(.35)>0){      // the parapet: dust banked up unevenly against its foot, so the light of the low lamps runs from the deck up the wall and is not cut at the joint
                    const double up_=h.local.y-(s.c.y-s.h.y)-.04,bank=.030+.15*std::clamp(.45+1.2*n3(u,0,0,1.7,281)+.5*n3(u,1,0,.33,282),0.,1.)+.012*n3(u,h.local.y,0,.05,283)*see(.03),lay=std::clamp((bank-up_)/(.010+w)+.5,0.,1.),film=.38*std::exp(-std::max(0.,up_-bank)/.13)*std::clamp(.6+.9*n3(u,h.local.y*.5,3,.24,284),0.,1.);
                    const P dust_=P{.37,.335,.28}*(1+.10*n3(e.x,e.y,e.z,.05,278)*see(.05));c=c*(1-film)+dust_*film;c=c*(1-lay)+dust_*lay;const double tip=lay*(.80-.35*std::clamp(up_/std::max(.03,bank),0.,1.));n=(n*(1-tip)+P{.12*n3(e.x,e.y,e.z,.16,285),1,.12*n3(e.x,e.y,e.z,.16,286)}*tip).unit();}
            }relief=.10;break;}      // blocks of sintered dust; brick and riveted sheet are repairs, most of them on the oldest houses
        case Trim:{const P q=stoneAt(house);c=q.x+q.y+q.z>.6?P{.17,.16,.16}:P{.50,.46,.39};relief=.06;break;}
        case Deck:{const double r=std::floor(h.local.z/1.2);const double j=std::max(joint(h.local.z,1.2,.012),joint(h.local.x+.9*(int(r)&1),1.8,.012));const double q=rnd(int(r),int(std::floor((h.local.x+.9*(int(r)&1))/1.8)),74);c=P{.20,.19,.185}*(1+.26*see(1.2)*(q-.5));if(q>.93)c=P{.33,.30,.26};else if(q<.06)c=P{.105,.10,.10};c=c*(1-.4*j);relief=.05;{const int hr=int(r),hx=int(std::floor((h.local.x+.9*(hr&1))/1.8));const double g=rnd(hx*3+1,hr,270),sx=h.local.x+.9*(hr&1)-hx*1.8,sz=h.local.z-r*1.2,cut=.9+.14*(rnd(hx,hr,271)-.5),cz=.6+.10*(rnd(hx,hr,272)-.5);const bool two=g<.78,four=g<.50;double gap=9;if(two)gap=std::abs(sx-cut);if(four)gap=std::min(gap,std::abs(sz-cz));
                c=c*(1+.22*see(.6)*(rnd(hx*2+(two&&sx>cut),hr*2+(four&&sz>cz),273)-.5))*(1-.36*std::clamp((.008-gap)/(.006+w)+.5,0.,1.)*std::min(1.,.016/std::max(w,.004)));c=c*(1+.20*see(.04)*n3(e.x,e.y,e.z,.035,274)+.12*see(.012)*n3(e.x,e.y,e.z,.010,275));}
            // what drives and walks here: pairs of ruts that wander and cross, ground down to the dark stone; between the rails and where wagons stand the floor is stained
            if(see(1.2)>0){const P q0=h.local-s.c;const double lx=q0.dot(s.u),out_=s.h.z-q0.dot(s.w);double rut=0;for(int k=0;k<3;++k){const double at=(k==0?5.2:k==1?7.4:16.6)+1.1*n3(lx,k*9,0,23,101)+.5*n3(lx,k*9+4,0,6.1,102),side=std::abs(out_-at);rut=std::max(rut,std::exp(-std::pow((side-.82)/.17,2))*std::clamp(.75+.9*n3(lx,k*9+2,0,13,103),0.,1.));}
            rut*=see(.35);const double foot_=std::exp(-std::pow((out_-3.1-.5*n3(lx,1,0,9,104))/.55,2))*std::clamp(.55+.8*n3(e.x,0,e.z,1.7,105),0.,1.)*see(.8),stain=std::clamp(1.9*n3(e.x,0,e.z,2.6,106)-.55,0.,1.)*std::exp(-std::pow((out_-11.05)/2.6,2))*see(1.2);
            if(see(.12)>0){const auto deck_=frontOf.find(deckKey(s.c));const double front_=deck_==frontOf.end()?-1:deck_->second;double mark=0,lift=0;for(int t=0;t<9;++t){const int g=int(std::floor(lx/5.3+.37*t));const double way0=t<3?1.05+.34*t:t<8?front_-.75-.42*(t-3):6.2,busy_=std::clamp(.55+1.5*n3(lx,t<3?1:t<8?2:3,0,8.5,179),0.,1.)*(t<8?1.:.4);if(front_<8&&t>=3&&t<8)continue;if(std::abs(out_-way0)>1.4||rnd(g+t*91,int(house&63),173)>busy_)continue;
                const double size_=.86+.30*rnd(g,t,180),step_=.33+.12*rnd(g,t,181),faint=(.24+.36*rnd(g,t,182))*busy_,z0=way0+.75*n3(lx,t*5+1,0,6,171)+.25*n3(lx,t*5+2,0,2,172),way_=rnd(g,t,183)<.5?1:-1;for(int o=-1;o<2;++o){const double i=std::floor(lx/step_)+o;if(rnd(int(i),t,184)<.22)continue;const double mx=lx-(i+.5+.5*(rnd(int(i),t,174)-.5))*step_,mz=out_-z0-((int(i)&1)?.11:-.11)*(1+.7*(rnd(int(i),t,175)-.5)),tw=.7*(rnd(int(i),t,185)-.5),ax=(mx+mz*tw)/(.143*size_),az=(mz-mx*tw)/(.051*size_*(1-.22*way_*std::clamp(ax,-1.3,1.3))),r1=ax*ax+az*az;if(r1>1.6)continue;
                    mark=std::max(mark,faint*(.55+.9*rnd(int(i),t,186))*std::clamp((1.05-r1)/.45,0.,1.)*(.8+.2*std::sin(ax*17)*see(.02)));lift=std::max(lift,.35*faint*std::clamp(1-std::abs(r1-1.2)/.4,0.,1.));}}c=c*(1-mark*see(.12))*(1+lift*see(.12));}      // boot prints: faint, crossing, along the parapet and before the doors
            if(see(.5)>0){const int hx=int(std::floor((h.local.x+.9*(int(r)&1))/1.8)),hr=int(r);const double sx=h.local.x+.9*(hr&1)-hx*1.8,sz=h.local.z-r*1.2,g=rnd(hr*5+3,hx,187);
                if(g<.16){const double way0=.25+.7*rnd(hr,hx,188),t_=sz/1.2,at_=1.8*(way0+(rnd(hr,hx,189)-.5)*.9*t_)+.09*n3(e.x,0,e.z,.22,190)+.03*n3(e.x,0,e.z,.05,191);c=c*(1-.6*std::clamp((.007+w*.5-std::abs(sx-at_))/std::max(w,.003),0.,1.)*std::min(1.,.014/std::max(w,.003)));}      // cracked across
                else if(g<.25){const double dx=sx-1.8*rnd(hr,hx,188),dz=sz-1.2*rnd(hr,hx,189),e_=.24+.3*rnd(hr,hx,192)-std::hypot(dx,dz)-.10*n3(e.x,0,e.z,.3,193)-.03*n3(e.x,0,e.z,.07,194);const double in_=std::clamp(e_/(.01+w)+.5,0.,1.)*see(.5);c=c*(1-in_)+P{.27,.262,.25}*(1+.2*n3(e.x,0,e.z,.09,195)*see(.05))*(1-.4*std::clamp(1-e_/.03,0.,1.)*see(.04))*in_;}      // a corner filled with new casting
                else if(g<.31)c=c*(1-.35*see(1.2));}
            {double tyre=0;const int hs=int(house&63)*7;for(int t=0;t<7;++t){const double L_=17+6.3*t,u_=lx/L_+.37*t;const int k_=int(std::floor(u_));if(rnd(k_,t+hs,196)<.30)continue;const double f_=u_-k_,open_=std::clamp(std::min(f_/(.10+.30*rnd(k_,t+hs,260)),(1-f_)/(.10+.35*rnd(k_,t+hs,261))),0.,1.),at_=1.8+12.6*rnd(k_,t+hs,262)+(f_-.5)*L_*.34*(rnd(k_,t+hs,263)-.5)+.8*n3(lx,t*7,0,11,197),gauge=rnd(k_,t+hs,264)<.6?.55:.78,half=.045+.05*rnd(k_,t+hs,265),side=std::abs(std::abs(out_-at_)-gauge);if(side<half+.08+w)tyre=std::max(tyre,std::clamp((half-side)/(.045+w)+.5,0.,1.)*open_*(.35+.65*rnd(k_,t+hs,266))*(1+.12*std::sin((lx+(out_-at_)*.6)*58)*see(.04))*std::clamp(.62+1.0*n3(lx,t,0,1.7,199)+.3*n3(lx,out_,t,.25,198),0.,1.));}c=c*(1-.46*tyre*see(.15));rut=std::max(rut,.5*tyre);
                // a film of dust over the casting, torn open where wheels and boots go; under it the stone shows its grain and pores
                if(see(.10)>0){const double q=.42+1.0*n3(e.x,0,e.z,1.1,292)*see(.8)+.65*n3(e.x,0,e.z,.24,293)*see(.17)+.45*n3(e.x,0,e.z,.062,294)*see(.045),film=std::clamp(q*1.5-.15,0.,1.)*(1-.88*std::clamp(1.3*tyre+.8*rut+.55*foot_,0.,1.))*.62;
                    const double pore=std::clamp((n3(e.x,0,e.z,.021,295)-.52)*5,0.,1.)*see(.014);c=c*(1+.30*n3(e.x,0,e.z,.09,296)*see(.065))*(1-.5*pore*(1-film));c=c*(1-film*see(.10))+P{.36,.327,.275}*(1+.16*n3(e.x,0,e.z,.017,297)*see(.012))*(film*see(.10));}}      // soft wheels of the carts
            {const auto deck2=frontOf.find(deckKey(s.c));const double front2=deck2==frontOf.end()?-1:deck2->second,wob=.35*n3(e.x,0,e.z,1.3,276)+.2*n3(e.x,0,e.z,.3,277);double drift=1.25*std::exp(-std::max(0.,out_-.62)/(.52+.3*wob))+1.05*std::exp(-std::abs(std::abs(out_-7.5)-1.36)/.26)*(front2>=8||front2<0);if(front2>0)drift=std::max(drift,1.1*std::exp(-std::max(0.,front2-out_)/.50));const double lay=std::clamp(drift*(1+wob)-.12,0.,.85)*see(.6);c=c*(1-lay)+P{.37,.335,.28}*(1+.10*n3(e.x,0,e.z,.05,278)*see(.05))*lay;}      // dust lies where nobody treads: at the parapet, along the bed of the rails, before the fronts
            double oil=0;if(std::abs(out_-7.5)<1.7&&see(.2)>0){const double cell=.62,cx=std::floor(lx/cell),cz=std::floor((out_-7.5)/cell);for(int a=-1;a<2;++a)for(int b_=-1;b_<2;++b_){const int ix=int(cx)+a,iz=int(cz)+b_;const double g=rnd(ix*3+int(house&63)*19,iz,200);if(g>.34*std::clamp(.55+1.1*n3(ix*cell,1,0,7,201),0.,1.))continue;const double dx=lx-(ix+.2+.6*rnd(ix,iz,202))*cell,dz=out_-7.5-(iz+.2+.6*rnd(ix,iz,203))*cell,r0=.05+.24*std::pow(rnd(ix,iz,204),2.2);oil=std::max(oil,std::clamp((r0-std::hypot(dx,dz)*(1+.3*n3(e.x,0,e.z,.12,205)))/(.015+w)+.5,0.,1.));}oil*=see(.2);c=c*(1-.78*oil);}
            const double worn_=std::clamp((.52+.75*n3(e.x,0,e.z,.045,176)*see(.03)+.55*n3(e.x,0,e.z,.38,206)-.9*rut)/(.14+w),0.,1.),dash_=std::fmod(lx,3.6),in0_=(dash_<0?dash_+3.6:dash_)-1.,line_=std::clamp((.055-std::abs(out_-4.95))/(.004+w)+.5,0.,1.)*std::clamp((1.-std::abs(in0_))/(.006+w)+.5,0.,1.)*worn_*see(.05);c=c*(1-.8*line_)+P{.50,.40,.17}*(.8*line_);
            {const double px=std::floor(lx/3.6),pz=std::floor(out_/2.4);if(rnd(int(px)+int(house&31)*17,int(pz),177)<.07&&out_>9.4){const double ex=std::min(lx-px*3.6,(px+1)*3.6-lx),ez=std::min(out_-pz*2.4,(pz+1)*2.4-out_),ed=std::min(ex,ez);c=P{.17,.165,.16}*(1+.25*n3(e.x,0,e.z,.5,178)*see(.3));const double gx=lx*6.2+out_*6.2,gz=lx*6.2-out_*6.2,st_=std::clamp(1-std::abs(gx-std::floor(gx)-.5)*7,0.,1.)*((int(std::floor(gz))&1)?1.:.0);c=c*(1+.45*st_*see(.08))*(ed<.03?.35:1.);}}      // steel plates over the ducts
            swept=std::clamp(rut+.6*foot_+.8*stain,0.,1.);c=c*(1-.45*rut-.15*foot_)*(1-.62*stain);rough=.88-.30*rut-.35*stain-.5*oil*(1-stain);}break;}
        case Cast:{c=P{.115,.108,.108};if(steep<.7){const double r=std::floor(h.local.y/2.4);c=c*(1+.34*see(2)*(rnd(int(r),int(key&15),74)-.5));c=c*(1-.35*joint(h.local.y,2.4,.03));}relief=.16;break;}      // poured in lifts of 2.4 m
        case Floor:{const P q0=h.local-s.c;const double lx=q0.dot(s.u),lz=q0.dot(s.w),r=std::floor(lz/.9),k0=std::floor((lx+.6*(int(r)&1))/1.2),q=rnd(int(r)+int(key%97),int(k0),79);const double a=std::abs(lz);
            c=(a>6.3?P{.135,.132,.135}:a<1.9?P{.40,.36,.30}:P{.275,.268,.26})*(1+.55*see(.9)*(q-.5));if(a<6.3){const double m=n3(std::floor(lx/3.6),std::floor((lz+40)/2.7),int(key&63),1.7,111);if(m>.42)c=c*.62+P{.035,.02,.01};else if(m<-.5)c=c*1.22;}if(q>.955&&a<6.3)c=P{.46,.42,.35};else if(q<.05)c=P{.17,.165,.165};      // dark basalt along the walls, sinter under the middle row, grey cast stone to walk on; paler slabs are new ones
            if(a>1.9&&a<6.3&&rnd(int(std::floor(lx/9.6)),int(key&127)+(lz>0?9:0),131)<.55){const double r1=std::floor(lz/.30),k1=std::floor((lx+.21*(int(r1)&1))/.42);c=c*(1+.42*see(.3)*(rnd(int(r1),int(k1),132)-.5))*(1-.5*std::max(joint(lz,.30,.016),joint(lx+.21*(int(r1)&1),.42,.016)));}
            if(a<1.7)c=c*(1-.62*std::exp(-std::pow((a-.62)/.42,2))*std::clamp(.62+.75*n3(lx,0,lz,1.9,133),0.,1.)*see(1.2));
            const double way=3.45+.4*n3(lx,lz>0?7:0,0,11,96)+.16*n3(lx,lz>0?7:0,0,2.7,97),tread=std::clamp(std::exp(-std::pow((a-way)/.62,2))*(.78+.3*n3(lx,0,lz,1.6,94)),0.,1.)*see(.25)*(q>.955?.35:1.);      // where everybody walks: ground down, darker, smooth, the joints worn shut
            c=c*(1-.62*(1-.55*tread)*std::max(joint(lz,.9,.012+.010*tread),joint(lx+.6*(int(r)&1),1.2,.012+.010*tread)));const double rut=std::exp(-std::pow((std::abs(a-4.6)-.52)/.085,2)),wall_=std::clamp((a-6.7)/.8,0.,1.);c=c*(1-.42*rut*see(.17))*(1-.35*wall_)*(1-.52*tread);if(see(1.2)>0){const double foot_=std::clamp((a-(6.1+.7*n3(lx,lz>0?3:0,0,1.9,112)))/.9,0.,1.)+std::clamp(1-std::abs(a-1.75-.2*n3(lx,1,0,1.3,113))/.35,0.,1.)*.6,grime=std::clamp(1.5*n3(e.x,0,e.z,4.3,114)+.7*n3(e.x,0,e.z,.9,115)-.35,0.,1.)*(1-.7*tread);c=c*(1-.42*std::min(1.,foot_)*see(1.2))*(1-.34*grime*see(1.2));const double dr_=std::abs(a-2.18);if(dr_<.11){const double bar=std::abs(lx/.05-std::floor(lx/.05)-.5)*2,open_=std::clamp((bar-.45)/.12,0.,1.)*see(.05)+.5*(1-see(.05));c=dr_>.085?P{.20,.195,.19}:P{.17,.165,.16}*(1-.85*open_);}const double gx=std::floor(lx/2.3),gz=std::floor(lz/2.3);if(rnd(int(gx),int(gz)+int(key&255)*7,116)<.24){const double dx=lx-(gx+.3+.4*rnd(int(gx),int(gz),117))*2.3,dz=lz-(gz+.3+.4*rnd(int(gx),int(gz),118))*2.3,r0=.14+.40*rnd(int(gx),int(gz),119),r1=std::hypot(dx,dz)*(1+.35*n3(lx,0,lz,.31,120));c=c*(1-.55*std::clamp((r0-r1)/(.05+w),0.,1.)*see(.5));}}
            c=c*(1+.12*see(.006)*(1-.7*tread)*n3(e.x,e.y,e.z,.006,98));rough=.82-.26*rut-.44*tread;relief=.03*(1-.8*tread);break;}      // slabs of cast basalt and sinter; two ruts in each walk from the hand carts
        case Wood:{const P q=h.local-s.c;const double x[3]={q.dot(s.u),q.dot(s.v),q.dot(s.w)},m[3]={std::abs(h.ln.dot(s.u)),std::abs(h.ln.dot(s.v)),std::abs(h.ln.dot(s.w))},r[3]={s.h.x,s.h.y,s.h.z};const int g=r[0]>=r[1]&&r[0]>=r[2]?0:r[1]>=r[2]?1:2;int a=g?0:1;for(int k=0;k<3;++k)if(k!=g&&m[k]<m[a])a=k;      // boards along the longest side
            static constexpr double tone[4][3]={{.34,.22,.115},{.215,.115,.06},{.42,.32,.19},{.27,.20,.14}};const int id=int(std::floor(s.c.x*3))*31+int(std::floor(s.c.z*3))*7+int(key&1023),k=int(rnd(id,1,41)*3.99),board=int(std::floor(x[a]/.15));c=P{tone[k][0],tone[k][1],tone[k][2]}*(.78+.44*rnd(board,id,42)*see(.15)+.0);
            c=c*(1+.22*lazy(see(.012),[&]{return n3(x[g]*.07,x[a],board*3.1,.012,43);})+.16*lazy(see(.05),[&]{return n3(x[g]*.12,x[a],board*3.1,.05,44);}));c=c*(1-.6*joint(x[a],.15,.004));if(m[g]>.7)c=c*.72;const double rub=std::clamp(1-(std::min(r[a]-std::abs(x[a]),r[g]-std::abs(x[g])))/.02,0.,1.)*see(.02);c=c*(1+.35*rub);rough=.68;relief=.015;break;}      // grown in the beds of the streets: the one warm thing here that is not lamp light
        case Gloss:case Case:{const unsigned id=h.mat==Case?key^(unsigned(int(std::floor(s.c.x*7))*73+int(std::floor(s.c.z*7))*19+int(std::floor(s.c.y*5)))*2654435761u):key;c=enamel(id*5u+3u);const P q=h.local-s.c;const double x[3]={q.dot(s.u),q.dot(s.v),q.dot(s.w)},m[3]={std::abs(h.ln.dot(s.u)),std::abs(h.ln.dot(s.v)),std::abs(h.ln.dot(s.w))},r[3]={s.h.x,s.h.y,s.h.z};double edge=1;for(int k=0;k<3;++k)if(m[k]<.5)edge=std::min(edge,r[k]-std::abs(x[k]));
            const double bare=std::clamp(std::clamp(1-edge/.014,0.,1.)*(.7+.6*n3(e.x,e.y,e.z,.05,61))+std::clamp(2.2*n3(e.x,e.y*.5,e.z,.09,62)-1.45,0.,1.),0.,1.)*see(.02);if(h.mat==Case)c=c*(1-.30*joint(h.local.y,.22,.012));c=c*(1-bare)+P{.27,.265,.26}*bare;rough=.36+.2*bare;metal=.55*bare;relief=.008;break;}      // enamelled steel, bare at the edges where hands and boots pass
        case Tile:{static constexpr double glaze[5][3]={{.055,.115,.095},{.27,.165,.055},{.075,.115,.165},{.185,.062,.045},{.33,.30,.235}};const int st=int(rnd(int(std::floor(s.c.x/60)),int(std::floor(s.c.y/40)),47)*4.99);const double r=std::floor(h.local.y/.18),b=std::floor(u/.18);const double q=rnd(int(r)*131+int(b),int(key&255),48);c=P{glaze[st][0],glaze[st][1],glaze[st][2]}*(.75+.5*q*see(.18)+.25*(1-see(.18)));if(q>.985)c=P{.30,.28,.24};const double j=std::max(joint(h.local.y,.18,.005),joint(u,.18,.005));c=c*(1-j)+P{.24,.225,.20}*j;rough=.33+.5*j;relief=.012;break;}      // glazed tiles, one colour to a street
        case Metal:c={.29,.285,.275};rough=.42;metal=.65;relief=.02;break;

        case Front:case Hall:c={.10,.105,.11};rough=.4;out.windows=windows(h,s,h.mat==Hall?house:key,w,d,n);break;
        case Leaf:{const unsigned id=unsigned(int(std::floor(s.c.x*41))*73+int(std::floor(s.c.y*37))*19+int(std::floor(s.c.z*43)))*2654435761u;static constexpr double q[4][3]={{.075,.145,.045},{.10,.17,.06},{.055,.105,.05},{.17,.16,.05}};const int k=int(rnd(int(id),1,45)*3.3);c=P{q[k][0],q[k][1],q[k][2]}*(.75+.5*rnd(int(id),2,45));const P x=h.local-s.c;const double rib=std::exp(-std::pow(x.dot(s.w)/std::max(.002,s.h.z*.09),2))*see(.012);c=c*(1+.55*rib);rough=.62;relief=.03;break;}      // crops of the beds
        case Dust:{c={.27,.245,.215};const double bare=std::clamp((.80-n.y)*1.7+1.1*n3(e.x,e.y*.22,e.z,1.7,161)+.6*n3(e.x,e.y*.3,e.z,.45,162)-.25,0.,1.)*see(.5);c=c*(1-bare)+P{.145,.135,.13}*bare;c=c*(1+.16*see(.05)*n3(e.x,e.y,e.z,.06,163));rough=.95;relief=.5*(1-.6*bare);break;}      // where it slid off, the shell under it shows
        case Rail:{const bool head=n.y>.9&&h.local.y>s.c.y+s.h.y-.002&&s.h.y<.02&&s.h.z<.04;const double dusty=std::clamp(.5+1.4*n3(e.x,e.y,e.z,.6,164),0.,1.);if(head){const double run=std::clamp((.026-std::abs((h.local-s.c).dot(s.w)))/.006,0.,1.);c=P{.115,.10,.09}*(1-run)+P{.62,.61,.59}*run;rough=.75-.55*run;metal=.9*run;swept=1;}else{c=P{.105,.092,.083}*(1-.5*dusty)+P{.27,.24,.21}*(.5*dusty);rough=.85;metal=.2*(1-dusty);}break;}      // bright only where the wheels run
        case Ballast:{      // the bed of the rails: a heap of broken stone, worn round, the sleepers half buried in it; the look goes down into it, dust lies between
            constexpr double a=.062,D=.080;const bool bed=s.h.x>1;const double v=see(a*.45)*std::clamp((n.y-.8)*8,0.,1.)*bed,way=std::exp(-std::pow(n3(e.x,0,e.z,2.6,213)/.085,2))*see(.3),fill=std::clamp(.02+.62*n3(e.x,0,e.z,.55,214)+.35*n3(e.x,0,e.z,.13,218)+.45*way,0.,.8);
            const auto off_=[&](double x){return x-(.375+.75*std::floor(x/.75));};const double edge_=.115+.012*n3(e.x,0,e.z,.09,229);const int beam=int(std::floor(h.local.x/.75));const double wood=bed&&n.y>.8?std::clamp((edge_-std::abs(off_(h.local.x)))/std::max(w,.004)+.5,0.,1.):0;
            const double silt=std::clamp(.30+.9*fill+.55*n3(e.x,0,e.z,.21,290)+.3*n3(e.x,0,e.z,.06,291),0.,.9);const P dusty=P{.27,.248,.217}*(1-.18*way),old=P{.118,.108,.099}*(.75+.5*rnd(beam,int(key&1023),238))*(1+.25*n3(e.x,0,e.z,.05,239)*see(.03)+.55*n3(h.local.x*15,0,h.local.z,.26,287)*see(.014)+.25*n3(h.local.x*4,0,h.local.z,.7,288)*see(.05)),plank=old*(1-silt)+dusty*silt;c=P{.185,.172,.158}*(1-.6*fill)+dusty*(.6*fill);c=c*(1-.8*wood)+plank*(.8*wood);
            if(v>0){const double sink=std::max(.12,-d.y),run=std::min(D/sink,1.45*a/std::sqrt(std::max(1e-6,1-sink*sink)));const P m=e+d*(run*.5);const int ix=int(std::floor(m.x/a)),iz=int(std::floor(m.z/a));
                struct Chip{double x,z,r,top,s[6],cx[6],cz[6];int i,j;};Chip chip[25];int count=0;
                for(int i=ix-2;i<=ix+2;++i)for(int j=iz-2;j<=iz+2;++j){const double x=(i+.12+.76*rnd(i,j,210))*a,z=(j+.12+.76*rnd(i,j,211))*a,r=a*(.34+.98*std::pow(rnd(i,j,219),2.1));if(std::hypot(x-m.x,z-m.z)>run*.5+r*1.2)continue;Chip& q=chip[count++];q.i=i;q.j=j;q.x=x;q.z=z;q.r=r;const double turn=6.2832*rnd(i,j,212);q.top=-D*(.06+.42*rnd(i,j,226))+(q.r-a*.55)*.45;q.top=std::min(q.top,-.001);
                    if(std::abs(off_(h.local.x+(x-e.x)*h.ax[0].x+(z-e.z)*h.ax[0].z))<.115&&rnd(i,j,240)>.34)q.top-=.036;
                    for(int k=0;k<6;++k){const double an=turn+k*1.0472+.7*(rnd(i,j,227+k)-.5);q.cx[k]=std::cos(an);q.cz[k]=std::sin(an);q.s[k]=k%2?.18+.62*rnd(i,j,233+k):1.2+1.3*rnd(i,j,233+k);}}
                int who=-1,face=0;const auto high=[&](double x,double z,double along){double best=std::abs(off_(h.local.x+(d.x*h.ax[0].x+d.z*h.ax[0].z)*along))<edge_?-.013:-1;who=-1;for(int n_=0;n_<count;++n_){const Chip& q=chip[n_];const double dx=x-q.x,dz=z-q.z;if(dx*dx+dz*dz>q.r*q.r*1.5)continue;double h_=q.top-.05*(dx*dx+dz*dz)/q.r;int f_=6;for(int k=0;k<6;++k){const double b_=q.top-q.s[k]*(dx*q.cx[k]+dz*q.cz[k]-q.r*(k%2?-.18+.44*rnd(q.i*7+k,q.j,241):.44+.24*rnd(q.i*7+k,q.j,242)));if(b_<h_){h_=b_;f_=k;}}if(h_>best){best=h_;who=n_;face=f_;}}return best;};
                double lo=0,hi=run;for(int k=1;k<=9;++k){const double s_=run*k/9;const P p=e+d*s_;if(high(p.x,p.z,s_)>=d.y*s_){hi=s_;break;}lo=s_;}for(int k=0;k<4;++k){const double s_=(lo+hi)/2;const P p=e+d*s_;(high(p.x,p.z,s_)>=d.y*s_?hi:lo)=s_;}
                const P p=e+d*hi;const double deep=std::max(-D,high(p.x,p.z,hi)),level=-D*(1.05-.95*fill),laid=std::clamp((level-deep)/.006+.5,0.,1.)*(who<0&&deep>-.02?.35:1.),dark=std::clamp(1+deep/(D*.95),.10,1.);const P soft=P{.4*n3(p.x,0,p.z,.04,218),1,.4*n3(p.x,0,p.z,.04,219)}.unit();P top_=plank,up=soft;
                if(who>=0){const Chip& q=chip[who];const double g=rnd(q.i,q.j,215);top_=g>.90?P{.29,.25,.195}:g<.14?P{.105,.099,.096}:P{.200,.186,.170};top_=top_*(.80+.4*rnd(q.i,q.j,216))*(1+.25*n3(p.x,0,p.z,.012,217)*see(.008));const double on=std::clamp((face==6?.62:face%2?.40:.10)*(.45+.6*fill)*(1+.9*n3(p.x,0,p.z,.03,289)),0.,.8);top_=top_*(1-on)+dusty*on;const P round=P{(p.x-q.x)*.10/q.r,1,(p.z-q.z)*.10/q.r}.unit(),cut=face==6?round:P{q.s[face]*q.cx[face],1,q.s[face]*q.cz[face]}.unit();up=(cut+round*.06+P{n3(p.x,0,p.z,.013,243),0,n3(p.x,0,p.z,.013,244)}*(.16*see(.008))).unit();}
                top_=top_*dark;c=c*(1-v)+(top_*(1-laid)+dusty*(laid*(.6+.4*dark)))*v;n=(n*(1-v)+(up*(1-laid)+soft*laid)*v).unit();}
            rough=.96;swept=1;break;}
        case Banded:c=mastPaint(e,w);rough=.86;break;
        case Iron:{const P q0=h.local-s.c;const double rust=std::clamp(.42+1.1*n3(e.x,e.y,e.z,.45,240)+.6*n3(e.x,e.y,e.z,.07,241),0.,1.),worn=std::clamp(1.4*n3(e.x,e.y,e.z,.16,242)-.62,0.,1.)*see(.06);c=P{.085,.080,.078}*(1-.55*rust)+P{.17,.105,.07}*(.55*rust);c=c*(1-worn)+P{.33,.32,.31}*worn;const double low=std::clamp(1-h.local.y/1.1,0.,1.),film=std::clamp(.04+.22*low+.55*n3(e.x,e.y*.6,e.z,.3,243)+(n.y>.6?.25:0.),0.,.5);c=c*(1-film)+P{.185,.165,.145}*film;rough=.82-.3*worn;metal=.35*(1-film);relief=.02;
            {const double hand=std::clamp(1-std::abs(h.local.y-1.09)/.045,0.,1.)*std::clamp(.55+.9*n3(e.x,e.y,e.z,.10,245),0.,1.)*see(.05),mud=std::clamp((.74-h.local.y)/.10,0.,1.)*std::clamp(.30+.28*n3(e.x,e.y*.5,e.z,.34,246)+.22*n3(e.x,e.y,e.z,.045,247)+.20*n3(e.x,e.y,e.z,.013,249)*see(.012)+(n.y>.6?.30:0.),0.,.80)*see(.06),chip=std::clamp(2.2*n3(e.x,e.y,e.z,.035,248)-1.05,0.,1.)*std::clamp((.8-h.local.y)/.2,0.,1.)*see(.02);
            c=c*(1-mud)+P{.30,.27,.225}*mud;c=c*(1-.7*chip)+P{.34,.32,.30}*(.7*chip);c=c*(1-.75*hand)+P{.40,.38,.35}*(.75*hand);rough=rough*(1-hand)+.45*hand;}      // the bar is rubbed bright by gloves; stones and dust strike the frame from below
            if(s.kind==civ::Cylinder&&s.h.x>.09&&s.h.x<.4){const double r_=std::hypot(q0.dot(s.u),q0.dot(s.w)),grease=std::clamp(1.15-r_/(.15+.05*n3(e.x,e.y,e.z,.05,244)),0.,1.)*see(.05);c=c*(1-.8*grease)+P{.02,.018,.016}*(.8*grease);rough=rough*(1-grease)+.38*grease;}break;}      // running gear: old dark iron, rust, a film of dust from below, grease round the axles
        case OreCar:{c=paintAt(h.house?house:0,key);const P q0=h.local-s.c;const double y=q0.y,cu=s.c.x*h.ln.z-s.c.z*h.ln.x,x=u-cu;double bare=std::clamp(.42+1.3*n3(e.x,e.y,e.z,.6,220)+.8*n3(e.x,e.y,e.z,.09,221)-.80,0.,1.)*see(.15),dust=0;
            if(steep<.6){const P along=P{h.n.z,0,-h.n.x}.unit();P push;for(int k=0;k<7;++k){const double dx=x-3.6*(rnd(int(key),k,222)-.5),dy=y-1.*(rnd(int(key),k,223)-.5),r=.09+.16*rnd(int(key),k,224),z=(dx*dx+dy*dy)/(r*r);if(z<6){const double w0=std::exp(-z);push=push+(along*dx+P{0,dy,0})*(w0*.95/r*see(.1));bare=std::max(bare,.85*std::clamp(w0*1.5-.75+.5*n3(e.x,e.y,e.z,.05,225),0.,1.)*see(.05));}}
                if(see(.03)>0){double bx=9;for(double g:{-1.2,0.,1.2})for(int o:{-1,1})bx=std::min(bx,std::abs(x-g-o*.105));const double cy=y-.085*std::floor(y/.085+.5),ty=std::abs(y-.50),cx=x-.085*std::floor(x/.085+.5),r1=std::hypot(bx,cy),r2=std::hypot(cx,ty),r=std::min(r1,r2);const double dy=r1<r2?cy:y-.50;if(r<.018){c=c*(1+.10*see(.03));push=push+(r1<r2?P{0,cy,0}+along*(bx*.8):P{0,y-.50,0}+along*cx)*(62*see(.03));}else if(r<.030&&dy<0)c=c*(1-.34*(1-(r-.018)/.012)*std::clamp(-dy/r,0.,1.)*see(.03));}
                const double hue_=.2126*c.x+.7152*c.y+.0722*c.z;double ink=0;const double tall=.40,left=-1.02,base=-.18;if(std::abs(h.ln.z)>std::abs(h.ln.x)&&y>base-.05&&y<base+tall+.05&&x>left-.1&&x<left+.95){const int no=100+int(rnd(int(key),9,226)*899);const int dg[3]={no/100,no/10%10,no%10};for(int k=0;k<3;++k){const double lx=(x-left-.30*k)/(tall/1.6),ly=(y-base)/(tall/1.6);if(lx<-.25||lx>1.25)continue;const double w1=w/(tall/1.6);ink=std::max(ink,std::clamp((.115-digit(dg[k],lx,ly))/(.02+w1)+.5,0.,1.));}}
                ink*=std::clamp(.95+.9*n3(e.x,e.y,e.z,.07,227)-.7*bare,0.,1.);c=c*(1-ink)+(hue_>.24?P{.06,.06,.06}:P{.58,.56,.50})*ink;
                dust=std::clamp(.75*std::clamp((-y-.15)/.45,0.,1.)+.45*n3(e.x,e.y*.3,e.z,.35,228)*std::clamp((y+.7),0.,1.)-.06,0.,.6);n=(n+push).unit();}
            c=c*(1-.75*bare)+P{.20,.175,.155}*(.75*bare);c=c*(1-dust)+P{.29,.265,.23}*dust;rough=.90;metal=0;relief=.02;break;}      // sides of the ore wagons: dents, rows of rivets, a painted number, bare edges, dust
        case Plate:{      // big painted sheets: seams, rivets, sheets of slightly different age, dents, ore dust run down from the rim, bare where the load strikes
            c=paintAt(h.house?h.house:0,key);const double sx=u/.98,ry=h.local.y/.62,cy=std::floor(ry),cx=std::floor(sx+.5*(int(cy)&1)),fx=(sx+.5*(int(cy)&1)-cx)*.98,fy=(ry-cy)*.62,seam=std::min(std::min(fx,.98-fx),std::min(fy,.62-fy)),tone=rnd(int(cx)*7+int(key&255),int(cy),250);c=c*(.80+.36*tone);if(tone>.88)c=c*.4+P{.23,.21,.19}*.6;
            const double run=std::clamp(.15+1.25*n3(u,e.y*.12,0,.17,251)+.5*n3(u,e.y*.3,0,.05,252),0.,1.)*see(.08),bare=std::clamp(-.25+1.3*n3(e.x,e.y,e.z,.55,253)+.8*n3(e.x,e.y,e.z,.08,254),0.,1.)*see(.12);c=c*(1-.7*bare)+P{.165,.135,.115}*(.7*bare);c=c*(1-.5*run)+P{.27,.245,.21}*(.5*run);
            c=c*(1-.5*std::clamp((.010-seam)/(.008+w)+.5,0.,1.)*see(.05));if(see(.03)>0&&seam>.02&&seam<.055){const double a_=std::min(fx,.98-fx)<std::min(fy,.62-fy)?fy:fx,g=a_-.09*std::floor(a_/.09+.5),z=std::hypot(g,seam-.037);if(z<.014)c=c*(1+.26*(1-z/.014)*see(.03));else if(z<.022)c=c*(1-.13*see(.03));}
            const double lift=.10*see(.3);n=(n+P{lift*n3(e.x,e.y,e.z,.45,255),lift*n3(e.x,e.y,e.z,.45,256),lift*n3(e.x,e.y,e.z,.45,257)}).unit();rough=.9;relief=.02;break;}
        case Slat:{      // rolling door: pressed sheet, shallow round slats, dust on their upper sides, handled and scraped low down
            c=paintAt(h.house?h.house:0,key);const double q=h.local.y/.155,f_=q-std::floor(q),v=see(.05)*(std::abs(n.y)<.5),slope=std::sin(6.28318*f_),groove=std::exp(-std::pow((f_<.5?f_:1-f_)/.10,2)),worn=std::clamp(.35+1.5*n3(e.x,e.y,e.z,.7,61)+.8*n3(e.x,e.y,e.z,.11,62)-.35+.35*std::exp(-std::max(0.,h.local.y)/.5),0.,1.);
            const double dust=std::clamp(.30+.5*n3(e.x,e.y*.4,e.z,.9,241)+.30*v*slope,0.,.8);c=c*(1-.45*worn)+P{.25,.24,.23}*(.45*worn);c=c*(1-.55*dust)+P{.30,.275,.24}*(.55*dust);c=c*(1-.22*groove*v-.05*(1-v));n=(n+P{0,.30*slope*v,0}).unit();rough=.9;relief=.02;break;}
        case Paint:{c=paintAt(h.house?house:0,key);const double worn=std::clamp(.5+1.5*n3(e.x,e.y,e.z,.7,61)+.8*n3(e.x,e.y,e.z,.11,62)-.35,0.,1.)*see(.2);c=c*(1-.6*worn)+P{.25,.24,.23}*(.6*worn);rough=.86+.08*worn;relief=.03;break;}      // dull: a smoother paint mirrors the sunlit hill with every man before it, sharp as glass
        case Track:{const double r=std::abs(std::abs((h.local-s.c).dot(s.u))-1.1);c=P{.40,.365,.31}*(1-.22*see(.8)*std::clamp(1-r/.45,0.,1.));rough=.95;relief=.22;break;}
        case Face:{const double y=e.y+3.2*n3(e.x,e.y*.4,e.z,60,141)+.7*n3(e.x,e.y,e.z,7,142),band=std::floor(y/2.6+1.4*rnd(int(std::floor(y/11)),3,143)),q=rnd(int(band),5,144);c=q<.16?P{.115,.10,.095}:q<.30?P{.33,.235,.15}:q<.42?P{.40,.37,.32}:P{.235,.215,.195}*(.85+.4*q);      // layers of old lava and rust-red ore, cut open
            if(steep<.75){const double hole=joint(u+.12*n3(e.x,e.y*.2,e.z,3,145),1.15,.05)*std::clamp(.5+1.6*n3(e.x,e.y,e.z,6,146),0.,1.),crack=joint(y,2.6,.03);c=c*(1-.45*hole)*(1-.35*crack);const double run=std::clamp(1.8*n3(e.x,e.y*.12,e.z,1.6,147)-.5,0.,1.)*see(1.);c=c*(1-.4*run)+P{.25,.225,.20}*(.4*run);}
            else c=P{.27,.245,.215}*(1+.3*n3(e.x,0,e.z,3.1,148)*see(3));rough=.95;relief=.10;break;}
        case Spoil:{static constexpr double q[4][3]={{.30,.27,.23},{.20,.185,.175},{.36,.30,.23},{.25,.21,.18}};const int k=int(rnd(int(std::floor(s.c.x/90)),int(std::floor(s.c.z/90)),76)*3.99);c=P{q[k][0],q[k][1],q[k][2]};rough=.97;relief=.14;break;}
        case Suit:c=P{.58,.56,.52}*(.8+.3*rnd(int(h.owner),2,77));rough=.8;relief=.05;break;
        case Cloth:c=enamel(key*3u+1)*(.7+.5*rnd(int(key),3,77));rough=.9;relief=.04;break;
        case Skin:{const double k=rnd(int(h.owner),4,77);c=P{.42,.26,.17}*(1-k)+P{.12,.07,.045}*k;rough=.6;break;}
        case Silver:c={.80,.80,.78};rough=.25;metal=.8;break;
        }
        // dust: thrown up at the feet of things and never washed off, lying on everything level that nobody walks on
        if(h.mat!=Shine&&h.mat!=Ember&&h.mat!=Frost&&h.mat!=Stop&&h.mat!=Go&&!wallLamp(h.mat)&&h.mat!=Beacon&&h.mat!=Front&&h.mat!=Hall&&h.mat!=Dust&&h.mat!=Track&&h.mat!=Rail&&h.mat!=Face&&h.mat!=Spoil&&h.mat!=Ballast&&h.mat!=Iron&&h.mat!=Banded&&h.mat!=Slat&&h.mat!=Plate&&h.mat!=Suit&&h.mat!=Cloth&&h.mat!=Skin&&h.mat!=Floor&&h.mat!=Wood&&h.mat!=Gloss&&h.mat!=Case&&h.mat!=Tile&&h.mat!=Leaf){const double lie=std::clamp((n.y-.55)*3,0.,1.)*(h.mat==Deck?.35+.5*std::clamp(n3(e.x,0,e.z,9,31)*1.4,0.,1.):.8),foot=h.house&&n.y<.5?std::exp(-std::max(0.,h.local.y)/1.1)*.55:0;const double k=std::clamp(std::max(lie,foot)*(.75+.5*n3(e.x,e.y,e.z,2.3,32)*see(1.5)),0.,.92)*(1-.95*swept);c=c*(1-k)+(h.mat==Deck?P{.33,.29,.24}:n.y>.55?P{.36,.33,.29}:P{.27,.24,.21})*k;rough=rough*(1-k)+.95*k;metal*=1-k;}
        if(h.mat!=Floor)c=c*(1+.10*lazy(see(12),[&]{return n3(e.x,e.y,e.z,17,91);})+.09*lazy(see(2.4),[&]{return n3(e.x,e.y*1.6,e.z,2.6,92);})+.09*lazy(see(.3),[&]{return n3(e.x,e.y,e.z,.33,93);}));
        if(relief>0){P m=n;for(double a:{2.7,.6,.13})if(const double v=see(a*.7)*(h.mat==Wall||h.mat==Trim||h.mat==Cast?(a>2?.04:a>.3?.12:.20):1.);v>0)m=m+P{n3(e.x,e.y,e.z,a,95),n3(e.x+300,e.y,e.z,a,95),n3(e.x,e.y,e.z+300,a,95)}*(relief*v);
            if(h.mat==Wall||h.mat==Cast||h.mat==Dust){const double a=.32,v=see(.1);if(v>0){const P q{std::floor(e.x/a),std::floor(e.y/a),std::floor(e.z/a)};const int i=int(unsigned(int(q.x))*73856093u^unsigned(int(q.y))*19349663u),k=int(q.z);if(rnd(i,k,81)<.10){const P m0{(q.x+.3+.4*rnd(i,k,82))*a,(q.y+.3+.4*rnd(i,k,83))*a,(q.z+.3+.4*rnd(i,k,84))*a},l=e-m0;const double r=.02+.05*rnd(i,k,85),z=(l-n*l.dot(n)).size()/r;if(z<1.4){m=m+(l-n*l.dot(n))*(1/r)*(-.8*v*(1.4-z));c=c*(z<1?1.25:1);}}}}      // pits of small meteors
            out.normal=m.unit();if(out.normal.dot(d)>-.02)out.normal=(out.normal-d*(out.normal.dot(d)+.02)).unit();}
        out.colour={std::clamp(c.x,.01,.9),std::clamp(c.y,.01,.9),std::clamp(c.z,.01,.9)};out.rough=rough;out.metal=metal;return true;}
    static civ::farwindows::Wall windows(const civ::Found& h,const Solid& s,unsigned key,double w,P d,P n){civ::farwindows::Wall q;if(!civ::farwindows::on())return q;const double l=std::hypot(h.ln.x,h.ln.z);if(l<.5)return q;const P side{h.ln.z/l,0,-h.ln.x/l},e=h.local-s.c,r=s.reach();const double wide=2*(std::abs(side.dot(s.u))*s.h.x+std::abs(side.dot(s.w))*s.h.z),high=2*r.y;
        if(h.mat==Hall){q.bays=std::max(1,int(wide/4.2));q.bay=wide/q.bays;q.storey=5;q.storeys=std::max(1,int(high/5));q.wide=q.bay-.35;q.high=4.6;q.kind=civ::farwindows::Work;}else{q.bays=1;q.storeys=1;q.bay=std::max(wide,2.);q.storey=std::max(high,3.3);q.wide=wide*.94;q.high=high*.90;      // farwindows looks for a pane 1.65 m over its floor: a small window is a body of its own, so its middle is put there
            const double k=rnd(int(key)^(int(std::floor(s.c.x*2))*7919+int(std::floor(s.c.z*2))*31),int(std::floor(s.c.y*2)),2);q.kind=k<.70?civ::farwindows::Always:k<.86?civ::farwindows::Home:k<.90?civ::farwindows::Work:civ::farwindows::Evening;const double tone=rnd(int(key),7,252);q.lamps=(tone<.55?P{1.12,.96,.74}:tone<.85?P{1.,1.,.97}:P{.84,1.,1.18})*(1.7+1.4*rnd(int(key),8,253));      // nobody here lives by daylight: the rooms burn stronger lamps, in the colour their people chose
            }
        if(h.mat==Hall){q.u=e.dot(side)+wide/2;q.y=e.y+r.y;q.glass=q.wide*q.high/(q.bay*q.storey);}else{q.u=e.dot(side)+q.bay/2;q.y=e.y+1.65;q.glass=.94*.90;}q.house=key;q.facing=std::abs(n.dot(d));const double flat=std::max(.15,std::sqrt(std::max(0.,1-d.y*d.y)));q.du=w/std::clamp(q.facing/flat,.1,1.);q.dy=w/flat;return q;}
    LandShade shade;bool dusk(P o,P d)const{static const int on=[]{const char* q=getenv("PERI_CIV_RIMDUSK");return q?std::atoi(q):0;}();return on>0&&(on>1||!rimBounce)&&shade.hidden(o.x,o.y,o.z,d.x,d.y,d.z);}
    bool blocks(P o,P d,double from,double far,double)const override{
#ifdef RIM_CLOCK
        RimClock::on=(++RimClock::tick&63)==0;RimClock::wide=0;const bool r=RimClock::run(7,[&]{return blocks_(o,d,from,far);});RimClock::on=false;return r;}
#else
        return blocks_(o,d,from,far);}
#endif
    // ---- shadow rays in bundles, as cinder-capital in my-forms.hpp: the same rays, the same bodies, the same answers as blocks(), one walk. PERI_CIV_LAMPFAN, PERI_CIV_SUNFAN, PERI_CIV_SUN8.
    bool netShut(P o,P d,double far)const{civ::Found q;q.t=far;return netRoot>=0&&net.trace(netRoot,o,d,lampray::FROM,q,true);}
    // One walk for the unblocked rays of a lamp or sun. A net may
    // have copies nested deeper than the packet walk supports.
    unsigned net8(const lampray::Rays8& from,const lampray::Rays8& way,const lampray::V8& far,unsigned want)const{
        if(!want||netRoot<0)return 0;
        unsigned hit=0;
        if(want&(want-1)){
            lampray::Body last{};
            bool deeper=false;
            hit=lampray::Wide::get().many(net,netRoot,from,way,far,want,last,deeper)&want;
            if(!deeper)return hit;
        }
        for(unsigned rest=want&~hit;rest;rest&=rest-1){
            const int i=__builtin_ctz(rest);
            if(netShut({from.x[i],from.y[i],from.z[i]},{way.x[i],way.y[i],way.z[i]},far[i]))hit|=1u<<i;
        }
        return hit;
    }
    struct FanNote {lampray::Memory memory;unsigned long long whose=0;bool over=true;int count=0;lampray::Body found[lampray::MOST];};static FanNote& fanNote(){static thread_local FanNote q;return q;}
    bool fan(P o,const P* way,const double* far,int rays,double r,int lamp,unsigned& shut)const override{
        FanNote& q=fanNote();auto& note=q.memory.of(&f,std::max(0,lamp));if(note.lamp!=lamp){note.lamp=lamp;note.body.what=nullptr;}
        lampray::Cone c(f);c.rays=rays;c.list=rays>1;for(int i=0;i<rays;++i)c.far[i]=far[i];if(note.body.what)for(int i=0;i<rays;++i)if(lampray::hits(note.body,o,way[i],far[i]))c.shut|=1u<<i;
        q.whose=serial;q.over=true;q.count=0;if(c.shut!=c.all()){c.walk(root,o,way,r,0);if(c.deeper)return false;if(c.last.what)note.body=c.last;q.over=c.over||!c.list;q.count=c.count;for(int i=0;i<c.count;++i)q.found[i]=c.found[i];}
        shut=c.shut;for(int i=0;i<rays;++i)if(!(shut>>i&1)&&netShut(o,way[i],far[i]))shut|=1u<<i;return true;}
    bool more(P o,P d,double far)const override{const FanNote& q=fanNote();if(q.whose!=serial||q.over)return blocks(o,d,lampray::FROM,far,0);for(int i=0;i<q.count;++i)if(lampray::hits(q.found[i],o,d,far))return true;return netShut(o,d,far);}
    static void eightOf(const P* o,const P* d,lampray::Rays8& a,lampray::Rays8& b){for(int i=0;i<8;++i){a.x[i]=o[i].x;a.y[i]=o[i].y;a.z[i]=o[i].z;b.x[i]=d[i].x;b.y[i]=d[i].y;b.z[i]=d[i].z;}}
    bool eight(const P* o,const P* d,const double* far,unsigned want,int lamp,unsigned& shut)const override{
        static thread_local lampray::Memory memory;auto& note=memory.of(&f,std::max(0,lamp));if(note.lamp!=lamp){note.lamp=lamp;note.body.what=nullptr;}
        lampray::Rays8 a,b;eightOf(o,d,a,b);lampray::V8 l;for(int i=0;i<8;++i)l[i]=far[i];bool deeper=false;shut=lampray::Wide::get().many(f,root,a,b,l,want,note.body,deeper)&want;if(deeper&&shut!=want)return false;
        shut|=net8(a,b,l,want&~shut);return true;}
    bool sunWide()const override{return true;}
    unsigned sun8(const P* o,const P* d,double far,unsigned want)const override{
        unsigned shut=0;const auto single=[&]{for(int j=0;j<8;++j)if((want&~shut)>>j&1&&blocks(o[j],d[j],lampray::FROM,far,0))shut|=1u<<j;return shut;};if(!(want&(want-1)))return single();
        if(far>1e5)for(int j=0;j<8;++j)if(want>>j&1&&dusk(o[j],d[j]))shut|=1u<<j;if(shut==want)return shut;
        static thread_local lampray::Body note;static thread_local unsigned long long whose=0;if(whose!=serial){whose=serial;note=lampray::Body{};}
        lampray::Rays8 a,b;eightOf(o,d,a,b);lampray::V8 l;for(int i=0;i<8;++i)l[i]=far;const unsigned ask=want&~shut;bool deeper=false;shut|=lampray::Wide::get().many(f,root,a,b,l,ask,note,deeper)&ask;if(deeper)return single();
        return shut|net8(a,b,l,want&~shut);}
    struct SunNote {unsigned long long whose=0;bool over=true;int count=0;lampray::Body found[96];};static SunNote& sunNote(){static thread_local SunNote q;return q;}
    bool sunFan(P o,const P* way,int rays,double spread,double far,unsigned& shut)const override{if(rays>7)return false;SunNote& q=sunNote();q.whose=0;const unsigned all=(1u<<rays)-1;unsigned dim=0;if(far>1e5)for(int j=0;j<rays;++j)if(dusk(o,way[j]))dim|=1u<<j;
        shut=dim;bool over=false,deeper=false;if(dim!=all){static thread_local unsigned long long whose=0;static thread_local lampray::Body note;if(whose!=serial){whose=serial;note=lampray::Body{};}
            lampray::Rays8 d;for(int j=0;j<8;++j){const P& a=way[j<rays?j:0];d.x[j]=a.x;d.y[j]=a.y;d.z[j]=a.z;}shut|=lampray::Wide::get().beam(f,root,o,d,far,spread,all&~dim,note,q.found,96,q.count,over,deeper);if(deeper)return false;}
        const bool some=shut!=all;for(int j=0;j<rays;++j)if(!(shut>>j&1)&&netShut(o,way[j],far))shut|=1u<<j;
        if(shut&&shut!=all&&!over&&some){q.whose=serial;q.over=false;}return true;}
    bool sunMore(P o,P d,double far)const override{const SunNote& q=sunNote();if(q.whose!=serial||q.over)return blocks(o,d,lampray::FROM,far,0);if(far>1e5&&dusk(o,d))return true;for(int i=0;i<q.count;++i)if(lampray::hits(q.found[i],o,d,far))return true;return netShut(o,d,far);}
    // The bodies that hid a sun from this thread's last points are asked first (PERI_CIV_RIMLAST=0: not). If one hides it again, that is the answer; if none does, nothing is decided and the whole city is asked. Time only, never the picture.
    struct SunLast {static constexpr int Slots=6;unsigned long long whose=0;lampray::Body b[Slots];};static SunLast& sunLast(){static thread_local SunLast q;return q;}
    bool sunShut(P o,P d,double far)const{SunLast& q=sunLast();if(q.whose!=serial){q=SunLast{};q.whose=serial;}
        for(int i=0;i<SunLast::Slots;++i)if(q.b[i].what&&lampray::hits(q.b[i],o,d,far)){if(i)std::swap(q.b[i],q.b[i-1]);return true;}
        lampray::Cone c(f);c.rays=1;c.far[0]=far;const bool shut=c.walk(root,o,&d,0,0)||c.shut;if(c.deeper&&!shut){civ::Found h;h.t=far;if(f.trace(root,o,d,lampray::FROM,h,true))return true;}
        if(shut){if(c.last.what){q.b[SunLast::Slots-1]=c.last;std::rotate(q.b,q.b+SunLast::Slots-1,q.b+SunLast::Slots);}return true;}return netShut(o,d,far);}
    bool blocks_(P o,P d,double from,double far)const{if(far>1e5&&dusk(o,d))return true;static const bool last=[]{const char* q=getenv("PERI_CIV_RIMLAST");return !q||*q!='0';}();if(last&&far>1000&&from==lampray::FROM)return sunShut(o,d,far);civ::Found h;h.t=far;if(f.trace(root,o,d,from,h,true))return true;civ::Found q;q.t=far;return netRoot>=0&&net.trace(netRoot,o,d,from,q,true);}
    int veils(P o,P d,double from,double far,double pixel,FormVeil* out,int most)const override{FormVeil a[6],b[6];const int lim=std::min(most,6),n=paneVeils(o,d,from,far,pixel,a,lim),k=laceVeils(o,d,from,far,pixel,b,lim);int i=0,j=0,m=0;while(m<most&&(i<n||j<k))out[m++]=j>=k||(i<n&&a[i].t<=b[j].t)?a[i++]:b[j++];return m;}
    // what a pane mirrors: the ray goes on from the pane into the city; the lamps around the point it meets light it, as far as they see it. PERI_CIV_RIMPANE=0: none
    P image(P p,P r,double pixel)const{civ::Found h;h.t=400;P got{0,0,0};if(!f.trace(root,p,r,.05,h))return got;FormHit q;surface(p,r,pixel,h,q);got=q.glow;const P e=p+r*h.t,n=q.normal,from=e+q.flat*.03;const auto it=square.find(cellOf(int(std::floor(e.x/side_)),int(std::floor(e.z/side_))));if(it==square.end())return got;
        double light=0;P sum{0,0,0};for(const int i:it->second){const Bulb& b=every[size_t(i)];const P to=b.c-e;const double r2=to.size(),reach=reachOf(b.area);if(r2>=reach||r2<1e-3)continue;const P way=to*(1/r2);const double lean=n.dot(way);if(lean<=0)continue;const double give=candela(b.area)*lean*b.beam(way)*ease(reach,reach*2/3,r2)/(r2*r2+b.area/M_PI);if(give<std::max(1.,.12*light))continue;
            const P go=b.c-from;const double L=go.size();civ::Found s;s.t=L-.05;if(L>.1&&f.trace(root,from,go*(1/L),1e-3,s,true))continue;light+=give;sum=sum+hueOf(b.hue)*double(peri::civ::lampvalue::listCandela(float(give)));}
        const double k=1-q.metal;return got+P{sum.x*q.colour.x*k,sum.y*q.colour.y*k,sum.z*q.colour.z*k};}
    int paneVeils(P o,P d,double from,double far,double pixel,FormVeil* out,int most)const{static const bool mirror_=[]{const char* q=getenv("PERI_CIV_RIMPANE");return !q||*q!='0';}();int m=0;double a=from;while(m<most&&m<6){civ::Found h;h.t=far;if(!g.trace(panes,o,d,a,h))break;FormVeil& v=out[m++];v=FormVeil{};v.t=h.t;P q=h.n;if(q.dot(d)>0)q=q*-1;v.flat=q;v.share=.09+.50*std::pow(1-std::abs(q.dot(d)),5);if(mirror_){v.colour={.035,.04,.038};v.rough=.05;if(m<=2&&pixel>0&&pixel<.05)v.glow=image(o+d*v.t,d-q*(2*q.dot(d)),pixel*(v.t+1));}else{v.colour={.42,.47,.45};v.rough=.08;}a=h.t+.12;}return m;}
    struct Bulb {P c;double area;int hue=0;P out{0,0,0};bool wall=false;double beam(P way)const{return wall?ease(wallEdge,wallFull,-wallAim(out).dot(way)):ease(-.05,.8,way.y);}};
    void bulbs(int which,P o,double far,std::vector<Bulb>& out)const{const auto& q=f.part[size_t(which)];if(q.node.empty()||!lampIn[size_t(which)])return;int st[64],n=0;st[n++]=0;while(n){const auto& c=q.node[size_t(st[--n])];const double x=std::max({c.lo[0]-o.x,0.,o.x-c.hi[0]}),y=std::max({c.lo[1]-o.y,0.,o.y-c.hi[1]}),z=std::max({c.lo[2]-o.z,0.,o.z-c.hi[2]});if(x*x+y*y+z*z>far*far)continue;if(c.b>=0){st[n++]=c.a;st[n++]=c.b;continue;}
        for(int i=c.a;i<c.a-c.b;++i){const int k=q.order[size_t(i)];if(k>=0){const Solid& s=q.solid[size_t(k)];if(lamp(s.mat))out.push_back({s.c-P{0,s.h.y+.02,0},4*s.h.x*s.h.z,plain(s.mat)==Ember?1:plain(s.mat)==Frost?2:s.mat==Stop?3:s.mat==Go?4:0,s.w,wallLamp(s.mat)});}else{const Copy& e=q.copy[size_t(-1-k)];if(!lampIn[size_t(e.part)])continue;const size_t was=out.size();const P r=o-e.at;bulbs(e.part,{r.dot(e.u)/e.sx,r.dot(e.v)/e.sy,r.dot(e.w)/e.sz},far,out);for(size_t j=was;j<out.size();++j){out[j].c=e.at+e.u*(out[j].c.x*e.sx)+e.v*(out[j].c.y*e.sy)+e.w*(out[j].c.z*e.sz);out[j].out=e.u*out[j].out.x+e.v*out[j].out.y+e.w*out[j].out.z;}}}}}
    static double lampFar(){static const double v=[]{const char* q=getenv("PERI_CIV_RIMLAMPS");return q?std::atof(q):9000.;}();return v;}
    static double candela(double area){return 2500*area*4;}
    static double reachOf(double area){return std::clamp(std::sqrt(candela(area)/.5),6.,area>.6?120.:50.);}
    // LIGHT OF THE LAMPS THE ENGINE'S LIST NO LONGER HOLDS: every lamp is lit by one of the two, never by both
    std::vector<Bulb> every;std::unordered_map<long long,std::vector<int>> square;static constexpr double side_=32;
    static long long cellOf(int i,int k){return (long long)i*1000003ll+k;}
    // The daylight paths already need every lamp in world coordinates.
    // Reuse that immutable list wherever all existing traversal bounds
    // are provably open. Outside the certified box use the ordinary walk.
    struct LampEyes {
        P lo,hi;
        bool inside(P eye)const{
            return lo.x<=eye.x&&eye.x<=hi.x&&lo.y<=eye.y&&eye.y<=hi.y&&lo.z<=eye.z&&eye.z<=hi.z;
        }
        LampEyes through(const civ::Copy& e)const{
            const P l=lo-e.at,h=hi-e.at;
            auto edge=[&](P v,double scale,bool upper){
                const bool high=upper!=(scale<0);
                const P r{(v.x>=0)==high?h.x:l.x,(v.y>=0)==high?h.y:l.y,(v.z>=0)==high?h.z:l.z};
                return r.dot(v)/scale;
            };
            return {{edge(e.u,e.sx,false),edge(e.v,e.sy,false),edge(e.w,e.sz,false)},
                    {edge(e.u,e.sx,true),edge(e.v,e.sy,true),edge(e.w,e.sz,true)}};
        }
    };
    LampEyes nearby{{1,1,1},{-1,-1,-1}};
    bool lightsReach(int which,const LampEyes& eye,double far)const{
        const auto& q=f.part[size_t(which)];
        if(q.node.empty()||!lampIn[size_t(which)])return true;
        // Transformation extrema use the same subtractions, dot products
        // and divisions as bulbs(). Their arguments are monotone between
        // these endpoints, including with round-to-nearest arithmetic.
        for(const auto& c:q.node){
            const double x=std::max({c.lo[0]-eye.lo.x,0.,eye.hi.x-c.hi[0]});
            const double y=std::max({c.lo[1]-eye.lo.y,0.,eye.hi.y-c.hi[1]});
            const double z=std::max({c.lo[2]-eye.lo.z,0.,eye.hi.z-c.hi[2]});
            if(!(x*x+y*y+z*z<=far*far))return false;
        }
        for(const auto& e:q.copy)if(lampIn[size_t(e.part)]){
            if(!(std::abs(e.sx)>0&&std::abs(e.sy)>0&&std::abs(e.sz)>0))return false;
            if(!lightsReach(e.part,eye.through(e),far))return false;
        }
        return true;
    }
    void lightsZone(){
        const double far=lampFar();
        if(!(far>0&&far<=1e9)||every.empty())return;
        // Find an interior region around the physical light distribution.
        // Include the origin used by spread() to collect every lamp.
        civ::Box3 bounds;
        for(const auto& l:every)bounds.add(l.c,l.c);
        const P c=(bounds.lo+bounds.hi)*.5;
        double yes=0,no=far;
        for(int i=0;i<8;++i){
            const double a=(yes+no)*.5;
            LampEyes region{{std::min(0.,c.x-a),std::min(0.,c.y-a),std::min(0.,c.z-a)},
                            {std::max(0.,c.x+a),std::max(0.,c.y+a),std::max(0.,c.z+a)}};
            if(lightsReach(root,region,far)){nearby=region;yes=a;}
            else no=a;
        }
    }

    void spread(){bulbs(root,{0,0,0},1e9,every);lightsZone();for(size_t n=0;n<every.size();++n){const Bulb& q=every[n];const double r=reachOf(q.area);for(int i=int(std::floor((q.c.x-r)/side_));i<=int(std::floor((q.c.x+r)/side_));++i)for(int k=int(std::floor((q.c.z-r)/side_));k<=int(std::floor((q.c.z+r)/side_));++k)square[cellOf(i,k)].push_back(int(n));}std::fprintf(stderr,"rim-city lamps: %zu, in %zu squares\n",every.size(),square.size());}
    static double ease(double a,double b,double x){const double q=std::clamp((x-a)/(b-a),0.,1.);return q*q*(3-2*q);}
    P farLamps(P eye,P e,P n)const{static const bool on=[]{const char* q=getenv("PERI_CIV_RIMFAR");return !q||std::atoi(q)!=0;}();P sum{0,0,0};if(!on)return sum;const auto it=square.find(cellOf(int(std::floor(e.x/side_)),int(std::floor(e.z/side_))));if(it==square.end())return sum;
        double light=0;const double start=.02+2e-5*(e-eye).size();const P from=e+n*start;for(const int i:it->second){const Bulb& q=every[size_t(i)];if((q.c-eye).size()<=lampFar())continue;const P to=q.c-e;const double r=to.size(),reach=reachOf(q.area);if(r>=reach||r<1e-3)continue;const P way=to*(1/r);const double lean=n.dot(way);if(lean<=0)continue;const double give=candela(q.area)*lean*q.beam(way)*ease(reach,reach*2/3,r)/(r*r+q.area/M_PI);if(give<std::max(.5,.04*light))continue;
            const P go=q.c-from;const double L=go.size();civ::Found h;h.t=L-.05;if(L>.1&&f.trace(root,from,go*(1/L),1e-3,h,true))continue;light+=give;sum=sum+hueOf(q.hue)*double(peri::civ::lampvalue::listCandela(float(give)));}
        return sum;}
    void lamps(P eye,std::vector<FormLamp>& out)const override{
        std::vector<Bulb> selected;
        const bool local=nearby.inside(eye);
        if(!local)bulbs(root,eye,lampFar(),selected);
        const auto& list=local?every:selected;
        out.reserve(out.size()+list.size());
        for(const Bulb& q:list){
            if((q.c-eye).size()>lampFar())continue;
            FormLamp l;
            const double I=2500*q.area*4;
            l.at=q.c;l.power=hueOf(q.hue)*peri::civ::lampvalue::listCandela(float(I));
            l.size=std::max(.02,std::sqrt(q.area/M_PI));
            l.aim=q.wall?wallAim(q.out):P{0,-1,0};
            l.edge=q.wall?wallEdge:-.05;l.full=q.wall?wallFull:.8;
            l.reach=reachOf(q.area);out.push_back(l);
        }
        if(rimBeam()){const double c=std::cos(spin),s=std::sin(spin);const P sun{rimSun.x*c-rimSun.z*s,rimSun.y,rimSun.x*s+rimSun.z*c};const auto q=fan_(sun);const double k=.9*rimPower*moonfield::soft(-.115,.047,sun.y)/peri::civ::lampvalue::gain();
            for(size_t i=0;i<q->all.size();++i){const Blade& b=q->all[i];if(!b.lit)continue;const double r=(aims[i]-b.at).size(),lean=std::abs(b.n.dot(b.to)),wide=std::sqrt(b.w*b.h*lean*4/M_PI),soft_=.5+r*.0047;FormLamp l;l.at=b.at+b.to*7;const double R=r-7;l.power=P{1.084,1.032,.978}*(k*(R*R+.01));l.size=.1;l.aim=b.to;l.edge=std::cos(std::atan((wide+soft_)/R));l.full=std::cos(std::atan(std::max(1.,wide-soft_)/R));l.reach=R*3;out.push_back(l);}}}
    static std::shared_ptr<const Form> make(unsigned seed,double){static std::mutex lock;static std::map<unsigned,std::shared_ptr<const Form>> all;const std::lock_guard<std::mutex> hold(lock);auto& q=all[seed];if(!q)q=std::make_shared<RimCity>(seed);return q;}
};
// The blades, turned anew for every picture time. The form stands with the city's spin, so the sun is turned into its axes here.
struct RimMirrors final:Form {
    std::shared_ptr<const Form> town;Forest f;int root=-1;
    explicit RimMirrors(unsigned seed):town(RimCity::make(seed,0)){const RimCity& t=static_cast<const RimCity&>(*town);const double c=std::cos(t.spin),s=std::sin(t.spin);const P sun{rimSun.x*c-rimSun.z*s,rimSun.y,rimSun.x*s+rimSun.z*c};const auto q=t.fan_(sun);int lit=0;for(const auto& m:q->all)lit+=m.lit;std::fprintf(stderr,"rim-mirrors sun %.4f %.4f %.4f (x along the crest, y up, z out), %d of %zu lit\n",sun.x,sun.y,sun.z,lit,q->all.size());Build b;
        for(const auto& m:q->all){const auto turned=[&](Solid& k){k.w=m.n;k.u=m.u;k.v=m.v;};const int nx=std::max(2,int(m.w/6)),ny=std::max(2,int(m.h/6));for(int i=0;i<nx;++i)for(int k=0;k<ny;++k)turned(b.put(civ::Box,m.at+m.u*((2.*i+1-nx)*m.w/nx)+m.v*((2.*k+1-ny)*m.h/ny)+m.n*(.5+.05*((i+k)&1)),{m.w/nx-.09,m.h/ny-.09,.10},RimCity::Silver));
            for(int e:{-1,1}){turned(b.put(civ::Box,m.at+m.u*(e*(m.w+.45))+m.n*.35,{.55,m.h+.95,.70},RimCity::Cast));turned(b.put(civ::Box,m.at+m.v*(e*(m.h+.45))+m.n*.35,{m.w+.95,.55,.70},RimCity::Cast));}b.rod(m.at-m.n*9-m.u*m.w*.16,m.at-m.n*9+m.u*m.w*.16,1.5,RimCity::Metal);
            for(int i=0;i<=nx;i+=2)b.rod(m.at+m.u*((2.*i-nx)*m.w/nx)-m.v*m.h-m.n*.5,m.at+m.u*((2.*i-nx)*m.w/nx)+m.v*m.h-m.n*.5,.28,RimCity::Metal);for(int k=0;k<=ny;k+=2)b.rod(m.at+m.v*((2.*k-ny)*m.h/ny)-m.u*m.w-m.n*1.,m.at+m.v*((2.*k-ny)*m.h/ny)+m.u*m.w-m.n*1.,.28,RimCity::Metal);b.rod(m.at-m.n*9-m.u*m.w*.5,m.at-m.n*9+m.u*m.w*.5,.6,RimCity::Metal);for(int e:{-1,1})for(int k:{-1,1})b.rod(m.at-m.n*9+m.u*(e*m.w*.4),m.at-m.n*.8+m.u*(e*m.w*.7)+m.v*(k*m.h*.7),.25,RimCity::Metal);}
        root=f.add(b.take());const auto& e=f.part[size_t(root)].box;lo=e.lo;hi=e.hi;}
    bool trace(P o,P d,double from,double far,double,FormHit& out)const override{civ::Found h;h.t=far;if(!f.trace(root,o,d,from,h))return false;out=FormHit{};out.t=h.t;P n=h.n;if(n.dot(d)>0)n=n*-1;out.flat=out.normal=n;const bool face=h.mat==RimCity::Silver;out.colour=face?P{.90,.91,.92}*(.80+.20*rnd(int(std::floor(h.what->c.x*3)),int(std::floor(h.what->c.y*3)),121)):h.mat==RimCity::Cast?P{.10,.092,.085}:P{.34,.35,.36};out.rough=face?.10:h.mat==RimCity::Cast?.8:.42;out.metal=face?.89:h.mat==RimCity::Cast?0.:.65;return true;}
    bool blocks(P o,P d,double from,double far,double)const override{civ::Found h;h.t=far;return f.trace(root,o,d,from,h,true);}
    static std::shared_ptr<const Form> make(unsigned seed,double){rimTurning=true;rimMade=rimSun;return std::make_shared<RimMirrors>(seed);}
};
// A ray that a wall throws back and that leaves the city: the share of this sun's beam the land across sends along it. In the axes of the place. PERI_CIV_RIMOVER=0: none, as before
inline double rimOver(P o,P d,P sun){static const bool on=[]{const char* q=getenv("PERI_CIV_RIMOVER");return !q||*q!='0';}();if(!on||!rimTown)return 0;const double c=std::cos(rimTown->spin),s=std::sin(rimTown->spin);return rimTown->over.light(o.x*c-o.z*s,o.y,o.x*s+o.z*c,d.x*c-d.z*s,d.y,d.x*s+d.z*c,sun.x*c-sun.z*s,sun.y,sun.x*s+sun.z*c);}
}}
