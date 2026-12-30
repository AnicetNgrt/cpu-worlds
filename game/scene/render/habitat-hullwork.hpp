#pragma once
#include "habitat-craft.hpp"
#include "habitat-orbits.hpp"

namespace peri::yard {
// Physical scales form a hierarchy from cooling districts and pressure
// streets down to the cladding used on a launch. Material filtering is
// independent of the primary geometry, the screen origin and direction.
// A lane can cover several city blocks without sampling a room at random.
struct HullWork {
    using Select=decltype(F(0)<F(1));
    struct Pair { F center,next,w; };
    static Pair overlap(F x,F footprint,float pitch){
        F u=x*(1.f/pitch),i=floorF(u),v=u-i-.5f;
        F span=hi(.000001f,lo(1.f,footprint*(1.f/pitch)));
        return {i,i+signCopy(1.f,v),sat(.5f-(.5f-absF(v))/span)};
    }
    static F roll(F x,F y){
        return rand(addi(muli(toI(x),871921),toI(y)));
    }
    static F district(F x,F y,F sx,F sy,float width,float height){
        F span=hi(sx*(1.f/width),sy*(1.f/height));
        if(!any(span<1.58f))return .5f;
        auto a=overlap(x,sx,width),b=overlap(y,sy,height);
        F f=mix(roll(a.center,b.center),roll(a.next,b.center),a.w);
        F g=mix(roll(a.center,b.next),roll(a.next,b.next),a.w);
        F far=smooth(.68f,1.58f,span);
        return sel(span<1.58f,mix(mix(f,g,b.w),.5f,far),F(.5f));
    }
    static F stripe(F x,F pitch,F half,F width){
        F count=floorF(width/pitch);
        F rem=hi(0,width-count*pitch);
        F d=absF(frac(x/pitch+(.5f-.5f*count))-.5f)*pitch;
        F span=lo(2*half,rem),reach=.5f*rem+half;
        F A=lo(span,hi(0,reach-d)),B=lo(span,hi(0,reach-(pitch-d)));
        return sat((count*(2*half)+A+B)/width);
    }
    // A known chart axis and the geometric normal transport the gradient
    // of a plate in physical metres. A camera ray cannot supply the chart
    // axis at perpendicular incidence. Unlike a ray-defined tangent, this
    // construction also preserves the relief when viewed straight on.
    // The loft uses lateral, longitudinal, vertical axes in that order.
    static V slopes(const Surface& s,V n,Select face,Select flank,F x,F y){
        const V e=s.extents;
        // The inverse extents of a giant pressure section can be much
        // smaller than the general noise threshold. Use proportional
        // cofactors rather than dividing by each axis length.
        V a=unitOrZero(s.normal*V(e.y*e.z,e.x*e.z,e.x*e.y));
        a=sel(dot(a,s.incident)>0,-a,a);
        const V geometric=unitOrZero(s.n);
        auto cap=absF(s.normal.y)>.97f;
        V tangent=sel(cap,V(0,0,1),V(0,1,0));
        V world=s.chartV*sel(cap,e.z,e.y);
        tangent=tangent-a*dot(tangent,a);
        world=world-geometric*dot(world,geometric);
        const F mag=dot(tangent,tangent);
        const V grad(sel(flank,0.f,x),sel(face,0.f,y),sel(flank,x,sel(face,y,0.f)));
        const V tilt=world*dot(grad,tangent)-cross(geometric,world)*dot(grad,cross(a,tangent));
        return unitOrZero(n+tilt*(1.f/hi(.000001f,mag)));
    }
    static F stationScale(F id){
        // The hull sweeps use thousandths of the axial half length. Read
        // their exact scale, including the much longer outer convoys.
        static const auto values=[]{
            std::array<float,fleet::ships*fleet::worlds> q{};
            for(int w=0;w<fleet::worlds;w++)for(int k=0;k<fleet::ships;k++)
                q[w*fleet::ships+k]=float(fleet::track(w,k).city.scale);
            return q;
        }();
        I index=toI(lo(float(values.size()-1),hi(0,id-60.f)));
#ifdef __AVX512F__
        return F(_mm512_i32gather_ps(index,values.data(),4));
#else
        return F(_mm512_i32gather_ps(values.data(),index,4));
#endif
    }
    // Long service bands follow the ship's datum, so a change of loft or
    // a tapered edge cannot move a marking. Their widths are integrated
    // separately across the pixel's axial and lateral extents.
    static void service(const Surface& s,F id,F sx,F sy,Select wall,Select skin,Select flank,
                        V paint,V& base,F& shine,F& alloy){
        const F step=stationScale(id);
        const F axial=(s.coordinates.y+s.origin)/step;
        const F across=absF(sel(flank,s.coordinates.z,s.coordinates.x))/step;
        const F width=sy/step,beam=sx/step;
        auto bar=[](F p,F extent,float half){
            return lo(sat((half-absF(p))/extent+.5f),(2*half)/extent);
        };
        // Pale sealing compound between primed ligaments. Rescue craft
        // distinguish the aft doublet even if the ship is broadside.
        F aft=bar(axial+513.f,width,17.1f)+bar(axial+472.f,width,4.7f);
        F fore=bar(axial-629.f,width,8.5f)+bar(axial-653.f,width,4.3f);
        F key=bar(axial+531.f,width,1.9f)+bar(axial-617.f,width,2.1f);
        F trim=mask(sat(aft+.86f*fore),wall);
        F seam=mask(sat(key),wall);
        V primer=mix(V(.843f,.801f,.714f),paint,.46f);
        base=mix(base,primer,trim*.79f);
        base=mix(base,V(.098f,.119f,.137f),seam*.81f);
        alloy=mix(alloy,.21f,trim*.69f);
        shine=mix(shine,.386f,trim*.85f);
        // Herringbone safety markings on the broad forward deflectors.
        // Leave the tapered bow windows and all photovoltaic cells clear.
        F floor=bar(axial-840.f,width,94.f);
        auto prow=skin&(floor>0);
        if(!any(prow))return;
        auto pair=[&](float a,float r){
            return bar(across-a,beam,r)+bar(across+a,beam,r);
        };
        F lane=pair(27.5f,9.3f);
        F guard=pair(15.4f,1.36f)+pair(39.6f,1.36f);
        F flare=axial+.57f*across;
        F spread=width+.57f*beam;
        F dash=bar(flare-807.f,spread,14.7f)+bar(flare-854.f,spread,8.3f)+bar(flare-882.f,spread,4.7f);
        F stripe=mask(sat((lane+.92f*guard)*floor),prow);
        V casing=mix(V(.064f,.079f,.092f),paint,.28f);
        V wet=mix(casing,V(.907f,.744f,.502f),sat(dash));
        base=mix(base,wet,.85f*stripe);
        alloy=mix(alloy,.36f,stripe);
        shine=mix(shine,.316f,stripe);
    }
    __attribute__((noinline)) static V coat(const Surface& s,V d,F footprint,F view,F skin,F id,
                     Select maskHull,Select face,Select flank,V& paint,F& rough,F& metal,V& n,V& existing){
        auto is=[&](int k){return absF(skin-float(k))<.5f;};
        auto roof=is(solar)|is(radiator);
        auto garden=is(greenhouse);
        auto glass=garden|is(panorama)|is(stateroom);
        auto refractory=is(gold)|is(brass)|is(burnish)|is(emblem);
        // Coordinates in metres on the physical belt and along its keel.
        const V p=s.coordinates,ray=s.incident;
        F seed=(id-59.f)*137.773f;
        F u=sel(flank,p.z,p.x)+seed,v=sel(face,p.z,p.y+s.origin)+seed*1.35f;
        F slope=1/hi(.135f,view);
        auto cone=[&](F axis){return hi(.00057f,footprint)*sqrtF(1+sq(axis*slope));};
        const F sx=cone(sel(flank,ray.z,ray.x)),sy=cone(sel(face,ray.z,ray.y));
        auto U=[&](float pitch,float half,float phase=0){return stripe(u+phase,pitch,half,sx);};
        auto Z=[&](float pitch,float half,float phase=0){return stripe(v+phase,pitch,half,sy);};
        const F gauge=hi(sx,sy);
        // A 7 km service district. Subdivide with noncommensurate
        // wavelengths to stagger longitudinal and transverse joints.
        F blocks=district(u,v,sx,sy,1871.f,7027.f);
        F panels=district(u-317.f,v+419.f,sx,sy,454.f,1387.f);
        F tiles=district(u+47.f,v-113.f,sx,sy,127.f,284.f);
        F fine=district(u-32.f,v+319.f,sx,sy,36.f,103.f);
        F race=U(1871.f,94.f),crossing=Z(7027.f,103.f);
        F joint=hi(U(454.f,10.7f,-317.f),Z(1387.f,17.f,419.f));
        F plate=hi(U(127.f,3.8f,47.f),Z(284.f,4.7f,-113.f));
        F pores=hi(U(36.f,1.2f,-32.f),Z(103.f,1.45f,319.f));
        // Flagships have an extra transverse expansion joint every
        // 41 km. As the metre-scale detail integrates away the physical
        // colour and relief of these longer plates stay visible.
        auto major=maskHull&(frac(id*.2f+.1f)>.799f);
        F riseOuter=0.f,pitchOuter=0.f;
        if(any(major)){
            F sector=district(u-907.f,v-2811.f,sx,sy,16839.f,42162.f);
            F frame=district(u-1557.f,v+799.f,sx,sy,7484.f,14054.f);
            F res=smooth(139.f,2600.f,gauge);
            blocks=sel(major,mix(blocks,sector,.52f+.42f*res),blocks);
            panels=sel(major,mix(panels,frame,.38f+.51f*res),panels);
            race=sel(major,hi(race,U(16839.f,547.f,-907.f)*.84f),race);
            crossing=sel(major,hi(crossing,Z(42162.f,673.f,-2811.f)*.91f),crossing);
            joint=sel(major,hi(joint,hi(U(7484.f,134.f,-1557.f),Z(14054.f,176.f,799.f))),joint);
            riseOuter=mask((U(16839.f,232.f,-1457.f)-U(16839.f,232.f,-357.f))*.134f,major);
            pitchOuter=mask((Z(42162.f,302.f,-3435.f)-Z(42162.f,302.f,-2195.f))*.167f,major);
        }
        F within=smooth(.23f,.58f,panels),vent=smooth(.64f,.88f,panels);
        F recess=sat(race*.88f+crossing*.76f+vent*.32f+joint*.47f);
        F foil=smooth(.71f,.93f,blocks);
        F mass=1.f+.38f*(blocks-.5f)+.32f*(panels-.5f)+.24f*(tiles-.5f)+.135f*(fine-.5f);
        V base(.257f,.298f,.333f);
        base=sel(is(thermal)|is(ceramic)|is(fabric),V(.665f,.636f,.56f),base);
        base=sel(is(composite)|is(oxidized),V(.391f,.416f,.431f),base);
        base=sel(is(cerulean),V(.088f,.239f,.252f),base);
        base=sel(is(graphite)|is(heatTile)|is(carbon),V(.139f,.148f,.166f),base);
        base=sel(refractory,mix(V(.343f,.228f,.16f),V(.722f,.471f,.269f),within),base);
        base=sel(is(gold),V(.691f,.505f,.243f),base);
        base=sel(is(emblem),V(.622f,.245f,.133f),base);
        // A vessel's enamel is keyed to the hull, shared by every deck.
        // Structural base metals retain their own spectral response.
        F registry=frac((id-59.f)*.381966f);
        V marque=sel(registry<.209f,V(.724f,.239f,.098f),sel(registry<.414f,V(.078f,.255f,.368f),
            sel(registry<.691f,V(.28f,.419f,.37f),sel(registry<.887f,V(.427f,.318f,.218f),V(.29f,.30f,.39f)))));
        F livery=smooth(.617f,.75f,blocks)*(.29f+.71f*within);
        base=mix(base,marque,mask(.87f*livery,is(ceramic)|is(thermal)|is(shield)|is(composite)));
        base=mix(base,V(.329f,.298f,.257f),foil*.19f);
        base=mix(base,V(.103f,.115f,.131f),recess*.93f);
        base=base*(mass*(1.f-.26f*plate-.16f*pores));
        F seam=U(1871.f,9.4f,-84.f)+.7f*Z(7027.f,13.f,-77.f);
        base=mix(base,V(.705f,.453f,.24f),.53f*sat(seam));
        F shine=.42f+.18f*panels-.14f*recess;
        F alloy=sel(refractory,.78f,.36f)+.16f*tiles;
        // Conductive reflectors use broad, carefully aligned leaves.
        // The gilded surface is cleaner than the oxidised support frame.
        auto reflector=maskHull&is(gold);
        if(any(reflector)){
            F joint=hi(U(935.5f,26.f),Z(1405.4f,29.f));
            F edge=hi(joint,.56f*plate);
            F wear=.53f+.29f*tiles+.21f*blocks;
            V foil=mix(V(.832f,.522f,.204f),V(.971f,.792f,.417f),within);
            V film=mix(foil*wear,V(.165f,.129f,.092f),edge*.87f);
            base=sel(reflector,film,base);
            shine=sel(reflector,.17f+.124f*tiles+.148f*joint,shine);
            alloy=sel(reflector,.93f-.31f*joint,alloy);
        }
        auto marked=maskHull&(mask(1.f,face)<.5f)&(is(ceramic)|is(thermal)|is(shield)|is(composite)|is(cerulean));
        if(any(marked))service(s,id,sx,sy,marked,marked&(is(ceramic)|is(shield)),flank,marque,base,shine,alloy);
        // Dark, low-emissivity thermal fields and the copper stringers
        // running across the photovoltaic blanket are separate finishes.
        if(any(maskHull&roof)){
            F bus=hi(U(509.f,13.f),Z(1121.f,22.f));
            F comb=hi(U(75.f,4.f),Z(132.f,4.f));
            V photovoltaics=mix(V(.033f,.054f,.124f),V(.128f,.227f,.292f),panels);
            V black=mix(V(.063f,.070f,.091f),V(.178f,.177f,.192f),blocks);
            V cell=sel(is(solar),photovoltaics,black);
            V film=mix(cell*(.68f+tiles*.59f),V(.287f,.312f,.347f),.55f*comb);
            film=mix(film,V(.597f,.381f,.214f),bus*.73f);
            base=sel(roof,film,base);
            shine=sel(roof,sel(is(solar),.171f,.348f)+.13f*panels+.08f*bus,shine);
            alloy=sel(roof,sel(is(solar),.47f,.71f),alloy);
        }
        // Lighting follows the actual occupied pressure bands, with
        // filtered narrow cyan guide wires and a much warmer concourse.
        F route=hi(U(1871.f,9.f,51.f)*Z(269.f,67.f),Z(7027.f,16.f,39.f)*U(412.f,111.f));
        F lights=route*(.08f+.92f*within)*(.22f+.78f*vent);
        // Referred to clear-day normal irradiance. A 780 cd/m² line at
        // 120 klx contributes pi*780/120000 before pixel integration.
        V glow=V(.411f,.724f,1.f)*(lights*.0204f)+V(1.f,.501f,.14f)*(crossing*plate*within*.0078f);
        if(any(maskHull&glass)){
            F rib=hi(U(363.f,16.3f),Z(1027.f,27.f));
            F grid=hi(U(72.6f,2.1f),Z(128.375f,5.3f));
            F tint=sat(.51f*blocks+.32f*panels+.28f*tiles);
            V leaf=mix(V(.042f,.097f,.122f),V(.199f,.346f,.253f),tint);
            V water=mix(V(.029f,.058f,.093f),V(.19f,.258f,.289f),tint);
            V glassBase=sel(garden,leaf,water)*(1-.32f*grid);
            F frame=sat(rib+.28f*grid+.43f*race);
            glassBase=mix(glassBase,V(.377f,.351f,.292f),frame*.77f);
            base=sel(glass,glassBase,base);
            shine=sel(glass,.126f+.119f*tiles+.205f*frame,shine);
            alloy=sel(glass,.31f+.23f*frame,alloy);
            F beam=U(363.f,44.f,99.f)*Z(284.f,93.f,31.f);
            V bright=mix(V(1.31f,.718f,.297f),V(.423f,.713f,.951f),smooth(.54f,.66f,blocks));
            F rooms=(.13f+.87f*smooth(.41f,.84f,tiles))*(1-frame*.71f);
            F interior=rooms*(.126f+.24f*beam+.41f*Z(281.f,16.f));
            glow=sel(glass,glow+bright*(interior*.026f)+V(.00081f,.0031f,.0026f)*mask(rooms,garden),glow);
        }
        // At inspection distance retain the native room optics, thermal
        // quilting, window light and fasteners under the district colour.
        F fineGain=smooth(17.f,1.9f,gauge);
        V texture=mix(base,paint*(.37f+.83f*mass)*(1.f-.51f*recess),.56f*fineGain);
        paint=sel(maskHull,texture,paint);
        existing=sel(maskHull,existing*fineGain,existing);
        metal=sel(maskHull,mix(alloy,metal,.56f*fineGain),metal);
        rough=sel(maskHull,mix(shine,rough,.59f*fineGain),rough);
        F rise=(U(1871.f,29.f,-91.f)-U(1871.f,29.f,91.f))*.188f+
            (U(454.f,13.f,-328.f)-U(454.f,13.f,-306.f))*.084f+(panels-.5f)*.037f;
        F pitch=(Z(7027.f,33.f,-107.f)-Z(7027.f,33.f,107.f))*.201f+
            (Z(1387.f,18.f,401.f)-Z(1387.f,18.f,437.f))*.11f+(tiles-.5f)*.043f;
        n=sel(maskHull,slopes(s,n,face,flank,rise+riseOuter,pitch+pitchOuter),n);
        return mask(glow,maskHull);
    }
};
}
