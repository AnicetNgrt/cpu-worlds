#pragma once
#include <algorithm>
#include <cmath>
#include "footprint.hpp"

namespace peri::footprint {

// A sphere sampled on the vertices of a folded octahedral chart. Each
// sample owns the half steps up to its neighbours, clipped to the chart.
// Integrating both copies of a seam vertex gives it one whole footprint.
// This measure is independent of the field (colour, ice, rain, etc.).
template<int N> struct Octahedron {
    static_assert(N>=2&&!(N&(N-1)));
private:
    struct Vertex {
        double x,y,z,len;
        double dot(Vertex b)const{return x*b.x+y*b.y+z*b.z;}
    };
    struct UV {
        double u,v;
        Vertex direction()const{
            const double z=1-u-v,t=std::min(0.,z),x=u+t,y=v+t;
            return {x,y,z,std::sqrt(x*x+y*y+z*z)};
        }
        double side()const{return 1-u-v;}
    };
    // Each face maps affinely before normalisation. The determinant of
    // three of its vectors is the planar triangle's signed double area.
    // Keep that factor explicit even when the vertices are very close.
    static double polygon(const UV* p,int n){
        if(n<3)return 0;
        double a=0;
        const Vertex u=p[0].direction();
        Vertex v=p[1].direction();
        for(int i=2;i<n;i++){
            const double det=(p[i-1].u-p[0].u)*(p[i].v-p[0].v)-
                             (p[i-1].v-p[0].v)*(p[i].u-p[0].u);
            const Vertex w=p[i].direction();
            const double scale=u.len*v.len*w.len+u.dot(v)*w.len+v.dot(w)*u.len+w.dot(u)*v.len;
            a+=2*std::atan2(std::abs(det),scale);
            v=w;
        }
        return a;
    }
    static double half(const UV* p,double sign){
        UV clipped[6];int n=0;
        for(int i=0;i<4;i++){
            const UV a=p[i],b=p[(i+1)&3];
            const double s=a.side()*sign,t=b.side()*sign;
            if(s>=0)clipped[n++]=a;
            if((s>0&&t<0)||(s<0&&t>0)){
                const double r=s/(s-t);
                clipped[n++]={a.u+r*(b.u-a.u),a.v+r*(b.v-a.v)};
            }
        }
        return polygon(clipped,n);
    }
public:
    // Reuse rotations and reflections bit for bit, including the corners
    // of the chart which all meet on the other side of the sphere.
    static int fold(int i){return std::max(i,N-1-i)-N/2;}
    static double area(int x,int y){
        int i=fold(x),j=fold(y);
        if(i>j)std::swap(i,j);
        constexpr double h=2./(N-1);
        const double l=i*h,b=j*h,r=std::min(1.,(i+1)*h),t=std::min(1.,(j+1)*h);
        const UV p[]={{l,b},{r,b},{r,t},{l,t}};
        if(r+t<=1||l+b>=1)return polygon(p,4);
        return half(p,1)+half(p,-1);
    }
    template<class T,class Scalar,class Source>
    static void collect(Integral<T,Scalar>* to,Source leaf){
        Parents<N>::collect(to,[&](int x,int y){
            return integrate(leaf(x,y),Scalar(area(x,y)));
        });
    }
};

} // namespace peri::footprint
