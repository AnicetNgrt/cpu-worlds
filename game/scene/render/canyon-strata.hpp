#pragma once
// Included after landcover.hpp inside peri::geo; canyon-beds.hpp comes in at the top of terrain.hpp. Which bed of a solved canyon country is at the surface, averaged over the pixel.
// A record of the PERI_RANGES file whose word 27 is 1 is canyon country. No such record: never called, 0 px.
namespace canyonstrata {
struct Table {alignas(64) float sum[2049],layer[1025];bool any=false;
    Table(){using namespace ::peri::canyonbeds;double c=0;int b=0;double top=TABLE[0].thick;for(int i=0;i<=1024;i++){double at=i*2.;while(at>=top&&b<COUNT-1)top+=TABLE[++b].thick;sum[i]=float(c);layer[i]=float(b);c+=2.*TABLE[b].hard;}
        for(size_t k=0;k<ranges::active.list.size();k++)any=any||ranges::active.list[k].kind==1;}};
inline const Table table;
inline float Origin0(F a){alignas(64) float t[ranges::Origin::F_LANES];ranges::Origin::put(t,a);return t[0];}
inline bool on(){return table.any;}
// integral of the strength from 0 to s
inline F whole(F s){F q=s*(1.f/float(::peri::canyonbeds::PERIOD)),n=floorF(q),x=(q-n)*1024.f,i=lo(F(1023.f),floorF(x));I k=toI(i);F a=ranges::Origin::table(table.sum,k),b=ranges::Origin::table(table.sum+1,k);return n*table.sum[1024]+a+(b-a)*(x-i);}
// How far the canyon country's own ground reaches: a wide, ragged fade before the end of the solved square, no line and no square from above.
inline F edge(const Frame& f,V p,F u,F v,float half,F footprint){
    F r=sqrtF(u*u+v*v)*(1.f/half)+.11f*landcover9::field(f,p,11000.,58,footprint)+.05f*landcover9::field(f,p,2900.,59,footprint);
    return ease(sat((.97f-r)*(1.f/.24f)))*ease(sat((half-hi(absF(u),absF(v)))*(1.f/(.05f*half))));
}
// Axes of the bedding at this place: those of the solved country, the same for all of it, so there is no seam.
inline bool bed(const Frame& f,landcover9::Bed& o){
    for(const auto& q:ranges::active.list){
        if(q.kind!=1||q.body!=f.id)continue;
        const auto& x=f.crust.xyz;const double up=x[0]*q.c[0]+x[1]*q.c[1]+x[2]*q.c[2];if(up<=0)continue;
        o.quick=1.9f;o.crust.xyz[0]=x[0]*q.e[0]+x[1]*q.e[1]+x[2]*q.e[2];o.crust.xyz[1]=x[0]*q.f[0]+x[1]*q.f[1]+x[2]*q.f[2];o.crust.xyz[2]=up*double(o.quick);
        auto v=[](const auto& a){return V(Vec{float(a[0]),float(a[1]),float(a[2])});};o.a=v(q.e);o.b=v(q.f);o.u=v(q.c);return true;
    }
    return false;
}
inline F share(const Frame& f,V p,F footprint){
    F best(0.f);
    for(const auto& q:ranges::active.list){
        if(q.kind!=1||q.body!=f.id)continue;
        const auto& x=f.crust.xyz;if(x[0]*q.c[0]+x[1]*q.c[1]+x[2]*q.c[2]<=0)continue;
        const F u=float(x[0]*q.e[0]+x[1]*q.e[1]+x[2]*q.e[2])+dot(V(Vec{float(q.e[0]),float(q.e[1]),float(q.e[2])}),p),v=float(x[0]*q.f[0]+x[1]*q.f[1]+x[2]*q.f[2])+dot(V(Vec{float(q.f[0]),float(q.f[1]),float(q.f[2])}),p);
        best=hi(best,edge(f,p,u,v,float(q.half),footprint));
    }
    return best;
}
// Height of the point the ray hit, on the scale of h; h itself where the two are far apart (a ray that did not start at this frame's eye).
inline F struck(const Frame& f,F h,V d,F t){const F m=t*1.e6f,rise=dot(d,V(f.up)),z=F(f.altitude)+m*rise+m*m*(1.f-rise*rise)*(.5f/f.eye);return sel(absF(z-h)<450.f,z,h);}
// Differential retreat splits the folded wall into short runs of adjacent
// faces. Their two strikes are the ones used by the smaller joints in terrain.hpp.
// Return a tangent slope and a signed change of linear mineral reflectance.
struct Breaks {V slope=V(0);F pigment=0.f,rind=0.f;};
inline Breaks breaks(const Frame& f,const Intersection& hit,V d,V normal,F h,F pixel,F wide,F open){
    Breaks out;
    const V up=hit.up,g=hit.field.bedGradient-up*dot(up,hit.field.bedGradient);
    const F grade=len(g),wall=open*smooth(.53f,1.05f,grade);
    landcover9::Bed axes;
    if(!any(wall>0.f)||!bed(f,axes))return out;
    const F u=float(axes.crust.xyz[0])+dot(axes.a,hit.dp),v=float(axes.crust.xyz[1])+dot(axes.b,hit.dp);
    using namespace ::peri::canyonbeds;
    F bend=DU*u+DV*v;
    for(int k=0;k<3;k++)bend=bend+HIGH[k]*bow(frac(u*FU[k]+v*FV[k]));
    const F z=struck(f,h,d,hit.t)-7790.f-bend;
    const F reach=hi(F(4.f),wide);
    const F hard=sat((whole(z+.5f*reach)-whole(z-.5f*reach))/reach);
    // A friable rind scatters even where the individual chips have vanished.
    out.rind=wall*(.90f-.31f*hard);
    if(!any((wall>0.f)&(wide<.215f*(53.f*1.23f))))return out;
    const V across=cross(up,g)*(1.f/hi(.1f,grade));
    const V a=axes.a*.88f+axes.b*.47f,b=axes.b*.93f-axes.a*.36f;
    const F first=smooth(-.38f,.38f,sq(dot(a,across))-sq(dot(b,across)));
    const F inv=1.f/hi(.163f,-dot(normal,d));
    auto set=[&](V axis,F along,F weight,float span,float rake,int salt){
        if(!any((wall>0.f)&(weight>0.f)&(wide<.215f*span)))return;
        const F station=(along+rake*z)*(1.f/span),i=floorF(station);
        const I column=muli(toI(i),0x5bb3e5);
        // Fractures wander and die within a bed. Use the same retention
        // sampler and bounded weathering law as ranges::scarp.
        const F shift=2.f*ranges::scarp::strength(column,salt)-1.f;
        const F y=z*(1.76f/span)+shift,j=floorF(y),t=y-j;
        const I index=addi(column,muli(toI(j),0x3371bd));
        const F low=ranges::scarp::strength(index,salt+1299709);
        const F high=ranges::scarp::strength(addi(index,ivec(0x3371bd)),salt+1299709);
        const F hold=mix(low,high,ease(t)),q=.12f+2.6f*sq(1.f-hold);
        // A softer tier sets back one side of the break. Include the
        // change of rake in both the tangent and its projected width.
        const F retreat=sel(shift<0.f,F(.126f),F(-.126f));
        const F x=station-i-.5f-.072f*shift-retreat*(hold-.5f);
        const F lean=rake-retreat*(1.76f*6.f)*t*(1.f-t)*(high-low);
        const V plane=axis+up*lean;
        const V side=plane-normal*dot(plane,normal);
        const F pitch=hi(wide,pixel*sqrtF(dot(side,side)+sq(dot(side,d)*inv)));
        const F band=pitch*(1.f/span),seen=smooth(.215f,.091f,band)*weight;
        // The largest shoulder reaches .3609 of the spacing, including
        // the filter. Skip a whole packet only beyond that support.
        if(!any((seen>0.f)&(absF(x)<.362f)))return;
        const F dose=q/(1.f+q),active=seen*smooth(.12f,.58f,dose);
        // Integrate a parabolic filter over the two flanks and the core.
        // The derivative vanishes at both ends of each transition.
        // Ease the width into a .336 cap so adjacent cells never overlap.
        const F width=lo(F(.366f),.058f+2.32f*band);
        const F spread=width-sq(hi(0.f,width-.306f))*(1.f/.12f);
        const F scale=1.f/spread;
        // Let the shoulders broaden slightly as the core is filtered.
        // Their combined area still equals the area of the recess.
        const F radius=.165f+.014f*shift+.05f*(spread-.058f);
        auto cover=[&](F p){return ease(sat(.5f+p*scale));};
        const F left=cover(x+radius),right=cover(x-radius);
        const F core=cover(x+.5f*radius)-cover(x-.5f*radius);
        out.pigment=out.pigment+active*(left-right-2.f*core);
        out.slope=out.slope+side*(active*(2.f*cover(x)-left-right));
    };
    const F east=.88f*u+.47f*v,north=.93f*v-.36f*u;
    auto family=[&](float span,float rake,int salt,float weight){
        set(a,east,first*weight,span,rake,salt);
        set(b,north,(1.f-first)*weight,span*1.23f,-rake,salt+173);
    };
    family(53.f,.11f,170923,1.f);
    family(16.7f,-.19f,547081,.92f);
    family(5.3f,.23f,384569,.78f);
    const F strong=wall*(.67f+.33f*hard);
    out.slope=out.slope*(.55f*strong/sqrtF(1.f+dot(out.slope,out.slope)));
    out.pigment=.39f*strong*lo(F(1.2f),hi(F(-1.2f),out.pigment));
    return out;
}
// The beds are not planes: they swell and sag along a wall. p does not know the height, so a whole wall bends together.
inline F sway(const Frame& f,V p,F wide){return 8.f*landcover9::field(f,p,430.,140,wide)+4.5f*landcover9::field(f,p,150.,141,wide)+1.8f*landcover9::field(f,p,47.,142,wide);}
inline landcover::Strata at(const Frame& f,const Surface& s,V n,F h,V p,V solid,F footprint){
    landcover::Strata o;
    for(size_t r=0;r<ranges::active.list.size();r++){
        const auto& q=ranges::active.list[r];
        if(q.kind!=1||q.body!=f.id)continue;
        const auto& x=f.crust.xyz;if(x[0]*q.c[0]+x[1]*q.c[1]+x[2]*q.c[2]<=0)continue;
        const F u=float(x[0]*q.e[0]+x[1]*q.e[1]+x[2]*q.e[2])+dot(V(Vec{float(q.e[0]),float(q.e[1]),float(q.e[2])}),p),v=float(x[0]*q.f[0]+x[1]*q.f[1]+x[2]*q.f[2])+dot(V(Vec{float(q.f[0]),float(q.f[1]),float(q.f[2])}),p);
        const float half=float(q.half);F w=edge(f,p,u,v,half,footprint);
        if(!any(w>0.f))continue;
        using namespace ::peri::canyonbeds;
        F bend=DU*u+DV*v;for(int k=0;k<3;k++)bend=bend+HIGH[k]*bow(frac(u*FU[k]+v*FV[k]));
        V g=s.bedGradient-n*dot(n,s.bedGradient);F S=sqrtF(dot(g,g)+.5f*s.slopeVariance);
        F z=h-7790.f-bend,extent=hi(F(2.f),footprint*S);
        F hard=(whole(z+.5f*extent)-whole(z-.5f*extent))/extent,t=z*(1.f/float(PERIOD)),part=(t-floorF(t))*1024.f;
        F cliff=smooth(.75f,1.35f,S),bench=smooth(.38f,.16f,S);
        // Water is only at the river: a strip of green some 40 m wide with bars of gravel and sand in it, dry land beyond.
        F near=s.riverCover*smooth(40.f,12.f,s.margin);
        o.trees=smooth(.86f,.60f,S)*hi(near,.05f);o.moist=near;
        o.bar=s.riverCover*smooth(24.f,5.f,s.margin)*smooth(-.05f,.45f,landcover9::field(f,p,31.,63,footprint)+.6f*landcover9::field(f,p,11.,64,footprint)+.12f);
        // Thin beds inside every layer, so that it reads down to the foot of the wall.
        const F high=footprint*lo(S+.05f,F(1.f)),wall=smooth(.55f,1.10f,S);
        F bent=z+sway(f,p,footprint)+.12f*landcover9::field(f,p,38.,65,footprint);
        auto bedOf=[&](F at){F q=at*(1.f/float(PERIOD));return ranges::Origin::table(table.layer,toI(lo(F(1023.f),floorF((q-floorF(q))*1024.f))));};
        // A contact is ragged, and for some metres the two rocks lie in turns.
        const F torn=bent+1.1f*landcover9::field(f,solid,13.,143,footprint)+.55f*landcover9::field(f,solid,4.1,144,footprint)+.28f*landcover9::field(f,solid,1.2,145,footprint);
        const F laced=torn+2.4f*landcover9::beds(torn,3.6f,146,high)*landcover9::field(f,solid,31.,147,footprint);
        o.tone=(.17f*landcover9::beds(bent,31.f,66,extent)+.15f*landcover9::beds(bent,9.f,67,extent)+.11f*landcover9::beds(bent,2.6f,68,extent))*smooth(.30f,.85f,S);
        o.weight=w;o.layer=bedOf(laced);
        if(any(wall>.01f)){
            // Beds within the thick layers: paler and harder ones, darker and softer ones, some tens of metres to a few.
            const F sort=.75f*landcover9::beds(torn,27.f,148,high)+.55f*landcover9::beds(torn,8.3f,149,high),full=.35f*wall+.65f*smooth(.95f,1.40f,S),pale=full*smooth(.10f,.80f,sort),dark=full*smooth(.10f,.80f,F(0.f)-sort);
            o.hue=V(1.f+.13f*pale-.17f*dark,1.f+.20f*pale-.23f*dark,1.f+.27f*pale-.25f*dark);
            // Water comes over a ledge at a few places and spreads below it: narrow at the lip, wider and fainter downwards, ended by its own length. Every ledge has its own places.
            const F q=torn*(1.f/17.f),i=floorF(q);
            auto lip=[&](F k){F x=k*.7549f;return k+.15f+.70f*(x-floorF(x));};
            const F mine=sel(q<lip(i),i,i+1.f),down=(lip(mine)-q)*17.f;
            const V spot=p+V(mine*11.3f,mine*(-7.7f),mine*5.9f);
            const F group=smooth(.05f,.55f,landcover9::field(f,spot,16.,150,footprint)),run=.45f*landcover9::field(f,spot,5.3,155,footprint)+.40f*landcover9::field(f,spot,2.1,151,footprint)+.20f*landcover9::field(f,spot,.67,152,footprint)+.10f*landcover9::field(f,spot,.21,153,footprint);
            const F reach=down*(F(1.f)/(3.f+13.f*group)),from=.46f-.44f*sat(reach);
            const F stain=wall*group*ease(sat((run-from+.20f)*(1.f/.80f)))*smooth(0.f,1.6f,down)*sq(1.f-sat(reach));
            o.hue=o.hue*V(1.f-.24f*stain,1.f-.29f*stain,1.f-.32f*stain);
            // The bed above a contact washes down over the one below, in tongues of unequal length.
            const F far=hi(F(0.f),3.f+13.f*landcover9::field(f,p,9.,154,footprint)+6.f*run);
            // Thickest at the contact, a mere film at the end of the tongue: three steps of its length, each faint.
            const F here_=bedOf(torn);o.over=bedOf(torn+far);const auto film=[&](float part_){return mask(F(1.f),absF(bedOf(torn+far*part_)-here_)>.5f);};
            o.wash=wall*(.05f+.07f*sat(.5f+run))*(film(1.f)+film(.62f)+film(.3f))*mask(F(1.f),absF(o.over-here_)>.5f);
        }o.hard=hard;o.place=0;
        o.cliff=sat(cliff+.5f*hard*smooth(.4f,.9f,S));o.bench=bench;// Rubble lies in tongues below the gullies of the wall, between them the slope shows its own soft rock.
        F tongue=sat(.62f+1.05f*landcover9::field(f,p,240.,61,footprint)+.55f*landcover9::field(f,p,67.,62,footprint));
        o.scree=(1.f-o.cliff)*(1.f-bench)*(1.f-.6f*hard)*tongue;
    }
    return o;
}
// PERI_BLOCKS=1: fallen blocks at the foot of the walls, from fist size to house size. 0..1 for a direction: how surely rock from a wall above comes to lie here. A function of the place alone.
inline int blockLevel(){static const int q=[]{const char* t="1";return table.any&&t&&(*t=='1'||*t=='2')?*t-'0':0;}();return q;}
inline bool blocks(){return blockLevel()>0;}      // 1: stones up to about 1 m, walked through like today's; 2: also blocks up to 15 m, only when the server has them as bodies
inline float foot(const double* dir,double R){
    float best=0;
    for(size_t r=0;r<ranges::active.list.size();r++){
        const auto& q=ranges::active.list[r];if((q.kind!=1&&!(q.kind==2&&q.beds>0.f))||q.body!=0)continue;
        const double x=dir[0]*R,y=dir[1]*R,z=dir[2]*R;if(x*q.c[0]+y*q.c[1]+z*q.c[2]<=0)continue;
        const double u=x*q.e[0]+y*q.e[1]+z*q.e[2],v=x*q.f[0]+y*q.f[1]+z*q.f[2];if(std::max(std::abs(u),std::abs(v))>.92*q.half)continue;
        const double h=ranges::height(q,x,y,z,false);double fall=0;
        for(int k=0;k<8;k++){static const double C[8]={1,.7071,0,-.7071,-1,-.7071,0,.7071},S[8]={0,.7071,1,.7071,0,-.7071,-1,-.7071};
            auto at=[&](double L){return ranges::height(q,x+L*(C[k]*q.e[0]+S[k]*q.f[0]),y+L*(C[k]*q.e[1]+S[k]*q.f[1]),z+L*(C[k]*q.e[2]+S[k]*q.f[2]),false)-h;};
            const double near=at(22);if(near>30){fall=0;break;}      // on the wall itself nothing stays
            fall=std::max(fall,std::max(at(70)/70,.92*at(150)/150));}
        float t=std::clamp(float((fall-.62)/.55),0.f,1.f);best=std::max(best,t*t*(3-2*t));
    }
    return best;
}
// Which bed a loose block fell from: the next strong bed above it, at most 330 m up; else the bed it lies on. With the regional shift of the colours in one number: bed+16*(red+16*grey).
inline int source(const Frame& f,const double* dir,double R,double elevation){
    using namespace ::peri::canyonbeds;
    for(const auto& q:ranges::active.list){
        if(q.kind!=1||q.body!=0)continue;
        const double x=dir[0]*R,y=dir[1]*R,z=dir[2]*R;if(x*q.c[0]+y*q.c[1]+z*q.c[2]<=0)continue;
        const double u=x*q.e[0]+y*q.e[1]+z*q.e[2],v=x*q.f[0]+y*q.f[1]+z*q.f[2];if(std::max(std::abs(u),std::abs(v))>.92*q.half)continue;
        double t=elevation-7790-fold(u,v);t-=std::floor(t/PERIOD)*PERIOD;
        int b=0;double top=TABLE[0].thick;while(t>=top&&b<COUNT-1)top+=TABLE[++b].thick;
        int from=b;double up=0,at=t;for(int k=0;k<COUNT;k++){const int j=(b+k)%COUNT;if(TABLE[j].hard>.7f&&up<330){from=j;break;}up+=k?TABLE[j].thick:top-at;}
        const float red=Origin0(landcover9::field(f,V(0.f),210000.,31,F(0.f))),grey=Origin0(landcover9::field(f,V(0.f),170000.,32,F(0.f)));
        auto q4=[](float a){return std::clamp(int((a*.5f+.5f)*15.f+.5f),0,15);};
        return from+16*(q4(red)+16*q4(grey));
    }
    return -1;
}
// Colour of that block, the same function that colours the wall.
inline V colour(int code){const int bed=code&15;return landcover9::layerColour(F(float(bed)),F(::peri::canyonbeds::TABLE[bed].hard),F(((code>>4)&15)/7.5f-1.f),F(((code>>8)&15)/7.5f-1.f));}
// How surely a tree may root here, 0..1, beside the planet's own rule. That rule reads the slope of the old land only, so trees stood on solved walls: the slope of the solved land counts here, for every kind of solved land.
// In canyon country water decides too: many trees within some 40 m of the river, few in hollows, hardly any on open slopes.
struct Ground {float weight=0,slope=0,hollow=0;};
inline Ground ground(const double* dir){
    struct Last {double dir[3]{};Ground g;};static thread_local Last seen[128];uint64_t bits[3];std::memcpy(bits,dir,sizeof bits);
    Last& last=seen[((bits[0]*0x9e3779b97f4a7c15ull)^(bits[1]*0xc2b2ae3d27d4eb4full)^(bits[2]*0x165667b19e3779f9ull))>>57];
    if(dir[0]==last.dir[0]&&dir[1]==last.dir[1]&&dir[2]==last.dir[2])return last.g;
    Ground g;constexpr double R=1.e7;
    for(const auto& q:ranges::active.list){
        if(q.body!=0)continue;
        const double x=dir[0]*R,y=dir[1]*R,z=dir[2]*R;if(x*q.c[0]+y*q.c[1]+z*q.c[2]<=0)continue;
        const double u=x*q.e[0]+y*q.e[1]+z*q.e[2],v=x*q.f[0]+y*q.f[1]+z*q.f[2],way=std::max(std::abs(u),std::abs(v));if(way>=q.half)continue;
        auto at=[&](double a,double b){return ranges::height(q,x+a*q.e[0]+b*q.f[0],y+a*q.e[1]+b*q.f[1],z+a*q.e[2]+b*q.f[2]);};
        const double du=(at(6,0)-at(-6,0))/12,dv=(at(0,6)-at(0,-6))/12;g.slope=std::max(g.slope,float(std::sqrt(du*du+dv*dv)));
        if(q.kind!=1)continue;
        const float w=std::clamp(float((.94*q.half-way)/(.16*q.half)),0.f,1.f);if(w*w*(3-2*w)<=g.weight)continue;
        g.weight=w*w*(3-2*w);g.hollow=float((at(45,0)+at(-45,0)+at(0,45)+at(0,-45))*.25-at(0,0));
    }
    last={{dir[0],dir[1],dir[2]},g};
    return g;
}
inline float ramp(float t){t=std::clamp(t,0.f,1.f);return t*t*(3-2*t);}
inline float trees(const Frame& f,const double* dir){
    if(!ranges::enabled())return 1.f;
    const Ground g=ground(dir);const float hold=ramp((.86f-g.slope)/.30f);
    const float group=table.any&&f.riverMargin<60.f?Origin0(landcover9::field(f,V(0.f),95.,131,F(0.f))):1.f;
    const float water=f.riverCover*ramp((40.f-f.riverMargin)/28.f)*(table.any?ramp((group+.12f)/.34f)*ramp((f.riverMargin-3.f)/5.f):1.f),few=.035f+.30f*ramp((g.hollow-.6f)/4.f);
    return hold*(1.f-g.weight+g.weight*std::max(water,few));
}
// Kind of a tree in canyon country: 0 the planet's own choice, 7 drooping (willow-like, at the water), 1 narrow broadleaf (poplar-like, up to 40 m from it), 6 flat dry crown beyond.
inline int kind(const Frame& f,const double* dir,uint32_t seed){
    if(!table.any)return 0;
    const Ground g=ground(dir);if(g.weight<.5f)return 0;
    uint32_t k=seed^0x6b2f19c5u;k^=k>>16;k*=0x7feb352du;k^=k>>15;k*=0x846ca68bu;k^=k>>16;const float draw=float(k>>8)*(1.f/16777216.f);
    if(!(f.riverCover>0.f)||f.riverMargin>40.f)return 6;
    return draw<.88f-.76f*ramp((f.riverMargin-8.f)/12.f)?7:1;
}
inline float herbs(const Frame& f,const double* dir){
    if(!table.any)return 1.f;
    const Ground g=ground(dir);if(g.weight<=0.f)return 1.f;
    const float water=f.riverCover*ramp((34.f-f.riverMargin)/24.f),dry=(.20f+.38f*ramp((g.hollow-.4f)/3.f))*ramp((1.25f-g.slope)/.45f);
    return 1.f-g.weight+g.weight*std::max(water,dry);
}
}
// put-layers.py
