#pragma once
// Beds of a place that floats at another world (PERI_CIV_RINGBEDS=file). They are kept as if they stood high over the ocean planet, with the axes they have
// at home, so that a view of them is the same view, only shifted. Soil and plants are imported: each bed names the land its plants come from.
#include "civ-ground.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unordered_map>
namespace peri::civ::ring {
struct Shift {double v[3];double middle[3];double reach;};
inline Shift& stored(){static Shift s{};return s;}
inline bool& ready(){static bool on=false;return on;}
inline const Shift* shift(){return ready()?&stored():nullptr;}
inline std::unordered_map<uint64_t,D3>& sources(){static std::unordered_map<uint64_t,D3> m;return m;}
inline ClimateMap& before(){static ClimateMap m=nullptr;return m;}
inline bool donor(const Bed& b,D3& p){const auto i=sources().find(b.w.bed);if(i!=sources().end()){p=i->second;return true;}return before()?before()(b,p):false;}
inline bool load(Growth& g,const char* file,std::string& why,const char* what="ring"){
    if(!file||!*file)return true;std::FILE* f=std::fopen(file,"r");if(!f){why="cannot read the ring's beds";return false;}
    char word[16];bool good=true,moved=false;int n=0;double v[24];const auto read=[&](int k){for(int i=0;i<k;i++)if(std::fscanf(f,"%lf",v+i)!=1)return false;return true;};
    while(good&&std::fscanf(f,"%15s",word)==1){
        if(!std::strcmp(word,"shift")){if((good=read(7))){moved=true;auto& s=stored();for(int i=0;i<3;i++)s.v[i]=v[i],s.middle[i]=v[3+i];s.reach=v[6];}}
        else if(!std::strcmp(word,"bed")){                      // number | middle, up, long axis | half sizes | depth headroom water care rain | land its plants come from
            unsigned long long id;if(!(good=std::fscanf(f,"%llu",&id)==1&&read(19)))break;WorldPatch w{};
            w.part=w.bed=id;w.origin={v[0],v[1],v[2]};w.normal=unit(D3{v[3],v[4],v[5]});w.u=unit(D3{v[6],v[7],v[8]});w.v=cross(w.normal,w.u);
            w.depth=float(v[11]);w.headroom=float(v[12]);w.water=float(v[13]);w.care=float(v[14]);w.rain=float(v[15]);w.side=.12;w.count=4;w.kind=0;
            for(int e=0;e<4;++e){w.sides[e]=.15;w.outline[e][0]=(e==1||e==2)?v[9]:-v[9];w.outline[e][1]=e<2?-v[10]:v[10];}
            sources()[id]={v[16],v[17],v[18]};if(g.bed(w)>=0)++n;
        }else if(!std::strcmp(word,"plan")){                     // number | mode, metres between rows, in the row, height (civ::Plan)
            unsigned long long id;if(!(good=std::fscanf(f,"%llu",&id)==1&&read(4)))break;plans()[id]={int(v[0]),float(v[1]),float(v[2]),float(v[3])};
        }else good=false;
    }
    std::fclose(f);if(!good){why="bad line in the ring's beds";return false;}
    if(climateMap()!=donor){before()=climateMap();registerClimate(donor);}if(moved||std::strcmp(what,"ship"))ready()=true;std::fprintf(stderr,"PERI_CIV %s: %d beds with imported soil\n",what,n);return true;
}
}
