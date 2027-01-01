// On x86-64-v4
// c++ -std=c++17 -O2 -march=x86-64-v4 game/test/first-interval.cpp -o /tmp/first-interval && /tmp/first-interval
#ifdef NDEBUG
#error Assertions required
#endif
#include <cassert>
#include <cmath>
#include <initializer_list>
#include <cstdio>
struct Vec {float x,y,z;};
#include "../scene/render/simd.hpp"
namespace peri {
#include "../scene/render/first-interval.hpp"
struct Root {F a,b,x,d,f;};
static void test(){
    // Same physical receiver over 5 orders of magnitude. Include
    // both exact endpoints and contacts past either edge.
    for(float scale:{.01f,.5f,1.f,16.f,1024.f}){
        Root coarse={F(500.f*scale),F(524.f*scale),F(512.f*scale),F(.07f),F(.67f)};
        Root fine={F(507.f*scale),F(514.f*scale),F(0),F(.7f),F(.13f)};
        F pitch=1.f/1024.f;
        const float delta[]={-120,-1,-.999f,-.5f,-.001f,0,1,7,18,24,24.001f,24.5f,24.999f,25,26,287};
        for(int i=0;i<16;++i)fine.x.v[i]=(500.f+delta[i])*scale;
        auto y=firstInterval(coarse,fine,pitch);
        for(int i=0;i<16;++i){
            const auto select=[&](F a,F b,F actual){
                float at=fine.x.v[i],lo=coarse.a.v[i],hi=coarse.b.v[i];
                float d=std::fmax(lo-at,at-hi);
                if(d<=0.f){assert(actual.v[i]==b.v[i]);return;}
                if(d>=scale){assert(actual.v[i]==a.v[i]);return;}
                double t=1.-d/scale,w=t*t*(3.-2.*t);
                double ref=(1.-w)*a.v[i]+w*b.v[i];
                assert(std::abs(actual.v[i]-ref)<.000001*std::fmax(1.,std::abs(ref)));
            };
            select(coarse.a,fine.a,y.a);select(coarse.b,fine.b,y.b);
            select(coarse.x,fine.x,y.x);select(coarse.d,fine.d,y.d);select(coarse.f,fine.f,y.f);
        }
        fine.x=coarse.a;
        auto allInside=firstInterval(coarse,fine,pitch);
        for(int i=0;i<16;++i)assert(allInside.x.v[i]==coarse.a.v[i]&&allInside.f.v[i]==fine.f.v[i]);
    }
    Root coarse={F(574.4f),F(575.7f),F(575.6f),F(.23f),F(.54f)};
    Root wrong={F(588.7f),F(590.f),F(588.9f),F(.38f),F(.91f)};
    auto x=firstInterval(coarse,wrong,F(.00052f));
    for(int i=0;i<16;++i)assert(x.x.v[i]==coarse.x.v[i]);
}
}
int main(){
    peri::test();
    std::puts("Unrelated ridges rejected. All five coordinates retain the same detector support.");
}
