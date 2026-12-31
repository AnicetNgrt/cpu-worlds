#pragma once
#include "parts.hpp"
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <stdexcept>
#include <vector>
#include <unordered_map>
#include "fieldspec.hpp"

// Solved mountain ranges. Uplift, rivers, ice, slope failure (or, without
// air, faults and impacts) were solved beforehand on the planet's own land.
// The file holds the difference between that solution and the land, as
// coefficients of a uniform cubic B-spline and their successive means.
// The footprint of a ray alone selects the mean, so a mountain has one
// shape from orbit to the foot. No camera, distance or time enters here.
// Outside a range and without PERI_RANGES nothing changes at all.
namespace peri::ranges {
constexpr uint32_t ICED=2;      // land cut by ice
struct Range {
    int body=-1,n=0,levels=0,start[14]{};
    double cell=0,quant=0,c[3]{},e[3]{},f[3]{},half=0,cosine=0;
    float beds=0;
    uint32_t kind=0;                       // word 27: 0 mountains, 1 canyon country
    const int16_t* data=nullptr;
};
struct Map {
    // The file is mapped read only: all processes share its pages, and only the squares somebody looks at are in memory.
    // Never write into a file in use; a new version gets a new name.
    static const uint32_t* open(const char* path,size_t& bytes){
        const int f=::open(path,O_RDONLY|O_CLOEXEC);
        struct stat st{};
        if(f<0||::fstat(f,&st)||st.st_size<64||st.st_size%4){if(f>=0)::close(f);throw std::runtime_error("PERI_RANGES not readable");}
        bytes=size_t(st.st_size);
        // One zero page behind the file: a gather of the last coefficient reads two bytes more.
        const size_t page=size_t(::sysconf(_SC_PAGESIZE)),room=(bytes+page-1)/page*page+page;
        void* at=::mmap(nullptr,room,PROT_READ,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
        if(at==MAP_FAILED||::mmap(at,bytes,PROT_READ,MAP_SHARED|MAP_FIXED,f,0)==MAP_FAILED){::close(f);throw std::runtime_error("PERI_RANGES cannot be mapped");}
        ::close(f);
        return static_cast<const uint32_t*>(at);
    }
    std::vector<Range> list;
    explicit Map(const char* path){
        if(!path||!*path)return;
        size_t bytes=0;
        const uint32_t* h=open(path,bytes);
        const size_t size=bytes/4;
        if(h[0]!=0x31474e52u||h[1]!=1||h[2]<1||h[2]>65535u||size<16+size_t(h[2])*32)throw std::runtime_error("PERI_RANGES schema mismatch");
        // The whole sum reads every page: only for the check before a release, PERI_RANGES_CHECK=1.
        if(const char* q=std::getenv("PERI_RANGES_CHECK");q&&*q=='1'){
            uint32_t sum=0x811c9dc5u;
            for(size_t i=4;i<size;i++)sum=(sum^h[i])*0x01000193u;
            if(h[3]!=sum)throw std::runtime_error("PERI_RANGES data mismatch");
        }
        // One record: 32 words, then its levels. n and body and offset are integers, the rest doubles.
        for(uint32_t k=0;k<h[2];k++){
            const uint32_t* r=h+16+size_t(k)*32;
            Range q;
            q.body=int(r[0]);q.n=int(r[1]);q.levels=int(r[2]);
            const size_t at=r[3];
            double d[11];
            std::memcpy(d,r+4,sizeof d);
            q.cell=d[0];q.quant=d[1];
            for(int j=0;j<3;j++){q.c[j]=d[2+j];q.e[j]=d[5+j];q.f[j]=d[8+j];}
            if(q.n<64||q.n>8192||q.levels<1||q.levels>13||(q.n>>(q.levels-1))<4)throw std::runtime_error("PERI_RANGES bad record");
            size_t used=0;
            for(int l=0;l<q.levels;l++){q.start[l]=int(used);used+=size_t(q.n>>l)*size_t(q.n>>l);}
            if(at<16+size_t(h[2])*32||at+(used+1)/2>size)throw std::runtime_error("PERI_RANGES short data");
            q.data=reinterpret_cast<const int16_t*>(h+at);
            q.half=.5*q.n*q.cell;
            std::memcpy(&q.beds,r+26,4);q.kind=r[27];
            if(!(q.beds>=0.f&&q.beds<=1.f))throw std::runtime_error("PERI_RANGES bad beds");
            if(q.body==0&&q.kind!=ICED)q.beds=0.f;      // the walls of all other land are the work of rock-walls.hpp
            list.push_back(q);
        }
    }
};
inline const Map active(std::getenv("PERI_RANGES"));
inline bool enabled(){return !active.list.empty();}

// Spatial lookup for solved topographies. Files define supports, not visibility.
// For equal radii R on the forward hemisphere the chord to R*c is at most
// sqrt(2)*hypot(u,v). Each contributing sample therefore falls within
// 2*half of R*c. The halo also covers a whole local packet, the support edge
// used by covers(), and rounding of unit vectors at the largest body.
// The places of a packet from a planet's middle: lanes 0 to 7 and 8 to 15.
struct Places {
    __m512d x[2],y[2],z[2];
    Places(const double* centre,V p){
        const auto put=[](__m512d* to,double c,F v){
            to[0]=_mm512_set1_pd(c)+_mm512_cvtps_pd(_mm512_castps512_ps256(v.v));to[1]=_mm512_set1_pd(c)+_mm512_cvtps_pd(_mm512_extractf32x8_ps(v.v,1));};
        put(x,centre[0],p.x);put(y,centre[1],p.y);put(z,centre[2],p.z);
    }
    __m512d along(int h,const double* a)const{return x[h]*_mm512_set1_pd(a[0])+y[h]*_mm512_set1_pd(a[1])+z[h]*_mm512_set1_pd(a[2]);}
};
struct Directory {
    using Row=uint32_t;
    using Rows=std::vector<Row>;
    static constexpr int bodies=int(sizeof(geo::planets)/sizeof(geo::planets[0]));
    static constexpr double step=131072.,halo=49152.,local=32768.;
    struct Entry {
        Rows all;
        std::unordered_map<uint64_t,Rows> cells;
        bool scan=false;
    };
    Entry charts[bodies];
    Rows none;
    static uint64_t key(int i,int j,int k){
        return (uint64_t(i+1048576)<<42)|(uint64_t(j+1048576)<<21)|uint64_t(k+1048576);
    }
    static int bin(double x){return int(std::floor(x/step));}
    static double radius(int body){return geo::planets[body][0]*1.e6;}
    static double dp(const double* a,const double* b){
        return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
    }
    IN_FRAME Directory()
#ifdef PART_FRAME
    {

        for(size_t i=0;i<active.list.size();++i){
            const auto& q=active.list[i];
            if(q.body<0||q.body>=bodies||!(q.cell>0&&q.quant>0&&q.half<1.e8&&q.quant<1.e6))
                throw std::runtime_error("PERI_RANGES invalid world or units");
            for(const auto a:{q.c,q.e,q.f})if(!(std::abs(dp(a,a)-1.)<2.e-6))
                throw std::runtime_error("PERI_RANGES invalid axis");
            if(!(std::abs(dp(q.c,q.e))<2.e-6&&std::abs(dp(q.c,q.f))<2.e-6&&std::abs(dp(q.f,q.e))<2.e-6))
                throw std::runtime_error("PERI_RANGES invalid basis");
            Entry& v=charts[q.body];
            v.all.push_back(Row(i));
            if(v.scan)continue;
            const double R=radius(q.body),span=2.*q.half+halo+256.;
            int a[3],b[3];size_t bins=1;
            for(int k=0;k<3;++k){
                a[k]=bin(q.c[k]*R-span);
                b[k]=bin(q.c[k]*R+span);
                bins*=size_t(b[k]-a[k]+1);
            }
            // Unusually large records use the full list instead of replicating
            // them into millions of cells. No record can be silently dropped.
            if(bins>512){v.scan=true;v.cells.clear();continue;}
            for(int x=a[0];x<=b[0];++x)for(int y=a[1];y<=b[1];++y)for(int z=a[2];z<=b[2];++z)
                v.cells[key(x,y,z)].push_back(Row(i));
        }
    }
#else
    ;
#endif
    const Rows& find(int body,double x,double y,double z,double reach=0.)const{
        if(body<0||body>=bodies)return none;
        const Entry& v=charts[body];
        if(v.all.empty())return none;
        const double r=radius(body),s=x*x+y*y+z*z,pad=halo-2.*std::abs(reach);
        if(v.scan||!(pad>=0.&&s<=(r+pad)*(r+pad)&&s>=(r-pad)*(r-pad)))return v.all;
        auto at=v.cells.find(key(bin(x),bin(y),bin(z)));
        return at==v.cells.end()?none:at->second;
    }
    // The lists of 16 places, each once: find() with reach 0 for all of them, but a cell that several share is looked up one time.
    struct Set {const Row* it;const Row* end;};
    int find(int body,const Places& at,Set* sets)const{
        if(body<0||body>=bodies||charts[body].all.empty())return 0;
        const Entry& v=charts[body];int size=0;
        const auto take=[&](const Rows& list){if(!list.empty())sets[size++]={list.data(),list.data()+list.size()};};
        const double r=radius(body);const __m512d low=_mm512_set1_pd((r-halo)*(r-halo)),high=_mm512_set1_pd((r+halo)*(r+halo));
        unsigned near=0;alignas(64) uint64_t cell[16];
        if(!v.scan)for(int h=0;h<2;++h){
            const __m512d s=at.x[h]*at.x[h]+at.y[h]*at.y[h]+at.z[h]*at.z[h];
            near|=unsigned(_mm512_cmp_pd_mask(s,high,_CMP_LE_OQ)&_mm512_cmp_pd_mask(s,low,_CMP_GE_OQ))<<8*h;
            const auto bins=[](__m512d x){return _mm512_add_epi64(_mm512_cvttpd_epi64(_mm512_floor_pd(x/_mm512_set1_pd(step))),_mm512_set1_epi64(1048576));};
            _mm512_store_si512(cell+8*h,_mm512_or_si512(_mm512_or_si512(_mm512_slli_epi64(bins(at.x[h]),42),_mm512_slli_epi64(bins(at.y[h]),21)),bins(at.z[h])));
        }
        if(near!=0xffff)take(v.all);
        while(near){
            const __m512i k=_mm512_set1_epi64(int64_t(cell[__builtin_ctz(near)]));
            near&=~(unsigned(_mm512_cmpeq_epi64_mask(_mm512_load_si512(cell),k))|unsigned(_mm512_cmpeq_epi64_mask(_mm512_load_si512(cell+8),k))<<8);
            const auto found=v.cells.find(uint64_t(_mm_cvtsi128_si64(_mm512_castsi512_si128(k))));
            if(found!=v.cells.end())take(found->second);
        }
        return size;
    }
};
inline const Directory& directory(){
    static const Directory index;
    return index;
}
template<class Fn> inline bool seek(int body,double x,double y,double z,double reach,const Fn& visit){
    for(const auto k:directory().find(body,x,y,z,reach))if(visit(active.list[k]))return true;
    return false;
}


inline void weights(double t,double* w){
    double s=1-t;
    w[0]=s*s*s/6;w[3]=t*t*t/6;w[1]=(4-6*t*t+3*t*t*t)/6;w[2]=1-w[0]-w[1]-w[3];
}
// Beds of the rock. Hard beds stand as steps on steep ground, soft ones lie
// back between them. The height is bent along folded surfaces h+fold=const:
// h -> h+sum A wave((h+fold)/L), always rising with h, so no wall overhangs.
// A bed thinner than the footprint ends in its mean, which is zero.
constexpr int BEDS=3,FOLDS=3;
constexpr float BED[BEDS]={140.f,46.f,16.f},RISE[BEDS]={.080f,.055f,.040f},DIP=.21f;
constexpr float FOLD[FOLDS]={160.f,30.f,5.f},FU[FOLDS]={1.f/9100,-1.f/2900,1.f/410},FV[FOLDS]={1.f/23000,1.f/2300,1.f/330};
constexpr float SU[2]={1.f/1900,-1.f/640},SV[2]={1.f/2700,1.f/810};
template<class T> inline T bow(T t){T x=2.f*t-1.f;return (x*x*x-x)*2.598f;}                  // one period, continuous slope, from -1 to 1
template<class T> inline T bend(T t){T x=2.f*t-1.f;return (x*x*3.f-1.f)*5.196f;}
template<class T> inline T gate(T g2){T t=(g2-.05f)*(1.f/.20f);if constexpr(sizeof(T)==8)t=std::min(1.,std::max(0.,t));else t=sat(t);return t*t*(3.f-2.f*t);}
inline double part(double x){return x-std::floor(x);}
// Joints of the rock. Granite breaks along steep, nearly parallel families of cracks: the blocks between two cracks stand out or lie back, the cracks
// open into chimneys. push() is how far the face stands before (+) or behind (-) the solved wall, metres across the wall; the height follows with the
// slope of the wall there. Every block is broken again into tiers: where the upper one lies back, a ledge is left. Meadows, valley floors and tops keep their height. Six families: wide ones make buttresses, narrow ones corners and edges.
// Only land cut by ice (kind 2) and only with PERI_RANGES_JOINTS=1; picture and contact use the same rule.
constexpr int JOINTS=8;
constexpr float SPAN[JOINTS]={430.f,310.f,163.f,118.f,57.f,41.f,23.f,12.5f},STAND[JOINTS]={34.f,24.f,14.f,10.f,3.4f,2.5f,1.3f,.7f},OPEN[JOINTS]={26.f,20.f,13.f,10.f,2.5f,2.f,1.2f,.65f},TIER[JOINTS]={390.f,300.f,210.f,150.f,95.f,70.f,37.f,21.f};
// Every block is broken at its own angle: its face is a plane, turned against its neighbours by up to TURN metres over its width.
constexpr float TURN[JOINTS]={64.f,54.f,44.f,36.f,20.f,15.f,8.f,4.4f};
// Blocks begin where the ground is a wall (slope .9) and stand out in full from slope 1.55: on a bank they were single planks.
constexpr float FROM=.8f,OVER=1.f/1.6f,DIM=.018f;
// A crack that is a line on the map alone runs straight down every wall: all families looked like one set of parallel scratches. The smaller ones lean, so many metres sideways for a metre of height. Not more: with the depth of a crack and the tilt of the steepest wall the ground would fold back over itself, in rows of teeth.
constexpr float LEAN[JOINTS]={.03f,-.04f,.10f,-.12f,.22f,-.20f,.24f,-.22f};
constexpr float LIP=.12f,WAVER=.34f,SLOW=1.f/6.7f,MOSTSLOPE=4.6f;
constexpr float JC[JOINTS]={.93937f,-.14866f,.86782f,.02079f,.97590f,-.37018f,.82904f,.10453f},JS[JOINTS]={.34290f,.98889f,.49688f,.99978f,.21823f,.92896f,.55919f,.99452f};
constexpr float BLOCK[64]={-0.7710f,-0.2146f,0.9704f,-0.0126f,0.0326f,-0.9385f,0.7163f,0.4832f,-0.6606f,0.1241f,-1.0000f,-0.8349f,0.9500f,0.4435f,0.3982f,0.8079f,0.0062f,0.9368f,0.2774f,0.8961f,-0.5356f,-0.7305f,-0.3572f,0.3186f,-0.0803f,0.0418f,-0.9269f,-0.3659f,0.0742f,0.9900f,-0.6751f,0.1915f,-0.2330f,-0.5911f,0.6275f,-0.8187f,-0.9312f,0.6605f,0.6389f,0.9332f,0.2785f,0.3400f,0.4026f,-0.0397f,-0.1500f,-0.8385f,0.4109f,-0.5488f,0.4886f,-0.5679f,-0.2719f,-0.9985f,0.9987f,0.2298f,-0.4713f,-0.3471f,0.6542f,-0.0144f,-0.3232f,-0.4719f,0.5348f,0.7584f,-0.7195f,0.8814f};
inline const bool jointed=[]{const char* q="1";return q&&*q=='1';}();
// The mean of a buried family over its block and tier phases. Every
// tile index occurs equally often. Turning averages to zero and the
// quadratic recess occupies two lips, each of integral LIP / 3.
constexpr float blockMean=[](){
    double sum=0.;
    for(float x:BLOCK)sum+=x;
    return float(sum/64.);
}();
constexpr float jointMean(int z){
    return STAND[z]*blockMean-OPEN[z]*((1.f+blockMean)*(LIP/3.f));
}
template<class T> inline T sheer(T g2){T t=(g2-FROM)*OVER;if constexpr(sizeof(T)==8)t=std::min(1.,std::max(0.,t));else t=sat(t);return t*t*(3.f-2.f*t);}
inline double tier(int k,int b,double h){      // how far block b of family k stands out at height h, -1 to 1
    const double t=h*(1./TIER[k])+BLOCK[(b*3+11)&63],j=std::floor(t),x=t-j,e=x*x*(3.-2.*x);const int n=b*7+int(j)*13;
    return BLOCK[n&63]+(BLOCK[(n+13)&63]-BLOCK[n&63])*e;
}
constexpr float SLIP=45.f,FACE[BEDS]={-1.10f,-.85f,-.65f};
IN_FRAME double push(double u,double v,double h,double& slip)
#ifdef PART_FRAME
{
    typedef double D __attribute__((vector_size(64)));typedef int64_t L __attribute__((vector_size(64)));typedef int32_t N __attribute__((vector_size(32)));
    static_assert(JOINTS==8);
    struct Fixed {D c,s,g,slow,lean,tier,stand,open;double set[JOINTS][64][3];};      // set: turn of the face, depth of the crack behind it, phase of its tiers
    alignas(64) static const Fixed z=[]{Fixed z;for(int k=0;k<JOINTS;k++){z.c[k]=JC[k];z.s[k]=JS[k];z.g[k]=1./SPAN[k];z.slow[k]=1./SPAN[k]*SLOW;z.lean[k]=LEAN[k];z.tier[k]=1./TIER[k];z.stand[k]=STAND[k];z.open[k]=OPEN[k];
        for(int b=0;b<64;b++){z.set[k][b][0]=TURN[k]*BLOCK[(b*11+37)&63];z.set[k][b][1]=.5+.5*BLOCK[(b*5+19)&63];z.set[k][b][2]=BLOCK[(b*3+11)&63];}}return z;}();
    const auto down=[](const D& x,D& whole,N& at){at=__builtin_convertvector(x,N);whole=__builtin_convertvector(at,D);const L over=whole>x;whole-=(D)(over&(L)(D{}+1.));at+=__builtin_convertvector(over,N);};
    D whole;N at;const D across=(v*z.c-u*z.s)*z.slow;down(across,whole,at);
    const D w=across-whole,x=2.*w-1.,t=(u*z.c+v*z.s+h*z.lean)*z.g+double(WAVER)*((x*x*x-x)*double(2.598f));N block;D i;down(t,i,block);
    const D s=t-i;const L low=s<.5;const D one=D{}+1.;
    D r=(low?s:1.-s)/double(LIP);r=r<one?r:one;const D y=.5+.5*r,m=y*y*(3.-2.*y);
    alignas(64) D c0,c1,deep,p0,p1;int own[JOINTS],next[JOINTS];
    for(int k=0;k<JOINTS;k++){const int b=block[k]&63,n=(b+(low[k]?63:1))&63;own[k]=b;next[k]=n;c0[k]=z.set[k][b][0];c1[k]=z.set[k][n][0];deep[k]=z.set[k][(low[k]?b:b+1)&63][1];p0[k]=z.set[k][b][2];p1[k]=z.set[k][n][2];}
    const auto stand=[&](const D& phase,const int* b){
        const D t=h*z.tier+phase;D j;N step;down(t,j,step);const D x=t-j,e=x*x*(3.-2.*x);D a,q;
        for(int k=0;k<JOINTS;k++){const int n=b[k]*7+step[k]*13;a[k]=BLOCK[n&63];q[k]=double(BLOCK[(n+13)&63]-BLOCK[n&63]);}
        return D(a+q*e);
    };
    const D A=z.stand*stand(p0,own)+c0*(s-.5),B=z.stand*stand(p1,next)+c1*(s-.5+(low?one:-one));
    const double here=BLOCK[(own[1]*3+29)&63],there=BLOCK[(next[1]*3+29)&63];slip=double(SLIP)*(there+(here-there)*m[1]);
    const D part=B+(A-B)*m-z.open*deep*(1.-r)*(1.-r);double out=0;for(int k=0;k<JOINTS;k++)out+=part[k];
    return out;
}
#else
;
#endif
// Differential weathering of steep rock between the large joints and the
// hand-scale clasts. Heights, spacing and retreat are in metres. Only the
// excess over the mean contributes to the already eroded parent surface.
namespace scarp {
struct Phase {
    float z=0,u=0,v=0;
    int iz=0,iu=0,iv=0;
    static Phase root(double u,double v,double h){
        Phase p;
        auto split=[](double t,int& i){double f=std::floor(t);i=int(int64_t(f)&65535);return float(t-f);};
        p.u=split(u,p.iu);p.v=split(v,p.iv);p.z=split(h,p.iz);
        return p;
    }
};
struct Weather {F relief=0,du=0,dv=0,dz=0;};
// tabulated spalling of the exposed rock skin. The coarser fracture
// law already moves the mean wall. This part resolves differential loss.
// See scarp-section.py for the weather and bearing calculation.
#include "scarp-section.hpp"
inline I depthPair(I at){
#ifdef __AVX512F__
    return I(_mm512_i32gather_epi32(at,rockDepth,4));
#else
    return I(_mm512_i32gather_epi32(reinterpret_cast<const int*>(rockDepth),at,4));
#endif
}
// Coarse offsets are integral multiples of the atlas periods, also
// after shear. A distant eye and a local foot therefore share the phase.
template<bool gradient> inline Weather skin(F U,F V0,F Z,F aperture,F area,float sediment){
    Weather out;
    if(!any((aperture<.24f)&(area>.00001f)))return out;
    const auto sample=[&](float a,float b,float c,float d,float e,float l,float w,float material){
        const F u=a*U+b*V0+c*Z,v=d*U+e*V0+l*Z;
        const F i=floorF(u),j=floorF(v),s=u-i,t=v-j;
        const I column=shr(muli(toI(i),1<<24),24);
        const auto row=[&](int dy){
            const I k=shr(muli(addi(toI(j),ivec(dy)),1<<25),25);
            return depthPair(addi(column,muli(k,256)));
        };
        const I p=row(0),q=row(1);
        const auto left=[&](I n){return mix(toF(shr(muli(n,1<<16),24)),toF(shr(muli(n,1<<24),24)),F(material));};
        const auto right=[&](I n){return mix(toF(shr(n,24)),toF(shr(muli(n,1<<8),24)),F(material));};
        const F x0=left(p),x1=right(p),y0=left(q),y1=right(q);
        const F x=mix(x0,x1,s),y=mix(y0,y1,s);
        const float mean=crystallineMean+material*(sedimentMean-crystallineMean);
        const F m=.0005f*w*area*smooth(7.5f,.8f,l*aperture);
        out.relief=out.relief+m*(mean-mix(x,y,t));
        if constexpr(gradient){
            const F du=m*mix(x0-x1,y0-y1,t),dv=m*(x-y);
            out.du=out.du+a*du+d*dv;out.dv=out.dv+b*du+e*dv;out.dz=out.dz+c*du+l*dv;
        }
    };
    // Two joint directions, different dip. Both bases close exactly in
    // integer chart units. Mass is measured about each section's mean.
    sample(32.f,7.5f,1.5f,1.f,-2.f,32.f,.73f,sediment);
    if(any(aperture<.16f))sample(-13.5f,39.f,-3.f,-2.5f,2.f,48.f,.27f,1.f-sediment);
    return out;
}
inline F strength(I id,int salt){
    return toF(shr(hash(addi(id,ivec(salt))),9))*(1.f/8388608.f);
}
// Each fracture set follows a different joint direction. Beds continue across
// blocks, but the spacing, exposure time and retention differ by block.
// A fresh joint initially erodes fastest. Wear consumes its weatherable rind
// as dD/dt=K(1-D/L). D/L = 1-exp(-Kt/L), evaluated here with the implicit
// update x/(1+x) over one residence time. The dimensionless doses and seam
// widths are model parameters, not measured fluxes.
template<bool grad> inline Weather relief(const Phase& base,F x,F y,F z,F footprint,F steep,int kind,int body){
    Weather out;
    if(!any((footprint<1.6f)&(steep>.0001f)))return out;
    const auto set=[&](int dim,int across,float c,float s,float rake,int salt,float weight){
        F seen=smooth(.49f*dim,.09f*dim,footprint)*steep;
        if(!any(seen>.0001f))return;
        // Exact cycle counts from integer metres in the eye's chart.
        // Cell heights and widths divide 65536 so phase reduction preserves ids.
        F level=((base.z+float(base.iz&(dim-1)))+z)*(1.f/dim);
        F level0=floorF(level), t=level-level0;
        I bed=addi(toI(level0),ivec(base.iz/dim));
        // Here the two horizontal chart coordinates are already rotated.
        const bool second=across==4;
        const float frac=second?base.v:base.u;const int whole=second?base.iv:base.iu;
        F along=(frac+float(whole&(across-1))+x*c+y*s+z*rake)*(1.f/across);
        F cell=floorF(along),p=along-cell;
        I col=addi(toI(cell),ivec(whole/across));
        // Preserve the same discontinuities when the eye passes the origin.
        auto index=[&](I b,I a){
            I i=shr(muli(b,dim*65536),16),j=shr(muli(a,across*65536),16);
            return addi(muli(i,0x3371bd),muli(j,0x5bb3e5));
        };
        auto dose=[&](I b,I a){
            const F strengthBed=strength(index(b,ivec(0)),salt);
            const F retention=strength(index(b,a),salt+1299709);
            const float strata=kind==1?.8f:kind==2?.20f:.54f;
            const F exposed=mix(retention,strengthBed,strata);
            const F q=.12f+2.6f*(1.f-exposed)*(1.f-exposed);
            return q/(1.f+q);
        };
        // Smoothstep across the nearest discontinuity. A fracture opens only
        // close to the joint. On either side of it a block has its own dose.
        auto other=[](I value,F f){return addi(value,toI(sel(f<.5f,F(-1.f),F(1.f))));};
        const F d=lo(p,1.f-p),h=lo(t,1.f-t);
        const F a=sat(h/.16f),b=sat(d/.054f);
        const F az=.5f+.5f*ease(a),bx=.5f+.5f*ease(b);
        const F f=dose(bed,col);
        F own=f, next=f;
        F x0=0,x1=0;
        if(any(b<1.f)){
            F ne=dose(bed,other(col,p));x0=f-ne;own=mix(ne,f,bx);
        }
        next=own;
        if(any(a<1.f)){
            const I k=other(bed,t);
            next=dose(k,col);
            if(any(b<1.f)){
                const F q=dose(k,other(col,p));x1=next-q;next=mix(q,next,bx);
            }
        }
        const F notch=sq(1.f-b);
        const F mass=weight*float(dim)*seen;
        const float depth=kind==2?.64f:.32f;
        out.relief=out.relief+mass*(.40f-mix(next,own,az)-depth*notch);
        if constexpr(grad){
            const F bprime=sel(p<.5f,F(1.f),F(-1.f))*(1.f/(.054f*across))*sel(b<1.f,F(1.f),F(0.f));
            const F ah=sel(t<.5f,F(1.f),F(-1.f))*(1.f/(.16f*dim));
            F acrossSlope=mass*bprime*(2.f*depth*(1.f-b)-3.f*b*(1.f-b)*mix(x1,x0,az));
            out.du=out.du+c*acrossSlope;out.dv=out.dv+s*acrossSlope;
            out.dz=out.dz+rake*acrossSlope-mass*ah*3.f*a*(1.f-a)*(own-next);
        }
    };
    set(4,8,JC[6],JS[6],LEAN[6],170923,.0625f);
    set(1,4,JC[7],JS[7],LEAN[7],547081,.057f);
    if(body==0&&any((steep>.00001f)&(footprint<.24f))){
        const F a=(base.u+float(base.iu&511))+x*JC[6]+y*JS[6]+z*LEAN[6];
        const F b=(base.v+float(base.iv&511))+x*JC[7]+y*JS[7]+z*LEAN[7];
        const F h=(base.z+float(base.iz&511))+z;
        const Weather patch=skin<grad>(a,b,h,footprint,steep,kind==1?.91f:kind==2?.08f:.45f);
        out.relief=out.relief+patch.relief;
        if constexpr(grad){
            out.du=out.du+patch.du*JC[6]+patch.dv*JC[7];out.dv=out.dv+patch.du*JS[6]+patch.dv*JS[7];
            out.dz=out.dz+patch.du*LEAN[6]+patch.dv*LEAN[7]+patch.dz;
        }
    }
    return out;
}
inline Phase anchor(double u,double v,double h){
    return Phase::root(u*JC[6]+v*JS[6]+h*LEAN[6],u*JC[7]+v*JS[7]+h*LEAN[7],h);
}
inline double contact(double x,double y,double z,double steep,int kind,int body){
    const F r=relief<false>(anchor(x,y,z),F(0.f),F(0.f),F(0.f),F(0.f),F(float(steep)),kind,body).relief;
    return double(r.v[0]);
}
}

// Water cuts a wall into buttresses and the clefts between them, in four sizes. The solved land knows none of them, its cells are too wide.
// Each point of the wall is read a little further down the slope, by as much as the rock there has gone. So a cleft runs upright from the foot to the edge, the edge keeps its height and only its line changes.
constexpr int CLEFTS=4;constexpr float CLEFT[CLEFTS]={210.f,74.f,26.f,9.f},BACK[CLEFTS]={.17f,.16f,.16f,.11f};      // metres from buttress to buttress; how far a cleft reaches back for that width
constexpr double BROAD=30.;      // metres: the slope over this width says how steep the wall is and where up is; it runs on unbroken over the edge
struct Cleft {F back=0.f,du=0.f,dv=0.f;};      // metres that the rock stands back from the old wall, zero or less, and how that changes along u and v
struct Cells {int u[CLEFTS],v[CLEFTS];float ru[CLEFTS],rv[CLEFTS];void init(double U,double V){for(int k=0;k<CLEFTS;k++){const double a=U/CLEFT[k],b=V/CLEFT[k];u[k]=int(std::floor(a));v[k]=int(std::floor(b));ru[k]=float(a-std::floor(a));rv[k]=float(b-std::floor(b));}}};
inline bool cloven(const Range& q){return q.body==0&&q.kind!=ICED;}
inline int broad(const Range& q){int l=0;while(l<q.levels-1&&q.cell*double(1<<l)<BROAD)l++;return l;}
inline F uphill(F gu,F gv,F& eu,F& ev){const F g=sqrtF(gu*gu+gv*gv+1.e-8f);eu=gu*(1.f/g);ev=gv*(1.f/g);const F t=sat((g-.85f)*(1.f/.55f));return t*t*(3.f-2.f*t);}      // how much of a wall it is
template<bool grad> inline Cleft cleft(const Cells& at,F du,F dv,F footprint){
    Cleft out;
    for(int k=0;k<CLEFTS;k++){
        const float w=CLEFT[k],inv=1.f/w;const F s=sat((w*.30f-footprint)*(1.f/(w*.21f))),seen=s*s*(3.f-2.f*s);if(!any(seen>0.f)){out.back=out.back-w*(.38f*BACK[k]);continue;}
        const F x=du*inv+at.ru[k],y=dv*inv+at.rv[k],i=floorF(x),j=floorF(y),a=x-i,b=y-j,p=a*a*(3.f-2.f*a),q=b*b*(3.f-2.f*b);const I I0=addi(toI(i),ivec(at.u[k])),J0=addi(toI(j),ivec(at.v[k]));
        const auto corner=[&](int m,int n){return toF(shr(hash(addi(addi(muli(addi(I0,ivec(m)),0x1f123bb5),muli(addi(J0,ivec(n)),0x5a3b9c71)),ivec(k*0x3d4d51cb+911))),9))*(2.f/8388608.f)-1.f;};
        const F c00=corner(0,0),c10=corner(1,0),c01=corner(0,1),c11=corner(1,1),low=c00+(c10-c00)*p,high=c01+(c11-c01)*p,n=(low+(high-low)*q)*2.2f,r=lo(F(1.f),sqrtF(n*n+.05f));
        const F deep=seen*(w*BACK[k]);out.back=out.back+deep*(r*(2.f-r)-.62f)-w*(.38f*BACK[k]);      // a cleft is narrow, the buttress between two is broad; nothing stands out before the old wall
        if constexpr(grad){const F t=deep*(2.f*(1.f-r))*(n*(1.f/r)*(2.2f*inv));out.du=out.du+t*((c10-c00)+((c11-c01)-(c10-c00))*q)*(6.f*a*(1.f-a));out.dv=out.dv+t*(high-low)*(6.f*b*(1.f-b));}
    }
    return out;
}
// The place on the solved land that stands at u, v (cells of the finest level).
inline float shifted(const Range& q,double& u,double& v){      // returns how much of a wall stands there
    if(!cloven(q))return 0.f;const int l=broad(q),n=q.n>>l;const double s=1./double(1<<l),U=(u+.5)*s-.5,V=(v+.5)*s-.5,i=std::floor(U),j=std::floor(V);if(i<1||j<1||i>n-3||j>n-3)return 0.f;
    double a[4],b[4],da[4],db[4],gu=0,gv=0;weights(U-i,a);weights(V-j,b);for(int k=0;k<2;k++){const double t=k?V-j:U-i,w=1-t;double* d=k?db:da;d[0]=-.5*w*w;d[3]=.5*t*t;d[1]=1.5*t*t-2*t;d[2]=-d[0]-d[1]-d[3];}
    const int16_t* p=q.data+q.start[l]+(size_t(j)-1)*n+size_t(i)-1;for(int m=0;m<4;m++)for(int k=0;k<4;k++){gu+=da[k]*b[m]*p[size_t(m)*n+k];gv+=a[k]*db[m]*p[size_t(m)*n+k];}
    const double k0=q.quant*s/q.cell;F eu,ev;const F wall=uphill(F(float(gu*k0)),F(float(gv*k0)),eu,ev);if(!(wall.v[0]>0.f))return 0.f;
    Cells at;at.init((u+.5)*q.cell-q.half,(v+.5)*q.cell-q.half);const F back=cleft<false>(at,F(0.f),F(0.f),F(0.f)).back*wall;u+=double((back*eu).v[0])/q.cell;v+=double((back*ev).v[0])/q.cell;return wall.v[0];
}
// The contact in double precision, on the finest level.
IN_FRAME double height(const Range& q,double x,double y,double z,bool broken=true)
#ifdef PART_FRAME
{      // broken: with the blocks and cracks of its walls
    if(x*q.c[0]+y*q.c[1]+z*q.c[2]<=0)return 0.;
    double u=(x*q.e[0]+y*q.e[1]+z*q.e[2]+q.half)/q.cell-.5,v=(x*q.f[0]+y*q.f[1]+z*q.f[2]+q.half)/q.cell-.5;if(broken)shifted(q,u,v);
    double i=std::floor(u),j=std::floor(v);
    if(i<1||j<1||i>q.n-3||j>q.n-3)return 0.;
    double a[4],b[4],s=0;
    weights(u-i,a);weights(v-j,b);
    const int16_t* p=q.data+(size_t(j)-1)*q.n+size_t(i)-1;
    for(int m=0;m<4;m++)for(int k=0;k<4;k++)s+=a[k]*b[m]*p[size_t(m)*q.n+k];
    s*=q.quant;
    // A missing large-scale bedding coefficient describes the mapped
    // horizon. The exposed face still breaks up under wetting and load.
    const bool section=broken&&q.body==0&&q.kind==ICED&&!(q.beds>0.f);
    if(!(q.beds>0.f)&&!section)return s;
    double da[4],db[4],gu=0,gv=0;
    for(int k=0;k<2;k++){double t=k?v-j:u-i,w=1-t,*d=k?db:da;d[0]=-.5*w*w;d[3]=.5*t*t;d[1]=1.5*t*t-2*t;d[2]=-d[0]-d[1]-d[3];}
    for(int m=0;m<4;m++)for(int k=0;k<4;k++){gu+=da[k]*b[m]*p[size_t(m)*q.n+k];gv+=a[k]*db[m]*p[size_t(m)*q.n+k];}
    gu*=q.quant/q.cell;gv*=q.quant/q.cell;
    if(section){
        const double visible=sheer(gu*gu+gv*gv);
        if(visible<=0.)return s;
        const double u=x*q.e[0]+y*q.e[1]+z*q.e[2],v=x*q.f[0]+y*q.f[1]+z*q.f[2];
        return s+scarp::contact(u,v,s+DIP*v,visible,int(q.kind),q.body);
    }
    double g=q.beds*gate(gu*gu+gv*gv);
    if(g<=0)return s;
    const double U=x*q.e[0]+y*q.e[1]+z*q.e[2],W=x*q.f[0]+y*q.f[1]+z*q.f[2];
    double slip=0;const bool blocks=jointed&&q.kind==2;const double g2=gu*gu+gv*gv;if(blocks&&broken&&g2>FROM)s+=q.beds*sheer(gu*gu+gv*gv)*std::min(double(MOSTSLOPE),std::sqrt(gu*gu+gv*gv))*push(U,W,s,slip);
    g*=(.72+.28*bow(part(U*SU[0]+W*SV[0])))*(.86+.14*bow(part(U*SU[1]+W*SV[1])));
    double fold=DIP*W+slip,step=0;
    for(int k=0;k<FOLDS;k++)fold+=FOLD[k]*bow(part(U*FU[k]+W*FV[k]));
    for(int k=0;k<BEDS;k++)step+=(blocks?FACE[k]:1.f)*RISE[k]*BED[k]*bow(part((s+fold)/BED[k]));
    const double surface=s+g*step;
    const double exposure=broken?q.beds*sheer(g2):0.;
    return exposure>0.?surface+scarp::contact(U,W,surface+fold,exposure,int(q.kind),q.body):surface;
}
#else
;
#endif
// The solved land without beds, joints and clefts: its slope, metres for a metre, and where it is steep half the height of its walls.
template<class T,class W> struct Lie {W slope;T half;};
inline F half(F wall,F g2){return (10.f+50.f*wall)*smooth(.25f,.80f,g2);}
inline Lie<float,Vec> lie(int body,double x,double y,double z){
    double s[3]{},high=0;
    seek(body,x,y,z,0.,[&](const Range& q){
        if(x*q.c[0]+y*q.c[1]+z*q.c[2]<=0)return false;
        double u=(x*q.e[0]+y*q.e[1]+z*q.e[2]+q.half)/q.cell-.5,v=(x*q.f[0]+y*q.f[1]+z*q.f[2]+q.half)/q.cell-.5;const float steep=shifted(q,u,v);const double i=std::floor(u),j=std::floor(v);
        if(i<1||j<1||i>q.n-3||j>q.n-3)return false;
        double a[4],b[4],da[4],db[4],gu=0,gv=0;weights(u-i,a);weights(v-j,b);
        for(int k=0;k<2;k++){const double t=k?v-j:u-i,w=1-t;double* d=k?db:da;d[0]=-.5*w*w;d[3]=.5*t*t;d[1]=1.5*t*t-2*t;d[2]=-d[0]-d[1]-d[3];}
        const int16_t* p=q.data+(size_t(j)-1)*q.n+size_t(i)-1;
        for(int m=0;m<4;m++)for(int k=0;k<4;k++){gu+=da[k]*b[m]*p[size_t(m)*q.n+k];gv+=a[k]*db[m]*p[size_t(m)*q.n+k];}
        const double k0=q.quant/q.cell,g=std::hypot(gu,gv)*k0;for(int k=0;k<3;k++)s[k]+=(q.e[k]*gu+q.f[k]*gv)*k0;
        high+=half(F(steep),F(float(g*g))).v[0];
        return false;
    });
    return {{float(s[0]),float(s[1]),float(s[2])},float(high)};
}
inline double height(int body,double x,double y,double z){
    double s=0;
    seek(body,x,y,z,0.,[&](const Range& q){s+=height(q,x,y,z);return false;});
    return s;
}
// How far inside the solved squares a point lies: 0 outside, 1 from 3 km inside the edge. Other rules of relief stay out there.
constexpr double INNER=3000;
constexpr int ANY=-1;constexpr uint32_t REFINED=3;      // land worked out anew by rivers and slopes, planets/live/squares.cpp
inline double inside(int body,double x,double y,double z,int only=ANY){      // only: land of that kind
    double out=1;
    seek(body,x,y,z,0.,[&](const Range& q){
        if((only!=ANY&&int(q.kind)!=only)||x*q.c[0]+y*q.c[1]+z*q.c[2]<=0.)return false;
        const double u=x*q.e[0]+y*q.e[1]+z*q.e[2],v=x*q.f[0]+y*q.f[1]+z*q.f[2];
        const double t=std::min(1.,std::max(0.,(q.half-std::max(std::abs(u),std::abs(v)))/INNER));
        out*=1-t*t*(3-2*t);
        return false;
    });
    return 1-out;
}
// Rain and melt on land cut by ice, against the plain the budget of the brooks was made for.
inline double soaked(double x,double y,double z){
    if(!jointed)return 1.;
    double out=0;
    for(const auto& q:active.list)if(q.body==0&&q.kind==2&&q.beds>0.f&&x*q.c[0]+y*q.c[1]+z*q.c[2]>0){
        const double t=std::min(1.,std::max(0.,(q.half-std::max(std::abs(x*q.e[0]+y*q.e[1]+z*q.e[2]),std::abs(x*q.f[0]+y*q.f[1]+z*q.f[2])))/INNER));out=std::max(out,t*t*(3-2*t));
    }
    return 1.+3.*out;
}
// The same water in fewer beds: how much more a brook needs there before it cuts a bed of its own.
inline double gathered(double x,double y,double z){return 1.+10.*(soaked(x,y,z)-1.);}
// New land of Pelagos for the solver of its brooks: out of the open sea, and refined land (kind 3), whose valleys carry their own brooks.
// depth: height of the older ground over the sea.
inline double risen(double depth,double x,double y,double z){
    if(depth<0.)return height(0,x,y,z);
    double s=0;seek(0,x,y,z,0.,[&](const Range& q){if(q.kind==REFINED)s+=height(q,x,y,z);return false;});return s;
}
inline bool covers(int body,double x,double y,double z,double reach,bool refined=false){      // refined: only land of that kind
    return seek(body,x,y,z,reach,[&](const Range& q){return (!refined||q.kind==REFINED)&&x*q.c[0]+y*q.c[1]+z*q.c[2]>0&&std::abs(x*q.e[0]+y*q.e[1]+z*q.e[2])<q.half+reach&&std::abs(x*q.f[0]+y*q.f[1]+z*q.f[2])<q.half+reach;});
}
// One eye (or one probe) and the packets of rays around it.
struct Origin {
    struct Local {scarp::Phase scarp{};Cells cells{};int broad=0;const Range* q=nullptr;float bi[14],bj[14],fu[14],fv[14],inv[14];float reference=0,offset=0,reach2=0,ou=0,ov=0,bed[BEDS],fold[FOLDS],more[2],joint[JOINTS],slow[JOINTS],rung[JOINTS];int block[JOINTS],step[JOINTS];Vec e,f;};
    static constexpr int MOST=8;        // squares one eye works with: the nearest of the visible half of the planet
    Local near_[MOST];
    // Use all rows from the spatial directory if they cannot fit inline.
    const Directory::Rows* nearby=nullptr;
    int globe=-1;
    double centre[3]{};
    static const std::vector<Local>& bases(){
        static const std::vector<Local> packed=[]{
            std::vector<Local> out(active.list.size());
            for(size_t i=0;i<out.size();++i){
                Local& a=out[i];const Range& q=active.list[i];a.q=&q;a.cells.init(0,0);a.broad=ranges::broad(q);
                for(int l=0;l<q.levels;++l){
                    const double inv=1./(q.cell*double(1<<l)),b=q.half*inv-.5;
                    a.bi[l]=a.bj[l]=float(std::floor(b));
                    a.fu[l]=a.fv[l]=float(b-std::floor(b));
                    a.inv[l]=float(inv);
                }
                // Tile-centred coordinates, not rounded distances from the eye.
                a.e={float(q.e[0]),float(q.e[1]),float(q.e[2])};
                a.f={float(q.f[0]),float(q.f[1]),float(q.f[2])};
            }
            return out;
        }();
        return packed;
    }
    inline double start(int body,double x,double y,double z){
        globe=body;centre[0]=x;centre[1]=y;centre[2]=z;
        const Directory& grid=directory();
        nearby=&grid.find(body,x,y,z,Directory::local*.5);
        count=body>=0&&body<Directory::bodies?int(grid.charts[body].all.size()):0;
        double h=0.;
        for(auto k:*nearby)h+=height(active.list[k],x,y,z);
        return h;
    }
    // Merge the buckets in file order. Even a packet across the limb of
    // a globe can intersect many different charts. Process every one once.
    template<class Fn> inline void distant(const Places& at,const Fn& visit)const{
        using Row=Directory::Row;
        Directory::Set sets[17];int size=directory().find(globe,at,sets);
        while(size){
            Row k=*sets[0].it;
            for(int j=1;j<size;++j)k=std::min(k,*sets[j].it);
            visit(k);
            for(int j=size-1;j>=0;--j)if(*sets[j].it==k&&++sets[j].it==sets[j].end)
                sets[j]=sets[--size];
        }
    }
    template<class Fn> inline void each(V p,const Fn& visit)const{
        if(!nearby){
            for(int k=0;k<count;k++){
                const Local& a=near_[k];
                if(a.reach2>0.f&&!any(dot(p,p)>F(a.reach2)))continue;
                visit(a,dot(V(a.e),p),dot(V(a.f),p));
            }
            return;
        }
        if(!count||!nearby)return;
        const Places at(centre,p);
        auto use=[&](uint32_t k){
            const Range& q=active.list[k];
            const __m512d half=_mm512_set1_pd(q.half);const __m256 beyond=_mm256_set1_ps(float(2.*q.half+2.*q.cell));
            __m256 a[2],b[2];unsigned hit=0;
            for(int h=0;h<2;++h){
                const __m512d u=at.along(h,q.e),v=at.along(h,q.f);
                const __mmask8 in=_mm512_cmp_pd_mask(_mm512_abs_pd(u),half,_CMP_LT_OQ)&_mm512_cmp_pd_mask(_mm512_abs_pd(v),half,_CMP_LT_OQ)
                    &_mm512_cmp_pd_mask(at.along(h,q.c),_mm512_setzero_pd(),_CMP_GT_OQ);
                a[h]=_mm256_mask_blend_ps(in,beyond,_mm512_cvtpd_ps(u));b[h]=_mm256_mask_blend_ps(in,beyond,_mm512_cvtpd_ps(v));hit|=in;
            }
            const F du=_mm512_insertf32x8(_mm512_castps256_ps512(a[0]),a[1],1),dv=_mm512_insertf32x8(_mm512_castps256_ps512(b[0]),b[1],1);
            if(hit)visit(bases()[k],du,dv);
        };
        if(all(dot(p,p)<F(float(Directory::local*Directory::local)))){
            for(const auto k:*nearby)use(k);
        }else distant(at,use);
    }


