#pragma once
// Included after Layer inside turf. The swash sorts coarse shell,
// lighter grains and dense mineral seams at different elevations.
// Use the resolved height and slope from the actual contact. Retain the
// foot of the dune as one continuous deposit when the grain is subpixel.
inline V strand(const Intersection& hit,V d,V ng,V ground,F z,F width,
                F slope,F diffuse,F terminator,F visibility,F shore,
                Layer bed,Layer patch,Layer mound,Layer frond,Layer thread,Layer speck,Inclusions chips,V behind,seedbedLight::Patch* skin=nullptr,V crest=V(0)){      // behind: the rock of the land
    const auto& s=hit.field;
    V n=hit.up,k=key();
    F exposure=smooth(-.21f,1.14f,z+.104f*bed.value+.037f*mound.value);
    F capillary=smooth(.851f,.143f,z+.073f*bed.value+.023f*patch.value+.01f*mound.value);
    if(lakeFoam())capillary=hi(capillary,mask(.92f*smooth(.34f,.16f,z+.05f*bed.value+.03f*patch.value),s.lake>0.f));      // lapping waves keep a hand-high band of every lake shore wet
    if(foamReach()){const V fall_=s.bedGradient-n*dot(n,s.bedGradient);capillary=capillary*mix(F(1),footShare(hi(0.f,z),fall_,7.f),mask(smooth(.05f,.0f,s.riverWet),s.lake<.1f));}      // the sea wets the sand from its edge, not every place that lies low
    F berm=smooth(.41f,2.38f,z-.16f*bed.value+.051f*patch.value);
    F grit=.409f*mound.value+.541f*frond.value+.748f*thread.value+.829f*speck.value;
    F sandbar=.47f*s.grain-.39f*s.sediment+.718f*bed.value+.482f*patch.value;
    // Travel of the last wash leaves a slightly curved capillary line.
    // Filter the crest and its derivative together at grazing angles.
    F a=z*23.714f+3.452f*bed.value+1.391f*patch.value;
    F f=smooth(2.713f,.581f,width*(5.68f+23.714f*slope));
    F swale=sine(a)*f;
    F fine=3.12f*a+2.473f*mound.value+.991f*frond.value;
    F g=smooth(2.06f,.46f,width*(38.76f+72.37f*slope));
    F rib=sine(fine)*g;
    F tide=.492f*swale+.223f*rib;
    F strandline=smooth(.509f,1.021f,tide+.347f*sandbar+.276f*grit);
    F seam=smooth(.346f,.838f,tide-.418f*sandbar+.336f*grit);
    F wrack=smooth(.41f,.59f,z)*smooth(1.46f,.831f,z);
    F shells=smooth(.461f,.91f,.512f*frond.value+.974f*thread.value+.69f*speck.value);
    F facets=smooth(.112f,.817f,.412f*speck.value+.833f*thread.value-.531f*frond.value);
    F basalt=smooth(.018f,.197f,s.rock+.042f*grit)+smooth(.531f,.89f,slope)*.318f;
    F revealing=smooth(.472f,.959f,slope+.432f*bed.value+.271f*patch.value);
    basalt=sat(basalt+.087f*revealing);
    F bleach=sat(.49f+.113f*sandbar+.081f*tide+.111f*grit);
    F coarse=sat(.415f+.431f*sandbar+.342f*tide-.217f*grit);
    V silica=mix(V(.475f,.318f,.208f),V(.942f,.811f,.573f),bleach);
    V heavy=mix(V(.11f,.068f,.047f),V(.517f,.39f,.313f),coarse);
    V grains=mix(silica,heavy,.18f+.13f*seam+.127f*strandline+.174f*wrack);
    const F reefSand=isles::on()||warmcoast::on()?s.coral:F(0);
    if(any(reefSand>0.f)){chips.tone=mix(chips.tone,hi(chips.tone,F(.86f)),reefSand);capillary=mix(capillary,mix(smooth(.40f,.08f,z+.06f*bed.value+.03f*patch.value),s.seaWet,s.washed),reefSand);}
    if(any(reefSand>0.f)){
        const auto& chalk=earth::ROCK[earth::CHALK].sand;const F rose=smooth(-.35f,.75f,bed.value+.5f*patch.value);
        const V white=mix(V(sqrtF(F(chalk[0])),sqrtF(F(chalk[1])),sqrtF(F(chalk[2]))),landsheet::beachSand(behind,newland::shelter.lands.empty()?F(0.f):newland::iced(n),s.surveyed),s.washed);
        const V reef=white*mix(V(1.06f),V(1.07f,.955f,.955f),.28f*rose)*(.965f+.025f*bleach);grains=mix(grains,reef,.97f*reefSand);basalt=basalt*(1.f-.95f*reefSand);}
    grains=mix(grains,V(.968f,.928f,.791f),shells*(.477f+.41f*wrack)*(1.f-.85f*reefSand));
    V rock=mix(V(.074f,.068f,.081f),V(.429f,.483f,.497f),
               sat(.417f+.317f*patch.value+.491f*grit+.137f*sine(a*1.14f)*f));
    rock=mix(rock,V(.516f,.328f,.199f),.472f*exposure*bleach);
    F joint=.67f*patch.value+.379f*mound.value+.141f*frond.value;
    F seamWidth=smooth(.121f,.013f,width);
    F fracture=seamWidth/(1.f+sq((joint-.113f)*26.f));
    F rim=seamWidth/(1.f+sq((joint-.164f)*31.f));
    F oyster=smooth(-.071f,.121f,z+.093f*patch.value)*smooth(.531f,.276f,z+.12f*mound.value);
    rock=mix(rock,V(.727f,.649f,.516f),.31f*oyster*shells+.214f*rim);
    rock=rock*(1.f-.42f*fracture);
    // The pore coating removes diffuse return once. Reserve only the
    // mineral fraction of the broad tint beneath that shared interface.
    V stain=littoral::energySea()?V(.764f,.811f,.863f):V(.582f,.654f,.733f);
    stain=mix(stain,V(.72f,.695f,.66f),reefSand);      // wet coral sand: darker and a little warmer, as earth::wetted
    grains=grains*mix(V(1),stain,capillary);
    if(!newland::shelter.lands.empty()){const F iced=newland::iced(n);if(any(iced>0.f)){grains=newland::granitic(grains,iced*(1.f-reefSand*s.washed));rock=newland::granitic(rock,.6f*iced);}}
    if((volcano::enabled()||(isles::on()&&isles::chart().anyCool))&&any(volcano::blackSand>0.f)){
        // Sand ground from lava: black glass with a few olive and shell grains, paler where the wash sorts it.
        const V dark=mix(V(.108f,.107f,.116f),V(.232f,.226f,.222f),bleach);
        grains=mix(grains,mix(dark*mix(V(1),stain,capillary),V(.62f,.60f,.52f),.10f*shells),volcano::blackSand);
        rock=mix(rock,rock*V(.42f,.44f,.50f),volcano::blackSand);
    }
    V albedo=mix(grains,rock,basalt);
    V down=s.bedGradient-n*dot(n,s.bedGradient);
    V axis=down*(1.f/sqrtF(.0031f+dot(down,down)));
    F profile=(.032f*sine(a+1.570796327f)*f+.023f*sine(fine+1.570796327f)*g)*(1-.77f*basalt);
    // A swash sorts denser grains into ribs across the local slope.
    // Reconstruct successive irregular strandlines from the same
    // resolved bed and sediment potentials as the large deposits.
    // Integrate each contour over its actual projected width: a long
    // grazing footprint can still resolve ribs oriented along the ray.
    F warp=1.38f*bed.value+.483f*patch.value+.122f*mound.value;
    F level=17.64f*z+warp+.319f*s.grain-.271f*s.sediment;
    V contour=down*17.64f+bed.gradient*(1.38f/1.85f)+
              patch.gradient*(.483f/.432f)+mound.gradient*(.122f/.098f);
    contour=contour-n*dot(n,contour);
    F view=hi(.163f,-dot(d,ng));
    F minor=width/(.593f+.407f/sqrtF(view));
    F period=minor*sqrtF(dot(contour,contour)+sq(dot(d,contour)/view));
    F carried=(1.f-.71f*basalt)*sat(.72f+.47f*sandbar+.21f*patch.value);
    F resolve=smooth(.671f,.137f,period);
    F doubled=smooth(.336f,.083f,period);
    F phase=(level-floorF(level))*6.283185307f;
    F first=sine(phase);
    F second=sine(2.f*phase+.86f);
    F dark=carried*(resolve*first+.43f*doubled*second);
    V vein=V(.086f,.072f,.051f)*(dark*(1.f-.85f*reefSand));
    albedo=albedo*(V(1)-vein);
    F angle=resolve*sine(phase+1.570796327f)+
            .63f*doubled*sine(2.f*phase+2.430796326f);
    V ridges=contour*(carried*angle*.017f);

    // Flow through the top layer concentrates the densest sand along
    // short mineral seams. A widening footprint resolves the host
    // deposit after the fine boundaries and shell grit have integrated.
    F concentration=.761f*mound.value+.643f*patch.value-.419f*bed.value+.257f*frond.value;
    V driftAxis=mound.gradient*(.761f/.098f)+patch.gradient*(.643f/.432f)-
                bed.gradient*(.419f/1.85f)+frond.gradient*(.257f/.021f);
    driftAxis=driftAxis-n*dot(n,driftAxis);
    F spread=minor*sqrtF(dot(driftAxis,driftAxis)+sq(dot(driftAxis,d)/view));
    F deposit=smooth(.178f,.037f,width)*(.414f+.586f*carried);
    F band=sqrtF(.0036f+sq(spread)*.144f);
    F seamMass=deposit*.06f/band;
    F pocket=seamMass*bell((concentration-.061f)/band);
    F washout=seamMass*bell((concentration+.053f)/band);
    F salt=smooth(.127f,.031f,width)*sat(.34f+.43f*shells+.37f*grit-.26f*coarse);
    F worn=smooth(.114f,.562f,.84f*mound.value+.29f*patch.value+.56f*frond.value);
    F coarseGrain=smooth(.077f,.018f,width)*(.139f*mound.value+.117f*frond.value);
    V inclusion=V(.108f,.091f,.074f)*pocket+V(.071f,.058f,.049f)*washout;
    inclusion=inclusion*(1.f-.8f*reefSand);
    albedo=mix(albedo,V(.957f,.904f,.804f),salt*worn*.153f*(1.f-.7f*reefSand));
    albedo=albedo*(V(1)*(1.f+coarseGrain*(1.f-.75f*reefSand))-inclusion);
    // Sharp chips are carried within the same mineral cells as upland
    // quartz. The swash rounds and coats them at the foot of the beach.
    chips.quartz=chips.quartz*(1.f-.85f*reefSand*s.washed);      // waves have rounded them
    V shard=mix(V(.178f,.132f,.109f),V(.947f,.891f,.752f),chips.tone);
    albedo=mix(albedo,shard,sat(chips.quartz)*(.81f+.19f*exposure));
    shells=sat(shells+.84f*chips.quartz);
    if(any(reefSand>0.f)){
        // The last high water leaves a broken line of dry weed, and above and below it bits of shell and pink coral.
        // Three lines: the last tide, still damp; the spring tide with most of the weed; a faint one of an older storm. A line finer than the pixel keeps its share.
        const F wave=slope*(1.1f*bed.value+.5f*patch.value),clumps=smooth(-.30f,.30f,.55f*patch.value+.45f*mound.value+.30f*frond.value+.25f*bed.value),flat=smooth(.004f,.014f,slope);F mark=0.f;
        for(const auto& tide:{std::array<float,3>{.46f,.22f,.45f},{1.02f,.38f,1.f},{1.95f,.50f,.35f}}){
            const F own=.004f+slope*tide[1],lie=own+slope*width;mark=mark+tide[2]*bell((z-tide[0]-wave)/lie)*(own/lie);}
        mark=sat(mark);
        albedo=mix(albedo,mix(V(.30f,.22f,.14f),V(.46f,.38f,.22f),smooth(-.3f,.3f,frond.value))*(1.f+.22f*thread.value),.86f*mark*clumps*reefSand*flat);
        const F bits=smooth(.40f,.62f,.58f*thread.value+.50f*speck.value+.32f*mark)*smooth(.021f,.006f,width)*reefSand;
        albedo=mix(albedo,mix(V(.93f,.90f,.86f),mix(V(.90f,.62f,.56f),V(.88f,.82f,.70f),s.washed),smooth(-.3f,.3f,frond.value)),.7f*bits);
    }
    ridges=ridges+driftAxis*(deposit*.014f*(pocket-washout));
    V grainslope=frond.gradient*.047f+thread.gradient*.134f+speck.gradient*.205f;
    V facetslope=patch.gradient*.081f+mound.gradient*.118f;
    // Retain the resolved texture of soft sand at intermediate ranges.
    // The local bed fixes the orientation of its lateral streaks.
    V wind=bed.gradient*.063f+patch.gradient*.082f;
    wind=wind-axis*(dot(axis,wind)*.446f);
    F drift=(.736f+.486f*exposure)*(1.f-.83f*basalt);
    V relief=wind*drift+ridges+grainslope*(.61f+.33f*exposure+.57f*basalt)+
             facetslope*(.197f+2.251f*basalt)+axis*profile;
    if(any(reefSand>0.f)){       // fine dry sand: soft hollows and the small ripples of the wind, no crust
        relief=relief*(1.f-.86f*reefSand)+crest*(reefSand*smooth(.45f,1.05f,z));
    }
    V normal=norm(ng-relief+n*dot(relief,n));
    F sun=dot(normal,k);
    F incidence=sqrtF(sat(sun+.053f))*terminator*visibility;
    F spec=pow16(sat(dot(normal,norm(k-d))));
    F bounce=.61f+.39f*sat(.896f+.94f*dot(ng,k));
    F lag=.066f*bed.value-.087f*patch.value+.097f*mound.value;
    F grainAO=sat(.906f+.087f*grit-.079f*seam-.063f*strandline-.053f*basalt+lag*drift);
    if(any(reefSand>0.f))grainAO=mix(grainAO,F(.975f),.8f*reefSand);
    V sky=V(.248f,.349f,.431f)*(bounce*terminator);
    V light=sky+V(.049f,.052f,.055f)+V(1.137f,1.043f,.896f)*(.846f*incidence+.329f*diffuse);
    V color=albedo*(light*grainAO)+V(.023f,.037f,.053f)*(terminator*bounce);
    F glints=spec*spec*(.032f+.294f*facets+.273f*shells+.137f*basalt+.14f*capillary);
    color=color+V(.981f,.918f,.771f)*(glints*visibility*terminator);
    F weight=shore*(.978f-.186f*berm);
    if(skin){
        // Capillary staining sorts the pigment, while shell facets,
        // exposed basalt and swash relief determine the BSDF.
        skin->albedo=albedo*grainAO;
        skin->normal=normal;
        skin->coverage=sat(weight);
        skin->herb=0.f;
        skin->polish=sat(.032f+.294f*facets+.273f*shells+.137f*basalt+.14f*capillary);
    }
    return sel(weight>0,mix(ground,color,weight),ground);
}
