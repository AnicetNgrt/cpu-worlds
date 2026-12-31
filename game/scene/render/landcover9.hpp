#pragma once
// Included after bankcoat.hpp inside peri::geo. PERI_GROUND_UNITS=1.
// The regional maps say HOW MUCH rock, soil, herb and snow a stretch of
// land carries. This says WHERE it lies: rock where the slope sheds its
// soil, scree below it, herb on sheltered and moist ground, snow by
// height, side and steepness. Every pattern is fixed to the planet; what
// a pixel cannot resolve returns to the share of the map, so the same
// land has the same colour near and far.
namespace landcover9 {
using landcover::on;
inline F step(F t,F at,F width){return ease(sat((t-at)/(2.f*width)+.5f));}
inline F grade(F t,float a,float b){return smooth(a,b,t);}
// Smooth noise in -1..1 about metres long, fixed to the planet.
struct Grain {F value;V grad;};
// One thread-local record per slot. The frame may be rebuilt at the same
// address, so compare all coordinates and the actual wavelength and seed.
namespace fabric {
struct alignas(64) Entry {
    double origin[3],length;
    float shift[3],inv;
    uint32_t seed;
    int salt;
    bool valid;
    float i,j,k;
    float a,c,e,g,bx,dx,fx,hx;
};
inline thread_local Entry slots[64];
template<bool slope,class Fr> inline Grain surface(const Fr& f,V p,double metres,int salt){
    constexpr uint32_t X=0x1f123bb5u,Y=0x5a3b9c71u,Z=0x2c8f1d49u;
    const auto& xyz=f.crust.xyz;
    auto& q=slots[uint32_t(salt)&63];
    if(q.salt!=salt||q.length!=metres||q.origin[0]!=xyz[0]||q.origin[1]!=xyz[1]||q.origin[2]!=xyz[2]){
        q.valid=false;q.salt=salt;q.length=metres;q.inv=float(1./metres);
        q.seed=uint32_t(salt)*0x3d4d51cbu;
        const uint32_t pitch[]={X,Y,Z};
        for(int k=0;k<3;k++){
            q.origin[k]=xyz[k];
            const double o=xyz[k]/metres,whole=std::floor(o);
            q.shift[k]=float(o-whole);
            q.seed+=uint32_t(int64_t(whole)&0xfffffff)*pitch[k];
        }
    }
    const F U=p.x*q.inv+q.shift[0],Vv=p.y*q.inv+q.shift[1],W=p.z*q.inv+q.shift[2];
    F x=U-q.i,y=Vv-q.j,z=W-q.k;
    F a,c,e,g,bx,dx,fx,hx;
    if(q.valid && all((x>0.f)&(y>0.f)&(z>0.f)&(x<1.f)&(y<1.f)&(z<1.f))){
        a=q.a;c=q.c;e=q.e;g=q.g;bx=q.bx;dx=q.dx;fx=q.fx;hx=q.hx;
    }else{
        F i=floorF(U),j=floorF(Vv),k=floorF(W);
        x=U-i;y=Vv-j;z=W-k;
        I t=addi(addi(muli(toI(i),X),muli(toI(j),Y)),addi(muli(toI(k),Z),ivec(int32_t(q.seed))));
        auto corner=[&](uint32_t step){
            I h=addi(t,ivec(int32_t(step)));
            h=muli(addi(h,shr(h,15)),0x5bd1e995);h=muli(addi(h,shr(h,13)),0x2545f491);
            return toF(shr(h,12))*(2.f/1048575.f)-1.f;
        };
        a=corner(0);c=corner(Y);e=corner(Z);g=corner(Y+Z);
        bx=corner(X)-a;dx=corner(X+Y)-c;fx=corner(X+Z)-e;hx=corner(X+Y+Z)-g;
        q.i=i.v[0];q.j=j.v[0];q.k=k.v[0];
        q.a=a.v[0];q.c=c.v[0];q.e=e.v[0];q.g=g.v[0];
        q.bx=bx.v[0];q.dx=dx.v[0];q.fx=fx.v[0];q.hx=hx.v[0];q.valid=true;
    }
    const F u=ease(x),v=ease(y),w=ease(z);
    F x0=a+bx*u,x1=c+dx*u,x2=e+fx*u,x3=g+hx*u,y0=mix(x0,x1,v),y1=mix(x2,x3,v);
    if constexpr(slope){
        const F du=6.f*x*(1.f-x),dv=6.f*y*(1.f-y),dw=6.f*z*(1.f-z);
        V grad(mix(mix(bx,dx,v),mix(fx,hx,v),w)*du,mix(x1-x0,x3-x2,w)*dv,(y1-y0)*dw);
        return {mix(y0,y1,w),grad};
    }else return {mix(y0,y1,w),V(0)};
}
}
template<class Fr> inline F field(const Fr& f,V p,double metres,int salt,F footprint){
    F seen=smooth(float(metres)*.5f,float(metres)*.12f,footprint);
    if(!any(seen>0.f))return F(0.f);
    return fabric::surface<false>(f,p,metres,salt).value*seen*1.7f;
}
// Beds of unequal hardness along a height, each about metres thick.
inline F beds(F z,float metres,int salt,F extent){
    F seen=smooth(metres*.7f,metres*.15f,extent);
    F q=z*(1.f/metres),i=floorF(q),t=q-i;I n=toI(i);
    auto one=[&](int k){I h=addi(muli(addi(n,ivec(k)),0x1f123bb5),ivec(salt*0x3d4d51cb));h=muli(addi(h,shr(h,15)),0x5bd1e995);h=addi(h,shr(h,13));return toF(shr(muli(h,0x2545f491),12))*(2.f/1048575.f)-1.f;};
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
    I h=addi(muli(addi(toI(i),ivec(int(int64_t(whole)&0xfffffff))),0x1f123bb5),ivec(salt*0x3d4d51cb));h=muli(addi(h,shr(h,15)),0x5bd1e995);h=addi(h,shr(h,13));
    F open=toF(shr(muli(h,0x2545f491),12))*(1.f/1048575.f);
    return smooth(.035f,.008f,absF(t-.25f-.5f*open))*mask(F(1.f),open>.45f)*seen;
}
// Upright blocks between parallel planes: the open joint between them (gap) and one number in -1..1 for each block (own).
struct Block {F gap,own,flank;};
inline Block block(const Frame& f,V p,const double (&d)[3],double metres,int salt,F footprint,F open){
    F seen=smooth(float(metres)*.25f,float(metres)*.06f,footprint);
    if(!any(seen>0.f))return {F(0.f),F(0.f),F(0.f)};
    const double b=(f.crust.xyz[0]*d[0]+f.crust.xyz[1]*d[1]+f.crust.xyz[2]*d[2])/metres,whole=std::floor(b);
    F x=(p.x*float(d[0])+p.y*float(d[1])+p.z*float(d[2]))*float(1./metres)+F(float(b-whole)),i=floorF(x),t=x-i;
    auto draw=[&](I k,int more){I h=addi(muli(addi(k,ivec(int(int64_t(whole)&0xfffffff))),0x1f123bb5),ivec((salt+more)*0x3d4d51cb));h=muli(addi(h,shr(h,15)),0x5bd1e995);h=addi(h,shr(h,13));return toF(shr(muli(h,0x2545f491),12))*(1.f/1048575.f);};
    const F at=draw(toI(i),0),plane=.2f+.6f*at,past=mask(F(1.f),t>plane);
    const F w=float(.016+.012/(metres+.4))*(.35f+1.9f*sq(draw(toI(i),2100)))*open,off=t-plane,there=mask(F(1.f),draw(toI(i),700)>.50f)*smooth(float(metres)*.10f,float(metres)*.03f,footprint);
    const F gap=ease(sat((w*1.9f-absF(off))/(w*1.6f+1.e-5f)))*there;
    return {gap,(2.f*draw(toI(i+past),1400)-1.f)*seen,gap*lo(F(1.f),hi(F(-1.f),off/(w+1.e-5f)))};
}
// A share of the ground becomes areas with an edge. The noise is brought
// to an even spread first, so that the areas add up to the share again.
inline F areas(F share,F noise,F seen){
    F even=sat(.5f+noise*(.72f-.18f*sq(noise)));
    F edge=ease(sat((share-even)*5.f+.5f));
    return mix(share,sat(edge),seen*smooth(0.f,.06f,share)*smooth(1.f,.94f,share));
}
// Layers a landform has cut itself (canyon, mesa, terrace), all averaged
// over the pixel: weight 0..1, number of the layer, place in it (0 foot,
// 1 top), hardness 0..1, and the shares of cliff, bench and scree.
// The country around a point, from the direction alone: also right where a stored column is read back.
inline earth9::Spot<F> country(V n,F dry){
    const auto b=province::district7302(n);earth9::Spot<F> s;s.metres=b.elevation;s.relief=smooth(.058f,.55f,b.relief);s.dry=dry;
    s.celsius=ecology::temperature(biosphere::latitude(n),b.elevation)+2.7f*(b.rain-.5f);return s;
}
inline V rgb(const earth9::Rgb<F>& c){return V(c.x,c.y,c.z);}
// The colour of one layer by its number alone. e = the ground of the region: then the canyon country takes its rock from there.
inline V layerColour(F layer,F strong,F red200,F grey200,const earth9::Ground<F>* e=nullptr){
    alignas(64) static const float cr[16]={0.470f,0.740f,0.500f,0.560f,0.640f,0.420f,0.500f,0.780f,0.610f,0.540f,0.530f,0.720f,0.550f,0.760f,0.450f,0.470f},cg[16]={0.315f,0.670f,0.475f,0.365f,0.530f,0.310f,0.435f,0.720f,0.470f,0.350f,0.500f,0.650f,0.410f,0.690f,0.320f,0.315f},cb[16]={0.240f,0.540f,0.400f,0.270f,0.400f,0.250f,0.420f,0.600f,0.370f,0.265f,0.450f,0.530f,0.310f,0.560f,0.260f,0.240f};
    const I k=toI(hi(F(0.f),lo(F(15.f),layer)));(void)strong;
    V c(ranges::Origin::table(cr,k),ranges::Origin::table(cg,k),ranges::Origin::table(cb,k));
    c=mix(c,V(.540f,.370f,.285f),.30f*sat(red200));c=mix(c,V(.700f,.610f,.480f),.24f*sat(-red200));c=mix(c,V(.500f,.450f,.430f),.24f*sat(grey200));
    if(e)c=mix(c,mix(rgb(e->rock2),rgb(e->rock),F(.5f)),F(.20f));
    return c;
}
using Strata=landcover::Strata;
inline V apply(terrestrial::Column& c,V exposed,const Frame& f,const Surface& s,V n,F h,V p,F footprint,const Strata* cut=nullptr){
    F land=smooth(7793.f,7815.f,h)*(1.f-sat(s.riverWet+.45f*s.riverCover));
    if(cut&&!on())land=land*cut->weight;
    if(!any(land>0.f))return exposed;
    const auto before=c;
    const F open_=before.soilCover+before.grass+before.rock+1e-3f;const V around=(before.soil*(before.soilCover+1e-3f)+before.herb*before.grass+before.bedrock*before.rock)*(1.f/open_);
    // slope: what the pixel resolves plus the spread it does not
    V g=s.bedGradient-n*dot(n,s.bedGradient);
    F S=sqrtF(dot(g,g)+.25f*s.slopeVariance),loose=sqrtF(.0144f+.35f*s.slopeVariance);
    if(cut&&!on())land=land*(.35f+.65f*smooth(.06f,.30f,S));
    F n24=field(f,p,24000.,1,footprint),n9=field(f,p,8700.,2,footprint),n3=field(f,p,2900.,3,footprint),n1=field(f,p,910.,4,footprint);
    V solid=p+n*(s.raw-f.low);
    F n03=field(f,solid,270.,5,footprint),n01=field(f,solid,76.,6,footprint);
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
    // cold by true height, not by the height of the coarse map
    F lapse=-.00553f*rel,T=c.temperature+lapse;
    F hold=1.f-step(S,F(.95f)+.20f*n1+.16f*n03+.12f*n01,loose+.44f);
    F frost=sat(c.frost+(smooth(1.f,-6.f,T+2.2f*sunny+1.6f*n1+1.5f*n03+1.3f*n01)-smooth(1.f,-6.f,c.temperature))*(.45f+.55f*c.moisture))*hold;
    F alpine=smooth(4.f,-4.f,T);
    // rock: steep faces, and the share of the map as outcrops on crests
    F shed=F(.80f)+.28f*wet-.16f*alpine-.07f*n1-.06f*n03;
    F face=step(S,shed,loose+.13f);
    F share=sat(c.rock*(.35f+.75f*crest+.35f*dryness)*(1.f-.85f*valley)*(1.f-.55f*sat(c.grass*1.3f)));
    F patch=.45f*n1+.55f*n03+.42f*n01;
    F arid=smooth(.40f,.66f,c.dry)*smooth(7.f,14.f,T),plain=smooth(.21f,.07f,S);
    F tilt=strata(f,p,h)+4.f*n03;
    F extent=footprint*lo(F(1.f),S+.05f);
    F bed130=beds(tilt,130.f,11,extent),bed37=beds(tilt,37.f,12,extent),bed9=beds(tilt,9.f,13,extent);
    F bed=.62f*bed130+.5f*bed37+.32f*bed9;
    F bare=hi(face,areas(share,patch,seen));
    // where no soil forms the hard beds come out as ledges along the slope, long before it is a wall
    F ledge=arid*smooth(.09f,.26f,S)*smooth(.10f,.42f,bed37+.45f*bed130+.25f*bed9+.18f*n01)*(1.f-.8f*valley);
    bare=hi(bare,.92f*ledge);
    F scree=step(S,shed-.20f,loose)*(1.f-face)*sat(.25f+.9f*dryness+.6f*alpine);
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
    F grass=rest*areas(green,.50f*n3+.45f*n1+.42f*n03+.25f*n01,seen);
    // rock and soil of this country, for this very spot (earth.hpp)
    auto spot=country(n,dryness);spot.slope=S;
    spot.hollow=valley-crest;spot.sunny=sunny;spot.wet=sat(.8f*s.riverCover);spot.fringe=.6f*n3+.4f*n1;
    const auto here=earth9::ground<F>(n.x,n.y,n.z,spot);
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
        const V soil=(on()?rgb(here.soil):around)*V(1.f/.585f,1.f/.481f,1.f/.391f);
        own=own*mix(V(1.f),V(lo(F(1.45f),hi(F(.45f),soil.x)),lo(F(1.45f),hi(F(.45f),soil.y)),lo(F(1.45f),hi(F(.45f),soil.z))),mix(F(.92f),F(.50f),smooth(.35f,1.f,cut->weight)));
        stone=mix(stone,own,cut->weight);
    }
    F mossy=here.moss*sat(.45f+.6f*n01+.4f*n03)*(1.f-.75f*face);
    V rockColour=mix(stone*(1.f+.05f*n03+.05f*n01),rgb(earth9::lichen(dryness)),mossy);
    V earth=rgb(here.soil)*(1.f+.08f*n9+.09f*n3*seen+.08f*n1+.06f*n03);
    if(cut&&!on()){      // the land outside still wears the planet's own colours: the loose ground in here starts from them too
        const V own=rgb(here.soil),q=V(around.x/hi(F(.05f),own.x),around.y/hi(F(.05f),own.y),around.z/hi(F(.05f),own.z));
        earth=earth*mix(V(1.f),V(lo(F(1.6f),hi(F(.5f),q.x)),lo(F(1.6f),hi(F(.5f),q.y)),lo(F(1.6f),hi(F(.5f),q.z))),mix(F(1.f),F(.70f),smooth(.35f,1.f,cut->weight)));
    }
    V broke=rgb(here.scree);if(cut)broke=mix(broke,stone*1.04f,cut->weight);
    earth=mix(earth,broke*(1.f+.07f*n01),.88f*scree);
    earth=mix(earth,rgb(here.sand)*(1.f+.05f*n1),.90f*silt);
    // stones that lie bare for long get a dark crust of iron and manganese, whatever they are made of
    V crust=mix(mix(broke,rockColour,.5f),V(.345f,.275f,.235f),.52f*smooth(.55f,.8f,c.dry));
    earth=mix(earth,crust*(.96f+.08f*n1+.05f*n03),.86f*gravel);
    earth=mix(earth,rgb(here.sand)*(1.02f+.05f*n3+.04f*n1),.88f*sheet);
    earth=mix(earth,V(.845f,.825f,.775f)*(1.f+.04f*n01),.85f*salt);
    earth=mix(earth,broke*(1.05f+.07f*n03+.05f*n01),.80f*fan);
    // herb from straw to deep green with the water of this very spot
    V straw=V(.565f,.530f,.375f),lush=V(.270f,.385f,.165f);
    F fresh=hi(smooth(.22f,.78f,wet+.09f*n1+.07f*n03),.85f*riparian);
    V herb=mix(c.herb,mix(straw,lush,fresh),.62f*(1.f-.55f*smooth(.90f,1.02f,c.herb.y/hi(.01f,c.herb.x))))*(1.f+.10f*n9+.09f*n3);
    c.frost=mix(before.frost,frost,land);c.trees=mix(before.trees,trees,land);
    c.rock=mix(before.rock,rock,land);c.grass=mix(before.grass,grass,land);
    c.soilCover=hi(0.f,1.f-c.frost-c.trees-c.rock-c.grass);c.cover=c.grass+c.trees;
    c.bedrock=mix(before.bedrock,rockColour,land);c.soil=mix(before.soil,earth,land);c.herb=mix(before.herb,herb,land);
    c.dry=mix(before.dry,dryness,land);
    c.crowns=c.crowns*sat(c.trees/hi(.0001f,before.trees));
    V floorNow=terrestrial::floorPower(c);
    c.albedo=mix(before.albedo,terrestrial::rootPower(mix(floorNow,c.foliage*c.foliage,c.crowns)),land);
    return mix(exposed,terrestrial::rootPower(floorNow),land);
}
// Relief of broken rock and loose stones, 60 m down to 12 cm, each size as
// soon as a pixel can show it. Cracks are creases between blocks, stones
// are separate humps on scree and on dry ground. Returns the tilt of the
// surface and a change of brightness.
struct Broken {V tilt=V(0.f);F light=F(1.f);};
// The same patterns on axes of the bedding: two level ones and the vertical, in which the rock changes faster.
struct Bed {struct {double xyz[3];} crust;V a,b,u;float quick;V in(V p) const {return V(dot(a,p),dot(b,p),dot(u,p)*quick);}V out(V g) const {return a*g.x+b*g.y+u*(g.z*quick);}};
template<class Fr> inline Grain hump(const Fr& f,V p,double metres,int salt){
    return fabric::surface<true>(f,p,metres,salt);
}
// The same lumps in bedded rock: two neighbouring layers are two different level patterns, each with its own shift; between them the value runs over smoothly.
inline Grain bedHump(const Bed& f,V p,double metres,int phase){
    const float inv=float(1./metres);const F at[3]={p.x,p.y,p.z};F x[3];int base[3];
    for(int k=0;k<3;k++){const double o=f.crust.xyz[k]/metres,whole=std::floor(o);base[k]=int(int64_t(whole)&0xfffffff);x[k]=at[k]*inv+F(float(o-whole));}
    const F floor=floorF(x[2]),t=x[2]-floor,w=ease(t),dw=6.f*t*(1.f-t);const I iz=addi(toI(floor),ivec(base[2]));
    auto unit=[](I h){return toF(shr(h,12))*(1.f/1048575.f);};
    auto stir=[](I h){h=muli(addi(h,shr(h,15)),0x5bd1e995);return muli(addi(h,shr(h,13)),0x2545f491);};
    auto layer=[&](int up){
        const I own=addi(muli(addi(iz,ivec(up)),0x2c8f1d49),ivec(phase));
        const F a=x[0]+7.f*unit(stir(addi(own,ivec(0x51ab3)))),b=x[1]+7.f*unit(stir(addi(own,ivec(0x7c1d5)))),fa=floorF(a),fb=floorF(b),s=a-fa,r=b-fb,u=ease(s),v=ease(r);
        const I ix=addi(toI(fa),ivec(base[0])),iy=addi(toI(fb),ivec(base[1]));
        auto corner=[&](int i,int j){return unit(stir(addi(addi(muli(addi(ix,ivec(i)),0x1f123bb5),muli(addi(iy,ivec(j)),0x5a3b9c71)),own)))*2.f-1.f;};
        const F c0=corner(0,0),c1=corner(1,0),c2=corner(0,1),c3=corner(1,1),low=mix(c0,c1,u),high=mix(c2,c3,u);
        return V(mix(low,high,v),mix(c1-c0,c3-c2,v)*(6.f*s*(1.f-s)),(high-low)*(6.f*r*(1.f-r)));
    };
    const V lower=layer(0),upper=layer(1);
    return {mix(lower.x,upper.x,w),V(mix(lower.y,upper.y,w),mix(lower.z,upper.z,w),(upper.x-lower.x)*dw)};
}
inline Broken broken(const Frame& f,const Surface& s,const terrestrial::Column& c,V n,V p,F width,V sun,F cut=F(0.f),F lift=F(0.f),const Bed* bed=nullptr){
    Broken o;V g=s.bedGradient-n*dot(n,s.bedGradient);F S=len(g);
    F rock=sat(c.rock),stony=sat(c.soilCover*(.12f+.5f*c.dry+smooth(.28f,.62f,S))+.25f*c.grass*smooth(.2f,.6f,S));
    F coarse(1.f),layered(.5f),sound(.6f),block(1.f);
    if(any(width<25.f)){
        const auto q=country(n,c.dry);
        F w[earth9::PROVINCES];earth9::provinces(n.x,n.y,n.z,q,w);
        coarse=layered=sound=block=F(0.f);
        for(int k=0;k<earth9::PROVINCES;k++){const auto& e=earth9::ROCK[k];coarse=coarse+w[k]*e.stones;layered=layered+w[k]*e.bedded;sound=sound+w[k]*(1.f-e.soft);block=block+w[k]*e.blockMetres;}
        stony=stony*(.25f+1.35f*coarse);
    }
    static constexpr float size[]={58.f,21.f,7.6f,2.7f,.95f,.34f,.12f};
    // solid position, so that a pattern does not run down a wall
    V solid=p+n*(s.raw-f.low+lift);
    // ledges: hard beds of uneven thickness stand out as steps on steep rock
    F wavy=field(f,solid,31.,31,width),steep=rock*smooth(.55f,1.15f,S)*(1.f-cut),down=width*lo(S+.05f,F(1.f));
    if(any(steep>.01f)){
        F z=strata(f,p,F(f.level)+(s.raw-f.low))+.8f*wavy;
        F q=.55f*beds(z,11.f,33,down)+.45f*beds(z,3.7f,34,down)+.32f*beds(z,1.3f,35,down);
        static constexpr double one[3]={.81,-.31,.50},two[3]={-.22,.85,.48};
        F gap=hi(hi(joints(f,solid,one,9.3,71,width),joints(f,solid,two,13.7,72,width)),.7f*hi(joints(f,solid,one,1.9,73,width),joints(f,solid,two,2.6,74,width)));
        F some=smooth(-.15f,.55f,field(f,solid,260.,36,width)+.35f*wavy);
        o.light=o.light*(1.f+steep*(.19f*q*some*layered-.17f*gap*smooth(-.1f,.5f,wavy)));
    }
    // the way towards the main sun along the ground, and how fast its rays rise
    const auto wall=cut>(bed?0.f:9.f);const bool some_=any(wall),every=all(wall);
    const V face=some_?sel(wall,(n-g)*(1.f/sqrtF(1.f+S*S)),n):n;const F bare=some_?sel(wall,rock*smooth(.80f,1.50f,S),F(0.f)):F(0.f);const V inbed=some_?bed->in(solid):solid;
    auto lump=[&](V at,V atbed,float m,int salt,bool horizon){
        if(!some_)return hump(f,at,m,salt);
        // Reproduce .197's visible rock and its separate horizon sample.
        // Its compiler fixed the primary phase at INT32_MAX but wrapped
        // the horizon phase per octave. Define both without signed overflow.
        const int phase=horizon?int(uint32_t(salt)*0x3d4d51cbu):0x7fffffff;
        Grain r=bedHump(*bed,atbed,m,phase);
        // blocks: the noise folded at zero, a crease between two lumps
        const F side=sel(r.value>0.f,F(1.f),F(-1.f));const V bent=bed->out(r.grad);
        const F fracture=bare*(m<.5f?.57f:m<1.f?.24f:0.f);
        r.value=mix(r.value,1.7f*absF(r.value)-.55f,fracture);
        r.grad=bent*mix(F(1.f),1.7f*side,fracture);
        if(every)return r;
        const Grain old=hump(f,at,m,salt);return Grain{sel(wall,r.value,old.value),sel(wall,r.grad,old.grad)};
    };
    F mu=dot(face,sun);V along=sun-face*mu;F flat=sqrtF(dot(along,along)+1.e-6f);along=along*(1.f/flat);
    F rise=hi(mu,.02f)/flat,day=smooth(.0f,.06f,mu);
    F present=smooth(.02f,.16f,stony),start=mix(F(.58f),F(.14f),sat(stony));
    for(int k=0;k<7;k++){
        const float m=size[k];F seen=smooth(m*.45f,m*.12f,width);
        if(!any((seen>0.f)&(rock+stony>.01f)))continue;
        Grain q=lump(solid,inbed,m,40+k,false);
        // broken rock is roughest at the size of its own blocks, clay and loess stay smooth
        F own=(.30f+.70f*sound)*(m<1.2f?.55f+.45f*sound:1.f)*(.70f+.75f*smooth(.30f,.95f,lo(m/block,block/m)));
        F tall=rock*.34f*own,stand=k>=2?present*.36f:F(0.f);              // heights as shares of the size
        F u=sat((q.value-start)*(1.f/.24f)),stone=ease(u);
        V tilt=q.grad*(tall+stand*(6.f/.24f)*u*(1.f-u));
        tilt=tilt*(1.f/sqrtF(1.f+.22f*dot(tilt,tilt)));                    // no flank steeper than about 65 degrees
        o.tilt=o.tilt+(tilt-face*dot(face,tilt))*seen;
        F shade(0.f);
        if(k&&any((seen*day>.02f)&(tall+stand>.02f))){
            const float reach=.42f;const V ahead=along*(reach*m);Grain w=lump(solid+ahead,some_?inbed+bed->in(ahead):inbed,m,40+k,true);
            F over=(w.value-q.value)*tall+stand*(ease(sat((w.value-start)*(1.f/.24f)))-stone)-reach*rise;
            shade=smooth(.0f,.09f,over)*day;
        }
        F tone=1.f+rock*(.10f*q.value)+present*(k>=2?.10f:0.f)*(stone-.2f);
        o.light=o.light*(1.f+seen*(tone*(1.f-.58f*shade)-1.f));
    }
    return o;
}
// Dead grass of a dry land is pale beige, not gold. After the plants have
// taken their part of the ground; brightness stays, only the hue moves.
inline V bleach(terrestrial::Column& c,V exposed){
    F w=.58f*smooth(.48f,.74f,c.dry);
    if(!any(w>0.f))return exposed;
    auto pale=[&](V root,F part){V q=root*root;F y=q.x*.27f+q.y*.66f+q.z*.07f;return terrestrial::rootPower(mix(q,V(1.17f,1.f,.60f)*y,part));};
    F herb=w*sat(hi(c.sward,c.grass));
    c.herb=pale(c.herb,w);c.albedo=pale(c.albedo,herb*(1.f-sat(c.crowns)));
    return pale(exposed,herb);
}
// Contrast of the unresolved grain: full at arm's length, weak where a
// grain is smaller than a few pixels and could only be a speckle.
inline V calm(V gain,F pixel){return mix(gain,V(1),.68f*smooth(.02f,.6f,pixel));}
}
// put-life.py
// put-alone.py
// put-wallface.py
// put-layers.py
