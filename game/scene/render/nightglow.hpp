#pragma once

// Quiet oxygen nightglow. The 557.7 nm line peaks around 96 km above
// sea level. Use a compact 10.3 km FWHM volume profile in squared
// radius, with 100 rayleighs of integrated zenith brightness. Daylight
// washout comes from the same wide-field reading as the distant sky.
namespace peri::nightglow {
constexpr float layer=.00779f+.096f;
constexpr float radius=world[0].radius+layer;
constexpr float half=.0095f;
constexpr float band=2*radius*half;
constexpr float unit=.438146105768f; // sqrt(band)
static_assert(unit*unit>band-1.e-7f&&unit*unit<band+1.e-7f);
constexpr float zenith=27.6f*photometry::s10;

template<int order> inline F density(F q){
    q=lo(1,hi(-1,q));
    if constexpr(order==2)return sq(sq(1-q))*(.15625f+q*(.125f+q*.03125f));
    if constexpr(order==1)return cube(1-q)*(.5f+q*(.5625f+q*.1875f));
    return .9375f*sq(1-sq(q));
}
// Project the detector square onto radial impact. Its two top-hat
// integrals are differences of successive antiderivatives. Along a ray
// all three profiles are degree 12 or less between the two interfaces.
template<int order> inline F integral(F y,F a,F z){
    F below=sqrtF(-1-y),above=sqrtF(1-y);
    F first=hi(a,below),last=lo(z,above),span=hi(0,last-first);
    F center=first+.5f*span;
    auto pair=[&](float x,float w){
        return w*(density<order>(y+sq(center-x*span))+density<order>(y+sq(center+x*span)));
    };
    F result;
    if constexpr(order==2){
        result=span*(pair(.474553956171379f,.064742483084435f)
                    +pair(.370765592799697f,.139852695744639f)
                    +pair(.202922575688699f,.190915025252559f)
                    +.208979591836735f*density<order>(y+sq(center)));
        F b=lo(below,z);
        result=result+hi(0,b-a)*(-y-(sq(b)+a*(a+b))*(1.f/3));
    }else{
        result=span*(pair(.466234757101576f,.085662246189585f)
                    +pair(.330604693233132f,.180380786524069f)
                    +pair(.119309593041598f,.233956967286346f));
        if constexpr(order==1)result=result+hi(0,lo(below,z)-a);
    }
    return result;
}
inline F column(F y,F a,F z,F x,F v){
    F wide=hi(x,v),small=lo(x,v),spread=x+v;
    auto ok=(z>a)&(y+sq(a)<1+spread)&(y+sq(z)>-1-spread);
    if(!any(ok))return 0;
    F point=0,one=0,two=0;
    F fine=hi(.007f,.024f*(-1-y));
    F w=smooth(1.f,2.f,wide/fine);
    F h=smooth(.018f,.05f,small);
    if(any(ok&(w<1.f))){
        // For steep crossings either half ray spans the whole line.
        // Expand 1/sqrt(q-y) using even moments 1, 1/7, 1/21.
        auto clipped=(y>-6)|(y+sq(a)>-1)|(y+sq(z)<1);
        F exact=0;
        if(any(ok&(w<1.f)&clipped))exact=integral<0>(y,a,z);
        F r=hi(1,-y),v=1/sq(r);
        F full=(.5f+v*(.026785714286f+.006510416667f*v))/sqrtF(r);
        point=sel(clipped,exact,full);
    }
    if(any(ok&(w>0)&(h<1.f))){
        F change=integral<1>(y-wide,a,z)-integral<1>(y+wide,a,z);
        one=hi(0,change)/hi(.01f,2*wide);
    }
    if(any(ok&(w>0)&(h>0))){
        F change=(integral<2>(y-wide-small,a,z)-integral<2>(y-wide+small,a,z))
                -(integral<2>(y+wide-small,a,z)-integral<2>(y+wide+small,a,z));
        two=hi(0,change)/hi(.0001f,4*wide*small);
    }
    auto blend=[](F p,F q,F t){return sel(t>0,sel(t<1,mix(p,q,t),q),p);};
    return mask((unit/half)*blend(point,blend(one,two,h),w),ok);
}
struct Pair {
    F near=0,far=0;
    inline Pair(V p,V d,F depth,F width,V right,V up){
        F t=-dot(p,d);
        F r2=dot(p,p);
        auto available=(t>0)|(r2<radius*radius+band);
        if(!any(available))return;
        V closest=p+d*t;
        F b2=dot(closest,closest);
        F y=(b2-radius*radius)*(1/band);
        F k=absF(t)*width*(1/band);
        F x=absF(dot(closest,right))*k,v=absF(dot(closest,up))*k;
        // Across a coarse pixel, integrate in radial distance instead
        // of squared distance. Tangential curvature contributes a mean
        // offset from the variance of the projected detector square.
        F radial=smooth(.6f,2.f,x+v)*smooth(8.f,1.f,-y-x-v);
        if(any(radial>0)){
            F b=sqrtF(b2),ib=1.f/hi(.001f,b);
            V tangent=cross(d,closest)*ib;
            F shape=sq(dot(tangent,right))+sq(dot(tangent,up));
            F bias=sq(t*width)*(shape*(1.f/(12*band)));
            y=mix(y,(b-radius)*(1/half)+bias,radial);
            F jac=mix(1.f,radius*ib,radial);
            x=x*jac;v=v*jac;
        }
        constexpr float inv=1.f/unit;
        if(any((t>0)&(r2>radius*radius-band)))near=mask(column(y,hi(0,t-depth)*inv,t*inv,x,v),r2>radius*radius-band);
        if(any(depth>t))far=mask(column(y,hi(0,-t)*inv,(depth-t)*inv,x,v),available);
    }
    static inline void add(V& color,F amount){
        if(!any(amount>0.f))return;
        // CIE XYZ at 557.7 nm, projected into linear sRGB and
        // renormalized to unit luminance after clipping negative blue.
        V power=color*color+V(.262376f,1.320217f,0.f)*amount;
        color.x=sel(amount>0,sqrtF(power.x),color.x);
        color.y=sel(amount>0,sqrtF(power.y),color.y);
    }
};
struct Transfer {
    const Weather& air;
    float energy;
    const daylight::LandSample* land=nullptr;
    inline void apply(V d,F depth,F width,V& color,F celestial,pelagic::Beam* beams,
                      const Camera* camera,int x,int y,F illuminated,F obscured=0.f)const{
        auto transmit=[&](){air.apply(d,depth,width,color,celestial,beams,camera,x,y,illuminated,obscured,land);};
        // Terrain and cabin rays below the emitting layer cannot reach
        // it in less than the vertical separation from the inner edge.
        auto reaches=depth>absF(air.altitude-layer)-half-.00001f;
        if(energy<=0||!any(reaches))return transmit();
        Pair line(air.p,d,depth,width,camera->right,camera->up);
        // Far-side photons traverse the lower atmosphere. The near
        // branch sits in front of the gas and all low cloud layers.
        line.add(color,mask(line.far*energy,reaches));
        transmit();
        line.add(color,mask(line.near*energy,reaches));
    }
};
}
