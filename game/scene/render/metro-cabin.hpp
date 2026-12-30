#pragma once
#include "habitat-crew.hpp"
namespace peri::metropolis {
struct Carriage {
    static constexpr float start=5311000.f;
    enum Surface {
        iron,ivory,seal,copper,gold,wood,shell,shade,halo,diffuser,indicator,way,headlight,push,map,
        cork,jade,sill,sconce,teal,wine,sienna,strap,piping,clothes,taillight,roadlight,indigo,sage
    };
    static constexpr float code(Surface material){return start+float(material);}
    static bool lamp(float origin){
        return origin==code(headlight)||origin==code(taillight)||origin==code(roadlight);
    }
    static auto lamp(F origin){
        return (absF(origin-code(headlight))<.5f)|(absF(origin-code(taillight))<.5f)|
               (absF(origin-code(roadlight))<.5f);
    }
    static auto on(const colonies::Surface& s){
        return (s.origin>start-.5f)&(s.origin<start+31.5f);
    }
    static void apply(const colonies::Surface& s,F size,F id,int body,V& paint,V& emit,F& metallic,F& rough){
        F code=s.origin-start;
        auto at=[&](int mat){return absF(code-float(mat))<.5f;};
        auto coat=[&](auto active,V rgb,float m,float r){
            paint=sel(active,rgb,paint);
            metallic=sel(active,F(m),metallic);
            rough=sel(active,F(r),rough);
        };
        auto light=[&](auto active,V rgb){
            coat(active,V(.144f,.161f,.167f),.021f,.211f);
            emit=sel(active,rgb,emit);
        };
        V p=s.coordinates,half=s.extents,n=s.normal;
        auto roof=absF(n.y)>.68f;
        F u=sel(absF(n.x)>.64f,p.z,p.x);
        F v=sel(roof,p.z,p.y);
        auto fract=[](F a){return a-floorF(a);};
        F seed=id*.11267f;
        auto timber=at(wood);
        auto trim=at(copper)|at(gold);
        if(any(timber|trim)){
            V tint=body?V(.693f,.338f,.194f):V(.707f,.442f,.245f);
            coat(timber,tint,.021f,.367f);
            V brass=mix(V(.938f,.703f,.383f),V(.718f,.387f,.212f),mask(1.f,at(copper)));
            coat(trim,brass,.827f,.237f);
        }
        auto twill=at(indigo)|at(sage);
        auto towel=at(teal)|at(wine)|at(sienna)|twill;
        if(any(towel)){
            V base=sel(at(teal),V(.127f,.454f,.428f),sel(at(wine),V(.474f,.177f,.186f),V(.839f,.398f,.166f)));
            F weave=.125f*sine(u*2321.f+v*331.f)*sine(v*2068.f+seed)*smooth(.0048f,.00048f,size);
            // Jacquard ribs and offset pairs of leaves. Preserve the
            // subpixel area once the 2 mm yarn crosses a receiver.
            F row=floorF(v/.049f+.5f);
            F l=fract(u/.059f+row*.5f+.5f)-.5f,h=fract(v/.049f+.5f)-.5f;
            F blade=absF(l+.153f*sine(h*5.f))-.12f;
            F bend=blade*2.8f-.78f*h;
            F radius=sq(bend*2.94f)+sq(h*2.9f);
            F knot=smooth(1.05f,.78f,radius)*smooth(.032f,.001f,size);
            F thread=smooth(.019f,.004f,absF(bend))*smooth(.006f,.0009f,size);
            V yarn=mix(base,V(.878f,.696f,.406f),(.48f-.39f*thread)*knot);
            if(any(twill)){
                // Diagonal ribs reverse every 37 mm. Fade into the area
                // average as soon as the detector spans one stripe.
                F chevron=absF(fract(u/.074f)-.5f)*.037f;
                F a=absF(fract((v+chevron)/.018f)-.5f);
                F width=hi(.005f,size*(.58f/.018f));
                F pick=mix(sat(.5f+(.104f-a)/width),.208f,smooth(.006f,.018f,size));
                V ground=sel(at(indigo),V(.143f,.233f,.374f),V(.272f,.386f,.243f));
                V fleck=sel(at(indigo),V(.698f,.773f,.843f),V(.932f,.754f,.469f));
                yarn=sel(twill,mix(ground,fleck,.331f*pick),yarn);
            }
            yarn=yarn*(1.f+.083f*sine(v*123.3f-u*86.5f)*smooth(.03f,.002f,size));
            coat(towel,yarn*(1+weave),.014f,.774f);
        }
        coat(at(iron),V(.166f,.188f,.215f),.483f,.339f);
        coat(at(seal),V(.076f,.068f,.063f),.026f,.611f);
        coat(at(ivory),V(.851f,.809f,.673f),.14f,.319f);
        coat(at(jade),V(.164f,.453f,.37f),.39f,.313f);
        coat(at(strap),V(.428f,.231f,.115f),.083f,.557f);
        coat(at(piping),V(.855f,.709f,.426f),.131f,.521f);
        if(any(at(cork)|at(sill))){
            F edge=sine(128.f*p.x+244.f*p.z+sine(p.z*212.f));
            F lay=fract(p.z/.198f+.5f);
            F join=mix(smooth(.001f,.014f,lo(lay,1.f-lay)),1.f,smooth(.0016f,.016f,size));
            V shade=mix(V(.224f,.155f,.119f),V(.619f,.448f,.306f),join);
            coat(at(cork),shade*(1.f+.116f*edge*smooth(.02f,.002f,size)),.014f,.493f);
            coat(at(sill),V(.553f,.546f,.481f)*(.77f+.221f*edge),.431f,.368f);
        }
        light(at(shade),V(1.047f,.888f,.668f));
        light(at(halo),V(.837f,.51f,.239f));
        light(at(sconce),V(.761f,.458f,.247f));
        light(at(diffuser),V(1.08f,1.017f,.911f));
        light(at(indicator),V(.882f,.379f,.194f));
        light(at(way),V(.33f,.889f,.611f));
        light(at(headlight),V(1.449f,1.211f,.892f));
        light(at(roadlight),V(1.112f,1.223f,1.318f));
        light(at(taillight),V(1.244f,.317f,.147f));
        light(at(push),V(.539f,.826f,.691f));
        if(any(at(map))){
            F x=p.x/hi(.001f,half.x),y=p.y/hi(.001f,half.y);
            F path=.038f+.24f*smooth(-.296f,.225f,x);
            F q=absF(y-path);
            F station=absF(fract((x+1)*3.49f)-.5f);
            F ink=hi(smooth(.045f,.021f,q),smooth(1.f,.7f,sq(station*9.1f)+sq(q*5.f)))*smooth(.937f,.851f,absF(x));
            V rail=mix(V(.063f,.111f,.123f),body?V(.984f,.527f,.231f):V(.53f,.894f,.619f),ink);
            light(at(map),rail);
        }
    }
};
}
