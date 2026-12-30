#pragma once
// Where the renderer leaves the distance of each pixel it draws, metres along the ray. Null (always, unless a region asked for it): nothing happens.
#include <cstddef>
#include <cstring>
namespace between {
struct Target {float* to=nullptr;int x=0,y=0,w=0,h=0;};
inline thread_local Target target;
template<class T> inline void store(int x,int y,const T& depth,int n){
    const Target& t=target;if(!t.to)[[likely]]return;
    alignas(64) float a[sizeof(T)/sizeof(float)];std::memcpy(a,&depth,sizeof(T));y-=t.y;x-=t.x;if(y<0||y>=t.h)return;
    n=n<int(sizeof(T)/sizeof(float))?n:int(sizeof(T)/sizeof(float));
    for(int i=0;i<n;++i)if(x+i>=0&&x+i<t.w)t.to[size_t(y)*t.w+x+i]=a[i]*1e6f;
}
struct Scope {explicit Scope(const Target& t){target=t;}~Scope(){target={};}Scope(const Scope&)=delete;};
}
