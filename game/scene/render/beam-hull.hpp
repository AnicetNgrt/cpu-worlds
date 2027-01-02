#pragma once
#include "footprint.hpp"
#include <cassert>
#include <cmath>

namespace peri::footprint {

// Local coordinates live in [-.5,.5]^2 in the detector. Ray (u,v)
// has direction (x+u*pitch,y+v*pitch,1) in the lens basis. Computing
// determinants in local coordinates avoids subtracting nearly equal
// world positions when a tiny source is magnified near the limb.
struct Aperture {
    double x,y,pitch;
    struct Point {double u,v;};
    struct Portion {double area,u,v;};
    double angle(Point a,Point b,Point c)const{
        const double determinant=((b.u-a.u)*(c.v-a.v)-(b.v-a.v)*(c.u-a.u))*pitch*pitch;
        const double ax=x+pitch*a.u,ay=y+pitch*a.v;
        const double bx=x+pitch*b.u,by=y+pitch*b.v;
        const double cx=x+pitch*c.u,cy=y+pitch*c.v;
        const double A=std::sqrt(1.+ax*ax+ay*ay),B=std::sqrt(1.+bx*bx+by*by),C=std::sqrt(1.+cx*cx+cy*cy);
        return 2.*std::atan2(determinant,A*B*C+A*(1.+bx*cx+by*cy)+B*(1.+ax*cx+ay*cy)+C*(1.+ax*bx+ay*by));
    }
    double area()const{
        return angle({-.5,-.5},{.5,-.5},{.5,.5})+angle({-.5,-.5},{.5,.5},{-.5,.5});
    }
};

// Clip the whole footprint against a convex source. Each plane is the
// actual ray constraint (a + b*u + c*v)*t <= h, in the ray's own units.
// For h < 0 the plane is an upper bound on inverse depth. The limiting
// upper bound partitions the silhouette into disjoint visible faces.
// The ray need never hit the centre. This works unchanged on outgoing,
// shadow and reflected beams, including a source smaller than a pixel.
template<unsigned Capacity> struct BeamHull {
    using Point=Aperture::Point;
    using Portion=Aperture::Portion;
    struct Plane {
        double a,b,c,h;
        double at(Point q)const{return a+b*q.u+c*q.v;}
    };
    Plane plane[Capacity];
    unsigned count=0;
    void put(double a,double b,double c,double h){
        assert(count<Capacity);
        plane[count++]={a,b,c,h};
    }
    struct Polygon {
        Point ring[Capacity+6];
        unsigned n;
        void begin(){
            n=4;
            ring[0]={-.5,-.5};ring[1]={.5,-.5};ring[2]={.5,.5};ring[3]={-.5,.5};
        }
        // Keep the half-plane p<=0. Endpoints on the edge belong to
        // both sides geometrically but contribute zero measure.
        bool clip(const Plane& p){
            const double r=.5*(std::abs(p.b)+std::abs(p.c));
            if(p.a<=-r)return true;
            if(p.a>=r){n=0;return false;}
            Point next[Capacity+6];
            unsigned m=0;
            Point a=ring[n-1];double da=p.at(a);
            for(unsigned i=0;i<n;++i){
                const Point b=ring[i];
                const double db=p.at(b);
                if((da<0.&&db>0.)||(da>0.&&db<0.)){
                    const double f=da/(da-db);
                    next[m++]={a.u+f*(b.u-a.u),a.v+f*(b.v-a.v)};
                }
                if(db<=0.)next[m++]=b;
                a=b;da=db;
            }
            n=m;
            if(m<3)return false;
            for(unsigned i=0;i<m;i++)ring[i]=next[i];
            return true;
        }
        bool whole()const{
            return n==4&&ring[0].u==-.5&&ring[0].v==-.5&&ring[1].u==.5&&ring[1].v==-.5&&
                   ring[2].u==.5&&ring[2].v==.5&&ring[3].u==-.5&&ring[3].v==.5;
        }
        template<class Lens> Portion sample(const Lens& beam)const{
            Portion q{};
            for(unsigned i=2;i<n;i++){
                const auto a=ring[0],b=ring[i-1],c=ring[i];
                const double omega=beam.angle(a,b,c);
                if(!(omega>0.))continue;
                q.area+=omega;
                q.u+=omega*(a.u+b.u+c.u);
                q.v+=omega*(a.v+b.v+c.v);
            }
            if(q.area>0.){
                q.u/=3.*q.area;q.v/=3.*q.area;
            }
            return q;
        }
    };
    // rear is a lower bound on 1/t from a nearer receiver. It can be
    // slanted across the aperture. Integrate every exposed face before
    // mixing the response, so opposite normals keep their own lighting.
    template<class Receive> void faces(Plane rear,Receive receive,double from=0.)const{
        for(unsigned i=0;i<count;i++){
            const Plane f=plane[i];
            if(!(f.h<0.))continue;
            Polygon polygon;
            polygon.begin();
            if(!polygon.clip({f.a-rear.a*f.h,f.b-rear.b*f.h,f.c-rear.c*f.h,0.}))continue;
            if(from>0.&&!polygon.clip({f.h-from*f.a,-from*f.b,-from*f.c,0.}))continue;
            bool inside=true;
            for(unsigned k=0;k<count;k++){
                if(i==k)continue;
                const Plane g=plane[k];
                const Plane side{g.h*f.a-f.h*g.a,g.h*f.b-f.h*g.b,g.h*f.c-f.h*g.c,0.};
                if(side.a==0.&&side.b==0.&&side.c==0.){
                    if(g.h<0.&&k<i){inside=false;break;}
                    continue;
                }
                if(!polygon.clip(side)){inside=false;break;}
            }
            if(!inside)continue;
            receive(i,polygon,Plane{f.a/f.h,f.b/f.h,f.c/f.h,0.});
        }
    }
    template<class Receive> void visit(const Aperture& beam,Plane rear,Receive receive)const{
        faces(rear,[&](unsigned i,const Polygon& polygon,Plane){
            const auto& f=plane[i];
            const Portion s=polygon.sample(beam);
            if(!(s.area>0.))return;
            const double d=f.at({s.u,s.v});
            if(d<0.)receive(i,s,f.h/d);
        });
    }
};
}
