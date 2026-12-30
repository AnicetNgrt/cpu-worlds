#pragma once
// Glacia's reduced magnetotail model. Three conducting annuli near
// each magnetic pole. Distances are km, energy in an equivalent column
// is J/m^2, precipitation mW/m^2 and electron energy in keV.
struct Electrojet {
    static constexpr int W=2048,H=6,count=W*H;
    static constexpr uint32_t signature=0x3152414du;
    static constexpr float spacing=13.510f;
    struct State {
        float reservoir,gate,x,v,drift,hardness,flux,pedersen;
        float green,red,violet,width;
    };
    static_assert(sizeof(State)==48);
    struct Site {
        float dawn,noon,night,conjugate;
        Vec bend,shear;
        float barrier;
    };
    std::vector<State> state,next;
    std::vector<Site> sites;
    Electrojet():state(count),next(count),sites(count){
        for(int j=0;j<H;++j)for(int i=0;i<W;++i){
            float phi=i*(2.f*pi/W);
            float offset=float(j%3-1);
            auto& site=sites[i+j*W];
            site.dawn=std::sin(phi);
            site.noon=std::cos(phi);
            site.night=.5f-.5f*site.noon;
            site.conjugate=j>=3?-1:1;
            // Each pair of conjugate rings has the same driver.
            auto c=[&](float a,float b){return std::cos(phi*a+offset*b);};
            auto s=[&](float a,float b){return std::sin(phi*a+offset*b);};
            site.bend={s(3,.271f),s(13,1.121f),s(49,1.493f)};
            site.shear={c(3,.271f),c(13,1.121f),c(49,1.493f)};
            // Small longitudinal differences in field-aligned current
            // capacity seed separate onset times in adjacent columns.
            auto heterogeneity=[&](int k){
                unsigned x=unsigned((i+k+W)&(W-1));
                return float(random(x+uint32_t(j%3)*W+0x8317718u)>>8)*(2.f/16777216.f)-1.f;
            };
            site.barrier=.47f*heterogeneity(0)+.214f*(heterogeneity(-1)+heterogeneity(1))+
                         .079f*(heterogeneity(-3)+heterogeneity(3))+.11f*heterogeneity(-6);
            auto& v=state[i+j*W];
            v.reservoir=.82f+1.18f*site.night;
            v.hardness=4;v.pedersen=7.f;
            v.x=offset*108.f+site.noon*53.f+site.dawn*21.f;
            v.width=8.f;
        }
    }
    static uint32_t random(uint32_t x){
        x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;
        return x^(x>>16);
    }
    static float irregular(double t,uint32_t k){
        double i=std::floor(t);
        auto pick=[&](int delta){return float(random(uint32_t(int64_t(i)+delta)^k)>>8)*(1.f/16777216.f);};
        return lerp(pick(0),pick(1),sat(float(t-i)));
    }
    // A deterministic, coloured external forcing from the star.
    // Energy stored upstream of the arcs is released at a rate set
    // by the conducting load and the reconnection state.
    struct SolarWind {
        float power,by,pulse;
        Vec p,q;
        explicit SolarWind(double t){
            float a=irregular(t/1620.,0xace58b17u);
            float b=irregular(t/522.,0x1749afdbu);
            by=2*irregular(t/1173.,0x346cc72du)-1;
            power=.18f+2.214f*sq(a)+.97f*sq(b);
            pulse=.18f+.91f*irregular(t/334.,0xc1674ab1u);
            p={float(std::cos(t*.000368)),float(std::cos(t*.001411)),float(std::cos(t*.003654))};
            q={float(std::sin(t*.000368)),float(std::sin(t*.001411)),float(std::sin(t*.003654))};
        }
    };
    struct Drive {
        float input,loss,target,voltage,disturb;
    };
    std::vector<Drive> forcing=std::vector<Drive>(count);
    void prepare(int step,float dt){
        SolarWind wind(double(step)*dt);
        for(int j=0;j<H;++j){
            float arc=j%3-1;
            for(int i=j*W;i<(j+1)*W;++i){
                auto& s=sites[i];
                auto& w=forcing[i];
                float a=s.bend.x*wind.p.x+s.shear.x*wind.q.x;
                float b=s.bend.y*wind.p.y-s.shear.y*wind.q.y;
                float c=s.bend.z*wind.p.z+s.shear.z*wind.q.z;
                float midnight=s.night;
                float oval=.36f+.577f*midnight+.17f*sq(1-sq(s.noon));
                float tilt=s.conjugate*s.dawn*wind.by;
                float wave=.683f+.239f*a+.168f*b+.103f*c;
                float cavity=sat(.49f+.641f*a-.221f*b+.123f*c+.336f*tilt);
                float pressure=.357f+wind.power*(.531f+wave);
                w.input=.00313f*pressure*oval*(.78f+.422f*cavity-.133f*sq(arc));
                w.loss=(.105f+.57f*wind.pulse+.79f*cavity)*(.61f+.56f*midnight);
                w.target=arc*98.f+50.f*s.noon+24.f*s.dawn+41.f*tilt+
                         24.f*(wind.power-1.f)+73.f*a+47.f*b+28.f*c;
                // Potential imposed along each convection cell before
                // loading by the Pedersen conductance of this column.
                w.voltage=.691f*(s.dawn+.268f*arc+.228f*tilt-.189f*b)*(.42f+wind.power);
                w.disturb=cavity+.22f*wave+.15f*midnight;
            }
        }
    }
#ifdef PERI_OVAL_PROBE
    double source=0,removed=0;
#endif
    void advance(int step,float dt){
        prepare(step,dt);
        // advective Courant <= .36. The separate meridional
        // displacement follows a damped, driven tension wave.
        constexpr int subdivisions=8;
        float h=dt/subdivisions;
        float g=1.f-std::exp(-h/.74f),r=1.f-std::exp(-h/110.f);
#ifdef PERI_OVAL_PROBE
        source=removed=0;
        double input=0,drain=0;
#endif
        for(int it=0;it<subdivisions;++it){
#ifdef PERI_OVAL_PROBE
            #pragma omp parallel for schedule(static) reduction(+:input,drain)
#else
            #pragma omp parallel for schedule(static)
#endif
            for(int j=0;j<H;++j){
                int base=W*j,band=j%3;
                for(int x=0;x<W;++x){
                    int i=base+x;
                    auto& q=state[i];
                    auto& s=next[i];
                    auto& w=forcing[i];
                    auto& a=state[base+((x+W-1)&(W-1))];
                    auto& b=state[base+((x+1)&(W-1))];
                    auto crossing=[](const State& low,const State& high){
                        float speed=.5f*(low.drift+high.drift);
                        return speed*(speed>0?low.reservoir:high.reservoir);
                    };
                    float u=q.reservoir+h*((crossing(a,q)-crossing(q,b))/spacing+w.input);
                    float local=sites[i].barrier;
                    float surge=std::max(0.f,q.pedersen-.5f*(a.pedersen+b.pedersen));
                    float trigger=sat((u-1.46f-0.098f*q.pedersen+0.495f*local+0.91f*q.gate+.018f*surge)*.937f);
                    float gate=lerp(q.gate,trigger,h*(trigger>q.gate?.0159f:.0034f));
                    float release=.000297f+.0163f*sq(gate)*w.loss*(1+0.55f*local);
                    float loss=u*(h*release)/(1+h*release);
                    s.reservoir=u-loss;
                    s.gate=gate;
#ifdef PERI_OVAL_PROBE
                    input+=w.input*h;drain+=loss;
#endif
                    s.flux=loss*(1000.f/h);
                    s.hardness=1.124f+.472f*float(band)+.61f*local+.794f*w.disturb+
                               (5.722f+.352f*float(band))*gate+2.428f*(u/(u+5.f));
                    // Robinson et al. (1987) Pedersen conductance.
                    // Extrapolation to a fictional atmosphere and bands.
                    float k=s.hardness;
                    float conductance=40.f*k/(16.f+sq(k))*std::sqrt(s.flux);
                    s.pedersen=lerp(q.pedersen,conductance,h*.0235f);
                    float slip=w.voltage/(1.f+s.pedersen*.233f);
                    s.drift=lerp(q.drift,clamp(slip,-1.15f,1.15f),h*.0157f);
                    // Collisional excitation with analytic relaxation.
                    // Ionized nitrogen is prompt at this integration rate.
                    float green=s.flux*(.63f+.31f*k/(k+3));
                    float red=s.flux*(.14f+1.174f/(1+.0924f*sq(k)));
                    s.green=lerp(q.green,green,g);s.red=lerp(q.red,red,r);
                    s.violet=s.flux*(.147f+.683f*k/(k+6));
                    float target=w.target+54.f*(gate-.187f)+16.f*local;
                    float lap=(a.x+b.x-2.f*q.x)/sq(spacing);
                    float damping=.00643f+.000093f*s.pedersen;
                    float push=sq(.352f)*lap+(target-q.x)*.00001378f;
                    s.v=(q.v+h*push)/(1+h*damping);
                    s.x=q.x+h*s.v;
                    // Current sheets narrow during an unloading event.
                    s.width=(3.224f+7.13f/(1+.217f*s.flux)+1.303f*sq(float(band-1)))*
                            (.851f+.253f*w.disturb);
                }
            }
            state.swap(next);
        }
#ifdef PERI_OVAL_PROBE
        source=input;removed=drain;
#endif
    }
    void step(const Grid& g,float dt){advance(int(g.steps),dt);}
    void equilibrate(const Grid& g,float dt){
        for(int n=-127;n<=0;++n)advance(int(g.steps)+n,dt);
    }
    static uint32_t word(float x,int peak=255){return uint32_t(clamp(x)*peak+.5f);}
    static uint32_t shape(const State& q){
        return word(.5f+q.x/1024.f,65535)|(word(q.width/24.f)<<16)|(word(.5f+q.v/1.2f)<<24);
    }
    static uint32_t emission(const State& q){
        return word(std::sqrt(q.green/64.f))|(word(std::sqrt(q.red/64.f))<<8)|
               (word(std::sqrt(q.violet/48.f))<<16)|(word(q.hardness/16.f)<<24);
    }
    static uint32_t properties(const State& q){
        return word(std::sqrt(q.flux/96.f))|(word(q.pedersen/64.f)<<8)|
               (word(.5f+q.drift/2.5f)<<16)|(word(q.gate)<<24);
    }
    void pack(vector<uint32_t>& image)const{
        assert(sane()&&image.size()>=size_t(atmosphere::boreal));
        auto* boundary=image.data()+atmosphere::oval.offset;
        auto* bands=boundary+atmosphere::oval.plane();
        auto* electron=bands+atmosphere::oval.plane();
        for(int j=0;j<H;j++){
            auto k=j*atmosphere::oval.stride();
            for(int i=0;i<W;++i){
                auto& q=state[j*W+i];
                boundary[k+i]=shape(q);
                bands[k+i]=emission(q);
                electron[k+i]=properties(q);
            }
            boundary[k+W]=boundary[k];
            bands[k+W]=bands[k];
            electron[k+W]=electron[k];
        }
    }
    bool sane()const{
        for(auto& q:state){
            bool valid=std::isfinite(q.reservoir+q.gate+q.x+q.v+q.drift+q.hardness+q.flux+q.pedersen+
                       q.green+q.red+q.violet+q.width)&&q.reservoir>=0&&q.reservoir<160&&q.gate>=0&&q.gate<=1&&
                       std::abs(q.x)<580&&std::abs(q.v)<.99f&&std::abs(q.drift)<=1.16f&&q.hardness>0&&q.hardness<17&&
                       q.flux>=0&&q.flux<256&&q.pedersen>=0&&q.pedersen<121&&q.green>=0&&q.red>=0&&q.violet>=0&&
                       q.green<256&&q.red<256&&q.violet<256&&q.width>0&&q.width<25;
            if(!valid)return false;
        }
        return true;
    }
    // Keep an independent restart alongside the unchanged atmospheric
    // checkpoint. Verify time, dimensions and a checksum of the parent
    // state, rejecting a missing or stale companion on rolling upgrades.
    uint32_t fingerprint(const Grid& g)const{
        uint32_t key=fold(0,g.state.data(),g.state.size()*sizeof(Cell));
        return fold(key,g.layer.data(),g.layer.size()*sizeof(Boundary));
    }
    bool persist(const char* path,const Grid& g)const{
        std::string name=std::string(path)+".oval",temp=name+".part";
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
    bool recoverOval(const char* path,const Grid& g){
        auto* f=std::fopen((std::string(path)+".oval").c_str(),"rb");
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
