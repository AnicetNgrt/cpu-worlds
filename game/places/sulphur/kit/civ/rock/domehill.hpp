#pragma once
// A TOWN'S HILL ON A LAVA PLAIN: a dome of stiff lava that cooled there, cut into steps by the people who live on it. One street winds up it; between two turns of the street lies a row of house plots with the
// rock wall behind. Shared by the maker of the town and the ground (workscrust.hpp), so that the street lies on the rock. Any place on lava may use it: middle, foot height, size, turns.
#include <algorithm>
#include <cmath>
namespace civ::rock {
struct DomeHill {
    double cx=0,cz=0,y0=0,R=50,gap=16.4,rise=8.2,a0=0,turns=1.8,way=1,va=2,vh=.6,seed=1,hw=2.6,td=5.4,dent=0;      // y0: the street at its lower end; gap, rise: from one turn to the next; way: +1, -1; va, vh: where the street goes on vaults instead of rock
    static constexpr double full=6.283185307179586;
    double last()const{return turns*full;}
    double shape(double a)const{return 1+.075*std::sin(a+seed*1.7)+.065*std::sin(2*a+seed*2.9)+.020*std::sin(5*a+seed);}
    double even(double t)const{return R-gap*t/full;}
    double dentAt(double t)const{const double u=(t-td)/.32;return dent*std::exp(-u*u);}      // where the hill has broken away the street bends in, round a rib of rock nobody could build on
    double mid(double t)const{return even(t)-dentAt(t);}
    double level(double t)const{const double k=std::clamp(t,-.5,last());return y0+rise*k/full+.80*std::sin(k+seed*.7)+.42*std::sin(2*k+seed*1.3);}      // as the rock gave it: steeper here, almost level there; whole waves per turn, so two turns stay equally far apart
    struct V {double x,y,z;};
    V at(double t,double out=0)const{const double a=a0+way*t,r=shape(a)*mid(t)+out;return {cx+r*std::cos(a),level(t),cz+r*std::sin(a)};}
    V along(double t)const{const V p=at(t-.01),q=at(t+.01);const double l=std::hypot(q.x-p.x,q.z-p.z);return {(q.x-p.x)/l,0,(q.z-p.z)/l};}
    V in(double t)const{const V f=along(t),p=at(t);V n{-f.z,0,f.x};if(n.x*(cx-p.x)+n.z*(cz-p.z)<0)n={f.z,0,-f.x};return n;}
    double turnOf(double x,double z)const{double a=way*(std::atan2(z-cz,x-cx)-a0);a=std::fmod(a,full);return a<0?a+full:a;}
    bool vaulted(double t)const{return std::abs(t-va)<vh;}
    // Height of the rock there, and how rough it may be (0: cut flat for street and houses, 1: as it cooled). Far below the ground outside its foot.
    double rock(double x,double z,double& rough)const{
        const double rho=std::hypot(x-cx,z-cz);rough=1;if(rho>R*1.25+60)return -1e9;const double s=shape(std::atan2(z-cz,x-cx)),t0=turnOf(x,z),q=rho/s;const auto soft=[](double v){v=std::clamp(v,0.,1.);return v*v*(3-2*v);};
        const double k=q>mid(t0)+hw?-1.:std::max(0.,std::floor((even(t0)+hw-q)/gap));
        if(k<0){const double d=(q-mid(t0)-hw)*s;rough=.08+.92*soft((d-1)/9)+1.5*soft((d-3)/16);return vaulted(t0)?-1e9:level(t0)-.35-d*(.98-.40*soft(d/22));}      // steep under the wall where it broke, flatter and lumpier where it ran out
        const double t=t0+full*k,e=(mid(t)+hw-q)*s;double h=level(t)-.35;rough=t>last()?.35:.05;if(k==0&&vaulted(t0)&&e<6.2)return h-2.5-(6.2-e)*3.2;
        if(k==0&&dent>0){const double D=dentAt(t0)/dent,in_=(mid(t0)-hw-.5-q)*s;if(D>.12&&in_>0){h+=D*std::min(6.5,in_*1.7);rough=std::max(rough,D*.8);}}      // the rib itself
        if(k>0&&e<.9){const double low=level(t-full)-.35;h=low+(h-low)*soft(e/.9);rough=.25;}return h;
    }
};
}
