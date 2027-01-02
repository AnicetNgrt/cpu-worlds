#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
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
    End between(const End& q)const{
        return {(.5f*(x+q.x)),(.5f*(y+q.y)),(.5f*(z+q.z)),(.5f*(half+q.half)),
                (.5f*(depth+q.depth)),(.5f*(cut+q.cut)),(.5f*(speed+q.speed))};
    }
};
struct Segment {
    End a,b;
    float dx,dy,inv,tx,ty;
};
struct Channels {
    int n=0;
    float step=0,x0=0,y0=0;
    std::vector<Segment> segments;
    std::vector<uint32_t> start,index;
    void build(const Network& g){
        segments.clear();start.clear();index.clear();n=0;
        if(g.order.empty())return;
        // A first-order swale must collect runoff from several separate
        // columns. The rise is continuous and follows discharge, not an
        // independently drawn channel threshold at each resolution.
        const double onset=std::max(.0006,8.*g.step*g.step/31557600.);
        auto alive=[&](int i){return g.basin[i].water>onset;};
        std::vector<int> incoming(g.at.size(),-1);
        for(int i:g.order)if(alive(i)){
            int j=g.basin[i].to;
            if(j>=0)incoming[j]=(incoming[j]==-1?i:-2);
        }
        auto end=[&](int i,int from){
            const auto& p=g.at[i];const auto& c=g.basin[i];
            const auto& q=c.sea?g.basin[from]:c;
            float t=std::min(1.,std::max(0.,(q.water-onset)/onset));
            float k=t*t*(3.f-2.f*t);
            float speed=float(q.water/(12.*double(q.depth)*q.depth));
            // An incised outlet loses its banks on entering open water.
            return End{p.x,p.y,c.stage,k*.5f*q.width,k*q.depth,
                       k*std::max(q.depth,std::max(0.f,p.z-c.stage)),speed};
        };
        auto connect=[&](End a,End b){
            float dx=b.x-a.x,dy=b.y-a.y,d2=dx*dx+dy*dy;
            if(d2<.000001f)return;
            float inv=1.f/std::sqrt(d2);
            segments.push_back({a,b,dx,dy,1.f/d2,dx*inv,dy*inv});
        };
        for(int i:g.order){
            const int j=g.basin[i].to;
            if(j<0||!alive(i))continue;
            End a=end(i,i),b=end(j,i);
            const int previous=incoming[i];
            if(previous<0){
                // Confluences and new sources retain their actual point.
                connect(a,incoming[j]==i&&!g.basin[j].sea?a.between(b):b);
                continue;
            }
            // Round a bend through its two half sections. A confluence
            // is never smoothed into two rivers which miss each other.
            End l=end(previous,previous).between(a);
            End r=incoming[j]==i&&!g.basin[j].sea?a.between(b):b;
            const End first=l.between(a),last=a.between(r),m=first.between(last);
            const End lead=first.between(l).between(first.between(m));
            connect(l,lead);connect(lead,m);
            const End tail=last.between(m).between(last.between(r));
            connect(m,tail);connect(tail,r);
        }
        if(segments.empty())return;
        n=(g.size+3)/4;step=4*g.step;
        x0=g.at[0].x-g.step;y0=g.at[0].y-g.step;
        std::vector<std::vector<uint32_t>> bins(n*n);
        auto bin=[&](float x){return std::clamp(int(x/step),0,n-1);};
        for(uint32_t k=0;k<segments.size();k++){
            const auto& a=segments[k].a;const auto& b=segments[k].b;
            auto side=[](const End& p){return p.half+2.2f*p.cut;};
            float r=std::max(side(a),side(b))+step;
            const int x=bin(std::min(a.x,b.x)-r-x0),u=bin(std::max(a.x,b.x)+r-x0);
            const int y=bin(std::min(a.y,b.y)-r-y0),v=bin(std::max(a.y,b.y)+r-y0);
            for(int j=y;j<=v;j++)for(int i=x;i<=u;i++)bins[j*n+i].push_back(k);
        }
        for(auto& q:bins){
            start.push_back(uint32_t(index.size()));index.insert(index.end(),q.begin(),q.end());
        }
        start.push_back(uint32_t(index.size()));
    }
};
struct Publication {
    std::once_flag once;
    Channels water;
    std::once_flag buildSheet;
    std::shared_ptr<const void> sheet;
};
}
