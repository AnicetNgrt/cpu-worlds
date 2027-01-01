// Build with -std=c++17 -ffp-contract=off, with and without -march=x86-64-v3.
#include "../traffic/structure/solid.hpp"
#include <cassert>
#include <cstdio>
#include <limits>
#include <random>

using civ::P;
using civ::Span;

static void check(P p,P d,double a=-1e30,double b=1e30){
    Span expected,got;
    expected.a=got.a=a;
    expected.b=got.b=b;
    expected.n=got.n=P{.1,.2,.3};
    for(P n:{P{1,0,0},P{0,1,0},P{0,0,1}}){
        expected.plane(n,1,p,d);
        expected.plane(n*-1.,1,p,d);
    }
    civ::slabs(got,p,d);
    assert(got.ok()==expected.ok());
    if(!got.ok())return;
    assert(got.a==expected.a&&got.b==expected.b);
    assert(got.n.x==expected.n.x&&got.n.y==expected.n.y&&got.n.z==expected.n.z);
}
int main(){
    const double limit=1e-15,below=std::nextafter(limit,0.);
    for(double v:{0.,-0.,below,-below,limit,-limit,1.,-1.}){
        for(double x:{-2.,-1.,-.1,0.,1.,2.,std::nextafter(1.,2.)}){
            check({x,0,-1},{v,0,1});
            check({0,x,1},{0,v,-1});
            check({0,-1,x},{0,1,v});
            check({x,x,x},{v,v,v});
            check({x,x,x},{v,-v,-v});
            check({x,0,0},{v,0,1},.01,100.);
        }
    }
    check({2,2,2},{-1,-1,-1});
    check({0,-2,-2},{0,1,1});
    check({0,0,0},{0,0,0});
    check({std::numeric_limits<double>::infinity(),0,0},{1,0,0});
    check({0,0,0},{0,std::numeric_limits<double>::quiet_NaN(),0});
    std::mt19937 rng(31);
    std::uniform_real_distribution<double> rnd(-1.,1.);
    for(int i=0;i<200000;++i){
        const double far=i%3?100.:1.e6;
        P o{rnd(rng)*far,rnd(rng)*far,rnd(rng)*far};
        P target{rnd(rng)*1.5,rnd(rng)*1.5,rnd(rng)*1.5};
        const P d=(target-o).unit();
        check(o,d);
        check(o,d,far*.2,far*.9);
        check(o*-1.,d*-1.);
    }
    std::puts("Box intersections match ordered face tests");
}
