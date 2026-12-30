#pragma once
// Included after ecology inside peri::geo. Occupancy changes at fixed
// substrate positions. Nothing uses the current star, season or observer.
namespace alluvial {
inline bool active(){
    static const bool enabled=[](){
        auto* p="1";
        return p&&std::atoi(p)>0;
    }();
    return enabled&&ecology::ready();
}
inline bool possible(const double* anchor){
    // The full tile and the root jitter are inside 180 m of the tile
    // centre away from grazing charts. On folds, retain the entire set.
    constexpr double R=hydro::R;
    constexpr double scale=R/(R+8360.);
    double x=anchor[0]*scale,y=anchor[1]*scale,z=anchor[2]*scale;
    if(basin::get(x,y,z).coverage>.055)return true;
    hydro::Chart patch;
    patch.init(x,y,z);
    if(patch.edge)return true;
    patch.prepare();
    return patch.empty<258.f;
}
template<class T> inline T upper(T a,T b){
    if constexpr(std::is_same_v<T,F>)return hi(a,b);
    else return std::max(a,b);
}
#include "aquifer.hpp"
template<class T> inline T root(T x){
    if constexpr(std::is_same_v<T,F>)return sqrtF(x);
    else return std::sqrt(x);
}
template<class T> inline T activeHead(T z){
    if constexpr(std::is_same_v<T,F>)return mask(1.f,z>0.f);
    else return z>0?1.:0.;
}
template<class T> struct Site {
    T available,loss,reed;
    T change()const{return ecology::clamp(available+loss+reed);}
};
template<class T> inline void substrate(Site<T>& s,T roots,T h){
    T soil=ecology::ease1((roots-T(.12))*T(1.33));
    soil=soil*ecology::ease1((h-T(7795))*T(.075))*ecology::ease1((T(10220)-h)*T(.00155));
    s.available=s.available*soil;
    s.reed=s.reed*soil;
}
template<class T> inline Site<T> reach(T bed,T z,T margin,T overlap,T pool,T wet,
                                         T speed2,T period,T saturation,T renewal,T aquifer){
    using ecology::clamp;using ecology::ease1;
    // A steep valley wall can be horizontally very close to a river.
    // Use the physical hydraulic lift as well as the planimetric bank
    // distance. Above the incision's shoulder the local head has no
    // authority. The marine end has no freshwater recharge.
    T stage=bed-z,h=bed-pool;
    T band=ease1(overlap*T(5.5))*ease1(stage*T(.125))*ease1((T(132)-margin)*T(1./118.));
    T backwater=activeHead(pool)*ease1((T(8)-h)*T(.16));
    // On the perched sill use capillary distance along a 1:26 shoulder
    // in the absence of a signed lateral gauge. The head still belongs
    // to the same basin as the active chart. Interior lakes have no tide.
    T bedrise=upper(z,T(0));
    T scour=T(.154)+T(.122)*speed2/(T(1)+speed2);
    T exceeded=band*(T(.5)-T(.5)*z/root(z*z+scour*scour));
    T flood=upper(wet,upper(exceeded,period));
    T loss=ease1((flood+T(1.7)*renewal-T(.046))*T(4.25));
    T aerated=ease1((T(.17)-flood)*T(7.7))*ease1((T(.077)-renewal)*T(17.25));
    T channel=band*ease1((T(9)-bedrise)*T(.14))*ease1((z-T(.16))*T(.84));
    T littoral=backwater*ease1((h-T(.115))*T(1.19))*ease1((T(150)-T(26)*h)*T(1./132.));
    T storage=upper(upper(channel,littoral),aquifer);
    T reed=clamp(upper(saturation,storage*T(.33))*ease1((T(.74)-flood)*T(2.4))*
                 (T(1)-clamp(T(4)*renewal)));
    return {storage*aerated*(T(1)-loss),loss,reed};
}
inline Site<double> at(const Frame& f){
    if(f.landSheet.inside>.5)return {};      // the older rivers do not run on land that was worked out step by step
    float longTerm=aquifer::storage(f.chart,f.bedOffset-f.low-f.steps.own);
    if(!(f.riverCover>0.f||f.lakeStage>0.f||longTerm>0.f))return {};
    auto s=riparian::at(f);
    Vec v=f.riverCourse;
    double v2=v.x*v.x+v.y*v.y+v.z*v.z;
    return reach<double>(f.bedOffset-f.low,f.riverRise,f.riverEdge,f.riverCover,f.lakeStage,
                         f.riverWet,v2,s.duration,s.saturation,s.renewal,longTerm);
}
inline Site<F> at(const Frame& f,const Surface& point,V p,F distance=0.f){
    auto s=riparian::at(f,point);
    return reach<F>(point.raw-f.low,point.riverRise,point.margin,point.riverCover,point.lake,
                    point.riverWet,dot(point.stream,point.stream),s.duration,s.saturation,s.renewal,
                    aquifer::storage(f.chart,p,point.raw-f.low-point.stepped,
                                     hi(distance*f.catchmentScale(),f.radialProfile?len(p):Frame::byPixel()?F(0.f):distance*(1.f/19.f))));
}
template<class T> inline Site<T> establish(const ecology::Pools<T>& p,Site<T> site){
    using ecology::clamp;using ecology::ease1;
    // New establishment requires a seed source in the region. Once
    // well supplied with rain, groundwater is less of a growth advantage.
    T seed=ease1(p.tree()*T(12)+p.grass*T(2.3)+p.scrub*T(1.2));
    T demand=T(.24)+T(.76)*ease1(ecology::drought(p)*T(1.63));
    T physical=seed*ease1((T(.67)-p.tundra)*T(2.5));
    T grant=site.available*physical*demand;
    // Finite recruitment competes with the established roots. Integrate
    // a survival probability over several opportunities to take a gap.
    T odds=T(2.6)*grant;
    return {odds/(T(1)+odds),site.loss,site.reed*physical};
}
template<class T> inline void assemble(ecology::Pools<T>& p,const Site<T>& s){
    // Juvenile deciduous and evergreen broadleaf trees take openings.
    // Transfer existing fuel from grasses, drought shrubs and savanna.
    // Flood turnover releases space for short-lived emergent vegetation.
    T exchanged=T(.79)*s.available;
    T bank=ecology::clamp(T(1)-p.tree()-p.shrubs());
    T taken=exchanged*(p.grass+p.scrub+p.savanna+bank*T(.84));
    T live=T(1)-s.loss;
    T dead=s.loss*p.tree();
    T hot=ecology::clamp(T(.11)+p.humid*T(.82)+p.savanna*T(.45));
    p.conifer=p.conifer*live;
    p.deciduous=(p.deciduous+taken*(T(1)-hot))*live;
    p.humid=(p.humid+taken*hot)*live;
    p.savanna=p.savanna*(T(1)-exchanged)*live;
    p.grass=p.grass*(T(1)-exchanged);
    p.scrub=p.scrub*(T(1)-exchanged);
    T emergent=s.reed*T(.84);
    p.sedges=p.sedges+emergent*(p.grass+p.scrub+dead);
    p.grass=p.grass*(T(1)-emergent);
    p.scrub=p.scrub*(T(1)-emergent);
}
template<class T> inline T occupiedWidth(T width,T grant){
    return T(1)+(width-T(1))*(T(1)-T(.78)*grant);
}
// The root zone follows the same tilted bed as Frame::init. Each
// stratum already includes the inherited domain warp, before height
// modulation by the crust. Do not feed mapped slopes back into that
// recurrence. The two erosion carriers also stay in unscaled metres.
inline bool mappedSupport(const Frame& site){
    return site.id==0&&cover::active.roots&&plates::pelagos().bed&&active();
}
inline Vec support(const Frame& site,int count=8){
    auto add=[](Vec a,Vec b){return Vec{a.x+b.x,a.y+b.y,a.z+b.z};};
    auto step=[](Vec a,Vec b,float t){return Vec{a.x+t*b.x,a.y+t*b.y,a.z+t*b.z};};
    Vec g{},mid{},rim{};
    if(!mappedSupport(site)){
        for(int i=0;i<count;i++){
            Vec a=site.layers[i].gradient;
            g=add(g,a);
            if(i>=3&&i<=6)rim=add(rim,a);
            if(i==5)mid=rim;
        }
        if(site.id!=0||count!=8)return g;
        return site.eroded.support(g,mid,rim,site.scalarHeight*1.e6);
    }
    const auto& crust=site.crust;
    Vec shelf{},contact{};
    float separation=0;
    for(int i=0;i<count;i++){
        const auto& layer=site.layers[i];
        Vec a=layer.gradient;
        if(i<4)shelf=step(shelf,a,float(basinWeight[i]/(basinRange*height[i])));
        if(i>=3&&i<=6)rim=add(rim,a);
        if(i==5)mid=rim;
        if(count>=10&&i>=6&&i<=9){
            float q=i==6?.13f:i==9?.42f:.53f;
            separation+=layer.origin*float(height[i])*q;
            contact=step(contact,a,q);
        }
        float weight=i>=3&&i<=8?crust.relief:1.f;
        if(i==10){
            float t=std::clamp(layer.origin/.68f,0.f,1.f);
            weight=t*t*(3.f-2.f*t);
        }
        g=step(g,a,weight);
    }
    // d(A H) = A dH + H dA. The mapped ridge includes the apron on
    // either side of the contact. Its long gradient survives even on
    // supports that no longer resolve the apron's short oscillations.
    g=add(g,step(crust.dh,crust.dr,crust.ridge));
    float b=std::clamp(site.shelf,0.f,1.f);
    g=step(g,shelf,float(6.*basinDepth)*b*(1.f-b));
    g=site.eroded.support(g,mid,rim,site.scalarHeight*1.e6);
    if(count>=10){
        hardbed::Contact<double> seam(separation);
        g=step(g,contact,float(seam.slope()*crust.evolved));
        g=step(g,crust.dm,float(seam.relief()));
        if(relief::on())g=add(g,site.reliefTilt);
    }
    return g;
}
// Combine the derivative of the intact shelf with the signed cross-bank
// displacement used by the hydraulic surface. These slopes can cancel
// on a depositional terrace and reinforce one another on its outer bend.
inline Vec foothold(const Frame& site,int count=8){
    Vec g=support(site,count);
    if(site.steps.own!=0.f){const float m=1.f+site.steps.steep;const auto& e=site.steps.extra;g={g.x*m+e.x,g.y*m+e.y,g.z*m+e.z};}
    if(!mappedSupport(site)||!(site.riverCover>0.f))return g;
    float m=site.riverBedScale;
    const auto& d=site.riverSlope;
    return {g.x*m+d.x,g.y*m+d.y,g.z*m+d.z};
}
// The last two nursery gradients include undisturbed rock. Recover
// the slope of the mobile part removed in Frame::init without changing
// those gradients: finer domains still inherit the unmoved rock phase.
inline Vec mantleSlope(const Frame& site,Vec slope){
    auto step=[](Vec a,Vec b,float t){return Vec{a.x+t*b.x,a.y+t*b.y,a.z+t*b.z};};
    auto scale=[](Vec a,float k){return Vec{a.x*k,a.y*k,a.z*k};};
    auto ramp=[](float x){x=std::clamp(x,0.f,1.f);return x*x*(3.f-2.f*x);};
    if(!mappedSupport(site))return slope;
    const auto& carrier=site.layers[10];
    // The dry soil seats the tuft on the solid height function, even on
    // exposed rock where the normal map suppresses sub-pixel fracture.
    float show=std::clamp(carrier.origin/.68f,0.f,1.f);
    float full=1.f-show*show*(3.f-2.f*show);
    slope=step(slope,carrier.gradient,full*site.riverBedScale);
    float dry=ramp(1.f-2.f*site.riverCover);
    float at=float(site.scalarHeight*1.e6-7790.25)-site.lakeStage;
    if(dry==0.f||at<=0.f)return slope;
    const auto& ripple=site.layers[11];
    const auto& bench=site.layers[12];
    float phase=ripple.phaseX+.39f*ripple.originTint;
    float t=std::abs(phase-std::floor(phase+.5f));
    float derivative=.183f*(8.f-32.f*t)*(.775f+.45f*t*(8.f-16.f*t));
    // H = .817 B + .183 W(X+.39 B), with X including parent warp.
    Vec wave=step(ripple.axisU,carrier.gradient,.391f/carrier.amp);
    Vec crest=step(scale(ripple.gradient,.39f),wave,.817f*ripple.amp);
    Vec cut=scale(crest,.75f*derivative/(.817f+.39f*derivative));
    {
        float f=3.1f*bench.originTint;
        float u=std::clamp((f-std::floor(f)-.281f)*2.21f,0.f,1.f);
        float edge=.221f*3.1f*(2.21f*6.f*u*(1.f-u)-1.f);
        cut=step(cut,bench.gradient,edge/(1.f+edge));
    }
    if(at>=1.1f)return step(slope,cut,-dry);
    // In the metre above each shoal, recover the original freeboard
    // from the displaced height. Only the small skin correction iterates.
    float change=-dry*(.75f*ripple.amp*(ripple.origin-.817f*ripple.originTint)
                         +bench.amp*(bench.origin-bench.originTint));
    float z=at;
    for(int i=0;i<3;i++)z=at-change*ramp(z);
    z=std::clamp(z,0.f,1.f);
    return step(scale(slope,1.f+change*6.f*z*(1.f-z)),cut,-dry*ramp(z));
}
// Geometric rooting probability based on the parent hillslope.
// The first eight strata extend down to 516 m. Smaller undulations
// displace individual roots but cannot turn an entire grove on or off.
inline float rooting(const Frame& site){
    auto step=[](Vec a,Vec b,float t){return Vec{a.x+t*b.x,a.y+t*b.y,a.z+t*b.z};};
    auto dot3=[](Vec a,Vec b){return a.x*b.x+a.y*b.y+a.z*b.z;};
    auto smooth1=[](float x){x=std::clamp(x,0.f,1.f);return x*x*(3-2*x);};
    Vec g=foothold(site);
    Vec p=step(g,site.up,-dot3(g,site.up));
    return smooth1((1.228f-std::sqrt(dot3(p,p)))/.519f);
}
} // namespace alluvial
