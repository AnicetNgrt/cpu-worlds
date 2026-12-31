#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <vector>
// Smooth maps in few bytes, without loss. planets/live/aurelia_film.cpp packs, advection.hpp unpacks.
// Every value is foretold from its neighbours to the west, south and south-west, as if the map were a plane there.
// The rest is small: written as so many ones as it holds steps of 2^k, a zero, then its k lowest bits. k follows the mean of the last rests.
namespace peri::pack {
constexpr float threads=6;                                     // threads of ice are kept in steps of this, of 255
struct Mean {
    uint32_t sum=16;                                           // about 16 times the mean rest
    int k()const{return sum<32?0:27-__builtin_clz(sum);}
    void add(uint32_t rest){sum+=rest-(sum>>4);}
};
constexpr uint32_t longest=24;                                 // as many ones: the value itself follows, 16 bits
template<class T> inline int foretold(const T* v,int row,int x,int y,int step){
    const int west=x?v[-step]:0,south=y?v[-row]:0,both=x&&y?v[-row-step]:0;
    return x&&y?west+south-both:west+south;
}
// step: how many values lie between two of this map, 4 for one byte of a word.
template<class T> std::vector<uint8_t> packed(const T* map,int wide,int high,int step){
    std::vector<uint8_t> out;uint64_t hold=0;int bits=0;Mean mean;
    auto put=[&](uint32_t value,int n){hold|=uint64_t(value)<<bits;bits+=n;while(bits>=8){out.push_back(uint8_t(hold));hold>>=8;bits-=8;}};
    constexpr int size=8*sizeof(T);
    for(int y=0;y<high;++y)for(int x=0;x<wide;++x){
        const T* v=map+(size_t(y)*wide+x)*step;
        const int off=int(uint32_t(*v-foretold(v,wide*step,x,y,step))<<(32-size))>>(32-size);
        const uint32_t rest=off<0?uint32_t(-2*off-1):uint32_t(2*off);
        const int k=mean.k();const uint32_t ones=rest>>k;
        if(ones<longest){put((1u<<ones)-1,int(ones)+1);put(rest&((1u<<k)-1),k);}
        else{put((1u<<longest)-1,longest);put(rest,16);}
        mean.add(rest);
    }
    if(bits)out.push_back(uint8_t(hold));
    return out;
}
// row: values from the start of a row to the next, wide*step if not given. Reads up to 8 bytes past the end of `from`.
template<class T> void unpack(const uint8_t* from,T* map,int wide,int high,int step,int row=0){
    if(!row)row=wide*step;
    uint64_t at=0;Mean mean;
    auto look=[&](){uint64_t w;__builtin_memcpy(&w,from+(at>>3),8);return w>>(at&7);};
    for(int y=0;y<high;++y)for(int x=0;x<wide;++x){
        T* v=map+size_t(y)*row+x*step;
        uint64_t w=look();
        const uint32_t ones=uint32_t(__builtin_ctzll(~w));
        const int k=mean.k();uint32_t rest;
        if(ones<longest){rest=ones<<k|uint32_t(w>>(ones+1)&((1u<<k)-1));at+=ones+1+k;}
        else{rest=uint32_t(w>>longest)&65535;at+=longest+16;}
        mean.add(rest);
        const int off=rest&1?-int(rest/2)-1:int(rest/2);
        *v=T(foretold(v,row,x,y,step)+off);
    }
}
}
