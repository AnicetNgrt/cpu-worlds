#pragma once
// The land of Cinder in the live game. Rules: planets/rules/cinder.md. Included inside peri::geo after paleo.hpp.
// Craters over 4 km, lava plains and their ages come from the simulated history, in the file PERI_CINDER_LAND (planets/live/cinder-map.cpp).
// Smaller ones are made here, down to 0.6 m: one crater for each site of nine grids in space, with the numbers of simulate/impacts.hpp.
// Around the places the older land stays, to the last bit. Without the file nothing changes.
namespace cinder {
inline const paleo::Archive atlas(2,8702,1420000,"PERI_CINDER_LAND","maps/cinder-land.pga");
constexpr int PLACES=5;                    // words 12 to 31 of the file: direction and radius in metres; the new land begins there and is complete at twice the radius
constexpr double MEAN=planets[2][1];       // heights in the file count from here
// Time is counted as u: craters over 1 km made per km2 since then. The file holds it in the byte that is the roughness of older files.
constexpr float CLOCK_LOW=-17.f,CLOCK_SPAN=15.f;
// One size step, 8/3 wide. A crater wider than `small` metres lives for life*(1+grow*(d/small-1)), then small impacts have worn it flat.
// The cell is 3.28 times the smallest crater: that gives 0.073 craters per d2 and doubling, the count at which as many go as come.
// hold: how much of the wear gets into its walls. Craters that reached through the dust into rock keep their shape longer (simulate/impacts.hpp).
struct Size {float cell,life,grow,keep,hold=1.f;};
constexpr float SMALL=1.f/3.28f;
constexpr Size SIZE[]={{5044.f,.05358f,1.912f,.611f,.4f},{1892.f,.01278f,1.915f,.670f,.4f},{709.3f,.003734f,1.454f,.924f,.4f},
    {266.f,.00122f,1.236f,1.f,.6f},{99.75f,4.099e-4f,1.186f,1.f,.9f},{37.41f,1.36e-4f,1.208f,1.f},
    {14.03f,4.376e-5f,1.265f,1.f},{5.26f,1.409e-5f,1.264f,1.f},{1.973f,4.539e-6f,1.263f,1.f},
    {.74f,1.464e-6f,1.263f,1.f},{.2775f,4.72e-7f,1.263f,1.f},{.104f,1.52e-7f,1.263f,1.f},{.039f,4.9e-8f,1.263f,1.f},{.0146f,1.58e-8f,1.263f,1.f}};
constexpr int ALL=int(sizeof(SIZE)/sizeof(SIZE[0]));
constexpr int SIZES=9;         // these shape the ground; the last ones, 0.6 m to 4 mm, only turn the light
constexpr int PAINT=5;         // the older land has its own craters over 12 m; here begin the ones that only turn the light on it

constexpr int CLODS=12;        // from here on half of the sites are lumps of dust, thrown out by the others

inline F power2(F x){          // 2^x
    const F i=floorF(x+.5f),f=x-i;
    const F p=1.f+f*(.693147181f+f*(.240226507f+f*(.0555041087f+f*(.00961812911f+f*(.00133335581f+f*.000154035304f)))));
    return F(_mm512_scalef_ps(p.v,i.v));
}
// What chance decides about the crater of one site: place in the cell, size, age, depth, direction it is longest across, how flat its floor is.
// The key is all it needs, so every ray and machine agrees.
struct Site {
    F x,y,z,wide,r,when,gain,ex,ey,ez,plain;
    static constexpr int WORDS=11;
    void roll(I h,const Size& size,int s){
        auto dice=[&]{h=muli(addi(h,shr(h,15)),0x5bd1e995);h=muli(addi(h,shr(h,13)),0x2545f491);return toF(shr(h,12))*(1.f/1048575.f);};
        x=(dice()-.5f)*.5f;y=(dice()-.5f)*.5f;z=(dice()-.5f)*.5f;
        const F q=sq(dice());wide=1.f+1.6667f*q*(.62f+.38f*q);r=(.5f*SMALL)*wide;      // as many of each size as survive: d^-2
        when=dice();const F lot=dice();
        // Small ones were mostly dug by thrown rock, which lands slowly and at a slant: shallow and long. In loose dust over
        // firm ground the floor stays flat. The large ones are made by fast impacts: round deep bowls.
        const F slow=dice();
        gain=sel(lot<size.keep,s>1?F(1.f-.6f*slow):F(1.f),F(0.f));
        if(s>=CLODS)gain=sel(lot<.5f,F(-.8f),gain);
        const F longer=s>1?F(.5f+.9f*slow):F(.5f);
        ex=(dice()-.5f)*longer;ey=(dice()-.5f)*longer;ez=(dice()-.5f)*longer;plain=s>1?sq(dice()):F(0.f);
    }
};
struct Pits {F height=F(0.f),fresh=F(0.f),shadow=F(0.f);V slope=V(0.f);};
struct Sun {V to;F rise,flat;};      // direction along the ground, height over it as a slope, and the share of the ground that has no such craters in its shape
struct Land {
    static constexpr uint32_t A=0x1f123bb5u,B=0x5a3b9c71u,D=0x2c8f1d49u;
    struct Phase {float x,y,z;uint32_t key;};
    paleo::Front map;
    Phase at[ALL];
    Vec to[PLACES];float keep[PLACES];
    float base=0.f,clear2=0.f;int near=0;
    static bool on(){return atlas.geometry!=nullptr;}
    static float first(F v){return _mm512_cvtss_f32(v.v);}

