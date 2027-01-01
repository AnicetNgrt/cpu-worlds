#pragma once
// The rings along one ray, from the block beside the eye to the band on the horizon. See ring-blocks.hpp for the pieces it is laid from.
#include "ring-blocks.hpp"
#include "projected-area.hpp"
namespace peri::ringsim {
// The ring's shade shared out over the three populations, from blocks to gravel. In a dense ring gravel under 30 cm sticks to the blocks: French and Nicholson 2000.
struct Shares {F s[3];explicit Shares(F tau){const F k=ease(sat((tau-.15f)*1.1f));s[0]=.34f+.56f*k;s[1]=.33f-.24f*k;s[2]=1-s[0]-s[1];}};
inline float blockShare(double tau){return Shares(F(float(tau))).s[0].v[0];}
inline Mask atMost(F a,F b){return _mm512_cmp_ps_mask(a.v,b.v,_CMP_LE_OQ);}
struct Zone {F tau,ice,dust,area=1,lean=0;};     // lean: how steeply the sheet rises outward; shade seen from straight above, share of clean ice, shade of the finest powder; area: share that is not a gap, when this is a mean over a wide strip
struct Pieces {
    footprint::ProjectedArea area[3];
    std::vector<Patch> patch;std::vector<uint16_t> profile;Grit grit[2];      // patch: from thin to dense, `starts` pieces of each
    Store blocks;std::vector<float> map;int starts=1,level[7];      // of all pieces; level: where each width of the maps begins
    struct Moon {double orbit,pull;};std::vector<Moon> moons;      // those that go round inside the rings: distance in metres, mass against the planet's
    struct Kind {float shade=0,thick=0,loose=0;};std::vector<Kind> kind;
    explicit Pieces(const char* path){
        if(!read(path)){      // an even sheet of blocks in place of the simulated one, and a word about it
            std::fprintf(stderr,"the rings' blocks are missing, so the rings are an even sheet: %s\n",path?path:"PERI_RINGS");
            const int rows=1<<16;profile.assign(size_t(rows)*4,0);for(int i=0;i<rows;i++)profile[size_t(i)*4+3]=32768;for(int i=1700;i<rows-2200;i++){profile[size_t(i)*4]=5500;profile[size_t(i)*4+1]=38000;}
            std::vector<float> b;for(uint32_t i=0;i<9000;i++){const float q=part(i*4+3),x=float(SIDE)*part(i*4),y=float(SIDE)*part(i*4+1);b.insert(b.end(),{x,y,14*(part(i*4+2)-.5f),SMALL/std::sqrt(1-q*.98f)});}
            starts=1;blocks={};patch.assign(1,{});patch[0].load(b.data(),int(b.size()/4),0,blocks);
        }
        for(int m=0;m<7;m++){level[m]=int(map.size());for(auto& p:patch){map.insert(map.end(),p.map[m].begin(),p.map[m].end());p.map[m]={};}}
        for(size_t k=0;k<patch.size();k+=size_t(starts)){Kind q;for(int i=0;i<starts;i++){const Patch& p=patch[k+size_t(i)];q.shade+=p.shade/float(starts);q.thick+=p.thick/float(starts);q.loose+=p.loose/float(starts);}kind.push_back(q);}
        grit[0].make(SMALL/OCTAVE,71);grit[1].make(SMALL/(OCTAVE*OCTAVE),1543);
        // Only one anchor per block, even where an object intersects
        // several of the spatial search cells.
        area[0].rebuild([&](auto add){
            for(const auto& p:patch)for(float r:p.radii)add(r,double(r)*r);
        });
        for(auto& p:patch)std::vector<float>().swap(p.radii);
        for(int i=0;i<2;++i){
            area[i+1].build(grit[i].radii);
            std::vector<float>().swap(grit[i].radii);
        }
    }
    bool read(const char* path){
        FILE* f=path?std::fopen(path,"rb"):nullptr;if(!f)return false;
        char head[16];int many=0,line=0;bool ok=std::fread(head,1,16,f)==16&&!std::memcmp(head,"RINGS004",8)&&std::fread(&starts,4,1,f)==1;
        if(ok){std::memcpy(&line,head+8,4);std::memcpy(&many,head+12,4);ok=line>1&&line<=1<<20&&many>0&&many<=64&&starts>0&&many%starts==0;}
        int near=0;ok=ok&&std::fread(&near,4,1,f)==1&&near>=0&&near<64;if(ok){moons.resize(size_t(near));ok=std::fread(moons.data(),sizeof(Moon),moons.size(),f)==moons.size();}
        if(ok){profile.resize(size_t(line)*4);patch.assign(size_t(many),{});ok=std::fread(profile.data(),8,size_t(line),f)==size_t(line);}
        for(size_t k=0;ok&&k<patch.size();k++){int n=0;float slide=0;ok=std::fread(&n,4,1,f)==1&&std::fread(&slide,4,1,f)==1&&n>0&&n<=1<<22;if(!ok)break;std::vector<float> b(size_t(n)*4);ok=std::fread(b.data(),16,size_t(n),f)==size_t(n);if(ok)patch[k].load(b.data(),n,slide,blocks);}
        std::fclose(f);return ok;
    }
    static const Pieces& get(){static const Pieces all(std::getenv("PERI_RINGS"));return all;}
};
struct Light {V to;V power;};                     // direction, colour times strength

// The pieces around one eye. Strips of ring, each turning at its own speed, joined over JOIN metres.
struct Drift {
    static constexpr int STRIPS=64;static constexpr double WIDE=480;static constexpr float JOIN=40;
    const Pieces& store;float ex=0,h=0,R=0,rx=0;double time=0;
    float along[STRIPS],shade[STRIPS],thick[STRIPS];int lane[STRIPS],turn[STRIPS],kind[STRIPS];float gx[2],gy[2],gz[2];
    struct Pull {float at,ahead,round,strength;};Pull pulls[2];int moons=0;      // moons inside the rings near the eye: metres outward from it, metres that the eye is ahead, once round, strength
    template<class Profile> Drift(const Pieces& s,double radius,double bearing,double height,double seconds,double gm,const Profile& tau):store(s),h(float(height)),R(float(radius)),time(seconds){
        const int64_t mid=int64_t(std::floor(radius/WIDE));ex=float(radius-double(mid)*WIDE);rx=float(std::fmod(radius,900.*4096));
        for(int k=0;k<STRIPS;k++){
            const int64_t i=mid+k-STRIPS/2;const double r=(double(i)+.5)*WIDE,w=std::sqrt(gm/(r*r*r)),n=std::round(2*M_PI*r/WIDE);
            double p=(bearing-std::fmod(w*seconds,2*M_PI))/(2*M_PI)*n+part(uint32_t(i))*n;p-=n*std::floor(p/n);const double j=std::floor(p);
            along[k]=float((p-j)*WIDE);lane[k]=int(j);turn[k]=int(n);
            const double most=std::max(tau(r-.3*WIDE),std::max(tau(r),tau(r+.3*WIDE)));const float t=float(most)*blockShare(most);int c=0;while(c+1<int(s.kind.size())&&s.kind[size_t(c)].shade<t*.8f)c++;
            kind[k]=c*s.starts;shade[k]=s.kind[size_t(c)].shade;thick[k]=s.kind[size_t(c)].thick;
        }
        for(const auto& m:s.moons)if(moons<2&&std::abs(m.orbit-radius)<3e6){double lead=(bearing-std::fmod(std::sqrt(gm/(m.orbit*m.orbit*m.orbit))*seconds,2*M_PI)+m.orbit*1e-6)/(2*M_PI);lead-=std::floor(lead);const double round=2*M_PI*m.orbit;pulls[moons++]={float(m.orbit-radius),float(lead*round),float(round),float(2.24*m.pull*m.orbit*m.orbit*m.orbit)};}
        const double r0=(double(mid)+.5)*WIDE,w0=std::sqrt(gm/(r0*r0*r0));
        for(int g=0;g<2;g++){const double side=s.grit[g].cell*Grit::cells;auto in=[&](double v){return float(v-side*std::floor(v/side));};gx[g]=in(radius);double turns=(bearing-std::fmod(w0*seconds,2*M_PI))/(2*M_PI);turns-=std::floor(turns);gy[g]=in(turns*std::round(2*M_PI*r0/side)*side);gz[g]=in(height);}
    }
    I strip(F k)const{return toI(hi(0,lo(STRIPS-1,k+float(STRIPS/2))));}
    static F join(F v){return ease(sat(v*(1/JOIN)))*(1-ease(sat((v-float(WIDE))*(1/JOIN))));}
    I square(I s,I j)const{                       // the name of square j (counted from the eye's) in a strip
        I n=fetchI(turn,s),a=addi(fetchI(lane,s),j);a=selI(_mm512_cmpge_epi32_mask(a,n),_mm512_sub_epi32(a,n),a);a=selI(_mm512_cmplt_epi32_mask(a,ivec(0)),addi(a,n),a);
        return hash(addi(muli(a,501125321),muli(addi(s,ivec(int(std::floor(R/WIDE)))),1136930381)));
    }
    I which(I strips,I name)const{return addi(fetchI(kind,strips),toI(floorF(toF(both(shr(name,12),1023))*(float(store.starts)*(1/1024.f)))));}      // the piece that lies in a square
    // Shade of the columns at X, Y (metres from the eye) against the mean.
    F density(F X,F Y,F width,F* unseen=nullptr)const{      // unseen: how much of its unevenness is too fine for this width
        F q=X+ex,k=floorF(q*float(1/WIDE)),x=q-k*float(WIDE),level=lo(6.f,hi(0.f,logF(width*.5f)));
        F fade=ease(sat((level-2.6f)*.8f));if(unseen)*unseen=fade;if(all(fade>.9999f))return 1;
        F l=floorF(level),part=level-l;F sum=0;
        for(int a=0;a<2;a++){
            const F xs=a?x+float(WIDE):x,wx=join(xs);if(a&&!any(wx>0))break;
            const I s=strip(a?k-1:k);const F y0=fetch(along,s)+Y,j=floorF(y0*float(1/WIDE)),y=y0-j*float(WIDE);
            for(int b=0;b<2;b++){
                const F ys=b?y+float(WIDE):y,w=wx*join(ys);if(b&&!any(w>0))break;
                const I n=square(s,toI(b?j-1:j));const F u=(xs+toF(both(n,63))*CELL)*.5f,v=(ys+toF(both(shr(n,6),63))*CELL)*.5f;
                const I p=muli(which(s,n),MAP*MAP);F value=0;
                for(int half=0;half<2;half++){const F lv=lo(6.f,l+float(half));const Mask here=half?part>0:Mask(0xffff);if(!any(here))break;
                    const I m=toI(lv),last=_mm512_srlv_epi32(ivec(MAP),m),wrap=_mm512_sub_epi32(last,ivec(1)),shift=_mm512_sub_epi32(ivec(8),m),begin=addi(fetchI(store.level,m),_mm512_srlv_epi32(p,addi(m,m)));
                    const F f=toF(last)*(1.f/MAP),uu=u*f-.5f,vv=v*f-.5f,i=floorF(uu),jj=floorF(vv),fu=uu-i,fv=vv-jj;auto in=[&](I x){return I(_mm512_and_si512(x,wrap));};
                    const I a0=in(toI(i)),a1=in(addi(toI(i),ivec(1))),b0=addi(begin,_mm512_sllv_epi32(in(toI(jj)),shift)),b1=addi(begin,_mm512_sllv_epi32(in(addi(toI(jj),ivec(1))),shift));const float* t=store.map.data();
                    value=value+mix(mix(fetch(t,addi(a0,b0)),fetch(t,addi(a1,b0)),fu),mix(fetch(t,addi(a0,b1)),fetch(t,addi(a1,b1)),fu),fv)*(half?part:1-part);}
                sum=sum+w*value;
            }
        }
        return mix(sum,1.f,fade);
    }
    // Gravel thins out with the blocks, but where they crowd it sticks to them and none is left between.
    static F gathered(F d){return .6f+.4f*lo(1.f,d);}
    // Variance of the shade where the ring is this dense, from the pieces. In the densest parts what the pieces leave out closes the gaps: nothing shines through.
    F loose(F tau)const{const F t=tau*Shares(tau).s[0];const auto& p=store.kind;F v=p[0].loose;for(size_t k=1;k<p.size();k++)v=mix(v,F(p[k].loose),sat((t-p[k-1].shade)/(p[k].shade-p[k-1].shade)));const F b=.4f+.6f*Shares(tau).s[0];return v*sq(b)*(1-.85f*ease(sat(tau-1.2f)));}
    // A dense sheet does not lie still: bumps push harder where it is crowded, and it swings into fine waves all round the planet, 225 m apart,
    // with sharp crests (viscous overstability: Schmidt and others 2001; seen by Cassini, Thomson and others 2007). Trains of them meet and break.
    F ripples(F X,F width,F tau)const{
        const F on=ease(sat((tau-.45f)*2.f))*ease(sat((150-width)*.012f));if(!any(on>0))return 1;
        const F q=(X+rx)*(1/900.f),k=floorF(q),f=q-k,e=ease(f);auto draw=[&](F at,int salt){return toF(both(shr(hash(addi(muli(toI(at),501125321),ivec(salt))),7),1023))*(1.f/1023);};
        const F lag=mix(draw(k,19),draw(k+1,19),e),high=on*(.12f+.5f*sq(mix(draw(k,83),draw(k+1,83),e)));
        return sqrtF(1-sq(high))/(1-high*sine((f*4+lag*3)*6.2831853f));
    }
    // Ice that has passed a moon swings in and out, once in 3 pi times its distance from the moon's path: the edge of a gap runs in waves, and the
    // ice beside it is pressed into slanted streaks, until neighbours cross and bumps end it (Cuzzi and Scargle 1985; Showalter and others 1986).
    void swing(F& X,F Y,F width,F& press)const{
        for(int i=0;i<moons;i++){const Pull& p=pulls[i];const F D=X-p.at,far=hi(absF(D),2e4f);const Mask here=far<3e5f;if(!any(here))continue;
            F s=(p.ahead+Y)*(1/p.round);s=s-floorF(s);s=sel(D<0,s,1-s)*p.round;const F high=p.strength/sq(far),turn=s/(1.5f*far),cross=high*turn/far,on=mask(expn(sq(cross))*ease(sat((3e5f-far)*1e-5f))/(1+sq(width*turn/(2*far))),here);
            press=press/(1-lo(.8f,cross)*on*sine(turn+1.5707963f));X=X-high*on*sine(turn);}
    }
    // Slanting light crosses several clumps, fewer along them: they trail by 24 degrees, some 20 m wide and 90 m long.
    static F across(V d,F up,F H){return 1/(1+H/up*(absF(d.x*.914f+d.y*.407f)*(1/20.f)+absF(d.y*.914f-d.x*.407f)*(1/90.f)));}
    // Sunlight that has gone from block to block: strong on the lit side, weak behind a dense sheet. deep: share of the sheet between here and the sun.
    static F bounced(F tau,F deep){const F full=1-expn(tau);return (.03f+.17f*full)*(1-deep)+(.03f+.09f*full)*deep/(1+1.6f*tau);}
    static F logF(F x){return F(_mm512_add_ps(_mm512_getexp_ps(hi(x,1e-6f).v),(F(_mm512_getmant_ps(hi(x,1e-6f).v,_MM_MANT_NORM_1_2,_MM_MANT_SIGN_zero))-1).v));}
    static F profile(F z,F H){F q=z/H;return sq(sat(1-q*q))*(.9375f/H);}      // share of the shade per metre of height
    static F above(F z,F H){F q=lo(1.f,hi(-1.f,z/H));return .5f-q*(.9375f-sq(q)*(.625f-.1875f*sq(q)));}      // share of the sheet over height z

