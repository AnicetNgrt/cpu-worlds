#pragma once
#include "parts.hpp"
#include "terrain.hpp"
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <new>
namespace peri::geo::rootpack {
// The first two radial corrections are dense. Later corrections usually
// have sparse masks. Pack only the lanes still requiring a scalar height
// into independent sixteen-ray groups, then restore their exact order.
// Keep the dry geometry of a stationary eye. The packed correction
// depends on its complete run length and hidden-packet mask. Full
// contact, gradients, stellar shadows and airborne material stay live.
#ifdef PERI_PACKED_SKY
struct Saved {
    V direction;
    F x,alpha,light,az,rank;
};
struct History {
    static constexpr int width=16,units=16;
    struct Line {
        unsigned count,hidden;
        Saved data[units];
    };
    static inline std::atomic<size_t> lines{0};
    static size_t allowance(){
        static const size_t budget=[](){
            const char* text=std::getenv("PERI_STRATA_MB");
            const auto mib=std::clamp(text?std::strtol(text,nullptr,10):0L,0L,1024L);
            return size_t(mib)*(1u<<20)/sizeof(Line);
        }();
        return budget;
    }
    Camera eye;
    std::weak_ptr<const Horizon> owner;
    uint64_t stamp=0;
    int pitch,size;
    std::unique_ptr<std::atomic<Line*>[]> pages;
    History(const Camera& c,const std::shared_ptr<Horizon>& horizon):eye(c),owner(horizon),
        pitch((c.w+width-1)/width),size(c.h*pitch){}
    bool same(const Camera& c,const std::shared_ptr<Horizon>& horizon)const{
        return eye.nearBody==c.nearBody&&eye.w==c.w&&eye.h==c.h&&eye.tanHalf==c.tanHalf&&
            !std::memcmp(eye.nearEye,c.nearEye,sizeof eye.nearEye)&&
            !std::memcmp(&eye.forward,&c.forward,sizeof(Vec))&&
            !std::memcmp(&eye.right,&c.right,sizeof(Vec))&&
            !std::memcmp(&eye.up,&c.up,sizeof(Vec))&&
            !owner.owner_before(horizon)&&!horizon.owner_before(owner);
    }
    std::atomic<Line*>& at(int x,int y)const{return pages[y*pitch+x/width];}
    static Line* reserve(){
        if(lines.load(std::memory_order_relaxed)>=allowance())return nullptr;
        if(lines.fetch_add(1,std::memory_order_relaxed)<allowance()){
            if(auto* p=new(std::nothrow) Line)return p;
        }
        lines.fetch_sub(1,std::memory_order_relaxed);
        return nullptr;
    }
    ~History(){
        if(!pages)return;
        size_t used=0;
        for(int i=0;i<size;i++)if(auto* p=pages[i].load(std::memory_order_relaxed)){
            delete p;++used;
        }
        if(used)lines.fetch_sub(used,std::memory_order_relaxed);
    }
    static std::shared_ptr<History> acquire(const Camera& c,const std::shared_ptr<Horizon>& h,int left){
        if(!allowance()||!h||h->frame.id!=c.nearBody||c.nearBody<2||c.nearBody>4||
           h->frame.altitude>105000.f||c.w<=0||c.h<=0||c.w>4096||c.h>2304||left%width)return {};
        static std::mutex guard;
        static uint64_t tick=0;
        static std::array<std::shared_ptr<History>,4> index;
        std::shared_ptr<History> released;
        std::lock_guard<std::mutex> hold(guard);
        auto* slot=&index[0];
        for(auto& row:index){
            if(row&&row->same(c,h)){
                row->stamp=++tick;
                if(row->pages)return row;
                // A second shutter with exactly the same geometry is a
                // stronger reuse signal than adjacent work on one image.
                if(row->eye.preciseTime()==c.preciseTime())return {};
                auto pages=std::unique_ptr<std::atomic<Line*>[]>(new(std::nothrow) std::atomic<Line*>[row->size]);
                if(!pages)return {};
                for(int j=0;j<row->size;j++)pages[j].store(nullptr,std::memory_order_relaxed);
                row->pages=std::move(pages);
                return row;
            }
            if(!row||row->owner.expired()||(*slot&&row->stamp<(*slot)->stamp))slot=&row;
        }
        released=std::move(*slot);
        *slot=std::make_shared<History>(c,h);
        (*slot)->stamp=++tick;
        return {};
    }
};
#endif
struct Finish {
    F x,alpha,light,az,rank;
    inline Intersection contact(const Frame& frame,V direction,F pixel,Horizon* horizon)const{
        if(!any(alpha>0))return {0,0,{},V(0),1,0,0,V(0)};
        Ray ray(frame,direction,pixel);
        Point p=ray.at(x);
        F footprint=hi(.00001f,x*horizon->key.projection);
        Surface field=evaluate<true>(frame,p.dp,x,footprint,1+.83f*smooth(.65f,.129f,absF(ray.cosine)));
        F t=x;
        ray.settle(t,p,footprint,field);
        V radial=norm(ray.up+p.dp*(1/frame.r));
        return {t*1.e-6f,alpha,field,radial,light,az,rank,p.dp};
    }
};
#ifdef PERI_PACKED_SKY
struct Batch {
    static constexpr int limit=16;
    struct Packet {
        V dir;
        F dc,x0,residual,footprint,confidence,delta;
        Finish result;
        int index;
        __mmask16 mask;
        inline void advance(F height,int q){
            F x=result.x;
            F f=delta-height;
            F dx=x-x0;
            F inverse=dx/hi(.0000001f,sq(dx));
            F angle=hi(.106f,lo(3.21f,(residual-f)*inverse));
            F trust=hi(.0001f,footprint*(q?.83f:1.75f)+absF(dx)*1.12f);
            F step=f/(.081f*dc+.919f*angle);
            x0=x;residual=f;
            result.x=x+lo(trust,hi(-trust,step))*confidence;
        }
    };
    Packet packet[limit];
    alignas(64) float sx[16*limit],sy[16*limit],sz[16*limit],st[16*limit],sf[16*limit],sh[16*limit];
    int first=-1,last=-1;
    const History* memory=nullptr;
    int rowNumber=-1;
    IN_ROCKS void solve(const Frame& frame,Horizon& horizon,int x,int end,
                V row,V right,V forward,F lanes,int width,float pixel,unsigned hidden=0)
#ifdef PART_ROCKS
    {
        auto evaluate=[&](){fresh(frame,horizon,x,end,row,right,forward,lanes,width,pixel,hidden);};
        if(!memory||x<0||x%16||x>=width||rowNumber<0||rowNumber>=memory->eye.h){evaluate();return;}
        const unsigned n=unsigned(std::min(limit,(end-x+15)/16));
        auto& slot=memory->at(x,rowNumber);
        const auto* old=slot.load(std::memory_order_acquire);
        if(old&&old->count==n&&old->hidden==hidden){
            first=x;last=x+16*n;
            for(unsigned i=0;i<n;++i){
                if(hidden&(1u<<i))continue;
                auto& input=old->data[i];
                auto& p=packet[i];
                p.dir=input.direction;
                p.result.alpha=input.alpha;
                if(any(input.alpha>0)){
                    p.result.x=input.x;p.result.light=input.light;
                    p.result.az=input.az;p.result.rank=input.rank;
                }
            }
            return;
        }
        evaluate();
        if(old)return;
        auto* p=History::reserve();
        if(!p)return;
        p->count=n;p->hidden=hidden;
        for(unsigned i=0;i<n;++i){
            if(hidden&(1u<<i))continue;
            auto& target=p->data[i];
            auto& record=packet[i];
            target.direction=record.dir;
            target.alpha=record.result.alpha;
            if(any(target.alpha>0)){
                target.x=record.result.x;target.light=record.result.light;
                target.az=record.result.az;target.rank=record.result.rank;
            }
        }
        History::Line* expected=nullptr;
        if(!slot.compare_exchange_strong(expected,p,std::memory_order_release)){
            delete p;
            History::lines.fetch_sub(1,std::memory_order_relaxed);
            return;
        }
    }
#else
    ;
#endif
    IN_ROCKS void fresh(const Frame& frame,Horizon& horizon,int x,int end,
                V row,V right,V forward,F lanes,int width,float pixel,unsigned hidden=0)
#ifdef PART_ROCKS
    {
        const int count=std::min(limit,(end-x+15)/16);
        first=x;last=x+16*count;
        float projection=horizon.key.projection;
        for(int i=0;i<count;++i){
            auto& s=packet[i];
            if(hidden&(1u<<i)){s.mask=0;continue;}
            V dir=norm(row+right*((lanes+F(2*(x+16*i)-width))*pixel));
            F w=2*pixel*dot(dir,forward);
            Ray ray(frame,dir,w);
            auto it=horizon.bracket(dir,w,ray.cosine,nullptr,x+16*i,rowNumber,&frame.detector);
            s.result.alpha=it.alpha;
            s.mask=0;s.dir=dir;
            if(!any(it.alpha>0))continue;
            s.result.light=it.light;s.result.az=it.az;s.result.rank=it.rank;
            s.x0=hi(.00001f,it.guess);
            s.dc=hi(.081f,it.fall);
            Point p=ray.at(s.x0);
            s.footprint=hi(.00001f,s.x0*projection);
            F h=evaluate<false>(frame,p.dp,s.x0,s.footprint).bed;
            s.residual=frame.clearance+p.delta-h;
            F next=lo(hi(s.x0+s.residual/s.dc,it.t0*.944f),it.t1*1.061f);
            F t=sel(it.t0<.0000001f,s.x0+s.residual,next);
            s.result.x=t;
            s.confidence=lo(1,smooth(.03f,.12f,absF(s.residual)/s.footprint));
            s.mask=s.confidence>0;
            if(!s.mask)continue;
            p=ray.at(t);
            s.delta=frame.clearance+p.delta;
            s.footprint=hi(.00001f,t*projection);
            s.advance(evaluate<false>(frame,p.dp,t,s.footprint).bed,0);
        }
        for(int q=1;q<=2;q++){
            int n=0;
            for(int i=0;i<count;++i){
                auto& s=packet[i];
                s.index=-1;
                if(!s.mask)continue;
                s.confidence=lo(s.confidence,smooth(q==2?.21f:.03f,q==2?.61f:.12f,absF(s.residual)/s.footprint));
                s.mask=s.confidence>0;
                if(!s.mask)continue;
                Ray ray(frame,s.dir,F(0));
                F t=s.result.x;
                Point p=ray.at(t);
                s.delta=frame.clearance+p.delta;
                s.footprint=hi(.00001f,t*projection);
                int active=__builtin_popcount(s.mask);
                if(active>=16){
                    s.advance(evaluate<false>(frame,p.dp,t,s.footprint).bed,q);
                    continue;
                }
                s.index=n;
                _mm512_storeu_ps(sx+n,_mm512_maskz_compress_ps(s.mask,p.dp.x.v));
                _mm512_storeu_ps(sy+n,_mm512_maskz_compress_ps(s.mask,p.dp.y.v));
                _mm512_storeu_ps(sz+n,_mm512_maskz_compress_ps(s.mask,p.dp.z.v));
                _mm512_storeu_ps(st+n,_mm512_maskz_compress_ps(s.mask,t.v));
                _mm512_storeu_ps(sf+n,_mm512_maskz_compress_ps(s.mask,s.footprint.v));
                n+=active;
            }
            if(!n)continue;
            for(int j=0;j<n;j+=16){
                auto load=[&](float* a)->F{
                    if(j+16<=n)return _mm512_load_ps(a+j);
                    __mmask16 mask=(1u<<(n-j))-1;
                    return _mm512_mask_load_ps(_mm512_set1_ps(a[n-1]),mask,a+j);
                };
                V p(load(sx),load(sy),load(sz));
                F h=evaluate<false>(frame,p,load(st),load(sf)).bed;
                _mm512_store_ps(sh+j,h.v);
            }
            for(int i=0;i<count;++i){
                auto& s=packet[i];
                if(s.index<0)continue;
                s.advance(F(_mm512_maskz_expand_ps(s.mask,_mm512_loadu_ps(sh+s.index))),q);
            }
        }
    }
#else
    ;
#endif
    inline const Finish* get(const Frame& frame,Horizon& horizon,int x,int end,
                V row,V right,V forward,F lanes,int width,float pixel){
        if(x<first||x>=last)solve(frame,horizon,x,end,row,right,forward,lanes,width,pixel);
        return &packet[(x-first)>>4].result;
    }
};
#endif
} // namespace peri::geo::rootpack
