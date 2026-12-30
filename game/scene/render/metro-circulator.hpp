#pragma once
#include "city-fabric.hpp"
#include <algorithm>
#include <array>
#include <cmath>

namespace peri::metropolis::metro {
// A local circulator on the two avenues. Each car visits all four
// approaches without crossing an opposing stream. At the outer stops it
// reverses on a bulb before the quay, and at the central junction each
// right turn has its own quadrant. All distances are deck metres.
struct Circulator {
    using Point=plan::Point;
    static constexpr double pi=plan::tau*.5;
    static constexpr double lane=2.43,bend=3.12,turn=1.94;
    static constexpr double lead=lane+bend,back=13.8;
    static constexpr double wheel=.826,tyre=.32;
    static constexpr double outer=4.35,inner=1.61;
    static constexpr double outTime=lane*outer/turn,inTime=bend*inner/turn;
    // Quintic Hermite curves match position, speed, heading and zero
    // acceleration at either straight. The wheels unwind smoothly before
    // the car gains speed again. Local y here points into the turn.
    struct Curve {double x,y,dx,dy,v,k;};
    static Curve curve(double t,bool outerStop){
        const double a=1.-t,b=outerStop?outer:inner;
        double s=t*t*t*(10.-t*(15.-6.*t)),d=30.*t*t*a*a,e=60.*t*a*(1.-2.*t);
        double p=b*t*(1.+3.*t)*a*a*a,q=-b*a*(1.+3.*a)*t*t*t;
        double dp=b*a*a*(1.+2.*t-15.*t*t),dq=b*t*t*(1.+2.*a-15.*a*a);
        double ep=-12.*b*t*a*(3.-5.*t),eq=12.*b*t*a*(3.-5.*a);
        double x=outerStop?p-q:s+p,y=outerStop?2.*s:s+q;
        double dx=outerStop?dp-dq:d+dp,dy=outerStop?2.*d:d+dq;
        double ex=outerStop?ep-eq:e+ep,ey=outerStop?2.*e:e+eq;
        double v=std::sqrt(dx*dx+dy*dy);
        return {x,y,dx/v,dy/v,v,(dx*ey-dy*ex)/(v*v*v)};
    }
    struct Distance {
        double body,left,right;
        Distance operator+(Distance d)const{return {body+d.body,left+d.left,right+d.right};}
        Distance operator*(double a)const{return {body*a,left*a,right*a};}
        Distance advance(double a)const{return {body+a,left+a,right+a};}
    };
    // Integrate travel at the left and right wheel centres. A front
    // wheel and the countersteered wheel behind it cover equal lengths.
    struct Rolling {
        static constexpr unsigned n=384;
        std::array<Distance,n+1> increments;
        Rolling(bool bulb,double axle){
            double radius=bulb?lane:bend;
            auto speed=[=](double t){
                auto q=curve(t,bulb);
                double v=q.v*radius,k=(bulb?-1.:1.)*q.k/radius;
                return Distance{v,v*std::hypot(1.+k*wheel,k*axle),
                                  v*std::hypot(1.-k*wheel,k*axle)};
            };
            increments[0]={};
            auto a=speed(0.);
            for(unsigned i=1;i<=n;++i){
                auto b=speed((i-.5)/n),c=speed(double(i)/n);
                increments[i]=increments[i-1]+(a+b*4.+c)*(1./(6.*n));
                a=c;
            }
        }
        Distance at(double t)const{
            auto u=std::clamp(t,0.,1.)*n;
            unsigned i=std::min(n-1,unsigned(u));
            return increments[i]*(i+1.-u)+increments[i+1]*(u-i);
        }
    };
    static const Rolling& arc(bool bulb,bool freight){
        static const Rolling out(true,1.288),in(false,1.288),goodsOut(true,1.773),goodsIn(false,1.773);
        return bulb?(freight?goodsOut:out):(freight?goodsIn:in);
    }
    struct Run {
        Point axis;
        double distance,span,ramp,speed,rate;
        unsigned road;
        struct PointOnRun {double at,v;};
        PointOnRun motion(double t)const{
            bool decel=t>.5*span;
            if(decel)t=span-t;
            double v=speed,d;
            if(t<ramp){
                double a=rate*t;
                v-=.5*(speed-turn)*(1.+std::cos(a));
                d=.5*((speed+turn)*t-(speed-turn)*std::sin(a)/rate);
            }else d=t*speed-.5*ramp*(speed-turn);
            return {decel?distance-d:d,v};
        }
        double seconds()const{return 2.*span+outTime+inTime;}
    };
    struct Pose {
        Point center,forward;
        double speed;
        Distance travelled;
        double curvature;
        unsigned road;
    };
    std::array<Run,4> arms;
    Point junction;
    double period=0.,length=0.,leadTime,height,bound=0.;
    unsigned number,first;
    explicit Circulator(const CityFabric& town,unsigned i){
        const auto& d=town.decks[i];
        first=d.firstStreet+8;
        const auto& a=town.streets[first];
        const auto& b=town.streets[first+1];
        auto u=(a.b-a.a)*(1./(a.b-a.a).length());
        junction=a.a+u*((b.a-a.a).dot(u));
        height=d.y+.017; // +19 mm wearing face less 2 mm tyre inset
        plan::Draw roll{town.islands[i].seed^0x9be625904c0314d7ull};
        for(unsigned j=0;j<4;++j){
            auto& g=arms[j];
            g.road=first+(j&1);g.axis=u;
            const auto& line=town.streets[g.road];
            double end=std::max((line.a-junction).dot(u),(line.b-junction).dot(u));
            bound=std::max(bound,end);
            g.distance=end-back-lead;
            // The shortest surveyed arm is 53 m.
            if(!(g.distance>14.)||!line.main)throw std::runtime_error("Missing avenue throat");
            double accel=roll.pick(1.38,1.66);
            g.speed=std::min(roll.pick(6.7,8.52),std::sqrt(turn*turn+2.*accel*g.distance/pi));
            g.ramp=(g.speed-turn)*pi/(2.*accel);
            g.rate=pi/g.ramp;
            g.span=(g.distance+(g.speed-turn)*g.ramp)/g.speed;
            period+=g.seconds();length+=2.*g.distance;u=u.right()*(-1.);
        }
        number=unsigned(std::clamp(int(period/roll.pick(20.,32.)+.5),5,24));
        leadTime=period*roll.u();
    }
    static constexpr unsigned name(unsigned deck,unsigned car){
        return 0x01000000u+(deck<<5)+car;
    }
    Pose travel(unsigned car,double seconds,bool freight)const{
        double age=seconds+leadTime+period*(double(car)/number);
        double circuits=std::floor(age/period);
        double t=age-circuits*period;
        const auto& out=arc(true,freight);const auto& in=arc(false,freight);
        auto pair=out.increments.back()+in.increments.back();
        auto travelled=(pair*4.).advance(length)*circuits;
        for(unsigned j=0;j<4;++j){
            auto& g=arms[j];
            if(t>=g.seconds()&&j<3){
                t-=g.seconds();
                travelled=(travelled+pair).advance(2.*g.distance);
                continue;
            }
            auto f=g.axis,r=f.right();
            if(t<g.span){
                auto m=g.motion(t);
                return {junction+f*(lead+m.at)+r*lane,f,m.v,travelled.advance(m.at),0.,g.road};
            }
            t-=g.span;travelled=travelled.advance(g.distance);
            if(t<outTime){
                double p=t/outTime;auto a=curve(p,true);
                return {junction+f*(lead+g.distance+lane*a.x)+r*(lane*(1.-a.y)),
                    f*a.dx-r*a.dy,turn*a.v/outer,travelled+out.at(p),-a.k/lane,g.road};
            }
            t-=outTime;travelled=travelled+out.increments.back();
            if(t<g.span){
                auto m=g.motion(t);
                return {junction+f*(lead+g.distance-m.at)-r*lane,f*(-1.),
                    m.v,travelled.advance(m.at),0.,g.road};
            }
            t-=g.span;travelled=travelled.advance(g.distance);
            double p=std::clamp(t/inTime,0.,1.);auto a=curve(p,false);
            return {junction+f*(lead-bend*a.x)-r*(lane+bend*a.y),f*(-a.dx)-r*a.dy,
                turn*a.v/inner,travelled+in.at(p),a.k/bend,p<.5?g.road:arms[(j+1)&3].road};
        }
        throw std::runtime_error("Missing avenue arm");
    }
};
inline const std::vector<Circulator>& circulators(int body){
    auto make=[](int world){
        const auto& town=fabric(world);
        std::vector<Circulator> routes;
        routes.reserve(town.decks.size());
        for(unsigned i=0;i<town.decks.size();++i)routes.emplace_back(town,i);
        return routes;
    };
    if(body==0){static const auto port=make(0);return port;}
    static const auto moon=make(2);
    return moon;
}
}
