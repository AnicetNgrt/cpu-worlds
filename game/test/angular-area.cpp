#include "../scene/render/aperture-cone.hpp"
#include "../scene/render/angular-area.hpp"
#include <cassert>
#include <initializer_list>
#include <cstdio>

int main(){
    using namespace peri;
    using namespace footprint;
    int cells=0,probes=0;
    for(double aperture:{.00000055,.00055,.055,.55,1.1}){
        const Lens lens(1920,1080,aperture);
        for(int y:{0,83,360,540,838,1079})for(int x:{0,10,483,1024,1800,1919}){
            const auto beam=lens.pixel(x,y);
            const auto all=beam.resolve([](double,double){return 1.;},5);
            assert(std::abs(all.area/beam.area()-1)<5.e-15&&all.total==all.area);
            using Light=Layer<double,double>;
            auto compose=[&](double u,double v){
                const bool open=u>beam.x+.6*beam.width;
                Light leaf=open?Light{0.,1.}:Light{.5,0.};
                Light illumination={open?(v>beam.y+.31*beam.height?.8:.2):0.,0.};
                return leaf.over(illumination);
            };
            const auto a=beam.resolve(compose,4);
            const auto b=sum(beam.child(0).resolve(compose,3),beam.child(1).resolve(compose,3),
                             beam.child(2).resolve(compose,3),beam.child(3).resolve(compose,3));
            assert(a.value().clear==0&&a.total.power==b.total.power&&a.area==b.area);
            assert(a.value().power>.52&&a.value().power<.57);
            ++cells;
            Camera c{}; c.w=lens.w;c.h=lens.h;c.tanHalf=aperture;
            c.right={1,0,0};c.up={0,1,0};c.forward={0,0,1};
            const auto u=beam.x+.5*beam.width,v=beam.y+.5*beam.height;
            const auto d=norm(V(float(u),float(v),1.f));
            const Cone cone(c,d,F(lens.step)*d.z);
            assert(std::abs(cone.area().v[0]/beam.area()-1.)<2.e-6);
            const auto r=dot(d,cone.right),t=dot(d,cone.up);
            assert(std::abs(r.v[0])+std::abs(t.v[0])<0.000001*lens.step);
            assert(std::abs(cone.span(V(0,0,1)).v[0]-std::abs(cone.right.z.v[0])-
                            std::abs(cone.up.z.v[0]))<0.000001*lens.step);
            probes+=1024;
        }
    }
    const double area=Region{-1,-1,2,2}.area();
    assert(std::abs(6*area-4*std::acos(-1.))<1.e-14);
    std::printf("Angular integration passed on %d detectors, %d children.\n",cells,probes);
}
