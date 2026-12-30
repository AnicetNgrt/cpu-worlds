#pragma once
#include "metal.hpp"
namespace peri {
struct Orbit {
    V a,b,c;
    F sn,cs;
    F time,pulses[2],signal;
    V light,edge,zenith;
    explicit Orbit(float seconds){
        c=norm(V(.536f,.442f,-.715f));
        a=norm(cross(c,V(0,1,0)));
        b=cross(a,c);
        sn=std::sin(seconds*.153f);
        cs=std::cos(seconds*.153f);
        time=seconds;
        // Light directions and blink phases stay fixed for the row task.
        pulses[0]=.64f+.37f*sine(time*3.75f-.923f*2);
        pulses[1]=.64f+.37f*sine(time*3.75f+.923f*2);
        signal=.85f+.16f*sine(time*3.1f);
        light=local(key());
        edge=local(sunlight());
        zenith=local(V(0,1,0));
    }
    V local(V p)const{return V(dot(p,a),dot(p,b),dot(p,c));}
    V wheel(V p)const{return V(cs*p.x+sn*p.y,cs*p.y-sn*p.x,p.z);}
    V world(V p)const{return a*p.x+b*p.y+c*p.z;}
    V stator(V p)const{return V(cs*p.x-sn*p.y,cs*p.y+sn*p.x,p.z);}
};
inline F bevel(F a,F b,float k){
    return hi(hi(a,b),.70710678f*(a+b)+k);
}
inline F radius(V p){return sqrtF(p.x*p.x+p.y*p.y);}
struct Sector {
    F x,y,r;
    explicit Sector(V p){
        F x0=absF(p.x),y0=absF(p.y);
        F u=hi(x0,y0), v=lo(x0,y0);
        x=hi(u,.70710678f*(u+v));
        y=lo(v,.70710678f*(u-v));
        r=radius(p);
    }
};
// A beveled toroidal corridor, eight laboratories, pressure bridges,
// and two concentric tracks. These rotate independently of the spine.
inline F habitat(V p){
    Sector s(p);
    F z=absF(p.z);
    F hall=bevel(absF(s.r-.578f)-.061f,z-.058f,.014f);
    F pod=bevel(hi(absF(s.x-.579f)-.077f,s.y-.087f),z-.081f,.012f);
    F spine=hi(hi(s.y-.012f,s.x-.57f),z-.016f);
    F brace=hi(hi(absF(s.y-(s.x-.27f)*.274f)*.964f-.005f,s.x-.517f),z-.008f);
    spine=lo(spine,brace);
    F rail=hi(absF(s.r-.686f)-.012f,z-.021f);
    F truss=hi(hi(absF(s.x-.621f)-.065f,s.y-.028f),z-.014f);
    F track=hi(absF(s.r-.453f)-.013f,z-.024f);
    return lo(lo(hall,pod),lo(lo(spine,track),lo(rail,truss)));
}
inline F port(V p){
    F r=radius(p),z=absF(p.z);
    F tower=bevel(r-.091f,z-.61f,.014f);
    F conduit=hi(hi(absF(absF(p.x)-.092f)-.012f,absF(p.y)-.018f),z-.573f);
    tower=lo(tower,conduit);
    F bridge=bevel(r-.155f,z-.103f,.024f);
    F decks=hi(absF(z-.17f)-.024f,r-.131f);
    F stack=bevel(absF(z-.379f)-.082f,r-.125f,.018f);
    F antenna=hi(z-.923f,r-.015f);
    F beacon=hi(absF(z-.747f)-.019f,r-.047f);
    F docking=hi(absF(z-.575f)-.061f,r-.112f);
    F can=bevel(hi(absF(absF(p.y)-.112f)-.036f,absF(p.x)-.043f),absF(p.z-.421f)-.157f,.013f);
    docking=lo(docking,can);
    return lo(lo(bridge,tower),lo(lo(decks,stack),lo(docking,lo(antenna,beacon))));
}
inline F arrays(V p){
    F ax=absF(p.y),ay=absF(p.x),z=absF(p.z+.392f);
    F col=absF(ax-.516f);
    F solar=hi(hi(hi(col-.308f,.011f-absF(col-.104f)),absF(ay-.127f)-.093f),z-.011f);
    F mast=hi(hi(ax-.85f,ay-.021f),z-.023f);
    F ends=hi(hi(absF(ax-.276f)-.016f,ay-.213f),z-.019f);
    return lo(mast,lo(solar,ends));
}
inline F shell(V p,const Orbit& orbit) {
    return lo(habitat(orbit.wheel(p)),lo(port(p),arrays(p)));
}
// Boxes conservatively bound every port and array primitive. Only when
// the packet's current minimum is larger can a missing field contribute.
template<class M>
__attribute__((always_inline)) inline F shadowShell(V p,const Orbit& orbit,M enable){
    F h=habitat(orbit.wheel(p));
    V q=absV(p);
    F core=hi(hi(q.x,q.y)-.156f,q.z-.924f);
    if(any(enable&(core<h)))h=lo(h,port(p));
    F array=hi(hi(q.x-.221f,q.y-.851f),absF(p.z+.392f)-.024f);
    if(any(enable&(array<h)))h=lo(h,arrays(p));
    return h;
}
inline F nightline(F phase,float sharp,F footprint) {
    F s=absF(frac(phase+.5f)-.5f);
    F a=sat(.5f+(sharp-s)/hi(.0001f,footprint));
    return mix(a,F(sharp*2),smooth(.39f,.94f,footprint));
}
template<class M>
inline V hullPaint(V p,V g,V ray,const Orbit& orbit,F size,M found){
    V rot=orbit.wheel(p);
    Sector v(rot);
    F r=v.r,az=absF(p.z),ax=absF(p.y),ay=absF(p.x);
    F h=habitat(rot),core=port(p),array=arrays(p);
    size=size*lo(3.49f,1/hi(.22f,absF(dot(g,ray))));
    auto isWheel=(h<core)&(h<array), isArray=(array<core)&(array<h);
    V snow(.731f,.772f,.82f),aluminum(.369f,.429f,.52f),iron(.093f,.123f,.173f);
    V copper(.802f,.405f,.116f),amber(1.24f,.566f,.152f),teal(.15f,.916f,1.32f);
    V c(0), light(0);
    F bands=0,panels=0;
    if(any(found&(sel(isWheel|isArray,F(0),F(1))>0))){
        // Stacked pressure cylinders and azimuthal instrument bays.
        bands=nightline(az*27,.089f,size*26);
        F barrel=nightline((p.x+p.y*.41f)*21.f,.037f,size*21);
        F ribs=nightline(p.x*39.f,.164f,size*39.f);
        F hull=smooth(.08f,.116f,r);
        c=mix(aluminum,snow,hull)*(1-.58f*bands-.23f*barrel);
        c=mix(c,iron+aluminum*(.24f+.61f*ribs),band(az,.495f,.608f,size));
        c=mix(c,aluminum*(.4f+.32f*ribs),band(az,.218f,.298f,size));
        c=mix(c,aluminum,above(az-.625f,size));
        c=mix(c,mix(copper,iron,.31f+.46f*bands),band(az,.305f,.438f,size));
        F deckLights=nightline(az*41,.157f,size*39)*smooth(.102f,.136f,r);
        deckLights=deckLights*nightline((p.x+p.y)*61,.47f,size*61);
        light=teal*deckLights*orbit.signal;
        light=light+amber*(.61f*bell((az-.611f)*194.f)+.71f*bell((az-.745f)*219.f));
        light=light+teal*(nightline(p.y*86,.21f,size*85)*bell((az-.29f)*213.f));
        c=mix(c,V(1),above(az-.899f,size));
    }
    if(any(found&isArray)){
        // Subdivided sails, bus rails and gold perimeter trim.
        F panelGrid=hi(nightline((ax-.215f)*35,.047f,size*34),nightline((ay-.034f)*37.6f,.054f,size*37));
        F dark=nightline(ax*9.97f,.039f,size*10);
        F bus=smooth(.026f,.034f,ay)*smooth(.223f,.213f,ay)*smooth(.823f,.807f,ax);
        V panel=mix(V(.057f,.099f,.211f),V(.204f,.34f,.602f),sat(.23f+.54f*panelGrid+ax*.32f));
        panel=mix(panel,copper,dark*.93f);
        F trim=smooth(.03f,.024f,ay);
        V rail=mix(copper,iron+V(.086f,.132f,.161f),trim);
        c=sel(isArray,mix(rail,panel,bus),c);
        light=sel(isArray,amber*(.45f*dark*(1-bus)),light);
    }
    if(any(found&isWheel)){
        // Segmented outer hull, illuminated inner ribbon and pressure windows.
        panels=nightline(v.y*32,.049f,size*32);
        F gasket=nightline(v.r*20,.059f,size*20);
        F beams=nightline(az*47,.137f,size*47);
        F window=nightline(v.y*67,.221f,size*67);
        F labs=smooth(.092f,.084f,v.y);
        V cladding=mix(snow,aluminum,labs);
        cladding=mix(cladding,iron,sat(.66f*panels+.31f*gasket));
        cladding=cladding*(1-.46f*beams*smooth(.52f,.61f,r));
        cladding=mix(aluminum,cladding,band(r,.503f,.648f,size));
        cladding=mix(cladding,copper,band(v.y,.052f,.073f,size));
        cladding=mix(cladding,iron+V(.053f)*panels,labs*above(.052f-az,size));
        cladding=mix(cladding,iron,above(.026f-az,size)*above(r-.517f,size));
        F track=.78f*bell((r-.456f)*136.f)+.54f*bell((r-.69f)*177.f);
        track=track*sat(.79f+.51f*panels);
        F seam=bell((az-.008f)*185.f)*smooth(.488f,.537f,r);
        F roof=bell((r-.545f)*241.f)+.43f*bell((r-.608f)*229.f);
        F passing=pow16(sat((rot.x*.86f+rot.y*.51f)/hi(.115f,r)));
        V lamps=teal*(track*(.76f+passing*.73f)+seam*(.23f+.71f*window)+roof*(.53f+.41f*panels));
        F deck=nightline(az*43.f,.259f,size*43.2f);
        F strips=nightline(r*51.f,.29f,size*51.f);
        lamps=lamps+amber*(labs*window*.91f*smooth(.457f,.526f,r)*mix(deck,strips,absF(g.z)));
        c=sel(isWheel,cladding,c);
        light=sel(isWheel,lamps,light);
    }
    V k=orbit.light,rim=orbit.edge;
    F ao=sat(.36f+.64f*shadowShell(p+g*.063f,orbit,found)/.063f);
    F shadow=1;
    F step=.021f;
    // A shadow ray can only affect a lit foreground contact.
    auto lit=found&(dot(g,k)>0);
    for(int i=0;i<6 && any(lit&(shadow>0));i++){
        F gap=shadowShell(p+g*.006f+k*step,orbit,lit&(shadow>0));
        shadow=lo(shadow,sat(7.f*gap/step));
        step=step+hi(gap,.007f);
    }
    F metal=sel(isArray,.365f,sel(isWheel,.472f,.741f));
    F roughness=sel(isArray,.221f,sel(isWheel,.419f+.084f*panels,.361f+.14f*bands));
    F footprint=lo(.092f,72.f*sq(size));
    Metal plate(g,ray,c,metal,roughness,footprint);
    V irradiance=plate.ambient(orbit.zenith)+plate.light(k)*V(1.63f,1.599f,1.52f)*(.11f+.89f*shadow);
    irradiance=irradiance+plate.light(rim)*V(1.27f,.579f,.19f);
    V reflection=V(.002f,.021f,.046f)*(sat(1-absF(r-.5f)*3.49f));
    V result=displayMetal((irradiance+reflection)*ao+light*light);
    return result+V(.017f,.057f,.095f)*pow5(1-plate.nv);
}

// Restrict each distance query to the intersection of its axial slab
// and its finite bounding cylinder. Work on a packet stops as soon as
// its final ray has either crossed the solid or left the interval.
template<class Field>
inline void tracePart(V a,V w,F near,F far,F radiusBound,float center,float extent,F eps,
                      Field field,F& closest){
    F inv=1/sel(absF(w.z)<1.e-7f,1.e-7f,w.z);
    F mid=(center-a.z)*inv,span=absF(inv)*(extent+eps);
    F low=hi(near,mid-span),high=lo(lo(far,mid+span),closest);
    auto active=low<high;
    if(!any(active))return;
    F wd2=hi(.0000001f,w.x*w.x+w.y*w.y);
    F projected=-(a.x*w.x+a.y*w.y)/wd2;
    F rad=sq(radiusBound+eps)-sq(a.x+projected*w.x)-sq(a.y+projected*w.y);
    F reach=sqrtF(rad/wd2);
    low=hi(low,projected-reach);
    high=lo(high,projected+reach);
    active=low<high;
    F t=low;
    for(int i=0;i<48 && any(active);++i){
        F h=field(a+w*t);
        closest=sel(active&(h<eps),t,closest);
        t=t+h;
        active=active&(h>eps)&(t<high);
    }
}
inline void station(const Orbit& frame,V eye,V ray,F pixel,V& color,F& depth){
    const float R=meridian.radius;
    V p=(eye-V(meridian.pos))*(1.f/R);
    F t=-dot(p,ray); V q=p+ray*t;
    F d2=dot(q,q);
    auto visible=(t>0)&(d2<1)&(t*R<depth+R);
    if(!any(visible))return;
    V a=frame.local(q),w=frame.local(ray);
    F eps=lo(.012f,hi(.00022f,pixel*t*.51f));
    F span=sqrtF(1-d2),near=hi(-span,-t),far=lo(span,depth*(1.f/R)-t);
    F hit=2;
    tracePart(a,w,near,far,.16f,0,.931f,eps,port,hit);
    tracePart(frame.wheel(a),frame.wheel(w),near,far,.72f,0,.088f,eps,habitat,hit);
    tracePart(a,w,near,far,.87f,-.392f,.026f,eps,arrays,hit);
    auto found=visible&(hit<1);
    if(any(found)){
        V pos=a+w*hit;
        // The refinement stencil reaches less than eight hit radii.
        // In a coherent packet skip fields whose distance bounds keep
        // them clear of every probe throughout that stencil.
        F span=eps*17.f+.00005f;
        F hp=port(pos),hs=arrays(pos),hw=habitat(frame.wheel(pos));
        Contact c;
        if(!any(found&(lo(hp,hs)<span))){
            c=refine(pos,w,eps,[&](V u){return habitat(frame.wheel(u));});
        }else if(!any(found&(lo(hw,hs)<span))){
            c=refine(pos,w,eps,port);
        }else if(!any(found&(lo(hw,hp)<span))){
            c=refine(pos,w,eps,arrays);
        }else c=refine(pos,w,eps,[&](V u){return shell(u,frame);});
        V paint=hullPaint(c.p,c.n,w,frame,pixel*(t+hit),found);
        color=sel(found,mix(color,paint,c.alpha),color);
        depth=sel(found,(t+hit)*R,depth);
    }
    F limit=depth*(1.f/R)-t;
    F plane=lo(limit,-a.z/sel(absF(w.z)<1.e-5f,1.e-5f,w.z));
    V disc=a+w*plane;
    F width=radius(disc);
    F belt=(.236f/(1+148*sq(width-.571f))+.139f/(1+434*sq(width-.453f)))*bell(disc.z*7);
    V glow=V(.079f,.691f,1.23f)*belt;
    for(float side:{-.923f,.923f}){
        V z=a-V(0,0,side);
        F h=lo(limit,-dot(z,w));V radial=z+w*h;
        F dist2=dot(radial,radial);
        F pulse=frame.pulses[side>0];
        F lamp=pulse*(.29f/(1+435.f*dist2)+1.62f/(1+6450.f*dist2));
        glow=glow+V(1.53f,.455f,.126f)*lamp;
    }
    color=color+mask(glow*smooth(1,.83f,d2),visible);
}
}
