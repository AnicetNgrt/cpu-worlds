#pragma once
// Arched plant surfaces in a physical ellipsoid. One leaf is the
// bounded patch y = root + A*u - B*u² + C*v² + D*u*v + E*v.
// The same quadratic and silhouette are used by Sun, window light,
// local lamps, mirror rays and observers. A first derivative provides
// the normal on both sides of the leaf and its projected edge width.
struct Frond {
    static constexpr int families=4;
    struct Blade {
        float x,z,length,width,lift,sag,cup,roll,pitch,age,veins,phase;
    };
    struct Plant {Blade leaf[10];float tone;unsigned count;};
    struct Specimens {
        Plant data[256];
        Specimens(){
            for(unsigned i=0;i<256;i++){
                unsigned type=i>>6,s=i+13u;
                auto unit=[&](){
                    s=s*1664525u+1013904223u;
                    return float(s>>8)*5.9604644775390625e-8f;
                };
                auto& p=data[i];
                p.count=(type==0?6u:type==1?7u:type==2?9u:6u)+unsigned(unit()*1.97f);
                p.tone=type==3?.94f+.058f*unit():.194f+.326f*unit();
                float w=6.283185307f*unit(),twist=2.31f+.163f*unit();
                for(unsigned j=0;j<p.count;j++){
                    float a=float(j)/float(p.count-1);
                    float phi=w+twist*j+unit()*.21f;
                    auto& q=p.leaf[j];
                    q.x=std::cos(phi);q.z=std::sin(phi);
                    q.age=a;
                    q.length=(.814f+.081f*unit())*(1.f-.561f*a*a);
                    float size=type==0?.408f:type==1?.243f:type==2?.149f:.381f;
                    q.width=size*(.81f+.154f*unit())*(1.f-.277f*a);
                    float rise=(.416f+1.252f*a)*(.896f+.151f*unit());
                    q.sag=(1.f-.637f*a)*(.871f+.573f*unit());
                    if(type==2)q.sag*=.732f;
                    if(type==3){
                        rise=.859f+.772f*a;
                        q.sag=.533f-.33f*a;
                        q.length*=.908f;
                    }
                    q.lift=q.sag+rise;
                    q.cup=(.078f+unit()*.089f)*(type==1?-.681f:type==2?.296f:.694f);
                    q.roll=(unit()-.5f)*(type==2?.119f:.331f);
                    q.pitch=(unit()-.5f)*.168f;
                    q.veins=type==1?11.f+int(unit()*5.f):5.f+unit()*3.414f;
                    q.phase=unit();
                }
            }
        }
    };
    template<bool filtered,bool alphaOnly=false>
    __attribute__((noinline)) static Record trace(Vec scale,unsigned seed,V origin,V d,F middle,
                                          F epsilon,F end,F radius,F root2,F impact){
        static const Specimens catalog;
        const auto& plant=catalog.data[(seed>>8)&255u];
        unsigned type=(seed>>14)&3u;
        Record hit{end,F(0),F(0),V(0)};
        F range=sqrtF(hi(0.f,impact)*root2);
        auto active=(impact>0.f)&(middle+range>epsilon)&(middle-range<end);
        if(!any(active))return hit;
        constexpr float base=-.824f;
        float tiny=std::min({scale.x,scale.y,scale.z});
        F footprint=radius/std::max(.0001f,tiny);
        float ageShift=(float(seed&255u)-127.5f)*.00096f;
        auto shadow=[&](){
            // Integrate unresolved shoots using the measured coverage of
            // all 256 specimens. Five elevations, eight azimuths and
            // 12 annuli fit the directional moments of the same leaves.
            // At 48 x 48 rays, mean projected area errors are <0.0013.
            static constexpr float weights[][6]={
                {-.61694f,1.85356f,-.09090f,-1.51133f,7.69262f,-6.51137f},
                {-.69556f,2.75914f,-1.37226f,1.01944f,-2.29842f,1.44259f},
                {-.12584f,.94316f,-.17504f,.43057f,-2.31641f,2.37755f},
                {-.08035f,1.08118f,.16815f,-2.26210f,9.87504f,-8.31859f}
            };
            const auto& c=weights[type];
            F radial=sat(impact),incline=sat(sq(d.y)*root2);
            F base=c[0]+radial*(c[1]+radial*c[2]);
            F anisotropy=c[3]+radial*(c[4]+radial*c[5]);
            F cover=sat(sq(radial)*(base+incline*anisotropy));
            F distance=middle-range*.123f;
            V out=origin-d*(range*.123f);
            auto survives=active&(distance>epsilon)&(distance<end);
            hit.depth=sel(survives,distance,end);
            hit.opacity=mask(cover,survives);
            hit.unresolved=F(1);
            hit.tone=type==3?F(.946f):lo(.864f,plant.tone+ageShift+.179f);
            hit.n=out;
        };
        if constexpr(filtered){
            if(!any(active&(footprint<.473f))){shadow();return hit;}
        }
        for(unsigned j=0;j<plant.count;j++){
            const auto& q=plant.leaf[j];
            // The petiole takes the slow load. The tip flutters and
            // retained droplets pull down the free end. Apply the same
            // coefficients in the intersection and both derivatives.
            float force=q.x*flex.slow+q.z*flex.beat;
            float lift=q.lift+.047f*force;
            float sag=q.sag+.064f*flex.load-.036f*force;
            float roll=q.roll+.051f*(q.z*flex.slow-q.x*flex.beat)+.036f*(2.f*q.phase-1.f)*flex.flutter;
            float ix=q.x/q.length,iz=q.z/q.length,bx=-q.z/q.width,bz=q.x/q.width;
            F p=origin.x*ix+origin.z*iz,dp=d.x*ix+d.z*iz;
            F r=origin.x*bx+origin.z*bz,dr=d.x*bx+d.z*bz;
            F a=sag*dp*dp-q.cup*dr*dr-roll*dp*dr;
            F b=d.y-lift*dp+2.f*(sag*p*dp-q.cup*r*dr)-roll*(p*dr+r*dp)-q.pitch*dr;
            F c=origin.y-base-lift*p+sag*p*p-q.cup*r*r-roll*p*r-q.pitch*r;
            F disc=b*b-4.f*a*c;
            auto cut=active&(disc>0);
            if(!any(cut))continue;
            F k=-.5f*(b+signCopy(sqrtF(hi(0.f,disc)),b));
            F roots[2]={c/signCopy(hi(1.e-23f,absF(k)),k),k/signCopy(hi(1.e-23f,absF(a)),a)};
            for(F z:roots){
                F t=middle+z;
                auto valid=cut&(absF(z)<range)&(t>epsilon)&(t<end);
                if constexpr(!filtered)valid=valid&(t<hit.depth);
                if(!any(valid))continue;
                F u=p+dp*z,v=r+dr*z;
                auto wing=valid&(u>-.016f)&(u<1.016f)&(absF(v)<1.17f);
                if(!any(wing))continue;
                F side=absF(v);
                float neck=type==0?.203f:type==1?.111f:type==2?0.f:.266f;
                F x=sat((u-neck)*(1.f/(1.f-neck)));
                F w=sqrtF(hi(0.f,4.f*x*(1.f-x)));
                F stripe=x*q.veins+sel(v>0.f,F(0),F(.387f))-.681f*side+q.phase;
                F folio=frac(stripe);
                F vein=2.f*absF(folio-.5f);
                // Entire, pinnate and strap leaves share the curved
                // rachis. The individual pinnae have their own margins.
                F breadth=w;
                if(type==0)breadth=w*(1.224f-.708f*x)*(.982f-.163f*sq(vein));
                if(type==2)breadth=sat(1.f-sq(x))*(.81f+.144f*w);
                if(type==3)breadth=w*(.553f+.651f*x);
                F margin=lo((breadth-side)*q.width,lo(u-neck,1.f-u)*q.length);
                F stem=lo((.013f-.009f*u)-side*q.width,lo(u,.95f-u)*q.length);
                F serration=(.771f-.336f*side-vein)*(.489f*q.length/q.veins);
                F body=type==1?lo(margin,serration):margin;
                F edge=hi(stem,body);
                F alpha;
                if constexpr(filtered){
                    F cosine=absF(2.f*a*z+b)*sqrtF(root2);
                    F line=hi(.00013f,footprint*(.84f+.266f/hi(.139f,cosine)));
                    F border=sat(.5f+margin/line);
                    F lamina=border;
                    if(type==1){
                        F pinna=sat(.5f+serration/line);
                        F fill=sat(.771f-.336f*side);
                        lamina=border*mix(pinna,fill,smooth(.21f,.764f,line*(q.veins/q.length)));
                    }
                    lamina=lamina*sat(2.f*q.width/line);
                    F stalk=sat(.5f+stem/line)*sat(.022f/line);
                    alpha=mask(hi(stalk,lamina),wing);
                }else alpha=mask(1.f,wing&(edge>0.f));
                if(!any(alpha>.0001f))continue;
                if constexpr(alphaOnly){
                    hit.opacity=hit.opacity+alpha*(1.f-hit.opacity);
                    continue;
                }
                // Normal from the exact patch gradient, plus the small
                // crown of the petiole and a pleat beside each vein.
                F du=-lift+2.f*sag*u-roll*v;
                F dv=-(2.f*q.cup*v+roll*u+q.pitch);
                F rib=1.f-smooth(.019f,.081f,side);
                F light=1.f-smooth(.046f,.134f,vein);
                F detail=1.f-smooth(.0051f,.046f,footprint);
                dv=dv+q.width*(signCopy(.198f*rib,v)+signCopy(.114f*light,folio-.5f))*detail;
                V normal(du*ix+dv*bx,F(1),du*iz+dv*bz);
                normal=sel(dot(normal,d)>0,-normal,normal);
                F tone=plant.tone+ageShift+.178f*q.age+.095f*u-.026f*side+(.257f*rib+.118f*light+(.041f*vein-.017f))*detail;
                if(type==3)tone=.937f-.111f*sq(1.f-x)+.063f*q.phase+.017f*vein*detail;
                else tone=lo(.876f,hi(.088f,tone));
                auto first=(t<hit.depth)&(alpha>.0001f);
                F area=hit.opacity+alpha*(1.f-hit.opacity);
                F fraction=alpha*sel(first,F(1),1.f-hit.opacity)/hi(.00001f,area);
                hit.n=mix(hit.n,normal,fraction);
                hit.tone=mix(hit.tone,tone,fraction);
                hit.depth=sel(first,t,hit.depth);
                hit.opacity=area;
            }
        }
        if constexpr(filtered){
            Record near=hit;
            shadow();
            F far=smooth(.212f,.473f,footprint);
            F alpha=near.opacity*(1.f-far)+hit.opacity*far;
            F fraction=hit.opacity*far/hi(.000001f,alpha);
            hit.depth=sel((footprint<.473f)&(near.opacity>.0001f),mix(near.depth,hit.depth,fraction),hit.depth);
            hit.tone=sel(footprint<.473f,mix(near.tone,hit.tone,fraction),hit.tone);
            auto resolved=footprint<.473f;
            hit.n=sel(resolved,mix(near.n,hit.n,fraction),hit.n);
            hit.unresolved=sel(resolved,fraction,F(1));
            hit.opacity=sel(resolved,alpha,hit.opacity);
        }
        return hit;
    }
};
