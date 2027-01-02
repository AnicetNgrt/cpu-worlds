// Build with game.build.SCENE from game/scene plus -DPART_ALL -O1,
// -ffunction-sections -fdata-sections -Wl,--gc-sections. Run with
// the same game data and resolved environment as the drawing worker.
// Compare the scalar support of each real seed to the packet surface at
// that same geocentric address. Cover an island and two mainland beds.
#define PERI_ROOTS_ONLY 1
#include "core.h"
#include "terrain.hpp"
#include "habitat-window.hpp"
#include "aurelia.hpp"
#include "iris.hpp"
#include "ring-path.hpp"
#include "bounds.hpp"
#include "garden.hpp"
#include <cassert>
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
    struct Plot {int face,x,y;};
    const Plot ground[]={{4,-135032,-309353},{3,-74147,-74021},{1,45400,372585}};
    constexpr double side=16.;
    const double R=geo::planets[0][0]*1.e6;
    size_t islands=0,mainland=0;
    for(const auto& at:ground){
        const int axis=at.face>>1,a=(axis+1)%3,b=(axis+2)%3;
        double centre[3]={};centre[a]=(at.x+.5)*side;centre[b]=(at.y+.5)*side;
        centre[axis]=(at.face&1?-1.:1.)*std::sqrt(R*R-centre[a]*centre[a]-centre[b]*centre[b]);
        geo::Frame eye{};
        eye.atSite(0,centre[0]*1.e-6,centre[1]*1.e-6,centre[2]*1.e-6);
        eye.altitude=eye.level;eye.eye=eye.r+eye.level;eye.clearance=0.f;
        size_t rows=0;
        double worst=0.;
        V p(0.f);
        double h[16]{};
        int count=0;
        auto measure=[&](){
            const auto bed=geo::planetSurface<true,0>(eye,p,F(17.f),F(0.f));
            for(int i=0;i<count;++i){
                const double err=std::abs(double(eye.level)+bed.raw.v[i]-h[i]);
                assert(std::isfinite(err));
                worst=std::max(worst,err);
                ++rows;
            }
            count=0;
        };
        for(int layer=5;layer>=0;--layer){
            const double step=Source::sowCell(layer);
            auto lower=[&](int dim){return int(std::floor((centre[dim]-.5*side)/step))-3;};
            auto upper=[&](int dim){return int(std::floor((centre[dim]+.5*side)/step))+3;};
            for(int j=lower(b);j<=upper(b);++j)
                Source::SeedShell::visit<false>(axis,a,b,centre[axis],R,step,lower(a),upper(a),1,j,layer,0,
                    [&](const int*,const double* d,Source::Dice,float){
                        if(std::abs(d[a]*R-centre[a])>.5*side||std::abs(d[b]*R-centre[b])>.5*side)return;
                        geo::Frame site{};
                        site.atSite(0,d[0],d[1],d[2]);
                        if(site.islandShare>0.f)++islands;
                        else ++mainland;
                        h[count]=site.scalarHeight*1.e6;
                        p.x.v[count]=float(d[0]*R-centre[0]);
                        p.y.v[count]=float(d[1]*R-centre[1]);
                        p.z.v[count]=float(d[2]*R-centre[2]);
                        if(++count==16)measure();
                    });
        }
        if(count)measure();
        std::printf("face %d, %zu sites, max %.6f m\n",at.face,rows,worst);
        // Packet datum and term accumulation use single precision.
        // Old scalar sites stood up to 61 mm away from their surface.
        assert(rows>0&&worst<.002);
    }
    assert(islands>0&&mainland>0);
}
