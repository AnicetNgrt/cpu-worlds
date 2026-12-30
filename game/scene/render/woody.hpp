// Inside Garden. Keep one bark coordinate system along a living trunk,
// including the bending joints and buttress roots. Explicit branch
// coordinates avoid world-space precision loss on submillimetre grooves.
struct Spine {
    Vec foot,lower,upper,tip;
    Spine(Vec base,Vec up,Vec bend,Vec east,float height,bool pine,double timestamp,float phase,float leaning=1.f){
        foot=step(base,up,-std::min(.68f,.137f*height));
        const float palm=std::min(1.f,std::max(0.f,leaning-1.f));
        lower=step(step(base,up,.313f*height),bend,height*(pine?.004f:.008f+.018f*palm)*leaning);
        upper=step(step(base,up,.603f*height),bend,height*(pine?.017f:.045f+.018f*palm)*leaning);
        // Use the roost and collision phase across the full clock range.
        Vec wind=scale(east,float((.001+.0047*std::sin(timestamp*.96+phase))*height));
        tip=step(step(step(base,up,.922f*height),bend,height*(pine?.013f:.109f)*leaning),wind,1.f);
    }
};
struct Bole {
    Vec base,up;
    float girth,seed;
    int form;
    float inverseHeight=0.f,inverseCrown=0.f;
    Vec light[4]{};
    Vec stain{};
    Vec path[4]{};
    bool pale=false;   // birch
};
std::vector<Bole> boles;
// Periderm over the first growth layer. Bark gets coarser and darker
// as its radius increases. The same seed, species and cambial radius
// tint the root collar, living branches and low-resolution shaft.
inline static Vec weathering(int form,float girth,float seed){
    constexpr Vec waxes[8]={
        {.744f,.791f,.812f},{.889f,.953f,.993f},{.747f,.813f,.913f},{.819f,.813f,.792f},
        {.667f,.695f,.677f},{.984f,1.071f,1.142f},{.726f,.753f,.711f},{.786f,.827f,.861f}
    };
    float coat=.894f+.187f*seed-.136f*smooth1((girth-.084f)/.311f);
    return scale(waxes[form],coat);
}
inline static Vec paper(int form){
    return form==5?Vec{.636f,.609f,.546f}:Vec{.356f,.262f,.191f};
}
inline static Vec barkMean(int form,float girth,float seed){
    Vec stain=weathering(form,girth,seed);
    float age=.366f+.236f*seed;
    Vec rind=blend({.161f,.103f,.068f},{.682f,.586f,.471f},age);
    Vec dry{rind.x*stain.x,rind.y*stain.y,rind.z*stain.z};
    if(form==5||form==7)dry=blend(dry,paper(form),.194f);
    return dry;
}

