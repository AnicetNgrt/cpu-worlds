#pragma once
// Materials of the bell city (Glacia). Every one of them is made there or has a reason to be there:
//   shells   sheets of basalt fibre, sewn along their edges with cord; painted with iron oxide or ochre so that a house is found in white-out, bone where unpainted sizing bleached, bare fibre dark
//   rope     twisted basalt fibre, windward side full of rime          alloy   from the landing ships, for collars and clamps; never rusts in dry cold, hoar sits on it
//   felt     quilted mineral wool, the warm side of a wall             deck    fibre boards with gaps, so that snow falls through; trodden where people walk
//   ice, snow  the one common function peri::ice::look (civ/worlds/ice-material.hpp)
// Only surface properties, no light. Every pattern fades into its mean once a pixel is wider.
#include "skin.hpp"
#include "simd.hpp"
#include "ice-material.hpp"
#include "glacia-lines.hpp"
namespace civ::glacia {
enum Mat {ShellRed=200,ShellOchre,ShellBone,ShellBare,FeltBlue=205,FeltMoss,Soot,Rope=210,Alloy,FeltGrey,FeltRed,FeltOchre,Deck,Ice=216,Drift,Hide=218};
inline bool mine(int m){return m>=200&&m<220;}
// Doors and flaps only: indigo and lichen beside the two dyes, all washed out.
static constexpr P Door[2]={{.045,.075,.125},{.095,.115,.050}};
// What the town weaves: undyed wool white, grey, black, and hide; two dyes, used at seams and doors and for the hall.
static constexpr P Wool[4]={{.420,.352,.248},{.275,.225,.160},{.100,.080,.060},{.265,.155,.078}},Dye[5]={{.175,.014,.011},{.285,.112,.012},{.052,.085,.140},{.105,.122,.050},{.125,.042,.020}};
inline P& sunward(){static P s{.83,0,-.56};return s;}      // where the light comes from; set with the wind
inline P& wind(){static P w{.31,0,.951};return w;}      // blows along the cleft; set while the place loads, only read afterwards
inline double noise3(P p,double size,unsigned k){return cloud3(p.x/size,p.y/size,p.z/size,k);}
inline Surface iceLook(P p,P n,double px,double age,double wet){
    const auto v=[](P a){return peri::V(peri::F(float(a.x)),peri::F(float(a.y)),peri::F(float(a.z)));};const auto one=[](peri::F f){return double(_mm256_cvtss_f32(f.v));};
    const auto m=peri::ice::look(v(p),v(n),peri::V(0,1,0),peri::F(float(px)),peri::F(float(age)),v(wind()),peri::F(float(wet)));
    Surface s;s.flat=s.normal=n;s.colour={one(m.colour.x),one(m.colour.y),one(m.colour.z)};s.rough=one(m.rough);const double snow=one(m.snow);if(snow>.02)s.rough=std::max(s.rough,1.25+.25*snow);return s;
}
// Rime: feathers that grow into the wind, and hoar in sheltered patches. Share 0..1.
inline double rime(P p,P n,double px,double most){
    const double face=std::clamp((-n.dot(wind())-.12)*1.5,0.,1.),a=noise3({p.x,p.y*.6,p.z},9.5,41),b=noise3({p.x,p.y*.45,p.z},.42,43),kb=skin::keep(.42,px),c=noise3(p,.07,47),kc=skin::keep(.07,px);
    const double cover=face*(.45+.75*(a-.25)),e=noise3(p,.011,49),ke=skin::keep(.011,px),grain=.5+(.30*(b-.5)*kb+.34*(c-.5)*kc+.50*(e-.5)*ke);return most*std::clamp((cover+grain-1.)*1.7+.55*cover,0.,1.);
}
inline Surface shell(const Solid& s,int mat,P p,P n,double px){
    Surface r;r.flat=r.normal=n;const P q=p-s.c;const bool round=s.kind==Flare||s.kind==Cylinder||s.kind==Oval;const unsigned id=unsigned(std::llround(s.c.x*8))*73u^unsigned(std::llround(s.c.z*8))*179u;
    static const P pigment[4]={{.175,.014,.011},{.285,.112,.012},{.500,.475,.420},{.112,.108,.104}};const int family=mat-ShellRed;
    if(n.y<-.55){      // undersides: bare fibre over ribs, breath frozen on it in a thin bloom
        const double rad=std::hypot(q.x,q.z),rib=rad/1.4-std::floor(rad/1.4),k=skin::keep(1.4,px);r.colour=P{.085,.082,.080}*(1-.35*k*(rib<.09?1.:0.)-.03*(1-k));const double kf_=skin::keep(.06,px),f=0*std::clamp((noise3(p,1.9,52)*.6+(noise3(p,.014,53)-.5)*.5*skin::keep(.014,px)+0*kf_-.34)*3,0.,1.);r.colour=skin::mix(r.colour,{.60,.66,.72},f);r.rough=.8;return r;}
    // Gores 2.2 m wide run down the bell in one line; at every second hoop, 7.2 m, a length ends and laps over the next. Seams are laced.
    const double M=std::max(s.h.x,s.h.z),W=3.3,H=9.0;double u;if(round){const double n_=std::max(6.,std::round(2*M_PI*M/W));u=(std::atan2(q.z/s.h.z,q.x/s.h.x)/(2*M_PI)+.5)*n_;}else{const P t=P{n.z,0,-n.x}.unit();u=q.dot(t)/W+50;}
    // Panels hang down the fall. Every panel ends where its cloth ended, so no row runs round the bell.
    const double su=u;const int i=int(std::floor(su));const double fu=su-i,v=(p.y+400)/H+skin::rnd(i,int(id),17)*5;const int j=int(std::floor(v));const double fv=v-j;
    const double ks=skin::keep(H,px),tone=skin::rnd(i,j,id+5),age=skin::rnd(i,j,id+7),high=std::clamp((q.y/s.h.y+1)/2,0.,1.);
    P c=pigment[family];{const double a=u*W/1.7,b_=p.y/1.3;const int x=int(std::floor(a)),y=int(std::floor(b_));const double k_=skin::rnd(x,y,id+9);if(k_<.007){const double ex=std::abs(a-x-.5),ey=std::abs(b_-y-.5);if(ex<.36&&ey<.34)c=pigment[(family+1+int(k_*400))%4]*(ex>.33||ey>.31?.6:1.);}}      // a patch, sewn on where it tore
    const double worn=std::clamp(.02+.13*high*(.4+.9*noise3(p,13.,11))+.10*(age-.5)*ks,0.,.5);const double grey=.2126*c.x+.7152*c.y+.0722*c.z;
    c=skin::mix(c,P{.36,.345,.32}*(.6+.9*grey)+c*.45,worn);c=c*(1+.11*(tone-.5)*ks);                                      // sun and frost bleach the shoulder that sees the sky
    const double streak=skin::noise(u*W/.62,p.y/7.5,id+21),ku=skin::keep(.62,px);c=c*(1-.34*std::clamp((streak*ku+.5*(1-ku)-.52)*3,0.,1.)*(1-.6*high));            // where drips run down, dust stays
    const double grain=skin::noise(u*W/.021,p.y/.021,id+31),kg=skin::keep(.042,px);c=c*(1+.16*(grain-.5)*kg);
    // Seams: the shadow under the lap, the cord every 14 cm across the upright seam.
    const double lap=fv*H,side=std::min(fu,1-fu)*W,kl=skin::keep(.05,px);const double under=.75*std::exp(-std::max(0.,lap-.004)/.018)*kl,cord=lap/.14-std::floor(lap/.14);
    c=c*(1-.62*std::clamp(under,0.,1.));if(side<.055&&kl>0){const bool stitch=round?cord<.30:cord<.16&&side<.030;c=skin::mix(c,stitch?P{.30,.27,.22}*(round?1.:.7):c*.62,kl*(stitch?(round?.85:.55):side<.012?1.:.25));}
    const double f=std::clamp((high-.84)/.16,0.,1.)*std::clamp(n.y*2.2,0.,1.)*rime(p,wind()*-1.,px,.8);      // frost lies on the shoulder that sees the sky, not on hanging cloth
    c=skin::mix(c,{.70,.755,.81},f);
    r.colour=c;r.rough=.58+.24*f+.10*worn;
    if(px<.35){const double k=skin::keep(.8,px);const P t=P{n.z,0,-n.x}.unit(),up=n.cross(t).y>0?n.cross(t):n.cross(t)*-1.;const double wave=skin::noise(u*W/.9,p.y/.7,id+61)-.5;r.normal=(n+t*(k*(.62*(fu-.5)*(1-high*.5)+.16*(skin::noise(u*W/.42,p.y/5.5,id+63)-.5)+.05*wave))+up*(k*(.04*wave))).unit();}      // the sheets belly a little between their seams
    return r;
}
// Share of the footprint [x-w/2,x+w/2] that lies in gaps of half width g at every multiple of S: the exact mean at any distance, so a pixel is never wholly in a gap it only touches.
inline double gaps(double x,double S,double g,double w){const auto sum=[&](double q){const double i=std::floor(q/S+.5);return i*2*g+std::clamp(q-i*S,-g,g);};return std::clamp((sum(x+w*.5)-sum(x-w*.5))/w,0.,1.);}
// How far one pixel reaches along the direction a of a face with normal n that is seen along d: much further than its own width when the face is seen flat.
inline double reach(P n,P d,P a,double px){const double c=std::abs(d.dot(n));if(d.dot(d)<.5)return px;const double k=d.dot(a)/std::max(.02,c);return px*std::sqrt(1+k*k);}
inline Surface deck(const Solid& s,P p,P n,double px,P d){
    Surface r;r.flat=r.normal=n;const P q=p-s.c;const bool round=s.kind==Flare||s.kind==Cylinder;const double rad=std::hypot(q.x,q.z),M=std::max(s.h.x,s.h.z),full_=round?std::hypot(q.x/std::max(.01,s.h.x),q.z/std::max(.01,s.h.z)):0.,edge=round?(rad>.01?std::max(0.,rad/full_-rad):M):1.5;double across,along;P A;      // decks are ellipses: the way to the rim along the ray from the middle
   
    if(round){A=rad>.01?P{q.x/rad,0,q.z/rad}:P{1,0,0};across=rad;along=std::atan2(q.z,q.x)*std::max(1.,std::floor(rad/.24)*.24);}else{const bool x=s.h.x>s.h.z;across=x?q.dot(s.u):q.dot(s.w);along=x?q.dot(s.w):q.dot(s.u);A=x?s.u:s.w;}const double wa=std::max(1e-5,reach(n,d,A,px)),wl=std::max(1e-5,reach(n,d,n.cross(A),px));      // the footprint across and along the boards
    const double b=across/.24;const int row=int(std::floor(b));const double f=b-row,k=skin::keep(.24,wa),kg=skin::keep(.03,wa),len=along/3.1+skin::rnd(row,3,5)*7;const int cell=int(std::floor(len));
    double tone=0;if(wa<.96){const double lo=b-wa/.48,hi=b+wa/.48;for(int i=int(std::floor(lo));i<=int(std::floor(hi));++i)tone+=(std::min(hi,i+1.)-std::max(lo,double(i)))*(skin::rnd(i,int(std::floor(along/3.1+skin::rnd(i,3,5)*7)),71)-.5);tone*=.24/wa*skin::keep(1.2,wa);}      // the mean of the boards the pixel covers
    P c=P{.255,.238,.212}*(1+.42*tone);c=c*(1+.22*(skin::noise(along/.35,across/.012,73)-.5)*kg);const double gap=std::min(f,1-f)*.24,end=std::abs(len-std::round(len))*3.1;
    const double open=std::min(1.,gaps(across,.24,.009,wa)+gaps(len*3.1,3.1,.005,wl));c=c*(1-.86*open);if(end<.07&&end>.03&&std::abs(gap-.05)<.007)c=skin::mix(c,P{.4,.41,.42},skin::keep(.028,wa));
    // A broken board is replaced alone: fresh wood among grey, its neighbours split at the ends and hollow in the middle.
    {const double when=skin::rnd(row,cell,75),k2=k*(1-.9*open);if(when<.055){const double fresh=skin::rnd(row,cell,76),ring=skin::noise(along/1.3,across/.021,79);c=skin::mix(c,P{c.x*1.22,c.y*1.02,c.z*.76}*(.90+.30*(ring-.5)*kg),(.35+.65*fresh)*k2);}      // greys within a few winters
     else if(when>.80){const double split=skin::noise(along/.9,across/.017,77);c=c*(1-.55*k2*kg*std::clamp((split-.60)*7,0.,1.)*std::exp(-end/.45));}
     const P out=round?(rad>.01?P{q.x/rad,0,q.z/rad}:P{1,0,0}):(s.h.x>s.h.z?s.u:s.w);if(n.y>.5)r.normal=(n-out*(.22*k*(f-.5)*(.5+skin::rnd(row,cell,78)))).unit();}
    if(round&&edge<5.7){const double way=std::exp(-(edge-1.9)*(edge-1.9)/.55)*(.5+noise3({p.x,0,p.z},2.3,85));c=c*(1-.46*way)+P{.05,.042,.032}*(.6*way);const double toWall=std::max(0.,std::clamp(s.h.x*.22,2.9,5.2)*(rad+edge)/std::max(.01,s.h.x)-edge),heap=std::exp(-toWall/.48),film=std::clamp((heap*(1.25+.9*(noise3({p.x,0,p.z},.9,87)-.5))+.30*(noise3({p.x,0,p.z},.07,88)-.5)*skin::keep(.07,px)-.36)*2.6,0.,1.);c=skin::mix(c,{.66,.68,.71},.85*film);
        const double tread=std::clamp((way-.50+.55*(noise3({p.x,0,p.z},.42,89)-.5)+.50*(skin::noise(along/1.5,across/.20,90)-.5)*k+.30*(noise3({p.x,0,p.z},.07,91)-.5)*skin::keep(.07,px))*2.2,0.,1.);c=skin::mix(c,P{.285,.280,.270}*(.88+.24*noise3({p.x,0,p.z},.16,92)),.50*tread*(1-film));}      // where most feet go the snow is trodden to grey ice; snow carried in on boots, trodden grey, gone where most feet go
    if(!round){const double side_=std::max(s.h.x,s.h.z)-std::abs(s.h.x>s.h.z?q.dot(s.u):q.dot(s.w)),film=std::clamp((std::exp(-std::max(0.,side_)/.22)*(1.2+.9*(noise3(p,.6,87)-.5))+.25*(noise3(p,.07,88)-.5)*skin::keep(.07,px)-.34)*2.6,0.,1.);c=skin::mix(c,{.66,.68,.71},.5*film);}      // trodden dark where everybody walks
    const double into=round&&rad>1?std::clamp(-(q.x*wind().x+q.z*wind().z)/rad,0.,1.):.35,lies=std::clamp((1.5*(.55+.45*into)*std::exp(-std::max(0.,edge-.35)/(.26+.55*into))+(.40*(noise3({p.x,0,p.z},1.7,81)-.5)+.24*(noise3({p.x,0,p.z},.31,83)-.5))*std::exp(-edge/.8)-.34)*4.,0.,1.);      // drifted in from the open side: deep where the wind comes from, a line along the rail elsewhere, none where people walk
    c=skin::mix(c,{.82,.83,.835},lies*.9);r.colour=c;r.rough=lies>.3?1.25+.25*lies:.72;return r;
}
inline Surface rope(const Solid& s,P p,P n,double px){
    Surface r;r.flat=r.normal=n;const P q=p-s.c;const double R=std::max(.004,s.kind==Tube?s.s[6]:s.h.x),along=s.kind==Tube?q.dot(s.u):q.dot(s.v),a=std::atan2(n.dot(s.w),n.dot(s.kind==Tube?s.v:s.u))/(2*M_PI),strand=a*7+along/(R*9),f=strand-std::floor(strand),k=skin::keep(R*.8,px);
    P c=P{.105,.090,.070}*(.72+.5*skin::rnd(int(std::floor(along/3.7)),7,9));c=c*(1-.6*k*std::pow(std::abs(2*f-1),5.)-.10*(1-k));const double w=rime(p,n,px,.95);c=skin::mix(c,{.74,.80,.86},w);r.colour=c;r.rough=.72;
    if(k>0){const P axis=s.kind==Tube?s.u:s.v,t=axis.cross(n).unit();r.normal=(n+t*(.75*k*(f-.5)*(1-w))).unit();}return r;
}
inline Surface alloy(const Solid& s,P p,P n,double px){
    Surface r;r.flat=r.normal=n;const double a=noise3(p,.9,91),b=noise3({p.x,p.y*.3,p.z},.09,93),kb=skin::keep(.09,px);r.colour=P{.41,.425,.44}*(.78+.3*a+.18*(b-.5)*kb);const double w=rime(p,n,px,.85)+.10;r.colour=skin::mix(r.colour,{.70,.76,.82},std::min(1.,w));r.metal=.72*(1-std::min(1.,w));r.rough=.36+.40*w+.1*(b-.5)*kb;(void)s;return r;
}
// A stove pipe: sheet from the ships, heat-brown below, black where the smoke has licked it, rime on the windward side of the cold top.
inline Surface soot(const Solid& s,P p,P n,double px){
    Surface r;r.flat=r.normal=n;const double t=std::clamp((p.y-(s.c.y-s.h.y))/std::max(.01,2*s.h.y),0.,1.),a=noise3(p,.7,95),b=noise3({p.x,p.y*.25,p.z},.12,96),k=skin::keep(.12,px),black=std::clamp(1.5*t-.35+.8*(a-.5)+.5*(b-.5)*k,0.,1.);r.colour=skin::mix(P{.150,.118,.092}*(.75+.5*a),{.018,.017,.016},black);const double w=rime(p,n,px,.7)*(.25+.75*t);r.colour=skin::mix(r.colour,{.66,.72,.78},w);r.rough=.78;return r;
}
inline double feathers(P p,double top,unsigned id,double px);
// The windbreak over a bridge: felt and hide laced from hoop to hoop. It sags between the hoops, creases run in from every lashing, snow lies on its back, rime grows on its windward cheek.
inline Surface windbreak(const Solid& s,int mat,P p,P n,double px){
    Surface r;r.flat=r.normal=n;const P q=p-s.c;const double a=q.dot(s.u)/s.h.x,z=q.dot(s.w),edge=s.h.z-std::abs(z);const unsigned id=unsigned(std::llround(s.c.x*5))*73u^unsigned(std::llround(s.c.z*5))*179u;const double age=skin::rnd(int(id&65535),3,5),kf=skin::keep(.05,px),kl=skin::keep(.10,px),kc=skin::keep(.35,px);
    P c=(mat==FeltRed?Dye[0]:mat==FeltOchre?Dye[1]:mat==Hide?Wool[3]*.80:Wool[1])*(.62+.5*age);if(mat==FeltRed||mat==FeltOchre)c=skin::mix(c,Wool[1],.45+.3*age);c=c*(.80+.40*noise3(p,1.7,id%983+1)+.20*(noise3(p,.05,31)-.5)*kf);
    const double pull=std::exp(-(1-std::abs(a))*s.h.x/.42),crease=std::sin(z*16+4*(noise3(p,.5,33)-.5)),fold=noise3({p.x*.9,p.y*.9,p.z*.9},.45,35)-.5;c=c*(1-.30*pull*std::max(0.,crease)*kc);const double lace=std::clamp((.05-edge)/.012+.5,0.,1.);c=skin::mix(c,P{.07,.06,.05},.7*lace*kl+.10*(1-kl));      // laced to the next length
    const double into=-n.dot(wind()),grown=feathers(p,2.6,71,px),up=std::max(0.,n.y),crust=std::clamp(.62*std::max(0.,into+.05)+1.0*grown-.10+.10*up,0.,.80),snow=.95*std::clamp((up-.74+.75*grown+.10*(1-std::abs(a)))*3.4,0.,1.);
    c=skin::mix(c,P{.60,.655,.715}*(.90+.40*grown),.92*crust);c=skin::mix(c,{.80,.825,.85},snow);r.colour=c;r.rough=snow>.30?1.25+.2*snow:.94;const double soft=1-.6*snow;
    r.normal=(n+s.u*(soft*(.40*a+.25*fold*kc))+s.w*(soft*.38*pull*crease*kc)+P{0,1,0}*(.10*grown)).unit();return r;}
// A skin or a wet cloth frozen on the line: one surface over all its pieces, so everything comes from the place and nothing from the piece. Soft upright folds, rime where the water ran together.
inline Surface hung(int mat,P p,P n,double px){
    Surface r;r.flat=r.normal=n;const P side=P{n.z,0,-n.x}.unit();const double u=p.dot(side),kf=skin::keep(.05,px),kc=skin::keep(.30,px),age=noise3(p,2.3,61),fold=2*(skin::noise(u/.21,p.y/1.6,63)-.5),streak=noise3({p.x,p.y*.12,p.z},.035,65)-.5;
    P c=(mat==Hide?skin::mix(Wool[3],P{.50,.44,.36},.08+.22*age):Wool[1]*1.05)*(.80+.30*noise3(p,.40,67)+.30*streak*kf+.16*fold*kc);const double rime=std::clamp(.03+.40*(noise3(p,.16,69)-.45)+.12*std::max(0.,-n.dot(wind())),0.,.30);if(std::abs(n.y)>.5)c=c*.45;      // the thin edge where two pieces meet
    r.colour=skin::mix(c,{.62,.67,.72},rime);r.rough=.95;r.normal=(n+side*(.55*kc*fold)+P{0,1,0}*(.12*kf*streak)).unit();return r;}
inline Surface felt(const Solid& s,int mat,P p,P n,double px,P d){
    if(s.kind==Loft&&s.s[1]*s.h.x<.008&&s.h.x<1.3)return hung(mat,p,n,px);
    if(s.kind==Box&&s.h.y<.02&&s.h.x>.6)return windbreak(s,mat,p,n,px);if(std::abs(n.y)>.8)return deck(s,p,n,px,d);Surface r;r.flat=r.normal=n;const P q=p-s.c;const double M=std::max(s.h.x,s.h.z),u=s.kind==Cylinder&&M>1?std::atan2(q.z/s.h.z,q.x/s.h.x)*M:q.dot(P{n.z,0,-n.x}.unit()),v=p.y,x=(u+v)/.62,y=(u-v)/.62,fx=std::abs(x-std::round(x)),fy=std::abs(y-std::round(y)),k=skin::keep(.62,px),kf=skin::keep(.05,px);
    const unsigned id=unsigned(std::llround(s.c.y*4))*31u;const double w=1.9,g=u/w,fg=g-std::floor(g),side=std::min(fg,1-fg)*w;const int piece=int(std::floor(g));const double tone=skin::rnd(piece,int(id),3);
    const bool s_big=std::max({s.h.x,s.h.y,s.h.z})>1.1;
    P c=mat==FeltRed?Dye[0]:mat==FeltOchre?Dye[1]:mat==FeltBlue?Door[0]:mat==FeltMoss?Door[1]:mat==Hide?Wool[3]:tone<.55?Wool[1]*1.25:tone<.86?Wool[0]*.86:Wool[3];if((mat==FeltRed||mat==FeltOchre)&&s_big){const double worn=std::clamp(.34+.5*noise3(p,.55,id+5),.2,.8);c=skin::mix(c,Wool[1]*1.1,worn);const double q=(v-(s.c.y-s.h.y))/.46,band=q-std::floor(q);c=skin::mix(c,Wool[0]*.8,.75*skin::keep(.2,px)*(band<.42?1.:0.)+.31*(1-skin::keep(.2,px)));}c=c*(.80+.42*noise3(p,3.1,id+1)+.22*(noise3(p,.045,id+3)-.5)*kf);(void)x;(void)y;(void)fx;(void)fy;
    const double low=std::clamp((v-(s.c.y-s.h.y))/1.1,0.,1.),kt=skin::keep(.12,px);if(mat==FeltGrey&&s.h.x>2){const double tape=side<.06?1.:0.,step=v/.05-std::floor(v/.05);c=skin::mix(c,Dye[piece&1]*.9,.8*kt*tape);if(std::abs(side-.045)<.005&&step<.5)c=skin::mix(c,{.5,.47,.4},skin::keep(.02,px));}
    // The warm wall of a street: greasy at the height of shoulders and hands, patched where stove pipes and loads have rubbed it through.
    if(mat==FeltGrey&&s.h.x>2&&s.h.y>1){const double h=v-(s.c.y-s.h.y),hand=std::exp(-(h-1.15)*(h-1.15)/.11);c=c*(1-.30*hand*(.35+1.1*noise3(p,.8,id+13)));
        const double a=u/1.7,e=v/1.25;const int i=int(std::floor(a)),j=int(std::floor(e));if(skin::rnd(i,j,int(id&65535)+15)<.075){const double w_=.20+.18*skin::rnd(i,j,17),h_=.18+.20*skin::rnd(i,j,18),tilt=.12*(skin::rnd(i,j,19)-.5),A=a-i-.5-.05*(skin::rnd(i,j,20)-.5),E=e-j-.5,z=std::max(std::abs(A+tilt*E)/w_,std::abs(E-tilt*A)/h_)+.10*(noise3(p,.35,id+25)-.5),kp=skin::keep(.4,px),ks=skin::keep(.03,px),run=(std::abs(A)*1.7+std::abs(E)*1.25)/.05;
            if(z<1){c=skin::mix(c,(skin::rnd(i,j,21)<.4?Wool[3]:Wool[1]*(.8+.4*skin::rnd(i,j,22)))*(.70+.42*noise3(p,.5,id+23)+.22*(noise3(p,.045,id+3)-.5)*kf),.72*kp);if(z>.93)c=c*(1-.45*kp);else if(z>.84&&z<.89&&run-std::floor(run)<.5)c=skin::mix(c,{.09,.075,.06},.8*ks);}}}
    c=c*(.58+.42*low);r.colour=c;r.rough=.95;      // rubbed and damp by the feet of a street
    {const P t=P{n.z,0,-n.x}.unit();const double kw=skin::keep(.03,px);r.normal=(n+t*(.25*kt*(fg-.5)+.25*kw*(noise3(p,.03,id+7)-.5))+P{0,1,0}*(.25*kw*(noise3(p,.03,id+8)-.5)+.06*(noise3(p,.9,id+9)-.5))).unit();}return r;
}
// Growth of frost over cloth, about -.5..+.5: from patches of some metres down to feathers of two centimetres, each size with its share, stretched along the hanging folds; turned and bent so that no grid shows.
inline double feathers(P p,double top,unsigned id,double px){
    const P w{p.x+1.1*(noise3(p,2.9,111)-.5),p.y+2.2*(noise3(p,3.7,112)-.5),p.z+1.1*(noise3(p,2.9,113)-.5)};const P q{.80*w.x+.60*w.z,.80*w.y+.17*w.x,-.60*w.x+.80*w.z};double s=.62*(noise3(q,top,id)-.5),a=.44;int k=0;
    for(double size=top*.41;size>.018;size*=.39,a*=.80,++k){const double keep=skin::keep(size,px);if(keep<=0)break;const double c=.8-.35*(k&1),d=std::sqrt(1-c*c);const P v{c*q.x+d*q.z,q.y,-d*q.x+c*q.z};s+=a*keep*(noise3(v,size,id+7*unsigned(k+1))-.5);}
    return s;}
// How well a house is heated, 0..1: one in seven sleeps cold; the same dice as its lamplight. Shared by the cloth and by the icicles under its hoops.
inline double hearth(unsigned home,bool warm){const int h=int(home&65535);return !warm?0.:skin::rnd(h,3,71)<.15?.12:.35+.65*skin::rnd(h,4,71);}
inline void woven(const Cloth& c,P p,double px,P flat,P& normal,P& colour,double& rough,double& through){
    const double X=p.x-c.x,Z=(p.z-c.z)/c.e,th=std::atan2(Z,X),R=std::hypot(X,Z),g=c.gore(th),wide=2*M_PI*R/c.n,u=g*wide,side=std::min(g,1-g)*wide,h=c.y1-c.y0,t=std::clamp((p.y-c.y0)/h,0.,1.),low=p.y-c.y0,arc=std::max(0.,low-c.hem*std::sin(M_PI*g));
    const unsigned id=c.id;const int gore=int(std::floor((th/(2*M_PI)+c.phase)*c.n));const double tone=skin::rnd(gore,int(c.house),3),old=skin::rnd(gore,int(c.house),5);      // one length of cloth keeps its colour from hoop to hoop
    P k=Wool[c.wool];if(c.wool<2&&old>(c.big?.86:.96))k=Wool[(c.wool+1)&1]*.92;const double aged=skin::rnd(int(c.home&65535),9,74);k=k*(c.big?.70+.48*tone:.88+.22*tone)*(1.10-.42*aged*aged);if(c.banded&&skin::rnd(gore,int(c.house),7)<(c.big?.55:.93))k=skin::mix(Dye[c.dye]*(.8+.4*tone),k,.12+(c.big?.60:.40)*skin::rnd(gore,int(c.house),8));      // dyed lengths among plain ones, each washed out to its own degree
    // Dye is dear here: one family in three has had the wool for its whole house dyed, in its one colour; every length has faded differently since.
    if(!c.big&&!c.banded&&skin::rnd(int(c.home&65535),12,74)<.34&&skin::rnd(gore,int(c.home&65535),13)<.84)k=skin::mix(Dye[c.dye]*(.85+.5*tone),k,.10+.30*skin::rnd(gore,int(c.house),14)+.18*aged);
    // The sun has bleached the side it reaches; snowmelt and hands have darkened the hem; dirt runs down the folds and stops where the frost begins each night.
    const double lit=std::clamp(flat.dot(sunward())*.8+.2,0.,1.),grey=.2126*k.x+.7152*k.y+.0722*k.z;k=skin::mix(k,P{grey*1.35+.03,grey*1.30+.03,grey*1.18+.03},.20*lit*(.5+.5*t));
    const double run=skin::noise(u/.33,p.y/3.6,id+11),kr=skin::keep(.33,px),fine=skin::noise(u/.07,p.y/1.4,id+13),kf=skin::keep(.07,px),dirt=std::clamp(.30*(1-t)+.30*((run-.5)*kr+.45*(fine-.5)*kf)+.12,0.,.6);k=k*(1-.75*dirt);
    const double wet=std::exp(-arc/.34);k=k*(1-.42*wet);const double line=.30+.10*skin::noise(u/1.1,0,id+15),salt=std::exp(-std::abs(low-c.hem*std::sin(M_PI*g)-.55-line)/.05)*skin::keep(.10,px);k=skin::mix(k,{.60,.62,.64},.30*salt);
    // Seams: a dyed tape on the outside with its stitches. Patches where it tore.
    const double tape=std::clamp((.095-side)/.012+.5,0.,1.),kt=skin::keep(.19,px),share=tape*kt+(1-kt)*std::min(.12,.19/wide);const P t_=Dye[c.dye]*(.8+.5*skin::rnd(gore,int(p.y/2.7+300),21));if(!c.banded)k=skin::mix(k,t_,.80*share);else k=k*(1-.35*share);
    const double sf=low/.045-std::floor(low/.045),ks=skin::keep(.03,px);if(ks>0&&std::abs(side-.075)<.006&&sf<.55)k=skin::mix(k,{.55,.52,.45},ks*.8);
    {const double a=u/1.25,b=p.y/.95;const int x=int(std::floor(a)),y=int(std::floor(b));if(skin::rnd(x+gore*17,y,id+23)<.003+.045*aged*aged){const double ex=std::abs(a-x-.5),ey=std::abs(b-y-.5),z=std::max(ex/.36,ey/.33);if(z<1)k=skin::mix(k,Wool[(c.wool+1+(x&1))%4]*(z>.9?.55:1.),skin::keep(.5,px));}}
    // Threadbare places where wind and ropes rub: the nap is gone, the brown ground shows. On the great bells whole lengths have been let in again.
    {const double rub=std::clamp(4.*(noise3(p,c.big?5.5:2.3,id%997+41)-.60),0.,1.);k=skin::mix(k,P{.215,.150,.095}*(.6+.5*tone),rub*(.25+.45*aged));}
    if(c.big){const double a=u/6.5+.37*gore,q=p.y/5.;const int x=int(std::floor(a)),y=int(std::floor(q));if(skin::rnd(x+gore*17,y,int(c.house&65535)+29)<.10){const double w=.24+.22*skin::rnd(x,y,gore+31),v=.22+.24*skin::rnd(y,x,gore+37),tilt=.5*(skin::rnd(x,y,gore+51)-.5),A=a-x-.5,Q=q-y-.5,ragged=.16*(noise3(p,.9,id%983+53)-.5),z=std::max(std::abs(A+tilt*Q)/w,std::abs(Q-tilt*A)/v)+ragged;if(z<1)k=skin::mix(k,Wool[1+int(2.99*skin::rnd(x+y*7,gore,43))]*(z>.96?.5:1.),.45+.35*skin::rnd(y,x,gore+57));}}
    // Soot from the pipe lies on the crown, longest on the lee side.
    if(c.soot>0){const double lee=.5+.5*flat.dot(wind()),far=R/(c.soot*(.45+1.5*lee));k=skin::mix(k,{.030,.027,.025},std::clamp(.92*std::exp(-far*far)*(.6+.8*noise3(p,.8,id%991+47)),0.,.9));}
    // WEATHER ON CLOTH, from three causes: the wind of the cleft, the fire inside, the slope.
    // Fire: a heated house keeps its cloth dry, most under the top of a tier where the warm air stands; a cold or sleeping one freezes over.
    const double heat=c.home?hearth(c.home,c.warm):c.warm?.6:0.,inner=heat*(.30+.70*t),into=-flat.dot(wind()),lee=std::max(0.,-into);
    // Rime: fog of the cleft freezes onto what faces the wind, in feathers and broken plates; it thins out round the flanks. In the lee only a breath of hoar, and only on cold cloth.
    const double kb=skin::keep(.85,px),kc=skin::keep(.13,px),ke=skin::keep(.022,px),rb=noise3({p.x,p.y*.20,p.z},.75,103)-.5,rc=noise3({p.x,p.y*.45,p.z},.13,105)-.5,re=noise3(p,.022,107)-.5;
    // Every house has its own load: where it hangs in the draught, when it was last beaten clean. The great cloths move in the wind and throw their rime off in plates as wide as a room.
    const double load_=skin::rnd(int(c.home&65535),11,74),u_way=(gore+g)*2*M_PI*std::max(c.a,c.b)/c.n;
    const double beaten=skin::rnd(gore,int(c.house),91),swell=skin::noise(u/(c.big?2.1:1.1),p.y/11,id+47)-.5;      // people beat the frost off some lengths; it grows first on what stands out: folds and seams
    const double grown=feathers(p,c.big?1.3:.8,id%991+101,px),kd_=skin::keep(1.5,px),fold_=swell*2*(flat.y>0?1.:.4);      // it keeps to the back of a fold, where the wind lets go
    const double stands=.30*std::exp(-side/.30)*skin::keep(.6,px)+.34*std::exp(-low/(c.big?.9:.45)),      // seams and the cloth over a hoop stand out into the wind
        meant=1.20*std::max(0.,into+.12)+.95*(flat.y-.10)+.26*kd_*fold_+stands+.22*swell*skin::keep(1.5,px)+.22*(beaten-.5)-(beaten<.22?.16:0.)-.85*inner-.18+1.05*(load_-.5)-(c.big?.10+.42*std::clamp((skin::noise(u_way/9.,p.y/15,id+39)-.42)*3.2,0.,1.):0.),lean_=std::clamp((flat.y+.10+.10*kd_*fold_)*2.6,0.,1.),body_=std::clamp(.5+(meant-.50+.27*grown)*1.6,0.,1.),crust=.78*(.24+.76*lean_)*body_*std::clamp(.30+.70*body_+1.5*(.55-body_)*body_*4*grown,0.,1.),hoar=.20*(1-.80*heat)*std::clamp(.50+1.3*grown,0.,1.);      // in the lee a breath of hoar, most on cold cloth
    const double U=(gore+g)*2*M_PI*std::max(c.a,c.b)/c.n;      // way round the whole tent: weather does not begin anew at each seam
    // Snow: lies where cloth lies back, blown off to windward, dropped in the lee; it thins out upwards in tongues, and where a length has let go there is a bare track.
    const double back=(c.b-c.a)/std::max(.1,h),lies=std::clamp((.65*back/std::sqrt(1+back*back)+.35*flat.y-.05)*2.6,0.,1.),load=(.45+1.10*lee+.35*std::max(0.,1-std::abs(into)))*(.45+1.25*load_),tongue=skin::noise(U/(c.big?8.5:2.7),double(id%97),id+31),slid=std::clamp((skin::noise(U/(c.big?6.:1.9),p.y/14,id+35)-.62)*(c.big?4.:9.),0.,1.);
    const double reach=(.10+.22*skin::noise(U/(c.big?2.6:.9),double(id%89),id+32)+(c.big?5.:2.1)*lies*load*tongue*tongue*(1-.45*heat))*(1-.8*slid),edge=.05*(skin::noise(u/.09,p.y/.09,id+33)-.5)*skin::keep(.09,px),snow=.94*std::clamp(lies*3,0.,1.)*std::clamp((reach-low+edge+.55*grown*std::min(1.6,reach))/(.16+.30*reach),0.,1.);
    // Meltwater: runs down from the warm part of a heated house and freezes again on the cold cloth above the hoop, dark and smooth.
    const double glaze=heat*std::clamp((skin::noise(U/.26,p.y/6.5,id+37)-.60)*6*skin::keep(.26,px)+.10,0.,1.)*std::exp(-low/(c.big?4.6:1.5))*(1-snow);
    const double cover=1-(1-snow)*(1-.92*crust)*(1-hoar);
    // Weave: threads of 5 mm, over and under; the wool stands up between them. Folds run from every lashing into the cloth.
    P across=P{-std::sin(th),0,std::cos(th)},up=flat.cross(across);if(up.y<0)up=up*-1.;double a=0,b=0;const double kw=skin::keep(.010,px);if(kw>0){const double x=u/.005,y=p.y/.005;const int ix=int(std::floor(x)),iy=int(std::floor(y));const bool over=(ix+iy)&1;const double fx=x-ix-.5,fy=y-iy-.5;a+=kw*(over?.25:.9)*fx;b+=kw*(over?.9:.25)*fy;k=k*(1+kw*((over?.10:-.10)+.30*(skin::rnd(ix,iy>>3,id+41)-.5)-.55*std::max(std::abs(fx),std::abs(fy))+.2));}
    const double nap=skin::keep(.03,px);if(nap>0){a+=nap*.22*(skin::noise(u/.03,p.y/.03,id+43)-.5);b+=nap*.22*(skin::noise(u/.03,p.y/.03,id+44)-.5);}
    const double pull=std::exp(-side/(.22*wide))*(std::exp(-low/(.16*h))+std::exp(-(h-low)/(.16*h))),kp=skin::keep(.35,px);if(kp>0)a+=kp*.85*pull*std::sin((g<.5?1:-1)*(side*7.5+low*2.2));b+=.05*(skin::noise(u/.8,p.y/.6,id+45)-.5)*skin::keep(.8,px);
    // Slack cloth hangs in folds a metre or two wide.
    const double kd=skin::keep(1.5,px),drape=skin::noise(u/(c.big?2.1:1.1),p.y/11,id+47)-.5,mid=4*t*(1-t);a+=kd*(c.big?.6:.26)*drape*(.4+.6*mid)-.30*(g-.5)*(.35+.65*mid);b-=.14*(t-.5);k=k*(1+.16*kd*drape);
    // Wool is matt and uneven: felted patches, worn places. Light that enters it wanders, so the sunny side is lit softly past the edge.
    k=k*(1+.26*(noise3(p,.9,48)-.5)*skin::keep(.9,px)+.16*(noise3(p,.16,49)-.5)*skin::keep(.16,px));
    normal=(flat+across*a+up*b+sunward()*(.22*std::clamp(flat.dot(sunward())+.6,0.,1.))).unit();k=skin::mix(k,P{.40,.50,.58}*(.75+.5*run),.62*glaze);{const double q=crust/.78,full=.92*q*q*(3-2*q);k=skin::mix(k,P{.69,.725,.76}*(.90+.40*grown+.30*swell),1-(1-full)*(1-hoar));}k=skin::mix(k,{.80,.825,.85},snow);if(crust>.02)normal=(normal+across*(.55*crust*(rb*kb+rc*kc))+P{0,1,0}*(.45*crust*rc*kc)).unit();colour=k;rough=snow>.30?1.25+.2*snow:glaze>.35?.22:.94;(void)cover;(void)re;(void)ke;
    // Lamplight through the wool: brighter where a lamp stands behind it, darker at seams, hoops and floors. The city switches it on with its lamps.
    through=0;if(c.warm){
        // Lamps hang where rooms are: bays round the tier, some lit, some asleep, none exactly in the middle. Halls have fewer and larger ones.
        const double L=c.big?2.:1.,F=3.6*L,W=2*M_PI*R/c.cells,pos=(th/(2*M_PI)+c.phase)*c.cells,lev=(p.y-c.foot)/F;const int x=int(std::floor(pos)),y=int(std::floor(lev));const double up_=(lev-y)*F;double l=0;
        for(int j=-1;j<=1;++j){const int q_=((x+j)%c.cells+c.cells)%c.cells;if(skin::rnd(q_,y,c.house+51)>.56)continue;const double dx=(pos-(x+j)-.5-.5*(skin::rnd(q_,y,c.house+52)-.5))*W,dy=up_-F*(.52+.22*skin::rnd(q_,y,c.house+54)),q=(dx*dx+dy*dy)/(L*L),end=std::max(0.,1-dx*dx/(1.25*W*1.25*W));const double g_=skin::rnd(q_,y,c.house+53);l+=(.14+.55*g_+2.3*g_*g_*g_*g_)*(.55*std::exp(-q/.7)+.75/(1+.55*q))*end*end;}
        // A hall is one high room: its lamps stand on the galleries, the cloth above them fades upwards, and only the folds and lengths divide it.
        const double tall=p.y-c.foot;if(c.big)l=.05+.50*std::exp(-tall/7.)+1.25*l;
        // Whole storeys sleep or stand empty, some are dim; behind a kitchen or a hall where people sit the cloth is bright over many bays, and nobody hangs lamps by the metre.
        {const double st=skin::rnd(y,int(c.house&65535),431),away=(th/(2*M_PI)+c.phase)*(c.big?5.:3.),busy=skin::noise(away+7.3*y,double(y)*3.1,int(c.house&65535)+433);l*=(st<.20?.10:st<.42?.42:st>.86?1.75:1.)*(.30+1.55*std::clamp((busy-.30)*2.3,0.,1.));}
        const double part=.07+1.45*std::clamp((noise3(p,13*L,57)-.36)*2.8,0.,1.);
        // Who stands between lamp and cloth throws a shadow on it.
        const double kp_=c.big?0.:skin::keep(.5,px);double who=0;if(kp_>0){const double a_=(th/(2*M_PI)+c.phase)*c.cells*L,h_=(p.y-c.foot)/3.6;const int i=int(std::floor(a_)),v=int(std::floor(h_));if(skin::rnd(i,v,c.house+61)<.24){const double dx=(a_-i-.35-.3*skin::rnd(i,v,c.house+62))*W/L,h=(h_-v)*3.6/(1.02+.2*skin::rnd(i,v,c.house+63)),lean_=dx-.10*h*(skin::rnd(i,v,c.house+64)-.5);const auto blob=[&](double ax,double ay,double cy){return std::clamp((1-std::hypot(lean_/ax,(h-cy)/ay))*3.+.4,0.,1.);};who=std::max({blob(.27,.62,1.02),blob(.13,.17,1.70),h<.8?blob(.20,.85,.35):0.});}}
        const double edge_=std::min(up_,F-up_),beam=c.big?1-.55*std::exp(-edge_/.45):1-.7*std::exp(-edge_/.12)*skin::keep(.2,px),rib=1-.45*std::exp(-side/(c.big?.55:.22))*skin::keep(c.big?.5:.2,px),thick=c.wool==0?1.:c.wool==1?.62:c.wool==2?.22:.80,fold=(1-.45*std::min(1.,pull)*std::abs(std::sin(side*7.5+low*2.2))*kp)*(1+.75*kd*drape)*(1+.35*(run-.5)*kr);
        through=1.35*(.03+l*part)*(c.big?.62+.55*tone:.85+.25*tone)*beam*(1-.55*share)*(1-.5*std::exp(-std::min(low,h-low)/.12))*fold*(1-.62*who*kp_)*thick*(1-snow)*(1-.6*crust)*rib*(skin::rnd(int(c.home&65535),3,71)<.15?.05:.30+1.15*skin::rnd(int(c.home&65535),4,71));
        // A great tent is sewn from lengths of cloth, no two woven alike, each lapped over the next; between its ropes it hangs away from the lamps' side, and slack cloth lies in swags from rope to rope. By night all of that shows in the light that comes through.
        if(c.big){const double hang=2*g-1,down=p.y/1.9+skin::rnd(gore,int(c.house&65535),441)*7+.10*hang*hang,length=std::floor(down),lap=std::min(down-length,length+1-down)*1.9,kb_=skin::keep(1.9,px),each=skin::rnd(gore,int(length),int(c.house&65535)+443)-.5;
            const double swag=skin::noise((p.y+.16*wide*(1-hang*hang))/.85,double(gore)*3.7+.6*hang,int(c.house&65535)+445)-.5,slack_=.35+1.3*skin::rnd(gore,int(length/4),int(c.house&65535)+447);
            through*=(1+.62*each*kb_)*(1-.38*std::exp(-lap/.09)*skin::keep(.18,px))*(1.12-.40*std::pow(std::abs(hang),2.4))*(1+.55*swag*slack_*(1-.6*std::abs(hang))*skin::keep(.85,px));}
        // Smoke has gathered under the top of every tier, most in old houses.
        const double soot=std::clamp((t-.45)*1.3,0.,1.)*(.25+.75*skin::rnd(int(c.home&65535),5,72))*(.5+noise3(p,3.,59));through*=1-.62*std::min(1.,soot);
        // What burns there: tallow, fat lamps, gas with a mantle, a few cold tubes from the ships. The whole tens tell the city which.
        const double u_=skin::rnd(int(c.home&65535),7,73);through=std::min(9.,through)+10*(u_<.30?0:u_<.62?1:u_<.88?2:3);}
}
inline Surface look(const Solid& s,int mat,P p,P n,double px,P d=P{0,0,0}){      // d: the way the eye looks, unit, in the same frame; 0: not known
    switch(mat){
    case Ice:return s.kind==Box?iceLook(p,n,px,.2,0):iceLook({p.x,p.y*.08,p.z},n,px,.5,0);case Drift:{Surface r=iceLook({p.x,p.y*.08,p.z},n,px,.1,0);const double crust=std::clamp(.62+.5*(noise3(p,.8,61)-.5)+.25*n.y,.35,.95);r.colour=skin::mix(r.colour,P{.60,.63,.65}*(.80+.3*noise3(p,.22,62)),crust);r.rough=std::max(r.rough,.75);return r;}      // only a block cut from the wall shows its year layers; poured water froze in one piece
    case Rope:return rope(s,p,n,px);case Soot:return soot(s,p,n,px);case Alloy:return alloy(s,p,n,px);case Deck:return std::abs(n.y)>.5?deck(s,p,n,px,d):shell(s,ShellBare,p,n,px);
    case Hide:case FeltGrey:case FeltRed:case FeltOchre:case FeltBlue:case FeltMoss:return felt(s,mat,p,n,px,d);default:return n.y>.72?deck(s,p,n,px,d):shell(s,mat,p,n,px);}
}
}
