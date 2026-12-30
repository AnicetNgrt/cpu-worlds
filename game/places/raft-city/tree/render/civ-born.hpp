#pragma once
// The city of a place is built once. While the place is loaded its own kit holds every part, so the forms made from the same city (plants, people, cloth) read it there instead of building it again.
#include <chrono>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>
namespace civ {
struct Laps {std::chrono::steady_clock::time_point at=std::chrono::steady_clock::now();std::string said;
    void start(){at=std::chrono::steady_clock::now();said.clear();}
    void lap(const std::string& name){const auto now=std::chrono::steady_clock::now();char b[96];std::snprintf(b,sizeof b,"%s %.2f, ",name.c_str(),std::chrono::duration<double>(now-at).count());said+=b;at=now;}};
static Laps& laps(){static Laps l;return l;}
struct LapsBegin {LapsBegin(){laps().start();}};
struct Born {std::string name;unsigned seed=0;const HouseKit* kit=nullptr;std::vector<Copy> made;};      // valid only while the place is being loaded
static Born& born(){static Born b;return b;}
struct CityOnce {
    std::unique_ptr<HouseKit> own;const HouseKit* kit;std::vector<Copy> made;
    CityOnce(const std::string& name,unsigned seed){const Born& b=born();if(b.kit&&b.name==name&&b.seed==seed){kit=b.kit;made=b.made;return;}
        own=std::make_unique<HouseKit>(1);made=isMega(name)?greatPieces(*own,name,{0,0,0},0,1,seed):hungPieces(*own,name,{0,0,0},0,1,seed);kit=own.get();}
};
}
