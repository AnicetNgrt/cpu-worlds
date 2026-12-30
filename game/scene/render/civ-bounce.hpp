#pragma once
// PERI_CIV_BOUNCE=1, see shadowkeep put-bounce.py. All values are linear powers; reflectances, not roots.
namespace peri::bounceLight {
inline bool on(){static const bool q=[]{const char* s="1";return s&&*s=='1';}();return q;}
// Light that goes back and forth between surfaces of reflectance r that hide the share shut of each other's sky.
inline V again(V r,F shut){return V(1.f/(1.f-lo(.9f,r.x)*shut),1.f/(1.f-lo(.9f,r.y)*shut),1.f/(1.f-lo(.9f,r.z)*shut));}
// Share of the ground in front of a surface that the sun reaches. Turned to the sun: all. Turned away: the surface shades its own foot as far as the sun is low.
inline F footSun(F turned,F up){const F away=.6f*(1.f-sqrtF(sat(1.f-sq(up))));return mix(away,F(1),smooth(-.12f,.12f,turned));}
struct Here {F open=1.f,hit=0.f,wall=0.f;V rho=V(.2f);};      // what umbra.hpp knows of this place, and the colour of the ground around it
inline Here& here(){static thread_local Here q;return q;}
// Light on a surface of normal n from sky, ground and slopes, for soil, rock and river banks alike. around: colour of what lies about; hard: the normal that decides whether it is turned to the
// sun; sun_, red_: share of the two stars that reaches this place; stand: share of the ground under trees; open_: the sky as the engine has it for this normal. low: light from the ground below.
template<class Field> inline V arriving(const Field& field,V up,V n,V hard,V around,const Here& q,F sun_,F red_,F stand,V open_,V& low){
    const auto positive=[](V v){return V(hi(0.f,v.x),hi(0.f,v.y),hi(0.f,v.z));};
    const F opening=sat(q.open),shut=1.f-opening,high=sat(dot(up,field.sun)),high2=sat(dot(up,field.amber));
    const V sun=field.primary?field.keyLight:V(0),red=field.warm?field.red:V(0),top=positive(field.up),gain=around*again(around,shut);
    const F facing=sat(q.hit/hi(.02f,shut)),lit=sat(high/sqrtF(hi(.0004f,1.f-sq(high)))/hi(.02f,sqrtF(shut/hi(.02f,opening))));      // the sun comes down the slopes opposite as far as the skyline behind us lets it
    low=gain*(sun*(high*sun_*footSun(dot(hard,field.sun),high))+sun*(high*(1.f-sun_)*footSun(F(-1),high)*opening)+red*(high2*red_*footSun(dot(hard,field.amber),high2))+top*opening);
    const V slopes=gain*(red*(.5f*high2*red_)+top*(.5f+.5f*opening));
    V sky=positive(open_+(low-field.down)*((.5f-.5f*dot(n,up))*(1.f-stand)));F direct=shut*facing*lit;
    if(any(q.wall>0.f)){      // the sunlit slope on the side away from the sun: its mean n.sun times the share of a wall's view it fills. It stands where the engine saw sky, or it is among the slopes that already close this place: then the larger of the two counts, not both
        const V flat=field.sun-up*dot(up,field.sun);const F away=-dot(n,flat)/sqrtF(hi(.0001f,dot(flat,flat))),seen=sq(.5f+.5f*away);
        sky=positive(sky-field.rim*(lo(.5f,1.6f*q.wall)*seen*(1.f-stand)));direct=hi(direct,q.wall*seen);
    }
    return mix(slopes,sky,opening)+gain*sun*direct;
}
// Water: its own colour from below the surface, and the mirror image of sun and sky by Fresnel.
inline V water(V sun,F up,V sky){const V deep(.022f,.049f,.073f);const F m=1.f-sat(up),mirror=.02f+.98f*(sq(sq(m))*m);return sun*(deep+V(mirror,mirror,mirror))+sky*(deep+V(.066f,.066f,.066f));}
}
