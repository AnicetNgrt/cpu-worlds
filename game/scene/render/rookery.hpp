#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>

// The estuary kites. Tangent axes are measured in metres and the phase is
// the world's clock. Views are deliberately absent from the flight model.
namespace peri::rookery {
constexpr int brood=4,hz=20;
constexpr float tau=6.28318530718f,step=1.f/hz,g=9.81f;
struct P {
    float x=0,y=0,z=0;
    P operator+(P b)const{return {x+b.x,y+b.y,z+b.z};}
    P operator-(P b)const{return {x-b.x,y-b.y,z-b.z};}
    P operator*(float f)const{return {x*f,y*f,z*f};}
};
inline float dot(P a,P b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline P cross(P a,P b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline float length(P a){return std::sqrt(dot(a,a));}
inline P unit(P a){return a*(1.f/std::max(.0001f,length(a)));}
inline float cap(float f){return std::clamp(f,0.f,1.f);}
inline float ease(float f){f=cap(f);return f*f*(3-2*f);}
inline P mix(P a,P b,float u){return a+(b-a)*u;}
constexpr P sky{0,1,0};
struct Roost {P stem,nest;float cross,sway;P ties[2]{};float aridity=0;};
struct Site {
    double origin[3];
    P across,up,along;
    float rx,rz,slope,crossSlope,clearance,climb,descent;
    int hand,offset,seconds;
    Roost bough[brood];
    // Periodic cubic guide heights above the underlying air column.
    // The pilot differentiates the curve for its acceleration demand.
    // A linear lookup would kick the wings every time it passed a knot.
    static constexpr int knots=20;
    float crown[knots]{};
    float cruise(float angle)const{
        float x=angle*(knots/tau),k=std::floor(x),f=x-k,g=1.f-f;
        int i=int(k)%knots;
        if(i<0)i+=knots;
        float a=crown[(i+knots-1)%knots],b=crown[i];
        float c=crown[(i+1)%knots],d=crown[(i+2)%knots];
        float lift=a*g*g*g+b*(4.f-3.f*f*f*(2.f-f))+c*(4.f-3.f*g*g*(2.f-g))+d*f*f*f;
        return clearance+lift*(1.f/6.f);
    }
    P world(P p)const{return across*p.x+up*p.y+along*p.z;}
};
// Home ranges and preferred landing sectors for the river colonies.
// The ground survey resolves supports and seats before the first flight.
inline constexpr Site sites[]={
    {
        {-4608064.14764134,-303349.71714274,8878880.59455386},
        {-0.3549094f,-0.9097774f,-0.2152774f},{-0.4604313f,-0.0303128f,0.8871776f},{-0.8136598f,0.4139882f,-0.4081317f},
        23.0000f,22.0000f,-.1560f,0.f,1.52f,3.76f,9.200f,1,16,46,{
            {{-11.5805970f,-7.2660260f,-10.3790842f},{-11.5805970f,-5.0132276f,-10.3790842f},-0.0507362f,-0.0207577f}, // 529556702
            {{-22.9619105f,-6.8430821f,-15.5556107f},{-22.9619105f,-4.9137571f,-15.5556107f},0.0338946f,-0.0286572f}, // 1632119075
            {{-31.2333927f,-10.2976793f,-2.3304219f},{-31.2333927f,-8.4596353f,-2.3304219f},0.0358942f,0.0239404f}, // 3457640628
            {{-28.4034537f,-17.1035385f,17.6381368f},{-28.4034537f,-15.2276837f,17.6381368f},-0.0441445f,0.0024007f}, // 3367705384
        }
    },
    {
        {-4607997.92256821,-303756.44147727,8878902.69460337},
        {-0.6205838f,-0.7036058f,-0.3461425f},{-0.4604251f,-0.0303553f,0.8871794f},{-0.6347318f,0.7099419f,-0.3051197f},
        17.4000f,24.0000f,0.0130f,.092f,3.54f,4.42f,-5.000f,-1,42,42,{
            {{17.1182618f,-5.3837777f,-22.3219044f},{17.1182618f,-2.9430027f,-22.3219044f},0.0198300f,0.0567434f}, // 2962953357
            {{24.5231574f,-3.2855699f,-17.8454674f},{24.5231574f,-0.0271570f,-17.8454674f},-0.0278980f,-0.0493128f}, // 1643681756
            {{23.1472459f,-8.3091402f,2.3478842f},{23.1472459f,-6.2640647f,2.3478842f},0.0440974f,-0.0177844f}, // 3964170577
            {{26.6405638f,-7.3864414f,12.9779885f},{26.6405638f,-4.4789228f,12.9779885f},0.0339039f,-0.0366486f}, // 1248241662
        }
    },
    {
        {-5570309.10230847,4715232.15631568,6849461.30271063},
        {-0.8095909f,-0.1224938f,-0.5740713f},{-0.5565398f,0.4711004f,0.6843448f},{0.1866172f,0.8735329f,-0.4495712f},
        19.0000f,23.0000f,-.2240f,-.076f,2.98f,4.57f,0.600f,-1,25,44,{
            {{4.7959525f,-1.5362378f,-30.8455420f},{4.7959525f,1.0337466f,-30.8455420f},-0.0224958f,-0.0576590f}, // 441418196
            {{13.4546990f,-4.0329839f,-24.5036418f},{13.4546990f,-1.8977057f,-24.5036418f},0.0221073f,-0.0448621f}, // 3049897441
            {{8.1071957f,-8.8604053f,-17.0361549f},{8.1071957f,-6.8923677f,-17.0361549f},-0.0314628f,0.0052827f}, // 1285566455
            {{17.6276599f,-10.0806328f,-0.3142630f},{17.6276599f,-8.2632097f,-0.3142630f},-0.0277105f,0.0306614f}, // 2244188034
        }
    },
    {
        {-5402315.25707429,5823138.39980245,6090843.32231533},
        {0.7343397f,-0.0281060f,0.6782000f},{-0.5397096f,0.5817623f,0.6084949f},{-0.4116536f,-0.8128731f,0.4120421f},
        18.3000f,22.0000f,-.2390f,-.046f,2.73f,5.95f,0.000f,1,6,43,{
            {{-24.1336723f,-14.9481997f,-7.6728559f},{-24.1336723f,-13.3985588f,-7.6728559f},-0.0240513f,-0.0254667f}, // 546675442
            {{-38.7656476f,-2.7215043f,4.7264588f},{-38.7656476f,0.0842278f,4.7264588f},-0.0363704f,-0.0312830f}, // 839513517
            {{-30.3586694f,-17.0176230f,9.1855156f},{-30.3586694f,-15.2271004f,9.1855156f},0.0190697f,-0.0358346f}, // 3548469150
            {{-28.0626333f,-20.8761917f,14.5803844f},{-28.0626333f,-16.8366682f,14.5803844f},0.0423853f,0.0264561f}, // 1528823374
        }
    }
};
struct Breeze {
    P to;
    float moisture;
    bool operator==(const Breeze& a)const{
        return to.x==a.to.x&&to.y==a.to.y&&to.z==a.to.z&&moisture==a.moisture;
    }
};
inline Breeze localWind(const Site& s,float u,float v,float w,float vapor){
    // Shelter over a rough canopy, followed by a smooth saturation in
    // high winds. The vertical component has its own atmospheric scale.
    P east=unit(cross(sky,s.up)),north=cross(s.up,east);
    P flow=(east*u+north*v)*(.23f/std::sqrt(1.f+.0064f*(u*u+v*v)));
    return {{dot(flow,s.across),w*.48f/std::sqrt(1.f+.161f*w*w),dot(flow,s.along)},vapor};
}
struct State {
    P p,v;
    float bank=0,phase=0,power=0,spread=0;
};
using Flock=std::array<State,brood>;
inline State blend(const State& a,const State& b,float w){
    return {mix(a.p,b.p,w),mix(a.v,b.v,w),a.bank+(b.bank-a.bank)*w,
            a.phase+(b.phase-a.phase)*w,a.power+(b.power-a.power)*w,
            a.spread+(b.spread-a.spread)*w};
}
inline P hermite(P a,P b,P v,P w,float x,float dt){
    return mix(a,b,x*x*(3-2*x))+(v*(1-x)-w*x)*(dt*x*(1-x));
}
inline P derivative(P a,P b,P v,P w,float x,float dt){
    return (b-a)*((6.f/dt)*x*(1-x))+v*(1-x)*(1-3*x)+w*x*(3*x-2);
}
struct Clock {
    int cycle; float tick;
    Clock(const Site& site,double time){
        int period=site.seconds+4;
        double t=double(time)+site.offset;
        cycle=int(std::floor(t/period));
        tick=float((t-double(cycle)*period)*hz);
    }
};
inline uint32_t avalanche(uint32_t s){
    s^=s>>16;s*=0x7feb352du;s^=s>>15;s*=0x846ca68bu;return s^(s>>16);
}
struct Pilot {
    P nest,wind;
    float bearing,phase,member,drift,omega,period,wingLoading;
    float launch,arrive;
    int index;
    static constexpr int leap=21,brake=32;
    void configure(const Site& s,Breeze air,int cycle,int bird){
        index=bird;
        launch=.15f+.95f*bird;
        arrive=launch+s.seconds;
        nest=s.bough[bird].nest;
        wind=air.to;
        bearing=std::atan2(nest.z/s.rz,nest.x/s.rx);
        uint32_t seed=avalanche(uint32_t(cycle)*304571u+s.offset*19451u);
        phase=(seed>>8)*(tau/16777216.f);
        member=1.14f*bird+phase;
        drift=.143f*std::sin(member+1.81f);
        period=float(s.seconds)-.5f*(leap+brake)*step;
        omega=3*tau*s.hand/period;
        // Variable projected area per unit mass, times half air density.
        wingLoading=.314f+.017f*std::sin(member*.93f);
    }
    P heading(const Site& s)const{
        return unit(P{-s.rx*std::sin(bearing),0,s.rz*std::cos(bearing)}*float(s.hand));
    }
    // Preferred sector in a rising, drifting air column. This is a soft
    // navigation objective. The integrated velocities, neighbours and lift
    // determine the actual route, including departures from the sector.
    P marker(const Site& s,float t)const{
        float d=std::min(t,period-t);
        float free=1.f-std::exp(-.108f*d*d);
        float age=omega*t;
        float angle=bearing+age+free*(.099f*std::sin(.74f*age+phase)+drift);
        float radius=1.f+.122f*std::sin(1.37f*age+member)+.076f*std::cos(2.6f*age+phase);
        P arc{s.rx*radius*std::cos(angle),0,s.rz*radius*std::sin(angle)};
        arc.y=arc.z*s.slope+2.36f*std::sin(.851f*age+member)+1.2f*std::cos(1.83f*age+phase);
        arc=arc+wind*(1.16f+.33f*std::sin(age*.57f));
        P tangent{-s.rx*std::sin(bearing),0,s.rz*std::cos(bearing)};
        P rest=nest+tangent*(t<=period*.5f?age:age-omega*period);
        // Breach the upper foliage with a powered climb. Flare over the
        // same canopy on the approach, before folding at the roost.
        float rise=s.climb*d*std::exp(-.106f*d*d);
        // Trade acquired height for forward speed on the leeward side.
        // Steer back up over the sheltered timber at the roost.
        float slope=s.descent<0.f?std::sin(angle)*std::sin(angle):.5f+.5f*std::cos(angle);
        float sink=std::abs(s.descent)*slope;
        return mix(rest,arc,free)+sky*(rise+free*(s.cruise(angle)+s.crossSlope*arc.x-sink));
    }
    P thermal(const Site& s,Breeze air,P p,float t)const{
        float x=(p.x-1.68f*wind.x-3.74f*std::sin(.35f*t+phase))/s.rx;
        float z=(p.z-1.68f*wind.z-5.22f*std::cos(.18f*t+phase))/s.rz;
        float core=std::exp(-1.12f*(x*x+z*z));
        float a=.171f*p.x+.063f*p.z+.92f*t+phase;
        float b=.049f*p.x-.21f*p.z-.66f*t;
        float thermal=(2.91f-1.07f*air.moisture)*core;
        return wind+P{.339f*std::cos(b)-.614f*z*core,thermal+.21f*std::sin(a-b),
                      .284f*std::sin(a)+.614f*x*core};
    }
    P flock(const Flock& before)const{
        const State& me=before[index];
        P force{};
        for(int i=0;i<brood;++i)if(i!=index){
            const auto& it=before[i];
            P dp=it.p-me.p,dv=it.v-me.v;
            float closing=cap(-dot(dp,dv)/(.45f+dot(dv,dv)));
            P near=dp+dv*closing;
            float safe=dot(near,near),radius=dot(dp,dp);
            float awareness=it.spread*cap(1.f-radius*(1.f/1300));
            float avoid=cap(1.f-safe*(1.f/43));
            force=force+(dp*.015f+dv*.074f)*awareness-
                  near*(avoid*avoid*2.41f/std::sqrt(.64f+safe));
        }
        return force;
    }
    State fly(const Site& s,Breeze air,const Flock& before,float t,float age)const{
        auto q=before[index];
        P target=marker(s,age);
        P back=marker(s,age-.095f),front=marker(s,age+.095f);
        P goalVelocity=(front-back)*(1.f/.19f);
        P turn=(back+front-target*2.f)*(1.f/(.095f*.095f));
        P guide=turn+(target-q.p)*.911f+(goalVelocity-q.v)*1.71f+flock(before);
        guide.y+=.67f*(target.y-q.p.y)+.41f*(goalVelocity.y-q.v.y);
        P local=thermal(s,air,q.p,t);
        P relative=q.v-local;
        float speed=std::max(.01f,length(relative));
        P forward=relative*(1.f/speed);
        P right=unit(cross(sky,forward)),normal=cross(forward,right);
        P demand=guide+sky*g;
        float tilt=std::atan2(dot(demand,right),std::max(3.f,dot(demand,normal)));
        float delta=std::clamp(tilt,-.986f,.986f)-q.bank;
        q.bank+=step*std::clamp(6.6f*delta,-2.61f,2.61f);
        P lift=normal*std::cos(q.bank)+right*std::sin(q.bank);
        float pressure=wingLoading*speed*speed;
        float cl=std::clamp(dot(demand,lift)/std::max(pressure,.01f),.058f,1.58f);
        float drag=pressure*(.026f+.058f*cl*cl);
        float energy=dot(demand,forward)+drag;
        float burst=std::clamp(energy,0.f,6.21f);
        float braking=std::clamp(-energy,0.f,.261f*pressure);
        P force=lift*(cl*pressure)+forward*(burst-drag-braking)-sky*g;
        q.p=q.p+q.v*step+force*(.5f*step*step);
        q.v=q.v+force*step;
        float stroke=cap((burst-.31f)*.443f+.22f*std::sin(3.91f*t+member));
        q.power+=(stroke-q.power)*(.185f+.18f*stroke);
        q.spread=1;
        return q;
    }
    State advance(const Site& s,Breeze air,const Flock& before,const State& capture,int tick)const{
        int elapsed=tick-int(std::round(launch*hz)),remaining=hz*s.seconds-elapsed;
        State q=before[index];
        float phase=member+elapsed*step*(2.27f+.117f*std::cos(member))*tau;
        if(elapsed<=0||remaining<=0)return {nest,{},0,phase,0,0};
        if(elapsed<=leap){
            float x=float(elapsed)/leap,dt=step*leap;
            P to=marker(s,.5f*dt),speed=(marker(s,.5f*dt+.05f)-marker(s,.5f*dt-.05f))*10.f;
            q.p=hermite(nest,to,{},speed,x,dt);
            q.v=derivative(nest,to,{},speed,x,dt);
            q.spread=ease(x*2.41f);q.power=q.spread;
        }else if(remaining<brake){
            float x=1.f-float(remaining)/brake,dt=step*brake;
            q.p=hermite(capture.p,nest,capture.v,{},x,dt);
            q.v=derivative(capture.p,nest,capture.v,{},x,dt);
            q.bank=capture.bank*(1-ease(x));
            q.spread=ease((1-x)*2.65f);
            q.power=(capture.power+(1-capture.power)*ease(2*x))*q.spread;
        }else{
            float time=(tick-1)*step,age=(elapsed-1-.5f*leap)*step;
            q=fly(s,air,before,time,age);
        }
        // Every wing pair has its own oscillator, including a weak beat
        // during glides. Amplitude, not phase, responds to required power.
        q.phase=phase;
        return q;
    }
};
struct Circuit {
    Breeze air;
    int cycle;
    std::vector<Flock> points;
    Circuit(const Site& s,Breeze air,int cycle):air(air),cycle(cycle),points((s.seconds+4)*hz+1){
        Pilot pilots[brood];Flock capture{};
        for(int i=0;i<brood;i++){
            pilots[i].configure(s,air,cycle,i);
            points[0][i]={pilots[i].nest,{}};
        }
        for(int k=1;k<int(points.size());k++){
            for(int i=0;i<brood;i++){
                auto& pilot=pilots[i];
                auto& q=points[k][i];
                q=pilot.advance(s,air,points[k-1],capture[i],k);
                if(k==int(std::round(pilot.arrive*hz))-Pilot::brake)capture[i]=q;
            }
        }
    }
    Flock at(float tick)const{
        int k=std::clamp(int(tick),0,int(points.size())-2);
        float w=cap(tick-k);
        Flock poses;
        for(int i=0;i<brood;++i){
            auto& a=points[k][i];auto& b=points[k+1][i];
            auto& p=poses[i];p=blend(a,b,w);
            p.p=hermite(a.p,b.p,a.v,b.v,w,step);
            p.v=derivative(a.p,b.p,a.v,b.v,w,step);
        }
        return poses;
    }
};
// A flock's launch time and roost remain fixed while the shared pressure
// field changes. Solve the two surrounding wind states once each. Smooth
// interpolation includes displacement of the weather-conditioned orbit
// in the velocity, so neighbours observe the same heading during a gust.
struct House {
    std::mutex guard;
    std::unique_ptr<Circuit> routes[3];
    unsigned next=0;
    Flock read(const Site& site,Clock time,Breeze air){
        for(auto& c:routes)if(c&&c->cycle==time.cycle&&c->air==air)return c->at(time.tick);
        auto& c=routes[next++%3];
        c=std::make_unique<Circuit>(site,air,time.cycle);
        return c->at(time.tick);
    }
    static Flock sample(int siteId,double time,Breeze oldWind,Breeze wind,float fraction,float rate,const Site& site){
        static House colonies[std::size(sites)];
        House& colony=colonies[siteId];
        Clock clock(site,time);
        std::lock_guard<std::mutex> hold(colony.guard);
        if(fraction>=1.f||wind==oldWind)return colony.read(site,clock,wind);
        auto a=colony.read(site,clock,oldWind);
        if(fraction<=0.f)return a;
        auto b=colony.read(site,clock,wind);
        float f=ease(fraction);
        float velocity=6.f*fraction*(1.f-fraction)*rate;
        for(int i=0;i<brood;i++){
            P drift=(b[i].p-a[i].p)*velocity;
            a[i]=blend(a[i],b[i],f);
            a[i].v=a[i].v+drift;
        }
        return a;
    }
};
} // namespace peri::rookery
