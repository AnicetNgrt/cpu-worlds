#pragma once
// Included by vesper_flows.cpp after the game's terrain.
namespace peri::geo::igneous::flows {
// Older sheets show through the flows of the map: hundreds of kilometres long, one over the other, made of smaller lobes down to five kilometres.
// The game sees their tone only.
inline float older(const Frame& frame){
    const V p(0.f),n(frame.up);const F footprint(1.f);
    constexpr float SHEET=320000.f;const auto& map=*frame.evolution.table;F tone(0.f);
    // Down the land: against the slope of the map over 120 km.
    V ea=norm(cross(n,V(sel(absF(n.y)<.7f,F(0.f),F(1.f)),sel(absF(n.y)<.7f,F(1.f),F(0.f)),F(0.f))));V eb=cross(n,ea);
    const float reach=120000.f/frame.r;
    const F west=wide(map,n-ea*reach),east=wide(map,n+ea*reach),south=wide(map,n-eb*reach),north=wide(map,n+eb*reach);
    
    V down=ea*(west-east)+eb*(south-north)+cross(n,V(.37f,.61f,-.70f))*9.f;
    down=down*(1.f/sqrtF(dot(down,down)+1.e-3f));const V side=cross(n,down);
    // Real edges wander: the ground is bent by the slow bands of the land, not so much that it folds over itself.
    V bent=p*(1.f/SHEET);
    for(int k:{2,3,4,5}){
        const float much=.018f*frame.layers[k].wavelengthMeters/SHEET,turn=1.9f*k;
        bent=bent+(down*std::cos(turn)+side*std::sin(turn))*(mineral::read(frame,p,footprint,k,0x1f83d9abu).value*much);
    }
    // Sources stand in a lattice of cells around the ground, so no side or pole of the planet is special.
    const auto& o=frame.crust.xyz;float part[3];int32_t whole[3];
    for(int k=0;k<3;k++){const double q=o[k]/SHEET,i=std::floor(q);whole[k]=int32_t(i);part[k]=float(q-i);}
    bent=bent+V(part[0],part[1],part[2]);
    const F ci=floorF(bent.x),cj=floorF(bent.y),ck=floorF(bent.z);const V in(bent.x-ci,bent.y-cj,bent.z-ck);
    const I cell=addi(addi(muli(addi(toI(ci),ivec(whole[0])),0x1f123bb5),muli(addi(toI(cj),ivec(whole[1])),0x5a3b9c71)),muli(addi(toI(ck),ivec(whole[2])),0x2c1b3c6d));
    F best(-9.f),bu(0.f),bv(0.f),bx(1.f),by(0.f);I id=ivec(0);
    const auto lobe=[&](I g,F dx,F dy,F lx,F ly,F length,F half,bool floor){
        const F x=dx*lx+dy*ly,q=dy*lx-dx*ly;const auto near=(x>0.f)&(x<length)&(absF(q)<half*2.1f);
        const auto take=[&](Mask top,F rank,F y){best=sel(top,rank,best);bu=sel(top,x,bu);bv=sel(top,y,bv);bx=sel(top,lx,bx);by=sel(top,ly,by);id=_mm512_mask_blend_epi32(top,id,g);};
        if(any(near)){
            const F t=x/length,phase=6.2832f*piece(g,0),rank=toF(shr(g,8))*(1.f/16777216.f),y=q+.45f*half*(sine(x*3.1f+phase)-sine(phase));
            const F tip=sat((t-.62f)*(1.f/.38f)),w=half*sqrtF(sat(t*5.f))*sqrtF(1.f-tip*tip)*(1.f+.16f*sine(x*(9.f+7.f*rank)+5.f*phase));
            take(near&(absF(y)<w)&(rank>best),rank,y);
        }
        if(floor){const F claim=-1.f-sqrtF(sq(q)+sq(hi(hi(-x,x-length),0.f)));take(claim>best,claim,q);}      // where no sheet lies, the ground belongs to the nearest one
    };
    const float bow=.5f*SHEET/frame.r;const F room=.52f+.5f*(absF(n.x)+absF(n.y)+absF(n.z));
    for(int a=-1;a<=1;a++)for(int b=-1;b<=1;b++)for(int c=-1;c<=1;c++)if(any(absF(dot(in-V(a+.5f,b+.5f,c+.5f),n))<room))for(int twin=0;twin<2;twin++){
        const I h=hash(addi(cell,ivec(a*0x1f123bb5+b*0x5a3b9c71+c*0x2c1b3c6d+twin*0x6b43a9b5))),g=hash(addi(h,ivec(0x3d4d51cb)));
        const V d(in.x-float(a)-piece(h,0),in.y-float(b)-piece(h,8),in.z-float(c)-piece(h,16));
        const F dx=dot(d,down),dy=dot(d,side),up=dot(d,n)-bow*(sq(dx)+sq(dy));const auto there=absF(up)<.5f;if(!any(there))continue;
        const F s=(piece(h,24)-.5f)*.6f,r=1.f/sqrtF(1.f+s*s),big=piece(g,4);
        lobe(g,sel(there,dx,F(9.f)),sel(there,dy,F(9.f)),r,s*r,.55f+.35f*big,.10f+.13f*big,true);
    }
    float size=SHEET;
    for(int k=0;;){
        tone=tone+smooth(.5f,.12f,footprint*(1.f/size))*(piece(id,12)-.5f+.35f*(hi(best,F(0.f))-.5f))*(k==0?.9f:.30f);
        if(++k==4)break;
        size/=SMALLER;if(!any(footprint<.5f*size))break;
        const F u=bu*SMALLER,v=bv*SMALLER,ax=bx,ay=by,iu=floorF(u),iv=floorF(v),fu=u-iu,fv=v-iv;const I seed=addi(id,addi(muli(toI(iu),0x1f123bb5),muli(toI(iv),0x5a3b9c71)));
        best=F(-9.f);bu=u;bv=v;bx=F(1.f);by=F(0.f);id=addi(id,ivec(0x2545f491));
        for(int j=-1;j<=1;j++)for(int i=-2;i<=1;i++){
            if(i==1&&!any(fu>.56f))continue;
            const I h=hash(addi(seed,ivec(i*0x1f123bb5+j*0x5a3b9c71))),g=hash(addi(h,ivec(0x3d4d51cb)));
            const F s=(piece(h,24)-.5f)*1.1f,r=1.f/sqrtF(1.f+s*s),big=piece(h,16);
            lobe(g,fu-float(i)-piece(h,0),fv-float(j)-piece(h,8),r,s*r,1.05f+.95f*big,.20f+.22f*big*big,false);
        }
        const F lx=bx,ly=by;bx=ax*lx-ay*ly;by=ay*lx+ax*ly;
    }
    alignas(64) float out[16];_mm512_store_ps(out,tone.v);return out[0];
}
}
