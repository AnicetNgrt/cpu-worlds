#pragma once
#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>
#include <vector>

namespace peri::civcitydraw::samples {
// Only a spatial index. A bound locates queries of the actual light
// source. It never supplies opacity, visibility, radiance or colour.
// All ordinates within one cell increase toward the camera's up axis.
struct Aperture {
    float x0=1,y0=1,x1=-1,y1=-1,half=std::numeric_limits<float>::max();
    bool valid()const{return x1>x0&&y1>y0;}
    void include(float l,float b,float r,float t,float radius){
        if(!(r>l&&t>b&&r>-.5f&&t>-.5f&&l<.5f&&b<.5f))return;
        x0=std::min(x0,std::max(-.5f,l));x1=std::max(x1,std::min(.5f,r));
        y0=std::min(y0,std::max(-.5f,b));y1=std::max(y1,std::min(.5f,t));
        half=std::min(half,radius);
    }
    // A wide, resolved source needs only the primary ray. Crossfade
    // the two quadratures, both tracing the native nearer surface.
    float weight()const{
        const float u=std::clamp(2.f-half,0.f,1.f);
        return u*u*(3.f-2.f*u);
    }
};

class Apertures {
    struct Cell : Aperture { unsigned first=0; };
    struct Fragment { float l,b,r,t; unsigned previous; };
    struct Tile { Cell cell[256]; };
    std::vector<Fragment> parts;
    int grid,cols,rows,across;
    std::vector<std::unique_ptr<Tile>> tiles;
    size_t block(int x,int y)const{return size_t(y/16)*across+x/16;}
    static int within(int x,int y){return (y&15)*16+(x&15);}
    template<class F> void visit(double x,double y,double dx,double dy,F fn)const{
        if(!(dx>0.&&dy>0.&&x+dx>0.&&x-dx<cols&&y+dy>0.&&y-dy<rows))return;
        const int x0=int(std::floor(std::max(0.,x-dx))),x1=int(std::ceil(std::min(double(cols),x+dx)));
        const int y0=int(std::floor(std::max(0.,y-dy))),y1=int(std::ceil(std::min(double(rows),y+dy)));
        for(int j=y0;j<y1;++j)for(int i=x0;i<x1;++i)fn(i,j);
    }
public:
    Apertures(int w,int h,int subdivisions):
        grid(subdivisions),cols(w*grid),rows(h*grid),across((cols+15)/16){}
    bool empty()const{return tiles.empty();}
    void add(double u,double v,double hx,double hy){
        if(!(std::min(hx,hy)<2.))return;
        const double x=grid*u,y=grid*v,dx=grid*hx,dy=grid*hy;
        visit(x,y,dx,dy,[&](int i,int j){
            if(tiles.empty())tiles.resize(size_t(across)*((rows+15)/16));
            auto& m=tiles[block(i,j)];
            if(!m)m=std::make_unique<Tile>();
            const float a=float(x-i-.5),b=float(j+.5-y),w=float(dx),h=float(dy);
            auto& cell=m->cell[within(i,j)];
            cell.include(a-w,b-h,a+w,b+h,std::min(w,h));
            parts.push_back({std::max(-.5f,a-w),std::max(-.5f,b-h),
                             std::min(.5f,a+w),std::min(.5f,b+h),cell.first});
            cell.first=unsigned(parts.size());
        });
    }
    // Each clipped fragment belongs to its own detector cell. Integrate
    // disjoint luminous islands over their actual support rather than
    // spending a whole detector's light on a hit in one tiny rectangle.
    template<class Visit> void each(double u,double v,double span,const Visit& read)const{
        const double x=grid*u,y=grid*v,side=grid*span;
        visit(x,y,side*.5,side*.5,[&](int i,int j){
            const auto& m=tiles[block(i,j)];
            if(!m)return;
            const auto& cell=m->cell[within(i,j)];
            const float a=float(i+.5-x),c=float(y-j-.5),inv=float(1./side);
            for(unsigned k=cell.first;k;k=parts[k-1].previous){
                const auto& q=parts[k-1];
                const float l=std::max(-.5f,(a+q.l)*inv),r=std::min(.5f,(a+q.r)*inv);
                const float b=std::max(-.5f,(c+q.b)*inv),t=std::min(.5f,(c+q.t)*inv);
                if(r>l&&t>b)read(l,b,r,t);
            }
        });
    }
    template<class Sample> float sparse(double u,double v,double span,const Aperture& outer,const Sample& emit)const{
        const double bounds=(outer.x1-outer.x0)*(outer.y1-outer.y0);
        if(tiles.empty()||!(bounds>0.&&span>0.))return 0.f;
        double total=0.;
        int count=0;
        each(u,v,span,[&](float l,float b,float r,float t){total+=double(r-l)*(t-b);++count;});
        if(count<2||!(total<.75*bounds))return 0.f;
        const double f=std::clamp((.75-total/bounds)*2.,0.,1.);
        const float blend=float(f*f*(3.-2.*f));
        // A Latin square distributes the visits within each chosen
        // fragment. Their area strata do not depend on frame or layout.
        constexpr int N=4;
        constexpr float X[N]={.375f,.875f,.125f,.625f},Y[N]={.375f,.125f,.625f,.875f};
        int j=0;
        double through=0.;
        float x[N]{},y[N]{},area[N]{};
        each(u,v,span,[&](float l,float b,float r,float t){
            const double a=double(r-l)*(t-b);
            through+=a;
            while(j<N&&through>=total*((j+.5)/N)){
                x[j]=l+(r-l)*X[j];y[j]=b+(t-b)*Y[j];area[j]=float(a/N);++j;
            }
        });
        if(j!=N)return 0.f;
        // Correct for the proposal density where two bounds overlap.
        // Visibility is determined by the real nearest ray test below.
        unsigned n[N]{};
        each(u,v,span,[&](float l,float b,float r,float t){
            for(int i=0;i<N;++i)n[i]+=l<=x[i]&&x[i]<=r&&b<=y[i]&&y[i]<=t;
        });
        for(int i=0;i<N;++i)
            emit(x[i],y[i],area[i],float(total/N)/std::max(1u,n[i])*blend);
        return blend;
    }

    // Intersect a primary or child aperture with exactly the same support.
    // The local camera in an interplanetary view may not line up with the
    // detector grid. A query can span both sides of any cell boundary.
    Aperture at(double u,double v,double span)const{
        if(tiles.empty()||!(span>0.&&std::isfinite(span)))return {};
        const double x=grid*u,y=grid*v,side=grid*span;
        if(side==1.&&x>=0.&&x<cols&&y>=0.&&y<rows){
            const int i=int(x),j=int(y);
            const auto& m=tiles[block(i,j)];
            if(x==i+.5&&y==j+.5)return m?m->cell[within(i,j)]:Aperture{};
        }
        Aperture out;
        visit(x,y,side*.5,side*.5,[&](int i,int j){
            const auto& m=tiles[block(i,j)];
            if(!m)return;
            const auto& b=m->cell[within(i,j)];
            if(!b.valid())return;
            const float a=float(i+.5-x),c=float(y-j-.5),inv=float(1./side);
            out.include((a+b.x0)*inv,(c+b.y0)*inv,(a+b.x1)*inv,(c+b.y1)*inv,b.half*inv);
        });
        return out;
    }
};
}
