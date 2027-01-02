// Build from game/scene with build.py SCENE plus -DPART_ALL -O2,
// -ffunction-sections -fdata-sections -Wl,--gc-sections. Resolve the
// worker data and environment as for test/ground-anchors.cpp.
#include "core.h"
#include "terrain.hpp"
#include <cassert>
#include <cstdio>
#include <algorithm>
#include <cmath>
using namespace peri;
using namespace peri::geo;
struct Sample { F y,carpet,cov; };

static Sample material(const underleaf::Floor& floor,V p,F span,F cover,F dry,F wet,F trees,F grass,V soil,V sky){
    V n(0,1,0);
    seedbedLight::Patch patch;
    underleaf::paint(floor,p,n,n,cover,soil,trees,grass,dry,wet,span,sky,patch);
    const V q=sky*sky;
    return {.2126f*q.x+.7152f*q.y+.0722f*q.z,patch.carpet,patch.coverage};
}
int main(){
    const double origin[]={1867289.875,625436.125,-4725663.25};
    const underleaf::Floor bed(origin);
    F dry,wet,trees,grass;
    for(int q=0;q<16;q++){
        dry.v[q]=(q%4)/3.f;
        wet.v[q]=(1.f-dry.v[q])*float((q/4)%2);
        trees.v[q]=q<8?.07f:.33f;
        grass.v[q]=float((q/4)%2)*.24f+.32f;
    }
    const V dirt(.31f,.29f,.19f),grassTone(.37f,.412f,.246f);
    // A changed leaf colour, removed roots, insertion and removal of
    // a mineral area must all survive at every requested support.
    for(float side:{.001f,.02f,.16f,.32f,1.28f,25.f,96.f}){
        const V p(41.8f,-13.5f,7.9f);
        const auto read=[&](F share,V soil,F sward){
            return material(bed,p,side,share,dry,wet,trees,sward,soil,grassTone);
        };
        const Sample absent=read(0.f,dirt,grass);
        const Sample full=read(1.f,dirt,grass);
        const Sample part=read(.25f,dirt,grass);
        const Sample edit=read(1.f,dirt*.65f,grass);
        const Sample uproot=read(1.f,dirt,0.f);
        const Sample erase=read(0.f,dirt*.65f,0.f);
        for(int q=0;q<16;q++){
            assert(full.cov.v[q]==1.f&&part.cov.v[q]==.25f);
            assert(absent.cov.v[q]==0.f&&erase.y.v[q]==absent.y.v[q]);
            assert(std::abs(full.y.v[q]-edit.y.v[q])>.0001f);
            assert(std::abs(full.y.v[q]-uproot.y.v[q])>.0001f);
            assert(std::abs(part.y.v[q]-(.75f*absent.y.v[q]+.25f*full.y.v[q]))<2e-6f);
        }
    }
    // A fixed uniform world sample estimates the spatial mean of the
    // same field at 1 mm. Its 16 lanes span wet/dry, woody and grassy
    // soils. This probes bias of the moment closure, not point agreement.
    constexpr int n=16384;
    double ref[16]{};
    for(float side:{.001f,.006f,.012f,.02f,.04f,.08f,.16f,.32f,.64f,1.28f,2.56f,5.12f,12.f,25.f}){
        double sum[16]{},coverage[16]{};
        unsigned s=0x93d4aa91;
        auto at=[&](){s=s*747796405u+2891336453u;s^=s>>16;return (double(s)/4294967296.-.5)*200.;};
        for(int i=0;i<n;++i){
            const double x=at(),y=at(),z=at();
            const auto v=material(bed,V(x,y,z),side,1.f,dry,wet,trees,grass,dirt,grassTone);
            for(int q=0;q<16;q++){sum[q]+=v.y.v[q];coverage[q]+=v.cov.v[q];}
        }
        double mean=0,lo=1,hi=-1;
        for(int q=0;q<16;q++){
            if(side==.001f)ref[q]=sum[q];
            const double e=(sum[q]-ref[q])/ref[q];
            assert(coverage[q]==n&&std::abs(e)<.012);
            lo=std::min(lo,e);hi=std::max(hi,e);mean+=e/16.;
        }
        assert(std::abs(mean)<.006);
        std::printf("side %8.4g   avg %+.6f   lo/hi %+.6f %+.6f   coverage %.4f  Y %.6f\n",side,mean,lo,hi,coverage[0]/n,sum[0]/n);
    }
}
