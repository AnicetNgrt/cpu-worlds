#pragma once
#include "braid-state.hpp"
#include <cstddef>
#include <atomic>
namespace braid {
inline constexpr size_t part=sizeof(Packet)/12;
static_assert(part==16392);
struct Point {double x,y,z;};
// Deposit projected cross-section, not number, in sliding coordinates.
// At a seam the transformed y repeats exactly with x. Rebuilding the
// chart at each sample bounds the skew and avoids a drifting origin.
struct OpticalDepth {
    static constexpr int side=64;
    float tilt=0;
    alignas(64) float field[side*side]{};
    void deposit(const Packet& snap){
        std::fill_n(field,side*side,0.f);
        tilt=float(slide(snap.header.seconds)/lx);
        int spec=spectrum(snap.header.trajectory);
        for(int i=0;i<count;i++){
            const auto& g=snap.p[i];
            double r=radiusFor(i,spec);
            double x=(g.radial()/lx+.5)*side;
            double y=((g.along()+tilt*g.radial())/ly+1.5)*side;
            int ix=int(x),iy=int(y);
            float a=float(x-ix),b=float(y-iy);
            float mass=float(pi*r*r*(side*side)/(lx*ly));
            int left=ix&(side-1),right=(ix+1)&(side-1);
            int top=(iy&(side-1))*side,bottom=((iy+1)&(side-1))*side;
            field[top+left]+=mass*(1-a)*(1-b);
            field[top+right]+=mass*a*(1-b);
            field[bottom+left]+=mass*(1-a)*b;
            field[bottom+right]+=mass*a*b;
        }
    }
};
struct Segment {
    const Packet* a=nullptr;
    const Packet* b=nullptr;
    double ratio=0,shift=0;
    const OpticalDepth *left=nullptr,*right=nullptr;
    explicit operator bool()const{return a!=nullptr;}
    double tick()const{return a?a->header.epoch+(double(b->header.epoch)-a->header.epoch)*ratio:0;}
    Point site(int i)const{
        auto& p=a->p[i];auto& q=b->p[i];
        double x=p.radial(),y=p.along(),z=p.height();
        double cycles=std::nearbyint((x-q.radial())/lx);
        // Return the nearby image of q *before* blending. Crossing the
        // radial side also changes the azimuth by the current slide.
        double dx=q.radial()+cycles*lx-x;
        double dy=wrap(q.along()-cycles*slide(b->header.seconds)-y,ly);
        return {x+ratio*dx,y+ratio*dy,heightScale(a->header.trajectory)*(z+ratio*(q.height()-z))};
    }
};
struct Timeline {
    static constexpr int limit=8;
    // A resumed stream may publish a held tick again. Identify each
    // installation independently of its physical time and storage slot.
    // These serials never enter the transport or interpolation model.
    uint64_t identities[limit]{};
    uint64_t publication(const Packet* p)const{
        for(int i=0;i<n;++i){
            int k=(head+i)%limit;
            if(&history[k]==p)return identities[k];
        }
        return 0;
    }
    Packet pending{};
    Packet history[limit];
    OpticalDepth surfaces[limit];
    double time[limit]={};
    uint32_t ticket=0;
    int head=0,n=0;
    size_t cursor=0;
    void reset(){head=0;n=0;ticket=0;cursor=0;}
    const Packet& at(int k)const{return history[(head+k)%limit];}
    double start(int k)const{return time[(head+k)%limit];}
    bool valid(const Packet& p,uint32_t serial)const{
        return serial&&p.header.tag==magic&&p.header.bytes==sizeof(Packet)&&p.header.n==count&&
           p.header.epoch==serial&&p.header.seconds==serial*dt&&p.header.timeStep==dt&&
           p.header.depth>.1f&&p.header.depth<4&&p.header.rate==speed;
    }
    void* prepare(uint32_t serial,size_t offset,size_t size){
        if(!serial||size!=part)return nullptr;
        if(!offset){ticket=serial;cursor=0;}
        if(ticket!=serial||cursor!=offset||offset>sizeof(Packet)-part)return nullptr;
        cursor+=size;
        return reinterpret_cast<uint8_t*>(&pending)+offset;
    }
    bool insert(const Packet& p,uint32_t serial,double from){
        if(!valid(p,serial)||!std::isfinite(from)||(n&&from<=start(n-1)))return false;
        int next=(head+n)%limit;
        history[next]=p;time[next]=from;
        surfaces[next].deposit(p);
        static std::atomic<uint64_t> nextId{1};
        identities[next]=nextId.fetch_add(1,std::memory_order_relaxed);
        if(n==limit)head=(head+1)%limit;
        else n++;
        return true;
    }
    bool activate(uint32_t serial,double from){
        if(ticket!=serial||cursor!=sizeof(Packet))return false;
        cursor=0;ticket=0;
        return insert(pending,serial,from);
    }
    Segment sample(double t)const{
        if(!n||t<start(0)||!std::isfinite(t))return {};
        int k=n-1;
        while(k>0&&t<start(k))k--;
        const Packet* a=&at(k);const Packet* b=a;
        double f=0;
        if(k+1<n){
            double span=start(k+1)-start(k);
            auto& target=at(k+1);
            // Bridge a short packet loss on the same trajectory, using
            // the nearest sliding image of every measured endpoint.
            // Advancing only the final nominal interval preserves the
            // hold after a long delivery stall. A long gap or a new
            // solver generation has no trustworthy intermediate path.
            uint32_t steps=target.header.epoch-a->header.epoch;
            if(steps>=1&&steps<=4&&target.header.trajectory==a->header.trajectory){
                b=&target;
                f=std::clamp(1-(start(k+1)-t)/std::min(.55,span),0.,1.);
            }
        }
        return {a,b,f,slide(a->header.seconds+(b->header.seconds-a->header.seconds)*f),
                &surfaces[(head+k)%limit],&surfaces[(head+k+int(b!=a))%limit]};
    }
};
inline Timeline timeline;
}
