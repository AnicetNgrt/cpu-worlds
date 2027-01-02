#pragma once
#include "parts.hpp"
// Included by fields.hpp in namespace peri::geo.
// A tile carries the same solution whether built alone or beside a neighbour.
// Nodes live on the solid sphere, not in the view. Grid distances and all
// sediment losses are in metres, runoff is in units of local rainfall.
namespace hydro {
constexpr double R=10000000.,sea=7790.;
constexpr int span=128,side=32,width=side*span;
constexpr float support=66.f;
constexpr int passes=6,delivery=2,halo=10+passes+delivery;
constexpr int row=side+halo*2;
inline double fade(double q){q=std::clamp(q,0.,1.);return q*q*(3.-2.*q);}
inline double random01(uint32_t t){
    t=(t^(t>>16))*0x7feb352du;
    t=(t^(t>>15))*0x846ca68bu;
    return double((t^(t>>16))>>8)*(1./16777216.);
}
#include "river-law.hpp"
// Drainage routing uses the nine resolved bands. The final receiving
// section must instead see the physical bank, including the reservoir
// sill and its full relief, before it can accept a tributary.
template<bool receiver> double datum(double x,double y,double z)
#ifdef PART_FRAME
{
    double scale=R/std::sqrt(x*x+y*y+z*z);
    x*=scale;y*=scale;z*=scale;
    double h=7590.,warp=0.,plate=0.,ridge=0.,summit=0.,apron=0.,weathering=0.;
    double evolved=lithosphere::steer(x,y,z);
    for(int k=0;k<(receiver?octaves:9);k++){
        const auto& b=basis[k];
        double w=wavelength[k]<0?-wavelength[k]*R:wavelength[k];
        double u=(x*b[0]+y*b[1]+z*b[2])/w+.391*warp;
        double v=(x*b[3]+y*b[4]+z*b[5])/w-.277*warp;
        double l=(x*b[6]+y*b[7]+z*b[8])/w+.197*warp;
        double i=std::floor(u),j=std::floor(v),m=std::floor(l);
        uint32_t hash=uint32_t(int64_t(i))*pitchX+uint32_t(int64_t(j))*pitchY+uint32_t(int64_t(m))*pitchZ+
                      uint32_t(6420+k*231)*0x29184e6du;
        warp=scalar(types[0][k],hash,u-i,v-j,l-m,nullptr,nullptr,k==10).h;
        if((types[0][k]==5||k==2)&&evolved>0){
            auto alt=arete::crest(hash,u-i,v-j,l-m,k==2);
            warp=evolved==1.?alt.h:warp+evolved*(alt.h-warp);
        }
        if constexpr(receiver)if(k==9)weathering=warp*height[k];
        h+=warp*height[k];
        if(k<4)plate+=warp*basinWeight[k];
        if(k>=3&&k<=6)ridge+=warp*height[k];
        if(k==5)summit=ridge;
        if(k>=7&&k<=8&&plates::pelagos().bed)apron+=warp*height[k];
    }
    h+=basinDepth*(fade((plate-basinEdge)/basinRange)-1.);
    h+=terrane::height(x,y,z,plate);
    h+=lithosphere::adjust(x,y,z,ridge+apron);
    h+=fan::add(x,y,z,h,summit,ridge,evolved);
    basin::Pool shore;
    if constexpr(receiver)if(basin::lakeShore){
        shore=basin::get(x,y,z,evolved);
        h-=basin::settle(shore,h-sea-shore.stage,(ridge-summit)/height[6]);
    }
    const bool settled=receiver&&basin::lakeShore;
    if(fan::incision::drainage&&h>8047.)
        h-=fan::incision::scour(h,settled?shore:basin::get(x,y,z,evolved));
    h+=valleys::height(x,y,z);
    if(ranges::enabled())h+=ranges::risen(h-sea,x,y,z);
    if constexpr(receiver){
        if(plates::pelagos().bed)h+=hardbed::height(ridge-summit,apron,weathering,evolved);
        const auto pool=settled?shore:basin::get(x,y,z,evolved);
        return pool.rim>0.?sea+pool.floor(h-sea,(ridge-summit)/height[6],summit):h;
    }
    return std::floor(h*256.+.5)/256.;
}
#else
;
#endif
inline double elevation(double x,double y,double z){return datum<false>(x,y,z);}
// The prepass samples four points per transect. Keep the 64-bit
// lattice recurrence and quantise only the final height, like the pilot.
// The camera kernel's 8/16-wide floating-point width is independent.
namespace section {
using D = double __attribute__((vector_size(32)));
using Q = uint32_t __attribute__((vector_size(16)));
using S = int32_t __attribute__((vector_size(16)));
template<class D,class Q,class S> struct Row{
    static constexpr int lanes=sizeof(D)/sizeof(double);
    static D floor4(D x){
#ifdef __AVX512F__
        if constexpr(lanes==8)return _mm512_floor_pd(x);
        else
#endif
        return __builtin_ia32_roundpd256(x,1);
    }
    static D root4(D x){
#ifdef __AVX512F__
        if constexpr(lanes==8)return _mm512_sqrt_pd(x);
        else
#endif
        return __builtin_ia32_sqrtpd256(x);
    }
    static D limit4(D x){return x<0.?D{}:(x>1.?1.:x);}
    static D cubic(D x){return x*x*(3.-2.*x);}
    static Q codes(D x){return (Q)__builtin_convertvector(x,S);}
    static D hash(Q x){
        Q bits=(x^(x>>15))*0x27d4eb2du;
        return __builtin_convertvector((S)bits,D)*double(oneBit);
    }
    static D lattice(Q seed,D x,D y,D z){
        D a=hash(seed),b=hash(seed+pitchX),c=hash(seed+pitchY),d=hash(seed+pitchX+pitchY);
        seed+=pitchZ;
        D e=hash(seed),f=hash(seed+pitchX),g=hash(seed+pitchY),h=hash(seed+pitchX+pitchY);
        D u=cubic(x),v=cubic(y),w=cubic(z);
        D p=a+(b-a)*u,q=c+(d-c)*u,r=e+(f-e)*u,s=g+(h-g)*u;
        D l=p+(q-p)*v,m=r+(s-r)*v;
        return l+(m-l)*w;
    }
    // The absolute support and signed tie order are identical to the
    // scalar radial pair in arete.hpp. Only height contributes to this bank.
    static D crest4(Q seed,D x,D y,D z,bool province){
        D value{},weight{};
        auto radial=[&](Q key,D x,D y,D z){
            Q q=(key^(key>>16))*0x7feb352du;
            q=(q^(q>>15))*0x846ca68bu;q=q^(q>>16);
            auto at=[&](int n){return (__builtin_convertvector((q>>n)&255u,D)-127.5)*(1./128);};
            D h=(.5-x*x)-(y*y+z*z);
            D a=h>0.?h:D{},f=a*a;
            D p=.71*at(0)+x*(.91*at(8))+y*(.91*at(16))+z*(.91*at(24));
            value+=p*f;weight+=f;
        };
        auto pair=[&](Q key,D x,D y,D z){
            radial(key,x,y,z);
            D a=x<0.?-x:x,b=y<0.?-y:y,c=z<0.?-z:z;
            auto fx=(a>b)&(a>c),fy=(b>c)&~fx;
            D dx=fx?(x<0.?-1.:1.):0.;
            D dy=fy?(y<0.?-1.:1.):0.;
            D dz=(fx|fy)?0.:(z<0.?-1.:1.);
            key+=codes(dx)*pitchX+codes(dy)*pitchY+codes(dz)*pitchZ;
            radial(key,x-dx,y-dy,z-dz);
        };
        D i=x>.5?1.:0.,j=y>.5?1.:0.,k=z>.5?1.:0.;
        pair(seed+codes(i)*pitchX+codes(j)*pitchY+codes(k)*pitchZ,x-i,y-j,z-k);
        pair(seed+0x68281ff5u,x-.5,y-.5,z-.5);
        D v=value*(1./weight);
        if(province)return .0887+.434*v;
        D u=v-.098;
        return .328+.455*v-.887*root4(u*u+.0016);
    }
    __attribute__((noinline)) static D solve(D x,D y,D z,D* authority=nullptr){
        D scale=R/root4(x*x+y*y+z*z);
        x*=scale;y*=scale;z*=scale;
        D h=D{}+7590.,warp{},plate{},ridge{},evolved{},summit{},apron{};
        bool pinned=false;
        for(int q=0;q<lanes;q++){
            evolved[q]=lithosphere::steer(x[q],y[q],z[q]);
            pinned|=evolved[q]!=1.;
        }
        for(int k=0;k<9;k++){
            const auto& b=basis[k];
            double w=wavelength[k]<0?-wavelength[k]*R:wavelength[k];
            D u=(x*b[0]+y*b[1]+z*b[2])/w+.391*warp;
            D v=(x*b[3]+y*b[4]+z*b[5])/w-.277*warp;
            D l=(x*b[6]+y*b[7]+z*b[8])/w+.197*warp;
            D i=floor4(u),j=floor4(v),m=floor4(l);
            Q p=codes(i)*pitchX+codes(j)*pitchY+codes(m)*pitchZ+uint32_t(6420+k*231)*0x29184e6du;
            if(!pinned&&(k==2||types[0][k]==5))warp=crest4(p,u-i,v-j,l-m,k==2);
            else {
                D value=lattice(p,u-i,v-j,l-m);
                switch(types[0][k]){
                    case 1:
                        warp=.53-1.42*root4(value*value+.0025);
                        if(k==2){
                            D alt=crest4(p,u-i,v-j,l-m,true);
                            warp=evolved==1.?alt:(evolved>0.?warp+evolved*(alt-warp):warp);
                        }
                        break;
                    case 5:{
                        D t=limit4(1.-1.17*root4(value*value+.0016));
                        warp=t*t*t-.314;
                        D alt=crest4(p,u-i,v-j,l-m,false);
                        warp=evolved==1.?alt:(evolved>0.?warp+evolved*(alt-warp):warp);
                        break;
                    }
                    case 7:{
                        D t=value*3.1,f=t-floor4(t);
                        warp=value+.221*(cubic(limit4((f-.281)*2.21))-f);break;
                    }
                    case 8:warp=.68*value-.54*root4(value*value+.0009)+.14;break;
                    default:warp=value;
                }
            }
            h+=warp*height[k];
            if(k<4)plate+=warp*basinWeight[k];
            if(k>=3&&k<=6)ridge+=warp*height[k];
            if(k==5)summit=ridge;
            if(k>=7&&plates::pelagos().bed)apron+=warp*height[k];
        }
        h+=basinDepth*(cubic(limit4((plate-basinEdge)/basinRange))-1.);
        D ex=x*1.e-7,ey=y*1.e-7,ez=z*1.e-7;
        D band=ey+.074*ex-.053*ez+.147*ex*ez+.068*ey*(ex*ex-ez*ez);
        D lat=band<0.?-band:band;
        D a=(lat-.191)/.166,b=(.775-lat)/.174;
        h+=cubic(limit4(a<b?a:b))*(1800.*cubic(limit4((plate-.046)/.257))-790.);
        for(int i=0;i<lanes;i++){
            h[i]+=lithosphere::adjust(x[i],y[i],z[i],ridge[i]+apron[i]);
            h[i]+=fan::add(x[i],y[i],z[i],h[i],summit[i],ridge[i],evolved[i]);
            if(fan::incision::drainage&&h[i]>8047.)
                h[i]-=fan::incision::scour(h[i],basin::get(x[i],y[i],z[i],evolved[i]));
        }
        if(valleys::on())for(int i=0;i<lanes;i++)h[i]+=valleys::height(x[i],y[i],z[i]);
        if(ranges::enabled())for(int i=0;i<lanes;i++)h[i]+=ranges::risen(h[i]-sea,x[i],y[i],z[i]);
        if(authority)*authority=evolved;
        return floor4(h*256.+.5)/256.;
    }
};
inline D limit4(D x){return Row<D,Q,S>::limit4(x);}
inline D root4(D x){return Row<D,Q,S>::root4(x);}
inline D elevation4(D x,D y,D z,D* authority=nullptr){
    return Row<D,Q,S>::solve(x,y,z,authority);
}
}
#ifdef __AVX512F__
namespace bulk {
using D = double __attribute__((vector_size(64)));
using Q = uint32_t __attribute__((vector_size(32)));
using S = int32_t __attribute__((vector_size(32)));
inline D elevation4(D x,D y,D z,D* authority){
    return section::Row<D,Q,S>::solve(x,y,z,authority);
}
}
#else
namespace bulk=section;
#endif
constexpr int cells=55243,limit=cells*span;
constexpr double scaleFace=limit*1.41421356237309504880;
inline void fold(int& face,int& i,int& j){
    // Crossing a cube edge rotates a cell by exactly a quarter turn.
    // The local neighbourhood and all spill directions rotate together.
    auto edge=[](int t){return t< -cells||t>=cells;};
    for(int t=0;t<2&&(edge(i)||edge(j));++t){
        bool first=edge(i);
        int a=first?i:j,over=a<0?-cells-1-a:a-cells;
        int replacement=(face&1)?-cells+over:cells-1-over;
        face=2*((face/2+(first?1:2))%3)+(a<0);
        if(first){i=j;j=replacement;}
        else{j=i;i=replacement;}
    }
}
inline double project(double x,double z){return scaleFace*x/std::sqrt(x*x+z*z);}
inline float whole(double x){return float(std::floor(x*(1./32))*32.);}
// Water that runs off a cell in a mean year. Same climate anomaly and runoff budget as the pilot's surface.
inline double runoff(double x,double y,double z,double h){
    const double cx=x/R,cy=y/R,cz=z/R;
    const double latitude=std::abs(cy+.074*cx-.053*cz+.147*cx*cz+.068*cy*(cx*cx-cz*cz));
    const double heat=fade((latitude-0.211)/0.172)*fade((.738-latitude)/.233);
    const double equator=fade((.169-latitude)/.128);
    const double temperate=fade((latitude-.628)/.166)*fade((1.03-latitude)/.162);
    const double lift=fade((h-sea-571.)/1410.);
    const double supply=1.55+1.2*equator+1.24*temperate-heat*(1.41-0.146*lift);
    return (1.15-.7*std::abs(y)/R)*supply*ranges::soaked(x,y,z);
}
struct Node {
    double x,y,z,h,rain,limit=sea,tie=0.;
    double head=0.,slope=0.,drop=0.,water=0.,cut=0.,deposit=0.;
    int receiver=-1,parent=-1;
    uint32_t code=0;
    bool established=false;
    // Quantise only the material fraction. Rain remains gross. The
    // rainfall units already express a full reference cell supply.
    uint16_t limestone=0;
    double recharge()const{
        return (double(limestone)/65535.)*std::min(.94*rain,2.75);
    }
    double openingHead()const{
        return std::max(limit,head-4.5);
    }
    // A spring needs enough pressure to reach the uncut surface.
    // The full 0.28515625 m head step of the spill solve opens it
    // continuously. No confined water is pumped out of a closed pit.
    double release(uint16_t upstream,double pressure)const{
        if(receiver<0&&h>sea&&limit==sea)return 0.;
        bool outlet=h<=sea||tie<0.||(limit>sea&&h<=limit+4.5);
        double loss=outlet?1.:1.-double(limestone)/(upstream?double(upstream):65535.);
        return std::max(0.,loss)*fade((pressure-openingHead())/.28515625);
    }
    void locate(int face,int i,int j){
        fold(face,i,j);
        code=uint32_t(i)*0x793f5b77u+uint32_t(j)*0x62d2cbb3u+uint32_t(face)*0x27bb2ee7u;
        double a=(i+.5+.552*(random01(code)-.5))*span;
        double b=(j+.5+.552*(random01(code+0x2da1982bu)-.5))*span;
        double u=a/std::sqrt(scaleFace*scaleFace-a*a);
        double v=b/std::sqrt(scaleFace*scaleFace-b*b);
        double w=R/std::sqrt(1.+u*u+v*v);
        double point[3];int axis=face/2;
        point[(axis+1)%3]=u*w;point[(axis+2)%3]=v*w;point[axis]=(face&1)?-w:w;
        x=point[0];y=point[1];z=point[2];
    }
    void absorb(double h0,double authority,double dryHead=0.){
        const double cover=karst::cover(x,y,z);
        limestone=uint16_t(std::floor(65535.*std::clamp(cover,0.,1.)+.5));
        // Pin the hydraulic head before routing. The standard water
        // offset is 4.5 m below node head, so raise the head datum by
        // that offset wherever the lake controls the reach.
        const double stage=basin::boundary(x,y,z,authority);
        const auto pool=stage>0.?basin::get(x,y,z,authority):basin::Pool{};
        // Give the crest its physical fall direction without adding a
        // new spill to the minimax flood. Rain on a dry bank still feeds
        // the adjacent stream. Direct rainfall into a lake stays there.
        const bool flooded=stage>0.&&h0<sea+stage;
        limit=sea+stage;
        h=stage>0.?std::max(h0,limit+4.5):h0;
        if(dryHead>0.)h=std::max(h,dryHead);
        // A flat impounded reach drains toward its submerged side.
        // Only break equal-head ties. The free surface stays level.
        tie=stage>0.&&h<=limit+4.5?(pool.brim>0?pool.rim:1.):0.;
        rain=h<sea||flooded?0.:(.71+.58*random01(code+0x48a593d3u))*runoff(x,y,z,h);
    }
};
struct Cargo{double q=0.,load=0.;law::Basin basin;};
// Rise in a solved catchment is split into drag over a shallow bed,
// critical flow at local steps and dissipation in the plunge pools.
// Fractions are in the projected active reach, before the estuary.
// A waterfall is a lateral flow problem. At a control section of
// critical depth h, discharge per unit width is sqrt(g*h^3).
// Solve a common upstream energy level over the resistant bed.
// Impacts lower and drive the loaded parts of the lip upstream.
// Excavated strips then capture more flow during the next flood.
// Resolve the energy loss and sediment flux along the available
// bedrock reach before compressing the persistent controls for ray use.
// Index 0 is distributed bottom drag, 1 is the count of control points.
// Each control retains its normalized position, run, drop and free fraction.
IN_FRAME std::array<double,18> controls(uint32_t key,double head,double length,double width,
      double dock,double leave,double critical,const std::array<double,6>& rock,double load,double level,bool wetted)
#ifdef PART_FRAME
{
    constexpr int n=15;
    std::array<double,18> result{};
    if(head<=.00001){result[0]=head;return result;}
    double size=length*(1.-dock-leave),dx=size/n;
    double hc=critical*critical/9.81;
    // Keep the five measured stretches of the thalweg. Positive loss
    // is distributed between these stretches, with a small allowance
    // for the unsurveyed channel floor. A buried sill is never uphill.
    double reach[5],loss=0.,rough=0.;
    for(int i=0;i<5;i++){
        reach[i]=std::max(0.,rock[i]-rock[i+1]);
        loss+=reach[i];
        if(i>0)rough+=std::abs(reach[i]-reach[i-1]);
    }
    const double texture=fade(rough/(loss+3.*hc));
    const double friction=.032+.025*texture+.013*fade(load/27.);
    const double drag=9.81*friction*friction/std::cbrt(hc);
    const double roughness=.61+.46*texture;
    const double gentle=std::min(.012,.0024+.28*drag);
    const double pool=std::min(head,size*gentle);
    result[0]=pool;
    if(head<=pool+.00001){result[0]=head;return result;}
    double resistance[n],drop[n],rain[n],erosion[n+1],power[n];
    double den=0.;
    for(int i=0;i<n;i++){
        uint32_t seed=key+i*0x3c6ef372u;
        int cell=i/3;
        double measured=(reach[cell]+.26*hc)/(loss+1.3*hc);
        double fracture=random01(seed+0x567947cdu);
        double bands=random01(key+uint32_t(cell)*0xd6e8feb9u);
        resistance[i]=.53+.67*bands+.35*fracture;
        rain[i]=(.76+.41*fracture)*drag;
        drop[i]=(.14/n+.86*measured/3.)*(.76+.31*fracture+.17*bands);
        den+=drop[i];
        power[i]=0.;
    }
    for(int i=0;i<n;i++)drop[i]*=head/den;
    for(int epoch=0;epoch<7;epoch++){
        double depth=hc*(.78+.73*random01(key+epoch*0x89e18257u));
        double carrying=.053+.43*fade(load/17.);
        double head0=1.5*depth;
        erosion[0]=0.;
        // The supercritical branch conserves unit discharge. Energy
        // gained from bed fall drives the flow until a hydraulic jump
        // transfers momentum into a deep, slower receiving pool.
        for(int i=0;i<n;i++){
            double available=head0+drop[i];
            double sink=std::min(available-1.5*depth,dx*rain[i]);
            double e=(available-sink)/depth;
            // Factor the specific-energy cubic about the critical
            // state. Its first derivative vanishes at v=1.
            // (v-1)^2 * (v+2) = 2v * (e-1.5)
            double excess=std::sqrt(std::max(0.,2.*(e-1.5)));
            double first=excess*(.579+(.421*excess)/(excess+2.318));
            double v=1.+excess*std::sqrt((1.+first)/(3.+first));
            for(int j=0;j<2;j++){
                double v2=v*v;
                double change=(.5*v2+1./v-e)/std::max(.00001,v-1./v2);
                v=std::max(1.,v-change);
            }
            double mobile=depth/v;
            double froude=v*v*v;
            double conjugate=.5*mobile*(std::sqrt(1.+8.*froude)-1.);
            double jump=conjugate-mobile;
            double dissipated=(jump*jump*jump)/(4.*mobile*conjugate);
            double receiving=i+1<n?drop[i+1]:0.;
            double ready=fade((.78*depth+.87*drop[i]-receiving)/(1.11*depth+.44*drop[i]));
            double loss=dissipated*ready;
            head0=std::max(1.5*depth,available-sink-loss);
            double shear=drop[i]/dx;
            double impact=loss/depth;
            double capacity=(.135+.81*shear+.416*impact)*roughness;
            double difference=capacity-carrying;
            double rock=(.061*std::max(.0,difference)+.09*impact)*std::min(1.35,1./resistance[i]);
            double settle=.137*std::max(.0,-difference);
            carrying=std::max(.0,carrying+rock-settle);
            erosion[i+1]=depth*std::min(1.34,rock-settle);
            power[i]+=loss;
        }
        // Keep both graph nodes fixed. Share line-integrated changes
        // between adjacent stations and preserve the available head.
        erosion[n]=0.;den=0.;
        for(int i=0;i<n;i++){
            drop[i]=std::max(1.e-7,drop[i]+erosion[i+1]-erosion[i]);
            den+=drop[i];
        }
        for(int i=0;i<n;i++)drop[i]*=head/den;
    }
    // Extract the dominant hydraulic jumps. Successive release points
    // compete for a recovery length proportional to the wetted width.
    // Flat cells and background friction do not generate free jets.
    double peak[4],pos[4],height[4],moment[4];
    int count=0;
    for(int k=0;k<4;k++){
        double best=-1.;int selected=0;
        for(int i=0;i<n;i++){
            double at=(i+.5)*(1./n);
            double value=drop[i]+.116*power[i];
            for(int j=0;j<count;j++){
                double separation=std::abs(at-pos[j])*size;
                value*=fade((separation-.52*width-1.6)/(.97*width+2.2));
            }
            if(value>best){best=value;selected=i;}
        }
        if(k>0&&best<std::max({.27*peak[0],.69*hc,1.24*head/n}))break;
        peak[k]=best;pos[k]=(selected+.5)*(1./n);count++;
    }
    for(int i=1;i<count;i++)for(int j=0;j<i;j++)if(pos[i]<pos[j]){
        std::swap(pos[i],pos[j]);
        std::swap(peak[i],peak[j]);
    }
    for(int i=0;i<count;i++){height[i]=0.;moment[i]=0.;}
    for(int i=0;i<n;i++){
        double t=(i+.5)*(1./n);
        int k=0;
        while(k+1<count&&t>.5*(pos[k]+pos[k+1]))k++;
        height[k]+=drop[i];
        moment[k]+=t*drop[i];
    }
    result[1]=count;
    for(int i=0;i<count;i++){
        double h=height[i]*(1.-pool/head);
        double at=.68*pos[i]+.32*moment[i]/height[i];
        double a=i==0?0.:.5*(pos[i-1]+pos[i]);
        double b=i+1==count?1.:.5*(pos[i]+pos[i+1]);
        double interval=(b-a)*size;
        double focus=fade((peak[i]*n/head-1.14)/2.54);
        // An abrupt, resistant step can ventilate a jet. A steep
        // valley without a sill carries a bed-attached chute. Let the
        // measured shoulders decide which solution is applicable.
        int cell=std::min(4,int(at*5.));
        double steep=reach[cell];
        double shoulder=.5*(reach[std::max(0,cell-1)]+reach[std::min(4,cell+1)]);
        double knick=fade((steep-shoulder)/(.47*steep+hc));
        double roll=fade((h/hc-1.23)/2.32)*fade((h/interval-.072+.053*focus)/.163);
        roll*=.44+.56*(.23*focus+.77*knick);
        double jet=std::max(.351*h,(1.08+.17*focus)*critical*std::sqrt(2.*h/9.81));
        double free=fade((roll-.26)/.33);
        // The receiving roller requires a finite capture length. At
        // fixed unit discharge depth is hc/speed, Froude^2 = speed^3.
        // Include part of the conjugate depth in the resolved runout.
        double speed=std::sqrt(1.+2.*h/hc);
        double capture=.5*hc*(std::sqrt(1.+8.*speed*speed*speed)-1.)/speed;
        double run=std::min(.89*interval,(1.-free)*.956*interval+free*(jet+.61*capture));
        // An attached chute has to carry the discharge over rough
        // rock. Cap the mean grade by the Manning friction slope of
        // a sheet travelling at about 2.4 times critical velocity.
        if(!wetted||float(h)<.79f||float(roll)<.59f)
            run=std::min(.89*interval,std::max(run,h/(18.51*drag)));
        double margin=(interval-run)*.113/size;
        double start=std::clamp(at-(.68-.24*roll)*run/size,a+margin,b-margin-run/size);
        // An unsupported pool must drain before it leaves the
        // surveyed valley. Use x^2 as a conservative lower bound on
        // the falling fraction, then restrict each crest to its slot.
        for(int j=1;j<=4;j++){
            const double t=(j/5.-dock)*length/size;
            if(t<=a||t>=b)continue;
            const double excess=level-pool*fade(t)-rock[j]-1.5*hc;
            if(excess<=0)continue;
            const double bound=t-std::sqrt(std::min(1.,excess/h))*run/size;
            start+=fade(excess/(hc+.075*h))*(std::clamp(bound,a+margin,start)-start);
        }
        level-=h;
        result[2+i*4]=dock+start*size/length;
        result[3+i*4]=run/length;
        result[4+i*4]=h;
        result[5+i*4]=roll;
    }
    return result;
}
#else
;
#endif
#include "plunge.hpp"
struct Rim {
    static constexpr int n=19;
    static constexpr int wing=16,span=n+2+2*wing;
    mutable float shift[span],run[span],ridge[span],jet[n];
    // Feed the optical survey with the same integrated strip discharges
    // used by the plunge solver. A dry guard lets the complete spline
    // kernel read either abutment without using a fictitious edge flux.
    mutable float tributary[span]{};
    // A cross section of the retreating buttress. The fractional
    // streamwise displacement is zero at both neighbouring controls.
    // Flood pulses abrade the toe, saturate jointed courses and pluck
    // overhung ledges when the flexural reserve has been exhausted.
    static constexpr int beds=12;
    struct Panel { float face[(beds+1)*span]{}; };
    mutable std::unique_ptr<Panel> panel;
    void spall()const{
        auto result=std::make_unique<Panel>();
        double previous[span]{};
        double energy=.52+.43*fade(relief*1.67);
        for(int k=beds-1;k>0;k--){
            uint32_t layer=key+0x9be4e37bu+uint32_t(k)*0x7192fb25u;
            double joint=random01(layer+0xdb1f778fu);
            double cement=.23+.59*random01(layer+0xa926bd9bu);
            double saturation=0;
            double pulse=.67+.31*random01(layer+0x8c86a401u);
            for(int i=0;i<span;i++){
                double panel=i*(.18+.31*joint)+.17*random01(layer+0xf26a230bu);
                uint32_t code=layer+uint32_t(panel)*0x54d91c87u;
                double block=random01(code+0xa0912be3u);
                double breakage=random01(code+uint32_t(i)*0xd6e8feb9u);
                double strength=.63*cement+.27*block+.10*breakage;
                double spill=fade(.91-1.42*ridge[i]);
                saturation=.52*saturation+.48*spill;
                double moment=.61*previous[i]+.13*(saturation+spill);
                double wear=0,under=0;
                for(int j=0;j<4;j++){
                    // Later events act on a weathered, less confined
                    // joint. Competing support is the bed below.
                    double load=pulse*(.29+.79*energy)*(1.+.34*moment);
                    double loss=std::max(0.,load-.94*strength);
                    under+=loss*(.27+.14*breakage);
                    double pressure=moment+under;
                    double collapse=pressure>(.195+.79*strength*strength)?.57*under:0.;
                    under-=collapse;
                    wear+=collapse+.029*loss;
                }
                previous[i]=wear+under;
                double attack=.19*(.49-strength)+.108*(wear+under-.31);
                double last=result->face[(k+1)*span+i];
                // Bound the derivative of cubic interpolation. Even
                // the softest course cannot fold over another station.
                double step=.399/beds;
                attack=std::clamp(attack,last-step,last+step);
                result->face[k*span+i]=float(std::clamp(attack,-k*step,k*step));
            }
        }
        // A tall buttress has limited lateral support. Scale the
        // unsupported displacement by section aspect before sampling.
        for(auto& d:result->face)d=float(d*stability);
        panel=std::move(result);
    }

