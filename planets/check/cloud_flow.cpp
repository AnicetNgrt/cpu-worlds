// Check area, advection, scattering azimuth and shadow orientation
// across both decks of the weather atlas, independent of the camera.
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
int main(){
    if(!nearsky::there()){std::fprintf(stderr,"Set PERI_NEAR_SKY to the worker volume.\n");return 2;}
    const Sky& s=sky();
    const double t=s.head.time+250000.125,dt=137.125;
    const int w=s.head.weather,row=s.line();
    long long count=0,broken=0,rotated=0;
    double area=0.,drift=0.,advection=0.,sunlight=0.,edge=0.;
    #pragma omp parallel for reduction(+:count,broken,rotated) reduction(max:area,drift,advection,sunlight,edge) schedule(static)
    for(int f=0;f<6;f++)for(int y=f;y<w;y+=13)for(int x=0;x<w;x+=16){
        const I block=addi(ivec((f*row+y+1)*row+x+1),_mm512_setr_epi32(0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15));
        Round a(s,t),b(s,t+dt);
        a.enter(block,0xffff);b.enter(block,0xffff);
        for(int deck=0;deck<2;deck++){
            const auto& p=a.at(deck,0,0xffff);
            const auto& q=b.at(deck,0,0xffff);
            V center(p.q[0],p.q[1],p.q[2]),east=norm(cross(Sky::axes().pole,center)),up=norm(center);
            V north=cross(up,east);
            const F width=pick(s.wide,p.kind);
            const V ex=V(p.q[3],p.q[4],p.q[5])*width,ey=p.side*width;
            const F determinant=dot(cross(ex,ey),up);
            const F e[2]={dot(ex,east),dot(ey,east)},n[2]={dot(ex,north),dot(ey,north)};
            const V sun=norm(east+north*.27f+up*.7f);
            const auto lamp=sunDirections(center,sun,p.phase);
            const F angle=toF(lamp.bearing[0])+(lamp.weights[1]+lamp.weights[3]);
            const F sx=dot(sun,ex),sy=dot(sun,ey);
            // Sample the tangent frame away from the chart centre.
            // A chart near either pole must retain the same physical
            // axis even if local geographic east has rotated.
            const V out=norm(center+(east*.83f+north*.54f)*width*toF(pick(s.n,p.kind))*.5f);
            const V projected=norm(ex-out*dot(ex,out));
            const V normal=cross(out,projected);
            const auto corner=sunDirections(out,sun,p.phase);
            const F turn=toF(corner.bearing[0])+(corner.weights[1]+corner.weights[3]);
            const F dx=dot(sun,projected),dy=dot(sun,normal);
            const F patch=toF(p.kind),heading=toF(p.turn);
            for(int j=0;j<16&&x+j<w;j++)if(p.there&(1<<j)){
                const int k=int(patch.v[j]),span=std::max(1,s.head.kind[k].span);
                const Place& wind=s.place(f,(x+j)/span*span+span/2,y/span*span+span/2);
                const double da=std::abs(std::remainder(angle.v[j]-std::atan2(double(sy.v[j]),double(sx.v[j]))*(4./M_PI),8.));
                const double df=std::abs(std::remainder(turn.v[j]-std::atan2(double(dy.v[j]),double(dx.v[j]))*(4./M_PI),8.));
                edge=std::max(edge,df);
                const double error=std::abs(determinant.v[j]-1.);
                broken+=!(error<1.e-5&&da<.0002&&df<.0002);
                area=std::max(area,error);sunlight=std::max(sunlight,da);
                rotated+=std::abs(std::remainder(std::atan2(double(n[0].v[j]),double(e[0].v[j]))-heading.v[j]*(M_PI/8.),2.*M_PI))>1.e-3;
                for(int l=0;l<2;l++){
                    const double advected=.5*(wind.wind[2*deck]*double(e[l].v[j])+wind.wind[2*deck+1]*double(n[l].v[j]));
                    const double velocity=p.q[8+l].v[j];
                    const double dv=std::abs(velocity*s.head.kind[k].wide+advected);
                    const double begin=p.q[6+l].v[j]+velocity*a.since,end=q.q[6+l].v[j]+velocity*b.since;
                    const double change=std::abs(std::remainder(end-begin-velocity*dt,double(s.head.kind[k].n)));
                    broken+=!(dv<.003&&change<.001);
                    drift=std::max(drift,dv);advection=std::max(advection,change);
                }
                ++count;
            }
        }
    }
    std::printf("%lld chart samples, %lld turned, %lld errors. Maximum area error %.7g, drift %.7g m/s, motion %.7g cells, sun %.7g degrees at centre, %.7g off-centre.\n",
                count,rotated,broken,area,drift,advection,45.*sunlight,45.*edge);
    return !count||broken;
}
