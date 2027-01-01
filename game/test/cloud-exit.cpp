// Verify a clipped cloud path against the same atmospheric volume integrated
// by midpoint quadrature outside the actual walls. Set PERI_CIV_PLACES and
// PERI_NEAR_SKY, then pass the packed camera file and its zero-based record.
#include <fstream>
#include <sstream>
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
#include "enclosed.hpp"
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
constexpr float reach=.001200f;
struct Measure { double t[N],sky[N]; };
void reference(const Camera& c,V eye,float altitude,V d,F width,V star,F begin,Measure& answer) {
    // Half-metre samples with no dry skips, path scheduling, optical
    // termination threshold or atmospheric row interpolation.
    const Sky& s=sky();
    const pelagic::Radial shell(10.f,altitude,-dot(eye,d));
    Round live(s,c.preciseTime());
    for(int k=0;k<N;++k)answer.t[k]=1.,answer.sky[k]=0.;
    constexpr int steps=2400;
    for(int i=0;i<steps;i++){
        const F t=begin+float((double(i)+.5)*(double(reach)/steps));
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
        std::fprintf(stderr,"Set PERI_NEAR_SKY and PERI_CIV_PLACES and supply a packed Camera track and record index.\n");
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

    enclosed::Here halls;
    halls.prepare(0,p[0],p[1],p[2]);
    if(!halls.any()||h-sea<=reach)return 2;
    double mae=0,light=0;
    int count=0,saturated=0,wrong=0,invalid=0;
    for(int y=320;y<=512;y+=8)for(int x=32;x<c.w-16;x+=192){
        F across;
        for(int j=0;j<N;j++)across.v[j]=float(2*(x+j)+1-c.w);
        const F v=float(c.h-1-2*y)*(c.tanHalf/c.h);
        const V way=norm(V(c.forward)+V(c.right)*(across*(c.tanHalf/c.h))+V(c.up)*v);
        const F width=dot(way,V(c.forward))*(2*c.tanHalf/c.h);
        F begin=0,end=1.e3f;
        halls.clip(way,begin,end);
        const F at[]={F(0),.5f*begin,begin,begin+reach,begin+2.f*reach};
        F open[fields*3],part[fields*4],full[fields*5];
        look(eye,h,way,sun,width,c.preciseTime(),at,open,2);
        look(eye,h,way,sun,width,c.preciseTime(),at,part,3,begin);
        look(eye,h,way,sun,width,c.preciseTime(),at,full,4,begin);
        // Asking for more distant rows later must preserve published
        // values, and nothing inside the hull can scatter or absorb.
        invalid+=std::memcmp(part,full,sizeof part)!=0;
        for(int k=0;k<3*fields;k++)for(int j=0;j<N;j++)invalid+=full[k].v[j]!=(k%fields==4?1.f:0.f);
        Measure ref;
        reference(c,eye,h,way,width,sun,begin,ref);
        for(int j=0;j<N;j++)if(begin.v[j]>0.f){
            const double t=full[fields*3+4].v[j],sky=full[fields*3+3].v[j];
            const double moment=full[fields*3+5].v[j];
            invalid+=!(t>=0.&&t<=1.&&std::isfinite(sky)&&moment>=begin.v[j]*(1.-t)-1.e-6);
            saturated+=open[fields*2+4].v[j]<.0081f;
            wrong+=std::abs(t-ref.t[j])>.8;
            mae+=std::abs(t-ref.t[j]);light+=std::abs(sky-ref.sky[j]);++count;
        }
    }
    if(!count)return 2;
    mae/=count;light/=count;
    std::printf("rays=%d opaque-prefix=%d T-MAE=%.7g sky-MAE=%.7g flips=%d invalid=%d\n",
                  count,saturated,mae,light,wrong,invalid);
    return invalid||wrong||!(count>=1024&&saturated>=64&&mae<.025&&light<.03);
}
