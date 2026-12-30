#pragma once
// Is a lamp hidden from a point? The same rays, the same body test and so the same answer as asking the whole tree ray by ray, only sooner. (shadowkeep, ac1fd94e49f5e7997)
//   1. The body that hid this lamp last is asked first. If it hides it again, that IS the answer; if not, nothing has been decided. So what is remembered can change the time, never the picture.
//   2. All rays to one lamp start in one point and end in a ball of a few cm. The tree is walked once, for the thin cone that holds them all, and only bodies in that cone meet the single rays.
#include "steps.hpp"
#include <cstdlib>
#include <cstdint>
#include <immintrin.h>
namespace civcity {
namespace lampray {
using civ::P;using civ::Solid;using civ::Copy;using civ::Part;using civ::Forest;
constexpr double FROM=1e-3;                                        // where every shadow ray in civ-city.cpp starts
constexpr int DEEP=14,MOST=48;
struct Body {const Solid* what=nullptr;int deep=0;const Copy* by[DEEP];};  // a body and the copies it hangs in, outermost first
inline void step(const Copy& e,P& o,P& d){const P r=o-e.at;o={r.dot(e.u)/e.sx,r.dot(e.v)/e.sy,r.dot(e.w)/e.sz};d={d.dot(e.u)/e.sx,d.dot(e.v)/e.sy,d.dot(e.w)/e.sz};}      // the very steps of Forest::trace, so the last bit is the same
inline bool hits(const Body& b,P o,P d,double far){for(int i=0;i<b.deep;++i)step(*b.by[i],o,d);double t;P n;return civ::meet(*b.what,o,d,FROM,far,t,n);}
constexpr int RAYS=7;
// One body against eight rays from one point: "is ray i blocked?" with the very operations of civ::meet, in its order, so every answer is the same to the last bit. What all rays share (the point in the
// body's frame) is worked out once. Boxes, cylinders and lofts are settled here; the other kinds only when the slabs of their own box, which civ::meet asks first, let a ray through.
typedef double V8 __attribute__((vector_size(64)));typedef long long M8 __attribute__((vector_size(64)));
struct Rays8 {V8 x,y,z;};
inline bool formOn(){static const bool q=[]{const char* v=std::getenv("PERI_CIV_LAMPFORM");return v&&*v=='1';}();return q;}      // PERI_CIV_LAMPFORM=1: moving forms remembered and asked for eight rays at once; same answers
inline V8 same8(double v){return V8{v,v,v,v,v,v,v,v};}
// Forms that span the whole section (the flying traffic) may stand beside the tree of a Crowd: all[core...]. A Crowd without `core` has none. afar: they say themselves that nothing of them lies within `far` of o.
template<class C>inline auto beside(const C& c,int)->decltype(size_t(c.core)){return size_t(c.core);}template<class C>inline size_t beside(const C& c,long){return c.all.size();}
template<class C>inline auto afar(const C& c,P o,double far,int)->decltype(bool(c.away(o,far))){return c.away(o,far);}template<class C>inline bool afar(const C&,P,double,long){return false;}
inline bool shellOn(){static const bool q=[]{const char* v=std::getenv("PERI_CIV_LAMPSHELL");return v&&*v=='1';}();return q;}      // PERI_CIV_LAMPSHELL=1: shells (lamp hoods, domes) are asked for eight rays at once; same answers
namespace two {
#include "civ-lampwide.hpp"
}
#pragma clang attribute push(__attribute__((target("avx512f,avx512dq,avx512vl"))),apply_to=function)
namespace five {
#define CIV_WIDE_512
#include "civ-lampwide.hpp"
#undef CIV_WIDE_512
}
#pragma clang attribute pop
template<class Crowd,class T>inline int crowd8(const Crowd& c,const T& o,const Rays8& d,const V8& far,unsigned want,int* which,unsigned char* rays,int most){
    static const bool big=__builtin_cpu_supports("avx512f")&&__builtin_cpu_supports("avx512dq")&&__builtin_cpu_supports("avx512vl");return big?five::crowd8(c,o,d,far,want,which,rays,most):two::crowd8(c,o,d,far,want,which,rays,most);}
template<class Crowd>inline int corridor(const Crowd& c,const P& ol,const P& oh,const P& el,const P& eh,int* list,int most){static const bool big=__builtin_cpu_supports("avx512f")&&__builtin_cpu_supports("avx512dq")&&__builtin_cpu_supports("avx512vl");return big?five::corridor(c,ol,oh,el,eh,list,most):two::corridor(c,ol,oh,el,eh,list,most);}
template<class Crowd>inline int crowdOf(const Crowd& c,const int* list,int count,const Rays8& o,const Rays8& d,const V8& far,unsigned want,int* which,unsigned char* rays,int most){static const bool big=__builtin_cpu_supports("avx512f")&&__builtin_cpu_supports("avx512dq")&&__builtin_cpu_supports("avx512vl");return big?five::crowdOf(c,list,count,o,d,far,want,which,rays,most):two::crowdOf(c,list,count,o,d,far,want,which,rays,most);}
struct Wide {decltype(&two::Doors::disc) disc;decltype(&two::Doors::edge) edge;decltype(&two::Doors::many) many;decltype(&two::Doors::tree) tree;decltype(&two::Doors::some) some;
    static const Wide& get(){static const Wide w=__builtin_cpu_supports("avx512f")&&__builtin_cpu_supports("avx512dq")&&__builtin_cpu_supports("avx512vl")?Wide{&five::Doors::disc,&five::Doors::edge,&five::Doors::many,&five::Doors::tree,&five::Doors::some}:Wide{&two::Doors::disc,&two::Doors::edge,&two::Doors::many,&two::Doors::tree,&two::Doors::some};return w;}};
struct Cone {
    const Forest& f;int rays;double far[RAYS];                       // ray 0: the middle
    unsigned shut=0;                                              // bit i: ray i is blocked
    bool list=false,over=false;int count=0;Body found[MOST];         // list: note every body in the cone, for more rays afterwards
    Body last;const Copy* by[DEEP];
    unsigned all()const{return (1u<<rays)-1;}
    // o, d: in this part's own frame. r: the cone's widest radius there. True: every ray is blocked.
    bool walk(int which,P o,const P* d,double r,int deep){
        const Part& q=f.part[size_t(which)];
        if(!q.wide.empty()&&civ::eightPart(0)){const civ::Eight e_(o,d[0],r);const Forest::Slope s_(d[0]);civ::Down<> to_(q,e_,0,far[0]);int a_,end_;while(to_.next(a_,end_)){if(!Forest::passes(*to_.node,to_.slot,o,s_,r,0,far[0]))continue;
            for(int i=a_;i<end_;++i){
                const int k=q.order[size_t(i)];
                if(k>=0){
                    const Solid& s=q.solid[size_t(k)];bool any=false;for(int j=0;j<rays;++j)if(!(shut>>j&1)){double t;P m;if(civ::meet(s,o,d[j],FROM,far[j],t,m))shut|=1u<<j,any=true;}
                    if(any||(list&&!over)){Body b;b.what=&s;b.deep=deep;for(int j=0;j<deep;++j)b.by[j]=by[j];if(any)last=b;if(list){if(count<MOST)found[count++]=b;else over=true;}}
                    if(shut==all())return true;
                }else{
                    if(deep>=DEEP){over=true;deeper=true;continue;}
                    const Copy& e=q.copy[size_t(-1-k)];P a=o,w[RAYS];for(int j=0;j<rays;++j){a=o;w[j]=d[j];step(e,a,w[j]);}
                    by[deep]=&e;if(walk(e.part,a,w,r/std::min({e.sx,e.sy,e.sz}),deep+1))return true;
                }
            }
        }return false;}
        if(q.two.empty())return false;const auto inv=[](double e){return 1/(std::abs(e)<1e-14?1e-14:e);};const double ix=inv(d[0].x),iy=inv(d[0].y),iz=inv(d[0].z);int st[64],n=0;st[n++]=0;
        while(n){
            const auto& c=q.two[size_t(st[--n])];const double ax=(c.lo[0]-r-o.x)*ix,bx=(c.hi[0]+r-o.x)*ix,ay=(c.lo[1]-r-o.y)*iy,by_=(c.hi[1]+r-o.y)*iy,az=(c.lo[2]-r-o.z)*iz,bz=(c.hi[2]+r-o.z)*iz;
            if(std::max({std::min(ax,bx),std::min(ay,by_),std::min(az,bz),0.})>std::min({std::max(ax,bx),std::max(ay,by_),std::max(az,bz),far[0]}))continue;
            if(c.b>=0){st[n++]=c.b;st[n++]=c.a;continue;}
            for(int i=c.a;i<c.a-c.b;++i){
                const int k=q.order[size_t(i)];
                if(k>=0){
                    const Solid& s=q.solid[size_t(k)];bool any=false;for(int j=0;j<rays;++j)if(!(shut>>j&1)){double t;P m;if(civ::meet(s,o,d[j],FROM,far[j],t,m))shut|=1u<<j,any=true;}
                    if(any||(list&&!over)){Body b;b.what=&s;b.deep=deep;for(int j=0;j<deep;++j)b.by[j]=by[j];if(any)last=b;if(list){if(count<MOST)found[count++]=b;else over=true;}}
                    if(shut==all())return true;
                }else{
                    if(deep>=DEEP){over=true;deeper=true;continue;}
                    const Copy& e=q.copy[size_t(-1-k)];P a=o,w[RAYS];for(int j=0;j<rays;++j){a=o;w[j]=d[j];step(e,a,w[j]);}
                    by[deep]=&e;if(walk(e.part,a,w,r/std::min({e.sx,e.sy,e.sz}),deep+1))return true;
                }
            }
        }
        return false;
    }
    bool deeper=false;                                              // nested deeper than DEEP: the caller asks the old way
    explicit Cone(const Forest& f_):f(f_){}
};
// What hid each lamp last, per thread. A wrong or old entry only costs one body test.
struct Memory {static constexpr int SLOTS=1024;struct One {int lamp=-1;Body body;int form=-1;};std::vector<One> one=std::vector<One>(SLOTS);const void* town=nullptr;
    One& of(const void* t,int lamp){if(t!=town){for(One& q:one)q.lamp=-1;town=t;}return one[size_t(lamp)&(SLOTS-1)];}};
inline Memory& memory(){static thread_local Memory m;return m;}
}
}
