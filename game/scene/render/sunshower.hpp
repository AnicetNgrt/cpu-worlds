#pragma once
// Inside peri after the atmospheric transport operators. Model the
// unresolved cloud openings in a plane perpendicular to the solar ray.
// Parallel rays see the same opening at ground and aloft. The transfer
// is differentiable at an epoch transition, including when a phase wraps.
namespace sunshower {
struct P {
    double x,y,z;
    P operator+(P v)const{return {x+v.x,y+v.y,z+v.z};}
    P operator-(P v)const{return {x-v.x,y-v.y,z-v.z};}
    P operator*(double s)const{return {x*s,y*s,z*s};}
    double dot(P v)const{return x*v.x+y*v.y+z*v.z;}
    P cross(P v)const{return {y*v.z-z*v.y,z*v.x-x*v.z,x*v.y-y*v.x};}
    P norm()const{return *this*(1./std::sqrt(1.e-30+dot(*this)));}
    Vec single()const{return {float(x),float(y),float(z)};}
};
inline double rand01(uint32_t n){
    n=(n^(n>>16))*0x7feb352du;
    n=(n^(n>>15))*0x846ca68bu;
    return double(n^(n>>16))*0x1p-32;
}
inline float smoothf(float a,float b,float v){
    float x=std::clamp((v-a)/(b-a),0.f,1.f);
    return x*x*(3-2*x);
}
struct Wave {
    Vec frequency;
    float phase,weight,bias,cycles,origin,spread;
};
struct Integral {
    F point,mean;
};
inline F oscillation(F x){
    F y=x*(8-16*absF(x));
    return y*(.775f+.225f*absF(y));
}
inline F primitive(F x){
    F y=absF(x);
    return sq(y)*(3.1f+y*((2.f/3.f)+y*(-14.4f+11.52f*y)));
}
template<int size> struct Aperture {
    Wave line[size];
    Vec direction{};
    void prepare(P base,P axis,P wind,double seconds,uint32_t seed,float scale,double height,bool falling=false){
        direction=axis.single();
        constexpr double tau=6.283185307179586;
        // Anchor each opening to the cloud layer in the planet frame.
        // Rotating a wave against the full planet radius moved it by
        // kilometres per frame. Only the local projection rotates here.
        const P n=base.norm();
        const double mu=n.dot(axis);
        // Use the same slope limit as falling water. A quadratic join
        // keeps the speed continuous as the sun approaches the horizon.
        const double lit=std::max(0.,mu);
        const double cosine=falling?std::min(-.16,mu):(lit>.32?lit:.16+lit*lit/.64);
        double energy=0;
        for(int i=0;i<size;i++){
            uint32_t key=seed+uint32_t(i)*0x4ea9a17bu;
            P ref{rand01(key+1)-.5,rand01(key+2)-.5,rand01(key+3)-.5};
            double width=scale*(.86+.25*rand01(key+4))*std::exp2(-double(i)*(5.86/size));
            P along=ref.norm();
            double slope=along.dot(axis)/cosine;
            P gradient=along-n*slope;
            // Keep the grazing projection perpendicular to the solar ray.
            if(!falling)gradient=gradient-axis*gradient.dot(axis);
            P vector=gradient*(1./width);
            double distance=(base.dot(along)-height*slope)/width;
            // Two adjacent transport origins exchange their weights with
            // zero endpoint slopes. Wind changes therefore shift only the
            // bounded age of a parcel, never the entire simulation epoch.
            double age=12.+.031*width;
            double turns=seconds/age+rand01(key+8),floor=std::floor(turns);
            double f=turns-floor,t=f*f*(3-2*f);
            double velocity=vector.dot(wind)+(rand01(key+5)-.5)*2.3/width;
            auto origin=[&](uint32_t tick,double u){
                return tau*(rand01(key+tick*0x53be121du)-velocity*(u*age));
            };
            uint32_t tick=uint32_t(int64_t(floor));
            double a=origin(tick,f),b=origin(tick+1,f-1.);
            double re=(1.-t)*std::cos(a)+t*std::cos(b);
            double im=(1.-t)*std::sin(a)+t*std::sin(b);
            double phase=distance+std::atan2(im,re)/tau;
            float p=float(phase-std::floor(phase+.5));
            double amplitude=(.8+.4*rand01(key+6))*std::pow(width/scale,.154);
            // A slanted footprint averages the narrowest projected gaps.
            // Normalize the remaining angular energy as before.
            if(!falling)amplitude/=std::sqrt(1.+gradient.dot(gradient));
            double weight=amplitude*std::sqrt((re*re+im*im)/(t*t+(1.-t)*(1.-t)));
            energy+=.5*amplitude*amplitude;
            auto& out=line[i];
            float cycles=float(falling?1./width:std::sqrt(vector.dot(vector)));
            out={vector.single(),p,float(weight),primitive(F(p)).v[0],cycles,oscillation(F(p)).v[0],cycles*cycles};
        }
        float normalize=float(1./std::sqrt(energy));
        for(auto& q:line)q.weight*=normalize;
    }
    inline Integral project(V d,F metres,F diameter)const{
        F point(0),mean(0);
        // A cloud opening has a finite transverse extent. Integrating a
        // single plane infinitely far creates an artificial straight ray
        // where the viewing direction is perpendicular to its gradient.
        F sideways=sat(1.f-sq(dot(d,V(direction))))*sq(metres);
        #pragma GCC unroll 1
        for(int i=0;i<size;++i){
            const auto& q=line[i];
            F delta=dot(d,V(q.frequency))*metres;
            F x=frac(delta+q.phase+.5f)-.5f;
            F y=oscillation(x);
            F term=(primitive(x)-q.bias)/signCopy(hi(.00071f,absF(delta)),delta);
            // Avoid cancellation as the projected phase approaches zero.
            // The trapezoid error here is below 2.1e-6 of unit amplitude.
            F shortRay=.5f*(y+q.origin);
            F avg=sel(absF(delta)<.00071f,shortRay,term);
            F coefficient=q.weight*smooth(.691f,.129f,diameter*q.cycles);
            point=point+coefficient*y;
            F cycle=q.spread*sideways;
            F coherent=1.f/sqrtF(1.f+.104f*cycle);
            mean=mean+coefficient*avg*coherent;
        }
        return {point,mean};
    }
};
struct Beam {
    F receiver=0,beam=1,screen=0,optical=0,pool=0,range=0;
    F backlight=0,cloudView=0;
    F first=0,segment=0,opacityScale=1;
};
#include "rain-profile.hpp"
struct Window {
    Fallout weather;
    bool active=false;
    Vec up{};
    Vec primary{};
    float rain=0,snow=0,rate=0,extinction=0;
    float impact=0,concentration=1;
    float coverage=0,launch=0,day=0,base=0,intensity=0,shower=0,cloudTop=0,wet=0;
    Aperture<16> light;
    Aperture<12> curtain;
    Aperture<17> downdraught;
    Vec feed[2]{};
    float feedWeight[2]{};

