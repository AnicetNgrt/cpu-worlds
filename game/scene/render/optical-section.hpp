#pragma once
#include "beam-hull.hpp"
#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace peri::footprint {

// A partition in the two coordinates of a beam. A cut is an oriented
// half plane on the *original* beam, not a probability on the part left
// by previous cuts. For a silhouette described by a normal and its
// integral, invert the projected square's area to locate its edge.
struct BeamCut {
    double u,v,bias;
    using Point=Aperture::Point;
    double at(Point p)const{return bias+u*p.u+v*p.v;}
    BeamCut complement()const{return {-u,-v,-bias};}
    static BeamCut edge(double x,double y,double area){
        if(!(area>0.))return {0.,0.,-1.};
        if(area>=1.)return {0.,0.,1.};
        const double a=std::max(std::abs(x),std::abs(y));
        const double b=std::min(std::abs(x),std::abs(y));
        if(!(a>0.)||!std::isfinite(a))return {1.,0.,area-.5};
        x/=a;y/=a;
        const double k=b/a,p=std::min(area,1.-area);
        const double d=2.*p<k?.5*(1.+k)-std::sqrt(2.*k*p):.5-p;
        return {x,y,area<.5?-d:d};
    }
};

// The children of an angular cell can be arbitrary convex regions,
// including the intersection of several projections. Depth operations
// refine those regions before they see any parent values. A spatial
// average can therefore never illuminate a surface through its own
// shadow, or hide a gap with another copy of the same pane of glass.
template<class Value> class OpticalSection {
    using Point=BeamCut::Point;
    using Polygon=std::vector<Point>;
    struct Cell {Polygon boundary;Value value;};
    std::vector<Cell> cells;
    std::vector<Cell> next;
    static double area(const Polygon& r){
        double q=0.;
        for(size_t i=2;i<r.size();i++){
            const auto a=r[0],b=r[i-1],c=r[i];
            q+=(b.u-a.u)*(c.v-a.v)-(b.v-a.v)*(c.u-a.u);
        }
        return .5*q;
    }
    template<class Change> void divide(Cell& cell,BeamCut plane,Change& change){
        auto& p=cell.boundary;
        bool inside=false,outside=false;
        for(auto t:p){
            const auto d=plane.at(t);
            inside|=d>0.;outside|=d<0.;
        }
        if(!inside||!outside){
            if(!outside)cell.value=change(cell.value);
            next.push_back(std::move(cell));
            return;
        }
        Polygon upper,lower;
        Point a=p.back();double da=plane.at(a);
        for(auto b:p){
            const double db=plane.at(b);
            if((da<0.&&db>0.)||(da>0.&&db<0.)){
                const double t=da/(da-db);
                const Point h{a.u+t*(b.u-a.u),a.v+t*(b.v-a.v)};
                upper.push_back(h);lower.push_back(h);
            }
            if(db>=0.)upper.push_back(b);
            if(db<=0.)lower.push_back(b);
            a=b;da=db;
        }
        if(area(upper)>0.)next.push_back({std::move(upper),change(cell.value)});
        if(area(lower)>0.)next.push_back({std::move(lower),std::move(cell.value)});
    }
public:
    explicit OpticalSection(Value initial){
        alignas(64) static constexpr Point square[]={{-.5,-.5},{.5,-.5},{.5,.5},{-.5,.5}};
        cells.push_back({Polygon(square,square+4),std::move(initial)});
    }
    // A transform applies only to terminal paths. There is deliberately
    // no transform receiving a reduced colour or a count of child cells.
    template<class Change> void apply(BeamCut plane,Change change){
        next.clear();
        for(auto& c:cells)divide(c,plane,change);
        cells.swap(next);
    }
    template<class Change> void apply(Change change){
        for(auto& c:cells)c.value=change(c.value);
    }
    void through(BeamCut plane,const Value& part){
        apply(plane,[&](const Value& a){return a.over(part);});
    }
    template<class Weight> auto measure(Weight weight)const{
        auto q=integrate(cells.front().value,weight(cells.front().boundary));
        for(size_t i=1;i<cells.size();i++)q=q+integrate(cells[i].value,weight(cells[i].boundary));
        return q;
    }
    auto measure()const{return measure(area);}
    auto measure(const Aperture& beam)const{
        return measure([&](const Polygon& r){
            double q=0.;
            for(size_t i=2;i<r.size();i++)q+=beam.angle(r[0],r[i-1],r[i]);
            return q;
        });
    }
    // Only the terminal operator receives the physical path. Its return
    // can depend nonlinearly on depth, the medium or incident radiance.
    // In particular a path may open a second angular tree.
    template<class Visit> void each(Visit visit)const{
        for(const auto& part:cells){
            const double a=area(part.boundary);
            if(a>0.)visit(part.value,a);
        }
    }
    std::size_t leaves()const{return cells.size();}
};
}
