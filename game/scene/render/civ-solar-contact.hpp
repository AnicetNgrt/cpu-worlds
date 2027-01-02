#pragma once
#include <cmath>
#include "footprint.hpp"

// Integrate the same visibility predicate over a water facet's detector
// footprint and a finite stellar disc. The two supports are independent.
namespace peri::solarContact {
struct Point { double x,y,u,v; };

// Two orthogonal angular harmonics of eight evenly spaced angles.
// E[xx]=E[yy]=1/12 for the square, E[uu]=E[vv]=1/4 for the disc.
// Odd moments and all six cross terms vanish. No pixel-dependent jitter.
inline Point point(int i){
    constexpr double x=.15622985705189125,y=.37717223974228575;
    constexpr double u=.6532814824381883,v=.2705980500730985;
    constexpr Point q[]={{ x, y, u, v},{-y,-x, v, u},{ y,-x,-v, u},{-x, y,-u, v},
                         {-x,-y,-u,-v},{ y, x,-v,-u},{-y, x, v,-u},{ x,-y, u,-v}};
    return q[i];
}

// For high-sample runs, interleave a Hammersley sequence with its
// reflection so a full disc converges instead of repeating a single ring.
inline double reverse(unsigned i,unsigned base){
    double p=1.,v=0.;
    for(;i;i/=base){
        p/=base;
        v+=(i%base)*p;
    }
    return v;
}
inline Point refined(unsigned i,unsigned pairs){
    const unsigned j=i/2;
    const double sign=i&1?-1.:1.;
    const double angle=2.*std::acos(-1.)*reverse(j+1,5);
    const double r=sign*std::sqrt(reverse(j+1,3));
    return {sign*((j+.5)/pairs-.5),sign*(reverse(j,2)+.5/pairs-.5),
            r*std::cos(angle),r*std::sin(angle)};
}

template<class P,class Ask>
inline double transmitted(P from,P normal,P ray,double distance,double pitch,
                          P right,P over,P sun,double radius,Ask ask,int rays=8){
    const P a=(std::abs(sun.y)<.9?P{0,1,0}:P{1,0,0}).cross(sun).unit();
    const P b=sun.cross(a);
    const double slope=ray.dot(normal);
    footprint::Integral<double,double> sum{};
    const unsigned pairs=rays>8?(unsigned(rays)+1)/2:4;
    for(unsigned i=0;i<2*pairs;i++){
        const Point p=pairs==4?point(i):refined(i,pairs);
        const P step=right*(pitch*p.x)+over*(pitch*p.y);
        const double change=normal.dot(step),den=slope+change;
        if(!(den<0.))continue;
        // Intersect the actual off-centre ray with the tangent plane,
        // retaining the parent contact offset even at grazing incidence.
        const P at=from+(step*slope-ray*change)*(distance/den);
        const P direction=(sun+a*(radius*p.u)+b*(radius*p.v)).unit();
        const P q=ray+step;
        const double r2=q.dot(q);
        sum=sum+footprint::integrate(ask(at,direction),1./(r2*std::sqrt(r2)));
    }
    return sum.area>0.?sum.value():ask(from,sun);
}
}
