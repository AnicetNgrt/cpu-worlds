// c++ -std=c++17 -O3 game/test/radiance-parents.cpp -o /tmp/radiance-parents
#include "../scene/render/footprint.hpp"
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>

using namespace peri::footprint;
namespace {
struct Light {
    double r,g,b;
    Light operator+(Light q)const{return {r+q.r,g+q.g,b+q.b};}
    Light operator*(double k)const{return {r*k,g*k,b*k};}
};
void check(double a,double b){assert(std::abs(a-b)<2.e-12);}
void check(Light a,Light b){check(a.r,b.r);check(a.g,b.g);check(a.b,b.b);}
using Ray=Layer<Light,double>;
constexpr int n=32;
using Levels=Parents<n>;
using Hierarchy=std::array<Ray,Levels::count>;
// The independent oracle walks back to each original pixel, including
// the information in the holes and all correlations between layers.
struct World {
    std::array<std::vector<Ray>,n*n> cells;
    Hierarchy render()const{
        Hierarchy out;
        Levels::build(out.data(),[&](int x,int y){
            Ray q{{0,0,0},1};
            for(auto& front:cells[n*y+x])q=front.over(q);
            return q;
        });
        return out;
    }
    void verify(const Hierarchy& h)const{
        for(int level=1;level<=Levels::levels;level++){
            int side=1<<level;
            for(int y=0;y<n;y+=side)for(int x=0;x<n;x+=side){
                Light sum{0,0,0};double windows=0;
                for(int j=y;j<y+side;++j)for(int i=x;i<x+side;++i){
                    double amount=1;
                    const auto& column=cells[n*j+i];
                    for(auto it=column.rbegin();it!=column.rend();++it){
                        sum=sum+it->power*amount;
                        amount*=it->clear;
                    }
                    windows+=amount;
                }
                const auto& p=h[Levels::offset(level)+(y/side)*(n/side)+x/side];
                check(p.power,sum*(1./(side*side)));
                check(p.clear,windows/(side*side));
            }
        }
    }
};
}
int main(){
    static_assert(Levels::offset(Levels::levels)+1==Levels::count);
    World scene;
    for(int i=0;i<n*n;i++){
        if((i%5)!=0)scene.cells[i].push_back({{.06,.5,.75},0});
        if((i%2)!=0)scene.cells[i].push_back({{.04,.02,.1},.75});
    }
    const auto original=scene.render();
    scene.verify(original);
    auto& column=scene.cells[7*n+23];
    column.push_back({{10,0,.4},.25});
    const auto added=scene.render();
    scene.verify(added);
    column.back()={{0,5,0},0};
    const auto changed=scene.render();
    scene.verify(changed);
    column.pop_back();
    const auto removed=scene.render();
    scene.verify(removed);
    for(int l=1;l<=Levels::levels;l++){
        auto k=Levels::offset(l)+(7>>l)*(n>>l)+(23>>l);
        assert(added[k].power.r>original[k].power.r);
        assert(changed[k].power.g>added[k].power.g);
    }
    for(size_t i=0;i<original.size();i++){
        check(original[i].power,removed[i].power);
        check(original[i].clear,removed[i].clear);
    }
    const Square<double> box{3.,4.,8.};
    check(box.meanOf([](Square<double> p){return p.x*p.y;}),12.);
    auto area=box.sumOf([](Square<double> p){
        return integrate(Ray{{p.x,p.y,0},.5},p.x);
    });
    check(area.area,12.);
    check(area.value().apply({2,4,0}),{52./12.+1.,6.,0.});
    // Average-then-composite is incorrect when cover and the floor
    // are correlated. An opaque leaf hides every bright patch here.
    const Ray empty{{0,0,0},1},leaf{{0,.5,0},0},floor{{1,0,0},0};
    const auto joined=mean(leaf.over(floor),empty,leaf.over(floor),empty);
    check(joined.power,{0,.25,0});
    check(joined.clear,.5);
    std::puts("All levels agree with front-to-back fine rays after add, change and removal.");
}