// Resolve the sky and both directional sources at the nearest point
// on the shared stem. The clump integral is less representative out
// on a lateral. Release it toward the open sky at the crown margin.
inline V conduct(const Bole& tree,V p,V d,F t,V paint,V normal,F ao,F rough,F beam)const{
    V up(tree.up);
    F h=dot(p,up);
    F s=sat(h*tree.inverseHeight)*3.f;
    F radius=dot(p-up*h,p-up*h)*tree.inverseCrown;
    V a=mix(V(tree.light[0]),V(tree.light[1]),sat(s));
    V b=mix(V(tree.light[2]),V(tree.light[3]),sat(s-2.f));
    V vis=mix(a,b,sat(s-1.f));
    F w=smooth(1.03f,.043f,radius);
    // The local directional shadow map already resolves the primary
    // sun on nearby wood. Do not count those same needles twice.
    F direct=1.f+w*(vis.x-1.f)*(1.f-dapple.gate(t));
    F companion=1.f+w*(vis.y-1.f)*(1.f-dapple.emberGate(t));
    F sky=1.f+w*(vis.z-1.f);
    V power=foliage::flux.shade<0>(paint,normal,-d,d*t,ao,rough,beam*direct);
    auto& light=foliage::flux.sample;
    if(foliage::localReturn&&foliage::localReturn->cover){
        // The shared aperture already includes this tree. Apply
        // only the extra closure resolved by the bole's own rays.
        F visible=1.f-foliage::localReturn->closure(d*t);
        sky=lo(1.f,sky/hi(.00001f,visible));
    }
    V drop=light.sky*(1.f-sky);
    light.sky=light.sky*sky;
    if(foliage::flux.skyAtCrown().warm){
        drop=drop+light.second*(1.f-companion);
        light.second=light.second*companion;
    }
    return power-drop;
}
inline static V periderm(const Bole& tree,V p,V d,F width,V& n,F& ao,F& rough){
    V trunkUp(tree.up);
    F height=dot(p,trunkUp);
    V radial=p-trunkUp*height;
    // Broad plates, fissures in the outer bark and finer weathered pores
    // use a common anisotropic scale. The surface gradient is sampled
    // tangentially to preserve the direction of local growth.
    float seed=tree.seed;
    // Bark thickness, cork porosity and growth along the stem vary
    // with family. Some peel along the grain, others lift in bands.
    constexpr float coarse[8]={1.15f,.93f,1.19f,1.71f,.82f,.754f,1.051f,1.38f};
    constexpr float bands[8]={1.33f,.871f,1.832f,1.27f,.836f,1.776f,.723f,1.225f};
    float size=coarse[tree.form]/(.061f+std::min(.21f,tree.girth));
    float spacing=bands[tree.form];
    V broad=radial*(1.73f*size)+trunkUp*(height*(1.41f*spacing)+seed*9.83f);
    F plate=noise(broad);
    V fiber=radial*(5.73f*size)+trunkUp*(height*(3.71f*spacing)+seed*2.83f)+V(.296f,.17f,.27f)*plate;
    V tangent=cross(n,trunkUp);
    tangent=tangent*(1.f/sqrtF(.003f+dot(tangent,tangent)));
    F stripe=noise(fiber);
    F fine=0,grain=0,pores=0;
    if(any(width<.023f))fine=noise(fiber*3.67f+V(.347f,.231f,.117f)*stripe)*smooth(.023f,.0033f,width);
    if(any(width<.0071f))grain=noise(fiber*12.6f+V(.31f,.17f,.241f)*fine)*smooth(.0071f,.0011f,width);
    if(any(width<.0021f))pores=noise(p*923.f+V(.21f,.31f,.19f)*grain)*smooth(.0021f,.00041f,width);
    F channel=stripe+.217f*fine+.113f*grain+.073f*plate;
    F groove=bell(channel*9.44f);
    F flake=absF(channel);
    F ridge=bell((grain+.35f*fine)*6.29f)*smooth(.006f,.0009f,width);
    if(any(width<.026f)){
        F offset=noise(fiber+tangent*.087f)-stripe;
        F pull=channel/(.083f+absF(channel));
        F gradient=(offset*pull*(4.21f+11.7f*groove)+.41f*fine+.28f*grain+.136f*pores);
        // Above its cracked foot a birch is smooth: paper, not plates.
        if(tree.pale)gradient=gradient*(1.f-.62f*smooth(.55f,1.05f,height));
        // A raised bark flake can lean behind the geometric silhouette.
        // Its back is inside the tree. Before two-sided foliage lighting,
        // limit only the projection loss along the outgoing direction.
        // The linear part joins 2h-h*h/loss with equal derivative.
        // At grazing incidence keep 1/32 of the unperturbed cosine.
        V raised=n-tangent*(smooth(.026f,.0031f,width)*gradient)-trunkUp*(.079f*grain+.092f*pores);
        F face=hi(0.f,-dot(n,d)),loss=face+dot(raised,d);
        F h=face*(31.f/64.f);
        if(any(loss>h)){
            F fold=hi(0.f,loss-h)/hi(1.e-18f,loss);
            raised=raised+(n-raised)*sq(fold);
        }
        n=norm(raised);
    }
    F age=sat(.366f+.236f*seed+.191f*plate+.251f*stripe+.21f*fine+.23f*grain+.21f*pores);
    V cambium=mix(V(.161f,.103f,.068f),V(.682f,.586f,.471f),age);
    F seam=smooth(.294f,.51f,flake+.21f*ridge+.214f*fine);
    cambium=mix(cambium,V(.627f,.601f,.487f),seam*.381f);
    cambium=cambium*V(tree.stain);
    if(tree.form==5||tree.form==7){
        F close=smooth(.118f,.026f,width);
        V husk(paper(tree.form));
        if(any(width<.118f)){
            F flap=noise(radial*(2.163f*size)+trunkUp*(height*16.1f+.678f*plate+seed));
            F peel=smooth(.239f,.688f,flap+.367f*stripe-.281f*grain);
            F line=bell(12.f*(flap+.267f*stripe-.171f));
            cambium=mix(cambium,husk,.194f+.404f*close*peel);
            cambium=cambium*(1.f-.39f*line*close);
        }else cambium=mix(cambium,husk,F(.194f));
    }
    if(tree.pale)cambium=birch::bark(radial,trunkUp,height,width,seed,tree.girth);
    F grow=noise(p*3.31f+V(seed*6.f));
    F lichen=smooth(.34f,.661f,grow+.263f*fine+.491f*grain+.233f*pores-.631f*plate);
    F moss=smooth(1.71f,.032f,height+.38f*plate-.264f*fine-.37f*grain);
    V fungus=mix(V(.139f,.242f,.071f),V(.571f,.617f,.349f),sat(.38f+.72f*grain+.261f*pores+.42f*plate));
    V coat=mix(cambium,fungus,sat(.786f*lichen+.744f*moss)*(tree.pale?.30f:1.f));
    const F deep=tree.pale?.494f-.364f*smooth(.55f,1.05f,height):F(.494f);
    ao=(1.f-deep*groove-.187f*ridge)*(.57f+.43f*smooth(-.04f,.78f,height));
    if(tree.form==2){
        // Old frond bases leave permanent fibrous scars on this trunk.
        // Each surviving boot has a different azimuth. Carry its rim
        // around the stem as a low arch, veiled at subpixel pitches.
        float pitch=.112f+.384f*tree.girth;
        F rank=height/pitch+seed*3.1f+.092f*plate;
        F order=floorF(rank);
        F phase=order*2.39996323f+seed*5.31f;
        V spoke(sine(phase),sine(phase+2.0944f),sine(phase+4.18879f));
        F aligned=dot(n,spoke);
        F rib=rank-order-.517f-.193f*aligned-.041f*fine;
        F rim=bell(9.71f*rib);
        F boot=bell(4.1f*rib)*smooth(-.114f,.884f,aligned);
        F keep=smooth(.41f,.112f,width/pitch)*smooth(.13f,.64f,height);
        F recent=smooth(.066f,.711f,height*tree.inverseHeight);
        V fibre=V(.336f,.293f,.212f)*(.826f+.36f*stripe+.12f*pores);
        coat=mix(coat,fibre,keep*(.17f*rim+.58f*recent*boot));
        coat=coat*(1.f+keep*(.161f*boot-.226f*rim));
    }
    rough=.193f+.547f*lichen;
    return coat;
}
// Branch collars are continuous woody tissue. Follow the actual
// three swept trunk pieces through lean and wind. On the first
// radius of an emerging limb, inherit the parent's grain and light
// projection. No halo geometry, extra opacity or depth change.
inline static void collar(const Bole& tree,V p,V d,float r,F pitch,F alpha,
                           V& paint,V& n,F& ao,F& rough,F& beam){
    V up(tree.up);
    V radial=p-up*dot(p,up);
    float reach=.118f/tree.inverseHeight+tree.girth+1.23f*r;
    auto valid=(alpha>0.f)&(dot(radial,radial)<reach*reach);
    if(!any(valid))return;
    V nearest(0.f);
    F best=1.e10f;
    constexpr float size[3]={1.f,.774f,.51f};
    for(int i=0;i<3;i++){
        Vec line=diff(tree.path[i+1],tree.path[i]);
        float base=tree.girth*size[i];
        float dr=-.256f*base;
        V a=p-V(tree.path[i]);
        F f=sat((dot(a,V(line))+base*dr)*(1.f/std::max(.000001f,dot3(line,line)-dr*dr)));
        V v=a-V(line)*f;
        F gap=sqrtF(hi(.000000001f,dot(v,v)))-(base+dr*f);
        auto better=gap<best;
        nearest=sel(better,v,nearest);
        best=sel(better,gap,best);
    }
    float band=std::max(.0001f,1.22f*r);
    if(!any(valid&(best<band)))return;
    F contact=mask(smooth(band,0.f,best),valid);
    V parent=nearest*(1.f/sqrtF(hi(.00000001f,dot(nearest,nearest))));
    F pao=0,prough=0;
    V coat=periderm(tree,p,d,pitch,parent,pao,prough);
    // A neighbouring ray can enter the collar while this one is clear.
    // Leave unblended branch normals unchanged through the fast exit.
    n=sel(contact>0.f,norm(mix(n,parent,.89f*contact)),n);
    paint=mix(paint,coat,contact);
    ao=ao+contact*(pao-ao);
    beam=beam+contact*(pao-beam);
    rough=rough+contact*(prough-rough);
}
inline void trunk(const Blade& b,V center,V axis,V d,F pixel,V& color,F& depth,const Focus::Packet* offset=nullptr)const{
    const auto& tree=boles.at(size_t(-b.seed)-1);
    // The buttress, mature bole and younger shoots share one swept
    // support. Only the fully resolved bark gets the heavier shader.
    ShootHit hit(center,axis,d,b.length,b.radius,.744f);
    F location=focus.travel(hit.t,offset),axisDepth=focus.travel(hit.along,offset);
    F widthR=hi(.00000001f,hit.radius*hi(.000001f,location*pixel));
    F pitch=hi(.000001f,location*pixel);
    auto possible=(location>0.f)&(axisDepth-b.radius-b.length<depth*1.e6f)&(hit.dist<hit.lineBound(pitch));
    if(!any(possible))return;
    F alpha=mask(hit.lineArea(pitch)*b.fade,possible);
    if(!any(alpha>0.f))return;
    F tip;
    F front=hit.front(.093f*widthR,tip),t=focus.travel(front,offset);
    alpha=mask(alpha,(t>0.f)&(t<depth*1.e6f));
    if(!any(alpha>0.f))return;
    t=sel(alpha>0.f,t,location);
    V point=d*sel(alpha>0.f,front,hit.t);
    V local=point-center;
    V n=norm(local-axis*tip);
    V root(tree.base);
    if(offset)root=root-offset->shift;
    V p=point-root;
    F ao=0,rough=0;
    V coat=periderm(tree,p,d,hi(.0000001f,pixel*t),n,ao,rough);
    const metropolis::LampWanted lampsFor_(alpha>0.f,11);V power=conduct(tree,p,d,t,coat,n,ao,rough,ao);
    if(foliage::branchLight.active)foliage::branchLight.lay(power,alpha,t,sel(alpha>.5f,t*1.e-6f,depth),depth);
    else{
        color=foliage::flux.composite(color,power,alpha,t);
        depth=sel(alpha>.5f,t*1.e-6f,depth);
    }
}

