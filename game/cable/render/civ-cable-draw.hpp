#pragma once
// Renderer side of the elevator: packs rays, supplies the engine's own light at the place that was hit, blends by covered share of the pixel.
#include "civ-cable.hpp"
#include "spindle-view.hpp"
#include "foliage-path.hpp"
#include <cstdlib>
#include <cstring>
#include <mutex>
namespace peri::cabledraw {
constexpr int lanes=int(sizeof(F)/sizeof(float));
inline F take(const float* p){F v;std::memcpy(&v,p,sizeof v);return v;}
inline void give(float* p,F v){std::memcpy(p,&v,sizeof v);}
inline void give(float (&p)[3][cable::most],V v){give(p[0],v.x);give(p[1],v.y);give(p[2],v.z);}
inline bool on(){static const bool set=[]{const char* p=std::getenv("PERI_CIV_CABLE");return p&&*p=='1';}();return set;}      // does not hang on the city's switch
inline double warm(){return on()?cable::warm():0;}      // before the worker joins
struct Trunk {
    std::shared_ptr<const cable::View> view;const pelagic::Eclipse* eclipse=nullptr;float seconds=0;
    explicit operator bool()const{return bool(view);}
    static Trunk get(const Camera& c,const pelagic::Eclipse& e){
        Trunk t;if(!on())return t;const auto p=lift::observer(c);const double eye[3]={p.x,p.y,p.z};
        // Whoever stands on the far side of the planet has all of it below the horizon.
        const double R=double(spindle::sea),up_=p.y+R,far_=std::sqrt(p.x*p.x+up_*up_+p.z*p.z);if(far_<R+60e3&&up_<.2*far_)return t;
        const double time=c.preciseTime(),pixel=2.*c.tanHalf/c.h;
        static std::mutex door;static double held[5];static std::shared_ptr<const cable::View> last;std::lock_guard<std::mutex> hold(door);const double id[5]={eye[0],eye[1],eye[2],time,pixel};
        if(!last||std::memcmp(id,held,sizeof id)){last=cable::prepare(eye,time,pixel);std::memcpy(held,id,sizeof id);}
        t.view=last;t.eclipse=&e;t.seconds=c.time;return t;
    }
    void draw(V dir,F width,V& color,F& depth)const{
        cable::Rays r;std::memset(&r,0,sizeof r);give(r.d,lift::frame(dir));give(r.far,lo(1.e12f,depth*1.e6f));give(r.pixel,width);
        cable::First f;std::memset(&f,0,sizeof f);const unsigned bits=cable::trace(*view,r,lanes,f);if(!bits)return;
        for(int i=0;i<cable::most;++i)if(!(bits>>i&1)){f.up[1][i]=1;f.t[i]=1;}
        const V local(take(f.up[0]),take(f.up[1]),take(f.up[2])),up=lift::packet(spindle::side)*local.x+lift::packet(spindle::up)*local.y+lift::packet(spindle::pole)*local.z;
        const F high=take(f.height);const V k=key(),s=sunlight(),kl=lift::frame(k),sl=lift::frame(s);
        // Low down the engine's own field: air, cloud, eclipse, sky dome. Above the air: the bare suns, the planet's shadow and the light the lit planet returns.
        const F space=smooth(60000.f,140000.f,high);cable::Light l;std::memset(&l,0,sizeof l);V b0(0),b1(0),top(0),rim(0),low(0);
        if(any(space<1.f)){
            static thread_local foliage::Field field;field.at(up,hi(7790.f,lo(140000.f,high)+7790.f),seconds,eclipse,take(f.t)*width);
            const F air=1.f-space;if(field.primary)b0=field.keyLight*air;if(field.warm)b1=field.red*air;top=foliage::positive(field.up)*air;rim=foliage::positive(field.rim)*air;low=foliage::positive(field.down)*air;
        }
        if(any(space>0.f)){
            const V a=radiometry::primary(),b=radiometry::amber();b0=b0+a*(lift::visibility(kl,high)*space);b1=b1+b*(lift::visibility(sl,high)*space);
            const auto day=[](F m){return sq(sat(m*.8f+.2f));};const F away=sq(float(spindle::sea)/(float(spindle::sea)+hi(0.f,high))),left=hi(0.f,float(spindle::span)-high),other=sq(float(spindle::moon)/(float(spindle::moon)+left));
            const V earth=V(.24f,.29f,.36f)*(a*day(kl.y)+b*day(sl.y))*away,moon=V(.12f,.11f,.10f)*(a*day(-kl.y)+b*day(-sl.y))*other;
            low=low+(earth+V(.0004f))*space;top=top+(moon+V(.0004f))*space;rim=rim+((earth+moon)*.4f+V(.0004f))*space;
        }
        alignas(64) float q[cable::most];const auto one=[&](float* to,V v){give(q,v.x);to[0]=q[0];give(q,v.y);to[1]=q[0];give(q,v.z);to[2]=q[0];};one(l.to[0],kl);one(l.to[1],sl);
        give(l.beam[0],b0);give(l.beam[1],b1);give(l.up,top);give(l.rim,rim);give(l.down,low);
        alignas(64) float rgb[3][cable::most]{},alpha[cable::most]{},deep[cable::most]{};cable::shade(*view,r,lanes,l,rgb,alpha,deep);
        const F a=take(alpha),z=take(deep);const V light(take(rgb[0]),take(rgb[1]),take(rgb[2]));
        color=sel(a>0.f,foliage::display(color*color*(1.f-a)+light),color);depth=sel(z>0.f,z*1.e-6f,depth);
    }
};
}
