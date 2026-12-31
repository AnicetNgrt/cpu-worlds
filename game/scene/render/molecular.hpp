// Inside Aurelia. Optical distances are measured in Mm. The index of
// the atmosphere is a continuous pressure height in the C1 volume.
// All volumetric source and extinction terms below are intensity, including
// the contribution transmitted from behind the planetary limb.
struct Molecular {
    static bool enabled(){return PhaseLaw::enabled();}
    static F decay(F tau){return sq(sq(transmit(.25f*tau)));}
    static V absorb(V tau){return V(decay(tau.x),decay(tau.y),decay(tau.z));}
    static V positive(V x){return V(hi(0,x.x),hi(0,x.y),hi(0,x.z));}
    static V root(V x){return V(sqrtF(x.x),sqrtF(x.y),sqrtF(x.z));}
    static V display(V sum,F remain,V behind){
        V amplitude=root(positive(sum));
        F shoulder=hi(0,maxComp(amplitude)-.756f);
        V body=amplitude*((.756f+shoulder/(1+3.33f*shoulder))/(.756f+shoulder));
        return root(body*body+behind*behind*remain);
    }
    static F hg(F cosine,float g){
        const F q=hi(.00001f,1.f+g*g-2.f*g*cosine);
        return (1.f-g*g)/(q*sqrtF(q));
    }
    struct Column {F pressure,molecule,aerosol,loading;};
    static Column column(F h,F latitude,const LocalWind& wind,const met::Tracer& sheet){
        // Use the same adiabat and pressure reference as sim/decks.hpp.
        // T/T1 = max(111 K/165 K, 1 + .248 (48 km - h)/46 km).
        // P/P1 = (T/T1)^(1/.248), followed by an isothermal tail.
        // A fourth power times a first-order log residual removes powf
        // from the vector loop over the finite vertical interval.
        constexpr float cold=111.f/165.f,top=.048f+(1.f-cold)*(.046f/.248f);
        const F t=hi(cold,1.f+(.248f/.046f)*(.048f-h));
        const F p=sq(sq(t))*(1.f+.06451613f*(t-1.f)/(t+1.f))*
                  decay(hi(0,h-top)*(1.f/(cold*.046f)));
        const F pressure=.081f*p*PhaseLaw::aerosol;
        const F mask=smooth(.214f,.193f,h);
        const F gas=(pressure*(1.f/.046f)/t)*mask;
        // A transported colored aerosol above the condensate decks.
        // The parabolic density has compact support and its outward
        // optical thickness is the analytic integral of the same shape.
        const F load=sat(.49f+.99f*(sheet.soot-.5f)+.29f*wind.front-.46f*(sheet.wet-.5f));
        const F polar=smooth(.56f,.981f,absF(latitude));
        const F width=.095f+.041f*polar;
        const F base=.045f+.029f*sheet.top;
        const F z=sat((h-base)/width);
        const F full=(.012f+.082f*load+.096f*polar)*PhaseLaw::aerosol;
        const F tail=1-z;
        return {pressure,gas,full*(6*z*tail/width),full*tail*tail*(1+2*z)};
    }
    // Approximate the half infinite slant column of a spherical exponential
    // atmosphere. At the tangent it tends to sqrt(pi * radius / (2 H)).
    // A downward stellar ray includes the reversed branch past its tangent.
    static F slant(F mu){
        const F q=absF(mu);
        const F out=2.f/(q+sqrtF(sq(q)+.004905f));
        const F in=57.04f/hi(.002f,decay(260.f*sq(lo(q,.22f))))-out;
        return sel(mu<0,in,out);
    }
    static V sampleLight(F h,const Column& column,F cosine,F cloud,F power){
        const F tau=column.pressure;
        const F coloured=column.loading;
        const V attenuation=V(.714f,.991f,1.650f)*tau+V(.941f,1.f,1.073f)*coloured;
        if(!any(cosine<0)){
            const F secant=2.f/(cosine+sqrtF(sq(cosine)+.004905f));
            return absorb(attenuation*secant)*(power*cloud);
        }
        const F secant=slant(cosine);
        return absorb(attenuation*secant)*(power*cloud*smooth(-.216f,-.187f,cosine));
    }
    struct Phase {
        F ray,water,soot;
        Phase(F c){
            ray=.75f*(1.f+sq(c));
            water=.59f*hg(c,.708f)+.22f*hg(c,-.338f)+.19f;
            soot=.77f*hg(c,.749f)+.23f;
        }
    };
    // Two-stream approximation to the half-space H function.
    // The scattering loss is sqrt(1-w). The product below closes
    // missing high orders of molecular scattering on a local column.
    static V escape(F mu,V loss){
        const F den=mu*2.f;
        const F num=1.f+den;
        return V(num/(1.f+den*loss.x),num/(1.f+den*loss.y),num/(1.f+den*loss.z));
    }
    static V radiation(const met::Transport& t,const Column& column,const AtmosphereSample& a,const LocalWind& wind,
                       const met::Tracer& sheet,F h,F solar,F other,F ring,const Backlight& back,
                       const Phase& main,const Phase& amber,F mainPower,F rimPower,F view,F air,F cloud,F opacity,F upstream,F boundary){
        const F upward=smooth(-.044f,.122f,h);
        // Haze in subsiding, ice-poor air absorbs blue and green. Fresh ice
        // scatters almost neutrally. Clear gaps expose the colder gas below.
        const F dryness=sheet.soot-sheet.wet;
        const F sulphur=sat(.552f+.54f*dryness+.23f*wind.storm-.30f*upward+
                            .35f*(a.heat-.56f)-.58f*(a.bright-.48f)-.088f*a.cover);
        const V halo=back.fill*back.fill;
        const F clear=(t.gyres?.8f:0.f)*sat(3.f-6.f*sheet.wet)*sat(4.f-7.f*sheet.soot);
        const F dye=sat(1.13f*sulphur+.19f*(.63f-a.bright+.22f*wind.belt-.4f*a.cover))*(1-clear);
        const V hydrogen=mix(V(.941f,.976f,1.114f),V(.317f,.871f,1.989f),upward);
        const F red=smooth(.53f,.93f,dye)*sat(.035f+.69f*absF(sheet.spin)+.30f*wind.storm);
        const V residue=mix(V(.995f,.986f,.98f),V(.97f,.61f,.39f),dye);
        const V neutral=mix(V(.995f,1.f,1.013f),V(.47f,.65f,.84f),clear);
        // Even strongly coloured aerosol scatters more light where
        // new ice condenses. Let the advected ice change the albedo of
        // saturated belts as well as their opacity.
        const F ice=smooth(.05f,.59f,sheet.wet);
        const V pigment=mix(neutral,mix(V(.681f,.437f,.222f),V(.873f,.265f,.091f),red),dye*(1.f-.13f*ice));
        const F deep=smooth(.064f,-.062f,h);
        const V returnPath=mix(V(1.f),V(.713f,.876f,.952f),deep);
        const V molecular=hydrogen*(column.molecule*.25f);
        const V aerosol=residue*(column.aerosol*.25f);
        const V sky=halo*(.18f+.36f*upward);
        // Both stellar source filters vanish at or below -0.216.
        // The diffuse term also requires solar elevation above -0.119.
        // Keep the transported sky and all three material responses.
        // Preserve the same local self-shadow correction for both
        // stellar lobes when the two incident paths coincide.
        const F rim=sel(a.rim<0,a.lit,sat(a.lit+(a.rim-upstream)));
        const auto direct=((solar>-.216f)&(absF(a.lit)>0))|((other>-.216f)&(absF(rim)>0));
        const auto diffuse=(solar>-.119f)&(absF(a.bounce)>0);
        if(!any(direct|diffuse)){
            const V clearance=halo*.19f;
            V vapour=molecular*(clearance*.61f);
            V haze=aerosol*(clearance*.96f);
            V scatter=sky*pigment*returnPath;
            return (vapour+haze+scatter*cloud)*(1.f/hi(.00001f,opacity));
        }
        // Undo the shared display scale in Aurelia::lightAtTime exactly.
        const F keyPower=(mainPower+rimPower)*mainPower*(1.f-.862f*ring);
        const F secondPower=(mainPower+rimPower)*back.amber;
        const F mu=hi(0,solar);
        const F beta=hi(0,other);
        const F angle=mix(absF(view),hi(0,view),.31f);
        const F depth=smooth(.137f,.014f,h);
        const F theta=smooth(-.119f,.094f,solar);
        const F gain=theta*(.34f+.66f*mu)*keyPower;
        const F diffusion=hi(0,a.bounce)*gain;
        V white(0),orange(0),multi(0);
        if(any(direct)){
            white=sampleLight(h,column,solar,a.lit,keyPower)*V(1.028f,1.f,.949f);
            orange=sampleLight(h,column,other,rim,secondPower)*V(1.301f,.841f,.516f);
            const V loss=mix(V(.072f,.095f,.118f),V(.143f,.276f,.449f),dye);
            const V outward=escape(angle,loss);
            const V H0=outward*escape(mu,loss)-V(1);
            const V H1=outward*escape(beta,loss)-V(1);
            multi=(white*H0+orange*H1)*(1.f-.31f*sq(1.f-depth)*.54f);
        }
        const V clearance=V(.65f,.79f,.97f)*(diffusion*.68f)+halo*.19f;
        const F fold=smooth(-.04f,.525f,view);
        const F tier=smooth(.024f,.115f,h);
        // A high, optically thin path returns a small fraction of the
        // diffuse half-space energy. The direct lobe remains normalized.
        const F half=.324f+.676f*fold;
        const V vapour=molecular*
             (white*main.ray+orange*amber.ray+multi*(half*mix(1.f,.45f,upward))+clearance*.61f);
        const V haze=aerosol*
             (white*main.soot+orange*amber.soot+multi*(.53f*half)+clearance*.96f);
        if(!any(cloud>0))return (vapour+haze)*(1.f/hi(.00001f,opacity));
        // C1 stores the sum of its first two diffuse photon orders in
        // irradiance units. Restore the solid-angle normalization when
        // using them as a source in a radiance integral.
        const F over=sat(1.f-a.lit/hi(.013f,upstream));
        const F open=1-.77f*over;
        const F oriented=sat(.5f+.5f*boundary);
        F zenith=mix(1.f,fold,tier);
        const F strength=.344f+.25f*depth;
        constexpr float residual=.836f;
        const V indirect=mix(V(.518f,.686f,.997f),V(.997f,.976f,.96f),zenith);
        const F walk=diffusion*strength*open+.029f*gain*smooth(-.09f,.05f,h);
        const V bounce=indirect*walk+sky;
        constexpr float exposure=.82f;
        const V first=(white*main.water+orange*amber.water)*(.25f*mix(1.f,exposure,tier));
        const F resolve=mix(.50f+.50f*fold,.184f+.86f*oriented,tier);
        const V remainder=multi*(.25f*residual*resolve);
        V scatter=(first+bounce+remainder)*pigment*returnPath;
        return (vapour+haze+scatter*cloud)*(1.f/hi(.00001f,opacity));
    }
};
