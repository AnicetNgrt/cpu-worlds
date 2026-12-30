// civ-prairie-blades.hpp   THE GRASS FIELD FOR BUILT GROUND (ring meadows, parks): the blade walk of prairie.hpp without the planet's terrain, climate and season.
// Single blades near by; a blade that gets thinner than a pixel hands over to a wider one that stands for its neighbours, level by level, so there is no
// distance or pixel limit to set. From about 24 cm a pixel only the material's own colour is left (tone 1, tint 1, no tilt).
//   meadow(field, a, b, va, vb, vn, foot, seed)   same arguments as peri_fine::sward: a, b: metres on the ground; va, vb, vn: direction of the ray (unit, vn < 0);
//   foot: size of the pixel ACROSS the ray in metres; seed: this piece of ground. Answer: peri_fine::Seen, tone and tint are factors with mean 1.
// Colour stays the material's own: here is only what blade, how high on it, how old. Wind and season have defaults.
#pragma once
#include <algorithm>
#include <cmath>
#include "civ-fine-ground.hpp"
#include "civ-sward.hpp"
namespace peri_fine {
struct Meadow {
    double height=.34;              // of a middling blade, metres
    double straw=.25;               // share of dry growth 0..1
    double seeds=.10;               // share of blades with a head
    double windA=0,windB=0;         // lean of the blades along a and b, metres per metre of height
};
namespace blades {
constexpr double CELL=.085,WIDE=.0046;
constexpr int LEVELS=8,STEPS=56;
inline unsigned scatter(int a,int b,unsigned c){unsigned h=unsigned(a)*374761393u+unsigned(b)*668265263u+c*0x9e3779b1u;h^=h>>15;h*=0x2c1b3c6du;h^=h>>12;h*=0x297a2d39u;h^=h>>15;return h;}
// Which quarter of a cell of level l+1 carries its blade.
inline void heir(long long i,long long j,int l,unsigned seed,long long& x,long long& y){const unsigned h=scatter(int(i),int(j),seed+unsigned(l)*0x3c6ef372u+0x51ed27u);x=h&1u?1ll<<l:0;y=h&2u?1ll<<l:0;}
}
// What the walk below gives on average for this angle and pixel: the same layer in 12 slices. Dividing by it keeps the material's own brightness.
inline void mean(const Meadow& g,double tangent,double size,double merge,double half,const double* dead,double* out){
    using namespace blades;const double count=3/(CELL*CELL*size*size)*(1-.75*merge),dz=1.28/12;double clear=1;out[0]=out[1]=out[2]=0;
    for(int n=0;n<12;++n){const double z=1.28-(n+.5)*dz;double area=0;
        for(double f:{1.,1.,.72}){const double alive=std::clamp((1.24*f-z)/(.62*f),0.,1.),rel=std::min(1.,z/(.93*f));area+=alive*(1-.88*rel*rel)/3;}
        const double w=clear*(1-std::exp(-count*2*half*area*g.height*dz*tangent)),light=.40+1.02*std::min(1.,z);
        for(int c=0;c<3;++c)out[c]+=w*light*(1+(dead[c]-1)*std::max(.8*g.straw,z>.7?g.seeds:0.)*(1-.45*g.straw));
        clear-=w;}
    // Blades stand in tufts, not evenly: measured against the walk (test-blades.cpp): at worst 19 per cent off, in tall dry grass at 3 degrees.
    const double tufts=1+((1.07-.36*std::min(g.height,.6))*(1-.11*std::clamp((half/WIDE-1)*.5,0.,1.))-1)*std::min(1.,3*(1-clear));
    for(int c=0;c<3;++c)out[c]=(out[c]+clear*.42)*tufts;
}
inline Seen meadow(const Meadow& g,double a,double b,double va,double vb,double vn,double foot,unsigned seed){
    using namespace blades;Seen out;
    const double gone=soft((.24-foot)/.185);if(gone<=0||!(vn<0))return out;
    const double mu=std::max(.045,-vn),top=g.height*1.28;
    // Upright blades sheared by the wind: the ray stays straight. Per metre of height, seen from below upwards.
    const double qa=-va/mu-g.windA,qb=-vb/mu-g.windB,q2=std::max(1e-5,qa*qa+qb*qb),qi=1/std::sqrt(q2);
    const double grow=std::min(double(1<<(LEVELS-1)),std::max(1.,foot*.62/WIDE));
    int level=0;while(level<LEVELS-1&&grow>double(2<<level))++level;
    const long long size=1ll<<level;const double merge=std::clamp(grow/double(size)-1,0.,1.),half=WIDE*grow,step=CELL*double(size);
    const double ua=(a+qa*top)/step,ub=(b+qb*top)/step;long long ia=(long long)std::floor(ua),ib=(long long)std::floor(ub);
    const double da=-qa/step,db=-qb/step;          // cells per metre downwards
    const int sa=da<0?-1:1,sb=db<0?-1:1;const double ra=1/std::max(1e-6,std::abs(da)),rb=1/std::max(1e-6,std::abs(db));
    double ta=(da<0?ua-double(ia):double(ia)+1-ua)*ra,tb=(db<0?ub-double(ib):double(ib)+1-ub)*rb,entered=0,clear=1,sum[3]={0,0,0},slopeA=0,slopeB=0;
    const double dead[3]={1.50,1.24,.88};
    for(int n=0;n<STEPS&&clear>.03&&entered<top;++n){
        long long i=ia*size,j=ib*size;
        // Does the blade of this cell also serve the next coarser one? Then it stays, the others sink away as pixels grow.
        double stays=0;{const long long up=size*2,oi=(long long)std::floor(double(i)/double(up))*up,oj=(long long)std::floor(double(j)/double(up))*up;long long x,y;heir(oi,oj,level,seed,x,y);stays=oi+x==i&&oj+y==j?1:0;}
        for(int l=level-1;l>=0;--l){long long x,y;heir(i,j,l,seed,x,y);i+=x;j+=y;}
        const double keeps=1-(1-stays)*merge;
        for(int m=0;m<3;++m){
            const unsigned h=scatter(int(i),int(j),seed+unsigned(m)*0x1e3779b9u+77u);const auto draw=[&](unsigned k){return double((h*k)>>8)/16777216.;};
            const double r0=draw(0x2545f491u),r1=draw(0x6c8e9cf5u),r2=draw(0x1b873593u),r3=draw(0x5bd1e995u),r4=draw(0x4cf5ad43u);
            const double tall=g.height*(.62+.62*r2)*(m==2?.72:1)*keeps;if(tall<.01)continue;
            const double pa=(double(i)+.06+.88*r0)*CELL-a,pb=(double(j)+.06+.88*r1)*CELL-b,at=(pa*qa+pb*qb)*(qi*qi);if(at<=0||at>=tall)continue;
            const double rel=at/tall,curl=(r4-.5)*tall*(.40*rel+.66*rel*rel),side=std::abs((pb*qa-pa*qb)*qi+curl);
            const double wide=half*(1-.88*rel*rel)*(.70+.60*r3),share=std::clamp(.5+(wide-side)/foot,0.,1.)*std::min(1.,2*wide/foot);if(share<=0)continue;
            const double w=clear*share,lift=std::clamp(at/std::max(.05,g.height),0.,1.);
            const double old=r1<g.straw?1:0,head=r3>1-g.seeds&&rel>.72?1:0;
            const double light=(.40+1.02*lift)*(.80+.40*r4);
            for(int c=0;c<3;++c)sum[c]+=w*light*(1+(dead[c]-1)*std::max(.8*old,head)*(1-.45*g.straw));
            slopeA+=w*(r0-.5)*.9;slopeB+=w*(r4-.5)*.9;clear-=w;
        }
        if(ta<tb){entered=ta;ia+=sa;ta+=ra;}else{entered=tb;ib+=sb;tb+=rb;}
    }
    // Between the blades one sees old leaves in their shade; a ray still among blades after the last step gets the mean.
    const double floor_=entered<top&&clear>.03?1.:.42;for(double& c:sum)c+=clear*floor_;
    double rest[3];mean(g,std::sqrt(q2),double(size),merge,half,dead,rest);for(int c=0;c<3;++c)sum[c]/=rest[c];
    const double all=(sum[0]+sum[1]+sum[2])/3;out.tone=1+(all-1)*gone;
    for(int c=0;c<3;++c)out.tint[c]=1+(sum[c]/std::max(1e-6,all)-1)*gone;
    out.da=slopeA*gone;out.db=slopeB*gone;return out;
}
}
