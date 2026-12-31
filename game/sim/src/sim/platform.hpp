#pragma once
#include "transit.hpp"
#include <deque>
#include <array>
namespace sol {
// Passengers leave the path graph at street level. Transfer geometry uses
// the same right-handed track frame as the rolling stock and sill.
struct Concourse {
    static constexpr int limit=120;
    static constexpr float opening[6]={-10.17f,-6.06f,-1.84f,1.97f,6.08f,10.30f};
    enum Mode:unsigned char {Street,Under,Up,Spine,File,Line,Enter,Sill,Seated,Leaving,Clear,Across,Landing,Down,Back};
    struct Rider {
        Key bay=none,gate=none,slot=none,train=none;
        int due=0;
        Mode mode=Street;
    };
    struct FileQueue {
        int next=-1;
        std::deque<Key> waiting[2];
        template<class Book> void keep(Book& b){b(next,waiting[0],waiting[1]);}
    };
    struct Bay {
        Point o,along,outside;
        Key station,exit,street;
        float gate,height,streetSide,lip;
        std::array<FileQueue,6> doors{};
        int admitted=0;
        template<class Book> void keep(Book& b){for(auto& d:doors)b(d);b(admitted);}
        Point point(float s,float d,float h=0)const{return o+along*s+outside*d+Point{0,h,0};}
    };
    const Network& net;
    std::vector<Bay> bays;
    std::vector<Key> byLane,byLift,rank;
    unsigned long boarded=0,alighted=0,arrivals=0,moves=0,denied=0;
    float worstDoor=0,shortestDwell=99,maxMotion=0;
    unsigned longest=0,diversions=0;
    Concourse(const Network& n):net(n),byLane(n.road.size(),none),byLift(n.road.size(),none){
        for(const auto& line:net.rail){
            for(int j=1;j<int(line.nodes.size())-1;++j){
                auto station=line.nodes[j];
                if(net.plan.stops[station].role!=Role::Platform)continue;
                Point o=net.plan.stops[station].p;
                auto tangent=net.road[line.forward[j]].tangent;
                // Locate the actual shaft centre via the connected access walkway.
                Key id=station,prev=none,lift=none;
                for(int h=0;h<5;++h){
                    auto edge=std::find_if(net.out[id].begin(),net.out[id].end(),[&](Key k){
                        return net.road[k].m==Walk&&net.road[k].b!=prev;
                    });
                    if(edge==net.out[id].end())break;
                    const auto& w=net.road[*edge];prev=id;id=w.b;
                    if(w.lift){lift=*edge^1;break;}
                }
                if(lift==none)throw std::runtime_error("Unconnected lift");
                byLift[lift]=station;
                Point g=net.plan.stops[id].p-o;
                for(int k:{1,-1}){
                    Key edge=k>0?line.forward[j]:line.forward[j-1]^1;
                    Point normal=side(tangent)*k;
                    byLane[edge]=bays.size();
                    float d=dot(g,normal);
                    bays.push_back({o,tangent,normal,station,edge,id,dot(g,tangent),g.y,d,std::abs(d)});
                }
            }
        }
    }
    template<class Book> void keep(Book& b){
        b(bays,rank,boarded,alighted,arrivals,moves,denied,worstDoor,shortestDwell,maxMotion,longest,diversions);
    }
    template<class P> void enter(P& t,int clock){
        auto station=byLift[t.lane];
        if(station==none)return;
        Key k=net.to[t.goal][station];
        if(k>=byLane.size()||byLane[k]==none)return;
        auto& bay=bays[byLane[k]];
        // Reserve a physical place before departing the sidewalk. At six
        // people per file the tail still leaves a clear circulation aisle.
        // Route excess traffic through the pedestrian bridges instead.
        if(bay.admitted>=72){
            Key edge=net.foot[t.goal][bay.street];
            if(edge>=net.road.size()||net.road[edge].lift)throw std::runtime_error("No overflow route");
            t.foot=true;t.lane=edge;t.hold=0;t.s=0;
            ++diversions;
            return;
        }
        ++bay.admitted;
        auto& r=t.trip;r={};r.bay=byLane[k];r.mode=Under;
        t.hold=0;r.due=clock;
        ++arrivals;
    }
    // A single occupancy stream per door. First allow exiting passengers
    // through the centre. Two short files then alternate across the threshold.
    template<class P,class Cars> bool ride(P& t,Cars& wagons,int clock,Census& stats){
        auto& r=t.trip;
        auto& car=wagons.at(t.car);
        const auto& st=car.state;
        if(r.mode==Seated){
            if(st.station==none||st.station==car.former||byLane[st.exit]==none)return false;
            Key next=net.to[t.goal][st.station];
            if(next==st.exit)return false;
            r.bay=byLane[st.exit];r.mode=Leaving;
            unsigned seat=car.alighting++;
            r.gate=(seat+car.index)%6;
            // Last of 120 occupants reaches a sill before the doors close.
            r.due=clock+step(1.46f+.476f*(seat/6));
            auto& d=bays[r.bay].doors[r.gate];
            d.next=std::max(d.next,r.due+step(.86f));
        }
        if(clock<r.due)return false;
        auto& bay=bays[r.bay];
        if(st.station!=bay.station||st.dwell<1.50f)throw std::runtime_error("Passenger missed exit");
        --car.sitting;--stats.onboard;++alighted;
        t.car=none;t.s=0;t.lane=bay.exit;t.last=none;
        t.hold=0;t.duration=0;t.action=Action::Board;t.entered=false;
        t.p=bay.point(opening[r.gate],2.65f);t.f=bay.outside;
        t.speed=1.48f;r.mode=Clear;
        return true;
    }
    template<class P> bool walkTo(P& t,Point endpoint,float paceLimit,bool shaft=false){
        auto delta=endpoint-t.p;
        float length=size(delta);
        if(length<.00075f){t.p=endpoint;t.speed=0;return true;}
        float pace=std::min(paceLimit,t.speed+(shaft?.44f:.30f));
        float distance=std::min(length,pace*tick);
        t.speed=distance/tick;t.action=shaft?Action::Board:Action::Travel;
        Point dir=delta*(1/length);
        t.p=t.p+dir*distance;
        if(!shaft){
            t.f=normal({dir.x,0,dir.z});
            t.gait+=distance/bound(.57f+.57f*t.speed,.85f,1.48f);
        }
        maxMotion=std::max(distance,maxMotion);++moves;
        return distance>=length;
    }
    template<class P> void queue(P& t,Bay& b){
        auto& r=t.trip;
        Key rand=traffic::variant(t.id);
        int score=100000;
        for(int i=0;i<12;++i){
            unsigned k=(rand%12+i)%12;
            const auto& q=b.doors[k/2].waiting[k%2];
            if(q.size()>=6)continue;
            int penalty=int(q.size())*4+int(std::abs(b.gate-opening[k/2])*.18f);
            if(penalty<score){
                score=penalty;r.gate=k/2;r.slot=k%2;
            }
        }
        if(r.gate==none)throw std::runtime_error("Excess platform admission");
        auto& q=b.doors[r.gate].waiting[r.slot];
        rank[t.id]=q.size();
        longest=std::max(longest,unsigned(q.size()+1));
        q.push_back(t.id);
    }
    template<class P,class Cars> void transfer(P& t,Cars& wagons,const std::vector<int>& boarding,int clock,Census& stats,float speed){
        auto& r=t.trip;
        auto& b=bays[r.bay];
        float s=b.gate,d=b.lip;
        auto wait=[&](){t.speed=0;t.action=Action::Wait;};
        auto move=[&](float x,float z,float h=0.f){return walkTo(t,b.point(x,z,h),speed);};
        auto shaft=[&](float x,float z,float h){
            if(clock<r.due){wait();return false;}
            return walkTo(t,b.point(x,z,h),2.03f,true);
        };
        // Offset pedestrians within the lift and oncoming paths. Fixed for
        // their entire journey so a door or shoulder never swaps on a frame.
        float lane=(int(traffic::variant(t.id)%61)-30)*.016f;
        switch(r.mode){
        case Under:
            if(move(s+lane,d,b.height)){r.due=clock+step(.48f);r.mode=Up;}
            break;
        case Up:
            if(shaft(s+lane,d,0)){
                queue(t,b);t.lane=b.exit;r.mode=Spine;
            }
            break;
        case Spine:
            if(move(s+lane,7.44f+lane))r.mode=File;
            break;
        case File:{
            float way=opening[r.gate]+(r.slot?1.f:-1.f)*1.12f;
            if(move(way,7.44f+lane))r.mode=Line;
            break;
        }
        case Line:{
            auto& door=b.doors[r.gate];
            auto& q=door.waiting[r.slot];
            auto j=rank[t.id];
            float offset=(r.slot?1.f:-1.f);
            // Six people per line fit before the passing aisle.
            float x=opening[r.gate]+offset*.85f;
            float z=3.81f+j*.55f;
            if(!move(x,z))break;
            wait();t.f=b.outside*(-1);
            if(j||q.empty()||q.front()!=t.id||clock<door.next)break;
            int id=boarding[b.exit];
            if(id<0)break;
            auto& car=wagons[id];const auto& st=car.state;
            if(st.exit!=b.exit||st.dwell>11.45f||st.dwell<3.12f)break;
            if(car.sitting+car.reserved>=limit){++denied;break;}
            ++car.reserved;door.next=clock+step(.69f);
            q.pop_front();for(Key member:q)--rank[member];
            r.train=id;r.mode=Enter;
            break;
        }
        case Enter:
            if(walkTo(t,b.point(opening[r.gate],3.40f),1.68f))r.mode=Sill;
            t.action=Action::Board;
            break;
        case Sill:{
            auto& car=wagons.at(r.train);
            if(car.state.station!=b.station||car.state.dwell<1.30f)throw std::runtime_error("Passenger missed departure");
            if(walkTo(t,b.point(opening[r.gate],2.45f),1.68f)){
                t.car=r.train;
                --car.reserved;++car.sitting;++stats.onboard;++stats.boardings;
                ++boarded;--b.admitted;r.mode=Seated;t.speed=0;
                shortestDwell=std::min(shortestDwell,car.state.dwell);
                worstDoor=std::max(worstDoor,std::abs(dot(t.p-b.o,b.along)-opening[r.gate]));
            }
            t.action=Action::Board;
            break;
        }
        case Clear:
            if(walkTo(t,b.point(opening[r.gate],7.93f+lane*.43f),1.46f))r.mode=Across;
            break;
        case Across:
            if(move(s-.48f,7.93f+lane*.43f))r.mode=Landing;
            break;
        case Landing:
            if(move(s-.48f,d)){r.mode=Down;r.due=clock+step(.25f);}
            break;
        case Down:
            if(shaft(s-.48f,d,b.height))r.mode=Back;
            break;
        case Back:
            if(move(s,b.streetSide,b.height)){
                t.lane=net.to[t.goal][b.street];t.s=0;t.last=none;t.action=Action::Travel;
                if(t.lane>=net.road.size()||net.road[t.lane].m!=Walk||net.road[t.lane].lift)
                    throw std::runtime_error("No walk after transfer");
                t.entered=false;r={};
            }
            break;
        default:throw std::runtime_error("Unknown passenger state");
        }
    }
};
}
