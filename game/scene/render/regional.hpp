#pragma once
// Included in peri::geo after watershed.hpp. The broad relief belongs to
// the same gauge graph as local water, even after the 128 m tile solver
// and its 39-cell halo can no longer resolve a tributary.
namespace hydro::regional {
// Visiting a distant window must not create a local drainage simulation.
// The graph is immutable for the process. A fine mask marks occupied
// windows and a second level bounds detector support across a packet.
// Both sides of a face edge retain the exact lookup.
// One word holds both the four-by-four occupied-window mask and the
// largest physical aperture resolving on this neighbourhood. A zero
// word is unvisited. Materialise only the part of the survey queried
// in this process. Two readers may derive the same immutable answer.
struct Directory {
    static constexpr int half=(cells+side-1)/side;
    static constexpr int radius=(half+3)/4,n=radius*2,cell=width*4;
    // Plain zeroed words: an array of atomics is built element by element inside the compiler (over 1.8 GB).
    static inline uint32_t entries[6*n*n];
    static constexpr int at(int f,int x,int y){return (f*n+y+radius)*n+x+radius;}
    static constexpr uint32_t bit(int x,int y){return 1u<<((x&3)+4*(y&3));}
    static int region(int i){return std::clamp((i+cells)>>8,0,trunks::pitch-1);}
    static __attribute__((noinline)) uint32_t build(int face,int u,int v){
        const auto* a=trunks::atlas.data;
        int x0=(u-1)*4*side,x1=(u+2)*4*side;
        int y0=(v-1)*4*side,y1=(v+2)*4*side;
        uint32_t support=0;
        uint64_t adjacent=0,origins=0;
        double reach=0.;
        int shift=0;
        for(int by=region(y0);by<=region(y1-1);++by)
        for(int bx=region(x0);bx<=region(x1-1);++bx){
            int p=(face*trunks::pitch+by)*trunks::pitch+bx;
            if(a[p]==a[p+1])continue;
            int ox=bx*256-cells,oy=by*256-cells;
            for(unsigned k=a[p];k<a[p+1];k+=trunks::words){
                int x=ox+int(a[k]&255),y=oy+int((a[k]>>8)&255);
                if(x<x0||x>=x1||y<y0||y>=y1)continue;
                double r=(a[k+5]&65535)/32.;
                double d=std::abs(a[k+1]/1024.-(a[k+3]&65535)/3.);
                double bank=std::min(2600.-r,84.+.84*r+2.35*d);
                support=std::max(support,uint32_t(std::ceil(3.1*(r*2.272+.42*bank))+2.));
                reach=std::max(reach,2.272*r+bank);
                shift=std::max({shift,std::abs(int(int16_t(a[k+4]))),std::abs(int(int16_t(a[k+4]>>16)))});
                int i=(x>>5)-u*4,j=(y>>5)-v*4;
                if(unsigned(i+2)<8&&unsigned(j+2)<8){
                    uint64_t seed=uint64_t(1)<<((i+2)+8*(j+2));
                    origins|=seed;
                    adjacent|=seed>>((x&16?0:1)+(y&16?0:8));
                }
            }
        }
        // An interior survey never admits a second-neighbour
        // origin if even its nearest endpoint plus Survey's entire
        // reach, bend and 205 m bin margin remain out of range.
        // On this face each inverse-projection partial has norm
        // <= R/scaleFace / (1 - ((limit+2048)/scaleFace)^2).
        static_assert(side==32&&R/scaleFace<1.5&&(limit+2048)/scaleFace<.71);
        const double offset=shift/double(trunks::atlas.units);
        const double chord=6.25*(span+2.*offset);
        const double radius=1.425*(.125*chord+reach)+12.;
        const double halo=.5*span+offset+radius+206.;
        // The middle four rows and columns have two guard cells.
        // Taking a dilation never transports a row-end bit to them.
        auto extend=[](uint64_t set){
            set|=(set<<1)|(set>>1);
            return set|(set<<8)|(set>>8);
        };
        uint64_t full=extend(origins);
        uint64_t cover=full;
        if(halo<width*.5){
            adjacent|=adjacent<<1;
            cover=adjacent|(adjacent<<8);
        }else if(halo>=width)cover=extend(full);
        uint32_t mask=0;
        for(int j=0;j<4;++j)
            mask|=uint32_t((cover>>(18+8*j))&15u)<<(4*j);
        // A 16-bit half width in 1/32 m units is below 2048 m.
        // bank <= 2600-r, so the aperture plus sentinel fits 14 bits.
        // The remaining two bits bound the survey's source halo.
        static_assert(3.1*(2.272*2048.+.42*(2600.-2048.))+3.<16384.);
        uint32_t tag=halo<20*span?0:halo<28*span?1:halo<40*span?2:3;
        uint32_t word=((1u+support)<<16)|mask|(tag<<30);
        __atomic_store_n(&entries[at(face,u,v)],word,__ATOMIC_RELAXED);
        return word;
    }
    static uint32_t read(int f,int u,int v,int* margin=nullptr){
        uint32_t word=__atomic_load_n(&entries[at(f,u,v)],__ATOMIC_RELAXED);
        if(!word)word=build(f,u,v);
        if(margin){
            constexpr int cells[4]={20,28,40,64};
            *margin=cells[word>>30];
        }
        return word&0x3fffffffu;
    }
    static bool active(int f,int x,int y,float aperture=0.f,int* margin=nullptr){
        if(x<3-half||x>=half-3||y<3-half||y>=half-3)return true;
        const uint32_t support=read(f,x>>2,y>>2,margin);
        if(!(support&bit(x,y)))return false;
        // The 128-cell guard of an interior directory entry contains
        // both ends of all sections in this window's 64-cell halo.
        // Width and shoulder are positive weighted means, bounded by
        // the same gauge envelope as possible(). Include extra margin
        // for the longest scalar summation through the aperture.
        return !(aperture>=float((support>>16)-1u)*1.012f+1.f);
    }
};

// A long orbital sight line can terminate entirely on another
// face. Confirm that lookup() will leave the original projection in
// every lane before considering the other face's survey directory.
// A mixed or edge packet keeps the full original lookup.
__attribute__((noinline)) inline bool remote(const Chart& c,V p,const float (&a)[3]){
    if(!c.active)return true;
    const int ax=std::abs(a[0])>std::abs(a[1])?
        (std::abs(a[0])>std::abs(a[2])?0:2):
        (std::abs(a[1])>std::abs(a[2])?1:2);
    float w=a[ax],u=a[(ax+1)%3],v=a[(ax+2)%3];
    if(!(std::max(std::abs(u),std::abs(v))+16500.f<std::abs(w))||
       !std::isfinite(u+v+w))return true;
    int face=ax*2+(w<0.f);
    float d=u*u+v*v+w*w;
    if(face==c.face||!(d>9.9e6f*9.9e6f&&d<10.1e6f*10.1e6f))return true;
    F x=p.x,y=p.y,z=p.z;
    c.align(x,y,z);
    if(any((c.ax.second+z)*((c.face&1)?-1.f:1.f)>1.f)){
        x=c.x+c.ax.move(x,z);
        y=c.y+c.ay.move(y,z);
        if(any(hi(absF(x+float(c.i*width)),absF(y+float(c.j*width)))<float(limit-8)))return true;
    }
    // A verified 4 km sphere spans less than 8 km in either face
    // coordinate, so this 16 km entry covers its neighbours and the
    // full 8192 m survey halo. Keep any chart with an active source.
    float t=float(scaleFace)/Directory::cell;
    int i=int(std::floor(t*u/std::sqrt(u*u+w*w)));
    int j=int(std::floor(t*v/std::sqrt(v*v+w*w)));
    if(i<=2-Directory::radius||j<=2-Directory::radius||
       i>=Directory::radius-3||j>=Directory::radius-3)return true;
    return (Directory::read(face,i,j)>>16)>1u;
}
// Maximum additional reach beyond a chart window is 64*128 m.
// For packets spanning < 4 km, any coordinate of this face projection
// changes by less than 8 km. The projected derivative is bounded by
// sqrt(3) on the face. Keep the extra allowance for float placement.
inline bool possible(const Chart& c,V p,F footprint){
    float x0=value(p.x),y0=value(p.y),z0=value(p.z);
    F span=sq(p.x-x0)+sq(p.y-y0)+sq(p.z-z0);
    if(any(span>16000000.f))return true;
    float a[3]={(c.base.x+x0)+c.rest.x,(c.base.y+y0)+c.rest.y,(c.base.z+z0)+c.rest.z};
    int ax=c.face/2;
    float w=a[ax],u=a[(ax+1)%3],v=a[(ax+2)%3];
    if(!(std::max(std::abs(u),std::abs(v))+16500.f<std::abs(w))||
        !std::isfinite(u+v+w)||((w<0)!=(c.face%2!=0)))return remote(c,p,a);
    float t=float(scaleFace)/Directory::cell;
    int i=int(std::floor(t*u/std::sqrt(u*u+w*w)));
    int j=int(std::floor(t*v/std::sqrt(v*v+w*w)));
    auto support=(Directory::read(c.face,i,j)>>16)-1u;
    return support&&any(footprint<float(support));
}
// A projected section occupies the intersection of two closed cell
// intervals. Keep each interval as the two ends of an XOR scan, one
// bit per section in the original survey order. An ordinary window
// needs no per-bin allocation or repeated copy of the same section.
struct Members {
    using Fine=Mesh<128,176>;
    using Wide=Mesh<512,1216>;
    static constexpr int groups=2,capacity=groups*64;
    static constexpr int split=Fine::cols+1,rows=split+Wide::cols+1;
    struct Large {Fine fine;Wide wide;};
    std::unique_ptr<Large> large;
    uint64_t x[rows][groups],y[rows][groups];
    uint16_t selected[capacity];
    int last=-1,used=0;
    template<class M,int pad,int begin,class Reach>
    void add(const Reach& a,int j){
        uint64_t bit=uint64_t(1)<<(j&63);
        unsigned word=unsigned(j)>>6;
        x[begin+M::cell(a.x0-pad)][word]^=bit;
        x[begin+M::cell(a.x1+pad)+1][word]^=bit;
        y[begin+M::cell(a.y0-pad)][word]^=bit;
        y[begin+M::cell(a.y1+pad)+1][word]^=bit;
    }
    template<class Reach> void build(const std::vector<Reach>& arcs){
        if(arcs.size()>capacity){
            large=std::make_unique<Large>();
            large->fine.build(arcs);large->wide.build(arcs);
            return;
        }
        __builtin_memset(x,0,sizeof x);__builtin_memset(y,0,sizeof y);
        for(unsigned j=0;j<arcs.size();++j){
            add<Fine,176,0>(arcs[j],int(j));
            add<Wide,1216,split>(arcs[j],int(j));
        }
        // The extra cell after each row closes all live intervals.
        // Carrying through it also starts the next pitch at zero.
        for(int i=1;i<rows;++i)for(int w=0;w<groups;++w){
            x[i][w]^=x[i-1][w];
            y[i][w]^=y[i-1][w];
        }
    }
    // Windows and their scratch storage are private to the calling
    // worker. The caller consumes this bin before its next lookup.
    Bin at(float u,float v,bool narrow=true){
        if(large)return narrow?large->fine.at(u,v):large->wide.at(u,v);
        int i=narrow?Fine::cell(u):split+Wide::cell(u);
        int j=narrow?Fine::cell(v):split+Wide::cell(v);
        int key=i+rows*j;
        if(key!=last){
            used=0;last=key;
            for(int w=0;w<groups;w++){
                uint64_t mask=x[i][w]&y[j][w];
                while(mask){
                    selected[used++]=uint16_t(w*64+__builtin_ctzll(mask));
                    mask&=mask-1;
                }
            }
        }
        return {selected,selected+used};
    }
};
using Window=trunks::Survey<float,Members>;
inline Window* region(int f,int x,int y,float aperture=0.f){
    int margin=64;
    if(!Directory::active(f,x,y,aperture,&margin))return nullptr;
    // Orbital sectors repeatedly traverse the same windows in opposing
    // azimuths. Keep these out of the tiny local collision cache. A
    // claimant consumes its bin before making another direct query.
    struct Entry {Key key{-1,0,0};std::unique_ptr<Window> value;};
    static thread_local Entry cache[256];
    Key key{f,x,y};
    uint32_t hash=uint32_t(x)*0x9e3779b9u+uint32_t(y)*0x352ea351u+uint32_t(f)*0x1d0f49c5u;
    auto& e=cache[hash>>24];
    if(!e.key.same(key)){
        e.value=std::make_unique<Window>(key,margin);
        if(e.value->arcs.empty())e.value.reset();
        e.key=key;
    }
    return e.value.get();
}
inline Contact<float> scalar(const Chart& c,float bed,float alpha){
    auto* w=region(c.face,c.i,c.j);
    if(!w||!(alpha>0))return {};
    auto b=w->bins.at(c.x,c.y);
    if(b.first==b.last)return {};
    auto s=trunks::sample<true>(*w,b,bed,c.base,0.f,0.f,0.f,c.rest);
    Contact<float> q;
    q.delta=s.delta*alpha;q.cover=s.cover*alpha;q.wet=s.wet*alpha;
    q.dx=s.dx*alpha;q.dy=s.dy*alpha;q.dz=s.dz*alpha;q.bedD=s.bedD*alpha;
    q.fx=s.fx*q.wet;q.fy=s.fy*q.wet;q.fz=s.fz*q.wet;
#ifdef PERI_HAS_SUSPENSION
    q.suspension=160.f*s.sediment*q.wet;
#if PERI_HAS_SUSPENSION > 1
    q.trunk=q.wet;
    q.immersed=s.immersed*q.wet;q.impulse=s.impulse*q.wet;
    q.inundation=s.inundation*q.cover*(1.f-q.wet);
    q.sorted=s.sorted*q.cover*(1.f-q.wet);
#endif
#endif
#if !defined(PERI_HAS_SUSPENSION) || PERI_HAS_SUSPENSION < 2
    q.deposit=s.sediment;
#endif
    q.jet=s.jet*q.wet;
    q.plunge=s.plunge*q.wet;
    q.ox=s.ox*q.wet;
    q.oy=s.oy*q.wet;
    q.oz=s.oz*q.wet;
    q.filmDischarge=s.filmDischarge*q.wet;
    q.filmTransit=s.filmTransit*q.wet;
    q.margin=s.margin;q.main=q.cover;q.soil=1.f;
    q.datum=(s.delta-s.sill)/std::max(.05f,s.cover);
    return q;
}
inline Contact<float> elevated(const Chart& c,float bed,float alpha,float banks,double eye,float lift=0.f){
    auto b=scalar(c,bed,1.f);
    if(eye>=28100.)return b;
    auto a=scalarPoint<true>(c,c.x,c.y,bed,alpha,banks,{},-1.f,lift);
    float x=float(fade((eye-23600.)/4500.)),y=1.f-x;
    b.datum=(b.datum*b.cover*x+a.datum*a.cover*y)/std::max(1.e-6f,b.cover*x+a.cover*y);
    b.delta=b.delta*x+a.delta*y;b.cover=b.cover*x+a.cover*y;
    b.dx=b.dx*x+a.dx*y;b.dy=b.dy*x+a.dy*y;b.dz=b.dz*x+a.dz*y;b.db=a.db*y;b.bedD=b.bedD*x+a.bedD*y;
    b.wet=b.wet*x+a.wet*y;b.margin=b.margin*x+a.margin*y;b.main=b.main*x+a.main*y;b.soil=b.soil*x+a.soil*y;
    b.fx=b.fx*x+a.fx*y;b.fy=b.fy*x+a.fy*y;b.fz=b.fz*x+a.fz*y;
#ifdef PERI_HAS_SUSPENSION
    b.suspension=b.suspension*x+a.suspension*y;
#if PERI_HAS_SUSPENSION > 1
    b.trunk=b.trunk*x+a.trunk*y;
    b.immersed=b.immersed*x+a.immersed*y;
    b.impulse=b.impulse*x+a.impulse*y;
    b.inundation=b.inundation*x+a.inundation*y;
    b.sorted=b.sorted*x+a.sorted*y;
    b.deposit=a.deposit*y;
#endif
#endif
    b.jet=b.jet*x+a.jet*y;
    b.plunge=b.plunge*x+a.plunge*y;
    b.ox=b.ox*x+a.ox*y;
    b.oy=b.oy*x+a.oy*y;
    b.oz=b.oz*x+a.oz*y;
    b.filmDischarge=b.filmDischarge*x+a.filmDischarge*y;
    b.filmTransit=b.filmTransit*x+a.filmTransit*y;
    b.ride=a.ride;b.column=a.column*y;b.bankSpan=a.bankSpan*y;b.filmInset=a.filmInset*y;
    return b;
}
template<bool material> __attribute__((noinline)) inline trunks::Sample<F>
lookup(const Chart& c,V p,F bed,F amplitude,F aperture=0.f){
    F a=p.x,b=p.y,z=p.z;
    c.align(a,b,z);
    F x=c.x+c.ax.move(a,z),y=c.y+c.ay.move(b,z);
    auto inside=(hi(absF(x+float(c.i*width)),absF(y+float(c.j*width)))<float(limit-8))&
                ((c.ax.second+z)*((c.face&1)?-1.f:1.f)>1.f);
    constexpr int last=int(sizeof(F)/4)-1;
    float u=.5f*(value(x)+component(x,last)),v=.5f*(value(y)+component(y,last));
    F extent=hi(absF(x-u),absF(y-v));
    if(all(inside)&&all(extent<1214.f)){
        int i=int(std::floor(u/width)),j=int(std::floor(v/width));
        bool narrow=all(extent<174.f);
        // A wide packet may cross several fine bins. The coarser
        // index covers its full projection, provided the actual rays
        // remain inside the contact halo used by Window::Window.
        if(narrow||all(hi(absF(x-float(i*width+width/2)),absF(y-float(j*width+width/2)))<width/2+174.f)){
            auto* w=region(c.face,c.i+i,c.j+j);
            if(!w)return {};
            auto bin=w->bins.at(u-i*width,v-j*width,narrow);
            if(bin.first==bin.last)return {};
            return trunks::sample<material,F,true>(*w,bin,bed,c.base,p.x,p.y,p.z,c.rest);
        }
    }
    // Orbital fans can span many windows or an entire cube seam.
    // Reproject only active lanes. Retain the original split origin
    // in the actual contact calculation for packet-width independence.
    trunks::Sample<F> r;
    for(int lane=0;lane<int(sizeof(F)/4);++lane){
        if(!(component(amplitude,lane)>0))continue;
        Vec q={component(p.x,lane),component(p.y,lane),component(p.z,lane)};
        float u=component(x,lane),v=component(y,lane);
        int f=c.face,i=0,j=0;
        if(std::abs(u+float(c.i*width))<float(limit-8)&&
           std::abs(v+float(c.j*width))<float(limit-8)&&
           (c.ax.second+component(z,lane))*((c.face&1)?-1.f:1.f)>1.f){
            i=int(std::floor(u/width));j=int(std::floor(v/width));
            u-=i*width;v-=j*width;i+=c.i;j+=c.j;
        }else{
            if(!std::isfinite(q.x+q.y+q.z))continue;
            Chart t;
            t.init(double(c.base.x)+c.rest.x+q.x,double(c.base.y)+c.rest.y+q.y,double(c.base.z)+c.rest.z+q.z);
            i=t.i;j=t.j;f=t.face;u=t.x;v=t.y;
        }
        auto* w=region(f,i,j,component(aperture,lane));
        if(!w)continue;
        auto bin=w->bins.at(u,v);
        if(bin.first==bin.last)continue;
        auto s=trunks::sample<material,float,true>(*w,bin,component(bed,lane),c.base,q.x,q.y,q.z,c.rest);
        put(r.delta,lane,s.delta);put(r.cover,lane,s.cover);
        put(r.radius,lane,s.radius);put(r.wall,lane,s.wall);put(r.margin,lane,s.margin);
        if constexpr(material){
            put(r.wet,lane,s.wet);put(r.bedD,lane,s.bedD);put(r.dx,lane,s.dx);put(r.dy,lane,s.dy);put(r.dz,lane,s.dz);
            put(r.fx,lane,s.fx);put(r.fy,lane,s.fy);put(r.fz,lane,s.fz);
            put(r.sediment,lane,s.sediment);put(r.sill,lane,s.sill);
            put(r.immersed,lane,s.immersed);put(r.impulse,lane,s.impulse);
            put(r.inundation,lane,s.inundation);put(r.sorted,lane,s.sorted);
            put(r.jet,lane,s.jet);
            put(r.plunge,lane,s.plunge);
            put(r.ox,lane,s.ox);
            put(r.oy,lane,s.oy);
            put(r.oz,lane,s.oz);
            put(r.filmDischarge,lane,s.filmDischarge);
            put(r.filmTransit,lane,s.filmTransit);
        }
    }
    return r;
}
template<bool material> __attribute__((noinline)) inline Contact<F>
solve(const Chart& c,V p,F range,F bed,F banks,F footprint,F lift=F(0.f),F blur=F(0.f)){
    F far=smooth(5800.f,10300.f,range);
    F beta=far;
    trunks::Sample<F> s;
    if(any(beta>0)){
        // On purely distant height requests a window of zero solid
        // weight cannot alter any local query or any material channel.
        F aperture=0.f;
        if constexpr(!material)if(!any(range<10300.f))aperture=footprint;
        s=lookup<material>(c,p,bed,beta,aperture);
    }
    if(!any((range<10300.f)|(s.cover>0.f)))return {};
    // Channel support and floodplain relief do not have the same
    // width. The wider shoulder remains resolved after the last
    // moving water fits inside a detector. Both use physical metres.
    F valley=hi(1.f,s.radius+.42f*s.wall);
    F solid=beta*smooth(3.1f,.75f,footprint/valley);
    // The directory covers an entire packet. It can be opened by a
    // different ray crossing a distant basin or a chart edge. Only a
    // surviving section may change how this lane attenuates local flow.
    auto active=(solid>0.f)&(s.cover>0.f);
    if(!any(active))return query<material>(c,p,range,bed,banks,lift,blur);
    beta=mask(beta,active);
    solid=mask(solid,active);
    F near=1.f-beta;
    Contact<F> flow;
    if(any(range<10300.f)){
        // A confluence must be solved at full local pressure first.
        // An ordinary uncharted bank keeps its true metric margin.
        F local=sel(active&(range<10300.f),F(0),range);
        flow=query<material>(c,p,local,bed,banks,lift,blur);
    }
    flow.delta=flow.delta*near+s.delta*solid;
    flow.margin=flow.margin*near+s.margin*solid;flow.main=flow.main*near+s.cover*solid;
    flow.soil=(flow.soil*flow.cover*near+s.cover*solid)/hi(1.e-6f,flow.cover*near+s.cover*solid);
    if constexpr(!material)flow.cover=flow.cover*near+s.cover*solid;
    if constexpr(material){
        F water=beta*smooth(3.1f,.75f,footprint/hi(1.f,s.radius));
        F head=(s.delta-s.sill)/hi(.05f,s.cover);
        flow.datum=(flow.datum*flow.cover*near+head*s.cover*solid)/hi(1.e-6f,flow.cover*near+s.cover*solid);
        flow.cover=flow.cover*near+s.cover*solid;
        flow.dx=flow.dx*near+s.dx*solid;flow.dy=flow.dy*near+s.dy*solid;flow.dz=flow.dz*near+s.dz*solid;
        flow.db=flow.db*near;
        flow.bedD=flow.bedD*near+s.bedD*solid;
        F wet=s.wet*water;
        flow.wet=flow.wet*near+wet;
        flow.fx=flow.fx*near+s.fx*wet;flow.fy=flow.fy*near+s.fy*wet;flow.fz=flow.fz*near+s.fz*wet;
#ifdef PERI_HAS_SUSPENSION
        flow.suspension=flow.suspension*near+160.f*s.sediment*wet;
#endif
#if defined(PERI_HAS_SUSPENSION) && PERI_HAS_SUSPENSION > 1
        flow.trunk=flow.trunk*near+wet;
        flow.immersed=flow.immersed*near+s.immersed*wet;
        flow.impulse=flow.impulse*near+s.impulse*wet;
        F deposition=s.cover*solid*(1.f-s.wet);
        flow.inundation=flow.inundation*near+s.inundation*deposition;
        flow.sorted=flow.sorted*near+s.sorted*deposition;
        flow.deposit=flow.deposit*near;
#else
        flow.deposit=flow.deposit*near+s.sediment*water;
#endif
        flow.column=flow.column*near;flow.bankSpan=flow.bankSpan*near;flow.filmInset=flow.filmInset*near;
        flow.jet=flow.jet*near+s.jet*wet;
        flow.plunge=flow.plunge*near+s.plunge*wet;
        flow.ox=flow.ox*near+s.ox*wet;
        flow.oy=flow.oy*near+s.oy*wet;
        flow.oz=flow.oz*near+s.oz*wet;
        flow.filmDischarge=flow.filmDischarge*near+s.filmDischarge*wet;
        flow.filmTransit=flow.filmTransit*near+s.filmTransit*wet;
    }
    return flow;
}
}
