#include "ribbon-area.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <random>

int main(){
    using R=peri::footprint::Ribbon;
    using Point=R::Point;
    std::mt19937_64 dice(67);
    auto next=[&](){return double(dice()>>11)*0x1p-53;};
    double maxError=0.;
    auto same=[&](double a,double b){
        const double err=std::abs(a-b)/(1.+std::abs(a)+std::abs(b));
        maxError=std::max(err,maxError);
        assert(err<1.e-10);
    };
    for(int i=0;i<50000;i++){
        const Point a{next()*32.,next()*40.},b{next()*32.,next()*40.};
        double w=next()*4.,v=i%2?next()*6.:0.,u=next()*4.,z=next()*2.;
        if(i%11==0)u=0.;
        const R src(a,b,w,v,u,z);
        const auto bound=src.bounds();
        auto q=src.measure(bound);
        const double length=std::hypot(a.x-b.x,a.y-b.y);
        same(q.inside.area(),length*(w+v));
        same(q.inside.apply(1.,0.),length*(2.*w+v)/3.);
        same(q.fringe.area(),length*.5*(u+z));
        const double x=bound.x0+(bound.x1-bound.x0)*next(),y=bound.y0+(bound.y1-bound.y0)*next();
        const auto nw=src.measure({bound.x0,bound.y0,x,y}),ne=src.measure({x,bound.y0,bound.x1,y});
        const auto sw=src.measure({bound.x0,y,x,bound.y1}),se=src.measure({x,y,bound.x1,bound.y1});
        auto f=nw.inside+ne.inside+sw.inside+se.inside;
        auto g=nw.fringe+ne.fringe+sw.fringe+se.fringe;
        same(q.inside.a,f.a);same(q.inside.b,f.b);same(q.fringe.a,g.a);same(q.fringe.b,g.b);
        const auto reverse=R(b,a,v,w,z,u).measure({x,y,bound.x1,bound.y1});
        same(reverse.inside.b,se.inside.a);same(reverse.fringe.b,se.fringe.a);
        same(reverse.inside.a,se.inside.b);same(reverse.fringe.a,se.fringe.b);
        assert(se.inside.area()+se.fringe.area()<=(bound.x1-x)*(bound.y1-y)+1.e-10);
    }
    const R::Bounds cell{0,0,1,1};
    same(R({0,.25},{1,.25},.00005,.00005).measure(cell).inside.area(),.0001);
    same(R({0,0},{1,0},0,0,.5,.5).measure(cell).fringe.area(),.25);
    same(R({0,0},{1,0},1,1).measure(cell).inside.area(),1.);
    same(R({1,1},{1,1},2,2).measure(cell).inside.area(),0.);
    std::printf("50000 clipped strips, worst error %.3g\n",maxError);
}
