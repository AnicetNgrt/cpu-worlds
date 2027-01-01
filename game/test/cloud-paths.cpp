// Check a ray before and after forward flight, through a zoom and across
// projected integration boundaries. A finite path must never integrate
// beyond its end or change when additional depth queries are inserted.
// Find stations from the weather file so a new material exercises this check.
#include <cmath>
#include <cstring>
#include <algorithm>
#include <cstdio>
#include "core.h"
#include "simd.hpp"
#include "daylight.hpp"
#include <atomic>
#include <memory>
#include <mutex>
#include <sched.h>
#include <stdexcept>
#include <string>
#include <vector>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
namespace peri {
#include "airbank.hpp"
#include "near-sky.hpp"
namespace pelagic {
#include "radial.hpp"
}
// Keep the meteorological input fixed while the sample path moves.
namespace nearsky { inline void condensed(I,double,F& low,F& high){low=high=F(1.f);} }
#include "near-sky-read.hpp"
}

using namespace peri;
using namespace peri::nearsky;
namespace {
struct Station {
    cube::D up,east,north;
    double radius;
};
struct Path { V p,d; F h; };
static Path makePath(const Station& a,double up,double advance){
    Path p;
    for(int lane=0;lane<16;lane++){
        const double azimuth=2*M_PI*(double(lane)+.37)/16.;
        const cube::D east=a.east*std::cos(azimuth)+a.north*std::sin(azimuth);
        const cube::D ray=a.up*up+east*std::sqrt(1.-up*up);
        const cube::D eye=a.up*a.radius+ray*advance;
        p.p.x.v[lane]=float(eye.x);p.p.y.v[lane]=float(eye.y);p.p.z.v[lane]=float(eye.z);
        p.d.x.v[lane]=float(ray.x);p.d.y.v[lane]=float(ray.y);p.d.z.v[lane]=float(ray.z);
        p.h.v[lane]=float(std::sqrt(cube::dot(eye,eye))-10.);
    }
    return p;
}
constexpr float reach=.025f;
struct Record {F a[fields];};
static Record view(const Path& p,double time,F width,float distance=1.e3f){
    F stop[1]={distance};
    Record r;
    look(p.p,p.h,p.d,norm(V(sunDir)),width,time,stop,r.a,0);
    return r;
}

struct Advance {
    int invalid=0,rays=0,wet=0,visible=0,shifts=0,large=0,lenses=0;
    int horizon=0;
    double sum=0,worst=0,zoom=0,horizonError=0;
    void probe(const Sky& s,const Station& a,double mu,double time){
        const Path start=makePath(a,mu,0.);
        const auto first=view(start,time,1.e-6f,reach);
        for(int j=0;j<16;j++){
            ++rays;
            const float t=first.a[4].v[j];
            invalid+=!(t>=0.f&&t<=1.f);
            visible+=(t>.05f&&t<.95f);
            wet+=(t<.95f);
        }
        // Even the wider of these sensors sees less than five metres
        // at the far end. The same centres and lighting apply throughout.
        for(float width:{20.e-6f,180.e-6f}){
            const auto focused=view(start,time,width,reach);
            // At a water tangent the same detector physically contains
            // two directions. Track that split separately from centres
            // that integrate precisely the same resolved material.
            const float altitude=start.h.v[0];
            const F margin=sqrtF(F(std::max(0.f,(altitude-sea)*(20.f+altitude+sea))))+dot(start.p,start.d);
            const Mask split=absF(margin)<F(.5f*width*ball);
            for(int j=0;j<16;j++)for(int k=0;k<fields;k++){
                const double change=std::abs(focused.a[k].v[j]-first.a[k].v[j]);
                invalid+=!std::isfinite(change);
                if(split&(1u<<j)){horizonError=std::max(horizonError,change);++horizon;}
                else {zoom=std::max(zoom,change);++lenses;}
            }
        }
        // Locate clear prefixes independently by sampling the unreduced
        // material every metre. A ray beginning in cloud should lose
        // extinction as the observer moves through it.
        Round live(s,time);
        F tau(0.f);
        for(int m=1;m<=57;m++){
            const Path q=makePath(a,mu,(m-.5)*1.e-6);
            Here h;
            find<false>(s,live,q.p,q.h,F(float(mu)),q.d,F(1.e-9f),0xffff,h);
            tau=tau+mask(sq(hi(h.thick,F(0)))+sq(h.rain),h.found)*1.e-6f;
            if(m!=16&&m!=57)continue;
            const Path to=makePath(a,mu,m*1.e-6);
            if(to.h.v[0]<sea)continue;
            const auto end=view(to,time,1.e-6f,reach-m*1.e-6f);
            for(int j=0;j<16;j++)if(tau.v[j]<1.e-5f){
                const double t=end.a[4].v[j],change=std::abs(t-first.a[4].v[j]);
                invalid+=!(t>=0.&&t<=1.);
                sum+=change;worst=std::max(worst,change);
                large+=change>.2;++shifts;
            }
        }
    }
};

struct Depth {
    int invalid=0,rays=0,wet=0,behind=0,lit=0,translucent=0,different=0,matched=0;
    double late=0,worst=0,rise=0;
    void probe(const Station& a,double mu,double time){
        const Path start=makePath(a,mu,0.);
        constexpr int count=30;
        F stops[count],stack[count*fields];
        for(int i=0;i<count;i++){
            // Five closely spaced queries at six physical ranges.
            const float distance=std::ldexp(.0008f,i/5);
            stops[i]=F(distance+float(i%5)*7.5e-6f);
        }
        const float width=1.e-6f;
        look(start.p,start.h,start.d,norm(V(sunDir)),F(width),time,stops,stack,count-1);
        for(int i=0;i<count;i++){
            for(int j=0;j<16;j++){
                ++rays;
                const float t=stack[i*fields+4].v[j],d=stack[i*fields+5].v[j];
                invalid+=!(t>=0.f&&t<=1.f&&d>=0.f);
                wet+=(t<.95f);translucent+=t>.05f&&t<.95f;
                const double excess=(d-(1.-t)*stops[i].v[j])*1.e6;
                late=std::max(late,excess);behind+=excess>.05;
                if(i){
                    const double lighter=t-stack[(i-1)*fields+4].v[j];
                    lit+=lighter>.000005;
                    rise=std::max(rise,lighter);
                }
            }
            if(i%5!=3)continue;
            const auto one=view(start,time,width,stops[i].v[0]);
            for(int j=0;j<16;j++)for(int k=0;k<fields;k++){
                const double delta=std::abs(stack[i*fields+k].v[j]-one.a[k].v[j]);
                invalid+=!std::isfinite(delta);different+=delta>1.e-6;++matched;
                worst=std::max(worst,delta);
            }
        }
    }
};

struct Orbit {
    int invalid=0,rays=0,wet=0,visible=0,large=0;
    double sum=0,worst=0,light=0;
    void probe(const Path& p,double time,F width){
        const auto lower=view(p,time,width*(1.f-1.e-6f));
        const auto upper=view(p,time,width*(1.f+1.e-6f));
        for(int j=0;j<16;j++){
            ++rays;
            const float a=lower.a[4].v[j],b=upper.a[4].v[j];
            invalid+=!(a>=0.f&&a<=1.f&&b>=0.f&&b<=1.f);
            visible+=(a>.05f&&a<.95f);
            wet+=(a<.95f);
            const double change=std::abs(a-b);
            large+=change>.005;
            sum+=change;worst=std::max(worst,change);
            for(int f=0;f<4;f++){
                const double change=std::abs(upper.a[f].v[j]-lower.a[f].v[j]);
                invalid+=!std::isfinite(change);
                light=std::max(light,change);
            }
        }
    }
    bool report(const char* label)const{
        const double mean=sum/std::max(rays,1);
        std::printf("%s rays %d, wet %d, translucent %d, invalid %d, |dT| %.8g mean %.8g max (>0.005 %d), |dL| %.8g max\n",
            label,rays,wet,visible,invalid,mean,worst,large,light);
        return rays&&wet&&!invalid&&mean<.00005&&worst<.01&&light<.05;
    }
};
}
int main(){
    if(!nearsky::there()){std::fprintf(stderr,"Set PERI_NEAR_SKY to the worker volume.\n");return 2;}
    const Sky& s=sky();
    const int w=s.head.weather;
    struct Site {unsigned score=~0u;int x=0,y=0,face=0,deck=0;};
    Site stations[16][4];
    // Choose dispersed cells for every forecast kind, at several
    // elevations. Choosing sites by map index keeps the set repeatable.
    for(int f=0;f<6;f++)for(int y=0;y<w;y++)for(int x=0;x<w;x++){
        const Place& q=s.place(f,x,y);
        for(int deck=0;deck<2;deck++){
            const int kind=deck?q.kind>>4:q.kind&15;
            if(kind==15||!s.head.kind[kind].n||!(deck?q.highCover:q.cover))continue;
            unsigned h=unsigned((f*w+y)*w+x)+1u;
            h=(h^(h>>16))*0x7feb352du;h=(h^(h>>15))*0x846ca68bu;h^=h>>16;
            auto& target=stations[kind][h&3u];
            if(h<target.score)target={h,x,y,f,deck};
        }
    }
    int found=0,kinds=0;
    Advance flight;
    Depth depth;
    Orbit entry,exit;
    for(int i=0;i<16;i++){
        const Kind& k=s.head.kind[i];
        const int before=found;
        for(int z=0;z<4;z++){
            const auto& spot=stations[i][z];
            if(spot.score==~0u)continue;
            const auto& q=s.place(spot.face,spot.x,spot.y);
            const auto u=Sky::to_game(cube::direction(spot.face,(2.*spot.x+1.)/w-1.,(2.*spot.y+1.)/w-1.));
            const cube::D up={u.x,u.y,u.z};
            const auto east=cube::unit(cube::cross({0,0,1},up));
            const double bottom=spot.deck?q.highBase*80.:q.base*40.;
            const double rise=(k.m-s.inside[i])*k.step*(spot.deck?1.:q.stretch/64.);
            const double height=std::max(100.,bottom+(.35*z-.12)*rise);
            const Station station{up,east,cube::cross(up,east),10.+sea+height*1.e-6};
            for(double slope:{-.99,-.67,-.23,-.074,-.018,0.,.018,.074,.23,.67,.99}){
                flight.probe(s,station,slope,s.head.time+13.25);
                depth.probe(station,slope,s.head.time+13.25);
            }
            for(double orbit:{.088,.18,.75,1.3,4.7}){
                const Station high{up,east,cube::cross(up,east),10.+sea+orbit};
                for(double slope:{-1.,-.995,-.94,-.79,-.56,-.39}){
                    const Path p=makePath(high,slope,0.);
                    const pelagic::Radial shell(10.f,p.h.v[0],-dot(p.p,p.d));
                    const V foot=p.p+p.d*shell.pivot;
                    const F impact=dot(foot,foot);
                    const F top(Projection::layerTop);
                    const F front=shell.enter(top,shell.root(top,impact));
                    if(any(front<.01f)||any(impact>sq(F(10.f+sea))))continue;
                    entry.probe(p,s.head.time+13.25,Projection::startBlend/front);
                    exit.probe(p,s.head.time+13.25,Projection::endBlend/front);
                }
            }
            ++found;
        }
        kinds+=found>before;
    }
    const double mean=flight.sum/std::max(flight.shifts,1);
    std::printf("Kinds %d, stations %d, rays %d, wet %d, translucent %d, invalid %d\n",
        kinds,found,flight.rays,flight.wet,flight.visible,flight.invalid);
    std::printf("Resolved lens channels %d max %.8g, clear advances %d mean |dT| %.8g max %.8g (>0.2 %d)\n",
        flight.lenses,flight.zoom,flight.shifts,mean,flight.worst,flight.large);
    std::printf("Split horizon channels %d max %.8g\n",flight.horizon,flight.horizonError);
    std::printf("Beyond query %d worst %.8g m of weighted distance, transmission increases %d max %.8g\n",
        depth.behind,depth.late,depth.lit,depth.rise);
    std::printf("Matched %d channels, %d disagree, max difference %.8g\n",depth.matched,depth.different,depth.worst);
    const bool lower=entry.report("lower"),upper=exit.report("upper");
    return !kinds||!flight.shifts||!flight.wet||flight.invalid||flight.zoom!=0.||
           mean>.002||flight.worst>.2||!depth.wet||depth.invalid||depth.behind||
           depth.lit||depth.different||!lower||!upper;
}
