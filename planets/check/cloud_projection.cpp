// Check the projected reader against the original packed sky, independent of flight paths.
#include <array>
#include <cstring>
#include <algorithm>
#include <cstdio>
#include "core.h"
#include "simd.hpp"
#include "daylight.hpp"
#include <atomic>
#include <memory>
#include <mutex>
#include <sched.h>
#include <stdexcept>
#include <string>
#include <vector>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
namespace peri {
#include "airbank.hpp"
#include "near-sky.hpp"
namespace pelagic {
#include "radial.hpp"
}
// Use a fixed atmosphere to compare the same material at all scales.
namespace nearsky { inline void condensed(I,double,F& low,F& high){low=high=F(1.f);} }
#include "near-sky-read.hpp"
}
using namespace peri;
// Sum the unfiltered column transmission independently in double precision.
// Include transparent patches, wind wrapping, detached clouds, ice and rain.
static bool proveRank(const nearsky::Sky& s) {
    constexpr int stride=nearsky::Projection::depth;
    const auto& maps=s.columns_;
    std::printf("Ranked extinction maps %.3f MiB\n",maps.sigma.size()*4/(1024.*1024.));
    std::printf("Solar %.3f MiB, total live + capacity %.3f + %.3f MiB\n",s.sunlight_.bytes.size()/(1024.*1024.),(s.sunlight_.bytes.size()+maps.sigma.size()*4)/(1024.*1024.),(s.sunlight_.bytes.capacity()+maps.sigma.capacity()*4)/(1024.*1024.));
    unsigned iceKinds=0;
    for(int y=0;y<s.head.weather;y++)for(int x=0;x<s.head.weather;x++)for(int f=0;f<6;f++)iceKinds|=1u<<(s.place(f,x,y).kind>>4);
    int bad=0,trials=0,columns=0,transitions=0;
    double maxError=0,maxChange=0;
    for(int k=0;k<s.head.kinds;k++){
        if(!maps.enabled[k])continue;
        const auto& q=s.head.kind[k];
        const int W=q.n;
        const bool ice=(iceKinds>>k)&1;
        const auto* bricks=(const int32_t*)(s.data+q.bricks[0]);
        const auto* raw=(const int8_t*)(s.data+q.cells[0]);
        const auto* ranks=s.data+q.columns;
        auto cloud=[&](int x,int y,int z,double rank){
            const int id=bricks[(z/8*(W/8)+y/8)*(W/8)+x/8];
            if(id<0)return 0.;
            const int off=id*1458+2*((z%8*9+y%8)*9+x%8);
            const int signedValue=raw[off];
            if(signedValue<=-26&&raw[off+1]<=0)return 0.;
            const double t=std::max(0.,signedValue-rank),density=t+16*std::clamp(t*.25,0.,1.);
            const double rain=raw[off+1]*.1*std::clamp(1.-rank/90.,0.,1.);
            return (density*density*(q.cover>=1.f?std::min(t*.05,1.):1.)+rain*rain)*q.most*q.step/(127.*127.);
        };
        auto rankLoss=[&](int x,int y,double rank){
            const double a=1.-rank;
            if(a<=0.)return 24*a;
            if(ice)return 128*a*a;
            const double u=(x+.5)/4.-.5,v=(y+.5)/4.-.5;
            const int ix=int(std::floor(u)),iy=int(std::floor(v));
            double value=0;
            for(int j=iy;j<=iy+1;j++)for(int i=ix;i<=ix+1;i++){
                const int a=4*((j&(q.N-1))*q.N+(i&(q.N-1)))+2;
                const double onset=ranks[a]/255.+.06;
                const double v0=std::clamp((rank-.94)/.06,0.,1.);
                const double threshold=onset-std::max(0.,onset-1.)*(v0*v0*(3.-2.*v0));
                value+=(1.-std::abs(i-u))*(1.-std::abs(j-v))*std::max(0.,threshold-rank)*700;
            }
            return value;
        };
        double own=0;
        for(int octave=0;octave<=maps.last[k];octave++){
            const int side=nearsky::Projection::width<<octave;
            const int levels=maps.layers[k];
            for(int bin:{0,11,45,65,84,119,127,128,130,135,144}){
                const double rank=bin<128?2.*bin/255.:1.+(bin-128)/16.;
                const int samples=std::min(5,std::max(1,512*512/(side*side*20)));
                for(int test=0;test<samples;test++){
                    const int x0=((k*137+bin*13+test*11+octave*3)%(W/side))*side;
                    const int y0=((k*59+bin*3+test*13+octave*5)%(W/side))*side;
                    std::vector<double> truth(levels);
                    for(int y=y0;y<y0+side;y++)for(int x=x0;x<x0+side;x++){
                        double sum=0;
                        const double minus=rankLoss(x,y,rank);
                        for(int z=q.m-1;z>=0;z--){
                            sum+=cloud(x,y,z,minus);
                            if(z%stride==0)truth[z/stride]+=std::exp(-sum);
                        }
                        columns++;
                    }
                    double back=1.;
                    for(int j=levels-1;j>=0;j--){
                        const auto query=[&](float size,float r){
                            return nearsky::projected(s,ivec(k),F(x0+.5f*side),F(y0+.5f*side),F((j+.5f)*stride),F(r),F(size),0xffff).v[0];};
                        const double t=query(float(side),float(rank));
                        const double dt=q.step*std::min(stride,q.m-j*stride)*1.e-6;
                        back*=std::exp(-t*dt);
                        const double error=std::abs(back-truth[j]/(side*side));
                        own=std::max(own,error); maxError=std::max(maxError,error);
                        trials++;bad+=!(error<1.e-4);
                        const double a=query(std::nextafter(float(side),0.f),float(rank));
                        const double b=query(std::nextafter(float(side),1.e10f),float(rank));
                        const double c=query(float(side),std::nextafter(float(rank),0.f));
                        const double d=query(float(side),std::nextafter(float(rank),3.f));
                        const double change=std::max(std::abs(std::exp(-a*dt)-std::exp(-b*dt)),std::abs(std::exp(-c*dt)-std::exp(-d*dt)));
                        maxChange=std::max(maxChange,change);
                        transitions+=2;
                        bad+=!(change<5.e-5);
                    }
                }
            }
        }
        std::printf("Kind %d maximum vertical transmission disagreement %.9g\n",k,own);
        // The stored knots are exact to float error. Once the live rank
        // lies between them, measure the interpolation error separately
        // against the same fine volumes with that fractional rank.
        uint32_t seed=542139+uint32_t(k);
        auto rnd=[&](){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;};
        double square=0,mean=0;
        std::vector<double> differences;
        constexpr int samples=1600;
        for(int t=0;t<samples;t++){
            const int side=std::min(q.n,16<<(t%3));
            const int x0=(rnd()%(W/side))*side,y0=(rnd()%(W/side))*side;
            const int index=rnd()%255;
            const double b=(rnd()&65535)/65536.;
            const double rank=ice&&t%2?(rnd()&65535)/32768.:
                ((1.-b)*q.need[index]+b*q.need[index+1])*2/255.;
            double original=0.;
            for(int y=y0;y<y0+side;y++)for(int x=x0;x<x0+side;x++){
                const double minus=rankLoss(x,y,rank);
                double tau=0.;
                for(int z=0;z<q.m;z++)tau+=cloud(x,y,z,minus);
                original+=std::exp(-tau);
            }
            double tau=0.;
            for(int j=maps.layers[k]-1;j>=0;j--){
                const F extinction=nearsky::projected(s,ivec(k),F(x0+.5f*side),F(y0+.5f*side),F((j+.5f)*stride),F(float(rank)),F(float(side)),0xffff);
                tau+=extinction.v[0]*q.step*std::min(stride,q.m-j*stride)*1.e-6;
            }
            const double delta=std::exp(-tau)-original/(side*side);
            bad+=!std::isfinite(delta);mean+=delta;square+=delta*delta;
            differences.push_back(std::abs(delta));
        }
        std::sort(differences.begin(),differences.end());
        std::printf("Kind %d, %d fractional ranks, bias %+.8f RMS %.8f p99 %.8f abs max %.8f\n",
            k,samples,mean/samples,std::sqrt(square/samples),differences[samples*99/100],differences.back());
    }
    std::printf("Checked %d fine columns, %d slab integrals and %d rank/mip transitions. Max error %.9g, max jump %.9g, bad %d\n",columns,trials,transitions,maxError,maxChange,bad);
    return bad==0&&trials>0;
}