    // x,y,z: the point under the eye, metres from the middle, on the datum. before: height of the older land. Returns the height of the ground.
    double init(double x,double y,double z,double before){
        clear2=0.f;near=0;
        for(int s=0;s<ALL;s++){
            const double m=SIZE[s].cell;uint32_t key=0x51ed270bu*uint32_t(s+1);float* f=&at[s].x;int j=0;
            for(double v:{x,y,z}){const double q=v/m-.5,i=std::floor(q);key+=uint32_t(int64_t(i))*(j==0?A:j==1?B:D);f[j++]=float(q-i);}
            at[s].key=key;
        }
        if(!on())return before;
        double clear=1.e30;
        const auto* place=reinterpret_cast<const float*>(atlas.geometry-32+12);
        for(int i=0;i<PLACES;i++,place+=4){
            if(!(place[3]>0.f))continue;
            const double a=place[0]*1420000.-x,b=place[1]*1420000.-y,c=place[2]*1420000.-z;
            to[near]={float(a),float(b),float(c)};keep[near++]=place[3];
            clear=std::min(clear,std::sqrt(a*a+b*b+c*c)-2.*place[3]-1.);
        }
        clear2=clear>0.?float(std::min(clear*clear,1.e30)):0.f;
        map.init(2,x,y,z,MEAN,&atlas);
        const double r=1./std::sqrt(x*x+y*y+z*z);
        const V axis(Vec{float(x*r),float(y*r),float(z*r)});
        const F ratio=map.startRatio;
        const double land=MEAN+map.tall+double(first(craters<false>(V(0.f),axis,F(0.f),clock(ratio)).height));
        V turn;const double w=first(share<false>(V(0.f),turn));
        const double own=w>=1.?land:w<=0.?before:before+(land-before)*w;
        base=float(MEAN+map.tall-own);
        return own;
    }
    // Every ray of the packet is on new land.
    bool only(V p)const{return clear2>0.f&&all(dot(p,p)<clear2);}
    // 0 on the older land around the places, 1 on the new land.
    template<bool grad> F share(V p,V& turn)const{
        F w(on()?1.f:0.f);turn=V(0.f);
        if(!on()||only(p))return w;
        for(int k=0;k<near;k++){
            const V d=p-V(to[k]);const F r=sqrtF(dot(d,d)),t=sat((r-keep[k])*(1.f/keep[k])),e=ease(t);
            if constexpr(grad)turn=turn*e+d*(w*(6.f*t*(1.f-t))/(keep[k]*hi(1.f,r)));
            w=w*e;
        }
        return w;
    }
    static F clock(F ratio){return power2(CLOCK_LOW+CLOCK_SPAN*sat(((ratio-.017f)*(1.f/.983f)-.185f)*(1.f/1.062f)));}

