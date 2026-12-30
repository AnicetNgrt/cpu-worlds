#pragma once
// Stand-in for the houses agent's pieces.hpp until his next kit: every name goes to the cultures.
#include "civ/styles/pieces.hpp"
namespace civ {inline std::vector<Copy> pieces(HouseKit& kit,const std::string& name,P at,double spin,double size,unsigned seed){return styles::pieces(kit,name,at,spin,size,seed);}}
