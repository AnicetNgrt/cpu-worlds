// Close rays through a simulated cloud. Read a private flight and its camera index.
// The only reference is dense integration of the same volume at the same time.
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
// Hold both deck coverages fixed throughout this spatial test.
namespace nearsky { inline void condensed(I,double,F& low,F& high){low=F(.72f);high=F(.64f);} }
#include "near-sky-read.hpp"
}
using namespace peri;
using namespace peri::nearsky;
namespace {
constexpr int N=16;
constexpr float reach=.000480f;
struct Measure { double t[N],sky[N]; };
void reference(const Camera& c,V eye,float altitude,V d,F width,V star,Measure& answer) {
    // All rays in this test point down through the low deck. Use
    // midpoint quadrature at a quarter metre. There are no brick
    // skips, path scheduling, atmospheric rows or detector images.
    const Sky& s=sky();
    const pelagic::Radial shell(10.f,altitude,-dot(eye,d));
    Round live(s,c.preciseTime());
    for(int k=0;k<N;++k)answer.t[k]=1.,answer.sky[k]=0.;
    constexpr int steps=1920;
    for(int i=0;i<steps;i++){
        const F t=float((double(i)+.5)*(double(reach)/steps));
        const V p=eye+d*t;
        const F z=shell.height(p,t),up=(t-shell.pivot)/(10.f+z);
        Here h;
        find<false>(s,live,p,z,up,d,width*t,0xffff,h);
        const Mask wet=h.found&((h.thick>0.f)|(h.rain>0.f));
        if(!wet)continue;
        const Glow incident=glow<false,false>(s,p,star,h.kind,h.turn,h.x,h.y,h.z,wet,width*t,up,F(0));
        for(int k=0;k<N;k++)if(wet&(1u<<k)){
            if(h.high&(1u<<k)){std::fprintf(stderr,"High deck in near fixture.\n");std::abort();}
            const double a=std::max(h.thick.v[k],0.f),b=h.rain.v[k];
            const double tau=(a*a+b*b)*(double(reach)/steps);
            const double absorbed=answer.t[k]*-std::expm1(-tau);
            answer.t[k]-=absorbed;
            answer.sky[k]+=absorbed*incident.sky.v[k]*h.dim.v[k];
        }
    }
}
}
int main(int argc,char** argv){
    if(argc!=3||!nearsky::there()){
        std::fprintf(stderr,"Set PERI_NEAR_SKY and supply a packed Camera track and record index.\n");
        return 2;
    }
    Camera c={};
    FILE* f=std::fopen(argv[1],"rb");
    const int record=std::atoi(argv[2]);
    if(!f||record<0||std::fseek(f,long(record)*sizeof c,SEEK_SET)||std::fread(&c,sizeof c,1,f)!=1)return 2;
    std::fclose(f);
    if(c.nearBody!=0||c.w!=1920||c.h!=1080)return 2;
    const auto p=c.nearEye;
    const V eye{float(p[0]),float(p[1]),float(p[2])};
    const V sun=norm(V(sunDir));
    const float h=float(std::hypot(p[0],p[1],p[2])-10.);
    if(h-sea<=reach)return 2;
    double mean=0,transmit=0,luminance=0,colour=0,peakStep=0;
    int count=0,invalid=0;
    // The test includes a change from a signed dry cell to an omitted
    // brick. No integration weight may depend on its inactive code.
    for(int x=160;x<c.w;x+=160){
        double prior=0;
        for(int y=576;y<864;y+=N){
            F along;
            for(int j=0;j<N;j++)along.v[j]=float(c.h-1-2*(y+j));
            const F u=float(2*x+1-c.w)*(c.tanHalf/c.h);
            const V way=norm(V(c.forward)+V(c.right)*u+V(c.up)*(along*(c.tanHalf/c.h)));
            const F width=dot(way,V(c.forward))*(2*c.tanHalf/c.h);
            const F at[1]={F(reach)};
            F got[fields];
            look(eye,h,way,sun,width,c.preciseTime(),at,got,0);
            Measure ref;
            reference(c,eye,h,way,width,sun,ref);
            for(int j=0;j<N;j++){
                const double t=got[4].v[j],light=got[3].v[j],error=t-ref.t[j];
                if(y!=576||j)peakStep=std::max(peakStep,std::abs(error-prior));
                prior=error;
                invalid+=!(t>=0&&t<=1&&std::isfinite(light));
                mean+=ref.t[j];luminance+=ref.sky[j];
                transmit+=std::abs(error);colour+=std::abs(light-ref.sky[j]);++count;
            }
        }
    }
    mean/=count;luminance/=count;transmit/=count;colour/=count;
    std::printf("rays=%d reference T=%.7g sky=%.7g T-MAE=%.7g sky-MAE=%.7g largest neighbouring residual=%.7g invalid=%d\n",
                  count,mean,luminance,transmit,colour,peakStep,invalid);
    return invalid||!(mean>.04&&mean<.90&&luminance>.05&&transmit<.02&&colour<.02&&peakStep<.025);
}
