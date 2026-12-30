#pragma once
// Arched plant surfaces in a physical ellipsoid. One leaf is the
// bounded patch y = root + A*u - B*u² + C*v² + D*u*v + E*v.
// The same quadratic and silhouette are used by Sun, window light,
// local lamps, mirror rays and observers. A first derivative provides
// the normal on both sides of the leaf and its projected edge width.
struct Frond {
    static constexpr int families=4;
    struct Blade {
        float ix,iz,bx,bz;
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
                    q.ix=q.x/q.length;q.iz=q.z/q.length;
                    q.bx=-q.z/q.width;q.bz=q.x/q.width;
                }
            }
        }
    };
    // At most ten blades and two quadratic roots per blade. Keep
    // overlapping contacts in stable depth order for each pixel.
    struct Layers {
        struct Leaf { F depth,opacity,tone;V n; };
        Leaf slot[20];
        unsigned count=0;
        void add(F t,F a,F tone,V normal){
            auto prior=F(0)>0;
            for(unsigned k=0;k<count;k++){
                auto& q=slot[k];
                // A displaced blade already preceded every remaining
                // blade in this lane, including ties at the same depth.
                auto swap=(a>0)&((t<q.depth)|prior);
                if(any(swap)){
                    prior=swap;
                    auto exchange=[&](auto& x,auto& y){
                        auto old=x;
                        x=sel(swap,y,x);y=sel(swap,old,y);
                    };
                    exchange(t,q.depth);exchange(a,q.opacity);
                    exchange(tone,q.tone);exchange(normal,q.n);
                }
                a=mask(a,q.opacity<1.f);
                if(!any(a>0))return;
            }
            slot[count++]={sel(a>0,t,F(1.e20f)),a,tone,normal};
        }
        void blend(Record& hit)const{
            if(!count)return;
            auto& first=slot[0];
            auto seen=first.opacity>0;
            hit.opacity=first.opacity;
            hit.depth=sel(seen,first.depth,hit.depth);
            hit.tone=mask(first.tone,seen);
            hit.n=mask(first.n,seen);
            for(unsigned k=1;k<count;k++){
                const auto& q=slot[k];
                F through=(1.f-hit.opacity)*q.opacity;
                hit.opacity=hit.opacity+through;
                F f=through/hi(1.e-19f,hit.opacity);
                auto on=through>0;
                hit.depth=sel(on,mix(hit.depth,q.depth,f),hit.depth);
                hit.tone=sel(on,mix(hit.tone,q.tone,f),hit.tone);
                hit.n=sel(on,mix(hit.n,q.n,f),hit.n);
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
            // The projected area depends on height above the root as
            // well as radial impact. These moments are fitted to all 256
            // plant forms at 13 elevations, 32 annuli and 16 offsets.
            // Reversing the ray preserves area and changes first depth.
            static constexpr float weights[][15]={
                {.362869f,-2.106399f,2.885402f,-1.788822f,7.832161f,-6.277497f,
                 -.232326f,-.635785f,-.528803f,2.397322f,1.776117f,-.834389f,-2.618416f,5.415684f,-1.191174f},
                {.531134f,-2.109304f,2.272295f,-.450492f,2.165768f,-1.555896f,
                 .523739f,-1.707620f,-1.859857f,4.781536f,.610394f,-.132863f,-1.138375f,2.498556f,-.469253f},
                {1.104545f,-3.889108f,3.381165f,-.626961f,1.650489f,-.583297f,
                 1.934396f,-3.172350f,-6.499735f,9.987124f,-2.017361f,5.540044f,-.712486f,.523308f,1.711447f},
                {-.871432f,1.857837f,.118094f,-1.787637f,8.002886f,-6.821759f,
                 3.439305f,-3.444084f,-6.216495f,7.159686f,-2.179855f,6.341725f,-1.033431f,3.097128f,.710005f}
            };
            static constexpr float focus[][7]={
                {.335541f,.328296f,-.503774f,-.646485f,.109679f,.019428f,.51f},
                {.109734f,.408080f,-.183466f,-.790254f,.120151f,.353956f,.52f},
                {.277427f,.266107f,-.363244f,-.704920f,.280289f,.962997f,.37f},
                {.366661f,.658882f,-.558676f,-.846503f,-.123066f,-.581710f,.62f}
            };
            const auto& c=weights[type];
            F radial=sat(impact),up=d.y*sqrtF(root2),y=origin.y;
            F ground=c[0]+radial*(c[1]+radial*c[2]);
            F polar=c[3]+radial*(c[4]+radial*c[5]);
            F shelf=c[6]+c[7]*radial+y*(c[8]+c[9]*radial+y*(c[10]+y*c[11]));
            F angle=c[12]+c[13]*radial+y*c[14];
            F cover=sat(radial*(ground+y*shelf+sq(up)*(polar+y*angle)));
            const auto& a=focus[type];
            F mean=a[0]+a[2]*radial+a[4]*y+up*(a[1]+a[3]*radial+a[5]*y);
            mean=lo(.86f,hi(-.86f,mean));
            F distance=middle+range*mean;
            F half=range*lo(a[6],1.f-absF(mean));
            // Integrate a compact parabolic first-hit density on the
            // actual visible chord. Its zeroth and first moments have
            // closed forms. A rising sill progressively hides the leaf
            // instead of switching the entire fan off at one plane.
            auto clipped=active&((distance-half<epsilon)|(distance+half>end));
            if(any(clipped)){
                F inv=1.f/hi(half,1.e-10f);
                F left=hi(-1.f,lo(1.f,(epsilon-distance)*inv));
                F right=lo(1.f,hi(-1.f,(end-distance)*inv));
                F span=hi(0.f,.5f*(right-left)),mid=.5f*(right+left);
                F variance=sq(span)*(1.f/3.f);
                F density=hi(0.f,1.f-sq(mid)-variance);
                F mass=sat(1.5f*span*density);
                cover=sel(clipped,cover*mass,cover);
                F shift=mid*(1.f-2.f*variance/hi(density,1.e-9f));
                distance=sel(clipped,distance+half*shift,distance);
            }
            V out=origin-d*(range*.123f);
            auto survives=active&(end>epsilon)&(distance>epsilon)&(distance<end);
            hit.depth=sel(survives,distance,end);
            hit.opacity=mask(cover,survives);
            hit.unresolved=F(1);
            hit.tone=type==3?F(.946f):lo(.864f,plant.tone+ageShift+.179f);
            hit.n=out;
        };
        if constexpr(filtered){
            if(!any(active&(footprint<.473f))){shadow();return hit;}
        }
        Layers order;
        F seal=end;
        for(unsigned j=0;j<plant.count;j++){
            const auto& q=plant.leaf[j];
            // The petiole takes the slow load. The tip flutters and
            // retained droplets pull down the free end. Apply the same
            // coefficients in the intersection and both derivatives.
            float force=q.x*flex.slow+q.z*flex.beat;
            float lift=q.lift+.047f*force;
            float sag=q.sag+.064f*flex.load-.036f*force;
            float roll=q.roll+.051f*(q.z*flex.slow-q.x*flex.beat)+.036f*(2.f*q.phase-1.f)*flex.flutter;
            float ix=q.ix,iz=q.iz,bx=q.bx,bz=q.bz;
            F p=origin.x*ix+origin.z*iz,dp=d.x*ix+d.z*iz;
            F r=origin.x*bx+origin.z*bz,dr=d.x*bx+d.z*bz;
            // Both quadratic roots are inside the same support chord.
            // Test the maximum reach of its chart in both directions
            // before solving the curved surface. This only removes
            // complete packets, with the original strict blade limits.
            F du=absF(dp)*range,dv=absF(dr)*range;
            if(!any(active&(p+du>-.016f)&(p-du<1.016f)&(absF(r)-dv<1.17f)))continue;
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
                auto valid=cut&(absF(z)<range)&(t>epsilon)&(t<seal);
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
                // The same ray can appear beside fully lit, occluded or
                // empty lanes. Keep even a partial glint independent of
                // the other rays in the packet.
                if(!any(alpha>0.f))continue;
                if constexpr(filtered&&!alphaOnly)
                    seal=sel(alpha<1.f,seal,t);
                if constexpr(filtered){
                    hit.opacity=hit.opacity+alpha*(1.f-hit.opacity);
                    if constexpr(alphaOnly)continue;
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
                if constexpr(filtered)order.add(t,alpha,tone,normal);
                else {
                    auto first=(t<hit.depth)&(alpha>0.f);
                    hit.n=sel(first,normal,hit.n);hit.tone=sel(first,tone,hit.tone);
                    hit.depth=sel(first,t,hit.depth);
                    hit.opacity=hit.opacity+alpha*(1.f-hit.opacity);
                }
            }
        }
        if constexpr(filtered){
            if constexpr(!alphaOnly){
                // Depth, pigment and normal are conditional moments in
                // physical depth order. Area uses the same product order
                // on eye and illumination paths, even after sorting.
                F area=hit.opacity;
                order.blend(hit);
                hit.opacity=area;
            }
            if(!any(active&(footprint>.212f)))return hit;
            Record near=hit;
            shadow();
            F far=smooth(.212f,.473f,footprint);
            F alpha=near.opacity*(1.f-far)+hit.opacity*far;
            F fraction=hit.opacity*far/hi(.000001f,alpha);
            hit.depth=sel((footprint<.473f)&(near.opacity>0.f),mix(near.depth,hit.depth,fraction),hit.depth);
            hit.tone=sel(footprint<.473f,mix(near.tone,hit.tone,fraction),hit.tone);
            auto resolved=footprint<.473f;
            hit.n=sel(resolved,mix(near.n,hit.n,fraction),hit.n);
            hit.unresolved=sel(resolved,fraction,F(1));
            hit.opacity=sel(resolved,alpha,hit.opacity);
        }
        return hit;
    }
};
