#pragma once
#include "screen-size.hpp"
#include <cmath>
// Where local clouds, spray and dust are looked for: every cell of their fixed grid that this picture shows large enough, wherever it lies.
// Before, only a window of cells round the point under the eye was asked, so a telescope found nothing where it looked.
namespace peri::geo::cloudcells {
inline bool on(){static const bool k=screen::by("clouds");return k;}
// A cell fades in between these widths in pixels. At 1080 lines without zoom this is the distance the sea clouds always had.
constexpr double least=94.2,full=146.8;
inline double far(const Camera& c,double cell){return screen::pixels(c,cell,1.)/least;}
inline double fade(const Camera& c,double cell,double away){return screen::share(screen::pixels(c,cell,away),least,full);}
template<class D> int face(D q){const double p[3]={std::abs(q.x),std::abs(q.y),std::abs(q.z)};int k=p[0]>p[1]?0:1;return p[2]>p[k]?2:k;}
// each(axis,i,j,side): the column of cells (i,j) on this face of the cube. top: highest source above `radius`; bound: how far a cloud reaches from its source.
template<class D,class Do> void walk(const Camera& c,D eye,double radius,double cell,double bound,double top,Do&& each){
    const double limit=far(c,cell),up=double(c.tanHalf),wide=up*c.w/c.h,away=std::sqrt(eye.x*eye.x+eye.y*eye.y+eye.z*eye.z);
    if(away>radius+top+limit+bound)return;
    const double horizon=std::acos(std::min(1.,radius/away))+std::acos(radius/(radius+top));
    const auto dot=[](const Vec& a,const double* b){return double(a.x)*b[0]+double(a.y)*b[1]+double(a.z)*b[2];};
    const auto visit=[&](const auto& self,int axis,int side,int i,int j,int n)->void{
        const int a=(axis+1)%3,b=(axis+2)%3;const auto least_=[&](int k){const double x=k*cell,y=(k+n)*cell;return x>0?x:y<0?-y:0.;};
        const double x=least_(i),y=least_(j),z=std::max(x,y),slack=radius+2*cell;if(x*x+y*y+z*z>slack*slack)return;      // belongs to another face
        if(n*cell<radius*.2){
            // The column over this patch, from the ground (p) to the highest source (h); size: how far anything in it can stand off that line.
            const double u=(i+.5*n)*cell,w=(j+.5*n)*cell,v=std::sqrt(std::max(0.,radius*radius-u*u-w*w)),size=n*cell*1.3+2*cell+bound;
            double p[3],q[3],h[3],g[3];p[axis]=side*v;p[a]=u;p[b]=w;const double long_=std::sqrt(p[0]*p[0]+p[1]*p[1]+p[2]*p[2]);
            const double angle=std::acos(std::clamp((p[0]*eye.x+p[1]*eye.y+p[2]*eye.z)/(away*long_),-1.,1.));if(angle-size/radius*1.02>horizon)return;
            const double e[3]={eye.x,eye.y,eye.z};for(int k=0;k<3;++k){q[k]=p[k]-e[k];h[k]=p[k]*(1+top/long_)-e[k];g[k]=h[k]-q[k];}
            const double t=std::clamp(-(q[0]*g[0]+q[1]*g[1]+q[2]*g[2])/(top*top),0.,1.);double near=0;for(int k=0;k<3;++k){const double x_=q[k]+g[k]*t;near+=x_*x_;}
            if(near>(limit+size)*(limit+size))return;
            const double d0=dot(c.forward,q),d1=dot(c.forward,h);if(std::max(d0,d1)<-size)return;
            const auto outside=[&](const Vec& to,double k){const double x0=dot(to,q),x1=dot(to,h),s0=d0*k+size*(1+k),s1=d1*k+size*(1+k);return(x0>s0&&x1>s1)||(-x0>s0&&-x1>s1);};
            if(outside(c.up,up)||outside(c.right,wide))return;
        }
        if(n==1){each(axis,i,j,double(side));return;}
        const int h=n/2;self(self,axis,side,i,j,h);self(self,axis,side,i+h,j,h);self(self,axis,side,i,j+h,h);self(self,axis,side,i+h,j+h,h);
    };
    int n=2;while(n*.5*cell<radius*.7072+2*cell)n*=2;
    for(int axis=0;axis<3;++axis)for(int side=-1;side<=1;side+=2)visit(visit,axis,side,-n/2,-n/2,n);
}
}
