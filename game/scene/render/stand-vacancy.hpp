#pragma once
#include <atomic>
#include <cstdint>

namespace peri::geo {
// Store only the *absence* of wild roots. This has the same lifetime and
// chart coordinates as a stand tile, independent of observer, sun or season.
// One complete result covers all sixteen columns of the original tile.
// Publishing the civic beds changes the address space, even before the
// first picture. Tiles near a bed never contribute a bit.
class RootVacancies {
    // Each 64-bit word holds both the complete tag and sixteen adjacent
    // tiles. Replacement can only discard a hit. It cannot map a bit to
    // another tile, even if a reader races an eviction. There is no
    // pointed-to data to publish, so relaxed access is sufficient.
    static constexpr int extent=1<<20;
    const bool settled;
    uint64_t key(int axis,int sign,int x,int y)const{
        if(unsigned(axis)>=3||(sign!=1&&sign!=-1))return 0;
        if(unsigned(x)+extent>=2u*extent||unsigned(y)+extent>=2u*extent)return 0;
        // Publication, face, 21-bit row, 17-bit column, 16 bits of data.
        return (uint64_t(settled)<<57)|(uint64_t(1+2*axis+(sign<0))<<54)|
            (uint64_t(y+extent)<<33)|(uint64_t((x+extent)>>4)<<16);
    }
    static std::atomic<uint64_t>& row(uint64_t tag){
        static std::atomic<uint64_t> rows[1<<18]{};
        return rows[(tag*0x9e3779b97f4a7c15ull)>>(64-18)];
    }
    bool clear(int axis,int sign,int x,int y,uint64_t mask)const{
        const auto tag=key(axis,sign,x,y);
        if(!tag)return false;
        const auto word=row(tag).load(std::memory_order_relaxed);
        return (word&~65535ull)==tag&&(word&mask)==mask;
    }
public:
    explicit RootVacancies(bool published):settled(published){}
    bool barren(int axis,int sign,int x,int y)const{
        return clear(axis,sign,x,y,1u<<(unsigned(x)&15));
    }
    // A page is generated from its centre and its eight neighbours.
    // At a word boundary simply take the ordinary path.
    bool neighborhood(int axis,int sign,int x,int y)const{
        const unsigned col=unsigned(x)&15u;
        if(col==0||col==15||unsigned(y)+extent>=2u*extent)return false;
        const unsigned mask=7u<<(col-1);
        return clear(axis,sign,x,y,mask)&&clear(axis,sign,x,y-1,mask)&&clear(axis,sign,x,y+1,mask);
    }
    void note(int axis,int sign,int x,int y)const{
        const auto tag=key(axis,sign,x,y);
        if(!tag)return;
        auto& target=row(tag);
        auto prior=target.load(std::memory_order_relaxed);
        const auto bit=1u<<(unsigned(x)&15);
        for(;;){
            auto next=((prior&~65535ull)==tag?prior:tag)|bit;
            if(next==prior||target.compare_exchange_weak(prior,next,std::memory_order_relaxed))break;
        }
    }
};
}
