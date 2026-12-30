#pragma once
#include "land-sheet.hpp"
// Rivers of the sheet: lines, not cells. planets/live/sheet.cpp lays one smooth curve through the points where the water runs, with a surface that never rises downstream, and lists the pieces of it for each small tile.
// Here a piece cuts its bed and its banks into the ground, so a river is as sharp as the ray is narrow, and its water is one sheet from the spring to the sea.
namespace peri::landsheet {
struct Reach {      // the nearest river
    F away=1.e9f,level=0.f,fall=0.f,depth=0.f;V along=V(0.f);      // metres to the edge of its water (negative in the water), the height of that water over the sea, its fall in metres for a metre, its depth in the middle, the way it runs (length 1)
    Mask flows(F head)const{return (away<1.f)&(level>head);}      // here the river makes the water and not a lake of this height. The last metre is dry bank, which the ground draws
    F speed()const{return lo(6.f,25.f*sqrtF(hi(depth,.05f)*hi(fall,.0002f)));}      // Chezy's rule for a bed of gravel, metres a second
};
// ground: metres over the eye's own. It comes in without rivers and goes out with their beds and banks.
template<bool grad> inline Reach rivers(const Here& here,F& ground,V& slope){
    Reach out;const Eye& eye=*here.eye;const float low=float(eye.own);F open(1.f),cut(1.e9f);V lean(0.f),pull(0.f);F dig(0.f),hold(1.f);
    for(int k=0;k<here.count;k++){
        const Here::Part& at=here.part[k];const Square& q=active.list[at.square];const Row* r=q.of[river_lines];if(!r)continue;
        const Eye::Local& a=eye.local[at.square];const auto over=hi(absF(at.du+a.u),absF(at.dv+a.v))<float((1.-2.*OWN)*q.half);const F mine=mask(open,over);open=sel(over,F(0.f),open);if(!any((mine>0.f)&(here.footprint<r->offset)))continue;
        const int z=shift(q,*r),n=int(r->n);const float wide=r->scale,reach=.375f*wide;
        const F x=at.du*a.inv[z]+a.part[0][z]+.5f,y=at.dv*a.inv[z]+a.part[1][z]+.5f,i=floorF(x),j=floorF(y),u=(x-i-.5f)*wide,v=(y-j-.5f)*wide;
        const I tile=addi(muli(toI(hi(0.f,lo(float(n-1),j+a.whole[1][z]))),n),toI(hi(0.f,lo(float(n-1),i+a.whole[0][z])))),word=load(q.data(*r,0),tile,4),first=shr(word,5);
        const F count=mask(toF(_mm512_and_si512(word,ivec(31))),mine>0.f);if(!any(count>0.f))continue;
        const float* piece=reinterpret_cast<const float*>(q.file+r->at+r->start[1]);
        for(int m=0;m<31&&any(count>float(m));m++){
            const I one=muli(addi(first,ivec(m)),PIECE);const auto get=[&](int w){return F(_mm512_i32gather_ps(one,piece+w,4));};
            const F half=get(9),there=mask(F(1.f),(count>float(m))&(here.footprint<half*6.f));if(!any(there>0.f))continue;
            const F ax=get(0),ay=get(1),bx=get(2)-ax,by=get(3)-ay,cx=get(4)-ax,cy=get(5)-ay,px=u-ax,py=v-ay,ex=cx-2.f*bx,ey=cy-2.f*by;      // the curve is 2 t b + t t e from its start
            F t=sat((px*cx+py*cy)/hi(1.e-3f,cx*cx+cy*cy)),dx,dy,gx,gy;
            for(int step=0;;step++){
                dx=t*(2.f*bx+t*ex)-px;dy=t*(2.f*by+t*ey)-py;gx=2.f*(bx+t*ex);gy=2.f*(by+t*ey);if(step==3)break;
                const F g=gx*gx+gy*gy;t=sat(t-(dx*gx+dy*gy)/hi(g*.4f+1.e-3f,g+2.f*(dx*ex+dy*ey)));
            }
            const F far=sqrtF(dx*dx+dy*dy+1.e-8f),h0=get(6),h1=get(7),h2=get(8),depth=get(10),edge=hi(half,.5f*here.footprint),off=far-edge;      // no narrower than a ray
            const F level=h0+t*(2.f*(h1-h0)+t*(h0-2.f*h1+h2)),part=sat((far-half)*(1.f/reach)),steep=1.f/hi(1.e-4f,1.f-part*part),bed=sq(far/edge);
            const auto wet=off<0.f;const F bank=sel(wet,depth*(bed-1.f),.7f*off*steep),mine=sel((there>0.f)&(part<1.f),level-low+bank,F(1.e9f));      // nothing of a river reaches further than its tiles know of it
            const Mask closer=(there>0.f)&(part<1.f)&(off<out.away);hold=sel(closer,steep,hold);out.away=sel(closer,off,out.away);out.level=sel(closer,level,out.level);out.depth=sel(closer,depth,out.depth);
            const F d0=get(11),d1=get(12),d2=get(13),fade=1.f-sq(part),over=(d0+t*(2.f*(d1-d0)+t*(d0-2.f*d1+d2)))*sq(fade);dig=sel(closer,over,dig);      // the ground comes down to the bank, less and less away from it
            const F length=sqrtF(gx*gx+gy*gy+1.e-6f),fall=2.f*((h1-h0)+t*(h0-2.f*h1+h2))/length;out.fall=sel(closer,0.f-fall,out.fall);
            if constexpr(grad){
                out.along=sel(closer,V(a.e)*(gx/length)+V(a.f)*(gy/length),out.along);
                const auto lower=mine<cut;const F side=sel(wet,2.f*depth*far/(edge*edge),.7f*steep*(1.f+2.f*part*part*steep))/far,du=fall*gx/length-side*dx,dv=fall*gy/length-side*dy;
                const F side2=sel(wet,0.f,4.f*part*fade/(reach*far))*(d0+t*(2.f*(d1-d0)+t*(d0-2.f*d1+d2))),run=2.f*((d1-d0)+t*(d0-2.f*d1+d2))*sq(fade)/(length*length);
                pull=sel(closer,V(a.e)*(gx*run+dx*side2)+V(a.f)*(gy*run+dy*side2),pull);
                const V way=V(a.e)*du+V(a.f)*dv;lean=V(sel(lower,way.x,lean.x),sel(lower,way.y,lean.y),sel(lower,way.z,lean.z));
            }
            cut=lo(cut,mine);
        }
    }
    const auto near=out.away<1.e8f;if(!any(near))return out;
    ground=ground-dig;if constexpr(grad)slope=slope-pull;
    // The water stands in its bed even where the cells round it are lower: a bank as high as the water, then down again.
    const F lip=sel(near,out.level-low+.08f*lo(1.f,hi(0.f,out.away))-1.5f*hi(0.f,out.away-1.f)*hold,F(-1.e9f));const Mask held=lip>ground,dug=(cut<hi(ground,lip))|(out.away<0.f);
    if constexpr(grad){const auto put=[&](F s,F l){return sel(dug,l,sel(held,F(0.f),s));};slope=V(put(slope.x,lean.x),put(slope.y,lean.y),put(slope.z,lean.z));}
    ground=sel(dug,cut,sel(held,lip,ground));return out;
}
}
