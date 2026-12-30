#pragma once
#include "habitat-material.hpp"
#include "habitat-alloy.hpp"
namespace peri::metropolis::terminal {
// All dimensions are local metres. The sleeves around the four main
// hoists, pressure doors and maintenance passages have enough separation
// to resolve from the incoming guideway. Keep line coverage at distance.
struct Finish {
    F width;
    F stroke(F v,float full)const{
        return sat((.5f*full-absF(v))/width+.5f)*lo(1.f,full/width);
    }
    F course(F v,float step,float full)const{
        F center=(frac(v*(1.f/step)+.5f)-.5f)*step;
        return mix(stroke(center,full),full/step,smooth(.25f*step,.94f*step,width));
    }
    static auto on(const colonies::Surface& s){
        return (s.origin>4718591.5f)&(s.origin<4718612.f);
    }
    __attribute__((noinline)) void apply(const colonies::Surface& s,bool coast,F skin,
                       V& paint,V& emit,F& metallic,F& rough)const{
        const auto active=on(s);
        auto is=[&](int mat){return absF(skin-float(mat))<.5f;};
        auto dice=[](F a,F b){return yard::Finish::dice(a,b);};
        V p=s.coordinates,h=s.extents;
        auto top=s.normal.y>.983f;
        auto side=absF(s.normal.x)>.62f;
        F sector=mask(s.origin-4718592.f,active);
        F u=sel(side,p.z,p.x);
        F v=sel(top,p.z,p.y),rise=p.y+h.y;
        V trim=coast?V(.131f,.42f,.409f):V(.87f,.516f,.118f);
        V white(.817f,.849f,.815f),charcoal(.071f,.086f,.111f);
        auto casing=active&(absF(s.kind-1.f)<.5f)&(h.x>1.15f)&(h.y>3.f)&(absF(s.normal.y)<.98f);
        if(any(casing)){
            F angle=yard::azimuth(p.x,p.z);
            F perimeter=6.28318530718f*h.x;
            F x=(.5f+angle*.15915494309f)*perimeter;
            // Keep a whole number of gores around the sleeve. The ends
            // of adjacent half courses share their corner gussets.
            F divisions=hi(8.f,floorF(.5f+perimeter*.76f));
            F z=x*divisions/hi(.01f,perimeter);
            F between=absF(frac(z+.5f)-.5f)*perimeter/divisions;
            F joint=stroke(between,.062f);
            F welt=course(rise,6.1f,.181f);
            F plate=course(rise+.682f,6.1f,.243f);
            F band=course(rise,30.5f,1.97f);
            F cap=smooth(3.4f,2.1f,h.y-absF(p.y));
            F bracket=stroke(between-.235f,.12f)*course(rise+.39f,6.1f,.47f);
            F carbon=course(x,6.18f,.31f)*smooth(1.44f,.31f,width);
            F salt=dice(floorF(z)+sector*41.f,floorF(rise/6.1f));
            F drip=.11f*smooth(1.74f,.03f,frac((rise+.2f)/6.1f)*6.1f);
            F quality=.941f+.199f*(salt-.5f)*smooth(1.9f,.38f,width)
                     -.42f*joint-.14f*plate-.28f*bracket-.7f*welt-drip;
            V hue=mix(paint,trim,sat(.78f*band+.311f*cap));
            hue=mix(hue,charcoal,.63f*carbon);
            hue=mix(hue,white,course(rise-1.6f,30.5f,.64f)*.9f);
            paint=sel(casing,hue*quality,paint);
            metallic=sel(casing,lo(.69f,metallic+.411f*welt+.17f*plate),metallic);
            rough=sel(casing,lo(.871f,rough+.10f*(salt-.5f)+.167f*joint),rough);
        }
        auto apron=active&is(tarmac)&top&(h.x>18.f);
        if(any(apron)){
            // Transfer apron for the short-hop ferry. Inner locating
            // circle, landing centre, lead-in lines, shoulder and drains.
            F a=absF(p.x),b=absF(p.z);
            F r=sqrtF(p.x*p.x+p.z*p.z);
            F ring=stroke(r-5.01f,.43f);
            F shoulder=stroke(a-17.03f,.381f)*stroke(b,28.2f);
            F corners=stroke(b-12.31f,.291f)*smooth(20.1f,19.7f,a)*smooth(9.f,9.3f,a);
            F centre=hi(stroke(a-1.72f,.89f)*stroke(b,5.83f),stroke(b,.94f)*stroke(a,3.54f));
            F guide=stroke(b,.31f)*smooth(5.11f,5.42f,r);
            F mat=course(p.x,2.f,.064f)+course(p.z,2.f,.059f);
            F tread=course(p.x,1.01f,.52f)*stroke(a-20.12f,4.87f)*stroke(b,23.91f);
            V tint=mix(V(.192f,.212f,.229f),V(.292f,.309f,.324f),smooth(5.f,12.f,r));
            tint=tint*(1.f-.237f*mat-.08f*course(a,5.8f,1.17f)*stroke(b,19.f));
            tint=mix(tint,white,hi(centre,corners)*.93f);
            tint=mix(tint,V(.969f,.631f,.173f),hi(hi(ring,shoulder),hi(tread*.812f,guide)));
            paint=sel(apron,tint,paint);
            metallic=sel(apron,F(.149f),metallic);
            rough=sel(apron,F(.694f),rough);
        }
        auto panel=active&(s.kind<.5f)&(absF(s.normal.y)<.5f)&(h.y>1.1f)&
                 (is(enameled)|is(limestone)|is(iron)|is(basalt)|is(patina)|is(gunmetal)|is(bronze));
        if(any(panel)){
            F breadth=sel(side,h.z,h.x),edge=breadth-absF(u),end=h.y-absF(v);
            F x=u+breadth;
            F cladding=hi(course(x,2.43f,.113f),course(rise,3.11f,.141f));
            F seam=hi(course(x,1.215f,.048f),course(rise,1.555f,.037f));
            F joist=course(x-.281f,9.72f,.413f);
            F row=course(rise-.413f,6.22f,.312f);
            F wear=dice(floorF(x/2.43f)+sector*11.2f,floorF(rise/3.11f));
            F edgeWear=hi(smooth(.74f,.09f,edge),smooth(.64f,.21f,end));
            F runoff=dice(floorF(x/.344f)+7.3f*sector,floorF(rise/6.22f))*
                   smooth(.49f,.11f,width)*smooth(1.91f,.16f,frac(rise/6.22f)*6.22f);
            F strength=1.f-.41f*cladding-.24f*seam-.253f*edgeWear-.282f*runoff+
                       .179f*(wear-.5f)*smooth(2.81f,.74f,width);
            F foot=stroke(rise-.98f,1.74f);
            V shell=mix(paint,trim,lo(.98f,foot*.237f+joist*.114f+row*.223f));
            shell=mix(shell,charcoal,.211f*foot);
            // Individually occupied shutters are inset into the solid
            // access shell. A pressure frame encloses each paired port.
            F bay=absF(frac((x-5.63f)/9.72f+.5f)-.5f)*9.72f;
            F office=smooth(2.2f,3.08f,edge)*smooth(1.07f,1.82f,end);
            F sash=stroke(bay,4.73f)*course(rise-2.27f,6.22f,1.73f)*office;
            F aperture=stroke(bay,4.21f)*course(rise-2.27f,6.22f,1.28f)*office;
            F bar=course(u,1.017f,.113f);
            shell=mix(shell,charcoal,sash);
            shell=mix(shell,V(.117f,.211f,.259f),aperture*(1-bar));
            shell=mix(shell,white,.47f*joist*row);
            paint=sel(panel,shell*strength,paint);
            metallic=sel(panel,lo(.87f,.161f+metallic*.53f+.118f*joist+.219f*aperture),metallic);
            rough=sel(panel,mix(rough,.231f,aperture),rough);
            F worker=dice(sector+floorF((x-.72f)/9.72f),floorF(rise/6.22f)+104.f);
            V lamp=mix(V(.631f,.366f,.173f),V(.417f,.583f,.681f),worker);
            emit=sel(panel,emit+lamp*(aperture*(1-bar)*smooth(.31f,.58f,worker)*.438f),emit);
        }
    }
};
}
