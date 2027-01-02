#pragma once
#include "parts.hpp"
#include "weather.hpp"
#include "skyenergy.hpp"
// Common radiometric quantities for terrain, water and solid materials.
// heightM is measured from the radius in core.h. Stars are in world axes.
// Irradiances are divided by the unattenuated primary normal irradiance.
// Diffuse and bounce are on upward and downward horizontal surfaces.
// Direct excludes the receiving cosine and local geometric shadow tests.
namespace peri::radiometry {
struct Irradiance {V direct,diffuse,horizon,bounce;};
inline float base(int body){
    return body==0?.00779f:body==3?.00772f:body==4?.00741f:body==2?.007f:.115f;
}
inline V beam(int body,V n,F h,F mu,float radius,double time){
    h=hi(0,h);
    const bool transit=Transit::enabled();
    const bool second=transit?Transit::secondary(radius):radius<.004f;
    auto attenuate=[&](const GasPath& path){
        if(transit&&any(h>float(path.p.cap))){
            F st=len(cross(n,second?sunlight():key()));
            return path.outside<false>(h,mu,0,second,st,0).key;
        }
        return path.evaluate<false,false>(h,mu,0,second).key;
    };
    if(body==0)return attenuate(solar<0>());
    if(body==4)return attenuate(solar<4>());
    if(body==3){
        V background=attenuate(solar<3>());
        if(!volcanism::valid())return background;
        const auto& cell=volcanism::sample(n,time);
        F path=spectral::Vesper::slant(h,mu,spectral::Vesper::gasH);
        F other=spectral::Vesper::slant(h,mu,spectral::Vesper::dustH);
        return background*spectral::decay(V(.876f,1,1.116f)*(path*(3174.f*cell.haze))+
            V(.947f,1,1.073f)*(other*(680.f*cell.ash)));
    }
    const float r=world[body].radius+base(body);
    if(transit){
        F inv=1/(r+h);
        F f=Transit::opening(len(cross(n,second?sunlight():key())),-mu,r*inv,sqrtF(h*(2*r+h))*inv,
                             Transit::sine(Transit::angle(second)));
        return V(f,f,f);
    }
    F edge=(mu*(r+h)+sqrtF(h*(2*r+h)))*(1/(radius*r));
    F cover=disk(edge);
    return V(cover,cover,cover);
}
inline V albedo(int body){
    if(body==4)return V(.639f,.728f,.772f);
    if(body==3)return V(.155f,.091f,.059f);
    return V(.122f,.168f,.114f);
}
template<int body> F visibility(V n,F h,V sun,double time,const pelagic::Eclipse* eclipse)
#ifdef PART_AIR
{
    if constexpr(body==0){
        // Moving craft and the companion sun have no primary eclipse
        // cache. Follow the actual source direction through the same
        // current water and ice as their neighbours.
        if(nearsky::there()){
            const auto& lamps=ephemeris::sun();
            const V a=sun-peri::key(),b=sun-sunlight();
            const bool second=dot(b,b).v[0]<dot(a,a).v[0];
            float angle=float(second?lamps.amberAngle:lamps.mainAngle);
            return nearsky::shade(n,n*(10.f+h),h,sun,time,F(0),angle,::synoptic::revision());
        }
    }
    if(!atmosphere::fields[0].valid())return F(1);
    F mu=dot(n,sun);
    if constexpr(body==0){
        F cover=1;
        V pos=n*(10.f+h);
        if(!eclipse||!eclipse->covered(pos,h)){
            if(nimbus::water()){
                auto sphere=[](F r){return (10.f+r)*(10.f+r);};
                F a=dot(pos,sun),level=.55f*.0316f+.45f*hi(.0078f,lo(h,.0316f));
                F range=hi(0,sqrtF(sq(a)+sphere(level)-dot(pos,pos))-a);
                auto lookup=nimbus::uv(pos+sun*range);
                nimbus::Stack stack(time);
                auto column=stack.query(lookup,h);
                auto rain=stack.query<true>(lookup,h);
                F tau=column.overhead*smooth(.02562f,.02283f,h)
                     +.051300f*rain.overhead*smooth(.02499f,.02259f,h);
                cover=nimbus::Stack::direct(tau,mu);
            }else{
                float k=atmosphere::fields[0].preciseFraction(time);
                cover=met::transmission(atmosphere::fields[0],atmosphere::sea,k,n,h);
            }
        }
        if(eclipse)cover=eclipse->ground(pos,h,cover);
        return mix(cover,1.f,smooth(.0286f,.0316f,h));
    }
    if constexpr(body==4){
        float phase=atmosphere::fields[0].preciseFraction(time);
        auto gas=met::planet(4,phase,n,h);
        F shadow=gas.light;
        if(nimbus::synopticWind()){
            auto chart=nimbus::front(4,n*(11.f+h),sat((h-.0078f)*42.016807f),time);
            shadow=nimbus::Stack::direct(chart.through,mu)*(.54f+.46f*shadow);
        }
        return mix(shadow,1.f,smooth(.0286f,.0316f,h));
    }
    return F(1);
}
#else
;
#endif
template<int body> inline Irradiance sample(V n,F heightM,V sun,double time,bool secondary=false,
          const pelagic::Eclipse* eclipse=nullptr,V floor=albedo(body)){
    static_assert(body==0||body==3||body==4,"Use atmospheric bodies only");
    F mu=dot(n,sun),altitude=heightM*1.e-6f;
    F h=hi(0,altitude-base(body));
    float radius=secondary?.0029f:.0055f;
    V E=secondary?amber():primary();
    V direct=beam(body,n,h,mu,radius,time);
    F light=visibility<body>(n,altitude,sun,time,secondary?nullptr:eclipse);
    auto field=Coefficients(body).read(h,mu,floor,beam(body,n,0,mu,radius,time)*light);
    // Difference between the mean intensity and the two axial moments
    // isolates the brightness of the equatorial directions. Exact for
    // a quadratic zonal expansion about the local vertical.
    V horizon=field.mean*3.f-field.sky-field.ground;
    horizon=V(hi(0,horizon.x),hi(0,horizon.y),hi(0,horizon.z));
    return {E*direct*light,E*field.sky,E*horizon,E*field.ground};
}
}
