#pragma once
#include "parts.hpp"
// Inside peri::geo. Active effusive volcanism, vesicular basalt, plumes
// of glowing clinker and cooling skins. All lengths are in metres.
namespace igneous {
// Visible Wien radiance relative to 650 nm at a fresh 1423 K outlet.
// Three display bands centered on 650, 560 and 470 nm. The square-root
// transfer is folded into the temperature ratio before exponentiation.
inline V incandescent(F kelvin){
    F q=(1423.f/hi(600.f,kelvin)-1.f)*(1.f/64.f);
    auto thermal=[](F x){return sq(pow16((1.f-x)/(1.f+x)));};
    return V(thermal(q*7.77759f),.4158706f*thermal(q*9.02756f),.1144001f*thermal(q*10.75624f));
}

inline bool apertureEnabled(){
    static const bool enabled=[](){
        const char* p="1";
        return p&&p[0]=='1'&&p[1]==0;
    }();
    return enabled;
}

// Store only the light distribution conditional on hitting a volcanic
// surface. Receiver is ray depth. Source is a red amplitude. Valid
// for one ray packet so no persistent state or neighbouring rows are read.
struct Ember {
    bool open=false;
    F area,source,receiver;
    V rise;
    template<class Optic> __attribute__((noinline)) V develop(const Optic& lens,V color,F depth,int x,int y,int count)const{
        auto valid=(absF(receiver-depth)<1.e-19f)&(area>.000001f)&(area<.999999f);
        if(!any(valid))return lens.develop(color,x,y,count);
        // Power in the residual and the exposed regions must be positive
        // after transport. Bound their remaining span using the measured
        // red return, including attenuating air in front of the surface.
        F a=sel(valid,area,F(0));
        V power=color*color;
        F trans=sat(color.x/hi(.00001f,source));
        V contrast=rise*sq(trans);
        {
            // Preserve a nonnegative dark region in every channel. In
            // ash, the green and blue tails can have shorter reach.
            F unit=1.f/hi(.000001f,a);
            contrast=V(lo(power.x*unit,contrast.x),lo(power.y*unit,contrast.y),lo(power.z*unit,contrast.z));
        }
        V drop=contrast*a;
        V low=V(hi(0.f,power.x-drop.x),hi(0.f,power.y-drop.y),hi(0.f,power.z-drop.z));
        V high=low+contrast;
        // The two subpixel apertures see different nonlinear responses.
        // Integrate their over-white energy at those same coverage weights.
        const F rest=1.f-a;
        V a0=lens.develop(sel(valid,V(sqrtF(low.x),sqrtF(low.y),sqrtF(low.z)),color),x,y,count,&rest);
        V a1=lens.develop(V(sqrtF(high.x),sqrtF(high.y),sqrtF(high.z)),x,y,count,&a);
        V out=mix(a0*a0,a1*a1,a);
        return sel(valid,V(sqrtF(out.x),sqrtF(out.y),sqrtF(out.z)),a0);
    }
};
#include "thermal.hpp"
#include "rift.hpp"
#include "spatter.hpp"
template<bool radiationOnly=false> V lava(const Frame& frame,const Intersection& hit,V d,V ng,F footprint,
        F slope,F rough,F pigment,F veinNode,F veinWeight,F visibility,F terminator,
        F diffuse,F direct,F light,F specular,F grain,F lamina,F h,F time,const Horizon* horizon,F* fourth=nullptr, Ember* ember=nullptr,F amberOcclusion=1.f,F skyClosure=0.f)
#ifdef PART_ROCKS
{
    const auto& s=hit.field;
    auto read=[&](int k,F warp=0){return mineral::read(frame,hit.dp,footprint,k,0x4d736a23u,warp);};
    V n=hit.up,k=key();
    // A rough clinker facet redirects light but it cannot dam the
    // metre-scale melt below it. Project the pressure bed alone into
    // the same local tangent frame as the resolved surface slope.
    F flowGrade=slope;
    if(jointbed::enabled&&any(s.jointGain>0.f)){
        V grade=s.normal-s.jointSlope;
        grade=grade-n*dot(n,grade);
        F supportSlope=sqrtF(sq(len(grade))+.71f*s.slopeVariance);
        flowGrade=sel(s.jointGain>0.f,supportSlope,slope);
    }
    if(frame.carved.live&&any(s.meltGrade>-.5f)){
        // Keep the seamed floor out of the fluid pressure gradient.
        // Through a graded apron return to its surveyed ground normal.
        F rock=1.f-frame.grade.weight(hit.dp);
        flowGrade=sel(s.meltGrade>-.5f,mix(flowGrade,s.meltGrade,rock),flowGrade);
    }
    // Fine projected ripples should not select a different filter
    // level for the whole mantle. Estimate the cone anisotropy from
    // the local bed and unresolved normal variance.
    V bed=norm(n-(s.bedGradient-n*dot(n,s.bedGradient)));
    F grazing=hi(.163f,-dot(d,ng));
    F frontal=footprint*grazing;
    F planar=sqrtF(.078f+sq(sat(-dot(d,bed)))+.35f*rough);
    footprint=footprint*(grazing/hi(.211f,mix(planar,grazing,.242f)));
    footprint=footprint*0.927f;
    // Calibrated sheet support spans the fracture and tributary bands.
    // Roll back to the mantle integral above the parent stratum. Both
    // endpoints have zero derivative in surface footprint.
    F radius=footprint;
    F grazingBed=sat(-dot(d,bed));

    // Use the bed and its unresolved slope in the footprint. A
    // centimetre ripple should not switch a metre-wide receiver.
    float sheetMeters=frame.layers[9].wavelengthMeters;
    F smoother=hi(.211f,sqrtF(.078f+sq(grazingBed)+.112f*rough));
    F datum=ember?smooth(.372f,.998f,footprint)*smooth(sheetMeters,.5f*sheetMeters,footprint):F(0);
    radius=mix(radius,(.927f*frontal)/smoother,datum*0.7f);
    F broad=smooth(sheetMeters,.5f*sheetMeters,radius);
    F support=ember?smooth(.372f,.998f,radius)*broad:F(0);
    const bool resolve=ember&&any(support>0.f);
    // Estimate the response of the unresolved local gradient using
    // both the resolved relief and its broad bed orientation.
    F baseSlope=sat(1.f-dot(n,bed));
    slope=mix(slope,sqrtF(hi(0.f,baseSlope*(2.f-baseSlope)))/hi(.19f,1.f-baseSlope),support*0.22f);
    flowGrade=mix(flowGrade,sqrtF(hi(0.f,baseSlope*(2.f-baseSlope)))/hi(.19f,1.f-baseSlope),support*0.22f);
    F effective=support*smooth(0.f,.85f,1-grazingBed);
    // The projected differential on the tangent plane has a long
    // and a short axis. Transfer only low bands to the short axis.
    auto widthOf=[&](float a){return radius*hi(.19f,1.f-a*effective);};
    F foldFoot=widthOf(0.72f),tubeFoot=widthOf(0.02f),skinFoot=widthOf(0.04f);
    if(resolve)footprint=widthOf(0.04f);
    V tangentD=d-bed*dot(d,bed);
    V azimuth=cross(bed,tangentD);
    F direction=1.f/sqrtF(.0001f+dot(tangentD,tangentD));
    // The projected shutter moves a tangent-plane patch across each
    // cooling plate. Integrate the displaced crust along that path.
    V speed=radiationOnly?V(0):V(frame.shutter);
    V flowRay=(speed+d*(dot(speed,bed)/hi(.19f,-dot(d,bed))))*(1.f/240.f);
    F cap2=sq(footprint*2.9773463f);
    V displacement=flowRay*(.289f*sqrtF(cap2/hi(1.e-16f,cap2+dot(flowRay,flowRay))));
    auto mantle=read(0);
    auto graben=mineral::fracture(frame,hit.dp,footprint,1,0x765ae34u,.75f*mantle.value);
    auto source=mineral::fracture(frame,hit.dp,footprint,2,0x4d736a23u,.54f*graben.field);
    F active=smooth(-.421f,.515f,mantle.value+.82f*graben.field+.53f*source.field+.13f*grain);
    F fault=graben.aperture(.027f)*(.041f+.911f*active);
    F seam=source.aperture(.022f)*(.183f+.791f*active);
    F split=mix(s.vein,hi(s.vein,veinNode),veinWeight);
    F shearProvince=smooth(-.362f,.558f,.41f*source.field+.37f*graben.field+.31f*grain+.43f*s.ridges);
    // Cool basalt can still split along a metre-scale stratum.
    // Carry its slower-changing stress separately from the visible
    // powder and cracks in the top few centimetres.
    // First average the crust, then the fold beneath it, then the
    // sheet. These conditional means come from 1,048,576 positions
    // on Vesper's actual three-dimensional cooling field. The same
    // analytic response is used at each quadrature node.
    F fissure=.093773f;
    F tearPower=.0627f;
    F sensor=foldFoot*.864078f;
    if(any(sensor<30.f)){
        auto sheet=mineral::read(frame,hit.dp,sensor,9,0);
        F x=sheet.value/hi(.00001f,sheet.weight);
        F broad=.1039751f+x*(.035368f+x*(-.0753081f-.0262573f*x));
        fissure=mix(fissure,broad,sheet.weight);
        if(any(sensor<7.53f)){
            F overturn=.68f*sheet.value-.54f*sqrtF(sq(sheet.value)+.0009f)+.14f;
            auto fold=mineral::read(frame,hit.dp,sensor,10,0,overturn);
            F y=fold.value/hi(.00001f,fold.weight);
            F base=.72f*y+.23f*x;
            auto response=[&](F z){
                return smooth(.162f,.553f,.42f*z+base)*smooth(-.36f,.42f,z-.58f*x);
            };
            F mean=0;
            // Projected folds can still depend on this conditional mean
            // when the geometric major diameter exceeds the short side.
            if(resolve||any(sensor>.44f)){
                F a=response(0),b=response(.377f),c=response(-.377f);
                F d=response(.732f),e=response(-.732f);
                mean=.38242f*a+.24479f*(b+c)+.064f*(d+e);
                if(resolve){
                    F m2=.38242f*sq(a)+.24479f*(sq(b)+sq(c))+.064f*(sq(d)+sq(e));
                    // A resolved fold can still move a narrow activation
                    // boundary across the footprint. Transfer the uncertainty
                    // of that boundary into the conditional tear support.
                    F slope=dot(fold.rise,fold.rise);
                    F angular=sq(fold.cone)*(.24f+.16f*slope);
                    F coverage=angular/(.027f+angular);
                    F crest=mean*(.31f+.405f*mean);
                    m2=hi(m2,mix(m2,crest,coverage));
                    tearPower=mix(tearPower,m2,fold.weight);
                }
            }
            if(any(sensor<1.845f)){
                F phase=frac(y*3.1f);
                F shear=y+.221f*(smooth(.281f,.73349f,phase)-phase);
                F weight=smooth(1.844f,.44f,sensor);
                auto side=[&](V dp){
                    auto q=mineral::read(frame,dp,sensor,11,0,shear);
                    F u=q.value/hi(.00001f,q.weight);
                    F input=response(u);
                    if(resolve)input=mix(input,mean,smooth(.64f,2.44f,radius)*support*0.75f);
                    if(resolve){
                        // First-order input covariance of the two axes.
                        // A symmetric rule preserves their mean across a
                        // smooth activation edge.
                        V derivative=q.rise*(frame.layers[11].scale*direction);
                        F major=radius*dot(derivative,tangentD);
                        F minor=frontal*dot(derivative,azimuth);
                        F rms=.40824829f*1.7f*support*sqrtF(sq(major)+sq(minor));
                        F sigma=rms/sqrtF(1.f+sq(rms)*6.25f);
                        input=.5f*input+.25f*(response(u+sigma)+response(u-sigma));
                    }
                    return input;
                };
                V skew=tangentD*(0.279f*direction*radius*support);
                // Two tangent-plane strata, with separate shutter
                // integration inside each. Coincident samples have
                // identical weights, so collapse those pairs exactly.
                const bool still=radiationOnly||
                    (frame.shutter.x==0.f&&frame.shutter.y==0.f&&frame.shutter.z==0.f);
                auto strand=[&](V dp){
                    return still?side(dp):.5f*(side(dp-displacement)+side(dp+displacement));
                };
                F middle=resolve ? .5f*(strand(hit.dp-skew)+strand(hit.dp+skew)):strand(hit.dp);
                mean=sel(sensor>.44f,mix(mean,middle,weight),middle);
            }
            fissure=mix(fissure,mean,fold.weight);
        }
    }
    F splitBase=split*.214f+.234f*shearProvince+.249f*seam;
    split=sat(splitBase+.824f*fissure);
    vault::Response conduit;
    const bool resolveBed=frame.carved.live&&any(frontal<.25f);
    F natural=0.f;
    if(resolveBed){
        conduit=frame.carved.read<3,false,true>(frame.layers,hit.dp,frontal);
        natural=1.f-frame.grade.weight(hit.dp);
        conduit.glow=conduit.glow*natural;
        conduit.lip=conduit.lip*natural;
        conduit.bowl=conduit.bowl*natural;
    }
    F parent=source.field,opening=0,cell=0,glaze=0,scale=0;
    V facets(0);
    F tear=0,clinkerAge=0,shoulder=0;
    F chilledFold=0,crustFracture=0,polish=0;
    V jointRise(0);
    F bankTone=0,clastTone=0,resolvedSlope=0,foldHeight=0;
    // Fissures branch on successively smaller scales in a moving melt.
    // Rock and the parent fault remain fixed as its skin flexes and tears.
    for(int j:{4,6,8,10,12,14,16}){
        float width=j==4?.028f:j==6?.024f:j==8?.019f:j<13?.023f:.016f;
        float gain=j<8?.709f:j<12?.814f:.849f;
        if(!any(footprint<frame.layers[j].wavelengthMeters)){
            opening=opening+(1-opening)*(((2.785f*width)*gain)*(j>=8?.965f*.814f:.965f));
            continue;
        }
        auto layer=read(j,.59f*parent);
        V edgeSlope(0);
        auto crust=mineral::fracture(frame,hit.dp,footprint,j,0x382abaa3u,
                                    .459f*parent+.347f*layer.value,&edgeSlope);
        // Keep the solid basalt fixed. Moving clinker is carried by
        // molten channels only, independently of this joint pattern.
        F resolvedGate=0.f,resolvedDelta=0.f,resolvedCrack=0.f;
        F originalShift=dot(edgeSlope,displacement)*frame.layers[j].scale;
        const V plateSlope=edgeSlope;
        if(resolveBed&&(j==10||j==12)){
            // Keep the hierarchy's slow mantle forcing above this
            // resolved static bed. Transfer the aperture in radiance
            // space, never interpolate the two sets of coordinates.
            const auto& seam=conduit.thermal[j==10?0:1];
            F fraction=seam.coverage*natural;
            F old=dot(edgeSlope,displacement)*frame.layers[j].scale;
            F move=dot(seam.rise,displacement)*frame.layers[j].scale;
            F sigma=1.f/sqrtF(sq(width)+1.49f*sq(crust.cone)+2.f*sq(old));
            F sigmaNew=1.f/sqrtF(sq(width)+1.49f*sq(crust.cone)+2.f*sq(move));
            F first=bell(crust.gap*sigma)*(width*sigma);
            F second=bell(seam.gap*sigmaNew)*(width*sigmaNew)*(.23f+.84f*seam.open);
            F gate=crust.filter*fraction;
            resolvedGate=gate;
            resolvedDelta=(second-first)*gate;
            resolvedCrack=seam.gap;
            edgeSlope=mix(edgeSlope,seam.rise,gate*.57f);
        }
        F shift=originalShift;
        F projected=sq(shift);
        F sigma=1.f/sqrtF(sq(width)+1.49f*sq(crust.cone)+2.f*projected);
        F r=mix(2.785f*width,bell(crust.gap*sigma)*(width*sigma),crust.filter);
        r=sat(r+resolvedDelta);
        F edge=bell((crust.gap-.115f)/(.039f+crust.cone));
        F window=smooth(.462f,.089f,layer.cone);
        F wrinkle=sine(6.51f*layer.value+2.17f*parent)*window*smooth(.157f,.019f,layer.cone);
        // Deformation localizes cool plates. Coarse clinker survives
        // in broken bands rather than forming a continuous polygon mesh.
        F chunk=smooth(-.21f,.487f,.94f*parent+.61f*layer.value+.31f*grain+.183f*s.sediment);
        F contact=window*(.176f+.824f*chunk);
        if constexpr(!radiationOnly){
            if(j>=8&&j<=14){
                // Contraction turns the flanks inward over a wider span
                // than the hot slot. Differentiate the cubic flank on
                // each bed separately before exchanging their coverage.
                F x=sat(1.f-3.125f*crust.gap);
                F cut=ease(x);
                V rise=plateSlope*(x*(1.f-x));
                if(resolveBed&&(j==10||j==12)){
                    F y=sat(1.f-3.125f*resolvedCrack);
                    cut=mix(cut,ease(y),resolvedGate);
                    rise=mix(rise,conduit.thermal[j==10?0:1].rise*(y*(1.f-y)),resolvedGate);
                }
                const float tilt=j==8?.055f:j==10?.105f:j==12?.085f:.045f;
                F bandwidth=smooth(.18f,.03f,crust.cone);
                F share=bandwidth*(.50f+.50f*chunk);
                jointRise=jointRise+rise*((4.f*tilt)*share);
                resolvedSlope=resolvedSlope+sq(tilt*bandwidth);
                // The cubic covers about 37% of a weighted simplex.
                F section=share*(.37f-cut);
                if(j==8){bankTone=.72f*section;foldHeight=11.f*layer.value;}
                else clastTone=clastTone+section*(j==10?1.f:j==12?.76f:.42f);
            }
        }
        F lip=bell((crust.gap-.074f)/(.037f+.86f*crust.cone))*contact/(1+11.f*crust.cone);
        F gouge=bell(crust.gap/(.031f+.74f*crust.cone))*contact/(1+9.f*crust.cone);
        if(resolveBed&&(j==10||j==12)){
            F rooted=bell((resolvedCrack-.074f)/(.037f+.86f*crust.cone))*contact/(1+11.f*crust.cone);
            F floor=bell(resolvedCrack/(.031f+.74f*crust.cone))*contact/(1+9.f*crust.cone);
            lip=mix(lip,rooted,resolvedGate);
            gouge=mix(gouge,floor,resolvedGate);
        }
        facets=facets+edgeSlope*((.116f*lip+.014f*contact)*window);
        shoulder=hi(shoulder,lip);
        tear=hi(tear,gouge*(.328f+.781f*sat(.5f+layer.value+.27f*parent)));
        clinkerAge=clinkerAge+(.51f*layer.value+.16f*crust.field-.128f*lip)*window;
        // The slow cooling skin compresses into ropy folds. Where the
        // strain exceeds its yield, the same folds break into clinker.
        // Finer folds inherit their direction from the previous scale.
        if(j>=8&&j<=14){
            F flow=smooth(-.32f,.298f,.61f*parent+.47f*layer.value-.197f*grain+.11f*crust.field);
            F viscosity=smooth(-.331f,.51f,grain+.39f*parent-.17f*cell);
            F crumple=(2.18f+.882f*viscosity)*layer.value+.774f*parent+.12f*crust.field;
            F height=frac(crumple+.5f)-.5f;
            F frequency=(2.18f+.882f*viscosity)*frame.layers[j].scale;
            F walk=dot(layer.rise,displacement)*frequency;
            auto sample=[&](F dz){return 1/(1+sq(5.1f*(frac(crumple+.5f+dz)-.5f)));};
            F profile=.5f*(sample(walk)+sample(-walk));
            F ridge=height*sq(profile)*smooth(.50f,.412f,absF(height));
            F rake=smooth(.187f,.039f,layer.cone);
            F wave=flow*rake;
            F fracture=(1-flow)*rake;
            facets=facets+layer.rise*(ridge*wave*(-4.61f));
            facets=facets+edgeSlope*((.163f*lip+.042f*contact-.054f*gouge)*fracture);
            F bed=wave*(profile-.468f);
            chilledFold=chilledFold+bed;
            crustFracture=hi(crustFracture,fracture*gouge);
            polish=hi(polish,wave*profile);
        }
        F flank=1.f-2.f*sat(.5f+4.f*(layer.value+.031f*parent));
        facets=facets+layer.rise*((.024f*wrinkle+.063f*flank)*window);
        F broken=smooth(-.414f,.249f,layer.value+.37f*parent+.338f*grain+.207f*crust.field);
        F reach=mix(.965f,.021f+1.187f*broken,crust.filter);
        if(j>=8)reach=reach*(.814f+.17f*window);
        opening=opening+(1-opening)*(r*gain*reach);
        glaze=hi(glaze,edge*gain*crust.filter);
        scale=scale+(.331f*wrinkle+.61f*layer.value)*window;
        cell=cell+float((j&2)?-.449f:.49f)*layer.value;
        parent=crust.field;
    }
    // Same vertical heat forcing as basalt in the climate solver. On the
    // surface a finite crust is fed by low basins and active rifts.
    // The survey stores integrated thickness, levee fragmentation,
    // burial and recency, then thermal transport, conduit history,
    // overflow and rubble fraction. Only the live sheet adds fresh heat.
    paleo::Chemistry rock{};
    const auto* chart=frame.evolution.table;
    F cover=0,reopen=1;
    if(chart){
        rock=paleo::sample(*chart,n);
        cover=sat(rock.salt*(1.34f-.42f*rock.ridge));
        F pressure=rock.activity+.267f*rock.scour+.141f*rock.heat;
        F source=smooth(.192f,.841f,pressure+.18f*rock.snow-.29f*cover);
        reopen=sat(.317f+.717f*source+.217f*smooth(.063f,.711f,s.crust));
    }
    F geothermal=sat(.45f+.00066f*(8300.f-h));
    F pressure=(7878.f-h-89.f*s.ridges+302.f*fault+163.f*seam+91.f*mantle.value);
    F basin=smooth(-1,1,pressure/sqrtF(204.f*204.f+5.f*s.heightVariance));
    F flow=smooth(1.045f,.106f,flowGrade);
    F ventHeat=smooth(.038f,.881f,s.dune);
    F apron=smooth(.063f,.711f,s.crust);
    F supply=sat(geothermal*(.043f+basin*(.286f+.711f*flow))+.36f*fault+.708f*ventHeat);
    F thermalMean=supply,third=supply*sq(supply);
    F missing=s.heightVariance;
    if(any(missing>36.f)){
        // Elevation constrains BOTH crustal pressure and melt supply.
        // Their shared subpixel variance cannot be integrated by first
        // averaging either factor. Split a Gaussian into four positive
        // height strata and carry the first three moments of the joint
        // geotherm. Each retains its within-stratum uncertainty.
        F spread=sqrtF(hi(0,missing));
        F outer=1/sqrtF(204.f*204.f+missing*.9955f);
        F inner=1/sqrtF(204.f*204.f+missing*.39826f);
        F hydro=.286f+.711f*flow;
        F deep=.36f*fault+.708f*ventHeat;
        F m=0,s=0,q=0;
        auto stratum=[&](F dz,float weight,F scale){
            F drive=sat(.45f+.00066f*((8300.f-h)-dz));
            F head=smooth(-1,1,(pressure-dz)*scale);
            F x=sat(drive*(.043f+head*hydro)+deep);
            m=m+x*weight;
            s=s+sq(x)*weight;
            q=q+sq(x)*x*weight;
        };
        stratum(-1.5251353f*spread,.15865525f,outer);
        stratum(-.4598622f*spread,.34134475f,inner);
        stratum(.4598622f*spread,.34134475f,inner);
        stratum(1.5251353f*spread,.15865525f,outer);
        F filtered=smooth(36.f,1458.f,missing);
        supply=mix(supply,m,filtered);
        thermalMean=mix(thermalMean,s/hi(.00001f,m),filtered);
        third=mix(third,q,filtered);
    }
    const bool live=volcanism::valid();
    volcanism::Sheet region{};
    F jet=0,soot=0,coat=0;
    if(live){
        region=volcanism::sample(n,frame.exposure);
        jet=region.discharge();
        // Scale all three moments of the subpixel source consistently.
        // A hot, blocked lake remains fed while the gas cap recharges.
        F recharge=smooth(2.6f,6.35f,region.pressure);
        F feed=.711f+.184f*recharge+.268f*jet;
        supply=sat(supply*feed);
        thermalMean=sat(thermalMean*feed);
        third=sat(third*sq(feed)*feed);
        // Fallout settles in hollows sheltered from the prevailing wind.
        // Fresh incandescent material exposes new uncoated rock.
        F trapped=sat(.693f-.512f*flowGrade+.376f*grain+.514f*clinkerAge-.436f*tear-.34f*flow*jet);
        soot=region.deposit/(.00174f+region.deposit);
        coat=soot*trapped*(1-.784f*supply);
    }
    if(chart){
        // Open conduits reheat rubble much faster than the interior
        // of a deep, slowly quenched flood basalt. Retain the joint
        // moments of active fraction and temperature at coarse scales.
        F gain=mix(reopen,1.f,sat(.78f*ventHeat+.53f*jet+.28f*fault));
        supply=supply*gain;
        thermalMean=thermalMean*gain;
        third=third*sq(gain)*gain;
    }
    volcano::Rock lavaRock;F young=0,tone=.5f;
    if(volcano::enabled()&&frame.solved.count){
        // On a solved volcano its own lava decides where melt is fed.
        lavaRock=volcano::at(frame.solved,hit.dp,footprint);
        if(lavaRock.any){F fed=lavaRock.heat*(.80f+.25f*grain);supply=mix(supply,fed,lavaRock.cover);thermalMean=mix(thermalMean,fed,lavaRock.cover);third=mix(third,fed*fed*fed,lavaRock.cover);}
    }
    static const bool rafts=[]{const char* q="1";return q&&*q=='1';}(),crust_=[]{const char* q="1";return q&&*q>'0';}();
    if(rafts){
        // The great lava plains carry rafts of cold crust, sixty metres to a kilometre wide; the melt runs in lanes between them, faults and vents stay open.
        const F raft=smooth(-.22f,.34f,.80f*mineral::read(frame,hit.dp,footprint,7,0x5e21c7d9u).value+.50f*mineral::read(frame,hit.dp,footprint,8,0x3aa8f015u).value+.26f*mineral::read(frame,hit.dp,footprint,9,0x7710c3b3u).value+.30f*graben.field)*(1.f-sat(2.f*fault+1.5f*ventHeat))*(1.f-lavaRock.cover)*(crust_?F(1.f):volcano::plain(n));
        F keep=1.f-.90f*raft;
        if(crust_){
            // One rule for all open lava: plates of thirty and of seven metres, dark, with narrow seams that glow; wide and bright only in the lanes between the rafts, where it flows.
            const auto big=mineral::fracture(frame,hit.dp,footprint,9,0x5ea1c3d7u,.5f*grain),part=mineral::fracture(frame,hit.dp,footprint,10,0x2c7b91e3u,.3f*grain);
            const F seam_=sat(1.25f*big.aperture(.024f)+.80f*part.aperture(.022f)),lane=(1.f-raft)*(1.f-lavaRock.cover),plate_=raft+lane*(.62f+.30f*smooth(-.2f,.5f,big.field+.4f*part.field));
            const F still=lo(F(1.f),plate_)*(1.f-lavaRock.cover)*(1.f-sat(2.f*fault+1.5f*ventHeat));
            keep=1.f-still*(.972f-.86f*seam_);
            // What lies there is lava that ran not long ago: dark basalt, not the old sulphur ground under it. No two plates have the same tone, the older ones rusty.
            young=smooth(.07f,.34f,supply)*(1.f-lavaRock.cover);tone=sat(.5f+.9f*big.field+.7f*part.field);
            if constexpr(!radiationOnly){
                // Carry the 30 m raft shoulders between the flow banks
                // and the smaller pieces of the same cooling lid.
                foldHeight=foldHeight+4.f*big.field;
                F cut=ease(sat(1.f-3.125f*big.gap));
                bankTone=bankTone+(.45f+.55f*raft)*smooth(.18f,.03f,big.cone)*(.37f-cut);
            }
        }
        supply=supply*keep;thermalMean=thermalMean*keep;third=third*keep*keep*keep;
    }
    F vent=split*(.313f+.794f*flow);
    auto main=tube(frame,hit,ng,tubeFoot,h,time,8,V(0),V(0),resolve);
    auto branch=tube(frame,hit,ng,tubeFoot,h,time,10,V(0),displacement,resolve);
    if(resolve){
        // Integrate incandescent conduits over both tangent axes. The
        // supply sill, flow scale and sealing clasts share each point.
        // Carry heat-weighted aperture and its second moment together.
        F patch=sat(1.f-sq(grazingBed));
        F aperture=support*smooth(0.f,.291f,patch)*smooth(8.f,3.8f,radius);
        if(any(aperture>0)){
            // Approximate footprint covariance in world metres. Closing
            // facing support near the pole avoids a rotating tangent.
            V p=tangentD*(direction*radius);
            V q=azimuth*(direction*frontal);
            float corner=.28867513f;
            V a=p*(corner*0.8f);
            V b=q*(corner*0.8f);
            constexpr float c=0.47f;
            float m=std::sqrt(std::max(.0001f,1.f-c*c));
            V x=a*m+b*c;
            V y=b*m-a*c;
            F sigma=radius*0.49f;
            auto point=[&](V dp){
                auto sill=mineral::read(frame,dp,sigma,9,0xc17e5a59u);
                auto streak=mineral::read(frame,dp,sigma,10,0x68ac2dbdu,.38f*sill.value);
                auto cap=mineral::read(frame,dp,sigma,11,0x1e495f7bu,.49f*streak.value);
                F seal=smooth(-.41f,.476f,-cap.value+.34f*sill.value);
                F breadth=.058f*mix(1,.217f+1.564f*seal,streak.weight);
                F delta=streak.value+.038f+.179f*cap.value;
                F mask=smooth(-.292f,.209f,sill.value+.281f*streak.value-.381f*cap.value);
                F temp=sat(.012f+1.34f*mask*(.226f+.764f*seal));
                F level=mix(branch.heat,mix(.47f,temp,streak.weight),0.89f);
                V gradient=streak.rise*frame.layers[10].scale+cap.rise*(.179f*frame.layers[11].scale);
                F variance=1.55f*sq(dot(gradient,displacement));
                F cone2=sq(streak.cone*.693f);
                F addition=cone2*(.18f+.13f*dot(streak.rise,streak.rise))+variance;
                auto joint=[&](F w){
                    F r=sqrtF(sq(w)+addition);
                    return mix(1.81f*w,bell(delta/r)*(w/r),streak.weight);
                };
                F exposure=joint(breadth);
                return V(level*exposure,sq(level)*joint(.70710678f*breadth),exposure);
            };
            V center=hit.dp;
            V flux=.25f*(point(center+x+y)+point(center+x-y)+point(center-x+y)+point(center-x-y));
            F prior=branch.aperture*branch.heat;
            F amount=aperture*0.88f;
            F mean=mix(prior,flux.x,amount);
            F power=mix(branch.second*sq(branch.heat),flux.y,amount);
            F temperature=mix(branch.heat,flux.x/hi(.0000001f,flux.z),amount*0.89f);
            temperature=hi(temperature,power/hi(.0000001f,mean));
            // Keep the original solution on rays outside the transverse
            // footprint even when another lane needs all four samples.
            auto activePatch=amount>0.f;
            branch.heat=sel(activePatch,hi(temperature,mean),branch.heat);
            branch.aperture=sel(activePatch,mean/hi(.0000001f,branch.heat),branch.aperture);
            branch.second=sel(activePatch,power/hi(.0000001f,sq(branch.heat)),branch.second);
        }
    }
    F ribbon=hi(main.aperture*main.heat,branch.aperture*branch.heat);
    F margin=hi(main.edge*main.heat,branch.edge*branch.heat*.577f);
    if(lavaRock.any){const F alive=1.f-lavaRock.cover*(1.f-sat(3.f*lavaRock.heat));margin=margin*alive;ribbon=ribbon*alive;}
    F shear=sat(.59f+.46f*cell+.31f*grain+.37f*source.field-.44f*s.rock);
    F fresh=sat(.019f+.437f*opening*(.348f+1.138f*shear)+.709f*vent+.618f*fault+.347f*seam+.22f*ventHeat+.364f*ribbon);
    F dark=sat(.546f+.143f*cell+.148f*grain+.169f*lamina-.091f*scale+.131f*s.fine);
    F plates=sat((dark-.18f)*1.27f+.32f*s.rock+.21f*glaze);
    F spread=1/sqrtF(1.37f+2.79f*pigment);
    F center=.49f+(fresh-.307f-.233f*plates)*spread;
    F fracture=smooth(.241f,.913f,center);
    F cone=footprint*frame.layers[2].scale;
    if(any(cone>.024f)){
        // A cone across the shield samples disjoint cooling plates.
        // Match a second moment of their unresolved ingress BEFORE
        // evaluating the opening threshold. A three-node rule avoids
        // both clipping a bright vein and warming every cold face.
        F radius=0.231f*spread*smooth(.024f,.277f,cone);
        F high=smooth(.241f,.913f,center+radius);
        F low=smooth(.241f,.913f,center-radius);
        fracture=fracture+(high+low-2*fracture)*(1.f/6);
    }
    F exposed=sat(supply*(.236f*vent+.815f*fracture+.14f*opening+.157f*ventHeat)+.196f*third*(1-plates));
    F film=sat((.191f+.909f*supply)*ribbon*(.43f+.817f*shear+.193f*grain+.162f*glaze));
    exposed=hi(exposed,film*sat(.79f+.216f*shear+.23f*grain));
    // Conductive skin growth. A shared stream of cooling parcels feeds
    // both the exposed lava and the light returned by nearby cliffs.
    // Thickness rises approximately as the square root of elapsed cooling
    // time. Dark vesicular crust carries heat under its outermost layer.
    auto crust=pahoehoe(frame,hit,skinFoot,time,main,branch,ribbon,supply);
    F clinker=sat(.391f+.39f*clinkerAge+.574f*grain+.36f*cell+.19f*lamina);
    F stream=sat(supply*(1.543f*ribbon+.57f*vent+.274f*fracture));
    F lid=smooth(.012f,.911f,clinker+.39f*crust.skin-.631f*tear-.23f*shoulder);
    F basal=exposed*(1-.492f*lid)-.037f*lid+.027f*margin;
    // The thin skin carries compressed folds to the active edge.
    // Tear lines show the hotter melt directly while crusted rafts
    // remove the underlying glow. Carry their mean to broad cones.
    F chilled=sat(.381f-.753f*crust.tear+1.329f*crust.skin);
    F fractureLight=tear*stream*.986f+crust.tear*stream*.937f;
    exposed=sat(basal*(1.-.812f*crust.skin*chilled)+fractureLight);
    facets=facets+crust.rise*stream;
    if(resolveBed){
        // The small exposed floor samples the mantle below the
        // solid lid. In its cool parts sintered dust and airborne
        // sulphur can seal the vent along either side of the flow.
        // A local depression exposes hot material only where a
        // pressurised branch reaches it. An insulated hairline can
        // still cast a shadow. Neighbouring coarse cracks supply
        // younger cross-cuts without activating isolated hot sparks.
        F inlet=sat(.94f*ribbon+.73f*seam+.64f*fault+.31f*ventHeat);
        F head=smooth(.172f,.721f,.747f*supply+inlet);
        F recharge=supply*sqrtF(hi(0.f,head));
        F clean=smooth(.19f,.86f,.611f+.519f*clinkerAge+.49f*grain+.631f*s.fine-.314f*chilledFold);
        F feed=conduit.glow*recharge*(.501f+.499f*clean);
        exposed=hi(exposed,feed*(1.476f-.672f*supply));
        exposed=hi(exposed,conduit.bowl*stream*.117f);
        stream=hi(stream,feed);
    }
    if(lavaRock.any)exposed=exposed*(1.f-lavaRock.cover*(1.f-sat(3.f*lavaRock.heat)));
    F cooling=sat(.978f-.784f*exposed-.166f*fresh+.116f*plates-.189f*margin+.197f*lid-.39f*stream*crust.tear);
    F skin=1423.f-896.f*sqrtF(cooling);
    F core=1423.f-137.f*(1.f-thermalMean)-86.f*(1.f-fresh)+41.f*film+24.f*stream*crust.tear;
    if(live){
        F bath=region.liquid-1423.f;
        F exposedSkin=region.skin-760.f;
        core=core+.489f*bath+.098f*exposedSkin+39.f*(jet-.317f);
        skin=skin+.117f*exposedSkin+.226f*bath;
        exposed=sat(exposed*(.892f+.418f*jet)*(1-.463f*coat));
    }
    if(frame.carved.live){
        // A thin solidifying silicate layer separates an advected
        // parcel from its radiating surface. The cooling penetration
        // depth is proportional to the square root of residence time.
        // Tearing and a newly opened seam uncover the hot interior.
        F fissured=sat(.71f*tear+.53f*crust.tear+.64f*margin);
        if(resolveBed)fissured=hi(fissured,conduit.glow);
        F dwell=sat(.347f+.517f*crust.skin+.319f*lid-.37f*stream*crust.tear);
        F cooled=sqrtF(dwell)*(1.f-.943f*sq(fissured));
        // At T0 = 1423 K the radiative flux through a 1.43 mm
        // rind is equivalent to a 176 K temperature drop using
        // emittance 0.91 and conductivity 1.72 W/(m K).
        // Solve T + A[(T/T0)^4-(560/T0)^4] = T_bulk with two
        // bounded Newton corrections. Only the exposed fraction
        // carries this surface. Keep previously insulated crust.
        // Mobile lava exposed over a continuous sheet cools in
        // this boundary layer. Small windows already average a
        // molten source with insulating crust. Keep their source.
        F slab=hi(exposed*sat((core-1150.f)*(1.f/272.f)),.67f*smooth(1104.f,1382.f,skin));
        F A=176.f*cooled*smooth(.157f,.601f,slab);
        F z=core*(1.f/1423.f);
        F delta=A*(pow4(z)-.023985f)/(1.f+A*(4.f/1423.f)*z*sq(z));
        z=(core-delta)*(1.f/1423.f);
        delta=delta+(A*(pow4(z)-.023985f)-delta)/(1.f+A*(4.f/1423.f)*z*sq(z));
        core=core-hi(0.f,delta);
        skin=lo(skin,hi(core,skin-delta));
    }
    // A subpixel hole under a cool basalt lid has two independent
    // temperatures. Sum the first two energy moments before taking the
    // display transfer. At full resolution the residual area vanishes.
    V hot=incandescent(core),cold=incandescent(skin);
    V glow=hot*exposed+cold*(1-exposed);
    // Variance fit on paired 3x3 spatial and four-time integrations.
    F unresolved=.036f*smooth(.004f,.174f,footprint)+.047f*smooth(.065f,2.f,footprint);
    F variance=unresolved*(exposed+0.007f*supply)*(1.f-exposed);
    V added=(hot-cold)*(hot-cold)*variance;
    glow=V(sqrtF(sq(glow.x)+added.x),sqrtF(sq(glow.y)+added.y),sqrtF(sq(glow.z)+added.z));
    V smoothNormal=norm(mix(ng,bed,.204f+.248f*sat(rough)));
    V np=mineral::lean(smoothNormal,n,facets,.783f+.314f*plates);
    F lavaTone=1.f;const V solidAt=volcano::solid(hit.dp,n,h);const F steepRock=smooth(.30f,.75f,slope);if(lavaRock.any)np=clinker::near(frame,solidAt,footprint,np,n,lavaRock,slope,lavaRock.cover*(1.f-sat(2.f*exposed)),grain,lavaTone,h);
    F foam=sat(.491f+.17f*grain+.337f*clinker-.517f*stream+.344f*shoulder);
    V flowAxis=mix(main.flow,branch.flow,branch.aperture);
    auto pores=bubbles(frame,hit.dp,footprint,d,ng,np,flowAxis,foam,natural);
    glow=glow+incandescent(1044.f+284.f*margin)*(.192f*margin*supply);
    // A fractured cold skin exposes glowing material at the base
    // of a few deep cavities. Thin walls transmit shortwave emission.
    F deep=sat((.14f+1.861f*exposed)*supply)*pores.heat;
    V luminous=glow*(3.13f*sat(1-.13f*chilledFold))+incandescent(core)*(.714f*deep);
    if constexpr(radiationOnly){
        // Keep bolometric power separate from visible radiance.
        *fourth=mix(pow4(skin*(1.f/1423.f)),pow4(core*(1.f/1423.f)),exposed);
        // The visible crust filters *amplitudes* before squaring.
        // Transfer between surfaces instead needs the second moment.
        // E[(Lcold + z*(Lhot-Lcold))^2] contains Var(z) * (Lhot-Lcold)^2.
        // Split the unresolved hot/cold support between two coherent
        // halves of the facet. Subtract the variance already integrated
        // by the time and spatial solver to prevent double counting.
        F remaining=.5f*hi(0.f,exposed*(1.f-exposed)-variance);
        V span=(hot-cold)*(3.13f*sat(1-.13f*chilledFold));
        return luminous*luminous+span*span*remaining;
    }
    const F ashen=dunes::enabled(3)&&frame.desert.q?smooth(.15f,1.6f,s.desertSand):F(0.f);      // how far loose ash covers the rock
    np=any(ashen>0.f)?norm(mix(pores.normal,ng,ashen)):pores.normal;
    visibility=visibility*pores.direct;
    // The luminous slot can overlap its bowl. Their combined occlusion
    // can cover the whole disc but cannot subtract incoming radiance.
    if(resolveBed)visibility=visibility*hi(0.f,1.f-.763f*conduit.bowl-.38f*conduit.glow);
    F voids=smooth(.19f,.81f,-cell*.43f+s.fine*.19f-.17f*scale+.29f*grain);
    F stain=smooth(-.21f,.54f,.56f*grain+.34f*mantle.value-.25f*cell+.21f*s.sediment);
    V clast=mix(V(.083f,.091f,.123f),V(.261f,.172f,.143f),stain);
    V ash=mix(V(.226f,.217f,.259f),V(.53f,.39f,.32f),stain);
    V basalt=mix(clast,ash,sat(.16f+.33f*plates+.216f*grain+.19f*lamina+.142f*cell));
    basalt=basalt*(.898f+.136f*scale+.243f*s.fine-.44f*voids-.28f*s.rock);
    basalt=mix(basalt,V(.041f,.043f,.068f),.63f*apron);
    basalt=basalt*sat(.736f+.429f*clinker+.234f*grain+.157f*clinkerAge-.546f*tear);
    basalt=basalt*(sat(.683f+.351f*chilledFold-.327f*crustFracture+.134f*clinker)*1.35f);
    F bloom=0,glassy=0;
    if(chart){
        // A rapidly quenched flood makes vitreous, nearly black plains.
        // Along the levees gas can escape. Exposed breccia oxidises,
        // then pale condensates collect on the cooler flank. The live
        // mantle controls where heating drives the crust off again.
        F valley=sat(.64f*rock.trough+.36f*cover);
        F age=1.f-rock.snow;
        F head=sat(.64f*rock.activity+.36f*rock.heat);
        F bank=sat(.67f*rock.ridge+.47f*rock.scour-.29f*valley);
        F plume=smooth(-.29f,.424f,.76f*mantle.value+.51f*graben.field+.22f*source.field);
        // Mobile sulphur does not stay in one finite-volume cell. Trace
        // the broad pressure province, then vary the amount with the
        // solved local delivery. Only the gas vents have sharp boundaries.
        F altered=sat(.43f*age+.17f*bank+.33f*(1-plume)+.159f*s.ridges);
        F feeder=sat(.173f*head+.11f*bank+.28f*active+.25f*plume+.253f*jet+.174f*seam);
        F cold=1-smooth(593.f,886.f,skin);
        F weather=sat(.39f+.49f*grain+.27f*lamina+.29f*clinkerAge+.19f*cell);
        // Broaden the transition by the unresolved pigment variance.
        // Both coverage and linear reflectance survive the last octave.
        F sharp=1/sqrtF(.0289f+.164f*pigment);
        F hematite=smooth(-1,1,(altered+.174f*weather-.079f*valley-.716f)*sharp);
        F brimstone=feeder+.18f*altered+.091f*grain+.079f*lamina-.053f*valley;
        F outlet=smooth(-1,1,(brimstone-.751f)*sharp);
        F safe=(1-sat(.88f*stream+1.57f*exposed+.59f*tear))*cold;
        bloom=outlet*safe*sat(.61f+.35f*weather-.49f*slope+.36f*shoulder);
        glassy=valley*(1-altered)*sat(1.11f-.72f*clinker-.48f*voids);
        V glassRock=mix(V(.037f,.054f,.084f),V(.191f,.205f,.232f),weather);
        V ferric=mix(V(.119f,.093f,.107f),V(.441f,.316f,.244f),weather);
        V stone=mix(glassRock,ferric,hematite);
        V ash=mix(V(.668f,.652f,.307f),V(.644f,.687f,.711f),sat(.81f*altered+.43f*age-.26f*bank));
        stone=stone*hi(.173f,.84f+.18f*glaze+.31f*clinker-.49f*tear-.42f*voids);
        F coverRock=sat(.68f+.31f*glassy+.16f*bank);
        V deposit=mix(basalt*basalt,stone*stone,coverRock);
        basalt=skylight::display(mix(deposit,ash*ash,bloom*sat(.68f+.25f*weather-.46f*voids)));
    }
    if(live){
        V scoria=mix(V(.138f,.146f,.17f),V(.448f,.346f,.301f),sat(.49f+.613f*stain+.319f*grain));
        basalt=mix(basalt,scoria,coat*(1-.89f*bloom));
    }
    if(resolveBed){
        // Oxidised pressure ridges reflect more light than a sealed
        // cavity. The cool fractions alone absorb the returned light.
        F glassyLip=sat(.5f+.6f*clinkerAge+.87f*s.fine+.52f*grain);
        basalt=basalt*hi(.17f,1.f+(.143f+.161f*glassyLip)*conduit.lip-.467f*conduit.glow-.127f*conduit.bowl);
    }
    // Dust and ochre settle below the back of a broken flow. Fresh
    // glass appears on the sheared face. A hot skin burns the veneer
    // away before the incandescent energy is composited.
    BedFace cuticle(s,d,ng,footprint,.0061f);
    F retain=(1.f-sat(exposed))*(1.f-smooth(631.f,989.f,skin));
    F depositMask=retain*sat(.41f+.43f*clinker+.31f*voids+.291f*bloom);
    V rust=mix(V(.223f,.162f,.103f),V(.149f,.146f,.136f),glassy);
    V splitTone=V(1.f)-rust*(cuticle.relief*depositMask);
    splitTone=splitTone+V(.117f,.057f,.014f)*(retain*cuticle.edge*(1.f-bloom));
    basalt=basalt*splitTone;
    if(any(young>0.f))basalt=mix(basalt,mix(V(.235f,.232f,.240f),V(.372f,.318f,.292f),tone*tone)*(1.f+.16f*grain),.93f*young);
    if(lavaRock.any)basalt=mix(basalt,volcano::colour(lavaRock,mix(grain,.75f*mineral::read(frame,solidAt,footprint,10,0x5b17e2c9u).value+.45f*mineral::read(frame,solidAt,footprint,11,0x2ce90b13u).value,steepRock),mix(s.fine,mineral::read(frame,solidAt,footprint,12,0x4d02a7f1u).value,steepRock),mineral::read(frame,solidAt,footprint,8,0x6c1e52d3u).value,mineral::read(frame,solidAt,footprint,9,0x19d7a34fu).value,0.f,mineral::read(frame,solidAt,footprint,7,0x40b9e27du).value,h,slope,footprint)*lavaTone*(.86f+.36f*basalt.y),lavaRock.cover*.94f);
    if(any(ashen>0.f)){
        const auto material=frame.desert.at(hit.dp,hi(footprint,.00001f));
        const V ash=mix(basalt,V(.448f,.346f,.301f),sat(material.activity));
        basalt=mix(basalt,ash,ashen);
    }
    // Old levees and young broken flows have different block sizes.
    // Keep glass, liquid, ash cover and the surveyed apron separate.
    const F levee=sat(.10f+.74f*rock.strain+.42f*rock.ridge-.31f*cover);
    const F scarp=sat(.74f-.54f*lavaRock.age+.27f*lavaRock.form);
    const F rubble=sat(mix(levee,scarp,lavaRock.cover)+.27f*shearProvince+.24f*clinker+.18f*crustFracture);
    const F native=resolveBed?natural:1.f-frame.grade.weight(hit.dp);
    const F melt=sat(2.f*exposed+film+stream*crust.skin+lavaRock.cover*lavaRock.heat);
    const F rind=native*retain*(1.f-ashen)*(1.f-melt)*(1.f-hi(glassy,sq(polish)))*(1.f-lavaRock.cover*lavaRock.ash);

    // A steep cut traverses successive flow tops even if the ray barely
    // moves on the reference sphere. Follow the actual hit elevation and
    // the local dip of the lid. Solved volcano walls already have beds.
    F ledge=0;
    const F wall=smooth(.68f,1.31f,flowGrade)*(1.f-lavaRock.cover);
    if(any((wall*rind>0.f)&(footprint<6.5f))){
        F height=h+foldHeight;
        for(int i=0;i<3;i++){
            const float size=i==0?26.f:i==1?7.1f:1.9f;
            F px=footprint*(1.f/size);
            if(!any(px<.25f))break;
            F u=height*(1.f/size)+float(i)*31.f;
            F step=volcano::beds(u-.11f,.5f*px)-volcano::beds(u+.11f,.5f*px);
            ledge=ledge+step*smooth(.25f,.055f,px)*(i==0?.72f:i==1?.62f:.47f);
        }
        ledge=wall*lo(.60f,hi(-.60f,ledge));
        jointRise=jointRise-n*ledge;
    }
    const F relief=(.26f-.08f*rubble)*bankTone+(.29f+.15f*rubble)*clastTone;
    const F facetTone=rind*(1.f-.26f*coat-.19f*bloom)*lo(.29f,hi(-.38f,relief+.24f*ledge));
    basalt=basalt*(1.f+facetTone);
    const V albedo=basalt*basalt;

    // Transfer only the lost tilt variance to the unresolved lobe.
    // .0233 is the sum of the four squared flank tilts.
    const F strength=rind*(.67f+.33f*rubble);
    np=sel(strength>0.f,mineral::lean(np,np,jointRise,strength),np);
    rough=rough+.5f*sq(strength)*hi(0.f,.0233f-resolvedSlope);
    F normal=sqrtF(sat(dot(k,np)+.071f))*terminator*visibility;
    F shine=sat(dot(np,norm(k-d)));
    F specWeight=1/(1+5.372f*rough+.296f*sat(pigment));
    F glass=pow16(1-(1-shine)*specWeight)*specWeight;
    F sheen=(.223f*specular+.326f*glass+.27f*pow4(glass))*visibility*terminator;
    F bedFactor=light+.682f*(normal-diffuse);
    basalt=basalt*bedFactor;
    basalt=basalt+V(.119f,.096f,.083f)*(sheen*(.64f+.77f*glaze));
    V bounce=V(.203f,.053f,.013f)*(supply*(.127f+.58f*fresh+.27f*glaze+.46f*ventHeat));
    bounce=bounce+(main.indirect+branch.indirect)*V(.543f,.426f,.337f);
    basalt=basalt*(1-.327f*margin);
    F surface=sat(.556f+.267f*polish-.181f*crustFracture+.326f*film-.364f*voids-.161f*shoulder-.182f*clinker+.316f*crust.skin);
    V reflection=norm(mix(np,bed,.308f+.14f*sat(rough)));
    V mirror=glassReturn(frame,hit,h,n,d,reflection,main,branch,surface,rough,terminator,visibility);
    V solid=basalt*(1-.849f*exposed)+(live?V(0):bounce);
    F polished=sat(.108f+.57f*sq(surface)+.416f*film-.133f*voids+.38f*glassy-.317f*bloom);
    polished=polished*(.596f+.404f*sat(.28f+.77f*fresh+.617f*grain+.331f*glaze));
    F micro=sat(.317f+.279f*chilledFold+.37f*polish+.371f*clinker-.463f*crustFracture);
    F flakes=smooth(.137f,.017f,footprint)*sat(.776f*micro+.599f*pow4(micro))*(1.f-.62f*rind*rubble);
    polished=sat(polished+.347f*flakes);
    if(live)polished=polished*(1-.931f*coat);
    // The recessed strip sees less sky than its exposed lip.
    // Preserve both endpoints of the polished fraction.
    polished=polished*(1.f+(1.f-polished)*facetTone);
    V shortwave=(solid*solid+mirror*mirror*sq(polished))*shadeworld::watts();
    if(live){
        // The dust is an absorbing screen only for the incoming stellar
        // lighting. Local flashes and the melt below are on this side.
        F mu=dot(n,k);
        F altitude=hi(0,h*1.e-6f-spectral::Vesper::datum);
        auto m=spectral::Vesper::mixture(region);
        V beam=spectral::Vesper::sunlight(m,altitude,mu);
        V diffuse=spectral::Vesper::ambient().light(altitude,mu);
        // The same condensate transmits light to the receiver as in
        // the cloud volume. It cannot cool a self-luminous surface.
        float tau=atmosphere::fields[0].preciseFraction(frame.exposure);
        auto gas=met::sphere<true>(atmosphere::fields[0],atmosphere::basalt,tau,n,h*1.e-6f);
        V energy=beam*(.154f+.958f*gas.light)+diffuse*.781f+V(.035f,.023f,.019f);
        shortwave=shortwave*mix(V(1.f),energy,terminator);
        // Only the diffuse atmospheric part of the unpolished substrate
        // can be hidden here. Preserve glints, reflected sky and heat.
        if(any(skyClosure>0.f)){
            F gain=bedFactor*(1.f-.327f*margin)*(1.f-.849f*exposed);
            V bare=albedo*sq(hi(0.f,gain)),total=solid*solid;
            V bed(lo(bare.x,total.x),lo(bare.y,total.y),lo(bare.z,total.z));
            V hidden=bed*diffuse*(.781f*terminator*skyClosure)*shadeworld::watts();
            shortwave=shortwave-hidden;
        }
        V second=V(shadeworld::illumination(1).direction.single());
        F elev=dot(n,second);
        F day=smooth(-.04f,.031f,elev);
        if(any(day>0)){
            F shadow=smooth(.6f,.289f,elev)*day;
            F visible=1;
            if(any(shadow>0)){
                auto geom=shadeworld::query(frame,hit,horizon,1);
                visible=mix(1,geom.vis*(.43f+.57f*geom.open),shadow);
            }
            F incidence=sat(dot(np,second));
            F gleam=pow16(sat(dot(np,norm(second-d))))*specWeight;
            V warm=spectral::Vesper::sunlight(m,altitude,elev)*V(.154f,.077f,.042f);
            V response=albedo+V(.219f,.177f,.138f)*(gleam*polished);
            shortwave=shortwave+warm*response*(incidence*visible*day)*shadeworld::companion()*amberOcclusion;
        }
        shortwave=shortwave+bounce*bounce;
    }
    // A neighbouring disk lights exposed basalt through its own gas path.
    // The projected incidence is already in irradiance. Local hot material
    // contributes separately and sees no additional orbital attenuation.
    if(const auto* arc=planetbounce::Sources<3>::get()){
        const F high=hi(0.f,h*1.e-6f-spectral::Vesper::datum);
        auto pass=[&](F,V axis){
            F at=hi(0.f,dot(n,axis));
            if(live)return spectral::Vesper::sunlight(spectral::Vesper::mixture(region),high,at);
            return radiometry::solar<3>().light(high,at);
        };
        V incoming=planetbounce::irradiance(*arc,np,n,h,pass);
        shortwave=shortwave+albedo*incoming*(1.f-skyClosure)*sq(1.f-exposed);
    }
    if(frame.emitters){
        F alpha=mix(.458f,.124f,polished)+.178f*sat(rough);
        V local=beacons::illuminate(frame,-d,np,hit.t*1.e6f,footprint,albedo,alpha);
        shortwave=shortwave+local;
    }

    V output=skylight::display(shortwave)*pores.opening+luminous*(1.f-ashen);
    if(metropolis::worldLamps(3)){
        F r=mix(.458f,.124f,polished)+.178f*sat(rough);
        V extra=mineralLight::stone(d,hit.t*1.e6f,np,r,albedo)*sq(1.f-exposed);
        V lit=skylight::display(shortwave+extra)*pores.opening+luminous*(1.f-ashen);
        output=mineralLight::retain(hit.t,output,lit);
    }
    if(resolve){
        // Two nonnegative, mean-preserving supports. The high node
        // E[x^2]/E[x] and its area E[x]^2/E[x^2] integrate both input
        // moments exactly before fracture, lid and thermal activation.
        F resolved=smooth(.44f,1.844f,sensor);
        F fvar=resolved*hi(0.f,tearPower-sq(fissure))*0.98f;
        F folded=fissure*hi(0.f,.667f-fissure);
        fvar=hi(fvar,folded*resolved);
        F fhi=hi(fissure,lo(1.f,fissure+fvar/hi(.000001f,fissure)));
        F wf=sat(fissure/hi(.000001f,fhi));
        F floor=main.aperture*main.heat;
        F rv=hi(0.f,branch.second-sq(branch.aperture))*sq(branch.heat);
        F dhi=ribbon-floor;
        F branchMean=branch.aperture*branch.heat;
        F hiPower=rv/hi(.000001f,branchMean);
        F rhi=hi(ribbon,lo(1.f,ribbon+hiPower));
        // Parent or tributary can win the uncovered part of a footprint.
        // Integrate the maximum of the two bands first, then apply
        // the cooling law of the liquid lid to each exposed state.
        F parent2=hi(sq(floor),main.second*sq(main.heat));
        F branch2=hi(sq(branchMean),branch.second*sq(branch.heat));
        F valueA=lo(1.f,parent2/hi(.000001f,floor));
        F valueB=lo(1.f,branch2/hi(.000001f,branchMean));
        F pair=sat(floor/hi(.000001f,valueA))*sat(branchMean/hi(.000001f,valueB));
        F overlap=lo(valueA,valueB);
        F average=floor+branchMean-overlap*pair;
        F pairSecond=parent2+branch2-sq(overlap)*pair;
        F blend=sat(0.88f*smooth(.414f,3.8f,radius));
        // Interpolate energy and its mean before reconstructing area
        // and high state. Interpolating conditional probabilities would
        // weight disappearing hot regions independently of their power.
        F floorPower=sq(ribbon)+dhi*(rhi-ribbon);
        floor=mix(floor,0.f,blend);
        F expected=mix(ribbon,average,blend);
        F second=mix(floorPower,pairSecond,blend);
        F bridge=expected-floor;
        F highState=lo(1.f,expected+hi(0.f,second-sq(expected))/hi(.000001f,bridge));
        F wr=sat(bridge/hi(.000001f,highState-floor));
        rhi=highState;
        F back=smooth(.161f,2.07f,skinFoot);
        F living=live?(.892f+.418f*jet)*(1-.463f*coat):F(1);
        F reciprocal=11067.f/sq(core);
        auto node=[&](F f,F r){
            F holes=sat(splitBase+.824f*f);
            F tube=holes*(.313f+.794f*flow);
            F clean=sat(.019f+.437f*opening*(.348f+1.138f*shear)+.709f*tube+.618f*fault+.347f*seam+.22f*ventHeat+.364f*r);
            F fractures=smooth(.241f,.913f,.49f+(clean-.307f-.233f*plates)*spread);
            F area=sat(supply*(.236f*tube+.815f*fractures+.14f*opening+.157f*ventHeat)+.196f*third*(1-plates));
            F liquid=sat((.191f+.909f*supply)*r*(.43f+.817f*shear+.193f*grain+.162f*glaze));
            area=hi(area,liquid*sat(.79f+.216f*shear+.23f*grain));
            F move=sat(supply*(1.543f*r+.57f*tube+.274f*fractures));
            F active=smooth(.019f,.391f,r*supply)*back;
            F cracks=sat(crust.tear+.15f*active);
            F thickness=sat(crust.skin+.376f*active);
            F roof=smooth(.012f,.911f,clinker+.39f*thickness-.631f*tear-.23f*shoulder);
            F pane=sat(.381f-.753f*cracks+1.329f*thickness);
            F raw=area*(1-.492f*roof)-.037f*roof+.027f*margin;
            F gap=tear*move*.986f+cracks*move*.937f;
            F fraction=sat(sat(raw*(1.-.812f*thickness*pane)+gap)*living);
            // Temperature and aperture share the same newly opened
            // material. Propagate the Wien slope in relative amplitude.
            F temperature=86.f*(clean-fresh)+41.f*(liquid-film)+24.f*(move*cracks-stream*crust.tear);
            F slope=sat(.5f+.5f*temperature*reciprocal)*2.f-1.f;
            F value=fraction*(1+slope*(1+.43f*slope));
            return value;
        };
        // Merge central moments directly. Subtracting nearly equal raw
        // powers here loses the tails on uniformly hot moving plates.
        auto band=[&](F ribbonPower){
            F a=node(F(0),ribbonPower),b=node(fhi,ribbonPower);
            F delta=b-a;
            F scatter=wf*(1.f-wf)*sq(delta);
            return V(a+wf*delta,scatter,scatter*(1.f-2.f*wf)*delta);
        };
        V left=band(floor),right=band(rhi);
        F delta=right.x-left.x;
        F pairWeight=wr*(1.f-wr);
        F scatter=pairWeight*sq(delta);
        F correlated=mix(left.y,right.y,wr)+scatter;
        F skew=mix(left.z,right.z,wr)+delta*(scatter*(1.f-2.f*wr)+3.f*pairWeight*(right.y-left.y));
        // A two-point Gauss rule integrates the first three moments of
        // the conditional distribution, including an asymmetric hot tail.
        F m=left.x+delta*wr;
        // A rapidly flexing crack has a hot side and a cold side. At
        // low magnification their shared mean temperature remains finite.
        F moment=smooth(.189f,2.1f,radius);
        F fractureNoise=moment*sq(stream)*sat(.11f*smooth(.019f,.391f,ribbon*supply))*0.25f;
        F varianceGain=2.42f;
        F variation=correlated*varianceGain+fractureNoise;
        // Include fracture variance in the denominator of skewness
        // to keep almost uniform hot or cold plates stable.
        F adjusted=skew*varianceGain/hi(.0000001f,variation);
        F asymmetry=adjusted*1.7f;
        F additional=(fractureNoise*(.417f-m))/hi(.0000001f,variation);
        asymmetry=asymmetry+additional;
        F separation=sqrtF(hi(0.f,sq(asymmetry)+4.f*variation));
        // A resolved hole has a nonnegative cold-side amplitude. At the
        // boundary, place the other point using variance = lowGap*highGap.
        F lowerGap=lo(m,.5f*(separation-asymmetry));
        F upperGap=hi(.5f*(separation+asymmetry),variation/hi(.0000001f,m));
        upperGap=lo(hi(0.f,2.43f-m),upperGap);
        F moltenArea=sat(lowerGap/hi(.0000001f,upperGap+lowerGap));
        F low=sqrtF(sq(hi(0.f,m-lowerGap))+variance);
        F high=sqrtF(sq(m+upperGap)+variance);
        F before=sqrtF(sq(exposed)+variance);
        F rate=3.13f*sat(1-.13f*chilledFold);
        V span=(hot-cold)*rate;
        V medium=output;
        V soot=medium+span*(low-before);
        V ore=medium+span*(high-before);
        // A broad fully open channel already resolves most of its
        // bright area. Keep that central temperature and reduce the
        // weight of a second population of small vents there.
        F gap=smooth(0.51f,0.18f,exposed);
        F response=support*(1.f-0.225f*(1.f-gap));
        V contrast=(ore*ore-soot*soot)*response;
        V power=mix(soot*soot,ore*ore,moltenArea);
        V value=mix(output*output,power,response);
        V field(sqrtF(hi(value.x,0.f)),sqrtF(hi(value.y,0.f)),sqrtF(hi(value.z,0.f)));
        output=sel(support>0.f,field,output);
        ember->open=true;
        ember->rise=V(hi(0.f,contrast.x),hi(0.f,contrast.y),hi(0.f,contrast.z));
        ember->area=sel(support>0.f,moltenArea,F(0));
        ember->source=output.x;
        ember->receiver=hit.t;
    }
    return output;
}
#else
;
#endif
} // namespace igneous
