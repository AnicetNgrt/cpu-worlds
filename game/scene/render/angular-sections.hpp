#pragma once
#include "aperture-section.hpp"
#include "../core.h"
#include <cmath>

namespace peri::footprint {
// Opposite rays traverse the same clear fraction of a column. Use
// the six axial directions and twelve bisectors, storing each line
// once. Triangles share their exact boundary weights on the octahedron.
template<unsigned N> class Silhouette {
    static float dot(Vec a,Vec b){return a.x*b.x+a.y*b.y+a.z*b.z;}
    static Vec mul(Vec a,float t){return {a.x*t,a.y*t,a.z*t};}
    static Vec sub(Vec a,Vec b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
    static Vec cross(Vec a,Vec b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
    static Vec unit(Vec a){return mul(a,1.f/std::sqrt(dot(a,a)));}
    struct Plane {
        Vec normal,u,v;
        float offsetX,offsetY,gridX,gridY;
        Section<N> integral;
        // Transport the transverse point to the source plane along the
        // shortest arc. A rotation in the tangent plane preserves area.
        float sample(Vec p,Vec d,float width)const{
            if(!gridX)return 0.f;
            const float mu=dot(d,normal);
            const float t=dot(p,normal)/((mu<0.f?-1.f:1.f)+mu);
            Vec q=sub(p,mul(d,t));
            const float x=(dot(q,u)+offsetX)*gridX;
            const float y=(dot(q,v)+offsetY)*gridY;
            const float dx=width*gridX,dy=width*gridY;
            return float(integral.mean(x,y,dx,dy));
        }
    };
    Plane planes[9]{};
    float radius=0.f;
public:
    // The emitter supplies the finest covered fractions at its own
    // resolution and bounds. All larger exposures reuse those cells.
    template<class Emit> void build(Emit source){
        float farthest=0.f;
        constexpr Vec axes[3]={{1,0,0},{0,1,0},{0,0,1}};
        for(int i=0;i<9;i++){
            Plane& s=planes[i];
            int a=i<3?i:(i-3)/2;
            Vec b=axes[(a+1)%3];
            s.normal=i<3?axes[a]:unit(sub(axes[a],mul(b,(i&1)?-1.f:1.f)));
            if(i<3){
                s.u=axes[i==0?2:0];
                s.v=axes[i==1?2:1];
            }else{
                s.u=axes[(a+2)%3];s.v=cross(s.normal,s.u);
            }
            s.gridX=s.gridY=0.f;
            source(s.u,s.v,s.normal,[&](float x,float y,float width,float height,
                                       const auto& leaf){
                if(width<=0.f||height<=0.f)return;
                s.offsetX=-x;s.offsetY=-y;
                s.gridX=N/width;s.gridY=N/height;
                s.integral.build([&](unsigned i,unsigned j){
                    const double a=leaf(i,j);
                    if(a>0.){
                        float u=std::abs(x+(i+.5f)/s.gridX)+.5f/s.gridX;
                        float v=std::abs(y+(j+.5f)/s.gridY)+.5f/s.gridY;
                        farthest=std::max(farthest,u*u+v*v);
                    }
                    return a;
                });
            });
        }
        radius=std::sqrt(farthest);
    }
    // A cut cell contributes over its whole support, including the
    // corners beyond the last point hit by a ray in the source.
    float extent()const{return radius;}
    // Conservative radius of a unit-width aperture after transformation
    // into the model, rotation, and return to the physical beam.
    static float margin(float across,float height){
        const float stretch=std::max(1.f/across,height);
        return stretch*across*std::sqrt(.5f*stretch/height);
    }
    // An instance can be seen directly, through a reflection or from
    // a source of light. Transform its whole aperture, including the
    // area element, by the same map in every case. The transverse area
    // changes by det(inverse scale) / |inverse scale * direction|.
    float visible(Vec p,Vec d,Vec axis,Vec bend,float across,float height,float width)const{
        auto north=unit(cross(axis,bend)),east=cross(north,axis);
        auto model=[&](Vec q){return Vec{dot(q,east)*across,dot(q,axis)/height,dot(q,north)*across};};
        const Vec a=model(d);
        const float stretch=1.f/std::sqrt(dot(a,a));
        return coverage(model(p),mul(a,stretch),across*width*std::sqrt(stretch/height));
    }
    // p and d are a position on the ray and its unit direction in
    // model space. The caller maps both position and aperture area by
    // the same local transform. No distance or camera index is stored.
    float coverage(Vec p,Vec d,float width)const{
        if(!(width>0.f))return 0.f;
        p=sub(p,mul(d,dot(p,d)));
        float w[3]={std::abs(d.x),std::abs(d.y),std::abs(d.z)};
        const float q=2.f/(w[0]+w[1]+w[2]);
        const float component[3]={d.x,d.y,d.z};
        unsigned a=w[0]>=w[1]?0:1;
        if(w[2]>w[a])a=2;
        for(auto& x:w)x*=q;
        auto pair=[&](unsigned i,float weight){
            if(weight<=0.f)return 0.f;
            const int index=3+2*i+(component[i]*component[(i+1)%3]<0.f);
            return weight*planes[index].sample(p,d,width);
        };
        if(w[a]>1.f){
            const int b=(a+1)%3,c=(a+2)%3;
            return (w[a]-1.f)*planes[a].sample(p,d,width)+pair(a,w[b])+pair(c,w[c]);
        }
        return pair(0,1.f-w[2])+pair(1,1.f-w[0])+pair(2,1.f-w[1]);
    }
};
}
