#pragma once
#include "parts.hpp"
#include "habitat-crew.hpp"
#include "habitat-portrait.hpp"
#include "habitat-emitters.hpp"
#include "habitat-roadglass.hpp"
#include "habitat-alloy.hpp"
#include "habitat-lunar.hpp"
#include "habitat-elevation.hpp"
#include "habitat-pressure.hpp"
#include "habitat-reveal.hpp"
#include "habitat-vitrine.hpp"
#include "habitat-inlay.hpp"
#include "habitat-graft.hpp"
#include "habitat-cladding.hpp"
#include "habitat-weathering.hpp"
#include "metro-cabin.hpp"
#include "metro-flux.hpp"
namespace peri::metropolis {
struct Coatings {
    // All material keys are integer codes in [0,63]. Resolve their
    // five scalar properties directly, including on mixed fabric packets.
    alignas(64) float r[64]{},g[64]{},b[64]{},metal[64]{},rough[64]{};
    constexpr void set(int k,float x,float y,float z,float m=.23f,float a=.49f){
        r[k]=x;g[k]=y;b[k]=z;metal[k]=m;rough[k]=a;
    }
    constexpr Coatings(){
        for(int i=0;i<64;i++)set(i,.734f,.739f,.728f,.131f,.589f);
        set(limestone,.763f,.724f,.639f,.011f,.664f);
        set(brick,.613f,.321f,.193f,.012f,.724f);
        set(gunmetal,.196f,.222f,.249f,.63f,.389f);
        set(enameled,.902f,.911f,.913f,.046f,.314f);
        set(bronze,.801f,.564f,.321f,.78f,.326f);
        set(rust,.642f,.326f,.177f,.2f,.631f);
        set(iron,.327f,.371f,.401f,.631f,.414f);
        set(basalt,.159f,.174f,.184f,.011f,.694f);
        set(patina,.134f,.386f,.349f,.381f,.671f);
        set(obsidian,.041f,.058f,.077f,.459f,.356f);
        set(tiles,.836f,.817f,.766f,.046f,.3f);
        set(heartwood,.646f,.382f,.208f,.008f,.377f);
        set(footway,.487f,.477f,.461f,.02f,.716f);
        set(highway,.196f,.191f,.187f,.071f,.714f);
        set(track,.349f,.382f,.41f);
        set(tarmac,.271f,.301f,.318f,.148f,.741f);
        set(roof,.319f,.353f,.356f,.291f,.621f);
        set(vent,.347f,.36f,.371f,.532f,.382f);
        set(moss,.224f,.356f,.124f);
        set(saffron,.834f,.448f,.041f);
        set(piston,.432f,.465f,.482f,.783f,.31f);
        set(buried,.037f,.047f,.067f);
        set(railing,.316f,.348f,.392f,.669f,.283f);
        set(cotton,.797f,.808f,.779f,.016f,.849f);
        set(reinforce,.369f,.39f,.39f,.083f,.79f);
        set(reflector,.869f,.91f,.85f,.3f,.23f);
        set(highViz,.827f,.271f,.097f,.092f,.63f);
        set(ocher,.983f,.611f,.134f,.071f,.733f);
        set(legwear,.147f,.193f,.258f,.03f,.77f);
        set(band,.227f,.241f,.244f,.14f,.589f);
        set(sleeve,.044f,.36f,.457f,.074f,.73f);
        set(visor,.032f,.104f,.151f,.51f,.134f);
        set(visorGold,.536f,.32f,.107f,.813f,.093f);
        set(seal,.067f,.077f,.083f,.06f,.721f);
        set(harness,.146f,.134f,.112f,.114f,.79f);
        set(visorRim,.132f,.137f,.149f,.281f,.274f);
        set(tag,.837f,.84f,.741f,.171f,.479f);
        set(glove,.681f,.687f,.699f,.087f,.718f);
        set(boots,.137f,.142f,.139f,.043f,.712f);
        set(visorHead,.838f,.843f,.834f,.134f,.341f);
        set(lacing,.238f,.201f,.147f,.073f,.67f);
        set(polymer,.731f,.753f,.769f,.27f,.407f);
        set(visorCollar,.773f,.719f,.571f,.677f,.34f);
        set(visorPort,.33f,.377f,.397f,.759f,.419f);
        set(carry,.863f,.371f,.053f,.225f,.529f);
        set(toolSteel,.556f,.567f,.561f,.696f,.428f);
    }
    static F load(I index,const float* src){
#ifdef __AVX512F__
        return F(_mm512_i32gather_ps(index,src,4));
#else
        return F(_mm512_i32gather_ps(src,index,4));
#endif
    }
    V tint(I index)const{return V(load(index,r),load(index,g),load(index,b));}
};
inline constexpr Coatings coatings;
inline Vec bouncePigment(int skin){
    unsigned i=unsigned(skin)&63;
    float loss=1.f-coatings.metal[i];
    return Vec{loss*coatings.r[i]*coatings.r[i],loss*coatings.g[i]*coatings.g[i],
               loss*coatings.b[i]*coatings.b[i]};
}
struct Glaze {
    bool coast=false;
    int world=1;
    const yard::PlanetLight* moons=nullptr;
    const yard::paths::Scene* scene=nullptr;
    const yard::paths::BounceMap* map=nullptr;
    int x=0,y=0;
    const Lanterns* area=nullptr;
    const Causeway* roads=nullptr;
    F size=.002f;
    const metro::RailLight* carriage=nullptr;
    struct Street {
        const void* owner;
        V (*collect)(const void*,Metal&,V,F,F,bool);
        F lots;
        bool low;
        F (*service)(const void*,V,F,F,bool,F)=nullptr;
    };
    const Street* street=nullptr;
    F lines(F u,float step,float thickness)const{
        F d=(frac(u*(1.f/step)+.5f)-.5f)*step;
        F fine=sat((.5f*thickness-absF(d))/size+.5f)*lo(1,thickness/size);
        return mix(fine,thickness/step,smooth(.25f*step,.94f*step,size));
    }
    static F dice(F a,F b){return yard::Finish::dice(a,b);}
    IN_GLAZE V shade(const colonies::Surface& s,V d,F footprint,F visibility,bool incident=false,const yard::paths::Contact* bounce=nullptr)
#ifdef PART_GLAZE
    {
        V p=s.coordinates,half=s.extents,n=unitOrZero(s.n);
        F code=hi(0,s.skin-1),id=floorF(code*(1.f/64.f)),skin=code-id*64;
        // The world normal faces the viewer on either side of the glass.
        const bool optic=moons&&bool(moons->survey)&&yard::Observatory::pane();
        F incidence=hi(.04f,-dot(n,d));
        size=hi(.00037f,footprint)*lo(4.21f,1/hi(.242f,incidence));
        auto is=[&](int mat){return absF(skin-float(mat))<.5f;};
        auto top=absF(s.normal.y)>.97f;
        auto side=absF(s.normal.x)>.64f;
        F u=sel(side,p.z,p.x);
        F v=sel(top,p.z,p.y),rise=p.y+half.y;
        // A box ceiling is exactly on the low face of its local Y slab.
        // Reconstructing that coordinate from a long ray can straddle
        // zero and exchange the lamp and blind addresses of whole rooms.
        rise=sel(top&(s.kind<.5f),half.y*(1.f+s.normal.y),rise);
        F trim=s.bevel;
        const auto frontage=Elevation::tagged(s);
        const bool block=any(frontage);
        Elevation plot;
        if(block){
            plot.read(s,size,u);
            plot.pressure=world==2;
        }
        I materialIndex=toI(lo(63,hi(0,skin)));
        V paint=coatings.tint(materialIndex);
        F metallic=Coatings::load(materialIndex,coatings.metal);
        F rough=Coatings::load(materialIndex,coatings.rough);
        F blend=dice(id,81.);
        V emit(0);
        const float unitFace=moons?moons->watch.unitFace:1.f;
        const float unitPower=moons?moons->watch.unitPower:1.f;
        auto suited=skin>39.5f;
        if(any(suited)){
            const auto body=(s.origin>5299999.5f)&(s.origin<5308223.5f);
            F mark=sel(body,s.origin-5300000.f,-33000.f-s.origin);
            auto dyed=(absF(mark-17.f)<.5f)|((mark>6.5f)&(mark<9.5f));
            auto fabric=suited&((skin<47.5f)|is(glove)|is(harness)|is(boots))&
                        ((mark<-.5f)|((mark>6.5f)&(mark<19.5f)));
            if(any(dyed)){
                // Plant dyes share reflected light with their surroundings.
                // Keep one coherent pigment over all panels of the garment.
                F hue=dice(id,431.f);
                V blue=mix(V(.111f,.186f,.277f),V(.168f,.454f,.481f),sat(3.f*hue));
                V clay=mix(V(.512f,.174f,.133f),V(.761f,.478f,.213f),sat(3.f*hue-1.f));
                V leaf=mix(V(.191f,.301f,.198f),V(.461f,.313f,.39f),sat(3.f*hue-2.f));
                V ink=sel(hue<.333f,blue,sel(hue<.667f,clay,leaf));
                V linen=mix(ink,V(.847f,.783f,.642f),sq(dice(id,841.f))*.768f);
                paint=sel(dyed,linen,paint);
                metallic=sel(dyed,.016f,metallic);
                rough=sel(dyed,.856f,rough);
            }
            tailoring(s,mark,id,size,paint,metallic,rough);
            if(any(fabric&(size<.036f))){
                // Long folds follow the grain of the garment. Bend a
                // single warp with the panel instead of crossing two
                // sets of equally weighted creases into a dimple grid.
                F phase=id*.317f;
                F grain=26.f*u+3.1f*v+phase+.84f*sine(12.f*v+phase);
                F fold=.079f*sine(grain)+.023f*sine(1.81f*grain+.63f);
                F twill=.039f*sine(1171.f*u-1519.f*v+phase)*smooth(.0037f,.00053f,size);
                F wrinkle=mask(fold*smooth(.036f,.009f,size)+twill,fabric);
                paint=paint*(1.f+.29f*wrinkle);
                n=sel(fabric,unitOrZero(n+cross(n,V(.49f,.43f,.216f))*(.513f*wrinkle)),n);
            }
        }
        auto glazing=(skin>office-.5f)&(skin<tiles-.5f);
        auto windows=(glazing|is(skylight)|is(meeting))&((((n.y<.97f)&(s.kind<3.5f))|((s.kind>3.5f)&(absF(s.normal.y)<.8f)&(absF(n.y)<.89f)))|is(skylight));
        auto excision=frontage&(s.kind>2.5f)&(skin<9.5f)&(absF(n.y)<.79f)&(absF(s.normal.y)<.953f)&(s.extents.y>2.4f);
        auto section=Cladding::member(s);
        if(Cladding::options()&1)excision=excision&(mask(1.f,section)<.5f);
        windows=windows|excision;
        Reveal recess;
        skins::Plate lite;
        F glass=0,reverse=0,coating=0,spanOnPane=0;
        V roomFilm(0);
        V light=world>=2?colonies::lotLocal(world,key()):coast?colonies::coastLocal(key()):colonies::local(key());
        V amber=world>=2?colonies::lotLocal(world,sunlight()):coast?colonies::coastLocal(sunlight()):colonies::local(sunlight());
        if(moons&&moons->frame){
            light=moons->frame->local(key());
            amber=moons->frame->local(sunlight());
        }
        if(any(windows)){
            F pitch=sel(is(residence),F(3.3f),sel(is(galleria),F(5.4f),F(4.2f)));
            F scaleX=sel(is(residence),F(2.4f),sel(is(vertical),F(.925f),F(1.58f)));
            if(block)plot.order(s,pitch,scaleX);
            if((Cladding::options()&4)&&any(section))Cladding::order(s,skin,plot.style,scaleX);
            F x=u/scaleX,y=rise/pitch;
            F C=floorF(x),L=floorF(y);
            F panel=dice(C+37*id,L),unit=dice(C*.3125f+id*197,L);
            if(block){
                F address=frac(id*(1.f/32768.f))*8192.f+plot.style*71.f;
                F zone=floorF(C*(1.f/3));
                unit=sel(frontage,dice(zone+address,L*19.f),unit);
                panel=sel(frontage,dice(zone*13.f+address+171.f,L*1.927f),panel);
            }
            F screen=frac(x),level=frac(y);
            // The projected circular cone has distinct horizontal and
            // vertical radii on the wall. A narrow edge cannot cover more
            // of a pixel than its actual area, including over a bay seam.
            F along=sel(side,s.incident.z,s.incident.x);
            if(block)along=plot.horizontal(s,along);
            F slope=1.f/hi(.242f,incidence);
            F field=hi(.00037f,footprint);
            F a=hi(.0001f,(field/pitch)*sqrtF(1+sq(s.incident.y*slope)));
            F b=hi(.0001f,(field/scaleX)*sqrtF(1+sq(along*slope)));
            F mixX=smooth(.19f,.99f,b),mixY=smooth(.21f,.918f,a);
            auto aperture=[](F phase,F width,F begin,F end){
                F step=lo(1.f,width);
                F left=phase-.5f*step,right=phase+.5f*step;
                F here=hi(0,lo(end,right)-hi(begin,left));
                F wrapping=hi(0,lo(end,right-1)-begin)+hi(0,end-hi(begin,left+1));
                return sat((here+wrapping)/step);
            };
            auto band=[&](F begin,F end){return aperture(level,a,begin,end);};
            F mullion=sel(is(residence),F(.093f),sel(is(galleria),F(.043f),F(.022f)));
            if(block){
                // Fifty-millimetre pressure faces, deeper jambs on
                // residential panes, with a matching glazing gasket.
                F joint=sel(absF(plot.program-1)<.5f,F(.079f),F(.025f));
                mullion=sel(frontage,joint/scaleX,mullion);
            }
            F film=aperture(screen,b,mullion,1-mullion);
            F separator=sel(is(residence),band(.2f,.79f),band(.111f,.894f));
            separator=sel(is(vertical),band(.61f,.81f),separator);
            separator=sel(is(galleria),band(.043f,.84f),separator);
            separator=sel(is(skylight),1-lines(v,2.1f,.21f),separator);
            F span=lo(1.f,b);
            F first=x-.5f*span,last=x+.5f*span;
            F begin=floorF(first*.22f+id),end=floorF(last*.22f+id);
            auto pulse=[&](F cell){return mask(1,(dice(cell,14.f)>.921f)&(absF(skin-float(galleria))>.5f));};
            F core=pulse(begin);
            if(any(end>begin)){
                F join=(end-id)*(1.f/.22f);
                F left=sat((join-first)/span);
                core=mix(pulse(end),core,left);
            }
            glass=mask(film*separator*(1-.632f*core),windows);
            // A pressure shell's upper and lower closure plates carry
            // the weight of the chamber above. Their chart axes span the
            // lid, not the height of the glazed suite.
            if(world==2&&block)
                glass=sel(frontage&glazing&(s.kind>2.5f)&top,F(0.f),glass);
            if(block)recess.chart(plot,s,x,y,scaleX,pitch,field,incidence,along,s.incident.y,unit,id,
                        sel(windows,mask(1.f,excision),F(-1)),paint,metallic,rough,glass);
            if(any(windows&(glass>.01f)&(size<1.6f))){
                F through=recess.depth/hi(.126f,incidence);
                lite.bow(x+along*through/scaleX,y+s.incident.y*through/pitch,scaleX,pitch,
                         unit,panel,size,windows);
            }
            V stone=mix(V(.439f,.437f,.417f),V(.923f,.909f,.866f),blend);
            stone=sel(is(vertical),mix(V(.239f,.291f,.332f),V(.657f,.703f,.729f),blend),stone);
            V column=sel(is(office)|is(waterglass)|is(galleria),V(.281f,.33f,.377f),stone);
            F curtain=smooth(.26f,.64f,unit);
            F interiors=mix(.097f,.331f,unit)+.128f*panel;
            V cell=mix(V(.158f,.257f,.339f),V(.379f,.357f,.338f),blend*.81f);
            V pane=cell*mix(1.f,.699f,curtain)+V(.154f,.171f,.16f)*interiors;
            pane=sel(is(atrium),V(.218f,.36f,.275f),pane);
            pane=sel(is(skylight),V(.131f,.321f,.336f),pane);
            paint=sel(windows,mix(column,pane,glass),paint);
            metallic=sel(windows,.13f+.56f*glass,metallic);
            rough=sel(windows,.516f-.327f*glass,rough);
            F blinds=sat(.5f+((.248f+.71f*unit)-level)/a);
            F room=mix(smooth(.649f,.87f,panel*.23f+unit*.77f),.18f,mixX*.48f+mixY*.42f);
            V lamp=mix(V(1.f,.637f,.301f),V(.697f,.871f,1.f),smooth(.77f,.935f,dice(C*.2f+23,id)));
            const auto* hours=moons&&moons->watch.twilight>0?&moons->watch:nullptr;
            const auto* agenda=block&&moons&&Watch::active()?&moons->watch:nullptr;
            if(hours&&(!block||!all(frontage)))hours->rooms(id,C,L,mixX,mixY,skin,room,lamp,dice);
            if(agenda&&agenda->twilight<1.f&&moons->survey){
                const auto& sky=*moons->survey;
                V face=sel(s.exit>.5f,n*(-1.f),n);
                plot.meter(sky.ambient(face),sky.main,sky.rim,dot(face,light),dot(face,amber));
            }
            F moment=0;
            if(block)plot.lamps(id,C,L,mixX,mixY,room,lamp,agenda,&moment);
            F levelLamp=sel(frontage,F(.469f),F(.317f));
            if(hours)levelLamp=mix(levelLamp,sel(frontage,F(.739f),F(.768f)),hours->twilight);
            if(agenda)levelLamp=sel(frontage,plot.dimmer(agenda->twilight),levelLamp);
            F lighting=glass*(.009f+levelLamp*room*(.321f+.679f*blinds));
            emit=lamp*lighting;
            // Keep the physical apartment assignment while the two edges
            // of a bay fall inside the same pixel. Integrate the visible
            // opening on each side of the nearest vertical mullion.
            auto flow=(absF(n.y)<.2f)|(recess.active>.5f);
            // Keep the eye ray and coated outer pane continuous across
            // a curved pressure shell. A short room has no external
            // loggia. Its material-frame vertical still spans the full
            // storey, including where the shell turns under the collar.
            if(world==2&&block)
                flow=flow|(frontage&glazing&(s.kind>2.5f)&(absF(s.normal.y)<.953f));
            auto filtered=windows&(b>.089f)&flow;
            V through=emit;
            if(any(filtered&(recess.active<.5f))){
                F step=lo(1.f,b);
                F edge=lo(screen,1-screen);
                F over=hi(0.f,.5f*step-edge-mullion)/step;
                F fraction=over/hi(.00001f,film);
                F adjacent=C+sel(screen>.5f,1.f,-1.f);
                F average=smooth(.74f,1.43f,b);
                F broad=smooth(.29f,.92f,a);
                auto branch=[&](F cell){
                    F slat=dice(cell*.3125f+id*197,L);
                    F local=dice(cell+37*id,L);
                    if(block){
                        F address=frac(id*(1.f/32768.f))*8192.f+plot.style*71.f;
                        slat=sel(frontage,dice(floorF(cell*(1.f/3))+address,L*19.f),slat);
                    }
                    F lit=mix(smooth(.649f,.87f,local*.23f+slat*.77f),.18f,average*.48f+broad*.42f);
                    V tone=mix(V(1.f,.637f,.301f),V(.697f,.871f,1.f),smooth(.77f,.935f,dice(cell*.2f+23,id)));
                    if(hours&&(!block||!all(frontage)))hours->rooms(id,cell,L,average,broad,skin,lit,tone,dice);
                    if(block)plot.lamps(id,cell,L,average,broad,lit,tone,agenda);
                    F raised=sat(.5f+((.248f+.71f*slat)-level)/a);
                    return tone*(.009f+levelLamp*lit*(.321f+.679f*raised));
                };
                V total=mix(branch(C),branch(adjacent),fraction);
                // The imaged jamb shades a triangular strip 0.149 of a
                // module wide. Integrate both halves across the pixel.
                auto line=[](F x){return sq(hi(0.f,1.f-6.7f*absF(x)));};
                F left=hi(mullion,edge-.5f*step);
                F end=hi(left,edge+.5f*step);
                F far=hi(mullion,.5f*step-edge);
                F jamb=(line(left)-line(end)+line(mullion)-line(far))/(13.4f*step*hi(.001f,film));
                // Project the shadowed sidewall of a typical 3.71 m
                // room. Furniture and fittings occlude more of a tagged
                // interior, whose open width spans three bays.
                F wall=sat(3.71f*(absF(along)/hi(.087f,incidence))/(3*scaleX));
                F passage=mix(.932f,.763f,wall)*sel(frontage,F(.891f),F(1));
                through=total*(glass*(1-.661f*jamb)*passage);
            }
            // A pane is a real-world opening, looking into a 3-bay room.
            // Trace to an interior wall or ceiling and the back plane.
            // The mapping uses the material-frame ray, never a view texture.
            auto eyeFace=windows&(glass>.006f)&(size<.74f)&flow;
            const F thisDepth=recess.depth;
            suite::Studio::Opening opening;
            if(any(eyeFace)){
                F du=sel(side,s.incident.z,s.incident.x),dv=s.incident.y;
                if(block)du=plot.horizontal(s,du);
                const F recess=sel(thisDepth>.001f,thisDepth,F(.162f))/hi(.126f,incidence);
                const F localU=u+du*recess,localV=rise+dv*recess;
                const F X=sel(frontage,frac(localU/(3.f*scaleX)),frac(x/3.f));
                const F Y=sel(frontage,frac(localV/pitch),level);
                F breadth=3*scaleX;
                F tx=sel(du>0,1-X,X)*breadth/hi(.00013f,absF(du));
                F ty=sel(dv>0,1-Y,Y)*pitch/hi(.00013f,absF(dv));
                F back=(2.91f+1.6f*unit)/hi(.013f,incidence);
                F reach=lo(tx,lo(ty,back));
                F sx=X*breadth+du*reach,sy=Y*pitch+dv*reach,sz=reach*incidence;
                F facing=sat(1.f-absF(du));
                F skirt=smooth(.093f,.236f,sy);
                F shade=mask(1,(ty<tx)&(ty<back)&(dv>0));
                F wall=mask(1,back<lo(tx,ty));
                F sideWall=mask(1,(tx<ty)&(tx<back));
                F bottom=sat(1-shade-wall-sideWall);
                F penumbra=smooth(.02f,.41f,lo(tx,ty))*smooth(.031f,.196f,sz);
                F sunlight=.47f+.12f*shade+.39f*wall+.18f*sideWall;
                F shadowline=lo(1.f,.32f+(.14f+.86f*penumbra)*(.33f+.67f*skirt));
                F slats=lines(sy,.125f,.033f)*smooth(.113f,.048f,size);
                F sill=lines(sx,.853f,.07f)*smooth(.3f,.04f,size);
                F worktop=smooth(.089f,.036f,absF(sy-.848f))*smooth(1.81f,2.14f,sz);
                F lightbox=shade*lines(sx,2.11f,.214f)*lines(sz-1.42f,2.61f,1.31f);
                F cabinet=wall*smooth(.031f,.26f,sx)*smooth(1.84f,1.61f,sx)*smooth(2.42f,2.31f,sy);
                F curtain=smooth(.67f,.81f,dice(C*.3334f+81.f*id,L*.997f));
                F blocked=sat(1.-6.7f*lo(frac(localU/scaleX),1-frac(localU/scaleX)));
                F edge=sat(1.-5.1f*lo(frac(localV/pitch),1-frac(localV/pitch)));
                F jamb=sel(frontage,.216f*hi(blocked,edge),hi(blocked,edge));
                F shades=.52f+.48f*smooth(.031f,.08f,absF(.15f-level));
                F blindlines=curtain*(.33f+.67f*slats);
                F lights=lighting*(.397f+.612f*sunlight)*shadowline;
                F zoneLight=lighting*(.293f+.417f*sunlight+.19f*wall+.31f*sideWall)*(.62f+.38f*shadowline);
                F service=mask(.41f*lighting*lo(1.f,lightbox),frontage);
                lights=sel(frontage,zoneLight+service,lights);
                lightbox=sel(frontage,lightbox*room,lightbox);
                if(hours)lightbox=sel(frontage,lightbox,lightbox*mix(1.f,room,hours->twilight));
                V roomColor=mix(V(.192f,.269f,.31f),V(.361f,.267f,.189f),unit)*sunlight;
                roomColor=mix(roomColor,V(.244f,.169f,.106f),bottom);
                roomColor=mix(roomColor,V(.112f,.09f,.068f),.49f*cabinet+.39f*sill);
                roomColor=mix(roomColor,V(.423f,.381f,.336f)*shades,blindlines);
                roomColor=roomColor*(.511f+.49f*shadowline-.17f*jamb)+V(.086f,.056f,.032f)*worktop;
                V inside=V(0);
                F mapped=0;
                if(block&&any(frontage&eyeFace)){
                    if(suite::Studio::enabled()){
                        F lease=plot.layout(id,C,L,panel);
                        opening={X,Y,mask(smooth(.74f,.34f,size),frontage&eyeFace&
                                    (thisDepth>.001f)&(moment>.00001f)&(size>.037f))};
                        mapped=mask(smooth(.178f,.046f,size),frontage&eyeFace);
                        auto studio=suite::Studio::trace(lease,X*breadth,Y*pitch,breadth,pitch,du,dv,incidence,
                                                         unit,panel,mapped,size);
                        F electric=levelLamp*room*(suite::Studio::drive*(1.f-.28f*blindlines));
                        inside=studio.glow*lamp*(electric*glass);
                        roomColor=mix(roomColor,studio.wall,mapped);
                    }else{
                        F access=mask(smooth(.128f,.027f,size)*glass,frontage&eyeFace);
                        plot.inside(X*breadth,Y*pitch,reach,breadth,pitch,du,dv,incidence,unit,panel,
                                    room,access,roomColor,lights,id,C,L);
                    }
                }
                F focus=mask(smooth(.74f,.143f,size),eyeFace);
                F Lx=glass*focus;
                paint=mix(paint,roomColor,Lx*(.96f-.15f*facing));
                F fitting=(.36f*lightbox+.044f*blindlines)*sel(frontage,glass,F(1));
                V interior=mix(lamp*(lights+fitting),inside,mapped);
                emit=mix(emit,interior*(1-.661f*jamb),focus);
            }
            emit=mix(emit,through,mask(smooth(.089f,.28f,b),filtered&(recess.active<.5f)));
            // Detailed electric interiors are amplitudes. Keep the
            // independent sunlit floor term below in stellar units.
            if(unitFace!=1.f)emit=emit*unitFace;
            if(block){
                // Wide pixels integrate the illuminated part of a storey
                // in linear radiance. The projected aperture already
                // covers the opaque railing, jamb and inset on this ray.
                // Mask sparsity and occupancy are separate random events.
                F down=hi(0.f,-s.incident.y)/hi(.092f,incidence);
                F up=hi(0.f,s.incident.y)/hi(.092f,incidence);
                // The leading term integrates the exposed room. Rays
                // leaving through the sill see the darker floor; upwards
                // rays also see the ceiling fixture and its diffuser.
                F f=1.f/(1.f+13.41f*sq(hi(0.f,-s.incident.y)));
                F slope=hi(0.f,s.incident.y);
                F low=.635f+1.191f*f;
                F high=1.17f+.656f*smooth(.84f,.0f,slope);
                F twilight=agenda?F(agenda->twilight):F(.68f);
                F angle=sel(up>.0001f,high,low);
                F vertical=smooth(.294f,.671f,-s.incident.y);
                F lateral=1.f-smooth(.16f,.45f,absF(along));
                angle=angle*(1.f-.169f*vertical*lateral);
                F oblique=sat(absF(along));
                angle=angle*(1.f+.227f*oblique*(1-f));
                F fraction=mask(smooth(.037f,.218f,size),recess.active>.5f);
                F floorPower=(.014f+.236f*sq(levelLamp))*(angle*unitPower)
                            *(1.043f-.07f*twilight+.064f*oblique);
                // Diffuse bounce from the sunlit floor is more visible
                // on oblique views of a room than on a horizontal visit.
                floorPower=floorPower+sq(1.f-twilight)*(.011f+.084f*smooth(0.f,.517f,-s.incident.y))
                                  *smooth(1.f,.717f,-s.incident.y);
                if(suite::Studio::enabled()){
                    F lease=plot.layout(id,C,L,panel);
                    F gain=suite::Studio::exposure(along/hi(.081f,incidence),s.incident.y/hi(.081f,incidence),
                                                 3*scaleX,pitch,2.91f+1.6f*unit,lease,opening,b,a,unit);
                    floorPower=(sq(levelLamp)*gain+.013f)*unitPower+.029f*sq(1.f-twilight);
                }
                F flux=(.000071f*unitPower+floorPower*moment)*recess.aperture;
                emit=sqrt3(mix(emit*emit,lamp*lamp*flux,fraction));
            }
            if(optic){
                auto wall=windows&flow;
                coating=mask(glass,wall);
                reverse=mask(coating,s.exit>.5f);
                // Continue the angular footprint past the room sampler's
                // grazing threshold. A reflected ray can span more than
                // one bay even when the axis through the room is clamped.
                F oblique=hi(.242f,incidence)/hi(.061f,incidence);
                spanOnPane=mask(hi(a,b)*oblique,wall);
                roomFilm=lamp*(room*(.093f+.116f*room)*unitFace);
            }
        }
        if(any(is(highway)|is(track)|is(tarmac))){
            F dash=lines(p.z,8.f,3.6f)*lines(p.x,64.f,.148f);
            F stopmark=lines(absF(p.x)-4.21f,64.f,.123f);
            F vt=lines(absF(p.x)-1.44f,32.f,.213f);
            F vx=lines(absF(p.x)-2.87f,32.f,.179f);
            F end=half.z-absF(p.z);
            F xDist=absF(p.x);
            F cross=smooth(2.22f,1.81f,absF(end-10.31f))*smooth(5.41f,5.33f,xDist);
            F zebras=cross*lines(p.x,.674f,.262f);
            F markings=hi(hi(dash,stopmark)*smooth(12.54f,13.314f,end),zebras);
            F tire=lines(xDist-1.423f,2.483f,.711f);
            F roadline=lines(end-12.941f,134.f,.171f)*smooth(5.39f,5.11f,xDist);
            markings=hi(markings,roadline);
            V tar=paint*(.98f-.11f*tire);
            paint=sel(is(highway)&top,mix(tar,V(.849f,.829f,.761f),markings*.81f),paint);
            paint=sel(is(track)&top,mix(paint,V(.162f,.193f,.207f),hi(vt,vx)),paint);
            F radial=sqrtF(p.x*p.x+p.z*p.z);
            F ring=lines(radial-17.91f,62.f,.39f);
            paint=sel(is(tarmac)&top,mix(paint,V(.883f,.763f,.464f),ring),paint);
        }
        // Forty-foot dry boxes use bent sheet between top and bottom
        // rails. The folds disappear into a fixed average as they approach
        // a pixel in projection. The end frame carries a pair of steel rods.
        if(coast&&any(s.origin< -32000.f)){
            auto crate=absF(s.origin+32001.f)<.5f;
            F end=half.x-absF(p.x),vert=half.y-absF(p.y),edge=half.z-absF(p.z);
            F fold=lines(u,.274f,.128f);
            F seam=lines(u-.064f,.274f,.031f);
            F ridge=lines(u+.064f,.274f,.034f);
            F wave=1.f+.104f*fold-.351f*seam+.186f*ridge;
            F frame=smooth(.192f,.116f,sel(top,lo(end,edge),lo(vert,sel(side,edge,end))));
            F corner=smooth(.266f,.12f,vert)*smooth(.308f,.192f,lo(edge,end));
            F finish=lo(1.f,.54f+.71f*(dice(id+floorF(u*13),floorF(v*3))));
            auto rod=side&(vert>.118f);
            F bars=lines(u-.297f,.594f,.039f)*smooth(.097f,.03f,size);
            F ferrule=bars*(.7f+.27f*lines(v,.75f,.081f));
            V tint=mix(paint*wave,paint*(.57f+.38f*finish),frame);
            tint=mix(tint,V(.293f,.285f,.246f),corner);
            tint=mix(tint,V(.68f,.664f,.625f),mask(ferrule,rod));
            F notice=smooth(.61f,.48f,absF(p.x+5.1f))*smooth(.191f,.121f,absF(p.y-.743f));
            tint=mix(tint,V(.851f,.812f,.701f),notice*(1.f-.57f*lines(u,.114f,.041f)));
            paint=sel(crate,tint,paint);
            auto clay=absF(s.origin+32002.f)<.5f;
            F rib=lines(p.x,.17f,.051f),join=lines(p.z,.414f,.037f);
            F colour=dice(floorF(p.x/.17f)+id,floorF(p.z/.414f));
            V earthen=paint*(1.f+.309f*rib-.28f*join+.127f*(colour-.5f)*smooth(.39f,.08f,size));
            paint=sel(clay,earthen,paint);
            auto awning=absF(s.origin+32003.f)<.5f;
            F stripe=lines(u,.61f,.247f);
            V acrylic=mix(paint,V(.879f,.849f,.786f),stripe);
            paint=sel(awning,acrylic*(1.-.286f*lines(u,.61f,.01f)),paint);
            auto shutter=absF(s.origin+32004.f)<.5f;
            F stiles=hi(lines(u,.819f,.064f),lines(v,.124f,.033f));
            paint=sel(shutter,paint*(.48f+.431f*stiles),paint);
        }
        auto resident=(s.origin>5299999.5f)&(s.origin<5308223.5f);
        if(any((s.origin< -32999.f)|resident)){
            F region=sel(resident,s.origin-5300000.f,-33000.f-s.origin);
            if(hasPortrait(region))portrait(s,id,region,size,n,paint,metallic,rough);
        }
        // Lunar collectors and inhabited meeting rooms share a material
        // code. The latter have parcel addresses and their own glazing.
        if(world==2&&!all(frontage))
            lunar::Optics{size}.apply(s,paint,emit,n,metallic,rough,glass,id,sel(frontage,F(-1),skin),incidence);
        if(block){
            if(!skins::optics())plot.lining(s,u,v,rise,id,sel(recess.active>.5f,F(office),skin),n,paint,metallic,rough);
            recess.dress(moons?F(moons->watch.night):F(.09f),n,paint,metallic,rough,emit);
            if((Cladding::options()&6)&&any(section))
                Cladding::dress(s,plot,id,skin,glass,paint,emit,metallic,rough);
        }
        if(any(terminal::Finish::on(s)))
            terminal::Finish{size}.apply(s,coast,skin,paint,emit,metallic,rough);
        auto vehicle=(absF(s.origin-5300020.f)<.5f);
        auto windscreen=vehicle&is(visor);
        glass=sel(windscreen,F(.94f),glass);
        metallic=sel(windscreen,F(.06f),metallic);
        rough=sel(windscreen,F(.065f),rough);
        F ridge=1-.177f*lines(v,.27f,.077f);
        paint=sel(is(vent),paint*ridge,paint);
        F rim=.921f+.079f*smooth(.0f,.061f,lo(2.1f,trim));
        paint=paint*(1.f+.151f*(blend-.5f))*rim;
        if((Inlay::options()&1)&&any(Inlay::marked(s)))
            Inlay::draw(s,footprint,world==0,moons?F(moons->watch.night):F(.12f),
                        paint,metallic,rough,emit,n,world==2);
        if(any(Paving::marked(s)))Paving::draw(s,footprint,world==0,paint,metallic,rough,u,v);
        if(any(Graft::marked(s))){
            F wet=0.f;
            if(world==0&&(scene||bounce)&&any(Graft::leaf(s))){
                V at=scene?scene->eye+d*mask(s.t,s.skin>0):bounce->point;
                wet=Graft::water(moons,at,n);
            }
            Graft::draw(s,size,world==0,paint,metallic,rough,n,wet);
        }
        auto shop=is(porch)&(s.origin>4194303.f)&(s.origin<4718592.f);
        if(any(shop)){
            auto pane=shop&(sel(s.kind>2.5f,s.normal.y,s.normal.z)>.984f);
            paint=sel(shop,V(.164f,.158f,.156f),paint);
            metallic=sel(shop,F(.174f),metallic);
            rough=sel(shop,F(.31f),rough);
            if(any(pane)){
                F h=sel(s.kind>2.5f,half.z,half.y);
                lite.bow(.5f+.5f*u/hi(.01f,half.x),.5f+.5f*v/hi(.01f,h),
                         2*half.x,2*h,blend,dice(id,107.f),size,pane);
                V room=Vitrine{size}.view(s,id,moons?F(moons->watch.night):F(.19f));
                emit=sel(pane,room,emit);
                rough=sel(pane,F(.143f),rough);
                glass=sel(pane,F(.852f),glass);
                coating=sel(pane,F(.872f),coating);
                spanOnPane=sel(pane,size/hi(.09f,2*lo(half.x,h)),spanOnPane);
            }
        }
        if(any(Carriage::on(s)))Carriage::apply(s,size,id,world,paint,emit,metallic,rough);
        // A shop, vehicle or exterior inlay has its own output. Window
        // amplitudes were integrated with daylight at the opening.
        if(unitFace!=1.f)emit=sel(windows,emit,emit*unitFace);
        if(optic){
            // Shade a laminated opening in linear light. Absorption, the
            // split into transmitted and reflected energy, and a solar
            // blind belong to this pane on both primary and bounce rays.
            paint=mix(paint,paint*V(.611f,.653f,.657f),coating);
            rough=mix(rough,.094f,reverse);
            paint=paint*(1-reverse);
            emit=mix(emit,roomFilm,reverse);
            glass=glass*(1-reverse);
        }
        skins::Dressing response;
        auto streetFinish=Inlay::marked(s)|Paving::marked(s);
        if(skins::optics()&&any((s.skin>0)&(footprint<2.1f)&
           ((skin<27.f)|(glass>.01f)|streetFinish|is(heartwood)|is(piston)|Carriage::on(s)))){
            V point=scene?scene->eye+d*mask(s.t,s.skin>0):bounce?bounce->point:p;
            F wet=0;
            if(world==0&&moons&&moons->survey&&moons->survey->site&&nimbus::water()&&
               any((s.skin>0)&(glass<.011f)&((skin<25.f)|streetFinish))){
                auto& air=moons->survey->site->air;
                auto deposit=nimbus::deposit(norm(air.eye),air.seconds);
                wet=deposit.c/(2.2f+deposit.c);
            }
            // Dedicated cabin materials opt in explicitly so their moving
            // seats, signage and optical controls keep the specified finish.
            F cabin=s.origin-Carriage::start;
            auto trim=(absF(cabin-Carriage::copper)<.5f)|(absF(cabin-Carriage::gold)<.5f);
            F inside=sel(absF(cabin-Carriage::wood)<.5f,F(heartwood),sel(trim,F(bronze),F(-1)));
            F material=sel(Carriage::on(s),inside,skin);
            // The coping uses the same high-wear aggregate as the walk.
            // Retain Inlay's cast alloy fraction, joint and chamfer here.
            if(Inlay::options()&1)material=sel(Inlay::coping(s),F(paving),material);
            response.apply(s,point,d,material,footprint,id,wet,world,u,v,plot.curve,plot.perimeter,
                           plot.program,lite,glass,n,paint,rough,metallic);
        }
        Metal material(n,d,paint,metallic,rough,F(.0023f));
        if(Cladding::options()&8){
            // Integrate the finite pixel and the stellar disc in slope
            // space. The old fixed variance exceeded the actual width
            // of a sun on polished glass.
            F cone=sat(footprint/hi(.003f,s.t));
            F micro=pow4(rough)+sq(cone)*.08333333f+.000022f;
            material.alpha2=sel(section,lo(1.f,hi(.000053f,micro)),material.alpha2);
        }
        yard::Observatory::Laminate layers;
        bool covered=optic&&any(coating>.0001f);
        if(covered){
            layers.resolve(material.nv,coating,spanOnPane);
            material.f0=mix(material.f0,layers.normal(),coating);
        }
        response.coat(material,footprint,s.t,rough);
        if(covered){
            // Match the normal-incidence peak of both interfaces with
            // one area-preserving direct lobe. The backing width is the
            // same 0.265 roughness as the narrow shared receiver.
            F a2=material.alpha2;
            F ratio=lo(1.f,a2*(1.f/(.265f*.265f*.265f*.265f)));
            material.alpha2=a2/mix(ratio,F(1.f),layers.sharp);
        }
        // Use the final bumped normal twice. The material chart incidence
        // was evaluated before cloth folds or pressure-film ripples.
        V reflected=d-n*(2*dot(n,d));
        // Explicit direct light and diffuse/glossy probes cover the
        // same emitting aperture. Remove its emitted term from probes
        // alone. Lossless mirror and primary paths still see the source.
        F remaining=1;
        if(bounce&&bounce->scene&&bounce->sampled>0){
            // Only fixtures sampled by the near field are removed from
            // the indirect estimator. An occupied room behind glass or
            // a lamp beyond the grid must still illuminate the probe.
            V receiver=bounce->point-d*mask(s.t,s.skin>0)-bounce->scene->eye;
            F near=smooth(Lanterns::outer,Lanterns::outer*.65f,len(receiver));
            if(bounce->scene->publicOnly){
                auto publicLamp=(is(warm)|is(cool))&((absF(s.origin-5925362.5f)<2.75f)|
                                (absF(s.origin-6356996.f)<1.25f));
                if(any(publicLamp)){
                    F weight=smooth(69.f,47.f,len(bounce->point-bounce->scene->eye));
                    remaining=1.f-mask(near*weight,publicLamp);
                }
            }else remaining=1.f-mask(near*bounce->sampled,is(warm)|is(cool)|is(stop)|is(letter)|is(worklight)|shop|Carriage::lamp(s.origin));
        }
        // Only a diffuse or rough reflected sample represents a finite
        // angular cell. Focused reflections and the source itself remain
        // resolved. Apply the same coverage before both glazing branches.
        if(bounce&&bounce->support)remaining=remaining*bounce->support->coverage(s);
        V lit;
        bool measured=moons&&bool(moons->survey);
        if(measured){
            auto& field=*moons->survey;
            yard::Observatory::Opening opening{
                mask(recess.aperture,s.exit<.5f),recess.escape,mask(recess.flight,(s.exit<.5f)&(recess.aperture>.001f)),
                mix(recess.rough,.266f,recess.trim)};
            auto vacancy=optic&&scene&&any(opening.coverage>0);
            F local=-1.f;
            if(carriage&&carriage->receiver&&(scene||(bounce&&bounce->scene))){
                V p=scene?d*mask(s.t,s.skin>.5f):bounce->point-bounce->scene->eye;
                local=carriage->aperture(p,n,s);
            }
            const auto* receiver=scene?scene:bounce?bounce->scene:nullptr;
            bool bulbs=area&&!area->bulbs.empty()&&receiver&&receiver->ready();
            V practical(0),reflectedPower(0);
            if(bulbs)practical=area->illuminate(material,s,*receiver,bounce,&reflectedPower);
            V linear=field.finish(material,light,amber,reflected,rough,visibility,glass,F(1),scene,s,footprint,map,this->x,this->y,
                [&](const colonies::Surface& child,V ray,F width,F visible,const yard::paths::Contact* hit){
                    Glaze target{coast,world,moons};
                    if(hit&&!hit->sampled){target.area=area;target.roads=roads;}
                    return target.shade(child,ray,width,visible,true,hit);
                },bounce,vacancy?&opening:nullptr,local,covered?&layers:nullptr,
                  bulbs?&reflectedPower:nullptr);
            if(carriage&&carriage->l>0&&(scene||(bounce&&bounce->scene))&&any((s.origin>5299999.5f)&(s.origin<5311032.f))){
                V relative=scene?d*mask(s.t,s.skin>.5f):bounce->point-bounce->scene->eye;
                linear=linear+carriage->eval(material,relative,footprint)*unitPower;
            }
            if(bulbs)linear=linear+practical*1.59f;
            if(street&&any((s.skin>0)&(s.t>Lanterns::outer*.65f)&(s.t<3400.f)&(street->lots>-.5f)))
                linear=linear+street->collect(street->owner,material,unitOrZero(s.n),
                    mask(s.t,s.skin>0),street->lots,street->low)*1.59f;
            if(roads&&moons->watch.night>0&&!roads->sources.empty()&&receiver&&receiver->ready()){
                V normal=unitOrZero(s.n);
                F t=mask(s.t,s.skin>.5f);
                V p=(scene?scene->eye+material.ray*t:bounce->point)+normal*(.00164f+t*.00000072f);
                linear=linear+roads->lighting(*receiver,p,normal,material,Lanterns::RoadSight{area})*(1.59f*moons->watch.night*unitPower);
            }
            if(scene&&optic&&any(reverse>.0001f)){
                // Two 6 mm lites and a 13 mm air gap. Snell refraction
                // shifts the origin in the tangent plane. The outgoing
                // direction in air is parallel to the incoming direction.
                // Keep inactive lanes finite through angular lookup.
                const auto active=reverse>.0001f;
                V q=sel(active,d,V(0,0,1));
                F t=mask(s.t,active);
                F mu=hi(.013f,sat(-dot(q,n)));
                F offset=.012f/sqrtF(1.52f*1.52f-1+sq(mu));
                V tangent=q+n*mu;
                V start=scene->eye+q*t-n*(.027f+.00000076f*t)+tangent*(offset+.013f/mu);
                colonies::Surface child(mask(12000.f,active));
                F fade=scene->trace<true>(child,start,q);
                V exterior=field.lookup(q);
                if(field.site&&radiometry::Context::resolved())
                    exterior=exterior+field.site->air.disks(field.site->position(start),field.site->global(q),F(.004f));
                auto transit=[&](const colonies::Surface& target,V sky){
                    auto hit=active&(target.skin>0);
                    if(!any(hit))return sky;
                    F depth=mask(target.t,hit);
                    F width=footprint*(1+depth/hi(.01f,t));
                    V point=start+q*depth;
                    F vis=scene->visibility(point,unitOrZero(target.n),width);
                    yard::paths::Contact where{scene,point,0.f,map?map->contacts.get():nullptr};
                    Glaze other{coast,world,moons};
                    other.area=area;other.roads=roads;
                    auto color=other.shade(target,q,width,vis,true,&where);
                    return sel(hit,color,sky);
                };
                V trace=transit(child,exterior);
                if(any(active&(fade>0))){
                    colonies::Surface low(mask(12000.f,active&(fade>0)));
                    scene->trace<true>(low,start,q,true);
                    trace=mix(trace,transit(low,exterior),fade);
                }
                V energy=trace*layers.through*1.59f;
                linear=linear+mask(energy*reverse,active);
            }
            if(optic){
                // Lamp luminance reaches the pane before the observer's
                // response curve. Keep diffuse energy for reflected rays.
                auto live=(coating>.0001f);
                V glassLight=(emit*emit)*mix(V(1),layers.through,coating);
                linear=linear+mask(glassLight*remaining,live);
                emit=sel(live,V(0),emit);
            }
            lit=incident?linear:displayMetal(linear);
        }else{
            F Up=sat(.51f+.49f*n.y);
            F ambient=(.139f+.265f*Up)*(.593f+.407f*visibility);
            if(coast)ambient=ambient+sel(suited,F(.118f),F(.027f))*(1.f-.54f*visibility);
            if(world==2)ambient=(.142f+.049f*(1.f-Up))*(.684f+.316f*visibility)
                       +mask(.161f*(1.f-.78f*visibility),suited);
            V direct=material.light(light)*V(1.567f,1.401f,1.215f)*(.041f+.959f*visibility);
            V solar=material.light(amber)*V(.14f,.108f,.086f);
            if(::ephemeris::enabled()){
                direct=direct*float(::ephemeris::sun().mainFlux);
                solar=solar*float(::ephemeris::sun().amberFlux);
            }
            V indirect=material.albedo*mix(V(.859f,.591f,.41f),V(.691f,.798f,1.),Up)*ambient;
            V sky=mix(V(.157f,.182f,.216f),V(.491f,.679f,.786f),smooth(-.32f,.11f,reflected.y));
            sky=mix(sky,V(.981f,.697f,.461f),smooth(.19f,.027f,absF(reflected.y)));
            if(world==2){
                F horizon=smooth(.107f,-.031f,reflected.y);
                sky=mix(V(.037f,.041f,.058f),V(.306f,.282f,.262f),horizon);
                if(moons&&any((metallic>.368f)|(glass>.18f))){
                    const auto& c=geo::terrace::sites[0];
                    V w=V(colonies::basis(c.x).f())*reflected.x+V(colonies::basis(c.up).f())*reflected.y+
                        V(colonies::basis(c.z).f())*reflected.z;
                    V disk=moons->ocean.sample<false>(w,rough)+moons->giant.sample<true>(w,rough);
                    sky=sky+disk*mask((1.12f-.6f*rough)*(1.f-horizon),(metallic>.368f)|(glass>.18f));
                }
            }
            F f=.29f+.61f*pow5(1-sat(incidence));
            V mirror=sky*sky*(f*(.36f*metallic+.34f*glass)*(.39f+.61f*visibility));
            lit=displayMetal(direct+solar+indirect+mirror);
        }
        emit=sel(is(warm),V(1.49f,.784f,.31f),emit);
        if(moons&&any(is(warm)&(absF(s.origin-Causeway::marker)<1.5f))){
            auto lens=is(warm)&(absF(s.origin-Causeway::marker)<1.5f);
            V tint=sel(s.origin>Causeway::marker+.5f,V(1.16f,1.16f,1.21f),V(1.42f,1.08f,.746f));
            F cut=smooth(.137f,.56f,hi(0,d.y));
            F shade=sel(n.y<-.6f,F(1),sel(n.y>.5f,F(0),.21f*cut));
            emit=sel(lens,tint*(moons->watch.night*shade),emit);
        }
        emit=sel(is(cool),V(.337f,.959f,1.26f),emit);
        if(moons&&any((is(warm)|is(cool))&(absF(s.origin-5925362.5f)<2.75f))){
            auto standard=(is(warm)|is(cool))&(absF(s.origin-5925362.5f)<2.75f);
            F shade=sel(n.y<-.6f,F(1.f),sel(n.y>.5f,F(0),.24f*sat(d.y)));
            F level=sel(absF(s.origin-5925362.5f)<.75f,F(.64f+.36f*moons->watch.night),F(moons->watch.night));
            if(area&&!area->meters.empty()){
                V eyeRay=bounce?bounce->point-bounce->scene->eye:d*mask(s.t,standard);
                level=area->level(eyeRay,standard,level);
            }
            emit=sel(standard,emit*(shade*level),emit);
            auto road=standard&((s.origin<5925361.5f)|(s.origin>5925363.5f));
            if(any(road)){
                if(street&&street->service&&any(road&(s.t>Lanterns::outer*.65f)))
                    level=street->service(street->owner,d*mask(s.t,road),mask(s.t,road&(s.t>Lanterns::outer*.65f)),
                                          street->lots,street->low,level);
                V energy=RoadGlass::visible(s,is(warm),level,footprint);
                if(!incident){
                    F wings=area&&area->local&&area->local->ready()?
                        RoadGlass::scatter*smooth(72.f,48.f,s.t):F(0);
                    V power=lit*lit+energy*((1.f-wings)*unitPower);
                    lit=sel(road,V(sqrtF(power.x),sqrtF(power.y),sqrtF(power.z)),lit);
                    emit=sel(road,V(0),emit);
                }else if(bounce&&!bounce->support&&bounce->sampled<=0.f){
                    // Sample ownership is common to the path. Only the
                    // road mask is per lane, including packed mirror rays.
                    emit=sel(road,V(sqrtF(energy.x),sqrtF(energy.y),sqrtF(energy.z)),emit);
                }
            }
        }
        // Prismatic riser and service panels are flush with opaque
        // backing. Their lens is the only luminous side of the solid.
        auto diffuser=(is(warm)|is(cool))&(absF(s.origin-6356996.f)<1.25f);
        if(any(diffuser)){
            auto stair=diffuser&(s.origin<6356995.5f);
            F face=sel(stair,-s.normal.x,signCopy(1.f,s.origin-6356996.5f)*s.normal.z);
            V tint=sel(is(warm),V(1.055f,.849f,.66f),V(.756f,.937f,1.055f));
            F level=moons?F(.64f+.36f*moons->watch.night):F(1);
            if(area&&!area->meters.empty()){
                V eyeRay=bounce?bounce->point-bounce->scene->eye:d*mask(s.t,diffuser);
                level=area->level(eyeRay,diffuser,level);
            }
            F peak=sel(stair,F(.81f)+.28f*smooth(.06f,.46f,d.y),F(1.f));
            emit=sel(diffuser,tint*mask(peak*level,face>.5f),emit);
        }
        emit=sel(is(stop),V(1.39f,.128f,.06f),emit);
        if(any(is(letter))){
            F U=-signCopy(1,s.normal.z)*p.x/hi(.001f,half.x);
            F Vtext=p.y/hi(.001f,half.y);
            F legend=sel((s.origin>4194303.f)&(s.origin<4718592.f),
                s.origin-floorF(s.origin*(1.f/256.f))*256.f,s.origin);
            F prose=Signs::tap(legend,U,Vtext,size*5.5f/hi(.001f,half.y));
            auto facing=absF(s.normal.z)>.8f;
            V tone=mix(V(.941f,.609f,.219f),V(.869f,.933f,1.f),mask(1,(s.origin<.5f)|(s.origin>4.5f)));
            V plate=V(.059f,.071f,.082f)*(.689f+.311f*visibility);
            tone=tone*1.314f;
            auto tenant=is(letter)&(s.origin>4194303.f)&(s.origin<4718592.f)&
                (frac(s.origin*(1.f/512.f))>.499f);
            if(any(tenant)){
                // Extend local metal response to the sign tray. Only the
                // strokes emit. The light sampler uses this same palette.
                F program=floorF(mask(s.origin,tenant)*(1.f/512.f));
                I index=toI(frac(program*.125f)*8.f);
                V spectral(Signs::fetch(Signs::red,index),Signs::fetch(Signs::green,index),
                           Signs::fetch(Signs::blue,index));
                V tint(sqrtF(spectral.x),sqrtF(spectral.y),sqrtF(spectral.z));
                float dim=moons?.867f-.224f*moons->watch.night:.827f;
                tone=sel(tenant,tint*dim,tone);
                V tray=lit*(V(.107f,.139f,.168f)+spectral*.087f);
                F reveal=lo(half.x-absF(p.x),half.y-absF(p.y));
                F rim=sat(.5f+(.009f-reveal)/hi(.001f,size))*lo(1.f,.009f/size);
                plate=sel(tenant,mix(tray,lit*V(.517f,.347f,.163f),rim),plate);
            }
            lit=sel(is(letter),plate,lit);
            emit=sel(is(letter)&facing,tone*prose,emit);
        }
        if(!measured&&any(is(visorGold))){
            F front=sat(reflected.y*.74f+.54f);
            F base=1.f-smooth(.118f,.143f,absF(reflected.x-.24f));
            F frame=base*smooth(.211f,.17f,absF(reflected.y-.051f));
            F ribs=lines(reflected.x,.055f,.009f);
            F band=smooth(.021f,.086f,reflected.y)*smooth(.21f,.134f,reflected.y);
            V tint=mix(V(.409f,.264f,.122f),V(.113f,.229f,.337f),front);
            tint=mix(tint,V(.907f,.663f,.336f),smooth(.21f,.009f,absF(reflected.y)));
            tint=mix(tint,V(.161f,.132f,.106f),band*(.82f-.661f*ribs));
            tint=mix(tint,V(.099f,.101f,.116f),frame*.77f);
            F disc=smooth(.965f,.9999f,dot(reflected,light));
            V coating=tint*V(1.05f,.846f,.594f)+V(1.42f,1.161f,.832f)*sq(disc)*visibility;
            lit=sel(is(visorGold),.28f*lit+.92f*coating,lit);
        }
        emit=sel(is(worklight),V(1.1f,1.32f,1.41f),emit);
        // Dedicated luminous faces are installed after the glass and
        // daylight terms. Road primaries already added their direct
        // power to lit and cleared emit, while bounces keep amplitude.
        if(unitFace!=1.f)
            emit=sel(is(warm)|is(cool)|is(stop)|is(letter)|is(worklight),emit*unitFace,emit);
        if(incident)return (lit+(emit*emit)*remaining)*(1.f/1.59f);
        // The industrial plume has its own volume and Weather integrates
        // the actual camera path. Do not mix in a second distance tint.
        if(world==2||measured)return lit+emit;
        F mist=1-1/(1+.000241f*hi(0,s.t-62));
        V air=mix(V(.561f,.368f,.327f),V(.347f,.411f,.541f),smooth(-.14f,.23f,d.y));
        return mix(lit+emit,air,mist);
    }
#else
    ;
#endif
};
}
