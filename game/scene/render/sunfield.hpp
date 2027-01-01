#pragma once
#include "voxel.hpp"
#include "stellar-transit.hpp"
#include "ephemeris.hpp"
#include <algorithm>
#include <array>
#include <cmath>
// Finite-aperture solar transmission through a spherical atmosphere.
// Both discs share physical column density and differ only in angle.
// Constructed once, before frame work. Units are Mm and inverse Mm.
namespace peri::radiometry {
// What the eye calls white: sun and sky together on level ground by day, 5500 K (CIE D55), as a camera set to daylight.
// Light under the air of Pelagos at 45 degrees is the same to 2 %. The bare star above the air is bluer.
struct Daylight {static constexpr float red=1.f,green=.894f,blue=.745f;};
inline V primary(){
    const V c(1,.944f,.843f);
    return ephemeris::enabled()?c*float(ephemeris::sun().mainFlux):c;
}
inline V amber(){
    const V c=V(1.33f,.863f,.527f)*.112f;
    return ephemeris::enabled()?c*float(ephemeris::sun().amberFlux):c;
}
inline F disk(F value){
    // Area of a circular segment. Fit after factoring out the
    // three-halves-power edge singularity. Maximum area error 1e-4.
    F x=lo(1,absF(value)),a=1-x;
    F cut=a*sqrtF(a)*(.6002108774f-a*(.090047733f+a*(.007901462f+a*(.001988437f-a*(.0001953f-.0004685453f*a)))));
    return sel(value<0,cut,1-cut);
}
struct GasPath {
    struct Species {
        double radius,cap,hm,ha;
        double ray[3],aerosol[3],ozone[3];
    };
    static constexpr Species mixture(int body){
        if(body==0)return {10.00779,.13521,.0087,.00145,
            {5.802,13.558,33.1},{3.76,3.76,3.76},{.65,1.881,.085}};
        if(body==3)return {14.00772,.13528,.01123,.00418,
            {.123172/.01123,.241/.01123,.502452/.01123},
            {.149/.00418,.259/.00418,.484/.00418},{0,0,0}};
        return {11.00741,.13559,.005,.0025,      // thin and dry, with ice dust near the ground, from the facts of Glacia: planets/live/air.cpp
            {2.578,6.024,14.708},{32.00,32.00,32.00},{0,0,0}};
    }
    static constexpr int nx=273,ny=81;
    static constexpr double disk=.0055,step=.074;
    const Species p;
    int bodyId;
    alignas(64) unsigned ray[2][nx*ny];
    // A row pair is reused when every lane is in the same angular
    // cell. Decoding 10-bit endpoints and subtracting them is exact.
    // Keep packed words for divergent packets, including limb rays.
    struct Segment {Vec start,delta;};
    alignas(64) Segment decoded[2][nx*ny];
    static constexpr double edge(double q){return q/(q+step);}
    static constexpr double angle(double x){return step*x/(1-x);}
    struct Pair {double u,w;};
    using Colour=std::array<double,3>;
    static Colour integrate(const Species& p,double h,double mu){
        // 12 point Gauss-Legendre on each near and far chord branch,
        // squared towards the tangent. The ozone term is integrated
        // separately on each side of its concentration maximum.
        constexpr Pair points[]={
            {.0092196828766404,.0235876681932559},{.0479413718147626,.0534696629976592},
            {.115048662902848,.0800391642716731},{.206341022856691,.101583713361533},
            {.316084250500910,.116746268269177},{.437383295744266,.124573522906701},
            {.562616704255734,.124573522906701},{.683915749499090,.116746268269177},
            {.793658977143309,.101583713361533},{.884951337097152,.0800391642716731},
            {.952058628185237,.0534696629976592},{.990780317123360,.0235876681932559}};
        const double r=p.radius+h,k=mu*r;
        const double end=std::sqrt(k*k+(p.cap-h)*(r+p.radius+p.cap))-k;
        const double mid=std::max(0.,-k);
        double air=0,dust=0,ozone=0;
        auto half=[&](double sign,double distance){
            for(auto [u,w]:points){
                double x=mid+sign*(distance*u*u);
                double y=std::max(0.,std::sqrt(r*r+x*(x+2*k))-p.radius);
                double area=2*distance*u*w;
                air+=area*std::exp(-y/p.hm);
                dust+=area*std::exp(-y/p.ha);
            }
        };
        if(mid>0)half(-1,mid);
        half(1,end-mid);
        if(p.ozone[0]>0){
            // A triangular ozone profile between 10 and 40 km. The
            // primitive of sqrt(t^2+b^2) is exact along each shell.
            const double b2=std::max(0.,r*r-k*k);
            auto I=[&](double t,double top){
                if(b2<1.e-10)return t*(top-.5*t);
                double u=std::sqrt(t*t+b2);
                return t*(top-.5*u)-.5*b2*std::asinh(t/std::sqrt(b2));
            };
            auto shell=[&](double above){
                double t=p.radius+above,x=std::sqrt(std::max(0.,t*t-b2));
                return I(x,t)-I(std::clamp(k,-x,x),t);
            };
            ozone=(shell(.04)-2*shell(.025)+shell(.01))/.015;
        }
        Colour out;
        for(int i=0;i<3;i++)out[i]=std::exp(-air*p.ray[i]-dust*p.aerosol[i]-ozone*p.ozone[i]);
        return out;
    }
    explicit GasPath(int body):p(mixture(body)),bodyId(body){
        // Cache central rays first. Integrate the stellar disc by
        // interpolation in the same angular grid, never across the
        // horizon. The partial-disc boundary is an integration limit.
        constexpr int na=12;
        struct Point {double x,w;};
        Point theta[na];
        for(int j=0;j<na;j++){
            const double a=(j+.5)/na;
            theta[j]={a,1./na};
        }
        for(int j=0;j<ny;j++){
            double v=double(j)/(ny-1),h=p.cap*v*v;
            double cut=std::sqrt(h*(2*p.radius+h))/(p.radius+h);
            std::array<Colour,nx> center;
            double top=edge(1+cut),extent=edge(1+cut+disk);
            for(int i=0;i<nx;i++){
                double delta=angle(top*i/(nx-1));
                center[i]=integrate(p,h,std::min(1.,delta-cut));
            }
            for(int i=0;i<nx;i++){
                double delta=angle(extent*i/(nx-1))-disk,mu=std::min(1.,delta-cut);
                double sine=std::sqrt(std::max(0.,1-mu*mu));
                for(int source=0;source<2;source++){
                    const double aperture=source?.0029:disk;
                    Colour sum{};
                    double start=delta>=aperture?-1:std::clamp(-delta/(aperture*std::max(sine,.00001)),-1.,1.);
                    double area=(std::acos(start)-start*std::sqrt(1-start*start))/3.141592653589793;
                    double weights=0;
                    if(start<1)for(auto [a,w]:theta){
                        double q=start+(1-start)*a;
                        double scale=aperture*q;
                        double z=std::max(0.,mu*(1-.5*scale*scale)+sine*scale+cut);
                        double b=std::min(nx-1.,edge(z)*(nx-1)/top);
                        int idx=std::min(nx-2,int(b));
                        double factor=w*std::sqrt(std::max(0.,1-q*q));
                        weights+=factor;
                        for(int k=0;k<3;k++)sum[k]+=factor*(center[idx][k]+(center[idx+1][k]-center[idx][k])*(b-idx));
                    }
                    unsigned out=0;
                    for(int k=0;k<3;k++){
                        double m=weights==0?0:area*sum[k]/weights;
                        unsigned packed=unsigned(.5+1023*std::sqrt(std::clamp(m,0.,1.)));
                        out|=packed<<(10*k);
                    }
                    ray[source][j*nx+i]=out;
                }
            }
        }
        auto unpack=[](unsigned w){
            return Vec{float(w&1023),float((w>>10)&1023),float(w>>20)};
        };
        for(int s=0;s<2;s++)for(int j=0;j<ny;j++)for(int i=0;i<nx-1;i++){
            int k=j*nx+i;
            Vec a=unpack(ray[s][k]),b=unpack(ray[s][k+1]);
            decoded[s][k]={a,{b.x-a.x,b.y-a.y,b.z-a.z}};
        }
    }
    struct Disks {V key,rim;};
// In vacuum each tangent column is a signed sum of opaque
    // spherical screens. Integrate their stellar visibility against
    // dT/db. The grazing ray at sea level contributes the first jump.
    struct Orbital {
        struct Screen {float z;Vec jump;};
        float radius,cap;
        Screen dense[33],coarse[13];
        Vec mean;
        explicit Orbital(Species p):radius(p.radius),cap(p.cap){
            constexpr int n=2048;
            double metric[n+1]{},levels[n+1]{};
            Colour diff[n+1]{},previous{},m{};
            for(int i=0;i<=n;++i){
                const double z=p.cap*i/n,b=(p.radius+z)/(p.radius+p.cap);
                const double mu=-std::sqrt(std::max(0.,1-b*b));
                const auto t=i==n?Colour{1,1,1}:integrate(p,p.cap,mu);
                double l=0;
                for(int c=0;c<3;c++){
                    diff[i][c]=t[c]-previous[c];
                    l+=std::abs(diff[i][c]);
                    if(i)m[c]+=p.cap*(i-.5)/n*diff[i][c];
                }
                metric[i]=l;
                if(i)levels[i]=levels[i-1]+std::sqrt(l);
                previous=t;
            }
            auto vector=[](Colour v){return Vec{float(v[0]),float(v[1]),float(v[2])};};
            mean=vector(m);
            auto build=[&](Screen* rows,int count){
                rows[0]={0,vector(diff[0])};
                int j=1;
                // Cluster quadrature nodes by the square root of the
                // total-variation density to resolve thin colour edges.
                for(int i=1;i<=count;i++){
                    Colour jump{};double z=0,weight=0;
                    while(j<=n&&(i==count||levels[j]<=levels[n]*i/count)){
                        for(int c=0;c<3;c++)jump[c]+=diff[j][c];
                        z+=metric[j]*p.cap*(j-.5)/n;
                        weight+=metric[j++];
                    }
                    rows[i]={float(weight?z/weight:0.),vector(jump)};
                }
            };
            build(dense,32);build(coarse,12);
        }
        static inline V combine(V a,V b,F t){
            return sel(t>0,sel(t<1,mix(a,b,t),b),a);
        }
        V light(F h,F st,F ct,float a)const{
            h=hi(cap,h);
            F r=radius+h,inv=1/r;
            auto at=[&](float z){
                F sb=(radius+z)*inv,cb=sqrtF((h-z)*(2*radius+h+z))*inv;
                return Transit::opening(st,ct,sb,cb,a);
            };
            F cut=sqrtF(h*(2*radius+h));
            auto live=st*cut-ct*radius>-(r*a);
            if(!any(live))return V(0);
            F top=sqrtF((h-cap)*(2*radius+h+cap));
            auto clear=(st*top-ct*(radius+cap)>r*a)|(st*(radius+cap)+ct*top<0);
            if(all(clear))return V(1);
            // The projected width in Mm sets the angular bandwidth of
            // the transmission kernel. In the far field only its first
            // radial moment per wavelength is resolved.
            F width=a*cut;
            F broad=smooth(.08f,.16f,width);
            F far=smooth(.64f,1.28f,width);
            auto sum=[&](const auto& bank){
                V total(0);
                for(const auto& layer:bank)total=total+V(layer.jump)*at(layer.z);
                return total;
            };
            V fine(0),medium(0),distant(0);
            if(any(broad<1))fine=sum(dense);
            if(any((broad>0)&(far<1)))medium=sum(coarse);
            if(any(far>0))distant=V(at(mean.x),at(mean.y),at(mean.z));
            V result=combine(combine(fine,medium,broad),distant,far);
            result=V(sat(result.x),sat(result.y),sat(result.z));
            return sel(live,sel(clear,V(1),result),V(0));
        }
    };
    static const Orbital& orbit(int id){
        if(id==0){static const Orbital a(mixture(0));return a;}
        if(id==3){static const Orbital b(mixture(3));return b;}
        static const Orbital c(mixture(4));return c;
    }
    template<bool pair>
    __attribute__((noinline)) Disks outside(F h,F mu,F rim,bool secondary,F mainSin,F rimSin)const{
        const auto& chart=orbit(bodyId);
        auto aperture=[&](F cosine,F sine,bool second){
            return chart.light(h,sine,-cosine,
                               Transit::sine(Transit::angle(second)));
        };
        Disks direct{aperture(mu,mainSin,secondary),V(0)};
        if constexpr(pair)direct.rim=aperture(rim,rimSin,true);
        // Match the existing inside-shell table at the outer boundary.
        // Over one molecular scale height the full exterior chord takes
        // over continuously, with zero slope at both ends.
        F weight=smooth(float(p.cap),float(p.cap+p.hm),h);
        if(any(weight<1)){
            const auto inner=evaluate<pair,false>(h,mu,rim,secondary);
            direct.key=Orbital::combine(inner.key,direct.key,weight);
            if constexpr(pair)direct.rim=Orbital::combine(inner.rim,direct.rim,weight);
        }
        return direct;
    }

