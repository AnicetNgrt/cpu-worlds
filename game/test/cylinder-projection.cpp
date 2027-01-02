#include "../scene/render/cylinder-projection.hpp"
#include <cassert>
#include <cstdio>
using Lens=peri::footprint::CylinderProjection;
static void check(Lens h,double width,double phase){
    assert(h.valid);
    const auto want=h.clipped(-.5,-.5,.5,.5);
    assert(want.area>0.);
    double nx=0.,ny=0.,total=0.;
    const int m=int(1.+.5/width);
    for(int y=-m;y<=m;++y)for(int x=-m;x<=m;++x){
        const double a=(x+phase-.5)*width,b=(y-.5-phase)*width;
        const auto q=h.clipped(a,b,a+width,b+width);
        assert(q.area>=0.&&q.area<=width*width+1.e-12);
        if(q.area>1.e-12){
            const auto peak=q.first*(1./q.area);
            assert(peak.x>=a-1.e-7&&peak.x<=a+width+1.e-7);
            assert(peak.y>=b-1.e-7&&peak.y<=b+width+1.e-7);
            assert(h.inside(peak.x,peak.y));
        }
        total+=q.area;nx+=q.first.x;ny+=q.first.y;
    }
    assert(std::abs(total-want.area)<1.e-11*(1.+want.area));
    assert(std::abs(nx-want.first.x)<1.e-11&&std::abs(ny-want.first.y)<1.e-11);
}
int main(){
    size_t probes=0;
    for(double taper:{0.,.54,-.54,-1.,1.})for(double angle:{0.,.77,1.33}){
        const double sn=std::sin(angle),cs=std::cos(angle);
        for(double tilt:{0.,.3,.77,1.}){
            const double across=std::sqrt(1.-tilt*tilt);
            for(double offset:{0.,.23}){
                const Lens shot({.23*offset,-offset,10.},
                   {.32*cs*tilt,.32*sn*tilt,-.32*across},
                   {2.*cs*across,2.*sn*across,2.*tilt},
                   {-.32*sn,.32*cs,0.},taper);
                for(double phase:{.0,.07,.45,.83})for(double width:{.04,.125,.4}){
                    check(shot,width,phase);++probes;
                }
            }
        }
    }
    // A circular end seen head-on and an elliptic, sheared, mirrored end.
    for(const double factor:{1.,-1.})for(const double shear:{0.,.25}){
        const Lens shot({0.,0.,8.},{.24*factor,0.,0.},{0.,0.,1.},{shear,.45,0.});
        assert(std::abs(shot.clipped(-1.,-1.,1.,1.).area-std::acos(-1.)*.24*.45/49.)<1.e-13);
    }
    const Lens behind({0.,0.,-8.},{.24,0.,0.},{0.,0.,1.},{0.,.45,0.});
    assert(!behind.valid);
    std::printf("%zu detector-area, centroid and source tests plus cap and clipping controls passed\n",probes);
}
