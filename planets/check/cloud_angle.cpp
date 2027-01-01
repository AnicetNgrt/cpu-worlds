// Check the projected detector against polygon moments, vary the
// native water content, and exercise each SIMD lane in isolation.
#include <cmath>
#include <cstring>
#include <algorithm>
#include <cstdio>
#include "core.h"
#include "simd.hpp"
#include "daylight.hpp"
#include <atomic>
#include <memory>
#include <mutex>
#include <sched.h>
#include <stdexcept>
#include <string>
#include <vector>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
namespace peri {
#include "airbank.hpp"
#include "near-sky.hpp"
namespace pelagic {
#include "radial.hpp"
}
// Keep the meteorological input fixed while the sample path moves.
namespace nearsky { inline void condensed(I,double,F& low,F& high){low=high=F(1.f);} }
#include "near-sky-read.hpp"
}

using namespace peri;
using namespace peri::nearsky;
namespace {
struct Point {double x,y;};
struct Values {double area=0,x=0,y=0,xx=0,xy=0,yy=0;};
// Independent double-precision polygon integration of the projected
// pixel cut. The renderer uses the analytic trapezoidal distribution.
Values polygon(double slope,double height){
    Point corner[4]={{-.5,-.5},{.5,-.5},{.5,.5},{-.5,.5}},edge[8];
    int count=0;
    for(int i=0;i<4;i++){
        const Point& p=corner[i];const Point& q=corner[(i+1)%4];
        const double a=p.x+slope*p.y-height,b=q.x+slope*q.y-height;
        if(a<=0)edge[count++]=p;
        if((a<=0)!=(b<=0)){
            const double t=a/(a-b);
            edge[count++]={p.x+(q.x-p.x)*t,p.y+(q.y-p.y)*t};
        }
    }
    Values v;
    for(int i=0;i<count;i++){
        const Point& p=edge[i];const Point& q=edge[(i+1)%count];
        const double w=p.x*q.y-p.y*q.x;
        v.area+=w/2.;v.x+=w*(p.x+q.x)/6.;v.y+=w*(p.y+q.y)/6.;
        v.xx+=w*(p.x*p.x+p.x*q.x+q.x*q.x)/12.;
        v.yy+=w*(p.y*p.y+p.y*q.y+q.y*q.y)/12.;
        v.xy+=w*(2.*p.x*p.y+p.x*q.y+p.y*q.x+2.*q.x*q.y)/24.;
    }
    return v;
}
bool geometry(){
    int tested=0,bad=0;
    double worst=0;
    for(int orientation=0;orientation<=256;orientation++){
        const F slope=F(float(orientation)/256.f);
        AngularLaw law{slope};
        for(int level=0;level<1040;level+=16){
            F h;
            for(int j=0;j<16;j++)h.v[j]=(float(level+j)-512.f)/512.f;
            const F c=law.fraction(h);
            const auto one=law.first(c);const auto two=law.second(c);
            for(int j=0;j<16;j++){
                const auto p=polygon(slope.v[j],h.v[j]);
                const double a[]={p.area,p.x,p.y,p.xx,p.xy,p.yy};
                const double b[]={c.v[j],one.x.v[j],one.y.v[j],two.xx.v[j],two.xy.v[j],two.yy.v[j]};
                for(int k=0;k<6;k++){
                    const double error=std::abs(a[k]-b[k]);
                    worst=std::max(worst,error);
                    bad+=!std::isfinite(b[k])||error>1.e-6;tested++;
                }
            }
        }
    }
    std::printf("Detector integrals: %d comparisons, maximum %.8g, %d invalid.\n",tested,worst,bad);
    return bad==0;
}
bool spectrum(){
    constexpr int n=16,m=64,B=n*n*m/512;
    Kind q{};q.n=n;q.m=m;q.N=n/4;q.M=m/4;q.most=.12f;q.step=35.f;q.wide=61.f;q.cover=1;
    q.bricks[0]=0;q.cells[0]=B*4;
    std::vector<uint8_t> voxels(q.cells[0]+1458*B);
    auto* ids=reinterpret_cast<int32_t*>(voxels.data());for(int j=0;j<B;j++)ids[j]=j;
    int bad=0,trials=0;
    Spectrum spectrum{};
    for(int phase=0;phase<10;phase++){
        std::fill(voxels.begin()+q.cells[0],voxels.end(),0);
        auto layer=[&](int z){
            const int a=ids[(z/8)*(n/8)*(n/8)];
            const auto id=q.cells[0]+a*1458+2*((z%8*9+2)*9+3);
            if(phase==5)voxels[id+1]=64;
            else voxels[id]=phase==4?90:22;
        };
        // Add one column, split it over an air gap, replace its liquid
        // with rain, then remove the entire source. Every phase starts
        // with the same physical station and no stored parent values.
        if(phase>0&&phase<6)for(int z=6;z<14;z++){
            layer(z+(phase==2&&z>=10?17:0));
            if(phase==3)layer(z+8);
        }
        if(phase==7)layer(0);
        if(phase==8)layer(m-1);
        spectrum.measure(q,voxels.data());
        const bool point=phase==7||phase==8;
        const int length=point?1:(phase==3?16:8),parts=phase==2?2:1;
        const double period=M_PI*std::sqrt(.5*length/parts);
        for(int factor:{1,2,4,8}){
            Bandwidth b;
            b.include(spectrum,q.step*factor,q.step*factor*q.m,255);
            const bool dry=phase==0||phase==6||phase==9;
            const double target=dry?0.:1.e6/(period*q.step*factor);
            // A rectangular run has two first differences and four
            // second differences. For a single cell, the latter
            // overlap into one second difference with energy 6.
            const double edge=dry?0.:1.e6*std::sqrt(point?3.:2.)/(M_PI*q.step*factor);
            const double result=b.edgeRate();
            bad+=!std::isfinite(result)||std::abs(result-edge)>edge*1.e-6;
            ++trials;
            const double measured=b.rate();
            bad+=!std::isfinite(measured)||std::abs(measured-target)>target*1.e-6;
            ++trials;
        }
    }
    std::printf("Finest sample mutations: %d comparisons, %d invalid.\n",trials,bad);
    return bad==0;
}
bool packet(){
    int bad=0,trials=0;
    double worst=0;
    for(int d=1;d<=16;d++)for(int p=0;p<=10;p++){
        F fit;
        for(int j=0;j<16;j++){
            fit.v[j]=float(j+3)/10.f;
        }
        const auto all=projectedSize(fit,p*.1f,F(1.4f),F(d*.25f),0xffff);
        for(int j=0;j<16;j++){
            const auto one=projectedSize(fit,p*.1f,F(1.4f),F(d*.25f),Mask(1u<<j));
            const double mu=.1*p,r=fit.v[j]/1.4,z=.25*d/1.4;
            const double target=r*r/std::hypot(mu,z*std::sqrt(std::max(0.,1.-mu*mu)));
            const double expected=std::sqrt(1.+std::max(0.,target-1.)/3.);
            const double estimate=std::abs(double(one.v[j])-expected);
            bad+=!std::isfinite(estimate)||estimate>2.e-6;
            const double error=std::abs(double(one.v[j])-all.v[j]);
            worst=std::max(worst,error);bad+=!std::isfinite(error)||error>0.;trials++;
        }
    }
    std::printf("Detector packet independence: %d comparisons, maximum %.8g, %d invalid.\n",trials,worst,bad);
    return bad==0;
}
}
int main(){
    const bool g=geometry(),s=spectrum(),p=packet();
    return !(g&&s&&p);
}
