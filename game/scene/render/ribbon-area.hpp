#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace peri::footprint {
// Half-open tapered strips carry a linear attribute from start to end.
// Integrate the part inside a receiver, retaining the two endpoint
// weights. No pixel centre has to land on the strip for it to be seen.
struct Ribbon {
    struct Point { double x,y; };
    struct Ends {
        double a=0,b=0;
        double area()const{return a+b;}
        double apply(double u,double v)const{return a*u+b*v;}
        Ends operator+(Ends q)const{return {a+q.a,b+q.b};}
        Ends operator*(double k)const{return {a*k,b*k};}
    };
    struct Integral {Ends inside,fringe;};
    struct Bounds {double x0,y0,x1,y1;};
private:
    struct Vertex {
        double x,y,t,s;
        Vertex between(Vertex p,double a)const{
            return {x+a*(p.x-x),y+a*(p.y-y),t+a*(p.t-t),s+a*(p.s-s)};
        }
    };
    // A convex quadrilateral gains at most one vertex per clip.
    struct Polygon {
        Vertex node[8];
        int n=0;
        template<bool xAxis,bool lower> void cut(Polygon& out,double plane)const{
            out.n=0;
            if(!n)return;
            auto edge=[&](Vertex p){return (xAxis?p.x:p.y)-plane;};
            Vertex a=node[n-1];double u=edge(a);
            for(int i=0;i<n;++i){
                const Vertex b=node[i];const double v=edge(b);
                if((u<0.&&v>0.)||(u>0.&&v<0.)){
                    auto p=a.between(b,u/(u-v));
                    (xAxis?p.x:p.y)=plane;
                    out.node[out.n++]=p;
                }
                if(lower?v>=0.:v<=0.)out.node[out.n++]=b;
                a=b;u=v;
            }
        }
        // On each triangle, axial t and edge coordinate s are affine.
        // h2 and h3 are the complete homogeneous polynomials of s.
        // Barycentric integration of 3*s^2-2*s^3 and t*(3*s^2-2*s^3)
        // includes the covariance of attenuation and the source.
        template<bool soft> static Ends triangle(Vertex p,Vertex q,Vertex r){
            const double area=.5*std::abs((q.x-p.x)*(r.y-p.y)-(q.y-p.y)*(r.x-p.x));
            if(!(area>0.))return {};
            double total=1.,last=(p.t+q.t+r.t)/3.;
            if constexpr(soft){
                const double x=p.s,y=q.s,z=r.s;
                const double h1=x+y+z,e2=x*y+y*z+z*x,h2=h1*h1-e2,h3=h1*(h2-e2)+x*y*z;
                total=.5*h2-.2*h3;
                auto first=[&](Vertex a){
                    const double a2=h2+a.s*(h1+a.s);
                    return a.t*(.1*a2-(h3+a.s*a2)/30.);
                };
                last=first(p)+first(q)+first(r);
            }
            return {area*std::max(0.,total-last),area*std::max(0.,last)};
        }
        template<bool soft> Ends integrate(Bounds b){
            Polygon tmp;
            cut<true,true>(tmp,b.x0);tmp.cut<true,false>(*this,b.x1);
            cut<false,true>(tmp,b.y0);tmp.cut<false,false>(*this,b.y1);
            Ends out;
            for(int i=2;i<n;i++)out=out+triangle<soft>(node[0],node[i-1],node[i]);
            return out;
        }
    };
    Point a,b,norm;
    double nearHalf,farHalf,nearEdge,farEdge,length;
    Vertex end(bool last,double side,bool outside)const{
        const auto p=last?b:a;
        const double offset=side*((last?farHalf:nearHalf)+(outside?(last?farEdge:nearEdge):0.));
        return {p.x+norm.x*offset,p.y+norm.y*offset,double(last),double(!outside)};
    }
public:
    Ribbon(Point left,Point right,double w0,double w1,double edge0=0.,double edge1=0.):
        a(left),b(right),nearHalf(w0),farHalf(w1),nearEdge(edge0),farEdge(edge1){
        const double x=right.x-left.x,y=right.y-left.y,d=std::sqrt(x*x+y*y);
        length=d;
        norm=d>0.?Point{-y/d,x/d}:Point{0.,0.};
    }
    Bounds bounds()const{
        const double x=std::abs(norm.x),y=std::abs(norm.y),p=nearHalf+nearEdge,q=farHalf+farEdge;
        return {std::min(a.x-x*p,b.x-x*q),std::min(a.y-y*p,b.y-y*q),
                std::max(a.x+x*p,b.x+x*q),std::max(a.y+y*p,b.y+y*q)};
    }
    Integral measure(Bounds box)const{
        if(!(box.x1>box.x0&&box.y1>box.y0))return {};
        const auto bound=bounds();
        if(bound.x1<=box.x0||bound.x0>=box.x1||bound.y1<=box.y0||bound.y0>=box.y1)return {};
        if(bound.x0>=box.x0&&bound.x1<=box.x1&&bound.y0>=box.y0&&bound.y1<=box.y1){
            // Preserve narrow tributaries even when width is smaller
            // than an ulp of the stored centre coordinate.
            auto whole=[&](double u,double v){return Ends{length*(2.*u+v)/3.,length*(u+2.*v)/3.};};
            return {whole(nearHalf,farHalf),whole(nearEdge,farEdge)*.5};
        }
        const Vertex p=end(false,-1,false),q=end(true,-1,false),r=end(true,1,false),s=end(false,1,false);
        Integral out;
        out.inside=Polygon{{p,q,r,s},4}.integrate<false>(box);
        if(nearEdge>0.||farEdge>0.)for(double sign:{-1.,1.}){
            const Vertex a=end(false,sign,false),b=end(true,sign,false);
            const Vertex c=end(true,sign,true),d=end(false,sign,true);
            // Both diagonals carry half of the same feathered edge.
            // Reversing the source only exchanges the two endpoints.
            auto tri=[&](Vertex u,Vertex v,Vertex w){return Polygon{{u,v,w},3}.integrate<true>(box);};
            out.fringe=out.fringe+(tri(a,b,c)+tri(a,c,d)+tri(d,a,b)+tri(d,b,c))*.5;
        }
        return out;
    }
};
}
