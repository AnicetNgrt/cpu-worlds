// Each block of the shared cloud field can be requested by different tiles in any order.
// Extending a block must preserve all previously visible rows, down to the last bit.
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
// Hold the weather fixed so that only the length of the requested walk changes.
namespace nearsky { inline void condensed(I,double,F& low,F& high){low=high=F(1.f);} }
#include "near-sky-read.hpp"
#include "near-sky-transfer.hpp"
}
using namespace peri;
// Two equal-area patches. The opaque columns overlap in the first patch
// and alternate in the second. Averaging the slabs before stacking would
// incorrectly make both patches transmit the same light.
static bool projectedColumns(){
    nearsky::Kind k{};
    k.n=32;k.m=5;k.levels=3;k.most=.04f;k.step=32.f;
    constexpr int bricks=16+4+1,perBrick=9*9*9*2;
    std::vector<int32_t> backing(bricks+(bricks*perBrick+3)/4);
    auto* data=reinterpret_cast<uint8_t*>(backing.data());
    int first=0;
    for(int l=0;l<3;l++){
        const int length=(4>>l)*(4>>l);
        k.bricks[l]=4*first;k.cells[l]=4*bricks+perBrick*first;
        for(int i=0;i<length;i++){
            backing[first+i]=i;
            auto* p=data+k.cells[l]+i*perBrick;
            for(int z=0;z<9;z++)for(int y=0;y<9;y++)for(int x=0;x<9;x++){
                const bool dark=(x%2==0)^(x>=4&&z>=2&&z<4);
                *p++=l?1:(dark?80:0);
                *p++=17;
            }
        }
        first+=length;
    }
    nearsky::Sky::filter(k,data);
    const double unit=double(k.most)*k.step/(127.*127.),tau=unit*(80.+16.)*(80.+16.);
    auto stored=[&](double transmission,int height){
        const double d=std::sqrt(-std::log(transmission)/(unit*height));
        return int((d>=20.?d-16.:.2*d)+.5);
    };
    const auto* p=data+k.cells[2];
    const int aligned=stored((1.+std::exp(-4.*tau))*.5,4);
    const int alternate=stored(std::exp(-2.*tau),4);
    const int last=stored((1.+std::exp(-tau))*.5,1);
    // The final slab has just one real voxel. The periodic border copies
    // column zero, and the original rain byte stays intact.
    return p[0]==aligned&&p[2]==alternate&&p[2*81]==last&&p[2*8]==p[0]&&p[1]==17;
}
static bool continuousCover(){
    const float lower=std::nextafter(1.f,0.f),upper=std::nextafter(1.f,2.f);
    for(int k=0;k<256;k+=16){
        F rank;
        for(int i=0;i<16;i++)rank.v[i]=float(k+i);
        const F left=nearsky::rankLoss(rank,lower),full=nearsky::rankLoss(rank,1.f);
        const F right=nearsky::rankLoss(rank,upper);
        for(int i=0;i<16;i++)
            if(!(left.v[i]>=0.f && left.v[i]<.0001f && full.v[i]==0.f &&
                 right.v[i]<=0.f && right.v[i]>-.0001f))return false;
        F previous=nearsky::rankLoss(rank,0.f);
        for(int j=1;j<=8192;j++){
            float c=j/4096.f;
            F value=nearsky::rankLoss(rank,c);
            for(int i=0;i<16;i++){
                if(!(value.v[i]<=previous.v[i] && value.v[i]>=-24.f))return false;
                if(c<1.f && (c<=.94f || k+i<=239)){
                    const float cut=float(k+i)*(1/255.f)+.06f;
                    if(value.v[i]!=std::max(0.f,cut-c)*700.f)return false;
                }
            }
            previous=value;
        }
    }
    return true;
}
// The forecast and the volume packer can be built separately. Check every
// occupied slot before a renderer can receive a new weather map.
static bool supportedVolumes(const nearsky::Sky& s){
    int used[16]={};
    const int n=s.head.weather;
    for(int f=0;f<6;f++)for(int y=0;y<n;y++)for(int x=0;x<n;x++){
        const auto& p=s.place(f,x,y);
        used[p.kind&15]++;
        used[p.kind>>4]++;
    }
    for(int k=0;k<15;k++)if(used[k]){
        const auto& v=s.head.kind[k];
        if(!v.n || (v.n&(v.n-1)) || v.m<8 || v.m!=4*v.M || v.n!=4*v.N ||
           v.span<1 || n%v.span || v.levels<1 || v.levels>6 ||
           (v.n>>(v.levels-1))<8 || !(v.wide>0 && v.step>0 && v.most>0)){
            std::fprintf(stderr,"invalid cloud volume %d used by %d forecast cells\n",k,used[k]);
            return false;
        }
        std::printf("kind %d used by %d cells, %d levels\n",k,used[k],v.levels);
    }
    return true;
}
// Walk by tile, not by centre. Isolated storm cells along the first row
// and column used to fall outside the height calculation for the tile.
static bool supportedBases(const nearsky::Sky& s){
    const int n=s.head.weather;
    int total=0,isolated=0,bad=0;
    for(int k=0;k<15;k++){
        const auto& t=s.head.kind[k];
        const int span=t.span;
        if(!t.n||span<2)continue;
        for(int f=0;f<6;f++)for(int y=0;y<n;y+=span)for(int x=0;x<n;x+=span){
            for(int d=0;d<2;d++){
                int count=0,height=0,stretch=0;
                for(int v=0;v<span;v++)for(int u=0;u<span;u++){
                    const auto& p=s.place(f,x+u,y+v);
                    if((d?p.kind>>4:p.kind&15)!=k)continue;
                    count++;
                    height+=d?2*p.highBase:p.base;
                    stretch+=d?64:p.stretch;
                }
                if(!count)continue;
                total++;isolated+=count==1;
                nearsky::Piece q{};
                s.profile(q,f,d,k,x+span/2,y+span/2,span);
                const double base=std::max(40.,40.*height/count);
                const double rise=1.e6*64.*count/(t.step*stretch);
                bad+=!(std::abs(q.base*1.e6-base)<.01&&std::abs(q.rise/rise-1.)<2.e-6);
            }
        }
    }
    std::printf("%d bad bases in %d wide pieces (%d with a single cell)\n",bad,total,isolated);
    return !bad;
}
// Between the distance table and height table, every stored interval
// must remain monotone and return its own distance when read back.
static bool cloudKnots(){
    constexpr float R=10.f,top=.0316f,low=.00749f;
    constexpr int n=airbank::cloudRows;
    const auto& reach=airbank::cloudReach();
    int walked=0,bad=0;
    for(int k=0;k<=32;k++){
        const float u=k/32.f,h=(1.f-u)*top+u*airbank::overview;
        for(int p=0;p<64;p++){
            F z;for(int j=0;j<16;j++)z.v[j]=(16*p+j+.5f)/1024.f;
            const pelagic::Radial ray(R,h,(R+h)*z);
            const F impact=sq(R+h)*(1.f-sq(z));
            const airbank::CloudArc arc(ray,impact,top,low,u*u*(3.f-2.f*u));
            F a=arc.point(0,0);
            for(int i=1;i<=n;i++){
                const F b=arc.point(float(i),reach.at[i]);
                const F s=mix(a,b,F(.37f));
                F row,share,from,past;
                arc.find(s,row,share,from,past);
                const F x=arc.point(row,reach.read(row));
                const F y=arc.point(row+1.f,reach.read(row+1.f));
                const F found=mix(x,y,share);
                bad+=!all((absF(found-s)<.000003f)&(b>a-1.e-6f)&(row>-.5f)&(row<float(n))&(share>-.1f)&(share<1.1f));
                walked+=16;
                a=b;
            }
        }
    }
    std::printf("%d bad packets across %d cloud intervals\n",bad,walked);
    return !bad;
}
// A shadow on the ground and a ray in the cloud sample the same solar
// transmission. Check both paths all the way from the last sample centre
// to clear air, including the exact exit plane.
static bool clearRoof(const nearsky::Sky& s){
    int kinds=0,cases=0,broken=0,closed=0;
    float worst=0,step=0;
    for(int k=0;k<16;k++){
        if(!s.head.kind[k].n)continue;
        if(s.m[k]!=s.M[k]*4)return false;
        kinds++;
        for(int p=0;p<64;p++){
            const I cloud=ivec(k),turn=ivec(p%16);
            F x,y,a;
            for(int i=0;i<16;i++){
                x.v[i]=float(s.n[k])*std::fmod(.125+.8173*(i+16*p),1.);
                y.v[i]=float(s.n[k])*std::fmod(.375+.3157*(i+16*p),1.);
                a.v[i]=float((i+16*p)*.0785);
            }
            const V pos=norm(V(.21f,1.f,-.35f))*(10.f+.00779f);
            const V sun=norm(V(float((p%7)-3),F(6.f)+a*.01f,float((p%9)-4)));
            auto ray=[&](float at,bool beam){
                const F z=float(s.m[k])-2.f+2.f*at;
                return beam?nearsky::glow<true>(s,pos,sun,cloud,turn,x,y,z,0xffff).straight
                           :nearsky::glow<false>(s,pos,sun,cloud,turn,x,y,z,0xffff).straight;
            };
            const F anchor=ray(0,true);
            for(int i=0;i<16;i++)closed+=anchor.v[i]<.995f;
            for(int t=0;t<=32;t++){
                const float f=t/32.f;F direct=ray(f,true),full=ray(f,false);
                for(int i=0;i<16;i++){
                    const float expected=anchor.v[i]+f*(1.f-anchor.v[i]);
                    const float error=std::abs(direct.v[i]-expected);
                    cases++;worst=std::max(worst,error);
                    if(t==32)step=std::max(step,std::abs(1.f-direct.v[i]));
                    if(!std::isfinite(direct.v[i])||error>1.e-6f||direct.v[i]!=full.v[i])broken++;
                }
            }
        }
    }
    std::printf("Kinds %d checks %d shaded anchors %d discrepancies %d max interpolation error %.9g max exit jump %.9g\n",kinds,cases,closed,broken,worst,step);
    return closed&&cases&&!broken;
}
// Two separated, partially transmitting cloud layers and a bright
// source at the far end of an absorbing, emitting gas. Compare with
// the scalar solution of the transfer equation on each interval.
static bool layeredTransfer(){
    constexpr int n=nearsky::fields;
    constexpr float answer[3]={.14f,.22f,.26f};
    constexpr float beta[3]={5.802f,13.558f,33.1f};
    auto illuminate=[](F s,const F* powers){
        return V(powers[0],powers[1],powers[2])*(1.f+s)+V(1)*powers[3];
    };
    for(int exact=0;exact<=1;exact++){
        auto air=[&](F s,V& through,V& glow){
            through=daylight::transmission(V(beta[0],beta[1],beta[2])*s);
            if(exact)for(int lane=0;lane<16;lane++){
                through.x.v[lane]=std::exp(-double(s.v[lane])*beta[0]);
                through.y.v[lane]=std::exp(-double(s.v[lane])*beta[1]);
                through.z.v[lane]=std::exp(-double(s.v[lane])*beta[2]);
            }
            glow=(V(1)-through)*V(answer[0],answer[1],answer[2]);
        };
        double worst=0.;
        size_t errors=0,queries=0;
        for(int k=0;k<256;k++){
            F stop[4]={F(0),F(.004f),F(.030f),F(.60f)};
            F paths[4*n],full[4*5],shorter[4*5];
            double expected[16][3]{};
            for(int p=0;p<16;p++){
                const double opacity[3]={double(p%4)/3.,0.,double(p/4)/3.};
                const double event[3]={.001+.0029*(k%16)/15.,.011,.036+.550*(k/16)/15.};
                double clear=1.,moment=0.,power[4]{};
                for(int i=0;i<4;i++){
                    for(int c=0;c<4;c++)paths[n*i+c].v[p]=float(power[c]);
                    paths[n*i+4].v[p]=float(clear);paths[n*i+5].v[p]=float(moment);
                    if(i==3)break;
                    const double amount=clear*opacity[i];
                    const double lamp[4]={.75+.21*i,1.29-.42*i,.98-.29*i,.125*i};
                    for(int c=0;c<4;c++)power[c]+=amount*lamp[c];
                    for(int c=0;c<3;c++){
                        const double pass=std::exp(-event[i]*beta[c]);
                        const double source=lamp[c]*(1.+event[i])+lamp[3];
                        expected[p][c]+=amount*(pass*source+(1.-pass)*answer[c]);
                    }
                    moment+=event[i]*amount;clear-=amount;
                }
            }
            nearsky::intervals(stop,paths,full,3,illuminate,air);
            for(int j=0;j<3;j++){
                nearsky::intervals(stop,paths,shorter,j,illuminate,air);
                errors+=std::memcmp(full,shorter,5*(j+1)*sizeof(F))!=0;
            }
            for(int p=0;p<16;p++){
                if(p%4==3)errors+=full[18].v[p]!=0.f;
                const double clear=(1.-double(p%4)/3.)*(1.-double(p/4)/3.);
                for(int c=0;c<3;c++){
                    const double pass=std::exp(-.60*beta[c]);
                    for(double source:{0.,1.,4000.}){
                        const double incident=source*pass+(1.-pass)*answer[c];
                        const double truth=expected[p][c]+clear*incident;
                        const double observed=full[15+c].v[p]+full[18].v[p]*incident;
                        const double error=std::abs(observed-truth)/std::max(1.,truth);
                        worst=std::max(worst,error);
                        // Test the compositor at float precision independently of
                        // the fifth-order exponential used in the production gas path.
                        errors+=!(error<(exact?1.e-6:8.e-6));queries++;
                    }
                }
            }
        }
        std::printf("Atmospheric layer checks (%s) %zu, largest error %.9g, wrong %zu\n",exact?"precise":"production",queries,worst,errors);
        if(errors)return false;
    }
    return true;
}

