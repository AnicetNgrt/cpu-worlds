#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

// Static observer in a Schwarzschild spacetime. R_s = c = 1. This file
// contains the camera-independent transfer calculation. It needs no
// image or graphics API. Ray follow-up and spectral transfer live in
// spacetime.hpp. A different mass just changes the length and time units.
namespace peri::gr {
constexpr double pi=3.1415926535897932384626433832795;
constexpr double critical=2.5980762113533159402911695;
constexpr double inner=3.,outer=22.,closest=3.35;
constexpr double zSpan=4.5;
constexpr double lightSeconds=120./299.792458;
constexpr double radiusMm=120.;
struct Pair {double phi,t;};
struct Flow {double y,v,time;};
inline Flow add(Flow p,Flow k,double h){
    return {p.y+h*k.y,p.v+h*k.v,p.time+h*k.time};
}
// Inverse radius u satisfies u''=-u+1.5 u^2 in unwrapped orbital
// angle. Set k=b/(b+3), u=(1-k)y/3, phi=k z. At infinity y=0,
// y'=1 for every b, including radial rays in the limiting chart.
// Regular retarded time tau=t+r+log(r-1) has d tau/d phi=b/(1+y').
inline Flow step(Flow f,double k,double dz){
    const auto slope=[k](Flow f)->Flow{
        return {f.v,k*k*f.y*(.5*(1-k)*f.y-1),1/(1+f.v)};
    };
    const Flow a=slope(f),b=slope(add(f,a,.5*dz));
    const Flow c=slope(add(f,b,.5*dz)),d=slope(add(f,c,dz));
    const auto delta=[dz](double p,double q,double r,double s){
        return dz*(p+2*(q+r)+s)/6.;
    };
    return {f.y+delta(a.y,b.y,c.y,d.y), f.v+delta(a.v,b.v,c.v,d.v),
        f.time+delta(a.time,b.time,c.time,d.time)};
}
// Gauss-Legendre on [0,1]. Pass a pair of integration weights to
// accumulate the orbital angle and the finite time term together.
template<class Evaluate> inline Pair integrate(Evaluate f,int slices){
    constexpr double x[]={.09501250983763744,.2816035507792589,.4580167776572274,.6178762444026437,
                          .755404408355003,.8656312023878317,.9445750230732326,.9894009349916499};
    constexpr double w[]={.1894506104550685,.1826034150449236,.1691565193950025,.1495959888165767,
                          .1246289712555339,.0951585116824928,.0622535239386479,.0271524594117541};
    Pair result{};
    for(int q=0;q<slices;q++)for(int i=0;i<8;i++){
        const double scale=.5/slices;
        for(double sign:{-1.,1.}){
            const auto v=f((2*q+1+sign*x[i])*scale);
            result.phi+=v.phi*(scale*w[i]);
            result.t+=v.t*(scale*w[i]);
        }
    }
    return result;
}
// At an apsis u_a^2(1-u_a) = b^-2. Logarithmic deflection close
// to the circular photon orbit is resolved by a fourth-root coordinate.
// Solving for the distance from the double root reduces cancellation.
inline double apsis(double x){
    const double eps=x*x*x*x;
    double lo=0,hi=2./3;
    const bool near=eps<.25;
    const double t=near?(4./27)*eps*(2-eps):(4./27)*(1-eps)*(1-eps);
    for(int j=0;j<60;j++){
        const double u=.5*(lo+hi);
        if(u*u*(1-u)<t)lo=u;else hi=u;
    }
    return near?2./3-.5*(lo+hi):.5*(lo+hi);
}
// Return angle and coordinate time/b at closest approach. First remove
// the turning-point singularity with u=u_a(1-s^2), then stretch s for
// near-circular paths. The two sides are time-reversals of one another.
inline Pair turn(double x){
    if(x>=1)return {pi/2,0};
    const double a=apsis(std::max(x,1e-5)),A=2-3*a;
    const double scale=std::sqrt(A),span=std::asinh(1/scale);
    Pair p=integrate([=](double z)->Pair{
        const double s=scale*std::sinh(span*z),w=s*s;
        const double g=std::sqrt(A+w*((3*a-1)-a*w));
        const double d=2*scale*span*std::cosh(span*z)/g;
        const double v=s*g/std::sqrt(1-a);
        return {d,d/(1+v)};
    },4);
    p.t-=std::sqrt(1-a)*(1+a*std::log((1-a)/a));
    return p;
}
// For an observer at inverse radius u, mu is the absolute radial
// cosine of the ray. Integrals are divided by y=b*u, and by b*y,
// respectively. A change of variable resolves mu=0 exactly.
inline Pair start(double u,double mu){
    const double y2=(1-mu*mu)/(1-u);
    const double slope=y2*(2-3*u);
    const double top=std::sqrt(mu*mu+slope);
    const double inv=1/(top+mu);
    return integrate([=](double h)->Pair{
        const double w=h*slope*inv;
        const double q=h*(2*mu+w)*inv,s=1-q;
        const double v=std::sqrt(mu*mu+y2*q*(1+s-u*(1+s+s*s)));
        const double d=2*(mu+w)*inv/v;
        return {d,d/(1+v)};
    },1);
}
template<int W,int H=0> struct Grid {
    static constexpr int stride=W+1;
    std::vector<float> angle,time;
    Grid():angle((W+1)*(H+1)),time((W+1)*(H+1)){}
    void set(int i,int j,Pair v){
        const int address=j*stride+i;
        angle[address]=float(v.phi);
        time[address]=float(v.t);
    }
    Pair get(double x,double y=0)const{
        x=std::clamp(x,0.,1.)*W;
        y=std::clamp(y,0.,1.)*H;
        int i=std::min(int(x),W-1),j=H?std::min(int(y),H-1):0;
        int a=j*stride+i;
        auto sample=[=](const auto& p){
            double hi=p[a]+(p[a+1]-p[a])*(x-i);
            if constexpr(H==0)return hi;
            double lo=p[a+stride]+(p[a+stride+1]-p[a+stride])*(x-i);
            return hi+(lo-hi)*(y-j);
        };
        return {sample(angle),sample(time)};
    }
};
constexpr int phases=896,rays=768,angles=512,radii=160,turns=8192;
struct Atlas {
    Grid<phases,rays> in;
    Grid<angles,radii> camera;
    Grid<turns> tangent;
    Atlas(){
        for(int j=0;j<=rays;++j){
            double k=double(j)/rays;
            Flow x{0,1,0};
            for(int i=0;i<=phases;i++){
                in.set(i,j,{x.y,x.time});
                if(x.v>-.42&&(1-k)*x.y<1.38)x=step(x,k,zSpan/phases);
            }
        }
        for(int j=0;j<=radii;++j)for(int i=0;i<=angles;i++)
            camera.set(i,j,start(double(j)/(radii*closest),double(i)/angles));
        for(int i=0;i<=turns;i++)tangent.set(i,0,turn(double(i)/turns));
    }
};
inline const Atlas& geometry(){static const Atlas a;return a;}
}
