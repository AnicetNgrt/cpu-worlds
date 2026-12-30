#pragma once
// works_tonight.hpp: great works, small bridges and the cooling tower for a place whose plan does not name them. Everything is read from one file, PERI_CIV_WORKSFILE; without it nothing happens.
//   great NAME x underside z spin        counts only with PERI_CIV_GREATS=1
//   bridge (14 numbers, small_word.hpp)  way N M | wall N | block N      count only with PERI_CIV_SMALLBRIDGES=1: way N of the place is read as way M, wall N and block N are left out (from 0)
//   tower (5 numbers)                    counts only with PERI_CIV_COOLING=1
#include "smallbridge/slope_word.hpp"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include "smallbridge/small_word.hpp"
namespace civ {
struct WorksFile {
    struct Great {std::string name;P at;double spin;};
    std::vector<Great> great;
    std::vector<std::array<double,14>> bridge;
    std::vector<std::array<double,5>> tower;
    std::unordered_map<int,int> way;
    std::unordered_set<int> wall,block;
    std::string fault;
    int ways=-1,walls=-1;
    std::array<double,8> kept{};
    static bool on(const char* name){
        const char* v=std::getenv(name);
        return v&&*v=='1';
    }
    WorksFile(){
        const char* name=std::getenv("PERI_CIV_WORKSFILE");
        if(!name||!*name)return;
        const bool greats=on("PERI_CIV_GREATS"),bridges=on("PERI_CIV_SMALLBRIDGES"),cooling=on("PERI_CIV_COOLING");
        if(!greats&&!bridges&&!cooling)return;
        std::FILE* f=std::fopen(name,"r");
        if(!f){
            fault=std::string("cannot open ")+name;
            return;
        }
        char what[32],who[32];
        while(std::fscanf(f,"%31s",what)==1){
            const std::string k=what;
            double v[14]{};
            const int n=k=="great"?4:k=="bridge"?14:k=="tower"?5:k=="way"?2:k=="wall"||k=="block"?1:0;
            bool good=n>0&&(k!="great"||std::fscanf(f,"%31s",who)==1);
            for(int i=0;i<n&&good;++i)good=std::fscanf(f,"%lf",v+i)==1;
            if(!good){
                fault="bad line "+k+" in "+name;
                break;
            }
            if(k=="great"){
                if(greats)great.push_back({who,{v[0],v[1],v[2]},v[3]});
            }else if(k=="tower"){
                if(cooling)tower.push_back({v[0],v[1],v[2],v[3],v[4]});
            }else if(!bridges)continue;
            else if(k=="bridge"){
                std::array<double,14> b;
                for(int i=0;i<14;++i)b[size_t(i)]=v[i];
                bridge.push_back(b);
            }else if(k=="way")way[int(v[0])]=int(v[1]);
            else if(k=="wall")wall.insert(int(v[0]));
            else block.insert(int(v[0]));
        }
        std::fclose(f);
    }
    // Takes out the stand-in beams of the bridges; a way that is read as another gets that one's surface.
    template<class Blocks,class Kinds> void clear(Blocks& blocks,Kinds& kinds)const{
        if(!block.empty()){
            Blocks rest;
            for(size_t i=0;i<blocks.size();++i)if(!block.count(int(i)))rest.push_back(blocks[i]);
            blocks=std::move(rest);
        }
        for(const auto& q:way){
            kinds.erase(q.first);
            if(!kinds.count(q.second))continue;
            const int kind=kinds.at(q.second);
            kinds[q.first]=kind;
        }
    }
    void build(HouseKit& kit,Build& all)const{
        for(const auto& b:bridge)placeBridge(kit,all,b.data(),{3875.16,0,-2618.62});
        for(const auto& t:tower)placeTower(kit,all,t.data());
        if(!bridge.empty()||!tower.empty())std::fprintf(stderr,"PERI_CIV: works file: %zu small bridges, %zu towers\n",bridge.size(),tower.size());
    }
    void nextWay(double* v){
        ++ways;
        if(way.count(ways))for(int i=0;i<8;++i)v[i]=kept[size_t(i)];
        else for(int i=0;i<8;++i)kept[size_t(i)]=v[i];
    }
    bool nextWall(){
        ++walls;
        return !wall.count(walls);
    }
};
}
