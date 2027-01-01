// Build with game.build.SCENE from game/scene plus -DPART_ALL -O1,
// -ffunction-sections -fdata-sections -Wl,--gc-sections. Run with
// the same game data and resolved environment as the drawing worker.
// Exercise the same emitter as planting, not a copied distribution.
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
    using Garden=geo::Garden;
    using Bed=Garden::GrassStand;
    Camera camera{};
    camera.w=1920;camera.h=1080;camera.tanHalf=.55f;
    const auto fullPitch=Garden::footLens(camera);
    camera.h*=2;
    assert(Garden::footLens(camera)*2.f==fullPitch);
    camera.tanHalf*=2.f;
    assert(Garden::footLens(camera)==fullPitch);
    assert(Garden::sowRange(3)==Garden::runnerRange);
    assert(Garden::coverBeside(3)==Garden::sowCell(3));
    assert(Garden::coverBeside(6)==Garden::stoneCell(0));
    using std::abs;
    auto sample=[](Census& q, Vec living, float water, bool thin=false){
        for(unsigned k=0;k<Bed::families;k++){
            q.start(Garden::sowCell(5));
            Bed::population(k,living,water,[&](bool tall,Vec a,Vec b,Vec side,float l,float r,Vec low,Vec high,float amount,auto...){
                if(!thin||tall)q.emit(a,b,side,l,r,low,high,amount);
            },1.f);
            q.finish();
        }
    };
    // An isolated leaf with a vanishing tip and a clear sibling.
    // The projected area is one. Integrating width times squared
    // amplitude gives one sixth for a black-to-white linear taper.
    Census taper;
    taper.emit(Vec{},Vec{0,1,0},Vec{1,0,0},1.,0.,Vec{},Vec{1,1,1},.5);
    assert(abs(taper.sum.area-1.)<1.e-10);
    assert(abs(taper.value().power.red-1./12.)<1.e-10);
    assert(abs(taper.value().clear-.5)<1.e-10);
    // The rear half is hidden by a nearer leaf over precisely the
    // left half of this support. Change the front pigment and remove
    // the front leaf without rebuilding a separate parent palette.
    auto plot=[](bool front,float red,bool back){
        Census q;
        q.start(2.);
        const auto strip=[&](float x,float y,float radius,Vec pigment){
            q.emit(Vec{x,y,-1},Vec{x,y,1},Vec{1,0,0},radius,radius,pigment,pigment,1.);
        };
        if(front)strip(-.5f,.5f,.5f,{red,0,0});
        if(back)strip(0.f,.1f,1.f,{0,1,0});
        q.finish();
        return q.value();
    };
    // Three sheets in a different submission order must have the
    // same light. A buried sheet cannot contribute through bedrock.
    auto translucent=[](bool first,bool obstruction){
        Census q;
        q.start(2.);
        auto strip=[&](float h,Vec pigment,double amount){
            q.emit(Vec{0,h,-1},Vec{0,h,1},Vec{1,0,0},1.,1.,pigment,pigment,amount);
        };
        if(first)strip(.3f,{1,0,0},.5);
        strip(.1f,{0,0,1},.25);
        strip(.2f,{0,1,0},.75);
        if(!first)strip(.3f,{1,0,0},.5);
        if(obstruction)strip(.15f,{0,0,0},1.);
        strip(-.1f,{1,1,1},1.);
        q.finish();
        return q;
    };
    auto p=translucent(true,false),r=translucent(false,false),s=translucent(true,true);
    auto a=p.value(),b=r.value(),c=s.value();
    assert(a.power.red==.5&&a.power.green==.375&&a.power.blue==.03125&&a.clear==.09375);
    assert(a.power.red==b.power.red&&a.power.green==b.power.green&&a.power.blue==b.power.blue&&a.clear==b.clear);
    assert(c.power.red==a.power.red&&c.power.green==a.power.green&&c.power.blue==0.&&c.clear==0.);
    for(const auto& q:p.plate.parents)assert(q.power.green==a.power.green&&q.clear==a.clear);
    auto mixed=plot(true,1.f,true);
    auto faded=plot(true,.5f,true);
    auto removed=plot(false,1.f,true);
    auto holes=plot(true,1.f,false);
    auto emptyBed=plot(false,1.f,false);
    assert(mixed.power.red==.5&&mixed.power.green==.5&&mixed.clear==0.);
    assert(faded.power.red==.125&&faded.power.green==.5);
    assert(removed.power.red==0.&&removed.power.green==1.);
    assert(holes.power.red==.5&&holes.clear==.5);
    assert(emptyBed.power.red==0.&&emptyBed.clear==1.);
    const auto start=std::chrono::steady_clock::now();
    const Table table([&](Census& q,float living,float water){sample(q,{living,living,living},water);});
    const auto seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
    double shortMass=0.,tallMass=0.;
    for(unsigned k=0;k<Bed::families;k++){
        const auto& m=Bed::model(k);
        shortMass+=m.shortArea;
        tallMass+=m.tallArea;
    }
    assert(shortMass>0.&&tallMass>0.);
    std::printf("table %.6f s, mean short %.6f tall %.6f square metres\n",seconds,shortMass/Bed::families,tallMass/Bed::families);
    const Vec tissue={.139f,.789f,.202f};
    double maxError=0.;
    for(int i=0;i<=2*Table::bins;i++){
        float water=float(i)/(2*Table::bins),gap=1.f;
        Census actual;
        sample(actual,tissue,water);
        const auto value=actual.value();
        const auto v=table.response(tissue,water,&gap);
        double e=std::max({abs(value.power.red-v.x*v.x),abs(value.power.green-v.y*v.y),abs(value.power.blue-v.z*v.z),abs(value.clear-gap)});
        if(!(i&1))assert(e<.000001);
        maxError=std::max(e,maxError);
        F open;
        const auto simd=table.response(V(tissue),F(water),&open);
        const auto first=[](F q){return _mm_cvtss_f32(_mm512_castps512_ps128(q.v));};
        assert(abs(first(open)-gap)<.000001&&abs(first(simd.x)-v.x)<.000001&&abs(first(simd.y)-v.y)<.000001&&abs(first(simd.z)-v.z)<.000001);
    }
    std::printf("maximum power error %.8f\n",maxError);
    Census empty,thin,full,changed;
    sample(thin,tissue,.351f,true);
    sample(full,tissue,.351f);
    sample(changed,{.72f,.4f,.12f},.351f);
    assert(empty.value().clear==1.&&empty.sum.area==0.);
    assert(thin.sum.area>0.&&full.sum.area==thin.sum.area);
    assert(thin.value().clear>full.value().clear&&thin.value().clear<1.);
    assert(changed.sum.area==full.sum.area&&changed.value().power.red>full.value().power.red);
    const Return substrate={.21,.38,.55};
    const auto absent=empty.value().apply(substrate);
    assert(absent.red==substrate.red&&absent.green==substrate.green&&absent.blue==substrate.blue);
    // Closed cells and holes see different substrates. Do the depth
    // ordering first, then average the resulting powers by child area.
    auto left=full.value(),right=empty.value();
    const Return other={.04,.04,.04};
    const auto parent=footprint::mean(left.apply(other),right.apply(substrate),left.apply(other),right.apply(substrate));
    assert(abs(parent.red-.5*(left.apply(other).red+substrate.red))<1.e-10);
    // The next visit with different water must not poison an older read.
    auto old=table.response(tissue,.351f);
    auto newRead=table.response(tissue,.821f);
    auto again=table.response(tissue,.351f);
    assert(old.x!=newRead.x&&old.x==again.x&&old.y==again.y&&old.z==again.z);
}
