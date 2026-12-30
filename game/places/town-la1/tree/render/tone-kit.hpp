#pragma once
// The kit's materials (civ/structure/bodies.hpp) through the one building colour. A look that is already drawn (joints, stains, wear, near or stored) keeps all of that:
// only its base colour is exchanged, by the ratio new to old. So near and far stay the same thing, and light, reflections and bounced light take the same colour.
// Include behind civ/structure/bodies.hpp and wall.hpp.
#include "tone-building.hpp"
namespace building {
inline const Site& here(){static const Site s=[]{Site q;const char* e=std::getenv("PERI_CIV_TONE");if(e&&*e&&!read(e,q)){std::fprintf(stderr,"bad PERI_CIV_TONE: %s\n",e);std::exit(2);}return q;}();return s;}
inline C ground(){const Stone& r=stone(here().rock);return mix(r.cut,r.skin,.35*(.4+here().age));}      // Weather::stone of the place
inline int partOf(int mat){switch(mat){case civ::WallLow:case civ::WallUp:case civ::Lime:case civ::Sand:case civ::Rock:case civ::Ashlar:case civ::Quarry:return Wall;case civ::Granite:return Dressing;case civ::Ochre:case civ::Rose:case civ::Pale:case civ::Sage:case civ::White:case civ::Plaster:case civ::Clay:case civ::Bone:case civ::Tuff:return Plastered;case civ::Brick:return Bricks;
    case civ::Timber:case civ::Bark:return Frame;case civ::Coat:return Door;case civ::Wool:case civ::Indigo:case civ::Saffron:case civ::Olive:return building::Cloth;case civ::Pave:return building::Pave;default:return -1;}}
inline C old(int mat){const C s=ground();switch(mat){case civ::Lime:return mix(s,{.58,.55,.485},.55);case civ::Quarry:return mix(s,{.33,.30,.25},.5);case civ::Granite:return {.225,.225,.215};case civ::Ochre:return {.53,.36,.17};case civ::Rose:return {.47,.255,.185};case civ::Pale:return {.62,.59,.50};case civ::Sage:return {.34,.375,.285};
    case civ::White:return {.66,.64,.585};case civ::Plaster:return mix(s*1.25,{.62,.44,.30},.4);case civ::Clay:return {.40,.215,.130};case civ::Bone:return {.575,.50,.385};case civ::Tuff:return {.375,.335,.27};case civ::Brick:return {.31,.13,.08};case civ::Timber:return {.345,.260,.180};case civ::Bark:return {.215,.180,.145};case civ::Coat:return {.70,.19,.035};
    case civ::Wool:return {.52,.46,.37};case civ::Indigo:return {.075,.11,.19};case civ::Saffron:return {.47,.235,.075};case civ::Olive:return {.20,.21,.11};case civ::Pave:return mix(s,{.255,.250,.235},.58);default:return s;}}
// house: one number a house. key: this part or copy. way: street paving and its edge stones.
template<class P> inline P dressed(P c,int mat,unsigned house,unsigned key,bool way=false){
    const Site& s=here();if(!s.on)return c;const int part=way?int(building::Pave):partOf(mat);if(part<0)return c;const C from=old(way?int(civ::Pave):mat);
    // plaster, clay and cloth of one house in up to three colours: the kit's own name is a second number, so what was two colours stays two
    const unsigned who=part==Plastered&&(mat==civ::White||mat==civ::Pale||mat==civ::Bone)?house*5u+3u:part==building::Cloth?house*31u+unsigned(mat):house;
    C to=coat(s,part,who,0,part==Frame?key:house).c;static const double worn=[]{const char* e=std::getenv("PERI_CIV_PAVEWORN");return e?std::clamp(std::atof(e),0.,.8):0.;}();if(worn>0&&part==building::Pave){to.x*=1-worn*.90;to.y*=1-worn;to.z*=1-worn*1.12;}const auto k=[](double a,double b){return std::clamp(a/std::max(b,.01),.08,6.);};
    return P{std::min(.88,double(c.x)*k(to.x,from.x)),std::min(.88,double(c.y)*k(to.y,from.y)),std::min(.88,double(c.z)*k(to.z,from.z))};}
}
