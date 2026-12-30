#pragma once
#include "../render/citizens.hpp"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <numeric>
#include <queue>
#include <stdexcept>
#include <tuple>
#include <utility>
#include <vector>
#include "../render/habitat-city.hpp"

// All simulation coordinates are local engineering metres. The abstract
// travel graph and the renderer share a single source of built geometry.
namespace sol {
using namespace peri::civic;
using traffic::Census;
using traffic::Stamp;
constexpr unsigned none=0xffffu;
constexpr float tick=.125f;
inline Point operator+(Point a,Point b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
inline Point operator-(Point a,Point b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline Point operator*(Point a,float k){return {a.x*k,a.y*k,a.z*k};}
inline float dot(Point a,Point b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline float size(Point a){return std::sqrt(dot(a,a));}
inline Point normal(Point a){float d=size(a);return d>.0001f?a*(1/d):Point{0,0,1};}
inline Point side(Point f){return normal({-f.z,0,f.x});}
inline float bound(float x,float l=0,float h=1){return std::max(l,std::min(h,x));}
inline float smooth(float t){t=bound(t);return t*t*(3-2*t);}
inline int step(float seconds){return int(std::ceil(seconds/tick));}
struct Random {
    Key seed;
    Key next(){return traffic::variant(seed+=0x9e3779b9u);}
    float u(){return (next()>>8)*(1.f/16777216);}
    float gauss(){return (u()+u()+u()+u()-2)*1.73205f;}
    unsigned index(unsigned n){return unsigned((uint64_t(next())*n)>>32);}
};
struct Weights {
    std::vector<std::pair<double,Key>> lut;
    void add(Key id,double weight){
        if(weight>0)lut.emplace_back((lut.empty()?0:lut.back().first)+weight,id);
    }
    Key select(Random& rng)const{
        if(lut.empty())throw std::runtime_error("Empty destination set");
        return std::lower_bound(lut.begin(),lut.end(),std::make_pair(lut.back().first*rng.u(),Key(0)))->second;
    }
};
struct Way {
    Key a,b,m;
    Point p,tangent,right;
    float length,width,limit;
    bool lift,concourse;
};
struct RailLine {
    std::vector<Key> nodes,forward;
    std::vector<float> distance;
    int platforms=0;
};
struct Network {
    const Graph& plan;
    Key city;
    std::vector<Way> road;
    std::vector<std::vector<Key>> out,in;
    std::vector<std::vector<uint16_t>> to,foot;
    std::vector<Key> motor,pads,fly,terminals,quays;
    std::vector<RailLine> rail;
    Weights homes,jobs,leisure;
    Key hash=0x811c9dc5u;
    void add(Key i){hash=(hash^i)*16777619;}
    explicit Network(Key place=1):plan(graph(place)),city(place){
        if(plan.areas.empty())throw std::runtime_error("Unknown city");
        if(plan.stops.size()>=none||plan.lanes.size()>=none)throw std::runtime_error("Routing table too large");
        out.resize(plan.stops.size());in.resize(out.size());
        for(Key i=0;i<plan.stops.size();++i){
            const auto& s=plan.stops[i];
            if(s.role==Role::Pad)pads.push_back(i);
            if(s.modes==Air&&s.p.y>300)fly.push_back(i);
            for(float q:{s.p.x,s.p.y,s.p.z})add(int(std::round(q*512)));
        }
        for(const auto& l:plan.lanes){
            auto a=plan.stops.at(l.from),b=plan.stops.at(l.to);
            auto v=b.p-a.p;
            Key k=road.size();
            float len=size(v);
            if(len<.001f)throw std::runtime_error("Zero length edge");
            Point tangent=v*(1/len);
            bool lift=l.modes==Walk&&std::abs(v.y)>len*.97f;
            bool concourse=a.district==8&&b.district==8;
            road.push_back({l.from,l.to,l.modes,a.p,tangent,side(tangent),len,l.width,l.speedLimit,lift,concourse});
            if(k&1)assert(l.from==road[k-1].b&&l.to==road[k-1].a);
            out[l.from].push_back(k);in[l.to].push_back(k);
            if(l.modes==Motor)motor.push_back(k);
            add(l.from);add(l.to);add(l.modes);
        }
        for(Key i=0;i<plan.areas.size();++i){
            const auto& a=plan.areas[i];
            const auto type=a.use;
            const double area=std::max(40.f,a.floorArea);
            if(type==Use::Home)homes.add(i,area/39);
            else if(type==Use::Quay)quays.push_back(i);
            else if(type==Use::Garden)leisure.add(i,a.width*a.depth/3.);
            else{
                // Occupied desks and workstations. Wheel traffic and
                // passengers generate extra activity at transport sheds.
                float desk=type==Use::Office?21:type==Use::Shop?32:type==Use::School?25:
                           type==Use::Lab?30:type==Use::Terminal?3.5f:type==Use::Clinic?37:80;
                jobs.add(i,area/desk);
                if(type==Use::Shop||type==Use::Hotel||type==Use::Terminal)leisure.add(i,area*(type==Use::Terminal?28.:.21));
            }
            if(type==Use::Terminal)terminals.push_back(i);
            add(a.door);add(Key(a.use));
        }
        railways();
        // One destination potential per door. All walkers share these
        // trees. Per-tick cost is independent of the number of addresses.
        to.resize(plan.areas.size());foot.resize(plan.areas.size());
        #pragma omp parallel for schedule(dynamic,4)
        for(int i=0;i<int(plan.areas.size());++i){
            to[i]=directions(plan.areas[i].door,Walk|Rail);
            foot[i]=directions(plan.areas[i].door,Walk);
        }
        for(auto& d:to)for(auto& a:plan.areas)
            if(d[a.door]==none)throw std::runtime_error("Disconnected walkable parcel");
    }
    std::vector<uint16_t> directions(Key goal,Key modes)const{
        using Item=std::pair<float,Key>;
        std::priority_queue<Item,std::vector<Item>,std::greater<Item>> q;
        std::vector<uint16_t> d(out.size(),none);
        std::vector<float> cost(d.size(),1.e20f);
        cost.at(goal)=0;d[goal]=none-1;q.emplace(0,goal);
        while(!q.empty()){
            auto [score,i]=q.top();q.pop();
            if(score>cost[i])continue;
            for(Key k:in[i]){
                auto& w=road[k];
                if(!(w.m&modes))continue;
                float seconds=w.length/(w.m==Walk&&!w.lift?1.32f:w.limit*.9f);
                if(w.m==Rail&&plan.stops[w.b].role==Role::Platform)seconds+=12;
                if(w.lift)seconds+=7.5f;
                if(w.m==Walk&&d[w.b]<road.size()&&road[d[w.b]].m==Rail)seconds+=63;
                if(w.m==Walk&&w.width<2.1f)seconds+=3;
                float t=score+seconds;
                if(t<cost[w.a]){
                    cost[w.a]=t;d[w.a]=k;
                    q.emplace(t,w.a);
                }
            }
        }
        return d;
    }
    void railways(){
        std::vector<bool> used(out.size());
        for(Key root=0;root<out.size();++root){
            if(used[root]||std::count_if(out[root].begin(),out[root].end(),[&](Key k){return road[k].m==Rail;})!=1)continue;
            auto& line=rail.emplace_back();
            Key at=root;
            float s=0;
            while(true){
                line.nodes.push_back(at);line.distance.push_back(s);
                line.platforms+=plan.stops[at].role==Role::Platform;
                used[at]=true;
                auto l=std::find_if(out[at].begin(),out[at].end(),[&](Key k){return road[k].m==Rail&&!used[road[k].b];});
                if(l==out[at].end())break;
                line.forward.push_back(*l);s+=road[*l].length;at=road[*l].b;
            }
        }
    }
    Key chooseMotor(Key before,Random& rng)const{
        const Way& w=road[before];float total=0;Key chosen=before^1;
        for(auto i:out[w.b]){
            auto& v=road[i];
            if(v.m!=Motor||i==(before^1))continue;
            float weight=dot(w.tangent,v.tangent)>.8f?3.2f:1;
            if(rng.u()*(total+=weight)<weight)chosen=i;
        }
        return chosen;
    }
    struct At {Point p,f;};
    At place(Key id,float along,float offset,Key prev=none,Key next=none)const{
        const auto& v=road[id];
        Point p=v.p+v.tangent*along+v.right*offset;
        Point dir=v.tangent;
        // A lane offset is a track, not an instantaneous sidestep on
        // every turn. A quadratic easement joins tangent points on either
        // side of the stop. The same point is evaluated from both edges.
        float reach=v.m==Air?std::min(v.length*.44f,184.f):v.m==Rail?23.f:v.m==Motor?8.2f:1.55f;
        bool first=along<v.length*.5f;
        Key adjacent=first?prev:next;
        if(adjacent<road.size()&&adjacent!=(id^1)){
            const auto& w=road[adjacent];
            float r=std::min({reach,v.length*.449f,w.length*.449f});
            if(w.m==v.m&&(first?along:v.length-along)<r&&dot(v.tangent,w.tangent)>.99999f)return {p,dir};
            if(w.m==v.m&&(first?along:v.length-along)<r&&!v.lift&&!w.lift){
                const auto& a=first?w:v;const auto& b=first?v:w;
                Point origin=b.p;
                float t=.5f+.5f*(first?along:along-v.length)/r;
                auto start=origin-a.tangent*r+a.right*offset;
                auto finish=origin+b.tangent*r+b.right*offset;
                auto middle=origin+(a.right+b.right)*(offset/std::max(.75f,1+dot(a.right,b.right)));
                p=start*((1-t)*(1-t))+middle*(2*t*(1-t))+finish*(t*t);
                dir=normal((middle-start)*(1-t)+(finish-middle)*t);
            }
        }
        return {p,dir};
    }
};
}
