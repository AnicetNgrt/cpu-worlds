#pragma once
// Snow on shapes finer than the cells of the sheet: the last of the fine shapes, over rock, stones and sand (land-detail.hpp). The sheet says how deep it lies in a cell, by planets/refine/snow.hpp.
// Here it lies level over small hollows and thins over what stands up. Bare spots have three causes, and their edge is ragged and sharp: the ground's own lumps reach through thin snow, with a tail of bare ground or a bank
// along the wind; walls of more than some 50 degrees hold none; and on steep faces slides cut lanes, where snow lies, with bare ribs between them that run downhill in groups.
// Wind shapes the rest: it lays banks behind the lumps and drifts with the short side behind the crest, and cuts sastrugi along its way into what it has packed hard, most on the crests of the drifts. Where more was
// dropped than fell, the snow is soft and smooth. On warm slopes that face the sun melt water draws runnels downhill.
namespace peri::landsheet {
constexpr float BARE=.058f;      // metres: thinner snow shows the ground
struct Wave {F value;V slope;};      // -1 to 1, and its slope for one metre of height
// Waves whose crests lie square to `flow`, `often` in each metre. Knots every `knots`th part of the widest cell each have a phase, a spacing and a direction of their own, so crests join, fork and end after about one such step.
// steep: 0 is the same on both sides, 1 is long on the side that `flow` comes from and short behind. sharp: 0 is round, 1 has narrow crests and wide floors.
template<bool grad> inline Wave waves(const Spot& at,float knots,V flow,F often,F steep,F sharp,int salt){
    const Eye::Local& wide=at.eye.local[0];const F du=dot(V(wide.e),at.p)*(wide.inv[0]*knots)+wide.part[0][0]*knots,dv=dot(V(wide.f),at.p)*(wide.inv[0]*knots)+wide.part[1][0]*knots,i=floorF(du),j=floorF(dv),s=du-i,t=dv-j;
    const F left=sel(s<.5f,F(-1.f),F(0.f)),low=sel(t<.5f,F(-1.f),F(0.f));const I x=addi(toI(i+left),ivec(int(wide.whole[0][0])*int(knots))),y=addi(toI(j+low),ivec(int(wide.whole[1][0])*int(knots)));
    const F step=often*(float(active.list[0].cell)/knots),fu=dot(V(wide.e),flow)*step,fv=dot(V(wide.f),flow)*step;F co(0.f),si(0.f),all(1.e-3f),rate(1.e-3f);
    for(int n=0;n<4;n++){
        const I h=hash(addi(addi(muli(addi(x,ivec(n&1)),0x2c1b3c6d),muli(addi(y,ivec(n>>1)),0x297a2d39)),ivec(int(uint32_t(salt)*0x3d4d51cbu))));const auto part=[&](int k){return toF(_mm512_and_si512(shr(h,8*k),ivec(255)))*(1.f/256);};
        const F u=s-left-float(n&1)-.4f-.2f*part(0),v=t-low-float(n>>1)-.4f-.2f*part(1),lean=(part(3)-.5f)*.9f,own=part(2)*16.f,many=.7f+.6f*(own-floorF(own)),phase=((u*(fu-lean*fv)+v*(fv+lean*fu))*many+part(2))*6.2831853f,nigh=sq(hi(0.f,1.f-1.23f*(u*u+v*v)));
        co=co+nigh*sine(phase+1.5707963f);si=si+nigh*sine(phase);
        if constexpr(grad){all=all+nigh;rate=rate+nigh*many;}
    }
    const F strong=sqrtF(co*co+si*si)+1.e-3f,there=smooth(0.f,.35f,strong);co=co*(1.f/strong);si=si*(1.f/strong);
    Wave out;out.value=there*(co+.5f*steep*si*co+.5f*sharp*(co*co-.5f));out.slope=V(0.f);      // both additions have the mean 0
    if constexpr(grad)out.slope=flow*(there*often*(rate/all)*6.2831853f*(.5f*steep*(co*co-si*si)-si-sharp*co*si));
    return out;
}
// Lumps of ground, -1 to 1, `knots` along the widest cell; `from` metres away from here.
template<bool grad> inline Wave lumps(const Spot& at,V from,float knots,int salt){
    const Eye::Local& wide=at.eye.local[0];const V p=at.p+from;const F du=dot(V(wide.e),p)*(wide.inv[0]*knots)+wide.part[0][0]*knots,dv=dot(V(wide.f),p)*(wide.inv[0]*knots)+wide.part[1][0]*knots,i=floorF(du),j=floorF(dv),s=du-i,t=dv-j,a=ease(s),b=ease(t);
    const I x=addi(toI(i),ivec(int(wide.whole[0][0])*int(knots))),y=addi(toI(j),ivec(int(wide.whole[1][0])*int(knots)));F v[4],u[4],w[4];
    for(int n=0;n<4;n++){
        const I h=hash(addi(addi(muli(addi(x,ivec(n&1)),0x2c1b3c6d),muli(addi(y,ivec(n>>1)),0x297a2d39)),ivec(int(uint32_t(salt)*0x3d4d51cbu))));const auto part=[&](int k){return toF(_mm512_and_si512(shr(h,8*k),ivec(255)))*(2.f/255.f)-1.f;};
        u[n]=part(0)*1.4f;w[n]=part(1)*1.4f;v[n]=part(2)*.6f+u[n]*(s-float(n&1))+w[n]*(t-float(n>>1));
    }
    const F low=mix(v[0],v[1],a),high=mix(v[2],v[3],a);Wave out{mix(low,high,b),V(0.f)};
    if constexpr(grad){const F du1=mix(mix(u[0],u[1],a),mix(u[2],u[3],a),b)+mix(v[1]-v[0],v[3]-v[2],b)*6.f*s*(1.f-s),dv1=mix(mix(w[0],w[1],a),mix(w[2],w[3],a),b)+(high-low)*6.f*t*(1.f-t);out.slope=(V(wide.e)*du1+V(wide.f)*dv1)*(wide.inv[0]*knots);}
    return out;
}
// The same, drawn out to about twice their length along `far`, a step in metres: ribs, tails.
template<bool grad> inline Wave streaks(const Spot& at,V far,float knots,int salt){
    Wave out=lumps<grad>(at,far*.5f,knots,salt);const Wave w=lumps<grad>(at,far*-.5f,knots,salt);
    out.value=(out.value+w.value)*.72f;out.slope=(out.slope+w.slope)*.72f;return out;
}
struct Form {float knots,length,share,most;};      // knots along 512 m; metres from crest to crest; height as a share of the depth, and at most, metres
constexpr Form FORMS[]={{4.f,64.f,.3f,.35f},{8.f,31.f,.25f,.18f},{32.f,12.f,.12f,.07f},{64.f,3.8f,.15f,.05f},{128.f,1.25f,.12f,.03f}};      // two for wide cells; drifts; ribs; sastrugi or runnels
constexpr Form LUMPS[]={{6.f,85.f,.30f,.055f},{18.f,28.f,.25f,.045f},{52.f,9.8f,.30f,.016f},{171.f,3.f,.29f,.026f},{560.f,.92f,.17f,.022f},{1830.f,.28f,.08f,.01f}};      // knots, metres, share of `tall` where rock is near, metres on soil. The first two only where cells are too wide to have them
constexpr Form LANES[]={{8.f,64.f,0.f,.36f},{24.f,21.f,0.f,.28f},{75.f,6.8f,0.f,.16f}};      // most: shifts the steepness that sheds its snow. The narrower ones stand where a wider rib does, so bare ribs come in groups
constexpr Form GRAIN[]={{1463.f,.35f,0.f,.010f},{4096.f,.125f,0.f,.0035f},{15360.f,.033f,0.f,.0011f}};      // knots, metres, height in metres
template<bool grad> inline Detail snowed(const Spot& at,Detail out){      // out: the bare ground, with rock, stones and sand
    const F cell=at.here.cell();const bool near=any(at.footprint<cell*.5f);
    if constexpr(!grad)if(!near)return out;
    const F lies=at.here(Layer::snow);if(!any(lies>.002f))return out;
    F wall=at.steep+.35f*sqrtF(out.rough)+.07f*smooth(16.f,128.f,cell),unseen(0.f);const F h=out.height;      // cells of 128 m are 0.07 flatter than the 16 m ground inside them
    if(F cut=smooth(.65f,1.05f,wall)*smooth(2.f,1.6f,wall);any(cut>0.f))for(const Form& f:LANES){      // slides and falling stones have cut lanes down steep ground: snow lies in them and the ribs between are bare
        const F seen=smooth(.5f*f.length,.25f*f.length,at.footprint);if constexpr(grad)unseen=unseen+2.f*sq(f.most*cut)*(1.f-seen*seen);
        F rib(0.f);if(any(seen*cut>0.f))rib=streaks<false>(at,at.fall*(.75f*f.length),f.knots,220+int(f.length)).value;
        wall=wall+f.most*cut*seen*rib;cut=cut*mix(F(.5f),smooth(-.25f,.4f,rib),seen);
    }
    F deep=hi(lo(lo(lies,F(4.f)),(1.25f-wall)*1.5f),-.8f);      // the steeper, the less can lie
    // Dark ground that shows through warms its surroundings, and thin snow is loose and blows away first: hardly any place keeps a cover near BARE. So a blown crest is one bare strip with a ragged edge.
    deep=mix(deep,lo(BARE+4.f*(deep-BARE),hi(deep,F(.3f))),smooth(100.f,24.f,cell)*smooth(.002f,.014f,lies));
    const F rocky=hi(smooth(.6f,.1f,at.here(Layer::loose)),smooth(.5f,.9f,at.steep)),some=smooth(.002f,.014f,lies);      // some: 0 where no snow lies, so that a ray sees the same whatever its neighbours see
    F top=deep,ground=h,blur(0.f);V lean(0.f),bare=out.slope;
    if(near){
        const Eye::Local& wide=at.eye.local[0];const V blows=V(wide.e)*at.here(Layer::wind_e)+V(wide.f)*at.here(Layer::wind_n),level=blows-at.up*dot(at.up,blows);const F speed=len(level);const V wind=level*(1.f/hi(speed,.1f)),beside=cross(at.up,wind);
        const V north=V(0.f,1.f,0.f)-at.up*at.up.y;const F shines=sel(at.up.y<0.f,F(1.f),F(-1.f))*at.steep*dot(at.fall,north);      // above 0 where the ground leans to the equator
        F packed=smooth(1.15f,.6f,at.here(Layer::snow_drift))*smooth(3.f,8.f,speed);const F melts=smooth(.12f,.35f,shines)*smooth(266.f,271.f,at.here(Layer::warmth)-at.here(Layer::warmth_swing));
        const F holds=smooth(.25f,1.f,deep);      // the wind shapes only snow that is deep enough for it, and its waves end long before the ground shows: were they to bare it in their troughs, a crest would be striped
        // Waves stand only in the open wind: none among trees, where the wind drops its snow, nor on ground steeper than some 25 degrees; and gusts leave them in patches of some 100 m.
        F open=packed*smooth(.3f,.04f,at.here(Layer::tree_cover))*smooth(.47f,.3f,at.steep);if(any(open>0.f))open=open*smooth(-.2f,.4f,lumps<false>(at,V(0.f),5.f,250).value);
        F crest(1.f);
        for(int k=0;k<5;k++){
            const Form& f=FORMS[k];const F there=k<2?smooth(.35f*f.length,1.4f*f.length,cell):k==2?open:k==3?open*crest:hi(open*crest,melts);
            const F high=lo(f.share*hi(deep,0.f)+.02f*packed,F(f.most))*there*holds,seen=smooth(.5f*f.length,.25f*f.length,at.footprint);
            if constexpr(grad){const F gone=1.f-seen*seen;unseen=unseen+.5f*high*high*gone;blur=blur+sq(high*(4.4f/f.length))*gone;}
            if(!any(seen*high>1.e-4f)){if(k<2)packed=packed*mix(F(1.f),F(.6f),there);continue;}
            V flow=k==2?wind:beside;if(k==4&&any(melts>0.f)){const V down=cross(at.up,at.fall);flow=flow+(down-flow)*melts;}
            const Wave w=waves<grad>(at,f.knots,flow,F(1.f/f.length),F(k==2?1.f:0.f),F(k>2?1.f:0.f),230+k);
            top=top+high*seen*w.value;if constexpr(grad)lean=lean+w.slope*(high*seen);
            if(k<2)packed=packed*mix(F(1.f),mix(F(.6f),smooth(-.5f,.6f,w.value),seen),there);      // between wide drifts the snow is calm
            if(k==2)crest=mix(F(.5f),smooth(-.1f,.8f,w.value),seen);
        }
        const F least=.6f*hi(deep,.01f),dug=lo(top-deep,0.f)*(1.f/least),held=1.f/(1.f+dug*dug);      // where troughs of several sizes meet they would dig deeper than the snow is, and bare the ground in rows of dashes: some of it always stays
        top=sel(top<deep,deep+least*dug*sqrtF(held),top);if constexpr(grad)lean=lean*(held*sqrtF(held));
        const F blown=smooth(3.f,7.f,speed);
        F high[6],left(0.f);for(int k=0;k<6;k++){const Form& f=LUMPS[k];high[k]=mix(F(f.most),F(.32f*f.share),rocky)*some*(k<2?smooth(.35f*f.length,1.4f*f.length,cell):F(1.f));left=left+high[k];}
        for(int k=0;k<6;k++){      // only where they can reach through
            const Form& f=LUMPS[k];const F seen=smooth(.5f*f.length,.25f*f.length,at.footprint)*smooth(.25f,.1f,absF(top-ground+h)-left);left=left-high[k];
            if constexpr(grad)unseen=unseen+.12f*high[k]*high[k]*(1.f-seen*seen);
            if(!any(seen*high[k]>0.f))continue;
            const Wave w=k==2||k==3?streaks<grad>(at,wind*(.75f*f.length*blown),f.knots,260+k):lumps<grad>(at,V(0.f),f.knots,260+k);ground=ground+high[k]*seen*w.value;if constexpr(grad)bare=bare+w.slope*(high[k]*seen);
            if(k==3){const Wave b=lumps<grad>(at,wind*(-.45f*f.length),f.knots,260+k);const F on=mask(high[k]*seen*smooth(2.f,6.f,speed),b.value>0.f);top=top+on*b.value;if constexpr(grad)lean=lean+b.slope*on;}      // the bank behind a lump
        }
        for(const Form& f:GRAIN){      // the skin of the snow: flakes that wind and frost have stuck together, coarser where the wind has packed it
            const F seen=smooth(.5f*f.length,.25f*f.length,at.footprint)*smooth(.02f,.08f,top-ground+h);if(!any(seen>0.f))continue;
            const F high=f.most*(.4f+.6f*packed);const Wave w=lumps<grad>(at,V(0.f),f.knots,270+int(f.length*100.f));top=top+high*seen*w.value;if constexpr(grad)lean=lean+w.slope*(high*seen);
        }
        out.height=h+hi(top,ground-h)-hi(deep,0.f);
    }
    if constexpr(grad){
        // White or not: is the snow here deeper than BARE? A ray sees the edge itself, as sharp as the shapes it is too wide for allow. One wider than a cell sees the share measured on the 16 m snow of a mountain inside cells of 128 m.
        const F depth=hi(top-(ground-h),0.f),x=depth*(1.f/.07f),far=1.f-1.f/(1.f+x*sqrtF(x)*(.75f+x)),edge=ease(sat((top-(ground-h)-BARE)/(.03f+3.2f*sqrtF(unseen))+.5f));
        out.depth=depth;out.snow=mix(edge,far,ease(sat(at.footprint/cell*1.2f-.3f)))*some;
        out.slope=bare+(lean+out.slope*sat(1.f-4.f*depth)-bare)*out.snow;      // what stands lower than the snow is deep is level
        const F grain=.04f+.08f*at.footprint;out.rough=mix(out.rough,out.rough*sq(grain/(grain+depth))+blur,out.snow);
    }
    return out;
}
}
