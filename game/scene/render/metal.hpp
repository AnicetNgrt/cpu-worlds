#pragma once
#include "maps.hpp"
namespace peri {
inline F pow5(F x){return x*sq(sq(x));}
inline V sqrt3(V c){return V(sqrtF(c.x),sqrtF(c.y),sqrtF(c.z));}
inline V unitOrZero(V v){return v*(1/sqrtF(hi(1.e-9f,dot(v,v))));}
inline V schlick(V f0,F cosTheta){return mix(f0,V(1),pow5(1-cosTheta));}
struct Metal {
    V n,ray,albedo,f0;
    F nv,alpha2,nonmetal;
    // Optional, caller-owned finish. Tangent follows the polished grain.
    // The two GGX slope scales have the same product as the round lobe.
    struct Grain {V tangent; F along,across;};
    const Grain* grain=nullptr;
    Metal(V normal,V incident,V color,F metal,F rough,F variance){
        n=normal;ray=incident;
        nv=hi(.001f,sat(-dot(n,ray)));
        albedo=color*color;
        f0=mix(V(.04f),albedo,metal);
        nonmetal=1-metal;
        alpha2=lo(1,hi(.0016f,pow4(rough)+variance));
    }
    // Circular mean of a^2/(a^2+|x|^2)^2 over a displaced disk in
    // projected half-vector space. Integrate div(x/(a^2+|x|^2))/2
    // around its boundary. Rationalize the exterior branch so a tiny
    // distant emitter converges continuously to a point.
    static inline F disk(F den,F a2,F radius2){
        F x=den-radius2,h=sqrtF(sq(x)+4*a2*radius2);
        F numerator=sel(x>0,2*a2,h-x);
        F denominator=h*sel(x>0,h+x,2*radius2);
        return numerator/hi(1.e-19f,denominator);
    }
    // At grazing incidence a circular emitter becomes an ellipse in
    // half-vector space. Its on-axis GGX mean is 1/sqrt((a2+u2)(a2+v2)).
    // Scale the two slope coordinates reciprocally to preserve area
    // while matching that peak and both projected widths.
    static inline void focus(F a2,F u2,F vh,F nh,F nl,F nv,F grainWeight,F& den,F& radius2){
        F off=hi(0.f,1.f-sq(nh));
        auto near=(off<.064f)&(vh<.75f)&(a2<.024f);
        if(!any(near))return;
        F cos=hi(.025f,vh);
        F factor=smooth(.064f,.015f,off)*smooth(.75f,.49f,vh)*smooth(.024f,.008f,a2)*(1.f-grainWeight);
        F width=a2+u2,height=a2+u2/sq(cos);
        F peak=sqrtF(width*height);
        F scale=mix(F(1),peak/width,factor);
        F x=lo(off,.25f*sq(nl-nv)/hi(.001f,1.f-sq(vh)));
        den=den+(scale-1.f)*(x-(off-x)/scale);
        radius2=mix(radius2,hi(0.f,peak-a2),factor);
    }
    // Average of the same kernel along a line in the stretched GGX
    // tangent plane. A is the midpoint denominator, C the squared
    // half-length and det = A*C - B*B for the linear coefficient 2B.
    // This is the diffuse strip primitive from Lanterns in that plane.
    static inline F bar(F A,F C,F det,F a2){
        F D=A-C,R2=sq(D)+4*det,R=sqrtF(R2);
        F g2=sel(D>0,.5f*(1.f+D/R),2*det/hi(1.e-19f,R*(R-D)));
        F g=sqrtF(g2);
        F factor=.78497734f+g*(.02150099f+g*(.98627941f+g*(-.65274333f+g*.19351917f)));
        return (a2/R2)*(1+C*factor/hi(1.e-19f,R*g*g2));
    }
    // A distribution of fine tool marks spreads the scattered wave
    // transverse to the polish. Scale the width with wavelength and
    // incidence, using a 5.2 micrometre effective correlation length.
    // In the stretched GGX plane, B is the transverse contribution to
    // the denominator. The square-root determinant preserves projected
    // energy in each colour even when that lobe grows very wide.
    static inline V diffraction(F B,F variance){
        auto channel=[&](float wavelength){
            float scale=wavelength/(2.f*5.2f);
            F inverse=1.f/(1.f+(scale*scale)*variance);
            return sqrtF(inverse)/sq(hi(.00001f,1.f-B*(1.f-inverse)));
        };
        return V(channel(.64f),channel(.55f),channel(.46f));
    }
    enum Source {point,star,strip};
    // Trowbridge-Reitz (GGX) normal distribution, height-correlated Smith
    // masking and Schlick fifth-power Fresnel. The two pi factors cancel
    // because radiances are specified in Lambertian-white light units.
    template<Source shape=point>
    V light(V l,F radius=0,V axis=V(0),F span=0)const{
        if(!any(dot(n,l)>0))return V(0);
        V h=unitOrZero(l-ray);
        F nl=sat(dot(n,l)),nh=sat(dot(n,h)),vh=sat(dot(l,h));
        F den=1+sq(nh)*(alpha2-1);
        F gv=sq(nv)*(1-alpha2)+alpha2,gl=sq(nl)*(1-alpha2)+alpha2;
        F transverse=0,aperture=0;
        if(grain){
            // Trowbridge-Reitz ellipsoid and its height-correlated Smith
            // terms share axes. In a mixed packet the round lanes have
            // zero increments, including under finite-source broadening.
            F ht=sq(dot(h,grain->tangent));
            F vt=sq(dot(ray,grain->tangent));
            F lt=sq(dot(l,grain->tangent));
            F a=grain->along,b=grain->across;
            F hb=hi(0.f,1-sq(nh)-ht);
            den=den+(b*ht+a*hb);
            transverse=(1.f+a)*hb;
            gv=gv+alpha2*(a*vt+b*hi(0.f,1-sq(nv)-vt));
            gl=gl+alpha2*(a*lt+b*hi(0.f,1-sq(nl)-lt));
        }
        F d;
        if constexpr(shape==star){
            // The incident differential contracts by 1/2 in the plane
            // of incidence and by 1/(2 V.H) across it. Preserve its
            // solid angle in the circular approximation.
            F u2=.25f*sq(radius),r2=u2/hi(.025f,vh);
            focus(alpha2,u2,vh,nh,nl,nv,grain?sat(grain->across):F(0),den,r2);
            d=disk(den,alpha2,r2);
            aperture=r2;
        }else if constexpr(shape==strip){
            V delta=axis-l*dot(l,axis);
            V q=delta-h*dot(h,delta);
            q=q-n*dot(n,q);
            q=q*(span/sqrtF(hi(.00001f,4*sq(vh)+sq(span)*dot(q,q))));
            F C=dot(q,q);
            if(grain){
                F u=sq(dot(q,grain->tangent));
                C=C+grain->across*u+grain->along*hi(0.f,C-u);
            }
            // det(G)=1 for our area-preserving grain stretch. Use the
            // projected cross product instead of subtracting nearly
            // equal numbers along a long straight filament.
            F det=C*alpha2*sq(nh)+sq(dot(n,cross(h,q)));
            d=bar(den,C,hi(1.e-12f*C,det),alpha2);
            aperture=C*(1.f/3.f);
        }else d=alpha2/sq(den);
        F v=.5f/hi(.00001f,nl*sqrtF(gv)+nv*sqrtF(gl));
        V Fh=schlick(f0,vh);
        V spec=Fh*(d*v);
        if(grain){
            // Integrate a small diffracted share under the same source.
            // The broadening is unresolved inside a large emitter.
            F variance=(1.f+grain->along)/(hi(.0025f,sq(vh))*(alpha2+aperture));
            F portion=.145f*(1.f-nonmetal)*sat(grain->across);
            V spread=diffraction(sat(transverse/(den+aperture)),variance);
            spec=spec*mix(V(1),spread,portion);
        }
        return (albedo*(V(1)-Fh)*nonmetal+spec)*nl;
    }
    V rectangle(V l,V axis,float half,float width,F range2)const{
        // Fold the short cross-section into slope variance. Keep the
        // emitter's extended axis distinct from the machining direction.
        Metal receiver=*this;
        float narrow=width*width,remaining=half*half-narrow;
        float core=remaining>0.f?2*narrow:narrow+half*half;
        receiver.alpha2=lo(1.f,alpha2+core/(12.f*range2+core+.0001f));
        if(remaining<=0.f)return receiver.light(l);
        F length=sqrtF(remaining/hi(.0001f,range2));
        return receiver.light<strip>(l,F(0),axis,length);
    }
    V ambient(V axis){
        V r=ray+n*(2*nv);
        F t=sat(.49f+.51f*dot(r,axis));
        V sky=mix(V(.016f,.019f,.035f),V(.061f,.097f,.199f),t);
        V horizon=V(.108f,.096f,.104f)*pow16(1-absF(2*t-1));
        V fresnel=schlick(f0,nv);
        return (sky+horizon)*fresnel+albedo*V(.056f,.083f,.147f)*(.57f+.43f*nonmetal);
    }
};
inline V displayMetal(V linear){
    // Soft shoulder leaves headroom for emissive lens scatter.
    F m=maxComp(linear);
    F excess=hi(0,m-.51f);
    F scale=1/(1+excess*.87f);
    return sqrt3(linear*scale);
}
// The first sphere-tracing iterate under the search tolerance can be
// anywhere in an entire pixel shell. Take a secant step along the ray to
// align the material to the surface, then estimate coverage from the
// local minimum of the signed field under the projected pixel footprint.
struct Contact {V p,n;F alpha;};
template<class Field>
inline Contact refine(V p,V d,F eps,Field field){
    F h=field(p);
    F h1=field(p+d*eps);
    F slope=hi(.19f,(h-h1)/eps);
    F shift=hi(0,h/slope);
    V q=p+d*shift;
    F e=eps*.78f;
    F f=field(q);
    V normal=V(field(q+V(e,0,0))-field(q-V(e,0,0)),
               field(q+V(0,e,0))-field(q-V(0,e,0)),
               field(q+V(0,0,e))-field(q-V(0,0,e)));
    V gn=unitOrZero(normal+V(.0000001f));
    F after=field(q+d*(eps*2.7f));
    F c=lo(lo(h,h1),lo(f,after));
    F coverage=sat(.5f-.5f*c/eps);
    return {q-gn*f,gn,coverage};
}
inline F above(F d,F w){return sat(.5f+d/w);}
inline F band(F x,float a,float b,F w){return above(x-a,w)*above(b-x,w);}
}
