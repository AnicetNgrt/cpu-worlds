#pragma once
// Moon workspace only: the engine asks here for every line `piece NAME ...`; the moon houses are in civ/styles (af68ac646ef02ed92, kit-styles-1).
#include "civ/styles/pieces.hpp"
namespace civ { inline std::vector<Copy> pieces(HouseKit& kit,const std::string& name,P at,double spin,double size,unsigned seed){return styles::pieces(kit,name,at,spin,size,seed);} }