    // A new crater of radius 1, seen after wear s = k u / r2, is e^(-t/W) (A + B t) with t the distance squared and W = w + 4 s: this is
    // exactly how a soft bowl spreads out. Averaging over a footprint is the same thing with a little more wear. Fitted to the bowls of
    // simulate/impacts.hpp: a depth of 0.18 widths, a rim of 0.021 widths, and as much rock in the rim and blanket as is missing in the hole.
    static constexpr float C0=-.36724925f,C1=.26528574f,WIDE=.7702061f,ROUND=.0012f,REACH2=.74f*.74f,END=20.f;
    // The eight sites round one cell. Rays side by side ask for the same cells again and again.
    struct Corners {Site site;F far2;uint32_t key=0;bool known=false;};
    // A new crater has a sharp rim, which such a curve cannot have. Falling blocks and small impacts round it soon, so only fresh ones are drawn
    // with this shape: (D + R) t (1.25 - t / 4) - D inside, or t^2 (1.5 - t / 2) where the floor is flat; outside the blanket falls as R / r^3.
    static constexpr float DEEP=.322f,RIM=.066f,CRISP=.05f;
    // born: the age of the ground in u. A larger crater wipes out what is smaller and older inside its rim: `wiped` of it, since `young`.
    template<bool grad> Pits craters(V p,V n,F footprint,F born,int from=0,int to=SIZES,const Sun* sun=nullptr)const{
        static thread_local Corners kept[ALL];
        const I step=_mm512_setr_epi32(0,int(A),int(B),int(A+B),int(D),int(A+D),int(B+D),int(A+B+D),0,int(A),int(B),int(A+B),int(D),int(A+D),int(B+D),int(A+B+D));
        const F cx(_mm512_setr_ps(0,1,0,1,0,1,0,1,0,1,0,1,0,1,0,1)),cy(_mm512_setr_ps(0,0,1,1,0,0,1,1,0,0,1,1,0,0,1,1)),cz(_mm512_setr_ps(0,0,0,0,1,1,1,1,0,0,0,0,1,1,1,1));
        const V p0(first(p.x),first(p.y),first(p.z)),n0(first(n.x),first(n.y),first(n.z)),apart=absV(p-p0),lean=absV(n-n0);
        const float spread=_mm512_reduce_max_ps((apart.x+apart.y+apart.z).v),tilt=2.f*_mm512_reduce_max_ps((lean.x+lean.y+lean.z).v)+1.e-4f;
        Pits o;F young(1.f),wiped(0.f);
        for(int s=from;s<to;s++){
            const Size& z=SIZE[s];const float m=z.cell,inv=1.f/m;
            const F seen=grad?smooth(.24f*m,.12f*m,footprint):smooth(.16f*m,.08f*m,footprint);      // a step along a ray needs no crater of two pixels
            if(!any(seen>0.f))break;
            const F qx=p.x*inv+at[s].x,qy=p.y*inv+at[s].y,qz=p.z*inv+at[s].z,i=floorF(qx),j=floorF(qy),k=floorF(qz);
            const F x=qx-i,y=qy-j,h=qz-k,blur=sq(footprint*inv)*(1.f/6.f);
            const I key=addi(addi(muli(toI(i),int(A)),muli(toI(j),int(B))),addi(muli(toI(k),int(D)),ivec(int(at[s].key))));
            F younger=young,wipes=wiped,score=sq(wiped)/young;
            auto add=[&](F dx,F dy,F dz,F wide,F r,F when,F gain,F ex,F ey,F ez,F plain){
                const F off=dx*n.x+dy*n.y+dz*n.z,tx=dx-n.x*off,ty=dy-n.y*off,tz=dz-n.z*off,side=tx*ex+ty*ey+tz*ez,q2=tx*tx+ty*ty+tz*tz+sq(side);
                const F r2=r*r,t=q2/r2,wear=.72f*z.hold*when+blur*(.25f/r2),more=4.f*(wear+ROUND),iw=1.f/(WIDE+more),deep=t*iw*1.44269504f;
                const F u=when*z.life*(1.f+z.grow*(wide-1.f));
                const F alive=mask(sat(8.f*(1.f-u/born))*(1.f-wiped*sat(4.f*(1.f-young/u))),(q2<REACH2)&(absF(off)<.5f)&(deep<END));
                if(!any(alive>0.f))return;
                const F amount=alive*gain*seen*smooth(.5f,.4f,absF(off)),w=WIDE*iw;
                const F bend=C1*w*iw*iw,flat=C0*w+C1*more*iw*iw,body=flat+bend*t,f=power2(-deep);
                F h=body*f,dh=(bend-body*iw)*f;
                if(any((wear<CRISP)&(alive>0.f))){
                    const F fresh=smooth(CRISP,.2f*CRISP,wear),out=sat(1.125f-.125f*t),far=hi(t,1.f),fall=RIM/(far*sqrtF(far));const Mask in=t<1.f;
                    h=mix(h,sel(in,(DEEP+RIM)*t*mix(1.25f-.25f*t,t*(1.5f-.5f*t),plain)-DEEP,fall*out),fresh);
                    // Falling blocks have rounded the rim. Only the light sees it.
                    if constexpr(grad)dh=mix(dh,sel(in,(DEEP+RIM)*mix(1.25f-.5f*t,t*(3.f-1.5f*t),plain),fall*(-1.5f*out/far-.125f))*ease(sat(absF(t-1.f)/(.10f+8.f*wear))),fresh);
                }
                const F edge=1.f-q2*(1.f/REACH2),end=edge*edge;
                o.height=o.height+h*end*(r*m)*amount;
                if constexpr(grad){
                    const F dt=(dh*end-h*edge*r2*(2.f/REACH2))*amount*2.f/r;
                    const V down=V(tx,ty,tz)+(V(ex,ey,ez)-n*(ex*n.x+ey*n.y+ez*n.z))*side;
                    o.slope=o.slope+down*(sun&&s<SIZES?dt*sun->flat:dt);
                    if(sun){          // inside the bowl: does the rim stand before the sun
                        const Mask in=(t<1.f)&(alive>0.f)&(gain>0.f);
                        if(any(in)){
                            F rim=(flat+bend)*power2(-1.44269504f*iw);rim=mix(rim,F(RIM),smooth(CRISP,.2f*CRISP,wear));
                            const F bent=ex*sun->to.x+ey*sun->to.y+ez*sun->to.z,c=1.f+sq(bent);
                            const F a=(tx*sun->to.x+ty*sun->to.y+tz*sun->to.z+side*bent)/r,path=(sqrtF(hi(0.f,c*(1.f-t)+a*a))-a)/c;
                            const F needs=(rim-h)*amount/hi(.05f,path),soft=.012f+sqrtF(blur)/r*.5f;
                            o.shadow=hi(o.shadow,mask(amount*smooth(-1.f,1.f,(needs-sun->rise)/soft),in));
                        }
                    }
                    // A new crater lays out clean dust, most if it reaches rock, 8 m wide or more. Small impacts mix it away while they
                    // wear the rim, and the sun darkens what is left within a thousand million years.
                    const float d=m*SMALL;
                    if(d>.3f){
                        const F clean=(.6f*sat(wide*d*.5f)+.4f*sat((wide*d-8.f)*(1.f/40.f)))*sq(sat(1.f-7.f*wear)*sat(1.f-u*(1.f/8.4e-4f)));
                        const F x=sqrtF(t);o.fresh=hi(o.fresh,absF(amount)*clean*sq(sat((4.f-x)*(1.f/3.f)))*(.6f+.4f*smooth(.45f,0.f,absF(x-1.f))));
                    }
                }
                const F cover=smooth(2.4f,1.f,t)*sat(4.f*amount),mine=sq(cover)/u;const Mask wins=mine>score;
                score=sel(wins,mine,score);younger=sel(wins,u,younger);wipes=sel(wins,cover,wipes);
            };
            const uint32_t one=uint32_t(_mm512_cvtsi512_si32(key));
            if(_mm512_cmpeq_epi32_mask(key,ivec(int(one)))==0xffff){
                Corners& q=kept[s];
                if(!q.known||q.key!=one){
                    q.site.roll(addi(key,step),z,s);q.known=true;q.key=one;
                    q.far2=lo(REACH2,sq(q.site.r)*(WIDE+4.f*(.72f*z.hold*q.site.when+ROUND))*(END/1.44269504f));
                }
                // Which of them can reach a ray of this packet.
                const F dx=F(first(x))-cx-q.site.x,dy=F(first(y))-cy-q.site.y,dz=F(first(h))-cz-q.site.z;
                const F off=dx*n0.x+dy*n0.y+dz*n0.z,q2=dx*dx+dy*dy+dz*dz-off*off,slack(spread*inv+tilt),far=sqrtF(q.far2+4.f*(END/1.44269504f)*.25f*F(_mm512_reduce_max_ps(blur.v)))+slack;
                unsigned todo=unsigned((q2<sq(lo(far,.74f+slack)))&(absF(off)<.5f+slack)&(absF(q.site.gain)>0.f))&255u;
                alignas(64) float a[Site::WORDS][16];
                if(todo){const F* v=&q.site.x;for(int e=0;e<Site::WORDS;e++)_mm512_store_ps(a[e],v[e].v);}
                for(;todo;todo&=todo-1){
                    const int c=__builtin_ctz(todo);
                    add(x-float(c&1)-a[0][c],y-float(c>>1&1)-a[1][c],h-float(c>>2)-a[2][c],a[3][c],a[4][c],a[5][c],a[6][c],a[7][c],a[8][c],a[9][c],a[10][c]);
                }
            }else for(int c=0;c<8;c++){
                const int a=c&1,b=c>>1&1,e=c>>2;
                Site g;g.roll(addi(key,ivec(int(uint32_t(a)*A+uint32_t(b)*B+uint32_t(e)*D))),z,s);
                add(x-float(a)-g.x,y-float(b)-g.y,h-float(e)-g.z,g.wide,g.r,g.when,g.gain,g.ex,g.ey,g.ez,g.plain);
            }
            young=younger;wiped=wipes;
        }
        return o;
    }
    // Height over the ground under the eye.
    template<bool grad> F height(V p,V axis,F footprint,V& slope,F& fresh)const{
        F rise,ratio,hu(0.f),hv(0.f),ru(0.f),rv(0.f);V ex(0.f),ez(0.f);
        map.reach<grad>(p,rise,ratio,ex,ez,hu,hv,ru,rv);
        const Pits o=craters<grad>(p,axis,footprint,clock(ratio+map.startRatio));
        if constexpr(grad)slope=ex*hu+ez*hv+o.slope;
        fresh=o.fresh;
        return rise+o.height+base;
    }
    // How much of the ground at this point, metres from the middle, was thrown out by young craters at least `least` metres wide: 0 to 1.
    static double thrown(double x,double y,double z,double least){
        static thread_local auto land=std::make_unique<Land>();
        land->init(x,y,z,0.);
        const double r=1./std::sqrt(x*x+y*y+z*z),at[3]={x,y,z};
        const V axis(Vec{float(x*r),float(y*r),float(z*r)});V turn;
        const float now=first(land->share<false>(V(0.f),turn));
        F fresh(0.f);int sizes=0;
        if(now<1.f){
            while(sizes<::peri::craters::SIZES&&.84f*::peri::craters::CELL[sizes]>=least)sizes++;
            fresh=::peri::craters::field(at,V(0.f),axis,F(0.f),sizes).fresh*(1.f-now);
        }
        if(now>0.f){
            for(sizes=0;sizes<SIZES&&2.6667f*SMALL*SIZE[sizes].cell>=least;)sizes++;
            const F own=land->craters<true>(V(0.f),axis,F(0.f),clock(land->map.startRatio),0,sizes).fresh;
            fresh=fresh+hi(own,paleo::sample(atlas,axis).ridge)*now;
        }
        return first(fresh);
    }
    // Slopes finer than the footprint, mean square: 0.1 at 1 m on the Moon, most of it between 1 and 100 m.
    static F rough(F footprint){return .006f+.016f*smooth(.5f,300.f,footprint);}
    // Joins the new land to the older one after all its own steps.
    template<bool shading> void join(V p,V axis,F footprint,F& layer,V& g,V& bed,F& variance,F& steep,F& kept,F& fresh)const{
        V turn;const F w=share<shading>(p,turn);kept=1.f-w;fresh=F(0.f);
        if(!any(w>0.f))return;
        V slope(0.f);const F now=height<shading>(p,axis,footprint,slope,fresh),step=now-layer;fresh=fresh*w;
        if constexpr(shading){
            const V side=turn*step;
            g=g*kept+slope*w+side;bed=bed*kept+slope*w+side;
            variance=variance*sq(kept);steep=steep*sq(kept)+rough(footprint)*w;
        }
        layer=sel(w<1.f,layer+step*w,now);
    }
};
} // namespace cinder
