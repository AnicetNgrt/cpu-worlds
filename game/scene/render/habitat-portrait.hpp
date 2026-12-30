#pragma once
#include "habitat-craft.hpp"
#include "metal.hpp"
namespace peri::metropolis {
// A garment is cut from three coaxial panels. Sewing the placket, yoke,
// retroreflective tape and lapel in their native curved charts keeps
// seams flush with the body in every pose, at every viewing angle.
inline void tailoring(const colonies::Surface& s,F mark,F id,F size,V& color,F& metal,F& rough){
    auto cloth=(mark>6.5f)&(mark<12.5f);
    auto work=mark>9.5f;
    auto close=cloth&(size<.061f);
    if(!any(close))return;
    V h=s.extents,p=s.coordinates;
    F x=p.x/hi(.001f,h.x),y=p.y/hi(.001f,h.y);
    F u=absF(x);
    F panel=sel(work,mark-10.f,mark-7.f);
    auto chest=absF(panel-1.f)<.5f;
    auto front=s.normal.z>0.f;
    auto seam=[&](F d,float w){
        return sat((w-absF(d))/size+.5f)*lo(1.f,(2.f*w)/size);
    };
    F dye=frac(.6180339f*id);
    auto zip=front&(work|(dye>.36f))&(panel<1.5f);
    auto crossed=(dye>.74f)&(mark<9.5f);
    F opening=sel(crossed,.032f,F(0));
    F chain=mask(seam(p.x-opening,.0035f),zip);
    F bindings=mask(seam(p.x-opening-.007f,.0018f),zip);
    F lapel=seam((u-.39f-.24f*y)*h.x,.018f);
    F shawl=seam((x-.27f-.17f*y)*h.x,.021f);
    F neck=seam((y-.311f-2.27f*sq(x))*h.y,.013f);
    F flap=mask(sel(crossed,shawl,sel(work|(dye>.36f),lapel,neck)),front&(panel>1.5f));
    F belt=mask(seam((y-.614f)*h.y,.019f),(panel<.5f)&work);
    F strap=mask(seam((u-.593f)*h.x,.016f),work&(panel>.5f)&(u<.817f));
    F tape=mask(seam((y+.47f)*h.y,.021f),work&chest);
    F piping=mask(seam((u-.78f)*h.x,.0037f),chest&(work|(dye>.634f)));
    F pocket=mask(seam((y-.38f)*h.y,.006f),front&chest&(dye>.321f)&
                        (absF(x-.417f)<.184f));
    F binding=mask(seam((y+.866f)*h.y,.011f),(panel<.5f)&(dye<.36f));
    F trim=hi(hi(bindings,.811f*pocket),piping);
    F reflect=lo(1.f,hi(strap,tape)*(1.f-chain));
    F available=mask(smooth(.061f,.022f,size),close);
    V base=color*(1.f-.31f*flap-.55f*belt-.426f*chain-.214f*binding);
    base=mix(base,mix(V(.671f,.537f,.371f),V(.803f,.822f,.776f),dye),.44f*trim);
    base=mix(base,V(.849f,.894f,.827f),reflect);
    color=mix(color,base,available);
    metal=mix(metal,F(.267f),available*reflect);
    rough=mix(rough,F(.313f),available*reflect);
}
// Wide, signed page tags carry one shutter sample. Keep the 13 bits of
// expression separate from complexion and hair. Neither passage through
// glass nor the second worker of a split image re-samples the clock.
inline bool hasPortrait(F region){
    return any(((region>-.5f)&(region<4.5f))|((region>31.5f)&(region<8223.5f)));
}
inline void portrait(const colonies::Surface& s,F id,F region,F size,
                     V& n,V& paint,F& metallic,F& rough){
    auto salt=[&](int k){return rand(xori(toI(id),ivec(k)));};
    auto shell=(region>31.5f)&(region<8223.5f);
    auto marked=((region>-.5f)&(region<4.5f))|shell;
    auto hair=(region>.5f)&(region<1.5f);
    F weight=salt(4917),melanin=salt(94051);
    V skin=mix(V(.319f,.192f,.135f),V(.923f,.713f,.598f),weight);
    skin=mix(skin,V(.681f,.368f,.225f),.21f*salt(9842));
    V fibre=mix(V(.082f,.063f,.059f),V(.613f,.406f,.196f),sq(melanin));
    fibre=mix(fibre,V(.754f,.722f,.687f),smooth(.864f,.977f,salt(8123)));
    V tint=sel(hair,fibre,skin);
    tint=sel((region>1.5f)&(region<2.5f),skin*V(.754f,.455f,.439f),tint);
    tint=sel((region>2.5f)&(region<3.5f),V(.814f,.785f,.738f),tint);
    tint=sel((region>3.5f)&(region<4.5f),V(.099f,.069f,.057f),tint);
    F gloss=sel(hair,.584f,.626f);
    if(any(hair&(size<.008f))){
        F locks=s.coordinates.x*394.f+s.coordinates.z*278.f;
        F waves=sine(locks+3.1f*sine(37.f*s.coordinates.y+id));
        F strand=sine(locks*3.86f+waves);
        tint=tint*(1.f+mask(.114f*waves*smooth(.008f,.002f,size)+.103f*strand*smooth(.003f,.0006f,size),hair));
    }
    auto face=shell&(s.normal.z>.042f)&(size<.055f);
    if(any(face)){
        // The paraboloid chart removes the varying radius at each
        // height. The two eyes stay on the curved face even in profile.
        V p=s.coordinates,half=s.extents;
        F x=p.x/hi(.001f,half.x),y=p.y/hi(.001f,half.y),u=absF(x);
        F pixel=hi(.004f,size/hi(.001f,half.y));
        auto cover=[&](F d){return sat(.5f-d/pixel);};
        auto spot=[&](F x,F y){return sq(sat(1.f-sq(x)-sq(y)));};
        F code=hi(0.f,region-32.f);
        F bits=floorF(code*(1.f/16.f)),blink=(code-16.f*bits)*(1.f/15.f);
        F look=floorF(bits*(1.f/8.f)),part=(bits-8.f*look)*(1.f/7.f);
        F vertical=floorF(look*(1.f/16.f));
        F horizontal=look-16.f*vertical;
        F ex=u-(.394f+.034f*salt(7931));
        F ey=y-(.406f+.032f*salt(7139))-.056f*ex;
        F orbit=spot(ex*3.21f,ey*4.77f);
        F cheek=spot((u-.51f)*2.65f,(y-.058f)*2.71f);
        F hollow=spot((u-.69f)*3.1f,(y+.251f)*2.71f);
        F chin=spot(x*3.01f,(y+.746f)*6.f);
        F jaw=1.f-smooth(-.52f,-.21f,y+.381f*u);
        F stubble=smooth(.716f,.902f,salt(6417))*jaw;
        F side=smooth(.666f,.991f,u);
        V albedo=skin*(1.f-.237f*orbit-.092f*hollow-.091f*side+.042f*chin);
        albedo=mix(albedo,albedo*V(1.052f,.904f,.863f),cheek);
        albedo=mix(albedo,fibre,.341f*stubble);
        F brow=.632f+.059f*salt(357)+.044f*part-.892f*sq(ex)-.118f*ex;
        F browLine=y-brow;
        F browWidth=(.036f+.017f*salt(139))*sat(1.f-sq(ex*3.59f));
        F stroke=cover(absF(browLine)-browWidth)*cover(absF(ex)-.273f);
        albedo=mix(albedo,fibre*.62f,stroke);
        F shape=sat(1.f-sq(ex*5.012f));
        F opening=(1.f-blink)*shape;
        F upper=.068f*opening-.015f*blink;
        F lower=-.046f*opening-.015f*blink;
        F lid=cover(absF(ey-upper)-.015f)*cover(absF(ex)-.21f);
        F curve=cover(absF(ey-upper-.038f)-.006f)*cover(absF(ex)-.177f);
        F white=cover(hi(hi(ey-upper,lower-ey),absF(ex)-.198f))*(1.f-blink);
        F gazeX=ex-signCopy(1.f,x)*((horizontal-7.5f)*.0063f);
        F gazeY=ey+.017f-.011f*vertical;
        F irisRadius=sqrtF(sq(gazeX)+sq(gazeY*1.07f));
        V iris=mix(V(.236f,.139f,.083f),V(.185f,.321f,.319f),smooth(.66f,.951f,salt(8041)));
        V eye=mix(V(.83f,.789f,.719f),iris,cover(irisRadius-.078f));
        eye=mix(eye,V(.044f,.03f,.027f),cover(irisRadius-.042f));
        albedo=mix(albedo,eye*(.731f+.261f*sat(.5f-7.f*ey)),white);
        albedo=albedo*(1.f-.672f*lid-.203f*curve);
        F upperLip=.068f+.031f*spot((u-.12f)*13.f,F(0));
        F border=sat(1.f-sq(x*2.822f));
        F line=y+.406f-.019f*salt(142)-.044f*sq(x*2.822f);
        F gap=part*.092f;
        F lip=cover(hi(line-upperLip*border,-line-(.083f+gap)*border))*cover(u-.357f);
        V lips=mix(skin*V(.926f,.579f,.567f),skin*V(1.047f,.719f,.696f),smooth(.016f,-.033f,line));
        albedo=mix(albedo,lips,lip);
        F mouth=cover(hi(line-.008f*border,-line-(gap+.012f)*border))*cover(u-.342f);
        albedo=mix(albedo,skin*V(.281f,.136f,.122f),mouth);
        F detail=mask(smooth(.036f,.009f,size),face);
        tint=mix(tint,albedo,detail);
        gloss=mix(gloss,.553f-.328f*white-.067f*lip,detail);
        // Keep the eye highlight in the same light field as the bridge
        // of the nose. Local convexity is part of the shading normal.
        V tangent=unitOrZero(cross(V(0,1,0),n));
        V up=cross(n,tangent);
        F nx=signCopy(1.f,x)*(.174f*cheek-.186f*orbit+white*gazeX*3.67f);
        F ny=-.134f*orbit+.157f*cheek-.083f*chin+white*gazeY*4.92f+lip*line*2.94f;
        n=sel(face,unitOrZero(n+(tangent*nx+up*ny)*detail),n);
    }
    paint=sel(marked,tint,paint);
    metallic=sel(marked,F(.011f),metallic);
    rough=sel(marked,gloss,rough);
}
}
