// c++ -std=c++17 -O3 -ffp-contract=off -Igame/scene/kit/civ/history/shared6 game/test/civ-paving.cpp -o /tmp/paving && /tmp/paving
#include "../scene/render/civ-ground.hpp"
#include <random>
#include <cassert>
#ifdef NDEBUG
#error Assertions required
#endif
using namespace peri::civ;

int main(){
    std::mt19937_64 rng(42);
    auto pick=[&](double range){return std::uniform_real_distribution<double>(-range,range)(rng);};
    Growth g;
    // Slopes at planet scale, positive and negative grid faces, and
    // many overlapping floors to spill both cell lists.
    for(D3 up:{D3{0,0,1},D3{-1,0,0},unit({-.7,.45,-.65}),unit({.3,-.88,.5})}){
        const D3 centre=up*(RADIUS[0]+7808),east=unit(cross({0,1,0},up)),south=cross(east,up);
        for(int i=0;i<180;i++){
            Floor f;
            f.low=-.15;f.high=.2;f.lawn=i%19==0;
            const double yaw=pick(3.14);
            const double slope=pick(.3),tilt=pick(.3);
            f.n=unit(up+east*slope+south*tilt);
            f.u=unit(cross(f.n,east*std::cos(yaw)+south*std::sin(yaw)));
            f.v=cross(f.n,f.u);
            if(i<80){
                f.o=centre+east*3.4;f.radius=3.4;
            }else{
                const D3 shift{pick(105.),pick(99.),pick(5.)};
                f.o=centre+east*shift.x+south*shift.y+up*shift.z;
                if(i%4==0)f.radius=2.+pick(1.9);
                else{
                    f.count=3+i%6;
                    const double a=6.+pick(5.99),b=3.+pick(2.99);
                    for(int j=0;j<f.count;j++){
                        const double angle=6.283185307179586*j/f.count;
                        f.side[j][0]=a*std::cos(angle);f.side[j][1]=b*std::sin(angle);
                    }
                    if(i%7==0&&f.count>3)std::memcpy(f.side[1],f.side[0],sizeof f.side[0]);
                }
            }
            g.floor(f);
        }
    }
    g.close();
    Growth::SoilGrid grid;
    int total=0,inside=0;
    auto check=[&](D3 p){
        const double r=std::sqrt(dot(p,p)),q[]={p.x/r,p.y/r,p.z/r};
        const double ref=g.distance(q,r,1.2,2.);
        const double got=grid.distance(g,q,r);
        assert(ref==got||(ref<=-.97&&got<=-.97));
        const bool closed=g.occupied(q,r,.06,2.,true);
        assert(closed==grid.test<1>(g,q,r));
        assert(closed==grid.test<2>(g,q,r));
        assert(closed==grid.closedAt(g,q,r,got));
        ++total;inside+=closed;
    };
    for(const Floor& f:g.everyFloor()){
        for(int i=0;i<120;i++){
            const D3 local{pick(6.),pick(6.),pick(2.7)};
            D3 p=f.o+f.u*local.x+f.v*local.y+f.n*local.z;
            if(i%4==0)p.x=std::round(p.x);
            if(i%5==0)p.y=std::round(p.y);
            if(i%6==0)p.z=std::round(p.z);
            check(p);
        }
        // Approach both sides of each 6 cm border and both vertical limits.
        for(int j=0;j<std::max(1,f.count);j++){
            D3 point=f.o+f.u*f.radius,out=f.u;
            if(f.count){
                const auto* a=f.side[j];const auto* b=f.side[(j+1)%f.count];
                D3 edge=f.u*(b[0]-a[0])+f.v*(b[1]-a[1]);
                if(dot(edge,edge)<1.e-12)continue;
                point=f.o+f.u*((a[0]+b[0])*.5)+f.v*((a[1]+b[1])*.5);
                out=unit(cross(edge,f.n));
            }
            for(double border:{-.97,0.,.06,.5,1.2})
            for(double step:{-1.e-8,0.,1.e-8})
            for(double h:{0.,f.low-2.,f.high+.5})check(point+out*(border+step)+f.n*(h+step));
        }
    }
    for(int i=0;i<5000;i++){
        const Floor& f=g.everyFloor()[rng()%g.everyFloor().size()];
        const double x=pick(300.),y=pick(300.);
        check(f.o+f.u*x+f.v*y);
    }
    assert(inside>1000&&inside<total/2);
    std::printf("Matched %d ground contacts (%d closed)\n",total,inside);
}
