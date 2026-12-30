#pragma once
#include "habitat-geometry.hpp"
#include <vector>
namespace peri::colonies::sight {
// Projection cells stay in the original depth and primitive order.
// A zero offset means that the rectangle needs no extra clipping.
struct Tangents {
    struct Fence {float slope,offset;bool lower;};
    std::vector<Fence> silhouette;
    bool clip(unsigned fences,int row,int& l,int& r)const{
        if(fences){
            unsigned end=fences>>5,first=end-(fences&31);
            for(unsigned i=first;i<end;++i){
                const auto& q=silhouette[i];
                int x=int(q.slope*row+q.offset);
                if(q.lower)l=std::max(l,x);
                else r=std::min(r,x);
            }
        }
        return l<=r;
    }
    // A tangent to an oriented box joins two caps, exactly one of
    // which faces the eye. Its plane through the eye projects to a line
    // on the film even if either endpoint lies behind the camera.
    // Keep an outward error allowance both in the shape and on screen.
    template<int cw,int ch> unsigned project(const Camera& camera,Pt r,Pt u,Pt f,double zoom,
                                            Pt eye,Vec dx,Vec dy,Vec dz){
        unsigned begin=unsigned(silhouette.size());
        auto corners=[&](double a,double b,Vec axisA,Vec axisB){
            const auto v=point(axisA),w=point(axisB);
            const double ra=1.000012+1.12e-5*std::abs(a);
            const double rb=1.000012+1.12e-5*std::abs(b);
            for(double i:{-ra,ra})for(double j:{-rb,rb}){
                if((i*a>ra*ra)==(j*b>rb*rb))continue;
                double x=b-j,y=i-a;
                Pt plane=v*x+w*y;
                if(x*i+y*j>0.)plane=plane*(-1.);
                const double cross=plane.dp(r);
                if(std::abs(cross)<1.e-12)continue;
                const double slope=plane.dp(u)/cross;
                const double centre=.5*camera.w-.5*camera.h*slope-zoom*(plane.dp(f)/cross);
                const double guard=1.75*(1.+std::abs(slope))+.00001*zoom*(plane.size()/std::abs(cross));
                if(!(std::abs(centre)+guard+camera.h*std::abs(slope)<1.e6))continue;
                const double edge=cross>0.?std::min(0.,slope*ch)-guard:std::max(0.,slope*ch)+guard;
                silhouette.push_back({float(slope*ch/cw),float((centre+edge)/cw),cross>0.});
            }
        };
        corners(eye.x,eye.y,dx,dy);
        corners(eye.x,eye.z,dx,dz);
        corners(eye.y,eye.z,dy,dz);
        const unsigned end=unsigned(silhouette.size());
        // The contour of a convex box has at most six edges.
        return end>begin?(end<<5)|(end-begin):0;
    }
    // A pressure section has two axial caps and eight tapered faces.
    // For a plane n with remaining room a at the eye, a contact requires
    // t dot(n,d) <= a. For adjacent planes with a < 0 and b >= 0 this
    // implies dot(a*m-b*n,d) >= 0. This clips the film directly, even
    // when the common edge crosses the eye plane or lies behind it.
    template<int cw,int ch> unsigned hull(const Camera& c,Pt r,Pt u,Pt f,double zoom,const Primitive& p){
        unsigned begin=unsigned(silhouette.size());
        const auto& k=p.section;
        const Pt x=point(p.u),y=point(p.v),z=point(p.w),eye=point(p.p);
        const Pt scale{x.size(),y.size(),z.size()};
        struct Face {Pt axis;double room,size;};
        auto face=[&](double a,double b,double d,double back){
            const double h=std::abs(a*eye.x)+std::abs(b*eye.y)+std::abs(d*eye.z);
            const double room=back-((a*eye.x+b*eye.y)+d*eye.z);
            return Face{x*a+y*b+z*d,room+2.4e-5*(1.+h+std::abs(back)),
                         scale.x*std::abs(a)+scale.y*std::abs(b)+scale.z*std::abs(d)};
        };
        auto angle=[&](Face a,Face b){
            if((a.room<0.)==(b.room<0.))return;
            if(a.room>=0.)std::swap(a,b);
            const auto v=b.axis*a.room-a.axis*b.room;
            const double cross=v.dp(r);
            if(std::abs(cross)<1.e-12)return;
            const double slope=v.dp(u)/cross;
            const double centre=.5*c.w-.5*c.h*slope-zoom*(v.dp(f)/cross);
            // Bound the products separately so cancellation between
            // nearly parallel faces only enlarges the admitted strip.
            const double magnitude=b.room*a.size-a.room*b.size;
            const double guard=1.75*(1.+std::abs(slope))+
                .000014*(zoom+c.w+c.h)*magnitude/std::abs(cross);
            if(!(std::abs(centre)+guard+c.h*std::abs(slope)<1.e6))return;
            const double edge=cross>0.?std::min(0.,slope*ch)-guard:std::max(0.,slope*ch)+guard;
            silhouette.push_back({float(slope*ch/cw),float((centre+edge)/cw),cross>0.});
        };
        const auto upper=face(0.,1.,0.,1.),lower=face(0.,-1.,0.,1.);
        const auto corner=[&](float a,float b){
            return face(a,-k.dx-k.dz+k.dc-k.ox*a-k.oz*b,b,k.x+k.z-k.cut);
        };
        const Face rim[]={
            face(1.,-k.dx-k.ox,0.,k.x),corner(1,1),
            face(0.,-k.dz-k.oz,1.,k.z),corner(-1,1),
            face(-1.,-k.dx+k.ox,0.,k.x),corner(-1,-1),
            face(0.,-k.dz+k.oz,-1.,k.z),corner(1,-1)};
        for(int i=0;i<8;i++){
            angle(rim[i],rim[(i+1)&7]);
            angle(rim[i],upper);
            angle(rim[i],lower);
        }
        const unsigned end=unsigned(silhouette.size());
        return end>begin?(end<<5)|(end-begin):0;
    }
    template<int cw,int ch> unsigned shape(const Camera& c,Pt r,Pt u,Pt f,double zoom,const Primitive& p){
        if(p.type==3)return hull<cw,ch>(c,r,u,f,zoom,p);
        return project<cw,ch>(c,r,u,f,zoom,point(p.p),p.u,p.v,p.w);
    }
};
// For rays through a film cell compute a lower bound on distance to
// each box, including boxes which intersect the camera plane. Let p
// denote the local eye coordinate. A plane visible from the eye gives
//   t >= |d| (abs(p)-1) / (-sign(p) dot(axis,d))
// for a hit of the unnormalised camera ray d at metric distance t.
// On a rectangular cell its denominator is affine, so one corner is
// the maximum. Bound the numerator over the whole rectangle as well.
template<int cw,int ch> struct Entry {
    struct Lens {
        float normScale;
        double zoom;
        int w,h;
        Pt f,r,u;
        explicit Lens(const Camera& c):zoom(.5*c.h/c.tanHalf),w(c.w),h(c.h),
            f(point(c.forward)),r(point(c.right)),u(point(c.up)){
            auto floor=[](Pt a,Pt b,Pt c){
                return a.dp(a)-std::abs(a.dp(b))-std::abs(a.dp(c));
            };
            // A lower eigenvalue bound for the Gram matrix also
            // covers small non-orthogonality in the stored axes.
            const double lambda=std::min({floor(f,r,u),floor(r,u,f),floor(u,f,r)});
            normScale=float(.999985*std::sqrt(std::max(0.,lambda)));
        }
        float length(int x,int y)const{
            auto separation=[&](int i,int step,int pixels){
                double k=std::max(0.,std::abs((i+.5)*step-.5*pixels)-.5*step)/zoom;
                return k*k;
            };
            return normScale*float(std::sqrt(1.+separation(x,cw,w)+separation(y,ch,h)));
        }
    };
    struct Plane {
        float a,b,base;
        float operator()(int x,int y)const{return a*x+(b*y+base);}
    };
    Plane planes[3]{};
    unsigned active=0;
    Entry()=default;
    Entry(const Lens& lens,const Primitive& p){
        auto add=[&](float coordinate,float radius,Vec axis){
            double x=std::abs(double(coordinate));
            // Bound local-coordinate and cap rounding. Near the eye
            // plain camera-independent entry remains the safer bound.
            double h=x-1.000015-1.42e-5*x-.00002/std::max(double(radius),1.e-6);
            if(!(h*radius>.0003))return;
            Pt v=point(axis)*std::copysign(1./h,-double(coordinate));
            double a=v.dp(lens.r)*cw/lens.zoom,b=-v.dp(lens.u)*ch/lens.zoom;
            double offset=v.dp(lens.f)-a*(.5*lens.w/cw)-b*(.5*lens.h/ch);
            double guard=2.e-5*v.size()*(1.+(lens.w+lens.h)/lens.zoom);
            planes[active++]={float(a),float(b),float(offset+std::max(0.,a)+std::max(0.,b)+guard)};
        };
        add(p.p.x,p.size.x,p.u);add(p.p.y,p.size.y,p.v);add(p.p.z,p.size.z,p.w);
    }
    float distance(int x,int y,float scale)const{
        if(!active)return 0;
        float limit=planes[0](x,y);
        if(active>=2)limit=std::min(limit,planes[1](x,y));
        if(active==3)limit=std::min(limit,planes[2](x,y));
        return limit>0?scale/limit:0.f;
    }
};
}
