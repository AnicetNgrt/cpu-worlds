#pragma once
#include "simd.hpp"
#include "optical-section.hpp"
#include <tuple>

namespace peri::footprint {

// All paths use the same domain in the lens, even after an opaque hit.
// The detector stores linear, premultiplied transport. The stop belongs
// to the individual path: a depth average is never fed to an effect.
class Detector {
    Layer<V,F> cell{V(0.f),F(1.f)};
    struct RGB {
        double x,y,z;
        RGB operator+(RGB q)const{return {x+q.x,y+q.y,z+q.z};}
        RGB operator*(double w)const{return {x*w,y*w,z*w};}
    };
    using Ray=Layer<RGB,double>;
    struct Leg {
        Ray light;
        float stop;
        Leg over(const Leg& b)const{
            return light.clear>0.?Leg{light.over(b.light),b.stop}:*this;
        }
    };
    using Parts=OpticalSection<Leg>;
    struct Split {unsigned lane;Parts region;};
    std::vector<Split> divided;
    static V energy(V v){
        return {sq(hi(0.f,v.x)),sq(hi(0.f,v.y)),sq(hi(0.f,v.z))};
    }
    static Leg get(const Layer<V,F>& path,unsigned i,F depth){
        const V& c=path.power;
        return {{{c.x.v[i],c.y.v[i],c.z.v[i]},path.clear.v[i]},depth.v[i]};
    }
    __attribute__((noinline)) void uniform(const Layer<V,F>& path,F depth){
        for(auto& q:divided){
            const auto part=get(path,q.lane,depth);
            q.region.apply([&](const Leg& a){return a.over(part);});
        }
    }
    __attribute__((noinline)) void split(unsigned bits,const Layer<V,F>& full,F area,F u,F v,F depth){
        while(bits){
            const unsigned i=__builtin_ctz(bits);
            bits&=bits-1;
            auto p=divided.begin();
            while(p!=divided.end()&&p->lane!=i)++p;
            if(p==divided.end()){
                divided.push_back({i,Parts(get(cell,i,F(0)))});
                p=divided.end()-1;
            }
            const auto part=get(full,i,depth);
            const auto edge=BeamCut::edge(u.v[i],v.v[i],area.v[i]);
            p->region.through(edge,part);
            // The broad phase can use the still-open area. Continuation
            // always uses the full set of terminals, even for tiny cuts.
            Ray value{};
            p->region.each([&](const Leg& q,double a){value=value+q.light*a;});
            cell.power.x.v[i]=float(value.power.x);cell.power.y.v[i]=float(value.power.y);
            cell.power.z.v[i]=float(value.power.z);cell.clear.v[i]=float(value.clear);
        }
    }
public:
    F clear()const{return cell.clear;}
    bool dividedPaths()const{return !divided.empty();}
    void through(const Layer<V,F>& path,F depth=0.f){
        if(!divided.empty())uniform(path,depth);
        cell=cell.over(path);
    }
    // A material filling the entire aperture, possibly translucent.
    void attenuate(V incoming,F opacity,F depth=0.f){
        const F a=sat(opacity);
        through({mask(energy(incoming)*a,(cell.clear>0.f)&(a>0.f)),1.f-a},depth);
    }
    // A geometrical footprint. The two axes point into the occupied side.
    // The full transfer may itself be glass, light or a volume segment.
    void project(const Layer<V,F>& full,F area,F u,F v,F depth=0.f){
        const Mask whole=(area>0.f)&(~(area<1.f))&(cell.clear>0.f);
        const Mask partial=(area>0.f)&(area<1.f)&(cell.clear>0.f);
        if(whole)through({mask(full.power,whole),sel(whole,full.clear,F(1.f))},depth);
        if(partial)split(partial,full,area,u,v,depth);
    }
    void cover(V incoming,F area,V inward,const Vec& right,const Vec& up,F depth){
        const Mask partial=(area>0.f)&(area<1.f)&(cell.clear>0.f);
        if(!partial){attenuate(incoming,area,depth);return;}
        project({energy(incoming),F(0.f)},area,dot(inward,V(right)),dot(inward,V(up)),depth);
    }
    void emit(V incoming){through({energy(incoming),F(1.f)});}
    void background(V incoming,F depth=0.f){
        const V power=mask(energy(incoming),cell.clear>0.f);
        if(!divided.empty())uniform({power,F(0)},depth);
        cell={cell.apply(power),F(0.f)};
    }
    V read()const{
        return {sqrtF(cell.power.x),sqrtF(cell.power.y),sqrtF(cell.power.z)};
    }
    static V partition(V covered,V exposed,F fraction){
        Detector d;d.attenuate(covered,fraction);d.background(exposed);
        return d.read();
    }
    struct Path {
        V colour;
        F depth;
        F obscured;
        F weight;
        bool partial;
        const F* area()const{return partial?&weight:nullptr;}
    };
    struct Terminal {V developed;F depth;};
    class Reading {
        Terminal result;
        friend class Detector;
        explicit Reading(const Terminal& v):result(v){}
    public:
        V colour()const{return result.developed;}
        F depth()const{return result.depth;}
    };
    // Empty space and a full beam still pass through the same terminal
    // operator. No renderer can directly construct a detector reading.
    template<class Trace> static Reading one(V colour,F depth,Trace&& trace){
        return Reading(trace(Path{colour,depth,F(0),F(1),false}));
    }
    template<class Trace,class... State> Reading observe(V colour,F depth,Trace&& trace,State&... state)const{
        if(divided.empty())return one(colour,depth,trace);
        return resolve(colour,depth,trace,state...);
    }
private:
    // A sparse partition uses one extra SIMD pass per additional distinct
    // path in the busiest lane. Identical paths share their continuation.
    // The centre or largest piece never decides the colour of the others.
    struct Portion {Leg path;double area;};
    using Schedule=std::vector<Path>;
    static bool equal(const Leg& a,const Leg& b){
        const auto x=a.light.power,y=b.light.power;
        return a.stop==b.stop&&x.x==y.x&&x.y==y.y&&x.z==y.z&&a.light.clear==b.light.clear;
    }
    __attribute__((noinline)) Schedule schedule(V colour,F depth)const{
        Schedule batch(1,Path{colour,depth,F(0),F(1),true});
        std::vector<Portion> pieces;
        for(const auto& d:divided){
            const auto i=d.lane;
            pieces.clear();
            d.region.each([&](const Leg& leg,double a){
                for(auto& p:pieces)if(equal(p.path,leg)){p.area+=a;return;}
                pieces.push_back({leg,a});
            });
            std::stable_sort(pieces.begin(),pieces.end(),[](const auto& a,const auto& b){return a.area>b.area;});
            while(batch.size()<pieces.size())batch.push_back({colour,depth,F(0),F(0),true});
            for(size_t k=0;k<pieces.size();++k){
                auto& row=batch[k];const auto& p=pieces[k];const auto c=p.path.light.power;
                row.colour.x.v[i]=float(std::sqrt(std::max(0.,c.x)));
                row.colour.y.v[i]=float(std::sqrt(std::max(0.,c.y)));
                row.colour.z.v[i]=float(std::sqrt(std::max(0.,c.z)));
                if(p.path.stop>0.f)row.depth.v[i]=p.path.stop;
                double before=0.;
                for(const auto& h:pieces)if(h.path.stop>0.f&&h.path.stop<row.depth.v[i])before+=h.area;
                row.obscured.v[i]=float(before);
                row.weight.v[i]=float(p.area);
            }
        }
        // A SIMD operation may consult neighbouring lanes. Even an
        // inactive lane must supply one real path, never a mixture.
        for(size_t k=1;k<batch.size();++k){
            auto& lane=batch[k];
            const auto used=lane.weight>0.f;
            lane.colour=sel(used,lane.colour,batch.front().colour);
            lane.depth=sel(used,lane.depth,batch.front().depth);
            lane.obscured=sel(used,lane.obscured,batch.front().obscured);
        }
        return batch;
    }
    template<class Trace,class... State> __attribute__((noinline))
    Reading resolve(V colour,F depth,Trace& trace,State&... state)const{
        const auto initial=std::make_tuple(state...);
        auto batch=schedule(colour,depth);
        V power(0);F range(0);
        // Trace the largest pieces last so that any auxiliary hit record
        // belongs to the dominant ray. Depth is exported only to consumers
        // that require a single distance, after transport is complete.
        for(size_t k=batch.size();k--!=0;){
            if(k+1!=batch.size())std::tie(state...)=initial;
            const auto& q=batch[k];
            const Terminal result=trace(q);
            power=power+mask(energy(result.developed)*q.weight,q.weight>0.f);
            if(!k)range=result.depth;
        }
        return Reading({{sqrtF(power.x),sqrtF(power.y),sqrtF(power.z)},range});
    }
};
}
