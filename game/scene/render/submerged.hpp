#pragma once
// The two freshwater columns can share a detector at an inlet. The
// foremost surface, foam, sky and reflected stars have already been
// rendered. A submerged solid replaces only the return below that
// surface. Store the two transfer paths independently through mixed
// pixels and interpolate in linear power at their common receiver.
namespace peri::geo::submerged {
inline V positiveRoot(V p){
    return {sqrtF(hi(0.f,p.x)),sqrtF(hi(0.f,p.y)),sqrtF(hi(0.f,p.z))};
}
inline F beer(F amount){
    F t=1.f/(1.f+.125f*amount);
    return sq(sq(sq(t)));
}
struct Beam {
    V direction,source;
    void refract(V axis,V emission,V n){
        F ci=sat(dot(axis,n)),ct=sqrtF(.4375f+.5625f*sq(ci));
        F rs=(.75f*ci-ct)/(.75f*ci+ct),rp=(ci-.75f*ct)/(ci+.75f*ct);
        direction=axis*.75f+n*(ct-.75f*ci);
        source=emission*((1.f-.5f*(sq(rs)+sq(rp)))*(ci/ct));
    }
    V diffuse(V normal)const{return source*sat(dot(direction,normal));}
};
struct Layer {
    bool ready=false;
    F cover=0,surface=0,path=0;
    V refracted=V(0);
    F vertical,entry,exit,pass,screen,foam,veil;
    Beam main,amber;
    V attenuation,scatter,ambient,illumination;
    V original,first,second,third,fourth;
    template<class Light>
    inline void begin(const Light& lamp,V n,V ray,V wave,F cosine,
                      V grade,F depth,F share,V loss,V u,V volume,
                      F incoming,F outgoing,V radiance){
        ready=true;
        cover=share;
        F ct=sqrtF(.4375f+.5625f*sq(cosine));
        refracted=norm(ray*.75f-wave*(ct-.75f*cosine));
        vertical=hi(.38f,-dot(refracted,n)+dot(grade,refracted)*.68f);
        path=depth/vertical;
        entry=incoming;exit=outgoing;
        attenuation=loss;scatter=u;
        ambient=lamp.field.sky+lamp.field.artificial;
        illumination=volume;
        main.refract(lamp.source.sun,lamp.field.primary,n);
        amber.refract(lamp.source.amber,lamp.field.secondary,n);
        original=radiance;
    }
    V replace(F meters,V albedo,V normal,F alpha)const{
        if(!ready)return V(0);
        F area=cover*sat(alpha);
        area=mask(area,(meters>0.f)&(meters<path));
        if(!any(area>0.f))return V(0);
        V lit=ambient+main.diffuse(normal)+amber.diffuse(normal);
        F depth=vertical*lo(path,hi(0.f,meters));
        // Same absorption, scattering, incident paths, surface escape
        // and diffuse internal reflection as the surveyed optical bed.
        auto band=[&](F loss,F u,F volume,F bottom,F rho){
            F scatter=(.084f+.17f*u)*u*(1.f-beer(depth*loss*(entry+1.03f*sqrtF(1.f+2.4f*u)*exit)));
            F transmit=beer(depth*loss*(entry+1.04f*sqrtF(1.f+5.4f*u)*exit))*sat(rho);
            F gain=1.f-1.7f*(scatter+transmit*.318309886f);
            return (1.633628f*scatter*volume+.52f*transmit*bottom)/hi(.41f,gain);
        };
        V value(band(attenuation.x,scatter.x,illumination.x,lit.x,albedo.x),
                band(attenuation.y,scatter.y,illumination.y,lit.y,albedo.y),
                band(attenuation.z,scatter.z,illumination.z,lit.z,albedo.z));
        // Each stored layer is affine in power or in its square root.
        // Reapply those exact same layers to the changed wet return.
        V a=positiveRoot(first*first+(value-original)*pass);
        V b=second+(a-first)*screen;
        V c=positiveRoot(third*third+(b*b-second*second)*foam);
        V e=fourth+(c-third)*veil;
        return sel(area>0.f,(e*e-fourth*fourth)*area,V(0));
    }
};
struct Receiver {
    bool active=false;
    // The dry first-hit test and the optical entry are distinct.
    // Residual wave displacement can put the latter behind a trough.
    F receiver=0;
    F cover=0,surface=0,path=0;
    V refracted=V(0);
    Layer still,current;
    void begin(bool enabled){
        active=enabled;
        cover=0;
        if(!enabled)return;
        still.ready=false;current.ready=false;
    }
    void publish(){
        if(!still.ready&&!current.ready)return;
        F a=still.ready?still.cover:F(0);
        F b=current.ready?current.cover:F(0);
        cover=sat(a+b);
        if(!any(cover>0.f))return;
        if(still.ready&&current.ready){
            F t=b/hi(1.e-12f,a+b);
            surface=mix(still.surface,current.surface,t);
            path=mix(still.path,current.path,t);
            refracted=norm(mix(still.refracted,current.refracted,t));
        }else{
            const Layer& q=still.ready?still:current;
            surface=q.surface;path=q.path;refracted=q.refracted;
        }
    }
    // front is the existing display-space sample; albedo is a linear
    // diffuse reflectance. meters starts at the optical surface and is
    // measured along refracted. Keep the primary depth at that surface.
    V through(V front,F meters,V albedo,V normal,F alpha=1.f)const{
        if(!active||!any(cover>0.f))return front;
        V change=still.replace(meters,albedo,normal,alpha)
                +current.replace(meters,albedo,normal,alpha);
        V power=front*front+change;
        F amount=absF(change.x)+absF(change.y)+absF(change.z);
        return sel((cover>0.f)&(amount>0.f),positiveRoot(power),front);
    }
};
inline thread_local Receiver view;
}
