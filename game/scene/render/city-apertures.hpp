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

// An affine image of a sphere in the camera tangent plane. A detector
// clips it to a rectangle. Transform the four edges into unit-disk
// space and integrate each straight chord or circular arc analytically.
// The first moment puts a real unoccluded ray inside every retained
// piece, even if a subpixel ellipsoid crosses a detector corner.
struct Ellipse {
    double x,y,w,h,rho;
    struct Part {double x=0,y=0,area=0;};
    bool round()const{return std::abs(rho)<1.;}
    bool inside(double u,double v)const{
        if(!round())return true;
        const double a=(u-x)/w,b=(v-y)/h;
        return a*a+b*b-2*rho*a*b<=1.-rho*rho;
    }
    Part piece(double l,double b,double r,double t)const{
        if(!(r>l&&t>b&&w>0.&&h>0.))return {};
        if(!round())return {(.5*(l+r)),(.5*(b+t)),(r-l)*(t-b)};
        const double k=std::sqrt(1.-rho*rho),jac=w*h*k;
        if(l<=x-w&&r>=x+w&&b<=y-h&&t>=y+h)
            return {x,y,3.14159265358979323846*jac};
        if(inside(l,b)&&inside(l,t)&&inside(r,b)&&inside(r,t))return {(.5*(l+r)),(.5*(b+t)),(r-l)*(t-b)};
        struct P {
            double u,v;
            double dot(P q)const{return u*q.u+v*q.v;}
            double cross(P q)const{return u*q.v-v*q.u;}
        };
        const auto turn=[&](double u,double v){
            const double a=(u-x)/w;
            return P{a,((v-y)/h-rho*a)/k};
        };
        const P corner[4]={turn(l,b),turn(r,b),turn(r,t),turn(l,t)};
        double area=0.,mx=0.,my=0.;
        for(int i=0;i<4;++i){
            const P a=corner[i],z=corner[(i+1)&3],d{z.u-a.u,z.v-a.v};
            const double length=d.dot(d),along=a.dot(d);
            if(!(length>0.))continue;
            // Equivalent to along² - length*(a.a-1), with better
            // conditioning when the line grazes the unit circle.
            const double det=length-a.cross(d)*a.cross(d);
            double split[4]{0.,0.,0.,1.};
            if(det>0.){
                const double sq=std::sqrt(det);
                split[1]=std::clamp((-along-sq)/length,0.,1.);
                split[2]=std::clamp((-along+sq)/length,0.,1.);
            }
            const auto at=[&](double u){return P{a.u+u*d.u,a.v+u*d.v};};
            for(int j=1;j<4;++j){
                if(!(split[j]>split[j-1]))continue;
                const P p=at(split[j-1]),q=at(split[j]),m=at(.5*(split[j-1]+split[j]));
                if(m.dot(m)<1.){
                    const double contribution=.5*p.cross(q);
                    area+=contribution;mx+=contribution*(p.u+q.u)/3.;my+=contribution*(p.v+q.v)/3.;
                }else{
                    area+=.5*std::atan2(p.cross(q),p.dot(q));
                    const double a0=1./std::sqrt(p.dot(p)),a1=1./std::sqrt(q.dot(q));
                    mx+=(q.v*a1-p.v*a0)/3.;my+=(p.u*a0-q.u*a1)/3.;
                }
            }
        }
        if(!(area>1e-13))return {};
        return {std::clamp(x+w*mx/area,l,r),std::clamp(y+h*(rho*mx+k*my)/area,b,t),area*jac};
    }
};


