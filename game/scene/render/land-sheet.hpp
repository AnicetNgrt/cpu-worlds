#pragma once
#include "simd.hpp"
#include <cstddef>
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
}
#include "land-world.hpp"
namespace peri::landsheet {
inline bool on(){return active.count>0||world.on();}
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
    const double r=1.e7/std::sqrt(x*x+y*y+z*z);if(rest<1){const Square& q=active.list[0];inside=(1-rest)*counts(q,x*q.e[0]+y*q.e[1]+z*q.e[2],x*q.f[0]+y*q.f[1]+z*q.f[2]);}
    if(world.on()&&inside<1){const double d[3]={x*r*1.e-7,y*r*1.e-7,z*r*1.e-7};double share;const double h=world.height(d,share),all=inside+(1-inside)*share;if(all>0)sum=(sum*inside+h*(1-inside)*share)/all;inside=all;}
    if(inside>0)inside*=erosion::free(x*r,y*r,z*r);return sum;
}
struct Eye;
struct Kind {I kind;F share;I next;F beside;};      // next: the kind that holds the second most, and how much
struct Here {
    const Eye* eye=nullptr;F inside=0.f,footprint=0.f;int count=0,leaves=0;F first,below;V p;      // with leaves only: first: how much the squares count, and below: the tiles under them; p: the places
    struct Part {int square;F du,dv,weight;} part[SQUARES];      // the finest square first
    static constexpr int LEAVES=64;Leaf leaf[LEAVES];      // the finest tiles first
    Here()=default;
    Here(const Here& a){*this=a;}
    Here& operator=(const Here& a){eye=a.eye;inside=a.inside;footprint=a.footprint;count=a.count;leaves=a.leaves;std::copy_n(a.part,count,part);if(leaves){first=a.first;below=a.below;p=a.p;std::copy_n(a.leaf,leaves,leaf);}return *this;}
    F operator()(Layer layer)const;
    // What the tiles add stands in functions of its own: land without them pays nothing for it.
    [[gnu::noinline]] F tiles(Layer layer,F& open)const;      // the same from the tiles alone; open: the share of the place that none of them has
    [[gnu::noinline]] F over(Layer layer,F squares,F rest)const;      // the squares on the tiles; rest: the share that no square has
    [[gnu::noinline]] V ways(Layer e,Layer n,V up)const;
    template<bool grad> [[gnu::noinline]] F raised(F squares,bool none,V& slope)const;
    V way(Layer e,Layer n,V up)const;      // a direction or slope that two layers hold, as a vector on the ground: along the sides of a square, in a tile to the east and north
    Kind id(Layer layer)const;
    F lakes()const;      // height over the sea of the still water in this hollow, also where its shore is dry; 0: none
    V colour()const{return V((*this)(red),(*this)(green),(*this)(blue));}
    F cell()const{      // width of the cells here, metres
        F rest(1.f),sum(0.f);for(int k=0;k<count;k++){sum=sum+part[k].weight*rest*float(active.list[part[k].square].cell);rest=rest*(1.f-part[k].weight);}
        F all=sum/hi(1.f-rest,1.e-6f);if(leaves){rest=F(1.f);sum=F(0.f);for(int k=0;k<leaves;k++){sum=sum+leaf[k].weight*rest*leaf[k].node->cell;rest=rest*(1.f-leaf[k].weight);}const F some=first+below;all=sel(some>0.f,(sum/hi(1.f-rest,1.e-6f)*below+all*first)/hi(some,1.e-20f),all);}
        return hi(1.f,all);
    }
    bool has(Layer layer)const{for(int k=0;k<count;k++)if(active.list[part[k].square].of[layer])return true;for(int k=0;k<leaves;k++)for(const Node* q=leaf[k].node;q;q=q->up)if(q->of[layer])return true;return false;}
    template<bool grad> F height(V& slope)const;      // of the ground, metres over the eye's own, and its slope
};
// One eye and the packets of rays around it.
struct Eye {
    struct Local {float whole[2][LEVELS],part[2][LEVELS],inv[LEVELS],low[2][LEVELS],high[2][2][LEVELS],u,v;int first[LEVELS];Vec e,f;bool near=false;} local[SQUARES];      // low, high, first: see held()
    erosion::Origin places{};int count=0;double inside=0,own=0;float water=0.f,fine=0.f,river=1.e6f;      // at the eye's foot: the sheet's ground in metres over the sea, the depth of the water on it, what land-detail.hpp adds, and the way to the bank if that water is a river (negative, else 1e6)
    double ground()const{return own+double(fine);}
    F low(float level)const{return F(float(7790.+ground()-double(level)));}      // from the ground here to the datum of a frame at this level
    void init(double x,double y,double z){      // metres from the middle of the planet, on its datum
        count=0;inside=own=0;water=fine=0.f;river=1.e6f;if(!on())return;
        places.init(x,y,z);own=height(x,y,z,inside);stand(x,y,z);
        for(int k=0;k<active.count;k++){
            const Square& q=active.list[k];Local& a=local[k];a.near=x*q.c[0]+y*q.c[1]+z*q.c[2]>0;if(!a.near)continue;count=k+1;
            const double at[2]={x*q.e[0]+y*q.e[1]+z*q.e[2],x*q.f[0]+y*q.f[1]+z*q.f[2]};a.u=float(at[0]);a.v=float(at[1]);
            for(int l=0;(q.n>>l)>=4&&l<LEVELS;l++){const double s=(q.n>>l)/(2*q.half);a.inv[l]=float(s);for(int d=0;d<2;d++){const double w=(at[d]+q.half)*s-.5;const float in=float(std::floor(w));a.whole[d][l]=in;a.part[d][l]=float(w-std::floor(w));a.low[d][l]=1.f-in;for(int k=0;k<2;k++)a.high[k][d][l]=float((q.n>>l)-1-k)-.001f-in;}a.first[l]=(int(a.whole[1][l])-1)*(q.n>>l)+int(a.whole[0][l])-1;}
            a.e={float(q.e[0]),float(q.e[1]),float(q.e[2])};a.f={float(q.f[0]),float(q.f[1]),float(q.f[2])};
        }
    }
    // On the cube: the face under the eye, the metres to the next one, and where the rays are on each.
    Face face[6];int below;float room;
    void stand(double x,double y,double z){
        const double r=1/std::sqrt(x*x+y*y+z*z),d[3]={x*r,y*r,z*r};double up[6];below=0;for(int f=0;f<6;f++){const double* n=world.cube.n[f];up[f]=n[0]*d[0]+n[1]*d[1]+n[2]*d[2];if(up[f]>up[below])below=f;}
        face[below].init(below,d);grid.stand(face[below],d);if(!world.on())return;      // the others are for the tiles only: every plant and stone has an eye
        double next=-1;for(int f=0;f<6;f++)if(f!=below)face[f].init(f,d),next=std::max(next,up[f]);room=float((up[below]-next)*.7*World::RADIUS);
    }
    // For shapes finer than cells: metres along the face under the eye, the same for every eye on it. They are a little shorter away from its middle, and skew towards its corners.
    struct Grid {
        static constexpr double CELL=World::RADIUS*1.57079632679489661923/32768;static constexpr float KNOT=float(1/CELL);      // 479 m: shapes stand on knots, a whole number of them in each such cell
        double at[2];int whole[2];float part[2];Vec e,f,u,v;      // the eye's place; its cell and where in it; e, f: how both change with a metre; u, v: a metre of each, in metres
        void stand(const Face& a,const double* up){
            for(int k=0;k<2;k++){at[k]=a.at[k]*32768*CELL;whole[k]=int(std::floor(a.at[k]*32768));part[k]=float(a.at[k]*32768-whole[k]);}
            const auto times=[](Vec q,float s){return Vec{q.x*s,q.y*s,q.z*s};};const auto cross=[](Vec a,Vec b){return Vec{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};};const auto dot=[](Vec a,Vec b){return a.x*b.x+a.y*b.y+a.z*b.z;};
            const float turn=float(.63661977236758134308*32768*CELL);e=times(a.e[0],turn);f=times(a.e[1],turn);const Vec n{float(up[0]),float(up[1]),float(up[2])};u=cross(f,n);v=cross(n,e);u=times(u,1.f/dot(u,e));v=times(v,1.f/dot(v,f));
        }
    } grid;
    void across(V p,F& u,F& v)const{      // on that grid, from the eye's foot
        constexpr float all=float(32768*Grid::CELL);const Face& q=face[below];const F a=dot(V(q.e[0]),p),b=dot(V(q.e[1]),p);
        if(any(hi(absF(a),absF(b))>.0099f)){u=q.along(0,p)*all;v=q.along(1,p)*all;return;}
        const F s=a/(1.f+dot(V(q.g[0]),p)),t=b/(1.f+dot(V(q.g[1]),p));u=s*(Face::NEAR*all-Face::CURVE*all*s*s);v=t*(Face::NEAR*all-Face::CURVE*all*t*t);
    }
    [[gnu::noinline]] void lower(Here& out,V p)const{      // the tiles under the squares
        const Mask open=out.inside<1.f;if(!open)return;
        out.first=out.inside;out.below=F(0.f);out.p=p;const F left=tiles(out,p,open);if(!out.leaves)return;
        F none(1.f);const F share=out.tiles(known,none);out.below=(1.f-out.first)*(1.f-left)*sel(none<1.f,sat(share),F(1.f));out.inside=out.first+out.below;
    }
    F tiles(Here& out,V p,Mask open)const{      // fills out.leaf for these rays; how much of each place they leave open
        const float finest=float(world.finest),coarsest=float(world.coarsest);const F wide=hi(1.f,out.footprint*float(1.25/world.wide(world.finest)));      // as in levels() below
        F level=finest-F(_mm512_getexp_ps(wide.v)),part=F(_mm512_getmant_ps(wide.v,_MM_MANT_NORM_1_2,_MM_MANT_SIGN_zero))-1.f,rest(1.f);const Mask over=level<coarsest+.5f;level=hi(level,coarsest);part=sel(over,F(0.f),part);
        const Mask near=dot(p,p)<room*room;F best=F(face[below].up)+dot(V(face[below].n),p),which=F(float(below));
        if(open&Mask(~near))for(int f=0;f<6;f++){const F q=F(face[f].up)+dot(V(face[f].n),p);const Mask more=q>best;best=sel(more,q,best);which=sel(more,F(float(f)),which);}
        for(int f=0;f<6;f++){
            Mask mine=open&(absF(which-float(f))<.5f);if(!mine)continue;
            const F s=face[f].along(0,p),t=face[f].along(1,p);
            for(int l=int(_mm512_mask_reduce_max_ps(mine,level.v));l>=world.coarsest&&mine;l--){
                const Mask here=mine&(level>float(l)-.5f);if(!here)continue;
                const float across=float(SPAN)*float(1<<l);const double a=face[f].at[0]*(1<<l),b=face[f].at[1]*(1<<l),i=std::floor(a),j=std::floor(b);const int last=(1<<l)-1;
                const F x=s*across+float((a-i)*SPAN),y=t*across+float((b-j)*SPAN),tx=hi(float(-i),lo(float(last-i),floorF(x*(1.f/SPAN)))),ty=hi(float(-j),lo(float(last-j),floorF(y*(1.f/SPAN)))),share=sel(level<float(l)+.5f,1.f-part,F(1.f));
                alignas(64) float at[2][16];_mm512_store_ps(at[0],tx.v);_mm512_store_ps(at[1],ty.v);
                for(Mask todo=here;todo;){
                    const int k=__builtin_ctz(todo);const Mask same=todo&(absF(tx-at[0][k])<.5f)&(absF(ty-at[1][k])<.5f);todo&=Mask(~same);
                    const Node* q=world.find(f,l,int(i)+int(at[0][k]),int(j)+int(at[1][k]));if(!q){mine&=Mask(~same);continue;}
                    if(q->level<l){level=sel(same,F(float(q->level)),level);part=sel(same,F(0.f),part);continue;}
                    if(out.leaves==Here::LEAVES)break;
                    Leaf& leaf=out.leaf[out.leaves++];leaf.node=q;leaf.x=x-at[0][k]*float(SPAN)-.5f;leaf.y=y-at[1][k]*float(SPAN)-.5f;leaf.weight=share;if(q->alone)leaf.weight=leaf.weight*landsheet::counts(*q,leaf.x,leaf.y);
                    leaf.weight=mask(leaf.weight,same);rest=rest*(1.f-leaf.weight);
                }
                mine&=rest>0.f;
            }
        }
        return rest;
    }
    F counts(F du,F dv)const;
    Here at(V p,F footprint)const{
        Here out;out.eye=this;out.footprint=footprint;F rest(1.f);
        for(int k=count-1;k>=0;k--){
            const Local& a=local[k];if(!a.near)continue;
            const F du=dot(V(a.e),p),dv=dot(V(a.f),p),w=ramp(active.list[k],du+a.u,dv+a.v);if(!any(w>0.f))continue;
            out.part[out.count++]={k,du,dv,w};rest=rest*(1.f-w);
        }
        out.inside=1.f-rest;if(out.count)out.inside=out.inside*counts(dot(V(local[0].e),p),dot(V(local[0].f),p));
        if(world.on())lower(out,p);
        if(out.count||out.leaves)out.inside=out.inside*places.free(p);
        return out;
    }
};
// Calls use(level, share of each ray) for the one or two levels of a layer whose cells are as wide as the ray.
template<class Use> inline void levels(F footprint,const Square& q,const Row& r,Use&& use){
    static_assert(LEVELS<=32);
    const F wide=footprint*float(1.25*r.n/(2*q.half));
    if(r.levels==1||!any(wide>1.f)){use(0,F(1.f));return;}
    // Mixed exceptional widths retain the original mask semantics,
    // including NaN in a lane when a neighbour requested that tap.
    // Test the product, since scaling a finite width can overflow.
    if(_mm512_fpclass_ps_mask(wide.v,0x99)){
        const float top=float(r.levels-1);
        F w=hi(1.f,wide),e=0.f;
        for(int z=0;z<int(top);++z){
            const auto big=w>1.9999999f;
            w=sel(big,w*.5f,w);e=sel(big,e+1.f,e);
        }
        const F part=sel(e>top-.5f,F(0.f),lo(1.f,w-1.f));
        for(int k=0;k<int(r.levels);++k){
            const F share=mask(1.f-part,absF(e-float(k))<.5f)+mask(part,absF(e-float(k-1))<.5f);
            if(any(share>0.f))use(k,share);
        }
        return;
    }
    // Dividing by two down to [1,2) only changes the exponent. The
    // significand keeps all the original bits of the blend. The finest
    // and coarsest levels each have just one tap outside the pyramid.
    const F top=float(r.levels-1),w=hi(1.f,wide);
    const F level=lo(F(_mm512_getexp_ps(w.v)),top);
    const F part=mask(F(_mm512_getmant_ps(w.v,_MM_MANT_NORM_1_2,_MM_MANT_SIGN_zero))-1.f,level<top);
    // One bit per requested level. Visit those levels in increasing
    // order, even when adjacent rays lie many levels apart at a cliff.
    const I bits=_mm512_sllv_epi32(ivec(1),toI(level));
    const I next=_mm512_maskz_slli_epi32(part>0.f,bits,1);
    unsigned todo=_mm512_reduce_or_epi32(_mm512_or_si512(bits,next));
    for(;todo;todo&=todo-1){
        const int k=__builtin_ctz(todo);
        const F share=mask(1.f-part,absF(level-float(k))<.5f)+mask(part,absF(level-float(k-1))<.5f);
        use(k,share);
    }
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
// A packet looking closely at a single cell uses the same patch of
// the stored world for every ray. Read those coefficients once. Keep
// each ray's weights and the order of the spline arithmetic unchanged.
// At tile borders the offsets can be negative (the neighbour apron).
inline bool onePatch(I at){
    return all(_mm512_cmpeq_epi32_mask(at,_mm512_broadcastd_epi32(_mm512_castsi512_si128(at))));
}
template<class T> inline T coefficient(const char* data,int slot){
    T a;std::memcpy(&a,data+std::ptrdiff_t(slot)*std::ptrdiff_t(sizeof(T)),sizeof(T));return a;
}
template<class T> inline F patch(const char* data,int at,int n,const F* wx,const F* wy){
    F h(0.f);
    for(int m=0;m<3;m++){
        const F a=float(coefficient<T>(data,at)),b=float(coefficient<T>(data,at+1)),c=float(coefficient<T>(data,at+2));
        h=h+wy[m]*(wx[0]*a+wx[1]*b+wx[2]*c);at+=n;
    }
    return h;
}
// Smooth mean of 3 x 3 cells, as stored: a quadratic B-spline. at: the first of them; t, v: from the middle cell; n: cells in a row.
inline F nine(const char* data,uint32_t type,I at,int n,F t,F v){
    const F wx[3]={.5f*sq(.5f-t),.75f-t*t,.5f*sq(.5f+t)},wy[3]={.5f*sq(.5f-v),.75f-v*v,.5f*sq(.5f+v)};F h(0.f);
    if(onePatch(at)){
        const int base=_mm_cvtsi128_si32(_mm512_castsi512_si128(at));
        if(type==U8)return patch<uint8_t>(data,base,n,wx,wy);
        if(type==I8)return patch<int8_t>(data,base,n,wx,wy);
        if(type==U16)return patch<uint16_t>(data,base,n,wx,wy);
        return patch<int16_t>(data,base,n,wx,wy);
    }
    for(int m=0;m<3;m++){
        F c[3];if(type<=I8){const I b=load(data,at,1);for(int d=0;d<3;d++)c[d]=pick(b,type,d);}
        else{const I b=load(data,at,2),e=load(data,addi(at,ivec(2)),2);c[0]=pick(b,type,0);c[1]=pick(b,type,1);c[2]=pick(e,type,0);}
        h=h+wy[m]*(wx[0]*c[0]+wx[1]*c[1]+wx[2]*c[2]);at=addi(at,ivec(n));
    }
    return h;
}
// A place in cells, from the eye's own, kept between the second cell of a square and the last but one (less: the last but two): beyond, its land goes on as it is there. Then the first of the cells round it. z: level of the square.
inline F held(const Eye::Local& a,int z,int k,F x,int less){return hi(a.low[k][z],lo(a.high[less][k][z],x));}
inline I corner(const Eye::Local& a,int z,int n,F i,F j){return addi(addi(muli(toI(j),n),toI(i)),ivec(a.first[z]));}
inline F spline(const Eye::Local& a,const Square& q,const Row& r,int l,F du,F dv){
    const int n=int(r.n>>l),z=l+shift(q,r);const char* data=q.data(r,l);
    const F x=held(a,z,0,du*a.inv[z]+a.part[0][z]+.5f,0),y=held(a,z,1,dv*a.inv[z]+a.part[1][z]+.5f,0),i=floorF(x),j=floorF(y);
    return nine(data,r.type,corner(a,z,n,i,j),n,x-i-.5f,y-j-.5f);
}
// The first of n x n cells round a place in a tile, kept inside its border for rays that are elsewhere. i, j: the cell itself.
inline I cells(F i,F j,int before){return addi(muli(toI(hi(-5.f,lo(float(SPAN+4),j))-float(before)),PITCH),toI(hi(-5.f,lo(float(SPAN+4),i))-float(before)));}
inline F spline(const Node& q,Layer layer,F x,F y){
    const F i=floorF(x+.5f),j=floorF(y+.5f);return nine(q.of[layer],world.form[layer].type,cells(i,j,1),PITCH,x-i,y-j)*world.form[layer].scale+world.form[layer].offset;
}
inline F Here::tiles(Layer layer,F& open)const{
    F sum(0.f);open=F(1.f);
    for(int k=0;k<leaves;k++){
        F x=leaf[k].x,y=leaf[k].y;const Node* q=holder(leaf[k].node,layer,x,y);if(!q)continue;
        const F w=leaf[k].weight*open;if(!any(w>0.f))continue;
        sum=sum+w*spline(*q,layer,x,y);open=open*(1.f-leaf[k].weight);
    }
    return sum/hi(1.f-open,1.e-6f);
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
    sum=sum/hi(1.f-rest,1.e-6f);return leaves?over(layer,sum,rest):sum;
}
inline F Here::over(Layer layer,F squares,F rest)const{
    F open;const F under=tiles(layer,open),w=mask(first,rest<1.f),v=mask(below,open<1.f),all=w+v;return sel(all>0.f,(squares*w+under*v)/hi(all,1.e-20f),squares);
}
inline V Here::way(Layer e,Layer n,V up)const{
    if(leaves)return ways(e,n,up);const auto& a=eye->local[0];return count?V(a.e)*(*this)(e)+V(a.f)*(*this)(n):V(0.f);
}
inline V Here::ways(Layer e,Layer n,V up)const{
    V out(0.f);F some(0.f);if(count){Here squares=*this;squares.leaves=0;out=squares.way(e,n,up);some=first;}
    F none;const V east=norm(cross(V(Vec{float(World::AXIS[0]),float(World::AXIS[1]),float(World::AXIS[2])}),up)),north=cross(up,east);
    return (out*some+(east*tiles(e,none)+north*tiles(n,none))*below)*(1.f/hi(some+below,1.e-20f));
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
    if(leaves)open=sel(first<.5f,F(1.f),open);
    for(int k=0;k<leaves;k++){
        const F here=mask(open,leaf[k].weight>.4999f);if(!any(here>0.f))continue;open=sel(here>0.f,F(0.f),open);
        F x=leaf[k].x,y=leaf[k].y;const Node* q=holder(leaf[k].node,lake,x,y);if(!q||!q->of[lake_level])continue;
        const Mask wet=(here>0.f)&(spline(*q,lake,x,y)>.5f);if(!any(wet))continue;
        out=sel(wet,pick(load(q->of[lake_level],cells(floorF(x+.5f),floorF(y+.5f),0),2),U16,0)*world.form[lake_level].scale,out);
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
    const auto vote=[&](I low,I high,float u0,float v0,F x,F y,F t,F v,F wide,F here)__attribute__((always_inline)){      // two rows of cells; x, y less u0, v0: the place in cells
        const F c[4]={pick(low,U8,0),pick(low,U8,1),pick(high,U8,0),pick(high,U8,1)};F all[4],best(-1.f),kind(0.f),beside(0.f),next(0.f);
        if(any(absF(c[0]-c[1])+absF(c[0]-c[2])+absF(c[0]-c[3])>.5f))wander(u0,v0,x,y,wide,t,v);
        const F w[4]={(1.f-t)*(1.f-v),t*(1.f-v),(1.f-t)*v,t*v};
        for(int m=0;m<4;m++){all[m]=F(0.f);for(int o=0;o<4;o++)all[m]=all[m]+mask(w[o],absF(c[o]-c[m])<.5f);const auto more=all[m]>best;kind=sel(more,c[m],kind);best=sel(more,all[m],best);}
        for(int m=0;m<4;m++){const auto more=(all[m]>beside)&(absF(c[m]-kind)>.5f);next=sel(more,c[m],next);beside=sel(more,all[m],beside);}
        const auto mine=here>0.f;out.kind=toI(sel(mine,kind,toF(out.kind)));out.share=sel(mine,best,out.share);out.next=toI(sel(mine,next,toF(out.next)));out.beside=sel(mine,beside,out.beside);open=sel(mine,F(0.f),open);
    };
    for(int k=0;k<count;k++){
        const Square& q=active.list[part[k].square];const Row* r=q.of[layer];if(!r)continue;
        const Eye::Local& a=eye->local[part[k].square];const int s=shift(q,*r);
        levels(footprint,q,*r,[&](int l,F share){
            const F here=mask(open,(part[k].weight>.5f)&(share>.4999f));if(!any(here>0.f))return;
            const int n=int(r->n>>l),z=l+s;const char* data=q.data(*r,l);
            const F x=part[k].du*a.inv[z]+a.part[0][z],y=part[k].dv*a.inv[z]+a.part[1][z],i=floorF(x),j=floorF(y);F t=x-i,v=y-j;
            const I at=addi(muli(toI(hi(0.f,lo(float(n-2),j+a.whole[1][z]))),n),toI(hi(0.f,lo(float(n-2),i+a.whole[0][z])))),low=load(data,at,1),high=load(data,addi(at,ivec(n)),1);
            vote(low,high,a.whole[0][z],a.whole[1][z],x,y,t,v,footprint*a.inv[z],here);
        });
    }
    if(leaves)open=sel(first<.5f,F(1.f),open);
    for(int k=0;k<leaves;k++){
        const F here=mask(open,leaf[k].weight>.4999f);if(!any(here>0.f))continue;F x=leaf[k].x,y=leaf[k].y;const Node* q=holder(leaf[k].node,layer,x,y);if(!q)continue;
        const F i=floorF(x),j=floorF(y);const I at=cells(i,j,0);const float u=float(q->x*SPAN),v=float(q->y*SPAN);
        vote(load(q->of[layer],at,1),load(q->of[layer],addi(at,ivec(PITCH)),1),u,v,x,y,x-i,y-j,footprint/q->cell,here);
    }
    return out;
}
// The ground from 4 x 4 coefficients of a cubic B-spline, less `low`, and its change from cell to cell. at: the first of them; t, v: from the second one; n: in a row.
template<bool grad> inline F sixteen(const char* data,I at,int n,F t,F v,float low,F& hu,F& hv){
    const F t1=1.f-t,v1=1.f-v;F wx[4]={t1*t1*t1*(1.f/6),(4.f-6.f*t*t+3.f*t*t*t)*(1.f/6),0.f,t*t*t*(1.f/6)};wx[2]=1.f-wx[0]-wx[1]-wx[3];
    F wy[4]={v1*v1*v1*(1.f/6),(4.f-6.f*v*v+3.f*v*v*v)*(1.f/6),0.f,v*v*v*(1.f/6)};wy[2]=1.f-wy[0]-wy[1]-wy[3];
    const F dx[4]={-.5f*t1*t1,1.5f*t*t-2.f*t,.5f+t-1.5f*t*t,.5f*t*t},dy[4]={-.5f*v1*v1,1.5f*v*v-2.f*v,.5f+v-1.5f*v*v,.5f*v*v};F h(0.f);hu=F(0.f);hv=F(0.f);
    auto blend=[&](auto read){
        for(int m=0;m<4;m++){
            F line(0.f),side(0.f);
            for(int d=0;d<4;d++){
                const F c=read(m*n+d)-low;
                line=line+wx[d]*c;if constexpr(grad)side=side+dx[d]*c;
            }
            h=h+wy[m]*line;if constexpr(grad){hu=hu+wy[m]*side;hv=hv+dy[m]*line;}
        }
    };
    if(onePatch(at)){
        const int base=_mm_cvtsi128_si32(_mm512_castsi512_si128(at));
        blend([&](int i){return F(coefficient<float>(data,base+i));});
    }else blend([&](int i){return F(_mm512_i32gather_ps(addi(at,ivec(i)),data,4));});
    return h;
}
// The squares lie on the tiles, and each finer tile on the wider ones. none: no square knows this place.
template<bool grad> inline F Here::raised(F squares,bool none,V& slope)const{
    const float low=float(eye->own);
    F under(0.f);V lean(0.f);Mask some=0;
    for(int k=leaves-1;k>=0;k--){
        const Leaf& a=leaf[k];const Node& q=*a.node;const Mask in=a.weight>0.f;if(!in||!q.of[ground])continue;
        const F i=floorF(a.x),j=floorF(a.y);F hu,hv;const F h=sixteen<grad>(q.of[ground],cells(i,j,1),PITCH,a.x-i,a.y-j,low,hu,hv),w=sel(some,a.weight,mask(F(1.f),in)),more=h-under;under=under+w*more;
        if constexpr(grad){
            const Face& f=eye->face[q.face];const float n=float(SPAN)*float(1<<q.level);const V du=f.slope(0,p)*n,dv=f.slope(1,p)*n;lean=mix(lean,du*hu+dv*hv,w);
            if(q.alone){const F c=landsheet::counts(q,a.x,a.y),full=mask(a.weight/hi(c,1.e-6f),some);lean=lean+(du*(landsheet::counts(q,a.x+.5f,a.y)-landsheet::counts(q,a.x-.5f,a.y))+dv*(landsheet::counts(q,a.x,a.y+.5f)-landsheet::counts(q,a.x,a.y-.5f)))*(more*full);}      // the seam leans too
        }
        some|=in;
    }
    const F w=sel(some&(below>0.f),first/hi(first+below,1.e-20f),F(1.f));
    if constexpr(grad)slope=none?lean:mix(lean,slope,w);return none?under:under+w*(squares-under);
}
template<bool grad> inline F Here::height(V& slope)const{
    F sum(0.f);V tilt(0.f);const float low=float(eye->own);bool first=true;int from=0;
    while(from<count-1&&!(active.list[part[from].square].of[ground]&&!any(part[from].weight<1.f)))from++;      // what a finer square hides altogether need not be read
    if(count)for(int k=from;k>=0;k--){      // the finer square lies on the wider one
        const Square& q=active.list[part[k].square];const Row* r=q.of[ground];if(!r)continue;
        const Eye::Local& a=eye->local[part[k].square];const int s=shift(q,*r);F value(0.f),gu(0.f),gv(0.f);
        levels(footprint,q,*r,[&](int l,F w){
            const int n=int(r->n>>l),z=l+s;const char* data=q.data(*r,l);
            const F x=held(a,z,0,part[k].du*a.inv[z]+a.part[0][z],1),y=held(a,z,1,part[k].dv*a.inv[z]+a.part[1][z],1),i=floorF(x),j=floorF(y),t=x-i,v=y-j;
            const I at=corner(a,z,n,i,j);
            F hu,hv;const F h=sixteen<grad>(data,at,n,t,v,low,hu,hv);
            value=value+w*h;if constexpr(grad){gu=gu+w*hu*a.inv[z];gv=gv+w*hv*a.inv[z];}
        });
        const V mine=V(a.e)*gu+V(a.f)*gv;if(first){sum=value;tilt=mine;first=false;continue;}
        const F w=part[k].weight,more=value-sum;sum=sum+w*more;
        if constexpr(grad){      // and the seam between the two leans too
            const F u=part[k].du+a.u,v=part[k].dv+a.v,x=absF(u),y=absF(v),t=sat((float(q.half)-hi(x,y))*float(16/q.half)),lean=more*t*(1.f-t)*float(-96/q.half);const auto along=x>y;
            tilt=mix(tilt,mine,w)+V(a.e)*mask(sel(u>0.f,lean,0.f-lean),along)+V(a.f)*mask(sel(v>0.f,lean,0.f-lean),Mask(~along));
        }
    }
    if(leaves)sum=raised<grad>(sum,first,tilt);
    if constexpr(grad)slope=tilt;return sum;
}
}
