#pragma once
// Inside peri::geo. Surface quadrature of Pelagos as an extended light.
// Geometry, upper atmosphere and orbital phase use the same world data as
// the eye ray. The receiving point is relative to Cinder's centre.
namespace planetglow {
using shadeworld::D;
constexpr int columns=3,rows=3,sectors=columns*rows,points=512;
inline D toD(Vec v){return {v.x,v.y,v.z};}
inline const D planet=toD(world[0].pos)-toD(world[2].pos);
inline const D disk=planet.unit();
inline double luminance(D rgb){return rgb.scalar({.213,.715,.072});}
inline double limit(double x){return std::clamp(x,0.,1.);}
struct Facet {
    D position,normal,albedo;
    double area,length,solar,water;
    int sector;
    // Wind-roughened water. A Gaussian slope distribution gives a
    // Beckmann microfacet density. The solar cosine cancels that of
    // the incident flux, and area includes 1/pi for the diffuse term.
    double glitter(D view,double solar,D source)const{
        if(water==0||solar<=0)return 0;
        double e=normal.scalar(view);
        if(e<=0)return 0;
        constexpr double variance=.03116;
        D half=(view+source).unit();
        double h=limit(normal.scalar(half)),y=h*h;
        if(y<.44)return 0;
        auto shadow=[](double mu){
            double x=mu/std::sqrt(std::max(1.e-9,variance*(1-mu*mu)));
            return x>1.6?1.:(3.535*x+2.181*x*x)/(1+2.276*x+2.577*x*x);
        };
        double v=1-limit(view.scalar(half)),f=.02037+.97963*v*v*v*v*v;
        double density=std::exp((1.-1./y)/variance)/(variance*y*y);
        return water*f*density*shadow(solar)*shadow(e)/std::max(.0001,4*e);
    }
};
template<int count> struct Globe {
    Facet samples[count];
    Globe(){
        // Fixed quadrature supports. Reorienting this cap with the light
        // would move the coastline under its finite sampling grid.
        D east=(shadeworld::launch-disk*disk.scalar(shadeworld::launch)).unit();
        D north=disk.cross(east);
        double radius=planets[0][0];
        double distance=std::sqrt(planet.scalar(planet));
        double span=1-(radius-planets[2][0]-.028)/distance;
        double area=2*span*radius*radius/count;
        for(int i=0;i<count;++i){
            // Equal-area cap including the narrow strip past the limb
            // that can be seen with the receiver displaced off centre.
            double z=1-span*(i+.5)/count;
            double r=std::sqrt(std::max(0.,1-z*z)),a=2.399963229728653*i;
            D normal=(east*std::cos(a)+north*std::sin(a))*r-disk*z;
            Frame land;
            land.init(0,normal.x*11,normal.y*11,normal.z*11);
            double h=land.scalarHeight*1.e6;
            double frost=limit((std::abs(normal.y)-.77)*9.4+(h-7900.)*.000091);
            double water=h<7790.5?1-frost:0.;
            D albedo=h>9250?D{.298,.288,.256}:D{.114,.223,.087};
            if(h<7790.5)albedo={.019,.063,.151};
            albedo=albedo*(1-frost)+D{.713,.806,.893}*frost;
            D site=planet+normal*(radius+h*1.e-6);
            D ray=site.unit();
            auto band=[&](D axis,int n){
                return std::clamp(int(.5*n*(1+axis.scalar(ray)*distance/radius)),0,n-1);
            };
            int k=band(east,columns)+columns*band(north,rows);
            samples[i]={site,normal,albedo,area,std::sqrt(site.scalar(site)),
                        std::max(0.,normal.scalar(shadeworld::launch)),water,k};
        }
    }
    template<class Function> void integrate(double time,Function apply,int first=0,int limit=count)const{
        constexpr int width=sizeof(F)/4;
        static_assert(count%16==0);
        ephemeris::Scope scope(0,time);
        const D source=shadeworld::solar;
        Camera eye{};
        eye.nearBody=0;eye.time=float(time);
        if(double(eye.time)!=time){
            auto& stamp=eye.ships[15];
            // Preserve the short residual on the weather camera too.
            // It inherits the current shutter's external solar clock.
            stamp.id=0x31534d54;
            stamp.forward.x=float(time-eye.time);
            stamp.forward.y=float((time-eye.time)-stamp.forward.x);
        }
        eye.nearEye[0]=-planet.x;eye.nearEye[1]=-planet.y;eye.nearEye[2]=-planet.z;
        Weather atmosphere(eye,0);
        auto load=[](float* p){F x;std::memcpy(&x,p,sizeof(F));return x;};
        auto store=[](float* p,F x){std::memcpy(p,&x,sizeof(F));};
        for(int i=first;i<limit;i+=width){
            alignas(64) float x[width],y[width],z[width],d[width];
            alignas(64) float r[width],g[width],b[width];
            for(int j=0;j<width;++j){
                const auto& s=samples[i+j];
                D direction=s.position*(1/s.length);
                double cosine=ephemeris::enabled()?std::max(0.,s.normal.scalar(source)):s.solar;
                double glitter=s.glitter(direction*(-1),cosine,source);
                D light=s.albedo*cosine+D{.986,.958,.911}*glitter;
                if(ephemeris::enabled()){
                    const auto& flux=ephemeris::sun();
                    D amber=shadeworld::direction(flux.amber);
                    double a=std::max(0.,s.normal.scalar(amber));
                    D fill=s.albedo*a+D{1.,.61,.28}*s.glitter(direction*(-1),a,amber);
                    light=light*flux.mainFlux+fill*(.112*flux.amberFlux);
                }
                x[j]=float(direction.x);y[j]=float(direction.y);z[j]=float(direction.z);
                d[j]=float(s.length);
                r[j]=float(std::sqrt(light.x));g[j]=float(std::sqrt(light.y));b[j]=float(std::sqrt(light.z));
            }
            V ray(load(x),load(y),load(z)),light(load(r),load(g),load(b));
            atmosphere.apply(ray,load(d),.0042f,light,0);
            store(r,light.x*light.x);store(g,light.y*light.y);store(b,light.z*light.z);
            for(int j=0;j<width;++j)apply(samples[i+j],D{r[j],g[j],b[j]});
        }
    }
};
struct Sector {
    Vec site,flux,gradient;
    float width,power;
};
struct Accumulator {
    D center{},direction{},energy{},gradient{};
    double sum=0;
    void add(const Facet& s,D light){
        D d=s.position*(1/s.length);
        double facing=std::max(0.,-s.normal.scalar(d));
        double measure=s.area/(s.length*s.length);
        double weight=luminance(light)*measure;
        if(facing<=0)return;
        // First derivative of (source cosine / distance squared)
        // with respect to the three components of observer position.
        gradient=gradient+(s.normal+d*(3*facing))*(weight/s.length);
        center=center+s.position*(weight*facing);
        direction=direction+d*(weight*facing);
        energy=energy+light*(measure*facing);
        sum+=weight*facing;
    }
    Sector project()const{
        if(sum<1.e-15)return {planet.single(),{}, {},.04f,0.f};
        D avg=direction*(1/sum);
        double variance=std::max(.000025,.5*(1-avg.scalar(avg)));
        D slope=gradient*(1/sum);
        double length=std::sqrt(slope.scalar(slope));
        if(length>.48)slope=slope*(.48/length);
        return {(center*(1/sum)).single(),energy.single(),slope.single(),float(1.81*std::sqrt(variance)),float(sum)};
    }
};
struct Phase {
    uint32_t version=0;
    float blend=-1;
    double time=-1;
    Sector arc[sectors];
    static const Phase& get(float nominal){
        // The entire Cinder face is illuminated by Pelagos. Rounding
        // its observing time before evaluating a 30x shutter can move
        // the reflected light by several solar seconds in a single frame.
        static const bool continuous=[](){
            const char* p="1";
            return p&&p[0]=='1'&&!p[1];
        }();
        const double raw=ephemeris::time();
        const double time=continuous&&ephemeris::enabled()&&float(raw)==nominal?raw:double(nominal);
        static const Globe<points> sphere;
        thread_local Phase orbit;
        const auto& gas=atmosphere::fields[0];
        float f=gas.valid()?(continuous?gas.preciseFraction(time):gas.fraction(nominal)):0;
        // Cache identity matches the exact weather and shutter used by
        // Globe::integrate. Synoptic replacement can leave the compact
        // atmospheric version, camera time and blend unchanged.
        struct WeatherKey {
            // The same simulation instant can now be viewed under
            // another solar date. Match Globe::integrate's own shutter,
            // keeping atmospheric motion on the simulation clock.
            double date;
            float start,rate;
            unsigned revision;
            const uint32_t *past,*current;
            bool operator==(const WeatherKey& b)const{
                return date==b.date&&start==b.start&&rate==b.rate&&revision==b.revision&&past==b.past&&current==b.current;
            }
        };
        static const int mode=[](){
            const char* p=std::getenv("PERI_SHARE_GLOW");
            return p?std::clamp(std::atoi(p),0,3):0;
        }();
        const WeatherKey state{ephemeris::solarTime(double(time)),gas.start,gas.inverse,::synoptic::revision(),gas.past.data(),gas.current.data()};
        static thread_local WeatherKey prior{};
        if(mode){
            if(orbit.blend==f&&orbit.version==gas.active&&orbit.time==time&&prior==state)return orbit;
            struct Work {
                WeatherKey state;
                uint32_t version;
                double time;
                float blend;
                std::atomic<int> next{0};
                std::once_flag ready,part[points/16];
                D tint[points];
                Sector arc[sectors];
            };
            static std::array<std::shared_ptr<Work>,8> recent;
            static unsigned head=0;
            static std::mutex guard;
            std::shared_ptr<Work> item;
            {
                std::lock_guard<std::mutex> hold(guard);
                for(auto& q:recent)if(q&&q->version==gas.active&&q->blend==f&&q->time==time&&q->state==state){
                    item=q;break;
                }
                if(!item){
                    item=std::make_shared<Work>();
                    item->version=gas.active;item->time=time;item->blend=f;item->state=state;
                    recent[head++%recent.size()]=item;
                }
            }
            // Discard only complete trailing packets whose accumulator
            // would reject every facet for nonpositive facing.
            static const int useful=[](){
                constexpr int width=sizeof(F)/4;
                for(int i=points-1;i>=0;i--){
                    const auto& s=sphere.samples[i];
                    D d=s.position*(1/s.length);
                    if(-s.normal.scalar(d)>0)return (1+i/width)*width;
                }
                return 0;
            }();
            const int span=mode==1?64:mode==2?32:16;
            const int jobs=(useful+span-1)/span;
            auto work=[&](int i){
                std::call_once(item->part[i],[&]{
                    int out=i*span;
                    sphere.integrate(time,[&](const Facet&,D light){item->tint[out++]=light;},i*span,std::min(useful,(i+1)*span));
                });
            };
            // Claim each packet group once. A late worker can finish
            // all outstanding work. The ordered reduction preserves
            // every addition of the original quadrature.
            while(item->next.load(std::memory_order_relaxed)<jobs){
                int i=item->next.fetch_add(1,std::memory_order_relaxed);
                if(i>=jobs)break;
                work(i);
            }
            std::call_once(item->ready,[&]{
                for(int i=jobs-1;i>=0;i--)work(i);
                Accumulator a[sectors]{};
                for(int i=0;i<useful;i++){
                    auto& patch=sphere.samples[i];
                    a[patch.sector].add(patch,item->tint[i]);
                }
                for(int i=0;i<sectors;i++)item->arc[i]=a[i].project();
            });
            std::copy_n(item->arc,sectors,orbit.arc);
            prior=state;orbit.blend=f;orbit.version=gas.active;orbit.time=time;
            return orbit;
        }
        if(orbit.blend==f&&orbit.version==gas.active&&orbit.time==time&&prior==state)return orbit;
        prior=state;orbit.blend=f;orbit.version=gas.active;orbit.time=time;
        Accumulator a[sectors]{};
        sphere.integrate(time,[&](const Facet& patch,D light){a[patch.sector].add(patch,light);});
        for(int i=0;i<sectors;i++)orbit.arc[i]=a[i].project();
        return orbit;
    }
};
inline V irradiance(float time,V normal,V up,F altitude,V* centroid=nullptr){
    F visibility=dot(up,V(disk.single()));
    const auto covered=visibility>-.411f;
    if(!any(covered))return V(0);
    const auto& orbit=Phase::get(time);
    V result(0),moment(0);
    V observer=up*(float(planets[2][0])+altitude*1.e-6f);
    F alignment=sat(dot(normal,up));
    for(const auto& patch:orbit.arc){
        V d=norm(V(patch.site)-observer);
        F elevation=dot(up,d),projection=dot(normal,d);
        F projected=projection;
        if(!all((elevation>patch.width)&(projection>patch.width))){
            F width=patch.width;
            F visible=smooth(-patch.width,patch.width,elevation);
            F clamped=hi(0,projection)+.25f*width*sq(sat(1-absF(projection)/width));
            // A facet facing up cannot lose half its flux at the horizon
            // twice. Correlate the cosine support with the radial horizon.
            projected=clamped*mix(visible,1,alignment*smooth(-patch.width,patch.width,elevation-projection+width));
        }
        F weight=projected*(1+dot(V(patch.gradient),observer));
        result=result+V(patch.flux)*weight;
        // The sector already integrated luminance in double precision.
        if(centroid)moment=moment+d*(weight*patch.power);
    }
    // Keep the length. A broad source has a shorter first moment than
    // a point source. This removes its spurious point opposition surge.
    if(centroid)*centroid=moment*(1/hi(1.e-10f,dot(result,V(.213f,.715f,.072f))));
    return result*smooth(-.411f,-.351f,visibility);
}
} // namespace planetglow
