// A detector crossing a projected integration radius must never
// change cloud opacity discontinuously. Test every available forecast kind.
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
struct Record {F a[fields];};

static Record view(const Path& p,double time,F width){
    F stop[1]={F(1.e3f)};
    Record r;
    const V up=norm(cross(p.d,cross(p.p,p.d))),right=cross(p.d,up);
    F sn,cs;
    for(int lane=0;lane<16;lane++){
        sn.v[lane]=std::sin(float(lane)*float(M_PI/16.));
        cs.v[lane]=std::cos(float(lane)*float(M_PI/16.));
    }
    const V u=(up*cs-right*sn)*width,v=(right*cs+up*sn)*width;
    sensor(p.p,p.h,p.d,norm(V(sunDir)),width,time,stop,r.a,0,F(0),&u,&v);
    return r;
}
struct Statistics {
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
        return rays&&wet&&!invalid&&mean<.00005&&worst<.005&&light<.01;
    }
};
}
int main(){
    if(!nearsky::there()){std::fprintf(stderr,"Set PERI_NEAR_SKY to the worker volume.\n");return 2;}
    const Sky& s=sky();
    const int w=s.head.weather;
    if(!(s.radialFrequency>0.f))return 2;
    const F pitch=F(1.f/s.radialFrequency);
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
    Statistics horizon,near,far,wide;
    for(int i=0;i<16;i++){
        const int before=found;
        for(int z=0;z<4;z++){
            const auto& spot=stations[i][z];
            if(spot.score==~0u)continue;
            const auto u=Sky::to_game(cube::direction(spot.face,(2.*spot.x+1.)/w-1.,(2.*spot.y+1.)/w-1.));
            const cube::D up={u.x,u.y,u.z};
            const auto east=cube::unit(cube::cross({0,0,1},up));
            for(double height:{.105,.320,1.3,6.7}){
                const Station station{up,east,cube::cross(up,east),10.+sea+height};
                for(double rise:{-.0003,.0000,.00027,.0018,.0043,.0075,.0105}){
                    const double ratio=(10.+double(sea)+rise)/station.radius;
                    const double slope=-std::sqrt(1.-ratio*ratio);
                    const Path p=makePath(station,slope,0.);
                    const F pivot=0.f-dot(p.p,p.d);
                    const double phase=s.head.time+72.75;
                    const F seaTangent=F(float(std::sqrt(height*(2.*(10.+double(sea))+height))));
                    F tilt;
                    for(int lane=0;lane<16;lane++){
                        const double angle=lane*M_PI/16;
                        tilt.v[lane]=float(std::abs(std::cos(angle))+std::abs(std::sin(angle)));
                    }
                    const F width=absF(pivot-seaTangent)*(2.f/ball)/tilt;
                    if(rise!=0. && rise<.003)horizon.probe(p,phase,hi(width,1.e-7f));
                    if(rise>.0000){
                        near.probe(p,phase,pitch/pivot);
                        far.probe(p,phase,pitch*2.f/pivot);
                        wide.probe(p,phase,pitch*4.f/pivot);
                    }
                }
            }
            ++found;
        }
        kinds+=found>before;
    }
    std::printf("Kinds %d, stations %d\n",kinds,found);
    const bool a=horizon.report("surface"),b=near.report("narrow"),c=far.report("wide"),d=wide.report("angle");
    return !kinds||!a||!b||!c||!d;
}
