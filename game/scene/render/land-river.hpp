#pragma once
#include "land-sheet.hpp"
// Rivers of the sheet: lines, not cells. planets/live/sheet.cpp lays one smooth curve through the points where the water runs, with a surface that never rises downstream, and lists the pieces of it for each small tile.
// Here a piece cuts its bed and its banks into the ground, so a river is as sharp as the ray is narrow, and its water is one sheet from the spring to the sea.
namespace peri::landsheet {
struct Reach {      // the nearest river
    F away=1.e9f,level=0.f,fall=0.f,depth=0.f;V along=V(0.f);      // metres to the edge of its water (negative in the water), the height of that water over the sea, its fall in metres for a metre, its depth in the middle, the way it runs (length 1)
    Bank bank;
    Mask flows(F head)const{return (away<1.f)&(level>head);}      // here the river makes the water and not a lake of this height. The last metre is dry bank, which the ground draws
    F speed()const{return lo(6.f,25.f*sqrtF(hi(depth,.05f)*hi(fall,.0002f)));}      // Chezy's rule for a bed of gravel, metres a second
};
// Across the river. Water leans on the outer side of a bend: there it digs a deep pool under a steep cut bank. It leaves its gravel on the inner side, as a low bar.
// From one bend to the next it crosses over, wide and shallow, and a straight river swings from side to side in the same way every six widths.
// A river with room and more gravel than it can carry is braided: wide, with islands of that gravel. How often and how far all this swings was measured on many rivers; the curves are ours.
struct Channel {
    F half,depth,bend,braid,thin;      // half its width and its depth at mean flow; how far it leans on its left side (above 0) or right side (below 0), at most 1; share of a braided river; it is never narrower than this
    struct Cut {F rise,off,bar,size;};      // metres from its water up to its bed or bank, metres outside the channel, how far its bar reaches there, how coarse its gravel is
    Cut at(F across,F along)const{      // metres left of the middle; how many widths up the river
        const F side=sel(across<0.f,F(-1.f),F(1.f)),lean=bend*side,outer=hi(lean,0.f),inner=hi(0.f-lean,0.f),turn=sq(bend),deep=depth*(.6f+.8f*turn)*(1.f-.3f*braid);
        const F a=sine(.83f*along+1.7f*side),b=sine(2.1f*along+2.6f*a+side),c=sine(4.7f*along+2.3f*b-2.f*side),wide=half*(1.15f-.25f*turn)*(1.f+1.8f*braid);
        const F edge=hi(wide*(1.f+.1f*outer-.5f*inner)*(1.f+.07f*a+.08f*b+.035f*c),thin),far=absF(across)/edge,off=absF(across)-edge,y=far*side;
        F bed=deep*(sq(far)-1.f)*(1.f+.6f*lean*lo(far,1.f));
        if(any((braid>0.f)&(off<0.f))){
            const F e=sine(.55f*along),g=sine(.9f*along+1.3f+1.6f*e);
            const F heap=sine(3.6f*y+1.3f*e+.8f*g)*sine(1.05f*along+2.f*g+1.9f*y)+.6f*sine(7.3f*y-1.7f*g+1.f+e)*sine(1.9f*along+2.2f*e-2.5f*y);
            bed=bed+braid*deep*(1.f-sq(sq(far)))*(1.35f*heap+.7f);
        }
        const F bar=.9f*wide*inner,wall=.7f+1.6f*outer,gentle=lo(wall,(.09f+.45f*depth)/hi(bar,.01f));
        const F rise=sel(off<0.f,bed,wall*off-(wall-gentle)*lo(off,bar));      // the current leaves the coarse stones low and lays the fine ones on top
        return {rise,off,bar,1.2f*sine(2.3f*along+2.f*b+5.f*y)-2.5f*sat(rise)};
    }
};
// The small tile of a square's rivers that each ray is in: its pieces, and the place counted from its middle, metres.
struct Tile {F count,u,v;I first;};
inline Tile tile(const Here& here,const Here::Part& at,F& open){      // open: rays that no finer square has taken
    const Square& q=active.list[at.square];const Row* r=q.of[river_lines];Tile out{F(0.f),F(0.f),F(0.f),ivec(0)};if(!r)return out;
    const Eye::Local& a=here.eye->local[at.square];const auto over=hi(absF(at.du+a.u),absF(at.dv+a.v))<float((1.-2.*OWN)*q.half);const F mine=mask(open,over);open=sel(over,F(0.f),open);if(!any((mine>0.f)&(here.footprint<r->offset)))return out;
    const int z=shift(q,*r),n=int(r->n);
    const F x=at.du*a.inv[z]+a.part[0][z]+.5f,y=at.dv*a.inv[z]+a.part[1][z]+.5f,i=floorF(x),j=floorF(y);
    const I word=load(q.data(*r,0),addi(muli(toI(hi(0.f,lo(float(n-1),j+a.whole[1][z]))),n),toI(hi(0.f,lo(float(n-1),i+a.whole[0][z])))),4);
    return {mask(toF(_mm512_and_si512(word,ivec(31))),mine>0.f),(x-i-.5f)*r->scale,(y-j-.5f)*r->scale,shr(word,5)};
}
inline bool beside(const Here& here){F open(1.f);for(int k=0;k<here.count;k++)if(any(tile(here,here.part[k],open).count>0.f))return true;return false;}
// ground: metres over the eye's own. It comes in without rivers and goes out with their beds and banks.
template<bool grad> inline Reach rivers(const Here& here,F& ground,V& slope){
    Reach out;const Eye& eye=*here.eye;const float low=float(eye.own);F open(1.f),cut(1.e9f),off(1.e9f),broad(0.f);V lean(0.f),pull(0.f);F dig(0.f),hold(1.f);
    for(int k=0;k<here.count;k++){
        const Here::Part& at=here.part[k];const Tile mine=tile(here,at,open);if(!any(mine.count>0.f))continue;
        const Square& q=active.list[at.square];const Row* r=q.of[river_lines];const Eye::Local& a=eye.local[at.square];const F count=mine.count,u=mine.u,v=mine.v;const float reach=.375f*r->scale;
        const float* piece=reinterpret_cast<const float*>(q.file+r->at+r->start[1]);
        for(int m=0;m<31&&any(count>float(m));m++){
            const I one=muli(addi(mine.first,ivec(m)),PIECE);const auto get=[&](int w){return F(_mm512_i32gather_ps(one,piece+w,4));};
            const F there=mask(F(1.f),(count>float(m))&(here.footprint<hi(get(9),get(10))*6.f));if(!any(there>0.f))continue;
            const F ax=get(0),ay=get(1),bx=get(2)-ax,by=get(3)-ay,cx=get(4)-ax,cy=get(5)-ay,px=u-ax,py=v-ay,ex=cx-2.f*bx,ey=cy-2.f*by;      // the curve is 2 t b + t t e from its start
            // No river is wider than this (Channel::at), and nothing of it is felt further than `reach` from its edge.
            const F room=reach+hi(.5f*here.footprint,1.5f*hi(.05f,hi(get(9),get(10)))*(1.f+1.8f*hi(get(19),get(20)))),gap=hi(hi(lo(0.f,lo(bx,cx))-px,px-hi(0.f,hi(bx,cx))),hi(lo(0.f,lo(by,cy))-py,py-hi(0.f,hi(by,cy))));
            const Mask close=(there>0.f)&(gap<room);if(!any(close))continue;
            F t=sat((px*cx+py*cy)/hi(1.e-3f,cx*cx+cy*cy)),dx,dy,gx,gy;
            for(int step=0;;step++){
                dx=t*(2.f*bx+t*ex)-px;dy=t*(2.f*by+t*ey)-py;gx=2.f*(bx+t*ex);gy=2.f*(by+t*ey);if(step==3)break;
                const F g=gx*gx+gy*gy;t=sat(t-(dx*gx+dy*gy)/hi(g*.4f+1.e-3f,g+2.f*(dx*ex+dy*ey)));
            }
            // Where a piece ends the next one begins: past its ends it has no say.
            const F half=hi(.05f,get(9)+t*(get(10)-get(9))),far=sqrtF(dx*dx+dy*dy+1.e-8f),length=sqrtF(gx*gx+gy*gy+1.e-6f),past=(dx*gx+dy*gy)/length,slack=.01f+.01f*half;
            const Mask ours=close&(far<room)&((t>0.f)|(past<slack))&((t<1.f)|(past>0.f-slack));if(!any(ours))continue;
            const auto along=[&](int w){const F p=get(w),q=get(w+1);return p+t*(2.f*(q-p)+t*(p-2.f*q+get(w+2)));};const auto rate=[&](int w){const F p=get(w),q=get(w+1);return 2.f*((q-p)+t*(p-2.f*q+get(w+2)));};
            const F level=along(6),up0=get(21),climb=get(22)-up0,up=up0+t*climb,across=sel(gy*dx>gx*dy,far,0.f-far),braid=get(19)+t*(get(20)-get(19)),deep=get(11)+t*(get(12)-get(11));
            const F bend=along(16)+.55f*(1.f-braid)*sine(.5235988f*up+1.5707963f);const Channel channel{half,deep,hi(-1.f,lo(1.f,bend)),braid,.5f*here.footprint};      // no narrower than a ray
            const auto rise=[&](const Channel::Cut& c){const F part=sat(c.off*(1.f/reach));return c.rise*(1.f/hi(1.e-4f,1.f-part*part));};      // nothing of a river reaches further than its tiles know of it
            const auto c=channel.at(across,up);const F part=sat(c.off*(1.f/reach)),bank=rise(c);const F mine=level-low+bank;
            // Where two rivers meet, the bed is that of the wider one, and the other ends at its edge. On land between rivers the nearest bank counts, and the lowest cut.
            const Mask near=ours&(part<1.f),in=near&(c.off<0.f),first=in&((off>-1.e-30f)|(half>broad)),dry=near&(c.off>-1.e-30f)&(off>-1.e-30f),closer=first|(dry&(c.off<off)),lower=first|(dry&(mine<cut));broad=sel(first,half,broad);
            if(!any(closer|lower))continue;
            hold=sel(closer,1.f/hi(1.e-4f,1.f-part*part),hold);off=sel(closer,c.off,off);out.away=sel(closer,sel(c.off<0.f,hi(c.off,8.f*c.rise),c.off),out.away);out.level=sel(closer,level,out.level);out.depth=sel(closer,deep,out.depth);
            out.bank.gravel=sel(closer,sel(c.off<0.f,F(1.f),sat((c.bar-c.off)/(.3f*c.bar+.01f))*sat(c.bar/here.footprint)),out.bank.gravel);out.bank.size=sel(closer,c.size,out.bank.size);
            const F fade=1.f-sq(part);dig=sel(closer,along(13)*sq(fade),dig);      // the ground comes down to the bank, less and less away from it
            const F fall=rate(6)/length;out.fall=sel(closer,0.f-fall,out.fall);
            if constexpr(grad){
                const F gone=gx/length,gonf=gy/length;out.along=sel(closer,V(a.e)*gone+V(a.f)*gonf,out.along);
                const F step=.03f*half+.3f*here.footprint,left=(rise(channel.at(across+step,up))-bank)/step,ahead=fall+(rise(channel.at(across,up+.5f*step/half))-bank)*climb*2.f*half/(step*length);
                const F du=ahead*gone-left*gonf,dv=ahead*gonf+left*gone;
                const F side2=mask(4.f*part*fade/(reach*far),c.off>0.f)*along(13),run=rate(13)*sq(fade)/(length*length);
                pull=sel(closer,V(a.e)*(gx*run+dx*side2)+V(a.f)*(gy*run+dy*side2),pull);
                const V way=V(a.e)*du+V(a.f)*dv;lean=V(sel(lower,way.x,lean.x),sel(lower,way.y,lean.y),sel(lower,way.z,lean.z));
            }
            cut=sel(lower,mine,cut);
        }
    }
    const auto near=off<1.e8f;if(!any(near))return out;
    ground=ground-dig;if constexpr(grad)slope=slope-pull;
    // The water stands in its bed even where the cells round it are lower: a bank as high as the water, then down again.
    const F lip=sel(near,out.level-low+.08f*lo(1.f,hi(0.f,off))-1.5f*hi(0.f,off-1.f)*hold,F(-1.e9f));const Mask held=lip>ground,dug=(cut<hi(ground,lip))|(off<0.f);
    const F fresh=mask(sat((ground-cut)*8.f),dug);
    if constexpr(grad){const auto put=[&](F s,F l){return sel(dug,l,sel(held,F(0.f),s));};slope=V(put(slope.x,lean.x),put(slope.y,lean.y),put(slope.z,lean.z));}
    ground=sel(dug,cut,sel(held,lip,ground));
    // Floods keep the bars and the cut bank bare. Higher up a slope is old and grown over.
    const F over=ground-(out.level-low),flood=smooth(2.f,1.f,over/(.6f+out.depth));
    out.bank.gravel=out.bank.gravel*flood;out.bank.bare=hi(out.bank.gravel,fresh*flood);out.bank.damp=mask(smooth(.12f,.01f,over),near);return out;
}
}
