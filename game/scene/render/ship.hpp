#pragma once
#include "metal.hpp"
namespace peri {
// Colors match the pilot identities in the navigation interface.
inline V livery(int id){
    static constexpr Vec colors[]={{255,144,98},{92,215,218},{202,148,255},{244,206,105},
                                    {134,169,255},{128,238,170},{241,125,169},{191,201,129}};
    return V(colors[id&7])*(1.f/255.f);
}
// Dimensionless fleet SDF. All solids fit a unit-radius hull. The half
// spaces in the swept planes are scaled by inverse gradient length.
inline F shipSDF(V p){
    F ax=absF(p.x), ay=absF(p.y);
    F fuselage=hi(len(V(.78f*p.x,p.y,.211f*(p.z-.055f)))-.188f,-p.z-.542f);
    F canopy=len(V(p.x,p.y-.136f,.41f*(p.z-.169f)))-.113f;
    F leading=(p.z+ax*1.155f-.697f)*.652f;
    F trailing=(-p.z-ax*.238f-.265f)*.972f;
    F wing=hi(hi(leading,trailing),hi(.978f*absF(p.y+.029f-.086f*ax)-.061f+.035f*ax,ax-.848f));
    F drive=hi(sqrtF(sq(ax-.413f)+sq(p.y+.027f))-.127f,hi(-p.z-.689f,p.z-.236f));
    F fin=hi(absF(ax-.312f-.336f*p.y)*.944f-.021f,hi(absF(p.y-.151f)-.162f,
            hi((p.z+.78f*p.y+.083f)*.78f,-p.z-.465f)));
    return lo(lo(fuselage,canopy),lo(wing,lo(drive,fin)));
}
inline V hullColor(V h,V ng,V d,V k,V rim,V tint,F eps){
    F size=eps*lo(6.f,2/hi(.22f,absF(dot(ng,d))));
    F ax=absF(h.x);
    F tube=sqrtF(sq(ax-.413f)+sq(h.y+.027f));
    F stripes=smooth(.03f,.016f,absF(h.z+.346f))+smooth(.047f,.035f,absF(h.z+.117f));
    F seams=smooth(.064f,.021f,absF(frac(h.z*9.f)-.5f));
    F rivets=smooth(.1f,.019f,absF(frac(h.x*16.f)-.5f));
    F panel=sat(1.032f-.414f*stripes-.122f*seams-.086f*rivets);
    V graphite(.097f,.128f,.169f);
    V hull(.889f,.921f,.968f);
    V paint=mix(hull,tint,above(hi(hi(ax-.593f,h.z-.766f),h.y-.23f),size));
    paint=mix(paint,graphite,band(ax,.68f,.718f,size));
    paint=mix(paint,graphite+V(.117f)*stripes,above(lo(.153f-tube,-.271f-h.z),size));
    paint=mix(paint,graphite,above(lo(.207f-ax,-.405f-h.z),size));
    auto glass=(ax<.119f)&(h.y>.16f)&(h.z>-.079f)&(h.z<.456f);
    paint=sel(glass,V(.062f,.149f,.243f),paint);
    F metal=sel(glass,.42f,sel(ax>.593f,.25f,.53f));
    F polish=sel(glass,.126f,sel(tube<.15f,.34f,.417f+.23f*(1-panel)));
    F occ=sat(.39f+.61f*shipSDF(h+ng*.057f)/.057f);
    F shade=sat(.19f+.81f*shipSDF(h+ng*.003f+k*.047f)/.023f);
    paint=paint*panel;
    Metal plate(ng,d,paint,metal,polish,lo(.068f,94.f*sq(eps)));
    V ambient=plate.ambient(V(0,1,0))*1.6f;
    V direct=plate.light(k)*V(1.91f,1.746f,1.571f)*shade;
    V fill=plate.light(rim)*V(1.46f,.68f,.31f);
    V color=displayMetal((ambient+direct+fill)*occ);
    color=color+V(.039f,.131f,.239f)*pow4(1-plate.nv);
    F nav=(.65f+.35f*sine(h.z*29.f));
    color=mix(color,mix(tint,V(1),nav),above(ax-.831f,size));
    F radius=sqrtF(sq(h.x*.78f)+sq(h.y));
    F core=1/(1+1500*sq(radius));
    F coil=bell(178.f*(radius-.094f))+.38f*bell(361.f*(radius-.117f));
    F slats=.071f+.048f*sine((radius+.1f)*213);
    V rotor=V(.74f,.79f,.912f)*slats+V(.086f,.519f,1.31f)*(core+coil);
    color=mix(color,rotor,above(lo(.135f-radius,-.53f-h.z),size));
    color=mix(color,V(.042f,.057f,.082f)+tint*(.81f*bell(239.f*(tube-.097f))),above(lo(.115f-tube,h.z-.223f),size));
    color=mix(color,V(.59f,.93f,1.6f),above(lo(.104f-tube,-.674f-h.z),size));
    return color;
}
inline void ship(const Ship& s,V o,V d,V& color,F& depth,F pixel,F time,float vehicleRadius=shipSize){
    V f=V(s.forward), u=V(s.up), r=cross(u,f);
    V p=(o-V(s.pos))*(1.f/vehicleRadius); F t=-dot(p,d); V closest=p+d*t;
    F b2=dot(closest,closest);
    auto visible=(t>0)&(b2<1.6f)&(t*vehicleRadius<depth+vehicleRadius*1.28f);
    if(!any(visible))return;
    auto local=[&](V a){return V(dot(a,r),dot(a,u),dot(a,f));};
    V a=local(closest),w=local(d);
    F eps=lo(.041f,hi(.00072f,pixel*t*.51f));
    F delta=sqrtF(1-b2);
    F x=hi(-t,-delta), last=lo(delta,depth*(1.f/vehicleRadius)-t);
    Mask active=visible&(b2<1)&(x<last);
    F best=2;
    for(int j=0;j<57 && any(active);j++){
        V h=a+w*x;
        F dist=shipSDF(h);
        Mask m=active&(dist<eps);
        best=sel(m,x,best);
        x=x+dist;
        active=active&(dist>eps)&(x<last);
    }
    V tint=livery(s.id);
    if(any(best<1)){
        V h=a+w*best;
        Contact c=refine(h,w,eps,shipSDF);
        V l=hullColor(c.p,c.n,w,local(key()),local(sunlight()),tint,eps);
        color=sel(best<1,mix(color,l,c.alpha),color);
        depth=sel(best<1,(t+best)*vehicleRadius,depth);
    }
    // Analytic projected ion plumes. Integrate the two elongated emission
    // lobes only in front of opaque hull, other ships and the terrain.
    F gate=lo(1.36f,depth*(1.f/vehicleRadius)-t);
    F power=.92f+.08f*sine(time*9.3f+F(s.id)*2.1f);
    F tail=0;
    for(float side:{-.413f,.413f}){
        V p=a-V(side,-.027f,-.79f);
        V ray=V(w.x,w.y,w.z*.33f),rel=V(p.x,p.y,p.z*.33f);
        F at=lo(-dot(rel,ray)/dot(ray,ray),gate);
        V plume=rel+ray*at;
        F dist=dot(plume,plume);
        F hot=1/(1+dist*94.f);
        F halo=1/(1+dist*26.f);
        F exhaust=1.6f*sq(hot)+.254f*sq(halo);
        tail=tail+exhaust*smooth(-.62f,-.772f,p.z+w.z*at-.79f);
    }
    color=color+mix(V(.18f,.76f,1.47f),tint,.29f)*mask(tail*power*smooth(1.60f,.89f,b2),visible);
}
}
