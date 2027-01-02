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
        float offsetX,offsetY,gridX,gridY;
        float read(const Section<N>& integral,float u,float v,float width)const{
            if(!gridX)return 0.f;
            const float dx=width*gridX,dy=width*gridY;
            return float(integral.mean((u+offsetX)*gridX,(v+offsetY)*gridY,dx,dy));
        }
    };
    // A hit queries up to three planes. Keep all nine transforms on
    // adjacent lines, independently of the size of their prefix tables.
    float radius=0.f;
    Plane planes[9]{};
    Section<N> sums[9]{};
public:
    // The emitter supplies the finest covered fractions at its own
    // resolution and bounds. All larger exposures reuse those cells.
    template<class Emit> void build(Emit source){
        float farthest=0.f;
        constexpr Vec axes[3]={{1,0,0},{0,1,0},{0,0,1}};
        for(int i=0;i<9;i++){
            Plane& s=planes[i];
            Vec normal,u,v;
            int a=i<3?i:(i-3)/2;
            Vec b=axes[(a+1)%3];
            normal=i<3?axes[a]:unit(sub(axes[a],mul(b,(i&1)?-1.f:1.f)));
            if(i<3){
                u=axes[i==0?2:0];
                v=axes[i==1?2:1];
            }else{
                u=axes[(a+2)%3];v=cross(normal,u);
            }
            s.gridX=s.gridY=0.f;
            source(u,v,normal,[&](float x,float y,float width,float height,
                                       const auto& leaf){
                if(width<=0.f||height<=0.f)return;
                s.offsetX=-x;s.offsetY=-y;
                s.gridX=N/width;s.gridY=N/height;
                sums[i].build([&](unsigned i,unsigned j){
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
        return aligned(p,d,axis,unit(cross(axis,bend)),across,height,width);
    }
    float aligned(Vec p,Vec d,Vec axis,Vec north,float across,float height,float width)const{
        auto east=cross(north,axis);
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
        const float reach=radius+.70712f*width+1.e-5f;
        if(dot(p,p)>reach*reach)return 0.f;
        float w[3]={std::abs(d.x),std::abs(d.y),std::abs(d.z)};
        const float q=2.f/(w[0]+w[1]+w[2]);
        const float component[3]={d.x,d.y,d.z};
        unsigned a=w[0]>=w[1]?0:1;
        if(w[2]>w[a])a=2;
        for(auto& x:w)x*=q;
        // The nine rotations have only one or two nonzero
        // coefficients per row. The same normal and tangent basis
        // used when building the sections rotates the query onto them.
        const float pos[3]={p.x,p.y,p.z};
        auto pair=[&](unsigned i,float weight){
            if(weight<=0.f)return 0.f;
            const unsigned j=(i+1)%3,k=(i+2)%3;
            const bool opposite=component[i]*component[j]<0.f;
            const unsigned index=3+2*i+unsigned(opposite);
            const float n=1.f/std::sqrt(2.f),m=opposite?-n:n;
            const float mu=component[i]*n+component[j]*m;
            const float t=(pos[i]*n+pos[j]*m)/((mu<0.f?-1.f:1.f)+mu);
            const float u=pos[k]-component[k]*t;
            const float v=(pos[i]-component[i]*t)*m-(pos[j]-component[j]*t)*n;
            return weight*planes[index].read(sums[index],u,v,width);
        };
        if(w[a]>1.f){
            const int b=(a+1)%3,c=(a+2)%3;
            const float mu=component[a],t=pos[a]/((mu<0.f?-1.f:1.f)+mu);
            const unsigned i=a==0?2:0,j=a==1?2:1;
            const float u=pos[i]-component[i]*t,v=pos[j]-component[j]*t;
            return (w[a]-1.f)*planes[a].read(sums[a],u,v,width)+pair(a,w[b])+pair(c,w[c]);
        }
        return pair(0,1.f-w[2])+pair(1,1.f-w[0])+pair(2,1.f-w[1]);
    }
};
}
