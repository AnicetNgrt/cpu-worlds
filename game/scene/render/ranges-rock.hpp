#pragma once
// Included by terrain.hpp in namespace peri::geo after terrestrial.hpp and brook.hpp. The face of new land (PERI_RANGES): rock, soil and broken stone
// take their colour from civ/colour/earth.hpp (aed957); this file only says WHERE they lie. Steep faces are bare, their ledges green, broken stone
// lies at their foot, water runs down them in dark streaks, lichen sits where it stays damp. Lake country stands on one kind of rock, grey granite.
namespace newland {
// 1 inside the square of a land, 0 outside, soft over the last tenth; walls: 1 between high walls, 0 between low hills.
inline F ground(V n,F& walls){
    F in(0.f);walls=F(0.f);
    for(const auto& l:shelter.lands){
        const auto& q=*l.q;
        if(q.kind!=2)continue;      // mountains (0) and canyons (1) have their own faces
        F up=n.x*float(q.c[0])+n.y*float(q.c[1])+n.z*float(q.c[2]);
        F u=(n.x*float(q.e[0])+n.y*float(q.e[1])+n.z*float(q.e[2]))*float(1e7/q.half),v=(n.x*float(q.f[0])+n.y*float(q.f[1])+n.z*float(q.f[2]))*float(1e7/q.half);
        F here=mask(smooth(1.f,.9f,hi(absF(u),absF(v))),up>0.f);
        in=hi(in,here);if(l.walls)walls=hi(walls,here);
    }
    return in;
}
// Colour of grass and herbs in land cut by ice, once the plant layer (plantMaterial) has mixed blade and straw: meadow only low down; above it heath
// and moss, olive and brown, patch by patch. Shade of the wood stays in it (the ratio to the blade it was mixed from is not touched much).
inline V sward(V herb,const Frame& f,const Intersection& hit,V n,F h,F footprint){
    if(shelter.lands.empty())return herb;
    F walls;const F in=ground(n,walls)*(1.f-landplants::inside(n));      // where the sheet knows the plants, their own colour stays
    if(!any(in>0.f))return herb;
    const F level=h-7790.f;const V solid=hit.dp+hit.up*(hit.field.raw-f.low);
    auto band=[&](int k){return brook::cell(f,k,solid,0x51ed27u)*smooth(.9f,.25f,footprint/float(wavelength[k]));};
    const F broad=band(8),fine=band(9),high=smooth(40.f,460.f,level+90.f*broad),turn=smooth(-.12f,.16f,.8f*fine+.5f*broad);
    const V meadow(.375f,.415f,.205f),mossy(.355f,.360f,.195f),heath(.385f,.310f,.250f);
    const V broadly=hit.field.bedGradient-n*dot(n,hit.field.bedGradient);const F ledge=smooth(.8f,1.5f,len(broadly));
    return mix(herb,mix(mix(meadow,mix(mossy,heath,turn),mix(F(.18f),F(.88f),high)),V(.300f,.335f,.190f),ledge),hi(.80f,ledge)*in);
}
// After terrestrial::close(), which reads shares and floor from the stored plant map. Returns the floor between the crowns.
inline V dress(terrestrial::Column& c,V exposed,const Frame& f,const Intersection& hit,V n,V ng,F h,F footprint){
    if(shelter.lands.empty())return exposed;
    F walls,in=ground(n,walls);
    if(!any(in>0.f))return exposed;
    const auto& s=hit.field;
    const F level=h-7790.f;
    if(conifersOnly()){
        // Colour and cover of the wood came from a mixture with broad and umbrella crowns; change both by what the conifers make of the same guilds.
        const F ice=iced(n);
        if(any((ice>0.f)&(c.trees>0.f))){
            const auto guilds=ecology::region(n);const F latitude=biosphere::latitude(n),drought=ecology::drought(guilds);
            const auto was=crownPopulation::estimate(guilds,latitude,h,drought,cover::active.regional(),cover::active.grouped());
            const auto now=crownPopulation::estimate(guilds,latitude,h,drought,cover::active.regional(),cover::active.grouped(),ice);
            auto part=[&](F a,F b){return mix(F(1.f),lo(3.f,a/hi(1.e-4f,b)),ice);};
            c.foliage=c.foliage*V(part(now.pigment.x,was.pigment.x),part(now.pigment.y,was.pigment.y),part(now.pigment.z,was.pigment.z));
            c.crowns=c.crowns*lo(1.f,part(now.section,was.section));
        }
    }
    // Land the ice has scoured is young and damp: no iron crust of old deserts, near (turf.hpp) or far.
    c.dry=c.dry*(1.f-.88f*in);
    F cosine=hi(.08f,dot(ng,n)),steep=sqrtF(hi(0.f,1.f-sq(cosine)))/cosine;
    V broad=s.bedGradient-n*dot(n,s.bedGradient);
    F run=len(broad);
    V face=ng-n*dot(ng,n);
    // The planet's axis is y: a face that leans to the equator looks to the sun.
    F sunny=sat(.5f+.5f*(-face.y*sel(n.y<0.f,F(-1.f),F(1.f)))*1.6f)*2.f-1.f;
    // Read on the map alone this noise is the same all the way down a wall: the track of water. In the block it is a patch.
    auto band=[&](int k,V p){return brook::cell(f,k,p,0x51ed27u)*smooth(.9f,.25f,footprint/float(wavelength[k]));};
    V solid=hit.dp+hit.up*(s.raw-f.low);
    const F solid8=band(8,solid),solid9=band(9,solid),solid10=band(10,solid);
    F patch=.60f*solid8+.50f*solid9+.35f*solid10;
    F wall=smooth(.80f,1.45f,run*.6f+steep*.4f+.22f*patch);
    // Water comes out of the wall at a point and runs down from there (ranges-seep.hpp).
    Tracks ran;if(any((wall*in)>0.f))ran=tracks(f,hit.dp,broad,level,footprint,patch);
    F streak=wall*ran.dark;
    // Where the soil has stayed in a niche: a patch of earth and moss, the place where the trees of the wall stand.
    const F niche=niched(brook::cell(f,8,hit.dp,NICHE+1u),brook::cell(f,9,hit.dp,NICHE),footprint);
    const F earthen=wall*walls*smooth(.02f,.20f,niche)*rootingSpace(run);
    F shore=smooth(3.2f,.3f,level);
    earth::Spot<F> q;
    q.metres=hi(1.f,c.elevation);q.relief=mix(F(.12f),F(1.f),walls);q.dry=c.dry;q.celsius=c.temperature;
    q.slope=steep;q.hollow=sat(.5f-.5f*patch)*2.f-1.f;q.sunny=sunny;q.wet=hi(shore,.85f*streak);q.fringe=patch;
    auto g=earth::ground<F>(n.x,n.y,n.z,q);
    auto v=[](const earth::Rgb<F>& a){return V(a.x,a.y,a.z);};
    V rock=v(g.rock),vein=v(g.rock2),soil=v(g.soil),scree=v(g.scree),sand=v(g.sand);
    {   // Ice leaves only hard old rock standing: grey granite under the lakes, granite and slate in the fjords. Fresh faces, without the brown crust
        // the rock of a warm plain has. A little of the province stays, so two lands are not the same grey. Roots of reflectance, dry.
        const auto& G=earth::ROCK[earth::GRANITE];const auto& L=earth::ROCK[earth::SLATE];const F dim=1.f-.30f*q.wet;
        auto of=[&](V a,const float* b,F t){V r;r.x=sqrtF(mix(a.x,F(b[0]),t));r.y=sqrtF(mix(a.y,F(b[1]),t));r.z=sqrtF(mix(a.z,F(b[2]),t));return r*dim;};
        F slate=walls*.9f*smooth(-.16f,.20f,s.sediment+.5f*patch),shield=F(.93f);
        const V face(.232f,.240f,.246f),band2(.318f,.312f,.300f);
        rock=mix(rock,of(face,L.rock,slate),shield);vein=mix(vein,of(band2,L.rock2,slate),shield);sand=mix(sand,of(V(G.sand[0],G.sand[1],G.sand[2]),L.sand,slate),shield);scree=mix(scree,of(face,L.rock,slate)*1.08f,shield);
        soil=mix(soil,soil*.12f+of(V(G.soil[0],G.soil[1],G.soil[2]),L.soil,slate)*.53f+of(V(G.sand[0],G.sand[1],G.sand[2]),L.sand,slate)*.35f,F(.97f));   // till: the rock itself, ground to flour by the ice
    }
    // Beds and veins, then lichen: pale crusts on dry faces, moss beside the water tracks and on the shaded side.
    F bed=smooth(-.05f,.30f,s.sediment+.35f*patch);
    rock=mix(rock,vein,.55f*bed)*(1.f+.16f*patch);
    {   // Joints: steep cracks run down a face (the noise of the map is the same all the way down), flat ones lie across it. Too fine for the pixel: their mean.
        // Few and long: a joint shows only in the parts of the wall where the rock is broken, and the flat ones follow the beds.
        // Water writes on a wall: black where it runs, pale lime and dust where it has dried beside it.
        rock=rock*(1.f-.40f*streak);
        rock=mix(rock,V(.64f,.645f,.63f),wall*.26f*ran.beside*(1.f-ran.dark)*sat(.5f+patch));
        // Iron weeps out of some seams and stains the wall below them.
        rock=mix(rock,V(.53f,.375f,.265f),wall*.46f*ran.rust*sat(.55f+1.4f*patch));
    }
    // A wall is stone first. In shade it carries thin grey crusts; green grows only where water comes down it, beside the black tracks, and on ledges.
    V moss=v(earth::lichen<F>(c.dry));const F stony=wall*walls;
    F damp=wall*ran.beside*(1.f-streak);
    moss=mix(moss,V(.455f,.462f,.440f),stony*(1.f-.80f*sat(1.6f*damp)));
    F grown=sat(g.moss*(.35f+1.5f*smooth(0.f,.30f,patch))*(1.f-.55f*stony)+.95f*damp*(1.f-.4f*sat(sunny))+.55f*stony*smooth(1.7f,.9f,run)*smooth(-.15f,.25f,patch)+.25f*(1.f-walls)*smooth(.02f,.28f,patch));
    grown=grown*smooth(.6f,3.4f,level);                       // the sea keeps its edge bare
    grown=grown*(1.f-.62f*stony*smooth(2.4f,3.6f,run)*(1.f-sat(1.5f*damp)));
    rock=mix(rock,moss,.70f*grown);if(const F pale=stony*.20f*smooth(2.2f,3.8f,run)*(1.f-streak);any(pale>0.f))rock=rock*(1.f+pale*sat(.6f+1.2f*band(8,hit.dp)));
    rock=mix(rock,mix(V(.300f,.275f,.235f),V(.300f,.325f,.185f),sat(.5f+1.6f*patch)),.80f*earthen);
    // A fall is wider than its brook: spray and side strands run down the rock beside it, broad where a ledge spreads them, thin where it gathers them.
    // The rock round it stays wet and dark. s.margin: metres to the water's edge on the map, known where the brook has shaped the ground (riverCover).
    F veil(0.f);
    {
        const F pouring=in*smooth(.95f,1.7f,run)*smooth(.0f,.06f,s.riverCover)*mask(F(1.f),s.bankSpan>0.f);
        if(any(pouring>0.f)){
            F fine=.55f*band(11,hit.dp)+.45f*band(10,hit.dp)+.35f*band(12,hit.dp);
            if(any((pouring>0.f)&(s.margin<19.f+15.f*s.bankSpan))){
                // The strands beside the sheet run down with it: the pattern of open-sheet.txt (brook.hpp), so nothing breaks off at the water's edge.
                const V down=norm(broad*(-1.f/hi(.05f,run))-n*lo(run,11.f)+V(.0001f));
                constexpr double turn=2.6;const double t0=f.riverTime/turn,t1=t0+.5;
                const float a0=float(t0-std::floor(t0)),a1=float(t1-std::floor(t1)),w0=1.f-std::abs(2.f*a0-1.f),even=2.7f/std::sqrt(w0*w0+(1.f-w0)*(1.f-w0));
                auto sheet=[&](float part,double number,uint32_t salt){
                    salt+=uint32_t(int64_t(std::floor(number)))*0x9e3779b9u;
                    V q=solid-down*F((part-.5f)*float(turn)*12.f);q=q-down*(dot(q,down)*.84f);
                    F sum=0;
                    for(int k=9;k<=12;++k){      // the finest strands only from close by: from afar they were hair, not water
                        const float w=float(wavelength[k]);const F seen=smooth(.45f*w,.10f*w,footprint)*(k==12?.6f:1.f);
                        if(any(seen>0.f))sum=sum+(k<11?.44f:.50f)*seen*brook::cell(f,k,q,salt+uint32_t(k)*0x3c6ef372u);
                    }
                    return sum;
                };
                fine=mix(fine,.30f*even*(w0*sheet(a0,t0,0x2f8d61c3u)+(1.f-w0)*sheet(a1,t1,0x71c9e4b5u)),F(.65f));
            }
            // Where the bed crosses the wall sideways the water leaves it over the whole length and fans out down the face.
            V course=s.stream-n*dot(n,s.stream);
            const F across=smooth(.18f,.62f,1.f-absF(dot(course,broad))/hi(1.e-5f,len(course)*run));
            // Every ledge throws the water out: below it the strands stand wide apart, above it they are gathered. A tall fall wets a broad strip of its wall.
            const F thrown=sat(.40f+.9f*solid8+1.1f*solid9);
            const F wide=5.f+9.f*thrown+s.bankSpan*(2.4f+7.5f*thrown+4.f*across)+4.f*across;
            const F off=hi(0.f,s.margin);
            veil=pouring*smooth(.10f,.95f,1.f-off/wide+.85f*fine-.22f*(1.f-thrown))*smooth(1.f,.55f,off/(1.35f*wide));
            const F soak=pouring*smooth(1.f,.15f,(off-.7f*wide+2.2f*patch)/(9.f+2.2f*s.bankSpan));
            rock=rock*(1.f-.66f*soak);rock=mix(rock,V(.27f,.30f,.20f),.16f*soak*(1.f-veil)*sat(.2f+1.3f*patch));
            const F core=pouring*smooth(.50f,.78f,1.f-off/wide+.55f*fine)*(.72f+.28f*smooth(-.30f,.26f,fine));
            rock=mix(rock,V(.89f,.92f,.94f),hi(.90f*core,.55f*veil*smooth(-.05f,.34f,fine)));
        }
    }
    // Black band of the tide line, then washed rock.
    rock=rock*mix(F(1.f),F(.40f),smooth(3.4f,1.6f,level+1.1f*patch)*smooth(-.9f,-.1f,level));
    // Above it the spray of winter storms has washed the wall pale, to no even height.
    rock=mix(rock,V(.60f,.595f,.57f),wall*.34f*smooth(2.6f,4.6f,level+1.1f*patch)*smooth(13.f,6.f,level+6.f*patch));
    // Shares: what is steep is bare, but every ledge keeps its turf. Broken stone lies where a wall ends.
    F bare=wall*(1.f-.72f*smooth(.62f,.34f,steep)*smooth(-.10f,.24f,patch)*smooth(2.1f,1.2f,run));      // turf in patches, never a line along a whole ledge
    // Under a wall that ends in the water lies what has fallen from it: broken stone in tongues, higher where a gully feeds it.
    F rubble=stony;if(any((rubble>0.f)&(level<53.f)))rubble=rubble*smooth(3.f,-3.f,level-(4.f+46.f*sat(.16f+1.2f*(.60f*band(8,hit.dp)+.55f*band(9,hit.dp)+.30f*band(10,hit.dp)))));else rubble=F(0.f);
    F fan=smooth(.46f,.62f,run)*smooth(1.02f,.80f,run)*smooth(-.18f,.16f,patch)*walls;
    // Lake country: whalebacks of naked granite on the crowns and along the shore.
    F back=(1.f-walls)*sat(smooth(.12f,.34f,patch+.25f*smooth(0.f,.5f,s.sediment))*.8f+smooth(4.5f,1.2f,level+1.6f*patch)*smooth(-.10f,.02f,patch+.06f));
    F lose=in*sat(hi(hi(hi(bare,.85f*fan),back),veil));
    F held(0.f),timber(0.f),tops(0.f);
    {   // The wood in groups and in the tracks of the water, as stands.hpp plants the single tree: what it leaves is grass.
        held=mask(clinging(niche,run,level),in>0.f);timber=c.trees;tops=c.crowns;
        // Reserve rooted niches before returning vacant canopy to grass.
        // Otherwise a niche larger than the grove spends the same area twice.
        const F stand=hi(held,mix(F(1.f),grove(f,hit.dp,run,footprint,level,alongside(s.riverCover,s.margin)),iced(n)));
        const F free=c.trees*(1.f-stand);
        c.trees=c.trees-free;c.grass=c.grass+free;c.crowns=c.crowns*stand;
    }
    F gone=(c.grass+c.soilCover)*lose;
    c.grass=c.grass*(1.f-lose);c.soilCover=c.soilCover*(1.f-lose);
    F thin=in*sat(bare*.9f+back*.75f);const F kept=hi(c.trees*(1.f-thin),timber*held),top=hi(c.crowns*(1.f-thin),tops*held);gone=gone+c.trees-kept;c.trees=kept;      // in the niches of a wall trees hold on
    c.rock=hi(0.f,c.rock+gone);c.cover=c.grass+c.trees;
    c.bedrock=mix(c.bedrock,mix(rock,mix(scree*(1.f+.14f*patch),V(.52f,.52f,.505f)*(any(rubble>0.f)?hi(.30f,1.f+1.15f*(.8f*solid9+solid10+.9f*band(11,solid)+.6f*band(12,solid))):F(1.f)),rubble)*mix(F(1.f),F(.55f),smooth(3.4f,1.6f,level+1.1f*patch)),sat(hi(fan*(1.f-bare),rubble))),in);
    c.soil=mix(c.soil,mix(mix(soil,sand,smooth(2.4f,.8f,level)),mix(rock*.86f,V(.262f,.246f,.205f),sat(.5f+1.5f*patch)),.88f*stony),in);
    V under=mix(exposed*exposed,terrestrial::floorPower(c),in),both=mix(under,c.foliage*c.foliage,top);
    c.crowns=top;
    const auto here=in>0.f;auto pick=[&](V a,V b){return V(sel(here,a.x,b.x),sel(here,a.y,b.y),sel(here,a.z,b.z));};
    c.albedo=pick(terrestrial::rootPower(both),c.albedo);
    return pick(terrestrial::rootPower(under),exposed);
}
// Share of a place that belongs to land cut by ice: there a soil rule for the whole planet (landcover.hpp) has nothing to paint (fjordrock-patch.py).
inline F own(V n){F walls;return shelter.lands.empty()?F(0.f):ground(n,walls);}
}
