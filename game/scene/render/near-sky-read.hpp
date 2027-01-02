// Reading the file of near-sky.hpp. planets/simulate/near_sky.hpp says what lies where; these heads are the same.
// Every cell of the weather is one piece of sky: a tile laid on the ground there, turned with the wind, drifting with it,
// with its base at the height where the air of that place makes cloud. Beside its cell a piece fades: its clouds shrink
// one after the other, the weakest first, while those of the next piece stand already. The same rule leaves as many
// clouds as the weather has cover.
namespace nearsky {
#include "cloud-shadow.hpp"
#include "sky-support.hpp"
// The cube pushed onto a sphere, as in planets/state/sphere.hpp.
namespace cube {
struct D {double x,y,z;};
inline D operator+(D a,D b){return {a.x+b.x,a.y+b.y,a.z+b.z};}inline D operator-(D a,D b){return {a.x-b.x,a.y-b.y,a.z-b.z};}inline D operator*(D a,double s){return {a.x*s,a.y*s,a.z*s};}
inline double dot(D a,D b){return a.x*b.x+a.y*b.y+a.z*b.z;}inline D cross(D a,D b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}inline D unit(D a){return a*(1/std::sqrt(dot(a,a)));}
constexpr D out[6]={{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}},right[6]={{0,1,0},{0,-1,0},{-1,0,0},{1,0,0},{0,1,0},{0,1,0}},up[6]={{0,0,1},{0,0,1},{0,0,1},{0,0,1},{-1,0,0},{1,0,0}};
inline D direction(int f,double a,double b){return unit(out[f]+right[f]*std::tan(M_PI/4*a)+up[f]*std::tan(M_PI/4*b));}
struct Spot {int face;double a,b;};
inline Spot locate(D d){const double x=std::fabs(d.x),y=std::fabs(d.y),z=std::fabs(d.z);const int f=x>=y&&x>=z?(d.x>0?0:1):y>=z?(d.y>0?2:3):(d.z>0?4:5);const double n=dot(d,out[f]);return {f,4/M_PI*std::atan(dot(d,right[f])/n),4/M_PI*std::atan(dot(d,up[f])/n)};}
}
struct Kind {int32_t n,m,levels,span;float wide,step,floor,most,cover,high;int32_t N,M;int64_t bricks[6],cells[6],light,columns;uint8_t need[256];};
struct Head {char magic[8];int32_t kinds,weather;int64_t map,bytes;double time;Kind kind[16];int64_t eddies;};
struct Place {uint8_t kind,cover,base,turn,highCover,highBase,stretch,highThick;int8_t wind[4];};
constexpr float sea=.00779f,ball=10.f+sea,cell=15.35e3f,widest=.26f;   // m to a cell of the weather; in cells, how far beyond its own a piece may reach
// A piece: its middle, the way its x runs in cells for each 1000 km, where in the tile its middle lies, how that moves
// each second, how many of its clouds stand in the 3 x 3 cells round it, height of the base over the
// sea, cells upward for each 1000 km.
struct alignas(64) Piece {float middle[3],along[3],from[2],drift[2];float above,height;uint16_t rotation;int8_t turn[2];float base,rise;uint32_t tag;};
static_assert(sizeof(Piece)==64);
// Fade the extra margin at full cover. Otherwise the highest ranks lose
// up to 42 density units one float below saturation and regain them all
// on the next float. Keep the original curve wherever the threshold fits.
static inline F rankLoss(F rank,F c){
    const F onset=rank*(1/255.f)+.06f;
    const F limit=onset-hi(0.f,onset-1.f)*smooth(.94f,1.f,c);
    return sel(c<1.f,hi(0.f,limit-c)*700.f,hi(F(-24.f),(1.f-c)*24.f));
}
// Fine and projected rays share a condensate law. At saturation the
// parcel retains the full simulated depth. Entrainment by unsaturated
// air changes both occupied volume and load in the remaining volume.
// The stored signal is the square root of extinction. Both liquid and
// precipitation inherit the same available fraction of the parcel.
template<class T> static inline T loadFraction(T humidity){
    return humidity*humidity;
}
// Rank-conditioned transmission from the full-resolution material. This is
// the horizontal tail of the same volume, in its own moving coordinates.
// For each rank, multiply through a fine column first. Only afterwards may
// neighbouring columns be averaged. P(z) is transmission from the top to z,
// so P(z)/P(z+1) can be used along a ray in the interval between two stops.
struct Projection {
    static constexpr int logWidth=4,width=1<<logWidth,depth=16,knots=145,slots=8;
    // Before the projected footprint spans a block, ordinary volumetric
    // filtering resolves the depth and the variation of the local weather.
    // The detector first widens to its support on the shared direction
    // grid. Project the material and its sunlight together in that cone.
    static constexpr float end=cell*1.e-6f/width,begin=end*.75f;
    static constexpr float startBlend=end*0.5f,endBlend=end*0.75f;
    static constexpr float nearCells=8.f,farCells=16.f;
    static constexpr float layerTop=sea+.020f;
    // The rank curve in the file is in units of 2/255. Below saturation
    // loss changes quickly. Keep every stored rank there and saturation
    // itself. Above it the signed deficit has a gentle, linear slope.
    static constexpr float at(int r){return r<128?r*(2.f/255.f):1.f+(r-128)*(1.f/16.f);}
    alignas(64) int start[16*slots]={},last[16]={},layers[16]={},enabled[16]={};
    std::vector<uint16_t> sigma;
    static constexpr double scale=6400.;
    static int coded(double transmittance){
        return transmittance>=1.?0:int(.5-scale*std::log(std::max(1.e-30,transmittance)));
    }
    // Leave small or incompatible archives on the native reader. Both
    // reductions need identical horizontal and vertical extents.
    static bool supports(const Kind& q){
        return q.n>=width&&!(q.n&(q.n-1))&&q.n/width<(1<<slots)&&
               q.m>depth&&q.N*4==q.n&&q.M*4==q.m;
    }
    void reserve(const Head& h){
        size_t count=0;
        for(const auto& q:h.kind)if(supports(q))
            for(int w=q.n/width;w;w/=2)
                count+=size_t(w)*w*((q.m+depth-1)/depth)*knots;
        sigma.reserve(count);
    }
    void build(int k,const Kind& q,const std::vector<double>& finer){
        if(!supports(q))return;
        const int W=q.n/width,D=(q.m+depth-1)/depth;
        int octave=0;while((W>>octave)>1)octave++;
        if(octave>=slots||W*width!=q.n)return;
        enabled[k]=-1;layers[k]=D;last[k]=octave;
        constexpr int per=knots;
        std::vector<double> pass(size_t(W)*W*D*per);
        for(int y=0;y<W;y++)for(int x=0;x<W;x++){
            const int a=(2*y*(W*2)+2*x)*D*per,b=(y*W+x)*D*per;
            for(int i=0;i<D*per;i++)
                pass[b+i]=finer[a+i]+finer[a+D*per+i]+finer[a+2*W*D*per+i]+finer[a+(2*W+1)*D*per+i];
        }
        // Every level carries the same rays from the top of the atmosphere.
        // Never allow light to change columns between two depth intervals.
        double area=width*width;
        int w=W;
        for(int l=0;l<=octave;l++,w/=2,area*=4.){
            start[k*slots+l]=int(sigma.size());
            const size_t n=size_t(w)*w*D*per;
            sigma.resize(sigma.size()+n);
            auto* out=sigma.data()+start[k*slots+l];
            for(int p=0;p<w*w;p++)for(int z=0;z<D;z++){
                const int off=(p*D+z)*per;
                for(int r=0;r<per;r++){
                    const double a=pass[off+r],b=z+1<D?pass[off+per+r]:area;
                    out[off+r]=uint16_t(std::clamp(coded(a/area)-coded(b/area),0,65535));
                }
            }
            if(w<=1)break;
            for(int y=0;y<w/2;y++)for(int x=0;x<w/2;x++){
                const int a=(2*y*w+2*x)*D*per,b=(y*(w/2)+x)*D*per;
                for(int e=0;e<D*per;e++)pass[b+e]=pass[a+e]+pass[a+D*per+e]+pass[a+w*D*per+e]+pass[a+(w+1)*D*per+e];
            }
        }
    }
};
// Use the same physical aperture and depth intervals as Projection. The
// sun, sky and reflected light of a fine sample count with the fraction
// of the incident column that sample removes. Clear air has zero weight.
// The archive stays in its own coordinates and solar headings.
struct Sunlight {
    static constexpr int width=Projection::width,depth=Projection::depth,channels=77,stride=80;
    static_assert(width==16&&(depth==16||depth==8));
    alignas(64) int start[16*8]={},last[16]={};
    std::vector<uint8_t> bytes;
    void reserve(const Head& h){
        size_t count=0;
        for(const auto& q:h.kind)if(Projection::supports(q))
            for(int w=q.n/width;w;w/=2)count+=size_t(w)*w*((q.m+depth-1)/depth)*stride;
        bytes.reserve(count);
    }
    void build(int k,const Kind& q,const uint8_t* file){
        if(!Projection::supports(q))return;
        const int W=q.n/width,D=(q.m+depth-1)/depth;
        if(!W||D<2)return;
        const auto bricks=reinterpret_cast<const int32_t*>(file+q.bricks[0]);
        const auto fine=reinterpret_cast<const int8_t*>(file+q.cells[0]);
        const auto sun=file+q.light;
        const float unit=q.most*q.step/(127.f*127.f);

        // Store unnormalised sums until the last reduction. No previously
        // encoded layer contributes to a coarser one.
        constexpr int per=channels+1;
        std::vector<float> flux(size_t(W)*W*D*per);
        #pragma omp parallel for schedule(static)
        for(int p=0;p<W*W;p++){
            const int X=p%W*width,Y=p/W*width;
            float pass[width*width];std::fill_n(pass,width*width,1.f);
            for(int slab=D-1;slab>=0;slab--){
                const int Z=slab*depth;
                // This stencil includes both trilinear neighbours of
                // every fine voxel, including texels across a tile edge.
                constexpr int n=width/4+2,m=depth/4+2;
                float weight[n*n*m]={},clear[n*n*m]={};
                for(int j=std::min(q.m-Z,depth)-1;j>=0;j--){
                    const int z=Z+j;
                    // In the final half of the last sunlight block the
                    // direct beam reaches clear sky at the cloud top.
                    const float sky=std::clamp(1.f+.5f*(z+.5f-q.m),0.f,1.f);
                    const float az=(j+.5f)*.25f+.5f;const int iz=int(az);const float fz=az-iz;
                    for(int y=0;y<width;y++)for(int x=0;x<width;x+=8){
                        const int id=bricks[(z/8*(q.n/8)+(Y+y)/8)*(q.n/8)+(X+x)/8];
                        if(id<0)continue;
                        const float ay=(y+.5f)*.25f+.5f;const int iy=int(ay);const float fy=ay-iy;
                        const auto row=fine+1458*id+2*((z%8*9+y%8)*9);
                        for(int i=0;i<8;i++){
                            const float t=std::max(0,int(row[2*i])),rain=row[2*i+1]*.1f;
                            const float a=t+16.f*std::min(1.f,t*.25f);
                            if(a<=0.f&&rain==0.f)continue;
                            float& available=pass[y*width+x+i];
                            const float share=q.cover>=1.f?std::min(1.f,t*.05f):1.f;
                            const float lost=available*(-std::expm1(-unit*(a*a*share+rain*rain)));
                            available-=lost;
                            if(lost<=0.f)continue;
                            const float ax=(x+i+.5f)*.25f+.5f;const int ix=int(ax);const float fx=ax-ix;
                            for(int l=0;l<8;l++){
                                const int e=((iz+(l>>2))*n+iy+(l>>1&1))*n+ix+(l&1);
                                const float shade=lost*(l&4?fz:1.f-fz)*(l&2?fy:1.f-fy)*(l&1?fx:1.f-fx);
                                weight[e]+=shade;
                                clear[e]+=sky*shade;
                            }
                        }
                    }
                }
                auto out=flux.data()+size_t(slab*W*W+p)*per;
                for(int i=0;i<n*n*m;i++){
                    const float part=weight[i];if(part<=0.f)continue;
                    const int z=std::clamp(Z/4+i/(n*n)-1,0,q.M-1);
                    const int y=(Y/4+i/n%n-1)&(q.N-1),x=(X/4+i%n-1)&(q.N-1);
                    const auto e=sun+channels*((z*q.N+y)*q.N+x);
                    for(int c=0;c<channels;c++)out[c]+=part*float(e[c]);
                    if(clear[i]>0.f)for(int c=0;c<75;c+=3)out[c]+=clear[i]*(255.f-float(e[c]));
                    out[channels]+=part;
                }
            }
        }
        int w=W;
        for(int l=0;w&&l<8;l++,w/=2){
            last[k]=l;start[k*8+l]=int(bytes.size());
            bytes.resize(bytes.size()+size_t(w)*w*D*stride);
            auto* next=bytes.data()+start[k*8+l];
            for(int p=0;p<w*w*D;p++){
                const auto* in=flux.data()+size_t(p)*per;
                auto* out=next+size_t(p)*stride;
                const float mass=in[channels];
                if(mass>0.f){
                    const float scale=1.f/mass;
                    for(int c=0;c<channels;c++){
                        float v=in[c]*scale;

                        out[c]=uint8_t(std::clamp(int(v+.5f),0,255));
                    }
                    const int quant=std::clamp(int(.5f+mass*(65535.f/float((width<<l)*(width<<l)))),1,65535);
                    out[77]=uint8_t(quant);out[78]=uint8_t(quant>>8);
                }
            }
            if(w==1)break;
            const int half=w/2;
            for(int z=0;z<D;z++)for(int y=0;y<half;y++)for(int x=0;x<half;x++){
                const int a=((z*w+y*2)*w+x*2)*per,b=((z*half+y)*half+x)*per;
                for(int e=0;e<per;e++)flux[b+e]=flux[a+e]+flux[a+per+e]+flux[a+w*per+e]+flux[a+(w+1)*per+e];
            }
        }
    }
};
#include "cloud-pressure.hpp"
// The first angular footprints are small enough that the vast majority
// of their pressure profiles are completely transparent. Retain all the
// physical knots. Store only the interval on which extinction is nonzero.
// One block contains four 4x4 beams plus their common 8x8 parent.
struct Interior {
    static constexpr int width=4,depth=4,knots=Projection::knots;
    static constexpr double scale=Projection::scale;
    alignas(64) int first[16]={},coarse[16]={},available[16]={};
    std::vector<uint32_t> ranges,base;
    PressureField extinction;
    // The compressed size is known only after integrating a column.
    // Allocate scratch without committing unused cells. Release it before
    // the first frame and leave no allocator arenas per startup thread.
    struct Scratch {
        uint16_t* data=nullptr;
        size_t size=0;
        int stride=0,blocks=0;
        void release(){
            if(data){::munmap(data,size);data=nullptr;}
        }
        ~Scratch(){release();}
    } temp[16];
    void reserve(const Head& h){
        size_t rows=0,blocks=0;
        for(const auto& q:h.kind)if(Projection::supports(q)){
            blocks+=size_t(q.n/8)*(q.n/8);
            rows+=size_t(q.n/8)*(q.n/8)*5*q.M;
        }
        ranges.reserve(rows);base.reserve(blocks);
    }
    void seal(){
        size_t count=0;
        for(const auto b:base)count+=b;
        auto chunks=[&](auto append){
            for(int k=0;k<16;k++){
                const auto& t=temp[k];
                for(int p=0;p<t.blocks;p++){
                    const auto n=base[coarse[k]+p];
                    const uint16_t* a=t.data+size_t(p)*t.stride;
                    if(n&&!append(a,n))return false;
                }
            }
            const uint16_t guard[2]={};
            return append(guard,2);
        };
        extinction.prepare(count+2,width,depth,knots,chunks);
        uint32_t offset=0;
        for(auto& n:base){const auto step=n;n=offset;offset+=step;}
        for(auto& t:temp)t.release();
    }
    std::vector<double> build(int k,const Kind& q,const uint8_t* file,bool continuous,bool mixed){
        if(!Projection::supports(q))return {};
        const int W=q.n/8,D=q.M;
        if(size_t(D)*5*(knots+2)>65535)throw std::runtime_error("Atmospheric layer exceeds packed range");
        auto& t=temp[k];t.stride=5*D*knots;t.blocks=W*W;
        t.size=size_t(t.stride)*t.blocks*sizeof(uint16_t);
        void* scratch=::mmap(nullptr,t.size,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE,-1,0);
        if(scratch==MAP_FAILED)throw std::runtime_error("Cannot allocate sky reduction scratch");
        t.data=static_cast<uint16_t*>(scratch);
        coarse[k]=int(base.size());first[k]=int(ranges.size());available[k]=-1;
        ranges.resize(ranges.size()+size_t(W)*W*5*D);
        base.resize(base.size()+size_t(W)*W);
        const int heights=(q.m+Projection::depth-1)/Projection::depth;
        std::vector<double> partial(size_t(W)*W*heights*knots);
        const auto bricks=reinterpret_cast<const int32_t*>(file+q.bricks[0]);
        const auto fine=reinterpret_cast<const int8_t*>(file+q.cells[0]);
        const auto columns=file+q.columns;
        const float unit=q.most*q.step/(127.f*127.f);
        constexpr int per=knots;
        constexpr int sub=128;
        alignas(64) float retained[per];
        for(int r=0;r<per;r++){
            const float a=mixed?loadFraction(std::min(1.f,Projection::at(r))):1.f;
            retained[r]=a*a;
        }
        std::vector<float> losses(256*sub);
        for(int r=0;r<sub;r+=16){
            F coverage;
            for(int j=0;j<16;j++)coverage.v[j]=Projection::at(r+j);
            for(int byte=0;byte<256;byte++)
                _mm512_storeu_ps(losses.data()+byte*sub+r,rankLoss(F(float(byte)),coverage).v);
        }
        #pragma omp parallel
        {
        std::vector<double> pass(size_t(D)*2*per);
        #pragma omp for schedule(static)
        for(int p=0;p<W*W;p++){
            auto* out=t.data+size_t(p)*t.stride;
            unsigned used=0;
            auto* index=ranges.data()+first[k]+p*5*D;
            auto* values=pass.data();
            auto* combined=values+D*per;
            std::fill_n(combined,D*per,0.);
            for(int child=0;child<5;child++){
            const int X=p%W*8+(child&1)*4,Y=p/W*8+(child&2)*2;
            if(child<4){
            std::fill_n(values,D*per,0.);
            for(int y=Y;y<Y+width;y++)for(int x=X;x<X+width;x++){
                float gap[per],tau[per]={},rain[per];
                const float fx=(float(x)+.5f)*.25f-.5f,fy=(float(y)+.5f)*.25f-.5f;
                const int ix=int(std::floor(fx)),iy=int(std::floor(fy));
                const float a=fx-ix,b=fy-iy;
                const float* place[4];
                for(int j=0;j<4;j++){
                    const int i=((iy+(j>>1))&(q.N-1))*q.N+((ix+(j&1))&(q.N-1));
                    place[j]=losses.data()+sub*columns[4*i+2];
                }
                for(int r=0;r<per;r++){
                    const float c=Projection::at(r),v=1.f-c;
                    if(c>=1.f)gap[r]=24.f*v;
                    else if(continuous)gap[r]=128.f*(v*v);
                    else gap[r]=(1-b)*((1-a)*place[0][r]+a*place[1][r])+b*((1-a)*place[2][r]+a*place[3][r]);
                    rain[r]=.1f*std::clamp(1.f-gap[r]*(1.f/90.f),0.f,1.f);
                }
                for(int z=q.m-1;z>=0;z--){
                    const int id=bricks[(z/8*(q.n/8)+y/8)*(q.n/8)+x/8];
                    if(id>=0){
                        const auto* v=fine+1458*id+2*((z%8*9+y%8)*9+x%8);
                        if(v[0]>-26||v[1]>0){
                            const float dry=v[0],wet=v[1];
                            #pragma omp simd
                            for(int r=0;r<per;r++){
                                const float t=std::max(0.f,dry-gap[r]);
                                const float density=t+16.f*std::min(1.f,t*.25f);
                                const float share=q.cover>=1.f?std::min(1.f,t*.05f):1.f;
                                const float drops=wet*rain[r];
                                tau[r]+=(density*density*share+drops*drops)*retained[r];
                            }
                        }
                    }
                    if(z%depth==0){
                        auto* row=values+(z/depth)*per;
                        for(int r=0;r<per;r++)row[r]+=tau[r]>0.f?std::exp(-unit*tau[r]):1.;
                    }
                }
            }
            for(int j=0;j<D*per;j++)combined[j]+=values[j];
            }else values=combined;
            const double area=child==4?64.:16.;
            int top[per]={};
            for(int z=D-1;z>=0;z--){
                int lo=per,hi=-1;uint16_t active[per];
                const auto* beam=values+z*per;
                // Quantise the cumulative depth, then difference. Rounding
                // errors telescope along the ray instead of accumulating
                // with layer count. If a single interval saturates, its
                // residual transmission is already below exp(-10.23).
                for(int r=0;r<per;r++){
                    const double ratio=beam[r]/area;
                    const int value=Projection::coded(ratio);
                    const int delta=std::min(65535,std::max(0,value-top[r]));
                    top[r]=value;active[r]=uint16_t(delta);
                    if(delta){hi=r;lo=std::min(lo,r);}
                }
                if(hi<lo)continue;
                // Upper and lower rank neighbours are read as one word.
                const bool low=lo>0,high=hi+1<per;
                const int start=lo-int(low),last=hi+int(high);
                const uint32_t here=used+per-start;
                index[child*D+z]=here|(uint32_t(start)<<16)|(uint32_t(last)<<24);
                std::copy(active+start,active+last+1,out+used);
                used+=last-start+1;
            }
            }
            base[coarse[k]+p]=used;
            // Keep the unquantised energy for coarser footprints.
            for(int z=0;z<heights;z++)
                std::copy_n(combined+z*(Projection::depth/depth)*per,per,
                            partial.data()+(p*heights+z)*per);
        }
        }
        return partial;
    }
};
// Spectrum of a ray's native vertical coverage at saturation.  The
// derivatives span both air boundaries of a column, including gaps
// between sparse bricks. Read only the simulation's base voxels.
struct Spectrum {
    double mass=0.,gradient=0.,curvature=0.;
    float offset=0;
    void measure(const Kind& q,const uint8_t* file){
        if(!q.n||!q.m)return;
        const int n=q.n,w=n/8;
        const auto* bricks=reinterpret_cast<const int32_t*>(file+q.bricks[0]);
        const auto* voxels=reinterpret_cast<const int8_t*>(file+q.cells[0]);
        const double base=-q.floor/q.step;
        const double gain=q.most*q.step/(127.*127.);
        // Use the loss of transmission across one cell. Opaque
        // columns contribute their saturated optical response.
        std::vector<float> lookup(65536);
        for(int i=0;i<65536;i++){
            const double t=std::max(0,int(int8_t(i&255))),rain=int8_t(i>>8)*.1;
            const double a=t+std::min(16.,4.*t);
            const double wet=q.cover>=1.f?std::min(1.,t*.05):1.;
            lookup[i]=float(-std::expm1(-gain*(a*a*wet+rain*rain)));
        }
        double total=0,moment=0,E=0,C=0,D=0;
        for(int z=0;z<q.m;z++){
            uint64_t layer=0;
            for(int y=0;y<n;y++)for(int x=0;x<n;x+=8){
                const int id=bricks[(z/8*w+y/8)*w+x/8];if(id<0)continue;
                const auto* row=voxels+1458*id+2*((z%8)*9+y%8)*9;
                const int other=(z+1==q.m)?-1:(z%8==7?bricks[((z+1)/8*w+y/8)*w+x/8]:id);
                const auto* above=other>=0?voxels+1458*other+2*(((z+1)%8)*9+y%8)*9:nullptr;
                const int next=(z+2>=q.m)?-1:(z%8>=6?bricks[((z+2)/8*w+y/8)*w+x/8]:id);
                const auto* beyond=next>=0?voxels+1458*next+2*(((z+2)%8)*9+y%8)*9:nullptr;
                for(int j=0;j<8;j++){
                    int t=std::max(0,int(row[2*j]));t+=std::min(4*t,16);
                    layer+=t*t;
                    auto density=[&](const int8_t* p){
                        uint16_t code=0;
                        if(p)std::memcpy(&code,p+2*j,2);
                        return double(lookup[code]);
                    };
                    const double a=density(row),b=density(above);
                    E+=a*a; C+=a*b; D+=a*density(beyond);
                }
            }
            if(z+.5>=base){total+=layer;moment+=layer*(z+.5-base);}
        }
        offset=total?float(moment/total):0.f;
        mass=E/(n*n); gradient=2.*(E-C)/(n*n);
        // Sum the squared second difference with clear air outside
        // both ends. D is the autocorrelation at a lag of two cells.
        curvature=std::max(0.,6.*E-8.*C+2.*D)/(n*n);
    }
};

// Integrated squared opacity and its first two vertical differences.
// The energy has one factor of length. Each squared derivative removes
// two such factors. Apply the physical stretch before reducing the
// profiles in map order, independent of the loader thread count.
struct Bandwidth {
    double mass=0.,gradient=0.,curvature=0.;
    float top=0.f;
    void include(const Spectrum& s,float thickness,float height,int coverage){
        top=std::max(top,height);
        if(coverage&&thickness>0.f){
            mass+=coverage*s.mass*thickness;
            gradient+=coverage*s.gradient/thickness;
            curvature+=coverage*s.curvature/(double(thickness)*thickness*thickness);
        }
    }
    void add(const Bandwidth& b){
        mass+=b.mass;gradient+=b.gradient;curvature+=b.curvature;
        top=std::max(top,b.top);
    }
    // RMS angular frequency divided by pi gives half-periods per
    // megametre. For a tangent ray use the spectrum of the edge itself.
    float edgeRate()const{
        return gradient>0.?float(1.e6*std::sqrt(curvature/gradient)/M_PI):0.f;
    }
    float rate()const{
        return mass>0.?float(1.e6*std::sqrt(std::max(gradient,0.)/mass)/M_PI):0.f;
    }
};
struct Sky {
    Interior inner_;
    alignas(64) int firstBrick[16]={};
    // Conservative material support for interpolated voxels. Each
    // block includes the extra positive face on all three axes. The
    // dry sentinel is valid even for a fully humidified parcel.
    static constexpr int blockBits=2;
    alignas(64) int firstSpan[16]={},wordOrigin[16]={};
    std::vector<uint32_t> spans;
    void reserveSpans(const Head& h){
        size_t size=0;
        for(const Kind& q:h.kind)if(q.n){
            const int w=q.n>>blockBits;
            const int d=((q.m+7)/8)*(8>>blockBits);
            size+=size_t(w)*w*d;
        }
        spans.reserve(size);
    }
    void spanData(int k,const Kind& q,const uint8_t* file){
        if(!q.n)return;
        constexpr int bits=blockBits,side=1<<bits,log=3-bits;
        const int W=q.n>>bits,D=((q.m+7)/8)*(8>>bits),count=W*W*D;
        const auto* src=reinterpret_cast<const int32_t*>(file+q.bricks[0]);
        const auto* data=reinterpret_cast<const int8_t*>(file+q.cells[0]);
        firstSpan[k]=int(spans.size());wordOrigin[k]=int(q.cells[0]/2);
        spans.resize(spans.size()+count);
        auto* map=spans.data()+firstSpan[k];
        #pragma omp parallel for schedule(static)
        for(int p=0;p<count;p++){
            const int x=p%W,y=(p/W)%W,z=p/(W*W);
            const int i=src[((z>>log)*(W>>log)+(y>>log))*(W>>log)+(x>>log)];
            if(i<0){map[p]=0;continue;}
            constexpr int mask=(1<<log)-1;
            const int off=((z&mask)*9+(y&mask))*9+(x&mask);
            const auto* first=data+1458ll*i+2*side*off;
            int upper=-128,rain=0;
            for(int j=0;j<=side;j++)for(int l=0;l<=side;l++)
                for(int r=0;r<=side;r++){
                    const auto* at=first+2*((j*9+l)*9+r);
                    upper=std::max(upper,int(at[0]));rain|=at[1];
                }
            if(rain)upper=std::max(upper,90);
            map[p]=unsigned(i)|(unsigned(std::max(0,upper+32))<<24);
        }
    }
    std::vector<int32_t> native;
    // Convert each populated native brick to its immutable absolute
    // word offset once, while retaining every negative clearance code.
    void prepare(int k,const Kind& q,const uint8_t* file){
        if(!q.n)return;
        const size_t count=size_t(q.n/8)*(q.n/8)*((q.m+7)/8);
        const auto* src=reinterpret_cast<const int32_t*>(file+q.bricks[0]);
        firstBrick[k]=int(native.size());
        native.resize(native.size()+count);
        for(size_t i=0;i<count;i++){
            const int32_t b=src[i];
            native[firstBrick[k]+i]=b<0?b:int32_t(q.cells[0]/2+729ll*b);
        }
    }
    Sunlight sunlight_;
    Projection columns_;
    const uint8_t* data=nullptr;Head head{};size_t bytes=0;
    alignas(64) int bricks[128]={},cells[128]={},n[16]={},m[16]={},N[16]={},M[16]={},columns[16]={},deepest[16]={};
    alignas(64) float gain[16]={},fade[16]={},low[16]={},reach[16]={},inside[16]={},wide[16]={},step[16]={},soft[16]={},most[16]={},first[16]={};float roof=0;std::vector<uint32_t> room,veil,weather,clearance,stencil;
    alignas(64) float rank[16*256+1]={};
    // A uniform marker with no column displacement denotes an unbroken
    // deck. Its rank table is a continuous humidity response measured
    // from all the native columns, not a cut through a second cloud map.
    alignas(64) int stratum[16]={};
    // The full-resolution optical depth is integrated down each
    // column before area reduction. Invert that same reduction here
    // so the requested cover and the rays see the same material.
    void invert(int k,const Kind& q,const std::vector<double>& columns){
        if(!stratum[k]||columns.empty())return;
        constexpr int per=Projection::knots;
        const int stride=((q.m+Projection::depth-1)/Projection::depth)*per;
        double area[per]={};
        for(size_t p=0;p<columns.size();p+=stride)
            for(int r=0;r<per;r++)area[r]+=columns[p+r];
        for(double& v:area)v=1.-v/(double(q.n)*q.n);
        auto* level=rank+256*k;
        level[0]=0.f;
        for(int j=1,r=1;j<256;j++){
            const double requested=std::min(j/255.,area[per-1]);
            while(r+1<per&&area[r]<requested)++r;
            const double t=std::clamp((requested-area[r-1])/std::max(1.e-12,area[r]-area[r-1]),0.,1.);
            level[j]=float(Projection::at(r-1)+t*(Projection::at(r)-Projection::at(r-1)));
        }
    }
    static bool humidity(const Kind& q,const uint8_t* file){
        if(!q.n||!q.N||q.cover<1.f)return false;
        const auto* columns=file+q.columns;
        for(int i=0;i<q.N*q.N;i++){
            const auto* c=columns+4*i;
            if(c[0]||c[1]||c[2]!=239)return false;
        }
        return true;
    }
    alignas(64) int light[16]={};
    // First vertical moment of resolved extinction above the cloud base.
    // Tile heights are converted through each location's actual vertical stretch.
    alignas(64) float massCentre[16]={};
    float radialFrequency=0.f,edgeFrequency=0.f;
    float envelope=0.f;
    // A vertical beam traverses a fixed column of the finest voxels. Multiply
    // within that column before averaging equal areas: averaging slabs first
    // would let a beam change columns between them. Quantise only for reading.
    // Preserve the signed clearance in air and the original rain column.
    static void filter(const Kind& q,uint8_t* file){
        if(!q.n||q.levels<2)return;
        float beam[128];
        const float unit=q.most*q.step/(127.f*127.f);
        for(int i=0;i<128;i++){const float t=float(i)+16.f*std::min(1.f,float(i)*.25f);beam[i]=std::exp(-unit*t*t);}
        int n=q.n,m=q.m;
        std::vector<float> prior(size_t(n)*n*m,1.f);
        const auto voxel=[&](int level,int id){return reinterpret_cast<int8_t*>(file+q.cells[level])+1458*id;};
        const auto bricks=reinterpret_cast<const int32_t*>(file+q.bricks[0]);
        for(int z=0;z<m;z++)for(int y=0;y<n;y++)for(int x=0;x<n;x+=8){
            const int id=bricks[(z/8*(n/8)+y/8)*(n/8)+x/8];if(id<0)continue;
            const auto v=voxel(0,id)+2*((z%8)*9+y%8)*9;
            float* row=prior.data()+(z*n+y)*n+x;
            for(int j=0;j<8;j++)row[j]=beam[std::max(0,int(v[2*j]))];
        }
        const int plane=q.n*q.n;
        for(int l=1;l<q.levels;l++){
            const int w=n/2,h=(m+1)/2,side=1<<l;
            std::vector<int8_t> density(size_t(w)*w*h);
            for(int z=0;z<h;z++){
                // Keep one beam per finest column, in place. The top slab can be
                // thinner than the others and has no cloud above it.
                float* slab=prior.data()+z*plane;
                const float* a=prior.data()+(2*z)*plane;
                if(z*2+1<m)for(int i=0;i<plane;i++)slab[i]=a[i]*a[i+plane];
                else if(a!=slab)std::copy_n(a,plane,slab);
                const float length=unit*float(std::min(side,q.m-z*side));
                for(int y=0;y<w;y++)for(int x=0;x<w;x++){
                    float sum=0;
                    for(int j=0;j<side;j++){
                        const float* row=slab+(y*side+j)*q.n+x*side;
                        for(int i=0;i<side;i++)sum+=row[i];
                    }
                    const float t=std::min(1.f,sum/float(side*side));
                    const float d=std::sqrt(-std::log(std::max(t,1.e-24f))/length);
                    density[(z*w+y)*w+x]=int8_t(std::min(127.f,(d>=20.f?d-16.f:.2f*d)+.5f));
                }
            }
            // Write the periodic halo as well. This is a private mapping sealed before publication.
            const auto map=reinterpret_cast<const int32_t*>(file+q.bricks[l]);
            for(int k=0;k<h;k+=8)for(int j=0;j<w;j+=8)for(int i=0;i<w;i+=8){
                const int id=map[(k/8*(w/8)+j/8)*(w/8)+i/8];if(id<0)continue;
                auto v=voxel(l,id);
                for(int z=0;z<=8&&k+z<h;z++)for(int y=0;y<=8;y++){
                    const int r=((k+z)*w+((j+y)&(w-1)))*w;
                    for(int x=0;x<=8;x++,v+=2)if(*v>0)*v=density[r+((i+x)&(w-1))];
                }
            }
            n=w;m=h;
        }
    }

