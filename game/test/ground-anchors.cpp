// Build with game.build.SCENE from game/scene plus -DPART_ALL -O1,
// -ffunction-sections -fdata-sections -Wl,--gc-sections. Run with
// the same game data and resolved environment as the drawing worker.
// All rooting inputs read by fallen leaves and clasts must survive the site-only path.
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

// The native unit fixture runs a wilderness patch without the optional
// city dynamic library. Full-frame tests keep the published city index.
namespace civcity {
bool ready(){return false;}
bool placeAt(int,int&,double(&)[3],double&){return false;}
}
int main(){
    using namespace peri;
    using Source=geo::Garden;
    int matched=0;
    const auto check=[&](double x,double y,double z){
        const double r=std::sqrt(x*x+y*y+z*z);
        x/=r;y/=r;z/=r;
        geo::Frame f,c;
        f.init(0,x,y,z);c.atSite(0,x,y,z);
        assert(f.scalarHeight==c.scalarHeight&&f.riverWet==c.riverWet&&f.riverJet==c.riverJet&&f.riverCover==c.riverCover);
        assert(f.layers[10].origin==c.layers[10].origin);
        assert(!std::memcmp(&f.riverSlope,&c.riverSlope,sizeof(f.riverSlope)));
        assert(!std::memcmp(&f.up,&c.up,sizeof(f.up)));
        const auto lhs=geo::alluvial::support(f,13),rhs=geo::alluvial::support(c,13);
        assert(!std::memcmp(&lhs,&rhs,sizeof(lhs)));
        assert(Source::clastDepth(f)==Source::clastDepth(c));
        assert(Source::detritusAt(f,0.f,0.f)==Source::detritusAt(c,0.f,0.f));
        ++matched;
    };
    for(int i=0;i<8192;i++){
        const double y=1.-(2.*i+1.)/8192.,r=std::sqrt(1.-y*y),t=2.399963229728653*i;
        check(r*std::cos(t),y,r*std::sin(t));
    }
    // Neighbouring anchors under a moving eye, from centimetres to hectares.
    constexpr double centres[][3]={
        {-2.1623074858505547,-4.953471601795496,8.42281003833211},
        {-8.003472931065435,.7272234102055233,5.967216779032057},
        {-1.1853840286109651,-9.866395317586257,-1.187118034324996},
        {-7.69576953802945,.7530398613306842,6.355431477036089}};
    for(const auto& v:centres)for(int i=0;i<2048;i++){
        const double r=1.e-8*(1u<<(unsigned(i)%15)),a=2.399963229728653*i;
        check(v[0]+r*std::cos(a),v[1]+r*std::sin(a),v[2]+r*std::cos(2.*a));
    }
    std::printf("ground anchor positions and clast colours equal %d\n",matched);
}
