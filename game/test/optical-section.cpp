#include "../scene/render/optical-section.hpp"
#include <cassert>
#include <cstdio>
#include <random>

using namespace peri::footprint;
using Ray=Layer<double,double>;

int main(){
    std::mt19937 rng(1735);
    std::uniform_real_distribution<double> a(0.,1.);
    size_t checks=0;
    for(int i=0;i<8192;i++){
        const double x=a(rng)-.5,y=a(rng)-.5,f=a(rng);
        const auto gate=BeamCut::edge(x,y,f);
        OpticalSection<Ray> aperture({0.,1.});
        aperture.through(gate,{1.,0.});
        assert(std::abs(aperture.measure().value().power-f)<1.e-12);
        // The hole is black. Its complement owns exactly the other rays.
        aperture.through(gate,{100.,0.});
        aperture.through(gate.complement(),{2.,0.});
        auto result=aperture.measure();
        assert(std::abs(result.area-1.)<1.e-12);
        assert(std::abs(result.value().power-(2.-f))<1.e-12);
        assert(std::abs(result.value().clear)<1.e-12);
        checks++;
    }
    const Aperture lens{-.84,.41,.018};
    OpticalSection<Ray> split({0.,1.});
    for(int i=0;i<80;i++){
        const double x=a(rng)-.5,y=a(rng)-.5,f=a(rng);
        split.through(BeamCut::edge(x,y,f),{.1,.9});
        // All pieces of the detector retain their measured solid angle
        // even after many intersections, including ones behind glass.
        const auto image=split.measure(lens);
        assert(std::abs(image.area/lens.area()-1.)<2.e-12);
        const auto path=image.value();
        assert(std::abs(path.apply(1.)-1.)<2.e-12);
        checks++;
    }
    assert(split.leaves()>1000);
    std::printf("%zu optical partitions checked, %zu terminal paths\n",checks,split.leaves());
}
