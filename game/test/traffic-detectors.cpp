// Compare the native row pyramid and the packet path to the exact list
// after movement, occlusion (removal), repeated sources and resizes.
#include "../scene/render/traffic.hpp"
#include <cassert>
#include <cstdio>
#include <random>
using namespace peri::traffic;
int main(){
    std::mt19937 prng(182309);
    const auto pick=[&](int n){return int(prng()%unsigned(n));};
    DetectorCover screen;
    unsigned checks=0;
    for(const int width:{1,15,16,17,63,64,65,1919,1920,1921,4095,4096,4097,16387}){
        const int height=19;
        std::vector<unsigned char> expected(std::size_t(width)*height);
        for(int pass=0;pass<5;++pass){
            screen.reset(width,height);
            std::fill(expected.begin(),expected.end(),0);
            const int count=pass==0?0:pass==1?1:pass==2?98:pass==3?40000:17;
            for(int i=0;i<count;++i){
                const int x=pick(width+17)-8,y=pick(height+7)-3;
                Box b{x,x+pick(i%17==0?278:9),y,y+pick(10)};
                if(i==0)b={width-1,width,height-1,height};
                screen.add(b);
                if(i%13==0)screen.add(b);
                for(int l=std::max(0,b.y0);l<std::min(height,b.y1);++l)
                    for(int j=std::max(0,b.x0);j<std::min(width,b.x1);++j)
                        expected[std::size_t(l)*width+j]=1;
            }
            const auto occupied=[&](int x,int r,int y,int b){
                for(int l=std::max(0,y);l<std::min(height,b);++l)
                    for(int j=std::max(0,x);j<std::min(width,r);++j)
                        if(expected[std::size_t(l)*width+j])return true;
                return false;
            };
            for(int y=-1;y<=height;++y){
                std::uint64_t bins[17]{};
                screen.cover(bins,y);
                for(int i=0;i<17*64;++i){
                    assert(bool(bins[i/64]&(std::uint64_t(1)<<(i&63)))==occupied(16*i,16*i+16,y,y+1));
                    ++checks;
                }
                for(int i=0;i<170;++i){
                    const int x=pick(width+72)-36,r=x+pick(i%3==0?std::min(width,512)+1:19);
                    const int b=y+pick(i%3==0?9:2);
                    assert(screen.touches(x,r,y,b)==occupied(x,r,y,b));
                    ++checks;
                }
            }
        }
    }
    std::printf("%u exact detector queries\n",checks);
}
