#pragma once
// A rising thermal carries hot vapor, entrained air and ash suspended
// in the plume. Solve in metres relative to a fixed conduit, using only
// physical age, its emission epoch and the current climate snapshot.
    using D=shadeworld::D;
    struct Thermal {
        D center{},velocity{};
        double radius=0,density=0,ang=0,hot=0;
        double stretch=1,age=0,life=0;
        double buoyancy=0,neutral=-1,volume=0,dryMass=0;
        unsigned seed=0;
    };
    struct Boundary {
        double height=0,radius=0,rise=0,time=0;
    };
    struct Jet {
        D east,north,up,mean,gust;
        double peak,nozzle,life,period,width,ash,feed;
        double open=0,mixing=1,calm=0;
        unsigned seed;
        static constexpr double gravity=11.35,N=.017,extinction=680.;
        static constexpr int count=17;
        Jet(const Vent& v,double visibility,double p,double time,int id=3){
            up=beacons::from(v.up).unit();
            east=D{up.z,0,-up.x}.unit();
            north=up.cross(east);
            seed=v.seed;
            peak=p*(v.level==8?1.13:v.level==5?1.79:2.31);
            width=.061*peak;
            nozzle=.927*std::sqrt(peak*gravity)+8.7;
            life=peak*(v.level==8?4.3:v.level==5?5.83:4.97)/nozzle;
            period=(1.74+.68*std::sqrt(peak))*(.81+.47*random(seed+8));
            // The observed fine-ash fraction drops with dilution between
            // the throat and the virtual origin of a larger column.
            ash=.000912*std::pow(90./peak,.744);
            if(v.open>0.f){
                // A wide crater floor or a patch of warm ground, not a nozzle: slow at the start, drawing in air at once, so it widens, thins and leans with the wind.
                const bool white=v.steam>0.f;open=1;width*=white?1.9:1.25;nozzle*=white?.36:.70;life=peak*(white?3.3:6.4)/nozzle;
                ash*=white?.30:1.05;mixing=white?1.7:1.6;calm=white?.35:.60;
            }
            auto air=transport::Wind::read(id,up,{0,0,0},peak,time);
            mean=(east*(-13.71)+north*(-5.11))*air.shear;
            gust=air.speed-mean;
            feed=v.heat*v.activity*visibility;
        }
        double pressure(double t)const{
            double x=t/period+random(seed+17);
            double j=std::floor(x),s=x-j;
            unsigned h=uint32_t(int64_t(j))*0x5ca0f24du+seed;
            const double puff=.48+.711*fade(float(s*4.76))*fade(float((1.-s)*1.41))*(.73+.481*random(h));
            return puff+calm*(.86-puff);
        }
        double exchange(D speed,D air)const{
            // Shear entrainment plus exchange transverse to the jet.
            // A finite puff has three evolving dimensions. Use reduced
            // coefficients relative to a continuous top-hat jet.
            double u=std::sqrt(.25+speed.scalar(speed));
            double along=air.scalar(speed)*(1./u);
            double normal=std::sqrt(std::max(0.,air.scalar(air)-along*along));
            return mixing*(.054*std::abs(u-along)+.112*normal);
        }
        Thermal march(double time,double age,unsigned k,int steps=16,Boundary* level=nullptr)const{
            const double supply=level?.917:pressure(time-age);
            const double launch=nozzle*(level?1.:(.891+.208*random(k+5)))*(.68+.419*supply);
            const double r0=width*(level?1.:(.883+.245*random(k+8)));
            D swirl=(east*(random(k+2)-.5)+north*(random(k+3)-.5));
            D v=level?up*launch:(up+swirl*(.151+.143*random(k+4)))*launch;
            D p{};
            double b=gravity*(level?.399:(.273+.252*random(k+9)))*supply;
            double radius=r0;
            double neutral=-1.;
            // Match the fastest exchange at launch with a quadratic
            // age grid. RK4 advances the velocity, heat anomaly and
            // entrained radius together, preserving their common clock.
            struct State { D v;double r,b; };
            auto trend=[&](State s,double t){
                D ambient=mean+gust*(1./(1.+.041*t));
                double e=exchange(s.v,ambient);
                double dilution=3*e/s.r;
                return State{up*s.b+(ambient-s.v)*dilution,e,
                    -(N*N)*s.v.scalar(up)-dilution*s.b};
            };
            auto inc=[](State s,State u,double dt){
                return State{s.v+u.v*dt,s.r+dt*u.r,s.b+dt*u.b};
            };
            const double unit=age/(steps*steps);
            for(int j=0;j<steps;++j){
                double t=unit*j*j,dt=unit*(2*j+1),mid=t+.5*dt;
                State a{v,radius,b},k1=trend(a,t);
                State s2=inc(a,k1,.5*dt),k2=trend(s2,mid);
                State s3=inc(a,k2,.5*dt),k3=trend(s3,mid);
                State s4=inc(a,k3,dt),k4=trend(s4,t+dt);
                double gain=dt*(1./6.);
                D delta=(v+s4.v+(s2.v+s3.v)*2.)*gain;
                double next=b+gain*(k1.b+k4.b+2*(k2.b+k3.b));
                if(b>0.&&next<=0.&&neutral<0.){
                    double x=b/(b-next);
                    neutral=(p+delta*x).scalar(up);
                    if(level){
                        *level={neutral,radius+x*gain*(k1.r+k4.r+2*(k2.r+k3.r)),
                            (v+(k1.v+k4.v+(k2.v+k3.v)*2.)*(gain*x)).scalar(up),t+dt*x};
                    }
                }
                p=p+delta;
                b=next;
                radius+=gain*(k1.r+k4.r+2*(k2.r+k3.r));
                v=v+(k1.v+k4.v+(k2.v+k3.v)*2.)*gain;
            }
            // Ash mass is independent of the change in puff volume.
            // The normalized compact kernel has projected area 2pi/7.
            const double f=age/life;
            const double packet=life/count;
            const double alive=fade(float(f*count*1.72))*fade(float((1-f)*3.419));
            const double volume=3.141592653589793*r0*r0*launch*packet;
            double mass=volume*ash*supply*feed*alive;
            double stretch=std::clamp(2.94*beacons::magnitude(v)*packet/(1.73*radius),1.01,5.48);
            double heat=r0/radius;
            heat=heat*heat*heat;
            radius*=1.73;
            double optical=extinction*mass/(.8975979010256552*radius*radius*stretch);
            return {p,v,radius,optical,random(k+17),heat,stretch,age,life,b,neutral,volume,mass,k};
        }
        void solve(double time,Thermal* out,int steps=16)const{
            double clock=time*count/life+81.3*random(seed);
            double tick=std::floor(clock),phase=clock-tick;
            for(int i=0;i<count;++i){
                unsigned key=seed+uint32_t(int64_t(tick)-i)*0xb277a3cdu;
                out[i]=march(time,(i+phase)*(life/count),key,steps);
            }
        }
    };
