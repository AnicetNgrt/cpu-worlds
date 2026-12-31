#pragma once
#include "parts.hpp"
// Pack ice, icebergs, ice shelves and ice caps by one rule: the sea's temperature today decides how much of the water is ice,
// the yearly mean decides where a shelf and a cap stand. Included from terrain.hpp within peri::geo. PERI_ICE_SEA=1; off: nothing here is asked.
// The ice is a height field over the sea, on an equal-area map round the pole, so it has no seam and is the same from every eye and at every distance.
namespace banquise {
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
struct Ice {F high=0,cover=0,snow=1,blue=0,thin=0,wall=0,edge=-99,age=0;};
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
    F tall(F x,F y,F c,F px,F& wall,F& kind,F* away=nullptr,F* inside=nullptr)const{      // away: metres in which surely nothing high begins; inside: metres from the edge
        const F in=front(x,y,px);const M shelf=in>0.f;F h=mask(shelfHeight(in,x,y,px),shelf);wall=mask(smooth(3.f,0.f,in),shelf);kind=mask(F(1),shelf);if(away)*away=hi(0.f,-.25f*in);if(inside)*inside=in;
        const F room=smooth(-250.f,-900.f,in);if(any((room>0.f)&(c>.02f))&&any(px<900.f)){
            const Cell q=cells(berg,x,y,21);const F chance=.13f*smooth(.02f,.3f,c)+.34f*smooth(-160000.f,-8000.f,in)*smooth(.02f,.2f,c);const M born=(q.id<chance)&(room>0.f);if(away)*away=lo(*away,q.edge);
            if(any(born)){const F size=frac(q.id*7919.f),shape=frac(q.id*104729.f),flat=smooth(.40f,.44f,shape),R=mix(48.f+150.f*size,70.f+1500.f*cube(size),flat),turn=wave(bergEdge,x,y,22),r=sqrtF(sq(q.mx)+sq(q.my));
                const F ca=2*shape-1,sa=sqrtF(1-ca*ca),u=q.mx*ca+q.my*sa,v=q.my*ca-q.mx*sa,box=hi(absF(u)*(.75f+.5f*shape),absF(v)*1.15f),d=lo(lo(R,.93f*float(1/berg.inv)*.36f)-mix(r,box,.55f),.8f*q.edge-(12.f+.13f*R))-(6.f+.13f*R)*turn;if(away)*away=sel(born,lo(*away,hi(0.f,F(0)-d/(1.5f+.0017f*R))),*away);if(inside)*inside=sel(born,hi(*inside,d),*inside);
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
    struct Sheet {F cover,high,ridge,thin,edge,age;};enum Ask{All,Heights};
    Sheet level(int k,F x,F y,F c,F px,const Warp& w)const{
        const Grid* size[6]={&plate,&floes,&floe,&small,&cake,&brash};const float s=S[k];const F open=sq(1-c);
        const F sx=k<2?w.a*(.09f*s)+w.c*(.02f*s)+w.e*6.f+w.g*1.4f:k<4?w.c*(.10f*s)+w.e*(.02f*s):w.e*(.10f*s),sy=k<2?w.b*(.09f*s)+w.d*(.02f*s)+w.f*6.f-w.g*1.1f:k<4?w.d*(.10f*s)+w.f*(.02f*s):w.f*(.10f*s);
        const Cell a=cells(*size[k],x+sx,y+sy,41+k);const F odd=frac(a.id*4099.f),r=sqrtF(sq(a.mx)+sq(a.my));
        const F gap=s*(.0010f+(.02f+.13f*odd)*open)*sat(.55f-.9f*a.push)+.15f+.0004f*s+(k<4?lo(5.f,.035f*s)*sq(hi(0.f,w.e+.35f*w.c)):F(0))+lo(1.3f,.045f*s)*smooth(.02f,.16f,w.g+.35f*w.h)*(.6f+.4f*w.g)+lo(.5f,.032f*s)*smooth(.05f,.22f,w.h),r2=hi(1.e-6f,sq(r)),turn=2*frac(a.id*613.f)-1,lobe=((sq(a.mx)-sq(a.my))*turn+2*a.mx*a.my*sqrtF(1-sq(turn)))/r2,tri=a.mx*(sq(a.mx)-3*sq(a.my))/(r2*hi(1.e-3f,r)),worn=(k<3?.60f-.18f*odd:.64f-.36f*odd)*s-r*(1+.20f*lobe+.13f*tri*turn),root_=sqrtF(1-sq(turn)),side1=a.mx*turn+a.my*root_,side2=.866f*(a.my*turn-a.mx*root_),chop=lo(s*(.34f+.17f*frac(a.id*1511.f))-side1,lo(s*(.34f+.17f*frac(a.id*2741.f))+.5f*side1-side2,s*(.34f+.17f*frac(a.id*3307.f))+.5f*side1+side2))+.07f*s*(k<4?w.e+.5f*w.c:w.g);      // rubbed round in the open, sharp in the closed pack
        const M there=a.id<chance(k,c);F border=lo(a.edge-gap,lo(worn,chop)+c*c*.17f*s),press2=0,edge2=1.e6f;if(k<2&&any((px<14.f)&(c>.45f))){const Cell z=cells(floe,x+w.c*34.f+w.e*8.f+w.g*1.4f,y+w.d*34.f+w.f*8.f-w.g*1.1f,71);const M on_=(px<14.f)&(c>.45f);const F fade=smooth(.45f,.7f,c)*smooth(14.f,6.f,px),apart_=smooth(.38f,1.f,F(0)-z.push);edge2=sel(on_,z.edge,edge2);press2=mask(smooth(-.02f,.60f,z.push)*fade,on_);border=sel(on_&(z.push<-.38f),lo(border,z.edge-(.12f+2.4f*sq(apart_)+.5f*lo(.8f,.032f*s)*smooth(.02f,.16f,w.g+.35f*w.h))*fade),border);}
        const F share=sat(.5f+border/hi(.02f,px));Sheet q{mask(share,there),0,0,0,sel(there,border,F(-99)),smooth(.62f,.86f,frac(a.id*7577.f))};
        const F h=k<2?.34f+.46f*odd:k<4?.12f+.62f*sq(odd):.05f+.34f*sq(odd);F rise=sat(.35f+border*(k<4?hi(F(1.1f),4.f+4.5f*w.g-2.2f*w.h):F(4.f)));if(k<4&&any(px<.12f)){const F z=rise*3.6f+a.id,e=z-floorF(z);rise=rise+.13f*smooth(-.1f,.35f,w.h-.5f*w.g)*(smooth(.25f,.75f,e)-e)*smooth(.35f,.45f,rise)*smooth(1.f,.93f,rise)*smooth(.12f,.04f,px);}q.high=h*rise;
        if(k<3&&any(px<14.f)){const float w0=k==0?6.f:k==1?4.f:2.4f;const F press=smooth(-.05f,.62f,a.push)*smooth(.38f,.72f,c),wd=w0*(1+press);
            q.ridge=mask(press*smooth(0.f,1.f,1-hi(0.f,a.edge-gap)/(1.7f*wd))*(.12f+1.05f*smooth(-.45f,.55f,.8f*w.d+.6f*w.f))*(k==0?2.9f:k==1?2.1f:1.3f),there)*smooth(14.f,5.f,px);}
        if(k<2&&any(press2>0.f)){const float w0=2.5f;const F wd=w0*(1+press2);q.ridge=hi(q.ridge,mask(press2*smooth(0.f,1.f,1-edge2/(1.6f*wd))*2.3f*smooth(-.40f,.50f,.8f*w.c+.6f*w.e),there));q.high=q.high+mask(.34f*press2*sq(sat(1-edge2*(1/9.3f))),there);}      // with the snow blown against them
        if((k==3||k==4)&&any(px<1.f))q.high=q.high+.30f*smooth(.45f,1.1f,a.push)*smooth(4.8f,0.f,border)*smooth(.3f,.6f,c)*smooth(1.f,.4f,px);      // pushed up on the neighbour
        if(k==0)q.thin=mask(1-share,there)*smooth(.75f,.95f,c)*smooth(.35f,.65f,odd);
        return q;
    }
    // Wind-cut snow: hard flat floor, and on it in patches short tongues, steep where the wind strikes, running out behind, broken into slabs; loose drifts; grain.
    static F saw(F q,F w){const F t=q-floorF(q);return smooth(0.f,1.f,t/w)*sq(1-t);}      // steep front of width w, then a tail
    static F along(const Long& l,F x,F y){return (l.a*x+l.b*y)*l.g.inv+l.g.fx;}
    F snowed(F x,F y,F px)const{const F lay=wave(drift,x,y,51);F snow=.17f*lay;if(!any(px<2.5f))return snow;
        const F roll=wave(ripples,x,y,52),patch=smooth(-.25f,.45f,roll+.55f*lay);snow=snow+.075f*roll*smooth(2.5f,1.f,px);if(!any(px<.8f))return snow;
        // long low ridges along the wind, many and crossing: a sharp crest, cut steep on one side, running out on the other, each fading at its ends
        const auto blade=[&](F s,F a,F b){return sel(s>0.f,sat(1-s/a),sq(sat(1+s/b)));};const F n=wave(tongue,x,y,53),s1=wave(lee,x,y,58,F(0),.30f*n),s0=wave(ridges,x,y,59,F(0),-.25f*n);
        snow=snow+.12f*smooth(-.04f,.14f,roll+.55f*lay+.30f*n+.30f*wave(cross,x,y,86))*smooth(.8f,.25f,px);      // drifts with an edge, lying on the glazed floor
        snow=snow+(.075f*(.15f+.85f*patch)*smooth(.02f,.55f,n+.4f*roll)*blade(s1-.1f,hi(.13f,px*2.2f),F(.75f))+.055f*smooth(.25f,.85f,patch-.8f*n)*blade(s0,hi(.11f,px*1.6f),F(.6f)))*smooth(.8f,.25f,px);if(!any(px<.16f))return snow;
        const F m=wave(tongue2,x,y,54),s2=wave(lee2,x,y,56,F(0),.10f*m+.12f*n);snow=snow+.024f*(.2f+.8f*patch)*smooth(.0f,.6f,m-.4f*n)*blade(s2,hi(.17f,px*5.f),F(.8f))*smooth(.16f,.05f,px);if(!any(px<.035f))return snow;
        return snow+.0032f*wave(crest,x,y,55)*smooth(.035f,.012f,px)+.0016f*wave(speck,x,y,57)*smooth(.011f,.004f,px);
    }
    // Rubble: fields of broken blocks, frozen in.
    F heaped(F x,F y,F c,F px)const{
        if(!any((px<3.f)&(c>.38f)))return F(0);const F heap=wave(bergEdge,x,y,46)+.35f*wave(drift,x,y,47),field=smooth(.10f,.52f,heap)*smooth(.4f,.8f,c)*smooth(3.f,1.f,px);
        return any(field>0.f)?field*.75f*smooth(-.1f,.5f,wave(ripple,x,y,48)):F(0);}
    F broken(F ridge,F x,F y,F& rough)const{
        const F smooth_=ridge,firm=smooth(0.f,.06f,ridge);const Cell a=cells(block,x,y,45);const F tilt=(a.mx*(a.id-.5f)+a.my*(a.other-.5f))*.55f;ridge=hi(0.f,ridge*(.38f+.85f*a.id)+tilt*smooth(.1f,.8f,ridge))*smooth(0.f,.22f,a.edge+.05f);ridge=mix(smooth_,ridge,firm);rough=smooth(.15f,.8f,ridge);return ridge;}
    // Everything at one spot. c: share of ice on the sea here (0..1), px: metres a pixel covers.
    IN_ROCKS Ice at(F x,F y,F c0,F px,bool looks,Ask ask=All,const F* away=nullptr)const
#ifdef PART_ROCKS
    {      // looks: with bergs and shelf
        Ice q;const F c=sat(c0*(1+.32f*wave(wide,x,y,31)+.24f*wave(mid,x,y,32))+.10f*(c0-c0*c0)*wave(near_,x,y,33));
        F body=0,high=0,ridge=0,rough=0,thin=0,edge=-99,age=0;const Warp w=warp(x,y,px);
        for(int k=0;k<6;++k){const M free=body<1.f;if(!any(free))break;const F fine=smooth(.55f*S[k],.20f*S[k],px),A=mean(k,c);F m=A,h=.3f;
            if(any(fine>0.f)){const Sheet a=level(k,x,y,c,px,w);m=mix(A,a.cover,fine);h=a.high;ridge=hi(ridge,a.ridge*(1-body));if(k==0)thin=a.thin*fine;edge=sel(free,hi(edge,a.edge),edge);age=age+(1-body)*m*a.age;}
            high=high+(1-body)*m*h;body=body+(1-body)*m;}
        high=high/hi(.02f,body);
        ridge=hi(ridge,heaped(x,y,c,px)*sel(body>.3f,F(1),F(0)));
        if(any(ridge>0.f))ridge=broken(ridge,x,y,rough);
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
struct Start {float c=0,cx=0,cy=0;
    F share(F X,F Y)const{return sat(F(c)+X*cx+Y*cy);}      // share of ice within 20 km of the eye
    void init(const Field& f,double clock){const Map& m=f.m;const auto ice=[&](const D& u){return Map::lane(season::waterField(V(u.single()),F(0),clock).seaIce);};c=Map::lane(f.iced(F(0),F(0),F(ice(m.n))));
        const D e=(std::abs(m.n.scalar(m.pole))<.9?m.n.cross(m.pole):m.n.cross(m.e1)).unit(),g=m.n.cross(e);float q[2][3];const D way[2]={e,g};
        for(int i=0;i<2;++i){F H,X,Y;m.at(V(way[i].single()),F(5000.f),H,X,Y);q[i][0]=Map::lane(X);q[i][1]=Map::lane(Y);q[i][2]=Map::lane(f.iced(X,Y,F(ice((m.n*m.l+way[i]*5000.).unit()))))-c;}
        const float det=q[0][0]*q[1][1]-q[1][0]*q[0][1];if(std::fabs(det)>1.f){cx=(q[0][2]*q[1][1]-q[1][2]*q[0][1])/det;cy=(q[0][0]*q[1][2]-q[1][0]*q[0][2])/det;}}
};
struct View {bool active=false;std::vector<Field> maps;std::vector<Start> starts;double clock=0;
    IN_ROCKS explicit View(const Camera& c)
#ifdef PART_ROCKS
    {standing=false;if(!on()||c.nearBody!=0)return;clock=ephemeris::solarTime(c.preciseTime());for(double side:{1.,-1.}){Map m;m.init(D{c.nearEye[0],c.nearEye[1],c.nearEye[2]}*1.e6,double(world[0].radius)*1.e6+Datum,D{ephemeris::polar.x,ephemeris::polar.y,ephemeris::polar.z},side);if(m.valid&&m.alt>.05)maps.emplace_back(m);}for(const Field& f:maps){starts.emplace_back();starts.back().init(f,clock);}active=!maps.empty();standing=active;tell(c);}
#else
    ;
#endif
    // PERI_ICE_TELL=1: the share of ice at every 100 km from each pole, on this date.
    void tell(const Camera& c)const{
        if(const char* q=std::getenv("PERI_ICE_TELL");q&&*q=='3'){static std::atomic<double> eye{0};for(const Field& f:maps)if(f.m.z0>0&&eye.exchange(f.m.X0)!=f.m.X0){const Ice i=f.at(F(0),F(0),f.iced(F(0),F(0),season::waterField(V(f.m.n_),F(0),clock).seaIce),F(.05f),true);std::fprintf(stderr,"ICEEDGE %.3f %.3f %.3f %.2f\n",f.m.n.x*1.e7,f.m.n.y*1.e7,f.m.n.z*1.e7,Map::lane(i.edge));}return;}
        if(const char* q=std::getenv("PERI_ICE_TELL");q&&*q=='2'){static std::atomic<double> eye{0};for(const Field& f:maps)if(f.m.z0>0&&eye.exchange(f.m.X0)!=f.m.X0){F w,k;const F c0=f.iced(F(0),F(0),season::waterField(V(f.m.n_),F(0),clock).seaIce);const float h=std::max(Map::lane(f.tall(F(0),F(0),c0,F(.05f),w,k)),Map::lane(f.at(F(0),F(0),c0,F(.02f),true,Field::Heights).high));std::fprintf(stderr,"ICEHIGH %.3f %.3f %.3f %.2f front %.0f\n",f.m.n.x*1.e7,f.m.n.y*1.e7,f.m.n.z*1.e7,h,Map::lane(f.front(F(0),F(0),F(1))));}return;}
        if(!std::getenv("PERI_ICE_TELL"))return;static std::atomic<double> last{-1};if(last.exchange(clock)==clock)return;
        for(const Field& f:maps){std::string t;for(int k=0;k<56;++k){const double q=2*std::asin(k*1.e5/2/f.m.R);const D u=f.m.pole*std::cos(q)+f.m.e1*std::sin(q);char b[16];std::snprintf(b,16," %.2f",Map::lane(season::waterField(V(u.single()),F(0),clock).seaIce));t+=b;}
            const D axis{ephemeris::polar.x,ephemeris::polar.y,ephemeris::polar.z};std::fprintf(stderr,"ICESHARE clock %.0f year %.0f side %.0f :%s\n",double(c.time),season::year,axis.scalar(f.m.pole),t.c_str());
            if(f.m.shelf>0)for(int a=0;a<48;++a){const double g=a*6.283185307179586/48;double at=0;for(double q=2.e6;q>0;q-=4000)if(Map::lane(f.front(F(float(q*std::cos(g)-f.m.X0)),F(float(q*std::sin(g)-f.m.Y0)),F(1000.f)))>0){at=q;break;}const D u=f.m.e1*std::cos(g)+f.m.e2*std::sin(g);std::fprintf(stderr,"ICEFRONT side %.0f %.6f %.6f %.6f %.0f\n",axis.scalar(f.m.pole),u.x,u.y,u.z,at);}}
    }
};
// For walking and flying: what the ice adds to the land at a point, by the same field that is drawn. x, y, z in metres from the middle of the world, land in metres over
// the water, solar as ephemeris::solarTime. 0 where there is no ice, on other worlds and with the switch off. Gaps under .7 m count as ice.
inline double height(int body,double x,double y,double z,double land,double solar){
    if(body!=0||!on())return 0;const D at{x,y,z},axis{ephemeris::polar.x,ephemeris::polar.y,ephemeris::polar.z};Map m;m.init(at,double(world[0].radius)*1.e6+Datum,axis,at.scalar(axis)<0?-1.:1.);
    if(!m.valid||std::hypot(m.X0,m.Y0)>1.02*m.edge)return 0;const Field f(m);const F c=f.iced(F(0),F(0),season::waterField(V(m.n_),F(0),solar).seaIce);Ice q=f.at(F(0),F(0),c,F(.02f),true,Field::Heights);if(Map::lane(q.cover)<.5f)q=f.at(F(0),F(0),c,F(.7f),true,Field::Heights);      // the ice as it is drawn at one's feet; over a crack, the ice round it
    const double high=Map::lane(q.high),cover=Map::lane(q.cover);if(cover<.35||high<=land||(land>2.6&&high<8))return 0;return high-std::max(land,0.);
}
inline F today(const View& v,const Field& f,V d,F t){const Map& m=f.m;      // share of ice the sea's temperature gives here
    const V up=norm(V(m.n_)*float(m.l)+d*t);F h,x,y;m.at(d,t,h,x,y);return f.iced(x,y,season::waterField(up,F(0),v.clock).seaIce);
}
}
