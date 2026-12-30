#pragma once
#include "habitat-craft.hpp"
#include "habitat-material.hpp"
#include "habitat-street-mark.hpp"
#include <algorithm>
#include <cmath>

namespace peri::metropolis::kerbside {
using yard::Kit;
using yard::Axes;
using colonies::Pt;

inline void stamp(Kit& out,unsigned section,unsigned token,double gauge){
    int code=std::clamp(int(100.*gauge+.5),0,1023);
    out.parts.back().origin=float(0x580000u|(section<<15)|((token&31u)<<10)|unsigned(code));
}
// Do not move the traffic, crossing or walking datum. Only the last
// half-metre, outside the running lanes, falls into the collector. The
// shoulder retains its physical crossfall even on the coarsest page.
inline void roadbed(Kit& out,const Axes& axes,unsigned token,int motor,int plaza,
                    double length,double half,double road,double top,double floor,bool regional=false,
                    unsigned street=reserve){
    auto mark=[&](unsigned section,int hand){
        if(!(streets()&1)){stamp(out,section,token,road);return;}
        unsigned code=street;
        if(regional)code=reserve+(token&31u);
        else if(code>=terminal)code=terminal+(road>4.?2u:road>3.?1u:0u);
        out.parts.back().origin=chart(section,code,hand);
    };
    double shoulder=std::min(.53,.194*road);
    double fall=std::min(.026*shoulder,.72*(top-floor));
    double along=std::hypot(shoulder,fall);
    double thick=top-floor+.022;
    out.box(axes,motor,{0,top+.001-.5*thick,0},{length,thick,2.*(road-shoulder)});
    mark(regional?7:2,1);
    for(int s:{-1,1}){
        auto a=axes.yaw(s<0?yard::tau*.5:0.);
        auto gutter=a.shift({0,top+.001-.5*fall,road-.5*shoulder}).pitch(std::atan2(fall,shoulder));
        out.box(gutter,highway,{0,-.5*thick,0},{length,thick,along+.0006});
        mark(5,s);
        if(half>road+.004){
            double walk=regional?.001:top;
            out.box(a,plaza,{0,walk-.5*thick,.5*(road+half)},{length,thick,half-road});
            mark(3,s);
        }
    }
}

// Local +Z points from the carriageway to the walk. The sill returns
// down to grade at both ends, opening an unobstructed crossing. Inlets
// have real undercuts and a bearing lintel for lamps and planting above.
inline void collector(Kit& out,const Axes& a,double length,unsigned token,int stone,
                      int lamp,unsigned detail){
    const double r=.5*length,returning=std::min(.64*r,1.11);
    const double crown=.146;
    auto span=[&](double l,double h,double y,double z,double bottom=0.){
        auto run=Axes{a.base,a.z,a.y,a.x};
        out.loft(run,stone,{l,.16,.5*(bottom+y),.16,.5*(y-bottom),.091},
                           {h,.16,.5*(bottom+z),.16,.5*(z-bottom),.091});
        stamp(out,6,token,crown);
    };
    span(-r,returning-r,.012,crown);
    const double extent=r-returning;
    int count=length<5.4?0:std::clamp(int(length/21.+.69),1,5);
    double start=-extent;
    for(int i=0;i<count;++i){
        double x=extent*((2.*i+1.)/count-1.);
        const double half=.437;
        span(start,x-half,crown,crown);
        span(x-half,x+half,crown,crown,.083);
        out.box(a,obsidian,{x,.039,.192},{2.*half,.092,.246});
        if(detail>1){
            out.box(a,bronze,{x,.005,.034},{2.*half,.022,.079});
            out.box(a,iron,{x,.102,.008},{.952,.061,.041});
            out.box(a,lamp,{x,.107,-.014},{.362,.019,.012});
            if(detail>2){
                for(int j:{-2,-1,0,1,2})
                    out.box(a,iron,{x+.151*j,.045,.03},{.017,.077,.044});
            }
        }
        start=x+half;
    }
    span(start,extent,crown,crown);
    span(extent,r,crown,.012);
}
}
