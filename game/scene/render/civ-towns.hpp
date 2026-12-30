#pragma once
#include "civ-load.hpp"
#include "civ-deck.hpp"
#include "civ-ring.hpp"
#include <vector>
#include "traffic.hpp"
namespace peri::civ {
#ifdef CIV_LOAD_FILL
inline bool plantTowns(const char* place,const char* beds,const World* world,const std::vector<const char*>& others,std::string& why,const std::vector<const char*>& theirs={}){plantedFrom()=place?place:"";
    auto* g=new Growth;if(!fill(g,place,beds,world,why)){delete g;return false;}
    for(size_t k=0;k<others.size();++k){const char* own=k<theirs.size()?theirs[k]:nullptr;std::string bad;const bool good=fill(g,others[k],own,own?world:nullptr,bad);if(!good&&own){why=bad;delete g;return false;}if(!good)std::fprintf(stderr,"PERI_CIV: wild plants not kept out everywhere: %s\n",bad.c_str());}      // no climbers there, only closed ground
    if(!deck::load(*g,std::getenv("PERI_CIV_DECK"),why)||!ring::load(*g,std::getenv("PERI_CIV_RINGBEDS"),why)||!ring::load(*g,std::getenv("PERI_CIV_SHIPBEDS"),why,"ship")){delete g;return false;}
    if(peri::traffic::on())for(const auto& q:peri::traffic::clearings(0)){      // PERI_TRAFFIC: no wild plant roots on a landing field or its ramp
        Floor f;f.o={q.at[0],q.at[1],q.at[2]};f.n={q.up[0],q.up[1],q.up[2]};f.v={q.ahead[0],q.ahead[1],q.ahead[2]};f.u=cross(f.v,f.n);f.low=-26;f.high=.5;f.radius=q.square?0:q.radius;if(q.square){const double r=q.radius,box[4][2]={{-r,-r},{r,-r},{r,r},{-r,r}};f.count=4;for(int i=0;i<4;++i)for(int k=0;k<2;++k)f.side[i][k]=box[i][k];}g->floor(f);
        f.radius=0;f.count=4;const double side[4][2]={{-3,0},{3,0},{3,q.ramp},{-3,q.ramp}};for(int i=0;i<4;++i)for(int k=0;k<2;++k)f.side[i][k]=side[i][k];g->floor(f);}
    g->close();if(publish(g)){if(afterPlanting())afterPlanting()();return true;}why="a town is already planted";delete g;return false;
}
#else
inline bool plantTowns(const char* place,const char* beds,const World* world,const std::vector<const char*>&,std::string& why,const std::vector<const char*>& ={}){return plant(place,beds,world,why);}
#endif
}
