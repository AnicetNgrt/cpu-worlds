#pragma once
#include "habitat-elevation.hpp"
namespace peri::metropolis {
// Only the fully surveyed building sections carry the extra bit. It is
// independent of ID, district, occupancy, and program. A slab, lift casing
// or shear wall can never be reclassified as a lit row of glass windows.
struct Cladding {
    static unsigned options(){
        static const unsigned field=[](){
            const char* e=std::getenv("PERI_CLADDING");
            return e?unsigned(std::atoi(e))&15u:15u;
        }();return field;
    }
    static auto member(const colonies::Surface& s){
        return Elevation::tagged(s)&(frac(s.origin)>.25f);
    }
    static V coating(F code,F wear){
        V w=mix(V(.899f,.814f,.682f),V(.838f,.907f,.906f),wear);
        w=sel(code>.221f,mix(V(.924f,.64f,.38f),V(.738f,.317f,.207f),wear),w);
        w=sel(code>.387f,mix(V(.153f,.284f,.309f),V(.381f,.62f,.591f),wear),w);
        w=sel(code>.556f,mix(V(.593f,.691f,.779f),V(.241f,.347f,.451f),wear),w);
        w=sel(code>.716f,mix(V(.798f,.816f,.762f),V(.625f,.574f,.48f),wear),w);
        w=sel(code>.893f,mix(V(.134f,.142f,.164f),V(.434f,.451f,.46f),wear),w);
        return w;
    }
    // Densities belong to the glazing stack, before Fresnel, independent
    // of star intensity and of which renderer saw the opening.
    static V filter(F code,F density){
        V tint=mix(V(.581f,.863f,1.f),V(.523f,.967f,.821f),code);
        tint=sel(code>.73f,V(1.f,.836f,.543f),tint);
        tint=sel(code<.19f,V(.941f,.959f,.937f),tint);
        return mix(V(1),tint,density);
    }
    static inline void order(const colonies::Surface& s,F type,F district,F& width){
        F u=Elevation::dice(district,189.f);
        F span=2*sel(absF(s.normal.x)>.64f,s.extents.z,s.extents.x);
        F ideal=width*(.843f+.514f*u);
        ideal=sel(absF(type-float(vertical))<.5f,1.039f+.392f*u,ideal);
        ideal=sel(absF(type-float(galleria))<.5f,2.247f+1.232f*u,ideal);
        ideal=sel(absF(type-float(waterglass))<.5f,2.157f+1.132f*u,ideal);
        F bays=hi(1,floorF(.5f+span/hi(.22f,ideal)));
        width=sel(member(s)&(s.kind<3.5f),hi(.733f,lo(3.21f,span/bays)),width);
    }
    static __attribute__((noinline)) void dress(const colonies::Surface& s,const Elevation& plot,
            F id,F material,F glass,V& paint,V& emit,F& metal,F& rough){
        auto use=member(s);
        if(!any(use))return;
        auto is=[&](int mat){return absF(material-float(mat))<.5f;};
        auto stone=use&((material<9.5f)|is(tiles)|is(roof)|is(vent));
        auto opening=use&((material>9.5f)&(material<16.5f)|is(skylight)|is(meeting));
        F family=Elevation::dice(plot.style,308.f);
        F serial=frac(id*(1.f/32768.f))*8192.f;
        F variation=Elevation::dice(serial,plot.style+2.31f);
        F finish=Elevation::dice(171.f+plot.style,193.f+material);
        V glaze=coating(family,.319f*finish+.681f*variation);
        if((options()&2)&&any(stone)){
            auto over=is(basalt)|is(brick)|is(limestone);
            auto cast=is(limestone)|is(tiles);
            auto top=absF(s.normal.y)>.97f;
            V oxide=mix(V(.388f,.205f,.104f),V(.806f,.596f,.35f),variation);
            V mineral=mix(V(.539f,.511f,.451f),V(.926f,.904f,.816f),finish);
            V earthen=mix(V(.412f,.313f,.246f),V(.799f,.619f,.491f),variation);
            V mill=mix(V(.284f,.321f,.374f),V(.619f,.661f,.684f),variation);
            V ash=mix(V(.171f,.167f,.162f),V(.365f,.377f,.341f),variation);
            V alloy=sel(is(iron)|is(gunmetal),mix(mill,glaze,smooth(.13f,.61f,family)),glaze);
            V stoneType=sel(cast,mineral,sel(is(brick),earthen,sel(is(basalt),ash,
                       sel(is(rust),oxide,sel(is(obsidian),mill*.461f,alloy)))));
            F mixTone=sel(is(vent),F(.183f),sel(over,F(.672f),F(.806f)));
            V panel=mix(paint,stoneType,mixTone);
            // A single set of storey-aligned joints and wear gradients
            // lives in skins::Works. This stage owns the district palette.
            F frost=sel(top,F(.069f),F(.008f));
            panel=mix(panel,V(.571f,.545f,.492f),frost);
            paint=sel(stone,panel,paint);
            metal=sel(stone,sel(over|cast,F(.019f),sel(is(enameled),F(.061f),.443f+.34f*finish)),metal);
            F gloss=sel(over|cast,.556f+.194f*finish,.311f+.073f*variation);
            rough=sel(stone,gloss,rough);
        }
        if((options()&4)&&any(opening)){
            F pane=mask(sat(glass),opening);
            F address=Elevation::dice(plot.style+53.54f,71.f);
            V transmission=filter(address,.713f+.201f*variation);
            V maskColor=coating(family,variation);
            V glassColor=mix(paint,transmission*(.378f+.143f*variation),.428f);
            paint=sel(opening,mix(mix(paint,maskColor,.79f),glassColor,pane),paint);
            metal=sel(opening,mix(.251f+.29f*variation,.072f,pane),metal);
            rough=sel(opening,mix(.337f+.118f*variation,.066f+.054f*finish,pane),rough);
            // A lamp behind green or bronze glass is filtered by the
            // same panel on primary and reflected paths.
            F temperature=Elevation::dice(plot.style+31.f,281.75f);
            V lamp=sel(temperature>.61f,V(.86f,1.053f,1.199f),V(1.047f,1.018f,.962f));
            emit=emit*mix(V(1),transmission*lamp,pane);
        }
    }
};
}
