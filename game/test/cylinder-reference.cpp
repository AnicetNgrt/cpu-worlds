// Compare the integrated exposure to true fine rays from the craft solid
// implementation. No manually drawn reference shape or downscaled image.
#include "../traffic/structure/solid.hpp"
#include "../scene/render/cylinder-projection.hpp"
#include <cassert>
#include <cstdio>
using Lens=peri::footprint::CylinderProjection;
using namespace civ;
#ifndef REFERENCE_SIDE
#define REFERENCE_SIDE 256
#endif
static void run(double taper){
    const int grid=REFERENCE_SIDE;
    const P d{0.,0.,1.};
    const double pitch=.0008,z=140.,width=pitch*z;
    double mae=0.,ss=0.,worst=0.,sum=0.,total=0.,maxShift=0.,last=0.;
    size_t pairs=0;
    for(double h:{.12,2.,18.})for(double radius:{.01,.07,.45})for(double k:{0.,.35,.93,.999,1.}){
        const double sn=std::sqrt(1.-k*k);
        for(double phase:{-.75,-.53,-.2,0.,.25,.4,.6,.87}){
            const double R=radius*(1.+std::abs(taper)),m=radius/R;
            Solid s;
            s.c={-h*sn+(phase/3.)*width,radius*(1.+taper)+phase*width,z};
            s.v={sn,0,k};s.w={0,1,0};s.u={k,0,-sn};
            s.h={R,h,R};s.kind=taper==0.?Cylinder:Flare;
            s.s[0]=s.s[1]=1.;s.s[6]=m*m;s.s[2]=2*m*m*taper;s.s[3]=-m*m*taper*taper;
            const auto beam=Lens::section(s.c,d,s.v,s.w,radius,h,taper,pitch,.001,10000.);
            double t;P n;
            const bool hit=beam.share>0.&&meet(s,{},beam.ray,.001,10000.,t,n);
            const double have=hit?beam.share:0.;
            double weight=0.,power=0.;
            for(int y=0;y<grid;++y)for(int x=0;x<grid;++x){
                const P raw{pitch*((x+.5)/grid-.5),pitch*((y+.5)/grid-.5),1.};
                const double a=1./raw.size(),solid=a*a*a;
                if(meet(s,{},raw*a,.001,10000.,t,n))power+=solid;
                weight+=solid;
            }
            const double want=power/weight,err=have-want;
            if(phase!=-.75)maxShift=std::max(maxShift,std::abs(err-last));
            if(std::abs(err)>.01){
                std::fprintf(stderr,"mismatch %.9g h %.6g r %.6g k %.6g taper %.6g phase %.6g have %.9g want %.9g native %d\n",
                    err,h,radius,k,taper,phase,beam.share,want,int(hit));
            }
            worst=std::max(worst,std::abs(err));mae+=std::abs(err);last=err;
            ss+=err*err;sum+=have;total+=want;++pairs;
        }
    }
    std::printf("taper %.3f poses %zu samples %d MAE %.9g RMS %.9g max %.9g bias %.9g maxMotion %.9g\n",
                taper,pairs,grid*grid,mae/pairs,std::sqrt(ss/pairs),worst,sum/total-1.,maxShift);
    assert(worst<2./grid&&maxShift<3./grid&&mae/pairs<.3/grid);
}
int main(){for(double slope:{0.,.77,-.77,1.,-1.})run(slope);}
