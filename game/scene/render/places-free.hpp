#pragma once
#include <cmath>
#include "places-keep.hpp"
// Free ground: 0 on every built place and KEEP metres round it, 1 from 6 km further out. New rules of relief are multiplied by it.
namespace peri::erosion {
constexpr int PLACES=int(sizeof(PLACE)/sizeof(PLACE[0]));
constexpr float KEEP=3000.f;          // metres beyond the last house
// Distances to built places use their projections on the datum.
struct Projection {
    double radius[PLACES],scale[PLACES];
    Projection(){
        for(int i=0;i<PLACES;i++){
            const auto& q=PLACE[i];
            radius[i]=std::sqrt(q[0]*q[0]+q[1]*q[1]+q[2]*q[2]);
            scale[i]=1.e7/radius[i];
        }
    }
};
inline const Projection& projection(){static const Projection p;return p;}
struct Origin {
    double xyz[3]{};Vec to[PLACES]{};float reach[PLACES]{};int count=0;float own=0.f;
    void init(double x,double y,double z){
        xyz[0]=x;xyz[1]=y;xyz[2]=z;count=0;own=0.f;
        const auto& scale=projection().scale;
        for(int i=0;i<PLACES;i++){
            const auto& q=PLACE[i];
            const double k=scale[i],a=q[0]*k-x,b=q[1]*k-y,c=q[2]*k-z; // the list holds real heights, distances are taken on the datum sphere
            if(a*a+b*b+c*c<3.e5*3.e5){reach[count]=float(q[3])+KEEP;to[count++]={float(a),float(b),float(c)};}
        }
    }
    F free(V p,float keep=KEEP,float fade=6000.f)const{      // rock that stands beside a town may come nearer to it than new hills
        F w(1.f);
        for(int k=0;k<count;k++){const float r=reach[k]-KEEP+keep;V d=V(to[k])-p;w=w*smooth(r,r+fade,sqrtF(dot(d,d)));}
        return w;
    }
};
// The same at one point of the datum sphere (1e7 m).
inline double free(double x,double y,double z){Origin o;o.init(x,y,z);const F w=o.free(V(0.f));alignas(64) float s[sizeof(F)/4];__builtin_memcpy(s,&w,sizeof s);return s[0];}
}
