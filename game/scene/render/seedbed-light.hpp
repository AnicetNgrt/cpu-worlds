// The continuous bed and the finite objects rooted in it see the same
// incident field. Optical power is accumulated after filtering the
// physical substrate, before the eye path and any foreground layer.
namespace seedbedLight {
#include "strand-film.hpp"
#include "earth-interface.hpp"
// Intrinsic tissue is stable on a bed contact. Its projected
// opening, source rays and illumination are camera and time dependent.
struct Shoots { V tint; F water,cover; };
struct Patch {
    V albedo=V(0),normal=V(0);
    F exposed=0;
    V mineral=V(0);
    // Area-weighted relative reflectance of the textured substrate.
    // Shoreline sand has its own absolute spectrum in albedo.
    V transfer=V(0);
    F unresolved=0;
    F carpet=0;
    F coverage=0,herb=0,polish=0;
    F powder=0,pitch=0,sand=0;
    F slab=0;
    F rind=0; // dry, exposed canyon rock through the weathered surface
    // Something lies over a part of the bed: `keep` of it still shows. The light of the textured part goes with its area, or the rest of the ground counts twice.
    void thin(F keep){coverage=coverage*keep;transfer=transfer*keep;carpet=carpet*keep;herb=herb*keep;polish=polish*keep;unresolved=unresolved*keep;}
};
// A bed in a place has its own lamps, sky aperture and nearby walls.
// Pass its linear powers back before publishing a natural ground hit.
struct BedPower {V total,rho,normal,primary,companion,diffuse;F rough;};
// Set by terrain.hpp for the next packet of open country with PERI_GROUND_UNITS: share 1 where a pixel shows single stones. receive() uses it up.
inline thread_local bool nearGround=false;
inline thread_local F nearShare;
inline V receive(const Frame& f,const Intersection& hit,V d,V ng,V prior,
                 V albedo,F mask,const Patch& skin,const alpine::Fragment& detail,F grain,F grit,F lamina,
                 F outcrop,F variance,F wet,F sunVisible,F amberVisible,
                 F opening,F bounce,F height,F optical,F ocular,F aperture,bladeSense::Optics cone,V leavesRGB,foliage::Field& field,
                 const crownPopulation::Profile& profile,littoral::Surroundings district,F shore,F growth=0,BedPower* bed=nullptr,const Shoots* shoots=nullptr){
    const bool stones=nearGround;nearGround=false;
    auto& state=foliage::flux;
    F rock=sat(.29f*hit.field.rock+.761f*outcrop);
    F c=skin.coverage;
    F mass=sat(growth);
    F felt=skin.carpet*c;
    F plant=hi(mix(mass,skin.herb,.63f*c),felt);
    plant=plant*(1.f-skin.exposed);
    F stone=mix(rock*(1.f-.61f*plant),F(1.f),skin.exposed);
    F fissure=sat(.54f+.44f*hit.field.fine+.34f*grain+.44f*lamina);
    // Graded mineral colour belongs to exposed surfaces. The same
    // rooted layer visible in the distant spectrum breaks its contrast.
    F contrast=(.73f+.22f*stone-.41f*plant)*(1.f-.813f*felt);
    F change=.984f+contrast*(.208f*(grit-.5f)+.134f*(fissure-.54f)+.182f*lamina+.081f*grain);
    V base=albedo*(change*(1.f-.26f*wet));
    V pigment=base*detail.gain;
    V rho=foliage::saturate(pigment);rho=rho*rho;
    if(any(c>0.f)){
        V contact=base*base*(V(1.f-c,1.f-c,1.f-c)+skin.transfer)+skin.albedo*skin.albedo*c;
        V composite=foliage::saturate(contact*detail.gain*detail.gain);
        rho=sel(c>0.f,composite,rho);
    }
    // Stone and living material meet before illumination. Both then
    // inherit both stars, the sky, horizon, wetness and shadow terms.
    if(any(skin.exposed>0.f)){
        const V joint=mix(rho,skin.mineral,skin.exposed);
        rho=sel(skin.exposed>0.f,sel(skin.exposed<1.f,joint,skin.mineral),rho);
    }
    V view=-d;
    // Organic fill bridges small hollows. Reorient only the portion
    // covered by it, retaining the drainage slope and the true horizon.
    V grade=hit.field.bedGradient;
    V support=hit.up*(1.f+dot(hit.up,grade))-grade;
    V target=norm(support);
    // The soil bridges its own hollows, without levelling a resolved
    // stone back to the drainage plane. Its fissures already follow ng.
    F clear=smooth(.009f,.237f,dot(target,view))*(1.f-skin.slab);
    const V grainSlope=detail.slope*(1.f-.70f*skin.slab);
    F share=clear*felt*(.913f-.229f*stone);
    V axisN=sel(share>0.f,norm(mix(ng,target,share)),ng);
    // At full coverage the near facet is the whole response. Avoid
    // evaluating a second normal whose contribution would be zero.
    const bool full=stones&&all((nearShare>0x1.fffffep-1f)&(skin.slab>0.f));
    V n=full?V(0):facet(axisN,view,skin.normal+(axisN-ng),grainSlope,c,stone,plant);
    if(stones&&any(nearShare>0.f)){
        // The small waves are the same in every country. The stones and cracks of this rock take their place.
        V base=norm(mix(axisN,target,(.70f*clear)*nearShare));
        V t=grainSlope*(1.f-.45f*plant)+(skin.normal-ng)*(c*.40f);
        t=t-base*dot(t,base);t=t*(1.f/sqrtF(1.f+dot(t,t)*(1.f/2.9f)));
        F lit=hi(.005f,dot(view,base)),drop=hi(0.f,-dot(view,t));
        V face=base+t*(lit/sqrtF(sq(lit)+sq(drop)));
        const V own=norm(face+view*hi(0.f,.001f-dot(face,view)));
        if(full)n=own;
        else{
            const V joined=norm(mix(n,own,nearShare));
            const auto covered=(nearShare>0x1.fffffep-1f)&(skin.slab>0.f);
            n=sel(covered,own,sel(nearShare>0.f,joined,n));
        }
    }
    // Air and grains meet at a rough ice interface. At the scale of
    // individual sunlit ridges the packed snow is an assembly of faces.
    // In a larger footprint their variance remains in the same lobe.
    F crust=0.f;
    F powder=skin.powder*(1.f-skin.exposed)*(1.f-c*skin.herb);
    if(any(powder>0.f)){
        F pitch=skin.pitch;
        F resolve=smooth(.024f,.004f,pitch);
        if(any((resolve>0.f)&(powder>0.f))){
            // An unwarped parent phase removes the parent displacement
            // stored at the current chart origin. Use only material axes.
            auto wall=alpine::detail(f,14,hit.dp,F(0.f),pitch*(1.f/.021f));
            F clump=wall.height;
            V grain=wall.gradient*.014f+wall.flake*.012f;
            F fine=smooth(.0051f,.0009f,pitch);
            if(any((fine>0.f)&(powder>0.f))){
                auto pack=alpine::detail(f,15,hit.dp,.38f*clump,pitch*(1.f/.0046f));
                grain=grain+(pack.flake*.047f+pack.gradient*.033f)*fine;
                clump=clump+pack.height*(.62f*fine);
            }
            F lift=sat(.56f+.64f*clump);
            crust=resolve*(lift-.5f);
            V tangent=grain-n*dot(n,grain);
            F shade=hi(0.f,-dot(tangent,view));
            F rim=hi(.005f,dot(view,n));
            F size=powder*resolve*(.64f+.89f*lift);
            V face=n+tangent*(size*rim/sqrtF(sq(rim)+sq(size*shade)));
            n=sel(powder*resolve>0.f,norm(face),n);
        }
    }
    F grazing=sat(dot(n,view));
    F horizon=sat(opening+.156f*bounce);
    F pore=mix(fissure,F(.54f),felt);
    F soil=sat(.826f+.316f*pore-.07f*rock-.289f*detail.cavity);
    soil=soil*(1.f-hit.field.crack);
    V zenith;
    V openSky=field.groundSky(n,d*(hit.t*1.e6f),optical,leavesRGB,zenith);
    // The blocked part of the upper hemisphere sees slopes, not a
    // black void. Include their diffuse sunward return, and light
    // exchanged between the two sides of a concavity. Use the same
    // aperture for both stars. No world-space light survives a
    // sealed or unlit cavity, and no energy is added to a flat plain.
    const F enclosure=1.f-sat(opening);
    const F facing=sat(bounce);
    const V surroundings=foliage::positive(field.down);
    const V primary=field.primary?field.keyLight:V(0);
    const V secondaryWall=field.warm?field.red:V(0);
    const V incidentWall=foliage::positive(primary*sat(dot(hit.up,field.sun))
        +secondaryWall*sat(dot(hit.up,field.amber))+field.up);
    const V stoneReturn=(surroundings*.64f+incidentWall*rho*.36f);
    const F toward=sat(.5f+.5f*dot(n,hit.up));
    const F exchangeArea=1.07f*facing+.66f*enclosure*sat(opening);
    const V slopeReturn=stoneReturn*(V(1)+rho*(.57f*enclosure))*(exchangeArea*(1.13f-.43f*toward));
    // Use the measured local sky and ground radiance for interreflection.
    // Rays blocked toward either star imply another side to the valley
    // or street. Only its lit face supplies the horizontal bounce. The
    // sign of the incidence is independent for the two stars.
    const F sunCos=sat(dot(hit.up,field.sun)),redCos=sat(dot(hit.up,field.amber));
    const F keyShade=sunCos*(1.f-sat(sunVisible));
    const F redShade=redCos*(1.f-sat(amberVisible));
    const V occluded=primary*keyShade+secondaryWall*redShade;
    const V neighbour=surroundings*.54f+rho*incidentWall*.46f;
    const F wallAngle=sat(facing+.82f*enclosure+.54f*(1.f-toward));
    // Slopes in the sun fill only the part of the view that slopes hide. The open sky is counted on its own.
    const F lateral=enclosure*(.41f+.38f*wallAngle);
    // Neighbouring illuminated patches include pale stone and foliage.
    // The local horizon weights the portion facing the receiver.
    const V soilLight=foliage::positive(field.rim+field.down*.54f);
    const V seenSlope=foliage::positive(occluded)*rho;
    const V spill=seenSlope*(lateral*1.12f)
        +soilLight*(sat(keyShade+redShade)*lateral*.76f);
    const V slopeLight=neighbour*(wallAngle*sat(opening)*.79f);
    // The local environment supplies this light even when a trunk
    // removes the direct beam later. Keep it out of the sky mask.
    const V scattered=slopeReturn+spill+slopeLight;
    // The horizon term represents the fraction of directions
    // reaching atmosphere. Its complement sees the surrounding slope.
    // Include the oblique sky and land irradiance of that slope.
    const V lateralHorizon=foliage::positive(field.rim)*rho;
    const V skyWindow=mix(field.down+lateralHorizon*(.84f*horizon),openSky,horizon);
    V sky=(skyWindow+scattered)*soil;
    variance=variance+skin.unresolved;
    Earth layer(stone,plant,wet,sat(c*skin.polish),variance);
    if(any(skin.rind>0.f)){
        // Keep the dry wall's broader return in both directional integrals.
        // Preserve the area times the squared GGX slope parameter so even an off-axis
        // microfacet cannot gain a brighter glint from the wider lobe.
        const F before=layer.rough;
        layer.rough=mix(before,hi(before,F(.765f)),skin.rind);
        layer.area=sel(skin.rind>0.f,layer.area*(before/layer.rough),layer.area);
        layer.alpha=sqrtF(layer.rough);
    }
    if(any(powder>0.f)){
        // Keep the hemispherical and direct integrals together. This
        // changes neither the snow colour nor the area of its cover.
        auto frozen=powder>0.f;
        F area=.64f+.31f*crust;
        F rough=.204f-.243f*crust+.164f*lo(variance,F(.39f));
        layer.area=sel(frozen,mix(layer.area,area,powder),layer.area);
        layer.f0=sel(frozen,mix(layer.f0,F(.0185f),powder),layer.f0);
        layer.rough=sel(frozen,mix(layer.rough,rough,powder),layer.rough);
        layer.alpha=sel(frozen,sqrtF(layer.rough),layer.alpha);
    }
    // A ray between loose grains can meet a second grain before it
    // escapes. Use the same Smith visibility as the rough interface.
    // The extra encounter transmits rho per colour. Divide each leg
    // by its cosine-weighted mean to preserve white-sky reflectance.
    const F loose=skin.sand*(1.f-skin.exposed)*(1.f-c*skin.herb);
    const bool grains=any(loose>0.f);
    auto escape=[&](F z){return 2.f*z/(z+sqrtF(layer.rough+(1.f-layer.rough)*sq(z)));};
    V skyRho=rho,exchange(0.f);
    F meanEscape(0.f);
    if(grains){
        // Three Gauss-Jacobi nodes for 2 z dz on the hemisphere.
        meanEscape=.13965396f*escape(F(.21234054f))+.45848221f*escape(F(.59053314f))+
                   .40186383f*escape(F(.91141204f));
        V gap=V(1.f)-rho,mean=rho+gap*meanEscape;
        V loss=gap*V(1.f/mean.x,1.f/mean.y,1.f/mean.z);
        V slope=rho*loss*loose;
        skyRho=rho+slope*(escape(grazing)-meanEscape);
        exchange=slope*(V(1.f)+loss*(escape(grazing)-meanEscape));
    }
    V energy=skyRho*sky;
    F fraction=layer.integrated(grazing);
    F diffuse=(1.f-fraction)/(1.f-layer.average());
    V reflected=d-n*(2.f*dot(n,d));
    F spread=.19f+.584f*layer.alpha;
    F axis=ease(sat(.5f+.5f*dot(reflected,field.normal)/spread));
    axis=mix(axis,sat(.5f+.5f*dot(n,field.normal)),layer.rough);
    V indirect=mix(field.down,zenith,axis);
    energy=energy*(1.f-fraction)+indirect*(fraction*horizon);
    auto star=[&](V direction,V light,F visible){
        F mu=dot(n,direction);
        F width=lo(.52f,1.5f*variance+.035f*c*skin.herb);
        F slope=sqrtF(width*sat(1.f-sq(mu)));
        F cos=(4.f*sat(mu)+sat(mu+slope)+sat(mu-slope))*(1.f/6.f);
        F sheen=layer.stellar(n,view,direction,sat(mu),grazing);
        F transmission=diffuse*(1.f-layer.integrated(sat(mu)));
        V grainsRho=skyRho;
        if(grains)grainsRho=skyRho+exchange*(escape(sat(mu))-meanEscape);
        V response=grainsRho*(cos*soil*transmission)+V(1)*sheen;
        return response*(light*visible);
    };
    V main=field.primary?star(field.sun,field.keyLight,sunVisible):V(0);
    V secondary=field.warm?star(field.amber,field.red,amberVisible):V(0);
    energy=energy+main+secondary;
    if(bed){
        V skyReturn=foliage::positive(skyWindow-field.down)*soil*skyRho*(1.f-fraction);
        *bed={energy,rho,n,main,secondary,skyReturn,layer.alpha};
        return energy;
    }
    if(metropolis::pelagosLamps()){
        const metropolis::LampWanted lampsFor_(mask>0.f,1);metropolis::PlantsAsk plants(1);energy=energy+metropolis::lampFront(d*(hit.t*1.e6f),n,view,layer.alpha)*rho;
    }
    if(littoral::energySea()){
        auto wetting=Rind::sample(f,hit,ng,grain,mask*shore,rock,c*skin.herb,district.front);
        wetting.receive(f,hit,field,d,ng,n,horizon,variance,sunVisible,amberVisible,energy,main,secondary,district);
    }
    V returned=energy;
    field.wet=wet;
    F ground=1.f,whiteMask=1.f,amberMask=1.f;
    F skyShare=1.f;
    if(shoots&&any(shoots->cover>0.f)){
        const auto& survey=bladeMeasure::directions();
        const F viewGap=survey.opening(sat(dot(target,view)),shoots->water);
        const F skyGap=survey.sky(shoots->water);
        const F dist=hit.t*1.e6f*std::min(1.f,f.projection*(1080.f/(.55f*2.52f)));
        const F unresolved=bladeMeasure::RunnerTurn::unresolved(dist);
        const F area=shoots->cover*unresolved;
        // The substrate already includes the vertical aperture. Count
        // only the rays intercepted between this and the actual view.
        const F top=survey.vertical(shoots->water);
        const F through=1.f/hi(.00001f,top);
        const F fill=area*sat((top-viewGap)*through);
        if(any(fill>0.f)){
            const F open=1.f-fill*sat((top-skyGap)*through);
            auto clearRay=[&](V ray){return 1.f-fill*sat((top-survey.opening(dot(target,ray),shoots->water))*through);};
            const F day=field.primary?clearRay(field.sun):F(1.f);
            const F red=field.warm?clearRay(field.amber):F(1.f);
            const V diffuseSky=foliage::positive(skyWindow-field.down)*soil*skyRho*(1.f-fraction);
            const V bottom=foliage::positive(energy-main-secondary-diffuseSky*(1.f-open));
            V local(0.f);
            const bool lamps=metropolis::worldLamps(0);
            const metropolis::LampWanted lampsFor_(fill>0.f,10);
            field.shade<4,true>(shoots->tint,V(0),view,d*(hit.t*1.e6f),F(1.f),.128f,F(1.f),F(0.f),&field,F(0.f),lamps?&local:nullptr);
            const auto& scatter=field.sample;
            main=mix(main*day,scatter.main*sunVisible,fill);
            secondary=mix(secondary*red,scatter.second*amberVisible,fill);
            returned=energy=mix(bottom,scatter.sky*horizon+local,fill)+main+secondary;
            skyShare=(1.f-fill)*open;
        }
    }
    if(any((aperture>0.f)&((optical>0.f)|(ocular>0.f)))){
        // The measured top aperture fixes the vertical transmission.
        // Clusters leave more clear paths than a Poisson woodland of
        // equal mean depth. A gamma-distributed optical depth with shape
        // N gives T(s) = T(1) / (1 + (1 - T(1)^(1/N)) (s-1))^N.
        // The same projected section s applies to both lights and the eye.
        F extra=(profile.fill-1.f)*optical;
        F top=sat((optical+extra)/(1.f+extra));
        F gap=1.f-top;
        F layer=1.f-sqrtF(sqrtF(sqrtF(gap)));
        // The root map measures horizontal crown area. Project the
        // same grade as StandOptics::Sweep onto all three rays at every
        // distance: a wood on a hill has the light and shade of the hill.
        // Keep tree axes and leaf moments relative to local gravity.
        V slope=state.projectedGrade;
        auto sectionArea=[&](F section){
            F path=1.f+layer*(section-1.f);
            return 1.f-gap/sq(sq(sq(path)));
        };
        auto adjusted=[&](V direction,F cosine,F limit,V& reach,F* direct=nullptr){
            F mu=hi(limit,cosine);
            F section=sqrtF(1.f+sq(profile.aspect)*(1.f/sq(mu)-1.f));
            // The plane through the crown centres is H + grade.x.
            // Bound the change where terrain grazes the ray.
            F rise=dot(direction,slope);
            F z=hi(limit,cosine-rise/(1.f+absF(rise)/hi(.23f,cosine)));
            F scale=z/mu;
            reach=direction*(1.f/z);
            F area=sat(sectionArea(section/scale));
            if(direct){
                // Intercepted beam per horizontal area is proportional
                // to z times covered fraction. Use its ratio to the
                // flat stand, where branch exposure is measured.
                F reference=sectionArea(section);
                // The sparse and opaque limits bound the ratio when
                // a tiny gap difference loses precision in float.
                F value=1.f+(scale*area-reference)/hi(.00001f,reference);
                *direct=lo(hi(1.f,scale),hi(lo(1.f,scale),value));
            }
            return area;
        };
        // At long range the crown and fractional gaps must be
        // integrated in linear power. Include the same foreshortening
        // and horizon openings as the measured individual-tree layer.
        F gradient=sat(dot(view,field.normal));
        V fp;
        F leaves=adjusted(view,gradient,.21f,fp);
        // A projected tree is composed on top later. Solve for the
        // conditional coverage behind it so its transparency cannot
        // brighten the stand during the overlap.
        leaves=sel(ocular>-.5f,ocular,leaves);
        F coverage=foliage::behind(leaves,aperture);
        F k=dot(field.normal,field.sun),s=dot(field.normal,field.amber);
        F mu=hi(.21f,gradient);
        F beam=1.f,red=1.f;
        auto shadow=[&](V direction,F sun,F& scale){
            V ray;
            F alpha=adjusted(direction,sun,.13f,ray,&scale);
            // The camera already looks through a gap. Project both
            // directions onto the tangent plane at the crown centre.
            // Only the part of the solar footprint outside the gap
            // can shadow the visible ground. The circular overlap is
            // evaluated at half the separation in effective radii.
            F z=hi(.13f,sun);
            V delta=fp-ray;
            F ellipse=1.f+.5f*sq(profile.aspect)*(1.f/sq(z)+1.f/sq(mu)-2.f);
            F x=sat(.5f*profile.height*sqrtF(dot(delta,delta)/ellipse));
            F overlap=(1.f-x)*sqrtF(1.f-x)*(1.f+.219f*x);
            F intersection=overlap*lo(leaves,alpha);
            F shaded=(alpha-intersection)/hi(.00001f,1.f-intersection);
            return shaded*aperture*(.747f*ease(sat((sun+.012f)*16.f)));
        };
        ground=1.f-coverage;
        if(field.primary)whiteMask=1.f-shadow(field.sun,k,beam);
        if(field.warm)amberMask=1.f-shadow(field.amber,s,red);
        V gaps=foliage::positive(energy-main*(1.f-whiteMask)-secondary*(1.f-amberMask));
        V pigment=foliage::saturate(leavesRGB);
        V local(0);
        const bool shared=metropolis::worldLamps(0);
        V axis=field.normal*cone.pole;
        const metropolis::LampWanted lampsFor_((mask>0.f)&(coverage>0.f),2);field.shade<4>(pigment,axis,view,d*(hit.t*1.e6f),cone.open,.49f,
                       lo(1.f,cone.open*cone.direct(k)*beam),F(0),&field,F(0),shared?&local:nullptr);
        if(field.warm)field.sample.second=field.sample.second*lo(cone.direct(s)*red,1.f/hi(.00001f,cone.open));
        auto& spray=field.sample;
        V canopy=spray.sky*horizon+spray.main*sunVisible+spray.second*amberVisible;
        // The visible gap already contains the substrate's energy.
        // Apply the crown term once, outside terrain and stellar masks.
        if(shared)canopy=canopy+local;
        returned=mix(gaps,canopy,coverage);
    }
    state.soil=mask;state.soilDepth=hit.t;
    if(foliage::landEnabled()){
        state.standGap=sat(optical);
        state.groundBounce=leavesRGB*leavesRGB*(field.down*.5f+field.up*.125f+
            field.keyLight*(.082f*sat(dot(field.normal,field.sun)))+
            field.red*(.082f*sat(dot(field.normal,field.amber))));
    }
    // Record a fraction of local reflected power, rather than a fixed
    // energy to subtract from a later and possibly darker footprint.
    // The projected foot of a boulder can already cover the receiver.
    V combined=mix(prior*prior,returned,mask);
    V inv(1.f/hi(.0000001f,combined.x),1.f/hi(.0000001f,combined.y),1.f/hi(.0000001f,combined.z));
    inv=inv*(mask*ground);
    state.soilKey=foliage::saturate(main*inv*whiteMask);
    state.soilWarm=foliage::saturate(secondary*inv*amberMask);
    // Replace the occluded sky with the measured lower-hemisphere
    // return. A neighbouring rock cannot darken pre-existing closure
    // or the directional specular term through this diffuse path.
    state.soilSky=foliage::saturate((skyWindow-field.down)*soil*skyRho*(inv*(skyShare*(1.f-fraction))));
    return sel(mask>0.f,foliage::display(combined),prior);
}
}
