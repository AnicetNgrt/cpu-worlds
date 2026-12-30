#pragma once
#include "habitat-traffic.hpp"
namespace peri::colonies {
// The moving deck crew occupies a few hundredths of the city. Their projected
// shadows and boot contacts need a much smaller texel than the skyline.
// Project each articulated primitive's ellipsoidal support onto the receiver.
// The 2x2 covariance includes orientation and the sun's exact zenith angle.
struct Receiver {
    int gridX=0,gridZ=0;
    float scale=1.f,left=0,top=0,level=0;
    std::vector<float> shade;
    void add(const Form& s,double sx,double sz,bool footprint){
        const auto c=s.mid-alongY*level;
        if(!footprint&&(c.y<-.01||c.y>350.))return;
        if(footprint&&(c.y>.205||c.y<-.01))return;
        double a=footprint?0.:sx,b=footprint?0.:sz;
        double x=(c.x-a*c.y-left)*scale,z=(c.z-b*c.y-top)*scale;
        double xx=0,xz=0,zz=0;
        auto scatter=[&](Pt u,double r){
            double h=(u.x-u.y*a)*r*scale,v=(u.z-u.y*b)*r*scale;
            xx+=h*h;xz+=h*v;zz+=v*v;
        };
        scatter(s.u,s.half.x);scatter(s.v,s.half.y);scatter(s.w,s.half.z);
        double softness=footprint?.19:std::min(.78,.059+.0071*c.y);
        double sigma=softness*scale;
        xx+=sigma*sigma;zz+=sigma*sigma;
        double dx=std::sqrt(xx),dz=std::sqrt(zz);
        const int x0=std::max(0,int(std::floor(x-1.6*dx)));
        const int x1=std::min(gridX-1,int(std::ceil(x+1.6*dx)));
        const int z0=std::max(0,int(std::floor(z-1.6*dz)));
        const int z1=std::min(gridZ-1,int(std::ceil(z+1.6*dz)));
        if(x1<x0||z1<z0)return;
        double det=1./(xx*zz-xz*xz);
        float k=float(zz*det);
        float contrast=footprint?.64f:float(.74/(1.+c.y*.0021));
        float inv=float(std::clamp(std::min(dx,dz)/sigma*.28,.51,2.4));
        for(int j=z0;j<=z1;j++){
            float l=float(-2*(j-z)*xz*det);
            float m=float((j-z)*(j-z)*xx*det);
            for(int i=x0;i<=x1;i++){
                float h=float(i-x);
                float r=(h*k+l)*h+m;
                float alpha=std::clamp(.47f+(1.f-r)*inv,0.f,1.f);
                auto& s=shade[j*gridX+i];
                s=std::min(s,1.f-contrast*alpha);
            }
        }
    }
    void capture(const Port& motion,Pt eye,Pt center,float width,float depth){
        double dist=(eye-center).size();
        if(dist>1600.)return;
        level=float(center.y);
        scale=float(std::clamp(1240./std::max(1.,dist),.8,1960./width));
        left=float(center.x-width*.5);
        top=float(center.z-depth*.5);
        gridX=int(std::ceil(width*scale))+1;
        gridZ=int(std::ceil(depth*scale))+1;
        shade.assign(size_t(gridX)*gridZ,1.f);
        Pt sun=local(Pt{-.82,.34,-.085});
        for(auto& obj:motion.objects){
            add(obj,sun.x/sun.y,sun.z/sun.y,false);
            if(obj.mid.y<level+.205)add(obj,0,0,true);
        }
    }
    F visibility(V q)const{
        if(shade.empty())return F(1);
        F a=(q.x-float(left))*scale,b=(q.z-float(top))*scale;
        auto inside=(a>0)&(a<gridX-1)&(b>0)&(b<gridZ-1)&(absF(q.y-level)<.19f);
        if(!any(inside))return F(1);
        F x=lo(gridX-2,hi(0,floorF(a))),y=lo(gridZ-2,hi(0,floorF(b)));
        I p=toI(y*gridX+x);
        auto sample=[&](int k){
            const auto* v=shade.data()+k;
#ifdef __AVX512F__
            return F(_mm512_i32gather_ps(p,v,4));
#else
            return F(_mm512_i32gather_ps(v,p,4));
#endif
        };
        return sel(inside,mix(mix(sample(0),sample(1),a-x),mix(sample(gridX),sample(gridX+1),a-x),b-y),F(1));
    }
};
struct Deck {
    Receiver apron,plant,carrier;
    void capture(const Port& motion,Pt eye){
        apron.capture(motion,eye,{0,0,256},196,92);
        plant.capture(motion,eye,{588,0,137},384,98);
        carrier.capture(motion,eye,{588,224,1093},330,85);
    }
    F visibility(V q)const{
        return apron.visibility(q)*plant.visibility(q)*carrier.visibility(q);
    }
};
}
