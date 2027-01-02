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
            else aperture.attenuate(c,opacity);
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
    // A second silhouette behind an opaque coincident one contributes
    // nothing. Reversing it fills the hole. Orthogonal cuts share a quarter.
    for(int k=1;k<16;k++)for(int j=1;j<16;j++)for(int m=0;m<3;m++){
        const float a=k/16.f,b=j/16.f;
        Detector aperture;
        aperture.project({V(.25f),F(.5f)},a,F(1.f),F(0.f));
        aperture.project({V(1.f),F(0.f)},b,F(m==0?1.f:m==1?-1.f:0.f),F(m==2?1.f:0.f));
        const double joint=m==0?std::min(a,b):m==1?std::max(0.f,a+b-1.f):a*b;
        const double open=1.-.5*a-b+.5*joint;
        assert(std::abs(aperture.clear().v[0]-open)<1e-6);
        aperture.emit(V(.5f));
        aperture.attenuate(V(2.f),.25f);
        aperture.project({V(.5f),F(0.f)},a,F(1.f),F(0.f));
        aperture.background(V(1.f));
        const double power=.25*a+b-.5*joint+(1.25+.75)*open-.5*.75*.5*(a-joint);
        const auto result=aperture.read();
        for(int i=0;i<16;i++){
            assert(std::abs(result.z.v[i]-std::sqrt(power))<1e-6);
            ++samples;
        }
    }
    const V quarter=Detector::partition(V(1.f),V(0.f),.25f);
    assert(quarter.x.v[0]==.5f);
    const V hidden=Detector::partition(V(.5f),V(std::numeric_limits<float>::infinity()),1.f);
    assert(hidden.z.v[0]==.5f);
    std::printf("%d multi-layer rays agree with scalar integration\n",samples);
}
