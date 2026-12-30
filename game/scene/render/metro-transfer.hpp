#pragma once
#include "metro.hpp"
#include <array>

namespace peri::metropolis::metro {
// A pair of independently reversible trains. The service clock is the
// very same sequential draw used to set links[i].phase in Transit.
// Access it directly so another camera or crop cannot change the riders.
struct Transfer {
    static constexpr double pi=3.14159265358979323846;
    static constexpr double row=.414,carBase=.2795;
    static constexpr double edge=2.867,back=4.72,slope=6.14,extra=.54;
    static constexpr double waiting=2.373,stand=-.518,offset=.979;
    // Reserve the inner half of each open portal for another person
    // travelling in the opposite direction. Both are clear of the seal.
    static constexpr double gate=2.49,passing=.326;
    double trip,dwell,stop,run,half;
    static double clock(uint32_t seed,unsigned lane,double seconds,double trip){
        plan::Draw schedule{uint64_t(seed)+uint64_t(lane)*0x9e3779b97f4a7c15ull};
        return seconds+schedule.u()*trip;
    }
    explicit Transfer(const Link& g):trip(g.trip()),dwell(g.stopSeconds),
        stop(g.stopAt),run(g.run),half(.5*g.vehicle){}
    Transfer(double period,double hold,double stopAt,double length,double car):
        trip(period),dwell(hold),stop(stopAt),run(length),half(car*.5){}
    struct Person {
        int token;
        double along,across,bearing,metres,speed;
    };
    struct Stride {double distance,speed;};
    static Stride walk(double t,double duration,double distance){
        // A trapezoidal speed history with an exact distance integral.
        // Both soles return to rest before the next turn.
        double u=std::clamp(t/duration,0.,1.);
        constexpr double h=.21;
        double a=std::min(u,1.-u);
        double d=(a<h?a*a/(2.*h):a-h*.5)/(1.-h);
        return {distance*(u<.5?d:1.-d),distance*std::min(1.,a/h)/(duration*(1.-h))};
    }
    static double turn(double t,double begin,double duration){
        double w=std::clamp((t-begin)/duration,0.,1.);
        return w*w*(3.-2.*w);
    }
    // A turn is completed on the platform or in the vestibule. Each
    // straight then follows the new heading. These same stages drive
    // both the trajectory and its foot contacts.
    struct Stage {
        double start,duration,metres;
        int quarters,cycles;
        Stride motion(double t)const{return walk(t-start,duration,metres);}
        double angle(double t)const{return quarters*turn(t,start,duration);}
    };
    std::array<Stage,6> leaving()const{
        return {{{.016,1.103,0.,-2,2}, {1.28,2.38,waiting-stand,0,3},
                 {3.69,.46,0.,1,1},    {4.18,.99,offset,0,2},
                 {5.23,1.44,0.,-2,2},  {dwell+1.,2.46,2*offset,0,3}}};
    }
    std::array<Stage,4> boarding()const{
        double at=dwell-4.81;
        return {{{at-1.6,1.49,0.,2,2}, {at,.975,offset,0,2},
                 {at+1.,.47,0.,1,1},  {at+1.50,2.38,waiting-stand,0,3}}};
    }
    // At each door three identities circulate through the vehicle and
    // the two waiting areas. At a reversal the active passenger continues
    // as the arriving one while the other platform becomes the new queue.
    // Positions are always expressed on the inclined track, in metres.
    std::array<Person,3> at(double time,int car,int end,double vehicle)const{
        const auto n=int64_t(std::floor(time/trip));
        const double t=time-n*trip;
        const double side=car?1.:-1.;
        const bool returning=bool(n&1)^bool(car);
        const double origin=returning?run-stop:stop,far=run-origin;
        const double door=end*(half-gate+passing);
        const double base=side>0?0.:pi;
        const double spin=side*end*pi*.5;
        // Bearings are rotations about the train's normal from +X.
        auto person=[&](int i,double x,double z,double yaw,double dist=0.,double speed=0.){
            return Person{int((n+i)%3),door+x,side*z,base+yaw-pi*.5,dist,speed};
        };
        const auto exit=leaving();
        const auto entry=boarding();
        auto out=exit[1].motion(t),clear=exit[3].motion(t),queue=exit[5].motion(t);
        auto approach=entry[1].motion(t),enter=entry[3].motion(t);
        const double a=spin*(2.+exit[0].angle(t)+exit[2].angle(t)+exit[4].angle(t));
        const double b=spin*(-1.+entry[0].angle(t)+entry[2].angle(t));
        // The carried floor is the same interpolated car seen by the
        // camera. Even sub-centimetre errors at a sparse stop would be
        // a jump on changing roles. Hand off across the real threshold.
        auto support=[&](double z){
            double on=turn(z,.82,.64);
            return vehicle+(origin-vehicle)*on;
        };
        const double outZ=stand+out.distance,inZ=waiting-enter.distance;
        return {{
            person(2,support(outZ)+end*(clear.distance-queue.distance),outZ,a,
                   out.distance+clear.distance+queue.distance,out.speed+clear.speed+queue.speed),
            person(0,support(inZ)+end*(approach.distance-offset),inZ,b,
                   approach.distance+enter.distance,approach.speed+enter.speed),
            person(1,far-end*offset,waiting,-spin)
        }};
    }
    // Express each planted heel in the walking person's present frame.
    // The sample at contact is in track coordinates. It remains fixed
    // there until toe-off, independent of changes in speed and bearing.
    // Only the swing foot advances to the following contact.
    struct Stance {
        struct Foot {double x,z,yaw;};
        Foot sole[2]{{-.114,.061,0},{.114,.061,0}};
        double phase=.05,drive=0;
    };
    Stance steps(double clock,int car,int end,int role)const{
        Stance result;
        if(role==2)return result;
        const double t=clock-std::floor(clock/trip)*trip;
        const int spin=end*(car?1:-1);
        auto stride=[&](const Stage& stage){
            const double u=(t-stage.start)/stage.duration;
            if(u<0.||u>=1.)return false;
            const double cycles=stage.cycles,phase=.05+u*cycles;
            // Lead with the inside foot on a turn. Both toes then face
            // the new way before the next quarter turn starts.
            const bool pivot=stage.quarters!=0;
            const double lead=(pivot?stage.quarters*spin:spin)<0?.5:0.;
            result.phase=phase+lead-std::floor(phase+lead);
            auto now=stage.motion(t);
            result.drive=std::max(now.speed,.38*turn(std::min(u,1.-u)*cycles,0.,.26));
            auto anchor=[&](double beat){
                double f=std::clamp(std::floor(beat+.45),0.,cycles)/cycles;
                bool rest=beat<.5||beat>cycles-.5;
                if(!pivot&&!rest)f=(beat-.05)/cycles;
                double z=walk(f,1.,stage.metres).distance-now.distance;
                double yaw=spin*(stage.quarters*f-stage.angle(t))*pi*.5;
                return Stance::Foot{rest?.114:pivot?.158:.099,z+(rest?.061:pivot?.076:0.),yaw};
            };
            for(int i=0;i<2;++i){
                double foot=phase+i*.5+lead;
                double step=foot-std::floor(foot);
                double contact=phase-step+.3;
                auto a=anchor(contact);
                if(step>.6){
                    const auto b=anchor(contact+1.);
                    double f=turn(step,.6,.4);
                    a.x+=(b.x-a.x)*f;a.z+=(b.z-a.z)*f;a.yaw+=(b.yaw-a.yaw)*f;
                }
                if(!i)a.x=-a.x;
                if(pivot){
                    double c=std::cos(a.yaw),s=std::sin(a.yaw);
                    a={c*a.x+s*a.z,c*a.z-s*a.x,a.yaw};
                }
                result.sole[i]=a;
            }
            return true;
        };
        if(role==0){for(auto stage:leaving())if(stride(stage))break;}
        else for(auto stage:boarding())if(stride(stage))break;
        return result;
    }
};
}
