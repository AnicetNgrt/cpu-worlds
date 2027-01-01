#pragma once
#include "parts.hpp"
// Included after erosion.hpp. Dry land of Pelagos shows its beds in its shape. Where a hard bed comes to the surface the slope stands steep, a soft one lies flatter: stepped valley walls, benches, tablelands.
// WHERE: dry climate that is not frozen (biome-suitability.hpp: dryness, mean temperature of the year at that height) and land that is steep in the large (the slope of the bands from 94 km to 1.7 km, as for the gullies). Plains stay plains. No list, no coordinates. HOW: height is moved along the beds, never below what was there, before the rivers cut in; so every river, side valley and lone hill gets its steps from the land it already has.
// The land runs on unchanged round everything built (erosion::Origin::free) and at lakes and the sea. One function for ray, foot, root and shadow.
#include "canyon-beds.hpp"
#include "biome-suitability.hpp"
#include "table-cell.hpp"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>
namespace peri::rocksteps {
constexpr int N=1024;constexpr float PERIOD=2048.f;      // the table of canyon-beds.hpp repeats every 2048 m
// rise: metres added at bed height i*2 m, zero or more; rate: its slope there
// rubble: share 0..1 of the slope under a wall that is fallen rock
struct Table {
    alignas(64) float rise[N+1],rate[N+1],rubble[N+1],above[N+1],below[N+1];      // above, below: metres to the edge and to the foot of the wall here
    IN_FRAME Table()
#ifdef PART_FRAME
    {
        // The thick beds of canyon-beds.hpp are no single blocks: thin hard ledges run through the soft ones, soft seams through the hard ones, at uneven distances.
        using namespace canyonbeds;struct Part {double thick;bool hard;};std::vector<Part> list;uint32_t seed=0x2f6b1d35u;const auto draw=[&]{seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return (seed>>8)/16777216.;};
        for(auto& b:TABLE){const bool hard=b.hard>.55f;double left=b.thick;while(left>0){
            double main=hard?38+44*draw():34+46*draw(),thin=hard?7+7*draw():6+9*draw();if(left<main+thin+18){list.push_back({left,hard});break;}list.push_back({main,hard});list.push_back({thin,!hard});left-=main+thin;}}
        // Width on the old slope that a metre of new height takes. A wall takes a tenth. The slope under it begins as steep rubble and runs out flat, so the next hard bed below ends in a sharp edge.
        constexpr double WALL=.11,all=PERIOD;double strong=0,soft=0;for(auto& b:list)(b.hard?strong:soft)+=b.thick;const double rest=(all-strong*WALL)/soft;
        constexpr int FINE=16384;static double old_[FINE+1];static float scree[FINE+1],high[FINE+1],deep[FINE+1];double at=0,low_=0;size_t k=0;old_[0]=0;
        for(int i=0;i<FINE;i++){const double z=(i+.5)*all/FINE;while(k+1<list.size()&&z>=low_+list[k].thick)low_+=list[k++].thick;
            const double t=(z-low_)/list[k].thick;at+=(list[k].hard?WALL:rest*(1.55-1.10*t))*all/FINE;old_[i+1]=at;high[i]=float((1-t)*list[k].thick);deep[i]=float(t*list[k].thick);scree[i]=list[k].hard?0.f:float(std::min(1.,std::max(0.,(t-.30)/.45)));}
        scree[FINE]=scree[0];high[FINE]=high[0];deep[FINE]=deep[0];for(int i=0;i<=FINE;i++)old_[i]*=all/at;
        double raw[N];int q=0;for(int i=0;i<N;i++){const double z=i*all/N;while(q<FINE-1&&old_[q+1]<z)q++;raw[i]=(q+(z-old_[q])/(old_[q+1]-old_[q]))*all/FINE-z;rubble[i]=scree[q];above[i]=high[q];below[i]=deep[q];}
        double low=1e9;for(int i=0;i<N;i++)low=std::min(low,raw[i]);      // no rounding: the edges stay as sharp as two metres allow
        for(int i=0;i<=N;i++)rise[i]=float(raw[i%N]-low);rubble[N]=rubble[0];above[N]=above[0];below[N]=below[0];
        for(int i=0;i<=N;i++)rate[i]=float((raw[(i+1)%N]-raw[i%N])*N/all);
    }
#else
    ;
#endif
};
inline const Table& table(){static const Table t;return t;}
inline F read(const float* p,TableCell x){const I k=toI(x.start);
#ifdef __AVX512F__
    const F a=_mm512_i32gather_ps(k,p,4),b=_mm512_i32gather_ps(k,p+1,4);
#else
    const F a=_mm512_i32gather_ps(p,k,4),b=_mm512_i32gather_ps(p+1,k,4);
#endif
    return a+(b-a)*x.fraction;}
// Smooth noise -1..1 with its slope, fixed to the planet: at = whole cells and rest of the origin in cells, p from the origin in metres.
struct Cells {int whole[3];float rest[3];void init(double x,double y,double z,double metres){const double q[3]={x/metres,y/metres,z/metres};for(int k=0;k<3;k++){const double w=std::floor(q[k]);whole[k]=int(int64_t(w)&0xfffffff);rest[k]=float(q[k]-w);}}};
inline F uneven(const Cells& c,V p,float metres,int salt,V& grad){
    const F v[3]={p.x*(1.f/metres)+F(c.rest[0]),p.y*(1.f/metres)+F(c.rest[1]),p.z*(1.f/metres)+F(c.rest[2])};F t[3],u[3],d[3];I i[3];
    for(int k=0;k<3;k++){const F w=floorF(v[k]);t[k]=v[k]-w;u[k]=t[k]*t[k]*t[k]*(t[k]*(t[k]*6.f-15.f)+10.f);d[k]=30.f*t[k]*t[k]*(t[k]-1.f)*(t[k]-1.f)*(1.f/metres);i[k]=addi(toI(w),ivec(c.whole[k]));}
    auto corner=[&](int a,int b,int e){I h=addi(addi(muli(addi(i[0],ivec(a)),0x1f123bb5),muli(addi(i[1],ivec(b)),0x5a3b9c71)),addi(muli(addi(i[2],ivec(e)),0x2c8f1d49),ivec(salt*0x3d4d51cb)));h=muli(addi(h,shr(h,15)),0x5bd1e995);h=muli(addi(h,shr(h,13)),0x2545f491);return toF(shr(h,12))*(2.f/1048575.f)-1.f;};
    const F a=corner(0,0,0),b=corner(1,0,0),e=corner(0,1,0),f=corner(1,1,0),g=corner(0,0,1),h=corner(1,0,1),j=corner(0,1,1),k=corner(1,1,1);
    const F x0=mix(a,b,u[0]),x1=mix(e,f,u[0]),x2=mix(g,h,u[0]),x3=mix(j,k,u[0]),y0=mix(x0,x1,u[1]),y1=mix(x2,x3,u[1]);
    grad=V(mix(mix(b-a,f-e,u[1]),mix(h-g,k-j,u[1]),u[2])*d[0],mix(x1-x0,x3-x2,u[2])*d[1],(y1-y0)*d[2]);return mix(y0,y1,u[2]);
}
// dryness from, to; large slope from, to
struct Where {float dry0=.55f,dry1=.85f,steep0=.10f,steep1=.24f;};
inline const Where& where(){static const Where v;return v;}
constexpr double DIP[3]={.0121,.0083,-.0073};      // beds lie almost level: 1.6 m in 100 at most
// Dryness (0..1) and mean temperature of the year at sea level, once for the whole planet: they change over tens of kilometres, a ray asks at every step. Corners of an octahedron laid flat, about 20 km apart; on the folded rim both sides hold the same numbers, so there is no seam. The same table for ray, foot and server.
struct Climate {
    static constexpr int C=1024,ROW=C+1;static constexpr float LAPSE=.00553f;std::vector<float> dry,sea;
    static double ease1(double a){const double t=std::min(1.,std::max(0.,(a-double(where().dry0))/double(where().dry1-where().dry0)));return t*t*(3-2*t);}
    IN_FRAME Climate()
#ifdef PART_FRAME
    :dry(size_t(ROW)*ROW),sea(size_t(ROW)*ROW){
        for(int j=0;j<ROW;j++)for(int i=0;i<ROW;i++){
            double x=2.*i/C-1,y=2.*j/C-1;const double z=1-std::abs(x)-std::abs(y),f=std::max(0.,-z);x+=x<0?f:-f;y+=y<0?f:-f;
            const double l=1/std::sqrt(x*x+y*y+z*z);const auto a=biome::suitability(x*l,y*l,z*l,1000.);dry[size_t(j)*ROW+i]=float(ease1(a.arid));sea[size_t(j)*ROW+i]=float(a.annualC+double(LAPSE)*1000.);
        }
    }
#else
    ;
#endif
    void at(V n,F& dry_,F& sea_)const{
        const F s=F(1.f)/(absF(n.x)+absF(n.y)+absF(n.z)),z=n.z*s,f=hi(F(0.f),F(0.f)-z);F x=n.x*s,y=n.y*s;x=x+sel(x<0.f,f,F(0.f)-f);y=y+sel(y<0.f,f,F(0.f)-f);
        const auto u=TableCell::at<C>((x+1.f)*(.5f*C)),v=TableCell::at<C>((y+1.f)*(.5f*C));
        const F i=u.start,j=v.start,a=u.fraction,b=v.fraction;const I k=toI(j*float(ROW)+i);
        // The rays of a packet nearly always lie in one square of the table: then its corners are read once, the sums stay the same.
        alignas(64) float i0[sizeof(F)/4],j0[sizeof(F)/4];__builtin_memcpy(i0,&i,sizeof i);__builtin_memcpy(j0,&j,sizeof j);const F ia(i0[0]),ja(j0[0]);
        if(!any((i<ia)|(i>ia)|(j<ja)|(j>ja))){
            const size_t c=size_t(j0[0]*float(ROW)+i0[0]);const auto one=[&](const std::vector<float>& t){const F p(t[c]),q(t[c+1]),r(t[c+ROW]),w(t[c+ROW+1]),m=p+(q-p)*a;return m+(r+(w-r)*a-m)*b;};
            dry_=one(dry);sea_=one(sea);return;
        }
        const auto two=[&](const std::vector<float>& t){const F p=take(t.data(),k),q=take(t.data()+1,k),r=take(t.data()+ROW,k),w=take(t.data()+ROW+1,k),m=p+(q-p)*a;return m+(r+(w-r)*a-m)*b;};
        dry_=two(dry);sea_=two(sea);
    }
    // The largest dryness of the four corners round one direction: what lies between them is never drier.
    float most(double x,double y,double z)const{
        const double s=1/(std::abs(x)+std::abs(y)+std::abs(z)),f=std::max(0.,-z*s);x*=s;y*=s;x+=x<0?f:-f;y+=y<0?f:-f;
        const int i=std::min(C-1,std::max(0,int(std::floor((x+1)*.5*C)))),j=std::min(C-1,std::max(0,int(std::floor((y+1)*.5*C))));const float* q=dry.data()+size_t(j)*ROW+i;return std::max(std::max(q[0],q[1]),std::max(q[ROW],q[ROW+1]));
    }
    static F take(const float* p,I k){
#ifdef __AVX512F__
        return _mm512_i32gather_ps(k,p,4);
#else
        return _mm512_i32gather_ps(p,k,4);
#endif
    }
};
inline const Climate& climate(){static const Climate c;return c;}
struct Origin {
    erosion::Origin keep;double base=0;float own=0.f,quiet=0.f;      // quiet: square of the distance in metres within which no land is dry enough for steps
    Cells wide,mid,fine,tiny,least;float steep=0.f;Vec extra{};float rubble=0.f;      // for roots and blocks at this very place: how much steeper the land stands, what the bays add, how much of it is fallen rock
    static constexpr float WARM0=1.f,WARM1=7.f;      // mean of the year in degrees: no steps in frozen land
    template<bool rooting=false> void init(double x,double y,double z){
        own=0.f;steep=0.f;extra={};rubble=0.f;keep.init(x,y,z);
        // A root uses the climate at this point. Only displaced camera
        // samples consult the regional empty bound in planetSurface.
        if constexpr(rooting)quiet=0.f;
        else
        // 11 x 11 points 8 km apart, closer than the corners of the table lie: no corner within 36 km is missed
        {const double r=std::sqrt(x*x+y*y+z*z),u[3]={x/r,y/r,z/r};const double h=std::abs(u[2])<.9?1:0;double e[3]={-u[1]*h,u[0]*h,0};if(h==0){e[0]=0;e[1]=-u[2];e[2]=u[1];}const double l=1/std::sqrt(e[0]*e[0]+e[1]*e[1]+e[2]*e[2]);for(double& q:e)q*=l;const double g[3]={u[1]*e[2]-u[2]*e[1],u[2]*e[0]-u[0]*e[2],u[0]*e[1]-u[1]*e[0]};
        bool none=true;const Climate& c=climate();for(int a=-5;a<=5&&none;a++)for(int b=-5;b<=5;b++){const double m=a*8.e-4,n=b*8.e-4;if(c.most(u[0]+e[0]*m+g[0]*n,u[1]+e[1]*m+g[1]*n,u[2]+e[2]*m+g[2]*n)>0.f){none=false;break;}}quiet=none?36000.f*36000.f:0.f;}
        wide.init(x,y,z,900.);mid.init(x,y,z,370.);fine.init(x,y,z,130.);tiny.init(x,y,z,47.);least.init(x,y,z,15.);
        base=x*DIP[0]+y*DIP[1]+z*DIP[2];base-=std::floor(base/PERIOD)*PERIOD;
    }
};
// Asked before the bands are read: where no lane is dry and warm enough there are no steps, and the slope of the bands need not be worked out. True: some lane may have steps.
inline bool possible(V up_,F& dry,F& sea){climate().at(up_,dry,sea);return any((dry>0.f)&(sea>Origin::WARM0));}
struct Cliff {F steeper=0.f,above=0.f,below=0.f,rubble=0.f;};      // rubble: share of fallen rock; how much more the land leans by the steps, in parts of its slope; metres to the edge above and to the foot below
// guide: slope of the bands 2 to 6, up: away from the planet's middle, both as erosion::cut takes them
// height: metres over the sea without these steps and without a solved range; head: lake level here; solved: share of a solved range; land: slope before this
// dry, sea: Climate::at for the same direction
// small, smallSlope: the part of height and land that the bands of 134 m and shorter make. Beds are cut along the land without it: steep walls would show every small hump ten times as high, as wrinkles.
inline F rise(const Origin& o,V p,V guide,V up_,F dry,F sea,F footprint,F height,F head,F solved,V land,F small,V smallSlope,V& slope,F* rubble=nullptr,Cliff* cliff=nullptr){
    slope=V(0.f);
    const V fall=guide-up_*dot(up_,guide);const F hill=smooth(where().steep0,where().steep1,sqrtF(dot(fall,fall)+1.e-8f));if(!any(hill>0.f))return F(0.f);
    const F lift=sat((height-head-4.f)*(1.f/90.f)),foot=lift*lift*(3.f-2.f*lift),rest=hill*foot*o.keep.free(p)*(1.f-solved);if(!any(rest>0.f))return F(0.f);
    const F w=dry*smooth(Origin::WARM0,Origin::WARM1,sea-Climate::LAPSE*height),base_=w*rest;if(!any(base_>0.f))return F(0.f);
    // no bed is the same all along: walls rise and sink, are high here and broken down there
    V g0,g1(0.f),g2(0.f),g3(0.f),g4(0.f);F n1(0.f),n2(0.f),n3(0.f),n4(0.f);const F n0=uneven(o.wide,p,900.f,411,g0),s1=smooth(250.f,90.f,footprint),s2=smooth(90.f,30.f,footprint),s3=smooth(30.f,10.f,footprint),s4=smooth(7.f,2.f,footprint);      // what a pixel cannot show is not asked
    if(any(s1>0.f)){n1=uneven(o.mid,p,370.f,412,g1);}if(any(s2>0.f)){n2=uneven(o.fine,p,130.f,413,g2);}if(any(s3>0.f)){n3=uneven(o.tiny,p,47.f,414,g3);}if(any(s4>0.f)){n4=uneven(o.least,p,15.f,415,g4);}
    // The edge of a tableland is no wave: bays run back into it to a point and leave blunt spurs between them. Folded noise: a crease along every line where it is zero.
    // The land itself moves back and forth with its beds: so an edge stays at the height of its bed all along, and only its place changes.
    const auto fold=[](F n){return sqrtF(n*n+.05f);};const F f1=fold(n1),f2=fold(n2),f3=fold(n3),f4=fold(n4),b1=27.f*s1,b2=11.f*s2,b3=5.f*s3,b4=1.7f*s4,bend=b1*(f1-.36f)+b2*(f2-.36f)+b3*(f3-.36f)+b4*(f4-.36f)-.44f*(27.f+11.f+5.f+1.7f);      // so far back that no edge stands out before the old one
    const V bendSlope=g1*(b1*n1/f1)+g2*(b2*n2/f2)+g3*(b3*n3/f3)+g4*(b4*n4/f4);n1=n1*s1;g1=g1*s1;
    const F q=sat(.66f+.62f*n0+.30f*n1),whole=.30f+.70f*q*q*(3.f-2.f*q),part=base_*whole;
    const V dip=V(Vec{float(DIP[0]),float(DIP[1]),float(DIP[2])});const F z=((height-small)+bend+F(float(o.base))+dot(p,dip))*(1.f/PERIOD);
    const auto x=TableCell::at<N>((z-floorF(z))*float(N));
    const Table& t=table();const F up=read(t.rise,x)+bend,rate=read(t.rate,x)*smooth(160.f,40.f,footprint);if(rubble)*rubble=read(t.rubble,x)*part;if(cliff)*cliff={rate*part,read(t.above,x)*part,read(t.below,x)*part,read(t.rubble,x)*part};
    slope=((land-smallSlope)+dip+bendSlope)*(rate*part)+bendSlope*part+(g0*.62f+g1*.30f)*(.70f*6.f*q*(1.f-q)*mask(F(1.f),(q>0.f)&(q<1.f))*base_*up)+land*(up*w*hill*(6.f/90.f)*lift*(1.f-lift));
    return up*part;
}
// The same rise at one point for the server and the walkers, x y z on the datum sphere (1e7 m). guide: as for erosion::height. height: metres over the sea there, gullies included, solved range not included, rivers not yet cut in. head: metres over the sea of the lake there, 0 without one.
inline double height(double x,double y,double z,const double* guide,double height_,double head,double small){
    const double r=1/std::sqrt(x*x+y*y+z*z);Origin o;o.init(x,y,z);V none(0.f);
    F dry,sea;const V up_(F(float(x*r)),F(float(y*r)),F(float(z*r)));if(!possible(up_,dry,sea))return 0;const F h=rise(o,V(0.f),V(F(float(guide[0])),F(float(guide[1])),F(float(guide[2]))),up_,dry,sea,F(0.f),F(float(height_)),F(float(head)),F(float(ranges::inside(0,x,y,z))),V(0.f),F(float(small)),V(0.f),none);
    alignas(64) float s[sizeof(F)/4];__builtin_memcpy(s,&h.v,sizeof(F));return s[0];
}
}
