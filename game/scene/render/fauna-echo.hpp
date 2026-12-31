#include "parts.hpp"
// Called once after reflection and local wave displacement, before
// Fresnel weighting. The ocean continues to own the glint, shore, ice,
// attenuation of the water column, and bleaching by air and foam.
IN_FAUNA static void reflect(const Optics& port,const Incident& field,V eye,V ray,V n,
                    F range,F roughness,F coverage,V& environment,
                    F& obscuredWhite,F& obscuredAmber)
#ifdef PART_FAUNA
{
    const auto& group=*static_cast<const HabitatWater*>(port.owner);
    const auto& bin=group.packet(port.x,port.y);
    auto active=(coverage>0.f)&(range>.002f);
    if(!any(active))return;
    F start=mask(range,active);
    V from=eye*start;
    F footprint=port.pixel*start;
    // Both light rays and the reflected ray leave the local surface
    // upward. A submerged hull cannot supply a cast or a reflection.
    // Keep an independent visibility bound per sample. A ray that
    // can see the nose clear the surface must not enable an adjacent
    // ray to look through the back of a wave.
    decltype(active) above{};
    for(auto j:bin.members){
        const auto& shape=group.subjects[j];
        if(shape.kind!=Species::tidal||!shape.swim.packet(port.x,port.y))continue;
        V aim=V(shape.center)-from;
        above=above|(active&(dot(n,aim)+shape.freeboard+footprint>0.f)&
                     (dot(aim,aim)<sq(Roll::visibleWater+shape.radius+footprint+1.f)));
    }
    if(!any(above))return;
    auto cast=[&](V direction,V power){
        auto alive=above&(dot(n,direction)>.001f)&(power.x+power.y+power.z>0.f);
        F shade=0.f;
        if(!any(alive))return shade;
        for(auto j:bin.members){
            auto& shape=group.subjects[j];
            if(shape.kind!=Species::tidal||!shape.swim.packet(port.x,port.y))continue;
            V aim=V(shape.center)-from;
            F t=dot(aim,direction);
            V miss=aim-direction*t;
            auto near=alive&(t>-shape.radius)&(t<Roll::visibleWater+shape.radius)&
                     (dot(miss,miss)<sq(shape.radius+footprint))&(shade<1.f);
            if(!any(near))continue;
            // Project the finite source onto the reflecting patch and
            // use the actual silhouette of each piece of the animal.
            F cone=footprint*.59f+hi(0.f,t)*.0046f;
            F bias=hi(.00082f,.056f*cone);
            F blocked=0.f;
            bool keyed=group.light.aligned(direction);
            SolarQuery reach(group.light,-aim,t,cone);
            if(keyed&&!reach.possible(shape.umbra))continue;
            for(int g=shape.branches;g<shape.stop;g++){
                auto& pack=group.branches[g];
                if(keyed?!reach.possible(pack.umbra):!pack.casts(from,direction,cone,bias))continue;
                for(int i=pack.first;i<pack.last;i++)
                    blocked=hi(blocked,group.parts[i].cast(from,direction,cone,bias));
                if(!any(near&(blocked<1.f)))break;
            }
            F bound=smooth(Roll::visibleWater,Roll::visibleWater-3.f,t);
            shade=hi(shade,mask(blocked*bound*shape.alpha,near));
        }
        return shade*coverage;
    };
    obscuredWhite=cast(key(),field.primary);
    obscuredAmber=cast(sunlight(),field.secondary);
    // A rough reflecting surface widens the cone only on the segment
    // above the wave. The camera footprint and facet slope are independent.
    auto live=above&(dot(ray,n)>.001f);
    if(!any(live))return;
    F sigma=.67f*roughness;
    F angular=sqrtF(sq(port.pixel)+sq(1.7f*sigma/(start+1.7f)));
    WetRay turned(from,ray,start,F(Roll::visibleWater),angular);
    Hit contact{};
    if(!turned.trace(group,bin,port.x,port.y,live,contact))return;
    Surface skin(contact,angular);
    V point=turned.point(contact.t);
    auto light=[&](V direction,V energy){
        if(!any((contact.alpha>0.f)&(dot(skin.normal,direction)>0.f)&
                (energy.x+energy.y+energy.z>0.f)))return V(0);
        F open=group.self(bin,contact,point,direction,angular*contact.t);
        return skin.response(direction,-ray)*energy*open;
    };
    V bounced=light(key(),field.primary)+light(sunlight(),field.secondary)+
              (field.sky+field.artificial)*skin.aperture*skin.color*skin.color;
    F fraction=mask(contact.alpha*coverage,live);
    V adjusted=geo::submerged::positiveRoot(mix(environment*environment,bounced,fraction));
    environment=sel(fraction>0.f,adjusted,environment);
}
#else
;
#endif
