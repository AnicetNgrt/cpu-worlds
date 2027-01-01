#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <memory>
#include <thread>

namespace civ::radiance {
// One owner per entry. A row can ask for points, and a point for its
// lighting, never in the reverse order. Release publishes the whole entry.
template<class Work>
inline void once(std::atomic<unsigned char>& state,Work work){
    unsigned char was=state.load(std::memory_order_acquire);
    if(was==2)return;
    if(was==0&&state.compare_exchange_strong(was,1,std::memory_order_acq_rel,std::memory_order_acquire)){
        work();
        state.store(2,std::memory_order_release);
    }else while(state.load(std::memory_order_acquire)!=2)std::this_thread::yield();
}

// The position and normal used for compatibility never change. The
// lighting storage holds their exact double-precision inputs until the
// first matching receiver needs to trace the sky and bounced light.
template<int N> struct Point {
    float p[3],flat[3];
    mutable float v[N];
    bool any;
    mutable std::atomic<unsigned char> lit;
    template<class P> void hit(P eye,P at,P normal){
        const P o=at-eye;
        p[0]=float(o.x);p[1]=float(o.y);p[2]=float(o.z);
        flat[0]=float(normal.x);flat[1]=float(normal.y);flat[2]=float(normal.z);
        const double a[6]={at.x,at.y,at.z,normal.x,normal.y,normal.z};
        static_assert(sizeof(a)<=sizeof(v));
        std::memcpy(v,a,sizeof(a));
        lit.store(0,std::memory_order_relaxed);
        any=true;
    }
    template<class P> bool matches(P where,P normal,double foot)const{
        if(!any||P{flat[0],flat[1],flat[2]}.dot(normal)<.92)return false;
        const P off=P{p[0],p[1],p[2]}-where;
        return std::abs(off.dot(normal))<=.2*off.size()+.05*foot+1e-3;
    }
    template<class P,class Light> const float* light(int i,int j,Light shade)const{
        once(lit,[&]{
            double a[6];
            std::memcpy(a,v,sizeof(a));
            shade(P{a[0],a[1],a[2]},P{a[3],a[4],a[5]},64|(i&7)|((j&7)<<3),v);
        });
        return v;
    }
};

// The cache belongs to one camera. Allocate only pages that the worker's
// tiles actually touch. The same formats work with a retiring strip pool.
template<int Channels> struct Layout {
    static constexpr int N=Channels,cw=32,ch=16;
    using Small=Point<N>;
    struct Row {float v[N],all;};
    template<class T> struct Page {
        T value[cw*ch];
        std::atomic<unsigned char> state[cw*ch];
        Page(){reset();}
        void reset(){for(auto& x:state)x.store(0,std::memory_order_relaxed);}
    };
    static int at(int x,int y){return (y%ch)*cw+x%cw;}
};
template<int Channels> struct Field : Layout<Channels> {
    using Base=Layout<Channels>;
    using typename Base::Small;
    using typename Base::Row;
    template<class T> using Block=typename Base::template Page<T>;
    template<class T> using Map=std::unique_ptr<std::atomic<Block<T>*>[]>;
    const int w,h,across;
    const std::size_t count;
    Map<Small> smalls;
    Map<Row> rows;
    Field(int width,int height):w(width),h(height),across((w+Base::cw-1)/Base::cw),
        count(std::size_t(across)*((h+Base::ch-1)/Base::ch)),
        smalls(new std::atomic<Block<Small>*>[count]),rows(new std::atomic<Block<Row>*>[count]){
        for(std::size_t i=0;i<count;++i){
            smalls[i].store(nullptr,std::memory_order_relaxed);
            rows[i].store(nullptr,std::memory_order_relaxed);
        }
    }
    ~Field(){
        for(std::size_t i=0;i<count;++i){
            delete smalls[i].load(std::memory_order_relaxed);
            delete rows[i].load(std::memory_order_relaxed);
        }
    }
    Field(const Field&)=delete;
    Field& operator=(const Field&)=delete;
    template<class T> T& page(std::unique_ptr<std::atomic<T*>[]>& all,int x,int y){
        auto& slot=all[std::size_t(y/Base::ch)*across+x/Base::cw];
        T* p=slot.load(std::memory_order_acquire);
        if(!p){
            std::unique_ptr<T> fresh(new T);
            if(slot.compare_exchange_strong(p,fresh.get(),std::memory_order_acq_rel,std::memory_order_acquire))
                p=fresh.release();
        }
        return *p;
    }
};

template<class Wide,class Trace>
inline const typename Wide::Small& sample(Wide& k,int i,int j,Trace trace){
    auto& page=k.page(k.smalls,i,j);
    const int at=Wide::at(i,j);
    auto& point=page.value[at];
    once(page.state[at],[&]{point.any=false;trace(point);});
    return point;
}

// A continuous plane receives equal energy from all 64 directions.
// The 9x9 box and the 15x15 tent each have unit weight per phase.
// For the wider horizontal tent, keep one column per pair. Flip that
// choice after eight pixels so each horizontal phase occurs exactly
// once per 16. Stagger adjacent pairs and groups of rows to distribute
// the directions at the edge of a wall. Keep every scanline.
inline int column(int x,int y){
    const int phase=(x>>1)^(x>>2)^(x>>3)^(y>>2)^(y>>3);
    return (x&~1)|(phase&1);
}
template<int Radius> inline double weight(int distance,int step){
    if constexpr(Radius==5)return distance==4?.5:1.;
    return step==1?(8-distance)*.125:(16-distance)*.0625;
}

// Full mass is eight for a row and 64 for the whole filter. Near
// discontinuities, ask for the closer samples. Blend sums and weights
// before normalising so a nearly empty estimate has little influence.
template<int N,class T,class Refine>
inline void refine(T (&sum)[N],double& mass,double low,double high,Refine dense){
    if(mass>=high)return;
    const double t=std::max(0.,(mass-low)/(high-low));
    const double w=t*t*(3-2*t);
    T coarse[N];
    const double total=mass;
    std::copy_n(sum,N,coarse);
    std::fill_n(sum,N,T{});
    mass=0.;
    dense();
    if(w>0){
        mass+=(total-mass)*w;
        for(int i=0;i<N;++i)sum[i]+=(coarse[i]-sum[i])*w;
    }
}

// At a break in the surface, complete the set of directions at the
// receiver itself. The first n masks complement the centre for every
// n, even if a narrow face has room for only one or two nearby samples.
// XOR is a permutation of all 64 centres at every step. Choose the next
// mask by minimising mean squared error for cosine lobes over the sphere.
// See test/civ-radiance.cpp for the comparison with the full hemisphere.
inline constexpr int complement[16]={1,8,9,2,3,10,11,23,22,30,31,21,20,29,28,6};

template<int N,class Light>
inline void complete(double (&sum)[N],double& mass,int x,int y,int count,Light shade){
    // A traced direction carries twice the mass of a point at the centre
    // of the tent. Keep the requested sample count for an isolated pixel.
    const int center=(x&7)|((y&7)<<3);
    const double limit=2.*std::min(count,16);
    for(int i=0;i<16&&mass<limit-1e-9;++i){
        float v[N];
        shade(64|(center^complement[i]),v);
        mass+=2;
        for(int c=0;c<N;++c)sum[c]+=2.*v[c];
    }
}

// Only indirect illumination uses this filter. The caller retains the
// full-resolution hit, materials, hard shadows and reflective surfaces.
template<int Radius,class Wide,class P,class T,class Sample,class Light>
double filter(Wide& k,int x,int y,P p,P normal,double scale,T (&out)[Wide::N],
              Sample point,Light shade){
    using Row=typename Wide::Row;
    using Small=typename Wide::Small;
    constexpr int N=Wide::N;
    static_assert(Radius==5||Radius==8);
    // The row depends only on its own centre. A tile that wins the race
    // must not choose weights using its receiver's normal or position.
    const auto row=[&](int i,int j,const Small& center)->const Row&{
        auto& page=k.page(k.rows,i,j);
        const int at=Wide::at(i,j);
        auto& dst=page.value[at];
        once(page.state[at],[&]{
            const P origin{center.p[0],center.p[1],center.p[2]};
            const P flat{center.flat[0],center.flat[1],center.flat[2]};
            const double foot=origin.size()/scale;
            T sum[N]{};double mass=0;
            const auto collect=[&](int step){
                const int radius=step==1?Radius:16;
                const int start=std::max(0,i-radius+1)&-step,end=std::min(k.w,i+radius);
                for(int l=start;l<end;l+=step){
                    const int u=step==1?l:column(l,j);
                    if(u>=end||u<=i-radius)continue;
                    const Small& g=point(u,j);
                    if(!g.matches(origin,flat,foot))continue;
                    const T w=T(weight<Radius>(std::abs(i-u),step));
                    mass+=w;
                    const float* v=g.template light<P>(u,j,shade);
                    for(int c=0;c<N;++c)sum[c]+=v[c]*w;
                }
            };
            // A thin face would miss most of the wide tent and need the
            // dense pass anyway. Test the third pair either side first.
            // An unpaired centre is already a request for a closer row.
            const auto broad=[&]{
                if constexpr(Radius!=8)return false;
                if(i!=column(i,j)||i<6||i+6>=k.w)return false;
                const int l=column(i-6,j),r=column(i+6,j);
                return r<k.w&&point(l,j).matches(origin,flat,foot)
                            &&point(r,j).matches(origin,flat,foot);
            };
            if(broad()){
                collect(2);
                refine(sum,mass,3.,7.,[&]{collect(1);});
            }else collect(1);
            for(int c=0;c<N;++c)dst.v[c]=float(sum[c]);
            dst.all=float(mass);
        });
        return dst;
    };
    // If too few neighbouring rows agree with the receiver, ask each
    // row directly above or below the pixel. Rows are cached per centre.
    const double foot=p.size()/scale;
    double mass=0;
    const auto blend=[&](bool paired){
        for(int j=std::max(0,y-Radius+1);j<std::min(k.h,y+Radius);++j){
            int a=paired?column(x,j):x;
            const Small* center=a<k.w?&point(a,j):nullptr;
            if(!center||!center->matches(p,normal,foot)){
                if(a==x||std::abs(y-j)>1)continue;
                a=x;
                center=&point(a,j);
                if(!center->matches(p,normal,foot))continue;
            }
            const auto& r=row(a,j,*center);
            const T w=T(weight<Radius>(std::abs(y-j),1));
            mass+=r.all*w;
            for(int c=0;c<N;++c)out[c]+=r.v[c]*w;
        }
    };
    if constexpr(Radius==8){
        blend(true);
        refine(out,mass,12.,36.,[&]{blend(false);});
    }else blend(false);
    return mass;
}
}
