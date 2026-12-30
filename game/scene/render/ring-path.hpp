#pragma once
// The rings of Aurelia along one ray, in front of the planet and behind it.
#include "rings.hpp"
namespace peri {
inline F ringPencil(const ringsim::Ring& ring,V d,V& color,F& depth,F pixel,ringsim::Particles* rocks,F distant,F shadow,V backdrop,F after=0,bool farSide=false){
    ringsim::Column tail;
    auto q=ring.path(d,distant,tail);
    if(farSide){
        q.entry=hi(q.entry,after);
        tail.entry=hi(tail.entry,after);
    }
    F back=0;
    if(any(tail.exit>tail.entry))
        back=ring.integrate(d,color,depth,pixel,tail,shadow,backdrop,rocks,true);
    F t=q.exit;
    Mask m=(t>0)&(q.entry<t);
    if(!any(m))return back;
    F front=ring.integrate(d,color,depth,pixel,q,shadow,backdrop,rocks,farSide);
    return back*(1-front)+front;
}
inline F rings(const ringsim::Ring& ring,V d,V& color,F& depth,F pixel,ringsim::Particles* rocks,F distant,F shadow,V backdrop,F after=0,bool farSide=false){
    if(ring.detector.count&&!rocks){
        F opacity;
        auto trace=[&](V ray,V& value){
            return ringPencil(ring,ray,value,depth,pixel,nullptr,distant,shadow,backdrop,after,farSide);
        };
        if(ring.edge(d,color,pixel,distant,after,opacity,trace))return opacity;
    }
    return ringPencil(ring,d,color,depth,pixel,rocks,distant,shadow,backdrop,after,farSide);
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
        alpha=rings(model,d,color,far,pixel,nullptr,far,1,color,center,true);
    }
};

}
