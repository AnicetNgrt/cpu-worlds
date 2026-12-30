#pragma once
// Included inside peri::geo::littoral, after Incident and WaterColumn.
// Register the active camera only for the current thread and packet.
// No packet may retain a reference after renderStrided has returned.
namespace passage {
struct Optics {
    using Filter=void (*)(Optics&,const Incident&,V,V,V,V,F,F,F,F,F,F,F,F,bool,V&);
    const void* owner;
    Filter filter;
    using Interaction=F (*)(const Optics&,V,F,F,V&,F&);
    Interaction event=nullptr;
    using Reflection=void (*)(const Optics&,const Incident&,V,V,V,F,F,F,V&,F&,F&);
    Reflection gleam=nullptr;
    int x,y;
    bool stones;
    F pixel;
    F source,plane,weight;
    __attribute__((noinline)) void sample(
            const Incident& light,V ray,V n,V wave,V slope,F angle,F depth,F share,
            F receiver,F surface,F pigment,F sediment,F warmth,bool bands,V& body){
        auto live=(share>0.f)&(depth>.001f)&(surface>.002f);
        if(!any(live))return;
        source=receiver;
        plane=sel(live,surface,receiver);
        weight=mask(share,live);
        const F cosT=sqrtF(.4375f+.5625f*sq(angle));
        V refracted=norm(ray*.75f-wave*(cosT-.75f*angle));
        F vertical=hi(.42f,-dot(n,refracted)+dot(slope,refracted)*.68f);
        F reach=depth/vertical;
        filter(*this,light,ray,refracted,n,wave,depth,weight,plane,reach,pixel,pigment,sediment,warmth,bands,body);
    }
};
inline thread_local Optics* path=nullptr;
struct Scope {
    Optics position;
    Optics* previous;
    Scope():previous(path){path=nullptr;}
    ~Scope(){path=previous;}
};
}
