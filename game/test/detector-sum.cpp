#include "../scene/core.h"
#include "../scene/render/detector-sum.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <limits>
#include <random>
#include <type_traits>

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
    // The effect is deliberately unknown to the detector. It must see
    // individual stops and may be nonlinear in intensity and distance.
    static_assert(!std::is_constructible_v<Detector::Reading,Detector::Terminal>);
    const auto effect=[](float c,float z){
        const float water=std::exp(-.03f*z);
        return (c*c+.2f)*water+.09f;
    };
    for(int trial=0;trial<1024;trial++){
        Detector aperture;
        F near,far;
        for(int i=0;i<16;++i){
            near.v[i]=i?float(rng()%17)/16.f:0.f;
            far.v[i]=i?float(rng()%17)/16.f:0.f;
        }
        aperture.project({V(.25f),F(0)},near,F(1),F(0),F(2));
        aperture.project({V(4.f),F(0)},far,F(0),F(1),F(15));
        aperture.background(V(3.f),F(40));
        F total=0.f;
        int localState=42;
        const F first=sel(near>.99999f,F(2),sel(far>.99999f,F(15),F(40)));
        auto image=aperture.observe(aperture.read(),first,[&](const Detector::Path& leg){
            assert(localState==42);
            ++localState;
            total=total+leg.weight;
            V value=leg.colour;
            for(int i=0;i<16;i++){
                if(leg.weight.v[i]==0.f)continue;
                const float d=leg.depth.v[i];
                const float cover=d==2.f?0.f:d==15.f?near.v[i]:near.v[i]+(1.f-near.v[i])*far.v[i];
                assert(std::abs(leg.obscured.v[i]-cover)<1.e-6f);
                value.x.v[i]=effect(value.x.v[i],d);
                value.z.v[i]=value.x.v[i];
            }
            return Detector::Terminal{value,leg.depth};
        },localState);
        assert(localState==43);
        for(int i=0;i<16;i++){
            const double a=near.v[i],b=(1.-a)*far.v[i];
            const auto term=[&](float c,float z){const double v=effect(c,z);return v*v;};
            const double expected=std::sqrt(a*term(.5f,2.f)+b*term(2.f,15.f)+(1.-a-b)*term(3.f,40.f));
            assert(std::abs(image.colour().x.v[i]-expected)<.000003);
            assert(std::abs(total.v[i]-1.f)<1.e-6f);
            ++samples;
        }
    }
    const V quarter=Detector::partition(V(1.f),V(0.f),.25f);
    assert(quarter.x.v[0]==.5f);
    const V hidden=Detector::partition(V(.5f),V(std::numeric_limits<float>::infinity()),1.f);
    assert(hidden.z.v[0]==.5f);
    std::printf("%d multi-layer rays agree with scalar integration\n",samples);
}
