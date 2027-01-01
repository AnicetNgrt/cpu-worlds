// Compile as C++17. The source remains mutable across calls exactly as
// the game supplies a changed place, emitter state or foreground owner.
#include "../scene/render/city-samples.hpp"
#include <cassert>
#include <vector>

using Cell=peri::footprint::Square<float>;
using Layer=peri::footprint::Layer<double,double>;
using Return=peri::civcitydraw::samples::Return<double,double>;
using peri::civcitydraw::samples::filtered;
using peri::civcitydraw::samples::level;
struct Part {float left,right,bottom,top;double range;Layer light;};

int main(){
    struct Anchor {double way[3],half;};
    using peri::civcitydraw::samples::aperture;
    std::vector<Anchor> layers{{{10.,20.,30.},2.},{{10.,20.,30.},13.},{{10.,20.,31.},24.}};
    assert(aperture(layers[0],layers)==13.&&aperture(layers[1],layers)==13.);
    layers.erase(layers.begin()+1);
    assert(aperture(layers[0],layers)==2.);
    std::vector<Part> world;
    const auto leaf=[&](Cell q){
        Layer light{0.,1.};
        double stop=0.;
        for(auto& p:world)if(q.x>=p.left&&q.x<p.right&&q.y>=p.bottom&&q.y<p.top){
            light=p.light.over(light);
            stop=p.range;
        }
        return peri::footprint::integrate(Return{light,stop*(1.-light.clear)},double(q.side)*q.side);
    };
    const auto pixel=[&](float l){return filtered(l,leaf);};
    for(float l:{1.f,2.f,3.f}){
        assert(pixel(l).light.clear==1.&&pixel(l).light.power==0.);
        // Rear wall, then an aperture-sized light over one quadrant.
        world.push_back({-.5f,.5f,-.5f,.5f,30.,{.25,0.}});
        assert(pixel(l).light.power==.25&&pixel(l).range==30.);
        world.push_back({0,.5f,0,.5f,20.,{8.,0.}});
        assert(pixel(l).light.power==2.1875&&pixel(l).range==27.5);
        // An identical foreground silhouette hides exactly that emitter.
        // Mixing the two layers after averaging would leak light here.
        world.push_back({0,.5f,0,.5f,10.,{.5,0.}});
        assert(pixel(l).light.power==.3125&&pixel(l).range==25.);
        world[1].light.power=64.;
        assert(pixel(l).light.power==.3125);
        world.pop_back();
        assert(pixel(l).light.power==16.1875);
        world.pop_back();
        assert(pixel(l).light.power==.25);
        world.pop_back();
        assert(pixel(l).light.clear==1.);
    }

    // One thin balcony, visible in just one of 64 children. Adding, moving
    // and removing it affects the output of this very same evaluator.
    world.push_back({-.5f,-.375f,-.5f,-.375f,40.,{8.,.5}});
    assert(pixel(3).light.apply(1.)==1.+7.5/64);
    world[0].right=-.25f;
    assert(pixel(3).light.apply(1.)==1.+15./64);
    world.clear();
    assert(pixel(3).light.apply(1.)==1.);
    const auto skew=[](Cell q){
        double w=(q.x<0.f?1.:3.)*double(q.side)*q.side;
        return peri::footprint::integrate(Return{{q.x<0.f?0.:1.,0.},3.},w);
    };
    for(float l:{1.f,1.25f,2.f,2.875f,3.f})
        assert(filtered(l,skew).light.power==.75);
    for(float l:{0.f,1.f,2.f,3.f}){
        const float span=peri::civcitydraw::samples::detectorSamples*std::exp2(-l);
        auto coarse=filtered(level(span*1.00001f),skew);
        auto fine=filtered(level(span*.99999f),skew);
        assert(std::abs(coarse.light.power-fine.light.power)<1.e-6);
    }
}
