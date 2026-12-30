#pragma once
#include "parts.hpp"
#include "moment-shared.hpp"
namespace peri::foliage {
// Fit the measured broad aureole to equal projected-area sectors. The
// direct stellar discs are excluded. Both the attenuated and open powers
// are retained, so an upper foreground cannot create additional light.
struct SkyReceiver {
    static constexpr int lanes=sizeof(F)/4;
    using D=::ephemeris::Vector;
    using Dose=Crescent::Dose;
    using Light=LandIncident;
    struct Sector {
       D power{},aim{};
       double weight=0,moment=0;
       void add(D c,D axis,double cosine){
            double w=Light::luma(c);
            power=power+c;aim=aim+axis*w;
            weight+=w;moment+=w*cosine*cosine;
       }
    };
    template<int segments>
    static void screen(Dose& dose,const Sector* parts,const geo::Frame& f,const Weather& sky,float altitude,double elevation,double pixel){
        static_assert(segments%lanes==0);
        D n=D{f.up.x,f.up.y,f.up.z}.unit();
        V u=Light::v(n);
        auto& clear=radiometry::solar<0>();
        F z=float(std::max(.0,elevation-7790.)*1.e-6);
        for(int j=0;j<segments;j+=lanes){
            V d,received;F width;bool active=false;
            for(int i=0;i<lanes;++i){
                const auto& g=parts[j+i];
                D aim=(n+(std::abs(n.x)<.8?D{.1,0,0}:D{0,.1,0})).unit(),power{};
                float spread=.001f;
                if(g.weight>1.e-15){
                   aim=g.aim.unit();
                   double mu=n.dot(g.aim)/g.weight;
                   double variance=std::max(0.,g.moment/g.weight-mu*mu);
                   spread=float(std::max(pixel,std::sqrt(5.*variance)));
                   power=g.power*(g.aim.length()/g.weight);
                   active=true;
                }
                width.v[i]=spread;
                Crescent::put(d,i,aim);Crescent::put(received,i,power);
            }
            if(!active)continue;
            F mu=dot(d,u);
            V molecular=received*clear.light(z,mu);
            F t=-dot(sky.p,d);
            V nearest=sky.p+d*t;F r2=dot(nearest,nearest);
            F enter=hi(0.f,t+sqrtF(hi(0.f,sq(sky.R+sky.inner)-r2)));
            F out=hi(enter,t+sqrtF(hi(0.f,sq(sky.R+sky.outer)-r2)));
            F column=1,span=0;V fill(0);
            sky.column(d,enter,out,width,fill,column,span);
            V screened=molecular*column;
            V admitted=screened*Crescent::horizon(f,d,mu,width,altitude);
            for(int i=0;i<lanes;++i)if(parts[j+i].weight>1.e-15){
                dose.add(Light::band(received,i),Light::band(d,i),
                         Light::band(molecular,i),Light::band(screened,i),Light::band(admitted,i));
            }
        }
    }
    template<int segments,class Collect>
    static double disc(double time,D origin,D n,int count,Collect&& emit){
        auto& orbit=pelagic::Medium::Return::get(time);
        D site=Crescent::point(orbit.body[0].center)-origin;
        double range=site.length();
        double radius=35.1/range;
        D axis=site*(1./range);
        if(n.dot(axis)+radius<=0.)return 0.;
        D pole=Crescent::point(orbit.pole).unit();
        D e=pole.cross(axis).unit(),b=axis.cross(e);
        double width=.73*radius/std::sqrt(count);
        // Every basis and camera is constructed from the planet's
        // physical state. No viewer direction or detector width is used.
        Camera head{};
        head.w=256;head.h=256;head.tanHalf=float(radius);
        head.time=float(time);head.nearBody=0;
        head.pos=Vec{float(origin.x)+world[0].pos.x,float(origin.y)+world[0].pos.y,float(origin.z)+world[0].pos.z};
        head.nearEye[0]=origin.x;head.nearEye[1]=origin.y;head.nearEye[2]=origin.z;
        auto& clock=head.ships[15];
        clock.id=0x31534d54;clock.forward.x=float(time-head.time);
        clock.forward.y=float(time-head.time-clock.forward.x);
        head.forward=orbitmap::vector(axis);head.right=orbitmap::vector(e);head.up=orbitmap::vector(b);
        orbitmap::Family charts(head,0);
        const auto& g=charts.camera(1);
        // Rays by packets of lanes. Any number of threads of the same moment traces them, the maker lays them down in their old order.
        struct Packet {V received,d;F mu,inner;int address[lanes];bool lit=false;};
        const int packets=(count+lanes-1)/lanes;std::vector<Packet> kept(static_cast<size_t>(packets));std::atomic<int> next{0};
        const std::function<void()> work=[&]{
            constexpr int together=4;int first=next.fetch_add(together);if(first>=packets)return;
            ephemeris::Scope local(1,time);
            Aurelia giant(g,false);ringsim::Ring ring(g);
            for(;first<packets;first=next.fetch_add(together))for(int p=first;p<std::min(packets,first+together);++p){
                const int j=p*lanes;Packet& q=kept[size_t(p)];
                V d;F mass,inner;
                auto& address=q.address;
                for(int i=0;i<lanes;++i){
                    int z=j+i;
                    double az=float(z)*.381966011250105;
                    az-=std::floor(az);
                    double theta=ephemeris::tau*az;
                    double low=(z+.5)/count;
                    double r=radius*std::sqrt(low),up=std::sqrt(1.-r*r);
                    D ray=axis*up+(e*std::cos(theta)+b*std::sin(theta))*r;
                    Crescent::put(d,i,ray);
                    mass.v[i]=float(radius*radius/(count*up));
                    inner.v[i]=range*r<16.25?0.f:1.f;
                    constexpr int azimuth=segments==16?8:segments==32?8:16;
                    int band=std::min(segments/azimuth-1,int(low*(segments/azimuth)));
                    address[i]=band*azimuth+std::min(azimuth-1,int(az*azimuth));
                }
                V u=Light::v(n);F mu=dot(u,d);
                if(!any(mu>0.f))continue;
                V incident(0);F depth=1.e5f;
                V beam=charts.lens[1].turn(d);
                Limb limb(depth);F pixel=float(width);
                limb.behind(ring,beam,pixel,incident,depth);
                if(!all(inner>0.5f))giant.trace(beam,pixel,incident,depth);
                rings(ring,beam,incident,depth,pixel,nullptr,lo(depth,limb.stop),1,incident);
                V received=(incident*incident)*mass;
                q.received=received;q.d=d;q.mu=mu;q.inner=inner;q.lit=true;
            }
        };
        if(auto* team=momentshared::Team::mine())team->share(work);else work();
        for(const Packet& q:kept)if(q.lit)for(int i=0;i<lanes;++i)if(q.mu.v[i]>0.f)
            emit(q.address[i],q.inner.v[i]>.5f,Light::band(q.received,i),Light::band(q.d,i),q.mu.v[i]);
        return width;
    }
    template<int segments>
    static void sample(const Camera& c,const geo::Frame& f,float h,Dose& dose,int count){
        const auto time=c.preciseTime();
        double height=std::max(7790.,double(f.level)+h);
        D n=D{f.up.x,f.up.y,f.up.z}.unit();
        D origin=n*(10.+height*1.e-6);
        Sector pieces[segments]{};
        auto emit=[&](int i,bool,D power,D ray,double mu){pieces[i].add(power,ray,mu);};
        double width=disc<segments>(time,origin,n,count,emit);
        if(width<=0.)return;
        auto sky=geo::skylight::medium(0,{n.x,n.y,n.z},height,time);
        dose.normal=n;
        screen<segments>(dose,pieces,f,sky,h,height,width);
    }
};


#include "planet-source.hpp"

template<class Frame,class Dose>
void Palisade::prepare(const Frame& f,const Dose& q,float height){
        constexpr float base=32.f,factor=3.f;
        active=false;
        normal=f.up;radius=f.r;
        D n=D{normal.x,normal.y,normal.z}.unit();
        D beam{};
        double first=0.,second=0.,total=0.;
        for(int i=0;i<q.count;i++){
           D d=q.axis[i];double y=LandIncident::luma(q.pre[i]);
           if(!(y>0.))continue;
           double u=n.dot(d);
           beam=beam+d*y;first+=y*u;second+=y*u*u;total+=y;
        }
        if(total<1.e-10)return;
        D ideal=beam.unit();
        float mu=float(first/total);
        float sigma=float(std::sqrt(std::max(.0,second/total-(first/total)*(first/total))));
        float spread=std::max(.008f,2.1f*sigma);
        float attenuation=soft(.98f,.80f,mu);
        if(attenuation<=0.f)return;
        D t=ideal-n*ideal.dot(n);
        V along=LandIncident::v(t*(1./std::max(1.e-9,t.length())));
        double dir[]={n.x,n.y,n.z};
        major=std::abs(n.x)>std::abs(n.y)?0:1;
        if(std::abs(n.z)>std::abs(dir[major]))major=2;
        int i=(major+1)%3,j=(major+2)%3;
        V u=LandIncident::v(axis(i)-axis(major)*(dir[i]/dir[major]));
        V v=LandIncident::v(axis(j)-axis(major)*(dir[j]/dir[major]));
        active=true;
        focus=soft(96.f,5.f,f.clearance);
        center=float(std::clamp(LandIncident::luma(q.placed)/std::max(1.e-10,LandIncident::luma(q.through)),0.,1.));
        float pitch=base,pitches[levels];
        for(int level=0;level<levels;level++,pitch*=factor){
            Grid& g=tiles[level];pitches[level]=pitch;
            g.reciprocal=1.f/pitch;
            auto origin=[&](int k){
                double a=dir[k]*radius/pitch;
                return float((width/2-1)+(a-std::floor(a)));
            };
            g.offsetX=origin(i);g.offsetY=origin(j);
        }
        // Every packet of cells stands alone and has its own place in the table, so any number of threads fills it.
        constexpr int packets=(num+lanes-1)/lanes;std::atomic<int> next{0};
        const std::function<void()> work=[&]{
            for(int k;(k=next.fetch_add(1))<levels*packets;){
                Grid& g=tiles[k/packets];const float pitch=pitches[k/packets];const int start=k%packets*lanes;
                F tx,ty;
                for(int l=0;l<lanes;l++){
                    tx.v[l]=float((start+l)%width);
                    ty.v[l]=float((start+l)/width);
                }
                V p=u*((tx-g.offsetX)*pitch)+v*((ty-g.offsetY)*pitch);
                F head=geo::planetSurface<false,0>(f,p,len(p),F(.07f*pitch)).bed+height;
                F slope=-1;
                for(float s=std::max(1.5f,.14f*pitch);s<20000.f;s*=1.62f){
                    V q=p+along*s;
                    auto hit=geo::planetSurface<false,0>(f,q,len(q),F(std::max(.07f*pitch,.035f*s)));
                    slope=hi(slope,(hit.bed-head-(.5f*s*s/f.r))*(1.f/s));
                }
                F limit=slope/sqrtF(1.f+sq(slope));
                F aperture=1.f-attenuation*smooth(mu-spread,mu+spread,limit);
                __builtin_memcpy(g.transmission+start,&aperture,sizeof(F));
            }
        };
        if(auto* team=momentshared::Team::mine())team->share(work);else work();
    }

IN_LIGHT void neighbours(LandTransport& land,const Camera& eye,const geo::Frame& frame,float height)
#ifdef PART_LIGHT
{
    // Separate the broad giant and annulus from the smaller moons.
    // Their centres can lie in opposing directions at the same time.
    using D=::ephemeris::Vector;
    Crescent volume{};
    volume.solve(frame,eye.preciseTime(),height);
    SkyReceiver::sample<64>(eye,frame,height,volume.planet[0],1024);
    for(const auto& part:volume.planet){
        D first{},spectrum{},quadratic{},coupled{};
        double total=0.;
        for(int i=0;i<part.count;i++){
           D axis=part.axis[i],power=part.pre[i];
           spectrum=spectrum+power;
           double w=LandIncident::luma(power);
           if(!(w>0.))continue;
           total+=w;
           first=first+axis*w;
           quadratic=quadratic+D{axis.x*axis.x,axis.y*axis.y,axis.z*axis.z}*w;
           coupled=coupled+D{axis.x*axis.y,axis.y*axis.z,axis.z*axis.x}*w;
        }
        if(total<1.e-10)continue;
        land.index[&part-volume.planet]=land.worlds;
        auto& cone=land.returned[land.worlds++];
        auto vec=[](D d){return Vec{float(d.x),float(d.y),float(d.z)};};
        D a=first*(1./total);
        cone.axis=vec(a);
        cone.hue=vec(spectrum);
        cone.diagonal=vec(quadratic*(3./total)-D{a.x*a.x,a.y*a.y,a.z*a.z}*3.);
        cone.cross=vec(coupled*(6./total)-D{a.x*a.y,a.y*a.z,a.z*a.x}*6.);
        cone.opening.prepare(frame,part,height);
    }
    if(land.worlds&&NightBudget::active()){
        V total(0);
        for(int i=0;i<land.worlds;i++)total=total+V(land.returned[i].hue);
        float gain=NightBudget::share(total,NightBudget::dark(V(frame.up))).v[0];
        for(int i=0;i<land.worlds;i++){
            auto& e=land.returned[i].hue;
            e=Vec{e.x*gain,e.y*gain,e.z*gain};
        }
    }
}
#else
;
#endif
}
