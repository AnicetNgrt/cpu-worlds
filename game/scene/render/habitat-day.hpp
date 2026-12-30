#pragma once
#include "habitat-rays.hpp"
#include <memory>

namespace peri::yard::umbra {
// Only the static geometry is common to all stars and epochs. Bin
// image-independent projections on demand. A tile does not approximate a
// visibility value. It stores the analytic cap, silhouette and depth of
// each caster whose projection overlaps the tile, including penumbrae.
inline bool binaryLight(){
    static const bool result=[](){
        const char* p="1";
        return ::ephemeris::enabled()&&(!p||(p[0]=='1'&&!p[1]));
    }();
    return result;
}
struct DayChart {
    bool sourceOrder=false;
    std::unique_ptr<Table> strips;
    const paths::Tree* tree=nullptr;
    const std::vector<Form>* parts=nullptr;
    const Table* whole=nullptr;
    unsigned width=0,grid=0;
    double step=0,padding=0;
    struct Tile {
        std::atomic<Table*> ready{nullptr};
        ~Tile(){delete ready.load(std::memory_order_relaxed);}
    };
    std::unique_ptr<Tile[]> tiles;
    static unsigned tileSize(){
        static const unsigned n=[](){
            const char* p=std::getenv("PERI_HABITAT_TILES");
            return p?unsigned(std::clamp(std::atoi(p),0,96)):24u;
        }();
        return n;
    }
    void prepare(Table& root,const paths::Tree& mesh,const std::vector<Form>& source,
                 Frame view,unsigned side,double metres,double pad){
        width=tileSize();
        if(!width){
            root.build(source,view,side,metres,pad);
            return;
        }
        whole=&root;tree=&mesh;parts=&source;
        step=metres;padding=pad;grid=(side+width-1)/width;
        if(sourceOrder){
            // Preserve the established strip boundaries at the only
            // step which rounds to a row-relative cell address.
            strips=std::make_unique<Table>();
            strips->divide(source,view,side,metres);
        }
        tiles=std::make_unique<Tile[]>(size_t(grid)*(grid+(strips?Table::sectors-1:0)));
        root.frame=view;root.side=side;root.gap=step;
        root.density=1./step;root.ordered=side>=1800;
        root.provider=this;
        root.fetch=[](const void* ctx,unsigned x,unsigned y)->const Table&{
            return static_cast<const DayChart*>(ctx)->get(x,y);
        };
    }
    const Table& get(unsigned x,unsigned y)const{
        unsigned a=x/width,b=y/width;
        const unsigned s=strips?strips->region[y]:0u;
        auto& dst=tiles[(b+s)*grid+a].ready;
        if(const auto* built=dst.load(std::memory_order_acquire))return *built;
        return project(dst,a*width,b*width,strips?strips->pieces.get()+s:nullptr);
    }
    __attribute__((noinline)) const Table& project(std::atomic<Table*>& dst,unsigned x,unsigned y,const Table* strip)const{
        auto q=std::make_unique<Table>();
        const unsigned side=whole->side;
        q->last=std::min(side,y+width);
        if(strip){
            y=std::max(y,strip->first);
            q->last=std::min(q->last,strip->last);
        }
        q->first=y;
        q->firstColumn=x;q->columns=std::min(side-x,width);
        q->sunAngle=whole->sunAngle;
        const auto& f=whole->frame;
        // Project whole AABBs onto the two orthographic axes. Expand
        // their bounds for every potential penumbra, plus floating-point
        // error at the furthest surveyed city limits.
        // A fleet chart can be tens of millions of metres from the
        // camera. Include quantization of its float node endpoints and
        // cell indices before rejecting a distant primary-light blocker.
        double guard=.03125;
        if(sourceOrder){
            double radius=0.;
            for(const auto* branch=tree;branch;branch=branch->upper)if(!branch->nodes.empty()){
                const auto& box=branch->nodes.front().range;
                for(auto p:{box.low,box.high})
                    radius=std::max(radius,double(std::max({std::abs(p.x),std::abs(p.y),std::abs(p.z)})));
            }
            guard+=8.e-7*radius+6.e-7*side*step;
        }
        auto band=[&](Pt u,double mid,double radius){
            return std::array<double,5>{u.x,u.y,u.z,mid+f.origin.dp(u),radius+std::abs(padding)+guard};
        };
        auto u=band(f.a,(double(x)+.5*q->columns-.5*side)*step,.5*q->columns*step);
        auto v=band(f.b,(.5*(y+q->last)-.5*side)*step,.5*(q->last-y)*step);
        std::vector<unsigned> kept;
        kept.reserve(48);
        for(const auto* branch=tree;branch;branch=branch->upper){
            for(unsigned i=0;i<branch->nodes.size();){
                const auto& node=branch->nodes[i];
                const auto& box=node.range;
                const auto& lo=box.low;const auto& hi=box.high;
                auto outside=[&](const auto& a){
                    double k=a[0]*(hi.x+lo.x)+a[1]*(hi.y+lo.y)+a[2]*(hi.z+lo.z)-2*a[3];
                    double h=std::abs(a[0])*(hi.x-lo.x)+std::abs(a[1])*(hi.y-lo.y)+std::abs(a[2])*(hi.z-lo.z)+2*a[4];
                    return std::abs(k)>h;
                };
                if(outside(u)||outside(v)){i=node.count?i+1:node.offset;continue;}
                for(unsigned k=0;k<node.count;k++)kept.push_back(branch->original[node.offset+k]);
                ++i;
            }
        }
        // Never rebase a light-space coordinate to a local tile origin.
        // Numerics are the same as projecting the entire settlement.
        if(strip){
            std::sort(kept.begin(),kept.end());
            q->build<std::vector<Form>,true>(*parts,f,side,step,padding,0,&kept,strip);
        }else q->build(*parts,f,side,step,padding,0,&kept);
        Table* existing=nullptr;
        if(dst.compare_exchange_strong(existing,q.get(),std::memory_order_acq_rel))return *q.release();
        return *existing;
    }
};
}
