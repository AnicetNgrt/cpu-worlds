#pragma once
// WHICH HOUSE IS THIS WALL? A town can be one single piece of the kit; then every wall has the same owner. Builders that want houses told apart write each house here while the plan is made.
//   lots().put(x,y,z,turn,hx,high,hz,number)     middle of the foot, half width along its front, height, half depth
#include <cmath>
#include <mutex>
#include <unordered_map>
#include <vector>
#define CIV_LOTS 1
namespace civ {
struct Lots {
    struct Lot {double x,y,z,c,s,hx,high,hz;unsigned number;};
    std::vector<Lot> all;std::unordered_map<long long,std::vector<int>> at;std::mutex door;
    static long long cell(double x,double z){return (long long)std::floor(x/16)*1000003+(long long)std::floor(z/16);}
    void put(double x,double y,double z,double turn,double hx,double high,double hz,unsigned number){
        std::lock_guard<std::mutex> hold(door);const double r=std::hypot(hx,hz)+1;all.push_back({x,y,z,std::cos(turn),std::sin(turn),hx,high,hz,number});
        for(double a=std::floor((x-r)/16)*16;a<=x+r;a+=16)for(double b=std::floor((z-r)/16)*16;b<=z+r;b+=16)at[cell(a+8,b+8)].push_back(int(all.size())-1);
    }
    unsigned of(double x,double y,double z)const{      // 0: no house. The nearest one if two touch
        const auto f=at.find(cell(x,z));if(f==at.end())return 0;double least=.75;unsigned r=0;for(int i:f->second){const Lot& l=all[size_t(i)];if(y<l.y-1||y>l.y+l.high+4)continue;const double a=x-l.x,b=z-l.z,u=std::abs(a*l.c-b*l.s)-l.hx,v=std::abs(a*l.s+b*l.c)-l.hz,e=std::max(u,v);if(e<least){least=e;r=l.number;}}return r;
    }
};
inline Lots& lots(){static Lots l;return l;}
}
