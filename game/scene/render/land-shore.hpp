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
            const F step=.5f*cell;const V e=norm(V(at.eye.grid.e)),f=cross(at.up,e);
            const V sea=e*((at.eye.at(at.p+e*step,at.footprint)(shore)-far)/step)+f*((at.eye.at(at.p+f*step,at.footprint)(shore)-far)/step);
            out.slope=out.slope+(sea*((high-low)/(2.f*half))-at.slope)*share;
        }
    }
    if(!grad&&!any(at.footprint<.1f))return;      // without slopes only the ripples ask for the sand
    const F z=at.height+out.height;out.sand=line.open(z)*(1.f-smooth(30.f,120.f,at.footprint));out.wet=F(line.rule.cover(far.v,z.v).wet);
}
// Beach sand is what rivers and cliffs bring: mostly quartz, with some shell. Square roots of reflectance, dry, and the part that is left when it is wet.
inline V beachSand(){return V(.700f,.640f,.535f);}
// Without a sheet the sand comes from the rock of the land behind. Half of it is what lasts longest, quartz; the rest is bits of that rock, a fifth lighter than its weathered face because they are small (materials/table.hpp, sand of 0.25 mm).
// rock: square roots of reflectance, as the result. ice: share of country that ice has cut down to its granite. sheet: share of ground with a sheet, which has washed quartz.
inline V beachSand(V rock,F ice,F sheet){
    const V face=mix(rock*rock,V(.289f,.243f,.192f),ice),own=V(.188f,.164f,.130f)+face*.6f;
    return mix(V(sqrtF(own.x),sqrtF(own.y),sqrtF(own.z)),beachSand(),sheet);
}
// The mineral under both a distant footprint and the individual grains
// of strand.hpp. Warm shell sand is chalk. Washed quartz inherits the
// local rock, or the surveyed composition where a sheet covers it.
inline V coastSand(V rock,F ice,F sheet,F washed){
    const auto& c=earth::ROCK[earth::CHALK].sand;
    return mix(V(sqrtF(F(c[0])),sqrtF(F(c[1])),sqrtF(F(c[2]))),beachSand(rock,ice,sheet),washed);
}
inline V soaked(F wet){return mix(V(1.f),V(.72f,.695f,.66f),wet);}
// What lies in that sand: bits of shell, small dark stones, coarse grains. The wash leaves them where it ends, so they lie thickest along the wet edge. Factors for the square roots of reflectance; each piece has its own light and shadow.
// A piece is drawn only while the ray is narrower than it. Three sizes of cell, one piece in a cell or none.
inline V grit(const Eye& eye,V p,F footprint,F wet,V sun){
    V out(1.f);const auto& g=eye.grid;F x,y;eye.across(p,x,y);const F edge=4.f*wet*(1.f-wet),su=dot(V(g.e),sun),sv=dot(V(g.f),sun);
    static constexpr struct{float size,few,edge,small,large;}kind[3]={{.06f,.10f,.45f,.05f,.17f},{.016f,.28f,.35f,.09f,.21f},{.003f,1.f,0.f,.5f,.5f}};      // width of a cell, m; share of cells with a piece, away from and at the edge; radius against the cell
    for(int l=0;l<3;l++){
        const auto& q=kind[l];const F seen=smooth(.30f*q.size,.08f*q.size,footprint);if(!any(seen>0.f))break;
        const int knots=int(g.CELL/q.size);const F u=x*(g.KNOT*float(knots))+g.part[0]*float(knots),v=y*(g.KNOT*float(knots))+g.part[1]*float(knots),i=floorF(u),j=floorF(v);
        const I h=hash(addi(muli(addi(toI(i),ivec(g.whole[0]*knots)),0x2c1b3c6d),addi(muli(addi(toI(j),ivec(g.whole[1]*knots)),0x297a2d39),ivec(l))));const auto part=[&](int k){return toF(_mm512_and_si512(shr(h,8*k),ivec(255)))*(1.f/256);};
        if(l==2){out=out*(1.f+seen*(1.f-sq(2.f*(u-i)-1.f))*(1.f-sq(2.f*(v-j)-1.f))*(.9f*(part(0)-.5f)));continue;}      // the coarsest grains of the sand itself
        const I g=hash(addi(h,ivec(77)));const auto more=[&](int k){return toF(_mm512_and_si512(shr(g,8*k),ivec(255)))*(1.f/256);};
        const F there=mask(seen,part(0)<q.few+q.edge*edge);if(!any(there>0.f))continue;
        const F r=q.small+(q.large-q.small)*sq(part(1)),du=u-i-.38f-.24f*part(2),dv=v-j-.38f-.24f*part(3),long_=.55f+.45f*more(0),c=more(1)*2.f-1.f,s=sqrtF(1.f-c*c),ru=du*c+dv*s,rv=(dv*c-du*s)*(1.f/long_),soft=lo(r,footprint*(1.f/q.size))+.02f;
        const auto disc=[&](F m,F n){return sat((r-sqrtF(m*m+n*n))/soft+.5f);};
        const F piece=there*disc(ru,rv),su_=su*r,sv_=sv*r,shade=there*disc((du+su_)*c+(dv+sv_)*s,((dv+sv_)*c-(du+su_)*s)*(1.f/long_));
        const F shell=mask(F(1.f),more(2)<.62f),dark=mask(F(1.f),more(2)>.80f);const V colour=mix(mix(V(1.05f,.90f,.76f),V(1.36f,1.38f,1.42f),shell),V(.40f,.41f,.44f),dark);
        out=out*(1.f-.45f*shade*(1.f-piece));out=mix(out,colour*(1.f+.40f*(du*su+dv*sv)/r),piece);
    }
    return out;
}
}
