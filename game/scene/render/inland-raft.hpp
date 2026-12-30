#pragma once
// Included from terrain.hpp within peri::geo after ocean.hpp.
namespace littoral {
struct InlandSeat {
    bool handled=false,wet=false,lake=false;
    double height=0.;                 // Metres above Pelagos mean sea level.
    Vec gradient{},current{};         // Tangent rise/run and current (m/s).
    float depth=0.f,margin=1.e6f,wetness=0.f;
};
inline Vec raftTangent(Vec q,Vec n){
    float t=q.x*n.x+q.y*n.y+q.z*n.z;
    return {q.x-n.x*t,q.y-n.y*t,q.z-n.z*t};
}
inline InlandSeat inlandSeat(const Frame& f,double x,double y,double z,double clock){
    // The caller prepared f.init(0,x,y,z) and f.sea.prepare(x,y,z,clock)
    // at this hull station. The clock and chart therefore already refer to
    // the same absolute phase, including on adjacent CPU tiles.
    (void)x;(void)y;(void)z;(void)clock;
    InlandSeat out;
    const double stage=f.scalarHeight*1.e6-7790.;
    if(f.id!=0||stage<=1.e-8)return out;
    out.handled=true;
    out.height=stage;
    out.wetness=f.riverWet;
    out.margin=f.riverMargin;
    // Recover the packed third of a metre from the survey before
    // comparing the lake datum with the double-precision pressure.
    const double lake=std::round(3.*f.lakeStage)/3.;
    if(lake>0.&&stage<=lake+1.e-7&&f.bedOffset<0.f){
        out.wet=out.lake=true;
        out.depth=-f.bedOffset;
        out.wetness=1.f;
        out.margin=f.bedOffset;
        V up(f.up);
        const auto wave=lakeTrain(f,-up,up,V(0),F(0),F(1),F(f.bedOffset),F(1),nullptr);
        out.height+=wave.height.v[0];
        out.depth=std::max(0.f,out.depth+wave.height.v[0]);
        out.gradient={wave.gradient.x.v[0],wave.gradient.y.v[0],wave.gradient.z.v[0]};
        return out;
    }
    if(f.riverWet<.5f||f.riverMargin>0.f)return out;
    // The local and regional columns are complementary under a
    // confluence. Recover the regional part per unit wetted area.
    out.depth=std::max(0.f,f.riverDepth+f.trunkImmersion/f.riverWet);
    if(!(out.depth>0.f))return out;
    out.wet=true;
    // Use the surveyed pressure contribution. Edge rock outside
    // a partially occupied channel does not steer a floating hull.
    out.gradient=raftTangent(f.riverSlope,f.up);
    out.current=raftTangent(f.riverCourse,f.up);
    return out;
}
} // namespace littoral
