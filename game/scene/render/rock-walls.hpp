#pragma once
#include <climits>
#include <cstring>
#include "erosion.hpp"
#include "earth9.hpp"
#include "rock-steps.hpp"
// Steep rock, on every world, from mountain faces to a hand's breadth. One rule for ray, foot and shadow, a function of the place alone: no box, no list, no view.
// Input is the land without fine shapes: its height and its slope. The rule moves that surface back and forth, as far as the rock there breaks:
//   1 beds: a hard one stands upright, a soft one lies back under its own rubble. Beds come in bundles of 4.8 and 19 (planets/refine/rock.hpp), and each ends sideways somewhere;
//   2 two sets of cracks stand upright and cut each bed into blocks about as wide as the bed is thick. Each column of blocks has broken off at its own height, and a crack ends with the bundle it lies in.
// The clefts between buttresses, some 10 to 400 m apart, belong to the cliffs themselves: rock-steps.hpp and ranges.hpp.
// What a ray is too wide to see is given back as roughness, and the mean height stays, so that far and near are one wall.
namespace peri::walls {
struct Rock {      // what stands here
    F hard=.6f;      // 0 clay .. 1 quartzite
    F thick=2.f;     // log2 of the thickness of one bed, metres
    F bedded=1.f;    // 1 in layers .. 0 massive, as granite: cracks and sheets, hardly any ledges
    F loose=0.f;     // share of the ground between walls that lies under broken stone: dry or cold land, where no soil and no plants hold it
    F turn=0.f;      // direction of the first cracks, in steps of 22.5 degrees
    V dip=V(0.f);    // slope of the beds, a level vector, metres for a metre
    F start=0.f;     // metres: where the count of the beds begins
    double base=0;   // metres: the same at the eye's foot, for beds that count from the middle of the planet
};
// The slope that decides, and how high the wall is: what moves it sideways must not lift it over its own edge nor sink it under its foot.
struct Lean {
    V full=V(0.f);                  // slope of the land with all that is solved or cut into it
    F scree=0.f;                    // share of ground that lies under what fell from a wall
    F up=0.f,down=0.f;              // metres to the edge above and to the foot below; of wide mountainsides as much as their rock may move
    V stepped=V(0.f);      // the part of slope that is a cliff of rock-steps.hpp or ranges.hpp: its edge has bays and clefts of its own
    void land(V hills,V gullies,V up_);
    // One more thing leans the ground, with its own edge and foot. The edge that counts is that of the steeper part.
    void also(V by,F above,F below){const F old=dot(full,full),w=sqrtF((old+1.e-6f)/(old+dot(by,by)+1.e-6f));full=full+by;up=up*w+above;down=down*w+below;}
    void steps(const rocksteps::Cliff& c){stepped=full*c.steeper;also(stepped,c.above,c.below);scree=c.rubble;}
    template<class L> void range(const L& a){stepped=stepped+V(a.slope);also(V(a.slope),a.half,a.half);}      // ranges.hpp
    // keep: share of the old slope that is left; slope: what the river made of it; delta: metres that it moved the ground; over: metres over its water
    void river(F keep,V slope,F delta,F over){full=full*keep;stepped=stepped*keep;scree=scree*keep;up=up*keep;down=down*keep;also(slope,hi(F(0.f),F(0.f)-delta),hi(F(0.f),over)*(1.f-keep));}
};
struct Face {
    F height=0.f;V slope=V(0.f);F rough=0.f;      // metres; metres for a metre; mean square of the slopes too fine to draw
    F wall=0.f;      // how far this is bare rock, 0..1
    F bed=0.f;       // what the bed is at the surface: -1 soft and dark .. 1 hard and pale
    F rubble=0.f;    // share of broken stone lying on its ledges
    F talus=0.f;     // share of the blocks under a wall
    F pit=0.f;       // how deep it lies in cracks and gullies: 0 open .. 1 dark
};
constexpr float BARE0=.68f,BARE1=1.05f;      // tangent of the slope from which rock comes through the soil, and from which it is bare: 34 and 46 degrees
constexpr float STEP[5]={19.3f,4.76f,1.f,.27f,.08f},LEDGE[5]={.80f,.85f,1.f,.75f,.60f};      // height of a step in beds; how sharply it stands
constexpr double RADIUS=1.e7;      // of Pelagos, metres
constexpr float WIDE=1.7f;      // width of a block for the height of its step
inline F part(I h,int from){return toF(_mm512_and_si512(shr(h,from),ivec(255)))*(1.f/255.f);}
inline F edge(F x,F& rate){constexpr float SOFT=.05f;const F t=sat(x*(1.f/SOFT)+.5f);rate=6.f*t*(1.f-t)*(1.f/SOFT);return t*t*(3.f-2.f*t);}
// How much higher or lower the column here broke off, in steps, and how that changes along u and v. The second cracks end at the first ones, as in real rock.
inline F column(F u,F v,I iu0,I iv0,I salt,F& du,F& dv,F& gap){
    const auto closed=[](F by){return hi(F(0.f),.12f-absF(by));};      // a crack is open where its two sides have parted
    const F iu=floorF(u),iv=floorF(v);const I a=addi(toI(iu),iu0),b=addi(toI(iv),iv0);F ru;
    const F x=u-iu-.2f-.6f*part(hash(addi(muli(a,0x1f123bb5),salt)),0);const F s=edge(x,ru);F side[2],rate[2],near(9.f);
    for(int k=0;k<2;k++){
        const I c=addi(a,ivec(k-1));F r;const F y=v-iv-.2f-.6f*part(hash(addi(addi(muli(c,0x5a3b9c71),muli(b,0x2c1b3c6d)),addi(salt,ivec(77)))),0);const F t=edge(y,r);
        const auto kind=[&](int j){const F q=part(hash(addi(addi(muli(c,0x1f123bb5),muli(addi(b,ivec(j-1)),0x3d4d51cb)),addi(salt,ivec(191)))),0)-.5f;return q*(4.f*q*q);};      // most never moved, so that their cracks do not show, a few broke off deep
        const F low=kind(0),high=kind(1);side[k]=mix(low,high,t);rate[k]=(high-low)*r;near=lo(near,absF(y)+4.f*mask(F(1.f),k?s<.5f:s>.5f)+closed(high-low));
    }
    constexpr float FAR=1.5f;du=(side[1]-side[0])*ru*FAR;dv=mix(rate[0],rate[1],s)*FAR;gap=lo(near,absF(x)+closed(side[1]-side[0]));return mix(side[0],side[1],s)*FAR;
}
// A place far from where its axis begins, counted in cells of this size: the whole cells and the rest. Mostly all lanes have one size.
inline void counted(double at,F size,F& rest,I& whole){
    alignas(64) float s[16],r[16];alignas(64) int w[16];_mm512_store_ps(s,size.v);const auto once=[&](int l){const double u=at/s[l],x=std::floor(u);r[l]=float(u-x);w[l]=int(int64_t(x)&0xffffff);};
    once(0);if(_mm512_cmpeq_ps_mask(size.v,_mm512_set1_ps(s[0]))==0xffff){rest=F(r[0]);whole=ivec(w[0]);return;}
    for(int l=1;l<16;l++)once(l);rest=F(_mm512_load_ps(r));whole=_mm512_load_si512(w);
}
// How far rock stands bare, and how far rubble lies, on land of this slope.
inline F bared(F S){return smooth(BARE0,BARE1,S);}
inline F aprons(F S){return smooth(.42f,.56f,S)*smooth(.92f,.70f,S);}
inline F tangent(V land,V up){const V g=land-up*dot(up,land);return sqrtF(dot(g,g)+1.e-8f);}
// xyz: the eye's foot from the middle of the planet, metres; p: from there to the point; up: the vertical; h: metres over the sea without this rule; lean: slope that decides, the same for ray, light and foot; sloped: slope of h, for light only
// lumps, lumpSlope: the part of h that round bumps of 30 m and less make; rock has none. share: 0..1, how far the rule may act here
template<bool grad> inline Face stand(const double* xyz,V p,V up,F h,const Lean& lean,V sloped,F lumps,V lumpSlope,F footprint,const Rock& rock,F share){
    Face out;const V g=lean.full-up*dot(up,lean.full);const F S=sqrtF(dot(g,g)+1.e-8f);
    const F bare=bared(S)*share,apron=hi(aprons(S),lean.scree*smooth(.30f,.45f,S)*smooth(.95f,.75f,S))*share,any_=hi(bare,apron);if(!any(any_>0.f))return out;
    const F steep=lo(S,F(2.2f));V slope=g;F height=h-bare*lumps;out.height=0.f-bare*lumps;if constexpr(grad){slope=sloped-up*dot(up,sloped)-lumpSlope*bare;out.slope=lumpSlope*(0.f-bare);}
    // The place on the level ground under the point: the same from the foot of a wall to its edge, so that all that is cut into a wall stands upright.
    const Vec foot{float(xyz[0]/RADIUS),float(xyz[1]/RADIUS),float(xyz[2]/RADIUS)};const F away=dot(p,V(foot)),lift=away+(dot(p,p)-away*away)*(.5f/float(RADIUS));const V q=p-up*lift;
    // What moves the wall back or forth, times its slope, lifts or sinks the ground: never over the edge nor under the foot, and nothing is cut right at the edge, or it would be a comb.
    F above=lean.up,below=lean.down;const F tall=lean.up+lean.down;      // a low wall has shallow clefts and thin steps
    const auto within=[&](F m,F spare,F& rate){const F high=above+below,room=(sel(m>0.f,above,lo(below,.35f*above+.04f*high))+spare)*lo(F(1.f),(high+spare)*(1.f/90.f)+.12f)+.01f,part_=room*(1.f/(room+absF(m)));rate=part_*part_;return m*part_;};
    const auto moved=[&](F by){height=height+by;out.height=out.height+by;above=hi(F(0.f),above-by);below=hi(F(0.f),below+by);};
    const F whole_=lo(tangent(lean.full-lean.stepped,up),F(2.2f));
    const F talus=hi(lean.scree*smooth(.30f,.45f,S)*smooth(.95f,.75f,S),rock.loose*aprons(S))*share;out.wall=bare;out.talus=talus;if(!any((bare>0.f)|(talus>0.f)))return out;
    // Beds and blocks. Level coordinates that stand still on the planet: two of its three axes, those that lie flattest here. No seam anywhere.
    const F at[3]={absF(up.x),absF(up.y),absF(up.z)},pos[3]={q.x,q.y,q.z};F weight[3];F all(0.f);for(int c=0;c<3;c++){weight[c]=smooth(.47f,.62f,at[c]);all=all+weight[c];}
    for(int c=0;c<3;c++)weight[c]=weight[c]*(1.f/all);
    const F sector=floorF(rock.turn),next=smooth(.46f,.54f,rock.turn-sector);const I first=toI(sector);
    const F whole=floorF(rock.thick),thicker=rock.thick-whole;      // beds are 1, 2, 4... metres thick, and one kind fades into the next
    const V level=rock.dip-up*dot(up,rock.dip);
    struct {int n;F w[12],a[12],b[12];} along;      // the same level coordinates in 16 blocks: beds end sideways by them
    // Blocks of d metres: how far each one stands out, its slope, and the way to the next crack.
    const auto blocks=[&](F d,I salt,bool split,F& jut,F& gap,V& turned){jut=F(0.f);gap=F(1.f);turned=V(0.f);along.n=0;
    for(int c=0;c<3;c++){
        if(!any(weight[c]>0.f))continue;const int a=(c+1)%3,b=(c+2)%3;
        for(int s=0;s<4;s++){
            const auto is=[&](int more){return _mm512_cmpeq_epi32_mask(_mm512_and_si512(addi(first,ivec(more)),ivec(3)),ivec(s));};
            const F w=(mask(1.f-next,is(0))+mask(next,is(1)))*weight[c];if(!any(w>0.f))continue;
            constexpr double C[4]={1,.92387953251128674,.70710678118654752,.38268343236508977};const double cs=C[s],sn=s?C[4-s]:0,U=xyz[a]*cs+xyz[b]*sn,W=xyz[b]*cs-xyz[a]*sn;
            F fu,fv;I iu,iv;counted(U,d,fu,iu);counted(W,d,fv,iv);
            const F r=1.f/d,cu=(pos[a]*float(cs)+pos[b]*float(sn))*r+fu,cv=(pos[b]*float(cs)-pos[a]*float(sn))*r+fv;
            along.w[along.n]=w;along.a[along.n]=(cu+toF(_mm512_and_si512(iu,ivec(15))))*(1.f/16.f);along.b[along.n++]=(cv+toF(_mm512_and_si512(iv,ivec(15))))*(1.f/16.f);
            if(!split)continue;
            F du,dv,near;const F q=column(cu,cv,iu,iv,addi(salt,ivec(s*977+c*3001)),du,dv,near);jut=jut+w*q;gap=lo(gap,near+4.f*mask(F(1.f),w<.5f));
            if constexpr(grad){F e3[3]={F(0.f),F(0.f),F(0.f)};e3[a]=(du*float(cs)-dv*float(sn))*(w*r);e3[b]=(du*float(sn)+dv*float(cs))*(w*r);turned=turned+V(e3[0],e3[1],e3[2]);}
        }
    }
    };
    if(!any(bare>0.f))return out;
    I within_[2]{ivec(0),ivec(0)};      // the bed of the next larger size: cracks end at its top and its foot
    const F upright=hi(F(1.f),sqrtF(S*(1.f/1.5f)));      // the steeper the wall, the less a ledge stands out of it
    F open=bare,ledges(1.f),cracks(1.f);      // how much stands at all; how many ledges and how many cracks the thicker bed round it lets through
    for(int k=0;k<5;k++)for(int twice=0;twice<2;twice++){
        const F mine=twice?smooth(.45f,.55f,thicker):1.f-smooth(.45f,.55f,thicker);if(!any(open*mine>0.f))continue;
        const F e=whole+float(twice);const F bedT=_mm512_scalef_ps(F(1.f).v,e.v),t=bedT*STEP[k],inv=1.f/t,d=t*WIDE,seen=smooth(.40f,.13f,footprint*inv*upright);
        const F layered=rock.bedded+(1.f-rock.bedded)*.62f,fit=smooth(1.f,3.f,tall*inv),amount=open*mine*fit*LEDGE[k]*(.62f+.38f*rock.hard)*(k<2?F(1.f):smooth(k<3?.85f:1.f,k<3?1.5f:1.6f,S));      // thin ledges stay only where nothing covers them
        if constexpr(grad)out.rough=out.rough+amount*(1.f-seen)*sq(steep)*.22f;
        const F share_=amount*seen,shelf=share_*layered*ledges;if(!any(share_>0.f))continue;
        const int salt=int((0x3c6ef372u+unsigned(k)*0x1f83d9abu)&0x3fffffffu);const F split=smooth(1.5f,2.4f,S);      // where the wall is steep enough for cracks to stand open and slabs to fall
        const F apart=(k<2?.02f:.05f)*split+(k<2?.30f:.70f)*sq(1.f-rock.bedded);      // layered rock: a bed runs on at one height from block to block, only its front is broken off; massive rock: columns stand apart
        F jut,gap;V turned;blocks(d,addi(within_[twice],ivec(salt)),any(share_*(split+mask(F(1.f),apart>.02f))>0.f),jut,gap,turned);
        F deeper(0.f);I turns=ivec(0);if(rock.base!=0)counted(rock.base,t,deeper,turns);
        const F broken=(k==0?0.f:k==1?.16f:.32f)*t*share_*cracks*(1.f-.35f*rock.bedded)*split;      // whole slabs are gone between the cracks: so far back, times the slope. The beds are cut from what is left, so that their tops stay level
        const F out_=sel(jut>0.f,F(.3f),F(1.f));F rate;const F torn=within(jut*out_*broken*whole_,t,rate);if constexpr(grad){const V more=turned*(out_*broken*whole_*rate);slope=slope+more;out.slope=out.slope+more;}moved(torn);
        const F z=(height-rock.start-dot(rock.dip,q))*inv-deeper+jut*apart,iz=floorF(z),in=z-iz;const I here=addi(toI(iz),muli(turns,-1));
        const auto top=[&](int j,I& q){q=hash(addi(muli(addi(here,ivec(j)),0x6b43a9b5),ivec(salt+313)));return F(float(j))+.12f+.76f*part(q,0);};
        I hb,ha,hc;const F middle=top(0,ha),below=top(-1,hb),over=top(1,hc);const auto upper=in>middle;const F low=sel(upper,middle,below),span=sel(upper,over,middle)-low;const I bed=_mm512_mask_blend_epi32(upper,hb,ha);
        within_[twice]=bed;const F x=(in-low)*(1.f/span),strong=part(bed,8);
        // No bed runs round the whole mountain: gullies end it after some 6 to 12 times its thickness, a strong one later. Few stand out far.
        F runs(0.f);{const F p1=part(bed,24),p2=part(bed,0);const auto wave=[](F x){return absF(2.f*(x-floorF(x))-1.f)*2.f-1.f;};for(int c=0;c<along.n;c++)runs=runs+along.w[c]*(wave(2.f*along.a[c]+along.b[c]+p1)+wave(3.f*along.b[c]-along.a[c]+p2));runs=smooth(-.45f,.90f,runs+1.3f*strong-.65f);}
        if(k<2)runs=.15f+.85f*runs;
        const F own_=part(bed,16),stands=(k<2?.15f+.85f*own_:.1f+.9f*sq(own_))*runs;
        // Of a bed's slope the lower part is wall and the rest wears back to a ledge with rubble. A wall takes `narrow` of the way and `rise` of the height.
        constexpr float ROUND=.07f;const F rise=.50f+.38f*strong,narrow=.34f-.20f*rock.hard,steeper=rise*(1.f/narrow),flatter=(1.f-rise)/(1.f-narrow),bend=(x-narrow)*(1.f/ROUND);
        const F strength=shelf*stands,move=((steeper*lo(x,narrow)+flatter*hi(x-narrow,0.f)-(steeper-flatter)*(ROUND*.25f)*sq(sat(1.f-absF(bend)))-x)*span*strength-.365f*(.69f-narrow)*shelf*(k<2?.41f:.20f))*t;
        const F held=within(move,t,rate);
        const F crack=share_*cracks*sat(1.f-gap*(1.f/(.030f+.35f*footprint*inv)))*(.030f/(.030f+.35f*footprint*inv))*split;const F notch=strength*smooth(.13f,.02f,x)*smooth(1.0f,1.7f,S);      // under the lip of every bed the softer rock lies back in its shade
        out.pit=1.f-(1.f-out.pit)*(1.f-.65f*crack)*(1.f-.60f*notch);
        const F on=sat((x-narrow)*12.f+.5f);out.rubble=1.f-(1.f-out.rubble)*(1.f-on*strength*.55f);
        out.bed=out.bed+(2.f*strong-1.f)*shelf*runs*(k<2?.6f:k<3?.4f:.25f);
        if constexpr(grad){const F w=sat(bend*.5f+.5f);const V more=(slope-level+turned*(t*apart))*((mix(steeper,flatter,w*w*(3.f-2.f*w))-1.f)*strength);const V all_=more*rate;slope=slope+all_;out.slope=out.slope+all_;}
        moved(held);
        open=mix(open,open*(.45f+.55f*sat((narrow+.05f-x)*14.f)),strength);      // smaller blocks stand in the walls, ledges are smoother
        if(k<3){const F solid=smooth(.45f,.75f,strong)*share_*(k<2?1.f:.7f);ledges=ledges*(1.f-.55f*solid);cracks=cracks*(1.f+(k<2?.35f:.15f)*(solid*2.f-share_));}      // a thick strong bed is one cliff split by long cracks, a weak one a flight of thin ledges
    }
    return out;
}
constexpr float EVEN=48.f;      // metres: the slope of the old erosion decides in the mean over this width
constexpr float NEAR_HOUSES=400.f,FADE=900.f;      // metres round the last house where walls stay as they were, and until they are free
constexpr float WIDEST=63.f;      // metres: a ray wider than this sees no shape of a wall, only its roughness
// The slope that decides: the hills down to 800 m, the gullies cut into them (erosion.hpp, some 20 m deep), not the walls themselves. Gullies count where the hills are steep.
inline void Lean::land(V hills,V gullies,V up_){const F cut=smooth(.12f,.25f,tangent(hills,up_));full=hills+gullies*cut;up=down=20.f*cut+30.f*smooth(.5f,1.f,tangent(hills,up_));}
// Only land that is steep to begin with is asked how steep the old erosion left it. A river makes a wall where it cut more than some metres and the rule may act.
inline F steeper(F S){return smooth(.28f,.42f,S);}
inline F sunk(F delta,F share){return smooth(3.f,8.f,0.f-delta)*share;}
// Not in places with streets, not in and beside running water (cover: how far a river shaped this ground, which in a canyon is the whole wall; beside: metres to its water), not at the edge of a lake or the sea.
// The walls cut by ice have joints of their own (ranges.hpp), so they are not free.
inline F allowed(F free,F cover,F beside,F over){return free*(1.f-sat(cover)*smooth(9.f,3.f,beside))*smooth(1.f,9.f,over);}
inline F free(const erosion::Origin& o,V p,F iced){return o.free(p,NEAR_HOUSES,FADE)*(1.f-iced);}
// Nothing loose rests on a wall: 1 where stones lie on the ground, 0 on bare rock. Without it the small humps that a wall has not would be smoothed away from it, and stand in it as streaks.
inline F rests(const Lean& lean,V up,F free){return 1.f-bared(tangent(lean.full,up))*free;}
// The rock of Pelagos where no map of it is loaded: its seven provinces (earth9.hpp), beds that dip a little to one side, cracks that turn over some 40 km.
inline constexpr double DIP[3]={.052,-.067,.045};
struct Kind {F hard,thick,bedded,loose,turn;};      // as in Rock
inline Kind kind(V at){
    //                                          granite chalk sandstone basalt clay slate loess
    constexpr float HARD[earth9::PROVINCES]={.95f,.40f,.62f,.85f,.12f,.55f,.08f},THICK[earth9::PROVINCES]={3.2f,.7f,2.f,2.8f,1.1f,-.6f,1.6f};
    earth9::Spot<F> s;F sea;rocksteps::climate().at(at*(1.f/sqrtF(dot(at,at))),s.dry,sea);s.metres=F(900.f);s.relief=F(.6f);s.celsius=sea-5.f;
    F w[earth9::PROVINCES];earth9::provinces(at.x,at.y,at.z,s,w);
    Kind r{F(0.f),F(0.f),F(0.f),.75f*smooth(.45f,.80f,s.dry),F(0.f)};for(int k=0;k<earth9::PROVINCES;k++){r.hard=r.hard+w[k]*HARD[k];r.thick=r.thick+w[k]*THICK[k];r.bedded=r.bedded+w[k]*earth9::ROCK[k].bedded;}
    const auto wide=[&](float turns,float salt){return earth9::detail::noise(at.x*turns,at.y*turns,at.z*turns,salt);};
    r.thick=r.thick+wide(900.f,61.f)*.9f;r.turn=4.f+4.f*wide(240.f,62.f);return r;
}
// The kind changes over kilometres. So it is worked out at the corners of cubes of 512 m, and lies in a straight line between them.
inline Rock pelagos(const double* xyz,V up){
    constexpr float CUBES=float(RADIUS/512.);struct Cube {int x=INT_MIN,y=0,z=0;float at[5][8];};static thread_local Cube cubes[64];
    const F g[3]={up.x*CUBES,up.y*CUBES,up.z*CUBES};F low[3],part_[3];I cell[3];for(int a=0;a<3;a++){low[a]=floorF(g[a]);part_[a]=g[a]-low[a];cell[a]=toI(low[a]);}
    alignas(64) int c[3][16];for(int a=0;a<3;a++)_mm512_store_si512(c[a],cell[a]);
    F out[5];for(auto& v:out)v=F(0.f);
    for(unsigned left=0xffffu;left;){
        const int l=__builtin_ctz(left),x=c[0][l],y=c[1][l],z=c[2][l];const __mmask16 here=_mm512_cmpeq_epi32_mask(cell[0],ivec(x))&_mm512_cmpeq_epi32_mask(cell[1],ivec(y))&_mm512_cmpeq_epi32_mask(cell[2],ivec(z));left&=~unsigned(here);
        Cube& q=cubes[((unsigned(x)*73u)^(unsigned(y)*19u)^(unsigned(z)*7u))&63u];
        if(q.x!=x||q.y!=y||q.z!=z){
            alignas(64) float p[3][16],v[16];for(int i=0;i<16;i++){p[0][i]=float(x+(i&1))/CUBES;p[1][i]=float(y+(i>>1&1))/CUBES;p[2][i]=float(z+(i>>2&1))/CUBES;}
            const Kind k=kind(V(F(_mm512_load_ps(p[0])),F(_mm512_load_ps(p[1])),F(_mm512_load_ps(p[2]))));const F* of[5]={&k.hard,&k.thick,&k.bedded,&k.loose,&k.turn};
            for(int j=0;j<5;j++){_mm512_store_ps(v,of[j]->v);std::memcpy(q.at[j],v,sizeof q.at[j]);}q.x=x;q.y=y;q.z=z;
        }
        for(int j=0;j<5;j++){
            const float* v=q.at[j];const auto row=[&](int i){return F(v[i])+part_[0]*(v[i+1]-v[i]);};
            const F near=mix(row(0),row(2),part_[1]),far=mix(row(4),row(6),part_[1]);out[j].v=_mm512_mask_mov_ps(out[j].v,here,mix(near,far,part_[2]).v);
        }
    }
    Rock r;r.hard=out[0];r.thick=out[1];r.bedded=out[2];r.loose=out[3];r.turn=out[4];
    r.dip=V(Vec{float(DIP[0]),float(DIP[1]),float(DIP[2])});r.base=DIP[0]*xyz[0]+DIP[1]*xyz[1]+DIP[2]*xyz[2];return r;
}
template<bool grad> inline Face natural(const double* xyz,V p,V up,F h,const Lean& lean,V whole,F lumps,V lumpSlope,F footprint,F share){
    const F S=tangent(lean.full,up);if(!any(share*hi(hi(bared(S),aprons(S)),lean.scree*smooth(.30f,.45f,S))>0.f))return {};
    Face out=stand<grad>(xyz,p,up,h,lean,whole,lumps,lumpSlope,footprint,pelagos(xyz,up),share);const F near=smooth(WIDEST,WIDEST*.7f,footprint);out.height=out.height*near;out.slope=out.slope*near;return out;
}
}