    int count=0;
    double rise=0;
    double init(int body,double x,double y,double z,bool rays=true){
        count=0;rise=0;
        nearby=nullptr;
        if(body>=0&&body<Directory::bodies&&directory().charts[body].all.size()>MOST){rise=start(body,x,y,z);return rise;}
        if(!rays){rise=height(body,x,y,z);return rise;}
        // Nearest first, so every square the point stands in is among them; then in the order of the file, so the sum does not depend on the way there.
        int pick[MOST];double way[MOST];int n=0;
        for(int k=0;k<int(active.list.size());k++){
            const auto& q=active.list[size_t(k)];
            // Only ranges whose ground can be in sight of this point at all: the same half of the planet.
            if(q.body!=body||x*q.c[0]+y*q.c[1]+z*q.c[2]<=0)continue;
            const double u=std::max(0.,std::abs(x*q.e[0]+y*q.e[1]+z*q.e[2])-q.half),v=std::max(0.,std::abs(x*q.f[0]+y*q.f[1]+z*q.f[2])-q.half),d=u*u+v*v;
            if(n==MOST&&d>=way[n-1])continue;
            int j=n<MOST?n++:n-1;
            for(;j>0&&way[j-1]>d;j--){way[j]=way[j-1];pick[j]=pick[j-1];}
            way[j]=d;pick[j]=k;
        }
        std::sort(pick,pick+n);
        for(int s=0;s<n;s++){
            const auto& q=active.list[size_t(pick[s])];
            Local& a=near_[count++];
            a.q=&q;
            const double h=height(q,x,y,z);
            rise+=h;
            const double u=x*q.e[0]+y*q.e[1]+z*q.e[2],v=x*q.f[0]+y*q.f[1]+z*q.f[2];
            for(int l=0;l<q.levels;l++){
                const double s=1./(q.cell*double(1<<l)),i=(u+q.half)*s-.5,j=(v+q.half)*s-.5;
                a.bi[l]=float(std::floor(i));a.bj[l]=float(std::floor(j));
                a.fu[l]=float(i-std::floor(i));a.fv[l]=float(j-std::floor(j));a.inv[l]=float(s);
            }
            // Integers near the eye's own height leave small, exact differences.
            a.reference=float(std::floor(h/q.quant));
            a.offset=float(double(a.reference)*q.quant-h);
            a.scarp=scarp::anchor(u,v,double(a.reference)*q.quant+DIP*v);
            for(int k=0;k<BEDS;k++)a.bed[k]=float(part((double(a.reference)*q.quant+DIP*v)/BED[k]));
            for(int k=0;k<FOLDS;k++)a.fold[k]=float(part(u*FU[k]+v*FV[k]));
            for(int k=0;k<2;k++)a.more[k]=float(part(u*SU[k]+v*SV[k]));
            for(int k=0;k<JOINTS;k++){
                const double t=(u*JC[k]+v*JS[k]+double(a.reference)*q.quant*LEAN[k])*(1./SPAN[k]);
                const double r=double(a.reference)*q.quant/TIER[k];a.step[k]=int(std::floor(r))&63;a.rung[k]=float(part(r));
                a.block[k]=int(std::floor(t))&63;a.joint[k]=float(part(t));a.slow[k]=float(part((v*JC[k]-u*JS[k])*(1./SPAN[k]*SLOW)));
            }
            a.e={float(q.e[0]),float(q.e[1]),float(q.e[2])};a.f={float(q.f[0]),float(q.f[1]),float(q.f[2])};
            a.ou=float(u);a.ov=float(v);a.cells.init(u,v);a.broad=ranges::broad(q);
            const double away=std::max(std::abs(u),std::abs(v))-q.half;
            a.reach2=away>4*q.cell?float((away-2*q.cell)*(away-2*q.cell)):0.f;
        }
        return rise;
    }
    static I word(const void* base,I at,int){
#ifdef __AVX512F__
        return _mm512_srai_epi32(_mm512_slli_epi32(_mm512_i32gather_epi32(at,base,2),16),16);
#else
        return _mm512_srai_epi32(_mm512_slli_epi32(_mm512_i32gather_epi32(reinterpret_cast<const int*>(base),at,2),16),16);
#endif
    }
    static F table(const float* base,I at){
#ifdef __AVX512F__
        return F(_mm512_i32gather_ps(at,base,4));
#else
        return F(_mm512_i32gather_ps(base,at,4));
#endif
    }
    // BLOCK at the lowest six bits of the address.
    static F tile(I at){
#ifdef __AVX512F__
        const __m512i a=_mm512_castps_si512(_mm512_permutex2var_ps(_mm512_loadu_ps(BLOCK),at,_mm512_loadu_ps(BLOCK+16))),b=_mm512_castps_si512(_mm512_permutex2var_ps(_mm512_loadu_ps(BLOCK+32),at,_mm512_loadu_ps(BLOCK+48)));
        return F(_mm512_castsi512_ps(_mm512_mask_mov_epi32(a,_mm512_test_epi32_mask(at,_mm512_set1_epi32(32)),b)));
#else
        return table(BLOCK,_mm512_and_si512(at,_mm512_set1_epi32(63)));
#endif
    }
    static void words(const void* base,I at,I& one,I& two){
#ifdef __AVX512F__
        const I a=_mm512_i32gather_epi32(at,base,2);one=_mm512_srai_epi32(_mm512_slli_epi32(a,16),16);two=_mm512_srai_epi32(a,16);
#else
        const I a=_mm512_i32gather_epi32(reinterpret_cast<const int*>(base),at,2);one=_mm512_srai_epi32(_mm512_slli_epi32(a,16),16);two=_mm512_srai_epi32(a,16);
#endif
    }
    // Relative height of one level. Lanes outside read a clamped address and are masked by the caller.
    template<bool grad> static F level(const Local& a,F l,F du,F dv,F& gu,F& gv,F* bend2=nullptr){
        const Range& q=*a.q;
        const float first=float(int(l0(l)));
        const bool same=all((l>first-.5f)&(l<first+.5f));
        F bi,bj,fu,fv,inv,n,start;
        if(same){const int k=int(first);bi=a.bi[k];bj=a.bj[k];fu=a.fu[k];fv=a.fv[k];inv=a.inv[k];n=float(q.n>>k);start=0;}
        else{I k=toI(l);bi=table(a.bi,k);bj=table(a.bj,k);fu=table(a.fu,k);fv=table(a.fv,k);inv=table(a.inv,k);n=0;start=0;}
        F u=fu+du*inv,v=fv+dv*inv,i=floorF(u),j=floorF(v),s=u-i,t=v-j;
        I stride,origin;
        if(same){const int k=int(first);stride=ivec(q.n>>k);origin=ivec(q.start[k]);}
        else{
            alignas(64) int ns[F_LANES],os[F_LANES];alignas(64) float ls[F_LANES];
            put(ls,l);
            for(int z=0;z<F_LANES;z++){const int k=int(ls[z]+.5f);ns[z]=q.n>>k;os[z]=q.start[k];}
            stride=get(ns);origin=get(os);n=toF(stride);
        }
        F x=lo(n-4.f,hi(0.f,bi+i-1.f)),y=lo(n-4.f,hi(0.f,bj+j-1.f));
        auto live=(bi+i>.5f)&(bj+j>.5f)&(bi+i<n-2.5f)&(bj+j<n-2.5f);
        I at=addi(origin,addi(toI(x),mull(toI(y),stride)));
        F s1=1.f-s,t1=1.f-t;
        F wx[4]={s1*s1*s1*(1.f/6),(4.f-6.f*s*s+3.f*s*s*s)*(1.f/6),0,s*s*s*(1.f/6)};wx[2]=1.f-wx[0]-wx[1]-wx[3];
        F wy[4]={t1*t1*t1*(1.f/6),(4.f-6.f*t*t+3.f*t*t*t)*(1.f/6),0,t*t*t*(1.f/6)};wy[2]=1.f-wy[0]-wy[1]-wy[3];
        F dx[4],dy[4];
        if constexpr(grad){
            dx[0]=-.5f*s1*s1;dx[3]=.5f*s*s;dx[1]=1.5f*s*s-2.f*s;dx[2]=0.f-dx[0]-dx[1]-dx[3];
            dy[0]=-.5f*t1*t1;dy[3]=.5f*t*t;dy[1]=1.5f*t*t-2.f*t;dy[2]=0.f-dy[0]-dy[1]-dy[3];
        }
        F h=0,hu=0,hv=0,huu=0,huv=0,hvv=0;
        const F cx[4]={s1,3.f*s-2.f,1.f-3.f*s,s},cy[4]={t1,3.f*t-2.f,1.f-3.f*t,t};
        for(int m=0;m<4;m++){
            F row=0,slope=0,twist=0;
            I four[4];words(q.data,at,four[0],four[1]);words(q.data,addi(at,ivec(2)),four[2],four[3]);
            for(int k=0;k<4;k++){
                F c=toF(four[k])-a.reference;
                row=row+wx[k]*c;
                if constexpr(grad){slope=slope+dx[k]*c;if(bend2)twist=twist+cx[k]*c;}
            }
            h=h+wy[m]*row;
            if constexpr(grad){hu=hu+wy[m]*slope;hv=hv+dy[m]*row;if(bend2){huu=huu+wy[m]*twist;huv=huv+dy[m]*slope;hvv=hvv+cy[m]*row;}}
            at=addi(at,stride);
        }
        const float s0=float(q.quant);
        if constexpr(grad){gu=mask(hu*inv*s0,live);gv=mask(hv*inv*s0,live);if(bend2){const F z=inv*inv*s0;bend2[0]=mask(huu*z,live);bend2[1]=mask(huv*z,live);bend2[2]=mask(hvv*z,live);}}
        // Outside the file the difference is exactly zero.
        return sel(live,h*s0,F(-a.reference*s0));
    }
    static constexpr int F_LANES=sizeof(F)/4;
#ifdef __AVX512F__
    static I wrap(I a){return _mm512_and_si512(a,_mm512_set1_epi32(63));}
#else
    static I wrap(I a){return _mm512_and_si512(a,_mm512_set1_epi32(63));}
#endif
    static float l0(F l){alignas(64) float s[F_LANES];put(s,l);return s[0];}
#ifdef __AVX512F__
    static void put(float* p,F a){_mm512_store_ps(p,a.v);}
    static I get(const int* p){return _mm512_load_si512(p);}
    static I mull(I a,I b){return _mm512_mullo_epi32(a,b);}
#else
    static void put(float* p,F a){_mm512_store_ps(p,a.v);}
    static I get(const int* p){return _mm512_load_si512(reinterpret_cast<const __m512i*>(p));}
    static I mull(I a,I b){return _mm512_mullo_epi32(a,b);}
#endif
    // The same measure as inside() above, for the points of a packet.
    struct Cover {F any=0.f,iced=0.f,refined=0.f;};      // of any kind, of the kind that ice wore, of the kind that rivers worked out anew
    Cover inside(V p)const{
        F any_(1.f),iced(1.f),refined(1.f);
        each(p,[&](const Local& a,F du,F dv){
            F u=absF(F(a.ou)+du),v=absF(F(a.ov)+dv);
            const F out=1.f-ease(sat((F(float(a.q->half))-hi(u,v))*float(1/INNER)));
            any_=any_*out;if(a.q->kind==ICED)iced=iced*out;if(a.q->kind==REFINED)refined=refined*out;
        });
        return {1.f-any_,1.f-iced,1.f-refined};
    }
    // Change of height from the eye's foot to p, and its slope.
    template<bool grad> void add(V p,F footprint,F& layer,V& slope,F* hidden=nullptr,Lie<F,V>* plain=nullptr)const{      // plain: as lie(), also where no slope is asked for
        if(nearby)layer=layer-F(float(rise));
        each(p,[&](const Local& a,F du,F dv){
            const Range& q=*a.q;
            // Continuous choice of the mean: the mean is as wide as the ray.
            F w=footprint*float(1.25/q.cell),l=0,part=0;
            if(any(w>1.f)){
                const F top=float(q.levels-1);
                F r=hi(1.f,w),e=0;
                // log2 by halving, continuous and monotone; r in [1,2) becomes r-1.
                for(int z=0;z<q.levels-1;z++){auto big=r>1.9999999f;r=sel(big,r*.5f,r);e=sel(big,e+1.f,e);}
                l=lo(top,e);part=sel(e>top-.5f,F(0.f),lo(1.f,hi(0.f,r-1.f)));
            }
            // Joints can be wider than every bed. Keep their mean
            // displacement and sky coverage even after the last joint
            // has retired. Only the bed waves end at .6 * BED[0].
            const bool blocks=jointed&&q.kind==2&&q.beds>0.f;
            const bool beds=q.beds>0.f&&(blocks||any(footprint<BED[0]*.6f));
            const bool skin=q.body==0&&q.kind==ICED&&!(q.beds>0.f)&&any(footprint<1.6f);
            const bool normal=beds||skin||plain;
            F twist[3]={0.f,0.f,0.f};F* const bend2=grad&&jointed&&q.kind==2?twist:nullptr;
            Cleft cut;F eu(0.f),ev(0.f),wall(0.f);
            if(cloven(q)&&any(footprint<CLEFT[0]*.30f)){F bu,bv;(void)level<true>(a,F(float(a.broad)),du,dv,bu,bv);wall=uphill(bu,bv,eu,ev);if(any(wall>0.f)){cut=cleft<grad>(a.cells,du,dv,footprint);eu=eu*wall;ev=ev*wall;du=du+eu*cut.back;dv=dv+ev*cut.back;}}
            F gu=0,gv=0,h=normal?level<true>(a,l,du,dv,gu,gv,bend2):level<grad>(a,l,du,dv,gu,gv);
            // The slip shifts a whole bed by up to 45 m. A threshold
            // applied to the blended slope can abruptly switch it on.
            // Determine occupancy on each level before interpolation.
            F shifted=blocks?mask(1.f,gu*gu+gv*gv>FROM):F(0.f);
            if(any(part>0.f)){
                F other[3]={0.f,0.f,0.f};
                F hu=0,hv=0,up=lo(float(q.levels-1),l+1.f),b=normal?level<true>(a,up,du,dv,hu,hv,bend2?other:nullptr):level<grad>(a,up,du,dv,hu,hv);
                if(bend2)for(int z=0;z<3;z++)twist[z]=twist[z]+(other[z]-twist[z])*part;
                if(blocks)shifted=mix(shifted,mask(1.f,hu*hu+hv*hv>FROM),part);
                h=h+(b-h)*part;
                gu=gu+(hu-gu)*part;gv=gv+(hv-gv)*part;
            }
            if(plain){
                plain->slope=plain->slope+V(a.e)*gu+V(a.f)*gv;plain->half=plain->half+half(wall,gu*gu+gv*gv);
            }
            if constexpr(grad){const F along=gu*eu+gv*ev;gu=gu+along*cut.du;gv=gv+along*cut.dv;}
            if(beds){
                F g=F(q.beds)*gate(gu*gu+gv*gv);
                const F exposure=F(q.beds)*sheer(gu*gu+gv*gv);
                if(any(g>0.f)){
                    F slip=0,slipU=0,slipV=0;
                    if(blocks&&any(shifted>0.f)){
                        F D=0,Du=0,Dv=0,Dh=0,open=1.f;
                        for(int z=0;z<JOINTS;z++){
                            const float s0=1.f/SPAN[z],s1=s0*SLOW;
                            const F seen=1.f-smooth(.25f,.6f,footprint*s0);
                            const float mean=jointMean(z);
                            if(!any(seen>0.f)){D=D+mean;open=open*(1.f-DIM);continue;}
                            const F w=frac(a.slow[z]+(dv*JC[z]-du*JS[z])*s1),t=a.joint[z]+(du*JC[z]+dv*JS[z]+h*LEAN[z])*s0+WAVER*bow(w),i=floorF(t),x=t-i;
                            const auto low=x<.5f;
                            const F r=lo(F(1.f),sel(low,x,1.f-x)*(1.f/LIP)),y=.5f+.5f*r,m=y*y*(3.f-2.f*y);
                            const I b=addi(toI(i),ivec(a.block[z]+64)),n=addi(b,toI(sel(low,F(63.f),F(1.f)))),c=addi(b,toI(sel(low,F(0.f),F(1.f))));
                            const float rise=1.f/TIER[z];F ownUp,nextUp;
                            const auto stand=[&](I k,F& up){
                                const F at=a.rung[z]+h*rise+tile((addi(mull(k,ivec(3)),ivec(11)))),j=floorF(at),x2=at-j;
                                const I m0=addi(mull(wrap(k),ivec(7)),mull(addi(toI(j),ivec(a.step[z]+64)),ivec(13)));const F lower=tile((m0)),upper=tile((addi(m0,ivec(13))));
                                up=(upper-lower)*(6.f*x2*(1.f-x2)*rise);return lower+(upper-lower)*(x2*x2*(3.f-2.f*x2));
                            };
                            const bool edge=any(r<1.f);      // away from every edge only the block itself counts: the neighbour and the crack need no reading
                            const F own=stand(b,ownUp);F next=own,deep(0.f);nextUp=ownUp;if(edge){next=stand(n,nextUp);deep=(.5f+.5f*tile((addi(mull(c,ivec(5)),ivec(19)))))*OPEN[z];}
                            const F c0=TURN[z]*tile((addi(mull(wrap(b),ivec(11)),ivec(37))));F c1=c0;if(edge)c1=TURN[z]*tile((addi(mull(wrap(n),ivec(11)),ivec(37))));
                            const F A=STAND[z]*own+c0*(x-.5f),B=STAND[z]*next+c1*(x-.5f+sel(low,F(1.f),F(-1.f)));
                            D=D+(seen*(B+(A-B)*m-deep*(1.f-r)*(1.f-r))+(1.f-seen)*mean);
                            if constexpr(grad)if(hidden){      // depth of the crack, and of a corner beside a block that stands out, against its width; finer than the pixel: their mean
                                const F e=1.f-r,e2=e*e,pit=deep*e2*e2*sat(.10f+1.8f*absF(A-B)*(1.f/STAND[z]))+.5f*hi(0.f,B-A)*e2*e;
                                open=open*(1.f-(seen*(pit/(pit+.06f*SPAN[z]))+(1.f-seen)*DIM));
                            }
                            F here(0.f),there(0.f);
                            if(z==1){here=tile((addi(mull(b,ivec(3)),ivec(29))));there=edge?tile((addi(mull(n,ivec(3)),ivec(29)))):here;slip=mask(seen*SLIP*(there+(here-there)*m),shifted>0.f);}
                            if constexpr(grad){
                                Dh=Dh+seen*STAND[z]*(nextUp+(ownUp-nextUp)*m);
                                const F dr=mask(sel(low,F(1.f/LIP),F(-1.f/LIP)),r<1.f),dt=seen*(c1+(c0-c1)*m+dr*((A-B)*3.f*y*(1.f-y)+2.f*deep*(1.f-r))),dw=dt*(WAVER*s1)*bend(w);
                                if(z==1){const F ds=mask(seen*dr*SLIP*(here-there)*3.f*y*(1.f-y),shifted>0.f),dq=ds*(WAVER*s1)*bend(w);slipU=ds*(JC[z]*s0)-dq*JS[z];slipV=ds*(JS[z]*s0)+dq*JC[z];}
                                Du=Du+dt*(JC[z]*s0)-dw*JS[z];Dv=Dv+dt*(JS[z]*s0)+dw*JC[z];Dh=Dh+dt*(LEAN[z]*s0);
                            }
                        }
                        const F tilt=F(q.beds)*sheer(gu*gu+gv*gv)*lo(F(MOSTSLOPE),sqrtF(gu*gu+gv*gv));
                        h=h+tilt*D;
                        if constexpr(grad)if(hidden)*hidden=mask(sheer(gu*gu+gv*gv)*(1.f-open),gu*gu+gv*gv>FROM);
                        if constexpr(grad){
                            const F g2=gu*gu+gv*gv,g1=sqrtF(g2),x3=sat((g2-FROM)*OVER);      // change of tilt with the square of the slope
                            const F dt=F(q.beds)*(6.f*x3*(1.f-x3)*OVER*lo(F(MOSTSLOPE),g1)+mask(sheer(g2)*.5f/hi(1.e-3f,g1),g1<MOSTSLOPE))*2.f*D;
                            const F more=1.f+tilt*Dh,ku=dt*(gu*twist[0]+gv*twist[1]),kv=dt*(gu*twist[1]+gv*twist[2]);
                            gu=gu*more+tilt*Du+ku;gv=gv*more+tilt*Dv+kv;
                        }
                    }
                    if(any(footprint<BED[0]*.6f)){
                        g=g*(.72f+.28f*bow(frac(a.more[0]+du*SU[0]+dv*SV[0])))*(.86f+.14f*bow(frac(a.more[1]+du*SU[1]+dv*SV[1])));
                        // Average the two complete bed profiles, including
                        // their derivatives. Interpolating the phase itself
                        // would drag the steps through the rock.
                        auto profile=[&](F displacement,F dx,F dy,F& h,F& gu,F& gv){
                            F fold=DIP*dv+displacement,fu=dx,fv=DIP+dy,step=0,steep=0;
                            for(int z=0;z<FOLDS;z++){
                                F t=frac(a.fold[z]+du*FU[z]+dv*FV[z]);
                                fold=fold+FOLD[z]*bow(t);
                                if constexpr(grad){F d=FOLD[z]*bend(t);fu=fu+d*FU[z];fv=fv+d*FV[z];}
                            }
                            for(int z=0;z<BEDS;z++){
                                F t=frac(a.bed[z]+(h+fold)*(1.f/BED[z])),seen=1.f-smooth(.25f,.6f,footprint*(1.f/BED[z]));
                                const float side=blocks?FACE[z]:1.f;step=step+seen*(side*RISE[z]*BED[z])*bow(t);
                                if constexpr(grad)steep=steep+seen*(side*RISE[z])*bend(t);
                            }
                            h=h+g*step;
                            if constexpr(grad){steep=steep*g;gu=gu+(gu+fu)*steep;gv=gv+(gv+fv)*steep;}
                            if(any((footprint<1.6f)&(exposure>0.f))){
                                const scarp::Weather w=scarp::relief<grad>(a.scarp,du,dv,h+fold,footprint,exposure,int(q.kind),q.body);
                                h=h+w.relief;
                                if constexpr(grad){gu=gu+w.du+w.dz*(gu+fu);gv=gv+w.dv+w.dz*(gv+fv);}
                            }
                        };
                        F base=h,baseU=gu,baseV=gv;
                        profile(slip,slipU,slipV,h,gu,gv);
                        const auto partial=(shifted>0.f)&(shifted<1.f);
                        if(blocks&&any(partial)){
                            profile(F(0.f),F(0.f),F(0.f),base,baseU,baseV);
                            h=sel(partial,mix(base,h,shifted),h);
                            if constexpr(grad){
                                gu=sel(partial,mix(baseU,gu,shifted),gu);
                                gv=sel(partial,mix(baseV,gv,shifted),gv);
                            }
                        }
                    }
                }
            }
            if(skin){
                const F exposure=sheer(gu*gu+gv*gv);
                if(any((footprint<1.6f)&(exposure>0.f))){
                    const auto w=scarp::relief<grad>(a.scarp,du,dv,h+DIP*dv,footprint,exposure,int(q.kind),q.body);
                    h=h+w.relief;
                    if constexpr(grad){gu=gu+w.du+w.dz*gu;gv=gv+w.dv+w.dz*(gv+DIP);}
                }
            }
            layer=layer+h+a.offset;
            if constexpr(grad)slope=slope+V(a.e)*gu+V(a.f)*gv;
        });
    }
};
} // namespace peri::ranges
