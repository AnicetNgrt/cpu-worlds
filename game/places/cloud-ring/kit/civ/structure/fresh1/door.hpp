#pragma once
// Whole fresh blocks for the engine and for the towns: `piece fresh x y z spin 1 ROW`; ROW = line (from 0) of the file in PERI_CIV_FRESHFILE (PERI_CIV_FRESH is a number of the renderer's):
//   ring|gardeners|ship  width depth slope-along-the-street slope-away-from-it streets seed [low [bed]]        (terms of Plot in blocks.hpp)
// x y z = middle of the block's front kerb, y = height of the land there; spin 0: front looks to -z, the land may climb to +z.
// The part brings its own ground: level pieces under pads and courts, 10 m deep, and with `bed` the street's bed along the front, so that no gap shows where the land lies lower. Land that lies HIGHER must be cut away by the caller, one `cut` line per piece of levels().
#include "blocks.hpp"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <thread>
#include <atomic>
namespace civ::fresh {
struct Order {std::string kind;Plot plot;unsigned seed=1;double bed=0;};      // bed: metres of ground brought in front of the kerb, for streets that bring none of their own; 0 none
inline std::vector<Order> orders(const std::string& file){
    std::ifstream f(file);if(!f){std::fprintf(stderr,"fresh: cannot open %s\n",file.c_str());std::exit(9);}
    std::vector<Order> all;for(std::string l;std::getline(f,l);){if(l.empty()||l[0]=='#')continue;std::istringstream i(l);Order o;if(!(i>>o.kind>>o.plot.w>>o.plot.d>>o.plot.sx>>o.plot.sz>>o.plot.streets>>o.seed)||(o.kind!="ring"&&o.kind!="gardeners"&&o.kind!="ship")){std::fprintf(stderr,"fresh: bad line: %s\n",l.c_str());std::exit(9);}if(!(i>>o.plot.low))o.plot.low=0;if(!(i>>o.bed))o.bed=0;all.push_back(o);}
    return all;
}
struct Level {double x0,x1,z0,z1,y;};                               // a level rectangle of finished ground
inline std::vector<Level> levels(const Blocks& h){                   // the brought ground on a grid of half metres and of all edges between levels, equal neighbours joined
    const double* o=h.brought;std::vector<double> gx{o[0],o[1]},gz{o[2],o[3]};for(double x=o[0]+.5;x<o[1];x+=.5)gx.push_back(x);for(double z=o[2]+.5;z<o[3];z+=.5)gz.push_back(z);for(const Pad& p:h.pads){for(double x:{p.x0,p.x1})if(x>o[0]&&x<o[1])gx.push_back(x);for(double z:{p.z0,p.z1})if(z>o[2]&&z<o[3])gz.push_back(z);}
    for(auto* g:{&gx,&gz}){std::sort(g->begin(),g->end());g->erase(std::unique(g->begin(),g->end(),[](double a,double c){return c-a<1e-6;}),g->end());}
    const int X=int(gx.size())-1,Z=int(gz.size())-1;std::vector<int> y(size_t(X)*size_t(Z));std::vector<char> used(y.size(),0);const auto id=[&](int i,int k){return size_t(k)*size_t(X)+size_t(i);};
    for(int k=0;k<Z;++k)for(int i=0;i<X;++i)y[id(i,k)]=int(std::lround(h.height((gx[size_t(i)]+gx[size_t(i)+1])/2,(gz[size_t(k)]+gz[size_t(k)+1])/2)/.02));
    std::vector<Level> all;for(int k=0;k<Z;++k)for(int i=0;i<X;++i){if(used[id(i,k)])continue;const int v=y[id(i,k)];int e=i;while(e<X&&!used[id(e,k)]&&y[id(e,k)]==v)++e;int f=k+1;for(;f<Z;++f){bool same=true;for(int q=i;same&&q<e;++q)same=!used[id(q,f)]&&y[id(q,f)]==v;if(!same)break;}for(int b=k;b<f;++b)for(int q=i;q<e;++q)used[id(q,b)]=1;all.push_back({gx[size_t(i)],gx[size_t(e)],gz[size_t(k)],gz[size_t(f)],v*.02});}
    return all;
}
inline std::unique_ptr<Blocks> raise(const Order& o,bool lamps=true){      // lamps false: about a third faster, for tests of the bodies alone; not for pictures
    auto h=std::make_unique<Blocks>(o.seed);h->plot=o.plot;if(!lamps)h->lit=0;if(o.kind=="ring")h->ringBlock();else if(o.kind=="gardeners")h->gardenBlock();else h->shipBlock();return h;
}
inline std::vector<Solid> bodies(const Order& o){
    const auto h=raise(o);const int m=o.kind=="ring"?Sand:o.kind=="gardeners"?Earth:Quarry;for(const Level& l:levels(*h))h->b.box(l.x0,l.x1,l.y-10,l.y-.012,l.z0,l.z1,m);if(o.plot.sx==0&&o.bed>0)h->b.box(h->brought[0]-1.5,h->brought[1]+1.5,-10,-.2,h->brought[2]-o.bed,h->brought[2],m);return std::move(h->b.all);      // 12 mm under the finished level: never in one plane with a floor
}
// All rows at once, on up to 8 threads: every block depends on its own row only, so the bodies are the same as one after another.
inline std::vector<std::vector<Solid>> everybody(const std::vector<Order>& all){
    std::vector<std::vector<Solid>> made(all.size());std::atomic<size_t> next{0};const auto work=[&]{for(size_t i;(i=next++)<all.size();)made[i]=bodies(all[i]);};
    const size_t n=std::min({all.size(),size_t(8),size_t(std::max(1u,std::thread::hardware_concurrency()))});std::vector<std::thread> crew;for(size_t i=1;i<n;++i)crew.emplace_back(work);work();for(auto& t:crew)t.join();return made;
}
}