// 77 original light channels sampled trilinearly at each fine voxel.
// This implementation walks down complete columns in double precision.
// It does not share the production brick loops, slab stencil or mip reductions.
static bool proveSun(const nearsky::Sky& s){
    constexpr int depth=nearsky::Projection::depth;
    int seen=0,bad=0,maximum=0,alphaChecks=0,alphaErrors=0;
    for(int k=0;k<s.head.kinds;k++){
        if(!s.columns_.enabled[k])continue;
        const auto& q=s.head.kind[k];
        const auto* bricks=reinterpret_cast<const int32_t*>(s.data+q.bricks[0]);
        const auto* fine=reinterpret_cast<const int8_t*>(s.data+q.cells[0]);
        const auto* input=s.data+q.light;
        const double unit=double(q.most)*q.step/(127.*127.);
        const int D=(q.m+depth-1)/depth;
        for(int octave=0;octave<=std::min(2,s.sunlight_.last[k]);octave++){
            const int width=nearsky::Projection::width<<octave;
            const int W=q.n/width;
            const auto* reduced=s.sunlight_.bytes.data()+s.sunlight_.start[8*k+octave];
            const int samples=std::min(W*W,24>>(2*octave));
            for(int t=0;t<samples;t++){
                const int p=(k*91+t*157+octave*41)%(W*W);
                std::vector<std::array<double,78>> data(D);
                for(int y=(p/W)*width;y<((p/W)+1)*width;y++)for(int x=(p%W)*width;x<((p%W)+1)*width;x++){
                    double pass=1.;
                    for(int z=q.m-1;z>=0;z--){
                        const int id=bricks[(z/8*(q.n/8)+y/8)*(q.n/8)+x/8];
                        if(id<0)continue;
                        const auto* raw=fine+1458*id+2*((z%8*9+y%8)*9+x%8);
                        const double v=std::max(0,int(raw[0]));
                        const double cloud=v+16*std::min(1.,v*.25),rain=raw[1]*.1;
                        const double share=q.cover>=1.f?std::min(1.,v*.05):1.;
                        const double lost=pass*(-std::expm1(-unit*(cloud*cloud*share+rain*rain)));
                        pass-=lost;
                        if(lost<=0)continue;
                        auto& row=data[z/depth];
                        row[77]+=lost;
                        const double u=(x+.5)/4.-.5,vv=(y+.5)/4.-.5,w=(z+.5)/4.-.5;
                        const int X=int(std::floor(u)),Y=int(std::floor(vv)),Z=int(std::floor(w));
                        for(int i=X;i<=X+1;i++)for(int j=Y;j<=Y+1;j++)for(int h=Z;h<=Z+1;h++){
                            const double f=lost*(1.-std::abs(i-u))*(1.-std::abs(j-vv))*(1.-std::abs(h-w));
                            const auto* light=input+77*((std::clamp(h,0,q.M-1)*q.N+(j&(q.N-1)))*q.N+(i&(q.N-1)));
                            for(int c=0;c<77;c++){
                                double photon=light[c];
                                if(c<75&&c%3==0)photon+=(255.-photon)*std::clamp(1.+.5*(z+.5-q.m),0.,1.);
                                row[c]+=f*photon;
                            }
                        }
                    }
                }
                for(int z=0;z<D;z++){
                    const auto* out=reduced+nearsky::Sunlight::stride*(z*W*W+p);
                    const double mass=data[z][77];
                    const int alpha=out[77]+256*out[78];
                    const int target=mass>0?std::max(1,int(std::lround(65535.*mass/(width*width)))):0;
                    alphaChecks++;
                    alphaErrors+=std::abs(alpha-target)>1;
                    if(target<=1)continue;
                    for(int c=0;c<77;c++){
                        double expect=data[z][c]/mass;
                        const int err=std::abs(int(std::lround(expect))-int(out[c]));
                        maximum=std::max(maximum,err);bad+=err>1;seen++;
                    }
                }
            }
        }
    }
    std::printf("Solar reduction %d channel checks, maximum %d code units, %d wrong. %d opacity checks, %d wrong.\n",seen,maximum,bad,alphaChecks,alphaErrors);
    return seen&&bad==0&&alphaErrors==0;
}

