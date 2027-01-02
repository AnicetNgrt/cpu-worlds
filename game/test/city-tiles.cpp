// c++ -std=c++17 -O2 city-tiles.cpp
#include "../scene/render/civ-tiles.hpp"
#include <cassert>
#include <cstdio>

using civ::texture::Interval;
using civ::texture::tiles;
struct D {
    double x,y,z;
    D operator-(D b)const{return {x-b.x,y-b.y,z-b.z};}
    D operator*(double s)const{return {x*s,y*s,z*s};}
    double dot(D q)const{return x*q.x+y*q.y+z*q.z;}
    double size()const{return std::sqrt(dot(*this));}
};
static bool equal(double a,double b){return std::abs(a-b)<2e-11;}

int main(){
    const D up{0,1,0},u{1,0,0},v{0,0,1};
    const auto full=Interval::face(0.,6.,2.,.1,14.,up,up,u);
    assert(full.lo==-6.&&full.hi==6.);
    const auto width=Interval::face(0.,6.,2.,.1,1.,D{.8,.6,0},up,u);
    assert(equal(width.hi-width.lo,5./3));
    const auto line=Interval::face(0.,1.,2.,.1,5.,u,u,u);
    assert(line.lo==0.&&line.hi==0.);
    const auto sample=[&](Interval x,Interval y,bool change){
        return tiles(x,y,[&](int i,int j){return 1.+(i==-2&&j==0&&change);},.2,.15);
    };
    auto a=sample(full,full,false),b=sample(full,full,true),c=sample(full,full,false);
    assert(equal(a.colour,.81+.19*.2)&&equal(a.light,.81+.19*.2*.15));
    assert(equal(b.light-a.light,a.light/36));
    assert(a.colour==c.colour&&a.light==c.light);
    assert(equal(sample(line,full,true).colour,.2));
    double error=0.;
    const auto split=[](Interval a,int i){
        const double half=(a.lo+a.hi)*.5;
        if(i)a.lo=half;else a.hi=half;
        return a;
    };
    for(int k=-512;k<=512;++k)for(double s:{.001,.09,.18,1.,3.,5.,12.}){
        const double at=k/100.;
        auto x=Interval::face(at,6.,2.,.1,s,D{.8,.6,0},up,u);
        auto y=Interval::face(at*.5,6.,2.,.1,s,D{.8,.6,0},up,v);
        auto parent=sample(x,y,true);
        peri::footprint::Integral<civ::texture::TileResponse,double> sum{};
        for(int i=0;i<4;++i)
            sum=sum+peri::footprint::integrate(sample(split(x,i&1),split(y,i&2),true),.25);
        auto fine=sum.value();
        error=std::max({error,std::abs(parent.colour-fine.colour),std::abs(parent.light-fine.light)});
    }
    assert(error<2.e-11);
    std::printf("7175 moving footprints, worst four-child discrepancy %.6g\n",error);
}
