#pragma once
#include "transit.hpp"
namespace sol {
// Local following is evaluated from one common, immutable position set.
// Acceleration follows the Intelligent Driver Model with a separate hard
// headway constraint at red signals, merges and blocked downstream links.
struct Traffic {
    const Network& net;
    Random rng;
    struct Car {
        Kind kind;
        Key k,last,next,id;
        float length,target,s,v,move,hold=0,distance=0;
        bool pledged=false,delivery=false;
        Key follows=none;
    };
    struct Block {Key first=none,last=none;};
    struct Gate {Key owner=none;int until=0;};
    std::vector<Car> fleet;
    std::vector<Key> sorted;
    std::vector<Block> blocks;
    std::vector<Gate> gates;
    std::vector<float> positions;
    int turns=0,parcels=0;
    Traffic(const Network& map,unsigned seed):net(map),rng{seed},blocks(map.road.size()),gates(map.out.size()){
        auto roads=net.motor;
        for(int i=int(roads.size())-1;i>0;--i)std::swap(roads[i],roads[rng.index(i+1)]);
        // Begin on distinct directed roads, not at a pile of spawn points.
        for(auto k:roads){
            auto& w=net.road[k];
            if(w.length<58||fleet.size()>=586)continue;
            unsigned id=unsigned(fleet.size());
            float z=rng.u();
            Kind type=z<.15f?Kind::Bus:z<.38f?Kind::Freight:Kind::Van;
            float body=type==Kind::Van?4.8f:type==Kind::Bus?12.f:9.f;
            float v=type==Kind::Bus?.93f:type==Kind::Freight?.87f:1;
            fleet.push_back({type,k,none,net.chooseMotor(k,rng),id,body,v*(.88f+.12f*rng.u()),
                18+rng.u()*(w.length-36),v*(3+rng.u()*2),0});
            sorted.push_back(id);
        }
    }
    bool green(const Way& w,int clock)const{
        if(net.out[w.b].size()<=2)return true;
        const Point pos=net.plan.stops[w.b].p;
        // Nearby junctions share a signal clock. A short clearance phase
        // belongs to neither direction of motor traffic.
        int offset=int(std::abs(pos.x*.069f+pos.z*.077f))*8;
        int phase=(clock+offset)%384;
        if(std::abs(w.tangent.x)<std::abs(w.tangent.z))phase=(phase+192)%384;
        return phase<161;
    }
    void advance(int clock,Census& stats){
        std::fill(blocks.begin(),blocks.end(),Block{});
        std::sort(sorted.begin(),sorted.end(),[&](Key a,Key b){
            auto& x=fleet[a];auto& y=fleet[b];return std::tie(x.k,x.s,x.id)<std::tie(y.k,y.s,y.id);
        });
        for(auto id:sorted){
            Car& c=fleet[id];auto& b=blocks[c.k];
            c.follows=none;
            if(b.last!=none)fleet[b.last].follows=id;
            else b.first=id;
            b.last=id;
        }
        stats.signals=0;
        for(Key id:sorted){
            Car& c=fleet[id];const auto& w=net.road[c.k];const auto& out=net.road[c.next];
            float desired=w.limit*c.target;
            float gap=1.e6f,aheadV=0;
            const float lengthLeft=w.length-c.s;
            auto leader=[&](Key index,float extra){
                if(index==none)return;
                auto& b=fleet[index];
                float d=extra+b.s-c.s-.5f*(c.length+b.length);
                if(d<gap){gap=d;aheadV=b.v;}
            };
            leader(c.follows,0);
            if(c.follows==none)leader(blocks[c.next].first,w.length);
            auto& gate=gates[w.b];
            float bumper=lengthLeft-.5f*c.length;
            float turn=dot(w.tangent,out.tangent);
            if(turn<.76f)desired=std::min(desired,std::sqrt(9.f+3.1f*std::max(0.f,bumper-6)));
            if(!c.pledged&&bumper<22.f){
                bool clear=gate.owner==id||gate.owner==none||gate.until<clock;
                bool room=blocks[c.next].first==none||fleet[blocks[c.next].first].s>c.length+9.f;
                if(clear&&room&&c.follows==none&&green(w,clock)&&bumper<12.5f&&c.hold<=0){
                    c.pledged=true;
                    gate={id,clock+step(18)};
                }else if(!clear||!room||!green(w,clock)||c.follows!=none){
                    gap=std::min(gap,bumper-4.1f);
                    aheadV=0;++stats.signals;
                }
            }
            float stop=w.length*.56f;
            if(c.delivery&&c.s<stop+.6f){
                if(c.s>stop-2.4f&&c.v<.46f){
                    c.hold=c.kind==Kind::Bus?5+9*rng.u():12+22*rng.u();
                    c.delivery=false;++parcels;
                }else if(stop-c.s<gap){gap=stop-c.s; aheadV=0;}
            }
            c.hold=std::max(0.f,c.hold-tick);
            const float a=c.kind==Kind::Van?1.67f:1.04f,b=2.06f;
            float safe=1.84f+std::max(0.f,1.22f*c.v+c.v*(c.v-aheadV)/(2*std::sqrt(a*b)));
            float braking=safe/std::max(.03f,gap);
            float target=c.v/desired;
            float accel=a*(1.f-target*target*target*target-braking*braking);
            float speed=std::max(0.f,c.v+tick*bound(accel,-6.8f,a));
            c.move=c.hold>0?0:std::min(speed,std::max(0.f,(gap-.56f)/tick));
        }
        stats.stopped=0;
        for(auto& c:fleet){
            c.v=c.move;c.s+=tick*c.v;c.distance+=tick*c.v;
            if(c.v<.15f)++stats.stopped;
            const auto& w=net.road[c.k];
            if(c.s>=w.length){
                ++turns;
                gates[w.b].until=clock+step((c.length*.5f+6.f)/std::max(2.f,c.v));
                c.s-=w.length;c.last=c.k;c.k=c.next;c.next=net.chooseMotor(c.k,rng);
                c.pledged=false;
                c.delivery=c.kind==Kind::Bus?rng.u()<.28f:
                    net.plan.stops[net.road[c.k].a].role==Role::Depot&&rng.u()<.25f;
            }
        }
        stats.road=fleet.size();
    }
    template<class Book> void keep(Book& b){b(rng,fleet,sorted,gates,turns,parcels);}
    void append(std::vector<Stamp>& out)const{
        for(auto& c:fleet){
            float offset=1.935f;
            const auto& lane=net.road[c.k];
            if(lane.length>20)offset+=.06f*std::sin(.035f*c.s+c.id);
            auto h=net.place(c.k,c.s,offset,c.last,c.next);
            float t=std::min(c.s,lane.length-c.s);
            if((t==c.s?c.last:c.next)==(c.k^1)&&t<6.f){
                // Terminal loop. A semicycle in the forecourt returns
                // the car to the opposite side of the centre line.
                float turn=(6.f-t)*.261799388f;
                h.p=lane.p+lane.tangent*(t==c.s?6.f-offset*std::sin(turn):lane.length-6.f+offset*std::sin(turn))+
                    lane.right*(offset*std::cos(turn));
                h.f=lane.tangent*std::cos(turn)+lane.right*((t==c.s?1.f:-1.f)*std::sin(turn));
            }
            out.push_back(traffic::encode(c.id+1,c.kind,c.hold>0?Action::Board:Action::Travel,
                h.p,h.f,c.v,c.distance*.422f,bound(c.hold/9),c.k));
        }
    }
};
}
