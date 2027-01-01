// Build with c++ -std=c++17 -O3 game/test/limb-area.cpp
#include "../scene/render/limb-area.hpp"
#include <cstdio>

using peri::detector::coverage;
using peri::detector::Direction;

namespace {
Direction offset(Direction a,Direction u,Direction v,double x,double y){
    return {a.x+x*u.x+y*v.x,a.y+x*u.y+y*v.y,a.z+x*u.z+y*v.z};
}
double direct(Direction p,Direction d,Direction u,Direction v,double radius){
    // Independent midpoint quadrature using the first root along
    // each subray. No part of the projected area solver is called.
    constexpr int n=512;
    int hits=0;
    const double outside=p.dot(p)-radius*radius;
    for(int y=0;y<n;y++)for(int x=0;x<n;x++){
        const Direction q=offset(d,u,v,(x+.5)/n-.5,(y+.5)/n-.5);
        const double b=p.dot(q);
        hits+=b<=0.&&b*b>=q.dot(q)*outside;
    }
    return double(hits)/(n*n);
}
}
int main(){
    const Direction up{0,1,0},right{1,0,0};
    const double pi=std::acos(-1.);
    const Direction centre{0,0,1};
    // At depth sqrt(17) the unit sphere projects to radius 1/4.
    const Direction axis{0,0,-std::sqrt(17.)};
    if(std::abs(coverage(axis,centre,right,up,1.,-1.)-pi/16.)>1.e-12)return 1;
    if(std::abs(coverage(axis,{.5,.5,1.},right,up,1.,-1.)-pi/64.)>1.e-12)return 2;
    double worst=0.,split=0.;
    int cases=0;
    for(double a:{0.,.26,.94,1.33,2.4})for(double angle:{0.,.4,.74}){
        const Direction p{-std::sin(angle)*320,0,-std::cos(angle)*320};
        const double b=std::asin(11./320.);
        const Direction d{std::sin(angle)*std::cos(b)+std::cos(angle)*std::sin(b)*std::cos(a),
                          std::sin(a)*std::sin(b),
                          std::cos(angle)*std::cos(b)-std::sin(angle)*std::sin(b)*std::cos(a)};
        for(double width:{.000065,.000757,.002,.023,.24})for(double x:{-.7,-.31,-.004,0.,.19,.44,.69}){
            const auto u=right*width,v=up*width,t=offset(d,u,v,x,x*.39);
            const double area=coverage(p,t,u,v,11.,-1.);
            if(!(area>=0.&&area<=1.))return 3;
            double small=0.;
            for(double s:{-.25,.25})for(double j:{-.25,.25})
                small+=.25*coverage(p,offset(t,u,v,s,j),u*.5,v*.5,11.,-1.);
            worst=std::max(worst,std::abs(area-direct(p,t,u,v,11.)));
            split=std::max(split,std::abs(area-small));
            cases++;
        }
    }
    std::printf("%d projections, direct error %.9g, subdivision error %.9g\n",cases,worst,split);
    return worst>.0012||split>1.e-8;
}
