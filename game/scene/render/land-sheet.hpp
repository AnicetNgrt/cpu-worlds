#pragma once
#include "simd.hpp"
#include "ranges.hpp"
#include "places-free.hpp"
// What the land is, wherever it was worked out step by step (crust, climate, rivers, ice, coast, wind, plants): the file PERI_LAND.
// Written by planets/live/sheet.cpp. Layers, units and meaning: planets/state/layers.def. Inside, nothing else decides rock, sand, snow, wetness, plants or colour.
//
//     const auto here=frame.landSheet.at(p,footprint);       // p: metres from the eye's foot, as in planetSurface; footprint: metres a ray covers
//     if(any(here.inside>0.f)){                              // 0 outside, 1 inside, in between at the edge and round places
//         const F snow=here(landsheet::snow);                // m, the mean over the footprint, smooth
//         const auto rock=here.id(landsheet::rock);          // .kind: the number from rocks.def, .share: how much of this spot it holds, 1/4 to 1
//         const V colour=here.colour();                      // mean share of light sent back, for footprints wider than the shapes a look can draw
//     }
//
// A layer that a square does not have comes from the wider square round it, else it is 0. here.has(layer) asks for the eye's surroundings.
namespace peri::landsheet {
enum Layer:int {ground=1,water=2,ice=3,lake=4,lake_level=5,known=6,river_lines=7,bed_start=8,rock=10,hardness=11,bed_e=12,bed_n=13,bed_thickness=14,bed_height=15,crack_direction=16,crack_spacing=17,
    loose=20,grain=21,sorting=22,roundness=23,soil=24,dust=25,catchment=32,wetness=33,tide=36,
    snow=40,snow_density=41,snow_age=42,snow_drift=46,warmth=50,warmth_swing=51,rain=52,wind_e=53,wind_n=54,sand_grass=58,
    plant=60,cover=61,plant_height=62,plant_health=63,lichen=65,tree_cover=66,needle_share=67,shrub_share=68,sand=69,shore=91,wash=93,beach=94,cliff=95,red=96,green=97,blue=98};
constexpr int LAYERS=100,LEVELS=14,SQUARES=8;
constexpr uint32_t MAGIC=0x444e414c,VERSION=2;      // "LAND"
enum Type:uint32_t {U8=1,I8=2,U16=3,I16=4,F32=5,LINES=6};     // F32 only for ground: coefficients of a cubic B-spline, metres over the sea. LINES only for rivers
struct Bank {F gravel=0.f,bare=0.f,damp=0.f,size=0.f;};      // the ground beside a river: share of washed gravel, share without plants, how wet the water keeps it, how much coarser the gravel is than elsewhere in this river (doublings)
constexpr int PIECE=23;      // numbers in one piece of a river: start, control point and end of its curve (x, y, metres from the middle of the tile), height of the water at these three over the sea, half its width at its start and end (0 at a spring), its depth there, how far the ground there stands over the bank (three as well), how it bends (three: 1 is a sharp bend to the right), how far it is braided at its start and end, how many of its own widths these two lie above its mouth
// Rivers: n x n tiles of `scale` metres, 32 bits each: first piece * 32 + number of pieces; at start[1] the pieces, up to start[2]. `offset`: the widest ray that looks for them.
// File, little-endian: 16 words {MAGIC, VERSION, squares, rows, ...}; then 32 words for each square, the widest first: {cells along a side, first row, rows, 0, double cell, c[3], e[3], f[3]};
// then a Row for each layer of each square; then the data: the cells row by row, then the means of 2 x 2, 4 x 4 ... (for kinds the most common one). x runs along e, y along f, as in ranges.hpp.
struct Row {uint32_t layer,type,n,levels;float scale,offset;uint64_t at;uint64_t start[LEVELS];};      // at: byte in the file; start: byte of each level after that. value = stored * scale + offset
struct Square {
    int n=0;double cell=0,c[3]{},e[3]{},f[3]{},half=0;const Row* of[LAYERS]{};const char* file=nullptr;
    const char* data(const Row& r,int level)const{return file+r.at+r.start[level];}
};
struct Map {
    int count=0;Square list[SQUARES];
    explicit Map(const char* path){
        if(!path||!*path)return;
        size_t bytes=0;const uint32_t* h=ranges::Map::open(path,bytes);const auto wrong=[]{throw std::runtime_error("PERI_LAND is not a sheet of this version");};
        if(bytes<4096||h[0]!=MAGIC||h[1]!=VERSION||h[2]<1||h[2]>SQUARES||bytes<64+size_t(h[2])*128+size_t(h[3])*sizeof(Row))wrong();
        const Row* rows=reinterpret_cast<const Row*>(h+16+h[2]*32);
        for(uint32_t k=0;k<h[2];k++){
            const uint32_t* w=h+16+k*32;Square& q=list[k];q.n=int(w[0]);q.file=reinterpret_cast<const char*>(h);double d[10];std::memcpy(d,w+4,sizeof d);
            q.cell=d[0];for(int j=0;j<3;j++)q.c[j]=d[1+j],q.e[j]=d[4+j],q.f[j]=d[7+j];q.half=.5*q.n*q.cell;
            if(q.n<64||q.n>8192||(q.n&(q.n-1))||w[1]+w[2]>h[3]||!(q.cell>0))wrong();
            for(uint32_t r=w[1];r<w[1]+w[2];r++){
                const Row& a=rows[r];if(a.layer>=LAYERS||a.type<U8||a.type>LINES||(a.type==F32)!=(a.layer==ground)||(a.type==LINES)!=(a.layer==river_lines)||a.levels<1||a.levels>LEVELS||a.n<4||a.n>uint32_t(q.n)||(a.n&(a.n-1))||(a.n>>(a.levels-1))<4)wrong();
                const size_t side=a.n>>(a.levels-1),one=a.type>=F32?4:a.type>=U16?2:1;if(a.at+a.start[a.levels-1]+side*side*one>bytes||(a.type==LINES&&(a.start[1]>a.start[2]||a.at+a.start[2]>bytes)))wrong();
                q.of[a.layer]=&a;
            }
        }
        // All of it is read before the first picture: a flight over this land must not wait for the disk. The pages belong to the system, every program shares them.
        char* all=reinterpret_cast<char*>(const_cast<uint32_t*>(h));::madvise(all,bytes,MADV_WILLNEED);::madvise(all,bytes,MADV_POPULATE_READ);
        count=int(h[2]);
    }
};
inline const Map active(std::getenv("PERI_LAND"));
inline bool on(){return active.count>0;}
constexpr float CORE=.66f;      // the layer `known` is 1 up to here, in parts of the way from the middle of a square to its edge, along a square with round corners
constexpr float INNER=.58f;     // the largest square with sharp corners that lies inside it: there nobody needs to read the layer
constexpr float OWN=.066f;       // from here on, in parts of its width from the edge, the ground of a square is more its own than that of the wider one: from here on its rivers count
// How far a point of a square counts: 0 on its edge, 1 from a 32nd of its width inside.
template<class T> inline T ramp(const Square& q,T u,T v){
    const float width=float(q.half/16);
    if constexpr(sizeof(T)==8){const double t=std::clamp((q.half-std::max(std::abs(u),std::abs(v)))/width,0.,1.);return t*t*(3-2*t);}
    else return ease(sat((float(q.half)-hi(absF(u),absF(v)))*(1.f/width)));
}
// How far the whole land counts against the older land round it: the layer `known` of the widest square, whose uneven edge follows valleys and ridges.
inline double counts(const Square& q,double u,double v){
    const Row* r=q.of[known];if(!r)return 1;
    if(std::max(std::abs(u),std::abs(v))>=q.half)return 0;
    if(std::max(std::abs(u),std::abs(v))<q.half*INNER)return 1;
    const int n=int(r->n);const double s=n/(2*q.half),a=(u+q.half)*s,b=(v+q.half)*s,i=std::floor(a),j=std::floor(b),t=a-i-.5,w=b-j-.5,wx[3]={.5*(.5-t)*(.5-t),.75-t*t,.5*(.5+t)*(.5+t)},wy[3]={.5*(.5-w)*(.5-w),.75-w*w,.5*(.5+w)*(.5+w)};
    const uint16_t* p=reinterpret_cast<const uint16_t*>(q.data(*r,0));const int x=std::clamp(int(i),1,n-2)-1,y=std::clamp(int(j),1,n-2)-1;double sum=0;for(int m=0;m<3;m++)for(int l=0;l<3;l++)sum+=wx[l]*wy[m]*p[size_t(y+m)*n+x+l];
    return std::clamp(sum*double(r->scale),0.,1.);
}
// The ground at a point in metres over the sea, and how much it counts there. For feet and for everything that needs one exact height.
inline double height(double x,double y,double z,double& inside){
    double rest=1,sum=0;inside=0;
    for(int k=0;k<active.count;k++){
        const Square& q=active.list[k];const Row* r=q.of[ground];if(!r||x*q.c[0]+y*q.c[1]+z*q.c[2]<=0)continue;
        const double u=x*q.e[0]+y*q.e[1]+z*q.e[2],v=x*q.f[0]+y*q.f[1]+z*q.f[2],w=ramp(q,u,v);if(w<=0)continue;
        const int n=int(r->n);const double s=n/(2*q.half),a=(u+q.half)*s-.5,b=(v+q.half)*s-.5,i=std::floor(a),j=std::floor(b);double wx[4],wy[4],h=0;ranges::weights(a-i,wx);ranges::weights(b-j,wy);
        const float* p=reinterpret_cast<const float*>(q.data(*r,0));const auto at=[&](double c,int m){return std::clamp(int(c)-1+m,0,n-1);};
        for(int m=0;m<4;m++)for(int l=0;l<4;l++)h+=wx[l]*wy[m]*double(p[size_t(at(j,m))*n+at(i,l)]);
        sum=rest<1?sum+(h-sum)*w:h;rest*=1-w;
    }
    if(rest>=1)return 0;
    const Square& q=active.list[0];const double r=1.e7/std::sqrt(x*x+y*y+z*z);inside=(1-rest)*counts(q,x*q.e[0]+y*q.e[1]+z*q.e[2],x*q.f[0]+y*q.f[1]+z*q.f[2]);if(inside>0)inside*=erosion::free(x*r,y*r,z*r);return sum;
}
struct Eye;
struct Kind {I kind;F share;I next;F beside;};      // next: the kind that holds the second most, and how much
struct Here {
    const Eye* eye=nullptr;F inside=0.f,footprint=0.f;int count=0;
    struct Part {int square;F du,dv,weight;} part[SQUARES];      // the finest square first
    F operator()(Layer layer)const;
    Kind id(Layer layer)const;
    F lakes()const;      // height over the sea of the still water in this hollow, also where its shore is dry; 0: none
    V colour()const{return V((*this)(red),(*this)(green),(*this)(blue));}
    F cell()const{F rest(1.f),sum(0.f);for(int k=0;k<count;k++){sum=sum+part[k].weight*rest*float(active.list[part[k].square].cell);rest=rest*(1.f-part[k].weight);}return hi(1.f,sum/hi(1.f-rest,1.e-6f));}      // width of the cells here, metres
    bool has(Layer layer)const{for(int k=0;k<count;k++)if(active.list[part[k].square].of[layer])return true;return false;}
    template<bool grad> F height(V& slope)const;      // of the ground, metres over the eye's own, and its slope
};
// One eye and the packets of rays around it.
struct Eye {
    struct Local {float whole[2][LEVELS],part[2][LEVELS],inv[LEVELS],u,v;Vec e,f;bool near=false;} local[SQUARES];
    erosion::Origin places{};int count=0;double inside=0,own=0;float water=0.f,fine=0.f,river=1.e6f;      // at the eye's foot: the sheet's ground in metres over the sea, the depth of the water on it, what land-detail.hpp adds, and the way to the bank if that water is a river (negative, else 1e6)
    double ground()const{return own+double(fine);}
    F low(float level)const{return F(float(7790.+ground()-double(level)));}      // from the ground here to the datum of a frame at this level
    void init(double x,double y,double z){      // metres from the middle of the planet, on its datum
        count=0;inside=own=0;water=fine=0.f;river=1.e6f;if(!on())return;
        places.init(x,y,z);own=height(x,y,z,inside);
        for(int k=0;k<active.count;k++){
            const Square& q=active.list[k];Local& a=local[k];a.near=x*q.c[0]+y*q.c[1]+z*q.c[2]>0;if(!a.near)continue;count=k+1;
            const double at[2]={x*q.e[0]+y*q.e[1]+z*q.e[2],x*q.f[0]+y*q.f[1]+z*q.f[2]};a.u=float(at[0]);a.v=float(at[1]);
            for(int l=0;(q.n>>l)>=4&&l<LEVELS;l++){const double s=(q.n>>l)/(2*q.half);a.inv[l]=float(s);for(int d=0;d<2;d++){const double w=(at[d]+q.half)*s-.5;a.whole[d][l]=float(std::floor(w));a.part[d][l]=float(w-std::floor(w));}}
            a.e={float(q.e[0]),float(q.e[1]),float(q.e[2])};a.f={float(q.f[0]),float(q.f[1]),float(q.f[2])};
        }
    }
    F counts(F du,F dv)const;
    Here at(V p,F footprint)const{
        Here out;out.eye=this;out.footprint=footprint;F rest(1.f);
        for(int k=count-1;k>=0;k--){
            const Local& a=local[k];if(!a.near)continue;
            const F du=dot(V(a.e),p),dv=dot(V(a.f),p),w=ramp(active.list[k],du+a.u,dv+a.v);if(!any(w>0.f))continue;
            out.part[out.count++]={k,du,dv,w};rest=rest*(1.f-w);
        }
        out.inside=1.f-rest;if(out.count)out.inside=out.inside*places.free(p)*counts(dot(V(local[0].e),p),dot(V(local[0].f),p));return out;
    }
};
// Calls use(level, share of each ray) for the one or two levels of a layer whose cells are as wide as the ray.
template<class Use> inline void levels(F footprint,const Square& q,const Row& r,Use&& use){
    const float top=float(r.levels-1);F l=0.f,part=0.f;const F wide=footprint*float(1.25*r.n/(2*q.half));
    if(any(wide>1.f)){F w=hi(1.f,wide),e=0.f;for(int z=0;z<int(top);z++){const auto big=w>1.9999999f;w=sel(big,w*.5f,w);e=sel(big,e+1.f,e);}l=e;part=sel(e>top-.5f,F(0.f),lo(1.f,w-1.f));}
    for(int k=0;k<int(r.levels);k++){const F w=mask(1.f-part,absF(l-float(k))<.5f)+mask(part,absF(l-float(k-1))<.5f);if(any(w>0.f))use(k,w);}
}
inline I load(const void* base,I at,int scale){return scale==1?_mm512_i32gather_epi32(at,base,1):scale==2?_mm512_i32gather_epi32(at,base,2):_mm512_i32gather_epi32(at,base,4);}
// Number `slot` of the cells that one word holds, as it is stored.
inline F pick(I word,uint32_t type,int slot){
    if(type==U8)return toF(_mm512_srli_epi32(_mm512_slli_epi32(word,unsigned(24-8*slot)),24));
    if(type==I8)return toF(_mm512_srai_epi32(_mm512_slli_epi32(word,unsigned(24-8*slot)),24));
    if(type==U16)return toF(_mm512_srli_epi32(_mm512_slli_epi32(word,unsigned(16-16*slot)),16));
    return toF(_mm512_srai_epi32(_mm512_slli_epi32(word,unsigned(16-16*slot)),16));
}
inline int shift(const Square& q,const Row& r){return __builtin_ctz(unsigned(q.n))-__builtin_ctz(r.n);}      // levels between the cells of the square and those of the layer
// Smooth mean of a layer at one of its levels, as stored: a quadratic B-spline over 3 x 3 cells.
inline F spline(const Eye::Local& a,const Square& q,const Row& r,int l,F du,F dv){
    const int n=int(r.n>>l),z=l+shift(q,r);const char* data=q.data(r,l);
    const F x=du*a.inv[z]+a.part[0][z]+.5f,y=dv*a.inv[z]+a.part[1][z]+.5f,i=floorF(x),j=floorF(y),t=x-i-.5f,v=y-j-.5f;
    const F wx[3]={.5f*sq(.5f-t),.75f-t*t,.5f*sq(.5f+t)},wy[3]={.5f*sq(.5f-v),.75f-v*v,.5f*sq(.5f+v)};
    const I row=toI(hi(1.f,lo(float(n-2),j+a.whole[1][z]))),col=toI(hi(1.f,lo(float(n-2),i+a.whole[0][z])));I at=addi(muli(addi(row,ivec(-1)),n),addi(col,ivec(-1)));F h(0.f);
    for(int m=0;m<3;m++){
        F c[3];if(r.type<=I8){const I b=load(data,at,1);for(int d=0;d<3;d++)c[d]=pick(b,r.type,d);}
        else{const I b=load(data,at,2),e=load(data,addi(at,ivec(2)),2);c[0]=pick(b,r.type,0);c[1]=pick(b,r.type,1);c[2]=pick(e,r.type,0);}
        h=h+wy[m]*(wx[0]*c[0]+wx[1]*c[1]+wx[2]*c[2]);at=addi(at,ivec(n));
    }
    return h;
}
inline F Eye::counts(F du,F dv)const{
    const Square& q=active.list[0];const Row* r=q.of[known];const Local& a=local[0];if(!r)return F(1.f);
    const F far=hi(absF(du+a.u),absF(dv+a.v));if(all(far<float(q.half)*INNER))return F(1.f);
    return sel(far<float(q.half)*INNER,F(1.f),mask(sat(spline(a,q,*r,0,du,dv)*r->scale),far<float(q.half)));
}
inline F Here::operator()(Layer layer)const{
    F rest(1.f),sum(0.f);
    for(int k=0;k<count;k++){
        const Square& q=active.list[part[k].square];const Row* r=q.of[layer];if(!r)continue;
        F value(0.f);levels(footprint,q,*r,[&](int l,F w){value=value+w*spline(eye->local[part[k].square],q,*r,l,part[k].du,part[k].dv);});
        const F w=part[k].weight*rest;sum=sum+w*(value*r->scale+r->offset);rest=rest*(1.f-part[k].weight);if(!any(rest>0.f))break;      // the finer square hides the wider ones
    }
    return sum/hi(1.f-rest,1.e-6f);
}
// The level belongs to the whole lake and to the cells round it, so the ground itself draws the shore.
inline F Here::lakes()const{
    F out(0.f),open(1.f);
    for(int k=0;k<count;k++){
        const Square& q=active.list[part[k].square];const Row *r=q.of[lake],*h=q.of[lake_level];if(!r||!h)continue;
        const Eye::Local& a=eye->local[part[k].square];
        levels(footprint,q,*r,[&](int l,F share){
            const F here=mask(open,(part[k].weight>.5f)&(share>.4999f));if(!any(here>0.f))return;open=sel(here>0.f,F(0.f),open);
            const F full=spline(a,q,*r,l,part[k].du,part[k].dv)*r->scale;const Mask wet=(here>0.f)&(full>(l?.5f:.125f));if(!any(wet))return;
            const int n=int(r->n>>l),z=l+shift(q,*r);const F x=part[k].du*a.inv[z]+a.part[0][z]+.5f,y=part[k].dv*a.inv[z]+a.part[1][z]+.5f;
            const I at=addi(muli(toI(hi(0.f,lo(float(n-1),floorF(y)+a.whole[1][z]))),n),toI(hi(0.f,lo(float(n-1),floorF(x)+a.whole[0][z]))));
            out=sel(wet,pick(load(q.data(*h,l),at,2),U16,0)*h->scale,out);
        });
    }
    return out;
}
// Shifts a place between four cells by up to half a cell, never past them. A border between two kinds then winds as a real one does, where the cells alone would give stairs. x, y: the place in cells, less `u` and `v`; wide: of the ray, in cells.
inline void wander(float u,float v,F x,F y,F wide,F& t,F& s){
    F a(0.f),b(0.f);
    for(const float often:{.5f,1.f,2.f,4.f,8.f}){
        const F seen=.42f/(often+.5f)*smooth(.5f,.25f,wide*often);if(!any(seen>0.f))break;      // no bend narrower than two pixels
        const F p=x*often+(u*often-std::floor(u*often)),q=y*often+(v*often-std::floor(v*often)),i=floorF(p),j=floorF(q),e=ease(p-i),f=ease(q-j);F to[2][4];
        for(int n=0;n<4;n++){
            const I h=hash(addi(addi(muli(addi(toI(i),ivec(int(std::floor(u*often))+(n&1))),0x2c1b3c6d),muli(addi(toI(j),ivec(int(std::floor(v*often))+(n>>1))),0x297a2d39)),ivec(int(often*2.f)*0x3d4d51cb)));
            for(int d=0;d<2;d++)to[d][n]=toF(_mm512_and_si512(shr(h,8*d),ivec(255)))*(2.f/255.f)-1.f;
        }
        a=a+seen*mix(mix(to[0][0],to[0][1],e),mix(to[0][2],to[0][3],e),f);b=b+seen*mix(mix(to[1][0],to[1][1],e),mix(to[1][2],to[1][3],e),f);
    }
    t=sat(t+a*4.f*t*(1.f-t));s=sat(s+b*4.f*s*(1.f-s));
}
// The kind that holds most of a spot: the four cells round it vote with their nearness.
inline Kind Here::id(Layer layer)const{
    Kind out{_mm512_setzero_si512(),F(0.f),_mm512_setzero_si512(),F(0.f)};F open(1.f);
    for(int k=0;k<count;k++){
        const Square& q=active.list[part[k].square];const Row* r=q.of[layer];if(!r)continue;
        const Eye::Local& a=eye->local[part[k].square];const int s=shift(q,*r);
        levels(footprint,q,*r,[&](int l,F share){
            const F here=mask(open,(part[k].weight>.5f)&(share>.4999f));if(!any(here>0.f))return;
            const int n=int(r->n>>l),z=l+s;const char* data=q.data(*r,l);
            const F x=part[k].du*a.inv[z]+a.part[0][z],y=part[k].dv*a.inv[z]+a.part[1][z],i=floorF(x),j=floorF(y);F t=x-i,v=y-j;
            const I at=addi(muli(toI(hi(0.f,lo(float(n-2),j+a.whole[1][z]))),n),toI(hi(0.f,lo(float(n-2),i+a.whole[0][z])))),low=load(data,at,1),high=load(data,addi(at,ivec(n)),1);
            const F c[4]={pick(low,U8,0),pick(low,U8,1),pick(high,U8,0),pick(high,U8,1)};F all[4],best(-1.f),kind(0.f),beside(0.f),next(0.f);
            if(any(absF(c[0]-c[1])+absF(c[0]-c[2])+absF(c[0]-c[3])>.5f))wander(a.whole[0][z],a.whole[1][z],x,y,footprint*a.inv[z],t,v);
            const F w[4]={(1.f-t)*(1.f-v),t*(1.f-v),(1.f-t)*v,t*v};
            for(int m=0;m<4;m++){all[m]=F(0.f);for(int o=0;o<4;o++)all[m]=all[m]+mask(w[o],absF(c[o]-c[m])<.5f);const auto more=all[m]>best;kind=sel(more,c[m],kind);best=sel(more,all[m],best);}
            for(int m=0;m<4;m++){const auto more=(all[m]>beside)&(absF(c[m]-kind)>.5f);next=sel(more,c[m],next);beside=sel(more,all[m],beside);}
            const auto mine=here>0.f;out.kind=toI(sel(mine,kind,toF(out.kind)));out.share=sel(mine,best,out.share);out.next=toI(sel(mine,next,toF(out.next)));out.beside=sel(mine,beside,out.beside);open=sel(mine,F(0.f),open);
        });
    }
    return out;
}
template<bool grad> inline F Here::height(V& slope)const{
    F sum(0.f);V tilt(0.f);const float low=float(eye->own);bool first=true;int from=0;
    while(from<count-1&&!(active.list[part[from].square].of[ground]&&!any(part[from].weight<1.f)))from++;      // what a finer square hides altogether need not be read
    for(int k=from;k>=0;k--){      // the finer square lies on the wider one
        const Square& q=active.list[part[k].square];const Row* r=q.of[ground];if(!r)continue;
        const Eye::Local& a=eye->local[part[k].square];const int s=shift(q,*r);F value(0.f),gu(0.f),gv(0.f);
        levels(footprint,q,*r,[&](int l,F w){
            const int n=int(r->n>>l),z=l+s;const char* data=q.data(*r,l);
            const F x=part[k].du*a.inv[z]+a.part[0][z],y=part[k].dv*a.inv[z]+a.part[1][z],i=floorF(x),j=floorF(y),t=x-i,v=y-j,t1=1.f-t,v1=1.f-v;
            I at=addi(muli(toI(hi(0.f,lo(float(n-4),j+a.whole[1][z]-1.f))),n),toI(hi(0.f,lo(float(n-4),i+a.whole[0][z]-1.f))));
            F wx[4]={t1*t1*t1*(1.f/6),(4.f-6.f*t*t+3.f*t*t*t)*(1.f/6),0.f,t*t*t*(1.f/6)};wx[2]=1.f-wx[0]-wx[1]-wx[3];
            F wy[4]={v1*v1*v1*(1.f/6),(4.f-6.f*v*v+3.f*v*v*v)*(1.f/6),0.f,v*v*v*(1.f/6)};wy[2]=1.f-wy[0]-wy[1]-wy[3];
            const F dx[4]={-.5f*t1*t1,1.5f*t*t-2.f*t,.5f+t-1.5f*t*t,.5f*t*t},dy[4]={-.5f*v1*v1,1.5f*v*v-2.f*v,.5f+v-1.5f*v*v,.5f*v*v};F h(0.f),hu(0.f),hv(0.f);
            for(int m=0;m<4;m++){
                F line(0.f),side(0.f);for(int d=0;d<4;d++){const F c=F(_mm512_i32gather_ps(addi(at,ivec(d)),data,4))-low;line=line+wx[d]*c;if constexpr(grad)side=side+dx[d]*c;}
                h=h+wy[m]*line;if constexpr(grad){hu=hu+wy[m]*side;hv=hv+dy[m]*line;}at=addi(at,ivec(n));
            }
            value=value+w*h;if constexpr(grad){gu=gu+w*hu*a.inv[z];gv=gv+w*hv*a.inv[z];}
        });
        const V mine=V(a.e)*gu+V(a.f)*gv;if(first){sum=value;tilt=mine;first=false;continue;}
        const F w=part[k].weight,more=value-sum;sum=sum+w*more;
        if constexpr(grad){      // and the seam between the two leans too
            const F u=part[k].du+a.u,v=part[k].dv+a.v,x=absF(u),y=absF(v),t=sat((float(q.half)-hi(x,y))*float(16/q.half)),lean=more*t*(1.f-t)*float(-96/q.half);const auto along=x>y;
            tilt=mix(tilt,mine,w)+V(a.e)*mask(sel(u>0.f,lean,0.f-lean),along)+V(a.f)*mask(sel(v>0.f,lean,0.f-lean),Mask(~along));
        }
    }
    if constexpr(grad)slope=tilt;return sum;
}
}
