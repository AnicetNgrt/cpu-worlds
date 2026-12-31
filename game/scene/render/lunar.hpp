#pragma once
#include "parts.hpp"
#include "planetglow.hpp"
#include "lunar-transit.hpp"
#include "planet-bounce.hpp"
// The same deterministic impact sites as the contact solver. Fresher
// impacts excavate long bright rays over the mature mare. Enumerating
// the parent stratum once retains the ejecta well beyond the bowl cell.
namespace excavation {
struct Event {
    Vec center,bisect[4],downrange;
    float scale,outer,gain;
};
struct Catalog {
    static constexpr int limit=32;
    Event events[limit];
    static Vec xyz(double x,double y,double z){
        const auto& b=basis[1];
        return Vec{float(b[0]*x+b[3]*y+b[6]*z),float(b[1]*x+b[4]*y+b[7]*z),float(b[2]*x+b[5]*y+b[8]*z)};
    }
    Catalog(){
        struct Rated { float energy; Event value; };
        std::vector<Rated> v;
        constexpr double radius=planets[2][0]*1.e6;
        constexpr double rate=-wavelength[1];
        constexpr int count=int(1/rate)+2;
        for(int i=-count;i<count;++i)for(int j=-count;j<count;++j)for(int k=-count;k<count;++k){
            double shell=std::sqrt((i+.5)*(i+.5)+(j+.5)*(j+.5)+(k+.5)*(k+.5));
            if(std::abs(shell-1/rate)>.412)continue;
            uint32_t hash=uint32_t(i)*pitchX+uint32_t(j)*pitchY+uint32_t(k)*pitchZ+
                             uint32_t(int(planets[2][3])+231)*0x29184e6du;
            double a=corner(hash),b=corner(hash+pitchX),c=corner(hash+pitchY),d=corner(hash+pitchX+pitchY);
            double x=i+.5+.132*a,y=j+.5+.132*b,z=k+.5+.132*c;
            double u=x,w=z,h=y;
            Vec n{};
            double length=0;
            for(int t=0;t<4;t++){
                length=std::sqrt(u*u+h*h+w*w);
                n=xyz(u/length,h/length,w/length);
                Stratum s;
                double p=.075*s.setup(2,0,n.x*radius,n.y*radius,n.z*radius,0,{});
                u=x-.391*p;h=y+.277*p;w=z-.197*p;
            }
            double offset=std::abs(length-1/rate);
            if(offset>.128)continue;
            double survive=1-ramp(offset,.064,.183).h;
            double energy=survive*(.63+.36*a)*(1-.18*d)*(.84+.16*c);
            float scale=float((5.09+1.49*d)/(.55*rate));
            auto bisect=[&](double x,double y,double z){
                Vec e=xyz(x,y,z);
                float normal=n.x*e.x+n.y*e.y+n.z*e.z;
                e.x-=n.x*normal;e.y-=n.y*normal;e.z-=n.z*normal;
                float r=1/std::sqrt(.018f+e.x*e.x+e.y*e.y+e.z*e.z);
                return Vec{e.x*r,e.y*r,e.z*r};
            };
            float outer=float(7.7+6.6*energy);
            Event value{n,{bisect(a,b,c),bisect(c,-a,b),bisect(b,c,-a),bisect(c+b,b-a,a+c)},
                        bisect(c+a*b,b+c,a-b),scale,outer,float(energy)};
            v.push_back({float(energy),value});
        }
        std::sort(v.begin(),v.end(),[](const auto& a,const auto& b){return a.energy>b.energy;});
        for(int i=0;i<limit;++i)events[i]=v.at(i).value;
    }
};
inline F fan(Vec up,V n,F footprint,F clinker,F radial){
    static const Catalog catalog;
    // The widest supported ray subtends less than 0.19 radians. A cap
    // of radius acos(.972) around the camera's radial direction therefore
    // only needs parent sites within 0.43 radians, including a margin.
    struct Cap { Vec axis{}; int count=0; const Event* events[Catalog::limit]; };
    thread_local Cap cap;
    const bool local=all(dot(V(up),n)>.972f);
    if(local&&(cap.axis.x!=up.x||cap.axis.y!=up.y||cap.axis.z!=up.z)){
        cap.axis=up;cap.count=0;
        for(const auto& site:catalog.events){
            auto d=site.center;
            if(up.x*d.x+up.y*d.y+up.z*d.z>.882f)cap.events[cap.count++]=&site;
        }
    }
    const int count=local?cap.count:Catalog::limit;
    F signal=0;
    for(int j=0;j<count;++j){
        const auto& site=local?*cap.events[j]:catalog.events[j];
        V center=site.center;
        F check=dot(center,n);
        float extent=site.outer/site.scale;
        if(!any(check>(1.f-.53f*extent*extent)))continue;
        V dp=(n-center)*site.scale;
        F rho=len(dp);
        F pixel=footprint*(site.scale/(planets[2][0]*1.e6f));
        F mask=smooth(site.outer,2.4f,rho)*smooth(.77f,1.32f,rho);
        // An oblique launch produces an asymmetric distal fan. Increase
        // lateral dispersion with flight distance. Irregular shower
        // fronts follow the broad substrate rather than tiny grains.
        F flight=dot(V(site.downrange),dp);
        F downstream=smooth(-4.f,6.f,flight);
        F spread=.092f+rho*(.018f+.029f*downstream);
        F radius=sqrtF(sq(spread)+.37f*sq(pixel));
        F deviation=(clinker*.067f+radial*.022f)*rho;
        auto ray=[&](int i,float sign){return bell((dot(V(site.bisect[i]),dp)+deviation*sign)/radius);};
        F prism=ray(0,1)+.72f*ray(1,-.82f)+.52f*ray(2,1.31f)+.33f*ray(3,-.63f);
        F trail=prism*(spread/radius)*(.33f+.61f*downstream+.37f*clinker+.28f*radial)+.361f/(1+.71f*sq(rho-1));
        signal=hi(signal,mask*trail*site.gain);
    }
    return sat(signal);
}
} // namespace excavation

