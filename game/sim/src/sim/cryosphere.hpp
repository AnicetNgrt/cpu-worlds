#pragma once
// Glacia's ice sheet and suspended water. The atmosphere supplies
// weather and precipitation, without changing its prognostic state.
// Distances here are metres, times in atmospheric seconds, pressures
// in kPa and water load in kg/m^2. The solver publishes two planes.
struct Cryosphere {
    static constexpr int W=atmosphere::cryo.w,H=atmosphere::cryo.h,count=W*H;
    static constexpr float compliance=.000078f;
    static constexpr float gravity=8.18f;
    static constexpr uint32_t signature=0x31454743u;
    struct State {
        float temperature,snow,drift,crystal;
        float deviator,shear,pressure,aperture,discharge;
    };
    static_assert(sizeof(State)==36);
    struct Air {
        float east,north,moisture,warming,precipitation,cloud;
        Air blend(Air z,float t)const{
            return {lerp(east,z.east,t),lerp(north,z.north,t),
                    lerp(moisture,z.moisture,t),lerp(warming,z.warming,t),
                    lerp(precipitation,z.precipitation,t),lerp(cloud,z.cloud,t)};
        }
    };
    struct Surface {
        Vec normal,east,north;
        float bed,sun,ice,faultC,faultS,yield,feed,residence;
    };
    struct Flux {float west,east,south,north;};
    struct Latitude {
        double area;
        float eastFace,southFace,northFace;
    };
    Latitude grid[H];
    vector<Surface> surface;
    vector<State> state;
    vector<Air> forcing;
    vector<Flux> air;
    vector<State> next;
#if defined(PERI_CRYO_PROBE)
    struct Record {
        double source,emitted,loss,net,transport;
        float speed,salt,limit,pre,available;
    };
    vector<Record> book=vector<Record>(count);
#endif
    static int cell(int x,int y){return x+y*W;}
    static int west(int x){return x?x-1:W-1;}
    static int east(int x){return x==W-1?0:x+1;}
    // Integrate the long-term geology over this atmospheric finite
    // volume. A 7×7 quadrature keeps narrow openings from being chosen
    // solely by the column centre. The structure tensor estimates the
    // local normal to preferential outlets of the brine network.
    static void inherited(Surface& s,int x,int y,float& initial){
        const auto* chart=peri::geo::paleo::archive(4);
        if(!chart)return;
        constexpr double pi=3.14159265358979323846;
        constexpr int n=7;
        const double lon=(x-.5*W)*(2.*pi/W),south=(y-.5*H)*(pi/H);
        const double a=std::sin(south),b=std::sin(south+pi/H);
        double salt=0,damage=0,trench=0,frost=0,heat=0;
        double matrix[n][n];
        int stride=int(chart->stride),side=int(chart->n);
        for(int v=0;v<n;v++){
            double ny=a+((v+.5)/n)*(b-a),r=std::sqrt(1.-ny*ny);
            for(int u=0;u<n;u++){
                double angle=lon+((u+.5)/n-.5)*(2.*pi/W);
                double nx=r*std::sin(angle),nz=r*std::cos(angle);
                double den=.5*side/(std::abs(nx)+std::abs(ny)+std::abs(nz)),pad=max(0.,-ny);
                int i=std::clamp(int(.5*side+(nx+(nx<0?-pad:pad))*den),0,side-1);
                int j=std::clamp(int(.5*side+(nz+(nz<0?-pad:pad))*den),0,side-1);
                int idx=(i+1)+(j+1)*stride;
                uint32_t first=chart->geometry[idx],second=chart->texture[idx],third=chart->state[idx];
                double h=double(second&255),s=double(first>>24),m=double((second>>16)&255);
                damage+=s;trench+=m;salt+=h;
                frost+=double(second>>24);heat+=double(third&255);
                matrix[v][u]=s+.7*m+.38*h;
            }
        }
        constexpr double weight=1./(255.*n*n);
        float weak=clamp(float(weight*(damage+.67*trench+.5*salt)));
        float snow=float(weight*frost),warm=float(weight*heat);
        double p=0,q=0,sum=0;
        for(int v=1;v<n-1;v++)for(int u=1;u<n-1;u++){
            double west=matrix[v][u+1]-matrix[v][u-1],north=matrix[v+1][u]-matrix[v-1][u];
            p+=west*west-north*north;
            q+=2.*west*north;
            sum+=west*west+north*north;
        }
        double strength=std::sqrt(p*p+q*q);
        if(strength>1.){
            float w=clamp(float(1.38*weak*strength/(sum+1)));
            float f=s.faultC*(1.f-w)+float(p/strength)*w;
            float t=s.faultS*(1.f-w)+float(q/strength)*w;
            float len=std::sqrt(f*f+t*t);
            if(len>.01f){s.faultC=f/len;s.faultS=t/len;}
        }
        // Keep the compliance and recurrent pressure solve in kPa as
        // before. Only its static material coefficients are changed.
        s.ice=clamp(.24f*s.ice+.74f*snow+.236f-.24f*warm-.27f*weak);
        s.yield=clamp(.31f*s.yield+92.f+21.f*s.ice-20.f*weak,103.f,177.f);
        s.feed=clamp(.35f*s.feed+75.f+23.f*warm+25.f*weak,116.f,182.f);
        s.residence=clamp(.38f*s.residence+1690.f+1320.f*s.ice-601.f*weak,1110.f,4820.f);
        initial=clamp(.29f*initial+.653f*snow+.08f*weak);
    }
    explicit Cryosphere(const Grid& g):surface(count),state(count),
        forcing(count),air(count),next(count){
        assert(g.id==4);
        constexpr double pi=3.141592653589793,dl=2.*pi/W,dphi=pi/H;
        const double radius=1.e6*world[4].radius;
        for(int y=0;y<H;++y){
            double south=dphi*(y-H/2),north=dphi*(y-H/2+1);
            double a=dl*radius*radius*(std::sin(north)-std::sin(south));
            grid[y]={a,float(dphi*radius),y?float(std::cos(south)*dl*radius):0.f,
                      y+1<H?float(std::cos(north)*dl*radius):0.f};
        }
        #pragma omp parallel for schedule(static)
        for(int y=0;y<H;++y){
            double phi=dphi*(y+.5-H/2);
            for(int x=0;x<W;++x){
                auto& s=surface[cell(x,y)];
                double lon=dl*(x-W/2);
                double cl=std::cos(phi),u=std::sin(lon),v=std::cos(lon);
                s.normal={float(u*cl),float(std::sin(phi)),float(v*cl)};
                s.east={float(v),0.f,float(-u)};
                s.north=cross(s.normal,s.east);
                s.sun=ephemeris::enabled()?insolation::Drive(4,double(g.steps)).power(s.normal):
                    max(0.f,dot(s.normal,sun));
                peri::geo::Frame land;
                land.init(4,u*cl*world[4].radius,std::sin(phi)*world[4].radius,v*cl*world[4].radius);
                s.bed=land.level;
            }
        }
        #pragma omp parallel for schedule(static)
        for(int y=0;y<H;++y){
            for(int x=0;x<W;++x){
                int j=cell(x,y);
                auto& s=surface[j];
                const auto& g=grid[y];
                float dx=float(g.area/g.eastFace);
                float wx=(surface[cell(east(x),y)].bed-surface[cell(west(x),y)].bed)*(.5f/dx);
                float wy=(surface[cell(x,min(H-1,y+1))].bed-surface[cell(x,max(0,y-1))].bed)*(.5f/g.eastFace);
                float slope=std::sqrt(wx*wx+wy*wy);
                float weakness=clamp(slope*66.f);
                float strata=noise(s.normal,23.71f,3317);
                s.ice=clamp(.563f+strata*.23f-.46f*weakness+(s.bed-8300.f)*.000067f);
                float q=std::atan2(wy,wx);
                s.faultC=std::cos(2*q);
                s.faultS=std::sin(2*q);
                s.yield=132.f+31.f*s.ice+21.f*strata-19.f*weakness;
                s.feed=142.f+27.f*weakness-16.f*strata;
                s.residence=1920.f+1940.f*s.ice+720.f*strata;
                float initial=.5f+.5f*noise(s.normal,73.17f,7731);
                inherited(s,x,y,initial);
                state[j]={229.f+18.f*s.sun-8.f*sq(s.normal.y),3.6f+18.f*initial,
                          0,0,0,0,s.feed*(.45f+.55f*initial),0,0};
            }
        }
    }
    void wind(const Grid& g){
        vector<Air> lower(g.s.plane());
        #pragma omp parallel for schedule(static)
        for(int y=0;y<g.s.h;++y){
            for(int x=0;x<g.s.w;++x){
                int j=g.cell(x,y);
                int z=std::clamp(int(std::ceil((g.grid[j].height-g.s.z0)/g.dz)),0,g.s.d-3);
                auto a=g.state[g.cell(x,y,z)],b=g.state[g.cell(x,y,z+1)],c=g.state[g.cell(x,y,z+2)];
                auto mean=[](float x,float y,float z){return .62f*x+.28f*y+.1f*z;};
                auto layer=g.layer[j];
                lower[j]={mean(a.u,b.u,c.u),mean(a.v,b.v,c.v),mean(a.q,b.q,c.q),
                           mean(a.t,b.t,c.t)+layer.energy,layer.rain,mean(a.c,b.c,c.c)};
            }
            lower[g.cell(g.s.w,y)]=lower[g.cell(0,y)];
        }
        #pragma omp parallel for schedule(static)
        for(int y=0;y<H;++y){
            float v=(y+.5f)*(g.s.h-1)/H;
            int k=int(v);
            for(int x=0;x<W;++x){
                float u=float(x*g.s.w)/W;
                int j=int(u);
                auto row=[&](int i){return lower[g.cell(j,i)].blend(lower[g.cell(j+1,i)],u-j);};
                forcing[cell(x,y)]=row(k).blend(row(k+1),v-k);
            }
        }
    }
    // A slowly rotating degree-two stress source in the planet frame.
    static Vec tide(double t){
        double q=t*(6.283185307179586/86473.);
        return unit({float(std::sin(q)),float(.412*std::sin(q*.617+.29)),float(std::cos(q))});
    }
    void sources(float dt,double time){
        const insolation::Drive lamp(4,time/dt-.5);
        const Vec a=tide(time-dt),b=tide(time);
        if(lamp.active){
            #pragma omp parallel for schedule(static)
            for(int j=0;j<count;j++)surface[j].sun=lamp.power(surface[j].normal);
        }
        #pragma omp parallel for schedule(static)
        for(int j=0;j<count;++j){
            const auto& s=surface[j];
            const auto& f=forcing[j];
            auto& w=state[j];
            // Two independent components of a trace-free Maxwell sheet.
            // Solve stress relaxation exactly for constant strain rate
            // over the step and resolve the load across the local fault.
            float tx=dot(a,s.east),ty=dot(a,s.north);
            float ux=dot(b,s.east),uy=dot(b,s.north);
            float timeScale=clamp(9700.f+155.f*(237.f-w.temperature),3200.f,18500.f);
            float relax=std::exp(-dt/timeScale);
            float strength=83.f*(1.f-relax)*timeScale/dt;
            w.deviator=relax*w.deviator+strength*((ux*ux-uy*uy)-(tx*tx-ty*ty));
            w.shear=relax*w.shear+2.f*strength*(ux*uy-tx*ty);
            float normal=s.faultC*w.deviator+s.faultS*w.shear;
            float shear=s.faultC*w.shear-s.faultS*w.deviator;
            // Reservoir recharge competes with discharge through a
            // compliant slot. Cubic aperture controls conductance.
            float traction=.56f*normal+.32f*std::abs(shear);
            float opening=sat((w.pressure+traction+58.f*w.aperture-s.yield)/28.f);
            float response=1.f-std::exp(-dt/(opening>w.aperture?150.f:327.f));
            w.aperture+=response*(opening-w.aperture);
            float recharge=1.f/s.residence;
            float drain=(1.f/432.f)*sq(w.aperture)*w.aperture;
            float rate=recharge+drain,equilibrium=s.feed*recharge/rate;
            float fall=-std::expm1(-dt*rate);
            float integral=dt*equilibrium+(w.pressure-equilibrium)*fall/rate;
            float spray=drain*integral*compliance;
            w.pressure+=fall*(equilibrium-w.pressure);
            w.crystal+=spray;
            w.discharge=spray/dt;
            // Near-surface wind threshold in degrees Celsius from the
            // Dery-Yau saltation relation. An explicit snow reservoir
            // limits wind stripping even in a long dry gale.
            float speed=std::sqrt(f.east*f.east+f.north*f.north);
            float airT=226.f+24.f*s.sun-13.f*sq(s.normal.y)+2.13f*f.warming
                -.0021f*(s.bed-8700.f);
            float deg=clamp(airT-273.15f,-55.f,0.f);
            float threshold=9.43f+deg*(.18f+.0033f*deg);
            float excess=max(0.f,speed-threshold);
            float lift=.046f*sq(excess)/(75.f+sq(excess));
            float snowfall=(.0000031f+.00031f*f.precipitation+.000017f*f.cloud)*dt;
            w.snow+=snowfall;
            float erode=min(w.snow,max(0.f,lift-w.drift)*(-std::expm1(-dt/117.f)));
            w.snow-=erode;w.drift+=erode;
            float dry=clamp(1.11f-f.moisture);
            float driftLoss=w.drift*(-std::expm1(-dt*(.00031f+.0013f*dry)));
            float vaporLoss=w.crystal*(-std::expm1(-dt*(.00012f+.00069f*dry)));
            w.drift-=driftLoss;w.crystal-=vaporLoss;
            float deposit=w.drift*(-std::expm1(-dt/(171.f+21.f*speed)));
            float frost=w.crystal*(-std::expm1(-dt/(1320.f+12.f*speed)));
            w.drift-=deposit;w.crystal-=frost;w.snow+=deposit+frost;
            // Upper-snow heat budget. 5 cm at 300 kg/m^3 with a
            // heat capacity of 2100 J/(kg K). Surface albedo rises
            // with accumulated snow. Include latent cooling of drift.
            float albedo=.427f+.421f*w.snow/(w.snow+5.8f);
            float absorbed=(1.f-albedo)*832.f*s.sun*std::exp(-1.64f*f.cloud);
            float infrared=.972f*5.6703744e-8f*(sq(sq(airT))-sq(sq(w.temperature)));
            float sensible=(airT-w.temperature)*(2.37f+.69f*speed);
            float ground=(235.f-w.temperature)*1.477f;
            float energy=dt*(absorbed+infrared+sensible+ground)-2.834e6f*driftLoss;
            float temp=w.temperature+energy/31500.f;
            float melt=min(w.snow,max(0.f,temp-273.15f)*(31500.f/334000.f));
            w.temperature=clamp(temp,195.f,273.15f);
            w.snow-=melt;
            float burial=max(0.f,w.snow-17.f)*min(1.f,dt/79300.f);
            w.snow-=burial;
#if defined(PERI_CRYO_PROBE)
            auto& rec=book[j];
            rec.source=snowfall+compliance*recharge*(s.feed*dt-integral);
            rec.emitted=spray;
            rec.loss=melt+driftLoss+vaporLoss+burial;
            rec.speed=speed;rec.salt=erode;
            rec.available=w.snow;
            rec.pre=w.drift+w.crystal;
#endif
        }
    }
    // Airborne ice and drifting crystals use the same donor volumes.
    // The integrated flux at each face is shared with the neighbour.
    // Outflow is bounded at the narrow polar cells, where unrestricted
    // zonal Courant numbers would exceed one.
    void transport(float dt){
        #pragma omp parallel for schedule(static)
        for(int y=0;y<H;++y){
            auto& r=grid[y];
            float k=float(.5*dt/r.area);
            for(int x=0;x<W;++x){
                int j=cell(x,y);
                auto& w=forcing[j];
                float left=-min(0.f,w.east+forcing[cell(west(x),y)].east)*r.eastFace*k;
                float right=max(0.f,w.east+forcing[cell(east(x),y)].east)*r.eastFace*k;
                float down=-min(0.f,w.north+forcing[cell(x,max(0,y-1))].north)*r.southFace*k;
                float up=max(0.f,w.north+forcing[cell(x,min(H-1,y+1))].north)*r.northFace*k;
                float limit=.947f/max(.947f,left+right+up+down);
                air[j]={left*limit,right*limit,down*limit,up*limit};
#if defined(PERI_CRYO_PROBE)
                book[j].limit=limit;
#endif
            }
        }
        #pragma omp parallel for schedule(static)
        for(int y=0;y<H;++y){
            auto& r=grid[y];
            int b=max(0,y-1),t=min(H-1,y+1);
            float low=y?float(grid[b].area/r.area):0.f;
            float high=y+1<H?float(grid[t].area/r.area):0.f;
            for(int x=0;x<W;++x){
                int j=cell(x,y),l=cell(west(x),y),h=cell(east(x),y);
                int u=cell(x,b),v=cell(x,t);
                auto f=air[j];
                float local=1-(f.north+f.south+f.east+f.west);
                auto advect=[&](float State::*weight){
                    return state[j].*weight*local+state[l].*weight*air[l].east+state[h].*weight*air[h].west+
                           state[u].*weight*(air[u].north*low)+state[v].*weight*(air[v].south*high);
                };
                auto& a=next[j];
                a=state[j];
                a.crystal=advect(&State::crystal);
                a.drift=advect(&State::drift);
            }
        }
        next.swap(state);
    }
    void step(const Grid& g,float dt){
        wind(g);
        sources(dt,double(g.steps)*dt);
        transport(dt);
    }
    void equilibrate(const Grid& g,float dt){
        wind(g);
        for(int j=95;j>=0;--j){
            sources(dt,(double(g.steps)-j)*dt);
            transport(dt);
        }
    }
    static uint32_t byte(float x){return uint32_t(clamp(x)*255.f+.5f);}
    static uint32_t surfaceWord(const State& a){
        return byte((a.temperature-195.f)*(1.f/80.f))|
            (byte(std::sqrt(a.snow/64.f))<<8)|
            (byte(std::sqrt(sq(a.deviator)+sq(a.shear))/128.f)<<16)|
            (byte(a.pressure/210.f)<<24);
    }
    static uint32_t skyWord(const State& a){
        return byte(std::sqrt(a.discharge/.000036f))|
            (byte(std::sqrt(a.drift/.072f))<<8)|
            (byte(std::sqrt(a.crystal/.024f))<<16)|
            (byte(a.aperture)<<24);
    }
    bool sane()const{
        for(auto& c:state){
            bool ok=std::isfinite(c.temperature+c.snow+c.drift+c.crystal+c.deviator+c.shear+c.pressure+c.aperture+c.discharge)
                 &&c.temperature>=194&&c.temperature<=274&&c.snow>=0&&c.snow<=300&&
                 c.drift>=0&&c.drift<=5&&c.crystal>=0&&c.crystal<=5&&
                 std::abs(c.deviator)<400&&std::abs(c.shear)<400&&
                 c.pressure>=0&&c.pressure<=230&&c.aperture>=0&&c.aperture<=1&&
                 c.discharge>=0&&c.discharge<.001f;
            if(!ok)return false;
        }
        return true;
    }
    void pack(vector<uint32_t>& image)const{
        assert(sane()&&image.size()>=size_t(atmosphere::frozen));
        auto* bed=image.data()+atmosphere::cryo.offset;
        auto* sky=bed+atmosphere::cryo.plane();
        #pragma omp parallel for schedule(static)
        for(int y=0;y<H;++y){
            int k=atmosphere::cryo.stride()*y;
            for(int x=0;x<W;++x){
                auto& w=state[cell(x,y)];
                bed[k+x]=surfaceWord(w);
                sky[k+x]=skyWord(w);
            }
            if(y==0||y==H-1){
                // Broadcast cap means for a well-defined value at
                // either pole, independent of the arbitrary longitude.
                auto unite=[&](uint32_t* row){
                    uint32_t mean=0;
                    for(int i=0;i<32;i+=8){
                        unsigned acc=0;
                        for(int x=0;x<W;++x)acc+=(row[k+x]>>i)&255;
                        mean|=((acc+W/2)/W)<<i;
                    }
                    std::fill(row+k,row+k+W,mean);
                };
                unite(bed);unite(sky);
            }
            bed[k+W]=bed[k];sky[k+W]=sky[k];
        }
    }
    // Keep an independent restart alongside the unchanged atmospheric
    // checkpoint. Verify time, dimensions and a checksum of the parent
    // state, rejecting a missing or stale companion on rolling upgrades.
    uint32_t fingerprint(const Grid& g)const{
        uint32_t key=fold(0,g.state.data(),g.state.size()*sizeof(Cell));
        return fold(key,g.layer.data(),g.layer.size()*sizeof(Boundary));
    }
    bool persist(const char* path,const Grid& g)const{
        std::string name=std::string(path)+".ice",temp=name+".part";
        auto* f=std::fopen(temp.c_str(),"wb");
        if(!f)return false;
        uint32_t header[]={signature,uint32_t(g.steps),fingerprint(g),W,H,sizeof(State)};
        auto n=count*sizeof(State);
        uint32_t sum=fold(fold(0,header,sizeof(header)),state.data(),n);
        bool ok=std::fwrite(header,sizeof(header),1,f)==1&&
                std::fwrite(state.data(),n,1,f)==1&&
                std::fwrite(&sum,sizeof(sum),1,f)==1;
        ok=std::fclose(f)==0&&ok;
        if(ok&&std::rename(temp.c_str(),name.c_str())==0)return true;
        std::remove(temp.c_str());
        return false;
    }
    bool recoverIce(const char* path,const Grid& g){
        auto* f=std::fopen((std::string(path)+".ice").c_str(),"rb");
        if(!f)return false;
        uint32_t header[6]{},sum=0;
        auto n=count*sizeof(State);
        bool ok=std::fread(header,sizeof(header),1,f)==1&&header[0]==signature&&
            header[1]==uint32_t(g.steps)&&header[2]==fingerprint(g)&&
            header[3]==W&&header[4]==H&&header[5]==sizeof(State)&&
            std::fread(next.data(),n,1,f)==1&&
            std::fread(&sum,sizeof(sum),1,f)==1&&sum==fold(fold(0,header,sizeof(header)),next.data(),n)&&
            std::fgetc(f)==EOF;
        std::fclose(f);
        if(ok){
            state.swap(next);
            if(sane())return true;
            state.swap(next);
        }
        return false;
    }
};
