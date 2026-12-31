#pragma once
// The rings of Aurelia along one ray, in front of the planet and behind it.
#include "rings.hpp"
namespace peri {
inline F ringPencil(const ringsim::Ring& ring,V d,V& color,F& depth,F pixel,F distant,F after=0){
    ringsim::Column tail;
    auto q=ring.path(d,distant,tail);
    after=after-ring.advance;
    q.entry=hi(q.entry,after);tail.entry=hi(tail.entry,after);
    F back=0;if(any(tail.exit>tail.entry))back=ring.lay(d,color,depth,pixel,tail);
    if(!any((q.exit>0)&(q.entry<q.exit)))return back;
    const F front=ring.lay(d,color,depth,pixel,q);
    return back*(1-front)+front;
}
inline F rings(const ringsim::Ring& ring,V d,V& color,F& depth,F pixel,F distant,F after=0){
    if(ring.detector.count){
        F opacity;const auto trace=[&](V ray,V& value){F z=depth;return ringPencil(ring,ray,value,z,pixel,distant,after);};
        if(ring.edge(d,color,pixel,distant,after,opacity,trace))return opacity;
    }
    return ringPencil(ring,d,color,depth,pixel,distant,after);
}
// The atmospheric sphere lies entirely inside the annular hole. A
// tangent sightline can cross ring, gas and ring again. Put the far arc
// behind the entire atmospheric transfer even when the first 46 percent
// of the gas has not yet been reached. The pressure horizon is opaque,
// so only the thin band around the limb needs two compositing passes.
struct Limb {
    F stop,alpha;
    explicit Limb(F distant):stop(distant),alpha(0){}
    inline void behind(const ringsim::Ring& model,V d,F pixel,V& color,F distant){
        constexpr float base=Aurelia::R+Aurelia::bottom,cap=Aurelia::R+Aurelia::top;
        F center=-dot(model.p,d);
        V closest=model.p+d*center;
        F r2=dot(closest,closest);
        auto grazing=(center>0)&(center<distant)&(r2>base*base)&(r2<cap*cap);
        if(!any(grazing))return;
        stop=sel(grazing,center,distant);
        F far=mask(distant,grazing);
        F none=far;alpha=rings(model,d,color,none,pixel,far,center);
    }
};

}
