#pragma once
#include "plate-store.hpp"
#include <algorithm>
#include <cmath>
// The map of Vesper's lava flows (planets/live/vesper_flows.cpp). A cell, some 6 km wide, is one word: age (years = 2^(x / 12)), the way it ran, a number of its flow, how much lava lies there.
namespace peri::geo::lavamap {
struct Store {
    const uint32_t* cells=nullptr;const uint8_t *ages=nullptr,*glows=nullptr;int n=0;
    alignas(64) int from[16]{};      // where the mean ages of cells 2, 4, 8 ... times wider begin
    Store(){
#ifndef PERI_EROSION_BAKE
        const char* path=std::getenv("PERI_VESPER_FLOWS");
        if(!path||!*path)return;
        const int fd=open(path,O_RDONLY|O_CLOEXEC);struct stat s{};
        if(fd<0||fstat(fd,&s)||s.st_size<128)throw std::runtime_error("cannot read the flows of Vesper");
        const size_t bytes=size_t(s.st_size);void* p=mmap(nullptr,bytes,PROT_READ,MAP_PRIVATE,fd,0);close(fd);
        if(p==MAP_FAILED)throw std::runtime_error("cannot read the flows of Vesper");
        const auto* h=static_cast<const uint32_t*>(p);n=int(h[2]);int all=0;
        for(int k=1,m=n/2;m>=64;k++,m/=2){for(int l=k;l<16;l++)from[l]=all;all+=m*m;}
        if(h[0]!=0x574f4c46u||h[1]!=1||size_t(h[3])*4!=bytes||bytes!=128+size_t(n)*n*4+(size_t(all)*2+3)/4*4||plates::check(h+32,bytes/4-32)!=h[4])throw std::runtime_error("not the flows of Vesper");
        cells=h+32;ages=reinterpret_cast<const uint8_t*>(cells+size_t(n)*n);glows=ages+all;
#endif
    }
};
inline const Store store;
// Do small vents still work here? Only on lava that is not yet cold inside: younger than some hundred years.
inline float works(double x,double y,double z){
    if(!store.cells)return 1.f;
    const double s=1./(std::abs(x)+std::abs(y)+std::abs(z)),f=std::max(0.,-y),n=store.n;
    const int i=std::clamp(int((1.+(x+std::copysign(f,x))*s)*n*.5),0,store.n-1),j=std::clamp(int((1.+(z+std::copysign(f,z))*s)*n*.5),0,store.n-1);
    const float t=std::clamp((11.f-float(store.cells[size_t(j)*store.n+i]&255)*(1.f/12.f))*(1.f/3.f),0.f,1.f);
    return t*t*(3.f-2.f*t);
}
}
