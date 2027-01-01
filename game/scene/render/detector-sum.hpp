#pragma once
#include "simd.hpp"
#include "footprint.hpp"

namespace peri::footprint {

// Scene colours on either side of the detector use square-root primaries.
// Coverage belongs to power. Keep uncovered paths open through the full
// depth traversal, including when a nearer body covers only part of a ray.
// A new layer has only one source of light at every angular resolution.
class Detector {
    Layer<V,F> cell{V(0.f),F(1.f)};
    static V energy(V v){
        return {sq(hi(0.f,v.x)),sq(hi(0.f,v.y)),sq(hi(0.f,v.z))};
    }
public:
    F clear()const{return cell.clear;}
    void through(const Layer<V,F>& path){cell=cell.over(path);}
    void cover(V incoming,F area){
        const F a=sat(area);
        through({mask(energy(incoming)*a,(cell.clear>0.f)&(a>0.f)),1.f-a});
    }
    void emit(V incoming){through({energy(incoming),F(1.f)});}
    void background(V incoming){
        cell={cell.apply(mask(energy(incoming),cell.clear>0.f)),F(0.f)};
    }
    V read()const{
        return {sqrtF(cell.power.x),sqrtF(cell.power.y),sqrtF(cell.power.z)};
    }
    static V partition(V covered,V exposed,F fraction){
        Detector d;d.cover(covered,fraction);d.background(exposed);
        return d.read();
    }
};
}
