#pragma once
#include "lots.hpp"
#include "civ/colour/building.hpp"
#include <array>
#include <map>
#include <vector>
#include <functional>
#include <vector>
// What a built surface is made of: surface properties only. No light, no sky, no ambient term, no haze in this file.
// The light comes from ONE call elsewhere (later peri::geo::groundLight), the same as for the rock beside it.
// Three scales each: body (metres: stains, lifts, repairs), joints (decimetres), grain (centimetres and below).
// Every pattern fades into its own MEAN once it is finer than the pixel, so near and far agree and nothing jumps.
#include "bodies.hpp"
namespace civ {
// A material only says WHAT glows, its tint and a number 0..1 for the room. How bright that is, by day and by night, is decided in the light code.
enum Source {Unlit,HomeWindow,ShopWindow,LampBody,WorkWindow};     // work: offices, workshops, halls
// flat: the true outward normal (horizon, ray start, side); normal: the fine one (sky, the one cosine, reflection). groundLight takes both.
struct Surface {P colour{.5,.5,.5},flat{0,1,0},normal{0,1,0},tint{1,1,1};int source=Unlit;double room=0;double rough=.8,metal=0,through=0;};     // linear; through: share of light let through
struct Weather {double age=.4,wet=.3,use=.3,dust=.3;P stone{.46,.36,.25};};      // 0..1 each; stone: colour of the rock at this place
// Vesper, trial of rock: stone and brick become the lava stones of worlds (ofStone), paving and plaster only change their colour (ofWorld). There is no pale stone on a world of
// lava. Every pattern keeps its joints and grain; only its colour moves to the basalt, ash and slag of the place.
inline constexpr int Snow=61;      // snow that people or wind left on built things of Glacia; the colour is that of the snow on the crag (my-forms.hpp), so roof and rock match
inline bool lavaWorld=false;
inline std::function<double(double,double)> footAt;      // height of the ice at the foot of the walls, set while the place loads; unset: 0
inline bool iceWorld=false;      // Glacia, and PERI_CIV_FROST=1: damp, ice, frost and smoke on masonry (iceWorn)
// Landing places: where engines burn the paving, and how far the platform reaches. Set by whoever builds one (civ/rock/bow.hpp) while the city is loaded, only read afterwards. In the city's frame.
struct Burnt {P at;double r,edge;};      // r: reach of the soot; edge: radius of the platform for the ash along its rim, 0 = none
inline std::vector<Burnt> burnt;
inline void burn(P at,double r,double edge=0){for(const Burnt& q:burnt)if((q.at-at).size()<.01&&q.r==r)return;burnt.push_back({at,r,edge});}
namespace skin {
inline double rnd(int a,int b,unsigned c=0){unsigned h=unsigned(a)*0x9e3779b1u^unsigned(b)*0x85ebca6bu^c*0xc2b2ae35u;h^=h>>15;h*=0x2c1b3c6du;h^=h>>12;h*=0x297a2d39u;h^=h>>15;return h/4294967296.;}
inline double soft(double x){x=std::clamp(x,0.,1.);return x*x*(3-2*x);}
inline double noise(double x,double y,unsigned k){const int i=int(std::floor(x)),j=int(std::floor(y));const double u=soft(x-i),v=soft(y-j);return (rnd(i,j,k)*(1-u)+rnd(i+1,j,k)*u)*(1-v)+(rnd(i,j+1,k)*(1-u)+rnd(i+1,j+1,k)*u)*v;}
inline double keep(double size,double px){return soft(1.5-2*px/size);}            // 1: pattern of this size visible, 0: only its mean
// Centred noise in octaves from `size` metres down; each octave leaves on its own when too fine.
inline double grain(double a,double b,double size,int n,double px,unsigned k){double s=0,w=.5;for(int i=0;i<n;++i){const double f=keep(size,px);if(f<=0)break;s+=w*f*(noise(a/size,b/size,k+i)-.5);size*=.47;w*=.62;}return s;}
inline P mix(P a,P b,double t){return a+(b-a)*t;}
// Pattern of joints: distance to the nearest joint, and which stone. bond: shift of every other row.
struct Tile {double edge;int i,j;double u,v;};
inline Tile tiles(double a,double b,double w,double h,double bond){Tile t;t.j=int(std::floor(b/h));const double x=a/w+(t.j&1?bond:0);t.i=int(std::floor(x));t.u=(x-t.i)*w;t.v=(b/h-t.j)*h;t.edge=std::min({t.u,w-t.u,t.v,h-t.v});return t;}
// A joint of width g, seen through a pixel px: exact mean when finer than it. w,h: size of one stone.
inline double joint(const Tile& t,double g,double px,double w,double h){const double wide=std::max(g,px),k=keep(std::min(w,h),px),line=(1-soft((t.edge-g*.5)/std::max(.002,wide*.6)))*std::min(1.,g/wide*1.2);return line*k+(1-k)*std::min(1.,g*(1/w+1/h));}
}
// Which stone the kit's stone is on this world. Numbers of worlds/engine/wall-rock.hpp: 55 lava stone, 56 ash brick, 57 slag, 59 cast basalt, 60 pale sinter.
inline int ofStone(int mat){if(!lavaWorld)return mat;switch(mat){case WallLow:case WallUp:case Ashlar:case Quarry:return 55;case Brick:return 56;case Granite:case Cast:return 59;case Sinter:return 56;default:return mat;}}
// The colour of the place on a finished surface; called once, where the city puts all surfaces together, whichever module made them.
inline void ofWorld(int mat,Surface& s){
    if(mat==Snow){s=Surface{{.80,.85,.90},s.flat,s.flat};s.rough=.67;return;}
    if(!lavaWorld)return;
    const auto to=[&](P c,double mean,double k){const double l=(.2126*s.colour.x+.7152*s.colour.y+.0722*s.colour.z)/mean;s.colour=skin::mix(s.colour,c*std::clamp(l,.25,2.6),k);};
    switch(mat){
    case Rock:to({.082,.076,.074},.35,1);break;                                                                        // cut with tools, no joints
    case Lime:case Sand:to({.13,.115,.105},.42,1);break;
    case Slab:case Pave:to({.105,.098,.094},.31,1);break;
    case Concrete:to({.15,.14,.135},.36,1);break;
    case White:case Plaster:case Bone:case Pale:to({.31,.265,.225},.55,.85);break;                                     // ash plaster
    case Earth:case Clay:case Tuff:to({.19,.135,.105},.36,.8);break;
    case Saffron:to({.60,.49,.075},.273,1);break;                                                                     // raw sulphur (civ/rock/sulphur.hpp), and cloth dyed with it
    default:break;}
}
// What years over the lava do to masonry there; p in the city's frame, y = 0 is the lake or the foot of the place. Soot clouds are thickest low down, dark runs
// follow the fall of the wall, undersides turn rust red, grey ash lies on what faces up. Only the colour of the surface; every pattern fades to its mean.
inline double cloud3(double x,double y,double z,unsigned k){const double f=std::floor(z),t=skin::soft(z-f);return skin::noise(x,y,k+unsigned(int(f)*7919))*(1-t)+skin::noise(x,y,k+unsigned((int(f)+1)*7919))*t;}
// What years at the edge of the ice do to masonry; p in the city's frame, y = 0 about the ice at the foot. Water rises in the wall and darkens it, freezes out as white frost above, leaves tide lines where the
// ice once stood; dark runs under ledges; smoke; snow dust on what faces up. Every pattern fades to its mean, only the colour and gloss of the surface change.
inline void iceWorn(int mat,P p,P n,double px,Surface& s){
    double k=0;switch(mat){case Ashlar:case Quarry:case Granite:case Cast:case Brick:case Lime:case Sand:case WallLow:case WallUp:case Concrete:k=1;break;case Slab:case Pave:k=.6;break;default:return;}
    const double big=cloud3(p.x/13,p.y/19,p.z/13,911),mid=cloud3(p.x/2.7,p.y/3.1,p.z/2.7,923),fine=cloud3(p.x/.34,p.y/.30,p.z/.34,929),km=skin::keep(2.7,px),kf=skin::keep(.34,px),m=(mid-.5)*km,e=(fine-.5)*kf;
    if(n.y>.6){const double lies=std::clamp((big+.8*m+.7*e-.42)*5,0.,1.);s.colour=skin::mix(s.colour,{.72,.77,.82},.62*k*lies);return;}
    const double y=p.y-(footAt?footAt(p.x,p.z):0.),rise=2.6+4.5*(big-.35)+2.2*m,wet=std::clamp((rise-y)/1.6,0.,1.),smoke=std::clamp((big-.44)*2.6+.8*m,0.,1.);
    double run=.2;const double kr=skin::keep(.8,px);if(kr>0){const double r=cloud3(p.x/.8,p.y/15,p.z/.8,937)*.65+cloud3(p.x/.23,p.y/5,p.z/.23,941)*.35;run=run*(1-kr)+kr*skin::soft((r-.50)*4.4);}
    s.colour=s.colour*(1-k*(.34*wet+(1-wet)*(.26*smoke+.30*run)));s.colour=skin::mix(s.colour,{.150,.120,.082},k*.30*run*std::clamp((big-.40)*4,0.,1.));                      // iron and lime washed out of the joints
    const double line=y-rise-.35-.5*e,band=std::exp(-line*line/(line>0?1.1:.10)),sharp=std::clamp((.62*band+.62*(fine-.5)*kf+.5*m-.30)*(2.2+5*kf),0.,1.),frost=band<.02?0:sharp;      // crusts with an edge, not a mists.colour=skin::mix(s.colour,{.66,.72,.78},.60*k*frost);
    double tide=0;for(int i=0;i<3;++i){const double h=.7+1.15*i+1.1*(big-.5)+.22*m,d=(y-h)/(.05+.7*px);tide=std::max(tide,std::exp(-d*d)*std::min(1.,.05/(.05+.7*px)));}s.colour=skin::mix(s.colour,{.58,.66,.72},.6*k*tide*std::clamp(.7+1.8*e,0.,1.));
    const double glaze=std::clamp((1.1+1.6*m+.9*e-y)*1.6,0.,1.);s.colour=skin::mix(s.colour,{.34,.46,.53},.55*k*glaze);s.rough=s.rough*(1-.6*k*glaze)+.30*.6*k*glaze;      // a skin of clear ice at the very foot
}
inline double acid=0;      // 0..1: how much acid gas drifts through the place; set by whoever builds it. It eats soot, and leaches dark lava stone to white silica and ochre clay, from the wind's side and in patches
// Where gas or molten sulphur gets out beside a wall: told by whoever builds the spout, read by every surface near it. In the city's frame.
struct Fume {P at;double r;};
inline std::map<std::array<int,3>,std::vector<Fume>>& fumes(){static std::map<std::array<int,3>,std::vector<Fume>> m;return m;}      // filled while the place is loaded, only read afterwards
inline void fume(P at,double r){const auto c=[](double v){return int(std::floor(v/8));};for(int i=c(at.x-r);i<=c(at.x+r);++i)for(int j=c(at.y-2.5*r);j<=c(at.y+r);++j)for(int k=c(at.z-r);k<=c(at.z+r);++k){auto& l=fumes()[{i,j,k}];bool have=false;for(const Fume& q:l)have|=(q.at-at).size()<.01;if(!have)l.push_back({at,r});}}
// Raw sulphur: needles and powder, never one flat yellow. Lemon where it is fresh and broken, nearly white where dust lies on it, orange brown where it stayed hot, slag and ash trodden in.
#include "civ/rock/snowlie.hpp"
inline void rawSulphur(P p,P n,double px,Surface& s){
    const double big=cloud3(p.x/1.7,p.y/1.1,p.z/1.7,1201),mid=cloud3(p.x/.31,p.y/.31,p.z/.31,1213),fine=cloud3(p.x/.045,p.y/.045,p.z/.045,1217),km=skin::keep(.31,px),kf=skin::keep(.045,px),m=(mid-.5)*km,e=(fine-.5)*kf;
    P c=skin::mix({.60,.52,.060},{.52,.31,.045},std::clamp((big-.55)*3+.9*m,0.,.75));c=skin::mix(c,{.62,.59,.38},std::clamp(.55*std::max(0.,n.y)+(.5-big)*1.3+1.2*m+.7*e,0.,.42));
    c=skin::mix(c,{.16,.135,.11},std::clamp((mid*km+.5*(1-km)-.72)*3+.8*e,0.,.35));double needle=0;const double kn=skin::keep(.012,px);if(kn>0)needle=kn*(cloud3(p.x/.012,p.y/.05,p.z/.012,1223)-.5);
    s.colour=c*(1+.55*e+.5*needle);s.rough=std::clamp(.72-.5*needle+.25*std::max(0.,n.y),.35,.95);
}
// Walls, rails and paving beside a spout: yellow crust close by, powder further out, pale at its edge, long runs downwards; metal rusts through under it.
inline void fumed(int mat,P p,P n,double px,Surface& s){
    const auto& m=fumes();if(m.empty())return;const auto c=[](double v){return int(std::floor(v/8));};const auto it=m.find({c(p.x),c(p.y),c(p.z)});if(it==m.end())return;double k=0;
    for(const Fume& q:it->second){const double dx=p.x-q.at.x,dz=p.z-q.at.z,dy=p.y-q.at.y,l=std::sqrt(dx*dx+dz*dz)/q.r,down=dy<0?-dy/(2.5*q.r):dy/q.r;k=std::max(k,1-std::sqrt(l*l+down*down));}
    if(k<=0)return;const double big=cloud3(p.x/.9,p.y/2.6,p.z/.9,1301),run=cloud3(p.x/.16,p.y/3.1,p.z/.16,1307),fine=cloud3(p.x/.05,p.y/.05,p.z/.05,1319),kr=skin::keep(.16,px),kf=skin::keep(.05,px),g=k*1.5+1.1*(big-.5)+.7*(run-.5)*kr*(1-std::abs(n.y))+.35*(fine-.5)*kf-.35;
    const bool metal=mat==Rust||mat==Plate||mat==Dark||mat==Sheet||mat==SheetBare||mat==Copper||mat==Bronze;if(metal)s.colour=skin::mix(s.colour,{.17,.072,.030},std::clamp(k*1.4+.5*(big-.5),0.,.8));
    const double pale=std::clamp(g*2.2,0.,1.),deep=std::clamp((g-.42)*2.6,0.,1.);s.colour=skin::mix(s.colour,skin::mix({.60,.58,.40},{.64,.50,.045},deep)*(1+.4*(fine-.5)*kf),.85*pale);s.rough=s.rough+(.85-s.rough)*pale;
}
// Houses near the acid are washed with lime and earth every few years. Which colour a household has comes from the one building colour (civ/colour/building.hpp); the place only says what rock lies there and who lives on it.
inline building::Site townSite;      // set by whoever builds the town
// What the air does to a house wall in a year: ash splashed up from the street, a dark tide mark on it, soot and yellow bloom on the side that looks to the gas, runs from the eaves. The gas comes from the middle of the place.
inline void weathered(P p,P n,double px,Surface& s){
    const auto f=lots().at.find(Lots::cell(p.x,p.z));if(f==lots().at.end())return;const Lots::Lot* q=nullptr;double least=.9;for(int i:f->second){const Lots::Lot& l=lots().all[size_t(i)];if(p.y<l.y-1||p.y>l.y+l.high+4)continue;const double a=p.x-l.x,b=p.z-l.z,e=std::max(std::abs(a*l.c-b*l.s)-l.hx,std::abs(a*l.s+b*l.c)-l.hz);if(e<least){least=e;q=&l;}}if(!q)return;
    const double up=p.y-q->y,down=q->y+q->high-p.y,dist=std::max(1.,std::sqrt(p.x*p.x+p.z*p.z)),lee=std::clamp(-(n.x*p.x+n.z*p.z)/dist*.8+.2,0.,1.),own=.65+.7*building::luck(q->number,131);
    const double along=std::abs(n.x)>std::abs(n.z)?p.z:p.x,big=cloud3(p.x/2.2,p.y/1.5,p.z/2.2,1701),run=cloud3(along/.23,p.y/4.5,7.5,1709),wide=cloud3(along/.9,p.y/6.,3.5,1721),fine=cloud3(p.x/.07,p.y/.07,p.z/.07,1723),kr=skin::keep(.23,px),kf=skin::keep(.07,px);
    const double foot=std::clamp(1.25-up/(1.1+1.5*big)+.5*(fine-.5)*kf,0.,1.)*.75,eaves=std::clamp(1-down/(1.2+3.6*wide),0.,1.)*std::clamp(.35+1.5*((run-.5)*kr+.6*(wide-.4)),0.,1.)*.6,smoke=lee*std::clamp(.20+1.1*(big-.35)+.5*(run-.5)*kr,0.,.75);
    const double dirt=std::clamp(own*(1-(1-foot)*(1-eaves)*(1-smoke)),0.,.88);s.colour=skin::mix(s.colour,P{.062,.050,.046}+s.colour*.22,dirt);
    const double bloom=lee*std::clamp((wide*.6+big*.4-.50)*3.4+.5*(fine-.5)*kf,0.,.7)*own;s.colour=skin::mix(s.colour,{.44,.36,.10},bloom*.75);s.rough=std::max(s.rough,.85*dirt);
}
inline void washed(int mat,P p,P n,double px,Surface& s){
    if(!townSite.on||std::abs(n.y)>.6||(mat!=Ashlar&&mat!=Quarry&&mat!=Brick&&mat!=Plaster)||lots().all.empty())return;const P in=p-n*.3;const unsigned house=lots().of(in.x,in.y,in.z);if(!house)return;
    if(building::luck(house,97)<.16){weathered(in,n,px,s);return;}      // some leave their stone bare
    building::Coat k=building::coat(townSite,building::Plastered,house);
    if(k.pigment==building::Limewash&&building::luck(house,107)<.38){      // what the vents have burnt, yellow, red and brown earth, lies about here for nothing: most who limewash stir some of it in
        static const int burnt[5]={building::RedEarth,building::YellowEarth,building::Umber,building::RedEarth,building::YellowEarth};k.pigment=burnt[int(building::luck(house,109)*4.999)];
        k.c=building::varied(building::mix(k.c,building::paint(k.pigment).c,.50+.32*building::luck(house,113)),house,0,.10);}
    const P tone{k.c.x,k.c.y,k.c.z};const double mean=mat==Brick?.075:.095,l=(.2126*s.colour.x+.7152*s.colour.y+.0722*s.colour.z)/mean;
    const double big=cloud3(p.x/3.1,p.y/4.3,p.z/3.1,1511),mid=cloud3(p.x/.62,p.y/.8,p.z/.62,1523),fine=cloud3(p.x/.09,p.y/.12,p.z/.09,1531),km=skin::keep(.62,px),kf=skin::keep(.09,px),old=.25+.55*building::luck(house,101);
    const double g=.62*big+.38*(mid*km+.5*(1-km))+.16*(fine-.5)*kf,cover=std::clamp(1.18-2.6*std::max(0.,g-(.72-.30*old)),.10,.96);      // where it flaked off the stone shows, in patches with an edge
    s.colour=skin::mix(s.colour,tone*(std::clamp(1+.30*(l-1),.72,1.18)*(1-.12*old)),cover);s.rough=std::max(s.rough,.88*cover);weathered(in,n,px,s);
}
// The streets are laid with what broke off the plain: flat pieces of crust of every size, no two alike, bedded in ash; trodden smooth in the middle, the joints full.
inline void trodden(P p,P n,double px,Surface& s){
    if(!townSite.on||n.y<.8)return;const double size=.52,u=p.x/size,w=p.z/size;const int i0=int(std::floor(u)),j0=int(std::floor(w));double f1=9,f2=9;unsigned id=0;
    for(int j=j0-1;j<=j0+1;++j)for(int i=i0-1;i<=i0+1;++i){const unsigned h=unsigned(i)*73856093u^unsigned(j)*19349663u;const double du=i+.5+.42*(2*building::luck(h,3)-1)-u,dw=j+.5+.42*(2*building::luck(h,5)-1)-w,d=std::sqrt(du*du+dw*dw);if(d<f1){f2=f1;f1=d;id=h;}else f2=std::min(f2,d);}
    const double ks=skin::keep(size,px),kj=skin::keep(.07,px),big=cloud3(p.x/2.7,0,p.z/2.7,1607),fine=cloud3(p.x/.06,0,p.z/.06,1613),gap=(f2-f1)*size,joint=std::clamp((.045+.05*big-gap)/.03,0.,1.)*kj,mean=.2126*s.colour.x+.7152*s.colour.y+.0722*s.colour.z,l=.55+.45*std::clamp(mean/.10,.5,1.4);
    P c=skin::mix({.088,.076,.078},{.125,.098,.082},building::luck(id,7)*ks+.5*(1-ks))*(l*(1+ks*.34*(building::luck(id,11)-.5)));c=c*(1+.35*(fine-.5)*skin::keep(.06,px));const P ash{.155,.140,.135};
    c=skin::mix(c,ash,std::max(joint*.85,std::clamp((big-.56)*2.6+.5*(fine-.5)*skin::keep(.06,px),0.,.6)));s.colour=c;s.rough=std::max(.62,s.rough)+(.95-std::max(.62,s.rough))*joint;
}
inline void leached(int mat,P p,P n,double px,Surface& s){
    double k=0;switch(mat){case WallLow:case WallUp:case Ashlar:case Quarry:case Granite:case Cast:case Rock:k=1;break;case Slab:case Pave:case Brick:case Concrete:k=.55;break;case White:case Plaster:case Bone:case Pale:k=.8;break;default:return;}
    if(mat==Slab)trodden(p,n,px,s);
    const double big=cloud3(p.x/19,p.y/27,p.z/19,1409),mid=cloud3(p.x/2.3,p.y/3.7,p.z/2.3,1423),fine=cloud3(p.x/.21,p.y/.33,p.z/.21,1427),km=skin::keep(2.3,px),kf=skin::keep(.21,px),g=std::clamp((big-.30)*1.9+.9*(mid-.5)*km+.35*(fine-.5)*kf,0.,1.);
    if(mat==White||mat==Plaster||mat==Bone||mat==Pale){s.colour=skin::mix(s.colour,{.50,.465,.385},acid*k*(.55+.35*g));washed(mat,p,n,px,s);return;}      // limewash every spring, against the acid
    s.colour=skin::mix(s.colour,skin::mix({.36,.345,.31},{.33,.25,.15},std::clamp((mid-.55)*2.2*km+.12,0.,.6)),acid*k*.72*g);
    washed(mat,p,n,px,s);
}
// A works hall is never one age. Told by whoever builds it (frame, half sizes, crown, bays): which bays were rendered, rebuilt, clad again and when; runs of rust below eaves and sills; sheets nailed over what leaked.
struct HallAge {P at;double c,s,hx,hz,crown;int bays;unsigned seed;int job;};
inline std::vector<HallAge>& hallAges(){static std::vector<HallAge> v;return v;}      // filled while the place is loaded, only read afterwards
inline void aged(int mat,P p,P n,double px,Surface& s){
    const bool stone=mat==Ashlar||mat==Plaster||mat==Tuff||mat==Bone||mat==Brick||mat==Granite||mat==Quarry,sheet=mat==SheetBare||mat==SheetSlate||mat==SheetOchre;
    if(mat==Slab&&n.y>.8){      // the deck round a hall: soot and drips along the wall, a trodden lane swept by feet, yellow dust from the carts, grease where their wheels run (track 6.35 m from the wall, rails .42 to each side: sulphur.hpp)
        for(const HallAge& h:hallAges()){if(std::abs(p.y-h.at.y)>.2)continue;const double dx=p.x-h.at.x,dz=p.z-h.at.z,x=h.c*dx-h.s*dz,z=h.s*dx+h.c*dz,d=std::abs(z)-h.hz;if(std::abs(x)>h.hx+1||d<0||d>8.2)continue;
            const double big=cloud3(x/2.6,1.5,z/1.7,2251),mid=cloud3(x/.55,2.5,z/.33,2267),fine=cloud3(p.x/.06,3.5,p.z/.06,2269),drag=cloud3(x/2.4,4.5,z/.05,2273),km=skin::keep(.33,px),kf=skin::keep(.06,px),kd=skin::keep(.05,px),t=d-6.35,b=std::abs(t);const auto hump=[](double v){return std::exp(-v*v);};
            const double grime=std::clamp(hump(d/1.1)*(.35+1.1*big)+.35*(mid-.5)*km,0.,.72),walked=hump((d-4.3)/.85),dust=std::clamp((hump(t/1.05)*.95-.35*walked)*(.25+1.5*big)+.8*(mid-.5)*km*hump(t/1.4)+.3*(fine-.5)*kf-.22,0.,.78),grease=hump((b-.58)/.075)*skin::keep(.075,px)*(.45+.5*drag),scrape=walked*kd*std::max(0.,drag-.56)*2.2;
            s.colour=skin::mix(s.colour,P{.045,.036,.032},grime);s.colour=s.colour*(1+.16*walked+.5*scrape);s.colour=skin::mix(s.colour,skin::mix({.40,.325,.13},{.55,.46,.10},mid),dust);s.colour=skin::mix(s.colour,P{.030,.026,.024},std::clamp(grease,0.,.8));s.rough=std::clamp(s.rough+.2*dust-.25*grease-.12*walked,.3,.95);return;}
        return;}
    if(!stone&&!sheet)return;
    for(const HallAge& h:hallAges()){const double dx=p.x-h.at.x,dz=p.z-h.at.z,x=h.c*dx-h.s*dz,z=h.s*dx+h.c*dz,y=p.y-h.at.y;if(std::abs(x)>h.hx+6||std::abs(z)>h.hz+4||y<-.2||y>h.crown+22)continue;
        const auto luck=[&](int a,int b){return building::luck(h.seed*977u+unsigned(a)*131u,unsigned(b));};const double was_=.2126*s.colour.x+.7152*s.colour.y+.0722*s.colour.z,w=2*h.hx/h.bays,u=std::clamp((x+h.hx)/w,0.,h.bays-1e-3);const bool end=std::abs(x)>h.hx-1.2;
        // a hall grew in stretches of two to four bays; each stretch has its own coat and its own years
        int part=0,from=0;for(int i=0;i<h.bays;++i){const int len=2+int(luck(i,3)*2.99);if(u<from+len){part=i;break;}from+=len;}if(end)part=x>0?41:43;
        static const P coat[8]={{.66,.655,.63},{.120,.112,.112},{.42,.255,.095},{.30,.105,.060},{.30,.315,.325},{.58,.49,.17},{.145,.150,.160},{.60,.60,.58}};      // limewash, soot, ochre, iron red, cement grey, sulphur wash, tar, limewash of last year
        static const int endcoat[5]={0,2,3,4,7};const P tone=coat[end?endcoat[int(luck(part,7)*4.999)]:int(luck(part,7)*7.999)],under=skin::mix(coat[int(luck(part,11)*7.999)],tone,.45);const double old=.25+.75*luck(part,13);
        const double along=std::abs(h.c*n.x-h.s*n.z)>.6?z:x,big=cloud3(p.x/4.2,p.y/3.1,p.z/4.2,2203),mid=cloud3(p.x/.7,p.y/.9,p.z/.7,2207),fine=cloud3(p.x/.08,p.y/.10,p.z/.08,2213),km=skin::keep(.7,px),kf=skin::keep(.08,px);
        if(stone&&mat!=Granite){const double l=std::clamp((.2126*s.colour.x+.7152*s.colour.y+.0722*s.colour.z)/.22,.55,1.35),g=.60*big+.40*(mid*km+.5*(1-km))+.14*(fine-.5)*kf,off=std::clamp((g-(.70-.24*old))*4.5,0.,1.);
            s.colour=skin::mix(s.colour,skin::mix(tone,under,off)*(1+(end?1.05:.55)*(l-1)),end?.66:.78);
            // sheets nailed over what leaked: one here, a whole field there, each from another heap
            if(std::abs(n.y)<.5&&y>1.2&&!end){const double sw=1.15,sh=2.05,a=along/sw+.5*(int(std::floor(y/sh))&1),b=y/sh;const int i=int(std::floor(a)),j=int(std::floor(b));const double field=cloud3(p.x/6.5,p.y/5.5,p.z/6.5,2221);
                if(building::luck(unsigned(i)*73856093u^unsigned(j)*19349663u^h.seed,17)<std::clamp((field-.55)*3.4,.02,.62)){static const P tin[5]={{.40,.41,.42},{.25,.105,.045},{.36,.24,.085},{.13,.135,.145},{.15,.29,.235}};const unsigned id=unsigned(i)*83492791u^unsigned(j)*29791u^h.seed;const double ea=std::min(a-i,i+1-a)*sw,eb=std::min(b-j,j+1-b)*sh,seam=skin::keep(.05,px)*std::clamp(1-std::min(ea,eb)/.03,0.,1.),wave=skin::keep(.076,px)*std::cos(along/.076*6.2831853);
                    const int one_=int(luck(part,29)*4.999),two_=int(luck(part,31)*4.999);const P plate=skin::mix(tin[building::luck(id,19)<.74?one_:two_],tone,.30);      // a stretch was clad from one or two heaps, not from all
                    s.colour=plate*((1+.16*wave)*(1-.6*seam)*(.8+.4*building::luck(id,23)));s.rough=.62;
                    // held by nails along every edge, each with its small tear of rust; the edges themselves rusted ragged from below
                    const double low=(b-j)*sh,rag=std::clamp((.10+.30*cloud3(along/.16,y/.4,8.5,2281)-low)/.12,0.,1.);s.colour=skin::mix(s.colour,{.16,.062,.026},.8*rag);
                    if(px<.05){const double na=std::fmod(a*sw+90,.23)-.115,nb=std::min(b-j,j+1-b)*sh-.07,nail=skin::keep(.018,px)*std::clamp(1.4-std::hypot(na,nb)/.014,0.,1.),tear=skin::keep(.02,px)*std::clamp(1-std::abs(na)/.016,0.,1.)*(b-j>.5?std::clamp((nb+.02)/.03,0.,1.)*std::clamp(1-nb/.26,0.,1.):0.);s.colour=skin::mix(s.colour,{.19,.070,.028},.6*tear);s.colour=s.colour*(1-.7*nail);}}
                else{      // the wall under a sheet: its shadow of soot, and what ran off it
                    const int j1=j+1;const double a1=along/sw+.5*(j1&1);const int i1=int(std::floor(a1));if((j1)*sh>1.2&&building::luck(unsigned(i1)*73856093u^unsigned(j1)*19349663u^h.seed,17)<std::clamp((field-.55)*3.4,.02,.62)){const double gone=(j+1-b)*sh,stripe=cloud3(along/.11,y/2.2,9.5,2287);s.colour=s.colour*(1-.45*std::exp(-gone/.10));s.colour=skin::mix(s.colour,{.14,.058,.030},std::clamp((stripe-.42)*3.5,0.,.75)*std::exp(-gone/.85));}}}}
        // rust: from the eaves, from the sill and the hood of every window; narrow, long, broken off where the wall was mended
        if(std::abs(n.y)<.6){const double run=cloud3(along/.19,y/(end?1.7:7.),3.5+part,2237),wide=cloud3(along/1.3,y/(end?2.6:9.),5.5+part,2239),kr=skin::keep(.19,px),r_=.62*wide+.38*(run*kr+.5*(1-kr));const double edge[2][3]={{h.crown*.92,std::max(9.6,h.hz+3.4)+.4,6.3},{h.hz*.9+3.55,10.1,5.55}};double near_=1e9;for(double top:edge[end])if(top>y)near_=std::min(near_,top-y);const double k=std::clamp(1-near_/((end?.7:1.2)+5*wide),0.,1.);      // every run starts under an edge and ends at the next one
            
            const double holds=end&&stone?std::clamp(1.75-was_/.115,.30,1.25):1.;      // dirt stays in joints and on the dark, rough stones, the smooth pale ones wash clean
            s.colour=skin::mix(s.colour,{.215,.078,.028},std::clamp((r_-.52)*9*holds,0.,1.)*k*(.40+.40*old)*std::min(1.,holds));
            const double soot=std::clamp((y-h.crown*.55)/(h.crown*.6),0.,1.)*(h.job==1?.6:.25)*std::clamp(.3+1.4*(big-.3),0.,1.);s.colour=s.colour*(1-.62*soot);}
        s.rough=std::max(s.rough,.72);fumed(mat,p,n,px,s);return;}
}
inline void wornStone(int mat,P p,P n,double px,Surface& s){
    if(lavaWorld){if(mat==Saffron){rawSulphur(p,n,px,s);return;}fumed(mat,p,n,px,s);}
    if(iceWorld){iceWorn(mat,p,n,px,s);return;}
    if(!lavaWorld)return;
    double k=0;switch(mat){case WallLow:case WallUp:case Ashlar:case Quarry:case Granite:case Cast:case Brick:case Sinter:case Rock:k=1;break;case Concrete:case Lime:case Sand:case Earth:case Clay:case Tuff:k=.8;break;case White:case Plaster:case Bone:case Pale:k=.55;break;case Slab:case Pave:k=.35;break;default:return;}
    const double low=std::exp(-std::max(0.,p.y)/70),big=cloud3(p.x/15,p.y/23,p.z/10,701),mid=cloud3(p.x/3.3,p.y/5,p.z/3.3,733),km=skin::keep(3.3,px),kr=skin::keep(.9,px);const bool wall_=std::abs(n.y)<.6;
    double run=.22;if(wall_&&kr>0){const double r=cloud3(p.x/.9,p.y/17,p.z/.9,761)*.65+cloud3(p.x/.27,p.y/6,p.z/.27,787)*.35;run=run*(1-kr)+kr*skin::soft((r-.47)*4);}else if(!wall_)run=0;
    if(acid>0){leached(mat,p,n,px,s);aged(mat,p,n,px,s);}const double soot=(1-.8*acid)*std::clamp(.20+.40*low+.75*(big-.5)+.35*(mid-.5)*km,0.,.85);s.colour=s.colour*(1-.2*k)*(1-k*(.62*soot+.34*run*(1-soot)));
    if(n.y<.2)s.colour=skin::mix(s.colour,{.105,.052,.034},k*std::clamp(.55*low*(.35-n.y)*(.3+1.4*mid),0.,.45));
    if(n.y>.5)s.colour=skin::mix(s.colour,{.165,.155,.145},k*.35*std::clamp(.3+1.2*(big-.3),0.,1.));
    if(n.y>.9&&(mat==Slab||mat==Pave))s.colour=s.colour*(1+.55*(mid-.5)*km+.40*(cloud3(p.x/.9,p.y/17,p.z/.9,761)-.5)*kr);      // trodden and spilt on; mean stays 1
    if(n.y>.9&&!burnt.empty())for(const Burnt& q:burnt){const double x=p.x-q.at.x,z=p.z-q.at.z,r=std::hypot(x,z),reach=std::max(q.r*2.2,q.edge+.2);if(r>reach||std::abs(p.y-q.at.y)>1.5)continue;
        const double a=std::atan2(z,x)+M_PI,ray=.55*cloud3(a*7,r/3.4,0,811)+.45*cloud3(a*19,r/1.6,0,823)*skin::keep(.25,px)+.225*(1-skin::keep(.25,px)),e=r/(q.r*(.55+.9*ray));      // blown outwards in streaks
        s.colour=skin::mix(s.colour,{.022,.020,.019},.86*std::exp(-e*e));
        if(q.edge>0){const double lies=std::clamp((r/q.edge-.80)*4.5+1.5*(cloud3(p.x/2.1,p.z/2.1,0,839)-.62),0.,1.);s.colour=skin::mix(s.colour,{.185,.172,.160},.8*lies);s.rough=s.rough*(1-lies)+.95*lies;}}
}
// Closer scales (below about 2 cm) come from elsewhere (civ/corner): it may change the surface and the slopes da, db along a, b. Its mean must stay 1.
using Closer=void(*)(Surface& s,double& da,double& db,int mat,P p,P n,P along,P v,double px,unsigned id,const Weather& w);inline Closer closer=nullptr;
// p: point in the part's own metres (so it turns and scales with the part), n: outward normal there, px: pixel size at the
// point in metres, id: seed of this copy. under: metres below the nearest ledge above, or a large number if unknown.
inline Surface surface(int mat,P p,P n,double px,unsigned id,const Weather& w,double under=6){
    using namespace skin;Surface s;s.flat=s.normal=n;
    const bool flat=std::abs(n.y)>.7;const P up=flat?P{0,0,1}:P{0,1,0},along=up.cross(n).unit(),v=n.cross(along);const double a=p.dot(along),b=p.dot(v);const double hue=rnd(int(id),5,3)-.5;
    double da=0,db=0;                                                         // slope of the surface from joints and grain
    auto carve=[&](const Tile& t,double g,double tw,double th,double deep_){       // bevel at joints tilts the normal
        const double k=keep(g*4,px);if(k<=0||t.edge>g*1.5)return;if(t.edge==t.u||t.edge==tw-t.u)da+=(t.u<tw/2?-1:1)*deep_*k;else db+=(t.v<th/2?-1:1)*deep_*k;
    };
    bool mineral=false;double soak=1;
    switch(mat){
    case WallLow:case WallUp:case Lime:case Sand:case Rock:case Ashlar:{                                 // stone of the place: cast in lifts, or cut
        const bool cut=mat==Ashlar;const P base=mat==Lime?mix(w.stone,{.60,.57,.50},.6):w.stone;mineral=true;
        const double W=cut?1.15:3.2,H=cut?.52:1.35;const Tile t=tiles(a+rnd(int(id),1)*7,b,W,H,cut?.5:0);const double j=joint(t,cut?.012:.008,px,W,H),each=(rnd(t.i,t.j,id+9)-.5)*keep(H,px);
        s.colour=base*(1+(cut?.34:.13)*each+.12*hue);if(cut)s.colour=mix(s.colour,P{s.colour.z*1.7,s.colour.y*.95,s.colour.x*.62},.16*(rnd(t.j,t.i,id)-.5)*keep(H,px)+.0);
        const double lift=std::sin(b*1.7+3*noise(a/5,b/2,id))*.03*keep(1.8,px);s.colour=s.colour*(1+lift+.42*grain(a,b,cut?.35:.9,6,px,id+20));
        if(!cut){const double hx=t.u-W/2,hy=t.v-H/2,r=std::hypot(std::abs(hx)-W*.3,hy);s.colour=s.colour*(1-.55*(1-soft((r-.018)/std::max(.006,px)))*keep(.05,px));}   // tie holes
        s.colour=s.colour*(1-.5*j);carve(t,cut?.012:.008,W,H,.5);s.rough=.86;
        da+=.5*grain(a,b,.05,3,px,id+40);db+=.5*grain(b,a,.05,3,px,id+41);break;}
    case Quarry:{mineral=true;const double each=rnd(int(id),7,3)-.5,bedding=noise(a/3,b/.05,id)-.5;                                 // one block from the rock nearby: one hue for the whole wall, only its brightness differs a little; fine beds along the stone, rough face
        s.colour=mix(w.stone,{.33,.30,.25},.5)*(1+.17*each+.42*grain(a,b,.22,5,px,id+20)+.10*bedding*keep(.05,px));da+=.8*grain(a,b,.06,3,px,id+40);db+=.8*grain(b,a,.06,3,px,id+41);s.rough=.9;break;}
    case Granite:{mineral=true;const Tile t=tiles(a+rnd(int(id),1)*5,b+.05*(noise(a/2.3,b/3,id+3)-.5),.82,.36,.5);const double j=joint(t,.02,px,.82,.36),each=(rnd(t.i,t.j,id+9)-.5)*keep(.36,px);              // grey stone of the gorge, rough courses
        s.colour=mix(P{.215,.225,.225},P{.30,.285,.25},.5+each)*(1+.38*each+.1*hue+.5*grain(a,b,.3,6,px,id+20)-.5*j);carve(t,.02,.82,.36,.65);da+=.7*grain(a,b,.07,3,px,id+40);db+=.7*grain(b,a,.07,3,px,id+41);s.rough=.9;break;}
    case Ochre:case Rose:case Pale:case Sage:{mineral=true;const P base=mat==Ochre?P{.60,.385,.155}:mat==Rose?P{.53,.255,.175}:mat==Pale?P{.70,.675,.58}:P{.36,.41,.30};                        // coloured plaster: washed out in bands, patched, stone where it fell off
        s.colour=base*(1+.16*hue+.2*grain(a,b,2.2,7,px,id));const double wash=noise(a/3.7,b/1.1,id+60)-.5;s.colour=mix(s.colour,mix(base,{.62,.58,.50},.6),std::clamp(.5*wash+.25*w.age,0.,.5)*keep(1.1,px)+(1-keep(1.1,px))*.25*w.age);
        const double off=soft((noise(a/1.9+4,b/1.3,id+70)-.93+.2*w.age)*11)*keep(1.3,px);s.colour=mix(s.colour,P{.25,.24,.225},.8*off);da+=.35*grain(a,b,.14,3,px,id);s.rough=.9;break;}
    case Brick:{mineral=true;const Tile t=tiles(a,b,.25,.08,.5);const double j=joint(t,.012,px,.25,.08),e=(rnd(t.i,t.j,id)-.5)*keep(.08,px);s.colour=mix(P{.33,.125,.075},P{.25,.105,.075},.5+e)*(1+.45*e+.12*hue+.3*grain(a,b,1.4,6,px,id));s.colour=mix(s.colour,{.40,.37,.32},.75*j);carve(t,.012,.25,.08,.5);s.rough=.85;break;}
    case Concrete:{mineral=true;const Tile t=tiles(a,b,2.4,.22,.5);const double j=joint(t,.006,px,2.4,.22),lift=soft((noise(a/6,b/2.6,id+8)-.5)*2+.5)-.5;s.colour=P{.36,.365,.355}*(1+.12*hue+.16*lift+.10*(rnd(t.j,int(id),2)-.5)*keep(.22,px)+.3*grain(a,b,.8,6,px,id)-.3*j);carve(t,.006,2.4,.22,.3);s.rough=.82;break;}
    case Pave:{mineral=true;const Tile t=tiles(a,b,.9,.6,.5);const double j=joint(t,.01,px,.9,.6);s.colour=mix(w.stone,{.33,.32,.30},.55)*(1+.3*(rnd(t.i,t.j,id)-.5)*keep(.6,px)+.35*grain(a,b,.6,6,px,id)-.4*j);
        const double worn=w.use*soft(noise(a/2.6,b/9,id+5)*1.6-.4)*keep(2.6,px);s.rough=.82-.3*worn;s.colour=s.colour*(1+.12*worn);carve(t,.01,.9,.6,.4);break;}
    case White:case Plaster:{mineral=true;s.colour=mat==White?P{.68,.66,.60}:mix(w.stone*1.25,{.62,.44,.30},.4);s.colour=s.colour*(1+.14*hue+.14*grain(a,b,.8,6,px,id));                      // lime plaster: panels differ a little, small and rare repairs
        const double patch_=soft((noise(a/.9+9,b/.7,id+70)-.90+.16*w.age)*9)*keep(.7,px);s.colour=mix(s.colour,w.stone*.92,.40*patch_);const double crack=1-soft(std::abs(noise(a/.9,b/.9,id+80)-.5)/std::max(.012,px/.9));s.colour=s.colour*(1-.35*w.age*crack*keep(.9,px));da+=.3*grain(a,b,.12,3,px,id);s.rough=.9;break;}
    case Ceramic:{const Tile t=tiles(a,b,.24,.12,.5);const double j=joint(t,.006,px,.24,.12),e=(rnd(t.i,t.j,id)-.5)*keep(.12,px);s.colour=mix(P{.12,.235,.215},P{.17,.27,.20},rnd(t.i/3,t.j,5)*keep(.24,px)+.5*(1-keep(.24,px)))*(1+.5*e+.30*hue+.3*grain(a,b,.05,3,px,id));s.colour=mix(s.colour,P{s.colour.x*.8,s.colour.y*.95,s.colour.z*1.2},.5+hue);      // larger differences only from panel to panel (id), never as blotches
        const double part=.03*w.age,lost=(rnd(t.i,t.j,id+50)<part?1.:0.)*keep(.12,px)+part*(1-keep(.12,px));s.colour=mix(mix(s.colour,{.34,.34,.30},.18*w.age*(.5+hue)),{.42,.39,.34},std::max(j*.8,lost));      // age: duller glaze, single tiles gone
        s.rough=.16+.6*std::max(j,lost)+.12*w.age*(.5+hue);carve(t,.006,.24,.12,.6);da+=.05*(rnd(t.i,t.j,7)-.5)*keep(.24,px);db+=.05*(rnd(t.j,t.i,8)-.5)*keep(.24,px);soak=.35;break;}
    case Bark:case Timber:{const double W=.16;const int i=int(std::floor(a/W));const double u=a/W-i,k=keep(W,px),e=(rnd(i,int(id),4)-.5)*k,ring=noise(a/.012,b/.6,id+unsigned(i))-.5;s.colour=mix(P{.24,.135,.07},{.27,.25,.225},w.age*(.5+.5*e))*(1+.5*e+.5*ring*keep(.024,px));
        const double gap=(1-soft(std::min(u,1-u)*W/std::max(.004,px)))*k;s.colour=s.colour*(1-.7*gap-(1-k)*.03);s.rough=.7;da+=(u<.5?-1:1)*.4*gap;break;}
    case Copper:case Bronze:{const double green=soft((noise(a/1.4,b/3.2,id)+.5*w.age+.25*w.wet-.72)*4);s.colour=mix({.55,.30,.17},mat==Copper?P{.20,.36,.30}:P{.12,.10,.07},mix(P{.8,0,0},{green,0,0},keep(1.4,px)).x);s.metal=.9*(1-green);s.rough=.35+.4*green;
        const Tile t=tiles(a,b,.62,2.4,0);const double j=joint(t,.02,px,.62,2.4);s.colour=s.colour*(1-.3*j+.2*grain(a,b,.3,5,px,id));carve(t,.02,.62,2.4,.9);soak=.6;break;}
    case Rust:{const double e=grain(a,b,.8,7,px,id);s.colour=mix({.30,.13,.055},{.16,.085,.055},soft(.5+2.2*e));const Tile t=tiles(a,b,1.2,2.4,0);s.colour=s.colour*(1-.35*joint(t,.012,px,1.2,2.4));carve(t,.012,1.2,2.4,.7);s.rough=.8;s.metal=.25;break;}
    case Dark:case Hull:case Coat:{const P base=mat==Dark?P{.075,.08,.085}:mat==Hull?P{.62,.62,.60}:P{.70,.19,.035};const Tile t=tiles(a,b,1.5,.9,0);const double chip=soft((noise(a/.13,b/.13,id)-.86+.12*w.age*(t.edge<.05))*22)*keep(.13,px)*std::exp(-t.edge/.04);s.colour=mix(base*(1+.1*hue+.12*(rnd(t.i,t.j,id)-.5)*keep(.9,px)),{.20,.095,.05},chip);
        s.colour=s.colour*(1-.45*joint(t,.007,px,1.5,.9)+.12*grain(a,b,.7,5,px,id));carve(t,.007,1.5,.9,.6);s.rough=.45;s.metal=mat==Dark?.55:.1;soak=.5;break;}
    case Cloth:{const double fold=std::sin(a*9+2*noise(a,b/3,id));const P c=rnd(int(id),6)<.4?P{.50,.09,.05}:rnd(int(id),6)<.7?P{.55,.36,.10}:P{.10,.16,.24};s.colour=c*(1+.12*fold*keep(.7,px)-.25*w.age+.15*grain(a,b,.01,2,px,id));da+=.35*std::cos(a*9)*keep(.7,px);s.rough=.95;s.through=.25;break;}
    case Pane:case Shopfront:case Workpane:{s.colour={.02,.025,.03};s.rough=.04+.12*w.dust*noise(a/.8,b/.8,id);da+=.006*(noise(a/1.1,b/1.1,id)-.5);db+=.006*(noise(a/1.1,b/1.1,id+1)-.5);s.through=.7;soak=0;
        s.source=mat==Pane?HomeWindow:mat==Workpane?WorkWindow:ShopWindow;s.room=rnd(int(id),17,90);s.tint=mat==Workpane?mix({1.,.86,.68},{.93,1.,.98},rnd(int(id),18,91)):mix({1.,.68,.36},{1.,.86,.68},rnd(int(id),18,91));break;}   // one copy of a window part is one room
    case Lamp:s.colour={.8,.7,.5};s.tint={1.,.70,.36};s.source=LampBody;s.room=rnd(int(id),17,90);s.rough=.9;return s;
    case Leaf:s.colour=P{.075,.14,.04}*(1+.8*grain(p.x+p.y,p.z+.6*p.y,1.1,5,px,id));s.rough=.7;s.through=.3;return s;
    case Earth:case Clay:case Bone:case Tuff:{                                  // earth of the place, printed or cast warm: layers of 5 cm, lifts, hand-wide repairs
        mineral=true;const P base=mat==Earth?P{.52,.345,.19}:mat==Clay?P{.49,.25,.145}:mat==Bone?P{.65,.56,.43}:P{.43,.38,.30};const double H=1.32,Q=.055;const int j=int(std::floor(b/H)),q=int(std::floor(b/Q));const double y=b/Q-q,k=flat?0:keep(Q,px),kh=flat?0:keep(H,px),show=flat?0:soft((noise(a/2.3,b/.9,id%7+91)-.35)*3);
        s.colour=base*(1+.07*hue+.26*(rnd(j,int(id)%5,11)-.5)*kh+.05*(rnd(q,3,id%7+12)-.5)*k+.34*grain(a,b*2.4,2.4,7,px,id%11+13));
        const double seam=(1-soft(std::abs(b/H-j-.5)<.5?std::min(b/H-j,j+1-b/H)*H/std::max(.02,px):1))*kh;s.colour=s.colour*(1-.38*seam-.07*show*(1-soft(std::min(y,1-y)*5))*k-.02*(1-k));db+=.30*(y-.5)*k*show;
        const double fix=soft((noise(a/1.3+7,b/.8,id%13+70)-.80)*14)*keep(.8,px);s.colour=mix(s.colour,mix(base*1.18,{.60,.55,.47},.45),.55*fix);const double base_=std::exp(-std::max(0.,p.y)/.8);if(!flat){                       // p.y: height above the street in a house's own body; its ledges lie at 3.8 m and every 3.3 m above
            const double damp=std::exp(-std::max(0.,p.y-.5*noise(a/.7,.5,id%9+92))/.5),t_=p.y<3.8?3.8-p.y:3.3-std::fmod(p.y-3.8,3.3),run_=noise(a/.17,b/7,id%9+93)*.55+noise(a/.95,b/11,id%9+94)*.45,fine_=keep(.17,px);
            const double runs=(soft((run_-.45)*4.5)*fine_+.40*(1-fine_))*std::exp(-t_/1.1);s.colour=s.colour*(1-.14*base_-.40*damp)*(1-w.wet*1.25*runs);s.colour=mix(s.colour,{.62,.575,.50},w.age*.55*soft(p.y/17)*(.6+.8*noise(a/4,b/6,id%9+95)));}da+=.35*grain(a,b,.09,3,px,id);s.rough=.93;break;}
    case Cast:case Sinter:{                                                      // colossal: poured in lifts of 6 m, or rock sintered in place; stains run down for tens of metres
        mineral=true;const double W=17,H=6.2;const Tile t=tiles(a+rnd(int(id)%7,1)*9,b,W,H,.37);const double j=joint(t,.09,px,W,H),each=(rnd(t.i,t.j,id%7+9)-.5)*keep(H,px),run_=noise(a/1.7,b/46,id%7+3)-.5,cloud=grain(a,b*1.6,11,8,px,id%7+20);
        const P base=mat==Cast?mix(P{.40,.375,.335},P{.50,.43,.33},.5+each):mix(P{.29,.185,.13},P{.37,.25,.165},.5+.9*std::sin(b*.42+3*noise(a/30,b/9,7)));s.colour=base*(1+.16*each-.42*std::max(0.,run_)*keep(1.7,px)+.42*cloud-.45*j);
        const double board=std::floor(b/.31);s.colour=s.colour*(1+.07*(rnd(int(board),t.i,5)-.5)*keep(.31,px));const double hx=std::fmod(std::abs(a),2.8)-1.4,hy=t.v-H/2,r=std::hypot(hx,std::abs(hy)-1.6);if(mat==Cast)s.colour=s.colour*(1-.5*(1-soft((r-.06)/std::max(.02,px)))*keep(.2,px));
        carve(t,.09,W,H,.7);da+=.6*grain(a,b,.5,5,px,id+40);db+=.6*grain(b,a,.5,5,px,id+41);s.rough=.9;break;}
    case Plate:{const double W=1.9,H=1.12;const Tile t=tiles(a+.37*std::floor(b/H),b,W,H,.31);const double j=joint(t,.014,px,W,H),r=rnd(t.i,t.j,id%17+3),kh=keep(H,px);      // hull plates used again: every panel its own age and first life
        const double kin=rnd(int(id%17),3,46);const P own=kin<.42?P{.56,.535,.48}:kin<.60?P{.49,.35,.18}:kin<.78?P{.27,.32,.335}:P{.42,.39,.35};const P one=r>.07?own*(1+.22*(r-.5)):mix(own,{.31,.20,.13},.6);s.colour=mix(own,one,kh)*(1+.22*(rnd(t.j,t.i,id%17+4)-.5)*kh+.35*grain(a,b*.4,.8,6,px,id));
        const double chip=soft((noise(a/.09,b/.07,id%19)*.6+noise(a/.8,b/.5,id%19+5)*.4-.80+.16*(t.edge<.06))*14)*keep(.08,px),run_=soft((noise(a/.045,double(t.j)*3.1,id%19+8)-.60)*5)*std::exp(-(H-t.v)/(.12+.5*rnd(int(std::floor(a/.045)),t.j,4)))*keep(.045,px);s.colour=mix(s.colour,{.21,.10,.055},std::min(1.,.7*chip*std::exp(-t.edge/.05)+.6*run_));s.colour=s.colour*(1-.6*j);carve(t,.014,W,H,.8);
        if(t.edge<.09&&px<.03){const double g=std::fmod(t.edge==t.u||t.edge==W-t.u?t.v:t.u,.24)-.12,o=t.edge-.05;if(g*g+o*o<.00022)da+=.9;}s.rough=.5+.4*chip;s.metal=kin>.78?.35*(1-chip):.05;soak=.8;break;}
    case Sheet:case SheetOchre:case SheetSlate:case SheetRed:case SheetBare:{              // one sheet of cladding, 1 x 1.55 m in its own frame (houses.hpp), screwed in three rows; id: this sheet
        // A body larger than one sheet is clad in many: the pattern repeats every 1 x 1.55 m and every sheet has a number of its own. A real single sheet (0..1.55 high, 1 wide) stays as it was.
        const double over=std::abs(n.x)>.7?p.z:p.x,high_=std::abs(n.y)>.7?p.z:p.y;const int ti=int(std::floor(over+.5)),tj=int(std::floor(high_/1.55));const P q_{over-ti,high_-1.55*tj,p.z};const unsigned sid=ti||tj?id*31u+unsigned(ti)*7919u+unsigned(tj)*104729u:id;
        static const P paint[5]={{.50,.48,.43},{.46,.335,.17},{.25,.295,.31},{.33,.155,.09},{.35,.335,.31}};const int fam=mat-Sheet;const auto r=[&](int k){return rnd(int(sid),k,41);};
        s.colour=paint[fam]*(1+.16*(r(1)-.5)+.24*grain(a,b*.35,.7,6,px,id));s.colour=mix(s.colour,{.53,.505,.45},w.age*(.10+.30*r(3))+.10*soft(q_.y/1.55));                            // bleached, the upper end more
        if(r(2)<.08)s.colour=mix(s.colour,{.29,.19,.125},.5);                                                                                                                 // put in later, only primed
        double rust=0;const double sx=q_.x-(-.42+.21*std::clamp(std::round((q_.x+.42)/.21),0.,4.)),at=.021*std::sin(q_.y*19+r(4)*6)*.35;const int which=int(std::lround((q_.x+.42)/.21));
        for(int j=0;j<3;++j){const double y0=.06+.71*j,fall=y0-q_.y;if(fall<-.02||fall>1.2)continue;rust=std::max(rust,(1-soft(std::abs(sx-at)/(.012+.02*fall)))*std::exp(-std::max(0.,fall)/(.05+.42*rnd(which+8*j,int(sid),43)*r(5)))*rnd(which+8*j,int(sid),44));}
        const double foot=std::max(0.,q_.y+.04),eat=soft((noise(a/.07,b/.05,id)-.35)*3)*std::exp(-foot/(.03+.09*r(6)));rust=std::max(rust*keep(.04,px)+.04*(1-keep(.04,px)),eat*keep(.07,px)+.03*(1-keep(.07,px)));
        s.colour=mix(s.colour,P{.20,.095,.05}*(1+.6*grain(a,b,.03,2,px,id)),std::min(.9,rust*(.5+w.age)));const double lap=std::exp(-std::max(0.,1.53-q_.y)/.07);s.colour=s.colour*(1-.38*lap);                    // dirt under the lap of the sheet above
        da+=.30*grain(a,b,.42,3,px,id);db+=.30*grain(b,a,.42,3,px,id+1);s.rough=.55+.35*rust;s.metal=(fam==4?.45:.06)*(1-rust);soak=.6;break;}
    case Slab:{mineral=true;const double W=1.45,H=.95;const Tile t=tiles(a+.3*std::sin(std::floor(b/H)*2.3),b,W,H,.43);const double j=joint(t,.022,px,W,H),r=rnd(t.i,t.j,6),kh=keep(H,px);
        s.colour=mix(P{.40,.335,.255},P{.29,.275,.255},mix({.5,0,0},{r,0,0},kh).x)*(1+.26*(rnd(t.j,t.i,8)-.5)*kh+.4*grain(a,b,.7,6,px,id%5));const double wet=soft((noise(a/2.1,b/3.4,id%5+31)+.25*noise(a/.5,b/.5,33)-.80)*7)*keep(2.1,px);s.colour=s.colour*(1-.55*j)*(1-.5*wet);s.rough=.85-.55*wet;carve(t,.022,W,H,.6);da+=.25*grain(a,b,.06,3,px,id)*(1-wet);break;}
    case SkinB:s.colour={.24,.135,.085};s.rough=.6;return s;
    case SkinC:s.colour={.115,.065,.045};s.rough=.6;return s;
    case Wool:case Indigo:case Saffron:case Olive:{const P base=mat==Wool?P{.52,.46,.37}:mat==Indigo?P{.075,.11,.19}:mat==Saffron?P{.47,.235,.075}:P{.20,.21,.11};s.colour=base*(1+.3*grain(a,b,.12,4,px,id)+.5*grain(a,b*.6,1.1,3,px,id+3));s.colour=mix(s.colour,{.52,.47,.40},w.age*.9*noise(a/.8,b/1.7,id+5));s.colour=s.colour*(1-.10*std::cos(a*13+2*noise(a/.5,b/.9,id))*keep(.45,px));da+=.3*std::sin(a*13+2*noise(a/.5,b/.9,id))*keep(.45,px)+.12*std::sin(a*900)*keep(.007,px);s.rough=.95;return s;}
    case Hair:s.colour={.035,.026,.022};s.rough=.7;return s;
    default:s.colour={.45,.28,.2};s.rough=.6;
    }
    // Weather, the same rule for everything: it runs down below edges, dust lies on ledges, moss likes the wet shade.
    const double k=keep(.5,px);
    if(!flat){
        const double run=noise(a/.42,b/9,id+30)*.6+noise(a/2.7,b/21,id+31)*.4,stain=soft((mix(P{.5,0,0},{run,0,0},k).x-.42)*2.6)*std::exp(-under/9)*w.wet*soak;s.colour=s.colour*(1-.55*stain);s.rough=std::min(1.,s.rough+.1*stain);
        if(mineral){const double salt=soft((noise(a/3.1,b/1.3,id+33)-.70)*5)*w.age*.25*keep(1.3,px);s.colour=mix(s.colour,{.62,.60,.56},salt);}
    }else if(n.y>0)s.colour=mix(s.colour,w.stone*.8,.55*w.dust*(.6+.8*(noise(a/1.9,b/1.9,id+34)-.5)*keep(1.9,px)));
    if(mineral){const double moss=soft((noise(a/.9,b/.9,id+35)*.6+noise(a/.16,b/.16,id+36)*.25*keep(.16,px)+.12-(1-w.wet)*.9-(flat?0:.12))*4)*w.age*(mat==Pave?.35*(1-w.use):1);s.colour=mix(s.colour,{.085,.115,.035},.8*moss);s.rough=mix(P{s.rough,0,0},{.97,0,0},moss).x;}
    if(closer&&px<.02)closer(s,da,db,mat,p,n,along,v,px,id,w);
    // The fine normal never leans further than real relief of the material does (tangent): panes hardly, plaster 19 degrees, joints 35, sheet metal with rivets and rims 55.
    const double most=mat==Pane||mat==Shopfront||mat==Workpane?.02:mat==Plaster||mat==White||mat==Pave?.35:mat==Dark||mat==Hull||mat==Coat||mat==Rust?1.43:.7,lean=std::hypot(da,db);if(lean>most){da*=most/lean;db*=most/lean;}
    s.normal=(n+along*da+v*db).unit();return s;
}
// Where plants may stand. Codex's plants grow here; nothing else is drawn for them. Flat and convex; store once per part.
struct Bed {
    P at,u,w;double hx=1,hz=1;                                    // middle of the soil's surface, two axes along it, half sizes
    double soil=.6,headroom=8,side=.5;                             // metres
    float water=.5f,care=.5f;                                      // 0..1
    bool bare=false,climbs=false,hangs=false;                      // bare: a roof without soil, nothing may grow through it; edge at -w for climbers and hanging plants
    double weight()const{return bare?0:4*hx*hz*soil*1900;}           // kilograms of wet soil, for the structure
};
}
