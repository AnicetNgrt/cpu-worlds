#include "../scene/render/civ-extent.hpp"
#include <cassert>
#include <cstdio>
#include <random>
#include <vector>

namespace {
struct P {
    double x,y,z;
    P operator-(P q)const{return {x-q.x,y-q.y,z-q.z};}
    double size()const{return std::sqrt(x*x+y*y+z*z);}
};
struct Packet {
    float d[3][16]{};
    void put(int i,P p,double scale=1){
        const double s=scale/p.size();
        d[0][i]=float(p.x*s);d[1][i]=float(p.y*s);d[2][i]=float(p.z*s);
    }
};
using namespace civ::extent;
struct Box {P lo,hi;};
struct Shapes {
    std::vector<Box> node,all;
    static Box around(Box b){return b;}
};
struct Part {Box box;};
struct Place {
    struct {struct {struct {std::vector<Part> part;} f;} lib;} kit;
    int root=0;
    std::vector<Box> hollows;
    P outside(P p)const{return p;}
};
struct View {
    Place at;
    Shapes* forms;
    P eye{};
    double scale=1000;
    bool probe=false,test=false;
};
void combined(){
    View v{};
    const Box wall{{-2,-1,50},{2,1,55}},glass{{-7,1,51},{-6,2,52}};
    const Box tree{{4,-6,50},{5,-4,52}},outside{{10,4,50},{11,5,51}};
    v.at.kit.lib.f.part={{wall},{glass}};
    Shapes forms{{tree},{tree,outside}};
    v.forms=&forms;
    Cone cone;
    prepare(cone,v,1,1);
    Packet rays;
    for(int i=0;i<16;++i)rays.put(i,{-1,0,0});
    assert(cone.misses(rays,16));
    for(Box b:{wall,glass,tree,outside}){
        rays.put(12,b.lo);
        assert(!cone.misses(rays,16));
        rays.put(12,b.hi);
        assert(!cone.misses(rays,16));
    }
    // A changed pose gets a new envelope even if the core tree is fixed.
    forms.all.back()={{20,-4,51},{21,-3,52}};
    for(int i=0;i<16;++i)rays.put(i,forms.all.back().lo);
    assert(cone.misses(rays,16));
    prepare(cone,v,1,1);
    assert(!cone.misses(rays,16));
    for(int i=0;i<16;++i)rays.put(i,{-1,0,0});
    v.probe=true;
    prepare(cone,v,1,1);
    assert(!cone.misses(rays,16));
    v.probe=false;
    v.at.hollows.push_back(wall);
    prepare(cone,v,1,1);
    assert(!cone.misses(rays,16));
    v.at.hollows.clear();
    forms.node.clear();
    prepare(cone,v,1,1);
    assert(!cone.misses(rays,16));
}
void boundaries(){
    auto identity=[](P p){return p;};
    Bounds box;
    Cone cone;
    Packet r;
    for(int i=0;i<16;++i)r.put(i,{1,0,0});
    cone.set(box,P{},900,identity);
    assert(!cone.misses(r,16));
    box.add(P{-2,-1,-1},P{2,1,1});
    cone.set(box,P{},900,identity);
    assert(!cone.misses(r,16));
    for(P eye: {P{100,0,0},P{0,-100,0},P{0,0,100}}){
        cone.set(box,eye,900,identity);
        for(int n=1;n<=16;++n){
            assert(cone.misses(r,n));
            for(int i=0;i<n;++i){
                r.put(i,P{2,1,1}-eye);
                assert(!cone.misses(r,n));
                r.put(i,{1,0,0});
            }
        }
    }
    box.add(P{10,0,0},P{-10,1,1});
    cone.set(box,P{100,0,0},900,identity);
    assert(!cone.misses(r,16));
}
void rotations(){
    std::mt19937 gen(78147);
    std::uniform_real_distribution<double> draw(-1,1);
    Packet r;
    int kept=0;
    for(int i=0;i<30000;++i){
        const double yaw=draw(gen)*4,pitch=draw(gen)*4;
        const double c=std::cos(yaw),s=std::sin(yaw),u=std::cos(pitch),v=std::sin(pitch);
        auto turn=[&](P p){
            const double z=p.y*v+p.z*u;
            return P{p.x*c-z*s,p.y*u-p.z*v,p.x*s+z*c};
        };
        const double size=std::exp(draw(gen)*7);
        auto point=[&]{return P{size*draw(gen),size*draw(gen),size*draw(gen)};};
        const P a=point(),b=point(),eye{30*size*draw(gen),30*size*draw(gen),30*size*draw(gen)};
        Bounds box;
        box.add(a,a);
        box.add(b,b);
        Cone cone;
        cone.set(box,eye,900,turn);
        if(cone.margin==0)continue;
        ++kept;
        for(int j=0;j<16;++j)r.put(j,point());
        for(int j=0;j<8;++j){
            const P corner{j&1?a.x:b.x,j&2?a.y:b.y,j&4?a.z:b.z};
            const int n=1+int(gen()%16),k=int(gen()%n);
            r.put(k,turn(corner-eye),std::exp(draw(gen)*12));
            assert(!cone.misses(r,n));
            r.put(k,point());
        }
    }
    assert(kept>20000);
}
}
int main(){
    combined();
    boundaries();
    rotations();
    std::puts("Perspective bounds, partial packets, corner rays and rotations passed");
}
