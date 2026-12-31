// Inside Garden, after growTree's helpers. Floor of a wood: one standing birch
// in fourteen and one other tree in ten has a fallen neighbour of its kind. The trunk tapers, bends a little and
// lies in the soil under its two ends. It leaves the picture by its own
// thickness in pixels.
struct Grove {bool fern=false,reed=false;} grove;
struct Log {
    static constexpr float taper=.9f;              // of each of its pieces
    // Height of the axis over the soil. The trunk has sunk three centimetres
    // deeper than a third of its radius. The walker's fallen-log.mjs has the
    // same numbers.
    static float seat(float r){return std::max(.34f*r,.66f*r-.03f);}
    Bole tree;                                     // its light, up runs from the foot to the thin end
    Vec ground{},end[2]{},out[2]{};                // both broken faces, from the eye
    float radius[2]{},tear[2]{};                   // splinters in radii
};
std::vector<Log> logs;
// Numbers below this one name a log and not a standing trunk.
static constexpr float lyingSeed=4194304.f;
// Height of the real soil over the plane of the tree at three places. It
// is kept only for the very same question: the eye, the three places, the
// slope and the tree, every bit. Anything else would let the picture depend
// on what the thread drew before.
void bedOf(const Vec (&at)[3],Vec normal,uint32_t key,float (&rise)[3])const{
    struct Seat {double eye[3]{1.e300,0,0};float asked[12]{};uint32_t key=0;float rise[3]{};};
    static thread_local Seat seats[256];
    const float asked[12]={at[0].x,at[0].y,at[0].z,at[1].x,at[1].y,at[1].z,at[2].x,at[2].y,at[2].z,normal.x,normal.y,normal.z};
    static_assert(sizeof(view.nearEye)==sizeof(Seat::eye));
    Seat& s=seats[key&255u];
    if(s.key!=key||std::memcmp(s.eye,view.nearEye,sizeof s.eye)||std::memcmp(s.asked,asked,sizeof asked)){
        std::memcpy(s.eye,view.nearEye,sizeof s.eye);std::memcpy(s.asked,asked,sizeof asked);s.key=key;
        for(int i=0;i<3;i++){
            const double p[3]={view.nearEye[0]*1.e6+at[i].x,view.nearEye[1]*1.e6+at[i].y,view.nearEye[2]*1.e6+at[i].z};
            const double r=std::sqrt(p[0]*p[0]+p[1]*p[1]+p[2]*p[2]);
            Frame site;
            site.atSite(0,p[0]/r,p[1]/r,p[2]/r);
            const float lift=float(planets[0][0]*1.e6+site.scalarHeight*1.e6-r);
            s.rise[i]=std::clamp(lift*std::max(.5f,dot3(site.up,normal)),-.9f,.9f);
        }
    }
    for(int i=0;i<3;i++)rise[i]=s.rise[i];
}
// What gathers along a trunk on the ground: blades that grow up against it and
// brown leaves that the wind has left there. With distance they sink into the
// soil one by one, none of them turns into a veil.
void lodged(const Vec* spine,const float* radius,int pieces,Vec normal,Vec along,Vec side,float length,uint32_t key){
    if(!leafColumns)return;
    const float lens=footLens(view);
    const Vec up=radialUp,east=unit(cross3(std::abs(up.y)>.96f?Vec{1,0,0}:Vec{0,1,0},up)),north=cross3(up,east);
    const float water=community::shootWater(stress,0.f,0.f);
    const Vec living=scale(community::culm<Vec>(water,.60f,90.f,0.f,20.f,10.f),.92f);
    const auto old=insideShoot;
    // The line where the bark enters the soil.
    auto seam=[&](float u,float s,float& r){
        const float q=std::min(pieces-.001f,u*pieces);
        const int i=int(q);
        r=radius[i]+(q-i)*(radius[i+1]-radius[i]);
        const float sunk=Log::seat(r);
        return step(step(blend(spine[i],spine[i+1],q-i),normal,-sunk),side,s*std::sqrt(r*r-sunk*sunk));
    };
    const int tufts=int(length*11.f);
    for(int j=0;j<tufts;j++){
        Dice f{mixBits(key^uint32_t(j+1)*0x9e3779b9u)};
        const float gap=f();
        if(gap<.30f)continue;
        const float u=(j+f())/tufts,s=j&1?1.f:-1.f,out=f(),grown=f(),lean=f(),drift=f(),turn=f();
        float r;
        const Vec root=step(step(seam(u,s,r),side,s*(.008f+.055f*out)),normal,-.006f);
        if(outside(focus.camera(root),.34f))continue;
        const float near=std::sqrt(dot3(root,root))*lens;
        const float high=(.11f+.15f*grown)*(1.f-smooth1((near-7.f-3.f*gap)*.25f));
        if(high<.012f)continue;
        const Vec press=step(scale(side,-s*(.16f+.34f*lean)),along,.36f*(drift-.5f));
        insideShoot={root,up,1.f/(.84f*high),0.f,0.f,.42f};
        runners(root,up,east,north,normal,press,living,Dice{mixBits(f.h)},4+int(3.f*grown+1.5f*out),high,.0040f,.046f,
                6.2831853f*turn,.42f,water,.45f,1.f,[&](auto... args){patch(args...);},0.f,smooth1((near-4.f)*.4f));
    }
    insideShoot={};
    const int scraps=int(length*13.f);
    for(int j=0;j<scraps;j++){
        Dice f{mixBits(key^uint32_t(j+1)*0xc9d247edu)};
        const float u=f(),s=f()<.5f?1.f:-1.f,out=f(),turn=6.2831853f*f(),tone=f(),curl=f(),size=f(),late=f();
        float r;
        Vec at=step(seam(u,s,r),side,s*(.004f+.17f*out*out));
        if(outside(focus.camera(at),.06f))continue;
        const float near=std::sqrt(dot3(at,at))*lens;
        const float span=(.026f+.026f*size)*(1.f-smooth1((near-4.5f-2.f*late)*.5f));
        if(span<.004f)continue;
        // The nearest ones stand up against the bark.
        const Vec face=unit(step(step(normal,side,s*1.15f*(1.f-smooth1(out*2.2f))),along,.5f*(curl-.5f)));
        Vec axis=add(scale(along,std::cos(turn)),scale(side,std::sin(turn)));
        axis=unit(step(axis,face,-dot3(axis,face)));
        const Vec across=cross3(axis,face);
        const float width=span*(.29f+.12f*tone),rise=span*(.05f+.20f*curl);
        at=step(at,normal,.003f+.36f*span*std::abs(dot3(axis,normal)));
        const Vec start=step(at,axis,-.5f*span),end=step(at,axis,.5f*span),mid=step(at,face,rise);
        const Vec brown=blend({.215f,.130f,.055f},{.545f,.375f,.160f},tone),tip=blend(brown,{.40f,.24f,.10f},late);
        const Vec first=diff(mid,start),last=diff(end,mid),joint=scale(add(first,last),.5f);
        patch(start,mid,across,.12f*width,width,scale(brown,.72f),brown,1.f,turn,1,0.f,.5f,step(scale(first,1.5f),joint,-.5f),joint,17);
        patch(mid,end,across,width,.05f*width,brown,tip,1.f,turn,1,.5f,.5f,joint,step(scale(last,1.4f),joint,-.4f),17);
    }
    insideShoot=old;
}
void fallen(Vec base,Vec normal,float height,float girth,float dist,uint32_t key,int form,bool pale){
    Dice d{mixBits(key^0x57a1b3c9u)};
    if(d()>(pale?.071f:.10f))return;
    const float turn=d()*6.283185307f,away=d(),span=d(),bark=d();
    const float r=std::max(.045f,girth*(.72f+.25f*away)),pixels=2.f*r*focal/std::max(.23f,dist);
    const float fade=smooth1((pixels-.7f)/1.6f);
    if(fade<=0.f||collector.tracing)return;
    Vec east=unit(cross3(std::abs(normal.y)>.96f?Vec{1,0,0}:Vec{0,1,0},normal)),north=cross3(normal,east);
    Vec along=add(scale(east,std::cos(turn)),scale(north,std::sin(turn))),side=cross3(normal,along);
    const float length=std::min(pale?8.f:15.f,(.42f+.30f*span)*height);
    const Vec foot=step(base,side,1.f+1.6f*away);
    // Beside this share it still casts on the crown maps, as in the whole
    // picture. Only what the whole picture leaves out is left out here.
    const Vec middle=step(foot,along,.5f*length),seen=focus.camera(middle);
    const float room=.5f*length+1.4f,edge=(view.h+5.f)*view.tanHalf/view.h;
    if(std::abs(dot3(view.up,seen))>dot3(view.forward,seen)*edge+room*std::sqrt(1.f+edge*edge))return;
    if(outside(seen,room)&&!dapple.near.reaches(middle,room+1.6f)&&!dapple.glade.reaches(middle,room+1.6f))return;
    // Both ends rest on the soil that is there and have sunk into it.
    float rise[3]{};
    if(dist<70.f){
        const Vec at[3]={foot,step(foot,along,.5f*length),step(foot,along,length)};
        bedOf(at,normal,key,rise);
    }
    constexpr int pieces=5;
    const float bend=d(),hand=d();
    const float bow=length*(.018f+.030f*bend)*(hand<.5f?-1.f:1.f);
    const float sag=std::clamp(rise[1]-.5f*(rise[0]+rise[2]),-.10f,.14f);
    float radius[pieces+1];
    Vec spine[pieces+1];
    for(int i=0;i<=pieces;i++){
        const float u=i/float(pieces),arch=4.f*u*(1.f-u);
        radius[i]=i?radius[i-1]*Log::taper:r;
        spine[i]=step(step(step(foot,along,length*u),side,bow*arch),normal,rise[0]+u*(rise[2]-rise[0])+sag*arch+Log::seat(radius[i]));
    }
    logs.emplace_back();
    Log& log=logs.back();
    log.tree=Bole{spine[0],unit(diff(spine[pieces],spine[0])),r,bark,pale?5:form};
    auto& trunk=log.tree;
    trunk.stain=weathering(trunk.form,r,bark);
    trunk.pale=pale;
    for(int i=0;i<4;i++)trunk.path[i]=scale(diff(spine[pieces],spine[0]),i/3.f);
    trunk.inverseHeight=1.f/length;
    trunk.inverseCrown=1.f/9.f;
    for(auto& light:trunk.light)light={.82f,.82f,.70f};
    log.ground=normal;
    log.end[0]=spine[0];log.end[1]=spine[pieces];
    log.out[0]=unit(diff(spine[0],spine[1]));log.out[1]=unit(diff(spine[pieces],spine[pieces-1]));
    log.radius[0]=radius[0];log.radius[1]=radius[pieces];
    // One in three was sawn at the foot. All others broke in the wind.
    log.tear[0]=d()<.34f?.05f:1.1f+.9f*d();
    log.tear[1]=1.5f+1.2f*d();
    const float stem=-(lyingSeed+float(logs.size()));
    for(int i=0;i<pieces;i++){
        wood(spine[i],spine[i+1],radius[i],fade,stem);
        dapple.limb(spine[i],spine[i+1],radius[i]);
    }
    // Stubs of the limbs that broke off, more of them toward the crown.
    const int stubs=3+int(d()*3.f);
    for(int j=0;j<stubs;j++){
        const float u=.98f*(j+.25f+.6f*d())/stubs,q=std::min(pieces-.001f,std::sqrt(u)*pieces);
        const int i=int(q);
        const float a=(d()-.5f)*2.7f,own=radius[i]*(.17f+.15f*d()),reach=radius[i]*(1.25f+2.2f*d()*d());
        const Vec from=blend(spine[i],spine[i+1],q-i);
        const Vec way=unit(step(add(scale(normal,std::cos(a)),scale(side,std::sin(a))),along,.35f+.5f*d()));
        wood(from,step(from,way,reach),own,fade,stem);
    }
    if(dist<22.f)lodged(spine,radius,pieces,normal,along,side,length,key^0x3d86a1f7u);
}
// One piece of a log or one of its stubs. The round cap of the tube is cut
// away along splinters, and the ray goes on to the wood behind it.
inline void windthrow(const Blade& b,V center,V axis,V d,F pixel,V& color,F& depth,const Focus::Packet* offset=nullptr)const{
    const Log& log=logs.at(size_t(-b.seed-lyingSeed)-1);
    const Bole& tree=log.tree;
    const bool stub=b.radius<.4f*tree.girth;
    ShootHit hit(center,axis,d,b.length,b.radius,stub?.744f:Log::taper);
    F location=focus.travel(hit.t,offset),axisDepth=focus.travel(hit.along,offset);
    F pitch=hi(.000001f,location*pixel),widthR=hi(.00000001f,hit.radius*pitch);
    auto possible=(location>0.f)&(axisDepth-b.radius-b.length<depth*1.e6f)&(hit.dist<hit.lineBound(pitch));
    if(!any(possible))return;
    F alpha=mask(hit.lineArea(pitch)*b.fade,possible);
    if(!any(alpha>0.f))return;
    F tip;
    F front=hit.front(.093f*widthR,tip);
    front=sel(alpha>0.f,front,hit.t);
    V shift(0.f);
    if(offset)shift=offset->shift;
    V radial=d*front-center-axis*tip,n=norm(radial);
    F wound=0.f,ring=0.f,rim=0.f,fibre=0.f,check=0.f;
    const float seed=tree.seed*17.3f;
    const F crisp=smooth(.0050f,.0014f,pitch);
    auto cut=[&](V at,V out,float radius,float tear){
        const float scale=1.f/radius;
        const bool sawn=tear<.5f;
        V q=d*front-at;
        // The break is never deeper than its longest splinter.
        auto near=(dot(q,out)+tear*radius>0.f)&(alpha>0.f);
        if(!any(near))return;
        const bool split=!sawn&&any(near&(crisp>0.f));
        // Long fibres: the depth of the break changes across the wood only.
        // Close to the eye they part into creased splinters.
        auto splinter=[&](V v,F& grain){
            V e=(v-out*dot(v,out))*scale;
            grain=noise(e*6.3f+V(seed,2.1f,seed*.7f));
            F deep=.46f+.62f*noise(e*1.9f+V(1.7f,seed,.4f))+.34f*grain;
            if(split){
                const F shard=crisp*(absF(noise(e*15.f+V(.7f,seed,3.1f)))+.45f*absF(noise(e*37.f+V(seed,.2f,1.3f)))-.33f);
                deep=deep+.42f*shard;
                grain=grain+1.3f*shard;
            }
            return (tear*radius)*sat(deep);
        };
        F grain;
        F over=dot(q,out)+splinter(q,grain);
        auto gone=(over>0.f)&(alpha>0.f);
        if(!any(gone))return;
        const F slope=-dot(d,out),inverse=1.f/hi(.05f,slope);
        F run=hi(0.f,over)*inverse;
        const int rounds=split?5:3;
        const float part=split?.55f:.75f;
        for(int i=0;i<rounds;i++){
            const V v=q+d*run;
            run=hi(0.f,run+part*(dot(v,out)+splinter(v,grain))*inverse);
        }
        const V v=q+d*run,e=v-out*dot(v,out);
        const F far=len(e);
        const F edge=sat(.5f+(radius-far)/pitch);
        // The surface is dot(v,out)+depth=0. Its normal has the slope of the depth.
        V east=cross(out,V(.31f,.87f,.39f));
        east=east*(1.f/sqrtF(hi(.0001f,dot(east,east))));
        const V north=cross(out,east);
        const float reach=.022f*radius,inverseReach=1.f/reach;
        F skip;
        const F here=splinter(v,grain);
        const F a=(splinter(v+east*reach,skip)-here)*inverseReach,c=(splinter(v+north*reach,skip)-here)*inverseReach;
        const F soft=1.f/(1.f+.45f*sqrtF(a*a+c*c));
        V face=norm(out+east*(a*soft)+north*(c*soft));
        face=norm(face-d*hi(0.f,dot(face,d)+.06f));
        const F x=dot(e,east)*scale,y=dot(e,north)*scale;
        if(sawn){
            // A sawn face opens along the radius as it dries.
            F open=0.f;
            for(int k=0;k<3;k++){
                const float turn=seed+2.2f*k,cs=std::cos(turn),sn=std::sin(turn);
                const F along=x*cs+y*sn,off=absF(y*cs-x*sn+.030f*grain);
                open=hi(open,smooth(.034f,.010f,off+.022f*along)*smooth(.02f,.12f,along)*smooth(.66f+.12f*k,.50f+.12f*k,along));
            }
            check=sel(gone,open*smooth(.0060f,.0020f,pitch),check);
        }
        alpha=sel(gone,mask(alpha*edge,slope>.05f),alpha);
        front=sel(gone,front+run,front);
        wound=sel(gone,F(1.f),wound);
        rim=sel(gone,far*scale,rim);
        // The pith is never quite in the middle.
        ring=sel(gone,sqrtF(sq(x-.13f)+sq(y+.07f)),ring);
        fibre=sel(gone,grain,fibre);
        n=sel(gone,face,n);
    };
    if(any((alpha>0.f)&(pitch<.6f*b.radius))){
        if(stub)cut(center+axis*b.length,axis,.744f*b.radius,1.1f);
        else for(int i=0;i<2;i++)cut(V(log.end[i])-shift,V(log.out[i]),log.radius[i],log.tear[i]);
    }
    F t=focus.travel(front,offset);
    alpha=mask(alpha,(t>0.f)&(t<depth*1.e6f));
    if(!any(alpha>0.f))return;
    t=sel(alpha>0.f,t,location);
    V p=d*front-(V(tree.base)-shift);
    V up(tree.up);
    const V soil(log.ground);
    const F width=hi(.0000001f,pixel*t),height=dot(p,up),whole=1.f-wound;
    const F close=smooth(.030f,.006f,width);
    // The bark of the standing trees, past their dark cracked foot.
    const F lie=dot(n,soil);
    const F broad=noise(p*2.7f+V(seed)),patchy=noise(p*9.1f+V(2.3f,seed,.9f));
    F fine=0.f,grit=0.f;
    if(any(close>0.f))fine=noise(p*41.f+V(seed,.3f,1.9f))*close;
    if(any(width<.006f))grit=noise(p*173.f+V(1.1f,seed,.6f))*smooth(.006f,.0014f,width);
    // Other trees have ridged brown bark, greyer with the years.
    V coat=tree.pale?birch::bark(radial,up,height+4.f,width,tree.seed,tree.girth)*.90f
                    :V(barkMean(tree.form,tree.girth,tree.seed))*(.80f+.30f*patchy+.34f*fine+.20f*grit);
    // Height over the soil, for the earth and the shade at the foot.
    const V body=d*front-center;
    F stand=.5f;
    if(!stub)stand=dot(body-axis*dot(body,axis),soil)+Log::seat(b.radius);
    // Bark comes off in bands around the stem and shows the red-brown wood.
    // The torn edge stands off: it catches the light and drops a shadow.
    auto loose=[&](V r,F h){return noise(r*(.55f/tree.girth)+up*(h*4.7f+seed));};
    const F band=loose(radial,height),flap=band+.22f*patchy+.12f*fine;
    const F bare=smooth(.285f,.325f,flap)*whole;
    coat=mix(coat,V(.47f,.325f,.205f)*(.92f+.22f*patchy+.20f*fine+.18f*grit),bare);
    const F brink=smooth(.05f,.0f,absF(flap-.29f))*smooth(.03f,.008f,width)*whole;
    const F lip=brink*smooth(.012f,.003f,width);
    coat=coat*(1.f-.42f*(brink-lip));
    V lean(0.f);
    if(any(lip>0.f)){
        const V around=cross(up,n);
        const V climb=up*(loose(radial,height+.012f)-band)+around*(loose(radial+around*.012f,height)-band);
        lean=climb*(.80f*lip/sqrtF(dot(climb,climb)+.0000001f));
        coat=coat*(1.f+lip*(.26f*bell((flap-.262f)*48.f)-.62f*bell((flap-.314f)*48.f)));
    }
    // The break: pale splinters, rings where it was sawn, grey with weather.
    if(any(wound>0.f)){
        // Late wood closes each ring with a thin dark line. The mean stays.
        const F line=sq(sq(.5f+.5f*sine(ring*(tree.girth*1250.f)+2.4f*broad+1.1f*fibre)));
        const F rings=(.273f-line)*smooth(.0030f,.0011f,width);
        V timber=mix(V(.63f,.49f,.335f),V(.43f,.285f,.18f),smooth(.62f,.12f,ring+.16f*broad));
        timber=mix(timber,V(.34f,.300f,.248f),sat(.22f+.45f*patchy));
        timber=timber*((1.f+.44f*rings+.38f*fibre+.12f*fine+.14f*grit)*(1.f-.74f*check));
        timber=mix(timber,V(.31f,.205f,.130f),smooth(.885f,.905f,rim)*smooth(.965f,.945f,rim));
        timber=mix(timber,V(.70f,.67f,.60f),smooth(.955f,.970f,rim));
        coat=sel(wound>0.f,timber,coat);
    }
    // Earth clings along a wavy line above the soil, rain has splashed some
    // higher. Moss follows it upward in cushions, hardly on the open wood.
    const F wave=.034f*broad+.020f*patchy+.010f*fine;
    const F splash=.42f*smooth(.150f,.030f,stand+1.6f*wave),under=.70f*smooth(-.15f,-.60f,lie+.20f*patchy)*whole;
    const F low=hi(smooth(.050f,-.004f,stand+wave),hi(splash,under));
    coat=mix(coat,V(.150f,.112f,.072f)*(1.f+.3f*fine+.35f*grit),.90f*low);
    const F cushion=smooth(.02f,.26f,.55f*broad+.50f*patchy+.18f*fine+.10f*grit+.20f-.55f*absF(lie-.12f))*(1.f-.80f*wound);
    coat=mix(coat,V(.205f,.290f,.088f)*(.92f+.42f*patchy+.45f*fine+.55f*grit),.86f*cushion);
    n=norm(n+lean*(1.f-cushion)+soil*(.16f*fine)+up*((.20f*fine+(.12f+.26f*cushion)*grit)*whole));
    const F ao=(.50f+.50f*smooth(-.75f,.55f,lie))*(.60f+.40f*smooth(-.010f,.095f,stand))
              *(1.f-wound*(.34f*sat(.4f-fibre)+.45f*check));
    const F rough=.23f+.42f*cushion;
    const metropolis::LampWanted lampsFor_(alpha>0.f,11);
    V power=conduct(tree,p,d,t,coat,n,ao,rough,.6f+.4f*ao);
    if(foliage::branchLight.active)foliage::branchLight.lay(power,alpha,t,sel(alpha>.5f,t*1.e-6f,depth),depth);
    else{
        color=foliage::flux.composite(color,power,alpha,t);
        depth=sel(alpha>.5f,t*1.e-6f,depth);
    }
}
