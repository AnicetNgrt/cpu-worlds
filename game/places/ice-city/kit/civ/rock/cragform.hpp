#pragma once
// The crags of this program by seed: a maker carves its streets and halls out of the very rock that is drawn.
#include "crag.hpp"
#include "ground.hpp"
#include <functional>
#include <map>
#include <memory>
#include <mutex>
namespace civ::rock {
inline std::shared_ptr<Crag> cragOf(unsigned seed){
    static std::mutex one;static std::map<std::string,std::shared_ptr<Crag>> all;std::lock_guard<std::mutex> hold(one);auto& q=all[siteKey(seed)];
    if(!q){const double a=(seed*2654435761u>>8&1023)/1023.,b=(seed*2246822519u>>9&1023)/1023.;std::function<double(double,double)> ice;if(!site().ground.empty()){const auto g=std::make_shared<Record>(Record::open());ice=[g](double x,double z){return g->at(x,z);};}q=std::make_shared<Crag>(seed,360+150*a,270+150*b,ice);}
    return q;
}
}
