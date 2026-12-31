// Compare every hierarchy cell with its original samples. Includes a
// padded fine grid and saturated fields large enough to overflow int32.
// g++ -std=c++17 -O3 planets/check/footprint.cpp -o /tmp/footprint
#include "../../game/scene/render/footprint.hpp"
#include <cassert>
#include <cstdio>
#include <vector>

using namespace peri::footprint;
template<int N> void prove(bool white){
    using Field4=Field<N>;
    constexpr int row=2*N+5;
    std::vector<uint8_t> fine(row*N,233);
    std::vector<uint32_t> grid(N*N/2),data(Field4::space+1);
    uint32_t seed=117;
    auto random=[&](){seed=1664525u*seed+1013904223u;return seed;};
    for(int y=0;y<N;y++)for(int x=0;x<2*N;x++)fine[row*y+x]=white?255:random()>>24;
    for(size_t i=0;i<grid.size();i++)data[i]=grid[i]=white?~0u:random();
    data.back()=0x791ca32au;
    Field4::build(data.data(),fine.data(),row);
    assert(data.back()==0x791ca32au);
    const auto* p=data.data();
    for(int k=0;k<Field4::levels;k++){
        const int width=N>>k,side=1<<k;
        for(int y=0;y<width/2;y++)for(int x=0;x<width;x++){
            uint64_t a=0,b=0,c=0,d=0;
            for(int j=y*side;j<(y+1)*side;j++)for(int i=x*side;i<(x+1)*side;i++){
                auto q=grid[j*N+i];
                const uint8_t* f=&fine[2*j*row+2*i];
                a+=f[0]+f[1]+f[row]+f[row+1];
                b+=4*(q>>8&255);c+=4*(q>>16&255);d+=4*(q>>24);
            }
            const auto v=Field4::read(p,k,y*width+x);
            assert(v.a==a&&v.b==b&&v.c==c&&v.d==d);
            assert(Field4::weight(k)*4*side*side==1);
        }
        p+=Field4::words(k);
    }
    assert(p==data.data()+Field4::space);
}
int main(){
    static_assert(mean(0.f,1.f,1.f,0.f)==.5f);
    // Area and premultiplied linear power are reduced independently.
    float result[2][2]={};
    reduce(4,2,[](int x,int y){return x==y?1.f:0.f;},
        [&](int x,int y,float a){result[y][x]=a;});
    assert(result[0][0]==.5f&&result[0][1]==0.f);
    prove<4>(false);prove<64>(false);prove<4096>(false);prove<4096>(true);
    std::puts("Every cell matches its leaves.");
}
