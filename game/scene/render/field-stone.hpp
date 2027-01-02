#pragma once
// In peri::geo after community. Exposed mineral, weathering and the
// uncovered share of the soil all use the same material boundary.
// Only colour and the shading normal change. The rock itself continues
// to come from the physical height field and the walk surface.
namespace fieldStone {
inline bool enabled(){
    static const bool on=[](){
        const auto* p="1";
        return p&&p[0]=='1'&&!p[1];
    }();
    return on;
}
struct Chart {
    double x,y,z;
    community::Grain land,field,patch,tuft,loose,fine,rill,ground;
    Chart(const double* p):
        x(p[0]),y(p[1]),z(p[2]),land(x/1310.,y/1310.,z/1310.),
        field(x/173.,y/173.,z/173.),patch(x/23.,y/23.,z/23.),tuft(x/3.1,y/3.1,z/3.1),
        loose(x/1.07,y/1.07,z/1.07),fine(x/.381,y/.381,z/.381),
        rill(x/.087,y/.087,z/.087),ground(x/.023,y/.023,z/.023){}
};
// The grain, joints and crusts of a standing block have axes of their
// own, turned from those of the noises above, so no grid shows through.
inline V turned(V p){return V(.8f*p.x-.36f*p.y+.48f*p.z,-.6f*p.x-.48f*p.y+.64f*p.z,.8f*p.y+.6f*p.z);}
inline V unturned(V p){return V(.8f*p.x-.6f*p.y,-.36f*p.x-.48f*p.y+.8f*p.z,.48f*p.x+.64f*p.y+.6f*p.z);}
struct BlockChart {
    double x,y,z;
    community::Grain joint,wide,small,mottle,grain,speck,crystal,cushion;
    static community::Grain at(const double* p,double cell){
        return community::Grain((.8*p[0]-.36*p[1]+.48*p[2])/cell,(-.6*p[0]-.48*p[1]+.64*p[2])/cell,(.8*p[1]+.6*p[2])/cell);
    }
    BlockChart(const double* p):x(p[0]),y(p[1]),z(p[2]),joint(at(p,.83)),wide(at(p,.19)),small(at(p,.067)),
        mottle(at(p,.29)),grain(at(p,.0131)),speck(at(p,.0048)),crystal(at(p,.0042)),cushion(at(p,.034)){}
};
// Grains with straight sides: every point belongs to the nearest of
// the scattered seeds. No direction and no wave; each has its own draw.
struct Seeds { F tone,other,share,near; V from; };
inline Seeds nearest(const community::Grain& q,V p,float cell,F span){
    const V c=p*(1.f/cell)+V(q.phase);
    const V a(floorF(c.x-.5f),floorF(c.y-.5f),floorF(c.z-.5f));
    const I base=addi(addi(muli(toI(a.x),501125321),ivec(int32_t(q.code))),
                      addi(muli(toI(a.y),1136930381),muli(toI(a.z),1720413743)));
    F d0(9.f),d1(9.f),t0(0.f),t1(0.f);V from(0.f);
    for(int k=0;k<8;k++){
        const int i=k&1,j=k>>1&1,l=k>>2;
        const I h=::peri::hash(addi(base,ivec(int32_t(uint32_t(i)*501125321u+uint32_t(j)*1136930381u+uint32_t(l)*1720413743u))));
        auto part=[&](int n){return toF(shr(h,n)&ivec(1023))*(1.f/1023.f);};
        const V e=c-a-V(i+.12f+.76f*part(22),j+.12f+.76f*part(12),l+.12f+.76f*part(2));
        const F d=dot(e,e),t=part(7);
        const auto first=d<d0,second=d<d1;
        d1=sel(first,d0,sel(second,d,d1));t1=sel(first,t0,sel(second,t,t1));
        d0=sel(first,d,d0);t0=sel(first,t,t0);from=sel(first,e,from);
    }
    const F r0=sqrtF(d0),r1=sqrtF(d1);
    // The border between two grains, as wide as the pixel.
    return {t0,t1,sat(.5f+.5f*(r1-r0)*cell/hi(span,.04f*cell)),r0,from};
}
struct Relief { F height=0; V gradient=V(0); };
// First derivatives of a fixed 3D potential. Use the same positions and
// the same fractional phases for hue and slope. Buried fine relief passes
// into the integrated lobe as the support widens.
inline F retained(F span,float width){return smooth(.74f*width,.12f*width,span);}
inline Relief fold(const community::Grain& q,V p,F span,float width){
    F scale=retained(span,width);
    if(!any(scale>0.f))return {};
    V cell=p+V(q.phase);
    V a(floorF(cell.x),floorF(cell.y),floorF(cell.z));
    V u=cell-a;
    V t(ease(u.x),ease(u.y),ease(u.z));
    V tangent=u*(V(1)-u)*6.f;
    constexpr uint32_t dx=501125321u,dy=1136930381u,dz=1720413743u;
    I base=addi(addi(muli(toI(a.x),dx),ivec(int32_t(q.code))),
                addi(muli(toI(a.y),dy),muli(toI(a.z),dz)));
    auto at=[&](uint32_t off){I b=addi(base,ivec(int32_t(off)));return toF(muli(xori(b,shr(b,15)),0x27d4eb2d))*0x1p-31f;};
    F a0=at(0),b0=at(dx),c0=at(dy),d0=at(dx+dy);
    F a1=at(dz),b1=at(dx+dz),c1=at(dy+dz),d1=at(dx+dy+dz);
    F l0=mix(a0,b0,t.x),l1=mix(a1,b1,t.x);
    F r0=mix(c0,d0,t.x),r1=mix(c1,d1,t.x);
    F l=mix(l0,r0,t.y),r=mix(l1,r1,t.y);
    F ax=mix(mix(b0-a0,d0-c0,t.y),mix(b1-a1,d1-c1,t.y),t.z);
    F ay=mix(r0-l0,r1-l1,t.z);
    return {mix(l,r,t.z)*scale,V(ax,ay,r-l)*tangent*scale};
}
// Round crusts of lichen: one ball in some of the cells, cut by the
// face. A ball stays inside its cell, so no neighbour is asked.
struct Crust { F area,rim,tone; };
inline Crust crusts(const community::Grain& q,V p,float cell,F share,F ragged,F span){
    const F shown=smooth(.30f*cell,.08f*cell,span);
    const V c=p*(1.f/cell)+V(q.phase);
    const V a(floorF(c.x),floorF(c.y),floorF(c.z));
    const I key=addi(addi(muli(toI(a.x),501125321),ivec(int32_t(q.code))),
                     addi(muli(toI(a.y),1136930381),muli(toI(a.z),1720413743)));
    auto draw=[&](int k){return ::peri::rand(addi(key,ivec(k*7919)));};
    const F r=.15f+.23f*sq(draw(1)),room=.39f-r;      // with its lobes it still ends inside the cell
    const V e=c-a-V(.5f+room*(2.f*draw(2)-1.f),.5f+room*(2.f*draw(3)-1.f),.5f+room*(2.f*draw(4)-1.f));
    const F away=sqrtF(dot(e,e))+.10f*(2.f*sat(.5f+.5f*ragged)-1.f);      // few large, many small, lobed
    const F patch=mask(ease(sat((r-away)*(1.f/.06f))),draw(6)<share);
    // Filled; one in six has a slightly paler rim.
    const F rim=mask(smooth(.55f,.90f,away/r)*shown,draw(7)<.16f);
    // .08 is the estimated mean share of such soft balls in a plane.
    return {mix(.08f*share,patch,shown),rim,draw(5)};
}
// Single cushions of moss before the edge of the carpet: a ball in some
// of the cells, with the shadow it throws round its foot.
struct Pad { F cover,shade;V from; };
inline Pad pads(const community::Grain& q,V p,float cell,F share,F ragged,F span){
    const F shown=smooth(.30f*cell,.08f*cell,span);
    const V c=p*(1.f/cell)+V(q.phase);
    const V a(floorF(c.x),floorF(c.y),floorF(c.z));
    const I key=addi(addi(muli(toI(a.x),501125321),ivec(int32_t(q.code))),
                     addi(muli(toI(a.y),1136930381),muli(toI(a.z),1720413743)));
    auto draw=[&](int k){return ::peri::rand(addi(key,ivec(k*4933)));};
    const F r=.13f+.20f*draw(1),room=.35f-r;      // with lobes and shadow it still ends inside the cell
    const V e=c-a-V(.5f+room*(2.f*draw(2)-1.f),.5f+room*(2.f*draw(3)-1.f),.5f+room*(2.f*draw(4)-1.f));
    const F away=sqrtF(dot(e,e))+.05f*(2.f*sat(.5f+.5f*ragged)-1.f);
    const auto here=draw(5)<share;
    const F cover=mask(sat((r-away)*(1.f/.05f)),here);
    return {mix(.05f*share,cover,shown),mask(ease(sat((r+.10f-away)*10.f))*shown,here),e*(cover*shown/r)};
}
// Shallow scars where frost has split chips off. Each lies as a ball
// with a rough outline inside its cell and runs out over a third of its
// radius, so no light or colour ever ends on a cell border.
struct Chip { V tilt; F fresh; };
inline Chip chipped(const community::Grain& q,V p,float cell,F share,F ragged,F span){
    const F shown=smooth(.35f*cell,.10f*cell,span);
    const V c=p*(1.f/cell)+V(q.phase);
    const V a(floorF(c.x),floorF(c.y),floorF(c.z));
    const I key=addi(addi(muli(toI(a.x),501125321),ivec(int32_t(q.code))),
                     addi(muli(toI(a.y),1136930381),muli(toI(a.z),1720413743)));
    auto draw=[&](int k){return ::peri::rand(addi(key,ivec(k*6007)));};
    const F r=.18f+.20f*draw(1),room=.39f-r;
    const V e=c-a-V(.5f+room*(2.f*draw(2)-1.f),.5f+room*(2.f*draw(3)-1.f),.5f+room*(2.f*draw(4)-1.f));
    const F away=sqrtF(dot(e,e))+.10f*(2.f*sat(.5f+.5f*ragged)-1.f);
    const F area=mask(ease(sat((r-away)/(.35f*r)))*shown,draw(5)<share);
    return {V(draw(6)-.5f,draw(7)-.5f,draw(8)-.5f)*area,area*draw(9)};
}
struct Exposed {
    F surface,lip,crown;
};
// The slope of a stone can be absent from the terrain normal that
// carries vegetation. Include the solid crown and the tilted side.
// No detail noise is allowed to create rock where none is supported.
inline Exposed share(F rock,F cosine,F weather){
    const F shell=smooth(.034f,.50f,rock);
    const F crown=smooth(.09f,.64f,rock+shell*weather);
    const F lip=smooth(.44f,.98f,1.f-cosine+.58f*shell);
    return {hi(crown,lip),lip,crown};
}
inline void lay(const Frame& f,const Intersection& hit,F pixel,F footprint,
        F h,F wet,F room,F resolved,V& normal,const terrestrial::Column& c,F snow,
        seedbedLight::Patch& film){
    using namespace landMaterial;
    const auto& s=hit.field;
    const V up=hit.up;
    const F cosine=dot(up,normal);
    F support=mask(sat(room)*(1.f-snow)*(1.f-sat(s.riverWet+s.jet)),resolved>0.f);
    auto active=(support>0.f)&((s.rock>.034f)|(cosine<.56f));
    if(!any(active))return;
    const auto* origin=f.crust.xyz;
    static thread_local Chart soil(origin);
    if(origin[0]!=soil.x||origin[1]!=soil.y||origin[2]!=soil.z)soil=Chart(origin);
    V dp=hit.dp;
    F span=sqrtF(hi(1.e-10f,pixel*footprint));
    // The metre-scale block has a piecewise planar support. Its full
    // derivative is already stored before the soil masks the lower
    // flanks. A loose chip or steep soil alone has no foldWide slope.
    if(any(active&(s.standing>0.f)&(span<.48f))){
        // On this footprint desertSand retains the first metre of
        // sand depth. Add fine relief above its mean at the foot and
        // express the fill in units of the 1.18 m layer.
        const F fill=(hi(0.f,s.foldRise)+s.desertSand)*float(1./height[10]);
        // Keep the duff at the foot. A block projecting ten centimetres
        // through that fill carries its own mineral surface.
        const F block=smooth(.034f,.085f,s.standing-fill);      // a level face is stone as much as a steep one
        const F open=1.f-sat(s.desertSand+s.riverCover+s.coral);
        film.slab=block*support*open*smooth(.48f,.12f,span);
        // Restore the slope masked by layer 10 in fields.hpp. The
        // normal is already unit length, so cosine scales a height
        // derivative into its units. Keep the finer chips on top.
        const F missing=film.slab*(1.f-smooth(0.f,.68f,s.rock));
        normal=normal-(s.foldWide-up*dot(up,s.foldWide))*(cosine*missing);
    }
    auto band=[&](const community::Grain& g,float cell){
        F ratio=smooth(.67f*cell,.14f*cell,span);
        if(!any(ratio>0.f))return F(0);
        return g.along(dp*(1.f/cell))*ratio;
    };
    Site cl;
    // Only the close, gently sloping weathered surface samples land.
    if(any(span<.063f)){
        const V gradient=s.bedGradient-s.foldTilt;
        const V incline=gradient-up*dot(up,gradient);
        cl.normalUp=sat(dot(norm(up-incline),up));
    }
    cl.tuft=band(soil.tuft,3.1f);
    // The survey point is on the datum sphere. Take the four mineral
    // samples at the height of the actual face, as on exposed strata.
    const V solid=dp+up*(s.raw-f.low);
    // The loose fold warps the finer samples. The joints and meadow
    // below 63 mm and any standing block also need it. Keep the full
    // packet for any such lane. Tuft still colours the distant crust.
    Relief a,b,c0;
    const F fineScale=smooth(.74f*.381f,.12f*.381f,span);
    if(any((fineScale>0.f)|(film.slab>0.f))){
        cl.field=band(soil.field,173.f);
        cl.patch=band(soil.patch,23.f);
        F streak=cl.field*.77f+cl.patch*.42f+cl.tuft*.31f;
        V along=V(.63f,-.21f,.714f);
        a=fold(soil.loose,solid*(1.f/1.07f)+along*streak,span,1.07f);
        b=fold(soil.fine,solid*(1.f/.381f)+V(.261f,.471f,-.321f)*(cl.tuft+.737f*a.height),span,.381f);
        c0=fold(soil.rill,solid*(1.f/.087f)+V(.517f,-.529f,.61f)*(a.height+.527f*b.height),span,.087f);
    }
    const auto mineral=share(s.rock,cosine,.095f*b.height+.057f*c0.height);
    const F shell=smooth(.034f,.50f,s.rock);
    const F crown=mineral.crown,ledge=mineral.lip;
    const F faceShare=sat(mask(mineral.surface*support,active));
    const F contact=hi(faceShare,film.slab);
    if(!any(contact>0.f))return;
    auto d0=fold(soil.ground,solid*(1.f/.023f)+V(.443f,.412f,-.327f)*(b.height+.76f*c0.height),span,.023f);
    // The column already carries the province, wall, canyon and
    // bank weights at this sample. Keep them exactly once. A decision
    // about other lanes in a packet must never select this stone.
    const V rock=bounded(c.bedrock*c.bedrock);
    const V crust=bounded(c.soil*c.soil);
    F edge=sat(.10f+.66f*b.height+.52f*c0.height+.29f*d0.height-.17f*cl.tuft);
    F bands=.06f*s.grain+.047f*s.fine+.049f*b.height+.073f*c0.height;
    const F bare=smooth(.66f,.45f,cosine)*smooth(.15f,.60f,c.rock);      // steep and bare: rock through and through
    V oxide=mix(rock,crust,.365f*edge*(1.f-.78f*crown)*(1.f-bare));
    V block=mix(crust,oxide*(1.f+bands),hi(hi(sat(.24f+.9f*shell+.41f*ledge),bare),film.slab));
    // A mineral face breaks along a seam. The flanks, the narrow
    // quartz lip and the shaded opening are parts of the same fold.
    // Width is in material coordinates. Integrate the narrow part as
    // its image shrinks. Keep the unbroken rock colour at long range.
    V fracture(0);
    F shown=contact*smooth(.063f,.008f,span);
    if(any(shown>0.f)){
        const F weather=sat(.49f+.37f*cl.tuft-.30f*a.height+.41f*c0.height+.29f*d0.height);
        auto cleave=[&](F axis,V slope,F magnitude){
            const F cross=absF(axis);
            const F sign=sel(axis>0.f,F(1),F(-1));
            const F radius=.033f+.026f*weather+span*2.7f;
            const F inv=1.f/radius;
            const F offset=cross*inv;
            const F strength=shown*magnitude*(.041f*inv);
            const F channel=smooth(1.47f,.10f,offset);
            const F lip=smooth(2.84f,1.05f,offset)*(1.f-channel);
            V across=slope-up*dot(up,slope);
            across=across*(1.f/sqrtF(.113f+dot(across,across)));
            // A rounded edge keeps its normal continuous at the joint.
            F rounded=smooth(.08f,.69f,offset);
            fracture=fracture+across*(sign*strength*rounded*(.28f*channel+.074f*lip));
            return strength*(.135f*lip-.47f*channel);
        };
        F s1=cleave(.83f*b.height+.34f*a.height+.09f*c0.height+.042f*d0.height-.18f,
                     b.gradient*.83f+a.gradient*.12f+c0.gradient*.39f+d0.gradient*.32f,
                     .69f+.31f*weather);
        F s2=cleave(.77f*a.height-.62f*b.height+.11f*c0.height-.048f*d0.height+.17f,
                     a.gradient*.27f-b.gradient*.62f+c0.gradient*.48f-d0.gradient*.32f,
                     smooth(-.24f,.43f,b.height+.19f*cl.tuft)*.78f);
        const F aged=shown*smooth(.48f,.65f,weather)*smooth(.80f,.99f,cl.normalUp)*
                  (.44f+.32f*(1.f-c.dry))*(1.f-sat(hi(wet,s.riverWet)));
        V layer=block;
        if(any(aged>0.f)){
            cl.land=band(soil.land,1310.f);
            auto g=meadow(cl.land,cl.field,cl.patch,cl.tuft,c.dry,sat(hi(wet,s.riverWet)),
                          cl.normalUp,c.herb,F(1.f),F(0.f));
            layer=sel(aged>0.f,mix(block,mix(g.moss,rock,.34f),aged),block);
        }
        block=layer*hi(.36f,1.f+s1+s2+shown*(.132f*c0.height+.127f*d0.height));
    }
    V face=normal-fracture*(1.f-film.slab);
    F polish=.15f;
    if(any(film.slab>0.f)){
        // A standing block. Its colour is the bedrock of this place with
        // soft crystals, straight joints, lichen, moss and a damp foot.
        static thread_local BlockChart own(origin);
        if(origin[0]!=own.x||origin[1]!=own.y||origin[2]!=own.z)own=BlockChart(origin);
        const V q=turned(solid);
        const auto mottle=fold(own.mottle,q*(1.f/.29f),span,.29f);
        const auto grain=fold(own.grain,q*(1.f/.0131f),span,.0131f);
        const auto speck=fold(own.speck,q*(1.f/.0057f),span,.0057f);
        // The worn body carries light and growth. Colour never reads the
        // folded slope, so nothing changes along a fold.
        const V wear=s.foldWide-s.foldWorn;
        const V body=normal+(wear-up*dot(up,wear))*cosine;
        const F rise=dot(up,norm(body));
        const F dry=sat(c.dry),damp=sat(hi(1.f-dry,hi(wet,s.riverWet)));
        // Light and dark crystals of 2 to 5 mm and their clusters. Each
        // fades out as its size falls under the pixel.
        F mineral_(1.f),mica(0.f),tip(.6f),tint(.5f);V facet(0.f),lean(0.f);
        const F seen=smooth(.0050f,.0016f,span);
        if(any(seen>0.f)){
            const Seeds k=nearest(own.crystal,q,.0042f,span);
            // Pale feldspar, grey quartz, a few black flakes of mica.
            auto tone=[&](F t){return sel(t<.05f,F(.42f),sel(t<.50f,.80f+.36f*t,1.02f+.26f*t));};
            mineral_=mix(F(1.f),mix(tone(k.other),tone(k.tone),k.share),seen);
            mica=mask(seen*k.share,k.tone<.05f);
            // Where moss grows, the same grains are the tips of its shoots.
            tip=mix(F(.6f),sat(1.f-1.25f*k.near*k.near),seen);
            tint=mix(F(.5f),k.tone,seen*k.share);lean=k.from*(seen*k.share);
            facet=V(frac(k.tone*7.31f)-.5f,frac(k.tone*13.7f)-.5f,frac(k.tone*23.9f)-.5f)*(seen*k.share);
        }
        const F crystal=mineral_-1.f+.06f*speck.height+.08f*grain.height+.10f*d0.height+.10f*c0.height+.11f*mottle.height+.08f*b.height;
        V stone=mix(rock,crust,.05f+.16f*sat(.5f+.6f*b.height+.4f*mottle.height))*hi(.35f,1.f+crystal);
        // Height over the soil at the foot, in metres.
        const F over=1.18f*s.rock-hi(0.f,s.foldRise)-s.desertSand+.07f*mottle.height+.03f*b.height;
        // Rain runs down from the top: a noise of the ground plan, nearly
        // constant along the height, seen only on the sloping sides.
        const auto run=fold(own.small,turned(dp+up*(.06f*(s.raw-f.low)))*(1.f/.067f)+V(.35f*b.height,.35f*c0.height,F(0.f)),span,.067f);
        const F streak=smooth(-.05f,.55f,run.height+.35f*mottle.height)*smooth(.97f,.75f,rise)*smooth(.02f,.25f,over);
        stone=stone*(1.f-.20f*streak);
        // Two sets of joints, .83 m apart, slightly wavy. Each runs out
        // where the stone is sound. The lips are worn round.
        const V joints=q*(1.f/.83f)+V(own.joint.phase);
        F gape(0.f);V bend(0.f);
        auto cut=[&](F at,V axis,F sound){
            const F f=at+.045f*a.height+.018f*b.height+.006f*c0.height,line=(f-floorF(f+.5f))*.83f;
            const F wide=.0065f+.7f*span,lip=.034f+1.4f*span,there=smooth(-.15f,.25f,sound);
            const F core=line*(1.f/wide),edge=line*(1.f/lip);
            gape=hi(gape,there*(.0065f/wide)*(1.f/(1.f+sq(sq(core)))));
            bend=bend+axis*(there*(.034f/lip)*edge*(1.f/sq(1.f+sq(edge))));
        };
        cut(joints.x,V(.8f,-.36f,.48f),a.height+.5f*cl.tuft);
        cut(joints.y,V(-.6f,-.48f,.64f),mottle.height-.5f*a.height);
        const Chip chip=chipped(own.mottle,q+V(b.height,mottle.height,a.height)*.022f,.29f,F(.70f),c0.height+.6f*d0.height,span);
        stone=stone*((1.f-.70f*gape)*(1.f+.10f*chip.fresh));
        // Moss is a carpet of low cushions that breaks up at its edge into
        // single ones. It keeps to the poleward side, to the cracks and to
        // the damp foot. A level face has no side; a sunny one stays bare.
        const V pole(F(float(::ephemeris::polar.x)),F(float(::ephemeris::polar.y)),F(float(::ephemeris::polar.z)));
        const F tilt=dot(up,pole),shade=dot(norm(body)-up*rise,pole)*(tilt*(1.f/sqrtF(tilt*tilt+.01f)));
        const F field=.24f*smooth(.40f,.05f,over)+.26f*rise+.28f*mottle.height+.24f*c0.height+.14f*cl.tuft+.40f*(damp-.5f)-.66f+.20f*gape+.34f*shade;
        const F lives=smooth(.15f,.50f,damp);
        Relief lumps;Pad pad{F(0.f),F(0.f),V(0.f)};
        if(any((lives>0.f)&(field>-.26f))){
            const V crooked=q+V(d0.height,c0.height,mottle.height)*.011f;
            lumps=fold(own.cushion,crooked*(1.f/.034f),span,.034f);
            pad=pads(own.cushion,crooked,.034f,.75f*smooth(-.24f,-.03f,field),grain.height,span);
        }
        const F tuft_=sat(.58f+.40f*lumps.height+.50f*(tip-.6f)+.14f*speck.height);
        const V dome=lumps.gradient*.34f-lean*1.1f-pad.from*.9f;
        const F brim=field+.16f*lumps.height+.05f*grain.height+.07f*(tip-.6f);
        const F carpet=smooth(-.012f,.030f,brim),moss=hi(carpet,pad.cover)*lives;
        // Crust lichen: filled patches of 2 to 15 cm that run into each
        // other. It takes the brightness of its stone, at most 15 % more
        // or less, and changes mainly the hue. None grows on the moss.
        const F old=smooth(-.45f,.35f,a.height+.5f*mottle.height)*(1.f-.8f*gape)*(1.f-.8f*chip.fresh);
        const F share=.95f*old*smooth(.20f,.70f,rise)*(1.f-.6f*dry)*(1.f-moss);
        if(any(share>.01f)){
            // The axes are bent by the bumps of the stone, so the balls
            // are cut with lobed outlines.
            const V bent=q+V(c0.height,mottle.height,d0.height+.5f*c0.height)*.026f;
            const V close=bent+V(d0.height,grain.height,c0.height)*.008f;
            auto grow=[&](const Crust& k){
                const F light=.27f*stone.x+.61f*stone.y+.12f*stone.z;
                // Pale grey, ochre, yellow-green, each at brightness one.
                const V hue=sel(k.tone>.84f,V(1.37f,.97f,.32f),sel(k.tone>.62f,V(1.02f,1.10f,.45f),V(1.03f,1.01f,.86f)));
                const F level=1.f+sel(k.tone<.22f,F(-.11f),F(.10f))+.05f*k.rim;
                const V skin=mix(stone,hue*light,.55f)*level;
                stone=mix(stone,skin,k.area*(1.f-moss));
            };
            grow(crusts(own.wide,bent,.19f,share,d0.height+.7f*grain.height,span));
            grow(crusts(own.small,close,.067f,share,grain.height+.6f*speck.height,span));
            grow(crusts(own.small,close+V(11.37f*.067f,5.41f*.067f,7.73f*.067f),.067f,share,grain.height+.6f*speck.height,span));
        }
        // The carpet shades the stone at its rim, most on the lower side,
        // and is dark between and under its cushions.
        const V climb=unturned(mottle.gradient)*(.28f/.29f)+c0.gradient*(.24f/.087f);
        const V along=climb-body*(dot(climb,body)/hi(.0625f,dot(body,body)));
        const V inward=along*(1.f/sqrtF(dot(along,along)+.04f));
        const F below=sat(.45f+.9f*dot(inward,up));
        const F rim=hi(smooth(-.075f,-.005f,brim),pad.shade)*(1.f-moss)*lives,edge=carpet*lives*smooth(.11f,.02f,brim);
        stone=stone*(1.f-(.32f+.42f*below)*rim);
        const F bright=sat(.05f+tuft_*tuft_+.24f*(tint-.5f)+.14f*grain.height+.16f*speck.height);
        V pelt=mix(V(.012f,.022f,.004f),mix(V(.050f,.082f,.013f),V(.118f,.150f,.030f),sat(.5f+.6f*mottle.height)),bright);
        // Pale young tips, and dark gaps between the shoots.
        pelt=mix(pelt,V(.176f,.205f,.052f),.55f*smooth(.72f,.98f,tip))*(1.f-.62f*smooth(.52f,.12f,tip))*(1.f-.45f*edge*below);
        stone=mix(stone,pelt,moss);
        // Water rises from the soil into the foot and dries off upward.
        const F foot=smooth(.26f,.0f,over)*(.35f+.65f*damp);
        stone=stone*(V(1.f)-V(.52f,.50f,.53f)*foot);
        block=mix(block,stone,film.slab);
        polish=mix(polish,.13f+.22f*mica*(1.f-moss)+.06f*chip.fresh*(1.f-moss)+.10f*foot*(1.f-moss)-.12f*moss,film.slab);
        const V bare=b.gradient*.150f+c0.gradient*.095f+d0.gradient*.040f+
            unturned(mottle.gradient*.130f+facet*.20f+chip.tilt*.95f)+bend*.90f;
        // Cushions have their own light and hide the small bumps below.
        const V chips=mix(bare,b.gradient*.080f+unturned(dome+grain.gradient*.13f+speck.gradient*.16f)+inward*(1.3f*edge),moss);
        V tangent=chips-body*(dot(body,chips)/hi(.0625f,dot(body,body)));
        tangent=tangent-up*hi(0.f,dot(up,tangent)-.65f*cosine);
        face=face+(body-normal-tangent)*film.slab;
    }
    // Forest-floor leaves already contribute to the bed colour. Apply
    // the same exposed area to the mineral and to the underlying cover.
    film.exposed=contact;
    film.mineral=sel(contact>0.f,bounded(block),V(0));
    normal=sel(contact>0.f,face*(1.f/sqrtF(hi(1.e-9f,dot(face,face)))),normal);
    const F free=1.f-contact;
    film.normal=mix(film.normal,normal,contact);
    film.herb=film.herb*free;
    film.carpet=film.carpet*free;
    film.polish=mix(film.polish,polish,contact);
}
}
