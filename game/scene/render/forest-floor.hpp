#pragma once
// Included after the rock and surface model.
// fallen leaves lie deep in hollows and thin on rises and slopes, between them damp earth, moss where it stays moist, dark wet
// ground in the lowest hollows. How much of each follows from the column (trees, moisture, warmth) and from the shape of the
// ground itself. Every leaf is one flake fixed to the planet; what a pixel cannot resolve becomes the average of the same flakes.
namespace forestFloor {
// 0 open land, 1 closed canopy. Ground, plants and fallen wood all ask this one number.
inline F shade(const terrestrial::Column& c){
    return smooth(.13f,.43f,c.trees)*sat(1.f-1.3f*c.frost)*(1.f-smooth(.35f,.85f,c.rock));
}
// Soil fraction between independent objects.
inline thread_local F herbs;
// Share of the turf of a warm coast, 0 to 1: the same functions of the place as Garden::seedbed() has.
inline F coastTurf(const Frame& f,const Intersection& hit,const terrestrial::Column& c,F h,F width){
    if(!warmcoast::on())return F(0.f);
    const F latitude2=sq(biosphere::latitude(hit.up)),above=h-7790.f;
    const F air=mask(community::seaAir(latitude2,above),(hit.field.islet<1.f)&(h>7776.f));
    if(!any(air>0.f))return F(0.f);
    const F lush=(1.f-landplants::inside(hit.up))*air*community::coastal(sat(c.grass+c.trees*cover::undergrowth))*community::unsalted(above,hit.field.riverCover)*
        (1.f-community::parched(biosphere::seasonal()?ecology::drought(c.guilds):c.dry));
    const F sandy=(1.f-hit.field.coast)*community::sandy(latitude2,above,hit.field.riverCover);
    return community::ramp(lush*1.25f)*community::turfed(sandy,community::lump(f.crust.xyz,hit.dp,width))*(1.f-hit.field.beachSand());
}
// The kept grass between the houses of a town, as the seeds have it: no sand patches in it.
inline F townTurf(const Frame& f,const Intersection& hit,F h){
    const F town=turf::settled(f.id,hit.up);
    if(!any(town>0.f))return F(0.f);
    const auto guilds=ecology::region(hit.up);      // a column from the archive may carry none
    return community::ramp(1.25f*town*community::watered(h-7790.f,hit.field.riverCover,town)*
        community::lawn(guilds.shrubs()+.34f*guilds.tree(),biosphere::seasonal()?ecology::drought(guilds):F(.5f)));
}
struct Flakes {F cover=F(0.f),kind=F(0.f),light=F(0.f);V tilt=V(0.f);};
// Leaves about .6 metres of a cell long. present: chance that a cell holds one. Of several that overlap the uppermost is seen.
inline Flakes flakes(const Frame& f,V p,V up,double metres,int salt,F present,F slender,F width){
    Flakes o;const float inv=float(1./metres);
    // the plane most nearly level here carries the chart
    const F ax=absF(up.x),ay=absF(up.y),az=absF(up.z);const auto onX=(ax>ay)&(ax>az);const auto onY=ay>az;
    F part[3];I cell[3];const F at[3]={p.x,p.y,p.z};
    for(int k=0;k<3;k++){
        const double b=f.crust.xyz[k]/metres,whole=std::floor(b);const F x=at[k]*inv+F(float(b-whole)),i=floorF(x);
        part[k]=x-i;cell[k]=addi(toI(i),ivec(int(int64_t(whole)&0xfffffff)));
    }
    const F u=sel(onX,part[1],sel(onY,part[2],part[0])),v=sel(onX,part[2],sel(onY,part[0],part[1]));
    const F side=sel(onX,F(1.f),sel(onY,F(2.f),F(3.f)));
    auto key=[&](int a,int b){
        auto one=[&](int i,int j,int s){return hash(addi(addi(muli(addi(cell[i],ivec(a)),0x1f123bb5),muli(addi(cell[j],ivec(b)),0x5a3b9c71)),ivec((salt*4+s)*0x3d4d51cb)));};
        const F x=toF(one(1,2,1)),y=toF(one(2,0,2)),z=toF(one(0,1,3));
        return sel(onX,x,sel(onY,y,z))*0x1p-31f;                    // -1..1
    };
    auto again=[](F r,float by){const F q=r*by;return 2.f*(q-floorF(q))-1.f;};
    const F blur=hi(F(.02f),width*(.6f*inv));F top(-2.f),du(0.f),dv(0.f);
    for(int j=0;j<4;j++){
        const int a=j&1,b=j>>1;const F r=key(a,b),r1=again(r,37.17f),r2=again(r,91.73f),r3=again(r,213.4f),r4=again(r,449.9f);
        const F x=u-float(a)-.21f*r1,y=v-float(b)-.21f*r2,turn=3.14159f*r3;
        const F cx=sine(turn+1.570796f),sx=sine(turn),reach=.44f+.13f*r4;
        const F along=(x*cx+y*sx)/reach,off=y*cx-x*sx-.10f*r1*(along*along-.4f);
        const F half=reach*slender*(.80f+.25f*r2)*sat(1.f-along*along)*(1.f-.30f*along);
        const F in=sat(.5f+(half-absF(off))/(2.f*blur))*mask(F(1.f),absF(along)<1.f);
        const auto over=(in>.02f)&(.5f+.5f*r<present)&(r4+.3f*in>top);
        o.cover=sel(over,in,o.cover);o.kind=sel(over,r2,o.kind);top=sel(over,r4+.3f*in,top);
        // a dry leaf is a shallow trough with a rib; one side is turned to the light
        const F bend=off/hi(half,F(.03f));o.light=sel(over,.16f*r3-.22f*smooth(.10f,.0f,absF(bend))*in,o.light);
        du=sel(over,-sx*bend*.42f+cx*.20f*r1,du);dv=sel(over,cx*bend*.42f+sx*.20f*r1,dv);
    }
    const V tilt=V(sel(onX,F(0.f),sel(onY,dv,du)),sel(onX,du,sel(onY,F(0.f),dv)),sel(onX,dv,sel(onY,du,F(0.f))));
    o.tilt=(tilt-up*dot(up,tilt))*o.cover;
    return o;
}
// Area the same flakes cover on average.
inline F covered(F present,F slender){
    F q=present*slender*.52f,k=1.f-.25f*q;k=k*k;return 1.f-k*k;
}
// What the forest floor is like at a spot: one answer for the ground and for every plant that roots in it.
// p: metres from the frame's origin (hit.dp, or the root of a plant); S: slope of the bed without the small folds, len of its
// gradient along the ground; fold: height of the small folds (hit.field.foldRise, 0 if unknown); wet: 0..1; width: metres of a pixel, 0 = everything.
struct Spot {F wide,stand,n19,n7,n2,n1,n03,n01,low,steep,moist,depth;};
inline Spot spot(const Frame& f,V p,const terrestrial::Column& c,F S,F fold,F wet,F width){
    auto n=[&](double m,int salt){return landcover::field(f,p,m,salt,width);};
    Spot o;o.wide=n(410.,201);o.stand=n(67.,202);o.n19=n(19.,203);o.n7=n(7.3,204);o.n2=n(2.6,205);o.n1=n(.94,206);o.n03=n(.33,207);o.n01=n(.12,208);
    // The small folds of the ground say where a hollow is; the larger ones only move the line.
    const F fine=smooth(9.f,2.f,width);o.low=sat(.46f-5.5f*fold*fine+.22f*o.n19+.24f*o.n7+.17f*o.n2+.07f*o.n1);
    o.steep=smooth(.12f,.62f,S);o.moist=sat(c.moisture*1.15f-.35f*c.dry+.16f*o.wide+.14f*o.stand+.3f*wet);
    // Depth of the leaves, 0 none to 1 closed: they slide off slopes and rises and gather below.
    o.depth=sat(.12f+.95f*o.low-.24f*o.steep+.20f*o.stand+.13f*o.n2+.10f*o.n1);
    return o;
}
// Share of the meadow left at that spot; under: shade(c), less where no floor is laid. It thins out over the width of its own groups and breaks up into tufts close by; a narrow half-covered rim would be drawn as a line.
inline F meadow(const Spot& o,F under,F trees,F width){
    return landcover::density(1.f-under*sat(.70f+.23f*smooth(.53f,.80f,trees)-.20f*o.moist+.16f*o.depth),.38f*o.n19+.38f*o.n7+.34f*o.n2+.34f*o.n1+.34f*o.n03+.26f*o.n01,smooth(9.f,2.f,width));
}
inline void lay(const Frame& f,const Intersection& hit,const terrestrial::Column& c,F pixel,F footprint,F h,F resolved,F roots,F shore,
                F wet,V& receiver,seedbedLight::Patch& film){
    herbs=F(1.f);
    const V grade=hit.field.bedGradient-hit.field.foldTilt;const F S=len(grade-hit.up*dot(hit.up,grade));
    const F under=mask(shade(c)*smooth(1.25f,.75f,S)*smooth(7790.5f,7793.5f,h)*smooth(.4f,.05f,hit.field.riverWet),resolved>0.f);
    if(!any(under>0.f))return;
    const F width=sqrtF(hi(1.e-10f,pixel*footprint));const V p=hit.dp;
    const F across=lo(width,sqrtF(width*hi(1.e-5f,pixel)));
    const Spot o=spot(f,p,c,S,hit.field.foldRise,wet,width);
    const F wide=o.wide,stand=o.stand,n7=o.n7,n2=o.n2,n1=o.n1,n03=o.n03,n01=o.n01,low=o.low,steep=o.steep,moist=o.moist,depth=o.depth;
    // A cold grove can be broadleaf. Retain the climate estimate for the
    // other trees and use the canopy's seed rain at this patch of soil.
    F needle=smooth(10.f,2.f,c.temperature+2.5f*stand);
    if(birch::on()&&any((under>0.f)&(needle>0.f))){
        const F climate=biome::suitability(hit.up,h-7790.f).birch;
        if(any((under>0.f)&(needle>0.f)&(climate>.10f))){
            const F a=smooth(1.1f*float(birch::wide),.25f*float(birch::wide),width);
            const F b=smooth(1.1f*float(birch::narrow),.25f*float(birch::narrow),width);
            const F wideRain=a*seedFront::rain(f,p,birch::wide,birch::saltWide);
            const F narrowRain=b*seedFront::rain(f,p,birch::narrow,birch::saltNarrow);
            const F fewer=newland::shelter.lands.empty()?F(0.f):.50f*newland::iced(hit.up);
            needle=needle*(1.f-birch::grove(climate,wideRain,narrowRain,.80f*(1.f-a)+.52f*(1.f-b),fewer));
        }
    }
    const F soaked=smooth(.42f,.85f,moist)*smooth(.58f,1.02f,low+.10f*n1+.05f*n03)*smooth(.30f,.08f,S);
    const F mossy=smooth(.36f,.72f,moist)*landcover::areas(sat(.30f+.25f*stand-.35f*steep),.55f*n7+.50f*n2+.35f*n1+.20f*n03,smooth(4.f,.8f,width))*(1.f-.6f*depth)*(1.f-soaked);
    // Colours are linear. Leaves rot from tan over brown to nearly black, sooner where it is wet.
    const F rot=sat(.38f+.55f*moist+.25f*low-.08f*c.dry);
    const V tan(.262f,.178f,.096f),brown(.225f,.150f,.086f),black(.108f,.080f,.053f),green(.120f,.132f,.045f),rust(.205f,.105f,.048f);
    V leaf=mix(mix(tan,brown,smooth(0.f,.55f,rot)),black,.45f*smooth(.60f,1.05f,rot));
    leaf=mix(leaf,rust,sat(.55f*needle+.12f*wide));leaf=mix(leaf,c.foliage*c.foliage*V(1.10f,.80f,.55f),.10f);
    const V soil=c.soil*c.soil;
    V earth=mix(soil,V(.130f,.098f,.068f),.55f)*(.80f-.22f*moist)*(1.f+.12f*n2+.16f*n1+.24f*n03+.24f*n01);
    const V moss=mix(V(.052f,.088f,.030f),V(.105f,.135f,.045f),sat(.45f+.3f*n1+.3f*n03));
    V rho=mix(earth,moss*(1.f+.18f*n03+.16f*n01),.88f*mossy);V tilt(0.f);
    // Crumbs and torn bits first, then small leaves, then large ones on top.
    const struct {float metres,chance,thin;int salt;} size[4]={{.030f,.95f,.62f,311},{.053f,.92f,.52f,312},{.083f,.80f,.46f,314},{.145f,.22f,.36f,313}};
    for(int k=0;k<4;k++){
        const auto& z=size[k];const F present=sat(z.chance*smooth(k?.10f:.0f,k?.80f:.62f,depth+.12f*n1+.10f*steep)*(1.f-.55f*mossy)*(k?1.f-.75f*needle:F(1.f)));
        const F slender=z.thin*(1.f-.62f*needle),mean=covered(present,slender);
        const F seen=smooth(z.metres*.50f,z.metres*.14f,across);
        const V tone=leaf*(k==0?.82f:k==1?.94f:k==2?1.06f:1.14f);F cover=mean,kind(0.f),light(0.f);
        if(any((seen>0.f)&(under>0.f)&(present>0.f))){
            const Flakes q=flakes(f,p,hit.up,z.metres,z.salt,present,slender,across);
            cover=mix(mean,q.cover,seen);kind=q.kind*seen;light=q.light*seen;tilt=tilt*(1.f-q.cover*seen)+q.tilt*seen;
            // the edge of a leaf darkens what lies beside it
            rho=rho*(1.f-.20f*seen*mean*(1.f-q.cover));
        }
        V own=tone*(1.f+.42f*kind+light);
        own=mix(own,tan*1.05f,.55f*smooth(.62f,.95f,kind)*(1.f-soaked));own=mix(own,green,.60f*smooth(-.70f,-.95f,kind)*(1.f-needle));
        rho=mix(rho,own,cover);
    }
    // Wet hollows: the same leaves, soaked and dark.
    rho=rho*mix(V(1.f),V(.68f,.69f,.71f),soaked);rho=landMaterial::bounded(rho);
    // Meadow stands on in light gaps and in loose groups, not evenly.
    // A closed turf under scattered trees keeps no carpet of dead leaves.
    const F turf_=hi(hi(coastTurf(f,hit,c,h,width),townTurf(f,hit,h)),community::bank(hit.field.riverCover,hit.field.margin))*smooth(.10f,.50f,c.sward);
    herbs=hi(meadow(o,under,c.trees,width),turf_);
    // The sward of an open wood grows through the leaves. Close by the
    // blades themselves cover part of them. Where blades are no longer
    // drawn the ground carries the colour of the same sward, in tufts.
    const F far=smooth(.004f,.045f,width);
    const F turfed=hi(sat(c.sward)*(.45f+.45f*far)*(1.f-.70f*smooth(.55f,.85f,c.trees)),.96f*turf_);
    const F mottle=.13f*n2+.12f*n1+.10f*n7+.12f*n03;
    receiver=receiver*(V(1.f)+V(mottle,.8f*mottle,.6f*mottle)*(under*turfed));
    const F area=under*(1.f-turfed)*sat(roots)*(1.f-sat(film.exposed))*smooth(.09f,.74f,shore);
    receiver=sel(area>0.f,landMaterial::sqrtAlbedo(landMaterial::join(receiver*receiver,rho,area)),receiver);
    const F prior=film.coverage*(1.f-area),amount=prior+area,part=area/hi(1.e-6f,amount);
    V bump(0.f);
    for(int k=0;k<4;k++){
        static constexpr float m[4]={2.6f,.94f,.33f,.12f},tall[4]={.030f,.050f,.075f,.080f};const F s=smooth(m[k]*.45f,m[k]*.12f,width);
        if(any((s>0.f)&(area>0.f)))bump=bump+landcover::hump(f,p,m[k],205+k).grad*(tall[k]*s);
    }
    const V normal=norm(hit.up*(1.f+dot(hit.up,grade))-grade);
    const V relief=normal-(bump-normal*dot(normal,bump))*(1.f-.7f*soaked)+tilt*.55f*(1.f-.6f*soaked);
    film.normal=landMaterial::join(film.normal,relief,part);
    film.herb=landMaterial::join(film.herb,.25f+.35f*mossy,part);
    film.polish=landMaterial::join(film.polish,.35f*soaked,part);
    film.carpet=landMaterial::join(film.carpet,.24f+.30f*depth,area);
    film.transfer=sel(area>0.f,film.transfer*(1.f-area)+V(1.f)*area,film.transfer);
    film.albedo=sel(area>0.f,film.albedo*sqrtF(sat(1.f-part)),film.albedo);film.coverage=sel(area>0.f,amount,film.coverage);
}
// What people drop and the wind brings lies on the worn ground of every settlement: chips of wood, shells near the sea, a fallen
// palm leaf where it is warm. The same flakes as in the wood, only few of them, and only where a pixel can still show them.
inline void trodden(const Frame& f,const Intersection& hit,const terrestrial::Column& c,F pixel,F footprint,F h,F resolved,F roots,V& receiver,seedbedLight::Patch& film){
    const F worn=mask(smooth(.02f,.35f,1.f-sat(roots))*(1.f-sat(film.exposed))*smooth(.4f,.05f,hit.field.riverWet),resolved>0.f);
    if(!any(worn>0.f))return;
    const F width=sqrtF(hi(1.e-10f,pixel*footprint)),across=lo(width,sqrtF(width*hi(1.e-5f,pixel)));
    const struct {float metres,chance,thin;int salt;V tone;} kind[3]={{.075f,.10f,.22f,341,V(.340f,.230f,.120f)},{.055f,.06f,.80f,342,V(.560f,.500f,.420f)},{1.05f,.045f,.13f,343,V(.270f,.190f,.100f)}};
    V rho(0.f),tilt(0.f);F area(0.f);
    for(int k=0;k<3;k++){
        const auto& z=kind[k];const F place=k==1?smooth(7804.f,7795.f,h):k==2?smooth(19.f,23.f,c.temperature):F(1.f);
        const F seen=worn*place*smooth(z.metres*.50f,z.metres*.14f,across);if(!any(seen>0.f))continue;
        const Flakes q=flakes(f,hit.dp,hit.up,z.metres,z.salt,F(z.chance),F(z.thin),across);const F cover=q.cover*seen;
        rho=rho*(1.f-cover)+z.tone*(1.f+.40f*q.kind+q.light)*cover;tilt=tilt*(1.f-cover)+q.tilt*seen;area=area*(1.f-cover)+cover;
    }
    if(!any(area>0.f))return;
    rho=landMaterial::bounded(rho*(1.f/hi(1.e-6f,area)));
    receiver=sel(area>0.f,landMaterial::sqrtAlbedo(landMaterial::join(receiver*receiver,rho,area)),receiver);
    const V grade=hit.field.bedGradient-hit.field.foldTilt,normal=norm(hit.up*(1.f+dot(hit.up,grade))-grade);
    const F prior=film.coverage*(1.f-area),amount=prior+area,part=area/hi(1.e-6f,amount);
    film.normal=sel(area>0.f,landMaterial::join(film.normal,normal+tilt*.55f,part),film.normal);
    film.albedo=sel(area>0.f,film.albedo*sqrtF(sat(1.f-part)),film.albedo);film.coverage=sel(area>0.f,amount,film.coverage);
}
// Heaps and gaps of the sward: Garden::wildHeap() for sixteen points, the same
// grid in the planet and the same numbers. slope: per metre along the body axes.
struct Heaps {F height;V slope;};
inline Heaps heapGrid(const Frame& f,V p,double pitch,int shift){
    const double* e=f.crust.xyz;
    const double l=(planets[0][0]*1.e6+double(f.level))/std::sqrt(e[0]*e[0]+e[1]*e[1]+e[2]*e[2])*pitch;
    int cell[3];float part[3];
    for(int i=0;i<3;++i){const double q=e[i]*l,b=std::floor(q);cell[i]=int(b);part[i]=float(q-b);}
    const V t(p.x*float(pitch)+part[0],p.y*float(pitch)+part[1],p.z*float(pitch)+part[2]);
    const V c(floorF(t.x),floorF(t.y),floorF(t.z)),u=t-c;
    const F a=ease(u.x),b=ease(u.y),g=ease(u.z);
    I hz[2],hy[2],hx[2];
    for(int i=0;i<2;++i){
        hz[i]=hash(muli(addi(toI(c.z),ivec(cell[2]+i)),int(0xc2b2ae3du)));
        hy[i]=muli(addi(toI(c.y),ivec(cell[1]+i)),int(0x85ebca77u));
        hx[i]=muli(addi(toI(c.x),ivec(cell[0]+shift+i)),int(0x9e3779b1u));
    }
    const auto value=[&](int i,I row){return toF(shr(hash(xori(hx[i],row)),8))*0x1p-24f;};
    F low[2],along[2],up[2];
    for(int k=0;k<2;++k){
        const I r0=hash(xori(hy[0],hz[k])),r1=hash(xori(hy[1],hz[k]));
        const F v0=value(0,r0),d0=value(1,r0)-v0,v1=value(0,r1),d1=value(1,r1)-v1;
        const F m0=v0+d0*a,m1=v1+d1*a;
        low[k]=m0+(m1-m0)*b;along[k]=d0+(d1-d0)*b;up[k]=m1-m0;
    }
    const auto rate=[](F x){return x*(1.f-x)*6.f;};
    return {low[0]+(low[1]-low[0])*g,V((along[0]+(along[1]-along[0])*g)*rate(u.x),(up[0]+(up[1]-up[0])*g)*rate(u.y),
                      (low[1]-low[0])*rate(u.z))*float(pitch)};
}
inline Heaps heaps(const Frame& f,V p){
    const Heaps fine=heapGrid(f,p,1./.83,0),wave=heapGrid(f,p,1./2.3,40503);
    const F s=sat((fine.height*.50f+wave.height*1.10f-.30f-.22f)*(1.f/.56f));
    return {ease(s),(fine.slope*.50f+wave.slope*1.10f)*(s*(1.f-s)*(6.f/.56f))};
}
// The far sward as it is seen from the side: rows of standing grass at fixed places of the planet. The ray is followed
// back from the ground to the height of the grass; in each row it crosses, the nearest blades cover what lies behind:
// lit tips before the shaded feet of the next row. Rows and tips halve in number with distance: every second one sinks
// while its neighbour widens, so nothing appears at once and no tip gets narrower than a pixel. Factor on the root of
// the albedo. swing: lean of the wind. seam: more height at hollows and beside bare stone.
inline F standing(const Frame& f,V p,V up,V grade,V d,F pixel,V swing,F seam){
    constexpr float unit=.0275f,inv=1.f/unit,high=.36f;
    V flat=d-up*dot(d,up);flat=flat*(1.f/sqrtF(hi(1.e-6f,dot(flat,flat))));
    const F fall=hi(.012f,dot(grade,flat)-dot(d,up));
    const F ax=absF(up.x),ay=absF(up.y),az=absF(up.z);const Mask onX=(ax>ay)&(ax>az),onY=ay>az;
    F part[3],base[3];const F at[3]={p.x,p.y,p.z};
    for(int k=0;k<3;k++){
        const double b=f.crust.xyz[k]/double(unit),whole=std::floor(b);const int64_t w=int64_t(whole);
        part[k]=at[k]*inv+F(float(double(w&1023)+(b-whole)));base[k]=F(float(w>>10));      // exact, and without a jump where a coordinate passes 0
    }
    const auto first=[&](F x,F y,F z){return sel(onX,y,sel(onY,z,x));};
    const auto second=[&](F x,F y,F z){return sel(onX,z,sel(onY,x,y));};
    const F place[2]={first(part[0],part[1],part[2]),second(part[0],part[1],part[2])};
    const I home[2]={muli(toI(first(base[0],base[1],base[2])),1024),muli(toI(second(base[0],base[1],base[2])),1024)};
    const F way[2]={first(flat.x,flat.y,flat.z),second(flat.x,flat.y,flat.z)};
    const F sway[2]={first(swing.x,swing.y,swing.z),second(swing.x,swing.y,swing.z)};
    const V light_=key();      // the sun, before the name is taken below
    const auto key=[&](F a,F b,int salt){
        return hash(addi(addi(muli(addi(home[0],toI(a)),0x1f123bb5),muli(addi(home[1],toI(b)),0x5a3b9c71)),ivec(salt)));
    };
    // Stands of two to ten metres with a height and a tone of their own.
    const auto stands=[&](F a,F b){
        const F x=a*(1.f/128.f),y=b*(1.f/128.f),i=floorF(x),j=floorF(y),u=ease(x-i),v=ease(y-j);
        const auto one=[&](float m,float n){return toF(shr(key((i+m)*128.f,(j+n)*128.f,77),8))*0x1p-24f;};
        const F a0=one(0.f,0.f),a1=one(1.f,0.f),b0=one(0.f,1.f),b1=one(1.f,1.f);
        const F l=a0+(a1-a0)*u,m=b0+(b1-b0)*u;return l+(m-l)*v;
    };
    const auto octave=[](F x){return F(_mm512_scalef_ps(_mm512_set1_ps(1.f),_mm512_getexp_ps(x.v)));};
    // Single tussocks, overlapping, never wider than high: a round body, blade tips along its top. Light only, no colour of their own.
    const F foot=.65f,tip=1.21f;const V sun=light_;
    const F sunny[2]={first(sun.x,sun.y,sun.z),second(sun.x,sun.y,sun.z)};
    const F fine=hi(7.f,pixel*(3.f*inv)),T=octave(fine),tf=fine/T-1.f,perT=1.f/T;
    const F blades=hi(1.f,pixel*(3.f*inv)),B=octave(blades),bf=blades/B-1.f;
    F colour(0.f),cover(0.f),deep(-1.f),keep(1.f);
    for(int k=0;k<2;k++){
        const F ar=hi(.02f,absF(way[k])),per=1.f/ar;
        const F tall=high*seam*smooth(.58f,.78f,ar);if(!any(tall>0.f))continue;
        const F wish=hi(hi(2.f,high*seam*inv*ar/(fall*2.4f)),3.f*pixel*ar*inv/fall);      // three pixels at least
        const F row=lo(wish,1023.f);keep=lo(keep,row/wish);const F P=octave(row),rf=row/P-1.f;
        const Mask rises=way[k]<F(0.f);const F dir=sel(rises,F(1.f),F(-1.f));
        const F c=place[k]/P,start=sel(rises,-floorF(-c),floorF(c));
        for(int n=-2;n<6;n++){
            const F i=start+dir*float(n),s0=(i*P-place[k])*dir*per,y0=hi(0.f,s0*unit*fall);
            if(!any(tall+pixel>y0))break;
            const Mask even=absF(floorF(i*.5f)*2.f-i)<F(.5f);
            const F grow=sel(even,1.f+rf,F(1.f));
            const F u=place[k]-way[k]*s0,v=place[1-k]-way[1-k]*s0;
            const F kind=k?stands(v,u):stands(u,v);
            const F H=tall*(.38f+.62f*kind)*sel(even,F(1.f),1.f-rf);
            // Every row starts at a place of its own. With the tips of all rows on common lines they stood behind each other wherever
            // the view runs along an axis of the planet, and drew upright lines two or three pixels apart.
            const F own_=toF(_mm512_and_si512(k?key(F(float(5003)),i*P,1454):key(i*P,F(float(5003)),1453),ivec(255)));
            const F at_=v+own_-sway[1-k]*y0*(.8f*inv),m=at_*perT;
            const auto tooth=[&](F L){
                const F z=at_/L,j=floorF(z);
                return (1.f-absF(2.f*(z-j)-1.f))*toF(_mm512_and_si512(key(i*P,j*L,1461+k),ivec(255)))*(1.f/255.f);
            };
            const F teeth=mix(tooth(B),tooth(B*2.f),bf);
            // Every tuft stands up to half a pitch beside its place, leans, and has its own width; in low stands many are missing.
            const F bare=.5f*smooth(.60f,.15f,kind);
            for(int q=0;q<4;q++){
                const int e=q&1;const F t=floorF((m-float(e))*.5f)*2.f+float(q),g=e?F(1.f):1.f+tf,left=e?1.f-tf:F(1.f);
                const I h=k?key(t*T,i*P,1452):key(i*P,t*T,1451);
                const auto lot=[&](int bit){return toF(_mm512_and_si512(shr(h,bit),ivec(255)))*(1.f/255.f);};
                const F r1=lot(0),r2=lot(8),r3=lot(16),r4=lot(24),lift=.24f+.36f*r2,
                    half=lo((.36f+.24f*lot(4))*g,hi(.45f*H*left*(.35f+lift),pixel)*(inv*perT));
                const F s=s0*unit+r3*P*grow*per*unit,y=s*fall;
                const F x=(m-t-.8f*(r1-.5f)*g)/half,dome=sat(1.f-x*x),full=smooth(0.f,.35f,dome);
                const F edge=mask(H*left*(.35f*full+lift*dome+.24f*teeth*full),lot(20)>bare),steep=1.4f*H*(lift+.35f)*ar*perT*inv/half;
                const F in=mask(sat(.5f+(edge-y)/(pixel*sqrtF(1.f+steep*steep)))*sat(H*40.f),s>F(0.f));
                const F light=smooth(.05f,.95f,y/hi(.01f,H*(.35f+lift)));
                const F own=mix(foot,tip,light)*((.90f+.20f*r4)*(.92f+.16f*kind)*(1.f+.24f*sunny[1-k]*hi(-1.f,lo(1.f,x))));      // one flank toward the sun
                const Mask before=s>deep;
                colour=sel(before,own*in+colour*(1.f-in),colour+own*(in*(1.f-cover)));
                cover=cover+in-cover*in;deep=sel(in>F(.5f),hi(deep,s),deep);
            }
        }
    }
    colour=colour+foot*(1.f-cover);
    // The mean is that of the plain sward at every distance and in every direction; the contrast falls slowly with distance.
    const F step=pixel*50.f,two=octave(step),far=hi(-1.f,lo(3.f,F(_mm512_getexp_ps(step.v))+step/two-1.f));      // octaves from 2 cm
    const F mean=.789f+.0599f*far-.0211f*sq(far)+.0176f*sq(way[0]*way[1])-.0796f*tf*(1.f-tf);
    return 1.f+(colour/mean-1.f)*((.75f-.37f*smooth(.015f,.05f,pixel))*keep);
}
// What a meadow shows from a hill or a deck: single tussocks, groups of them, beds of herbs, short, trodden and damp places,
// from half a metre to twenty metres across. Each is one body at a fixed place of the planet with an outline of its own, as
// sharp as the pixel; the low sun lights one flank and lays its shadow on the grass behind it. What gets too small for a pixel
// shrinks away one by one, so the rest keep their contrast. tone: factor on the root of the albedo, about 1 on average.
struct Clumps {V tone=V(1.f),fall=V(0.f);};
inline Clumps clumps(const Frame& f,V p,V up,V d,F pixel,F footprint,F metres,F heap,V earth){
    Clumps o;
    const F ax=absF(up.x),ay=absF(up.y),az=absF(up.z);const Mask onX=(ax>ay)&(ax>az),onY=ay>az;
    const auto first=[&](F x,F y,F z){return sel(onX,y,sel(onY,z,x));};
    const auto second=[&](F x,F y,F z){return sel(onX,z,sel(onY,x,y));};
    const auto third=[&](F x,F y,F z){return sel(onX,x,sel(onY,y,z));};
    // The chart is a plane of the planet's axes. ku, kv give the third axis along the ground, so that lengths are true.
    const F over=third(up.x,up.y,up.z),ku=0.f-first(up.x,up.y,up.z)/over,kv=0.f-second(up.x,up.y,up.z)/over;
    const auto flat=[&](V q,F& a,F& b){
        q=q-up*dot(q,up);q=q*(1.f/sqrtF(hi(1.e-6f,dot(q,q))));
        const F w=third(q.x,q.y,q.z);a=first(q.x,q.y,q.z)+ku*w;b=second(q.x,q.y,q.z)+kv*w;
    };
    const V sun=key();const F mu=dot(sun,up),rise=hi(mu,.035f)/sqrtF(hi(.001f,1.f-mu*mu)),day=smooth(-.01f,.05f,mu);
    F su,sv,lu,lv;flat(sun,su,sv);flat(d,lu,lv);
    const F side=sel(onX,F(1.f),sel(onY,F(2.f),F(3.f))),w=sqrtF(hi(1.e-8f,pixel*footprint));
    // Seen flat over the ground a round clump is a level dash. There the upright ones stand; beds keep half their strength.
    const F down=community::faced(0.f-dot(d,up),pixel,pixel/hi(1.e-6f,footprint));
    const F single=community::tussocks(metres,down),broad=smooth(14.f,50.f,metres)*(.5f+.5f*down);      // nearer the drawn tufts are the tussocks
    // Leaves: a frayed rim and an uneven inside. -.5 to .5, gone below two pixels.
    F leaf(0.f);
    if(any((single>0.f)&(pixel<.22f))){
        const V at_=p+V(f.up)*f.clearance;
        leaf=(heapGrid(f,at_,1./.19,7001).height-.5f)*smooth(.095f,.035f,w)+(heapGrid(f,at_,1./.47,7003).height-.5f)*(.8f*smooth(.22f,.09f,w));
    }
    static constexpr struct{float cell,tall;int salt;} size[6]={{.62f,.20f,616},{1.15f,.32f,611},{2.1f,.42f,612},{6.5f,.12f,613},{14.f,.12f,614},{30.f,.12f,615}};
    const F low=smooth(.75f,.10f,mu)*day;
    for(int k=0;k<6;k++){
        const float m=size[k].cell,inv=1.f/m;const bool small=k<3;
        const F chance=lo(1.f,.70f+.60f*heap)*(small?single:mask(smooth(m*.42f,m*.13f,w),broad>0.f)),strong=small?F(1.f):broad;
        if(!any(chance>0.f))continue;
        // A plant is drawn while its shorter side in the picture has three pixels. Down to half of that it goes over into the
        // average of the same plants, their light, dark and shaded parts together.
        const F keep=small?smooth(1.5f,3.f,(.64f*m)/hi(1.e-6f,footprint)):F(1.f);
        const V level=V(1.f)-V(.009f,.0005f,.004f)*chance,tone_=o.tone,fall_=o.fall;
        if(small){
            if(!any((keep>0.f)&(chance>0.f))){o.tone=o.tone*level;continue;}
            o.tone=V(1.f);
        }
        F part[3];I cell[3];const F at[3]={p.x,p.y,p.z};
        for(int i=0;i<3;i++){
            const double q=f.crust.xyz[i]/double(m),whole=std::floor(q);const F x=at[i]*inv+F(float(q-whole)),c=floorF(x);
            part[i]=x-c;cell[i]=addi(toI(c),ivec(int(int64_t(whole)&0xfffffff)));
        }
        const F u=first(part[0],part[1],part[2]),v=second(part[0],part[1],part[2]);
        const auto pick=[&](int s){return muli(cell[s],0x1f123bb5);};
        const auto pack=[&](int s){return muli(cell[s],0x5a3b9c71);};
        const I row=_mm512_mask_blend_epi32(onX,_mm512_mask_blend_epi32(onY,pick(0),pick(2)),pick(1));
        const I col=_mm512_mask_blend_epi32(onX,_mm512_mask_blend_epi32(onY,pack(1),pack(0)),pack(2));
        const I seed=addi(addi(row,col),addi(muli(toI(side),0x3d4d51cb),ivec(int(unsigned(size[k].salt)*0x2545f491u))));
        const F rag=leaf*(small?.30f:.45f*inv)+(small?F(0.f):(heap-.5f)*(1.3f*inv));      // the heaps of the grass break up the rim of a bed
        for(int j=0;j<4;j++){
            const int ia=j&1,ib=j>>1;
            const I h=hash(addi(seed,ivec(int(unsigned(ia)*0x1f123bb5u+unsigned(ib)*0x5a3b9c71u)))),g=hash(addi(h,ivec(0x6412b95f)));
            const auto lot=[](I q,int bit){return toF(_mm512_and_si512(shr(q,bit),ivec(255)))*(1.f/255.f);};
            const F r2=lot(h,16),r3=lot(h,24),r4=lot(g,24);
            const F alive=sat((chance-r3)*8.f);if(!any(alive>0.f))continue;
            const F x=u-float(ia)-.24f*(2.f*lot(h,0)-1.f),y=v-float(ib)-.24f*(2.f*lot(h,8)-1.f),z=ku*x+kv*y;
            const F q2=x*x+y*y+z*z+1.e-8f,r=sqrtF(q2),R=(.24f+.20f*r2*r2)*alive;
            const F c=x/r,s=y/r;
            const F lobe=.18f*((2.f*lot(g,0)-1.f)*c*(4.f*c*c-3.f)+(2.f*lot(g,8)-1.f)*s*(3.f-4.f*s*s))+
                         .22f*((2.f*lot(g,16)-1.f)*(c*c-s*s)+(4.f*r4-2.f)*c*s);
            // Along the view a pixel covers its footprint on the ground, across it only its own width.
            const F t2=lo(1.f,sq((x*lu+y*lv)/r)),blur=sqrtF(sq(pixel)*(1.f-t2)+sq(footprint)*t2)*inv+1.e-5f;
            const F on=sat(alive*20.f),rim=small?blur:hi(blur,.08f),in=sat(.5f+(lo(.70f,R*(1.f+lobe)+rag*alive)-r)/rim)*on;      // ends inside its cells
            // Beds: herbs, short pale turf, tall seed grass half a metre high, bare earth, damp ground.
            const F big=lot(h,4),kind=lot(g,12);
            F H=size[k].tall*(.5f+.8f*big)*alive;
            if(!small)H=H*sel(kind<F(.58f),F(1.f),sel(kind<F(.78f),F(3.4f),sel(kind<F(.84f),F(.05f),F(1.f))));
            const F L=lo(.34f,H*inv/rise)+1.e-4f,back=0.f-(x*su+y*sv),tt=lo(L,hi(0.f,back));
            const F away=sqrtF(hi(0.f,q2-2.f*tt*back+tt*tt)+1.e-8f);
            // The shadow gets softer with its length. That of a bed is faint: under a tree or a cloud it lies in shade already,
            // and a full one stood there as a black half disc.
            const F dark=sat(.5f+(R*(1.f-.45f*tt/L)-away)/hi(blur,small?.5f*tt:.10f+.3f*tt))*(1.f-in)*on*day*strong*lo(1.f,H*12.f);
            V own=small?sel(kind<F(.44f),V(.70f,.78f,.78f),sel(kind<F(.80f),V(1.24f,1.19f,1.16f),sel(kind<F(.84f),V(1.18f,1.11f,1.f),V(.84f,1.f,1.f))))
                       :sel(kind<F(.32f),V(.84f,.94f,.94f),sel(kind<F(.58f),V(1.14f,1.12f,1.14f),sel(kind<F(.78f),V(1.24f,1.12f,1.f),
                        sel(kind<F(.84f),mix(V(1.f),earth,F(k==3?.40f:.20f)),V(.80f,.87f,.94f)))));
            // The flank is at most half a metre wide: a tussock is a dome, a bed is level with a rim.
            const F flank=lo(hi(R,.02f),.45f*inv),slope=lo(.9f,H*inv/flank)*sat((r-R+flank)/flank)*in*strong*sat(flank*m/w-.5f);
            // A tuft is round: bright toward the sun, dark at the foot on the far side, its rim runs out in blades.
            const F round=small?(c*su+s*sv)*sat(r/hi(.02f,R)):slope*(c*su+s*sv),body=small?sat(.30f+(R-r)/hi(.02f,.5f*R)):F(1.f);
            own=own*((.94f+.12f*big+.55f*leaf)*(1.f+(.20f+.20f*low)*day*round-.10f*day*sq(hi(0.f,0.f-round))));
            o.tone=o.tone*(1.f-(small?.45f:.15f)*dark)*mix(V(1.f),own,in*strong*body);
            const F du=c*slope,dv=s*slope,dw=z/r*slope;
            o.fall=o.fall*(1.f-in)-V(sel(onX,dw,sel(onY,dv,du)),sel(onX,du,sel(onY,dw,dv)),sel(onX,dv,sel(onY,du,dw)));
        }
        // The shadows of a level take this much on average.
        o.tone=o.tone*(1.f/(1.f-(small?.14f:.027f)*chance*day*strong*lo(.34f,(.9f*size[k].tall*inv)/rise)));
        if(small){o.tone=tone_*(level+(o.tone-level)*keep);o.fall=mix(fall_,o.fall,keep);}
    }
    return o;
}
// The sward beyond the drawn grass and between its last clumps. It has the
// heaps, the tone and the wind of the grass that stands in front of it. The
// relief of the soil does not show through a closed sward.
inline void meadow(const Frame& f,const Intersection& hit,V d,const terrestrial::Column& c,F pixel,F footprint,F resolved,F roots,V& receiver,seedbedLight::Patch& film){
    const F metres=hit.t*(1.e6f*f.pixelScale());
    // Seen from the side the near tufts close by themselves. From a deck, a roof or a hill the eye looks down between them:
    // there the sward and its rows begin nearer, before the short tufts thin out.
    const F over=smooth(.20f,.42f,-dot(d,hit.up));
    const auto from=[&](float a,float b,float a1,float b1){const F s=mix(F(a),F(a1),over),e=mix(F(b),F(b1),over);return ease(sat((metres-s)/(e-s)));};
    // The lawn of a town is a sward also where the map alone has little.
    F sward=c.sward;const auto beyond=(metres>5.f)&(resolved>0.f)&(sward<.55f);
    if(any(beyond))sward=hi(sward,mask(.55f*townTurf(f,hit,F(float(f.level))+hit.field.raw-hit.field.carved),beyond));
    // On pale sand only visible plants count.
    const V living_=c.herb-c.soil;
    const F plants=1.f-smooth(.50f,.64f,c.soil.y)*(1.f-smooth(.10f,.45f,dot(receiver-c.soil,living_)/hi(1.e-4f,dot(living_,living_))));
    // Nor on a beach, where its seeds do not grow, on sand laid over the ground, on any pale sand or on rock.
    const F above=F(float(f.level))+hit.field.raw-hit.field.carved-7790.f,river=hit.field.riverCover;
    F land=community::unsalted(above,river);
    const F sandy=warmcoast::on()?mask((1.f-hit.field.coast)*community::sandy(sq(biosphere::latitude(hit.up)),above,river),hit.field.islet<1.f):F(0.f);
    if(any(sandy>0.f))land=land*community::turfed(sandy,community::lump(f.crust.xyz,hit.dp,sqrtF(pixel*footprint)));
    if(any(land<1.f))land=hi(land,hi(townTurf(f,hit,above+7790.f),community::bank(river,hit.field.margin)));
    const F free=land*(1.f-hit.field.beachSand())*(1.f-sat(film.coverage)*smooth(.38f,.55f,film.albedo.y))*(1.f-smooth(.44f,.56f,receiver.y)*smooth(.50f,.60f,receiver.z/hi(.01f,receiver.x)))*
        (1.f-smooth(.45f,.85f,c.rock))*(1.f-smooth(.05f,.12f,hit.field.standing));
    const F area=mask(plants*free*.92f*from(11.6f,18.4f,5.f,9.5f)*smooth(.10f,.55f,sward)*sat(roots)*(1.f-sat(film.exposed))*
        (1.f-sat(c.frost))*smooth(.4f,.05f,hit.field.riverWet),resolved>0.f);
    if(!any(area>0.f))return;
    const F width=.593f*pixel+.407f*sqrtF(footprint*pixel),seen=smooth(.62f,.16f,width)*smooth(60.f,100.f,metres);      // nearer the grass itself has the heaps
    const V far=d*(hit.t*1.e6f);
    F heap=.5f;V fall(0.f);
    if(any((seen>0.f)&(area>0.f))){
        const Heaps q=heaps(f,far+V(f.up)*f.clearance);
        heap=.5f+(q.height-.5f)*seen;fall=q.slope*(.20f*seen);
    }
    const auto bare_=[](F x,F y){return lo(F(1.5f),hi(F(.55f),x/hi(y,F(.02f))));};
    const Clumps bodies=clumps(f,hit.dp,hit.up,d,pixel,footprint,metres,heap,
        V(bare_(c.soil.x,receiver.x),bare_(c.soil.y,receiver.y),bare_(c.soil.z,receiver.z)));
    // From here on the grass stands in rows before the ground, as far as a pixel shows its tips.
    const F open=area*from(13.f,22.f,5.f,9.5f)*smooth(.34f,.16f,pixel);
    // Seen from a hill the rows lie a pixel apart or less: straight lines finer than the picture, drawn as slanting cloth.
    // There the single clumps below are the grass. At eye level the rows stand up and stay.
    const F shown=area*community::rows(metres,0.f-dot(d,hit.up),pixel);      // under two pixels high they are ground
    V swing(0.f);if(f.wind)swing=f.wind->lean(far,hit.up,width);
    // The wind moves the blades. As a tilt of the whole ground its waves, 7 to 90 metres long and all in one direction,
    // were soft stripes that a low sun made the strongest pattern of the meadow.
    fall=fall*(1.f-shown)*.5f+swing*.04f+bodies.fall*.7f;
    fall=fall-hit.up*dot(hit.up,fall);
    // Standing blades hide the small folds of the soil and take most of the light of its waves.
    const V bed=hit.field.bedGradient,grade=(bed-hit.field.foldTilt*shown)*(1.f-.55f*shown),own=norm(hit.up*(1.f+dot(hit.up,grade))-grade-fall);
    // Against the sun the blades are lit from behind.
    const F through=sq(sq(sat(dot(d,key()))));
    const V tone=(V(1.f)+V(.18f,.24f,.04f)*through)*((.94f+.12f*heap)*(.97f+.06f*heap))*bodies.tone;
    receiver=receiver*mix(V(1.f),tone,area);
    if(any(open>0.f)){
        const F bare=sat(film.exposed),lawn=townTurf(f,hit,F(float(f.level))+hit.field.raw-hit.field.carved),
            seam=1.f+(1.6f*bare*(1.f-bare)+.35f*sat(-12.f*hit.field.foldRise))*(1.f-sat(lawn));      // in a garden as high as its near tufts
        // plantMaterial() darkens the ground for the shade within a sward. The rows bring that shade themselves, so it goes as
        // far as they are drawn, by the same number. Nearer than they start, the gaps between the tufts keep it.
        const F shade=sat(.12f+.38f*c.sward+.25f*c.trees),wood=sat(.25f*c.trees);
        const F living=sat(community::meadow(c.sward,c.trees,c.dry).live/hi(.001f,c.sward));
        // Under trees that shade stays: there the blades stand in it at every distance.
        const F airy=hi(sat(lawn),1.f-smooth(.08f,.22f,c.trees));
        const F lift_=1.f+open*airy*living*((1.f-.49f*wood)/(1.f-.49f*shade)-1.f);
        // The colour of the ground is a mean of live blades and of the straw and soil at their feet. Seen from the side the
        // blades hide both. So the far tussocks wear the colour of the live blades alone, taken back out of that mean.
        const V straw=V(.520f,.455f,.345f),spent=mix(c.soil*c.soil,straw*straw,.47f+.36f*c.dry),herb=c.herb*c.herb;
        const V raw=(herb-spent*(1.f-living))*(1.f/hi(.25f,living));
        const V blades(hi(.45f*herb.x,lo(herb.x,raw.x)),hi(.8f*herb.y,lo(1.1f*herb.y,raw.y)),hi(.3f*herb.z,lo(herb.z,raw.z)));
        const F upright=.9f*open*herbs*smooth(.25f,.65f,living)*(1.f-.4f*over);
        const V own_=receiver*receiver,cleaner(blades.x/hi(1.e-4f,herb.x),blades.y/hi(1.e-4f,herb.y),blades.z/hi(1.e-4f,herb.z));
        const V seen_=own_*mix(V(1.f),cleaner,upright)*lift_;
        receiver=V(sqrtF(seen_.x),sqrtF(seen_.y),sqrtF(seen_.z));
        // Short grass is not deep: between its tips one sees the lower part of the same blades, not a dark floor.
        // The gaps are never darker than the ground was before its shade was taken away.
        if(any(shown>0.f))receiver=receiver*(1.f+(hi(lo(F(.94f),1.f/sqrtF(lift_)),standing(f,hit.dp,hit.up,bed-hit.field.foldTilt,d,pixel,swing,seam))-1.f)*
            (shown*(.45f+.55f*herbs)));      // thinner where leaves and moss lie
    }
    const F prior=film.coverage*(1.f-area),amount=prior+area,part=area*(1.f/hi(1.e-6f,amount));
    film.normal=sel(area>0.f,landMaterial::join(film.normal,own,part),film.normal);
    film.albedo=sel(area>0.f,film.albedo*sqrtF(sat(1.f-part)),film.albedo);
    film.transfer=sel(area>0.f,film.transfer*(1.f-area)+V(1.f)*area,film.transfer);
    film.herb=mix(film.herb,F(1.f),area);film.carpet=mix(film.carpet,F(.9f),area);film.polish=film.polish*(1.f-area);
    film.coverage=sel(area>0.f,amount,film.coverage);
}
} // namespace forestFloor