// Clustered bracket fungi colonise the sides of older trees. A cap has
// a sunlit growth margin and a pale, radially fluted lower surface.
void shelves(Vec base,Vec up,Vec east,Vec north,Vec bend,float height,float girth,
             float fertility,float fade,uint32_t code){
    Dice rng{mixBits(code^0x61b953u)};
    if(rng()>.083f+.173f*fertility||girth<.024f)return;
    const int fans=3+int(5*rng());
    float a=6.283185f*rng(),h=height*(.019f+.192f*rng());
    float tone=rng();
    for(int i=0;i<fans;i++){
        float phi=a+.93f*rng()+i*.466f;
        Vec side=add(scale(north,std::cos(phi)),scale(east,std::sin(phi)));
        float age=.68f+.45f*rng();
        float r=(.044f+girth*.53f)*age;
        Vec center=step(step(step(base,up,h),bend,.022f*h),side,girth*.966f);
        Vec tilt=unit(step(up,side,.291f*(rng()-.43f)));
        // Hoof fungus on birch: small, thick, grey. A tone above two asks for it.
        if(birch::is(leafFamily)){
            const float thick=.167f+.172f*rng();const float shade=limit(tone+.143f*(rng()-.52f));
            addBlade(view,center,tilt,.55f*r,.55f*r*(thick+.45f),fade,2.f+shade,20);
        }else{
            // A shelf is two hands wide at most and thick at its root, brown to grey: a tone above four asks for it.
            r=.190f*(1.f-std::exp(-r*3.f));
            // It grows out of the bark: a third of it past the trunk, and past the flare of the foot.
            center=step(center,side,.38f*r+.06f*girth);
            const float thick=.30f+.16f*rng();const float shade=limit(tone+.143f*(rng()-.52f));
            addBlade(view,center,tilt,r,r*thick,fade,4.f+shade,20);
        }
        h+=r*(.571f+.832f*rng());
    }
}
inline void poreCap(const Blade& b,V d,F pixel,V& color,F& depth,F t,F dist,F inv)const{
    F half=hi(.0000001f,b.radius*pixel*t);
    F hit=t-sqrtF(hi(-dist,.061f*half)*inv);
    auto visible=(hit>0.f)&(hit<depth*1.e6f)&(dist<half);
    if(!any(visible))return;
    V axis(b.axis),p=d*hit-V(b.center);
    F v=dot(p,axis);
    V n=norm(p+axis*(v*b.metric));
    V local=p*(1.f/b.radius);
    F radius=len(local-axis*(v/b.radius));
    F relief=noise(local*3.67f+V(b.seed*17.27f));
    F wrinkle=noise(local*13.7f+V(.153f,-.21f,.173f)*relief)*smooth(.28f,.043f,pixel*t/b.radius);
    F ring=sine(radius*34.7f+3.1f*relief+wrinkle*.79f+4.71f*b.seed);
    F grain=.23f*relief+.229f*wrinkle+.091f*ring;
    F edge=smooth(.763f,.977f,radius+.071f*wrinkle);
    F underside=smooth(.057f,-.34f,v/b.length);
    F band=sat(.143f+radius*.53f+grain);
    V fiber=mix(V(.437f,.238f,.083f),V(1.047f,.921f,.694f),sat(.52f+.426f*wrinkle));
    V honey=mix(V(.319f,.083f,.028f),V(1.147f,.584f,.137f),band);
    V cap=mix(honey,V(.641f,.316f,.234f)*(.71f+band*.69f),b.seed);
    cap=mix(cap,fiber,sat(.859f*edge+underside));
    V radial=local-axis*(v/b.radius);
    V tangent=norm(cross(radial,axis)+V(.00001f));
    F w=hi(.00001f,pixel*t/b.radius);
    F capDetail=smooth(.027f,.0093f,w);
    if(any(capDetail>0)){
        // A succession of darker scalloped rims marks seasonal growth.
        // Taper the spore layer by the surface-space pixel footprint.
        F bands=sine(radius*78.5f+8.41f*relief+wrinkle*2.1f+2.31f*ring);
        V annulus=radial*71.f+axis*(v/b.length*11.f+3.1f*wrinkle);
        F fibre=noise(annulus+V(.117f,.634f,.317f));
        F pore=noise(annulus*3.81f+V(.216f,.711f,.493f))*smooth(.0051f,.0018f,w);
        F rim=smooth(.517f,.994f,bands+.426f*fibre+.32f*pore);
        V chalk=mix(V(.693f,.482f,.273f),V(.973f,.871f,.639f),sat(.427f+.41f*fibre+.641f*pore));
        F slot=absF(fibre+.463f*pore);
        F spores=bell(6.917f*slot)*smooth(.0167f,.0032f,w);
        V resin=mix(V(.153f,.059f,.014f),V(.769f,.283f,.071f),
                    sat(.384f+.237f*relief+.298f*wrinkle+.127f*bands+.372f*fibre+.477f*pore));
        V bark=mix(resin,chalk,sat(.311f*rim+.874f*edge+underside));
        cap=mix(cap,bark*(.984f-.114f*spores),capDetail);
        n=norm(n+tangent*(capDetail*(.407f*fibre+.196f*pore))+
             radial*(capDetail*(.137f*bands+.224f*wrinkle+.181f*pore)));
    }
    if(b.seed>=4.f){
        F zone=sine(radius*17.f+2.7f*relief),old=F(b.seed-4.f);
        cap=mix(mix(V(.235f,.165f,.110f),V(.300f,.270f,.235f),old),mix(V(.400f,.295f,.195f),V(.440f,.405f,.350f),old),sat(.5f+.34f*zone+.5f*wrinkle));
        cap=mix(cap,V(.500f,.430f,.325f),sat(edge*.55f+.6f*underside));
    }else if(b.seed>=2.f){
        F zone=sine(radius*21.f+2.7f*relief);
        cap=mix(V(.33f,.30f,.27f),V(.50f,.46f,.40f),sat(.5f+.32f*zone+.5f*wrinkle));
        cap=mix(cap,V(.60f,.50f,.37f),sat(edge*.7f+.6f*underside));
    }
    F alpha=mask(sat(.5f-.5f*dist/half)*b.fade,visible);
    const metropolis::LampWanted lampsFor_(alpha>0.f,12);V power=b.seed>=4.f?foliage::flux.shade<0>(cap,n,-d,d*hit,.72f,.16f):foliage::flux.shade<1>(cap,n,-d,d*hit,.87f,.62f);
    color=foliage::flux.composite(color,power,alpha,hit);
    depth=sel(alpha>.5f,hit*1.e-6f,depth);
}
