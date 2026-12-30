#pragma once
#include "materials/strand.hpp"
// The shore below the cells of the sheet: beach face, crest, dune foot, bars, or platform and cliff, by the rule that also made the cells (materials/strand.hpp).
// Included by land-detail.hpp, after Spot and Detail.
namespace peri::landsheet {
struct Strand {
    F out,share=0.f;      // metres to the still water line, positive at sea; how far the rule holds here: it ends inland, in deep water and where a river comes in
    cw::shore::Shore rule;
    Strand(const Here& here,F far):out(far),rule(here(wash).v,here(beach).v,here(cliff).v,here(tide).v,here(hardness).v){share=(1.f-smooth(110.f,200.f,absF(out)))*(1.f-smooth(26.f,28.f,here(catchment)));}
    // How much of the ground at this height is open sand: none on the grass of the dunes.
    F open(F height)const{return share*F(rule.sandy(out.v))*(1.f-F(rule.cover(out.v,height.v).plants)*1.2f);}
};
inline bool shoreNear(const Here& here,F& out){if(!here.has(shore))return false;out=here(shore);return any(absF(out)<200.f);}
// In place of the cells' height and slope, for rays narrower than a cell.
template<bool grad> inline void strand(const Spot& at,Detail& out){
    F far;if(!shoreNear(at.here,far))return;
    const F cell=at.here.cell();const Strand line(at.here,far);const F share=line.share*(1.f-smooth(.3f,1.f,at.footprint/cell));
    if(any(share>0.f)){
        const F half=hi(.06f,.5f*at.footprint),low(line.rule.height((far-half).v)),high(line.rule.height((far+half).v));
        out.height=out.height+share*(.5f*(low+high)-at.height);
        if constexpr(grad){
            const auto& a=at.eye.local[at.here.part[0].square];const F step=.5f*cell;const V e(a.e),f(a.f);
            const V sea=e*((at.eye.at(at.p+e*step,at.footprint)(shore)-far)/step)+f*((at.eye.at(at.p+f*step,at.footprint)(shore)-far)/step);
            out.slope=out.slope+(sea*((high-low)/(2.f*half))-at.slope)*share;
        }
    }
    if constexpr(grad){const F z=at.height+out.height;out.sand=line.open(z)*(1.f-smooth(30.f,120.f,at.footprint));out.wet=F(line.rule.cover(far.v,z.v).wet);}
}
// Beach sand is what rivers and cliffs bring: mostly quartz, with some shell. Square roots of reflectance, dry, and the part that is left when it is wet.
inline V beachSand(){return V(.700f,.640f,.535f);}
inline V soaked(F wet){return mix(V(1.f),V(.72f,.695f,.66f),wet);}
// The same at one point, for a plant or a stone that asks for its place.
inline float openSand(const Eye& eye){
    if(eye.inside<=0)return 0.f;
    const auto here=eye.at(V(0.f),F(0.f));F far;if(!shoreNear(here,far))return 0.f;
    return Strand(here,far).open(F(float(eye.ground()))).v[0];
}
}
