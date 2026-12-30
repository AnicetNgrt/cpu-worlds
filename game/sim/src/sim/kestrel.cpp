// Kestrel. Native shared binary asteroid and dust dynamics.
// SI units throughout. Bodies have finite radii, central Newtonian gravity,
// inelastic hard-sphere contacts. Dust tracers feel gravity, drag and radiation
// pressure, without feeding their own gravity or cooling back into the rocks.
#include "../render/kestrel-state.hpp"
#include "../render/ephemeris.hpp"
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include <unistd.h>
namespace kestrel {
constexpr double G=6.67430e-11,dt=2.;
constexpr double density=1180.;
constexpr int layers=18;
// Every duration in System is SI. The gateway and renderer both use
// worldSecond. Its epoch is deliberately outside System so old mechanical
// checkpoints keep their exact layout and can be aligned after a restart.
static_assert(rate==ephemeris::fast);
struct Illumination {
    struct Source {XYZ direction;double flux,angle;};
    Source primary,amber;
    double irradiance(XYZ n)const{
        return primary.flux*std::max(0.,primary.direction.dot(n))+
               amber.flux*std::max(0.,amber.direction.dot(n));
    }
};
struct SolarClock {
    double epoch=0,origin=0;
    bool live=false;
    static constexpr double lead=.65; // server/kestrel.mjs Track.accept
    static double unixNow(){
        return std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count();
    }
    void align(double endpoint,double now){
        if(live)epoch=(now-origin)+lead-endpoint/rate;
    }
    bool open(bool realtime,double endpoint){
        if(!ephemeris::enabled())return true;
        auto number=[](const char* key,double& value){
            const char* text=std::getenv(key);
            if(!text||!*text)return false;
            char* end=nullptr;
            value=std::strtod(text,&end);
            return end&&!*end&&std::isfinite(value);
        };
        if(realtime&&number("PERI_ORIGIN_MS",origin)&&origin>0){
            origin*=.001;live=true;
            align(endpoint,unixNow());
            return true;
        }
        // A replay epoch is the gateway worldSecond at SI model time
        // zero. It must remain identical across checkpoint continuations.
        return number("PERI_SOLAR_EPOCH",epoch)&&std::abs(epoch)<1.e10;
    }
    Illumination at(double seconds)const{
        if(!ephemeris::enabled())return {{star,1.,.00465},{star,0.,.00465}};
        const auto q=ephemeris::at(5,epoch+seconds/rate);
        auto ray=[](ephemeris::Vector v){return XYZ{v.x,v.y,v.z};};
        return {{ray(q.key),q.mainFlux,q.mainAngle},{ray(q.amber),.112*q.amberFlux,q.amberAngle}};
    }
};
inline SolarClock solar;
struct Body{
    XYZ p,v;
    double m,r;
    void size(double radius,double rho=density){r=radius;m=rho*(4*pi/3)*r*r*r;}
};
struct Vent{
    XYZ normal;
    double width,flux,exposure,gain,speed,fan,mouth;
    double temperature[layers];
    int host;
    void init(int id){
        const int base=7231+id*251;
        host=id>=24;
        const double az=id*2.39996323+sample(base)*.83;
        const double z=((host?id-24:id)+.5)*(host?.25:1./12)-1;
        const double r=std::sqrt(1-z*z);
        normal=XYZ{std::cos(az)*r,std::sin(az)*r,z};
        mouth=radius(host,normal);
        gain=.57+sample(base+91)*1.6;
        width=(host?.59:1.)*(97+sample(base+3)*212);
        fan=.074+.355*sample(base+8);
        speed=19.+sample(base+11)*51.;
        for(auto& t:temperature)t=142.;
    }
    void heat(double sun){
        // 4 mm strata. Explicit one-dimensional thermal diffusion coupled to
        // sunlight, IR, and latent heat from a water-ice vapour pressure law.
        constexpr double dz=.004,capacity=4.8e5,k=.018;
        constexpr double massHeat=2.83e6;
        const double temp=temperature[0];
        exposure=sun;
        const double sat=std::exp(28.868-6132.9/temp)/std::sqrt(2*pi*461.5*temp);
        flux=sat*.15;
        const double surface=1380.*.947*sun-.94*5.670374419e-8*temp*temp*temp*temp-flux*massHeat;
        double lower=temp;
        for(int i=1;i<layers-1;i++){
            const double cur=temperature[i];
            temperature[i]+=dt*k/(capacity*dz*dz)*(lower-2*cur+temperature[i+1]);
            lower=cur;
        }
        temperature[0]=std::clamp(temp+dt*(surface+k*(temperature[1]-temp)/dz)/(dz*capacity),95.,295.);
    }
};
struct Particle{
    XYZ p,v,ray;
    double rate,age,width,fan,column,illum;
    int parent;
};
struct System{
    uint32_t version=0x9ea71c03,tick=0;
    Body rock[count]{};
    Vent ventsIn[vents]{};
    Particle cloud[grains]{};
    uint64_t impacts=0,escaped=0,launched=0,fell=0;
    uint32_t seed=140827;
    double seconds=0;
    double uniform(){return sample(seed++);}
    void init(){
        const XYZ normal=XYZ{.21,.813,.45}.norm();
        const XYZ ex=normal.cross({0,0,1}).norm(),ey=normal.cross(ex);
        auto& a=rock[0];auto& b=rock[1];
        a.size(4150);b.size(1740,1630);
        const double radius=15144,mass=a.m+b.m,speed=std::sqrt(G*mass/radius);
        a.p=ex*(-radius*b.m/mass);a.v=ey*(-speed*b.m/mass);
        b.p=ex*( radius*a.m/mass);b.v=ey*( speed*a.m/mass);
        for(int i=2;i<count;i++){
            auto& x=rock[i];
            // A diffuse family, a denser equatorial strand, and the low
            // velocity debris still bound to the primary.
            const double size=uniform();
            x.size(38+277*size*size*size,540+uniform()*1100);
            for(;;){
                const bool local=i%11==0;
                const double r=local?6100+uniform()*1800:i%3==0?32500+uniform()*5900:23700+uniform()*32900;
                const double q=2*pi*uniform();
                const XYZ up=(normal+ex*((uniform()-.5)*.11)+ey*((uniform()-.5)*(i%3==0?.04:.84))).norm();
                const XYZ arm=ex*std::cos(q)+ey*std::sin(q);
                const XYZ across=up.cross(arm).norm();
                x.p=across.cross(up)*r+(local?a.p:XYZ{});
                double v=std::sqrt(G*(local?a.m:mass)/r)*(.95+uniform()*.098);
                x.v=across*v+(local?a.v:XYZ{});
                bool clear=true;
                for(int other=0;other<i;other++)if((x.p-rock[other].p).length()<x.r+rock[other].r+2)clear=false;
                if(clear)break;
            }
        }
        XYZ center{},impulse{};double total=0;
        for(auto& x:rock){center=center+x.p*x.m;impulse=impulse+x.v*x.m;total+=x.m;}
        for(auto& x:rock){x.p=x.p-center/total;x.v=x.v-impulse/total;}
        for(int i=0;i<vents;i++)ventsIn[i].init(i);
        // Preheat through two rotations without borrowing time from the
        // binary. Start publishing only after the dust reservoir is filled.
        for(int i=-16000;i<0;i++){
            double t=i*dt;
            const Basis spin[2]={{0,t},{1,t}};
            auto lamps=solar.at(t);
            for(auto& j:ventsIn)j.heat(lamps.irradiance(spin[j.host].world(j.normal)));
        }
        for(int h=0;h<knots+8;h++)advance();
    }
    double irradiance(XYZ p,double cos,int self,const Illumination::Source& light)const{
        const XYZ star=light.direction;
        for(int i=0;i<2;++i){
            if(i==self)continue;
            XYZ offset=rock[i].p-p;
            const double f=offset.dot(star);
            if(f<=0)continue;
            const double h=(offset-star*f).length();
            cos*=std::clamp(.5+(h-rock[i].r*.91)/(2.*light.angle*f+1),0.,1.);
        }
        return cos;
    }
    // Dust carries the visible fraction of incident flux. Preserve the
    // old normalized range on the wire while using the vector sum for
    // radiation pressure, including mutual eclipses and either terminator.
    XYZ pressure(Particle& p,const Illumination& lamps)const{
        int skip=ephemeris::enabled()?-1:p.parent;
        double a=lamps.primary.flux*irradiance(p.p,1.,skip,lamps.primary);
        double b=lamps.amber.flux*irradiance(p.p,1.,skip,lamps.amber);
        p.illum=(a+b)/std::max(1.e-12,lamps.primary.flux+lamps.amber.flux);
        return lamps.primary.direction*a+lamps.amber.direction*b;
    }
    double energy()const{
        double e=0;
        for(int i=0;i<count;i++){
            auto& a=rock[i];
            e+=a.v.mag2()*.5*a.m;
            for(int j=0;j<i;j++)e-=G*a.m*rock[j].m/(a.p-rock[j].p).length();
        }
        return e;
    }
    using Field=std::array<XYZ,count>;
    void gravity(Field& a)const{
        for(int i=0;i<count;i++){
            const auto& x=rock[i];
            for(int j=0;j<i;j++){
                const auto& y=rock[j];
                const XYZ d=y.p-x.p;
                const double sq=d.mag2();
                const XYZ s=d*(G/(std::sqrt(sq)*sq));
                a[i]=a[i]+s*y.m;a[j]=a[j]-s*x.m;
            }
        }
    }
    void contacts(){
        for(int i=0;i<count;i++){
            auto& x=rock[i];
            for(int j=0;j<i;j++){
                auto& y=rock[j];
                const XYZ d=y.p-x.p;
                const double sq=d.mag2(),contact=x.r+y.r;
                if(sq>=contact*contact)continue;
                const double dist=std::sqrt(sq);
                const XYZ n=d/dist;
                const double tx=y.m/(x.m+y.m),ty=1.-tx;
                const XYZ offset=n*(contact-dist+.00002);
                x.p=x.p-offset*tx;y.p=y.p+offset*ty;
                const double speed=n.dot(x.v-y.v);
                if(speed>0){
                    const XYZ dv=n*(1.46*speed);
                    x.v=x.v-dv*tx;y.v=y.v+dv*ty;
                    impacts++;
                }
            }
        }
    }
    void thermal(const Basis* frames,const Illumination& lamps){
        for(auto& vent:ventsIn){
            const auto& host=rock[vent.host];
            const auto outward=frames[vent.host].world(vent.normal);
            const auto p=host.p+outward*(host.r*vent.mouth);
            auto beam=[&](const Illumination::Source& light){
                if(light.flux<=0)return 0.;
                double cost=irradiance(p,std::max(0.,outward.dot(light.direction)),vent.host,light);
                const auto sun=frames[vent.host].local(light.direction);
                for(double s=.015;s<1.38&&cost>0;s*=1.53){
                    const double roof=surface(vent.host,vent.normal*vent.mouth+sun*s);
                    cost*=std::clamp(.5+roof/(.006+s*.037),0.,1.);
                }
                return cost*light.flux;
            };
            vent.heat(beam(lamps.primary)+beam(lamps.amber));
        }
    }
    void emit(const Basis* frames,const Illumination& lamps){
        for(int i=0;i<vents;i++){
            const auto& jet=ventsIn[i];
            const auto& basis=frames[jet.host];
            const auto& host=rock[jet.host];
            auto& grain=cloud[(tick%knots)*vents+i];
            grain={};
            if(jet.flux<2e-8)continue;
            const XYZ normal=basis.world(jet.normal);
            const double ck=.047*(uniform()-.5);
            const XYZ nozzle=(normal+basis.x*ck+basis.z*(.064*(uniform()-.5))).norm();
            grain.ray=nozzle;
            const double mouth=radius(jet.host,basis.local(nozzle))*host.r;
            grain.p=host.p+nozzle*(mouth+4);
            // Polydisperse ejecta. Fine grains follow the gas and feel
            // more radiation pressure than slow, near-ballistic aggregates.
            const double fine=uniform();
            const double slip=(fine-.5)*jet.fan*.73;
            grain.ray=(nozzle+basis.y*slip+basis.x*((uniform()-.5)*jet.fan*.56)).norm();
            grain.rate=jet.speed*(.68+.37*std::min(jet.flux/.00024,1.))*(.862+.32*fine);
            grain.v=host.v+grain.ray*(grain.rate*.63)+basis.z.cross(nozzle)*(spin(jet.host)*mouth);
            grain.width=jet.width+grain.rate*7;
            grain.fan=jet.fan*(.844+.38*uniform());
            grain.parent=jet.host;
            // Each parcel represents a ten-second integral of the vent flux.
            grain.column=jet.gain*jet.width*jet.width*span*jet.flux;
            pressure(grain,lamps);
            ++launched;
        }
    }
    void transport(const Basis* frames,const Illumination& lamps){
        for(auto& g:cloud){
            if(g.column<=0)continue;
            XYZ acc{};
            for(int i=0;i<2;i++){
                const auto& body=rock[i];
                const XYZ d=body.p-g.p;
                const double r=d.length();
                if(r<body.r*1.151&&surface(i,frames[i].local(d*(-1./body.r)))<0){
                    g.column=0;++fell;break;
                }
                acc=acc+d*(G*body.m/(r*r*r));
                if(i==g.parent){
                    const XYZ radial=d*(-1./r);
                    const double missing=g.rate-(g.v-body.v).dot(radial);
                    const double zone=1/(1+std::max(0.,r-body.r)/1550.);
                    if(missing>0)acc=acc+(radial*.35+g.ray*.65)*(missing*.073*zone*zone);
                }
            }
            if(ephemeris::enabled()){
                XYZ acceleration=pressure(g,lamps);
                acc=acc-acceleration*(.000018*g.rate*g.rate);
            }else{
                g.illum=irradiance(g.p,1.,g.parent,lamps.primary);
                acc=acc-star*(.000018*g.rate*g.rate*g.illum);
            }
            g.p=g.p+g.v*dt+acc*(dt*dt*.5);
            g.v=g.v+acc*dt;
            g.age+=dt;
            if(g.age>=knots*span)++escaped;
        }
    }
    void advance(){
        Field a{};
        gravity(a);
        for(int half=0;half<int(span/dt);half++){
            for(int i=0;i<count;i++){
                auto& x=rock[i];
                x.v=x.v+a[i]*(.5*dt);
                x.p=x.p+x.v*dt;
            }
            seconds+=dt;
            contacts();a={};gravity(a);
            for(int i=0;i<count;i++)rock[i].v=rock[i].v+a[i]*(.5*dt);
            Basis frames[2]={{0,seconds},{1,seconds}};
            auto lamps=solar.at(seconds);
            thermal(frames,lamps);transport(frames,lamps);
            if(half+1==int(span/dt)){++tick;emit(frames,lamps);}
        }
    }
    Snapshot capture()const{
        Snapshot s{};
        s.tag=magic;s.size=sizeof(Snapshot);s.tick=tick;s.hits=impacts;
        s.when=seconds;s.energy=energy();s.separation=(rock[1].p-rock[0].p).length();
        s.ejected=launched;s.returned=fell;
        for(int i=0;i<count;i++){
            auto& x=rock[i];auto& v=s.solids[i];
            v={float(x.p.x),float(x.p.y),float(x.p.z),float(x.r),
                float(x.v.x),float(x.v.y),float(x.v.z),1.f};
        }
        for(auto& jet:ventsIn){
            s.light+=jet.exposure;
            s.active+=jet.flux>.00001;
            s.watts+=jet.flux*jet.width*jet.width*pi*2.83e6;
        }
        for(int i=0;i<grains;i++){
            auto& g=cloud[i];
            const double u=g.age/span;
            const double fade=std::clamp((knots-1-u)*.1,0.,1.);
            if(g.column<=0||fade<=0)continue;
            s.visible++;
            const double r=g.width+g.age*g.rate*g.fan;
            // Particle cross section in m² per kg is a creative, tunable
            // parameter. Preserve its integral as the plume expands.
            const double tau=263.*fade*g.column/(r*r);
            s.dust[i]={float(g.p.x),float(g.p.y),float(g.p.z),float(r),float(tau),float(g.illum)};
        }
        return s;
    }
};
bool restore(const char* path,System& sim){
    FILE* input=std::fopen(path,"rb");if(!input)return false;
    bool ok=std::fread(&sim,sizeof(sim),1,input)==1&&sim.version==0x9ea71c03&&
        sim.tick&&sim.seconds==span*double(sim.tick)&&std::isfinite(sim.energy());
    std::fclose(input);if(!ok)std::exit(12);
    return true;
}
void persist(const char* path,const System& sim){
    const std::string tmp=std::string(path)+".tmp";
    FILE* out=std::fopen(tmp.c_str(),"wb");
    if(!out||std::fwrite(&sim,sizeof(sim),1,out)!=1||std::fclose(out)||std::rename(tmp.c_str(),path))std::exit(13);
}
}
int main(int argc,char** argv){
    using namespace kestrel;
    using Clock=std::chrono::steady_clock;
    const char* path=std::getenv("KESTREL_CHECKPOINT");
    const int limit=argc>1?std::atoi(argv[1]):0;
    const int skip=argc>2?std::max(1,std::atoi(argv[2])):1;
    System sim;
    bool loaded=path&&restore(path,sim);
    const double endpoint=(loaded?sim.seconds:(knots+8)*span)+span;
    if(!solar.open(!limit,endpoint)){
        std::fprintf(stderr,"Kestrel needs the gateway PERI_ORIGIN_MS or an explicit PERI_SOLAR_EPOCH.\n");
        return 14;
    }
    if(!loaded)sim.init();
    auto next=Clock::now();
    for(int i=0;!limit||i<limit;i++){
        auto begin=Clock::now();
        if(solar.live)solar.align(sim.seconds+span,SolarClock::unixNow());
        sim.advance();
        if(!(i%skip)){
            auto data=sim.capture();
            data.simMs=std::chrono::duration<double,std::milli>(Clock::now()-begin).count();
            if(std::fwrite(&data,sizeof(data),1,stdout)!=1||std::fflush(stdout)!=0)return 5;
        }
        if(path&&(!(sim.tick%12)||i+1==limit))persist(path,sim);
        if(!limit){
            next+=std::chrono::milliseconds(250);
            std::this_thread::sleep_until(next);
        }
    }
    return 0;
}
