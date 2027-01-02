#include "../scene/render/optical-tree.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace peri::footprint;
using Transfer=Layer<double,double>;
using Paths=OpticalTree<2,Transfer>;
static void check(double a,double b){assert(std::abs(a-b)<7.e-8);}
static void same(Transfer a,Transfer b){check(a.power,b.power);check(a.clear,b.clear);}

int main(){
    Paths f;
    const auto bare=f.leaf({.35,0}), dark=f.leaf({0.,0.});
    const auto sky=f.leaf({1.,0.}),air=f.leaf({0.,1.});
    const auto light=f.leaf({.3,1.}), veil=f.leaf({.04,.8}), leaf=f.leaf({.13,.37});
    const auto floor=f.branch({sky,dark,bare,sky});
    const auto detail=f.branch({air,light,leaf,veil});
    const auto volume=f.branch({veil,detail,light,air});
    const auto sight=f.over(volume,floor);
    const auto shadow=f.compose(detail,sky,[](const Transfer& blocked,const Transfer& lamp)->Transfer{
        return {lamp.power*blocked.clear,0.};
    });
    const auto mirror=f.compose(shadow,sight,[](const Transfer& incoming,const Transfer& surface)->Transfer{
        return {surface.power+.17*incoming.power,surface.clear};
    });
    // Another source type added after initial compilation has no rule at
    // any coarser scale. All paths share the existing physical addresses.
    const auto extra=f.leaf({0.,1.});
    const auto path=f.over(f.branch({extra,air,extra,extra}),mirror);
    const auto verify=[&]{
        Transfer all{0,0};
        for(unsigned j=0;j<4;j++)for(unsigned i=0;i<4;i++){
            const auto q=i/2+2*(j/2),k=i%2+2*(j%2);
            const auto skyPower=f.value(sky).power*f.value(f.child(detail,q)).clear;
            auto hit=f.value(f.child(f.child(volume,q),k)).over(f.value(f.child(floor,q)));
            hit.power+=.17*skyPower;
            if(q!=1)hit=f.value(extra).over(hit);
            const auto here=f.descend(path,{(i+.5)/4.,(j+.5)/4.},32);
            same(f.value(here),hit);
            all=all+hit*(1./16.);
        }
        same(f.value(path),all);
        same(f.box(path,{0,0},{1,1}),all);
        const auto a=f.box(path,{-.1,.125},{.75,.75});
        const auto b=f.box(path,{0.,.125},{.375,.75})+f.box(path,{.375,.125},{.75,.75});
        same(a,b);
    };
    verify();
    f.edit(extra,{.51,.15});verify();
    f.edit(leaf,{.83,.04});verify();
    f.edit(veil,{0.,1.});verify();
    f.edit(light,{.57,1.});verify();
    f.edit(bare,{.86,0.});verify();
    bool refused=false;
    try{f.edit(path,{1.,0.});}catch(const std::invalid_argument&){refused=true;}
    assert(refused);
    // Mean transmittance times average sky is incorrect in these two
    // cases despite both having identical marginal distributions.
    auto mask=f.branch({dark,air,dark,air});
    auto aligned=f.branch({sky,dark,sky,dark});
    auto opposite=f.branch({dark,sky,dark,sky});
    check(f.value(f.over(mask,aligned)).power,0.);
    check(f.value(f.over(mask,opposite)).power,.5);
    OpticalTree<3,Transfer> cells;
    const auto material=cells.leaf({.16,.5});
    auto repeated=material;
    for(int k=0;k<30;k++){
        decltype(cells)::Children c;
        c.fill(repeated);
        repeated=cells.branch(c);
    }
    assert(cells.size()==31);
    auto integrated=cells.over(repeated,repeated);
    assert(cells.size()==62);
    cells.edit(material,{.77,.27});
    same(cells.value(integrated),Transfer{.77,.27}.over({.77,.27}));
    auto a=Cut::linear(2.f,9);
    check(a.sample([](int h){return double(1u<<(2*h));}),2.);
    assert(Cut::linear(1.e20f,9).level==9);
    auto b=reconstruct(-.25,.25,[](int i,int j){return double(2*i+6*j);});
    check(b,1.);
    std::printf("Verified changed primary, volume, shadow, reflection and additional source through %zu nodes\n",f.size()+cells.size());
}
