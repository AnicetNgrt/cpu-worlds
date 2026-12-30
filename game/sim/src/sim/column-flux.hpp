// Internal definitions of storm::Air. This header belongs inside the class.
    static inline void average(Layer& x,const Layer& y){
        float w=y.m/(x.m+y.m);
        x.wind=x.wind+(y.wind-x.wind)*w;
        x.t=blend(x.t,y.t,w);x.q=blend(x.q,y.q,w);x.c=blend(x.c,y.c,w);
        x.w=blend(x.w,y.w,w);x.m=.5f*(x.m+y.m);
    }
    template<bool upper> inline Layer euler(int i,const Column* columns)const{
        const auto& g=ground[i];
        const auto& c=mesh.cell[i];
        const Layer& a=upper?columns[i].high:columns[i].low;
        float other=upper?columns[i].low.m:columns[i].high.m;
        float factor=(.5f*dt/radius)*c.inv;
        float mass=a.m,flux=0,circulation=0;
        P pressure{},entropy{};
        // Near-surface virtual potential temperature in reduced
        // degrees. Remove mean lapse with the sampled terrain and
        // include the latent water carried by each geographic cell.
        auto theta=[](const Layer& a,const Site& here){
            return a.t+1.56f*a.q+3.46f*max(0.f,here.relief)-57.f*(a.m-1.f);
        };
        float local=theta(columns[i].low,g);
        // Momentum and all carried quantities use the same donor and
        // minmod limiter. Pack them into a single AVX2 register. The
        // mass in slot three is advanced by the face flux separately.
        auto load=[](const Layer& l){
            __m256 v;
            static_assert(sizeof(l)==sizeof(v));
            std::memcpy(&v,&l,sizeof(v));return v;
        };
        __m256 transported=_mm256_setzero_ps(),self=load(a);
        for(const auto& edge:c.edge){
            const int j=edge.next;
            const auto& pair=columns[j];
            const Layer& b=upper?pair.high:pair.low;
            float diff=b.m-a.m;
            float del=(upper?pair.low.m:pair.high.m)-other;
            float length=factor*edge.arc;
            float normal=.5f*edge.out.dot(a.wind+b.wind);
            float transfer=length*((a.m+b.m)*normal-(coupled?20.f:12.847f)*diff);
            mass-=transfer;
            // Monotonized piecewise-linear reconstruction at the shared
            // interface. Crossing a face swaps the continuation indices.
            // Equal edge fluxes traverse opposite sides of the sphere.
            bool inward=transfer<0.f;
            const auto& donor=columns[inward?edge.following:edge.previous];
            const Layer& back=upper?donor.high:donor.low;
            const Layer& u=inward?b:a;
            const Layer& v=inward?a:b;
            __m256 here=load(u),x=here-load(back),y=load(v)-here;
            __m256 zero=_mm256_setzero_ps();
            __m256 limited=_mm256_max_ps(_mm256_min_ps(y,x),zero)
                          +_mm256_min_ps(_mm256_max_ps(y,x),zero);
            constexpr float k=.355f,m=.27f;
            __m256 gain=_mm256_setr_ps(m,m,m,0,k,k,k,k);
            transported+=_mm256_set1_ps(transfer)*((self-here)-gain*limited);
            flux+=length*(b.wind-a.wind).dot(edge.out);
            circulation+=length*(b.wind-a.wind).dot(c.n.cross(edge.out));
            if constexpr(!upper)if(coupled)
                entropy=entropy+edge.out*((theta(pair.low,ground[j])-local)*length);
            float thermal=(pair.low.t-columns[i].low.t)-(ground[j].temperature-g.temperature);
            float potential=c2*(diff+coupling*del)+(upper?264.00000f:-188.00000f)*thermal;
            pressure=pressure+edge.out*(potential*length);
        }
        // The spherical pressure-velocity force is parallel transported
        // by projection into the cell tangent plane. Along-edge diffusion
        // is much weaker than the acoustic speed of either layer.
        float inv=1.f/max(.091f,mass);
        Layer cargo;
        std::memcpy(&cargo,&transported,sizeof(cargo));
        P velocity=a.wind+cargo.wind*inv-pressure-c.n.cross(a.wind)*(dt*g.coriolis);
        velocity=velocity+(g.inflow[upper]-a.wind)*(dt*(upper?1.f/247000.f:1.f/204000.f)*0.63000f);
        if(!upper)velocity=velocity-g.slope*(dt*(planet==4?.211f:.319f));
        velocity=velocity.tangent(c.n);
        Layer result{velocity,mass,a.t+cargo.t*inv,a.q+cargo.q*inv,a.c+cargo.c*inv,a.w+cargo.w*inv};
        // Diagnose upward motion from column continuity, boundary
        // lifting and unstable thermal stratification.
        float buoyancy=columns[i].low.t-columns[i].high.t-27.8f;
        float slope=bound(g.slope.dot(velocity),-1.6f,1.6f);
        float vorticity=circulation/dt;
        float cyclone=ramp((std::copysign(1.f,g.coriolis)*vorticity-.000021f)*10641.f);
        float spin=cyclone*ramp((velocity.length()-4.f)*.052f);
        float supply=(planet==0?.33f+.67f*g.sea:planet==3?.29f+.61f*g.plume:.65f);
        float cell=spin*supply*ramp((g.humidity-.36f)*2.1f);
        float slant=.079f*g.front,wetLift=.48f*cell;
        if(coupled){
            if constexpr(upper)slant=0;
            else{
                // Isentropic ascent of moist air through a cross-front
                // thermal gradient. The gradient here contains dt.
                P storm=a.wind-columns[i].high.wind*.83f;
                float ascent=-entropy.dot(storm)*(1.f/(dt*.00358f));
                float chart=bound(a.q/(.31f+a.q));
                float gradient=bound(entropy.length()*819.65f);
                slant=1.7f*bound(ascent,-.78f,1.51f)*(.38f+.62f*chart)
                         +.751f*gradient*ramp((cell+.14f)*1.3f);
            }
            wetLift=.7128f*cell;
        }
        float force=bound(wetLift+(upper?2660.f:-4970.f)*flux/dt+.192010f*buoyancy
                  +(upper?.15f:.886f)*slope+.447f*g.plume
                    +.28f*ramp((a.c-.061f)*1.313f)+slant,-2.09f,3.8f);
        // A storm is maintained by moist inflow into the dynamical
        // low and weakened by mixing dry environmental air. Its ascent
        // remains tied to relative vorticity and actual surface supply.
        if(coupled){
            float fall=bound((.979f-columns[i].low.m)*11.3f);
            float swirl=ramp((std::copysign(1.f,g.coriolis)*vorticity+.000004f)*11711.f);
            float moist=ramp((columns[i].low.q-.21f)*.281f);
            float core=fall*swirl*moist*(.51f+.49f*g.sea);
            force+=core*(upper?.367f:.811f);
        }
        result.w+=dt*(force-result.w)*(upper?1.f/2310.f:1.f/1630.f);
        return result;
    }
    inline void physics(Column& q,const Site& g,const insolation::Drive& lamp,const P& normal)const{
        Layer& a=q.low;Layer& b=q.high;
        // Transport of moist enthalpy in rising plumes. Equal and opposite
        // fluxes on a common mass scale avoid a moisture source at the
        // interface. Negative buoyancy slows exchange under inversions.
        float transfer=dt*(.008f+max(0.f,a.w+.22f*b.w))*0.70000f/18420.f;
        float xa=transfer/max(a.m,.12f),xb=transfer/max(b.m,.12f);
        auto exchange=[&](float& x,float& y,float bias=0){
            float d=x-y-bias;x-=xa*d;y+=xb*d;
        };
        exchange(a.q,b.q);exchange(a.c,b.c);exchange(a.t,b.t,27.8f);
        P shear=a.wind-b.wind;
        a.wind=a.wind-shear*xa;b.wind=b.wind+shear*xb;
        float lowGain=0,highGain=0;
        if(lamp.active){
            // Effective sensible heat capacities in J/(m^2 K). Water
            // has the longest memory. The two prognostic temperatures
            // retain the heat, including across restart boundaries.
            const float reflected=planet==0?.219f-.142f*g.sea:planet==3?.257f:.665f;
            const float capacity=planet==0?1.57e6f+6.84e6f*g.sea:planet==3?3.48e6f:1.75e6f;
            auto solar=lamp.partition(normal,2.1f*a.c+3.45f*b.c,reflected);
            // Remove the annual contribution represented by geography.
            // Retain eclipses, obliquity and instantaneous orbital flux.
            lowGain=(solar.ground-.67f*(1.f-reflected)*lamp.reference)*(1361.f*18440.f/capacity);
            highGain=(solar.upper-.058f*lamp.reference)*(1361.f*28900.f/2.5e6f);
        }
        if(coupled){
            // The higher cloud tops lose less thermal radiation to space.
            // Water also closes part of the window between the warm surface
            // and the upper layer. Transfer that portion within the column.
            float ir=1.76f*a.c+4.275f*b.c+.058f*a.q+.133f*b.q;
            float shield=1.f-1.f/(1.f+ir);
            float net=132.f*(shield-.398f);
            float source=54.12f*(.49f-shield);
            lowGain+=(net*.41f+source)*(18440.f/2.63e6f);
            highGain+=(net*.59f-source)*(28900.f/2.5e6f);
        }
        auto cloud=[&](Layer& z,bool upper){
            float target=g.temperature-(upper?27.8f:0.f);
            if(lamp.active)target+=upper?highGain:lowGain;
            float heatFlux=ramp((g.temperature+4.f)*.043f)*g.sea;
            float fetch=bound(.041f*a.wind.length());
            float humidity=bound(g.humidity*(upper?.874f:1.f)+.06f*(1.f-fetch)
                            +.098f*fetch*heatFlux+0.11088f*g.front,.21f,1.116f);
            if(coupled){
                // Bulk surface transfer supplies vapour where winds carry
                // drier parcels over water. Downdrafts import unsaturated
                // air, while elevated fronts draw from the rising layer.
                float mix=ramp((a.w+.081f)*2.77f);
                humidity=bound(g.humidity*(upper?.7185f:.933f)+.067f*fetch*heatFlux
                         +.042f*fetch*g.sea+.091f*mix-.092f*max(0.f,-a.w),.21f,1.054f);
                // Upper-layer pressure deficit and air-sea contrast
                // modulate the boundary flux, with a Clausius-limited
                // marine supply. No geographical storm mask is used.
                float div=ramp((.997f-a.m)*8.76f);
                float ascent=ramp((a.w+.031f)*2.1f);
                float humidityFlux=.517140f*(.57f*div+.41f*ascent+.326f*fetch*fetch)*(.45f+.55f*g.sea);
                humidity=bound(humidity+humidityFlux,.183f,1.076f);
            }
            float lift=upper?.295f*z.w:.788f*z.w;
            if(coupled)lift*=.9f;
            float capacityHere=capacity(z.t,upper);
            float supply=capacity(target,upper)*humidity;
            // Ocean evaporation and land surface moisture availability.
            float recharge=upper?1.f/60600.f:(.18f+g.reservoir+.83f*fetch)/10670.f;
            if(coupled)recharge=.79f*(upper?1.f/65300.f:(.43f+g.reservoir+.91f*fetch)/18310.f);
            if(coupled&&!upper)recharge*=.946f+.841f*ramp((a.w-.018f)*2.41f);
            z.q+=dt*(supply-z.q)*recharge;
            z.t+=dt*((target-z.t)/(upper?28900.f:18440.f)-.00194f*lift);
            float capacityAloft=capacityHere*bound(1.f-.169f*lift,.61f,1.25f);
            // The unresolved column is a symmetric triangular mixture
            // of sub-saturated and saturated parcels. The following
            // positive-part expectation is the exact integral over
            // that PDF. Condensation and evaporation are reversible
            // until fallout removes some of the condensate.
            float delta=z.q+z.c-capacityAloft;
            float spread=capacityHere*((planet==3?.81f:planet==4?1.236f:1.f)*(0.570000f+.165f*std::abs(lift)+.126f*g.front));
            if(coupled)spread=capacityHere*(.502f+.147f*std::abs(lift));
            float a0=max(0.f,1.f-std::abs(delta)/spread);
            float targetCloud=max(delta,0.f)+(spread/6.f)*sq(a0)*a0;
            float dq=(targetCloud-z.c)*dt*(targetCloud>z.c?1.f/660.f:1.f/1530.f);
            dq=bound(dq,-z.c,z.q);
            z.q-=dq;z.c+=dq;
            z.t+=dq*(coupled?(upper?2.38f:2.21f):(upper?2.36f:1.93f));
            // The hydrometeor worker resolves the resulting precipitation
            // in sixteen layers. This column only retains the bulk pool.
            float excess=max(0.f,z.c-.021f);
            float fallout=excess*dt*min(.0031f,(1.f+.943f*excess)/(upper?7760.f:3920.f));
            z.c=max(0.f,z.c-fallout);
            return fallout;
        };
        float top=cloud(b,true);
        a.c+=top*.62f*b.m/max(a.m,.12f);
        float bottom=cloud(a,false);
        a.t-=1.47f*bottom;
        a.w-=0.920000f*bottom;
        // Deep diabatic ascent lifts mass out of the lower layer.
        // Transfer momentum, latent water and sensible heat with the
        // rising parcel. A slow compensating flow relaxes the column
        // toward the gradient-wind stratification.
        float lift=bound(.51f*a.c+.83f*b.c+.93f*a.w-.22f,-.5f,3.f);
        float amount=dt*(0.000002402f*lift+(a.m-b.m-g.normal)*(1.f/99200.f));
        if(coupled){
            // Latent heating lifts mass from the humid lower layer.
            // Projection of its outflow on the upper isentrope links
            // vortical motion and the pressure deficit to the plume.
            const float heat=bound(2150.f*(bottom+.57f*top)/dt,0.f,.85f);
            const float plume=bound(.43f*a.c+.83f*b.c+.933f*a.w+heat-.189f,-.45f,2.4f);
            amount=dt*(8.4e-6f*plume+(a.m-b.m-g.normal)*(1.f/63100.0f));
        }
        auto carry=[&](Layer& src,Layer& dst,float quantity,float drop){
            float w=quantity/(dst.m+quantity);
            dst.t=blend(dst.t,src.t-drop,w);
            dst.q=blend(dst.q,src.q,w);dst.c=blend(dst.c,src.c,w);
            dst.wind=dst.wind+(src.wind-dst.wind)*w;
            dst.m+=quantity;src.m-=quantity;
        };
        if(amount>0.f)carry(a,b,amount,27.8f);
        else carry(b,a,-amount,-27.8f);
    }
    static bool valid(const Layer& s){
        return s.m>.07f&&s.m<3.96f&&s.t<94.f&&s.t>-111.f&&s.q>=0&&s.q<148.f&&s.c>=0&&s.c<70.f&&
               std::abs(s.w)<15.f&&s.wind.dot(s.wind)<sq(389.f);
    }
