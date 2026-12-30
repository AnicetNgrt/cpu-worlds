#pragma once
// Shared volcanic reservoirs and transported material above Vesper.
// Column masses use kg/m^2. The conduit and chamber refer to the
// unresolved active fraction of a cell. Air and deposited columns
// refer to its entire geometric area. Temperatures are kelvins.
struct Mantle {
    static constexpr int W=atmosphere::basaltFlow.w,H=atmosphere::basaltFlow.h,count=W*H;
    static constexpr float compliance=584.f; // kg/m^2 per MPa of excess pressure
    static constexpr uint32_t signature=0x31474d56u;
    struct State {
        float melt,volatileMass,foam,gate,temperature,skin,flux;
        float ash,sulfur,haze,deposit;
    };
    static_assert(sizeof(State)==44);
    struct Air {
        float east,north,moisture,warming,precipitation,cloud;
        Air blend(Air z,float t)const{
            return {lerp(east,z.east,t),lerp(north,z.north,t),
                    lerp(moisture,z.moisture,t),lerp(warming,z.warming,t),
                    lerp(precipitation,z.precipitation,t),lerp(cloud,z.cloud,t)};
        }
    };
    struct Surface {
        Vec normal;
        float sun,bed,heat,cover,water,drive,feed,conduit,roof,threshold,margin,areaRatio;
    };
    struct Flux {float west,east,south,north;};
    struct Latitude {double area;float eastFace,southFace,northFace;};
    Latitude grid[H];
    vector<Surface> surface;
    vector<State> state,next;
    vector<Air> forcing;
    vector<Flux> air;
#if defined(PERI_MAGMA_PROBE)
    struct Record {
        double liquid,volatileLoss,transferred,input,outflow,buried,pre,wall,energy,meltIn,meltOut;
        float limit;
    };
    vector<Record> book=vector<Record>(count);
#endif
    static int cell(int x,int y){return x+y*W;}
    static int west(int x){return x?x-1:W-1;}
    static int east(int x){return x==W-1?0:x+1;}
    explicit Mantle(const Grid& g):surface(count),state(count),next(count),forcing(count),air(count){
        assert(g.id==3);
        constexpr double pi=3.141592653589793,dl=2.*pi/W,dphi=pi/H;
        const double radius=1.e6*world[3].radius;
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
                s.sun=max(0.f,dot(s.normal,sun));
                peri::geo::Frame land;
                land.init(3,u*cl*world[3].radius,std::sin(phi)*world[3].radius,v*cl*world[3].radius);
                s.bed=land.level;
            }
        }
        #pragma omp parallel for schedule(static)
        for(int y=0;y<H;++y){
            for(int x=0;x<W;++x){
                int j=cell(x,y);
                auto& s=surface[j];
                auto z=[&](int i,int k){return surface[cell(i,k)].bed;};
                float dx=float(grid[y].area/grid[y].eastFace);
                float wx=(z(east(x),y)-z(west(x),y))*(.5f/dx);
                float wy=(z(x,min(H-1,y+1))-z(x,max(0,y-1)))*(.5f/grid[y].eastFace);
                float rift=clamp(140.f*std::sqrt(wx*wx+wy*wy));
                float a=noise(s.normal,16.91f,5443);
                float b=noise(s.normal,37.18f,2707);
                float c=noise(s.normal,72.19f,1933);
                float fract=clamp(.441f+.397f*b+.361f*a+.19f*rift-.000153f*(s.bed-7700.f));
                s.heat=1428.f+79.f*fract+41.f*a;
                s.cover=1.e-6f*(.14f+5.73f*sq(fract)*fract);
                s.water=.0121f+.0061f*fract+.0031f*b;
                s.drive=5.41f+1.83f*fract+.41f*b;
                s.feed=1.f/(3697.f-1542.f*fract+624.f*c);
                s.conduit=1.f/(431.f+136.f*b+174.f*c);
                s.roof=17.1f+7.13f*a-3.1f*fract;
                s.threshold=.791f*s.drive+.61f+.46f*c;
                s.margin=2.33f+.417f*rift;
                s.areaRatio=.077f+.062f*fract;
                float initial=.5f+.5f*hash(x,y,0,11745);
                float stored=compliance*s.drive*(.42f+.48f*initial);
                state[j]={stored,.004f*stored,2.f+4.f*initial,0.f,s.heat-47.f,663.f+430.f*initial,0,0,0,0,0};
            }
        }
    }
    void wind(const Grid& g){
        vector<Air> layer(g.s.plane());
        #pragma omp parallel for schedule(static)
        for(int y=0;y<g.s.h;++y){
            for(int x=0;x<g.s.w;++x){
                int j=g.cell(x,y);
                int z=std::clamp(int(std::ceil((g.grid[j].height-g.s.z0)/g.dz)),0,g.s.d-5);
                auto a=g.state[g.cell(x,y,z)],b=g.state[g.cell(x,y,z+2)],c=g.state[g.cell(x,y,z+4)];
                auto mean=[](float x,float y,float z){return .21f*x+.48f*y+.31f*z;};
                auto skin=g.layer[j];
                layer[j]={mean(a.u,b.u,c.u),mean(a.v,b.v,c.v),mean(a.q,b.q,c.q),
                           a.t+skin.energy,skin.rain,mean(a.c,b.c,c.c)};
            }
            layer[g.cell(g.s.w,y)]=layer[g.cell(0,y)];
        }
        #pragma omp parallel for schedule(static)
        for(int y=0;y<H;++y){
            float v=(y+.5f)*(g.s.h-1)/H;
            int k=int(v);
            for(int x=0;x<W;++x){
                float u=float(x*g.s.w)/W;
                int j=int(u);
                auto row=[&](int i){return layer[g.cell(j,i)].blend(layer[g.cell(j+1,i)],u-j);};
                forcing[cell(x,y)]=row(k).blend(row(k+1),v-k);
            }
        }
    }
    static float pressure(const State& w,const Surface& s){
        return w.melt/compliance+w.foam*(.0004615f*w.temperature/s.roof);
    }
    void sources(float dt,double at){
        const insolation::Drive lamp(3,at);
        if(lamp.active){
            #pragma omp parallel for schedule(static)
            for(int j=0;j<count;j++)surface[j].sun=lamp.power(surface[j].normal);
        }
        #pragma omp parallel for schedule(static)
        for(int j=0;j<count;++j){
            auto& w=state[j];
            const auto& s=surface[j];
            const auto& f=forcing[j];
            // Storage pressure and ideal gas buoyancy at a gas-rich roof.
            // A cooling plug resists flow. An already open conduit needs
            // less pressure to remain open than a rigid plug to yield.
            float plug=sat((1124.f-w.skin)/562.f);
            float target=sat((pressure(w,s)+s.margin*w.gate-s.threshold-.23f*plug)/.59f);
            float response=-std::expm1(-dt/(target>w.gate?86.f:239.f));
            w.gate+=response*(target-w.gate);
            // Cubic slot mobility with a relative Arrhenius viscosity.
            // Solve recharge and discharge for a constant aperture over
            // this interval. Track the integrated inflow and outflow.
            float mobility=std::exp(14836.f*(1.f/1443.f-1.f/w.temperature));
            float drain=s.conduit*mobility*(.00131f+sq(w.gate)*w.gate);
            float rate=s.feed+drain;
            float equilibrium=compliance*s.drive*s.feed/rate;
            float change=(equilibrium-w.melt)*(-std::expm1(-dt*rate));
            float integral=equilibrium*dt-change/rate;
            float erupted=max(0.f,drain*integral);
            float incoming=max(0.f,erupted+change);
            // Perfect mixing in an active chamber with a stagnant hot
            // wall buffer. Track sensible heat of incoming and outgoing
            // melt, followed by conductive exchange with the substrate.
            float mass=w.melt+incoming;
            float temp=(w.temperature*(w.melt+740.f)+s.heat*incoming)/(mass+740.f);
            float loss=(temp-1194.f)*(-std::expm1(-dt/46200.f));
            w.temperature=temp-loss;
            w.melt+=change;
            w.flux=erupted/dt;
            // Partition volatile mass between dissolved material and a
            // compliant foam pocket. Hot melt also releases its remaining
            // dissolved load after discharge into the lower atmosphere.
            float dissolved=w.volatileMass+s.water*incoming;
            float emitted=dissolved*(erupted/mass);
            dissolved-=emitted;
            float solubility=.00174f*std::sqrt(w.melt/compliance);
            float excess=max(0.f,dissolved-w.melt*solubility);
            float nucleation=excess*(-std::expm1(-dt/193.f));
            w.volatileMass=dissolved-nucleation;
            w.foam+=nucleation;
            float gas=w.foam*(-std::expm1(-dt*(.00031f+.00463f*sq(w.gate))));
            w.foam-=gas;
            // Backward Euler with a monotone radiative loss and the
            // arriving melt flux. A common energy balance determines the
            // temperature of the exposed rock and the outgoing infrared.
            float speed=std::sqrt(sq(f.east)+sq(f.north));
            float airT=clamp(417.f+74.f*s.sun+3.1f*f.warming,296.f,620.f);
            float conv=8.2f+.53f*speed,flow=1160.f*w.flux*s.areaRatio;
            float ir=.944f*5.6703744e-8f;
            float sky=ir*sq(sq(airT))+s.sun*720.f*std::exp(-1.73f*f.cloud);
            float capacity=139.f*1160.f/dt;
            float load=capacity*w.skin+flow*temp+sky+conv*airT;
            float linear=capacity+flow+conv;
            float t=w.skin;
            for(int k=0;k<3;++k){
                float rad=ir*t*t*t;
                t-=(t*(linear+rad)-load)/(linear+4.f*rad);
            }
            w.skin=t;
            // Two suspended components. Ash is lofted immediately. The
            // volatile tracer reacts to form a longer-lived haze. Carry
            // both chemical forms as equivalent precursor mass.
            float fragmentation=.0041f+.0391f*sq(w.gate)+.0074f*clamp(gas*.12f);
            float eruptedAsh=s.cover*erupted*fragmentation;
            float precursor=s.cover*(gas+emitted)*.0321f;
            w.ash+=eruptedAsh;
            w.sulfur+=precursor;
            float wet=clamp(f.moisture+.42f*f.cloud);
            float converted=w.sulfur*(-std::expm1(-dt*(.0000042f+.000015f*s.sun+.000017f*wet)));
            w.sulfur-=converted;
            w.haze+=converted;
            float settling=w.ash*(-std::expm1(-dt*(.000106f+.000294f*clamp(f.precipitation))));
            float removal=w.haze*(-std::expm1(-dt*(.0000039f+.0000061f*wet+.000071f*clamp(f.precipitation))));
            w.ash-=settling;w.haze-=removal;
            w.deposit+=settling;
            float burial=w.deposit*(-std::expm1(-dt*(.0000037f+.0000081f*clamp(flow/190.f))));
            w.deposit-=burial;
#if defined(PERI_MAGMA_PROBE)
            auto& r=book[j];
            r.liquid=change;
            r.volatileLoss=gas+emitted;
            r.transferred=s.water*incoming;
            r.input=eruptedAsh+precursor;
            r.outflow=removal;
            r.buried=burial;
            r.pre=double(w.ash)+w.sulfur+w.haze+w.deposit;
            r.wall=std::abs(t*(linear+ir*t*t*t)-load)/load;
            r.energy=s.heat*incoming-temp*erupted-loss*(w.melt+740.f);
            r.meltIn=incoming;r.meltOut=erupted;
#endif
        }
    }
    // The ash and both sulfur tracers use the same donor volumes.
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
#if defined(PERI_MAGMA_PROBE)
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
                a.ash=advect(&State::ash);
                a.sulfur=advect(&State::sulfur);
                a.haze=advect(&State::haze);
            }
        }
        next.swap(state);
    }
    void step(const Grid& g,float dt){
        wind(g);
        sources(dt,double(g.steps)-.5);
        transport(dt);
    }
    void equilibrate(const Grid& g,float dt){
        wind(g);
        // Spin up from the currently available weather column. No
        // changes to the parent state or its integration clock.
        for(int n=0;n<163;n++){sources(dt,double(g.steps)-162.5+n);transport(dt);}
    }
    static uint32_t byte(float x){return uint32_t(clamp(x)*255.f+.5f);}
    static uint32_t surfaceWord(const State& a,const Surface& s){
        return byte(pressure(a,s)/11.f)|
            (byte(a.gate)<<8)|
            (byte(std::sqrt(a.flux/18.f))<<16)|
            (byte((a.temperature-1220.f)/360.f)<<24);
    }
    // A dilute background precedes a long tail of concentrated
    // columns near convergence zones. Compress before quantizing.
    // The receiver inverts this curve before space-time filtering.
    static uint32_t skyWord(const State& a){
        return byte((a.skin-275.f)/1260.f)|
            (byte(std::sqrt(a.ash/.004f))<<8)|
            (byte(std::sqrt(a.haze/(a.haze+.000287f)))<<16)|
            (byte(std::sqrt(a.deposit/.164f))<<24);
    }
    bool sane()const{
        for(auto& c:state){
            bool ok=std::isfinite(c.melt+c.volatileMass+c.foam+c.gate+c.temperature+c.skin+
                                c.flux+c.ash+c.sulfur+c.haze+c.deposit)&&
                 c.melt>=1.f&&c.melt<=6554.f&&c.volatileMass>=0&&c.volatileMass<=201.f&&
                 c.foam>=0&&c.foam<=241.f&&c.gate>=0&&c.gate<=1&&
                 c.temperature>=1191.f&&c.temperature<=1661.f&&
                 c.skin>=274.f&&c.skin<=1698.f&&c.flux>=0&&c.flux<=128.f&&
                 c.ash>=0&&c.sulfur>=0&&c.haze>=0&&c.deposit>=0&&
                 c.ash<.51f&&c.sulfur<.27f&&c.haze<.27f&&c.deposit<4.2f;
            if(!ok)return false;
        }
        return true;
    }
    void pack(vector<uint32_t>& image)const{
        assert(sane()&&image.size()>=size_t(atmosphere::molten));
        auto* bed=image.data()+atmosphere::basaltFlow.offset;
        auto* sky=bed+atmosphere::basaltFlow.plane();
        #pragma omp parallel for schedule(static)
        for(int y=0;y<H;++y){
            int k=atmosphere::basaltFlow.stride()*y;
            for(int x=0;x<W;++x){
                auto& w=state[cell(x,y)];
                bed[k+x]=surfaceWord(w,surface[cell(x,y)]);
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
        std::string name=std::string(path)+".magma",temp=name+".part";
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
    bool recoverMagma(const char* path,const Grid& g){
        auto* f=std::fopen((std::string(path)+".magma").c_str(),"rb");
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
