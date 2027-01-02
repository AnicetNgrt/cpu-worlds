#pragma once
#include "footprint.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <unordered_map>
#include <utility>
#include <vector>

// The address belongs to the source. It never contains an eye, a screen
// width or the last level visited. A split can repeat any existing branch.
// Only terminal addresses can be authored, including transparent ones.
namespace peri::footprint {

// A cut between dyadic levels is specified by the variance in finest
// cells along a linear dimension. The same cut works for a field on the
// ground, an angular image of solids, or a volume of participating media.
struct Cut {
    int level;
    float fraction;
    static Cut linear(float width,int highest){
        const float q=bilinearSupport(width*width);
        if(highest<=0||!(q>1.f))return {0,0.f};
        if(!std::isfinite(q))return {highest,0.f};
        const int base=std::ilogb(q)/2;
        if(base>=highest)return {highest,0.f};
        return {base,phase(std::ldexp(q,-2*base))};
    }
    template<class Read> auto sample(Read&& read)const{
        auto a=read(level);
        if(!(fraction>0.f))return a;
        auto b=read(level+1);
        return a*(1.f-fraction)+b*fraction;
    }
};

// Weighted reconstruction in one chart. Read returns integrated values,
// including the Jacobian of each child. Never normalise unrelated pieces
// of one aperture separately.
template<class Read> inline auto reconstruct(double x,double y,Read&& read){
    const int i=int(std::floor(x)),j=int(std::floor(y));
    const float u=float(x-i),v=float(y-j);
    auto a=read(i,j);
    if(u>0.f)a=a*(1.f-u)+read(i+1,j)*u;
    if(v>0.f){
        auto b=read(i,j+1);
        if(u>0.f)b=b*(1.f-u)+read(i+1,j+1)*u;
        a=a*(1.f-v)+b*v;
    }
    return a;
}

// Stored values are densities in the parameter domain. For a nonuniform
// chart use Integral<Layer<...>,...> with the local area as its density.
// Halving each axis then always gives equal *parameter* volumes. The
// radiometric average divides by the integrated physical area at the end.
template<unsigned Axis,class Value> class OpticalTree {
    static_assert(Axis>0&&Axis<=3);
public:
    using Id=std::uint32_t;
    static constexpr unsigned fan=1u<<Axis;
    using Children=std::array<Id,fan>;
    using Point=std::array<double,Axis>;
    static constexpr Id none=std::numeric_limits<Id>::max();
private:
    using Join=Value(*)(const Value&,const Value&);
    struct Node {
        Value density;
        Id first=none,consumer=none;
        unsigned height=0;
        Join join=nullptr;
    };
    struct Edge {Id input,next,parent;};
    std::vector<Node> nodes;
    std::vector<Edge> edges;
    template<unsigned N> Value sumOf(Id first)const{
        if constexpr(N==1)return nodes[edges[first].input].density;
        else return sumOf<N/2>(first)+sumOf<N/2>(first+N/2);
    }
    Value reduce(Id first)const{return sumOf<fan>(first)*(1.f/fan);}
    void valid(Id i)const{
        if(i>=nodes.size())throw std::out_of_range("unknown optical source");
    }
    Id append(const Value& q,Id first,unsigned height){
        if(nodes.size()>=none)throw std::length_error("optical tree");
        const auto i=Id(nodes.size());
        nodes.push_back({q,first,none,height});
        return i;
    }
    // When a shared leaf changes, visit the union of its ancestor paths
    // in creation order. The topological order also handles unbalanced
    // trees, where paths to one parent have different lengths.
    std::vector<Id> dirty;
    std::vector<std::uint8_t> marked;
    void invalidate(Id i){
        for(Id e=nodes[i].consumer;e!=none;e=edges[e].next){
            const auto parent=edges[e].parent;
            if(!marked[parent]){
                marked[parent]=1;
                dirty.push_back(parent);
            }
        }
    }
    Id link(const Id* inputs,Id count,unsigned height,Join combine){
        if(edges.size()>none-count)throw std::length_error("optical branches");
        const auto first=Id(edges.size());
        for(Id j=0;j<count;j++){
            const Id i=inputs[j];
            edges.push_back({i,nodes[i].consumer,Id(nodes.size())});
        }
        const auto result=append(evaluate(first,combine),first,height);
        nodes[result].join=combine;
        for(Id j=0;j<count;j++)nodes[inputs[j]].consumer=first+j;
        return result;
    }
    Value evaluate(Id first,Join f)const{
        return f?f(nodes[edges[first].input].density,nodes[edges[first+1].input].density):reduce(first);
    }
    using Pairs=std::unordered_map<std::uint64_t,Id>;
    Id couple(Id a,Id b,Join f,Pairs& table){
        const auto key=(std::uint64_t(a)<<32)|b;
        auto found=table.find(key);
        if(found!=table.end())return found->second;
        Id result;
        if(terminal(a)&&terminal(b)){
            const Id inputs[]={a,b};
            result=link(inputs,2,0,f);
        }else{
            Children children;
            for(unsigned k=0;k<fan;k++)children[k]=couple(child(a,k),child(b,k),f,table);
            result=branch(children);
        }
        table.emplace(key,result);
        return result;
    }
public:
    Id leaf(const Value& value){return append(value,none,0);}
    Id branch(const Children& children){
        unsigned h=0;
        for(auto i:children){
            valid(i);
            h=std::max(h,nodes[i].height);
        }
        return link(children.data(),fan,h+1,nullptr);
    }
    // Zip along the common partition. A join is never applied to two
    // averages. It is an edge in the live graph, so changing a blocker,
    // a reflector, its incident light or any other input invalidates all
    // the same output paths as changing the primary surface.
    Id compose(Id a,Id b,Join f){
        if(!f)throw std::invalid_argument("missing optical operator");
        Pairs table;
        return couple(a,b,f,table);
    }
    Id over(Id a,Id b){
        return compose(a,b,[](const Value& x,const Value& y){return x.over(y);});
    }
    // An edit replaces leaf data, never a parent. Removal is an edit to
    // an empty path, which still owns its full share of the beam.
    void edit(Id i,const Value& next){
        valid(i);
        if(nodes[i].first!=none)throw std::invalid_argument("cannot paint an optical parent");
        nodes[i].density=next;
        dirty.clear();marked.resize(nodes.size());
        invalidate(i);
        for(size_t k=0;k<dirty.size();k++)invalidate(dirty[k]);
        std::sort(dirty.begin(),dirty.end());
        for(auto n:dirty){
            nodes[n].density=evaluate(nodes[n].first,nodes[n].join);
            marked[n]=0;
        }
    }
    const Value& value(Id i)const{valid(i);return nodes[i].density;}
    unsigned height(Id i)const{valid(i);return nodes[i].height;}
    size_t size()const{return nodes.size();}
    bool terminal(Id i)const{valid(i);return !nodes[i].height;}
    Id child(Id i,unsigned slot)const{
        valid(i);
        if(slot>=fan)throw std::out_of_range("optical quadrant");
        const auto e=nodes[i].first;
        return !nodes[i].height?i:edges[e+slot].input;
    }
    // The local coordinates are half open. A constant leaf owns every
    // smaller subinterval regardless of the neighbour's subdivision.
    Id descend(Id i,Point p,unsigned depth)const{
        valid(i);
        for(auto u:p)if(!(u>=0.&&u<1.))throw std::out_of_range("optical chart");
        while(depth--&&nodes[i].height){
            unsigned k=0;
            for(unsigned a=0;a<Axis;a++){
                p[a]*=2.;
                if(p[a]>=1.){k|=1u<<a;p[a]-=1.;}
            }
            i=edges[nodes[i].first+k].input;
        }
        return i;
    }
    // Exact rectangular aperture. A fully enclosed branch contributes
    // in one operation. Only boundary branches need their children.
    Value box(Id i,Point low,Point high)const{
        valid(i);
        double width=1.;
        for(unsigned a=0;a<Axis;a++){
            low[a]=std::max(0.,low[a]);high[a]=std::min(1.,high[a]);
            if(!(high[a]>low[a]))return nodes[i].density*0.f;
            width*=high[a]-low[a];
        }
        if(width==1.||!nodes[i].height)return nodes[i].density*float(width);
        auto part=[&](unsigned k){
            Point u,v;
            for(unsigned a=0;a<Axis;a++){
                const auto bit=(k>>a)&1u;
                u[a]=low[a]*2.-bit;v[a]=high[a]*2.-bit;
            }
            return box(edges[nodes[i].first+k].input,u,v);
        };
        auto q=part(0);
        for(unsigned k=1;k<fan;k++)q=q+part(k);
        return q*(1.f/fan);
    }
};
}
