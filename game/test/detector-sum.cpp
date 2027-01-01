#include "../scene/core.h"
#include "../scene/render/detector-sum.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <limits>
#include <random>

int main(){
    using namespace peri;
    using footprint::Detector;
    std::mt19937 rng(761);
    int samples=0;
    for(int trial=0;trial<1024;trial++){
        Detector aperture;
        double power[16]={},clear[16];
        for(double& x:clear)x=1.;
        for(int layer=0;layer<=12;layer++){
            V c(0);
            F opacity;
            for(int i=0;i<16;i++){
                const float source=std::ldexp(float(1.+rng()/4294967296.),int(rng()%36)-18);
                c.x.v[i]=source;c.y.v[i]=.5f*source;c.z.v[i]=.125f*source;
                const float a=layer==12?1.f:layer%3==2?0.f:float(rng()%17)/16.f;
                opacity.v[i]=a;
                power[i]+=clear[i]*(layer%3==2?1.:a)*source*source;
                clear[i]*=1.-a;
            }
            if(layer==12)aperture.background(c);
            else if(layer%3==2)aperture.emit(c);
            else aperture.cover(c,opacity);
        }
        V response=aperture.read();
        for(int i=0;i<16;i++){
            assert(aperture.clear().v[i]==0.f);
            assert(std::abs(response.x.v[i]-std::sqrt(power[i]))<2.e-6*std::sqrt(power[i]));
            assert(response.y.v[i]==.5f*response.x.v[i]);
            assert(response.z.v[i]==.125f*response.x.v[i]);
            ++samples;
        }
    }
    const V quarter=Detector::partition(V(1.f),V(0.f),.25f);
    assert(quarter.x.v[0]==.5f);
    const V hidden=Detector::partition(V(.5f),V(std::numeric_limits<float>::infinity()),1.f);
    assert(hidden.z.v[0]==.5f);
    std::printf("%d multi-layer rays agree with scalar integration\n",samples);
}