// A material lookup must not depend on other lanes, including packets with
// a different weather type in every lane and packets containing one valid ray.
static bool provePackets(const nearsky::Sky& s){
    std::vector<int> kinds;
    for(int i=0;i<s.head.kinds;i++)if(s.columns_.enabled[i])kinds.push_back(i);
    if(kinds.empty())return false;
    int bad=0,trials=0;
    for(int n=0;n<256;n++){
        alignas(64) int kind[16];F x,y,z,c,size;
        for(int i=0;i<16;i++){
            const int k=kinds[(n*5+i)%kinds.size()];
            kind[i]=k;
            x.v[i]=float(37*n-129*i)+.121f;
            y.v[i]=float(97*i-113*n)+.557f;
            z.v[i]=float((11*n+3*i)%s.head.kind[k].m)+.36f;
            c.v[i]=((i*73+n*23)&255)*(2.f/255.f);
            size.v[i]=float((13*i+49*n)%1137)+.925f;
        }
        const I all=_mm512_load_si512(kind);
        F expected=nearsky::projected(s,all,x,y,z,c,size,0xffff);
        for(int i=0;i<16;i++){
            F value=nearsky::projected(s,all,x,y,z,c,size,Mask(1u<<i));
            bad+=!std::isfinite(value.v[i])||value.v[i]!=expected.v[i];
            trials++;
        }
    }
    std::printf("Packet independence %d lanes checked, %d different\n",trials,bad);
    return !bad;
}

