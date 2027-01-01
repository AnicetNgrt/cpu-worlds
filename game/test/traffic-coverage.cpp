// Build as C++17 with the traffic program's staged render includes.
// e.g. c++ -std=c++17 -O2 -Igame/scene/render game/test/traffic-coverage.cpp
#include "../traffic/render/traffic-coverage.hpp"
#include <cassert>
#include <vector>
#include <algorithm>
#include <cstdio>

using namespace peri;
using coverage=footprint::Layer<double,double>;
using traffic::coverage::Cell;
using traffic::coverage::Support;
struct Hull{Support support;double intensity,range;};
static coverage received(const std::vector<Hull>& objects){
    const auto query=[&](Cell q){
        double demand=0;
        for(const auto& item:objects)
            if(item.support.touches(q))demand=std::max(demand,item.support.density());
        return q.side*demand;
    };
    const auto hit=[&](Cell q,bool present){
        const Hull* front=nullptr;
        if(present)for(const auto& body:objects){
            const auto& p=body.support;
            if(std::abs(q.x-p.x)<p.rx&&std::abs(q.y-p.y)<p.ry&&
               (!front||body.range<front->range))front=&body;
        }
        // Projected solid angle varies across a detector.
        const double k=1./std::sqrt(1.+q.x*q.x*.04+q.y*q.y*.04);
        return footprint::integrate(coverage{front?front->intensity:0.,front?0.:1.},
                                    q.side*q.side*k*k*k);
    };
    return traffic::coverage::integrate({0.,0.,1.},query,hit).value();
}
int main(){
    using traffic::coverage::response;
    for(int phase=0;phase<=1000;++phase){
        const double x=phase/1000.;
        double area=0,first=0;
        for(int i=-2;i<=3;++i){const double c=response(x-i);area+=c;first+=c*i;}
        assert(std::abs(area-1.)<1.e-14&&std::abs(first-x)<1.e-14);
    }
    // Lamp support extends beyond its hull and the last detector.
    const traffic::coverage::Frustum view(.001,800,400);
    assert(view.touches(.801,0,1,.0001));
    assert(!view.touches(.811,0,1,.0001));
    assert(view.touches(.811,0,1,.04));
    assert(!view.touches(0,0,-1.,.04));
    const auto p=Support::sphere(7.,-4.,12.,2.,960.,0.,0.);
    for(int i=0;i<200;++i)for(int j=0;j<125;++j){
        const double a=i*.0315,b=j*.051;
        const double x=7.+2*std::sin(a)*std::cos(b),y=-4.+2*std::sin(a)*std::sin(b);
        const double z=12.+2*std::cos(a);
        assert(std::abs(x*960/z-p.x)<=p.rx+1.e-10&&std::abs(-y*960/z-p.y)<=p.ry+1.e-10);
    }

    std::vector<Hull> scene;
    const auto base=received(scene);
    assert(base.power==0.&&base.clear==1.);
    scene.push_back({{0.,0.,.25,.25},.6,10.});
    const auto first=received(scene);
    assert(first.power>.149&&first.power<.154&&first.clear<.751);
    // A subpixel hull and a source much brighter than the detector.
    scene.push_back({{.03,.095,.0005,.0005},5000.,5.});
    const auto added=received(scene);
    assert(added.power-first.power>.004&&added.power-first.power<.006);
    scene.back().intensity*=3.;
    const auto brighter=received(scene);
    assert(brighter.power-added.power>.008);
    std::reverse(scene.begin(),scene.end());
    assert(received(scene).power==brighter.power);
    scene.front().range=11.;
    assert(std::abs(received(scene).power-first.power)<1.e-6);
    scene.erase(scene.begin());
    assert(received(scene).power==first.power);
    std::puts("traffic coverage OK");
}