    struct Hit {I owner=ivec(0);F a=0,t=0,tone=0,size=0,open=0;V n{0.f,0.f,0.f};};
    static constexpr float LEAST=.6f;                // radius in pixels under which a block is part of the veil
    static F smallest(F q){return ease(sat((q-LEAST)*(1/LEAST)));}          // how far a block of radius q pixels is drawn by itself
    // One block: solid lump or, a few pixels wide, a ball.
    void meet(Mask live,V o,V d,V c,F r,I id,F pixel,F ta,F tb,F far,Hit& cell)const{
        const F mid=dot(c-o,d);const V off=c-o-d*mid;const F d2=dot(off,off),foot=hi(1e-5f,mid*pixel);
        Mask near=live&(d2<sq(1.36f*r+foot))&(mid+r*1.4f>ta)&(mid-r*1.4f<tb)&(mid+1.4f*r>0);if(!any(near))return;
        const F q=r/foot,drawn=smallest(q);near=near&(drawn>0);if(!any(near))return;
        const F gap=sqrtF(d2);F alpha=sat(.5f+(r-gap)/foot)*(sq(q)/(sq(q)+.0833f)),t=mid-sqrtF(sq(r)-d2);V n=(d*(t-mid)-off)*(1/hi(1e-6f,sqrtF(sq(t-mid)+d2)));F open=.8f;
        const Mask large=near&(q>2.f);
        if(any(large)){
            // The block turns slowly round an axis of its own; small ones faster, all with the same speed at their skin.
            const I s=hash(id);auto digit=[&](int k){return toF(both(shr(s,k),1023))*(1.f/1023)-.5f;};const V axis=norm(V(digit(0),digit(10),digit(20))+V(.001f));
            const F spin=toF(both(shr(hash(xori(id,ivec(0x51f3a7))),4),1023))*.00613592f+F(float(std::fmod(time,86400.)))*lo(.35f,.0016f/r);
            const F sn=sine(spin),cs=sine(spin+1.5707963f);auto turned=[&](V v,F w){return v*cs+cross(axis,v)*w+axis*(dot(v,axis)*(1-cs));};
            const V e=turned(d,-sn),b=turned(off,-sn)*(-1/r);const F close=dot(b,b);
            const auto& shapes=Shapes::get();const I kindOf=both(shr(s,30),7);F l=-sqrtF(sq(1.4f)-close),end=-l,least=9,dist=0;Mask going=large&(close<sq(1.4f));l=hi(l,-mid/r);
            Mask hit=0;const F thin=.35f/q;
            for(int i=0;i<14&&any(going);i++){dist=shapes.at(kindOf,b+e*l);least=sel(going,lo(least,dist),least);const Mask in=going&(dist<thin*.5f+.004f);hit=hit|in;going=going&~in;l=sel(going,l+hi(dist*.92f,.02f),l);going=going&(l<end);}
            F wide;V body=shapes.side(kindOf,b+e*l,wide);body=body*(1/hi(1e-4f,len(body)));
            // Finer lumps on the lump, as far as the picture shows them.
            const F fine=ease(sat((q-6.f)*(1/12.f)));
            if(any(hit&(fine>0))){V p=b+e*l;for(int o=0;o<4;o++){const float k=o==0?3.1f:o==1?7.9f:o==2?21.f:57.f;const F on=ease(sat((q/k-1.8f)*.3f));if(!any(hit&(on>0)))break;p=V(.36f*p.x+.48f*p.y-.8f*p.z,-.8f*p.x+.6f*p.y,.48f*p.x+.64f*p.y+.6f*p.z);const V u=p*k,c(floorF(u.x),floorF(u.y),floorF(u.z));      // each grain of its own size and place, some left out
                const I grain=hash(addi(muli(toI(c.x),501125321),addi(muli(toI(c.y),1136930381),addi(muli(toI(c.z),1720413743),id))));auto part=[&](int b){return toF(both(shr(grain,b),255))*(1.f/255);};
                const F size=.24f+.24f*part(0),room=.5f-size;const V w=(u-c-V(.5f)-V((2*part(8)-1)*room,(2*part(16)-1)*room,(2*part(24)-1)*room))*(1/size);F pit;V g=shapes.side(both(shr(grain,5),7),w,pit);const F edge=smooth(1.35f,.8f,len(w));V back=o==0?V(.36f*g.x-.8f*g.y+.48f*g.z,.48f*g.x+.6f*g.y+.64f*g.z,-.8f*g.x+.6f*g.z):g;body=body+back*(on*edge*.4f);wide=wide*(1-on*edge*(1-pit)*.5f);}body=body*(1/hi(1e-4f,len(body)));}
            const V world=turned(body,sn);const F solid=sel(hit,F(1),sat(.5f-least*q));
            // The profile and the traced shape overlap in projected
            // area. Blend moments with their covered area, never with
            // the colour behind the particle.
            const F fraction=mask(ease(sat(.5f*q-1.f)),large);
            const F a=mix(alpha,solid,fraction);
            const F w=mask(sat(fraction*solid/hi(F(1.e-6f),a)),large);
            t=mix(t,mid+l*r,w);n=mix(n,world,w);open=mix(open,wide,w);alpha=a;
        }
        alpha=mask(alpha*drawn,near&atMost(ta,t)&(t<tb)&(t<far)&(t>.02f));if(!any(alpha>0))return;
        const F tone=toF(both(shr(hash(xori(id,ivec(0x3c6ef372))),8),1023))*(1.f/1023);
        const Mask front=t<cell.t/hi(1e-6f,cell.a);const F keep=sel(front,1-alpha,F(1)),add=sel(front,alpha,alpha*(1-cell.a));
        cell.owner=_mm512_mask_mov_epi32(cell.owner,add>cell.a*keep,id);cell.a=cell.a*keep+add;cell.t=cell.t*keep+t*add;cell.n=cell.n*keep+n*add;cell.tone=cell.tone*keep+tone*add;cell.size=cell.size*keep+r*add;cell.open=cell.open*keep+open*add;
    }
    // The simulated blocks between t0 and t1.
    template<class Local> Hit blocks(V d,V from,F t0,F t1,F pixel,const Local& local,bool shadow=false,I self=ivec(0))const{
        Hit out;Mask alive=t1>t0;if(!any(alive))return out;
        const F X=from.x+ex+d.x*t0,sgn=sel(d.x<0,F(-1),F(1));F k=sel(d.x<0,floorF(X*float(1/WIDE)),floorF((X-JOIN)*float(1/WIDE)));
        const V inv(1/sel(absF(d.x)<1e-6f,F(1e-6f),d.x),1/sel(absF(d.y)<1e-6f,F(1e-6f),d.y),1/sel(absF(d.z)<1e-6f,F(1e-6f),d.z));
        for(int round=0;round<18&&any(alive);round++,k=k+sgn){
            const I s=strip(k);const V o(from.x+ex-k*float(WIDE),from.y+fetch(along,s),from.z);
            const F xa=(0-o.x)*inv.x,xb=(float(WIDE)+JOIN-o.x)*inv.x;F ta=hi(t0,lo(xa,xb)),tb=lo(t1,hi(xa,xb));
            Mask live=alive&(ta<tb);alive=alive&(lo(xa,xb)<t1);if(!any(live))continue;
            const F full=1/hi(1e-6f,fetch(shade,s));const Store& w=store.blocks;
            const V at=o+d*(ta+1e-3f);V c(floorF(at.x*(1/CELL)),floorF(at.y*(1/CELL)),floorF(at.z*(1/CELL)));
            const V step(sel(d.x<0,F(-1),F(1)),sel(d.y<0,F(-1),F(1)),sel(d.z<0,F(-1),F(1))),wide(absF(inv.x)*CELL,absF(inv.y)*CELL,absF(inv.z)*CELL);
            V to(((c.x+sel(d.x<0,F(0),F(1)))*CELL-o.x)*inv.x,((c.y+sel(d.y<0,F(0),F(1)))*CELL-o.y)*inv.y,((c.z+sel(d.z<0,F(0),F(1)))*CELL-o.z)*inv.z);F t=ta,share=0;      // to: where the ray leaves its cell on each axis
            for(int n=0;n<160;n++){
                live=live&(t<tb)&(out.a<.995f);if(!any(live))break;
                const F next=lo(to.x,lo(to.y,to.z));
                if(n%8==0){const F q=local(from.x+d.x*t);share=q*Shares(q).s[0]*full;}
                const Mask layer=live&(absF(c.z+.5f)<DEEP);Hit cell;
                if(any(layer)){
                    const F j=floorF(c.y*(1/60.f)),cy=c.y-j*60;
                    for(int b=0;b<2;b++){
                        const Mask here=layer&(b?cy<5.f:Mask(0xffff));if(!any(here))break;
                        const I name=square(s,toI(b?j-1:j));const F y=b?cy+60:cy;
                        const I index=addi(addi(both(addi(toI(c.x),name),63),muli(both(addi(toI(y),shr(name,6)),63),CELLS)),addi(muli(toI(hi(0,lo(LAYERS-1,c.z+DEEP))),CELLS*CELLS),muli(which(s,name),CELLS*CELLS*LAYERS)));
                        {const Mask mine=here;
                            I i=fetchI(w.first.data(),index);const I end=fetchI(w.first.data()+1,index);i=_mm512_maskz_mov_epi32(mine,i);
                            for(Mask more=mine&_mm512_cmplt_epi32_mask(i,end);any(more);i=addi(i,ivec(1)),more=mine&_mm512_cmplt_epi32_mask(i,end)){
                                const I safe=_mm512_maskz_mov_epi32(more,i);const F r=fetch(w.r.data(),safe);more=more&(r>t*pixel*LEAST);if(!any(more))break;const F rank=fetch(w.rank.data(),safe);if(!any(more&(rank<share)))continue;const V b0(fetch(w.x.data(),safe),fetch(w.y.data(),safe),fetch(w.z.data(),safe));
                                const V at(c.x*CELL+b0.x,c.y*CELL+b0.y,c.z*CELL+b0.z);const V rel=at-o;const F m=dot(rel,d);const V side=rel-d*m;
                                Mask may=more&(rank<share)&(dot(side,side)<sq(1.36f*r+m*pixel));if(!any(may))continue;
                                const I id=hash(addi(fetchI(w.id.data(),safe),name));if(shadow)may&=_mm512_cmpneq_epi32_mask(id,self);may=may&(rank<join(at.x)*join(y*CELL+b0.y)*share);if(any(may))meet(may,o,d,at,r,id,pixel,t-.01f,next,t1,cell);
                            }
                        }
                    }
                }
                add(out,cell,live);if(shadow&&all((out.a>.9f)|~live))break;
                advance(c,to,step,wide,next);t=next;
                live=live&~(atMost(DEEP,c.z)&(d.z>0))&~((c.z<-DEEP)&(d.z<0));
            }
            alive=alive&(out.a<.995f);
        }
        return out;
    }
    static void advance(V& c,V& to,V step,V wide,F next){const Mask x=atMost(to.x,next),y=~x&atMost(to.y,next),z=~x&~y;c.x=sel(x,c.x+step.x,c.x);c.y=sel(y,c.y+step.y,c.y);c.z=sel(z,c.z+step.z,c.z);to.x=sel(x,to.x+wide.x,to.x);to.y=sel(y,to.y+wide.y,to.y);to.z=sel(z,to.z+wide.z,to.z);}
    static void add(Hit& out,const Hit& cell,Mask m){if(!any(cell.a>0))return;const F w=mask(1-out.a,m);out.owner=_mm512_mask_mov_epi32(out.owner,w*cell.a>out.a,cell.owner);out.t=out.t+w*cell.t;out.n=out.n+cell.n*w;out.tone=out.tone+w*cell.tone;out.size=out.size+w*cell.size;out.open=out.open+w*cell.open;out.a=out.a+w*cell.a;}
    // Gravel between the blocks. `local(X)` is the shade of the ring there.
    template<class Local> Hit gravel(int g,V d,F t0,F t1,F pixel,const Local& local)const{
        Hit out;const Grit& s=store.grit[g];const float cell=s.cell,ic=1/cell;Mask live=t1>t0;if(!any(live))return out;
        const V o(gx[g],gy[g],gz[g]);const V inv(1/sel(absF(d.x)<1e-6f,F(1e-6f),d.x),1/sel(absF(d.y)<1e-6f,F(1e-6f),d.y),1/sel(absF(d.z)<1e-6f,F(1e-6f),d.z));
        const V at=o+d*(t0+1e-4f);V c(floorF(at.x*ic),floorF(at.y*ic),floorF(at.z*ic));const V step(sel(d.x<0,F(-1),F(1)),sel(d.y<0,F(-1),F(1)),sel(d.z<0,F(-1),F(1))),wide(absF(inv.x)*cell,absF(inv.y)*cell,absF(inv.z)*cell);
        V to(((c.x+sel(d.x<0,F(0),F(1)))*cell-o.x)*inv.x,((c.y+sel(d.y<0,F(0),F(1)))*cell-o.y)*inv.y,((c.z+sel(d.z<0,F(0),F(1)))*cell-o.z)*inv.z);F t=t0;      // to: where the ray leaves its cell on each axis
        const F H=fetch(thick,strip(0));F share=0;
        for(int n=0;n<260;n++){
            live=live&(t<t1)&(out.a<.995f);if(!any(live))break;
            if(n%16==0){const F q=local(d.x*t);share=gathered(density(d.x*t,d.y*t,F(12.f)))*q*Shares(q).s[g+1]*(1/s.density);}
            const F next=lo(to.x,lo(to.y,to.z));
            const F there=share*profile(h+d.z*t,H);
            auto wrap=[&](F v){return toI(v-floorF(v*(1.f/Grit::cells))*float(Grit::cells));};
            const I index=addi(addi(wrap(c.x),muli(wrap(c.y),Grit::cells)),muli(wrap(c.z),Grit::cells*Grit::cells));
            I i=fetchI(s.blocks.first.data(),index);const I end=fetchI(s.blocks.first.data()+1,index);Hit found;
            for(Mask more=live&(there>0)&_mm512_cmplt_epi32_mask(i,end);any(more);i=addi(i,ivec(1)),more=more&_mm512_cmplt_epi32_mask(i,end)){
                const I safe=_mm512_maskz_mov_epi32(more,i);more=more&(fetch(s.blocks.rank.data(),safe)<there);if(!any(more))break;const F r=fetch(s.blocks.r.data(),safe);const Mask large=more&(r>t*pixel*LEAST);if(!any(large))continue;const V p(c.x*cell+fetch(s.blocks.x.data(),safe),c.y*cell+fetch(s.blocks.y.data(),safe),c.z*cell+fetch(s.blocks.z.data(),safe));
                const V rel=p-o;const F m=dot(rel,d);const V side=rel-d*m;Mask may=large&(dot(side,side)<sq(1.36f*r+m*pixel));if(!any(may))continue;
                const V square(floorF(p.x*(ic/Grit::cells)),floorF(p.y*(ic/Grit::cells)),floorF(p.z*(ic/Grit::cells)));
                const I id=hash(addi(fetchI(s.blocks.id.data(),safe),addi(muli(toI(square.x),501125321),addi(muli(toI(square.y),1136930381),muli(toI(square.z),1720413743)))));
                if(any(may))meet(may,o,d,p,r,id,pixel,t-.002f,next,t1,found);
            }
            add(out,found,live);
            advance(c,to,step,wide,next);t=next;
        }
        return out;
    }
    // The projected mean normal of the unresolved sphere is -2d/3.
    static F bounceMean(V d,V sun){
        return (.944f*.8f)*(.75f+.30f*dot(d,sun)-(.70f/3.f)*d.z*sel(sun.z>0,F(1),F(-1)));
    }
    static F skyMean(V d){return (.944f*.8f)*sat(.45f+(1.1f/3.f)*d.x);}
    // Light sent back by a population of blocks.
    static F normalMean(F c){
        // Integrate over visible projected area. For a sphere the positive
        // cosine integrates to two thirds at opposition. The visible lit
        // disk fraction supplies the first variation for the soft terminator.
        c=hi(-1.f,lo(1.f,c));
        const F a=.25f*lambertBall(c);
        const F lit=.05f*(1.f-c)+.0031831f*sqrtF(hi(0.f,1.f-sq(c)));
        return (a+lit)*(1.f/1.1f)*(.72f+.28f*.8f);
    }
    static F lambertBall(F c){F s=sqrtF(1-c*c),a=arc(-c);return (s+(3.14159265f-a)*(-c))*.8488264f;}      // c: cosine between the ray and the way to the sun, both from the eye
    static F arc(F x){F a=absF(x),p=sqrtF(1-a)*(1.5707288f+a*(-.2121144f+a*(.074261f-.0187293f*a)));return sel(x<0,3.14159265f-p,p);}

