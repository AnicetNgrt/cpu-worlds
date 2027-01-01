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
// The common soil response remains visible through the gaps between
// stems. A stand with subpixel blades deposits the same rooted population
// as its resolved ribbons. The substrate has no separate clumps or rows.
inline void meadow(const Frame& f,const Intersection& hit,V d,const terrestrial::Column& c,F pixel,F footprint,F resolved,F roots,V& receiver,seedbedLight::Patch& film){
    const F metres=hit.t*1.e6f;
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
    V swing(0.f);
    if(f.wind)swing=f.wind->lean(far,hit.up,width);
    fall=fall*.5f+swing*.04f;
    fall=fall-hit.up*dot(hit.up,fall);
    const V bed=hit.field.bedGradient;
    const V own=norm(hit.up*(1.f+dot(hit.up,bed))-bed-fall);
    // The stems on this heap and the exposed soil follow the same
    // wind and the same height survey used by swardHeap().
    const F through=sq(sq(sat(dot(d,key()))));
    const V tone=(V(1.f)+V(.18f,.24f,.04f)*through)*((.94f+.12f*heap)*(.97f+.06f*heap));
    receiver=receiver*mix(V(1.f),tone,area);
    const F prior=film.coverage*(1.f-area),amount=prior+area,part=area*(1.f/hi(1.e-6f,amount));
    film.normal=sel(area>0.f,landMaterial::join(film.normal,own,part),film.normal);
    film.albedo=sel(area>0.f,film.albedo*sqrtF(sat(1.f-part)),film.albedo);
    film.transfer=sel(area>0.f,film.transfer*(1.f-area)+V(1.f)*area,film.transfer);
    film.herb=mix(film.herb,F(1.f),area);film.carpet=mix(film.carpet,F(.9f),area);film.polish=film.polish*(1.f-area);
    film.coverage=sel(area>0.f,amount,film.coverage);
}
} // namespace forestFloor
