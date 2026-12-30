#pragma once
#include <cstddef>
#include <cstdlib>
#include <cstring>
// Call exactly once on the process owner before peri_rt_create. The host can
// also fill this ten-slot array directly from its established public map paths.
extern "C" int peri_rt_assets(const char*const*,const std::size_t*,std::size_t);
inline bool peri_bind_assets(){
    const char* keys[]={"PERI_RATTLE_SKY","PERI_CRUST","PERI_INCISION","PERI_BIOSPHERE","PERI_ISLES",
        "PERI_RATTLE_TRANSIT","PERI_RATTLE_CITY","PERI_RATTLE_WAYS","PERI_RATTLE_AIR","PERI_RATTLE_GAS"};
    const char* names[10]={};
    std::size_t sizes[10]={};
    for(int i=0;i<10;++i){
        names[i]=std::getenv(keys[i]);
        if(names[i])sizes[i]=std::strlen(names[i]);
    }
    return peri_rt_assets(names,sizes,10)==1;
}
