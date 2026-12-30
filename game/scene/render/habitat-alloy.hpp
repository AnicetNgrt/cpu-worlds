#pragma once
#include "parts.hpp"
#include "habitat-cargolight.hpp"
#include "habitat-lamp.hpp"
#include "metal.hpp"
#include "habitat-radiance.hpp"
#include "habitat-watch.hpp"
#include "habitat-seat.hpp"
#include "habitat-berth.hpp"
#include "habitat-hullwork.hpp"
#include "habitat-sunhouse.hpp"
#include "habitat-coach.hpp"
#include "habitat-traveller.hpp"

namespace peri::yard {
// Approximate cylindrical charts. Spacings are physical metres and all
// pattern widths are filtered against the current projected ray cone.
inline F azimuth(F x,F z){
    F a=absF(x),b=absF(z),q=lo(a,b)/hi(.00001f,hi(a,b));
    F phi=q*(.7853981634f+.273f*(1.f-q));
    phi=sel(a>b,1.570796327f-phi,phi);
    phi=sel(z<0,3.141592654f-phi,phi);
    return signCopy(phi,x);
}
struct Substrate {Vec color;float metal,rough;};
inline constexpr Substrate properties[]={
    {{.839f,.833f,.809f},.057f,.713f},{{.886f,.904f,.934f},.201f,.411f},
    {{.637f,.682f,.731f},.374f,.337f},{{.591f,.639f,.706f},.797f,.342f},
    {{.097f,.116f,.148f},.446f,.432f},{{.994f,.667f,.223f},.869f,.271f},
    {{.776f,.498f,.248f},.769f,.309f},{{.227f,.261f,.296f},.631f,.328f},
    {{.011f,.015f,.026f},.361f,.691f},{{.051f,.244f,.357f},.624f,.227f},
    {{.754f,.749f,.68f},.41f,.556f},{{.061f,.115f,.259f},.727f,.174f},
    {{.046f,.151f,.218f},.761f,.163f},{{.187f,.209f,.251f},.637f,.293f},
    {{.35f,.392f,.449f},.717f,.386f},{{.498f,.522f,.603f},.713f,.334f},
    {{.406f,.432f,.499f},.698f,.384f},{{.913f,.366f,.071f},.138f,.467f},
    {{.06f,.075f,.098f},.158f,.62f},{{.103f,.116f,.138f},.58f,.465f},
    {{.701f,.744f,.804f},.482f,.37f},{{.027f,.073f,.102f},.458f,.139f},
    {{.796f,.891f,.942f},.171f,.28f},{{.918f,.675f,.17f},.164f,.322f},
    {{.78f,.207f,.097f},.17f,.31f},{{.083f,.619f,.418f},.17f,.28f},
    {{.02f,.045f,.084f},.449f,.213f},{{.611f,.418f,.277f},.36f,.331f},
    {{.067f,.077f,.092f},.143f,.723f},{{.082f,.094f,.109f},.67f,.46f},
    {{.031f,.036f,.059f},.18f,.691f},{{.061f,.226f,.196f},.57f,.202f},
    {{.481f,.493f,.572f},.352f,.47f},{{.902f,.962f,.923f},.45f,.34f},
    {{.861f,.655f,.384f},.884f,.228f},{{.364f,.282f,.177f},.82f,.24f},
    {{.582f,.517f,.489f},.711f,.38f},{{.22f,.231f,.231f},.327f,.67f},
    {{.886f,.904f,.934f},.138f,.529f},{{.031f,.099f,.159f},.508f,.14f},
    {{.336f,.374f,.396f},.331f,.429f},{{.809f,.847f,.873f},.168f,.424f},
    {{.407f,.453f,.467f},.419f,.377f}
};
static_assert(sizeof(Substrate)==5*sizeof(float));
// Integrate broad reflections at the real angular radii and positions
// of the two brightest globes. The rough lobe deliberately keeps only
// colour bands, cloud fields and the major ring divisions.
struct PlanetLobe {
    Vec axis;
    float ratio,cosine;
    explicit PlanetLobe(Pt center,double radius){
        axis=center.unit().f();
        ratio=std::min(.999999f,float(radius/std::max(.000001,center.size())));
        cosine=std::sqrt(std::max(.0f,1.f-ratio*ratio));
    }
    template<bool giant> V sample(V view,F rough)const{
        if(ratio<.0017f)return V(0);
        V target(axis);
        F on=dot(view,target);
        F spread=.0018f+sq(rough)*(.135f+.066f*ratio);
        F coverage=ease(sat(.5f+.5f*(on-cosine)/spread));
        // The entire ring lies inside its bounding sphere. Use its actual
        // angular radius and retain the same lane mask in the return value.
        F cutoff=cosine-spread;
        if constexpr(giant){
            const float edge=1.892f*ratio;
            cutoff=lo(cutoff,edge>=1.f?-1.001f:std::sqrt(1.f-edge*edge)-.0002f);
        }
        auto visible=on>cutoff;
        if(!any(visible))return V(0);
        F rise=sqrtF(hi(0,sq(on)-cosine*cosine));
        F depth=on-rise;
        V normal=unitOrZero(view*depth-target);
        F keylight=.08f+.92f*smooth(-.087f,.76f,dot(normal,key()));
        F border=pow4(1-sat(rise/hi(.00001f,ratio)));
        V paint;
        if constexpr(giant){
            F lane=dot(normal,ringAxis());
            F clouds=.44f+.32f*sine(42*lane+.37f*sine(18*normal.x))+.15f*sine(16*lane);
            paint=mix(V(.43f,.199f,.158f),V(.92f,.759f,.599f),clouds);
            paint=paint*keylight+V(.34f,.286f,.232f)*border;
            F divisor=dot(view,ringAxis());
            F z=dot(target,ringAxis())/signCopy(hi(.00002f,absF(divisor)),divisor);
            V q=view*z-target;
            F r=sqrtF(dot(q,q))/hi(.00001f,ratio);
            F ring=mask(smooth(1.038f,1.126f,r)*smooth(1.891f,1.79f,r),
                        (z>0)&((z<depth)|(coverage<.01f)));
            ring=ring*(1-.83f*smooth(.074f,.021f,absF(r-1.594f)));
            return mask(mix(paint*coverage,V(.596f,.448f,.399f),ring*.76f),visible);
        }else{
            F cloud=noise(normal*7.9f);
            paint=mix(V(.054f,.224f,.485f),V(.213f,.282f,.108f),smooth(.11f,.36f,noise(normal*2.35f)));
            paint=mix(paint,V(.792f,.907f,1.f),smooth(.053f,.447f,cloud));
            return mask((paint*keylight+V(.106f,.183f,.417f)*border)*coverage,visible);
        }
    }
};
struct PlanetLight {
    PlanetLobe ocean,giant;
    std::unique_ptr<Observatory> survey;
    metropolis::Watch watch;
    const Axes* frame=nullptr;
    explicit PlanetLight(const Camera& c,bool local=false,const Axes* site=nullptr):
        ocean(point(world[0].pos)-point(c.pos),world[0].radius),
        giant(point(world[1].pos)-point(c.pos),world[1].radius){
        frame=site;
        if(local)watch.set(c,site);
        if(Observatory::enabled())survey=std::make_unique<Observatory>(c,local,frame);
    }
};
struct Finish {
    const PlanetLight& skies;
    const paths::Scene* scene=nullptr;
    const paths::BounceMap* map=nullptr;
    int x=0,y=0;
    F size=1.f;
    const CargoLight* work=nullptr;
    F edge(F x,float half)const{
        return lo(sat((half-absF(x))/size+.5f),2*half/size);
    }
    static F lattice(F p,F width,float pitch,float half){
        // Integrate all whole periods first. Removing one period moves
        // the centre by half a period. Compute the two residual overlaps
        // in local coordinates so submillimetre rails remain measurable.
        F count=floorF(width*(1.f/pitch));
        F rem=hi(0,width-count*pitch);
        F d=absF(frac(p*(1.f/pitch)+(.5f-.5f*count))-.5f)*pitch;
        F span=lo(2*half,rem);
        F reach=.5f*rem+half;
        F A=lo(span,hi(0,reach-d));
        F B=lo(span,hi(0,reach-(pitch-d)));
        return sat((count*(2*half)+A+B)/width);
    }
    F lines(F c,float every,float width)const{return lattice(c,size,every,width);}
    static F dice(F a,F b){
        return rand(addi(muli(toI(floorF(a)),871921),toI(floorF(b))));
    }
    static F seven(F x,F y,F digit){
        auto is=[&](int n){return absF(digit-float(n))<.5f;};
        auto no=[&](int n){return absF(digit-float(n))>.5f;};
        F a=absF(x);
        F horizontal=smooth(1.05f,.79f,a);
        F cap=smooth(.205f,.087f,absF(y-.9f))*horizontal;
        F floor=smooth(.205f,.087f,absF(y+.9f))*horizontal;
        F middle=smooth(.152f,.073f,absF(y))*horizontal;
        F vertical=smooth(.242f,.109f,absF(a-.791f))*smooth(1.f,.77f,absF(y));
        auto leftTop=is(0)|is(4)|is(5)|is(6)|is(8)|is(9);
        auto leftBottom=is(0)|is(2)|is(6)|is(8);
        auto left=((y>0)&leftTop)|((y<0)&leftBottom);
        auto right=((y>0)&no(5)&no(6))|((y<0)&no(2));
        F sides=mask(vertical,((x<0)&left)|((x>0)&right));
        F bars=hi(mask(cap,no(1)&no(4)),mask(floor,no(1)&no(4)&no(7)));
        return hi(hi(sides,bars),mask(middle,no(0)&no(1)&no(7)));
    }
    using Selection=decltype(F(0)<F(1));
    struct Chart { Selection vertical,edge; };
    static inline Chart facets(const Surface& hit){
        // The hull is intersected in box coordinates. Compare *physical*
        // normal components before choosing the two tangent coordinates.
        // On wide, shallow bevels the unit-box normal is misleading.
        auto side=absF(hit.normal.x)>sel(hit.kind>2.5f,F(.5f),F(.998f));
        Selection cap=(absF(hit.normal.y)>.998f)&(hit.kind<2.5f);
        auto built=hit.kind>2.5f;
        if((Kit::tower()&1)&&any(built)){
            V v=absV(hit.normal),e=hit.extents;
            F a=v.x*e.z,b=v.z*e.x;
            auto cross=hi(a,b)*e.y<v.y*e.x*e.z;
            side=((hit.kind<2.5f)&side)|(built&(mask(1.f,cross)<.5f)&(a>b));
            cap=cap|(built&cross);
        }
        return {cap,side};
    }
    // Integrate over the closed openings on either side of the nearest
    // support. A pixel up to one bay wide overlaps at most two modules.
    // Moving its centre through a mullion now changes the lit area
    // continuously even if the two cabins keep completely different hours.
    __attribute__((noinline)) void cabins(const Surface& hit,F u,F v,F view,F footprint,F id,
                                           V& paint,V& light,F enabled)const{
        auto [top,edge]=facets(hit);
        V incoming=hit.incident;
        F horizontal=sel(edge,incoming.z,incoming.x);
        auto round=(hit.kind>.5f)&(hit.kind<2.5f)&(absF(hit.normal.y)<.998f);
        if(any(round)){
            V p=hit.coordinates;
            F r2=hi(.00001f,p.x*p.x+p.z*p.z);
            F sweep=(p.z*incoming.x-p.x*incoming.z)*hit.extents.x/r2;
            horizontal=sel(round,sweep,horizontal);
        }
        F vertical=sel(top,incoming.z,incoming.y);
        F slope=1.f/hi(.242f,view);
        auto width=[&](F axis){return hi(.00049f,footprint)*sqrtF(1+sq(axis*slope));};
        const F sx=width(horizontal),sy=width(vertical);
        struct Part {F address,area,bulk,from,to;};
        auto cuts=[](F p,F extent,float pitch,float post,float frame,float period,Part* out){
            F span=lo(1.f,extent*(1.f/pitch));
            F center=p*(1.f/pitch);
            F owner=floorF(center),drift=sel(center-owner>.5f,1.f,-1.f);
            F a=center-.5f*span,b=center+.5f*span;
            for(int j=0;j<2;j++){
                F cell=j?owner+drift:owner;
                F first=cell-floorF((cell+.5f)/period)*period;
                F l=sel(first<.5f,frame/pitch,F(0));
                F r=sel(first>period-1.5f,frame/pitch,F(0));
                F begin=hi(a-cell,l),end=lo(b-cell,1-r);
                F bulk=hi(0,end-begin)/span;
                begin=hi(begin,post/pitch);
                end=lo(end,1-post/pitch);
                out[j]={cell,hi(0,end-begin)/span,bulk,(cell+begin)*pitch,(cell+end)*pitch};
            }
        };
        Part column[2],row[2];
        cuts(u,sx,3.64f,.304f,.672f,5.f,column);
        cuts(v,sy,3.32f,.433f,.61f,4.f,row);
        auto combined=[](Part* q){return q[0].area+q[1].area;};
        auto gap=[](Part* q){return q[0].bulk+q[1].bulk;};
        F pane=combined(column)*combined(row),clear=gap(column)*gap(row);
        F far=smooth(.84f,2.4f,hi(sx*(1/3.64f),sy*(1/3.32f)));
        // Far values are area integrals over a complete 5 by 4 facade,
        // with the independent cabin and shade ranks integrated on [0,1].
        F bars=mix(1-clear+.52f*(clear-pane),.302655f,far);
        paint=mix(paint,V(.585f,.619f,.691f),enabled*sat(bars));
        auto integral=[](F x,float period,float half){
            F f=(x+half)*(1.f/period);
            return floorF(f)*(2*half)+lo(2*half,frac(f)*period);
        };
        auto suite=id>19.5f;
        F seed=mask(id*151.f,suite);
        V emission(0);
        for(auto& q:row){
            if(!any((enabled>.5f)&(q.area>0)))continue;
            F delta=integral(q.to,.59f,.153f)-integral(q.from,.59f,.153f);
            F blinds=.79f+.21f*sat(delta/hi(.0004f,q.to-q.from));
            for(auto& p:column){
                F area=enabled*p.area*q.area;
                if(!any(area>0))continue;
                F lamp=dice(p.address+seed,q.address-seed);
                F shades=smooth(.51f,.69f,lamp)*blinds;
                V tint=mix(V(1.37f,.742f,.327f),V(.609f,.864f,1.14f),smooth(.59f,.79f,lamp));
                if(any(suite)){
                    F room=dice(floorF((p.address+.5f)*(1.f/3))+317.f*id,floorF((q.address+.5f)*.5f));
                    V interior=mix(V(.941f,.589f,.34f),V(.607f,.698f,.771f),smooth(.574f,.893f,room));
                    tint=sel(suite,interior,tint);
                    shades=sel(suite,(.105f+.895f*smooth(.333f,.713f,room))*(.21f+.823f*shades),shades);
                }
                emission=emission+tint*(shades*area*.844f);
            }
        }
        V average=sel(suite,V(.099281f,.082527f,.071228f),V(.134212f,.143274f,.163465f));
        F rail=integral(v+.5f*sy,3.32f,.047f)-integral(v-.5f*sy,3.32f,.047f);
        light=light+mix(emission,average*enabled,far)
                   +V(.268f,.537f,.751f)*(sat(rail/sy)*enabled*sel(suite,.16f,F(1)));
    }
    // Every eighth cell carries a string and every fifth string a
    // busbar. Integrate their union including occlusion at intersections.
    // All pitches here are in metres in the solar blanket's local chart.
    __attribute__((noinline)) void photovoltaics(const Surface& hit,F u,F v,F view,F footprint,
                                                  V& paint,F& rough,F panel)const{
        auto [top,edge]=facets(hit);
        V incoming=hit.incident;
        F slope=1.f/hi(.242f,view);
        auto width=[&](F axis){return hi(.00049f,footprint)*sqrtF(1+sq(axis*slope));};
        const F sx=width(sel(edge,incoming.z,incoming.x)),sy=width(sel(top,incoming.z,incoming.y));
        struct Part {F address,adjacent,fraction,bus,wire,active;};
        auto strip=[](F p,F extent,float pitch,float string,float bar){
            F a=p-.5f*extent,b=p+.5f*extent;
            auto interval=[&](float w,float hw){return lattice(p,extent,w,hw);};
            F bus=interval(pitch*40,bar);
            F wire=hi(0.f,interval(pitch*8,string)-interval(pitch*40,string));
            F grid=hi(0.f,interval(pitch,.0028f)-interval(pitch*8,.0028f));
            F x=p/(pitch*8);
            F C=floorF(x),delta=x-C-.5f;
            F next=sel(delta>0,1.f,-1.f);
            F q=lo(1.f,extent/(pitch*8));
            // Address the two visible cells on either side of the nearest
            // string. Intersect the interval with the blue interior only.
            F separator=(C+.5f)+next*.5f;
            F rel=separator-floorF((separator+.5f)*.2f)*5;
            F metal=sel(rel<.5f,F(bar),F(string))/(pitch*8);
            F overlap=hi(0,.5f*q+absF(delta)-.5f-metal);
            F left=sat(overlap/hi(.00001f,q*(1-bus-wire)));
            return Part{C,C+next,left,bus,wire,grid};
        };
        auto x=strip(u,sx,.173f,.013f,.075f);
        auto y=strip(v,sy,.174f,.014f,.061f);
        F F0=mix(dice(x.address,y.address),dice(x.adjacent,y.address),x.fraction);
        F F1=mix(dice(x.address,y.adjacent),dice(x.adjacent,y.adjacent),x.fraction);
        F fade=smooth(.82f,2.1f,hi(sx*(1/1.384f),sy*(1/1.392f)));
        F foil=mix(mix(F0,F1,y.fraction),.5f,fade);
        F inside=(1-x.bus)*(1-y.bus);
        F freeX=1-x.bus-x.wire,freeY=1-y.bus-y.wire;
        F substrate=freeX*freeY;
        F cell=hi(0,substrate-(freeX-x.active)*(freeY-y.active));
        F factor=substrate*(.31f*foil+.32f*(1-view))+.46f*cell;
        V base(.042f,.066f,.17f);
        V blue=base*substrate+(V(.204f,.243f,.451f)-base)*factor;
        V metal=V(.372f,.256f,.221f)*(inside-substrate)+V(.807f,.673f,.489f)*(1-inside);
        paint=mix(paint,blue+metal,panel);
        rough=sel(panel>.5f,.163f+.08f*(1-inside),rough);
    }
    IN_GLAZE V shade(const Surface& s,V d,F footprint,F visibility,bool incident=false,const paths::Contact* bounce=nullptr)
#ifdef PART_GLAZE
    {
        V p=s.coordinates,half=s.extents,n=unitOrZero(s.n);
        F code=hi(0,s.skin-1),id=floorF(code*(1.f/64.f)),skin=code-id*64;
        I index=muli(toI(skin),5);
        auto property=[&](int k){
            const auto* v=reinterpret_cast<const float*>(properties)+k;
#ifdef __AVX512F__
            return F(_mm512_i32gather_ps(index,v,4));
#else
            return F(_mm512_i32gather_ps(v,index,4));
#endif
        };
        auto is=[&](int k){return absF(skin-float(k))<.5f;};
        V paint(property(0),property(1),property(2));
        F metal=property(3),rough=property(4);
        F view=sat(-dot(n,d));
        size=hi(.00049f,footprint)*lo(3.21f,1/hi(.31f,view));
        auto [top,side]=facets(s);
        F u=sel(side,p.z,p.x);
        F v=sel(top,p.z,p.y);
        auto station=(s.kind>2.5f)&(mask(1.f,top)<.5f);
        auto roll=(s.kind>.5f)&(s.kind<2.5f)&(absF(s.normal.y)<.998f);
        if(any(roll))u=sel(roll,azimuth(p.x,p.z)*half.x,u);
        F tiny=smooth(.41f,.045f,size),sharp=smooth(.072f,.008f,size);
        auto capital=(id>59.5f)&(id<84.5f)&(s.kind>2.5f)&(half.y>250.f);
        auto fine=(mask(1.f,capital)<.5f)|(size<17.f);
        auto plates=fine&(is(fabric)|is(ceramic)|is(thermal)|is(enamel)|is(oxidized)|is(composite));
        auto quilt=fine&(is(fabric)|is(thermal)|is(gold)|is(film));
        F slopeNoise=0.f;
        auto dark=fine&(is(grill)|is(radiator)|is(heatTile)|is(shield));
        auto ship=id>19.5f;
        auto shell=fine&ship&(is(ceramic)|is(thermal)|is(enamel)|is(composite)|is(heatTile)|is(shield));
        auto rig=fine&(id>29.5f)&(is(graphite)|is(caution)|is(titanium)|is(burnish)|is(brass)|is(battered)|is(oxidized));
        if(any(rig)){
            F joint=hi(lines(u,4.78f,.029f),lines(v,2.38f,.019f));
            F panel=hi(lines(u,9.56f,.071f),lines(v,4.76f,.06f));
            F wash=.91f+.19f*dice(u/4.78f,v/2.38f);
            F gain=smooth(2.5f,.22f,size);
            V film=paint*((1.f-gain)+gain*wash);
            film=film*(1.f-.60f*joint-.23f*panel);
            F rub=lines(v+.11f,4.76f,.025f);
            film=mix(film,V(.203f,.194f,.187f),.28f*rub);
            paint=sel(rig,film,paint);
            rough=sel(rig,lo(.869f,rough+.083f*joint+.046f*panel),rough);
        }
        F dust=dice(u/2.4f,v/1.2f);
        F close=dice(u*17,v*21);
        F sx=0,sy=0;
        auto line=[](F p,F extent,float pitch,float half){return lattice(p,extent,pitch,half);};
        auto combine=[](F q,F r){return (q+r)-q*r;};
        if(any(plates|quilt|dark)){
            // Project both tangent axes independently. At grazing incidence a
            // narrow cross seam can still be resolved long after the along-
            // seam footprint covers more than one pressure tile.
            F au=sel(side,s.incident.z,s.incident.x);
            if(any(roll)){
                F r2=hi(.00001f,p.x*p.x+p.z*p.z);
                F sweep=(p.z*s.incident.x-p.x*s.incident.z)*half.x/r2;
                au=sel(roll,sweep,au);
            }
            F av=sel(top,s.incident.z,s.incident.y);
            F slope=1.f/hi(.242f,view);
            auto width=[&](F axis){return hi(.00049f,footprint)*sqrtF(1+sq(axis*slope));};
            sx=width(au);sy=width(av);
            F seam=combine(line(u,sx,2.4f,.019f),line(v,sy,1.2f,.018f));
            F flange=combine(line(u,sx,9.6f,.054f),line(v,sy,4.8f,.042f));

            if(any(plates|quilt)){
                // The four panel lots under a finite footprint share their
                // abrasion, blanket tension, albedo and normal perturbation.
                struct Mix{F cell,next,w;};
                auto neighbor=[](F p,F extent,float pitch){
                    F q=p*(1.f/pitch),span=lo(1,extent*(1.f/pitch));
                    F base=floorF(q),delta=(q-base)-.5f;
                    return Mix{base,base+signCopy(1.f,delta),sat(.5f-(.5f-absF(delta))/span)};
                };
                auto x=neighbor(u,sx,2.4f),y=neighbor(v,sy,1.2f);
                F a=mix(dust,dice(x.next,y.cell),x.w);
                F b=mix(dice(x.cell,y.next),dice(x.next,y.next),x.w);
                F far=smooth(.91f,2.47f,hi(sx*(1/2.4f),sy*(1/1.2f)));
                F filtered=mix(mix(a,b,y.w),.5f,far);
                dust=sel(plates|quilt,filtered,dust);
            }
            if(any(plates)){
                F micro=combine(line(u,sx,.6f,.004f),line(v,sy,.6f,.003f));
                F access=line(u-1.11f,sx,4.8f,.431f)*line(v-.47f,sy,2.4f,.231f);
                F wear=.168f*(dust-.5f)+.041f*(close-.5f)*sharp;
                F layer=1.f+wear-.325f*seam-.329f*flange-.176f*micro-.14f*access;
                paint=paint*sel(plates,layer,F(1));
            }
            if(any(quilt)){
                F foldA=line(u+v,width(au+av),.359f,.017f);
                F foldB=line(u-v,width(au-av),.359f,.017f);
                F fold=combine(foldA,foldB);
                auto fade=[&](float a,float b){
                    F length=sq(footprint)*(a*a+b*b+sq((au*a+av*b)*slope));
                    return 1.f/(1.f+length*(1.f/24.f)+sq(length)*(1.f/1152.f));
                };
                F q1=fade(13.f,21.4f),q2=fade(-18.1f,44.f);
                F crease=.558f*sine(13*u+21.4f*v)*q1+.235f*sine(44*v-18.1f*u)*q2;
                F wrinkle=crease*.47f+.41f*(dust-.5f);
                F dye=mask(.181f*wrinkle-.18f*fold,quilt);
                paint=paint*(1+dye);
                rough=rough+mask(.113f*wrinkle,quilt);
                V q=cross(n,V(.395f,.844f,-.41f));
                V tangent=n+q*mask(.177f*wrinkle,quilt);
                n=sel(quilt,unitOrZero(tangent),n);
                F variance=.311364f*(1.f-q1*q1)+.055225f*(1.f-q2*q2);
                slopeNoise=mask(variance*(.5f*.177f*.177f*.47f*.47f)*dot(q,q),quilt);
            }
            if(any(dark)){
                F fin=hi(lines(u,.211f,.017f),lines(v,2.93f,.034f));
                F tk=hi(lines(u,.18f,.007f),lines(v,.22f,.007f));
                F width=sel(is(heatTile),.65f*tk+.127f*seam,.38f*fin+.29f*flange+.12f*seam);
                paint=paint*(1.f-mask(width,dark)+mask(.21f*(dust-.5f),dark));
            }
        }
        V light(0);
        F panel=mask(1.f,is(solar)&fine);
        if(any(panel>0))photovoltaics(s,u,v,view,footprint,paint,rough,panel);
        auto aperture=is(stateroom)|is(greenhouse)|is(panorama);
        V roomLight(0);
        if(any(aperture&fine)){
            auto pressure=is(stateroom)&(s.kind<.5f)&(s.origin>511.5f)&(absF(s.normal.z)>.99f);
            auto planted=is(greenhouse)&(id<.5f)&(s.kind>2.5f)&
                (s.origin>Orchard::glassMark-.5f)&(s.origin<Orchard::glassMark+Sunhouse::count-.5f);
            auto tram=is(panorama)&(s.kind<.5f)&(s.origin>Orchard::saloonMark-.5f)&
                (s.origin<Orchard::saloonMark+31.5f);
            auto conventional=aperture&(mask(1.f,pressure|planted|tram)<.5f);
            if(any(conventional))cabins(s,u,v,view,footprint,id,paint,light,mask(1.f,conventional));
            if(any(planted)){
                F solar=sat(dot(n,key()))*visibility;
                if(::ephemeris::enabled())solar=solar*float(::ephemeris::sun().mainFlux);
                roomLight=Sunhouse::through(s,size,view,solar,planted,paint,metal,rough);
            }
            if(any(pressure)){
                WheelBay room;
                F solar=sat(dot(n,key()))*visibility;
                if(::ephemeris::enabled())solar=solar*float(::ephemeris::sun().mainFlux);
                roomLight=roomLight+room.trace(s,footprint,solar,view,mask(1.f,pressure),paint,metal,rough);
            }
            if(any(tram)){
                F solar=sat(dot(n,key()))*visibility;
                if(::ephemeris::enabled())solar=solar*float(::ephemeris::sun().mainFlux);
                roomLight=roomLight+CoachRoom::through(s,size,view,solar,tram,paint,metal,rough,d);
            }
        }
        if(any(is(airlock))){
            F r=sqrtF(p.x*p.x+p.z*p.z);
            F flange=hi(lines(r,.791f,.071f),lines(r,.246f,.013f));
            F latch=lines(azimuth(p.x,p.z),.5235988f,.031f);
            paint=paint*(1.-mask(.33f*flange+.23f*latch,is(airlock)));
            light=light+V(.435f,.638f,.94f)*mask(lines(r,4.75f,.081f),is(airlock));
        }
        if(any(is(emblem))){
            V tint(.842f,.221f,.087f);
            tint=sel(absF(id-2)<.5f,V(.049f,.658f,.684f),tint);
            tint=sel(absF(id-3)<.5f,V(.461f,.35f,.729f),tint);
            tint=sel(absF(id-4)<.5f,V(.964f,.681f,.128f),tint);
            tint=sel(absF(id-5)<.5f,V(.289f,.4f,.782f),tint);
            tint=sel(absF(id-6)<.5f,V(.091f,.531f,.433f),tint);
            tint=sel(absF(id-7)<.5f,V(.754f,.244f,.416f),tint);
            tint=sel(absF(id-8)<.5f,V(.621f,.632f,.31f),tint);
            paint=sel(is(emblem),tint,paint);
        }
        if(any(is(burnish))){
            F soot=sat(.5f-.5f*v/hi(.001f,half.y));
            V temper=mix(V(.681f,.595f,.506f),V(.54f,.334f,.235f),smooth(.21f,.55f,soot));
            temper=mix(temper,V(.226f,.216f,.321f),smooth(.51f,.79f,soot));
            temper=mix(temper,V(.155f,.211f,.26f),smooth(.779f,1.03f,soot));
            F oxide=lines(v,.091f,.004f)*sharp;
            paint=sel(is(burnish),temper*(.944f-.224f*oxide+.126f*dust+.066f*close*sharp),paint);
        }
        if(any(is(placard))){
            F x=p.x/hi(.00001f,half.x),y=p.y/hi(.000001f,half.y);
            F stripe=smooth(.04f,-.076f,absF(x+.518f)-.316f);
            F slots=lines(p.y,.056f,.008f)*sharp;
            V v=mix(V(.211f,.231f,.252f),V(.804f,.851f,.811f),slots);
            v=mix(v,V(.866f,.492f,.132f),stripe*(1-.79f*lines(x+.069f*y,.134f,.031f)));
            paint=sel(is(placard),v,paint);
        }
        if(any(is(battered))){
            // Fairings use continuous longitudinal panel coordinates.
            // Panel joins, worn fastener lines and the hot-side grime
            // all remain in the same position as the ship rolls.
            F along=v+sel(station,s.origin,F(0));
            if(!(Kit::tower()&1))along=p.y+s.origin;
            F across=sel((Kit::tower()&1)?side:(absF(s.normal.x)>.5f),p.z,p.x);
            F longCut=lines(along+.46f,1.28f,.009f);
            F shortCut=lines(across+.322f,.853f,.007f);
            F channel=hi(longCut,shortCut);
            F adjacent=hi(lines(along+.46f,1.28f,.042f),lines(across+.322f,.853f,.037f));
            F hatches=lines(along-.15f,3.84f,.294f)*lines(across-.104f,1.706f,.194f);
            F panels=dice((along+.46f)/1.28f,(across+.322f)/.853f);
            F rivets=lines(along+.51f,1.28f,.014f)*lines(across,.121f,.013f);
            F streak=noise(V(across*17.f,along*.52f,s.origin));
            F grime=smooth(-.2f,-5.4f,along)*(.391f+.163f*streak);
            F contour=1.f+(.136f*(panels-.58f)-.284f*channel-.084f*adjacent-.107f*hatches-.29f*rivets-.037f*close)*tiny;
            V aged=mix(V(.843f,.867f,.881f),V(.487f,.399f,.298f),grime);
            F chin=smooth(-.21f,-.79f,p.z);
            aged=mix(aged,V(.283f,.286f,.294f),chin*.91f);
            paint=sel(is(battered),aged*contour,paint);
            rough=sel(is(battered),.433f+.09f*panels+.109f*grime,rough);
        }
        V transmitted(0);
        if(any(is(windshield))){
            auto car=(s.kind>2.5f)&(s.origin>95.5f)&(s.origin<111.5f);
            auto survey=CoachRoom::inspection(s);
            const F crossGlass=absF(sel(car,p.z,p.x));
            const F runGlass=sel(survey,p.z,sel(car,p.y,Kit::tower()&1?v:p.y));
            const F mark=sel(survey,4.81f,sel(car,3.669f,s.origin));
            F edgeAlong=lines(runGlass+mark-.02f,3.754f,.051f);
            F trim=smooth(.076f,.024f,crossGlass);
            F side=smooth(.071f,.021f,absF(crossGlass-1.138f-.168f*sel(survey,p.z,p.y)));
            F rail=hi(edgeAlong,hi(trim,side));
            F seal=smooth(.091f,.035f,s.bevel);
            V tint=mix(V(.054f,.106f,.182f),V(.127f,.379f,.439f),sat(.5f+p.z*.33f));
            tint=mix(tint,V(.026f,.039f,.049f),.71f*seal);
            paint=sel(is(windshield),mix(tint,V(.342f,.375f,.399f),rail),paint);
            rough=sel(is(windshield),.128f+.324f*rail,rough);
            metal=sel(is(windshield),.55f+.154f*rail,metal);
            if(Kit::drone()&1){
                F mast=hi(edgeAlong,hi(trim,side));
                F neighbour=smooth(.13f,.069f,crossGlass);
                F studs=lines(sel(car|survey,runGlass+mark,v+s.origin)+.071f,.117f,.009f);
                F clamps=studs*smooth(.018f,.006f,absF(crossGlass-.068f));
                F strap=mask(sat(neighbour-.72f*trim),is(windshield));
                paint=mix(paint,V(.142f,.149f,.158f),strap);
                paint=mix(paint,V(.583f,.479f,.296f),clamps*strap);
                metal=mix(metal,F(.781f),strap);
                F tube=smooth(.024f,.014f,absF(crossGlass-.094f));
                rough=mix(rough,F(.317f),strap);
                auto window=mask((1.f-mast)*(1.f-.92f*seal)*(1.f-neighbour+.21f*tube),is(windshield));
                paint=mix(paint,V(.018f,.039f,.057f),window);
                metal=mix(metal,F(.124f),window);
                F direct=visibility*sat(dot(n,key()));
                if(::ephemeris::enabled())direct=direct*float(::ephemeris::sun().mainFlux);
                transmitted=CoachRoom::pilots(s,id,size,direct,view,window,d);
            }
        }
        auto tag=is(registry)|is(marker);
        if(any(tag)){
            F x=-p.x/hi(.00001f,half.x),y=p.y/hi(.00001f,half.y);
            F hem=smooth(.92f,.984f,hi(absF(x),absF(y)));
            F scale=lo(1.f,sel(id>19.5f,F(1.71f),F(.04f))/size);
            F rune=smooth(.059f,.013f,absF(x-.36f*y+.083f));
            rune=hi(rune,smooth(.047f,.003f,absF(x+.35f*y-.413f)*.82f));
            F notch=lines(y-.17f,1.7f,.071f)*sat(2.46f-3.56f*absF(x));
            F badge=hi(rune,notch);
            V color=mix(V(.207f,.259f,.291f),V(.882f,.888f,.868f),badge*scale);
            F number=id-1;
            F first=floorF(number*.1f),second=number-first*10;
            F serial=hi(seven((x+.139f)*5.25f,y*1.52f,first),seven((x-.367f)*5.25f,y*1.52f,second));
            F chevron=smooth(.104f,.021f,absF(x+.788f-.203f*y))+smooth(.039f,.012f,absF(x+.604f-.203f*y));
            V code=mix(V(.771f,.791f,.805f),V(.083f,.102f,.136f),serial*scale);
            code=mix(code,V(.113f,.401f,.463f),sat(chevron));
            paint=sel(tag,sel(is(registry),code,color)*(.995f-.31f*hem),paint);
        }
        // The large transport uses three physical panel scales. Frame
        // strips, individual doors and fasteners fade to area averages
        // when they project to less than a pixel.
        if(any(shell)){
            F scale=smooth(7.2f,.37f,size);
            F grain=smooth(1.72f,.12f,size);
            constexpr float primary=28.8f;
            struct Band {F index,coord,width,area;};
            auto cut=[](F p,F extent,float pitch,int mask){
                F half=.5f*pitch;
                F row=floorF(p*(1.f/pitch));
                F offset=lo(half,hi(-half,p-(row+.5f)*pitch));
                F width=lo(pitch,extent);
                F side=signCopy(1.f,offset);
                F overlap=hi(0,.5f*width-(half-absF(offset)));
                F fraction=overlap/width;
                if(mask)return Band{row+side,side*(.5f*overlap-half),hi(.0002f,overlap),fraction};
                return Band{row,offset-side*(.5f*overlap),width-overlap,1.f-fraction};
            };
            V color(0);
            F alloy=0,broken=0,shiftU=0,shiftV=0;
            auto sample=[&](Band col,Band row){
                F sx=col.width,sy=row.width,X=col.coord,Y=row.coord;
                F cell=dice(col.index*17+2,row.index);
                F panel=smooth(.093f,.224f,cell);
                F upper=smooth(.748f,.946f,cell);
                auto span=[](F p,F extent,float half){
                    return lo(sat((half-absF(p))/extent+.5f),(2*half)/extent);
                };
                F end=combine(line(X+4.8f,sx,9.6f,.191f),line(Y+14.4f,sy,primary,.38f));
                F weld=combine(line(X+4.8f,sx,9.6f,.069f),line(Y+14.4f,sy,primary,.113f));
                F slit=span(absF(X)-3.51f,sx,.192f)*span(Y,sy,11.38f);
                F frame=combine(line(X,sx,3.2f,.043f),line(Y,sy,4.8f,.061f));
                F recess=span(X+.46f,sx,2.77f)*span(Y-7.12f,sy,4.04f)*upper;
                F hatch=span(X+.31f,sx,2.11f)*span(Y-7.23f,sy,3.41f)*upper;
                F hinge=line(X-.67f,sx,1.36f,.063f)*line(Y,sy,.47f,.071f);
                F blade=line(Y-.164f,sy,.68f,.178f);
                F cleat=span(Y+8.87f,sy,1.39f)*span(absF(X)-2.5f,sx,.712f);
                F lip=span(absF(X)-3.37f,sx,.051f)*span(Y,sy,10.38f);
                V tint=mix(V(.443f,.412f,.38f),V(.877f,.84f,.792f),panel);
                tint=mix(tint,V(.781f,.84f,.881f),smooth(.47f,.73f,cell));
                V body=paint*mix(V(.861f,.865f,.852f),tint,scale);
                F wear=1.f+scale*(.165f*(cell-.41f)-.352f*end-.276f*weld-.266f*slit-.15f*cleat);
                wear=wear+grain*(.068f*lip-.153f*frame-.094f*hinge);
                body=body*wear;
                body=mix(body,V(.122f,.139f,.148f),recess*.946f);
                body=mix(body,V(.229f,.274f,.317f)*(1.f+.77f*blade),hatch*.83f);
                body=mix(body,V(.683f,.427f,.149f),cleat*upper*.87f);
                // Bolt and seal breaks contribute a narrow, signed normal
                // perturbation. Curved pressure drums retain their own normal.
                F rise=(span(X-4.29f,sx,.19f)-span(X+4.29f,sx,.19f))*.106f;
                rise=rise+(cell-.5f)*.017f+(slit-.157f)*.053f;
                F pitch=(span(Y-13.84f,sy,.27f)-span(Y+13.84f,sy,.27f))*.176f;
                F weight=col.area*row.area;
                color=color+body*weight;
                alloy=alloy+hi(metal,.34f+.312f*(1.f-panel))*weight;
                broken=broken+lo(.795f,rough+.166f*end+.064f*cell-.088f*hatch)*weight;
                shiftU=shiftU+rise*weight;
                shiftV=shiftV+pitch*weight;
            };
            for(int i=0;i<2;++i){
                auto col=cut(u+1.93f,sx,9.6f,i);
                if(i&&!any(shell&(col.area>0)))continue;
                F b=sel(station,v+s.origin,v)+(dice(col.index,61.f)-.5f)*9.6f;
                for(int j=0;j<2;++j){
                    auto row=cut(b+6.78f,sy,primary,j);
                    if(j&&!any(shell&(row.area>0)))continue;
                    sample(col,row);
                }
            }
            paint=sel(shell,color,paint);
            metal=sel(shell,alloy,metal);
            rough=sel(shell,broken,rough);
            V tangent=unitOrZero(cross(n,V(.675f,.317f,.601f)));
            V perturbed=n+tangent*(scale*shiftU)+cross(n,tangent)*(scale*shiftV);
            n=sel(shell,unitOrZero(perturbed),n);
        }
        V corridors(0);
        if(any(capital)){
            corridors=HullWork::coat(s,d,footprint,view,skin,id,capital,top,side,paint,rough,metal,n,light);
            roomLight=sel(capital,roomLight*smooth(17.f,1.9f,size),roomLight);
        }
        if(any(s.origin>float(wearerMark-1)))clothing(s,size,id,n,paint,metal,rough);
        F trim=edge(s.bevel,.039f);
        paint=paint*(1.f+.183f*trim);
        rough=hi(.102f,rough-.082f*trim);
        V sun=key(),secondary=sunlight();
        F variance=lo(.15f,.094f*sq(footprint));
        // Flat glass has no per-metre slope variance. A square pixel's
        // direction contributes one twelfth its squared angular diameter,
        // with half the angular displacement in the GGX half-vector.
        auto plane=capital|aperture|is(solar)|is(ceramic)|is(thermal)|quilt;
        if(!incident&&any(plane)){
            F cone=sq(footprint/hi(.02f,s.t))*(1.f/48.f);
            if(any(roll))cone=cone+mask(sq(footprint/(hi(.242f,view)*hi(.07f,half.x)))*(1.f/12.f),roll);
            variance=sel(plane,lo(.15f,cone+slopeNoise),variance);
        }
        Metal finish(n,d,paint,metal,rough,variance);
        V practical=roomLight+transmitted+corridors;
        if(work&&work->present&&!incident){
            V point=d*mask(s.t,s.skin>0);
            practical=practical+work->deck(point,finish,unitOrZero(s.n),scene);
        }
        if(!incident&&metropolis::ShipLight::here()){
            const auto met=s.skin>0;const metropolis::LampWanted lampsFor_(met,22);
            practical=practical+sel(met,metropolis::lampFront(d*mask(s.t,met),n,-d,rough)*finish.albedo,V(0));
        }
        V result;
        if(skies.survey){
            V reflected=d-n*(2*dot(n,d));
            F window=mask(1,is(cabin)|is(solar)|is(greenhouse)|is(panorama)|is(windshield));
            V linear=skies.survey->finish(finish,sun,secondary,reflected,rough,visibility,window,F(1),scene,s,footprint,map,this->x,this->y,
                [&](const Surface& child,V ray,F width,F lit,const paths::Contact* hit){
                    return Finish{skies}.shade(child,ray,width,lit,true,hit);
                },bounce);
            result=incident?linear+(roomLight+transmitted+corridors)*1.59f:displayMetal(linear+practical*1.59f);
        }else{
            F occlusion=.34f+.66f*visibility;
            V skyward(skies.ocean.axis);
            V indirect=finish.ambient(skyward)*V(.55f,.607f,.703f);
            V shadow=finish.light(secondary)*V(.193f,.099f,.043f);
            V direct=finish.light(sun)*V(1.74f,1.633f,1.54f)*(.021f+.979f*visibility);
            if(::ephemeris::enabled()){
                direct=direct*float(::ephemeris::sun().mainFlux);
                shadow=shadow*float(::ephemeris::sun().amberFlux);
            }
            V reflected=d-n*(2*dot(n,d));
            V ocean=skies.ocean.sample<false>(reflected,rough);
            V gas=skies.giant.sample<true>(reflected,rough);
            F window=mask(1,is(cabin)|is(solar)|is(greenhouse)|is(panorama)|is(windshield));
            F fresnel=.127f+.57f*pow5(1-view)+window*.287f;
            V mirror=(ocean+gas)*fresnel*(.193f+window+metal*.411f)*(1.f-.81f*rough);
            result=displayMetal(direct+shadow+indirect*occlusion+mirror+practical*1.59f);
        }
        light=sel(is(lampIce),V(.63f,1.03f,1.36f),light);
        light=sel(is(lampHeat),V(1.62f,.78f,.21f),light);
        light=sel(is(lampStop),V(1.38f,.123f,.067f),light);
        light=sel(is(lampGo),V(.084f,1.117f,.399f),light);
        if(any(is(exhaust))){
            F r=sqrtF(p.x*p.x+p.z*p.z)/hi(.001f,half.x);
            V core=mix(V(2.26f,2.1f,1.836f),V(.202f,.541f,1.043f),smooth(.14f,.846f,r));
            light=sel(is(exhaust),core*(.41f+.519f*lines(r,.246f,.099f)),light);
        }
        if(incident)return (result+light*light)*(1.f/1.59f);
        return result+light;
    }
#else
    ;
#endif
};
}
