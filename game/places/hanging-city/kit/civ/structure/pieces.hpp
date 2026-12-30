#pragma once
#include "mega-city.hpp"
namespace civ {
inline std::vector<Copy> pieces(HouseKit& kit,const std::string& name,P at,double spin,double size,unsigned seed){if(isMega(name))return megaPieces(kit,name,at,spin,size,seed);return hungPieces(kit,name,at,spin,size,seed);}
}
