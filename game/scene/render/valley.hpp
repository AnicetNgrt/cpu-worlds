#pragma once
#include "parts.hpp"
#include "source-work.hpp"
#include "cloud-cells.hpp"
#include "civ-ground.hpp"
#include "ephemeris.hpp"
#include "earth.hpp"
// Pelagos boundary layer. Short-lived ribbons condense above wet, rising
// air. Dry fines detach at exposed, windy sites. Both are transported in
// body coordinates, then integrated against the first opaque contact.
namespace peri::geo::valley {
using shadeworld::D;
using strata::mixHash;
using strata::sample01;
using strata::length;
using strata::smoothD;
using strata::satD;
using loft::point;
// Source kernels draw from either an individual channel (46 m sites)
// or a footprint spanning many of the 128 m drainage links. In the
// latter case a single 8 m tributary crossing the central ray must not
// saturate an entire square kilometre of air. The reservoir level and
// resolved trunk profile remain geographic. Only the local tributary
// contribution is a fractional area, never a camera-dependent lookup.
struct Tributaries {
    static bool integrated(int tier){
        static const int first=[]{
            const char *q="4";
            return q&&*q=='1'?1:q&&*q=='2'?2:q&&*q=='3'?3:4;
        }();
        return tier>=first;
    }
    static hydro::Contact<float> point(const hydro::Chart& c,float bed){
        hydro::Contact<float> result{};
#if __has_include("trunks.hpp")
        if(const auto* sheet=hydro::trunks::resolve({c.face,c.i,c.j})){
            if(!sheet->arcs.empty()){
                const auto bin=sheet->bins.at(c.x,c.y);
                if(bin.first!=bin.last){
                    const auto b=hydro::trunks::sample<true>(*sheet,bin,bed,c.base,0.f,0.f,0.f,c.rest);
                    const float taper=hydro::ramp((bed+60.f)*(1.f/45));
                    result.delta=b.delta*taper;
                    result.cover=b.cover*taper;
                    result.wet=b.wet*taper;
                    result.margin=b.margin;
                }
            }
        }
#endif
        return result;
    }
    static double tributary(const Frame& f,D n){
        if(f.level<=hydro::sea||f.lakeStage>0.f&&f.level<=hydro::sea+f.lakeStage)return 0.;
        // Use the finite 2048 m source aperture of the mist kernel.
        // This is a local optical support, independent of how far
        // upstream a resolved channel can route. Integrate the zero-mean
        // dither, since a site covers multiple links. Volume reaching
        // a lake or sea leaves the terrestrial source term.
        hydro::Node here{};
        here.x=n.x*hydro::R;here.y=n.y*hydro::R;here.z=n.z*hydro::R;
        here.absorb(f.level,f.crust.evolved);
        const double supply=here.rain/(.71+.58*hydro::random01(0x48a593d3u));
        constexpr double pulses=[]{
            double sum=1.;
            constexpr int cells=2048/hydro::span;
            for(int j=1;j<cells;++j)sum=1.+.979*sum;
            return sum;
        }();
        const double mean=supply*pulses;
        if(mean<=0.)return 0.;
        // Positive maximum-entropy distribution under the runoff
        // constraint. The exp(-14/mean) tail begins at the same onset
        // as hydro::shape. Integrate the smooth onset separately from
        // saturated channels and the 24 m bank wetting zone.
        const auto band=[](double q){
            const double radius=std::min(21.,1.43+.936*std::sqrt(q));
            const double skirt=std::min(66.,19.+3.72*radius)-radius;
            double width=0.;
            for(int i=0;i<4;i++){
                double x=(i+.5)*6.;
                double side=1.-.37*hydro::fade((x-.38)/13.6);
                width+=6.*hydro::fade(1.-x/24.)*hydro::fade((skirt-x)/(skirt-.42))*side;
            }
            return 2.*(radius+width);
        };
        double width=0.;
        for(int i=0;i<4;i++){
            const double q=14.+(i+.5)*3.75;
            width+=3.75*std::exp(-q/mean)/mean*hydro::fade((q-14.)/15.)*band(q);
        }
        // Two Gauss-Laguerre knots integrate the open tail [29,infinity).
        width+=std::exp(-29./mean)*(.8535533905932737*band(29.+.585786437626905*mean)
                                   +.1464466094067262*band(29.+3.414213562373095*mean));
        // Unknown bank orientations overlap in projection.
        return (1.-std::exp(-width/hydro::span))*f.chart.taper();
    }
};
#include "dust-opening.hpp"
inline bool lakeMist(){static const bool on=[]{const char* q="1";return q&&*q=='1';}();return on;}
// Open lake water, by its depth.
[[gnu::noinline]] inline double lakeWater(float stage,float margin){const double depth=std::clamp(-double(margin)/2.5,0.,1.);return lakeMist()&&stage>0.f&&margin<0.f?depth*depth*(3.-2.*depth):0.;}
struct Site {
    double lake=0.;
    mutable double veil=0.;      // 1: only the even haze of moist air over the water, 0: mist
    uint32_t seed;
    D up,root,slope;
    double rain,heat,wet,soil,source,light,maritime,offshore,coastal,waterDepth;
    float phase[4]{};
    float level;
    D lamp;
    Vec fines{};
    void prepare(D dir,uint32_t code,int tier,double radius){
        up=dir;seed=code;
        Frame f;
        const bool integrate=Tributaries::integrated(tier);
        if(integrate)f.init<false,Tributaries>(0,dir.x,dir.y,dir.z);
        else f.init(0,dir.x,dir.y,dir.z);
        root=dir*(radius+f.level);
        auto zone=climate::sample(V(up.single()));
        rain=loft::lane(zone.rain);
        heat=loft::lane(zone.temperature);
        D g{0,0,0};
        for(int i=0;i<10-tier;++i)g=g+point(f.layers[i].gradient);
        slope=g-up*g.scalar(up);
        double slopeLength=length(slope);
        double open=1.-smoothD((slopeLength-.176)*1.48);
        double stream=f.riverCover*smoothD((24.-f.riverMargin)/24.);
        if(integrate)stream+=(1.-stream)*Tributaries::tributary(f,dir);
        double shore=smoothD((7878.-f.level)/88.);
        double altitude=satD((f.level-7790.)*.00054);
        wet=satD(.701*shore+.84*stream+.59*rain+.31*open*rain+.23*altitude);
        soil=(1.-smoothD((rain-.133)*3.11))*smoothD((heat-.46)*2.87)
            *smoothD((f.level-7790.)/31.)*open*(1.-stream);
        if(soil>0.)soil*=DustGround::exposure(dir,f,tier,code);
        if(soil>0.){
            // Infer the scattering albedo of detached mineral grains
            // from the two-stream diffuse reflectance of their bed.
            earth::Spot<float> material{};
            material.dry=1.f;material.slope=float(slopeLength);
            const auto bed=earth::ground<float>(float(up.x),float(up.y),float(up.z),
                                                material,float(DustGround::inlet(tier)/radius));
            // Both the ground and the loft take square roots of power.
            auto lifted=[](float x){return 2.f*x/(1.f+x*x);};
            fines=Vec{lifted(bed.sand.x),lifted(bed.sand.y),lifted(bed.sand.z)};
        }
        level=f.level;
        lake=lakeWater(f.lakeStage,f.riverMargin);
        coastal=shore;
        waterDepth=std::max(0.,7790.-f.level-f.raw);
        maritime=smoothD((7791.-f.level)*.9);
        if(tier==0&&waterDepth>0.){
            // Evaluate the geodetic carrier phase at the material site.
            // A change of observer or image partition cannot change it.
            for(int i=0;i<4;i++){
                auto [k,salt,gain]=swellfield::Refraction::patches[i];
                auto field=f.layers[k];
                field.salt=int32_t(uint32_t(field.salt)*2u+salt);
                field.phaseX*=2.f;field.phaseY*=2.f;field.phaseZ*=2.f;
                auto q=sample<false,true>(field,V(0),-2.f*f.layers[k-1].origin);
                phase[i]=loft::lane(q.h)*gain;
            }
        }
        offshore=smoothD((7790.-f.level-f.raw-5.)/126.);
        source=(.423+.721*wet)*(.61+.51*open)*(.813+.462*sample01(seed+11));
        if(dunes::enabled()){const double dry=dunes::barren(dir.x,dir.y,dir.z);source*=1.-.97*dry;wet*=1.-.80*dry;}
        if(!ephemeris::enabled())illuminate(shadeworld::solar,1.);
    }
    // Only the source geometry and climate live as long as a site.
    // The projected orientation and attenuated lamp belong to this draw.
    void illuminate(D pole,double flux){
        double exposure=satD((up-slope).unit().scalar(pole));
        double day=smoothD((up.scalar(pole)+.126)*4.67);
        light=day*(.212+.788*smoothD(1.81*exposure));
        V beam=daylight::sun(10.f).light(std::max(0.f,level-7750.f)*1.e-6f,float(up.scalar(pole)));
        lamp=D{1.083*loft::lane(beam.x),1.142*loft::lane(beam.y),1.302*loft::lane(beam.z)}*flux;
    }
};
// Short-lived droplets leave an exposed breaking crest before fine
// mist mixes into the larger transported columns. Reconstruct the
// pressure and wind-sea waves at launch using the same two refracting
// potentials as the liquid. A material site keeps its launch clock
// even as the local pressure and wind change.
struct Spindrift {
    double height=0,source=0,shore=0;
    float east=0,north=0,significant=0,fraction=0;
    void sample(double hs,double windSea,double depth,double wind){
        height=std::min(hs,.78*depth);
        shore=smoothD((hs-.39*depth)/(.12+.46*hs));
        double spume=smoothD((wind-7.)/10.)*(.46+.54*windSea);
        double activity=shore+(1.-shore)*spume;
        source=activity*smoothD((height-.09)/.98);
    }
    void release(loft::Air& out,const Site& s,D origin,D flow,D side,double wind,
                 double lift,double flux,D direct,D ambient)const{
        constexpr double gravity=9.81;
        double life=1.81+.476*sample01(s.seed+65);
        double offset=19.81*sample01(s.seed+68);
        double date=out.view.preciseTime()*(4./life)+offset;
        double serial=std::floor(date),age=date-serial;
        double launchDate=(serial-offset)*(.25*life);
        // Share the pressure moments at the current weather epoch.
        // Looking up past weather for old drops would make them jump
        // whenever an interpolation interval is retired.
        Vec n=s.up.single();
        float c=std::sqrt(n.x*n.x+n.z*n.z),inv=1.f/std::max(c,1.e-7f);
        Vec course={(east*n.z-north*n.x*n.y)*inv,north*c,(-east*n.x-north*n.z*n.y)*inv};
        double wave[4]{},tilt[4]{};
        auto point=s.up*1.e7;
        swellfield::Spectrum::carriers(significant,fraction,n,course,
            [&](int bank,int j,float amplitude,float positive,float negative){
                const auto& m=swellfield::modes[bank*6+j];
                int k=2*bank;
                double f=point.scalar(loft::point(m.axis))*m.frequency;
                double q=f-std::floor(f)+s.phase[k]*swellfield::Refraction::u[j]
                    +s.phase[k+1]*swellfield::Refraction::v[j];
                double vertical=s.up.scalar(loft::point(m.axis));
                double steep=m.wavenumber*(1.-vertical*vertical);
                constexpr double tau=6.283185307179586;
                double a=(q+m.seed-m.rate*launchDate)*tau;
                double b=(q+.173+.6322*m.seed+m.rate*launchDate)*tau;
                double step=m.rate*(.25*life)*tau;
                // Both directions use equal frequencies. The next
                // launch advances a forward wave and retards its mate.
                double turn=std::cos(step),rise=std::sin(step);
                double x=positive*std::cos(a)+negative*std::cos(b);
                double y=positive*std::sin(a)-negative*std::sin(b);
                for(int i=0;i<4;i++){
                    wave[i]+=amplitude*x;tilt[i]+=amplitude*x*steep;
                    double z=x*turn-y*rise;
                    y=x*rise+y*turn;x=z;
                }
            });
        double advection=std::min(36.,.78*wind);
        double jet=std::sqrt(gravity*height);
        for(int i=0;i<4;i++){
            uint32_t state=s.seed+uint32_t(int64_t(serial)-i)*0xdb4f0b91u;
            auto random=[&](int k){return sample01(state+k);};
            double u=(i+age)*.25,t=u*life;
            double surface=wave[i],convergence=tilt[i];
            double crest=smoothD((convergence+.016)/.029);
            double breaking=shore*.42+(1.-shore*.42)*crest;
            double envelope=breaking*smoothD(11.*u)*smoothD(3.1*(1.-u));
            if(envelope<=0.)continue;
            double launch=surface/std::sqrt(1.+.896*.896*surface*surface);
            launch*=smoothD((s.waterDepth-.62)/5.58);
            double drag=.142+.178*random(1);
            double impulse=-drag*std::expm1(-t/drag);
            double rise=jet*(.49+.32*random(2)),fall=.21*lift-gravity*drag;
            double cross=jet*(random(3)-.5)*.81;
            double z=launch+.092+fall*t+(rise-fall)*impulse;
            double radius=.104+.029*height+(.27+.18*random(4))*t;
            envelope*=smoothD((z+radius)/(.21+radius));
            if(envelope<=0.)continue;
            D initial=flow*(.32*jet)+side*cross+s.up*rise;
            D terminal=flow*advection+s.up*fall;
            D center=origin+terminal*t+(initial-terminal)*impulse+s.up*(launch+.092);
            D velocity=initial+(terminal-initial)*(impulse/drag);
            // The jet trails along the air stream. Its optical cross
            // section is conserved as the entrained volume expands.
            double width=radius*(1.72+.091*advection);
            double area=(.091+.024*height)*flux*envelope;
            double tau=area/(radius*width);
            out.add(center,velocity,radius,width,tau,direct,ambient,
                    s.light,1.27,random(5),u*2.7);
        }
    }
};
struct Bank {
    loft::Air volume;
    bool hasPressure=false;
    unsigned circulation=0;
    float span=0.f;
    static bool wetSoil(){
        static const bool active=[]{
            const char *q="1";
            return q&&q[0]=='1'&&!q[1];
        }();
        return active;
    }
    // The active pressure parcel already includes transported rain
    // and snow. March them once along the actual emitter segment.
    // The fixed scalar order makes AVX2 and AVX-512 reductions equal.
    float transmission(D origin,double meters,int tier)const{
        // Integration order follows the emitter spacing fixed to the
        // globe. Approaching a plume never changes its sample count.
        const int count=tier==3?24:tier==2?16:8;
        float len=float(meters)*.000001f;
        V star=key(),start(volume.eye.single()),delta(origin.single());
        pelagic::Medium layer{10.f,span,volume.view.time,start*1.e-6f,star};
        float sum=0;
        for(int k=0;k<count;k+=8){
            F step;
            for(unsigned i=0;i<sizeof(F)/4;i++)step.v[i]=(k+.5f+float(i&7))*(1.f/count);
            V loc=(start+delta*step)*1.e-6f;
            auto current=layer.motion(norm(loc));
            auto cell=layer.parcel<false,true>(loc,peri::len(loc)-10.f,F(.000093f),F(len/count),current);
            for(int i=0;i<8;i++)sum+=cell.sigma.v[i];
        }
        return std::exp(-std::min(17.f,sum*(len/count)));
    }
    GardenBand band{};
    static constexpr auto& pitch=DustGround::pitch;
    void release(loft::Air& output,Site& s,D origin,double scale,int tier,double fade)const{
        const auto& view=volume.view;
        const auto& base=atmosphere::fields[0];
        release(output,s,origin,scale,tier,fade,nullptr,view,base);
    }
    void release(loft::Air& output,Site& s,D origin,double scale,int tier,double fade,
                 const float* cloud,const Camera& view,const atmosphere::Field& base)const{
        if(s.lake>0.)releaseAs<true>(output,s,origin,scale,tier,fade,cloud,view,base);
        else releaseAs<false>(output,s,origin,scale,tier,fade,cloud,view,base);
    }
    template<bool LAKE> [[gnu::noinline]] void releaseAs(loft::Air& output,Site& s,D origin,double scale,int tier,double fade,
                 const float* cloud,const Camera& view,const atmosphere::Field& base)const{
        double sea=base.valid()&&base.current.size()>=atmosphere::swells?s.offshore:0.;
        // Bathymetric slope cannot launch thermal columns through
        // open water. Here only the spindrift and weather remain.
        bool coupled=base.valid()&&base.current.size()>=atmosphere::swells&&nimbus::synopticWind();
        double ocean=coupled?std::max(sea,s.maritime):sea;
        auto slope=ocean>0?s.slope*(1.-ocean):s.slope;
        const auto breeze=transport::Wind::read(0,s.up,slope,scale,view.time);
        double speed=length(breeze.speed);
        D flow=breeze.speed*(1./std::sqrt(.631+speed*speed));
        D side=s.up.cross(flow);
        // Keep clocks and parcel identities independent of the current
        // wind. A faster supply stretches the plume without restarting it.
        double phase=sample01(s.seed+6);
        double rate=(tier==0?3.81:tier==1?7.53:tier==2?11.2:17.1);
        double life=scale*(.827+.379*phase)/rate;
        double meanSpeed=std::min(1.47*rate,speed*(.671+.251*sample01(s.seed+9)));
        double lift=std::clamp(.431*breeze.vertical+.186*slope.scalar(breeze.speed),-.69,1.52);
        double surplus=.449*breeze.moisture+.493*s.wet+.27*s.rain+.123*lift-.211*s.heat;
        Spindrift spray;
        double condensation=smoothD((surplus-.121)*1.84)*s.source;
        // A lake is wet without end, but mist stands over it only in two cases. After a long night the air is colder than the water, which then steams until the sun has warmed the air; wind blows that away.
        // Or the air itself is nearly full of water. Both kinds lie low and wide.
        if constexpr(LAKE)if(coupled){
            const double humidity=loft::lane(nimbus::vapor(0,nimbus::uv(V(s.up.single())),view.preciseTime()).a);
            double dawn=0.;
            if(ephemeris::enabled()){
                const auto& now=ephemeris::sun().key;
                static const ephemeris::Frame hour=ephemeris::rotate(ephemeris::sea.axis.unit(),std::copysign(6.283185307/24.,ephemeris::sea.spin));
                const auto before=hour.forward(now);      // where the sun stood an hour ago
                const double high=s.up.scalar(D{now.x,now.y,now.z}),was=s.up.scalar(D{before.x,before.y,before.z});
                dawn=smoothD((high-was)/.08)*smoothD((high+.55)/.40)*(1.-smoothD((high-.10)/.32))*(1.-smoothD((speed*(std::log1p(10./.091)/std::log1p(1600./.091))/std::max(.05,breeze.shear)-3.5)/6.))*smoothD((humidity-.18)/.30);
            }
            const double damp=smoothD((humidity-.74)/.20);
            const double fog_=std::max(.80*dawn,.55*damp);s.veil=1.-fog_/(fog_+.10);
            condensation*=1.-s.lake*(1.-std::max(.13,fog_));
        }
        if(coupled&&s.coastal>0.){
            // A wet surface supplies vapour. Compare the height a
            // parcel reaches to the saturation deficit, using the
            // 2380 m lifting scale of the shared hydrometeor solver.
            double humidity=loft::lane(nimbus::vapor(0,nimbus::uv(V(s.up.single())),view.preciseTime()).a);
            double rise=.108*scale+.34*life*std::max(0.,lift);
            double deficit=2380.*(1.-humidity)-rise;
            double saturated=smoothD((146.-deficit)/236.);
            double fog=saturated*(.29+.46*satD(lift));
            double drift=0.;
            if(ocean>0.){
                auto wave=swellfield::sample(V(s.up.single()),view.preciseTime());
                double height=std::max(0.f,loft::lane(wave.significant));
                double windSea=loft::lane(wave.shortSea);
                // Depth-limited surf and short wind waves both break.
                // Spray reaches a few wave heights. A large plume
                // kernel receives only that fraction of spray.
                double breaker=smoothD((height-.34*s.waterDepth)/(.12+.72*height));
                double white=smoothD((speed-4.)/13.)*(.23+.77*windSea);
                double waves=1.-(1.-.61*breaker)*(1.-white);
                double reach=height*(1.14+1.7*windSea);
                drift=waves*reach/(.126*scale+reach);
                if(tier==0&&s.waterDepth>0.){
                    spray.sample(height,windSea,s.waterDepth,speed);
                    spray.significant=float(height);spray.fraction=float(windSea);
                    spray.east=loft::lane(wave.east);spray.north=loft::lane(wave.north);
                }
            }
            if constexpr(LAKE)condensation*=1.-s.coastal*(1.-s.lake)*(1.-(fog+(1.-fog)*ocean*drift));else condensation*=1.-s.coastal*(1.-(fog+(1.-fog)*ocean*drift));
        }
        // A stress threshold for grains at the surface must reference
        // a common height. Advection still sees the wind at plume scale.
        static const bool surfaceWind=[]{
            const char* p="1";
            return p&&p[0]=='1'&&!p[1];
        }();
        // Wind::read returns the neutral logarithmic gain at this tier.
        // Transfer the four sampling heights to a 10 m wind over soil.
        const double reference=std::log1p(10./.091)/std::log1p(1600./.091);
        const double driving=surfaceWind?speed*(reference/breeze.shear):speed;
        double dust=smoothD((driving-4.38)*.181)*s.soil;
        if(dust>0.&&wetSoil()&&nimbus::water()){
            // S4 slot zero stores rain and snow reaching the source.
            // Convert its 152 s drain response to a water-equivalent
            // depth. Approximate the fraction of loose 20 um particles
            // which escape wetting by independent surface contacts.
            const auto runoff=nimbus::deposit(V(s.up.single()),view.preciseTime());
            const double water=double(loft::lane(runoff.c))+double(loft::lane(runoff.d));
            dust*=std::exp(-water*(152./(3600.*.020)));
        }
        double strength=std::max(condensation,dust*.73)+spray.source;
        if(strength<.001)return;
        double dry=dust*.73/(dust*.73+condensation+spray.source);
        double gust=.61+.37*std::sin((view.preciseTime()/(life+3.1)+phase)*4.27+4.18*s.up.y);
        double flux=fade*strength*(.61+.84*gust)*(1.-.516*s.maritime);
        if(coupled){
            // Leave the unresolved forward scattering peak on the
            // original ray. The broad phase lobe sees the remaining
            // transport depth. Dry grains keep their original depth.
            flux*=1.-s.coastal*(1.-dry)*.61;
        }else if(sea>0){
            auto state=swellfield::sample(V(s.up.single()),view.preciseTime());
            double breaking=smoothD((state.significant.v[0]-1.7)*.105);
            flux*=1.-sea*(.94-.32*breaking);
        }
        D pole=shadeworld::solar;
        D direct{},ambient{};
        if(ephemeris::enabled()){
            const auto& sun=ephemeris::sun();
            pole={sun.key.x,sun.key.y,sun.key.z};
            // Incoming flux at the source, not a second cloud light
            // in front of the receiver. A sphere presents pi r^2 to
            // a collimated beam over 4 pi steradians. Loft::phase has
            // unit angular mean and loft::cloud applies its own albedo.
            foliage::Field incoming;
            V up(s.up.single());
            // Sample the same directional pressure shadow as the ground.
            // At launch the projected (1-r²)^(5/2) kernel has one-axis
            // standard deviation R/3. Even the widest inlet stays under
            // the 78 m threshold for a view-dependent surface footprint.
            static const bool local=[]{
                const char* p="1";
                return p&&p[0]=='1'&&!p[1];
            }();
            const auto* sky=local?foliage::flux.aperture:nullptr;
            incoming.at(up,F(float(std::max(7790.,s.level+.09*scale))),view.time,
                sky,local?float(scale*(.043/3.)):0.f,cloud);
            double visible=satD((s.up-slope).unit().scalar(pole));
            s.light=.212+.788*smoothD(1.81*visible);
            V tint=mix(V(.861f,.887f,.92f),V(s.fines),F(float(dry)));
            V sigma=tint*tint;
            V scatter=foliage::display(sigma*incoming.keyLight*.25f);
            V isotropic=(incoming.up+incoming.down+incoming.rim*4.f)*(1.f/6.f);
            V fill=foliage::display(sigma*(isotropic+incoming.red*.25f));
            direct={loft::lane(scatter.x),loft::lane(scatter.y),loft::lane(scatter.z)};
            ambient={loft::lane(fill.x),loft::lane(fill.y),loft::lane(fill.z)};
        }else{
            double day=smoothD((s.up.scalar(pole)+.023)*4.76);
            double dusk=smoothD((s.up.scalar(pole)+.108)*8.71);
            ambient=(D{.658,.774,.845}*(1.-dry)+point(s.fines)*(.687*dry))*(.0011+.064*dusk+.589*day);
            ambient=ambient+D{.154,.072,.036}*(dusk*(1.-day)*(.31+.69*s.maritime));
            direct=D{.861,.887,.92}*(1.-dry)+point(s.fines)*dry;
            direct={direct.x*s.lamp.x,direct.y*s.lamp.y,direct.z*s.lamp.z};
        }
        if(airflow::valid()){
            float h=float(std::max(7790.,s.root.scalar(s.up)-1.e7)+.09*scale);
            float epoch=base.fraction(view.time);
            auto column=met::planet(0,epoch,V(s.up.single()),h*1.e-6f);
            double veil=std::clamp(double(loft::lane(column.light)),0.,1.);
            if(ephemeris::enabled()){
                if(hasPressure)flux*=transmission(origin,length(origin),tier);
            }else{
                double trapped=0;
                D diffuse{};
                if(hasPressure){
                    V n(s.up.single());
                    auto chart=nimbus::uv(n);
                    nimbus::Stack stack(view.time);
                    auto cell=stack.query(chart,h*1.e-6f);
                    auto rain=stack.query<true>(chart,h*1.e-6f);
                    // Match the broad solar estimate used by Weather at
                    // the same height above the reference sphere.
                    F path=cell.overhead*smooth(.02562f,.02283f,h*1.e-6f)
                        +.051300f*rain.overhead*smooth(.02499f,.02259f,h*1.e-6f);
                    double clear=nimbus::Stack::direct(path,dot(n,key())).v[0];
                    veil=veil*(1.-0.766000)+0.766000*clear;
                    flux*=transmission(origin,length(origin),tier);
                    // The same multiple-scattering field that lights the
                    // cloud base also illuminates the droplets beneath.
                    auto sun=ephemeris::sun();
                    F mu=dot(n,key()),amber=dot(n,sunlight());
                    F light=float(sun.mainFlux),rim=float(sun.amberFlux);
                    F sky=smooth(-.159f,.102f,mu)*light+.112f*smooth(-.157f,.102f,amber)*rim;
                    F raised=cell.overhead*smooth(.02562f,.02283f,h*1.e-6f);
                    F total=stack.query(chart,F(.00779f)).overhead;
                    F ratio=.76f+2.18f*smooth(.036f,5.67f,total);
                    F above=ratio*raised+.136f*rain.overhead;
                    F below=ratio*hi(0,total-raised);
                    V lift=pelagic::Slab::diffuse(above,below,F(0),mu,amber,light,rim,sky);
                    diffuse=D{std::sqrt(lift.x.v[0]),std::sqrt(lift.y.v[0]),std::sqrt(lift.z.v[0])}*0.96000;
                    trapped=1.000000*smooth(.31f,2.38f,above).v[0]*(1.-.56*dry);

                }
                ambient=ambient*(.575+.425*veil);
                direct=direct*((.198+.802*veil)*(1.-trapped)+std::sqrt(veil)*trapped);
                ambient=ambient*(1.-trapped)+diffuse*trapped;
            }
            // Atmospheric extinction between emitter and receiver.
            double humid=smoothD((breeze.moisture-.347)*3.29);
            double extinction=.000031+.000463*humid*(1.-veil);
            flux*=.975/(1.+extinction*length(origin));
        }
        if(spray.source>0.){
            double lofted=flux*spray.source/strength;
            spray.release(output,s,origin,flow,side,speed,lift,lofted,direct,ambient);
            flux-=lofted;
        }
        constexpr int packets=4;
        double date=view.preciseTime()*(packets/life)+sample01(s.seed+15)*28.3;
        double frame=std::floor(date),fraction=date-frame;
        for(int i=0;i<packets;i++){
            uint32_t state=s.seed+uint32_t(int64_t(frame)-i)*0x871a62cdu;
            auto random=[&](unsigned q){return sample01(state+q);};
            double u=(i+fraction)/packets,time=u*life;
            double envelope=smoothD(u*6.37)*smoothD((1.-u)*3.23);
            // The analytic solution of dv/dt = (v_air-v)/drag retains
            // momentum near the inlet. Buoyancy dissipates downstream.
            double drag=life*(.173+.169*random(1));
            double impulse=-drag*std::expm1(-time/drag);
            double distance=meanSpeed*(time-.543*impulse);
            double crosswind=random(2);
            if(dry>0.){
                // Adjacent emissions share a gust. Integrate the linear
                // wind interpolation over one interval on each side.
                const uint32_t step=0x871a62cdu;
                const double pair=sample01(state+step+2u)+sample01(state-step+2u);
                crosswind+=dry*.25*(pair-2.*crosswind);
            }
            double lateral=rate*(crosswind-.5)*.81;
            double initial=rate*(.351-.231*dry)*(.73+.612*random(3));
            double terminal=std::clamp(.38*lift-.021*rate,-.082*rate,.129*rate);
            double height=(scale*(.0181+.067*phase)+terminal*time+(initial-terminal)*impulse)*(1.-.436*s.maritime);
            if(sea>0)height*=1.-.78*sea;
            D center=origin+flow*distance+side*(lateral*impulse)+s.up*height;
            D tangent=flow*(meanSpeed*(.457+.543*impulse/drag))+
                      side*(lateral*(1.-impulse/drag))+s.up*(initial+(terminal-initial)*impulse/drag);
            double radius=scale*(.043+.119*u)*(.72+.56*random(4));
            if(sea>0)radius*=1.-.43*sea;
            double extent=radius*(2.377+.736*meanSpeed/rate+.873*random(5));
            if(sea>0)extent*=1.+1.47*sea;
            if constexpr(LAKE){height*=1.-.72*s.lake*(1.-s.veil);radius*=1.+1.1*s.lake*s.veil;center=origin+flow*distance+side*(lateral*impulse)+s.up*height;extent*=1.+(2.2+2.*s.veil)*s.lake;}
            if(dry>0.){
                // A finite release advects through L in one packet interval.
                // Its variance L²/12 adds to the axial kernel variance a²/9.
                // Preserve radius × extent, hence the integrated optical mass.
                const double travel=flow.scalar(tangent)*(life/packets);
                const double stretch=std::sqrt(1.+.75*dry*travel*travel/(extent*extent));
                extent*=stretch;radius/=stretch;
            }
            double thickness=flux*(.231-.091*u)*envelope*(.727+.48*random(6));
            if constexpr(LAKE)thickness*=1.-.45*s.lake;
            output.add(center,tangent,radius,extent,thickness,direct,ambient,
                       s.light,1.83,random(7),u*3.48);
        }
    }
    template<class List> void emit(int tier,List& requests)const{
        const auto& view=volume.view;
        constexpr double radius=1.e7;
        double scale=pitch[tier];
        if(cloudcells::on()){
            cloudcells::walk(view,volume.eye,radius,scale,3.63*scale,17800.,[&](int ax,int i,int j,double side){
                const int a=(ax+1)%3,b=(ax+2)%3;const double x=(i+.5)*scale,z=(j+.5)*scale,y=std::copysign(std::sqrt(std::max(0.,radius*radius-x*x-z*z)),side);const int k=int(std::floor(y/scale));
                for(int q=k-2;q<=k+2;q++){
                    int cell[3];cell[ax]=q;cell[a]=i;cell[b]=j;
                    const unsigned seed=unsigned(cell[0])*pitchX+unsigned(cell[1])*pitchY+unsigned(cell[2])*pitchZ+unsigned(274+tier*951)*0x7d13addbu;
                    if(sample01(seed)>.473)continue;
                    const auto place=[&](int s){return scale*(cell[s]+.117+.766*sample01(seed+s+1));};
                    const D site{place(0),place(1),place(2)};const double l=length(site);
                    if(std::abs(l-radius)>.38*scale||cloudcells::face(site)!=ax)continue;
                    const D unit=site*(1./l);if(possible(unit,scale))requests.push_back({unit,site,seed,tier});
                }
            });
            return;
        }
        D surface=volume.eye.unit()*radius;
        double xyz[3]={surface.x,surface.y,surface.z};
        int ax=std::abs(xyz[0])>std::abs(xyz[1])?0:1;
        if(std::abs(xyz[2])>std::abs(xyz[ax]))ax=2;
        int a=(ax+1)%3,b=(ax+2)%3;
        const int c0=int(std::floor(xyz[a]/scale)),c1=int(std::floor(xyz[b]/scale));
        constexpr int reach=12;
        // Each emitting cell is fixed to the body, even through forecast
        // changes. Reuse its address while the shell chart is unchanged.
        struct Cell { D direction,loc; uint32_t key; };
        struct Chart { int axis=-1,u=0,v=0;std::vector<Cell> cells; };
        thread_local Chart history[4];
        Chart& chart=history[tier];
        int face=ax+(xyz[ax]<0?3:0);
        if(chart.axis!=face||chart.u!=c0||chart.v!=c1){
            chart.cells.clear();
            chart.axis=face;chart.u=c0;chart.v=c1;
            for(int j=c1-reach;j<=c1+reach;j++)for(int i=c0-reach;i<=c0+reach;i++){
                double x=(i+.5)*scale,z=(j+.5)*scale;
                double y=std::copysign(std::sqrt(std::max(0.,radius*radius-x*x-z*z)),xyz[ax]);
                int k=int(std::floor(y/scale));
                for(int q=k-2;q<=k+2;q++){
                    int cell[3];cell[ax]=q;cell[a]=i;cell[b]=j;
                    unsigned seed=unsigned(cell[0])*pitchX+unsigned(cell[1])*pitchY+
                        unsigned(cell[2])*pitchZ+unsigned(274+tier*951)*0x7d13addbu;
                    if(sample01(seed)>.473)continue;
                    auto place=[&](int side){return scale*(cell[side]+.117+.766*sample01(seed+side+1));};
                    D site{place(0),place(1),place(2)};
                    double l=length(site);
                    if(std::abs(l-radius)>.38*scale)continue;
                    D unit=site*(1./l);
                    chart.cells.push_back({unit,site,seed});
                }
            }
        }
        for(const auto& cell:chart.cells){
            if(length(cell.direction*radius-surface)>10.6*scale)continue;
            if(possible(cell.direction,scale))
                requests.push_back({cell.direction,cell.loc,cell.key,tier});
        }
    }
    struct Request {D unit,loc;uint32_t seed;int tier;};
    struct Memo {D loc{};Site value{};int tier=-1;};
    static constexpr unsigned packet=8;
    // The sources, their light and their parcels depend on the camera and
    // the clock alone. One cast per view makes them for the whole picture.
    // Every strip or piece clips its own list from it. Each round is
    // open to all threads that arrive: sizes, ground of a source, light of
    // eight sources, release of a source. The order of the parcels is the
    // order of the requests, whoever made them.
    struct Lit {D origin;double fade=0;float value=0;bool kept=false,packed=false;};
    source_work::Batch sizes,grounds,lights,batch;
    std::vector<Request> found[4],requests;
    std::vector<Site> places;
    std::vector<Lit> lit;
    std::vector<decltype(volume.parcels)> parcels;
    std::shared_ptr<Bank> cast;
    std::atomic<bool> ready{false};
    float altitude=0.f;

