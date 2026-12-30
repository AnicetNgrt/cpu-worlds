#pragma once
// Material attached to the refracted world-space bed, in littoral.
// Pressure moves the light and line of sight. Annual thermal supply,
// inherited geology and the occupied channel determine what grows here.
#include "fronds.hpp"
struct Benthic {
    V albedo;
    F height,grass,fans,rock;
    // Stretch a pre-existing, independent stratum by a coarser bedform.
    // Undo the inherited relief warp at the camera origin, so the very
    // same physical channel is seen when crossing a lattice boundary.
    // Detector average of a cubic corner field. For a unit interval
    // corner basis the squared norm is 26/35 and derivative energy
    // is 12/5. A square pixel therefore has a quadratic attenuation
    // coefficient (12/5)/(26/35)/12. Remove the residual bands at
    // the support of the two-cell basis.
    static inline F pass(F r){
        F x=sq(r);
        return smooth(2.42f,1.08f,r)/(1.f+x*(.26923077f+.014f*x));
    }
    static inline F bedform(const Frame& f,int index,V p,F span,F warp){
        Stratum field=f.layers[index];
        F weight=pass(field.scale*span);
        if(!any(weight>0.f))return 0;
        field.salt=int32_t(uint32_t(field.salt)+0x452821e6u);
        return sample<false,true>(field,p,warp-f.layers[index-1].origin).h*weight;
    }
    static inline Benthic floor(const Frame& f,const climate::Air& basin,const Surface& s,
            V p,V n,V ray,F span,F sounding,F texture,V sand,F direct,V incident=V(0),
            const Fronds::Grain* grain=nullptr){
        const F salt=1.f-sat(s.riverWet);
        F marine=mask(smooth(.031f,.49f,sounding)*smooth(42.f,16.f,sounding),s.lake<.0001f);
        if(!any(marine>0))return {sand,0,0,0,0};
        V gradient=s.bedGradient-n*dot(n,s.bedGradient);
        F grade=len(gradient);
        F warm=smooth(.25f,.76f,basin.temperature);
        F silt=sat(.6f*basin.sediment+.18f*basin.rain+.23f*(1.f-salt)+.31f*s.sediment);
        F clear=sat(1.f-silt);
        F growing=smooth(.28f,1.37f,sounding)*smooth(19.f,5.81f,sounding*(.77f+.83f*silt));
        F light=growing*smooth(.031f,.36f,basin.temperature);
        F substrate=bedform(f,8,p,span,0);
        F bars=bedform(f,9,p,span,1.29f*substrate);
        F swale=bedform(f,10,p,span,1.76f*bars+.57f*substrate);
        // Resistant outcrops emerge under compact deposits. Mobile sand
        // divides around them, leaving dark, heavy grains in narrow
        // troughs and pale carbonate residue on clear warm banks.
        // The rock carrier in s is sampled at the *surface* pressure
        // solve. The optical bed lies down a different refracted ray.
        // Couple them only within one nearshore control volume. At depth
        // the lithic substrate follows the beds and channel below the
        // interface. Loose chips lying on that bed change its scattering,
        // but cannot replace the entire stand with an emergent outcrop.
        F contactRock=.83f*smooth(.022f,.183f,s.rock+.066f*bars);
        F exposure=smooth(.024f,.418f,sounding);
        // Preserve the real metre-scale rock site on a reef. Resolve the
        // folds of its parent on the optical path. The earlier tectonic
        // shelf has its own slope in grade, so reset the warp at the
        // first sub-km bar. Undo every origin subtraction in world space.
        const auto& layer=f.layers[10];
        F outcrop=0;
        F visible=smooth(2.12f,.261f,span);
        if(any((visible>0.f)&(exposure>0.f)&(marine>0.f))){
            F parent=0;
            for(int j=7;j<=9;j++)
                parent=sample<false,false,true>(f.layers[j],p,parent-f.layers[j-1].origin).h;
            F stone=sample<false,false,true>(layer,p,parent-f.layers[9].origin).h;
            // Small fragments only darken a patch of sand. Jointed,
            // scoured stone hosts the larger reef. Integrate the edge
            // over the ray footprint before transferring exposed area.
            F edge=.104f+.39f*span;
            outcrop=visible*ease(sat(.5f+(stone+.067f*bars-.141f)/edge));
        }
        const F shell=isles::on()||warmcoast::on()?s.coral:F(0);
        F ridge=.46f*swale+.29f*bars-.271f*substrate;
        F floorRock=.83f*outcrop+.52f*(1.f-outcrop)*smooth(.263f,.613f,ridge+.063f*texture);
        F rock=sat(mix(contactRock,floorRock,exposure)+
                   .6f*smooth(.18f,.61f,grade+.084f*substrate)+.242f*smooth(.24f,.83f,swale));
        if(any(shell>0.f))rock=rock*(1.f-.9f*shell);
        F seams=.71f*bars+.36f*swale+.124f*texture;
        F channel=smooth(.293f,.061f,absF(seams+.071f*substrate));
        F furrow=mix(.33f,channel,smooth(17.91f,4.27f,span));
        F lime=sat((.084f+.97f*warm)*clear*salt+.218f*substrate+.119f*bars);
        if(any(shell>0.f))lime=mix(lime,hi(lime,.95f+.05f*bars),shell);
        V chalk=mix(V(.62f,.516f,.322f),V(.923f,.918f,.786f),lime);
        V grains=mix(sand,chalk,sat(.376f+.66f*lime+.115f*swale));
        V ferric=mix(V(.159f,.117f,.105f),V(.515f,.318f,.205f),sat(.482f+.57f*texture+.398f*bars));
        grains=mix(grains,ferric,sat(.58f*furrow*(.31f+silt)+.173f*silt));
        if(any(shell>0.f))grains=mix(grains,chalk*(.93f+.07f*texture),.9f*shell);
        if(volcano::enabled()||(isles::on()&&isles::chart().anyCool)){grains=mix(grains,sand,.94f*volcano::blackBed);lime=lime*(1.f-.80f*volcano::blackBed);}      // no shell sand, no rusty quartz sand on a coast of lava
        V basalt=mix(V(.092f,.094f,.095f),V(.424f,.45f,.406f),sat(.42f+.66f*texture-.241f*swale));
        V floor=mix(grains,basalt,rock);
        // Meadows colonize sheltered troughs. Sample their upper leaves
        // on the refracted ray, distinct from the buried holdfasts.
        // Dormant cold beds retain an amber understory, the warm clear
        // shelves can instead support bright branching coralline fans.
        F quiet=smooth(.613f,.091f,grade)*(.61f+.39f*furrow);
        F meadow=sat((.603f+.451f*substrate-.573f*bars+.517f*swale+.24f*texture)*
                     quiet*(1.f-.731f*rock));
        // Area occupied by unresolved meadow clumps depends on the
        // spread of their sand bars, including variation in
        // the unresolved part of the footprint.
        F shoal=1.f-pass(span*f.layers[10].scale);
        F coarse=smooth(.12f,2.14f,span);
        F gap=shoal*.146f+coarse*.061f;
        F bedArea=ease(sat((meadow-.23f+gap)/(.443f+2.f*gap)))*light*(1.f-.93f*shell);
        F spurs=sat(.249f+.67f*rock+.445f*bars-.271f*swale+.241f*substrate+.148f*texture);
        F reef=light*lime*ease(sat((spurs-.27f+gap)/(.526f+2.f*gap)))*(1.f-.7f*shell);
        F stalk=(.176f+.413f*(1.f-warm))*smooth(.186f,.86f,sounding);
        F leaf=0,spoke=0;
        F resolve=smooth(2.47f,.319f,span);
        if(any((resolve>0)&((bedArea+reef)>0)&(marine>0))){
            V canopy=p-(ray-n*dot(ray,n))*(stalk/hi(.35f,-dot(ray,n)));
            F shoot=bedform(f,11,canopy,span,1.27f*swale);
            F tip=bedform(f,12,canopy,span,1.43f*shoot+.51f*swale);
            leaf=(.64f*shoot+.723f*tip)*resolve;
            spoke=resolve*(smooth(.184f,.038f,absF(shoot-.372f*tip))-.246f);
        }
        F fans=reef*sat(.79f+.51f*spoke+.27f*texture);
        F grass=(1.f-.041f*coarse)*bedArea*sat(.788f+.49f*leaf+.135f*texture)*(1.f-fans);
        V eel=mix(V(.153f,.119f,.043f),V(.059f,.202f,.101f),warm);
        V blade=mix(eel,V(.414f,.477f,.193f),sat(.214f+.643f*leaf+.195f*texture));
        V branches=mix(V(.43f,.128f,.117f),V(.863f,.618f,.368f),sat(.391f+.66f*spoke+.343f*texture));
        F ag=.29f+.27f*direct,af=.247f;
        F shade=sat(ag*grass+af*fans);
        // Foliage and its shadow occupy the same part of an aperture.
        // Include the second central moment of canopy cover in the
        // returned substrate light. For uncovered fraction 1-r, the
        // multiplier (1-ar)^2 (1-r) adds a(2+a-3ar) var(r).
        F dry=1.f-grass-fans;
        F grassSpread=.135f*coarse+.076f*shoal;
        F fanSpread=.128f*(1.f-resolve)+.081f*shoal;
        F missing=grassSpread*grass*(1.f-grass)*ag*(2.f*(1.f-shade)+ag*dry)
                 +fanSpread*fans*(1.f-fans)*af*(2.f*(1.f-shade)+af*dry);
        F contact=hi(0.f,dry*sq(1.f-shade)+missing);
        V patch=floor*floor*contact+blade*blade*grass+branches*branches*fans;
        // The fine leaf and angular fan colours have different lost
        // energies at the first optical footprint over a stand.
        F tissue=.038f*coarse+.041f*shoal;
        patch=patch+V(.087616f,.092416f,.019881f)*(grass*tissue)
                   +V(.187489f,.2401f,.063001f)*(fans*tissue);
        F mineral=.011f*(1.f-pass(span*f.layers[11].scale))*(1.f-smooth(5.1f,19.f,span));
        patch=patch+V(.74f,.85f,.49f)*mineral*(.34f+.66f*dry);
        F relief=marine*(stalk*grass+.224f*fans);
        if(any((span<.092f)&(marine>0.f)))
            Fronds::see(f,s,p,n,ray,span,sounding,marine,grass,fans,patch,relief,incident,warm,bars,swale,rock,grain);
        return {sel(marine>0,root(mix(sand*sand,patch,marine)),sand),relief,marine*grass,marine*fans,marine*rock};
    }
};
