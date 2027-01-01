#pragma once
#include "air-stream.hpp"
// Sixteen mixed-phase control volumes above each Pelagos air column.
// Prognostic masses are grams per square metre. Horizontal and vertical
// finite-volume fluxes, fallout, evaporation and source terms are accounted
// separately. Condensation feeds suspended water or ice, never directly
// a screen-space rain intensity.
namespace storm {
struct Water {
    float cloud,ice,rain,snow;
    Water operator+(Water b)const{return {cloud+b.cloud,ice+b.ice,rain+b.rain,snow+b.snow};}
    Water operator-(Water b)const{return {cloud-b.cloud,ice-b.ice,rain-b.rain,snow-b.snow};}
    Water operator*(float s)const{return {cloud*s,ice*s,rain*s,snow*s};}
    Water operator*(Water b)const{return {cloud*b.cloud,ice*b.ice,rain*b.rain,snow*b.snow};}
    Water limit(float lo,float hi)const{return {bound(cloud,lo,hi),bound(ice,lo,hi),bound(rain,lo,hi),bound(snow,lo,hi)};}
    float sum()const{return (cloud+ice)+(rain+snow);}
    bool valid(float most)const{return cloud>=0&&ice>=0&&rain>=0&&snow>=0&&sum()<=most;}
};
static_assert(sizeof(Water)==16);
class Hydro {
    static constexpr int K=16;
    static constexpr float edge[K+1]={0,280,640,1030,1480,2020,2630,3350,4170,5140,6210,
                7480,8880,10500,12400,14600,17200};
    static constexpr int steps=4,falls=4;
    static constexpr float dt=float(synoptic::step)/steps,ds=dt/falls;
    struct Stack {Water drop[K];};
    struct Reservoir {
        float cold,thrust,intercept,age;
        float rain,snow;
    };
    struct Mass {double input,loss,ground;};
    struct Shape {float dz,inv,mid,weight,density,adjust;};
    struct Parcel {
        float target,ice,dry,speed;
    };
    struct Control {
        float lo[4],hi[4];
        Parcel parcel[K];
        float supply;
    };
    std::array<Shape,K> layer{};
    vector<Stack> cloud,advected;
    vector<Control> control;
    vector<Reservoir> state,stage;
    vector<Mass> mass;
    vector<int> bottom;
    vector<Water> wire;
    // Scratch diagnostics only. A restart derives the same moisture
    // gradients from S3 wind and the transported S4 condensate.
    vector<float> core,environment,buffer;
    float compensation=0;
    Air wind;
    const bool diagnostic;
    double initial=0;
    void organize(){
        // A humid, recently raining column suppresses entrainment
        // losses from neighbouring updrafts. Measure the upper cloud
        // and the vapour separately so a dry anvil alone cannot keep
        // manufacturing deep convection. The time memory is entirely
        // in the advected cloud and actual precipitation reservoirs.
        #pragma omp parallel for schedule(static)
        for(int i=0;i<count;i++){
            const auto& a=wind.state(i);
            float path=0;
            for(int k=7;k<K;k++){
                auto q=cloud[i].drop[k];
                path+=q.cloud+q.ice;
            }
            float wet=ramp((wind.vapor(a.low,false)-.54f)*2.65f);
            float upper=ramp((wind.vapor(a.high,true)-.52f)*2.17f);
            float lift=ramp((a.low.w+.25f*a.high.w+.19f*a.low.c+.06f)*2.31f);
            float shield=path/(126.f+path);
            float rain=state[i].intercept/(14.f+state[i].intercept);
            core[i]=wet*(.34f*upper+.29f*lift+.23f*shield+.14f*rain);
        }
        // Circulation responds to both a single cell and the larger
        // humid envelope. A sparse diffusion stencil reaches the
        // synoptic scale without spreading the water itself. Map each
        // out-of-face sample to the adjacent cube face, even at a pole.
        auto spread=[&](const vector<float>& src,vector<float>& dst,int d){
            #pragma omp parallel for schedule(static)
            for(int row=0;row<6*N;row++){
                int f=row/N,y=row%N;
                for(int x=0;x<N;x++){
                    int i=row*N+x;
                    float adjacent=src[x<d?Mesh::index(f,x-d,y):i-d]
                                  +src[x+d>=N?Mesh::index(f,x+d,y):i+d]
                                  +src[y<d?Mesh::index(f,x,y-d):i-N*d]
                                  +src[y+d>=N?Mesh::index(f,x,y+d):i+N*d];
                    dst[i]=.32f*src[i]+.17f*adjacent;
                }
            }
        };
        spread(core,buffer,1);
        spread(buffer,core,1);
        spread(core,buffer,2);
        spread(buffer,environment,4);
        spread(environment,buffer,8);
        spread(buffer,environment,1);
    }
    void forcing(int i,const Column& a){
        auto& g=wind.site(i);
        auto& column=control[i];
        auto& face=wind.grid().cell[i];
        const float moisture=bound(wind.vapor(a.low,false),.05f,1.34f);
        const float moistureHigh=bound(wind.vapor(a.high,true),.06f,1.48f);
        const float ground=max(0.f,g.bed-7790.f);
        // A reduced entraining plume above the lifting condensation
        // level. The source is S3's resolved moisture and ascent. The
        // convective fraction additionally depends on cold-pool lifting,
        // inhibition, loading and the surrounding moist environment.
        const float lcl=ground+114.f+2380.f*max(0.f,1.f-moisture);
        const float stability=bound(a.low.t-a.high.t-27.8f,-5.f,5.f);
        const float upper=ramp((moistureHigh-.58f)*2.47f);
        const float moist=ramp((moisture-.59f)*2.91f);
        const float organized=ramp((environment[i]-.11f)*2.47f);
        const float cold=state[i].cold;
        const float lift=a.low.w+.21f*a.high.w+.22f*a.low.c+.039f*stability;
        const float impulse=lift+.135f*organized+.41f*state[i].thrust-.13f*cold;
        const float cin=.21f+.44f*max(0.f,.91f-moisture);
        // A pressure minimum alone is insufficient. Supply the active
        // core only where rising moist air coincides with the deficit.
        const float cyclone=ramp((.977f-a.low.m)*8.71f)*ramp((a.low.w+.115f)*2.53f)*moist;
        const float conv=bound(ramp((impulse-cin)*2.33f)*moist*(.31f+.69f*organized)
                               +.37f*cyclone);
        const float lid=max(lcl+2220.f,10620.f-4170.f*sq(wind.latitude(face.n))
                            +73.4f*a.low.t+2850.f*conv);
        const float ceiling=lid-(1050.f+430.f*conv);
        const float base=lcl+570.f+190.f*moist+250.f*conv;
        const float shear=bound((a.low.wind-a.high.wind).length()*.032f);
        const float depth=lid-lcl;
        const float middle=lcl+depth*(.377f+.083f*shear);
        const float cloudTop=a.high.c*(.926f+.24f*upper+.48f*organized)
                            +.153f*upper*ramp((a.high.w+.14f)*3.55f)*(.41f+.59f*shear);
        const float deck=a.low.c*(.54f+.189f*moist+.51f*organized);
        const float frontal=ramp((a.high.w+.064f)*3.4f)*upper;
        const float alto=(.186f*a.low.c+.316f*a.high.c)*frontal;
        const float energetic=conv*(.169f+.31f*a.low.c+.098f*organized);
        float energy=9.f+66.f*conv; // specific updraft kinetic energy in m^2/s^2
        float plume=energetic;
        for(int k=0;k<K;k++){
            const auto& z=layer[k];
            float mid=z.mid;
            float w=z.weight;
            float rel=mid-ground;
            float up=blend(a.low.w,a.high.w,w);
            float temp=a.low.t-(.00616f-.00168f*conv)*max(0.f,rel);
            float ice=ramp((-2.21f-temp)*.049f);
            float rho=blend(moisture,moistureHigh,w);
            float dry=max(0.f,1.f-rho);
            float floor=ramp((mid-lcl+280.f)/710.f);
            float top=ramp((lid+870.f-mid)*.00066f);
            float sheet=bell((mid-base)*(.00155f-.00019f*moist));
            float lifted=bell((mid-middle)*.00091f);
            float cirrus=bell((mid-ceiling)*(.00096f-.00018f*shear));
            float upslope=.27f*max(0.f,up-.08f-.28f*dry)*moist;
            float wp=(deck+upslope)*sheet+alto*lifted+cloudTop*cirrus;
            if(plume>0.f && edge[k+1]>lcl && top>0.f){
                // Integrate dK/dz = B - 2*epsilon*K. Dry air entrains
                // more strongly than a previously moistened layer.
                // Decelerating mass leaves the core as an elevated
                // deck. A new plume can only develop above its source
                // when the previous interval carried water that far.
                float dz=min(z.dz,edge[k+1]-lcl);
                float dilution=.000093f+.00036f*dry+.000091f*(1.f-organized);
                float cap=ramp(((mid-lcl)/depth-.58f)*2.57f);
                float buoyancy=.019f+.021f*conv+.0024f*stability-.055f*dry-.067f*cap;
                float next=max(0.f,(energy+buoyancy*dz)/(1.f+2.f*dilution*dz));
                float out=bound((energy-next)/(energy+1.f));
                const Water& last=cloud[i].drop[max(k-1,0)];
                float feed=(last.cloud+last.ice)*layer[max(k-1,0)].inv;
                float ready=max(ramp((lcl+1890.f-mid)*.00114f),ramp((feed-.006f)*19.f));
                float supply=plume*ready;
                wp+=supply*(.89f+2.55f*out);
                up+=floor*ready*conv*.31f*std::sqrt(2.f*next);
                plume*=(1.f-out)/(1.f+dz*dilution*dry);
                energy=next;
                if(energy<=0.f)plume=0.f;
            }
            float mass=bound(wp*floor*top,0.f,3.8f)*z.density*z.dz;
            column.parcel[k]={mass,ice,dry,up};
        }
        // A cloud profile gives a target concentration, not an
        // inexhaustible source. Estimate the vapour throughput in
        // g/(m^2 s) from each S3 mixing ratio in g/kg, air density
        // and effective lifting velocity in m/s. Apply the same
        // limit to all layers so a low deck cannot starve the anvil.
        // Budget the column from the water its winds actually bring in.
        // A persistent pressure minimum can organize ascent but does not
        // supply new water on its own. Flux uses g/kg times kg/m^2 of air.
        float imported=0;
        // Each transfer uses the same normal velocity and arc length
        // on the two sides. The interpolation is in physical height.
        float slope=.5f*dt*face.inv/wind.planetRadius();
        for(int e=0;e<4;e++){
            auto& rim=face.edge[e];
            auto& q=wind.state(rim.next);
            // Moist inflow below, divergent outflow above. Both sides
            // use opposite signed velocities and the same edge metric.
            // The return flow cancels the density-weighted mass flux
            // over the full column before orographic blocking.
            float inflow=bound(30.f*(core[rim.next]-core[i])
                         +84.f*(environment[rim.next]-environment[i]),-20.f,20.f);
            column.lo[e]=slope*rim.arc*(rim.out.dot(a.low.wind+q.low.wind)+inflow);
            column.hi[e]=slope*rim.arc*(rim.out.dot(a.high.wind+q.high.wind)-compensation*inflow);
            const float lo=column.lo[e],hi=column.hi[e];
            imported-=lo*(lo>0.f?a.low.q:q.low.q)*2260.f+
                      hi*(hi>0.f?a.high.q:q.high.q)*1880.f;
        }
        // Bulk exchange with the underlying water or soil. An ascending
        // cell can also condense part of the vapour already in its column.
        const float deficit=max(0.f,a.low.q*(1.f/moisture-1.f));
        const float transfer=.00126f*1.078f*(1.f+a.low.wind.length())*g.reservoir;
        const float surface=transfer*deficit;
        const float lifting=a.low.q*(.00085f+.014f*max(0.f,a.low.w)+.019f*sq(conv))+
                            a.high.q*(.0011f+.0075f*max(0.f,a.high.w));
        column.supply=dt*(surface+lifting)+.54f*max(0.f,imported);
    }
    void initialize(int i){
        const auto& g=wind.site(i);
        const auto& a=wind.state(i);
        float ground=max(0.f,g.bed-7790.f);
        int start=0;
        while(start<K-1&&edge[start+1]<=ground)start++;
        bottom[i]=start;
        forcing(i,a);
        float runoff=0,flakes=0;
        for(int k=K-1;k>=start;k--){
            auto& p=control[i].parcel[k];
            const auto& z=layer[k];
            float liquid=p.target*(1.f-p.ice),frozen=p.target*p.ice;
            runoff+=max(0.f,liquid-z.dz*.068f)*.000731f;
            flakes+=max(0.f,frozen-z.dz*.043f)*.000319f;
            float thaw=flakes*(1.f-p.ice)*.72f;
            runoff+=thaw;flakes-=thaw;
            runoff*=bound(1.f-z.dz*p.dry*.000144f,.26f,1.f);
            cloud[i].drop[k]={liquid,frozen,runoff*z.dz/6.1f,flakes*z.dz/1.26f};
        }
        state[i]={0,0,0,0,runoff,flakes};
    }
    void advection(int i){
        const auto& site=wind.grid().cell[i];
        const auto& profile=control[i];
        auto& src=cloud[i];
        auto& dst=advected[i];
        int start=bottom[i];
        for(int k=start;k<K;k++)dst.drop[k]=src.drop[k];
        float inflow=0,cooling=0,gradient=0;
        float cold=state[i].cold;
        float buoyancy=state[i].thrust;
        for(int e=0;e<4;e++){
            int next=site.edge[e].next;
            float delta=state[next].cold-cold;
            float gust=bound(-delta*6.37f,-11.f,11.f);
            float pulse=site.edge[e].arc*site.inv*dt/wind.planetRadius()*gust;
            float surface=profile.lo[e]+pulse;
            float aloft=profile.hi[e];
            int first=max(start,bottom[next]);
            for(int k=first;k<K;k++){
                float flux=blend(surface,aloft,layer[k].weight);
                Water parcel=flux>0.f?src.drop[k]:cloud[next].drop[k];
                dst.drop[k]=dst.drop[k]-parcel*flux;
            }
            inflow-=pulse;
            gradient+=std::abs(delta);
            cooling+=max(0.f,-surface)*delta;
        }
        // The evaporative cold pool spreads outwards. A positive
        // convergence at its boundary can lift moist air into a new cell.
        auto& result=stage[i];
        result.cold=max(0.f,cold+cooling-dt*cold/5360.f);
        float halo=bound(.048f*gradient+inflow*178.f,-.97f,1.76f);
        result.thrust=blend(buoyancy,halo-.091f*cold,dt/594.f);
        result.intercept=state[i].intercept;
        result.age=state[i].age+dt;
        result.rain=state[i].rain;
        result.snow=state[i].snow;
    }
    inline void physics(int i){
        auto& forcing=control[i];
        int first=bottom[i];
        auto& air=stage[i];
        float precip=0,flakes=0,cooling=0;
        double input=0,loss=0,ground=0;
        float buoyancy=air.thrust;
        Water sinking[K],rising[K];
        Stack& state=advected[i];
        const auto& mean=wind.state(i);
        // Re-evaluate the deficit after advection and fallout. Share
        // the available mass across all positive source terms. Vapour
        // losses remain an independently measured sink.
        float target[K],need=0;
        for(int k=first;k<K;k++){
            float eddy=buoyancy*(1.f-layer[k].weight);
            target[k]=forcing.parcel[k].target*bound(1.f+.42f*eddy,.44f,2.1f);
            const Water& q=state.drop[k];
            need+=max(0.f,target[k]-(q.cloud+q.ice));
        }
        float fraction=min(dt/661.f,forcing.supply/max(.001f,need));
        for(int k=first;k<K;k++){
            Water& q=state.drop[k];
            const auto& p=forcing.parcel[k];
            const auto& z=layer[k];
            float eddy=buoyancy*(1.f-z.weight);
            float speed=bound(p.speed+eddy,-2.14f,8.31f);
            // Adjust the suspended reservoir towards the resolved vapour
            // and updraft forcing. Conversions below remain closed.
            float suspended=q.cloud+q.ice;
            // Thin, humid ice detrains into a longer-lived wind-borne
            // anvil. Dry entrained air still removes it by sublimation.
            float lifetime=1089.f+3630.f*p.ice*bound(1.f-2.67f*p.dry);
            float source=(target[k]-suspended)*(target[k]>suspended?fraction:dt/lifetime);
            if(source<0.f){
                float scale=1.f+source/max(1.e-10f,suspended);
                q.cloud*=scale;q.ice*=scale;loss-=source;
            }else{
                float frozen=p.ice*source;
                q.ice+=frozen;q.cloud+=source-frozen;input+=source;
            }
            float glaciation=(p.ice*(q.cloud+q.ice)-q.ice)*(dt/425.f);
            q.ice+=glaciation;q.cloud-=glaciation;
            // Warm autoconversion, ice aggregation and collection by
            // falling liquid. All four species carry areal mass.
            float rainWater=q.rain*z.inv,snowWater=q.snow*z.inv;
            float drops=min(.8f*q.cloud,dt*(.00111f*max(0.f,q.cloud-.082f*z.dz)+
                                      .0022f*min(1.43f,rainWater)*q.cloud));
            float ice=min(.8f*q.ice,dt*(.000481f*max(0.f,q.ice-.038f*z.dz)+
                                      .00114f*min(1.01f,snowWater)*q.ice));
            q.cloud-=drops;q.ice-=ice;q.rain+=drops;q.snow+=ice;
            float freeze=(p.ice*(q.rain+q.snow)-q.snow)*(dt/(p.ice>.5f?522.f:253.f));
            q.rain-=freeze;q.snow+=freeze;
            float humidity=bound(p.dry*dt*.00131f,0.f,.85f);
            float evaporated=q.rain*humidity;
            float sublimated=q.snow*(.416f*humidity);
            q.rain-=evaporated;q.snow-=sublimated;
            loss+=evaporated+sublimated;
            if(k<first+4)cooling+=evaporated+.82f*sublimated;
            float terminal=(4.07f+3.46f*rainWater/(.178f+rainWater))*z.adjust;
            // Drops and snow settle through the surrounding air. They
            // spend only a small fraction of their descent in a core.
            float ambient=bound(blend(mean.low.w,mean.high.w,z.weight)+eddy,-2.14f,4.31f);
            // Precipitation loads the updraft. Mixed, rimed aggregates
            // fall more quickly than isolated flakes. A fixed terminal
            // speed can otherwise trap an entire storm at one level.
            const float mass=rainWater+snowWater;
            const float loading=std::sqrt(2.f*9.80665f*min(480.f,z.dz)*.001f*mass/z.density);
            const float riming=bound((q.cloud*z.inv+rainWater)*p.ice*1.9f);
            const float snowSpeed=(.93f+1.23f*snowWater/(.16f+snowWater)+1.27f*riming)*z.adjust;
            float drift=blend(ambient,speed,.128f)-min(3.6f,.63f*loading);
            Water velocity{speed-.017f,speed-.291f,drift-terminal,drift-snowSpeed};
            Water travel=velocity*(ds*z.inv);
            sinking[k]=(travel*(-1.f)).limit(0.f,1.f);
            rising[k]=k+1<K?travel.limit(0.f,1.f):Water{};
        }
        // Upwind sedimentation with subcycling. The smallest 280 m
        // cell and fastest supported particle still have Courant < 1.
        for(int step=0;step<falls;step++){
            Water carry{};
            for(int k=first;k<K;k++){
                Water& q=state.drop[k];
                Water down=q*sinking[k];
                Water up=q*rising[k];
                q=q-down-up+carry;
                if(k>first)state.drop[k-1]=state.drop[k-1]+down;
                else{
                    ground+=down.sum();
                    precip+=down.cloud+down.rain;
                    flakes+=down.ice+down.snow;
                }
                carry=up;
            }
        }
        air.cold=bound(air.cold+cooling*.00247f,0.f,10.8f);
        air.intercept=blend(air.intercept,precip+flakes,dt/1040.f);
        air.rain=blend(air.rain,precip/dt,dt/199.f);
        air.snow=blend(air.snow,flakes/dt,dt/251.f);
        if(diagnostic){
            mass[i].input+=input;mass[i].loss+=loss;mass[i].ground+=ground;
        }
    }
    void transport(){
        #pragma omp parallel
        {
            for(int step=0;step<steps;step++){
                #pragma omp for schedule(static)
                for(int i=0;i<count;i++){
                    advection(i);
                    physics(i);
                }
                #pragma omp single
                {cloud.swap(advected);state.swap(stage);}
            }
        }
    }
    double reservoir()const{
        double total=0;
        for(int i=0;i<count;i++){
            double v=0;
            for(auto& q:cloud[i].drop)v+=q.sum();
            total+=v*wind.grid().cell[i].area/(4.*pi);
        }
        return total;
    }
public:
    static constexpr unsigned channel=4;
    Hydro(const Mesh& mesh,unsigned seed):cloud(count),advected(count),control(count),
        state(count),stage(count),mass(count),bottom(count),wire(count*K/2),
        core(count),environment(count),buffer(count),wind(mesh,0,seed),
        diagnostic(std::getenv("PERI_AIR_STATS")!=nullptr){
        float low=0,high=0;
        for(int k=0;k<K;k++){
            float dz=edge[k+1]-edge[k],mid=.5f*(edge[k]+edge[k+1]);
            layer[k]={dz,1.f/dz,mid,ramp((mid-450.f)/8140.f),
                      1.078f*std::exp(-mid/8280.f),min(1.37f,std::exp(mid/27440.f))};
            low+=layer[k].density*dz*(1.f-layer[k].weight);
            high+=layer[k].density*dz*layer[k].weight;
        }
        compensation=low/high;
        organize();
        #pragma omp parallel for schedule(static)
        for(int i=0;i<count;i++)initialize(i);
        if(diagnostic)initial=reservoir();
    }
    void advance(unsigned previous){
        wind.advance(previous);
        organize();
        #pragma omp parallel for schedule(static)
        for(int i=0;i<count;i++)forcing(i,wind.state(i));
        transport();
    }
    void pack(uint32_t* dst){
        int bad=0;
        #pragma omp parallel for schedule(static) reduction(|:bad)
        for(int i=0;i<count;i++){
            for(int k=0;k<K;k+=2){
                Water q=(cloud[i].drop[k]+cloud[i].drop[k+1])*(1.f/(layer[k].dz+layer[k+1].dz));
                if(k==0){
                    q.rain=state[i].rain*(1.f/6.1f);
                    q.snow=state[i].snow*(1.f/1.26f);
                }
                if(!q.valid(167.f))bad=1;
                wire[i+(k/2)*count]=q;
            }
        }
        if(bad)throw std::runtime_error("unbounded precipitation");
        #pragma omp parallel for schedule(static)
        for(unsigned j=0;j<H;j++)for(int k=0;k<K/2;k++){
            uint32_t* p=dst+j*stride+k*plane;
            for(unsigned x=0;x<W;x++){
                Water q=sample(wire.data()+k*count,wind.grid().map[j*W+x]);
                p[x]=storm::pack(massCode(q.cloud),massCode(q.ice),massCode(q.rain),massCode(q.snow));
            }
            p[W]=p[0];
        }
    }
    void budget(unsigned i){
        wind.budget(i);
        vector<uint32_t> v(2*plane);wind.pack(v.data());
        uint32_t digest=peri::plates::check(v.data(),v.size());
        double input=0,loss=0,output=0,wet=0,rate=0;
        float peak=0,cold=0;
        for(int j=0;j<count;j++){
            double a=wind.grid().cell[j].area/(4.*pi);
            input+=mass[j].input*a;loss+=mass[j].loss*a;output+=mass[j].ground*a;
            float amount=state[j].rain*3.6f;
            rate+=a*amount;wet+=a*(amount>1.f);
            peak=max(peak,amount);cold=max(cold,state[j].cold);
        }
        double sum=reservoir();
        std::fprintf(stderr,"water,%u,%08x,%.8f,%.8f,%.8f,%.8f,%.8f,%g,%.6f,%.6f,%.6f,%.6f\n",i,digest,
            initial,sum,input,loss,output,(initial+input-loss-output-sum)/(initial+input),rate,wet,peak,cold);
    }
    bool write(std::FILE* f)const{
        return wind.write(f)&&std::fwrite(cloud.data(),sizeof(Stack),count,f)==count&&
               std::fwrite(state.data(),sizeof(Reservoir),count,f)==count;
    }
    bool read(std::FILE* f){
        if(!wind.read(f)||std::fread(cloud.data(),sizeof(Stack),count,f)!=count||
            std::fread(state.data(),sizeof(Reservoir),count,f)!=count)return false;
        for(int i=0;i<count;i++){
            const auto& r=state[i];
            if(!std::isfinite(r.rain+r.snow+r.cold+r.thrust+r.intercept+r.age)||
               min(min(r.rain,r.snow),min(r.intercept,r.cold))<0.f)return false;
            // Two layers together hold 167 per metre at most, see pack(). A layer is up to 2.6 km high
            for(int k=0;k<K;k++)if(!cloud[i].drop[k].valid(334.f*layer[k].dz))return false;
        }
        if(diagnostic)initial=reservoir();
        return true;
    }
};
} // namespace storm
