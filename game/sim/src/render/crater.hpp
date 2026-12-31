#pragma once
// A compact, tangent-projected impact profile shared by collision
// sampling (double) and packets of rendered surface samples (F).
namespace peri::geo {
inline double impactSat(double x){return std::clamp(x,0.,1.);}
inline F impactSat(F x){return sat(x);}
inline double impactRoot(double x){return std::sqrt(std::max(0.,x));}
inline F impactRoot(F x){return sqrtF(x);}
inline double impactAbs(double x){return std::abs(x);}
inline F impactAbs(F x){return absF(x);}
inline double impactSign(double x){return x<0?-1.:1.;}
inline F impactSign(F x){return sel(x<0,-1,1);}
inline bool noCrater(double q,double z){return q>=3.28||z>=.183;}
inline bool noCrater(F q,F z){return !any((q<3.28f)&(z<.183f));}
template<class T> struct Impact {T h,du,dv,dw,deposit;};
template<class T> struct Edge {T h,g;};
template<class T> inline Edge<T> ramp(T value,double first,double last){
    T scale=1./(last-first);
    T t=impactSat((value-first)*scale);
    return {t*t*(3-2*t),6*t*(1-t)*scale};
}
template<bool detail,class T>
inline Impact<T> crater(int kind,T a,T b,T c,T d,T x,T y,T z,T nx,T ny,T nz){
    // Project the impact center onto the curved surface. No seams at
    // cube boundaries: sqrt((1/3.59)^2 + .183^2) + .132 is below .5.
    T pivot=kind==14?.083:.132;
    T du=x-.5-pivot*a,dv=y-.5-pivot*b,dw=z-.5-pivot*c;
    T plane=du*nx+dv*ny+dw*nz;
    T u=du-plane*nx,v=dv-plane*ny,w=dw-plane*nz;
    T scale=kind==14?5.36+1.12*d:kind==13?5.19+.43*d:(5.09+1.49*d)/.55;
    T r2=(u*u+v*v+w*w)*scale*scale;
    T ap=impactAbs(plane);
    if(noCrater(r2,ap))return {0,0,0,0,0};
    auto fade=ramp(ap,.064,.183);
    auto boundary=kind==14?ramp(r2,1.93,2.41):ramp(r2,2.1,3.28);
    T radiusWeight=1-fade.h;
    T support=1-boundary.h;
    if(kind==13){
        // A shield flank above an apron of older flows. The summit drops
        // into a flat-floored caldera. All derivatives come from that same
        // radial profile and the compact tangent-space support.
        T r=impactRoot(r2+.0064),flank=impactSat(1-.77*r);
        auto apron=ramp(r2,1.41,1.97);
        auto wall=ramp(r2,.012,.067);
        T pit=1-wall.h;
        T cone=1.98*flank*flank;
        T base=cone+(.56-cone)*pit;
        T energy=.84+.16*c;
        T h=base*energy*(1-apron.h)*radiusWeight;
        if constexpr(!detail)return {h,0,0,0,0};
        T g=-1.98*.77*flank/r*wall.h+(cone-.56)*wall.g;
        T slope=2*scale*scale*radiusWeight*energy*(g*(1-apron.h)-base*apron.g);
        T axial=-base*energy*(1-apron.h)*fade.g*impactSign(plane);
        T deposit=pit*radiusWeight*(.86+.14*c);
        return {h,u*slope+nx*axial,v*slope+ny*axial,w*slope+nz*axial,deposit};
    }
    // Uneven collapse of the near- and far-side rim. The two faults
    // displace the benches as well as the cavity. Their displacement
    // falls to zero before the exterior ejecta boundary.
    T r20=r2;
    T left=(u*a+v*b+w*c)*scale,right=(u*c-v*a+w*b)*scale;
    T lip=left-.217*d,scarp=right-.11*c;
    T slip=impactRoot(.0036+lip*lip),scree=impactRoot(.0051+scarp*scarp);
    T wear=.171*(slip-.346)-.133*(scree-.327)+.117*left;
    auto limit=ramp(r20,1.04,1.823);
    T factor=1+wear*(1-limit.h);
    r2=factor*r20;
    T bowl=0,deriv=0;
    if(kind==9||kind==10||kind==14){
        // Large impacts have a rebounding central massif and two
        // slumped benches between a flooded floor and the crest.
        auto uplift=ramp(r2,0.,.068);
        auto wall=ramp(r2,.184,.951);
        auto bench=ramp(r2,.319,.458);
        auto second=ramp(r2,.57,.773);
        T peak=kind==14?.137:kind==9?.571:.247;
        bowl=.731*wall.h+.118*bench.h+.151*second.h-1+peak*(1-uplift.h);
        deriv=.731*wall.g+.118*bench.g+.151*second.g-peak*uplift.g;
    }else{
        T q=impactSat(1-r2);
        bowl=-q*q;deriv=2*q;
    }
    auto rim=ramp(r2,.57,1.016);
    // Mean physical thickness falls as (r/R)^-3 beyond the rim.
    T m=r2-1;
    T z0=impactRoot(m*m+.0025);
    T r=1+.5*(m+z0);
    T deposit=1/(r*impactRoot(r));
    T dDep=-.75*deposit*(1+m/z0)/r;
    T depth=kind==14?1.341:kind==9?1.77:kind==10?.921:kind==11?.313:.195;
    T crest=kind==14?.296:kind==9?.493:kind==10?.283:kind==11?.097:.054;
    T maturity=(.84+.16*c)*(1-.18*d);
    T base=(depth*bowl+crest*rim.h*deposit)*maturity;
    T relief=base*support*radiusWeight;
    if constexpr(!detail)return {relief,0,0,0,0};
    T g0=(depth*deriv+crest*(rim.g*deposit+rim.h*dDep))*maturity;
    T radial=factor-wear*r20*limit.g;
    T slope=2*scale*scale*radiusWeight*(g0*support*radial-base*boundary.g);
    T shear=scale*(1-limit.h)*r20*radiusWeight*g0*support;
    T px=shear*(.171*lip/slip+.117),py=shear*(-.133*scarp/scree);
    T gx=px*a+py*c,gy=px*b-py*a,gz=px*c+py*b;
    T axial=-base*support*fade.g*impactSign(plane)-(gx*nx+gy*ny+gz*nz);
    // Bright rays follow fixed radial planes through the same impact
    // center as the bowl. Age and obliquity are local to the impact.
    T inv=1/impactRoot(u*u+v*v+w*w+.0001);
    auto streak=[&](T cosine){
        T e=cosine*inv;
        T side=1/(1+237*e*e);
        return side*side;
    };
    T rays=streak(u*a+v*b+w*c)+.67*streak(u*c-v*a+w*b)+.43*streak(u*b+v*c-w*a);
    T ejecta=radiusWeight*support*deposit*rim.h*(.297+1.13*rays)*(.63+.36*a)*(kind==12?.281:1.);
    return {relief,u*slope+nx*axial+gx,v*slope+ny*axial+gy,w*slope+nz*axial+gz,ejecta};
}
}
