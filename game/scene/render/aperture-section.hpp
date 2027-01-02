#pragma once
#include <algorithm>
#include <cstddef>

// Integral of a piecewise constant source in cell units. Clear space
// stays clear outside the supplied bounds, even for an aperture which
// encloses the entire object. Cell edges are at integer coordinates.
namespace peri::footprint {
template<unsigned N> class Section {
    static_assert(N>0);
    // Prefix sums at vertices. Keep the low bits when subtracting two
    // nearly full prefixes to read a small or mostly transparent cell.
    double mass[N+1][N+1]{};
    struct Edge {
        unsigned i;
        double t;
        explicit Edge(double x):i(std::min(N-1,unsigned(x))),t(x-i){}
        double at(const double* row)const{
            return row[i]+t*(row[i+1]-row[i]);
        }
    };
public:
    template<class Source> void build(Source leaf){
        for(unsigned j=0;j<N;j++){
            double sum=0.;
            for(unsigned i=0;i<N;i++){
                sum+=leaf(i,j);
                mass[j+1][i+1]=mass[j][i+1]+sum;
            }
        }
    }
    double sum()const{return mass[N][N];}
    double area(double x0,double y0,double x1,double y1)const{
        x0=std::max(0.,x0);y0=std::max(0.,y0);
        x1=std::min(double(N),x1);y1=std::min(double(N),y1);
        if(!(x1>x0&&y1>y0))return 0.;
        if(x0==0.&&y0==0.&&x1==N&&y1==N)return sum();
        const Edge a(x0),b(x1);
        auto strip=[&](Edge y){
            const auto* l=mass[y.i];
            const auto* h=mass[y.i+1];
            double base=b.at(l)-a.at(l);
            return base+y.t*((b.at(h)-a.at(h))-base);
        };
        return strip(Edge(y1))-strip(Edge(y0));
    }
    double mean(double x,double y,double width,double height)const{
        if(!(width>0.&&height>0.))return 0.;
        return area(x-.5*width,y-.5*height,x+.5*width,y+.5*height)/(width*height);
    }
};
}
