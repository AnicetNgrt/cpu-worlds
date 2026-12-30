#pragma once
// Rounded edges by light, one ray at a time in doubles, for civ::Solid. The packet version for the game's own bodies is edge.hpp.
// Flat-sided kinds (Box, Loft with its cut corners) and the rims of round Cylinders. Other kinds return share 0.
#include "../../structure/solid.hpp"
namespace civ {
struct Edge {P normal;double share=0,variance=0;};
// point: metres from the solid's centre along u, v, w. normal: true unit normal in the same axes, outward. pixel: width on the surface in metres.
// radius: of the edge in metres. Light the face with its own normal and, where share > 0, once more with Edge::normal, then mix the two LIGHT
// results by share. Near an edge share goes to 1, so close up only the turned normal counts. variance: add to a2 of GGX, a2 = min(1, rough^4 + variance).
// The turned normal can face away from the eye at grazing angles; the caller tips it back, as with any bent normal.
inline Edge rounded(const Solid& s,P point,P normal,double pixel,double radius){
    Edge out{normal,0,0};if(radius<=0||(s.kind!=Box&&s.kind!=Loft&&s.kind!=Cylinder))return out;
    struct Side {P across;double e,k;P m;double away;} side[12];int count=0;       // direction to the edge within the face, distance to it, tan of half the turn
    auto add=[&](P m,double away){                                 // m: unit normal of the neighbour, away: distance of the point from its plane
        const double c=normal.dot(m);if(c>.996||c<-.996||count==12)return;
        const double sine=std::sqrt(1-c*c);side[count++]={(m-normal*c)*(1/sine),std::max(0.,away)/sine,sine/(1+c),m,away};};
    if(s.kind==Cylinder){
        const double r=std::hypot(point.x,point.z);if(std::abs(s.h.x-s.h.z)>.02*s.h.x)return out;
        const P round=r>1e-12?P{point.x/r,0,point.z/r}:P{1,0,0};
        if(std::abs(normal.y)>.7){add(round,s.h.x-r);add(round*-1.,s.h.x+r);}
        else for(double g:{-1.,1.})add({0,g,0},s.h.y-g*point.y);
    }else{
        const double* k=s.s;const P q{point.x/s.h.x,point.y/s.h.y,point.z/s.h.z};
        auto plane=[&](P m,double room){const P g{m.x/s.h.x,m.y/s.h.y,m.z/s.h.z};const double l=1/g.size();add(g*l,(room-m.dot(q))*l);};
        plane({0,1,0},1);plane({0,-1,0},1);
        for(int i:{-1,1}){
            if(s.kind==Box){plane({double(i),0,0},1);plane({0,0,double(i)},1);continue;}
            plane({double(i),-k[2]-k[4]*i,0},k[0]);plane({0,-k[3]-k[5]*i,double(i)},k[1]);
            if(k[6]>0||k[7]!=0)for(int j:{-1,1})plane({double(i),-k[2]-k[3]+k[7]-k[4]*i-k[5]*j,double(j)},k[0]+k[1]-k[6]);
        }
    }
    P tilt;double keep=1,square=0,sum=0;
    for(int i=0;i<count;++i){
        const Side& a=side[i];double face=1e30;                    // width of the face behind this edge
        for(int j=0;j<count;++j)if(side[j].across.dot(a.across)<-.5)face=std::min(face,a.e+side[j].e);
        const double r=std::min(radius*a.k,.5*face);if(r<1e-9)continue;
        double w=std::max(pixel,1e-3*r);if(a.e>=2*r+w)continue;
        // A cut corner takes away part of the planes beside it. Count an edge only where its nearest point is still on the body.
        double real=1;for(int j=0;j<count;++j)if(j!=i)real=std::min(real,1+(side[j].away-a.e*a.across.dot(side[j].m))/r);if(real<=0)continue;
        double f=std::min(1.,std::max(0.,(w/r-.5)/.75));f=f*f*(3-2*f);
        // Close: a window over the pixel, folded back at the edge. tan of the tilt falls from k at the edge to 0 at distance r.
        const double b=std::min(w,face),lo=a.e-.5*b,sign=lo<0?-1:1,x=std::min(r,std::abs(lo)),y=std::min(r,a.e+.5*b),p=1-x/r,q=1-y/r;
        const double in=(y-sign*x)/b,first=r/b*.5*((1-q*q)-sign*(1-p*p)),second=r/b/3*((1-q*q*q)-sign*(1-p*p*p));
        // Far: a tent that is nothing at the outline, so an edge never arrives at full strength in one step.
        const double v=std::min(std::max(w,2*r),.5*face),tent=std::max(0.,1-std::abs(2*a.e/v-1))*std::min(1.,2*r/v);
        const double share=real*((1-f)*in+f*tent),one=real*((1-f)*first+f*tent*.5)*a.k,two=real*((1-f)*second+f*tent/3)*a.k*a.k;
        if(share<=0)continue;
        tilt=tilt+a.across*one;square+=two;sum+=share;keep*=1-std::min(1.,share);
    }
    if(sum<=1e-9)return out;
    // Where edges meet, the tilts add; the share is what at least one of them covers.
    out.share=1-keep;const P t=tilt*(1/out.share);const double l=1+t.dot(t);
    out.normal=(normal+t).unit();out.variance=std::min(.25,std::max(0.,square/out.share-t.dot(t))/l);return out;
}
// The same for a hit as steps.hpp reports it: local and ln in the frame the solid itself is given in (Found::local, Found::ln, *Found::what).
// The result's normal is in that frame too.
inline Edge roundedAt(const Solid& s,P local,P ln,double pixel,double radius){
    const P p=local-s.c;ln=ln.unit();Edge e=rounded(s,{p.dot(s.u),p.dot(s.v),p.dot(s.w)},{ln.dot(s.u),ln.dot(s.v),ln.dot(s.w)},pixel,radius);
    e.normal=s.u*e.normal.x+s.v*e.normal.y+s.w*e.normal.z;return e;
}
}
