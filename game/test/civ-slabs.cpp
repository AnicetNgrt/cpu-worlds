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
static void box(const civ::Solid& q,P o,P d,double from=0.,double to=1e30){
    auto local=[&](P v){return P{v.dot(q.u)/q.h.x,v.dot(q.v)/q.h.y,v.dot(q.w)/q.h.z};};
    const P p=local(o-q.c),ray=local(d);
    const civ::LocalRay<P> frame(q,o-q.c,d);
    const auto same=[](P a,P b){
        const auto equal=[](double x,double y){return x==y||(std::isnan(x)&&std::isnan(y));};
        return equal(a.x,b.x)&&equal(a.y,b.y)&&equal(a.z,b.z);
    };
    assert(same(p,frame.origin())&&same(ray,frame.direction()));
    Span s;
    for(P n:{P{1,0,0},P{0,1,0},P{0,0,1}}){
        s.plane(n,1,p,ray);
        s.plane(n*-1.,1,p,ray);
    }
    const P keep{.1,.2,.3};
    auto compare=[&](double a,double b){
        double t=42.;
        P n=keep;
        const bool hit=civ::meet(q,o,d,a,b,t,n);
        assert(hit==(s.ok()&&s.a>a&&s.a<b));
        assert(t==(hit?s.a:42.));
        const P want=hit?(q.u*(s.n.x/q.h.x)+q.v*(s.n.y/q.h.y)+q.w*(s.n.z/q.h.z)).unit():keep;
        assert(n.x==want.x&&n.y==want.y&&n.z==want.z);
    };
    compare(from,to);
    if(s.ok()&&s.a>from&&s.a<to){
        compare(s.a,to);
        compare(from,s.a);
        compare(std::nextafter(s.a,from),std::nextafter(s.a,to));
    }
}

int main(){
    civ::Solid q{{0,0,0},{1,0,0},{0,1,0},{0,0,1},{1,1,1}};
    const double limit=1e-15,below=std::nextafter(limit,0.);
    for(double v:{0.,-0.,below,-below,limit,-limit,1.,-1.}){
        for(double x:{-2.,-1.,-.1,0.,1.,2.,std::nextafter(1.,2.)}){
            check({x,0,-1},{v,0,1});
            check({0,x,1},{0,v,-1});
            check({0,-1,x},{0,1,v});
            check({x,x,x},{v,v,v});
            check({x,x,x},{v,-v,-v});
            check({x,0,0},{v,0,1},.01,100.);
            box(q,{x,x,-2},{v,v,1});
            box(q,{x,2,x},{v,-1,-v});
            box(q,{x,x,x},{v,v,v},-10.,10.);
        }
    }
    check({2,2,2},{-1,-1,-1});
    check({0,-2,-2},{0,1,1});
    check({0,0,0},{0,0,0});
    check({std::numeric_limits<double>::infinity(),0,0},{1,0,0});
    check({0,0,0},{0,std::numeric_limits<double>::quiet_NaN(),0});
    q.h.x=0.;
    box(q,{2,0,0},{-1,0,0});
    q.h.x=1.;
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
        q.u=P{rnd(rng),rnd(rng),rnd(rng)}.unit();
        q.w=q.u.cross({0,1,0}).unit();
        q.v=q.w.cross(q.u);
        q.c=target*far;
        q.h={.01+std::abs(rnd(rng))*100.,.1+std::abs(rnd(rng)),10.};
        box(q,q.c+o,d);
        box(q,q.c+o,o.unit()*-1.);
        box(q,q.c+o,d,far*.2,far*.9);
    }
    std::puts("Box intersections match ordered face tests");
}