inline F reflectDisk(F single,F back,F width,F shadowWidth,F mu,F day,F cosine){
    F g2=sq(width);
    F a=1+g2-2*width*cosine;
    F b=1+g2+2*width*cosine;
    F scatter=(1-g2)*(back/(a*sqrtF(a))+(1-back)/(b*sqrtF(b)));
    F half=sqrtF(hi(0,(1-cosine)/hi(.00001f,1+cosine)));
    F opposition=1+.912f*shadowWidth/(shadowWidth+half);
    F m=2*sqrtF(1-single);
    F multi=((1+2*mu)*(1+2*day))/((1+m*mu)*(1+m*day))-1;
    return .25f*single*(scatter*opposition+multi)*day/hi(.022f,mu+day);
}

// Night-side surface response. Apparent disk irradiance already
// includes the receiver cosine. A finite source regularizes the strong
// phase dependence of individual grains near the local horizon.
namespace regolith {
// Gravel caught in the fine ejecta. Project a metric cell's centre
// onto the local bed and intersect the exposed cap both along the eye
// and toward the primary star. These are millimetres of shading relief
// over the existing collision surface.
struct Crumbs {
    V normal;
    F cover=0,light=1,fresh=0,shadow=0;
};
inline Crumbs granules(const Frame& f,V dp,V up,V d,V ng,F width,F sediment,const BedFace& drift,F carved=0){
    Crumbs pile{ng};
    if(!any(width<.027f)||!any(carved<1.f))return pile;
    for(int k:{13,14,15}){
        const auto& a=f.layers[k];
        F footprint=width*a.scale;
        F resolve=smooth(.273f,.054f,footprint);
        if(!any(resolve>0))break;
        F prior=f.layers[k-1].origin*(a.kind>=9?.075f:1.f);
        F u=dot(V(a.axisU),dp)+(a.phaseX-.391f*prior);
        F v=dot(V(a.axisV),dp)+(a.phaseY+.277f*prior);
        F w=dot(V(a.axisW),dp)+(a.phaseZ-.197f*prior);
        F i=floorF(u),j=floorF(v),l=floorF(w);
        I hash=addi(addi(muli(toI(i),pitchX),muli(toI(j),pitchY)),addi(muli(toI(l),pitchZ),ivec(int32_t(uint32_t(a.salt)+0xb49f68d3u))));
        F e=corner(hash),b=corner(addi(hash,ivec(pitchY))),c=corner(addi(hash,ivec(pitchZ)));
        F mineral=corner(addi(hash,ivec(0x24bdfc95u)));
        F count=smooth(-.52f,.18f,mineral+.571f*sediment-.161f*c);
        V point(u-i-.5f-.156f*e,v-j-.5f-.156f*b,w-l-.5f-.156f*c);
        float wavelength=a.wavelengthMeters;
        V offset=(V(a.axisU)*point.x+V(a.axisV)*point.y+V(a.axisW)*point.z)*wavelength;
        F bed=dot(offset,up);
        V along=offset-up*bed;
        F weight=smooth(.181f,.113f,absF(bed))*smooth(.069f,.032f,dot(along,along))*resolve*count;
        if(f.carved.live)weight=weight*(1.f-carved);
        if(!any(weight>0))continue;
        // Finer dust smooths old pieces in the low side of the
        // pocket. A newly exposed chip can stand farther proud of it.
        F radius=.093f+.043f*e+.019f*b+.021f*sediment;
        radius=radius*(1.f+.207f*drift.relief-.117f*drift.edge);
        radius=lo(.172f,hi(.046f,radius));
        F polish=sat(.49f+.51f*c-.063f*e);
        F squeeze=.87f+.642f*polish+drift.local*(.251f+.19f*mineral)-.27f*drift.relief;
        V axis=cross(up,V(.238f+e,.431f+b,.719f+c));
        V guide=axis*(1/sqrtF(.000001f+dot(axis,axis)));
        F anis=.417f-.362f*b;
        V across=cross(guide,up);
        auto map=[&](V x){return x+up*(dot(x,up)*squeeze)+guide*(dot(x,guide)*anis);};
        V from=map(along)+up*(radius*(.331f+.218f*b));
        auto strike=[&](V ray,V* n){
            V step=map(ray);
            F inv=1/hi(.01f,dot(step,step));
            F t=-dot(from,step)*inv;
            F distance=hi(0,t);
            V q=from+step*distance;
            F delta=sq(radius)-dot(q,q);
            F penumbra=.52f*footprint+.023f*radius+.0064f*distance;
            F amount=smooth(-1,1,delta/hi(1.e-6f,2*radius*penumbra));
            F discriminant=sq(t)+(sq(radius)-dot(from,from))*inv;
            F hit=t+sqrtF(hi(0,discriminant));
            V clipped(0);
            F bevel=0;
            if(k<=13){
                // Fresh fracture planes clip the ellipsoid. Test the
                // same convex intersection for the primary and sun rays.
                F low=hi(0,2*t-hit);
                auto plane=[&](V axis,F extent){
                    F a=dot(step,axis),b=radius*extent-dot(from,axis);
                    F sign=sel(a>0,1,-1);
                    F length=b*sign/hi(.00001f,absF(a));
                    auto enters=a<0;
                    F soft=.11f*radius+.68f*penumbra;
                    F rim=sel(enters,b-a*hit,b-a*low);
                    amount=amount*smooth(-1,1,rim/soft);
                    if(n){
                        F exposed=smooth(-1,1,(a*hit-b)/soft)*smooth(0,.14f,a);
                        clipped=mix(clipped,axis,exposed);
                        bevel=mix(bevel,1,exposed);
                    }
                    low=sel(enters,hi(low,length),low);
                    hit=sel(enters,hit,lo(hit,length));
                };
                // A spall lowers one exposed face and preserves its
                // opposing heel. Both stellar and camera rays use
                // the same clipped piece, even on a broken horizon.
                F chip=drift.local*sat(.537f-.391f*c+.337f*e+.221f*b);
                plane(guide*.871f+up*.49f,.671f+.173f*e-.312f*chip);
                plane(across*.72f-guide*.43f+up*.55f,.712f+.19f*c);
                plane(across*(-.713f)+guide*(.487f*b)+up*.627f,.726f-.137f*e-.281f*drift.edge);
            }
            if(n){
                V top=from+step*hit;
                V outward=map(top*(1-.79f*bevel)+clipped*(.79f*radius));
                *n=outward*(1/sqrtF(.000001f+dot(outward,outward)));
            }
            return weight*amount*smooth(.018f,.284f,dot(ray,up));
        };
        V normal(0);
        F mask=strike(-d,&normal),occluded=strike(key(),nullptr);
        F part=mask*(1-pile.cover)*(.691f+.309f*smooth(.163f,.021f,footprint));
        F slope=sat(.5f+.5f*dot(ng,normal));
        part=part*(.46f+.54f*slope);
        pile.fresh=pile.fresh+part*polish;
        pile.normal=pile.normal+(normal-ng)*part;
        pile.cover=pile.cover+part;
        pile.light=pile.light*(1-occluded*(1-mask)*.597f);
        pile.shadow=pile.shadow+weight*bell((sqrtF(dot(along,along))-radius)/(.43f*radius))*(1-mask);
    }
    return pile;
}

inline V secondary(const Frame& frame,const Intersection& hit,const Horizon* horizon,
                   V d,V n,F h,F single,F back,F distribution,F mu,F rough,
                   V chroma,F ao,float time,F amberVisibility=1){
    V ambient(0),up=hit.up;
    V amber=V(shadeworld::illumination(1).direction.single());
    F elevation=dot(up,amber),incidence=dot(n,amber);
    F side=smooth(-.041f,.029f,elevation);
    if(any(side>0)){
        F jitter=sqrtF(.33f*rough*sat(1-sq(incidence)));
        F facing=.684f*sat(incidence)+.158f*(sat(incidence-1.732f*jitter)+sat(incidence+1.732f*jitter));
        F shadow=smooth(.62f,.329f,elevation)*side;
        F visible=1;
        if(any(shadow>0)){
            auto terrain=shadeworld::query(frame,hit,horizon,1);
            visible=mix(1,terrain.vis*(.43f+.57f*terrain.open),shadow);
        }
        F direct=reflectDisk(single,back,distribution,.066f,mu,facing,dot(-d,amber));
        ambient=V(.112f,.0683f,.0314f)*(direct*visible*side)*shadeworld::companion()*amberVisibility*lunarpass::transmission(up,h,true);
    }
    V centroid(0);
    V earth=planetglow::irradiance(time,n,up,h,&centroid);
    if(any(maxComp(earth)>0)){
        V axis=V(shadeworld::illumination(2).direction.single());
        F vertical=dot(up,axis);
        F shade=smooth(.337f,.138f,vertical)*smooth(-.203f,.013f,vertical);
        F visibility=1;
        if(any(shade>0)){
            auto terrain=shadeworld::query(frame,hit,horizon,2);
            visibility=mix(1,terrain.vis*(.45f+.55f*terrain.open),shade);
        }
        // The spherical quadrature already includes projected solid
        // angle / pi and the receiver cosine. Remove only the cosine
        // present in the Hapke disk function. Emission and exposure
        // are independent of this secondary illumination.
        F cosine=hi(.067f,dot(n,centroid));
        F disk=reflectDisk(single,back,distribution,.066f,mu,cosine,dot(-d,centroid));
        ambient=ambient+earth*(disk*visibility/cosine);
    }
    if(const auto* arc=planetbounce::Bundle::get()){
        // Reuse the same grain law for all illuminated neighbours.
        auto response=[&](F point,V axis){
            F cosine=hi(.067f,point);
            return reflectDisk(single,back,distribution,.066f,mu,cosine,dot(-d,axis))/cosine;
        };
        ambient=ambient+planetbounce::irradiance(*arc,n,up,h,response);
    }
    // Stars and the galaxy light the same grains, from all sides at once.
    ambient=ambient+nightfall::starlit(n,up,2)*(ao*(2.f*reflectDisk(single,back,distribution,.066f,mu,F(.5f),F(0.f))));
    return ambient*chroma*chroma*(.614f+.386f*ao);
}
// Rocks, ejecta and terrain share one transfer into the camera.
inline V response(V energy){return iceflow::display(energy);}
}
// The airless body has no atmospheric rim. A low secondary source and
// light returned from Pelagos keep the deepest shadows legible.
namespace uplands {
struct Floor {F basalt,fresh,glass,iron,fault,mare,age,soil;};
inline Floor read(const Frame& frame,V dp,V n){
    V turn;const F w=frame.land.share<false>(dp,turn);
    paleo::Chemistry c{},q{};
    if(any(w>0.f))c=paleo::sample(cinder::atlas,n);
    if(any(w<1.f)&&frame.evolution.table)q=paleo::sample(*frame.evolution.table,n);
    return {mix(q.salt,c.salt,w),mix(q.ridge,c.ridge,w),mix(q.trough,c.trough,w),mix(q.snow,c.snow,w),mix(q.heat,c.heat,w),
            mix(q.activity,c.activity,w),mix(q.scour,c.scour,w),mix(q.strain,c.strain,w)};
}
// Share of dark iron-rich lava in the ground, before steep walls and young impacts change it.
inline F mare(const Floor& bed){return sat(.24f*bed.basalt+.22f*bed.mare+.14f*bed.iron+.42f*smooth(.08f,.817f,.038f+.481f*bed.basalt+.326f*bed.mare+.273f*bed.iron-.169f*bed.age));}
// Roots of reflectance: pale feldspar to dark lava; sun and small impacts darken and redden the oldest dust.
inline V fines(F mare){return mix(V(.575f,.566f,.552f),V(.310f,.306f,.306f),mare);}
inline V aged(const Floor& bed,F ejected){return mix(V(1.f),V(.900f,.882f,.862f),sat(bed.age*bed.soil)*(1.f-ejected));}
inline V dust(const Floor& bed){const V c=fines(mare(bed))*aged(bed,F(0.f));return c*c;}      // linear, of level ground
}
IN_ROCKS V lunar(const Frame& frame,const Intersection& hit,V d,V ng,F rough,
               F pixel,F visibility,F h,F slope,const Horizon* horizon,shadeworld::Lighting irradiance,F time,F companion=1)
