#pragma once
// Renderer side of the elevator: packs rays, supplies the engine's own light at the place that was hit, blends by covered share of the pixel.
#include "civ-cable.hpp"
#include "ride-wire.hpp"
#include "spindle-view.hpp"
#include "foliage-path.hpp"
#include "iris.hpp"
#include "civ-shelter.hpp"
// Older elevator objects do not have these two: then nothing is closed.
namespace cable {inline namespace v1 {
__attribute__((weak)) double ringInside(const double eye[3]);
__attribute__((weak)) double ringReach(const double eye[3],const double dir[3],const double sun[3]);
__attribute__((weak)) double deckDay(const double eye[3],const double sun[3]);
}}
#include <cstdlib>
#include <cstring>
#include <mutex>
namespace peri::cabledraw {
constexpr int lanes=int(sizeof(F)/sizeof(float));
inline F take(const float* p){F v;std::memcpy(&v,p,sizeof v);return v;}
inline void give(float* p,F v){std::memcpy(p,&v,sizeof v);}
inline void give(float (&p)[3][cable::most],V v){give(p[0],v.x);give(p[1],v.y);give(p[2],v.z);}
inline bool on(){static const bool set=[]{const char* p="1";return p&&*p=='1';}();return set;}      // does not hang on the city's switch
inline double warm(){return on()?cable::warm():0;}      // before the worker joins
// One view per eye, time and pixel for every strip and for the meter.
inline std::shared_ptr<const cable::View> viewAt(const double (&eye)[3],double time,double pixel,const ridewire::Cars& now){
    static std::mutex door;static double held[5];static ridewire::Cars cars;static std::shared_ptr<const cable::View> last;std::lock_guard<std::mutex> hold(door);const double id[5]={eye[0],eye[1],eye[2],time,pixel};
    const auto same=[&]{if(now.count!=cars.count)return false;for(int i=0;i<now.count;++i){const auto &a=now.car[i],&b=cars.car[i];if(a.lane!=b.lane||a.type!=b.type||a.seed!=b.seed||a.height!=b.height||a.roll!=b.roll||a.own!=b.own)return false;}return true;};
        if(!last||std::memcmp(id,held,sizeof id)||!same()){
            if(now.count){
                cable::Riders all;cable::Rider other[9];const auto give=[](const ridewire::Car& q){cable::Rider r;r.lane=q.lane;r.type=q.type;r.seed=q.seed;r.height=q.height;r.roll=q.roll;return r;};
                for(int i=0;i<now.count;++i)if(now.car[i].own)all.own=give(now.car[i]);else other[all.count++]=give(now.car[i]);
                all.others=other;last=cable::prepare(eye,time,pixel,&all);
            }else last=cable::prepare(eye,time,pixel);
            std::memcpy(held,id,sizeof id);cars=now;
        }
    return last;
}
// For the exposure: is the eye between walls of the elevator? 128 even
// directions. One wall, however near, fills half of them at the most, a
// hall fills them all: 0 up to .55, 1 from .85 on.
inline double closed(const Camera& c){
    if(!on())return 0.;
    const auto p=lift::observer(c);const double eye[3]={p.x,p.y,p.z};
    if(p.x*p.x+p.z*p.z>1.e12||p.y<0.||p.y>double(spindle::span))return 0.;
    static thread_local struct {double id[5]{};double value=-1.;} kept;
    const double id[5]={eye[0],eye[1],eye[2],c.preciseTime(),2.*c.tanHalf/c.h};
    if(kept.value>=0.&&!std::memcmp(id,kept.id,sizeof id))return kept.value;
    const auto view=viewAt(eye,id[3],id[4],ridewire::read(c));int met=0;constexpr int all=128;
    if(view)for(int k=0;k<all;k+=lanes){
        cable::Rays r;std::memset(&r,0,sizeof r);cable::First f;std::memset(&f,0,sizeof f);
        for(int i=0;i<lanes;++i){
            const double y=1.-(2*(k+i)+1.)/all,s=std::sqrt(1.-y*y),a=2.399963229728653*(k+i);
            r.d[0][i]=float(s*std::cos(a));r.d[1][i]=float(y);r.d[2][i]=float(s*std::sin(a));r.far[i]=3.e5f;r.pixel[i]=.002f;
        }
        met+=__builtin_popcount(cable::trace(*view,r,lanes,f)&((1u<<lanes)-1u));
    }
    const double x=std::clamp((double(met)/all-.55)/.30,0.,1.);
    std::memcpy(kept.id,id,sizeof id);return kept.value=x*x*(3.-2.*x);
}
inline bool ringFrame(const Camera& c,double (&eye)[3]){
    if(!on()||!cable::ringInside||!cable::ringReach)return false;
    const auto p=lift::observer(c);eye[0]=p.x;eye[1]=p.y;eye[2]=p.z;
    return p.x*p.x+p.z*p.z<1.e12&&p.y>0.&&p.y<double(spindle::span);
}
inline double ringClosed(const Camera& c){
    double eye[3];if(!ringFrame(c,eye))return 0.;
    return cable::ringInside(eye);
}
// The light of the whole hall is asked for over the towers, 1 km towards the
// axis, so that no wall, tree or tower beside the eye moves it. Below the
// glass roof that point slides back to the eye.
inline double ringPasses(const Camera& c,ephemeris::Vector way,ephemeris::Vector sun){
    double eye[3];if(!ringFrame(c,eye))return 1.;
    const double r=std::hypot(eye[0],eye[2]),in=cable::ringInside(eye);
    if(r>6.e4&&in>0.){      // not on the decks round the trunk: there that point can lie in the sun
        const double over[3]={eye[0]*(1.-1000./r),eye[1],eye[2]*(1.-1000./r)},k=1.-1000.*std::min(in,cable::ringInside(over))/r;
        eye[0]*=k;eye[2]*=k;
    }
    const auto w=lift::basis({way.x,way.y,way.z}),s=lift::basis({sun.x,sun.y,sun.z});
    const double d[3]={w.x,w.y,w.z},k[3]={s.x,s.y,s.z};return cable::ringReach(eye,d,k);
}
inline double underDeck(const Camera& c,ephemeris::Vector sun){
    double eye[3];if(!ringFrame(c,eye))return 0.;
    const auto s=lift::basis({sun.x,sun.y,sun.z});const double k[3]={s.x,s.y,s.z};return cable::deckDay(eye,k);
}
// PERI_CIV_SHELTER=1: rooms that a place describes itself (civ-shelter.hpp). The more closed source answers.
inline double roomClosed(const Camera& c,double (&eye)[3]){
    if(c.nearBody<0||::peri::shelter::rooms().empty())return 0.;
    for(int i=0;i<3;++i)eye[i]=c.nearEye[i]*1.e6;
    return ::peri::shelter::closedAt(c.nearBody,eye);
}
// PERI_CIV_INDOOR_RING=0: the meter knows only the rooms that places describe; the ring stays as without PERI_CIV_INDOOR.
inline const bool ringCounts=[]{const char* q="1";return !(q&&q[0]=='0'&&!q[1]);}();
inline double jointClosed(const Camera& c){double eye[3];return std::max(ringCounts?ringClosed(c):0.,roomClosed(c,eye));}
inline double jointPasses(const Camera& c,ephemeris::Vector way,ephemeris::Vector sun){
    double eye[3];const double room=roomClosed(c,eye);if(room<=0.||(ringCounts&&room<=ringClosed(c)))return ringPasses(c,way,sun);
    const double w[3]={way.x,way.y,way.z};return ::peri::shelter::passesAt(c.nearBody,eye,w);
}
// Full suns that arrive at the eye by the mirrors of a closed place. sun: as in jointPasses
inline double jointArrives(const Camera& c,ephemeris::Vector sun){
    if(c.nearBody<0||::peri::shelter::rooms().empty())return 0.;double eye[3];for(int i=0;i<3;++i)eye[i]=c.nearEye[i]*1.e6;
    const double w[3]={sun.x,sun.y,sun.z};return ::peri::shelter::arrivesAt(c.nearBody,eye,w);
}
// The light of the car's and the halls' lamps at the eye, linear red, green, blue; false and untouched away from them. For the exposure's own sum over all places (a70b).
inline bool lamplight(const Camera& c,float* rgb){
    if(!on())return false;
    const auto p=lift::observer(c);const double eye[3]={p.x,p.y,p.z};
    if(p.x*p.x+p.z*p.z>1.e12||p.y<0.||p.y>double(spindle::span))return false;
    float light[3]{};const auto view=viewAt(eye,c.preciseTime(),2.*c.tanHalf/c.h,ridewire::read(c));
    if(!view||!(cable::lamplight(*view,light)>0.))return false;
    std::memcpy(rgb,light,sizeof light);return true;
}
inline const bool metered=[]{meter::FieldLight::enclosed=&closed;meter::FieldLight::shelter={&jointClosed,&jointPasses,&jointArrives};if(cable::deckDay&&ringCounts)meter::FieldLight::deckDay=&underDeck;return true;}();
struct Trunk {
    // The projected view is shared, but this wrapper and its pending fill
    // belong to one render strip. Keep the original transmittance and the
    // already weighted cable light until Aurelia is behind them.
    const orbitmap::Family::Lens* chart=nullptr;
    double outer=0;
    struct Fill {V energy;F opacity,distance;};
    mutable std::optional<Fill> fill;
    mutable bool defer=false;
    void finish(V& color,F depth)const{
        auto& pending=*fill;
        auto visible=(pending.opacity>0)&(pending.distance<depth);
        color=sel(visible,foliage::display(color*color*(1.f-pending.opacity)+pending.energy),color);
        fill.reset();
    }
    std::shared_ptr<const cable::View> view;const pelagic::Eclipse* eclipse=nullptr;float seconds=0;
    explicit operator bool()const{return bool(view);}
    static Trunk get(const Camera& camera,const pelagic::Eclipse& e,
                     const orbitmap::Family& charts,bool local){
        Trunk t;
        if(!on()||(!local&&!charts.all))return t;
        if(charts.lens[0].rotated)t.chart=&charts.lens[0];
        const Camera& c=t.chart?*t.chart->cam:camera;
        const auto p=lift::observer(c);const double eye[3]={p.x,p.y,p.z};
        // The hull is contained within 52 km of the axis. Enlarge both
        // endpoint ranges by 200 km, including terminal and lens margins.
        t.outer=.2+1.e-6*std::max(p.length(),(p-lift::D{0,spindle::span,0}).length());
        // Whoever stands on the far side of the planet has all of it below the horizon.
        const double R=double(spindle::sea),up_=p.y+R,far_=std::sqrt(p.x*p.x+up_*up_+p.z*p.z);if(far_<R+60e3&&up_<.2*far_)return t;
        const double time=c.preciseTime(),pixel=2.*c.tanHalf/c.h;
        t.view=viewAt(eye,time,pixel,ridewire::read(camera));t.eclipse=&e;t.seconds=c.time;return t;
    }
    // Inside an elevator car that fills this packet with solid things: nothing behind them can be seen.
    bool boxed(V dir,F width)const{
        if(!view)return false;
        if(chart)dir=chart->turn(dir);
        cable::Rays r;std::memset(&r,0,sizeof r);give(r.d,lift::frame(dir));give(r.pixel,width);return cable::boxed(*view,r,lanes);
    }
    void draw(V dir,F width,V& color,F& depth)const{
        if(chart)dir=chart->turn(dir);
        cable::Rays r;std::memset(&r,0,sizeof r);give(r.d,lift::frame(dir));give(r.far,lo(1.e12f,depth*1.e6f));give(r.pixel,width);
        cable::First f;std::memset(&f,0,sizeof f);const unsigned bits=cable::trace(*view,r,lanes,f);if(!bits)return;
        std::optional<ephemeris::Scope> source;
        if(chart)source.emplace(0,chart->cam->preciseTime());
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
        F a=take(alpha);const F z=take(deep);const V light(take(rgb[0]),take(rgb[1]),take(rgb[2]));
        if(defer){
            // Opaque cable lanes already shorten depth, so the giant
            // cannot overwrite those hits. The other lanes need one
            // alpha composite after the giant, respecting nearer solids.
            F partial=sel(z>0,F(0),a);
            if(any(partial>0)){
                fill.emplace(Fill{light,partial,take(f.t)*1.e-6f});
                a=sel(partial>0,F(0),a);
            }
        }
        color=sel(a>0.f,foliage::display(color*color*(1.f-a)+light),color);depth=sel(z>0.f,z*1.e-6f,depth);
    }
};
}
