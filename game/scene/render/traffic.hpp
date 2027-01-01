#pragma once
// Travelling ships in the picture (A229). Switch PERI_TRAFFIC=1; unset: nothing is asked, no pixel changes. The work is in traffic-draw.cpp.
#include "../core.h"
#include <algorithm>
#include <cstdint>
#include <memory>
#include <vector>
namespace peri::traffic {
struct Box {int x0,x1,y0,y1;};                                               // pixels, x1 and y1 not included
// Visible hulls and individual light sources can share just a few
// detectors when a whole world is in view. Take the union once before
// publishing this picture. The coarse row is the exact OR of its leaves.
// No occupancy bit changes what the receiver traces or in what order.
class DetectorCover {
    int w=0,h=0,words=0,groups=0;
    std::vector<std::uint64_t> rows;
    static constexpr int stride(int n){return n/64+(n%64!=0);}
    static std::uint64_t first(int x){return ~std::uint64_t(0)<<(x&63);}
    static std::uint64_t last(int x){return ~std::uint64_t(0)>>(63-(x&63));}
    static void set(std::uint64_t* row,int l,int r){
        const int a=l/64,b=r/64;
        if(a==b){row[a]|=first(l)&last(r);return;}
        row[a]|=first(l);
        std::fill(row+a+1,row+b,~std::uint64_t(0));
        row[b]|=last(r);
    }
    static bool any(const std::uint64_t* row,int l,int r){
        const int a=l/64,b=r/64;
        if(a==b)return (row[a]&first(l)&last(r))!=0;
        if((row[a]&first(l))||(row[b]&last(r)))return true;
        for(int i=a+1;i<b;++i)if(row[i])return true;
        return false;
    }
    std::size_t offset(int y)const{return std::size_t(y)*(words+groups);}
public:
    void reset(int width,int height){
        w=std::max(0,width);h=std::max(0,height);
        words=stride(w);groups=stride(w/16+(w%16!=0));rows.clear();
    }
    void add(Box b){
        const int l=std::max(0,b.x0),r=std::min(w,b.x1);
        const int top=std::max(0,b.y0),bottom=std::min(h,b.y1);
        if(l>=r||top>=bottom)return;
        if(rows.empty())rows.resize(offset(h));
        for(int y=top;y<bottom;++y){
            auto* row=rows.data()+offset(y);
            set(row,l,r-1);
            set(row+words,l/16,(r-1)/16);
        }
    }
    bool touches(int x0,int x1,int y0,int y1)const{
        if(rows.empty())return false;
        const int l=std::max(x0,0),r=std::min(x1,w);
        if(l>=r)return false;
        for(int y=std::max(y0,0);y<std::min(y1,h);++y)
            if(any(rows.data()+offset(y),l,r-1))return true;
        return false;
    }
    template<std::size_t N> void cover(std::uint64_t (&dst)[N],int y)const{
        if(rows.empty()||y<0||y>=h)return;
        const auto* src=rows.data()+offset(y)+words;
        for(std::size_t i=0;i<std::min(N,std::size_t(groups));++i)dst[i]|=src[i];
    }
};

struct Picture;
bool on();
// The detector mask lives in the returned immutable picture. Both are null for an empty tile.
std::shared_ptr<const Picture> prepare(const Camera& c,double seconds,int left,int right,int y0,int y1,const DetectorCover*& seen);
// Landing fields on a world, metres from its middle: nothing wild may root there. at, up, ahead (to the ramp), radius of the level surface with its rim, end of the ramp.
struct Clearing {double at[3],up[3],ahead[3],radius,ramp;bool square;};
std::vector<Clearing> clearings(int body);
// n pixels from x on, linear light: adds what the ships cover. depth: units (1 = 1000 km). Returns whether anything changed.
bool draw(const Picture& p,int x,int y,int n,float* r,float* g,float* b,float* depth);
}
