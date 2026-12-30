#pragma once
// Does everything that claims to stand on the ground really do so? Against the real ground (civ/ground, .gnd).
// Header for programs, footing.cpp for files. A foot is a turned rectangle with the height of its underside.
#include "sure.hpp"
#include "gnd.hpp"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
namespace civ {
struct Foot {
    std::string name;double x=0,z=0,ax=1,az=0,hx=1,hz=1,under=0,top=0;     // metres; (ax,az): unit axis of hx; heights above the planet's zero
    bool wet=false;                                                      // allowed to stand in water (quay, bridge pier beside the channel)
    double slope=9;                                                      // steepest ground allowed, rise over run
};
struct Fault {int foot;const char* what;double much;};
// Ground between the points of the patch isn't known better than its step: `slack` is what a slope can hide there.
struct Footing {
    const gnd::Patch& p;double x0=0,z0=0;bool south=false;                 // origin of the feet's frame in the patch; south: z runs south, as in the plan
    void origin(double lat,double lon){                                  // of the feet's frame
        const double a=lat*M_PI/180,b=lon*M_PI/180,u[3]={sure::cos(a)*sure::sin(b),sure::sin(a),sure::cos(a)*sure::cos(b)};double h=0,r=0,f=0;for(int i=0;i<3;++i)h+=u[i]*p.up[i],r+=u[i]*p.right[i],f+=u[i]*p.ahead[i];x0=p.radius*r/h;z0=p.radius*f/h;
    }
    bool inside(double x,double z)const{return std::abs(x+x0)<(p.nx-1)*.5*p.step&&std::abs((south?-z:z)+z0)<(p.ny-1)*.5*p.step;}
    double floor(double x,double z,bool* water=nullptr)const{
        const double a=std::clamp((x+x0)/p.step+(p.nx-1)*.5,0.,p.nx-1.001),b=std::clamp(((south?-z:z)+z0)/p.step+(p.ny-1)*.5,0.,p.ny-1.001);const int i=int(a),j=int(b);const double u=a-i,v=b-j;
        if(water)*water=p.wet[p.at(i+(u>.5),j+(v>.5))]!=0;
        return (p.floor[p.at(i,j)]*(1-u)+p.floor[p.at(i+1,j)]*u)*(1-v)+(p.floor[p.at(i,j+1)]*(1-u)+p.floor[p.at(i+1,j+1)]*u)*v;
    }
    std::vector<Fault> check(const std::vector<Foot>& feet)const{
        std::vector<Fault> out;for(size_t k=0;k<feet.size();++k){
            const Foot& f=feet[k];double low=1e30,high=-1e30,steep=0;int wet=0,all=0;if(!inside(f.x,f.z)){out.push_back({int(k),"outside the ground patch",0});continue;}
            const int n=std::clamp(int(std::ceil(2*f.hx/4)),2,40),m=std::clamp(int(std::ceil(2*f.hz/4)),2,40);
            for(int i=0;i<=n;++i)for(int j=0;j<=m;++j){
                const double a=f.hx*(2.*i/n-1),b=f.hz*(2.*j/m-1),x=f.x+f.ax*a-f.az*b,z=f.z+f.az*a+f.ax*b;bool w=false;const double h=floor(x,z,&w);low=std::min(low,h);high=std::max(high,h);wet+=w;++all;
                const double e=std::max(4.,p.step*.5);steep=std::max(steep,sure::hypot(floor(x+e,z)-floor(x-e,z),floor(x,z+e)-floor(x,z-e))/(2*e));
            }
            if(f.under>low)out.push_back({int(k),"hangs above the ground, metres",f.under-low});             // the lowest corner must reach the ground
            if(f.top<=low)out.push_back({int(k),"completely buried, metres",low-f.top});
            if(wet&&!f.wet)out.push_back({int(k),"stands in water, share of its area",double(wet)/all});
            if(steep>f.slope)out.push_back({int(k),"ground too steep, rise over run",steep});
        }
        return out;
    }
};
}
