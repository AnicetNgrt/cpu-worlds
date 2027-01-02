// Standalone C++17. Check the generating solid through unrelated
// measurement apertures and after material-only edits.
#include "../scene/render/stone-form.hpp"
#include "../scene/render/beam-hull.hpp"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>

int main(){
    using namespace peri;
    using footprint::Aperture;
    using Hull=footprint::BeamHull<stones::planes>;
    double worst=0.;
    size_t tested=0;
    for(int id=0;id<64;++id)for(int k=0;k<32;++k){
        const float pigment=std::ldexp(float(2*k+1),-6);
        const float shape=stones::shapeDraw(pigment+float(id*4));
        assert(shape==pigment && stones::shapeDraw(pigment+2)==shape &&
               stones::shapeDraw(pigment+3)==shape);
        const float r=std::ldexp(.625f,(id%18)-8);
        const stones::Form parent{r,r*(.39f+.015f*k),shape,1.f};
        const double t=double(r)*(2.+2.*id);
        const double dx=(.25+.7*k/32)*r/t,dy=(.05-.33*k/32)*r/t;
        const double pitch=(.25+3.75*(id%7)/6)*r/t;
        auto measure=[&](double x,double y,double p){
            Hull hull;
            parent.faces([&](Vec n,float h){
                assert(h>0.f && std::isfinite(h));
                hull.put(n.x*x+n.y*y-n.z,n.x*p,n.y*p,h-t*n.z);
            });
            assert(hull.count==stones::planes);
            const Aperture prism{x,y,p};
            double area=0.;
            hull.visit(prism,{0.,0.,0.,0.},[&](unsigned i,auto a,double length){
                assert(i<stones::planes && length>0. && a.area>0.);
                area+=a.area;
            });
            assert(area>=0. && area<=prism.area()*(1.+1.e-10));
            return area;
        };
        double whole=measure(dx,dy,pitch),split=0;
        for(int i:{-1,1})for(int j:{-1,1})split+=measure(dx+i*pitch*.25,dy+j*pitch*.25,pitch*.5);
        worst=std::max(worst,std::abs(whole-split)/Aperture{dx,dy,pitch}.area());
        if(whole>0.)++tested;
    }
    assert(tested>1000&&worst<1.e-11);
    std::printf("%zu intersected. Maximum child residual %.3g\n",tested,worst);
}
