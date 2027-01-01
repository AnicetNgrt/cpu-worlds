// Build with -std=c++17 -pthread -ffp-contract=off, with and without -march=x86-64-v3.
#include "../scene/render/civ-sunpath.hpp"
#include <cassert>
#include <cstdio>
#include <thread>

struct P {
    double x,y,z;
    P operator+(P b)const{return {x+b.x,y+b.y,z+b.z};}
    P operator*(double k)const{return {x*k,y*k,z*k};}
    double dot(P b)const{return x*b.x+y*b.y+z*b.z;}
    P cross(P b)const{return {y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x};}
    P unit()const{return *this*(1/std::sqrt(std::max(dot(*this),1e-30)));}
};

static double direct(P flat,P up,P axis,double lift){
    const P e=(std::abs(axis.dot(flat))<.99?axis.cross(flat):axis.cross(up)).unit();
    const P f=axis.cross(e);
    const double arc=std::sqrt(std::max(0.,1-lift*lift));
    double day=0,sun=0;
    for(int i=0;i<48;++i){
        const double t=i*2*std::acos(-1.)/48;
        const P q=axis*lift+(e*std::cos(t)+f*std::sin(t))*arc;
        const double h=q.dot(up);
        if(h<=0)continue;
        day+=h;
        sun+=std::max(0.,q.dot(flat))*std::min(1.,h*4);
    }
    return day>0?std::clamp(1-1.5*sun/day,0.,1.):1;
}
static void check(P flat,P up,P axis,double lift){
    const double want=direct(flat,up,axis,lift);
    for(int repeat=0;repeat<3;++repeat)
        assert(civ::sunpath::shade(flat,up,axis,lift)==want);
}
static void sample(int seed){
    unsigned k=seed;
    const auto number=[&]{k=k*1664525u+1013904223u;return (k>>8)/8388608.-1.;};
    const auto vector=[&]{return P{number(),number(),number()}.unit();};
    for(int i=0;i<3000;++i){
        const P n=vector(),up=vector(),axis=vector();
        const double lift=number();
        check(n,up,axis,lift);
        // Same receiver facing and cache slot. Change each other input alone.
        check(n,up,axis,-lift);
        check(n,up,vector(),-lift);
        check(n,up,axis,lift);
        check(n,vector(),axis,lift);
        check(axis,up,axis,lift);
        check({0,1,0},{0,1,0},axis,0);
    }
}
int main(){
    std::thread workers[4];
    int i=0;
    for(auto& worker:workers)worker=std::thread(sample,++i);
    for(auto& worker:workers)worker.join();
    for(double a:{-1.,-.1,0.,.1,1.})for(double s:{-1.,1.})
        check({s,0,0},{0,1,0},{0,0,1},a);
    std::puts("daily sun exposure matches the direct sweep");
}