    mutable std::once_flag poolGate;
    mutable std::atomic<bool> flowing{false};
    mutable std::shared_ptr<const plunge::Field<>> pool;
    // The eroded lip can translate the entire receiving jet outside
    // a pool centred at the nominal end of the run. Follow its discharge
    // centroid. Bound the shift to keep every impact between -.06 and
    // .89 channel widths, safely inside the finite-volume source grid.
    mutable float landing=0.f;
    void locatePool()const{
        double lo=2.,hi=-2.,weight=0.,moment=0.;
        for(int i=0;i<n;++i){
            double x=double(shift[wing+i+1])+run[wing+i+1]-1.;
            lo=std::min(lo,x);
            hi=std::max(hi,x);
            weight+=jet[i];
            moment+=jet[i]*x;
        }
        // The crest fit limits the total spread to at most
        // .796 * 18/16 widths including the two wing intervals.
        double left=hi-.89*ratio,right=lo+.06*ratio;
        double mean=moment/std::max(weight,1.e-12);
        landing=float(left<=right?std::clamp(mean,left,right):.5*(lo+hi));
    }
    plunge::Source initial(float velocity,float impact,float reach)const{
        resolve();
        plunge::Source q{};
        q.key=key;q.width=16.f/scale;q.critical=velocity;q.speed=impact;q.length=reach;
        // Integrate the displaced sheet across each receiving cell.
        // Cell faces in release coordinates are shared exactly, so no
        // strip disappears when the lip deflects it into a neighbour.
        double left=-.5;
        for(int i=0;i<n;++i){
            double right=i+.5;
            if(i+1<n)right-=(double(carry[i])+carry[i+3]+
                             23.*(double(carry[i+1])+carry[i+2]))/48.;
            double supply=0.,speed=0.,toe=0.,bed=0.;
            for(int j=std::max(0,int(left+.5));j<n&&j-.5<right;j++){
                double width=std::min(j+.5,right)-std::max(j-.5,left);
                double incoming=width*jet[j];
                supply+=incoming;
                speed+=incoming*run[wing+j+1];
                toe+=incoming*(double(shift[wing+j+1])+run[wing+j+1]-1.);
                bed+=width*ridge[wing+j+1];
            }
            q.jet[i]=float(supply);
            q.bed[i]=float(bed/(right-left));
            q.launch[i]=supply>0.?float(speed/supply):run[wing+i+1];
            q.impact[i]=supply>0.?float(toe/supply):shift[wing+i+1]+run[wing+i+1]-1.f;
            left=right;
        }
        for(float& x:q.impact)x-=landing;
        return q;
    }
    __attribute__((noinline)) void inundate(float velocity,float impact,float reach)const{
        std::call_once(poolGate,[&]{
            auto next=std::make_shared<plunge::Field<>>();
            next->solve(initial(velocity,impact,reach));
            pool=std::move(next);
            flowing.store(true,std::memory_order_release);
        });
    }
    const auto& flood(float velocity,float impact,float reach)const{
        if(!flowing.load(std::memory_order_acquire))inundate(velocity,impact,reach);
        return pool;
    }
    mutable std::once_flag ready;
    mutable std::atomic<bool> complete{false};
    uint32_t key=0;
    double reserve=0,tail=0,ratio=0,dip=0,stability=1,length=0;
    double pressure=0,undercut=0;
    inline void resolve()const{
        if(!complete.load(std::memory_order_acquire))commit();
    }
    __attribute__((noinline)) void commit()const{
        std::call_once(ready,[this]{
            lowerLip();
            condition();
            locatePool();
            transport();
            spall();
            complete.store(true,std::memory_order_release);
        });
    }
    // The total run supplied by the jump solver includes the roller.
    // clock is the ratio of total run to the ballistic length supported
    // by the measured release speed. Its bound leaves a nonnegative
    // slope throughout the matching quintic.
    float clock=1,roller=2,joint0=1.75f,joint1=2.75f,launch=0;
    void release(double speed,double length,double drop){
        this->length=length;
        double ratio=std::clamp(speed*std::sqrt(2.*drop/9.81)/length,0.64,1.);
        clock=float(1./ratio);
        launch=float(length*ratio/std::sqrt(2.*drop/9.81));
        roller=float(1./(1.-.5*ratio));
        double a=1./ratio-.5;
        joint0=float(2.25-a);
        joint1=float(4.5-3.*a-a*a);
    }
    float scale=0,before=0,after=0,relief=0;
    void evolve(uint32_t key,double width,double critical,double drop,double reserve,double tail,double ratio,double slant=0.){
        pressure=16.*critical*critical/(9.81*width);
        undercut=.069+.23*fade((drop/width-.31)/.64);
        double head0=critical*critical/9.81;
        double depth=std::min(.28*drop,head0);
        scale=float(16./width);
        relief=float(std::min((.92+.17*width/(width+drop))*depth,.21*drop));
        before=float(-reserve-.37*std::min(.75,reserve));
        after=float(1.+tail+.22*std::min(.75,tail));
        dip=slant;
        stability=width/std::sqrt(width*width+4.*drop*drop);
        this->key=key;this->reserve=reserve;this->tail=tail;this->ratio=ratio;
    }
    // The lip is a cubic spline over sixteen lateral intervals. Sum
    // adjacent half-intervals connected to the thread of deepest water.
    // Once a dry rib blocks a sector, land beyond it contributes no
    // aperture. The narrower bank controls the common contraction.
    // Each half-sector holds its signed distance to the nearest
    // opening through the eroded lip. A tie drains towards the main
    // thalweg. Both directions use the same cubic profile as pressure.
    mutable float throat[33],clearance[33];
    mutable float contraction=0,coreLeft=16,coreRight=16;
    // The local normal to the retreating crest turns the incident
    // sheet. Exchange transverse momentum between neighbours according
    // to their measured unit discharge. Bound the displacement slope
    // so the launch coordinate remains single valued during the fall.
    mutable float carry[n+2];
    void transport()const{
        const double run=length*scale;
        double low[n]{},high[n]{},v[n]{};
        auto cap=[&](int i){
            double k=std::abs(i-9);
            return std::min(.26*run,.39*std::max(0.,std::min(k+.85,8.-k)));
        };
        auto q=[&](int i){return double(jet[i]);};
        auto crest=[&](int i){return double(shift[i+1+wing]);};
        for(int i=1;i<n-1;i++){
            double c=cap(i);
            if(c==0.)continue;
            double cross=(q(i+1)-q(i-1))/(q(i+1)+q(i-1)+.5*q(i)+.5);
            double tilt=.5*run*(crest(i+1)-crest(i-1));
            double wanted=run*(-.11*cross-.31*tilt-.44*dip);
            v[i]=c*wanted/std::sqrt(c*c+wanted*wanted);
        }
        for(int pass=0;pass<5;pass++){
            for(int i=1;i<n-1;i++){
                double a=2.*(.15+q(i-1)),b=1.+.8*q(i),c=2.*(.15+q(i+1));
                low[i]=(v[i-1]*a+v[i]*b+v[i+1]*c)/(a+b+c);
            }
            for(int i=1;i<n-1;i++)v[i]=std::clamp(low[i],-cap(i),cap(i));
        }
        for(int i=1;i<n;i++){
            low[i]=std::min(v[i],low[i-1]+.39);
            high[i]=std::max(v[i],high[i-1]-.39);
        }
        carry[0]=carry[1]=carry[n]=carry[n+1]=0.f;
        for(int i=n-2;i>0;i--){
            low[i]=std::min(low[i],low[i+1]+.39);
            high[i]=std::max(high[i],high[i+1]-.39);
            carry[i+1]=float(.5*(low[i]+high[i]));
        }
    }
    void condition()const{
        throat[16]=0;
        // A rock rib can split the aperture well inside either bank.
        // Measure the distance to the half-open contour of the same
        // sampled ridge as jetOpen. Keep the two steering passes intact.
        float lip[33];
        lip[16]=(ridge[wing+9]+4.f*ridge[wing+10]+ridge[wing+11])*(1.f/6.f);
        for(int dir:{-1,1}){
            auto at=[&](int i){return double(ridge[wing+10+dir*i]);};
            double open=1.,area=0.;
            for(int j=0;j<8;j++){
                double a=at(j-1),b=at(j),c=at(j+1),d=at(j+2);
                double mid=(a+d+23.*(b+c))/48.;
                double end=(b+d+4.*c)/6.;
                open=std::min(open,fade((-.042-mid)/.156));area+=open;
                open=std::min(open,fade((-.042-end)/.156));area+=open;
                lip[16+dir*(2*j+1)]=float(mid);
                lip[16+dir*(2*j+2)]=float(end);
                throat[16+dir*(2*j+1)]=float(mid>-.03);
                throat[16+dir*(2*j+2)]=float(end>-.03);
            }
            contraction=std::max(contraction,float(std::log(16./std::max(1.,area))));
        }
        constexpr float edge=.5f/4.42f-.069f;
        const float spacing=.5f/scale;
        for(int dir:{1,-1}){
            float room=0;
            for(int j=0;j<=32;j++){
                int k=dir>0?j:32-j;
                if(lip[k]>=edge)room=0;
                else if(j&&lip[k-dir]>=edge)
                    room=spacing*(edge-lip[k])/(lip[k-dir]-lip[k]);
                else if(j)room+=spacing;
                clearance[k]=dir>0?room:std::min(room,clearance[k]);
            }
        }
        // The narrowest wetted throat is 0.57 times the undisturbed
        // width. Select a connected slot inside it until the flow has
        // crossed the divide. Already released side jets then follow
        // their own opening without crossing an exposed rock rib.
        int left=6,right=26;
        while(throat[left])left++;
        while(throat[right])right--;
        coreLeft=float(left);
        coreRight=float(right);
        int last=-32;
        for(int j=0;j<=32;j++){
            if(!throat[j])last=j;
            throat[j]=float(last-j);
        }
        last=64;
        for(int j=32;j>=0;j--){
            if(!throat[j])last=j;
            if(last-j<-throat[j]||(last-j==-throat[j]&&j<16))throat[j]=float(last-j);
        }
    }
    IN_FRAME void lowerLip()const
#ifdef PART_FRAME
    {
        float* shift=this->shift+wing;
        float* run=this->run+wing;
        float* ridge=this->ridge+wing;
        double bed[n],work[n],cut[n],crest[n],change[n],cement[n];
        double grade=.41*dip+.18*(random01(key+0xa75f20aeu)-.5);
        double weather=.064+.132*random01(key+0x9de451cbu);
        double amp=.83+1.23*random01(key+0x973b57d5u);
        double gouge=.28+.64*random01(key+0x14df83bfu);
        double breakage=.11+.83*random01(key+0x44f7ef0fu);
        const double joint=.148+.374*random01(key+0x34a7db61u);
        const double phase=random01(key+0x7e9bf12du);
        double eta=0;
        for(int i=0;i<n;i++){
            uint32_t seed=key+i*0x3c6ef372u;
            double x=(i-9)*(1./8.);
            // Adjacent strips share fracture domains. Resistant rock
            // sheds sediment much more slowly than a fractured seam.
            const double site=i*joint+phase;
            const auto code=uint32_t(site);
            double block=random01(key+code*0x761db52fu);
            double next=random01(key+(code+1)*0x761db52fu);
            double fault=.31*random01(seed+0x56af892bu)+.69*(block+(next-block)*fade(site-code));
            cement[i]=fade((fault-.34)*2.87);
            // The pre-existing thalweg at the section centre carries
            // low flow even between coarse boulder jams.
            double thalweg=fade(1.-16.9*x*x);
            double knuckle=fade((fault-.421)*4.41);
            bed[i]=amp*(.862*x*x*x*x+2.89*(fault-.5)+.89*x*grade);
            bed[i]+=breakage*knuckle*2.35;
            bed[i]+=thalweg*(-.37-.77*bed[i]);
            work[i]=.47+.63*random01(seed+0xa8befaa1u)+.68*(1.-cement[i])+.14*thalweg;
            cut[i]=0.;
            eta=std::max(eta,bed[i]+1.);
        }
        // Keep the entrenched low-flow thalweg. The transverse
        // samples represent resistant shoulders and boulder jams,
        // outside the established route of the perennial creek.
        double low=bed[9];
        for(int i=1;i<n-1;i++)low=std::min(low,bed[i]);
        bed[9]=std::min(bed[9],low-.12);
        // The established groove is broader where the hydraulic depth
        // is large relative to a transverse strip. Its sides can differ
        // in hardness and the surveyed bed can dip across the channel.
        const double face=(bed[10]-bed[8])+.53*grade+.31*(cement[10]-cement[8]);
        const double shiftBed=.25*face/(1.+std::abs(face));
        const double armour=.24+.66/(1.+pressure);
        double under[n]{};
        bed[8]=std::min(bed[8],low+armour-shiftBed);
        bed[10]=std::min(bed[10],low+armour+shiftBed);
        // The channel is 16 control volumes wide at bankfull.
        for(int event=0;event<=11;event++){
            double supply=16.*(event>=10?1.:.68+1.63*random01(key+event*0x2da1982bu));
            for(int step=0;step<6;step++){
                double flux=0.,sensitivity=0.;
                for(int i=0;i<n;i++){
                    double head=std::max(0.,eta-bed[i]);
                    double wave=std::sqrt(head);
                    flux+=head*wave;sensitivity+=wave;
                }
                eta+=(supply-flux)/std::max(1.,1.5*sensitivity);
            }
            if(event==11)break;
            // A final flush can remove loose debris in the entrenched
            // thalweg. Re-solve at the same discharge after this cut.
            // At most 3 * .46^(3/2) is added to the trial flux, and
            // dQ/dh >= 1.5 * 16^(1/3), bounding the head loss by .248.
            if(event==10){
                const double sill=eta-.46;
                if(std::max({bed[8],bed[9],bed[10]})<=sill)break;
                for(int j=8;j<=10;j++)bed[j]=std::min(bed[j],sill);
                continue;
            }
            double debris[n]{};
            for(int i=1;i<n-1;i++){
                double head=std::max(0.,eta-bed[i]);
                double stress=std::max(0.,head-.14);
                double abrasive=work[i]*stress/(1.+.416*stress);
                double relax=(.059-.045*cement[i])*(bed[i-1]+bed[i+1]-2.*bed[i]);
                // A dry buttress is still attacked at its submerged toe.
                // Alternating floods erode the two flanks. A tall thin rib
                // fails in bending, leaving coarse debris on its wet sides
                // while the rest is carried out during the event.
                double left=std::max(0.,eta-bed[i-1]-head-.12);
                double right=std::max(0.,eta-bed[i+1]-head-.12);
                double torque=left/(1.+.43*left)+right/(1.+.43*right);
                under[i]=.96*under[i]+undercut*torque*pressure/(.2+pressure);
                double limit=.52+.36*cement[i]+.14*joint;
                double slump=under[i]>limit?.81*std::max(0.,std::max(left,right)-.23*(1.+cement[i])):0.;
                if(slump>0.){
                    under[i]=.2*limit;
                    double rubble=.16*slump/(left+right);
                    debris[i-1]+=rubble*left;
                    debris[i+1]+=rubble*right;
                }
                change[i]=relax-weather*abrasive-slump;
                crest[i]=.102*abrasive+.093*slump+.057*(cut[i-1]+cut[i+1]-2.*cut[i]);
            }
            for(int i=1;i<n-1;i++){
                bed[i]+=change[i]+debris[i];
                cut[i]+=crest[i];
            }
        }
        // A broad, well-supported shelf can scallop into adjacent
        // flood recesses. A high isolated pillar recedes en bloc.
        const double support=fade((stability-.17)/.57);
        double mean=0.;
        for(int i=1;i<n-1;i++)mean+=cut[i]*(1./17.);
        for(int i=0;i<n;i++){
            double head=eta-bed[i];
            jet[i]=float(std::max(.0,head)*std::sqrt(std::max(.0,head)));
            tributary[wing+i+1]=jet[i];
            // A ventilated jet travels horizontally at the critical
            // velocity while falling for sqrt(2*drop/g) seconds.
            double dist=std::clamp(std::sqrt(.25+.75*std::max(0.,head)),.73,1.39)*fade(head/.9)+.98*(1-fade(head/.9));
            double section=(i-9)*(1./8.);
            double edge=fade((1.219-std::abs(section))/.482);
            double retreat=(mean-cut[i])*(.149+.061*ratio)-.68*grade*section;
            retreat+=gouge*(section*section-.62);
            retreat+=.12*(1.-dist)+.079*(random01(key+i*0x7be1545du)-.5);
            dist=1.+edge*(dist-1.);
            // The eroded face can recede within the interval separating
            // adjacent pools. Leave room both for a convex rib and for
            // an undercut seam, even when the central jet is long.
            dist=std::min(dist,1.+(1.-.36*support)*(reserve+tail));
            double room=1.+reserve+tail-dist;
            double foot=std::clamp(edge*retreat,-reserve,std::max(-reserve,room-reserve));
            double rib=retreat+.423*gouge+.248*(cement[i]-.5)-.21*grade*section;
            double scallop=.5*room*(1.+edge*rib/std::sqrt(.079+rib*rib))-reserve;
            foot+=support*(scallop-foot);
            shift[i+1]=float(foot);
            run[i+1]=float(dist);
            ridge[i+1]=float((.33+edge*(std::clamp(.18-head,-1.13,1.26)-.33)));
        }
        // Adjacent strips share the same control and entrain their
        // neighbours. Bound lateral changes of the crest and impact
        // positions by the width of one transverse cell. Limiting both
        // positions also bounds shear midway through the free jet.
        // A left-to-right clamp lets the first abutment determine the
        // launch speed of unrelated strips. Share only the excess shear
        // between neighbours, and use both banks to close the envelope.
        const double leg=(.382+.23*support)*ratio/16.*1.3;
        for(int i=0;i<n;i++){
            work[i]=shift[i+1];
            cut[i]=work[i]+run[i+1];
        }
        auto relax=[&](double* x){
            for(int pass=0;pass<2;pass++){
                double prev=0.;
                for(int i=0;i<n;i++){
                    double g=i<n-1?x[i+1]-x[i]:0.;
                    double spread=.24*(g-std::clamp(g,-leg,leg));
                    x[i]+=spread-prev;
                    prev=spread;
                }
            }
            // Both bounds obey the slope limit. Their midpoint is
            // monotone and preserves every common translation, so the
            // lower bound on crest-to-landing separation survives too.
            crest[0]=change[0]=x[0];
            for(int i=1;i<n;i++){
                crest[i]=std::min(x[i],crest[i-1]+leg);
                change[i]=std::max(x[i],change[i-1]-leg);
            }
            for(int i=n-2;i>=0;i--){
                crest[i]=std::min(crest[i],crest[i+1]+leg);
                change[i]=std::max(change[i],change[i+1]-leg);
            }
            for(int i=0;i<n;i++)x[i]=.5*(crest[i]+change[i]);
        };
        relax(work);relax(cut);
        for(int i=0;i<n;i++){
            shift[i+1]=float(work[i]);
            run[i+1]=float(cut[i]-work[i]);
        }
        shift[0]=shift[1];shift[n+1]=shift[n];
        run[0]=run[1];run[n+1]=run[n];
        ridge[0]=ridge[1];ridge[n+1]=ridge[n];
        // Outside the wetted control, spill and spray erode a finite
        // width of dry cliff. Model the two abutments independently.
        // A hard cap can overhang the weakened layers until bending
        // failure. Neighbouring ribs share part of the load.
        for(int bank=0;bank<2;bank++){
            uint32_t seed=key+0x9fe5d24fu+bank*0x3d7ac1a5u;
            double hard[wing+1]{},scar[wing+1]{},weak[wing+1]{},tip[wing+1]{};
            double joint=.29+.43*random01(seed+0x717ef2a9u);
            for(int j=1;j<=wing;j++){
                double stone=random01(seed+uint32_t(j)*0x633be772u);
                double member=random01(seed+uint32_t(j/3)*0x32d41537u);
                hard[j]=.29+.76*(.33*stone+.67*member);
                weak[j]=.47+.96*random01(seed+uint32_t(j)*0xc118a221u);
            }
            for(int flood=0;flood<9;flood++){
                double stage=.57+.92*random01(seed+uint32_t(flood)*0x6a09e667u);
                for(int j=1;j<=wing;j++){
                    int next=std::min(j+1,wing);
                    double head=stage/(1.+(.108+.082*joint)*j);
                    double bend=std::max(0.,.5*(scar[j-1]+scar[next])-scar[j]);
                    double loss=.086*weak[j]*std::max(0.,head-.143*hard[j]);
                    double margin=tip[j]+loss+.18*bend;
                    // Flood pressure weakens basal support. Release a
                    // cap only when its unsupported moment is critical.
                    double limit=.079+.47*joint*hard[j]*hard[j];
                    double slump=margin>limit?.74*margin:0.;
                    tip[j]=margin-slump;
                    scar[j]+=slump+.163*loss;
                }
            }
            int root=bank?n+1:0,sign=bank?1:-1;
            double step=std::max(.038,std::min(.159,.077*ratio));
            double edge=shift[root],toe=edge+run[root];
            for(int j=1;j<=wing;j++){
                int k=root+j*sign;
                double sound=fade((hard[j]-.21)*1.48);
                double chip=std::min(1.,.51*scar[j]+1.31*tip[j]);
                double length=.959+.263*(1.-sound)+.18*chip;
                length=std::min(length,1.+reserve+tail);
                double lag=.578*sound+.657*fade(j*.168)-1.127*chip;
                double crest=std::clamp(lag,-reserve,std::max(-reserve,1.+tail-length));
                double lip=std::clamp(crest,edge-step,edge+step);
                double land=std::clamp(crest+length,toe-step,toe+step);
                // The interpolation hull cannot invert or overlap the
                // neighbouring pool. Keep finite slopes on both faces.
                land=std::max(land,lip+.958);
                land=std::min(1.+tail,land);
                shift[k]=float(lip);
                run[k]=float(land-lip);
                ridge[k]=float(.29+.817*sound-.23*chip);
                edge=lip;toe=land;
            }
            // Three equal controls close the B-spline with zero
            // slope and curvature as the bank meets the floodplain.
            for(int j=wing-1;j<=wing;j++){
                int k=root+j*sign;
                shift[k]=shift[k-sign];run[k]=run[k-sign];ridge[k]=ridge[k-sign];
            }
        }
    }
#else
    ;
#endif
};
struct Rapid {
    float start,inv,drop,roll,speed,adjust,work;
    float inlet=-1.f,outlet=2.f,edge=0.f;
    float before=2.f,after=1.79f;
    std::shared_ptr<Rim> rim;
};
struct Profile {
    float dock=0,scale=0,pool=0,critical=0;
    Rapid ledge[4]{};
    float recover=0;
    float split=0,grade0=0,grade1=0;
    int count=0;
    float lowerPool=0,approach=0,cut=0,dCut=0;
    float inlet=0,recovery=0;
};
template<class T> struct Stage {T water,neck,release,neckT,releaseT,fall,rapid,roller,air,crossT,open,runout,issued;};
struct Arc;
inline void endpoints(const Arc& arc);
// A tile is required to answer broad-phase point queries even when
// the camera never reaches its channels. Resolve the flood history only
// after entering one channel's physical support. Give each tile a stable
// arena so the acceleration bins traverse compact arc geometry.
struct Section {
    double from,to;
    std::once_flag gate;
    std::atomic<bool> ready{false};
    Profile path{};
    Stage<float> cap[2]{};
};
struct Arc {
    Vec base,rest,along,across;
    float length,inv;
    float level,dz,flow,df,sediment,ds;
    float x0,x1,y0,y1;
    float k0,k1,curve,estuary;
    uint32_t order;
    float jet,dJet;
    float opening=0;
    float rock[2]{},bankDip[2]{};
    // A lateral translation with zero velocity at both drainage nodes.
    // Retain the two independent surveyed moments for the flood solver.
    float sweep=0;
    float substrate[2]{};
    bool receiving=false,seaward=false,regional=false;
    // The low bit remembers saturation on a losing reach. The high
    // bit marks its first exposed bed with no wet incoming arm.
    enum Supply:uint8_t {dry=0,saturated=1,spring=3};
    Supply established=dry;
    Section* section=nullptr;
    float share=1.f,dShare=0.f;      // of the water that the solver's section carries, see river-law.hpp
    float soil=0.f,dSoil=0.f;        // 1 where the bed lies in loose ground, 0 on steep rock
    float spare=0.f,dSpare=0.f;      // how much wider the solver's bed is, in parts of the common width: its valley keeps that room
    law::Basin basin;      // derived at each station, outside the on-disk geometry
    float shoal=0.f;       // extra length to the receiving sea over a shallow bar
    inline void resolve()const{
        auto& state=*section;
        if(!state.ready.load(std::memory_order_acquire))commit(state);
    }
    IN_FRAME void commit(Section& state)const
#ifdef PART_FRAME
    {
        std::call_once(state.gate,[&]{
            state.path=Profile{};
            incise(state.from,state.to);
            endpoints(*this);
            state.ready.store(true,std::memory_order_release);
        });
    }
#else
    ;
#endif
    void incise(double from,double to)const{
        auto& path=section->path;
        if(flow+std::min(df,0.f)<29.f){
            path.cut=float(fade((std::abs(double(substrate[0])-sea-level)-5.)/45.));
            path.dCut=float(fade((std::abs(double(substrate[1])-sea-level-dz)-5.)/45.))-path.cut;
        }
        const double q=flow,s=std::sqrt(q),flux=q*(.283+.032*s)*share;
        const double width=2.*(double(jet)+.5*double(dJet))*std::min(21.,1.43+.936*s);
        const double u=std::cbrt(9.81*flux/width);
        const double span=double(length)/double(estuary);
        const double head=std::max(0.,from-to),grade=head/span;
        const double high=fade((grade-.022)/.089);
        // Keep both branches of a confluence at the receiving pool's
        // level while their wetted widths overlap at an acute angle.
        const double leave=std::min(.52,std::max(.74,.94/std::max(.1,double(opening)))*width/span);
        const double dock=std::min(.206,1.05*width/span)*(.91-.57*high);
        const double room=1.-dock-leave;
        const double a=std::clamp((from-rock[0]+1.2)/std::max(.001,head),0.,1.);
        const double b=std::clamp((from-rock[1]+1.2)/std::max(.001,head),0.,1.);
        // A free sheet needs a wet approach and a wet receiving pool.
        // Runoff varies linearly between nodes, so its lower endpoint
        // bounds the whole reach. Seasonal gullies still cut chutes.
        const bool wetted=fade((q+std::min(0.,double(df))-14.)/15.)>.94;
        path.dock=float(dock);path.scale=float(1./room);
        path.critical=float(u);
        path.lowerPool=receiving?float(1./leave):0.f;
        if(head>0.){
            path.split=float(1./(1.76+.118*width+.193*std::sqrt(head)));
            path.grade0=float(-.175*head-.52*head*a);
            path.grade1=float(-.557*head-.36*head*b);
        }
        // Bank-forming discharge acts over a width of substrate. A short
        // free jet contracts immediately, but the accumulated scour is
        // spread over a longer footprint. Broaden the shape while
        // preserving the integrated amplitude of a compact pulse.
        path.recover=float(span/(.65*width));
        if(head>0.){
            // Resolve the longitudinal rock profile only once per active
            // stream, across a full four-wide vector. Use the same rounded
            // origin, chord and curve as collision and water reflections.
            std::array<double,6> floor{substrate[0],0.,0.,0.,0.,substrate[1]};
            if(head>(.0024*span*room)){
                using D=section::D;
                D t=D{.2,.4,.6,.8}/double(estuary),b=t*(1.-t);
                D offset=b*((1.-t)*double(k0)-t*double(k1)+4.*b*(double(sweep)+double(curve)*(2.*t-1.)));
                auto pos=[&](float a,float r,float e,float l){
                    return (double(a)+double(r))+(t*double(length))*double(e)+offset*double(l);
                };
                D sample=section::elevation4(pos(base.x,rest.x,along.x,across.x),
                    pos(base.y,rest.y,along.y,across.y),pos(base.z,rest.z,along.z,across.z));
                for(int i=0;i<4;i++)floor[i+1]=sample[i];
            }
            auto stage=controls(order,head,span,width,dock,leave,u,floor,sediment,from,wetted);
            path.pool=float(stage[0]);path.count=0;
            for(int i=0;i<int(stage[1]);i++){
                double start=stage[2+i*4],radius=stage[3+i*4];
                double fall=stage[4+i*4],roll=stage[5+i*4];
                double run=radius*span;
                double reach=std::sqrt(run*run+(1.21*width)*(1.21*width));
                double adjust=span/reach;
                double work=std::min(1.,run/reach)*(.411+.589*roll);
                path.ledge[path.count++]={float(start),float(1./radius),float(fall),float(roll),
                    float(std::sqrt(19.62*fall)),float(adjust),float(work)};
            }
        }
        // At critical depth the Manning energy slope is g*n^2/hc^(1/3).
        // On a broad reach u/uc = (S/Sc)^0.3. Apply the local drag grade
        // only to the non-ballistic approach, before flow contraction.
        const double depth=u*u/9.81;
        const double criticalSlope=9.81*.046*.046/std::cbrt(depth);
        path.approach=float(std::clamp(std::pow(path.pool/(room*span*criticalSlope),.3),.24,.84));
        if(wetted&&width>0.)for(int i=0;i<path.count;i++){
            auto& step=path.ledge[i];
            if(step.drop<.79f||step.roll<.59f)continue;
            double prev=i==0?dock:double(path.ledge[i-1].start)+1./path.ledge[i-1].inv;
            double next=i+1<path.count?double(path.ledge[i+1].start):1.-leave;
            double front=std::min(.89,std::max(.0,.39*(double(step.start)-prev)*step.inv));
            double tail=std::min(.89,std::max(.0,.39*((next-step.start)*step.inv-1.)));
            if(front<.021||tail<.021)continue;
            // Taper rock dip toward the measured low bank. The same
            // strip flux controls the cut lip, spray and receiving pool.
            double side=fade(3.*step.start/estuary-1.);
            double rise=bankDip[0]+side*(bankDip[1]-bankDip[0]);
            double dip=rise/(.167*width+.48+std::abs(rise));
            step.rim=std::make_shared<Rim>();
            step.rim->evolve(order+uint32_t(i)*0x761db52fu,width,u,step.drop,front,tail,
                             std::min(2.64,width*step.inv/span),dip);
            double launch=u*(path.approach+(1.16-path.approach)*(.51+.49*step.roll));
            step.rim->release(launch,span/step.inv,step.drop);
            if(path.inlet==0.f)
                path.inlet=float(1./std::max(.01,double(step.start)+double(step.rim->before)/step.inv));
            path.recovery=float(1./std::max(.01,1.-double(step.start)-double(step.rim->after)/step.inv));
        }
        // Support of all hydraulic perturbations, with outward margins
        // for closure of the compact cubics. In release coordinates a
        // jet starts after -1.168 and the roller ends before 3.203.
        // In the widened coordinate bank changes span -0.795..2.941.
        for(int i=0;i<path.count;i++){
            auto& step=path.ledge[i];
            const float edge=.64f*(1.f-step.adjust/step.inv);
            step.edge=edge;
            // Acceleration and recovery span at least a fraction
            // of the approach width but cannot continue past the next
            // hydraulic control. Keep the final pressure sill fixed.
            const double run=span/step.inv,cap=0.46*width;
            const double lead=std::min(step.start*span,std::max(.5*run,cap));
            const double tail=std::min((1.-step.start)*span-.91*run,std::max(run/1.79,cap));
            step.before=float(run/std::max(.001,lead));
            step.after=float(run/std::max(.001,tail));
            step.inlet=step.start-std::max({1.24f/step.inv,(.82f+edge)/step.adjust,
                                            1.001f/(step.before*step.inv)});
            step.outlet=step.start+std::max({3.24f/step.inv,(2.97f-edge)/step.adjust,
                                             (.91f+1.001f/step.after)/step.inv});
        }
    }
};
struct Bin {
    const uint16_t *first,*last;
    const uint16_t* begin()const{return first;}
    const uint16_t* end()const{return last;}
};
template<int n,int pad>
struct Mesh{
    static constexpr int cols=width/n;
    uint32_t first[cols*cols+1]{};
    std::vector<uint16_t> index;
    static int cell(float x){return std::max(0,std::min(cols-1,int(x*(1.f/n))));}
    template<class Reach> void build(const std::vector<Reach>& arcs){
        auto visit=[&](auto add){
            for(uint16_t j=0;j<arcs.size();++j){
                const auto& a=arcs[j];
                if constexpr(std::is_same_v<Reach,Arc>)if(a.flow+std::max(0.f,a.df)<=14.f)continue;
                int x0=cell(a.x0-pad),x1=cell(a.x1+pad);
                int y0=cell(a.y0-pad),y1=cell(a.y1+pad);
                for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++)add(y*cols+x,j);
            }
        };
        visit([&](int i,uint16_t){++first[i];});
        unsigned offset=0;
        for(auto& count:first){offset+=count;count=offset-count;}
        index.resize(offset+1);
        std::vector<uint32_t> cursor(first,first+cols*cols);
        visit([&](int i,uint16_t j){index[cursor[i]++]=j;});
    }
    Bin at(float x,float y)const{
        int i=cell(y)*cols+cell(x);
        return {index.data()+first[i],index.data()+first[i+1]};
    }
};
struct Key{
    int face,i,j;
    bool same(Key k)const{return i==k.i&&j==k.j&&face==k.face;}
};
inline float readRim(const float* table,int index){return table[index];}
inline F readRim(const float* table,I index){
#ifdef __AVX512F__
    return _mm512_i32gather_ps(index,table,4);
#else
    return _mm512_i32gather_ps(table,index,4);
#endif
}
inline int rimOffset(float a){return int(a);}
inline float bankIndex(float a){return std::floor(a);}
inline F bankIndex(F a){return floorF(a);}
inline I rimOffset(F a){return toI(a);}
inline float rimFloat(int a){return float(a);}
inline F rimFloat(I a){return toF(a);}
// A strip carries three cubic pressure profiles with exactly the same
// four neighbours. Load a short contiguous window when all lanes fit
// there, keeping independent gathers for oblique or divergent rays.
template<class T> struct RimRow { T first,second,third,fourth; };
template<int count> inline RimRow<float> rimRow(const float* p,int i){
    return {p[i],p[i+1],p[i+2],p[i+3]};
}
template<int count> inline RimRow<F> rimRow(const float* p,I i){
    static_assert(count>=16);
#ifdef __AVX512F__
    constexpr int start=count>32?(count-32)/2:0;
    I j=addi(i,ivec(-start));
    if(count<=32||!_mm512_cmp_epu32_mask(j,ivec(28),_MM_CMPINT_GT)){
        auto left=_mm512_loadu_ps(p+start);
        auto right=_mm512_maskz_loadu_ps((1u<<(std::min(count,32)-16))-1u,p+start+16);
        auto read=[&](I x){return F(_mm512_permutex2var_ps(left,x,right));};
        return {read(j),read(addi(j,ivec(1))),read(addi(j,ivec(2))),read(addi(j,ivec(3)))};
    }
#else
    int first=_mm_cvtsi128_si32(_mm512_castsi256_si128(i));
    int start=std::clamp(first-2,0,count-8);
    I j=addi(i,ivec(-start));
    I outside=_mm512_or_si512(_mm512_cmpgt_epi32(ivec(0),j),_mm512_cmpgt_epi32(j,ivec(4)));
    if(_mm512_movemask_epi8(outside)==0){
        auto cells=_mm512_loadu_ps(p+start);
        auto read=[&](I x){return F(_mm512_permutevar8x32_ps(cells,x));};
        return {read(j),read(addi(j,ivec(1))),read(addi(j,ivec(2))),read(addi(j,ivec(3)))};
    }
#endif
    return {readRim(p,i),readRim(p+1,i),readRim(p+2,i),readRim(p+3,i)};
}
#include "trunks.hpp"
// The regional graph is now loaded. Require the exact same map
// identities as the server before accepting a limestone overlay.
inline const bool karstMapsLoaded=[]{
    if(!karst::enabled())return true;
    const auto* incision=fan::incision::active.header;
    const auto* graph=trunks::atlas.data;
    const auto& cover=karst::active;
    if(!incision||!graph||incision->check!=cover.incision||(graph-32)[10]!=cover.rivers)
        throw std::runtime_error("PERI_KARST incision or drainage map mismatch");
    return true;
}();
#ifdef PERI_WATERSHED_REV
#include "watershed-storage.hpp"
inline const uint32_t* const drainageRivers=trunks::atlas.data;
inline const drainageStorage::Reader drainageArchive(std::getenv("PERI_DRAINAGE_ARCHIVE"),drainageRivers);
// The pages of new land (PERI_RANGES), written once by rangerivers.cpp in the same format. Read only where the archive knows open sea.
inline const drainageStorage::Reader rangeRivers(std::getenv("PERI_RANGES_RIVERS"),drainageRivers,false);
#endif
// A coast tile asks for many overlapping catchments. Keep the recently used
// immutable pages together. The old (i mod 16,j mod 16) pairing evicted active
// upstream pages while crossing a large catchment, even with other slots idle.
// On a miss, only the builder stripe waits through construction. Publication
// and destruction run separately. Descending dependencies are Tile -> Drain
// -> Patch, and each type has its own locks.
template<class Page,unsigned groups> struct Catchments {
    struct Entry {
        std::shared_ptr<const Page> value;
        uint64_t used=0;
    };
    struct Group {
        std::mutex guard;
        uint64_t clock=0;
        Entry pages[16];
        std::shared_ptr<const Page> find(Key key) {
            std::lock_guard<std::mutex> hold(guard);
            for(auto& page:pages)if(page.value&&page.value->key.same(key)){
                page.used=++clock;
                return page.value;
            }
            return {};
        }
        void publish(std::shared_ptr<const Page> value) {
            std::lock_guard<std::mutex> hold(guard);
            auto* slot=&pages[0];
            for(auto& page:pages)if(page.used<slot->used)slot=&page;
            slot->used=++clock;
            slot->value.swap(value);
        }
    };
    static std::shared_ptr<const Page> get(Key key) {
        static Group table[groups];
        static std::mutex builders[2048];
        const uint32_t i=key.i,j=key.j,f=key.face;
        auto& group=table[(i+19*j+31*f)%groups];
        if(auto ready=group.find(key))return ready;
        std::lock_guard<std::mutex> once(builders[(i+103*j+503*f)&2047]);
        if(auto ready=group.find(key))return ready;
        auto page=std::make_shared<const Page>(key);
        group.publish(page);
        return page;
    }
};

