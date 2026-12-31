#pragma once
#include "parts.hpp"
#include "fauna-refract.hpp"
namespace peri::fauna {
struct HabitatWater:Roll {
    using Roll::Roll;
    using Optics=geo::littoral::passage::Optics;
    using Incident=geo::littoral::Incident;
    static constexpr float edge=.005f;
    IN_FAUNA static void below(Optics& port,const Incident& power,V eye,V ray,V n,V wave,F depth,F share,
                      F surface,F length,F pixel,F pigment,F sediment,F warmth,bool bands,V& body)
#ifdef PART_FAUNA
    {
        const auto& group=*static_cast<const HabitatWater*>(port.owner);
        const auto& bin=group.packet(port.x,port.y);
        auto live=(share>0.f)&(length>.00026f);
        WetRay segment(eye*mask(surface,live),sel(live,ray,eye),
                mask(surface,live),mask(length,live),pixel);
        Hit contact;
        if(!segment.trace(group,bin,port.x,port.y,live,contact))return;
        // The extra spectral column belongs only to a successful
        // subsurface hit. Leave the existing seabed calculation alone.
        const F shelf=smooth(1390.f,51.f,depth),reef=smooth(228.f,1.f,depth);
        V loss(.284f,.067f,.051f),deep;
        if(bands){
            geo::littoral::WaterColumn column(shelf,reef,sediment,warmth,pigment);
            loss=column.loss;
            deep=geo::littoral::root(column.rho)*(power.white*(1.f+.042f*pigment));
        }else{
            deep=mix(V(.009f,.056f,.151f),V(.019f,.257f,.395f),shelf);
            deep=mix(deep,V(.009f,.515f,.445f),reef);
            deep=deep*(power.white*(1+.054f*pigment));
        }
        Surface skin(contact,pixel);
        F meters=lo(segment.limit,hi(0.f,contact.t-segment.start));
        V point=segment.entry+ray*meters;
        F height=hi(0.f,-dot(ray,n)*meters);
        F width=contact.t*pixel;
        // A light path consists of the terminating patch, one incident
        // segment to the wave and one view segment. The two stars have
        // distinct incidence, transmission, visibility and path length.
        auto transmission=[&](F distance){
            using geo::littoral::attenuation;
            return V(attenuation(loss.x*distance),attenuation(loss.y*distance),attenuation(loss.z*distance));
        };
        auto light=[&](V incoming,V source){
            geo::submerged::Beam beam;
            beam.refract(incoming,source,wave);
            V visibility(0);
            if(any((contact.alpha>0.f)&(dot(skin.normal,beam.direction)>0.f)&
                   (beam.source.x+beam.source.y+beam.source.z>0.f))){
                F open=group.self(bin,contact,point,beam.direction,width);
                F path=height/hi(.35f,dot(beam.direction,n));
                visibility=skin.response(beam.direction,-ray)*beam.source*transmission(meters+path)*open;
            }
            return visibility;
        };
        V reflected=light(key(),power.primary)+light(sunlight(),power.secondary);
        V incident=(power.sky+power.artificial)*skin.aperture*skin.color*skin.color;
        // The volume term comes from the same three bands and local silt
        // as the surrounding water. Existing whitecaps and surface glints
        // are composited by the caller after this subsurface return.
        V diffuse=transmission(meters+height/.813f);
        V base=deep*deep;
        V wet=reflected+base+(incident-base)*diffuse;
        F a=mask(contact.alpha,live);
        auto raw=geo::submerged::positiveRoot(mix(body*body,wet,a));
        body=sel(a>0.f,raw,body);
    }
#else
    ;
#endif
#include "fauna-echo.hpp"
    static F disturb(const Optics& port,V p,F span,F share,V& wave,F& variance){
        const auto& group=*static_cast<const HabitatWater*>(port.owner);
        const auto& bin=group.packet(port.x,port.y);
        V perturb(0);
        F foam=0;
        // A separate list keeps the original insertion order. The
        // additions and losses therefore round the same as the solver.
        for(int i=bin.wake;i>=0;i=group.channels[i].next){
            const auto& event=group.waves[group.channels[i].index];
            if(!event.plane.packet(port.x,port.y))continue;
            event.apply(p,span,share,perturb,foam,variance);
        }
        auto moving=dot(perturb,perturb)>0.f;
        if(any(moving))wave=sel(moving,norm(wave-perturb),wave);
        return foam;
    }
    void lane(Optics& port,int x,int y,F pixel)const{
        auto& current=geo::littoral::passage::path;
        current=nullptr;
        if(!school||!packet(x,y).basin)return;
        auto& layer=geo::submerged::view;
        port.owner=this;
        port.filter=below;
        port.event=packet(x,y).wake<0?nullptr:disturb;
        port.gleam=packet(x,y).echo?reflect:nullptr;
        port.x=x;port.y=y;
        port.stones=layer.active;
        port.pixel=pixel;
        port.source=port.plane=port.weight=F(0);
        if(!layer.active)layer.begin(true);
        current=&port;
    }
    // Freshwater publishes the complete mixed lake/channel column.
    // Replace just its bottom term. Return the original stone-bin flag
    // before Garden::draw, which owns a separate sparse index of beds.
    void freshwater(int x,int y,V eye,F pixel,V& color,F depth)const{
        auto* port=geo::littoral::passage::path;
        if(!port)return;
        auto& v=geo::submerged::view;
        auto compose=[&]{
            if(!v.active||!any(v.cover>0.f))return;
            auto live=(v.cover>0.f)&(v.path>.00026f)&(v.surface>.002f)&
                      (v.receiver<depth*1.e6f+edge);
            if(!any(live))return;
            port->weight=sel(live,v.cover,port->weight);
            port->plane=sel(live,v.surface,port->plane);
            port->source=sel(live,v.receiver,port->source);
            WetRay segment(eye*mask(v.surface,live),sel(live,v.refracted,eye),
                        mask(v.surface,live),mask(v.path,live),pixel);
            Hit contact;
            if(!segment.trace(*this,packet(x,y),x,y,live,contact))return;
            Surface skin(contact,pixel);
            F travel=contact.t-v.surface;
            color=v.through(color,travel,skin.color*skin.color,skin.normal,mask(contact.alpha,live));
        };
        compose();
        v.active=port->stones;
    }
    static F aperture(F depth){
        auto* port=geo::littoral::passage::path;
        if(!port)return depth;
        auto visible=(port->weight>.5f)&(absF(port->source-depth*1.e6f)<edge);
        return sel(visible,port->plane*1.e-6f,depth);
    }
};
}
