#pragma once
// Resolve mineral grains and litter inside a surface sample.
// inside a macro sample. A change of angular support may change variance
// and occlusion, but should not select a different albedo for the whole
// parent. Evaluate the unmodulated state of the same pigment mixtures
// without asking for a second terrain sample or a second light solve.
inline V parentBed(const terrestrial::Column& column,const Surface& s,V n,V up,F slope,F growth,
    F clast,F dry,F wet,F litter){
    F fertile=sat(.211f+growth*.641f+wet*.187f-.47f*sq(slope));
    F moss=smooth(-.082f,.762f,fertile);
    F flake=smooth(-.21f,.548f,.61f*moss-.28f*wet-.33f);
        V ground=column.soil*(.88f*(1.f-.31f*wet)*(.654f+.407f*(.811f+.011f*flake)));
    F rock=hi(clast,smooth(.241f,.727f,s.rock+.417f*sq(slope)));
    if(any(rock>0.f)){
        V face=column.bedrock*(.43f+1.092f*.489f);
        V fracture=column.bedrock*V(.673f,.817f,1.04f)*(.774f+.462f*.489f);
        face=mix(face,fracture,clast*(1.f-.72f*dry));
        face=mix(face,column.herb*(.66f+.61f*.489f),smooth(.26f,.732f,moss*.42f));
        F mantle=smooth(.081f,.481f,column.grass+1.32f*column.trees+.18f*wet)*
                 (1.f-smooth(.09f,.69f,dry))*(1.f-sat(column.frost))*smooth(.012f,.106f,s.rock);
        if(any(mantle>0.f)){
            F drain=smooth(.977f,.467f,dot(n,up));
            F grove=smooth(.046f,.511f,column.trees);
            F hold=sat(.49f+.389f*grove+.125f*wet-.31f*drain);
            F open=smooth(-.162f,.214f,s.rock-(.224f+.537f*hold+.135f*grove)+.19f*drain);
            V biota=mix(column.soil*V(.83f,.667f,.531f),column.herb*V(.961f,.964f,.767f),sat(.37f+.439f*hold));
            V rind=mix(face*(.887f-.159f*hold-.101f*grove),biota,.144f+.267f*hold);
            V mat=mix(ground,biota,.163f*smooth(.027f,.541f,s.rock));
            face=mix(face,mix(mat,rind,open),mantle);
        }
        ground=mix(ground,face,rock);
    }
    if(any(dry>0.f)){
        F hematite=sat(.425f+.418f*s.sediment+.129f*s.ridges);
        F dust=sat(.487f-.413f*s.rock+.317f*flake);
        V sand=mix(V(1.08f,1.044f,.98f),V(.801f,.599f,.49f),hematite);
        sand=column.soil*mix(sand,V(1.231f),.537f*dust);
        V crust=mix(sand,column.bedrock*.651f,.51f*rock)*.769f;
        V iron=column.bedrock*mix(V(.501f,.327f,.216f),V(1.25f,1.f,.714f),.476f);
        V ash=column.bedrock*.858f;
        V sandstone=mix(iron,ash,.157f+.291f*smooth(-.23f,.57f,0.f)+.277f*(1.f-hematite));
        F exposed=smooth(.038f,.406f,s.rock+.093f*sq(slope)-.022f);
        crust=mix(crust,sandstone*(.71f+.36f*.76f),exposed);
        ground=mix(ground,crust,dry*(1.f-.941f*wet));
    }
    return ground;
}
// First-order change of reflectance in a square-root pigment basis.
// Keep a small unmodulated component in deep voids and dark materials.
inline V contrast(V tone,V centre){
    // A subpixel hole and a quartz grain have bounded area. A dry
    // dark parent cannot turn either into an unbounded colour ratio.
    auto scale=[](F value,F mid){
        F x=(value-mid)/(mid+.071f);
        return 1.f+1.414f*x/sqrtF(1.f+2.39f*x*x);
    };
    return V(scale(tone.x,centre.x),scale(tone.y,centre.y),scale(tone.z,centre.z));
}