    // The projected hierarchy was built from level zero. Its reader
    // never addresses file-backed legacy volume levels. Drop those
    // clean pages after construction, including no live light, weather,
    // rank or turbulence data even when the file interleaves sections.
    void releaseLegacy(void* file)const{
        for(int k=0;k<16;k++){
            const auto& q=head.kind[k];
            if(!columns_.enabled[k]||q.levels<2)continue;
            int64_t lo=q.bricks[1],hi=head.bytes;
            if(lo<=q.cells[0]||lo<=0||lo>=hi)continue;
            auto protect=[&](int64_t start){if(start>=lo)hi=std::min(start,hi);};
            protect(head.map);protect(head.eddies);
            for(const auto& place:head.kind)if(place.n){
                protect(place.light);protect(place.columns);
                if(&place!=&q){protect(place.bricks[0]);protect(place.cells[0]);}
            }
            // All blocks in the current archive are page-aligned.
            // If a future archive is not, retain the two partial pages.
            lo=(lo+4095)&~int64_t(4095);hi&=~int64_t(4095);
            if(hi>lo&&hi<=head.bytes)
                ::madvise(static_cast<uint8_t*>(file)+lo,size_t(hi-lo),MADV_DONTNEED);
        }
    }
    explicit Sky(const char* path){
        if(!path||!*path)return;
        const int fd=::open(path,O_RDONLY);struct stat st{};
        if(fd<0||fstat(fd,&st)||size_t(st.st_size)<sizeof head)throw std::runtime_error("PERI_NEAR_SKY cannot be read");
        void* all=mmap(nullptr,size_t(st.st_size),PROT_READ|PROT_WRITE,MAP_PRIVATE,fd,0);::close(fd);if(all==MAP_FAILED)throw std::runtime_error("PERI_NEAR_SKY cannot be mapped");
        std::memcpy(&head,all,sizeof head);bytes=size_t(st.st_size);madvise(all,bytes,22);   // MADV_POPULATE_READ: the pages are there before 16 threads ask for them one by one
        if(std::memcmp(head.magic,"CWNEAR05",8)||head.bytes!=st.st_size){munmap(all,bytes);throw std::runtime_error("PERI_NEAR_SKY is no file of this version");}
        tangent.resize(head.weather+1);
        for(int i=0;i<=head.weather;i++)
            tangent[i]=std::tan(M_PI/4.*((2*i+1)/double(head.weather)-1.));
        // The source is still hot from the initial sequential read.
        // Capture its identity before releasing any working pages.
        inner_.extinction.capture(static_cast<const uint8_t*>(all),bytes);
        bool readOnly=true;
        for(const auto& q:head.kind)
            if(q.n&&!Projection::supports(q))readOnly=false;
        if(readOnly)::madvise(all,bytes,MADV_DONTNEED);
        // Allocate the horizontal tails once. The near volume remains the
        // only input, and is sealed before the first ray can read it.
        reserveSpans(head);
        columns_.reserve(head);inner_.reserve(head);
        sunlight_.reserve(head);
        Spectrum spectrum[16];
        unsigned highKinds=0;
        const auto* map=reinterpret_cast<const Place*>(static_cast<const uint8_t*>(all)+head.map);
        for(size_t i=0;i<6*size_t(head.weather)*head.weather;i++)highKinds|=1u<<(map[i].kind>>4);
        for(int k=0;k<16;k++){
            const Kind& q=head.kind[k];n[k]=std::max(q.n,1);m[k]=std::max(q.m,1);N[k]=std::max(q.N,1);M[k]=std::max(q.M,2);deepest[k]=std::max(q.levels-1,0);columns[k]=int(q.columns/4);
            for(int i=0;i<256;i++)rank[256*k+i]=q.need[i]*(2.f/255.f);
            gain[k]=std::sqrt(q.most*1.e6f)/127.f;soft[k]=q.cover>=1?widest:.03f;low[k]=q.floor*1.e-6f;reach[k]=q.high*1.e-6f;inside[k]=q.step>0?-q.floor/q.step:0;wide[k]=q.wide*1.e-6f;step[k]=q.step*1.e-6f;
            for(int l=0;l<8;l++){const int e=std::min(l,deepest[k]);bricks[k*8+l]=int(q.bricks[e]/4);cells[k*8+l]=int(q.cells[e]/2);}
            spanData(k,q,static_cast<const uint8_t*>(all));
            prepare(k,q,static_cast<const uint8_t*>(all));
            stratum[k]=humidity(q,static_cast<const uint8_t*>(all))?-1:0;
            auto fine=inner_.build(k,q,static_cast<const uint8_t*>(all),stratum[k]||((highKinds>>k)&1u),stratum[k]);
            invert(k,q,fine);
            columns_.build(k,q,fine);
            sunlight_.build(k,q,static_cast<const uint8_t*>(all));
            spectrum[k].measure(q,static_cast<const uint8_t*>(all));
            massCentre[k]=spectrum[k].offset;
            light[k]=int(q.light);if(!columns_.enabled[k])filter(q,static_cast<uint8_t*>(all));
            // How far nine tenths of the clouds of a kind reach from their middles, in cells of the weather; and how much of the sky all of them cover.
            int far=0;{const int8_t* way=reinterpret_cast<const int8_t*>(all)+q.columns;int many[128]={},sum=0;for(int c=0;c<q.N*q.N;c++)many[std::min(127,std::max(std::abs(int(way[4*c])),std::abs(int(way[4*c+1]))))]++;while(far<127&&(sum+=many[far])<q.N*q.N*9/10)far++;}
            fade[k]=std::min(soft[k]+float(far)*4*q.wide*(1/cell)+.01f,widest);int seen=1;while(seen<250&&q.need[seen]<127)seen++;most[k]=q.cover>=1?1:float(seen)/255;   // a sheet is everywhere, in places too thin to be seen

            // The lowest layer of bricks with cloud or rain in it, in cells.
            if(q.n){const int32_t* brick=reinterpret_cast<const int32_t*>(static_cast<const uint8_t*>(all)+q.bricks[0]);const int one=(q.n/8)*(q.n/8),layers=(q.m+7)/8;int z=0;while(z<layers-1&&std::none_of(brick+z*one,brick+(z+1)*one,[](int32_t b){return b>=0;}))z++;first[k]=float(z*8)-.5f;}
            roof=std::max(roof,q.high*1.7e-6f+.0045f);
            // The archive remains mapped for direct rays. During
            // startup keep only this reduction's immutable input
            // resident. A legacy filtered level is private and dirty.
            if(readOnly&&q.n)::madvise(all,bytes,MADV_DONTNEED);
        }
        inner_.seal();
        releaseLegacy(all);
        if(mprotect(all,bytes,PROT_READ))throw std::runtime_error("PERI_NEAR_SKY protection failed");
        data=static_cast<const uint8_t*>(all);
        // Between which heights cloud and rain can be, for squares of 4 x 4 cells and two cells round them, in 4 m: a ray above or below all of it need not look at each cell.
        const int w=head.weather,W=w/4;std::vector<uint32_t> own(6*size_t(w)*size_t(w),0xffffu);
        // A cell can use a profile averaged over an entire shared
        // volume. Its original local base and stretch need not enclose
        // this profile. Bound what the renderer actually samples, then
        // expand spatially for weather interpolation and air traversal.
        std::vector<Bandwidth> spectrumRows(6*w);
        std::vector<uint32_t> bands(own.size());
        // Give every face row one owner, including on backends that
        // lower a single work-sharing loop.
        const int rows=6*w;
        #pragma omp parallel for schedule(static)
        for(int row=0;row<rows;row++){
            const int f=row/w,y=row%w;
            for(int x=0;x<w;x++){
                const Place& q=place(f,x,y);float from=1e6,to=0;
                uint32_t lower=0u,upper=65535u;
                for(int deck=0;deck<2;deck++){
                    const int k=deck?q.kind>>4:q.kind&15;
                    if(k==15||!head.kind[k].n)continue;
                    const int span=std::max(head.kind[k].span,1);
                    Piece tile{};
                    profile(tile,f,deck,k,x/span*span+span/2,y/span*span+span/2,span);
                    const float base=tile.base*1.e6f,step=1.e6f/tile.rise;
                    const float bottom=first[k]<inside[k]
                        ?(deck||inside[k]<=0.f?base-(inside[k]-first[k])*step:base*std::max(first[k],0.f)/inside[k])
                        :base;
                    from=std::min(from,bottom);
                    const float end=base+(float(head.kind[k].m)-inside[k])*step;
                    to=std::max(to,end);
                    spectrumRows[f*w+y].include(spectrum[k],step,end,deck?q.highCover:q.cover);
                    if(deck)upper=uint32_t(std::clamp(std::min(base,bottom)*.25f-2.f,0.f,65535.f));
                    else lower=uint32_t(std::clamp(end*.25f+2.f,0.f,65535.f));
                }
                const size_t cell=(size_t(f)*size_t(w)+size_t(y))*size_t(w)+size_t(x);
                bands[cell]=lower|(upper<<16);
                own[cell]=uint32_t(std::clamp(from*.25f-30,0.f,65535.f))|uint32_t(std::min(to>0?to*.25f+60:0.f,65535.f))<<16;
            }
        }
        Bandwidth integrated;
        for(const auto& row:spectrumRows)integrated.add(row);
        radialFrequency=integrated.rate();
        edgeFrequency=integrated.edgeRate();
        envelope=integrated.top*1.e-6f;
        roof=std::max(roof,envelope);
        // Over each cell and those beyond the edges: how thick the high deck is, and how much of the light on it such a deck sends back,
        // with what comes up through it from the low clouds, the ground and the sea; then what it lets through downward, and how much of the light
        // of an open sky the low clouds under it have, holes counted. Ice of all shapes turns three quarters of its light on ahead.
        veil.resize(size_t(count()));weather.resize(size_t(count()));
        stencil.resize(size_t(count()));
        #pragma omp parallel for schedule(static)
        for(int id=0;id<count();id++){
            stencil[id]=support(id);
            const int row=line(),f=id/(row*row),y=id/row%row,x=id%row;const auto up=cube::direction(f,(2*x-1)/double(w)-1,(2*y-1)/double(w)-1);const auto o=cube::locate(up);
            // Put this corner on the live weather grid once. The result is a pair of angular coordinates, not weather saved from an old frame.
            const cube::D p=to_game(up);
            const auto code=[](double t){return uint32_t(std::lround(65535.*std::clamp(t,0.,1.)));};
            weather[size_t(id)]=code(.5+std::atan2(p.x,p.z)/(2*M_PI))|(code(.5+std::asin(std::clamp(p.y,-1.,1.))/M_PI)<<16);
            const Place& q=place(o.face,int((o.a+1)*.5*w),int((o.b+1)*.5*w));const float depth=.5f*std::exp2((float(q.highThick)-128)*(1/32.f)),turned=.1875f*depth,own=turned/(1+turned),under=.08f+.5f*float(q.cover)*(1/255.f);
            const float all=own+under*std::max(0.f,(1-own)*(1-own)/(1-own*under)-std::exp(-2*depth));veil[size_t(id)]=uint32_t(q.highThick)|uint32_t(std::lround(255*std::min(all,1.f)))<<8|uint32_t(std::lround(255*(1-own)/(1-own*under)*(1-std::exp(-2*turned))))<<16|uint32_t(std::lround(255*(1-float(q.highCover)*(1/255.f)*(1-(1-own)/(1-own*under)))))<<24;
        }
        // A shared profile can span many weather cells. Bound that
        // actual profile in every owner first. Only the interpolation
        // halo is needed when combining adjacent owners. Retain all
        // heights at cube edges since the chart across the edge differs.
        room.resize(6*size_t(W)*size_t(W));
        clearance.resize(room.size());
        #pragma omp parallel for schedule(static)
        for(int i=0;i<6*W*W;i++){
            const int f=i/(W*W),Y=i/W%W,X=i%W;
            if(!X||!Y||X==W-1||Y==W-1){
                room[i]=65535u<<16;
                clearance[i]=65535u;
                continue;
            }
            uint32_t from=65535,to=0,low=0,high=65535;
            for(int y=Y*4-2;y<Y*4+6;y++)for(int x=X*4-2;x<X*4+6;x++){
                const size_t cell=(size_t(f)*size_t(w)+size_t(y))*size_t(w)+size_t(x);
                const uint32_t q=own[cell],b=bands[cell];
                from=std::min(from,q&65535u);to=std::max(to,q>>16);
                low=std::max(low,b&65535u);high=std::min(high,b>>16);
            }
            room[i]=from|(to<<16);
            clearance[i]=low|(high<<16);
        }
        buildCharts();
        // All live weather indices, chart transforms, window envelopes
        // and illumination are resident. No ray reads the source map.
        const auto start=(size_t(head.map)+4095)&~size_t(4095);
        const auto end=(size_t(head.map)+6ull*w*w*sizeof(Place))&~size_t(4095);
        if(start<end&&end<=bytes)::madvise(static_cast<uint8_t*>(all)+start,end-start,MADV_DONTNEED);
    }
    // Resolve only the topology of a four-corner weather stencil.
    // The rank, physical position and wind still belong to this ray.
    // Keep face crossings on the ordinary path.
    uint32_t support(int id)const{
        const int row=line(),f=id/(row*row),y=id/row%row-1,x=id%row-1,w=head.weather;
        if(x<0||y<0||x+1>=w||y+1>=w)return 255u;
        uint32_t result=0;
        for(int deck=0;deck<2;deck++){
            int kind[4],span[4];
            for(int k=0;k<4;k++){
                const auto& q=place(f,x+(k&1),y+(k>>1));
                kind[k]=deck?q.kind>>4:q.kind&15;
                span[k]=std::max(head.kind[kind[k]].span,1);
            }
            auto same=[&](int a,int b){
                if(kind[a]!=kind[b])return false;
                const int size=span[a];
                return (x+(a&1))/size==(x+(b&1))/size&&(y+(a>>1))/size==(y+(b>>1))/size;
            };
            const int m=kind[0];
            // Every corner denotes the same physical volume. The set
            // of moisture inputs is unchanged: classify() addresses
            // the four weather knots relative to the chosen owner.
            if(m!=15&&head.kind[m].n&&(deck||stratum[m])&&
               same(0,1)&&same(0,2)&&same(0,3)){
                result|=(1u<<(deck*4))|(1u<<(24+deck));
                continue;
            }
            for(int k=0;k<4;k++){
                if(kind[k]==15||!head.kind[kind[k]].n)continue;
                const uint32_t active=1u<<(deck*4+k);
                result|=active;
                // Match TileSupport::fold, including an L-shaped
                // stencil whose separate vertical edge must survive.
                const bool horizontal=same(k,k^1);
                const bool vertical=same(k,k^2)&&horizontal==same(k,k^3);
                if(horizontal)result|=active<<8;
                if(vertical)result|=active<<16;
            }
        }
        return result;
    }
    int line()const{return head.weather+2;}
    int count()const{return 6*line()*line();}
    const Place& place(int f,int x,int y)const{const int w=head.weather;return reinterpret_cast<const Place*>(data+head.map)[(size_t(f)*w+std::clamp(y,0,w-1))*w+std::clamp(x,0,w-1)];}
    // A wide storm has ONE transform, even if it occupies only a corner of
    // its footprint. The owning cell must always take part. Looking only in
    // the centre 3 by 3 can miss it entirely and put the cloud at sea level.
    // For a one-cell piece retain the neighbourhood smoothing.
    void profile(Piece& q,int face,int deck,int kind,int X0,int Y0,int span)const{
        const int lo=span>1?-span/2:-1,hi=span>1?lo+span:2;
        float base=0,rise=0;
        int many=0;
        for(int y=Y0+lo;y<Y0+hi;y++)for(int x=X0+lo;x<X0+hi;x++){
            const Place& p=place(face,x,y);
            if((deck?p.kind>>4:p.kind&15)!=kind)continue;
            base+=deck?p.highBase*80.e-6f:p.base*40.e-6f;
            rise+=deck?1.f:p.stretch*(1.f/64);
            many++;
        }
        q.base=std::max(base/float(many),40.e-6f);
        q.rise=1.e6f*float(many)/(head.kind[kind].step*std::max(rise,.1f));
    }

