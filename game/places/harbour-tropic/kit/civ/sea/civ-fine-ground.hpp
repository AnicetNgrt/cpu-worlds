// civ-fine-ground.hpp   THE CLOSE SCALES OF ALL GROUNDS, from about 8 cm down to 1 mm: tufts and blades of grass, crumbs, grains and small stones that catch light.
// A material paints its own large pattern as before and asks here for what lies below it. Every part fades to its own mean before it is finer than a pixel
// (keep), so nothing jumps while zooming, the mean brightness stays, and a coarse pixel costs one comparison.
// a, b: place on the ground in its own metres; px: pixel size there in metres; seed: this piece of ground.
#pragma once
#include <algorithm>
#include <cmath>
namespace peri_fine {
enum Kind {Grass,Soil,Stone,Granite,Render,Fired};
// tone: factor on the colour of the ground, mean 1; da, db: slope of the surface along a and b. Real stones (Soil only) are NOT made of the ground: stone is their share of this pixel, stoneColour their own
// albedo, stoneRough their roughness. Use paint(): colour = colour*tone*(1-stone) + stoneColour*stone. Every other kind leaves stone at 0.
struct Fine {double tone=1,da=0,db=0,stone=0,stoneColour[3]={0,0,0},stoneRough=.8,film=0;};
// film: how much of the stone is covered by the ground's own colour (0 to 1): earth sticks to a stone that lies in it, so in dark earth the same rock looks darker. The film is as thick on a small stone as on a large one, so it hides more of the small one.
inline void paint(const Fine& f,double& r,double& g,double& b,double& rough){if(!(f.stone>0)){r*=f.tone;g*=f.tone;b*=f.tone;return;}const double soil[3]={r,g,b};double* to[3]={&r,&g,&b};for(int m=0;m<3;++m)*to[m]=soil[m]*f.tone*(1-f.stone)+(f.stoneColour[m]*(1-f.film)+soil[m]*f.film)*f.stone;const double own=f.stoneRough+(.95-f.stoneRough)*f.film;rough=rough*(1-f.stone)+own*f.stone;}
inline int whole(double x){return int(static_cast<long long>(std::floor(x)));}      // wraps far out instead of overflowing
inline double rnd(int a,int b,unsigned c){unsigned h=unsigned(a)*0x9e3779b1u^unsigned(b)*0x85ebca6bu^c*0xc2b2ae35u;h^=h>>15;h*=0x2c1b3c6du;h^=h>>12;h*=0x297a2d39u;h^=h>>15;return h/4294967296.;}
inline double soft(double x){x=std::clamp(x,0.,1.);return x*x*(3-2*x);}
inline double keep(double size,double px){return soft(1.5-2*px/size);}      // as civ::skin::keep: 1 visible, 0 only its mean
// Smooth noise around 0 with its slope.
struct Wave {double v,x,y;};
inline Wave wave(double x,double y,unsigned k){
    const double fx=std::floor(x),fy=std::floor(y);const int i=whole(fx),j=whole(fy);const double p=x-fx,q=y-fy,u=p*p*(3-2*p),v=q*q*(3-2*q),du=6*p*(1-p),dv=6*q*(1-q);
    const double a=rnd(i,j,k),b=rnd(i+1,j,k),c=rnd(i,j+1,k),d=rnd(i+1,j+1,k),m=a-b-c+d;return {a+(b-a)*u+(c-a)*v+m*u*v-.5,du*(b-a+m*v),dv*(c-a+m*u)};
}
// One layer of crumbs or clods: lumps of the ground itself, at most one in each cell, wholly inside it. What is finer lies on them too: they only lift and tint it. tall: height as a share of the radius.
inline void crumbs(Fine& f,double a,double b,double cell,double share,double tall,double k,double px,unsigned seed,double low,double wide){
    const double turn=.61*(seed%11),c=std::cos(turn),s=std::sin(turn),y=(b*c-a*s)/cell,x=(a*c+b*s)/cell+rnd(whole(y),0,seed+9);const int i=whole(x),j=whole(y);if(rnd(i,j,seed)>share)return;
    const double pick=rnd(i,j,seed+1);const double r=.10+.25*pick*pick;const double R=1.40*r;const double px0=rnd(i,j,seed+2);const double py0=rnd(i,j,seed+3);const double dx=x-i-R-(1-2*R)*px0,dy=y-j-R-(1-2*R)*py0;const double flat=.55+.45*rnd(i,j,seed+4),lie=6.2832*rnd(i,j,seed+6),lc=std::cos(lie),ls=std::sin(lie),ex=(dx*lc+dy*ls)/r,ey=(dy*lc-dx*ls)/(flat*r),q0=std::sqrt(ex*ex+ey*ey);if(q0>=2)return;
    const Wave g1=wave(ex*1.1+9.1*i,ey*1.1+5.3*j,seed+7),g2=wave(ex*2.9+3.7*j,ey*2.9+7.7*i,seed+8);const double q=q0*(1+.70*g1.v+.55*g2.v);if(q>=1.25)return;
    const double on=k*std::clamp((1-q)*r*cell/std::max(px,1e-5)+.5,0.,1.),shade=k*soft((1.25-q)*4)*.24*(1-on),own=low+wide*rnd(i,j,seed+5);
    const double e=q*(1-.16*q*q*q),lift=tall*e*e*1.35/std::max(q0,.05),ux=-lift*ex-tall*(.60*g1.x+.75*g2.x),uy=(-lift*ey-tall*(.60*g1.y+.75*g2.y))/flat,hx=ux*lc-uy*ls,hy=ux*ls+uy*lc;
    f.tone*=(1-shade)*(1+on*(own-1));f.da+=on*(hx*c-hy*s);f.db+=on*(hx*s+hy*c);
}
// Soft layers from `size` down, each turned against the last so that no grid shows. w: strength of the first, less: of each next one, tilt: slope for the strength of 1.
inline void layers(Fine& f,double a,double b,double size,int n,double w,double less,double tilt,double px,unsigned seed){
    double c=1,s=0;for(int o=0;o<n;++o){const double k=keep(size,px);if(k<=0)return;const Wave q=wave((a*c+b*s)/size+3.7*o,(b*c-a*s)/size-1.9*o,seed+unsigned(o));f.tone+=k*w*q.v;const double t=k*w*tilt;f.da+=t*(q.x*c-q.y*s);f.db+=t*(q.x*s+q.y*c);size*=.45;w*=less;const double z=c*.7986-s*.6018;s=s*.7986+c*.6018;c=z;}}
// A broken stone lying in the ground: a flat or tilted top and six or seven split faces around it, edges a little worn, partly sunk, earth banked up against it. At most one in a cell and wholly inside it.
// rock: albedo of the rock of this region; each stone departs from it a little in lightness and warmth.
inline void rocks(Fine& f,double a,double b,double cell,double share,double k,double px,unsigned seed,const double* rock){
    const double turn=.61*(seed%11)+.35,c=std::cos(turn),s=std::sin(turn),y=(b*c-a*s)/cell,x=(a*c+b*s)/cell+rnd(whole(y),0,seed+9);const int i=whole(x),j=whole(y);
    const Wave crowd=wave(i*.27,j*.27,seed+10);if(rnd(i,j,seed)>share*std::max(0.,1+2.2*crowd.v))return;      // they lie in company
    const double pick=rnd(i,j,seed+1);const double r=.10+.22*pick*pick;const double R=1.45*r;const double px0=rnd(i,j,seed+2);const double py0=rnd(i,j,seed+3);const double dx=x-i-R-(1-2*R)*px0,dy=y-j-R-(1-2*R)*py0;const double q=std::sqrt(dx*dx+dy*dy)/r;if(q>=1.45)return;
    const double lie=6.2832*rnd(i,j,seed+6),lc=std::cos(lie),ls=std::sin(lie);const double flat=.62+.38*rnd(i,j,seed+4);const double ex=(dx*lc+dy*ls)/r,ey=(dy*lc-dx*ls)/(r*flat);      // radius 1 from here on
    const int n=6+(rnd(i,j,seed+5)>.5);const double t0=6.2832*rnd(i,j,seed+7);const double tx=.34*(rnd(i,j,seed+11)-.5);const double ty=.34*(rnd(i,j,seed+12)-.5);const double top=.34+.26*rnd(i,j,seed+13);
    double low=top+tx*ex+ty*ey,next=9,gx=tx,gy=ty,hx=0,hy=0,rim=9;
    for(int m=0;m<n;++m){const unsigned z=seed+20u+4u*unsigned(m);const double t=t0+(m+.62*(rnd(i,j,z)-.5))*6.2832/n;const double far=.78+.20*rnd(i,j,z+1);const double steep=.55+1.35*rnd(i,j,z+2);const double ux=std::cos(t),uy=std::sin(t),in=far-ux*ex-uy*ey,h=steep*in;rim=std::min(rim,in);
        if(h<low){next=low;hx=gx;hy=gy;low=h;gx=-steep*ux;gy=-steep*uy;}else if(h<next){next=h;hx=-steep*ux;hy=-steep*uy;}}
    const double worn=.5*soft(1-(next-low)/.085);gx+=(hx-gx)*worn;gy+=(hy-gy)*worn;      // worn edge between two faces
    const Wave g1=wave(ex*2.1+9.1*i,ey*2.1+5.3*j,seed+14),g2=wave(ex*6.3+3.7*j,ey*6.3+7.7*i,seed+15);
    const double deep=rnd(i,j,seed+19);const double sunk=.06+.22*deep*deep+(.16+.16*deep)*g1.v+.09*g2.v,steepest=std::max(.5,std::sqrt(gx*gx+gy*gy)),out=(low-sunk)/steepest;      // distance to the earth line, in radii
    const double on=k*std::clamp(out*r*cell/std::max(px,1e-5)+.5,0.,1.);
    // The earth beside it: a thin dark line at the contact, fading outwards, and a low bank rising to the stone.
    const double away=std::max(0.,-out),line=k*soft(1-away/.10)*.42+k*soft(1-away/.36)*.16,bank=k*soft(1-away/.36)*.30,qe=std::max(q,1e-3);f.tone*=1-line;
    double sx=gx*.9+.16*g1.x+.22*g2.x,sy=(gy*.9+.16*g1.y+.22*g2.y)/flat;const double wx=sx*lc-sy*ls,wy=sx*ls+sy*lc;const double nx=-bank*dx/(r*qe),ny=-bank*dy/(r*qe);
    const double Hx=(f.da*c+f.db*s+nx)*(1-on)+on*wx,Hy=(f.db*c-f.da*s+ny)*(1-on)+on*wy;f.da=Hx*c-Hy*s;f.db=Hx*s+Hy*c;
    if(on<=0)return;const double light=.72+.60*rnd(i,j,seed+16)*rnd(i,j,seed+21000);const double warm=.16*(rnd(i,j,seed+17)-.5);const double fine=wave(ex*17,ey*17,seed+22000).v,grain=1+.26*g1.v+.34*g2.v+.30*fine,dust=soft(1-out/.34)*(.55+.9*g2.v),own=light*grain;const double rough=.62+.26*rnd(i,j,seed+18);
    const double all=f.stone+on*(1-f.stone),w=all>0?on/all:0;const double tint[3]={own*(1+warm),own,own*(1-warm)};for(int m=0;m<3;++m)f.stoneColour[m]+=w*(rock[m]*tint[m]-f.stoneColour[m]);f.stoneRough+=w*(rough-f.stoneRough);{const double held=rnd(i,j,seed+23000);const double film=std::clamp(.52+.30*held+.30*std::clamp(dust,0.,1.)+.26*soft(1-r*cell/.022)-.38*soft((out-.18)/.40)*(.5+.5*soft(low/top))+.35*g1.v,.30,.94);f.film+=w*(film-f.film);}f.stone=all*(1-.45*k*std::clamp(dust,0.,1.));
}
constexpr double ROCK[3]={.150,.137,.119};      // where nobody names the rock of the region
inline Fine soil(double a,double b,double px,unsigned seed,const double* rock=ROCK,double picked=0){
    Fine f;const double k0=keep(.080,px);if(k0<=0)return f;
    layers(f,a,b,.080,6,.40,.82,.50,px,seed);
    if(const double k=keep(.0030,px);k>0)crumbs(f,a,b,.0042,.62,.60,k,px,seed+31,.92,.32);      // grains of earth
    if(const double k=keep(.0080,px);k>0)crumbs(f,a,b,.0125,.50,.45,k,px,seed+41,.93,.26);      // crumbs
    if(const double k=keep(.0150,px);k>0)crumbs(f,a,b,.0360,.30,.36,k,px,seed+47,.94,.22);      // clods
    if(const double k=keep(.0060,px);k>0)rocks(f,a,b,.0260,.045,k,px,seed+53,rock);      // gravel, seldom
    if(const double k=keep(.0200,px);k>0)rocks(f,a,b,.0900,.075*(1-.60*picked),k,px,seed+97,rock);      // stones of 2 to 6 cm
    if(const double k=picked<1?keep(.0500,px):0;k>0)rocks(f,a,b,.2300,.060*(1-picked),k,px,seed+151,rock);      // stones of 5 to 14 cm
    return f;
}
constexpr double GRANITE=.9863;      // mean of the crystals: .17*.46+.35*.91+.48*1.23, seams left to the test
inline Fine stone(double a,double b,double px,unsigned seed){
    Fine f;if(keep(.040,px)<=0)return f;layers(f,a,b,.040,6,.21,.90,.60,px,seed);return f;
}
// Hard grain for walls: sand that stands out, a pore where a grain fell out or air sat. One grain in a cell, cheap: no outline, only a bump or dent seen in the light. Pores lie in
// company, most are shallow, few are deep, none is a round hole.
inline void sand(Fine& f,double a,double b,double cell,double share,double pores,double tall,double w,double px,unsigned seed){
    const double k=keep(cell*.8,px);if(k<=0)return;const double c=std::cos(.7*(seed%9)),s=std::sin(.7*(seed%9)),bx=(a*c+b*s)/cell,by=(b*c-a*s)/cell;const Wave w1=wave(bx*.31,by*.31,seed+7),w2=wave(bx*.31+5.3,by*.31+8.1,seed+8);      // the cells lie bent and each row is moved by its own amount: no line of grains runs through
    const double y=by+1.5*w1.v,x=bx+1.5*w2.v+rnd(whole(y),0,seed+9);const int i=whole(x),j=whole(y);const double m=rnd(i,j,seed),mean=w*(.0724*share-.0243*pores);double tone=0;
    if(m<share+pores){const bool hole=m>=share;const double r=.17+.25*rnd(i,j,seed+1),dx=x-i-r-(1-2*r)*rnd(i,j,seed+2),dy=y-j-r-(1-2*r)*rnd(i,j,seed+3),flat=hole?.55+.45*rnd(i,j,seed+4):1.,q=(dx*dx+dy*dy/(flat*flat))/(r*r);if(q<1){double deep=1;if(hole){deep=rnd(i,j,seed+5);deep*=deep*soft(.5+2.2*wave(i*.16,j*.16,seed+6).v);}const double on=(1-q)*(1-q),g=(hole?-1.5*deep:1)*tall*k*4*(1-q);tone=hole?-1.95*deep*on:.75*on;f.da-=g*(dx*c-dy*s)/r;f.db-=g*(dx*s+dy*c)/r;}}
    f.tone+=k*(w*tone-mean);
}
inline Fine render(double a,double b,double px,unsigned seed){      // plaster and cast concrete: soft clouds and strokes of the float, sharp sand, a few pores
    Fine f;if(keep(.040,px)<=0)return f;layers(f,a,b,.040,4,.16,.80,.60,px,seed);
    for(int o=0;o<2;++o){const double thin=o?.0026:.0060,k=keep(thin,px);if(k<=0)break;const double c=o?.8253:.9553,s=o?-.5646:.2955;const Wave bow=wave(a/.11+o,b/.11,seed+11);const double x=(a*c+b*s)/(o?.055:.090),y=(b*c-a*s+.016*bow.v)/thin,w=k*(o?.13:.15);const Wave q=wave(x,y,seed+12+unsigned(o));f.tone+=w*q.v;f.da-=w*.8*q.y*s;f.db+=w*.8*q.y*c;}      // strokes of the float
    sand(f,a,b,.0030,.62,.05,.42,.40,px,seed+21);sand(f,a,b,.0014,.70,.04,.34,.34,px,seed+31);sand(f,a,b,.0170,.0,.20,.38,.36,px,seed+41);return f;}
inline Fine fired(double a,double b,double px,unsigned seed){      // brick: its own drag marks and holes stay; only the grain below them
    Fine f;if(keep(.040,px)<=0)return f;layers(f,a,b,.018,3,.14,.85,.50,px,seed);sand(f,a,b,.0040,.20,.05,.36,.34,px,seed+21);sand(f,a,b,.0017,.55,.08,.32,.38,px,seed+31);return f;}
// Granite: a pavement of crystals 3 to 8 mm wide, each of one mineral: pale feldspar, grey quartz, black mica. The nearest seed owns the point; seeds lie anywhere in their cells, so no grid shows.
inline Fine granite(double a,double b,double px,unsigned seed){
    Fine f;if(keep(.040,px)<=0)return f;layers(f,a,b,.040,2,.22,.80,.50,px,seed);
    constexpr double CELL=.0052;const double k=keep(CELL,px);if(k<=0)return f;const Wave bend=wave(a/.006,b/.006,seed+61);const double x=a/CELL+.35*bend.v,y=b/CELL+.35*bend.x*.4;const int i=whole(x),j=whole(y);double one=9,two=9;int I=0,J=0;
    for(int v=-1;v<2;++v)for(int u=-1;u<2;++u){const double dx=i+u+rnd(i+u,j+v,seed+62)-x,dy=j+v+rnd(i+u,j+v,seed+63)-y,d=dx*dx+dy*dy;if(d<one){two=one;one=d;I=i+u;J=j+v;}else two=std::min(two,d);}
    const double m=rnd(I,J,seed+64),own=rnd(I,J,seed+65),t=m<.17?.36+.20*own:m<.52?.82+.18*own:1.10+.26*own,edge=1-soft((std::sqrt(two)-std::sqrt(one))*CELL/.0004),hair=.10*keep(.0012,px);      // the seam between two crystals is a hair's breadth darker
    f.tone+=k*(t*(1-hair*edge)/(1-.087*hair)/GRANITE-1);f.da+=k*.22*(rnd(I,J,seed+66)-.5);f.db+=k*.22*(rnd(I,J,seed+67)-.5);layers(f,a,b,.0018,2,.12,.8,.4,px,seed+68);return f;
}
// Grass: tufts of some 8 cm, and from some 4 mm a pixel on single blades. The uppermost blade is seen.
constexpr double BLADES=.688;      // mean of the blade picture, from test-ground.cpp
inline Fine grass(double a,double b,double px,unsigned seed){
    Fine f;const double k0=keep(.080,px);if(k0<=0)return f;
    const Wave w1=wave(a/.23,b/.23,seed+71),w2=wave(a/.23+9.1,b/.23+4.7,seed+72);const double x=a+.055*w1.v,y=b+.055*w2.v;
    double size=.080,w=.46;for(int o=0;o<3;++o){const double k=keep(size,px);if(k<=0)break;const Wave n=wave(x/size+3.7*o,y/size-1.9*o,seed+unsigned(o));f.tone+=k*w*n.v;f.da+=k*.35*n.x;f.db+=k*.35*n.y;size*=.45;w*=.80;}
    const double k=keep(.0075,px);if(k<=0)return f;
    // Seven layers of tufts. A tuft fills at most one cell of its layer, so one cell is asked for each layer. Its blades fan out from one root and lie over to one side, neighbours roughly the same way; each has its own heading, length, bend and tone.
    static const double way[7][2]={{.9553,.2955},{-.4161,.9093},{.1700,-.9854},{-.9422,-.3350},{.6216,-.7833},{-.7539,.6570},{.3624,.9320}},wide[7]={.056,.044,.050,.037,.053,.040,.047};
    const double lie=9*w1.v,Lx=std::cos(lie),Ly=std::sin(lie);double open=1,tone=0,da=0,db=0;
    for(int l=0;l<7&&open>.02;++l){
        const double c=way[l][0],s=way[l][1],X=(x*c+y*s)/wide[l]+.37*l,Y=(y*c-x*s)/wide[l]+.71*l;const int i=whole(X),j=whole(Y);const unsigned q=seed+90+16u*unsigned(l);
        const double e=1.9*(rnd(i,j,q+6)-.5),ec=1-.5*e*e*(1-e*e/12),es=e*(1-e*e/6),lx=(Lx*c+Ly*s)*ec-(Ly*c-Lx*s)*es,ly=(Ly*c-Lx*s)*ec+(Lx*c+Ly*s)*es;      // the way this tuft lies, in the layer's own axes
        const double dx=X-std::floor(X)-.5+.20*lx-.08*(rnd(i,j,q)-.5),dy=Y-std::floor(Y)-.5+.20*ly-.08*(rnd(i,j,q+1)-.5),r2=dx*dx+dy*dy;if(r2>.65*.65)continue;
        const double r=std::sqrt(r2),ux=dx/std::max(r,1e-6),uy=dy/std::max(r,1e-6),reach=.44+.20*(ux*lx+uy*ly);if(r>=reach)continue;
        const double n=9+std::floor(6*rnd(i,j,q+3)),at=(std::atan2(dy,dx)/6.283185307179586+.5+.5*(rnd(i,j,q+2)-.5)*r)*n+rnd(i,j,q+4);const int blade=((whole(at)%int(n))+int(n))%int(n);const unsigned own_=q+5+unsigned(blade)*131u;
        const double len=reach*(.45+.55*rnd(i,j,own_)),t=r/len;if(t>=1)continue;
        const double off=(at-std::floor(at)-.5-.36*(rnd(i,j,own_+1)-.5)-.56*(rnd(i,j,own_+4)-.5)*t*t)/n*6.283185307179586,d=r*wide[l]*std::sin(std::clamp(off,-1.5,1.5)),half=.0019*(.60+.80*rnd(i,j,own_+2))*std::sqrt(1-t),p=.5*std::max(px,1e-5),on=open*std::clamp((std::min(d+half,p)-std::max(d-half,-p))/(2*p),0.,1.);if(on<=0)continue;
        const double own=(.66+.62*t)*(.76+.48*rnd(i,j,own_+3))*(1-.05*l)*(1-.12*soft(1-std::abs(d)/std::max(.0005,.6*px))),lean=std::clamp(d/std::max(half,1e-4),-1.,1.)*.34,rise=.24*(1-1.6*t),hx=-rise*ux+lean*uy,hy=-rise*uy-lean*ux;      // up from the root, over, and down to the tip
        tone+=on*own;da+=on*(hx*c-hy*s);db+=on*(hx*s+hy*c);open-=on;
    }
    tone+=open*.46;f.tone+=k*(tone/BLADES-1);f.da=f.da*(1-.5*k)+k*da;f.db=f.db*(1-.5*k)+k*db;return f;
}
// rock: albedo of the region's rock, for the stones in Soil; may be left out. picked: 0 wild ground, 1 ground that people dig and plant, where the large stones have been picked out.
inline Fine ground(Kind kind,double a,double b,double px,unsigned seed,const double* rock=ROCK,double picked=0){
    if(px>=.060)return {};Fine f=kind==Grass?grass(a,b,px,seed):kind==Soil?soil(a,b,px,seed,rock,picked):kind==Granite?granite(a,b,px,seed):kind==Render?render(a,b,px,seed):kind==Fired?fired(a,b,px,seed):stone(a,b,px,seed);f.tone=std::clamp(f.tone,.15,2.2);return f;
}
}
