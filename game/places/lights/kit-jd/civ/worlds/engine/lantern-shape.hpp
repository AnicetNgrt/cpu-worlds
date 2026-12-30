#pragma once
// Which form a shop's lantern has. Shared by letters.hpp, which draws it, and glow-place.cpp, which sees to it that neighbours differ.
namespace civ::glow {
enum Trade {FishShop,Bakery,Fruit,ClothShop,Parts,Tea,Healer,trades};
enum LampShape {Plain,Fish,Loaf,Strips,Gear,Bottle,Tall,Round,lampShapes};
inline const char* const lampName[trades]={"lamp-fish","lamp-bakery","lamp-fruit","lamp-cloth","lamp-parts","lamp-tea","lamp-healer"};
inline double chance(unsigned a,unsigned b){unsigned h=a*374761393u+b*668265263u;h=(h^h>>13)*1274126177u;h^=h>>16;return h/4294967296.;}
inline int lampShape(unsigned id,int trade){const double a=chance(id,980);if(a<.24)return Plain;const bool papery=trade==FishShop||trade==Bakery||trade==Fruit||trade==Tea;if(papery&&a<.42)return chance(id,981)<.5?Round:Tall;const int own[trades]={Fish,Loaf,Round,Strips,Gear,Tall,Bottle};return own[trade];}
}