    // Adjacent weather knots can occupy the same volume, including
    // disjoint cells in one domain. Material coordinates are immutable.
    // The local support flags and requested cover belong to individual
    // weather knots and cannot be shared with another part of a chart.
    static constexpr uint32_t keyMask=0xffffffu;
    std::vector<uint32_t> owner[2];
    std::vector<Piece> charts;
    std::vector<uint16_t> cover;

    unsigned links(int f,int x,int y,int span,int deck,int kind)const{
        if(span==1)return 0;
        const int w=head.weather;
        return TileSupport::fold([&](int dx,int dy){
            const int a=x+dx,b=y+dy;
            if(a<0||a>=w||b<0||b>=w||a/span!=x/span||b/span!=y/span)return false;
            const auto& neighbour=place(f,a,b);
            return (deck?neighbour.kind>>4:neighbour.kind&15)==kind;
        });
    }
    void buildCharts(){
        const int w=head.weather,row=line();
        if(count()>int(keyMask))throw std::runtime_error("Atmospheric map exceeds owner index");
        for(auto& d:owner)d.resize(count());
        cover.resize(count());
        std::vector<int> unique[12];
        #pragma omp parallel for schedule(static)
        for(int batch=0;batch<12;batch++){
            const int f=batch%6,deck=batch/6;
            struct Seen {int band=-1,index=-1;};
            std::vector<Seen> last(16*w);
            std::vector<int> clear(16*16*256,-1);
            auto& first=unique[batch];
            for(int y=0;y<w;y++)for(int x=0;x<w;x++){
                const int id=(f*row+y+1)*row+x+1;
                const auto& point=place(f,x,y);
                if(!deck)cover[id]=uint16_t(point.cover)|(uint16_t(point.highCover)<<8);
                const int k=deck?point.kind>>4:point.kind&15;
                const int span=k<15?std::max(head.kind[k].span,1):1;
                int index;
                if(k<15&&head.kind[k].n){
                    // The last material of this kind and column band
                    // remains valid until a new row band begins.
                    auto& q=last[k*w+x/span];
                    if(q.band!=y/span){
                        q.band=y/span;q.index=int(first.size());first.push_back(id);
                    }
                    index=q.index;
                }else{
                    const auto& p=place(f,x/span*span+span/2,y/span*span+span/2);
                    const int turn=deck?p.turn>>4:p.turn&15;
                    const int base=deck?point.highBase:point.base;
                    int& q=clear[(k*16+turn)*256+base];
                    if(q<0){q=int(first.size());first.push_back(id);}
                    index=q;
                }
                owner[deck][id]=unsigned(index)|(links(f,x,y,span,deck,k)<<16);
            }
        }
        int start[12],size=0;
        for(int i=0;i<12;i++){
            start[i]=size;size+=int(unique[i].size());
        }
        if(size>int(keyMask))throw std::runtime_error("Atmosphere exceeds owner index");
        charts.resize(size);
        #pragma omp parallel for schedule(static)
        for(int batch=0;batch<12;batch++){
            const int f=batch%6,deck=batch/6;
            for(int y=0;y<w;y++)for(int x=0;x<w;x++)
                owner[deck][(f*row+y+1)*row+x+1]+=start[batch];
            for(size_t j=0;j<unique[batch].size();j++)
                make(deck,unique[batch][j],charts[start[batch]+j]);
        }
        // The extra ring names the exact owner across a cube-face edge.
        // Its support is evaluated in the original face, without folding.
        for(int f=0;f<6;f++)for(int j=0;j<4*row;j++){
            const int x=j<2*row?j%row:j<3*row?0:row-1;
            const int y=j<2*row?(j<row?0:row-1):j%row;
            const int id=(f*row+y)*row+x;
            const auto target=cube::locate(cube::direction(f,(2*x-1)/double(w)-1.,(2*y-1)/double(w)-1.));
            const int X=std::clamp(int((target.a+1)*.5*w),0,w-1);
            const int Y=std::clamp(int((target.b+1)*.5*w),0,w-1);
            const int to=(target.face*row+Y+1)*row+X+1;
            for(auto& d:owner)d[id]=d[to]&keyMask;
            cover[id]=cover[to];
        }
    }
    // Weather knots are on an equiangular cube. Tabulate the gnomonic
    // coordinates once, including the neighbour used at a face edge.
    std::vector<double> tangent;
    cube::D knot(int face,int x,int y)const{
        return cube::unit(cube::out[face]+cube::right[face]*tangent[x]+cube::up[face]*tangent[y]);
    }
    // The local angular velocity is half the curl of the horizontal
    // wind. Compare neighbouring velocities in one tangent frame.
    // The first and last knot of a cube face use a one-sided difference.
    double circulation(int face,int x,int y,int span,int deck,cube::D up,cube::D east,cube::D north)const{
        const int half=std::max(1,span/2),n=head.weather;
        struct Point {cube::D at,velocity;};
        auto sample=[&](int i,int j){
            i=std::clamp(i,0,n-1);j=std::clamp(j,0,n-1);
            const auto& p=place(face,i,j);
            const auto at=knot(face,i,j);
            const auto e=cube::unit(cube::D{-at.y,at.x,0.});
            const auto v=(e*p.wind[2*deck]+cube::cross(at,e)*p.wind[2*deck+1])*.5;
            // Parallel transport on the shorter great-circle arc.
            return Point{at,v-(at+up)*(cube::dot(v,up)/(1.+cube::dot(at,up)))};
        };
        auto difference=[](Point p,Point q){return Point{p.at-q.at,p.velocity-q.velocity};};
        const auto dx=difference(sample(x+half,y),sample(x-half,y));
        const auto dy=difference(sample(x,y+half),sample(x,y-half));
        const double a=cube::dot(dx.at,east),b=cube::dot(dy.at,east);
        const double c=cube::dot(dx.at,north),d=cube::dot(dy.at,north);
        // Express both derivatives over the width of one physical chart.
        const double scale=(span*M_PI/(2.*n))/(a*d-b*c);
        const auto e=(dx.velocity*d-dy.velocity*c)*scale;
        const auto u=(dy.velocity*a-dx.velocity*b)*scale;
        const auto& p=place(face,x,y);
        const double du=.5*(p.wind[2]-p.wind[0]),dv=.5*(p.wind[3]-p.wind[1]);
        // Advance the parcel for one turnover time L/sigma. The width
        // L cancels in curl*L/sigma. A linear velocity across the
        // chart contributes its squared span divided by twelve to the
        // variance. Include the two half-metre/s wind quantisations.
        const double sigma=std::sqrt((cube::dot(e,e)+cube::dot(u,u)+du*du+dv*dv+.5)/12.);
        return .5*(cube::dot(e,north)-cube::dot(u,east))/sigma;
    }
    // A material frame must keep one direction even when the
    // geographic grid turns rapidly around a pole. Carry the actual
    // chart axis into light and shadow queries using octahedral packing.
    static uint32_t orientation(cube::D axis){
        const double length=std::abs(axis.x)+std::abs(axis.y)+std::abs(axis.z);
        auto bin=[&](double x,double y){
            const double v=axis.z>=0.?x/length:std::copysign(1.-std::abs(y)/length,x);
            return uint32_t(std::lround(16383.5*(1.+v)));
        };
        return bin(axis.x,axis.y)|(bin(axis.y,axis.x)<<15);
    }
    // Make one exact material transform. No other thread can
    // observe the slot during its construction or eviction.
    void make(int deck,int id,Piece& out)const{
        const int row=line(),f=id/(row*row),y=id/row%row,x=id%row,w=head.weather;
        // Only the one-cell border needs a trip over the cube to locate its neighbour.
        const double ax=(2*x-1)/double(w)-1,ay=(2*y-1)/double(w)-1;
        const auto own=(x>=1&&x<=w&&y>=1&&y<=w)?cube::Spot{f,ax,ay}:cube::locate(cube::direction(f,ax,ay));
        const int X=std::clamp(int((own.a+1)*.5*w),0,w-1),Y=std::clamp(int((own.b+1)*.5*w),0,w-1);const Place& own_=place(own.face,X,Y);
        const int kind=deck?own_.kind>>4:own_.kind&15;
        const int span=kind<15?std::max(head.kind[kind].span,1):1,X0=X/span*span+span/2,Y0=Y/span*span+span/2;const Place& p=place(own.face,X0,Y0);
        const int turn=deck?p.turn>>4:p.turn&15;const Kind& k=head.kind[kind];Piece q{};
        uint32_t heading=0;
        if(kind<15&&k.n){
            const cube::D up=knot(own.face,X0,Y0),flat=cube::unit(cube::D{-up.y,up.x,1e-12}),east=cube::unit(flat-up*cube::dot(flat,up)),north=cube::cross(up,east);
            const double roll=circulation(own.face,X0,Y0,span,deck,up,east,north);
            const double angle=turn*M_PI/8+roll,c=std::cos(angle),s=std::sin(angle),size=1e6/k.wide;const cube::D along=(east*c+north*s)*size;
            const cube::D a=to_game(up*double(ball)),b=to_game(along);
            heading=orientation(b);
            auto dice=[&](uint32_t salt){uint32_t h=uint32_t(own.face)*0x9E3779B1u^uint32_t(X0)*0x85EBCA77u^uint32_t(Y0)*0xC2B2AE3Du^salt*0x27D4EB2Fu;h^=h>>15;h*=0x2C1B3C6Du;h^=h>>12;h*=0x297A2D39u;h^=h>>15;return double(h)/4294967296.;};
            const double we=p.wind[deck*2]*.5,wn=p.wind[deck*2+1]*.5,dx=(we*c+wn*s)/k.wide,dy=(wn*c-we*s)/k.wide,start=head.time;
            auto from=[&](double at,double speed){const double v=std::fmod(at-speed*start,double(k.n));return float(v<0?v+k.n:v);};
            q.middle[0]=float(a.x);q.middle[1]=float(a.y);q.middle[2]=float(a.z);q.along[0]=float(b.x);q.along[1]=float(b.y);q.along[2]=float(b.z);
            q.from[0]=from(dice(deck*2+1)*k.n,dx);q.from[1]=from(dice(deck*2+2)*k.n,dy);q.drift[0]=float(-dx);q.drift[1]=float(-dy);
            {   // the tile's x in the directions of the cells
                const cube::D u=cube::unit(knot(own.face,X0+1,Y0)-up);const double c=cube::dot(u,along)/size,s=cube::dot(cube::cross(up,u),along)/size,l=126/std::max(std::hypot(c,s),1e-9);
                q.turn[0]=int8_t(std::lround(c*l));q.turn[1]=int8_t(std::lround(s*l));
            }
            profile(q,own.face,deck,kind,X0,Y0,span);
            const float top=float(m[kind]),height=1.f/q.rise;
            q.above=(top-inside[kind])*height;
            q.height=(top-first[kind])*height*0.33333333f;
        }else{
            // Solar projection needs the forecast height even in clear air.
            // Zero vertical extent still excludes this piece from the volume.
            q.base=deck?own_.highBase*80.e-6f:own_.base*40.e-6f;
        }
        // Only identical transforms can share a sample. A cell across a
        // face boundary is projected in its own chart and keeps its area.
        const unsigned flags=own.face==f?links(f,X,Y,span,deck,kind):0u;
        const uint32_t tag=uint32_t(kind)|uint32_t(turn)<<4|flags|0x80000000u;
        // Ownership uses bits 8..13. The upper 14 angular bits
        // fit above them, the remaining 16 in the same 64-byte row.
        q.tag=tag|(heading&0x3fff0000u);
        q.rotation=uint16_t(heading);
        out=q;
    }
    static cube::D to_game(cube::D d){
        static const cube::D pole{.4300017810761546,-.793849441986747,-.4300017810761546},side=cube::unit(cube::cross(cube::D{0,1,0},pole)),third=cube::cross(pole,side);
        return side*d.x+third*d.y+pole*d.z;
    }
    struct Axes {V side,third,pole;};
    static const Axes& axes(){
        static const Axes a=[]{auto v=[](cube::D q){return V(float(q.x),float(q.y),float(q.z));};return Axes{v(to_game({1,0,0})),v(to_game({0,1,0})),v(to_game({0,0,1}))};}();return a;
    }
};
inline const Sky& sky(){static const Sky s(std::getenv("PERI_NEAR_SKY"));return s;}
bool there(){return sky().data!=nullptr;}
static inline F pick(const float* all,I k){return F(_mm512_permutexvar_ps(k,_mm512_load_ps(all)));}
static inline I pick(const int* all,I k){return _mm512_permutexvar_epi32(k,_mm512_load_si512(all));}
static inline F byte(I w,int s){return toF(_mm512_and_si512(_mm512_srli_epi32(w,s),ivec(255)));}
static inline I band(I a,I b){return _mm512_and_si512(a,b);}
static inline F one(float v){return F(v);}
// Sixteen rows of sixteen numbers, one for each ray, turned to sixteen packets.
template<class Read> static inline void turned(Read read,I at,Mask who,__m512* o){
    alignas(64) int row[16];_mm512_store_si512(row,at);__m512 a[16],b[16];
    for(int i=0;i<16;i++)a[i]=who>>i&1?_mm512_load_ps(&read(row[i])):_mm512_setzero_ps();
    for(int i=0;i<16;i+=2){b[i]=_mm512_unpacklo_ps(a[i],a[i+1]);b[i+1]=_mm512_unpackhi_ps(a[i],a[i+1]);}
    for(int i=0;i<16;i+=4)for(int k=0;k<2;k++){a[i+2*k]=_mm512_shuffle_ps(b[i+k],b[i+2+k],0x44);a[i+2*k+1]=_mm512_shuffle_ps(b[i+k],b[i+2+k],0xee);}
    for(int i=0;i<16;i+=8)for(int k=0;k<4;k++){b[i+k]=_mm512_shuffle_f32x4(a[i+k],a[i+4+k],0x88);b[i+4+k]=_mm512_shuffle_f32x4(a[i+k],a[i+4+k],0xdd);}
    for(int k=0;k<8;k++){o[k]=_mm512_shuffle_f32x4(b[k],b[8+k],0x88);o[8+k]=_mm512_shuffle_f32x4(b[k],b[8+k],0xdd);}
}
// The pieces round 16 rays. Fetched when a ray comes near one, and again only where it enters another cell of the weather.
struct Round {
    const Sky& s;double time;float elapsed,since;I cell=ivec(-1),face=ivec(0);F x=0,y=0;                       // where the rays are: in cells from the corner of a face
    struct Held {
        F q[15]={},corner[4]={},tx=0,ty=0;I kind=ivec(0),turn=ivec(0),phase=ivec(0);F above=0,height=0,rain=0;Mask there=0,known=0,ranked=0,oneX=0,oneY=0;V side;
        Mask duplicate(int k,F u,F v)const{
            return TileSupport::duplicate<Mask>(k,oneX,oneY,u>.5f,v>.5f);
        }
    } held[2][4];
    F thick[4]={F(0),F(0),F(0),F(0)},white[4]={F(0),F(0),F(0),F(0)},grey[4]={F(0),F(0),F(0),F(0)},under[4]={F(0),F(0),F(0),F(0)};Mask veiled=0;                          // the high deck over the four cells
    Mask current=0;F moisture[2][4]={};
    __attribute__((always_inline)) inline void readWeather(Mask m){
        if(m&~current)supply(m);
    }
    void supply(Mask m){
        // Bilinear reconstruction at the same four material cells for rain, sunlight and every camera.
        if(const Mask new_=m&~current){
            // The four columns of a patch form one 2 by 2 weather stencil.
            // A packet often occupies only one patch. Send each distinct
            // stencil to the atmospheric solver once, without changing its
            // interpolation order or introducing view-dependent state.
            const I conflicts=_mm512_conflict_epi32(cell);
            const Mask owners=new_&~_mm512_test_epi32_mask(conflicts,ivec(int(new_)));
            if(__builtin_popcount(owners)<=4){
                const I id=_mm512_mask_compress_epi32(ivec(-1),owners,cell);
                I positions=ivec(0);
                for(int l=1;l<4;l++){
                    const I other=_mm512_permutexvar_epi32(ivec(l),id);
                    positions=_mm512_mask_mov_epi32(positions,_mm512_cmpeq_epi32_mask(cell,other),ivec(4*l));
                }
                const I roots=_mm512_permutexvar_epi32(_mm512_setr_epi32(0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3),id);
                const int w=s.line();
                const I index=addi(_mm512_max_epi32(roots,ivec(0)),_mm512_setr_epi32(0,1,w,w+1,0,1,w,w+1,0,1,w,w+1,0,1,w,w+1));
                const I uv=_mm512_i32gather_epi32(index,s.weather.data(),4);
                F low,high;condensed(uv,time,low,high);
                for(int j=0;j<4;j++){
                    const I at=addi(positions,ivec(j));
                    moisture[0][j]=sel(new_,F(_mm512_permutexvar_ps(at,low.v)),moisture[0][j]);
                    moisture[1][j]=sel(new_,F(_mm512_permutexvar_ps(at,high.v)),moisture[1][j]);
                }
            }else{
                for(int j=0;j<4;j++){
                    const I at=addi(cell,ivec((j&1)+(j&2?s.line():0)));
                    const I uv=_mm512_mask_i32gather_epi32(ivec(0),new_,at,s.weather.data(),4);
                    F low,high;condensed(uv,time,low,high);
                    moisture[0][j]=sel(new_,low,moisture[0][j]);
                    moisture[1][j]=sel(new_,high,moisture[1][j]);
                }
            }
            current|=new_;
        }
    }
    Round(const Sky& sky,double t):s(sky),time(t),elapsed(float(t-sky.head.time)),since(float(t-sky.head.time-double(elapsed))){}
    void enter(I next,Mask m){cell=_mm512_mask_mov_epi32(cell,m,next);for(auto& deck:held)for(auto& h:deck){h.known&=~m;h.ranked&=~m;}veiled&=~m;current&=~m;}
    // The high deck changes evenly from the middle of one cell to that of the next.
    void above(Mask m){
        if(const Mask w=m&~veiled){readWeather(w);for(int k=0;k<4;k++){const I q=_mm512_mask_i32gather_epi32(ivec(0),w,addi(cell,ivec((k&1)+(k&2?s.line():0))),s.veil.data(),4);thick[k]=sel(w,byte(q,0),thick[k]);white[k]=sel(w,byte(q,8)*(1/255.f),white[k]);grey[k]=sel(w,byte(q,16)*(1/255.f),grey[k]);under[k]=sel(w,mix(F(1.f),byte(q,24)*(1/255.f),moisture[1][k]),under[k]);}veiled|=w;}
    }
    F dim(Mask m,F u,F v){above(m);return mix(mix(under[0],under[1],u),mix(under[2],under[3],u),v);}
    void veil(Mask m,F u,F v,F up,F& much,F& light){
        above(m);
        much=4.f*daylight::transmission((256.f-mix(mix(thick[0],thick[1],u),mix(thick[2],thick[3],u),v))*(.6931472f/64));light=mix(mix(mix(white[0],white[1],u),mix(white[2],white[3],u),v),mix(mix(grey[0],grey[1],u),mix(grey[2],grey[3],u),v),sat(.5f+up*5.f));   // seen from above, from below
    }

