#pragma once
#include "habitat-grain.hpp"
#include "habitat-courses.hpp"
namespace peri::metropolis::skins {
inline int optics(){
    static const int value=[](){
        auto* p=std::getenv("PERI_HABITAT_WEAR");return p?std::atoi(p):7;
    }();
    return value;
}
// A panel has one address, one recessed joint and one weather history.
// Multiple uncorrelated grids on the same moulding would give it a false
// scale. Tagged pressure cases, track inlays and grates keep their own cuts.
struct Works:Layer {
    using Layer::Layer;
    F runoff=0,wear=0,bed=0;
    F sheet=0,lot=0,fold=0;
    __attribute__((noinline)) void course(const Chart& c,F kind,F seed,F height,Selection active,int world){
        // Factory pressure shields stay aligned to the inhabited storey
        // on the Moon. Their substrate can be sintered local aggregate.
        if(world==2)kind=F(iron);
        auto is=[&](int mat){return absF(kind-float(mat))<.5f;};
        auto clay=is(brick),ceramic=is(tiles),cast=is(limestone),rock=is(basalt);
        auto block=cast|rock,slab=block|is(footway)|is(paving);
        F width=hi(.04f,2*c.hu),rise=hi(.04f,2*c.hv);
        F gx=sel(clay,F(.343f),sel(ceramic,.174f+.148f*seed,
                 sel(slab,1.67f+1.57f*seed,.746f+.897f*seed)));
        F gy=sel(clay,F(.106f),sel(ceramic,.381f+.259f*seed,
                 sel(slab,.5f*height,height)));
        if(world==2){gx=F(1.6f);gy=height*(1.f/3.f);}
        F W=width/hi(1,floorF(.5f+width/gx));
        F H=rise/hi(1,floorF(.5f+rise/hi(.037f,gy)));
        F half=lo(W,H);
        F v=c.v+c.hv;
        F row=floorF(v/H);
        F u=c.u+c.hu+mask(frac(row*.5f)*W,clay|rock);
        F col=floorF(u/W);
        F x=(frac(u/W+.5f)-.5f)*W;
        F y=(frac(v/H+.5f)-.5f)*H;
        F source=floorF(seed*63391.f);
        F unit=stamp(col+source,row);
        F fine=resolution(hi(c.dx/W,c.dy/H));
        F batch=(unit-.5f)*fine;
        // A fired clay bond, recessed ceramic grout, or a moulded casting.
        // Couple cross joints and lips to the physical size of the panel.
        F gap=lo(half*.091f,sel(clay,F(.009f),sel(ceramic,F(.0045f),sel(slab,F(.013f),F(.018f)))));
        F edge=gap*sel(ceramic,F(1.48f),F(.912f));
        Joint hor(x,W,gap,edge,c.dx),ver(y,H,gap,edge,c.dy);
        F grout=hor.bed+ver.bed-hor.bed*ver.bed;
        bed=mask(grout,active);
        auto flashing=active&(is(bronze)|is(patina))&(half>.31f);
        if(any(flashing)){
            // A standing seam has a narrow raised return and a larger
            // flexible pan. The crease follows the established sheet
            // address. Oil canning bows the panel between fixing courses.
            sheet=mask(smooth(.31f,.68f,half),flashing);
            lot=sheet*batch;
            F raised=strip(x-.026f,.018f,1.f/c.dx);
            F valley=strip(x-.047f,.012f,1.f/c.dx);
            F finish=sheet*fine;
            fold=(raised-.61f*valley)*finish;
            F a=2*frac(u/W)-1,b=2*frac(v/H)-1;
            F sag=(.007f+.041f*batch)*finish;
            F crown=sag*a*(1-sq(b))/W;
            F toe=sag*b*(1-sq(a))/H;
            bend(crown+(raised-valley)*finish*.238f,toe,1);
        }
        F pressure=mask(sel(ceramic,F(.216f),sel(clay,F(.497f),F(.389f))),active);
        bend(hor.slope*(1-ver.bed),ver.slope*(1-hor.bed),pressure);
        unresolved(mask(.004f*(gap/W+gap/H),active),resolution(c.pixel/hi(.0007f,edge)));
        F chroma=sel(clay,F(.351f),sel(rock,F(.148f),F(.101f)));
        V body=paint*(1+chroma*batch);
        body=sel(clay,body*V(1-.098f*batch,1+.145f*batch,1+.31f*batch),body);
        V groutTone=sel(clay,V(.512f,.434f,.351f),sel(ceramic,V(.322f,.323f,.286f),paint*.42f));
        body=mix(body,groutTone,grout);
        if(world==2){
            // Folded shield returns, a captive retainer and a batch label.
            F fold=hi(strip(absF(x)-.038f,.017f,1.f/c.dx),
                      strip(absF(y)-.038f,.017f,1.f/c.dy))*fine;
            F dx=(frac(u/W)-.287f)*W,dy=(frac(v/H)-.13f)*H;
            F registerMark=strip(dx,.217f,1.f/c.dx)*strip(dy,.073f,1.f/c.dy);
            F code=(frac(dx/.021f+.5f)-.5f)*.021f;
            F serial=mix(.638f,strip(code,.0134f,1.f/c.dx),resolution(c.dx/.021f));
            F label=registerMark*mask(resolution(c.pixel*4.f),unit>.588f);
            body=mix(body*(1+.278f*fold),V(1)*(.19f+.54f*serial),label);
        }
        // Long shutters hang from a common fixing course. Joint spacing
        // is the same storey cadence used to cut the neighbouring windows.
        auto broad=active&(rise>6.1f)&(width>3.1f)&(mask(1.f,clay|ceramic)<.5f);
        if(any(broad)){
            F Y=(frac(v/height+.5f)-.5f)*height;
            F line=strip(Y,.068f,1.f/c.dy);
            F lip=strip(Y-.068f,.026f,1.f/c.dy);
            F fit=resolution(c.dy/height);
            F reveal=mix(.068f/height,line,fit);
            F group=floorF(v/height);
            F lot=stamp(floorF(col*.33333333f)+source,group);
            F grading=(lot-.5f)*resolution(hi(c.dx/(3*W),c.dy/height));
            F rib=(1-.517f*reveal+.241f*lip*fit+.112f*grading);
            body=sel(broad,body*rib,body);
            // Sheltered panel returns and water issuing from individual
            // weep holes. Gravity carries a shrinking stain down the bay.
            if(world!=2){
                F hole=(frac(u/W)-.216f)*W;
                F fall=height*(1-frac(v/height));
                F wet=stamp(col+source+3,group+81);
                F tail=sat(1.f-fall/(.176f+3.09f*wet));
                F plume=tail*tail;
                F spread=.016f+.14f*tail;
                F stream=strip(hole,spread,1.f/c.dx);
                F drip=strip(hole,.109f,1.f/c.dx)*strip(fall-.092f,.028f,1.f/c.dy);
                body=sel(broad,body*(1-.634f*drip*fit),body);
                runoff=mask(plume*stream*wet*fine,broad);
            }
        }
        // Plugged tie sockets in concrete, stainless captive screws in
        // sheet. Omit these on fired and glued panels or a slender return.
        auto fixture=active&(half>.36f)&(mask(1.f,clay|ceramic|rock|is(footway)|is(paving))<.5f);
        if(any(fixture&(c.pixel<.165f))){
            F off=lo(.214f*half,sel(cast,F(.209f),F(.083f)));
            F ax=absF(x)-off,ay=absF(y)-off;
            F d=sqrtF(sq(ax)+sq(ay));
            F r=sel(cast,F(.027f),F(.016f));
            F radial=1.f/hi(.00075f,d);
            F inv=1.f/c.pixel;
            F area=lo(1.f,3.14159265f*sq(r*inv));
            F cover=mask(resolution(c.pixel*5.1f)*area,fixture);
            F disc=sat(.5f+(r-d)*inv)*cover;
            F plug=sat(.5f+(.62f*r-d)*inv)*cover;
            F ring=strip(d-r,.009f,inv)*cover;
            F slot=strip(ax,.0029f,inv)*plug;
            F socket=sel(cast,1-.644f*disc+.375f*plug,1-.483f*disc+.642f*plug-.812f*slot);
            body=body*socket;
            bend(signCopy(1,x)*ax,signCopy(1,y)*ay,-.379f*ring*radial);
            wear=wear+ring;
            if(world==0){
                // Condensate drains beneath plugged tie cones. Stop the
                // tail at the panel seam and integrate its projected width.
                auto drains=fixture&cast&(c.b.y>.87f);
                if(any(drains)){
                    F drop=-signCopy(1.f,y)*ay;
                    F fall=lo(.214f*half,.09f+.23f*unit);
                    F trail=smooth(.018f,.036f,drop)*ease(sat((fall-drop)/hi(.001f,fall-.028f)));
                    F channel=strip(ax,.024f*trail+.005f,1.f/c.dx);
                    F stain=trail*channel*resolution(c.dy/fall)*resolution(c.pixel*5.1f);
                    runoff=hi(runoff,mask((.27f+.59f*unit)*stain,drains));
                }
            }
        }
        paint=sel(active,body,paint);
        rough=sel(active,rough+.128f*grout-.066f*batch,rough);
    }
    // Architectural concrete is cast against a smooth sealed liner or a
    // more absorbent timber facing. The tie, seal and wash lines come from
    // the same mould as the panel. Air bubbles mark the paste at close range.
    __attribute__((noinline)) void formed(const Chart& c,F seed,F wet,Selection valid){
        F u=c.u+c.hu+19.41f*seed,v=c.v+c.hv+27.1f*seed;
        F tooth=smooth(.214f,.818f,seed);
        F seal=resolution(c.pixel*1.07f);
        auto pour=strata(.847f*u+.157f*v,1.569f*v-.193f*u);
        F cure=pour.h*seal;
        F wash=runoff;
        F track=0,liner=0;
        F edge=resolution(hi(7.84f*c.dx,2.77f*c.dy));
        if(any(valid&(edge>0))){
            // Mould release and trapped moisture run down individual
            // panels. The shallow grain of the facing is perpendicular
            // to the impression's long axis.
            auto flow=strata(7.84f*u+.396f*pour.h,2.77f*v);
            track=flow.h*edge;
            wash=hi(wash,edge*.29f*smooth(.163f,.418f,flow.h+.51f*cure));
            F face=resolution(hi(46.1f*c.dx,3.8f*c.dy));
            if(any(valid&(face>0))){
                auto grain=strata(46.1f*u+.784f*flow.h,3.8f*v+.493f*flow.h);
                liner=grain.h*face;
                bend(grain.du,grain.dv*.0824f,mask((.006f+.039f*tooth)*face,valid));
            }
        }
        F pin=0,grit=0;
        F pore=resolution(c.pixel*43.2f);
        if(any(valid&(pore>0))){
            Pits pits(37.8f*u-20.9f*v,20.9f*u+37.8f*v,c.pixel*43.2f);
            F f=(.824f-.471f*tooth)*pore;
            pin=f*(pits.fraction-.025755f);
            bend(.875f*pits.du+.484f*pits.dv,.875f*pits.dv-.484f*pits.du,
                 mask(1.69f*f,valid));
            F fine=resolution(c.pixel*176.f);
            if(any(valid&(fine>0))){
                auto sand=strata(163.9f*u-62.8f*v,62.8f*u+163.9f*v);
                grit=sand.h*fine;
                bend(.934f*sand.du+.358f*sand.dv,.934f*sand.dv-.358f*sand.du,
                     mask(.067f*fine,valid));
            }
        }
        F grade=.112f*cure+.084f*track+(.059f+.123f*tooth)*liner+.127f*grit-.429f*pin;
        F deposit=wash*(.18f+.143f*wet);
        F value=1.f+grade-deposit-.08f*wet;
        V warm=V(1.031f,1.018f,.998f),cool=V(.974f,1.02f,1.082f);
        V tone=mix(warm,cool,sat(1.f-tooth+cure));
        paint=sel(valid,paint*tone*value,paint);
        F sheen=.459f+.183f*tooth+.106f*wash+.078f*cure+.083f*liner;
        rough=sel(valid,sheen+.173f*bed+.119f*pin-.113f*wet,rough);
        metal=sel(valid,F(.006f),metal);
        unresolved(mask(.00126f,valid),pore);
    }
    // A granular, porous substrate. Recesses collect soot and pigment.
    // Fired clay has porous broken edges, while glazed tiles carry ribs
    // and a continuous transparent skin on top of the body.
    __attribute__((noinline)) void mineral(const Chart& c,F kind,F seed,F wet,Selection valid,int world){
        auto clay=absF(kind-float(brick))<.5f;
        auto ceramic=absF(kind-float(tiles))<.5f;
        auto enamel=absF(kind-float(enameled))<.5f;
        auto glassy=absF(kind-float(obsidian))<.5f;
        auto glazed=ceramic|enamel|glassy;
        F u=c.u+seed*37.17f,v=c.v+seed*13.9f;
        auto source=strata(.173f*u-.026f*v,.104f*v+.021f*u);
        F broad=resolution(c.pixel*.221f);
        F streak=.491f*runoff,grit=0,chip=0;
        if(any(valid&(c.pixel<.47f))){
            // Damp capillaries run along gravity. Dust on the dry
            // satellite collects at exposed interfaces instead.
            auto deposit=strata(u*6.37f+.293f*source.h,v*.643f);
            F fog=resolution(hi(c.dx*6.37f,c.dy*1.8f));
            F path=smooth(.137f,.434f,deposit.h+.31f*source.h);
            streak=streak+fog*path*(.216f+.83f*runoff);
            if(world==2)streak=fog*path*bed;
            F weight=resolution(c.pixel*2.013f);
            auto binder=strata(1.61f*u+.347f*v,1.61f*v-.347f*u);
            grit=binder.h*weight;
            F amp=mask(sel(glazed,F(.005f),F(.038f))*weight,valid);
            bend(binder.du-.216f*binder.dv,binder.dv+.216f*binder.du,amp);
        }
        F grain=resolution(c.pixel*22.87f);
        if(any(valid&(grain>0))){
            auto crystal=strata(17.37f*u-13.72f*v,13.72f*u+17.37f*v);
            F part=grain*crystal.h;
            grit=grit+.857f*part;
            F deep=mask(sel(glazed,F(.013f),F(.127f))*grain,valid);
            bend(.78f*crystal.du+.617f*crystal.dv,.78f*crystal.dv-.617f*crystal.du,deep);
            F visible=resolution(c.pixel*61.3f);
            if(any(valid&(visible>0))){
                F drift=.526f*crystal.h;
                Pits pits(52.4f*u-28.6f*v+drift,28.6f*u+52.4f*v-drift,c.pixel*61.3f);
                F strength=mask(visible*sel(glazed,F(.094f),F(1)),valid);
                chip=pits.fraction*strength;
                bend(.878f*pits.du+.478f*pits.dv,.878f*pits.dv-.478f*pits.du,2.1f*strength);
                F fine=resolution(c.pixel*183.9f);
                if(any(valid&(fine>0))){
                    auto sand=strata(83.7f*u-159.4f*v,159.4f*u+83.7f*v);
                    grit=grit+.981f*sand.h*fine;
                    F roughness=mask(fine*sel(glazed,F(.013f),F(.153f)),valid);
                    bend(.466f*sand.du+.883f*sand.dv,.466f*sand.dv-.883f*sand.du,roughness);
                }
            }
        }
        if(world!=2&&any(valid&ceramic&(c.dx<.06f))){
            // Fine extruded flutes laid into the glaze, aligned to the
            // same block edges. The glaze pools between the ridges.
            F width=hi(.04f,2*c.hu);
            F blocks=hi(1.f,floorF(.5f+width/(.174f+.148f*seed)));
            F x=(frac((c.u+c.hu)*blocks/width)-.5f)*10.f;
            F fluting=sine(6.2831853f*x);
            F face=mask((1-bed)*resolution(c.dx*blocks*10.f/width),valid&ceramic);
            du=du+.137f*fluting*face;
            paint=paint*(1-.107f*sq(fluting)*face);
        }
        F patch=source.h*broad;
        F tarnish=streak*(world==0?.286f:.173f);
        F relief=sel(glazed,F(.33f),F(1));
        F power=1+relief*(.137f*patch+.198f*grit-.238f*chip-.071f*wet)-tarnish;
        V tone=paint*V(power+.061f*patch,power,power-.08f*patch-.056f*streak);
        F salt=smooth(.242f,.459f,patch+.137f*grit)*(.047f+.217f*streak)*broad;
        if(world==0)tone=mix(tone,V(.741f,.709f,.621f),salt);
        paint=sel(valid,tone,paint);
        F enamelRough=sel(glassy,F(.216f),F(.298f))+.158f*bed+.067f*streak+.04f*grit;
        F matte=hi(rough,sel(clay,F(.658f),F(.562f)))+.107f*grit-.117f*wet+.077f*chip;
        rough=sel(valid,sel(glazed,enamelRough,matte),rough);
        metal=sel(valid,sel(glazed,F(.046f),F(.011f)),metal);
        unresolved(mask(sel(glazed,F(.000093f),F(.0048f)),valid),grain);
    }
    // An airless pressure fitting has a fired protective finish over
    // rolled metal. Shallow returns carry their own folded edges and
    // retainers. There are no salt blooms or rain channels on this stock.
    __attribute__((noinline)) void shield(const Chart& c,F kind,F seed,Selection valid,F trim){
        auto ferric=absF(kind-float(rust))<.5f;
        auto steel=absF(kind-float(iron))<.5f;
        auto upright=c.hv>c.hu;
        F across=sel(upright,c.u,c.v),along=sel(upright,c.v,c.u);
        F ds=sel(upright,c.dx,c.dy),dt=sel(upright,c.dy,c.dx);
        F fine=resolution(hi(ds*178.f,dt*6.2f));
        F brush=0,slope=0;
        if(any(valid&(fine>0))){
            auto tooth=strata(across*178.f+127.f*seed,along*6.2f);
            brush=tooth.h*fine;
            slope=.016f*tooth.du*fine;
        }
        F edge=smooth(.028f,.004f,trim)*resolution(c.pixel*23.f);
        F bed=0,expose=.53f*edge,unit=0;
        auto collar=valid&ferric&(c.hu>.43f)&(c.hv>.119f);
        if(any(collar)){
            // Cut the segments to an integer count around the measured
            // circumference. The two sides of the wrap share one seam.
            F width=hi(.21f,2*c.hu);
            F count=hi(1.f,floorF(.5f+width/(1.174f+.816f*seed)));
            F pitch=width/count;
            F u=c.u+c.hu;
            F d=(frac(u/pitch+.5f)-.5f)*pitch;
            F a=c.hv-absF(c.v);
            F fit=mask(resolution(c.pixel*3.1f),collar);
            F grain=stamp(floorF(u/pitch),floorF(seed*48231.f));
            unit=(grain-.5f)*fit;
            Joint joint(d,pitch,.008f,.0095f,c.dx);
            F lip=strip(a-.021f,.037f,1.f/c.dy);
            F lock=strip(absF(d)-.027f,.017f,1.f/c.dx)*strip(a-.076f,.039f,1.f/c.dy);
            F score=strip(a-.058f,.009f,1.f/c.dy);
            F land=strip(absF(d)-.012f,.007f,1.f/c.dx);
            bed=fit*hi(joint.bed,.69f*score);
            expose=hi(expose,fit*hi(lip,hi(lock,.81f*land)));
            F pitchSlope=signCopy(1.f,c.v)*(strip(a-.049f,.01f,1.f/c.dy)-score);
            bend(.28f*joint.slope,.213f*pitchSlope,fit);
        }
        V plate=mix(paint,sel(ferric,V(.695f,.373f,.178f),
                          sel(steel,V(.472f,.509f,.533f),V(.239f,.287f,.337f))),.573f);
        V bare=sel(ferric,V(.686f,.542f,.408f),V(.519f,.546f,.579f));
        F grain=1+.168f*brush+.139f*unit+.073f*(seed-.5f);
        paint=sel(valid,mix(plate,bare,expose)*(grain-.613f*bed),paint);
        F matte=sel(ferric,F(.417f),sel(steel,F(.361f),F(.387f)));
        F base=sel(ferric,F(.103f),sel(steel,F(.712f),F(.467f)));
        rough=sel(valid,mix(matte,F(.231f),expose)+.071f*brush+.057f*unit+.164f*bed,rough);
        metal=sel(valid,mix(base,F(.824f),expose)*(1-.69f*bed),metal);
        bend(sel(upright,slope,F(0)),sel(upright,F(0),slope),mask(1.f,valid));
        stretch=sel(valid,(.294f+.848f*metal)*resolution(c.pixel*.83f),stretch);
        vertical=sel(valid,mask(1.f,upright),vertical);
        unresolved(mask(.000148f,valid),fine);
    }
    // Mill finish runs along the longest free axis of a return. Keep
    // drawing marks in object space even when a vehicle rotates. Oxide
    // breaks through along joints, recessed edges and sheltered pockets.
    __attribute__((noinline)) void roll(const Chart& c,F kind,F seed,Selection valid,F trim,int world){
        auto is=[&](int mat){return absF(kind-float(mat))<.5f;};
        auto copper=is(bronze)|is(patina);
        auto mill=is(piston)|is(railing)|is(iron);
        auto upright=c.hv>c.hu;
        F x=sel(upright,c.u,c.v)+43.1f*seed;
        F y=sel(upright,c.v,c.u)+37.9f*seed;
        F across=sel(upright,c.dx,c.dy),along=sel(upright,c.dy,c.dx);
        F coarse=resolution(c.pixel*1.41f);
        auto broad=strata(x*1.31f-.353f*y,y*.734f+.611f*x);
        F tide=broad.h*coarse;
        F fine=resolution(hi(across*247.f,along*4.7f));
        F edge=smooth(.058f,.005f,trim)*resolution(c.pixel*16.f);
        F cut=0,cutSlope=0,hair=0;
        if(any(valid&(fine>0))){
            auto ribbon=strata(x*247.f+.233f*broad.h,y*4.7f);
            cut=ribbon.h*fine;
            F tooth=resolution(hi(across*621.f,along*8.7f));
            auto scratch=strata(x*621.f+1.631f*y,y*8.7f);
            hair=scratch.h*tooth;
            cutSlope=.019f*fine*ribbon.du+.023f*tooth*scratch.du;
        }
        F scuff=resolution(hi(across*36.37f,along*6.1f));
        F stripe=0,salt=0;
        if(any(valid&(scuff>0))){
            auto roller=strata(36.37f*x+1.32f*broad.h,6.1f*y);
            stripe=scuff*roller.h;
            cutSlope=cutSlope+.0074f*roller.du*scuff;
        }
        F scatter=resolution(c.pixel*8.83f);
        if(any(valid&(scatter>0))){
            auto mottling=strata(7.84f*x+3.46f*y+1.34f*broad.h,7.84f*y-3.46f*x);
            salt=mottling.h*scatter;
            F flint=resolution(c.pixel*44.3f);
            if(any(valid&(flint>0))){
                auto freckle=strata(39.1f*x-19.2f*y+.819f*mottling.h,39.1f*y+19.2f*x);
                salt=salt+.67f*freckle.h*flint;
                F grain=resolution(c.pixel*137.1f);
                if(any(valid&(grain>0))){
                    auto pits=strata(109.1f*x+82.7f*y,109.1f*y-82.7f*x);
                    salt=salt+.517f*pits.h*grain;
                    cutSlope=cutSlope+.013f*grain*pits.du;
                }
            }
        }
        F scratch=.216f*cut+.193f*hair+.069f*stripe;
        F pool=sel(is(patina),F(.593f),sel(is(rust),F(.697f),sel(copper,F(.092f),F(.053f))));
        if(world==2)pool=pool*.347f;
        F flake=smooth(.224f,.568f,pool+.477f*tide+.637f*salt+.074f*stripe+.36f*bed+
                      .401f*runoff+.083f*cut-.31f*edge-.183f*wear);
        F corrode=sel(mill,flake*.481f,flake);
        V bare=sel(is(patina),mix(paint,V(.829f,.481f,.197f),.864f),
                    sel(is(rust),mix(paint,V(.371f,.357f,.342f),.73f),paint));
        V ferric=mix(V(.316f,.141f,.061f),V(.78f,.441f,.173f),sat(.51f+tide+.937f*salt));
        V verdigris=mix(V(.081f,.206f,.184f),V(.276f,.54f,.466f),sat(.496f+tide+.82f*salt));
        V oxide=sel(copper,world==0?verdigris:V(.412f,.264f,.167f),
                    sel(is(rust)|is(iron),ferric,mix(paint,V(.264f,.282f,.291f),.45f)));
        V finish=mix(bare*(1.053f+.061f*seed),oxide,corrode);
        F polished=sat(edge+.613f*wear)*(.99f-.67f*bed);
        if(any(valid&copper)){
            // Folded flashings shed water down the face. The overlap
            // and the underside retain a damp strip, while handling and
            // polishing expose the lip. Each joint follows the long axis
            // of a physical sheet, even as the grain turns up a post.
            F width=2*hi(c.hu,c.hv),face=2*lo(c.hu,c.hv);
            F sheets=hi(1,floorF(.5f+width/(1.27f+.68f*seed)));
            F period=hi(.08f,width/sheets);
            F axis=sel(upright,c.v,c.u)+.5f*width;
            F delta=axis-period*floorF(.5f+axis/period);
            F formed=mask(smooth(.065f,.143f,face)*smooth(.574f,.311f,face),sheets>1.5f);
            Joint lap(delta,period,.005f,.0095f,along);
            F join=formed*lap.bed;
            F crown=strip(delta-.019f,.015f,1.f/along)*formed;
            F lower=hi(0,c.v+c.hv);
            F wick=smooth(.14f,.001f,lower)*resolution(c.dy*6.8f);
            F lip=strip(lower-.009f,.013f,1.f/c.dy);
            F d=mask(formed*lap.slope*.274f,valid&copper);
            bend(sel(upright,F(0),d),sel(upright,d,F(0)),1.f);
            // Copper passes through a russet and dark oxide before its
            // opaque green crust. A band-limited history retains the
            // intermediate layers when individual pits cease to resolve.
            F age=sel(is(patina),F(.641f),F(.083f))+.093f*(seed-.5f);
            F exposure=(.186f*tide+.231f*salt)*(1-.873f*sheet);
            F attack=age+exposure+.074f*stripe+.049f*cut+.326f*runoff
                +.161f*bed+.147f*join+.139f*wick-.283f*polished-.178f*lip-.112f*crown;
            attack=attack+.101f*sheet+.162f*lot-.183f*fold;
            if(world==2)attack=attack*.434f;
            F blur=.055f*(1-scatter)+.061f*(1-coarse);
            auto ageBand=[&](float loEdge,float hiEdge){
                return ease(sat((attack-loEdge+blur)/(hiEdge-loEdge+2*blur)));
            };
            F oxideSkin=ageBand(.082f,.39f),dark=ageBand(.245f,.536f),green=ageBand(.397f,.75f);
            V clean=sel(is(patina),V(.891f,.613f,.422f),V(.862f,.652f,.392f));
            V brown=mix(V(.537f,.312f,.183f),V(.272f,.182f,.139f),dark);
            F stain=(.66f*salt+.67f*tide)*(1-.822f*sheet);
            V saltGreen=mix(V(.139f,.314f,.295f),V(.354f,.565f,.477f),
                            sat(.42f+stain+.49f*wick+.594f*lot+.204f*runoff));
            if(world!=0)saltGreen=mix(V(.365f,.247f,.161f),V(.489f,.351f,.201f),sat(.5f+.47f*salt+.28f*tide));
            V stack=mix(mix(clean,brown,oxideSkin),saltGreen,green);
            F sheen=1-.311f*join+.093f*crown+.176f*lip+.188f*fold+.154f*lot-.351f*runoff;
            finish=sel(copper,stack*sheen,finish);
            corrode=sel(copper,.401f*oxideSkin+.599f*green,corrode);
            flake=sel(copper,green,flake);
        }
        finish=finish*(1+scratch+.103f*tide+.097f*polished-.282f*bed-.261f*flake*(1-flake));
        paint=sel(valid,finish,paint);
        F direct=sel(is(piston)|is(railing),F(.257f),F(.326f));
        F glide=direct+.312f*corrode+.143f*bed+.031f*stripe+.072f*hair-.069f*polished;
        glide=glide-.118f*sheet*corrode+.061f*lot-.044f*fold;
        rough=sel(valid,glide,rough);
        metal=sel(valid,.827f-.687f*corrode-.172f*bed,metal);
        F k=mask(cutSlope*(1+.87f*corrode),valid);
        bend(sel(upright,k,F(0)),sel(upright,F(0),k),F(1));
        stretch=mask((1-.863f*corrode)*sel(mill,F(1.829f),F(1.164f))*resolution(c.pixel*.83f),valid);
        vertical=mask(1.f,upright);
        unresolved(mask(.000314f,valid),fine);
    }
    // The projected pixel has an isotropic tangent footprint plus
    // extra spread along the incident direction. Resolve that excess
    // with two equal Gaussian nodes. At normal incidence the two nodes
    // coincide, so no arbitrary orientation is chosen for the material.
    struct Aggregate {
        F x,z,major,minor;
        Aggregate(V ray,V n,F width){
            minor=hi(.00037f,width);
            F signedCos=dot(n,ray);
            F cosine=hi(.048f,absF(signedCos));
            major=minor/cosine;
            F scale=signCopy(1.f/cosine,signedCos);
            x=(ray.x*scale-n.x)*(minor*.288675135f);
            z=(ray.z*scale-n.z)*(minor*.288675135f);
        }
        Height band(float frequency,F u,F v,float a,float b,F& lost)const{
            F x0=a*u+b*v,y0=a*v-b*u;
            F dx=a*x+b*z,dy=a*z-b*x;
            Height p=strata(x0-dx,y0-dy),q=strata(x0+dx,y0+dy);
            F h=frequency*major,w=frequency*minor;
            F support=smooth(2.54f,1.04f,h)*smooth(1.42f,.66f,w);
            // The residual covariance is circular on the surface.
            // A slope loses bandwidth before its parent height does.
            F tint=support/(1.f+.673f*sq(w));
            F tilt=tint/(1.f+.479f*sq(w));
            // The variance of two equal samples is a quarter of the
            // squared difference. A cubic value field has expected
            // gradient power 52/175 in one generating cell.
            F power=(175.f/208.f)*(sq(p.du-q.du)+sq(p.dv-q.dv));
            lost=1.f+sq(tilt)*(power-1.f);
            return {(p.h+q.h)*(.5f*tint),(p.du+q.du)*(.5f*tilt),(p.dv+q.dv)*(.5f*tilt)};
        }
    };
    // A connected film fills low parts of the surveyed pavement first.
    // Microrelief remains on dry high points. Flooded areas reflect from
    // a nearly level interface and retain their darker substrate below.
    __attribute__((noinline)) void street(const Chart& c,V p,V ray,V geom,F width,F wet,Selection valid,F tar,Selection pavement,F id,F origin,int world){
        F x=p.x,z=p.z;
        F fine=resolution(c.pixel*.786f);
        auto pond=strata(.191f*x+.067f*z,.186f*z-.071f*x);
        auto sag=strata(.761f*x-.449f*z,.447f*x+.773f*z);
        F dust=.367f*pond.h+.294f*sag.h*fine;
        F gravel=1,cell=1;
        F chip=0,grain=0,gritU=0,gritV=0;
        if(any(valid&(c.pixel<.192f))){
            Aggregate samples(ray,geom,width);
            auto stone=samples.band(13.31f,x,z,10.773f,7.771f,gravel);
            gritU=.813f*stone.du-.584f*stone.dv;
            gritV=.813f*stone.dv+.584f*stone.du;
            grain=stone.h;
            if(any(valid&(samples.major<.048f))){
                auto sand=samples.band(53.1f,x,z,43.1f,-30.7f,cell);
                F u=.814f*sand.du+.58f*sand.dv;
                F v=.814f*sand.dv-.58f*sand.du;
                chip=sand.h;
                gritU=gritU+2.17f*u;
                gritV=gritV+2.17f*v;
                if(any(valid&(c.pixel<.0058f))){
                    Pits pebbles(136.1f*x+47.8f*z,136.1f*z-47.8f*x,c.pixel*145.f);
                    F sand=resolution(c.pixel*145.f);
                    chip=chip+(.025755f-pebbles.fraction)*sand;
                    gritU=gritU+2.7f*pebbles.du*sand;
                    gritV=gritV+2.7f*pebbles.dv*sand;
                }
            }
        }
        F line=bed;
        if(any(valid&pavement&(c.pixel<.167f))){
            // Paving has already resolved the unwrapped section and
            // the avenue datum. One set of lengths drives both passes.
            F ux=c.u,vz=c.v;
            Courses bond(ux,vz,world==0,origin);
            F w=bond.width,h=bond.height;
            F u=(frac(bond.lengthwise/w+.5f)-.5f)*w;
            F v=(frac(vz/h+.5f)-.5f)*h;
            Joint a(u,w,bond.gap,.009f,c.dx);
            F gap=world==0?.009f:.023f;
            Joint b(v,h,gap,.009f,c.dy);
            F q=mask(resolution(c.pixel*5.f),pavement&valid);
            F keep=sat(2.f*absF(v)/c.dy);
            F mean=(gap+.0045f)/(h*(world==0?1.96f:1.871f));
            line=line+q*hi(mix(mean,a.bed,keep),b.bed);
            bend(a.slope*keep,b.slope,(.371f+.126f*bond.edge*keep)*q);
        }
        F saturation=0,flood=0;
        if(world==0){
            F spray=smooth(7.5f,.14f,absF(p.y))*.46f;
            F waterline=sat(wet+spray*(1-wet));
            saturation=sat(waterline*(1.12f+.214f*tar));
            // A broad dry crest survives between the wheels. Water
            // reaches the low edge before it spreads over the walk.
            F gutter=mask(sat(.5f+c.v/hi(.01f,2.f*c.hv)),(origin>5931007.f)&(origin<5963776.f));
            F verge=mask(smooth(.83f,.06f,c.v+c.hv),(origin>5865471.f)&(origin<5898240.f));
            F ground=.606f+dust+.043f*grain+.018f*chip-.078f*tar-.071f*line-.206f*gutter-.084f*verge;
            F breadth=.106f+.139f*c.pixel;
            flood=ease(sat(.5f+.5f*(waterline-ground)/breadth))*fine;
        }
        F polish=sat(.406f+.437f*sag.h*fine+.193f*pond.h-.212f*line);
        F powder=.151f*dust+.114f*grain+.243f*chip;
        V tint=V(1+.121f*dust,1+.019f*dust,1-.112f*dust);
        F gain=(1+powder)*(1-.251f*saturation);
        paint=sel(valid,paint*tint*gain,paint);
        F dry=mix(.549f-.182f*polish,.626f-.131f*polish,tar)+.058f*grain+.11f*chip;
        dry=mix(dry,rough,hi(.314f*tar,smooth(.291f,.682f,metal)));
        rough=sel(valid,mix(dry,.114f+.027f*pond.h,flood),rough);
        metal=sel(valid,mix(metal,.003f,flood),metal);
        water=mask(flood,valid);
        // Here the relief chart is island X/Z. Project its derivatives
        // into the receiver frame before mixing the standing water.
        F rock=.024f+.014f*tar;
        V tilt(-rock*gritU-.006f*sag.du*fine,0,-rock*gritV-.006f*sag.dv*fine);
        bend(dot(tilt,c.t),dot(tilt,c.b),mask(1.f,valid));
        F transfer=sq(1-water);
        du=du*transfer;dv=dv*transfer;
        // The fine layer's slope amplitude is 2.17 times the coarse
        // aggregate. Transfer its unresolved variance independently.
        F gainSlope=mask((.00124f+.00471f*tar)*(1-.993f*water),valid);
        variance=variance+gainSlope*(.175f*gravel+.825f*cell);
    }
};
struct Dressing {
    // For an elliptical sheet use the arc from the long-axis tip.
    // In one quadrant t = tan(theta/2), so the integrand needs only
    // rational functions and one root. Four Gauss-Legendre nodes
    // resolve even a narrow shoulder when integration starts there.
    static inline F length(F t,F major2,F minor2){
        F step=sq(t);
        auto node=[&](float x,float w){
            F q=step*(x*x);
            return (2*w)*sqrtF(minor2*sq(1-q)+4*major2*q)/sq(1+q);
        };
        return t*(node(.0694318442f,.1739274226f)+node(.3300094782f,.3260725774f)
                 +node(.6699905218f,.3260725774f)+node(.9305681558f,.1739274226f));
    }
    template<class Surface>
    static inline void wrap(const Surface& s,Selection rolled,F& u,F& arc,F& perimeter){
        auto shell=rolled&(arc<.5f)&(absF(s.normal.y)<.98f)&
                   ((absF(s.kind-1.f)<.5f)|(absF(s.kind-4.f)<.5f));
        if(!any(shell))return;
        F a=hi(.00001f,s.extents.x),b=hi(.00001f,s.extents.z);
        F x=s.coordinates.x/a,z=s.coordinates.z/b;
        // Tangent increases along Y cross N on both orientations.
        F axial=sel(a>b,x,z),crosswise=sel(a>b,-z,x);
        F t=sat(absF(crosswise)/(1+absF(axial)));
        F major2=sq(hi(a,b)),minor2=sq(lo(a,b));
        F quarter=length(F(1),major2,minor2),step=length(t,major2,minor2);
        F developed=signCopy(sel(axial<0,2*quarter-step,step),crosswise);
        u=sel(shell,2*quarter+developed,u);
        arc=sel(shell,F(1),arc);
        perimeter=sel(shell,4*quarter,perimeter);
    }
    F film=0,slope=0,surface=0;
    Metal::Grain grain;
    bool directional=false;
    template<class Surface>
    __attribute__((noinline)) void apply(const Surface& s,V p,V d,F kind,F width,F identity,F wet,
                             int world,F u,F v,F arc,F perimeter,F program,const Plate& pane,F glass,
                             V& n,V& pigment,F& rough,F& metal){
        auto is=[&](int mat){return absF(kind-float(mat))<.5f;};
        auto lane=(s.skin>.5f)&(width<2.1f);
        auto garden=(s.origin>5505023.f)&(s.origin<5767168.f);
        auto pavement=(s.origin>6029311.f)&(s.origin<6291456.f)&(s.normal.z>.967f);
        auto transit=(s.origin>5767167.f)&(s.origin<5963776.f)&(s.normal.y>.97f)&
                     ((s.origin<5898240.f)|(s.origin>5931007.f));
        auto terminal=(s.origin>4718591.5f)&(s.origin<4718612.f);
        auto deck=(is(footway)|is(paving)|is(roof)|is(highway)|is(track)|is(tarmac)|pavement|transit)&(n.y>.69f);
        auto rim=is(iron)|is(gunmetal)|is(rust)|is(patina)|is(bronze)|is(railing)|is(piston)|is(vent)|is(roof);
        auto stone=is(limestone)|is(brick)|is(basalt)|is(tiles)|is(enameled)|is(obsidian);
        auto dry=lane&(glass<.011f)&(mask(1,garden|deck)<.5f);
        auto walk=lane&deck;
        auto boards=lane&is(heartwood);
        auto vitreous=lane&(glass>.01f);
        Selection use=0;
        if(optics()&1)use=use|walk;
        if(optics()&2)use=use|(dry&stone)|vitreous|boards;
        if(optics()&4)use=use|(dry&rim);
        if(!any(use))return;
        wrap(s,use&dry&rim,u,arc,perimeter);
        Chart c(s,d,width,u,v,arc,perimeter);
        // Keep the unresolved average beyond the last projected cut.
        surface=mask(smooth(2.1f,.81f,c.pixel),use);
        F seed=rand(addi(toI(identity),ivec(181791)));
        Works a(pigment,rough,metal);
        auto floors=use&walk;
        auto plate=use&dry&(stone|rim);
        if(any(plate)){
            // Hatch skins, cloth awnings, pressure terminals, and factory
            // shipping containers already own their physical panel seams.
            auto wall=plate&(mask(1,terminal)<.5f)&(s.origin> -32000.f)&(c.hu>.219f)&(c.hv>.171f);
            if(world==2)wall=wall&(s.origin>4194303.f)&(s.origin<4718592.f)&(s.skin>4194303.f);
            if(any(wall)){
                F step=sel(absF(program-1.f)<.5f,F(3.26f),sel(program>6.5f,F(4.08f),F(3.88f)));
                F rise=hi(.1f,2*c.hv);
                F pitch=rise/hi(1.f,floorF(.5f+rise/step));
                a.course(c,kind,seed,pitch,wall,world);
            }
            auto rock=plate&stone;
            if(world==0){
                auto cast=wall&is(limestone)&(c.b.y>.87f);
                if(any(cast)){
                    a.formed(c,seed,wet,cast);
                    rock=rock&(mask(1.f,cast)<.5f);
                }
            }
            if(any(rock))a.mineral(c,kind,seed,wet,rock,world);
            auto metalwork=plate&rim;
            if(any(metalwork)){
                if(world==2){
                    auto exposed=metalwork&(s.origin>4194303.f)&(s.origin<4718592.f)
                                &(s.skin<4194304.f)&(is(rust)|is(iron)|is(gunmetal));
                    auto mill=metalwork&(mask(1.f,exposed)<.5f);
                    if(any(mill))a.roll(c,kind,seed,mill,s.bevel,world);
                    if(any(exposed))a.shield(c,kind,seed,exposed,s.bevel);
                }else a.roll(c,kind,seed,metalwork,s.bevel,world);
            }
        }
        V geom=unitOrZero(s.n);
        if(any(floors)){
            F tar=mask(1.f,is(highway)|is(tarmac));
            a.street(c,p,d,geom,width,wet,floors,tar,pavement,identity,s.origin,world);
        }
        if(any(use&boards))a.timber(s,c,seed,use&boards);
        if(any(use&vitreous)){
            F q=mask(sat(glass),use&vitreous);
            a.bend(pane.du,pane.dv,q);
            a.paint=a.paint*V(1+(.081f*pane.tint-.091f*pane.dirt)*q,
                              1+(.043f*pane.tint-.073f*pane.dirt)*q,
                              1-(.032f*pane.tint+.059f*pane.dirt)*q);
            a.rough=a.rough+q*.079f*pane.dirt;
        }
        // Keep reflected rays in the exterior geometric hemisphere.
        // For slope S with |S| <= .6, dot(ray,S) <= .29*mu implies
        // Ngeom.R >= mu*(2*.71/1.36 - 1), including grazing light.
        V tilt=(n-geom*dot(n,geom))*(1-a.water)+c.t*a.du+c.b*a.dv;
        F limit=.29f*hi(.00001f,-dot(d,geom));
        F scale=lo(1.f/sqrtF(hi(1.f,2.78f*dot(tilt,tilt))),limit/hi(.000001f,dot(d,tilt)));
        V bent=unitOrZero(geom+tilt*scale);
        n=sel(surface>0,unitOrZero(mix(n,bent,surface)),n);
        pigment=mix(pigment,clamp(a.paint),surface);
        metal=mix(metal,sat(a.metal),surface);
        rough=mix(rough,lo(1.f,hi(.057f,a.rough)),surface);
        slope=a.variance;
        film=surface*a.water;
        F stretch=mask(a.stretch*surface,dot(c.t,c.t)>.5f);
        if(any(stretch>0)){
            directional=true;
            V tangent=sel(a.vertical>.5f,c.b,c.t);
            grain.tangent=unitOrZero(tangent-n*dot(n,tangent));
            grain.across=stretch;
            grain.along=1.f/(1.f+stretch)-1.f;
        }
    }
    void coat(Metal& m,F footprint,F travel,F rough)const{
        if(!any(surface>0))return;
        F variance=slope+sq(sat(footprint/hi(.001f,travel)))*.08333333f;
        m.alpha2=mix(m.alpha2,hi(.000071f,lo(1.f,pow4(rough)+variance)),surface);
        m.f0=mix(m.f0,V(.02037f),film);
        if(directional)m.grain=&grain;
    }
};
}
