#pragma once
#include <algorithm>

namespace peri::colonies {
// Union of the visible rectangles assigned to one worker for this camera.
// Primary projections use this area. Every shadow source, moving solid,
// reflected surface and indirect light remains available on every worker.
struct Aperture {
    int x0=0,x1=0,y0=0,y1=0;
    bool valid()const{return x1>x0&&y1>y0;}
    void include(Aperture b){
        if(!b.valid())return;
        if(!valid()){*this=b;return;}
        x0=std::min(x0,b.x0);x1=std::max(x1,b.x1);
        y0=std::min(y0,b.y0);y1=std::max(y1,b.y1);
    }
    Aperture cover(int w,int h)const{
        if(!valid()||x0<0||y0<0||x1>w||y1>h)return {0,w,0,h};
        // Extend to complete projection cells, including the sky span.
        return {x0&~63,std::min(w,(x1+63)&~63),y0&~7,std::min(h,(y1+7)&~7)};
    }
    bool contains(Aperture b)const{
        return x0<=b.x0&&x1>=b.x1&&y0<=b.y0&&y1>=b.y1;
    }
    bool limit(int& l,int& r,int& t,int& b)const{
        l=std::max(l,x0);r=std::min(r,x1-1);
        t=std::max(t,y0);b=std::min(b,y1-1);
        return l<=r&&t<=b;
    }
};
inline thread_local Aperture workerFrame{};
}
