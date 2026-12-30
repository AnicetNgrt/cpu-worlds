#pragma once
// Included from terrain.hpp within peri::geo after packice.hpp.
namespace littoral {
inline WaterIce WaterStation::ice(double clock,const WaterContact& water)const{
    if(!valid||!std::isfinite(clock)||!water.wet||!(water.depth>0.f))return {};
    // The same four planetary carriers that terrain uses at full
    // resolution. Evaluate them at the station, independent of gaze.
    F ridge=0.f;
    for(int k=0;k<4;k++)ridge=ridge+F(f.layers[k].origin)*(k==0?.93f:.49f);
    // Use the surveyed calm head. A wave crest or the wake of a nearby
    // craft cannot toggle a vessel between salt and fresh water.
    double head=f.scalarHeight*1.e6-7790.;
    float level=water.lake?f.lakeStage:water.river?float(std::max(0.,head)):0.f;
    packice::Limits range{};
    const auto pack=packice::at(V(f.up),ridge,F(level),clock,&range);
    float cover=pack.fraction.v[0];
    using Phase=WaterIce::Phase;
    Phase phase=Phase::Marginal;
    if(cover<=0.f&&range.liquid.v[0]>0.f)phase=Phase::Open;
    else if(cover>=1.f&&range.frozen.v[0]>0.f)phase=Phase::Frozen;
    return {phase,cover};
}
// Thermal occupancy only. WaterContact supplies the liquid height,
// gradient and draft. A fractured lead or a fast stream inside a
// frozen thermal band can carry open water within that footprint.
inline WaterIce waterIce(double x,double y,double z,double clock,WaterBoundary boundary={}){
    WaterStation site(x,y,z);
    return site.ice(clock,site.at(clock,boundary));
}
} // namespace littoral
