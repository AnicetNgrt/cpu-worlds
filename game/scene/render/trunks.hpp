#pragma once
// Included by watershed.hpp, within peri::geo::hydro. The header pins
// the two exact terrain assets under which the global survey was made.
namespace trunks {
constexpr int pitch=(2*cells+255)/256,regions=pitch*pitch*6,words=6;
constexpr int dx[]={-1,0,1,-1,1,-1,0,1},dy[]={-1,-1,-1,0,0,1,1,1};
// A 32-link directory entry records the start and the occupied bits.
// Straight reaches retain their original format and arithmetic.
struct Curve {
    double left,right,sweep,turn;
    double transverse(double t)const{
        double s=t*(1.-t);
        return s*((1.-t)*left-t*right+4.*s*(sweep+turn*(2.*t-1.)));
    }
    double derivative(double t)const{
        double s=t*(1.-t);
        double bow=(1.-t)*left-t*right+4.*s*(sweep+turn*(2.*t-1.));
        return (1.-2.*t)*bow+s*(-left-right+4.*(sweep*(1.-2.*t)+turn*(6.*s-1.)));
    }
};
inline Curve curve(uint32_t bits,double length){
    double scale=length/1024.;
    double a=int8_t(bits),b=int8_t(bits>>8),c=int8_t(bits>>16),d=int8_t(bits>>24);
    double left=5.*a,right=-5.*d;
    return {scale*left,scale*right,
            scale*(10.*(b+c)-3.*(left-right))*.125,
            scale*(10.*(c-b)+left+right)*.125};
}
struct Map {
    const uint32_t* data=nullptr;
    const uint32_t* bends=nullptr;
    // Per immutable gauge, the low seven bits bound that link's
    // reach in cells (zero means untested). The high bit records
    // a solved, exactly unchanged gauge. Both are monotonic.
    std::unique_ptr<uint8_t[]> reach;
    size_t bytes=0;
    int units=128;
    explicit Map(const char* path){
        if(!path||!*path)return;
        auto& crust=plates::pelagos();
        auto& incision=fan::incision::active;
        if(!crust.header||!incision.header)throw std::runtime_error("PERI_RIVERS requires terrain");
        int fd=open(path,O_RDONLY|O_CLOEXEC|O_NONBLOCK);
        if(fd<0)throw std::runtime_error("PERI_RIVERS not readable");
        struct stat st{};
        if(fstat(fd,&st)!=0||!S_ISREG(st.st_mode)||st.st_size<128){
            close(fd);throw std::runtime_error("invalid PERI_RIVERS file");
        }
        bytes=size_t(st.st_size);
        void* p=mmap(nullptr,bytes,PROT_READ,MAP_PRIVATE,fd,0);close(fd);
        if(p==MAP_FAILED)throw std::runtime_error("PERI_RIVERS mapping failed");
        auto h=static_cast<const uint32_t*>(p);auto a=h+32;
        bool valid=h[0]==0x32564f52u&&(h[1]==1||h[1]==2)&&h[2]==0&&h[3]==pitch&&h[4]==10000000&&h[5]==7790&&
            h[6]==words&&h[7]==regions+1+size_t(h[12])*words&&bytes==128+(size_t(h[7])+(h[1]==2?h[20]:0u))*4&&
            h[8]==crust.header->check&&h[9]==incision.header->check&&(h[11]>=1&&h[11]<=3)&&h[12]&&h[14]&&h[15]&&
            h[10]==plates::check(a,h[7])&&a[0]==regions+1&&a[regions]==h[7];
        if(valid)for(int j=0;j<regions;j++)if(a[j]>a[j+1]||(a[j+1]-a[j])%words){valid=false;break;}
        if(valid&&h[1]==2){
            const auto* c=a+h[7];
            unsigned blocks=(h[12]+31)/32,next=blocks*2;
            valid=next<=h[20]&&plates::check(c,h[20])==h[21];
            for(unsigned j=0;valid&&j<blocks;j++){
                unsigned mask=c[2*j+1];
                valid=c[2*j]==next;
                next+=__builtin_popcount(mask);
            }
            valid=valid&&next==h[20];
            bends=c;
        }
        if(!valid){munmap(p,bytes);throw std::runtime_error("PERI_RIVERS schema, terrain or data mismatch");}
        data=a;units=h[11]==1?128:h[11]==2?32:16;
        const unsigned n=(a[regions]-a[0])/words;
        if(n&&n<=4u*1024*1024)reach.reset(new(std::nothrow) uint8_t[n]{});
    }
    Map(const Map&)=delete;
    ~Map(){if(data)munmap(const_cast<uint32_t*>(data-32),bytes);}
    uint32_t control(unsigned k)const{
        if(!bends)return 0;
        unsigned i=(k-regions-1)/words;
        unsigned block=2*(i>>5),bit=1u<<(i&31),mask=bends[block+1];
        return mask&bit?bends[bends[block]+__builtin_popcount(mask&(bit-1))]:0;
    }
    static int region(int f,int x,int y){return (f*pitch+((y+cells)>>8))*pitch+((x+cells)>>8);}
    unsigned find(int f,int x,int y,bool optional=false)const{
        int j=region(f,x,y);
        unsigned l=data[j],r=data[j+1],at=((y+cells)&255)*256+((x+cells)&255);
        while(l<r){
            auto t=l+words*((r-l)/(2*words)),v=data[t]&65535;
            if(v==at)return t;
            if(v<at)l=t+words;else r=t;
        }
        if(optional)return 0;
        throw std::runtime_error("missing PERI_RIVERS receiver");
    }
};
inline const Map atlas(std::getenv("PERI_RIVERS"));
// A 32-cell local tile with both 64-cell margins spans at most
// two region pages per dimension. Reject empty chart windows before
// constructing a tile on the submerged shelf. The face-edge case
// uses the full folded window search.
inline bool present(Key k){
    const auto* a=atlas.data;
    if(!a)return false;
    int x=k.i*side,y=k.j*side;
    if(x-64< -cells||y-64< -cells||x+side+64>=cells||y+side+64>=cells)return true;
    for(int u:{x-64,x+side+64})for(int v:{y-64,y+side+64}){
        unsigned p=Map::region(k.face,u,v);
        if(a[p]!=a[p+1])return true;
    }
    return false;
}
struct Gauge {
    double p[3],h,r,speed,sediment,bank,bias,edge,rock,flux;
    bool source,mouth;
    Gauge(int f,int i,int j,unsigned k){
        const auto* a=atlas.data+k;
        double x=(i+.5)*span+int16_t(a[4])/double(atlas.units),y=(j+.5)*span+int16_t(a[4]>>16)/double(atlas.units);
        double u=x/std::sqrt(scaleFace*scaleFace-x*x),v=y/std::sqrt(scaleFace*scaleFace-y*y);
        double w=R/std::sqrt(1.+u*u+v*v);
        p[(f/2+1)%3]=u*w;p[(f/2+2)%3]=v*w;p[f/2]=(f&1)?-w:w;
        h=a[1]/1024.;r=(a[5]&65535)/32.;speed=(a[5]>>16)/2048.;flux=a[2]/1000.;
        sediment=(a[3]>>16)/160.;source=(a[0]>>21)&1;
        bias=int8_t(a[0]>>24)/240.;edge=((a[0]>>16)&15)==8?0.:1.-((a[0]>>20)&1);
        mouth=((a[0]>>16)&15)==8;
        rock=(a[3]&65535)/3.+4.5;
        bank=std::min(2600.-r,84.+.84*r+2.35*std::abs(h-(rock-4.5)));
    }
};
// The regional path may have moved laterally since its pressure
// survey. Resolve the last kilometre against the final substrate,
// carrying the receiving pool upstream as a lower bound. Keep the
// gauge's explicit pressure, flux and bed-width correlation elsewhere.
struct Seat {
    struct Index{int face,x,y;unsigned key;};
    struct Memo{unsigned key=0;uint32_t drop=0;double shore=1.;};
    static Memo solve(const Gauge& s,int f,int i,int j,unsigned k){
        const auto* a=atlas.data;
        Memo memo{k,0,1.};
        Index path[12];
        for(int n=0;n<12;n++){
            if((a[k]>>22)&1)break;
            path[n]={f,i,j,k};
            int d=(a[k]>>16)&15;
            i+=dx[d];j+=dy[d];fold(f,i,j);k=atlas.find(f,i,j);
            if(((a[k]>>20)&1)||((a[k]>>16)&15)==8){
                Gauge b(f,i,j,k);
                const double fixed=b.h;
                double stage=fixed,run=0.;
                for(int l=n;l>=0;l--){
                    auto point=path[l];
                    Gauge g=l?Gauge(point.face,point.x,point.y,point.key):s;
                    double u=g.p[0],v=g.p[1],w=g.p[2];
                    double du=b.p[0]-u,dv=b.p[1]-v,dw=b.p[2]-w;
                    double length=std::sqrt(du*du+dv*dv+dw*dw);
                    double nx=v*dw-w*dv,ny=w*du-u*dw,nz=u*dv-v*du;
                    double range=.68*g.r/std::sqrt(nx*nx+ny*ny+nz*nz);
                    nx*=range;ny*=range;nz*=range;
                    double centre=datum<true>(u,v,w)-sea;
                    double lower=std::min(datum<true>(u+nx,v+ny,w+nz),datum<true>(u-nx,v-ny,w-nz))-sea;
                    double ground=std::min(centre,.5*(centre+lower));
                    double depth=std::min(12.,a[point.key+2]/(2000.*g.r*std::max(.22,g.speed)));
                    double limit=std::max(stage+std::min(.25*depth,.00075*length),ground+.33*depth);
                    // Where no natural sill projects above the receiving pool,
                    // leave the channel open to the lake. Retire the dry bank
                    // with the same cross-section as the moving free surface.
                    if(l==n&&!b.mouth&&limit<g.h){
                        double support=fade((ground-fixed)/(depth+.076*g.r));
                        limit=fixed+support*(limit-fixed);
                        if(!l)memo.shore=support;
                    }
                    run+=length;
                    double transition=fade((1024.-run)/512.)*fade((12-(n-l))*.25);
                    double drop=std::min(std::max(0.,g.h-fixed),transition*std::max(0.,g.h-limit));
                    auto step=uint32_t(drop*1024.);
                    if(!l){memo.drop=step;return memo;}
                    stage=g.h-step*(1./1024.);
                    b=g;
                }
            }
        }
        return memo;
    }
    static void apply(Gauge& s,int f,int i,int j,unsigned k){
        if(!s.edge||s.source)return;
        // The measured depression is a function only of this gauge
        // and the loaded world. The atlas itself stays immutable.
        static thread_local Memo cache[1024];
        auto& m=cache[((k/words)*0x9e3779b9u)>>22];
        if(m.key!=k){
            auto* const records=atlas.reach.get();
            const unsigned index=(k-regions-1)/words;
            // The input is the fresh gauge above. With a zero
            // drop and unit support all three terms are unchanged.
            // A stale read simply runs the original solve.
            if(records&&(__atomic_load_n(records+index,__ATOMIC_RELAXED)&128u))return;
            m=solve(s,f,i,j,k);
            if(records&&!m.drop&&m.shore==1.)
                __atomic_fetch_or(records+index,uint8_t(128),__ATOMIC_RELAXED);
        }
        double drop=m.drop*(1./1024.);
        s.h-=drop;s.rock-=drop;s.edge=m.shore;
    }
};

// A surveyed reach and the local runoff node in the very same
// cell must share their physical position. A narrow surface can
// otherwise miss its jittered node altogether. The local flood then
// spills through a lower receiver underneath the assigned water.
inline void attach(Node& n,int f,int i,int j){
    fold(f,i,j);
    auto k=atlas.find(f,i,j,true);
    if(!k)return;
    const auto* a=atlas.data+k;
    double x=int16_t(a[4])/double(atlas.units),y=int16_t(a[4]>>16)/double(atlas.units);
    if(std::abs(x)>span/3.||std::abs(y)>span/3.)return;
    Gauge station(f,i,j,k);
    n.x=station.p[0];n.y=station.p[1];n.z=station.p[2];
}
#include "mainstem.hpp"
// Keep the full geometric origin, run and bank coefficients.
// The remaining values enter the packed solver after one scalar
// conversion apiece. Carry out those conversions once per window.
// The drainage survey still uses the original double path throughout.
template<class C> struct Section {
    Vec base;
    float depth,stop;
    double x,y,z;
    C ex,ey,ez,nx,ny,nz;
    double length;
    C inv,head,dh;
    double r,dr,bank,db;
    C velocity,dv,silt,ds;
    C skew,dk,edge,de,rock,drift,steep;
    uint16_t source:1,bend:15;
    uint16_t spill;
    float x0,x1,y0,y1,reach2,dDepth;
};
template<class C,class Grid=Mesh<128,176>> struct Survey {
    Key key;
    std::vector<Section<C>> arcs;
    std::vector<uint16_t> outlets;
    std::vector<Curve> curves;
    std::vector<Spill> spills;
    Grid bins;
    explicit Survey(Key k,int margin=64):key(k){
        auto a=atlas.data;
        if(!a)return;
        const int axis=k.face/2,l=k.i*side,m=k.j*side;
        auto* const records=std::is_same_v<Grid,Mesh<128,176>>?nullptr:atlas.reach.get();
        unsigned list[121]{};int count=0;
        // The entire interior halo intersects at most four pages.
        // Visit them in catalogue order. Folded stencils still need
        // to visit both sides of their projected face.
        if(l-64>=-cells&&m-64>=-cells&&l+side+64<cells&&m+side+64<cells){
            // On an interior face, the two endpoints differ by at
            // most one grid cell. For an omitted source the nearer
            // endpoint stays outside by (margin-.5)*span minus its
            // packed offset, beyond the full bend, banks and bin pad.
            for(int y=(m-margin+cells)>>8;y<=(m+side+margin+cells)>>8;y++)
            for(int x=(l-margin+cells)>>8;x<=(l+side+margin+cells)>>8;x++){
                int block=(k.face*pitch+y)*pitch+x;
                if(a[block]!=a[block+1])list[count++]=block;
            }
        }else{
            for(int i=-64;i<=side+64;i+=16)for(int j=-64;j<=side+64;j+=16){
                int f=k.face,x=l+i,y=m+j;fold(f,x,y);
                unsigned block=Map::region(f,x,y);
                if(a[block]!=a[block+1]&&std::find(list,list+count,block)==list+count)list[count++]=block;
            }
            std::sort(list,list+count);
        }
        for(int slot=0;slot<count;slot++){
            int b=list[slot];
            int f=b/(pitch*pitch);
            for(unsigned t=a[b];t<a[b+1];t+=words){
                int d=(a[t]>>16)&15;if(d>=8)continue;
                int x=(b%pitch)*256+int(a[t]&255)-cells;
                int y=(b/pitch%pitch)*256+int((a[t]>>8)&255)-cells;
                if(f==k.face&&(x<l-margin||x>=l+side+margin||y<m-margin||y>=m+side+margin))continue;
                const unsigned cell=(t-regions-1)/words;
                const int prior=records&&f==k.face?(__atomic_load_n(records+cell,__ATOMIC_RELAXED)&127u):0;
                if(prior&&(x<l-prior||x>=l+side+prior||y<m-prior||y>=m+side+prior))continue;
                int ff=f,i=x+dx[d],j=y+dy[d];fold(ff,i,j);
                unsigned target=atlas.find(ff,i,j);
                Gauge start(f,x,y,t),end(ff,i,j,target);
                auto point=[&](const Gauge& g,int dim){
                    return project(g.p[(axis+dim)%3],g.p[axis]);
                };
                double us=point(start,1),vs=point(start,2),ue=point(end,1),ve=point(end,2);
                double u=us-k.i*width,v=vs-k.j*width;
                double s=ue-k.i*width,r=ve-k.j*width;
                // Width and skew vary independently. Their product
                // can have an interior maximum even on a straight reach.
                double factor=1.48*(1.+std::max(std::abs(start.bias),std::abs(end.bias)));
                uint32_t bits=atlas.control(t);
                auto p=start.p,q=end.p;
                double dx=q[0]-p[0],dy=q[1]-p[1],dz=q[2]-p[2];
                double length=std::sqrt(dx*dx+dy*dy+dz*dz),inv=1./length;
                // The four signed control bytes are in units of
                // one 1024th of this reach. Bound their convex hull.
                double extra=bits?1.425*.125*length:0.;
                double radius=extra+1.425*std::max(factor*start.r+start.bank,factor*end.r+end.bank)+12.;
                if(records&&f==k.face&&!prior){
                    // The source is shared by adjacent windows. Bound
                    // both projected endpoints around its cell centre,
                    // before any window-dependent translation or seating.
                    const double a0=(x+.5)*span,b0=(y+.5)*span;
                    const double delta=std::max({std::abs(us-a0),std::abs(ue-a0),
                                                 std::abs(vs-b0),std::abs(ve-b0)});
                    const double needed=delta+radius+206.;
                    const unsigned extent=std::min(64u,unsigned(needed/span+.5));
                    // Each writer sees the same immutable points.
                    // Publish independently of the solved seat bit.
                    __atomic_fetch_or(records+cell,uint8_t(extent),__ATOMIC_RELAXED);
                }
                double x0=std::min(u,s)-radius,x1=std::max(u,s)+radius;
                double y0=std::min(v,r)-radius,y1=std::max(v,r)+radius;
                if(x0>width+205||y0>width+205||x1< -205||y1< -205)continue;
                Seat::apply(start,f,x,y,t);Seat::apply(end,ff,i,j,target);
                if(end.mouth){
                    // Widening and vertical mixing reduce the velocity.
                    // Bound the shelf entry by the critical velocity.
                    double widening=std::min(1.,start.r/end.r);
                    double critical=std::cbrt(9.81*a[t+2]/(2000.*end.r));
                    end.speed=std::min(start.speed*widening*widening,critical);
                    outlets.push_back(uint16_t(arcs.size()));
                }
                double ex=dx*inv,ey=dy*inv,ez=dz*inv;
                double nx=p[1]*ez-p[2]*ey,ny=p[2]*ex-p[0]*ez,nz=p[0]*ey-p[1]*ex;
                double h=1./std::sqrt(nx*nx+ny*ny+nz*nz);
                Vec base={whole(p[0]),whole(p[1]),whole(p[2])};
                // The skew is linear between gauges. Bound either bank
                // by the larger endpoint skew and take the maximum of
                // the remaining linear width. Two centimetres cover
                // the float operations on every permitted section.
                double bound=std::max(factor*start.r+start.bank,factor*end.r+end.bank)+.02;
                // The gauge records litres per second, section half
                // width and cross-section mean velocity. A quiescent
                // reservoir has no advective depth constraint.
                auto depth=[](const Gauge& q){
                    if(q.speed>0.)return float(q.flux/(2.*q.r*q.speed));
                    return float(.171*std::pow(2.*q.r,.75));
                };
                const float startDepth=depth(start),endDepth=depth(end);
                uint16_t bend=0;
                if(bits){
                    if(curves.size()>=32767)throw std::runtime_error("too many curved reaches in one window");
                    curves.push_back(curve(bits,length));
                    bend=uint16_t(curves.size());
                }
                const auto* curve=bend?&curves.back():nullptr;
                const float stop=receiving(start,end,length,curve,t);
                if(stop<1.f||(!end.mouth&&start.h==end.h&&end.h>0.&&start.speed>0.&&end.speed==0.))
                    outlets.push_back(uint16_t(arcs.size()));
                const uint16_t spill=overflow(spills,start,end,length,curve,nx*h,ny*h,nz*h,stop,t);
                arcs.push_back({base,startDepth,stop,p[0]-base.x,p[1]-base.y,p[2]-base.z,
                    C(ex),C(ey),C(ez),C(nx*h),C(ny*h),C(nz*h),length,C(inv),
                    C(start.h),C(end.h-start.h),start.r,end.r-start.r,start.bank,end.bank-start.bank,
                    C(start.speed),C(end.speed-start.speed),C(start.sediment),C(end.sediment-start.sediment),
                    C(start.bias),C(end.bias-start.bias),C(start.edge),C(end.edge-start.edge),
                    C(start.rock),C(end.rock-start.rock),
                    C(fade((std::abs(end.h-start.h)/length-.006)/.046)),start.source,bend,spill,
                    float(x0),float(x1),float(y0),float(y1),float(bound*bound),endDepth-startDepth});
            }
        }
        if(!arcs.empty())bins.build(arcs);
    }
};
using Course=Section<double>;
using Window=Survey<double>;
using Receiver=Survey<float>;
inline const Window& window(Key k){
    // Shared only within one worker thread. A cold survey visits several
    // adjacent tiles, while a coherent frame normally needs just one.
    static thread_local std::unique_ptr<Window> cache[16];
    static thread_local unsigned cursor=0;
    for(auto& d:cache)if(d&&d->key.same(k))return *d;
    auto& d=cache[cursor++&15];d=std::make_unique<Window>(k);return *d;
}
inline const Window* resolve(Key k){return atlas.data?&window(k):nullptr;}
// An independent descending tributary cannot run underneath the main
// stem. Both routes use the same local chart plane as the pressure solve.
// An edge accepted by its surveyed receiving gauge is already a join.
inline bool crosses(int f,int i,int j,const Node& p,const Node& q){
    fold(f,i,j);
    Key k{f,int(std::floor(i/double(side))),int(std::floor(j/double(side)))};
    if(!present(k))return false;
    const auto& c=window(k);
    if(c.arcs.empty())return false;
    double a=(i+.5)*span-k.i*width,b=(j+.5)*span-k.j*width;
    auto bin=c.bins.at(float(a),float(b));
    for(auto at=bin.first;at!=bin.last;++at){
        const auto& r=c.arcs[*at];
        const double px=r.base.x+r.x,py=r.base.y+r.y,pz=r.base.z+r.z;
        const double x=p.x-px,y=p.y-py,z=p.z-pz;
        const double u=q.x-px,v=q.y-py,w=q.z-pz;
        const double begin=x*r.ex+y*r.ey+z*r.ez,end=u*r.ex+v*r.ey+w*r.ez;
        const double l=x*r.nx+y*r.ny+z*r.nz,h=u*r.nx+v*r.ny+w*r.nz;
        // A lower, unassigned stream can cut the wet skirt without
        // ever reaching the axis. Enclose that skirt and both end caps
        // using the maximum width gain, skew, bend and pressure collar.
        if(std::min(p.h,q.h)<sea+std::max(r.head,r.head+r.dh)+4.5+5.){
            const double radius=std::max(r.r,r.r+r.dr);
            const double extent=1.+std::max(std::abs(r.skew),std::abs(r.skew+r.dk));
            const double guard=1.48*radius*extent+8.+(r.bend?.125*r.length:0.);
            if(std::max(begin,end)<-guard||std::min(begin,end)>r.length+guard||
               std::min(l,h)>guard||std::max(l,h)<-guard)continue;
            const double du=end-begin,dv=h-l,den=du*du+dv*dv;
            auto cap=[&](double g){
                const double t=den>0.?std::clamp(((g-begin)*du-l*dv)/den,0.,1.):0.;
                const double x=begin+du*t-g,y=l+dv*t;
                return x*x+y*y;
            };
            auto tip=[&](double f,double n){
                const double e=std::max(0.,std::max(-f,f-r.length));
                return n*n+e*e;
            };
            if(std::min({tip(begin,l),tip(end,h),cap(0.),cap(r.length)})<guard*guard)return true;
        }
        if(std::max(begin,end)<0.||std::min(begin,end)>r.length)continue;
        if(r.bend){
            if(std::min(l,h)>.125*r.length||std::max(l,h)<-.125*r.length)continue;
            const auto& curve=c.curves[r.bend-1];
            double first=0.,last=1.;
            if(begin!=end){
                double alpha=-begin/(end-begin),beta=(r.length-begin)/(end-begin);
                first=std::max(0.,std::min(alpha,beta));last=std::min(1.,std::max(alpha,beta));
            }
            // A quintic with every lateral control within L/8 has
            // |y''(t)| <= 10 L. A chord of parametric length d
            // therefore deviates by at most 1.25 L d². Subdivide only
            // when a hidden tangent remains possible at this scale.
            auto distance=[&](double f){
                double t=(begin+(end-begin)*f)*r.inv;
                return l+(h-l)*f-curve.transverse(t);
            };
            auto test=[&](auto&& self,double a,double b,double x,double y,double bound)->bool{
                if((x>0.)!=(y>0.))return true;
                if(std::min(std::abs(x),std::abs(y))>bound)return false;
                if(bound<.0001)return true;
                double mid=.5*(a+b),d=distance(mid);
                return self(self,a,mid,x,d,.25*bound)||self(self,mid,b,d,y,.25*bound);
            };
            double run=(last-first)*(end-begin);
            if(test(test,first,last,distance(first),distance(last),1.25*run*run*r.inv))return true;
            continue;
        }
        if((l>0.)==(h>0.)||l==h)continue;
        double t=begin+(end-begin)*l/(l-h);
        if(t>=0.&&t<=r.length)return true;
    }
    return false;
}
template<class T> struct Sample {
    T delta=0,cover=0,wet=0,fx=0,fy=0,fz=0,sediment=0,margin=0;
    T dx=0,dy=0,dz=0,radius=0,wall=0,sill=0,bedD=0;
    T bx=0,by=0,bz=0,section=0;
    T immersed=0,impulse=0,inundation=0,sorted=0;
    T jet=0,plunge=0,ox=0,oy=0,oz=0,filmDischarge=0,filmTransit=0;
};
template<class T> inline T clip01(T a){
    if constexpr(std::is_same_v<T,F>)return sat(a);
    else return std::clamp(a,T(0),T(1));
}
template<class T> inline T peak(T a,T b){
    if constexpr(std::is_same_v<T,F>)return hi(a,b);
    else return std::max(a,b);
}
template<class T> inline T magnitude(T a){
    if constexpr(std::is_same_v<T,F>)return sqrtF(a);
    else return std::sqrt(a);
}
template<class T> inline bool above(T a){
    if constexpr(std::is_same_v<T,F>)return any(a>0.f);
    else return a>0;
}
template<class T> inline T cubic(T a){return a*a*(3.f-2.f*a);}
// A C2 landing in the plunge basin and a common hydraulic time for
// pressure, wet velocity, standoff and the optical film. dT and dY
// are derivatives with respect to normalized station and metres.
template<class T> struct Curtain {
    T lip,x,stage,dT,dY,jet,pool,launch,landing,age,water;
    T width,widthT,widthY,boost,boostT,boostY,boostAlong;
    T run,speed,charge,exposed,free,airborne,steer;
    T lateral,handoff,radius,radiusT,radiusY;
};
template<bool material,class T> inline Curtain<T> overfall(const Spill& k,T t,T across,T head,T old,T oldD,T along=T(0)){
    using C=std::conditional_t<std::is_same_v<T,double>,double,float>;
    // Recover the source label analytically. Here Y is the physical
    // distance to the gauge chord, a the contracted fraction and
    // b=a*lean. At Y outside the launch support the denominator guard
    // only acts after the strip and its slope have become zero.
    T loss=k.strain(t),stretch=1.f-loss;
    T biased=across*C(k.lean/k.radius);
    T ratioY=1.f/peak(T(.125f),stretch-loss*biased);
    T label=across*ratioY;
    T physical=across;
    across=label;
    T u=36.f*clip01(.5f+across*C(.5/k.radius));
    T i;
    if constexpr(std::is_same_v<T,F>)i=floorF(u);
    else i=std::floor(u);
    T s=u-i,v=1.f-s;
    T w0=C(1./6.)*v*v*v,w3=C(1./6.)*s*s*s;
    T w2=C(1./6.)+C(.5)*s*(1.f+s*v),w1=1.f-w2-w0-w3;
    auto read=[&](const float* table,T& slope)->T{
        auto row=[&](){
            if constexpr(std::is_same_v<T,F>)return rimRow<Spill::count>(table,rimOffset(i));
            else return rimRow<Spill::count>(table,int(i));
        }();
        T a=row.first,b=row.second,c=row.third,d=row.fourth;
        if constexpr(material)
            slope=C(18./k.radius)*(.5f*v*v*(b-a)+(1.f-.5f*(v*v+s*s))*(c-b)+.5f*s*s*(d-c));
        return (w0*a+w1*b)+(w2*c+w3*d);
    };
    T axis=0,runY=0,chargeY=0,ribY=0;
    T lip=read(k.lip,axis),run=read(k.flight,runY);
    T charge=read(k.charge,chargeY),rib=read(k.rib,ribY);
    T film=clip01(charge*C(2.*k.radius/(.042*k.Q)));
    T root=magnitude(film),gap=1.5f-.5f*film,aperture=root*gap;
    T outgoing=1.f/(C(k.stop)-lip-run),incoming=1.f/lip;
    T a=clip01(t*incoming),b=clip01((t-lip-run)*outgoing);
    T x=clip01((t-lip)/run);
    const double tail=1.-k.join,norm=1./(.5*k.join+.15*tail*tail);
    T z=clip01((1.f-x)*C(1./tail)),wet=cubic(z);
    T low=C(.5*norm)*x*x;
    T high=1.f-C(tail*norm)*z*z*z*(1.f-z*(C(.5+.75*tail)-C(.4*tail)*z));
    T eased;
    if constexpr(std::is_same_v<T,F>)eased=sel(x>C(k.join),high,low);
    else eased=x>C(k.join)?high:low;
    T stage=head-(C(k.approach)*cubic(a)+C(k.drop)*eased+C(k.tail)*cubic(b));
    T side=peak(label,0.f-label);
    T f=clip01((side-C(k.extent))*C(k.feather));
    T weight=C(k.mix)*(1.f-cubic(f));
    Curtain<T> out{};
    out.stage=old+weight*(stage-old);
    // A material strip keeps its aperture during free flight. Either
    // bank can still change its pressure response outside the launch.
    T upstream=cubic(a),downstream=1.f-cubic(b);
    out.width=C(k.mix)*upstream*downstream;
    // At a wide ledge the cap of an adjacent reach can be nearer than
    // this strip's axis. Give the moving water across a resolved lip
    // its measured pressure and reduce sharing with dry endcaps.
    T edgeGate=clip01(C(3.)-side*C(2./k.radius));
    T interior=cubic(edgeGate);
    // Low head leaves ribs protruding through the sheet. Use exactly
    // the same aperture in the solid, current and radiative receiver.
    // The thin film and its dry ribs meet the same hydraulic roller.
    // Once the roller has filled an interstice there is no exposed
    // rock beneath it, even where the upstream crest is interrupted.
    T slip=clip01(8.f*b),contact=cubic(slip);
    T foot=C(k.mix)*upstream*(1.f-contact);
    T dry=(1.f-aperture)*interior;
    out.free=foot*interior;out.airborne=out.free;
    out.exposed=foot*dry;
    out.stage=out.stage+out.exposed*rib;
    // The angular bank coordinate is constant at either edge.
    // In the channel core it varies smoothly between the two.
    // The impact basin holds its width through the first mixing
    // length. Its walls rejoin the valley when the receiving pool
    // covers most of the dry ribs.
    T recover=clip01((b-C(0.5))*C(2));
    T bankRelease=1.f-cubic(recover);
    // A neighbouring outcrop cannot cut off the current already
    // entering this pool. Keep the inner wet lane in the same union
    // as all active launch apertures while the pool has its full span.
    T core=clip01(C(5.)-side*C(5./k.radius));
    out.free=out.free+contact*C(k.mix)*upstream*bankRelease*cubic(core);
    T loc=clip01(.5f+physical*C(2./k.radius)),wall=2.f*cubic(loc)-1.f;
    T crest=1.f/(1.f+C(k.lean)*loss*wall);
    out.radius=C(k.radius)*stretch*crest;
    // Once the sheet has left its bed an adjacent receiving reach
    // can no longer raise it. Retire that pressure with the actual
    // release and immersion curves, including their derivatives.
    constexpr C shift=C(0.75),damping=C(0.9);
    const C strength=C(0+k.strength);
    T start=clip01(2.f*a-1.f),finish=clip01(2.f*b);
    T setup=cubic(start),down=1.f-cubic(finish);
    T carried=C(k.mix)*setup*down;
    T airborne=out.width+C(shift)*(carried-out.width);
    // The survey cap on a wide meander can otherwise lie closer
    // than its own margin at an approach or a receiving pool. Its
    // pressure influence is shortest along the channel. The section
    // and cap share the same pressure and derivative at each gauge.
    const C length=C(k.duration*k.speed/k.run);
    const C carry=C(0.32),extentP=C(0.2);
    const C scale=C(1.)/(length*extentP);
    T ahead=along*scale;
    T collar=1.f/(1.f+ahead*ahead);
    airborne=airborne+carry*(C(k.mix)*collar-airborne);
    T support=airborne*interior;
    T divisor=1.f/(1.f-C(damping)*support);
    T ratio=1.f+C(strength)*support*divisor;
    T ratio2=ratio*ratio;
    out.boost=ratio2*ratio2;
    if constexpr(material){
        T first=C(6.*k.approach)*a*(1.f-a)*incoming;
        T middle=C(k.drop*norm)*x*wet/run;
        T last=C(6.*k.tail)*b*(1.f-b)*outgoing;
        T sign=2.f*clip01(.5f+label*C(.5/k.radius))-1.f;
        T edge=C(-6.*k.feather*k.mix)*f*(1.f-f)*sign;
        out.dT=oldD-weight*(oldD+(first+middle+last));
        out.dY=weight*(first*a*axis+middle*(axis+x*runY)+last*(1.f-b)*(axis+runY))+edge*(stage-old);

        T launch=weight*setup*(1.f-contact),landing=weight*contact*down;
        out.launch=launch;out.landing=landing;
        out.jet=C(9.81*k.duration)*x*wet*weight;
        out.pool=C(9.81*k.duration*k.join)*weight*(1.f-wet)*down;
        out.age=x*C(k.duration);
        out.water=weight*setup*down;
        // The channel cannot turn a landed parcel into a neighbouring
        // dry rib. Keep its stream tube through the brake, then exchange
        // lateral momentum with the returning current over the rest of
        // the pool. This support does not widen the falling sheet.
        out.steer=weight*setup*bankRelease*interior;
        T inD=C(6.*k.mix)*a*(1.f-a)*incoming*downstream;
        T outD=C(-6.*k.mix)*b*(1.f-b)*outgoing*upstream;
        out.widthT=inD+outD;
        out.widthY=0.f-(inD*a*axis+outD*(1.f-b)*(axis+runY));
        T sideD=C(-12./k.radius)*edgeGate*(1.f-edgeGate)*sign;
        T loadD=C(12.*k.mix)*start*(1.f-start)*incoming*down;
        T stillD=C(-12.*k.mix)*finish*(1.f-finish)*outgoing*setup;
        T airT=out.widthT+C(shift)*(loadD+stillD-out.widthT);
        T airY=out.widthY-C(shift)*(loadD*a*axis+stillD*(1.f-b)*(axis+runY)+out.widthY);
        T tilt=C(4.*strength)*ratio2*ratio*divisor*divisor;
        out.boostT=tilt*interior*(1.f-carry)*airT;
        out.boostY=tilt*(interior*(1.f-carry)*airY+airborne*sideD);
        out.boostAlong=tilt*interior*C(-2.*k.mix)*carry*scale*ahead*collar*collar;
        T apertureY=C(1.5*k.radius/(.042*k.Q))*(1.f-film)*chargeY/peak(T(C(1.e-14)),root);
        T riseD=C(6.*k.mix)*a*(1.f-a)*incoming*(1.f-contact);
        T fallD=C(-48.*k.mix)*slip*(1.f-slip)*outgoing*upstream;
        T footY=0.f-(riseD*a*axis+fallD*(1.f-b)*(axis+runY));
        out.dT=out.dT+(riseD+fallD)*dry*rib;
        out.dY=out.dY+footY*dry*rib+out.exposed*ribY+
                  foot*rib*((1.f-aperture)*sideD-interior*apertureY);
        out.run=run;out.speed=C(k.speed/k.run)*run;
        // Wet area times conditional release is exactly the original
        // strip charge, including a thinner film over a shallow notch.
        out.charge=charge+C(.042*k.Q/(2.*k.radius))*(root/gap-film);
        // At fixed mixing age every release strip transfers the same
        // fraction to the receiving section. Its parabolic current
        // integrates to the surveyed discharge over [-radius, radius].
        // Divide by the common wet area before projection to the bed.
        T ordinate=label*C(1./k.radius);
        T merged=C(.75*k.Q/k.radius)*peak(T(0),1.f-ordinate*ordinate);
        T filled=aperture+contact*(1.f-aperture);
        out.charge=out.charge+(merged-out.charge)*(contact/peak(T(C(1.e-14)),filled));
        T change=k.strainRate(t);
        T area=stretch*ratioY*ratioY;
        T lateral=physical*change*(1.f+biased)/stretch;
        T direction=C(2.)*clip01(.5f+physical*C(.5/k.radius))-1.f;
        out.lateral=C(-k.radius)*direction*change*(1.f+C(k.lean)*direction)/stretch;
        T from=lip+run*x;
        // Outside a free strip the discharge has already vanished.
        // Clipping the reconstruction label only affects dry margins.
        T strip=C(2.*k.radius)*clip01(.5f+label*C(.5/k.radius))-C(k.radius);
        out.handoff=k.across(from,strip)-k.across(lip,strip);
        out.radiusT=C(-k.radius)*change*(1.f+C(k.lean)*wall)*crest*crest;
        out.radiusY=C(-12.*k.lean)*loc*(1.f-loc)*loss*stretch*crest*crest;
        // The attached ledge fades across the moving outer label.
        // Transfer its pressure and both support gradients through
        // the same inverse section as the released streams.
        T attached=C(6.*k.mix)*a*(1.f-a)*incoming*bankRelease;
        T outgoingD=C(-12*k.mix)*recover*(1.f-recover)*outgoing*upstream;
        out.widthT=attached+outgoingD;
        out.widthY=0.f-(attached*a*axis+outgoingD*(1.f-b)*(axis+runY));
        T turning=out.dY*area;
        T steering=out.boostY*area;
        out.dY=turning;
        out.widthY=out.widthY*area;
        out.boostY=steering;
        // Transform both pressure derivatives and velocity by the same
        // change of coordinates, (dY/dt)|y and (dy/dY)|t.
        out.dT=out.dT+lateral*turning;
        out.widthT=out.widthT+lateral*out.widthY;
        out.boostT=out.boostT+lateral*steering;
        out.charge=out.charge*area;
        out.lip=lip;out.x=x;
    }
    out.width=C(k.mix)*upstream*bankRelease;
    return out;
}
// The last survey gauge is at sea level. The sediment-bearing flow
// crosses the submerged shelf, while the signed seabed must return
// to the actual substrate. Suppress overlapping upstream pressure
// together so a neighbouring reach cannot rebuild a ridge offshore.
template<bool material,class T,class Real,class Grid> inline void
outlet(const Survey<Real,Grid>& chart,Sample<T>& out,T bed,Vec base,T px,T py,T pz,Vec rest,T mx,T my,T mz,T edgeB){
    using C=std::conditional_t<std::is_same_v<T,double>,double,float>;
    for(bool inland:{false,true})for(uint16_t index:chart.outlets){
        const auto& r=chart.arcs[index];
        if(inland!=(r.stop<1.f||(r.dh==0.f&&r.head>0.f)))continue;
        T u=C(base.x-r.base.x)+px+C(rest.x-r.x);
        T v=C(base.y-r.base.y)+py+C(rest.y-r.y);
        T h=C(base.z-r.base.z)+pz+C(rest.z-r.z);
        T along=u*C(r.ex)+v*C(r.ey)+h*C(r.ez)-C(r.length);
        // A terminal fan opens into its basin. The neighbouring crest
        // no longer holds the lake above the true floor. On emerged
        // walls retain the underlying slope and all existing incision.
        if(inland){
            T depth=C(r.head+r.dh)-bed;
            const double half=std::max(r.r,r.r+r.dr);
            const double spread=std::max(1.35*r.r+.95*r.bank,1.35*(r.r+r.dr)+.95*(r.bank+r.db));
            const C width=C(1./(0.43*(spread-1.35*half)));
            const C approach=C(r.dh==0.f?r.length:(1.-r.stop)*r.length);
            const C rate=C(1./(8.+.29*half));
            // C1 positive part of the reservoir column. Exact above
            // and below a narrow band centred on newly emerged rock.
            const C lead=C(0.125);
            T rim=clip01(.5f+depth*C(.5/0.125));
            T level=peak(T(0),depth-lead)+lead*(rim*rim);
            // Outside the channel an inundated toe is supported on
            // submerged grains. Let that fractional cover descend one
            // shallow sill before joining the lake, leaving the full
            // hydraulic section and any exposed bedrock unchanged.
            T collar=clip01((out.margin-C(0))*C(1./2.5));
            T shelf=cubic(collar);
            T landed=clip01(depth*C(1./0.125));
            T retreat=level-(peak(T(0),depth-C(0.125))+C(0.0625)*landed*landed);
            level=level-shelf*retreat;
            T excess=out.delta-level;
            if(!above(excess))continue;
            T across=u*C(r.nx)+v*C(r.ny)+h*C(r.nz);
            T x=clip01((along+approach)*rate);
            // Keep the fill on the wetted section. Where terrain rises
            // above the outlet floor, let the greater relief steepen
            // over a proportionally wider bank before releasing it.
            T over=peak(T(0),excess);
            const C lateral=C(1.35);
            T bank=1.f/(C(0.1*half+2.5)+lateral*over);
            T y=clip01((out.margin-C(.31))*bank);
            T end=peak(T(0),along)-peak(T(0),0.f-(along+approach));
            T d=magnitude(C(.01)+end*end+across*across);
            T band=clip01((C(spread)-d)*width);
            T outer=cubic(y),extent=cubic(band),fall=cubic(x);
            // Inside flowing water the receiving plane belongs only to
            // this section. Its dry bank may extend across another,
            // higher watercourse. Bound the direct effect by the
            // surveyed hydraulic width and the bend's convex hull.
            double bias=std::max(std::abs(double(r.skew)),std::abs(double(r.skew+r.dk)));
            const C wet=C(1.48*(1.+bias)*half+.31+(r.bend?.125*r.length:0.));
            const C feather=C(1./(6.+.34*half));
            T taper=clip01(1.f+(wet-d)*feather);
            // A receiving pool can cover a low dry apron upstream of
            // a stationary gauge. Hydrostatic support rises only with
            // the measured water column and retreats before a free jet.
            const C shelfInv=C(1./(.5+.018*half));
            const C headInv=C(1./(.25+.047*half));
            T submerged=clip01((level-C(.125))*shelfInv);
            T low=clip01(C(2)-over*headInv);
            T flooded=cubic(submerged),quiet=cubic(low);
            const C bankInv=C(1./(.82+.02*half));
            T clearing=clip01((out.margin-C(.31))*bankInv),banked=cubic(clearing);
            T behind=quiet*flooded*banked,front=fall+(1.f-fall)*behind;
            T inner=cubic(taper),direct=front*inner;
            T apron=direct+(1.f-direct)*outer;
            T release=extent*apron;
            T slope=over/(over+C(1./8192.));
            T target=over*slope;
            T gain=release*slope*(2.f-slope);
            out.sill=out.sill*(1.f-gain);
            if constexpr(material){
                T radial=(0.f-6.f)*width*band*(1.f-band)*apron/d;
                radial=radial-6.f*taper*(1.f-taper)*feather*front*extent*(1.f-outer)/d;
                T axial=radial*end+6.f*x*(1.f-x)*rate*extent*(1.f-outer)*inner*(1.f-behind);
                T side=across*radial;
                T edge=6.f*y*(1.f-y)*bank*extent*(1.f-direct);
                gain=gain-target*edge*(y*lateral);
                T common=6.f*target*extent*(1.f-outer)*inner*(1.f-fall);
                T waterD=common*banked*quiet*submerged*(1.f-submerged)*shelfInv;
                gain=gain-common*banked*flooded*low*(1.f-low)*headInv;
                T edgeLoad=target*edge+common*quiet*flooded*clearing*(1.f-clearing)*bankInv+(gain-waterD)*retreat*C(6./2.5)*collar*(1.f-collar);
                rim=rim+shelf*(landed-rim);
                out.bedD=(1.f-gain)*out.bedD+gain*(out.cover-rim)+waterD*rim-edgeLoad*edgeB;
                out.dx=(1.f-gain)*out.dx-target*(axial*C(r.ex)+side*C(r.nx))-edgeLoad*mx;
                out.dy=(1.f-gain)*out.dy-target*(axial*C(r.ey)+side*C(r.ny))-edgeLoad*my;
                out.dz=(1.f-gain)*out.dz-target*(axial*C(r.ez)+side*C(r.nz))-edgeLoad*mz;
            }
            out.delta=out.delta-release*target;
            continue;
        }
        if(!above(along))continue;
        T across=u*C(r.nx)+v*C(r.ny)+h*C(r.nz);
        T d=magnitude(C(.01)+along*along+across*across);
        C half=C(r.r+r.dr),bank=C(r.bank+r.db);
        T immersed=cubic(clip01((0.f-bed)*C(2.5)));
        T start=(C(.98)+C(.26)*immersed)*half+C(.84)*immersed*bank;
        T band=C(.83)*bank+(C(.18)*half-C(.67)*bank)*immersed;
        T edge=clip01((d-start)/band),rim=1.f-cubic(edge);
        T x=clip01(along/(C(.34)*half));
        T fall=cubic(x),release=rim*fall;
        T target=out.delta+peak(T(0),bed);
        if constexpr(material){
            T radial=(0.f-6.f)*edge*(1.f-edge)*fall/(band*d);
            T axial=radial*along+6.f*x*(1.f-x)*rim/(C(.34)*half);
            T side=radial*across;
            T a=clip01((0.f-bed)*C(2.5));
            T immersionD=(0.f-15.f*a)*(1.f-a);
            T change=(C(.26)*half+C(.84)*bank+edge*(C(.18)*half-C(.67)*bank))*immersionD;
            T releaseD=6.f*edge*(1.f-edge)*fall*change/band;
            T active;
            if constexpr(std::is_same_v<T,F>)active=mask(1.f,bed>0.f);
            else active=bed>0?C(1.):C(0.);
            T covered=cubic(clip01(1.f+bed/C(.12)));
            out.bedD=(1.f-release)*out.bedD-releaseD*target+release*(covered-active);
            out.dx=(1.f-release)*out.dx-target*(axial*C(r.ex)+side*C(r.nx));
            out.dy=(1.f-release)*out.dy-target*(axial*C(r.ey)+side*C(r.ny));
            out.dz=(1.f-release)*out.dz-target*(axial*C(r.ez)+side*C(r.nz));
        }
        out.delta=out.delta-release*target;
        out.sill=out.sill*(1.f-release);
        out.cover=out.cover+release*(cubic(clip01(1.f+bed/C(.12)))-out.cover);
        out.wet=out.wet*(1.f-rim*cubic(clip01(along/(C(.82)*half))));
    }
}
template<bool material,class T,bool profile=false,class Real,class Grid> __attribute__((noinline)) inline Sample<T>
sample(const Survey<Real,Grid>& chart,const Bin& bin,T bed,Vec base,T px,T py,T pz,Vec rest={},T* lip=nullptr){
    using C=std::conditional_t<std::is_same_v<T,double>,double,float>;
    static_assert(sizeof(Real)>=sizeof(C));
    T sum=0,z=0,cover=0,wet=0,flow=0,fx=0,fy=0,fz=0,sediment=0,margin=1.e6f,carrier=0;
    T free=0,opening=0,steer=0,air=0,blocked=0;
    T dx=0,dy=0,dz=0,wx=0,wy=0,wz=0,aperture=0,shoulder=0,sill=0;
    T cx=0,cy=0,cz=0,sx=0,sy=0,sz=0,mx=0,my=0,mz=0;
    T bx=0,by=0,bz=0,section=0;
    T totalB=0,massB=0,coverB=0,sillB=0,edgeB=0;
    T immersed=0,impulse=0,inundation=0,sorted=0;
    T jet=0,plunge=0,ox=0,oy=0,oz=0,filmDischarge=0,filmTransit=0;
    for(uint16_t index:bin){
        const auto& r=chart.arcs[index];
        T u=C(base.x-r.base.x)+px+C(rest.x-r.x);
        T v=C(base.y-r.base.y)+py+C(rest.y-r.y);
        T h=C(base.z-r.base.z)+pz+C(rest.z-r.z);
        T station=u*C(r.ex)+v*C(r.ey)+h*C(r.ez);
        T t=clip01(station*C(r.inv)),along=station-t*C(r.length);
        T gate;
        if constexpr(material){
            if constexpr(std::is_same_v<T,F>)gate=mask(C(r.inv),(t>0.f)&(t<1.f));
            else gate=t>0&&t<1?C(r.inv):C(0);
        }
        // The clipped station joins a constant cap. Over 50 mm
        // inside each end, u³(6 - 8u + 3u²) matches the value and two
        // derivatives at both ends. Test a slightly wider interval so
        // roundoff cannot make this branch depend on other lanes.
        T nearEnd=0.f-peak(0.f-t,t-1.f);
        if(above(nearEnd*(C(0.06400000*r.inv)-nearEnd))){
            C rate=C(std::max(2.,20.*r.length));
            T startRamp=clip01(1.f-t*rate),endRamp=clip01(1.f-(1.f-t)*rate);
            T rim=startRamp+endRamp;
            T shift=(1.f-t)*endRamp-t*startRamp;
            t=t+shift*(rim*rim*(4.f-3.f*rim));
            if constexpr(material){
                T pass=1.f-rim;
                gate=C(r.inv)*pass*pass*(1.f+rim*(2.f+15.f*rim));
            }
        }
        T across=u*C(r.nx)+v*C(r.ny)+h*C(r.nz);
        // Shear the section along the measured bed. Positions and
        // controls remain in the gauge frame, including at a cube seam.
        T yaw=0;
        if(r.bend){
            const auto& g=chart.curves[r.bend-1];
            T s=t*(1.f-t);
            T bow=(1.f-t)*C(g.left)-t*C(g.right)+4.f*s*(C(g.sweep)+C(g.turn)*(2.f*t-1.f));
            across=across-s*bow;
            if constexpr(material)
                yaw=(1.f-2.f*t)*bow+s*(C(-g.left-g.right)+4.f*(C(g.sweep)*(1.f-2.f*t)+C(g.turn)*(6.f*s-1.f)));
        }
        T d2=along*along+across*across;
        if(!above(C(r.reach2)-d2))continue;
        T half=C(r.r)+t*C(r.dr),bank=C(r.bank)+t*C(r.db);
        T angle=clip01(.5f+2.f*across/half),axis=2.f*cubic(angle)-1.f;
        T skew=C(r.skew)+t*C(r.dk),centre=half*(1.f+axis*skew);
        // A narrowed section compresses back toward the nominal
        // width. Its final radius can exceed 1.48 times the biased
        // centre on the inner bank. The receiver is pointwise.
        T reach=peak(half,C(1.48)*centre)+bank;
        if(!above(reach*reach-d2))continue;
        T altitude=C(r.head)+(t+C(r.steep)*(cubic(t)-t))*C(r.dh);
        Curtain<T> sheet{};
        T heightD=0;
        if constexpr(material)heightD=C(r.dh)*(1.f+C(r.steep)*(6.f*t*(1.f-t)-1.f));
        T stageT=t,stageD=1.f;
        if(r.stop<1.f){
            // Return to the receiving plane and its zero dry apron
            // at the measured shoreline. Keep the final submerged
            // part of the current in the same surveyed bend.
            T phase=clip01(t*C(1./r.stop));
            stageT=cubic(phase);
            altitude=C(r.head)+stageT*C(r.dh);
            if constexpr(material){
                stageD=C(6./r.stop)*phase*(1.f-phase);
                heightD=stageD*C(r.dh);
            }
        }
        if(r.spill){
            sheet=overfall<material>(chart.spills[r.spill-1],t,across,T(C(r.head)),altitude,heightD,along);
            altitude=sheet.stage;
            free=peak(free,sheet.free);
            opening=peak(opening,sheet.free-sheet.exposed);
            if constexpr(material)heightD=sheet.dT;
        }
        T rise=altitude-bed;
        T scale=4.f+C(.12)*half;
        T norm=scale+peak(rise,0.f-rise);
        // Separate the broad grade correction from local variations
        // in bedrock. A buried shelf can still shelter a cut bank.
        // Subtract the receiver datum before interpolating the
        // small change in rock height along the surveyed reach.
        T shelf=(C(r.rock)-bed)+t*C(r.drift);
        T toe=C(1.7)+C(.038)*half;
        T divisor=toe+peak(shelf,0.f-shelf);
        T gain=C(.19)*rise/norm+C(.29)*shelf/divisor;
        T spread=centre*(1.f+gain)-half;
        T throat=half*C(.42);
        T squeeze=throat/(throat+peak(T(0),0.f-spread));
        T radius=half+spread*squeeze;
        // Water enters through a finite spring aperture. The first
        // reach widens as the bed begins to carry its full discharge.
        // Finish the handoff within this link and keep the pressure
        // support, endpoint and section at the next gauge unchanged.
        T vent=1.f,release=1.f,ventD=0.f;
        if(r.source){
            double run=std::min(.78*r.length,12.+13.*r.r);
            C scale=C(1./run);
            T x=clip01(station*scale);
            release=cubic(x);
            // A lake outlet retains its full section. On a short
            // release bound the lateral expansion per metre of run.
            C initial=C(r.edge>0.?std::clamp(.68/r.r,std::max(.34,1.-.07*run/r.r),1.):1.);
            vent=initial+(1.f-initial)*release;
            ventD=radius*(1.f-initial)*6.f*x*(1.f-x)*scale;
            radius=radius*vent;
        }
        T bankAdjust=0;
        if(r.spill){
            bankAdjust=sheet.radius-radius;
            radius=radius+sheet.width*bankAdjust;
        }
        T d=magnitude(C(.01)+d2),side=d-radius;
        T room=peak(T(0),side);
        T lip=room*room/(12.f+room);
        T terrace=C(r.edge)+stageT*C(r.de);
        T ledge=C(.205)*terrace*lip;
        T delta=altitude+ledge-bed;
        T slope=clip01(side/bank);
        T own=1.f-cubic(slope);
        T transfer=6.f+C(.34)*half;
        T part=clip01(C(.6)-side/transfer);
        T pressure=C(.13)+C(.87)*cubic(part);
        // Pressure follows the distance to the finite segment. Inside
        // one survey cell the nearest section dominates. Farther away,
        // inverse-square sharing lets adjacent banks meet continuously
        // even where a long cut extends past a short dry shoulder.
        constexpr C cell=C(1./(span*span));
        T den=1.f/(C(.01)+d2),factor=own*pressure*den;
        T support=1.f+d2*cell,w=factor*factor*support;
        const T inherited=w;
        if(r.spill){
            w=w*sheet.boost;
            air=air+(w*w)*sheet.airborne;
            blocked=blocked+(w*w)*sheet.exposed;
        }
        sum=sum+w;z=z+w*own*delta;cover=cover+w*own;
        if constexpr(profile){aperture=aperture+w*radius;shoulder=shoulder+w*bank;}
        sill=sill+w*own*ledge;
        const T prior=margin;
        // A neighbouring lane can admit an arc whose bank ends
        // before this sample. Its margin has no authority here.
        if constexpr(std::is_same_v<T,F>)margin=sel(own>0.f,lo(margin,side),margin);
        else if(own>0.f)margin=std::min(margin,side);
        wet=peak(wet,cubic(clip01((C(.31)-side)*(C(1.)/C(.62)))));
        if constexpr(material){
            T travel=along*C(1./(12.+.44*r.length));
            // Velocity has to turn with the local channel. A kernel
            // proportional to the whole wetted width can exchange
            // momentum between opposed arms of a hairpin.
            T shearArea=C(.16)*radius*radius;
            T spread2;
            if constexpr(std::is_same_v<T,F>)spread2=lo(shearArea,2.56f);
            else spread2=std::min(shearArea,T(2.56));
            T core=C(.16)+spread2;
            T force=own*pressure/(1.f+travel*travel);
            T advect=force*force/(core*core+d2*d2);
            if(r.spill)advect=advect*sheet.boost;
            T fraction=across/radius;
            T shear=C(1.2)-C(.6)*clip01(fraction*fraction);
            T speed=(C(r.velocity)+t*C(r.dv))*shear;
            if(r.source)speed=speed*(release/vent);
            if(r.spill){
                const auto& k=chart.spills[r.spill-1];
                speed=speed+sheet.launch*(sheet.speed-speed)+sheet.landing*(C(k.pool)*shear-speed);
            }
            T inflow=advect*speed;
            // The transverse surface drift takes floating material
            // off the shallow outer shelf. Neither the bend shear nor
            // this lateral component changes through-section discharge.
            flow=flow+advect;
            T outward=advect/d,normal=outward*across,end=outward*(C(1)*along);
            section=section+advect*radius;carrier=carrier+inflow;
            bx=bx+(normal*C(r.nx)+end*C(r.ex));
            by=by+(normal*C(r.ny)+end*C(r.ey));
            bz=bz+(normal*C(r.nz)+end*C(r.ez));
            T bankDrift=cubic(clip01((peak(fraction,0.f-fraction)-C(.26))*C(1./.67)));
            T sign=2.f*clip01(.5f+2.f*fraction)-1.f;
            T turn=yaw*C(r.inv)-C(0.14)*sign*bankDrift;
            if(r.spill){
                turn=turn+sheet.steer*((yaw+sheet.lateral)*C(r.inv)-turn);
                steer=peak(steer,sheet.steer);
            }
            fx=fx+inflow*(C(r.ex)+turn*C(r.nx));
            fy=fy+inflow*(C(r.ey)+turn*C(r.ny));
            fz=fz+inflow*(C(r.ez)+turn*C(r.nz));
            sediment=sediment+advect*(C(r.silt)+t*C(r.ds));
            // The solved section speed U(s)=1.2-.6s² has unit mean
            // over s∈[-1,1]. A half-elliptic bed H sqrt(1-s²) shares
            // this profile. Its flux integral is 21π/80 times the
            // section area, hence H = 80 Q / (21π W U).
            T edge=clip01((r.source?d2:across*across)/(radius*radius));
            T span=C(r.depth)+t*C(r.dDepth);
            T cross=C(1.2126090902239645)*magnitude(1.f-edge);
            // Changes to width in the surveyed bank leave the same
            // water passing the section. A source velocity already
            // carries its own widening correction.
            T depth=span*cross*(half*vent/radius);
            if(r.spill){
                const auto& k=chart.spills[r.spill-1];
                // The B-spline strip carries the same discharge from
                // release through immersion, independent of jet speed.
                T charge=sheet.charge;
                T throat=charge/sheet.speed;
                T basin=charge/(C(k.pool)*shear);
                depth=depth+sheet.launch*(throat-depth)+sheet.landing*(basin-depth);
                T present=advect*sheet.water;
                T volume=sheet.water*charge;
                filmDischarge=filmDischarge+volume;
                filmTransit=filmTransit+volume*sheet.age;
                jet=jet+advect*sheet.jet;
                plunge=plunge+advect*sheet.pool*cubic(clip01(1.f-edge));
                // Fixed-radius standoff, including a bent centreline.
                T launch=sheet.lip,now=launch+sheet.run*sheet.x;
                T along=present*(now-launch)*C(r.length),offset=present*sheet.handoff;
                if(r.bend){
                    const auto& b=chart.curves[r.bend-1];
                    auto lateral=[&](T v){
                        T s=v*(1.f-v);
                        return s*((1.f-v)*C(b.left)-v*C(b.right)+4.f*s*(C(b.sweep)+C(b.turn)*(2.f*v-1.f)));
                    };
                    offset=offset+present*(lateral(now)-lateral(launch));
                }
                ox=ox+along*C(r.ex)+offset*C(r.nx);
                oy=oy+along*C(r.ey)+offset*C(r.ny);
                oz=oz+along*C(r.ez)+offset*C(r.nz);
            }
            immersed=immersed+advect*depth;
            // Advect a finite column of contracting water into the
            // plunge pool. Lateral velocities and the bend move its
            // toe off the gauge line. No cutting or contact changes.
            T downstream=(C(.78)+C(.29)*(shear-C(1)))*C(r.length);
            T range=C(2.)+C(3.2)*span+C(.119*r.length);
            T dist=(station-downstream)/range;
            T backwater=peak(T(0),0.f-dist);
            T releaseBand=1.f/(1.f+C(.36)*dist*dist+C(3.04)*backwater*backwater);
            impulse=impulse+advect*releaseBand*C(r.steep);
            // Integrate the part of this bank wetted by recurring
            // changes in stage. The runoff height scales with depth.
            // Kinetic setup, bed resistance and local bank elevation
            // determine which zone receives fine or coarse sediment.
            T kinetic=speed*speed*C(.5/9.81);
            T energy=span+C(.44)*kinetic;
            // The outside cut bank confines the flood. Positive
            // widening over the buried bedrock permits accretion
            // over a broader, lower point bar on the opposite side.
            T bench=clip01(C(.51)+C(1.37)*gain+C(2.21)*axis*skew);
            T stage=C(.132)+(C(.11)+C(.397)*bench)*energy/(1.f+C(.108)*energy);
            T zone=stage/(stage+ledge+C(.032)*room);
            T collar=cubic(clip01(C(2.61)*zone-C(.533)));
            // A reach inside a reservoir has no raised bar. Also fade
            // where the section merges into the passive ocean shelf.
            T active=advect*collar*terrace*(C(.39)+C(.61)*bench);
            T fine=C(r.silt)+t*C(r.ds);
            T retained=(C(.14)+fine)/(C(.28)+fine+C(.12)*kinetic);
            inundation=inundation+active;
            sorted=sorted+active*retained;
            T radial=1.f/d;
            T lipD=C(.205)*room*(24.f+room)/((12.f+room)*(12.f+room));
            T ownD=(0.f-6.f*slope)*(1.f-slope)/bank;
            T pressureD=(0.f-C(.87*6)*part)*(1.f-part)/transfer;
            T reliefD=C(.19)*(scale*heightD-C(.12*r.dr)*rise)/(norm*norm)+
                      C(.29)*(toe*C(r.drift)-C(.038*r.dr)*shelf)/(divisor*divisor);
            auto direction=[&](C e,C n,T& total,T& mass,T& coverage,T& raised,T& edgeD){
                T dt=e*gate,transverse=n;
                if(r.bend)transverse=transverse-yaw*dt;
                T dd=(along*e+across*transverse)*radial;
                T bend=24.f*angle*(1.f-angle)*skew*(transverse-(across/half)*C(r.dr)*dt);
                T centreD=(C(r.dr)*(1.f+axis*skew)+half*axis*C(r.dk))*dt+bend;
                T halfD=C(r.dr)*dt;
                T spreadD=centreD*(1.f+gain)+centre*reliefD*dt-halfD;
                if(r.spill)spreadD=spreadD+centre*C(.19)*scale*sheet.dY*transverse/(norm*norm);
                T squeezeD=squeeze*(squeeze*spreadD+spread*(1.f-squeeze)*halfD/half);
                T sideD=dd-halfD-squeezeD;
                if(r.source)sideD=dd-vent*(halfD+squeezeD)-ventD*e;
                if(r.spill)sideD=sideD+sheet.width*(halfD+squeezeD-sheet.radiusT*dt-sheet.radiusY*transverse)-
                    bankAdjust*(sheet.widthT*dt+sheet.widthY*transverse);
                T change=ownD*(sideD-slope*C(r.db)*dt);
                T weightD=pressureD*(sideD-side*C(.34*r.dr)*dt/transfer);
                T df=(change*pressure+own*weightD-2.f*factor*d*dd)*den;
                T dw=2.f*factor*(df*support+factor*cell*d*dd);
                if(r.spill)dw=dw*sheet.boost+inherited*(sheet.boostT*dt+sheet.boostY*transverse+sheet.boostAlong*(e-C(r.length)*dt));
                T local=dw*own+w*change;
                total=total+local*delta+w*own*((heightD+C(.205)*stageD*C(r.de)*lip)*dt+terrace*lipD*sideD);
                if(r.spill)total=total+w*own*sheet.dY*transverse;
                coverage=coverage+local;
                raised=raised+local*ledge+w*own*(C(.205)*stageD*C(r.de)*lip*dt+terrace*lipD*sideD);
                if constexpr(std::is_same_v<T,F>)edgeD=sel((own>0.f)&(side<prior),sideD,edgeD);
                else if(own>0.f&&side<prior)edgeD=sideD;
                mass=mass+dw;
            };
            // The held-bed partials above describe movement on the
            // section. The measured bank also moves when the rock does.
            T bedGain=C(.19)*scale/(norm*norm)+C(.29)*toe/(divisor*divisor);
            T sideB=centre*vent*squeeze*squeeze*bedGain;
            if(r.spill)sideB=sideB*(1.f-sheet.width);
            T changeB=ownD*sideB;
            T dfB=(changeB*pressure+own*pressureD*sideB)*den;
            T dwB=2.f*factor*dfB*support;
            if(r.spill)dwB=dwB*sheet.boost;
            T localB=dwB*own+w*changeB;
            T bankB=w*own*terrace*lipD*sideB;
            totalB=totalB+localB*delta+bankB;
            coverB=coverB+localB;
            sillB=sillB+localB*ledge+bankB;
            massB=massB+dwB;
            if constexpr(std::is_same_v<T,F>)edgeB=sel((own>0.f)&(side<prior),sideB,edgeB);
            else if(own>0.f&&side<prior)edgeB=sideB;
            direction(C(r.ex),C(r.nx),dx,wx,cx,sx,mx);direction(C(r.ey),C(r.ny),dy,wy,cy,sy,my);
            direction(C(r.ez),C(r.nz),dz,wz,cz,sz,mz);
        }
    }
    Sample<T> out;
    T gain=1.f/(sum+C(1.e-32));
    // A neighbouring dry terrace can share support but cannot raise
    // the current that flows past it. Resolve the common water stage
    // before recovering the dry relief outside the wetted section.
    constexpr C collar=C(1./8.);
    T f=clip01(1.f-collar*margin),share=C(1)*cubic(f),dry=1.f-share;
    T full=z*gain,axisGain=1.f/(cover+C(1.e-32)),stage=(z-sill)*axisGain;
    out.delta=dry*full+share*stage;out.cover=dry*(cover*gain)+share;out.wet=wet*(1.f-free)+opening;
    // The dry slots between jets follow the same strip until impact.
    // In a resolved airborne reach a neighbouring cap must not refill
    // them. Restore the full union at a shared bend or mixing pool.
    if(above(air)){
        T purity=air*gain*gain;
        T authority=cubic(clip01((purity-C(.9))*C(1./.09)));
        T exposed=blocked/(air+C(1.e-32));
        T film=wet*(1.f-free)+free*(1.f-exposed);
        out.wet=out.wet+authority*(film-out.wet);
    }
    out.sill=dry*(sill*gain);out.margin=margin;
    if constexpr(profile){out.radius=aperture*gain;out.wall=shoulder*gain;}
    if constexpr(material){
        T mix=1.f/(flow+C(1.e-32));
        out.fx=fx*mix;out.fy=fy*mix;out.fz=fz*mix;
        out.section=section*mix;out.bx=bx*mix;out.by=by*mix;out.bz=bz*mix;
        // A weighted pair of differently oriented strips can carry
        // material out of their common bank on a tight bend. Use the
        // radial moment of the wetted section as the no-escape normal.
        // Leave the central through-flow and all stationary pools intact.
        const T width=peak(T(C(.125)),out.section);
        const T edge=0.f-peak(T(C(-10)),C(-.60)*width);
        const T run=0.f-peak(C(-9)-C(.20)*width,C(-.75)*width);
        // A ballistically released strip no longer feels hydraulic
        // steering from its banks until it enters the receiving pool.
        T reach=(1.f-peak(free,steer))*cubic(clip01(1.f+margin/run));
        if(above(reach)){
            T inv=1.f/magnitude(C(1.e-28)+out.bx*out.bx+out.by*out.by+out.bz*out.bz);
            T along=(out.fx*out.bx+out.fy*out.by+out.fz*out.bz)*inv;
            T returnFlow=C(0.17)+C(0.52)*cubic(clip01(1.f+margin/edge));
            T reject=reach*peak(T(0),along+returnFlow*(carrier*mix))*inv;
            out.fx=out.fx-reject*out.bx;out.fy=out.fy-reject*out.by;out.fz=out.fz-reject*out.bz;
        }
        out.sediment=sediment*mix;
        out.jet=jet*mix;out.plunge=plunge*mix;
        out.ox=ox*mix;out.oy=oy*mix;out.oz=oz*mix;
        out.filmDischarge=filmDischarge;out.filmTransit=filmTransit;
        out.immersed=immersed*mix;out.impulse=impulse*mix;
        out.inundation=inundation*mix;out.sorted=sorted*mix;
        T edgeD=C(-6)*collar*f*(1.f-f)*(stage-full);
        auto gradient=[&](T u,T v,T c,T s,T m){
            return dry*((u-v*full)*gain)+share*((u-s-stage*c)*axisGain)+edgeD*m;
        };
        out.bedD=gradient(totalB,massB,coverB,sillB,edgeB);
        if constexpr(!profile)if(lip){
            lip[0]=mx;lip[1]=my;lip[2]=mz;lip[3]=edgeB;
        }
        out.dx=gradient(dx,wx,cx,sx,mx);out.dy=gradient(dy,wy,cy,sy,my);out.dz=gradient(dz,wz,cz,sz,mz);
    }
    if(!chart.outlets.empty())outlet<material>(chart,out,bed,base,px,py,pz,rest,mx,my,mz,edgeB);
    return out;
}
inline Sample<double> terrain(int f,int x,int y,double bed,const Node& n){
    fold(f,x,y);
    Key k{f,int(std::floor(x/double(side))),int(std::floor(y/double(side)))};
    const auto& c=window(k);
    if(c.arcs.empty())return {};
    double v[]={n.x,n.y,n.z};
    double a=project(v[(f/2+1)%3],v[f/2])-k.i*width;
    double b=project(v[(f/2+2)%3],v[f/2])-k.j*width;
    auto bin=c.bins.at(float(a),float(b));
    if(bin.first==bin.last)return {};
    return sample<false>(c,bin,bed-sea,Vec{},n.x,n.y,n.z);
}
}
