#include "../scene/render/optical-pyramid.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <random>
#include <vector>

using namespace peri::footprint;
int main(){
    std::mt19937 rng(31);
    using Q=OpticalPyramid<std::uint64_t>;
    size_t checks=0;
    for(int n=1;n<=64;n*=2)for(int slices:{1,3,7})for(int channels:{1,2,11}){
        std::vector<std::uint64_t> pixels(size_t(slices)*n*n*channels);
        for(auto& q:pixels)q=rng()%65536;
        Q p;
        p.build(n,slices,channels,pixels);
        for(int edit=0;edit<4;edit++){
            const size_t index=rng()%pixels.size();
            pixels[index]=edit%2?0:rng();
            p.edit(index/channels%n,index/channels/n%n,index/channels/n/n,index%channels,pixels[index]);
            Q::stream(n,slices,channels,pixels,[&](int h,Q::Level current){
                const auto held=p.level(h);
                const int w=current.side(),side=1<<h;
                assert(w*side==n&&held.count()==current.count());
                for(int z=0;z<slices;z++)for(int j=0;j<w;j++)for(int i=0;i<w;i++)for(int c=0;c<channels;c++){
                    std::uint64_t sum=0;
                    for(int y=j*side;y<(j+1)*side;y++)for(int x=i*side;x<(i+1)*side;x++)
                        sum+=pixels[((z*n+y)*n+x)*channels+c];
                    assert(sum==current(i,j,z,c)&&sum==held(i,j,z,c));
                    checks++;
                }
            });
        }
    }
    using T=Layer<double,double>;
    std::vector<T> patch(16,{0.,1.});
    for(int i=0;i<16;i++){
        const T a{0.,i%2?.5:1.},b{i%2?9.:1.,0.};
        patch[i]=a.over(b);
    }
    OpticalPyramid<T> source;
    source.build(4,1,1,patch);
    assert(source.level(2)(0,0).power==44.);
    source.edit(1,1,0,0,{0.,1.});
    assert(source.level(2)(0,0).clear==1.);
    assert(source.level(2)(0,0).power==39.5);
    for(const int n:{0,3,-4,1024}){
        bool failed=false;
        try{source.build(n,1,1,patch);}catch(const std::invalid_argument&){failed=true;}
        assert(failed&&source.level(2)(0,0).clear==1.);
    }
    std::printf("%zu regular optical cells equal direct leaf sums\n",checks);
}