// Adjacent catchments share the same 16-cell substrate patches.
struct Patch {
    static constexpr int size=16,shift=0;
    Key key;
    struct Knot {double x,y,z,h,rain,limit,tie;uint32_t code;uint16_t limestone;};
    Knot knots[size][size];
    bool active=false;
    explicit Patch(Key k):key(k){
        constexpr int packets=sizeof(bulk::D)/sizeof(double);
        for(int j=0;j<size;j++)for(int i=0;i<size;i+=packets){
            Node n[packets];
            bulk::D x,y,z;
            for(int w=0;w<packets;w++){
                int u=k.i*size+i+w-shift,v=k.j*size+j-shift;
                n[w].locate(k.face,u,v);
                if(trunks::atlas.data)trunks::attach(n[w],k.face,u,v);
                x[w]=n[w].x;y[w]=n[w].y;z[w]=n[w].z;
            }
            bulk::D authority;
            auto field=bulk::elevation4(x,y,z,&authority);
            for(int w=0;w<packets;w++){
                if(trunks::atlas.data){
                    auto r=trunks::terrain(k.face,k.i*size+i+w-shift,k.j*size+j-shift,field[w],n[w]);
                    double bed=field[w];
                    if(r.wet>0.||(r.cover>.94&&r.margin<45.)){
                        bed=datum<true>(x[w],y[w],z[w]);
                        r=trunks::terrain(k.face,k.i*size+i+w-shift,k.j*size+j-shift,bed,n[w]);
                    }
                    double revised=bed+r.delta;
                    // Above water, preserve a hydraulic floor against the
                    // adjacent gauge without drowning the dry bank.
                    double side=0.;
                    if(r.wet<.999&&r.cover>.02){
                        const double stage=bed+(r.delta-r.sill)/r.cover;
                        if(r.cover>.5)side=stage+4.5*fade((r.cover-.5)/.5);
                        const double initial=std::max(revised,side),lift=stage+4.5-initial;
                        if(lift>0.){
                            const double gain=fade((r.cover-.02)/.06)*fade((4.5-lift)/2.5);
                            side=std::max(side,initial+gain*lift);
                        }
                    }
                    n[w].absorb(revised,authority[w],side);
                    // The atlas stores 1/1024 m and the pool stores
                    // thirds of a metre. Resolve their sub-tick tie
                    // on the reservoir datum before routing rainfall.
                    if(r.wet>=.999&&n[w].limit>sea&&std::abs(revised-n[w].limit)<1./1024.)
                        revised=n[w].limit;
                    if(r.wet>=.999&&revised>=n[w].limit){
                        n[w].limit=revised;n[w].h=revised>sea?revised+4.5:revised;
                        n[w].rain=0.;n[w].tie=-1.;
                    }
                }else n[w].absorb(field[w],authority[w]);
                active|=n[w].h>sea||n[w].rain>0.;
                knots[j][i+w]={x[w],y[w],z[w],n[w].h,n[w].rain,n[w].limit,n[w].tie,n[w].code,n[w].limestone};
            }
        }
    }
    static std::shared_ptr<const Patch> get(Key k){
        return Catchments<Patch,128>::get(k);
    }
    template<int row> static bool seed(Key k,int x,int y,Node* nodes){
        bool wet=false;
        for(int j=((y+shift)&~(size-1))-shift;j<y+row;j+=size)
        for(int i=((x+shift)&~(size-1))-shift;i<x+row;i+=size){
            auto block=get({k.face,(i+shift)/size,(j+shift)/size});
            wet|=block->active;
            for(int v=std::max(y,j);v<std::min(y+row,j+size);v++){
                for(int u=std::max(x,i);u<std::min(x+row,i+size);u++){
                    int t=(u-x)+(v-y)*row;
                    auto& n=nodes[t];
                    const auto& b=block->knots[v-j][u-i];
                    n.x=b.x;n.y=b.y;n.z=b.z;n.h=b.h;n.rain=b.rain;n.limit=b.limit;n.tie=b.tie;n.code=b.code;n.limestone=b.limestone;
                }
            }
        }
        return wet;
    }
};
// A 16-cell catchment page owns one complete set of incoming edges.
// Each neighbour sees a complete spill stencil including the bends.
// The graph is immutable. A result is published only after every input
// has arrived and can be reused by an arbitrary neighbouring tile.
struct Drain {
    static constexpr int size=Patch::size,shift=Patch::shift;
    // Mobile groundwater follows the same acyclic receivers. Keep
    // the lower hydraulic head at a merge: mixing can dissipate
    // available energy but cannot pressurise a weaker feeder.
    struct Aquifer {
        double volume=0.,head=0.;
        void add(double water,double pressure){
            if(water>0.){
                head=volume>0.?std::min(head,pressure):pressure;
                volume+=water;
            }
        }
    };
    struct Result{
        Cargo amount{};
        Aquifer bank{};
        double cut=0.,deposit=0.;
        int parent=-1;
        bool established=false;
        uint16_t limestone=0;
    };

