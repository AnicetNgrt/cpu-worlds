// The closed ground of one town for a program that only asks where a wild tree may stand: the areas of civ::Growth in a third of the room, the same test.
// Places lie within 10 micrometres of the original. An area over 200 cells of the grid, a ship's hull or a whole deck, stands in a list of its own.
#pragma once
#include <algorithm>
#include <memory>
#include <vector>
#include "civ-ground.hpp"
namespace peri::civ {
class ClosedGround {
    static constexpr double unit_=1e-5;                         // m
    struct Area {int32_t o[3];float u[3],v[3],low,high,radius;uint32_t side:28,count:4;bool flip,box;};      // side: where its corners begin; a box has only half its width and depth
    D3 base;std::vector<Area> areas;std::vector<float> corner;std::vector<uint32_t> list,large,first;std::vector<uint64_t> cell;std::unique_ptr<Growth> town;
    Floor open(const Area& a)const{
        Floor f;f.o=base+D3{a.o[0]*unit_,a.o[1]*unit_,a.o[2]*unit_};f.u={a.u[0],a.u[1],a.u[2]};f.v={a.v[0],a.v[1],a.v[2]};f.n=cross(f.u,f.v)*(a.flip?-1.:1.);
        f.low=a.low;f.high=a.high;f.radius=a.radius;f.count=a.count;const float* c=corner.data()+a.side;
        if(a.box){const double x=c[0],y=c[1],s[4][2]={{-x,-y},{x,-y},{x,y},{-x,y}};std::copy(&s[0][0],&s[0][0]+8,&f.side[0][0]);}
        else for(int i=0;i<a.count;i++)for(int k=0;k<2;k++)f.side[i][k]=c[2*i+k];
        return f;
    }
public:
    explicit ClosedGround(std::unique_ptr<Growth> g):town(std::move(g)){
        const auto& floors=town->everyFloor();if(floors.empty())return;
        base=floors[0].o;areas.reserve(floors.size());
        for(const auto& f:floors){
            Area a{};const D3 d=(f.o-base)*(1/unit_);a.o[0]=int32_t(std::lround(d.x));a.o[1]=int32_t(std::lround(d.y));a.o[2]=int32_t(std::lround(d.z));
            a.u[0]=f.u.x;a.u[1]=f.u.y;a.u[2]=f.u.z;a.v[0]=f.v.x;a.v[1]=f.v.y;a.v[2]=f.v.z;a.flip=dot(cross(f.u,f.v),f.n)<0;a.low=f.low;a.high=f.high;a.radius=f.radius;a.side=corner.size();a.count=f.count;
            const auto& s=f.side;a.box=f.count==4&&s[0][0]==s[3][0]&&s[1][0]==s[2][0]&&s[0][1]==s[1][1]&&s[2][1]==s[3][1]&&s[0][0]==-s[1][0]&&s[0][1]==-s[2][1]&&s[1][0]>0&&s[2][1]>0;
            if(a.box){corner.push_back(s[2][0]);corner.push_back(s[2][1]);}else for(int i=0;i<f.count;i++)for(int k=0;k<2;k++)corner.push_back(s[i][k]);
            areas.push_back(a);
        }
        std::vector<uint32_t> times(areas.size());for(const auto& c:town->everyCell())for(uint32_t i:c.second)times[i]++;
        for(uint32_t i=0;i<times.size();i++)if(times[i]>200)large.push_back(i);
        for(const auto& c:town->everyCell())if(std::any_of(c.second.begin(),c.second.end(),[&](uint32_t i){return times[i]<=200;}))cell.push_back(c.first);
        std::sort(cell.begin(),cell.end());
        for(uint64_t k:cell){first.push_back(list.size());for(uint32_t i:town->everyCell().at(k))if(times[i]<=200)list.push_back(i);}
        first.push_back(list.size());for(auto* v:{&list,&large,&first})v->shrink_to_fit();corner.shrink_to_fit();cell.shrink_to_fit();
        town->onlyOutline();
    }
    // As Growth::occupied()
    bool occupied(const double* dir,double radius,double wide,double tall)const{
        if(areas.empty()||!town->near(dir,wide))return false;
        const D3 p=D3{dir[0],dir[1],dir[2]}*radius;wide=std::min(wide,4.);
        for(uint32_t i:large)if(Growth::covers(open(areas[i]),p,wide,tall))return true;
        const auto k=std::lower_bound(cell.begin(),cell.end(),Growth::cellOf(p));if(k==cell.end()||*k!=Growth::cellOf(p))return false;
        for(uint32_t i=first[k-cell.begin()],end=first[k-cell.begin()+1];i<end;i++)if(Growth::covers(open(areas[list[i]]),p,wide,tall))return true;
        return false;
    }
};
}
