#pragma once
// Inside peri::geo. An irregular succession of exposed, tapered beds.
// Adjacent mineral changes occur at independent knots. Knot offsets use
// 15 high bits, composition uses 17 low bits of the same stable index.
// The two pieces share the same tangent and the amplitude is normalized
// to second moment 1/2 for use under footprint-integrated material mixes.
namespace sediment {
inline F band(F section,int salt){
    F position=.52331f*section;
    F layer=floorF(position);
    I cell=addi(toI(layer),ivec(salt));
    I a=hash(cell);
    auto seam=[](I q){return .136f+toF(shr(q,17))*(.728f/32768.f);};
    auto pigment=[](I q){
        return toF(_mm512_and_si512(q,ivec(131071)))*(2.842f/131072.f)-1.421f;
    };
    F zero=seam(a);
    F delta=position-layer-zero;
    F step=sel(delta<0,-1.f,1.f);
    I b=hash(addi(cell,toI(step)));
    F t=delta/(step+seam(b)-zero);
    return mix(pigment(a),pigment(b),ease(sat(t)));
}
}