static bool proveLightPackets(const nearsky::Sky& s){
    std::vector<int> kinds;
    for(int i=0;i<s.head.kinds;i++)if(s.columns_.enabled[i])kinds.push_back(i);
    if(kinds.empty())return false;
    int bad=0,trials=0;
    float worst=0;
    for(int n=0;n<512;n++){
        const V p=norm(V(.21f,1.f,-.35f))*(10.f+.00779f);
        const V sun=norm(V(float((n%7)-3),F(6.f),float((n%9)-4)));
        alignas(64) int kind[16],turn[16];
        F x,y,z,size,dotUp,cone;
        for(int i=0;i<16;i++){
            const int k=kinds[(n*5+i)%kinds.size()];
            kind[i]=k;turn[i]=(i+n)&15;
            x.v[i]=float(37*n-129*i)+.121f;
            y.v[i]=float(97*i-113*n)+.557f;
            z.v[i]=((n%3)==0?s.head.kind[k].m-1:((11*n+3*i)%s.head.kind[k].m))+.36f;
            size.v[i]=float((13*i+49*n)%1137)*.00001f;
            dotUp.v[i]=float((73*i+3*n)%64)*.015625f;
            cone.v[i]=std::clamp(float(i-3)*.125f,0.f,1.f);
        }
        auto ray=[&](Mask live){
            return nearsky::glow<false,true>(s,p,sun,_mm512_load_si512(kind),_mm512_load_si512(turn),x,y,z,live,size,dotUp,cone);
        };
        auto full=ray(0xffff);
        for(int i=0;i<16;i++){
            auto one=ray(Mask(1u<<i));
            auto check=[&](F a,F b){
                bad+=!std::isfinite(a.v[i])||a.v[i]!=b.v[i];trials++;
                worst=std::max(worst,std::abs(a.v[i]-b.v[i]));
            };
            check(full.straight,one.straight);check(full.young,one.young);
            check(full.old,one.old);check(full.sky,one.sky);
        }
    }
    std::printf("Light packet independence %d channels checked, %d changed, maximum %.8g.\n",trials,bad,worst);
    return bad==0;
}

// Sweep the two signed codes independently, including clear air, rain
// and the old failure where an infinitesimal wet neighbour erased all
// of one level's dry margin. Check the actual vector path at both ends.
static bool proveScale(){
    using namespace nearsky;
    alignas(64) float lanes[16],got[16];
    const float near=std::nextafter(1.f,2.f)-1.f;
    const float fractions[]={0.f,near,.00390625f,.0625f,.2f,.5f,.8f,.9375f,.99609375f,1.f-near,1.f};
    int bad=0,trials=0;
    double worst=0,limit=0;
    for(int a=-128;a<=127;a++)for(int j=-128;j<=127;j+=16){
        for(int i=0;i<16;++i)lanes[i]=float(j+i);
        const F b(_mm512_load_ps(lanes));
        for(float t:fractions){
            _mm512_store_ps(got,mixColumn(F(float(a)),b,F(t)).v);
            for(int i=0;i<16;++i){
                const int v=j+i;
                const auto power=[](int code){return double(std::max(code,0)*std::max(code,0));};
                const double dry=(1.-t)*std::min(a,0)+double(t)*std::min(v,0);
                const double want=std::sqrt((1.-t)*power(a)+double(t)*power(v))+dry;
                const double err=std::abs(got[i]-want);
                worst=std::max(worst,err);
                bool ok=std::isfinite(got[i])&&err<.00015;
                if(t==0||t==1)ok&=got[i]==(t?float(v):float(a));
                if(t==near||t==1.f-near){
                    const double diff=std::abs(got[i]-(t<.5f?a:v));
                    limit=std::max(limit,diff);
                    // The largest possible change of the square root is
                    // bounded by 128 sqrt(epsilon), plus the dry term.
                    ok&=diff<=128.*(std::sqrt(double(near))+near)+.0001;
                }
                bad+=!ok;++trials;
            }
        }
    }
    std::printf("Scale checks %d, largest error %.9g, endpoint change %.9g density codes, bad %d\n",trials,worst,limit,bad);
    return bad==0;
}

int main(){
    if(!nearsky::there()){std::fprintf(stderr,"Set PERI_NEAR_SKY to a packed cloud atlas.\n");return 2;}
    const auto& volume=nearsky::sky();
    bool ok=proveScale();
    ok=proveRank(volume)&&ok;
    ok=proveSun(volume)&&ok;
    ok=provePackets(volume)&&ok;
    ok=proveLightPackets(volume)&&ok;
    return ok?0:1;
}
