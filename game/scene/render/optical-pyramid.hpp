#pragma once
#include "optical-tree.hpp"
#include <vector>
#include <limits>
#include <stdexcept>
#include <utility>

// Storage for the regular portion of an optical tree. A channel can be
// an entire path (including its transmission), a directional coefficient,
// or an extensive quantity such as power. A plane is a separate chart
// with the same addressing, e.g. a depth interval in a volume. Integrate
// along the path first. A horizontal reduction never exchanges columns.
namespace peri::footprint {
template<class Value> class OpticalPyramid {
public:
    class Level {
        friend class OpticalPyramid;
        int n,planes;
        size_t pitch;
        const Value* image;
        Level(int side,int z,size_t stride,const Value* data):
            n(side),planes(z),pitch(stride),image(data){}
        void parent(Value* destination)const{
            const int w=n>>1;
            for(int z=0;z<planes;z++){
                const auto* base=image+size_t(z)*n*n*pitch;
                for(int y=0;y<w;y++)for(int x=0;x<w;x++){
                    const auto* top=base+2*(size_t(y)*n+x)*pitch;
                    const auto* below=top+n*pitch;
                    auto* out=destination+((size_t(z)*w+y)*w+x)*pitch;
                    for(size_t c=0;c<pitch;c++)out[c]=sum(top[c],top[pitch+c],below[c],below[pitch+c]);
                }
            }
        }
    public:
        int side()const{return n;}
        size_t count()const{return size_t(n)*n*planes*pitch;}
        const Value* data()const{return image;}
        const Value& operator()(int x,int y,int z=0,size_t c=0)const{
            return image[((size_t(z)*n+y)*n+x)*pitch+c];
        }
    };
private:
    int width=0,planes=0;
    size_t stride=0;
    std::vector<std::vector<Value>> rows;
    static void validate(int n,int depth,size_t step,size_t length){
        const auto limit=std::numeric_limits<size_t>::max();
        if(n<=0||(n&(n-1))||depth<=0||!step||step>limit/depth||
           step*depth>limit/n/n||size_t(n)*n*depth*step!=length)
            throw std::invalid_argument("invalid optical plane extent");
    }
public:
    // The writer only sees a read-only level. Packing or quantising it
    // cannot change the inputs of any ancestor. A streaming volume keeps
    // just the frontier alive, while a resident one retains each cut.
    template<class Write> static void stream(int n,int depth,size_t step,
                                              std::vector<Value> source,Write write){
        validate(n,depth,step,source.size());
        for(int h=0;;h++,n>>=1){
            const Level view(n,depth,step,source.data());
            write(h,view);
            if(n==1)break;
            view.parent(source.data());
        }
    }
    void build(int n,int depth,size_t step,std::vector<Value> finest){
        validate(n,depth,step,finest.size());
        OpticalPyramid a;
        a.width=n;a.planes=depth;a.stride=step;
        a.rows.emplace_back(std::move(finest));
        for(;n>1;n>>=1){
            const Level view(n,depth,step,a.rows.back().data());
            a.rows.emplace_back(view.count()/4);
            view.parent(a.rows.back().data());
        }
        *this=std::move(a);
    }
    int levels()const{return int(rows.size());}
    Level level(int h)const{
        if(unsigned(h)>=rows.size())throw std::out_of_range("unknown optical plane");
        return {width>>h,planes,stride,rows[h].data()};
    }
    // Project every ancestor along this address, even for an edit to
    // zero or an emissive change without a change of surface occupancy.
    void edit(int x,int y,int z,size_t c,const Value& value){
        if(unsigned(x)>=unsigned(width)||unsigned(y)>=unsigned(width)||
           unsigned(z)>=unsigned(planes)||c>=stride)throw std::out_of_range("unknown optical leaf");
        rows[0][((size_t(z)*width+y)*width+x)*stride+c]=value;
        for(int h=1;h<levels();h++){
            x/=2;y/=2;
            auto in=level(h-1);
            const int n=width>>h;
            rows[h][((size_t(z)*n+y)*n+x)*stride+c]=sum(in(x*2,y*2,z,c),in(x*2+1,y*2,z,c),
                                                         in(x*2,y*2+1,z,c),in(x*2+1,y*2+1,z,c));
        }
    }
};
}
