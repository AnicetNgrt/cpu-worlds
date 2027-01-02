#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <mutex>
#include <queue>
#include <vector>

// The relief seen by a player, in metres above the receiving sea.
// A graph built from samples of the *same* dry bed supplies both the
// contracted channels and the banks. There is no separate map of blue
// lines. A rim below the sea is an outlet, an enclosed hollow is not.
namespace peri::runoff {
struct Site {
    float x,y,z;
    float rain,loss;                          // m/year and infiltrating fraction
};
struct Cell {
    int to=-1;
    float spill=1.e22f;
    float length=0,grade=0;
    float stage=0,depth=0,width=0;
    double area=0,water=0;                    // m² and m³/s
    bool sea=false;
};
struct Network {
    int size;
    float step;
    std::vector<Site> at;
    std::vector<Cell> basin;
    std::vector<int> order;
    double rain=0,outflow=0,recharge=0;
    Network(int n,float pitch):size(n),step(pitch),at(n*n){}
    template<class Visit> void each(int i,Visit visit)const{
        int x=i%size,y=i/size;
        for(int v=std::max(0,y-1);v<=std::min(size-1,y+1);v++)
            for(int u=std::max(0,x-1);u<=std::min(size-1,x+1);u++){
                const int j=v*size+u;
                if(j!=i)visit(j);
            }
    }
    float length(int i,int j)const{
        const float u=at[i].x-at[j].x,v=at[i].y-at[j].y;
        return std::sqrt(u*u+v*v);
    }
    // A priority flood gives the least spill elevation, including where
    // a stream crosses the lip of a depression. A small positive slope
    // gives a unique, strictly descending route across flats. Choose the
    // steepest lower neighbour after flooding, not the first one popped.
    void route(){
        const int n=size*size;
        basin.assign(n,{});order.clear();rain=0;outflow=0;recharge=0;
        auto wet=[&](int i){
            if(!basin[i].sea&&at[i].z<=0){
                basin[i].sea=true;basin[i].spill=0;order.push_back(i);
            }
        };
        for(int i=0;i<size;i++){wet(i);wet(n-1-i);wet(i*size);wet((i+1)*size-1);}
        for(size_t i=0;i<order.size();i++)each(order[i],wet);
        if(order.empty())return;
        using Item=std::pair<float,int>;
        std::priority_queue<Item,std::vector<Item>,std::greater<Item>> queue;
        auto fill=[&](int i){
            each(i,[&](int j){
                if(basin[j].sea)return;
                const float lower=std::nextafter(basin[i].spill,1.e22f);
                float z=std::max({at[j].z,lower,basin[i].spill+.0003f*length(i,j)});
                if(z<basin[j].spill){
                    basin[j].spill=z;
                    queue.emplace(z,j);
                }
            });
        };
        for(int i:order)fill(i);
        while(!queue.empty()){
            const auto v=queue.top();queue.pop();
            if(basin[v.second].spill!=v.first)continue;
            order.push_back(v.second);fill(v.second);
        }
        // A low depression may spill across its lip. A deep caldera
        // cannot fill hundreds of metres on porous lava. Cap the perched
        // water by a shallow saturated layer and find its local low point.
        // Groundwater leaves the surface budget at those closed sinks.
        for(int i:order)if(!basin[i].sea)
            basin[i].spill=std::min(basin[i].spill,std::max(0.f,at[i].z)+.18f);
        std::sort(order.begin(),order.end(),[&](int a,int b){
            float x=basin[a].spill,y=basin[b].spill;
            return x==y?a<b:x<y;
        });
        // Each column owns its own rain. Water can enter a dry valley
        // from the wetter slopes above it, including across a lava flow.
        for(int i:order){
            Cell& c=basin[i];
            if(c.sea)continue;
            each(i,[&](int j){
                if(basin[j].spill>=c.spill)return;
                const float d=length(i,j),s=(c.spill-basin[j].spill)/d;
                if(s>c.grade){c.to=j;c.length=d;c.grade=s;}
            });
            c.area=double(step)*step;
            c.water=c.area*std::max(0.f,at[i].rain)*(1.-std::clamp(at[i].loss,0.f,1.f))/31557600.;
            rain+=c.water;
        }
        for(auto it=order.rbegin();it!=order.rend();it++){
            auto& c=basin[*it];
            if(c.to>=0){
                auto& b=basin[c.to];b.area+=c.area;b.water+=c.water;
            }else if(c.sea)outflow+=c.water;
            else recharge+=c.water;
        }
        // Manning's equation, a trapezoid with banks two across to one
        // up and ten depths of flat bed. The reach and both banks meet
        // their downstream section at a shared water elevation.
        for(int i:order){
            Cell& c=basin[i];
            if(c.sea)continue;
            const double s=std::max(.0003f,c.grade);
            const double hydraulic=12./(10.+2.*std::sqrt(5.));
            const double depth=std::pow(c.water*.04/(12.*std::sqrt(s)*std::pow(hydraulic,2./3.)),3./8.);
            c.depth=float(depth);c.width=14.f*c.depth;
            const float floor=c.to<0?0.f:basin[c.to].stage+std::max(.0001f*c.length,.000002f*basin[c.to].stage);
            // Cut banks into the existing relief. The final spill head
            // prevents a tributary from ever meeting its parent uphill.
            const float cut=std::min(.55f*c.spill,.68f*c.width);
            c.stage=std::max(floor,c.spill-cut);
        }
    }
};

struct End {
    float x,y,z,half,depth,cut,speed;
    float flux()const{return 2.f*(half-depth)*depth*speed;}
};
struct Segment {
    End a,b;
    float dx,dy,inv,tx,ty;
};
struct Channels {
    int n=0;
    float step=0,x0=0,y0=0;
    std::vector<Segment> segments;
    std::vector<uint32_t> start,index,first,near;
    // The survey supplies cohesion and bed level at the points where
    // a shear section meets the two banks. No drawing parameter enters.
    struct Station {float x,y,z=0,sand=0;};
    struct Heading {float x=0,y=0;};
    struct Section {
        End p;
        Heading tangent;
        float turn;
        bool fixed;
    };
    template<class Survey> void build(const Network& g,Survey substrate){
        segments.clear();start.clear();index.clear();near.clear();first.clear();n=0;
        if(g.order.empty())return;
        const double onset=std::max(.0006,8.*g.step*g.step/31557600.);
        auto alive=[&](int i){return g.basin[i].water>onset;};
        std::vector<int> incoming(g.at.size(),-1),parents(g.at.size());
        for(int i:g.order)if(alive(i)){
            int j=g.basin[i].to;
            if(j<0)continue;
            ++parents[j];
            if(incoming[j]<0||g.basin[i].water>g.basin[incoming[j]].water)incoming[j]=i;
        }
        auto dir=[](float x,float y){
            const float length=std::sqrt(x*x+y*y);
            return length>0?Heading{x/length,y/length}:Heading{};
        };
        // A junction is shared by every branch. Fair the intervening
        // bends by curvature, conserving the heights of the flow graph.
        std::vector<Heading> bed(g.at.size()),aux(g.at.size());
        for(int i:g.order)bed[i]={g.at[i].x,g.at[i].y};
        for(int pass=0;pass<2;pass++){
            for(int i:g.order){
                int a=incoming[i],b=g.basin[i].to;
                aux[i]=bed[i];
                if(a<0||b<0||parents[i]!=1)continue;
                const float f=g.basin[a].length/(g.basin[a].length+g.basin[i].length);
                auto relax=[&](float x,float y,float z){return y+.3625f*(x+f*(z-x)-y);};
                aux[i]={relax(bed[a].x,bed[i].x,bed[b].x),relax(bed[a].y,bed[i].y,bed[b].y)};
            }
            bed.swap(aux);
        }
        auto end=[&](int i,int from){
            const auto& p=g.at[i];const auto& c=g.basin[i];
            const auto& q=c.sea?g.basin[from]:c;
            float t=std::clamp(float((q.water-onset)/onset),0.f,1.f);
            float k=t*t*(3.f-2.f*t);
            float speed=float(q.water/(12.*double(q.depth)*q.depth));
            return End{bed[i].x,bed[i].y,c.stage,k*.5f*q.width,k*q.depth,
                       k*std::max(q.depth,std::max(0.f,p.z-c.stage)),speed};
        };
        auto connect=[&](End a,End b){
            float dx=b.x-a.x,dy=b.y-a.y,d2=dx*dx+dy*dy;
            if(d2<.000001f)return;
            float inv=1.f/std::sqrt(d2);
            segments.push_back({a,b,dx,dy,1.f/d2,dx*inv,dy*inv});
        };
        auto bearing=[&](int i,int j){return dir(bed[j].x-bed[i].x,bed[j].y-bed[i].y);};
        auto tangent=[&](int i,Heading flow){
            int a=incoming[i],b=g.basin[i].to;
            if(a<0||b<0)return flow;
            const auto u=bearing(a,i),v=bearing(i,b);
            const auto guide=dir(u.x+v.x,u.y+v.y);
            // An acute tributary joins its parent without doubling back.
            if(guide.x*flow.x+guide.y*flow.y<.18f)return dir(flow.x+.65f*v.x,flow.y+.65f*v.y);
            return guide;
        };
        std::vector<Section> sections;
        std::vector<unsigned> runs(1);
        std::vector<Station> points;
        for(int i:g.order){
            const int j=g.basin[i].to;
            if(j<0||!alive(i))continue;
            End a=end(i,i),b=end(j,i);
            const Heading flow=bearing(i,j),ta=tangent(i,flow),tb=tangent(j,flow);
            const float length=std::hypot(a.x-b.x,a.y-b.y);
            const int count=std::clamp(int(std::ceil(length/std::max(.14f*g.step,2.f*(a.half+b.half)))),3,9);
            const int steps=int(std::min(double(count),(double(a.z)-b.z)/
                std::max(1.e-25,double(a.z)*std::numeric_limits<float>::epsilon())));
            const int pieces=std::max(1,steps);
            for(int k=0;k<=pieces;k++){
                const float t=float(k)/pieces,r=1.f-t,s=t*t*(3.f-2.f*t);
                auto mix=[&](float x,float y){return x+t*(y-x);};
                auto bend=[&](float x,float y,float u,float v){
                    return x+(y-x)*s+length*(t*r*r*u-r*t*t*v);
                };
                auto d=[&](float x,float y,float u,float v){
                    return (y-x)*(6.f*t*r)+length*(r*(1.f-3.f*t)*u+t*(3.f*t-2.f)*v);
                };
                End p=k==0?a:(k==pieces?b:End{bend(a.x,b.x,ta.x,tb.x),bend(a.y,b.y,ta.y,tb.y),
                    mix(a.z,b.z),mix(a.half,b.half),mix(a.depth,b.depth),mix(a.cut,b.cut),mix(a.speed,b.speed)});
                const Heading axis=dir(d(a.x,b.x,ta.x,tb.x),d(a.y,b.y,ta.y,tb.y));
                // Banks and thalweg have a common transverse survey.
                const float arm=std::max(2.f*p.half,.08f*g.step);
                points.push_back({p.x,p.y});
                points.push_back({p.x-axis.y*arm,p.y+axis.x*arm});
                points.push_back({p.x+axis.y*arm,p.y-axis.x*arm});
                sections.push_back({p,axis,ta.x*tb.y-ta.y*tb.x,k==0||k==pieces});
            }
            runs.push_back(unsigned(sections.size()));
        }
        substrate(points);
        for(unsigned i=1;i<runs.size();++i){
            const unsigned lo=runs[i-1],hi=runs[i]-1;
            for(unsigned k=lo;k<=hi;++k){
                auto& s=sections[k];auto& p=s.p;
                const auto& mid=points[3*k];const auto& left=points[3*k+1];const auto& right=points[3*k+2];
                const float depth=p.depth,half=p.half;
                const float drop=std::max(0.f,mid.z-p.z);
                const float softness=mid.sand;
                const float tide=std::clamp(1.f-p.z/std::max(.001f,4.f*depth),0.f,1.f);
                const float released=std::clamp((2.f*depth-drop)/std::max(.00001f,2.f*depth),0.f,1.f);
                float bend=0.f;
                if(!s.fixed){
                    const float t=float(k-lo)/float(hi-lo);
                    const float envelope=16.f*t*t*(1.f-t)*(1.f-t);
                    const float cross=right.z-left.z;
                    const float downhill=cross/(std::abs(cross)+std::max(.002f,depth));
                    const float sway=std::min(.045f*g.step,2.4f*half);
                    bend=envelope*(downhill-.4f*s.turn*softness);
                    p.x-=s.tangent.y*sway*bend;p.y+=s.tangent.x*sway*bend;
                }
                // Manning conveyance fixes depth and speed again after
                // valley confinement or a tidal flat has changed the
                // banks' separation. Preserve the same volume per second.
                const float ratio=4.5f+softness*(3.f+3.f*released+1.6f*std::abs(bend))
                    +1.5f*released+16.f*tide*tide;
                const float area=2.f*(ratio-1.f);
                const float radius=area/(area+2.f*(std::sqrt(5.f)-1.f));
                const float before=12.f/(10.f+2.f*std::sqrt(5.f));
                const float scale=std::pow(12.f/area,.375f)*std::sqrt(std::sqrt(before/radius));
                p.depth=depth*scale;p.half=p.depth*ratio;
                p.speed*=12.f/(area*scale*scale);
                p.cut=std::max({p.depth,std::min(drop,2.f*p.half),softness*.65f*p.half});
                if(k>lo)connect(sections[k-1].p,p);
            }
        }
        if(segments.empty())return;
        segments.shrink_to_fit();
        x0=g.at[0].x-2*g.step;y0=g.at[0].y-2*g.step;
        auto fill=[&](int side,float pitch,float pad,std::vector<uint32_t>& row,std::vector<uint32_t>& items){
            auto bin=[&](float x){return std::clamp(int(x/pitch),0,side-1);};
            row.resize(side*side+1);
            // Count and scatter in source order. The extra radius includes
            // the entire largest observer permitted to use this index.
            auto sweep=[&](auto put){
                for(uint32_t k=0;k<segments.size();k++){
                    const auto& a=segments[k].a;const auto& b=segments[k].b;
                    auto edge=[](const End& p){return p.half+2.2f*p.cut;};
                    float r=std::max(edge(a),edge(b))+pad;
                    const int x=bin(std::min(a.x,b.x)-r-x0),u=bin(std::max(a.x,b.x)+r-x0);
                    const int y=bin(std::min(a.y,b.y)-r-y0),v=bin(std::max(a.y,b.y)+r-y0);
                    for(int j=y;j<=v;j++)for(int i=x;i<=u;i++)put(j*side+i,k);
                }
            };
            sweep([&](int i,uint32_t){++row[i+1];});
            for(size_t i=1;i<row.size();++i)row[i]+=row[i-1];
            auto cursor=row;
            items.resize(row.back());
            sweep([&](int i,uint32_t k){items[cursor[i]++]=k;});
        };
        n=(g.size+7)/4;step=4*g.step;
        fill(n,step,step,start,index);
        fill(4*n,g.step,.25f*g.step,first,near);
    }
};
struct Publication {
    std::once_flag once;
    Channels water;
    std::once_flag buildSheet;
    std::shared_ptr<const void> sheet;
};
}
