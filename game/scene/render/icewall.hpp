#pragma once
// Steep ice of a cold world's land: old snow layers, clear blue bands, dust years, long joints and scars, one rule for every wall. Included from glacial.hpp within peri::geo.
// Only colour and fine relief (the surface normal); the land keeps its height.
// All patterns hang on the planet (double origin in the frame), each size fades where a pixel is wider than it.
namespace icewall {
using M=decltype(F(0)<F(1));
struct Look {V n,tone;F steep=0,frost=0;};      // frost: how white bubbles and rime make this spot
struct Net {int32_t salt;float x,y,z,inv;
    Net(const double* o,double S,int k){double q[3];for(int i=0;i<3;++i)q[i]=std::floor(o[i]/S);x=float(o[0]/S-q[0]);y=float(o[1]/S-q[1]);z=float(o[2]/S-q[2]);inv=float(1/S);
        salt=int32_t(uint32_t(int64_t(q[0]))*uint32_t(pitchX)+uint32_t(int64_t(q[1]))*uint32_t(pitchY)+uint32_t(int64_t(q[2]))*uint32_t(pitchZ)+uint32_t(k)*0x3c6ef35fu);}};
inline F wave(const Net& g,V p){       // smooth noise in space, -1..1
    const F x=p.x*g.inv+g.x,y=p.y*g.inv+g.y,z=p.z*g.inv+g.z,i=floorF(x),j=floorF(y),k=floorF(z),a=x-i,b=y-j,c=z-k,u=a*a*(3-2*a),v=b*b*(3-2*b),w=c*c*(3-2*c);
    const I r=addi(addi(muli(toI(i),pitchX),muli(toI(j),pitchY)),addi(muli(toI(k),pitchZ),ivec(g.salt)));const auto at=[&](int X,int Y,int Z){return corner(addi(r,ivec(int32_t((X?uint32_t(pitchX):0u)+(Y?uint32_t(pitchY):0u)+(Z?uint32_t(pitchZ):0u)))));};
    return mix(mix(mix(at(0,0,0),at(1,0,0),u),mix(at(0,1,0),at(1,1,0),u),v),mix(mix(at(0,0,1),at(1,0,1),u),mix(at(0,1,1),at(1,1,1),u),v),w);
}
// Broken blocks: distance to the nearest face between two blocks, in shares of their size; flat faces, sharp corners. id: this block's number.
struct Block {F edge,id,other;};
inline Block block(const Net& g,V p){const F x=p.x*g.inv+g.x,y=p.y*g.inv+g.y,z=p.z*g.inv+g.z,i=floorF(x),j=floorF(y),k=floorF(z),a=x-i,b=y-j,c=z-k;
    const I r=addi(addi(muli(toI(i),pitchX),muli(toI(j),pitchY)),addi(muli(toI(k),pitchZ),ivec(g.salt)));F d1=99,d2=99,ax=0,ay=0,az=0,bx=0,by=0,bz=0,ia=0,ib=0;
    for(int Z=-1;Z<=1;++Z)for(int Y=-1;Y<=1;++Y)for(int X=-1;X<=1;++X){const I s=addi(r,ivec(int32_t(uint32_t(X)*uint32_t(pitchX)+uint32_t(Y)*uint32_t(pitchY)+uint32_t(Z)*uint32_t(pitchZ))));
        const F u=float(X)+.5f+.42f*corner(s)-a,v=float(Y)+.5f+.42f*corner(addi(s,ivec(0x71a65439)))-b,w=float(Z)+.5f+.42f*corner(addi(s,ivec(0x33c1a9b7)))-c,q=u*u+v*v+w*w,id=corner(addi(s,ivec(0x1af73c17)));const M first=q<d1,next=q<d2;
        d2=sel(first,d1,sel(next,q,d2));bx=sel(first,ax,sel(next,u,bx));by=sel(first,ay,sel(next,v,by));bz=sel(first,az,sel(next,w,bz));ib=sel(first,ia,sel(next,id,ib));d1=sel(first,q,d1);ax=sel(first,u,ax);ay=sel(first,v,ay);az=sel(first,w,az);ia=sel(first,id,ia);}
    return {.5f*(d2-d1)/sqrtF(hi(1.e-4f,sq(bx-ax)+sq(by-ay)+sq(bz-az))),ia,ib};}
// One stack of layers of mean thickness S: number of this layer (0..1), and metres to its nearer face.
// Snowy and lean centuries follow each other: over six layers the spacing swings between a third and three times the mean. Some layers thin out to nothing along the wall.
inline F ease_(F t){return t*t*(3-2*t);}
struct Bed {F id,next,face;};
inline Bed bed(F high,F S,int salt,const Net& lens,V p){
    const auto roll=[&](F j,uint32_t k){return corner(addi(muli(toI(j),pitchY),ivec(int32_t(uint32_t(salt)*0x5924241fu+k))));};
    const F g=high/(S*6.f),gi=floorF(g),gt=g-gi,n0=roll(gi,0x2f6e2b1u),n1=roll(gi+1.f,0x2f6e2b1u),q=high/S+1.4f*mix(n0,n1,ease_(gt)),pace=1+1.4f*(n1-n0)*gt*(1-gt),i=floorF(q),t=q-i;
    const auto id=[&](F j){return .5f+.5f*roll(j,0u);};
    const auto gone=[&](F j){const F c=roll(j,0x61c8864u)*S*40.f;return smooth(.12f,.56f,wave(lens,p+V(c,c*-.68f,c*.83f)));};
    const F a=gone(i+1.f),b=gone(i),own=id(i),above=id(i+1.f);F up=.5f+.32f*(own-.5f);up=mix(mix(up,F(1),a*(1-b)),F(0),b*(1-a));
    const F low=mix(own,id(i-1.f),smooth(.85f,1.f,b*(1-a))),high_=mix(above,id(i+2.f),smooth(.85f,1.f,a*(1-b)));const M over=t>up;
    return {sel(over,high_,low),sel(over,low,high_),(t-up)*S/pace};}
template<class Fr> inline Look at(const Fr& f,V dp,V up,V ng,F h,F px){
    Look q{ng,V(1.f),F(0),F(0)};const F lean=1-dot(up,ng),steep=smooth(.05f,.46f,lean);if(!any(steep>.002f))return q;
    const double* o=f.iceSpot;const double h0=o[3],tall[3]={o[0]-.48*h0*f.up.x,o[1]-.48*h0*f.up.y,o[2]-.48*h0*f.up.z};
    // Ray::at returns radius * (hitUp - eyeUp). Restore the height
    // of this contact so that the wall does not follow the ground
    // beneath the camera. Use the same offset for the compressed grid.
    const V rise=V(f.up)*(h-float(h0))+dp*(h/f.r);
    dp=dp+rise;
    const V s=dp-rise*.48f;
    const Net bend(o,1900,1),fold(o,260,2),kink(o,31,3);const F tilt=62.f*wave(bend,dp)+27.f*wave(fold,dp)+mask(2.6f*wave(kink,dp),px<14.f);F high=h+tilt,lean1=0,lean2=0,slipped=0;
    V tone(1.f);F white=.95f;
    const auto stack=[&](float S,int salt,float deep){const F seen=smooth(.55f*S,.13f*S,px);if(!any(seen>0.f))return;const Net along(o,double(S)*14,salt+60),lens(o,double(S)*17,salt+100),patch(o,double(S)*1.9,salt+120);const F bent=high+.42f*S*wave(along,dp+V(float(S)*3.f)),strong=smooth(-.10f,.62f,wave(along,dp));const Bed b=bed(bent,F(S),salt,lens,dp);const F spot=wave(patch,dp),worn=smooth(-.30f,.45f,spot);const F jump=absF(b.id-b.next),blur=smooth(-1.f,1.f,b.face/hi(px*1.2f,.05f*S)),mine=mix(b.next,b.id,sel(b.face>0.f,blur,1-blur));
        const F clear=smooth(.66f,.86f,mine),dusty=smooth(.194f,.104f,mine),milky=smooth(.35f,.60f,mine)*(1-clear);      // hard refrozen summers, dust years, bubbly winters
        const V t=mix(mix(mix(V(1.03f,1.00f,.97f),V(1.24f,1.16f,1.08f),milky),V(.56f,.762f,.882f),clear),V(.522f,.496f,.46f),dusty*.92f);tone=tone*mix(V(1.f),t,seen*deep*(.38f+.62f*strong));
        white=white+seen*deep*strong*(.10f*milky-.536f*clear);
        // Clear ice is harder and stands out, dust melts back; under every ledge a dark slot.
        tone=tone*(1-.42f*seen*deep*strong*(.25f+.75f*worn)*smooth(.25f,.8f,jump)*smooth(.09f*S,0.f,absF(b.face+.05f*S)));
        if(S>1.f){const F deep_=std::min(.07f*S,.55f)*(.25f+1.35f*smooth(-.1f,.7f,spot)),wide=hi(px,deep_),lies=seen*lo(1.f,deep_/wide)*smooth(1.f,.35f,absF(b.face-.6f*wide)/wide)*smooth(.15f,.6f,jump)*smooth(-.25f,.35f,wave(along,dp+V(float(S)*7.f)))*smooth(-.05f,.40f,spot);tone=tone*(1+.30f*lies);white=white+.5f*lies;}
        if(S>1.f&&S<7.f){const F shown=smooth(.45f*S,.10f*S,px),w=hi(.10f*S,px);lean1=lean1+shown*(b.id-b.next)*sel(b.face>0.f,F(1),F(-1))*.55f*ease_(sat(1-absF(b.face)/w));}};
    // Joints between tall blocks: straight, sharp-cornered, open or healed by turns; dark blue inside, a pale fresh lip. Each block is a little clearer or whiter than the next and leans its own way.
    const auto joint=[&](double S,int salt,float wide,float share,float step,float slip){const F seen=smooth(float(.45*S),float(.09*S),px);if(!any(seen>0.f))return;const Net a(tall,S,salt),b(o,S*1.7,salt+40),c(o,S*.21,salt+80),e_(o,S*.053,salt+90);const F jag=wave(c,dp),bite=mask(wave(e_,dp),px<float(.03*S));const V q_=s+V(float(.10*S),float(-.07*S),float(.05*S))*wave(b,dp)+V(float(.058*S),float(.043*S),float(-.050*S))*jag+V(float(.019*S),float(-.017*S),float(.015*S))*bite;const Block k=block(a,q_);
        // A notch can close the aperture down to its base width. A signed
        // aperture would turn the slot coverage negative and brighten distant ice.
        const F open=smooth(.10f,.60f,wave(b,dp+V(float(.8*S)))+.45f*jag+share),w=wide*(.05f+.82f*open*open*hi(0.f,.55f+.9f*bite)),in=sat(1.4f*(1-k.edge/w))*open*lo(1.f,w*float(S)/hi(px*1.5f,1.e-4f)),lip=smooth(3.f,1.f,k.edge/w)*(1-in)*open;
        const F own=k.id*mix(smooth(.02f,.34f,k.edge),F(1),smooth(.35f,.8f,open));tone=tone*mix(V(1.f),V(.40f,.55f,.66f),in*seen*.95f)*(1+(.10f*lip+step*own)*seen);white=white-.35f*in*seen+.12f*lip*seen+step*own*seen;lean1=lean1+seen*.268f*own;lean2=lean2+seen*.32f*own*sel(frac(absF(k.id)*97.f)>.5f,F(1),F(-1));if(slip>0)slipped=slipped+seen*slip*k.id*smooth(.12f,.55f,wave(b,dp+V(float(.8*S)))+share);};      // slip: metres one block has sunk against the next, so layers break off at the joint; none where it is healed
    joint(190,21,.0139f,-.14f,.156f,5.f);joint(52,22,.0127f,-.30f,.12f,.9f);joint(11,23,.011f,-.20f,.035f,0.f);joint(2.1,24,.022f,-.1f,.03f,0.f);high=high+slipped;
    stack(148.f,11,.75f);stack(33.f,12,.9f);stack(14.f,16,.64f);stack(6.8f,13,.8f);stack(1.35f,14,.7f);stack(.24f,15,.6f);
    // Where slabs broke away: smooth bluer scars between rough weathered faces.
    const Net slab(tall,120,31),slab2(tall,23,32);const F scar=smooth(.18f,.30f,wave(slab,s)+mask(.35f*wave(slab2,s),px<12.f));tone=tone*mix(V(1.f),V(.90f,.96f,.985f),scar*smooth(60.f,20.f,px));
    q.steep=steep;q.frost=steep*lo(.985f,hi(.404f,white-.13f*scar+.16f*wave(fold,dp)));q.tone=mix(V(1.f),tone,steep);
    // Relief: the slope of what is carved, taken over a pixel or a hand, whichever is wider. Ledges run along the height, so their slope is taken up the wall.
    const F e=hi(px,.02f);const V climb=norm(up-ng*dot(up,ng)),side=cross(ng,climb);F du=lean1,dv=lean2;
    const auto rough=[&](double S,int salt,float tall_){const F seen=smooth(float(.45*S),float(.10*S),px);if(!any(seen>0.f))return;const Net a(o,S,salt);const F step=hi(e,float(.06*S)),z=wave(a,dp);du=du+seen*tall_*(wave(a,dp+climb*step)-z)*float(S)/step;dv=dv+seen*tall_*(wave(a,dp+side*step)-z)*float(S)/step;};
    rough(70,41,.16f);rough(14,42,.14f);rough(2.6,43,.11f);rough(.45,44,.08f);
    const F lim=1.1f;du=lo(lim,hi(-lim,du));dv=lo(lim,hi(-lim,dv));const V n=norm(ng-(climb*du+side*dv)*steep);q.n=n;return q;
}
}