#ifdef PART_ROCKS
{
    const auto& s=hit.field;
    const V surface=ng;
    V n=hit.up,k=key(),star=sunlight();
    F range=hit.t*1.e6f;
    F width=range*pixel*(1+.68f*smooth(.65f,.091f,absF(dot(n,d))));
    // At low eye height a pixel integrates a long, narrow strip of
    // leveled fines. Preserve the surface texture but transfer the slope
    // moments of unresolved grains into the Smith visibility term.
    F approach=absF(dot(n,d));
    F track=range*pixel/hi(.016f,approach);
    const F grade=frame.grade.weight(hit.dp);
    F integrated=grade*smooth(.365f,.078f,approach)*smooth(.028f,.42f,track);
    const F foot=sqrtF(width*track);          // a round spot with the area of the long one
    width=mix(width,foot,integrated);
    rough=cinder::Land::rough(foot);
    // Craters too small for the shape of the ground: they turn the light and keep their own shadow.
    V landEdge;const F older=1.f-frame.land.share<false>(hit.dp,landEdge);
    const V away=k-surface*dot(k,surface);
    const F flat=sqrtF(hi(1.e-6f,dot(away,away)));
    const cinder::Sun low{away*(1.f/flat),dot(k,surface)/flat};
    const auto pits=frame.land.craters<true>(hit.dp,n,foot,F(1.f),cinder::PAINT,cinder::ALL,&low);
    const F wild=1.f-grade;
    ng=norm(ng-(pits.slope-n*dot(n,pits.slope))*wild);
    visibility=visibility*(1.f-pits.shadow*wild);
    BedFace drift(s,d,surface,width,.0047f);
    auto grains=regolith::granules(frame,hit.dp,n,d,ng,width,s.sediment,drift,0.f);
    rough=rough+.068f*grains.cover*(1-grains.cover);
    V granular=grains.normal;
    auto active=grains.cover>0;
    ng=sel(active,granular*(1/sqrtF(hi(.00001f,dot(granular,granular)))),ng);
    visibility=visibility*grains.light;

    V plinth(frame.grade.lot->up[0],frame.grade.lot->up[1],frame.grade.lot->up[2]);
    V tangent=ng-plinth*dot(ng,plinth);
    rough=rough+sat(dot(tangent,tangent))*integrated;
    ng=sel(integrated>0, norm(mix(ng,plinth,integrated)),ng);
    // Keep the cross-ray grain slope. A tangent patch of the true
    // surface cannot turn into a visible back face solely because a
    // dust grain tilted its shading normal. Limit the loss of projected
    // cosine past h to 2h-h*h/loss with a matched derivative at h.
    // Fully integrated levelled surfaces already use the plinth normal.
    F incidence=hi(0.f,-dot(surface,d)),loss=incidence+dot(ng,d);
    F limit=(31.f/64.f)*incidence;
    auto turn=(loss>limit)&(integrated<1.f);
    if(any(turn)){
        F excess=sq(hi(0.f,loss-limit)/hi(.000001f,loss))*loss;
        V corrected=ng-d*(excess*(1.f-integrated));
        F support=dot(corrected,corrected);
        V adjusted=corrected*(1.f/sqrtF(hi(.000001f,support)));
        ng=sel(turn,sel(support>.000001f,adjusted,surface),ng);
    }
    F up=dot(n,k),mu0=sat(dot(ng,k)),mu=sat(-dot(ng,d));
    F solar=dot(ng,k);
    F sd=sqrtF(.5f*rough*sat(1-sq(solar)));
    mu0=mu0*.68f+.16f*(sat(solar-1.732f*sd)+sat(solar+1.732f*sd));
    F lightSide=smooth(-.087f,.039f,up);
    F solarExposure=visibility*lightSide;
    if(frame.ashShadow&&any(solarExposure>0.f))
        solarExposure=solarExposure*sq(frame.ashShadow->integrate<3>(d,range));
    if(frame.emitters&&!frame.emitters->exposure.dust.empty()&&any(solarExposure>0.f))
        solarExposure=solarExposure*beacons::eclipse(frame.emitters->exposure,d*range,range,width);
    F occult=irradiance.open;
    // Solar-chart occlusion is resolved on the same planet-fixed tiles
    // as direct lighting, at scales from local grit to broad basins.
    (void)horizon;
    F ao=occult*(1.f/(1.f+.29f*rough));
    // What the ground is made of comes from the history of the moon: dark iron-rich lava in the basins, pale feldspar
    // around them, and light fresh rock where a young impact or a steep wall has shed the old dust.
    const auto bed=uplands::read(frame,hit.dp,n);
    const F steep=smooth(.35f,.8f,slope);
    const F mare=uplands::mare(bed)*(1.f-.5f*steep);
    F rays(0.f);
    if(any(older>0.f)){rays=excavation::fan(frame.up,n,width,F(0.f),F(0.f));rays=(sqrtF(rays)*.86f+.36f*rays)*older;}
    F ejected=1.f-(1.f-.5f*smooth(.021f,.569f,bed.fresh))*(1.f-.45f*sat(rays))*(1.f-.45f*sat(s.vein))*(1.f-.30f*steep)*(1.f-.25f*pits.fresh*wild);
    const F glass=sat(.5f*bed.glass+.2f*ejected);
    V stone=mix(uplands::fines(mare),V(.860f,.855f,.845f),ejected);
    stone=stone*uplands::aged(bed,ejected);
    // Hapke-style local particulate scattering. Bright, young material
    // exposes cleaner grains, older iron-rich mare suppresses the diffuse
    // return. Dustier particles hide short shadows near opposition. The
    // coefficient ranges describe this moon, not a fit to a lunar map.
    V brecciaDust=stone*(.473f*grains.cover+.617f*grains.fresh)+
                    V(.122f,.117f,.112f)*(grains.cover+.381f*grains.fresh);
    stone=(stone*(1-grains.cover)+brecciaDust)*hi(.83f,1-.136f*grains.shadow);
    V melt(0);
    if(frame.emitters&&!frame.emitters->exposure.marks.empty())
        melt=beacons::blanket(frame.emitters->exposure,d*range,width,F(0.f),stone,ejected);
    F lum=sat(dot(stone,V(.242f,.637f,.121f)));
    F single=.091f+.277f*lum+.306f*sq(lum);
    F back=sat(.726f+.087f*ejected-.163f*mare);
    F distribution=.247f+.056f*mare-.021f*ejected;
    // Smith masking of unresolved facets. Shares the variance already
    // removed by filtering the SDF. A per-material floor models
    // unresolved gaps between grains in an optically thick layer.
    F variance=.0081f+.61f*rough;
    // A footprint samples both sides of the visibility horizon. For
    // a uniform projected slope of half-width b, the mean of the
    // positive cosine is mu + max(0,b-mu)^2/(4b). Match its moment
    // b*b/3 to the variance on one projected tangent axis.
    F spread=sqrtF(1.5f*variance*sat(1.f-sq(mu)));
    F exposed=mu+sq(hi(0.f,spread-mu))*(.25f/hi(.000001f,spread));
    mu=mix(exposed,.5f*(mu+sqrtF(sq(mu)+.5f*variance)),integrated);
    F projectedView=sqrtF(sq(mu)+variance*sat(1-sq(mu)));
    F projectedSun=sqrtF(sq(mu0)+variance*sat(1-sq(mu0)));
    F gate=2*mu0*mu/hi(.0001f,mu0*projectedView+mu*projectedSun);
    F emergence=.653f*mu+.347f*projectedView;
    F disk=reflectDisk(single,back,distribution,.064f+.036f*ejected-.019f*mare,emergence,mu0,dot(-d,k));
    F intensity=sqrtF(hi(0,disk*solarExposure*(.287f+.713f*gate)));
    V hue=mix(V(1),stone*(1/hi(.104f,lum)),.756f);
    V direct=hue*(intensity*(.67f+.33f*ao));
    float stamp;std::memcpy(&stamp,&time,sizeof(float));
    V reflected=regolith::secondary(frame,hit,horizon,d,ng,h,single,back,distribution,mu,rough,hue,ao,stamp,companion);
    V wall=V(.0036f,.0047f,.0077f)*sat(up+.17f)+V(.361f,.307f,.267f)*hi(0,irradiance.hit);
    V local=V(1.041f,1.016f,.989f)*direct;
    // A broad dielectric reflection from vitrified droplets. Use the
    // distribution moments above to broaden the lobe as detail recedes.
    F gloss=sat(.527f*glass-.193f*ejected);
    F alpha2=hi(.091f,.271f-.144f*gloss+.47f*variance);
    F nh=sat(dot(ng,norm(k-d)));
    F distributionG=alpha2/sq(1+(alpha2-1)*sq(nh));
    F fresnel=.0387f+.9613f*pow4(1-sqrtF(sat(.5f-.5f*dot(d,k))));
    F interface=gloss*solarExposure*distributionG*fresnel*mu0*.0094f/
        hi(.003f,mu0*projectedView+mu*projectedSun);
    // Reflected planetlight, intrinsic emission and nearby artificial
    // sources remain separate from the primary stellar path.
    V through=lunarpass::transmission(n,h);
    V energy=(local*local+stone*stone*wall*ao)*shadeworld::watts()*through+reflected+melt+
             V(1.031f,1.012f,.991f)*interface*shadeworld::watts()*through;
    if(frame.emitters&&!frame.emitters->lights.empty()){
        F grainRoughness=.46f+.26f*sat(rough+grains.cover);
        energy=energy+beacons::illuminate(frame,-d,ng,range,width,stone*stone,grainRoughness);
    }
    if(metropolis::worldLamps(2)){
        V extra=mineralLight::stone(d,range,ng,.46f+.26f*sat(rough+grains.cover),stone*stone);
        return mineralLight::retain(hit.t,regolith::response(energy),regolith::response(energy+extra));
    }
    return regolith::response(energy);
}
#else
;
#endif
