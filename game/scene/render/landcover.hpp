#pragma once
// Included after bankcoat.hpp inside peri::geo. PERI_GROUND_UNITS=1.
// The regional maps say HOW MUCH rock, soil, herb and snow a stretch of
// land carries. This says WHERE it lies: rock where the slope sheds its
// soil, scree below it, herb on sheltered and moist ground, snow by
// height, side and steepness. Every pattern is fixed to the planet; what
// a pixel cannot resolve returns to the share of the map, so the same
// land has the same colour near and far.
namespace landcover {
// How far each kind of rock is ready for the new soil. A kind that is not wears today's ground, unchanged to the last bit.
inline constexpr float READY[earth::PROVINCES]={0.f,0.f,0.f,1.f,1.f,0.f,0.f};
inline thread_local F kindShare;
inline thread_local F volcanic;      // share of ground that is a volcano in the sea; set for every packet before the first question
inline thread_local bool kindHere=false;
inline F kindWeight(){return kindShare;}
inline bool on(){return kindHere;}
inline void use(F share,F rock=F(0.f)){volcanic=rock;kindShare=share;kindHere=any(share>0.f);}
inline bool wanted(){static const bool v=[]{const char* q="1";return q&&*q=='1';}();return v;}
inline F step(F t,F at,F width){return ease(sat((t-at)/(2.f*width)+.5f));}
inline F grade(F t,float a,float b){return smooth(a,b,t);}
// Every size of noise has its own orientation in space, so that no two share cell planes and none lies along the axes of the planet.
struct Turn {double m[3][3];};
inline const Turn& turn(int salt){
    static const auto all=[]{struct {Turn t[16];} a;
        for(int k=0;k<16;k++){                                          // unit quaternions spread evenly, exact arithmetic of doubles only
            double q[4]={.31+.13*k,.77-.29*((k*5)%7),-.53+.37*((k*3)%5),.41-.17*((k*7)%6)},l=std::sqrt(q[0]*q[0]+q[1]*q[1]+q[2]*q[2]+q[3]*q[3]);
            for(double& v:q)v/=l;const double w=q[0],x=q[1],y=q[2],z=q[3];
            a.t[k]={{{1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w)},{2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w)},{2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)}}};
        }return a;}();
    return all.t[salt&15];
}
inline F round5(F t){return t*t*t*(t*(t*6.f-15.f)+10.f);}
// Smooth noise in -1..1 about metres long, fixed to the planet.
inline F field(const Frame& f,V p,double metres,int salt,F footprint){
    F seen=smooth(float(metres)*.5f,float(metres)*.12f,footprint);
    if(!any(seen>0.f))return F(0.f);
    F part[3],cell[3];int base[3];const Turn& r=turn(salt);F at[3];double from[3];const float inv=float(1./metres);
    for(int k=0;k<3;k++){at[k]=p.x*float(r.m[k][0])+p.y*float(r.m[k][1])+p.z*float(r.m[k][2]);from[k]=f.crust.xyz[0]*r.m[k][0]+f.crust.xyz[1]*r.m[k][1]+f.crust.xyz[2]*r.m[k][2];}
    for(int k=0;k<3;k++){
        const double o=from[k]/metres,whole=std::floor(o);base[k]=int(int64_t(whole)&0xfffffff);
        F x=at[k]*inv+F(float(o-whole));cell[k]=floorF(x);part[k]=x-cell[k];
    }
    const F u=round5(part[0]),v=round5(part[1]),w=round5(part[2]);
    I ix=addi(toI(cell[0]),ivec(base[0])),iy=addi(toI(cell[1]),ivec(base[1])),iz=addi(toI(cell[2]),ivec(base[2]));
    auto corner=[&](int a,int b,int c){
        I h=addi(addi(muli(addi(ix,ivec(a)),0x1f123bb5),muli(addi(iy,ivec(b)),0x5a3b9c71)),addi(muli(addi(iz,ivec(c)),0x2c8f1d49),ivec(int(unsigned(salt)*0x3d4d51cbu))));
        h=muli(addi(h,shr(h,15)),0x5bd1e995);h=muli(addi(h,shr(h,13)),0x2545f491);
        return toF(shr(h,12))*(2.f/1048575.f)-1.f;
    };
    F low=mix(mix(corner(0,0,0),corner(1,0,0),u),mix(corner(0,1,0),corner(1,1,0),u),v);
    F high=mix(mix(corner(0,0,1),corner(1,0,1),u),mix(corner(0,1,1),corner(1,1,1),u),v);
    return mix(low,high,w)*seen*1.7f;
}
// Beds of unequal hardness along a height, each about metres thick.
inline F beds(F z,float metres,int salt,F extent){
    F seen=smooth(metres*.7f,metres*.15f,extent);
    F q=z*(1.f/metres),i=floorF(q),t=q-i;I n=toI(i);
    auto one=[&](int k){I h=addi(muli(addi(n,ivec(k)),0x1f123bb5),ivec(int(unsigned(salt)*0x3d4d51cbu)));h=muli(addi(h,shr(h,15)),0x5bd1e995);h=addi(h,shr(h,13));return toF(shr(muli(h,0x2545f491),12))*(2.f/1048575.f)-1.f;};
    return mix(one(0),one(1),ease(sat((t-.5f)*4.f+.5f)))*seen;
}
// Height within the layers: flat planes with one gentle tilt per region. The
// tilt comes from the place on the planet, so near and far agree.
inline F strata(const Frame& f,V p,F height){
    static constexpr double A[3]={.071,.049,-.043};
    const double base=f.crust.xyz[0]*A[0]+f.crust.xyz[1]*A[1]+f.crust.xyz[2]*A[2];
    return height+p.x*float(A[0])+p.y*float(A[1])+p.z*float(A[2])+F(float(base));
}
// Open joints: one set of parallel planes, every few planes one is open.
inline F joints(const Frame& f,V p,const double (&d)[3],double metres,int salt,F footprint){
    F seen=smooth(float(metres)*.10f,float(metres)*.03f,footprint);
    if(!any(seen>0.f))return F(0.f);
    const double b=(f.crust.xyz[0]*d[0]+f.crust.xyz[1]*d[1]+f.crust.xyz[2]*d[2])/metres,whole=std::floor(b);
    F x=(p.x*float(d[0])+p.y*float(d[1])+p.z*float(d[2]))*float(1./metres)+F(float(b-whole)),i=floorF(x),t=x-i;
    I h=addi(muli(addi(toI(i),ivec(int(int64_t(whole)&0xfffffff))),0x1f123bb5),ivec(int(unsigned(salt)*0x3d4d51cbu)));h=muli(addi(h,shr(h,15)),0x5bd1e995);h=addi(h,shr(h,13));
    F open=toF(shr(muli(h,0x2545f491),12))*(1.f/1048575.f);
    return smooth(.035f,.008f,absF(t-.25f-.5f*open))*mask(F(1.f),open>.45f)*seen;
}
// A share of the ground becomes areas with an edge. The noise is brought
// to an even spread first, so that the areas add up to the share again.
inline F areas(F share,F noise,F seen){
    F even=sat(.5f+noise*(.72f-.18f*sq(noise)));
    F edge=ease(sat((share-even)*5.f+.5f));
    return mix(share,sat(edge),seen*smooth(0.f,.06f,share)*smooth(1.f,.94f,share));
}
// The same share as a density with a broad margin; single tufts fill it.
inline F density(F share,F noise,F seen){
    F even=sat(.5f+noise*(.72f-.18f*sq(noise)));
    return mix(share,ease(sat((share-even)*1.9f+.5f)),seen*smooth(0.f,.06f,share)*smooth(1.f,.94f,share));
}
struct Grain {F value;V grad;};
inline Grain hump(const Frame& f,V p,double metres,int salt);
// Layers a landform has cut itself (canyon, mesa, terrace), all averaged
// over the pixel: weight 0..1, number of the layer, place in it (0 foot,
// 1 top), hardness 0..1, and the shares of cliff, bench and scree.
// The country around a point, from the direction alone: also right where a stored column is read back.
inline earth::Spot<F> country(V n,F dry){
    const auto b=province::district7302(n);earth::Spot<F> s;s.metres=b.elevation;s.relief=smooth(.058f,.55f,b.relief);s.dry=dry;s.basalt=volcanic;
    s.celsius=ecology::temperature(biosphere::latitude(n),b.elevation)+2.7f*(b.rain-.5f);return s;
}
// Soil lies up to a slope; a wall steeper than that keeps its own rock. Same slope as in apply(): what the pixel resolves and a part of what it does not.
inline thread_local F footing;
inline void stand(const Surface& s,V n){
    if(!wanted())return;
    const V g=s.bedGradient-n*dot(n,s.bedGradient);footing=1.f-smooth(.70f,1.15f,sqrtF(dot(g,g)+.25f*s.slopeVariance));
}
// 0..1 from the direction, so near and far agree, times the footing of this very spot. Low basalt country (savanna) waits for its own cure.
inline F kinds(V n,F span=F(0.f)){
    if(!wanted())return F(0.f);
    const auto s=country(n,F(.5f));F w[earth::PROVINCES],ready(0.f);const F resolved=earth::provinces(n.x,n.y,n.z,s,w,span);
    // At a resolved contact threshold the mixture. At an unresolved
    // contact integrate the thresholded materials, including low basalt.
    F covered(0.f);
    for(int k=0;k<earth::PROVINCES;k++)if(READY[k]>0.f){
        const F high=k==earth::BASALT?smooth(1200.f,2200.f,s.metres):F(1.f);
        ready=ready+w[k]*READY[k]*high;
        covered=covered+w[k]*smooth(.55f,.95f,READY[k]*high);
    }
    return mix(smooth(.55f,.95f,ready),covered,1.f-resolved)*footing;
}
inline V rgb(const earth::Rgb<F>& c){return V(c.x,c.y,c.z);}
// The colour of one layer by its number alone. e = the ground of the region: then the canyon country takes its rock from there.
inline V layerColour(F layer,F strong,F red200,F grey200,const earth::Ground<F>* e=nullptr){
    alignas(64) static const float cr[16]={0.470f,0.740f,0.500f,0.560f,0.640f,0.420f,0.500f,0.780f,0.610f,0.540f,0.530f,0.720f,0.550f,0.760f,0.450f,0.470f},cg[16]={0.315f,0.670f,0.475f,0.365f,0.530f,0.310f,0.435f,0.720f,0.470f,0.350f,0.500f,0.650f,0.410f,0.690f,0.320f,0.315f},cb[16]={0.240f,0.540f,0.400f,0.270f,0.400f,0.250f,0.420f,0.600f,0.370f,0.265f,0.450f,0.530f,0.310f,0.560f,0.260f,0.240f};
    const I k=toI(hi(F(0.f),lo(F(15.f),layer)));(void)strong;
    V c(ranges::Origin::table(cr,k),ranges::Origin::table(cg,k),ranges::Origin::table(cb,k));
    c=mix(c,V(.540f,.370f,.285f),.30f*sat(red200));c=mix(c,V(.700f,.610f,.480f),.24f*sat(-red200));c=mix(c,V(.500f,.450f,.430f),.24f*sat(grey200));
    if(e)c=mix(c,mix(rgb(e->rock2),rgb(e->rock),F(.5f)),F(.20f));
    return c;
}
struct Strata {F weight=F(0.f),layer=F(0.f),place=F(0.f),hard=F(0.f),cliff=F(0.f),bench=F(0.f),scree=F(0.f),trees=F(1.f),moist=F(1.f),bar=F(0.f),tone=F(0.f),over=F(0.f),wash=F(0.f);V hue=V(1.f);};
inline V apply(terrestrial::Column& c,V exposed,const Frame& f,const Surface& s,V n,F h,V p,F footprint,const Strata* cut=nullptr){
    F land=mix(smooth(7793.f,7815.f,h),smooth(7789.6f,7790.6f,h),volcanic)*(1.f-sat(s.riverWet+.45f*s.riverCover))*kindWeight();
    if(!any(land>0.f))return exposed;
    const auto before=c;
    // slope: what the pixel resolves plus the spread it does not
    V g=s.bedGradient-n*dot(n,s.bedGradient);
    F S=sqrtF(dot(g,g)+.25f*s.slopeVariance),loose=sqrtF(.0144f+.35f*s.slopeVariance);
    F n24=field(f,p,24000.,1,footprint),n9=field(f,p,8700.,2,footprint),n3=field(f,p,2900.,3,footprint),n1=field(f,p,910.,4,footprint);
    V solid=p+n*(s.raw-f.low);
    F n03=field(f,solid,270.,5,footprint),n01=field(f,solid,76.,6,footprint),n14=field(f,solid,14.,7,footprint),n4=field(f,solid,3.7,8,footprint),n1m=field(f,solid,1.13,9,footprint),n0m=field(f,solid,.31,10,footprint),n0d=field(f,solid,.105,11,footprint);
    F seen=smooth(1500.f,300.f,footprint);
    // height against the regional mean: valley floor or crest
    F rel=h-7790.f-c.elevation;
    F gentle=step(S,F(.22f),loose)*-1.f+1.f;
    F valley=smooth(60.f,-190.f,rel)*gentle,crest=smooth(40.f,420.f,rel);
    // the side that faces the equator is dry and loses its snow first
    F lat=biosphere::latitude(n);
    V pole=V(-n.x*n.y,1.f-n.y*n.y,-n.z*n.y);
    F sunny=-dot(g,pole)*-1.f/sqrtF(.03f+dot(g,g));
    sunny=sel(n.y>0.f,sunny,-sunny)*smooth(.08f,.5f,absF(lat));
    F dryness=sat(c.dry+.20f*sunny+.16f*crest-.34f*valley+.10f*n3+.07f*n03);
    F wet=1.f-dryness;
    // cold by true height, not by the height of the coarse map; new snow lies only where the year stays well below freezing, the map says the rest
    F lapse=-.00553f*rel,T=c.temperature+lapse;
    F hold=1.f-step(S,F(.95f)+.20f*n1+.16f*n03+.12f*n01,loose+.44f);
    F frost=sat(c.frost+(smooth(-2.f,-8.f,T+1.6f*sunny+.9f*n1+.8f*n03+.7f*n01)-smooth(-2.f,-8.f,c.temperature))*(.45f+.55f*c.moisture))*hold;
    F alpine=smooth(4.f,-4.f,T);
    // rock and soil of this country, for this very spot (earth.hpp)
    auto spot=country(n,dryness);spot.slope=S;
    spot.hollow=valley-crest;spot.sunny=sunny;spot.wet=sat(.8f*s.riverCover);spot.fringe=.6f*n3+.4f*n1;
    const auto here=earth::ground<F>(n.x,n.y,n.z,spot,footprint/f.r);
    const F firm=1.f-here.soft,stonyRock=smooth(.05f,.40f,here.stones);      // soft rock falls to soil, not to blocks
    // rock: steep faces, and the share of the map as outcrops on crests
    F shed=F(.80f)+.28f*wet-.16f*alpine-.07f*n1-.06f*n03;
    F face=step(S,shed,loose+.13f);
    F grown=smooth(.15f,.50f,c.grass/hi(.0001f,c.grass+c.soilCover));      // where the map grows grass there is soil, no desert floor
    F mantle=grown*smooth(.36f,.14f,S)*(1.f-.5f*crest);                    // weathered soil over level rock
    F share=sat(c.rock*(.35f+.75f*crest+.35f*dryness)*(1.f-.85f*valley)*(1.f-.55f*sat(c.grass*1.3f))*(.15f+.85f*smooth(.0f,.6f,firm))*(1.f-mantle));
    F patch=.45f*n1+.55f*n03+.42f*n01;
    F arid=smooth(.40f,.66f,c.dry)*smooth(7.f,14.f,T)*(1.f-.9f*grown),plain=smooth(.21f,.07f,S);
    F tilt=strata(f,p,h)+4.f*n03;
    F extent=footprint*lo(F(1.f),S+.05f);
    F bed130=beds(tilt,130.f,11,extent),bed37=beds(tilt,37.f,12,extent),bed9=beds(tilt,9.f,13,extent);
    F bed=.62f*bed130+.5f*bed37+.32f*bed9;
    F bare=hi(face,areas(share,patch,seen));
    // where no soil forms the hard beds come out as ledges along the slope, long before it is a wall
    F ledge=arid*smooth(.09f,.26f,S)*smooth(.10f,.42f,bed37+.45f*bed130+.25f*bed9+.18f*n01)*(1.f-.8f*valley)*smooth(.0f,.5f,firm);
    bare=hi(bare,.92f*ledge*(1.f-mantle));
    F scree=step(S,shed-.20f,loose)*(1.f-face)*sat(.25f+.9f*dryness+.6f*alpine)*stonyRock;
    // Below the outcrop, loose stone collects in chutes. A continuous
    // rooted sward traps the fragments before they form a pale collar.
    const F chute=smooth(-.32f,.25f,.53f*n03+.38f*n01+.21f*n1);
    scree=scree*(.16f+.84f*chute)*(1.f-.69f*smooth(.25f,.79f,c.grass));
    if(cut){
        bare=mix(bare,sat(cut->cliff+.35f*cut->bench*dryness),cut->weight);
        scree=mix(scree,cut->scree,cut->weight);
    }
    F trees=c.trees*(1.f-.92f*face)*(1.f-sat(frost-before.frost));
    if(cut)trees=trees*mix(F(1.f),cut->trees,cut->weight);
    F floor=hi(0.f,1.f-frost-trees);
    F rock=floor*bare,rest=floor-rock;
    F old=c.grass+c.soilCover;
    F green=c.grass/hi(.0001f,old);
    green=sat(green+(.42f*valley-.30f*sunny*c.dry-.18f*crest+.22f*(wet-.5f))*smooth(.02f,.25f,green));
    // never much less herb than the map has: a green coast stays green
    green=hi(green,.96f*c.grass/hi(.0001f,old))*(1.f-.6f*scree);
    // dry land by slope and water: silt settles on the lowest flats, wind
    // leaves dark gravel on the higher ones, coarse fans lie at the foot of
    // slopes, and only the edge of a river is green
    // soils differ over kilometres: old gravel flats, young silt, loam that carries grass
    F parent=.60f*n9+.55f*n3+.30f*n1;
    F silt=arid*plain*sat(smooth(18.f,-55.f,rel+9.f*n1)+.8f*smooth(.30f,.62f,parent)*smooth(110.f,10.f,rel));
    F gravel=arid*smooth(.36f,.12f,S)*sat(smooth(0.f,90.f,rel+25.f*n3)*smooth(.35f,-.10f,parent)+.9f*smooth(-.16f,-.44f,parent))*(1.f-silt);
    // the last water of a basin without outflow leaves salt; wind drives sand into wide sheets in front of rising ground
    F salt=arid*smooth(.10f,.03f,S)*smooth(-24.f,-70.f,rel+10.f*n1+6.f*n03);
    F sheet=arid*smooth(.30f,.10f,S)*smooth(.10f,.34f,.75f*n9-.40f*n24+.35f*n1+.12f*n03)*(1.f-silt)*(1.f-.75f*gravel);
    F fan=arid*smooth(.12f,.24f,S)*smooth(.70f,.42f,S)*smooth(70.f,-90.f,rel+15.f*n1)*(1.f-silt)*(1.f-gravel);
    F riparian=smooth(.02f,.45f,s.riverCover)*(1.f-face);
    if(cut){riparian=riparian*mix(F(1.f),cut->moist,cut->weight);green=green*mix(F(1.f),.45f+.55f*cut->moist,cut->weight);gravel=hi(gravel,cut->bar*cut->weight);}
    green=green*(1.f-sat(.78f*silt+.74f*gravel+.45f*fan+.6f*sheet+salt)*smooth(.45f,.7f,c.dry));
    green=hi(green,.92f*riparian);
    if(cut)green=green*(1.f-.93f*cut->bar*cut->weight);
    // soil out of soft rock does not stay bare where it rains
    green=green+(1.f-green)*.60f*smooth(.05f,.45f,c.rock*(1.f-firm))*smooth(.78f,.46f,dryness)*smooth(-2.f,6.f,T)*(1.f-face)*(1.f-scree);
    // soil is deepest between the clods: there the turf closes first
    F deep(0.f);
    for(int k=0;k<2;k++){const float m=k?.34f:.95f;F near=smooth(m*.45f,m*.12f,footprint);if(any(near>0.f))deep=deep-hump(f,solid,m,44+k).value*near;}
    F tufts=.55f*n0d+.50f*field(f,solid,.035,12,footprint)+.40f*field(f,solid,.012,13,footprint);
    F turf=density(green,.50f*n3+.45f*n1+.42f*n03+.25f*n01+.36f*n14+.30f*n4+.30f*n1m+.30f*n0m+.55f*deep,seen);
    F grass=rest*areas(turf,tufts,smooth(.055f,.015f,footprint));
    // the second bed: in layers where the rock is layered, in clouds where it is massive
    F second=mix(sat(.24f+.30f*n1+.24f*n03),sat(.36f+.42f*bed*(.35f+.65f*face)),here.bedded);
    V stone=mix(rgb(here.rock),rgb(here.rock2),.80f*second);
    if(cut){
        // Every layer keeps its colour round the whole canyon country; the kinds shift over some 200 km.
        F red200=field(f,p,210000.,31,footprint),grey200=field(f,p,170000.,32,footprint);
        V own=layerColour(cut->layer,cut->hard,red200,grey200,&here);
        // loose blocks fell from the strong layer above and lie mixed
        if(any(cut->wash>.01f))own=mix(own,layerColour(cut->over,F(1.f),red200,grey200,&here),cut->wash);
        own=mix(own,layerColour(cut->layer+1.f,F(1.f),red200,grey200,&here),.65f*sat(cut->scree))*(1.f+cut->tone)*cut->hue;
        // .585 .481 .391 is the mean of the table: the tone of the land around against it
        const V soil=((before.soil*(before.soilCover+1e-3f)+before.herb*before.grass+before.bedrock*before.rock)*(1.f/(before.soilCover+before.grass+before.rock+1e-3f)))*V(1.f/.585f,1.f/.481f,1.f/.391f);
        own=own*mix(V(1.f),V(lo(F(1.45f),hi(F(.45f),soil.x)),lo(F(1.45f),hi(F(.45f),soil.y)),lo(F(1.45f),hi(F(.45f),soil.z))),mix(F(.92f),F(.50f),smooth(.35f,1.f,cut->weight)));
        stone=mix(stone,own,cut->weight);
    }
    F mossy=here.moss*sat(.45f+.6f*n01+.4f*n03)*(1.f-.75f*face);
    V rockColour=mix(stone*(1.f+.05f*n03+.05f*n01),rgb(earth::lichen(dryness)),mossy);
    // in a grass country dust and dead grass lie on the level rock as well
    rockColour=mix(rockColour,V(.520f,.470f,.335f),.50f*smooth(.10f,.55f,c.grass/hi(.0001f,old))*(1.f-face)*(1.f-scree)*smooth(.30f,.60f,dryness));
    V earth=rgb(here.soil)*(1.f+.08f*n9+.09f*n3*seen+.08f*n1+.06f*n03);
    V broke=rgb(here.scree);if(cut)broke=mix(broke,stone*1.04f,cut->weight);
    earth=mix(earth,broke*(1.f+.07f*n01),.88f*scree);
    earth=mix(earth,rgb(here.sand)*(1.f+.05f*n1),.90f*silt);
    // stones that lie bare for long get a dark crust of iron and manganese, whatever they are made of
    V crust=mix(mix(broke,rockColour,.5f),V(.345f,.275f,.235f),.52f*smooth(.55f,.8f,c.dry));
    earth=mix(earth,crust*(.96f+.08f*n1+.05f*n03),.86f*gravel);
    earth=mix(earth,rgb(here.sand)*(1.02f+.05f*n3+.04f*n1),.88f*sheet);
    earth=mix(earth,V(.845f,.825f,.775f)*(1.f+.04f*n01),.85f*salt);
    earth=mix(earth,broke*(1.05f+.07f*n03+.05f*n01),.80f*fan);
    // between the plants of a grass country lies their dead grass
    F litter=(.62f+.18f*smooth(.35f,.65f,dryness))*smooth(.10f,.55f,c.grass/hi(.0001f,old))*(.45f+.55f*dryness)*(1.f-.85f*scree)*(1.f-gravel)*(1.f-silt)*(1.f-salt);
    earth=mix(earth,mix(c.herb,V(.565f,.530f,.375f),.35f)*(.86f+.06f*n1m+.08f*n0m+.07f*n0d),litter);
    // herb from straw to deep green with the water of this very spot
    V straw=V(.565f,.530f,.375f),lush=V(.325f,.390f,.232f);
    F fresh=hi(smooth(.22f,.78f,wet+.22f*grown+.09f*n1+.07f*n03),.85f*riparian);
    V herb=mix(c.herb,mix(straw,lush,fresh),.62f*(1.f-.55f*smooth(.90f,1.02f,c.herb.y/hi(.01f,c.herb.x))))*(1.f+.10f*n9+.09f*n3+.08f*n14+.10f*n4+.13f*n1m+.15f*n0m+.14f*n0d);
    {V q=herb*herb;F r=hi(q.x,q.y*(1.f/1.9f)),b=lo(hi(q.z,.34f*q.y),.85f*r);
     herb=terrestrial::rootPower(V(r,q.y,b)*((.2126f*q.x+.7152f*q.y+.0722f*q.z)/hi(1.e-6f,.2126f*r+.7152f*q.y+.0722f*b)));}
    F tuft=areas(.62f*sat(before.grass)*(1.f-face)*(1.f-.96f*smooth(.28f,.58f,dryness)),.26f*n14+.32f*n4+.48f*n1m+.50f*n0m+.40f*n0d,smooth(9.f,2.f,footprint));
    rock=rock*(1.f-tuft);grass=lo(grass+floor*bare*tuft,floor);
    c.frost=mix(before.frost,frost,land);c.trees=mix(before.trees,trees,land);
    c.rock=mix(before.rock,rock,land);c.grass=mix(before.grass,grass,land);
    c.soilCover=hi(0.f,1.f-c.frost-c.trees-c.rock-c.grass);c.cover=c.grass+c.trees;
    c.bedrock=mix(before.bedrock,rockColour,land);c.soil=mix(before.soil,earth,land);c.herb=mix(before.herb,herb,land);
    c.dry=mix(before.dry,dryness,land);
    c.crowns=c.crowns*sat(c.trees/hi(.0001f,before.trees));
    {const auto here_=land>0.f;                                          // a lane that stays as today keeps every number
     c.soilCover=sel(here_,c.soilCover,before.soilCover);c.cover=sel(here_,c.cover,before.cover);c.crowns=sel(here_,c.crowns,before.crowns);}
    V floorNow=terrestrial::floorPower(c);
    c.albedo=mix(before.albedo,terrestrial::rootPower(mix(floorNow,c.foliage*c.foliage,c.crowns)),land);
    return mix(exposed,terrestrial::rootPower(floorNow),land);
}
// Relief of broken rock and loose stones, 60 m down to 16 mm, each size as
// soon as a pixel can show it. Cracks are creases between blocks, stones
// are separate humps on scree and on dry ground. Returns the tilt of the
// surface and a change of brightness.
struct Broken {V tilt=V(0.f);F light=F(1.f);};
inline Grain hump(const Frame& f,V p,double metres,int salt){
    F part[3],cell[3];int base[3];const Turn& r=turn(salt);F at[3];double from[3];const float inv=float(1./metres);
    for(int k=0;k<3;k++){at[k]=p.x*float(r.m[k][0])+p.y*float(r.m[k][1])+p.z*float(r.m[k][2]);from[k]=f.crust.xyz[0]*r.m[k][0]+f.crust.xyz[1]*r.m[k][1]+f.crust.xyz[2]*r.m[k][2];}
    for(int k=0;k<3;k++){const double o=from[k]/metres,whole=std::floor(o);base[k]=int(int64_t(whole)&0xfffffff);F x=at[k]*inv+F(float(o-whole));cell[k]=floorF(x);part[k]=x-cell[k];}
    const F u=round5(part[0]),v=round5(part[1]),w=round5(part[2]);
    auto rate=[](F t){F q=t*(1.f-t);return 30.f*q*q;};const F du=rate(part[0]),dv=rate(part[1]),dw=rate(part[2]);
    I ix=addi(toI(cell[0]),ivec(base[0])),iy=addi(toI(cell[1]),ivec(base[1])),iz=addi(toI(cell[2]),ivec(base[2]));
    auto corner=[&](int a,int b,int c){
        I h=addi(addi(muli(addi(ix,ivec(a)),0x1f123bb5),muli(addi(iy,ivec(b)),0x5a3b9c71)),addi(muli(addi(iz,ivec(c)),0x2c8f1d49),ivec(int(unsigned(salt)*0x3d4d51cbu))));
        h=muli(addi(h,shr(h,15)),0x5bd1e995);h=muli(addi(h,shr(h,13)),0x2545f491);return toF(shr(h,12))*(2.f/1048575.f)-1.f;
    };
    F a=corner(0,0,0),b=corner(1,0,0),c=corner(0,1,0),d=corner(1,1,0),e=corner(0,0,1),g=corner(1,0,1),h=corner(0,1,1),i=corner(1,1,1);
    F x0=mix(a,b,u),x1=mix(c,d,u),x2=mix(e,g,u),x3=mix(h,i,u),y0=mix(x0,x1,v),y1=mix(x2,x3,v);
    V grad(mix(mix(b-a,d-c,v),mix(g-e,i-h,v),w)*du,mix(x1-x0,x3-x2,w)*dv,(y1-y0)*dw);
    auto back=[&](int k){return grad.x*float(r.m[0][k])+grad.y*float(r.m[1][k])+grad.z*float(r.m[2][k]);};
    return {mix(y0,y1,w),V(back(0),back(1),back(2))};
}
inline Broken broken(const Frame& f,const Surface& s,const terrestrial::Column& c,V n,V p,F width,V sun,F lit){
    Broken o;V g=s.bedGradient-n*dot(n,s.bedGradient);F S=len(g);
    F sod=sat(c.grass),clod=sat(c.soilCover)*(1.f-.55f*c.dry*c.dry)*(1.f-.60f*smooth(.05f,.45f,c.grass));                  // moist soil lies in clods, dry sand is smoother
    F rock=sat(c.rock),stony=sat(c.soilCover*(.12f+.5f*c.dry+smooth(.28f,.62f,S))+.25f*c.grass*smooth(.2f,.6f,S));
    F coarse(1.f),layered(.5f),sound(.6f),block(1.f);
    static constexpr float size[]={58.f,21.f,7.6f,2.7f,.95f,.34f,.12f,.045f,.016f};
    // A packet may skip work only when the contribution vanishes for
    // every ray. The last visible octave can still contribute at 25 m.
    if(!any(width<size[0]*.45f))return o;
    {
        const auto q=country(n,c.dry);
        F w[earth::PROVINCES];earth::provinces(n.x,n.y,n.z,q,w);
        coarse=layered=sound=block=F(0.f);
        for(int k=0;k<earth::PROVINCES;k++){const auto& e=earth::ROCK[k];coarse=coarse+w[k]*e.stones;layered=layered+w[k]*e.bedded;sound=sound+w[k]*(1.f-e.soft);block=block+w[k]*e.blockMetres;}
        stony=stony*(.25f+1.35f*coarse);
    }
    // solid position, so that a pattern does not run down a wall
    V solid=p+n*(s.raw-f.low);
    // ledges: hard beds of uneven thickness stand out as steps on steep rock
    F wavy=field(f,solid,31.,31,width),steep=rock*smooth(.55f,1.15f,S),down=width*lo(S+.05f,F(1.f));
    if(any(steep>0.f)){
        F z=strata(f,p,F(f.level)+(s.raw-f.low))+.8f*wavy;
        F q=.55f*beds(z,11.f,33,down)+.45f*beds(z,3.7f,34,down)+.32f*beds(z,1.3f,35,down);
        static constexpr double one[3]={.81,-.31,.50},two[3]={-.22,.85,.48};
        F gap=hi(hi(joints(f,solid,one,9.3,71,width),joints(f,solid,two,13.7,72,width)),.7f*hi(joints(f,solid,one,1.9,73,width),joints(f,solid,two,2.6,74,width)));
        F some=smooth(-.15f,.55f,field(f,solid,260.,36,width)+.35f*wavy);
        o.light=o.light*(1.f+steep*(.19f*q*some*layered-.17f*gap*smooth(-.1f,.5f,wavy)));
    }
    // the way towards the main sun along the ground, and how fast its rays rise
    F mu=dot(n,sun);V along=sun-n*mu;F flat=sqrtF(dot(along,along)+1.e-6f);along=along*(1.f/flat);
    // only the sun's own light is taken away: nothing in the shade of a mountain or a cloud, little when the sun is low and the sky does most of it
    F rise=hi(mu,.02f)/flat,day=smooth(.05f,.30f,mu)*sat(lit);
    const F meadow=smooth(.12f,.45f,hi(c.sward,c.grass))*smooth(.50f,.20f,S);
    const F level=smooth(.34f,.12f,S)*(1.f-rock),quiet=hi(meadow,level);                    // soil on level ground
    F present=smooth(.02f,.16f,stony),start=mix(F(.58f),F(.14f),sat(stony));
    F dark(1.f);
    for(int k=0;k<9;k++){
        const float m=size[k];F seen=smooth(m*.45f,m*.12f,width);
        if(!any((seen>0.f)&(rock+stony+(m<1.f?sod+clod:F(0.f))>0.f)))continue;
        Grain q=hump(f,solid,m,40+k);
        // broken rock is roughest at the size of its own blocks, clay and loess stay smooth
        F own=(.46f+.54f*sound)*(m<1.2f?.70f+.30f*sound:1.f)*((m<.5f?.70f+.34f*sound:F(.70f))+.75f*smooth(.30f,.95f,lo(m/block,block/m)));
        F tall=rock*.34f*own+(m<.5f&&m>.03f?sod*.26f:F(0.f))+(m<1.f?clod*(m>.5f?.12f:.27f):F(0.f)),stand=k>=4?present*.30f*(1.f-quiet*(m>.2f?.92f:m>.1f?.60f:.25f)):F(0.f);tall=tall*(1.f-.60f*quiet);              // heights as shares of the size
        // blocks up to some metres meet in creases: the height is the distance from the zero line, sharp there and round between
        const float crease=k>=5?.57f:k==4?.24f:0.f;
        auto body=[&](F v){return mix(v,1.5f*absF(v)-.45f,crease);};
        F u=sat((q.value-start)*(1.f/.42f)),stone=u*(2.f-u);
        V tilt=q.grad*(tall*mix(F(1.f),sel(q.value>0.f,F(1.5f),F(-1.5f)),crease)+sel(q.value>start,stand*(2.f/.42f)*(1.f-u),F(0.f)));
        tilt=tilt*(1.f/sqrtF(1.f+.22f*dot(tilt,tilt)));                    // no flank steeper than about 65 degrees
        o.tilt=o.tilt+(tilt-n*dot(n,tilt))*seen;
        F shade(0.f);
        // body() ranges over at most two and stone over one. A sun
        // rising by more than this cannot be blocked. Allow rounding.
        const float reach=.42f;
        if(k&&any((seen*day>0.f)&(2.001f*tall+stand>reach*rise))){
            Grain w=hump(f,solid+along*(reach*m),m,40+k);
            F over=(body(w.value)-body(q.value))*tall+stand*([&]{F o=sat((w.value-start)*(1.f/.42f));return o*(2.f-o);}()-stone)-reach*rise;
            shade=smooth(.0f,.09f,over)*day;
        }
        F tone=1.f+rock*(.10f*body(q.value))+(m<.5f&&m>.03f?sod*.20f*q.value:F(0.f))+(m<.5f?clod*.10f*q.value:F(0.f))+present*(k>=4?.20f:0.f)*(stone-.2f);
        o.light=o.light*(1.f+seen*(tone-1.f));dark=dark*(1.f-.58f*seen*shade);
    }
    o.light=o.light*hi(dark,.50f+.24f*quiet);
    return o;
}
// Close up all pixels of a packet mostly lie in one cell and draw the same numbers: then they are drawn once, bit for bit the same.
inline bool alike(const I& h,int32_t& first){__builtin_memcpy(&first,&h,sizeof first);return !any(absF(toF(xori(h,ivec(first))))>.5f);}
// As hump, but every corner gives a slope instead of a height, so no blocks show. Cells 1.37 times as wide and values 2.1 times as high: then mean, spread and slope are those of hump
// (value .161, slope .584) and all heights made for hump stay right.
template<bool derivative=true> inline Grain rough(const Frame& f,V p,double metres,int salt){
    metres*=1.37;
    F part[3],cell[3];
    const Turn& r=turn(salt);
    struct Origin {
        double xyz[3],metres;
        int base[3];
        float offset[3],inv;
    };
    // The projected observer is fixed across all ground samples in a
    // frame. The slot determines the rotation, whose period is sixteen.
    static thread_local Origin slots[32]{};
    auto& origin=slots[unsigned(salt)&31];
    if(origin.metres!=metres||__builtin_memcmp(origin.xyz,f.crust.xyz,sizeof(origin.xyz))){
        __builtin_memcpy(origin.xyz,f.crust.xyz,sizeof(origin.xyz));
        origin.metres=metres;
        origin.inv=float(1./metres);
        for(int k=0;k<3;k++){
            const double o=(f.crust.xyz[0]*r.m[k][0]+f.crust.xyz[1]*r.m[k][1]+f.crust.xyz[2]*r.m[k][2])/metres;
            const double whole=std::floor(o);
            origin.base[k]=int(int64_t(whole)&0xfffffff);
            origin.offset[k]=float(o-whole);
        }
    }
    const auto& base=origin.base;
    for(int k=0;k<3;k++){
        const F at=p.x*float(r.m[k][0])+p.y*float(r.m[k][1])+p.z*float(r.m[k][2]);
        const F x=at*origin.inv+origin.offset[k];
        cell[k]=floorF(x);
        part[k]=x-cell[k];
    }
    F w[3][2],d[3];for(int k=0;k<3;k++){const F t=part[k],q=t*(1.f-t);w[k][1]=round5(t);w[k][0]=1.f-w[k][1];d[k]=30.f*q*q;}
    const I ix=addi(toI(cell[0]),ivec(base[0])),iy=addi(toI(cell[1]),ivec(base[1])),iz=addi(toI(cell[2]),ivec(base[2]));
    F v(0.f);V g(0.f);
    const I from=addi(addi(muli(ix,0x1f123bb5),muli(iy,0x5a3b9c71)),addi(muli(iz,0x2c8f1d49),ivec(int(unsigned(salt)*0x3d4d51cbu))));      // the same number for every corner, only a constant apart
    // Neighbouring rays in one lattice cell have the same eight
    // gradient triples. Generate the corner hashes in one AVX2 vector.
    // Hash arithmetic is modulo 2^32, including the seed product.
    struct Cell {
        alignas(32) float drawn[3][8];
        int32_t key;
        bool valid;
    };
    // These are the eight gradients of the integer lattice, before
    // interpolation. Their common input word includes the layer salt.
    static thread_local Cell cells[32]{};
    auto& cellData=cells[unsigned(salt)&31];
    auto& drawn=cellData.drawn;
    int32_t first;
    const bool one=alike(from,first);
    if(one&&(!cellData.valid||cellData.key!=first)){
        cellData.valid=true;
        cellData.key=first;
        constexpr unsigned x=0x1f123bb5u,y=0x5a3b9c71u,z=0x2c8f1d49u;
        const __m256i offsets=_mm256_setr_epi32(0,int(x),int(y),int(x+y),int(z),int(x+z),int(y+z),int(x+y+z));
        __m256i h=_mm256_add_epi32(_mm256_set1_epi32(first),offsets);
        for(auto& row:drawn){
            h=_mm256_mullo_epi32(_mm256_add_epi32(h,_mm256_srli_epi32(h,15)),_mm256_set1_epi32(0x5bd1e995));
            h=_mm256_mullo_epi32(_mm256_add_epi32(h,_mm256_srli_epi32(h,13)),_mm256_set1_epi32(0x2545f491));
            const auto v=_mm256_cvtepi32_ps(_mm256_srli_epi32(h,12));
            _mm256_store_ps(row,_mm256_sub_ps(_mm256_mul_ps(v,_mm256_set1_ps(2.f/1048575.f)),_mm256_set1_ps(1.f)));
        }
    }
    #pragma GCC unroll 8
    for(int i=0;i<8;i++){
        const int a=i&1,b=i>>1&1,c=i>>2;
        F s[3];if(one)for(int k=0;k<3;k++)s[k]=F(drawn[k][i]);else{I h=addi(from,ivec(int(unsigned(a)*0x1f123bb5u+unsigned(b)*0x5a3b9c71u+unsigned(c)*0x2c8f1d49u)));
        for(F& q:s){h=muli(addi(h,shr(h,15)),0x5bd1e995);h=muli(addi(h,shr(h,13)),0x2545f491);q=toF(shr(h,12))*(2.f/1048575.f)-1.f;}}
        const F e=s[0]*(part[0]-float(a))+s[1]*(part[1]-float(b))+s[2]*(part[2]-float(c)),yz=w[1][b]*w[2][c],xz=w[0][a]*w[2][c],xy=w[0][a]*w[1][b],all=w[0][a]*yz;
        v=v+all*e;
        if constexpr(derivative)g=g+V(s[0],s[1],s[2])*all+V(d[0]*yz*(e*(a?1.f:-1.f)),d[1]*xz*(e*(b?1.f:-1.f)),d[2]*xy*(e*(c?1.f:-1.f)));
    }
    if constexpr(!derivative)return {v*2.10f,V(0.f)};
    const float up=float(2.10/1.37);const auto back=[&](int k){return (g.x*float(r.m[0][k])+g.y*float(r.m[1][k])+g.z*float(r.m[2][k]))*up;};
    return {v*2.10f,V(back(0),back(1),back(2))};
}
// One broken stone in every cell of a lattice, metres wide: a body cut by five flat side faces and a tilted top, half sunk into the ground.
// odds: share of cells that hold one. longer: length to width, flat: height of its faces (dry litter is long and flat).
// h: height as a share of the cell, below zero beside the stone; slope: of that height.
struct Chip {F h=F(-1.f),in=F(0.f),skirt=F(0.f),tone=F(0.f);V slope=V(0.f);};
// above: only a stone that reaches higher than this matters to the caller; for the others nothing is worked out
inline Chip chip(const Frame& f,V p,V n,V eu,V ev,double metres,int salt,F odds,F longer,float flat,float curve,F width,F above=F(-9.f),float least=.10f){const float loose=least>.10f?.14f:.36f;
    F part[3],cell[3];int base[3];const Turn& r=turn(salt);F at[3];double from[3];const float inv=float(1./metres);
    for(int k=0;k<3;k++){at[k]=p.x*float(r.m[k][0])+p.y*float(r.m[k][1])+p.z*float(r.m[k][2]);from[k]=f.crust.xyz[0]*r.m[k][0]+f.crust.xyz[1]*r.m[k][1]+f.crust.xyz[2]*r.m[k][2];}
    for(int k=0;k<3;k++){const double o=from[k]/metres,whole=std::floor(o);base[k]=int(int64_t(whole)&0xfffffff);F x=at[k]*inv+F(float(o-whole));cell[k]=floorF(x);part[k]=x-cell[k];}
    I h=addi(addi(muli(addi(toI(cell[0]),ivec(base[0])),0x1f123bb5),muli(addi(toI(cell[1]),ivec(base[1])),0x5a3b9c71)),addi(muli(addi(toI(cell[2]),ivec(base[2])),0x2c8f1d49),ivec(int(unsigned(salt)*0x3d4d51cbu))));
    int32_t first;const bool same=alike(h,first);uint32_t lone=uint32_t(first);
    auto next=[&]{if(same){lone=(lone+(lone>>15))*0x5bd1e995u;lone=(lone+(lone>>13))*0x2545f491u;return F(float(int32_t(lone>>12))*(1.f/1048575.f));}h=muli(addi(h,shr(h,15)),0x5bd1e995);h=muli(addi(h,shr(h,13)),0x2545f491);return toF(shr(h,12))*(1.f/1048575.f);};
    Chip c;const F here=next();const auto lives=here<odds;if(!any(lives))return c;
    F q[3];for(F& v:q)v=F(0.f);for(int k=0;k<3;k++)q[k]=part[k]-.5f-loose*(next()-.5f);
    const V w(q[0]*float(r.m[0][0])+q[1]*float(r.m[1][0])+q[2]*float(r.m[2][0]),q[0]*float(r.m[0][1])+q[1]*float(r.m[1][1])+q[2]*float(r.m[2][1]),q[0]*float(r.m[0][2])+q[1]*float(r.m[1][2])+q[2]*float(r.m[2][2]));
    const F big=next(),z=dot(w,n);F size=least+.21f*big*big;size=size*sqrtF(sat(1.f-z*z/(size*size)));             // small ones are common, large ones rare; the ground cuts them at any height
    F a=next()-.5f,b=next()-.5f;const F one=1.f/sqrtF(a*a+b*b+1.e-6f);a=a*one;b=b*one;
    const F wx=dot(w,eu),wy=dot(w,ev),stretch=longer*(1.f+.9f*next()),x=wx*a+wy*b,y=(wy*a-wx*b+curve*b*x*x)*stretch;
    // Beyond this reach one of the five sides lies so low that neither the stone nor the dirt round it touches the pixel, whatever its shape: way out to a side at least .40 of the distance, sides at most 1.09 of the size away
    // No part of a stone is higher than its flat top with the steepest tilt it can have
    if(!any(lives&(x*x+y*y<sq(.42f+2.75f*size))&((size*.781f+(absF(x)+absF(y))*.3501f)*flat>above)))return c;
    F gx=(next()-.5f)*((least>.10f?.30f:.7f)*flat),gy=(next()-.5f)*((least>.10f?.30f:.7f)*flat),top=size*(.36f+.42f*next())*flat+x*gx+y*gy;
    const auto arc=[](F t){t=t-floorF(t);return t*(1.f-t)*4.f-.667f;};const F whole=1.f/hi(size,.01f),u=x*whole,v=y*whole,worn=size*(.07f*arc(u*1.7f+v*.6f+a*3.f)+.045f*arc(v*3.9f-u*1.3f+b*5.f)+.02f*arc(u*8.3f+v*7.1f));const F px=width*inv;
    static constexpr float X[5]={1.f,.31f,-.81f,-.71f,.36f},Y[5]={0.f,.95f,.59f,-.70f,-.93f};
    for(int k=0;k<5;k++){const F steep=(.9f+1.5f*next())*flat,far_=next(),j=(far_*7.f-floorF(far_*7.f)-.5f)*1.1f,X1=X[k]-j*Y[k],Y1=Y[k]+j*X[k],side=steep*(size*(.42f+.62f*far_)+worn-(x*X1+y*Y1));
        const F rim=side*.42f+top*.58f-.030f*flat*size;const auto edge=rim<top;top=sel(edge,rim,top);gx=sel(edge,gx*.58f-steep*X1*.42f,gx);gy=sel(edge,gy*.58f-steep*Y1*.42f,gy);
        const auto low=side<top;top=sel(low,side,top);gx=sel(low,steep*(-X1),gx);gy=sel(low,steep*(-Y1),gy);}
    const F stone=mask(F(1.f),lives);c.h=sel(lives,top,F(-1.f));c.in=stone*sat(top/hi(px*(1.2f*flat),.012f));c.skirt=stone*sat(1.f+top*(7.f/flat))*(1.f-c.in);c.tone=next()-.5f;
    const F lx=gx*a-gy*b*stretch,ly=gx*b+gy*a*stretch;c.slope=(eu*lx+ev*ly)*c.in;return c;
}
// Plates between shrinkage cracks: distance to the nearest border of two cells, as a share of the cell, and the way to it.
struct Seam {F gap;V to;};
inline Seam seam(const Frame& f,V p,double metres,int salt){
    F part[3],cell[3];int base[3];const Turn& r=turn(salt);const float inv=float(1./metres);
    for(int k=0;k<3;k++){const F at=p.x*float(r.m[k][0])+p.y*float(r.m[k][1])+p.z*float(r.m[k][2]);const double o=(f.crust.xyz[0]*r.m[k][0]+f.crust.xyz[1]*r.m[k][1]+f.crust.xyz[2]*r.m[k][2])/metres,whole=std::floor(o);base[k]=int(int64_t(whole)&0xfffffff);const F x=at*inv+F(float(o-whole));cell[k]=floorF(x);part[k]=x-cell[k];}
    F best(9.f),next(9.f);V a(0.f),b(0.f);
    const I from=addi(addi(muli(addi(toI(cell[0]),ivec(base[0])),0x1f123bb5),muli(addi(toI(cell[1]),ivec(base[1])),0x5a3b9c71)),addi(muli(addi(toI(cell[2]),ivec(base[2])),0x2c8f1d49),ivec(int(unsigned(salt)*0x3d4d51cbu))));
    for(int i=0;i<27;i++){
        const int d[3]={i%3-1,i/3%3-1,i/9-1};
        I h=addi(from,ivec(int(unsigned(d[0])*0x1f123bb5u+unsigned(d[1])*0x5a3b9c71u+unsigned(d[2])*0x2c8f1d49u)));
        V q;F* c[3]={&q.x,&q.y,&q.z};for(int k=0;k<3;k++){h=muli(addi(h,shr(h,15)),0x5bd1e995);h=muli(addi(h,shr(h,13)),0x2545f491);*c[k]=part[k]-float(d[k])-.15f-.70f*(toF(shr(h,12))*(1.f/1048575.f));}
        const F e=dot(q,q);const auto first=e<best,second=e<next;
        next=sel(first,best,sel(second,e,next));b=sel(first,a,sel(second,q,b));best=sel(first,e,best);a=sel(first,q,a);
    }
    const V w=a-b;const F l=sqrtF(dot(w,w)+1.e-6f);Seam s;s.gap=(next-best)*(.5f/l);
    const V t=w*(1.f/l);s.to=V(t.x*float(r.m[0][0])+t.y*float(r.m[1][0])+t.z*float(r.m[2][0]),t.x*float(r.m[0][1])+t.y*float(r.m[1][1])+t.z*float(r.m[2][1]),t.x*float(r.m[0][2])+t.y*float(r.m[1][2])+t.z*float(r.m[2][2]));return s;
}
// What dry sand country shows close up. Water stood in what is flat and low and left mud that cracked (pan: where the dunes know of such a floor); elsewhere the wind laid
// loose sand in ripples; rises are blown bare and carry stones. sand: share of dune sand, which has its ripples already. Every size comes from its own size in the picture, none has a limit in metres.
struct Loose {V tilt=V(0.f),hue=V(1.f);F light=F(1.f);};
inline Loose sandy(const Frame& f,const Surface& s,const terrestrial::Column& c,V n,V p,F width,V sun,F lit,F sand,F pan){
    Loose o;if(!any(width<.126f))return o;
    const V solid=p+n*(s.raw-f.low);const F mu=dot(n,sun);V along=sun-n*mu;const F flat=sqrtF(dot(along,along)+1.e-6f);along=along*(1.f/flat);
    const V eu=norm(cross(n,V(Vec{.36f,.48f,.80f}))),ev=cross(n,eu);const F rise=hi(mu,.02f)/flat,day=smooth(.05f,.30f,mu)*sat(lit),open=1.f-sat(c.frost),S=len(s.bedGradient-n*dot(n,s.bedGradient));
    const Grain wide=rough(f,solid,.62,47);const F gather=.35f+1.30f*smooth(.45f,-.45f,wide.value),dust=smooth(.40f,.80f,c.dry)*open*(1.f-sand);
    Grain small{F(0.f),V(0.f)};if(any(width<.10f)){small=rough(f,solid,.21,48);const auto fine=width<.10f;small.value=sel(fine,small.value,F(0.f));small.grad=sel(fine,small.grad,V(0.f));}const F low=smooth(.45f,-.45f,.62f*wide.value+.62f*small.value*smooth(.10f,.04f,width));
    F still(0.f),loose(0.f);Grain broad{F(0.f),V(0.f)},near{F(0.f),V(0.f)};
    if(any(dust>.01f)){
        broad=rough(f,solid,9.,311);near=rough(f,solid,2.4,312);const F high=broad.value+.45f*near.value-.55f*(low-.5f);
        still=hi(smooth(.14f,.03f,S)*smooth(-.12f,-.42f,high),smooth(.22f,.09f,S)*smooth(.34f,.62f,pan+.30f*near.value+.22f*(low-.5f)));
        const auto here=dust>.01f;      // each ray by itself: what its neighbours in the packet are must not show
        broad.value=sel(here,broad.value,F(0.f));near.value=sel(here,near.value,F(0.f));const V none(0.f);broad.grad=sel(here,broad.grad,none);near.grad=sel(here,near.grad,none);still=sel(here,still,F(0.f));
        loose=sel(here,dust*smooth(.62f,.20f,still)*smooth(.90f,.50f,S)*smooth(.62f,.22f,high),F(0.f));
        const V dip=broad.grad*(.018f*dust*smooth(.5f,.2f,S)*smooth(.126f,.095f,width));o.tilt=o.tilt+(dip-n*dot(n,dip));
    }
    const F all=sat(sand+loose),earth=sat(open*(1.f-sand)-loose),stony=earth*sat(.16f+.50f*c.dry*c.dry+smooth(.24f,.55f,S))*(1.f-.80f*still),fill=smooth(1.10f,.45f,S)*(1.f-all);
    // wind ripples: 11 and 14 cm from crest to crest, steep on the lee; where one set hands over to the other they fork, and in patches they die out. They follow one of two fixed axes of the world, whichever lies flatter here, and wander with the ground
    if(any((loose>.02f)&(width<.034f))){
        const auto pole=absF(n.z)+.02f*broad.value<absF(n.x);const auto way=[&](const F& q,double at,double share){const double g=at*share/.115;return q*float(share/.115)+float(g-std::floor(g));};
        const F first=sel(pole,way(solid.z,f.crust.xyz[2],1.),way(solid.x,f.crust.xyz[0],1.)),other=sel(pole,way(solid.z,f.crust.xyz[2],.75),way(solid.x,f.crust.xyz[0],.75))+way(solid.y,f.crust.xyz[1],.25);
        const V one=V(sel(pole,F(0.f),F(float(1./.115))),F(0.f),sel(pole,F(float(1./.115)),F(0.f))),two=V(F(0.f),F(float(1./.115)),F(0.f)),bend=near.grad*float(2.2/2.4)+wide.grad*float(.35/.62);
        const auto second=near.value+.8f*wide.value>.05f;const F lean=sel(second,F(.25f),F(0.f)),base=sel(second,other,first);const V run=one*sel(second,F(.75f),F(1.f))+two*lean+bend;const F phase=base+2.2f*near.value+.35f*wide.value,t=phase-floorF(phase);
        const F r=sel(t<.68f,t*(1.f/.68f),(1.f-t)*(1.f/.32f)),h=r*r*(3.f-2.f*r),part=loose*(.12f+.88f*smooth(-.45f,.15f,broad.value+.5f*near.value))*smooth(.02f,.12f,absF(near.value+.8f*wide.value-.05f)+.05f)*sel(loose>.02f,smooth(.034f,.010f,width),F(0.f));
        const V tilt=run*(.0070f*6.f*r*(1.f-r)*sel(t<.68f,F(1.f/.68f),F(-1.f/.32f))*part);o.tilt=o.tilt+(tilt-n*dot(n,tilt));
        o.light=o.light*(1.f+.16f*part*(h-.5f));
    }
    F dark(1.f),shadow(1.f),before[2]={wide.value,small.value};float m=.30f;
    const auto lay=[&](double cell,F there,F odds,int salt,F longer,float thick,F tone,float vary,float curve,V hue){
        there=sel(odds*there>.004f,there,F(0.f));if(!any(there>0.f))return;const float size=float(cell);const Chip q=chip(f,solid,n,eu,ev,cell,salt,odds,longer,thick,curve,width);
        F shade(0.f);if(any(there*day>.02f)){const float reach=.20f*thick+.06f;const Chip w=chip(f,solid+along*(reach*size),n,eu,ev,cell,salt,odds,longer,thick,curve,width,reach*rise);shade=smooth(0.f,.03f,hi(w.h,0.f)-hi(q.h,0.f)-reach*rise)*day;shade=sel(there*day>.02f,shade,F(0.f));}
        V tilt=q.slope;tilt=tilt*(1.f/sqrtF(1.f+.10f*dot(tilt,tilt)));o.tilt=mix(o.tilt,tilt,q.in*there*.85f);
        o.light=o.light*(1.f+there*q.in*(tone-1.f+vary*q.tone));o.hue=mix(o.hue,hue,q.in*there);shadow=shadow*(1.f-there*shade);dark=dark*(1.f-.26f*there*q.skirt);
    };
    for(int k=-1;k<40;k++,m*=.40f){
        if(!any(width<m*.42f))break;const F seen=smooth(m*.42f,m*.10f,width);if(!any(seen>0.f))continue;
        const F other=before[k&1];
        if(k>=0){
            const float grain=m<.0045f?1.f:m<.012f?.25f:0.f;const F pack=hi(F(.20f),lo(F(1.6f),.72f+1.1f*other));
            const F tall=earth*(k>=2&&k<=4?.21f:.15f)*(1.f-.45f*still)*(k<2?1.f-.6f*dust:F(1.f))*pack+all*(.20f*grain);
            const F felt=sel(tall*seen>.015f,seen,F(0.f));if(any(felt>0.f)){                 // crumbs are folded sharp, waves wider than a hand are not: their folds wind over the ground like worms
                const Grain q=rough(f,solid,m,50+k);const F crease=(1.f-all)*(k<2?0.f:.8f),floor_=-.10f-1.6f*(1.f-fill);const float edge=k&1?1.f:-1.f;const F bare=mix(q.value,edge*(1.5f*absF(q.value)-.45f),crease),body=hi(bare,floor_);
                const V tilt=q.grad*(tall*mix(F(1.f),sel(q.value>0.f,F(1.5f*edge),F(-1.5f*edge)),crease)*sel(bare>floor_,F(1.f),F(0.f)));o.tilt=o.tilt+(tilt-n*dot(n,tilt))*felt;
                o.light=o.light*(1.f+felt*(.10f+.10f*all)*sat(tall*12.f)*body);before[k&1]=sel(felt>0.f,q.value,other);
            }
        }
        const F many=k<1?gather:.25f+1.5f*sat(.5f-1.1f*other);
        lay(m,seen,sat(stony*many)*(k<0?.40f:.85f)+all*(k<0?.012f:k<=3?.03f:0.f)*many,60+k,F(1.f),1.f,mix(F(1.05f),F(.80f),all),.55f,0.f,V(1.f));
    }
    // here and there a dry stalk the wind has carried in. Thinner than a pixel it is drawn as wide as one and as much paler
    if(any(width<.0150f)){const F fits=lo(F(26.f),.045f/hi(width,F(1.e-5f)));lay(.15,smooth(.015f,.0045f,width),earth*.05f*gather,92,fits,.20f,1.f+.65f*fits*(1.f/26.f),.5f,1.8f,V(.95f,1.02f,1.02f));}
    const F mud=earth*smooth(.45f,.85f,c.dry)*smooth(.45f,.85f,still);
    if(any(mud>.01f))for(int j=0;j<2;j++){
        const double cell=j?.055:.19;F seen=smooth(float(cell)*.22f,float(cell)*.05f,width);seen=sel((mud>.01f)&(seen*mud>.004f),seen,F(0.f));if(!any(seen>0.f))continue;
        const Seam c0=seam(f,solid+(wide.grad*.016f+small.grad*.008f),cell,140+j);const F gapWide=hi(F(j?.05f:.07f),width*float(1.4/cell)),g0=sat(1.f-c0.gap/gapWide),gap=g0*g0*(3.f-2.f*g0),curl=smooth(.30f,.06f,c0.gap)*(1.f-gap);
        o.light=o.light*(1.f+seen*mud*(.10f*curl-(j?.30f:.45f)*gap*((j?.05f:.07f)/gapWide)));o.tilt=o.tilt+(c0.to-n*dot(n,c0.to))*(seen*mud*(.22f*curl-.45f*gap));
    }
    o.light=o.light*hi(dark,F(.38f))*(1.f-.62f*(1.f-shadow));return o;      // the sun gives about six tenths of the light, the sky the rest
}
// Stones on soil that a slope sheds or the ground has worked up: broken stones of every size from a hand's width down to the pixel, half sunk in the soil. Weathered rock breaks so that about the
// same share of the ground lies under stones of every size (number of stones larger than D as D^-2), so every size class gets the same odds. They lie in swarms, not evenly, and where large ones lie so do small ones.
struct Gravel:Loose{F calm=F(1.f);};      // calm: what is left of the common bumps here
inline Gravel gravel(const Frame& f,const Surface& s,const terrestrial::Column& c,V n,V p,F width,V sun,F lit){
    // STOPGAP of the drafts 6 to 12 only: the slope limits in `stands` (35 and 60 degrees) go once the solved soil column (Codex 948) is read here.
    Gravel o;const F S=len(s.bedGradient-n*dot(n,s.bedGradient)),stands=smooth(.70f,1.73f,S);        // the share of rock joints that stands out of the soil: as in joint-bed.hpp, 35 to 60 degrees
    if(!any(width<14.f))return o;      // below, every limit fades in for each ray by itself: what its neighbours in the packet are must not show
    const V solid=p+n*(s.raw-f.low);
    // A noise whose waves are smaller than about three pixels goes to its mean, 0; so the same rule runs from the hand to the horizon, by size in the picture
    const auto wave=[&](float metres){return smooth(metres*.60f,metres*.20f,width);};
    // Only skip whole packets outside each kernel's support. The
    // finer derivatives used by the crack and streak fields have
    // even smaller footprints than their parent colour terms.
    auto grainInRange=[&](double cell,int salt,float period){
        if(!any(width<period*.60f))return Grain{F(0),V(0)};
        if(salt==332 && any(width<.030f))return rough(f,solid,cell,salt);
        return rough<false>(f,solid,cell,salt);
    };
    Grain field_=grainInRange(3.7,331,5.f);field_.value=field_.value*wave(5.f);F broad(0.f);{const Grain a=grainInRange(14.,333,19.f),b=rough<false>(f,solid,52.,334);broad=a.value*wave(19.f)+b.value*wave(71.f);}
    Grain swarm=grainInRange(.85,332,1.16f);swarm.value=swarm.value*wave(1.16f);
    // On a slope loose stones gather in stripes that run downhill: the same noise, averaged along the way down, so that no coordinate has to be bent
    const V way=(s.bedGradient-n*dot(n,s.bedGradient))*(1.f/hi(S,F(.02f)));const F first_=smooth(.10f,.35f,S),steep_=first_*smooth(.02f,.06f,first_);F lane=swarm.value;
    if(any((steep_>.02f)&(width<.70f))){const F w=wave(1.16f);const Grain up_=rough<false>(f,solid+way*.75f,.85,332),low_=rough<false>(f,solid-way*.75f,.85,332),far_=rough<false>(f,solid-way*1.5f,.85,332);lane=mix(lane,(swarm.value+(up_.value+low_.value+far_.value)*w)*.52f,steep_);}
    // Where the ground stands above or below its surroundings (folds of the land under 10 m, in metres): water leaves the rises and stands in the hollows. The colour of the soil follows this, not a noise of its own
    const F rise_=s.foldRise*(1.f/sqrtF(.02f+sq(s.foldRise)));
    // Real steppe has rough stretches and quiet ones: measured on eight pieces of the Owyhee plateau (USGS heights, 1 m; bumps of 3 to 16 m), the strength of the bumps scatters by .5 to .6 of its mean from place to place, about 14 % of the ground is
    // nearly flat, and the bumps are 2 to 3 times weaker than the common ones. Rises are washed rough, hollows filled smooth, and wash runs downhill
    {const F stir=.70f*(1.2f*broad+field_.value+.35f*rise_+.6f*lane*steep_),fade_=smooth(14.f,9.f,width);o.calm=mix(F(1.f),.37f*hi(F(.12f),1.f+stir),fade_);}
    // Every remaining tone, stone and shadow needs some unfrozen
    // mantle. With none, even the unresolved mean is neutral. Keep
    // calm above because a bare face can still use its slope response.
    const F earth_=(1.f-stands)*(1.f-sat(c.frost));
    if(!any(absF(earth_)>0.f))return o;
    // what the map calls rock is, below that slope, thin soil full of the rock's own rubble; it gathers where the slope sheds fines
    const F share=sat(c.soilCover*(.05f+.40f*c.dry*c.dry+.75f*smooth(.24f,.62f,S))+.60f*c.grass*smooth(.10f,.45f,S)+.80f*c.rock*(.10f+.90f*smooth(.14f,.40f,S)))*(1.f-stands)*(1.f-sat(c.frost));
    const F mu=dot(n,sun);V along=sun-n*mu;const F flat=sqrtF(dot(along,along)+1.e-6f);along=along*(1.f/flat);
    const V eu=norm(cross(n,V(Vec{.36f,.48f,.80f}))),ev=cross(n,eu);const F rise=hi(mu,.02f)/flat,day=smooth(.05f,.30f,mu)*sat(lit);
    const F many=share*hi(F(.05f),lo(F(2.4f),.72f+.45f*rise_+1.4f*field_.value+2.9f*lane+2.8f*broad)),usual=share*.72f;
    // Root abundance controls the soil's humus and the fallen fragments.
    // Keep this continuous through the gravel pass. Only a physical leaf
    // intersection can supply a blade's colour, outline or surface normal.
    const Grain fine_a=grainInRange(.13,362,.18f);
    const F land_=hi(F(.05f),1.f-c.trees-c.frost);
    const F usual_=lo(F(.98f),sat(c.grass/land_));
    const F cool_=dot(way,V(Vec{0.f,1.f,0.f}))*sel(n.y>0.f,F(-1.f),F(1.f))*steep_;
    const F tuft=lo(F(.98f),usual_*hi(F(.25f),1.f-.55f*rise_+.35f*cool_+.45f*swarm.value));
    const auto pale=[](const F& rock,const F& soil){return lo(F(1.5f),hi(F(.60f),rock/hi(soil,F(.02f))));};const V own=V(pale(c.bedrock.x,c.soil.x),pale(c.bedrock.y,c.soil.y),pale(c.bedrock.z,c.soil.z));      // a stone has the colour of the rock it broke from
    F dark(1.f),shadow(1.f);float m=.12f;      // larger stones are in the rock height itself (joint-bed.hpp, flake), where feet and shadows meet them
    // Stones too small for the picture leave their true mean: how much ground they cover, their colour and the shade between them. All of it is counted from the mean of the region, which the map already holds, so that near and far
    // are equally bright and only the difference from place to place shows. COVER is the share one class of size covers at full odds, SHADE what it takes of the light; both measured by mean.cpp
    {F left(0.f);float q=m;for(int k=0;k<6;k++,q*=.40f)left=left+(1.f-smooth(q*.40f,q*.16f,width));const auto cover_=[](const F& x){return x/(1.f+x);};
     const F here=cover_(.11f*sat(1.7f*many)*left),region=cover_((.11f*6.f)*sat(1.7f*usual));const F dim=.30f*day;
     o.hue=o.hue*mix(V(1.f),own,here*.8f);o.light=o.light*(1.f-dim*here)*(1.f/(1.f-dim*region));
     const V even=mix(V(1.f),own,region*.8f);o.light=o.light*(1.f/(.30f*even.x+.59f*even.y+.11f*even.z));}      // only the light: divided colour by colour, grey stones would turn the soil pink
    for(int k=0;k<40;k++,m*=.40f){
        if(!any(width<m*.40f))break;F seen=smooth(m*.40f,m*.16f,width);const F odds=sat(1.7f*many);seen=seen*smooth(.006f,.018f,seen*odds);if(!any(seen>0.f))continue;
        const double cell=double(m);const Chip q=chip(f,solid,n,eu,ev,cell,340+k,odds,F(1.f),1.f,0.f,width,F(-9.f),.20f);F shade(0.f);
        if(any(seen*day>.02f)){const float reach=.26f;const Chip w=chip(f,solid+along*(reach*m),n,eu,ev,cell,340+k,odds,F(1.f),1.f,0.f,width,hi(q.h,0.f)+reach*rise,.20f);shade=smooth(0.f,.03f,hi(w.h,0.f)-hi(q.h,0.f)-reach*rise)*day*smooth(.02f,.06f,seen*day);}
        V tilt=q.slope;tilt=tilt*(1.f/sqrtF(1.f+.10f*dot(tilt,tilt)));const F in=q.in*seen;
        // Four kinds of rock come down one slope: the common one, a rusty, a pale and a dark one; each stone is of one kind. Fines the slope sheds stop at its upper side as pale dust; under its edge the soil stays damp and dark
        const F kind=(q.tone+.5f)*7.f,part=kind-floorF(kind);const V rock_=own*sel(part<.45f,V(1.f),sel(part<.65f,V(1.16f,.93f,.80f),sel(part<.83f,V(1.24f,1.21f,1.15f),V(.72f,.73f,.76f))));
        if(k<2&&any(seen*steep_>0.f)){const Chip u=chip(f,solid-way*(.26f*m),n,eu,ev,cell,340+k,odds,F(1.f),1.f,0.f,width,F(-9.f),.20f);const F lie_=u.in*(1.f-q.in)*seen*steep_*.55f;o.hue=mix(o.hue,V(1.14f,1.12f,1.08f),lie_);o.light=o.light*(1.f+.06f*lie_);}
        {const F damp=seen*q.skirt*(1.f-q.in)*.5f*(1.f-.5f*c.dry);o.hue=mix(o.hue,V(.80f,.76f,.72f),damp);}
        o.tilt=mix(o.tilt,tilt,in*.85f);o.hue=mix(o.hue,rock_,in*.8f);o.light=o.light*(1.f+in*.45f*q.tone);shadow=shadow*(1.f-seen*shade);dark=dark*(1.f-.26f*seen*q.skirt);
    }
    // Between the stones lies soil: crumbs the frost, roots and worms have made, single grains, dry cracks in flat hollows, dead stalks and thin roots
    const F sod_=smooth(.35f,.85f,c.sward),dry_=smooth(.35f,.75f,c.dry),ready_=earth_*(.45f+.55f*smooth(-.30f,.35f,swarm.value))*(1.f-.45f*sod_),loose_=ready_*smooth(.02f,.06f,ready_);
    // Tones of one and the same rock: fines washed into the hollows are its flour, paler; bare humps dry to a light crust; under grass the soil is dark with humus
    // Rain washes the fines downhill: on a slope they lie in the same stripes along the fall line as the loose stones (lane), on level ground in no direction
    // Iron rusts red where the ground drains and air gets in, and is washed out grey where water stands
    {const F iron=earth_*(1.f-.6f*tuft);o.hue=o.hue*mix(V(1.f),mix(V(0.994f,1.001f,1.033f),V(1.006f,0.999f,0.966f),.5f+.5f*rise_),iron);}      // measured dry soils, equal in brightness: Munsell 10YR 5/3 in the hollow, 10YR 6/4 on the rise (renotation tables, root of linear colour)
    {const auto soft=[](const F& a,const F& b,const F& x){const F t=sat((x-a)/(b-a));return t*t*(3.f-2.f*t);};const F seen(1.f),fine_=wave(.18f),blur_=.16f*(1.f-fine_),lie=.26f*rise_+.30f*lane*steep_+.42f*fine_a.value*fine_;
     const F fines=earth_*(1.f-.7f*sod_)*soft(-.16f+blur_,-.32f-blur_,lie),crust=earth_*dry_*(1.f-tuft)*soft(.10f-blur_,.30f+blur_,lie),humus=earth_*smooth(.10f,.50f,c.grass)*tuft*(1.f-.5f*dry_);
     o.hue=mix(o.hue,mix(V(1.f),own,F(.35f))*V(1.08f,1.08f,1.09f),(.55f*seen)*fines);o.hue=mix(o.hue,V(1.17f,1.14f,1.09f),(.70f*seen)*crust);o.hue=mix(o.hue,V(.70f,.66f,.60f),(.60f*seen)*humus);}
    Grain last=field_;float s_=.30f;
    if(any(loose_>.02f))for(int k=-2;k<6;k++,s_*=.42f){
        if(!any(width<s_*.42f))break;const F seen=smooth(s_*.42f,s_*.16f,width);
        const Grain q=rough(f,solid,s_,378+k);const F folded=.35f-1.3f*absF(q.value),body=mix(q.value,folded,F(.62f)),tall=(k<0?.08f:k<2?.13f:.24f)*loose_*hi(F(.10f),lo(F(2.0f),.80f+1.5f*last.value));
        const V tilt=q.grad*(tall*mix(F(1.f),sel(q.value>0.f,F(-1.3f),F(1.3f)),F(.62f)));o.tilt=o.tilt+(tilt-n*dot(n,tilt))*seen;o.light=o.light*(1.f+seen*(.10f*loose_)*body);last=q;
        if(k<0)continue;const F odds=sat(loose_*(k==0?.45f:1.f)*(.45f+.95f*hi(F(0.f),lo(F(1.f),.5f+q.value)))*(1.f-.6f*tuft*sod_)),shown=seen*smooth(.006f,.018f,seen*odds);if(!any(shown>0.f))continue;
        const Chip z=chip(f,solid,n,eu,ev,double(s_),380+k,odds,F(1.f),1.f,0.f,width,F(-9.f),.24f);F shade(0.f);
        if(any(seen*day>.02f)){const float reach=.26f;const Chip w=chip(f,solid+along*(reach*s_),n,eu,ev,double(s_),380+k,odds,F(1.f),1.f,0.f,width,hi(z.h,0.f)+reach*rise,.24f);shade=smooth(0.f,.03f,hi(w.h,0.f)-hi(z.h,0.f)-reach*rise)*day*smooth(.02f,.06f,shown*day);}
        V lean=z.slope;lean=lean*(1.f/sqrtF(1.f+.10f*dot(lean,lean)));const F in=z.in*shown;const F grain_=s_<.006f?F(.75f):F(.25f);      // crumbs are soil, the smallest pieces mostly grains of the rock
        o.tilt=mix(o.tilt,lean,in*.8f);o.hue=mix(o.hue,mix(V(1.f),own,grain_),in*.8f);o.light=o.light*(1.f+in*.5f*z.tone);shadow=shadow*(1.f-shown*shade);dark=dark*(1.f-.26f*shown*z.skirt);
    }
    // Crumbs too small for the picture: their shade, again counted from the mean
    {F left(0.f);float q=.0222f;for(int k=0;k<5;k++,q*=.42f)left=left+(1.f-smooth(q*.42f,q*.16f,width));o.light=o.light*(1.f-.006f*loose_*left)*(1.f+.030f*loose_);}
    const F cracked=earth_*dry_*(1.f-sod_)*(1.f-tuft)*smooth(.34f,.10f,S)*smooth(.05f,.15f,c.moisture)*smooth(.12f,-.50f,.40f*rise_+.35f*swarm.value);      // needs clay, which gathers where water stands, and drying; towards its edge the net thins and breaks up
    if(any((cracked>.02f)&(width<.030f))){const Seam c0=seam(f,solid+swarm.grad*.02f,.14,395);const F seen=smooth(.030f,.007f,width)*smooth(.02f,.06f,cracked),open_=sat(1.6f*cracked),wide_=hi(.006f+.042f*open_,width*10.f),kept_=smooth(-.10f,.12f,fine_a.value+.8f*open_-.28f),g0=sat(1.f-c0.gap/wide_),gap=g0*g0*(3.f-2.f*g0)*(.045f/hi(wide_,F(.045f)))*kept_;
        o.light=o.light*(1.f-.5f*seen*cracked*gap);o.tilt=o.tilt-(c0.to-n*dot(n,c0.to))*(seen*cracked*.45f*gap);}
    // thinner than a pixel a stalk is drawn as wide as one and as much paler
    if(any(width<.0150f)){const F seen=smooth(.015f,.0045f,width),fits=lo(F(26.f),.045f/hi(width,F(1.e-5f))),part_=fits*(1.f/26.f),litter=earth_*(1.f-.5f*sod_)*sat(3.f*hi(c.grass,c.sward))*hi(F(.15f),.35f+.75f*tuft+.8f*swarm.value);
        const V straw=V(pale(F(.82f),c.soil.x),pale(F(.71f),c.soil.y),pale(F(.47f),c.soil.z));
        for(int k=0;k<3;k++){const F odds=litter*(k==2?.14f:.42f+.28f*dry_),shown=seen*smooth(.006f,.018f,seen*odds);if(!any(shown>0.f))continue;const double cell=k==0?.15:k==1?.062:.31;const Chip z=chip(f,solid,n,eu,ev,cell,396+k,odds,fits,.20f,k==2?3.2f:1.8f,width);
            F shade(0.f);if(any(seen*day>.02f)){const float reach=.10f;const Chip w=chip(f,solid+along*(reach*float(cell)),n,eu,ev,cell,396+k,odds,fits,.20f,k==2?3.2f:1.8f,width);shade=smooth(0.f,.03f,hi(w.h,0.f)-hi(z.h,0.f)-reach*rise)*day*smooth(.02f,.06f,shown*day);}
            const F in=z.in*shown*part_;o.hue=mix(o.hue,k==2?V(.62f,.55f,.50f):straw,in);o.light=o.light*(1.f+in*.4f*z.tone);o.tilt=mix(o.tilt,z.slope,in*.7f);shadow=shadow*(1.f-shown*part_*shade);}
    }
    // Broken leaves and husks, 4 to 9 mm, more of them among the tufts
    if(any(width<.0060f)){F seen=smooth(.0060f,.0022f,width);const F odds=earth_*sat(2.f*hi(c.grass,c.sward))*(.18f+.40f*tuft);seen=seen*smooth(.006f,.018f,seen*odds);
        if(any(seen>0.f)){const Chip z=chip(f,solid,n,eu,ev,.021,399,odds,F(1.7f),.35f,.8f,width,F(-9.f),.16f);const F in=z.in*seen;o.hue=mix(o.hue,mix(V(1.22f,1.16f,1.02f),V(.72f,.64f,.55f),sat(z.tone*2.f+.5f)),in*.75f);o.tilt=mix(o.tilt,z.slope,in*.7f);dark=dark*(1.f-.22f*seen*z.skirt);}}
    o.light=o.light*hi(dark,F(.38f))*(1.f-.62f*(1.f-shadow));
    const F last_=smooth(14.f,9.f,width);o.light=mix(F(1.f),o.light,last_);o.hue=mix(V(1.f),o.hue,last_);o.tilt=o.tilt*last_;return o;
}
// Dead grass of a dry land is pale beige, not gold. After the plants have
// taken their part of the ground; brightness stays, only the hue moves.
inline V bleach(terrestrial::Column& c,V exposed){
    F w=.58f*smooth(.48f,.74f,c.dry)*kindWeight();const auto here_=w>0.f;
    auto keep=[&](V a,V b){return V(sel(here_,a.x,b.x),sel(here_,a.y,b.y),sel(here_,a.z,b.z));};
    if(!any(w>0.f))return exposed;
    auto pale=[&](V root,F part){V q=root*root;F y=q.x*.27f+q.y*.66f+q.z*.07f;return terrestrial::rootPower(mix(q,V(1.17f,1.f,.60f)*y,part));};
    F herb=w*sat(hi(c.sward,c.grass));
    c.herb=keep(pale(c.herb,w),c.herb);c.albedo=keep(pale(c.albedo,herb*(1.f-sat(c.crowns))),c.albedo);
    return keep(pale(exposed,herb),exposed);
}
// Contrast of the unresolved grain: full at arm's length, weak where a
// grain is smaller than a few pixels and could only be a speckle.
inline V calm(V gain,F pixel){
    // The octave filter already removes individual grains. Keep the
    // larger deposits visible at path, field and valley scales.
    return mix(gain,V(1),.25f*smooth(.11f,3.8f,pixel));
}
}
// put-life.py
// put-alone.py
// put-wallface.py
// put-layers.py
