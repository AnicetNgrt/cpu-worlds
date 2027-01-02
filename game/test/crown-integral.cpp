// Build with game.build.SCENE from game/scene plus -DPART_ALL -O1,
// -ffunction-sections -fdata-sections -Wl,--gc-sections. Run with
// the same game data and resolved environment as the drawing worker.
// Verify area transport after overlap, movement, removal and regeneration.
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
using namespace peri;
using G=peri::geo::Garden;
using Forms=G::CrownForms;

void equal(double a,double b){
    assert(std::abs(a-b)<=2.e-6*std::max(1.,std::max(std::abs(a),std::abs(b))));
}
int main(){
    const auto& pop=geo::crownPopulation::survey();
    unsigned checked=0;
    for(int k=0;k<G::Scaffold::models/Forms::perKind;k++){
        const int species=std::min(k,Forms::kinds-1);
        const uint8_t family=k>=Forms::kinds?geo::birch::line|geo::crownPopulation::ecotype:0;
        double a=0,b=0,c=0,t=0,h=0;
        for(int i=0;i<Forms::perKind;i++){
            Forms::Anatomy f;
            f.grow(species,i,family);
            assert(f.tips>=2);
            const auto& stored=Forms::moments(species,i,family);
            assert(&stored==&Forms::moments(species,i+Forms::perKind,family));
            auto trial=stored;
            trial.project(f,species,family);
            equal(trial.topOpacity,stored.topOpacity);equal(trial.edgeOpacity,stored.edgeOpacity);
            assert(stored.topOpacity>0.f&&stored.edgeOpacity>0.f);
            const double rr=double(stored.r)*stored.r,rh=double(stored.r)*stored.h;
            a+=rr;b+=rh;c+=stored.r*(stored.y+Forms::rise(species));
            t+=rr*stored.topOpacity;h+=rh*stored.edgeOpacity;
            // A second view of a shoot cannot send the hidden light again.
            const auto save=f;
            f.atoms[0]=f.atoms[f.tips-1];f.tips=1;
            auto projected=[&](){return Forms::tissueArea<64>(f,f.east,f.north,f.axis);};
            double single=projected();
            assert(single>0.);
            f.atoms[1]=f.atoms[0];f.tips=2;
            double stacked=projected();
            assert(stacked>=single&&stacked<2.*single);
            // Separate them by a diameter, keeping the integration grid aligned.
            const auto& tip=f.atoms[0];
            float tilt=G::dot3(f.east,tip.axis)*tip.height;
            float radius=std::sqrt(tip.radius*tip.radius+
                                   (tip.height*tip.height-tip.radius*tip.radius)*tilt*tilt);
            f.atoms[1].center=G::step(f.atoms[0].center,f.east,2.f*radius);
            double split=projected();
            assert(split>stacked&&std::abs(split-2.*single)<.035*single);
            f.tips=0;
            trial.project(f,species,family);
            assert(trial.topOpacity==0&&trial.edgeOpacity==0);
            equal(trial.profile.coverage({0,0,0},{0,1,0},4.f),0.);
            equal(trial.profile.coverage({0,0,0},{1,0,0},4.f),0.);
            trial.project(save,species,family);
            equal(stored.topOpacity,trial.topOpacity);equal(stored.edgeOpacity,trial.edgeOpacity);
            if(i%12==0){
                const auto* cached=Forms::pick(species,i,family);
                G::Sprays::Brick baked;
                Forms::generate(baked,species,i,family);
                auto same=[](const uint32_t* x,const uint32_t* y){
                    return std::memcmp(x,y,bladeBank::words*sizeof(*x))==0;
                };
                assert(same(cached->values,baked.values)&&same(cached->directions,baked.directions));
            }
            for(auto d:{Vec{0,1,0},Vec{1,0,0},Vec{0,0,1},Vec{.64f,.6f,.48f}}){
                double whole=stored.profile.coverage({0,0,0},d,4.f)*16.;
                equal(whole,16.*trial.profile.coverage({0,0,0},d,4.f));
                equal(whole,16.*stored.profile.coverage(G::scale(d,2.f),d,4.f));
                double sum=0.;
                for(int y=0;y<16;++y)for(int x=0;x<16;++x){
                    auto up=G::unit(G::cross3(d,d.y>.9f?Vec{1,0,0}:Vec{0,1,0}));
                    auto side=G::cross3(d,up);
                    auto p=G::step(G::scale(up,(y-7.5f)*.25f),side,(x-7.5f)*.25f);
                    auto coverage=stored.profile.coverage(p,d,.25f);
                    equal(coverage,stored.profile.coverage(p,G::scale(d,-1.f),.25f));
                    assert(coverage>=-1e-6&&coverage<=1.00001);
                    sum+=coverage*(.25*.25);
                }
                if(d.x*d.y*d.z==0.f)equal(whole,sum);
                assert(whole>0.&&whole<4.f);
            }
            ++checked;
        }
        if(k<Forms::kinds){
            equal(pop.formArea[k],a/Forms::perKind);
            equal(pop.formSide[k],b/Forms::perKind);
            equal(pop.formCenter[k],c/Forms::perKind);
            equal(pop.topOpacity[k],t/a);equal(pop.edgeOpacity[k],h/b);
        }
    }
    std::printf("%u crowns. Aperture, overlap, movement, removal, restoration and aggregation passed.\n",checked);
}
