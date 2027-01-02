#pragma once
#include "simd.hpp"
#include "optical-section.hpp"

namespace peri::footprint {

// Scene colours on either side of the detector use square-root primaries.
// Coverage belongs to power. A lane owns its aperture until the entire
// depth traversal ends. The usual unsplit path stays in SIMD registers.
class Detector {
    Layer<V,F> cell{V(0.f),F(1.f)};
    struct RGB {
        double x,y,z;
        RGB operator+(RGB q)const{return {x+q.x,y+q.y,z+q.z};}
        RGB operator*(double w)const{return {x*w,y*w,z*w};}
    };
    using Ray=Layer<RGB,double>;
    using Parts=OpticalSection<Ray>;
    struct Split {unsigned lane;Parts region;};
    std::vector<Split> divided;
    static V energy(V v){
        return {sq(hi(0.f,v.x)),sq(hi(0.f,v.y)),sq(hi(0.f,v.z))};
    }
    static Ray get(const Layer<V,F>& path,unsigned i){
        const V& c=path.power;
        return {{c.x.v[i],c.y.v[i],c.z.v[i]},path.clear.v[i]};
    }
    static Ray join(const Ray& a,const Ray& b){return a.clear>0.?a.over(b):a;}
    __attribute__((noinline)) void uniform(const Layer<V,F>& path){
        for(auto& q:divided){
            const auto part=get(path,q.lane);
            q.region.apply([&](const Ray& a){return join(a,part);});
        }
    }
    __attribute__((noinline)) void split(unsigned bits,const Layer<V,F>& full,F area,F u,F v){
        while(bits){
            const unsigned i=__builtin_ctz(bits);
            bits&=bits-1;
            auto p=divided.begin();
            while(p!=divided.end()&&p->lane!=i)++p;
            if(p==divided.end()){
                divided.push_back({i,Parts(get(cell,i))});
                p=divided.end()-1;
            }
            const auto part=get(full,i);
            const auto edge=BeamCut::edge(u.v[i],v.v[i],area.v[i]);
            p->region.apply(edge,[&](const Ray& a){return join(a,part);});
            const auto value=p->region.measure().value();
            cell.power.x.v[i]=float(value.power.x);cell.power.y.v[i]=float(value.power.y);
            cell.power.z.v[i]=float(value.power.z);cell.clear.v[i]=float(value.clear);
        }
    }
public:
    F clear()const{return cell.clear;}
    void through(const Layer<V,F>& path){
        if(!divided.empty())uniform(path);
        cell=cell.over(path);
    }
    // A material filling the entire aperture, possibly translucent.
    void attenuate(V incoming,F opacity){
        const F a=sat(opacity);
        through({mask(energy(incoming)*a,(cell.clear>0.f)&(a>0.f)),1.f-a});
    }
    // A geometrical footprint. The two axes point into the occupied side.
    // The full transfer may itself be glass, light or a volume segment.
    void project(const Layer<V,F>& full,F area,F u,F v){
        const Mask whole=(area>0.f)&(~(area<1.f))&(cell.clear>0.f);
        const Mask partial=(area>0.f)&(area<1.f)&(cell.clear>0.f);
        if(whole)through({mask(full.power,whole),sel(whole,full.clear,F(1.f))});
        if(partial)split(partial,full,area,u,v);
    }
    void cover(V incoming,F area,V inward,const Vec& right,const Vec& up){
        const Mask partial=(area>0.f)&(area<1.f)&(cell.clear>0.f);
        if(!partial){attenuate(incoming,area);return;}
        project({energy(incoming),F(0.f)},area,dot(inward,V(right)),dot(inward,V(up)));
    }
    void emit(V incoming){through({energy(incoming),F(1.f)});}
    void background(V incoming){
        cell={cell.apply(mask(energy(incoming),cell.clear>0.f)),F(0.f)};
        divided.clear();
    }
    V read()const{
        return {sqrtF(cell.power.x),sqrtF(cell.power.y),sqrtF(cell.power.z)};
    }
    static V partition(V covered,V exposed,F fraction){
        Detector d;d.attenuate(covered,fraction);d.background(exposed);
        return d.read();
    }
};
}
