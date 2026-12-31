#pragma once
#include "parts.hpp"
// Pack ice, icebergs, ice shelves and ice caps by one rule: the sea's temperature today decides how much of the water is ice,
// the yearly mean decides where a shelf and a cap stand. Included from terrain.hpp within peri::geo. PERI_ICE_SEA=1; off: nothing here is asked.
// The ice is a height field over the sea, on an equal-area map round the pole, so it has no seam and is the same from every eye and at every distance.
namespace banquise {
#ifdef ICEPROF
inline unsigned long long profT[10],profN[10],profL;
inline unsigned long long profC[12];
#define ICEC(k) ++profC[k];
#define ICET(k) {const auto now=__builtin_ia32_rdtsc();profT[k]+=now-profL;++profN[k];profL=now;}
#else
#define ICET(k)
#define ICEC(k)
#endif
using D=shadeworld::D;
using M=decltype(F(0)<F(1));                     // a comparison: eight or sixteen at once
inline M no(M a){return sel(a,F(0),F(1))>F(.5f);}
inline thread_local bool standing=false;         // this thread's picture draws the sea ice here
inline bool on(){static const bool k=[]{const char* q="1";return q&&*q=='1';}();return k;}
inline float knob(const char* n,float v){const char* q=std::getenv(n);return q?float(std::atof(q)):v;}
constexpr double Datum=7790.;                    // free sea level over the body's radius
constexpr float Pack=5.5f;                       // nothing of the pack stands higher
struct Map {                                     // round one pole; the eye's foot is the origin of all short distances
    double R,l,alt;D n,e1,e2,pole;double x0,y0,z0,k0,X0,Y0;float shelf=0,edge=0;bool valid=false;Vec n_,a_,b_,c_;
    // Sea temperature at a latitude: the yearly mean, and by Codex's biome-suitability.hpp its warmest and coldest eighth of the year.
    static float mean(double sine,int row){const double k=season::detail::indexOf(std::max(-1.,std::min(1.,sine)))+38.;const int i=std::min(75,int(k));const auto& a=::peri::biome::detail::orbit[row];return lane(season::detail::annual(F(float(sine))))+float(a[i]+(a[i+1]-a[i])*(k-i));}
    static float lane(F x){float v;std::memcpy(&v,&x,sizeof v);return v;}
    // distance from the pole, in metres on the map, up to which the sea is colder than `t`; 0 = nowhere
    static float where(double R,double side,float t,int row){if(mean(side,row)>t)return 0;double a=0,b=1.5;for(int i=0;i<40;++i){const double m=.5*(a+b);(mean(side*std::cos(m),row)<t?a:b)=m;}return float(R*std::sqrt(2*(1-std::cos(a))));}
    void init(D eye,double radius,D axis,double side){      // metres from the middle of the world
        R=radius;pole=axis*side;l=std::sqrt(eye.scalar(eye));alt=l-R;n=eye*(1/l);
        const D h=std::abs(pole.x)<.8?D{1,0,0}:D{0,0,1};e1=pole.cross(h).unit();e2=pole.cross(e1);
        z0=n.scalar(pole);x0=n.scalar(e1);y0=n.scalar(e2);k0=std::sqrt(2/(1+std::max(-.9,z0)));X0=R*k0*x0;Y0=R*k0*y0;
        // A shelf where the sea stays frozen in the warmest time; no ice where it never freezes. Found once per pole.
        static const std::array<float,4> rim=[&]{const float t=knob("PERI_ICE_SHELF_C",-2.5f);return std::array<float,4>{where(R,-1,t,6),where(R,-1,1.5f,5),where(R,1,t,6),where(R,1,1.5f,5)};}();shelf=rim[side>0?2:0];edge=rim[side>0?3:1];valid=z0>-.8&&edge>0;
        n_=n.single();a_=e1.single();b_=e2.single();c_=pole.single();
        static std::atomic<int> told{0};if(std::getenv("PERI_ICE_TELL")&&told.fetch_add(1)<2)std::fprintf(stderr,"ICE pole side %.0f: warmest sea %.1f C, shelf to %.0f km, search to %.0f km, eye %.0f km from the pole\n",side,mean(side,6),shelf/1000,edge/1000,std::hypot(X0,Y0)/1000);
    }
    // The point t metres along the ray: height over the sea and metres on the map from the eye's foot.
    void at(V d,F t,F& high,F& x,F& y)const{
        const F mu=dot(d,V(n_)),L=float(l),grow=t*(2*L*mu+t);F r=sqrtF(L*L+grow);const F dl=grow/(r+L);high=float(alt)+dl;
        const F inv=1/(L+dl);const V dn=(d*t-V(n_)*dl)*inv;const F dz=dot(dn,V(c_)),dx=dot(dn,V(a_)),dy=dot(dn,V(b_)),z=float(z0)+dz;
        const F k=sqrtF(2/hi(.05f,1+z)),dk=-2*dz/(hi(.05f,1+z)*float(1+z0)*(k+float(k0)));x=float(R)*(k*dx+float(x0)*dk);y=float(R)*(k*dy+float(y0)*dk);
    }
};
// A square lattice of side S that keeps its cells however far the pole is: whole cells in integers, the rest in 32 bit.
struct Grid {int bx,by;float fx,fy,inv;Grid()=default;static Grid of(double x,double y,double S){Grid g;const double a=std::floor(x),b=std::floor(y);g.bx=int(int64_t(a));g.by=int(int64_t(b));g.fx=float(x-a);g.fy=float(y-b);g.inv=float(1/S);return g;}Grid(const Map& m,double S,double dx=0,double dy=0){const double x=(m.X0+dx)/S,y=(m.Y0+dy)/S,a=std::floor(x),b=std::floor(y);bx=int(int64_t(a));by=int(int64_t(b));fx=float(x-a);fy=float(y-b);inv=float(1/S);}};
inline F wave(const Grid& g,F x,F y,int salt){      // smooth noise, -1..1
    x=x*g.inv+g.fx;y=y*g.inv+g.fy;const F ix=floorF(x),iy=floorF(y),u=ease(x-ix),v=ease(y-iy);const I r=addi(addi(muli(addi(toI(ix),ivec(g.bx)),pitchX),muli(addi(toI(iy),ivec(g.by)),pitchY)),ivec(salt*0x3c6ef35f));
    const F a=corner(r),b=corner(addi(r,ivec(pitchX))),c=corner(addi(r,ivec(pitchY))),d=corner(addi(r,ivec(int(unsigned(pitchX)+unsigned(pitchY)))));return mix(mix(a,b,u),mix(c,d,u),v);
}
// A lattice under a stretched and turned pattern: u=a*x+b*y, v=c*x+d*y, counted from the pole like all others. Stretching x and y at the call would hang the pattern on the eye.
struct Long {Grid g;float a,b,c,d;Long(const Map& m,double S,double a_,double b_,double c_,double d_):g(Grid::of((a_*m.X0+b_*m.Y0)/S,(c_*m.X0+d_*m.Y0)/S,S)),a(float(a_)),b(float(b_)),c(float(c_)),d(float(d_)){}
    static Long wind(const Map& m,double S,double along,double across,double turn=.45){return {m,S,along,along*turn,-across*turn,across};}};
inline F wave(const Long& l,F x,F y,int salt,F u=0,F v=0){return wave(l.g,l.a*x+l.b*y+u,l.c*x+l.d*y+v,salt);}
struct Cell {F edge,id,other,push,mx,my;};          // metres to the border, numbers of this floe and its neighbour, how hard they press (+) or part (-); from the middle
inline Cell cells(const Grid& g,F x,F y,int salt){
    x=x*g.inv+g.fx;y=y*g.inv+g.fy;const F ix=floorF(x),iy=floorF(y);x=x-ix;y=y-iy;const I root=addi(addi(muli(addi(toI(ix),ivec(g.bx)),pitchX),muli(addi(toI(iy),ivec(g.by)),pitchY)),ivec(salt*0x2545f491));
    F d1=9,d2=9,ax=0,ay=0,bx=0,by=0,na=0,ma=0,nb=0,mb=0;
    for(int j=-1;j<=1;++j)for(int i=-1;i<=1;++i){const I s=addi(root,ivec(int(unsigned(i)*unsigned(pitchX)+unsigned(j)*unsigned(pitchY))));const F px=i+.5f+.43f*corner(s)-x,py=j+.5f+.43f*corner(addi(s,ivec(0x71a65439)))-y,q=sq(px)+sq(py),I_=float(i),J_=float(j);
        const M first=q<d1,next=q<d2;
        d2=sel(first,d1,sel(next,q,d2));bx=sel(first,ax,sel(next,px,bx));by=sel(first,ay,sel(next,py,by));nb=sel(first,na,sel(next,I_,nb));mb=sel(first,ma,sel(next,J_,mb));
        d1=sel(first,q,d1);ax=sel(first,px,ax);ay=sel(first,py,ay);na=sel(first,I_,na);ma=sel(first,J_,ma);}
    const I sa=addi(root,addi(muli(toI(na),pitchX),muli(toI(ma),pitchY))),sb=addi(root,addi(muli(toI(nb),pitchX),muli(toI(mb),pitchY)));const I kd=ivec(0x1af73c17),ku=ivec(0x5778d3c5),kv=ivec(0x33c1a9b7);
    const F ia=rand(addi(sa,kd)),ib=rand(addi(sb,kd)),ua=corner(addi(sa,ku)),ub=corner(addi(sb,ku)),va=corner(addi(sa,kv)),vb=corner(addi(sb,kv));
    const F ex=bx-ax,ey=by-ay,inv=1/sqrtF(hi(.0001f,sq(ex)+sq(ey)));return {.5f*(d2-d1)*inv/g.inv,ia,ib,((ua-ub)*ex+(va-vb)*ey)*inv,-ax/g.inv,-ay/g.inv};
}
struct Ice {F high=0,cover=0,snow=1,blue=0,thin=0,wall=0,edge=-99,age=0,hard=0,safe=0,plain=0,base=0,share=0;};      // plain: metres round here in which the ice is one unbroken floe, `base` high, with nothing but snow and loose rubble on it; share: how icy it is there. safe: metres round here in which surely nothing of the pack rises over 1.25 m. hard: height of what can stand over 1.25 m, without snow and small floes
      // edge: metres inside the nearest floe's border, - outside; age: 0 this winter's, 1 years old
//      // metres over the sea; share of the pixel; how white; bare blue ice; new dark ice; broken sides
#include "banquise-mean.hpp"
struct Field {
    Map m;Grid far,wide,mid,near_,plate,floes,floe,small,cake,brash,block,berg,bergEdge,drift,ripple,cross,grain,crest,speck;Long split,layers,ripples,ridges,grains,wideWind,nearWind,bands,lee,tongue,lee2,tongue2,sides,pack0,pack1,pack2,pack3,pack4;
    Field(const Map& q):m(q),far(q,310000),wide(q,61000),mid(q,9300),near_(q,1270),plate(q,2600),floes(q,740),floe(q,205),small(q,56),cake(q,15.5),brash(q,4.3),block(q,1.9),berg(q,7200),bergEdge(q,170),drift(q,37),ripple(q,6.1),cross(q,1.7),grain(q,.31),crest(q,.093),speck(q,.026),split(q,170,.22,0,.4,1),layers(q,1.7,.02,0,0,.02),ripples(Long::wind(q,6.1,.9,.30)),ridges(Long::wind(q,1.7,.10,1)),grains(Long::wind(q,.31,.16,1)),wideWind(Long::wind(q,9300,1,.25,.6)),nearWind(Long::wind(q,1270,1,.25,.6)),bands(q,1.7,.12,0,0,.12),lee(Long::wind(q,.95,.15,1)),tongue(Long::wind(q,1.25,.42,1)),lee2(Long::wind(q,.36,.16,1)),tongue2(Long::wind(q,.30,.40,1)),sides(q,.065,.9,.4,-.4,.9),pack0(Long::wind(q,9300,1,.25)),pack1(Long::wind(q,1270,1,.22)),pack2(Long::wind(q,170,1,.36)),pack3(Long::wind(q,37,.8,.38)),pack4(Long::wind(q,6.1,.9,.42)){}
    // Metres inside the shelf's front: + on the shelf, - on the sea. The front has bays and tongues of every size down to blocks.
    F front(F x,F y,F px)const{
        const double r0=std::hypot(m.X0,m.Y0);const F X=float(m.X0)+x,Y=float(m.Y0)+y,out=(2*(float(m.X0)*x+float(m.Y0)*y)+sq(x)+sq(y))/hi(1.f,float(r0)+sqrtF(sq(X)+sq(Y)));F n=float(.28*m.shelf)*wave(far,x,y,1)+float(std::min(26000.,.12*m.shelf))*wave(wide,x,y,2)+3600.f*wave(mid,x,y,3);
        if(!(m.shelf>0))return F(-1.e9f);
        const F rough=float(double(m.shelf)-r0)-out+n;const M close=absF(rough)<4000.f;if(!any(close&(px<700.f)))return rough;F more=430.f*wave(near_,x,y,4)*smooth(700.f,200.f,px);
        if(any(close&(px<90.f)))more=more+46.f*wave(bergEdge,x,y,5)*smooth(90.f,25.f,px);if(any(close&(px<20.f)))more=more+7.5f*wave(drift,x,y,6)*smooth(20.f,6.f,px);
        return rough+more*smooth(4000.f,2000.f,absF(rough));
    }
    F iced(F x,F y,F sea)const{      // share of ice by the sea's warmth, and closing towards the shelf in tongues
        if(!(m.shelf>0))return sea;const F in=front(x,y,F(1000.f)),reach=hi(9000.f,62000.f+45000.f*wave(wide,x,y,28)+22000.f*wave(mid,x,y,29));return mix(sea,F(1),.985f*smooth(0.f,1.f,1+in/reach)*smooth(.02f,.25f,sea));}
    static F cap(F inside){return 27.f+.021f*lo(inside,1500.f)+1.55f*sqrtF(hi(0.f,inside));}      // the shelf's edge, then the slow rise of the cap
    F shelfHeight(F inside,F x,F y,F px)const{
        F h=cap(inside)+(22.f*wave(mid,x,y,13)+5.f*wave(near_,x,y,11))*smooth(300.f,9000.f,inside);if(any(px<30.f))h=h+.9f*wave(bergEdge,x,y,12);
        // Crevasses: in bundles near the front and where the ice bends, long across the slope, bridged here and there by snow.
        if(any(px<60.f)){const F zone=hi(smooth(5000.f,900.f,inside),smooth(.38f,.62f,wave(mid,x,y,14)))*smooth(-.15f,.25f,wave(near_,x,y,15));if(any(zone>0.f)){const F bend=80.f*wave(near_,x,y,16),v=absF(wave(split,x,y,17,.22f*bend,bend)),w=.02f+.035f*zone;h=h-14.f*zone*sat(1.25f*(1-v/w))*smooth(-.5f,-.1f,wave(drift,x,y,18))*smooth(60.f,12.f,px);}}
        return hi(h,8.f);
    }
    // High things only: shelf and icebergs. Returns their height over the sea, 0 where there are none.
    F tall(F x,F y,F c,F px,F& wall,F& kind,F* away=nullptr)const{      // away: metres in which surely nothing high begins
        ICEC(7) const F in=front(x,y,px);const M shelf=in>0.f;F h=mask(shelfHeight(in,x,y,px),shelf);wall=mask(smooth(3.f,0.f,in),shelf);kind=mask(F(1),shelf);if(away)*away=hi(0.f,-.25f*in);
        const F room=smooth(-250.f,-900.f,in);if(any((room>0.f)&(c>.02f))&&any(px<900.f)){
            const Cell q=cells(berg,x,y,21);const F chance=.13f*smooth(.02f,.3f,c)+.34f*smooth(-160000.f,-8000.f,in)*smooth(.02f,.2f,c);const M born=(q.id<chance)&(room>0.f);if(away)*away=lo(*away,q.edge);
            if(any(born)){const F size=frac(q.id*7919.f),shape=frac(q.id*104729.f),flat=smooth(.40f,.44f,shape),R=mix(48.f+150.f*size,70.f+1500.f*cube(size),flat),turn=wave(bergEdge,x,y,22),r=sqrtF(sq(q.mx)+sq(q.my));
                const F ca=2*shape-1,sa=sqrtF(1-ca*ca),u=q.mx*ca+q.my*sa,v=q.my*ca-q.mx*sa,box=hi(absF(u)*(.75f+.5f*shape),absF(v)*1.15f),d=lo(lo(R,.93f*float(1/berg.inv)*.36f)-mix(r,box,.55f),.8f*q.edge-(12.f+.13f*R))-(6.f+.13f*R)*turn;if(away)*away=sel(born,lo(*away,hi(0.f,F(0)-d/(1.5f+.0017f*R))),*away);
                const F top=16.f+34.f*smooth(0.f,.7f,size),su=u/hi(1.f,R),sv=v/hi(1.f,R);
                // Table bergs broken off the shelf, or worn ones: two or three horns with saddles between, steep on the lee, old waterlines round the foot.
                const auto horn=[&](float cx,float cy,float size_,float turn_){const F j=frac(q.id*(3571.f+turn_*977.f)),k=frac(q.id*(6151.f+turn_*577.f)),a=su-cx,b=sv-cy;      // four faces of unequal steepness
                    return lo(lo(size_-a*(1.2f+2.6f*j),size_+(.31f*a-.95f*b)*(1.4f+2.2f*k)),lo(size_+(.83f*a+.56f*b)*(1.1f+1.7f*(1-j)),size_+(-.42f*a+.91f*b)*(1.3f+2.4f*(1-k))));};
                const F horns=hi(hi(horn(.24f,-.08f,1.45f,1.f),horn(-.36f,.18f,.95f,2.f)),horn(-.05f,-.42f,.70f,3.f)),cut=.10f*turn+.05f*wave(drift,x,y,23);
                const F raw=horns+cut+.075f*(1-2*absF(wave(bergEdge,x,y,26)))+.022f*wave(drift,x,y,27),z5=raw*2.3f+.9f*turn+.7f*sv+frac(q.id*4517.f),bench=raw+.30f*sat(.55f+.9f*wave(bergEdge,x,y,57))*(smooth(.22f,.78f,z5-floorF(z5))-(z5-floorF(z5)));const F peak=lo(top*(.16f+hi(.10f,bench)),top*(.26f+.10f*turn)+2.1f*d)+.5f*wave(layers,x,y,25,F(0),.11f*d),H=mix(peak,top+.012f*u+.5f*wave(drift,x,y,24),flat)*room;
                const M here=born&(d>0.f)&(H>h);h=sel(here,H,h);wall=sel(here,smooth(3.f,0.f,d),wall);kind=sel(here,2-flat,kind);}}
        return h;
    }
    // The pack: plates, floes, cakes and brash of six sizes, each lying in what the larger ones leave free. For each size: is there one, and its shape.
    // Where a pixel takes in a whole floe of a size, the share it covers on average stands in its place (Mean, counted from the near form by icemean.cpp).
    static F chance(int k,F c){return k==0?smooth(.55f,.98f,c):sat((.32f*c+.68f*sq(sq(c)))*F(k==1?.85f:k==2?1.f:k==3?1.05f:k==4?1.35f:1.75f)+F(k==4?.16f:k==5?.42f:0.f)*smooth(.06f,.22f,c));}
    static F mean(int k,F c){const F x=8.f*sat(c),i=lo(7.f,floorF(x));F v=0;for(int j=0;j<8;++j){const M here=(i>float(j)-.5f)&(i<float(j)+.5f);v=sel(here,mix(F(Mean[k][j]),F(Mean[k][j+1]),x-i),v);}return v;}
    static constexpr float S[6]={2600,740,205,56,15.5f,4.3f};
    struct Warp {F a,b,c,d,e,f,g=0,h=0;};      // g, h: bites of metres and hands out of every border
    Warp warp(F x,F y,F px)const{Warp w{wave(near_,x,y,34),wave(near_,x,y,35),wave(bergEdge,x,y,36),wave(bergEdge,x,y,37),wave(drift,x,y,38),wave(drift,x,y,39)};if(any(px<1.5f)){w.g=wave(ripple,x,y,40)*smooth(1.5f,.6f,px);if(any(px<.4f))w.h=wave(cross,x,y,56)*smooth(.4f,.15f,px);}return w;}
    struct Sheet {F cover,high,ridge,thin,edge,age,safe,near;};enum Ask{All,Upper,Cover,Heights};
    Sheet level(int k,F x,F y,F c,F px,const Warp& w,Ask ask)const{
        const Grid* size[6]={&plate,&floes,&floe,&small,&cake,&brash};const float s=S[k];const F open=sq(1-c);
        const F sx=k<2?w.a*(.09f*s)+w.c*(.02f*s)+w.e*6.f+w.g*1.4f:k<4?w.c*(.10f*s)+w.e*(.02f*s):w.e*(.10f*s),sy=k<2?w.b*(.09f*s)+w.d*(.02f*s)+w.f*6.f-w.g*1.1f:k<4?w.d*(.10f*s)+w.f*(.02f*s):w.f*(.10f*s);
        const Cell a=cells(*size[k],x+sx,y+sy,41+k);const F odd=frac(a.id*4099.f),r=sqrtF(sq(a.mx)+sq(a.my));
        const F gap=s*(.0010f+(.02f+.13f*odd)*open)*sat(.55f-.9f*a.push)+.15f+.0004f*s+(k<4?lo(5.f,.035f*s)*sq(hi(0.f,w.e+.35f*w.c)):F(0))+lo(1.3f,.045f*s)*smooth(.02f,.16f,w.g+.35f*w.h)*(.6f+.4f*w.g)+lo(.5f,.032f*s)*smooth(.05f,.22f,w.h),r2=hi(1.e-6f,sq(r)),turn=2*frac(a.id*613.f)-1,lobe=((sq(a.mx)-sq(a.my))*turn+2*a.mx*a.my*sqrtF(1-sq(turn)))/r2,tri=a.mx*(sq(a.mx)-3*sq(a.my))/(r2*hi(1.e-3f,r)),worn=(k<3?.60f-.18f*odd:.64f-.36f*odd)*s-r*(1+.20f*lobe+.13f*tri*turn),root_=sqrtF(1-sq(turn)),side1=a.mx*turn+a.my*root_,side2=.866f*(a.my*turn-a.mx*root_),chop=lo(s*(.34f+.17f*frac(a.id*1511.f))-side1,lo(s*(.34f+.17f*frac(a.id*2741.f))+.5f*side1-side2,s*(.34f+.17f*frac(a.id*3307.f))+.5f*side1+side2))+.07f*s*(k<4?w.e+.5f*w.c:w.g);      // rubbed round in the open, sharp in the closed pack
        const M there=a.id<chance(k,c);F border=lo(a.edge-gap,lo(worn,chop)+c*c*.17f*s),press2=0,edge2=1.e6f;if(k<2&&any((px<14.f)&(c>.45f))){const Cell z=cells(floe,x+w.c*34.f+w.e*8.f+w.g*1.4f,y+w.d*34.f+w.f*8.f-w.g*1.1f,71);const M on_=(px<14.f)&(c>.45f);const F fade=smooth(.45f,.7f,c)*smooth(14.f,6.f,px),apart_=smooth(.38f,1.f,F(0)-z.push);edge2=sel(on_,z.edge,edge2);press2=mask(smooth(-.02f,.60f,z.push)*fade,on_);border=sel(on_&(z.push<-.38f),lo(border,z.edge-(.12f+2.4f*sq(apart_)+.5f*lo(.8f,.032f*s)*smooth(.02f,.16f,w.g+.35f*w.h))*fade),border);}
        const F share=sat(.5f+border/hi(.02f,px));Sheet q{mask(share,there),0,0,0,sel(there,border,F(-99)),smooth(.62f,.86f,frac(a.id*7577.f)),F(1.e6f),lo(border,edge2)-(k<3?0.f:5.f)};if(ask==Cover)return q;
        const F h=k<2?.34f+.46f*odd:k<4?.12f+.62f*sq(odd):.05f+.34f*sq(odd);F rise=sat(.35f+border*(k<4?hi(F(1.1f),4.f+4.5f*w.g-2.2f*w.h):F(4.f)));if(k<4&&any(px<.12f)){const F z=rise*3.6f+a.id,e=z-floorF(z);rise=rise+.13f*smooth(-.1f,.35f,w.h-.5f*w.g)*(smooth(.25f,.75f,e)-e)*smooth(.35f,.45f,rise)*smooth(1.f,.93f,rise)*smooth(.12f,.04f,px);}q.high=h*rise;
        if(k<3&&any(px<14.f)){const float w0=k==0?6.f:k==1?4.f:2.4f;const F press=smooth(-.05f,.62f,a.push)*smooth(.38f,.72f,c),wd=w0*(1+press);q.safe=sel(px<14.f,hi(0.f,.5f*(a.edge-mask(gap+sel(c<.53f,F(0),F(3.6f*w0)),there))),q.safe);
            q.ridge=mask(press*smooth(0.f,1.f,1-hi(0.f,a.edge-gap)/(1.7f*wd))*(.12f+1.05f*smooth(-.45f,.55f,.8f*w.d+.6f*w.f))*(k==0?2.9f:k==1?2.1f:1.3f),there)*smooth(14.f,5.f,px);}
        if(k<2&&any(press2>0.f)){const float w0=2.5f;const F wd=w0*(1+press2);q.safe=sel(px<14.f,hi(0.f,lo(q.safe,.5f*(edge2-9.4f))),q.safe);q.ridge=hi(q.ridge,mask(press2*smooth(0.f,1.f,1-edge2/(1.6f*wd))*2.3f*smooth(-.40f,.50f,.8f*w.c+.6f*w.e),there));q.high=q.high+mask(.34f*press2*sq(sat(1-edge2*(1/9.3f))),there);}      // with the snow blown against them
        if((k==3||k==4)&&any(px<1.f))q.high=q.high+.30f*smooth(.45f,1.1f,a.push)*smooth(4.8f,0.f,border)*smooth(.3f,.6f,c)*smooth(1.f,.4f,px);      // pushed up on the neighbour
        if(k==0)q.thin=mask(1-share,there)*smooth(.75f,.95f,c)*smooth(.35f,.65f,odd);
        return q;
    }
    // Wind-cut snow: hard flat floor, and on it in patches short tongues, steep where the wind strikes, running out behind, broken into slabs; loose drifts; grain.
    static F saw(F q,F w){const F t=q-floorF(q);return smooth(0.f,1.f,t/w)*sq(1-t);}      // steep front of width w, then a tail
    static F along(const Long& l,F x,F y){return (l.a*x+l.b*y)*l.g.inv+l.g.fx;}
    F snowed(F x,F y,F px)const{ICEC(5) const F lay=wave(drift,x,y,51);F snow=.17f*lay;if(!any(px<2.5f))return snow;
        const F roll=wave(ripples,x,y,52),patch=smooth(-.25f,.45f,roll+.55f*lay);snow=snow+.075f*roll*smooth(2.5f,1.f,px);if(!any(px<.8f))return snow;
        // long low ridges along the wind, many and crossing: a sharp crest, cut steep on one side, running out on the other, each fading at its ends
        const auto blade=[&](F s,F a,F b){return sel(s>0.f,sat(1-s/a),sq(sat(1+s/b)));};const F n=wave(tongue,x,y,53),s1=wave(lee,x,y,58,F(0),.30f*n),s0=wave(ridges,x,y,59,F(0),-.25f*n);
        snow=snow+.12f*smooth(-.04f,.14f,roll+.55f*lay+.30f*n+.30f*wave(cross,x,y,86))*smooth(.8f,.25f,px);      // drifts with an edge, lying on the glazed floor
        snow=snow+(.075f*(.15f+.85f*patch)*smooth(.02f,.55f,n+.4f*roll)*blade(s1-.1f,hi(.13f,px*2.2f),F(.75f))+.055f*smooth(.25f,.85f,patch-.8f*n)*blade(s0,hi(.11f,px*1.6f),F(.6f)))*smooth(.8f,.25f,px);if(!any(px<.16f))return snow;
        const F m=wave(tongue2,x,y,54),s2=wave(lee2,x,y,56,F(0),.10f*m+.12f*n);snow=snow+.024f*(.2f+.8f*patch)*smooth(.0f,.6f,m-.4f*n)*blade(s2,hi(.17f,px*5.f),F(.8f))*smooth(.16f,.05f,px);if(!any(px<.035f))return snow;
        return snow+.0032f*wave(crest,x,y,55)*smooth(.035f,.012f,px)+.0016f*wave(speck,x,y,57)*smooth(.011f,.004f,px);
    }
    // Rubble: fields of broken blocks, frozen in. calm: metres in which surely none begins.
    F heaped(F x,F y,F c,F px,F& calm)const{
        calm=1.e6f;if(!any((px<3.f)&(c>.38f)))return F(0);const F heap=wave(bergEdge,x,y,46)+.35f*wave(drift,x,y,47),field=smooth(.10f,.52f,heap)*smooth(.4f,.8f,c)*smooth(3.f,1.f,px);calm=sel((px<3.f)&(c>.38f),hi(0.f,(.10f-heap)*12.f),calm);
        return any(field>0.f)?field*.75f*smooth(-.1f,.5f,wave(ripple,x,y,48)):F(0);}
    F broken(F ridge,F x,F y,F& rough)const{
        const F smooth_=ridge,firm=smooth(0.f,.06f,ridge);const Cell a=cells(block,x,y,45);const F tilt=(a.mx*(a.id-.5f)+a.my*(a.other-.5f))*.55f;ridge=hi(0.f,ridge*(.38f+.85f*a.id)+tilt*smooth(.1f,.8f,ridge))*smooth(0.f,.22f,a.edge+.05f);ridge=mix(smooth_,ridge,firm);rough=smooth(.15f,.8f,ridge);return ridge;}
    F top(F x,F y,F px,F base,F c,F& calm)const{F rough,ridge=heaped(x,y,c,px,calm);if(any(ridge>0.f))ridge=broken(ridge,x,y,rough);return hi(.03f,base+hi(ridge,0.f)+snowed(x,y,px));}      // a known floe with all that lies on it
    // Everything at one spot. c: share of ice on the sea here (0..1), px: metres a pixel covers.
    IN_ROCKS Ice at(F x,F y,F c0,F px,bool looks,Ask ask=All,const F* away=nullptr)const
#ifdef PART_ROCKS
    {ICEC(int(ask)) const bool upper=ask==Upper;      // looks: with bergs and shelf
        Ice q;const F c=sat(c0*(1+.32f*wave(wide,x,y,31)+.24f*wave(mid,x,y,32))+.10f*(c0-c0*c0)*wave(near_,x,y,33));
        F body=0,high=0,ridge=0,rough=0,thin=0,edge=-99,age=0,body3=0,high3=0,safe=1.e6f,levels=1.e6f,plain=0,base=0;const Warp w=warp(x,y,px);
        for(int k=0;k<(upper?3:6);++k){const M free=body<1.f;if(!any(free))break;const F fine=smooth(.55f*S[k],.20f*S[k],px),A=mean(k,c);F m=A,h=.3f;
            if(any(fine>0.f)){ICEC(4) const Sheet a=level(k,x,y,c,px,w,ask);m=mix(A,a.cover,fine);h=a.high;const M ask_=free&(fine>0.f);safe=sel(ask_,lo(safe,a.safe),safe);levels=safe;const M whole=ask_&(body<1.e-6f)&(m>.999999f);plain=sel(whole,.4f*(a.near-.45f),plain);base=sel(whole,h,base);ridge=hi(ridge,a.ridge*(1-body));if(k==0)thin=a.thin*fine;edge=sel(free,hi(edge,a.edge),edge);age=age+(1-body)*m*a.age;}
            high=high+(1-body)*m*h;body=body+(1-body)*m;if(k<3){body3=body;high3=high;}}
        if(ask==Cover){q.cover=body;return q;}
        high=high/hi(.02f,body);
        {F calm;ridge=hi(ridge,heaped(x,y,c,px,calm)*sel(body>.3f,F(1),F(0)));safe=lo(safe,calm);}
        const F clear_=levels;
        if(any(ridge>0.f))ridge=broken(ridge,x,y,rough);
        q.hard=high3+hi(ridge,0.f)*smooth(.3f,.8f,body3);q.safe=hi(safe,sel(c<.36f,F(40),F(0)));q.plain=lo(plain,clear_);q.base=base;q.share=c;
        if(upper)return q;
        // Snow: drifts across the wind, hard ridges cut by it, ripples.
        const F snow=snowed(x,y,px);
        q.high=hi(.03f*body,body*high+hi(ridge,0.f)*smooth(.3f,.8f,body)+snow*smooth(.75f,1.f,body));q.cover=body;q.thin=thin;q.edge=edge;q.age=looks&&ask==All?sat(age+.25f*wave(bergEdge,x,y,65)*age):age;q.wall=rough;
        const bool tint=looks&&ask==All;F bare=0;if(tint){bare=wave(bergEdge,x,y,61)+.6f*wave(drift,x,y,62);q.blue=.95f*smooth(.38f,.80f,bare);}q.snow=1;
        if(looks&&!(away&&all(*away>0.f))){F w,k;const F h=tall(x,y,c0,px,w,k);const M up=h>0.f;q.high=sel(up,h+.5f*snow,q.high);q.cover=sel(up,F(1),q.cover);q.wall=sel(up,w,q.wall);q.thin=sel(up,F(0),q.thin);q.edge=sel(up,F(99),q.edge);q.age=sel(up,F(0),q.age);
            if(tint){const F scoured=smooth(.1f,1.3f,wave(near_,x,y,63)+.5f*bare+.5f*wave(mid,x,y,64));q.blue=sel(up,scoured*.42f,q.blue);}}
        return q;
    }
#else
    ;
#endif
};
struct Floe {F x=0,y=0,reach=0,base=0,share=0;      // the unbroken floe a ray is over
    void learn(M who,F X,F Y,const Ice& q){const M take=who&(q.plain>reach*.5f);x=sel(take,X,x);y=sel(take,Y,y);reach=sel(take,q.plain,reach);base=sel(take,q.base,base);share=sel(take,q.share,share);}
    M over(F X,F Y)const{return sq(X-x)+sq(Y-y)<reach*reach*.98f;}
    F left(F X,F Y)const{return reach-sqrtF(sq(X-x)+sq(Y-y));}};
struct Start {float c=0,cx=0,cy=0,away=0,safe=0,plain=0,base=0,icy=0;
    F share(F X,F Y)const{return sat(F(c)+X*cx+Y*cy);}      // share of ice within 20 km of the eye
    void init(const Field& f){const Map& m=f.m;const auto ice=[&](const D& u){return Map::lane(season::waterField(V(u.single()),F(0),ephemeris::seasonStands).seaIce);};c=Map::lane(f.iced(F(0),F(0),F(ice(m.n))));
        const D e=(std::abs(m.n.scalar(m.pole))<.9?m.n.cross(m.pole):m.n.cross(m.e1)).unit(),g=m.n.cross(e);float q[2][3];const D way[2]={e,g};
        for(int i=0;i<2;++i){F H,X,Y;m.at(V(way[i].single()),F(5000.f),H,X,Y);q[i][0]=Map::lane(X);q[i][1]=Map::lane(Y);q[i][2]=Map::lane(f.iced(X,Y,F(ice((m.n*m.l+way[i]*5000.).unit()))))-c;}
        const float det=q[0][0]*q[1][1]-q[1][0]*q[0][1];if(std::fabs(det)>1.f){cx=(q[0][2]*q[1][1]-q[1][2]*q[0][1])/det;cy=(q[0][0]*q[1][2]-q[1][0]*q[0][2])/det;}
        if(m.alt<400.){F w,k,a;(void)f.tall(F(0),F(0),F(c),F(.002f),w,k,&a);away=Map::lane(a);const Ice i=f.at(F(0),F(0),F(c),F(.002f),false,Field::Heights);safe=Map::lane(i.safe);plain=Map::lane(i.plain);base=Map::lane(i.base);icy=Map::lane(i.share);}}
};
struct View {bool active=false;std::vector<Field> maps;std::vector<Start> starts;
    IN_ROCKS explicit View(const Camera& c)
#ifdef PART_ROCKS
    {standing=false;if(!on()||c.nearBody!=0)return;for(double side:{1.,-1.}){Map m;m.init(D{c.nearEye[0],c.nearEye[1],c.nearEye[2]}*1.e6,double(world[0].radius)*1.e6+Datum,D{ephemeris::polar.x,ephemeris::polar.y,ephemeris::polar.z},side);if(m.valid&&m.alt>.05)maps.emplace_back(m);}for(const Field& f:maps){starts.emplace_back();starts.back().init(f);}active=!maps.empty();standing=active;tell(c);}
#else
    ;
#endif
    // PERI_ICE_TELL=1: the share of ice at every 100 km from each pole, on this date.
    void tell(const Camera& c)const{
        if(const char* q=std::getenv("PERI_ICE_TELL");q&&*q=='3'){static std::atomic<double> eye{0};for(const Field& f:maps)if(f.m.z0>0&&eye.exchange(f.m.X0)!=f.m.X0){const Ice i=f.at(F(0),F(0),f.iced(F(0),F(0),season::waterField(V(f.m.n_),F(0),ephemeris::seasonStands).seaIce),F(.05f),true);std::fprintf(stderr,"ICEEDGE %.3f %.3f %.3f %.2f\n",f.m.n.x*1.e7,f.m.n.y*1.e7,f.m.n.z*1.e7,Map::lane(i.edge));}return;}
        if(const char* q=std::getenv("PERI_ICE_TELL");q&&*q=='2'){static std::atomic<double> eye{0};for(const Field& f:maps)if(f.m.z0>0&&eye.exchange(f.m.X0)!=f.m.X0){F w,k;const F c0=f.iced(F(0),F(0),season::waterField(V(f.m.n_),F(0),ephemeris::seasonStands).seaIce);const float h=std::max(Map::lane(f.tall(F(0),F(0),c0,F(.05f),w,k)),Map::lane(f.at(F(0),F(0),c0,F(.02f),true,Field::Heights).high));std::fprintf(stderr,"ICEHIGH %.3f %.3f %.3f %.2f front %.0f\n",f.m.n.x*1.e7,f.m.n.y*1.e7,f.m.n.z*1.e7,h,Map::lane(f.front(F(0),F(0),F(1))));}return;}
        if(!std::getenv("PERI_ICE_TELL"))return;static std::atomic<double> last{-1};if(last.exchange(ephemeris::seasonStands)==ephemeris::seasonStands)return;
        for(const Field& f:maps){std::string t;for(int k=0;k<56;++k){const double q=2*std::asin(k*1.e5/2/f.m.R);const D u=f.m.pole*std::cos(q)+f.m.e1*std::sin(q);char b[16];std::snprintf(b,16," %.2f",Map::lane(season::waterField(V(u.single()),F(0),ephemeris::seasonStands).seaIce));t+=b;}
            const D axis{ephemeris::polar.x,ephemeris::polar.y,ephemeris::polar.z};std::fprintf(stderr,"ICESHARE clock %.0f year %.0f side %.0f :%s\n",double(c.time),season::year,axis.scalar(f.m.pole),t.c_str());
            if(f.m.shelf>0)for(int a=0;a<48;++a){const double g=a*6.283185307179586/48;double at=0;for(double q=2.e6;q>0;q-=4000)if(Map::lane(f.front(F(float(q*std::cos(g)-f.m.X0)),F(float(q*std::sin(g)-f.m.Y0)),F(1000.f)))>0){at=q;break;}const D u=f.m.e1*std::cos(g)+f.m.e2*std::sin(g);std::fprintf(stderr,"ICEFRONT side %.0f %.6f %.6f %.6f %.0f\n",axis.scalar(f.m.pole),u.x,u.y,u.z,at);}}
    }
};
// For walking and flying: what the ice adds to the land at a point, by the same field that is drawn. x, y, z in metres from the middle of the world, land in metres over
// the water, solar as ephemeris::seasonStands. 0 where there is no ice, on other worlds and with the switch off. Gaps under .7 m count as ice.
inline double height(int body,double x,double y,double z,double land,double solar){
    if(body!=0||!on())return 0;const D at{x,y,z},axis{ephemeris::polar.x,ephemeris::polar.y,ephemeris::polar.z};Map m;m.init(at,double(world[0].radius)*1.e6+Datum,axis,at.scalar(axis)<0?-1.:1.);
    if(!m.valid||std::hypot(m.X0,m.Y0)>1.02*m.edge)return 0;const Field f(m);const F c=f.iced(F(0),F(0),season::waterField(V(m.n_),F(0),solar).seaIce);Ice q=f.at(F(0),F(0),c,F(.02f),true,Field::Heights);if(Map::lane(q.cover)<.5f)q=f.at(F(0),F(0),c,F(.7f),true,Field::Heights);      // the ice as it is drawn at one's feet; over a crack, the ice round it
    const double high=Map::lane(q.high),cover=Map::lane(q.cover);if(cover<.35||high<=land||(land>2.6&&high<8))return 0;return high-std::max(land,0.);
}
inline F today(const View& v,const Field& f,V d,F t){const Map& m=f.m;      // share of ice the sea's temperature gives here
    const V up=norm(V(m.n_)*float(m.l)+d*t);F h,x,y;m.at(d,t,h,x,y);return f.iced(x,y,season::waterField(up,F(0),ephemeris::seasonStands).seaIce);
}
template<class Eclipse> void draw(const Frame& f,const View& v,V d,F width,V& color,F& depth,const Eclipse* eclipse,float seconds)
#ifdef PART_ROCKS
{(void)f;
    ICET(0)
    for(const Field& field:v.maps){
        const Map& m=field.m;const Start& begin=v.starts[size_t(&field-v.maps.data())];const F L=float(m.l),R=float(m.R),alt=float(m.alt),mu=dot(d,V(m.n_)),seen=depth*1.e6f;
        const auto down=[&](F top){      // first distance at which the ray is `top` over the sea, coming from above
            const F b=L*mu,c=(alt-top)*(L+R+top),q=b*b-c;return sel((q>0.f)&(b<0.f),c/(-b+sqrtF(q)),F(1.e12f));};
        const bool shelves=m.shelf>0;const float high=130.f+1.55f*std::sqrt(1.6f*m.shelf);const float top=float(shelves?high:60.);
        F t=sel(F(alt)>F(top),down(top),F(.05f)),sea=down(0.f);F limit=seen;{F h,x,y;m.at(d,lo(seen,1.e7f),h,x,y);limit=sel((h<2.6f)&(sea<1.e11f)&(sea<seen*3.f+400.f),hi(seen,sea*1.0001f+1.f),seen);}      // the crest of a swell does not stand above the ice: ice lies on the water and stills it
        M alive=(t<limit)&(t<1.e11f)&(t<8.e6f*1.f+F(alt)*4.f);
        if(!any(alive))continue;
        // Outside the cold part of the sea nothing is asked.
        {F h,x,y;m.at(d,lo(sea,limit),h,x,y);const F r=sqrtF(sq(x+float(m.X0))+sq(y+float(m.Y0)));alive=alive&((r<float(m.edge)*1.02f)|(sqrtF(sq(F(float(m.X0)))+sq(F(float(m.Y0))))<float(m.edge)*1.02f));if(!any(alive))continue;}
        const F end=lo(lo(sea,limit),1.e7f);const M within=end<20000.f;F X,Y,H;m.at(d,end,H,X,Y);F c=begin.share(X,Y);if(any(alive&no(within)))c=sel(within,c,today(v,field,d,end));F hit=0;M found=F(1)<F(0);F last=t;
        // No ice where the ray begins, none where it ends, and no shelf in between: nothing to look for.
        {F here=begin.c;if(any(alive&no(t<.06f)))here=sel(t<.06f,here,today(v,field,d,t));m.at(d,t,H,X,Y);const F r0=sqrtF(sq(X+float(m.X0))+sq(Y+float(m.Y0)));m.at(d,end,H,X,Y);const F r1=sqrtF(sq(X+float(m.X0))+sq(Y+float(m.Y0)));alive=alive&((c>.002f)|(here>.002f)|(lo(r0,r1)<float(m.shelf)*1.5f+30000.f));if(!any(alive))continue;}
        Floe floe;const M here_=t<.06f;floe.reach=mask(F(begin.plain),here_);floe.base=begin.base;floe.share=begin.icy;F went=0,gapA=1,gapB=-1,free=sel(here_,hi(t,F(begin.away)),t);if(m.alt>1.25)t=sel(here_,hi(t,lo(F(begin.away),lo(F(begin.safe),sel(mu<-1.e-4f,(alt-1.25f)/hi(1.e-4f,F(0)-mu),F(1.e6f))))),t);      // up to here no berg and no cliff can begin
        for(int i=0;i<420&&any(alive);++i){
            ICEC(6) m.at(d,t,H,X,Y);const F px=t*width;F w,k;F g=0,far=0,near=0;
            c=sel(alive&within,begin.share(X,Y),c);if((i&15)==0&&any(alive&no(within)))c=sel(alive&no(within),today(v,field,d,t),c);
            const M lowRay=alive&(H<Pack);F tallH=0;const M due=alive&(free<t+.001f);if(any(due)){F away;tallH=mask(field.tall(X,Y,c,px,w,k,&away),due);free=sel(due,t+away,free);}g=tallH;
            far=mask(lo(free-t,sel(mu<-1.e-4f,(H-Pack)/hi(1.e-4f,F(0)-mu)+.02f,F(1.e6f))),alive&(H>Pack)&(tallH<.01f));
            if(any(lowRay)){const M far_=px>2.2f,want=lowRay&no(far_);if(any(want)){const M over=H>1.25f,known=floe.over(X,Y);F safe=0,edge=0;
                if(any(want&no(known))){const M wide_=over|(px>.45f);const bool upper=!any(want&no(known)&no(wide_));const Ice q=field.at(X,Y,c,hi(px,.12f*gapA-.02f),false,upper?Field::Upper:Field::Heights);g=sel(want&no(known)&(tallH<.01f),sel(wide_,q.hard,q.high),g);safe=sel(known,safe,q.safe);floe.learn(want&no(known),X,Y,q);}
                if(any(want&known)){F calm;const F lies=field.top(X,Y,hi(px,.12f*gapA-.02f),floe.base,floe.share,calm);g=sel(want&known&(tallH<.01f),lies,g);safe=sel(known,lo(calm,floe.left(X,Y)),safe);}
                const F left=lo(floe.left(X,Y),safe);near=mask(safe,want);const F drop=sel(mu<-1.e-4f,(H-1.25f)/hi(1.e-4f,F(0)-mu),F(1.e6f));far=sel(want&(tallH<.01f),sel(over,lo(safe,drop+.02f),lo(left,(H-g)/hi(.2f,.2f-mu))),far);}}
            const M under=alive&(H<g);gapB=sel(under,H-g,gapB);hit=sel(under,t,hit);found=found|under;alive=alive&no(under);
            const F clear=hi(0.f,H-g),step=hi(hi(clear/hi(.30f,.45f-mu),t*(.0075f+.005f*smooth(.2f,.6f,px))),.03f),stride=lo(t*.05f*smooth(.10f,.45f,px),lo(near,free-t)),aim=sel((gapA-(H-g)>.02f*went)&(went>0.f)&(tallH<.01f),lo(1.12f*(H-g)*went/hi(1.e-5f,gapA-(H-g))+.004f,2.f*step),F(0)),leap=hi(hi(hi(step,stride),lo(far,free-t)),lo(aim,hi(step,free-t)));went=sel(alive,leap,went);const F next=sel(t<sea*.9998f,lo(t+leap,sea*.9999f),t+leap);
            last=sel(alive,t,last);gapA=sel(alive,H-g,gapA);t=sel(alive,next,t);
            const M gone=alive&((t>limit)|(t>sea)|((mu>0.f)&(H>top)));alive=alive&no(gone);
        }
        // Close in on the place where the ray went under, then take the flat ice of the sea for all others.
        ICET(1) ICEC(8)
        F a=last,b=hit;if(any(found)){F w,k;const M tall_=found&(free<b+.01f);const auto over=[&](F at_){m.at(d,at_,H,X,Y);const F px=at_*width;F g=0;if(any(tall_))g=mask(field.tall(X,Y,c,px,w,k),tall_);const M low=found&(H<Pack)&(g<.01f),known=floe.over(X,Y);if(any(low&no(known))){const M wide_=px>.45f;const Ice q=field.at(X,Y,c,px,false,any(low&no(known)&no(wide_))?Field::Heights:Field::Upper);g=sel(low&no(known),sel(wide_,q.hard,q.high),g);}if(any(low&known)){F calm;g=sel(low&known,field.top(X,Y,px,floe.base,floe.share,calm),g);}return H-g;};
            F fa=gapA,fb=gapB;for(int i=0;i<6;++i){const M busy=found&(b-a>hi(a*width*.25f,.002f));if(!any(busy))break;const F line=a+(b-a)*lo(.92f,hi(.08f,fa/hi(1.e-5f,fa-fb))),mid=sel((fa-fb<(b-a)*1.5f)&(F(i<2?1.f:0.f)>.5f),line,(a+b)*.5f),fm=over(mid);const M in=busy&(fm<0.f),out=busy&no(fm<0.f);b=sel(in,mid,b);fb=sel(in,fm,fb);a=sel(out,mid,a);fa=sel(out,fm,fa);}
            const F share=fa/hi(1.e-5f,fa-fb);b=sel(fa-fb<(b-a)*3.f+.02f,a+(b-a)*sat(share),b);}
        ICET(2)
        const M flat=(sea<limit*1.0001f+2.f)&(sea<1.e11f);const F spot=sel(found,b,sea);const M use=found|flat;if(!any(use))continue;
        m.at(d,spot,H,X,Y);const F px=spot*width,cosine=sat(-dot(d,V(m.n_))+spot/R),foot=px/hi(.10f,cosine);c=begin.share(X,Y);if(any(use&no(spot<20000.f)))c=sel(spot<20000.f,c,today(v,field,d,lo(spot,1.e7f)));
        const F broad=mix(px,lo(foot,px*6.f),.4f);F away;{F w,k;field.tall(X,Y,c,px,w,k,&away);}Ice q=field.at(X,Y,c,broad,true,Field::All,&away);floe=Floe{};const F apart=away-hi(broad,.03f);floe.learn(use&(away>.5f),X,Y,q);const auto height=[&](M who,F x,F y,F p){const M known=floe.over(x,y);F g=0;if(any(who&no(known)))g=field.at(x,y,c,p,true,Field::Heights,&apart).high;if(any(who&known)){F calm;g=sel(known,field.top(x,y,p,floe.base,floe.share,calm),g);}return g;};
        // A floe is nine tenths under water: its foot shines pale green through the water round its border.
        ICET(3)
        F foot_=0;{const M wet=use&no(found)&(q.cover<.98f)&(px<1.6f)&(c>.01f);if(any(wet)){F round=0;const float ring[4][3]={{.50f,.12f,.33f},{-.34f,.48f,.30f},{-.45f,-.80f,.22f},{1.0f,-.9f,.15f}};
            for(const auto& a:ring)round=round+a[2]*field.at(X+a[0],Y+a[1],c,hi(px,.8f),false,Field::Cover).cover;foot_=mask(sq(sat(round))*(1-q.cover)*(1-q.thin)*smooth(1.6f,.3f,px)*.46f,wet);}}
        ICET(4)
        const F cover=mask(hi(q.cover+(1-q.cover)*q.thin*.86f,foot_),use);if(!any(cover>.002f))continue;
        const F e=hi(broad*.8f,.011f),level_=q.high;const F gx=(height(use&(cover>.002f),X+e,Y,broad)-level_)/e,gy=(height(use&(cover>.002f),X,Y+e,broad)-level_)/e;
        const V up=norm(V(m.n_)*L+d*spot),east=norm(V(m.a_)-up*dot(V(m.a_),up)),north=norm(cross(V(m.c_),V(m.a_))-up*dot(cross(V(m.c_),V(m.a_)),up));
        const F calm=smooth(2500.f,250.f,px)*sel(F(q.thin)>.5f,F(.1f),F(1));V n=norm(up-(east*lo(7.f,hi(-7.f,gx))+north*lo(7.f,hi(-7.f,gy)))*calm);
        const F struck=mask(smooth(0.f,1.f,(q.high-H-.10f-px)*(1/(.20f+1.2f*px))),found);if(any(struck>.01f)){const V look=d-up*dot(d,up);n=norm(n+(up*.18f-look*(1/sqrtF(hi(1.e-4f,dot(look,look))))-n)*struck);}
        // Broken ice is rough and frosted, never a polished pane.
        {const F rough=smooth(.08f,.30f,1-dot(n,up))*smooth(.06f,.012f,px)*smooth(1.1f,.5f,q.edge);if(any(use&(rough>.01f)))n=norm(n+(east*(.34f*wave(field.tongue2,X+.4f*H,Y,87)+.30f*wave(field.crest,X,Y+.6f*H,88))+north*(.34f*wave(field.tongue2,X,Y-.5f*H,89)+.30f*wave(field.crest,X-.7f*H,Y,90)))*rough);}
        // Shade of ridges, bergs and cliffs on the ice: along the way to the sun, over the same heights.
        ICET(5)
        const V sun=key();const F rise=dot(up,sun);F lit=1;const M sunny=use&(rise>-.02f)&(px<40.f);
        if(any(sunny)){const F sx=dot(sun,east),sy=dot(sun,north);F s=hi(.25f,px*2.f);F w,k;for(int i=0;i<8;++i){const F z=H+.04f+s*rise;const F ph=hi(px,s*.05f);F g=0;const F sx_=X+sx*s,sy_=Y+sy*s;const M known=floe.over(sx_,sy_),low_=sunny&(z<3.6f)&(px<12.f)&((z<1.25f)|(q.safe<s))&no(known&(z>floe.base+.46f)&(q.safe>s)),fresh=low_&no(known);
                if(any(low_)){const F coarse=smooth(.6f,1.2f,px),fade=4.f*smooth(4.f,12.f,px);g=F(-9);if(any(fresh)){const Ice o=field.at(sx_,sy_,c,ph,false,any(fresh&(z<1.25f)&(px<1.2f))?Field::Heights:Field::Upper);g=sel(fresh,sel((z<1.25f)&(px<1.2f),mix(o.high,o.hard-.35f,coarse),o.hard-.35f*coarse)-fade,g);}
                    const M snowy=low_&known&(px<1.2f);if(any(snowy)){F calm;const F lies=field.top(sx_,sy_,ph,floe.base,floe.share,calm);g=sel(snowy,lies-.2f*coarse-fade,g);}}
                lit=lo(lit,sat(.5f+(z-g)/(.02f+s*.03f)));s=s*2.f;}
            M open=sunny&(H+away*hi(rise,0.f)<140.f);F far=hi(away,.5f);for(int i=0;i<14&&any(open);++i){const F z=H+.04f+far*rise;F next;const F g=field.tall(X+sx*far,Y+sy*far,c,hi(px,far*.01f),w,k,&next);lit=sel(open,lo(lit,sat(.5f+(z-g)/(.3f+far*.012f))),lit);far=far+hi(hi(next,(z-g)*.35f),2.f+.06f*far);open=open&(H+far*hi(rise,0.f)<140.f)&(lit>.01f)&(far<6000.f);}
            lit=sel(sunny,mix(F(1),lit,smooth(40.f,15.f,px)),F(1));}
        ICET(6)
        // The engine's one light field: both suns after air, cloud and the shadow of other planets, sky and ground. Night and eclipse come with it.
        static thread_local foliage::Field air;air.at(up,hi(7790.f,lo(400.f,H)+7790.f),seconds,eclipse,px);const V beam=air.primary?air.keyLight*smooth(-.007f,.009f,rise):V(0.f),second=air.warm?air.red:V(0.f);const F rise2=dot(up,peri::sunlight()),facing2=sat(dot(n,peri::sunlight()))*smooth(-.007f,.009f,rise2);
        const F dir=sat(dot(n,sun))*lit,wrap=sat(.5f*dot(n,sun)+.5f)*lit*.16f;
        const F side=sat(1-dot(n,up)*1.25f),blue=sat(q.blue*.75f+side*.42f+q.wall*.25f);
        V white(.765f,.800f,.835f),deep(.22f,.46f,.58f),young(.115f,.150f,.170f);V base=mix(white,deep,blue*sel(px<25.f,F(1),F(.35f)));base=base*(1-.07f*sat(1-q.high))*(1+.055f*wave(field.nearWind,X,Y,71)+.045f*wave(field.wideWind,X,Y,72));
        const F newIce=sat(q.thin*(1-q.cover));base=mix(base,young,newIce);
        // Broken sides: clear and cloudy bands, the foot dark and wet from the swell, a blue rim in the cracks. Old floes carry dust and are grey-yellow in patches.
        const F near=smooth(.8f,.15f,px),walls=smooth(.10f,.34f,1-dot(n,up))*near*hi(smooth(.9f,.35f,q.edge),q.wall);if(any(walls>.01f)){const F sway=wave(field.ripple,X,Y,73),depth_=sat(H*1.35f+.12f*sway),thick=wave(field.bands,X,Y,74,4.3f*H,-2.9f*H),thin=wave(field.bands,X,Y,78,(17.f*H+1.2f*sway),(-11.f*H))*smooth(.09f,.02f,px);
            V ice=mix(V(.13f,.33f,.42f),V(.56f,.70f,.76f),sat(.02f+.72f*depth_+.42f*thick*(.45f+.55f*sway)+.16f*thin));
            const F drip=wave(field.sides,X,Y,79)*smooth(.045f,.015f,px),hang=smooth(.0f,.22f,H-(.62f*lo(1.f,q.high*1.2f+.3f)-.30f*sat(drip*1.6f)-.05f*sway));ice=mix(ice,V(.66f,.76f,.82f),hang*.55f);
            const F line=.09f+.035f*sway+.02f*thin,wet=smooth(.05f,-.015f,H-line),salt=smooth(.05f,0.f,absF(H-line-.055f))*.30f;ice=mix(ice,V(.74f,.80f,.82f),salt)*(V(1.f)-V(.66f,.52f,.45f)*wet);
            base=mix(base,ice,walls*.93f);}
        const F rimmed=smooth(.55f,.05f,q.edge)*smooth(-.4f,0.f,q.edge)*near*(1-walls);base=mix(base,V(.42f,.58f,.65f),.65f*rimmed);
        const F cliff=smooth(50.f,60.f,q.edge)*smooth(.10f,.42f,side)*.85f;base=mix(base,mix(V(.30f,.55f,.66f),V(.60f,.75f,.81f),sat(.55f+.6f*wave(field.bands,X,Y,77,.21f*H,-.13f*H))),cliff);
        const F dirt=q.age*sat(.45f+.6f*wave(field.drift,X,Y,75)+.35f*wave(field.ripple,X,Y,76));const V grime=V(1.f)-V(.20f,.225f,.29f)*dirt;base=base*grime;
        const F below=foot_*(1-q.cover)*(1/hi(.02f,cover));base=mix(base,V(.095f,.27f,.32f),sat(below*1.5f));
        const F slope=sat(.5f+.5f*dot(n,up));const V thrown=white*(beam*sat(rise)+second*sat(rise2)+air.up)*(1-slope),dome=foliage::positive(air.ambient(n)-air.down*(1-slope))+thrown;      // thrown: what the snow round about gives back to walls
        V light=beam*(dir+wrap)+second*facing2+dome;
        const V half=norm(sun-d);const F gloss=(.10f*blue+.35f*newIce)*sq(sq(sq(sq(sat(dot(n,half))))))*lit;
        V energy=skylight::positive(base*light+beam*gloss+beam*V(.02f,.06f,.08f)*(side*sat(dot(-d,sun))*lit));
        // Snow by the engine's own snow formula, with the numbers of ac1f's common rule (firn::cover, PERI_CIV_SNOWLIGHT): warm towards a low sun, blue in the shade.
        const F glance=sat(-dot(n,d)),slant=dot(n,sun),soft=F(.04f),enter=sat(.5f*(slant+sqrtF(sq(slant)+soft*sat(1.f-sq(slant))+.0015f))),leave=sqrtF(sat(sq(glance)+.03f));
        const firn::Path way=firn::optical(firn::angle(dot(d,sun)),enter,leave);const F grain=(16.f*1.6f/(9.f*.16f))*(.000095f+.001345f*sq(F(.12f+.42f*.25f)));
        const V drifts=firn::tint(grain*sq(way.escape),F(.03f))*beam*(way.direct*lit)+firn::tint(grain,F(.03f))*(dome+second*facing2);
        F bared=0;F packed=.30f*wave(field.pack0,X,Y,81)+.38f*wave(field.pack1,X,Y,82);if(any(px<40.f))packed=packed+.40f*wave(field.pack2,X,Y,83)*smooth(40.f,12.f,px);if(any(px<9.f))packed=packed+.38f*wave(field.pack3,X,Y,84)*smooth(9.f,3.f,px);if(any(px<1.5f))packed=packed+.30f*wave(field.pack4,X,Y,85)*smooth(1.5f,.5f,px);
        if(any(px<.8f)){const F lay=wave(field.drift,X,Y,51),roll=wave(field.ripples,X,Y,52),fine=wave(field.cross,X,Y,86),drift=roll+.55f*lay+.30f*wave(field.tongue,X,Y,53)+.30f*fine+.22f*wave(field.tongue2,X,Y,54)*smooth(.16f,.05f,px),loose=smooth(-.01f,.09f,drift);const F close=smooth(.8f,.2f,px);packed=packed*(1-.55f*close)+(.66f-1.25f*loose+.20f*fine)*close;bared=close*smooth(-.18f,-.62f,drift);}
        const F crust=smooth(-.15f,.75f,packed);const V glaze=(V(1.f)-V(.45f,.34f,.25f)*crust)*(V(1.f)-V(.36f,.17f,.09f)*bared);      // hard glazed crust between the drifts: darker and bluer than fresh snow
        V spark(0.f);{const M close=use&(px<.012f)&(lit>.05f);if(any(close)){const Grid& g=field.crest;const F gx_=(X*g.inv+g.fx)*15.f,gy_=(Y*g.inv+g.fy)*15.f,ix=floorF(gx_),iy=floorF(gy_);const I k=addi(muli(toI(ix),pitchX),muli(toI(iy),pitchY));const V tiny=norm(n+east*(.75f*corner(k))+north*(.75f*corner(addi(k,ivec(0x71a65439)))));const F hit_=smooth(.9980f,.9998f,dot(tiny,norm(sun-d))),dot_=smooth(.42f,.10f,sqrtF(sq(gx_-ix-.5f)+sq(gy_-iy-.5f)));spark=beam*mask(hit_*dot_*lit*smooth(.009f,.002f,px)*1.8f,close);}}
        const F bareIce=sat(blue*1.15f+newIce+walls+rimmed+below*1.5f+cliff);energy=mix(drifts*glaze*grime*(.94f+.06f*sat(q.high))+spark,energy,bareIce);
        ICET(7)
        const F alpha=sat(cover);const M take=use&(alpha>.002f);color=sel(take,skylight::display(skylight::positive(mix(skylight::energy(color),energy,alpha))),color);depth=sel(take&(alpha>.5f),spot*1.e-6f,depth);
    }
}
#else
;
#endif
}
