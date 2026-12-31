#pragma once
#include "parts.hpp"
#include "iceflow.hpp"
#include "firn.hpp"
#include "icewall.hpp"
// Included after Intersection, inside peri::geo.
// Distances here are metres. The ice has a rough snow layer, a scattering
// body and a polished outer surface. All structures are fixed in the
// planet's local 3D frame. Scale filtering is based on projected area.
inline F frostField(const Frame& frame,V dp,int k){
    auto layer=frame.layers[k];
    layer.salt=int32_t(uint32_t(layer.salt)+0x3c517df9u);
    layer.kind=0;
    return sample<false,true>(layer,dp,-frame.layers[k-1].origin).h;
}
inline V icePass(F thickness){
    // Blue light penetrates the body much farther than red light. The
    // reciprocal quadratic keeps the attenuation smooth and finite.
    F red=1.86f*thickness,green=.55f*thickness,blue=.246f*thickness;
    return V(1/(1+red+.5f*sq(red)),1/(1+green+.5f*sq(green)),1/(1+blue+.5f*sq(blue)));
}
inline V iceDome(V out,V up,F terminator){
    F y=dot(out,up);
    F air=smooth(-.11f,.36f,y);
    V sky=mix(V(.603f,.816f,.96f),V(.057f,.163f,.316f),sqrtF(sat(.12f+1.23f*y)));
    // Only the sky belongs here. The sun is evaluated once, with
    // atmospheric and local visibility, in the microfacet return.
    V earth=mix(V(.078f,.16f,.246f),V(.326f,.488f,.61f),sat(1+y));
    return mix(earth,sky,air)*(.095f*nightfall::left(dot(up,key()))+.905f*terminator);
}
// Every Glacia light volume installed in the frame extends the shared
// stellar projection with the lips of the exposed vents. Marks occupy
// only the nearest hydraulic widths and fall to zero before culling.
struct IceShadow : igneous::AshShadow {
    struct Mouth {Vec center,along,across;float invWidth,fade;};
    std::vector<Mouth> marks;
};
// A resolved layer of skimming snow. The mass, aperture and velocity
// come from the same wind and pressure records as the lofted crystals.
// Advect two overlapping populations of grains through the fixed ice
// frame. Neither sample time nor texture phase depends on the viewer.
inline V skimmingSnow(const Frame& frame,V dp,V n,V ng,F width,F distance,F mu,
                      const glaciology::Sheet& cell,const paleo::Chemistry& bed,
                      F slope,F snow,F light,V powder,V ground){
    F support=smooth(346.f,126.f,distance)*smooth(.711f,.081f,width);
    if(!any(support>0.f))return ground;
    auto flow=airflow::sample(4,n,frame.glacierTime());
    F inv=1/sqrtF(hi(.00001f,n.x*n.x+n.z*n.z));
    V east=V(n.z,0,-n.x)*inv;
    V north=cross(n,east);
    V advection=east*flow.u+north*flow.v;
    advection=advection-ng*dot(ng,advection);
    F speed=sqrtF(hi(.0001f,dot(advection,advection)));
    F mobilized=smooth(4.4f,11.3f,speed);
    V direction=advection*(1/hi(1.f,speed));
    V slip=advection*(.081f+.048f*bed.strain);
    constexpr float duration=2.7f;
    double wave=frame.glacierTime()/duration;
    int tick=int(std::floor(wave));
    float f=float(wave-tick);
    auto channelAt=[&](int k,V p,uint32_t seed){
        auto layer=frame.layers[k];
        layer.kind=0;layer.salt=int32_t(uint32_t(layer.salt)+seed);
        return sample<false,true>(layer,p,-frame.layers[k-1].origin).h;
    };
    // Airborne ice follows the resolved wind. The coarse fraction
    // remains near a fractured lip and creeps along it at a lower
    // speed. Both populations use the same release times and each
    // horizontal field is tied to the planet rather than the eye.
    auto material=[&](int epoch,float age){
        uint32_t salt=uint32_t(epoch)*0x92221355u+0x682338f9u;
        V p=dp-slip*(age*duration);
        F drift=channelAt(10,p,salt);
        V along=direction*(1.147f+.43f*drift);
        F lane=.47f*channelAt(11,p,salt)+.31f*channelAt(11,p+along,salt)+
               .22f*channelAt(11,p-along,salt);
        F fray=channelAt(12,p+direction*(.277f*lane),salt+0x319c7a6bu);
        F ripples=lane+fray*.279f*smooth(.28f,.071f,width);
        F plume=smooth(-.69f,.43f,drift+.423f*ripples);
        return sq(plume)*(.216f+1.52f*smooth(-.13f,.61f,ripples+.17f*drift));
    };
    // The drift reservoir in sim/cryosphere.hpp::sources covers a
    // column. A passing gust cannot move that entire column into a new
    // random patch. Resolve its stationary shelter on the same relief
    // and advect only the replenished, wind-stripped fraction. The
    // model's lift asymptote is .046 kg/m^2, erosion time 117 air s.
    const F swept=lo(cell.drift,F(.046f*(-std::expm1(-duration/117.f))));
    const F share=swept/hi(.000001f,cell.drift);
    F bedDensity=material(0,0.f);
    F pulse=mix(material(tick-1,f+1),material(tick,f),f*f*(3.f-2.f*f));
    F column=(cell.drift-swept)*bedDensity+swept*pulse;
    // For spherical grains 3/(4 rho a) is the extinction from geometric
    // area per unit mass. A 67 micrometre grain gives about 12 m²/kg.
    F optical=11.91f*column+.91f*cell.crystal*bedDensity;
    optical=optical*hi(.19f,1.f-.53f*slope)*(.82f+.39f*snow);
    F slant=optical/hi(.086f,mu+.12f);
    F coverage=support*mobilized*(1-iceflow::extinction(slant));
    V veil=powder*(.71f+.31f*light)+V(.086f,.117f,.144f)*light;
    return iceflow::display(mix(iceflow::linear(ground),iceflow::linear(veil),coverage));
}
// The buried salt and fracture records are cell means. A distant pixel
// covers several of them, especially along its foreshortened radial axis.
// Stretch a world-fixed tangent basis by 1/mu in that direction only.
// This is the symmetric square root of the projected covariance, regular
// at normal incidence. The near limit is exactly the original interpolant.
inline paleo::Chemistry iceColumnMean(const paleo::Archive& table,V n,V ray,F width){
    const auto centre=paleo::sample(table,n);
    const F cosView=-dot(ray,n),mu=hi(.163f,cosView);
    const F cells=(.5f*table.n)*width/mu;
    if(!any(cells>.125f))return centre;
    const V axis=sel(absF(n.y)<.999999f,V(0,1,0),V(1,0,0));
    V east=cross(axis,n);
    east=east*(1/sqrtF(hi(1.e-10f,dot(east,east))));
    const V north=cross(n,east),along=ray+n*cosView;
    const F stretch=1/(mu*(1+mu));
    auto offset=[&](V v){
        return (v+along*(dot(along,v)*stretch))*(width*(1.f/3.f));
    };
    // Centre weight 1/4 and four weights 3/16 at (+/-1/3,+/-1/3)
    // have the pixel's mean and second moment 1/12 on both axes.
    const V a=offset(east+north),b=offset(east-north);
    const auto p=paleo::sample(table,n+a),q=paleo::sample(table,n-a);
    const auto r=paleo::sample(table,n+b),s=paleo::sample(table,n-b);
    const F blend=.75f*smooth(.125f,.5f,cells);
    auto mean=[&](F paleo::Chemistry::* v){
        return mix(centre.*v,((p.*v+q.*v)+(r.*v+s.*v))*.25f,blend);
    };
    using C=paleo::Chemistry;
    return {mean(&C::salt),mean(&C::ridge),mean(&C::trough),mean(&C::snow),
            mean(&C::heat),mean(&C::activity),mean(&C::scour),mean(&C::strain)};
}
namespace snow {inline F patches(const Frame&,V,V,V,F,F,F,F,F&);inline V skin(const Frame&,V,V,V,F,F,F,F&,float);inline V scallops(const Frame&,V,V,F,F);inline F frost(const Frame&,V,F,F);inline F bands(const Frame&,V,V,V,F);}      // snow.hpp
IN_ROCKS V glacial(const Frame& frame,const Intersection& hit,V d,V ng,F footprint,
        F slope,F rough,F pigment,F veinNode,F veinWeight,F visibility,F terminator,
        F diffuse,F direct,F light,F cast,F grain,F lamina,F h,F time,const Horizon* horizon,F skyClosure=0.f)
