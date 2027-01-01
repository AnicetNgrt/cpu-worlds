#pragma once
#ifdef __AVX512VL__
#include <immintrin.h>
#endif
#include "../structure/nature-on.hpp"
// What a built surface is made of: surface properties only. No light, no sky, no ambient term, no haze in this file.
// The light comes from ONE call elsewhere (later peri::geo::groundLight), the same as for the rock beside it.
// Three scales each: body (metres: stains, lifts, repairs), joints (decimetres), grain (centimetres and below).
// Every pattern fades into its own MEAN once it is finer than the pixel, so near and far agree and nothing jumps.
#include "sure.hpp"
#include "bodies.hpp"
#if __has_include("reflect.hpp")
#include "reflect.hpp"                                              // the one place for how much light everything built gives back (a2716aafb23dbe1df)
#else
#include "reflect.hpp"
#endif
namespace civ {
// A material only says WHAT glows, its tint and a number 0..1 for the room. How bright that is, by day and by night, is decided in the light code.
enum Source {Unlit,HomeWindow,ShopWindow,LampBody,WorkWindow};     // work: offices, workshops, halls
// flat: the true outward normal (horizon, ray start, side); normal: the fine one (sky, the one cosine, reflection). groundLight takes both.
struct Surface {P colour{.5,.5,.5},flat{0,1,0},normal{0,1,0},tint{1,1,1};int source=Unlit;double room=0;double rough=.8,metal=0,through=0;};     // linear; through: share of light let through
struct Weather {double age=.4,wet=.3,use=.3,dust=.3;P stone=reflect::stone;};      // 0..1 each; stone: colour of the rock at this place
namespace skin {
inline double rnd(int a,int b,unsigned c=0){unsigned h=unsigned(a)*0x9e3779b1u^unsigned(b)*0x85ebca6bu^c*0xc2b2ae35u;h^=h>>15;h*=0x2c1b3c6du;h^=h>>12;h*=0x297a2d39u;h^=h>>15;return h/4294967296.;}
inline double soft(double x){x=std::clamp(x,0.,1.);return x*x*(3-2*x);}
#ifdef __AVX512VL__
// Evaluate the four original lattice samples at once. The interpolation
// fractions use the converted integer cells, including their saturation
// behavior for very large unsigned material identifiers.
inline double noise(double x,double y,unsigned k){
    const auto xy=_mm_setr_pd(x,y);
    const auto ab=_mm_cvttpd_epi32(_mm_floor_pd(xy));
    const auto base=_mm_mullo_epi32(ab,_mm_setr_epi32(0x9e3779b1u,0x85ebca6bu,0,0));
    const auto a=_mm_add_epi32(_mm_shuffle_epi32(base,0),_mm_setr_epi32(0,0x9e3779b1u,0,0x9e3779b1u));
    const auto b=_mm_add_epi32(_mm_shuffle_epi32(base,85),_mm_setr_epi32(0,0,0x85ebca6bu,0x85ebca6bu));
    auto h=_mm_xor_si128(_mm_xor_si128(a,b),_mm_set1_epi32(k*0xc2b2ae35u));
    h=_mm_mullo_epi32(_mm_xor_si128(h,_mm_srli_epi32(h,15)),_mm_set1_epi32(0x2c1b3c6d));
    h=_mm_mullo_epi32(_mm_xor_si128(h,_mm_srli_epi32(h,12)),_mm_set1_epi32(0x297a2d39));
    h=_mm_xor_si128(h,_mm_srli_epi32(h,15));
    const auto r=_mm256_cvtepu32_pd(h)*_mm256_set1_pd(0x1p-32);
    const auto delta=xy-_mm_cvtepi32_pd(ab);
    const auto p=_mm_min_pd(_mm_max_pd(delta,_mm_setzero_pd()),_mm_set1_pd(1.));
    const auto w=p*p*(_mm_set1_pd(3)-_mm_set1_pd(2)*p);
    const double u=w[0],v=w[1];
    const auto z=r*_mm256_setr_pd(1-u,u,1-u,u);
    return (z[0]+z[1])*(1-v)+(z[2]+z[3])*v;
}
#else
inline double noise(double x,double y,unsigned k){const int i=int(std::floor(x)),j=int(std::floor(y));const double u=soft(x-i),v=soft(y-j);return (rnd(i,j,k)*(1-u)+rnd(i+1,j,k)*u)*(1-v)+(rnd(i,j+1,k)*(1-u)+rnd(i+1,j+1,k)*u)*v;}
#endif
inline double keep(double size,double px){return soft(1.5-2*px/size);}            // 1: pattern of this size visible, 0: only its mean
// Centred noise in octaves from `size` metres down; each octave leaves on its own when too fine.
#ifdef __AVX512VL__
// Evaluate four independent lattice cells together. The eight
// interpolations and the octave sum follow their original order.
inline __m256d octaveCells(__m256d x,__m256d y,__m128i key){
    const auto i=_mm256_cvttpd_epi32(_mm256_floor_pd(x));
    const auto j=_mm256_cvttpd_epi32(_mm256_floor_pd(y));
    auto repeat=[](__m128i a){return _mm512_broadcast_i32x4(a);};
    auto a0=_mm_mullo_epi32(i,_mm_set1_epi32(0x9e3779b1u));
    auto b0=_mm_mullo_epi32(j,_mm_set1_epi32(0x85ebca6bu));
    auto c0=_mm_mullo_epi32(key,_mm_set1_epi32(0xc2b2ae35u));
    auto a=_mm512_mask_add_epi32(repeat(a0),0xf0f0,repeat(a0),_mm512_set1_epi32(0x9e3779b1u));
    auto b=_mm512_mask_add_epi32(repeat(b0),0xff00,repeat(b0),_mm512_set1_epi32(0x85ebca6bu));
    auto h=_mm512_xor_si512(_mm512_xor_si512(a,b),repeat(c0));
    h=_mm512_mullo_epi32(_mm512_xor_si512(h,_mm512_srli_epi32(h,15)),_mm512_set1_epi32(0x2c1b3c6d));
    h=_mm512_mullo_epi32(_mm512_xor_si512(h,_mm512_srli_epi32(h,12)),_mm512_set1_epi32(0x297a2d39));
    h=_mm512_xor_si512(h,_mm512_srli_epi32(h,15));
    auto fill=[](double t){return _mm256_set1_pd(t);};
    auto ramp=[&](__m256d t){
        t=_mm256_min_pd(_mm256_max_pd(t,fill(0)),fill(1));
        return t*t*(fill(3)-fill(2)*t);
    };
    auto u=ramp(x-_mm256_cvtepi32_pd(i)),v=ramp(y-_mm256_cvtepi32_pd(j));
    auto real=[&](__m128i k){return _mm256_cvtepu32_pd(k)*fill(0x1p-32);};
    auto front=real(_mm512_castsi512_si128(h))*(fill(1)-u)+real(_mm512_extracti32x4_epi32(h,1))*u;
    auto back=real(_mm512_extracti32x4_epi32(h,2))*(fill(1)-u)+real(_mm512_extracti32x4_epi32(h,3))*u;
    return front*(fill(1)-v)+back*v;
}
inline double grain(double a,double b,double size,int n,double px,unsigned k){
    double s=0,w=.5;
    int i=0;
    for(;i+2<n&&px<.15*size;i+=4){
        double s2=size*.47,s3=s2*.47,s4=s3*.47;
        auto scales=_mm256_setr_pd(size,s2,s3,s4);
        auto u=octaveCells(_mm256_set1_pd(a)/scales,_mm256_set1_pd(b)/scales,_mm_setr_epi32(k+i,k+i+1,k+i+2,k+i+3));
        for(int j=0;j<4&&i+j<n;j++){
            const double f=keep(size,px);
            if(f<=0)return s;
            s+=w*f*(u[j]-.5);size*=.47;w*=.62;
        }
    }
    for(;i<n;++i){
        const double f=keep(size,px);
        if(f<=0)break;
        s+=w*f*(noise(a/size,b/size,k+i)-.5);size*=.47;w*=.62;
    }
    return s;
}
#else
inline double grain(double a,double b,double size,int n,double px,unsigned k){double s=0,w=.5;for(int i=0;i<n;++i){const double f=keep(size,px);if(f<=0)break;s+=w*f*(noise(a/size,b/size,k+i)-.5);size*=.47;w*=.62;}return s;}
#endif
inline P mix(P a,P b,double t){return a+(b-a)*t;}
// Pattern of joints: distance to the nearest joint, and which stone. bond: shift of every other row.
struct Tile {double edge;int i,j;double u,v;};
inline Tile tiles(double a,double b,double w,double h,double bond){Tile t;t.j=int(std::floor(b/h));const double x=a/w+(t.j&1?bond:0);t.i=int(std::floor(x));t.u=(x-t.i)*w;t.v=(b/h-t.j)*h;t.edge=std::min({t.u,w-t.u,t.v,h-t.v});return t;}
// A joint of width g, seen through a pixel px: exact mean when finer than it. w,h: size of one stone.
inline double joint(const Tile& t,double g,double px,double w,double h){const double wide=std::max(g,px),k=keep(std::min(w,h),px),line=(1-soft((t.edge-g*.5)/std::max(.002,wide*.6)))*std::min(1.,g/wide*1.2);return line*k+(1-k)*std::min(1.,g*(1/w+1/h));}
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
        const double lift=sure::sin(b*1.7+3*noise(a/5,b/2,id))*.03*keep(1.8,px);s.colour=s.colour*(1+lift+.42*grain(a,b,cut?.35:.9,6,px,id+20));
        if(!cut){const double hx=t.u-W/2,hy=t.v-H/2,r=sure::hypot(std::abs(hx)-W*.3,hy);s.colour=s.colour*(1-.55*(1-soft((r-.018)/std::max(.006,px)))*keep(.05,px));}   // tie holes
        s.colour=s.colour*(1-.5*j);carve(t,cut?.012:.008,W,H,.5);s.rough=.86;
        da+=.5*grain(a,b,.05,3,px,id+40);db+=.5*grain(b,a,.05,3,px,id+41);break;}
    case Quarry:{mineral=true;const double each=rnd(int(id),7,3)-.5,bedding=noise(a/3,b/.05,id)-.5;                                 // one block from the rock nearby: one hue for the whole wall, only its brightness differs a little; fine beds along the stone, rough face
        s.colour=mix(w.stone,{.33,.30,.25},.5)*(1+.17*each+.42*grain(a,b,.22,5,px,id+20)+.10*bedding*keep(.05,px));da+=.8*grain(a,b,.06,3,px,id+40);db+=.8*grain(b,a,.06,3,px,id+41);s.rough=.9;break;}
    case Granite:{mineral=true;const Tile t=tiles(a+rnd(int(id),1)*5,b+.05*(noise(a/2.3,b/3,id+3)-.5),.82,.36,.5);const double j=joint(t,.02,px,.82,.36),each=(rnd(t.i,t.j,id+9)-.5)*keep(.36,px);              // grey stone of the gorge, rough courses
        s.colour=mix(P(reflect::granite)*.86,P(reflect::granite)*1.14,.5+each)*(1+.38*each+.1*hue+.5*grain(a,b,.3,6,px,id+20)-.5*j);carve(t,.02,.82,.36,.65);da+=.7*grain(a,b,.07,3,px,id+40);db+=.7*grain(b,a,.07,3,px,id+41);s.rough=.9;break;}
    case Ochre:case Rose:case Pale:case Sage:{mineral=true;const P base=mat==Ochre?P(reflect::ochre):mat==Rose?P(reflect::rose):mat==Pale?P(reflect::pale):P(reflect::sage);                        // coloured plaster: washed out in bands, patched, stone where it fell off
        s.colour=base*(1+.16*hue+.2*grain(a,b,2.2,7,px,id));const double wash=noise(a/3.7,b/1.1,id+60)-.5;s.colour=mix(s.colour,mix(base,{.62,.58,.50},.6),std::clamp(.5*wash+.25*w.age,0.,.5)*keep(1.1,px)+(1-keep(1.1,px))*.25*w.age);
        const double off=soft((noise(a/1.9+4,b/1.3,id+70)-.93+.2*w.age)*11)*keep(1.3,px);s.colour=mix(s.colour,P{.25,.24,.225},.8*off);da+=.35*grain(a,b,.14,3,px,id);s.rough=.9;break;}
    case Brick:{mineral=true;const Tile t=tiles(a,b,.25,.08,.5);const double j=joint(t,.012,px,.25,.08),e=(rnd(t.i,t.j,id)-.5)*keep(.08,px);s.colour=mix(P(reflect::brickA),P(reflect::brickB),.5+e)*(1+.45*e+.12*hue+.3*grain(a,b,1.4,6,px,id));s.colour=mix(s.colour,reflect::mortar,.75*j);carve(t,.012,.25,.08,.5);s.rough=.85;break;}
    case Concrete:{mineral=true;const Tile t=tiles(a,b,2.4,.22,.5);const double j=joint(t,.006,px,2.4,.22),lift=soft((noise(a/6,b/2.6,id+8)-.5)*2+.5)-.5;s.colour=P(reflect::concrete)*(1+.12*hue+.16*lift+.10*(rnd(t.j,int(id),2)-.5)*keep(.22,px)+.3*grain(a,b,.8,6,px,id)-.3*j);carve(t,.006,2.4,.22,.3);s.rough=.82;break;}
    case Pave:{mineral=true;const Tile t=tiles(a,b,.9,.6,.5);const double j=joint(t,.01,px,.9,.6);s.colour=mix(w.stone,reflect::paving,.55)*(1+.3*(rnd(t.i,t.j,id)-.5)*keep(.6,px)+.35*grain(a,b,.6,6,px,id)-.4*j);
        const double worn=w.use*soft(noise(a/2.6,b/9,id+5)*1.6-.4)*keep(2.6,px);s.rough=.82-.3*worn;s.colour=s.colour*(1+.12*worn);carve(t,.01,.9,.6,.4);break;}
    case White:case Plaster:{mineral=true;s.colour=mat==White?P(reflect::white):mix(w.stone*1.25,{.62,.44,.30},.4);s.colour=s.colour*(1+.14*hue+.14*grain(a,b,.8,6,px,id));                      // lime plaster: panels differ a little, small and rare repairs
        const double patch_=soft((noise(a/.9+9,b/.7,id+70)-.90+.16*w.age)*9)*keep(.7,px);s.colour=mix(s.colour,w.stone*.92,.40*patch_);const double crack=1-soft(std::abs(noise(a/.9,b/.9,id+80)-.5)/std::max(.012,px/.9));s.colour=s.colour*(1-.35*w.age*crack*keep(.9,px));da+=.3*grain(a,b,.12,3,px,id);s.rough=.9;break;}
    case Ceramic:{const Tile t=tiles(a,b,.24,.12,.5);const double j=joint(t,.006,px,.24,.12),e=(rnd(t.i,t.j,id)-.5)*keep(.12,px);s.colour=mix(P{.12,.235,.215},P{.17,.27,.20},rnd(t.i/3,t.j,5)*keep(.24,px)+.5*(1-keep(.24,px)))*(1+.5*e+.30*hue+.3*grain(a,b,.05,3,px,id));s.colour=mix(s.colour,P{s.colour.x*.8,s.colour.y*.95,s.colour.z*1.2},.5+hue);      // larger differences only from panel to panel (id), never as blotches
        const double part=.03*w.age,lost=(rnd(t.i,t.j,id+50)<part?1.:0.)*keep(.12,px)+part*(1-keep(.12,px));s.colour=mix(mix(s.colour,{.34,.34,.30},.18*w.age*(.5+hue)),{.42,.39,.34},std::max(j*.8,lost));      // age: duller glaze, single tiles gone
        s.rough=.16+.6*std::max(j,lost)+.12*w.age*(.5+hue);carve(t,.006,.24,.12,.6);da+=.05*(rnd(t.i,t.j,7)-.5)*keep(.24,px);db+=.05*(rnd(t.j,t.i,8)-.5)*keep(.24,px);soak=.35;break;}
    case Bark:case Timber:{const double W=.16;const int i=int(std::floor(a/W));const double u=a/W-i,k=keep(W,px),e=(rnd(i,int(id),4)-.5)*k,ring=noise(a/.012,b/.6,id+unsigned(i))-.5;s.colour=mix(mat==Bark?P(reflect::bark):P(reflect::timber),reflect::woodGrey,w.age*(.5+.5*e))*(1+.5*e+.5*ring*keep(.024,px));
        const double gap=(1-soft(std::min(u,1-u)*W/std::max(.004,px)))*k;s.colour=s.colour*(1-.7*gap-(1-k)*.03);s.rough=.7;da+=(u<.5?-1:1)*.4*gap;break;}
    case Copper:case Bronze:{const double green=soft((noise(a/1.4,b/3.2,id)+.5*w.age+.25*w.wet-.72)*4);s.colour=mix({.55,.30,.17},mat==Copper?P{.20,.36,.30}:P{.12,.10,.07},mix(P{.8,0,0},{green,0,0},keep(1.4,px)).x);s.metal=.9*(1-green);s.rough=.35+.4*green;
        const Tile t=tiles(a,b,.62,2.4,0);const double j=joint(t,.02,px,.62,2.4);s.colour=s.colour*(1-.3*j+.2*grain(a,b,.3,5,px,id));carve(t,.02,.62,2.4,.9);soak=.6;break;}
    case Rust:{const double e=grain(a,b,.8,7,px,id);s.colour=mix({.30,.13,.055},{.16,.085,.055},soft(.5+2.2*e));const Tile t=tiles(a,b,1.2,2.4,0);s.colour=s.colour*(1-.35*joint(t,.012,px,1.2,2.4));carve(t,.012,1.2,2.4,.7);s.rough=.8;s.metal=.25;break;}
    case Dark:case Hull:case Coat:{const P base=mat==Dark?P{.075,.08,.085}:mat==Hull?P{.62,.62,.60}:P{.70,.19,.035};const Tile t=tiles(a,b,1.5,.9,0);const double chip=soft((noise(a/.13,b/.13,id)-.86+.12*w.age*(t.edge<.05))*22)*keep(.13,px)*sure::exp(-t.edge/.04);s.colour=mix(base*(1+.1*hue+.12*(rnd(t.i,t.j,id)-.5)*keep(.9,px)),{.20,.095,.05},chip);
        s.colour=s.colour*(1-.45*joint(t,.007,px,1.5,.9)+.12*grain(a,b,.7,5,px,id));carve(t,.007,1.5,.9,.6);s.rough=.45;s.metal=mat==Dark?.55:.1;soak=.5;break;}
    case Cloth:{const double fold=sure::sin(a*9+2*noise(a,b/3,id));const P c=rnd(int(id),6)<.4?P{.50,.09,.05}:rnd(int(id),6)<.7?P{.55,.36,.10}:P{.10,.16,.24};s.colour=c*(1+.12*fold*keep(.7,px)-.25*w.age+.15*grain(a,b,.01,2,px,id));da+=.35*sure::cos(a*9)*keep(.7,px);s.rough=.95;s.through=.25;break;}
    case Pane:case Shopfront:case Workpane:{s.colour={.02,.025,.03};s.rough=.04+.12*w.dust*noise(a/.8,b/.8,id);da+=.006*(noise(a/1.1,b/1.1,id)-.5);db+=.006*(noise(a/1.1,b/1.1,id+1)-.5);s.through=.7;soak=0;
        s.source=mat==Pane?HomeWindow:mat==Workpane?WorkWindow:ShopWindow;s.room=rnd(int(id),17,90);s.tint=mat==Workpane?mix({1.,.86,.68},{.93,1.,.98},rnd(int(id),18,91)):mix({1.,.68,.36},{1.,.86,.68},rnd(int(id),18,91));break;}   // one copy of a window part is one room
    case Lamp:s.colour={.8,.7,.5};s.tint={1.,.70,.36};s.source=LampBody;s.room=rnd(int(id),17,90);s.rough=.9;return s;
    case Leaf:s.colour=P{.075,.14,.04}*(1+.8*grain(p.x+p.y,p.z+.6*p.y,1.1,5,px,id));s.rough=.7;s.through=.3;return s;
    case Earth:case Clay:case Bone:case Tuff:{                                  // earth of the place, printed or cast warm: layers of 5 cm, lifts, hand-wide repairs
        mineral=true;const P base=mat==Earth?P(reflect::earth):mat==Clay?P(reflect::clay):mat==Bone?P(reflect::bone):P(reflect::tuff);const double H=1.32,Q=.055;const int j=int(std::floor(b/H)),q=int(std::floor(b/Q));const double y=b/Q-q,k=flat?0:keep(Q,px),kh=flat?0:keep(H,px),show=flat?0:soft((noise(a/2.3,b/.9,id%7+91)-.35)*3);
        s.colour=base*(1+.07*hue+.26*(rnd(j,int(id)%5,11)-.5)*kh+.05*(rnd(q,3,id%7+12)-.5)*k+.34*grain(a,b*2.4,2.4,7,px,id%11+13));
        const double seam=(1-soft(std::abs(b/H-j-.5)<.5?std::min(b/H-j,j+1-b/H)*H/std::max(.02,px):1))*kh;s.colour=s.colour*(1-.38*seam-.07*show*(1-soft(std::min(y,1-y)*5))*k-.02*(1-k));db+=.30*(y-.5)*k*show;
        const double fix=soft((noise(a/1.3+7,b/.8,id%13+70)-.80)*14)*keep(.8,px);s.colour=mix(s.colour,mix(base*1.18,{.60,.55,.47},.45),.55*fix);const double base_=sure::exp(-std::max(0.,p.y)/.8);if(!flat){                       // p.y: height above the street in a house's own body; its ledges lie at 3.8 m and every 3.3 m above
            const double damp=sure::exp(-std::max(0.,p.y-.5*noise(a/.7,.5,id%9+92))/.5),t_=p.y<3.8?3.8-p.y:3.3-std::fmod(p.y-3.8,3.3),run_=noise(a/.17,b/7,id%9+93)*.55+noise(a/.95,b/11,id%9+94)*.45,fine_=keep(.17,px);
            const double runs=(soft((run_-.45)*4.5)*fine_+.40*(1-fine_))*sure::exp(-t_/1.1);s.colour=s.colour*(1-.14*base_-.40*damp)*(1-w.wet*1.25*runs);s.colour=mix(s.colour,{.62,.575,.50},w.age*.55*soft(p.y/17)*(.6+.8*noise(a/4,b/6,id%9+95)));}da+=.35*grain(a,b,.09,3,px,id);s.rough=.93;break;}
    case Cast:case Sinter:{                                                      // colossal: poured in lifts of 6 m, or rock sintered in place; stains run down for tens of metres
        mineral=true;const double W=17,H=6.2;const Tile t=tiles(a+rnd(int(id)%7,1)*9,b,W,H,.37);const double j=joint(t,.09,px,W,H),each=(rnd(t.i,t.j,id%7+9)-.5)*keep(H,px),run_=noise(a/1.7,b/46,id%7+3)-.5,cloud=grain(a,b*1.6,11,8,px,id%7+20);
        const P base=mat==Cast?mix(P(reflect::giant)*.9,P(reflect::giant)*1.1,.5+each):mix(P(reflect::sinter)*.88,P(reflect::sinter)*1.12,.5+.9*sure::sin(b*.42+3*noise(a/30,b/9,7)));s.colour=base*(1+.16*each-.42*std::max(0.,run_)*keep(1.7,px)+.42*cloud-.45*j);
        const double board=std::floor(b/.31);s.colour=s.colour*(1+.07*(rnd(int(board),t.i,5)-.5)*keep(.31,px));const double hx=std::fmod(std::abs(a),2.8)-1.4,hy=t.v-H/2,r=sure::hypot(hx,std::abs(hy)-1.6);if(mat==Cast)s.colour=s.colour*(1-.5*(1-soft((r-.06)/std::max(.02,px)))*keep(.2,px));
        carve(t,.09,W,H,.7);da+=.6*grain(a,b,.5,5,px,id+40);db+=.6*grain(b,a,.5,5,px,id+41);s.rough=.9;break;}
    case Plate:{const double W=1.9,H=1.12;const Tile t=tiles(a+.37*std::floor(b/H),b,W,H,.31);const double j=joint(t,.014,px,W,H),r=rnd(t.i,t.j,id%17+3),kh=keep(H,px);      // hull plates used again: every panel its own age and first life
        const double kin=rnd(int(id%17),3,46);const P own=kin<.42?P{.56,.535,.48}:kin<.60?P{.49,.35,.18}:kin<.78?P{.27,.32,.335}:P{.42,.39,.35};const P one=r>.07?own*(1+.22*(r-.5)):mix(own,{.31,.20,.13},.6);s.colour=mix(own,one,kh)*(1+.22*(rnd(t.j,t.i,id%17+4)-.5)*kh+.35*grain(a,b*.4,.8,6,px,id));
        const double chip=soft((noise(a/.09,b/.07,id%19)*.6+noise(a/.8,b/.5,id%19+5)*.4-.80+.16*(t.edge<.06))*14)*keep(.08,px),run_=soft((noise(a/.045,double(t.j)*3.1,id%19+8)-.60)*5)*sure::exp(-(H-t.v)/(.12+.5*rnd(int(std::floor(a/.045)),t.j,4)))*keep(.045,px);s.colour=mix(s.colour,{.21,.10,.055},std::min(1.,.7*chip*sure::exp(-t.edge/.05)+.6*run_));s.colour=s.colour*(1-.6*j);carve(t,.014,W,H,.8);
        if(t.edge<.09&&px<.03){const double g=std::fmod(t.edge==t.u||t.edge==W-t.u?t.v:t.u,.24)-.12,o=t.edge-.05;if(g*g+o*o<.00022)da+=.9;}s.rough=.5+.4*chip;s.metal=kin>.78?.35*(1-chip):.05;soak=.8;break;}
    case Sheet:case SheetOchre:case SheetSlate:case SheetRed:case SheetBare:{              // one sheet of cladding, 1 x 1.55 m in its own frame (houses.hpp), screwed in three rows; id: this sheet
        static const P paint[5]={{.50,.48,.43},{.46,.335,.17},{.25,.295,.31},{.33,.155,.09},{.35,.335,.31}};const int fam=mat-Sheet;const auto r=[&](int k){return rnd(int(id),k,41);};
        s.colour=paint[fam]*(1+.16*(r(1)-.5)+.24*grain(a,b*.35,.7,6,px,id));s.colour=mix(s.colour,{.53,.505,.45},w.age*(.10+.30*r(3))+.10*soft(p.y/1.55));                            // bleached, the upper end more
        if(r(2)<.08)s.colour=mix(s.colour,{.29,.19,.125},.5);                                                                                                                 // put in later, only primed
        double rust=0;const double sx=p.x-(-.42+.21*std::clamp(std::round((p.x+.42)/.21),0.,4.)),at=.021*sure::sin(p.y*19+r(4)*6)*.35;const int which=int(std::lround((p.x+.42)/.21));
        for(int j=0;j<3;++j){const double y0=.06+.71*j,fall=y0-p.y;if(fall<-.02||fall>1.2)continue;rust=std::max(rust,(1-soft(std::abs(sx-at)/(.012+.02*fall)))*sure::exp(-std::max(0.,fall)/(.05+.42*rnd(which+8*j,int(id),43)*r(5)))*rnd(which+8*j,int(id),44));}
        const double foot=std::max(0.,p.y+.04),eat=soft((noise(a/.07,b/.05,id)-.35)*3)*sure::exp(-foot/(.03+.09*r(6)));rust=std::max(rust*keep(.04,px)+.04*(1-keep(.04,px)),eat*keep(.07,px)+.03*(1-keep(.07,px)));
        s.colour=mix(s.colour,P{.20,.095,.05}*(1+.6*grain(a,b,.03,2,px,id)),std::min(.9,rust*(.5+w.age)));const double lap=sure::exp(-std::max(0.,1.53-p.y)/.07);s.colour=s.colour*(1-.38*lap);                    // dirt under the lap of the sheet above
        da+=.30*grain(a,b,.42,3,px,id);db+=.30*grain(b,a,.42,3,px,id+1);s.rough=.55+.35*rust;s.metal=(fam==4?.45:.06)*(1-rust);soak=.6;break;}
    case Slab:{mineral=true;const double W=1.45,H=.95;const Tile t=tiles(a+.3*sure::sin(std::floor(b/H)*2.3),b,W,H,.43);const double j=joint(t,.022,px,W,H),r=rnd(t.i,t.j,6),kh=keep(H,px);
        s.colour=mix(mix(P(reflect::stone),reflect::paving,.5),P(reflect::paving)*.8,mix({.5,0,0},{r,0,0},kh).x)*(1+.26*(rnd(t.j,t.i,8)-.5)*kh+.4*grain(a,b,.7,6,px,id%5));const double wet=soft((noise(a/2.1,b/3.4,id%5+31)+.25*noise(a/.5,b/.5,33)-.80)*7)*keep(2.1,px);s.colour=s.colour*(1-.55*j)*(1-.5*wet);s.rough=.85-.55*wet;carve(t,.022,W,H,.6);da+=.25*grain(a,b,.06,3,px,id)*(1-wet);break;}
    case SkinB:s.colour={.24,.135,.085};s.rough=.6;return s;
    case SkinC:s.colour={.115,.065,.045};s.rough=.6;return s;
    case Wool:case Indigo:case Saffron:case Olive:{const P base=mat==Wool?P{.52,.46,.37}:mat==Indigo?P{.075,.11,.19}:mat==Saffron?P{.47,.235,.075}:P{.20,.21,.11};s.colour=base*(1+.3*grain(a,b,.12,4,px,id)+.5*grain(a,b*.6,1.1,3,px,id+3));s.colour=mix(s.colour,{.52,.47,.40},w.age*.9*noise(a/.8,b/1.7,id+5));s.colour=s.colour*(1-.10*sure::cos(a*13+2*noise(a/.5,b/.9,id))*keep(.45,px));da+=.3*sure::sin(a*13+2*noise(a/.5,b/.9,id))*keep(.45,px)+.12*sure::sin(a*900)*keep(.007,px);s.rough=.95;return s;}
    case Hair:s.colour={.035,.026,.022};s.rough=.7;return s;
    default:s.colour={.45,.28,.2};s.rough=.6;
    }
    // Weather, the same rule for everything: it runs down below edges, dust lies on ledges, moss likes the wet shade.
    const double k=keep(.5,px);
    if(!flat){
        const double run=noise(a/.42,b/9,id+30)*.6+noise(a/2.7,b/21,id+31)*.4,stain=soft((mix(P{.5,0,0},{run,0,0},k).x-.42)*2.6)*sure::exp(-under/9)*w.wet*soak;s.colour=s.colour*(1-.55*stain);s.rough=std::min(1.,s.rough+.1*stain);
        if(mineral){const double salt=soft((noise(a/3.1,b/1.3,id+33)-.70)*5)*w.age*.25*keep(1.3,px);s.colour=mix(s.colour,{.62,.60,.56},salt);}
    }else if(n.y>0)s.colour=mix(s.colour,w.stone*.8,.55*w.dust*(.6+.8*(noise(a/1.9,b/1.9,id+34)-.5)*keep(1.9,px)));
    if(mineral){const double moss=civ::nature::grown()*soft((noise(a/.9,b/.9,id+35)*.6+noise(a/.16,b/.16,id+36)*.25*keep(.16,px)+.12-(1-w.wet)*.9-(flat?0:.12))*4)*w.age*(mat==Pave?.35*(1-w.use):1);s.colour=mix(s.colour,{.085,.115,.035},.8*moss);s.rough=mix(P{s.rough,0,0},{.97,0,0},moss).x;}
    if(closer&&px<.02)closer(s,da,db,mat,p,n,along,v,px,id,w);
    // The fine normal never leans further than real relief of the material does (tangent): panes hardly, plaster 19 degrees, joints 35, sheet metal with rivets and rims 55.
    const double most=mat==Pane||mat==Shopfront||mat==Workpane?.02:mat==Plaster||mat==White||mat==Pave?.35:mat==Dark||mat==Hull||mat==Coat||mat==Rust?1.43:.7,lean=sure::hypot(da,db);if(lean>most){da*=most/lean;db*=most/lean;}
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
