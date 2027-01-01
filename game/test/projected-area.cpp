#include "../scene/core.h"
#include "../scene/render/projected-area.hpp"
#include <cassert>
#include <cstdio>
#include <random>

int main(){
    using namespace peri;
    footprint::ProjectedArea measure;
    std::vector<std::pair<float,double>> members;
    std::mt19937 rng(114);
    int probes=0;
    double worst=0;
    auto run=[&]{
        measure.rebuild([&](auto add){for(auto p:members)add(p.first,p.second);});
        auto check=[&](F threshold){
            F response=measure.unresolved(threshold);
            for(int i=0;i<16;++i){
                double t=threshold.v[i],a=0,w=0;
                for(auto p:members){
                    if(p.first<=0||p.second<=0)continue;
                    const double v=t>0?std::clamp(p.first/t-1.,0.,1.):1.;
                    a+=p.second*(1.-v*v*(3.-2.*v));
                    w+=p.second;
                }
                double err=std::abs(response.v[i]-(w>0?a/w:1.));
                worst=std::max(worst,err);
                assert(err<2.e-6);
                ++probes;
            }
        };
        for(unsigned j=0;j<110;++j){
            F v;
            for(int l=0;l<16;l++)v.v[l]=std::ldexp(float(1.+rng()/4294967296.),int(rng()%20)-14);
            v.v[0]=0.f;
            v.v[1]=-1.f;
            v.v[2]=measure.maximum;
            if(!members.empty()){
                const float r=members[rng()%members.size()].first;
                v.v[3]=r;v.v[4]=r*.5f;
                v.v[5]=std::nextafter(r,0.f);v.v[6]=std::nextafter(r,2.f*r);
                v.v[7]=std::nextafter(.5f*r,r);
            }
            check(v);
        }
        check(F(0.f));check(F(1000.f));
    };
    run();
    members.emplace_back(3.125f,.24);run();
    members.emplace_back(3.125f,1.);run();
    members.emplace_back(.001f,2.4);run();
    for(int i=0;i<1500;i++)members.emplace_back(std::ldexp(float(1.+rng()/4294967296.),int(rng()%12)-10),.3+double(rng()%31));
    run();
    for(auto& k:members)k.first*=.001f;
    run();
    members.clear();run();
    std::printf("%d measured coverages, largest absolute error %.3g\n",probes,worst);
}
