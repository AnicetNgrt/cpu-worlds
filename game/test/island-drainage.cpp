// Build with game.build.SCENE from game/scene plus -DPART_ALL -O1,
// -ffunction-sections -fdata-sections -Wl,--gc-sections. Run with
// the same game data and resolved environment as the drawing worker.
// Inventory at the actual addresses of all roots before screen projection.
#define PERI_ROOTS_ONLY 1
#include "core.h"
#include "terrain.hpp"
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
    using namespace peri::geo;
    auto& all=isles::chart().all;assert(!all.empty());
    unsigned long long segments=0,bytes=0,starts=0,sinks=0,total=0,routed=0,cycles=0;
    int high=0,dry=0,exits=0,synthetic=0,blank=0;
    double water=0,rain=0,peak=0,floor=0;
    double seconds=0;
#pragma omp parallel for schedule(dynamic) reduction(+:segments,bytes,starts,sinks,total,routed,cycles,high,dry,exits,synthetic,blank,water,rain,seconds) reduction(max:peak,floor)
    for(size_t id=0;id<all.size();id++){
        auto& s=all[id];
        if(!(s.H>0.f&&s.core>0.f))continue;
        high++;if(!s.grown)synthetic++;
        auto t=std::chrono::steady_clock::now();
        auto g=isles::survey(s);
        int owned=0,land=0,flow=0;
        if(g.order.empty())blank++;
        for(int i:g.order){
            auto& c=g.basin[i];
            assert(std::isfinite(c.stage)&&std::isfinite(c.water)&&c.water>=0);
            if(c.sea){if(c.water>0)owned++;continue;}
            if(c.to<0){starts++;continue;}
            auto& out=g.basin[c.to];land++;
            if(!(c.stage>out.stage&&c.water<=out.water+1.e-10&&c.spill>out.spill))cycles++;
            peak=std::max(peak,c.water);floor=std::max(floor,double(c.stage-g.at[i].z));
            if(c.water>.001)flow++;
        }
        runoff::Channels local;isles::route(s,g,local);
        for(auto& p:local.segments)if(p.a.z<=p.b.z || !std::isfinite(p.a.speed+p.b.speed)||p.a.half<0||p.b.half<0)cycles++;
        bytes+=local.segments.size()*sizeof(runoff::Segment)+4*(local.index.size()+local.start.size()+local.first.size()+local.near.size());
        segments+=local.segments.size();sinks+=owned;
        rain+=g.rain;water+=g.outflow+g.recharge;total+=land;routed+=flow;
        assert(std::abs(g.rain-g.outflow-g.recharge)<(1.e-10+g.rain*1.e-10));
        if(!local.n)dry++;else if(!s.grown)exits++;
        const double elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-t).count();seconds+=elapsed;
    }
    printf("all %zu high %d dry %d no route %d retained %d rivers %d. wet cells %llu/%llu closed %llu sea contacts %llu segments %llu invalid %llu bytes %llu. input %.6f output %.6f peak %.4f lift %.4f %.2f sec\n",all.size(),high,dry,blank,synthetic,exits,routed,total,starts,sinks,segments,cycles,bytes,rain,water,peak,floor,seconds);
    return cycles>0||blank>0;
}
