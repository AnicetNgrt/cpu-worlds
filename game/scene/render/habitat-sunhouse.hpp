#pragma once
#include "metal.hpp"
#include "habitat-orchard.hpp"
#include "habitat-hullwork.hpp"

namespace peri::yard {
// The raised crop trays and lamp bars are at fixed radial depths. A
// ray through any of the four roof sections enters one common room.
// The same chart is used for direct and reflected views of a garden.
struct Sunhouse {
    using Select=decltype(F(0)<F(1));
    static constexpr int count=4*Orchard::glassTypes;
    static V local(const Surface& hit,Select live){
        static constexpr auto pivots=[](){
            std::array<float,count*3> offsets{};
            for(int j=0;j<Orchard::glassTypes;j++){
                const auto frames=Orchard::canopy(j);
                for(int i=0;i<4;i++){
                    const auto a=frames[i],b=frames[i+1];
                    const int k=4*j+i;
                    offsets[k]=float(.5*(a.x+b.x)-(j%2?14.:-14.));
                    offsets[count+k]=float(.5*(a.z+b.z));
                    offsets[2*count+k]=float(.5*(a.y+b.y));
                }
            }
            return offsets;
        }();
        I index=toI(mask(hit.origin-Orchard::glassMark,live));
        auto get=[&](int k){
            const auto v=pivots.data()+k*count;
#ifdef __AVX512F__
            return F(_mm512_i32gather_ps(index,v,4));
#else
            return F(_mm512_i32gather_ps(v,index,4));
#endif
        };
        return sel(live,hit.coordinates,V(0))+V(get(0),get(1),get(2));
    }
    __attribute__((noinline)) static V through(const Surface& hit,F width,F view,F solar,Select live,
                                               V& paint,F& metal,F& rough){
        V p=local(hit,live),d=hit.incident;
        auto stripe=HullWork::stripe;
        auto edge=absF(hit.normal.x)>absF(hit.normal.z);
        F u=sel(edge,p.z,p.x);
        F post=stripe(u,3.54f,.047f,width);
        F rib=stripe(p.y+.86f,4.76f,.067f,width);
        F joint=post+(1-post)*rib;
        F gasket=hi(stripe(u,3.54f,.084f,width),stripe(p.y+.86f,4.76f,.104f,width));
        V glass=mix(V(.026f,.093f,.117f),V(.11f,.155f,.174f),gasket);
        paint=sel(live,mix(glass,V(.582f,.627f,.596f),joint),paint);
        metal=sel(live,.088f+.656f*joint,metal);
        rough=sel(live,.168f+.24f*gasket,rough);
        V chamber(.014f,.047f,.045f);
        if(any(live&(width<3.6f))){
            F down=hi(.19f,-d.z),blur=hi(.005f,width/down);
            F along=hi(0,p.z-1.42f)/down;
            V crop=p+d*along;
            F side=8.81f-.31f*hi(0.f,absF(crop.y)-16.f);
            F inside=sat(.5f+(side-absF(crop.x))/blur)*sat(.5f+(29.f-absF(crop.y))/blur);
            F rack=1-stripe(crop.x,2.38f,.271f,blur);
            F gap=stripe(crop.y,9.33f,.51f,blur);
            F path=hi(gap,1-rack);
            F species=HullWork::district(crop.x+1.19f,crop.y,blur,blur,2.38f,9.33f);
            F leaves=HullWork::district(crop.x,crop.y,blur,blur,.237f,.36f);
            F glint=stripe(crop.x+.341f,2.38f,.037f,blur);
            V shoot=mix(V(.019f,.092f,.051f),V(.174f,.274f,.048f),species);
            shoot=shoot*(.34f+leaves*1.35f);
            V tray=mix(shoot,V(.037f,.045f,.052f),path)+V(.412f,.257f,.097f)*glint;
            V lamp=p+d*(hi(0,p.z-4.25f)/down);
            F rail=stripe(lamp.x+1.19f,4.76f,.054f,blur)*(1-stripe(lamp.y,9.33f,.94f,blur));
            rail=rail*smooth(4.25f,4.46f,p.z);
            V produce=tray*(.51f+.91f*solar)+V(.697f,.579f,.371f)*rail;
            F clear=smooth(.15f,.34f,-d.z)*smooth(.45f,.68f,p.z);
            chamber=mix(chamber,produce,inside*clear*smooth(3.6f,1.3f,width));
        }
        return mask(chamber*((1.f-gasket)*(1.f-.84f*pow5(1-view))),live);
    }
};
}
