// g++ -std=c++17 -O2 -Igame/scene/render game/test/surface-index.cpp
#include "surface-index.hpp"
#include <cassert>
#include <cstdio>
#include <random>
#include <vector>
int main(){
    using Tree=peri::footprint::SurfaceIndex<256>;
    using Ball=Tree::Ball;
    Tree world;
    auto shape=[](Ball s){return s;};
    std::vector<Ball> input;
    world.build(input,shape);
    std::mt19937 dice(8931);
    auto unit=[&](){return std::generate_canonical<double,52>(dice);};
    auto uniform=[&](){return 2.*unit()-1.;};
    const auto normal=[](double x,double y,double z){
        const double inv=1./std::sqrt(x*x+y*y+z*z);
        return Ball{x*inv,y*inv,z*inv,0.};
    };
    for(int k=0;k<1100;k++){
        Ball s=k<128?normal(1.,1.,1.):normal(uniform(),uniform(),uniform());
        s.radius=.00001+.0214*unit();
        input.push_back(s);
    }
    world.build(input,shape);
    std::size_t visits=0;
    for(int i=0;i<32000;i++){
        const auto s=input[dice()%input.size()];
        const double r=i%19?std::exp2(-22.+23.*unit()):0.;
        auto p=normal(uniform(),uniform(),uniform());
        double d=(r+s.radius)*(i%3?unit():1.);
        p={s.x+d*p.x,s.y+d*p.y,s.z+d*p.z,r};
        Tree::Query<16> q(world,r);
        q.add(Tree::faceCell(p.x,p.y,p.z));
        if(i%4==0)for(int j=0;j<15;j++)q.add(Tree::faceCell(uniform(),uniform(),uniform()));
        std::uint32_t id=0;
        bool more=q.next(id);
        for(std::size_t k=0;k<input.size();k++){
            const Ball f=input[k];
            const double a=p.x-f.x,b=p.y-f.y,c=p.z-f.z;
            if(a*a+b*b+c*c<=(r+f.radius)*(r+f.radius)){
                assert(more&&id==k);
                ++visits;
            }
            if(more&&id==k)more=q.next(id);
        }
        assert(!more);
    }
    input.clear();world.build(input,shape);
    Tree::Query<1> q(world,0.);
    q.add(Tree::faceCell(1.,1.,1.));
    std::uint32_t id=0;
    assert(!q.next(id));
    std::printf("32,000 supports, %zu true intersections, no omissions or duplicates\n",visits);
}