    // The rank curve was measured from the columns of the finest tile. Apply it to the
    // requested cover after accounting for the liquid or ice that is actually in the air.
    __attribute__((always_inline)) inline void ranks(int deck,int k,Mask who){
        if(who&~held[deck][k].ranked)classify(deck,k,who);
    }
    void classify(int deck,int k,Mask who){
        Held& h=held[deck][k];const Mask m=who&~h.ranked;if(!m)return;
        readWeather(m);
        const I row[2]={
            _mm512_mask_i32gather_epi32(ivec(0),m,cell,s.cover.data(),2),
            _mm512_mask_i32gather_epi32(ivec(0),m,addi(cell,ivec(s.line())),s.cover.data(),2)};
        for(int j=0;j<4;j++){
            const F wanted=moisture[deck][j]*byte(row[j>>1],deck*8+16*(j&1));
            const F index=floorF(wanted);const I loc=addi(_mm512_slli_epi32(h.kind,8),toI(index));
            const F low=F(_mm512_mask_i32gather_ps(_mm512_setzero_ps(),m,loc,s.rank,4));
            const F high=F(_mm512_mask_i32gather_ps(_mm512_setzero_ps(),m,loc,s.rank+1,4));
            h.corner[j]=sel(m,mix(low,high,wanted-index),h.corner[j]);
        }
        h.ranked|=m;
    }
    __attribute__((always_inline)) inline const Held& at(int deck,int k,Mask who){
        const auto& h=held[deck][k];
        if(!(who&~h.known))return h;
        return fetch(deck,k,who);
    }
    const Held& fetch(int deck,int k,Mask who){
        Held& h=held[deck][k];const Mask m=who&~h.known;if(!m)return h;
        const I id=addi(cell,ivec((k&1)+(k&2?s.line():0)));
        const I slot=_mm512_mask_i32gather_epi32(ivec(0),m,id,s.owner[deck].data(),4);
        const I key=band(slot,ivec(Sky::keyMask));
        const int first=_mm512_cvtsi512_si32(_mm512_maskz_compress_epi32(m,key));
        __m512 q[16];
        if(!(m&_mm512_cmpneq_epi32_mask(key,ivec(first)))){
            const auto* from=reinterpret_cast<const float*>(&s.charts[first]);
            for(int j=0;j<16;j++)q[j]=_mm512_set1_ps(from[j]);
        }else turned([&](int i)->const Piece&{return s.charts[i];},key,m,q);
        for(int f=0;f<15;f++)h.q[f]=_mm512_mask_mov_ps(h.q[f].v,m,q[f]);
        const I tag=_mm512_castps_si512(q[15]);h.kind=_mm512_mask_mov_epi32(h.kind,m,band(tag,ivec(15)));h.turn=_mm512_mask_mov_epi32(h.turn,m,band(_mm512_srli_epi32(tag,4),ivec(15)));
        const I low=band(_mm512_castps_si512(q[12]),ivec(65535));
        const I high=band(tag,ivec(0x3fff0000));
        h.phase=_mm512_mask_mov_epi32(h.phase,m,_mm512_or_si512(_mm512_or_si512(low,high),ivec(1<<30)));
        // Advance the immutable phase to this ray's instant. Reduce the product modulo the power-of-two
        // tile period before restoring the low bits so long flights keep sub-metre precision.
        const F period=toF(pick(s.n,h.kind));
        for(int j=6;j<8;j++){
            const F rate=h.q[j+2],run=rate*elapsed;
            const F residual=F(_mm512_fmsub_ps(rate.v,F(elapsed).v,run.v));
            h.q[j]=sel(m,h.q[j]+(run-floorF(run/period)*period+residual),h.q[j]);
        }
        h.there=(h.there&~m)|(m&(h.q[14]>0.f));h.known|=m;
        const Mask X=_mm512_test_epi32_mask(slot,ivec(TileSupport::across(k)<<16)),Y=_mm512_test_epi32_mask(slot,ivec(TileSupport::down(k)<<16));h.oneX=(h.oneX&~m)|(m&X);h.oneY=(h.oneY&~m)|(m&Y);
        const I turn=_mm512_castps_si512(h.q[12].v);h.tx=toF(_mm512_srai_epi32(_mm512_slli_epi32(turn,8),24))*(1/126.f);h.ty=toF(_mm512_srai_epi32(turn,24))*(1/126.f);
        h.side=cross(V(h.q[0],h.q[1],h.q[2]),V(h.q[3],h.q[4],h.q[5]))*F(1.f/ball);
        h.above=h.q[10];
        h.height=h.q[11];
        // A legal tile can begin exactly at the cloud base. It has no
        // lower rain interval to stretch to the ground. Keep its native
        // vertical pitch on the lower half of the first sample.
        const F inside=pick(s.inside,h.kind);
        h.rain=deck?h.q[14]:sel(inside>0.f,inside/h.q[13],h.q[14]);
        return h;
    }
};
// What stands at a place. thick: its square is the light lost for each 1000 km; below 0 clear air. free: how far the ray
// may go before anything can come. The rest says where in which tile, to look up its light.
// Subgrid entrainment advected in the same periodic frame as the resolved cloud.
static inline F eddy(const Sky& s,F x,F y,F z,Mask m){
    const F fx=floorF(x),fy=floorF(y),fz=floorF(z),u=x-fx,v=y-fy,w=z-fz;const I wrap=ivec(127);auto line=[&](F q,int up){return _mm512_slli_epi32(band(toI(q),wrap),up);};
    const I x0=line(fx,0),y0=line(fy,7),y1=line(fy+1.f,7),z0=line(fz,14),z1=line(fz+1.f,14);
    const Mask seam=m&_mm512_cmpeq_epi32_mask(x0,wrap);
    const uint8_t* all=s.data+s.head.eddies;F a[4];
    // Both x samples fit in one word except across the periodic seam.
    auto sample=[](I q){return toF(_mm512_srai_epi32(_mm512_slli_epi32(q,24),24));};
    for(int k=0;k<4;k++){
        const I row=addi(k&1?y1:y0,k&2?z1:z0);
        const I left=_mm512_mask_i32gather_epi32(ivec(0),m,addi(row,x0),all,1);
        I right=_mm512_srli_epi32(left,8);
        if(seam)right=_mm512_mask_i32gather_epi32(right,seam,row,all,1);
        a[k]=mix(sample(left),sample(right),u);
    }
    return mix(mix(a[0],a[1],v),mix(a[2],a[3],v),w);
}
static inline F ln(F x){const F e=_mm512_getexp_ps(x.v),m=F(_mm512_getmant_ps(x.v,_MM_MANT_NORM_1_2,_MM_MANT_SIGN_zero)),u=(m-1.f)/(m+1.f),w=u*u;return e*.6931472f+u*(2.f+w*(.6666667f+w*.44f));}
// free bounds the certified clear interval after an empty sample.
// The same extinction which the ray met weights every source.
struct Blend {
    struct Source {F x,y,z,extra,mass;I kind,turn;Mask active;int deck;};
    Source sources[8];  // four chart corners on each of two physical layers
    Mask seen[2]={},mixed[2]={},use=0,upper=0;
    int count=0;
    F scale=1.f;
    void record(int d,Mask active,F x,F y,F z,I kind,I turn,F extra,F mass){
        mixed[d]|=seen[d]&active;
        seen[d]|=active;
        sources[count++]={x,y,z,extra,mass,kind,turn,active,d};
    }
};
struct Here {F correction=0.f;Mask sampled=0;F thick,rain,free,shift=0.f,x=0,y=0,z=0,white=0,dim=1,extra=0;I kind=ivec(0),turn=ivec(0);Mask found,high;};
// Most packets of rays are in one kind of tile at one width: then nothing needs to be gathered.
static inline I same(const int* all,I k,Mask m){
    const I first=_mm512_broadcastd_epi32(_mm512_castsi512_si128(_mm512_maskz_compress_epi32(m,k)));
    if(!(m&_mm512_cmpneq_epi32_mask(k,first)))return ivec(all[_mm_cvtsi128_si32(_mm512_castsi512_si128(first))]);
    return _mm512_mask_i32gather_epi32(ivec(0),m,k,all,4);
}
// A sample of the same world-space volume at its own rank and depth.
// Both rank interpolation and the movement between angular levels are continuous.
static inline F projected(const Sky& s,I kind,F x,F y,F z,F rank,F fit,Mask who){
    using P=Projection;
    const auto& p=s.columns_;
    const F c=lo(hi(rank,0.f),2.f);
    const F r=sel(c<1.f,hi(c*127.5f,128.f+(c-1.f)*255.f),128.f+(c-1.f)*16.f);
    const F r0=lo(floorF(r),F(float(P::knots-2))),wr=r-r0;
    const I top=pick(p.last,kind),nz=pick(p.layers,kind);
    const F Z=hi(F(0),lo(z*(1.f/P::depth)-.5f,toF(nz)-1.f)),zf=floorF(Z),wz=Z-zf;
    const I first=addi(muli(toI(zf),P::knots),toI(r0)),span=muli(nz,P::knots);
    const I second=addi(first,ivec(P::knots));
    const F remain=toF(pick(s.m,kind))-zf*float(P::depth);
    const F unit=F(1.f/float(P::scale))/pick(s.step,kind);
    const F lower=unit*(1.f-wz)/hi(1.f,lo(float(P::depth),remain));
    const F upper=unit*wz/hi(1.f,lo(float(P::depth),remain-float(P::depth)));
    const F ratio=hi(1.f,fit*(1.f/P::width));
    const I level=_mm512_min_epi32(toI(F(_mm512_getexp_ps(ratio.v))),top);
    auto atLevel=[&](I l,Mask active){
        const I n=_mm512_srlv_epi32(pick(s.n,kind),addi(l,ivec(P::logWidth))),wrap=addi(n,ivec(-1));
        const F less=F(_mm512_castsi512_ps(_mm512_slli_epi32(_mm512_sub_epi32(ivec(127-P::logWidth),l),23)));
        const F X=x*less-.5f,Y=y*less-.5f,fx=floorF(X),fy=floorF(Y),u=X-fx,v=Y-fy;
        const I offset=same(p.start,addi(_mm512_slli_epi32(kind,3),l),active);
        const Mask high=active&(wz>0.f);
        F q[4];
        for(int i=0;i<4;i++){
            const I ix=band(addi(toI(fx),ivec(i&1)),wrap),iy=band(addi(toI(fy),ivec(i>>1)),wrap);
            const I a=addi(offset,_mm512_mullo_epi32(addi(_mm512_mullo_epi32(iy,n),ix),span));
            auto layer=[&](I b,Mask mask){
                const I pair=_mm512_mask_i32gather_epi32(ivec(0),mask,addi(a,b),p.sigma.data(),2);
                return mix(toF(band(pair,ivec(65535))),toF(_mm512_srli_epi32(pair,16)),wr);
            };
            q[i]=layer(first,active)*lower;
            if(high)q[i]=q[i]+layer(second,high)*upper;
        }
        return mix(mix(q[0],q[1],u),mix(q[2],q[3],u),v);
    };
    const F a=atLevel(level,who);
    const F part=footprint::phase(sq(F(_mm512_getmant_ps(ratio.v,_MM_MANT_NORM_1_2,_MM_MANT_SIGN_zero))));
    const Mask more=who&_mm512_cmplt_epi32_mask(level,top)&(part>0.f);
    if(!more)return a;
    return sel(more,mix(a,atLevel(_mm512_min_epi32(addi(level,ivec(1)),top),more),part),a);
}
static inline F interior(const Sky& s,I kind,F x,F y,F z,F rank,Mask who,bool parent){
    const auto& p=s.inner_;
    const F c=lo(hi(rank,0.f),2.f);
    const F r=sel(c<1.f,hi(c*127.5f,128.f+(c-1.f)*255.f),128.f+(c-1.f)*16.f);
    const F r0=lo(floorF(r),F(float(Interior::knots-2))),wr=r-r0;
    const I i=toI(r0),dz=pick(s.M,kind),W=_mm512_srli_epi32(pick(s.n,kind),3);
    const F Z=hi(F(0),lo(.25f*z-.5f,toF(dz)-1.f)),fz=floorF(Z),wz=Z-fz;
    const I n=parent?W:_mm512_slli_epi32(W,1),wrap=addi(n,ivec(-1));
    const F less=parent?F(.125f):F(.25f);
    const F X=x*less-.5f,Y=y*less-.5f,fx=floorF(X),fy=floorF(Y),u=X-fx,v=Y-fy;
    const I block=pick(p.coarse,kind),rows=addi(pick(p.first,kind),toI(fz));
    const I delta=addi(i,ivec(-Interior::knots));
    F q[4];
    for(int j=0;j<4;j++){
        const I ix=band(addi(toI(fx),ivec(j&1)),wrap),iy=band(addi(toI(fy),ivec(j>>1)),wrap);
        const I x8=parent?ix:_mm512_srli_epi32(ix,1),y8=parent?iy:_mm512_srli_epi32(iy,1);
        const I b=addi(_mm512_mullo_epi32(y8,W),x8);
        const I k=parent?ivec(4):addi(band(ix,ivec(1)),band(_mm512_slli_epi32(iy,1),ivec(2)));
        const I row=addi(rows,_mm512_mullo_epi32(addi(muli(b,5),k),dz));
        const I off=_mm512_mask_i32gather_epi32(ivec(0),who,addi(block,b),p.base.data(),4);
        auto layer=[&](I pos,Mask read){
            const I h=_mm512_mask_i32gather_epi32(ivec(0),read,pos,p.ranges.data(),4);
            const I first=band(_mm512_srli_epi32(h,16),ivec(255)),end=_mm512_srli_epi32(h,24);
            const Mask active=read&_mm512_cmpge_epi32_mask(i,first)&_mm512_cmplt_epi32_mask(i,end);
            if(!active)return F(0);
            const I k=addi(addi(off,delta),band(h,ivec(65535)));
            const I data=_mm512_mask_i32gather_epi32(ivec(0),active,k,p.extinction.data(),2);
            const F a=toF(band(data,ivec(65535))),b=toF(_mm512_srli_epi32(data,16));
            return mix(a,b,wr);
        };
        q[j]=layer(row,who);
        if(const Mask upper=who&(wz>0.f))q[j]=mix(q[j],layer(addi(row,ivec(1)),upper),wz);
    }
    return mix(mix(q[0],q[1],u),mix(q[2],q[3],u),v)*((.25f/float(Interior::scale))/pick(s.step,kind));
}
static inline F footprint(const Sky& s,I kind,F x,F y,F z,F rank,F fit,Mask who){
    const Mask intermediate=who&(fit<16.f)&_mm512_cmpneq_epi32_mask(pick(s.inner_.available,kind),ivec(0));
    const Mask narrow=intermediate&(fit<8.f),middle=intermediate&(fit>4.f),broad=who&~(intermediate&~(fit>8.f));
    F small(0),medium(0),large(0);
    if(narrow)small=interior(s,kind,x,y,z,rank,narrow,false);
    if(middle)medium=interior(s,kind,x,y,z,rank,middle,true);
    if(broad)large=projected(s,kind,x,y,z,rank,hi(16.f,fit),broad);
    const F between=mix(small,medium,sat(footprint::phase<4,8>(sq(fit))));
    return sel(intermediate,sel(narrow,between,mix(medium,large,sat(footprint::phase<8,16>(sq(fit))))),large);
}
// The volume stores a positive square root of extinction inside a
// cloud and a negative saturation deficit outside it. Both approach
// zero at the same surface. Keep their two moments separate until
// after scaling. A trace of cloud in one level must not erase the dry
// margin in the other one before applying the weather correction.
static inline F mixColumn(F a,F b,F fraction){
    // An interpolant written as a + (b-a)*t cancels the last
    // sliver of extinction when only the fine level is wet and
    // t approaches one. Form its two nonnegative moments directly.
    const F depth=(1.f-fraction)*sq(hi(a,0.f))+fraction*sq(hi(b,0.f));
    const F margin=mix(lo(a,0.f),lo(b,0.f),fraction);
    return sqrtF(hi(depth,0.f))+margin;
}
static inline __attribute__((always_inline)) F cells(const Sky& s,I kind,I level,F x,F y,F z,Mask m,F& wet,I& brick,bool fine,F& variance,Mask combined=0,Mask active=0xffff){
    const I n=_mm512_srlv_epi32(pick(s.n,kind),level),deep=_mm512_srlv_epi32(addi(pick(s.m,kind),_mm512_sub_epi32(_mm512_sllv_epi32(ivec(1),level),ivec(1))),level);
    const F less=F(_mm512_castsi512_ps(_mm512_slli_epi32(_mm512_sub_epi32(ivec(127),level),23)));
    const I bz=_mm512_srli_epi32(addi(deep,ivec(7)),3);const F X=x*less-.5f,Y=y*less-.5f,Z=lo(hi(z*less-.5f,0.f),toF(_mm512_slli_epi32(bz,3))-.01f);
    const F fx=floorF(X),fy=floorF(Y),fz=floorF(Z),u=X-fx,v=Y-fy,w=Z-fz;const I wrap=addi(n,ivec(-1)),ix=band(toI(fx),wrap),iy=band(toI(fy),wrap),iz=toI(fz),nb=_mm512_srli_epi32(n,3),seven=ivec(7);
    const I at=addi(_mm512_mullo_epi32(addi(_mm512_mullo_epi32(_mm512_srli_epi32(iz,3),nb),_mm512_srli_epi32(iy,3)),nb),_mm512_srli_epi32(ix,3));
    brick=_mm512_mask_i32gather_epi32(ivec(-40),m,addi(pick(s.firstBrick,kind),at),s.native.data(),4);
    const Mask full=m&active&_mm512_cmpge_epi32_mask(brick,ivec(0));wet=F(0);variance=F(0);if(!full)return F(-60.f);
    const I c=addi(brick,addi(muli(addi(muli(band(iz,seven),9),band(iy,seven)),9),band(ix,seven)));
    auto small=[](I q,int up){return toF(_mm512_srai_epi32(_mm512_slli_epi32(q,up),24));};
    F a[4],b[4];I samples[4];
    for(int k=0;k<4;k++){
        const I q=_mm512_mask_i32gather_epi32(ivec(0),full,addi(c,ivec((k&1?9:0)+(k&2?81:0))),s.data,2);
        b[k]=small(q,8)-small(q,24);a[k]=small(q,24)+b[k]*u;samples[k]=q;
    }
    const I drops=(samples[0]|samples[1])|(samples[2]|samples[3]);
    if(_mm512_test_epi32_mask(drops,ivec(int(0xff00ff00u)))){
        F r[4];
        for(int k=0;k<4;k++)r[k]=mix(small(samples[k],16),small(samples[k],0),u);
        wet=mask(mix(mix(r[0],r[1],v),mix(r[2],r[3],v),w),full);
    }
    // The local subgrid variance is continuous across voxel faces. At a face
    // both polynomials reduce to the same four samples, unlike a cell slope.
    const F y0=mix(a[0],a[1],v),y1=mix(a[2],a[3],v);
    const F raw=mix(y0,y1,w);
    if(fine&&(full&((raw>-26.f)|(wet>0.f)|combined)))variance=u*(1.f-u)*mix(mix(sq(b[0]),sq(b[1]),v),mix(sq(b[2]),sq(b[3]),v),w)
        +v*(1.f-v)*mix(sq(a[1]-a[0]),sq(a[3]-a[2]),w)+w*(1.f-w)*sq(y1-y0);
    return sel(full,raw,F(-60.f));
}
// How much of a cloud is gone. A cloud stands or not as a whole, by its rank among all of the tile and by the cover at
// its middle. Where two pieces meet both leave out clouds, so that together they cover as much as each does alone: with
// w and 1 - w as their shares, 1 - (1 - c)^w and 1 - (1 - c)^(1 - w). Below 0 it has grown.
// Where decks of two kinds meet, the kind that pulls most on a cloud's middle has it. Each cell pulls with its own
// strength, less with distance: the border bends from cell to cell and runs between clouds.
struct Border {Mask same[4],mixed=0;F score[4][4],pull[4];};
static inline Border border(const Sky& s,Round& r,int deck,int k,Mask m){
    Border b;const auto& all=r.held[deck];
    for(int j=0;j<4;j++){
        r.at(deck,j,m);
        b.same[j]=_mm512_cmpeq_epi32_mask(all[j].kind,all[k].kind);b.mixed|=m&~b.same[j];
    }
    if(!b.mixed)return b;
    const float row=float(s.line());const F at=toF(r.cell),y=floorF((at+.5f)*(1/row)),fy=y-floorF((y+.5f)*(1/row))*row,x=at-y*row;
    for(int j=0;j<4;j++){
        const I id=addi(r.cell,ivec((j&1)+(j&2?s.line():0)));const F X=x+float(j&1),Y=fy+float(j>>1);
        // Even at the edges of a face, where the same cell has another number on the next one.
        const I h=_mm512_mullo_epi32(_mm512_xor_si512(id,_mm512_srli_epi32(id,7)),ivec(int(0x9E3779B1u)));
        b.pull[j]=sel((X<1.5f)|(Y<1.5f)|(X>row-2.5f)|(Y>row-2.5f),1.f,.6f+toF(_mm512_srli_epi32(h,24))*(.8f/255));
    }
    for(int i=0;i<4;i++)for(int j=0;j<4;j++)b.score[i][j]=mask(b.pull[j],_mm512_cmpeq_epi32_mask(all[i].kind,all[j].kind));
    return b;
}
static inline F held(const Border& b,const Round::Held* all,int k,F U,F V_){
    const F p=sat(U),q=sat(V_),near_[4]={(1.f-p)*(1.f-q),p*(1.f-q),(1.f-p)*q,p*q};F own=0,other=0,box=0,group=0;
    for(int j=0;j<4;j++){
        F sum=0;for(int i=0;i<4;i++)sum=sum+near_[i]*b.score[j][i];
        if(j==k)own=sum;else other=hi(other,mask(sum,Mask(~b.same[j])));
        // Pieces of one kind share what their kind has.
        const F dx=absF(U-float(j&1)),dy=absF(V_-float(j>>1));const auto& h=all[j];
        const F w=sel(h.oneX,1.f,sat(.5f+(.5f-dx)*(.5f/widest)))*sel(h.oneY,1.f,sat(.5f+(.5f-dy)*(.5f/widest)));
        if(j==k)box=w,group=group+w;
        else{const Mask tile=(j^k)==1?all[k].oneX:(j^k)==2?all[k].oneY:Mask(all[k].oneX&all[k].oneY);group=group+mask(w,Mask(b.same[j]&~tile&~h.duplicate(j,U,V_)));}
    }
    return sat(.5f+(own-other)*2.5f)*box/hi(group,1.e-4f);
}
template<bool shadow=false> static inline F gone(const Sky& s,Round& r,int deck,int k,F x,F y,F u,F v,F off,Mask m){
    r.ranks(deck,k,m);const Round::Held& h=r.held[deck][k];const F soft=pick(s.soft,h.kind);
    // Continuous decks use the same saturation deficit as the projected
    // columns. The sheet blend already weights their support at an edge.
    // Thinning them again here would expose the underlying weather grid.
    const Mask continuous=deck?m:Mask(m&_mm512_cmpneq_epi32_mask(pick(s.stratum,h.kind),ivec(0)));
    F response=0;
    if(continuous){
        const F deficit=1.f-mix(mix(h.corner[0],h.corner[1],u),mix(h.corner[2],h.corner[3],u),v);
        response=sel(deficit>0.f,128.f*sq(deficit),24.f*deficit);
        if constexpr(shadow){
            const F portion=deck?F(1):loadFraction(sat(1.f-deficit));
            response=sq(portion)*sat(1.f-response*(1/90.f));
        }
        m&=~continuous;
        if(!m)return response;
    }
    // Coverage is evaluated at the cloud's own column. Even a saturated
    // receiver deep inside a weather cell can be under a wide storm whose
    // centre lies beyond its support. Keep the same columns across that edge.
    const F X=x*.25f-.5f,Y=y*.25f-.5f,fx=floorF(X),fy=floorF(Y),a=X-fx,b=Y-fy,most=pick(s.most,h.kind),size=pick(s.wide,h.kind)*(4.e6f/cell);const I N=pick(s.N,h.kind),wrap=addi(N,ivec(-1)),at=pick(s.columns,h.kind);F o[4];
    const Mask sheet=m&~(soft<widest);Border edge;if(sheet)edge=border(s,r,deck,k,sheet);
    for(int e=0;e<4;e++){
        const I q=_mm512_mask_i32gather_epi32(ivec(0),m,addi(at,addi(_mm512_mullo_epi32(band(toI(fy+float(e>>1)),wrap),N),band(toI(fx+float(e&1)),wrap))),s.data,4);
        const F dx=(toF(_mm512_srai_epi32(_mm512_slli_epi32(q,24),24))+float(e&1)-a)*size,dy=(toF(_mm512_srai_epi32(_mm512_slli_epi32(q,16),24))+float(e>>1)-b)*size;
        const F U=u+dx*h.tx-dy*h.ty,V_=v+dx*h.ty+dy*h.tx,p=sat(U);F c=mix(mix(h.corner[0],h.corner[1],p),mix(h.corner[2],h.corner[3],p),sat(V_));
        F w=sel(h.oneX,1.f,sat(.5f+(k&1?U-.5f:.5f-U)*.5f/soft))*sel(h.oneY,1.f,sat(.5f+(k&2?V_-.5f:.5f-V_)*.5f/soft));if(edge.mixed)w=sel(edge.mixed,held(edge,r.held[deck],k,U,V_),w);const Mask part=m&(w<1.f);
        if(part)c=sel(part,(1.f-daylight::transmission(0.f-w*ln(1.f-lo(.998f,lo(c,1.f)*most))))/most+hi(c-1.f,0.f)*sel(soft<widest,w,sat(4.f*w))-.2f*sat(1.f-w*10.f),c);
        o[e]=rankLoss(byte(q,16),c);
    }
    const F rim=mask(sat((off-pick(s.fade,h.kind)+.05f)*20.f)*150.f,soft<widest);
    if constexpr(shadow){
        // A missing cloud takes no light. Reduce bounded area at each
        // physical column before interpolation. A large rank penalty on
        // a single dry column must not extinguish its wet neighbours.
        for(F& rank:o)rank=sat(1.f-(rank+rim)*(1/90.f));
        return sel(continuous,response,mix(mix(o[0],o[1],a),mix(o[2],o[3],a),b));
    }
    return sel(continuous,response,mix(mix(o[0],o[1],a),mix(o[2],o[3],a),b)+rim);
}
// The cell of the weather under a place, and where in it: fetches its pieces.
static inline void stand(const Sky& s,Round& r,V pos,Mask who,F& u,F& v){
    const auto& a=Sky::axes();const float n=float(s.head.weather);
    const auto p=[&]{                                          // face and cell, as in cloud-globe-read.hpp
        const V q(dot(pos,a.side),dot(pos,a.third),dot(pos,a.pole));const F ax=absF(q.x),ay=absF(q.y),az=absF(q.z);const Mask X=~((ax<ay)|(ax<az)),Y=~X&~(ay<az),Z=~(X|Y);
        const F side=sel(X,q.x,sel(Y,q.y,q.z)),over=1.f/absF(side);const Mask back=side<0.f;const F u=sel(X,sel(back,0.f-q.y,q.y),sel(Y,sel(back,q.x,0.f-q.x),q.y))*over,v=sel(Z,sel(back,q.x,0.f-q.x),q.z)*over;
        auto angle=[](F t){const F w=t*t;return t*(1.2732106f+w*(-.4235090f+w*(.2464272f+w*(-.1482469f+w*(.0670403f-w*.0149239f)))));};
        const I f=_mm512_mask_mov_epi32(_mm512_mask_mov_epi32(ivec(4),Y,ivec(2)),X,ivec(0));struct {I face;F x,y;} o{_mm512_mask_add_epi32(f,back,f,ivec(1)),(angle(u)+1.f)*(n*.5f)+.5f,(angle(v)+1.f)*(n*.5f)+.5f};return o;}();
    const F fx=lo(hi(floorF(p.x),0.f),n),fy=lo(hi(floorF(p.y),0.f),n),zero=0;u=p.x-fx;v=p.y-fy;r.face=p.face;r.x=p.x-.5f;r.y=p.y-.5f;const int row=s.line();
    const I id=addi(muli(addi(muli(p.face,row),toI(fy)),row),toI(fx));const Mask fresh=who&_mm512_cmpneq_epi32_mask(id,r.cell);if(fresh)r.enter(id,fresh);
}
// Position and direction are in the same tangent chart as stand().
// d atan2(u,r)/dt = (r*du-u*dr)/(r*r+u*u). Use the local metric
// instead of treating every cube cell as a square at the equator.
struct ChartSlope {F x,y;};
static inline ChartSlope chartSlope(const Sky& s,I face,V pos,V way){
    const auto& a=Sky::axes();
    const Mask X=_mm512_cmplt_epi32_mask(face,ivec(2));
    const Mask Z=_mm512_cmpge_epi32_mask(face,ivec(4));
    const Mask back=_mm512_test_epi32_mask(face,ivec(1));
    auto local=[&](V d){
        const V q(dot(d,a.side),dot(d,a.third),dot(d,a.pole));
        const F side=sel(X,q.x,sel(Z,q.z,q.y));
        const F h=sel(X,sel(back,0.f-q.y,q.y),sel(Z,q.y,sel(back,q.x,0.f-q.x)));
        const F v=sel(Z,sel(back,q.x,0.f-q.x),q.z);
        return V(h,v,sel(back,0.f-side,side));
    };
    const V p=local(pos),d=local(way);
    const F arc=float(s.head.weather)*(2.f/float(M_PI));
    auto slope=[&](F a,F b){return arc*(p.z*b-a*d.z)/(sq(p.z)+sq(a));};
    return {slope(p.x,d.x),slope(p.y,d.y)};
}
static inline F projectedSize(F size,F up,F wide,F step,Mask live){
    const F r=size/wide;
    if(!(live&(r>lo(F(1),step/wide))))return F(1.f);
    const F a=lo(1.f,absF(up));
    // Project the physical cell onto the plane normal to the ray.
    // The projected axes are wide and hypot(wide*cos,step*sin).
    // Compare the detector and cell by projected area even when
    // the vertical and horizontal sampling pitches are very different.
    const F ratio=1.f/hi(F(1.e-9f),sq(a)+sq(step/wide)*hi(0.f,1.f-sq(a)));
    const F target=sq(r)*sqrtF(ratio);
    return sqrtF(footprint::bilinearSupport(hi(1.f,target)));
}
// The two observers share the same dry bounds, material and path
// quadrature. A direct stellar ray needs extinction only. Removing its
// lighting coordinates here also removes the unused incident moments.
template<bool wideRay=false,bool fluxOnly=false>
static inline void find(const Sky& s,Round& r,V pos,F height,F up,V way,F size,Mask who,Here& out,F aperture=0,F before=0,F after=0,V residual=V(0),F stop=F(1.e3f),Blend* incident=nullptr){
    F u,v;stand(s,r,pos,who,u,v);
    bool tilted=false;ChartSlope drift;
    const F high=height-sea,steep=absF(up)+.012f;out.thick=F(-1.e4f);out.rain=F(0);out.found=out.high=0;
    // Sheets that overlap pass into one another: how much light all of them take, and their shares.
    F sheet[2]={F(0),F(0)},shares[2]={F(0),F(0)},most=F(-1.e4f),lid=F(1.f);                  // lid: height of the base of the high deck
    Mask potential[2],film=0;F streamed=1;
    F cumulative[2]={F(0),F(0)},raining=0.f;
    F falling[2]={F(0),F(0)},wetPrefix[2]={F(0),F(0)};
    // A quadrature point owns half of each neighbouring interval.
    // These limits are computed from the geometric grid, independent
    // of which empty cells happened to be traversed earlier.
    const F halfSpan=.5f*(before+after);
    const Mask integrated=who&(halfSpan>0.f);
    const F margin=.5f*absF(up)*hi(before,after),segment=.5f*(before+after);
    {   // above or below all cloud round here: to the end of the square, or to the height of the clouds
        const int W=s.head.weather/4;const F X=r.x*.25f,Y=r.y*.25f,fx=lo(hi(floorF(X),0.f),float(W-1)),fy=lo(hi(floorF(Y),0.f),float(W-1));const I block=addi(muli(addi(muli(r.face,W),toI(fy)),W),toI(fx));const I q=_mm512_i32gather_epi32(block,s.room.data(),4);
        const F over=high-toF(_mm512_srli_epi32(q,16))*4.e-6f,under=toF(band(q,ivec(65535)))*4.e-6f-high;const Mask out_=who&((over>margin)|(under>margin));
        const F side=.5f-hi(absF(X-fx-.5f),absF(Y-fy-.5f));out.free=sel(out_,lo(hi(side,0.f)*.05f+.01f,hi(over,under)/steep),F(.0060f));who&=~out_;if(!who)return;
        // A missing layer must not alter either the next integration
        // distance or the optical veil over lower cloud. free never
        // exceeds six kilometres inside the volume. The veil ramps over
        // the last kilometre below the high base.
        const I bounds=_mm512_i32gather_epi32(block,s.clearance.data(),4);
        const F lowTop=toF(band(bounds,ivec(65535)))*4.e-6f;
        const F highBottom=toF(_mm512_srli_epi32(bounds,16))*4.e-6f;
        potential[0]=who&~(high-lowTop>.006f*steep);
        potential[1]=who&~(highBottom-high>hi(.006f*steep,F(.001f)));
    }
    const I desc=_mm512_mask_i32gather_epi32(ivec(0),who,r.cell,s.stencil.data(),4);
    const I removedX=band(_mm512_srli_epi32(desc,8),_mm512_mask_blend_epi32(u>.5f,ivec(170),ivec(85)));
    const I removedY=band(_mm512_srli_epi32(desc,16),_mm512_mask_blend_epi32(v>.5f,ivec(204),ivec(51)));
    I visible=_mm512_andnot_si512(_mm512_or_si512(removedX,removedY),desc);
    // Keep the relative order of the two decks when both can
    // contribute and they do not have the same owning corner.
    // Equal extinction can otherwise attach rain to a dry surface.
    const Mask both=_mm512_test_epi32_mask(desc,ivec(1<<24))&_mm512_test_epi32_mask(desc,ivec(1<<25));
    const Mask overlap=potential[0]&potential[1]&~both;
    visible=_mm512_mask_mov_epi32(visible,overlap,ivec(255));
    for(int k=0;k<4;k++){
        const F dx=u-float(k&1),dy=v-float(k>>1),off=hi(absF(dx),absF(dy))-.5f;const Mask near_=who&(off<widest);
        // A ray already outside the cloud layers must keep its own safe step even
        // while another lane is still inside. The bank may extend that lane later.
        out.free=sel(who&~near_,lo(out.free,(off-widest)*.0125f),out.free);if(k&&!near_)continue;
        for(int deck=0;deck<2;deck++){
            const Mask folded=k?0:_mm512_test_epi32_mask(visible,ivec(1<<(24+deck)));
            const Mask test=(near_|folded)&potential[deck]&_mm512_test_epi32_mask(visible,ivec(1<<(4*deck+k)));
            if(!test)continue;
            const auto& h=r.at(deck,k,test);
            // Upper air always uses the continuous pressure law, even
            // when only part of the simulated layer contains ice.
            const F fade=deck?F(widest):pick(s.fade,h.kind);
            const Mask on=test&h.there&(folded|((off<fade)&~h.duplicate(k,u,v)));
            if(!on)continue;
            if(deck)lid=sel(on,lo(lid,h.q[13]),lid);
            const F over=high-h.q[13],inside=pick(s.inside,h.kind);
            // Below the base the rain has the way to the ground that it had in the tile.
            const F rise=sel(over<0.f,h.rain,h.q[14]),physical=inside+over*rise,top=toF(pick(s.m,h.kind));
            const F first=pick(s.first,h.kind);
            const F bottom=(first-inside)/hi(1.e-6f,sel(first<inside,h.rain,h.q[14]));
            const F gap=hi(over-h.above,bottom-over);
            Mask in=on&~(gap>0.f);
            const Mask intersects=in|(on&~(gap>margin));
            // A large angular footprint can cover the entire depth of a
            // cloud. Bound the vertical distance by the physical layer
            // even then, including empty bricks near its illuminated top.
            // A sparse brick never certifies more than a third of its layer.
            const F slab=h.height;
            out.free=sel(on,lo(out.free,sel(in,slab/steep,gap/steep)),out.free);
            if(!intersects)continue;
            const V rel=(pos-V(h.q[0],h.q[1],h.q[2]))+residual;const V along(h.q[3],h.q[4],h.q[5]);
            const F x=dot(rel,along)+h.q[6]+h.q[8]*r.since,y=dot(rel,h.side)+h.q[7]+h.q[9]*r.since,wide=pick(s.wide,h.kind);
            const F ratio=projectedSize(size,up,wide,pick(s.step,h.kind),intersects);
            F z=physical;
            // During the handoff evaluate both footprints in the same ray.
            // Their optical depths are blended before applying Beer's law.
            Mask wide_=0,full=0;
            F fraction=0,broad=0,centre=z,covered=1,below=mask(F(1),over<0.f);
            constexpr float start=1.f;
            if(intersects&(ratio>start)){
                // Both footprints are measured on the same material.
                // The angular support changes their weights continuously.
                const F amt=sat(footprint::phase<1,4>(sq(ratio)));
                wide_=intersects&(amt>0.f)&_mm512_cmpneq_epi32_mask(pick(s.columns_.enabled,h.kind),ivec(0));
                if(wide_){
                    // A filtered sample at one depth says nothing about the
                    // next one. Only the original brick map can prove an
                    // interval empty. Do not skip unexamined depth slices.
                    out.free=mask(out.free,Mask(~wide_));
                    r.ranks(deck,k,wide_);
                    F c=mix(mix(h.corner[0],h.corner[1],u),mix(h.corner[2],h.corner[3],u),v);
                    if(!deck){
                        const F soft=pick(s.soft,h.kind),most=pick(s.most,h.kind);
                        const F w=sel(h.oneX,1.f,sat(.5f+(.5f-absF(dx))*(.5f/soft)))*sel(h.oneY,1.f,sat(.5f+(.5f-absF(dy))*(.5f/soft)));
                        // A sheet already crossfades its entire illuminated
                        // support by area. Do not thin it a second time at
                        // the edge of a weather cell.
                        const Mask part=wide_&(soft<widest)&(w<1.f);
                        if(part)c=sel(part,(1.f-daylight::transmission(0.f-w*ln(1.f-lo(.998f,lo(c,1.f)*most))))/most+hi(c-1.f,0.f)*sel(soft<widest,w,sat(4.f*w))-.2f*sat(1.f-w*10.f),c);
                    }
                    if(integrated&wide_){
                        // Map both faces of the integration cell to the
                        // original physical column. Clipping is continuous
                        // even as an unresolved layer enters the interval.
                        auto clip=[&](F dz){
                            return lo(top,hi(first,inside+dz*sel(dz<0.f,h.rain,h.q[14])));
                        };
                        // The segment and the physical slab intersect in
                        // height. Form the missing portions relative to the
                        // knot so a narrow grazing interval stays accurate.
                        // A tangent uses the local support limit. Neither
                        // endpoint depends on an arbitrary lens threshold.
                        const F from=-.5f*up*before,to=.5f*up*after;
                        const F a=clip(over+from),b=clip(over+to);
                        const F absent=hi(0.f,bottom-over-lo(from,to))+
                                       hi(0.f,over-h.above+hi(from,to));
                        const F extent=absF(up)*halfSpan;
                        const F inSlab=sel(extent>1.e-10f,
                            sat(1.f-absent/hi(1.e-10f,extent)),mask(F(1),in));
                        covered=sel(integrated,inSlab,1.f);
                        centre=sel(integrated,(a+b)*.5f,z);
                        // Cloud and falling water can have different vertical
                        // scales. A knot that crosses the base owns their two
                        // disjoint intervals, with the same clipping as above.
                        if(!deck){
                            const F firstFace=hi(bottom,over+lo(from,to));
                            const F lastFace=lo(F(0),over+hi(from,to));
                            below=sel(integrated&(extent>1.e-10f),
                                lo(covered,hi(F(0),lastFace-firstFace)/hi(1.e-10f,extent)),below*covered);
                        }
                    }
                    broad=footprint(s,h.kind,x,y,centre,c,ratio,wide_);
                    fraction=mask(amt,wide_);
                    in&=fraction<1.f;
                }
            }
            const F chord=segment*hi(absF(up)*rise,1.f/wide);
            const Mask refine=intersects&(fraction<1.f)&(chord>.45f);
            F vx(0),vy(0),blend(0);
            if(refine){
                vx=dot(way,along);vy=dot(way,h.side);
                const F widthInCells=segment*hi(absF(up)*rise,hi(absF(vx),absF(vy)));
                blend=smooth(.45f,.85f,widthInCells);
            }
            F wet(0),variance(0),t(-60.f);
            if(in){
                I brick;
                t=cells(s,h.kind,ivec(0),x,y,z,in,wet,brick,!deck&&s.head.eddies&&(in&(size<21.e-6f)),variance,0,blend<1.f);
                full=in&_mm512_cmpge_epi32_mask(brick,ivec(0));
                const Mask clear=in&~full;

                if(clear){                                         // out of this empty brick, and over the empty ones behind it
                    const F vx=dot(way,along),vy=dot(way,h.side),vz=up*h.q[14],b=8.f,ib=.125f;
                    auto wall=[&](F q,F speed){const F e=q*ib-.0625f,f=e-floorF(e);return sel(speed>0.f,1.f-f,f)*b/hi(absF(speed),1.e-3f);};
                    const F leave=lo(lo(wall(x,vx),wall(y,vy)),wall(z,vz)),more=(toF(_mm512_sub_epi32(ivec(-1),brick)))*b/hi(hi(absF(vx),absF(vy)),hi(absF(vz),1.e-3f));
                    out.free=sel(clear,lo(out.free,leave+more),out.free);
                }
            }
            if(!(full|wide_|refine))continue;
            const F lacks=0.f-t;
            F much(1.f);
            if(deck){
                const Mask read=full|wide_|refine;
                if(read&~film){r.veil(read,u,v,up,streamed,out.white);film|=read;}
                much=streamed;
            }
            const F gain=pick(s.gain,h.kind)*much;const Mask some=full&((t>-26.f)|(wet>0.f));F less=0.f;
            const Mask smoothDeck=deck?refine:refine&_mm512_cmpneq_epi32_mask(pick(s.stratum,h.kind),ivec(0));
            if(some){less=gone(s,r,deck,k,x,y,u,v,off,some);t=sel(some,t-less,t);wet=sel(some,wet*sat(1.f-less*(1/90.f)),wet);}
            if(smoothDeck&~some)r.ranks(deck,k,smoothDeck&~some);
            F kept(1.f);
            if(!deck){
                const Mask sheet=some&_mm512_cmpneq_epi32_mask(pick(s.stratum,h.kind),ivec(0));
                if(sheet){
                    const F supply=mix(mix(h.corner[0],h.corner[1],u),mix(h.corner[2],h.corner[3],u),v);
                    kept=sel(sheet,loadFraction(sat(supply)),kept);
                    wet=wet*kept;
                }
            }
            F extra(0.f);
            const F close=s.head.eddies?sat(1.5f-size*(1.e6f/14.f)):F(0);const Mask fine=deck?0:some&(close>0.f)&(t>-26.f)&(t<70.f);
            if(fine){
                // An orthogonal lattice with integer coefficients. Its rows have
                // length three, so successive samples stay correlated. The
                // wind may wrap by a whole tile without a phase jump.
                const F w=eddy(s,x+2.f*(y+z),y+2.f*(x-z),2.f*(y-x)-z,fine);
                // Fade at both the sparse support boundary and the weather-adjusted edge.
                const F edge=sat((26.f-hi(lacks,0.f-t))*(1.f/22.f))*sat((70.f-absF(t))*(1/54.f));
                const F delta=mask(close*w*sqrtF(lo(variance,F(1024.f)))*(1.05f/40.f)*edge,fine);
                t=t+delta;
                // Correlated path to the sun-facing side of this eddy. The
                // smooth part of the density is already in the solar field.
                extra=delta*sq(gain*kept)*wide*(1.f/3.f)*hi(t+16.f,0.f);
            }
            F state=(t+mask(F(16.f)*sat(t*.25f),t>0.f))*(gain*kept),support=sat(t*.05f);

            // Integrate over the knot's own interval in material coordinates.
            // A missed cloud wall can sit entirely between consecutive knots.
            // The samples use the same local column, time and atmospheric light.
            F hitX=x,hitY=y,hitZ=z,offset=0.f;
            F early=0.f,dropsEarly=0.f;
            if(refine){

                const Mask read=refine&(blend>0.f);
                const Mask other=deck?0:read&_mm512_cmpeq_epi32_mask(pick(s.stratum,h.kind),ivec(0));
                if(read){
                    const Mask sheet=~(pick(s.soft,h.kind)<widest);
                    if(!tilted){drift=chartSlope(s,r.face,pos,way);tilted=true;}
                    const F du=drift.x,dv=drift.y;
                    const F start=mask(sq(hi(F(0),state))*sel(sheet,support,1.f),full);
                    F depth=0.f,rain=0.f,moment=0.f,incident=0.f;
                    // Traverse the true trilinear cells. Rays cross the same
                    // physical planes irrespective of their angle or distance
                    // from the weather chart's origin. The vertical scale
                    // changes between condensed and falling water.
                    const F left=-.5f*before,right=.5f*after;
                    const F inv=1.f/hi(segment,F(1.e-12f));
                    const Mask cut=read&(stop>left)&(stop<right);
                    if constexpr(!fluxOnly)out.sampled|=read;
                    const F span=(stop-left)*inv;
                    const F far(1.e3f);
                    auto reciprocal=[&](F v){
                        return sel(absF(v)>1.e-8f,1.f/sel(absF(v)>1.e-8f,v,F(1)),far);
                    };
                    const F iu=reciprocal(up),cap=(h.above-over)*iu,floor=(bottom-over)*iu;
                    F cursor=hi(left,lo(cap,floor)),limit_=lo(right,hi(cap,floor));
                    const Mask tangent=~(absF(up)>1.e-8f);
                    cursor=sel(tangent,left,cursor);
                    limit_=sel(tangent,sel(in,right,left),limit_);
                    const Mask through=read&(cursor<limit_);
                    auto horizontal=[&](F a,F velocity){
                        const F here=a+velocity*cursor-.5f;
                        const F face=floorF(here)+sel(velocity>0.f,F(1),F(0));
                        return sel(absF(velocity)>1.e-8f,(face+.5f-a)*reciprocal(velocity),far);
                    };
                    F stopX=horizontal(x,vx),stopY=horizontal(y,vy);
                    const F stepX=absF(reciprocal(vx)),stepY=absF(reciprocal(vy));
                    const F dz=over+up*cursor;
                    const F z0=inside+dz*sel(dz<0.f,h.rain,h.q[14]);
                    const F sign=sel(up>0.f,F(1),F(-1));
                    F face=floorF(z0-.5f)+1.f+.5f*sign;
                    const F rainStep=iu/hi(1.e-8f,h.rain);
                    const F skyStep=iu/hi(1.e-8f,h.q[14]);
                    const F cross=sel(tangent,far,-over*iu);
                    auto vertical=[&](F z){
                        return sel(tangent,far,cross+(z-inside)*sel(z<inside,rainStep,skyStep));
                    };
                    F stopZ=vertical(face),baseStep=sel(cross>cursor,cross,far);
                    constexpr int B=Sky::blockBits;
                    const I width=pick(s.n,h.kind),W=_mm512_srli_epi32(width,B);
                    const I wrap=addi(width,ivec(-1)),seven=ivec(7);
                    const I startSpan=pick(s.firstSpan,h.kind),source=pick(s.wordOrigin,h.kind);
                    const F ceiling=toF(_mm512_slli_epi32(_mm512_srli_epi32(addi(pick(s.m,h.kind),seven),3),3))-.01f;
                    const F dry=1.f-hi(hi(h.corner[0],h.corner[1]),hi(h.corner[2],h.corner[3]));
                    const F lowRank=sel(other,F(-26.f),sel(dry>0.f,128.f*sq(dry),24.f*dry));
                    const F margin=deck?F(0):sel(close>0.f,F(26.f),F(0));
                    const I threshold=toI(floorF(32.f+hi(F(-26.f),lowRank-margin)-.001f));
                    for(Mask live=through;live;live=through&(cursor<limit_)){
                        const F edge=lo(lo(stopX,stopY),lo(stopZ,baseStep));
                        const F a=cursor,b=lo(limit_,edge);
                        const Mask part=live&(b>a);
                        const Mask crossed=live&~(edge>limit_);
                        stopX=sel(crossed&(~(stopX>edge)),stopX+stepX,stopX);
                        stopY=sel(crossed&(~(stopY>edge)),stopY+stepY,stopY);
                        face=sel(crossed&(~(stopZ>edge)),face+sign,face);
                        stopZ=vertical(face);
                        baseStep=sel(crossed&(~(baseStep>edge)),far,baseStep);
                        cursor=sel(live,hi(cursor,b),cursor);
                        if(!part)continue;
                        // Midpoint identifies the cell, both Gaussian
                        // evaluations use its eight original corner values.
                        const F here=.5f*(a+b);
                        const F dz=over+up*here;
                        const F X=x+vx*here-.5f,Y=y+vy*here-.5f;
                        const F Z=lo(ceiling,hi(0.f,inside+dz*sel(dz<0.f,h.rain,h.q[14])-.5f));
                        const F fx=floorF(X),fy=floorF(Y),fz=floorF(Z);
                        const I ix=band(toI(fx),wrap),iy=band(toI(fy),wrap),iz=toI(fz);
                        const I site=addi(_mm512_srli_epi32(ix,B),_mm512_mullo_epi32(W,
                            addi(_mm512_srli_epi32(iy,B),_mm512_mullo_epi32(W,_mm512_srli_epi32(iz,B)))));
                        const I header=_mm512_mask_i32gather_epi32(ivec(0),part,addi(startSpan,site),s.spans.data(),4);
                        const Mask possible=part&_mm512_cmpgt_epi32_mask(_mm512_srli_epi32(header,24),threshold);
                        if(!possible)continue;
                        const I brick=addi(source,muli(band(header,ivec(0x00ffffff)),729));
                        const I cell=addi(brick,addi(muli(addi(muli(band(iz,seven),9),band(iy,seven)),9),band(ix,seven)));
                        const auto loadPair=[&](int n){
                            return _mm512_mask_i32gather_epi32(ivec(0),possible,addi(cell,ivec(n)),s.data,2);
                        };
                        const I raw[4]={loadPair(0),loadPair(9),loadPair(81),loadPair(90)};
                        const I traces=(raw[0]|raw[1])|(raw[2]|raw[3]);
                        const Mask rainHere=_mm512_test_epi32_mask(traces,ivec(int(0xff00ff00u)));
                        const auto signedCode=[](I q,int up){return toF(_mm512_srai_epi32(_mm512_slli_epi32(q,up),24));};
                        F value[4],slope[4];
                        for(int j=0;j<4;j++){
                            value[j]=signedCode(raw[j],24);
                            slope[j]=signedCode(raw[j],8)-value[j];
                        }
                        constexpr int samples=2;
                        for(int sample=0;sample<samples;sample++){
                        const F delta=a+(b-a)*(sample?.788675135f:.211324865f);
                        const F norm=mask((b-a)*inv*.5f,possible);
                        const F offset=over+up*delta,sz=inside+offset*sel(offset<0.f,h.rain,h.q[14]);
                        const F sx=x+vx*delta,sy=y+vy*delta;
                        const F fx_=sat(sx-.5f-fx),fy_=sat(sy-.5f-fy),fz_=sat(sz-.5f-fz);
                        F water(0),var(0);
                        F row[4];
                        for(int i=0;i<4;i++)row[i]=value[i]+slope[i]*fx_;
                        const F p0=mix(row[0],row[1],fy_),p1=mix(row[2],row[3],fy_);
                        const F v0=mix(p0,p1,fz_);
                        if(rainHere){
                            F r[4];
                            for(int i=0;i<4;i++)r[i]=mix(signedCode(raw[i],16),signedCode(raw[i],0),fx_);
                            water=mix(mix(r[0],r[1],fy_),mix(r[2],r[3],fy_),fz_);
                        }
                        const Mask act=possible&((v0>-26.f)|(water>0.f));
                        if(!act)continue;
                        const F su=sat(u+du*delta),sv=sat(v+dv*delta);
                        const F deficit=1.f-mix(mix(h.corner[0],h.corner[1],su),mix(h.corner[2],h.corner[3],su),sv);
                        F limit=sel(deficit>0.f,128.f*sq(deficit),24.f*deficit);
                        if(other&act){
                            const F rim=hi(absF(su-float(k&1)),absF(sv-float(k>>1)))-.5f;
                            limit=sel(other,gone(s,r,deck,k,sx,sy,su,sv,rim,other&act),limit);
                        }
                        const F retention=deck?F(1):sel(other,F(1),loadFraction(sat(1.f-deficit)));
                        F amp=v0-limit;
                        const Mask grain=deck?0:act&(close>0.f)&(amp>-26.f)&(amp<70.f);
                        F local=0.f;
                        if(grain){
                            var=fx_*(1.f-fx_)*mix(mix(sq(slope[0]),sq(slope[1]),fy_),mix(sq(slope[2]),sq(slope[3]),fy_),fz_)
                               +fy_*(1.f-fy_)*mix(sq(row[1]-row[0]),sq(row[3]-row[2]),fz_)+fz_*(1.f-fz_)*sq(p1-p0);
                            const F e=eddy(s,sx+2.f*(sy+sz),sy+2.f*(sx-sz),2.f*(sy-sx)-sz,grain);
                            const F edge=sat((26.f+lo(v0,amp))*(1.f/22.f))*sat((70.f-absF(amp))*(1/54.f));
                            const F split=mask(close*e*sqrtF(lo(var,F(1024.f)))*(1.05f/40.f)*edge,grain);
                            amp=amp+split;
                            local=split*sq(gain*retention)*wide*(1.f/3.f)*hi(amp+16.f,0.f);
                        }
                        const F main=hi(0.f,amp);

                        const F condensed=mask(sq((main+16.f*sat(.25f*main))*(gain*retention))*sel(sheet,sat(.05f*main),1.f)*norm,act);
                        const F drops=mask(sq(water*retention*sat(1.f-limit*(1/90.f)))*norm,act);
                        depth=depth+condensed;
                        incident=incident+condensed*local;
                        rain=rain+drops;
                        if(cut){
                            const F f=mask(sat((stop-a)/hi(1.e-12f,b-a))-span,cut);
                            early=early+f*condensed;
                            dropsEarly=dropsEarly+f*drops;
                        }
                        moment=moment+delta*(condensed+drops*sq(.1f*gain));
                        }
                    }
                    state=sel(read,sqrtF(hi(0.f,mix(start,depth,blend))),state);
                    extra=sel(read,mix(start*extra,incident,blend)/hi(sq(state),F(1.e-9f)),extra);
                    wet=sel(read,sqrtF(hi(0.f,mix(sq(wet),rain,blend))),wet);
                    const F d=mask(moment*blend/hi(1.e-9f,sq(state)+sq(wet*gain*.1f)),read);
                    hitX=x+vx*d;hitY=y+vy*d;hitZ=z+up*rise*d;
                    offset=mask((moment-.25f*(after-before)*(depth+rain*sq(gain*.1f)))*blend/
                                hi(1.e-9f,sq(state)+sq(wet*gain*.1f)),read);
                    if(cut){
                        const F w=(1.f-fraction)*blend;
                        early=early*w;
                        dropsEarly=dropsEarly*(w*sq(gain*.1f));
                    }
                    support=sel(read,1.f,support);
                    full|=read&((state>0.f)|(wet>0.f));
                }
            }
            if(wide_){
                // The integrated coefficients are per metre of material,
                // not per metre of altitude. The horizontal displacement
                // is unchanged in the chart. Only the vertical component
                // changes with the profile. Preserve their Euclidean length
                // at every angle, including a horizontal, vertical or clipped
                // path and the two different stretches across the base.
                F length=covered;
                if(!deck){
                    const F tangent=hi(F(0),1.f-sq(up));
                    const F unit=up*pick(s.step,h.kind);
                    const F cloud=sqrtF(tangent+sq(unit*h.q[14]));
                    const F rain=sqrtF(tangent+sq(unit*h.rain));
                    length=(covered-below)*cloud+below*rain;
                }
                const F filtered=hi(F(0),broad)*(deck?much*much*length:length);
                const F weight=sel(pick(s.soft,h.kind)<widest,1.f,support);
                const F old=mask(sq(hi(F(0),state))*weight,full);
                const F depth=hi(F(0),sel(fraction<1.f,mix(old,filtered,fraction),filtered));
                // Clear air carries a signed distance to the cloud edge.
                // Discarding it as soon as the broad footprint contributes
                // would change the first lit sample and the next step too.
                // Keep its sign and value at the inner limit, then let its
                // influence fall as the resolved part loses area.
                state=sel(wide_,sqrtF(depth),state);
                support=sel(wide_,mask(F(1.f),state>0.f),support);
                wet=sel(wide_,wet*sqrtF(hi(F(0),1.f-fraction)),wet);
                full|=wide_&(state>0.f);
            }
            if(wide_){
                // The fine integral can illuminate a point displaced on
                // all three axes. Its entire displacement must disappear
                // as the projected footprint acquires its final share.
                hitX=sel(wide_,mix(hitX,x,fraction),hitX);
                hitY=sel(wide_,mix(hitY,y,fraction),hitY);
                hitZ=sel(wide_,mix(hitZ,centre,fraction),hitZ);
            }
            // The profile can use an untapered extinction coefficient
            // while its chart still fades by overlap. Keep the two
            // operations separate so pressure, rays and light agree.
            const Mask tapered=~(pick(s.soft,h.kind)<widest);
            const Mask flat=deck?full:Mask(full&tapered);

            F weighed=state;
            if(flat&((state>0.f)|(wet>0.f))){
                // A sheet owns the same horizontal area in a falling
                // shower as it does in cloud. The dry condensate edge
                // cannot attenuate rain below the cloud base.
                const F area=sel(h.oneX,1.f,sat(.5f-(absF(dx)-.5f)*(.5f/widest)))*
                             sel(h.oneY,1.f,sat(.5f-(absF(dy)-.5f)*(.5f/widest)));
                const F part=area*sel(tapered,support,1.f);
                const F shower=mask(area*sq(wet*gain*.1f),flat);
                falling[deck]=falling[deck]+shower;
                if constexpr(!fluxOnly)wetPrefix[deck]=wetPrefix[deck]+mask(area*dropsEarly,flat);
                const F energy=mask(part*state*state,flat);
                sheet[deck]=sheet[deck]+energy;shares[deck]=shares[deck]+mask(part,flat);
                if(!fluxOnly&&incident){
                    const F total=energy+shower;
                    const Mask emitting=flat&(total>0.f);
                    if(emitting)incident->record(deck,emitting,hitX,hitY,hitZ,h.kind,h.phase,extra,total);
                }
                if constexpr(!fluxOnly)cumulative[deck]=cumulative[deck]+mask(part*early,flat);
                weighed=sel(flat&(state>0.f),state*part,state);
            }
            const Mask best=full&((weighed>most)|~out.found);most=sel(best,weighed,most);out.thick=sel(best&~flat,hi(state,out.thick),out.thick);
            if constexpr(!fluxOnly){
                out.extra=sel(best,extra,out.extra);
                out.shift=sel(best,offset*(1.f-fraction),out.shift);
                out.correction=sel(best&~flat,early,out.correction);
            }
            const Mask fallingHere=full&~flat&(wet*gain*.1f>out.rain);
            if constexpr(!fluxOnly)raining=sel(fallingHere,dropsEarly,raining);
            out.rain=sel(fallingHere,wet*gain*.1f,out.rain);
            if constexpr(!fluxOnly){
                out.x=sel(best,hitX,out.x);out.y=sel(best,hitY,out.y);out.z=sel(best,hitZ,out.z);
                out.kind=_mm512_mask_mov_epi32(out.kind,best,h.kind);
                out.turn=_mm512_mask_mov_epi32(out.turn,best,h.phase);
                out.high=deck?out.high|best:out.high&~best;
            }
            out.found|=best;
        }
    }
    // Missing neighbours are clear air. Dividing by just the cloudy
    // weights cancels the last piece's fade and cuts a hard square in
    // the sky. Renormalise only when corners overlap by more than one.
    for(int d=0;d<2;d++)if(const Mask any=(shares[d]>0.f)|(falling[d]>0.f)){
        const F scale=hi(shares[d],1.f);
        const F value=sqrtF(sheet[d]/scale);
        if(!fluxOnly&&incident){
            const Mask chosen=any&((value>out.thick)|((falling[d]>0.f)&~(out.thick>0.f)));
            const Mask combine=chosen&incident->mixed[d];
            if(combine){
                incident->scale=sel(combine,1.f/hi(sheet[d]+falling[d],F(1.e-20f)),incident->scale);
                incident->upper=d?incident->upper|combine:incident->upper&~combine;
                out.high=d?out.high|combine:out.high&~combine;
            }
            incident->use=(incident->use&~chosen)|combine;
        }
        if constexpr(!fluxOnly)out.correction=sel(any&(value>out.thick),cumulative[d]/scale,out.correction);
        out.thick=sel(any,hi(out.thick,value),out.thick);
    }
    for(int d=0;d<2;d++)if(const Mask wetter=falling[d]>sq(out.rain)){
        out.rain=sel(wetter,sqrtF(falling[d]),out.rain);
        if constexpr(!fluxOnly)raining=sel(wetter,wetPrefix[d],raining);
    }
    if constexpr(!fluxOnly)out.correction=out.correction+raining;
    out.thick=sel(out.found&~(out.thick>0.f),lo(most,0.f),out.thick);
    if constexpr(!fluxOnly)if(const Mask low=out.found&~out.high&((out.thick>0.f)|(out.rain>0.f)))out.dim=mix(r.dim(low,u,v),F(1),sat((high-lid)*1000.f+1.f));   // tops that reach the high deck stand in the open
}
struct Glow {F straight,young,old,sky;};
// The stored sun samples belong to the tile. Read its four enclosing directions at
// the point being lit, not at the eye. A player, a second camera, and the surface
// below therefore see the same continuous lighting. There is no view-keyed cache.
struct SunDirections {F up,elevation;I bearing[2],offsets[4];F weights[4];};
static inline SunDirections sunDirections(V pos,V sun,I turn){
    const V up=norm(pos);
    const Mask framed=_mm512_test_epi32_mask(turn,ivec(1<<30));
    auto axis=[](I q){return toF(band(q,ivec(32767)))*(1.f/16383.5f)-1.f;};
    const F x=axis(turn),y=axis(_mm512_srli_epi32(turn,15));
    const F z=1.f-absF(x)-absF(y),fold=hi(0.f,-z);
    const V along(x+sel(x<0.f,fold,-fold),y+sel(y<0.f,fold,-fold),z);
    const V side=sel(framed,cross(up,along),cross(up,cross(Sky::axes().pole,up)));
    const V north=side*(1.f/sqrtF(hi(1.e-14f,dot(side,side)))),east=cross(north,up);
    const F sunUp=hi(dot(sun,up),0.f);
    // Signed atan2 in eighths of a turn, using the same reduced interval as stand().
    const auto angle=[](F y,F x){
        const F ax=absF(x),ay=absF(y),t=lo(ax,ay)/hi(hi(ax,ay),1.e-14f),q=t*t;
        F a=t*(1.2732106f+q*(-.4235090f+q*(.2464272f+q*(-.1482469f+q*(.0670403f-q*.0149239f)))));
        a=sel(ay>ax,2.f-a,a);a=sel(x<0.f,4.f-a,a);return sel(y<0.f,0.f-a,a);
    };
    const F e=angle(sunUp,sqrtF(hi(0.f,1.f-sunUp*sunUp)))*45.f;
    const F local=mask(.5f*toF(turn),~framed);
    const F a=angle(dot(sun,north),dot(sun,east))-local+16.f,base=floorF(a),f=a-base;
    const I i=band(toI(base),ivec(7)),j=band(addi(i,ivec(1)),ivec(7));
    const F blend=sat(sel(e>50.f,(90.f-e)*(1/40.f),sel(e>22.f,(50.f-e)*(1/28.f),(22.f-e)*(1/16.f))));
    const I inner=_mm512_mask_mov_epi32(ivec(9),e>22.f,ivec(1));
    const I outer=_mm512_mask_mov_epi32(addi(inner,ivec(8)),e>50.f,ivec(1));
    return {sunUp,e,{i,j},{_mm512_maskz_mov_epi32(~(e>50.f),muli(addi(inner,i),3)),
                        _mm512_maskz_mov_epi32(~(e>50.f),muli(addi(inner,j),3)),
                        muli(addi(outer,i),3),muli(addi(outer,j),3)},
            {(1.f-blend)*(1.f-f),(1.f-blend)*f,blend*(1.f-f),blend*f}};
}
template<bool beam=false,bool wideRay=false>
static inline Glow glow(const Sky& s,V pos,V sun,I kind,I turn,F x,F y,F z,Mask m,F size=0,F upRay=0,F aperture=0){
    const auto rays=sunDirections(pos,sun,turn);
    const auto& offsets=rays.offsets;const auto& weights=rays.weights;const F sunUp=rays.up;
    auto sample=[&](const uint8_t* data,I start,I N,F scale,Mask active,bool area){
        const I M=area?pick(s.columns_.layers,kind):pick(s.M,kind),wrap=addi(N,ivec(-1));const F X=x*scale-.5f,Y=y*scale-.5f,Z=lo(hi(z*(area?(1.f/Projection::depth):.25f)-.5f,0.f),toF(M)-1.001f),fx=floorF(X),fy=floorF(Y),fz=floorF(Z),u=X-fx,v=Y-fy,w=Z-fz;
        const I first=_mm512_mullo_epi32(_mm512_mullo_epi32(toI(fz),N),N),plane=_mm512_mullo_epi32(N,N),x0=band(toI(fx),wrap),x1=band(toI(fx+1.f),wrap),y0=_mm512_mullo_epi32(band(toI(fy),wrap),N),y1=_mm512_mullo_epi32(band(toI(fy+1.f),wrap),N);
        F mass=0,o[4]={F(0),F(0),F(0),F(0)};
        for(int k=0;k<8;k++){
            const I cell=addi(addi(first,k&4?plane:ivec(0)),addi(k&2?y1:y0,k&1?x1:x0));
            const I at=addi(start,muli(cell,area?Sunlight::stride:77));
            F g=(k&1?u:1.f-u)*(k&2?v:1.f-v)*(k&4?w:1.f-w);
            I extra;
            if(area){
                // Sky, ambient and the two opacity bytes are contiguous.
                extra=_mm512_mask_i32gather_epi32(ivec(0),active,at,data+75,1);
                const F alpha=toF(_mm512_srli_epi32(extra,16));
                g=g*alpha;mass=mass+g;
            }
            for(int l=0;l<4;l++){
                const I q=_mm512_mask_i32gather_epi32(ivec(0),active,addi(at,offsets[l]),data,1);
                const F part=g*weights[l];o[0]=o[0]+part*byte(q,0);
                if constexpr(!beam){o[1]=o[1]+part*byte(q,8);o[2]=o[2]+part*byte(q,16);}
            }
            if constexpr(!beam){
                if(!area)extra=_mm512_srli_epi32(_mm512_mask_i32gather_epi32(ivec(0),active,at,data+73,1),16);
                o[2]=o[2]+g*byte(extra,8)*.1f*sunUp;o[3]=o[3]+g*byte(extra,0);
            }
        }
        if(area){
            const F inv=1.f/hi(mass,F(1.e-6f));
            for(auto& value:o)value=value*inv;
        }
        // The native light samples are at the centres of four-voxel
        // blocks. Complete their last half-block in the same eighth-root
        // transmission space. Reduced samples already include that edge.
        const F direct=o[0]*(1/255.f);
        const F clear=area?F(0):mask(sat(1.f+.5f*(z-4.f*toF(M))),active);
        return Glow{mix(direct,F(1),clear),o[1]*.01f,o[2]*.01f,o[3]*.01f};
    };
    auto native=[&](Mask live){return sample(s.data,pick(s.light,kind),pick(s.N,kind),F(.25f),live,false);};
    if constexpr(beam)return native(m);
    // Native 4-cell illumination and every larger integrated footprint
    // are parameterized by the same world-space cone as extinction.
    const F fit=projectedSize(size,upRay,pick(s.wide,kind),pick(s.step,kind),m);
    if(!(m&(fit>4.f)))return native(m);
    const F amt=mask(sat(footprint::phase<4,Projection::width>(sq(fit))),_mm512_cmpneq_epi32_mask(pick(s.columns_.enabled,kind),ivec(0)));
    const Mask raw=m&(amt<1.f),wide=m&(amt>0.f);
    if(!wide)return native(m);
    const F ratio=hi(1.f,fit*(1.f/Projection::width));
    const auto& light=s.sunlight_;
    const I top=pick(light.last,kind),level=_mm512_min_epi32(toI(F(_mm512_getexp_ps(ratio.v))),top);
    auto filtered=[&](I l,Mask active){
        const I offset=same(light.start,addi(_mm512_slli_epi32(kind,3),l),active);
        const I n=_mm512_srlv_epi32(pick(s.n,kind),addi(l,ivec(Projection::logWidth)));
        const F less=F(_mm512_castsi512_ps(_mm512_slli_epi32(_mm512_sub_epi32(ivec(127-Projection::logWidth),l),23)));
        return sample(light.bytes.data(),offset,n,less,active,true);
    };
    auto mergeGlow=[](Glow a,Glow b,F t){
        return Glow{mix(a.straight,b.straight,t),mix(a.young,b.young,t),mix(a.old,b.old,t),mix(a.sky,b.sky,t)};
    };
    Glow response=filtered(level,wide);
    const F part=footprint::phase(sq(F(_mm512_getmant_ps(ratio.v,_MM_MANT_NORM_1_2,_MM_MANT_SIGN_zero))));
    const Mask more=wide&_mm512_cmplt_epi32_mask(level,top)&(part>0.f);
    if(more)response=mergeGlow(response,filtered(_mm512_min_epi32(addi(level,ivec(1)),top),more),mask(part,more));
    if(raw)response=mergeGlow(native(raw),response,amt);
    return response;
}
// Each occupied endpoint has one incident-light query. Gather them in
// small continuous stretches of the current ray packet and evaluate
// dense packets of light independently of empty-space traversal. Keep
// transport order, extinction and all observable prefix knots intact.
template<bool wideRay>
struct ScatterPool {
    static constexpr int limit=8,capacity=12,count=16*capacity;
    struct Event {
        F cosine,white,dim,weight;
        Mask high,some;
        int begin,end;
    } events[limit];
    // Multiple daylight queries can belong to one transport event.
    // The sample counter bounds storage independently of ray activity.
    struct Request {F extra,weight;Mask active;} requests[capacity];
    int pending=0;
    static constexpr int stopLimit=16;
    struct Stop { I where; F part; Mask active; int event; bool joining; } stops[stopLimit];
    int level=0,used=0,markers=0;
    void stop(I where,F part,Mask active,bool current){
        stops[markers++]={where,part,active,level-1,current};
    }
    alignas(64) float px[count],py[count],pz[count],sx[count],sy[count],sz[count];
    alignas(64) float x[count],y[count],z[count],rad[count],vertical[count],cone[count];
    alignas(64) int kind[count],turn[count];
    inline void add(Mask ask,const Here& h,V pos,V sun,F size,F up,F lit,const Blend& b){
        auto& a=events[level++];
        a.some=ask;a.high=h.high;a.weight=lit;a.begin=pending;
        a.cosine=hi(dot(pos,sun)*.1f,0.f);a.white=h.white;a.dim=h.dim;
        auto put=[&](Mask live,F px_,F py_,F pz_,I type,I phase,F extra,F weight){
            requests[pending++]={extra,weight,live};
            auto out=[&](float* dest,F in){_mm512_mask_compressstoreu_ps(dest+used,live,in.v);};
            out(px,pos.x);out(py,pos.y);out(pz,pos.z);out(sx,sun.x);out(sy,sun.y);out(sz,sun.z);
            out(x,px_);out(y,py_);out(z,pz_);
            out(rad,size);out(vertical,up);
            _mm512_mask_compressstoreu_epi32(kind+used,live,type);
            _mm512_mask_compressstoreu_epi32(turn+used,live,phase);
            used+=__builtin_popcount(live);
        };
        if(const Mask plain=ask&~b.use)put(plain,h.x,h.y,h.z,h.kind,h.turn,h.extra,F(1));
        if(ask&b.use)for(int j=0;j<b.count;j++){
            const auto& t=b.sources[j];
            const Mask same=t.deck?b.upper:Mask(~b.upper);
            const Mask live=ask&b.use&t.active&same;
            if(live)put(live,t.x,t.y,t.z,t.kind,t.turn,t.extra,t.mass*b.scale);
        }
        a.end=pending;
    }
    __attribute__((noinline)) void apply(const Sky& s,F* sum,F* prior,Glow& light,bool current,F* rows){
        alignas(64) float straight[count],young[count],old[count],sky[count];
        for(int i=0;i<used;i+=16){
            const Mask active=(1u<<std::min(16,used-i))-1;
            auto read=[&](const float* p){return F(_mm512_maskz_load_ps(active,p+i));};
            const V pos(read(px),read(py),read(pz)),sun(read(sx),read(sy),read(sz));
            const I k=_mm512_maskz_load_epi32(active,kind+i),a=_mm512_maskz_load_epi32(active,turn+i);
            const Glow g=glow<false,wideRay>(s,pos,sun,k,a,read(x),read(y),read(z),active,
                              read(rad),read(vertical));
            _mm512_store_ps(straight+i,g.straight.v);_mm512_store_ps(young+i,g.young.v);
            _mm512_store_ps(old+i,g.old.v);_mm512_store_ps(sky+i,g.sky.v);
        }
        int j=0,marker=0;
        for(int i=0;i<level;i++){
            const Event& q=events[i];Glow now{F(0),F(0),F(0),F(0)};
            for(int t=q.begin;t<q.end;t++){
                const auto& c=requests[t];const Mask ask=c.active;
                auto expand=[&](const float* p){return F(_mm512_maskz_expandloadu_ps(ask,p+j));};
                const Glow g{expand(straight),expand(young),expand(old),expand(sky)};
                j+=__builtin_popcount(ask);
                F direct=sq(sq(sq(lo(1.f,g.straight*1.02f))));
                if(ask&(absF(c.extra)>0.f)){
                    const F pass=daylight::transmission(absF(c.extra));
                    direct=lo(F(1),direct*sel(c.extra>0.f,pass,2.f-pass));
                }
                const F lit=g.old+mask(q.cosine*2.f*q.white*mix(F(1),lo(1.7f,hi(.3f,g.young*3.f)),F(.4f)),q.high);
                const F dim=sel(q.high,1.f,q.dim),most=dim*dim*dim;
                // Unpack the eighth-root direct-light samples and apply
                // the local solar correction *before* weighting radiance.
                const F w=mask(c.weight,ask);
                now.straight=now.straight+w*(direct*most);
                now.young=now.young+w*(g.young*most);
                now.old=now.old+w*(lit*dim);
                now.sky=now.sky+w*(g.sky*dim);
            }
            F before[4];for(int a=0;a<4;a++)before[a]=sum[a];
            if(current&&i+1==level)for(int a=0;a<4;a++)prior[a]=sum[a];
            if(q.some){
                const F lit=q.weight;
                sum[0]=sum[0]+lit*now.straight;
                sum[1]=sum[1]+lit*now.young;
                sum[2]=sum[2]+lit*now.old;
                sum[3]=sum[3]+lit*now.sky;
            }
            while(marker<markers&&stops[marker].event==i){
                const auto& stop=stops[marker++];
                for(int k=0;k<4;k++){
                    const F answer=stop.joining?mix(before[k],sum[k],stop.part):sum[k];
                    _mm512_mask_i32scatter_ps(rows,stop.active,addi(stop.where,ivec(16*k)),answer.v,4);
                }
            }
            light=now;
        }
        level=used=markers=pending=0;
    }
};
// Every angular child starts from the same unrounded chord. Compute
// the change in the squared half chord from the change in the pivot,
// before adding it to a radius of several thousand kilometres.
struct Chord {
    F pivot,crown,ground;
    Chord(V eye,float height,V axis,float top):pivot(-dot(eye,axis)){
        const pelagic::Radial shell(10.f,height,pivot);
        const V foot=eye+axis*pivot;
        const F impact=dot(foot,foot);
        auto squared=[&](float level){
            const F sphere=sq(F(10.f+level))-impact;
            if(!(shell.weight>0.f))return sphere;
            const F local=pelagic::Radial::add(pivot,pivot,shell.difference(level));
            return shell.weight>=1.f?local:mix(sphere,local,shell.weight);
        };
        crown=squared(top);ground=squared(sea);
    }
};
template<bool wideRay,bool fluxOnly=false>
static void walk(V eye,F eyeHeight,V way,V sun,F width,double time,const F* at,F* rows,int to,F aperture,Mask lanes,F begin,
                 const Chord& axis,V angular){
    const Sky& s=sky();Round round(s,time);constexpr float R=10.f;
    const float top=sea+s.roof;
    const F shift=-dot(eye,angular);
    const F change=shift*(2.f*axis.pivot+shift);
    const pelagic::Radial shell(R,_mm512_cvtss_f32(eyeHeight.v),axis.pivot+shift);
    const F crown=sqrtF(hi(0.f,axis.crown+change)),ground=sqrtF(hi(0.f,axis.ground+change));
    F t=hi(F(0),shell.enter(top,crown));
    const F end=lo(shell.exit(top,crown),sel((ground>0.f)&(shell.pivot>0.f),shell.enter(sea,ground),F(1.e3f)));
    const V centre=way;
    way=way+angular;
    const V low=angular-(way-centre);
    F sum[fields]={F(0),F(0),F(0),F(0),F(1),F(0)};const I lane=_mm512_setr_epi32(0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15);I next=ivec(0);F nextAt=at[0];
    F wasAt=t;Glow light{F(0),F(0),F(0),F(0)};Mask live=lanes&(t<end)&(t<at[to])&(crown>0.f);
    Mask ice=0;F veil=0;
    ScatterPool<wideRay> pool;
    const F start=t;
    // At a grazing shell, subtracting two radii near ten megametres
    // discards almost a metre. Measure depth from the nearer crossing
    // of the top of the atmosphere. If the chord half-length is c
    // and distance from that crossing is x, r² = rTop² + x(x−2c).
    const F enter=shell.enter(top,crown),leave=shell.exit(top,crown);
    const float topRadius=R+top;
    auto radial=[&](F distance){
        const F d=lo(distance-enter,leave-distance);
        const F a=d*(d-2.f*crown);
        return top+a/(topRadius+sqrtF(hi(F(0),F(topRadius*topRadius)+a)));
    };
    // In a nearby shell, extending a ray out of clear air as far as
    // the eye avoids moving every integration point by the motion of
    // the shell entry. Farther away only the material gets sampled.
    const F offset=t*(1.f-smooth(.03f,.12f,t));
    const F origin=t-offset;
    // Anchor every integration interval to the shell geometry.
    // Zoom changes the covered area at a knot, never which segment of
    // the same column it integrates. In particular a grazing ray can
    // cross hundreds of kilometres of air without accumulating a shift
    // in the integration phase as its footprint narrows.
    const F far=smooth(0.f,Projection::layerTop,origin);
    const F cadence=1.f+11.f*(1.f-far);
    const F spacing=100e-6f*cadence;
    const F support=Projection::end*far;
    // A distant interval traverses the actual fine cells along its
    // length. Broaden the spacing of the outer integration knots while
    // preserving the near cadence and the bottom-layer refinement.
    const F stretch=1.f+far;
    const F horizontal=Projection::end*1.6f*stretch+(Projection::end-support);
    const F vertical=(130e-6f+lo(F(425e-6f),support*.90f))/(crown*(1.f/ball)+.012f);
    const F maximum=cadence*lo(horizontal,vertical);
    const F pitch=lo(maximum,stretch*(spacing+.00175f*origin));
    const F rate=F(.00175f*.32f);
    // x(i) = i*p/(1-r*i), x'(i) = (p+r*x)^2/p. The tangent at
    // x' = maximum has a closed-form inverse for sparse traversal.
    const F turnDistance=hi(F(0),sqrtF(pitch*maximum)-pitch)/rate;
    const F turnIndex=turnDistance/(pitch+rate*turnDistance);
    const F footprint=smooth(0.f,Projection::layerTop,start);
    F tie=0,bend=0;
    if constexpr(wideRay){
        // Resolve the low, thin layers even when a detector covers
        // their entire vertical profile. Bend only the terminal part
        // of a descending orbit path, continuously and invertibly.
        const F descent=hi(0.f,(shell.pivot-end)*(1.f/ball));
        const F local=lo(maximum,F(85e-6f)/(descent+.012f));
        const F extent=hi(1.e-6f,lo(end-start,F(3000e-6f)/(descent+.012f)));
        tie=end-origin-extent;
        bend=footprint*(1.f-sqrtF(local/maximum))/extent;
    }
    // A ray starting inside a cloud can traverse most of its
    // optical depth before the first ordinary knot. Subdivide the
    // initial span quadratically. The derivative reaches one exactly
    // at the join and the remaining nodes are unchanged, including
    // the ones reached by skipping dry bricks. In old knot units,
    //     j(i) = i - extra * (1 - max(0, 1 - i/window)^2).
    // Only the part next to the eye needs this refinement. The last
    // adjusted node lies before 3 km (pitch 100 m, rate <= .00056).
    // Vary the near-eye refinement continuously as the observer
    // crosses into or out of the atmosphere. The first-derivative
    // change vanishes at the end of the ramp, preserving its inverse.
    const F window=F(48.f);
    F slope=mix((1.f/12.f)/cadence,F(1.f),smooth(.0005f,.008f,start));
    if constexpr(fluxOnly){
        // A finite footprint is an initial transverse diameter, even at
        // a receiver where angular spread alone vanishes. Use the same
        // axial filtering as for a remote detector with that diameter.
        slope=hi(slope,sat(aperture/hi(pitch,F(1.e-7f))));
    }
    const F extra=.5f*window*(1.f-slope),curve=extra/(window*window);
    const Mask close=slope<1.f;
    auto inverse=[&](F d){
        F i=sel(d<turnDistance,d/(pitch+rate*d),turnIndex+(d-turnDistance)/maximum);
        if(close){
            const F focus=2.f*i/(slope+sqrtF(slope*slope+4.f*curve*i));
            i=sel(close,sel(i<window-extra,focus,i+extra),i);
        }
        return floorF(i);
    };
    F index=0;
    if(any(offset>0.f))index=inverse(offset);
    auto knot=[&](F i){
        if(close){
            const F u=hi(0.f,1.f-i*(1.f/window));
            i=i-mask(extra*(1.f-u*u),close);
        }
        F x=sel(i<turnIndex,(i*pitch)/hi(1.e-6f,1.f-i*rate),
                     turnDistance+(i-turnIndex)*maximum);
        if constexpr(wideRay){
            const F u=hi(x-tie,0.f);
            x=sel((bend>0.f)&(x>tie),tie+u/(1.f+bend*u),x);
        }
        return lo(end,hi(start,origin+x));
    };
    auto indexAt=[&](F distance){
        F d=distance-origin;
        if constexpr(wideRay){
            const F u=hi(d-tie,0.f);
            d=sel((bend>0.f)&(d>tie),tie+u/hi(1.e-6f,1.f-bend*u),d);
        }
        return inverse(d);
    };
    // A solid enclosure displaces the medium. Begin with a fresh
    // optical path at the exit, even if the displaced cloud would have
    // been completely opaque. Keep every subsequent node on the same
    // eye-anchored grid as the unobstructed ray.
    const Mask clipped=live&(begin>t);
    if(clipped){
        t=sel(clipped,lo(begin,end),t);wasAt=t;
        live&=(t<end)&(t<at[to]);
        const F i=indexAt(t);
        index=sel(clipped,sel(knot(i)>t,hi(0.f,i-1.f),i),index);
    }
    // Every active lane advances its index, even beside much longer
    // rays. No fixed step budget can truncate a traversed layer.
    while(live){
        const V pos=eye+way*t;const F height=radial(t),up=(t-shell.pivot)/(R+height),size=fluxOnly?sqrtF(sq(width*t)+sq(aperture)):width*t;
        F following=knot(index+1.f);
        // The large world coordinates round a near displacement by up
        // to a metre. Recover the low part of eye + way * t, then add
        // it in tile coordinates where the fine detail is representable.
        auto tail=[&](F p,F e,F d){
            const F recovered=p-e;
            return (e-(p-recovered))+F(_mm512_fmsub_ps(d.v,t.v,recovered.v));
        };
        const V residual=low*t+V(tail(pos.x,eye.x,way.x),tail(pos.y,eye.y,way.y),tail(pos.z,eye.z,way.z));
        Here h;Blend mixLight;
        find<wideRay,fluxOnly>(s,round,pos,height,up,way,size,live,h,fluxOnly?F(0):aperture,t-wasAt,following-t,residual,nextAt-t,fluxOnly?nullptr:&mixLight);
        Mask cloud=h.found&((h.thick>0.f)|(h.rain>0.f));
        ice=(cloud&h.high)|(~cloud&ice);
        // A sample represents its two adjacent half intervals.
        // Consume its optical depth once, over exactly that support.
        const F startStep=.5f*(wasAt+t),endStep=.5f*(t+following);
        const F ds=hi(F(0),endStep-startStep);
        const F loss=mask((sq(hi(h.thick,F(0)))+sq(h.rain))*ds,cloud);
        const Mask some=live&(loss>1.e-7f);
        F old[fields];old[4]=sum[4];old[5]=sum[5];
        F lit(0),portion=0.f;
        const F centre=lo(endStep,hi(startStep,.5f*(startStep+endStep)+h.shift));
        if(some){
            portion=mask(1.f-daylight::transmission(loss),some);
            const F took=sum[4]*portion;
            lit=took*(1.f+mask(veil*.8f/hi(.02f,1.f-veil)*sat((1.f-veil)*12.f-.1f),~ice));veil=veil+mask(took,ice);
            sum[4]=sum[4]-took;sum[5]=sum[5]+took*centre;
        }
        if constexpr(!fluxOnly){
        const bool current=some!=0;
        if(current){
            const int needed=1+((mixLight.use&some)?mixLight.count:0);
            if(pool.pending+needed>pool.capacity)pool.apply(s,sum,nullptr,light,false,rows);
            pool.add(some,h,pos,sun,size,up,lit,mixLight);
        }
        if(pool.level==pool.limit)pool.apply(s,sum,old,light,current,rows);
        Mask queried=0;
        for(Mask due;(due=live&~(nextAt>endStep)&_mm512_cmple_epi32_mask(next,ivec(to)));){
            if(pool.markers==pool.stopLimit)pool.apply(s,sum,old,light,current,rows);
            F x=sat((nextAt-startStep)/hi(ds,1.e-9f));
            const Mask inside=due&some&h.sampled&(nextAt>startStep)&(nextAt<endStep);
            if(inside){
                F delta=h.correction;
                if(const Mask further=inside&queried){
                    // Closely spaced rows may share a knot. They must get
                    // the same prefix whether requested alone or together.
                    Here extra;
                    find<wideRay>(s,round,pos,height,up,way,size,further,extra,aperture,t-wasAt,following-t,residual,nextAt-t);
                    delta=sel(further,extra.correction,delta);
                }
                x=sel(inside,sat(x+delta*ds/hi(loss,1.e-10f)),x);
            }
            queried|=due;
            const Mask partial=due&some&(x>0.f)&(x<1.f);
            if(partial){
                // First two terms of (1-exp(-x*t))/(1-exp(-t)).
                // Avoid cancellation as t tends to zero.
                const F thin=x+.5f*loss*x*(1.f-x);
                const F direct=(1.f-daylight::transmission(x*loss))/hi(portion,F(1.e-8f));
                x=sel(partial,sat(mix(thin,direct,smooth(.006f,.012f,loss))),x);
            }
            const I base=addi(muli(next,16*fields),lane);
            if(pool.level)pool.stop(base,x,due,current);
            else for(int k=0;k<4;k++){
                const F answer=current?mix(old[k],sum[k],x):sum[k];
                _mm512_mask_i32scatter_ps(rows,due,addi(base,ivec(16*k)),answer.v,4);
            }
            const F seen=mix(old[4],sum[4],x);
            const F apparent=lo(centre,nextAt);
            const F depth=sel(due&some&(nextAt<centre),old[5]+(old[4]-seen)*apparent,mix(old[5],sum[5],x));
            _mm512_mask_i32scatter_ps(rows,due,addi(base,ivec(16*4)),seen.v,4);
            _mm512_mask_i32scatter_ps(rows,due,addi(base,ivec(16*5)),depth.v,4);
            next=_mm512_mask_add_epi32(next,due,next,ivec(1));
            nextAt=sel(due,F(_mm512_i32gather_ps(addi(_mm512_slli_epi32(_mm512_min_epi32(next,ivec(to)),4),lane),reinterpret_cast<const float*>(at),4)),nextAt);
        }
        }
        wasAt=sel(live,t,wasAt);
        // Interpolate the last stop on the same step as any earlier stop. Clamping
        // the step to the last requested row made a shared ray depend on request order.
        // At one half of a code step in the integrated optical
        // coefficients, even a fully opaque continuation changes T
        // by less than the uncertainty in a single packed interval.
        constexpr float least=float(.5/Projection::scale);
        const Mask on=live&(t<end)&(sum[4]>least)&_mm512_cmple_epi32_mask(next,ivec(to));
        F cursor=index;
        const Mask vacant=on&~h.found&(h.free>(fluxOnly?following-t:pitch));
        if(vacant){
            const F limit=lo(end,t+h.free);
            // A covered interval can straddle the first occupied
            // face. Always evaluate the centre on the near side.
            const F last=hi(index,indexAt(limit)-1.f);
            // Roundoff in the inverse may overstate the safe index by
            // one. Test the forward function before accepting the jump.
            const F step=knot(last);
            const Mask safe=vacant&~(step>limit);
            wasAt=sel(safe,step,wasAt);
            cursor=sel(safe,last,cursor);
            following=sel(safe,knot(last+1.f),following);
        }
        index=sel(on,cursor+1.f,index);
        t=sel(on,following,t);live=on;
    }
    if constexpr(fluxOnly){
        rows[4]=sum[4];return;
    }
    if(pool.level)pool.apply(s,sum,nullptr,light,false,rows);
    const int first=_mm512_reduce_min_epi32(next),last=_mm512_reduce_max_epi32(next);
    for(int i=first;i<last;i++){
        const Mask due=_mm512_cmple_epi32_mask(next,ivec(i));
        for(int k=0;k<fields;k++)_mm512_mask_store_ps(rows+i*fields+k,due,sum[k].v);
    }
    for(int i=last;i<=to;i++)for(int k=0;k<fields;k++)rows[i*fields+k]=sum[k];
}
static void bundle(V eye,F eyeHeight,V way,V sun,F width,double time,const F* at,F* rows,int to,Mask live,F begin,
                   const Chord& axis,V angular){
    walk<true>(eye,eyeHeight,way,sun,width,time,at,rows,to,F(0),live,begin,axis,angular);
}
// Unit square after orienting the two camera differentials along
// increasing altitude. Its projection onto the radius has the law of
// u + slope*v, u and v independent on [-1/2,1/2]. The density is a
// trapezoid, including a uniform interval and a triangle as limits.
struct AngularPoint {
    F x,y;
    AngularPoint operator+(AngularPoint b)const{return {x+b.x,y+b.y};}
    AngularPoint operator-(AngularPoint b)const{return {x-b.x,y-b.y};}
    AngularPoint operator*(F f)const{return {x*f,y*f};}
};
struct AngularMoment {
    F xx,xy,yy;
    AngularMoment operator-(AngularMoment b)const{return {xx-b.xx,xy-b.xy,yy-b.yy};}
    AngularMoment operator+(AngularMoment b)const{return {xx+b.xx,xy+b.xy,yy+b.yy};}
    AngularMoment operator*(F f)const{return {xx*f,xy*f,yy*f};}
    static AngularMoment square(AngularPoint b){return {sq(b.x),b.x*b.y,sq(b.y)};}
    F along(F a,F b)const{return hi(0.f,sq(a)*xx+2.f*a*b*xy+sq(b)*yy);}
};
struct AngularLaw {
    F slope;
    F fraction(F radial)const{
        const F d=absF(radial);
        const F shoulder=hi(0.f,.5f*(1.f+slope)-d);
        const F q=sel(shoulder<slope,.5f*sq(shoulder)/hi(slope,1.e-20f),hi(0.f,.5f-d));
        return sel(radial>0.f,1.f-q,q);
    }
    // Integrals over the fraction q below the dividing line. In a
    // shoulder the region is a right triangle. Otherwise its two
    // parallel edges bound a trapezoid. Complement by central symmetry.
    AngularPoint first(F q)const{
        const F t=lo(q,1.f-q),u=sqrtF(2.f*slope*t);
        const Mask end=2.f*t<slope;
        return {sel(end,t*(u*(1.f/3.f)-.5f),
                     sq(slope)*(1.f/24.f)-.5f*t*(1.f-t)),
                sel(end,t*(u*(1.f/3.f)/hi(slope,1.e-20f)-.5f),
                     slope*(-1.f/12.f))};
    }
    AngularMoment second(F q)const{
        const F t=lo(q,1.f-q),u=sqrtF(2.f*slope*t),v=u/hi(slope,1.e-20f);
        const Mask end=2.f*t<slope;
        const F b=t-.5f;
        auto unit=[&](F a){return t*(.25f+(a-2.f)*a*(1.f/6.f));};
        const F xx=sel(end,unit(u),(.125f+b*b*b)*(1.f/3.f)+b*sq(slope)*(1.f/12.f));
        const F yy=sel(end,unit(v),t*(1.f/12.f));
        const F xy=sel(end,t*(.25f-(u+v)*(1.f/6.f)+u*v*(1.f/12.f)),b*slope*(-1.f/12.f));
        return {sel(q>.5f,1.f/12.f-xx,xx),sel(q>.5f,0.f-xy,xy),sel(q>.5f,1.f/12.f-yy,yy)};
    }
};
struct Detector {
    V a,b;
    F major,minor,sideA,sideB;
    AngularLaw law;
    Detector(V way,V normal,V right,V up){
        const F x=dot(normal,right),y=dot(normal,up);
        const V p=sel(x<0.f,-right,right),q=sel(y<0.f,-up,up);
        const Mask first=~(absF(x)<absF(y));
        a=sel(first,p,q);b=sel(first,q,p);
        major=hi(absF(x),absF(y));minor=lo(absF(x),absF(y));
        law.slope=minor/hi(1.e-20f,major);
        const V side=cross(normal,way);
        sideA=dot(side,a);sideB=dot(side,b);
    }
    // tan of the angular distance to the tangent of a spherical shell.
    // Factor the numerator so that subtracting two long distances
    // happens only once, before multiplication by the radius.
    F below(F eye,float radius,F pivot,F tangent)const{
        const F r=F(radius);
        const F p=lo(eye,hi(F(0),pivot));
        const F foot=sqrtF(hi(0.f,(eye-p)*(eye+p)));
        const F a=hi(1.e-20f,p*r+tangent*foot);
        const F b=hi(1.e-20f,p*tangent+r*foot);
        const F scale=sel(a>1.e-15f,(p+tangent)*sq(eye)/(a*b),1.f/r);
        return law.fraction((pivot-tangent)*scale/hi(1.e-20f,major));
    }
    V change(V way,AngularPoint p)const{
        const V delta=a*p.x+b*p.y;
        const F area=dot(delta,delta),scale=sqrtF(1.f+area);
        // Keep the low part of 1−1/sqrt(1+area), even at high zoom.
        return delta-(way+delta)*(area/(scale*(1.f+scale)));
    }
};

static void sensor(V eye,F eyeHeight,V way,V sun,F width,double time,const F* at,F* rows,
                   int to,F begin,const V* right,const V* upper){
    const Sky& s=sky();
    const float h=_mm512_cvtss_f32(eyeHeight.v);
    const Chord axis(eye,h,way,sea+s.roof);
    const F pivot=axis.pivot;
    const F foot=eyeHeight+10.f;
    const F near=sqrtF(F(std::max(0.f,(h-sea)*(20.f+h+sea))));
    const float top=sea+s.envelope;
    const F far=sqrtF(F(std::max(0.f,(h-top)*(20.f+h+top))));
    const V tangent=cross(way,cross(eye,way));
    const V orthogonal=sel(absF(way.x)<.75f,V(1.f,0.f,0.f),V(0.f,1.f,0.f));
    const V normal=norm(sel(dot(tangent,tangent)>1.e-14f,tangent,cross(orthogonal,way)));
    const Detector film(way,normal,right?*right:normal*width,
                        upper?*upper:cross(normal,way)*width);
    const F below=h>=sea?film.below(foot,ball,pivot,near):F(0);
    const F upperCut=h>top?hi(below,film.below(foot,10.f+top,pivot,far)):F(1);
    const F open=1.f-below,span=upperCut-below;
    const Mask across=(below>0.f)&(below<1.f);
    const Mask above=(upperCut<1.f)&(span>0.f);
    const F side=sq(film.sideA)+sq(film.sideB),radial=sq(film.major)+sq(film.minor);
    const F baseWidth=sqrtF(hi(1.e-28f,.5f*(side+radial)));
    const F aperture=sqrtF(radial);
    // A downward footprint translates across each projected layer.
    // Its area integral already covers that translation. Bound the
    // residual shear by the chord through the active shell and the
    // distance to water. The nearer and farther halves overlap when the path
    // only enters the shell once. A sky tangent, by contrast, can
    // intersect each vertical layer twice before reentering space.
    const F root=sqrtF(hi(F(0),(pivot-near)*(pivot+near)));
    const F distance=hi(F(0),pivot-root);
    const F cosine=lo(F(1),root*(1.f/ball));
    const F sine=sqrtF(hi(F(0),1.f-sq(cosine)));
    const F height=s.envelope*(2.f*ball+s.envelope);
    const F chord=height/hi(1.e-12f,sqrtF(sq(root)+height)+root);
    const F limit=sine*aperture/hi(F(1.e-20f),cosine*sqrtF(side));
    const F overlap=lo(limit,below*aperture*distance*sine*s.radialFrequency);
    const F shear=below*aperture*lo(distance,chord)*sine;
    const F seaRate=lo(overlap,lo(shear*std::sqrt(2.f*s.edgeFrequency*s.radialFrequency),
                       hi(2.f,shear*std::sqrt(s.edgeFrequency*s.radialFrequency))));
    // The first split resolves a grazing edge. Only subdivide
    // further where a pixel also spans more than two changes of the
    // bulk transmission in the unprojected direction.
    const F distanceOnSky=h>=sea?span*aperture*hi(0.f,pivot):F(0);
    const F skyRate=lo(distanceOnSky*(2.f*s.edgeFrequency),
                       hi(2.f,distanceOnSky*s.radialFrequency));
    const Mask ocean=~(below<1.f);
    const F rate=sel(ocean,seaRate,skyRate);
    const Mask first=rate>1.f,cut=across|above;
    if(!(first|cut)){
        bundle(eye,eyeHeight,way,sun,baseWidth,time,at,rows,to,0xffff,begin,axis,V(0));
        return;
    }
    const AngularLaw& law=film.law;
    constexpr int reserve=airbank::cloudRows+1;
    alignas(64) F storage[reserve*fields];
    std::vector<F> extended;
    if(to>=reserve)extended.resize(size_t(to+1)*fields);
    F* child=to<reserve?storage:extended.data();
    auto sector=[&](F beginArea,F endArea,F rate,Mask active,Mask clipped,F* dest){
        const F first=smooth(1.f,2.f,rate),second=smooth(2.f,4.f,rate);
        const Mask split=active&(first>0.f),broad=active&(second>0.f);
        const Mask partial=split|clipped;
        const F inverse=1.f/hi(endArea-beginArea,1.e-12f),mid=.5f*(beginArea+endArea);
        const AngularPoint l=law.first(beginArea),r=law.first(endArea),m=law.first(mid);
        // Equal-area child centroids preserve the first moment.
        // Changes to the covariance are charged against the aperture.
        const AngularPoint mean=(r-l)*inverse;
        const AngularPoint d=(r-m-(m-l))*(inverse*first);
        const AngularPoint low=(m+l-law.first(.5f*(beginArea+mid))*2.f)*(2.f*inverse*first*second);
        const AngularPoint high=(r+m-law.first(.5f*(endArea+mid))*2.f)*(2.f*inverse*first*second);
        using Q=AngularMoment;
        const Q area=(law.second(endArea)-law.second(beginArea))*inverse;
        const Q within=area-Q::square(mean)-Q::square(d)-(Q::square(low)+Q::square(high))*.5f;
        const F horizontal=12.f*within.along(film.sideA,film.sideB);
        const F vertical=12.f*within.along(film.major,film.minor);
        const F extent=sel(partial,sqrtF(hi(1.e-28f,.5f*(horizontal+vertical))),baseWidth);
        const V outer=mask(film.change(way,mean+d+high),partial);
        bundle(eye,eyeHeight,way,sun,extent,time,at,dest,to,active,begin,axis,outer);
        auto add=[&](AngularPoint p,Mask live,float previous,float weight){
            const V subray=mask(film.change(way,p),live);
            bundle(eye,eyeHeight,way,sun,extent,time,at,child,to,live,begin,axis,subray);
            for(int j=0;j<(to+1)*fields;j++)dest[j]=sel(live,previous*dest[j]+weight*child[j],dest[j]);
        };
        if(split)add(mean-d-low,split,.5f,.5f);
        if(broad){
            add(mean-d+low,broad,.5f,.25f);
            add(mean+d-high,broad,1.f,.25f);
        }
    };
    sector(sel(ocean,F(0),below),upperCut,rate,0xffff,cut,rows);
    if(above){
        const F share=(1.f-upperCut)/hi(open,1.e-12f);
        for(int j=0;j<(to+1)*fields;j++)
            rows[j]=sel(above,mix(rows[j],F(j%fields==4?1.f:0.f),share),rows[j]);
    }
    if(across){
        alignas(64) F ground[reserve*fields];
        std::vector<F> annex;
        if(to>=reserve)annex.resize(size_t(to+1)*fields);
        F* seaRows=to<reserve?ground:annex.data();
        sector(F(0),below,seaRate,across,across,seaRows);
        for(int j=0;j<(to+1)*fields;j++)
            rows[j]=sel(across,mix(seaRows[j],rows[j],open),rows[j]);
    }
}
void look(V eye,F eyeHeight,V way,V sun,F width,double time,const F* at,F* rows,int to,F begin){
    sensor(eye,eyeHeight,way,sun,width,time,at,rows,to,begin,nullptr,nullptr);
}
// One transmitted column costs only extinction, without incident or outgoing scattering.
static F marchSun(V pos,float height,V sun,F width,double time,F extent=0){
    F rows[fields];const F far[1]={128.f};
    const Chord axis(pos,height,sun,sea+sky().roof);
    walk<true,true>(pos,F(height),sun,sun,width,time,far,rows,0,extent,0xffff,0.f,axis,V(0));
    return rows[4];
}
static F sheetSun(V pos,float height,V sun,F width,double time,F extent){
    const Sky& s=sky();Round r(s,time);
    const F mu=hi(.005f,dot(pos,sun)/(10.f+height));
    F u,v;stand(s,r,pos,0xffff,u,v);
    F mean[2]={},weight[2]={};
    for(int k=0;k<4;k++){
        const F a=sat(.5f+(.5f-absF(u-float(k&1)))*(.5f/widest));
        const F b=sat(.5f+(.5f-absF(v-float(k>>1)))*(.5f/widest));
        const F w=a*b;
        if(!any(w>0.f))continue;
        for(int deck=0;deck<2;deck++){
            const auto& q=r.at(deck,k,w>0.f);
            const F area=mask(w,q.there);
            const F centre=q.q[13]+pick(s.massCentre,q.kind)/hi(1.f,q.q[14]);
            mean[deck]=mean[deck]+area*centre;
            weight[deck]=weight[deck]+area;
        }
    }
    F total=0.f;
    for(int deck=0;deck<2;deck++){
        const F middle=mean[deck]/hi(weight[deck],1.e-7f);
        const F reach=hi(0.f,middle+sea-height)/mu;
        const V at=pos+sun*reach;
        stand(s,r,at,0xffff,u,v);
        const F cosine=hi(.005f,dot(at,sun)/(10.f+sea+middle));
        F sheet=0,shares=0,peak=0,much=1,other=0;
        if(deck)r.veil(0xffff,u,v,cosine,much,other);
        for(int k=0;k<4;k++){
            const F dx=u-float(k&1),dy=v-float(k>>1),off=hi(absF(dx),absF(dy))-.5f;
            const auto& q=r.at(deck,k,0xffff);
            const I kind=q.kind;
            const F soft=deck?F(widest):pick(s.soft,kind);
            const Mask flat=deck?Mask(0xffff):Mask(~(soft<widest));
            const F area=sel(q.oneX,F(1),sat(.5f+(.5f-absF(dx))*(.5f/widest)))*
                         sel(q.oneY,F(1),sat(.5f+(.5f-absF(dy))*(.5f/widest)));
            const F top=toF(pick(s.m,kind)),inside=pick(s.inside,kind);
            const F base=q.q[13],rise=q.q[14];
            const F over=height-sea-base;
            const F bottom=hi(pick(s.first,kind),inside+over*sel(over<0.f,q.rain,rise));
            const Mask active=q.there&~q.duplicate(k,u,v)&(off<soft)&(top>bottom)&
                _mm512_cmpneq_epi32_mask(pick(s.columns_.enabled,kind),ivec(0));
            if(!active)continue;
            const F step=pick(s.step,kind),span=pick(s.wide,kind);
            const V along(q.q[3],q.q[4],q.q[5]);
            const V local=pos-V(q.q[0],q.q[1],q.q[2]);
            const F x0=dot(local,along)+q.q[6]+q.q[8]*r.since;
            const F y0=dot(local,q.side)+q.q[7]+q.q[9]*r.since;
            const F vx=dot(sun,along)/cosine,vy=dot(sun,q.side)/cosine;
            r.ranks(deck,k,active);
            F c=mix(mix(q.corner[0],q.corner[1],u),mix(q.corner[2],q.corner[3],u),v);
            if(!deck){
                const F most=pick(s.most,kind);
                const F w=sel(q.oneX,1.f,sat(.5f+(.5f-absF(dx))*(.5f/soft)))*
                          sel(q.oneY,1.f,sat(.5f+(.5f-absF(dy))*(.5f/soft)));
                const Mask part=active&(soft<widest)&(w<1.f);
                if(part)c=sel(part,(1.f-daylight::transmission(0.f-w*ln(1.f-lo(.998f,lo(c,1.f)*most))))/most+hi(c-1.f,0.f),c);
            }
            const F diameter=sqrtF(sq(extent)+sq(reach*width));
            const F fit=projectedSize(diameter,cosine,span,step,active);
            const F blend=sat(footprint::phase<8,16>(sq(fit)));
            const Mask inner=active&(blend<1.f),outer=active&(blend>0.f);
            auto integrate=[&](Mask live,bool fine){
                const F dz=fine?F(4.f):F(16.f);
                const F first=dz*floorF(bottom/dz);
                F depth=0;
                auto edge=[&](F z){return (z-inside)/hi(1.f,sel(z<inside,q.rain,rise));};
                for(F slab=first;live&(slab<top);slab=slab+dz){
                    const Mask in=live&(slab<top);
                    const F a=hi(bottom,slab),b=lo(top,slab+dz),z=(a+b)*.5f;
                    const F d=edge(z)-over;
                    const F x=x0+vx*d,y=y0+vy*d;
                    const F k0=footprint(s,kind,x,y,slab+dz*.5f,c,fine?lo(8.f,fit):hi(16.f,fit),in);
                    const F length=(edge(b)-edge(a))/cosine;
                    const F scale=deck?length:sqrtF(sq(length)*(1.f-sq(cosine))+sq(step*(b-a)));
                    depth=depth+mask(k0*scale,in);
                }
                return depth;
            };
            const F small=inner?integrate(inner,true):F(0);
            const F large=outer?integrate(outer,false):F(0);
            const F depth=mix(small,large,blend);
            peak=hi(peak,mask(depth,active&~flat));
            sheet=sheet+mask(area*depth,active&flat);shares=shares+mask(area,active&flat);
        }
        total=total+hi(peak,sheet/hi(1.f,shares))*sq(much);
    }
    return daylight::transmission(total);
}
struct SolarMap {
    static constexpr int limit=2048;
    struct Tile {uint32_t key=0;int x=0,y=0,z=0;F beam;};
    Tile tile[limit];
    uint32_t version=0;
    int pitch=0;
    float heightStep=0;
    V ray;
    float width=0.f;
    double when=-1.e28;
    std::uint64_t revision=0;
    int levels=0;
    bool layered=true;
    float radius=0.f;
    bool same(V d,float angle,double time,std::uint64_t epoch)const{
        return version&&when==time&&width==angle&&epoch==revision&&
            ray.x.v[0]==d.x.v[0]&&ray.y.v[0]==d.y.v[0]&&ray.z.v[0]==d.z.v[0];
    }
    void source(V d,float angle,double time,std::uint64_t epoch){
        if(!pitch){
            float smallest=1.e6f;
            for(const auto& k:sky().head.kind)if(k.n&&k.m&&k.wide>0.f)smallest=std::min(smallest,k.wide);
            for(int i=0;i<16;++i)
                if(sky().head.kind[i].n&&(!sky().columns_.enabled[i]||!sky().inner_.available[i]))layered=false;
            // The archive stores incident light for each 4x4 group of
            // fine voxels. Align the chart to its finest such angular
            // support, forcing no coarser scale on any active volume.
            radius=10.f+sea;
            pitch=3;
            while(float(pitch)*(smallest*4.e-6f)<radius&&levels<20){pitch*=2;++levels;}
            heightStep=radius/float(pitch);
        }
        if(!version||when!=time||width!=angle||epoch!=revision||
           ray.x.v[0]!=d.x.v[0]||ray.y.v[0]!=d.y.v[0]||ray.z.v[0]!=d.z.v[0]){
            if(++version==0){
                for(auto& q:tile)q.key=0;
                version=1;
            }
            width=angle;ray=d;when=time;revision=epoch;
        }
    }
    inline F project(int face,int j,int k,int z,int level)const{
        const int half=pitch>>level;
        const float span=heightStep*float(1<<level);
        const float h=sea+float(z)*span;
        const F a=toF(_mm512_setr_epi32(0,1,2,3,0,1,2,3,0,1,2,3,0,1,2,3));
        const F b=toF(_mm512_setr_epi32(0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3));
        F u=(a+float(j*4-half))/float(half);
        F v=(b+float(k*4-half))/float(half);
        F s=face&1?F(-1):F(1);
        V n=face<2?V(s,u,v):face<4?V(u,s,v):V(u,v,s);
        const float area=level?span*(1.f/8.f):0.f;
        const V p=norm(n)*(10.f+h);
        if(h>=sea+sky().roof)return F(1.f);
        if(layered&&level>=3)return sheetSun(p,h,ray,width,when,area);
        return marchSun(p,h,ray,width,when,area);
    }
    // Adjacent worker strips often request the same column at the same
    // instant. Only the exact chart key is shared, never its projection
    // from a view. An occupied slot falls back to private evaluation.
    struct Slot {
        std::atomic_flag reading=ATOMIC_FLAG_INIT;
        int i=0,j=0;
        uint32_t tag=0;
        float sx=0,sy=0,sz=0,angle=-1.f;
        double time=0;
        std::uint64_t incarnation=0;
        F value;
    };
    F shared(uint32_t hash,int face,int i,int j,int z,int level,uint32_t tag)const{
        constexpr int entries=262144;
        static auto store=std::make_unique<Slot[]>(entries);
        const float ax=ray.x.v[0],ay=ray.y.v[0],az=ray.z.v[0];
        uint32_t lamps;
        std::memcpy(&lamps,&ax,sizeof(lamps));
        hash+=lamps*0x85ebca77U;
        Slot& slot=store[hash&(entries-1)];
        if(slot.reading.test_and_set(std::memory_order_acquire))return project(face,i,j,z,level);
        if(slot.i!=i||slot.j!=j||slot.tag!=tag||slot.time!=when||slot.incarnation!=revision||
           slot.sx!=ax||slot.sy!=ay||slot.sz!=az||slot.angle!=width){
            slot.i=i;slot.j=j;slot.tag=tag;slot.time=when;slot.incarnation=revision;
            slot.sx=ax;slot.sy=ay;slot.sz=az;slot.angle=width;
            slot.value=project(face,i,j,z,level);
        }
        const F value=slot.value;
        slot.reading.clear(std::memory_order_release);
        return value;
    }
    F block(int face,int i,int j,int z,int level){
        uint32_t a=uint32_t(i)*0xd168aaadU+uint32_t(j)*0xaf723597U;
        uint32_t tag=(uint32_t(z)*32u+level)*8u+face;
        a^=tag*0x9e3779b9u;a^=a>>16;
        Tile& q=tile[a&(limit-1)];
        if(q.key!=version||q.x!=i||q.y!=j||uint32_t(q.z)!=tag){
            q={version,i,j,int(tag),shared(a,face,i,j,z,level,tag)};
        }
        return q.beam;
    }
    F level(V p,F h,F z,Mask active,F octave,F half,F spacing){
        // Move each receiver along the light line to the sampling shell.
        // The small denominator is bounded at a tangent, where the two
        // crossings become a double root.
        F H=sea+spacing*z;
        const F radial=dot(p,ray),delta=(H-h)*(20.f+H+h);
        const F shift=.5f*delta*radial/hi(1.e-7f,sq(radial)+absF(delta));
        p=p+ray*shift;
        V a=absV(p);
        Mask x=~((a.x<a.y)|(a.x<a.z)),y=~x&~(a.y<a.z);
        F w=sel(x,p.x,sel(y,p.y,p.z));
        F u=sel(x,p.y,p.x)/hi(F(.01f),absF(w));
        F v=sel(x|y,p.z,p.y)/hi(F(.01f),absF(w));
        F face=sel(x,F(0),sel(y,F(2),F(4)))+sel(w<0,F(1),F(0));
        const F X=lo(2.f*half,hi(F(0),half+u*half));
        const F Y=lo(2.f*half,hi(F(0),half+v*half));
        // Non-overlapping 4 by 4 columns. Fetch a neighbouring packet
        // only for samples whose two-by-two footprint crosses a face.
        // Each stored site thus has exactly one owner on this chart.
        const F fx=lo(2.f*half-1.f,floorF(X)),fy=lo(2.f*half-1.f,floorF(Y));
        const F I_=floorF(fx*.25f),J_=floorF(fy*.25f);
        const F i=fx-I_*4.f,j=fy-J_*4.f;
        const F d=X-fx,e=Y-fy;
        const I row=toI(j*4.f+i);
        const F plane=face+8.f*(octave+32.f*z);
        const Mask right=i>2.f,down=j>2.f;
        F result=1;
        while(active){
            const int q=__builtin_ctz(active);
            const float A=I_.v[q],B=J_.v[q],C=plane.v[q];
            const Mask hits=active&_mm512_cmpeq_ps_mask(I_.v,F(A).v)&
                            _mm512_cmpeq_ps_mask(J_.v,F(B).v)&_mm512_cmpeq_ps_mask(plane.v,F(C).v);
            if(!hits){active&=active-1;continue;}
            auto load=[&](int x,int y){return block(int(C)&7,int(A)+x,int(B)+y,int(C)>>8,(int(C)>>3)&31);};
            auto at=[&](F table,int k){return F(_mm512_permutexvar_ps(addi(row,ivec(k)),table.v));};
            const F base=load(0,0);
            const F ul=at(base,0);
            F ur=at(base,1),ll=at(base,4),lr=at(base,5);
            if(hits&right){
                const F neighbour=load(1,0);
                ur=sel(right,at(neighbour,-3),ur);
                lr=sel(right,at(neighbour,1),lr);
            }
            if(hits&down){
                const F neighbour=load(0,1);
                ll=sel(down,at(neighbour,-12),ll);
                lr=sel(down,at(neighbour,-11),lr);
                if(hits&right&down)lr=sel(right&down,at(load(1,1),-15),lr);
            }
            result=sel(hits,mix(mix(ul,ur,d),mix(ll,lr,d),e),result);
            active&=~hits;
        }
        return result;
    }