    // Height, horizon and vertical interpolation are identical for the
    // two stars. Keep their distinct directions and finite apertures.
    template<bool pair,bool exterior=true>
    inline Disks evaluate(F h,F mu,F rim,bool secondary)const{
        h=hi(0,h);
        float r=float(p.radius);
        F cut=sqrtF(h*(2*r+h))/(r+h);
        // Outside the shell, evaluate the incoming chord at its outer
        // intercept. The apparent angular width of a grazing column
        // narrows with observer distance.
        if(any(h>float(p.cap))){
            if constexpr(exterior)if(Transit::enabled())return outside<pair>(h,mu,rim,secondary,
                sqrtF(1-mu*mu),pair?sqrtF(1-rim*rim):F(0));
            F ratio=(r+h)*(1/float(p.radius+p.cap));
            auto outer=[&](F cosine){
                F intercept=sqrtF(hi(0,1-sq(ratio)*hi(0,1-sq(cosine))));
                F high=sel(cosine>0,F(1),-intercept);
                return sel(h>float(p.cap),high,cosine);
            };
            mu=outer(mu);
            if constexpr(pair)rim=outer(rim);
            float horizon=float(std::sqrt(p.cap*(2*p.radius+p.cap))/(p.radius+p.cap));
            cut=sel(h>float(p.cap),F(horizon),cut);
        }
        F d0=hi(0,mu+cut+float(disk));
        F d1=pair?hi(0,rim+cut+float(disk)):F(0);
        // At angle zero both apertures have zero visible area at
        // every height. This is the exact first column of ray[].
        if(!any((d0>0)|(d1>0)))return {V(0),V(0)};
        F extent=1+float(step)/(1+float(disk)+cut);
        F y=sqrtF(sat(h*float(1/p.cap)))*(ny-1);
        F v=lo(ny-2,floorF(y));
        auto sample=[&](int source,F d){
            if constexpr(pair)if(!any(d>0))return V(0);
            // A missed surface may have an unordered direction. The
            // packet still gathers every lane when a neighbour is lit.
            // MAXPS chooses its second argument on unordered input, so
            // put zero last, before forming either table address.
            F x=hi(lo(nx-1,d/(d+float(step))*(nx-1)*extent),0.f);
            F u=lo(nx-2,floorF(x));
            F slot=u+nx*v;
            if(all(absF(slot-slot.v[0])<.5f)){
                const int k=int(slot.v[0]);
                auto row=[&](int j){
                    const auto& c=decoded[source][k+j];
                    return V(c.start)+V(c.delta)*(x-u);
                };
                V q=mix(row(0),row(nx),y-v)*(1.f/1023);
                return q*q;
            }
            I idx=toI(slot);
            auto at=[&](int k){
                I z=met::word(ray[source]+k,idx);
                return V(toF(z&ivec(1023)),toF(shr(z,10)&ivec(1023)),toF(shr(z,20)));
            };
            V q=mix(mix(at(0),at(1),x-u),mix(at(nx),at(nx+1),x-u),y-v)*(1.f/1023);
            return q*q;
        };
        if constexpr(pair)return {sample(0,d0),sample(1,d1)};
        return {sample(int(secondary),d0),V(0)};
    }
    inline V light(F h,F mu,bool secondary=false)const{
        return evaluate<false>(h,mu,0,secondary).key;
    }
    inline Disks both(F h,F mu,F rim)const{
        return evaluate<true>(h,mu,rim,false);
    }
};
// Incoming propagation through a second world's clear-air column.
// Use the actual transverse vector for tiny distant occultors, where
// subtracting squared direction cosines loses significant digits.
inline V occultation(int body,V center,V lamp,float radius,bool secondary){
    float angle=Transit::angle(secondary);
    if(body!=0&&body!=3&&body!=4){
        F cover=Transit::shadow(center,lamp,radius,angle);
        return V(cover,cover,cover);
    }
    float a=Transit::sine(angle);
    F axis=dot(center,lamp);
    V offset=center-lamp*axis;
    F b2=dot(offset,offset);
    float cap=float(GasPath::mixture(body).cap);
    auto active=(axis>0)&(b2<sq(1.0001f*(radius+cap+axis*a)));
    if(!any(active))return V(1);
    F range=sqrtF(dot(center,center));
    F inv=1/hi(1.e-6f,range);
    auto value=GasPath::orbit(body).light(range-radius,sqrtF(b2)*inv,axis*inv,a);
    return sel(active,value,V(1));
}
template<int body> inline const GasPath& solar(){
    static const GasPath field(body);
    return field;
}
inline const GasPath& solar(int body){
    if(body==0)return solar<0>();
    if(body==3)return solar<3>();
    return solar<4>();
}
}
