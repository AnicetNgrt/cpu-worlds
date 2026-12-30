#pragma once
#include "habitat-elevation.hpp"
namespace peri::metropolis {
// A floor is one storey high, a tenancy three full glazing modules wide.
// The exterior is a cut through the occupied floor plan, so openings,
// room dividers, the flashings and their light all use the same address.
struct Reveal {
    F active=0,aperture=0,trim=0,lining=0,gasket=0,light=0;
    F dx=0,dy=0,depth=0,loggia=0,cut=0,rail=0,treatment=0;
    F clear=0,escape=1,flight=0;
    V fabric=V(0);
    F metal=0,rough=1;
    __attribute__((noinline)) void chart(const Elevation& site,const colonies::Surface& wall,
              F oldX,F oldY,F scale,F pitch,F field,F mu,F du,F dv,F unit,F id,
              F massive,V base,F metallic,F finish,F& glass){
        auto apply=(site.valid>.5f)&(massive>-.5f)&(wall.kind>2.5f)&(absF(wall.normal.y)<.953f)&(wall.extents.y>1.3f);
        if(!any(apply))return;
        active=mask(1.f,apply);
        const F u=frac(oldX),v=frac(oldY);
        F width=hi(.0007f,field/hi(.186f,mu));
        F scale0=hi(.05f,scale),h=hi(.05f,pitch);
        F style=site.style*.1875f;
        F seed=frac(id*(1.f/32768.f))*8192.f;
        F floor=floorF(oldY),bay=floorF(oldX/3);
        F zone=Elevation::dice(seed+78.71f,site.style+7.f);
        F family=Elevation::dice(seed*.4375f,77+style);
        F column=Elevation::dice(bay+seed*2.7f,site.style+7.f);
        F panel=Elevation::dice(floorF(oldX*.5f)+seed*.8321f,floor*2.3707f);
        F rank=Elevation::dice(bay+seed,floorF(oldY/3)+site.style*.931f);
        auto home=(absF(site.program-1.f)<.5f)|((site.program>6.5f)&(family>.57f));
        auto workshop=(site.program>3.5f)&(site.program<6.5f);
        auto heavy=massive>.5f;
        auto street=(floor<.5f)&((site.program<3.5f)|(site.program>6.5f))&(zone>.293f);
        auto gallery=(home|((column>.45f)&(zone>.814f)))&((mask(1.f,street)<.5f));
        auto ribbon=(((mask(1.f,heavy)<.5f))&((mask(1.f,gallery)<.5f)))|street;
        auto stepped=gallery&(column<.37f);
        auto solid=heavy&(column<sel(workshop,F(.381f),F(.197f)))&((mask(1.f,street)<.5f));
        F x=(frac(oldX*(1.f/3.f))-.5f)*3.f*scale0;
        F y=v*h;
        F edge=(1.5f*scale0)-absF(x);
        F sill=sel(home,.362f+.191f*family,.57f+.346f*family);
        sill=sel(workshop,.872f+.41f*family,sill);
        sill=sel(street,F(.147f),sel(ribbon,.264f+.137f*zone,sill));
        F slab=sel(ribbon,.344f+.471f*family,.446f+.386f*family);
        F piers=sel(ribbon,.044f+.144f*zone,.175f+.484f*zone);
        F wx=hi(.332f,1.5f*scale0-piers);
        F y0=hi(.041f,lo(sill,.412f*h));
        F y1=hi(y0+.31f,h-lo(slab,.412f*h));
        F inset=sel(gallery,.89f+.691f*family,.106f+.359f*massive);
        inset=lo(inset,hi(.084f,lo(wall.extents.z,wall.extents.x)*.42f));
        F reach=inset/hi(.126f,mu);
        F mx=x+du*reach,my=y+dv*reach;
        // Chamfered masonry edge, laid in courses. Loggias get a 1.07 m
        // balustrade in front of the glazing. The rail is independent of
        // the screen image and occludes a very different area in parallax.
        F corner=sel(heavy,.062f+.39f*family,.027f+.132f*family);
        F splay=sel(stepped,hi(0.f,y-(y1-.849f))*.744f,F(0));
        F outer=lo(wx-absF(x)-splay,lo(y-y0,y1-y));
        outer=lo(outer,.7071f*(wx-absF(x)+y1-y-corner));
        F rear=lo(wx-absF(mx)-.021f,lo(my-y0,y1-.04f-my));
        F spacing=sel(ribbon,F(.022f),F(.037f));
        F mullion=scale0*absF(frac(mx/scale0)-.5f)-spacing;
        F vent=lo(absF(my-(y1-.372f))-.023f,mullion);
        F bar=sel(((mask(1.f,ribbon)<.5f))|(zone>.61f),vent,mullion);
        F opening=lo(rear,bar);
        auto above=[&](F value){return sat(.5f+value/width);};
        auto band=[&](F value,float start,float end){return above(value-start)-above(value-end);};
        F rim=band(outer,-.058f,-.004f);
        F frame=above(outer)*mask(1.f,(mask(1.f,solid)<.5f));
        F lip=band(outer,-.184f,-.088f);
        F clearline=band(rear,-.027f,.009f);
        F railLine=mask(band(y,1.015f,1.077f)+band(y,.863f,.876f)*.561f,gallery);
        F railFace=mask(above(1.015f-y),gallery);
        F visible=frame*(1.f-.81f*railLine-.41f*railFace);
        F support=mask(1.f,(mask(1.f,solid)<.5f));
        F passage=visible*above(opening);
        F cover=smooth(1.23f,.23f,width);
        if(yard::Observatory::Opening::options()&2){
            F xu=x+2.f*du*reach,yv=y+2.f*dv*reach;
            F mouth=lo(wx-absF(xu)-splay,lo(yv-y0,y1-yv));
            mouth=lo(mouth,.7071f*(wx-absF(xu)+y1-yv-corner));
            F crossing=above(mouth);
            F average=sat(1.f-absF(du*reach)/hi(.001f,2.f*wx-absF(du*reach)))
                     *sat(1.f-absF(dv*reach)/hi(.001f,y1-y0-absF(dv*reach)));
            escape=mix(average,crossing,cover);
            flight=mask(reach,apply);
        }
        F projected=sat((2.f*wx-4*spacing-absF(du*reach))/(3.f*scale0))
                   *sat((y1-y0-.063f-absF(dv*reach))/h);
        F expected=projected*support*sel(gallery,F(.835f),F(.956f));
        F occupied=mix(expected,passage,cover);
        F area=smooth(1.18f,2.4f,field/scale0);
        occupied=mix(occupied,projected*sel(heavy,F(.737f),F(.961f)),area);
        F deck=above(lo(y-.052f,.13f-y));
        F hem=above(lo(h-.159f-y,y-h+.193f));
        F shoe=above(lo(y0-.061f-y,y-y0+.088f));
        F joint=above(.014f-lo(edge,h-y))+deck*.417f;
        // Swept stone and weathered metal are cut along the actual floor
        // joints. A recessed return darkens only the visible side of a bay.
        F wallGrain=Elevation::dice(floorF(oldX*.33333f)+seed,floorF(y/.318f)+17.f*floor);
        F dye=1.f+.227f*(zone-.5f)+.12f*(panel-.5f)+.116f*(wallGrain-.5f)*cover;
        F wallTone=sel(heavy,F(.844f),.31f+.591f*family);
        V limestone=mix(V(.343f,.324f,.287f),V(.546f,.527f,.461f),family);
        V cold=mix(V(.178f,.206f,.218f),V(.456f,.463f,.451f),family);
        V color=mix(cold,limestone,zone);
        color=sel(heavy,mix(color,base,.43f),color);
        fabric=color*(wallTone*dye*(1.f-.48f*sat(joint)*cover));
        trim=mask(sat(rim+lip*.17f+hem*.87f+deck*.48f+shoe*.617f+railLine)*cover,apply);
        lining=mask(hi(0.f,frame*(1.f-above(rear)))*cover,apply);
        gasket=mask(sat(clearline+frame*band(opening,-.066f,.008f))*cover,apply);
        F bevel=band(outer,-.124f,-.046f)-band(outer,-.046f,.008f);
        F rise=band(y,.026f,.055f)-band(y,.126f,.173f);
        F tilt=mask(bevel*cover*.465f,apply);
        dx=signCopy(1.f,x)*tilt*sat(2.f*absF(x)/wx);
        dy=signCopy(1.f,y-.5f*h)*tilt*sat(3.f*absF(v-.5f))+rise*.493f*cover;
        depth=mask(inset,apply);
        clear=mask(frame*above(rear),apply);
        rail=mask(sat(railLine+.372f*railFace)*cover*frame,apply);
        loggia=mask(visible,apply&gallery);
        cut=mask(visible,apply);
        aperture=mask(occupied,apply);
        glass=sel(apply,occupied,glass);
        metal=sel(heavy,metallic*.69f,.22f+.322f*zone);
        rough=sel(heavy,hi(.315f,finish),.34f+.146f*family);
        treatment=mask(family,apply);
        // Long, shielded tenant lights. Only public levels and occasional
        // refuge floors have this additional edge lighting.
        auto publicFloor=street|((frac((floor+3)*.125f)<.046f)&(zone>.519f));
        F lamp=band(y-y1,.048f,.094f);
        light=mask(lamp*above(edge-.481f)*cover,apply&publicFloor&((mask(1.f,solid)<.5f)));
    }
    void dress(F roomLight,V& n,V& paint,F& metallic,F& roughness,V& emit)const{
        auto apply=active>.5f;
        if(!any(apply))return;
        V rib=mix(V(.257f,.239f,.221f),V(.465f,.472f,.451f),treatment);
        V edge=mix(fabric,rib,trim);
        edge=mix(edge,V(.128f,.138f,.151f),sat(lining*.63f+gasket));
        edge=edge*(1-.577f*lining-.415f*gasket);
        V tangent=unitOrZero(cross(n,V(0,1,0)));
        V uplift=cross(tangent,n);
        n=sel(apply,unitOrZero(n+tangent*dx+uplift*dy),n);
        F ht=mask(1.f-aperture,apply);
        edge=mix(edge,V(.123f,.148f,.151f),rail);
        paint=mix(paint,edge,ht);
        metallic=mix(metallic,mix(metal,F(.752f),trim),ht);
        roughness=mix(roughness,mix(rough,F(.266f),trim),ht);
        roughness=mix(roughness,.093f+.043f*treatment,aperture);
        emit=emit+V(1.133f,.746f,.436f)*mask(light*roomLight,apply);
    }
};
}