int main(){
    if(!layeredTransfer())return 1;
    if(!cloudKnots())return 1;
    if(!continuousCover()){std::fprintf(stderr,"Cloud rank discontinuity\n");return 1;}
    if(!projectedColumns()){std::fprintf(stderr,"Cloud slab projection changed\n");return 1;}
    if(!nearsky::there()){std::fprintf(stderr,"Set PERI_NEAR_SKY to a packed cloud atlas.\n");return 2;}
    if(!supportedVolumes(nearsky::sky()))return 1;
    if(!supportedBases(nearsky::sky()))return 1;
    if(!clearRoof(nearsky::sky()))return 1;
    const double time=nearsky::sky().head.time;
    const V sun=norm(V(sunDir));
    constexpr int rows=airbank::cloudRows,fields=nearsky::fields;
    constexpr airbank::Fall levels{.0316f,.00749f,rows,false};
    // Sample one in every 43 blocks at each spacing, at three heights above the atmosphere.
    Camera c{};
    c.w=1920;c.h=1080;c.tanHalf=.55f;c.forward={0,0,-1};c.right={1,0,0};c.up={0,1,0};
    int wrong=0,checked=0;
    for(float altitude:{.16f,1.3f,3.8f})for(int step:{airbank::Coarse::step,airbank::Close::step,airbank::Fine::step}){
        const V p=V(0,0,10.f+altitude);
        const int nx=(c.w-1)/(step*4)+2,ny=(c.h-1)/(step*4)+2;
        #pragma omp parallel for schedule(dynamic) reduction(+:wrong,checked)
        for(int id=0;id<nx*ny;id+=43){
            const airbank::Rays r(c,step,id%nx,id/nx);
            const pelagic::Radial shell(10.f,altitude,-dot(p,r.d));
            const V foot=p+r.d*shell.pivot;
            const F impact=dot(foot,foot);
            if(!any((impact<sq(F(10.f+levels.top)))&(shell.pivot>0.f)))continue;
            F at[rows+1],shorter[(rows+1)*fields],all[(rows+1)*fields];
            for(int i=0;i<=rows;i++){
                const float h=levels.at(i);
                at[i]=hi(0.f,shell.enter(h,shell.root(h,impact)));
                if(i)at[i]=hi(at[i],at[i-1]);
            }
            nearsky::look(p,F(altitude),r.d,sun,r.pixel,time,at,all,rows);
            // The compact store drops early depth rows. Its first row still
            // has to integrate the entire column from the top of the atmosphere.
            constexpr int first=rows-8;
            nearsky::look(p,F(altitude),r.d,sun,r.pixel,time,at+first,shorter,rows-first);
            wrong+=std::memcmp(all+first*fields,shorter,sizeof(F)*fields*(rows-first+1))!=0;
            ++checked;
            for(int to:{rows/2,rows*4/5,rows-1}){
                nearsky::look(p,F(altitude),r.d,sun,r.pixel,time,at,shorter,to);
                wrong+=std::memcmp(all,shorter,sizeof(F)*fields*(to+1))!=0;
                ++checked;
            }
        }
    }
    std::printf("%d of %d cloud prefixes changed\n",wrong,checked);
    return wrong||!checked;
}
