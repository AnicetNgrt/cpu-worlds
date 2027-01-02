// Build with game.build.SCENE from game/scene plus -DPART_ALL -O1,
// -ffunction-sections -fdata-sections -Wl,--gc-sections. Run with
// the same game data and resolved environment as the drawing worker.
// Compare every island in the game to its own finest relief, on both sides of each transfer.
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
    using namespace isles;
    double water=0,land=0,exact=0,splitError=0,admitted=0;
    int bad=0,empty=0;unsigned long long bytes=0;
    double worstRiver=0,river=0,distributed=0;
    unsigned long long reachCount=0;
    double landLift=0,belowLift=0,above=0,below=0,deepest=0;
    auto start=std::chrono::steady_clock::now();
#pragma omp parallel for schedule(dynamic) reduction(+:water,land,admitted,bytes,bad,empty,above,below,river,distributed,reachCount) reduction(max:worstRiver,splitError,exact,landLift,belowLift,deepest)
    for(size_t id=0;id<all.size();id++){
        auto& s=all[id];
        const auto& g=isles::drainage(s);
        if(g.n){
            const auto bed=isles::survey(s);
            for(auto& c:bed.basin){
                if(c.sea||c.to<0)continue;
                double z=bed.at[&c-bed.basin.data()].z;
                if(z<0.){
                    belowLift=std::max(belowLift,c.stage-z);
                    below+=c.water>.0006;
                }else{landLift=std::max(landLift,c.stage-z);above+=c.water>.0006;}
            }
        }
        Ground soil{};soil.w=F(1);Reach r{};
        const int W=Soundings::side;
        const double step=Soundings::pitch(s);
        measure(s,g,F(0),F(0),F(step*W),soil,r);
        const auto& table=static_cast<const Soundings*>(s.drains->sheet.get())->table;
        bytes+=table.bytes();
        const auto whole=table.sum(0,0,W,W);
        double seen=0.;
        for(auto& segment:g.segments){
            double len=std::hypot(double(segment.dx),double(segment.dy));
            seen+=len*(double(segment.a.half)+segment.b.half);
        }
        river+=seen;reachCount+=g.segments.size();
        double v=whole[12]*step*step;
        distributed+=v;
        if(std::abs(seen-v)>1.e-7*(1.+seen))bad++;
        worstRiver=std::max(worstRiver,std::abs(v-seen)/(1.+seen));
        if(whole[0]<.000001)empty++;
        water+=whole[6];land+=whole[0];
        for(int i=0;i<24;i++){
            // World-space boxes include chart boundaries and subcell edges.
            const double x=part(s.seed,41+i)*W,y=part(s.seed,71+i)*W;
            const double h=std::ldexp(.625,(i%7));
            const auto a=table.sum(x-h,y-h,x+h,y+h),b=table.sum(x-h,y-h,x,y),c=table.sum(x,y-h,x+h,y);
            const auto d=table.sum(x-h,y,x,y+h),e=table.sum(x,y,x+h,y+h);
            for(size_t k=0;k<a.size();k++){
                const double err=std::abs(a[k]-((b[k]+c[k])+(d[k]+e[k])));
                splitError=std::max(splitError,err);
                if(!std::isfinite(err)||err>1.e-7*(1.+std::abs(a[k])))bad++;
            }
            soil={};soil.w=F(1);r={};
            measure(s,g,F((x-.5*W)*step),F((y-.5*W)*step),F(2*h*step),soil,r);
            const auto& f=soil.far;
            if(f.coarse.v[0]<.1f)continue;
            admitted++;
            auto sane=[](F x){return std::isfinite(x.v[0])&&x.v[0]>=-.0001&&x.v[0]<1.0001;};
            if(!sane(f.first)||!sane(f.wet)||!sane(f.land)||!sane(r.wet)||!sane(r.cover)||
               !std::isfinite(soil.h.v[0]+f.depth.v[0]+f.shallow.v[0]+f.deep.v[0]))bad++;
            const double z1=1./(1.+f.shallow.v[0]*.125),z2=1./(1.+f.deep.v[0]*.125),k=f.first.v[0];
            const double p=a[6];
            if(p>.01&&p>1.e-4*(4.*h*h)){
                for(int m=1;m<=3;++m){
                    const double error=std::abs(k*std::pow(z1,m)+(1.-k)*std::pow(z2,m)-a[7+m]/p);
                    exact=std::max(exact,error);
                    if(error>.003)bad++;
                }
                deepest=std::max(deepest,double(f.deep.v[0]));
            }
        }
    }
    printf("charts=%zu empty=%i land=%.6f wet=%.6f measured=%.0f errors=%d split=%.3g quadrature=%.6g deepest=%.2f lift_rock=%.5f lift_underwater=%.5f runoff_points=%.0f/%.0f chart_bytes=%llu wall=%.2f\n",all.size(),empty,land,water,admitted,bad,splitError,exact,deepest,landLift,belowLift,above,below,bytes,std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count());
    printf("reaches=%llu dry-bed-strip=%.9f wetted=%.9f lost=%.8f worst weighted=%.8f\n",reachCount,river,distributed,1.-distributed/river,worstRiver);
    return bad?1:0;
}