    // Before resolving terrain, intersect the complete allowed bank of
    // elevations with the farthest possible source and the same linear
    // side-plane tests used at launch. A plane rejects only if both
    // endpoints fail. The extra centimeter covers roundoff in meters.
    bool possible(D unit,double scale)const{
        constexpr double radius=1.e7,guard=.01;
        double square=unit.scalar(unit);
        double h=volume.eye.scalar(unit)/square-radius;
        D near=unit*(radius+h)-volume.eye;
        double maximum=(cloudcells::on()?cloudcells::far(volume.view,scale):10.42*scale)+guard;
        double rest=maximum*maximum-near.scalar(near);
        if(rest<0)return false;
        double gap=std::sqrt(rest/square)+guard;
        double low=std::max(100.,h-gap),high=std::min(17800.,h+gap);
        if(low>high)return false;
        D a=unit*(radius+low)-volume.eye,b=unit*(radius+high)-volume.eye;
        const auto& view=volume.view;
        double za=point(view.forward).scalar(a),zb=point(view.forward).scalar(b);
        double bound=3.63*scale+guard;
        if(std::max(za,zb)< -bound)return false;
        auto visible=[&](D axis,double k){
            double x=axis.scalar(a),y=axis.scalar(b);
            double ua=za*k+bound*(1.+k),ub=zb*k+bound*(1.+k);
            return !((x>ua&&y>ub)||(-x>ua&&-y>ub));
        };
        return visible(point(view.up),view.tanHalf)&&
               visible(point(view.right),view.tanHalf*double(view.w)/view.h);
    }
    static Site resolve(const Request& q){
        static source_work::Archive<Memo> archive;
        auto same=[&](const Memo& m){
            return m.tier==q.tier&&m.value.seed==q.seed&&m.loc.x==q.loc.x&&
                   m.loc.y==q.loc.y&&m.loc.z==q.loc.z;
        };
        auto create=[&](){
            Memo m;
            m.tier=q.tier;m.loc=q.loc;
            m.value.prepare(q.unit,q.seed,q.tier,1.e7);
            // Only the soil fraction can donate loose material. The
            // geographic column excludes snow, rock, grass and trees.
            // Wetting by current deposition is evaluated at release.
            static const bool bare=[]{
                const char* p="1";
                return p&&p[0]=='1'&&!p[1];
            }();
            if(bare&&m.value.soil>0.&&biosphere::active.header){
                V up(q.unit.single());
                const auto c=terrestrial::sample<true>(up,climate::sample(up),ecology::region(up));
                m.value.soil*=satD(loft::lane(c.soilCover));
            }
            return m;
        };
        return archive.get(mixHash(q.seed),same,create).value;
    }
    void survey(unsigned tier){
        if(cloudcells::on()||altitude<17801.+10.43*pitch[tier])emit(int(tier),found[tier]);
    }
    void gather(){
        for(auto& f:found){requests.insert(requests.end(),f.begin(),f.end());f=std::vector<Request>();}
        const unsigned n=unsigned(requests.size());
        places.resize(n);lit.resize(n);parcels.resize(n);
        grounds.publish(n);lights.publish((n+packet-1)/packet);batch.publish(n);
    }
    void settle(unsigned k){if(k<requests.size())places[k]=resolve(requests[k]);}
    void shine(unsigned k){
        if(requests.empty())return;
        const auto& view=volume.view;
        const auto stop=std::min<unsigned>(requests.size(),(k+1)*packet);
        static const bool batchLight=[]{
            const char* text="1";
            const char* main="1";
            return text&&*text=='1'&&!text[1]&&main&&*main=='1'&&!main[1];
        }();
        const auto* sky=batchLight&&ephemeris::enabled()?foliage::flux.aperture:nullptr;
        // Unrelated inlets often touch separate shadow tiles. Integrate
        // their direct stellar paths together, in fixed planet coordinates.
        // Leave the mixed twilight weight to the standard surface routine.
        const bool pack=sky&&sky->supportWeight>0.f&&nimbus::water()&&atmosphere::fields[0].valid();
        unsigned points[packet];int count=0;
        for(unsigned j=k*packet;j<stop;++j){
            const int tier=requests[j].tier;
            double scale=pitch[tier];
            D origin=places[j].root-volume.eye;
            double fade=cloudcells::on()?cloudcells::fade(view,scale,length(origin)):smoothD((10.42-length(origin)/scale)*.268);
            if(fade<=0.)continue;
            double bound=3.63*scale;
            double d=point(view.forward).scalar(origin);
            double tx=view.tanHalf*double(view.w)/view.h;
            if(d < -bound)continue;
            if(std::abs(point(view.up).scalar(origin))>d*view.tanHalf+bound*(1.+view.tanHalf))continue;
            if(std::abs(point(view.right).scalar(origin))>d*tx+bound*(1.+tx))continue;
            auto& q=lit[j];q.origin=origin;q.fade=fade;q.kept=true;
            if(pack)points[count++]=j;
        }
        if(count){
            static_assert(packet<=sizeof(F)/sizeof(float));
            V n;F h,cone;
            for(unsigned i=0;i<sizeof(F)/4;i++){
                const unsigned j=points[i<unsigned(count)?i:0];
                const auto& p=places[j];const int tier=requests[j].tier;
                const auto a=p.up.single();
                n.x.v[i]=a.x;n.y.v[i]=a.y;n.z.v[i]=a.z;
                h.v[i]=float(std::max(7790.,p.level+.09*pitch[tier]))*1.e-6f;
                cone.v[i]=float(pitch[tier]*(.043/3.))*1.e-6f;
            }
            V pos=n*(10.f+h);
            const F u=dot(pos,sky->beam)*(1.f/sky->radius);
            F light=0;
            // All eleven pressure layers, cone widths and the star's
            // angular extent are the same as in the direct ground path.
            if(any((u>.084f)&(h<.03160f)))
                light=sky->ground(pos,h,0.f,cone,pelagic::Eclipse::Footprint{F(1),F(0)});
            for(int i=0;i<count;i++){
                auto& q=lit[points[i]];
                q.value=light.v[i];q.packed=u.v[i]>.084f&&h.v[i]<.03160f;
            }
        }
    }
    void launch(unsigned k){
        if(k>=requests.size()||!lit[k].kept)return;
        const auto& view=volume.view;const auto& q=lit[k];const int tier=requests[k].tier;
        loft::Air output;
        output.view=view;output.eye=volume.eye;
        output.width=volume.width;output.lens=volume.lens;
        Site source=places[k];
        release(output,source,q.origin,pitch[tier],tier,q.fade,q.packed?&q.value:nullptr,view,atmosphere::fields[0]);
        parcels[k]=std::move(output.parcels);
    }
    std::vector<float> front;
    // Clip each projected packet list against the actual ellipsoid.
    // In the stretched local frame the discriminant of a chord is a
    // quadratic in screen position. Bound its six terms separately over
    // the whole bin, retaining the original order of every possible hit.
    void trim(){
        auto& table=volume.bins;
        const auto& c=volume.view;
        constexpr int w=loft::Air::binWidth,h=loft::Air::binHeight;
        const double lens=.5*c.h/c.tanHalf;
        D right=point(c.right),up=point(c.up),ahead=point(c.forward);
        D u=right*((.5*w+2.)/lens),v=up*((.5*h+2.)/lens);
        size_t write=0;
        front.resize(table.offset.size(),1.e12f);
        for(size_t bin=0;bin+1<table.offset.size();bin++){
            D ray=ahead+right*((w*(bin%volume.width)+.5*w-.5*c.w)/lens)
                +up*((.5*c.h-h*(bin/volume.width)-.5*h)/lens);
            size_t begin=table.offset[bin],end=table.offset[bin+1];
            table.offset[bin]=unsigned(write);
            for(size_t k=begin;k<end;k++){
                const auto id=table.ids[k];const auto& b=volume.parcels[id];
                const D p=point(b.center),axis=point(b.axis);
                auto m=[&](D a,D z){return a.scalar(z)+b.metric*a.scalar(axis)*z.scalar(axis);};
                double lower=b.lower;
                double c0=m(p,p)-double(b.radius)*b.radius;
                double error=.000012*(1.+p.scalar(p));
                if(c0>error){
                    double x=m(p,ray),du=m(p,u),dv=m(p,v);
                    double upper=x+std::abs(du)+std::abs(dv);
                    if(upper<-.001)continue;
                    double d0=x*x-c0*m(ray,ray);
                    double ax=std::abs(x*du-c0*m(ray,u));
                    double ay=std::abs(x*dv-c0*m(ray,v));
                    double uv=std::abs(du*dv-c0*m(u,v));
                    double xx=std::max(0.,du*du-c0*m(u,u));
                    double yy=std::max(0.,dv*dv-c0*m(v,v));
                    double bound=d0+2.*(ax+ay+uv)+xx+yy+error*(1.+ray.scalar(ray));
                    if(bound<0.)continue;
                    lower=std::max(lower,.999*(c0-error)/(.001+upper+std::sqrt(bound))-.251);
                }
                table.ids[write++]=id;
                front[bin]=std::min(front[bin],float(lower*1.e-6));
            }
        }
        table.offset.back()=unsigned(write);
        table.ids.resize(write);
    }
    IN_LOFT void draw(int x,int y,V d,F width,V& color,F depth,const foliage::Layers* layer=nullptr)const
#ifdef PART_LOFT
    {
        int bin=(y/loft::Air::binHeight)*volume.width+x/loft::Air::binWidth;
        F end=depth,stop=depth*1.e6f,opacity=0;
        if(layer&&ephemeris::enabled()){
            // A filtered or transparent leaf can cover only its own
            // fraction of the fog chord. The unoccluded ground ray
            // continues to the true receiving surface behind the leaf.
            F alpha=layer->precipitation.opacity;
            F metres=layer->precipitation.metres();
            auto present=(alpha>.0001f)&(alpha<.99999f)&(metres>0.f)&
                (layer->base*1.e6f>metres)&(absF(layer->limit-depth)<1.e-12f);
            stop=sel(present,metres,stop);
            end=sel(present,layer->base,end);
            opacity=mask(alpha,present);
        }
        if(any(end>front[bin])){
            if(layer&&ephemeris::enabled())volume.cloud(x,y,d,width,color,end,stop,opacity);
            else volume.draw(x,y,d,width,color,end);
        }
    }
#else
    ;
#endif
    // Preserve unmodified sessions. Under accelerated light, rounding
    // the anchor to a float would magnify its residual by the new rate.
    static double exposureTime(const Camera& c){
        const auto clock=ephemeris::solarFrame(c);
        return clock.rate==1.&&clock.offset==0.?double(c.time):c.preciseTime();
    }
    void prepare(const Frame& f){
        const Camera& view=volume.view;
        ephemeris::Scope scope(0,exposureTime(view));
        volume.eye=D{view.nearEye[0],view.nearEye[1],view.nearEye[2]}*1.e6;
        if(nimbus::water()){
            span=atmosphere::fields[0].fraction(view.time);
            hasPressure=true;
        }
        volume.width=(view.w+loft::Air::binWidth-1)/loft::Air::binWidth;
        volume.lens=.5*view.h/view.tanHalf;
        altitude=f.altitude;
        sizes.publish(4);
    }
    // All parcels of the picture, in launch order. No strip is known here.
    void finish(){
        size_t count=0;
        for(const auto& p:parcels)count+=p.size();
        volume.parcels.reserve(count);
        for(const auto& p:parcels)
            volume.parcels.insert(volume.parcels.end(),p.begin(),p.end());
        parcels=std::vector<decltype(volume.parcels)>();
        requests=std::vector<Request>();places=std::vector<Site>();lit=std::vector<Lit>();
    }
    void clip(const Bank& whole){
        volume.eye=whole.volume.eye;volume.width=whole.volume.width;volume.lens=whole.volume.lens;
        hasPressure=whole.hasPressure;span=whole.span;
        volume.parcels=whole.volume.parcels;
        const auto& view=volume.view;
        // Clip the projected coverage to this worker's complete tile,
        // keeping launch order and each physical 3D parcel untouched.
        auto rows=band.clipped(view.h,view.w);
        if(rows.first>0||rows.last<view.h||rows.left>0||rows.right<view.w){
            size_t n=0;
            for(auto& cloud:volume.parcels){
                if(cloud.high<=rows.first||cloud.low>=rows.last)continue;
                if(cloud.right<=rows.left||cloud.left>=rows.right)continue;
                cloud.left=std::max(cloud.left,rows.left);
                cloud.right=std::min(cloud.right,rows.right);
                cloud.low=std::max(cloud.low,rows.first);
                cloud.high=std::min(cloud.high,rows.last);
                if(&cloud!=&volume.parcels[n])volume.parcels[n]=cloud;
                ++n;
            }
            volume.parcels.resize(n);
        }
        volume.partition();trim();
    }
    IN_LOFT static std::shared_ptr<const Bank> get(const Camera& c,const Frame& f)
#ifdef PART_LOFT
    {
        if(c.nearBody!=0||(!cloudcells::on()&&f.altitude>17801.+10.43*pitch[3]))return {};
        static std::mutex guard;
        static std::shared_ptr<Bank> recent[8],casts[8];
        static unsigned head=0,turn=0;
        auto rows=gardenBand.clipped(c.h,c.w);
        std::shared_ptr<Bank> item;
        {
            std::lock_guard<std::mutex> hold(guard);
            for(auto& p:recent)if(p&&p->circulation==synoptic::revision()&&p->band.same(rows)&&p->volume.same(c)&&p->volume.view.preciseTime()==c.preciseTime()){item=p;break;}
            if(!item){
                item=std::make_shared<Bank>();
                item->volume.view=c;
                item->circulation=synoptic::revision();
                item->band=rows;
                item->volume.weatherVersion=transport::Wind::version();
                for(auto& p:casts)if(p&&p->circulation==item->circulation&&p->volume.same(c)&&p->volume.view.preciseTime()==c.preciseTime()){item->cast=p;break;}
                if(!item->cast){
                    auto whole=std::make_shared<Bank>();
                    whole->volume.view=c;whole->circulation=item->circulation;
                    whole->volume.weatherVersion=item->volume.weatherVersion;
                    casts[turn++&7]=item->cast=std::move(whole);
                }
                recent[head++&7]=item;
            }
        }
        if(!item->ready.load(std::memory_order_acquire)){
            Bank& whole=*item->cast;
            std::call_once(whole.volume.prepared,[&]{whole.prepare(f);});
            {
                ephemeris::Scope scope(0,exposureTime(c));
                whole.sizes.run([&](unsigned k){whole.survey(k);},[&]{whole.gather();});
                whole.grounds.run([&](unsigned k){whole.settle(k);},[]{});
                whole.lights.run([&](unsigned k){whole.shine(k);},[]{});
                whole.batch.run([&](unsigned k){whole.launch(k);},[&]{whole.finish();});
            }
            std::call_once(item->volume.prepared,[&]{item->clip(whole);item->ready.store(true,std::memory_order_release);});
        }
        if(item->volume.parcels.empty())return {};
        return item;
    }
#else
    ;
#endif
};
}