public:
    Air(const Mesh& m,int id,uint32_t source):mesh(m),planet(id),seed(source+1733u*id),
       radius(world[id].radius*1.e6f),twiceOmega(id==3?.000169f:id==4?.000118f:
           ephemeris::enabled()?float(2.*ephemeris::sea.spin):.0001458f),
       c2(id==3?44200.f:id==4?51200.f:ephemeris::enabled()?77100.0f:37100.f),
       coupled(id==0&&ephemeris::enabled()),pole(axis(id)),
       xAxis(pole.cross(P{0,0,1}).unit()),zAxis(xAxis.cross(pole)),
       cells(count),work(count),summary(count),ground(count){
        if(id==0)(void)peri::geo::climate::annual();
        hydrostatic();
        auto seeds=vortices();
        #pragma omp parallel for schedule(static)
        for(int i=0;i<count;i++)initialize(i,seeds);
        vector<float> bed(count),tmp(count);
        for(int i=0;i<count;i++)bed[i]=ground[i].bed;
        for(int k=0;k<2;k++){
            #pragma omp parallel for schedule(static)
            for(int i=0;i<count;i++){
                float sum=.52f*bed[i];
                for(auto& e:mesh.cell[i].edge)sum+=.12f*bed[e.next];
                tmp[i]=sum;
            }
            bed.swap(tmp);
        }
        #pragma omp parallel for schedule(static)
        for(int i=0;i<count;i++){
            const auto& c=mesh.cell[i];
            P slope{};
            for(auto& e:c.edge)slope=slope+e.out*((bed[e.next]-bed[i])*e.arc);
            ground[i].slope=slope.tangent(c.n)*(.5f*c.inv/radius);
        }
    }
    const Site& site(int i)const{return ground[i];}
    float latitude(P normal)const{return normal.dot(pole);}
    bool rotating()const{return coupled;}
    const Column& state(int i)const{return cells[i];}
    const Mesh& grid()const{return mesh;}
    float planetRadius()const{return radius;}
    float vapor(const Layer& z,bool upper)const{return z.q/max(.0001f,capacity(z.t,upper));}
    void advance(unsigned previous=1){
        int bad=0;
        for(int k=0;k<spin;k++){
            const insolation::Drive lamp(planet,(double(previous)-1.)*spin+k+.5);
            #pragma omp parallel
            {
                #pragma omp for schedule(static)
                for(int i=0;i<count;i++)work[i]={euler<false>(i,cells.data()),euler<true>(i,cells.data())};
                #pragma omp for schedule(static) reduction(|:bad)
                for(int i=0;i<count;i++){
                    Column stage{euler<false>(i,work.data()),euler<true>(i,work.data())};
                    Column& result=cells[i];
                    average(result.low,stage.low);average(result.high,stage.high);
                    physics(result,ground[i],lamp,mesh.cell[i].n);
                    if(!valid(result.low)||!valid(result.high))bad=1;
                }
            }
        }
        if(bad)throw std::runtime_error("unbounded circulation");
    }
    void pack(uint32_t* dst){
        #pragma omp parallel for schedule(static)
        for(int i=0;i<count;i++){
            const Layer& a=cells[i].low;
            const Layer& b=cells[i].high;
            float moisture=vapor(a,false);
            summary[i]={a.wind*.761f+b.wind*.239f,a.m-1.f,a.t,moisture,a.w,a.c,b.c};
        }
        #pragma omp parallel for schedule(static)
        for(unsigned j=0;j<H;j++){
            uint32_t* p=dst+j*stride;
            for(unsigned x=0;x<W;x++){
                const auto& address=mesh.map[j*W+x];
                Diagnosis d=sample(summary.data(),address);
                p[x]=packWord(d.wind.dot(address.east),d.wind.dot(address.north),d.pressure,d.temp);
                p[x+plane]=storm::pack(d.humidity*.684f,.5f+d.vertical*.143f,massCode(d.stratus),massCode(d.anvil));
            }
            p[W]=p[0];p[plane+W]=p[plane];
        }
    }
    static inline uint32_t packWord(float u,float v,float p,float t){
        return storm::pack((128.f+u)*(.00392156863f),(128.f+v)*(.00392156863f),.5f+.866f*p,.5f+.00916f*t);
    }
    bool write(std::FILE* file)const{return std::fwrite(cells.data(),sizeof(Column),count,file)==count;}
    bool read(std::FILE* file){
        if(std::fread(cells.data(),sizeof(Column),count,file)!=count)return false;
        for(auto& c:cells)if(!valid(c.low)||!valid(c.high))return false;
        return true;
    }
    void budget(unsigned step)const{
        double mass[2]={},ke=0,cloud=0,dry=0,wet=0,motion=0;
        float maxWind=0,minM=10,maxM=0;
        for(int i=0;i<count;i++){
            const auto& c=cells[i];
            double d=mesh.cell[i].area/(4.*pi);
            mass[0]+=d*c.low.m;mass[1]+=d*c.high.m;
            double v=c.low.wind.length();
            maxWind=max(maxWind,float(v));
            minM=min(minM,c.low.m);maxM=max(maxM,c.low.m);
            ke+=d*sq(v);
            cloud+=d*(c.low.c+c.high.c);
            wet+=d*(c.low.c+c.high.c>.23f);dry+=d*(c.low.c+c.high.c<.007f);
            motion+=d*std::abs(c.low.w);
        }
        std::fprintf(stderr,"air,%d,%u,%.9g,%.9g,%.5g,%.5g,%.4f,%.4f,%.4f,%.5g,%.5g,%.6g\n",planet,
            step,mass[0],mass[1],minM,maxM,std::sqrt(ke),maxWind,cloud,dry,wet,motion);
    }
