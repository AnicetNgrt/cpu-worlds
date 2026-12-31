#pragma once
// Inside peri::geo. The lava of Vesper as it ran: planets/live/vesper_flows.cpp lets eruptions run down the game's own ground for 1.5 million years
// and keeps for every place the flow on top, its age and its way. Each cell of that map (6 km) is one lobe of its flow, and the youngest lies on top.
// A lobe is made of smaller ones that run in its own direction, down to toes of six metres.
// Only what ran in the last years glows: in its channel, along its fronts and between its newest lobes. Rules and numbers: planets/rules/vesper.md.
namespace flows {
constexpr float SMALLER=4.f;      // times narrower the lobes of a flow are
constexpr int DEPTH=6;
struct Flow {F years=1.e5f,hot=0,fed=0,rim=0,tone=0,gas=0,works=0;V lean=V(0.f),down=V(0.f);};      // hot: share of the place that still moves; fed: melt that lies open there; rim: fronts and banks; gas: how young the lava is for 100 km around, as volcanoes that work breathe sulphur; works: small vents still do; down: the way it falls
inline F log2F(F x){const F e=_mm512_getexp_ps(x.v),m=_mm512_getmant_ps(x.v,_MM_MANT_NORM_1_2,_MM_MANT_SIGN_zero);return e+(2.f-m*(1.f/3.f))*m-(5.f/3.f);}
inline F exp2F(F x){const F i=floorF(x),f=x-i;return _mm512_scalef_ps((1.f+f*(.6565f+.3435f*f)).v,i.v);}
inline F piece(I h,int from){return toF(_mm512_and_si512(shr(h,from),ivec(255)))*(1.f/256.f);}
// Share of a flow that still moves, by its years.
inline F fresh(F years){return exp2F(sq(years)*(-1.f/600.f));}
// A thin line of melt: seen from afar it keeps its light, not its width.
inline F line(F gap,float width,F footprint){const F w=width+.6f*footprint;return bell(gap*(1.f/w))*(width/w);}
// The planet is an octahedron folded open into n x n cells. Across its rim lies the cell at the other end of the same side, turned half round.
inline void fold(F& i,F& j,F n){
    const auto a=(i<0.f)|Mask(~(i<n));i=sel(i<0.f,-1.f-i,sel(i<n,i,2.f*n-1.f-i));j=sel(a,n-1.f-j,j);
    const auto b=(j<0.f)|Mask(~(j<n));j=sel(j<0.f,-1.f-j,sel(j<n,j,2.f*n-1.f-j));i=sel(b,n-1.f-i,i);
}
inline V place(F x,F y){      // from the unfolded square, -1 to 1, back to the sphere
    const F ax=absF(x),ay=absF(y),up=1.f-ax-ay;const auto south=up<0.f;
    const V p(sel(south,sel(x<0.f,ay-1.f,1.f-ay),x),up,sel(south,sel(y<0.f,ax-1.f,1.f-ax),y));
    return p*(1.f/sqrtF(dot(p,p)));
}
// Seen from afar: mean age and share of glowing land, over cells as wide as a pixel. x, y: place in the unfolded square, 0 to 1.
inline void afar(F x,F y,F wide,F& age,F& glow){
    const F most=float(31-__builtin_clz(unsigned(lavamap::store.n))-6),level=lo(hi(log2F(hi(wide,F(1.f))),F(0.f)),most),down=floorF(level),part=level-down;
    age=glow=F(0.f);
    for(int step=0;step<2;step++){
        const F l=lo(most,down+float(step)),n=exp2F(-l)*float(lavamap::store.n),u=x*n-.5f,v=y*n-.5f,i=floorF(u),j=floorF(v),share=step?part:1.f-part;
        const auto whole=l<.5f;const I from=_mm512_permutexvar_epi32(toI(l),_mm512_load_si512(lavamap::store.from));
        for(int k=0;k<4;k++){
            F a=i+float(k&1),b=j+float(k>>1);fold(a,b,n);
            const F weight=share*(k&1?u-i:1.f-u+i)*(k>>1?v-j:1.f-v+j);const I at=addi(toI(a),_mm512_mullo_epi32(toI(b),toI(n)));
            const I old=_mm512_and_si512(_mm512_mask_i32gather_epi32(_mm512_mask_i32gather_epi32(ivec(0),Mask(~whole),addi(at,from),lavamap::store.ages,1),whole,at,lavamap::store.cells,4),ivec(255));
            const I hot=_mm512_and_si512(_mm512_mask_i32gather_epi32(ivec(0),Mask(~whole),addi(at,from),lavamap::store.glows,1),ivec(255));
            const F years=toF(old);age=age+weight*years;glow=glow+weight*sel(whole,fresh(exp2F(years*(1.f/12.f))),toF(hot)*(1.f/255.f));
        }
    }
}
inline Flow at(const Frame& frame,V p,V n,F footprint,F recent){
    Flow out;
    if(!lavamap::store.cells){out.years=exp2F(17.f*(1.f-recent));return out;}
    const V ea=norm(cross(n,V(sel(absF(n.y)<.7f,F(0.f),F(1.f)),sel(absF(n.y)<.7f,F(1.f),F(0.f)),F(0.f))));const V eb=cross(n,ea);
    const float N=float(lavamap::store.n),SIZE=3.5449f*frame.r/N;      // m, a cell
    const F inv=1.f/(absF(n.x)+absF(n.y)+absF(n.z)),pad=hi(0.f,-n.y),mx=lo(hi(.5f+.5f*inv*(n.x+sel(n.x<0.f,-pad,pad)),F(0.f)),F(1.f)),my=lo(hi(.5f+.5f*inv*(n.z+sel(n.z<0.f,-pad,pad)),F(0.f)),F(1.f));
    const F near=smooth(.5f,.12f,footprint*(1.f/SIZE));
    F farAge(0.f),farGlow(0.f);if(any(near<1.f))afar(mx,my,footprint*(1.f/SIZE),farAge,farGlow);
    {F age,glow;afar(mx,my,F(20.f),age,glow);out.gas=smooth(13.5f*12.f,8.5f*12.f,age);}
    out.down=ea;
    if(!any(near>0.f)){out.years=exp2F(farAge*(1.f/12.f));out.hot=farGlow;out.fed=.10f*farGlow;return out;}
    // Real edges wander: the ground of all flows is bent by the slow bands of the land.
    V bent=p;
    for(int k:{4,5,6,7}){
        const auto bend=mineral::read(frame,p,footprint,k,0x1f83d9abu);
        const float much=.05f*frame.layers[k].wavelengthMeters,turn=1.9f*k;
        bent=bent+(ea*std::cos(turn)+eb*std::sin(turn))*(bend.value*much);
    }
    const auto& o=frame.crust.xyz;const float ox=float(o[0]),oy=float(o[1]),oz=float(o[2]);
    const V whole{F(ox),F(oy),F(oz)},rest{F(float(o[0]-ox)),F(float(o[1]-oy)),F(float(o[2]-oz))};
    bent=bent+rest;
    F best(-9.f),bu(0.f),bv(0.f),be(0.f),bt(.5f),bx(1.f),by(0.f);I id=ivec(0),word=ivec(0),under=ivec(0);F second(-9.f);V down=ea,side=eb;Mask covers=0;
    const auto lobe=[&](I g,F rank,F dx,F dy,F lx,F ly,F length,F half)->Mask{
        const F x=dx*lx+dy*ly,q=dy*lx-dx*ly;const auto near=(x>0.f)&(x<length)&(absF(q)<half*2.1f);
        if(!any(near))return near;
        const F t=x/length,phase=6.2832f*piece(g,0),y=q+.45f*half*(sine(x*3.1f+phase)-sine(phase));
        const F tip=sat((t-.62f)*(1.f/.38f)),w=half*sqrtF(sat(t*5.f))*sqrtF(1.f-tip*tip)*(1.f+.16f*sine(x*(9.f+7.f*piece(g,16))+5.f*phase)),e=w-absF(y);
        covers=near&(e>0.f);const auto top=covers&(rank>best);
        best=sel(top,rank,best);bu=sel(top,x,bu);bv=sel(top,y,bv);be=sel(top,e,be);bt=sel(top,t,bt);bx=sel(top,lx,bx);by=sel(top,ly,by);id=_mm512_mask_blend_epi32(top,id,g);
        return top;
    };
    const F ci=floorF(mx*N),cj=floorF(my*N);
    for(int b=-2;b<=2;b++)for(int a=-2;a<=2;a++){
        if(a*a+b*b>5)continue;
        F i=ci+float(a),j=cj+float(b);fold(i,j,F(N));
        const I at=addi(toI(i),muli(toI(j),lavamap::store.n)),w=paleo::fetch(at,lavamap::store.cells),g=hash(addi(at,ivec(0x3d4d51cb)));
        const V s=place((i+.25f+.5f*piece(g,8))*(2.f/N)-1.f,(j+.25f+.5f*piece(g,24))*(2.f/N)-1.f),d=(bent-(s*frame.r-whole))*(1.f/SIZE);
        const auto level=absF(s.y)<.7f;const V e=norm(cross(s,V(sel(level,F(0.f),F(1.f)),sel(level,F(1.f),F(0.f)),F(0.f)))),f=cross(s,e);
        const F turn=(piece(w,8)+.10f*(piece(g,4)-.5f))*6.28318f,co=sine(turn+1.570796f),si=sine(turn);
        const V way=e*co+f*si,across=cross(s,way);const F x=dot(d,way),y=dot(d,across),big=piece(g,12);
        const F rank=1.f-toF(_mm512_and_si512(w,ivec(255)))*(1.f/256.f)+piece(g,20)*(1.f/300.f);
        const F was=best;covers=0;Mask top=lobe(g,rank,x+.6f,y,F(1.f),F(0.f),1.7f+.9f*big,.55f+.30f*big);
        const Mask sinks=top&(was>second),slips=Mask(covers&~top)&(rank>second);      // what lies right below the lobe on top
        under=_mm512_mask_blend_epi32(slips,_mm512_mask_blend_epi32(sinks,under,word),w);second=sel(sinks,was,sel(slips,rank,second));
        // Where no lobe lies, the ground belongs to the nearest one.
        const F claim=-1.f-(sq(x)+sq(y));const Mask bare=claim>best;
        if(any(bare)){best=sel(bare,claim,best);bu=sel(bare,x+.6f,bu);bv=sel(bare,y,bv);id=_mm512_mask_blend_epi32(bare,id,g);top=top|bare;}
        if(any(top)){word=_mm512_mask_blend_epi32(top,word,w);down=V(sel(top,way.x,down.x),sel(top,way.y,down.y),sel(top,way.z,down.z));side=V(sel(top,across.x,side.x),sel(top,across.y,side.y),sel(top,across.z,side.z));}
    }
    out.down=down;const F age=toF(_mm512_and_si512(word,ivec(255)));
    F alive(1.f),within(1.f);
    // A flow has a high bank where it lies on another one, and only a low step between its own lobes. Dust buries both in the end.
    const Mask own=_mm512_cmpeq_epi32_mask(_mm512_and_si512(word,ivec(0xff00ff)),_mm512_and_si512(under,ivec(0xff00ff)));
    const F bare=smooth(20.f,14.f,age*(1.f/12.f)),step=bare*sel(own,F(.22f),F(1.f));float size=SIZE;
    for(int k=0;;){
        const F held=smooth(.5f,.12f,footprint*(1.f/size)),none=sel(best>-.5f,F(0.f),F(1.f)),rank=hi(best,F(0.f));
        if(k==0){
            out.years=exp2F(mix(farAge,age,held)*(1.f/12.f));alive=mix(farGlow,fresh(out.years),held);out.fed=.10f*farGlow*(1.f-held);
        }else{
            // The parts of a flow came one after the other. The newest of the newest still move.
            out.years=out.years*mix(F(1.f),1.35f-.75f*rank,held);
            // In a field of this very year most of them do.
            const F most=.8f*smooth(12.f,.5f,out.years),newest=smooth(k<2?.62f:.25f,k<2?.80f:.6f,rank)*(1.f-none);
            alive=alive*mix(hi(most,F(k<2?.22f:.6f)),hi(most,newest),held);
        }
        const F gap=absF(bv)*size,edge=hi(be,F(0.f))*size,front=smooth(.62f,.95f,bt);
        // The channel in the middle of it: a kilometre wide in a great sheet, some metres in a small lobe.
        if(k<2){const float width=.0035f*size+14.f;out.fed=hi(out.fed,alive*line(gap,width,footprint)*smooth(.92f,.60f,bt)*smooth(.0f,.06f,bt));}
        // Fronts and banks, where the skin tears as the lobe still pushes.
        const float torn=.35f*std::sqrt(size);
        const F lip=line(edge,torn,footprint)*(1.f-none);
        if(k>0)out.fed=hi(out.fed,alive*lip*(.12f+.50f*front)*(k<2?.9f:.7f));
        const F stands=k==0?step:bare;
        out.rim=hi(out.rim,held*lip*stands);
        // A bank stands as high as cooled lava does, 0.25 times the root of its width, and somewhat wider than high.
        const float tall=.25f*std::sqrt(size*.25f),ramp=1.8f*tall;
        const F bank=sat(1.f-edge*(1.f/ramp))*(1.f-none),seen=ramp/(ramp+footprint),hand=sel(bv<0.f,F(-1.f),F(1.f));
        const F ox=bx*front-by*hand*(1.f-front),oy=by*front+bx*hand*(1.f-front);
        out.lean=out.lean+(down*ox+side*oy)*(within*held*bank*seen*stands*(2.f*tall/ramp));
        out.tone=out.tone+held*(k==0?piece(word,16)-.5f:(piece(id,12)-.5f+.35f*(rank-.5f))*.24f);
        within=within*mix(F(1.f),sat(.35f+edge*(1.f/(ramp*3.f))),held);
        if(++k==DEPTH)break;
        size/=SMALLER;if(!any(footprint<.5f*size))break;
        // On into this lobe, along its own axis.
        const F u=bu*SMALLER,v=bv*SMALLER,ax=bx,ay=by,iu=floorF(u),iv=floorF(v),fu=u-iu,fv=v-iv;const I seed=addi(id,addi(muli(toI(iu),0x1f123bb5),muli(toI(iv),0x5a3b9c71)));
        // Between the lobes lies the flow they ran out of, as their floor.
        best=F(-9.f);bu=u;bv=v;be=F(0.f);bt=F(.5f);bx=F(1.f);by=F(0.f);id=addi(id,ivec(0x2545f491));
        for(int j=-1;j<=1;j++)for(int i=-2;i<=1;i++){
            const I h=hash(addi(seed,ivec(i*0x1f123bb5+j*0x5a3b9c71))),g=hash(addi(h,ivec(0x3d4d51cb)));
            const F s=(piece(h,24)-.5f)*1.1f,r=1.f/sqrtF(1.f+s*s),big=piece(h,16);
            lobe(g,toF(shr(g,8))*(1.f/16777216.f),fu-float(i)-piece(h,0),fv-float(j)-piece(h,8),r,s*r,1.05f+.95f*big,.20f+.22f*big*big);
        }
        const F lx=bx,ly=by;bx=ax*lx-ay*ly;by=ay*lx+ax*ly;
    }
    out.hot=alive;out.works=smooth(11.f,8.f,log2F(out.years+1.f));
    return out;
}
}
