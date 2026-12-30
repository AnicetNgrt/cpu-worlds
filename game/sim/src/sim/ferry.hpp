#pragma once
#include "transit.hpp"
namespace sol {
// Two double-ended hulls use the surveyed deep-water approach, then
// take opposite sides of the open-water turning loop. Speeds are in m/s.
struct Sound {
    const Network& net;
    struct Leg {Key lane;float at,length,v0,v1,duration;};
    std::vector<Leg> route;
    double seconds=0;
    float length=0;
    constexpr static float berth=71.f;
    explicit Sound(const Network& n):net(n){
        Key start=none;
        for(Key i=0;i<n.out.size();++i)
            if(n.plan.stops[i].role==Role::Pier&&n.plan.stops[i].modes&Sea){start=i;break;}
        if(start==none)return;
        Key prev=none,at=start;
        for(int j=0;j<90;++j){
            auto it=std::find_if(n.out[at].begin(),n.out[at].end(),[&](Key k){
                return n.road[k].m==Sea&&n.road[k].b!=prev;
            });
            if(it==n.out[at].end())throw std::runtime_error("Disconnected ferry");
            Key k=*it;const auto& w=n.road[k];
            route.push_back({k,length,w.length,0,0,0});length+=w.length;
            prev=at;at=w.b;
            if(n.plan.stops[at].role==Role::Pier)break;
        }
        if(route.size()<2||at==start||n.plan.stops[at].role!=Role::Pier)throw std::runtime_error("Missing ferry berth");
        for(unsigned j=0;j<route.size();++j){
            auto& leg=route[j];
            if(j)leg.v0=route[j-1].v1;
            if(j+1<route.size())leg.v1=.956f*std::min(n.road[leg.lane].limit,n.road[route[j+1].lane].limit);
            leg.duration=2*leg.length/(leg.v0+leg.v1);
            seconds+=leg.duration;
        }
    }
    Network::At point(float s,bool inbound)const{
        int i=int(route.size())-1;
        while(i>0&&s<route[i].at)--i;
        const auto& l=route[i];auto& w=net.road[l.lane];
        float offset=(inbound?-1.f:1.f)*18.4f*smooth((std::min(s,length-s)-2100.f)/1200.f);
        float a=bound(s-l.at,0,w.length);
        Point p=w.p+w.tangent*a+w.right*offset;
        Point f=w.tangent;
        bool first=a<w.length*.5f;
        int j=first?i-1:i+1;
        if(j>=0&&j<int(route.size())){
            const auto& old=net.road[route[j].lane];
            const auto& x=first?old:w;const auto& y=first?w:old;
            float k=std::min({72.f,.28f*x.length,.28f*y.length});
            float h=first?a:a-w.length;
            if(std::abs(h)<k){
                float t=.5f+h/(2*k);
                Point o=y.p;
                Point u=o-x.tangent*k+x.right*offset;
                Point v=o+(x.right+y.right)*(offset/(1+dot(x.right,y.right)));
                Point q=o+y.tangent*k+y.right*offset;
                p=u*((1-t)*(1-t))+v*(2*t*(1-t))+q*(t*t);
                f=normal((v-u)*(1-t)+(q-v)*t);
            }
        }
        return {p,f};
    }
    void append(std::vector<Stamp>& out,double now)const{
        if(route.empty())return;
        double span=seconds+berth;
        for(int ship=0;ship<2;++ship){
            double t=std::fmod(now-1340+ship*span+100*span,2*span);
            bool inbound=t>=span;
            if(inbound)t-=span;
            bool moored=t<berth;
            t=std::max(0.,t-berth);
            // The reversed ship traverses the same speed curve backwards.
            if(inbound)t=seconds-t;
            const Leg* leg=&route[0];
            for(auto& q:route){
                leg=&q;
                if(t<=q.duration)break;
                t-=q.duration;
            }
            float u=bound(float(t/leg->duration));
            float v=leg->v0+(leg->v1-leg->v0)*u;
            float s=leg->at+(v+leg->v0)*(.5f*leg->duration*u);
            auto pose=point(bound(s,0,length),inbound);
            out.push_back(traffic::encode(16384+ship,Kind::Ferry,moored?Action::Board:Action::Travel,
                pose.p,pose.f,moored?0:v,0,s/length,leg->lane));
        }
    }
};
}
