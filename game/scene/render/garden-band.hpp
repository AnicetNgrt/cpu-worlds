#pragma once
#include <memory>
#include <vector>
// Worker-local bounds for all scanline calls in one tile. Empty bounds
// retain full-frame behavior. This never travels in the Camera packet.
namespace peri::geo {
struct GardenBand {
    int first=0,last=0;
    int left=0,right=0;
    bool same(const GardenBand& b)const{
        return first==b.first&&last==b.last&&left==b.left&&right==b.right;
    }
    GardenBand clipped(int height,int width=0)const{
        GardenBand r=*this;
        if(first<0||last>height||last<=first){r.first=0;r.last=height;}
        if(left<0||right>width||right<=left){r.left=0;r.right=width;}
        return r;
    }
};
inline thread_local GardenBand gardenBand{};
// The pieces this process really draws in a rectangle, if it was told. They
// count only while gardenBand is that rectangle.
struct GardenPieces {GardenBand box;std::shared_ptr<const std::vector<GardenBand>> list;};
inline thread_local GardenPieces gardenPieces{};
}
