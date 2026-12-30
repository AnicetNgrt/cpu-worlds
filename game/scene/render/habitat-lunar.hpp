#pragma once
#include "habitat-alloy.hpp"
namespace peri::metropolis {
// Close-up pressure seals are functional parts, with replaceable shield
// panels over a pressure skin. Dimensions below are in metres, including
// the repeating cell and recess spacings. Never index by screen position.
namespace lunar {
struct Optics {
    F size;
    F lines(F u,float step,float thickness)const{
        F d=(frac(u*(1.f/step)+.5f)-.5f)*step;
        F fine=sat((.5f*thickness-absF(d))/size+.5f)*lo(1,thickness/size);
        return mix(fine,thickness/step,smooth(.25f*step,.94f*step,size));
    }
    static F dice(F a,F b){return yard::Finish::dice(a,b);}
    __attribute__((noinline)) void apply(const colonies::Surface& s,V& paint,V& emit,V& n,
                                         F& metal,F& rough,F& glass,F id,F skin,F incidence){
        V p=s.coordinates,half=s.extents;
        auto top=absF(s.normal.y)>.97f;
        auto side=absF(s.normal.x)>.64f;
        auto is=[&](int mat){return absF(skin-float(mat))<.5f;};
        auto marked=[&](int mat){return absF(s.origin-float(mat))<.5f;};
        F u=sel(side,p.z,p.x);
        F v=sel(top,p.z,p.y),rise=p.y+half.y;
        F xEdge=half.x-absF(p.x),zEdge=half.z-absF(p.z),yEdge=half.y-absF(p.y);
        F edge=lo(sel(top,zEdge,yEdge),sel(side,zEdge,xEdge));
        auto settle=is(tiles)|is(enameled)|is(limestone)|is(iron)|is(basalt)|is(gunmetal);
        if(any(settle)){
            F freq=dice(floorF(u*.625f)+id,floorF(v*.834f));
            F fine=dice(u*134.f,v*111.f)-.5f;
            F seal=hi(lines(u,1.6f,.027f),lines(v,1.2f,.026f));
            F band=hi(lines(absF(u)-.042f,1.6f,.021f),lines(absF(v)-.042f,1.2f,.023f));
            F rim=smooth(.109f,.02f,edge);
            F screw=hi(lines(u-.083f,1.6f,.032f)*lines(v,.3f,.032f),
                       lines(u,.4f,.032f)*lines(v-.096f,1.2f,.032f));
            F crease=.014f*sine(v*33.f+u*27.f)+.02f*sine(v*22.f-u*21.f);
            F wrinkle=crease*smooth(.163f,.029f,size);
            F lamina=dice(id+109,floorF(v*.42f));
            F scratched=lines(u+wrinkle,.84f,.021f)*lines(v,2.1f,1.679f)*smooth(.2f,.074f,size);
            F mount=rim*.136f+.146f*band+.16f*screw;
            F gain=.991f+.096f*(freq-.5f)+.048f*(lamina-.5f)
                     +.103f*fine*smooth(.02f,.003f,size)-.47f*seal-.212f*rim+.41f*mount;
            V tiled=paint*(gain+.109f*scratched);
            tiled=mix(tiled,V(.169f,.167f,.16f),screw*.718f);
            F tag=lines(u+.217f,4.8f,.489f)*lines(v-.21f,3.6f,.219f);
            F code=lines(u,.048f,.031f);
            tiled=mix(tiled,mix(V(.394f,.374f,.327f),V(.848f,.826f,.723f),code),tag*.709f);
            paint=sel(settle,tiled,paint);
            metal=sel(settle,sat(metal+mount),metal);
            rough=sel(settle,sat(rough+rim*.23f-.033f*freq),rough);
        }
        // Layered fill between the pressure shell and its segmented erosion
        // shields. Coarse rocks read through the compaction ribs at the foot.
        if(any(is(visor))){
            F gradient=smooth(.08f,.99f,rise);
            F panel=lines(u,1.431f,.039f);
            V tint=mix(V(.038f,.137f,.178f),V(.199f,.348f,.4f),gradient);
            paint=sel(is(visor),tint,paint);
            metal=sel(is(visor),F(.47f),metal);
            rough=sel(is(visor),F(.188f),rough);
            glass=sel(is(visor),F(.84f),glass);
            emit=sel(is(visor),V(.081f,.137f,.177f)*(.522f+.287f*gradient-.316f*panel),emit);
        }
        if(any(is(moss)|marked(ore))){
            F a=dice(u*1.31f+id,v*1.43f);
            F b=dice(u*11.41f,v*10.79f+id);
            F c=dice(u*141.67f,v*124.11f);
            F grain=.917f+.253f*(a-.5f)+.313f*(b-.5f)*smooth(.33f,.027f,size)
                   +.413f*(c-.5f)*smooth(.038f,.004f,size);
            F channel=lines(v,.328f,.083f);
            F tile=lines(u,1.78f,.072f);
            V stone=mix(V(.293f,.267f,.249f),V(.512f,.468f,.442f),a*.39f+b*.44f+.1f);
            paint=sel(is(moss),stone*(grain*(1-.18f*channel-.13f*tile)),paint);
            paint=sel(marked(ore),stone*grain*.75f,paint);
            metal=sel(is(moss)|marked(ore),F(.048f),metal);
            rough=sel(is(moss)|marked(ore),F(.971f),rough);
        }
        // A flexible gold cover belongs to the outpost kit. Addressed
        // street hardware and public halls use rigid bronze. Their joints
        // and polish already follow the fabricated section.
        auto wrapGold=is(bronze)&(s.origin<4194304.f);
        if(any(wrapGold)){
            F A=sine(u*19.68f+2.2f*sine(v*7.7f)+1.2f*sine(u*14.f+v*21.f));
            F B=sine(19.2f*v-24.6f*u+.68f*sine(14.9f*u+41.f*v));
            F wrinkles=(A*.186f+B*.151f)*smooth(.18f,.035f,size);
            F wrap=hi(lines(v,.789f,.039f),lines(u,1.304f,.033f));
            V gold=V(.925f,.647f,.269f)*(1.02f+wrinkles-.291f*wrap);
            paint=sel(wrapGold,gold,paint);
            n=sel(wrapGold,unitOrZero(n+cross(n,V(.381f,.737f,-.351f))*(.802f*wrinkles)),n);
            metal=sel(wrapGold,F(.798f),metal);
            rough=sel(wrapGold,.317f+.086f*wrap,rough);
        }
        // The large and roof-mounted collectors share the same cell pitch.
        if(any(is(meeting))){
            F x=sel(top,p.x,u),y=sel(top,p.z,v);
            F panel=dice(floorF(x*.7143f),floorF(y*.9524f));
            F cells=dice(floorF(x*5.7143f),floorF(y*5.7143f));
            F cutoff=smooth(.261f,.023f,size);
            F grid=hi(lines(x,.175f,.0046f),lines(y,.175f,.0045f));
            F tab=hi(lines(x,1.4f,.035f),lines(y,1.05f,.029f));
            F bus=lines(x+.0875f,.0875f,.0027f);
            F cool=panel*.76f+.24f*incidence;
            V panelColor=mix(V(.069f,.08f,.184f),V(.146f,.218f,.341f),cool);
            panelColor=panelColor*(.933f+.191f*(cells-.5f)*cutoff);
            panelColor=mix(panelColor,V(.758f,.724f,.629f),.68f*tab+.223f*grid+.151f*bus);
            paint=sel(is(meeting),panelColor,paint);
            emit=sel(is(meeting),V(0),emit);
            metal=sel(is(meeting),F(.396f),metal);
            rough=sel(is(meeting),F(.241f),rough);
            glass=sel(is(meeting),F(.267f),glass);
        }
        if(any(is(highway)|is(footway))){
            F tread1=lines(absF(p.x)-2.34f,1.462f,.579f);
            F guides=lines(p.x,47.f,.088f)*lines(p.z,3.21f,1.92f);
            F texture=lines(p.z,.117f,.017f);
            F bands=lines(absF(p.x)-4.481f,32.f,.092f);
            F slabs=hi(lines(p.z,5.2f,.036f),lines(p.x,2.41f,.021f));
            V base=V(.276f,.261f,.249f)*(.937f+.167f*tread1+.03f*texture-.241f*slabs);
            paint=sel(is(highway)&top,mix(base,V(.874f,.729f,.471f),hi(guides,bands)*.81f),paint);
            F join=hi(lines(u,1.3f,.022f),lines(v,2.6f,.023f));
            F grating=hi(lines(u+.7f,.092f,.018f),lines(v,.109f,.015f));
            F color=.97f-.29f*join-.146f*grating;
            F access=lines(p.z,7.8f,.263f)*lines(p.x,.534f,.212f);
            paint=sel(is(footway)&top,mix(paint*color,V(.808f,.589f,.302f),access*.914f),paint);
        }
        if(any(s.origin< -32119.f)){
            F r=sqrtF(p.x*p.x+p.z*p.z);
            F arg=yard::azimuth(p.z,p.x);
            F ring=lines(r-.267f,.648f,.026f);
            F seal=lines(r-.048f,.141f,.009f);
            F bolts=lines(arg,.2617994f,.032f)*lines(r-1.42f,2.86f,.067f);
            V white=V(.823f,.807f,.751f)*(1.f-.511f*ring-.093f*seal-.736f*bolts);
            paint=sel(marked(hatch),white,paint);
            F vent=lines(v,.066f,.024f);
            F brace=lines(u,.481f,.06f);
            V grille=mix(V(.044f,.054f,.063f),V(.471f,.49f,.527f),hi(vent,brace));
            paint=sel(marked(ventilator),grille,paint);
            F rib=lines(arg,.2617994f,.099f);
            F spiral=lines(arg+.551f*absF(p.y),.1308997f,.026f);
            paint=sel(marked(tread),V(.234f,.23f,.222f)*(1.f+.26f*rib-.711f*spiral),paint);
            F stripe=lines(u+v*.83f,.751f,.345f);
            paint=sel(marked(caution),mix(V(.172f,.159f,.15f),V(.934f,.646f,.139f),stripe),paint);
            paint=sel(marked(visorLens),V(.061f,.128f,.153f),paint);
            glass=sel(marked(visorLens),F(.92f),glass);
            rough=sel(marked(visorLens),F(.143f),rough);
            metal=sel(marked(visorLens),F(.671f),metal);
            emit=sel(marked(visorLens),V(.119f,.154f,.159f),emit);
        }
    }
};
}
}
