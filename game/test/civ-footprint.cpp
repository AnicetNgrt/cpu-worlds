// Build with -std=c++17 -ffp-contract=off.
#include "../scene/render/civ-footprint.hpp"
#include <cassert>
#include <cstdio>

using civ::texture::Footprint;
struct P {
    double x,y,z;
    P operator+(P b)const{return {x+b.x,y+b.y,z+b.z};}
    P operator-(P b)const{return {x-b.x,y-b.y,z-b.z};}
    P operator*(double k)const{return {x*k,y*k,z*k};}
    double dot(P b)const{return x*b.x+y*b.y+z*b.z;}
    double size()const{return std::sqrt(dot(*this));}
    P unit()const{return *this*(1./size());}
};
struct Surface {P colour,normal;double rough,metal;int tag;};

static void check(double major,double minor){
    const auto f=Footprint::project(major,minor,false);
    assert(f.count>=1&&f.count<=6);
    // Rotate the long axis into the second local coordinate.
    const P axes[]={{0,0,1},{1,0,0},{0,1,0}};
    const P step=f.along(P{.6,.8,0},P{0,1,0},axes);
    int reads=0;
    Surface held[6];
    const auto result=f.filter(step,[&](P offset,double width){
        assert(reads<f.count&&width==f.width);
        assert(offset.x==0&&offset.z==0&&std::abs(offset.y)<=major/2);
        // Average a ramp and the second moment of each interval. A
        // changing tag exposes accidental averaging of discrete fields.
        const double t=offset.y/major;
        Surface s={{t,t*t+width*width/(12*major*major),1},{0,2,0},.5+t,.5-t,reads};
        held[reads++]=s;
        return s;
    });
    assert(reads==f.count&&result.tag==0);
    assert(std::abs(result.colour.x)<1e-14&&result.colour.z==1);
    assert(std::abs(result.rough-.5)<1e-14&&std::abs(result.metal-.5)<1e-14);
    if(f.count==1){
        assert(step.size()==0&&result.normal.y==2);
        assert(std::abs(f.width*f.width/(major*minor)-1)<1e-14);
    }else{
        assert(std::abs(result.colour.y-1./12)<1e-14&&result.normal.y==1);
        assert(f.width==minor);
    }
    const auto packed=civ::texture::average(reads,[&](int i)->const Surface&{return held[i];});
    assert(packed.tag==result.tag&&packed.rough==result.rough&&packed.metal==result.metal);
    assert((packed.colour-result.colour).size()==0&&(packed.normal-result.normal).size()==0);
}

int main(){
    for(double minor:{1e-6,.005,.12,.7})for(int i=0;i<=5000;++i)
        check(minor*(1+i/1000.),minor);
    assert(Footprint::project(1.49,1,false).count==1);
    assert(Footprint::project(.149,.1,false).count==1);
    assert(Footprint::project(.375,.25,false).count==2);
    assert(Footprint::project(6,.71,false).width==6);
    assert(Footprint::project(1,.2,true).width==1);
    assert(Footprint::project(1,0,false).count==1);
    std::puts("projected area, orientation, moments and packed materials passed");
}
