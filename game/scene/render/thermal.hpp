#pragma once
// In peri::geo::igneous. Continuous support for paired hot ribbons in
// the faulted basalt. Every lookup is anchored in body coordinates.
struct Ribbon {
    F aperture,heat,edge;
    V indirect,aim,flow;
    F solid;
    F second=0;
};
inline F current(const Frame& f,V dp,F footprint,V direction,F time){
    // Advect two overlapping, independently seeded cohorts. At the end
    // of an interval, the older parcel reaches zero weight and the next
    // starts from the same world location. The cold plates do not move.
    float seconds;
    std::memcpy(&seconds,&time,sizeof(seconds));
    double u=double(seconds)*.133;
    double tick=std::floor(u);
    auto seed=uint32_t(int64_t(tick))*0x9e3779b9u;
    float t=float(u-tick);
    V flow=direction*1.713f;
    F a=mineral::read(f,dp-flow*t,footprint,11,seed).value;
    F b=mineral::read(f,dp+flow*(1-t),footprint,11,seed+0x9e3779b9u).value;
    return mix(a,b,t*t*(3-2*t));
}
inline Ribbon tube(const Frame& f,const Intersection& hit,V normal,F footprint,F h,F time,int index,V shiftToBed=V(0),V swept=V(0),bool moments=false){
    const bool fine=index==10;
    const auto& layer=f.layers[index];
    V up=hit.up;
    float rate=layer.wavelengthMeters;
    float width=fine?.058f:.039f;
    F supplied=smooth(8890.f,7180.f,h);
    F filter=smooth(1.17f,.43f,footprint/rate);
    if(!any(filter>0))return {F(1.81f*width),F(.47f),F(0),V(0),V(0),V(0),0,F(1.81f*.70710678f*width)};
    // Tributary orientation and strain derive from different strata.
    // The local isosurface and its gradient locate a nearby emitter.
    V source=hit.dp+shiftToBed;
    auto sill=mineral::read(f,source,footprint,index-1,0xc17e5a59u);
    auto band=mineral::read(f,source,footprint,index,0x68ac2dbdu,.38f*sill.value);
    // Rubble fragmenting the channel frontage controls both the
    // hydraulic width and the fraction sealed by cooling plates.
    auto crust=mineral::read(f,source,footprint,index+1,0x1e495f7bu,.49f*band.value);
    F slag=crust.value;
    F seal=smooth(-.41f,.476f,-slag+.34f*sill.value);
    F aperture=width*mix(1,.217f+1.564f*seal,band.weight);
    F signedDistance=band.value+.038f+.179f*slag;
    // The energy of a Gaussian seam survives integration over the
    // displaced detector. Only travel across the local seam widens it.
    F direct=0,second=0;
    F filterWidth=aperture+.29f*band.cone;
    if(fine){
        V gradient=band.rise*(1.f/rate)+crust.rise*(.179f*f.layers[index+1].scale);
        F variance=1.55000f*sq(dot(gradient,swept));
        F cone2=sq(band.cone*0.693f);
        F width=sqrtF(sq(aperture)+cone2*(.18f+.13f*dot(band.rise,band.rise))+variance);
        direct=mix(1.81f*aperture,bell(signedDistance/width)*(aperture/width),band.weight);
        // A squared Gaussian seam is itself a seam with radius r/sqrt(2).
        // Integrate that profile through the identical spatial and shutter
        // aperture. This preserves the local correlation of area and heat.
        if(moments){
            F radius=sqrtF(.5f*sq(aperture)+cone2*(.18f+.13f*dot(band.rise,band.rise))+variance);
            second=mix((1.81f*.70710678f)*aperture,bell(signedDistance/radius)*((.70710678f*aperture)/radius),band.weight);
        }
        filterWidth=sqrtF(sq(filterWidth)+0.78f*variance);
    }else{
        direct=band.joint(.038f+.179f*slag,aperture);
        if(moments)second=band.joint(.038f+.179f*slag,aperture*.70710678f);
    }
    F edge=bell((absF(signedDistance)-2*aperture)/(filterWidth*1.28f))*(aperture/filterWidth);
    V slope=band.rise+crust.rise*(.179f*rate/f.layers[index+1].wavelengthMeters);
    V gradient=slope-up*dot(slope,up);
    F g2=dot(gradient,gradient);
    V offset=shiftToBed+gradient*(-rate*signedDistance/(.038f+g2));
    F w=smooth(-.292f,.209f,sill.value+.281f*band.value-.381f*slag);
    F heat=sat(.012f+1.34f*w*(.226f+.764f*seal));
    F active=filter*supplied*smooth(.257f,.073f,absF(signedDistance))*smooth(.054f,.24f,g2);
    heat=mix(.47f,heat,band.weight);
    if(fine&&any((active>0)&(footprint<1.78f))){
        F shift=current(f,source,footprint,norm(cross(up,gradient)+V(.00017f,-.00011f,.00019f)),time);
        heat=sat(heat+.538f*shift*active*smooth(1.78f,.24f,footprint));
    }
    V indirect(0),direction(0);
    F omega=0;
    F light=active*heat*smooth(.13f,.29f,heat)*smooth(fine?1.32f:21.f,fine?.14f:2.1f,footprint);
    if(any(light>0)){
        // One finite-area source per scale. Correct its elevation with
        // the displaced terrain. The midpoint checks for intervening
        // ridges, including the cold crust around a flowing channel.
        F radius=hi(.014f,aperture*rate);
        V strike=hit.dp+offset;
        V middle=hit.dp+offset*.5f;
        F area=hi(.387f*radius,footprint);
        F reach=hi(.00001f,hit.t*1.e6f);
        F bed,stop;
#ifdef PERI_PACKED_SKY
        auto need=light>0;
        if(__builtin_popcount(need)<=8){
            // Pair sparse strike and midpoint rays in the same vector.
            auto pair=[&](F a,F b)->F{
                auto low=_mm512_maskz_compress_ps(need,a.v);
                auto high=_mm512_maskz_compress_ps(need,b.v);
                return _mm512_shuffle_f32x4(low,high,0x44);
            };
            V sites(pair(strike.x,middle.x),pair(strike.y,middle.y),pair(strike.z,middle.z));
            F range=hi(pair(reach,reach),len(sites));
            F h=f.level+evaluate<false>(f,sites,range,pair(area,area)).bed;
            bed=_mm512_maskz_expand_ps(need,h.v);
            stop=_mm512_maskz_expand_ps(need,_mm512_shuffle_f32x4(h.v,h.v,0xee));
        }else
#endif
        {
            bed=f.level+evaluate<false>(f,strike,hi(reach,len(strike)),area).bed;
            stop=f.level+evaluate<false>(f,middle,hi(reach,len(middle)),area).bed;
        }
        F target=bed+radius*.476f;
        F visible=smooth(-.59f,.24f,((h+target)*.5f-stop)/radius);
        V delta=offset+up*(target-h);
        F length2=dot(delta,delta);
        V aim=delta*(1/sqrtF(.000001f+length2));
        F angle=sat(dot(normal,aim)+.159f);
        F solidAngle=sq(radius)/(sq(radius)+length2);
        // Verify the queried source is still on the same hot seam.
        auto step=mineral::read(f,strike,area,index,0x68ac2dbdu,.38f*sill.value);
        F hitSource=smooth(.198f,.051f,absF(step.value+.038f+.179f*slag));
        direction=aim;omega=solidAngle;
        F fraction=angle*visible*hitSource*solidAngle*light;
        V tint=incandescent(1207.f+223.f*heat);
        indirect=tint*sqrtF(hi(0,fraction));
    }
    V tangent=cross(up,gradient)*(1/sqrtF(.003f+g2));
    return {direct,heat,edge*filter,indirect,direction,tangent,omega,second};
}