class Apertures {
    struct Cell : Aperture { unsigned first=0; };
    struct Fragment { float x,y,w,h,rho; unsigned previous; bool left,above; };
    bool analytic=false;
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
    void add(double u,double v,double hx,double hy,double rho=2.){
        if(!(std::min(hx,hy)<2.))return;
        const double x=grid*u,y=grid*v,dx=grid*hx,dy=grid*hy;
        visit(x,y,dx,dy,[&](int i,int j){
            if(tiles.empty())tiles.resize(size_t(across)*((rows+15)/16));
            auto& m=tiles[block(i,j)];
            if(!m)m=std::make_unique<Tile>();
            const float a=float(x-i-.5),b=float(j+.5-y),w=float(dx),h=float(dy);
            auto& cell=m->cell[within(i,j)];
            cell.include(a-w,b-h,a+w,b+h,std::min(w,h));
            parts.push_back({a,b,w,h,float(rho),cell.first,x-dx<i,y-dy<j});
            analytic|=std::abs(rho)<1.;
            cell.first=unsigned(parts.size());
        });
    }
    // Each clipped fragment belongs to its own detector cell. Integrate
    // disjoint luminous islands over their actual support rather than
    // spending a whole detector's light on a hit in one tiny rectangle.
    template<bool shapes=false,class Visit> void each(double u,double v,double span,const Visit& read)const{
        const double x=grid*u,y=grid*v,side=grid*span;
        visit(x,y,side*.5,side*.5,[&](int i,int j){
            const auto& m=tiles[block(i,j)];
            if(!m)return;
            const auto& cell=m->cell[within(i,j)];
            const float a=float(i+.5-x),c=float(y-j-.5),inv=float(1./side);
            for(unsigned k=cell.first;k;k=parts[k-1].previous){
                const auto& q=parts[k-1];
                if constexpr(shapes){
                    // The grid accelerates the search. If the detector
                    // straddles several cells, the first intersection of
                    // source and query owns the entire clipped ellipse.
                    // Grid refinement cannot split one light into many.
                    if((q.left&&i>std::max(0.,x-side*.5))||
                       (q.above&&j>std::max(0.,y-side*.5)))continue;
                    const float l=std::max(-.5f,(a+q.x-q.w)*inv),r=std::min(.5f,(a+q.x+q.w)*inv);
                    const float b=std::max(-.5f,(c+q.y-q.h)*inv),t=std::min(.5f,(c+q.y+q.h)*inv);
                    if(r>l&&t>b)
                        read(l,b,r,t,Ellipse{double(a+q.x)*inv,double(c+q.y)*inv,
                                            double(q.w)*inv,double(q.h)*inv,q.rho});
                }else{
                    const float l=std::max(-.5f,(a+std::max(-.5f,q.x-q.w))*inv);
                    const float r=std::min(.5f,(a+std::min(+.5f,q.x+q.w))*inv);
                    const float b=std::max(-.5f,(c+std::max(-.5f,q.y-q.h))*inv);
                    const float t=std::min(.5f,(c+std::min(+.5f,q.y+q.h))*inv);
                    if(r>l&&t>b)read(l,b,r,t);
                }
            }
        });
    }
    template<class Sample> bool clipped(double u,double v,double span,const Sample& emit)const{
        if(!analytic)return false;
        int count=0;
        double total=0.;
        bool oval=false;
        each<true>(u,v,span,[&](float l,float b,float r,float t,const Ellipse& shape){
            ++count;total+=double(r-l)*(t-b);oval|=shape.round();
        });
        if(!oval||!count||!(total>0.))return false;
        struct Point {double x,y,pitch,area;int density=0;};
        Point ray[36];int used=0;
        const auto add=[&](Ellipse::Part p,double weight){
            if(p.area>0.&&weight>0.)ray[used++]={p.x,p.y,p.area,p.area*weight};
        };
        // A single resolved emitter or a substantial part of a crowded
        // detector is visited on its own merits. The remaining small
        // islands share a fixed budget of four stratified rays.
        const auto own=[&](double area){return count<=8||area>=total/8.;};
        double rest=0.;
        each<true>(u,v,span,[&](float l,float b,float r,float t,const Ellipse& shape){
            const double a=double(r-l)*(t-b);
            if(!own(a)){rest+=a;return;}
            if(shape.round()&&std::max(r-l,t-b)<.125f){
                add(shape.piece(l,b,r,t),1.);return;
            }
            const double x=.5*(l+r),y=.5*(b+t);
            add(shape.piece(l,b,x,y),1.);add(shape.piece(x,b,r,y),1.);
            add(shape.piece(l,y,x,t),1.);add(shape.piece(x,y,r,t),1.);
        });
        if(rest>0.){
            int selected=0;double end=0.;
            each<true>(u,v,span,[&](float l,float b,float r,float t,const Ellipse& shape){
                const double a=double(r-l)*(t-b);
                if(own(a))return;
                end+=a;
                while(selected<4&&end>=rest*((selected+.5)/4.)){
                    add(shape.piece(l,b,r,t),rest/(4.*a));
                    ++selected;
                }
            });
        }
        // Correct for the proposal density on overlaps. Each contribution
        // is the returned radiance of the nearest actual surface, so opaque
        // geometry in front of this source really masks its emission.
        if(count>1&&used)each<true>(u,v,span,[&](float l,float b,float r,float t,const Ellipse& shape){
            for(int j=0;j<used;++j){
                auto& q=ray[j];
                q.density+=l<=q.x&&q.x<=r&&b<=q.y&&q.y<=t&&shape.inside(q.x,q.y);
            }
        });
        for(int j=0;j<used;++j){
            const auto& q=ray[j];
            emit(float(q.x),float(q.y),float(q.pitch),float(q.area/std::max(q.density,1)));
        }
        return true;
    }

    template<class Sample> float sparse(double u,double v,double span,const Aperture& outer,const Sample& emit)const{
        const double bounds=(outer.x1-outer.x0)*(outer.y1-outer.y0);
        if(tiles.empty()||!(bounds>0.&&span>0.))return 0.f;
        if(clipped(u,v,span,emit))return 1.f;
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
