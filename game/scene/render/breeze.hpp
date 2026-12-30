// The atmosphere optionally publishes velocity on the pressure solver's
// lowermost terrain-following layer. Older weather streams carry the
// condensate and lighting fields, with the old forcing as a fallback.
struct SurfaceAir {
    float cloud=0,shade=0,heat=.5f;
    bool live=false;
    airflow::Gust flow{};
    bool same(const SurfaceAir& b)const{
        return cloud==b.cloud&&shade==b.shade&&heat==b.heat&&live==b.live&&
              flow.u==b.flow.u&&flow.v==b.flow.v&&flow.w==b.flow.w&&flow.q==b.flow.q;
    }
    static SurfaceAir sample(const Camera& c,const Frame& frame){
        const auto& f=atmosphere::fields[0];
        // This is the lowest terrain-following layer. Its weather
        // depends on the surface position and epoch, even when a
        // narrow lens sees the same patch from above the clouds.
        if(frame.id!=0||!f.valid())return {};
        double stamp=c.preciseTime();
        auto layer=airflow::surface(frame.up,stamp);
        return {layer.cloud,layer.shade,layer.heat,airflow::valid(),
                airflow::sample(0,frame.up,stamp)};
    }
};
SurfaceAir air;
struct Wind:WindFronts {
    static float eddy(Vec n,float size,uint32_t seed){
        n=scale(n,size);
        int x=int(std::floor(n.x)),y=int(std::floor(n.y)),z=int(std::floor(n.z));
        float a=smooth1(n.x-x),b=smooth1(n.y-y),c=smooth1(n.z-z);
        auto value=[&](int i,int j,int k){
            uint32_t v=uint32_t(i)*73856093u ^ uint32_t(j)*19349663u ^
                       uint32_t(k)*83492791u ^ seed*5381917u;
            return int32_t(mixBits(v))*(1.f/2147483648.f);
        };
        auto mix=[](float p,float q,float t){return p+t*(q-p);};
        auto line=[&](int j,int k){return mix(value(x,j,k),value(x+1,j,k),a);};
        return mix(mix(line(y,z),line(y+1,z),b),mix(line(y,z+1),line(y+1,z+1),b),c);
    }
    void begin(const Camera& v,Vec up,SurfaceAir local){
        // Use the regional jets, warm basin and rain shadow in the
        // physical x/y tangent frame of the rotating weather model.
        constexpr int seed=1213;
        // The flow channels are east and north on the pressure globe.
        // Fixed tree axes have their own construction frame and never
        // supply the azimuth of a physical wind. An X/Y swap here would
        // turn a westward gust around within a single camera step.
        Vec east=cross3({0,1,0},up);
        const float radial=std::sqrt(dot3(east,east));
        // Inside one final pressure ring only the azimuthal component
        // is singular. Its amplitude vanishes with circumference, with
        // a continuous derivative at the first resolved latitude.
        constexpr float cell=3.141592653589793f/(atmosphere::sea.h-1);
        east=scale(east,radial<cell?(2.f-radial/cell)/cell:1.f/radial);
        Vec north=cross3(up,east);
        float u=local.flow.u,w=local.flow.v;
        if(!local.live){
            float q=eddy(up,4.52f,seed),r=eddy(up,11.3f,seed+1);
            float e=eddy(step(up,{r,q,r},.033f),27.7f,seed+2);
            float lat=std::abs(up.y);
            u=23.f*std::sin(up.y*12.f+1.41f*q)+12.f*e+10.f*std::sin(2.41f*eddy(up,7,seed+9));
            w=14.f*q+5.f*r-9.f*std::sin(up.y*7.f);
            u+=16.8f*(2*smooth1((lat-.39f)*4.56f)-1.f)-18.f*smooth1((lat-.874f)*7.4f);
            w+=std::clamp(up.y*52.f,-1.f,1.f)*(-3.23f+6.6f*smooth1((lat-.341f)*4.1f)-6.3f*smooth1((lat-.791f)*7.6f));
            Vec eye=unit({-.83902f,-.178f,-.51415f});
            float radius=std::sqrt(std::max(0.f,2.f-2.f*dot3(eye,up)));
            float low=1.f/(1.f+74.4769f*radius*radius);
            Vec spin=scale(cross3(eye,up),-887.f*low*smooth1((.394f-radius)*5.7f));
            u+=dot3(spin,east);w+=dot3(spin,north);
        }
        float speed=std::sqrt(3.1f+u*u+w*w);
        direction=u/speed;lateral=w/speed;
        float activity=.234f*local.cloud+.142f*local.shade+.219f*(local.heat-.43f);
        if(local.live)activity+=.314f*std::abs(local.flow.w)+.142f*(local.flow.q-.57f);
        gain=std::clamp(.417f+.027f*speed+activity,.373f,1.52f);
        canopy=std::clamp(.336f+.031f*speed+activity,.303f,1.761f);
        // How far trees swing about their lean follows the wind itself. In a
        // light breeze a crown moves by a hand or two, in a storm as ever.
        sweep=.35f+.65f*smooth1((speed-3.f)*(1.f/15.f));
        flow=step(scale(east,direction),north,lateral);
        across=cross3(up,flow);
        auto phase=[&](Vec axis,double speed){
            return float(std::remainder(v.preciseTime()*speed-1.e6*(v.nearEye[0]*axis.x+
                v.nearEye[1]*axis.y+v.nearEye[2]*axis.z),6.283185307179586));
        };
        // Every harmonic has a fixed frequency. Counter-propagating
        // waves vary in amplitude. Changing latitude cannot reset phase.
        auto fronts=[&](Vec k,double hz,float& outward,float& returning){
            outward=phase(k,hz);
            returning=phase(k,-hz);
        };
        fronts(crest,.6271,advance,recede);
        fronts(crossing,.4383,skirt,reverse);
        fronts(broad,1.033,a,backA);
        fronts(middle,3.376,b,backB);
        fronts(small,8.883,c,backC);
        fronts(skew,2.218,d,backD);
        auto orientation=[&](Vec axis){return .5f+.5f*dot3(unit(axis),flow);};
        wFront=orientation(crest);wSkirt=orientation(crossing);
        wa=orientation(broad);wb=orientation(middle);wc=orientation(small);wd=orientation(skew);
        fronts(broadside,1.652,e,backE);
        we=orientation(broadside);
        // Intercepted water adds mass. The effective blade resonance
        // responds faster than the stems carrying whole sprays.
        float water=limit(.421f*local.cloud+.341f*local.shade+.541f*local.flow.q);
        dew=water;
        loading=1.f/std::sqrt(1.f+.29f*water);
        float grassRate=9.76f*loading,z=.413f+.119f*water;
        frontMode=Response::pole(.6271f,grassRate,z);
        skirtMode=Response::pole(.4383f,grassRate,z);
        grassA=Response::pole(1.033f,grassRate,z);
        grassB=Response::pole(3.376f,grassRate,z);
        grassC=Response::pole(8.883f,grassRate,z);
        grassD=Response::pole(2.218f,grassRate,z);
        for(int i=0;i<9;i++){
            // Effective natural angular rates, 5.32 to 14.20 rad/s
            // when dry. The central tissue matches the open field.
            float omega=grassRate+loading*(i-4)*1.11f;
            sward[i]={Response::pole(8.883f,omega,z),Response::pole(2.218f,omega,z)};
        }
    }
    static float pulse(float angle){
        float x=angle*.15915494309f+.5f;
        float t=(x-std::floor(x))-.5f;
        float w=t*(8.f-16.f*std::abs(t));
        return w*(.775f+.225f*std::abs(w));
    }
    static float pair(float a,float b,float x,float t){
        return t*pulse(a-x)+(1.f-t)*pulse(b-x);
    }
    Vec push(float speed,float side)const{
        return step(scale(flow,speed),across,side);
    }
    // Transport short waves along a rolling gust front. Project onto
    // the true tilted root plane, even on banks close to vertical.
    Vec bendSward(Vec p,Vec east,Vec north,Response rippleMode,Response sideMode)const{
        float landscape=pair(skirt-skirtMode.lag,reverse+skirtMode.lag,dot3(p,crossing),wSkirt)*skirtMode.gain;
        float front=pair(advance-frontMode.lag,recede+frontMode.lag,dot3(p,crest)-.69f*landscape,wFront)*frontMode.gain;
        float gust=pair(a-grassA.lag,backA+grassA.lag,dot3(p,broad)-.893f*front,wa)*grassA.gain;
        float wave=pair(b-grassB.lag,backB+grassB.lag,dot3(p,middle)-.373f*gust,wb)*grassB.gain;
        float ripple=pair(c-rippleMode.lag,backC+rippleMode.lag,dot3(p,small)-.684f*wave,wc)*rippleMode.gain;
        float turn=pair(d-sideMode.lag,backD+sideMode.lag,dot3(p,skew)+.281f*gust,wd)*sideMode.gain;
        float gustLoad=-.139f+.631f*front+.267f*landscape+.443f*gust+.226f*wave+.217f*turn;
        float rush=.5f+.5f*gustLoad/std::sqrt(.25f+gustLoad*gustLoad);
        float pressure=.674f+1.231f*rush*rush;
        float speed=pressure*(.182f+.141f*front+.112f*gust+.107f*wave+.0261f*ripple+.077f*turn);
        float side=pressure*(.037f*landscape+.067f*wave-.073f*gust+.014f*ripple-.076f*turn);
        Vec bend=push(gain*speed,gain*side),normal=cross3(east,north);
        bend=step(bend,normal,-dot3(normal,bend));
        return scale(bend,1.f/std::sqrt(1.f+1.9f*dot3(bend,bend)));
    }
    Vec grass(Vec p,Vec east,Vec north)const{
        return bendSward(p,east,north,grassC,grassD);
    }
    // Preserve the phase and the downwind lean of the unresolved
    // field. A short leaf and a tall culm respond differently to the
    // transverse eddies. Average pole parameters over their local
    // height band with the actual retained water load and damping.
    struct Shear {Response ripple,side;};
    Shear sward[9];
    Vec grass(Vec p,Vec east,Vec north,float rigidity)const{
        float k=8.f*limit(rigidity);
        int i=std::min(7,int(k));
        float a=k-i;
        auto at=[&](Response x,Response y){
            return Response{x.lag+a*(y.lag-x.lag),x.gain+a*(y.gain-x.gain)};
        };
        return bendSward(p,east,north,at(sward[i].ripple,sward[i+1].ripple),
                         at(sward[i].side,sward[i+1].side));
    }
    struct CrownSpring {
        Response A,B,D,E;
    };
    float e=0,backE=0,we=0,loading=1,sweep=1;
    static constexpr Vec broadside{.083f,.177f,-.027f};
    // A circular cantilever of similar proportions has bending
    // frequency proportional to trunk radius over length squared.
    // In a family of approximately fixed slenderness it scales as 1/L.
    // These are effective, flexible crown rates. Retain the rigid bole.
    static CrownSpring vibration(float frequency){
        struct Modes {
            CrownSpring row[129];
            Modes(){
                for(int i=0;i<=128;i++){
                    float w0=1.f+i*(6.f/128.f);
                    row[i]={Response::pole(1.033f,w0,.332f),Response::pole(3.376f,w0,.332f),
                            Response::pole(2.218f,w0,.332f),Response::pole(1.652f,w0,.332f)};
                }
            }
        };
        static const Modes modes;
        float q=std::clamp((frequency-1.f)*(128.f/6.f),0.f,127.999f);
        int i=int(q);
        float t=q-i;
        auto at=[&](Response a,Response b){
            return Response{a.lag+t*(b.lag-a.lag),a.gain+t*(b.gain-a.gain)};
        };
        const auto& p=modes.row[i];
        const auto& r=modes.row[i+1];
        return {at(p.A,r.A),at(p.B,r.B),at(p.D,r.D),at(p.E,r.E)};
    }
    Vec sway(Vec p,float height,int form=1)const{
        constexpr float stiffness[8]={34.19f,28.2f,23.1f,25.9f,31.9f,26.8f,21.7f,17.92f};
        auto branch=vibration(loading*stiffness[form]/std::max(2.f,height));
        float gust=pair(a-branch.A.lag,backA+branch.A.lag,dot3(p,broad),wa)*(sweep*branch.A.gain);
        float drag=pair(b-branch.B.lag,backB+branch.B.lag,dot3(p,middle),wb)*(sweep*branch.B.gain);
        float roll=pair(d-branch.D.lag,backD+branch.D.lag,dot3(p,skew),wd)*(sweep*branch.D.gain);
        float wake=pair(e-branch.E.lag,backE+branch.E.lag,dot3(p,broadside),we)*(sweep*branch.E.gain);
        // Wave groups carry intermittent correlated gusts across the
        // stand. Reconfiguration limits the load as foliage aligns.
        float gustLoad=-.086f+.278f*gust+.307f*wake;
        float rush=.5f+.5f*gustLoad/std::sqrt(.235f+gustLoad*gustLoad);
        float pushScale=canopy*(.987f+.874f*rush*rush);
        float u=pushScale*(.0261f*gust+.0159f*drag+.0171f*wake+.0253f);
        float v=pushScale*(.0109f*drag+.0203f*roll-.0091f*gust-.0084f*wake);
        float length=height/std::sqrt(1.f+33.f*(u*u+v*v));
        return push(length*u,length*v);
    }
    Vec tips(Vec base,float phase,float distance)const{
        // A single tip responds to three wave fronts. Keep each
        // response in its own lane, including the reflected phase.
        auto row=[](float d,float b,float c){return _mm_setr_ps(d,b,c,0.f);};
        __m128 at=row(skew.x,middle.x,small.x)*_mm_set1_ps(base.x)
                 +row(skew.y,middle.y,small.y)*_mm_set1_ps(base.y)
                 +row(skew.z,middle.z,small.z)*_mm_set1_ps(base.z)
                 +row(.473f,.219f,.617f)*_mm_set1_ps(phase);
        auto wave=[](__m128 angle){
            const __m128 half=_mm_set1_ps(.5f);
            __m128 x=angle*_mm_set1_ps(.15915494309f)+half;
            __m128 t=(x-_mm_floor_ps(x))-half;
            auto mag=[](__m128 v){return _mm_andnot_ps(_mm_set1_ps(-0.f),v);};
            __m128 w=t*(_mm_set1_ps(8.f)-_mm_set1_ps(16.f)*mag(t));
            return w*(_mm_set1_ps(.775f)+_mm_set1_ps(.225f)*mag(w));
        };
        __m128 forward=wave(row(d-.241f,b-.471f,c-1.621f)-at);
        __m128 reflected=wave(row(backD+.241f,backB+.471f,backC+1.621f)-at);
        __m128 weight=row(wd,wb,wc);
        float amplitudes[4];
        _mm_storeu_ps(amplitudes,weight*forward+(_mm_set1_ps(1.f)-weight)*reflected);
        float swing=amplitudes[0],bend=amplitudes[1],noise=amplitudes[2];
        return push(canopy*sweep*distance*(.084f*swing+.051f*bend+.013f*noise),
                    canopy*sweep*distance*(.026f*noise-.054f*swing-.029f*bend));
    }
    // A rotating tip has a fixed rest length. Rescale at the joint to
    // prevent the high-frequency component stretching petioles.
    static Vec bendTo(Vec root,Vec tip,Vec delta){
        Vec arm=diff(tip,root);
        float r2=std::max(1.e-12f,dot3(arm,arm));
        Vec transverse=step(delta,arm,-dot3(arm,delta)/r2);
        Vec moved=add(arm,transverse);
        return step(root,moved,std::sqrt(r2/std::max(1.e-12f,dot3(moved,moved))));
    }
    float flutter(Vec tip,float seed)const{
        return .831f*gain*pair(c-.687f,backC+.687f,dot3(tip,small)+seed,wc);
    }
};
Wind currentWind;