    void prepare(P eye,P star,airflow::Gust flow,double time,float altitude,float pair){
        const auto& field=atmosphere::fields[0];
        if(!field.valid()||altitude>=.065f||!airflow::valid())return;
        P normal=eye.norm();
        P east={normal.z,0,-normal.x};
        east=east.norm();
        P north=normal.cross(east);
        P wind=east*flow.u+north*flow.v;
        P solar=star.norm();
        up=normal.single();
        primary=solar.single();
        day=smoothf(-.054f,.137f,float(normal.dot(solar)));
        base=altitude;
        V n(up);
        if(nimbus::water()){
            // S4 already transports precipitation in air, including virga.
            // A dry surface must not erase suspended rain, or vice versa.
            // The pressure volume computes path transmission and scattering.
            // Only the legacy C0 path below needs an active secondary veil.
            if(altitude>=.02499f)return;
            nimbus::Stack stack(time);
            auto chart=nimbus::uv(n);
            auto view=stack.query(chart,altitude);
            const V star_(solar.single());coverage=nearsky::there()?1.f-_mm512_cvtss_f32(nearsky::shade(n,n*(10.f+altitude),F(altitude),star_,time,F(0),float(ephemeris::sun().mainAngle),::synoptic::revision()).v):std::clamp(1.f-nimbus::Stack::direct(view.overhead,F(float(normal.dot(solar)))).v[0],0.f,1.f);
            weather.prepare(n,time,altitude,1.f);
            cloudTop=weather.ceiling;
            extinction=weather.peak;
            rate=weather.rain;
            rain=std::pow(std::min(2.f,rate/22.f),1.f/1.31f);
            snow=std::min(1.25f,weather.snow*.217f);
            shower=rain+snow;
            // The outgoing flux is a finite-time reservoir in the solver.
            // It drives surface pooling independently of observer altitude.
            // Cloud overhead by itself does not wet a dry receiver.
            float liquid=weather.surfaceRain;
            impact=liquid/(liquid+2.7f);
            wet=std::min(1.f,liquid/(liquid+1.68f)+.10f*weather.surfaceSnow/(.9f+weather.surfaceSnow));
            if(!nearsky::there()&&(rate>.002f||weather.snow>.005f)){
                // Sample the identical advected fibre used by the volumetric
                // integrator. Only concentration changes, never the positions
                // of existing drops or the total path transmittance.
                auto fall=stack.query<true>(chart,altitude);
                V p=n*(10.f+altitude);
                pelagic::Medium column{10.f,pair,time,p,V(star.single())};
                auto q=column.parcel(p,altitude,F(.000004f),F(.000008f),column.motion(n));
                float here=(q.sigma*q.precipitation).v[0];
                float ratio=here/(.36f*fall.density.v[0]+.01f);
                concentration=.22f+1.56f*ratio/(1.f+ratio);
            }
            return;
        }
        float source=0,cloudRain=1.f,cloudSnow=0.f,peak=0.f;
        {
            // The channel-zero saturation source uses condensate above
            // .44 integrated over kilometres of atmosphere. Reconstruct the
            // local rate from the same packed liquid values in the column.
            constexpr auto sea=atmosphere::sea;
            constexpr float dz=(sea.z1-sea.z0)/(sea.d-1);
            float output=0,water=0,firstMoment=0;
            float incoming=met::planet(0,pair,n,.00791f).light.v[0];
            for(int i=3;i<sea.d;i++){
                float z=sea.z0+dz*i;
                auto parcel=met::planet(0,pair,n,z*.001f);
                float liquid=parcel.liquid.v[0];
                float conversion=std::max(0.f,liquid-.44f);
                output+=conversion*dz*.47f;
                water+=liquid*dz;
                peak=std::max(peak,liquid);
                firstMoment+=z*liquid*dz;
            }
            cloudTop=std::clamp(firstMoment/std::max(.23f,water),12.8f,20.1f)*.001f;
            // The clipped segment must vanish before the receiver can cross
            // the cloud plane. Its forward and backward roots then agree.
            launch=smoothf(std::min(.0152f,cloudTop-.00032f),.0111f,altitude);
            coverage=std::clamp(1.f-incoming,0.f,1.f);
            float variance=std::sqrt(coverage*(1.f-coverage));
            intensity=std::min(1.f,.161f+2.01f*variance)*smoothf(.007f,.154f,coverage)*day*launch;
            source=output*.73f*smoothf(.447f,.692f,flow.q);
            if(maritime::available()){
                auto measured=maritime::surface(n,time);
                float rainFlow=measured.rain.v[0];
                float snowFlow=measured.snow.v[0];
                // Drop/snow flux above the local pressure terrain. At higher
                // levels the total precipitation comes from the same column.
                float freezing=smoothf(.11f,.86f,snowFlow/(.008f+rainFlow+snowFlow));
                cloudRain=smoothf(.012f,.51f,rainFlow);
                cloudSnow=smoothf(.042f,1.48f,snowFlow)*freezing;
                source=1.79f*std::min(1.f,cloudRain+cloudSnow);
            }
        }
        float liquid=0.f;
        if(source>.21f){
            // A large-scale reservoir feeds a shower only where there
            // is condensed water over the actual receiver.
            V p=V(eye.single())*1.e-6f;
            pelagic::Medium column{10.f,pair,time,p,V(star.single())};
            auto motion=column.motion(n);
            for(int z=0;z<pelagic::Medium::cells;z++){
                float low=pelagic::Medium::shell[z];
                float high=pelagic::Medium::shell[z+1];
                if(high<=low)continue;
                float h=.5f*(low+high);
                float interval=high-low;
                V q=n*(10.f+h);
                auto cell=column.parcel(q,h,F(.0001f),interval,motion);
                liquid+=interval*cell.sigma.v[0];
            }
        }
        // The entire column feeds the shower below the cloud. The
        // exposure of the eye to individual drops is independent of
        // the optical depth between a high observer and the receiver.
        float supply=smoothf(.21f,1.58f,source)*smoothf(1.47f,5.08f,liquid);
        shower=launch*supply;
        float activeRate=shower/std::max(.0001f,cloudRain+cloudSnow);
        rain=activeRate*cloudRain;
        snow=activeRate*cloudSnow;
        // A Marshall-Palmer spectrum at the measured surface flux.
        // N(D)=8000 exp(-4.1 R^(-.21)D), D in mm, R in mm/h.
        // Projected area integrated over D gives 0.00018233 R^.63
        // per metre. The narrow forward diffraction lobe of geometric
        // extinction stays inside the same image footprint.
        rate=22.f*std::pow(rain,1.31f);
        float wetRatio=supply/std::max(.0001f,cloudRain+cloudSnow);
        float surfaceRate=22.f*std::pow(wetRatio*cloudRain,1.31f);
        extinction=.74f*(.00018233f*std::pow(surfaceRate,.63f)+.00144f*wetRatio*cloudSnow)
                    *smoothf(.065f,.031f,altitude);
        wet=std::clamp(1.37f*rain+.116f*snow+.43f*smoothf(.218f,.667f,peak),0.f,1.f)*launch;
        impact=surfaceRate/(surfaceRate+2.7f);
        active=intensity>0.f||extinction>0.f;
        if(!active)return;
        if(intensity>0.f)light.prepare(eye,solar,wind*1.41,time,0x765251au,4694.f,(double(altitude)-cloudTop)*1.e6);
        if(extinction>0.f){
            P fall=wind*.224-normal*6.86;
            const double height=std::sqrt(eye.dot(eye))-10007790.;
            curtain.prepare(eye,fall.norm(),wind*.79,time,0x71a1b29bu,3416.f,height,true);
            downdraught.prepare(eye,fall.norm(),wind*.72,time,0xb7128bc3u,6152.f,height,true);
            constexpr double duration=87.33;
            double ticks=time/duration,stamp=std::floor(ticks),age=ticks-stamp;
            double u=age*age*(3.-2.*age),factor=1./std::sqrt(u*u+(1.-u)*(1.-u));
            feedWeight[0]=float((1.-u)*factor);feedWeight[1]=float(u*factor);
            for(int i=0;i<2;++i){
                uint32_t key=uint32_t(int64_t(stamp)+i)*0x978bb41du;
                P shift={rand01(key+1),rand01(key+2),rand01(key+3)};
                feed[i]=((eye-wind*((age-i)*duration))*(1./1390.)+shift*31.).single();
            }

        }
    }
    inline Beam illuminate(V d,F depth,F pixel)const{
        Beam b;
        if(!active)return b;
        F mu=dot(V(up),d);
        F r=10.f+base;
        F rise=hi(0.f,cloudTop-base);
        F z=mu*r;
        F column=rise*(2.f*r+rise);
        F reach=sqrtF(sq(z)+column);
        F top=sel(z<0.f,reach-z,column/(hi(0.f,z)+reach+1.e-10f));
        F span=lo(depth,lo(.048f,top))*1.e6f;
        F aperture=pixel*span;
        F deep=smooth(.038f,.009f,depth);
        if(intensity>0.f){
            auto s=light.project(d,span,aperture);
            F opening=s.point/sqrtF(1.f+.127f*sq(s.point));
            F shaft=s.mean/sqrtF(1.f+.128f*sq(s.mean));
            b.receiver=intensity*deep*opening;
            b.screen=intensity*opening*smooth(.021f,.005f,top);
            F beam=1.f+intensity*(.371f*shaft-.291f*coverage-.082f);
            b.beam=hi(.161f,lo(2.17f,beam));
        }
        if(extinction>0.f){
            // Clip the ray against a spherical shower. The upper
            // 2.8 km taper is affine in squared radius and quadratic
            // along the ray. Its integral is exact on each segment.
            const F dy=cloudTop-base;
            const F offset=dy*(2*r+dy);
            const F fall=.0028f*(2*(10.f+cloudTop)-.0028f);
            F chord=sqrtF(sq(z)+offset);
            F a=hi(0.f,-z-chord);
            F end=hi(a,lo(depth,lo(-z+chord,a+.048f)));
            F core=sqrtF(sq(z)+offset-fall);
            F low=lo(end,hi(a,-z-core)),high=lo(end,hi(a,-z+core));
            auto outer=[&](F l,F h){
                F mid=.5f*(h+l),distance=h-l;
                F exact=offset-mid*(2.f*z+mid)-distance*distance*(1.f/12.f);
                return distance*sat(exact/fall);
            };
            F physical=outer(a,low)+(high-low)+outer(high,end);
            span=(weather.available?end-a:physical)*1.e6f;
            b.first=a*1.e6f;
            b.segment=(end-a)*1.e6f;
            aperture=span*pixel;
            // Integrate precipitation filaments along the clipped
            // segment. The effective optical centroid saturates within
            // a few mean free paths and respects foreground geometry.
            auto volume=curtain.project(d,span,aperture);
            F local=smooth(.044f,1.52f,1.f+.64f*volume.point);
            F coefficient=extinction*hi(.193f,1.f+.476f*volume.mean);
            if(weather.available){
                F centroid;
                F exact=weather.column(mu,base,b.first,end*1.e6f,centroid);
                b.opacityScale=coefficient/weather.peak;
                b.optical=exact*b.opacityScale;
                b.range=centroid/(1.f+.4305f*b.optical);
            }else{
                b.optical=span*coefficient;
                b.range=b.segment/(2.f+.861f*b.optical);
            }
            // Within one transport length, the rain sees the angular
            // radiance from the surrounding cloud base. Integrate the
            // unresolved column openings at that distance and over
            // the front half of the segment.
            F reach=3.f*b.range;
            auto near=downdraught.project(d,reach+b.first,pixel*(reach+b.first));
            F sky=near.mean+.174f*near.point+.25f*volume.mean;
            b.backlight=sky/sqrtF(1.f+.17f*sq(sky));
            b.cloudView=smooth(-.015f,.074f,mu)*smooth(.94f,1.31f,depth/hi(.00001f,top));
            b.pool=local*shower*deep;
        }
        return b;
    }
    inline V lightGround(V color,F shade,const Beam& b)const{
        F direct=lo(1.113f,hi(.423f,1-.405f*shade+.056f*b.receiver));
        V tinted=V(direct,direct,direct);
        F fringe=direct-1;
        V hue=tinted+V(.103f,.019f,-.163f)*fringe;
        return color*hue;
    }
    inline void transport(V d,V sun,const Beam& b,V& flux,F& clear,F& moment)const{
        if(!(extinction>0.f)||!any(b.optical>0))return;
        F mu=dot(d,sun);
        F elevation=dot(d,V(up));
        F through=sq(sq(transmit(.25f*b.optical)));
        F forward=.0384f/(1.0384f-mu);
        F angle=sat(.5f+.5f*mu);
        // Low direct visibility in deep rain. The unresolved small
        // drops scatter principally the diffuse radiance from the
        // local sky. A forward and a broad phase lobe retain shafts.
        F open=(1.f-.951f*coverage)*b.beam;
        F sky=sat(.5f+.5f*elevation);
        F diffuse=day*((.079f+.096f*sky+.027f*angle)*(1.f+.205f*(1.f-through)));
        // Spatial variations of the advected sky source over a
        // clipped optical interval. Each sample depends only on a
        // physical location in the layer and on its advection history.
        auto parcel=[&](F range){
            V offset=d*((range+b.first)*(1.f/1390.f));
            F u=0;
            for(int i=0;i<2;i++){
                V a=offset+V(feed[i]);
                F f=noise(a);
                F g=noise(a*3.141f+V(f,-.74f*f,.329f*f));
                u=u+feedWeight[i]*(f+.533f*g);
            }
            return u;
        };
        F irradiance=.196f*parcel(.273f*b.range)+.363f*parcel(.812f*b.range)
                     +.278f*parcel(1.59f*b.range)+.163f*parcel(2.288f*b.range);
        diffuse=diffuse*hi(.286f,1.f+.179f*b.backlight+.358f*irradiance);
        F direct=day*open*(.040f+.098f*pow4(angle)+.651f*forward);
        V body=V(.748f,.884f,1.037f)*diffuse+V(1.04f,.973f,.868f)*direct
              +V(.00075f,.00131f,.00214f);
        F directivity=(.184f+.226f*sky+.118f*angle)*sat(b.optical*.35f);
        V cone=V(.749f,.882f,1.038f)*hi(0.f,diffuse);
        F neighborhood=smooth(.68f,3.8f,b.optical)*b.cloudView;
        F opacity=1.f-clear;
        V source=mix(body,mix(cone,flux*(1.f/hi(.001f,opacity)),neighborhood*smooth(.02f,.91f,opacity)),directivity);
        // Composite the rain in front of and behind the first cloud
        // moment. The molecular integral then attenuates the combined
        // participating medium in the same basis as every other ray.
        F cloud=moment*(1.e6f/hi(.000001f,opacity));
        F part=sat((cloud-b.first)/hi(.013f,b.segment));
        F cut=b.optical*part;
        if(weather.available&&any((b.optical>.0f)&(part>0)&(part<1)&(opacity>.0001f))){
            F center;
            F depth=lo(b.optical,b.opacityScale*weather.column(elevation,base,b.first,b.first+b.segment*part,center));
            cut=sel((part>0)&(part<1),depth,cut);
        }
        F front=mix(F(1),sq(sq(transmit(.25f*cut))),smooth(.0001f,.004f,opacity));
        F contribution=1-front+clear*(front-through);
        F centroid=(b.first+b.range)*.000001f;
        flux=flux*front+source*contribution;
        moment=moment*front+centroid*contribution;
        clear=clear*through;
    }
};
} // namespace sunshower
