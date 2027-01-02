#pragma once
#include "parts.hpp"
// Included from terrain.hpp within namespace peri::geo.
// A short pair of overlapping flow histories carries turbulence. The
// parcel resets only at zero weight, keeping sharp shear from stretching
// a texture indefinitely or producing a visible reset.
#include "whitewater.hpp"
namespace brook {
#include "slope-cone.hpp"
// The same incident state illuminates the wetted moraine and free
// surface. Only the facets and optical response change at the margin.
struct Lamp {
    littoral::Incident field;
    const foliage::Field& source;
    F opening;
    Lamp(const Frame& f,const Intersection& hit,V d,V ng,const foliage::Field& sky,
         F sun,F red,F aperture):source(sky),opening(sat(aperture)){
        V n=hit.up;
        field.primary=sky.keyLight*sun;
        field.secondary=sky.red*red;
        field.sky=mix(sky.down,sky.up,opening);
        if(metropolis::worldLamps(0)){
            auto wet=hit.field.riverCover>0.f;
            if(any(wet))
                {const metropolis::LampWanted lampsFor_(wet,21);field.artificial=sel(wet,metropolis::lampFront(d*(hit.t*1.e6f),ng,-d,F(.41f)),V(0));}
        }else if(metropolis::pelagosLamps()){
            F t=hit.t*1.e6f;
            if(any((hit.field.riverCover>0.f)&(t<442.f))){
                field.artificial=metropolis::lampFront(d*t,ng,-d,F(.41f))*smooth(442.f,365.f,t);
            }
        }
        field.white=field.transfer(n);
        field.bottom=field.transfer(ng);
    }
    inline V bank(V normal)const{
        V fill=mix(source.down,source.ambient(normal),opening);
        return fill+field.artificial+field.primary*sat(dot(normal,source.sun))+
               field.secondary*sat(dot(normal,source.amber));
    }
    inline V spray(V d,V ng)const{
        // Spherical drops intercept light at all attitudes and present
        // a broad forward-scattering phase down the viewing ray.
        auto scatter=[&](V axis,V beam){
            return beam*(.25f+.336f*sat(dot(axis,ng))+.671f*pow4(sat(dot(d,axis))));
        };
        V energy=field.sky+field.artificial+scatter(source.sun,field.primary)+scatter(source.amber,field.secondary);
        return foliage::display(energy);
    }
};
#include "spillway.hpp"
#include "runoff.hpp"
inline F cell(const Frame& f,int k,V p,uint32_t salt){
    auto layer=f.layers[k];
    layer.kind=0;layer.salt=int32_t(uint32_t(layer.salt)+salt);
    return sample<false,true>(layer,p,-f.layers[k-1].origin).h;
}
// The polar map stores the *mean* channel. Within walking range, solve
// the moving free surface about that reference. A two-band quadrature
// field travels with the current. Its spatial derivative bends the local
// normal while the height shifts the actual ray contact and depth test.
// Shoreline and silhouette weights close this solve before a root flips.
// Time-dependent data shared by displacement, reflection and aerated
// flow. Resolve the world-second origin once, before converting to
// floating-point channels. A restarted parcel enters at zero weight
// with zero derivative, so the two streams can evolve independently.
struct ParcelClock {
    struct Age {
        float a,b;
        uint32_t first,second;
        static Age at(double turns){
            double i=std::floor(turns),j=std::floor(turns+.5);
            constexpr uint32_t step=0x9e3779b9u;
            return {float((turns-i)-.5),float(turns-j),
                    step*uint32_t(int64_t(i)),step*uint32_t(int64_t(j))};
        }
    };
    struct Phase {
        float s,c;
        static Phase at(double t,double w){return {float(std::sin(t*w)),float(std::cos(t*w))};}
    };
    double second;
    Age height,drift;
    Phase longWave,swell,chop,crest,cap[2],ripple[2];
    explicit ParcelClock(double t):
        second(t),height(Age::at(t*.391)),drift(Age::at(t*.718)),
        longWave(Phase::at(t,2.0227f)),swell(Phase::at(t,4.0815)),chop(Phase::at(t,8.4469)),crest(Phase::at(t,9.272)){
        // Two Gauss samples of the same exposure as the spatial shift.
        constexpr double node=.005154913;
        for(int i=0;i<2;++i){
            double sample=t+(i?-node:node);
            cap[i]=Phase::at(sample,19.18);
            ripple[i]=Phase::at(sample,39.61);
        }
    }
};
inline const ParcelClock& parcelClock(double t){
    thread_local ParcelClock cache(t);
    if(cache.second!=t)cache=ParcelClock(t);
    return cache;
}
// A broad river and its receiving lake share the water-column solver.
// The geometric receiver is still the measured hydraulic head. Below it,
// the bank run provides a lower bound on local channel half-width.
// Use discharge-constrained cross sections at active gauges and the
// alluvial width prior elsewhere. Filter bed radiance and suspension
// in linear energy independently of the free-surface reflection.
inline bool columnMode(){
    static const bool enabled=[]{
        const char* p="1";
        return p?std::atoi(p)!=0:hydro::trunks::atlas.data!=nullptr;
    }();
    return enabled;
}
inline bool riverRoughness(){
    static const bool enabled=[](){
        const char* p="1";
        return p&&p[0]=='1'&&!p[1];
    }();
    return enabled;
}
inline F regional(const Surface& g){
    // Keep the pressure-fed free jet on its own spray and bank path.
    // Otherwise an exposed tributary and a large river use one
    // receiving medium regardless of which table supplied the mass.
    return columnMode()?smooth(.81f,.15f,g.jet):F(0);
}
inline F projected(const Surface& g,F pixel,F detail){
    if(!columnMode())return detail;
    F diameter=-2.f*g.margin;
    F coverage=smooth(0.f,1.f,diameter/pixel);
    F extent=hi(detail,coverage*sat(2.f*g.riverWet));
    extent=hi(extent,smooth(.0f,.84f,g.inundation)*smooth(78.f,21.f,pixel));
    return extent;
}
#include "alluvium.hpp"
#include "flumes.hpp"
#include "brook-cone.hpp"
struct Column {
    F share=0,depth=0,bed=0,roughness=0,load=0,algae=0,mineral=0,dissolved=0;
    F gauge=0,toe=0,stir=0;
    void resolve(const Frame& f,const Intersection& hit,const climate::Air& air,
                 F runoff,V velocity,F speed,F width,const tributary::Water& event,F attached=0.f){
        const auto& g=hit.field;
        share=hi(regional(g),attached);
        if(!any((share>0.f)&(runoff>0.f))){share=0;return;}
        F run=lo(2000.f,hi(0.f,-g.margin));
        V p=hit.dp;
        // A bed in the lee of a bend accumulates shoals. The long
        // stationary bands redistribute material across the section.
        F terraces=cell(f,7,p,0xfad5a40du)*smooth(516.f,106.f,width);
        F alluvium=cell(f,8,p,0x684d27a3u)*smooth(130.f,31.f,width);
        // Finer particles ride overlapping, zero-endpoint histories of
        // the routed current. The planetary clock never snaps to float.
        const auto age=ParcelClock::Age::at(f.riverTime*(1./107.));
        F fade=smooth(.5f,0.f,absF(F(age.a)));
        V first=p-velocity*(107.f*age.a),second=p-velocity*(107.f*age.b);
        auto layer=[&](int i,float span,uint32_t salt){
            F amount=smooth(span,.19f*span,width);
            if(!any(amount>0.f))return F(0);
            F x=cell(f,i,first,age.first+salt);
            F y=cell(f,i,second,age.second+salt+0x148943adu);
            return mix(y,x,fade)*amount;
        };
        F transport=layer(8,134.f,0x19a6f47du),jet=layer(9,30.f,0x4ca8712du);
        // Fines remain correlated along each streamline. The three
        // samples follow the horizontal drift over one eddy lifetime.
        // Narrow sites clip the mixing length to their wetted width.
        V tangent=velocity*(1.f/(.28f+speed));
        V shift=tangent*lo(22.f,.49f*run);
        F centres=jet;
        if(any(width<30.f)){
            auto line=[&](V site,uint32_t salt){
                return cell(f,9,site-shift,salt)+cell(f,9,site+shift,salt);
            };
            F trail=line(second,age.second+0x4ca8712du+0x148943adu);
            F lead=line(first,age.first+0x4ca8712du);
            centres=.43f*jet+.285f*mix(trail,lead,fade)*smooth(30.f,5.7f,width);
        }
        F streak=layer(10,7.53f,0xb7148961u);
        F plume=.39f*transport+.91f*centres+.36f*streak;
        bed=.58f*alluvium+.46f*terraces;
        // Dimensions are metres. Preserve the solved free surface.
        // Over long sections the power-law exponent is 3/4. The
        // lower-bound channel width is twice the bank distance.
        F span=2.f*run;
        F channel=.171f*sqrtF(span*sqrtF(span));
        F abrasion=sat(speed/(1.f+speed));
        F incision=hi(.21f,1.01f+.61f*(abrasion-.5f)-.53f*bed);
        depth=event.depth*(.08f+channel*incision/(1.f+channel*(1.f/54.)));
        F carried=0;
        {
            // A concentration is extensive only after multiplication
            // by the wetted section. Divide once after the optical
            // mixtures have reached the same physical receiver.
            F area=hi(.0001f,g.riverWet);
            F surveyed=sat(g.trunk/area);
            F storage=sat(g.sedimentLoad*(1.f/64));
            {
                F cross=hi(.0001f,g.trunk);
                F measured=g.immersed/cross;
                // At a waterline the profile terminates at the bed.
                // The small floor is a wet film for mixed detectors.
                F effective=hi(.012f,measured*event.depth);
                // A free jet carries its own pressure, directional roll and
                // entrainment. Fade the submerged operator with its optical
                // share even when an adjacent lane lies in the channel.
                gauge=surveyed*share;
                toe=sat(g.impulse/cross);
                // Bars shear in low water. Resolved bedforms steer
                // the stream around them without changing its stage.
                F scour=hi(.57f,1.f-.29f*bed-.19f*terraces);
                // The local solved column already carries its
                // complement of broad discharge where surveys meet.
                F sampled=mix(depth,effective*scour,surveyed);
                F fluid=hi(.012f,g.riverDepth*event.depth+effective*scour*surveyed);
                depth=sel(g.riverDepth>0.f,fluid,sampled);
                stir=sat(.5f+.69f*centres+.38f*transport+.33f*streak);
            }
            // Where no gauge is resolved, close the suspended fraction
            // with a runoff-dependent fine source and local bed yield.
            // These are estimated concentrations in mg/L, independent
            // of the deposition length stored for the morphology.
            F supply=1.4f+storage*(4.1f+18.f*abrasion)+event.turbid*(6.f+27.f*air.sediment);
            F provided=hi(0.f,g.suspension)/hi(g.trunk,area);
            carried=(provided+supply*(1.f-surveyed))*(1.f+.51f*event.turbid);
        }
        load=carried*hi(.3f,1.f+.61f*plume+.12f*bed);
        F canopy=air.temperature*air.rain;
        mineral=sat(.86f-.27f*air.temperature-.36f*canopy+.08f*alluvium+.34f*air.sediment);
        algae=sat((.09f+air.temperature*.51f)*(.95f-.85f*abrasion)+.13f*bed-.19f*plume);
        // Coloured dissolved matter is transported from vegetated
        // watersheds. This term absorbs, it contributes no backscatter.
        dissolved=(.061f+.294f*sq(canopy)+.206f*event.turbid)*hi(.41f,1.f-.56f*plume);
        roughness=.95f*plume+.18f*jet+.29f*alluvium;
    }
    V transfer(const Lamp& light,V n,F kd,F cosine,V froth,F air,
               const Frame& frame,V origin,V ray,V wave,V flow,F speed,F deposit,
               F pixel,F waveResponse)const{
        // Spectral bands centred at 650, 550 and 465 nm. A gauge in
        // mg/L is numerically g/m^3. CDOM absorption at 440 nm falls
        // exponentially with a 0.015 / nm spectral slope.
        F b=load*(.00134f+.00364f*mineral);
        F silt=load*(1.34f-.83f*mineral);
        V a=V(.336f,.057f,.014f)+V(.023f,.019f,.061f)*algae
           +V(.00087f,.0033f,.0086f)*silt+V(.04285f,.19205f,.68729f)*dissolved;
        V back=V(.00034f,.00083f,.00179f)+V(.0036f,.0047f,.0043f)*algae
              +V(.89f,1.f,1.12f)*b;
        V loss=a+back;
        V u{back.x/loss.x,back.y/loss.y,back.z/loss.z};
        auto irradiance=[](V e){return .213f*e.x+.715f*e.y+.072f*e.z;};
        auto path=[](F cosine){return 1.f/sqrtF(.4375f+.5625f*sq(sat(cosine)));};
        F second=dot(light.source.amber,n);
        F day=irradiance(light.field.primary)*sat(kd);
        F amber=irradiance(light.field.secondary)*sat(second);
        F fill=irradiance(light.field.sky+light.field.artificial)+.000001f;
        // The cosine average of the refracted diffuse ray path over a
        // hemisphere is 2 / (1 + sqrt(1 - 0.75^2)).
        F incoming=(day*path(kd)+amber*path(second)+fill*1.203776f)/(day+amber+fill);
        F outgoing=path(cosine);
        V volume=light.field.white*light.field.white;
        V bottom=light.field.bottom*light.field.bottom;
        V albedo(0.f);
        {
            // The broad bed is the unresolved parent material. The
            // thinner resolved branch replaces its normal and colour
            // using a refracted geodetic position on the submerged bed.
            F tint=sat(.38f+bed*.57f+.38f*deposit-.13f*mineral);
            alluvium::Sorting sorted(speed,deposit);
            tint=sat(.56f*sorted.tone+.44f*tint);
            V parent=mix(V(.076f,.093f,.097f),V(.361f,.297f,.185f),tint);
            parent=mix(parent,V(.141f,.152f,.149f),.08f+.09f*sorted.exposure);
            albedo=parent;
            F scale=pixel/hi(.19f,cosine)+.008f*depth;
            if(any((scale<7.5f)&(depth<15.f)&(share>0.f))){
                F ct=sqrtF(.4375f+.5625f*sq(cosine));
                V rayIn=ray*.75f-wave*(ct-.75f*cosine);
                V p=origin+(rayIn-n*dot(rayIn,n))*(depth/hi(.38f,-dot(rayIn,n)));
                V direction=flow*(1.f/hi(.1f,len(flow)));
                alluvium::Floor floor(frame,p,n,scale,depth,speed,deposit,direction,sorted);
                F sand=sat(tint+.78f*(floor.sand-sorted.tone));
                F vein=sat(.51f+.49f*floor.tone);
                V substrate=mix(V(.076f,.093f,.097f),V(.361f,.297f,.185f),sand);
                V slate=mix(V(.082f,.094f,.108f),V(.181f,.172f,.135f),mineral);
                V cobble=mix(slate,V(.323f,.335f,.338f),sq(vein));
                V grit=mix(substrate,cobble,floor.stone);
                albedo=mix(parent,grit*floor.occ,floor.support);
                V lit=light.field.sky+light.field.artificial;
                auto caustic=[&](V k,V incident){
                    F strength=floor.support*smooth(.157f,.031f,scale)*smooth(4.f,.82f,depth)
                               *smooth(0.f,.22f,dot(k,n));
                    F boost=0;
                    if(any((strength>0.f)&(incident.y>0.f)))
                        boost=alluvium::focus(frame,p,n,k,flow,depth,scale,waveResponse)*strength;
                    // Irradiance across a horizontal patch is continuous
                    // across the interface except for Fresnel return.
                    // A sloping clast sees the refracted source direction.
                    F ci=sat(dot(k,n)),ct=sqrtF(.4375f+.5625f*sq(ci));
                    V refracted=k*.75f+n*(ct-.75f*ci);
                    F rs=(.75f*ci-ct)/(.75f*ci+ct),rp=(ci-.75f*ct)/(ci+.75f*ct);
                    F pass=(1.f-.5f*(sq(rs)+sq(rp)))*(ci/ct);
                    return incident*(sat(dot(refracted,floor.normal))*pass*(1.f+boost));
                };
                lit=lit+caustic(light.source.sun,light.field.primary)
                       +caustic(light.source.amber,light.field.secondary);
                bottom=mix(bottom,lit,floor.support);
            }
        }
        // Lee shallow-water closure. Scatter within the suspended
        // column and light returned from the floor traverse different
        // diffuse return paths. Apply interface escape to their sum.
        auto band=[&](F loss,F u,F volume,F bottom,F albedo){
            F optical=depth*loss;
            F waterPath=incoming+1.03f*sqrtF(1.f+2.4f*u)*outgoing;
            F floorPath=incoming+1.04f*sqrtF(1.f+5.4f*u)*outgoing;
            F scatter=(.084f+.17f*u)*u*(1.f-littoral::attenuation(optical*waterPath));
            F transmit=littoral::attenuation(optical*floorPath)*albedo;
            F surface=1.f-1.7f*(scatter+transmit*.318309886f);
            return (1.633628f*scatter*volume+.52f*transmit*bottom)/hi(.41f,surface);
        };
        V radiance(band(loss.x,u.x,volume.x,bottom.x,albedo.x),band(loss.y,u.y,volume.y,bottom.y,albedo.y),
                   band(loss.z,u.z,volume.z,bottom.z,albedo.z));
        if(submerged::view.active){
            auto& layer=submerged::view.current;
            layer.begin(light,n,ray,wave,cosine,V(0),depth,share,loss,u,volume,incoming,outgoing,radiance);
            layer.pass=1.f-sq(air);
        }
        return mix(radiance,froth*froth,sq(air));
    }
};
struct Pulse { F h;V g; };
inline Pulse surge(const Frame& f,V p,V v){
    const auto& clock=parcelClock(f.riverTime);
    const auto& epoch=clock.height;
    F age=epoch.a,previous=epoch.b;
    F blend=smooth(.5f,0.f,absF(age));
    V a=p-v*(age*(1.f/.391f)),b=p-v*(previous*(1.f/.391f));
    auto band=[&](int j,ParcelClock::Phase phase,float amplitude){
        F ia=phase.s,ib=phase.c;
        const auto& layer=f.layers[j];
        const float base=-f.layers[j-1].origin;
        auto pair=[&](V at,uint32_t salt){
            Stratum part=layer;
            part.kind=0;part.salt=int32_t(uint32_t(part.salt)+salt);
            Wave l=sample<true,true>(part,at,base);
            part.salt=int32_t(uint32_t(part.salt)+0x4bec52f9u);
            Wave r=sample<true,true>(part,at,base);
            V g=V(layer.axisU)*(ia*l.du+ib*r.du)+V(layer.axisV)*(ia*l.dv+ib*r.dv)+V(layer.axisW)*(ia*l.dw+ib*r.dw);
            return Pulse{l.h*ia+r.h*ib,g};
        };
        auto left=pair(a,0x337b5debu+epoch.first),right=pair(b,0x082b6c23u+epoch.second);
        return Pulse{mix(right.h,left.h,blend)*amplitude,mix(right.g,left.g,blend)*amplitude};
    };
    auto swell=band(11,clock.swell,.0317f),chop=band(12,clock.chop,.0095f);
    return {swell.h+chop.h,swell.g+chop.g};
}
// 1 where a stream runs down a face too steep for gravel and pools.
inline F steepness(const Surface& s,V n){return smooth(.55f,1.5f,len(s.bedGradient-n*dot(n,s.bedGradient)))*mask(F(1.f),(s.bankSpan>0.f)&(s.lake<.00001f));}
// Fast water on a steep face is thin and covers only part of its bed. Bumps of the rock decide where: ragged edges, ribs that stand dry.
// Water that has left the rock is not asked: it tears by itself (nappe.hpp).
inline void thin(const Frame& frame,V dp,V n,F footprint,Surface& s){
    // The short ledges between two steps count too: water shoots over them as it came.
    const F steep=hi(steepness(s,n),smooth(.4f,2.f,s.jet+s.plunge)*mask(F(1.f),(s.bankSpan>0.f)&(s.lake<.00001f)))*(1.f-smooth(.30f,1.32f,len(s.bedGradient-n*dot(n,s.bedGradient)))*smooth(.28f,2.95f,s.jet));
    if(!any(steep*s.riverWet>0.f))return;
    const F half=hi(.4f,s.bankSpan),rock=.55f*littoral::froth(frame,9,dp,footprint)+.75f*littoral::froth(frame,10,dp,footprint)+.45f*littoral::froth(frame,11,dp,footprint);
    const F covered=ease(sat(.5f+(-s.margin/half-.30f-.55f*rock)/(.30f+1.2f*footprint/half)));
    s.riverWet=s.riverWet*(1.f-steep*(1.f-covered));
}
IN_WATER F displace(const Frame& frame,V dp,V d,V n,F distance,Surface& s)
#ifdef PART_WATER
{
    V g=s.normal-n*dot(n,s.normal);
    F contact=dot(g-n,d);
    F amount=s.riverWet*smooth(-.21f,-1.62f,s.margin)*smooth(126.f,43.f,distance)
            *smooth(.104f,.381f,contact)*smooth(.65f,3.8f,s.raw+(frame.level-7790.f));
    // A receiving cut already has its surface in the lake wavefield.
    // The local current survives there, but a second random surge must
    // not lift that shared surface or translate the submerged floor.
    F separation=s.bed-(frame.low+s.lake);
    F independent=sel(s.lake>0.f,smooth(1.f/256.f,.15f,separation),F(1));
    amount=amount*independent;
    // In a grazing view the optical interface still has the physical
    // normal, current and foam even as the height root becomes ill
    // conditioned. Restrict only the ray correction to safe contact.
    const auto rain=tributary::at(n,s.sedimentLoad,s.raw+(frame.level-7790.f),frame.riverTime);
    V v=s.stream-n*dot(n,s.stream);
    RiverAtlas::Pressure pool{0,0,V(0),s.stream};
    if(frame.riverImage&&!frame.riverImage->pools.empty()){
        F settled=1.f-smooth(.16f,1.4f,absF(dot(g,v))/hi(.1f,len(v)));
        F width=s.riverWet*smooth(-.027f,-.79f,s.margin);
        pool=frame.riverImage->currents(dp,distance,width*settled,s.stream);
        s.stream=pool.stream;
        v=s.stream-n*dot(n,s.stream);
        // Same dimensionless jump, transformed by the current critical
        // depth. The resting gravitational datum is never displaced.
        pool.grad=pool.grad*rain.depth;
        pool.rise=pool.rise*rain.depth;
        s.aeration=sat(pool.air*rain.speed);
        s.plunge=hi(s.plunge,pool.air*16.1f);
        V tilt=pool.grad-n*dot(n,pool.grad);
        s.normal=s.normal+tilt*(1.f-amount);
    }
    if(!any(amount>0.f))return 0;
    v=v*rain.speed;
    auto wave=surge(frame,dp,v);
    // Increase the dynamic head along the steepest runs. Add a standing
    // pressure wave over the fixed bed and a smaller bow at each stone.
    F speed=hi(.08f,len(v));
    F gradient=sat(-dot(g,v)/speed);
    F excitation=smooth(.018f,.351f,gradient)*smooth(.94f,2.489f,speed);
    F gain=rain.depth*(1.f+1.23f*excitation+1.68f*smooth(2.f,14.f,s.plunge));
    F surgeHead=wave.h*gain+pool.rise;
    V surgeSlope=wave.g*gain+pool.grad;
    if(any(excitation>0.f)){
        auto bed=frame.layers[11];
        bed.salt=int32_t(uint32_t(bed.salt)+0x1af37043u);
        Wave step=sample<true,true>(bed,dp,-frame.layers[10].origin);
        V derivative=V(bed.axisU)*step.du+V(bed.axisV)*step.dv+V(bed.axisW)*step.dw;
        surgeHead=surgeHead+step.h*(.068f*excitation);
        surgeSlope=surgeSlope+derivative*(.068f*excitation);
    }
    if(frame.riverImage){
        V derivative(0);
        F wake=frame.riverImage->stirred(d*distance,distance,&derivative);
        surgeHead=surgeHead+wake*.041f;
        surgeSlope=surgeSlope+derivative*.041f;
    }
    // One bounded Newton step about the exact still-water root. Limit
    // angular magnification on fragments approaching a grazing contact.
    F rise=surgeHead*amount;
    V slope=(surgeSlope-n*dot(n,surgeSlope))*amount;
    F travel=-rise/hi(hi(.091f,contact*.49f),contact+dot(d,slope));
    s.normal=s.normal+slope;
    s.raw=s.raw+rise*independent;s.bed=s.bed+rise;
    return travel;
}
#else
;
#endif
#include "nappe.hpp"
IN_WATER V shade(const Frame& frame,const Intersection& hit,V d,V ng,V ground,F pixel,
        F diffuse,F visibility,F direct,F terminator,F grain,F time,const Horizon* horizon,F dry,Face& wall,const stormfilm::Coat& coat={},const Lamp* incident=nullptr,const climate::Air* basin=nullptr,F routed=-1.f)
#ifdef PART_WATER
{
    const auto& s=hit.field;
    if(!any(s.riverCover>0.f))return ground;
    const V k=key(),n=hit.up;
    F channel=smooth(.04f,1.82f,s.raw+(frame.level-7790.f));
    F runoff=sel(routed>-.5f,routed,s.riverWet*channel);
    F bankReceiver=0.f,shoulder=0.f,span=0.f;
    auto within=[](F t){t=sat(t);return t*t*(3.f-2.f*t);};
    // Share of a strip along the water, from its middle line to `out` metres beyond the bank, with an edge `soft` metres wide. In a wide pixel it is the area the strip covers there.
    auto strip=[&](F at,F out,F soft){const F w=hi(soft,span);return within(.5f+(out-at)/w)-mask(within(.5f-(out+at+2.f*s.bankSpan)/w),span>0.f);};
    if(any(pixel>.46f)){
        auto eligible=(s.riverCover>0.f)&(s.bankSpan>0.f)&(routed<-.5f)&(s.trunk<.00001f)
                     &(s.lake<.00001f)&(((s.jet<.00001f)&(s.plunge<.00001f))|(pixel>.5f*s.bankSpan))
                     &(channel>.99999f)&(pixel>.46f);
        if(any(eligible)){
            // Use the physical margin of the channel where it crosses
            // this detector. The streamwise velocity supplies the local
            // transverse axis. Limit projection at grazing incidence.
            V across=cross(n,s.stream);
            F slope=sq(dot(d,across))/(hi(.0009f,dot(across,across))*hi(.0625f,sq(dot(d,n))));
            F lateral=pixel*sqrtF(1.f+lo(8.f,slope));
            // A cubic edge has variance 1/20 against a box's 1/12.
            // Matching second moments multiplies its span by sqrt(5/3).
            // A channel under two pixels wide is spread over two, so that it
            // stays the same line when the eye turns by half a pixel.
            const F wide=hi(.46f,lo(32.f,lateral))*(1.29099445f+.9f*smooth(2.f,1.f,s.bankSpan/hi(.01f,lateral)));
            // Integrate both banks of the same reach. Even when the
            // entire channel is smaller than the pixel it still carries
            // its own hydraulic opening, and no more.
            F farEdge=s.margin+2.f*s.bankSpan;
            F wider=s.riverCover*(within(.5f-s.margin/wide)-within(.5f-farEdge/wide));
            span=mask(wide,eligible);
            // Preserve the difference between the centreline aperture
            // and the admitted water at a partial or overlapping reach.
            F base=within((.22f-s.margin)*(1.f/.46f))-within((.22f-farEdge)*(1.f/.46f));
            F transport=sat(runoff+(1.f-base));
            wider=sel(base>runoff,wider*transport,hi(wider,runoff-base));
            // Falling water counts by its area too once its channel is no wider than two pixels.
            F local=runoff+smooth(.46f,1.27f,pixel)*sel((s.jet<.00001f)&(s.plunge<.00001f),F(1.f),smooth(.5f,1.f,pixel/hi(.01f,s.bankSpan)))*(wider-runoff);
            bankReceiver=mask(sat((local-runoff)/hi(.00001f,local)),eligible);
            shoulder=mask(sat((runoff-local)/hi(1.e-12f,1.f-local)),eligible);
            runoff=sel(eligible,local,runoff);
        }
    }
    F sediment=sat(s.sedimentLoad*(1.f/64));
    F moisture=s.riverCover*channel;
    F cobble=0;
    if(any(pixel<1.3f))cobble=cell(frame,11,hit.dp,0x1af37043u)*smooth(1.3f,.21f,pixel);
    F fine=0;
    if(any(pixel<.19f))fine=cell(frame,13,hit.dp,0xa18a3d91u)*smooth(.12f,.019f,pixel);
    F dirt=sat(.41f+.43f*sediment+.41f*cobble-.23f*grain+.21f*fine);
    F light=(.117f+.241f*terminator+.705f*diffuse*visibility)*(.654f+.318f*direct);
    V bar=mix(V(.145f,.141f,.138f),V(.744f,.617f,.431f),dirt)*(light*(1.f-.312f*sq(moisture)));
    if(incident){
        V gravel=mix(V(.145f,.141f,.138f),V(.744f,.617f,.431f),dirt)*(1.f-.312f*sq(moisture));
        bar=gravel*foliage::display(incident->bank(ng));
    }
    F dune=strip(s.margin-.64f*cobble-.23f*fine,1.24f+1.6f*sediment,F(2.32f));
    // No gravel stays on a steep face: there the bed is the rock of the wall.
    const F sheer=steepness(s,n)*mask(F(1.f),routed<-.5f);
    F fringe=moisture*(.077f+.84f*dune)*(1.f-sheer)*(1.f-s.bank.gravel);      // the land sheet knows the gravel of its rivers
    // A channel-centred ray may still put active gravel into the
    // pixel. Only the original dry fraction has land material. The
    // remaining bank is the eroded reach sampled above.
    fringe=fringe+(1.f-fringe)*shoulder;
    V bank=incident?foliage::display(mix(ground*ground,bar*bar,fringe)):mix(ground,bar,fringe);
    bank=sel(shoulder>.99999994f,bar,bank);
    bank=bank*(1.f-.31f*moisture*strip(s.margin,F(.49f),F(.76f)));
    if(incident&&basin&&columnMode()){
        // Moisture follows stage oscillation over the observed local
        // bank slope. Include both capillary storage and the kinetic
        // setup of the near-bank current. A low-gradient bar stays wet
        // over a wider reach than a cliff with the same substrate.
        F slope=sqrtF(hi(0.f,1.f-sq(sat(dot(ng,n)))));
        F kinetic=dot(s.stream,s.stream)*(.5f/9.81f);
        F elevation=.18f+.36f*basin->rain+.33f*sediment+.39f*kinetic;
        F span=lo(17.f,elevation/(.043f+slope));
        F mask=smooth(-.4f,.12f,s.margin)*smooth(1.f,.04f,s.margin/hi(.35f,span))*moisture;
        mask=mask*smooth(1.35f,.2f,pixel/hi(.35f,span));
        if(any(mask>0.f)){
            F size=pixel/hi(.23f,sat(-dot(ng,d)));
            F berm=cell(frame,10,hit.dp,0x653594d1u)*smooth(6.7f,1.8f,size);
            F splash=sat(.71f*(1.f-sat(s.margin/hi(.35f,span)))+.16f*berm+.16f*cobble);
            F zone=sat(mask*(.76f+.17f*berm-.26f*slope));
            V warm=mix(V(.213f,.182f,.116f),V(.381f,.336f,.235f),sat(.38f+.25f*berm+.52f*dirt));
            V coarse=mix(V(.039f,.046f,.054f),V(.188f,.162f,.143f),sat(.53f+.549f*grain+.51f*cobble));
            F sand=sat(.42f+.66f*sediment+.16f*berm-.33f*slope-.12f*kinetic);
            V pore=mix(coarse,warm,sand);
            V flux=incident->bank(ng);
            V wet=pore*flux*(1.f-.54f*splash);
            bank=foliage::display(mix(bank*bank,wet,zone));
        }
    }
    if(incident&&basin&&columnMode()&&any((s.inundation>0.f)&(pixel<78.f))){
        // The extra material belongs only to the surveyed floodplain.
        // Preserve the unsorted land between channels. Repeated stage
        // changes sort the grains and darken low, saturated crevices.
        F incidence=hi(.238f,sat(-dot(ng,d)));
        F width=pixel/incidence;
        F fine=sat(s.sorted/hi(s.inundation,.0001f));
        F tilt=sqrtF(hi(0.f,1.f-sq(sat(dot(ng,n)))));
        F flat=smooth(.63f,.109f,tilt);
        F steep=smooth(.28f,.65f,tilt);
        F exposure=s.inundation;
        auto at=[&](int i,uint32_t salt){
            F response=smooth(.85f*frame.layers[i].wavelengthMeters,
                              .18f*frame.layers[i].wavelengthMeters,width);
            if(!any(response>0.f))return F(0);
            alluvium::Parcel x(frame,i,hit.dp,salt);
            return arete::crest<false>(x.t,x.x,x.y,x.z,true).tint*response;
        };
        F bed=at(8,0x684d27a3u);
        F bend=at(9,0x541e654du);
        F wash=at(10,0x653594d1u);
        F grainMix=sat(.51f+.38f*bend+.24f*wash+.16f*cobble);
        F rockMix=sat(.3f+.59f*steep+.46f*bed+.31f*wash+.23f*grain);
        F silt=sat(.62f*fine+.23f*flat+.21f*grainMix+.35f*basin->sediment-.22f*steep);
        F waterLevel=sat(.12f+.65f*exposure+.23f*basin->rain+.19f*wash-.18f*bend);
        F drenched=smooth(.53f,.958f,waterLevel);
        F cover=smooth(.042f,.841f,exposure+.19f*wash+.31f*bed-.31f*steep+.14f*bend);
        cover=cover*sat(4.f*exposure)*(.89f-.43f*steep)*smooth(78.f,19.f,pixel);
        // Keep the banks warm on old quartz bars and neutral under a
        // flood. The base rock spectrum reappears after sorting.
        F clay=sat(.37f+.49f*basin->sediment-.29f*basin->rain+.27f*bed);
        V gravel=mix(V(.081f,.093f,.106f),V(.223f,.19f,.15f),rockMix);
        V pale=mix(V(.379f,.325f,.247f),V(.291f,.192f,.116f),clay);
        V grains=mix(gravel,pale,silt);
        F texture=.795f+.364f*grainMix+.141f*cobble+.098f*grain;
        F saturation=.22f+.39f*fine+.23f*grainMix;
        F moisture=sat(drenched*saturation+coat.damp*.36f);
        V direct=incident->bank(ng);
        V matte=grains*direct*(texture*(1.f-.71f*moisture));
        {
            // A thin film fills the crevices. Its copper-tinted diffuse
            // return gives way to a broader reflected stellar lobe.
            F r=.12f+.17f*(1.f-fine);
            F angle=sat(-dot(ng,d));
            F grazing=sq(sq(1.f-angle))*(1.f-angle);
            F specular=(.021f+.979f*grazing)*sq(moisture)*(.25f/hi(.35f,angle));
            auto varnish=[&](V axis,V source){
                V h=axis-d;
                F c=dot(h,ng)/sqrtF(hi(.000001f,dot(h,h)));
                F lobe=sq(r)/sq(1.f+(sq(r)-1.f)*sq(sat(c)));
                F nl=sat(dot(ng,axis));
                return source*(specular*lobe*(nl/(nl+.18f)));
            };
            matte=matte+varnish(incident->source.sun,incident->field.primary)
                       +varnish(incident->source.amber,incident->field.secondary);
        }
        bank=foliage::display(mix(bank*bank,matte,cover));
    }
    bank=schist(frame,hit,d,ng,n,bank,pixel,direct,visibility,terminator,dry,wall,incident);
    {
        // Spray keeps the rock beside a fall wet: darker, and wider the
        // faster the water comes down.
        const F splashed=1.8f+.55f*(s.jet+s.plunge);
        F soaked=hi(smooth(1.2f,7.f,s.jet+.5f*s.plunge),.8f*sheer*channel)*strip(s.margin,.2f+.625f*splashed,.75f*splashed);
        bank=bank*(V(1.f)-V(.34f,.31f,.27f)*soaked);
    }
    if(ranges::enabled()&&!newland::shelter.lands.empty()&&any(s.trunk<.00001f)){
        // Beside a fall on land cut by ice lies no gravel: the wall itself, wet, with the strands that run down it (ranges-rock.hpp).
        const V slope=s.bedGradient-n*dot(n,s.bedGradient);
        bank=mix(bank,ground,mask(smooth(.8f,1.5f,len(slope))*newland::iced(n)*smooth(.9999f,.90f,s.riverWet),s.trunk<.00001f));
    }
    if(!any(runoff>0.f))return bank;
    if(any(bankReceiver>0.f)){
        // A ray centred on a dry bank can still include water beside
        // it. The additional water share rests on the local transverse
        // pressure plane. Keep the exposed bank's normal on its rock.
        V water=norm(ng+(n-ng)*bankReceiver);
        ng=sel(bankReceiver>0.f,water,ng);
    }
    const auto rain=tributary::at(n,s.sedimentLoad,s.raw+(frame.level-7790.f),frame.riverTime);
    V current=(s.stream-n*dot(n,s.stream))*rain.speed;
    F speed=hi(.08f,len(current));
    V along=current*(1/speed);
    V across=norm(cross(n,along)+V(.0001f));
    F plunge=smooth(1.11f,10.8f,s.plunge);
    F spray=smooth(.33f,6.6f,s.jet);
    F vertical=hi(0.f,-dot(along,s.normal));
    F grade=sat(vertical);
    // Flow advection uses the horizontal shell coordinates. Vertical
    // velocity bends the sheet and drives entrainment at impact.
    V flow=(along-n*grade*(1.f-spray))*speed;
    V run=norm(along-n*lo(vertical,11.f)+V(.0001f));
    F pressure=smooth(.018f,.456f,grade+.24f*sq(cobble)+.38f*plunge);
    F face=sat(-dot(ng,d));
    F width=pixel/hi(.116f,face);
    F fallSpeed=s.jet;
    F curtain=smooth(.30f,1.32f,vertical)*smooth(.28f,2.95f,fallSpeed);
    F feed=0,attached=0;
    if(any((s.filmDischarge>0.f)|((fallSpeed>0.f)&(s.trunk>0.f)))){
        F surveyed=sat(s.trunk/hi(.0001f,s.riverWet));
        F natural=curtain;
        // The break at the brink is set by the sheet's own depth.
        // On the approach much of a coherent jet still sees the bed.
        // Trace that fraction through the same suspended mineral and
        // dissolved load all the way up to the moving air interface.
        feed=nappe::airborne(s)*smooth(0.f,.0125f,s.filmDischarge);
        F drop=sq(fallSpeed)*(.5f/9.81f);
        F thickness=hi(.003f,s.filmDischarge*rain.load/speed);
        F detached=smooth(.012f,.63f,drop/thickness)*smooth(.08f,.75f,fallSpeed);
        // Resolve how much of the incoming vertical impulse is
        // still airborne as the receiving jump takes over the load.
        F descent=smooth(.018f,.86f,fallSpeed/hi(.012f,fallSpeed+s.plunge));
        // A reach partway between sliding over its bed and a
        // free fall carries only part of its water through the
        // ballistic opening. The pressure solver supplies a mass
        // weighted age and splits downward impulse between free
        // water and the jump. U_z/(g*t) recovers the released share
        // without using the local inclination as a second gate.
        F potential=9.81f*s.filmTransit;
        F impulse=(fallSpeed+s.plunge)*s.filmDischarge;
        F release=sat(impulse/hi(1.e-9f,potential));
        // The jump retains incident momentum beyond the end of the
        // falling surface. At reattachment, only the part still moving
        // down that surface can keep the detached film over the pool.
        // Leave the airborne solution intact before the roller forms.
        F downward=vertical*speed;
        F receiving=s.plunge/hi(.012f,s.plunge+downward);
        // The jump loses support at the lateral shore before the
        // incoming age is retired. On a wet shelf both speeds can
        // vanish. Normalize the descending part instead in that
        // limit, so a flat receiver cannot retain a free curtain.
        auto shelf=(s.riverDepth>0.f)&(s.trunk<.00001f)&(s.lake<.00001f)
                 &(potential>0.f)&(s.plunge+downward<.012f);
        receiving=sel(shelf,1.f-downward*(1.f/.012f),receiving);
        F sheet=hi(curtain,detached*(1.f-receiving))*descent;
        sheet=sel(potential>0.f,sheet*release,sheet);
        curtain=curtain+feed*(sheet-curtain);
        // Water that drops steeper than about 60 degrees, and further than it is thick, has left the rock: nothing of it still slides.
        curtain=curtain+feed*smooth(1.f,2.2f,vertical)*smooth(.63f,4.f,drop/thickness)*descent*(1.f-curtain);
        // At a split lip, descent pressure survives over the dry ribs.
        // Only the discharged part owns free-sheet transmission. A mapped
        // channel can still carry attached water under such a dry slot.
        // The local stream outside that channel keeps its own curtain.
        curtain=hi(0.f,curtain-hi(0.f,surveyed-feed)*natural);
        attached=surveyed*smooth(.999f,.934f,curtain);
    }
    // A plunging tributary can arrive without a mapped gauge. Match
    // the incoming power per metre q*V²/2 with the kinetic power carried
    // out by the pool U*h*u²/2. Gravity limits those waves to u² < g*h.
    F poolTurn=0,poolSpeed2=0;
    auto strike=(feed>0.f)&(s.plunge>0.f)&(s.filmTransit>0.f)&(s.riverDepth>0.f)
               &(s.trunk<.00001f)&(s.lake<.00001f)&(runoff>0.f);
    if(any(strike)){
        F depth=hi(0.f,s.riverDepth*rain.depth);
        F power=hi(0.f,s.filmDischarge*rain.load)*sq(s.plunge);
        F gravity=9.81f*depth;
        F fraction=sat(s.plunge*s.filmDischarge/hi(1.e-9f,9.81f*s.filmTransit));
        F delivered=mask(feed*fraction*smooth(.018f,.145f,depth),strike);
        poolTurn=delivered*power/hi(1.e-9f,power+speed*depth*gravity);
        poolSpeed2=gravity*poolTurn;
        // The turning sheet yields its covered area to the roller
        // as momentum enters the receiver. Keep the pressure surface.
        curtain=curtain*(1.f-poolTurn);
    }
    // The local bed already includes the rock aperture in its
    // stored depth. As the hydraulic jump takes the incoming
    // momentum, a submerged rib no longer occludes the receiving
    // surface. Retain the exposed relief and the outer bank filter.
    auto tail=(s.plunge>0.f)&(runoff>0.f)&(s.riverWet<s.riverCover)
             &(s.riverDepth>0.f)&(s.trunk<.00001f)&(s.lake<.00001f)
             &(routed<-.5f)&(channel>.9999f)&(absF(s.filmInset)>0.f);
    if(any(tail)){
        F open=sat(s.riverWet/hi(.00001f,s.riverCover));
        F drowned=smooth(0.f,.5f,open)*smooth(0.f,.12f,s.riverDepth);
        F contact=smooth(.6f,1.f,s.plunge/hi(.012f,s.jet+s.plunge));
        // The fraction above also reaches one at a stationary bank.
        // Scale by the jump head relative to the stored water depth.
        F drive=smooth(0.f,1.f,sq(s.plunge)/hi(.012f,19.62f*s.riverDepth));
        F interior=smooth(0.f,.23f,-s.margin)*smooth(0.f,.23f,absF(s.filmInset));
        F pool=contact*drive*drowned*interior*(1.f-curtain);
        runoff=runoff+mask(pool*hi(0.f,s.riverCover*channel-runoff),tail);
    }
    Column waterway;
    if(basin&&incident&&columnMode())
        waterway.resolve(frame,hit,*basin,runoff,current,speed,width,rain,attached);
    // The projected free-sheet aperture is applied by cascade exactly
    // once. The rock receiver beside it has already taken the spray.
    // Coverage belongs to this ray. An adjacent strip can be airborne,
    // attached, or absent without changing the domain of the blend.
    auto finish=[&](V liquid){
        auto full=runoff>.99999994f;
        if(all(full))return liquid;
        V mixed=mix(bank,liquid,runoff);
        auto receiver=(waterway.share>.99999994f)|(routed>-.5f);
        auto partial=(runoff>0.f)&(runoff<1.f)&((waterway.share>0.f)|receiver);
        if(any(partial)){
            V linear=littoral::root(mix(bank*bank,liquid*liquid,runoff));
            V integrated=sel(receiver,linear,mix(mixed,linear,waterway.share));
            mixed=sel(partial,integrated,mixed);
        }
        return sel(full,liquid,sel(runoff>0.f,mixed,bank));
    };
    V freeJet(0.f);
    if(any((curtain>0.f)&(runoff>0.f))){
        freeJet=cascade(frame,hit,d,ng,across,current,rain.load,width,direct,visibility,terminator,bank,incident,fallSpeed);
        if(all(curtain>.999999f))return finish(freeJet);
    }
    const auto& clock=parcelClock(frame.riverTime);
    const auto& epoch=clock.drift;
    F age=epoch.a,older=epoch.b;
    F blend=smooth(.5f,0.f,absF(age));
    V a=hit.dp-flow*(age*(1.f/.718f));
    V b=hit.dp-flow*(older*(1.f/.718f));
    auto advect=[&](int k,uint32_t salt){
        auto left=cell(frame,k,a,salt+epoch.first),right=cell(frame,k,b,salt+0x583def23u+epoch.second);
        return mix(right,left,blend);
    };
    // Approximate a 0.01786 second exposure. The projected
    // motion in cells determines resolved crest and slope amplitudes.
    // Fitted correlations use a cubic 3D cardinal interpolation kernel.
    F shutter=(speed+.29f*s.jet+.17f*s.plunge)*0.017857143f;
    auto scalarResponse=[&](int layer){
        F u=shutter*frame.layers[layer].scale;
        return 1.f/(1.f+.14f*sq(u));
    };
    F b12=scalarResponse(12),b13=scalarResponse(13),b14=scalarResponse(14);
    // Two symmetric Gauss nodes through the advected ripple band.
    constexpr float node=0.005154913f;
    V advection=flow*node;
    auto average=[&](int layer,uint32_t salt){
        auto at=[&](V x,uint32_t h){
            return .5f*(cell(frame,layer,x-advection,h)+cell(frame,layer,x+advection,h));
        };
        return mix(at(b,salt+0x583def23u+epoch.second),at(a,salt+epoch.first),blend);
    };
    F broad=0,roll=0;
    // The projected ripple envelope and its lost power use the same
    // filter. Each band unresolved by the detector continues to scatter.
    const F r10=smooth(6.f,.78f,width),r11=smooth(1.74f,.181f,width);
    const F r12=smooth(.42f,.049f,width),base13=smooth(.11f,.014f,width);
    const F base14=smooth(.022f,.003f,width);
    // A fully resolved gauge carries its own solenoidal shear.
    // Avoid tracing a second broad layer where it has no support.
    if(any((width<6.f)&(waterway.gauge<1.f)))
        broad=advect(10,0x7879552fu)*r10;
    if(any((width<1.74f)&(waterway.gauge<1.f)))
        roll=advect(11,0xd365c52bu)*r11;
    flumes::Roller roller;
    F rolling=hi(waterway.gauge,poolTurn);
    if(any((rolling>0.f)&(width<7.53f))){
        F column=sel(poolTurn>waterway.gauge,s.riverDepth*rain.depth,waterway.depth);
        roller.resolve(frame,hit.dp,n,flow,speed,column,rolling,grade,width,broad,roll);
    }
    F curl=0,ripple=0,lenses=0;
    F rr12=r12;
    F pupil=columnMode()?F(1):F(0);
    F r13=0.f,r14=0.f;
    auto fineWave=[&](int layer,uint32_t salt,F baseline,F& rms){
        bubbleCone::Lens lens(width,frame.layers[layer],pupil);
        auto shutterFilter=[&](F value){
            if(layer==12)return value*b12;
            if(layer==14)return value/(1.f+.083f*sq(shutter*frame.layers[14].scale));
            return value;
        };
        rms=baseline;
        if(!any(lens.gate>0.f)){
            if(!any(baseline>0.f))return F(0);
            return shutterFilter(layer==12?advect(12,salt):average(layer,salt))*baseline;
        }
        rms=mix(baseline,lens.tail*sqrtF(lens.retainedSignal()),lens.gate);
        F coarse=0,sharp=0;
        if(any((lens.tail>0.f)&(lens.gate>0.f))){
            auto at=[&](V x,uint32_t h){
                if(layer==12)return lens.measure<false>(frame,layer,x,h).h;
                return .5f*(lens.measure<false>(frame,layer,x-advection,h).h+
                            lens.measure<false>(frame,layer,x+advection,h).h);
            };
            coarse=shutterFilter(mix(at(b,salt+0x583def23u+epoch.second),at(a,salt+epoch.first),blend)*lens.tail);
        }
        if(any((lens.gate<1.f)&(baseline>0.f)))sharp=shutterFilter(layer==12?advect(12,salt):average(layer,salt))*baseline;
        return sel(lens.gate>.9999999f,coarse,mix(sharp,coarse,lens.gate));
    };
    curl=fineWave(12,0x972d289bu,r12,rr12);
    ripple=fineWave(13,0x41c3a78bu,base13,r13);
    lenses=fineWave(14,0x91786dddu,base14,r14);
    // A pressure-driven roller sheds bubbles behind the hydraulic
    // jump. The faster jet stretches the packet along the stream.
    if(any((spray>0.f)&(width<.32f))){
        F window=smooth(.32f,.048f,width)*spray;
        V rope=hit.dp+across*(.16f*roll+.042f*curl);
        V head=flow*(.46f/.718f);
        F line=mix(cell(frame,12,rope-head*older,0x0ae7c3f1u),
                   cell(frame,12,rope-head*age,0x7dcd860bu),blend);
        curl=curl+line*window;
        roll=roll+window*(.27f*broad+.171f*line);
    }
    F crest=.34f*broad+.43f*roll+.51f*curl+.351f*ripple+.236f*lenses;
    F crossSlope=.49f*roll-.57f*curl+.51f*ripple-.29f*lenses;
    F intensity=(.191f+.154f*pressure+.102f*sq(cobble))*rain.speed;

    // Randomly phased wave packets with directional dispersion. Two
    // decorrelated height fields act as quadrature bases for each band.
    // Carry them downstream, adding their derivatives in the tangent plane.
    V gradient(0);
    F breaking=0;
    // Finite-fetch slope energy. Resolve the wind in the moving-water
    // frame. The available fetch is the upstream chord to the nearest
    // occupied bank. Near a tangent, retain at most four bank radii.
    F b12wind=0,b13wind=0,b14wind=0,filmWind=0;
    if(airflow::valid()){
        const auto air=airflow::sample(0,n,frame.riverTime);
        F radius=sqrtF(hi(1.e-14f,sq(n.x)+sq(n.z)));
        V east(n.z/radius,F(0),-n.x/radius),north=cross(n,east);
        F drag=.615f/sqrtF(1.f+.00064f*(sq(air.u)+sq(air.v)));
        V relative=east*(air.u*drag)+north*(air.v*drag)-current;
        F scale=dot(relative,relative);
        F windU=sqrtF(hi(0.f,scale));
        F parallel=sat(sq(dot(along,relative))/(scale+.0001f));
        F windReach=hi(0.f,-s.margin)/sqrtF(1.f-.9375f*parallel);
        // Plant (1982), doi 10.1029/JC087iC03p01961, gives the
        // downwind input rate. Use it for relaxation toward the
        // saturated slope spectrum, with a 4 nu k^2 energy sink.
        F friction2=scale*(.0011f+.00003f*windU);
        F upper=.00256f*windU;
        // The column solver may be inactive in a packet made solely
        // of airborne water. Its bottom depth is meaningful only on
        // the submerged share. A neighboring bed cannot endow a free
        // jet with a fetch, or make it scatter ambient wind energy.
        F budget=waterway.share*upper/sqrtF(1.f+sq(upper*(1.f/.024f)));
        auto packet=[&](float k,float share){
            constexpr float gravity=9.80665f,tension=.000074f;
            float omega=std::sqrt(k*(gravity+tension*k*k));
            float group=(gravity+3.f*tension*k*k)/(.000001f+2.f*omega);
            float damping=.000004f*k*k;
            F growth=friction2*(.04f*k*k/omega);
            F rate=growth+damping;
            F duration=(windReach/group)*rate;
            F limit=hi(.00001f,waterway.depth)*k;
            F finite=sat(limit);
            F exposure=duration/(1.f+duration);
            return budget*(share*finite)*exposure*(growth/rate);
        };
        b12wind=packet(8.7f,.25f);
        b13wind=packet(37.1f,.25f);
        b14wind=packet(139.4f,.25f);
        filmWind=packet(381.f,.25f);
    }
    // Current stress can remain strong on a nearly level water surface.
    // Couple it to the gravity-wave speed squared, g tanh(kh) / k. Use
    // observed depth and the changing shear from the moving water column.
    const bool carry=riverRoughness();
    F stress=0,gravity10=0,gravity11=0,resolvedStress=0;
    if(carry){
        // The 21 cm depth floor stabilizes only the shear estimate.
        // The known water column still limits wave heights in shallows.
        F local=sel(s.riverDepth>0.f,s.riverDepth*rain.depth,F(.093f));
        F column=hi(0.f,mix(local,waterway.depth,waterway.share));
        F depth=hi(.21f,column);
        const float k=3.1415926536f/frame.layers[10].wavelengthMeters;
        F x=lo(4.5f,k*depth),y=sq(x);
        F tanhkh=lo(1.f,x*((945.f+y*(105.f+y))/(945.f+y*(420.f+15.f*y))));
        F speed2=dot(current,current);
        F wet=sq(1.f-spray)*smooth(.04f,.32f,s.riverWet);
        F shear=waterway.share*(.84f*waterway.roughness+.71f*(waterway.stir-.5f));
        F patch=shear/sqrtF(.262144f+sq(shear));
        // Smooth transition near U/c = 0.59. The reference RMS slope
        // per tangent direction is 0.25, modulated by measured shear.
        // The surface current dies under a free jet. Its deposited
        // power still drives gravity waves on the receiving water.
        F forcing=(wet*speed2+poolSpeed2)/(.35f*((9.81f/k)*tanhkh)+speed2+poolSpeed2);
        stress=.0625f*forcing*(1.f+.46f*patch);

        // Allocate pressure head between two advected gravity bands. The
        // squared height budget is limited by both depth and kinetic head.
        // The variance ratio converts that height to slope per tangent axis.
        F head=(.5f/9.81f)*(speed2+poolSpeed2),amplitude=column*head/hi(1.e-7f,column+head);
        F reach=hi(0.f,-s.margin);
        auto band=[&](int layer,float share,float weight){
            const auto& stratum=frame.layers[layer];
            F fetch=reach/(reach+.5f*stratum.wavelengthMeters);
            F ceiling=(.44147f/.13665f)*sq(amplitude*stratum.scale)*(weight*fetch);
            F target=share*stress;
            return target*ceiling/hi(1.e-12f,ceiling+target);
        };
        gravity10=band(10,.30f,.75f);
        gravity11=band(11,.075f,.25f);
        filmWind=filmWind+hi(0.f,stress-(gravity10+gravity11));
    }
    F gain=.66f+.76f*pressure+.24f*absF(roll);
    constexpr float packetPower=26.f/35.f;
    F densityGain=hi(.36f,1.f+waterway.share*waterway.roughness);
    F modulation=sqrtF(densityGain);
    F windToWave=1.f/(.44147f*packetPower*sq(gain)*densityGain);
    F slopeVariance=0;
    auto waves=[&](int j,float omega,float baseline,F target){
        F amp=sqrtF(sq(F(baseline))+windToWave*target);
        const auto& layer=frame.layers[j];
        const float span=layer.wavelengthMeters;
        // The gravity bands see both projected detector axes. The same
        // aperture governs their retained and unresolved slope power.
        F footprint=j<12?sqrtF(.5f*(sq(width)+sq(pixel))):width;
        F visibility=smooth(1.13f*span,.168f*span,footprint);
        F u2=sq(shutter*layer.scale);
        F response=(1.f-0.000013287f*omega*omega)/(1.f+.231f*u2);
        bubbleCone::Lens lens(footprint,layer,pupil);
        F power=mix(sq(visibility*response),sq(lens.tail*response)*lens.retainedGradient(),lens.gate);
        slopeVariance=slopeVariance+sq(amp)*(1.f-power);
        if(j<12)resolvedStress=resolvedStress+target*power;
        if(!any((visibility>0.f)|(lens.tail*lens.gate>0.f)))return;
        V u(layer.axisU),v(layer.axisV),w(layer.axisW);
        auto phase=[&](V at,uint32_t salt,ParcelClock::Phase angle){
            auto part=layer;
            part.kind=0;
            part.salt=int32_t(uint32_t(layer.salt)+salt);
            F s=angle.s,c=angle.c;
            V exact(0.f),point(0.f);
            if(any((lens.tail>0.f)&(lens.gate>0.f))){
                auto jet=lens.measure<true>(frame,j,at,salt,s,c);
                exact=(u*jet.du+v*jet.dv+w*jet.dw)*lens.tail;
            }
            if(any((visibility>0.f)&(lens.gate<1.f))){
                auto first=sample<true,true>(part,at,-frame.layers[j-1].origin);
                part.salt=int32_t(uint32_t(part.salt)+0x749afae1u);
                auto second=sample<true,true>(part,at,-frame.layers[j-1].origin);
                point=u*(first.du*s+second.du*c)+v*(first.dv*s+second.dv*c)+w*(first.dw*s+second.dw*c);
            }
            // Keep point evaluation where the footprint is infinitesimal.
            V averaged=sel(lens.gate>.9999999f,exact,mix(point*visibility,exact,lens.gate));
            return sel(lens.gate>0.f,averaged,point);
        };
        auto carrier=j==10?clock.longWave:(j==11?clock.swell:clock.crest);
        auto pair=[&](V at,uint32_t salt){
            if(j<=12)return phase(at,salt,carrier);
            const auto* exposure=j==13?clock.cap:clock.ripple;
            return .5f*(phase(at-advection,salt,exposure[0])+phase(at+advection,salt,exposure[1]));
        };
        V surface=mix(pair(b,0x9a71d742u+epoch.second),pair(a,0x4353bd1au+epoch.first),blend);
        surface=surface*span;
        V plane=surface-ng*dot(ng,surface);
        visibility=sel(lens.gate>0.f,F(1),visibility);
        if(j<=12)visibility=visibility*response;
        if(j==14)visibility=visibility/(1.f+.104f*u2);
        gradient=gradient+plane*(amp*visibility);
        if(j>=12)breaking=breaking+dot(plane,run)*(.23f*visibility);
    };
    if(carry){
        if(any(gravity10>0.f))waves(10,2.0227f,0.f,gravity10);
        if(any(gravity11>0.f))waves(11,4.0815f,0.f,gravity11);
    }
    waves(12,9.272f,.063f,b12wind);
    waves(13,19.18f,.064f,b13wind);
    waves(14,39.61f,.039f,b14wind);
    // Crossfade two independently seeded advected fields at constant
    // mean square. The smoothstep weight's integrated power is 26/35.
    F gainBlend=sqrtF(packetPower/(sq(blend)+sq(1.f-blend)));
    V wave=norm(ng+((across*crossSlope+run*crest)*intensity+
                gradient*gain)*(gainBlend*modulation)-coat.gradient);
    // Walls, piers, posts and hulls in this water (wash-scope.hpp): calm behind them, standing waves before them.
    wash::Touch built;bool washed=false;F calm(1),washVariance(0);
    if(wash::Scope::now.ask){
        const F size=pixel/sqrtF(hi(.04f,sat(-dot(ng,d))));
        washed=wash::Scope::now.ask(wash::Scope::now.owner,d*(hit.t*1.e6f),pixel,built);
        if(washed){
            calm=(1.f-.72f*built.lee)*(1.f-.45f*built.stir);
            const auto still=wash::standing(built,2.1f*(curl-roll),size);
            wave=norm(ng+((across*crossSlope+run*crest)*intensity+gradient*gain)*(gainBlend*modulation*calm)-coat.gradient-still.slope-built.wake);
            washVariance=still.lost+built.lost+.012f*built.stir;built.foam=hi(built.foam,1.12f*built.stir);
        }
    }
    // Mean-square interpolation weights for uniform lattice values
    // are 0.13665 per scalar and 0.44147 for each partial derivative.
    // The scalar wave coefficients above contribute independently
    // along and across the current. Their sums of squares give the
    // trace of the slope covariance. Half the trace is per axis.
    F lost=.115600f*(1.f-sq(r10))+.425000f*(1.f-sq(r11))
          +.585000f*(1.f-sq(b12*rr12))+.383301f*(1.f-sq(b13*r13))
          +.139796f*(1.f-sq(b14*r14));
    F unresolved=packetPower*
                  (.44147f*slopeVariance*sq(gain)+.06832f*sq(intensity)*lost);
    // Unresolved facets above upwelling sediment and depositional bars
    // scatter the same incident light over a wider solid angle.
    unresolved=unresolved*densityGain+coat.variance;
    unresolved=unresolved+filmWind;
    if(washed)unresolved=unresolved*sq(calm)+washVariance;

    if(riverFaces()){
        // The far side of a wave hides behind its crest: nobody sees a face that leans away from the eye. Turn such faces back to the flattest that can be seen, softly; else they shine as bare mirrors of the pale horizon.
        const F m_=0.f-dot(d,wave),q_=.45f*face,seen_=q_+.5f*((m_-q_)+sqrtF(sq(m_-q_)+sq(.35f*face)+1.e-9f));
        // Ripples too small for the pixel lean both ways, but the sides that lean towards the eye fill more of the view: on average the water shows more of itself and mirrors a higher, deeper blue sky.
        const F s_=sqrtF(.5f*unresolved+.0012f),r_=seen_/s_,lean_=s_/(r_+.8f/(1.f+r_*(1.f+r_)));
        wave=norm(wave-d*(seen_+lean_-m_));
    }
    F angle=sat(-dot(wave,d));
    V reflected=d+wave*(2*angle);
    F roughness=.054f+.142f*pressure+.071f*smooth(.031f,1.3f,width);
    roughness=sqrtF(sq(roughness)+0.690000000f*unresolved);
    V sky=skylight::surfaceSky(frame,hit.dp,n,reflected,frame.level+s.bed,roughness);
    if(horizon&&horizon->coast&&any((face<.91f)&(runoff>0.f))){
        V echo=d+n*hi(.021f,dot(reflected-d,n));
        auto q=horizon->reflect(d,echo,roughness,hit.t*1.e6f,hit.az,hit.rank);
        if(incident){
            // The compact horizon response stores lit terrain. Recover
            // its reflectance at low sun, keeping the geometric mask.
            F legacy=hi(.156f,.127f+.929f*direct*visibility);
            V tint=mix(incident->field.white*(1.f/legacy),V(1),smooth(.15f,.52f,dot(k,n)));
            q.color=q.color*tint;
        }
        sky=mix(sky,q.color,.92f*q.coverage*smooth(.91f,.673f,face));
    }
    if(frame.riverImage){
        F t=hit.t*1.e6f;
        sky=frame.riverImage->fallingEcho(sky,hit.dp,reflected,n,s.bed+(frame.level-7790.f),
                                           t,face,roughness,runoff,direct,visibility,terminator,incident?&incident->field.white:nullptr);
        if(frame.lakeTrees){
            V skyPower=incident?incident->field.sky:V(1.f)*(.051f+.138f*terminator);
            V primary=incident?incident->field.primary:V(1.f)*(direct*visibility);
            V companion=incident?incident->field.secondary:V(0);
            sky=frame.lakeTrees->observe(sky,d*t,reflected,t,face,roughness,pixel,
                                         runoff,skyPower,primary,companion);
        }
    }
    F depth=rain.depth*hi(.093f,1.93f*smooth(.07f,-6.27f,s.margin)+.18f*cobble+.04f*fine);
    depth=sel(s.riverDepth>0.f,hi(.012f,s.riverDepth*rain.depth),depth);
    depth=mix(depth,waterway.depth,waterway.share);
    // Specific head, integrated sediment load and local Froude number
    // determine the relative concentrations of entrained air and fines.
    // The transcritical band widens where cobble roughness is greater.
    F froude=speed/sqrtF(9.81f*depth);
    F shear=speed*(grade+.018f)*(.871f+.381f*cobble);
    F shoal=smooth(.63f,1.9287f,froude);
    F loss=sat(.88f*shear+.33f*shoal+.291f*shear*shoal+.962f*plunge+.37f*spray);
    F entrained=0,dispersed=0;
    // A sounded tributary has its own receiving column even when no
    // regional gauge crosses the pool. Admit it only under a plunging
    // discharge. The lake surface accounts for its own impact plume.
    F landing=mask(feed*smooth(.31f,2.4f,s.plunge),(s.riverDepth>0.f)&(s.lake<.00001f)&(s.riverWet>0.f));
    F localPlume=landing*(1.f-sat(s.trunk/hi(.0001f,s.riverWet)));
    F plumeShare=waterway.gauge+localPlume;
    if(any(plumeShare>0.f)){
        // Belanger conjugate depths for a stationary hydraulic jump.
        // Energy lost per unit incident depth is (r-1)^3 / (4r),
        // r = h2/h1. Carry the air plume to the toe instead of
        // lighting the entire section whenever the grade increases.
        F r=hi(1.f,.5f*(sqrtF(1.f+8.f*sq(froude))-1.f));
        F dh=r-1.f;
        F jump=sq(dh)*dh/(4.f*r);
        F energy=jump/(jump+.13f);
        F tongue=waterway.toe;
        F streak=waterway.stir;
        F tail=energy*tongue;
        F bedDrag=sq(speed)*(.005f+.028f*sat(.5f+.36f*cobble))/(9.81f*depth);
        F skin=bedDrag/(bedDrag+.66f);
        F base=smooth(.018f,.51f,grade)*smooth(.54f,1.31f,froude);
        // The downstream impulse is a section average. Sort it
        // into resolved anabranches and a trail at the local toe.
        F plumes;
        {
            F slant=roller.activity;
            // Advected shear modulates local exchange with the deep
            // pool. A delayed rise releases bubbles near the toe even
            // when the surface has already rolled over.
            F trail=sat(.36f+.33f*streak+.33f*slant*roller.shear);
            F front=sat(.28f+.24f*streak+slant*(.49f*roller.line+.36f*roller.advance));
            F pump=sat(.28f+.17f*trail+.41f*front+.23f*base);
            F initial=energy*base;
            F retained=tail*(.62f+1.21f*trail);
            F cap=retained+.13f*initial;
            dispersed=sat(.75f*cap+.013f*skin);
            plumes=sat(cap*(.34f+1.06f*pump)+.18f*skin+.22f*base);
            entrained=sat(cap*(.67f+.72f*front)+.058f*skin+.18f*initial);
        }
        if(any((feed>0.f)&(s.plunge>0.f))){
            // An incoming jet supplies vertical momentum even where
            // the roller has slowed the horizontal flow to Fr < 1.
            // Per transverse metre rho q V = rho g D²/2 gives the
            // equivalent mixed depth D. Preserve the active jet area
            // when the pressure solver retires it into the pool.
            F line=s.filmDischarge*rain.load;
            F force=(2.f/9.81f)*line*s.plunge;
            F reach=sqrtF(hi(0.f,force));
            F volume=reach/(depth+reach);
            F fraction=feed*volume*smooth(.31f,2.4f,s.plunge);
            // The column above the entraining shear sees more air
            // than its surrounding eddies. Under the recirculating
            // surface retain a separate veil of advected small bubbles.
            F bend=roller.activity*(.54f*roller.shear+.33f*roller.line);
            F upwell=sat(.49f+.61f*broad+.36f*roll+.29f*curl+.24f*bend);
            F froth=sat(fraction*(.63f+.91f*upwell));
            plumes=plumes+(1.f-plumes)*froth;
            entrained=entrained+(1.f-entrained)*fraction;
            dispersed=dispersed+(1.f-dispersed)*fraction*upwell;
        }
        F flume=waterway.gauge;
        loss=mix(loss,plumes,flume);
        pressure=mix(pressure,sat(plumes+.21f*base+.18f*skin),flume);
    }
    F wake=0;
    if(frame.riverImage)wake=frame.riverImage->stirred(d*(hit.t*1.e6f),hit.t*1.e6f);
    if(washed){loss=loss*(1.f-.5f*built.lee);}
    loss=sat(loss+(.491f+.571f*sat(.531f+curl-roll))*wake);
    // The injected tracer is conservative along each finite-volume
    // path. It reaches the free surface as folded films. The film is
    // transported in an anisotropic strip along the diverted current.
    F tracer=smooth(.0021f,.207f,s.aeration);
    F wakeEdge=sat((.14f+1.67f*s.aeration)*wake);
    F boiling=smooth(.081f,.841f,loss);
    F eddy=sat(.454f+.479f*broad+.459f*roll+.287f*curl+.341f*crest);
    F suspension=sat((.14f+sediment*.536f)*(1.f-.54f*depth)+.191f*loss);
    // More suspended mineral mass and lower bed visibility accompany
    // an active rain-fed pulse. Material swirls ride the same velocity.
    F trace=sat(suspension*(.283f+.741f*eddy)+rain.turbid*(.55f+.38f*eddy));
    F bottom=(.114f+.091f*terminator+.73f*visibility*direct);
    V bed(0);
    F opacity=tracer*sat(.157f+.47f*eddy+.22f*roll);
    if(!all(waterway.share>.99999994f)){
        bed=littoral::under(frame,d,n,wave,s.normal,k,depth,angle,pixel,direct,visibility,
                    terminator,hit.dp,incident?incident->field.bottom:littoral::monoWater(bottom),grain,incident?&incident->field:nullptr);
        V lagoon=mix(V(.039f,.294f,.331f),V(.152f,.344f,.252f),sediment);
        // Turbid runoff is stained by exposed iron and dry mineral fines.
        // The full integrated rain-fed channel remains visible upstream.
        V ochre=mix(V(.146f,.211f,.203f),V(.462f,.319f,.186f),sat(.281f+.34f*sediment+.28f*pressure+.164f*grain));
        lagoon=mix(lagoon,ochre,dry*(1.f-.61f*boiling));
        lagoon=mix(lagoon,V(.536f,.367f,.219f),trace*sat(.38f+.57f*dry+.39f*rain.turbid));
        lagoon=lagoon*(.87f-.203f*eddy+.144f*boiling);
        lagoon=mix(lagoon,V(.347f,.662f,.725f),opacity);
        F energy=(.145f+.196f*terminator+.772f*direct*visibility)*(1.f+.178f*crest-.071f*cobble);
        V stain=incident?incident->field.white*(1.f+.178f*crest-.071f*cobble):littoral::monoWater(energy);
        bed=mix(bed,lagoon*stain,sat(.28f+.65f*smooth(.04f,1.94f,depth)+.5f*rain.turbid));
    }
    if(any(waterway.share>0.f)){
        V trapped=V(.347f,.662f,.725f)*incident->field.white;
        F crestResponse=(1.f-.000013287f*9.272f*9.272f)/(1.f+.231f*sq(shutter*frame.layers[12].scale));
        F waveResponse=gain*gainBlend*crestResponse*smooth(.48816f,.072576f,width);
        V wet=waterway.transfer(*incident,n,dot(k,n),angle,trapped,opacity,frame,hit.dp,
                                  d,wave,flow,speed,sediment,pixel,waveResponse);
        V power=sel(waterway.share>.99999994f,wet,mix(bed*bed,wet,waterway.share));
        bed=sel(waterway.share>0.f,littoral::root(power),bed);
    }
    // Sunlight is directional incident irradiance. The renderer measures
    // reflected radiance in pi-weighted units. The GGX slope density and
    // Fresnel return therefore leave F*G*D/(4*NoV), with pi folded into D.
    // The projected normal density is the convolution of the
    // resolved face with slope noise in both tangent directions.
    // Camera and source apertures add independent angular variances.
    F alpha=.00131f+.024f*sq(.054f+.142f*pressure);
    F variance=alpha+2.f*unresolved;
    F cosine2=.003f+.997f*sq(angle);
    if(carry){
        // Integrate an extended source over the visible slope distribution.
        // This is the effective flat-water cosine squared for the rough
        // GGX response under uniform incident radiance, fitted in the
        // outgoing cosine and the Smith slope width (up to 0.5).
        F s=sqrtF(lo(.25f,variance));
        F atGrazing=s*(.390748f+.080659f*s)-.004226f;
        F linear=.703273f*s-.054442f;
        F curved=1.011946f+s*(4.5688f*s-3.313350f);
        F rough=sat(atGrazing+angle*(linear+angle*(curved+.200909f*angle)));
        cosine2=mix(cosine2,rough,ease(sat(stress/alpha)));
    }
    F c=sqrtF(cosine2);
    F ct=sqrtF(.4375f+.5625f*sq(c));
    F reflection=.5f*(sq((.75f*c-ct)/(.75f*c+ct))+sq((c-.75f*ct)/(c+.75f*ct)));
    F camera=sq(pixel/hi(.01f,hit.t*1.e6f))*(1.f/24.f);
    auto lobe=[&](V axis,auto radius){
        F ci=sat(dot(wave,axis)),co=angle;
        F a2=variance+camera+(.125f*radius*radius);
        V hv=axis-d;
        F q=hi(.000001f,dot(hv,hv));
        F p=dot(wave,hv);
        F sin2=sat((q-sq(p))/q);
        F varianceCone=unresolved+.5f*camera+(.0625f*radius*radius);
        F density=slopeCone::broaden(alpha,varianceCone,sin2);
        // Snell transmission into freshwater at the *facet*, using the
        // stellar half-vector, and separable Smith shadowing and masking.
        F i=sqrtF(.25f*q);
        F j=sqrtF(.4375f+.5625f*sq(i));
        F f=.5f*(sq((.75f*i-j)/(.75f*i+j))+sq((i-.75f*j)/(i+.75f*j)));
        F smith=ci/((ci+sqrtF(a2+(1.f-a2)*sq(ci)))*(co+sqrtF(a2+(1.f-a2)*sq(co))));
        F horizon=smooth(-.04f,.116f,dot(axis,n));
        // The resolved sheet retains its original projected area.
        // A perturbed face tilting away from the sensor occupies only
        // co/face of that support. In particular Smith's cancellation
        // by co must never leave a specular return behind the sheet.
        F visible=lo(1.f,co/hi(.00001f,face));
        F local=density*(f*smith)*(horizon*visible);
        if(carry){
            // Near grazing incidence some unresolved facets are still
            // exposed when the centre of a crest turns away. Use the mean
            // sheet's Smith area there, including the resolved portion of
            // the same stress. Keep the actual tilted lobe and Fresnel.
            F level=sat(dot(axis,ng)),spread=a2+2.f*resolvedStress;
            auto projected=[&](F cosine){
                return sq(cosine)/hi(1.e-7f,spread*(1.f-sq(cosine)));
            };
            F overlap=smooth(2.f,.4f,hi(projected(level),projected(face)));
            // The projected area of a tilted crest can vanish before
            // that of its underlying sheet. Use that sheet only over
            // the front half of the source and camera apertures.
            F openFace=ease(sat(face/hi(1.e-6f,sqrtF(6.f*camera))));
            F openHalf=ease(sat(p/hi(1.e-6f,radius*sqrtF(q))));
            F weight=overlap*ease(sat(stress/alpha));
            weight=weight*(openFace*openHalf);
            if(any(weight>0.f)){
                auto area=[&](F cosine){return cosine+sqrtF(spread+(1.f-spread)*sq(cosine));};
                F masking=level/(area(level)*area(face));
                F integrated=density*(f*masking)*horizon;
                local=sel(weight>0.f,mix(local,integrated,weight),local);
            }
        }
        return local;
    };
    float main=.0055f,red=.0029f;
    if(ephemeris::enabled()){
        const auto& star=ephemeris::sun();
        main=float(star.mainAngle);red=float(star.amberAngle);
    }
    V gleam;
    if(incident){
        gleam=incident->field.primary*lobe(k,main)+incident->field.secondary*lobe(sunlight(),red);
        const V lamps=incident->field.artificial;const F matte=lamps.x+lamps.y+lamps.z;const auto lampLit=(runoff>0.f)&(matte>.00001f)&(hit.t*1.e6f<442.f);
        if(any(lampLit)){      // lamps in the ripples, by the same lobe
            using Lobe=decltype(lobe);metropolis::LampMirror mirror(&lobe,[](const void* o,V way,F wide){return (*static_cast<const Lobe*>(o))(way,wide);},true);
            const metropolis::LampWanted lampsFor_(lampLit,21);const V all=metropolis::lampFront(d*(hit.t*1.e6f),ng,-d,F(.41f));      // the share that gets past boats and walls is known from the matte light
            const F open=smooth(.00001f,.0001f,matte)*lo(F(1),matte/hi(F(1.e-9f),all.x+all.y+all.z));
            gleam=gleam+sel(lampLit,mirror.sum*(open*smooth(442.f,365.f,hit.t*1.e6f)),V(0));
        }
    }else{
        F shine=visibility*lobe(k,main);
        if(frame.dome){
            F over=smooth(.038f,.006f,hit.t)*smooth(84000.f,37000.f,frame.altitude);
            shine=shine*mix(1,.17f+.83f*frame.dome->overhead,over*smooth(0,.009f,dot(k,n)));
        }
        gleam=V(1,.914f,.811f)*shine;
    }
    V whiteLight=incident?incident->field.transfer(wave):littoral::monoWater(.18f+.13f*terminator+.79f*direct*visibility);
    V froth=V(.862f,.929f,.965f)*whiteLight;
    V bubbles=V(.37f,.643f,.751f)*(incident?incident->field.white:littoral::monoWater(.175f+.147f*terminator+.754f*visibility*direct));
    F trails=0,plume=0,subsurface=0;
    V below=bed*bed;
    if(any(s.bank.gravel>0.f)){      // shallow water is clear: the wet stones of the bar below it
        const F clear=s.bank.gravel*littoral::attenuation(3.f*depth/sqrtF(.4375f+.5625f*sq(angle)))*smooth(.9f,.3f,s.riverDepth);
        below=mix(below,bank*bank*.8f,clear);
    }
    if(any(plumeShare>0.f)){
        // The jump energy flux per metre of channel divided by the
        // weight flux has units of metres. A small fraction is retained
        // as a column of bubbles under the advecting free surface.
        // For radius r the projected area per volume is 3/(4r).
        // Integrate that opacity in linear power, then apply the
        // visible foam filaments above the transparent plume.
        trails=sat(.42f+.63f*waterway.stir+.45f*curl+.39f*crest-.23f*roll);
        {
            F breaking=sat(.61f*waterway.stir+.27f+roller.activity*(.32f*roller.shear+.21f*roller.line));
            trails=sat(.53f*breaking+.24f*trails+.13f+.27f*dispersed);
        }
        F rise=lo(1.5f,depth)*entrained*(.00143f+.0096f*sq(trails));
        F path=1.f/sqrtF(.4375f+.5625f*sq(angle));
        plume=1.f-littoral::attenuation((.75f/.0013f)*rise*path);
        if(any(localPlume>0.f)){
            // The roller receives only the remaining incident momentum.
            // Normalize it by the ballistic impulse of the same delivered
            // column. The ratio falls downstream and toward the banks.
            F impulse=9.81f*s.filmTransit;
            F remaining=sat(s.plunge*s.filmDischarge/hi(1.e-9f,impulse));
            subsurface=localPlume*remaining*smooth(.018f,.145f,depth)*plume;
            // Keep sky, glints and both foam layers above this plume.
            // Surface films subsequently hide their exact covered area.
            V cloud=mix(bubbles,froth,sat(.35f+.42f*trails));
            below=mix(below,cloud*cloud,subsurface);
        }
    }
    V radiance=below+(sky*sky-below)*reflection+gleam;
    V water=littoral::root(radiance);
    const bool retain=submerged::view.active&&submerged::view.current.ready;
    if(retain){
        auto& m=submerged::view.current;
        m.surface=hit.t*1.e6f;
        m.first=water;
        m.pass=m.pass*(1.f-reflection)*(1.f-subsurface);
        m.cover=mask(runoff,waterway.share>.99999994f);
    }
    F shore=smooth(-1.75f,.15f,s.margin);
    F cascade=smooth(.183f,.71f,pressure+.17f*cobble+.104f*roll);
    F impact=smooth(-.04f,.535f,.33f*grade+.45f*crest+.19f*breaking+.31f*roll+.28f*cobble);
    F foam=sat(.034f*shore+.29f*cascade+.54f*impact*(.47f*cascade+.41f*shore+.052f));
    F lip=absF(.39f*roll-.21f*curl+.253f*ripple+.28f*breaking-.16f*grade);
    F lace=smooth(.195f,.023f,lip);
    F white=foam*mix(.58f,.37f+.56f*lace+.18f*breaking,smooth(.74f,.041f,width));
    // Organize the rolling foam into folded fronts transported by the
    // current. Thick aerated water has a cooler diffuse component.
    F front=.428f*broad+.563f*roll-.327f*cobble+.164f*ripple+.263f*curl+.341f*breaking;
    F sheet=smooth(-.21f,.31f,front+.274f*crest);
    F raised=sat(.418f+.691f*breaking+.321f*cobble+.427f*crest);
    F folds=absF(front+.349f*curl+.19f*ripple-.105f*lenses-.063f);
    F crestline=smooth(.178f,.031f,folds);
    F edge=smooth(.193f,.022f,absF(roll+.517f*curl-.71f*ripple+.38f*lenses));
    F cloud=boiling*sat(.042f+.561f*sheet+.563f*raised+.081f*froude+.351f*wake);
    F heads=sat(.041f+.311f*sheet+.278f*raised+.29f*crestline+.24f*edge+.41f*ripple+.393f*curl+.331f*lenses);
    F dissolve=smooth(2.1f,.14f,width);
    // Capillary foam expands around gas pockets and leaves finer lace.
    // The packet motion and the pixel cone both reduce its contrast.
    F skin=smooth(.14f,.011f,width);
    F fineCurl=lenses+.31f*ripple+.093f*roll;
    F packing=smooth(.162f,.031f,absF(fineCurl));
    F film=0;
    if(any((width<.017f)&(loss>.067f))){
        F shear=shutter*(.218f*frame.layers[14].scale);
        F response=smooth(.017f,.0018f,width)/(1.f+.74f*sq(shear));
        V q=hit.dp+across*(.041f*curl+.014f*ripple)+run*(.07f*roll+.016f*crest);
        V local=flow*(.218f/.718f);
        F inner=cell(frame,14,q-local*age,0x531cd314u+epoch.first);
        F outer=cell(frame,14,q-local*older,0x94a2eed1u+epoch.second);
        F thickness=mix(outer,inner,blend)+.14f*curl;
        F wall=smooth(.241f,.009f,absF(thickness)),areaLoss=1.f;
        {
        // The film is sampled at the detector, but a bubble occupies
        // a finite part of the footprint. Its angular response follows
        // the motion of the imaging plane with respect to the current.
        const auto& layer14=frame.layers[14];
        auto foldCoverage=[](F x,float a,float b,F half){
            auto primitive=[&](F p){
                F z=absF(p),t=sat((z-a)/(b-a));
                F w=t-t*t*t*(1.f-.5f*t);
                return signCopy(lo(z,a)+(b-a)*w,p);
            };
            F s=hi(.00008f,half);
            return sat((primitive(x+s)-primitive(x-s))/(s+s));
        };
        // Dissipated power per unit fluid mass from slope, basal stress
        // and wake drag. The wake map carries the same local water contact.
        F friction=.005f+.028f*sat(.5f+.36f*cobble);
        F power=9.81f*speed*grade+(friction+.073f*wake)*sq(speed)*speed/hi(.12f,depth);
        power=power+.18f*sq(s.plunge)*s.plunge/hi(.33f,depth);
        F epsilon=lo(64.f,hi(.02f,power));
        // d scales as epsilon^(-2/5). Let x=epsilon^(1/8) and approximate
        // x^.2 by (3x+2)/(2x+3). All operations use the same SIMD schedule.
        F u=sqrtF(sqrtF(sqrtF(epsilon)));
        F breakup=.00420f*(2.f*u+3.f)/((3.f*u+2.f)*(u*u*u));
        V cameraMotion=V(frame.shutter);
        V flowTravel=(flow*.218f-cameraMotion-d*(dot(ng,cameraMotion)/hi(.116f,face)))*(1.f/56.f);
        F motionSq=dot(flowTravel,flowTravel);
        F raySq=sq(pixel)+sq(width);
        F projected=(raySq+motionSq)*sq(layer14.scale);
        F parcel=sq(blend)+sq(1.f-blend);
        F half=.33222f*sqrtF(hi(0.f,parcel*projected));
        // A characteristic chord is a fraction of the limiting
        // breakup diameter. Retain the cloudy mean at all distances.
        F chord=0.64f*breakup;
        areaLoss=1.f/sqrtF(1.f+(raySq+motionSq)*(.25f/sq(chord)));
        wall=foldCoverage(thickness,.009f,.241f,half);
        }
        F variance=4.f*blend*(1.f-blend)*absF(inner-outer);
        F porous=sat(.361f+.473f*fineCurl+.592f*variance+.47f*ripple);
        F bubbles=(wall-.314f)*porous+.159f*thickness;
        film=(bubbles*response*smooth(.067f,.48f,loss))*areaLoss;
    }
    heads=sat(heads+skin*(.149f*(packing-.286f)+.327f*film));
    F spume=cloud*mix(.381f,heads,dissolve);
    water=mix(water,bubbles,boiling*(.096f+.177f*eddy));
    froth=froth*(.953f+.047f*raised+.039f*smooth(.34f,.78f,crestline)+.141f*film);
    F aerated=sat(white*.546f+spume*.791f+wake*(.24f+.29f*raised));
    F air=sat(.23f*spray+.9f*plunge);
    F cloudlet=sat(.641f+.521f*crest+.32f*roll+.36f*curl+.313f*ripple);
    F boilingHead=sat(.207f+.813f*cloudlet+.33f*breaking);
    aerated=mix(aerated,boilingHead,air);
    water=mix(water,bubbles,sat(air*.341f));
    if(retain){
        auto& m=submerged::view.current;
        m.second=water;
        m.screen=(1.f-sat(air*.341f))*(1.f-boiling*(.096f+.177f*eddy));
    }
    V lifted=incident?incident->spray(d,wave):littoral::monoWater(terminator);
    froth=froth+V(.147f,.157f,.174f)*(lifted*air*(.42f+.57f*cloudlet));
    F volume=mix(white,aerated,smooth(.043f,.31f,loss));
    F filmEnergy=sat(.986f*tracer+.743f*wakeEdge+.62f*boiling+.16f*sq(cascade));
    F extent=smooth(.79f,.091f,width)*filmEnergy;
    F curlLine=.36f*curl+.87f*roll+.29f*crest-.31f*ripple;
    F vein=0;
    if(any(extent>0.f)){
        V drag=across*(.167f*roll+.071f*curl+.11f*crest);
        V r=run*(.071f+.016f*speed);
        // Long, narrow patches stretch around hydraulic jumps. Sample
        // their two edges along a local streamline in material space.
        auto band=[&](V at,uint32_t salt){
            return .5f*(cell(frame,12,at-r+drag,salt)+cell(frame,12,at+r+drag,salt));
        };
        F over=mix(band(b,0x68d27a49u+epoch.second),band(a,0x13d1a96bu+epoch.first),blend);
        F low=over+.344f*ripple+.274f*lenses+.102f*curl;
        F outline=absF(low+.31f*absF(curlLine)-.107f);
        F crest=smooth(.011f,.25f,low+.107f*curlLine);
        vein=sat(smooth(.149f,.019f,outline)*.89f+.373f*crest+.19f*edge-.27f*low)*smooth(0.f,.089f,extent);
    }
    F fold=smooth(-.3f,.21f,curlLine+.211f*crossSlope-.071f*roll);
    F viscous=volume*(.676f+.316f*fold)+.731f*tracer*(.38f+.62f*fold);
    F fines=tracer*(.151f+.66f*vein+.275f*fold);
    F flecks=(.479f*vein+.371f*fold+.093f)*(.23f+.78f*volume)+.36f*volume;
    F resolved=sat(.69f*flecks+.45f*fines+.103f*edge+.158f*film);
    volume=mix(sat(viscous),resolved,extent);
    {
        // Air enters at stones, steps and the foot of a fall. A plain
        // steep reach only streaks, and calm water lets the foam go.
        F steep=smooth(.22f,.90f,loss);
        F lee=0;
        for(int k=10;k<=11;++k){
            const float w=frame.layers[k].wavelengthMeters;
            F seen=smooth(1.1f*w,.2f*w,width);
            F t=.17f;
            if(any(seen>0.f))t=mix(t,whitewater::trail([&](V x){return cell(frame,k,x,0x1af37043u);},hit.dp,run,.42f*w),seen);
            lee=hi(lee,t);
        }
        F amount=lo(.46f,steep*(.03f+.44f*lee)+.40f*smooth(.10f,.70f,wake));
        // The spherical chart in hit.dp omits elevation. For steep
        // attached foam, restore its physical height above sea level
        // and carry both histories down the corresponding wet tangent.
        // Rotate the speed limit with the flow, keeping the same speed.
        auto chute=(vertical>1.f)&(s.riverDepth>0.f)&(s.lake<.00001f)
                 &(s.jet<.00001f)&(s.filmDischarge<.00001f)&(s.trunk<.00001f);
        V highA=a,highB=b;
        F incline=0.f,variance=1.f;
        bool overlap=false;
        if(any(chute)){
            V tangent=along-n*vertical;
            V drift=tangent*sqrtF(dot(flow,flow)/hi(1.f,dot(tangent,tangent)));
            F height=s.raw-frame.low;
            V surface=hit.dp+n*height;
            highA=surface-drift*(age*(1.f/.718f));
            highB=surface-drift*(older*(1.f/.718f));
            // Blend independent samples at a changing grade. Moving
            // the coordinates between charts would compress kilometres
            // of noise into a few pixels where the water turns.
            incline=mask(smooth(1.f,2.f,vertical)*smooth(0.f,.1f,s.riverDepth),chute);
            auto full=incline>.9999999f;
            a=sel(full,highA,a);
            b=sel(full,highB,b);
            overlap=any((incline>0.f)&(~full));
            if(overlap){
                incline=mask(incline,~full);
                F separate=smooth(0.f,frame.layers[11].wavelengthMeters,absF(height));
                variance=1.f/sqrtF(1.f-2.f*incline*(1.f-incline)*separate);
            }
        }
        // Two flow histories overlap. Restore the variance their mix loses.
        F keep=2.7027f/sqrtF(sq(blend)+sq(1.f-blend));
        auto read=[&](int band,V offset){
            const uint32_t salt=0x5a17c3e1u+uint32_t(band)*0x3c6ef372u;
            auto sample=[&](V first,V second){
                return mix(cell(frame,band,second+offset,salt+0x583def23u+epoch.second),
                           cell(frame,band,first+offset,salt+epoch.first),blend)*keep;
            };
            F value=sample(a,b);
            if(overlap)value=mix(value,sample(highA,highB),incline)*variance;
            return value;
        };
        // Attached water on a steep bed can aerate before it detaches.
        // Use the measured flow rather than projecting the texture onto
        // a plane through the viewer. Keep the existing advected foam
        // distribution, with no second layer above the ballistic jet.
        F resident=nappe::skimming(vertical,speed,depth)*(1.f-curtain);
        resident=mask(resident,(s.riverDepth>0.f)&(s.lake<.00001f));
        // The foot of a fall boils up in heads with dark water between them,
        // as wide as they are long, and loses them within a few metres.
        if(any(plunge>.02f)){
            F boil=0;
            for(int k=9;k<=10;++k){
                const float w=frame.layers[k].wavelengthMeters;
                F seen=smooth(.95f*w,.22f*w,width);
                if(any(seen>0.f))boil=boil+(.70f*seen)*read(k,V(0.f));
            }
            F foot=sat(1.25f*plunge-.12f+.16f*boil*smooth(.02f,.30f,plunge));
            amount=amount+(.56f-amount)*foot*sat(.80f+.30f*boil);
        }
        // The same air may also feed the plunge roller. Only the added
        // part renews the surface. Otherwise leave its aging untouched.
        // Bring the entrained air up on the advected face of each
        // pressure head. Only the uncovered part can acquire new foam.
        F upwelling=sat(.5f+roller.activity*(roller.advance+.5f*(roller.line-roller.edge)));
        amount=amount+(1.f-amount)*poolTurn*upwelling;
        F fresh=hi(0.f,resident-amount);
        amount=hi(resident,amount);
        F age=7.f*(1.f-sat(1.25f*plunge+.5f*wake))*sat(1.3f-lee);
        age=age*(1.f-fresh/hi(.00001f,amount));
        V lit=k-n*dot(k,n);
        lit=lit*(1.f/sqrtF(hi(.0004f,dot(lit,lit))));
        auto seen=whitewater::foam(read,[&](int band){return frame.layers[band].wavelengthMeters;},amount,age,run*(1.f-.80f*smooth(.05f,.55f,plunge)),lit,width);
        // Old foam is a thin net: the water shows through it.
        volume=sqrtF(seen.cover*(.90f-.34f*smooth(.6f,7.f,age)));
        froth=froth*(seen.shade*(.80f+.20f*seen.cover));
    }
    froth=froth*(.822f+.123f*fold+.132f*vein+.087f*raised);
    water=littoral::root(mix(water*water,froth*froth,sq(volume)));
    // Air driven in at a wall drifts off as torn rags. They ride on the current beside the wall and live for seconds: the river's own patches renew themselves too fast for that.
    // Two copies of the pattern take turns, each starts anew while it is not seen.
    if(washed&&any(built.foam>.004f)){
        constexpr double turn=3.4;const double t0=frame.riverTime/turn,t1=t0+.5;const float a0=float(t0-std::floor(t0)),a1=float(t1-std::floor(t1)),w0=1.f-std::abs(2.f*a0-1.f);
        const F share=built.foam*(.45f+.55f*built.foam);
        const auto rags=[&](float age,double number,uint32_t salt){
            salt+=uint32_t(int64_t(std::floor(number)))*0x9e3779b9u;const V q=hit.dp-built.flow*F((age-.5f)*float(turn));
            const F beads=cell(frame,14,q,salt+0x2f0b4c47u)*base14*smooth(.0055f,.003f,width);const F patch=.80f*cell(frame,11,q,salt)*r11+.52f*cell(frame,12,q,salt+0x6d2b79f5u)*r12+.30f*cell(frame,10,q,salt+0x1b873593u)*r10,medium=cell(frame,13,q,salt+0x4cf5ad43u)*base13;const F grain_=patch+.34f*medium+.30f*beads;      // single bubbles only where a pixel is smaller than they are
            const F body=sat(.38f+.85f*grain_);const F broad=smooth(.24f,.02f,absF(patch)),fine=smooth(.22f,.02f,absF(medium+.35f*patch));      // close by a net of strands with gaps, else their mean
            return body*body*(3.f-2.f*body)*mix(F(.62f),.10f+1.05f*broad+.42f*fine,smooth(.035f,.010f,width));};      // no bar on the noise: a share of the surface, thicker here, thinner there
        const F cover_=share*(rags(a0,t0,0x51a3c9e7u)*w0+rags(a1,t1,0xb5297a4du)*(1.f-w0));
        water=littoral::root(mix(water*water,froth*froth,smooth(.004f,.14f,built.foam)*(.90f*cover_)));
    }
    if(retain)submerged::view.current.foam=1.f-sq(volume);
    if(any(waterway.gauge>0.f)){
        F emergence=waterway.gauge*smooth(.018f,.145f,depth);
        V white;
        F amount;
        {
            F locality=smooth(3.9f,.42f,width);
            F slip=roller.activity*(.42f*roller.edge+.48f*roller.line-.29f);
            F fog=sat(.38f+.25f*trails+.32f*heads*locality+.39f*slip+.24f*dispersed);
            F gust=sat(.35f+.42f*trails+.34f*roller.activity*roller.advance);
            white=mix(bubbles,froth,gust);
            amount=emergence*plume*fog;
        }
        water=sel(emergence>0.f,littoral::root(mix(water*water,white*white,amount)),water);
        if(retain){
            auto& m=submerged::view.current;
            m.foam=m.foam*(1.f-mask(amount,emergence>0.f));
        }
    }
    F haze=dry*(1.f-waterway.share)*smooth(240.f,3110.f,hit.t*1.e6f);
    if(retain)submerged::view.current.third=water;
    water=mix(water,mix(water,bar,.491f),haze);
    water=water+V(.172f,.208f,.260f)*(lifted*coat.spray);
    V transition=mix(water,freeJet,curtain);
    auto crossing=(poolTurn>0.f)&(curtain>0.f)&(curtain<.999999f);
    if(any(crossing))
        transition=sel(crossing,littoral::root(mix(water*water,freeJet*freeJet,curtain)),transition);
    water=sel(curtain>.999999f,freeJet,transition);
    if(retain){
        auto& m=submerged::view.current;
        m.fourth=water;
        m.veil=(1.f-.491f*haze)*sel(curtain>.999999f,F(0),1.f-curtain);
    }
    return finish(water);
}
#else
;
#endif
}
