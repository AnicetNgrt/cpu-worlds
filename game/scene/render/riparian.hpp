#pragma once
#include <algorithm>
#include <cmath>
#include <type_traits>

// One climatological hydroperiod for emergent roots and their wet
// substrate. Nothing here depends on a view, a frame count, a loop
// history or the current phase of a wind wave.
namespace peri::geo::riparian {
template<class T> struct Period {
    T duration;     // Estimated fraction of time beneath free water.
    T saturation;   // Fraction within the shallow rooting zone.
    T renewal;      // Relative rate of surface grain disturbance.
};
template<class T> inline Period<T> sample(T margin,T occupied,T depth,T lakeHeight,T head,T speed2){
    auto upper=[](T a,T b)->T{
        if constexpr(std::is_same_v<T,float>)return std::max(a,b);
        else return hi(a,b);
    };
    auto clip=[](T x)->T{
        if constexpr(std::is_same_v<T,float>)return std::clamp(x,0.f,1.f);
        else return sat(x);
    };
    auto root=[](T x)->T{
        if constexpr(std::is_same_v<T,float>)return std::sqrt(x);
        else return sqrtF(x);
    };
    // Symmetric stage exceedance function with long flood tails.
    // The width d is half the interquartile spread times sqrt(3).
    // Groundwater within 30 cm can reach shallow roots in an exposed
    // bank. Use a single pair of thresholds on both sides of the lip.
    auto wet=[&](T z,T d){return .5f-.5f*z/root(z*z+d*d);};
    // Same mean terrace as the hydraulic profile. Resolved scour
    // supplies the submerged ordinate. Where a broad gauge supplies
    // no local section depth, continue the bank down a gentler slope.
    T run=upper(margin,0.f);
    T floor=run*(.255f+.0047f*run)-upper(depth,(0.f-margin)*.117f);
    T contact=clip(occupied);
    T pool;
    if constexpr(std::is_same_v<T,float>)pool=head>0.f?1.f:0.f;
    else pool=mask(1.f,head>0.f);
    // The incoming channel and still pool share their flood surface.
    // The greater exceedance is the union under common stage forcing.
    T rise=.154f+.122f*speed2/(1.f+speed2);
    T water=upper(contact*wet(floor,rise),pool*wet(lakeHeight,.135f));
    T rooted=upper(contact*wet(floor-.30f,rise),pool*wet(lakeHeight-.30f,.135f));
    // Shields mobility for 2 mm grit. Threshold in speed squared
    // from theta=0.047, submerged density ratio 1.65, Cf=0.006.
    constexpr float critical=.047f*1.65f*9.80665f*.002f/.006f;
    T mobility=speed2/(critical+speed2);
    return {water,rooted,water*mobility};
}
inline Period<float> at(const Frame& site){
    auto v=site.riverCourse;
    float speed2=v.x*v.x+v.y*v.y+v.z*v.z;
    return sample(site.riverEdge,site.riverCover,site.riverDepth,site.bedOffset-(site.low+site.lakeStage),site.lakeStage,speed2);
}
inline Period<F> at(const Frame& frame,const Surface& point){
    return sample(point.margin,point.riverCover,point.riverDepth,point.raw-(frame.low+point.lake),point.lake,dot(point.stream,point.stream));
}
} // namespace peri::geo::riparian
