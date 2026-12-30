#pragma once
// Paving of ways: natural slabs of mixed sizes, joints with soil and moss, a trodden path, broken and replaced slabs, gutter along a wall,
// edge stones along a parapet. Like wall.hpp: one height in metres plus a colour; tilt, relief shadow and lost gloss come from the height.
// No plants in here beyond moss: tufts() names the places in the joints where Codex's small plants may stand.
#include "wall.hpp"
namespace civ::way {
using namespace wall::part;
using wall::sq_;using wall::Look;
enum Side {Open,House,Parapet,Flush};                                  // what stands along this side: nothing, a wall (gutter), a parapet (edge stones)
struct Ground {
    double half=1.5;Side left=House,right=Parapet;               // half width; left: negative x
    double shade=.5,water=0,use=.6;                              // shade as wall::shaded, but for the ground; rain now; how much is walked here, 0..1
    unsigned seed=0;                                             // the same for one whole way
    const struct Means* far=nullptr;                             // stored means for wide pixels, see wall::Means
    bool stairs=false;                                           // treads: no gutter, no edge stones, worn towards the front edge
    double sunk=0,cut=0,cap=0;int step=0;double mid=0,going=.4,front=1,drop=.17;bool level=false;           // stairs of blocks: number of the tread from 1 (0: paving as ever), its middle along the way, depth, side of the front edge, height of the riser
};
struct Slab_ {double d=1,w=.6,h=.5,u=0,v=0;int i=0,j=0,zone=0;double g=.012;};     // d: distance to the nearest joint's middle, u,v: from the slab's middle, zone: 0 slabs, 1 gutter, 2 edge stones; g: joint width
struct Way {
    Ground q;double px,age,wet;P stone;
    static constexpr double gutter=.30,kerb=.34;
    double rim(Side s)const{return q.stairs||s==Open||s==Flush||q.half<.75?0:s==House?gutter:kerb;}
    // One row of long blocks per step. The posts move on by .382 of a block from step to step, so neighbours never share a joint and no pattern returns.
    Slab_ block(double s,double x)const{
        Slab_ r;const double W=.86+.24*rnd(int(q.seed%997),3,61),turn=q.step*.381966+rnd(int(q.seed%997),4,61),shift=turn-std::floor(turn),least=std::min(.26,q.half*.6);
        const auto post=[&](int i){return (i+.20*(rnd(i,q.step,q.seed%97+62)-.5)-shift)*W-q.half;};
        int i=int(std::floor((x+q.half)/W+shift));if(x<post(i))--i;else if(x>=post(i+1))++i;
        double lo=post(i),hi=post(i+1);if(hi<-q.half+least){++i;lo=-9e3;hi=post(i+1);}else if(lo>q.half-least){--i;hi=9e3;lo=post(i);}
        const bool first=lo<-q.half+least,last=hi>q.half-least;if(first)lo=-q.half;if(last)hi=q.half;
        const double wob=.005*(noise(s/.09,x/.09,q.seed%61+1)-.5)*keep(.18,px),back=q.going/2+(s-q.mid)*q.front-.03;      // the last 3 cm lie under the next step
        r.i=i;r.j=q.step;r.w=hi-lo;r.h=q.going;r.u=x-(lo+hi)/2;r.v=s-q.mid;r.g=.006+.009*sq_(rnd(i,q.step,17));r.d=std::min({first?9.:x-lo,last?9.:hi-x,std::max(0.,back-(q.level?.016*noise(x/.12,q.step*2.3,q.seed%61+71)*keep(.05,px):0))+.002})+wob;return r;
    }
    double nose(double s)const{return std::max(0.,q.going/2-(s-q.mid)*q.front);}      // metres behind the front edge
    // Worn round, more where feet go, with a few chips. e: metres from the edge, on the tread or down the riser.
    double rounding(double e,double x,double tread)const{const double on=keep(.035,px);if(on<=0)return 0;const double chip=soft((noise(x/.055,q.step*3.7,q.seed%97+63)-.66)*7),R=.006+.026*tread*tread+.018*chip;return e>=R?0:on*(R-std::sqrt(std::max(0.,R*R-(R-e)*(R-e))));}
    // The bend of a cap stone. cut: how far its slope goes back, cap: its height. behind: metres behind the slope's upper corner; down: metres below the tread, on the slope.
    double halfway()const{return std::tan(.5*std::atan2(q.cap,q.cut));}
    double bendTop(double behind,double x,double tread)const{const double on=keep(.035,px);if(on<=0)return 0;const double B=.010+.022*tread+.012*noise(x/.23,q.step*3.7,q.seed%97+63),u=std::max(0.,1-std::max(0.,behind)/B);return on*halfway()*B/3*u*u*u;}
    double bendFront(double down)const{const double on=keep(.035,px),y=std::clamp(down/q.cap,0.,1.);return on*q.cap/3*(halfway()*(1-y)*(1-y)*(1-y)+q.cut/q.cap*y*y*y);}
    // The riser is the front of the same block: same joints, same stone, dressed with a chisel. down: metres below the tread.
    double front(double down,double x)const{
        const double s=q.mid+q.front*(q.going/2-.06);const Slab_ c=block(s,x);const double k=keep(.4,px),tread=path(s,x);
        const double h=k*(.006*(rnd(c.i,c.j,64)-.5)+.012*(rnd(c.i,c.j,65)-.5)*c.u)+.0030*(noise(down/.07,x/.09,int(66+unsigned(c.i&7)))-.5)*keep(.08,px)+.0014*(noise(down/.010,x/.011,67)-.5)*keep(.020,px)+.0007*(noise((.8*x+down)/.045,(down-.8*x)/.012,int(69+unsigned(c.i&7)))-.5)*keep(.024,px),face=soft((c.d-c.g/2)/.005);
        return h*face-(1-face)*.007*keep(.03,px)-(q.cut>0?bendFront(down):q.sunk>0?0.:rounding(std::max(0.,down),x,tread));
    }
    Look frontLook(double down,double x)const{
        const double s=q.mid+q.front*(q.going/2-.06);const Slab_ c=block(s,x);Way m=*this;m.q.shade=std::min(1.,q.shade+.15);Look l=m.look(s-q.front*std::min(std::max(0.,down),std::max(0.,q.going-.10)),x);const double tread=path(s,x),k=keep(.17,px);
        const double foot=soft(1-(q.drop-down)/.05)*k+.18*(1-k),top=std::exp(-std::max(0.,down)/.02)*tread*k,d=noise(x/.35,down/.8+q.step,68);
        l.c=mix(l.c,P{.250,.250,.240}*(l.c.x+l.c.y+l.c.z)*1.35,.55*(q.cut>0?soft(.2+std::max(0.,down)/.055):1.))*(1+.20*(noise(down/.010,x/.011,67)-.5)*keep(.020,px)+.12*(noise(down/.11,x/.16,int(70+unsigned(c.i&7)))-.5)*keep(.2,px))*(.90+.12*top);l.c=mix(l.c,stone*.38,foot*(.35+.4*d)*(1-.4*tread));l.c=l.c*(1+.42*keep(.10,px)*std::exp(-sq_(std::max(0.,down)/.030))*(.50+.50*tread)*(.60+.75*noise(x/.17,q.step*4.1,q.seed%61+75)));l.rough=std::max(l.rough,.80-.2*top);return l;
    }
    Slab_ find(double s,double x)const{
        if(q.step)return block(s,x);
        Slab_ r;const double lo=-q.half+rim(q.left),hi=q.half-rim(q.right),wob=.006*(noise(s/.09,x/.09,q.seed%61+1)-.5)*keep(.18,px);
        const bool l=x<lo,h=x>hi;
        if(l||h){                                                // one row of long stones along the way
            const Side side=l?q.left:q.right;r.zone=side==House?1:2;const double W=side==House?.72:.95;const Piece p=course(s,0,W,1,.34,0,q.seed%97+(l?11:12));r.i=p.i;r.j=l?-900:900;r.w=p.w;r.h=l?rim(q.left):rim(q.right);r.u=p.u-p.w/2;
            r.v=l?x-(lo-r.h/2):x-(hi+r.h/2);r.d=std::min(std::abs(p.du),l?lo-x:x-hi)+wob;r.g=.010+.008*rnd(r.i,r.j,2);return r;
        }
        // Bands across the way, each its own depth and its own widths; some stones are two small ones instead.
        const double bx=.075*(noise(s/.62,x/.95,q.seed%43+52)-.5),bs=.085*(noise(s/.95,x/.70,q.seed%43+53)-.5),least=std::min(.17,(hi-lo)/4),xc=std::clamp(x,lo+least,hi-least);
        const Piece p=course(xc+bx,s+bs,.66,.50,.44,.37,q.seed%97+13);r.i=p.i;r.j=p.j;r.h=p.h;double left=p.u+x-xc,right=p.w-p.u-x+xc;if(x-left<lo+least)left=x-lo;if(x+right>hi-least)right=hi-x;r.w=left+right;double u=left,v=p.v,du=std::min(left,right),dv=std::min(p.v,p.h-p.v);
        const double t=rnd(p.i,p.j,q.seed%89+14);
        if(t<.24&&r.w>.5){const double all=r.w,c=all*(.4+.2*rnd(p.i,p.j,15));if(u<c){r.w=c;du=std::min(du,c-u);}else{r.i+=5000;u-=c;r.w=all-c;du=std::min(du,u);}}
        else if(t>.80&&p.h>.42){const double c=p.h*(.4+.2*rnd(p.i,p.j,16));if(v<c){r.h=c;dv=std::min(dv,c-v);}else{r.j+=5000;v-=c;r.h=p.h-c;dv=std::min(dv,v);}}
        r.u=u-r.w/2;r.v=v-r.h/2;const double edge=std::min(rim(q.left)>0?x-lo:9.,rim(q.right)>0?hi-x:9.);const double k=.03,m=std::min(du,dv),n=std::max(du,dv);r.d=std::min(edge,m-(n<k?sq_(k-n)/(4*k)*1.2:0))+wob;       // corners a little rounded
        r.g=.009+.016*sq_(rnd(p.j,p.i,17));return r;
    }
    // Where feet go: along the middle, drifting; on stairs the whole front edge.
    double path(double s,double x)const{const double m=.30*q.half*(noise(s/5.5,3.1,q.seed%53+18)-.5),w=std::max(.35,.42*q.half),t=(x-m)/w;const double drift=.75+.5*(noise(s/1.7,x/.8,19)*keep(1.6,px)+.5*(1-keep(1.6,px)));const double all=q.use*1.25*std::exp(-t*t)*drift;if(!q.step)return std::min(1.,all);const double near_=keep(.2,px);return std::min(1.,all*(.70+.55*(near_*std::exp(-nose(s)/.10)+(1-near_)*.10/q.going)));}
    int fate(const Slab_& c)const{const double r=rnd(c.i,c.j,q.seed%83+20);return c.zone==1||(q.step&&(r<.10+.10*age?r>.05:r>=.17+.12*age))?0:r<.10+.10*age?1:r<.17+.12*age?2:r<.185+.13*age?3:0;}      // 1 broken across, 2 replaced by a newer stone, 3 gone and filled with small setts
    double crack(const Slab_& c)const{const double a=.4+2.3*rnd(c.i,c.j,21),o=.16*std::min(c.w,c.h)*(rnd(c.i,c.j,22)-.5);return c.u*std::cos(a)+c.v*std::sin(a)-o+.03*(noise(c.u/.12,c.v/.12,c.i&63)-.5);}
    double lost(const Slab_& c)const{const double a=rnd(c.i,c.j,54),b=rnd(c.i,c.j,55);if(a>.6)return 1;return c.w/2-c.u*(a<.3?1:-1)+c.h/2-c.v*(b<.5?1:-1)-.07-.10*rnd(c.i,c.j,32)+.04*(noise(c.u/.05,c.v/.05,56)-.5);}
    // Moss and soil stand in the joints: more in shade and damp, trodden out in the path.
    double green(double s,double x,double tread)const{const double k=fade(.2,2.4,px),k2=fade(.03,.4,px),n=noise(s/.8,x/.8,23)*k*.6+.3*(1-k)+.8*k2*grain(s,x,.16,5,.0,24);return share(n+.55*q.shade+.45*wet-.50-.75*tread,1/2.4,wall::part::gone_(.6,k),wall::part::gone_(.51,k2));}
    double height(double s,double x)const{
        const Slab_ c=find(s,x);const double k=keep(std::min(c.w,c.h),px),tread=path(s,x),r=rnd(c.i,c.j,25)-.5;const int f=fate(c);const double calm=1-.65*tread;
        double h=k*(.0080*r+.010*(rnd(c.i,c.j,26)-.5)*c.u+.010*(rnd(c.j,c.i,27)-.5)*c.v);                                                                    // laid by hand: up to 1 cm between neighbours, none quite level
        h+=calm*(.0060*grain(s,x,.30,4,px,28+unsigned(c.i&7))+.0016*grain(s,x,.03,3,px,29))-.007*tread*(1-.6*sq_(2*c.u/c.w));                                         // cleft face, smoothed and hollowed by feet
        if(c.zone==1){const double t=std::clamp(2*c.v/c.h,-1.,1.);h=.45*h-.034*(1-t*t);}                                                                       // the gutter is a hollow stone
        if(c.zone==2)h+=.006;
        double d=c.d,g=c.g;
        if(f==1){const double z=crack(c);h+=k*(z>0?.0045:-.0035)*rnd(c.i,c.j,30)+k*.02*z*(rnd(c.i,c.j,31)-.5);d=std::min(d,std::abs(z)+.004);d=std::min(d,lost(c));}       // broken, one corner lost
        if(f==3){const Piece t=course(x,s,.095,.092,.22,.5,q.seed%79+33);const double e=std::min(std::abs(t.du),std::abs(t.dv));h=-.006+.006*(rnd(t.i,t.j,34)-.5)*keep(.09,px);d=std::min(d,e);h+=.004*(1-std::exp(-e/.02))*keep(.09,px);}
        const double lip=.004+.010*tread,face=soft((d-g/2)/lip),moss=green(s,x,tread),fill=-(.006+.008*rnd(c.j,c.i,35))-.004*tread+moss*(.007+.004*(noise(s/.018,x/.018,36)-.5)*keep(.036,px));       // edges round off where people walk
        if(q.step)return h*face+(1-face)*(fill+.3*h)-(q.cut>0?bendTop(nose(s)-q.cut+.0045,x,tread):rounding(nose(s),x,tread));
        return h*face+(1-face)*(fill+.3*h);
    }
    double inner(double s)const{return std::max(0.,q.going/2+(s-q.mid)*q.front-.03);}      // metres before the foot of the next riser
    double patches(double s,double x)const{const double a=keep(.10,px),b=keep(.03,px);return a*soft((noise(x/.11+s/.17,s/.13-x/.19,q.seed%61+73)+.35*b*(noise(x/.026,s/.026,74)-.5)-.47)*7)+(1-a)*.45;}
    Look look(double s,double x)const{
        const Slab_ c=find(s,x);const double k=keep(.4,px),tread=path(s,x),r=rnd(c.i,c.j,37)-.5,t=rnd(c.j,c.i,38)-.5;const int f=fate(c);
        const P grey{.255,.250,.235},base=mix(stone,grey,.58);P p=base*(1+.30*r*k);p=P{p.x*(1+.09*t*k),p.y,p.z*(1-.12*t*k)};
        p=p*(1+.45*grain(s,x,.26,6,px,39+unsigned(c.i&7))+.30*(noise(s/.005,x/.005,40)-.5)*keep(.01,px));
        const double newer=f==2?1:0;p=mix(p,mix(stone,{.40,.385,.35},.5)*(1+.2*grain(s,x,.2,4,px,41)),.75*(newer*k+.10*(1-k)));
        double d=c.d;if(f==1){d=std::min(d,std::abs(crack(c))+.0035);d=std::min(d,lost(c));}
        double joint=wall::part::line_(d,c.g,px);if(d<0)joint=1;
        if(f==3){const Piece z=course(x,s,.095,.092,.22,.5,q.seed%79+33);p=mix(p,grey*(.75+.7*rnd(z.i,z.j,42)),k*.8);joint=std::max(joint,seam(z,.010,px));}
        const double mean=.085+.02*age;joint=k*joint+(1-k)*mean;const double moss=green(s,x,tread)*(q.step?.65*patches(s,x):1),rub=(1-newer*k)*tread;
        p=mix(p*.95,p*1.17,rub);                                                                                                                                  // feet keep it clean and pale
        p=mix(p,mix(stone*.55,{.12,.10,.075},.4),(1-tread)*(.16+.20*(noise(s/1.1,x/.5,43)*keep(1,px)+.5*(1-keep(1,px))))*(c.zone==1?1.8:1));                    // dirt stays at the sides and in the gutter
        const double lichen=soft((noise(s/.06,x/.06,44)*.55+noise(s/.5,x/.5,45)*.6-.80)*7)*keep(.1,px)+.05*(1-keep(.1,px));p=mix(p,{.36,.37,.31},.45*lichen*(1-tread)*(1-newer*k));
        const Mark spill=mark(s,x,4.6,2.3,.35*q.use,.05,.24,.9,px,q.seed%71+46);p=p*(1-.30*spill.in);
        const P soil=mix(stone*.42,{.075,.06,.042},.5)*(1+.5*grain(s,x,.02,3,px,47)),mossC=P{.070,.095,.030}*(1+.7*grain(s,x,.03,3,px,48));p=mix(p,mix(soil,mossC,moss),joint);
        const double film=soft((moss-.66)*2.4)*(1-tread)*.20;p=mix(p,mossC*1.3,film*(1-joint));                                                                      // and creeps over the stone where nobody walks
        if(q.step){
            const double near_=keep(.10,px),e=std::max(0.,nose(s)-.007-.022*std::min(1.,tread)),pale=near_*std::exp(-sq_(e/.045))*(.50+.50*tread)*(.60+.75*noise(x/.17,q.step*4.1,q.seed%61+75)),depth=.030+.050*noise(x/.24,q.step*3.3,q.seed%61+76),dust=(1-soft(inner(s)/std::max(.1,q.going-.10)))*(1-.35*tread)*(.75+.5*noise(x/.42,q.step*1.9,q.seed%61+78));
            const double dirt=q.level?0:(near_*std::exp(-inner(s)/depth)+(1-near_)*depth/q.going)*(1-.55*tread)*(.70+.5*(noise(x/.05,s/.05,77)-.5)*keep(.05,px));
            p=mix(p,mix(stone*.40,{.085,.068,.048},.5),std::clamp(dirt+(q.level?.18:.38)*dust,0.,.85));p=mix(p,mix(p,stone,.35)*1.62,std::clamp(pale,0.,1.)*(1-joint));}
        Look l;l.c=p;l.rough=mix({.88,0,0},{.55,0,0},rub*(1-joint)).x;l.lost=.018*(1-keep(.05,px));l.soak=1;return l;
    }
};
inline Way make(const Ground& q,double px,const Weather& w){return {q,std::max(px,1e-5),std::clamp(w.age,0.,1.),w.wet,w.stone};}
// Share of the paving under standing water, measured close by (pool-check): slabs little used and much used, and the gutter.
inline double pooled(double water,double use,bool gutter){
    static const double a[11]={0,.017,.026,.038,.051,.067,.096,.154,.247,.364,.489},b[11]={0,.052,.069,.096,.135,.189,.258,.345,.449,.559,.660};
    const double x=std::clamp(water,0.,1.)*10;const int i=std::min(9,int(x));if(gutter)return std::min(1.,x)*(.77+.022*x);const double t=x-i,l=a[i]+(a[i+1]-a[i])*t,m=b[i]+(b[i+1]-b[i])*t;return l+(m-l)*std::clamp((use-.3)/.7,0.,1.);}
struct Result {Look look;double ds=0,dx=0;};                    // slope of the surface along and across the way
inline Result at(const Ground& q,double s,double x,double px,const Weather& w){
    const Way m=make(q,px,w);px=m.px;Result r;r.look=m.look(s,x);const double e=std::max(.0006,.5*px);r.ds=(m.height(s+e,x)-m.height(s-e,x))/(2*e);r.dx=(m.height(s,x+e)-m.height(s,x-e))/(2*e);
    if(q.water>0){                                              // rain: stone goes dark, then low places and the gutter fill to a level surface
        const double lvl=-.012+.012*q.water,h=m.height(s,x),k_=fade(.006,.90,px),low=(k_>0?k_*soft((lvl-h)/.0025):0)+(k_<1?(1-k_)*pooled(q.water,q.use,m.find(s,x).zone==1):0),pool=q.water>.12?low*std::min(1.,q.water*1.6):0,damp=std::min(1.,q.water*1.5);
        P& c=r.look.c;c=P{std::pow(std::max(1e-6,c.x),1+.45*damp),std::pow(std::max(1e-6,c.y),1+.42*damp),std::pow(std::max(1e-6,c.z),1+.38*damp)};c=c*(1-.35*pool);r.look.rough=mix({r.look.rough*(1-.45*damp),0,0},{.06,0,0},pool).x;r.ds*=1-pool;r.dx*=1-pool;r.look.lost*=1-pool;
    }
    return r;
}
// Stored means of paving: by how much is walked (the pale path stays visible from afar), shade and rain; slabs, gutter and edge stones apart.
struct Means {
    static constexpr int treads=5,shades=5,wets=4,rows=shades*wets;wall::Means::Mean at[rows][3][treads];bool on[rows]={};
    void make(int i,const Weather& w){
        double v[3][treads][5]={},all[3][treads]={};constexpr int N=24000;const int shade=i/wets;const double wet=i%wets/double(wets-1);for(int j=0;j<N;++j){Ground g;g.seed=1+unsigned(j%47)*131;g.half=1.2+2.6*rnd(j%47,3,883);g.use=.25+.75*rnd(j,4,883);g.shade=shade/double(shades-1);g.water=wet;
            const double s=400*rnd(j,1,883),x=g.half*(2*rnd(j,2,883)-1);const Way m=way::make(g,.01,w);const int z=m.find(s,x).zone;const double t=std::clamp(m.path(s,x),0.,1.)*(treads-1);const int k=std::min(treads-2,int(t));const Result a=way::at(g,s,x,.01,w);
            const double far_=j%4?0:[&]{const Result b=way::at(g,s,x,1.,w);return std::pow(sq_(sq_(b.look.rough))+b.look.lost,.25);}();
            for(int e=0;e<2;++e){const double f=e?t-k:1-t+k;all[z][k+e]+=f;v[z][k+e][0]+=f*a.look.c.x;v[z][k+e][1]+=f*a.look.c.y;v[z][k+e][2]+=f*a.look.c.z;if(j%4==0)v[z][k+e][3]+=f*far_,v[z][k+e][4]+=f;}}
        for(int z=0;z<3;++z)for(int k=0;k<treads;++k){if(all[z][k]<20&&k){at[i][z][k]=at[i][z][k-1];continue;}for(int c=0;c<3;++c)at[i][z][k].c[c]=float(v[z][k][c]/std::max(1e-9,all[z][k]));at[i][z][k].rough=float(v[z][k][3]/std::max(1e-9,v[z][k][4]));}on[i]=true;}
    void make(const Weather& w){for(int i=0;i<rows;++i)make(i,w);}
    bool read(const Ground& g,double s,double x,double px,const Weather& w,double* v)const{
        for(bool b:on)if(!b)return false;const Way m=way::make(g,px,w);const double t=std::clamp(m.path(s,x),0.,1.)*(treads-1),h=std::clamp(g.shade,0.,1.)*(shades-1),wet=std::clamp(g.water,0.,1.)*(wets-1);const int k=std::min(treads-2,int(t)),j=std::min(shades-2,int(h)),u=std::min(wets-2,int(wet));for(int c=0;c<4;++c)v[c]=0;
        const double a0=std::max(x-px/2,-g.half),a1=std::min(x+px/2,g.half),all=std::max(1e-6,a1-a0),l=std::clamp((-g.half+m.rim(g.left)-a0)/all,0.,1.),r=std::clamp((a1-g.half+m.rim(g.right))/all,0.,1.);double part[3]={std::max(0.,1-l-r),0,0};part[g.left==House?1:2]+=l;part[g.right==House?1:2]+=r;     // share of the pixel on gutter and edge stones
        for(int z=0;z<3;++z)if(part[z]>0)for(int a=0;a<2;++a)for(int b=0;b<2;++b)for(int d=0;d<2;++d){const double f=part[z]*(a?wet-u:1-wet+u)*(b?h-j:1-h+j)*(d?t-k:1-t+k);if(f<=0)continue;const auto& e=at[(j+b)*wets+u+a][z][k+d];for(int c=0;c<3;++c)v[c]+=f*e.c[c];v[3]+=f*e.rough;}
        const double big=1+.16*keep(5.2,px)*(noise(s/2.6,x/2.6,g.seed%97+233)-.5);for(int c=0;c<3;++c)v[c]*=big;return true;}
};
// Position on a paved Solid whose u runs along the way, v up and w across (as Place::way builds them). s runs on over pieces that lie in one line.
inline bool top(const Solid& q,P ln){return ln.dot(q.v)>.9;}
inline double along(const Solid& q,P local){return local.dot(q.u);}
inline double across(const Solid& q,P local){return (local-q.c).dot(q.w);}
// Ready for a hit as steps.hpp reports it. Only for the upper face; the sides are ordinary masonry.
inline Surface surface(const Solid& q,P local,P ln,double px,unsigned id,const Weather& w,const Ground& g){
    if(g.step&&ln.dot(q.u)*g.front>.6){                 // the riser
        const Way m=make(g,px,w);const double y=std::max(0.,g.sunk+q.h.y-(local-q.c).dot(q.v)),x=across(q,local),e=std::max(.0006,.5*m.px);const Look l=m.frontLook(y,x);
        const double a=std::clamp((m.front(y+e,x)-m.front(y,x))/e,-1.4,1.4),b=std::clamp((m.front(y,x+e)-m.front(y,x-e))/(2*e),-1.,1.),wet=std::min(1.,g.water*1.5);
        Surface s;s.flat=ln;s.normal=(ln+q.v*a-q.w*b).unit();P c=l.c;if(wet>0)c={std::pow(std::max(1e-6,c.x),1+.45*wet),std::pow(std::max(1e-6,c.y),1+.42*wet),std::pow(std::max(1e-6,c.z),1+.38*wet)};
        s.colour={std::clamp(c.x,.004,.9),std::clamp(c.y,.004,.9),std::clamp(c.z,.004,.9)};s.rough=std::pow(std::clamp(sq_(sq_(l.rough*(1-.45*wet)))+l.lost,1e-5,1.),.25);s.metal=0;return s;
    }
    if(!top(q,ln))return wall::surface(Granite,local,ln,px,id,w);
    if(g.far&&px>wall::Means::from){double v[4];if(g.far->read(g,along(q,local),across(q,local),px,w,v)){Surface s;s.flat=s.normal=ln;s.colour={std::clamp(v[0],.004,.9),std::clamp(v[1],.004,.9),std::clamp(v[2],.004,.9)};s.rough=v[3];s.metal=0;const double t=wall::Means::toward(px);if(t>=1)return s;
        Ground near_=g;near_.far=nullptr;Surface d=surface(q,local,ln,px,id,w,near_);d.colour={d.colour.x*std::pow(s.colour.x/d.colour.x,t),d.colour.y*std::pow(s.colour.y/d.colour.y,t),d.colour.z*std::pow(s.colour.z/d.colour.z,t)};d.rough+=(s.rough-d.rough)*t;d.normal=mix(d.normal,s.normal,t).unit();return d;}}
    const Result r=at(g,along(q,local),across(q,local),px,w);Surface s;s.flat=ln;s.colour={std::clamp(r.look.c.x,.004,.9),std::clamp(r.look.c.y,.004,.9),std::clamp(r.look.c.z,.004,.9)};
    double a=-r.ds,b=-r.dx;const double lean=std::hypot(a,b),most=1.4;if(lean>most){a*=most/lean;b*=most/lean;}s.normal=(q.v+q.u*a+q.w*b).unit();s.rough=std::pow(std::clamp(sq_(sq_(r.look.rough))+r.look.lost,1e-5,1.),.25);return s;
}
// Share of a sun's light that slabs, joints and gutter let through here; multiply with the sun's disc only. sun: in the frame of `local`.
inline double lit(const Solid& q,P local,P ln,P sun,double px,const Weather& w,const Ground& g){
    const double up=sun.dot(q.v);if(!top(q,ln)||up<=0)return 1;const Way m=make(g,px,w);const double s=along(q,local),x=across(q,local),a=sun.dot(q.u),b=sun.dot(q.w),side=std::hypot(a,b);if(side<1e-6)return 1;static const double mean[5]={.37,1.40,3.76,7.34,12.04};const double fade=keep(.035,px),lost=wall::part::faded(mean,side/up);if(fade<=0)return 1-lost;
    const double h0=m.height(s,x),far=std::min(.30,.03*side/up);double free=1;for(int i=0;i<9;++i){const double t=(i+.6)/9,d=far*t*t+std::max(.0008,px*.5),rise=m.height(s+a/side*d,x+b/side*d)-h0-d*up/side,blur=.0003+.01*d+.25*px;free=std::min(free,std::clamp(1-rise/blur,0.,1.));}
    return 1-fade*(1-free)-(1-fade)*lost;
}
// Places for small plants in the joints between s0 and s1: put(s, x, size 0..1). Same places for the same way; none in the path, most in shade.
template<class Put> void tufts(double s0,double s1,const Ground& g,const Weather& w,Put put){
    const Way m=make(g,.002,w);const double step=.17;for(int j=int(std::floor(s0/step));j*step<s1;++j)for(int i=int(std::floor(-g.half/step));i*step<g.half;++i){
        double s=(j+rnd(i,j,g.seed%67+49))*step,x=(i+rnd(j,i,g.seed%67+50))*step;if(s<s0||s>=s1||std::abs(x)>g.half-.02)continue;
        double best=1;P at;for(int k=0;k<16;++k){const double a=k*2.4,r=.006*k,d=m.find(s+r*std::cos(a),x+r*std::sin(a)).d;if(d<best){best=d;at={s+r*std::cos(a),0,x+r*std::sin(a)};}}      // move it into the nearest joint
        if(best>.006)continue;const double tread=m.path(at.x,at.z),room=m.green(at.x,at.z,tread)*(1-tread)*(1-.7*g.use*tread);const double r=rnd(i*3+1,j,g.seed%67+51);if(r<.55*room)put(at.x,at.z,std::clamp(room-r,0.,1.));}
}
}
