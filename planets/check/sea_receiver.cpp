// Axis, evaluator, lookup and power arithmetic all come from the game.
// No chart or astronomical tick is needed for this closure test.
#include "core.h"
#include "simd.hpp"
#include "footprint.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <vector>
// Supply just the local frame and a uniform analytic atmosphere. This
// isolates the angular solve from the full model's geographic inputs.
namespace peri::geo::shadeworld {
constexpr double tau=6.283185307179586476925286766559;
struct D {
    double x,y,z;
    D operator+(D q)const{return {x+q.x,y+q.y,z+q.z};}
    D operator-(D q)const{return {x-q.x,y-q.y,z-q.z};}
    D operator*(double q)const{return {x*q,y*q,z*q};}
    double scalar(D q)const{return x*q.x+y*q.y+z*q.z;}
    D cross(D q)const{return {y*q.z-z*q.y,z*q.x-x*q.z,x*q.y-y*q.x};}
    D unit()const{return *this*(1/std::sqrt(scalar(*this)+1.e-40));}
    Vec single()const{return {float(x),float(y),float(z)};}
};
}
namespace peri::geo::skylight {
using shadeworld::D;
constexpr int lanes=sizeof(F)/4;
inline V energy(V c){return c*c;}
struct Weather {
    void apply(V,F,F,V& light,F,void*,void*,int,int,F,F,void*,V* pass)const{
        light=V(2.f);*pass=V(.25f);
    }
};
#include "sea-arc.hpp"
}
namespace {
using namespace peri;
using namespace peri::geo;
using namespace peri::geo::skylight;
using Arc=SeaArc;
void check(bool ok,const char* message){
    if(!ok){std::fprintf(stderr,"sea_receiver %s\n",message);std::exit(1);}
}
float value(F v){return v.v[0];}
Arc::Grid uniform(float light,float transmission){
    Arc::Grid a{};
    for(auto& row:a.rays)for(auto& cell:row){
        Arc::Beam r{light,transmission};cell={r,r,r};
    }
    return a;
}
void test(){
    auto& table=WaterLobe::data();
    const float tolerance=2.e-5f;
    check(std::abs(table.reflect(1.,0)-1./49.)<1.e-7,"normal-incidence Fresnel");
    check(table.reflect(0.,0)==1.,"grazing Fresnel");
    for(int y=0;y<WaterLobe::rows;++y){
        check(std::isfinite(table.diffuse[y])&&table.diffuse[y]>=0.f&&table.diffuse[y]<=1.f,"diffuse transfer");
        for(int x=0;x<WaterLobe::cols;++x){
            int i=y*WaterLobe::cols+x;
            check(table.r[i]>=0.f&&table.r[i]<=1.f&&std::isfinite(table.r[i]+table.t[i]+table.s[i]),"slope response");
        }
    }
    D axis{0,0,1};
    Arc::Axis chart(axis);
    Arc::Grid layer;
    Weather testSky;
    for(int i=0;i<Arc::packets;++i)layer.sample(testSky,axis,i);
    for(const auto& row:layer.rays)for(const auto& leaf:row){
        check(std::abs(leaf.red.power-4.f)<tolerance&&std::abs(leaf.red.clear-.25f)<tolerance,"parent quadrature");
    }
    auto field=uniform(8.f,.25f);
    Arc constant(axis,field);
    const auto clear=uniform(0.f,1.f);
    Arc empty(axis,clear);
    auto changed=clear;
    changed.rays[3][0].red={8.f,0.f};
    Arc emitter(axis,changed);
    changed.rays[3][0].red={0.f,0.f};
    Arc blocker(axis,changed);
    changed.rays[3][0].red={0.f,1.f};
    Arc removed(axis,changed);
    int packets=0;
    for(int i=0;i<180;++i)for(int j=0;j<=96;++j){
        V ray(chart.direction(j*.5-.5,i*.1-.5).single());
        F width(float(Arc::angular)*float(i%83)*.1f);
        const auto layer=constant.layer(ray,width);
        V full=layer.apply(V(8.f));
        check(std::abs(value(full.y)-10.f)<tolerance,"constant transported energy");
        check(std::abs(value(empty.layer(ray,width).apply(V(8.f)).z)-8.f)<tolerance,"clear sky");
        check(value(removed.specular(ray,width).x)==0.f,"stale radiation");
        ++packets;
    }
    for(int i=0;i<=128;++i){
        F width(float(Arc::angular)*float(i)/16.f);
        V ray(chart.direction(0,3).single());
        auto hot=emitter.layer(ray,width),dark=blocker.layer(ray,width);
        check(value(hot.power.x)>0.f&&value(dark.power.x)==0.f,"unpropagated thermal source");
        check(value(hot.clear.x)<1.f&&value(hot.clear.x)==value(dark.clear.x),"independent extinction");
        check(std::abs(value(hot.apply(V(8.f)).x)-8.f)<tolerance,"premultiplied Beer layer");
        check(std::abs(value(dark.clear.y)-1.f)<tolerance,"cross-channel contamination");
        check(value(removed.layer(ray,width).clear.x)==1.f,"stale extinction");
        V left(chart.direction(-.500001,3).single()),right(chart.direction(-.499999,3).single());
        check(std::abs(value(emitter.specular(left,width).x-emitter.specular(right,width).x))<.0002,"azimuth wrap");
        auto at=[&](double angle){return V((D{std::cos(angle),std::sin(angle),1.e6}).unit().single());};
        check(std::abs(value(emitter.specular(at(.1),width).x-emitter.specular(at(2.4),width).x))<.0002,"zenith wrap");
    }
    for(int i=0;i<=256;++i){
        WaterLobe::Slope slope(float(i)/512.f);
        const V t=constant.incident(slope);
        check(value(t.x)>0.f&&value(t.x)<=1.f&&value(t.x)==value(t.y),"ambient entry");
        const F c=float(i)/256.f;
        WaterLobe w(c,slope,0.f);
        check(std::abs(value(w.reflection+WaterLobe::through(c,slope))-1.f)<1.e-6f,"interface conservation");
    }
    std::printf("sea_receiver %d apertures, 129 widths, 257 slopes\n",packets);
}
}
int main(){test();}
