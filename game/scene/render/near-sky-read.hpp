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
struct alignas(64) Piece {float middle[3],along[3],from[2],drift[2];uint8_t cover[9],none;int8_t turn[2];float base,rise;uint32_t tag;};
static_assert(sizeof(Piece)==64);
// Fade the extra margin at full cover. Otherwise the highest ranks lose
// up to 42 density units one float below saturation and regain them all
// on the next float. Keep the original curve wherever the threshold fits.
static inline F rankLoss(F rank,F c){
    const F onset=rank*(1/255.f)+.06f;
    const F limit=onset-hi(0.f,onset-1.f)*smooth(.94f,1.f,c);
    return sel(c<1.f,hi(0.f,limit-c)*700.f,hi(F(-24.f),(1.f-c)*24.f));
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
    std::vector<float> sigma;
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
    void build(int k,const Kind& q,const uint8_t* file,bool ice){
        if(!supports(q))return;
        const int W=q.n/width,D=(q.m+depth-1)/depth;
        int octave=0;while((W>>octave)>1)octave++;
        if(octave>=slots||W*width!=q.n)return;
        enabled[k]=-1;layers[k]=D;last[k]=octave;
        const auto bricks=reinterpret_cast<const int32_t*>(file+q.bricks[0]);
        const auto fine=reinterpret_cast<const int8_t*>(file+q.cells[0]);
        const auto columns=file+q.columns;
        const float unit=q.most*q.step/(127.f*127.f);
        // Accumulate in double until the final division. Clear columns count.
        constexpr int per=knots;
        // The same saturation curve as the native rays, evaluated for
        // every byte rank at every sub-saturation knot before reduction.
        // This temporary lookup is discarded at the end of startup.
        constexpr int sub=128;
        std::vector<float> losses(256*sub);
        for(int r=0;r<sub;r+=16){
            F coverage;
            for(int j=0;j<16;j++)coverage.v[j]=at(r+j);
            for(int byte=0;byte<256;byte++)
                _mm512_storeu_ps(losses.data()+byte*sub+r,rankLoss(F(float(byte)),coverage).v);
        }
        std::vector<double> pass(size_t(W)*W*D*per);
        #pragma omp parallel for schedule(static)
        for(int p=0;p<W*W;p++){
            auto* values=pass.data()+size_t(p)*D*per;
            const int X=p%W*width,Y=p/W*width;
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
                    const float c=at(r),v=1.f-c;
                    if(c>=1.f)gap[r]=24.f*v;
                    else if(ice)gap[r]=128.f*v*v;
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
                                tau[r]+=density*density*share+drops*drops;
                            }
                        }
                    }
                    if(z%depth==0){
                        auto* row=values+(z/depth)*per;
                        for(int r=0;r<per;r++)row[r]+=tau[r]>0.f?std::exp(-unit*tau[r]):1.;
                    }
                }
            }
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
                const float length=q.step*std::min(depth,q.m-z*depth)*1.e-6f;
                const int off=(p*D+z)*per;
                for(int r=0;r<per;r++){
                    const double a=pass[off+r],b=z+1<D?pass[off+per+r]:area;
                    // Keep the two depths at two adjacent ranks together.
                    out[(p*per+r)*D+z]=float(std::max(0.,std::log(std::max(1.e-30,b)/std::max(1.e-30,a)))/length);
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
struct Sky {
    Sunlight sunlight_;
    Projection columns_;
    const uint8_t* data=nullptr;Head head{};size_t bytes=0;Piece* pieces=nullptr;
    alignas(64) int bricks[128]={},cells[128]={},n[16]={},m[16]={},N[16]={},M[16]={},columns[16]={},deepest[16]={};
    alignas(64) float gain[16]={},fade[16]={},low[16]={},reach[16]={},inside[16]={},wide[16]={},step[16]={},soft[16]={},most[16]={},first[16]={};float roof=0;std::vector<uint32_t> room,veil,weather,clearance;
    alignas(64) float rank[16*256+1]={};
    alignas(64) int light[16]={};
    // First vertical moment of resolved extinction above the cloud base.
    // Tile heights are converted through each location's actual vertical stretch.
    alignas(64) float massCentre[16]={};
    static float massOffset(const Kind& q,const uint8_t* file){
        if(!q.n)return 0.f;
        const int n=q.n,w=n/8;
        const auto* bricks=reinterpret_cast<const int32_t*>(file+q.bricks[0]);
        const auto* voxels=reinterpret_cast<const int8_t*>(file+q.cells[0]);
        const double base=-q.floor/q.step;
        double total=0,moment=0;
        for(int z=0;z<q.m;z++)if(z+.5>=base){
            uint64_t layer=0;
            for(int y=0;y<n;y++)for(int x=0;x<n;x+=8){
                const int id=bricks[(z/8*w+y/8)*w+x/8];if(id<0)continue;
                const auto* row=voxels+1458*id+2*((z%8)*9+y%8)*9;
                for(int j=0;j<8;j++){
                    int t=std::max(0,int(row[2*j]));t+=std::min(4*t,16);
                    layer+=t*t;
                }
            }
            total+=layer;moment+=layer*(z+.5-base);
        }
        return total?float(moment/total):0.f;
    }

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
    explicit Sky(const char* path){
        if(!path||!*path)return;
        const int fd=::open(path,O_RDONLY);struct stat st{};
        if(fd<0||fstat(fd,&st)||size_t(st.st_size)<sizeof head)throw std::runtime_error("PERI_NEAR_SKY cannot be read");
        void* all=mmap(nullptr,size_t(st.st_size),PROT_READ|PROT_WRITE,MAP_PRIVATE,fd,0);::close(fd);if(all==MAP_FAILED)throw std::runtime_error("PERI_NEAR_SKY cannot be mapped");
        std::memcpy(&head,all,sizeof head);bytes=size_t(st.st_size);madvise(all,bytes,22);   // MADV_POPULATE_READ: the pages are there before 16 threads ask for them one by one
        if(std::memcmp(head.magic,"CWNEAR05",8)||head.bytes!=st.st_size){munmap(all,bytes);throw std::runtime_error("PERI_NEAR_SKY is no file of this version");}
        // Allocate the horizontal tails once. The near volume remains the
        // only input, and is sealed before the first ray can read it.
        columns_.reserve(head);
        sunlight_.reserve(head);
        unsigned highKinds=0;
        const auto* map=reinterpret_cast<const Place*>(static_cast<const uint8_t*>(all)+head.map);
        for(size_t i=0;i<6*size_t(head.weather)*head.weather;i++)highKinds|=1u<<(map[i].kind>>4);
        for(int k=0;k<16;k++){
            const Kind& q=head.kind[k];n[k]=std::max(q.n,1);m[k]=std::max(q.m,1);N[k]=std::max(q.N,1);M[k]=std::max(q.M,2);deepest[k]=std::max(q.levels-1,0);columns[k]=int(q.columns/4);
            for(int i=0;i<256;i++)rank[256*k+i]=q.need[i]*(2.f/255.f);
            gain[k]=std::sqrt(q.most*1.e6f)/127.f;soft[k]=q.cover>=1?widest:.03f;low[k]=q.floor*1.e-6f;reach[k]=q.high*1.e-6f;inside[k]=q.step>0?-q.floor/q.step:0;wide[k]=q.wide*1.e-6f;step[k]=q.step*1.e-6f;
            for(int l=0;l<8;l++){const int e=std::min(l,deepest[k]);bricks[k*8+l]=int(q.bricks[e]/4);cells[k*8+l]=int(q.cells[e]/2);}
            columns_.build(k,q,static_cast<const uint8_t*>(all),highKinds>>k&1u);
            sunlight_.build(k,q,static_cast<const uint8_t*>(all));
            massCentre[k]=massOffset(q,static_cast<const uint8_t*>(all));
            light[k]=int(q.light);filter(q,static_cast<uint8_t*>(all));
            // How far nine tenths of the clouds of a kind reach from their middles, in cells of the weather; and how much of the sky all of them cover.
            int far=0;{const int8_t* way=reinterpret_cast<const int8_t*>(all)+q.columns;int many[128]={},sum=0;for(int c=0;c<q.N*q.N;c++)many[std::min(127,std::max(std::abs(int(way[4*c])),std::abs(int(way[4*c+1]))))]++;while(far<127&&(sum+=many[far])<q.N*q.N*9/10)far++;}
            fade[k]=std::min(soft[k]+float(far)*4*q.wide*(1/cell)+.01f,widest);int seen=1;while(seen<250&&q.need[seen]<127)seen++;most[k]=q.cover>=1?1:float(seen)/255;   // a sheet is everywhere, in places too thin to be seen

            // The lowest layer of bricks with cloud or rain in it, in cells.
            if(q.n){const int32_t* brick=reinterpret_cast<const int32_t*>(static_cast<const uint8_t*>(all)+q.bricks[0]);const int one=(q.n/8)*(q.n/8),layers=(q.m+7)/8;int z=0;while(z<layers-1&&std::none_of(brick+z*one,brick+(z+1)*one,[](int32_t b){return b>=0;}))z++;first[k]=float(z*8)-.5f;}
            roof=std::max(roof,q.high*1.7e-6f+.0045f);
        }
        if(mprotect(all,bytes,PROT_READ))throw std::runtime_error("PERI_NEAR_SKY protection failed");
        auto blank=[](size_t size){void* p=mmap(nullptr,size,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE,-1,0);if(p==MAP_FAILED)throw std::runtime_error("no room for the near clouds");return p;};
        pieces=static_cast<Piece*>(blank(2*size_t(count())*sizeof(Piece)));data=static_cast<const uint8_t*>(all);
        // Between which heights cloud and rain can be, for squares of 4 x 4 cells and two cells round them, in 4 m: a ray above or below all of it need not look at each cell.
        const int w=head.weather,W=w/4;std::vector<uint32_t> own(6*size_t(w)*size_t(w),0xffffu);
        for(int f=0;f<6;f++)for(int y=0;y<w;y++)for(int x=0;x<w;x++){
            const Place& q=place(f,x,y);float from=1e6,to=0;
            for(int deck=0;deck<2;deck++){const int k=deck?q.kind>>4:q.kind&15;if(k==15||!head.kind[k].n)continue;const Kind& t=head.kind[k];const float base=deck?q.highBase*80.f:std::max(q.base*40.f,40.f),rise=deck?1.f:q.stretch*(1.f/64);
                from=std::min(from,first[k]<inside[k]?(deck?base-(inside[k]-first[k])*t.step:base*std::max(first[k],0.f)/inside[k]):base);to=std::max(to,base+(float(t.m)-inside[k])*t.step*rise);}
            own[(size_t(f)*size_t(w)+size_t(y))*size_t(w)+size_t(x)]=uint32_t(std::clamp(from*.25f-30,0.f,65535.f))|uint32_t(std::min(to>0?to*.25f+60:0.f,65535.f))<<16;}
        // Over each cell and those beyond the edges: how thick the high deck is, and how much of the light on it such a deck sends back,
        // with what comes up through it from the low clouds, the ground and the sea; then what it lets through downward, and how much of the light
        // of an open sky the low clouds under it have, holes counted. Ice of all shapes turns three quarters of its light on ahead.
        veil.resize(size_t(count()));weather.resize(size_t(count()));
        for(int id=0;id<count();id++){
            const int row=line(),f=id/(row*row),y=id/row%row,x=id%row;const auto up=cube::direction(f,(2*x-1)/double(w)-1,(2*y-1)/double(w)-1);const auto o=cube::locate(up);
            // Put this corner on the live weather grid once. The result is a pair of angular coordinates, not weather saved from an old frame.
            const cube::D p=to_game(up);
            const auto code=[](double t){return uint32_t(std::lround(65535.*std::clamp(t,0.,1.)));};
            weather[size_t(id)]=code(.5+std::atan2(p.x,p.z)/(2*M_PI))|(code(.5+std::asin(std::clamp(p.y,-1.,1.))/M_PI)<<16);
            const Place& q=place(o.face,int((o.a+1)*.5*w),int((o.b+1)*.5*w));const float depth=.5f*std::exp2((float(q.highThick)-128)*(1/32.f)),turned=.1875f*depth,own=turned/(1+turned),under=.08f+.5f*float(q.cover)*(1/255.f);
            const float all=own+under*std::max(0.f,(1-own)*(1-own)/(1-own*under)-std::exp(-2*depth));veil[size_t(id)]=uint32_t(q.highThick)|uint32_t(std::lround(255*std::min(all,1.f)))<<8|uint32_t(std::lround(255*(1-own)/(1-own*under)*(1-std::exp(-2*turned))))<<16|uint32_t(std::lround(255*(1-float(q.highCover)*(1/255.f)*(1-(1-own)/(1-own*under)))))<<24;
        }
        // Support of the lower and upper material can be disjoint even
        // inside a weather block. Include the complete neighbourhood of
        // every profile that may affect any corner, before averaging the
        // bases and the stretch. Leave cube edges on the full path.
        clearance.assign(6*size_t(W)*size_t(W),65535u);
        int radius=2;
        for(const auto& k:head.kind)radius=std::max(radius,k.span+1);
        #pragma omp parallel for schedule(static)
        for(int i=0;i<6*W*W;i++){
            const int f=i/(W*W),y=(i/W%W)*4,x=i%W*4;
            if(x<radius||y<radius||x+radius+4>w||y+radius+4>w)continue;
            float top=0,bottom=260000.f;
            for(int j=y-radius;j<y+4+radius;j++)for(int l=x-radius;l<x+4+radius;l++){
                const auto& q=place(f,l,j);const int low=q.kind&15,high=q.kind>>4;
                if(low!=15){
                    const Kind& a=head.kind[low];
                    const float height=std::max(40.f,q.base*40.f),stretch=std::max(.1f,q.stretch*(1.f/64));
                    top=std::max(top,height+(float(a.m)-inside[low])*a.step*stretch);
                }
                if(high!=15){
                    const Kind& a=head.kind[high];
                    bottom=std::min(bottom,q.highBase*80.f-std::max(0.f,inside[high]-first[high])*a.step);
                }
            }
            const uint32_t low=uint32_t(std::min(65535.f,top*.25f+2.f)),high=uint32_t(std::max(0.f,bottom*.25f-2.f));
            clearance[i]=low|(high<<16);
        }
        room.assign(6*size_t(W)*size_t(W),0);
        for(int f=0;f<6;f++)for(int Y=0;Y<W;Y++)for(int X=0;X<W;X++){uint32_t from=65535,to=0;
            if(!X||!Y||X==W-1||Y==W-1)from=0,to=65535;           // the next face lies beyond
            else for(int y=Y*4-2;y<Y*4+6;y++)for(int x=X*4-2;x<X*4+6;x++){const uint32_t q=own[(size_t(f)*size_t(w)+size_t(y))*size_t(w)+size_t(x)];from=std::min(from,q&0xffff);to=std::max(to,q>>16);}
            room[(size_t(f)*size_t(W)+size_t(Y))*size_t(W)+size_t(X)]=from|to<<16;}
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
    // The piece of a cell, made when the first ray meets it. x, y count from the cell beyond the edge of the face.
    // Write the tag last, after all the values that readers share.
    void make(int deck,int id)const{
        const int row=line(),f=id/(row*row),y=id/row%row,x=id%row,w=head.weather;Piece& out=pieces[size_t(deck)*size_t(count())+size_t(id)];
        // All cameras share the material map. Only one thread may publish a given cell.
        uint32_t empty=0;
        if(!__atomic_compare_exchange_n(&out.tag,&empty,1u,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE)){
            while(!(__atomic_load_n(&out.tag,__ATOMIC_ACQUIRE)&0x80000000u))_mm_pause();
            return;
        }
        // Only the one-cell border needs a trip over the cube to locate its neighbour.
        const double ax=(2*x-1)/double(w)-1,ay=(2*y-1)/double(w)-1;
        const auto own=(x>=1&&x<=w&&y>=1&&y<=w)?cube::Spot{f,ax,ay}:cube::locate(cube::direction(f,ax,ay));
        const int X=std::clamp(int((own.a+1)*.5*w),0,w-1),Y=std::clamp(int((own.b+1)*.5*w),0,w-1);const Place& own_=place(own.face,X,Y);
        const int kind=deck?own_.kind>>4:own_.kind&15;
        const int span=kind<15?std::max(head.kind[kind].span,1):1,X0=X/span*span+span/2,Y0=Y/span*span+span/2;const Place& p=place(own.face,X0,Y0);
        const int turn=deck?p.turn>>4:p.turn&15;const Kind& k=head.kind[kind];Piece q{};
        if(kind<15&&k.n){
            const cube::D up=cube::direction(own.face,(2*X0+1)/double(w)-1,(2*Y0+1)/double(w)-1),flat=cube::unit(cube::D{-up.y,up.x,1e-12}),east=cube::unit(flat-up*cube::dot(flat,up)),north=cube::cross(up,east);
            const double angle=turn*M_PI/8,c=std::cos(angle),s=std::sin(angle),size=1e6/k.wide;const cube::D along=(east*c+north*s)*size;
            const cube::D a=to_game(up*double(ball)),b=to_game(along);
            auto dice=[&](uint32_t salt){uint32_t h=uint32_t(own.face)*0x9E3779B1u^uint32_t(X0)*0x85EBCA77u^uint32_t(Y0)*0xC2B2AE3Du^salt*0x27D4EB2Fu;h^=h>>15;h*=0x2C1B3C6Du;h^=h>>12;h*=0x297A2D39u;h^=h>>15;return double(h)/4294967296.;};
            const double we=p.wind[deck*2]*.5,wn=p.wind[deck*2+1]*.5,dx=(we*c+wn*s)/k.wide,dy=(wn*c-we*s)/k.wide,start=head.time;
            auto from=[&](double at,double speed){const double v=std::fmod(at-speed*start,double(k.n));return float(v<0?v+k.n:v);};
            q.middle[0]=float(a.x);q.middle[1]=float(a.y);q.middle[2]=float(a.z);q.along[0]=float(b.x);q.along[1]=float(b.y);q.along[2]=float(b.z);
            q.from[0]=from(dice(deck*2+1)*k.n,dx);q.from[1]=from(dice(deck*2+2)*k.n,dy);q.drift[0]=float(-dx);q.drift[1]=float(-dy);
            for(int e=0;e<9;e++){                               // beyond an edge it is a cell of the next face
                const int a=x+e%3-1,b=y+e/3-1;auto o=own;if(a<1||a>w||b<1||b>w)o=cube::locate(cube::direction(f,(2*a-1)/double(w)-1,(2*b-1)/double(w)-1));else o={f,(2*a-1)/double(w)-1,(2*b-1)/double(w)-1};
                const Place& n=place(o.face,int((o.a+1)*.5*w),int((o.b+1)*.5*w));q.cover[e]=deck?n.highCover:n.cover;
            }
            {   // the tile's x in the directions of the cells
                const cube::D u=cube::unit(cube::direction(own.face,(2*X0+3)/double(w)-1,(2*Y0+1)/double(w)-1)-up);const double c=cube::dot(u,along)/size,s=cube::dot(cube::cross(up,u),along)/size,l=126/std::max(std::hypot(c,s),1e-9);
                q.turn[0]=int8_t(std::lround(c*l));q.turn[1]=int8_t(std::lround(s*l));
            }
            profile(q,own.face,deck,kind,X0,Y0,span);
        }else{
            // Solar projection needs the forecast height even in clear air.
            // Zero vertical extent still excludes this piece from the volume.
            q.base=deck?own_.highBase*80.e-6f:own_.base*40.e-6f;
        }
        // Only identical transforms can share a sample. A cell across a
        // face boundary is projected in its own chart and keeps its area.
        const unsigned links=own.face!=f||span==1?0u:TileSupport::fold([&](int dx,int dy){
            const int a=X+dx,b=Y+dy;
            if(a<0||a>=w||b<0||b>=w||a/span!=X/span||b/span!=Y/span)return false;
            const auto& neighbour=place(own.face,a,b);
            return (deck?neighbour.kind>>4:neighbour.kind&15)==kind;
        });
        const uint32_t tag=uint32_t(kind)|uint32_t(turn)<<4|links|0x80000000u;
        std::memcpy(static_cast<void*>(&out),&q,60);__atomic_store_n(&out.tag,tag,__ATOMIC_RELEASE);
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
static inline void turned(const float* from,I at,Mask who,__m512* o){
    alignas(64) int row[16];_mm512_store_si512(row,at);__m512 a[16],b[16];
    for(int i=0;i<16;i++)a[i]=who>>i&1?_mm512_loadu_ps(from+row[i]):_mm512_setzero_ps();
    for(int i=0;i<16;i+=2){b[i]=_mm512_unpacklo_ps(a[i],a[i+1]);b[i+1]=_mm512_unpackhi_ps(a[i],a[i+1]);}
    for(int i=0;i<16;i+=4)for(int k=0;k<2;k++){a[i+2*k]=_mm512_shuffle_ps(b[i+k],b[i+2+k],0x44);a[i+2*k+1]=_mm512_shuffle_ps(b[i+k],b[i+2+k],0xee);}
    for(int i=0;i<16;i+=8)for(int k=0;k<4;k++){b[i+k]=_mm512_shuffle_f32x4(a[i+k],a[i+4+k],0x88);b[i+4+k]=_mm512_shuffle_f32x4(a[i+k],a[i+4+k],0xdd);}
    for(int k=0;k<8;k++){o[k]=_mm512_shuffle_f32x4(b[k],b[8+k],0x88);o[8+k]=_mm512_shuffle_f32x4(b[k],b[8+k],0xdd);}
}
// The pieces round 16 rays. Fetched when a ray comes near one, and again only where it enters another cell of the weather.
struct Round {
    const Sky& s;double time;float elapsed,since;I cell=ivec(-1),face=ivec(0);F x=0,y=0;                       // where the rays are: in cells from the corner of a face
    struct Held {
        F q[15]={},corner[4]={},tx=0,ty=0;I kind=ivec(0),turn=ivec(0);F above=0,height=0,rain=0;Mask there=0,known=0,ranked=0,oneX=0,oneY=0;V side;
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
        for(int j=0;j<4;j++){
            const int e=((j>>1)-(k>>1)+1)*3+(j&1)-(k&1)+1;
            const F wanted=moisture[deck][j]*byte(_mm512_castps_si512(h.q[10+e/4].v),e%4*8);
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
        const Piece* pieces=s.pieces+size_t(deck)*size_t(s.count());
        const float* from=reinterpret_cast<const float*>(pieces);
        alignas(64) int ids[16];_mm512_store_si512(ids,id);
        const auto ready=[&](int i){const uint32_t tag=__atomic_load_n(&pieces[i].tag,__ATOMIC_ACQUIRE);if(!(tag&0x80000000u))s.make(deck,i);};
        // Most rays close to the ground enter one weather cell together. Read
        // that piece once, retaining the same acquire as in the scattered case.
        const int first=ids[__builtin_ctz(m)];__m512 q[16];
        if(!(m&_mm512_cmpneq_epi32_mask(id,ivec(first)))){
            ready(first);
            for(int j=0;j<16;j++)q[j]=_mm512_set1_ps(from[16*first+j]);
        }else{
            for(unsigned b=m;b;b&=b-1)ready(ids[__builtin_ctz(b)]);
            turned(from,_mm512_slli_epi32(id,4),m,q);
        }
        for(int f=0;f<15;f++)h.q[f]=_mm512_mask_mov_ps(h.q[f].v,m,q[f]);
        const I tag=_mm512_castps_si512(q[15]);h.kind=_mm512_mask_mov_epi32(h.kind,m,band(tag,ivec(15)));h.turn=_mm512_mask_mov_epi32(h.turn,m,band(_mm512_srli_epi32(tag,4),ivec(15)));
        // Advance the immutable phase to this ray's instant. Reduce the product modulo the power-of-two
        // tile period before restoring the low bits so long flights keep sub-metre precision.
        const F period=toF(pick(s.n,h.kind));
        for(int j=6;j<8;j++){
            const F rate=h.q[j+2],run=rate*elapsed;
            const F residual=F(_mm512_fmsub_ps(rate.v,F(elapsed).v,run.v));
            h.q[j]=sel(m,h.q[j]+(run-floorF(run/period)*period+residual),h.q[j]);
        }
        h.there=(h.there&~m)|(m&(h.q[14]>0.f));h.known|=m;
        const Mask X=_mm512_test_epi32_mask(tag,ivec(TileSupport::across(k))),Y=_mm512_test_epi32_mask(tag,ivec(TileSupport::down(k)));h.oneX=(h.oneX&~m)|(m&X);h.oneY=(h.oneY&~m)|(m&Y);
        const I turn=_mm512_castps_si512(h.q[12].v);h.tx=toF(_mm512_srai_epi32(_mm512_slli_epi32(turn,8),24))*(1/126.f);h.ty=toF(_mm512_srai_epi32(turn,24))*(1/126.f);
        h.side=cross(V(h.q[0],h.q[1],h.q[2]),V(h.q[3],h.q[4],h.q[5]))*F(1.f/ball);
        const F inside=pick(s.inside,h.kind),top=toF(pick(s.m,h.kind)),heightCell=1.f/h.q[14];
        h.above=(top-inside)*heightCell;
        h.height=(top-pick(s.first,h.kind))*heightCell*0.33333333f;
        h.rain=deck?h.q[14]:inside/h.q[13];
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
struct Here {F thick,rain,free,x=0,y=0,z=0,white=0,dim=1,extra=0;I kind=ivec(0),turn=ivec(0);Mask found,high;};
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
    const I first=addi(_mm512_mullo_epi32(toI(r0),nz),toI(zf)),span=muli(nz,P::knots);
    const I second=_mm512_mask_add_epi32(first,_mm512_cmplt_epi32_mask(addi(toI(zf),ivec(1)),nz),first,ivec(1));
    const F ratio=hi(1.f,fit*(1.f/P::width));
    const I level=_mm512_min_epi32(toI(F(_mm512_getexp_ps(ratio.v))),top);
    auto atLevel=[&](I l,Mask active){
        const I n=_mm512_srlv_epi32(pick(s.n,kind),addi(l,ivec(P::logWidth))),wrap=addi(n,ivec(-1));
        const F less=F(_mm512_castsi512_ps(_mm512_slli_epi32(_mm512_sub_epi32(ivec(127-P::logWidth),l),23)));
        const F X=x*less-.5f,Y=y*less-.5f,fx=floorF(X),fy=floorF(Y),u=X-fx,v=Y-fy;
        const I offset=same(p.start,addi(_mm512_slli_epi32(kind,3),l),active);
        const bool atRank=!(active&(wr>0.f)),atSlice=!(active&(wz>0.f));
        F q[4];
        for(int i=0;i<4;i++){
            const I ix=band(addi(toI(fx),ivec(i&1)),wrap),iy=band(addi(toI(fy),ivec(i>>1)),wrap);
            const I a=addi(offset,_mm512_mullo_epi32(addi(_mm512_mullo_epi32(iy,n),ix),span));
            auto layer=[&](I b){
                const I t=addi(a,b);
                const F lower=F(_mm512_mask_i32gather_ps(_mm512_setzero_ps(),active,t,p.sigma.data(),4));
                if(atRank)return lower;
                const F h=F(_mm512_mask_i32gather_ps(_mm512_setzero_ps(),active,addi(t,nz),p.sigma.data(),4));
                return mix(lower,h,wr);
            };
            q[i]=layer(first);
            if(!atSlice)q[i]=mix(q[i],layer(second),wz);
        }
        return mix(mix(q[0],q[1],u),mix(q[2],q[3],u),v);
    };
    const F a=atLevel(level,who);
    const F part=F(_mm512_getmant_ps(ratio.v,_MM_MANT_NORM_1_2,_MM_MANT_SIGN_zero))-1.f;
    const Mask more=who&_mm512_cmplt_epi32_mask(level,top)&(part>0.f);
    if(!more)return a;
    return sel(more,mix(a,atLevel(_mm512_min_epi32(addi(level,ivec(1)),top),more),part),a);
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
static inline __attribute__((always_inline)) F cells(const Sky& s,I kind,I level,F x,F y,F z,Mask m,F& wet,I& brick,bool fine,F& variance,Mask combined=0){
    const I kl=addi(_mm512_slli_epi32(kind,3),level),n=_mm512_srlv_epi32(pick(s.n,kind),level),deep=_mm512_srlv_epi32(addi(pick(s.m,kind),_mm512_sub_epi32(_mm512_sllv_epi32(ivec(1),level),ivec(1))),level);
    const F less=F(_mm512_castsi512_ps(_mm512_slli_epi32(_mm512_sub_epi32(ivec(127),level),23)));
    const I bz=_mm512_srli_epi32(addi(deep,ivec(7)),3);const F X=x*less-.5f,Y=y*less-.5f,Z=lo(hi(z*less-.5f,0.f),toF(_mm512_slli_epi32(bz,3))-.01f);
    const F fx=floorF(X),fy=floorF(Y),fz=floorF(Z),u=X-fx,v=Y-fy,w=Z-fz;const I wrap=addi(n,ivec(-1)),ix=band(toI(fx),wrap),iy=band(toI(fy),wrap),iz=toI(fz),nb=_mm512_srli_epi32(n,3),seven=ivec(7);
    const I at=addi(_mm512_mullo_epi32(addi(_mm512_mullo_epi32(_mm512_srli_epi32(iz,3),nb),_mm512_srli_epi32(iy,3)),nb),_mm512_srli_epi32(ix,3));
    brick=_mm512_mask_i32gather_epi32(ivec(-40),m,addi(same(s.bricks,kl,m),at),s.data,4);
    const Mask full=m&_mm512_cmpge_epi32_mask(brick,ivec(0));wet=F(0);variance=F(0);if(!full)return F(-60.f);
    const I c=addi(addi(same(s.cells,kl,full),muli(brick,729)),addi(muli(addi(muli(band(iz,seven),9),band(iy,seven)),9),band(ix,seven)));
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
    if(deck){
        // The ice concentration follows a continuous saturation deficit fitted
        // to the projected columns. A crystal trail thins along its own path.
        const F deficit=1.f-mix(mix(h.corner[0],h.corner[1],u),mix(h.corner[2],h.corner[3],u),v);
        const F less=sel(deficit>0.f,128.f*sq(deficit),24.f*deficit);
        if constexpr(shadow)return sat(1.f-less*(1/90.f));
        return less;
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
        return mix(mix(o[0],o[1],a),mix(o[2],o[3],a),b);
    }
    return mix(mix(o[0],o[1],a),mix(o[2],o[3],a),b)+rim;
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
template<bool wideRay=false>
static inline void find(const Sky& s,Round& r,V pos,F height,F up,V way,F size,Mask who,Here& out,F aperture=0,F before=0,F after=0){
    F u,v;stand(s,r,pos,who,u,v);
    const F high=height-sea,steep=absF(up)+.012f;out.thick=F(-1.e4f);out.rain=F(0);out.found=out.high=0;
    // Sheets that overlap pass into one another: how much light all of them take, and their shares.
    F sheet[2]={F(0),F(0)},shares[2]={F(0),F(0)},most=F(-1.e4f),lid=F(1.f);                  // lid: height of the base of the high deck
    Mask potential[2],film=0;F streamed=1;
    // A quadrature point owns half of each neighbouring interval.
    // These limits are computed from the geometric grid, independent
    // of which empty cells happened to be traversed earlier.
    const F halfSpan=wideRay?.5f*(before+after):F(0);
    const Mask integrated=wideRay?who&(aperture>0.f)&(halfSpan>0.f):Mask(0);
    const F margin=wideRay?mask(.5f*absF(up)*hi(before,after),integrated):F(0);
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
    for(int k=0;k<4;k++){
        const F dx=u-float(k&1),dy=v-float(k>>1),off=hi(absF(dx),absF(dy))-.5f;const Mask near_=who&(off<widest);
        // A ray already outside the cloud layers must keep its own safe step even
        // while another lane is still inside. The bank may extend that lane later.
        out.free=sel(who&~near_,lo(out.free,(off-widest)*.0125f),out.free);if(!near_)continue;
        for(int deck=0;deck<2;deck++){
            const Mask test=near_&potential[deck];if(!test)continue;
            const auto& h=r.at(deck,k,test);const F fade=pick(s.fade,h.kind);const Mask on=test&h.there&(off<fade)&~h.duplicate(k,u,v);if(!on)continue;
            if(deck)lid=sel(on,lo(lid,h.q[13]),lid);
            const F over=high-h.q[13],inside=pick(s.inside,h.kind);
            // Below the base the rain has the way to the ground that it had in the tile.
            const F rise=sel(over<0.f,h.rain,h.q[14]),physical=inside+over*rise,top=toF(pick(s.m,h.kind));
            const F first=pick(s.first,h.kind);
            const F gap=hi(over-h.above,(first-physical)/rise);
            Mask in=on&~(gap>0.f);
            const Mask intersects=in|(on&integrated&~(gap>margin));
            // A large angular footprint can cover the entire depth of a
            // cloud. Bound the vertical distance by the physical layer
            // even then, including empty bricks near its illuminated top.
            // A sparse brick never certifies more than a third of its layer.
            const F slab=h.height;
            out.free=sel(on,lo(out.free,sel(in,slab/steep,gap/steep)),out.free);
            if(!intersects)continue;
            const V rel=pos-V(h.q[0],h.q[1],h.q[2]);const V along(h.q[3],h.q[4],h.q[5]);
            const F x=dot(rel,along)+h.q[6]+h.q[8]*r.since,y=dot(rel,h.side)+h.q[7]+h.q[9]*r.since,wide=pick(s.wide,h.kind);
            const F fit=hi(1.f,size*1.4f/wide),octave=floorF(F(_mm512_getexp_ps(fit.v)));const I deepest=pick(s.deepest,h.kind),level=_mm512_min_epi32(toI(octave),deepest);
            // The upper support cuts across the last reduced voxel. Let
            // u measure distance from its edge in units of the cap extent.
            // Map u to u^2*(2-u) and scale extinction by its derivative.
            // A whole column retains the same integral, with no density
            // step at either end of the compact transition.
            F z=physical,rootWeight(1);
            Mask cap=0;
            if(in&(fit>1.f)){
                const F reduced=lo(fit,F(_mm512_castsi512_ps(_mm512_slli_epi32(addi(deepest,ivec(127)),23))));
                const F range=deck?(top-first)*.5f:(top-hi(first,inside))*.5f;
                const F reach=lo(hi(0.f,range),reduced-1.f);
                const F fromTop=top-physical,fromBase=physical-first;
                const F d=deck?lo(fromTop,fromBase):fromTop;
                cap=in&(d<reach);
                if(cap){
                    const F q=sat(d/hi(reach,1.e-6f));
                    const F shift=d*sq(1.f-q);
                    z=sel(cap,physical+sel(deck?(fromTop<fromBase):Mask(65535),shift,0.f-shift),physical);
                    rootWeight=sel(cap,sqrtF(q*(4.f-3.f*q)),1.f);
                }
            }
            // During the handoff evaluate both footprints in the same ray.
            // Their optical depths are blended before applying Beer's law.
            Mask wide_=0,full=0;
            F fraction=0,broad=0,centre=z,measure=1;
            constexpr float start=Projection::nearCells;
            if constexpr(wideRay)if(intersects&(aperture>0.f)&(fit>start)){
                // A vertical projected column represents an oblique ray only
                // where the cone covers the lateral displacement over a slab.
                // Keep narrow and grazing rays on the original fine volume.
                const F extent=lo(fit,size*absF(up)*1.4f/pick(s.step,h.kind));
                const F amt=aperture*smooth(start,Projection::farCells,extent);
                wide_=intersects&(amt>0.f)&_mm512_cmpneq_epi32_mask(pick(s.columns_.enabled,h.kind),ivec(0));
                if(wide_){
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
                        const F a=clip(over-.5f*up*before);
                        const F b=clip(over+.5f*up*after);
                        centre=sel(integrated,(a+b)*.5f,z);
                        // This gives the precise column length between
                        // the two faces, including changes in vertical
                        // scale at the base. Use the same physical
                        // centre for extinction and incident light.
                        const F factor=absF(a-b)/hi(1.e-10f,halfSpan);
                        measure=deck?factor/hi(1.e-6f,absF(up)*h.q[14]):
                                     factor*pick(s.step,h.kind);
                    }
                    broad=projected(s,h.kind,x,y,centre,c,fit,wide_);
                    fraction=mask(amt,wide_);
                    in&=fraction<1.f;
                }
            }
            F wet(0),variance(0),t(-60.f);
            if(in){
                I brick;
                t=cells(s,h.kind,level,x,y,z,in,wet,brick,!deck&&s.head.eddies&&(in&(size<21.e-6f)),variance,in&(fit>1.f));full=in&_mm512_cmpge_epi32_mask(brick,ivec(0));

                // The stored quantities are signed square roots of extinction. Interpolate the actual extinction where the cloud is present.
                const F next=F(_mm512_getmant_ps(fit.v,_MM_MANT_NORM_1_2,_MM_MANT_SIGN_zero))-1.f;
                // Even an empty fine brick can border the support of a nonempty parent.
                if(const Mask two=in&(next>0.f)&_mm512_cmpge_epi32_mask(brick,ivec(-1))&_mm512_cmplt_epi32_mask(level,deepest)){
                    I b2;F w2,s2;const F t2=cells(s,h.kind,addi(level,ivec(1)),x,y,z,two,w2,b2,false,s2);
                    full|=two&_mm512_cmpge_epi32_mask(b2,ivec(0));
                    t=sel(two,mixColumn(t,t2,next),t);
                    wet=sel(two,mixColumn(wet,w2,next),wet);
                }
                const Mask clear=in&~full;
                const F scale=F(_mm512_castsi512_ps(_mm512_slli_epi32(addi(level,ivec(127)),23)));
                if(clear){                                         // out of this empty brick, and over the empty ones behind it
                    const F vx=dot(way,along),vy=dot(way,h.side),vz=up*h.q[14],b=scale*8.f,ib=1.f/b;
                    auto wall=[&](F q,F speed){const F e=q*ib-.0625f,f=e-floorF(e);return sel(speed>0.f,1.f-f,f)*b/hi(absF(speed),1.e-3f);};
                    const F leave=lo(lo(wall(x,vx),wall(y,vy)),wall(z,vz)),more=(toF(_mm512_sub_epi32(ivec(-1),brick)))*b/hi(hi(absF(vx),absF(vy)),hi(absF(vz),1.e-3f));
                    out.free=sel(clear,lo(out.free,mask(leave+more,~cap)),out.free);
                }
            }
            if(!(full|wide_))continue;
            const F lacks=0.f-t;
            F much(1.f);
            if(deck){
                const Mask read=full|wide_;
                if(read&~film){r.veil(read,u,v,up,streamed,out.white);film|=read;}
                much=streamed;
            }
            const F gain=pick(s.gain,h.kind)*much;const Mask some=full&((t>-26.f)|(wet>0.f));if(some){const F less=gone(s,r,deck,k,x,y,u,v,off,some);t=sel(some,t-less,t);wet=sel(some,wet*sat(1.f-less*(1/90.f)),wet);}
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
                extra=delta*gain*gain*wide*(1.f/3.f)*hi(t+16.f,0.f);
            }
            F state=(t+mask(F(16.f)*sat(t*.25f),t>0.f))*gain,support=sat(t*.05f);
            if(cap){state=state*rootWeight;wet=wet*rootWeight;}
            if constexpr(wideRay)if(wide_){
                // Low cloud columns approach a mixture of opaque cloud
                // and holes. The projected fraction then measures area,
                // independent of the vertical stretching of a column.
                // Thin ice still follows its real optical path length.
                const F normal=hi(F(1.f/120.f),absF(up)*pick(s.step,h.kind)*sel(over<0.f,inside/h.q[13],h.q[14]));
                const F length=sel(integrated,measure,deck?F(1):normal);
                const F filtered=hi(F(0),broad)*(deck?much*much*length:length);
                const F old=mask(sq(hi(F(0),state)),full);
                const F depth=hi(F(0),sel(fraction<1.f,mix(old,filtered,fraction),filtered));
                // Clear air carries a signed distance to the cloud edge.
                // Discarding it as soon as the broad footprint contributes
                // would change the first lit sample and the next step too.
                // Keep its sign and value at the inner limit, then let its
                // influence fall as the resolved part loses area.
                const F deficit=hi(F(0),0.f-sel(full,state,F(-1)));
                const F edge=deficit*(1.f-fraction)/(1.f+deficit*fraction);
                state=sel(wide_,sqrtF(depth)-edge,state);
                support=sel(wide_,mask(mix(support,F(1.f),fraction),state>0.f),support);
                wet=sel(wide_,wet*sqrtF(hi(F(0),1.f-fraction)),wet);
                full|=wide_&(state>0.f);
            }
            if constexpr(wideRay)if(wide_)z=sel(wide_,mix(z,centre,fraction),z);
            const Mask flat=full&~(pick(s.soft,h.kind)<widest);

            F weighed=state;
            if(flat&(state>0.f)){
                const F part=sel(h.oneX,1.f,sat(.5f-(absF(dx)-.5f)*(.5f/widest)))*sel(h.oneY,1.f,sat(.5f-(absF(dy)-.5f)*(.5f/widest)))*support;
                sheet[deck]=sheet[deck]+mask(part*state*state,flat);shares[deck]=shares[deck]+mask(part,flat);
                weighed=sel(flat&(state>0.f),state*part,state);
            }
            const Mask best=full&((weighed>most)|~out.found);most=sel(best,weighed,most);out.thick=sel(best&~flat,hi(state,out.thick),out.thick);
            out.extra=sel(best,extra,out.extra);
            out.rain=sel(full,hi(out.rain,wet*gain*.1f),out.rain);out.x=sel(best,x,out.x);out.y=sel(best,y,out.y);out.z=sel(best,z,out.z);out.kind=_mm512_mask_mov_epi32(out.kind,best,h.kind);out.turn=_mm512_mask_mov_epi32(out.turn,best,h.turn);
            out.found|=best;out.high=deck?out.high|best:out.high&~best;
        }
    }
    // Missing neighbours are clear air. Dividing by just the cloudy
    // weights cancels the last piece's fade and cuts a hard square in
    // the sky. Renormalise only when corners overlap by more than one.
    for(int d=0;d<2;d++){const Mask any=shares[d]>0.f;if(any)out.thick=sel(any,hi(out.thick,F(_mm512_sqrt_ps((sheet[d]/hi(shares[d],1.f)).v))),out.thick);}
    out.thick=sel(out.found&~(out.thick>0.f),lo(most,0.f),out.thick);
    if(const Mask low=out.found&~out.high&((out.thick>0.f)|(out.rain>0.f)))out.dim=mix(r.dim(low,u,v),F(1),sat((high-lid)*1000.f+1.f));   // tops that reach the high deck stand in the open
}
struct Glow {F straight,young,old,sky;};
// The stored sun samples belong to the tile. Read its four enclosing directions at
// the point being lit, not at the eye. A player, a second camera, and the surface
// below therefore see the same continuous lighting. There is no view-keyed cache.
struct SunDirections {F up,elevation;I bearing[2],offsets[4];F weights[4];};
static inline SunDirections sunDirections(V pos,V sun,I turn){
    const V up=norm(pos),side=cross(Sky::axes().pole,up);
    const V east=side*(1.f/sqrtF(hi(1.e-14f,dot(side,side)))),north=cross(up,east);
    const F sunUp=hi(dot(sun,up),0.f);
    // Signed atan2 in eighths of a turn, using the same reduced interval as stand().
    const auto angle=[](F y,F x){
        const F ax=absF(x),ay=absF(y),t=lo(ax,ay)/hi(hi(ax,ay),1.e-14f),q=t*t;
        F a=t*(1.2732106f+q*(-.4235090f+q*(.2464272f+q*(-.1482469f+q*(.0670403f-q*.0149239f)))));
        a=sel(ay>ax,2.f-a,a);a=sel(x<0.f,4.f-a,a);return sel(y<0.f,0.f-a,a);
    };
    const F e=angle(sunUp,sqrtF(hi(0.f,1.f-sunUp*sunUp)))*45.f;
    const F a=angle(dot(sun,north),dot(sun,east))-.5f*toF(turn)+16.f,base=floorF(a),f=a-base;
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
    if constexpr(beam||!wideRay)return native(m);
    if(!(m&(aperture>0.f)))return native(m);
    const F fit=hi(1.f,size*1.4f/pick(s.wide,kind));
    if(!(m&(fit>8.f)))return native(m);
    const F extent=lo(fit,size*absF(upRay)*1.4f/pick(s.step,kind));
    if(!(m&(extent>Projection::nearCells)))return native(m);
    const F amt=mask(aperture*smooth(Projection::nearCells,Projection::farCells,extent),_mm512_cmpneq_epi32_mask(pick(s.columns_.enabled,kind),ivec(0)));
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
    const F part=F(_mm512_getmant_ps(ratio.v,_MM_MANT_NORM_1_2,_MM_MANT_SIGN_zero))-1.f;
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
    static constexpr int limit=8,count=16*limit;
    struct Event {
        F cosine,extra,white,dim,weight,phase;
        Mask ask,high,some;
    } events[limit];
    static constexpr int stopLimit=16;
    struct Stop { I where; F part; Mask active; int event; bool joining; } stops[stopLimit];
    int level=0,used=0,markers=0;
    void stop(I where,F part,Mask active,bool current){
        stops[markers++]={where,part,active,level-1,current};
    }
    alignas(64) float px[count],py[count],pz[count],sx[count],sy[count],sz[count];
    alignas(64) float x[count],y[count],z[count],rad[count],vertical[count],cone[count];
    alignas(64) int kind[count],turn[count];
    inline void add(Mask ask,Mask some,const Here& h,V pos,V sun,F size,F up,F aperture,F lit,F e){
        auto& a=events[level++];a.ask=ask;a.some=some;a.high=h.high;
        if(some){a.weight=lit;a.phase=e;}
        if(!ask)return;
        a.cosine=hi(dot(pos,sun)*.1f,0.f);a.extra=h.extra;a.white=h.white;a.dim=h.dim;
        auto put=[&](float* dest,F in){_mm512_mask_compressstoreu_ps(dest+used,ask,in.v);};
        put(px,pos.x);put(py,pos.y);put(pz,pos.z);put(sx,sun.x);put(sy,sun.y);put(sz,sun.z);
        put(x,h.x);put(y,h.y);put(z,h.z);
        if constexpr(wideRay){put(rad,size);put(vertical,up);put(cone,aperture);}
        _mm512_mask_compressstoreu_epi32(kind+used,ask,h.kind);
        _mm512_mask_compressstoreu_epi32(turn+used,ask,h.turn);
        used+=__builtin_popcount(ask);
    }
    __attribute__((noinline)) void apply(const Sky& s,F* sum,F* prior,Glow& light,bool current,F* rows){
        alignas(64) float straight[count],young[count],old[count],sky[count];
        for(int i=0;i<used;i+=16){
            const Mask active=(1u<<std::min(16,used-i))-1;
            auto read=[&](const float* p){return F(_mm512_maskz_load_ps(active,p+i));};
            const V pos(read(px),read(py),read(pz)),sun(read(sx),read(sy),read(sz));
            const I k=_mm512_maskz_load_epi32(active,kind+i),a=_mm512_maskz_load_epi32(active,turn+i);
            const Glow g=glow<false,wideRay>(s,pos,sun,k,a,read(x),read(y),read(z),active,
                              wideRay?read(rad):F(0),wideRay?read(vertical):F(0),wideRay?read(cone):F(0));
            _mm512_store_ps(straight+i,g.straight.v);_mm512_store_ps(young+i,g.young.v);
            _mm512_store_ps(old+i,g.old.v);_mm512_store_ps(sky+i,g.sky.v);
        }
        int j=0,marker=0;
        for(int i=0;i<level;i++){
            const Event& q=events[i];const Mask ask=q.ask;Glow now=light;
            if(ask){
                auto expand=[&](const float* p){return F(_mm512_maskz_expandloadu_ps(ask,p+j));};
                const Glow g{expand(straight),expand(young),expand(old),expand(sky)};
                j+=__builtin_popcount(ask);
                F direct=sq(sq(sq(lo(1.f,g.straight*1.02f))));
                if(ask&(absF(q.extra)>0.f)){
                    const F pass=daylight::transmission(absF(q.extra));
                    direct=lo(F(1),direct*sel(q.extra>0.f,pass,2.f-pass));
                }
                const F lit=g.old+mask(q.cosine*2.f*q.white*mix(F(1),lo(1.7f,hi(.3f,g.young*3.f)),F(.4f)),q.high);
                const F dim=sel(q.high,1.f,q.dim),most=dim*dim*dim;
                now={sel(ask,direct*most,now.straight),sel(ask,g.young*most,now.young),sel(ask,lit*dim,now.old),sel(ask,g.sky*dim,now.sky)};
            }
            F before[4];for(int a=0;a<4;a++)before[a]=sum[a];
            if(current&&i+1==level)for(int a=0;a<4;a++)prior[a]=sum[a];
            if(q.some){
                const F lit=q.weight,e=q.phase;
                sum[0]=sum[0]+lit*mix(light.straight,now.straight,e);
                sum[1]=sum[1]+lit*mix(light.young,now.young,e);
                sum[2]=sum[2]+lit*mix(light.old,now.old,e);
                sum[3]=sum[3]+lit*mix(light.sky,now.sky,e);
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
        level=used=markers=0;
    }
};
template<bool wideRay>
static void walk(V eye,F eyeHeight,V way,V sun,F width,double time,const F* at,F* rows,int to,F aperture,Mask lanes,F begin){
    const Sky& s=sky();Round round(s,time);constexpr float R=10.f;
    const pelagic::Radial shell(R,_mm512_cvtss_f32(eyeHeight.v),-dot(eye,way));const V foot=eye+way*shell.pivot;const F impact=dot(foot,foot);const float top=sea+s.roof;
    const F crown=shell.root(top,impact),ground=shell.root(sea,impact);F t=hi(F(0),shell.enter(top,crown));const F end=lo(shell.exit(top,crown),sel((ground>0.f)&(shell.pivot>0.f),shell.enter(sea,ground),F(1.e3f)));
    F sum[fields]={F(0),F(0),F(0),F(0),F(1),F(0)};const I lane=_mm512_setr_epi32(0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15);I next=ivec(0);F nextAt=at[0];
    F was=0,wasRain=0,wasAt=t;Glow light{F(0),F(0),F(0),F(0)};Mask live=lanes&(t<end)&(t<at[to])&(impact<sq(F(R+top)));
    Mask ice=0;F veil=0;
    ScatterPool<wideRay> pool;
    const F start=t;
    // In a nearby shell, extending a ray out of clear air as far as
    // the eye avoids moving every integration point by the motion of
    // the shell entry. Farther away only the material gets sampled.
    const F offset=t*(1.f-smooth(.03f,.12f,t));
    const F origin=t-offset;
    const F growth=lo(width*2.4f,.00175f);
    const F spacing=F(100e-6f);
    const F lateral=F(Projection::end*1.6f);
    const F maximum=lo(lateral+hi(F(0),F(Projection::end)-origin*width),(130e-6f+lo(F(425e-6f),origin*width*.90f))/(crown*(1.f/ball)+.012f));
    const F pitch=lo(maximum,spacing+growth*origin);
    // The positions of all integration nodes depend only on an
    // integer index, the eye, the ray and the detector. A dry-space
    // accelerator may omit nodes but never change their coordinates.
    // Grow the step continuously until the ray reaches the
    // resolution of a physical layer. At that point continue on
    // the tangent, preserving spacing and the previous node locations.
    const F rate=hi(F(1.e-10f),growth*.32f);
    // x(i) = i*p/(1-r*i), x'(i) = (p+r*x)^2/p. The tangent at
    // x' = maximum has a closed-form inverse for sparse traversal.
    const F turnDistance=hi(F(0),sqrtF(pitch*maximum)-pitch)/rate;
    const F turnIndex=turnDistance/(pitch+rate*turnDistance);
    const F footprint=smooth(15e-6f,65e-6f,width*start);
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
    constexpr float window=48.f,extra=22.f;
    constexpr float slope=1.f-2.f*extra/window,curve=extra/(window*window);
    const Mask close=start<.003f;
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
        const V pos=eye+way*t;const F height=shell.height(pos,t),up=(t-shell.pivot)/(R+height),size=width*t;
        F following=wideRay?knot(index+1.f):F(0);
        Here h;
        find<wideRay>(s,round,pos,height,up,way,size,live,h,aperture,t-wasAt,following-t);
        Mask cloud=h.found&((h.thick>0.f)|(h.rain>0.f));
        ice=(cloud&h.high)|(~cloud&ice);
        // An empty brick and a stored negative amplitude are both
        // clear air. Neither encodes the distance to the last cloud.
        // Integrate the linear extinction between consecutive nodes.
        // That also gives the light weights below their same measure.
        const F ds=t-wasAt,A=was,B=hi(mask(h.thick,h.found),0.f),wet=mask(h.rain,h.found);
        const F depth=.5f*(A*A+B*B);
        const F loss=(depth+.5f*(wet*wet+wasRain*wasRain))*ds;const Mask some=live&(loss>1.e-7f);
        F old[fields];old[4]=sum[4];old[5]=sum[5];
        F lit(0),e(0);
        if(some){
            const F took=mask(sum[4]*(1.f-daylight::transmission(loss)),some),a=A*A+wasRain*wasRain,b=B*B+wet*wet;
            e=b/hi(1.e-9f,a+b);
            lit=took*(1.f+mask(veil*.8f/hi(.02f,1.f-veil)*sat((1.f-veil)*12.f-.1f),~ice));veil=veil+mask(took,ice);
            sum[4]=sum[4]-took;sum[5]=sum[5]+took*(wasAt+.5f*ds);
        }
        const bool current=cloud||some;
        if(current)pool.add(cloud,some,h,pos,sun,size,up,aperture,lit,e);
        if(pool.level==pool.limit)pool.apply(s,sum,old,light,current,rows);
        for(Mask due;(due=live&~(nextAt>t)&_mm512_cmple_epi32_mask(next,ivec(to)));){
            if(pool.markers==pool.stopLimit)pool.apply(s,sum,old,light,current,rows);
            const F x=sat((nextAt-wasAt)/hi(ds,1.e-9f));const I base=addi(muli(next,16*fields),lane);
            if(pool.level)pool.stop(base,x,due,current);
            else for(int k=0;k<4;k++){
                const F answer=current?mix(old[k],sum[k],x):sum[k];
                _mm512_mask_i32scatter_ps(rows,due,addi(base,ivec(16*k)),answer.v,4);
            }
            for(int k=4;k<fields;k++)_mm512_mask_i32scatter_ps(rows,due,addi(base,ivec(16*k)),mix(old[k],sum[k],x).v,4);
            next=_mm512_mask_add_epi32(next,due,next,ivec(1));
            nextAt=sel(due,F(_mm512_i32gather_ps(addi(_mm512_slli_epi32(_mm512_min_epi32(next,ivec(to)),4),lane),reinterpret_cast<const float*>(at),4)),nextAt);
        }
        was=sel(live,B,was);wasRain=sel(live,wet,wasRain);wasAt=sel(live,t,wasAt);
        // Interpolate the last stop on the same step as any earlier stop. Clamping
        // the step to the last requested row made a shared ray depend on request order.
        const Mask on=live&(t<end)&(sum[4]>.008f)&_mm512_cmple_epi32_mask(next,ivec(to));
        F cursor=index;
        const Mask vacant=on&~h.found&(h.free>pitch);
        if(vacant){
            const F limit=lo(end,t+h.free);
            // A covered interval can straddle the first occupied
            // face. Always evaluate the centre on the near side.
            const F last=hi(index,indexAt(limit)-(wideRay?mask(F(1),aperture>0.f):F(0)));
            // Roundoff in the inverse may overstate the safe index by
            // one. Test the forward function before accepting the jump.
            const F step=knot(last);
            const Mask safe=vacant&~(step>limit);
            wasAt=sel(safe,step,wasAt);
            cursor=sel(safe,last,cursor);
            if constexpr(wideRay)following=sel(safe,knot(last+1.f),following);
        }
        index=sel(on,cursor+1.f,index);
        t=sel(on,wideRay?following:knot(index),t);live=on;
    }
    if(pool.level)pool.apply(s,sum,nullptr,light,false,rows);
    const int first=_mm512_reduce_min_epi32(next),last=_mm512_reduce_max_epi32(next);
    for(int i=first;i<last;i++){
        const Mask due=_mm512_cmple_epi32_mask(next,ivec(i));
        for(int k=0;k<fields;k++)_mm512_mask_store_ps(rows+i*fields+k,due,sum[k].v);
    }
    for(int i=last;i<=to;i++)for(int k=0;k<fields;k++)rows[i*fields+k]=sum[k];
}
static void bundle(V eye,F eyeHeight,V way,V sun,F width,double time,const F* at,F* rows,int to,Mask live,F begin){
    // The physical beam at the near edge of the cloud shell is the
    // smallest sample this ray needs. Decide once, before the march.
    const pelagic::Radial shell(10.f,_mm512_cvtss_f32(eyeHeight.v),-dot(eye,way));
    const V foot=eye+way*shell.pivot;
    const F impact=dot(foot,foot);
    const F front=shell.enter(Projection::layerTop,shell.root(Projection::layerTop,impact));
    const F cone=width*hi(0.f,front);
    const F aperture=smooth(Projection::startBlend,Projection::endBlend,cone);
    if(any(cone>15e-6f))walk<true>(eye,eyeHeight,way,sun,width,time,at,rows,to,aperture,live,begin);
    else walk<false>(eye,eyeHeight,way,sun,width,time,at,rows,to,F(0),live,begin);
}
void look(V eye,F eyeHeight,V way,V sun,F width,double time,const F* at,F* rows,int to,F begin){
    // The sea horizon cuts the projected footprint into a near path
    // ending at water and a sky path through the far atmosphere. Both
    // follow the actual volume, with their own geometric endpoints.
    const float h=_mm512_cvtss_f32(eyeHeight.v);
    const F pivot=0.f-dot(eye,way);
    const F margin=sqrtF(F(std::max(0.f,(h-sea)*(20.f+h+sea))))-pivot;
    const F diameter=width*ball;
    const Mask across=h>=sea?(absF(margin)<diameter*.5f):Mask(0);
    if(!across){bundle(eye,eyeHeight,way,sun,width,time,at,rows,to,0xffff,begin);return;}
    const F skyShare=mask(sat(.5f+margin/hi(1.e-12f,diameter)),across);
    const V up=norm(eye+way*pivot);
    const V outer=sel(across,norm(way+up*(width*.5f*(1.f-skyShare))),way);
    const V inner=sel(across,norm(way-up*(width*.5f*skyShare)),way);
    bundle(eye,eyeHeight,outer,sun,width,time,at,rows,to,0xffff,begin);
    constexpr int reserve=airbank::cloudRows+1;
    alignas(64) F storage[reserve*fields];
    std::vector<F> extended;
    if(to>=reserve)extended.resize(size_t(to+1)*fields);
    F* low=to<reserve?storage:extended.data();
    bundle(eye,eyeHeight,inner,sun,width,time,at,low,to,across,begin);
    for(int j=0;j<(to+1)*fields;j++){
        rows[j]=sel(across,mix(low[j],rows[j],skyShare),rows[j]);
    }
}
// A stored sun direction reaches a different point at the cloud base.
// Align each of the four beams at the vertical centroid of extinction
// before averaging. A missing cloud cannot cut a square out of another's
// shadow, and the same column owns both the light and its support.
static inline F beamThrough(const Sky& s,V at,V sun,const Round::Held& q,F x,F y,F z,Mask under){
    const auto rays=sunDirections(at,sun,q.turn);
    const I kind=q.kind,N=pick(s.N,kind),M=pick(s.M,kind),wrap=addi(N,ivec(-1)),start=pick(s.light,kind);
    const F Z=lo(hi(z*.25f-.5f,0.f),toF(M)-1.001f),fz=floorF(Z),w=Z-fz;
    const I plane=_mm512_mullo_epi32(N,N),first=_mm512_mullo_epi32(toI(fz),plane);
    const F above=hi(0.f,pick(s.massCentre,kind)+pick(s.inside,kind)-z);
    const F lift=above*pick(s.step,kind)/hi(pick(s.wide,kind),1.e-6f)*.25f;
    // The azimuths are eighths of a turn. Slopes are cotangents of the
    // elevations in SkyTile::sun (zenith, 50, 22 and 6 degrees).
    alignas(64) static constexpr float east[16]={1,.7071067812f,0,-.7071067812f,-1,-.7071067812f,0,.7071067812f};
    alignas(64) static constexpr float north[16]={0,.7071067812f,1,.7071067812f,0,-.7071067812f,-1,-.7071067812f};
    const F e=rays.elevation;
    const F nearSlope=sel(e>50.f,F(0),sel(e>22.f,F(.8390996312f),F(2.475086853f)));
    const F farSlope=sel(e>50.f,F(.8390996312f),sel(e>22.f,F(2.475086853f),F(9.514364454f)));
    F pass=0;
    for(int j=0;j<4;j++){
        const I bearing=rays.bearing[j&1];
        const F d=lift*(j&2?farSlope:nearSlope);
        const F X=x*.25f-.5f-d*pick(east,bearing),Y=y*.25f-.5f-d*pick(north,bearing);
        const F fx=floorF(X),fy=floorF(Y),u=X-fx,v=Y-fy;
        const I x0=band(toI(fx),wrap),x1=band(toI(fx+1.f),wrap);
        const I y0=_mm512_mullo_epi32(band(toI(fy),wrap),N),y1=_mm512_mullo_epi32(band(toI(fy+1.f),wrap),N);
        const I origin=addi(addi(start,rays.offsets[j]),muli(addi(first,addi(x0,y0)),77));
        const F lost=shadowLoss(s.data,origin,_mm512_sub_epi32(x1,x0),_mm512_sub_epi32(y1,y0),plane,u,v,w,under);
        pass=pass+rays.weights[j]*sat(1.f-lost);
    }
    return pass;
}
F shade(V /*eye*/,V pos,F height,V sun,double time){
    const Sky& s=sky();Round round(s,time);
    const F mu=hi(dot(pos,sun)*.1f,.04f);
    F u,v;stand(s,round,pos,0xffff,u,v);
    // Interpolate the receiving area's cloud height across the same
    // footprint as find(). Choosing one corner moves a shadow abruptly
    // whenever that corner changes, even far inside the new cell.
    const F a=sat(.5f+(u-.5f)*(.5f/widest)),b=sat(.5f+(v-.5f)*(.5f/widest));
    F centre[2]={F(0),F(0)};
    for(int k=0;k<4;k++){
        const F weight=(k&1?a:1.f-a)*(k&2?b:1.f-b);
        const Mask live=weight>0.f;if(!live)continue;
        for(int deck=0;deck<2;deck++){
            const auto& q=round.at(deck,k,live);
            const F rise=mask(pick(s.massCentre,q.kind)/hi(F(1),q.q[14]),q.there);
            centre[deck]=centre[deck]+weight*(q.q[13]+rise);
        }
    }
    F left=1;
    for(int deck=0;deck<2;deck++){
        const V at=pos+sun*(hi(0.f,centre[deck]+sea-height)/mu);
        stand(s,round,at,0xffff,u,v);
        F best=1,taken=0,shares=0;
        for(int k=0;k<4;k++){
            const F dx=absF(u-float(k&1)),dy=absF(v-float(k>>1)),off=hi(dx,dy)-.5f;
            const Mask by=off<widest;if(!by)continue;
            const auto& q=round.at(deck,k,by);
            const Mask sheet=~(pick(s.soft,q.kind)<widest);
            const Mask duplicate=q.duplicate(k,u,v);
            const Mask in=by&q.there&(off<pick(s.fade,q.kind))&(~duplicate|sheet);
            if(!in)continue;
            const F z=pick(s.inside,q.kind)+hi(0.f,height-sea-q.q[13])*q.q[14];
            const Mask under=in&(z<toF(pick(s.m,q.kind)));if(!under)continue;
            const V rel=at-V(q.q[0],q.q[1],q.q[2]);
            const F x=dot(rel,V(q.q[3],q.q[4],q.q[5]))+q.q[6]+q.q[8]*round.since;
            const F y=dot(rel,q.side)+q.q[7]+q.q[9]*round.since;
            const F stay=gone<true>(s,round,deck,k,x,y,u,v,off,under);
            const F clear=sat(1.f+.5f*(z-4.f*toF(pick(s.M,q.kind))));
            // Clear gaps still own their share of a sheet. Skip only
            // the volume lookup when its interpolation weight is zero.
            const Mask shaded=under&(stay>0.f)&(clear<1.f);
            F flux=1;
            if(shaded)flux=mix(mix(F(1),beamThrough(s,at,sun,q,x,y,z,shaded),stay),F(1),clear);
            if(deck){
                // Ice changes extinction by the square of the amplitude
                // used in find(). Apply it in optical depth.
                F much,light;round.veil(under,u,v,mu,much,light);
                flux=daylight::transmission(hi(0.f,0.f-ln(hi(flux,1.e-24f)))*(much*much));
            }
            best=sel(under&~sheet,lo(best,flux),best);
            if(under&sheet){
                // A wide sheet may occupy three of the four weather
                // corners. Weight each corner once, with clear gaps.
                const F ax=sat(.5f-(dx-.5f)*(.5f/widest)),ay=sat(.5f-(dy-.5f)*(.5f/widest));
                const F weight=mask(ax*ay,Mask(under&sheet));
                shares=shares+weight;
                taken=taken+weight*(1.f-flux);
            }
        }
        left=left*lo(best,1.f-taken/hi(F(1),shares));
    }
    return left;
}
F falls(V n,F height,double time){
    const Sky& s=sky();Round round(s,time);Here h;find(s,round,norm(n)*(10.f+height),height,F(1),n,F(6.e-5f),Mask(0xffff),h);
    // Marshall and Palmer: R mm an hour take .74 x .00018 R^.63 of the light in each metre, as in rain-profile.hpp.
    const F loss=mask(h.rain,h.found);alignas(64) float v[16];_mm512_store_ps(v,(loss*loss*1.e-6f).v);for(float& x:v)x=x>1.e-7f?std::min(150.f,std::pow(x/(.74f*.00018233f),1.5873f)):0.f;return F(_mm512_load_ps(v));
}
}
