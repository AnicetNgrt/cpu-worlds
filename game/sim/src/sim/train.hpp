#pragma once
#include "transit.hpp"
namespace sol {
// Analytic constant-acceleration timetables. Each rail corridor has a
// separate set of cars, with two offset tracks and single-track crossovers.
// Passenger transfers are processed at platform stops in the agent model.
struct Run {
    float a,b,departure,duration,ramp,top;
    int start,end;
};
struct Service {
    const Network& net;
    const RailLine& line;
    std::vector<Run> runs;
    float period=0;
    int fleet=0;
    static constexpr float acceleration=.92f;
    Service(const Network& n,const RailLine& l):net(n),line(l){
        for(int dir:{1,-1}){
            int last=dir==1?0:int(l.nodes.size()-1);
            for(int i=last+dir;i>=0&&i<int(l.nodes.size());i+=dir){
                const auto& s=n.plan.stops[l.nodes[i]];
                if(i!=0&&i!=int(l.nodes.size()-1)&&s.role!=Role::Platform)continue;
                float a=l.distance[last],b=l.distance[i];
                float length=std::abs(a-b);
                float top=std::min(14.f,std::sqrt(length*acceleration));
                float ramp=top/acceleration;
                float duration=length/top+ramp;
                period+=n.plan.stops[l.nodes[last]].role==Role::Platform?13.f:7.f;
                runs.push_back({a,b,period,duration,ramp,top,last,i});
                period+=duration;last=i;
            }
        }
        fleet=std::max(2,int(period/77.f));
    }
    struct State { Stamp stamp; Key station,exit,platform; float dwell; };
    State at(double time,int car,unsigned id)const{
        float t=std::fmod(time+double(car)*period/fleet,period);
        if(t<0)t+=period;
        const Run* r=&runs.back();
        for(const auto& item:runs)if(t<item.departure+item.duration){r=&item;break;}
        bool returning=r->a>r->b;
        float z=bound(t-r->departure,0,r->duration),left=r->duration-z;
        float speed=acceleration*std::min({z,left,r->ramp});
        float covered=z<r->ramp?.5f*acceleration*z*z:left<r->ramp?
            std::abs(r->a-r->b)-.5f*acceleration*left*left:r->top*(z-r->ramp*.5f);
        float s=returning?r->a-covered:r->a+covered;
        int j=int(std::upper_bound(line.distance.begin(),line.distance.end(),s)-line.distance.begin())-1;
        j=std::clamp(j,0,int(line.forward.size()-1));
        Key k=line.forward[j];
        const Way& w=net.road[k];
        float offset=1.66f*smooth(std::min(s,line.distance.back()-s)/48.f);
        auto pose=net.place(k,bound(s-line.distance[j],0,w.length),returning?-offset:offset,
                            j?line.forward[j-1]:none,j+1<int(line.forward.size())?line.forward[j+1]:none);
        Key station=t<r->departure?line.nodes[r->start]:none;
        Key next=returning?line.forward[r->start-1]^1:line.forward[r->start];
        float dwell=std::max(0.f,r->departure-t);
        // Bidirectional rolling stock stays facing the same end at a reversal.
        auto stamp=traffic::encode(id,Kind::Tram,station!=none?Action::Board:Action::Travel,
             pose.p,pose.f,speed,s*.39f,dwell/13.f,k);
        return {stamp,station,next,line.nodes[r->end],dwell};
    }
};
}
