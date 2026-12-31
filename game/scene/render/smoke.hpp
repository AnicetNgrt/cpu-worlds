#pragma once
// Inside peri. The same lower winds, heat and volcanic columns shape
// the clouds, including sights from a spacecraft above the atmosphere.
namespace volcanism {
struct Veil {
    struct Gust {
        V drift;
        F vapor,vertical;
    };
    double time=0;
    nimbus::Passage pressure{0.};
    float lifeA=0,lifeB=0;
    float blendA=0,blendB=0;
    V phaseA,phaseB;
    static Vec phase(int index){
        auto seed=[&](uint32_t k){
            uint32_t x=uint32_t(index)*0x55919fafu+k;
            x=(x^(x>>16))*0x7feb352du;
            x=(x^(x>>15))*0x846ca68bu;
            return float(int32_t(x^(x>>16)))*(1.f/134217728.f);
        };
        return {seed(0x53399679u),seed(0x956757fbu),seed(0x963c1eb5u)};
    }
    void prepare(double now){
        time=now;
        pressure=nimbus::Passage(now);
        const auto& f=atmosphere::fields[0];
        float tau=f.preciseFraction(now);
        now=nimbus::Passage::localTime(now,tau)/40.;
        constexpr float lifetime=23.21f;
        int n=int(std::floor(double(now)/lifetime));
        float a=float(double(now)-double(n)*lifetime);
        lifeA=a*40.e-6f;
        lifeB=(a-lifetime)*40.e-6f;
        float z=a/lifetime;
        z=z*z*(3-2*z);
        blendA=std::cos(z*1.570796327f);
        blendB=std::sin(z*1.570796327f);
        phaseA=V(phase(n));
        phaseB=V(phase(n+1));
    }
    Gust current(V pos)const{
        V n=norm(pos);
        auto wind=airflow::sample(3,n,time);
        V east=V(n.z,0,-n.x)*(1/sqrtF(.0000021f+sq(n.x)+sq(n.z)));
        V north=cross(n,east);
        return {east*wind.u+north*wind.v,wind.q,wind.w};
    }
    using Dome=spectral::Vesper;
    struct Corridor {
        const Veil& motion;
        V eye,d,sun;
        F pixel,start,finish;
        float tau;
        met::Column meridian;
        spectral::Mixture mix;
        Gust wind;
        F mid,jet,veil,backlight,spill;
        float reachPair;
        V leading,trailing,thermal,amber,amberHigh;
        V highFill;
        V through{1},radiance{0};
        bool aggregate=false,curved=false,photosphere=false;
        F cutoff=.000011f;
        // A rotating Vesper may see a partial disc above its local
        // horizon. Retain the local gas and dust columns and evaluate
        // the angular opening with the same stellar radii and limb
        // darkening used by the detector.
        static V incoming(const spectral::Mixture& m,F altitude,F mu,bool secondary){
            using Transit=radiometry::Transit;
            if(!strata::enabled(3)||!Transit::enabled())return Dome::sunlight(m,altitude,mu);
            const float a=Transit::sine(Transit::angle(secondary));
            const F radius=Dome::surface+altitude;
            const F horizon=sqrtF(altitude*(2.f*Dome::surface+altitude))/radius;
            if(!any(mu+horizon>-a))return V(0);
            F visible=1;
            if(any(mu+horizon<a))visible=Transit::opening(sqrtF(1-sq(mu)),-mu,Dome::surface/radius,horizon,a);
            F gas=Dome::slant(altitude,mu,Dome::gasH);
            F dust=Dome::slant(altitude,mu,Dome::dustH);
            return spectral::decay(m.gas*gas+m.dust*dust)*visible;
        }
        Corridor(const Veil& m,V o,V ray,V dir,F width,float t,F begin,F end,F peak):
            motion(m),eye(o),d(ray),sun(dir),pixel(width),start(begin),finish(end),tau(t){
            F span=hi(0,end-begin);
            mid=begin+span*.5f;
            V at=eye+d*mid;
            meridian.prepare(at,d,span);
            V where=at;
            if(any(span>.0011f)){
                F w=smooth(.0011f,.0047f,span);
                where=peri::mix(at,Dome::effective(o,d,peak,begin,end),w);
            }
            auto sheet=read(where,tau);
            mix=Dome::mixture(sheet);
            wind=motion.current(where);
            jet=sheet.discharge();
            veil=sat(3.88f*sheet.load());
            // The two noise fields are blended by the actual quadrature
            // phases of this weather state. Each underlying corner lies
            // in [-1,1]. Leave margin for trilinear roundoff.
            reachPair=std::abs(motion.blendA)+std::abs(motion.blendB)+.0005f;
            F phase=hi(-1,lo(1,dot(d,sun)));
            backlight=.015f/(1.018f-phase);
            spill=smooth(.03f,.71f,jet);
            F pr=.75f*(1.f+sq(phase));
            F pd=.857f*spectral::hg(phase,.637f)+.143f*spectral::hg(phase,-.182f);
            F ph=spectral::hg(phase,.541f);
            leading=mix.gasScatter*pr+mix.hazeScatter*ph;
            trailing=mix.dustScatter*pd;
            F hot=smooth(485.f,1133.f,sheet.skin);
            thermal=V(.319f,.061f,.013f)*(.053f+.811f*jet+.427f*hot);
            // The warmer star is a weaker, low-angle source. Transport
            // its direct energy at a representative site in this column.
            // Each segment retains its own gas and dust transmittance.
            V second=peri::sunlight();
            F r=hi(.01f,len(where));
            F solar=dot(where,second)/r;
            F inc=hi(-1,lo(1,dot(d,second)));
            V power=V(.0573f,.0243f,.0081f)*incoming(mix,hi(0,r-Dome::surface),solar,true);
            if(ephemeris::enabled())power=power*float(ephemeris::sun().amberFlux);
            amber=power*(.75f*(1.f+sq(inc)));
            amberHigh=power*spectral::hg(inc,.53f);
            highFill=spectral::root(amberHigh);
        }
        inline F cloud(V pos,F r,F t,F width,F step,F mu,V solar,V diffuse,V& source)const{
            F altitude=r-Dome::R;
            F h=sat((altitude-.0051f)*(1.f/.0369f));
            F cap=smooth(0.f,.174f,h)*smooth(.999f,.694f,h);
            auto active=(cap>0.f)&(step>0.f);
            if(!any(active))return 0;
            met::Condensate::Lighting incident;
            auto gas=met::Condensate::read(3,tau,meridian.sample(pos,t-mid),altitude,mu,&incident);
            F actual=smooth(.026f,.002f,t*pixel);
            met::Segment filter{sqrtF(sq(step)+sq(met::wholePixel*t*pixel))};
            V n=pos*(1.f/hi(.01f,r));
            V flow=wind.drift*(.498f+1.232f*h)+n*(wind.vertical+.538f+7.13f*jet);
            V a=pos-flow*motion.lifeA;
            V b=pos-flow*motion.lifeB;
            F slow,body,front=0;
            F depth=0;
            const bool synoptic=nimbus::synopticWind();
            if(synoptic){
                auto chart=nimbus::front(3,pos,h,motion.time,motion.pressure);
                slow=chart.path.advect(pos,5.193f);
                body=chart.path.advect(pos+V(.84f*slow,.43f*slow,-.73f*slow)*(1.f/12.17f),12.17f);
                front=1.17f*chart.shroud*chart.core+.27f*chart.ridge-.493f;
                depth=chart.through;
            }else{
                slow=noise(pos*5.193f);
                body=noise(pos*V(12.17f,9.37f,15.92f)+V(.84f*slow,.43f*slow,-.73f*slow));
            }
            // First moments and unresolved variance share the ray
            // interval. The atmosphere drives the large hydrated front.
            F column=.297f*wind.vapor+.348f*gas.heat-.174f+.094f*spill;
            F field=1.617f*gas.liquid-.604f+column+.17f*veil;
            // Contrast falls with the cube root of size, as in real clouds, from 193 km down to 3 km.
            F kS=filter.weight(2.46f,.559f);
            F kB=filter.weight(5.83f,.421f);
            F kD=filter.weight(16.87f,.291f);
            F k0=filter.weight(37.17f,.226f);
            F k1=filter.weight(68.08f,.186f);
            F k2=filter.weight(138.7f,.142f);
            // Invert the response at the first positive cloud coverage.
            // Every remaining band is bounded by its filtered amplitude.
            const F limit=.213f-.31001f*sqrtF(1+6.190f*filter.variance)-.0001f;
            const F offset=.473f*(1.f-cap);
            const F tail=reachPair*(.226f*k0+.186f*k1+.142f*k2);
            field=field+.559f*slow*kS;
            field=field+.421f*body*kB;
            F envelope=field+.291f*reachPair*kD;
            if(synoptic)envelope=.52f*envelope+front;
            if(!any(active&(envelope-offset+tail>limit)))return 0;
            V an=a*36.813f+motion.phaseA;
            V bn=b*36.813f+motion.phaseB;
            F detailA=noise(an);
            F detailB=noise(bn);
            F detail=motion.blendA*detailA+motion.blendB*detailB;
            field=field+.291f*detail*kD;
            if(synoptic)field=.52f*field+front;
            if(!any(active&(field-offset+tail>limit)))return 0;
            F ridge=.68f*detail+.32f*body;
            V cellular=V(ridge,body*.66f,-.89f*ridge);
            F knot=noise(an*(79.f/36.813f)+cellular)*motion.blendA+
                   noise(bn*(79.f/36.813f)+cellular)*motion.blendB;
            field=field+.226f*knot*k0;
            if(!any(active&(field-offset+reachPair*(.186f*k1+.142f*k2)>limit)))return 0;
            F churning=noise(an*3.813f+cellular)*motion.blendA+noise(bn*3.813f+cellular)*motion.blendB;
            field=field+.186f*churning*k1;
            if(!any(active&(field-offset+reachPair*(.142f*k2)>limit)))return 0;
            V swirl(knot,detail,churning);
            F fine=noise(an*(307.f/36.813f)+swirl)*motion.blendA+
                   noise(bn*(307.f/36.813f)+swirl)*motion.blendB;
            field=field+.142f*fine*k2;
            F missing=0;
            F coord=filter.resolve(field-.473f*(1.f-cap),missing);
            F cloud=smooth(-.097f,.542f,coord)*cap;
            if(!any(active&(cloud>0.f)))return 0;
            // Direct stellar visibility on the true slant path above
            // this altitude. Fine contrast comes from a second sample
            // toward the same star inside the moving cloud.
            F closer=smooth(.039f,.004f,width)*actual;
            F self=0;
            if(any(active&(cloud>0.f)&(closer>0.f)))self=noise(an+sun*.277f)*motion.blendA+noise(bn+sun*.277f)*motion.blendB;
            F slope=sat(.5f+closer*(1.18f*kD*(detail-self)+.217f*k1*churning+.203f*k2*fine));
            F cond=cloud+(cap-cloud)*(.271f*missing);
            F shade=transmit((.318f+1.306f*(1-slope))*cond/(.316f+sat(mu)));
            incident.resolve(gas.light,gas.indirect);
            F light=gas.light;
            if(synoptic)light=nimbus::Stack::direct(depth,mu)*(.57f+.43f*light);
            F direct=(.079f+1.177f*light*shade)*(.586f+.827f*slope);
            F halo=backlight*(1-.723f*cloud)*(.766f+.474f*slope);
            V forward=spectral::root(solar*V(.983f,.789f,.611f));
            V warm=thermal*(.317f+.782f*gas.heat)*(1-h)*(.559f+.474f*cloud+.141f*knot);
            V skylight=spectral::root(diffuse*V(.37f,.231f,.44f));
            V companion=highFill*(.363f+.449f*slope);
            V scatter=companion+skylight*(.421f+.269f*h+.431f*gas.indirect)+forward*(direct+halo)+warm;
            source=scatter*scatter;
            return (65.f+18.f*veil)*step*cloud;
        }
        F shift(F tau)const{
            F z=sq(tau);
            return lo(.499f,tau/(12+z/(5+z/(28+z/(9+z/44)))));
        }
        inline void segment(F begin,F extent){
            auto live=(extent>0.f)&(maxComp(through)>cutoff);
            if(!any(live))return;
            F width=mask(extent,live);
            F half=.5f*width;
            F center=begin+half;
            V p=eye+d*center;
            F offset=width*.288675135f;
            F r2=dot(p,p)+sq(offset),k=2*offset*dot(p,d);
            F h0=hi(0,sqrtF(r2-k)-Dome::surface);
            F h1=hi(0,sqrtF(r2+k)-Dome::surface);
            F g0=spectral::decay(h0/Dome::gasH)*(half/Dome::gasH);
            F g1=spectral::decay(h1/Dome::gasH)*(half/Dome::gasH);
            F z0=spectral::decay(h0/Dome::dustH)*(half/Dome::dustH);
            F z1=spectral::decay(h1/Dome::dustH)*(half/Dome::dustH);
            F ga=g0+g1,du=z0+z1;
            F left=mix.gas.y*g0+mix.dust.y*z0,right=mix.gas.y*g1+mix.dust.y*z1;
            F skew=(right-left)/hi(.0000001f,left+right);
            F away=offset*skew-width*shift(left+right)*(1-sq(skew));
            F t=center+away;
            p=p+d*away;
            F radius=hi(.001f,len(p));
            F h=hi(0,radius-Dome::surface);
            F mu=dot(p,sun)/radius;
            V direct(0);
            // The whole primary disc is below the horizon at every
            // height beneath the gas roof once this cosine is reached.
            if(!curved||any(mu>-.159f))direct=incoming(mix,h,mu,false);
            V diffuse=Dome::ambient().light(h,mu);
            if(ephemeris::enabled()){
                // The volcanic thermal source has a separate local
                // energy budget. Scale only the stellar contribution,
                // before gas scattering and cloud reflection.
                const float power=float(ephemeris::sun().mainFlux);
                direct=direct*power;
                diffuse=diffuse*power;
            }
            V air=mix.gas*ga+mix.dust*du;
            V beam=direct*(leading*ga+trailing*du);
            beam=beam+diffuse*((mix.gasScatter+mix.hazeScatter)*ga+mix.dustScatter*du);
            V heat=V(.102f,.0139f,.00246f)*mix.heat*(du+.23f*ga);
            heat=heat+amber*(mix.gasScatter*ga)+amberHigh*(mix.hazeScatter*ga+mix.dustScatter*du);
            V inSky=Dome::vec(Dome::solarPower)*beam+heat;
            V inCloud(0);
            F blur=sqrtF(sq(width)+sq(t*pixel));
            F fog=cloud(p,radius,t,blur,width,mu,direct,diffuse,inCloud);
            V extinction=air+V(fog,fog,fog);
            V pass=spectral::decay(extinction);
            V source=(inSky+inCloud*fog)*spectral::inverse(extinction+V(1.e-14f));
            radiance=radiance+through*(V(1)-pass)*source;
            through=through*pass;
            if(!curved)return;
            F cue=hi(0.f,radiance.x*.569f+radiance.y*.334f+radiance.z*.097f);
            F guard=.001f*sqrtF(cue);
            cutoff=sel(cutoff>1.e-5f,hi(cutoff,lo(.0018f,guard)),cutoff);
        }
        // Clip the gaseous tails at cloud support. The three broad
        // intervals on either side retain two-point gas quadrature.
        template<bool inbound> inline void thin(F from,F to){
            if(!any((to>from)&(maxComp(through)>cutoff)))return;
            F extent=hi(0,to-from);
            constexpr int count=3;
            auto at=[&](int i){
                float a=float(i)/count;
                return a*(.287f+.713f*a);
            };
            for(int j=0;j<count;j++){
                int k=inbound?count-1-j:j;
                F a=extent*at(k),b=extent*at(k+1);
                segment(inbound?to-b:from+a,b-a);
            }
        }
        inline void pressure(F from,F to){
            F span=hi(0,to-from);
            if(!any((span>0.f)&(maxComp(through)>cutoff)))return;
            strata::Planes axes(eye,d,0.029f);
            V startEnergy=radiance,startTransfer=through;
            F initial=cutoff;
            V result(0),T(1);
            for(int j=0;j<3;j++){
                F weight=axes.ratio[j];
                if(j>0&&!any(weight>0.f))break;
                const float intervalScale=photosphere?0.25f:1.f;
                auto line=axes.curve(j,from,intervalScale*(aggregate?9.0f*.001f:24.0f*.001f*(photosphere?1.f:1.6f)),intervalScale*(aggregate?3.8f*.001f:3.2f*.001f*(photosphere?1.f:1.8f)),Dome::R,eye,d,(from+to)*.5f);
                radiance=startEnergy;through=startTransfer;cutoff=initial;
                F x=0;
                for(int i=0;i<(photosphere?6240:780);i++){
                    auto live=(span>x)&(maxComp(through)>cutoff)&(weight>0.f);
                    if(!any(live))break;
                    F right=lo(span,line.next());
                    F width=mask(hi(0.f,right-x),live);
                    segment(from+x,width);
                    line.delta=line.delta+1;
                    x=right;
                }
                result=j?peri::mix(result,radiance,weight):radiance;
                T=j?peri::mix(T,through,weight):through;
            }
            radiance=result;through=T;cutoff=initial;
        }
        inline void sequence(F center){
            constexpr float top=Dome::R+.0421f;
            const V foot=eye+d*center;
            const F chord=sqrtF(hi(0,top*top-dot(foot,foot)));
            const F first=hi(start,lo(finish,center-chord));
            const F last=hi(first,lo(finish,center+chord));
            thin<true>(start,first);
            F turning=hi(first,lo(last,center));
            pressure(first,turning);
            pressure(turning,last);
            thin<false>(last,finish);
        }
        // The growth rate, near span and step coefficients were
        // selected together against high-order scattering references.
        // Clipping the final interval keeps path changes continuous.
        template<bool reverse> inline void path(F from,F to,F rate){
            if(!any((to>from)&(maxComp(through)>cutoff)))return;
            F extent=hi(0,to-from);
            static constexpr auto ticks=[](){
                std::array<float,24> data{};
                float delta=1;
                for(int i=1;i<24;i++){data[i]=data[i-1]+delta;delta*=1.245f;}
                return data;
            }();
            for(int j=0;j<23;++j){
                int n=reverse?22-j:j;
                float high=ticks[n+1],low=ticks[n];
                F a=lo(extent,low*rate),b=lo(extent,high*rate);
                if(n==22)b=extent;
                F width=hi(0,b-a);
                if(!any(width>0.f)){
                    if(reverse)continue;
                    break;
                }
                if(!any(maxComp(through)>cutoff))break;
                segment(reverse?to-b:from+a,width);
            }
        }
        void trace(F t,F distant,V color,float altitude,bool active,bool shared=false,bool solar=false){
            curved=active;
            aggregate=shared;
            photosphere=solar;
            const F peak=maxComp(color);
            if(ephemeris::enabled()&&any(peak>2.f))
                cutoff=sel((peak>2.f)&(distant>0.f),0x1p-22f/hi(1.f,sq(peak)),cutoff);
            if(photosphere)cutoff=0x1p-42f;
            if(curved){sequence(t);return;}
            F horizon=start+0.0631066f*smooth(.074f,.029f,altitude);
            F stop=hi(start,lo(horizon,finish));
            F pivot=hi(stop,lo(t,finish));
            // Continue with larger intervals where the remaining air
            // is far above the dense layer. Keep the lower end resolved
            // when the chord bends toward the far limb.
            F pivotHeight=hi(0,len(eye+d*pivot)-Dome::surface);
            F prior=smooth(0,.059f,stop-start)*smooth(.091f,.004f,pivot-stop);
            F step=0.00217392f+0.00240539f*smooth(.0006f,.008f,start*pixel);
            step=step+0.0114281f*prior+0.0439384f*smooth(.033f,.085f,pivotHeight);
            path<false>(start,stop,0.00430169f);
            path<true>(stop,pivot,step);
            path<false>(pivot,finish,step);
        }
        static V combine(F distant,F celestial,V color,float altitude,V radiance,V through,F start,F finish){
            const F peak=maxComp(color);
            F adapt=smooth(.137f,.031f,altitude);
            F glare=ephemeris::enabled()?smooth(2.f,6.f,peak):smooth(.802f,1.94f,peak);
            F darken=adapt*distant*(1-celestial)*(1-glare)*smooth(.001f,.042f,radiance.y);
            V value=color*color*(1-.982f*darken);
            F y=radiance.x*.569f+radiance.y*.334f+radiance.z*.097f;
            V total=value*through+radiance*(1.f/sqrtF(1+sq(1.47f*y)));
            return sel(finish>start,spectral::root(total),color);
        }
        V shade(F t,F distant,F celestial,V color,float altitude){
            trace(t,distant,color,altitude,false);
            return combine(distant,celestial,color,altitude,radiance,through,start,finish);
        }
    };
};
}