    static Mask facing(F sun,F ray){return Mask((sun>0)^~Mask(ray<0));}      // does the eye see the lit side?
    // The sheet from so far away that no clump shows: the same light as in trace(), added up by formula from one side to the other.
    template<class Zones,class Radial,class Sun> F even(V d,F m,F span,F pixel,F H,Mask in,const Zones& zone,const Radial& radial,const Light* lights,int many,const Sun& seen,V glow,V& colour)const{
        const F X=radial(m);const Zone q=zone(X,hi(m*pixel*sqrtF(1+sq((d.x*(R+d.x*m)+d.y*d.y*m)/hi(1.f,R+X)/hi(absF(d.z),.4f*pixel))),span*sqrtF(1-sq(d.z))*absF((d.x*(R+d.x*m)+d.y*d.y*m)/hi(1.f,R+X))),d.y*m);
        const F mu=hi(absF(d.z-q.lean*d.x),.003f),rough=loose(q.tau),x=q.tau/mu;
        const F sheet=x*spread(rough*across(d,mu,H)*x),a=hi(1e-5f,sheet+q.dust/mu),fine=q.dust/(mu*a),gone=expn(a),hidden=1-gone,late=(1-gone*(1+a))/a;      // late: the light of a layer that grows evenly from this side to the other
        const V ice=skin(q.ice,F(.5f));V e(0.f);F first=0;
        for(int l=0;l<many;l++){const Light& s=lights[l];const F sun=seen(l,m);if(!l)first=sun;const F c=dot(d,s.to),up=hi(.004f,absF(s.to.z-q.lean*s.to.x)),y=q.tau/up,b=y*spread(rough*across(s.to,up,H)*y)+q.dust/up;
            const F gap=b-a,behind=sel(absF(gap)<.01f*a,a*gone,a*(gone-expn(b))/sel(absF(gap)<.01f*a,F(1),gap)),lit=sel(facing(s.to.z,d.z),a/(a+b)*(1-expn(a+b)),behind)*sun;
            const F forward=.25f*(1-.76f)/(pow15(1.76f-1.743f*c));e=e+(ice*s.power)*(lit*normalMean(c)*(1-fine))+s.power*(lit*fine*forward);}
        const F bright=bounced(q.tau,F(0)),dim=bounced(q.tau,F(1)),near=sel(facing(lights[0].to.z,d.z),bright*(hidden-late)+dim*late,dim*(hidden-late)+bright*late);
        const V key=lights[0].to;
        const F mean=bounceMean(d,key);
        e=e+ice*(lights[0].power*(first*absF(key.z)*near*mean)+glow*(skyMean(d)*hidden))*(1-fine);
        const F share=mask(q.area,in);colour=e*(1/hi(1e-5f,hidden));return hidden*share;
    }
    // All of it. d: direction in the ring's frame, unit; from `after` to `far` metres; seen(l,t): share of light l that the planet lets through at t.
    // Out: the light of the ring where it hides the sky, where its first solid block is; returns the share of sky that it hides.
    template<class Profile,class Sun> F trace(V d,F after,F far,F pixel,const Profile& row,const Light* lights,int many,const Sun& seen,V glow,V& colour,F& depth,float advance=0,F plane=F(0))const{
        const auto zone=[&](F X,F width,F Y=F(0)){F press=1;if(moons)swing(X,Y,width,press);Zone z=row(X,width);z.tau=z.tau*press*ripples(X,width,z.tau);return z;};
        const F H=hi(fetch(thick,strip(0)),12.f),dz=sel(absF(d.z)<1e-7f,signOf(d.z)*1e-7f,d.z);
        const F origin=advance>0?plane:F(h);
        const F a=(-H-origin)/dz,b=(H-origin)/dz;F t0=hi(after,lo(a,b));const F start=origin+dz*t0;const Mask outer=lo(a,b)>after;const F z0=sel(outer,signOf(dz)*(-H),start);      // from far away the height at the way in is known better than a float can add up
        const F span=lo(far-t0,sel(outer,2*H/absF(dz),hi(a,b)-t0));
        // Only now restore the distance from the eye.
        t0=t0+advance;far=far+advance;
        const F t1=t0+span;Mask in=span>0;if(!any(in)){colour=V(0.f);depth=1e12f;return 0;}
        auto radial=[&](F t){const F x=d.x*t,y=d.y*t,q=sqrtF(sq(R+x)+sq(y));return sel(R+x>0,x+sq(y)/hi(1.f,R+x+q),q-R);};      // metres farther from the planet than the eye
        auto local=[&](F X){return zone(X,F(250.f)).tau;};
        // Once both the largest object and the last spatial variation of
        // the ensemble fit in the footprint, integrate the whole column.
        // Opacity and the energy it intercepts have one common weight.
        const float radiusMax=std::max({1.e-6f,store.area[0].maximum,store.area[1].maximum,store.area[2].maximum});
        const F firstPixel=t0*pixel,areaWidth=firstPixel/sqrtF(hi(.02f,absF(d.z)));
        const F whole=ease(sat(logF(areaWidth*.5f)-3.85f))*ease(sat(firstPixel*(LEAST/radiusMax)-1.f));
        const Mask uniform=in&(whole>0.f);
        V sheet(0.f);F alphaSheet=0.f;
        if(any(uniform)){
            alphaSheet=even(d,t0+.5f*span,span,pixel,H,uniform,zone,radial,lights,many,seen,glow,sheet);
            if(!any(in&(whole<1.f))){colour=sheet;depth=1e12f;return alphaSheet;}
        }
        // Solid blocks as far as each population shows, nearest first.
        Hit hits[3];
        for(int g=0;g<3;g++){const float radius=store.area[g].maximum; F stop=lo(t1,(radius/LEAST)/pixel);for(int k=0;k<g;k++)stop=sel(hits[k].a>.99f,lo(stop,hits[k].t*(1/hi(1e-6f,hits[k].a))),stop);if(!any(stop>t0))continue;      // nothing is seen behind a block
            hits[g]=g?gravel(g-1,d,t0,stop,pixel,local):blocks(d,V(0.f,0.f,h),t0,stop,pixel,local);}
        for(auto& q:hits){const F k=1/hi(1e-6f,q.a);q.t=sel(q.a>0,q.t*k,F(1e12f));q.tone=q.tone*k;q.open=q.open*k;q.n=q.n*(1/hi(1e-6f,len(q.n)));}
        for(int k=0;k<3;k++){const int i=k==1?1:0,j=i+1;const Mask m=hits[j].t<hits[i].t;Hit x=hits[i],y=hits[j];auto swap=[&](F& p,F& q){F u=sel(m,q,p);q=sel(m,p,q);p=u;};swap(x.a,y.a);swap(x.t,y.t);swap(x.tone,y.tone);swap(x.size,y.size);swap(x.open,y.open);swap(x.n.x,y.n.x);swap(x.n.y,y.n.y);swap(x.n.z,y.n.z);x.owner=_mm512_mask_mov_epi32(hits[i].owner,m,hits[j].owner);y.owner=_mm512_mask_mov_epi32(hits[j].owner,m,hits[i].owner);hits[i]=x;hits[j]=y;}
        V sum(0.f);F through=1;depth=1e12f;Mask done[3]={0,0,0};
        auto solid=[&](Hit q,Mask now){
            q.a=mask(q.a,now&(through>.004f));if(!any(q.a>0))return;const F X=radial(q.t);const Zone z=zone(X,F(250.f),d.y*q.t);const F zz=h+d.z*q.t;const V p=V(0.f,0.f,h)+d*q.t;
            const V ice=skin(z.ice,q.tone)*(.72f+.28f*q.open);V e(0.f);F open=1;const F here=density(d.x*q.t,d.y*q.t,F(8.f));
            const F angularSize=q.size/hi(1.e-6f,q.a*q.t*pixel);
            // Resolve the shadow at the same angular scales as the
            // measured silhouette. Only the remaining column can also
            // attenuate the light as an unresolved population.
            const F sunWeight=ease(sat(.5f*angularSize-1.f));
            const F radius=q.size/hi(1.e-6f,q.a);
            const V origin=p+q.n*(radius*.05f+.02f);
            const F rayLength=F(70.f),cone=F(.0046f);
            const F traced=(1.f-store.area[0].unresolved(LEAST*cone*rayLength*.5f))*Shares(z.tau).s[0];
            for(int l=0;l<many;l++){
                const Light& s=lights[l];
                const F face=(dot(q.n,s.to)+.10f)*(1/1.10f);
                const Mask light=(face>0)&(q.a>0);
                if(!any(light))continue;
                const F sun=seen(l,q.t);
                if(!any(sun>0))continue;
                const F mu=hi(.02f,absF(s.to.z)),aboveHere=above(zz,H);
                const F over=sel(s.to.z>0,aboveHere,1.f-aboveHere);
                const F path=z.tau*here*over/mu;
                F lit=expn(path);
                const Mask want=light&(sunWeight>0.f)&(sun>0);
                if(any(want)){
                    const auto occluder=blocks(s.to,origin,mask(F(.01f),want),mask(rayLength,want),cone,local,true,q.owner);
                    const F crossed=absF(aboveHere-above(zz+s.to.z*rayLength,H));
                    const F rest=hi(F(0.f),path-z.tau*here*crossed*traced/mu);
                    const F free=1.f-occluder.a;
                    lit=mix(lit,expn(rest)*free,sunWeight);
                    if(!l)open=mix(1.f,free,sunWeight);
                }
                e=e+s.power*(hi(0,face)*lit*sun);
            }
            const auto& key=lights[0];
            const F deep=key.to.z.v[0]>0?above(zz,H):1-above(zz,H);
            const F cavity=q.open*(.42f+.58f*open);
            const F normal=.75f-.45f*dot(q.n,key.to)+.35f*q.n.z*sel(key.to.z>0,F(1),F(-1));
            e=e+(key.power*(seen(0,q.t)*absF(key.to.z)*bounced(z.tau*here,deep)))*(cavity*normal)+
                  glow*(cavity*sat(.45f-.55f*q.n.x));
            sum=sum+ice*e*(through*q.a);depth=sel((through*q.a>.4f)&(q.t<depth),q.t,depth);through=through*(1-q.a);
        };
        // What is too small to see singly, between and behind the solids.
        // A ray's quadrature cannot depend on the other rays in its packet.
        constexpr int steps=16;
        const F distance=t0+6.f,ratio=hi(0.f,span/distance);
        const F g0=sqrtF(sqrtF(sqrtF(sqrtF(1+ratio)))),stretched=ease(sat(ratio*2.f));
        F g=1,s0=0;const F mu=absF(d.z),flat=sqrtF(hi(0.f,1-sq(d.z)));

        for(int k=0;k<steps;k++){
            g=g*g0;
            const F e=k+1==steps?span:mix(span*((k+1)*(1.f/steps)),distance*(g-1),stretched);
            const F sm=.5f*(s0+e),m=t0+sm,dt=e-s0;
            const F in0=above(z0+dz*s0,H),in1=above(z0+dz*e,H);s0=e;
            for(int i=0;i<3;i++){const Mask now=(hits[i].t<m)&(hits[i].a>0)&~done[i];if(any(now)){solid(hits[i],now);done[i]=done[i]|now;}}
            const Mask live=in&(through>.004f);if(!any(live))break;
            const F X=radial(m),z=z0+dz*sm,away=(d.x*(R+d.x*m)+d.y*d.y*m)/hi(1.f,R+X),pix=m*pixel,foot=hi(4.f-2*sat(pix-.5f),hi(pix/sqrtF(hi(.02f,mu)),dt*.25f*flat));const Zone q=zone(X,hi(pix*sqrtF(1+sq(away/hi(mu,.4f*pixel))),dt*absF(away)),d.y*m);
            const Shares part(q.tau);
            F unseen=0.f;
            for(int i=0;i<3;i++)unseen=unseen+part.s[i]*store.area[i].unresolved(LEAST*pix);
            F fade;const F even=density(d.x*m,d.y*m,foot,&fade),rough=fade*loose(q.tau);
            const F here=(gathered(even)+(even-gathered(even))*part.s[0])*spread(rough*across(d,hi(mu,.003f),H)*q.tau/hi(mu,.003f));const F solidPart=q.tau*here*unseen,body=(solidPart+q.dust)*profile(z,H)*dt,alpha=mask(q.area*(1-expn(body)),in);
            if(!any(alpha>0))continue;
            const F fine=q.dust/hi(1e-6f,solidPart+q.dust);V e0(0.f);F first=0;const V ice=skin(q.ice,F(.5f));
            // Clumps throw shadows on each other: the shade that counts for the sun lies halfway to where its light came in.
            F toward=even;if(any(live&(fade<.98f))){const V u=lights[0].to;const F w=lo(70.f,.5f*hi(0,u.z.v[0]>0?H*.7f-z:H*.7f+z)/hi(.05f,absF(u.z)));toward=density(d.x*m+u.x*w,d.y*m+u.y*w,foot);}
            for(int l=0;l<many;l++){const Light& s=lights[l];const F sun=seen(l,m);if(!l)first=sun;const F c=dot(d,s.to),up=hi(.004f,absF(s.to.z-q.lean*s.to.x));
                // Light and sight both fade along the step; added up by formula, or thick clumps come out dark.
                const F y=q.tau*((l==0||dot3(s.to,lights[0].to)>.9f?toward:even))/up,b=y*spread(rough*across(s.to,up,H)*y)+q.dust/up,o0=b*sel(s.to.z>0,in0,1-in0),o1=b*sel(s.to.z>0,in1,1-in1),x=body+o1-o0,lit=expn(sel(x>0,o0,o1+body))*fading(absF(x))/fading(body)*sun;const F forward=.25f*(1-.76f)/(pow15(1.76f-1.743f*c));
                e0=e0+(ice*s.power)*(lit*normalMean(c)*(1-fine))+s.power*(lit*fine*forward);}
            const V key=lights[0].to;
            const F deep=key.z.v[0]>0?above(z,H):1-above(z,H);
            e0=e0+ice*(lights[0].power*(first*absF(key.z)*bounced(q.tau*toward,deep)*bounceMean(d,key))+
                       glow*skyMean(d))*(1-fine);
            sum=sum+e0*(through*alpha);through=through*(1-alpha);
        }
        for(int i=0;i<3;i++)solid(hits[i],(hits[i].a>0)&~done[i]);
        const F cover=mask(mix(1-through,alphaSheet,whole),in);
        colour=mix(sum,sheet*alphaSheet,whole)*(1/hi(1e-5f,cover));return cover;
    }
    static F fading(F x){return sel(x<.01f,1-.5f*x,(1-expn(x))/hi(.01f,x));}      // mean of exp(-u) for u from 0 to x
    static float dot3(V a,V b){return dot(a,b).v[0];}
    static F signOf(F x){return sel(x<0,F(-1),F(1));}
    static F pow15(F x){return x*sqrtF(x);}
    // Blocks in rings send back about half of the light: old ice, roughened by bumps and dusted (Porco and others 2008).
    static V skin(F ice,F tone){const V sand(.36f,.28f,.225f),clean(.69f,.65f,.59f);return mix(sand,clean,sat(ice+.30f*(tone-.5f)))*(.88f+.12f*tone);}
};
}
