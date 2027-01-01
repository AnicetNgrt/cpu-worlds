// Compile as a standalone scene translation unit with the game's scene flags.
#include "../scene/core.h"
#include "../scene/render/fields.hpp"
#include <cassert>
#include <cstdio>
using namespace peri;
using namespace peri::geo;
using namespace peri::geo::mineralarea;

namespace {
void close(double a,double b){
    assert(std::abs(a-b)<=1.e-10*(1.+std::max(std::abs(a),std::abs(b))));
}
void same(const Moment& a,const Moment& b){
    close(a.elevation,b.elevation);close(a.tangent,b.tangent);close(a.rock,b.rock);
    close(a.grain,b.grain);close(a.sediment,b.sediment);close(a.fine,b.fine);
    close(a.residual,b.residual);close(a.transfer,b.transfer);close(a.single,b.single);
    for(auto p:{&Moment::height,&Moment::pigment,&Moment::vein,&Moment::exposed,&Moment::wear}){
        close((a.*p).sum,(b.*p).sum);
        close((a.*p).square,(b.*p).square);
    }
}
void verify(const Columns::Stack& stack,const Vector n,int first,const Moment& m){
    // Accumulate independently, top down. Preserve the correlations
    // of vein masks, the tangent and warped height, including edits.
    Vector g{};
    double h=0.,grain=0.,sediment=0.,fine=0.,vein=0.,rock=0.;
    for(int k=first;k<octaves;++k){
        const auto& s=stack[k];
        g=g+s.gradient;h+=s.height;
        grain+=s.grain;sediment+=s.sediment;fine+=s.fine;
        vein=std::max(vein,s.vein);rock=std::max(rock,s.rock);
    }
    const auto plane=g-n*n.dot(g);
    close(m.tangent,plane.dot(plane));
    close(m.height.sum,h);close(m.height.square,h*h);
    close(m.grain,grain);close(m.sediment,sediment);close(m.fine,fine);
    close(m.pigment.sum,minerals::pigment(grain,sediment));close(m.vein.sum,vein);close(m.rock,rock);
}
}
int main(){
    constexpr int width=8;
    using Grid=footprint::Parents<width>;
    auto tiles=std::make_unique<Columns[]>(width*width);
    auto tree=std::make_unique<Columns[]>(Grid::count);
    auto build=[&]{Grid::collect(tree.get(),[&](int x,int y){return tiles[y*width+x];});};
    int edits=0,probes=0;
    for(int p=0;p<=Population::worlds;p++){
        const int id=p%Population::worlds;
        const bool folded=p==Population::worlds;
        std::array<Vector,width*width> directions{};
        for(int i=0;i<width*width;i++){
            const double z=(i+.5)*(2./(width*width))-1.,r=std::sqrt(1.-z*z);
            const Vector n{r*std::cos(i*2.39),r*std::sin(i*2.39),z};
            directions[i]=n;
            const auto leaf=Columns::materialize(n,id,folded);
            tiles[i]={};tiles[i].add(n,leaf);
            for(int k=0;k<octaves;k++){
                verify(leaf,n,k,tiles[i].from[k]);++probes;
                const auto& table=folded?layersByArea.continent:spectra[id];
                assert(std::isfinite(table[k].heightVariance)&&table[k].heightVariance>0);
                assert(std::isfinite(table[k].slopeVariance)&&table[k].slopeVariance>=0);
            }
        }
        build();
        for(int k=0;k<octaves;++k){
            const int index=(43*k+19*p)%(width*width);
            const auto n=directions[index];
            const auto original=Columns::materialize(n,id,folded);
            auto copy=std::make_unique<Columns[]>(Grid::count);
            std::copy_n(tree.get(),Grid::count,copy.get());
            for(int action=0;action<3;action++){
                auto stack=original;
                if(action==0){
                    stack[k].grain+=.25;stack[k].height+=.5;
                    stack[k].gradient=stack[k].gradient+Vector{.73,-.51,1.7};
                }
                if(action==1)stack[k]={};
                tiles[index]={};tiles[index].add(n,stack);build();
                for(int j=0;j<octaves;j++){
                    verify(stack,n,j,tiles[index].from[j]);
                    for(int level=1;level<=Grid::levels;level++){
                        const auto i=Grid::offset(level)+(index/width>>level)*(width>>level)+(index%width>>level);
                        const auto& actual=tree[i].from[j];
                        const auto& saved=copy[i].from[j];
                        if(action==2||j>k)same(actual,saved);
                        else{
                            const double shift=action==0?.25:-original[k].grain;
                            const double delta=action==0?.5:-original[k].height;
                            close(actual.grain,saved.grain+shift);close(actual.height.sum,saved.height.sum+delta);
                        }
                        ++edits;
                    }
                }
            }
        }
    }
    std::printf("%d column checks and %d spatial and spectral edit checks passed\n",probes,edits);
}