#ifdef PART_ROCKS
{
    (void)time;
    V n=hit.up,k=key(),dp=hit.dp;
    const F columnWidth=footprint*hi(.163f,-dot(d,ng))/frame.r;
    V wallTone(1.f);F wallSteep=0,wallFrost=0;const bool walls=frame.id==4;if(walls){const auto look=icewall::at(frame,dp,n,ng,h,footprint);ng=look.n;wallTone=look.tone;wallSteep=look.steep;wallFrost=look.frost;}
    bool coupled=glaciology::valid();
    glaciology::Sheet cell{};
    if(coupled)cell=glaciology::sample(n,frame.glacierTime());
    const auto& s=hit.field;
    F t=hit.t*1.e6f;
    // What lies here: the snow and salt of the simulated shell, the cracks that worked, and the forms that stand on it.
    const auto* cap=glacia::atlas.geometry?&glacia::atlas:frame.evolution.table;
    paleo::Chemistry layer{};if(cap)layer=iceColumnMean(*cap,n,d,columnWidth);
    auto track=lineae::trace(frame.ice.eye,dp,footprint*hi(.163f,-dot(d,ng)));
    const V forms=s.ice();const F cliff=forms.x,crushed=forms.y;
    track.stain=hi(track.stain,.35f*layer.salt);
    // An exposed cross-section shows ice bands: strata on scarps and at opened seams.
    const F scarp=smooth(.15f,.84f,slope),bared=sat(scarp+track.open+cliff);
    lamina=lamina*bared;
    const F hue_=sat(.5f+.26f*lamina+.2f*grain);
    F crystals=0;
    if(any(footprint<.012f))crystals=frostField(frame,dp,14)*smooth(.012f,.002f,footprint);
    F bore=0.f,apron=0.f;
    if(frame.ashShadow){
        auto& light=*static_cast<const IceShadow*>(frame.ashShadow);
        for(const auto& lip:light.marks){
            V offset=(d*t-V(lip.center))*lip.invWidth;
            F along=dot(offset,V(lip.along)),across=dot(offset,V(lip.across));
            F range=dot(offset,offset);
            if(!any(range<131.f))continue;
            F cone=footprint*lip.invWidth;
            F filter=smooth(131.f,59.f,range)*smooth(1.6f,.37f,cone)*lip.fade;
            F tear=.164f*grain+.153f*s.ridges+.098f*lamina;
            F cut=absF(across+tear);
            F local=hi(.083f,.213f+.131f*s.sediment+.193f*cell.aperture);
            F width=local+cone;
            F radius=sqrtF(sq(cut/width)+sq(along*.341f));
            F vent=filter*(local/width);
            F vein=vent*smooth(1.37f,.54f,radius);
            bore=hi(bore,vein*sat(.79f+.46f*tear));
            apron=hi(apron,vent*smooth(4.31f,1.2f,radius)*smooth(.81f,1.79f,radius));
        }
    }
    const F striae=.20f*lamina+.116f*crystals;
    // Snow lies where more falls than the dry air takes, some decimetres deep in a year. Where less than ten metres of it have gathered, the wind keeps half of the ice bare. The wind heaps it and strips it in long patches down to old ice. Cliffs hold none, and a crack that works sheds its own.
    const V level=s.bedGradient-n*dot(n,s.bedGradient);
    const F supply=3.4f*layer.snow-1.44f-1.5f*layer.scour-2.f*cliff-.5f*crushed-1.3f*forms.z-1.6f*track.open-.3f*track.stain-1.4f*bore+.8f*apron;
    F lies;F snow=geo::snow::patches(frame,dp,n,level,h-7720.f,footprint,rough,supply,lies);
    // Crushed ice is full of cracks and salt water that froze in them.
    const F brine=sat(.4f*track.stain+.3f*crushed*(1.f-cliff)+bore),fracture=sat(.6f*crushed+.4f*track.open+.3f*bore);
    if(dunes::enabled(4)&&frame.desert.q)snow=mix(snow,F(1.f),smooth(.15f,1.6f,s.desertSand));
    // Thin, dry air that never melts anything: what the wind has cut stays for years, and packed snow is as hard as wood. Blue ice has shallow scallops, a hand wide, that the sun and the wind have eaten.
    F open(1.f);ng=mineral::lean(ng,n,geo::snow::skin(frame,dp,n,level,h-7720.f,footprint,snow,open,.5f)*1.9f+geo::snow::scallops(frame,dp,n,footprint,1.f-snow),1);
    const F mu=sat(-dot(d,ng)),facing=sat(dot(ng,k)),level_=sat(dot(n,k));
    F beam=0.f;
    if(any(terminator>0.f))beam=skylight::direct(frame,n,h,dp);
    const F sunlit=terminator*beam*shadeworld::watts();      // on the ground without its own shadows
    const F solar=visibility*sunlit;
    const V hue=firn::hueOf(h,dot(n,k));
    // The faces of ice that a pixel does not show: scallops, chips and cracks. Snow has no face at all.
    const F iceRough=rough+.004f+.03f*fracture;
    V out=d-ng*(2.f*dot(d,ng));
    F angle=dot(n,out);
    const F scatterWidth=.09f+.25f*sqrtF(iceRough);
    constexpr float WHITE=.9f;      // what a sheet of snow that faces the sun sends back of it
    auto sky=skylight::sample(frame,dp,n,ng,out,h,scatterWidth);
    sky.ambient=skylight::thinSky(n,h)*WHITE*(.5f+.5f*dot(n,ng));
    if(const auto* arc=planetbounce::Sources<4>::get()){
        const F high=hi(0.f,h*1.e-6f-radiometry::base(4));
        auto pass=[&](F,V axis){return radiometry::solar<4>().light(high,hi(0.f,dot(n,axis)));};
        sky.ambient=sky.ambient+planetbounce::irradiance(*arc,ng,n,h,pass)*transmit(1.34f*cell.drift+17.f*cell.crystal);
    }
    sky.ambient=sky.ambient+nightfall::starlit(ng,n,4);
    // A thick cloud lets half of the light through. Snow throws 85% of it back up and the cloud half of that down again, and so on: together .87 of what a clear sky would give, from all sides.
    sky.ambient=sky.ambient+V(.96f,.98f,1.f)*((.87f*WHITE)*shadeworld::watts()*terminator*level_*hi(0.f,skylight::clearBeam(false,level_,h)-cast*beam));
    // What leans sees less sky and more of the bright ground round it.
    const F leans=.5f-.5f*dot(n,ng);
    V fill=sky.ambient+(sky.ambient+hue*(WHITE*cast*sunlit*level_))*(.8f*leans);
    fill=fill*hi(.4f,open);
    if(any(skyClosure>0.f))fill=fill+(hue*(WHITE*.4f*cast*sunlit*level_)-sky.ambient*.45f)*skyClosure;      // walls hide the sky and send on what they get: white walls half of it
    // Snow: grains of some tenths of a millimetre scatter light until nearly all of it comes out again. No mirror; only single crystals near the eye glitter.
    // The sun is a little bluer here than under the thick air of Pelagos, and an eye that sees nothing but snow takes that for white.
    const F spark=pow4(sat((crystals+.029f)*1.24f))*pow16(sat(dot(ng,norm(k-d))));
    V powder=firn::powder(dot(d,k),mu,dot(ng,k),rough+.02f,F(.12f),F(.2f),F(.01f),solar*(WHITE/.711f),terminator,fill,F(0.f),F(.5f),.5f*spark,hue*V(.95f,.925f,.87f),nightfall::left(dot(n,k)));
    const V tint(.60f,.40f,.25f);
    powder=powder*(1.f+.05f*striae)*skylight::display(mix(V(1.f),tint*(.85f+.25f*hue_),.85f*track.stain));      // frost on brine takes it up
    // Ice: light goes in and comes out again where bubbles and cracks turn it round. Water takes the red out of it on the way. Old ice is full of bubbles and pale; what froze under pressure or from still water is clear, dark and blue.
    const F shed=smooth(.12f,.45f,len(level));      // on steep ice neither snow nor frost stays, and old ice breaks off
    const F clear=sat(.85f*smooth(.25f,.85f,layer.heat)+.55f*layer.activity+.5f*track.open+.45f*cliff+.7f*bore+.25f*layer.scour+.4f*shed-.35f*crushed);
    F band(0.f);if(any(snow<1.f)){const V ways=frame.ice.on()?frame.ice.drawn(dp,n):norm(V(n.z,F(0.f),0.f-n.x));const F strong=len(ways);const V flows=ways*(1.f/hi(.001f,strong));band=geo::snow::bands(frame,dp,flows,cross(n,flows),footprint)*(.35f+.65f*strong);}
    const F bubbles=mix(F(.13f),F(.06f),clear)*sq(1.f+.7f*band)*(1.f+6.f*layer.strain+2.f*crushed)*(1.f+.35f*lamina+.25f*grain);      // turns for each metre
    const F salts=sat(track.stain+.9f*hi(0.f,layer.salt-.25f));
    // The top layer transmits some light to the fractured ice below.
    // Count the light that scatters there and comes back through the
    // layer, including repeated returns between the two surfaces.
    const auto slab=iceflow::slab(hi(.04f,bubbles),mix(F(6.f),F(3.2f),clear),mix(F(.14f),F(.032f),clear));
    const V back=V(.65f,.84f,.92f)*(1.f-.35f*salts);
    const V loss=V(1.f)-slab.reflectance*back;
    const V returned=slab.transmittance*slab.transmittance*back*V(1.f/loss.x,1.f/loss.y,1.f/loss.z);
    const V packed=slab.reflectance+returned;
    const V old=mix(packed,V(.62f,.50f,.37f)*(.85f+.3f*hue_),.5f*salts);
    const F vein=frame.ice.on()&&any(snow<1.f)?frame.ice.veins(dp,footprint):F(0.f);
    const V body=mix(mix(old,V(.80f,.84f,.86f),geo::snow::frost(frame,dp,footprint,lies)*(1.f-.8f*shed)),V(.05f,.17f,.25f),.75f*vein);
    const V inside=hue*(solar*WHITE*(.8f*facing+.2f*level_))+fill;
    // Clear walls also receive light through the exposed rim of the
    // shelf. Red is absorbed along that path. A salt crust closes it.
    const F edge=sat(.47f*cliff+.58f*shed+.4f*track.open)*(1.f-salts);
    const V scattered=V(.018f,.24f,.37f)*slab.transmittance*edge;
    V ice=body*inside+scattered*(fill+hue*(level_*sunlit*cast));
    // Its face reflects the sky. Broken and etched faces hide each other at low angles.
    const F grazing=1.f-mu,a2=sq(.09f)+iceRough*.53f,masked=2*mu/hi(.0001f,mu+sqrtF(sq(mu)+a2*sat(1-sq(mu))));
    const F fresnel=(.018f+.982f*pow4(grazing)*grazing)*masked/(1.f+3.f*sqrtF(iceRough));
    const F openSky=sat(1.f-skyClosure);
    const V around=mix(fill*.8f,sky.environment*openSky,smooth(-.12f,.227f,angle));
    ice=ice*(1.f-fresnel)+around*fresnel+V(.962f,.948f,.877f)*hue*(skylight::solar(k,-d,ng,.12f+.18f*fracture,iceRough,.018f)*solar*(1.f-.7f*salts));
    // Down an open crack only what the walls let through arrives.
    const F glass=sat(.61f*track.open+.8f*bore);
    ice=mix(ice,V(.020f,.115f,.21f)*inside,glass);
    light=sqrtF(dot(inside,V(.2126f,.7152f,.0722f)));
    V combined=skylight::display(sel(snow<1.f,mix(ice,skylight::energy(powder),snow),skylight::energy(powder)));
    // Reserve room for atmospheric path radiance above bright
    // ice. A shoulder per passband preserves detail near saturation.
    F lum=dot(combined,V(.2126f,.7152f,.0722f));
    if(polarLight::active()){
        // Recovered sky flux accompanies the projected curtains.
        // Snow redirects the broad component while exposed, smooth ice
        // reflects a narrower portion of the same off-axis emission.
        F optical=(1.34f*cell.drift+17.f*cell.crystal);
        F coated=sat(.12f+.64f*snow+.227f*lamina);
        V albedo=mix(V(.076f,.246f,.339f),V(.832f,.921f,.987f),coated);
        V received=polarLight::down(n,ng,out,h*1.e-6f,fresnel*(1-coated),frame.now);
        F pass=.623f*transmit(optical)*(.32f+.68f*sat(.79f+.27f+.46f*grain));
        V light=received*albedo*(pass*.318309886f);
        combined=spectral::root(combined*combined+light);
    }
    if(cap&&coupled){
        F fluid=sat(2.6f*cell.discharge+.312f*cell.aperture);
        F throat=sat(.69f*bore+.463f*brine);
        F advancing=smooth(.41f,.84f,throat+.129f*cell.pressure);
        F oxide=fluid*advancing*smooth(360.f,39.f,t);
        combined=mix(combined,V(.162f,.491f,.58f)*light+skylight::display(around)*.36f,oxide*.58f);
        combined=skimmingSnow(frame,dp,n,ng,footprint,t,mu,cell,layer,slope,snow,light,powder,combined);
    }
    if(walls){combined=combined*wallTone;const V fresh=powder*wallTone;const F shine=mix(dot(combined,V(.2126f,.7152f,.0722f)),.80f*dot(fresh,V(.2126f,.7152f,.0722f)),.75f*wallSteep);combined=mix(combined,V(1.005f,1.f,.995f)*(shine*1.10f),wallFrost);lum=dot(combined,V(.2126f,.7152f,.0722f));}
    // Snow in full sun is as bright as a picture can show; only the last fifth is bent, so that its shapes stay.
    auto display=[](F x){const F excess=hi(0,x-.80f);return x-excess+excess/sqrtF(1+sq(excess*5.f));};
    V unlit(display(combined.x),display(combined.y),display(combined.z));
    if(metropolis::worldLamps(4)){
        V rho=mineralLight::ice(.12f+.64f*snow+.227f*lamina);
        V extra=mineralLight::stone(d,t,ng,sat(rough),rho);
        V lit=mineralLight::add(combined,extra);
        return mineralLight::retain(hit.t,unlit,V(display(lit.x),display(lit.y),display(lit.z)));
    }
    return unlit;
}
#else
;
#endif