#include "intrusion.hpp"
#include "charge.hpp"
#include "ashlight.hpp"
#include "leaders.hpp"
    void column(const Vent& v,float importance,float peak,float foot,Vec mouth,
                float daylight,beacons::Fountain& furnace){
        D base=beacons::from(mouth);
        D sun=shadeworld::solar;
        Jet jet(v,importance,peak,view.preciseTime(),body());
        constexpr int capacity=Jet::count+Intrusion::count;
        Thermal clouds[capacity];
        jet.solve(view.preciseTime(),clouds);
        Intrusion cap;
        const bool white=v.open>0.f&&v.steam>0.f;
        const int packets=Jet::count+(white?0:cap.release(jet,view.preciseTime(),clouds+Jet::count));      // steam dries up in the air, it spreads no roof
        if(volcano::enabled())for(int i=0;i<Jet::count;++i){
            // Gas seeps from the whole crater floor before it gathers into a column, and thins out as air mixes in.
            auto& a=clouds[i];const double f=a.age/a.life,low=1.-fade(float(f*6.5));a.radius*=1.+.42*low;a.density*=(1.-.72*low)*(1.-.45*f);
        }
        if(white)for(int i=0;i<Jet::count;++i){
            // Three cracks of a warm patch smoke side by side, narrow at the ground and wider above, each with its own strength; the steam is seen best a little above the ground and ends without an edge.
            auto& a=clouds[i];const double f=a.age/a.life,dry=1.-f;const unsigned crack=unsigned(3.*random(a.seed+41));const double r=(.05+.42*std::sqrt(random(v.seed+crack*7u+3u)))*peak,w=6.283185307*random(v.seed+crack*7u+5u),thin=.18+.17*random(v.seed+crack*7u+9u)+.38*f;a.radius*=thin;a.stretch=std::max(a.stretch,3.4-2.2*f);a.density/=std::sqrt(thin);
            a.center=a.center+jet.east*(r*std::cos(w))+jet.north*(r*std::sin(w));a.density*=(.35+.65*fade(float(f*5.)))*dry*std::sqrt(dry);
        }
        if(volcano::enabled()&&v.open<=0.f&&v.level==8)for(int i=0;i<Jet::count;++i){
            // The small glowing mouths: a slim jet that spreads and dries up, no ball on a stick.
            auto& a=clouds[i];const double f=a.age/a.life,dry=1.-f;a.radius*=.62+.30*f;a.stretch=std::max(a.stretch,2.1-1.1*f);a.density*=(.45+.95*dry)*std::sqrt(std::max(0.,dry));
        }
        Charge event;
        event.solve(v,jet,view.preciseTime());
        Leader flash;
        flash.solve(v,jet,event,view.preciseTime());
        SolarChord incident[capacity];
        for(int i=0;i<packets;++i)incident[i].init(clouds[i],sun);
        for(int i=0;i<packets;++i){
            if(i==Jet::count)++layer;
            const auto& a=clouds[i];
            double time=a.age/a.life;
            D ember=D{1.649,.424,.075}*(a.hot*(.813+.19*a.hot));if(v.glow!=1.f)ember=ember*double(v.glow);if(volcano::enabled())ember=ember*((.10+.90*a.hot*a.hot)*(body()==0?1.-.85*daylight:1.));      // it glows in the throat, not half way up
            furnace.add(base+a.center,a.radius,ember,.182*std::min(1.0,a.density));
            if(daylight>0.f)shadow.add(base+a.center,a.velocity.unit(),a.radius,a.stretch,a.density);
            unsigned index=unsigned(parcels.size());
            add((base+a.center).single(),float(a.radius),float(a.density),ember.single(),
                float(time),float(a.ang),0.f,a.velocity.unit().single(),float(a.stretch));
            if(index==parcels.size())continue;
            lighting.resize(parcels.size());
            // Only what stands between this puff and the sun, or round it, can shade it.
            int shades[capacity],number=0;
            const double reach=a.radius*std::max(1.,a.stretch);
            for(int j=0;j<packets;++j)if(i!=j){
                const D gap=clouds[j].center-a.center;const double wide=reach+clouds[j].radius*std::max(1.,clouds[j].stretch),forth=gap.scalar(sun);
                if(clouds[j].density>0.&&forth>-wide&&gap.scalar(gap)-forth*std::max(0.,forth)<wide*wide)shades[number++]=j;
            }
            lighting.back().init(a,sun,daylight,[&](D p){
                double optical=0.;
                for(int j=0;j<number;++j)optical+=incident[shades[j]].optical(p);
                return optical;
            });
            D origin{view.nearEye[0]*1.e6,view.nearEye[1]*1.e6,view.nearEye[2]*1.e6};
            auto& light=lighting.back();
            if(body()==0)light.overSea(origin+base+a.center,sun);else light.illuminant(origin+base+a.center,sun);
            // The melt in the mouth lights the smoke from below: as the distance grows, and through the ash between.
            light.melt=(a.center*-1.).single();light.near=float(1./(2.5*jet.width*jet.width));light.dim=float(5./peak);
            light.ember=.20f*importance*v.heat*v.activity*(1.f-.93f*daylight)*(v.level==8?.6f:1.f)*(v.steam>0.f?.5f:1.f);
            if(flash.power>0.&&v.steam<=0.f){
                light.gain=float(flash.power*importance);
                light.flash=(flash.center-a.center).single();
                light.falloff=float(1./(4.31*flash.size*flash.size));
            }
        }
        discharge(flash,clouds,packets,base,importance);
    }
