// Build with game.build.SCENE from game/scene plus -DPART_ALL -O1,
// -ffunction-sections -fdata-sections -Wl,--gc-sections. Run with
// the same game data and resolved environment as the drawing worker.
// Verify measured angular plant transmission and solid angle reduction.
#include "core.h"
#include "terrain.hpp"
#include "habitat-window.hpp"
#include "aurelia.hpp"
#include "iris.hpp"
#include "ring-path.hpp"
#include "bounds.hpp"
#include "garden.hpp"
#include <cassert>
#include <chrono>
#include <cstdio>

int main(){
    using namespace peri;
    using namespace bladeMeasure;
    using Source=geo::Garden;
    const auto at=[](F x){return _mm512_cvtss_f32(x.v);};
    const auto& optics=directions();
    const auto& stand=runnerExposure();
    assert(std::abs(optics.dry.open[Directions::bins]-stand.open[0])<1.e-6f);
    assert(std::abs(optics.green.open[Directions::bins]-stand.open[Table::bins])<1.e-6f);
    for(float water:{0.f,.27f,1.f}){
        double sky=0.;
        constexpr int rays=2048;
        for(int i=0;i<rays;i++){
            const float mu=(i+.5f)/rays;
            const float open=at(optics.opening(mu,water));
            assert(open>=0.f&&open<=1.f);
            sky+=2.*mu*open/rays;
        }
        assert(std::abs(sky-at(optics.sky(water)))<1.e-4);
    }
    for(int k=0;k<=64;k++){
        const float q=k/64.f;
        const float optical=(RunnerTurn::leave+(RunnerTurn::last-RunnerTurn::leave)*q)*RunnerTurn::reach;
        constexpr int n=65536;
        double unresolved=0.;
        for(int i=0;i<n;++i)unresolved+=Source::FarBlades::turn(q,(i+.5f)/n)/n;
        assert(std::abs(unresolved-at(RunnerTurn::unresolved(optical)))<1.e-4);
    }
    // A perfectly upright leaf has zero area at zenith. Moving just
    // its tip must change both the inclined view and the sky integral.
    const auto grow=[](float h){
        return Directions([&](Census& q,float,float sideways){
            q.start(2.);
            const Vec white{1.f,1.f,1.f};
            if(h>0.f)q.emit(Vec{0.f,0.f,0.f},Vec{h*sideways,h,0.f},Vec{0.f,0.f,1.f},
                           .17,.17,white,white,1.);
            q.finish();
        });
    };
    const auto empty=grow(0.f),shorter=grow(.21f),tall=grow(.63f),again=grow(0.f);
    for(auto* plant:{&empty,&shorter,&tall,&again})assert(at(plant->vertical(.37f))==1.f);
    const auto oblique=[&](const Directions& p){return at(p.opening(.5f,.37f));};
    assert(oblique(empty)==1.f&&oblique(again)==1.f);
    assert(oblique(empty)>oblique(shorter)&&oblique(shorter)>oblique(tall));
    assert(std::abs(empty.green.sky-1.f)<1.e-6f&&empty.green.sky==again.green.sky);
    assert(empty.green.sky>shorter.green.sky&&shorter.green.sky>tall.green.sky);
    const Camera camera{};
    using Heads=Source::HeadCluster;
    const double limit=Source::plantReach(camera,5);
    assert(limit>Source::sowRange(5));
    const float most=Heads::population*(1.f+Heads::excess);
    for(int j=0;j<int(most);++j)assert(double(1.f+Heads::fade)*Heads::range(most,j)<=limit);
    std::printf("Measured grass and root turn passed. Sky %.5f, %.5f, %.5f. Head reach %.4f m.\n",
                empty.green.sky,shorter.green.sky,tall.green.sky,limit);
}
