#pragma once
#include "habitat-rays.hpp"
namespace peri::lift {
// Secondary rays from the glazing and polished fittings can point in
// any direction. Order the rigid tree from the incident side to bring
// the first opaque stop forward. Preserve the original tie winner.
struct CabinMirrors {
    using Tree=yard::paths::Tree;
    using Surface=colonies::Surface;
    using Node=Tree::Node;
    static constexpr int lanes=sizeof(F)/sizeof(float);
    std::array<std::vector<Node>,8> fans;
    static void append(const Tree& tree,int at,std::vector<Node>& out,int code){
        const auto& nodes=tree.nodes;
        auto& root=nodes[at];
        unsigned index=unsigned(out.size());
        out.push_back(root);
        auto& range=out[index].range;
        if(code&1)std::swap(range.low.x,range.high.x);
        if(code&2)std::swap(range.low.y,range.high.y);
        if(code&4)std::swap(range.low.z,range.high.z);
        if(root.count)return;
        unsigned l=at+1,r=nodes[l].count?l+1:nodes[l].offset;
        auto& left=nodes[l].range;
        auto& right=nodes[r].range;
        float separation=0.f;
        bool swap=false;
        for(int i=0;i<3;i++){
            float a=yard::paths::coord(left.low,i),b=yard::paths::coord(left.high,i);
            float c=yard::paths::coord(right.low,i),d=yard::paths::coord(right.high,i);
            float span=std::abs(a+b-c-d);
            if(span<=separation)continue;
            swap=((code>>i)&1)!=(a+b>c+d);
            separation=span;
        }
        if(swap)std::swap(l,r);
        append(tree,l,out,code);
        append(tree,r,out,code);
        out[index].offset=unsigned(out.size());
    }
    void build(const Tree& tree){
        if(tree.empty())return;
        for(unsigned k=0;k<8;++k){
            fans[k].clear();
            fans[k].reserve(tree.nodes.size());
            append(tree,0,fans[k],k);
        }
    }
    // A previous hit may sit exactly on a second surface. Only a leaf
    // with an earlier original index gets an inclusive upper limit. Hit
    // distances are positive floats, so one ULP makes that limit exact.
    static inline F next(F x){
#ifdef __AVX512F__
        return _mm512_castsi512_ps(_mm512_add_epi32(_mm512_castps_si512(x.v),_mm512_set1_epi32(1)));
#else
        return _mm512_castsi256_ps(_mm512_add_epi32(_mm512_castps_si512(x.v),_mm512_set1_epi32(1)));
#endif
    }
    template<bool uniform> __attribute__((noinline)) static void stream(const std::vector<Node>& nodes,
         const Tree& tree,Surface& ray,V p,V d,V scale){
        F limit=next(ray.t);
        F previous=-1.f;
        for(unsigned i=0;i<nodes.size();){
            const auto& node=nodes[i];
            V a=(V(node.range.low)-p)*scale,z=(V(node.range.high)-p)*scale;
            F near,far;
            if constexpr(uniform){
                near=hi(a.x,hi(a.y,a.z));
                far=lo(z.x,lo(z.y,z.z));
            }else{
                near=hi(lo(a.x,z.x),hi(lo(a.y,z.y),lo(a.z,z.z)));
                far=lo(hi(a.x,z.x),lo(hi(a.y,z.y),hi(a.z,z.z)));
            }
            if(!any(lo(far,limit)>hi(near,.00072f))){
                i=node.count?i+1:node.offset;
                continue;
            }
            for(unsigned j=0;j<node.count;j++){
                unsigned k=node.offset+j;
                F order=float(k),best=ray.t;
                F end=sel(previous>order,limit,best);
                ray.t=end;
                ray.sample<false,true>(tree.leaves[k],d,p);
                previous=sel(ray.t<end,order,previous);
                ray.t=lo(best,ray.t);
                limit=next(ray.t);
            }
            ++i;
        }
    }
    void cast(const Tree& tree,Surface& ray,V p,V d)const{
        auto inv=[](F x){return 1/signCopy(hi(absF(x),1.e-16f),x);};
        V scale(inv(d.x),inv(d.y),inv(d.z));
        int code=(scale.x.v[lanes/2]<0)+2*(scale.y.v[lanes/2]<0)+4*(scale.z.v[lanes/2]<0);
        const auto& nodes=fans[code];
        // The middle ray picks a traversal order. Use the signed slab
        // endpoints only if every lane agrees, including reflected rays
        // that cross an edge between two differently oriented panels.
        auto common=[](F x){return all(x>0)||all(x<0);};
        if(common(scale.x)&&common(scale.y)&&common(scale.z))stream<true>(nodes,tree,ray,p,d,scale);
        else stream<false>(nodes,tree,ray,p,d,scale);
    }
};
}
