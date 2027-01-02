// Check the weather-cell support used by the volume and surface light.
// Hold the material coordinate fixed while crossing the support boundary
// or moving a single corner of the local rank field through saturation.
#include <array>
#include <random>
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
// Isolate horizontal support and rank from the changing moisture supply.
namespace nearsky { inline void condensed(I,double,F& low,F& high){low=high=F(1.f);} }
#include "near-sky-read.hpp"
}
using namespace peri;
namespace {
namespace cube=nearsky::cube;
// Invert the polynomial used by nearsky::stand rather than an ideal atan.
static double inverse(double pos,int n){
    const auto angle=[](double t){
        const double w=t*t;
        return t*(1.2732106+w*(-.4235090+w*(.2464272+w*(-.1482469+w*(.0670403-w*.0149239)))));
    };
    const double target=(pos-.5)*(2./double(n))-1;
    double lo=-1.,hi=1.;
    for(int q=0;q<44;q++){
        const double t=.5*(lo+hi);
        (angle(t)<target?lo:hi)=t;
    }
    return .5*(lo+hi);
}

struct Limit {
    int count=0,invalid=0,large=0,changed=0;
    float loss=0,cover=0;
    void add(float left,float right){
        if(!std::isfinite(left)||!std::isfinite(right)){invalid++;return;}
        const float delta=std::abs(left-right);
        const auto area=[](float x){return std::clamp(1.f-x*(1.f/90.f),0.f,1.f);};
        const float diff=std::abs(area(left)-area(right));
        count++;large+=delta>=1.f;changed+=diff>1.f/255.f;
        loss=std::max(loss,delta);cover=std::max(cover,diff);
    }
    bool check(const char* label)const{
        std::printf("%-10s %d pairs, %d invalid, max loss %.7g (%d >= 1), max coverage change %.7g (%d > 1/255).\n",
                    label,count,invalid,loss,large,cover,changed);
        // Crossing by 2e-6 must change less than one density code and
        // at most one coverage code. An empty comparison proves nothing.
        return count&&!invalid&&!large&&!changed;
    }
};
static bool checkSupport(const nearsky::Sky& s){
    using namespace nearsky;
    const int n=s.head.weather;
    if(n<=4){std::fprintf(stderr,"Weather grid too small for the support test.\n");return false;}
    const double now=s.head.time+781.561;
    Limit threshold[3],storm[3];
    std::mt19937 rng(8301457);
    for(int packet=0;packet<16384;packet++){
        alignas(64) float row[4][16];
        for(int i=0;i<16;i++){
            const int f=rng()%6;
            const double x=2+rng()%(n-4),y=2+rng()%(n-4);
            const double offset=rng()*(1./4294967296.),along=rng()*(1./4294967296.);
            const bool vertical=rng()%2;
            const double edge=offset<.5?.5-widest:.5+widest;
            const double u=inverse(x+(vertical?along:edge),n),v=inverse(y+(vertical?edge:along),n);
            const auto up=cube::unit(cube::out[f]+cube::right[f]*u+cube::up[f]*v);
            const auto p=Sky::to_game(up*(10.+sea));
            row[0][i]=float(p.x);row[1][i]=float(p.y);row[2][i]=float(p.z);
            // Exercise both directions of the crossing in one packet.
            row[3][i]=rng()%2?1.e-6f:-1.e-6f;
        }
        const V centre{F(_mm512_load_ps(row[0])),F(_mm512_load_ps(row[1])),F(_mm512_load_ps(row[2]))};
        const F step=F(_mm512_load_ps(row[3]));
        Round r(s,now);F u,v;
        stand(s,r,centre,0xffff,u,v);
        for(int k=0;k<4;k++){
            const F dx=absF(u-float(k&1)),dy=absF(v-float(k>>1)),off=hi(dx,dy)-.5f;
            Mask use=absF(off+widest)<.0008f;if(!use)continue;
            const auto& p=r.at(0,k,use);use&=p.there;if(!use)continue;
            const V rel=centre-V(p.q[0],p.q[1],p.q[2]);
            const F x=dot(rel,V(p.q[3],p.q[4],p.q[5]))+p.q[6]+p.q[8]*r.since;
            const F y=dot(rel,p.side)+p.q[7]+p.q[9]*r.since;
            const Mask kindsMask=_mm512_cmpeq_epi32_mask(p.kind,ivec(4));
            const Mask horizontal=dx>dy;
            auto& h=r.held[0][k];
            r.ranks(0,k,use);
            const F old[4]={h.corner[0],h.corner[1],h.corner[2],h.corner[3]};
            const auto eval=[&](int test,F step){
                const F d=.5f-widest+(test==2?F(-.08f):step);
                const F X=sel(horizontal,k&1?1.f-d:d,lo(dx,d)*(k&1?-1.f:1.f)+float(k&1));
                const F Y=sel(horizontal,lo(dy,d)*(k&2?-1.f:1.f)+float(k>>1),k&2?1.f-d:d);
                if(test){
                    // The interpolated weather rank continuously crosses 1.
                    // Even diffuse, fully saturated neighbors are capped at
                    // 128*2/255 here, as on the sparse operational curve.
                    h.corner[0]=F(1.f+(test==2?step:F(.002f)));
                    h.corner[1]=F(1.001f);h.corner[2]=F(1.002f);h.corner[3]=F(1.003f);
                }
                return gone(s,r,0,k,x,y,X,Y,d-.5f,use);
            };
            for(int t=0;t<3;t++){
                const F before=eval(t,step),after=eval(t,0.f-step);
                for(unsigned live=use;live;live&=live-1){
                    int j=__builtin_ctz(live);
                    threshold[t].add(before.v[j],after.v[j]);
                    if(kindsMask&(1<<j))storm[t].add(before.v[j],after.v[j]);
                }
            }
            for(int i=0;i<4;i++)h.corner[i]=old[i];
        }
    }
    const char* labels[]={"forecast","saturated","rank"};
    bool good=true;
    std::puts("All lower clouds");
    for(int i=0;i<3;i++)good=threshold[i].check(labels[i])&&good;
    if(s.head.kind[4].n){
        std::puts("Storm subset");
        for(int i=0;i<3;i++)good=storm[i].check(labels[i])&&good;
    }
    return good;
}
// Horizontal cross-fade is a property of the deck. A partly cloudy
// upper parcel must still see both neighbours throughout their full
// overlapping charts. Narrow or widen the isolated-storm search limit
// while keeping ice density, profiles and ray geometry identical.
static bool checkUpper(nearsky::Sky& s){
    using namespace nearsky;
    const int n=s.head.weather;
    const double now=s.head.time+781.561;
    bool upper[16]={};
    for(int f=0;f<6;f++)for(int y=0;y<n;y++)for(int x=0;x<n;x++){
        const int id=s.place(f,x,y).kind>>4;
        if(id!=15&&s.head.kind[id].n)upper[id]=true;
    }
    if(!std::any_of(upper,upper+16,[](bool b){return b;}))return true;
    std::mt19937 rng(384981);
    int seen=0,changed=0;
    for(int packet=0;packet<4096;packet++){
        alignas(64) float row[3][16];
        for(int i=0;i<16;i++){
            const int f=rng()%6;
            const double x=2+rng()%(n-4),y=2+rng()%(n-4);
            const double edge=.5+(rng()%2?1.:-1.)*(.04+(widest-.04)*rng()/4294967296.);
            const double along=rng()/4294967296.;
            const bool vertical=rng()%2;
            const double u=inverse(x+(vertical?along:edge),n),v=inverse(y+(vertical?edge:along),n);
            const auto up=cube::unit(cube::out[f]+cube::right[f]*u+cube::up[f]*v);
            const auto p=Sky::to_game(up*(10.+sea));
            row[0][i]=float(p.x);row[1][i]=float(p.y);row[2][i]=float(p.z);
        }
        const V centre{F(_mm512_load_ps(row[0])),F(_mm512_load_ps(row[1])),F(_mm512_load_ps(row[2]))};
        const V dir=norm(centre);
        Round r(s,now);F u,v;
        stand(s,r,centre,0xffff,u,v);
        const auto& p=r.at(1,packet%4,0xffff);
        if(!p.there)continue;
        const F high=p.q[13]+p.above*float((packet/4)%11+1)*(1.f/12.f);
        const F h=sea+high;
        const V at=dir*(10.f+h);
        const F width=(packet/44)%2?.0008f:1.e-6f;
        auto sample=[&](float fade){
            for(int j=0;j<16;j++)if(upper[j]){s.soft[j]=.03f;s.fade[j]=fade;}
            Round q(s,now);Here hit{};
            find(s,q,at,h,F(1),dir,width,p.there,hit);
            return hit;
        };
        const auto a=sample(.03f),b=sample(widest);
        const Mask ice=p.there&((a.found&a.high)|(b.found&b.high));
        seen+=__builtin_popcount(ice);
        changed+=__builtin_popcount(ice&((a.high^b.high)|(a.found^b.found)|
                  _mm512_cmp_ps_mask(a.thick.v,b.thick.v,_CMP_NEQ_UQ)));
    }
    std::printf("Upper overlap: %d illuminated samples, %d changed when narrowing isolated storm support.\n",seen,changed);
    return seen&&!changed;
}
}
int main(){
    const char* path=std::getenv("PERI_NEAR_SKY");
    if(!path||!*path){std::fprintf(stderr,"Set PERI_NEAR_SKY to a packed cloud atlas.\n");return 2;}
    nearsky::Sky sky(path);
    return checkSupport(sky)&&checkUpper(sky)?0:1;
}
