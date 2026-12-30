#pragma once
#include "civ-ground.hpp"
#include <mutex>
#include <limits>

// Where the exposed soil is. Coordinates and the original surface function
// stay in planet metres. Nothing here changes the layout of a place object.
namespace peri::civ::soil {
inline std::vector<Bed>& unplanted(){
    static std::vector<Bed> plots;
    return plots;
}
// Registration is complete before publishing Growth. Vegetated plots come
// from that publication. Keep the others out of the root and crown census.
inline void registerBed(const WorldPatch& w,const Surface& s={}){
    if(w.count<3||w.count>8||(!(w.kind&1)&&w.depth>0.))return;
    Bed b;b.w=w;b.surface=s;
    double x=0,y=0;
    for(int i=0;i<w.count;i++){x+=w.outline[i][0]/w.count;y+=w.outline[i][1]/w.count;}
    b.middle=w.origin+w.u*x+w.v*y;
    for(int i=0;i<w.count;i++)b.bound=std::max(b.bound,std::hypot(w.outline[i][0]-x,w.outline[i][1]-y));
    unplanted().push_back(b);
}
struct Match {
    const Bed* bed=nullptr;
    unsigned index=0;
    double error=1.e30,u=0,v=0;
    float soil=1.f;
};
struct Chart {
    using List=std::vector<unsigned>;
    std::vector<const Bed*> plots;
    std::vector<unsigned char> imported;
    List extensive;
    D3 low{1.e30,1.e30,1.e30},high{-1.e30,-1.e30,-1.e30};
    // A compact grid with one contiguous span per hash bucket. Bed IDs
    // are in registration order. A hash collision only adds candidates,
    // it never overrides the signed plane and polygon tests below.
    static uint64_t key(int x,int y,int z){
        constexpr uint64_t bits=(1ull<<21)-1;
        return mix64((uint64_t(x)&bits)|((uint64_t(y)&bits)<<21)|((uint64_t(z)&bits)<<42));
    }
    static int cell(double x){return int(std::floor(x*.125));}
    static D3 lower(D3 p,D3 q){return {std::min(p.x,q.x),std::min(p.y,q.y),std::min(p.z,q.z)};}
    static D3 upper(D3 p,D3 q){return {std::max(p.x,q.x),std::max(p.y,q.y),std::max(p.z,q.z)};}
    List begin,owners;
    unsigned slots=0;
    template<bool store>
    void bin(unsigned id){
        const auto& w=plots[id]->w;
        D3 a{1.e30,1.e30,1.e30},c{-1.e30,-1.e30,-1.e30};
        for(int i=0;i<w.count;i++){
            D3 p=w.origin+w.u*w.outline[i][0]+w.v*w.outline[i][1];
            a=lower(a,p);c=upper(c,p);
        }
        // The installed top of an imported, tilted panel can be up to
        // 20 cm off the coarse chart near its corners. Enlarge only the
        // search envelope. The measured height test is unchanged.
        const double r=imported[id]&&plots[id]->surface.at?.231:.121;
        D3 pad{r,r,r};
        a=a-pad;c=c+pad;
        if constexpr(!store){
            low=lower(low,a);high=upper(high,c);
        }
        int x0=cell(a.x),y0=cell(a.y),z0=cell(a.z),x1=cell(c.x),y1=cell(c.y),z1=cell(c.z);
        if(double(x1-x0+1)*(y1-y0+1)*(z1-z0+1)>16384.){
            if constexpr(!store)extensive.push_back(id);
            return;
        }
        for(int z=z0;z<=z1;z++)for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){
            unsigned s=unsigned(key(x,y,z))&(slots-1);
            if constexpr(store)owners[--begin[s]]=id;
            else ++begin[s];
        }
    }
    explicit Chart(const Growth& g){
        plots.reserve(g.beds.size()+unplanted().size());
        imported.reserve(plots.capacity());
        const auto source=climateMap();
        const auto add=[&](const Bed& b){
            if(b.w.count<3||b.w.count>8)return;
            D3 p{};
            imported.push_back(source&&source(b,p));
            plots.push_back(&b);
        };
        for(const auto& b:g.beds)add(b);
        for(const auto& b:unplanted())add(b);
        slots=128;
        while(slots<plots.size()*6&&slots<(1u<<22))slots*=2;
        begin.resize(1+slots);
        for(unsigned id=0;id<plots.size();id++)bin<false>(id);
        unsigned total=0;
        for(auto& k:begin){total+=k;k=total;}
        owners.resize(total);
        for(unsigned i=unsigned(plots.size());i>0;i--)bin<true>(i-1);
    }
    Match at(D3 p,D3 normal,double t)const{
        Match q;
        if(p.x<low.x||p.y<low.y||p.z<low.z||p.x>high.x||p.y>high.y||p.z>high.z)return q;
        if(!(t>0&&std::isfinite(t)&&std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z)))return q;
        // The hit distance and direction crossed a float interface.
        // Registered flat slabs also round the plan and the installed
        // elevation separately, to a millimetre in both text streams.
        const double tolerance=std::min(.006,.00032+t*2.35e-7);
        auto consider=[&](unsigned i){
            const auto& b=*plots[i];const auto& w=b.w;
            D3 d=p-b.middle;
            const bool panel=imported[i]&&b.surface.at;
            if(dot(d,d)>b.bound*b.bound+(panel?.053:.013)||dot(normal,w.normal)<.985)return;
            d=p-w.origin;
            double z=dot(d,w.normal);
            if(std::abs(z)>(panel?.23:.11))return;
            double u=dot(d,w.u),v=dot(d,w.v),room;
            if(b.inside(u,v,room)<0.)return;
            double rise,soil;
            if(b.surface.at){
                float h,r;b.rise(u,v,h,r);
                if(!std::isfinite(h)||!std::isfinite(r))return;
                rise=h;soil=r;
            }else if(!bedSurface(w,u,v,.008,rise,soil))return;
            double error=std::abs(z-rise);
            const double limit=tolerance+(imported[i]?.00075:0.);
            // The mesh of a place may lie anywhere within the layer of earth: not deeper than the bed is filled, not higher than its relief.
            static const bool layer=[]{const char* v="1";return v&&*v=='1';}();
            const bool within=layer&&z<=rise+.08&&z>=rise-std::clamp(double(w.depth),.02,.11);
            if((error<=limit||within)&&error<q.error)
                q={&b,i,error,u,v,float(std::clamp(soil,0.,1.))};
        };
        unsigned s=unsigned(key(cell(p.x),cell(p.y),cell(p.z)))&(slots-1);
        for(unsigned j=begin[s];j<begin[s+1];j++)consider(owners[j]);
        for(unsigned i:extensive)consider(i);
        return q;
    }
};
}
