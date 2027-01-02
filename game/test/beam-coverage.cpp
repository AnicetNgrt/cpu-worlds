// Build as a standalone C++17 program. No render configuration or assets.
#include "../scene/render/beam-hull.hpp"
#include "../scene/render/world-integral.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <limits>
#include <optional>

using namespace peri::footprint;
using Hull=BeamHull<16>;
using Sample=Cluster<double,double>;
using Response=Sample::Response;

// The same box in every crop. The front cap is at unit distance,
// the rear is out of the way. A linear depth cut can bisect the beam.
static double face(Aperture lens,double x,double y,double r,double cut=0.,bool twice=false){
    Hull h{};
    h.put(-1,0,0,-1);
    h.put(1,0,0,2);
    h.put(lens.x,lens.pitch,0,x+r);
    h.put(-lens.x,-lens.pitch,0,-x+r);
    h.put(lens.y,0,lens.pitch,y+r);
    h.put(-lens.y,0,-lens.pitch,-y+r);
    if(twice)h.put(-1,0,0,-1);
    double sum=0.;
    h.visit(lens,{cut,0.,0.,0.},[&](unsigned,auto s,double z){
        assert(std::abs(s.u)<=.50000001&&std::abs(s.v)<=.50000001&&z>=1.-1.e-9&&z<=2.00001);
        sum+=s.area;
    });
    return sum;
}

// A fresh leaf needs only a response on its own support. Transparent,
// absorbing, emissive and opaque sources all use the same path.
struct Scene {
    Response detail[16]{};
    int calls=0;
    std::optional<Sample> cache[5];
    int children(int i)const{return i<5?4:0;}
    int child(int i,int slot)const{return i*4+1+slot;}
    Sample trace(int i){
        ++calls;
        int n=i-5;
        const double x=n%4,y=n/4;
        return Sample::leaf({x,y,x+1,y+1,1.,2.},detail[n],1.+n);
    }
    const Sample* lookup(int i)const{return cache[i]?&*cache[i]:nullptr;}
    void publish(int i,Sample c){cache[i]=c;}
};

struct Spectrum {
    double r,g,b;
    constexpr Spectrum operator*(Spectrum s)const{return {r*s.r,g*s.g,b*s.b};}
    constexpr Spectrum operator*(double w)const{return {r*w,g*w,b*w};}
    constexpr Spectrum operator+(Spectrum s)const{return {r+s.r,g+s.g,b+s.b};}
};

int main(){
    const Aperture a{0.,0.,1.};
    assert(std::abs(face(a,0.,0.,.5)-a.area())<1.e-14);
    assert(std::abs(face(a,0.,0.,.5,0.,true)-a.area())<1.e-14);
    assert(face(a,0.,0.,.5,1.001)==0.);
    double worst=0.;
    for(int k=0;k<2000;++k){
        // Translate a box across arbitrary detector boundaries and
        // change its size through 25 doublings. Revisit the same
        // solid angle using 4 independent child detector rays.
        const double r=std::exp2(-26.+25.*k/1999.);
        const double x=.53*std::sin(17.*k),y=.51*std::cos(.55*k);
        double total=face(a,x,y,r),from=0.;
        for(int i=0;i<4;i++)from+=face({(i&1)?.25:-.25,(i&2)?.25:-.25,.5},x,y,r);
        worst=std::fmax(worst,std::abs(total-from));
        assert(total>=0.&&total<=a.area()+1.e-13);
        assert(total>0.||(std::abs(x)>=.5||std::abs(y)>=.5));
    }
    assert(worst<2.e-13);
    // Extremely narrow fields retain relative precision off the axis.
    Aperture tiny{.47,-.82,1.e-10};
    assert(std::abs(face(tiny,0,0,1)/tiny.area()-1)<1.e-12);
    Scene s{};
    for(auto& q:s.detail)q={0.,1.};
    auto base=resolve(0,s);
    assert(s.calls==16&&base.value().clear==1.);
    assert(base.bounds.overlaps({3.9,3.8,4.1,4.3,1.5,2.}));
    assert(!base.bounds.overlaps({3.9,3.8,4.1,4.3,2.1,3.}));
    assert(resolve(0,s).value().power==0.&&s.calls==16);
    const Response glow{3.,1.},fog{.1,.4},object{5.,0.};
    s.detail[13]=fog.over(glow.over(object));
    s.cache[0].reset();
    s.cache[4].reset();
    auto found=resolve(0,s);
    assert(s.calls==20&&std::abs(found.measure.total.power-14.*3.3)<1.e-12);
    // Complementary occluders yield no gap. Averaging the two
    // transparencies before compositing would falsely transmit 25%.
    const Response c{0.,1.},b{0.,0.};
    auto lane=Sample::leaf(base.bounds,b.over(c),1.)+Sample::leaf(base.bounds,c.over(b),1.);
    assert(lane.value().clear==0.);
    using Light=Layer<Spectrum,double,Spectrum>;
    const Light pane{{1.,2.,3.},{.125,.25,.5}},mist{{0.,1.,0.},{.5,.5,.5}};
    auto response=pane.over(mist).apply({16.,16.,16.});
    assert(response.r==2.&&response.g==4.25&&response.b==7.);
    WorldIntegral<Sample,4> tree;
    for(int y=0;y<16;y++)for(int x=0;x<16;x++)
        assert(tree.put(x-8,y-8,Sample::leaf({double(x),double(y),x+1.,y+1.,0.,4.},c,1.)));
    for(auto light:{glow,object,fog,c}){
        assert(tree.put(-5,7,Sample::leaf({3.,15.,4.,16.,1.,2.},light,1.)));
        for(int k=0;k<=4;k++){
            const auto* node=tree.at(-5,7,k);const auto& sum=node->sum.measure;
            assert(node->complete&&sum.area==double(1u<<(2*k))&&sum.total.power==light.power);
            assert(std::abs(sum.total.clear-(sum.area-1.+light.clear))<1.e-12);
        }
    }
    assert(tree.erase(-5,7));
    for(int k=1;k<=4;k++)assert(!tree.at(-5,7,k)->complete);
    std::printf("2000 projections, maximum solid angle residual %.3g. Five source levels passed.\n",worst);
}