    // Adjacent tiles share most of their bank measurements. These are
    // fixed by the graph and the rock, independent of the tile projection.
    // Allocate the record only for a flowing branch. Its lifetime follows
    // the containing page, retained through the last reader's tile build.
    struct Survey {
        double k0,k1,sweep,curve,jet,dJet,q1;
        double sample0,sample1,dip0,dip1,desired,opening,inlet,held;
    };
    struct Entry {
        mutable std::atomic<const Survey*> survey{nullptr};
        ~Entry(){delete survey.load(std::memory_order_relaxed);}
        Node node;
        unsigned incoming=0;
        mutable std::atomic<unsigned char> ready{0};
        mutable Result value;
    };
    Key key;
    std::unique_ptr<Entry[]> cells;
    explicit Drain(Key k):key(k){
        constexpr int direct=6,bends=5,pad=direct+bends+2,row=size+2*pad;
        Node nodes[row*row];
        // A submerged page plus its halo has neither a source nor an
        // incoming segment. Avoid allocating or flooding the marine bed.
        if(!Patch::seed<row>(k,k.i*size-shift-pad,k.j*size-shift-pad,nodes))return;
        cells=std::make_unique<Entry[]>(size*size);
        // Finite minimax flood. Every path progresses toward one edge,
        // with a small minimum grade toward the spillway. Read only
        // the previous pass. The horizon is identical in adjacent tiles.
        constexpr int fronts[4][3]={{1-row,1,1+row},{-1-row,-1,-1+row},{row-1,row,row+1},{-row-1,-row,-row+1}};
        double a[row*row]{},b[row*row]{},ground[row*row],head[row*row];
        double* prior=a;double* layer=b;
        // Keep the 24 directional flood sweeps on dense, vectorisable
        // scalar planes. Each pass only consumes its inner rectangle.
        for(int t=0;t<row*row;t++){
            ground[t]=nodes[t].h;
            head[t]=nodes[t].h+(nodes[t].limit>sea&&nodes[t].h<=nodes[t].limit+4.5?0.:36.);
        }
        for(const auto& d:fronts){
            std::copy(ground,ground+row*row,prior);
            for(int k=0;k<direct;k++){
                const double* from=prior;
                double* to=layer;
                const double* base=ground;
                for(int j=k+1;j<row-1-k;j++){
                    #pragma omp simd
                    for(int t=j*row+k+1;t<(j+1)*row-k-1;t++){
                        double floor=std::min(from[t+d[0]],std::min(from[t+d[1]],from[t+d[2]]));
                        to[t]=base[t]<=sea?base[t]:std::max(base[t],floor+.28515625);
                    }
                }
                std::swap(prior,layer);
            }
            for(int t=0;t<row*row;t++)head[t]=std::min(head[t],prior[t]);
        }
        // Preserve the established grade at built sites and each bank
        // protected by a regional channel. A local stream cannot find
        // an outlet by tunnelling under a larger river.
        erosion::Origin places;
        const auto& middle=nodes[(row/2)*(row+1)];
        places.init(middle.x,middle.y,middle.z);
        for(int j=direct+1;j<row-direct-1;j++)for(int i=direct+1;i<row-direct-1;i++){
            const int t=j*row+i;
            if(head[t]<=ground[t])continue;
            const auto& n=nodes[t];
            if(places.count)ground[t]+=(head[t]-ground[t])*(1.-erosion::free(n.x,n.y,n.z));
            if(trunks::atlas.data)for(int d=0;d<9;d++)if(d!=4){
                const auto& m=nodes[t+d%3-1+row*(d/3-1)];
                if(m.tie>=0.&&m.h+.28515625<head[t]&&
                   trunks::crosses(k.face,k.i*size-shift-pad+i,k.j*size-shift-pad+j,n,m)){
                    ground[t]=head[t];break;
                }
            }
        }
        // The four straight searches supply the spill heights of known
        // paths. Follow those paths around bends too. Lower a head only
        // to an already lower neighbour plus one grade, never below this
        // cell's own bed. A lower neighbour is thus still available when
        // the next layer is complete. A true closed hollow stays closed.
        // Consume one ring per pass, leaving two for both ends of a link.
        prior=head;layer=a;
        for(int k=direct+1;k<=direct+bends;k++){
            const double* from=prior;
            double* to=layer;
            for(int j=k;j<row-k;j++){
                #pragma omp simd
                for(int t=j*row+k;t<(j+1)*row-k;t++){
                    const double north=std::min(from[t-row],std::min(from[t-row-1],from[t-row+1]));
                    const double south=std::min(from[t+row],std::min(from[t+row-1],from[t+row+1]));
                    const double floor=std::min(std::min(north,south),std::min(from[t-1],from[t+1]));
                    to[t]=std::min(from[t],std::max(ground[t],floor+.28515625));
                }
            }
            std::swap(prior,layer);
        }
        for(int t=0;t<row*row;t++)nodes[t].head=prior[t];
        // Direct each catchment to its steepest lower receiver. Measuring
        // the full 3D edge length accounts for projection near the poles.
        for(int j=pad-1;j<row-pad+1;j++)for(int i=pad-1;i<row-pad+1;i++){
            int t=i+j*row;
            Node& n=nodes[t];
            if(n.h<=sea||n.tie<0.)continue;
            for(int b=-1;b<=1;b++)for(int a=-1;a<=1;a++){
                int u=t+a+b*row;
                const auto& m=nodes[u];
                if(n.head<m.head||(n.head==m.head&&n.tie<=m.tie))continue;
                double x=n.x-m.x,y=n.y-m.y,z=n.z-m.z;
                double drop=n.head==m.head?(n.tie-m.tie)*1.e-6:n.head-m.head,len2=x*x+y*y+z*z;
                if(drop*drop<(n.slope*n.slope*len2)*(1.-1.e-12))continue;
                double grade=drop/std::sqrt(len2);
                if(grade>n.slope){
                    if(m.tie>=0.&&trunks::atlas.data&&
                       trunks::crosses(k.face,k.i*size-shift-pad+i,k.j*size-shift-pad+j,n,m))continue;
                    n.receiver=u;n.slope=grade;n.drop=n.head-m.head;
                }
            }
        }

        for(int y=0;y<size;y++)for(int x=0;x<size;x++){
            int t=(y+pad)*row+x+pad;
            auto& e=cells[y*size+x];
            e.node=nodes[t];
            e.node.receiver=-1;
            for(int d=0;d<9;d++)if(d!=4){
                int r=t+(d%3-1)+(d/3-1)*row;
                if(nodes[t].receiver==r)e.node.receiver=d;
                if(nodes[r].receiver==t)e.incoming|=1u<<d;
            }
        }
    }
    static std::shared_ptr<const Drain> get(Key k){
        return Catchments<Drain,64>::get(k);
    }
    // Each pending reach retains its page when a path crosses a page
    // boundary. A deep catchment grows this temporary stack instead of
    // consuming the worker's call stack. Published inputs need no visit.
    struct Visit {
        const Drain* page;
        std::shared_ptr<const Drain> lease;
        int cell,via;
        unsigned incoming;
        double q=0.,load=0.,most=0.;
        law::Basin basin;
        int parent=-1;
        bool established=false;
        Aquifer bank{};
        double baseflow=0.;
        void add(int d,const Result& source){
            Cargo a=source.amount;
            if(source.bank.volume>0.){
                const auto& node=page->cells[cell].node;
                const double incoming=source.bank.volume;
                const double spring=incoming*node.release(source.limestone,source.bank.head);
                baseflow+=spring;
                bank.add(incoming-spring,source.bank.head);
            }
            established=established||source.established;
            if(a.q>most){parent=d;most=a.q;}
            q+=a.q;load+=a.load;basin.join(a.basin);
        }
    };
    static Result yield(const Drain* page,int cell,std::vector<Visit>& pending){
        const auto& root=page->cells[cell];
        if(root.ready.load(std::memory_order_acquire)==2)return root.value;
        pending.push_back({page,{},cell,-1,root.incoming});
        for(;;){
            auto& tip=pending.back();
            if(tip.incoming){
                int d=__builtin_ctz(tip.incoming);
                tip.incoming&=tip.incoming-1;
                int x=tip.cell%size+d%3-1,y=tip.cell/size+d/3-1;
                std::shared_ptr<const Drain> lease;
                const Drain* next=tip.page;
                if(unsigned(x)>=size||unsigned(y)>=size){
                    const auto k=next->key;
                    lease=get({k.face,k.i+(x<0?-1:x>=size),k.j+(y<0?-1:y>=size)});
                    next=lease.get();
                }
                int t=(x&(size-1))+(y&(size-1))*size;
                const auto& a=next->cells[t];
                if(a.ready.load(std::memory_order_acquire)==2)tip.add(d,a.value);
                else pending.push_back({next,std::move(lease),t,d,a.incoming});
                continue;
            }
            const auto& e=tip.page->cells[tip.cell];
            const auto& n=e.node;
            const double recharge=n.recharge();
            double q=(n.rain-recharge)+.979*tip.q+tip.baseflow,load=tip.load;
            tip.bank.add(recharge,std::min(n.h,n.head));
            if(tip.bank.volume>0.)tip.bank.head=std::min(tip.bank.head,n.head);
            double capacity=12.1*std::sqrt(q)*std::min(1.7,n.slope);
            Result result;
            result.cut=std::max(0.,capacity-load)*.61;
            bool closed=n.receiver<0&&n.h>sea&&n.limit==sea;
            result.deposit=closed?load:std::max(0.,load-capacity)*.67;
            tip.basin.route(n.rain,q,law::incisionGrade(n.slope,n.drop,n.head-sea));
            result.amount={q,load+result.cut-result.deposit,tip.basin};
            result.parent=tip.parent;
            result.bank=tip.bank;
            result.limestone=n.limestone;
            // Underground and open-channel transport share the same
            // supply. A previously saturated bed stays open through
            // weak losing reaches until the thread itself has drained.
            const double gathered=ranges::gathered(n.x,n.y,n.z);result.established=q>=21.*gathered||(tip.established&&q>14.*gathered);
            // Publish only the completed ordered sum. Any simultaneous
            // reader can use its identical result without waiting.
            unsigned char empty=0;
            if(e.ready.compare_exchange_strong(empty,1,std::memory_order_relaxed)){
                e.value=result;
                e.ready.store(2,std::memory_order_release);
            }
            int via=tip.via;
            pending.pop_back();
            if(pending.empty())return result;
            pending.back().add(via,result);
        }
    }
    struct Batch {
        std::vector<std::shared_ptr<const Drain>> pages;
        const Entry* records[row*row];
    };
    static bool fill(Key k,int x,int y,Node* nodes,Cargo* now,Batch& batch){
        bool wet=false;
        std::vector<Visit> pending;
        pending.reserve(64);
        for(int j=((y+shift)&~(size-1))-shift;j<y+row;j+=size)
        for(int i=((x+shift)&~(size-1))-shift;i<x+row;i+=size){
            auto page=get({k.face,(i+shift)/size,(j+shift)/size});
            if(!page->cells)continue;
            batch.pages.push_back(page);
            for(int v=std::max(y,j);v<std::min(y+row,j+size);v++){
                for(int u=std::max(x,i);u<std::min(x+row,i+size);u++){
                    int t=(u-x)+(v-y)*row;
                    auto& n=nodes[t];
                    auto& e=page->cells[(v-j)*size+(u-i)];
                    batch.records[t]=&e;
                    auto value=yield(page.get(),(v-j)*size+(u-i),pending);
                    n=e.node;
                    auto index=[&](int d){
                        if(d<0)return -1;
                        int a=u-x+d%3-1,b=v-y+d/3-1;
                        return unsigned(a)<row&&unsigned(b)<row?b*row+a:-1;
                    };
                    n.receiver=index(n.receiver);
                    n.parent=index(value.parent);
                    n.cut=value.cut;n.deposit=value.deposit;
                    n.established=value.established;
                    now[t]=value.amount;
                    wet|=value.amount.q>0.;
                }
            }
        }
        return wet;
    }
};
// Maximum radius over a section, including the 3.78 m bank
// variation, jet contraction and full receiving-pool flare.
inline double aperture(double q,double jet){
    return std::min(66.,19.+3.72*jet*1.43*std::min(24.78,5.21+.936*std::sqrt(q)));
}
inline float value(F a);
struct Tile {
    const Key key;
    std::vector<Arc> arcs;
    std::unique_ptr<Section[]> sections;
    Mesh<32,31> local;
    Mesh<128,176> wide;
    std::unique_ptr<trunks::Receiver> channel;
    // The archive writer needs the solved geometry before the one-time
    // conversion to open flow, bank width and tidal extension in fit().
    explicit Tile(Key k,bool rawGeometry=false):key(k){
        if(trunks::present(k)){
            channel=std::make_unique<trunks::Receiver>(k);
            if(channel->arcs.empty())channel.reset();
        }
#ifdef PERI_WATERSHED_REV
        Node middle;middle.locate(k.face,k.i*side+side/2,k.j*side+side/2);
        const bool cut=valleys::stands(middle.x,middle.y,middle.z,width);
        if(!rawGeometry&&drainageArchive.restore(*this)){
            // The archive knows this page as open sea, or as it was before its land was refined. Solve it if new land stands here.
            if(!cut&&!ranges::covers(0,middle.x,middle.y,middle.z,.75*width,!arcs.empty())){finish();return;}
            arcs.clear();sections.reset();
            local=Mesh<32,31>();wide=Mesh<128,176>();
        }
        // Written once for the new land (PERI_RANGES_RIVERS); without the file the page is solved here.
        if(!rawGeometry&&!cut&&ranges::enabled()&&rangeRivers.restore(*this)){finish();return;}
#endif
        auto nodes=std::make_unique<Node[]>(row*row);
        auto now=std::make_unique<Cargo[]>(row*row);
        int startX=k.i*side-halo,startY=k.j*side-halo;
        Drain::Batch batch;
        if(!Drain::fill(k,startX,startY,nodes.get(),now.get(),batch)){
            local.index.resize(1);wide.index.resize(1);return;
        }
        auto prior=std::make_unique<double[]>(row*row);
        auto layer=std::make_unique<double[]>(row*row);
        constexpr int kernel=1;
        for(int j=kernel;j<row-kernel;j++)for(int t=j*row+kernel;t<(j+1)*row-kernel;t++){
            auto& n=nodes[t];
            // Limit the incision to a fraction of the existing fall. A
            // water node cannot fall below its downstream neighbour.
            // At a receiving section the surveyed arrival fixes the
            // maximum available incision before a channel may descend.
            const bool final=n.receiver>=0&&nodes[n.receiver].tie<0.&&nodes[n.receiver].limit>sea;
            double loss=std::min(.677*n.drop,std::max(n.cut+.46*std::sqrt(now[t].q),(.192*n.drop-2.7)*fade((now[t].q-15.)/13.)));
            // Walls that ice left yesterday: the brook falls over the face and has not sawn a slot into it yet.
            if(ranges::enabled()&&ranges::height(0,n.x,n.y,n.z)!=0.)loss=std::min(loss,ranges::jointed?1.5+.55*std::sqrt(now[t].q)+.10*std::min(n.drop,60.):1.5+.22*std::sqrt(now[t].q)+.03*std::min(n.drop,60.));
            n.water=std::max(n.limit,n.head-4.5-(final?0.:loss));
        }
        // Find the extra stream incision required by the actual terrain.
        // Query the nonlinear substrate on both banks before placing the
        // water level. Transport and the bank survey have separate domains.
        std::vector<int> heads;
        struct Outlet{double held;float run;};
        std::vector<Outlet> outlets;
        std::vector<std::pair<int,double>> landings;
        auto measure=[&](int t,int u,const Drain::Survey& s){
            layer[t]=std::max(layer[t],s.desired);layer[u]=std::max(layer[u],s.desired);
            if(s.held>0.)landings.emplace_back(t,s.held);
        };
        for(int j=kernel;j<row-kernel;j++)for(int t=j*row+kernel;t<(j+1)*row-kernel;t++){
            auto& n=nodes[t];
            prior[t]=0.;
            layer[t]=std::max(0.,n.water-n.h+2.);
        }
        const int ax=k.face/2;
        constexpr int outer=7+passes+delivery;
        for(int j=halo-outer;j<halo+side+outer;j++)for(int i=halo-outer;i<halo+side+outer;i++){
            int t=i+j*row;const auto& n=nodes[t];
            int u=n.receiver;
            if(u<0||now[t].q<11.)continue;
            const auto& stationData=*batch.records[t];
            const auto* measured=stationData.survey.load(std::memory_order_acquire);
            bool inside=i>=halo-6&&i<halo+side+6&&j>=halo-6&&j<halo+side+6;
            if(measured&&!inside){
                measure(t,u,*measured);
                continue;
            }
            const auto& m=nodes[u];
            const double dx=m.x-n.x,dy=m.y-n.y,dz=m.z-n.z;
            const double len=std::sqrt(dx*dx+dy*dy+dz*dz),inv=1./len;
            const double ex=dx*inv,ey=dy*inv,ez=dz*inv;
            const double p=n.y*ez-n.z*ey,q=n.z*ex-n.x*ez,r=n.x*ey-n.y*ex;
            const double factor=1./std::sqrt(p*p+q*q+r*r);
            const double ux=p*factor,uy=q*factor,uz=r*factor;
            if(!measured){
                auto turn=[&](const Node& l,const Node& r){
                    double u=r.x-l.x,v=r.y-l.y,w=r.z-l.z;
                    double rise=u*ux+v*uy+w*uz,along=u*ex+v*ey+w*ez;
                    return len*std::clamp(rise/std::max(1.,std::sqrt(u*u+v*v+w*w)+along),-.91,.91);
                };
                // Restrict each incoming reach to its own angular sector.
                // A tributary must not loop over the main stream and then
                // cross it again just before they share a downstream node.
                double opening=2.7;
                auto sector=[&](int source,double dir){
                    const auto& pivot=nodes[source];
                    double c=-1.;
                    for(int b=-1;b<=1;b++)for(int a=-1;a<=1;a++){
                        int i=source+b*row+a;
                        const auto& other=nodes[i];
                        if(i==t||other.receiver!=source)continue;
                        const double x=other.x-pivot.x,y=other.y-pivot.y,z=other.z-pivot.z;
                        c=std::max(c,dir*(x*ex+y*ey+z*ez)/std::sqrt(x*x+y*y+z*z));
                    }
                    if(c<=-.64)return len*2.7;
                    double cone=std::sqrt(std::max(0.,(1.-c)/(1.+c)));
                    if(dir<0.)opening=cone;
                    return (.31+.58*fade((cone-.18)/.59))*len*cone;
                };
                const double k0u=n.parent<0?0.:turn(nodes[n.parent],n);
                const double k1u=m.receiver<0?0.:turn(m,nodes[m.receiver]);
                // Fit to a cross-valley survey, then survey the final banks
                // again for vertical incision. The Hermite end tangents belong
                // to the drainage network. Preserve them as the main flow seeks
                // lower rock between two nodes. Both basis functions vanish to
                // second order at a shared junction.
                const double begin=sector(t,1.),finish=sector(u,-1.);
                // Factor the quintic offset as t*H(t) and (1-t)*K(t).
                // In the Bernstein basis the first quartic has controls
                // [k0,front,2*back/3,-k1/4,0]. The second has controls
                // [0,k0/4,2*front/3,back,-k1]. Restrict each independent
                // control to both sectors. The convex hull then bounds the
                // entire curve, even if a tangent touches its sector edge.
                auto limit=[](double v,double d){return std::clamp(v,-d,d);};
                const double k0=limit(k0u,std::min(begin,4.*finish));
                const double k1=limit(k1u,std::min(4.*begin,finish));
                double sweep=0.,curve=0.;
                if(std::min(begin,finish)>1.&&now[t].q>=17.&&n.h>sea&&m.h>sea){
                    using D=section::D;
                    const double radius=std::min(21.,1.43+.936*std::sqrt(now[t].q));
                    // An alluvial floodplain can migrate across a wider
                    // corridor than a steep, confined bedrock channel.
                    const double supply=fade((n.deposit+.48*m.deposit)/(1.+.09*std::sqrt(now[t].q)));
                    const double mobile=(.59+.41*supply)*(1.-fade((n.slope-.017)/.085));
                    const double width=std::min((.137+.105*mobile)*len,
                        (.064+.057*mobile)*len+(.77+.53*mobile)*radius);
                    const D a={1./3,1./3,2./3,2./3},b=a*(1.-a);
                    const D l=b*((1.-a)*k0-a*k1)+D{-width,width,-width,width};
                    const D z=section::elevation4(n.x+a*dx+l*ux,n.y+a*dy+l*uy,n.z+a*dz+l*uz);
                    auto seek=[&](double delta){
                        return (.91+.071*mobile)*width*delta/(.69+(.118-.054*mobile)*width+std::abs(delta));
                    };
                    const double left=seek(z[0]-z[1]),right=seek(z[2]-z[3]);
                    // Fit the two offsets with extra curvature regularisation
                    // on the shorter S bend.
                    sweep=(left+right)*(81./32.);
                    curve=(right-left)*(243./32.)*(.61+.09*mobile);
                }
                const double entry=.5*k0-.25*k1,exit=.25*k0-.5*k1;
                const double front=limit(entry+sweep-curve,std::min(begin,1.5*finish));
                const double back=limit(exit+sweep+curve,std::min(1.5*begin,finish));
                sweep=.5*((front-entry)+(back-exit));
                curve=.5*((back-exit)-(front-entry));
                const double jet=1.-0.483*fade((n.slope-.057)/.303);
                const double dJet=1.-0.483*fade((m.slope-.057)/.303)-jet;
                const double q1=std::min(1.17*now[t].q,std::max(.86*now[t].q,now[u].q));
                double sample0=0.,sample1=0.,dip0=0.,dip1=0.;
                double loss=std::max({0.,n.water-n.h,m.water-std::max(sea,m.h)});
                if(n.h>=sea){
                    using D=section::D;
                    double mouth=m.h<sea?std::min(5.,1.+(sea-m.h)/std::max(5.,n.head-sea)):1.;
                    D a={1./3,1./3,2./3,2./3};
                    D b=a*(1.-a);
                    D turn=b*((1.-a)*k0-a*k1+4.*b*(sweep+curve*(2.*a-1.)));
                    D flux=now[t].q+(q1-now[t].q)*a;
                    D width=1.43+.936*section::root4(flux);
                    D radius=(jet+a*dJet)*(width<21.?width:21.);
                    D v=section::limit4(a*mouth);
                    D fraction=v+.48*v*(1.-v)*(2.*v-1.);
                    D water=n.water+(m.water-n.water)*fraction;
                    D offset=turn+D{-1.,1.,-1.,1.}*(.69*radius+1.5);
                    D bottom=section::elevation4(n.x+a*dx+offset*ux,n.y+a*dy+offset*uy,n.z+a*dz+offset*uz);
                    dip0=bottom[1]-bottom[0];dip1=bottom[3]-bottom[2];
                    sample0=std::min(double(bottom[0]),double(bottom[1]));
                    sample1=std::min(double(bottom[2]),double(bottom[3]));
                    for(int l=0;l<4;l++){
                        double draw=m.water==sea?std::max(.08,1.-fraction[l]):1.;
                        loss=std::max(loss,(water[l]-std::max(sea,bottom[l]))/draw);
                    }
                }
                double desired=fade((now[t].q/ranges::gathered(n.x,n.y,n.z)-11.)/13.)*std::min(82.,1.9+loss);
                double inlet=1.,held=0.;
                // Complete the fall before this tributary disappears under
                // the wider receiving section. The gauge may lie an entire
                // grid spacing inside the receiving water.
                if(m.tie<0.&&m.water>sea){
                    held=m.water;
                    // The interpolated gauge can be higher than its
                    // downstream receiver. Include the first eight metres
                    // of dry shoulder in the arrival-pressure search.
                    double last=0.,point=-1.e6;
                    auto pressure=[&](double t){
                        double b=t*(1.-t);
                        double turn=b*((1.-t)*k0-t*k1+4.*b*(sweep+curve*(2.*t-1.)));
                        double x=n.x+t*dx+turn*ux,y=n.y+t*dy+turn*uy,z=n.z+t*dz+turn*uz;
                        double radius=R/std::sqrt(x*x+y*y+z*z);
                        Node sample;
                        sample.x=x*radius;sample.y=y*radius;sample.z=z*radius;
                        int axis=std::abs(x)>std::abs(y)?(std::abs(x)>std::abs(z)?0:2):
                            (std::abs(y)>std::abs(z)?1:2);
                        double p[]={x,y,z};
                        int f=axis*2+(p[axis]<0);
                        int i=int(std::floor(project(p[(axis+1)%3],p[axis])/span));
                        int j=int(std::floor(project(p[(axis+2)%3],p[axis])/span));
                        double raw=datum<true>(x,y,z);
                        auto water=trunks::terrain(f,i,j,raw,sample);
                        if(water.cover<=0.||water.margin>8.)return 1.e6;
                        double head=raw+(water.delta-water.sill)/std::max(.05,water.cover);
                        point=std::max(point,head);
                        return water.margin;
                    };
                    for(int l=1;l<=16;l++){
                        double t=l/16.,side=pressure(t);
                        if(side>8.){last=t;continue;}
                        if(inlet==1.&&side<8.)inlet=1./std::max(.0117,t-.0625);
                        if(side>=0.)continue;
                        double a=last,b=t;
                        for(int i=0;i<5;i++){
                            const double mid=.5*(a+b);
                            if(pressure(mid)<=8.)b=mid;
                            else a=mid;
                        }
                        if(std::abs(point-held)>.001)held=std::clamp(point,sea,n.water);
                        break;
                    }
                }
                const auto* bank=new Drain::Survey{k0,k1,sweep,curve,jet,dJet,q1,sample0,sample1,dip0,dip1,desired,opening,inlet,held};
                if(stationData.survey.compare_exchange_strong(measured,bank,std::memory_order_release,std::memory_order_acquire))measured=bank;
                else delete bank;
            }
            const auto& [k0,k1,sweep,curve,jet,dJet,q1,sample0,sample1,dip0,dip1,desired,opening,inlet,held]=*measured;
            measure(t,u,*measured);
            if(!inside)continue;
            const double support=aperture(std::max(now[t].q,q1),std::max(jet,jet+dJet));
            const double bend=.25*std::max(std::abs(k0),std::abs(k1))+.25*std::abs(sweep)+.073*std::abs(curve);
            const double l[3]={n.x,n.y,n.z},h[3]={m.x,m.y,m.z},side[3]={ux,uy,uz};
            // P(u,z) = L*u/sqrt(u*u+z*z). Its gradient norm is
            // L*abs(z)/(u*u+z*z), reaching sqrt(2) at a face fold.
            // The physical support is elliptical with half-length
            // along the chord. Project that ellipse and the lateral
            // meander into each chart coordinate independently.
            auto bounds=[&](int dim,int origin){
                const double u=l[dim],z=l[ax],inv=1./std::sqrt(u*u+z*z);
                const double g=scaleFace*(z*inv)*inv;
                const double cross=g*((z*inv)*side[dim]-(u*inv)*side[ax]);
                const double extent=.5*support*std::sqrt(g*g+3.*cross*cross)+bend*std::abs(cross);
                // Allow radial displacement across the ray envelope,
                // projection curvature and packed metre coordinates.
                const float guard=float(1.03*extent+.02*len+4.);
                const double a=scaleFace*(u*inv)-origin*width,b=project(h[dim],h[ax])-origin*width;
                return std::pair{float(std::min(a,b))-guard,float(std::max(a,b))+guard};
            };
            const auto x=bounds((ax+1)%3,k.i),y=bounds((ax+2)%3,k.j);
            const Vec base={whole(n.x),whole(n.y),whole(n.z)};
            Arc a{base,{float(n.x-base.x),float(n.y-base.y),float(n.z-base.z)},
                  {float(ex),float(ey),float(ez)},{float(ux),float(uy),float(uz)},float(len),float(inv),
                  float(n.water-sea),float(m.water-n.water),float(now[t].q),float(q1-now[t].q),float(n.deposit),float(m.deposit-n.deposit),
                  x.first,x.second,y.first,y.second,
                  float(k0),float(k1),float(curve),float(m.h<sea?std::min(5.,1.+(sea-m.h)/std::max(5.,n.head-sea)):1.),n.code,float(jet),float(dJet)};
            a.sweep=float(sweep);
            a.substrate[0]=float(n.h);a.substrate[1]=float(std::max(sea,m.h));
            a.basin=now[t].basin;
            a.established=n.established?Arc::saturated:Arc::dry;
            if(n.established&&now[t].q>=21.){
                bool fed=false;
                for(int b=-1;b<=1;b++)for(int x=-1;x<=1;x++){
                    const int other=t+b*row+x;
                    if(nodes[other].receiver!=t)continue;
                    const double flow=now[other].q;
                    const double end=std::min(1.17*flow,std::max(.86*flow,now[t].q));
                    fed|=end>(nodes[other].established?17.:20.);
                }
                if(!fed)a.established=Arc::spring;
            }
            a.receiving=m.limit>sea;
            a.regional=m.tie<0.&&m.limit>sea;
            a.bankDip[0]=float(dip0);a.bankDip[1]=float(dip1);
            a.opening=float(opening);a.rock[0]=float(sample0);a.rock[1]=float(sample1);
            if(a.x1< -202.f||a.y1< -202.f||a.x0>width+202.f||a.y0>width+202.f)continue;
            // The first marine contact can precede an estuary's last
            // node. Keep the final open-water part exactly at sea level.
            double outlet=a.estuary;
            if((m.water==sea||(m.receiver<0&&m.tie>=0.&&m.water<sea+83.))&&n.water>sea){
                double last=n.h;
                for(int l=1;l<=4;l++){
                    double t=l/4.,b=t*(1.-t);
                    double turn=b*((1.-t)*k0-t*k1+4.*b*(sweep+curve*(2.*t-1.)));
                    double h=elevation(n.x+t*dx+turn*ux,n.y+t*dy+turn*uy,n.z+t*dz+turn*uz);
                    if(h<=sea){
                        // Sand and hard capes carry the shoreline up to 200 m further out than this land alone would have it (shoreline.hpp). The river runs on over the beach as far, else it would end there.
                        double end=std::min(1.,(l-1+std::clamp((last-sea)/std::max(.001,last-h),0.,1.))/4.+200./len);
                        outlet=std::max(outlet,1./std::max(.125,end-0.016));
                        break;
                    }
                    last=h;
                }
            }
            outlets.push_back({held,float(std::max(outlet,inlet))});
            heads.push_back(t);arcs.push_back(a);
        }
        // A bounded downstream envelope leaves at least 7% of each
        // original drop. Since every update is monotone, the k-step limit
        // upstream stays below the final available drop at the next node.
        auto cuts=std::make_unique<double[]>(row*row);
        // Carry grade requirements to the next receiving basin before
        // applying the upstream limit. This cuts the sharp embankments
        // formerly seen in channels crossing an enclosed depression.
        for(int epoch=0;epoch<delivery;epoch++){
            std::copy(layer.get()+row*kernel,layer.get()+row*(row-kernel),cuts.get()+row*kernel);
            for(int j=kernel;j<row-kernel;j++)for(int t=j*row+kernel;t<(j+1)*row-kernel;t++){
                int u=nodes[t].receiver;
                if(u<0||now[t].q<11.)continue;
                double available=layer[t]-0.68*(nodes[t].water-nodes[u].water);
                cuts[u]=std::max(cuts[u],available);
            }
            cuts.swap(layer);
        }
        // Project pressure at graph nodes, before evaluating the
        // monotone reach curves. Release the remaining shallow sheet
        // into the reservoir over one hydraulic aperture. A spatially
        // varying projection after interpolation would tilt flat heads.
        for(int j=kernel;j<row-kernel;j++)for(int t=j*row+kernel;t<(j+1)*row-kernel;t++){
            auto& n=nodes[t];
            if(!(n.limit>sea))continue;
            double gap=n.water-n.limit;
            if(gap<=layer[t])layer[t]=gap;
            else{
                double excess=gap-layer[t];
                layer[t]+=excess*fade((1.05-excess)/.68);
            }
        }
        // Project pressure at the actual first shared wet section.
        // On a steep reach this may be well above the gauge centre.
        for(const auto& [t,at]:landings)
            layer[t]=std::min(layer[t],std::max(0.,nodes[t].water-at));
        for(int epoch=0;epoch<passes;epoch++){
            for(int j=kernel;j<row-kernel;j++)for(int t=j*row+kernel;t<(j+1)*row-kernel;t++){
                auto& n=nodes[t];
                int u=n.receiver;
                const double relax=n.limit>sea?1.:.93;
                double available=u<0?n.water-sea:relax*(n.water-nodes[u].water)+prior[u];
                // A narrow valley can lower upstream water, never the
                // common head of the coarser receiving reservoir.
                cuts[t]=n.water<=n.limit?0.:std::min({layer[t],available,n.water-n.limit});
            }
            cuts.swap(prior);
        }
        sections=std::make_unique<Section[]>(arcs.size());
        for(size_t j=0;j<arcs.size();j++){
            int t=heads[j],u=nodes[t].receiver;
            double from=nodes[t].water-prior[t],to=nodes[u].water-prior[u];
            if(outlets[j].held>0.)to=std::min(from,outlets[j].held);
            if((to==sea||nodes[u].tie<0.)&&from>to)arcs[j].estuary=outlets[j].run;
            // A shortened inland plunge can terminate over a signed
            // substrate below sea level. It still enters fresh water.
            arcs[j].seaward=to==sea&&arcs[j].estuary>1.f;
            arcs[j].receiving=(to==sea||nodes[u].receiver<0||(arcs[j].receiving&&to==nodes[u].limit));
            // The mapped lake plane can pass below an isolated higher
            // pocket. Resolve that distinction after incision. Retain
            // the suspended remainder only in the isolated pocket.
            if(nodes[u].receiver<0&&nodes[u].limit>sea&&nodes[u].tie>=0.&&to>nodes[u].limit+1./1024.)
                arcs[j].ds=float(nodes[u].deposit+now[u].load-nodes[t].deposit);
            arcs[j].level=float(from-sea);
            arcs[j].dz=float(to-from);
            arcs[j].section=&sections[j];
            sections[j].from=from;sections[j].to=to;
        }
        // A canonical order keeps the channel mixture invariant when a
        // neighbouring face evaluates the same overlap in a rotated grid.
        std::sort(arcs.begin(),arcs.end(),[](const Arc& a,const Arc& b){return a.order<b.order;});
        if(!rawGeometry)finish();
    }
    void finish(){
        // Both freshly solved and restored geometry must use the final
        // flow threshold and any marine extension when building bins.
        fit();
        local.build(arcs);wide.build(arcs);
    }
    // The archive keeps what the solver found; width and water of a true stream are put on it here, once for each page. Never wider than the solver's: the bins know an arc only as far as that. Steep rock has no loose ground: there the solver's falls stay.
    void fit(){
        if(arcs.empty())return;
        const double x=double(arcs[0].base.x)+arcs[0].rest.x,y=double(arcs[0].base.y)+arcs[0].rest.y,z=double(arcs[0].base.z)+arcs[0].rest.z;
        relief::Origin built;built.init(x,y,z);
        const auto free=[&](Vec p){V edge;return double(value(built.free(V(p),edge)));};
        // Old archives store geometry only. Reconstruct the catchment from
        // the source node, using exactly the same graph as an uncached page.
        // A node is jittered strictly inside its cell. Project its high and low
        // coordinates together before taking the integer part.
        std::vector<Drain::Visit> pending;
        auto upstream=[&](const Arc& a){
            if(a.basin.rain>0.)return a.basin;
            const double p[3]={double(a.base.x)+a.rest.x,double(a.base.y)+a.rest.y,double(a.base.z)+a.rest.z};
            int ax=0;
            for(int d=1;d<3;d++)if(std::abs(p[d])>std::abs(p[ax]))ax=d;
            auto cell=[&](int d){return int(std::floor(project(p[(ax+d)%3],p[ax])/span));};
            const int i=cell(1)+Drain::shift,j=cell(2)+Drain::shift,S=Drain::size;
            const Key k{2*ax+int(p[ax]<0.),int(std::floor(double(i)/S)),int(std::floor(double(j)/S))};
            const auto page=Drain::get(k);
            if(!page->cells)return law::Basin{a.flow,1.};
            const auto b=Drain::yield(page.get(),(i-k.i*S)+(j-k.j*S)*S,pending).amount.basin;
            return b.rain>0.?b:law::Basin{a.flow,1.};
        };
        for(auto& a:arcs){
            const Vec p{float((double(a.base.x)-x)+a.rest.x),float((double(a.base.y)-y)+a.rest.y),float((double(a.base.z)-z)+a.rest.z)},e{p.x+a.length*a.along.x,p.y+a.length*a.along.y,p.z+a.length*a.along.z};
            const double q=a.flow,r=double(a.flow)+a.df,soil=1.-fade((std::abs(double(a.dz))/a.length-.12)/.25);
            const double f=soil*free(p),g=soil*free(e);
            if(f<=0.&&g<=0.)continue;
            const auto b=upstream(a);
            // Interpolate the open flow between the entering and leaving
            // sections. Do not apply a new cut all at once at the node.
            const auto l=law::section(q,a.level,b.inlet()),h=law::section(r,double(a.level)+a.dz,b);
            const double w0=1.+f*(l.width-1.),w1=1.+g*(h.width-1.),s0=1.+f*(l.discharge-1.),s1=1.+g*(h.discharge-1.);
            const double j0=a.jet*w0,j1=(double(a.jet)+a.dJet)*w1;
            const double o0=q+f*(l.open-q),o1=r+g*(h.open-r);
            a.spare=float(a.jet-j0);a.dSpare=float(a.dJet-(j1-j0));a.jet=float(j0);a.dJet=float(j1-j0);a.share=float(s0);a.dShare=float(s1-s0);a.soil=float(f);a.dSoil=float(g-f);a.flow=float(o0);a.df=float(o1-o0);
            // The coarse drainage endpoint can fall on the dry side of the
            // resolved beach. Continue only the last sea-level section
            // across a subcell bar. The receiver keeps its lower floor.
            // law::settle withdraws the stream as the actual bed submerges.
            if(a.seaward&&g>.999&&o1>17.){
                a.shoal=96.f;
                // The largest chart dilation is sqrt(2). The archived
                // 202 m guard still holds 64 m beyond this extra reach.
                const float pad=1.42f*a.shoal;
                a.x0-=pad;a.x1+=pad;a.y0-=pad;a.y1+=pad;
            }
        }
    }
};
// Each tile depends on a finite set of upstream nodes. Keep immutable
// pages. The local hot reference avoids any mutex in the usual ray loop.
IN_FRAME const Tile& fetch(Key key)
#ifdef PART_FRAME
{
    // Within a 5 x 5 flight window, i+5*j is injective modulo 32.
    // Sixteen such windows can occupy these same 512 slots even as
    // they collect along a cube edge. Tags only reject candidates.
    struct Group {
        alignas(64) uint32_t tag[16]={};
        std::shared_ptr<const Tile> data[16];
        std::mutex guard;
        unsigned choice=0;
        std::shared_ptr<const Tile> find(Key key,uint32_t hint){
            std::lock_guard<std::mutex> lock(guard);
            for(unsigned j=0;j<16;++j){
                if(tag[j]==hint&&data[j]&&data[j]->key.same(key))return data[j];
            }
            return {};
        }
    };
    static Group pages[32];
    static std::mutex build[2048];
    static thread_local std::shared_ptr<const Tile> recent[32];
    auto& p=recent[(key.i&7)+8*(key.j&3)];
    if(p&&p->key.same(key))return *p;
    const uint32_t i=key.i,j=key.j,f=key.face;
    const uint32_t hint=i^(j<<13)^(f<<26);
    auto& group=pages[(i+5*j+5*f)&31];
    auto ready=group.find(key,hint);
    if(!ready){
        // Keep slow reconstruction off the publication lock. Builders
        // of the same tile wait on one stripe, then check for a hit.
        std::shared_ptr<const Tile> evicted;
        std::lock_guard<std::mutex> once(build[(i+103*j+503*f)&2047]);
        ready=group.find(key,hint);
        if(!ready){
            ready=std::make_shared<Tile>(key);
            std::lock_guard<std::mutex> lock(group.guard);
            const unsigned slot=group.choice++&15;
            group.tag[slot]=hint;
            evicted=std::move(group.data[slot]);
            group.data[slot]=ready;
        }
    }
    p=std::move(ready);
    return *p;
}
#else
;
#endif
struct Chart{
    int face=0,i=0,j=0;
    float x=0,y=0;
    bool active=false,edge=false;
    Vec base{},rest{};
    struct Axis {
        float a,b,c,d,e,first,second,inverse,stretch;
        void init(double u,double z){
            const double rr=1./(u*u+z*z);
            first=float(u);second=float(z);inverse=float(rr);stretch=float(scaleFace*std::sqrt(rr));
            const double k=scaleFace*std::sqrt(rr)*rr;
            a=float(k*z*z);b=float(-k*u*z);
            c=float(-1.5*k*rr*u*z*z);
            d=float(k*rr*z*(2*u*u-z*z));
            e=float(.5*k*rr*u*(2*z*z-u*u));
        }
        // The quadratic projection is only for acceleration-bin lookup.
        // Its sub-metre remainder fits inside a three metre padding. All
        // physical channel evaluations below use unprojected 3D positions.
        F move(F u,F z)const{
            F local=u*(a+c*u+d*z)+z*(b+e*z);
            auto distant=(sq(u)+sq(z))>10000.f*10000.f;
            if(!any(distant))return local;
            // Rationalize the full perspective bin projection when a
            // telescope looks obliquely across many drainage tiles.
            F q=((2*first+u)*u+(2*second+z)*z)*inverse;
            F d=sqrtF(hi(1.e-6f,1+q));
            return sel(distant,(u-first*q/(1+d))*(stretch/d),local);
        }
    } ax,ay;
    void init(double a,double b,double c){
        const int axis=std::abs(a)>std::abs(b)?(std::abs(a)>std::abs(c)?0:2):
                       (std::abs(b)>std::abs(c)?1:2);
        double v[3]={a,b,c};
        face=2*axis+(v[axis]<0);
        const double s=v[(axis+1)%3],t=v[(axis+2)%3],z=v[axis];
        const double u=project(s,z),w=project(t,z);
        i=int(std::floor(u/width));j=int(std::floor(w/width));
        x=float(u-i*width);y=float(w-j*width);
        ax.init(s,z);ay.init(t,z);
        base={whole(a),whole(b),whole(c)};
        rest={float(a-base.x),float(b-base.y),float(c-base.z)};
        active=true;
        edge=std::max(std::abs(u),std::abs(w))>limit-326000;
    }
    void align(F& x,F& y,F& z)const{
        if(face/2==0){F t=x;x=y;y=z;z=t;}
        else if(face/2==1){F t=z;z=y;y=x;x=t;}
    }
    float empty=0;
    void prepare(){
        if(!active)return;
        // A lower bound in physical metres. A chord is at most 'bend'
        // away from its meander. Beyond this tile's support the chart's
        // maximum dilation bounds the closest possible unlisted arc.
        auto& tile=fetch({face,i,j});
        auto distance=[](float x,const Axis& axis){
            // The norm changes by under .01 across this tile and
            // its guard. Convert missing support back to metres in
            // the same coordinate system as the chart displacement.
            const float scale=std::sqrt(axis.a*axis.a+axis.b*axis.b)+.01f;
            return (std::min(x,width-x)+63.f)/scale;
        };
        empty=std::max(0.f,std::min(distance(x,ax),distance(y,ay))-2.f);
        // The channel survey can span most of a tile. A dry camera
        // still has a finite clear radius to the nearest bank. Measure
        // on the chord axes used by sample(), including curved reaches.
        if(tile.channel)for(const auto& a:tile.channel->arcs){
            float u=(base.x-a.base.x)+(rest.x-float(a.x));
            float v=(base.y-a.base.y)+(rest.y-float(a.y));
            float h=(base.z-a.base.z)+(rest.z-float(a.z));
            float station=u*a.ex+v*a.ey+h*a.ez;
            float along=station-std::clamp(station,0.f,float(a.length));
            float across=std::abs(u*a.nx+v*a.ny+h*a.nz);
            float side=std::max(0.f,across-.125f*float(a.length));
            float lower=std::sqrt(along*along+side*side)-std::sqrt(a.reach2)-1.f;
            if(lower<=0.f){empty=0;return;}
            empty=std::min(empty,lower);
        }
        for(const auto& a:tile.arcs){
            float q=a.flow+std::max(0.f,a.df);
            if(q<=14.f)continue;
            float radius=float(aperture(q,std::max(a.jet+a.spare,a.jet+a.spare+a.dJet+a.dSpare)));
            float bend=.25f*std::max(std::abs(a.k0),std::abs(a.k1))+.25f*std::abs(a.sweep)+.073f*std::abs(a.curve);
            Vec u{(base.x-a.base.x)+(rest.x-a.rest.x),(base.y-a.base.y)+(rest.y-a.rest.y),
                  (base.z-a.base.z)+(rest.z-a.rest.z)};
            auto project=[&](Vec v){return u.x*v.x+u.y*v.y+u.z*v.z;};
            float s=project(a.along);
            float l=s-std::clamp(s,0.f,a.length+a.shoal);
            float r=std::max(0.f,std::abs(project(a.across))-bend);
            float lower=std::sqrt(l*l+r*r)-radius-1.f;
            if(lower<empty)empty=std::max(0.f,lower);
            if(empty==0.f)break;
        }
    }
    float taper()const{
        if(!edge)return 1.f;
        double m=std::min(std::abs(i*double(width)+x),std::abs(j*double(width)+y));
        return float(fade((limit-m-4270.)/3160.));
    }
};

