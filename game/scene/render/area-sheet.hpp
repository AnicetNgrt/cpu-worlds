#pragma once
#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <vector>

// A cell is the integral over the square [i,i+1) x [j,j+1).
// The only construction input is the row of leaves. A parent has
// no generator or authored colour. Four half-open rectangles always
// add to their union, including fractional edge cells and empty space.
namespace peri::footprint {
template<std::size_t N> class AreaSheet {
public:
    using Value=std::array<double,N>;
    AreaSheet()=default;
    template<class Row> AreaSheet(int w,int h,Row row):width(w),height(h),prefix(std::size_t(w+1)*(h+1)){
        assert(w>0&&h>0);
        std::vector<Value> source(w);
        for(int j=0;j<h;++j){
            std::fill(source.begin(),source.end(),Value{});
            row(j,source.data());
            Value sum{};
            auto* previous=prefix.data()+std::size_t(j)*(w+1)+1;
            auto* current=previous+w+1;
            for(int i=0;i<w;++i)for(std::size_t k=0;k<N;++k){
                sum[k]+=source[i][k];
                current[i][k]=previous[i][k]+sum[k];
            }
        }
    }
    std::size_t bytes()const{return prefix.size()*sizeof(Value);}
    Value sum(double x0,double y0,double x1,double y1)const{
        if(!(x1>x0&&y1>y0)||prefix.empty())return {};
        const auto a=cut(x0,width),b=cut(x1,width),c=cut(y0,height),d=cut(y1,height);
        const auto top=edge(a,b,c),bottom=edge(a,b,d);
        Value value;
        for(std::size_t k=0;k<N;++k)value[k]=bottom[k]-top[k];
        return value;
    }
private:
    int width=0,height=0;
    std::vector<Value> prefix;
    struct Cut {int index;double fraction;};
    static Cut cut(double x,int n){
        x=std::clamp(x,0.,double(n));
        const int i=std::min(n-1,int(x));
        return {i,x-i};
    }
    Value edge(Cut a,Cut b,Cut y)const{
        const int stride=width+1;
        const auto* base=prefix.data()+std::size_t(y.index)*stride;
        Value value;
        for(std::size_t k=0;k<N;++k){
            const auto bar=[&](const Value* row){
                const auto at=[&](Cut x){
                    const double v=row[x.index][k];
                    return v+(row[x.index+1][k]-v)*x.fraction;
                };
                return at(b)-at(a);
            };
            const double v=bar(base);
            value[k]=v+(bar(base+stride)-v)*y.fraction;
        }
        return value;
    }
};
}
