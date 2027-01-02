// Exercise the common analytic screen in each installed craft program.
#include <algorithm>
#include <array>
#include <atomic>
#include <cassert>
#include <cmath>
#include <fstream>
#include <iostream>
#include <random>
#include <sstream>
#include <vector>
#include "craft.hpp"

using namespace craft;

static Craft load(const std::string& tail,const std::string& extra={}) {
    std::ofstream out("study.craft");
    out<<"craft 1 study 1 age 0.05 flies dust solids "<<(extra.empty()?2:3)<<"\n";
    out<<"box 6 .1 .1 .1 0 170 0 0 0 1 0 0 0 1 0 0 0 1 .3 .3 .3 .05\n";
    out<<"disc 15 0.34 0.17 0.075 0 1207612 6 0 0 1 0 0 0 1 0 0 0 1 5 0 1 .14 .14 .052 .62 .345838 .082 .46 .63707 .07 .31 .8881 .048 .22"<<tail<<"\n";
    if(!extra.empty())out<<extra<<"\n";
    out.close();
    return Craft::load("study.craft");
}
static double image(const Craft& craft,double start,double pixel) {
    Layer seen[8];
    const int n=craft.layers({start,2,0},{0,-1,0},0,3,pixel,seen,8);
    double clear=1;
    for(int k=0;k<n;++k)clear*=1-seen[k].share;
    return 1-clear;
}

// Sweep the stations over both resolved and unresolved detectors. Where a
// time-dependent shutter exists, the physical reference uses its exact phase.
template<class T> static auto shutter(const T& g,P x,double s,double clock,int)
    ->decltype(g.during(s,0.,clock)){return g.during(s,std::atan2(x.x,x.z),clock);}
template<class T> static double shutter(const T&,P,double s,double,long){return s;}
static void moving(const Disc& g) {
    constexpr int n=80;
    const P down{0,-1,0};
    double simple=0,integrated=0,sum=0,total=0,maxMove=0;
    for(double width:{.015,.040,.085,.18,.55,1.2,2.4}){
        double previous=0;
        for(int k=0;k<=96;++k){
            const double x=k/48.-1.,z=.14*std::cos(k*.027),clock=k*.007;
            const auto leaf=[&](P p){
                P normal;
                const double s=g.cover(p,down,normal);
                return s>0?shutter(g,p,s,clock,0):0.;
            };
            const auto expose=[&](double share,P p,P&){return shutter(g,p,share,clock,0);};
            double point=leaf({x,0,z}),image=0,truth=0;
            rotorImage(g,{x,2,z},down,0.,3.,width/2,expose,.45,
                        [&](double area,double,P,P,double,double){image+=area;});
            for(int j=0;j<n;++j)for(int i=0;i<n;++i)
                truth+=leaf({x+width*((i+.5)/n-.5),0,z+width*((j+.5)/n-.5)});
            truth/=n*n;
            const double error=image-truth;
            simple+=(point-truth)*(point-truth);
            integrated+=error*error;sum+=error;++total;
            if(k)maxMove=std::max(maxMove,std::abs(error-previous));
            previous=error;
            assert(image>=0&&image<=1);
        }
    }
    std::cout<<"blade RMS "<<std::sqrt(simple/total)<<" to "<<std::sqrt(integrated/total)
             <<" bias "<<sum/total<<" peak temporal residual "<<maxMove<<std::endl;
    assert(integrated<simple*.05);
}

int main() {
    auto blank=load(" mesh 0 0");
    assert(blank.discs.size()==1);
    moving(blank.discs.front());
    auto mesh=load(" mesh .05 .0011");
    auto changed=load(" mesh .05 .0022");
    auto erased=load(" mesh 0 0");
    constexpr double detector=.01;
    const P origin{6,2,0},way{0,-1,0};
    assert(image(blank,6,detector)==0);
    const double shadow0=blank.open(origin,way,0,3),shadow1=mesh.open(origin,way,0,3);
    assert(shadow0==1&&shadow1<shadow0&&changed.open(origin,way,0,3)<shadow1);
    assert(image(mesh,6,detector)>0&&image(changed,6,detector)>image(mesh,6,detector));
    assert(image(erased,6,detector)==0&&erased.open(origin,way,0,3)==1);
    auto rod=load(" mesh 0 0","rod 7 .1 .2 .3 0 194 6 .14 -.9 6 .14 .9 .003 .003 thin 1");
    auto thick=load(" mesh 0 0","rod 7 .1 .2 .3 0 194 6 .14 -.9 6 .14 .9 .006 .006 thin 1");
    assert(rod.discs.front().bars.size()==1);
    assert(image(rod,6,detector)>0&&image(thick,6,detector)>image(rod,6,detector));
    assert(rod.open(origin,way,0,3)<1&&thick.open(origin,way,0,3)<rod.open(origin,way,0,3));
    // The true rotor is outside the stationary hull. The disc centre
    // stays off the ray at the rim, even when the detector sees a tip.
    assert(rotorBound({.3,.3,.3},mesh.discs,1).x>=7.);
    assert(image(blank,6.91,.05)>0&&image(blank,7.2,.05)==0);
    assert(image(mesh,7.04,.05)>0&&image(mesh,7.2,.05)==0);
    bool invalid=false;
    try{auto c=load(" mesh .05 .06");}catch(const std::runtime_error&){invalid=true;}
    assert(invalid);
    std::mt19937_64 rnd(0x7003);
    std::uniform_real_distribution<double> uniform(0,1);
    auto U=[&](){return uniform(rnd);};
    double maxErr=0,maxLocal=0,avg=0;
    for(int i=0;i<20000;++i){
        double r=.1+1.9*U(), p=.005+.22*U(), d=p*(.004+.996*U());
        RotorGuard g{p,d,{.3,.3,.3},.85,.25};
        const double t=6.28*U(),y=.002+.998*U(),f=std::sqrt(1-y*y);
        const P v{f*std::cos(t),y,f*std::sin(t)},x{r*(U()*4-2),0,r*(U()*4-2)};
        const double foot=.0001*std::pow(3e4,U());
        double got=g.cover(x,v,r,foot);
        RotorGuard::Detector q(x,v,foot);
        double total=0;
        for(int a:{-1,1})for(int b:{-1,1}){
             const P sub{x.x+a*(q.b-q.a)*.25,0,x.z+b*(q.d-q.c)*.25};
             total+=g.cover(sub,v,r,.5*foot);
        }
        maxErr=std::max(maxErr,std::abs(total*.25-got));
        assert(got>=0&&got<=1&&std::abs(total*.25-got)<1e-6);
        if(i<300){
            double ref=0;
            constexpr int N=192;
            for(int j=0;j<N;++j)for(int k=0;k<N;++k){
                 const double a=q.a+(j+U())*(q.b-q.a)/N,b=q.c+(k+U())*(q.d-q.c)/N;
                 ref+=a*a+b*b<=r*r&&(2*std::abs(std::remainder(a,p))<=d*q.sx||2*std::abs(std::remainder(b,p))<=d*q.sz);
            }
            ref/=N*N;
            maxLocal=std::max(maxLocal,std::abs(ref-got));avg+=std::abs(ref-got);
            assert(std::abs(ref-got)<.008);
        }
    }
    std::cout<<"rotor parent max "<<maxErr<<" sample max "<<maxLocal<<" mae "<<avg/300<<"\n";
}
