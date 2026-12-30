#pragma once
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
inline constexpr int Icicle=62;      // clear ice that hangs: darker and bluer than snow, and it shines
inline constexpr int Snow=61;      // snow that people or wind left on built things of Glacia; the colour is that of the snow on the crag (my-forms.hpp), so roof and rock match
inline bool lavaWorld=false;
inline std::function<double(double,double)> footAt;      // height of the ice at the foot of the walls, set while the place loads; unset: 0
inline std::function<double(double,double,double)> restAt;      // 0 to 1: how much dry snow stays on boards at x,z; pixel in metres. Set while the place loads
inline bool coldWorld=false;      // Glacia: wood and metal age by cold and damp (coldWorn)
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
    if(mat==Icicle){s=Surface{{.40,.55,.66},s.flat,s.flat};s.rough=.14;return;}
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
inline void coldWorn(int mat,P p,P n,double px,Surface& s){
    const bool wood=mat==Timber||mat==Bark,red=mat==Copper||mat==Bronze,iron=mat==Rust||mat==Dark;if(!wood&&!red&&!iron)return;
    const double y=p.y-(footAt?footAt(p.x,p.z):0.);if(iron&&y>1.2)return;
    const double mid=cloud3(p.x/1.9,p.y/2.3,p.z/1.9,967),fine=cloud3(p.x/.19,p.y/.17,p.z/.19,971),m=(mid-.5)*skin::keep(1.9,px),e=(fine-.5)*skin::keep(.19,px);
    if(wood){const double l=(.2126*s.colour.x+.7152*s.colour.y+.0722*s.colour.z)/.20;s.colour=skin::mix(s.colour,P{.172,.160,.145}*std::clamp(l,.25,2.2),std::clamp(.70+.5*m,0.,1.));      // the sun and dry frost take the brown out
        const double wet=std::clamp((1.15+.9*m+.35*e-y)/.8,0.,1.);s.colour=s.colour*(1-.42*wet);s.rough*=1-.25*wet;}
    if(red){const double run=cloud3(p.x/.33,p.y/2.6,p.z/.33,977)-.5,low=.5-.5*std::clamp(n.y,-1.,1.);      // damp hangs on the underside and runs down
        s.colour=skin::mix(s.colour,(mat==Copper?P{.088,.056,.042}:P{.080,.062,.042})*(1+.22*e+.25*m),.95);s.metal=.75*.30+.25*s.metal*.40;s.rough=.85*.50+.15*std::max(s.rough,.46);
        // Seen from close by it is a crust of small spots that grow together where water stays, not a coat of paint: three sizes, a sharp but ragged edge, each size fading to its mean when finer than a pixel.
        const double small=cloud3(p.x/.055,p.y/.075,p.z/.055,983)-.5,dust=cloud3(p.x/.014,p.y/.016,p.z/.014,991)-.5,kq=skin::keep(.055,px),kd=skin::keep(.014,px),foot=std::clamp((.30+.25*m-y)/.30,0.,1.),wet=-1.02+.34*low+.70*foot+.30*m+1.5*run*skin::keep(.33,px),ragged=.55*e+.45*small*kq+.12*dust*kd,sharp=1.05+.3*kq;
        const double green=skin::soft(.5+(wet+ragged)*sharp);s.colour=skin::mix(s.colour,(P{.105,.150,.128}*(1+.9*small*kq+.6*dust*kd)),.38*green);s.metal*=1-.8*green;s.rough=s.rough*(1-green)+.86*green;}
    if(n.y>.25&&(red||wood)){      // dry snow stays where nobody steps and the wind does not reach: along joints, edges, posts and rails; the middle of a way is trodden bare. It ends in dust, not in a line
        const double grain=cloud3(p.x/.03,p.y/.03,p.z/.03,997)-.5,kg=skin::keep(.03,px),up=red?std::clamp((n.y-.80)/.16,0.,1.):std::clamp((n.y-.25)*1.3,0.,1.),rest=wood&&restAt?restAt(p.x,p.z,px):red?.50:.45;
        const double lies=up*std::clamp(-.42+1.05*rest+.75*m+.40*e+.45*grain*kg,0.,1.)*(red?.62:.78);s.colour=skin::mix(s.colour,{.70,.75,.80},lies);s.metal*=1-lies;s.rough=s.rough*(1-lies)+.90*lies;}
    const double crust=std::clamp((.24+.45*m+.55*e-y)*6,0.,1.)*.75;if(crust>0){s.colour=skin::mix(s.colour,{.47,.56,.62},crust);s.metal*=1-crust;s.rough=s.rough*(1-crust)+.34*crust;}
}
inline void wornStone(int mat,P p,P n,double px,Surface& s){
    if(coldWorld)coldWorn(mat,p,n,px,s);
    if(iceWorld){iceWorn(mat,p,n,px,s);return;}
    if(!lavaWorld)return;
    double k=0;switch(mat){case WallLow:case WallUp:case Ashlar:case Quarry:case Granite:case Cast:case Brick:case Sinter:case Rock:k=1;break;case Concrete:case Lime:case Sand:case Earth:case Clay:case Tuff:k=.8;break;case White:case Plaster:case Bone:case Pale:k=.55;break;case Slab:case Pave:k=.35;break;default:return;}
    const double low=std::exp(-std::max(0.,p.y)/70),big=cloud3(p.x/15,p.y/23,p.z/10,701),mid=cloud3(p.x/3.3,p.y/5,p.z/3.3,733),km=skin::keep(3.3,px),kr=skin::keep(.9,px);const bool wall_=std::abs(n.y)<.6;
    double run=.22;if(wall_&&kr>0){const double r=cloud3(p.x/.9,p.y/17,p.z/.9,761)*.65+cloud3(p.x/.27,p.y/6,p.z/.27,787)*.35;run=run*(1-kr)+kr*skin::soft((r-.47)*4);}else if(!wall_)run=0;
    const double soot=std::clamp(.20+.40*low+.75*(big-.5)+.35*(mid-.5)*km,0.,.85);s.colour=s.colour*(1-.2*k)*(1-k*(.62*soot+.34*run*(1-soot)));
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
