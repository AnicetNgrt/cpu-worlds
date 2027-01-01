#pragma once
#include "inventory.hpp"
#include "footprint.hpp"
#include <memory>
#include <type_traits>
#if defined(__AVX512F__)
#include <immintrin.h>
#endif

namespace peri::cover {
// Four habitat channels, exposed ground and projected crown power. Each
// layer stores its own premultiplied spectrum. The fourth crown channel
// is its vertical coverage. No mixed pigment has to be unmixed during
// the transition to individual trees. All averages are in linear light.
using Block = float __attribute__((vector_size(16)));
constexpr float undergrowth=.378f;
// Horizontal running grasses can share the partially shaded forest
// floor. The district spectrum still encodes the original herbs.
constexpr float runnerCover=.78f;
inline Block parts(uint32_t q){
    return Block{float(q&255),float(q>>8&255),float(q>>16&255),float(q>>24)};
}
struct Spectrum {
    Block area,power,crown;
    // Area and power share interpolation coordinates. Load their eight
    // lanes as one vector without increasing the 16-byte alignment.
    using Pair=float __attribute__((vector_size(32)));
    Pair pair()const{
        Pair p;__builtin_memcpy(&p,this,sizeof(p));return p;
    }
    static Spectrum from(Pair p,Block c){
        Spectrum v;__builtin_memcpy(&v,&p,sizeof(p));v.crown=c;return v;
    }
    Spectrum blend(const Spectrum& b,float t)const{
        Pair x=pair();
        return from(x+(b.pair()-x)*t,crown+(b.crown-crown)*t);
    }
    Spectrum operator+(Spectrum b)const{return {area+b.area,power+b.power,crown+b.crown};}
    Spectrum operator*(float t)const{return {area*t,power*t,crown*t};}
};
static_assert(sizeof(Spectrum)==sizeof(Spectrum::Pair)+sizeof(Block));
inline Block floorPower(Block soil,Block herbs){return soil+(herbs-soil)*undergrowth;}
inline Spectrum shade(Block area,const Parent& origin){
    const auto unlit=[](Pigment p){
        const auto* c=p.rgb;
        Block k={float(c[0]),float(c[1]),float(c[2]),0};
        return k*k;
    };
    float soil=255.f-((area[0]+area[1])+(area[2]+area[3]));
    Block earth=unlit(origin.color[bare]),herbs=unlit(origin.color[grass]);
    float leaves=active.projected()?float(origin.reserve):0.f;
    Block base=earth*soil+unlit(origin.color[stone])*area[stone-1]+herbs*area[grass-1]
              +floorPower(earth,herbs)*area[tree-1]+unlit(origin.color[frost])*area[frost-1];
    constexpr float scale=1.f/(255.f*255.f*255.f);
    Block crown=unlit(origin.color[tree])*(scale*leaves);
    crown[3]=leaves*(1.f/255.f);
    return {area,base*(scale*(1.f-crown[3])),crown};
}
// Conservative continuous prolongation. Each cell has nine bilinear
// knots, shared on its four edges. Refine the cell by ordinary midpoint
// interpolation, then exchange area and linear-light power between pairs
// of strictly interior knots. All eight of these knots have identical
// integral weight. The edge trace and exact cell mean cannot change.
inline Block min4(Block a,Block b){return a<b?a:b;}
inline Block max4(Block a,Block b){return a>b?a:b;}
inline float total(Block a){return (a[0]+a[1])+(a[2]+a[3]);}
inline Block broadcast(float x){return Block{x,x,x,x};}
inline Spectrum middle(const Spectrum& a,const Spectrum& b){
    return Spectrum::from((a.pair()+b.pair())*.5f,(a.crown+b.crown)*.5f);
}
// Collision and explicit rooting need only area. The two specializations
// run the identical subdivision and exchange, but a stem test never
// touches the spectral payload of four million orbital cells.
struct Population {
    Block area;
    Population operator+(Population b)const{return {area+b.area};}
    Population operator*(float t)const{return {area*t};}
    Population blend(Population b,float t)const{return {area+(b.area-area)*t};}
};
inline Population middle(Population a,Population b){return {(a.area+b.area)*.5f};}
inline Spectrum raw(int x,int y){
    const auto& p=active.at(neighbor(x,y,size));
    return shade(parts(p.seed),p);
}
// The mean over a root cell has separable weights [1,6,1]/8.
// Half-rate box integration combines adjacent cells as [1,7,7,1]/16.
struct Orbit {
    // At low resolution most cells contain ocean, ice or bare land.
    // Compact the nonempty canopy layer separately, retaining float
    // precision. A 2048-square level has at most 2^22 indices, exactly
    // representable in the otherwise unused fourth component.
    // Keep the frequently accessed area and ground channels together
    // in one aligned load. The fourth ground component is an exact
    // integer index, stripped before any spectral interpolation.
    struct Cell {Spectrum::Pair packed;};
    struct Level {
        std::unique_ptr<Cell[]> image;
        std::unique_ptr<Block[]> leaves;
        unsigned count=0;
        void alloc(int n){
            image.reset(new Cell[n*n]);
            // Deliberately leave pages untouched until a stand uses them.
            leaves.reset(new Block[n*n+1]);
            leaves[0]=Block{};
        }
        void put(int i,Spectrum s){
            unsigned index=0;
            if(s.crown[3]>0.f){index=++count;leaves[index]=s.crown;}
            s.power[3]=float(index);
            image[i].packed=s.pair();
        }
        Spectrum get(int i)const{
            auto s=image[i].packed;
            unsigned index=unsigned(s[7]);
            s[7]=0.f;
            return Spectrum::from(s,leaves[index]);
        }
    };
    Level mip[bits];
    Orbit(){
#ifdef PERI_ROOTS_ONLY
        return;
#endif
        if(!active.roots)return;
        constexpr int N=size/2;
        mip[0].alloc(N);
        auto lines=std::make_unique<Spectrum[]>(4*N);
        const auto reduce=[](Spectrum a,Spectrum b,Spectrum c,Spectrum d){
            auto s=a+d,t=b+c;
            return Spectrum{(s.area+7.f*t.area)*.0625f,(s.power+7.f*t.power)*.0625f,
                            (s.crown+7.f*t.crown)*.0625f};
        };
        for(int y=-1;y<=size;y++){
            auto row=[&](int k){return lines.get()+N*((k+4)&3);};
            Spectrum a=raw(-1,y),b=raw(0,y);
            for(int i=0;i<N;i++){
                auto c=raw(2*i+1,y),d=raw(2*i+2,y);
                row(y)[i]=reduce(a,b,c,d);
                a=c;b=d;
            }
            if(y>=2&&!(y&1))for(int i=0;i<N;i++)
                mip[0].put(N*(y/2-1)+i,reduce(row(y-3)[i],row(y-2)[i],row(y-1)[i],row(y)[i]));
        }
        for(int k=1;k<bits;k++){
            const int n=size>>(k+1);
            mip[k].alloc(n);
            auto& prev=mip[k-1];
            footprint::reduce(2*n,2*n,
                [&](int x,int y){return prev.get(x+y*2*n);},
                [&](int x,int y,Spectrum cell){mip[k].put(x+y*n,cell);});
        }
    }
};
// Construct after the survey has published all the current leaf records.
// Never destroy or patch a hierarchy that a worker can already be reading.
inline const Orbit& orbit(){
    static const Orbit value;
    return value;
}
struct Palette {
    Block pigment[4];
    explicit Palette(const Parent& p,int octave=-1){
        auto power=[](Pigment c){
            const auto* q=c.rgb;
            Block v={float(q[0]),float(q[1]),float(q[2]),0.f};
            return v*v*(1.f/(255.f*255.f*255.f));
        };
        const Block blank=power(p.color[0]);
        for(unsigned j=0;j<4;j++)pigment[j]=power(p.color[j+1])-blank;
        pigment[tree-1]=floorPower(blank,power(p.color[grass]))-blank;
        // The root map assigns sites, not clean mineral faces. Fragments
        // travel downslope into rooted patches and fines lodge between
        // stones. Estimate the interface area by the probability of
        // sampling unlike neighbours from the same parent population.
        if(octave>=4){
            const Block q=parts(p.seed);
            float stoneArea=q[stone-1],sward=q[grass-1],sum=stoneArea+sward;
            if(stoneArea>0.f&&sward>0.f){
                float split=stoneArea/sum;
                float boundary=4.f*split*(1.f-split);
                // Quarter-cell knot separation in geodetic metres.
                // Coarse sites retain their source colours. Fine
                // interstices approach a common post-transport mixture.
                float width=float(spacing*.25)/float(1u<<octave);
                float travel=30.0f*(.109f+.369f*boundary);
                float exchange=0.84000f*boundary*(travel*travel)/(travel*travel+width*width);
                // Only exchange differences. A common clast and herb
                // spectrum or their original area-weighted mean is fixed.
                Block transfer=(pigment[stone-1]-pigment[grass-1])*exchange;
                pigment[stone-1]-=transfer*(1.f-split);
                pigment[grass-1]+=transfer*split;
            }
        }
    }
    Block difference(Block delta)const{
        return pigment[0]*delta[0]+pigment[1]*delta[1]+pigment[2]*delta[2]+pigment[3]*delta[3];
    }
};
inline Block response(uint32_t h){
    // Wet and sheltered sites retain woody canopy. Exposed sites favor
    // exposed stone. Color, orientation and scale are geographic only.
    Block q=parts(h)-broadcast(127.5f);
    float moisture=q[0],sun=q[1],mineral=q[2],drainage=q[3];
    Block slope={mineral+sun-moisture,moisture+sun-mineral,
                 moisture-sun-mineral,moisture-sun+mineral*.717f};
    slope-=broadcast(.68f*drainage+.43f*sun-.29f*moisture);
    return min4(broadcast(.5f),max4(broadcast(-.5f),slope*(1.f/213.f)));
}
// Exchange in the tangent space of the population simplex. A component
// can move no further than the lesser of the two populations. Implicit
// bare ground receives the negative of the other components' changes.
inline Block exchange(Block p,Block q,Block slope){
    Block available=min4(p,q);
    float bareSpace=std::max(0.f,255.f-std::max(total(p),total(q)));
    float center=total(available*slope)/std::max(.00001f,total(available)+bareSpace);
    Block difference=slope-broadcast(center);
    float norm=std::max(.327f,std::abs(center));
    for(int k=0;k<4;k++)if(available[k]>0)norm=std::max(norm,std::abs(difference[k]));
    return available*difference*(.985f/norm);
}
inline void trade(Population& p,Population& q,const Palette&,Block slope){
    Block delta=exchange(p.area,q.area,slope);
    p.area+=delta;q.area-=delta;
}
inline void trade(Spectrum& p,Spectrum& q,const Palette& paint,Block slope){
    Block delta=exchange(p.area,q.area,slope);
    if(p.crown[3]==0.f&&q.crown[3]==0.f){
        const auto whole=broadcast(1.f);
        auto flux=min4(min4(whole-p.power,q.power),max4(max4(-p.power,q.power-whole),paint.difference(delta)));
        p.area+=delta;q.area-=delta;
        p.power+=flux;q.power-=flux;
        return;
    }
    // Transport the donor's own species mixture. Stepping across a root
    // palette boundary cannot turn the outgoing trees into new species.
    // Move the corresponding gap area in the opposite direction.
    const Spectrum& donor=delta[tree-1]<0.f?p:q;
    const Spectrum& receiver=delta[tree-1]<0.f?q:p;
    float moved=std::abs(delta[tree-1])/std::max(.000001f,donor.area[tree-1]);
    // The part of an arriving crown still common to both supports
    // overlaps existing recipients in proportion to their coverage.
    // Exchange the same visible area at both knots. A full transfer
    // still carries the entire crown, up to the available gap.
    float visible=moved*(1.f-receiver.crown[3]*(1.f-moved));
    float portion=std::min(visible,
                      (1.f-receiver.crown[3])/std::max(.000001f,donor.crown[3]));
    Block wood=donor.crown*std::copysign(portion,delta[tree-1]);
    // Preserve the conditional floor pigment as overhanging crowns move.
    // The arriving gap exposes the same floor as the departing gap.
    float open=1.f-receiver.crown[3];
    Block flux=paint.difference(delta)*(1.f-.5f*(p.crown[3]+q.crown[3]))
              -receiver.power*(wood[3]/std::max(.000001f,open));
    p.crown+=wood;q.crown-=wood;
    Block pOpen=broadcast(1.f-p.crown[3]),qOpen=broadcast(1.f-q.crown[3]);
    flux=min4(min4(pOpen-p.power,q.power),max4(max4(-p.power,q.power-qOpen),flux));
    p.area+=delta;q.area-=delta;
    p.power+=flux;q.power-=flux;
}
#include "cover-flux.hpp"
template<class Value>
struct alignas(64) PatchGrid {
    Value node[25];
    Index address;
    bool valid=false,refined=false;
    void init(Index p){
        Value v[9];
        for(int y=0;y<3;y++)for(int x=0;x<3;x++){
            if constexpr(std::is_same_v<Value,Population>)
                v[3*y+x]={parts(active.at(neighbor(p.x+x-1,p.y+y-1,size)).seed)};
            else v[3*y+x]=raw(p.x+x-1,p.y+y-1);
        }
        node[0]=footprint::mean(v[0],v[1],v[3],v[4]);
        node[4]=footprint::mean(v[1],v[2],v[4],v[5]);
        node[20]=footprint::mean(v[3],v[4],v[6],v[7]);
        node[24]=footprint::mean(v[4],v[5],v[7],v[8]);
        node[2]=middle(v[1],v[4]);
        node[22]=middle(v[7],v[4]);
        node[10]=middle(v[3],v[4]);
        node[14]=middle(v[5],v[4]);
        node[12]=v[4];
    }
    void inherit(const PatchGrid& prev,Index p){
        auto* from=prev.node+(p.x&1)*2+(p.y&1)*10;
        for(int j=0;j<3;j++)for(int i=0;i<3;i++)node[10*j+2*i]=from[5*j+i];
    }
    void refine(Index p,int octave,uint32_t h){
        const Palette paint(active.at({p.x>>octave,p.y>>octave}),octave);
        for(int j=0;j<5;j+=2){
            auto* a=node+j*5;
            a[1]=middle(a[0],a[2]);a[3]=middle(a[2],a[4]);
        }
        for(int i=0;i<5;i++){
            node[5+i]=middle(node[i],node[10+i]);
            node[15+i]=middle(node[10+i],node[20+i]);
        }
        // Knots 34 m apart and closer: no more drawn trade of rock against grass, it has no cause in the land
        if constexpr(std::is_same_v<Value,Spectrum>)if(octave>=6){address=p;valid=refined=true;return;}
        const Block x=response(h),y=response(fieldSeed(p.x,p.y,h^0x3713bb79u));
        const Block a=response(fieldSeed(p.x,p.y,h^0x44aa79ebu)),b=response(fieldSeed(p.x,p.y,h^0x7d266961u));
        // Align local transfers along the two physical forcing gradients.
#if defined(__AVX512F__)
        if constexpr(std::is_same_v<Value,Spectrum>){
            flux4::balance(node,paint,y,x,(x+y)*.365f+a*.27f,(y-x)*.365f+b*.27f);
        }else
#endif
        {
            trade(node[7],node[17],paint,y);
            trade(node[11],node[13],paint,x);
            trade(node[6],node[18],paint,(x+y)*.365f+a*.27f);
            trade(node[8],node[16],paint,(y-x)*.365f+b*.27f);
        }
        address=p;valid=refined=true;
    }
    template<int stride> Value average(int offset=0)const{
        auto* a=node+offset;
        auto u=middle(middle(a[0],a[2*stride]),a[stride]);
        auto v=middle(middle(a[5*stride],a[7*stride]),a[6*stride]);
        auto w=middle(middle(a[10*stride],a[12*stride]),a[11*stride]);
        return middle(middle(u,w),v);
    }
    template<int stride> Value point(float x,float y)const{
        int i=std::min(4/stride-1,int(x)),j=std::min(4/stride-1,int(y));
        auto* a=node+stride*(5*j+i);
        return a[0].blend(a[stride],x-i).blend(a[5*stride].blend(a[6*stride],x-i),y-j);
    }
};
using Smooth=PatchGrid<Spectrum>;
template<class Value> struct Hierarchy {
    static constexpr int count=128,levels=deepest*3;
    PatchGrid<Value> level[levels][count];
    uint64_t builds[deepest]{};
    template<bool refine=true> const PatchGrid<Value>& at(Index p,int layer){
        const uint32_t h=fieldSeed(p.x,p.y,0x4378573du*uint32_t(layer+1));
        auto& entry=level[layer][h&(count-1)];
        if(entry.valid&&entry.address==p){
            if(!refine||entry.refined)return entry;
        }else if(!layer)entry.init(p);
        else entry.inherit(at({p.x>>1,p.y>>1},layer-1),p);
        // A cone straddling the orbital boundary uses just the nine
        // parent knots. Materialize its 16 finer ones on first demand.
        if constexpr(!refine){
            entry.address=p;entry.valid=true;entry.refined=false;
            return entry;
        }
        entry.refine(p,layer,h);
        ++builds[layer/3];
        return entry;
    }
    Value fetch(Index p,int octave){
        if(octave<0){
            auto q=orbit().mip[-octave-1].get(p.x+p.y*(size>>-octave));
            if constexpr(std::is_same_v<Value,Population>)return {q.area};
            else return q;
        }
        if(!octave)return at(p,0).template average<2>();
        return at({p.x>>1,p.y>>1},octave-1).template average<1>(2*(p.x&1)+10*(p.y&1));
    }
    Value filter(Coord q,int octave){
        if(octave>=0){
            int k=std::max(0,octave-1),n=size<<k;
            double x=q.u*n,y=q.v*n;
            int i=std::min(n-1,int(x)),j=std::min(n-1,int(y));
            if(!octave)return at<false>({i,j},0).template point<2>(float(2*(x-i)),float(2*(y-j)));
            auto& cell=at({i,j},k);
            return cell.template point<1>(float(4*(x-i)),float(4*(y-j)));
        }
        int n=size>>-octave;
        double x=q.u*n-.5,y=q.v*n-.5;
        int i=int(std::floor(x)),j=int(std::floor(y));
        float a=float(x-i),b=float(y-j);
        // A four-cell footprint folds only at a chart boundary. Use
        // adjacent aligned pairs for the entire interior of each level.
        if(unsigned(i)<unsigned(n-1)&&unsigned(j)<unsigned(n-1)){
            auto& base=orbit().mip[-octave-1];
            int p=i+n*j;
            auto low=base.get(p).blend(base.get(p+1),a);
            auto high=base.get(p+n).blend(base.get(p+n+1),a);
            auto value=low.blend(high,b);
            if constexpr(std::is_same_v<Value,Population>)return {value.area};
            else return value;
        }
        auto read=[&](int u,int v){return fetch(neighbor(u,v,n),octave);};
        auto low=read(i,j).blend(read(i+1,j),a);
        auto high=read(i,j+1).blend(read(i+1,j+1),a);
        return low.blend(high,b);
    }
    Value query(Coord q,float width){
        constexpr int last=deepest*3;
        int exp;
        float frac=std::frexp(std::max(.00001f,width)*float(2./spacing),&exp);
        if(exp<=-last)return filter(q,last);
        if(exp>bits)return filter(q,-bits);
        const float u=2.f-2.f*frac;
        if(u>=1.f)return filter(q,1-exp);
        if(exp<=0){
            // Fine nodes at even indices are inherited verbatim from
            // the enclosing grid. Preserve rounding in the original
            // parent chart, including exact right and bottom edges.
            const int layer=-exp,n=size<<layer;
            const double x=q.u*n,y=q.v*n;
            const int i=std::min(n-1,int(x)),j=std::min(n-1,int(y));
            const auto& cell=at({i,j},layer);
            auto upper=cell.template point<1>(float(4*(x-i)),float(4*(y-j)));
            if(!layer){
                return cell.template point<2>(float(2*(x-i)),float(2*(y-j))).blend(upper,u);
            }
            float a=float(4*(x*.5-(i>>1))),b=float(4*(y*.5-(j>>1)));
            int ia=std::min(3,int(a)),ib=std::min(3,int(b));
            int h=ia-2*(i&1),k=ib-2*(j&1);
            if(h==2||k==2)return filter(q,layer).blend(upper,u);
            const auto* p=cell.node+2*h+10*k;
            auto lower=p[0].blend(p[2],a-ia).blend(p[10].blend(p[12],a-ia),b-ib);
            return lower.blend(upper,u);
        }
        return filter(q,-exp).blend(filter(q,1-exp),u);
    }
};
using Pages=Hierarchy<Spectrum>;
using Populations=Hierarchy<Population>;
inline Populations& populations(){
    static thread_local std::unique_ptr<Populations> local;
    if(!local)local=std::make_unique<Populations>();
    return *local;
}
inline Pages& pages(){
    static thread_local std::unique_ptr<Pages> local;
    if(!local)local=std::make_unique<Pages>();
    return *local;
}
inline Spectrum sample(Direction world,float width){
    return pages().query(map(world),width);
}
} // namespace peri::cover
