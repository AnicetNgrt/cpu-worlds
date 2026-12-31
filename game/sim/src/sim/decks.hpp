// Optional prognostic microphysics for the gas giant, included in Grid.
// Temperatures in kelvin, pressures in bar and winds in m/s. Mixing
// ratios are in units of each species' deep reference abundance. A parcel
// contains vapor, suspended condensate and falling precipitation. NH4SH
// is an effective reaction reservoir, not a resolved chemical network.
//
// The reference adiabat and scale height belong to Aurelia. Pressure
// anchors are guided by the Jovian 0.7, 2.2 and 5 bar condensation model.
// They are not hard surfaces. A parcel has a history, a finite phase
// relaxation time, fallout, radiative feedback and turbulent entrainment.
struct Phase {
    float gas,cloud,rain;
};
struct Parcel {
    Phase phase[3];
};
static_assert(sizeof(Parcel)==9*sizeof(float));
struct Decks {
    vector<Parcel> state,next;
    vector<Filaments::Parcel> vents;
    bool initialized=false;
    explicit Decks(int n,int m):state(n),next(n),vents(m){}
    bool valid()const{
        for(auto& p:state)for(auto& a:p.phase){
            if(!std::isfinite(a.gas+a.cloud+a.rain)||a.gas<0||a.cloud<0||a.rain<0||
               a.gas>8||a.cloud>8||a.rain>8)return false;
        }
        return true;
    }
};
std::unique_ptr<Decks> decks;
static constexpr float dryT=165.f,scaleHeight=46.f,oneBar=48.f,gamma=.248f;
static constexpr float refBase[3]={.7f,2.2f,5.f};
static constexpr float latent[3]={3170,5170,6080};
static constexpr float fall[3]={5.7f,9.4f,17.1f};
static constexpr float thermalYield[3]={.48f,.36f,1.58f};
static constexpr float massOpacity[3]={3.14f,2.42f,2.64f};
static float temperature(float h){
    return max(111.f,dryT*(1.f-(gamma/scaleHeight)*(h-oneBar)));
}
static float logP(float h){
    const float top=oneBar+(1.f-111.f/dryT)*scaleHeight/gamma;
    return logf(temperature(h)/dryT)/gamma-max(0.f,h-top)*(dryT/111.f/scaleHeight);
}
static float loadWeight(float h){
    return std::exp(logP(h))/temperature(h);
}
static Parcel combine(const Parcel& a,const Parcel& b,float q){
    Parcel c;
    for(int k=0;k<3;k++){
        auto& m=a.phase[k];auto& n=b.phase[k];
        c.phase[k]={lerp(m.gas,n.gas,q),lerp(m.cloud,n.cloud,q),lerp(m.rain,n.rain,q)};
    }
    return c;
}
// In one parcel phase change conserves gas + crystal + rain. Rain first
// evaporates below a cloud base. Suspended crystals acquire a terminal
// velocity after coalescence. The only other local terms are ventilation
// and transfer from the cell above, both accounted separately.
static float exchange(Phase& p,float saturation,float dt,int j,float agitation){
    const float deficit=p.gas-saturation;
    const float vaporize=min(p.rain,max(0.f,-deficit)*dt/(dt+225.f));
    const float phase=clamp((deficit+vaporize)*dt/(dt+107.f),-p.cloud,p.gas);
    p.gas+=vaporize-phase;
    p.rain-=vaporize;
    p.cloud+=phase;
    const float conversion=max(0.f,p.cloud-(.039f+.037f*agitation))*dt/(dt+510.f+170.f*agitation);
    p.cloud-=conversion;p.rain+=conversion;
    return (phase-vaporize)*thermalYield[j];
}
static float rainFraction(float dt,float dz,int j){
    return min(.8f,dt*(fall[j]*.001f)/dz);
}
static float extinction(const Parcel& p){
    float opt=0;
    for(int j=0;j<3;j++){
        const auto& a=p.phase[j];
        opt+=massOpacity[j]*(a.cloud+.022f*a.rain);
    }
    return opt;
}
// Area-average the moving upper tracer sheet into the convection solve.
// The ~40 km nested mesh resolves it directly. The planetary mesh needs
// a footprint (near 390 km on the equator) to avoid aliasing narrow jets.
void feed(const Filaments& sheet){
    assert(decks);
    #pragma omp parallel for schedule(static)
    for(int y=0;y<s.h;y++)for(int x=0;x<s.w;x++){
        int i=cell(x,y);
        auto link=links[i].src;
        float px=4.f*(link.i+link.fx),py=4.f*(link.j+link.fy)+1.5f;
        Filaments::Parcel total{};
        int r=patch?0:2;
        const float spacing=1.625f;
        for(int j=-r;j<=r;j++)for(int k=-r;k<=r;k++){
            auto a=Filaments::read(sheet.state,Filaments::sample(px+spacing*k,py+spacing*j));
            total.wet+=a.wet;total.soot+=a.soot;
            total.omega+=a.omega;total.top+=a.top;
        }
        decks->vents[i]=Filaments::Parcel::mix({},total,1.f/sq(float(2*r+1)));
    }
}
void changePhase(float dt){
    if(!decks)return;
    const int plane=s.plane();
    const bool init=!decks->initialized;
    auto& old=decks->state;auto& nextFlow=decks->next;
    float base[3],invBase[3],lnRef[3];
    for(int j=0;j<3;j++){
        float factor=std::pow(refBase[j],gamma);
        base[j]=oneBar+(1.f-factor)*scaleHeight/gamma;
        invBase[j]=1.f/(dryT*factor);
        lnRef[j]=logf(refBase[j]);
    }
    // Backtrace with the pressure-projected velocity. Limit coordinates,
    // never extrapolate a cloud over the local grid's boundary.
    #pragma omp parallel for schedule(static)
    for(int k=0;k<s.d;k++){
        const float h=s.z0+k*dz;
        const float airMass=loadWeight(h);
        const float massRatio=k+1<s.d?loadWeight(h+dz)/airMass:0.f;
        const float logp=logP(h),temp=temperature(h);
        for(int y=0;y<s.h;y++)for(int x=0;x<s.w;x++){
            const int xy=cell(x,y),ix=xy+k*plane;
            const auto& g=grid[xy];auto& c=state[ix];
            auto& out=nextFlow[ix];
            const auto ed=jets?circulation[xy]:Jets::SiteValue{};
            const float vigor=clamp(.335f+.081f*c.w+.27f*g.plume+.216f*layer[xy].lift);
            const float warm=.87f*c.t+.43f*layer[xy].energy;
            const float vent=clamp(.438f+.64f*c.q+.22f*g.moisture+.20f*vigor+.069f*ed.spin+.36f*(decks->vents[xy].wet-.5f),.30f,1.41f);
            // Convective cooling and a displaced pressure surface bring
            // different species to saturation at different altitudes.
            const float displaced=clamp(.47f*(g.cap-96.f)+32.f*ed.fold+7.5f*ed.spin+
                6.1f*layer[xy].lift+6.f*vigor+16.f*decks->vents[xy].top,-28.f,61.f);
            const float cool=clamp(.36f*c.w+.31f*displaced,-9.f,24.f)*sat((h+90)/99.f);
            if(!init){
                out=interpolate(old,x-c.u*dt*.001f/g.dx,y-c.v*dt*.001f/g.dy,k-c.w*dt*.001f/dz,combine);
            }
            float heat=0;
            for(int j=0;j<3;j++){
                auto& p=out.phase[j];
                const float drive=1.f-j*.31f;
                const float below=h-base[j]-displaced*drive*.48f;
                const float effective=max(95.f,temp+warm-drive*cool+(j==0?1.7f:j==1?.2f:-4.3f));
                const float steam=std::exp(clamp(lnRef[j]-logp+latent[j]*(invBase[j]-1.f/effective),-17.f,1.f));
                // Intermittent mixing with a reservoir over a finite water
                // scale height. Rising air can keep crystals aloft. Dry
                // descending air carries very little upper-deck vapor.
                const float depth=(j==0?12.f:j==1?9.8f:18.1f)+(14.3f+4.1f*j)*vigor;
                const float a=std::exp(-max(0.f,below)/depth);
                // Downdrafts in the eye carry dry ammonia-poor air.
                // Deep water feeding is below the descending warm layer
                // and still vents through transient convective windows.
                const float clearing=j==2?.83f*sat((h+25.f)/67.f):.998f*sat((h+56.f)/39.f);
                const float clear=1.f-g.open*clearing;
                const float abyss=j==2?(1.05f+.48f*g.open+.12f*layer[xy].lift):1.f;
                const float source=vent*clear*a*(1.f-sat((h-153.f)/48.f))*abyss;
                if(init){
                    const float liquid=max(0.f,source-steam);
                    p={min(source,steam),liquid*.68f,liquid*.32f};
                }else{
                    const float replenish=dt/(dt+340.f+285.f*(1.f-vigor));
                    p.gas=lerp(p.gas,source,replenish);
                    const float dry=dt/(dt+848.f+1410.f*vigor);
                    p.cloud*=1-dry;
                    const float frac=rainFraction(dt,dz,j);
                    const float incoming=k+1<s.d?old[ix+plane].phase[j].rain*massRatio:0.f;
                    // Settling redistributes dry-mass-weighted precipitation.
                    // Precipitation reaching the bottom escapes this domain.
                    p.rain=lerp(p.rain,incoming,frac);
                    heat+=exchange(p,steam,dt,j,vigor);
                    p.rain=min(p.rain,8.f); // the wall of a strong storm goes over it. Neither the published section nor a saved state holds more
                }
            }
            if(!init){
                c.t=clamp(c.t+heat,-11,11);
                float load=out.phase[2].rain+.36f*(out.phase[0].rain+out.phase[1].rain);
                if(k&&k+1<s.d)c.w=clamp(c.w+.512f*heat-.00078f*dt*load,-18,18);
            }
            // The same condensate goes to the buoyancy and charging terms,
            // the shadow solve, the photon walk and every observer.
            const float chimney=clamp(vigor*g.storm+.12f*c.e);
            c.c=clamp(extinction(out)*(.86f+.34f*chimney),0,1.15f);
        }
        for(int y=0;y<s.h;y++)nextFlow[cell(s.w,y,k)]=nextFlow[cell(patch?s.w-1:0,y,k)];
    }
    ghost(state);
    old.swap(nextFlow);
    decks->initialized=true;
}
float pigment(int ix)const{
    const auto& c=state[ix];
    if(!decks)return c.a;
    const auto& p=decks->state[ix];
    float ammonia=p.phase[0].cloud,amber=p.phase[1].cloud,water=p.phase[2].cloud;
    const float reflect=(.81f*ammonia+.34f*amber+.68f*water)/(.03f+ammonia+amber+water);
    return clamp(.74f*c.a+.26f*reflect);
}
// Publish a compact vertical transect along the flight track. The three
// constituents use unsigned 10-bit values with a shared exponent in each
// phase. All measurements are from the same time as the rendered optics.
void section(vector<uint32_t>& out)const{
    if(!decks||!patch)return;
    auto& gridShape=atmosphere::curtain;
    assert(out.size()>=atmosphere::precipitating&&gridShape.h==s.d);
    auto pair=[](float a,float b,float scale){
        auto one=[&](float v){return uint32_t(clamp(v*scale+32768.f,0,65535)+.5f);};
        return one(a)|(one(b)<<16);
    };
    float alongX=dot(sun,sx),alongY=dot(sun,sy);
    if(ephemeris::enabled()){
        const insolation::Drive lamp(id,double(steps));
        alongX=lamp.main.cosine(sx);alongY=lamp.main.cosine(sy);
        if(alongX*alongX+alongY*alongY<1.e-14f){alongX=1.f;alongY=0.f;}
    }
    const float inv=1/sqrtf(alongX*alongX+alongY*alongY);
    alongX*=inv;alongY*=inv;
    for(int k=0;k<s.d;k++)for(int x=0;x<=gridShape.w;x++){
        float q=2.f*std::min(x,gridShape.w-1)/(gridShape.w-1)-1;
        float px=clamp(.5f+q*alongX*2670.f/7600.f)*(s.w-1),py=clamp(.5f+q*alongY*2670.f/5400.f)*(s.h-1);
        auto p=interpolate(decks->state,px,py,float(k),combine);
        auto c=interpolate(state,px,py,float(k),mix);
        auto plane=[&](int n)->uint32_t&{return out[gridShape.offset+gridShape.plane()*n+k*gridShape.stride()+x];};
        for(int j=0;j<3;j++){
            auto& a=p.phase[j];
            float peak=max(a.gas,max(a.cloud,a.rain));
            uint32_t e=peak<=1.f?0:peak<=2.f?1:peak<=4.f?2:3;
            auto packed=[&](float v){return uint32_t(clamp(v/(1u<<e))*1023.f+.5f);};
            plane(j)=packed(a.gas)|(packed(a.cloud)<<10)|(packed(a.rain)<<20)|(e<<30);
        }
        plane(3)=pair(c.u,c.v,100);
        plane(4)=pair(c.w,c.t,1024);
        const int index=cell(int(px+.5f),int(py+.5f),k);
        plane(5)=out[s.offset+index];
    }
}
