#pragma once
// File scope, after simd.hpp. One incident field will shade this material.
// All spectra are LINEAR reflectances except where named sqrt*, including
// the two tissue colours given to a standing plant or a patch of them.
#include "earth.hpp"
#include <cstdlib>
namespace peri::landMaterial {
inline bool enabled(){
    static const bool active=[](){
        const char* p="1";
        return p && p[0]=='1' && p[1]=='\0';
    }();
    return active;
}
inline V bounded(V v){return V(sat(v.x),sat(v.y),sat(v.z));}
inline V sqrtAlbedo(V v){return V(sqrtF(sat(v.x)),sqrtF(sat(v.y)),sqrtF(sat(v.z)));}
inline V linear(earth::Rgb<F> v){return V(v.x*v.x,v.y*v.y,v.z*v.z);}
inline F greenY(V v){return .245f*v.x+.692f*v.y+.063f*v.z;}
inline V gray(F a){return V(a,a,a);}
// Limit the chroma of the living material before mixing it with the
// exposed substrate. The input and result are linear reflectance.
// Keep photometric luminance, including in the dampest growing sites.
// Leaves no mark on an already admissible tissue or on a black one.
inline V living(V c){
    const F r=hi(c.x,c.y*(1.f/1.9f));
    const F b=lo(hi(c.z,.34f*c.y),.85f*r);
    const F before=.2126f*c.x+.7152f*c.y+.0722f*c.z;
    const F after=.2126f*r+.7152f*c.y+.0722f*b;
    const F scale=before/hi(1.e-20f,after);
    return sel((r>c.x)|(b<c.z)|(b>c.z),V(r,c.y,b)*scale,c);
}
struct Growth {
    V body,tip;
    F straw,seed,height;
    V moss,fallen;
};
// Pure kinds have one weight set to one. The field uses fractions to
// integrate any mixture, including a patch straddling a wet hollow.
struct Kind {
    F sedge=0,fescue=0,feather=0;
};
inline Kind habit(F dry,F wet,F normalUp,F field,F patch){
    F sedge=smooth(.52f,.91f,1.f-dry+.56f*wet+.08f*field+.16f*patch)
           *smooth(.63f,.958f,normalUp);
    F feather=(1.f-sedge)*smooth(.39f,.79f,dry+.18f*field-.09f*patch
                         +.31f*(1.f-normalUp)-.44f*wet);
    return {sedge,hi(0.f,1.f-sedge-feather),feather};
}
// Four planet-fixed fields with periods of 1310, 173, 23 and 3.1 m.
// For growing geometry use the planted foot, never the bent end. The
// standing plants and their area average inherit the same grain.
inline Growth meadow(F land,F field,F patch,F tuft,F dry,F wet,F normalUp,
                     V sqrtHerb,F growth,F senescence,Kind kind={}){
    F value=kind.sedge+kind.fescue+kind.feather;
    auto defaults=habit(dry,wet,normalUp,field,patch);
    F inverse=1.f/hi(.00001f,value);
    F sedge=sel(value>.00001f,sat(kind.sedge*inverse),defaults.sedge);
    F feather=sel(value>.00001f,sat(kind.feather*inverse),defaults.feather);
    F access=sat(1.f-dry+.46f*wet);
    F stress=.78f*dry+.42f*senescence+.24f*(1.f-growth)
           +.32f*(1.f-sat(normalUp))-.26f*wet;
    F band=.27f*land+.195f*field+.104f*patch+.041f*tuft;
    F straw=smooth(.19f,.86f,stress+band);
    F grain=sat(.30f+.52f*patch+.38f*field)*smooth(.13f,.61f,straw)*smooth(1.f,.72f,straw);
    // Flow from blue-green shaded leaves into yellow-green dry fringes.
    // The stems at the soil surface inherit their own substrate below.
    F fresh=sat(.49f+.39f*field-.30f*land+.23f*patch+.07f*tuft);
    V spring=mix(V(.054f,.137f,.079f),V(.199f,.326f,.067f),fresh);
    V strawTone=mix(V(.258f,.158f,.061f),V(.445f,.351f,.125f),
                    sat(.60f-.32f*field+.41f*land-.20f*patch));
    V body=mix(spring,strawTone,straw);
    body=mix(body,sqrtHerb*sqrtHerb,.16f)*(.987f+.036f*tuft);
    body=body*(V(1)+V(-.27f,.015f,.22f)*sedge+V(.117f,.051f,.059f)*feather);
    V leaf=mix(V(.276f,.403f,.097f),V(.57f,.444f,.174f),straw);
    V tip=mix(body,leaf,.48f+.12f*patch);
    tip=mix(tip,V(.356f,.181f,.074f),.41f*grain);
    F length=.30f+.27f*access+.16f*field+.13f*patch+.09f*tuft+
             .10f*grain-.06f*(1.f-growth);
    V moss=mix(V(.029f,.087f,.048f),V(.159f,.194f,.055f),
               sat(.24f+.43f*dry+.22f*land+.36f*patch+.15f*tuft));
    V fallen=mix(V(.084f,.044f,.017f),V(.307f,.163f,.055f),
                 sat(.32f+.46f*dry+.22f*senescence+.17f*tuft-.29f*field));
    return {living(bounded(body)),living(bounded(tip)),straw,grain,hi(.045f,length),
            living(moss*(1.f-.21f*wet)),living(fallen*(1.f-.42f*wet))};

}
struct Site {
    F land=0,field=0,patch=0,tuft=0,fibre=0;
    F pressure=0,wood=0,snow=0,slab=0,foreshore=0,room=1;
    F growth=1,senescence=0,normalUp=1;
    V sqrtHerb=V(0);
};
struct Sample {
    V rho,rock,soil,sand;
    Growth leaf;
    F cover,stone,frost;
};
// Inherited palette, humus, mineral exposure and green cover. Neither
// illumination nor a position-dependent exception belongs here.
inline Sample sample(V n,const earth::Spot<F>& s,const Site& p){
    const auto g=earth::ground(n.x,n.y,n.z,s);
    Growth plant=meadow(p.land,p.field,p.patch,p.tuft,s.dry,s.wet,
                         p.normalUp,p.sqrtHerb,p.growth,p.senescence);
    F block=sat(.19f+.32f*p.patch+.11f*p.tuft+.41f*s.fringe+.12f*p.fibre);
    V face=mix(linear(g.rock),linear(g.rock2),g.bedded*block);
    F lee=sat(.33f-.53f*s.sunny+.34f*s.hollow+.18f*p.field+.26f*p.tuft);
    face=mix(face,linear(earth::lichen(s.dry)),g.moss*lee);
    V sand=linear(g.sand);
    V soil=linear(g.soil);
    F litter=sat(.08f+.42f*p.wood+.17f*p.field+.09f*p.patch);
    soil=soil*mix(V(1),V(.596f,.634f,.571f),litter);
    F ridge=sat(.4f-.22f*s.hollow+.26f*p.field+.22f*p.patch+.12f*p.tuft);
    F slope=smooth(.37f,1.26f,s.slope+.30f*(ridge-.5f));
    F weather=sat(.25f*s.relief+.25f*p.slab+.20f*(ridge-.5f)+.067f*p.fibre);
    F stone=hi(slope,sat(sq(weather)*1.6f));
    F frost=sat(p.snow*(1.f-.90f*smooth(.42f,1.66f,s.slope)));
    F sandbar=p.foreshore*(1.f-slope);
    V bottom=mix(mix(soil,face,stone),sand,sandbar);
    F fertility=sat(p.pressure+.21f*p.wood);
    F clearing=.39f*p.patch+.23f*p.tuft+.16f*p.field+.11f*p.fibre;
    F meadowShare=smooth(.028f,.485f,fertility)*smooth(-.53f,.084f,
                     fertility-.157f+clearing-.32f*s.slope);
    F cover=sat(meadowShare*(1.f-.94f*stone)*(1.f-sandbar)*p.room);
    V living=mix(plant.body,plant.tip,.23f);
    V mat=mix(bottom,living,cover);
    // All material below snow stays in the same proportions as it melts.
    V snow=mix(V(.58f,.63f,.695f),V(.86f,.91f,.924f),sat(.63f+.20f*p.field-.31f*p.tuft));
    V rho=mix(mat,snow,frost);
    return {bounded(rho),face,soil,sand,plant,cover*(1.f-frost),stone*(1.f-frost),frost};
}
// Area above a true attachment. Keep the centre exactly equal, also
// under fast motion and for subpixel contacts. The polynomial has zero
// slope and curvature at both ends. Never change geometry or alpha here.
inline F emergence(F height,F stature){
    F q=sat((height/hi(1.e-6f,stature)-.035f)*(1.f/.63f));
    return sat(q*q*q*(10.f+q*(6.f*q-15.f)));
}
inline V join(V foot,V tip,F free){
    return sel(free>0.f,sel(free<1.f,mix(foot,tip,free),tip),foot);
}
inline F join(F foot,F tip,F free){
    return sel(free>0.f,sel(free<1.f,mix(foot,tip,free),tip),foot);
}
} // namespace peri::landMaterial

