#pragma once
// Split impactors make compact trains of oblique cavities. Diameters
// vary continuously from the central pit to a shallower terminal scar.
// Units here are fractions of one stratum cell. Both navigation and the
// SIMD zero finder use this same field, with no shifted origin per view.
namespace peri::geo {
inline bool clearTrain(double distance2,double normal){
    return distance2>=.1156||normal>=.233;
}
inline bool clearTrain(F distance2,F normal){
    return !any((distance2<.1156f)&(normal<.233f));
}
template<class T> inline Edge<T> carrier(int kind,T value){
    if(kind==16){
        T r=impactRoot(.0025+value*value);
        return {.53-1.42*r,-1.42*value/r};
    }
    if(kind==17){
        T r=impactRoot(.0009+value*value);
        return {.14+.68*value-.54*r,.68-.54*value/r};
    }
    return {value,1};
}
template<bool detail,class T>
__attribute__((always_inline)) inline Impact<T> train(int kind,T a,T b,T c,T d,T x,T y,T z,T nx,T ny,T nz){
    // No adjacent cell can contribute. The projection of the compact
    // support on each cell axis is bounded by .074+hypot(.340,.233).
    const T du=x-.5-.074*a,dv=y-.5-.074*b,dw=z-.5-.074*c;
    const T plane=du*nx+dv*ny+dw*nz,normal=impactAbs(plane);
    const T u=du-plane*nx,v=dv-plane*ny,w=dw-plane*nz;
    const T rr=u*u+v*v+w*w;
    if(clearTrain(rr,normal))return {0,0,0,0,0};
    const auto fade=ramp(normal,.151,.233);
    const T nx0=c*ny-b*nz,ny0=a*nz-c*nx,nz0=b*nx-a*ny;
    const T pr=nx0*nx0+ny0*ny0+nz0*nz0;
    const T inv=1/impactRoot(pr+.0036);
    const T along=(u*nx0+v*ny0+w*nz0)*inv;
    const T cross2=rr-along*along;
    const T extent=1-fade.h;
    const T gain=kind==15?6.75039246:kind==16?8.1199413:kind==17?7.65150591:9.81818182;
    T height=0,slope=0,shear=0,deposit=0;
    auto strike=[&](T offset,T radius,T aspect,T depth,T energy){
        const T dx=along-offset;
        const T scale=1/(radius*radius);
        const T q=(cross2+aspect*dx*dx)*scale;
        const T pit=impactSat(1-q),band=q-.934;
        const T rim=impactSat(1-1.39*band*band);
        const T mag=energy*radius*depth*gain;
        height=height+mag*(.189*rim*rim-pit*pit);
        if constexpr(detail){
            const T t=2*scale*mag*(2*pit-(.189*4*1.39)*band*rim);
            slope=slope+t;
            shear=shear+t*(aspect*dx-along);
            deposit=deposit+energy*(.44*rim*rim-.31*pit*pit);
        }
    };
    const T clean=.83+.17*c;
    const T split=clean*impactSat(pr*9.3)*impactSat(.2+1.6*b);
    strike(0,.122+.038*a+.016*d,.89+.163*d,.305+.062*d,clean);
    strike(.161+.032*a,.053+.015*b+.008*c,.775+.096*c,.234+.043*a,split);
    strike(-.212+.022*b,.045+.011*d,.816-.147*c,.196+.038*b,split);
    if constexpr(!detail)return {height*extent,0,0,0,0};
    slope=slope*extent;
    shear=shear*inv*extent;
    const T axial=-height*fade.g*impactSign(plane);
    return {height*extent,
            slope*u+nx*axial+nx0*shear,
            slope*v+ny*axial+ny0*shear,
            slope*w+nz*axial+nz0*shear,
            deposit*extent};
}
}
