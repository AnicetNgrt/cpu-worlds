#pragma once
#include "parts.hpp"
// Included after Intersection, inside peri::geo. All displacements and
// optical lengths are in metres. The geometry anchor is the mean sphere.
namespace littoral {
inline F sinus(F x){
    F q=x*(8-16*absF(x));
    return q*(.775f+.225f*absF(q));
}
inline F phase(const Frame& f,int i,V p){
    const auto& m=seaModes[i];
    return frac(dot(p,V(m.axis))*m.frequency+f.sea.crest[i]+.5f)-.5f;
}
inline F froth(const Frame& f,int i,V p,F footprint){
    Stratum layer=f.layers[i];
    layer.kind=0;
    layer.salt=int32_t(uint32_t(layer.salt)+0xf5179d0bu);
    F weight=smooth(.85f,.18f,footprint*layer.scale);
    if(!any(weight>0))return 0;
    return sample<false>(layer,p,-f.layers[i-1].origin).h*weight;
}
// A translated eye sweeps the ray footprint along the tangent during
// the exposure. Only the component normal to a given crest blurs it.
// This derivative is taken at fixed direction, since the wire shutter
// records the translational motion separately from head steering.
inline V footprintTravel(const Frame& f,V d,V n,F incidence,F lake,float inland=0.f){
    V speed(f.shutter);
    F radial=dot(speed,n);
    V tangent=speed-n*radial;
    V ground=tangent+(d+n*incidence)*(radial/hi(.047f,incidence));
    return ground*sel(lake>0.f,F(inland),F(0.0041f));
}
inline F temporalWeight(F cycles){
    // Positive first lobe of a uniform shutter. Omitted power passes to
    // the statistical slope density, independently in each spectral line.
    F x=lo(1.f,absF(cycles));
    F w=sq(x);
    return (1.f-w)*(1.f+w*(-.64493407f+w*(.1668083f-.023001f*w)));
}
// A derivative of a wave potential and its height have different
// shutter responses. The isotropic covariance of a cubic lattice
// near zero separation has curvature -42/13 per cell squared. Match
// it with a Gaussian and integrate the field and its Hessian along
// the exposure. Parallel slopes have the endpoint attenuation,
// transverse slopes use the average height attenuation.
struct SlopeExposure {
    F across,along;
    SlopeExposure(F travel2,float frequency){
        F x=lo(1.e15f,travel2*((42.f/104.f)*frequency*frequency));
        // Rational moment match to integral_0^1 exp(-x u^2) du.
        // Match through x^2 at the origin and sqrt(pi/(4x)) at infinity.
        across=sqrtF((1.f+.21981420f*x)/(1.f+x*(.88648087f+.27987613f*x)));
        x=lo(x,1.e7f);
        along=1.f/(1.f+x*(1.f+x*(.5f+x*(.16666667f+.04166667f*x))));
    }
    inline V gradient(V g,V direction)const{
        return g*across+direction*(dot(g,direction)*(along-across));
    }
    inline F power()const{return .5f*(sq(across)+sq(along));}
};
// Unit direction of the wind sea in the tangent plane, and how far the
// place has one. Crests stand across it.
struct Heading {V along;F sure;};
inline Heading heading(V n,F east,F north){
    const F c2=sq(n.x)+sq(n.z),inv=1.f/sqrtF(hi(1.e-8f,c2));
    const V way=V((east*n.z-north*n.x*n.y)*inv,north*c2*inv,(-east*n.x-north*n.z*n.y)*inv);
    const F force=len(way);
    return {way*(1.f/hi(1.e-6f,force)),smooth(.02f,.2f,force)*smooth(1.e-6f,.001f,c2)};
}
// Amplitude of a wave train by its course: long crests across the wind.
inline F fanned(V surface,F plane,const Heading& h){
    return mix(F(1.f),sqrtF(1.8f*(.10f+.90f*lo(1.f,sq(dot(surface,h.along))/hi(.05f,plane)))),h.sure);
}
// Share of a ripple's slope the bed is not seen through.
inline F tearing(F deep,float cycles){return 1.f-smooth(5.f,1.5f,deep*cycles);}
// Resolve the short waves that actually fit the oblique pixel. One
// circular filter in surface coordinates erases the entire short-wave
// train at a low viewing angle. The footprint of each spectral line is
// the squared norm of its phase gradient pulled back to the ray plane.
inline float seaWarp(int which){static const float v[2]={[]{const char* q=std::getenv("PERI_SEAWARP");return q&&*q?float(std::atof(q)):0.f;}(),[]{const char* q=std::getenv("PERI_SEAGROUP");return q&&*q?float(std::atof(q)):0.f;}()};return v[which];}
inline float seaCut(int which){static const float v[3]={[]{const char* q=std::getenv("PERI_SEACUT_SHORT");return q&&*q?float(std::atof(q)):1.f;}(),[]{const char* q=std::getenv("PERI_SEACUT_MODE");return q&&*q?float(std::atof(q)):1.f;}(),[]{const char* q=std::getenv("PERI_SEACUT_NOISE");return q&&*q?float(std::atof(q)):1.f;}()};return v[which];}
__attribute__((noinline)) inline void shortCrests(const Frame& f,V d,V n,V p,F pixel,F incidence,
        const Anchorage* wall,F lake,F compression,F chop,V& slope,F& variance,
        F offshore,F east,F north,V& hidden,F& hiddenPower,F deep,int firstBand=0){
    if(!any(pixel<6.84f))return;
    F enable=smooth(.471f,.105f,pixel);
    F sea=mask(smooth(6.84f,1.71f,pixel)*offshore,lake<.0000001f);
    if(!any((enable>0.f)|(sea>0.f)))return;
    F inv=1.f/hi(.023f,incidence);
    V tangent=(d+n*incidence)*inv;
    // The drift is already evaluated at the long-wave material point.
    // The short trains focus at crests and spread in the lee of a wall.
    F wind=mix(.72f,1.18f,smooth(.0f,1.15f,chop));
    wind=mix(wind,F(.629f),smooth(.1f,1.f,lake));
    F shelter=wall?sqrtF(.163f+.837f*wall->action):F(1);
    F energy=enable*wind*shelter*(1.f+.352f*smooth(.0f,.135f,compression));
    V crossing(0),buried(0);F buriedPower(0);
    Heading course=heading(n,east,north);course.sure=course.sure*sea;
    F available(0),recovered(0);
    const auto& phases=f.sea.capillary;
    const auto* table=CapillarySea::bank();
    constexpr float amplitude[CapillarySea::bands]={0,0,0,0,.0211f,.0198f,.0161f,.0143f,.0112f};
    V gust=f.wind?V(f.wind->flow):V(0);
    // Each log-frequency interval of the short gravity spectrum has
    // equal slope energy. A sine contributes 1/2, a plane projected on
    // an isotropic tangent averages 2/3, and variance is per component.
    // Recover this energy from the measured facet lobe. The mean carrier,
    // wave height and the support passed to the hull stay untouched.
    constexpr float step=6.f/(CapillarySea::bands*CapillarySea::rays);
    F rootPower=sqrtF(hi(0.f,variance)*step);
    F gain=rootPower*sea*(.884f+.181f*sat(chop)+.157f*smooth(.0f,.135f,compression));
    // The last swell samples lie half a latitude bin away from
    // the pole. Release the east and north preference continuously.
    F e2=sq(n.x)+sq(n.z),length=sqrtF(hi(0.f,e2));
    constexpr float cap=1.570796327f/atmosphere::swell.h;
    F inverse=sel(length<cap,(2.f-length/cap)/cap,1.f/hi(cap,length));
    V direction=V(east*n.z-north*n.x*n.y,north*e2,-east*n.x-north*n.z*n.y)*inverse;
    gust=gust*(1.f-sea)+direction*sea;
    auto active=sea>0.f;
    const bool local=phases.local&&any(active);
    if(local)p=sel(active,p-V(phases.origin),p);
    bool motion=f.shutter.x!=0.f||f.shutter.y!=0.f||f.shutter.z!=0.f;
    const bool reflected=wall&&any(wall->coupling>.001f);
    // Camera translation has a signed phase on the lake's
    // gravity-capillary spectrum. Integrate relative motion in the
    // wave's rest frame over the same shutter as the long-wave fan.
    const bool inland=any(lake>0.f);
    V sweep=footprintTravel(f,d,n,incidence,lake,1.f/56.f);
    auto& gateBox=phases.filter;
    auto inside=[](V v,Vec w,float r){
        V gap=v-V(w);
        return (absF(gap.x)<r)&(absF(gap.y)<r)&(absF(gap.z)<r);
    };
    bool fit=gateBox.minimum>0.f&&all((pixel>gateBox.minimum)&inside(n,gateBox.up,gateBox.du)
                                    &inside(tangent,gateBox.shear,gateBox.ds));
    for(int band=std::max(firstBand,any(sea>0.f)?0:CapillarySea::added);band<CapillarySea::bands;band++){
        // The narrowest admissible projection has cosine .29. Directions
        // close to vertical contain no appreciable surface slope.
        F gate=smooth(.57f,.25f,pixel*(2.11f*float(1<<band)*.29f/(1<<CapillarySea::added)));
        if(!any(gate>0))break;
        unsigned live=fit?gateBox.active[band]:((1u<<CapillarySea::rays)-1u);
        if(!live)continue;
        F base=amplitude[band]*energy*(1.f-sea)+gain;
        const float bent=seaWarp(0),group=seaWarp(1);const bool warped=bent>0.f||group>0.f;F slowA(0),slowB(0);
        if(warped){const auto* w=CapillarySea::slowBank()+band*CapillarySea::slows;F s[CapillarySea::slows];for(int j=0;j<CapillarySea::slows;j++){F at=phases.slow[band*CapillarySea::slows+j];if(local)at=sel(active,F(phases.slowHere[band*CapillarySea::slows+j]),at);s[j]=sinus(frac(at+dot(V(w[j].v),p)*w[j].cycles+.5f)-.5f);}
            slowA=.7f*(s[0]+s[1]);slowB=.7f*(s[2]+s[3]);base=base*(1.f/std::sqrt(1.f+.49f*group*group));}
        const F torn=tearing(deep,2.95f*float(1<<band)/float(1<<CapillarySea::added));
        #pragma GCC unroll 1
        for(int j=0;j<CapillarySea::rays;j++){
            if(!(live&(1u<<j)))continue;
            int i=band*CapillarySea::rays+j;
            const auto& k=table[i];
            F rate=pixel*k.cycles;
            // Each following frequency in the bank is larger. A
            // contributing plane exceeds .084, so 1.66²*.084 > .231
            // excludes even the least foreshortened footprint.
            if(!any(rate<1.66f))break;
            V axis(k.v),surface=axis-n*dot(axis,n);
            F plane=dot(surface,surface);
            F spread=sq(rate)*(plane+sq(dot(axis,tangent)))*seaCut(0);
            // The sun turns the few planes of the longest waves into a weave well before two pixels a wave: these go between seven and three.
            const bool broad=band<CapillarySea::added-2;const float gone=broad?.11f:.231f;
            if(!any((plane>.084f)&(spread<gone)&(gate>0.f)))continue;
            F transfer=gate*smooth(gone,broad?.02f:.04f,spread)*smooth(.084f,.317f,plane);
            F travel=k.exposure;
            if(motion||inland){
                F cycles=dot(surface,sweep)*k.cycles;
                if(inland)cycles=sel(lake>0.f,cycles-float(k.rate*(1./56.)),cycles);
                if(!any((absF(cycles)<1.f)&(transfer>0.f)))continue;
                F response=temporalWeight(cycles);
                travel=travel*response;
                if(inland)travel=sel(lake>0.f,response,travel);
            }
            F alignment=dot(surface,gust);
            F strength=base*mix(1.f+.274f*alignment,fanned(surface,plane,course),course.sure);
            F phase=phases.start[i];
            if(local)phase=sel(active,F(phases.translated[i]),phase);
            F amount=strength*transfer*travel;
            if(warped){static constexpr float C[7]={1.f,-.7374f,.0875f,.6083f,-.9847f,.8439f,-.2600f},S[7]={0.f,.6755f,-.9962f,.7937f,-.1744f,-.5365f,.9656f};
                phase=phase+bent*(slowA*C[j]+slowB*S[j]);amount=amount*hi(0.f,1.f+group*(slowB*C[j]-slowA*S[j]));}
            F cycle=frac(phase+dot(axis,p)*k.cycles+.5f)-.5f;
            F sine=sinus(cycle);
            crossing=crossing-surface*(amount*sine);
            F term=.5f*sq(amount)*plane;
            buried=buried-surface*(amount*sine*torn);buriedPower=buriedPower+term*sq(torn);
            available=available+term;
            // For a rigid waterline, the reflected plane has the same
            // phase there and the opposite derivative across the normal.
            if(reflected&&band<3+CapillarySea::added){
                F dotN=dot(wall->out,surface);
                V back=surface-wall->out*(2*dotN);
                F area=sq(rate)*(plane+sq(dot(back,tangent)))*seaCut(0);
                F contact=wall->coupling*smooth(4.7f,.06f,wall->range);
                F outgoing=frac(cycle+.5f-wall->range*(2*k.cycles)*dotN)-.5f;
                F a=amount*contact*smooth(.234f,.021f,area);
                crossing=crossing-back*(a*sinus(outgoing));
            }
        }
        recovered=recovered+available;available=0;
    }
    // Preserve the total expected slope power. At distances that cannot
    // resolve this train, all of its energy remains in the lobe.
    F budget=hi(.00008f,.76f*variance);
    F reserve=budget/(recovered+budget);
    // A component only consumes half the isotropic horizontal moment.
    // Keep at least one fifth of the lobe for sub-centimetre facets.
    F charge=mix(1.f,.5f,sea);
    F limit=hi(0.f,lo(.8f*variance,variance-.000118f));
    F support=lo(1.f,limit/hi(.0000001f,charge*recovered));
    reserve=reserve*(1.f-sea)+support*sea;
    slope=slope+crossing*sqrtF(reserve);
    hidden=hidden+buried*sqrtF(reserve);hiddenPower=hiddenPower+buriedPower*reserve;
    variance=hi(.000118f,variance-(charge*recovered)*reserve);
}
#include "crest-transfer.hpp"
#include "coast-train.hpp"
// How far the eye's line is led to the raised swell itself; the rest of the way only the looks are moved.
inline F swellMet(F incidence,F footprint){return smooth(.038f,.143f,incidence)*smooth(9.f,2.1f,footprint);}
struct Offshore {
    V gradient,drift;
    F height,tilt,previous,foam=0,energy=1,age=0,share=0,surge=0,surging=0;V toward=V(0);
    F resolvedSwell=0; // trace of resolved open-water slope covariance divided by two
};
// At grazing angles a pixel may integrate over several crest periods.
// Filter along the actual projected crossing direction, with a finite
// vertical cutoff for the nearly tangential component of the ray.
template<bool Bounded,bool displacement=false,bool vertex=false> Offshore swellOpen(const Frame& f,V d,V n,V p,F pixel,F incidence,F delta,const Anchorage* boundary,
        const SeaParcel::Wind* state=nullptr,const F* keep=nullptr)
#ifdef PART_WATER
{
    // Localized quay and hull boundaries only change exposure and
    // the image source where their support reaches this packet.
    if constexpr(Bounded){
        const auto& w=*boundary;
        if(!any((w.coupling>0.f)|(absF(w.action-1.f)>0.f)|((absF(w.first.x)+absF(w.first.y)+absF(w.first.z))>0.f)))
            return swellOpen<false,displacement>(f,d,n,p,pixel,incidence,delta,nullptr,state,keep);
    }
    const auto& weather=f.sea.weather;
    F raw(0),tilt(0),previous(0);
    V gradient(0),drift(0);
    F carried=0;
    F coast=smooth(-.62f,-6.2f,delta);
    // The projected area on the mean surface controls the transition
    // to the unresolved spectrum. A telephoto ray still sees its crest.
    F blur=pixel/sqrtF(hi(.019f,incidence));
    // Out on the open sea long swell shows as lines from kilometres away; which waves a pixel still resolves is decided for each below.
    const F reach_=mix(F(1.f),F(.25f),smooth(-12.f,-26.f,delta));F fade=coast*smooth(9.f,2.85f,blur*reach_);if(keep)fade=fade**keep;
    if(!weather.active||!any(fade>0))return {gradient,drift,raw,tilt,previous};
    V t=(d+n*incidence)*(1.f/hi(.023f,incidence));
    // A finite group crosses a family of neighbouring ray paths.
    // Refract the carrier phases with a zero-mean potential, keeping
    // the local wave vector as the exact derivative of that phase.
    struct Patch {F phase;V grad;};
    using Refraction=swellfield::Refraction;
    static_assert(!vertex||(!Bounded&&!displacement));
    auto scatter=[&](int j) __attribute__((noinline)) {
        auto [k,seed,gain]=Refraction::patches[j];
        Stratum field=f.layers[k];
        // Two packet lengths per chart cell. Both the integer corner
        // and the fractional offset must be doubled, so advancing to a
        // new origin leaves the same continuous material address.
        field.salt=int32_t(uint32_t(field.salt)*2u+seed);
        field.phaseX*=2.f;field.phaseY*=2.f;field.phaseZ*=2.f;
        auto a=sample<!vertex,true>(field,p*2.f,-2.f*f.layers[k-1].origin);
        V derivative=V(field.axisU)*a.du+V(field.axisV)*a.dv+V(field.axisW)*a.dw;
        return Patch{a.h*gain,derivative*(2.f*gain)};
    };
    // Pressure and wind-sea bands have separate refractive scales.
    // The local gradient also steers their reflected image and sets
    // the convergence that entrains air.
    SeaParcel::Line localLines[12];
    SeaParcel::Wind fresh;
    if(!state){
        fresh=swellfield::sample(n,f.sea.epoch);
        state=&fresh;
    }
    const auto* lines=SeaParcel::current<displacement>(f,n,*state,localLines);
    Patch a0=scatter(0),b0=scatter(1),a1=scatter(2),b1=scatter(3);
    const auto& u=Refraction::u;
    const auto& v=Refraction::v;
    auto contribute=[&](int i) __attribute__((always_inline)) {
        const auto& m=swellfield::modes[i];
        const auto& local=weather.waves[i];
        const auto& q=lines[i];
        V a(m.axis);
        const auto& g=i<6?a0:a1;
        const auto& h0=i<6?b0:b1;
        F shift=g.phase*u[i%6]+h0.phase*v[i%6];
        V vector=a*m.frequency+g.grad*u[i%6]+h0.grad*v[i%6];
        // Filter by this refracted wave vector, including the component
        // transverse to the projected lens, in both propagation directions.
        F rate=dot(vector,vector);
        F span=sq(pixel)*(rate+sq(dot(t,vector)));
        F amount=vertex?F(1):smooth(.179f,.0047f,span);
        F x=frac(dot(a,p)*m.frequency+local.phase+shift+.5f)-.5f;
        F s=sinus(x),c=sinus(.25f-absF(x));
        F h=amount*(q.c*c+q.s*s),move=amount*(q.c*s-q.s*c);
        // Action follows the surveyed upwave opening. The phase at the
        // image point is equal to the incident phase on a solid boundary.
        // Its normal derivative reverses sign, giving a standing wave on
        // a seawall and a curved return around a support.
        F past=q.oldC*c+q.oldS*s;
        // A phase mode contributes half its squared amplitude to slope
        // power. Use its actual refracted tangent vector after the detector.
        F transmitted=0;
        if constexpr(!displacement&&!vertex)
            transmitted=sq(amount)*hi(0.f,rate-sq(dot(vector,n)));
        if constexpr(Bounded){
            const auto& wall=*boundary;
            F energy=hi(0.f,wall.action+.83f*dot(wall.first,a));
            F exposure=sqrtF(.064f+.936f*lo(1.46f,energy));
            h=h*exposure;move=move*exposure;past=past*exposure;
            if constexpr(!displacement&&!vertex)transmitted=transmitted*sq(exposure);
            if(any(wall.coupling>0)){
                F normal=dot(vector,wall.out);
                F footprint=sq(pixel)*(rate+sq(dot(t,vector-wall.out*(2.f*normal))));
                F rho=wall.coupling*exposure*smooth(.179f,.0047f,footprint);
                F travel=frac(x-2.f*wall.range*normal+.5f)-.5f;
                F a1=sinus(travel),b1=sinus(.25f-absF(travel));
                F image=rho*(q.c*b1+q.s*a1);
                F surge=rho*(q.c*a1-q.s*b1);
                V grad=vector-wall.out*(2.f*normal);
                V reflected=a-wall.out*(2.f*dot(wall.out,a));
                if constexpr(!displacement&&!vertex){
                    // The return shares its incident phase. A wall can
                    // cancel a normal slope or reinforce a tangent one.
                    F h0=dot(vector,n),h1=dot(grad,n);
                    F same=lo(1.f,hi(-1.f,s*a1+c*b1));
                    F overlap=dot(vector,grad)-h0*h1;
                    F reflectedPower=sq(rho)*hi(0.f,dot(grad,grad)-sq(h1));
                    transmitted=hi(0.f,transmitted+reflectedPower+
                                   2.f*amount*exposure*rho*overlap*same);
                }
                raw=raw+image;
                drift=drift+reflected*surge;
                gradient=gradient-grad*(6.283185307f*surge);
                F projected=6.283185307f*dot(grad,reflected-n*dot(reflected,n));
                tilt=tilt+projected*image;
                previous=previous+projected*rho*(q.oldC*b1+q.oldS*a1);
            }
        }
        if constexpr(!displacement&&!vertex)
            carried=carried+transmitted*(sq(q.c)+sq(q.s));
        raw=raw+h;
        gradient=gradient-vector*(6.283185307f*move);
        drift=drift+a*move;
        // The Jacobian of the displaced parcel follows the local
        // wave vector, including refraction. Its material convergence
        // drives the breaker and the residue of the earlier crest.
        F projected=6.283185307f*dot(vector,a-n*dot(a,n));
        tilt=tilt+projected*h;
        previous=previous+projected*amount*past;
    };
    // Specialize the twelve fixed axes only for the open material.
    // Contacts and reflected images use the compact loop. Every path
    // accumulates the same modes in the same order.
    if constexpr(!Bounded&&!displacement&&!vertex){
        #pragma GCC unroll 12
        for(int i=0;i<12;i++)contribute(i);
    }else{
        #pragma GCC unroll 3
        for(int i=0;i<12;i++)contribute(i);
    }
    F limit=1.f/sqrtF(1+sq(raw*.896f));
    gradient=gradient-n*dot(n,gradient);
    if constexpr(displacement)return {gradient*(fade*cube(limit)),V(0),raw*limit*fade,0,0};
    drift=drift-n*dot(n,drift);
    if constexpr(vertex)return {V(0),drift*fade,raw*limit*fade,0,0};
    Offshore out{gradient*(fade*cube(limit)),drift*fade,raw*limit*fade,tilt*fade,previous*fade};
    // Cycles to radians, half for phase averaging, half per tangent.
    out.resolvedSwell=carried*sq(fade*cube(limit))*(.25f*6.283185307f*6.283185307f);
    return out;
}
#else
;
#endif
template<bool Bounded,bool displacement=false,bool vertex=false> inline Offshore swellFree(const Frame& f,V d,V n,V p,F pixel,F incidence,F delta,const Anchorage* boundary,
        const SeaParcel::Wind* state=nullptr){
    // A packet below the coastal support has unit energy and zero
    // coastal share. Go straight to its open-water displacement.
    if(!CoastWave::supported(delta)||!coastal::on())return swellOpen<Bounded,displacement,vertex>(f,d,n,p,pixel,incidence,delta,boundary,state);
    // The optical pass supplies the station. A geometry-only caller
    // still shares one sample between open swell and the breaking front.
    SeaParcel::Wind station;
    if(!state&&f.sea.weather.active){
        station=swellfield::sample(n,f.sea.epoch);
        state=&station;
    }
    const CoastWave c=coastWave<!displacement&&!vertex>(f,d,n,p,pixel,incidence,delta,F(0),state);
    if(!any(c.share>0.f)){auto o=swellOpen<Bounded,displacement,vertex>(f,d,n,p,pixel,incidence,delta,boundary,state);o.energy=c.energy;return o;}
    const F keep=sqrtF(hi(0.f,1.f-c.share));Offshore o=swellOpen<Bounded,displacement,vertex>(f,d,n,p,pixel,incidence,delta,boundary,state,&keep);
    F w=sqrtF(c.share);if constexpr(Bounded)w=w*sqrtF(.064f+.936f*lo(1.46f,hi(0.f,boundary->action)));
    o.height=o.height+w*c.height;o.gradient=o.gradient+c.slope*w;o.drift=o.drift+c.drift*w;o.tilt=o.tilt+w*c.tilt;o.previous=o.previous+w*c.previous;o.foam=c.foam*c.share;o.age=c.age;o.share=c.share;o.toward=c.toward;o.energy=c.energy;o.surge=c.run*c.share;o.surging=c.running*c.share;return o;
}
template<bool Bounded,bool displacement=false,bool vertex=false> inline Offshore swellTrain(const Frame& f,V d,V n,V p,F pixel,F incidence,F delta,const Anchorage* boundary,
        const SeaParcel::Wind* state=nullptr){
    auto o=swellFree<Bounded,displacement,vertex>(f,d,n,p,pixel,incidence,delta,boundary,state);if(!isles::on())return o;
    const F still=isles::calm(f.crust.xyz,p);if(!any(still>0.f))return o;      // behind a reef ring
    const F k=1.f-.88f*still;o.height=o.height*k;o.gradient=o.gradient*k;o.drift=o.drift*k;o.tilt=o.tilt*k;o.previous=o.previous*k;o.foam=o.foam*k*k;o.resolvedSwell=o.resolvedSwell*sq(k);o.energy=o.energy*k;o.surge=o.surge*k;o.surging=o.surging*k;return o;
}
inline Offshore oceanTrain(const Frame& f,V d,V n,V p,F pixel,F incidence,F delta,const Anchorage* boundary=nullptr,
        const SeaParcel::Wind* state=nullptr){
    if(boundary)return swellTrain<true>(f,d,n,p,pixel,incidence,delta,boundary,state);
    return swellTrain<false>(f,d,n,p,pixel,incidence,delta,nullptr,state);
}
IN_WATER Offshore lakeTrain(const Frame& f,V d,V n,V p,F pixel,F incidence,F delta,
                          F active,limnology::Response* station)
#ifdef PART_WATER
{
    const auto& lake=f.sea.weather.inland;
    F raw(0),tilt(0),previous(0);
    V gradient(0),drift(0);
    if(!f.sea.weather.active||!lake.bands||!any(active>0.f))return {gradient,drift,raw,tilt,previous};
    limnology::Response response;
    limnology::Forcing field;
    field.read(response,n,active,lake.epoch);
    V t=(d+n*incidence)*(1.f/hi(.023f,incidence));
    const auto& nodes=limnology::nodes();
    const auto& bands=lake.bands->get();
    F depth=hi(0,-delta);
    // Depth-induced breaking truncates high steepness in the shallows.
    F rework=depth/(sqrtF(sq(depth)+sq(response.height*1.41f)+.001f));
    // The carrier is only the centre of a dispersive wave train.
    // The same projected transfer matrix determines both the explicit
    // envelope and the unresolved slope energy. This is a detector
    // response and never a distance threshold.
    static_assert(packets::Fan::N==128 && packets::Fan::M==31);
    constexpr float node=.7191039123297913f,share=.1909331350670091f;
    constexpr float moment=.1974670337206992f;
    F square=sq(pixel*(1.f/6.28318530718f));
    // Optical samples can average a crossing. Contact height, hulls
    // and the intersection solve always use an instantaneous station.
    const bool moving=station&&(f.shutter.x!=0.f||f.shutter.y!=0.f||f.shutter.z!=0.f);
    V travel=footprintTravel(f,d,n,incidence,active,1.f/56.f)*(1.f/6.28318530718f);
    V bent_=p;
    if(waveBend()){
        // Gusts and currents shift the water by some decimetres, here more, there less. A long wave does not notice; the crest of a short one is bent and broken up.
        const V side_=norm(cross(n,V(.36f,.48f,.80f))),over_=cross(n,side_);
        bent_=p+side_*(.60f*froth(f,10,p,F(0.f))+.16f*froth(f,11,p,F(0.f)))+over_*(.60f*froth(f,10,p+over_*37.f,F(0.f))+.16f*froth(f,11,p+over_*37.f,F(0.f)));
    }
    for(int i=0;i<limnology::samples;++i){
        F forward=field.positive[i],reverse=field.negative[i];
        if(!any((forward+reverse)>0.f))continue;
        const auto& m=nodes[i];const auto& q=lake.waves[i];
        if(station){const F to=sq(forward),fro=sq(reverse);response.course=response.course+V(m.axis)*(to-fro);response.power=response.power+(to+fro);}
        const auto& pair=bands[i];
        V a(m.axis),b(pair.positive.slope),k=a*m.k;
        F kn=dot(k,n),bn=dot(b,n),kt=dot(k,t),bt=dot(b,t);
        F aa=hi(0.f,dot(k,k)-sq(kn)),bb=hi(0.f,dot(b,b)-sq(bn)),ab=dot(k,b)-kn*bn;
        F xx=aa+sq(kt),yy=bb+sq(bt),xy=ab+kt*bt;
        F wing=xx+sq(F(node))*yy,roll=(2.f*node)*xy;
        F at=smooth(.179f,.0047f,xx*square);
        F loWeight=smooth(.179f,.0047f,(wing-roll)*square);
        F hiWeight=smooth(.179f,.0047f,(wing+roll)*square);
        if(moving){
            // Integrate each spatial node through the same eye travel
            // as the capillary detail. At rest H is unchanged exactly.
            F phase=dot(k,travel),envelope=node*dot(b,travel);
            at=at*temporalWeight(phase);
            loWeight=loWeight*temporalWeight(phase-envelope);
            hiWeight=hiWeight*temporalWeight(phase+envelope);
        }
        F average=(1.f-2.f*share)*at+share*(loWeight+hiWeight);
        F differential=(hiWeight-loWeight)*(.5f/node);
        F offset=(hiWeight-loWeight)*(share*node);
        F slopeWeight=.5f*(loWeight+hiWeight);
        // H=[average, sqrt(moment)*differential; ..., slopeWeight].
        // I-H^2 is positive semidefinite for every nonnegative shutter
        // response up to one. Contract the missing covariance with the
        // actual two tangent wavenumbers before broadening reflection.
        if(station){
            F crossTerm=offset*differential;
            F lost=aa*(1.f-sq(average)-crossTerm)+bb*moment*(1.f-sq(slopeWeight)-crossTerm)
                    -2.f*ab*offset*(average+slopeWeight);
            response.residual=response.residual+hi(0.f,lost)*(.5f*(sq(forward)+sq(reverse)));
        }
        if(!any((at+hiWeight+loWeight)>0.f))continue;
        F x=frac(dot(a,bent_)*m.frequency+q.phase+.5f)-.5f;
        F s=sinus(x),c=sinus(.25f-absF(x));
        F h=0,move=0,dh=0,lag=0;
        auto transfer=[&](const packets::Fan& fan,F amount){
            if(!any(amount>0.f))return;
            auto e=fan(p,q.shift);
            F re=e.re*c-e.im*s,im=e.re*s+e.im*c;
            F dr=e.dr*c-e.di*s,di=e.dr*s+e.di*c;
            F height=(re*average+di*differential)*amount;
            F travel=(im*average-dr*differential)*amount;
            F bend=(dr*slopeWeight-im*offset)*amount;
            h=h+height;move=move+travel;dh=dh+bend;
            lag=lag+height*fan.lagC-travel*fan.lagS;
        };
        transfer(pair.positive,forward);
        transfer(pair.negative,reverse);
        raw=raw+h;
        gradient=gradient+b*dh-k*move;
        drift=drift+a*move;
        F projected=m.k*sat(1.f-sq(dot(a,n)));
        tilt=tilt+projected*h;
        previous=previous+projected*lag;
    }
    F limit=1.f/sqrtF(1+sq(raw*.896f));
    gradient=gradient-n*dot(n,gradient);
    drift=drift-n*dot(n,drift);
    F fade=rework;
    if(station){response.residual=response.residual*sq(fade);*station=response;}
    return {gradient*(fade*cube(limit)),drift*fade,raw*limit*fade,tilt*fade,previous*fade};
}
#else
;
#endif
inline Offshore train(const Frame& f,V d,V n,V p,F pixel,F incidence,F delta,F lake,const Anchorage* boundary=nullptr,limnology::Response* station=nullptr,
        const SeaParcel::Wind* state=nullptr){
    if(!any(lake>0))return oceanTrain(f,d,n,p,pixel,incidence,delta,boundary,state);
    auto a=lakeTrain(f,d,n,p,pixel,incidence,delta,lake,station);
    if(all(lake>0))return a;
    auto b=oceanTrain(f,d,n,p,pixel,incidence,delta,boundary,state);
    auto fresh=lake>0;
    Offshore both{sel(fresh,a.gradient,b.gradient),sel(fresh,a.drift,b.drift),sel(fresh,a.height,b.height),
            sel(fresh,a.tilt,b.tilt),sel(fresh,a.previous,b.previous)};
    both.resolvedSwell=sel(fresh,F(0),b.resolvedSwell);
    both.foam=b.foam;both.energy=b.energy;both.age=b.age;both.share=b.share;both.surge=b.surge;both.surging=b.surging;both.toward=b.toward;return both;
}
struct SeaState{
    V gradient,where;
    F height,variance,compression,energy,windFraction,breaking,depleted;
    V parcel,trainSlope;
    F east,north;
    F lakePeriod=0,lakeSteepness=0;V lakeCourse=V(0);
    F shoreFoam=0,shoreEnergy=1,shoreAge=0,shoreShare=0,shoreSurge=0,shoreSurging=0;V shoreRun=V(0);
    F stir=1; // gain on the slopes of the waves that draw the light net
    // Slopes of ripples so short that, at this depth, they would tear the
    // view of the bed into scales. The eye sees their mean: a blur.
    V hidden=V(0);F hiddenPower=0;
    // Open water, 0 to 1: its wind sea is the sheet's. Share of it under foam, and where on that water the foam lies.
    F open=0,white=0,foam=0,foamKnown=0;
};
// The open sea: the long swell of the waves that ships ride, and on it the sheet of the wind sea (sea-sheet.hpp). One surface from the eye to the horizon: what the pixel does not
// resolve is roughness for the glint and mean foam. The wind of the hour raises the ripples, the wind of the past day the long waves.
inline void openSea(const Frame& f,const Intersection& hit,V d,F pixel,F incidence,const Anchorage* boundary,F resolved,const Offshore& front,const SeaParcel::Wind& station,SeaState& out){
    const V n=hit.up;const F inv=1.f/hi(.02f,incidence);const V flat=d+n*incidence,sight=flat*(1.f/sqrtF(hi(1.e-8f,dot(flat,flat))));
    const F lean_=incidence+dot(front.gradient,flat);
    V p=hit.dp+front.drift-flat*((1.f-resolved)*(1.f-swellMet(incidence,pixel/hi(.141f,incidence)))*front.height/(.012f+.5f*(lean_+sqrtF(sq(lean_)+.0009f))));      // to where the eye's line meets the swell
    const F grown=sqrtF(46.7f*hi(0.f,station.significant));
    const auto air=airflow::sample(0,n,f.sea.epoch);const bool blows=airflow::valid();
    const auto gust=f.sea.sheet.gust(p,pixel*inv);
    const F high=sq(air.u)+sq(air.v),wind=blows?.615f*sqrtF((high+1.6f)/(1.f+.00064f*high)):hi(1.2f,grown);      // near the water the air is slowed, as over the rivers (brook.hpp)
    const V course=blows?SeaParcel::course(n,{air.u,air.v,F(0),F(0),F(0)}):SeaParcel::course(n,station);
    const auto line=f.sea.sheet.line(p,pixel,pixel*inv,course,gust);
    // What makes the sea differ from place to place: puffs of wind, waves that come in groups, and slicks along the wind as long as it is light.
    const F puff=wind*lo(2.f,hi(.15f,1.f+.60f*gust.strength)),group=lo(2.6f,hi(.2f,1.f+.85f*gust.group)),slick=smooth(.35f,1.5f,line.value)*smooth(8.5f,4.f,wind);
    const seasheet::Raised raised(wind,lo(1.25f*wind,hi(.35f*wind,grown)),puff,.60f*wind*gust.unseen,group,slick);
    const F shelter=boundary?sqrtF(.31f+.69f*boundary->action):F(1.f),side=sqrtF(hi(.0001f,1.f-sq(incidence))),fall=incidence/side;
    const auto sea=f.sea.sheet.look(p,n,sight,pixel,pixel*inv,course,raised,front.height/hi(.05f,.25f*station.significant),gust,line,mix(F(.25f),F(.55f),smooth(8.f,16.f,wind)));
    const V small=sea.slope*shelter;
    const F spread=sqrtF(hi(1.e-6f,.5f*(raised.total-sea.lost)))*shelter,lean=dot(small,sight)/spread;
    out.gradient=front.gradient+small+sight*(spread*(seasheet::inSight((fall+dot(front.gradient,sight))/spread,lean)-lean));out.trainSlope=front.gradient;
    // Where the pixel shows single faces of the water, these are smoother than the mean of the sea; what it does not resolve counts in full.
    const F blurred=sat((sea.lost-raised.rest)/hi(1.e-6f,raised.total-raised.rest));
    out.variance=hi(.000281f,.5f*sea.lost*mix(F(.35f),F(1.f),blurred)*sq(shelter)-front.resolvedSwell);
    out.height=front.height+sea.height*shelter;out.parcel=hit.dp+front.drift;out.where=p;
    out.compression=front.tilt+.055f*sea.crest;out.energy=station.significant;out.windFraction=station.shortSea;
    out.breaking=sat(smooth(.009f,.058f,front.tilt)+.146f*smooth(.212f,.637f,front.height));out.depleted=smooth(.0081f,.051f,front.previous);
    out.east=station.east;out.north=station.north;
    // The last sheet ends at 12 cm. Its unresolved energy also feeds
    // the three shorter gravity-capillary octaves, starting at 8.44/m.
    // shortCrests subtracts exactly what it resolves from the glint.
    if((shortWater()&1)&&any(pixel<.235f))
        shortCrests(f,d,n,p,pixel,incidence,boundary,F(0),out.compression,station.shortSea,
                    out.gradient,out.variance,F(1),out.east,out.north,out.hidden,out.hiddenPower,F(26.f),
                    CapillarySea::added+2);
    out.open=1.f;out.white=seasheet::white(puff)*sq(shelter);out.foam=sea.foam;out.foamKnown=sea.known;
}
#ifdef PART_WATER
inline SeaState shelfSea(const Frame& f,const Intersection& hit,V d,F pixel,F incidence,const Anchorage* boundary,F resolved);
#endif
IN_WATER SeaState spectrum(const Frame& f,const Intersection& hit,V d,F pixel,F incidence,const Anchorage* boundary=nullptr,F resolved=0)
#ifdef PART_WATER
{
    // The seabed sets the depth at which waves feel the shelf. Moving the
    // camera never selects another height field for the same water.
    if(!f.sea.weather.active||!f.sea.sheet.charts)return shelfSea(f,hit,d,pixel,incidence,boundary,resolved);
    const F delta=(f.level-7790.f-hit.field.lake)+hit.field.raw-shoal::sounding(f,hit.field),far=sel(hit.field.lake>0.f,F(0.f),smooth(-12.f,-26.f,delta));
    if(!any(far>0.f))return shelfSea(f,hit,d,pixel,incidence,boundary,resolved);
    SeaParcel::Wind fresh;const auto* station=SeaParcel::station(f,hit.up,fresh);const SeaParcel::Wind here=*station;
    const auto front=oceanTrain(f,d,hit.up,hit.dp,pixel,incidence,delta,boundary,&here);
    SeaState sheet{};openSea(f,hit,d,pixel,incidence,boundary,resolved,front,here,sheet);
    sheet.shoreFoam=front.foam;sheet.shoreAge=front.age;sheet.shoreShare=front.share;sheet.shoreRun=front.toward*front.share;sheet.shoreSurge=front.surge;sheet.shoreSurging=front.surging;sheet.shoreEnergy=front.energy;
    if(!any(far<1.f))return sheet;
    SeaState near=shelfSea(f,hit,d,pixel,incidence,boundary,resolved);
    const F a=sqrtF(far),b=sqrtF(1.f-far);
    // A packet can straddle a lake, shelf and deep water. Return the
    // same state at either end as a packet made up of that water alone.
    const auto take=[&](auto x,auto y,auto z){return sel(far<1.f,sel(far>0.f,z,x),y);};
    const auto join=[&](auto x,auto y){return take(x,y,mix(x,y,far));};
    const V train=join(near.trainSlope,sheet.trainSlope);
    near.gradient=take(near.gradient,sheet.gradient,train+(near.gradient-near.trainSlope)*b+(sheet.gradient-sheet.trainSlope)*a);
    near.trainSlope=train;near.variance=join(near.variance,sheet.variance);
    near.height=take(near.height,sheet.height,front.height+(near.height-front.height)*b+(sheet.height-front.height)*a);
    near.compression=join(near.compression,sheet.compression);near.energy=join(near.energy,sheet.energy);
    near.breaking=join(near.breaking,sheet.breaking);near.depleted=join(near.depleted,sheet.depleted);
    near.stir=join(near.stir,sheet.stir);near.where=join(near.where,sheet.where);near.parcel=join(near.parcel,sheet.parcel);
    near.hidden=join(near.hidden,sheet.hidden);near.hiddenPower=join(near.hiddenPower,sheet.hiddenPower);
    near.shoreFoam=join(near.shoreFoam,sheet.shoreFoam);near.shoreAge=join(near.shoreAge,sheet.shoreAge);
    near.shoreShare=join(near.shoreShare,sheet.shoreShare);near.shoreRun=join(near.shoreRun,sheet.shoreRun);
    near.shoreSurge=join(near.shoreSurge,sheet.shoreSurge);near.shoreSurging=join(near.shoreSurging,sheet.shoreSurging);
    near.shoreEnergy=join(near.shoreEnergy,sheet.shoreEnergy);
    near.open=far;near.white=sheet.white;near.foam=sheet.foam;near.foamKnown=sheet.foamKnown;return near;
}
inline SeaState shelfSea(const Frame& f,const Intersection& hit,V d,F pixel,F incidence,const Anchorage* boundary,F resolved)
{
    // Project the pixel cone to the mean tangent. A packet can span
    // thousands of ripples along the ray while still resolving those
    // across it. Each omitted wave transfers its slopes to the glint lobe.
    V n=hit.up;
    F inv=1/hi(.016f,incidence);
    V tangent=d+n*incidence;
    V p=hit.dp;
    const auto& weather=f.sea.weather;
    F significant=0,shortSea=0,breaking=0,depleted=0;
    F east=0,north=0;
    F delta=sel(hit.field.lake>0.f,hit.field.raw-(f.low+hit.field.lake),
                (f.level-7790.f-hit.field.lake)+hit.field.raw);
    F storm=1;
    delta=delta-shoal::sounding(f,hit.field);
    F open=weather.active?smooth(-1.6f,-14.f,delta):F(0);
    limnology::Response basin;
    SeaParcel::Wind parcelWind;
    const SeaParcel::Wind* station=nullptr;
    if(weather.active){
        station=SeaParcel::station(f,n,parcelWind);
        significant=station->significant;shortSea=station->shortSea;
        east=station->east;north=station->north;
    }
    // The full spectrum and its unresolved limit use the same wind
    // energy and angular moment. Keep the incident power at all ranges.
    auto strength=[](F significant,F shortSea){return .627f+.114f*significant/(1+.049f*significant)+.172f*sqrtF(hi(0,shortSea));};
    auto residual=[](F variance,F storm,F target,F exposed){
        return mix(variance*sq(storm),target*(.019f+.459f*variance*(1.f/.0048665f)),exposed);
    };
    // The slope power follows the wind over the place, not the height
    // the bottom lets through: ripples need .1 m of water, not 15. Over
    // the shelf the fetch bounds it. One rule at every distance.
    auto windPower=[](F significant,F exposed){
        F power=.003f+.00512f*lo(20.f,hi(2.f,sqrtF(46.7f*significant)));
        return mix(lo(.028f,power),power,exposed);
    };
    auto afloat=[](F delta){return smooth(-.03f,-.35f,delta);};
    F variance=.0043485f+.000381f+.000137f;
    F span=pixel*sqrtF(1+.68f*sq(inv));
    // The long gravity trains fade at 9 m. At 14 m even the first
    // plane family has zero response. The longest remaining dispersive
    // band has a 30 m wavelength and uses the oblique footprint.
    static_assert(14.f*seaModes[0].frequency>.418f&&wavelength[11]<2.);
    if(weather.active&&!boundary&&all(pixel>14.f)&&all(span*f.layers[9].scale>.779f)
       &&!any(hit.field.lake>0.f)){
        F exposed=smooth(-1.6f,-15.f,delta);
        variance=residual(variance,strength(significant,shortSea),windPower(significant,exposed),afloat(delta));
        V parcel=p+V(0);
        SeaState wide{V(0),parcel-tangent*F(0),0,variance,0,significant,shortSea,0,0,
                parcel,V(0),east,north};
        // Open waves are filtered out here, but transverse shelf
        // waves remain resolvable until the travel map loses support.
        // Below the outer edge of the unresolved foam envelope
        // in traceSea there is neither coastal forcing nor a receiver.
        if(coastal::on()&&any(delta>-152.f)){
            const bool reef=isles::on();
            if(!reef&&!CoastWave::supported(delta))return wide;
            const auto c=coastWave(f,d,n,p,pixel,incidence,delta,F(0),station);
            const F k=reef?1.f-.88f*mask(isles::calm(f.crust.xyz,p),delta>-152.f):F(1);
            wide.shoreEnergy=c.energy*k;
            if(any(c.share>0.f)){
                const F w=sqrtF(c.share);
                wide.gradient=wide.trainSlope=c.slope*w*k;
                wide.height=w*c.height*k;
                wide.parcel=p+c.drift*w*k;
                wide.where=wide.parcel-tangent*((1.f-resolved)*wide.height*incidence/(.018f+sq(incidence)));
                wide.compression=w*c.tilt*k;
                wide.breaking=sat(smooth(.009f,.058f,wide.compression)+.146f*smooth(.212f,.637f,wide.height));
                wide.depleted=smooth(.0081f,.051f,w*c.previous*k);
                wide.shoreFoam=c.foam*c.share*k*k;wide.shoreAge=c.age;wide.shoreShare=c.share;
                wide.shoreRun=c.toward*c.share;
                wide.shoreSurge=c.run*c.share*k;wide.shoreSurging=c.running*c.share*k;
            }
        }
        return wide;
    }
    auto front=train(f,d,n,p,pixel,incidence,delta,hit.field.lake,boundary,&basin,station);
    if(weather.active){
        if(any(hit.field.lake>0)){
            significant=sel(hit.field.lake>0,basin.height,significant);
            shortSea=sel(hit.field.lake>0,F(.976f),shortSea);
        }
        storm=strength(significant,shortSea);
        V drift=front.drift;
        p=p+drift-tangent*((1.f-resolved)*front.height*incidence/(.018f+sq(incidence)));
    }
    F height=0,compress=0;
    V transport(0);
    // Waves shorter than 3 m carry their own gain: the wind sets their
    // slope, while height, drift, foam and the long waves keep the sea's.
    V slope(0),fine(0),veiled(0);
    F fineGain(1.f),veiledPower(0);
    const F deep=hi(0.f,0.f-delta);
    const Heading course=heading(n,east,north);
    // A plane spectrum collapses to a single, ruler-straight crest at
    // grazing incidence. Carry long-wave energy in dispersed packets.
    // Quadrature components share both phase and derivatives. Different
    // wave numbers use gravity-wave dispersion, omega^2 = g k.
    bool motion=f.shutter.x!=0.f||f.shutter.y!=0.f||f.shutter.z!=0.f;
    V sweep=footprintTravel(f,d,n,incidence,hit.field.lake,1.f/56.f);
    F track=dot(sweep,sweep);
    V direction=sweep*(1.f/sqrtF(hi(1.e-13f,track)));
    auto swell=[&](int i,float amplitude){
        const auto& layer=f.layers[i];
        F weight=smooth(.779f,.174f,span*layer.scale*seaCut(2));
        if(!any(weight>0.f))return;
        Stratum field=layer;
        field.kind=0;field.salt=int32_t(uint32_t(field.salt)+0x825a039fu);
        F s=f.sea.phaseY[i-9],c=f.sea.phaseX[i-9];
        Wave a=sample<true,true>(field,p,-f.layers[i-1].origin);
        field.salt=int32_t(uint32_t(field.salt)+0x4bec52f9u);
        Wave b=sample<true,true>(field,p,-f.layers[i-1].origin);
        V derivative=V(layer.axisU)*(s*a.du+c*b.du)+V(layer.axisV)*(s*a.dv+c*b.dv)+V(layer.axisW)*(s*a.dw+c*b.dw);
        F step=weight*amplitude;
        if(weather.active){
            F lakeWind=.548f+.388f*smooth(.031f,1.371f,significant);
            step=step*(1.f+.72f*open)*sel(hit.field.lake>0,lakeWind,F(1));
        }
        SlopeExposure line(track,layer.scale);
        slope=slope+line.gradient(derivative,direction)*step;
        F crest=(step*line.across)*(s*a.h+c*b.h);
        height=height+crest;
        compress=compress+crest*(2.45f*layer.scale);
        variance=variance-.883f*sq(step*layer.scale)*line.power();
    };
    if(any(pixel<24.f)){
        swell(9,.125f);
        swell(10,.138f);
        swell(11,.027f);
    }
    for(int j=0;j<12;j+=4){
        if(!any(pixel*seaModes[j].frequency<.418f))break;
        #pragma GCC unroll 4
        for(int i=j;i<j+4;i++){
            const auto& m=seaModes[i];
            V axis(m.axis);
            F project=dot(axis,tangent)*inv;
            F rate=pixel*m.frequency;
            F weight=smooth(.164f,.04f,sq(rate)*(1+sq(project))*seaCut(1));
            if(motion)weight=weight*temporalWeight(dot(axis,sweep)*m.frequency);
            if(!any(weight>0.f))continue;
            if(i<4)weight=weight*.271f;
            if(weather.active)weight=weight*(1.f-open);      // the open sea has a whole fan of them instead, shortCrests
            F x=phase(f,i,p);
            F s=sinus(x);
            F steep=m.slope*weight;
            // The six longest wavelets are part of the near-surface
            // intersection. Their slope must not be re-applied to the
            // normal. Preserve the same high-frequency attenuation.
            F bare=sinus(.25f-absF(x)),c=bare*weight;
            if(i<6){
                slope=slope-axis*(steep*s*(1.f-resolved));
                variance=variance-.5f*sq(steep);
            }else{
                // Second harmonic of a short gravity wave: narrow crests
                // with steep flanks, wide flat troughs. It has half the
                // wavelength and its own filter. Its power leaves the lobe.
                F twice=smooth(.164f,.04f,4.f*sq(rate)*(1+sq(project)));
                const F fan=fanned(axis,1.f-sq(dot(axis,n)),course),torn=tearing(deep,m.frequency);
                F high=steep*fan,lean=(.8f*m.slope)*twice*weight*fan;
                const V flank=axis*(s*(high+lean*bare));
                const F lost=.5f*sq(high)+.125f*sq(lean);
                fine=fine-flank;variance=variance-lost;
                veiled=veiled-flank*torn;veiledPower=veiledPower+lost*sq(torn);
            }
            transport=transport+axis*(weight*m.height*s);
            height=height+c*m.height;
            compress=compress+c*m.slope;
        }
        if(j==0){
            // Correct the short waves for the displacement of the long
            // ones. Fade the correction at the tangent where the projected
            // footprint has already swallowed the short waves.
            F offset=(1.f-resolved)*height*incidence/(.013f+sq(incidence));
            p=p-tangent*offset;
        }
        // Horizontal drift of a parcel under the already resolved swells.
        // Shorter waves ride that moving coordinate.
        p=p+(transport-n*dot(n,transport))*2.45f;
        transport=V(0);
    }
    // A broad capillary tail replaces narrow interference fringes. Each
    // potential travels at a distinct phase velocity. Its derivative
    // supplies an isotropic random normal even in the wave troughs.
    constexpr float tail[4]={.01245f,.0198f,.0249f,.0104f};
    constexpr float shutter[4]={.0174f,.0108f,.0062f,.0033f};
    for(int j=0;j<4;j++){
        Stratum layer=f.layers[11+j];
        F weight=smooth(.498f,.087f,sqrtF(sq(span)+sq(shutter[j]))*layer.scale*seaCut(2));
        if(!any(weight>0))break;
        const auto& v=f.sea.flow[j];
        layer.kind=0;
        layer.phaseX=v.origin.x;layer.phaseY=v.origin.y;layer.phaseZ=v.origin.z;
        layer.salt=int32_t(v.salt);
        const auto a=sample<true>(layer,p,-f.layers[10+j].origin);
        V grad=V(layer.axisU)*a.du+V(layer.axisV)*a.dv+V(layer.axisW)*a.dw;
        F impact=weight*tail[j];
        if(weather.active)impact=impact*(1.f+.324f*open);
        SlopeExposure line(track,layer.scale);
        const V flank=line.gradient(grad,direction)*(impact*layer.wavelengthMeters);
        const F lost=.883f*sq(impact)*line.power(),torn=tearing(deep,.5f*layer.scale);
        fine=fine+flank;variance=variance-lost;
        veiled=veiled+flank*torn;veiledPower=veiledPower+lost*sq(torn);
    }
    slope=slope-n*dot(n,slope);
    fine=fine-n*dot(n,fine);
    veiled=veiled-n*dot(n,veiled);
    variance=hi(.000281f,variance);
    if(weather.active){
        // Cox-Munk slope scale, driven by the wind implied by the
        // evolving sea state. The fine spectrum already redistributes
        // variance with the pixel footprint. Only change its energy.
        F exposed=smooth(-1.6f,-15.f,delta);
        const auto fresh=hit.field.lake>0.f;
        F wet=afloat(delta);
        F target=windPower(sel(fresh,sq(basin.speed)*(1.f/46.7f),significant),exposed);
        F full=sqrtF(target*(1.f/.0048665f));
        F amplitude=mix(storm,full,exposed)*(1-.161f*exposed);
        fineGain=mix(storm,full*(1.f-.161f*exposed),wet);
        if(boundary){
            F factor=sqrtF(.31f+.69f*boundary->action);
            target=target*sq(factor);amplitude=amplitude*factor;fineGain=fineGain*factor;
            significant=significant*sqrtF(.065f+.935f*boundary->action);
            compress=compress*factor;height=height*factor;
        }
        slope=slope*amplitude+fine*fineGain+front.gradient;
        // Gaussian slope variance is broader than the median core
        // width of the long-tailed microfacet lobe. Keep the wide
        // residual for indirect response and use the core at glints.
        variance=residual(variance,storm,target,wet);
        // The measured wind lobe already contains open-water swell.
        // Debit only its resolved power. When the footprint removes a
        // mode the same power returns to the lobe, at no far-field cost.
        // Keep the sub-centimetre floor shared with shortCrests.
        variance=variance-lo(front.resolvedSwell,hi(0.f,variance-.000118f));
        variance=variance+mask(.5f*basin.residual,hit.field.lake>0.f);
        F steep=smooth(.009f,.058f,front.tilt+.21f*compress);
        breaking=sat(steep+.146f*smooth(.212f,.637f,front.height));
        depleted=smooth(.0081f,.051f,front.previous);
        if(any(fresh)){
            // Lake water breaks where a crest falls away faster than a third of gravity: 'tilt' is that share. Waves too small to see widen the limit, so one patch of water breaks as much from near as from far.
            const F blur=2.2f*sqrtF(basin.residual+.0009f);
            const auto broken=[&](F fall){return ease(sat(.5f+.5f*(fall-.33f)/blur));};
            breaking=sel(fresh,broken(front.tilt),breaking);depleted=sel(fresh,broken(front.previous),depleted);
        }
        compress=compress*storm+front.tilt;
        height=height*storm+front.height;
    }else{
        // Without a weather record a light breeze of 4 m/s blows.
        F exposed=smooth(-1.6f,-15.f,delta),wet=afloat(delta),target=windPower(F(.4f),exposed);
        fineGain=mix(F(1.f),sqrtF(target*(1.f/.0048665f)),wet);
        slope=slope+fine*fineGain;
        variance=residual(variance,F(1.f),target,wet);
    }
    // The short bank draws on the same lobe wherever the water carries it.
    F carried=hi(open,smooth(-.1f,-.6f,delta));
    V hidden=veiled*fineGain;F hiddenPower=veiledPower*sq(fineGain);
    if(shortWater()&1)shortCrests(f,d,n,p,pixel,incidence,boundary,hit.field.lake,compress,shortSea,slope,variance,carried,east,north,hidden,hiddenPower,deep);
    SeaState all{slope,p,height,variance,compress,significant,shortSea,breaking,depleted,hit.dp+front.drift,front.gradient,east,north,basin.period,basin.steepness,basin.course*(1.f/hi(1.e-16f,basin.power))};
    all.stir=lo(2.6f,hi(1.4f,fineGain));all.hidden=hidden;all.hiddenPower=hiddenPower;
    all.shoreFoam=sel(hit.field.lake>0.f,F(0),front.foam);all.shoreAge=front.age;all.shoreShare=sel(hit.field.lake>0.f,F(0),front.share);all.shoreRun=sel(hit.field.lake>0.f,front.toward,front.toward*front.share);all.shoreSurge=front.surge;all.shoreSurging=front.surging;all.shoreEnergy=sel(hit.field.lake>0.f,F(1),front.energy);return all;
}
#else
;
#endif
inline F attenuation(F optical){
    F t=1/(1+.125f*optical);
    return sq(sq(sq(t)));
}
inline V root(V x){return V(sqrtF(x.x),sqrtF(x.y),sqrtF(x.z));}
inline F caustic(const Frame& f,V entry,V n,V k,F depth,F pixel,F stir=F(1.5f),const Heading& course=Heading{V(0),F(0.f)}){
    // Curvature of the refracting interface near the mean reverse solar
    // path. The local Jacobian is I + opticalLength * Hessian(eta).
    // For a flat bed this produces no focusing on a constant slope.
    F kd=sat(dot(k,n));
    F mu=sqrtF(.4375f+.5625f*sq(kd));
    V p=entry+(k-n*kd)*(.75f*depth/mu);
    // Follow the light to this point of the bed back to where it entered.
    // At each depth the waves that focus there draw the net: about .15 m
    // long at half a metre, .4 m at two. They stop just short of folding,
    // so the bed is covered once and the density 1/J has mean one: thin
    // bright lines that meet in points around wide dark meshes.
    V x=k-n*kd+cross(n,V(.371f,.764f,-.523f))*.001f;
    x=x*(1.f/hi(.00001f,len(x)));
    const V y=cross(n,x);
    const F slant=lo(1.6f,1.f/sq(mu)); // a low sun draws the meshes out
    const auto& phases=f.sea.capillary;
    const auto* table=CapillarySea::bank();
    if(phases.local)p=p-V(phases.origin);
    constexpr int first=CapillarySea::added-2,bands=CapillarySea::bands-first;      // longer waves focus too deep to be seen
    constexpr float reach[bands]={11.3f,4.76f,2.f,.84f,.353f,.148f,.062f};
    struct Ray {F u,v,phase,bend;} rays[bands*CapillarySea::rays];
    int count=0;
    const F focus=.34f*smooth(.02f,.30f,depth)*(.80f+.12f*stir);
    // Two sizes over each other: the waves that focus at this depth, and
    // fainter ones a third as long. Each wave comes and goes by its own
    // length, so no depth is left with loops of one size.
    F centre(.5f);
    for(int b=0;b+1<bands;b++)centre=centre+sat((reach[b]-depth)*(1.f/(reach[b]-reach[b+1])));
    for(int b=0;b<bands;b++){
        for(int j=0;j<CapillarySea::rays;j++){
            const int i=(first+b)*CapillarySea::rays+j;
            const F away=float(b)+(float(j)+.31f)*(1.f/CapillarySea::rays)-centre;
            const F part=.76f*ease(sat((.66f-absF(away))*(1.f/.32f)))+.75f*ease(sat((.36f-absF(away-1.55f))*(1.f/.16f)));
            const F power=focus*sqrtF(part)*smooth(.29f,.031f,(pixel+.0055f*depth)*table[i].cycles);
            if(!any(power>0.f))continue;
            const V axis(table[i].v);
            const F u=dot(axis,x),v=dot(axis,y),plane=sq(u)+sq(v);
            // Most ripples run with the wind: the meshes are drawn out along the crests.
            const F bend=power*(.4f+.6f*fanned(axis,plane,course))*smooth(.084f,.317f,plane)*(.96f/hi(.05f,plane));
            const F at=(phases.local?phases.translated[i]:phases.start[i])+dot(axis,p)*table[i].cycles;
            rays[count++]={u*table[i].cycles,v*table[i].cycles,at,bend*(1.f/(table[i].cycles*table[i].cycles))};
        }
    }
    if(!count)return F(0.f);
    F ox(0.f),oy(0.f);
    for(int turn=0;turn<3;turn++){
        F gx(0.f),gy(0.f);
        for(int i=0;i<count;i++){
            const auto& r=rays[i];
            const F s=sinus(frac(r.phase+r.u*ox+r.v*oy+.5f)-.5f)*r.bend;
            gx=gx+r.u*s;gy=gy+r.v*s;
        }
        ox=gx*(slant*.15915494f);oy=gy*.15915494f;
    }
    F xx(0.f),yy(0.f),xy(0.f);
    for(int i=0;i<count;i++){
        const auto& r=rays[i];
        const F c=sinus(.25f-absF(frac(r.phase+r.u*ox+r.v*oy+.5f)-.5f))*r.bend;
        xx=xx+sq(r.u)*c;yy=yy+sq(r.v)*c;xy=xy+(r.u*r.v)*c;
    }
    const F jac=hi(0.f,(1.f-slant*xx)*(1.f-yy)-slant*sq(xy));
    // The sun's disc widens the lines with depth.
    const F width=sq(.12f+.02f*depth);
    const F dense=sqrtF((1.f+width)/(sq(jac)+width));
    return sat(.49f+.51f*kd)*(dense*1.05f/(1.f+.05f*dense)-1.f);
}
#include "shore-light.hpp"
// Three water-column bands, in SI inverse metres. Absorption, volume
// backscatter and the bottom boundary are independent paths. The ratio
// model is after Lee et al. (1998, Applied Optics 37 6329). The bands
// represent broad chlorophyll, suspended silt and dissolved organics,
// not a remotely sensed abundance map. Atmosphere and surface glint are
// handled at the interface, never inside this term.
struct WaterColumn {
    V rho,loss;
    WaterColumn(F shelf,F shallows,F turbidity,F warmth,F variation,V burden=V(0.f)){
        F bio=sat((.084f+.441f*shelf+.315f*shallows)*(.52f+.48f*sat(warmth))+
                   .097f*variation);
        F silt=sat((.019f*shelf+.127f*shallows+(.205f*shelf+.719f*shallows)*sat(turbidity))*
                   (1.f+.29f*variation));
        F dissolved=sat(.71f*bio+.48f*silt);
        V a=V(.294f,.057f,.014f)+V(.023f,.019f,.061f)*bio+
            V(.003f,.019f,.036f)*dissolved+V(.041f,.058f,.138f)*silt;
        V back=V(.00034f,.00083f,.00179f)+V(.006f,.0095f,.008f)*bio+
            V(.042f,.047f,.045f)*silt;
        // Rock flour scatters much and absorbs little; peat only absorbs.
        a=a+V(.012f,.014f,.030f)*burden.x+V(.014f,.055f,.150f)*burden.y;
        back=back+V(.034f,.047f,.052f)*burden.x;
        loss=a+back;
        V u{back.x/loss.x,back.y/loss.y,back.z/loss.z};
        V r=u*(V(.084f)+u*.17f);
        // Map subsurface radiance/irradiance into Lambert-equivalent
        // diffuse albedo. Interface Fresnel is applied separately.
        rho=V(r.x/(1.f-r.x*1.7f),r.y/(1.f-r.y*1.7f),r.z/(1.f-r.z*1.7f))*1.665f;
    }
};
#include "benthic.hpp"
#include "fauna-current.hpp"
inline V under(const Frame& f,V d,V n,V wave,V g,V k,F depth,F angle,F pixel,
               F direct,F visibility,F terminator,V p,V bedShade,F pigment,const Incident* source,const climate::Air* basin=nullptr,
               const Surface* floor=nullptr,F stir=F(1.5f),F veil=F(0.f),const Heading& course=Heading{V(0),F(0.f)}){
    F kd=sat(dot(k,n));
    F sun=sqrtF(.4375f+.5625f*sq(kd));
    F cost=sqrtF(.4375f+.5625f*sq(angle));
    V ray=d*.75f-wave*(cost-.75f*angle);
    F reach=depth/hi(.42f,-dot(n,ray)+dot(g,ray)*.68f);
    // Very shallow water receives paths of unequal length. Average
    // attenuation, not the bed colour. The unresolved slope controls
    // how widely the submerged samples spread along the refracted ray.
    F optical=reach+depth/sun;
    F reef=smooth(228.f,1.f,depth),shelf=smooth(1390.f,51.f,depth);
    V body=mix(V(.009f,.056f,.151f),V(.019f,.257f,.395f),shelf);
    body=mix(body,V(.009f,.515f,.445f),reef);
    body=body*((source?source->white:monoWater(.129f+.81f*direct*visibility+.113f*terminator))*(1+.054f*pigment));
    V loss(.284f,.067f,.051f);
    if(basin){
        const F pure=(isles::on()||warmcoast::on())&&floor?1.f-.93f*floor->coral:F(1);      // over reef sand far from any river next to nothing floats in the water
        WaterColumn sample(shelf*pure,reef*pure,basin->sediment*pure,basin->temperature,pigment*pure,newland::burden(norm(V(f.up)+p*1.e-7f)));
        loss=sample.loss;
        V lit_=source->white;
        // A lamp hangs some 4 m above the water and its light thins out with the square of the way. Open water sends light back from about 1/(2 loss) m down, where little of a lamp arrives.
        if(lampDepth()&&any(source->artificial.x+source->artificial.y+source->artificial.z>0.f)){
            const auto kept=[](F c){return 1.f/sq(1.f+.09375f/hi(.001f,c));};lit_=source->sunk(lit_,V(kept(loss.x),kept(loss.y),kept(loss.z)));
            bedShade=source->sunk(bedShade,monoWater(1.f/sq(1.f+.1875f*hi(0.f,depth))));}
        body=root(sample.rho)*(lit_*(1.f+.042f*pigment));
    }
    if(!any(depth<55.f))return body;
    V bed=p+(ray-n*dot(ray,n))*reach;
    F scale=pixel/hi(.19f,angle)+.0041f*depth;
    // The projected substrate and the returned leaves share their
    // short-wave bandwidth over an increasingly oblique aperture.
    const F seen=scale+veil;
    F span=seen;
    if(basin&&floor)span=sel(floor->lake>0.f,seen,seen*mix(F(1),F(.47f),smooth(.038f,.34f,seen)));
    Fronds::Grain grain;
    const bool live=basin&&floor&&any((scale<.092f)&(floor->lake<.0001f));
    F tint=live?grain.tint(f,bed,span):.54f*froth(f,11,bed,span)+.45f*froth(f,12,bed,span)
          +.22f*froth(f,13,bed,span)+.13f*froth(f,14,bed,span);
    F focus=0;
    if(any((scale<.30f)&(depth<11.f))){
        // Water scatters the light on its way down: the net loses its edge with
        // depth. Groups of waves focus well here and badly there. Only the
        // contrast changes, the light on the bed keeps its mean. The smaller
        // groups are a few meshes wide: lines run out in them and stay open.
        const F group=smooth(-.45f,.50f,.85f*froth(f,10,bed,scale)+.75f*froth(f,11,bed,scale));
        F gain=smooth(11.f,3.f,depth)*smooth(.30f,.06f,scale)*visibility*direct
              *(.32f+.80f*group)*(1.f/(1.f+sq(depth*.38f)));
        focus=caustic(f,bed,n,k,depth,scale,stir,course)*gain;
    }
    F albedo=sat(.47f+.25f*pigment+.37f*tint);
    V substrate=mix(V(.431f,.311f,.208f),V(.823f,.692f,.486f),albedo);
    // Under a film of water lies the beach itself: wet sand, darker than
    // the dry and no redder. The rusty shelf floor begins farther out.
    substrate=mix(substrate,V(.52f,.465f,.395f)+V(.20f,.178f,.152f)*albedo,smooth(1.3f,.15f,depth));
    if(volcano::enabled()){
        // The beach goes on under the water: black sand and lava, as far as the flows reached.
        volcano::blackBed=F(0);
        if(f.solved.count){volcano::blackBed=volcano::at(f.solved,bed,scale).cover;substrate=mix(substrate,mix(V(.120f,.121f,.132f),V(.262f,.256f,.252f),albedo),volcano::blackBed);}
    }
    if(isles::on()&&isles::chart().anyCool){      // no pale or rusty sand under the water of a cool island either: its own dark rock, ground
        const F own=isles::cool(f.crust.xyz,bed+V(f.up)*f.clearance);
        if(any(own>0.f)){volcano::blackBed=hi(volcano::enabled()?volcano::blackBed:F(0),own);substrate=mix(substrate,mix(V(.120f,.121f,.132f),V(.262f,.256f,.252f),albedo),own);}
        else if(!volcano::enabled())volcano::blackBed=F(0);
    }
    if(basin&&floor){
        F sounding=f.low-floor->raw+shoal::sounding(f,*floor)-dot(g,bed-p);
        auto cover=Benthic::floor(f,*basin,*floor,bed,n,ray,scale,sounding,tint,substrate,direct,d,live?&grain:nullptr);
        substrate=cover.albedo;
        // The visible part of a flexible canopy shortens the incoming
        // and outgoing paths. It never raises the supporting rock.
        optical=optical*(1.f-sat(cover.height/hi(.05f,depth)));
    }
    substrate=substrate*(bedShade*(.87f+.17f*tint)*sqrtF(hi(.22f,1.f+focus)));
    V transmit(attenuation(loss.x*optical),attenuation(loss.y*optical),attenuation(loss.z*optical));
    const F spread=lo(.71f*optical,hi(0.f,reach*.43f*sat(len(g))+.56f*pixel));
    const auto laplace=[&](F lossAt){
        return .5f*(attenuation(lossAt*(optical-spread))+attenuation(lossAt*(optical+spread)));
    };
    transmit=mix(transmit,V(laplace(loss.x),laplace(loss.y),laplace(loss.z)),
        smooth(.012f,.51f,spread)*smooth(49.f,12.f,depth));
    V light=body*body+(substrate*substrate-body*body)*transmit;
    return mix(body,root(light),smooth(55.f,33.f,depth));
}
inline V under(const Frame& f,V d,V n,V wave,V g,V k,F depth,F angle,F pixel,
               F direct,F visibility,F terminator,V p,F bedShade,F pigment){
    return under(f,d,n,wave,g,k,depth,angle,pixel,direct,visibility,terminator,p,monoWater(bedShade),pigment,nullptr);
}
#include "shelf-transfer.hpp"
inline F runout(const Frame&,F delta,F footprint){
    F coast=smooth(.659f,.336f,delta)*smooth(-8.7f,-3.8f,delta);
    return coast*smooth(4.23f,.637f,footprint);
}
// The same pressure response governs the instantaneous surface and
// the earlier run-up that still drains through porous ground.
inline shoal::Wave breakWith(F delta,const shoal::Wave& shore,F strength){
    F along=shore.height*strength;
    F steep=sat(.56f+.89f*along);
    F energy=1.f+.181f*steep;
    F limit=.313f+.361f*smooth(.063f,-1.31f,delta);
    F elevation=along*energy;
    F scale=1.f/sqrtF(1+sq(elevation/limit));
    F sensitivity=energy*strength*cube(scale);
    return {elevation*scale,shore.velocity*sensitivity,shore.gradient*sensitivity};
}
inline float shoreForce(const Frame& f,float gust){
    float strength=1.42f+.39f*(gust-1.f);
    if(f.sea.weather.active)strength*=f.sea.weather.runup;
    return strength;
}
inline shoal::Wave breakAt(const Frame& frame,F delta,const shoal::Wave& shore,float gust){
    return breakWith(delta,shore,shoreForce(frame,gust));
}
// The same local wind and two swell moments drive spray, the contact
// sheet and the distant shoreline. The height or climate under the eye
// does not enter the forcing of a remote sandbar.
__attribute__((noinline)) inline F shelfForce(const Frame& f,V n){
    const auto& field=atmosphere::fields[0];
    float stamp=field.preciseFraction(f.sea.epoch);
    auto low=met::sphere<false,true>(field,atmosphere::sea,stamp,n,.01068f);
    auto high=met::sphere<false,true>(field,atmosphere::sea,stamp,n,.0153f);
    auto flow=airflow::sample(0,n,f.sea.epoch);
    F cloud=.412f*low.liquid+.588f*high.liquid;
    F speed=sqrtF(3.1f+sq(flow.u)+sq(flow.v));
    F activity=.234f*cloud+.142f*(1.f-low.light)+.219f*(low.heat-.43f);
    activity=activity+(.314f*absF(flow.w)+.142f*(flow.q-.57f));
    F gust=lo(1.52f,hi(.45f,.417f+.027f*speed+activity));
    auto water=swellfield::sample(n,f.sea.epoch);
    F runup=.743f+.082f*water.significant/(1.f+.049f*water.significant)+.113f*sqrtF(water.shortSea);
    return (1.42f+.39f*(gust-1.f))*runup;
}
IN_WATER shoal::Wave surf(const Frame& frame,const shoal::Response* chart,V p,V n,F delta,V bed,bool physical=false)
#ifdef PART_WATER
{
    if(coastal::on()){
        const F near_=smooth(-1.25f,-.22f,delta);if(!any(near_>0.f))return {F(0),F(0),V(0)};
        const auto c=coastWave<false,true>(frame,-n,n,p,F(.1f),F(1.f),lo(delta,-.02f));
        const F edge=near_*c.share;const F high=c.run*edge;
        return {high,c.running*edge,V(0)};
    }
    // When filling the world-aligned grid, distance from the camera
    // must not change its knots. Weight only the interpolated result.
    F local=chart?chart->influence(frame,physical?V(0):p,-delta):F(0);
    shoal::Wave shore{0,0,V(0)};
    if(any(local<1))shore=shelfWave(frame,p,n,delta,bed);
    if(chart&&any(local>0)){
        const auto fine=chart->sample(frame,p,n,shoal::pulse(frame.sea.epoch));
        auto use=[&](F old,F now){return sel(local<1,mix(old,now,local),now);};
        shore={use(shore.height,fine.height),use(shore.velocity,fine.velocity),
               sel(local<1,mix(shore.gradient,fine.gradient,local),fine.gradient)};
    }
    float gust=frame.wind?std::clamp(frame.wind->gain,.45f,1.71f):1.f;
    F strength=frame.sea.weather.active?shelfForce(frame,n):F(shoreForce(frame,gust));
    return breakWith(delta,shore,strength);
}
#else
;
#endif
inline shoal::Wave surf(const Frame& f,const Horizon& h,V p,V n,F delta,V bed,bool physical=false){
    return surf(f,h.breakers.get(),p,n,delta,bed,physical);
}
// Correct the resolved contact before opaque depth comparisons, shade
// and atmospheric transfer. The derivative gives the projected movement
// along the eye ray. Trust vanishes at a glancing direction.
#include "shore-mesh.hpp"
#include "shore-window.hpp"
IN_WATER void coastalGuess(const Frame& frame,const shoal::Response* chart,V d,Intersection& hit)
#ifdef PART_WATER
{
    V n=hit.up;
    F delta=(frame.level-7790.f-hit.field.lake)+hit.field.raw-shoal::channel(frame,hit.field);
    F nv=sat(-dot(d,n));
    F footprint=hit.t*(frame.projection*(1.e6f/2.52f))/hi(.141f,nv);
    // When this packet cannot respond to either displacement,
    // the survey, train and swash all have exactly zero weight.
    // Keep near-origin roots on the regular clamping path.
    if(!any((nv>.038f)&(footprint<9.f))&&all(hit.t>1.e-10f))return;
    // The coastal swell stops in the last 62 cm of water. Reservoir
    // waves instead lose height continuously to zero at the wet edge.
    // Test both supports so one deep neighbour cannot reactivate
    // a shallow lake pixel when changing vector width or tile cuts.
    auto occupied=(delta<-.62f)|((hit.field.lake>0)&(delta<0));
    if(frame.sea.weather.active&&any(occupied&(hit.coverage>0))){
        F pixel=hit.t*(frame.projection*(1.e6f/2.52f));
        F contact=swellMet(nv,footprint);
        V course=(d+n*nv)*(frame.r/frame.eye);
        Anchorage coast;
        if(frame.boundary)coast=frame.boundary.sample(frame.boundary.data,d*(hit.t*1.e6f),pixel);
        // A contact needs orbital height and gradient only. The final
        // optical pass owns horizontal transport and breaker history.
        Offshore swell;
        if(any(hit.field.lake>0))
            swell=train(frame,d,n,hit.dp,pixel,nv,delta,hit.field.lake,frame.boundary?&coast:nullptr);
        else if(frame.boundary)
            swell=swellTrain<true,true>(frame,d,n,hit.dp,pixel,nv,delta,&coast);
        else
            swell=swellTrain<false,true>(frame,d,n,hit.dp,pixel,nv,delta,nullptr);
        F projected=nv+dot(course,swell.gradient);
        F slope=.5f*(projected+sqrtF(sq(projected)+.009f));
        F shift=-swell.height*contact*nv/(.011f+nv*slope);
        // In deep water close in on the place where the eye's line meets the swell. After one step alone whole faces of waves took their looks from one line across the water.
        const F deep=sel(hit.field.lake>0,F(0.f),smooth(-12.f,-26.f,delta));
        // The next correction is needed only where the previous
        // displacement covers at least a hundredth of a pixel.
        auto trace=(deep>0.f)&(absF(shift)>.01f*pixel);
        if(!frame.boundary)for(int turn=0;turn<2&&any(trace);turn++){
            const auto there=swellTrain<false,true>(frame,d,n,hit.dp+course*shift,pixel,nv,delta,nullptr);const F lean=nv+dot(course,there.gradient);
            const F step=mask(deep*(there.height*contact+shift*nv)/(.012f+.5f*(lean+sqrtF(sq(lean)+.0009f))),trace);
            shift=shift-step;trace=trace&(absF(step)>.01f*pixel);
        }
        F drift=dot(hit.field.bedGradient,course);
        hit.t=hi(.00000000001f,hit.t+shift*1.e-6f);
        hit.dp=hit.dp+course*shift;
        hit.field.raw=hit.field.raw+drift*shift;
        delta=(frame.level-7790.f-hit.field.lake)+hit.field.raw-shoal::channel(frame,hit.field);
    }
    F influence=mask(runout(frame,delta,footprint),hit.field.lake<.1f)*smooth(.04f,.193f,nv)*smooth(.658f,.082f,delta);
    if(!any((influence>0)&(hit.coverage>0)))return;
    auto wave=surf(frame,chart,hit.dp,n,delta,hit.field.bedGradient);
    V tangent=d+n*nv;
    F height=wave.height;
    F projected=nv+dot(tangent,wave.gradient);
    F slope=.5f*(projected+sqrtF(sq(projected)+.028f));
    F up=hi(delta,height)-hi(0,delta);
    F shift=-up*influence*nv/(.017f+nv*slope);
    V course=tangent*(frame.r/frame.eye);
    F drift=dot(hit.field.bedGradient,course);
    F settled=smooth(.164f,.032f,absF(drift*shift));
    shift=shift*(.547f+.453f*settled);
    hit.t=hi(.00000000001f,hit.t+shift*1.e-6f);
    hit.dp=hit.dp+course*shift;
    hit.field.raw=hit.field.raw+drift*shift;
}
#else
;
#endif
// A secondary hit may come from outside the current worker's rectangle.
// Keep the complete spatial query opaque to the planet material.
inline void swellContact(const Frame& frame,const Horizon* horizon,V d,Intersection& hit){
    const auto* chart=horizon?horizon->breakers.get():nullptr;
    auto reference=hit;
    auto direct=[&]{
        if(!frame.waterSheet){coastalGuess(frame,chart,d,hit);return;}
        frame.waterSheet->contact(frame,d,hit,reference,[&]{coastalGuess(frame,chart,d,hit);});
    };
    if(frame.waterWindow)frame.waterWindow->contact(frame,d,hit,reference,direct);
    else direct();
}
inline void swellContact(const Frame& f,const Horizon& h,V d,Intersection& hit){
    swellContact(f,&h,d,hit);
}
// Retain the shore solution for the complementary exposed part of this
// same footprint. No history is carried between cameras or shutters.
struct Swash {
    F peak=0,weight=0;
    struct Plate {V primary,secondary,sky;bool received=false;V artificial=V(0);};
    Plate* ice=nullptr;
    void receive(F level,F before,F influence){
        peak=hi(-.052f,lo(.431f,hi(level,before)));
        weight=influence;
    }
};
struct Surroundings {
    const void* context=nullptr;
    V (*sample)(const void*,V,V,V,V,F,F,F)=nullptr;
    const Weather* weather=nullptr;
    Swash* front=nullptr;
};
inline bool harborLight(){
    static const bool on=[](){
        const char* s="1";
        return !s||std::atoi(s)>0;
    }();
    return on;
}
// The water body scatters both stars and the hemisphere above it.
// A long tower shadow removes only the appropriate direct irradiance,
// never the diffuse sky. Work in linear light and leave the open-water
// calibration, mirror paths and subsequent view extinction untouched.
inline V harborTransfer(const Frame& frame,const Weather& weather,V d,V n,F t,F width,
                        F clear,F main,F amber){
    using namespace ::peri::radiometry;
    V receiver=weather.p+d*t;
    F h=len(receiver)-10.f;
    F height=hi(0,h-.00779f);
    F mu=sat(dot(n,peri::key())),nu=sat(dot(n,sunlight()));
    F pass=1;
    if(weather.eclipse.supportWeight>0&&nimbus::water()&&all((width<.000077f)&(mu>.09f))){
        pass=weather.eclipse.ground(receiver,h,1.f,width);
    }else pass=visibility<0>(n,h,peri::key(),weather.seconds,&weather.eclipse);
    F rim=visibility<0>(n,h,sunlight(),weather.seconds,nullptr);
    V a=primary()*solar<0>().light(height,mu)*(pass*mu);
    V b=radiometry::amber()*solar<0>().light(height,nu,true)*(rim*nu);
    V ambient=frame.dome->ambient(n)*.84f;
    V total=ambient+(a+b)*clear;
    V loss=a*(clear-main)+b*(clear-amber);
    auto through=[](F lost,F light){return sqrtF(sat(1.f-lost/hi(1.e-7f,light)));};
    return V(through(loss.x,total.x),through(loss.y,total.y),through(loss.z,total.z));
}
// Surface coverage and submerged air share a source. Smooth swells
// exchange kinetic energy without continuously injecting gas. A breaking
// parcel starts with a bright skin and leaves a diffuse cloud of bubbles.
struct Entrained {F coverage,cloud;};
inline Entrained offshoreAir(const Frame& frame,const SeaState& sea,F spread,F depth,F lake){
    if(!frame.sea.weather.active)return {F(0),F(0)};
    // Offshore foam is concentrated on the approaching face of
    // breaking crests. Its mean optical coverage survives the point
    // where individual white horses disappear into the pixel cone.
    F wind=smooth(.54f,8.94f,sea.energy);
    F exposure=smooth(1.34f,6.34f,depth);
    F active=exposure*wind;
    F extent=smooth(2.816f,.467f,spread);
    const bool shear=ShorePatch::policy()&32;
    F legacy=active*(.0028f+.023f*wind+.011f*sea.windFraction);
    // Resolved carrier variance, normalized by the saturated height of
    // the sea state. Breaking combines convergent height and forward
    // slope, hence the second moment in the unresolvable coverage.
    F e=.126f*sq(sea.energy),energy=e/(1.f+e);
    F shortSea=sat(sea.windFraction);
    F mean=shear?sel(lake>0.f,legacy,active*sq(energy)*(.0046f+.039f*shortSea)):legacy;
    F whitecaps=mean;
    F mixed=active*(.039f+.157f*wind+.125f*shortSea);
    F remainder=active*energy*(.011f+.049f*shortSea);
    F cloud=shear?sel(lake>0.f,sea.breaking,mixed+remainder):sea.breaking;
    if(any((extent>0)&(active>0))){
        V parcel=sea.parcel+sea.gradient*(.051f*smooth(.28f,.027f,spread));
        F crest=froth(frame,9,parcel,spread);
        F beds=froth(frame,10,parcel,spread);
        F holes=froth(frame,11,parcel,spread);
        F curl=froth(frame,12,parcel,spread);
        F spray=froth(frame,13,parcel,spread);
        F grain=froth(frame,14,parcel,spread);
        F sheet=.157f*crest+.491f*beds+.54f*holes+.38f*curl;
        F pattern=.413f*curl+.793f*spray+.814f*grain;
        F fade=smooth(.661f,.043f,spread);
        F coverage;
        if(shear){
            // Convergence can entrain air. Axial texture on its own
            // cannot. Vent old foam away from a moving breaking crest.
            F compression=smooth(.038f,.193f,sea.compression);
            F concentrated=smooth(.53f,.94f,sea.breaking)*compression;
            F survive=.18f*sq(sea.depleted)*smooth(.21f,.80f,sea.breaking+sheet);
            F patches=sat(concentrated*(.62f+.42f*sheet)+survive);
            F agitation=patches+(.25f*pattern+.36f*sheet)*sqrtF(patches);
            F holes=smooth(.36f,.81f,agitation);
            F ribs=smooth(.019f,.0f,absF(.81f*patches+pattern-.11f));
            F optical=sat(.071f*patches+.695f*holes+.29f*patches*ribs*fade);
            coverage=active*sat(optical*(.76f+.15f*wind+.13f*sheet));
            // The same exposed frontal patch feeds the subsurface cloud.
            // Small bubbles survive long enough to mix between crests.
            F supplied=active*sat(.46f*patches+.41f*survive+.07f*optical);
            cloud=sel(lake>0.f,cloud,mixed+mix(remainder,supplied,extent));
            // As the cell stops resolving the pores, clipping the mean
            // foam film would lose their integrated optical cross section.
            F pores=.553f*smooth(.074f,1.12f,spread);
            coverage=sel(lake>0.f,coverage,coverage+(1.f-coverage)*(pores*mean));
        }else{
            F compact=sea.breaking*(.553f+sheet)+.216f*sheet;
            F residue=sea.depleted*(.39f+.441f*sheet+.266f*holes)+.073f*sheet;
            F air=sat(compact+.304f*residue);
            F combined=air+.284f*pattern;
            F live=smooth(.312f,.926f,combined);
            F thin=smooth(.18f,.739f,pattern+.7f*residue);
            F dead=thin*residue*(1.f-.7f*live);
            F white=sat(.67f*live+.224f*sq(air)+.251f*dead);
            coverage=active*sat(white*(.224f+.411f*wind+.103f*sheet)*
                (1.f+fade*(.584f*pattern-.153f*holes)));
        }
        whitecaps=mix(mean,coverage,extent);
    }
    return {whitecaps,cloud};
}
// An unresolved facet reflects irradiance from a finite cone. Use the
// same two transmitted spectral beams as the submerged rock and foam.
// The direction of each crest is fixed in the world by the C0 sea state.
using skylight::WaterLobe;
struct SeaGlint {
    V normal,direction,path;
    F total;
    // The projected pixel sees many facets, even where one resolved
    // crest tilts away. Test the wind shadow on the mean water plane,
    // keeping the crest gradient in the density of reflecting facets.
    static inline int facets(){
        static const int mode=[](){
            const char* s="2";
            return s&&(s[0]=='1'||s[0]=='2')&&!s[1]?s[0]-'0':0;
        }();
        return mode;
    }
    F incidence,base,along,across,weight,pixelPower;
    SeaGlint(V n,V wave,V d,F cosine,F nv,const SeaState& sea,F angular)
        :normal(wave),path(d),incidence(cosine),base(nv){
        // The two horizontal moments are energy-weighted propagation.
        // Leave incoherent, mixed or polar wave trains isotropic. The
        // difference of Cox and Munk slope variances gives the excess
        // along the dominant train without changing their sum.
        F east=sea.east,north=sea.north;
        F c2=sq(n.x)+sq(n.z);
        F inv=1.f/sqrtF(hi(1.e-12f,c2));
        V course=V((east*n.z-north*n.x*n.y)*inv,north*c2*inv,
                   (-east*n.x-north*n.z*n.y)*inv);
        direction=course-wave*dot(course,wave);
        F speed=lo(20.f,sqrtF(46.7f*hi(0.f,sea.energy)));
        F spread=hi(0.f,(.00124f*speed-.003f)/(.00508f*speed+.003f));
        // The moment components were quantized independently.
        F norm2=dot(direction,direction);
        spread=spread/hi(1.f,norm2);
        F excess=spread*norm2;
        F twice=hi(.00016f,2.f*sea.variance);
        total=hi(twice,.003f+.00512f*speed);
        across=twice*(1.f-excess);
        along=twice*(1.f+excess);
        weight=2.f*twice*spread;
        // A uniform circular emitter contributes radius^2/4 on each
        // axis and a square detector contributes pixel pitch^2/12.
        pixelPower=sq(angular)*(1.f/6.f);
    }
    static inline F gaussian(F x){
        // Symmetric Pade approximation of exp(-x/16) to the 16th power.
        F t=1.f+x*(1.f/32.f)+sq(x)*(1.f/3072.f);
        return pow16(1.f-(x*(1.f/16.f))/t);
    }
    // Integral of positive projected area for the unresolved slopes.
    // Use the same Gaussian approximation as shadow(), extended to
    // negative means so a crest never erases all sunlit facets at once.
    static inline F projected(F m,F variance){
        F width=sqrtF(hi(1.e-10f,variance)),x=absF(m)/width;
        F area=width*(1.f+x*(2.276f+2.577f*x))/(3.535f+2.181f*x);
        return hi(0.f,sel(x>1.6f,absF(m),hi(absF(m),area))+lo(0.f,m));
    }
    static inline F shadow(F m,F s){
        // Directional Gaussian Smith masking, matched to a projected
        // area of one at normal incidence. The limiting slope is 1.6.
        F a=lo(1.6f,m/sqrtF(hi(.0000001f,s)));
        return sat((a*(3.535f+2.181f*a))/(1.f+a*(2.276f+2.577f*a)));
    }
    template<bool facets=false,class Angular=float> inline F moment(V light,Angular radius,V tilt=V(0))const{
        F ci=sat(dot(normal,light)),co=incidence;
        V h=light-path;
        F p=dot(normal,h),p2=sq(p);
        V slope=h-normal*p;
        // The required half-vector has tangent slope h_t/p. A resolved
        // water elevation gradient g tilts the mean normal by -g.
        if constexpr(facets)slope=slope+tilt*p;
        F r2=dot(slope,slope);
        F aperture=radius*radius*.5f+pixelPower;
        F x=along*p2+aperture,y=across*p2+aperture;
        // Project the stellar disc onto the tangent plane. Its narrow
        // axis contracts at grazing incidence. The rank-one downdate
        // below retains the orthogonal (wide) direction.
        auto admitted=(ci>0.f)&(co>0.f)&(r2<24.f*x);
        if(!any(admitted))return 0;
        V tangent=light-normal*ci;
        F z2=sat(dot(tangent,tangent));
        F sz=dot(slope,tangent),da=dot(direction,slope),dz=dot(direction,tangent);
        F k=p2*weight;
        F determinant=hi(1.e-25f,x*y-aperture*(x*z2-k*sq(dz)));
        F rank=x*r2-k*sq(da)-aperture*(r2*z2-sq(sz));
        F exponent=lo(24.f,hi(0.f,rank/determinant));
        F q=facets?dot(h,h):sq(p)+r2;
        F density=(sq(q)*gaussian(exponent))/(hi(1.e-12f,p2)*sqrtF(determinant));
        // Exact unpolarized air/water Fresnel at the reflecting facet.
        F a=.5f*sqrtF(q),b=sqrtF(.4375f+.5625f*sq(a));
        F fresnel=.5f*(sq((.75f*a-b)/(.75f*a+b))+sq((a-.75f*b)/(a+.75f*b)));
        F gi,go;
        if constexpr(facets){
            gi=shadow(ci,total*(1.f-sq(ci)));
            go=shadow(co,total*(1.f-sq(co)));
            if(SeaGlint::facets()==2){
                // Incidence and emergence project the unresolved slopes
                // differently. Limit the visible area at each end by
                // the ratio of level to crest-facing projected area.
                auto fraction=[&](V ray,F cosine){
                    F variance=across*sat(1.f-sq(cosine))+weight*sq(dot(ray,direction));
                    F mean=cosine-dot(ray,tilt);
                    return sat(projected(cosine,variance)/hi(1.e-8f,projected(mean,variance)));
                };
                gi=gi*(fraction(light,ci)*fraction(V(0)-path,co));
            }
        }else{
            gi=shadow(ci,across*(1.f-sq(ci))+weight*sq(dz));
            go=shadow(co,across*(1.f-sq(co))+weight*sq(da-dz));
        }
        F support=hi(.00001f,hi(co,base));
        // The sensor measures pi times outgoing radiance. The pi in
        // the normalized density therefore cancels the irradiance unit.
        return mask(density*fresnel*(.25f*gi*go)/support,admitted);
    }
    template<bool facets=false,class Angular=float> inline F disc(V light,Angular radius,V tilt=V(0))const{
        F ci=dot(light,normal);
        if(!any((ci> -radius)&(incidence>0.f)))return 0;
        F center=moment<facets>(light,radius,tilt);
        // When the long projected axis spans several facet widths, a
        // single Gaussian overstates the central peak of a circular cap.
        // Match the disc's radial fourth moment with six shifted cones.
        F p=ci+incidence;
        F extra=sq(radius);
        F concentration=extra/hi(1.e-13f,across*sq(p)+pixelPower);
        if(!any(concentration>.19f))return center;
        V h=light-path;
        V r=h-normal*p;
        if constexpr(facets)r=r+tilt*p;
        F edge=dot(r,r)/hi(1.e-15f,along*sq(p)+extra+pixelPower);
        F blend=smooth(.19f,.86f,concentration)*smooth(14.f,8.f,edge);
        blend=mask(blend,(ci> -radius)&(incidence>0.f));
        if(!any(blend>0.f))return center;
        V a=cross(light,normal);
        a=a*(1.f/sqrtF(hi(1.e-8f,dot(a,a))));
        V b=cross(light,a);
        // Radius^4=1/6 and residual variance=1/4-1/(2 sqrt(6)).
        Angular offset=radius*.6389431042f;
        V axis=light*(1.f-.5f*offset*offset);
        V u=a*offset,v=b*(offset*.866025404f);
        Angular sub=radius*.42837299f;
        F sum=0;
        #pragma GCC unroll 1
        for(V delta:{u,u*.5f+v,u*.5f-v}){
            sum=sum+moment<facets>(axis+delta,sub,tilt)+moment<facets>(axis-delta,sub,tilt);
        }
        return sel(blend>0.f,mix(center,sum*(1.f/6.f),blend),center);
    }
};
inline V marineGlint(const Incident& field,V n,V wave,V d,F angle,F nv,
                     const SeaState& sea,F aperture,F area,F gain,F compression){
    bool first=any((area>0.f)&(field.primary.x+field.primary.y+field.primary.z>0.f));
    bool other=any((area>0.f)&(field.secondary.x+field.secondary.y+field.secondary.z>0.f));
    if(!first&&!other)return V(0);
    if(SeaGlint::facets()){
        // Short-wave slope power tracks the local compression of the
        // crest. Leave the unresolved wind energy in the masking term.
        SeaState facets=sea;
        facets.variance=sea.variance*compression;
        SeaGlint response(n,n,d,nv,nv,facets,aperture);
        V tilt=sea.gradient*gain;
        if(SeaGlint::facets()==2){
            // A resolved plane is sufficient for steep paths. Move to
            // the wind envelope only when both projected cosines are
            // within a slope width of the mean horizon.
            SeaGlint original(n,wave,d,angle,nv,sea,aperture);
            auto lobe=[&](V light,float radius){
                F ci=sat(dot(n,light));
                F vi=sq(ci)/hi(1.e-7f,response.total*(1.f-sq(ci)));
                F vo=sq(nv)/hi(1.e-7f,response.total*(1.f-sq(nv)));
                F weight=smooth(1.f,.25f,hi(vi,vo));
                if(!any(weight>0.f))return original.disc(light,radius);
                F edited=response.disc<true>(light,radius,tilt);
                if(!any(weight<1.f))return edited;
                F classic=original.disc(light,radius);
                return sel(weight>0.f,sel(weight<1.f,mix(classic,edited,weight),edited),classic);
            };
            V mixed(0);
            if(first)mixed=field.primary*lobe(key(),shadeworld::sourceRadius());
            if(other)mixed=mixed+field.secondary*lobe(sunlight(),shadeworld::sourceRadius(1));
            return mixed;
        }
        V power(0);
        if(first)power=field.primary*response.disc<true>(key(),shadeworld::sourceRadius(),tilt);
        if(other)power=power+field.secondary*response.disc<true>(sunlight(),shadeworld::sourceRadius(1),tilt);
        return power;
    }
    SeaGlint response(n,wave,d,angle,nv,sea,aperture);
    V power(0);
    if(first)power=field.primary*response.disc(key(),shadeworld::sourceRadius());
    if(other)power=power+field.secondary*response.disc(sunlight(),shadeworld::sourceRadius(1));
    return power;
}
// Close by, the sun's path on the water is made of single facets that
// flash and go out. Cells fixed to the water, about two pixels wide,
// take turns. The mean over cells and time is one at every distance,
// so the path keeps its light. Two cell sizes blend, none pops.
inline F sparkle(const Frame& f,V p,F pixel,F strength){
    const F loose=smooth(.5f,.06f,pixel)*smooth(.0004f,.004f,strength);
    if(!any(loose>0.f))return F(1.f);
    // The brighter the path and the wider the pixel, the more facets
    // shine at once and the calmer is their sum.
    const F share=sat(.035f+.16f*strength+1.1f*pixel);
    const double beat=f.riverTime*2.7,whole=std::floor(beat);
    const float part=float(beat-whole);
    const int cycle=int(std::fmod(whole,65536.));
    const F want=2.f*pixel;
    F left(1.f),shown(0.f);
    for(int l=0;l<8;l++){
        const int at=11+l/2,split=1+(l&1);
        const auto& layer=f.layers[at];
        const float size=layer.wavelengthMeters/float(split);
        const float next=l==7?0.f:(l&1)?f.layers[at+1].wavelengthMeters:.5f*size;
        const F finer=l==7?F(0.f):sat((size-want)*(1.f/(size-next)));
        const F weight=left-finer;left=finer;
        if(!any((weight>0.f)&(loose>0.f)))continue;
        const F warp(0.f-f.layers[at-1].origin);
        const F u=dot(V(layer.axisU),p)+layer.phaseX+.391f*warp;
        const F v=dot(V(layer.axisV),p)+layer.phaseY-.277f*warp;
        const F w=dot(V(layer.axisW),p)+layer.phaseZ+.197f*warp;
        const F i=floorF(u),j=floorF(v),k=floorF(w);
        const float cut=float(split);
        const F x=(u-i)*cut,y=(v-j)*cut,z=(w-k)*cut;
        const F a=floorF(x),b=floorF(y),c=floorF(z);
        I cell=addi(addi(muli(toI(i),pitchX),muli(toI(j),pitchY)),addi(muli(toI(k),pitchZ),ivec(layer.salt)));
        cell=addi(cell,muli(toI(a+2.f*b+4.f*c+8.f*cut),0x3b9aca07));
        const F spot=smooth(.5f,.15f,sqrtF(sq(x-a-.5f)+sq(y-b-.5f)+sq(z-c-.5f)));
        const F phase=::peri::rand(cell)+part,turn=floorF(phase),age=phase-turn;
        const F draw=::peri::rand(addi(muli(cell,0x2545f491),muli(addi(toI(turn),ivec(cycle)),0x1b873593)));
        shown=shown+weight*mask(spot*smooth(0.f,.25f,age)*smooth(1.f,.5f,age),draw<share);
    }
    // Mean of the spot in its cell .169, of the pulse .625.
    return mix(F(1.f),shown*(1.f/(.169f*.625f))/share,loose);
}
// Use the measured angular extent of the visible planets and rings.
// Their ground illumination includes a diffuse visibility allowance.
// Specular reflection uses the unobscured, weather-filtered energy.
__attribute__((noinline)) inline V worldGlint(const Incident& field,V n,V wave,V d,F angle,F nv,const SeaState& sea,F aperture,F area){
    V sum(0);
    const SeaGlint response(n,wave,d,angle,nv,sea,aperture);
    const F kept=hi(.14f,foliage::NightBudget::share(V(0),foliage::NightBudget::dark(n)));
    const F rest=hi(1.e-12f,field.white.y*field.white.y);
    for(unsigned bits=field.worlds.mask;bits;bits&=bits-1){
        const auto& body=field.worlds.disc[__builtin_ctz(bits)];
        const F size2=dot(body.axis,body.axis);
        const F relative=body.energy.y/rest;
        const auto seen=(area>0.f)&(size2>.25f)&(relative>.002f);
        if(!any(seen))continue;
        const V aim=body.axis*(1.f/sqrtF(hi(1.e-6f,size2)));
        const F radius=lo(.45f,1.1547f*sqrtF(hi(1.e-10f,body.variance)));
        const F power=mask(response.disc(aim,radius),seen);
        sum=sum+body.energy*((power/kept)*smooth(.002f,.008f,relative));
    }
    return sum;
}
struct LightAperture {
    std::array<F,2> transmission{F(1),F(1)};
    Surroundings water{};
    F skyClosure=0.f;
};
#include "lake-breaker.hpp"
inline V lakePath(const Frame& f,const Intersection& hit,V d,V n,V wave,V slope,F depth,F angle,F pixel,V entry,F pigment,
             const Incident& illuminant,const climate::Air& air,F height,F wet,F exposure,F relief,F variance,F period);
// Two positive ordinates for the vertical slice of a rough reflected
// cone. Its local projected measure is z exp(-.5 (z-t)^2) dz, z > 0.
// Store shifts from the centre so a narrow cone still follows the wave.
struct ShoreAngular {
    static constexpr int bins=128;
    float lower[bins+1],upper[bins+1],fraction[bins+1];
    ShoreAngular(){
        for(int i=0;i<=bins;i++){
            double t=i*.125-4.;
            double i0=.5*std::erfc(-t*.7071067811865475);
            double i1=t*i0+.3989422804014327*std::exp(-.5*t*t);
            // Consecutive positive half moments, integrated by parts.
            double i2=t*i1+i0,i3=t*i2+2.*i1,i4=t*i3+3.*i2;
            double a=i2/i1,v=i3/i1-a*a;
            double b=(i4/i1-2.*a*(i3/i1)+a*a*a)/v;
            double radius=std::sqrt(.25*(a-b)*(a-b)+v);
            lower[i]=float(.5*(a+b)-radius-t);
            upper[i]=float(.5*(a+b)+radius-t);
            fraction[i]=float(.5+.25*(a-b)/radius);
        }
    }
    inline void cone(F center,F spread,F& low,F& high,F& blend)const{
        F sigma=sqrtF(hi(1.e-10f,spread));
        F p=lo(hi(32.f+center*(8.f/sigma),0.f),float(bins));
        F base=lo(float(bins-1),floorF(p));
        auto sample=[&](const float* data){
            return mix(Horizon::gather(data,base),Horizon::gather(data,base+1.f),p-base);
        };
        F mid=hi(center,-4.f*sigma);
        low=mid+sigma*sample(lower);
        high=mid+sigma*sample(upper);
        blend=sample(fraction);
    }
};
struct Sea {V water;F shore,height,wet,routed=-1.f;};
// A weakly moving lower reach shares an aerated column with
// its lake. The available storage grows only over the mapped
// section. Reduce that exchange in a swift jet by 1/(1+Fr^2).
// The unresolved stirring height saturates below a metre.
// This weights light only. It never changes hydraulic head.
inline F freeSurface(F head,F storage,F occupied,V velocity){
    F gravity=9.81f*storage;
    F retained=gravity/hi(.001f,gravity+dot(velocity,velocity));
    F column=storage/(storage+1.f)*sat(occupied*2.f);
    F coupling=.15f+column*.82f*retained;
    F h=sat((head-.00390625f)/(coupling-.00390625f));
    return sel(column>0.f,sq(h)*(3.f-2.f*h),smooth(1.f/256.f,.15f,head));
}
// An inland pixel can span dry ridges and a single spill surface.
// Integrate the same occupancy chart seen by the pressure solver. A ray
// through the dry part can still see water elsewhere in the aperture.
// Keep distinct stages, marine shores and flowing channels on their own path.
struct LakeArea {F head,area;};
inline LakeArea lakeArea(V n,V d,F pixel,float radius,F head,F bed,F span,F stream){
    const LakeArea point{head,F(1.f)};
    const auto& map=basin::levels();
    if(!map.n||!basin::lakeShore)return point;
    const F mu=hi(.092f,-dot(n,d));
    const F width=pixel/radius;
    // Mean plate pitch is sqrt(4*pi)/N radians. Retain the exact
    // hydraulic contour while the aperture resolves its .15 margin.
    const F cells=width*(float(map.n)*.282094792f)/sqrtF(mu);
    if(!any(cells>.15f))return point;
    const F blend=smooth(.15f,1.f,cells)*smooth(0.f,1.f,(bed-2.6f-span)/span);
    const auto use=(blend>0.f)&~(stream>0.f)&(dot(n,d)<0.f);
    if(!any(use))return point;
    // Project the centre and the twelve face diagonals along the ray.
    // 8 of 13 points contribute on each axis. A step sqrt(13/96)
    // gives the square pixel's second moment of 1/12 on both screen axes.
    const V skew=d*(1.f/mu);
    F stage=head,area(0.f),conflict(0.f);
    auto tap=[&](V axis){
        const V p=n+(axis+skew*dot(n,axis))*(width*.367990036f);
        const F half=.5f*map.n;
        const F scale=half/hi(.5f,absF(p.x)+absF(p.y)+absF(p.z));
        const F t=hi(0.f,-p.y);
        auto coord=[&](F a){return half+.5f+(a+sel(a<0.f,-t,t))*scale;};
        const F x=coord(p.x),y=coord(p.z);
        const F i=lo(float(map.n),hi(0.f,floorF(x))),j=lo(float(map.n),hi(0.f,floorF(y)));
        const I at=addi(toI(i),muli(toI(j),map.width));
        basin::Section q;
        basin::gather<false>(q,at,x-i,y-j,1.f,V(0),V(0),V(0));
        const F part=smooth(0.f,.30f,q.cover);
        const auto wet=(part>0.f)&(q.level>0.f);
        // A lake below its brim does not fill its chart: the ray itself decides there.
        conflict=hi(conflict,mask(F(1.f),wet&((q.level<q.stage-.125f)|((stage>0.f)&(absF(stage-q.level)>.125f)))));
        stage=sel(wet,q.level,stage);
        area=area+mask(part,wet);
    };
    tap(V(0));
    for(int i=-1;i<=1;i+=2)for(int j=-1;j<=1;j+=2){
        F x{float(i)},y{float(j)};
        tap(V(x,y,0));tap(V(x,0,y));tap(V(0,x,y));
    }
    const F fraction=sat(mix(mask(F(1.f),head>0.f),area*(1.f/13.f),blend));
    const auto active=use&(conflict<.5f)&(stage>0.f)&(stage+span+.73f>bed);
    return {sel(active,stage,head),sel(active,fraction,1.f)};
}
IN_WATER Sea traceSea(const Frame& frame,const Intersection& incident,V d,V ng,V g,F pixel,
                    F slopeMeters,F direct,F visibility,F terminator,F grain,const Horizon* horizon,
                    const climate::Air& air,const stormfilm::Coat& coat={},F amberVisibility=-1,Surroundings district={},F clearSky=-1,
                    const foliage::Field* illumination=nullptr)
#ifdef PART_WATER
{
    auto hit=incident;
    auto& s=hit.field;
    F h=frame.level+s.raw;
    // The survey stores this local datum before rounding the
    // geocentric height. Preserve that residual in the inland aperture.
    F delta=sel(s.lake>0.f,s.raw-(frame.low+s.lake),(frame.level-7790.f-s.lake)+s.raw);
    // The sample variance already contains all unresolved slopes. Only
    // resolved relief contributes a second time through the Jacobian of
    // the pixel cone. Charging subpixel sand grit across a 30 km cone
    // would give kilometre-tall beaches and dissolve whole continents.
    delta=delta-shoal::sounding(frame,s);
    F tangent=dot(d,g)/hi(.092f,absF(dot(hit.up,d)));
    F physical=sqrtF(.41666667f*sq(pixel)*(dot(g,g)+sq(tangent)));
    F scatter=mix(slopeMeters,physical,smooth(.58f,31.f,pixel));
    F span=hi(.017f,sqrtF(5*s.heightVariance+sq(scatter)));
    const LakeArea lake=lakeArea(hit.up,d,pixel,frame.r,s.lake,delta+s.lake,span,s.riverWet+s.riverCover);
    // Only this optical copy sees the contributing spill level.
    delta=delta-(lake.head-s.lake);s.lake=lake.head;
    F wet=smooth(1.19f,.03f,delta+.043f*grain);
    if(wetEdge()&&any((delta<1.3f)|(s.riverCover>0.f))){
        // Waves wet the ground some hands high and the soil draws the water a little further; above that it dries within a step. The band is uneven, for the ground is.
        // Where it is thinner than a pixel, the pixel gets its share of the band.
        const V fall_=s.bedGradient-hit.up*dot(hit.up,s.bedGradient);const F steep_=len(fall_),half_=.6f*pixel*steep_+.05f;
        const F rough_=froth(frame,10,hit.dp,pixel)+.7f*froth(frame,12,hit.dp,pixel);
        const F rim_=ease(sat(.5f+.5f*(.20f-hi(0.f,delta)-.09f*rough_)/half_))*lo(1.f,.20f/half_+.2f)*footShare(hi(0.f,delta),fall_,2.5f);
        const F bank_=s.riverCover*ease(sat(.5f+(.9f-s.margin-.5f*rough_)/(1.2f+1.2f*pixel)))*smooth(-3.f,0.f,s.margin)*lo(1.f,1.8f/hi(.001f,pixel));
        wet=hi(.35f*wet,hi(mask(rim_,delta<1.3f),bank_));
    }
    if(!any((delta<span+.73f)|((s.far.coarse>0.f)&(s.far.land<1.f)))){      // a wide footprint on an islet holds water too
        F land=1.f,current=-1.f;
        shoal::mouth(frame,s,land,current);
        return {V(0),land,h,wet,current};
    }
    V n=hit.up,k=key();
    F nv=sat(-dot(n,d)),kd=dot(n,k);
    Anchorage wall;
    if(frame.boundary)wall=frame.boundary.sample(frame.boundary.data,d*(hit.t*1.e6f),pixel);
    const auto* sheet=frame.waterSheet;
    F porous=smooth(.66f,.12f,delta);
    F cover=sheet?mask(sheet->influence(hit.dp),s.lake<.1f)*porous:F(0);
    const auto* lens=frame.waterWindow;
    F aperture=lens?mask(lens->influence(hit.dp),s.lake<.1f):F(0);
    F focus=lens?aperture*porous:F(0);
    if(sheet&&lens){
        // Both samplers represent one surface. Apply the wet fraction
        // once to their union. The later lens pass retains (1-focus)
        // of this sheet, including the shared dry fraction.
        cover=cover*((1.f-aperture)/hi(1.e-10f,1.f-focus));
    }
    F resolved=lens?mix(cover,F(1),focus):cover;
    auto sea=spectrum(frame,hit,d,pixel,nv,frame.boundary?&wall:nullptr,resolved);
    if(any((s.riverCover>0.f)&(s.lake<.0000001f))){      // Swell breaks before the mouth: in the bed of a river the sea only rises and falls, under the ripples of the wind.
        const F calm=1.f-mask(.95f*sat(1.3f*s.riverCover),s.lake<.0000001f);
        sea.gradient=sea.gradient*calm;sea.trainSlope=sea.trainSlope*calm;sea.height=sea.height*calm;sea.compression=sea.compression*calm;sea.breaking=sea.breaking*calm;sea.depleted=sea.depleted*calm;
        sea.energy=sea.energy*calm;sea.shoreEnergy=sea.shoreEnergy*calm;sea.shoreFoam=sea.shoreFoam*calm;sea.shoreSurge=sea.shoreSurge*calm;sea.shoreSurging=sea.shoreSurging*calm;sea.shoreShare=sea.shoreShare*calm;
    }
    sea.gradient=sea.gradient+wall.wakeGradient;
    sea.height=sea.height+wall.wake;
    F stir_(0.f);
    if(lakeWaves()&&any(s.lake>0.f)){
        // Wind comes in gusts and waves in groups: the long train swells and dies within some lengths, the short crossing waves follow the gusts, and between them the water lies smooth.
        const F far_=pixel/hi(.02f,nv);stir_=froth(frame,8,hit.dp,far_)+.8f*froth(frame,7,hit.dp,far_)+.6f*froth(frame,9,hit.dp,far_);const F gust=.5f+.5f*stir_/sqrtF(.35f+sq(stir_));
        const F group=smooth(-.40f,.45f,froth(frame,9,sea.parcel,far_)+.7f*froth(frame,10,sea.parcel,far_));
        const F long_=.22f+.95f*group*(.35f+.65f*gust),cross_=.35f+1.15f*gust;
        const V train_=sea.trainSlope*long_,rest_=(sea.gradient-sea.trainSlope)*cross_;
        const auto inland=s.lake>0.f;
        sea.gradient=sel(inland,train_+rest_,sea.gradient);sea.trainSlope=sel(inland,train_,sea.trainSlope);
        sea.hidden=sel(inland,sea.hidden*cross_,sea.hidden);sea.hiddenPower=sel(inland,sea.hiddenPower*sq(cross_),sea.hiddenPower);
        sea.height=sel(inland,sea.height*long_,sea.height);sea.compression=sel(inland,sea.compression*long_,sea.compression);
        const F whole_=lo(1.f,sq(long_));sea.breaking=sel(inland,sea.breaking*whole_,sea.breaking);sea.depleted=sel(inland,sea.depleted*whole_,sea.depleted);
        sea.variance=sel(inland,sea.variance*(.30f+.95f*gust),sea.variance);
    }
    V residual=sea.gradient-sea.trainSlope-wall.wakeGradient;
    if(any((s.lake<.0000001f)&(sea.open<1.f))){
        // The wind touches down in patches: ruffled water beside smooth
        // water. One factor for the slopes and for the rest of the lobe,
        // so a patch looks the same whether its ripples are resolved.
        const auto salt=s.lake<.0000001f;const F far_=pixel/hi(.02f,nv);
        const F air_=froth(frame,9,sea.parcel,far_)+.8f*froth(frame,8,sea.parcel,far_)+.5f*froth(frame,10,sea.parcel,far_);
        const F breath=mix(.96f+.42f*air_/sqrtF(1.f+sq(air_)),F(1.f),sea.open);      // soft: the edges of a gust are hundreds of metres wide, no line on the water
        residual=sel(salt,residual*breath,residual);
        sea.hidden=sel(salt,sea.hidden*breath,sea.hidden);sea.hiddenPower=sel(salt,sea.hiddenPower*sq(breath),sea.hiddenPower);
        sea.gradient=sel(salt,sea.trainSlope+wall.wakeGradient+residual,sea.gradient);
        sea.variance=sel(salt,hi(.000118f,mix(F(.9f),F(1.f),sea.open)*sea.variance*sq(breath)),sea.variance);
    }
    if(frame.boundary&&any(wall.beside>0.f))sea.gradient=sea.gradient*(1.f-.5f*sq(wall.beside));      // no water runs through a wall: waves flatten towards it. The same in all directions, for the nearest side changes from one point to the next at every corner
    F depthFade=smooth(2.86f,.215f,absF(delta));
    F rise=sea.height*(1+.42f*depthFade);
    F forced=0,velocity=0,white=0,runup=0,offset=0;
    V front(0);
    if(any(pixel<4.23f)){
        forced=mask(runout(frame,delta,pixel/hi(.141f,nv)),s.lake<.1f);
        if(any(forced>0.f)){
            const auto* chart=horizon?horizon->breakers.get():nullptr;
            const auto wave=lens?lens->breaker(frame,chart,hit.dp,n,delta,s.bedGradient,aperture):
                                 coastal::on()?shoal::Wave{sea.shoreSurge*smooth(-1.25f,-.22f,delta),sea.shoreSurging*smooth(-1.25f,-.22f,delta),V(0)}:surf(frame,chart,hit.dp,n,delta,s.bedGradient);
            F tall=wave.height,rate=wave.velocity;
            F climbing=smooth(-.039f,.483f,rate);
            F stretching=smooth(.031f,.271f,tall+.131f*rate);
            F crest=smooth(.046f,.347f,tall+.186f*rate);
            F loss=smooth(-1.83f,-.187f,delta+.191f*rise);
            F launch=crest*loss;
            F aeration=smooth(.041f,.412f,absF(rate)+.214f*absF(tall));
            white=forced*sat(launch*(.481f+.514f*climbing)+.174f*stretching*loss*aeration);
            runup=forced*(.413f*climbing+.587f*stretching);
            velocity=rate;
            offset=(hi(delta,tall)-hi(0,delta))*forced*smooth(.04f,.193f,nv)*smooth(.658f,.082f,delta);
            V incline=wave.gradient;
            front=incline*(-1.f/sqrtF(.003f+dot(incline,incline)));
            F previous=.717f*tall-.494f*rate;
            if(district.front)district.front->receive(tall,previous,forced);
            F retained=smooth(.107f,-.051f,delta-hi(previous,tall)+.017f*grain);
            wet=mix(wet,sat(.73f*smooth(.782f,-.176f,delta)+.414f*retained),forced);
            if(coastal::on())rise=rise+tall*forced;
            else{
            rise=mix(rise,tall+rise*(.381f+.193f*(1.f-loss)),forced);
            sea.gradient=mix(sea.gradient,incline+sea.gradient*(1.197f-.199f*loss),forced);
            }
            sea.compression=sea.compression+.106f*forced*crest;
        }
    }
    if(foamReach())wet=wet*mix(F(1),footShare(hi(0.f,delta),s.bedGradient-n*dot(n,s.bedGradient),7.f),mask(smooth(.05f,.0f,s.riverWet),s.lake<.1f));
    rise=lo(coastal::on()?2.6f:.727f,rise);
    F plunging=0;
    if(sheet){
        if(any(cover>0)){
            const auto v=sheet->sample(hit.dp,n);
            // The geometric swell already displaced this intersection.
            // Retain optical waves below the resolved grid spacing.
            sea.gradient=mix(sea.gradient,v.slope+residual,cover);
            rise=mix(rise,v.base,cover);
            offset=mix(offset,v.base-hi(0,delta),cover);
            velocity=mix(velocity,v.rise,cover);
            plunging=cover*v.air;
        }
    }
    if(lens&&any(focus>0.f)){
        const auto v=lens->water.sample(hit.dp-V(lens->offset),n);
        sea.gradient=mix(sea.gradient,v.slope+residual,focus);
        rise=mix(rise,v.base,focus);
        offset=mix(offset,v.base-hi(0,delta),focus);
        velocity=mix(velocity,v.rise,focus);
        plunging=mix(plunging,v.air,focus);
    }
    // A displaced pressure window replaces the earlier sheet's air
    // reservoir over the same fraction as its elevation and velocity.
    white=hi(white,plunging);
    F elevation=(delta-rise)/span;
    F shore=smooth(-1,1,elevation);
    if(isles::on())shore=mix(shore,s.far.land,s.far.coarse);      // from far away: the share of the footprint that is land
    F moment=.1875f*span*sq(sat(1-sq(elevation)));
    F depth=hi(0,rise-delta+moment/hi(.00001f,1-shore));
    if(isles::on())depth=mix(depth,s.far.depth,s.far.coarse*s.far.wet);
    // The survey fraction multiplies both wet area and its first
    // moment. Conditional lake depth is unchanged. The dry remainder
    // carries no wetting from the lake.
    if(any(lake.area<1.f)){
        const F dry=shore;
        shore=sel(lake.area<1.f,1.f-lake.area*(1.f-dry),dry);
        moment=moment*lake.area;
        wet=sel(lake.area<1.f,wet*lake.area*dry/hi(.00001f,shore),wet);
    }
    h=h+moment/hi(.00001f,shore);
    F routed=-1.f;
    // Breakers depend on the complete depth distribution. If part
    // of a submerged channel opens below a wet shoreline, keep both
    // conditional apertures until the wave-energy solve.
    F upperEdge=elevation,upperShore=shore;
    F buried=0.f,lowerEdge=0.f,lowerShore=1.f;
    F head=s.bed-(frame.low+s.lake);
    auto inlet=(s.lake>0.f)&(s.riverWet>0.f)&((shore<1.f)|(head<1.f));
    if(any(inlet)){
        // The channel's surface and the bed it covers are distinct.
        // Integrate the same projected height distribution against the
        // translated free surface over the occupied fraction. At a tie
        // the receiving basin already contains the incoming discharge.
        F channel=sat(s.riverWet);
        F pressure=(head-rise)/span;
        F above=smooth(-1.f,1.f,pressure);
        F volume=hi(0.f,s.immersed);
        F stored=volume/hi(.0001f,s.trunk);
        F detached=freeSurface(head,stored,s.trunk,s.stream);
        F free=channel*detached;
        F flying=free*above;
        // A plunge can lose its pressure head before losing its
        // horizontal momentum. Advect its optical load into the
        // already occupied upper water column. This is a partition
        // of the same receiving aperture, never a second surface.
        // Mapped immersion is a wet-area moment. Local depth
        // already includes the local share at confluences.
        F mixedDepth=hi(.012f,s.riverDepth+volume/hi(.0001f,channel));
        V along=s.stream-n*dot(s.stream,n);
        F drive=dot(along,along);
        // Compare mean-square current speed with short gravitational
        // rollers, vertical bubble slip, and orbital agitation. Cap the
        // effective significant height in shallow, depth-limited water.
        F height=lo(.56f*mixedDepth,sea.energy);
        F omega=6.28318530718f/hi(.32f,sea.lakePeriod);
        F orbital=sq(.25f*height)*(sq(omega)+9.80665f/mixedDepth);
        F decay=sq(F(.24f))+.125f*9.80665f*mixedDepth+orbital;
        F mixed=drive/(drive+decay);
        F current=channel*(1.f-detached)*(1.f-shore)*sq(mixed)*(3.f-2.f*mixed);
        F dry=(1.f-free)*shore;
        F occupied=lo(channel,hi(0.f,s.trunk));
        F tie=mask(occupied*(1.f-detached),inlet&(volume>0.f));
        // The airborne displacement tapers at the receiving pool,
        // but the water column below it remains. The complementary
        // flood over the incoming crest reaches the lower sill too.
        F crown=mask(occupied*detached*hi(0.f,1.f-above),inlet&(volume>0.f));
        if(any((tie+crown)>0.f)){
            // At equal water levels a stationary column is lake water.
            // Recompute only the fraction over its lower bed, keeping
            // the dry and transported parts of the aperture disjoint.
            F transport=sq(mixed)*(3.f-2.f*mixed);
            F column=volume/hi(.0001f,occupied);
            F floor=lo(delta,head-column);
            F below=(floor-rise)/span;
            F solid=smooth(-1.f,1.f,below);
            F flooded=tie*hi(0.f,shore-solid);
            dry=hi(0.f,dry-flooded);
            current=current+transport*flooded;
            F basin=tie*(1.f-solid)*(1.f-transport);
            F share=sat(basin/hi(1.e-8f,1.f-dry-(flying+current)));
            // Exact conditional wet depth of the parabolic
            // footprint. Cancel the squared edge factor before
            // division so thinning water remains nonnegative.
            F edge=hi(-1.f,lo(1.f,below));
            F thickness=span*(hi(0.f,-1.f-below)
                       +(.25f*(1.f-edge)*(3.f+edge))/(2.f+edge));
            F overflow=lo(1.f-share,crown/hi(1.e-8f,1.f-dry-(flying+current)));
            F gain=hi(0.f,thickness-depth);
            // The crest itself is under water in this part of
            // the aperture. Move every covered depth sample from
            // the old sill to the new one. Its width is unchanged.
            F additional=delta-floor;
            depth=depth+(share*gain+overflow*additional);
            share=share+overflow;
            // Lake transmission is evaluated from the conditional
            // edge. Invert the depth relation after mixing so
            // unequal apertures retain the same first moment.
            F mean=depth/span;
            F r=lo(1.f,mean);
            F mixedEdge=(3.f-8.f*r)/(1.f+2.f*r+2.f*sqrtF(1.f-r*(1.f-r)));
            F equivalent=sel(mean>1.f,0.f-mean,mixedEdge);
            elevation=sel((share>0.f)&(floor<delta),equivalent,elevation);
            buried=mask(share,floor<delta);
            lowerEdge=below;lowerShore=solid;
            delta=delta+share*(floor-delta);
        }
        F mass=flying+current;
        F area=sat(dry+mass);
        F ratio=mass/hi(1.e-12f,area);
        F center=frame.level+s.bed+.1875f*span*sq(sat(1.f-sq(pressure)))/hi(.00001f,above);
        F attached=7790.f+s.lake+rise;
        F level=mix(attached,center,flying/hi(1.e-12f,mass));
        h=sel(inlet,mix(h,level,ratio),h);
        routed=sel(inlet,ratio,routed);
        shore=sel(inlet,area,shore);
    }
    shoal::mouth(frame,s,shore,routed,sea.energy,n);
    if(!any(shore<1))return {V(0),shore,h,wet,routed};
    F oblique=smooth(.021f,.139f,nv);
    F coastal=coastal::on()?smooth(.9f,.05f,pixel):smooth(.978f,.056f,hit.t*1000.f)*smooth(281.f,43.f,(frame.altitude-7790.f)-s.lake);
    // Where a narrow field still resolves the physical sheet, the
    // pixel and shutter filters below retain its short wind facets.
    if(lens)coastal=hi(coastal,aperture);
    if(any((coastal>0.f)&(s.lake>0.f))){
        // On the sea the waves themselves carry these slopes. Noise that is
        // not the slope of any surface shows as soft level streaks.
        // The narrow glint train follows the resolved atmospheric flow,
        // with finite footprints filtering it into directional roughness.
        V sweep=footprintTravel(frame,d,n,nv,s.lake,1.f/56.f);
        F span=pixel/sqrtF(hi(.064f,nv));
        F track=dot(sweep,sweep);
        auto advected=[&](int i){
            SlopeExposure line(track,frame.layers[i].scale);
            return froth(frame,i,sea.where,span)*line.across;
        };
        F broad=advected(10);
        F sheet=advected(11);
        F band=advected(12);
        V along=V(frame.wind?frame.wind->flow:Vec{.617f,-.13f,.64f});
        along=along-n*dot(n,along);
        V crossflow=cross(n,along);
        float speed=frame.wind?frame.wind->gain:1.f;
        F wavelets=.061f*broad+.079f*sheet+.087f*band;
        F ripple=.077f*sheet-.034f*broad+.091f*band;
        F gust=mask(coastal,s.lake>0.f)*(.371f+.208f*speed);
        sea.gradient=sea.gradient+(along*wavelets+crossflow*ripple)*gust;
    }
    F amplitude=mix((1+.39f*depthFade)*mix(.21f+.79f*oblique,.713f+.309f*oblique,coastal),F(1.f),sea.open);      // the waves of the open sea have the slopes that were measured
    F peak=1+lo(.53f,hi(-.31f,sea.compression*2.7f))*(1.f-sea.open);
    const F crestGain=mask(smooth(.016f,.31f,depth)*smooth(22.f,1.3f,depth)
        *sat(1.f-routed)*smooth(.006f,.21f,sea.energy),s.lake<.0001f);
    F agitation=1.f+(.158f*forced+.076f*coastal+
        crestGain*(.27f+.25f*sat(3.2f*sea.compression)))*(1.f-sea.open);
    if(coat.damp>0.f){sea.gradient=sea.gradient+coat.gradient;sea.variance=sea.variance+coat.variance;}
    V wave=norm(n-sea.gradient*(amplitude*peak*agitation));
    F wildlife=0;
    if(passage::path&&passage::path->event){
        F range=(rise-hi(0,delta)-offset)*nv/(.016f+sq(nv));
        V entry=d*(hit.t*1.e6f-range*smooth(.06f,.41f,depth));
        F footprint=pixel/hi(.091f,nv);
        F area=(1.f-shore)*smooth(.05f,.52f,depth)*smooth(1.11f,.418f,footprint);
        if(any(area>0.f))wildlife=passage::path->event(*passage::path,entry,footprint,area,wave,sea.variance);
    }
    if(coastal::on()){
        const F m=0.f-dot(d,wave),q=.45f*nv,seen=q+.5f*((m-q)+sqrtF(sq(m-q)+sq(.35f*nv)+1.e-9f));
        wave=norm(wave-d*(seen-m));
    }
    F angle=sat(-dot(d,wave));
    V reflected=d+wave*(2*angle);
    V mirrored=d+n*(2*nv);
    F sigma=sqrtF(sea.variance);
    F roughness=.014f+.83f*sigma+coastal*(.014f+.206f*sigma);
    const bool litWater=energySea();
    Incident field;
    F soaked=visibility,soakedAmber=amberVisibility;                      // cloudy water beside a hull is lit from the bright water next to it: about half of the light in it comes from there and fills its shade. The rest is scattered just under the surface and keeps the true edge, as the gloss on top does
    if(litWater&&wash::Scope::now.soft&&any((wall.seep>0.f)&(clearSky>0.f))){
        const F use=mask(wall.seep,clearSky>0.f);F a(1),b(1);
        if(!wash::Scope::now.soft(wash::Scope::now.owner,d*(hit.t*1.e6f)+sea.gradient*3.2f,use,a,b)){a=visibility/hi(.001f,clearSky);b=amberVisibility/hi(.001f,clearSky);}      // the waves bend the light on its way down: no edge of the shade stays straight
        soaked=mix(visibility,clearSky*(.45f*a+.55f*visibility/hi(.001f,clearSky)),use);soakedAmber=mix(amberVisibility,clearSky*(.45f*b+.55f*amberVisibility/hi(.001f,clearSky)),use);
    }
    V lampPath(0);      // lamps in the waves: the same facets that glitter under the suns
    if(litWater){
        const bool lamps=metropolis::pelagosLamps()&&any(shore<1.f);
        const auto make=[&]{return SeaGlint(n,wave,d,angle,nv,sea,pixel/hi(.001f,hit.t*1.e6f));};
        struct Facets {decltype(make)& of;std::optional<SeaGlint> now;} facets{make,{}};      // worked out when the first lamp asks
        std::optional<metropolis::LampMirror> mirror;
        if(lamps)mirror.emplace(&facets,[](const void* o,V way,F wide){Facets& q=*static_cast<Facets*>(const_cast<void*>(o));if(!q.now)q.now.emplace(q.of());return q.now->disc(way,wide);});
        field.receive(frame,hit,d,n,ng,wave,soaked,soakedAmber,1.f-shore,illumination,pixel);
        if(mirror)lampPath=mirror->sum*(1.f-shore);
    }
    if(litWater&&district.front&&district.front->ice){
        auto& plate=*district.front->ice;
        plate.primary=field.primary;
        plate.secondary=field.secondary;
        plate.sky=field.sky;
        plate.artificial=field.artificial;
        plate.received=true;
    }
    const WaterLobe::Slope slopeBand(sigma*amplitude*peak*agitation);
    const WaterLobe faceted(angle,slopeBand,pixel/hi(.001f,hit.t*1.e6f));
    const V centre=faceted.centre(reflected,wave,angle);
    V environment=skylight::surfaceSky(frame,hit.dp,n,centre,7790.f+s.lake,faceted.width);
    if(horizon&&horizon->coast&&any((nv<.91f)&(shore<1))){
        // The reflected beam rolls sideways as each crest turns. Project
        // that lateral angle into the same diamond azimuth chart as the
        // primary ray, bounded where the horizontal projection vanishes.
        const F spread_=pixel/hi(.02f,nv);
        F tilt=dot(reflected-mirrored,n);
        F tiltY=nv+tilt*.664f;
        V A(horizon->a),B(horizon->b);
        F x=dot(d,A),y=dot(d,B);
        F angular=(x*dot(reflected,B)-y*dot(reflected,A))/hi(.031f,sq(absF(x)+absF(y)));
        F unit=horizon->globalAzimuth(hit.az)*(1.f/2048.f)+.103f*angular/sqrtF(1.f+sq(angular*16.72f));
        F az=frac(unit)*2048.f;
        auto reflectable=(nv<.91f)&(shore<1.f);
        auto freshEcho=(s.lake>0.f)&reflectable;
        auto saltEcho=reflectable&(sel(s.lake>0.f,F(0.f),F(1.f))>.5f);
        auto rayAt=[&](F tilt){
            F up=.5f*(tilt+sqrtF(sq(tilt)+.00031f));
            return mirrored+n*(up-nv);
        };
        auto sight=[&](F tilt,F aside=F(0.f)){
            return horizon->reflect<true>(d,rayAt(tilt),roughness,hit.t*1.e6f,frac((az+aside)*(1.f/2048.f))*2048.f,hit.rank);
        };
        Horizon::Echo echo{V(0.f),0.f};
        if(mirrorGround()&&any(freshEcho)){
            // Looking flat over water one sees mostly the wave sides that lean towards the eye: they mirror higher parts of the hills, or the sky above them. The mean lean of the visible sides follows
            // from the slopes the pixel cannot resolve and the viewing angle. Gusts roughen the water in patches, so far away hill colour and sky colour lie side by side in long streaks.
            if(!lakeWaves())stir_=froth(frame,8,hit.dp,spread_)+.8f*froth(frame,7,hit.dp,spread_)+.6f*froth(frame,9,hit.dp,spread_);
            const F gust_=smooth(-.42f,.46f,stir_),s_=sqrtF(.5f*sea.variance+.00006f)*amplitude*(.10f+1.25f*gust_),q_=nv/hi(.0005f,s_);
            const F lean_=2.f*s_/(q_+.8f/(1.f+q_*(1.f+q_)));
            tiltY=tiltY+lean_;
            const F lit_=smooth(-.16f,.03f,hi(dot(n,key()),dot(n,sunlight())));      // the sky table keeps a twilight glow all night; measured, it is 2.5 times as bright as the sky one sees
            const V sky_=skylight::surfaceSky(frame,hit.dp,n,norm(reflected+n*lean_),7790.f+s.lake,roughness)*(.42f+.58f*lit_);
            environment=sel(freshEcho,sky_,environment);
        }
        if(any(freshEcho)){
            echo=sight(tiltY);
            F energy=hi(0.f,.881792f*sea.variance*sq(amplitude*peak*agitation)-.0004418f);
            // Ripples of a few centimetres also spread the mirror picture of the hills; without them it is a thin hard line on every crest.
            const bool fine_=lakeGlitter();if(fine_)energy=energy+(.0022f+.006f*smooth(.03f,.60f,sea.energy))*.881792f;
            F delta=sqrtF((fine_?1.5f:3.f)*energy);const float mid_=fine_?1.f:4.f;const float all_=fine_?1.f/3.f:1.f/6.f;
            // A slope to the side turns the mirrored ray by twice the slope times the height of the eye above the water. 326 directions of the table make one radian.
            const F aside_=326.f*lo(.12f,delta*hi(.03f,nv));
            auto top=sight(tiltY+delta,aside_),low=sight(tiltY-delta,-aside_);
            F area=mid_*echo.coverage+top.coverage+low.coverage;
            V power=echo.color*echo.color*(mid_*echo.coverage)
                   +top.color*top.color*top.coverage+low.color*low.color*low.coverage;
            echo.coverage=sel(freshEcho,area*all_,echo.coverage);
            echo.color=sel(freshEcho,root(power*(1.f/hi(.00001f,area))),echo.color);
        }
        V terrainPower(0.f);
        if(any(saltEcho)){
            // Unresolved slopes turn the reflected beam twice. Project
            // the directional half of the slope variance through the
            // same .664 tilt as the resolved wave, removing the spread
            // already present in the lowest horizon band (.047²/5).
            F gain=amplitude*peak*agitation;
            F energy=hi(0.f,.881792f*sea.variance*sq(gain)*(1.f-sq(nv))-.0004418f);
            static const ShoreAngular rule;
            F first,last,j;
            rule.cone(tiltY,energy,first,last,j);
            auto angular=horizon->reflectPair<true>(d,rayAt(first),rayAt(last),roughness,hit.t*1.e6f,az,hit.rank);
            auto lower=angular.first,upper=angular.second;
            // Integrate premultiplied terrain power. The sky receives
            // exactly the fraction of the footprint left uncovered.
            F q=(1.f-j)*lower.coverage,r=j*upper.coverage;
            terrainPower=lower.color*lower.color*q+upper.color*upper.color*r;
            echo.coverage=sel(saltEcho,q+r,echo.coverage);
        }
        F overlap=1.f-coastal*(.09f+.155f*smooth(.28f,.031f,nv));
        if(litWater){
            // The compact horizon atlas bakes a static sky tint into
            // terrain echoes. Keep the angular obstruction at night,
            // lighting its nonemissive fraction from these same columns.
            F legacy=.127f+.929f*direct*visibility;
            F trust=smooth(.15f,.52f,kd);
            V correction=mix(field.white*(1.f/hi(.156f,legacy)),V(1),trust);
            // The table holds the hills in full daylight. When a planet or moon covers the sun they lie in the dark, and so do their mirror pictures.
            if(mirrorGround())correction=correction*mix(F(1),smooth(.02f,.30f,field.white.y),trust);
            echo.color=echo.color*correction;
            terrainPower=terrainPower*correction*correction;
        }
        F transfer=smooth(182000.f,36000.f,frame.altitude)*smooth(.91f,.673f,nv);
        F screen=overlap*transfer;
        V integrated=environment*environment*(1.f-screen*echo.coverage)+terrainPower*screen;
        F veil=overlap*echo.coverage*smooth(182000.f,36000.f,frame.altitude)*smooth(.91f,.673f,nv);
        environment=sel(saltEcho,root(integrated),mix(environment,echo.color,veil));
    }
    if(frame.lakeTrees&&any((s.lake>0.f)&(shore<1.f))){
        F distance=hit.t*1.e6f;
        F support=mask(F(1.f),(s.lake>0.f)&(shore<1.f));
        V sky=litWater?foliage::flux.up:monoWater(.051f+.138f*terminator);
        V white=litWater?foliage::flux.keyLight:monoWater(direct*visibility);
        V gold=litWater?foliage::flux.red:V(0);
        // Twice the unresolved tangent deviation rotates the
        // reflected ray. Half the slope variance lies in this plane.
        F cone=sqrtF(.000121f+2.f*sea.variance*sq(amplitude*peak*agitation));
        environment=frame.lakeTrees->observe(environment,d*distance,reflected,distance,nv,cone,
                                            pixel,support,sky,white,gold);
    }
    if(district.sample){
        environment=district.sample(district.context,environment,d*hit.t*1.e6f,reflected,n,pixel,roughness,1.f-shore);
    }
    const F reflection=faceted.reflection;
    // A refracted path spans many subpixel facets. Keep their lighting,
    // but trace it through the long-wave bed tangent so millimetre grains
    // cannot deflect the entire view of a reef several metres away.
    V broad=s.bedGradient-n*dot(n,s.bedGradient);
    V bedSlope=mix(g,broad,smooth(.018f,.716f,depth));
    F mu=mix(dot(ng,k),dot(norm(n-bedSlope),k),.73f);
    F beamVisibility=visibility;
    V response(1.f);
    if(!litWater&&district.weather&&frame.dome&&any((visibility<clearSky)|(amberVisibility<clearSky))){
        response=harborTransfer(frame,*district.weather,d,n,hit.t,pixel*1.e-6f,
                                clearSky,visibility,amberVisibility);
        visibility=clearSky;
    }
    V bottom=litWater?field.bottom:monoWater(.104f+.118f*terminator+.84f*sqrtF(sat(mu+.12f))*visibility);
    // Lagrangian drift carries surface foam, but the bed is fixed to the
    // terrain. Refraction starts at the displaced eye ray intersection.
    F trace=(rise-hi(0,delta)-offset)*nv/(.016f+sq(nv));
    V entry=hit.dp-(d+n*nv)*(trace*smooth(.06f,.41f,depth));
    if(litWater&&passage::path&&passage::path->gleam){
        F share=(1.f-shore)*smooth(.05f,.52f,depth);
        F blocked=0.f,amber=0.f;
        passage::path->gleam(*passage::path,field,d,reflected,n,
            hit.t*1.e6f-trace*smooth(.06f,.41f,depth),roughness,share,environment,blocked,amber);
        auto masked=(blocked>0.f)|(amber>0.f);
        if(any(masked)){
            field.primary=field.primary*(1.f-blocked);
            field.secondary=field.secondary*(1.f-amber);
            field.white=sel(masked,field.transfer(n),field.white);
            field.bottom=sel(masked,field.transfer(ng),field.bottom);
            bottom=sel(masked,field.bottom,bottom);
        }
    }
    // Only the volume and the bed are behind both crossings. Keep
    // surface reflections, foam and airborne lamps on the outer side.
    const V outerSun=field.primary,outerGold=field.secondary,outerSky=field.sky;
    const V outerLamp=field.artificial,outerWhite=field.white,outerBottom=field.bottom;
    if(litWater){
        field.primary=outerSun*WaterLobe::through(dot(wave,k),slopeBand);
        field.secondary=outerGold*WaterLobe::through(dot(wave,sunlight()),slopeBand);
        const F isotropic=WaterLobe::diffuse(slopeBand);
        const V pass=frame.dome&&frame.dome->arc?frame.dome->arc->incident(slopeBand):monoWater(isotropic);
        field.sky=outerSky*pass;
        field.artificial=outerLamp*isotropic;
        field.white=field.transfer(n);
        bottom=field.bottom=field.transfer(ng);
    }
    V body(0);
    F spread=pixel/hi(.087f+.049f*forced,nv);
    auto foam=offshoreAir(frame,sea,coastal::on()||seaCaps()?F(3.f):spread,depth,s.lake);foam.coverage=foam.coverage*(1.f-sea.open);
    F foamLight=1;
    if(coastal::on()){
        // One look of foam for rivers, lakes and the sea; the waves only say how much there is, how old it is and which way it runs. Behind a breaker the water flows back out, and takes the foam along.
        const V q=sea.parcel+sea.gradient*.12f+sea.shoreRun*(.35f*sea.shoreAge),east=norm(cross(n,sea.shoreRun+d*.001f)),run=cross(east,n)*.25f;
        // White caps on the open water: on the highest crests, in patches, more of them the higher the sea. The old ones came from a sum of short waves
        // with twelve fixed courses, cut at a threshold: a honeycomb that looked the same everywhere.
        const F close=smooth(12.4f,1.08f,spread);
        const F crest=sea.height/hi(.03f,.25f*sea.energy)+2.4f*(froth(frame,9,q,spread)+froth(frame,10,q,spread)),edge_=4.0f-1.5f*smooth(.5f,7.f,sea.energy);
        const F caps=close*(1.f-sea.open)*smooth(1.34f,6.34f,depth)*smooth(.3f,1.5f,sea.energy)*(1.f-sea.shoreShare)*smooth(-.6f,1.1f,crest-edge_);
        // The last run of each wave up the beach: a torn line that comes in
        // fast, slows down and drains to a net. Distances are metres along
        // the water, so flat and steep shores get lines of the same width.
        F swash(0.f),drained(1.f);
        const F climb_=len(s.bedGradient-n*dot(n,s.bedGradient)),way=depth/hi(.02f,climb_);
        if(any((way<9.f)&(spread<3.6f)&(shore<1.f)&(climb_<1.2f))){
            const F force=hi(mask(F(.35f),s.lake<.0000001f),smooth(.03f,.6f,sea.energy));
            const double beat=frame.riverTime/6.1;
            const F torn=froth(frame,10,hit.dp,spread),ragged=froth(frame,11,hit.dp,spread)+.6f*froth(frame,12,hit.dp,spread);
            const F turn=frac(F(float(beat-std::floor(beat)))+.8f*torn),reach=.7f+2.1f*force;
            const F edge=reach*(sq(1.f-turn)+.3f*ragged),fine=.16f+.07f*reach,wide=fine+.7f*spread;
            const F line=ease(sat(1.f-absF(way-edge)/wide))*(fine/wide)*smooth(0.f,.12f,turn)*smooth(1.f,.7f,turn);
            const F behind=mask(sq(sat(1.f-(way-edge)/(1.5f*reach))),way>edge)*(.55f*(1.f-turn));
            const F lip=.45f*ease(sat(1.f-way/(.30f+spread)));
            swash=sat(1.1f*line+behind+lip)*(.45f+.55f*force)*smooth(0.f,.3f,force)*smooth(3.6f,1.2f,spread)
                *smooth(1.2f,.5f,climb_)*(1.f-sat(routed));
            drained=.5f+4.f*turn;
        }
        const F surf_=sat(sea.shoreFoam)*(1.f-sat(routed)),amount=1.f-(1.f-surf_)*(1.f-.6f*caps)*(1.f-swash),
            age=(surf_*sea.shoreAge+caps*1.4f+swash*drained)/hi(.0001f,surf_+caps+swash);
        foam.coverage=foam.coverage*(1.f-close)*(1.f-sea.open);
        const auto w=whitewater::foam([&](int k,V o){auto layer=frame.layers[k];layer.kind=0;layer.salt=int32_t(uint32_t(layer.salt)+0x3ad90c41u);return sample<false>(layer,q+o,-frame.layers[k-1].origin).h*2.7027f;},
            [&](int k){return frame.layers[k].wavelengthMeters;},amount,age,run,norm(key()-n*dot(n,key())),spread);
        const F mine=w.cover*(.90f-.34f*smooth(.6f,7.f,age))*smooth(.0f,.006f,depth);
        foam.coverage=1.f-(1.f-foam.coverage)*(1.f-mine);foamLight=mix(F(1),w.shade,mine/hi(.001f,foam.coverage));
    }
    bool reefFoam=false;
    if(any((sea.white>.00001f)&(sea.open>0.f))){
        // White horses of the open sea: they sit where the waves of the sheet have just broken, and what they leave thins out to threads behind them.
        // What the eye calls white is the fresh part on the highest crests (Monahan's stage A) and, the harder it blows, more of the older foam; the thin film round it is as good as clear.
        const F there=whitewater::cover(sea.white,sea.foam,sea.foamKnown),bright=lo(there,whitewater::cover((.06f+.18f*smooth(.0015f,.02f,sea.white))*sea.white,sea.foam,sea.foamKnown)),old=1.f-bright/hi(.001f,there);
        F mine=mask(bright*.86f,(sea.white>.00001f)&(sea.open>0.f));
        const F fine=mask(smooth(.45f,.08f,spread),mine>.0005f);
        if(any(fine>0.f)){
            const V run=norm(SeaParcel::course(n,{sea.east,sea.north,F(0),F(0),F(0)})+d*.0001f)*.25f,q=sea.parcel;
            const auto lace=whitewater::foam([&](int k,V o){auto layer=frame.layers[k];layer.kind=0;layer.salt=int32_t(uint32_t(layer.salt)+0x3ad90c41u);return sample<false>(layer,q+o,-frame.layers[k-1].origin).h*2.7027f;},
                [&](int k){return frame.layers[k].wavelengthMeters;},sat(.7f*mine),1.f+6.f*old,run,norm(key()-n*dot(n,key())),spread);
            const F torn=lace.cover*(.92f-.30f*old)*mix(F(1.f),sat(1.4f*mine),.7f);foamLight=mix(foamLight,lace.shade,fine*sea.open);mine=mix(mine,torn,fine);
        }
        foam.coverage=mix(foam.coverage,1.f-(1.f-foam.coverage)*(1.f-mine),sea.open);reefFoam=true;
    }
    if(seaCaps()&&!coastal::on()&&frame.sea.weather.active){
        // White caps: on the highest crests, in groups, more of them the higher the sea; torn like the foam of rivers and drawn out by the wind. The old rule cut a sum of long waves at one threshold: flat bars with one tone.
        const F close=smooth(12.4f,1.08f,spread);
        if(any(close>0.f)){
            const V q=sea.parcel+sea.gradient*.12f,wind_=V(frame.wind?frame.wind->flow:Vec{.617f,-.13f,.64f}),run=norm(wind_-n*dot(n,wind_)+d*.0001f)*.25f;
            const F crest=sea.height/hi(.03f,.25f*sea.energy)+2.4f*(froth(frame,9,q,spread)+froth(frame,10,q,spread)),edge_=4.0f-1.5f*smooth(.5f,7.f,sea.energy);
            const F caps=close*sel(s.lake>0.f,smooth(.2f,1.2f,depth)*sat(sea.breaking+.6f*sea.depleted),smooth(1.34f,6.34f,depth)*smooth(.3f,1.5f,sea.energy)*smooth(-.6f,1.1f,crest-edge_));
            foam.coverage=foam.coverage*(1.f-close);
            if(any(caps>.0005f)){
                const auto w=whitewater::foam([&](int k,V o){auto layer=frame.layers[k];layer.kind=0;layer.salt=int32_t(uint32_t(layer.salt)+0x3ad90c41u);return sample<false>(layer,q+o,-frame.layers[k-1].origin).h*2.7027f;},
                    [&](int k){return frame.layers[k].wavelengthMeters;},.6f*caps,F(1.4f),run,norm(key()-n*dot(n,key())),spread);
                const F mine=w.cover*.85f;
                foam.coverage=1.f-(1.f-foam.coverage)*(1.f-mine);foamLight=mix(F(1),w.shade,mine/hi(.001f,foam.coverage));reefFoam=true;
            }
        }
    }
    const rockCoast::Spot rocky=!coastal::on()&&any((delta<.02f)&(delta>-18.f))?rockCoast::at(frame.crust.xyz,hit.dp+V(frame.up)*frame.clearance):rockCoast::Spot{};
        if(!coastal::on()&&(isles::on()||warmcoast::on())&&any(((s.coral>.02f)&(delta<.02f)&(delta>-2.4f))|((rocky.crag>0.f)&(delta<.02f)&(delta>-18.f)))){
        // The swell breaks where it feels coral or sand: lines that follow the depth, walk to the beach and thin out to a net behind them.
        const F still=hi(0.f,-delta),open=1.f-isles::calm(frame.crust.xyz,hit.dp+V(frame.up)*frame.clearance);
        const double beat=frame.sea.epoch/8.3;
        F age=frac(F(float(beat-std::floor(beat)))+still*(1.f/.42f)+.45f*froth(frame,9,hit.dp,spread)+.30f*froth(frame,10,hit.dp,spread));
        const F line=mix(F(.33f),sq(1.f-age),smooth(3.6f,.9f,spread));
        // A swell line needs a wide even floor. On the steep sides of single stones it would close into a ring like the ripple of a drop.
        const F even_=foamReach()?F(smooth(.17f,.06f,len(s.bedGradient-n*dot(n,s.bedGradient)))):F(1.f);
        F amount=even_*s.coral*open*smooth(2.1f,.8f,still)*smooth(0.f,.04f,still)*smooth(.1f,1.3f,sea.energy)*(1.f-sat(routed))*(.85f*line);
            if(any(rocky.crag>0.f)){
                const V climb_=s.bedGradient-n*dot(n,s.bedGradient);const F rise_=len(climb_),way=still/hi(.05f,rise_),torn=froth(frame,8,hit.dp,spread)+.8f*froth(frame,9,hit.dp,spread)+.6f*froth(frame,10,hit.dp,spread);
                const F turn=frac(F(float(beat-std::floor(beat)))+way*(1.f/21.f)+.55f*torn),force=smooth(.05f,1.4f,sea.energy)*(.25f+.75f*rocky.storm);
                const F burst=mix(F(.36f),sq(1.f-turn),smooth(3.6f,.9f,spread)),wide=9.f+15.f*force+7.f*torn;
                // White water needs a reason: a bed high enough to break this swell, or a shore that really stands where the bed climbs to.
                F crown(-4000.f),sand_(0.f);isles::raise<false>(frame.crust.xyz,hit.dp+V(frame.up)*frame.clearance+climb_*((way+1.5f)/hi(.001f,rise_)),spread,crown,nullptr,sand_);
                const F reason=hi(smooth(1.3f,.45f,still/hi(.1f,sea.energy)),smooth(-.9f,.1f,crown))*smooth(18.f,11.f,still);
                const F white_=reason*rocky.crag*force*(ease(sat((wide-way)/(.75f*wide)))*(.18f+.82f*burst)+.55f*smooth(3.2f,.3f,way))*smooth(0.f,.05f,still)*(1.f-sat(routed));
                age=sel(white_>amount,turn,age);amount=hi(amount,sat(white_));
            }
            if(any(amount>.0005f)){
                reefFoam=true;const V run=norm(s.bedGradient-n*dot(s.bedGradient,n)+d*.0001f)*.25f;
            const auto w=whitewater::foam([&](int k,V at){auto layer=frame.layers[k];layer.kind=0;layer.salt=int32_t(uint32_t(layer.salt)+0x3ad90c41u);return sample<false>(layer,hit.dp+at,-frame.layers[k-1].origin).h*2.7027f;},
                [&](int k){return frame.layers[k].wavelengthMeters;},amount,age*8.3f,run,norm(key()-n*dot(n,key())),spread);
            foam.coverage=1.f-(1.f-foam.coverage)*(1.f-.9f*w.cover);foamLight=mix(F(1),w.shade,(.9f*w.cover)/hi(.001f,foam.coverage));
        }
    }
    const bool bands=litWater&&(ShorePatch::policy()&16);
    const bool pool=litWater&&any((s.lake>0.f)&(shore<1.f));
    const F lift_=amplitude*peak*agitation;
    const V bent=norm(n-(sea.gradient-sea.hidden)*lift_);
    const F bentAngle=sat(0.f-dot(d,bent)),veil=.15f*depth*lift_*sqrtF(hi(0.f,sea.hiddenPower));
    if((!pool||any(s.lake<.000001f))&&any(span<212.f))body=under(frame,d,n,bent,bedSlope,k,depth,bentAngle,pixel,direct,visibility,terminator,entry,bottom,grain,litWater?&field:nullptr,bands?&air:nullptr,&s,sea.stir,veil,heading(n,sea.east,sea.north));
    if(litWater&&passage::path){
        F share=mask(1.f-shore,(s.lake<.000001f)&(span<212.f));
        if(any(share>0.f))passage::path->sample(field,d,n,wave,bedSlope,angle,depth,share,
            hit.t*1.e6f,hit.t*1.e6f-trace*smooth(.06f,.41f,depth),grain,
            bands?air.sediment:F(0),bands?air.temperature:F(0),bands,body);
    }
    if(any(span>27.f)){
        // Integrate the unresolved sand, reef and ocean shelf across the
        // same bounded height distribution used for the waterline.
        F water=hi(.00001f,1-shore);
        auto shallower=[&](float cut){return sat((smooth(-1,1,elevation+cut/span)-shore)/water);};
        F reef=shallower(61.f),shelf=shallower(467.f),coast=shallower(1710.f);
        F plankton=sat(.394f*air.sediment+.709f*coast+.34f*(1-air.temperature));
        F mineral=sat(1.13f*air.sediment*coast);
        V offshore=V(.006f,.034f,.133f)+V(.003f,.083f,.116f)*coast
                  +V(.013f,.237f,.174f)*shelf+V(.117f,.289f,.153f)*reef;
        offshore=offshore+V(.004f,.064f,.028f)*plankton;
        offshore=offshore+V(.113f,.095f,.023f)*mineral;
        offshore=offshore*((litWater?field.white:monoWater(.109f+.87f*direct*visibility+.143f*terminator))*(1+.054f*grain));
        if(bands){
            WaterColumn sample(shelf,reef,air.sediment,air.temperature,grain,newland::burden(norm(V(frame.up)+entry*1.e-7f)));
            offshore=root(sample.rho)*(field.white*(1.f+.042f*grain));
        }
        body=sel(span<212.f,mix(body,offshore,smooth(27.f,212.f,span)),offshore);
    }
    if(isles::on()&&any((s.far.coarse>0.f)&(s.far.wet>0.f))){
        // Light the same water column as at ground level. Conditional
        // depths preserve shallow sand beside open water. Weight their
        // returned powers, including the uncovered sea outside the bed.
        const F raw=s.raw,sand=s.coral;
        s.coral=s.far.sand;
        auto at=[&](F h){
            s.raw=frame.low-h;
            return under(frame,d,n,bent,bedSlope,k,h,bentAngle,pixel,direct,visibility,terminator,entry,bottom,grain,
                         litWater?&field:nullptr,bands?&air:nullptr,&s,sea.stir,veil,heading(n,sea.east,sea.north));
        };
        V near=at(s.far.shallow);
        V far=any(s.far.first<1.f)?at(s.far.deep):near;
        s.raw=raw;s.coral=sand;
        const V received=mix(far*far,near*near,s.far.first);
        body=root(mix(body*body,received,s.far.coarse*s.far.wet));
    }
    if(pool){
        F contact=mask(1.f-shore,s.lake>0.f);
        V basin=lakePath(frame,hit,d,n,bent,bedSlope,depth,bentAngle,pixel,entry,grain,field,air,sea.energy,contact,elevation,span,sea.variance,sea.lakePeriod);
        if(shoalCloud()&&litWater){
            // Silt hangs where the waves reach the bottom. Down to the bottom and back the light passes it twice, and part of it comes back as a pale green veil.
            const F hang_=(.16f+.75f*smooth(.02f,.55f,sea.energy))*smooth(3.4f,.7f,depth)*(1.f+.5f*froth(frame,8,hit.dp,pixel/hi(.02f,nv)));
            const F veil_=1.f-attenuation(hi(0.f,hang_)*depth*(1.f+1.f/hi(.45f,angle)));const V silt_=V(.33f,.385f,.33f)*field.white;
            basin=root(mix(basin*basin,silt_*silt_,.85f*veil_));
        }
        body=sel(s.lake>0.f,basin,body);
        if(submerged::view.active){
            auto& m=submerged::view.still;
            m.first=body;
            m.surface=hit.t*1.e6f-trace*smooth(.06f,.41f,depth);
            m.screen=1.f;
        }
    }else if(any(s.lake>0)){
        // Freshwater contains suspended glacial fines and dissolved organics.
        // Preserve the actual refracted substrate in the shallow fringe.
        F rock=smooth(445.f,1680.f,s.lake);
        V freshwater=mix(V(.057f,.208f,.183f),V(.121f,.337f,.347f),rock);
        freshwater=freshwater*((litWater?field.white:monoWater(.126f+.774f*direct*visibility+.132f*terminator))*(1+.054f*grain));
        body=mix(body,freshwater,mask(smooth(.74f,14.f,depth),s.lake>0));
    }
    F suspension=forced*smooth(2.94f,.31f,depth);
    V glass=V(.018f,.471f,.453f)*(litWater?field.white:monoWater(.153f+.18f*terminator+.679f*direct*visibility));
    F airBlend=suspension*(.18f+.317f*runup)*smooth(.016f,.39f,depth);
    body=mix(body,glass,airBlend);
    const bool retain=pool&&submerged::view.active&&submerged::view.still.ready;
    if(frame.sea.weather.active){
        // Internal transmission through the short crests and trapped
        // air mixes teal scattering into a dark offshore water column.
        F length=smooth(2.31f,26.f,depth);
        F wind=smooth(.27f,8.7f,sea.energy);
        F back=smooth(.08f,.951f,dot(k,d));
        // A uniform translation of a wave cannot tint the deep water.
        // Couple transmission to the compressed, sunlit part of a crest.
        F rising=smooth(.037f,.324f,sea.compression);
        F exposed=smooth(.048f,.48f,1.f-nv)*(.19f+.81f*back);
        F focus=.209f+.138f*wind+.113f*back+exposed*(.36f*rising+.29f*sea.breaking);
        F cloud=.183f+.146f*terminator+.761f*direct*visibility;
        V tint=V(.011f,.069f,.116f)+V(.017f,.149f,.146f)*focus;
        F bubble=sel(s.lake>0,F(.071f)+.18f*smooth(.043f,1.82f,sea.energy),.38f+.519f*wind);
        if(bands){
            // Air is pulled under the advancing front, then diffuses
            // through the upper metre. The surface film and the cloud
            // beneath it share this pressure history at every scale.
            const F depthLayer=smooth(.03f,1.3f,depth);
            const F frontAir=sat(foam.cloud+.63f*foam.coverage+
                sea.shoreFoam*(1.f-.52f*sat(sea.shoreAge*(1.f/6.f))));
            const F airFilm=depthLayer*frontAir*(.19f+.15f*rising);
            F scatter=length*bubble*(.009f+.26f*rising*exposed+.09f*foam.cloud);
            scatter=sat(scatter+(1.f-scatter)*airFilm);
            V entrained=(V(.133f,.48f,.439f)+tint*.51f)*field.white;
            // A narrow, back-lit water column acts as a transmitting
            // prism. Its optical distance is shortest near the crest.
            // Use the physical (advected) train, independent of eye
            // position. Unresolved height collapses into the foam term.
            const F crest=smooth(.05f,.49f,sea.height/hi(.10f,sea.energy));
            const F through=depthLayer*crest*sat(1.f-nv)*(.20f+.8f*rising)
                *smooth(.05f,.78f,sea.energy)*(1.f-.7f*scatter);
            const F distance=hi(.03f,.22f+.34f*sea.energy*(1.f-.68f*crest));
            const V absorption=V(.72f,.154f,.091f)+V(.22f,.33f,.92f)*sat(air.sediment);
            const V transmission=V(attenuation(distance*absorption.x),
                attenuation(distance*absorption.y),attenuation(distance*absorption.z));
            const V mainBeam=field.primary*(smooth(.0f,.17f,dot(n,k))*sq(sat(dot(k,d))));
            const V redBeam=field.secondary*(smooth(.0f,.17f,dot(n,sunlight()))*sq(sat(dot(sunlight(),d))));
            const V light=(mainBeam+redBeam)*transmission*V(.023f,.156f,.184f);
            body=root(mix(body*body,entrained*entrained,scatter)+light*through);
            if(retain){
                auto& m=submerged::view.still;
                m.first=body;
                m.pass=m.pass*(1.f-sat(scatter));
            }
        }else body=body+tint*(litWater?field.white:monoWater(cloud))*(length*bubble);
    }
    if(!litWater&&ephemeris::enabled())body=body*mix(1.f,shadeworld::displayGain(),terminator);
    body=body*response;
    field.primary=outerSun;field.secondary=outerGold;field.sky=outerSky;
    field.artificial=outerLamp;field.white=outerWhite;field.bottom=outerBottom;
    const footprint::Layer<V,F> interface{environment*environment*reflection,1.f-reflection};
    V radiance=interface.apply(body*body);
    if(litWater&&field.worlds.mask&&any(shore<1.f)){
        const F aperture=pixel/hi(.001f,hit.t*1.e6f);
        radiance=radiance+worldGlint(field,n,wave,d,angle,nv,sea,aperture,1.f-shore);
    }
    radiance=radiance+lampPath;
    if(retain){
        auto& m=submerged::view.still;
        m.second=body;
        m.foam=1.f-reflection;
    }
    V surface(0);
    if(litWater&&!all(s.lake>0.f)){
        F aperture=pixel/hi(.001f,hit.t*1.e6f);
        V glints=marineGlint(field,n,wave,d,angle,nv,sea,aperture,1.f-shore,amplitude*peak*agitation,peak);
        glints=glints*sparkle(frame,sea.parcel,pixel,glints.y/hi(.00001f,field.white.y));
        surface=root(radiance+glints);
    }
    if(!litWater||any(s.lake>0.f)){
        V marine=surface;
        // The projected solar disc and unresolved normal distribution share
        // a normalized lobe. Surface slope in the half-vector frame makes
        // the glints elongate in the down-sun direction at grazing angles.
        V half=k-d;
        F m=dot(wave,half);
        F ratio=hi(0,dot(half,half)-sq(m))/hi(.0001f,sq(m));
        F variance=.00034f+sea.variance;
        // Every breath of wind covers the big waves with ripples of a few centimetres. They break the sun up into a long soft path; without them each wave shows one hard white crumb.
        if(lakeGlitter())variance=variance+mask(.0022f+.006f*smooth(.03f,.60f,sea.energy),s.lake>0.f);
        F distribution=sq(variance/(variance+ratio))/variance;
        // Smith masking and shadowing of water facets. The stellar
        // disc is integrated over the resolved distribution of slopes.
        auto smith=[&](F c){
            return 2*c/hi(.00001f,c+sqrtF(variance+(1-variance)*sq(c)));
        };
        F face=hi(.00001f,angle);
        F cosine=sat(dot(k,wave));
        F geom=smith(face)*smith(cosine);
        F sunMask=beamVisibility*geom*smooth(.0f,.041f,m);
        F glitter=.00337f*distribution*sunMask*(.17f+.83f*reflection)/hi(.025f,face);
        // Do not reflect a fully exposed solar disk through thick
        // convective cloud. A broad residual accounts for thin cloud
        // spill and the unresolved sky around the disk.
        if(frame.dome){
            F local=smooth(.038f,.006f,hit.t)*smooth(84000.f,37000.f,frame.altitude);
            glitter=glitter*mix(1,.129f+.871f*frame.dome->overhead,local*smooth(0,.009f,kd));
        }
        V sun=daylight::sun(10.f).light(0,kd);
        surface=root(radiance+sun*V(1,.953f,.862f)*glitter*shadeworld::watts());
        if(ephemeris::enabled()){
            V amber=sunlight();
            F elevation=dot(n,amber);
            if(any(elevation>-.009f)){
                V h=amber-d;
                F z=dot(wave,h);
                F ratio=hi(0,dot(h,h)-sq(z))/hi(.0001f,sq(z));
                F lobe=sq(variance/(variance+ratio))/variance;
                F scatter=smith(face)*smith(sat(dot(amber,wave)));
                F clear=smooth(-.009f,.009f,elevation)*smooth(.0f,.041f,z)*
                        sel(amberVisibility<0,visibility,amberVisibility);
                F reflected=.00337f*lobe*scatter*clear*(.17f+.83f*reflection)/hi(.025f,face);
                V beam=daylight::sun(10.f).light(0,elevation);
                V second=beam*V(1.f,.59f,.27f)*(.112f*shadeworld::companion());
                surface=root(surface*surface+second*reflected);
            }
        }
        if(litWater)surface=sel(s.lake>0.f,surface,marine);
    }
    if(frame.sea.weather.active){
        F whitecaps=foam.coverage;
        V light=V(.885f,.925f,.93f)*(.143f+.213f*terminator+.789f*direct*visibility*shadeworld::displayGain());
        light=litWater?V(.885f,.925f,.93f)*field.transfer(wave):light*response;
        if(coastal::on()||reefFoam)light=light*sqrtF(foamLight);
        surface=root(mix(surface*surface,light*light,whitecaps));
        if(retain){
            auto& m=submerged::view.still;
            m.foam=m.foam*(1.f-whitecaps);
        }
    }
    // Only the wind sea breaks on the shores of enclosed reservoirs.
    // Keep the marine run-up and integrated offshore band separate.
    auto active=s.lake>0.f;
    F fresh=mask(F(1),active);
    lakeBreak::Gas lakeGas;
    if(frame.boundary&&any((wall.turbulence>0)|(wall.jet>0))){
        V q=sea.parcel+sea.gradient*.314f;
        F fold=froth(frame,11,q,spread);
        F coarse=froth(frame,12,q+wall.wakeGradient*.83f,spread);
        F medium=froth(frame,13,q-wall.wakeGradient*.46f,spread);
        F beads=froth(frame,14,q,spread);
        // The hull-frame source has moved past a crest by the time
        // these bubbles reach it. Deform the expanding wake with the
        // surrounding current and crest field. The line-integrated
        // air content dilutes as the two turbulent jets merge.
        F air=wall.turbulence;
        F broad=froth(frame,9,q,spread);
        F ribbon=froth(frame,10,q,spread);
        F age=wall.jetAge;
        F width=sqrtF(1.38f+1.52f*age+.074f*sq(age));
        F advection=(.224f+.53f*sqrtF(age))*(1.12f*ribbon+1.48f*broad+fold);
        F cx=wall.crossJet+advection;
        F width2=sq(width)*hi(.53f,1.f+.52f*fold+.23f*coarse);
        auto plume=[&](F axis){return 1.f/sq(1.f+.517f*sq(cx-axis)/width2);};
        F roots=plume(5.61f)+plume(-5.61f);
        F pigment=wall.jet*roots*lo(1.f,1.56f/width)*attenuation(age*.069f);
        air=air+(1.f-air)*sat(pigment);
        F pattern=.51f*fold+.58f*coarse+.78f*medium+.71f*beads;
        F lace=smooth(-.11f,.694f,.36f*air+pattern-.33f*ribbon);
        F fibre=smooth(.11f,.007f,absF(pattern+.34f*ribbon));
        F lumps=hi(.19f,1.f+.919f*ribbon+.627f*broad);
        F aerated=sat(air*lumps*mix(.384f,.083f+.913f*lace+.18f*fibre,smooth(1.42f,.073f,spread)));
        V bubbles=V(.846f,.921f,.929f)*(litWater?field.transfer(wave):response);
        surface=root(mix(surface*surface,bubbles*bubbles,aerated));
    }
    if(frame.boundary&&any(hi(wall.ours,wall.beside)>.004f)){
        // Every wave that slaps against the stone takes air in; the bubbles outlive the wave, so what floats here is the mean of many. How much follows from how fast the waves of this water
        // move against this side: their height over their period, and whether they run towards it. How far out it reaches follows from their height.
        const auto inland_=hit.field.lake>0.f;const F period_=hi(.5f,sel(inland_,sea.lakePeriod,4.2f*sqrtF(hi(0.f,sea.energy))));
        const F facing=sat(.55f-.65f*mask(dot(sea.lakeCourse,wall.out),inland_)),slap=3.77f*sea.energy/period_*facing,out_=sat(wall.range/(.15f+1.3f*lo(.8f,sea.energy)));
        const F ours_=hi(wall.ours,.50f*smooth(.04f,.80f,slap)*lo(wall.beside,sq(1.f-out_)*(1.f+2.f*out_)));
        // A torn sheet of bubbles, drifting with the current. Two copies of the pattern take turns, each starts anew while it is not seen.
        constexpr double turn=3.4;const double t0=frame.riverTime/turn,t1=t0+.5;const float a0=float(t0-std::floor(t0)),a1=float(t1-std::floor(t1)),w0=1.f-std::abs(2.f*a0-1.f);
        const auto net=[&](float age,double number,F& patch,F& medium,F& beads){
            const float jump=float(std::fmod(std::floor(number),61.))*3.7f;const V q=sea.parcel-wall.current*F((age-.5f)*float(turn))+V(jump,.61f*jump,-.37f*jump);
            patch=froth(frame,11,q,spread)+.62f*froth(frame,12,q,spread)+.3f*froth(frame,10,q,spread);medium=froth(frame,13,q,spread);beads=froth(frame,14,q,spread);};
        F p0,m0,b0,p1,m1,b1;net(a0,t0,p0,m0,b0);net(a1,t1,p1,m1,b1);
        // Close by, foam is a net: strands where bubbles gather between the cells of the water, gaps in them. Too fine for the pixel: the mean of both.
        const auto strands=[](F patch,F medium,F width){const F near_=smooth(.012f,.004f,width),broad=wash::ramp(mix(F(.24f),F(.11f),near_),F(.015f),absF(patch)),fine=wash::ramp(mix(F(.22f),F(.09f),near_),F(.012f),absF(medium+.35f*patch));return mix(F(.62f),.10f+mix(F(1.05f),F(1.75f),near_)*broad+mix(F(.42f),F(.75f),near_)*fine,smooth(.035f,.010f,width));};      // the closer, the thinner the strands: foam has sharp edges
        const auto cover=[&](F patch,F medium,F beads){
            // An amount of air per area, thicker here, thinner there, never a bar on the noise. Single bubbles only where a pixel is smaller than they are.
            const F raw_=.38f+.85f*(.94f*patch+.34f*medium+.30f*beads*smooth(.0055f,.003f,spread)),body=sat(mix(raw_,.44f+2.1f*(raw_-.44f),smooth(.012f,.004f,spread)));return ours_*(.45f+.55f*ours_)*body*body*(3.f-2.f*body)*strands(patch,medium,spread);};
        const F aerated=smooth(.004f,.14f,ours_)*(.90f*(cover(p0,m0,b0)*w0+cover(p1,m1,b1)*(1.f-w0)));
        const V bubbles=V(.846f,.921f,.929f)*(litWater?field.transfer(wave):response);
        surface=root(mix(surface*surface,bubbles*bubbles,aerated));
    }
    if(frame.boundary&&any(wall.coupling>0)){
        // Intermittent aeration forms at a wetted abutment. Rising water
        // compresses it, falling water pulls the aerated sheet out to sea.
        F pressure=hi(0.f,sea.compression);
        F onshore=dot(wall.out,sea.parcel-hit.dp);
        F collision=smooth(-.11f,.24f,rise+.12f*onshore+1.31f*pressure);
        F strength=wall.coupling*wall.surf*(.15f+.61f*collision+.346f*sea.depleted+.367f*plunging);
        F flow=dot(wall.out,sea.gradient);
        V along=cross(n,wall.out);
        F width=spread+.069f;
        V trace=sea.parcel-wall.out*(.83f*rise+.248f*flow+.21f*collision);
        F lace=froth(frame,11,trace,width),pool=froth(frame,12,trace+along*lace*.6f,width);
        F pore=froth(frame,14,trace+wall.out*(.294f*pool),spread);
        F film=wall.range-1.6f*wall.surf*hi(.0f,onshore)-.33f*lace-.47f*pool;
        F limit=.46f+1.14f*sea.depleted+.74f*collision;
        F fade=smooth(1.f,0.f,(film+width)/(limit+3.f*width*wall.surf));
        F spot=smooth(-.41f,.556f,.32f+lace+.771f*pool+1.17f*pore);
        F aerated=sat(strength*fade*(.41f+1.05f*spot));
        V lit=V(.754f,.879f,.875f)*(.18f+.13f*terminator+.81f*direct*visibility*shadeworld::displayGain());
        V bubbles=litWater?V(.754f,.879f,.875f)*field.transfer(wave):lit*response;
        surface=root(mix(surface*surface,bubbles*bubbles,aerated));
    }
    // Once the breaker front falls inside one pixel, retain its
    // integrated light and the blue-green sediment on its seaward side.
    if(any((span>.266f)&(span<126.f)&(delta> -152.f)&(fresh<.5f))){
        V before=surface;
        F window=smooth(.266f,1.71f,span)*smooth(126.f,37.f,span);
        F envelope=smooth(-152.f,-89.f,delta);
        F water=hi(.00001f,1.f-shore);
        F family=sat((smooth(-1.f,1.f,elevation+1.317f/span)-shore)/water);
        F band=sat((smooth(-1.f,1.f,elevation+4.978f/span)-shore)/water);
        V lit=V(.676f,.833f,.794f)*(.18f+.13f*terminator+.719f*direct*visibility);
        F coverage=window*envelope*(.361f*family+.116f*band);if(coastal::on())coverage=coverage*.55f*smooth(.02f,.8f,sea.shoreEnergy);
        if(litWater){
            lit=V(.676f,.833f,.794f)*field.white;
            surface=root(mix(surface*surface,lit*lit,coverage));
        }else surface=mix(surface,lit*response,coverage);
        surface=sel(active,before,surface);
    }
    if(any(active&(shore<1.f))){
        // A crest is an asymmetric source of whitewater. Its opposite
        // through the trough cancels the phase term, leaving the mean
        // work at exposures too broad to resolve individual wave trains.
        F rms=hi(.004f,1.570796327f*sea.lakeSteepness);
        F peak=sea.compression;
        F phase=peak/sqrtF(sq(peak)+rms*rms);
        F activity=1.f+phase*smooth(1.7f,.15f,spread);
        if(any((fresh>0.f)&(depth<2.1f*sea.energy+span)&(spread<.77f))){
            // Mobilized patches travel with the gravity-wave parcel.
            // Normalize their integrated input over the measured carrier.
            V train=sea.parcel+sea.trainSlope*(.231f*sea.energy);
            F random=0,variance=0;
            auto packet=[&](int i,float weight){
                F support=smooth(.85f,.18f,spread*frame.layers[i].scale);
                random=random+froth(frame,i,train,spread)*weight;
                variance=variance+sq(support*weight);
            };
            packet(11,.48f);packet(12,.87f);packet(13,.59f);packet(14,.34f);
            F gain=1.71f;
            F patches=sq(1.f+gain*random)/(1.f+.13665f*sq(gain)*variance);
            F w=smooth(.77f,.19f,spread)*ease(sat((2.1f*sea.energy+span-depth)/(1.12f*sea.energy+span)));
            activity=activity*mix(F(1),patches,w*.813f);
        }
        // A thin overtopping layer and a deep drowned floor can
        // each dissipate little power. A fictitious intermediate
        // bed at the first moment can instead yield maximum foam.
        auto split=buried>0.f;
        F breaking_=sea.energy;
        if(lakeFoam()){
            // Waves break on the shore they run towards; along a lee shore only what bends around the point arrives. Low waves lap without taking in air, and between two groups of high ones the edge is clear.
            const V rise_=s.bedGradient-n*dot(n,s.bedGradient);
            breaking_=breaking_*sat(.30f+.80f*dot(sea.lakeCourse,rise_)/hi(.0004f,len(rise_)));
            activity=activity*smooth(.04f,.42f,breaking_)*(.15f+1.7f*smooth(-.20f,.45f,froth(frame,9,sea.parcel,spread)+.7f*froth(frame,10,sea.parcel,spread)));
        }
        lakeGas.solve(mask(breaking_,active),sea.lakePeriod,sel(split,upperEdge,elevation),span,
                      sel(split,upperShore,shore),angle,activity);
        if(any(split)){
            lakeBreak::Gas lower;
            lower.solve(mask(breaking_,active&split),sea.lakePeriod,lowerEdge,span,lowerShore,angle,activity);
            lakeGas.alpha=sel(split,mix(lakeGas.alpha,lower.alpha,buried),lakeGas.alpha);
        }
        if(lakeFoam()&&any(active&(depth<.6f)&(spread<1.5f))){
            // Every wave ends in a thin lip of bubbles that runs up and back; it tears into threads, is missing for metres on end, and is full only where the wind drives the waves ashore.
            const F up_=.03f+.30f*lo(.8f,sea.energy),lip_=depth-.40f*up_*sea.height/hi(.03f,.25f*sea.energy);
            const F thick_=.022f+.13f*up_,seen_=thick_+.6f*spread*len(s.bedGradient-n*dot(n,s.bedGradient));
            const F line_=ease(sat((seen_-absF(lip_-.4f*thick_))/(.85f*seen_)))*(thick_/seen_);
            const F threads_=smooth(-.35f,.50f,froth(frame,12,sea.parcel,spread)+.8f*froth(frame,13,sea.parcel,spread)),gaps_=smooth(-.18f,.50f,froth(frame,9,sea.parcel,spread)+.8f*froth(frame,10,sea.parcel,spread)+.5f*froth(frame,11,sea.parcel,spread));
            const F side_=.12f+.88f*smooth(.34f,.98f,breaking_/hi(.0001f,sea.energy));
            lakeGas.alpha=hi(lakeGas.alpha,mask(.72f*smooth(1.5f,.9f,spread)*line_*threads_*side_*(.06f+.94f*gaps_),active));
        }
        if(lowSwash()&&any(active&(depth<.9f)&(spread<1.5f))){
            // Even a light wind sends low wavelets to the shore. Close to the edge each one shows as a thin pale line that runs in, breaks up and comes back as the next.
            const F steep_=hi(.012f,len(s.bedGradient-n*dot(n,s.bedGradient))),way_=depth/steep_;
            const F bend_=froth(frame,9,hit.dp,spread)+.6f*froth(frame,10,hit.dp,spread)+.3f*froth(frame,12,hit.dp,spread);
            const double beat_=frame.riverTime/2.7;const float turn_=float(beat_-std::floor(beat_));
            const F crest_=smooth(.80f,1.f,sine((way_*.72f+.85f*bend_+turn_)*6.2831853f)),pattern_=mix(F(.17f),crest_,smooth(.45f,.14f,spread));
            const F torn_=smooth(-.30f,.45f,froth(frame,11,sea.parcel,spread)+.7f*froth(frame,13,sea.parcel,spread));
            const F edge_=ease(sat(1.f-(way_-.10f-.12f*bend_)/(.05f+.7f*spread)));
            const F line_=hi(.50f*pattern_*smooth(3.6f,.5f,way_)*torn_,.55f*edge_*(.35f+.65f*torn_));
            lakeGas.alpha=hi(lakeGas.alpha,mask(line_*smooth(1.5f,.8f,spread)*smooth(.001f,.03f,sea.energy),active&(depth>0.f)));
        }
        // The channel's visible share can reach zero at the still
        // surface while its vertical momentum is still in the pool.
        // Use the river roller's fresh foam on the lake share only.
        const auto struck=active&(shore<1.f)&(s.plunge>1.11f)&(head<.15f)&(depth>.018f);
        if(any(struck)){
            const F foot=sat(1.25f*smooth(1.11f,10.8f,s.plunge)-.12f);
            const F amount=mask((.56f*.80f)*foot*smooth(.15f,.018f,head)*smooth(.018f,.145f,depth),struck);
            // Return unresolved boil variance to the coverage integral.
            F value=0.f,known=0.f;
            for(int k=10;k<=11;++k){
                const F gain=smooth(.85f,.18f,spread*frame.layers[k].scale);
                value=value+froth(frame,k,sea.parcel,spread);
                known=known+.5f*sq(gain);
            }
            const F freshFoam=.90f*whitewater::cover(amount,value*(2.7027f*.70710678f),known);
            lakeGas.alpha=hi(lakeGas.alpha,freshFoam);
        }
        if(any(lakeGas.alpha>0.f)){
            V frothColor=V(.876f,.951f,.937f)*(litWater?field.transfer(wave):monoWater(.18f+.13f*terminator+.79f*direct*visibility))*response;
            V cover=root(mix(surface*surface,frothColor*frothColor,lakeGas.alpha));
            surface=sel(active&(lakeGas.alpha>0.f),cover,surface);
            if(retain){
                auto& m=submerged::view.still;
                m.foam=m.foam*(1.f-mask(lakeGas.alpha,active&(lakeGas.alpha>0.f)));
            }
        }
    }
    if(any(wildlife>0.f)){
        V plume=V(.853f,.937f,.953f)*(litWater?field.transfer(wave):
            monoWater(.109f+.152f*terminator+.756f*direct*visibility))*response;
        V rough=root(mix(surface*surface,plume*plume,wildlife));
        surface=sel(wildlife>0.f,rough,surface);
        if(retain)submerged::view.still.foam=submerged::view.still.foam*(1.f-wildlife);
    }
    if(litWater){
        if(retain)submerged::view.still.third=surface;
        surface=surface+V(.192f,.221f,.287f)*field.white*coat.spray;
        if(retain){
            auto& m=submerged::view.still;
            m.fourth=surface;
            m.veil=1.f;
        }
        field.account(hit.t,n);
    }else surface=surface+V(.192f,.221f,.287f)*(coat.spray*terminator);
    return {surface,shore,h,wet,routed};
}
#else
;
#endif
inline V wetSand(V ground,V ng,V d,F elevation,F damp,F roughness,F grain,V up){
    F moisture=damp*smooth(7791.2f,7790.f,elevation);
    if(!any(moisture>0))return ground;
    F c=sat(-dot(ng,d));
    V r=d+ng*(2*c);
    V sky=LightTransport::reflection(0,up,r,.127f);
    F sheen=.037f+.86f*pow4(1-c)*(1-c);
    F mirror=moisture*sq(moisture)*sheen/(1+4*roughness);
    V wet=ground*(1-.27f*moisture);
    return sel(moisture>0,root(wet*wet+(sky*sky-wet*wet)*(mirror*(.87f+.13f*grain))),ground);
}
} // namespace littoral
