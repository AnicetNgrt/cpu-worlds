#pragma once
// Whole fresh blocks for the engine and for the towns: `piece fresh x y z spin 1 ROW`; ROW = line (from 0) of the file in PERI_CIV_FRESHFILE (PERI_CIV_FRESH is a number of the renderer's):
//   ring|gardeners|ship  width depth slope-along-the-street slope-away-from-it streets seed [low [bed]]        (terms of Plot in blocks.hpp)
//   family 0 0 0 0 TYPE seed [1]     one house of family.hpp, TYPE 0..23; 1: its earth comes as `yard` lines in the EXTRA file (yards() below; needs ground/patch-1 in civ-city.cpp), not as a plain body
// x y z = middle of the block's front kerb, y = height of the land there; spin 0: front looks to -z, the land may climb to +z.
// The part brings its own ground: level pieces under pads and courts, 10 m deep, and with `bed` the street's bed along the front, so that no gap shows where the land lies lower. Land that lies HIGHER must be cut away by the caller, one `cut` line per piece of levels().
#include "blocks.hpp"
#include "family.hpp"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <thread>
#include <atomic>
#include <array>
namespace civ::fresh {
struct Order {std::string kind;Plot plot;unsigned seed=1;double bed=0;bool unlit=false;std::vector<std::array<double,3>> stays_;};      // bed: metres of ground brought in front of the kerb, for streets that bring none of their own; 0 none
inline std::vector<Order> orders(const std::string& file){
    std::ifstream f(file);if(!f){std::fprintf(stderr,"fresh: cannot open %s\n",file.c_str());std::exit(9);}
    std::vector<Order> all;for(std::string l;std::getline(f,l);){if(l.empty()||l[0]=='#')continue;std::istringstream i(l);Order o;if(!(i>>o.kind>>o.plot.w>>o.plot.d>>o.plot.sx>>o.plot.sz>>o.plot.streets>>o.seed)||(o.kind!="ring"&&o.kind!="gardeners"&&o.kind!="ship"&&o.kind!="family")){std::fprintf(stderr,"fresh: bad line: %s\n",l.c_str());std::exit(9);}if(!(i>>o.plot.low))o.plot.low=0;if(!(i>>o.bed))o.bed=0;o.unlit=l.find(" unlit")!=std::string::npos;{const size_t at=l.find(" open ");if(at!=std::string::npos){std::istringstream w_(l.substr(at+6));std::array<double,3> p_;while(w_>>p_[0]>>p_[1]>>p_[2])o.stays_.push_back(p_);}}all.push_back(o);}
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
    if(o.kind=="family"){auto f=std::make_unique<Family>(o.seed);f->stays=o.stays_;if(!lamps)f->lit=0;else if(o.unlit)f->lit=1e-12;f->dwelling(o.plot.streets);std::copy(f->block,f->block+4,f->brought);return f;}
    auto h=std::make_unique<Blocks>(o.seed);h->stays=o.stays_;h->plot=o.plot;if(!lamps)h->lit=0;else if(o.unlit)h->lit=1e-12;if(o.kind=="ring")h->ringBlock();else if(o.kind=="gardeners")h->gardenBlock();else h->shipBlock();return h;
}
// Earth of a family house for the word `yard`: rectangle, height, and the lines people walk: door to steps, door to door, round the house to the wood and the washing.
struct Yard {double x,z,hx,hz,y;std::vector<std::array<double,4>> walked;};
inline std::vector<Yard> yards(const Blocks& h){
    const double* w=h.brought;std::vector<std::array<double,4>> v;const auto& e=static_cast<const Family&>(h).entries;double x0=1e9,x1=-1e9,z=w[2]+1;
    for(const P& p:e){if(p.y>.6)continue;if(v.size()<4)v.push_back({p.x,p.z,p.x,w[2]});x0=std::min(x0,p.x);x1=std::max(x1,p.x);z=std::max(z,p.z-.9);}
    if(!v.empty()){z=std::min(z,w[2]+2.2);const bool left=x0-w[0]<w[1]-x1;const double s=left?w[0]+1.3:w[1]-1.3;if(x1-x0>1)v.push_back({x0,z,x1,z});v.push_back({left?x0:x1,z,s,z+.8});v.push_back({s,z+.8,s,w[3]-1.4});v.push_back({s,w[3]-1.4,(w[0]+w[1])/2,w[3]-1.1});}
    const auto in=[](double a,double edge,double q){return std::abs(a-edge)<1e-6?a+q*.34:a;};std::vector<Yard> all;for(const Level& l:levels(h)){const double a=in(l.x0,w[0],1),b=in(l.x1,w[1],-1),c=in(l.z0,w[2],1),d=in(l.z1,w[3],-1);if(b-a>.1&&d-c>.1)all.push_back({(a+b)/2,(c+d)/2,(b-a)/2,(d-c)/2,l.y-.012,v});}return all;
}
inline std::vector<Solid> bodies(const Order& o){
    const auto h=raise(o);
    if(o.kind=="family"){      // a terrace of the same stone, its walls leaning in, a kerb round it and trodden earth on top
        const double* w=h->brought;const auto all=levels(*h);double low=1e9;for(const Level& l:all)low=std::min(low,l.y);const double cx=(w[0]+w[1])/2,cz=(w[2]+w[3])/2,hx=(w[1]-w[0])/2,hz=(w[3]-w[2])/2;h->b.loft(low-8,low-.06,{cx,cz,hx+.8,hz+.8},{cx,cz,hx,hz},Ashlar);
        for(const Level& l:all){if(l.y>low+.01)h->b.box(l.x0,l.x1,low-.1,l.y-.06,l.z0,l.z1,Ashlar);const auto in=[](double v,double edge,double s){return std::abs(v-edge)<1e-6?v+s*.34:v;};if(o.plot.low<=0)h->b.box(in(l.x0,w[0],1),in(l.x1,w[1],-1),l.y-.09,l.y-.012,in(l.z0,w[2],1),in(l.z1,w[3],-1),Earth);}
        const double y=h->height(cx,w[2]+.1);for(int e:{0,1}){const double x=e?w[1]-.17:w[0]+.17,z=e?w[3]-.17:w[2]+.17;h->b.box(x-.17,x+.17,low-.1,low+.06,w[2],w[3],Ashlar);h->b.box(w[0]+.34,w[1]-.34,low-.1,(e?low:y)+.05,z-.17,z+.17,Ashlar);}
        const auto* f=static_cast<const Family*>(h.get());Dice s(o.seed*7u+unsigned(o.plot.streets));int ways=0;      // a path of slabs from each front door to the kerb, steps down to land that lies lower, stones along the edges
        for(const P& e:f->entries){if(e.y>.6)continue;++ways;for(double z=e.z;z>w[2]+.5;z-=.62){const double x=e.x+s.of(-.08,.08),q=s.of(.42,.56);h->b.box(x-q,x+q,-.2,.018,z-.27,z+.27,Quarry);}for(int j=0;j<14;++j)h->b.box(e.x-.8,e.x+.8,y-.17*(j+1)-1.4,y-.17*(j+1),w[2]-.32*(j+1),w[2]-.32*j+.02,Ashlar);}
        for(int i=0;i<26;++i){const bool side=s.odds(.6);const double in=s.of(.45,1.1),r=s.of(.05,.15),x=side?(s.odds(.5)?w[0]+in:w[1]-in):s.of(w[0]+.5,w[1]-.5),z=side?s.of(w[2]+.5,w[3]-.5):(s.odds(.5)?w[2]+in:w[3]-in);bool clear=true;for(const P& e:f->entries)clear&=std::abs(x-e.x)>.9||z>e.z;if(clear)h->b.put(Oval,{x,h->height(x,z)+r*.2,z},{r*s.of(.9,1.5),r*.7,r},Quarry,s.of(0,3));}
        return std::move(h->b.all);}
    const int m=o.kind=="ring"||o.kind=="family"?Sand:o.kind=="gardeners"?Earth:Quarry;for(const Level& l:levels(*h))h->b.box(l.x0,l.x1,l.y-10,l.y-.012,l.z0,l.z1,m);if(o.plot.sx==0&&o.bed>0)h->b.box(h->brought[0]-1.5,h->brought[1]+1.5,-10,-.2,h->brought[2]-o.bed,h->brought[2],m);return std::move(h->b.all);      // 12 mm under the finished level: never in one plane with a floor
}
// All rows at once, on up to 8 threads: every block depends on its own row only, so the bodies are the same as one after another.
inline std::vector<std::vector<Solid>> everybody(const std::vector<Order>& all){
    std::vector<std::vector<Solid>> made(all.size());std::atomic<size_t> next{0};const auto work=[&]{for(size_t i;(i=next++)<all.size();)made[i]=bodies(all[i]);};
    const size_t n=std::min({all.size(),size_t(8),size_t(std::max(1u,std::thread::hardware_concurrency()))});std::vector<std::thread> crew;for(size_t i=1;i<n;++i)crew.emplace_back(work);work();for(auto& t:crew)t.join();return made;
}
}
