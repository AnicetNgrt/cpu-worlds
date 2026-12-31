#pragma once
// Inside peri::geo. The lava of Vesper lies in long sheets that ran down the land for hundreds of kilometres, one over the other.
// Every sheet is made of smaller lobes that run in its own direction, and they of smaller ones, down to toes of five metres.
// Only what ran in the last years glows: in its channel, along its fronts and between its newest lobes. Rules and numbers: planets/rules/vesper.md.
namespace flows {
constexpr float SHEET=320000.f,SMALLER=4.f;      // m between the sources of sheets; times narrower the lobes of a flow are
constexpr int DEPTH=9;
struct Flow {F years=1.e5f,hot=0,fed=0,rim=0,tone=0;F high=0;V lean=V(0.f),down=V(0.f);};      // hot: share of the place that still moves; fed: melt that lies open there; rim: fronts and banks; high: height of the wide land; down: the way it falls
inline F log2F(F x){const F e=_mm512_getexp_ps(x.v),m=_mm512_getmant_ps(x.v,_MM_MANT_NORM_1_2,_MM_MANT_SIGN_zero);return e+(2.f-m*(1.f/3.f))*m-(5.f/3.f);}
inline F exp2F(F x){const F i=floorF(x),f=x-i;return _mm512_scalef_ps((1.f+f*(.6565f+.3435f*f)).v,i.v);}
inline F piece(I h,int from){return toF(_mm512_and_si512(shr(h,from),ivec(255)))*(1.f/256.f);}
// Height of the wide land, from the map alone.
inline F wide(const paleo::Archive& m,V n){
    const F inv=1.f/(absF(n.x)+absF(n.y)+absF(n.z)),pad=hi(0.f,-n.y),x=(1.f+(n.x+sel(n.x<0.f,-pad,pad))*inv)*(.5f*m.n)+.5f,y=(1.f+(n.z+sel(n.z<0.f,-pad,pad))*inv)*(.5f*m.n)+.5f,i=floorF(x),j=floorF(y);
    const I at=addi(toI(i),muli(toI(j),m.stride));
    const auto read=[&](int more){return toF(_mm512_and_si512(paleo::fetch(at,m.geometry+more),ivec(65535)))*.25f;};
    return mix(mix(read(0),read(1),x-i),mix(read(m.stride),read(m.stride+1),x-i),y-j);
}
// A thin line of melt: seen from afar it keeps its light, not its width.
inline F line(F gap,float width,F footprint){const F w=width+.6f*footprint;return bell(gap*(1.f/w))*(width/w);}
inline Flow at(const Frame& frame,V p,V n,F footprint,F recent){
    Flow out;const auto& map=*frame.evolution.table;
    // Down the land: against the slope of the map over 120 km.
    V ea=norm(cross(n,V(sel(absF(n.y)<.7f,F(0.f),F(1.f)),sel(absF(n.y)<.7f,F(1.f),F(0.f)),F(0.f))));V eb=cross(n,ea);
    const float reach=120000.f/frame.r;
    const F west=wide(map,n-ea*reach),east=wide(map,n+ea*reach),south=wide(map,n-eb*reach),north=wide(map,n+eb*reach);
    out.high=(west+east+south+north)*.25f;
    V down=ea*(west-east)+eb*(south-north)+cross(n,V(.37f,.61f,-.70f))*9.f;
    down=down*(1.f/sqrtF(dot(down,down)+1.e-3f));const V side=cross(n,down);out.down=down;
    // Real edges wander: the ground of all flows is bent by the slow bands of the land. Not so much that it folds over itself: flows then run together into points and lie like wood grain.
    V bent=p*(1.f/SHEET);
    for(int k:{2,3,4,5}){
        const auto bend=mineral::read(frame,p,footprint,k,0x1f83d9abu);
        const float much=.018f*frame.layers[k].wavelengthMeters/SHEET,turn=1.9f*k;
        bent=bent+(down*std::cos(turn)+side*std::sin(turn))*(bend.value*much);
    }
    // Sources of sheets stand in a lattice of cells around the ground, so no side or pole of the planet is special.
    const auto& o=frame.crust.xyz;float part[3];int32_t whole[3];
    for(int k=0;k<3;k++){const double q=o[k]/SHEET,i=std::floor(q);whole[k]=int32_t(i);part[k]=float(q-i);}
    bent=bent+V(part[0],part[1],part[2]);
    const F ci=floorF(bent.x),cj=floorF(bent.y),ck=floorF(bent.z);const V in(bent.x-ci,bent.y-cj,bent.z-ck);
    const I cell=addi(addi(muli(addi(toI(ci),ivec(whole[0])),0x1f123bb5),muli(addi(toI(cj),ivec(whole[1])),0x5a3b9c71)),muli(addi(toI(ck),ivec(whole[2])),0x2c1b3c6d));
    F best(-9.f),bu(0.f),bv(0.f),be(0.f),bt(.5f),bx(1.f),by(0.f);I id=ivec(0);
    const auto lobe=[&](I g,F dx,F dy,F lx,F ly,F length,F half,bool floor){
        const F x=dx*lx+dy*ly,q=dy*lx-dx*ly;const auto near=(x>0.f)&(x<length)&(absF(q)<half*2.1f);
        if(any(near)){
            const F t=x/length,phase=6.2832f*piece(g,0),rank=toF(shr(g,8))*(1.f/16777216.f),y=q+.45f*half*(sine(x*3.1f+phase)-sine(phase));
            const F tip=sat((t-.62f)*(1.f/.38f)),w=half*sqrtF(sat(t*5.f))*sqrtF(1.f-tip*tip)*(1.f+.16f*sine(x*(9.f+7.f*rank)+5.f*phase)),e=w-absF(y);
            const auto top=near&(e>0.f)&(rank>best);
            best=sel(top,rank,best);bu=sel(top,x,bu);bv=sel(top,y,bv);be=sel(top,e,be);bt=sel(top,t,bt);bx=sel(top,lx,bx);by=sel(top,ly,by);id=_mm512_mask_blend_epi32(top,id,g);
        }
        if(!floor)return;
        // Where no sheet lies, the ground belongs to the nearest one, as its older floor.
        const F claim=-1.f-sqrtF(sq(q)+sq(hi(hi(-x,x-length),0.f)));const auto top=claim>best;
        if(any(top)){best=sel(top,claim,best);bu=sel(top,x,bu);bv=sel(top,q,bv);bx=sel(top,lx,bx);by=sel(top,ly,by);id=_mm512_mask_blend_epi32(top,id,g);}
    };
    const float bow=.5f*SHEET/frame.r;
    const F room=.52f+.5f*(absF(n.x)+absF(n.y)+absF(n.z));
    for(int a=-1;a<=1;a++)for(int b=-1;b<=1;b++)for(int c=-1;c<=1;c++)if(any(absF(dot(in-V(a+.5f,b+.5f,c+.5f),n))<room))for(int twin=0;twin<2;twin++){
        const I h=hash(addi(cell,ivec(a*0x1f123bb5+b*0x5a3b9c71+c*0x2c1b3c6d+twin*0x6b43a9b5))),g=hash(addi(h,ivec(0x3d4d51cb)));
        const V d(in.x-float(a)-piece(h,0),in.y-float(b)-piece(h,8),in.z-float(c)-piece(h,16));
        const F dx=dot(d,down),dy=dot(d,side),up=dot(d,n)-bow*(sq(dx)+sq(dy));
        const auto there=absF(up)<.5f;if(!any(there))continue;
        const F s=(piece(h,24)-.5f)*.6f,r=1.f/sqrtF(1.f+s*s),big=piece(g,4);
        lobe(g,sel(there,dx,F(9.f)),sel(there,dy,F(9.f)),r,s*r,.55f+.35f*big,.10f+.13f*big,true);
    }
    const F common=exp2F(17.f*(1.f-recent));
    F alive(1.f),within(1.f);float size=SHEET;
    for(int k=0;;){
        const F held=smooth(.5f,.12f,footprint*(1.f/size)),none=sel(best>-.5f,F(0.f),F(1.f)),rank=hi(best,F(0.f));
        if(k==0){
            const F age=sel(best>-.5f,-2.08f*log2F(hi(rank,F(1.e-5f))),F(12.f));
            out.years=common*mix(F(1.f),age,held);alive=held*sat(1.3f-out.years*(1.f/150.f))*(1.f-none);
        }else{
            // The parts of a flow came one after the other. The newest of the newest still move.
            out.years=out.years*mix(F(1.f),1.35f-.75f*rank,held);
            // In a field of this very year most of them do.
            const F most=.8f*smooth(12.f,.5f,out.years),newest=smooth(k<5?.62f:.25f,k<5?.80f:.6f,rank)*(1.f-none);
            alive=alive*mix(hi(most,F(k<5?.22f:.6f)),hi(most,newest),held);
        }
        const F gap=absF(bv)*size,edge=hi(be,F(0.f))*size,front=smooth(.62f,.95f,bt);
        // The channel in the middle of it: a kilometre wide in a great sheet, some metres in a small lobe.
        if(k<5){const float width=.0018f*size+14.f;out.fed=hi(out.fed,alive*line(gap,width,footprint)*smooth(.92f,.60f,bt)*smooth(.0f,.06f,bt));}
        // Fronts and banks, where the skin tears as the lobe still pushes.
        const float torn=.35f*std::sqrt(size);
        const F lip=line(edge,torn,footprint)*(1.f-none);
        if(k>1)out.fed=hi(out.fed,alive*lip*(.30f+.70f*front)*(k<5?.9f:.7f));
        out.rim=hi(out.rim,held*lip);
        // A bank stands as high as cooled lava does, 0.25 times the root of its width, and somewhat wider than high.
        const float tall=.25f*std::sqrt(size*.25f),ramp=1.8f*tall;
        const F bank=sat(1.f-edge*(1.f/ramp))*(1.f-none),seen=ramp/(ramp+footprint),hand=sel(bv<0.f,F(-1.f),F(1.f));
        const F ox=bx*front-by*hand*(1.f-front),oy=by*front+bx*hand*(1.f-front);
        out.lean=out.lean+(down*ox+side*oy)*(within*held*bank*seen*(2.f*tall/ramp));
        out.tone=out.tone+held*(piece(id,12)-.5f+.35f*(rank-.5f))*(k==0?.9f:k<4?.30f:.22f);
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
            lobe(g,fu-float(i)-piece(h,0),fv-float(j)-piece(h,8),r,s*r,1.05f+.95f*big,.20f+.22f*big*big,false);
        }
        const F lx=bx,ly=by;bx=ax*lx-ay*ly;by=ay*lx+ax*ly;
    }
    out.hot=alive;
    return out;
}
}
