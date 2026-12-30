#pragma once
#include "assets81.hpp"
#include <cstdint>
// Use this overload instead of peri_bind_assets() when the authoritative
// 385 × 193 annual climate grid is already available in host memory.
inline bool peri_bind_assets_with_climate(const std::uint32_t* grid,std::size_t count,const char* atlas){
    if (!grid || count!=385u*193u)return false;
    const char* keys[]={"PERI_RATTLE_SKY","PERI_CRUST","PERI_INCISION","PERI_BIOSPHERE","PERI_ISLES",
        "PERI_RATTLE_TRANSIT","PERI_RATTLE_CITY","PERI_RATTLE_WAYS","PERI_RATTLE_AIR","PERI_RATTLE_GAS"};
    const char* names[11]={};
    std::size_t sizes[11]={};
    for(int i=0;i<10;++i){
        names[i]=std::getenv(keys[i]);
        if(names[i])sizes[i]=std::strlen(names[i]);
    }
    if(atlas){names[0]=atlas;sizes[0]=std::strlen(atlas);}
    names[10]=reinterpret_cast<const char*>(grid);
    sizes[10]=count*sizeof(*grid);
    return peri_rt_assets(names,sizes,11)==1;
}
