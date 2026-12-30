#pragma once
#include "habitat-material.hpp"
#include "habitat-alloy.hpp"
#include "habitat-roomlight.hpp"

namespace peri::metropolis {
// Only tagged procedural parcels enter this branch. Dimensions, blades
// and fixed equipment use metres. Each decision belongs to a physical
// pane, course or floor rather than its projected pixel or VM.
struct Elevation {
    F valid=0,style=0,program=0,occupied=0,curve=0,perimeter=0;
    F size=.0002f;
    bool pressure=false;
    F request=0;
    // A tenant control measures daylight at the outside of its glass.
    // Use the physical pane normal before coatings, wrinkles or parallax.
    // Area rather than a passing occupant sets the slow lighting demand.
    void meter(V diffuse,V main,V companion,F mu,F red){
        auto Y=[](V a){return .2126f*a.x+.7152f*a.y+.0722f*a.z;};
        auto aperture=[](F cosine){
            F x=sat(cosine);
            return x*(1.f-(1.f-x)*sq(sq(1.f-x)));
        };
        F daylight=Y(diffuse)+Y(main)*aperture(mu)+Y(companion)*aperture(red);
        request=sel(absF(program-1.f)<.5f,smooth(.138f,.037f,daylight),smooth(.207f,.037f,daylight));
    }
    F dimmer(float solar)const{
        // Blend the missing electrical power, not the emitted RGB.
        // Occupied public rooms have a higher working level than homes.
        F peak=sel(absF(program-1.f)<.5f,F(.694f),F(pressure?1.026f:.906f));
        float low=.426f+.981f*solar;
        return sqrtF(sq(F(low))+hi(0.f,sq(peak)-sq(F(low)))*request);
    }
    static F dice(F a,F b){return yard::Finish::dice(a,b);}
    inline F line(F centre,float full)const{
        return sat((.5f*full-absF(centre))/size+.5f)*lo(1,full/size);
    }
    inline F bands(F at,float step,float full)const{
        F offset=(frac(at*(1/step)+.5f)-.5f)*step;
        return mix(line(offset,full),full/step,smooth(.24f*step,.87f*step,size));
    }
    static auto tagged(const colonies::Surface& s){
        return (s.origin>4194303.f)&(s.origin<4718592.f)&(s.skin>4194303.f);
    }
    void read(const colonies::Surface& s,F filter,F& u){
        const auto active=tagged(s);
        size=filter;
        valid=mask(1,active);
        F code=mask(floorF(s.origin)-4194304.f,active);
        style=floorF(code*(1.f/4096.f));
        F rem=code-style*4096.f;
        program=floorF(rem*(1.f/512.f));
        auto occupation=rem-512.f*program;
        occupied=sat((occupation-mask(256.f,occupation>255.5f))*(1.f/255.f));
        auto arc=active&((absF(s.kind-1.f)<.5f)|(absF(s.kind-4.f)<.5f))&(absF(s.normal.y)<.98f);
        if(any(arc)){
            curve=mask(1,arc);
            F x=hi(.00001f,s.extents.x),z=hi(.00001f,s.extents.z);
            F angle=yard::azimuth(s.coordinates.x/x,s.coordinates.z/z);
            // Closing the glazing on whole bays avoids a sliver of a
            // window across the back seam of an elliptical building.
            perimeter=3.14159265359f*(3*(x+z)-sqrtF((3*x+z)*(x+3*z)));
            u=sel(arc,(.5f+angle*.15915494309f)*perimeter,u);
        }
    }
    F horizontal(const colonies::Surface& s,F du)const{
        if(!any(curve>.5f))return du;
        F x=s.coordinates.x/hi(.00001f,s.extents.x);
        F z=s.coordinates.z/hi(.00001f,s.extents.z);
        return sel(curve>.5f,s.incident.x*z-s.incident.z*x,du);
    }
    void order(const colonies::Surface& s,F& storey,F& scale)const{
        auto lot=valid>.5f;
        auto home=absF(program-1.f)<.5f;
        F floor=sel(home,F(3.26f),sel(program>6.5f,F(4.08f),F(3.88f)));
        F height=2.f*s.extents.y;
        F count=hi(1.f,floorF(.5f+height/floor));
        F pitch=lo(6.4f,hi(2.45f,height/count));
        storey=sel(lot,pitch,storey);
        F module=sel(home,F(2.105f),sel(program>6.5f,F(1.295f),F(1.56f)));
        module=sel(absF(program-2)<.5f,F(1.98f),module);
        F opening=sel(curve>.5f,perimeter,sel(absF(s.normal.x)>.64f,2*s.extents.z,2*s.extents.x));
        F spans=hi(1,floorF(.5f+opening/module));
        scale=sel(lot,lo(2.73f,hi(.78f,opening/spans)),scale);
    }
    // A population change dims a stable sequence of rooms and floors.
    // Ranks blend continuously, including when a distant facade covers
    // many offices. Street retail and residences use warmer lamps.
    void lamps(F id,F cell,F floor,F mixedX,F mixedY,F& amount,V& source,const Watch* watch=nullptr,F* power=nullptr)const{
        const auto live=valid>.5f;
        F address=frac(id*(1.f/32768.f))*8192.f+style*47.f;
        F apartment=floorF(cell*.3333333333f);
        F group=dice(address+23.f,1.43f*floor);
        F office=dice(address+apartment*13.f,floor+81.f);
        F fade=sat(mixedX*.57f+mixedY*.56f);
        auto home=absF(program-1.f)<.5f;
        auto shop=(program<.5f)&(floor<.5f);
        if(watch){
            // A lease occupies a suite of three bays. Floors and stacked
            // suites share hours. A home can stay lit after an adjoining
            // lab or office closes, independently of solar exposure.
            F tenant=dice(address*.297f+floorF(floor*.3333333f),83.16f);
            F establishment=dice(address*.67f,136.72f);
            F lease=dice(address+floorF(apartment*.5f),floorF(floor*.21f)*5.71f);
            auto retail=shop|((program<3.5f)&(floor<.6f)&(tenant>.46f));
            auto dwelling=home|((program>6.5f)&(tenant>.659f))|
                               ((program<.5f)&(floor>.5f)&(lease>.518f));
            auto plant=(program>3.5f)&(program<6.5f);
            auto rail=(absF(program-3)<.5f);
            F shift=sel(dwelling,F(watch->homes),F(watch->work));
            shift=sel(retail,F(watch->shops),shift);
            shift=sel(plant,.112f+watch->work*.54f,shift);
            shift=sel(rail,.245f+watch->shops*.61f,shift);
            F service=sat(.462f+.711f*establishment+.385f*(tenant-.5f));
            // Public night-time movement requires perimeter and route
            // lighting while shops are closed. Labs retain a night shift.
            F serviceFloor=mask(1.f,frac((floor+3)*.125f)<.084f);
            F minimum=sel(retail,F(.41f),sel(plant,F(.32f),sel(dwelling,F(.21f),F(.07f))));
            F demand=sat((hi(shift,minimum)+.104f*serviceFloor)*occupied*service);
            F rank=sel(dwelling,office,.67f*group+.203f*tenant+.127f*lease);
            rank=sat((rank-.159f)*1.31f);
            F on=smooth(-.065f,.052f,demand-rank);
            // Closed commercial floors retain a few safety/cleaning
            // lights in the service bays. Empty homes do not.
            F patrol=smooth(.908f,.995f,office)*sel(dwelling,F(.037f),F(.51f));
            F wick=hi(on,patrol)*(.549f+.451f*dice(apartment*19.f+address,floor*2.35f));
            F typical=sel(dwelling,F(.003f),F(.024f));
            // The first public pressure deck needs a staffed access
            // bay on every shift. A closed shop can keep its service desk
            // occupied while nearby apartments sleep. Feed that circuit
            // through the same studio luminaires, glazing and shutters.
            F duty=0;
            if(pressure){
                auto publicDeck=(floor<.5f)&(mask(1.f,home)<.5f)&
                                (retail|rail|plant|(program<.5f));
                F level=sel(rail,F(.57f),sel(plant,F(.507f),F(.455f)));
                duty=mask((.726f+.274f*service)*level*hi(request,watch->twilight),
                          publicDeck&(occupied>.019f));
            }
            F standby=duty*(1.f-sat(.5f+(demand-.5f)*1.05f));
            wick=hi(wick,duty);
            F effective=mix(wick,(demand+typical)*.769f+standby,fade);
            effective=effective*(.841f+.293f*establishment)*smooth(.0f,.105f,occupied);
            F shade=sel(dwelling,F(.113f),sel(retail,F(.277f),F(.694f)));
            shade=sel(plant,F(.512f),shade);
            F warmth=sat(shade+.386f*(establishment-.5f)+(.323f*(lease-.5f)+.28f*(group-.5f))*(1-fade));
            V tint=mix(V(1.09f,.594f,.276f),V(.714f,.869f,1.046f),warmth);
            if(power){
                F gain=(.841f+.293f*establishment)*smooth(.0f,.105f,occupied);
                // The power moment of a uniform dimmer between 54.9% and
                // 100%. A random unlit room contributes zero, so its lit
                // probability appears once, not twice, in the expectation.
                F raw=sq(wick*gain);
                F chance=sel(dwelling,.159f+demand*(1.f/1.31f),
                             .5f+(demand-.5f)*1.05f);
                F expected=sq(gain)*(.6168f*sat(chance+.006f)+duty*standby);
                *power=mask(mix(raw,expected,fade),live);
            }
            amount=sel(live,effective,amount);
            source=sel(live,tint,source);
            return;
        }
        F rank=.223f*group+.777f*office;
        F on=smooth(-.039f,.039f,occupied-rank);
        on=sel(occupied<.001f,F(0),sel(occupied>.999f,F(1),on));
        F physical=mix(on*(.434f+.566f*dice(apartment*19.f+address,floor*2.35f)),.717f*occupied,fade);
        F warmth=sel(home|shop,F(.241f),F(.657f));
        F tone=mix(warmth,dice(address+apartment,31.f*floor),.362f*(1.f-.81f*fade));
        V bulb=mix(V(1.07f,.647f,.347f),V(.718f,.875f,.996f),smooth(.21f,.812f,tone));
        if(power){
            F raw=on*(.434f+.566f*dice(apartment*19.f+address,floor*2.35f));
            *power=mask(mix(sq(raw),.5408f*occupied,fade),live);
        }
        amount=sel(live,physical,amount);
        source=sel(live,bulb,source);
    }
    inline F layout(F id,F cell,F floor,F tint)const{
        auto home=absF(program-1.f)<.5f;
        F address=frac(id*(1.f/32768.f))*8192.f+style*47.f;
        F tenant=dice(address*.297f+floorF(floor*.3333333f),83.16f);
        F lease=dice(address+floorF(floorF(cell*.3333333333f)*.5f),floorF(floor*.21f)*5.71f);
        auto retail=((program<.5f)&(floor<.5f))|((program<3.5f)&(floor<.6f)&(tenant>.46f));
        auto dwelling=home|((program>6.5f)&(tenant>.659f))|
                               ((program<.5f)&(floor>.5f)&(lease>.518f));
        auto production=(program>3.5f)&(program<6.5f);
        return sel(retail,F(2),sel(dwelling,F(1),sel(production|(tint>.907f),F(3),F(0))));
    }
    // Trace short rays from each window into a metrically bounded room.
    // The local ray stops at a wall, floor or ceiling before entering any
    // adjacent room. All three openings share the same furniture address.
    __attribute__((noinline)) void inside(F x,F y,F length,F width,F ceiling,
                       F a,F b,F c,F seed,F offset,F light,F focus,V& paint,F& glow,F id,F cell,F floor)const{
        auto close=focus>.001f;
        auto selection=close;
        if(!any(close))return;
        auto flip=seed>.5f;
        x=sel(flip,width-x,x);
        a=sel(flip,-a,a);
        F ix=1/signCopy(hi(.00001f,absF(a)),a);
        F iy=1/signCopy(hi(.00001f,absF(b)),b);
        F iz=1/hi(.023f,c);
        F nearest=length,weight=0;
        V albedo(0);
        F energy=0;
        V wood=mix(V(.192f,.091f,.036f),V(.361f,.207f,.109f),seed);
        V accent=mix(V(.093f,.217f,.198f),V(.419f,.126f,.065f),offset);
        const V edge(.129f,.136f,.139f),steel(.312f,.349f,.367f);
        const V olive(.168f,.261f,.083f),ivory(.662f,.594f,.491f);
        auto box=[&](F cx,F cy,F cz,F X,F Y,F Z,V tint,F lamp){
            F ax=(cx-x)*ix,bx=absF(ix)*X;
            F ay=(cy-y)*iy,by=absF(iy)*Y;
            F az=(cz-Z)*iz,bz=(cz+Z)*iz;
            F entry=hi(az,hi(ax-bx,ay-by)),leave=lo(bz,lo(ax+bx,ay+by));
            auto live=selection&close&(entry<nearest)&(leave>entry);
            auto up=(ay-by>az)&(ay-by>ax-bx);
            auto front=az>hi(ax-bx,ay-by);
            F shade=sel(up,sel(b<0,F(1.12f),F(.51f)),sel(front,F(.886f),F(.617f)));
            F wick=lo(1.f,.15f+(leave-entry)/hi(.001f,size));
            nearest=sel(live,entry,nearest);
            weight=sel(live,wick,weight);
            albedo=sel(live,tint*shade,albedo);
            energy=sel(live,lamp*shade,energy);
        };
        F desk=lo(.89f,.223f*width),aim=width*(.471f+.156f*seed);
        F z=1.242f+.635f*offset;
        F choice=layout(id,cell,floor,offset);
        F span=lo(.977f,.317f*width);
        // Long tenancy, lobby or night shift. Every piece is clipped
        // against the same three-pane room. The four choices are per ray.
        selection=choice<.5f;
        if(any(close&selection)){
            box(.197f,.687f,z+.281f,.172f,.687f,.738f,wood,F(.516f));
            box(.214f,1.411f,z+.281f,.192f,.041f,.766f,ivory,F(.81f));
            box(width-.225f,.489f,z+.748f,.212f,.489f,.63f,accent,F(.463f));
            // Worktop and folded drawer supports span an actual 750 mm desk.
            box(aim,.764f,z,desk,.038f,.385f,wood,F(.668f));
            for(float s:{-1.f,1.f})
                box(aim+desk*.859f*s,.366f,z,.051f,.366f,.329f,edge,F(.178f));
            F centre=aim+desk*(offset-.5f)*.53f;
            box(centre,.924f,z+.09f,.034f,.133f,.043f,steel,F(.318f));
            box(centre,1.213f,z+.086f,.317f,.193f,.049f,edge,F(.151f));
            box(centre,1.213f,z+.031f,.296f,.164f,.012f,V(.143f,.233f,.315f),.083f+.946f*light);
            F chair=aim+desk*(seed-.5f)*.613f;
            box(chair,.446f,z-.631f,.247f,.047f,.243f,accent,F(.471f));
            box(chair,.689f,z-.823f,.231f,.251f,.043f,accent,F(.408f));
            box(chair,.213f,z-.631f,.057f,.213f,.059f,edge,F(.17f));
        }
        selection=absF(choice-1)<.5f;
        if(any(close&selection)){
            // Deep fabric sofa, upholstery rolls and two cushions. A
            // low table faces the view and a lamp sits left of the sofa.
            V cloth=mix(V(.512f,.489f,.421f),V(.199f,.297f,.297f),offset);
            F aim=width*.526f;
            box(aim,.229f,z+.31f,span,.177f,.469f,wood,F(.388f));
            box(aim,.431f,z+.297f,span,.119f,.472f,cloth,F(.624f));
            box(aim,.681f,z+.681f,span,.347f,.118f,cloth,F(.731f));
            for(float s:{-1.f,1.f}){
                box(aim+span*(.921f*s),.508f,z+.297f,.106f,.213f,.457f,cloth,F(.578f));
                box(aim+span*(.592f*s),.697f,z+.397f,.156f,.18f,.144f,accent,F(.562f));
            }
            box(aim,.429f,z-.526f,span*.772f,.041f,.268f,wood,F(.613f));
            box(aim,.196f,z-.526f,span*.469f,.196f,.186f,edge,F(.396f));
            box(.316f,.769f,z,.022f,.719f,.021f,steel,F(.415f));
            box(.316f,1.37f,z,.193f,.16f,.176f,ivory,F(2.15f));
            box(width-.296f,.388f,1.069f,.237f,.257f,.241f,wood,F(.371f));
            box(width-.296f,.797f,1.069f,.269f,.31f,.263f,olive,F(.418f));
        }
        selection=absF(choice-2)<.5f;
        if(any(close&selection)){
            // Counter, refrigerated display, shelving with stock bands
            // and toe lights. The entry path is clear on the left.
            F x=width*.613f;
            box(x,.419f,1.051f,span,.419f,.377f,accent,F(.638f));
            box(x,.873f,1.051f,span+.035f,.043f,.408f,ivory,F(.911f));
            box(x,1.316f,1.331f,span,.451f,.063f,steel,F(.446f));
            for(int i=0;i<3;i++){
                double y=.96+.341*i;
                box(x,y,1.017f,span,.026f,.321f,steel,F(1.379f));
                box(x,y+.126f,1.141f,span*.868f,.094f,.147f,i==0?wood:i==1?olive:ivory,F(1.06f));
            }
            box(x,.176f,.642f,span*.907f,.021f,.034f,ivory,F(1.617f));
            box(.252f,1.267f,z,.186f,1.227f,.748f,wood,F(.528f));
            for(int i=0;i<4;i++)box(.244f,.38f+i*.627f,z-.72f,.151f,.162f,.063f,ivory,F(.745f));
        }
        selection=choice>2.5f;
        if(any(close&selection)){
            // Enclosed equipment racks, a steel transfer table, service
            // lights at the two pressure manifolds and a slotted vent.
            for(float side:{.25f,.76f}){
                F q=width*side;
                box(q,1.036f,z+.316f,.372f,1.036f,.446f,steel,F(.63f));
                box(q,1.291f,z-.136f,.304f,.617f,.037f,edge,F(.211f));
                for(int j=0;j<3;j++)
                    box(q,.866f+j*.421f,z-.177f,.263f,.061f,.023f,
                        j==0?olive:j==1?accent:ivory,F(1.685f));
            }
            box(width*.492f,.831f,.749f,span,.082f,.217f,steel,F(.711f));
            box(width*.492f,.391f,.749f,.127f,.391f,.167f,edge,F(.388f));
            box(width*.492f,ceiling-.273f,z,span,.116f,.794f,edge,F(.238f));
        }
        selection=close;
        // Diffuser suspended by a narrow stem below the ceiling.
        F drop=.36f+.41f*seed;
        box(aim,ceiling-drop*.5f,z+.19f,.021f,drop*.5f,.024f,steel,F(.281f));
        box(aim,ceiling-drop,z+.19f,.339f,.064f,.144f,ivory,F(1.931f));
        // Sparse equipment rack on the side wall.
        F rack=width-.279f;
        for(int i=0;i<3;i++){
            F side=1.318f+.372f*i;
            box(rack,side,z+.739f,.231f,.031f,.638f,wood,F(.459f));
            box(rack,side+.134f,z+.531f,.131f,.118f,.24f,
                i==0?steel:i==1?olive:accent,F(.455f));
        }
        F blend=focus*weight;
        paint=mix(paint,albedo*(.842f+.158f*light),blend);
        glow=mix(glow,energy*(.008f+.831f*light),blend);
    }
    // Correct the plain material treatment for this parcel's construction
    // system. Use derivatives of the same cut profile for the normal,
    // a darker joint bed and the worn edge of a standing seam.
    __attribute__((noinline)) void lining(const colonies::Surface& s,F u,F v,F up,F id,F skin,
                                  V& n,V& paint,F& metal,F& rough)const{
        auto is=[&](int mat){return absF(skin-float(mat))<.5f;};
        auto stone=is(brick)|is(limestone)|is(basalt);
        auto sheet=is(enameled)|is(tiles)|is(patina)|is(rust)|is(iron)|is(gunmetal)|is(roof);
        auto validWall=(valid>.5f)&(stone|sheet);
        if(!any(validWall))return;
        V tangent=unitOrZero(cross(n,V(0,1,0)));
        V uplift=cross(tangent,n);
        F lateral=0,vertical=0;
        V tone=paint;
        F identity=frac(id*(1.f/32768.f))*8192.f;
        F fine=smooth(.212f,.031f,size);
        F relief=smooth(.631f,.114f,size);
        F seed=dice(identity,style);
        F rise=lo(up,2*s.extents.y-up);
        F socket=1-.177f*smooth(.37f,.013f,rise)*relief;
        if(any(stone&validWall)){
            auto clay=is(brick);
            const F dy=sel(clay,F(.075f),F(.463f)),dx=sel(clay,F(.225f),F(1.247f));
            const F course=floorF(up/dy),offset=frac(course*.5f);
            F u0=(u/dx)+offset;
            F batch=dice(identity+floorF(u0),course);
            F aggregate=dice(floorF(u*81.f)+identity,v*92.f);
            F d=(frac(u0+.5f)-.5f)*dx,e=(frac(up/dy+.5f)-.5f)*dy;
            F mortar=hi(line(d,.01f),line(e,.01f));
            F average=.01f/dx+.01f/dy-.0001f/(dx*dy);
            F visible=smooth(.93f,.17f,size/dy);
            F joints=mix(average,mortar,visible);
            F change=.284f*(batch-.5f)*smooth(.92f,.11f,size/dx);
            change=change+.122f*(aggregate-.5f)*smooth(.036f,.003f,size);
            V stonePaint=tone*(1+change);
            V fired=mix(V(.365f,.174f,.135f),V(.729f,.419f,.244f),seed*.79f+batch*.21f*visible);
            V panel=sel(clay,fired*(1+change),stonePaint);
            V grout=sel(clay,V(.624f,.559f,.493f),panel*.462f);
            tone=sel(stone,mix(panel,grout,joints),tone);
            lateral=mask((line(d-.008f,.009f)-line(d+.008f,.009f))*.133f*visible,stone);
            vertical=mask((line(e-.009f,.011f)-line(e+.009f,.011f))*.149f*visible,stone);
            rough=sel(validWall&stone,.698f+.103f*batch*visible+.077f*joints,rough);
            metal=sel(validWall&stone,F(.008f),metal);
        }
        if(any(sheet&validWall)){
            F panel=(frac(u*(1/.43f)+.5f)-.5f)*.43f;
            F bead=bands(u,.43f,.029f),slot=bands(u+.022f,.43f,.013f);
            F joint=hi(bands(v,4.23f,.027f),bands(u,1.72f,.046f));
            F salt=dice(identity+floorF(u/.43f),floorF(v/4.23f));
            F age=.084f*(salt-.5f)*relief;
            F pin=bands(v-.022f,.261f,.023f)*bands(u-.05f,.43f,.017f);
            F streak=smooth(.67f,.98f,salt)*smooth(1.13f,.069f,absF(v-floorF(v/4.23f)*4.23f));
            V layer=tone*(1+age+.194f*bead-.279f*slot-.48f*joint-.129f*pin);
            layer=mix(layer,V(.221f,.182f,.137f),.214f*streak*relief);
            layer=mix(layer,V(.326f,.279f,.211f),mask(.149f*seed,is(patina)|is(rust)));
            tone=sel(sheet,layer,tone);
            lateral=sel(sheet,.223f*(line(panel-.011f,.013f)-line(panel+.011f,.013f))*fine
                                +.011f*(salt-.5f)*relief,lateral);
            rough=sel(validWall&sheet,hi(.151f,rough+.134f*joint-.072f*bead+.081f*seed),rough);
        }
        paint=sel(validWall,tone*socket,paint);
        n=sel(validWall,unitOrZero(n+tangent*lateral+uplift*vertical),n);
    }
};
}
