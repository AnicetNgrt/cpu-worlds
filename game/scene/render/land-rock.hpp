#pragma once
// Rock faces: ground too steep to hold soil or snow. Included by land-detail.hpp.
// Rock lies in beds and is cut by two sets of cracks. Along the cracks blocks break off, one a little higher than the next; a bed stands as a wall and its top lies as a ledge.
// So a slope becomes stairs of blocks, and the wall of every step stairs of smaller blocks, from the width of a cell down to 25 cm. Dip and place of the beds, their thickness,
// the direction of the cracks and the hardness come from the sheet. Every step gives back what it takes, so the slope keeps its mean height.
namespace peri::landsheet::cliffs {
constexpr int SIZES=6;constexpr float LARGEST=178.f,SMALLER=3.7f,HIGH=.55f;      // m between the cracks of the largest blocks; times narrower the next; height of a step for its width
inline F byte(I h,int from){return toF(_mm512_and_si512(shr(h,from),ivec(255)))*(1.f/255.f);}
inline F edge(F x,F& rate){constexpr float WIDE=.055f;const F t=sat(x*(1.f/WIDE)+.5f);rate=6.f*t*(1.f-t)*(1.f/WIDE);return t*t*(3.f-2.f*t);}
// How much higher or lower the block here broke off, in steps, -.8 to .8, and how that changes over one block along u and v. The second cracks end at the first ones, as in real rock.
inline F block(F u,F v,I column,I row,int salt,F& du,F& dv){
    const F iu=floorF(u),iv=floorF(v);const I a=addi(toI(iu),column),b=addi(toI(iv),row);F ru;
    const F s=edge(u-iu-.2f-.6f*byte(hash(addi(muli(a,0x1f123bb5),ivec(salt))),0),ru);F side[2],rate[2];
    for(int k=0;k<2;k++){
        const I c=addi(a,ivec(k-1));F r;const F t=edge(v-iv-.2f-.6f*byte(hash(addi(addi(muli(c,0x5a3b9c71),muli(b,0x2c1b3c6d)),ivec(salt+77))),0),r);
        const auto kind=[&](int j){const F r=byte(hash(addi(addi(muli(c,0x1f123bb5),muli(addi(b,ivec(j-1)),0x3d4d51cb)),ivec(salt+191))),0)-.5f;return r*(.2f+3.2f*r*r);};      // most blocks hardly moved, a few broke off deep
        const F low=kind(0),high=kind(1);side[k]=mix(low,high,t);rate[k]=(high-low)*r;
    }
    constexpr float FAR=1.6f;du=(side[1]-side[0])*ru*FAR;dv=mix(rate[0],rate[1],s)*FAR;return mix(side[0],side[1],s)*FAR;
}
template<bool grad> inline void add(const Spot& at,Detail& out){
    F bare=smooth(.42f,.72f,at.steep);if(!any(bare>0.f)||!at.here.has(bed_start))return;
    const F cell=at.here.cell();const Mask near=at.footprint<.72f*HIGH*cell;if(!grad&&!near)return;
    bare=bare*smooth(.45f,.05f,at.here(loose));if(!any(bare>0.f))return;
    if constexpr(grad){out.rough=out.rough+mask(bare*sq(at.steep)*.5f,Mask(~near));if(!near)return;}      // from afar only roughness is left
    const Eye::Local& square=at.eye.local[0];const Square& world=active.list[0];const V e(square.e),f(square.f);const F pe=dot(e,at.p),pf=dot(f,at.p);
    double oe=0,of=0;for(int j=0;j<3;j++)oe+=at.origin()[j]*world.e[j],of+=at.origin()[j]*world.f[j];
    const F hard=at.here(hardness),thick=at.here(bed_thickness),turn=at.here(crack_direction)*(1.f/22.5f);V dip(0.f);if constexpr(grad)dip=e*at.here(bed_e)+f*at.here(bed_n);
    // Cracks keep one of four directions over a region, 22.5 degrees apart, and the blocks of two regions mix where they meet.
    const F sector=floorF(turn),next=smooth(.4f,.6f,turn-sector);const I first=toI(sector);
    F height=at.height-at.here(bed_start);V slope=at.slope;float d=LARGEST;
    for(int k=0;k<SIZES;k++,d*=1.f/SMALLER){
        const float t=d*HIGH;const F fits=smooth(1.2f,.95f,d/cell);if(!any(fits>0.f))continue;const F seen=smooth(.6f,.15f,at.footprint*(1.f/t));
        // Rock of thin beds makes low steps, thick beds high ones.
        const F amount=bare*fits*(.70f+.30f*hard)*(.55f+.45f*bell((thick-std::log2(t))*.55f));
        if constexpr(grad)out.rough=out.rough+mask(amount*(1.f-seen)*sq(at.steep)*.25f,near);
        const F share=amount*seen;if(!any(share>0.f))continue;
        const int salt=0x3c6ef372+k*0x1f83d9ab;F jut(0.f);V turned(0.f);
        for(int s=0;s<4;s++){
            const auto is=[&](int more){return _mm512_cmpeq_epi32_mask(_mm512_and_si512(addi(first,ivec(more)),ivec(3)),ivec(s));};
            const F w=mask(1.f-next,is(0))+mask(next,is(1));if(!any(w>0.f))continue;
            constexpr double C[4]={1,.92387953251128674,.70710678118654752,.38268343236508977};const double c=C[s],n=s?C[4-s]:0,u=(oe*c+of*n)/d,v=(of*c-oe*n)/d,iu=std::floor(u),iv=std::floor(v);
            F du,dv;const F b=block((pe*float(c)+pf*float(n))*(1.f/d)+float(u-iu),(pf*float(c)-pe*float(n))*(1.f/d)+float(v-iv),ivec(int(int64_t(iu)&0xffffff)),ivec(int(int64_t(iv)&0xffffff)),salt+s*977,du,dv);
            jut=jut+w*b;if constexpr(grad)turned=turned+(e*(du*float(c)-dv*float(n))+f*(du*float(n)+dv*float(c)))*(w*(1.f/d));
        }
        // The bed that this height lies in: beds are thick and thin, the lower part is wall, the upper part wears back to a ledge.
        const F z=height*(1.f/t)+jut,iz=floorF(z),part=z-iz;const I here=toI(iz);
        const auto top=[&](int j,I& h){h=hash(addi(muli(addi(here,ivec(j)),0x6b43a9b5),ivec(salt+313)));return F(float(j))+.15f+.7f*byte(h,0);};
        I hb,ha,hc;const F middle=top(0,ha),below=top(-1,hb),over=top(1,hc);const auto upper=part>middle;const F low=sel(upper,middle,below),tall=sel(upper,over,middle)-low;
        const F x=(part-low)*(1.f/tall),strong=byte(_mm512_mask_blend_epi32(upper,hb,ha),8),stands=.35f+.65f*byte(_mm512_mask_blend_epi32(upper,hb,ha),16);      // every bed is as hard as it is: some stand out, some hardly show
        constexpr float ROUND=.10f;const F wall=.45f+.40f*strong,narrow=.38f-.22f*hard,steeper=wall*(1.f/narrow),flatter=(1.f-wall)/(1.f-narrow),bend=(x-narrow)*(1.f/ROUND);      // the wall is `wall` of the step's height on `narrow` of its slope
        const F strength=share*stands,rise=((steeper*lo(x,narrow)+flatter*hi(x-narrow,0.f)-(steeper-flatter)*(ROUND*.25f)*sq(sat(1.f-absF(bend)))-x)*tall*strength-.365f*(.65f-narrow)*share)*t;
        const F broken=.35f*t*share;height=height+rise;out.height=out.height+rise+jut*broken;      // where the beds lie along the slope, whole slabs are gone between the cracks
        if constexpr(grad){
            const F w=sat(bend*.5f+.5f);const V more=(slope-dip+turned*t)*((mix(steeper,flatter,w*w*(3.f-2.f*w))-1.f)*strength);
            slope=slope+more;out.slope=out.slope+more+turned*broken;
        }
        bare=bare*mix(F(1.f),.12f+.88f*sat((narrow+.05f-x)*20.f),strength);      // smaller blocks stand in the walls; ledges are smoother
    }
}
}