    F sample(V p,F h,F octave,Mask live){
        const F half=F(_mm512_scalef_ps(F(pitch).v,(-octave).v));
        const F spacing=F(_mm512_scalef_ps(F(heightStep).v,octave.v));
        const F t=hi(F(0),(h-sea)/spacing),z=floorF(t),f=sat(t-z);
        F a=level(p,h,z,live,octave,half,spacing);
        if(Mask high=live&(f>0.f)){
            F b=level(p,h,z+1.f,high,octave,half,spacing);
            a=sel(high,mix(a,b,f),a);
        }
        return a;
    }
    F at(V p,F h,F extent){
        // A sun direction cannot reach the receiver behind the body.
        // Include the finite upper limb of the disk at a tangent.
        const F horizon=-sqrtF(hi(0.f,(h-sea)*(20.f+h+sea)))-radius*width;
        Mask live=(h<sea+sky().roof)&(dot(p,ray)>horizon)&(h>-.1f)&
                  (dot(p,p)<144.f)&(absF(extent)<128.f);
        if(!live)return F(1.f);
        if(!(live&(extent>heightStep*(1.f/8.f))))return sample(p,h,F(0),live);
        const F ratio=hi(1.f,extent*(8.f/heightStep));
        const F rank=lo(F(levels),F(_mm512_getexp_ps(ratio.v)));
        const F unit=F(_mm512_scalef_ps(ratio.v,(-rank).v));
        F a=sample(p,h,rank,live);
        if(Mask wide=live&(rank<float(levels))&(unit>1.f)){
            F b=sample(p,h,rank+1.f,wide);
            a=sel(wide,mix(a,b,sat(footprint::phase(sq(unit)))),a);
        }
        return a;
    }
};
static F flux(V pos,F height,V sun,double time,F extent,float halfAngle,unsigned revision){
    // Retain at most the two current emitters. A change to the physical
    // date, gas supply, direction or angular radius invalidates every
    // cached column, independently of camera order or worker identity.
    struct Pair {SolarMap entry[2];int next=0;};
    static thread_local auto lamps=std::make_unique<Pair>();
    const float width=1.77245385f*halfAngle;
    auto one=[&](V axis,F h){
        for(auto& q:lamps->entry)
            if(q.same(axis,width,time,revision))return q.at(pos,h,extent);
        SolarMap& q=lamps->entry[lamps->next];
        lamps->next^=1;
        q.source(axis,width,time,revision);
        return q.at(pos,h,extent);
    };
    auto same=[&](V d){
        return _mm512_cmpeq_ps_mask(d.x.v,sun.x.v)&_mm512_cmpeq_ps_mask(d.y.v,sun.y.v)&
               _mm512_cmpeq_ps_mask(d.z.v,sun.z.v);
    };
    V axis(F(sun.x.v[0]),F(sun.y.v[0]),F(sun.z.v[0]));
    if(same(axis)==0xffff)return one(axis,height);
    F result=1;
    Mask todo=dot(sun,sun)<4.f;
    while(todo){
        int i=__builtin_ctz(todo);
        axis=V(F(sun.x.v[i]),F(sun.y.v[i]),F(sun.z.v[i]));
        Mask active=todo&same(axis);
        result=sel(active,one(axis,sel(active,height,F(.09f))),result);
        todo&=~active;
    }
    return result;
}
F shade(V /*eye*/,V pos,F height,V sun,double time,F extent,float halfAngle,unsigned revision){
    return flux(pos,height,sun,time,extent,halfAngle,revision);
}
F falls(V n,F height,double time){
    const Sky& s=sky();Round round(s,time);Here h;find(s,round,norm(n)*(10.f+height),height,F(1),n,F(6.e-5f),Mask(0xffff),h);
    // Marshall and Palmer: R mm an hour take .74 x .00018 R^.63 of the light in each metre, as in rain-profile.hpp.
    const F loss=mask(h.rain,h.found);alignas(64) float v[16];_mm512_store_ps(v,(loss*loss*1.e-6f).v);for(float& x:v)x=x>1.e-7f?std::min(150.f,std::pow(x/(.74f*.00018233f),1.5873f)):0.f;return F(_mm512_load_ps(v));
}
}