#define PERI_HAS_SUSPENSION 2
template<class T> struct Contact {
    T delta=0,cover=0,dx=0,dy=0,dz=0,wet=0,fx=0,fy=0,fz=0,deposit=0,margin=0,db=0;
    T main=0; // the part of `cover` that belongs to a large river of the atlas
    T soil=0; // 1 where the river runs in loose ground, 0 where it falls over steep rock
    T plunge=0,jet=0,ox=0,oy=0,oz=0;
    T filmDischarge=0; // m^3/s per metre along the actual eroded crest
    T filmTransit=0; // corresponding first moment of time since release
    // The local sediment field is eroded-bed storage. The catchment
    // carries suspended matter in mg/L, premultiplied by moving area.
    T suspension=0,trunk=0,immersed=0,impulse=0,inundation=0,sorted=0;
    // Conditional depth below the local free surface in metres.
    T column=0;
    // Signed channel head relative to the upstream dry bed, in metres.
    // Carry a conditional ordinate so hydraulic influence never depends
    // on observer altitude, launch acceleration or terrain shading.
    T datum=0;
    T bedD=0;
    // Material-only half opening in metres. A dry erosional groove
    // can still carry pressure influence when this opening is zero.
    T bankSpan=0;
    T filmInset=0; // inset in metres, positive where clearance grows across the rim
    // Share of the lift of the rock steps that the brook here has taken along, 0..1 (material only)
    T ride=0;
    // A clipped sample may ride in a valid packet. Discard its
    // unexposed diagnostics and signed zeros just as scalarPoint does.
    void clip(T a){
        if constexpr(std::is_same_v<T,F>){
            auto active=a>0.f;
            if(all(active))return;
            delta=mask(delta,active);cover=mask(cover,active);dx=mask(dx,active);dy=mask(dy,active);
            dz=mask(dz,active);wet=mask(wet,active);fx=mask(fx,active);fy=mask(fy,active);
            fz=mask(fz,active);deposit=mask(deposit,active);margin=mask(margin,active);main=mask(main,active);soil=mask(soil,active);db=mask(db,active);
            plunge=mask(plunge,active);jet=mask(jet,active);filmDischarge=mask(filmDischarge,active);filmTransit=mask(filmTransit,active);ox=mask(ox,active);oy=mask(oy,active);oz=mask(oz,active);
            suspension=mask(suspension,active);trunk=mask(trunk,active);immersed=mask(immersed,active);impulse=mask(impulse,active);
            inundation=mask(inundation,active);sorted=mask(sorted,active);bedD=mask(bedD,active);
            column=mask(column,active);datum=mask(datum,active);bankSpan=mask(bankSpan,active);filmInset=mask(filmInset,active);ride=mask(ride,active);
        }else if(!(a>0.f))*this={};
    }
};
inline float lower(float a,float b){return std::min(a,b);}
inline F lower(F a,float b){return lo(a,b);}
inline float nonnegative(float a){return std::max(a,0.f);}
inline F nonnegative(F a){return hi(a,0.f);}
inline float confined(float t){return std::clamp(t,0.f,1.f);}
inline F confined(F t){return sat(t);}
inline float root(float x){return std::sqrt(std::max(0.f,x));}
inline F root(F x){return sqrtF(x);}
template<class T> inline T ramp(T t){t=confined(t);return t*t*(3.f-2.f*t);}
inline float between(float t){return t>0&&t<1?1.f:0.f;}
inline F between(F t){return mask(1,(t>0)&(t<1));}
inline bool inside(float q){return q<4356.f;}
inline bool humid(float q){return q>14.f;}
inline bool humid(F q){return any(q>14.f);}
inline bool inside(F q){return any(q<4356.f);}
inline bool overlap(float p,float a,float b){return p>a&&p<b;}
inline bool overlap(F p,float a,float b){return any((p>a)&(p<b));}
inline bool positive(float q){return q>0.f;}
inline bool positive(F q){return any(q>0.f);}
inline bool relevant(float x,float y,const Arc& a){
    return x>a.x0&&x<a.x1&&y>a.y0&&y<a.y1;
}
inline bool relevant(F x,F y,const Arc& a){
    return any((x>a.x0)&(x<a.x1)&(y>a.y0)&(y<a.y1));
}
template<class T> struct RimSample {
    T foot,flight,rock,dx,dt,dr,weight;
};
template<bool details,class T,bool resident=false> inline RimSample<T> profileAt(const Rim& lip,T across){
    // Cubic B-splines are positive. Interpolated sheets stay on each
    // side of the control and cannot fold across each other's pools.
    if constexpr(!resident)lip.resolve();
    T u=9.f+lip.scale*across;
    constexpr float border=Rim::wing;
    T coordinate=lower(-lower(-u,border),17.99999f+border);
    T index=bankIndex(coordinate);
    auto j=rimOffset(index+border);
    T x=coordinate-index;
    T a=1.f-x,b=x*x,c=a*a;
    T w0=(1.f/6)*a*c,w3=(1.f/6)*x*b;
    T w2=(1.f/6)+.5f*x*(1.f+x*a);
    T w1=1.f-w2-w0-w3;
    T scale=0;
    if constexpr(details)scale=lip.scale*between((u+border)*(1.f/(18+2*border)));
    auto read=[&](const float* p,T& slope){
        auto [a0,a1,a2,a3]=rimRow<Rim::span>(p,j);
        if constexpr(details)slope=scale*((a2-a1)*(1.f-.5f*(c+b))+.5f*((a1-a0)*c+(a3-a2)*b));
        return ((w0*a0+w1*a1)+w2*a2)+w3*a3;
    };
    RimSample<T> q{};
    q.foot=read(lip.shift,q.dx);q.flight=read(lip.run,q.dt);q.rock=read(lip.ridge,q.dr);
    if constexpr(details){
        T unused=0;
        q.weight=read(lip.tributary,unused);
    }
    return q;
}
template<class T> struct Retreat {T pass=0,along=0,side=0;};
template<bool details,class T> inline Retreat<T> spalled(const Rim& lip,T across,T pass,const RimSample<T>& profile){
    // No displacement in the wetted cross section. The gate opens
    // only once the strip has been fully uncovered by channel incision.
    T dry=confined((profile.rock-.178f)*1.042f);
    if(!positive(dry)||!overlap(pass,0.f,1.f))return {};
    constexpr float count=float(Rim::beds),span=float(Rim::span);
    T s=lower(nonnegative((10.f+Rim::wing)+lip.scale*across),span-1.00001f);
    T p=lower(nonnegative(pass*count),count-.00001f);
    T i=bankIndex(s),j=bankIndex(p);
    auto address=rimOffset(j*span+i);
    T x=s-i,y=p-j;
    T u=x*x*(3.f-2.f*x),v=y*y*(3.f-2.f*y);
    const auto* src=lip.panel->face;
    T a=readRim(src,address),b=readRim(src+1,address);
    T c=readRim(src+Rim::span,address),d=readRim(src+Rim::span+1,address);
    T top=a+(b-a)*u,bottom=c+(d-c)*u;
    T raw=top+(bottom-top)*v;
    T opacity=dry*dry*(3.f-2.f*dry);
    T inside=between(pass);
    Retreat<T> h;
    h.pass=raw*opacity*inside;
    if constexpr(details){
        h.along=(bottom-top)*(6.f*count)*y*(1.f-y)*opacity*inside;
        T side=((b-a)+((d-c)-(b-a))*v)*(6.f*lip.scale)*x*(1.f-x);
        h.side=(side*opacity+raw*(6.f*1.042f)*dry*(1.f-dry)*profile.dr)*inside;
    }
    return h;
}
template<class T> struct Crossing {T from,span,advance,area;};
template<bool details,class T> inline Crossing<T> deflect(const Rim& lip,T pass,T across){
    lip.resolve();
    // Ahead of the actual lip the inverse transport is the identity.
    if constexpr(!details)if(!positive(pass))return {across,0.f,0.f,1.f};
    T s=lower(nonnegative(9.f+lip.scale*across),17.99999f);
    T i=bankIndex(s),x=s-i;
    auto j=rimOffset(i);
    T a=1.f-x,b=x*x,c=a*a;
    T w0=(1.f/6)*a*c,w3=(1.f/6)*x*b;
    T w2=(1.f/6)+.5f*x*(1.f+x*a);
    T w1=1.f-w2-w0-w3;
    auto [a0,a1,a2,a3]=rimRow<Rim::n+2>(lip.carry,j);
    T d=(((w0*a0+w1*a1)+w2*a2)+w3*a3)*(1.f/lip.scale);
    T v=confined(pass),phase=v*v*(3.f-2.f*v);
    Crossing<T> h{across-phase*d,d};
    if constexpr(details){
        T t=(a2-a1)*(1.f-.5f*(c+b))+.5f*((a1-a0)*c+(a3-a2)*b);
        h.advance=6.f*v*(1.f-v)*d;
        h.area=1.f-phase*t;
    }
    return h;
}
template<class T> struct Transfer {
    T take=0,shift=0,offset=0,bypass=0,aperture=0,apertureT=0,discharge=0,transit=0;
    T carrier=0,launch=0,slew=0,clearance=0,lip=0,orientation=0;
};
template<class T> inline void divert(Transfer<T>& flux,const Rim& lip,T across,T onset,T pulse,T blocked,T slew,T rock,T normal,T area,T obstacle){
    T x=lip.scale*across;
    T p=lower(nonnegative(16.f+2.f*x),32.f);
    T i=lower(bankIndex(p),31.f);
    auto j=rimOffset(i);
    T a=readRim(lip.throat,j),b=readRim(lip.throat+1,j);
    // The inverse map carries dy/dY. A metre of free margin at
    // the crest spans 1/area metres on this strip. A second rim
    // in the packet contributes only where its own pulse is active.
    T left=readRim(lip.clearance,j),right=readRim(lip.clearance+1,j);
    // A clipped sample has zero distance everywhere behind the
    // half-open contour. On that interval walk back from the open
    // sample at unit slope, stopping at the actual crossing.
    T u=p-i;
    T room=left+u*(right-left);
    const float h=.5f/lip.scale;
    T l=left-u*h,r=right-(1.f-u)*h;
    if constexpr(std::is_same_v<T,F>)room=sel(left*right>0.f,room,hi(0.f,hi(l,r)));
    else if(left*right<=0.f)room=std::max(0.f,std::max(l,r));
    flux.clearance=flux.clearance+pulse*room/area;
    // Opposite edges of a strip shift in the same world direction.
    // Carry the sign of the local derivative of free distance.
    flux.orientation=flux.orientation+pulse*(right-left);
    flux.lip=flux.lip+pulse;
    a=a+i;b=b+i+1.f;
    if(positive(.50f-onset)){
        T core=ramp((.50f-onset)*25.f);
        auto slot=[&](T v){
            T c=lower(-lower(-v,-lip.coreLeft),lip.coreRight);
            return v+core*(c-v);
        };
        a=slot(a);b=slot(b);
    }
    T d=.5f*(a+(p-i)*(b-a)-16.f)-x;
    T steer=ramp((trunks::peak(d,0.f-d)-.25f)*(1.f/.21f));
    T impound=ramp((blocked-.06f)*(1.f/.28f));
    T take=trunks::peak(steer*ramp(pulse*(1.f/.31f)),impound);
    // Narrow residual slots can fall between two surveyed samples.
    // Once the barrier is exposed, follow the derivative of the same
    // continuous pressure profile. Keep longitudinal momentum through
    // the slot and yield cross-bank steering to the exposed rib.
    T active=ramp((onset-.49f)*(1.f/.15f))*ramp((pulse-.34f)*(1.f/.14f))*
        (ramp((rock+.24f)*(1.f/.16f))*ramp((.51f-rock)*5.f));
    T side=(.66f*take)*d/root(.0225f+d*d);
    if(positive(active)){
        T lock=ramp((blocked-.025f)*(1.f/.275f));
        T steerAway=(0.f-normal)/root(.0025f+normal*normal);
        take=take+active*(.64f*lock-take);
        side=side+active*(.57f*steerAway*lock-side);
        flux.bypass=flux.bypass+active*lock*obstacle;
    }
    take=take*obstacle;
    flux.take=flux.take+take;
    flux.shift=flux.shift+side*obstacle+(1.f-take)*slew;
}
template<bool material,class T> inline Stage<T> sheetAt(const Arc& arc,T v0,T across,Transfer<T>* flux=nullptr){
    T neck=0,release=0,neckT=0,releaseT=0;
    const auto& path=arc.section->path;
    T pool=confined((v0-path.dock)*path.scale);
    T water=arc.level-path.pool*(pool*pool*(3.f-2.f*pool));
    T fall=0,rapid=0,roller=0,air=0,crossT=0,opening=1,runout=1,issued=0;
    if constexpr(material)fall=(path.pool*path.scale*6.f)*pool*(1.f-pool);
    for(int i=0;i<path.count;i++){
        const auto& step=path.ledge[i];
        T pass=(v0-step.start)*step.inv;
        if(!overlap(v0,step.inlet,step.outlet)){
            water=water-step.drop*confined(pass);
            continue;
        }
        T x=confined(pass),l=x*x;
        // Where supercritical water accelerates the free section
        // contracts. Momentum then scours a wider plunge pool.
        T local=(v0-step.start)*step.adjust+step.edge;
        T a0=confined(.93f+1.17f*local),a1=confined(1.69f*local-.91f);
        T b0=confined(1.37f*local-.89f),b1=confined(.67f*local-.97f);
        neck=neck+step.work*(a0*a0*(3.f-2.f*a0)-a1*a1*(3.f-2.f*a1));
        release=release+step.work*(b0*b0*(3.f-2.f*b0)-b1*b1*(3.f-2.f*b1));
        if constexpr(material){
            const float f=step.work*step.adjust*6.f;
            neckT=neckT+f*(1.17f*a0*(1.f-a0)-1.69f*a1*(1.f-a1));
            releaseT=releaseT+f*(1.37f*b0*(1.f-b0)-.67f*b1*(1.f-b1));
        }
        // Blend a rough ramp with a gravity-driven jet. The last
        // term rounds the hydraulic jump into a stationary pool.
        // Solve each strip of the eroded lip separately. Before
        // contact with the plunge pool it follows a ballistic arc.
        // A free sheet carries the width used to solve its crest.
        // Overlap between two adjacent scour zones expands one bank,
        // never the sum of two. Recover the ordinary channel on both
        // ends before the next junction, with zero terminal slope.
        if(step.rim&&flux){
            const float lead=std::max(path.recover,1.f/step.start);
            const float tail=std::max(path.recover,1.f/((1.f-step.start)-1.f/step.inv));
            const float radius=9.2f/step.rim->scale;
            T begin=v0-step.start,end=1.f/step.inv-begin;
            T a=confined(1.f+begin*lead),b=confined(1.f+end*tail);
            T in=a*a*(3.f-2.f*a),out=b*b*(3.f-2.f*b);
            T weight=in*out,deficit=radius-flux->aperture;
            if constexpr(material){
                T slope=6.f*(a*(1.f-a)*lead*out-b*(1.f-b)*tail*in);
                flux->apertureT=flux->apertureT*(1.f-weight)+deficit*slope;
            }
            flux->aperture=flux->aperture+deficit*weight;
        }
        T jetOpen=1,age=x;
        if(step.rim&&overlap(pass,step.rim->before,step.rim->after)){
            const auto& lip=*step.rim;
            auto splay=deflect<material>(lip,pass,across);
            auto p=profileAt<material,T,true>(lip,splay.from);
            T reciprocal=1.f/p.flight;
            auto panel=spalled<material>(lip,splay.from,pass,p);
            T jet=((pass-p.foot)+panel.pass)*reciprocal;
            x=confined(jet);l=x*x;
            // The surveyed run includes the receiving hydraulic jump.
            // Carry ballistic time only to the roller. A quintic then
            // matches elevation, slope and curvature to still water.
            T elapsed=x*lip.clock;
            if constexpr(material)age=lower(elapsed,1.f);
            T half=lower(elapsed,.5f);
            T k=confined((1.f-x)*lip.roller);
            T contact=1.f-k;
            T down=half*half+(.75f-k*k*k*(.75f+contact*(lip.joint0+contact*lip.joint1)));
            T a=confined(1.f+pass/(-lip.before));
            T b=confined((lip.after-pass)/(lip.after-1.f));
            T onset=a*a*(3.f-2.f*a),out=b*b*(3.f-2.f*b);
            T pulse=onset*out;
            T protrusion=lip.relief*nonnegative(p.rock);
            // The rock stands above the free sheet only where the
            // closing frontal area is larger than the exposed flow.
            T gap0=confined((p.rock+.069f)*4.42f);
            T gap=gap0*gap0*(3.f-2.f*gap0);
            T bare=confined(2.f*pulse*gap-1.f);
            T lift=bare*bare*(3.f-2.f*bare);
            water=water-step.drop*down+protrusion*lift;
            if constexpr(material){
                T slope=k*k*(2.f*half*lip.clock+contact*
                    (2.f*lip.clock*(.5f+lip.clock)+contact*(5.f*lip.roller*lip.joint1)));
                T lateral=slope*(step.drop*reciprocal);
                T pulseT=6.f*(a*(1.f-a)*out/(-lip.before)-b*(1.f-b)*onset/(lip.after-1.f));
                T liftT=12.f*protrusion*bare*(1.f-bare);
                T lipSlope=lip.relief*lift*between(p.rock*.5f)+
                    (6.f*4.42f)*liftT*pulse*gap0*(1.f-gap0);
                // h(p,y)=H(p,y-phase*d). Transform both pressure
                // derivatives and follow the same material streamline
                // when reconstructing the horizontal velocity.
                T slopeY=lateral*((p.dx+x*p.dt)-panel.side)+lipSlope*p.dr;
                fall=fall+step.inv*(lateral*(1.f+panel.along)-liftT*gap*pulseT+slopeY*splay.advance);
                crossT=crossT+slopeY*splay.area;
                jetOpen=1.f-pulse*gap;
                if(flux){
                    T slew=(splay.advance/splay.area)*(step.inv*arc.estuary*arc.inv);
                    // The crest diverts water around exposed ribs. Past
                    // the roller let the current align with the channel
                    // as the same ribs submerge. Preserve pressure, stored
                    // water and the jet's measured release coordinates.
                    T joined=ramp(2.f*(onset-pulse))*ramp(1.f-k)*(1.f-lift);
                    divert(*flux,lip,splay.from,onset,pulse,pulse*gap,slew,p.rock,p.dr*(1.f/lip.scale),splay.area,1.f-joined);
                    // Along a released strip, d(age)/dt=1 and its
                    // transverse label is constant. Carry that velocity
                    // from the lip to the start of the stationary roller.
                    T gate=ramp((pass-lip.before)/(p.foot-lip.before))*ramp(k)*(1.f-gap);
                    flux->carrier=flux->carrier+gate;
                    flux->launch=flux->launch+gate*p.flight*lip.launch;
                    flux->slew=flux->slew+gate*slew;
                    T spread=ramp(p.foot+x*p.flight)-ramp(p.foot);
                    flux->offset=flux->offset+pulse*spread*splay.span;
                    const float u=path.critical;
                    // Y is the observer's cross coordinate, y the release
                    // address. Transport q(y) dy = q(Y) dY through the
                    // moving strip by the actual Jacobian dy/dY.
                    T dQ=(u*u*u*(1.f/9.81f))*p.weight*(splay.area*pulse);
                    flux->discharge=flux->discharge+dQ;
                    // The Eulerian speed is clipped by aeration and
                    // by contact with the pool. Age keeps advancing
                    // through the jump. Average over delivered water.
                    flux->transit=flux->transit+dQ*elapsed*(step.speed*(1.f/9.81f));
                }
                opening=opening*jetOpen;
                runout=runout+pulse*(p.flight-1.f);
                // Remember where this strip was released. Reconstruct
                // the chord from the measured meander, not a local
                // Euler extrapolation of the tangent velocity.
                issued=issued+pulse*x*p.flight*(1.f/(step.inv*arc.estuary));
                pass=pass+(jet-pass)*pulse;
            }
        }else{
            // The falling limb starts with gravitational curvature.
            // Match both slope and curvature to the receiving pool
            // to suppress a sharp normal change at the hydraulic jump.
            T lip=l*(1.f+(1.f-x)*(2.f*(1.f-step.roll)+step.roll*l*(9.f-7.f*x)));
            water=water-step.drop*lip;
            if constexpr(material){
                T gradient=x*(1.f-x)*(6.f*(1.f-step.roll)+2.f*step.roll*(1.f-x)*(1.f+2.f*x+21.f*l));
                fall=fall+(step.drop*step.inv)*gradient;
            }
        }
        if constexpr(material){
            T pulse=(.51f+.49f*step.roll)*ramp(1.f+pass*step.before)*(1.f-ramp((pass-.91f)*step.after));
            rapid=rapid+nonnegative(pulse-rapid);
            // Resolve the vertical velocity from release height.
            // The submerged jump spreads over approximately two
            // jet lengths and loses momentum through entrainment.
            T sink=ramp((pass-.81f)*5.92f);
            T spray=step.speed*sink/(1.f+1.81f*nonnegative(pass-1.f));
            T recovery=1.f-ramp((pass-1.42f)*.561f);
            roller=roller+jetOpen*spray*recovery*(.16f+.84f*step.roll);
            // The speed of the fall at this height, also over the rock beside the water: that rock gets its spray.
            if(step.rim)air=air+step.speed*age*(1.f-ramp((pass-1.f)*2.12f));
        }
    }
    if(path.count){
        // Preserve a common bank radius at shared pool endpoints.
        T a=confined(v0*path.recover),b=confined((1.f-v0)*path.recover);
        T in=a*a*(3.f-2.f*a),out=b*b*(3.f-2.f*b),envelope=in*out;
        if constexpr(material){
            T slope=(6.f*path.recover)*(a*(1.f-a)*out-b*(1.f-b)*in);
            neckT=neckT*envelope+neck*slope;
            releaseT=releaseT*envelope+release*slope;
        }
        neck=neck*envelope;
        release=release*envelope;
    }
    return {water,neck,release,neckT,releaseT,fall,rapid,roller,air,crossT,opening,runout,issued};
}
inline void endpoints(const Arc& arc){
    arc.section->cap[0]=sheetAt<true>(arc,0.f,0.f);
    arc.section->cap[1]=sheetAt<true>(arc,1.f,0.f);
}
inline bool lowerEnd(F t){return !any(t>0.f);}
inline bool upperEnd(F t){return !any(t<1.f);}
inline bool lowerEnd(float t){return t<=0.f;}
inline bool upperEnd(float t){return t>=1.f;}
template<bool material,class T> inline Stage<T> releaseAt(const Arc& arc,T v0,T across,Transfer<T>* flux=nullptr){
    // At a junction the projection often places the entire wavefront
    // on one endpoint. All lanes share this exact scalar stage.
    int key=lowerEnd(v0)?0:upperEnd(v0)?1:-1;
    if(key<0)return sheetAt<material>(arc,v0,across,flux);
    const auto& c=arc.section->cap[key];
    return {c.water,c.neck,c.release,c.neckT,c.releaseT,c.fall,c.rapid,c.roller,c.air,c.crossT,c.open,c.runout,c.issued};
}
// Pressure-only terrain contacts require the height, active footprint
// and distance to the competing bank. Keep the full optical and motion
// payload out of every substep of this solve. Scalar queries, published
// gateway probes and final material receivers keep their public shape.
template<class T> struct Hydraulic {
    T delta=0,cover=0,margin=0,main=0,soil=0;
    inline void clip(T aperture){
        auto use=aperture>0.f;
        if(!all(use)){
            delta=mask(delta,use);cover=mask(cover,use);margin=mask(margin,use);main=mask(main,use);soil=mask(soil,use);
        }
    }
    inline operator Contact<T>()const{
        Contact<T> q;
        q.delta=delta;q.cover=cover;q.margin=margin;q.main=main;q.soil=soil;
        return q;
    }
};
template<bool material,class T,bool pressure>
using PathContact=std::conditional_t<!pressure||material||!std::is_same_v<T,F>,Contact<T>,Hydraulic<T>>;
template<bool material,class T,bool pressure=false>
inline PathContact<material,T,pressure> localShape(const Tile& tile,const Bin& bin,T x,T y,T landBed,T alpha,T banks,Vec origin,T px,T py,T pz,Vec rest={},T* drop=nullptr,T* drySlope=nullptr,T lift=T(0),T blur=T(0)){
    if(bin.first==bin.last)return {};
    T z=0,mass=0,dry=1,wet=0,fx=0,fy=0,fz=0,deposit=0,margin=0,soil=0;
    T available=0,current=0,shock=0,flight=0,ox=0,oy=0,oz=0,column=0,discharge=0,transit=0,bankSpan=0,filmInset=0;
    T crossing=0,cleared=0,carved=0;
    T seatBed=0,datum=0,ridden=0;
    T totalX=0,totalY=0,totalZ=0,massX=0,massY=0,massZ=0,dryX=0,dryY=0,dryZ=0,totalB=0,massB=0,dryB=0;
    for(uint16_t index:bin){
        const auto& arc=tile.arcs[index];
        if(!relevant(x,y,arc))continue;
        const Vec e=arc.along,b=arc.across;
        // Subtract the matching integral offsets before the residuals.
        // On a long sightline the 0–32 m arc offsets would otherwise
        // lose a fraction of a millimetre against a 5 km camera shift.
        T u=((origin.x-arc.base.x)+px)+(rest.x-arc.rest.x);
        T v=((origin.y-arc.base.y)+py)+(rest.y-arc.rest.y);
        T h=((origin.z-arc.base.z)+pz)+(rest.z-arc.rest.z);
        T projection=u*e.x+v*e.y+h*e.z;
        T station=projection*arc.inv;
        T t=confined(station);
        T s=t*(1.f-t);
        T bow=(1.f-t)*arc.k0-t*arc.k1+4.f*s*(arc.sweep+arc.curve*(2.f*t-1.f));
        T bend=s*bow;
        T along=projection-t*arc.length,across=u*b.x+v*b.y+h*b.z-bend;
        if(arc.shoal>0.f)along=along-lower(nonnegative(along),arc.shoal);
        // Flatten each end cap along the chord. The terminal pool
        // still covers its own section but yields to a tributary that
        // already descends past the junction.
        T r2=4.f*along*along+across*across;
        if(!inside(r2+blur))continue;
        // A pixel cannot show the sharp foot of a narrow cut: round it by the pixel (blur, square metres). A cut narrower than the pixel is gone and costs nothing.
        // How far the water is stays exact, its share of the pixel is counted from it.
        T distance=root(.01f+blur+r2),reached=root(.01f+r2);
        T q=arc.flow+arc.df*t;
        if(!humid(q))continue;
        T qRoot=root(q);
        T nominal=lower(1.43f+.936f*qRoot,21.f);
        T radius=nominal+7.56f*(confined(.5f+banks*(1.f/5.4f))-.5f);
        T spread=radius,jet=arc.jet+t*arc.dJet,spare=arc.spare+t*arc.dSpare;
        // The discharge is linear along this link. If either endpoint
        // can expose a flood bench include its high-water envelope in
        // this cheap bound before resolving the physical section.
        const bool lowFlow=arc.flow+std::min(0.f,arc.df)<29.f;
        T flood=nominal+3.78f;
        T outer=lowFlow?flood:radius;
        if(!positive(19.f+5.33f*outer*(jet+spare)-distance)){
            // At a free drop, use the same mid-link hydraulic width
            // that bounds every transported strip of the surveyed rim.
            if(arc.dz>-.78f)continue;
            const float half=(arc.jet+arc.spare+.5f*(arc.dJet+arc.dSpare))*std::min(21.f,1.43f+.936f*std::sqrt(arc.flow));
            if(!positive(19.01f+4.3f*half-distance))continue;
        }
        arc.resolve();
        T v0=confined(t*arc.estuary);
        const auto& path=arc.section->path;
        // The eroded channel can persist in a losing reach. Recover the
        // physical stage before the mobile fraction grows from zero.
        const float minimum=arc.established?17.f:20.f;
        const float falloff=arc.established?1.f/3:1.f/6;
        T arrival=1,strength=1,seep=1,throat=0,surplus=1,liquid=1;
        T low=0,reserve=0,scar=0,scour=0;
        float step=path.dCut;
        if(lowFlow){
            arrival=confined((q-14.f)*falloff);
            strength=arrival*arrival*(3.f-2.f*arrival);
            // The first thread emerges independently of rock roughness.
            // Beyond that point surface relief shapes its banks.
            seep=confined(q-minimum);
            throat=.38f*seep*seep*(3.f-2.f*seep);
            surplus=confined((q-21.f)*(1.f/8));
            liquid=surplus*surplus*(3.f-2.f*surplus);
            low=confined((29.f-q)*(1.f/7));
            reserve=low*low*(3.f-2.f*low);
            scar=path.cut+step*t;
            scour=scar*reserve;
        }
        // Dry rock keeps its steps. As the hydraulic section takes
        // over, its solved stage owns the bed. Otherwise the relief
        // can lift a flowing reach above its own upstream water.
        const T keep=1.f-strength,bed=landBed-lift*keep;
        Transfer<T> diverted;
        auto [water,neck,release,neckT,releaseT,fall,rapid,roller,air,crossT,opening,runout,issued]=releaseAt<material>(arc,v0,across,&diverted);
        // A receiving lake or ocean sets the final horizontal water
        // plane. Spread only after that plane has been reached. The
        // same flaring section loses downstream momentum in the pool.
        T mouth=0,flare=0;
        if(path.lowerPool>0.f){
            T a=confined((1.f-v0)*path.lowerPool);
            mouth=1.f-a*a*(3.f-2.f*a);
            if constexpr(material)flare=(6.f*.37f*path.lowerPool)*a*(1.f-a);
        }
        T change=confined(.5f+0.413f*release-0.445f*neck+.37f*mouth);
        T breadth=.57f+.86f*change;
        radius=radius*jet*breadth;
        T widening=0;
        if(path.inlet>0.f){
            // A 20 cm rounded maximum joins the eroded bank to the
            // width required by the free sheet without a normal kink.
            T excess=nonnegative(diverted.aperture-radius);
            widening=confined(5.f*excess);
            radius=radius+(excess-.1f*widening)*widening;
        }
        T full=flood*jet*1.43f;
        T rim=lowFlow?radius+scour*(full-radius):radius;
        // The stream is narrow, its valley is not: the land comes down to the water over the width that the solver's bed took, 5 to 20 degrees steep.
        T reach=lower(19.f+3.72f*(rim+spread*breadth*spare),66.f);
        T bankfull=radius;
        if(lowFlow)radius=bankfull*liquid+throat*(1.f-liquid);
        // The first saturated section is fed from the ground along
        // a seepage face. Expose mobile water over a few channel
        // widths, with the full supply in place before a free sheet.
        T emerged=1,sourceT=0;
        if(arc.established==Arc::spring){
            const float rate=std::max({2.8f,.23f*path.recover,path.inlet});
            const float slot=.38f*std::sqrt(arc.flow/21.f)*(.75f+.25f*arc.jet);
            T a=confined(rate*v0);
            emerged=a*a*(3.f-2.f*a);
            if constexpr(material)
                sourceT=(6.f*rate*arc.estuary)*a*(1.f-a)*(radius-slot);
            radius=radius+(1.f-emerged)*(slot-radius);
        }
        T mobility=1;
        const bool mobile=lowFlow||arc.established==Arc::spring;
        if(mobile)mobility=radius/bankfull;
        if(!positive(reach-distance))continue;
        T amount=1,w=0,derivative=0,turn=0,pond=opening;
        if constexpr(material){
            turn=-arc.k0-arc.k1+4.f*(arc.sweep*(1.f-2.f*t)+arc.curve*(6.f*s-1.f));
            derivative=(1.f-2.f*t)*bow+s*turn;
        }
        // In the wetted core both the breakline and the terrace gate are
        // exactly saturated. The transition and its derivatives vanish.
        // Leave the curved streamline and full hydraulic slope intact.
        if(arc.estuary==1.f&&!positive(radius-64.f)&&
           !positive(distance-(radius-2.01f))&&!positive(1.f-arrival)){
            w=1.f/(.0039063f+r2);
            z=z+w*(water-bed);
            mass=mass+w;ridden=ridden+w*keep;
            if constexpr(material){
                T gate=ramp(station*33.f)*ramp((1.f-station)*33.f)*arc.inv;
                T offset=4.f*along-across*derivative*gate;
                T radial=1.f/distance;
                T ux=(offset*e.x+across*b.x)*radial,uy=(offset*e.y+across*b.y)*radial;
                T uz=(offset*e.z+across*b.z)*radial;
                T weightSlope=(2.f*distance*w)/(.1024f+r2);
                T wx=0.f-ux*weightSlope,wy=0.f-uy*weightSlope,wz=0.f-uz*weightSlope;
                T slope=(0.f-fall)-derivative*crossT;
                T zx=slope*(e.x*gate)+crossT*b.x;
                T zy=slope*(e.y*gate)+crossT*b.y;
                T zz=slope*(e.z*gate)+crossT*b.z;
                totalX=totalX+w*zx+wx*(water-bed);
                totalY=totalY+w*zy+wy*(water-bed);
                totalZ=totalZ+w*zz+wz*(water-bed);
                massX=massX+wx;massY=massY+wy;massZ=massZ+wz;
                dryX=0;dryY=0;dryZ=0;dryB=0;
            }
        }else{
            T skirt=1.f/(reach-rim-.42f);
            T a=confined((reach-distance)*skirt);
            T shelf=confined((distance-rim-.38f)*(1.f/13.6f));
            T toe=.37f-.3f*scour;
            T side=1.f-toe*shelf*shelf*(3.f-2.f*shelf);
            T brim=a*a*(3.f-2.f*a)*side;
            amount=strength*brim;
            T bank=nonnegative(distance-radius);
            T coast=1,coastSlope=0,marine=0,marineSlope=0;
            T offshore=lower(bed,0.f);
            if(arc.seaward){
                T mouth=confined(water*(1.f/6.4f));
                coast=mouth*mouth*(3.f-2.f*mouth);
                // Keep the emerged channel above every coastal pebble.
                // Only the profile beyond sea level rejoins the ocean bed.
                T a=confined(((arc.shoal>0.f?station:t)*arc.estuary-1.f)*4.f);
                marine=a*a*(3.f-2.f*a);
                if constexpr(material){
                    coastSlope=mouth*(1.f-mouth)*(6.f/6.4f);
                    marineSlope=a*(1.f-a)*(24.f*arc.estuary);
                }
            }
            // The wetted width is a hydraulic boundary. Over the dry
            // valley walls continue the measured substrate, smoothing
            // the abrupt change in water level over the bank's runout.
            T terrace=bank*(.255f+.0047f*bank+.043f*banks);
            T recovery=0,benchSlope=0,cutSlope=0;
            if(path.split>0.f){
                T u=1.f-v0;
                T wall=v0*(u*u*(3.f*path.grade0)+v0*(u*(3.f*path.grade1)+v0*arc.dz));
                T relief=(arc.level-water)+wall;
                T extent=.45f*trunks::peak(relief,0.f-relief);
                T split=path.split/(1.f+path.split*extent);
                T v=bank*split,curve=1.f/(1.f+v*v);
                recovery=v*v*curve;
                terrace=terrace+relief*recovery;
                if constexpr(material){
                    T wr=(3.f*path.grade0)*u*u+(6.f*(path.grade1-path.grade0))*u*v0+
                            (3.f*(arc.dz-path.grade1))*v0*v0;
                    benchSlope=(2.f*split)*v*curve*curve*relief;
                    recovery=recovery*(1.f-2.f*extent*split*curve);
                    cutSlope=wr*between(v0);
                }
            }
            // A submerged receiver cannot support an emergent alluvial
            // shoulder. Recover the dry bank over a depth comparable
            // to its height, so steep relief cannot sharpen the shore.
            T bankGain=coast,coastBed=0,toePressure=0,toeSlope=0,toeBed=0;
            if(arc.receiving&&!arc.seaward&&arc.level+arc.dz>0.f){
                T height=nonnegative(terrace);
                T inv=1.f/(.84f+.85f*height);
                T depth=confined(((arc.level+arc.dz)-bed)*inv);
                T submerged=depth*depth*(3.f-2.f*depth);
                T screen=confined(1.f+((arc.level+arc.dz)-water)*.5f);
                T seat=screen*screen*(3.f-2.f*screen);
                coast=1.f-submerged*seat;
                // The submerged flank joins the receiving bed below
                // the waterline. Limit the depression to one critical
                // flow depth. Spread the transition over the existing
                // shoulder and three critical depths of bank run.
                // Keep the entire moving corridor and its wet margin.
                if(!arc.regional){
                    const float h=(1.f/9.81f)*path.critical*path.critical;
                    const float slope=1.f/(.84f+3.f*h);
                    T apron=confined((bank-.25f)*slope);
                    T area=apron*apron*(3.f-2.f*apron);
                    T room=nonnegative((arc.level+arc.dz)-bed);
                    T share=h/(h+room),cut=room*share;
                    toePressure=area*cut;
                    if constexpr(material){
                        toeSlope=(coast-1.f)*cut*apron*(1.f-apron)*(6.f*slope);
                        toeBed=(1.f-coast)*area*share*share;
                    }
                }
                if constexpr(material){
                    coastSlope=3.f*submerged*screen*(1.f-screen);
                    coastBed=6.f*depth*(1.f-depth)*seat*inv;
                    T rising=height;
                    if(!arc.regional){
                        if constexpr(std::is_same_v<T,F>)rising=rising+mask(toePressure,terrace>0.f);
                        else if(terrace>0.f)rising=rising+toePressure;
                    }
                    bankGain=coast+6.f*depth*depth*(1.f-depth)*seat*(.85f*rising*inv);
                }
            }
            T target=water+terrace*coast+marine*offshore-(1.f-coast)*toePressure;
            T inv=1.f/(0.0039063f+r2);
            // Keep the pressure high through the wetted edge. Transfer
            // from 2 m inside the stream to 1.25 m up the exposed bank.
            // An adjacent dry hillside can then join smoothly without
            // lifting the water into a false lateral waterfall.
            T own=confined((1.25f+(radius-distance))*(1.f/3.25f));
            // Distribute pressure according to the active discharge.
            // A dry tributary can cut its own bank without raising the
            // water surface of a larger channel at the confluence.
            T core=.953125f*own*own*own*(10.f+own*(6.f*own-15.f))*strength;
            T base=.046875f+core;
            T square=base*base,lock=square*square;
            w=amount*lock*inv;
            z=z+w*(target-bed);
            mass=mass+w;ridden=ridden+w*keep;
            if constexpr(material){
                // An incident channel and its successor share an endpoint.
                // Filter derivative discontinuities over a few metres there.
                // This changes only the finite footprint of the shading normal.
                T gate=ramp(station*33.f)*ramp((1.f-station)*33.f)*arc.inv;
                T tx=e.x*gate,ty=e.y*gate,tz=e.z*gate;
                T radial=1.f/distance;
                T offset=4.f*along-across*derivative*gate;
                T ux=(offset*e.x+across*b.x)*radial,uy=(offset*e.y+across*b.y)*radial,uz=(offset*e.z+across*b.z)*radial;
                T cl=arrival*(1.f-arrival)*(6.f*falloff*arc.df)*brim;
                // The profile width depends on supply and substrate. Include
                // the derivative of both the wetted bed and the eroded skirt.
                T g0=-6.f*a*(1.f-a)*strength*skirt*side;
                T g1=(-6.f/13.6f)*toe*shelf*(1.f-shelf)*strength*a*a*(3.f-2.f*a);
                T gradient=g0+g1;
                T widthSlope=-g0*(a+3.72f*(1.f-a)*between(reach*(1.f/66)))-g1;
                T nominalT=.468f*arc.df/qRoot*between(qRoot*(.936f/19.57f));
                T widthT=jet*nominalT+spread*arc.dJet;
                T stretch=(.86f*arc.estuary)*between(change)*between(v0)*(0.413f*releaseT-0.445f*neckT+flare);
                widthT=widthT*breadth+spread*jet*stretch;
                T widthB=1.4f*jet*breadth*between(.5f+banks*(1.f/5.4f));
                if(path.inlet>0.f){
                    widthT=widthT+widening*(diverted.apertureT*arc.estuary*between(v0)-widthT);
                    widthB=widthB*(1.f-widening);
                }
                T fullT=(nominalT*jet+flood*arc.dJet)*1.43f;
                T scourT=step*reserve-scar*low*(1.f-low)*((6.f/7)*arc.df);
                T rimT=widthT+scour*(fullT-widthT)+scourT*(full-bankfull);
                T toeT=(.3f*scourT)*shelf*shelf*(3.f-2.f*shelf)*strength*a*a*(3.f-2.f*a);
                T weightT=cl+widthSlope*rimT+toeT;
                const T room=-g0*3.72f*(1.f-a)*between(reach*(1.f/66));
                weightT=weightT+room*(breadth*(nominalT*spare+spread*arc.dSpare)+spread*spare*stretch);
                T ax=gradient*ux+weightT*tx,ay=gradient*uy+weightT*ty,az=gradient*uz+weightT*tz,ab=widthSlope*widthB*(1.f-scour)+room*(1.4f*spare*breadth*between(.5f+banks*(1.f/5.4f)));
                // The wet aperture may be narrower than the eroded
                // valley. Differentiate both envelopes independently.
                T throatT=seep*(1.f-seep)*(2.28f*arc.df);
                widthT=widthT*liquid+throatT*(1.f-liquid)+
                        (bankfull-throat)*surplus*(1.f-surplus)*((6.f/8)*arc.df);
                widthB=widthB*liquid;
                if(arc.established==Arc::spring){
                    widthT=widthT*emerged+sourceT;
                    widthB=widthB*emerged;
                }
                // The profile uses a 6.25 cm core for strict height ownership.
                // Filter its logarithmic derivative on the wider scale of a
                // capillary-gravity packet at a confluence. Neighbouring arcs
                // then share shading without a needle-like normal at a join.
                T weightSlope=(2.f*distance*w)/(.1024f+r2);
                T bind=(.953125f*120.f/3.25f)*(base*square)*own*own*(1.f-own)*(1.f-own)*amount*inv*strength;
                // cl is the discharge derivative times bank support.
                T supply=(4.f*core)*(base*square)*cl*inv;
                T wx=ax*lock*inv-ux*weightSlope+(widthT*tx-ux)*bind+tx*supply;
                T wy=ay*lock*inv-uy*weightSlope+(widthT*ty-uy)*bind+ty*supply;
                T wz=az*lock*inv-uz*weightSlope+(widthT*tz-uz)*bind+tz*supply;
                T wb=ab*lock*inv+widthB*bind;
                T bankSlope=toeSlope+bankGain*confined(10.f*bank)*(.255f+.0094f*bank+.043f*banks+benchSlope);
                T gradientT=arc.estuary*(cutSlope*recovery*bankGain-fall*
                            (1.f+coastSlope*(terrace+toePressure)-bankGain*recovery))+marineSlope*offshore-bankSlope*widthT;
                T azimuth=crossT*(1.f+coastSlope*(terrace+toePressure)-bankGain*recovery);
                gradientT=gradientT-derivative*azimuth;
                T zx=gradientT*tx+bankSlope*ux+azimuth*b.x;
                T zy=gradientT*ty+bankSlope*uy+azimuth*b.y;
                T zz=gradientT*tz+bankSlope*uz+azimuth*b.z;
                T zb=bankGain*.043f*bank-bankSlope*widthB;
                totalB=totalB+w*zb+wb*(target-bed);
                // A submerged terrace can climb with the raw bed
                // before its pressure fades. Downstream of the last
                // coastal section the floor follows the shelf itself.
                if(arc.receiving)seatBed=seatBed+w*((terrace+toePressure)*coastBed+toeBed);
                if(arc.seaward){
                    T floor;
                    if constexpr(std::is_same_v<T,F>)floor=mask(marine,bed<0.f);
                    else floor=bed<0.f?marine:T(0);
                    seatBed=seatBed+w*floor;
                }
                massB=massB+wb;
                dryB=dryB*(1.f-amount)-dry*ab;
                totalX=totalX+w*zx+wx*(target-bed);
                totalY=totalY+w*zy+wy*(target-bed);
                totalZ=totalZ+w*zz+wz*(target-bed);
                massX=massX+wx;massY=massY+wy;massZ=massZ+wz;
                dryX=dryX*(1.f-amount)-dry*ax;
                dryY=dryY*(1.f-amount)-dry*ay;
                dryZ=dryZ*(1.f-amount)-dry*az;
                // Integrate both margins while the spring is still narrower
                // than the shoreline filter. A dry section has zero area.
                pond=opening*(ramp((radius+.22f-reached)*(1.f/.46f))-
                              ramp((.22f-radius-reached)*(1.f/.46f)));
            }
        }
        if(tile.channel){
            // Preserve the actual plunge between this section and the
            // gauge. Only incidental bank pressure needs limiting.
            available=available+w*nonnegative(water-(arc.level+arc.dz));
        }
        soil=soil+w*(arc.soil+t*arc.dSoil);
        if constexpr(!material)margin=margin+w*(reached-radius);
        if constexpr(material){
            // Coincident endcaps intersect the same bank filter. Its
            // coverage is the union of wet sections, independent of how
            // many gauges meet at this point.
            // A tributary ending inside the receiver joins its water
            // column. The common bed and distance to an exposed bank
            // must outlive the narrower incident pressure footprint.
            crossing=trunks::peak(crossing,wet*pond);
            datum=datum+w*(water-bed);
            wet=trunks::peak(wet,pond);
            cleared=trunks::peak(cleared,(radius-reached)*opening);
            bankSpan=bankSpan+w*(radius*opening);
            if(positive(diverted.lip)){
                T inset=nonnegative(diverted.lip*(radius-distance)-diverted.clearance);
                if constexpr(std::is_same_v<T,F>)inset=sel(diverted.orientation<0.f,-inset,inset);
                else if(diverted.orientation<0.f)inset=-inset;
                filmInset=filmInset+w*inset;
            }
            margin=margin+w*(reached-radius);
            T yaw=derivative*arc.inv;
            // Integrate the lateral shape over the section. Its mean
            // is one and the curvature term is odd. Faster outer-bank
            // water therefore preserves discharge while seeding shear.
            T cosine=1.f/root(1.f+yaw*yaw);
            T bank=2.f*confined(.5f+.5f*across/(0.f-lower(0.f-radius,-.1f)))-1.f;
            T second=-2.f*bow+2.f*(1.f-2.f*t)*turn+s*(-8.f*arc.sweep+24.f*arc.curve*(1.f-2.f*t));
            T curvature=second*(arc.inv*arc.inv)*cosine*cosine*cosine;
            T stress=2.f*confined(.5f+radius*curvature)-1.f;
            T profile=1.2f-.6f*bank*bank-.41f*stress*bank*(1.f-bank*bank);
            T swift=path.approach+(1.16f-path.approach)*rapid;
            // A parabolic bed carrying the solved transverse speed
            // profile integrates to .72 of its centre depth. The
            // odd curvature term has zero integral. At a receiving
            // pool use the approaching discharge before entrainment
            // stops surface drift. Its floor survives that transition.
            if(positive(radius-distance)){
                T supply=q*(.283f+.032f*qRoot)*(arc.share+t*arc.dShare);
                T volume=supply/((1.44f*bankfull*runout)*(path.critical*swift));
                T depth=0.f-trunks::peak(0.f-.64f*radius,0.f-volume);
                T section=nonnegative(1.f-(.01f+r2)/(radius*radius+.0000001f));
                T hollow=depth*section*opening;
                carved=trunks::peak(carved,hollow);
                column=column+w*hollow;
            }
            // A broad receiver widens the last pool by 31.82 percent.
            // Carry momentum through its wet throat until the two actual
            // surfaces intersect. A closed pool keeps its still endpoint.
            T exit=arc.regional?1.f/(1.f+.3182f*mouth):1.f-mouth;
            T speed=runout*path.critical*swift*profile*exit*cosine;
            if(mobile)speed=speed*root(mobility);
            // Integrate the transverse strain into and out of the
            // connected lip. Vanishing derivatives at both controls
            // preserve velocity across joins. The added component is
            // lateral, keeping longitudinal transport unchanged.
            T boundary=.92f*confined(2.f*trunks::peak(bank,0.f-bank));
            T force=boundary*6.f*v0*(1.f-v0);
            if(path.inlet>0.f){
                T a=confined(path.inlet*v0),b=confined(path.recovery*(1.f-v0));
                if(overlap(a,0.f,1.f)||overlap(b,0.f,1.f)){
                    float power=0.f;
                    for(int i=0;i<path.count;i++)if(auto& lip=path.ledge[i].rim){
                        lip->resolve();
                        power=std::max(power,lip->contraction);
                    }
                    force=force+(6.f*1.12f*power)*
                        (path.inlet*a*(1.f-a)-.31f*path.recovery*b*(1.f-b));
                }
            }
            T lateral=(0.f-across)*force*(arc.estuary*arc.inv);
            T skew=lateral*(1.f/.87f);
            yaw=yaw+lateral/root(1.f+skew*skew);
            // In the closing parts of a split sheet, redirect the
            // outgoing current towards a physically open strip.
            // The common outlet has an elliptical end. Turn with
            // that wetted boundary before a wide incoming reach can
            // carry momentum beyond the receiving channel.
            T wall=trunks::peak(bank,0.f-bank);
            if(!arc.receiving&&arc.estuary==1.f&&positive(projection-arc.length)){
                T ahead=2.f*nonnegative(projection-arc.length)/(0.f-lower(0.f-radius,-.1f));
                wall=trunks::peak(wall,root(bank*bank+ahead*ahead));
            }
            T edge=(1.f-diverted.bypass)*ramp((wall-.78f)*(1.f/.19f));
            T forward=(1.f-edge)*(1.f-diverted.take);
            yaw=yaw*forward+diverted.shift*(1.f-edge)-.72f*edge*bank;
            // An unimpounded bend turns into the next control at the
            // common outlet. Gather the side current before its straight
            // chord reaches a bank beyond that control.
            if(!arc.receiving&&arc.estuary==1.f&&positive(v0-.43f)){
                T depth=lower(1.52f*radius+1.f,.56f*arc.length);
                T remain=(1.f-v0)*arc.length;
                if(positive(depth-remain)){
                    T v=confined(remain/depth);
                    T inward=(0.f-6.f*0.58f)*v*(1.f-v)*across*forward/depth;
                    T k=inward*(1.f/.84f);
                    yaw=yaw+inward/root(1.f+k*k);
                }
            }

            if(positive(diverted.carrier)){
                // Partial water pixels and impinging side walls retain
                // the bank response. The free core travels at the
                // measured run per ballistic second, not bank velocity.
                T free=ramp((radius-distance)*(1.f/.23f));
                speed=speed+free*(diverted.launch-diverted.carrier*speed);
                forward=forward+free*diverted.carrier*(1.f-forward);
                yaw=yaw+free*(diverted.slew+diverted.carrier*(derivative*arc.inv-yaw));
            }
            // The pressure seal near the waterline is too narrow
            // for momentum exchange when several wide arms converge.
            // Admit incident flow over a fraction of its own wetted
            // radius. Use the same mobile support for carried silt.
            T scale=.44f*bankfull;
            T span=trunks::peak(T(3.25f),2.25f+.48f*radius);
            T cone=confined((1.25f+(radius-distance))/span);
            // The broad terrace can carve dry land tens of metres
            // from its stream. Terminate transported momentum outside
            // the bank, keeping full weight through its wet filter.
            // The transported load occupies the same fringe as the
            // carrier. Normalizing a tiny, receding weight on its own
            // otherwise leaves undiluted sediment over a dry bank.
            T fringe=ramp(1.25f+(radius-distance));
            T feed=.046875f*fringe+.953125f*cone*cone*cone*(10.f+cone*(6.f*cone-15.f))*strength;
            T square=feed*feed;
            T advect=amount*(square*square)/(r2+.16f+scale*scale);
            if(mobile)advect=advect*mobility*mobility;
            advect=advect*radius*radius;
            current=current+advect;
            fx=fx+advect*((e.x*forward+b.x*yaw)*speed);
            fy=fy+advect*((e.y*forward+b.y*yaw)*speed);
            fz=fz+advect*((e.z*forward+b.z*yaw)*speed);
            deposit=deposit+advect*(arc.sediment+t*arc.ds)*fringe;
            // The core of a jet enters its pool well inside the
            // widening banks. Conserve its width during spreading.
            T focus=ramp((radius*.937f-distance)/(1.f+.51f*radius));
            shock=shock+w*roller*focus;
            // The profile also presses on a much broader dry terrace.
            // Transfer descent and its upstream position over the wet
            // section only, as on the regional path. Use this reach's
            // own wetted area before merging coincident channels.
            const T carried=w*pond;
            flight=flight+carried*air;
            discharge=discharge+w*diverted.discharge;
            transit=transit+w*diverted.transit;
            if(positive(issued)){
                T first=t-issued,p=first*(1.f-first);
                T before=(1.f-first)*arc.k0-first*arc.k1+4.f*p*(arc.sweep+arc.curve*(2.f*first-1.f));
                T reach=issued*arc.length,side=bend-p*before+diverted.offset;
                ox=ox+carried*(e.x*reach+b.x*side);
                oy=oy+carried*(e.y*reach+b.y*side);
                oz=oz+carried*(e.z*reach+b.z*side);
            }
        }
        dry=dry*(1.f-amount);
    }
    T gain=1.f/(mass+6.25e-14f);
    T cover=(1.f-dry)*alpha;
    T value=z*gain;
    PathContact<material,T,pressure> out;
    out.delta=value*cover;
    out.cover=cover;out.margin=margin*gain;out.soil=soil*gain;
    if(drop)*drop=available*gain*cover;
    if constexpr(material)out.datum=datum*gain;
    if constexpr(material){
        if(drySlope){
            drySlope[0]=dryX;drySlope[1]=dryY;drySlope[2]=dryZ;drySlope[3]=dryB;
        }
        out.dx=(totalX-value*massX)*(gain*cover)-value*dryX*alpha;
        out.dy=(totalY-value*massY)*(gain*cover)-value*dryY*alpha;
        out.dz=(totalZ-value*massZ)*(gain*cover)-value*dryZ*alpha;
        out.db=(totalB-value*massB)*(gain*cover)-value*dryB*alpha;
        out.bedD=seatBed*(gain*cover);
        out.wet=wet*alpha;
        out.column=column*gain;out.bankSpan=bankSpan*gain;out.filmInset=filmInset*gain;out.ride=ridden*gain;
        if(positive(crossing)){
            T contact=crossing*ramp((0.f-out.margin)*(1.f/.23f));
            out.column=out.column+contact*nonnegative(carved-out.column);
            out.margin=out.margin-contact*nonnegative(cleared+out.margin);
        }
        // Apply the same partial-bank exposure as pilot contact.
        // Overlapping regional water receives the remaining momentum.
        T mix=cover/(current+6.25e-14f);
        out.fx=fx*mix;out.fy=fy*mix;out.fz=fz*mix;
        out.deposit=deposit*mix;
        out.plunge=shock*gain;out.jet=flight*gain;out.filmDischarge=discharge*gain;out.filmTransit=transit*gain;
        out.ox=ox*gain;out.oy=oy*gain;out.oz=oz*gain;
    }
    out.clip(alpha);
    return out;
}
inline float value(F a){float x;__builtin_memcpy(&x,&a.v,sizeof x);return x;}
inline float component(F a,int lane){return a.v[lane];}
inline void put(F& a,int lane,float x){a.v[lane]=x;}
template<bool material,class T,bool pressure=false> inline PathContact<material,T,pressure>
shapeAt(const Tile& tile,const Bin& bin,T x,T y,T bed,T alpha,T banks,Vec origin,T px,T py,T pz,Vec rest,T regional,float ix,float iy,T lift,T blur){
    T available=0;
    T drySlope[4]={0,0,0,0};
    auto local=localShape<material,T,pressure>(tile,bin,x,y,bed,alpha,banks,origin,px,py,pz,rest,&available,drySlope,lift,blur);
    if(!tile.channel)return local;
    const auto& c=*tile.channel;
    auto subset=c.bins.at(ix,iy);
    if(subset.first==subset.last)return local;
    T lip[4]={0,0,0,0};
    auto broad=trunks::sample<material>(c,subset,bed,origin,px,py,pz,rest,material?lip:nullptr);
    // The local bed shares the regional stage over a finite collar.
    // Separate the receiving pressure from its raised dry bank. Let
    // the dry shoulders meet over a longer run where relief is large.
    T open=broad.wet*regional;
    T core=1.f-ramp(nonnegative(local.margin)*.25f);
    T gap=broad.margin-.31f;
    T head=(broad.delta-broad.sill)/trunks::peak(T(.05f),broad.cover);
    // An unmodified local shoulder can differ from a reconstructed
    // main valley by hundreds of metres. Constrain the local departure
    // by the distance to the receiving water, independent of the fine
    // bank mask. A steep tributary can still carry a free jet.
    T transfer=trunks::peak(open,regional*(1.f-ramp(gap*.125f)));
    T support=1.f-transfer;
    T share=support*local.cover,own=regional*(1.f-share);
    T bridge=transfer*core*local.cover;
    T original=local.cover,cut=local.delta;
    T excursion=support*(local.delta-local.cover*regional*head);
    T run=nonnegative(gap);
    T above=nonnegative(excursion-support*available-1.08f*run);
    T below=nonnegative(0.f-excursion-.18f*run);
    T active=above+below;
    T fraction=active/(active+.38f*run+.00390625f);
    T bound=regional*ramp(broad.cover)*fraction;
    local.delta=own*broad.delta+support*local.delta+bridge*(head-broad.delta)-(above-below)*bound;
    local.cover=share+own*broad.cover;
    local.soil=(local.soil*share+own*broad.cover)/trunks::peak(T(1.e-6f),local.cover);
    if constexpr(material){
        // Confluences transfer the actual free surface with the same
        // area partition as the hydraulic bed. Leave the sill behind.
        local.datum=(local.datum*share+head*(own*broad.cover))/trunks::peak(T(1.e-6f),local.cover);
        // A dry bank can transmit pressure without transporting a
        // parcel. Exchange momentum only within the wet intersection.
        // A narrow receiving reach must take over before the opposite
        // bank. On an outward crossing the inlet has already turned.
        T runout=4.f+lower(.4f*nonnegative(0.f-local.margin),8.f);
        T width=trunks::peak(T(.125f),0.f-trunks::peak(0.f-runout,0.f-0.8f*broad.section));
        T fluid=regional*ramp((0.f-broad.margin)/width);
        T speed=trunks::magnitude(1.e-32f+local.fx*local.fx+local.fy*local.fy+local.fz*local.fz);
        T outward=(broad.bx*local.fx+broad.by*local.fy+broad.bz*local.fz)/speed;
        fluid=fluid+open*local.wet*(1.f-fluid)*ramp((outward+.25f)*2.f);
        T moving=open+(fluid-open)*local.wet;
        T exposed=(1.f-fluid)*(1.f-open*(1.f-local.wet));
        T retained=support*(1.f-bound*(2.f-fraction));
        T bank=regional*(1.f-retained*original);
        // When the tributary takes a larger share, the main
        // bank gives up the same area. Its existing relief has
        // already entered the measured height and must leave the
        // derivative too. Keep this transfer tied to the same dry
        // support used by the head and excursion terms above.
        T displaced=alpha*(regional*support*(broad.delta-bound*(2.f-fraction)*head)
                           -transfer*core*(head-broad.delta));
        local.dx=bank*broad.dx+retained*local.dx+displaced*drySlope[0];
        local.dy=bank*broad.dy+retained*local.dy+displaced*drySlope[1];
        local.dz=bank*broad.dz+retained*local.dz+displaced*drySlope[2];
        local.db=retained*local.db+displaced*drySlope[3];
        local.bedD=bank*broad.bedD+retained*local.bedD;
        if(positive(original)&&positive(broad.cover)){
            // The surveyed margin carries two separate effects.
            // It transfers ownership, and sets the distance allowed
            // for a pressure difference before the banks meet.
            auto active=[](T v){
                if constexpr(std::is_same_v<T,F>)return mask(1.f,v>0.f);
                else return T(v>0.f?1.f:0.f);
            };
            T up=active(above),down=active(below);
            T t=confined(gap*.125f);
            T rate=.75f*regional*t*(1.f-t);
            T mismatch=cut-original*regional*head-up*available;
            T change=cut-original*(regional*broad.delta+core*(head-broad.delta));
            T limit=bound*(2.f-fraction);
            T wall=limit*(1.08f*up-.18f*down)+.38f*bound*fraction*(up-down);
            T slope=rate*(change-limit*mismatch)+active(gap)*wall;
            local.dx=local.dx+slope*lip[0];local.dy=local.dy+slope*lip[1];
            local.dz=local.dz+slope*lip[2];local.bedD=local.bedD+slope*lip[3];
        }
        local.fx=exposed*local.fx+moving*broad.fx;
        local.fy=exposed*local.fy+moving*broad.fy;
        local.fz=exposed*local.fz+moving*broad.fz;
        local.wet=open+(1.f-open)*local.wet;
        local.deposit=exposed*local.deposit;
        local.column=exposed*local.column;local.bankSpan=exposed*local.bankSpan;local.filmInset=exposed*local.filmInset;
        local.suspension=160.f*moving*broad.sediment;
        local.trunk=moving;
        local.immersed=moving*broad.immersed;
        local.impulse=moving*broad.impulse;
        T overbank=own*broad.cover*(1.f-local.wet);
        local.inundation=overbank*broad.inundation;
        local.sorted=overbank*broad.sorted;
        local.jet=exposed*local.jet+moving*broad.jet;
        local.plunge=exposed*local.plunge+moving*broad.plunge;
        local.ox=exposed*local.ox+moving*broad.ox;
        local.oy=exposed*local.oy+moving*broad.oy;
        local.oz=exposed*local.oz+moving*broad.oz;
        local.filmDischarge=exposed*local.filmDischarge+moving*broad.filmDischarge;
        local.filmTransit=exposed*local.filmTransit+moving*broad.filmTransit;
    }
    local.clip(regional);
    local.main=own*broad.cover;local.margin=local.main*broad.margin+(1.f-local.main)*local.margin;
    return local;
}
template<bool material,class T,bool pressure=false> inline PathContact<material,T,pressure>
shape(const Tile& tile,const Bin& bin,T x,T y,T bed,T alpha,T banks,Vec origin,T px,T py,T pz,Vec rest,T regional,T lift,T blur){
    auto first=[](T v){
        if constexpr(std::is_same_v<T,F>)return value(v);
        else return v;
    };
    return shapeAt<material,T,pressure>(tile,bin,x,y,bed,alpha,banks,origin,px,py,pz,rest,regional,first(x),first(y),lift,blur);
}
template<bool material,class T,bool pressure=false> inline PathContact<material,T,pressure>
shape(const Tile& tile,const Bin& bin,T x,T y,T bed,T alpha,T banks,Vec origin,T px,T py,T pz,Vec rest={}){
    return shape<material,T,pressure>(tile,bin,x,y,bed,alpha,banks,origin,px,py,pz,rest,alpha,T(0),T(0));
}
template<bool material> inline Contact<float> scalarPoint(const Chart& c,float x,float y,float bed,float alpha,float banks=0.f,Vec move={},float regional=-1.f,float lift=0.f,float blur=0.f){
    // Local flood histories have incomplete stencils near a three-face
    // corner. The stitched graph has every contributing section there.
    if(regional<0.f)regional=trunks::atlas.data?1.f:alpha;
    if(!(regional>0.f||alpha>0.f))return {};
    int i=int(std::floor(x*(1.f/width))),j=int(std::floor(y*(1.f/width)));
    float a=x-i*width,b=y-j*width;
    if(!(alpha>0.f)&&!trunks::present({c.face,c.i+i,c.j+j}))return {};
    const Tile& tile=fetch({c.face,c.i+i,c.j+j});
    return shape<material>(tile,tile.local.at(a,b),a,b,bed,alpha,banks,c.base,move.x,move.y,move.z,c.rest,regional,lift,blur);
}
template<bool material> __attribute__((noinline)) inline PathContact<material,F,true>
walkBasin(const Chart& c,V p,F range,F bed,F banks,F lift,F blur){
    if(!c.active||!any(range<10300.f))return {};
    // The local flood solver has a finite marine support. A mapped
    // river carries its own pressure and may cross lower bedrock.
    F rangeGain=smooth(10300.f,5800.f,range);
    const F baseAlpha=rangeGain*smooth(-60.f,-15.f,bed);
    F alpha=baseAlpha;
    const bool inland=any(alpha>0.f);
    if(!inland&&!trunks::atlas.data)return {};
    const F regional=trunks::atlas.data?rangeGain:alpha;
    F s=p.x,t=p.y,z=p.z;
    c.align(s,t,z);
    // For a small world-space packet every projected coordinate is
    // within 28 m along each chart axis. The local bin's 31 m guards
    // cover the entire footprint. Keep the same pointwise slab tests.
    if(!c.edge&&!any(hi(absF(s),hi(absF(t),absF(z)))>13.f)){
        if(!inland&&!trunks::present({c.face,c.i,c.j}))return {};
        const Tile& tile=fetch({c.face,c.i,c.j});
        const Bin& bin=tile.local.at(c.x,c.y);
        if(bin.first==bin.last&&!tile.channel)return {};
        auto project=[&](const Chart::Axis& m,F u){
            return u*(m.a+m.c*u+m.d*z)+z*(m.b+m.e*z);
        };
        F x=c.x+project(c.ax,s),y=c.y+project(c.ay,t);
        return shape<material,F,true>(tile,bin,x,y,bed,alpha,banks,c.base,p.x,p.y,p.z,c.rest,regional,lift,blur);
    }
    F x=c.x+c.ax.move(s,z),y=c.y+c.ay.move(t,z);
    const auto valid=regional>0;
    bool fold=false;
    if(c.edge){
        // Subtract the tile origin before rounding to packed metres.
        F u=lo(float(limit-c.i*width)-x,float(limit+c.i*width)+x);
        F v=lo(float(limit-c.j*width)-y,float(limit+c.j*width)+y);
        fold=any(valid&(lo(u,v)<-150.f));
        alpha=alpha*smooth(4270.f,7430.f,hi(u,v));
    }
    float px=value(x),py=value(y);
    F extent=hi(absF(x-px),absF(y-py));
    // A wide bin can serve its full 175 m in the interior. Only the
    // part protruding past a tile boundary needs the smaller guard.
    auto window=[](float x,float y){
        auto gap=[](float p){
            float u=p-std::floor(p*(1.f/width))*width;
            return std::min(u,width-u);
        };
        return std::min(175.f,63.f+std::min(gap(x),gap(y)));
    };
    const bool shifted=any(valid&(extent>175.f));
    if(shifted){
        // Recenter only
        // the search bin and check every active lane before sharing
        // it. Keep the physical samples in their original chart.
        constexpr int last=int(sizeof(F)/4)-1;
        px=.5f*(px+component(x,last));
        py=.5f*(py+component(y,last));
        extent=hi(absF(x-px),absF(y-py));
    }
    if(!fold&&px> -320000.f&&px<320000.f&&py> -320000.f&&py<320000.f&&(!any(valid&(extent>63.f))||!any(valid&(extent>window(px,py))))){
        int i=int(std::floor(px*(1.f/width))),j=int(std::floor(py*(1.f/width)));
        F a=x-float(i*width),b=y-float(j*width);
        if(!inland&&!trunks::present({c.face,c.i+i,c.j+j}))return {};
        const Tile& tile=fetch({c.face,c.i+i,c.j+j});
        const float u=px-float(i*width),v=py-float(j*width);
        const Bin& bin=any(valid&(extent>30.f))?tile.wide.at(u,v):tile.local.at(u,v);
        auto out=shapeAt<material,F,true>(tile,bin,a,b,bed,alpha,banks,c.base,p.x,p.y,p.z,c.rest,regional,u,v,lift,blur);
        return out;
    }
    // A cliff seen through the foreground splits a packet into a
    // few spans at different depths. Neighbouring probes on each
    // span can still share a chart and the same conservative bin.
    // Reproject only the probes that actually leave the origin face.
    F faces=-1.f,ix=0,iy=0;
    if(fold){
        F u=lo(float(limit-c.i*width)-x,float(limit+c.i*width)+x);
        F v=lo(float(limit-c.j*width)-y,float(limit+c.j*width)+y);
        auto across=mask(F(1),valid&(lo(u,v)<-150.f));
        for(int lane=0;lane<int(sizeof(F)/4);++lane){
            if(!(component(across,lane)>0.f))continue;
            Chart other;
            other.init(double(c.base.x)+c.rest.x+component(p.x,lane),
                       double(c.base.y)+c.rest.y+component(p.y,lane),
                       double(c.base.z)+c.rest.z+component(p.z,lane));
            put(x,lane,other.x);put(y,lane,other.y);
            put(alpha,lane,component(baseAlpha,lane)*other.taper());
            put(ix,lane,float(other.i));put(iy,lane,float(other.j));
            put(faces,lane,float(other.face));
        }
    }
    auto bits=[](auto mask){
        if constexpr(std::is_same_v<decltype(mask),F>)
            return unsigned(_mm512_movemask_ps(mask.v));
        else return unsigned(mask);
    };
    PathContact<material,F,true> r;
    F available=regional;
    unsigned pending=bits(valid);
    while(pending){
        const int lane=__builtin_ctz(pending);
        const float u=component(x,lane),v=component(y,lane);
        const int face=int(component(faces,lane));
        if(__builtin_popcount(pending)>=4&&std::abs(u)<320000.f&&std::abs(v)<320000.f){
            F extent=hi(absF(x-u),absF(y-v));
            auto take=(extent<window(u,v))&(available>0.f);
            if(fold){
                take=take&(absF(faces-F(float(face)))<.5f)
                         &(absF(ix-component(ix,lane))<.5f)
                         &(absF(iy-component(iy,lane))<.5f);
            }
            unsigned members=bits(take);
            if(__builtin_popcount(members)>=4){
                int ti=int(std::floor(u*(1.f/width))),tj=int(std::floor(v*(1.f/width)));
                F a=sel(take,x,F(u))-float(ti*width),b=sel(take,y,F(v))-float(tj*width);
                Key key=face<0?Key{c.face,c.i+ti,c.j+tj}:
                                Key{face,int(component(ix,lane))+ti,int(component(iy,lane))+tj};
                if(inland||trunks::present(key)){
                    const auto& zone=fetch(key);
                    const auto& bin=any(take&(extent>30.f))?zone.wide.at(value(a),value(b)):zone.local.at(value(a),value(b));
                    if(bin.first!=bin.last||zone.channel){
                        // No out-of-group value can choose a bin, open
                        // a hydraulic branch or perturb a pointwise sum.
                        auto copy=[&](F q){return sel(take,q,F(component(q,lane)));};
                        auto q=shape<material,F,true>(zone,bin,a,b,copy(bed),copy(alpha),copy(banks),c.base,
                            copy(p.x),copy(p.y),copy(p.z),c.rest,copy(regional),copy(lift),copy(blur));
                        auto keep=[&](F& out,F in){out=sel(take,in,out);};
                        keep(r.delta,q.delta);keep(r.cover,q.cover);keep(r.margin,q.margin);keep(r.main,q.main);keep(r.soil,q.soil);
                        if constexpr(material){
                            keep(r.db,q.db);keep(r.bedD,q.bedD);keep(r.dx,q.dx);
                            keep(r.dy,q.dy);keep(r.dz,q.dz);keep(r.wet,q.wet);
                            keep(r.fx,q.fx);keep(r.fy,q.fy);keep(r.fz,q.fz);
                            keep(r.deposit,q.deposit);keep(r.datum,q.datum);keep(r.suspension,q.suspension);
                            keep(r.trunk,q.trunk);keep(r.immersed,q.immersed);keep(r.impulse,q.impulse);
                            keep(r.inundation,q.inundation);keep(r.sorted,q.sorted);keep(r.plunge,q.plunge);
                            keep(r.jet,q.jet);keep(r.filmDischarge,q.filmDischarge);keep(r.filmTransit,q.filmTransit);keep(r.ox,q.ox);keep(r.oy,q.oy);
                            keep(r.oz,q.oz);keep(r.column,q.column);keep(r.bankSpan,q.bankSpan);keep(r.filmInset,q.filmInset);keep(r.ride,q.ride);
                        }
                    }
                }
                available=sel(take,0.f,available);
                pending&=~members;
                continue;
            }
        }
        pending&=pending-1u;
        put(available,lane,0.f);
        // Keep the sparse scalar path below four lanes. The chart
        // selects bins only. Use the same split physical origin in
        // every lane, including the ones beyond the origin face.
        Chart other;
        if(face>=0){
            other.face=face;other.i=int(component(ix,lane));other.j=int(component(iy,lane));
            other.base=c.base;other.rest=c.rest;
        }
        Vec shift={component(p.x,lane),component(p.y,lane),component(p.z,lane)};
        auto q=scalarPoint<material>(face>=0?other:c,u,v,component(bed,lane),component(alpha,lane),
            component(banks,lane),shift,component(regional,lane),component(lift,lane),component(blur,lane));
        put(r.delta,lane,q.delta);put(r.cover,lane,q.cover);put(r.margin,lane,q.margin);put(r.main,lane,q.main);put(r.soil,lane,q.soil);
        if constexpr(material){
            put(r.db,lane,q.db);put(r.bedD,lane,q.bedD);
            put(r.dx,lane,q.dx);put(r.dy,lane,q.dy);put(r.dz,lane,q.dz);
            put(r.wet,lane,q.wet);put(r.fx,lane,q.fx);put(r.fy,lane,q.fy);put(r.fz,lane,q.fz);
            put(r.deposit,lane,q.deposit);put(r.datum,lane,q.datum);
            put(r.suspension,lane,q.suspension);put(r.trunk,lane,q.trunk);
            put(r.immersed,lane,q.immersed);put(r.impulse,lane,q.impulse);
            put(r.inundation,lane,q.inundation);put(r.sorted,lane,q.sorted);
            put(r.plunge,lane,q.plunge);put(r.jet,lane,q.jet);put(r.filmDischarge,lane,q.filmDischarge);put(r.filmTransit,lane,q.filmTransit);
            put(r.ox,lane,q.ox);put(r.oy,lane,q.oy);put(r.oz,lane,q.oz);
            put(r.column,lane,q.column);put(r.bankSpan,lane,q.bankSpan);put(r.filmInset,lane,q.filmInset);put(r.ride,lane,q.ride);
        }
    }
    return r;
}
template<bool material> inline Contact<F>
query(const Chart& c,V p,F range,F bed,F banks,F lift=F(0.f),F blur=F(0.f)){
    return walkBasin<material>(c,p,range,bed,banks,lift,blur);
}

}
