#pragma once
#include <memory>
#include <mutex>
namespace peri::lift {
// Index the fixed metre-scale cabin in the two coordinates that remain
// constant on a ray towards a sun. All slopes in a small angular cell
// share the index. Projection includes the complete interval of slopes.
struct SunPath {
    using Tree=yard::paths::Tree;
    struct Bearing {
        int axis=2;
        float u=0,v=0;
        static constexpr float step=1.f/256.f;
        Vec turn(Vec a)const{return axis==0?Vec{a.y,a.z,a.x}:axis==1?Vec{a.z,a.x,a.y}:a;}
        V turn(V a)const{return axis==0?V(a.y,a.z,a.x):axis==1?V(a.z,a.x,a.y):a;}
        explicit Bearing(Vec d){
            float x=std::abs(d.x),y=std::abs(d.y),z=std::abs(d.z);
            axis=x>y&&x>z?0:y>z?1:2;
            auto a=turn(d);
            u=std::round(a.x/a.z/step)*step;
            v=std::round(a.y/a.z/step)*step;
        }
        bool matches(Bearing b)const{return axis==b.axis&&u==b.u&&v==b.v;}
    };
    struct Entry {unsigned id;float low,high;};
    struct Box {int x0,x1,y0,y1;Entry leaf;};
    static constexpr int bins=160;
    static constexpr float pitch=.125f, pad=.046875f;
    std::vector<unsigned> first;
    std::vector<Entry> list;
    Bearing light;
    explicit SunPath(const Tree& tree,Bearing source):first(1+bins*bins),light(source){
        std::vector<Box> extents;
        extents.reserve(tree.leaves.size());
        for(unsigned id=0;id<tree.leaves.size();++id){
            const auto& b=tree.leaves[id];
            auto c=light.turn(b.p);
            float x=c.x-light.u*c.z,y=c.y-light.v*c.z;
            // u,v,w in Primitive are the inverse axes of an OBB. Its
            // columns times the squared half lengths recover its edges.
            float ex=0,ey=0,ez=0;
            auto support=[&](Vec axis,float radius){
                Vec h=light.turn(axis);
                float r=radius*radius;
                ex+=r*std::abs(h.x-light.u*h.z);
                ey+=r*std::abs(h.y-light.v*h.z);
                ez+=r*std::abs(h.z);
            };
            support(b.u,b.size.x);support(b.v,b.size.y);support(b.w,b.size.z);
            float error=.0051f+pad+(std::abs(c.z)+ez)*(.501f*Bearing::step);
            auto cell=[](float a){return std::clamp(int(std::floor(a/pitch+bins/2)),0,bins-1);};
            int l=cell(x-ex-error),r=cell(x+ex+error),t=cell(y-ey-error),b1=cell(y+ey+error);
            extents.push_back({l,r,t,b1,{id,c.z-ez-.003f,c.z+ez+.003f}});
            for(int j=t;j<=b1;++j)for(int i=l;i<=r;++i)first[1+j*bins+i]++;
        }
        for(size_t i=1;i<first.size();++i)first[i]+=first[i-1];
        list.resize(first.back());
        auto cursor=first;
        for(const auto& box:extents)for(int y=box.y0;y<=box.y1;++y)
            for(int x=box.x0;x<=box.x1;++x)list[cursor[y*bins+x]++]=box.leaf;
    }
    // A stellar direction is uniform across the packet. Only use this
    // index for parallel rays. Each lane keeps the actual receiver and
    // unquantized direction in the finite intersection test.
    bool cast(const Tree& tree,colonies::Surface& hit,V p,V d,F length)const{
        V a=light.turn(p),v=light.turn(d);
        float z=v.z.v[0];
        if(!(std::abs(z)>.55f))return false;
        float u=v.x.v[0]/z,w=v.y.v[0]/z;
        if(std::abs(u-light.u)>.501f*Bearing::step||std::abs(w-light.v)>.501f*Bearing::step)return false;
        F x=a.x-u*a.z,y=a.y-w*a.z;
        if(!(std::abs(x.v[0])<pitch*bins*.5f&&std::abs(y.v[0])<pitch*bins*.5f))return false;
        int i=std::min(bins-1,int(x.v[0]/pitch+bins/2));
        int j=std::min(bins-1,int(y.v[0]/pitch+bins/2));
        auto active=length>.00072f;
        F dx=absF(x-(i+.5f-bins/2)*pitch),dy=absF(y-(j+.5f-bins/2)*pitch);
        if(any(active&(hi(dx,dy)>pitch*.5f+pad)))return false;
        unsigned b=j*bins+i,end=first[b+1];
        for(unsigned k=first[b];k<end;++k){
            const Entry e=list[k];
            auto looking=active&(hit.skin<.5f);
            if(!any(looking))break;
            if(!any(looking&(z>0?a.z<e.high:a.z>e.low)))continue;
            hit.sample<false,true>(tree.leaves[e.id],d,p);
        }
        return true;
    }
};
// Every passenger sees the same fixed cabin. Only its direction cell
// changes as a sun moves. Keep a small number of immutable projections
// alive for interleaved views. The two rider charts stay with one trip.
struct SunChart {
    using Tree=yard::paths::Tree;
    struct Cabin {
        mutable std::mutex guard;
        mutable std::array<std::shared_ptr<const SunPath>,4> paths{};
        mutable unsigned hand=0;
        std::shared_ptr<const SunPath> capture(const Tree& tree,SunPath::Bearing key)const{
            std::lock_guard<std::mutex> hold(guard);
            for(const auto& path:paths)if(path&&path->light.matches(key))return path;
            auto path=std::make_shared<SunPath>(tree,key);
            paths[hand++%paths.size()]=path;
            return path;
        }
    };
    mutable std::once_flag initialized;
    mutable std::shared_ptr<const SunPath> fixed;
    mutable std::unique_ptr<SunPath> people;
    F open(const Cabin& cache,const Tree& shell,const Tree& moving,V p,V d,F length)const{
        std::call_once(initialized,[&](){
            SunPath::Bearing key({d.x.v[0],d.y.v[0],d.z.v[0]});
            fixed=cache.capture(shell,key);
            people=std::make_unique<SunPath>(moving,key);
        });
        colonies::Surface hit(length);
        if(!fixed->cast(shell,hit,p,d,length))shell.intersect(hit,p,d);
        if(any((hit.skin<.5f)&(length>.00072f))&&!people->cast(moving,hit,p,d,length))
            moving.intersect(hit,p,d);
        return sel(hit.skin>0,F(0),F(1));
    }
};
}
