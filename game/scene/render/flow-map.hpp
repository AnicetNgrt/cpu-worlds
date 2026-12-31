#pragma once
#include "plate-store.hpp"
// The map of Vesper's lava flows (planets/live/vesper_flows.cpp). A cell, some 6 km wide, is one word: age (years = 2^(x / 12)), the way it ran, a number of its flow, the tone of the older sheets that show through.
// After them the same for cells 2, 4, 8 ... times wider: mean age, share that still glows, nothing, mean tone.
namespace peri::geo::lavamap {
struct Store {
    const uint32_t* cells=nullptr;int n=0;
    alignas(64) int from[16]{};      // where the cells 1, 2, 4, 8 ... times wider begin
    Store(){
#ifndef PERI_EROSION_BAKE
        const char* path=std::getenv("PERI_VESPER_FLOWS");
        if(!path||!*path)return;
        const int fd=open(path,O_RDONLY|O_CLOEXEC);struct stat s{};
        if(fd<0||fstat(fd,&s)||s.st_size<128)throw std::runtime_error("cannot read the flows of Vesper");
        const size_t bytes=size_t(s.st_size);void* p=mmap(nullptr,bytes,PROT_READ,MAP_PRIVATE,fd,0);close(fd);
        if(p==MAP_FAILED)throw std::runtime_error("cannot read the flows of Vesper");
        const auto* h=static_cast<const uint32_t*>(p);n=int(h[2]);int all=n*n;
        for(int k=1,m=n/2;m>=64;k++,m/=2){for(int l=k;l<16;l++)from[l]=all;all+=m*m;}
        if(h[0]!=0x574f4c46u||h[1]!=2||size_t(h[3])*4!=bytes||bytes!=128+size_t(all)*4||plates::check(h+32,bytes/4-32)!=h[4])throw std::runtime_error("not the flows of Vesper");
        cells=h+32;
#endif
    }
};
inline const Store store;
}
