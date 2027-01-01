// Every partition of four corners into shared and distinct fields, including
// the two L shapes that used to overcount a missing corner.
#include "../scene/render/sky-support.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
int main(){
    unsigned count=0;
    for(int key=0;key<256;++key){
        auto label=[&](int k){return key>>(2*k)&3;};
        unsigned tag[4]{};
        for(int k=0;k<4;++k){
            tag[k]=TileSupport::fold([&](int dx,int dy){
                int x=(k&1)+dx,y=(k>>1)+dy;
                return x>=0&&y>=0&&x<2&&y<2&&label(x+2*y)==label(k);
            });
        }
        for(int y=0;y<=32;++y)for(int x=0;x<=32;++x){
            const double a=x/32.,b=y/32.;
            double original[4]{},reduced[4]{};
            for(int k=0;k<4;++k){
                const double u=k&1?a:1.-a,v=k&2?b:1.-b;
                int id=label(k);
                original[id]+=u*v;
                const bool fx=tag[k]&TileSupport::across(k),fy=tag[k]&TileSupport::down(k);
                if(TileSupport::duplicate<unsigned>(k,fx,fy,a>.5,b>.5))continue;
                reduced[id]+=(fx?1.:u)*(fy?1.:v);
            }
            for(int i=0;i<4;i++)assert(original[i]==reduced[i]);
            ++count;
        }
    }
    std::printf("All %u weighted tiles agree.\n",count);
}
