#pragma once
// Inside nearsky. A cell of the light volume holds 77 bytes. The base
// address includes the direction of the star. Strides are in cells and
// may be negative at a wrap seam. An inactive ray has no valid address.
static inline F shadowLoss(const uint8_t* data,I base,I dx,I dy,I dz,F u,F v,F w,Mask live){
    auto decode=[&](I step,Mask lanes){
        const I at=addi(base,muli(step,77));
        const I word=_mm512_mask_i32gather_epi32(ivec(0),lanes,at,data,1);
        // Unpack the eighth root before filtering, as in the sky.
        const F t=toF(_mm512_and_si512(word,ivec(255)))*(1.f/255.f);
        return 1.f-sq(sq(sq(t)));
    };
    auto weight=[&](int k){
        return (k&1?u:1.f-u)*(k&2?v:1.f-v)*(k&4?w:1.f-w);
    };
    auto different=[](I q){
        return _mm512_cmpneq_epi32_mask(q,_mm512_permutexvar_epi32(ivec(0),q));
    };
    F lost=0;
    if(!live)return lost;
    if(!(different(base)|different(dx)|different(dy)|different(dz))){
        // All rays address the same eight bytes. Number lanes 0..7
        // by the three corner bits, then share the decoded values.
        I step=_mm512_maskz_mov_epi32(0xaa,dx);
        step=_mm512_mask_add_epi32(step,0xcc,step,dy);
        step=_mm512_mask_add_epi32(step,0xf0,step,dz);
        const F taps=decode(step,0xff);
        for(int k=0;k<8;k++)
            lost=lost+weight(k)*F(_mm512_permutexvar_ps(ivec(k),taps.v));
    }else{
        for(int k=0;k<8;k++){
            const I step=addi(k&4?dz:ivec(0),addi(k&2?dy:ivec(0),k&1?dx:ivec(0)));
            lost=lost+weight(k)*decode(step,live);
        }
    }
    return mask(lost,live);
}
