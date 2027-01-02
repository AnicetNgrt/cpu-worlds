#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#if defined(__AVX2__)
#include <immintrin.h>
#endif
#include <vector>

namespace civ::branchpack {
#if defined(__AVX2__)
// A parent encloses both children, so children can be tested directly.
// Keep the original ancestors to break ties and order overlapping hits
// just as the three binary levels did. Short branches leave empty lanes.
struct alignas(64) Group {
    float side[6][8];
    int to[8],parent[6];
    unsigned live;
};
static_assert(sizeof(Group)==256);
inline constexpr int maxGroupsDeep=22;
inline bool supported(){
    static const bool ok=__builtin_cpu_supports("avx512f")&&__builtin_cpu_supports("avx512vl")&&__builtin_cpu_supports("avx512dq")&&__builtin_cpu_supports("avx512bw");
    return ok;
}
struct Index {
    std::vector<Group> groups;
    void release(){std::vector<Group>().swap(groups);}
    std::size_t bytes()const{return groups.capacity()*sizeof(Group);}
    template<class Nodes>
    void build(const Nodes& nodes){
        release();
        if(nodes.size()<8||nodes.front().b<0||!supported())return;
        groups.reserve(nodes.size()/8+1);
        bool tooDeep=false;
        const auto pack=[&](auto& self,int idx,int depth)->int{
            if(depth==maxGroupsDeep){tooDeep=true;return 0;}
            const int root=int(groups.size());
            groups.emplace_back();
            Group g{};
            const auto open=[&](auto& again,int i,int level,int slot,int step)->void{
                if(tooDeep)return;
                const auto& c=nodes[std::size_t(i)];
                if(level>0&&level<3)g.parent[(1<<level)-2+slot/step]=i;
                if(level==3||c.b<0){
                    g.live|=1u<<slot;
                    for(int j=0;j<3;++j){
                        g.side[j][slot]=c.lo[j];
                        g.side[j+3][slot]=c.hi[j];
                    }
                    g.to[slot]=c.b<0?~i:self(self,i,depth+1);
                }else{
                    again(again,c.a,level+1,slot,step/2);
                    again(again,c.b,level+1,slot+step/2,step/2);
                }
            };
            open(open,idx,0,0,8);
            groups[std::size_t(root)]=g;
            return root;
        };
        pack(pack,0,0);
        if(tooDeep){release();return;}
        if(groups.capacity()>groups.size()+16)groups.shrink_to_fit();
    }
};
struct Ray {
    double p[3],inv[3],from;
    int side[3];
    template<class P> Ray(P o,P d,double a):p{o.x,o.y,o.z},from(a){
        const double dir[]={d.x,d.y,d.z};
        for(int k=0;k<3;++k){
            const double x=dir[k];
            inv[k]=1./(std::abs(x)<1.e-14?1.e-14:x);
            side[k]=inv[k]<0?3:0;
        }
    }
    template<class Node> double entry(const Node& c)const{
        double t=from;
        for(int j=0;j<3;++j){
            double x=side[j]?c.hi[j]:c.lo[j];
            t=std::max(t,(x-p[j])*inv[j]);
        }
        return t;
    }
};
struct Pending {int i;double t;};
#if defined(__clang__)
#pragma clang attribute push(__attribute__((target("avx512f,avx512bw,avx512vl,avx512dq"))),apply_to=function)
#elif defined(__GNUC__)
#pragma GCC push_options
#pragma GCC target("avx512f,avx512bw,avx512vl,avx512dq")
#endif
template<bool Occlusion=false,class Nodes,class P,class F>
__attribute__((noinline)) bool packed(const Index& index,const Nodes& nodes,P o,P d,double from,const double& far,F visit){
    const Ray ray(o,d,from);
    __m512d at[3],scale[3];
    for(int k=0;k<3;++k){
        at[k]=_mm512_set1_pd(ray.p[k]);
        scale[k]=_mm512_set1_pd(ray.inv[k]);
    }
    const auto least=_mm512_set1_pd(from);
    // A full group adds eight entries, then immediately takes one.
    // Index::build checks the maximum nesting before enabling this walk.
    Pending stack[7*maxGroupsDeep+1];int n=0;
    int now=0;
    for(;;){
        while(now>=0){
            const Group& g=index.groups[std::size_t(now)];
            const auto distance=[&](int k,int side){
                const auto x=_mm512_cvtps_pd(_mm256_load_ps(g.side[k+side]));
                return _mm512_mul_pd(_mm512_sub_pd(x,at[k]),scale[k]);
            };
            auto a=_mm512_max_pd(_mm512_max_pd(distance(0,ray.side[0]),distance(1,ray.side[1])),
                                 _mm512_max_pd(distance(2,ray.side[2]),least));
            auto b=_mm512_min_pd(_mm512_min_pd(distance(0,3-ray.side[0]),distance(1,3-ray.side[1])),
                                 _mm512_min_pd(distance(2,3-ray.side[2]),_mm512_set1_pd(far)));
            unsigned mask=unsigned(_mm512_cmp_pd_mask(a,b,_CMP_LE_OQ))&g.live;
            if(!mask)break;
            int k=__builtin_ctz(mask);
            if(!(mask&(mask-1))){now=g.to[k];continue;}
            if constexpr(Occlusion){
                // A shadow has a fixed end. Every surviving lane is in
                // range and the first actual obstruction ends the walk.
                unsigned rest=mask&(mask-1);
                do{
                    const int j=__builtin_ctz(rest);
                    rest&=rest-1;
                    stack[n++]={g.to[j],from};
                }while(rest);
                now=g.to[k];
                continue;
            }
            alignas(64) double t[8];_mm512_store_pd(t,a);
            auto first=[&](int l,int r){
                return ray.entry(nodes[std::size_t(g.parent[l])])<=ray.entry(nodes[std::size_t(g.parent[r])]);
            };
            if(__builtin_popcount(mask)==2){
                int j=__builtin_ctz(mask&(mask-1));
                // Compare at the original split. If two visits tie, the
                // child on the left still wins, even across instances.
                const int split=k^j,half=2+((k>>1)&2);
                const bool left=split&4?first(0,1):split&2?first(half,half+1):t[k]<=t[j];
                if(!left)std::swap(k,j);
                stack[n++]={g.to[j],t[j]};
                now=g.to[k];
                continue;
            }
            // Store each pair back to front so popping the stack
            // reproduces the binary tree order at all three levels.
            const auto put=[&](int j){stack[n++]={g.to[j],t[j]};};
            const auto pair=[&](int j){
                switch(mask>>j&3){
                    case 1:put(j);break;
                    case 2:put(j+1);break;
                    case 3:{int r=t[j]>t[j+1];put(j+1-r);put(j+r);break;}
                }
            };
            const auto half=[&](int j){
                const unsigned m=mask>>j&15;
                if(!m)return;
                const int a=2+(j>>1);
                const int r=(m&3)&&(m&12)&&!first(a,a+1)?2:0;
                pair(j+2-r);pair(j+r);
            };
            const int j=(mask&15)&&(mask&240)&&!first(0,1)?4:0;
            half(4-j);half(j);
            now=stack[--n].i;
        }
        if(now<0&&visit(nodes[std::size_t(~now)]))return true;
        do{if(!n)return false;--n;}while(stack[n].t>far);
        now=stack[n].i;
    }
}
#if defined(__clang__)
#pragma clang attribute pop
#elif defined(__GNUC__)
#pragma GCC pop_options
#endif
#else
struct Index {
    template<class Nodes> void build(const Nodes&){}
    void release(){}
    std::size_t bytes()const{return 0;}
};
#endif

// Small parts and machines without a wide register use the original tree.
// The two walks call the same leaf visitor. A successful visit can shorten
// the far distance, or finish a visibility query immediately.
template<bool Occlusion=false,class Nodes,class P,class F>
inline bool walk(const Index& index,const Nodes& nodes,P o,P d,double from,const double& far,F visit){
    if(nodes.empty())return false;
#if defined(__AVX2__)
    if(!index.groups.empty())return packed<Occlusion>(index,nodes,o,d,from,far,visit);
#else
    (void)index;
#endif
    const auto inv=[](double e){return 1/(std::abs(e)<1e-14?1e-14:e);};
    const double ix=inv(d.x),iy=inv(d.y),iz=inv(d.z);
    const auto enter=[&](const auto& c){
        const double ax=(c.lo[0]-o.x)*ix,bx=(c.hi[0]-o.x)*ix;
        const double ay=(c.lo[1]-o.y)*iy,by=(c.hi[1]-o.y)*iy;
        const double az=(c.lo[2]-o.z)*iz,bz=(c.hi[2]-o.z)*iz;
        const double a=std::max({std::min(ax,bx),std::min(ay,by),std::min(az,bz),from});
        const double b=std::min({std::max(ax,bx),std::max(ay,by),std::max(az,bz),far});
        return a>b?1e300:a;
    };
    struct Next{int i;double t;};
    Next local[64],*stack=local;
    std::size_t n=0,capacity=64;
    std::vector<Next> extra;
    const double t=enter(nodes.front());
    if(t<1e300)stack[n++]={0,t};
    while(n){
        const Next w=stack[--n];
        if(w.t>far)continue;
        const auto& c=nodes[std::size_t(w.i)];
        if(c.b<0){if(visit(c))return true;continue;}
        if(n+2>capacity){
            if(stack==local)extra.assign(local,local+n);
            capacity*=2;
            extra.resize(capacity);
            stack=extra.data();
        }
        const double a=enter(nodes[std::size_t(c.a)]),b=enter(nodes[std::size_t(c.b)]);
        if(a<=b){
            if(b<1e300)stack[n++]={c.b,b};
            if(a<1e300)stack[n++]={c.a,a};
        }else{
            if(a<1e300)stack[n++]={c.a,a};
            stack[n++]={c.b,b};
        }
    }
    return false;
}

// Visibility queries need neither a winning material nor the full chain of
// transformed normals. Use the same primitive tests and the same open ends.
template<class Parts,class P>
bool blocks(const Parts& parts,int which,P o,P d,double from,double far){
    const auto& q=parts[std::size_t(which)];
    return walk<true>(q.levels,q.node,o,d,from,far,[&](const auto& c){
        for(int i=c.a;i<c.a-c.b;++i){
            const int k=q.order[std::size_t(i)];
            if(k>=0){
                if(q.blocks(std::size_t(k),o,d,from,far))return true;
            }else{
                const auto& e=q.copy[std::size_t(-1-k)];
                const auto into=[&](P v){return P{v.dot(e.u)/e.sx,v.dot(e.v)/e.sy,v.dot(e.w)/e.sz};};
                if(blocks(parts,e.part,into(o-e.at),into(d),from,far))return true;
            }
        }
        return false;
    });
}
}
