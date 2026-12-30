#pragma once
#include "fauna-sites.hpp"
#if defined(PERI_CIVIC) && __has_include("civ-places.hpp")
#include "civ-places.hpp"
#include <vector>
#endif

namespace peri::fauna::space {
#if defined(PERI_CIVIC) && __has_include("civ-places.hpp")
// A navigation aim can be on a terrace hundreds of metres away from
// the town's centre. Source the same body-fixed sphere as selection
// and occlusion. A view's choice of the nearest place must not change
// the animals on another pilot's route.
struct BuiltWorld {
    struct Sphere {D centre;double radius;};
    std::vector<Sphere> areas[5];
    bool complete=false;
    static bool installed(){
        const char* cities=std::getenv("PERI_CIV_PLACES");
        const char* flag="1";
        return cities&&*cities&&flag&&!std::strcmp(flag,"1");
    }
    BuiltWorld(){
        double xyz[3],radius;
        int body;
        for(int i=0;::civcity::placeAt(i,body,xyz,radius);++i){
            D p{xyz[0],xyz[1],xyz[2]};
            if(body<0||body>=5||!std::isfinite(p.sq())||!std::isfinite(radius)||!(radius>0.)){
                complete=false;
                return;
            }
            areas[body].push_back({p,radius});
            complete=true;
        }
    }
    bool covers(int body,D centre,double reach)const{
        for(auto& site:areas[body]){
            double span=site.radius+reach;
            if((site.centre-centre).sq()<=span*span)return true;
        }
        return false;
    }
};
#endif
inline bool reserved(int body,D p,double reach){
#if defined(PERI_CIVIC) && __has_include("civ-places.hpp")
    static const bool listed=BuiltWorld::installed();
    // ready() is the publisher's acquire barrier. Do not retain a
    // partially enumerated list, or initiate a city build on a draw.
    if(listed&&::civcity::ready()){
        static const BuiltWorld snapshot;
        if(snapshot.complete)return snapshot.covers(body,p,reach);
    }
#endif
    // The standalone landscape tester has no place archive.
    return built(body,p,reach);
}
}
