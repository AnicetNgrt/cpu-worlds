#pragma once
// Included by fields.hpp in namespace peri::geo.
// A tile carries the same solution whether built alone or beside a neighbour.
// Nodes live on the solid sphere, not in the view. Grid distances and all
// sediment losses are in metres, runoff is in units of local rainfall.
namespace hydro {
constexpr double R=10000000.,sea=7790.;
constexpr int span=128,steps=15,side=32,width=side*span;
constexpr float support=66.f;
constexpr int passes=6,delivery=2,halo=steps+16+passes+delivery;
constexpr int row=side+halo*2;
inline double fade(double q){q=std::clamp(q,0.,1.);return q*q*(3.-2.*q);}
inline double random01(uint32_t t){
    t=(t^(t>>16))*0x7feb352du;
    t=(t^(t>>15))*0x846ca68bu;
    return double((t^(t>>16))>>8)*(1./16777216.);
}
inline double elevation(double x,double y,double z){
    double scale=R/std::sqrt(x*x+y*y+z*z);
    x*=scale;y*=scale;z*=scale;
    double h=7590.,warp=0.,plate=0.,ridge=0.,summit=0.,apron=0.;
    double evolved=lithosphere::steer(x,y,z);
    for(int k=0;k<9;k++){
        const auto& b=basis[k];
        double w=wavelength[k]<0?-wavelength[k]*R:wavelength[k];
        double u=(x*b[0]+y*b[1]+z*b[2])/w+.391*warp;
        double v=(x*b[3]+y*b[4]+z*b[5])/w-.277*warp;
        double l=(x*b[6]+y*b[7]+z*b[8])/w+.197*warp;
        double i=std::floor(u),j=std::floor(v),m=std::floor(l);
        uint32_t hash=uint32_t(int64_t(i))*pitchX+uint32_t(int64_t(j))*pitchY+uint32_t(int64_t(m))*pitchZ+
                      uint32_t(6420+k*231)*0x29184e6du;
        warp=scalar(types[0][k],hash,u-i,v-j,l-m).h;
        if((types[0][k]==5||k==2)&&evolved>0){
            auto alt=arete::crest(hash,u-i,v-j,l-m,k==2);
            warp=evolved==1.?alt.h:warp+evolved*(alt.h-warp);
        }
        h+=warp*height[k];
        if(k<4)plate+=warp*basinWeight[k];
        if(k>=3&&k<=6)ridge+=warp*height[k];
        if(k==5)summit=ridge;
        if(k>=7&&plates::pelagos().bed)apron+=warp*height[k];
    }
    h+=basinDepth*(fade((plate-basinEdge)/basinRange)-1.);
    h+=terrane::height(x,y,z,plate);
    h+=lithosphere::adjust(x,y,z,ridge+apron);
    h+=fan::add(x,y,z,h,summit,ridge,evolved);
    if(fan::incision::drainage&&h>8047.)
        h-=fan::incision::scour(h,basin::get(x,y,z,evolved));
    return std::floor(h*256.+.5)/256.;
}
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
struct Node {
    double x,y,z,h,rain,limit=sea,tie=0.;
    double incoming=0.,head=0.,slope=0.,drop=0.,water=0.,cut=0.,deposit=0.;
    int receiver=-1,parent=-1;
    uint32_t code=0;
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
    void absorb(double h0,double authority){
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
        // A flat impounded reach drains toward its submerged side.
        // Only break equal-head ties. The free surface stays level.
        tie=stage>0.&&h<=limit+4.5?(pool.head>0?pool.rim:1.):0.;
        // Same climate anomaly and runoff budget as the pilot's surface.
        const double cx=x/R,cy=y/R,cz=z/R;
        const double latitude=std::abs(cy+.074*cx-.053*cz+.147*cx*cz+.068*cy*(cx*cx-cz*cz));
        const double heat=fade((latitude-0.211)/0.172)*fade((.738-latitude)/.233);
        const double equator=fade((.169-latitude)/.128);
        const double temperate=fade((latitude-.628)/.166)*fade((1.03-latitude)/.162);
        const double lift=fade((h-sea-571.)/1410.);
        const double supply=1.55+1.2*equator+1.24*temperate-heat*(1.41-0.146*lift);
        rain=h<sea||flooded?0.:(.71+.58*random01(code+0x48a593d3u))*(1.15-.7*std::abs(y)/R)*supply;
    }
};
struct Cargo{double q=0.,load=0.;};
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
inline std::array<double,18> controls(uint32_t key,double head,double length,double width,
      double dock,double leave,double critical,const std::array<double,6>& rock,double load,double level,bool wetted){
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
#include "plunge.hpp"
struct Rim {
    static constexpr int n=19;
    static constexpr int wing=16,span=n+2+2*wing;
    mutable float shift[span],run[span],ridge[span],jet[n];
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
    plunge::Source initial(float velocity,float impact,float reach)const{
        resolve();
        plunge::Source q{};
        q.key=key;q.width=16.f/scale;q.critical=velocity;q.speed=impact;q.length=reach;
        for(int i=0;i<n;++i){
            q.jet[i]=jet[i];
            q.bed[i]=ridge[wing+i+1];
            q.launch[i]=run[wing+i+1];
            q.impact[i]=shift[wing+i+1]+run[wing+i+1]-1.f;
        }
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
    double reserve=0,tail=0,ratio=0,dip=0,stability=1;
    inline void resolve()const{
        if(!complete.load(std::memory_order_acquire))commit();
    }
    __attribute__((noinline)) void commit()const{
        std::call_once(ready,[this]{
            lowerLip();
            spall();
            complete.store(true,std::memory_order_release);
        });
    }
    float scale=0,before=0,after=0,relief=0;
    void evolve(uint32_t key,double width,double critical,double drop,double reserve,double tail,double ratio,double slant=0.){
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
    void lowerLip()const{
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
        bed[8]=std::min(bed[8],low+.56);
        bed[10]=std::min(bed[10],low+.56);
        // The channel is 16 control volumes wide at bankfull.
        for(int event=0;event<=10;event++){
            double supply=16.*(event==10?1.:.68+1.63*random01(key+event*0x2da1982bu));
            for(int step=0;step<6;step++){
                double flux=0.,sensitivity=0.;
                for(int i=0;i<n;i++){
                    double head=std::max(0.,eta-bed[i]);
                    double wave=std::sqrt(head);
                    flux+=head*wave;sensitivity+=wave;
                }
                eta+=(supply-flux)/std::max(1.,1.5*sensitivity);
            }
            if(event==10)break;
            for(int i=1;i<n-1;i++){
                double head=std::max(0.,eta-bed[i]);
                double stress=std::max(0.,head-.14);
                double abrasive=work[i]*stress/(1.+.416*stress);
                double relax=(.059-.045*cement[i])*(bed[i-1]+bed[i+1]-2.*bed[i]);
                change[i]=relax-weather*abrasive;
                crest[i]=.102*abrasive+.057*(cut[i-1]+cut[i+1]-2.*cut[i]);
            }
            for(int i=1;i<n-1;i++){
                bed[i]+=change[i];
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
            // A ventilated jet travels horizontally at the critical
            // velocity while falling for sqrt(2*drop/g) seconds.
            double dist=std::clamp(.874*std::sqrt(std::max(.0,head)),.95,1.345);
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
        double leg=(.382+.23*support)*ratio/16.;
        for(int pass=0;pass<2;pass++){
            for(int j=0;j<n-1;j++){
                int prev=pass==0?j+1:n-j;
                int next=pass==0?prev+1:prev-1;
                double from=shift[prev],to=from+run[prev];
                double start=std::clamp((shift[next]*1.),from-leg,from+leg);
                double end=std::clamp((shift[next]*1.)+run[next],to-leg,to+leg);
                shift[next]=float(start);
                run[next]=float(end-start);
            }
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
};
struct Rapid {
    float start,inv,drop,roll,speed,adjust,work;
    float inlet=-1.f,outlet=2.f,edge=0.f;
    std::shared_ptr<Rim> rim;
};
struct Profile {
    float dock=0,scale=0,pool=0,critical=0;
    Rapid ledge[4]{};
    float recover=0;
    float split=0,grade0=0,grade1=0;
    int count=0;
    float lowerPool=0,approach=0;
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
    bool receiving=false;
    Section* section=nullptr;
    inline void resolve()const{
        auto& state=*section;
        if(!state.ready.load(std::memory_order_acquire))commit(state);
    }
    __attribute__((noinline)) void commit(Section& state)const{
        std::call_once(state.gate,[&]{
            state.path=Profile{};
            incise(state.from,state.to);
            endpoints(*this);
            state.ready.store(true,std::memory_order_release);
        });
    }
    void incise(double from,double to)const{
        auto& path=section->path;
        const double q=flow,s=std::sqrt(q),flux=q*(.283+.032*s);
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
        }
        // Support of all hydraulic perturbations, with outward margins
        // for closure of the compact cubics. In release coordinates a
        // jet starts after -1.168 and the roller ends before 3.203.
        // In the widened coordinate bank changes span -0.795..2.941.
        for(int i=0;i<path.count;i++){
            auto& step=path.ledge[i];
            const float edge=.64f*(1.f-step.adjust/step.inv);
            step.edge=edge;
            step.inlet=step.start-std::max(1.24f/step.inv,(.82f+edge)/step.adjust);
            step.outlet=step.start+std::max(3.24f/step.inv,(2.97f-edge)/step.adjust);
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
    void build(const std::vector<Arc>& arcs){
        auto visit=[&](auto add){
            for(uint16_t j=0;j<arcs.size();++j){
                const auto& a=arcs[j];
                if(a.flow+std::max(0.f,a.df)<=14.f)continue;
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
// Adjacent catchments overlap in their dependency halos. Share only raw
// node data between them. The 15-step transport history is always local.
struct Patch {
    // The dependency halo extends 39 cells on either side of a 32-cell
    // core. Centre the patch grid between core boundaries so a tile
    // touches only seven patches per axis (112 exact nodes, 110 needed).
    static constexpr int size=16,shift=size/2;
    Key key;
    struct Knot {double x,y,z,h,rain,limit,tie;uint32_t code;};
    Knot knots[size][size];
    explicit Patch(Key k):key(k){
        constexpr int packets=sizeof(bulk::D)/sizeof(double);
        for(int j=0;j<size;j++)for(int i=0;i<size;i+=packets){
            Node n[packets];
            bulk::D x,y,z;
            for(int w=0;w<packets;w++){
                n[w].locate(k.face,k.i*size+i+w-shift,k.j*size+j-shift);
                x[w]=n[w].x;y[w]=n[w].y;z[w]=n[w].z;
            }
            bulk::D authority;
            auto field=bulk::elevation4(x,y,z,&authority);
            for(int w=0;w<packets;w++){
                n[w].absorb(field[w],authority[w]);
                knots[j][i+w]={x[w],y[w],z[w],n[w].h,n[w].rain,n[w].limit,n[w].tie,n[w].code};
            }
        }
    }
    static std::shared_ptr<const Patch> get(Key k){
        struct Slot {std::mutex guard;std::shared_ptr<const Patch> data[2];unsigned cursor=0;};
        static Slot pages[1024];
        auto& page=pages[(k.j&31)*32+(k.i&31)];
        std::lock_guard<std::mutex> lock(page.guard);
        for(auto& d:page.data)if(d&&d->key.same(k))return d;
        auto& d=page.data[page.cursor++&1];
        d=std::make_shared<Patch>(k);
        return d;
    }
    static void seed(Key k,int x,int y,Node* nodes,Cargo* now){
        for(int j=((y+shift)&~(size-1))-shift;j<y+row;j+=size)
        for(int i=((x+shift)&~(size-1))-shift;i<x+row;i+=size){
            auto block=get({k.face,(i+shift)/size,(j+shift)/size});
            for(int v=std::max(y,j);v<std::min(y+row,j+size);v++){
                for(int u=std::max(x,i);u<std::min(x+row,i+size);u++){
                    int t=(u-x)+(v-y)*row;
                    auto& n=nodes[t];
                    const auto& b=block->knots[v-j][u-i];
                    n.x=b.x;n.y=b.y;n.z=b.z;n.h=b.h;n.rain=b.rain;n.limit=b.limit;n.tie=b.tie;n.code=b.code;
                    now[t].q=n.rain;
                }
            }
        }
    }
};
#ifdef PERI_WATERSHED_REV
#include "watershed-storage.hpp"
inline const uint32_t* const drainageRivers=nullptr;
inline const drainageStorage::Reader drainageArchive(std::getenv("PERI_DRAINAGE_ARCHIVE"),drainageRivers);
#endif
struct Tile {
    const Key key;
    std::vector<Arc> arcs;
    std::unique_ptr<Section[]> sections;
    Mesh<32,31> local;
    Mesh<128,176> wide;
    explicit Tile(Key k):key(k){
#ifdef PERI_WATERSHED_REV
        if(drainageArchive.restore(*this))return;
#endif
        auto nodes=std::make_unique<Node[]>(row*row);
        auto now=std::make_unique<Cargo[]>(row*row);
        auto next=std::make_unique<Cargo[]>(row*row);
        int startX=k.i*side-halo,startY=k.j*side-halo;
        Patch::seed(k,startX,startY,nodes.get(),now.get());
        // No rainfall anywhere in this tile's complete influence halo
        // implies zero discharge after every transport pass.
        bool wet=false;
        for(int t=0;t<row*row;t++)if(nodes[t].rain>0.){wet=true;break;}
        if(!wet){local.index.resize(1);wide.index.resize(1);return;}
        // Finite minimax flood. Every path progresses toward one edge,
        // with a small minimum grade toward the spillway. Read only
        // the previous pass. The horizon is identical in adjacent tiles.
        constexpr int fronts[4][3]={{1-row,1,1+row},{-1-row,-1,-1+row},{row-1,row,row+1},{-row-1,-row,-row+1}};
        auto prior=std::make_unique<double[]>(row*row);
        auto layer=std::make_unique<double[]>(row*row);
        // Keep the 24 directional flood sweeps on dense, vectorisable
        // scalar planes. Each pass only consumes its inner rectangle.
        auto ground=std::make_unique<double[]>(row*row);
        auto head=std::make_unique<double[]>(row*row);
        for(int t=0;t<row*row;t++){
            ground[t]=nodes[t].h;
            head[t]=nodes[t].h+(nodes[t].limit>sea&&nodes[t].h<=nodes[t].limit+4.5?0.:36.);
        }
        for(const auto& d:fronts){
            std::copy(ground.get(),ground.get()+row*row,prior.get());
            for(int k=0;k<6;k++){
                const double* from=prior.get();
                double* to=layer.get();
                const double* base=ground.get();
                for(int j=k+1;j<row-1-k;j++){
                    #pragma omp simd
                    for(int t=j*row+k+1;t<(j+1)*row-k-1;t++){
                        double floor=std::min(from[t+d[0]],std::min(from[t+d[1]],from[t+d[2]]));
                        to[t]=base[t]<=sea?base[t]:std::max(base[t],floor+.28515625);
                    }
                }
                prior.swap(layer);
            }
            for(int t=0;t<row*row;t++)head[t]=std::min(head[t],prior[t]);
        }
        for(int t=0;t<row*row;t++)nodes[t].head=head[t];
        // Direct each catchment to its steepest lower receiver. Measuring
        // the full 3D edge length accounts for projection near the poles.
        for(int j=7;j<row-7;j++)for(int i=7;i<row-7;i++){
            int t=i+j*row;
            Node& n=nodes[t];
            if(n.h<=sea)continue;
            for(int b=-1;b<=1;b++)for(int a=-1;a<=1;a++){
                int u=t+a+b*row;
                const auto& m=nodes[u];
                if(n.head<m.head||(n.head==m.head&&n.tie<=m.tie))continue;
                double x=n.x-m.x,y=n.y-m.y,z=n.z-m.z;
                double drop=n.head==m.head?(n.tie-m.tie)*1.e-6:n.head-m.head,len2=x*x+y*y+z*z;
                if(drop*drop<(n.slope*n.slope*len2)*(1.-1.e-12))continue;
                double grade=drop/std::sqrt(len2);
                if(grade>n.slope){
                    n.receiver=u;n.slope=grade;n.drop=n.head-m.head;
                }
            }
        }
        // One pulse of rain per pass. The loop order fixes the addition
        // sequence to agree with the flight server. Suspended material
        // erodes steep reaches and falls out in slower receiving basins.
        for(int epoch=1;epoch<=steps;epoch++){
            // Earlier steps have wider support. At each subsequent
            // pulse one outer row ceases to feed any observable node.
            const int pad=epoch+6;
            std::fill(next.get()+row*pad,next.get()+row*(row-pad),Cargo{});
            for(int j=pad;j<row-pad;j++)for(int t=j*row+pad;t<(j+1)*row-pad;t++)if(nodes[t].receiver>=0){
                if(epoch==steps){
                    auto& v=nodes[nodes[t].receiver];
                    if(now[t].q>v.incoming){v.parent=t;v.incoming=now[t].q;}
                }
                auto& u=next[nodes[t].receiver];
                u.q+=now[t].q;
                u.load+=now[t].load;
            }
            for(int j=pad+1;j<row-pad-1;j++)for(int t=j*row+pad+1;t<(j+1)*row-pad-1;t++){
                auto& n=nodes[t];
                double q=n.rain+.979*next[t].q,load=next[t].load;
                double capacity=12.1*std::sqrt(q)*std::min(1.7,n.slope);
                n.cut=std::max(0.,capacity-load)*.61;
                n.deposit=std::max(0.,load-capacity)*.67;
                next[t]={q,load+n.cut-n.deposit};
            }
            now.swap(next);
        }
        constexpr int kernel=7+steps;
        for(int j=kernel;j<row-kernel;j++)for(int t=j*row+kernel;t<(j+1)*row-kernel;t++){
            auto& n=nodes[t];
            // Limit the incision to a fraction of the existing fall. A
            // water node cannot fall below its downstream neighbour.
            n.water=std::max(n.limit,n.head-4.5-std::min(.677*n.drop,std::max(n.cut+.46*std::sqrt(now[t].q),(.192*n.drop-2.7)*fade((now[t].q-15.)/13.))));
        }
        // Find the extra stream incision required by the actual terrain.
        // Query the nonlinear substrate on both banks before placing the
        // water level. Reuse the two spill-front arrays as scratch storage.
        std::vector<int> heads;
        std::vector<float> outlets;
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
            const auto& m=nodes[u];
            const double dx=m.x-n.x,dy=m.y-n.y,dz=m.z-n.z;
            const double len=std::sqrt(dx*dx+dy*dy+dz*dz),inv=1./len;
            const double ex=dx*inv,ey=dy*inv,ez=dz*inv;
            const double p=n.y*ez-n.z*ey,q=n.z*ex-n.x*ez,r=n.x*ey-n.y*ex;
            const double factor=1./std::sqrt(p*p+q*q+r*r);
            const double ux=p*factor,uy=q*factor,uz=r*factor;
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
            double desired=fade((now[t].q-11.)/13.)*std::min(82.,1.9+loss);
            layer[t]=std::max(layer[t],desired);layer[u]=std::max(layer[u],desired);
            if(i<halo-6||i>=halo+side+6||j<halo-6||j>=halo+side+6)continue;
            const double support=std::min(66.,19.+3.72*std::max(jet,jet+dJet)*1.43*std::min(24.78,5.21+.936*std::sqrt(std::max(now[t].q,q1))));
            // Project the whole support including the cubic's maximum
            // lateral excursion. The chart scale never exceeds sqrt(3/2).
            const float radius=float(1.245*(support+.25*std::max(std::abs(k0),std::abs(k1))+.25*std::abs(sweep)+.073*std::abs(curve))+3.);
            const double l[3]={n.x,n.y,n.z},h[3]={m.x,m.y,m.z};
            const double a0=project(l[(ax+1)%3],l[ax])-k.i*width,b0=project(l[(ax+2)%3],l[ax])-k.j*width;
            const double a1=project(h[(ax+1)%3],h[ax])-k.i*width,b1=project(h[(ax+2)%3],h[ax])-k.j*width;
            const Vec base={whole(n.x),whole(n.y),whole(n.z)};
            Arc a{base,{float(n.x-base.x),float(n.y-base.y),float(n.z-base.z)},
                  {float(ex),float(ey),float(ez)},{float(ux),float(uy),float(uz)},float(len),float(inv),
                  float(n.water-sea),float(m.water-n.water),float(now[t].q),float(q1-now[t].q),float(n.deposit),float(m.deposit-n.deposit),
                  float(std::min(a0,a1))-radius,float(std::max(a0,a1))+radius,
                  float(std::min(b0,b1))-radius,float(std::max(b0,b1))+radius,
                  float(k0),float(k1),float(curve),float(m.h<sea?std::min(5.,1.+(sea-m.h)/std::max(5.,n.head-sea)):1.),n.code,float(jet),float(dJet)};
            a.sweep=float(sweep);
            a.substrate[0]=float(n.h);a.substrate[1]=float(std::max(sea,m.h));
            a.receiving=m.limit>sea;
            a.bankDip[0]=float(dip0);a.bankDip[1]=float(dip1);
            a.opening=float(opening);a.rock[0]=float(sample0);a.rock[1]=float(sample1);
            if(a.x1< -202.f||a.y1< -202.f||a.x0>width+202.f||a.y0>width+202.f)continue;
            // The first marine contact can precede an estuary's last
            // node. Keep the final open-water part exactly at sea level.
            double outlet=a.estuary;
            if((m.water==sea||(m.receiver<0&&m.water<sea+83.))&&n.water>sea){
                double last=n.h;
                for(int l=1;l<=4;l++){
                    double t=l/4.,b=t*(1.-t);
                    double turn=b*((1.-t)*k0-t*k1+4.*b*(sweep+curve*(2.*t-1.)));
                    double h=elevation(n.x+t*dx+turn*ux,n.y+t*dy+turn*uy,n.z+t*dz+turn*uz);
                    if(h<=sea){
                        double end=(l-1+std::clamp((last-sea)/std::max(.001,last-h),0.,1.))/4.;
                        outlet=std::max(outlet,1./std::max(.125,end-0.016));
                        break;
                    }
                    last=h;
                }
            }
            outlets.push_back(float(outlet));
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
            if(to==sea&&from>sea)arcs[j].estuary=outlets[j];
            arcs[j].receiving=(to==sea||nodes[u].receiver<0||(arcs[j].receiving&&to==nodes[u].limit));
            arcs[j].level=float(from-sea);
            arcs[j].dz=float(to-from);
            arcs[j].section=&sections[j];
            sections[j].from=from;sections[j].to=to;
        }
        // A canonical order keeps the channel mixture invariant when a
        // neighbouring face evaluates the same overlap in a rotated grid.
        std::sort(arcs.begin(),arcs.end(),[](const Arc& a,const Arc& b){return a.order<b.order;});
        local.build(arcs);wide.build(arcs);
    }
};
// Each tile depends on a finite set of upstream nodes. Keep immutable
// pages. The local hot reference avoids any mutex in the usual ray loop.
inline const Tile& fetch(Key key){
    struct Group {std::mutex guard;std::shared_ptr<const Tile> data[4];unsigned choice=0;};
    static Group pages[128];
    static thread_local std::shared_ptr<const Tile> recent[32];
    int bucket=(key.i&15)+16*(key.j&7);
    auto& p=recent[(key.i&7)+8*(key.j&3)];
    if(p&&p->key.same(key))return *p;
    Group& cache=pages[bucket];
    std::lock_guard<std::mutex> lock(cache.guard);
    for(auto& d:cache.data)if(d&&d->key.same(key)){p=d;return *p;}
    auto data=std::make_shared<Tile>(key);
    cache.data[cache.choice++&3]=data;
    p=data;return *p;
}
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
        float border=std::min({x,y,width-x,width-y})+174.f;
        empty=std::max(0.f,border*.77f-2.f);
        for(const auto& a:tile.arcs){
            float q=a.flow+std::max(0.f,a.df);
            if(q<=14.f)continue;
            float radius=std::min(66.f,19.f+3.72f*(4.13f+.936f*std::sqrt(q)));
            float bend=.25f*std::max(std::abs(a.k0),std::abs(a.k1))+.25f*std::abs(a.sweep)+.073f*std::abs(a.curve);
            Vec u{(base.x-a.base.x)+(rest.x-a.rest.x),(base.y-a.base.y)+(rest.y-a.rest.y),
                  (base.z-a.base.z)+(rest.z-a.rest.z)};
            auto project=[&](Vec v){return u.x*v.x+u.y*v.y+u.z*v.z;};
            float s=project(a.along);
            float l=s-std::clamp(s,0.f,a.length);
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

template<class T> struct Contact {
    T delta=0,cover=0,dx=0,dy=0,dz=0,wet=0,fx=0,fy=0,fz=0,deposit=0,margin=0,db=0;
    T plunge=0,jet=0,ox=0,oy=0,oz=0;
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
inline float readRim(const float* table,int index){return table[index];}
inline F readRim(const float* table,I index){
#ifdef __AVX512F__
    return _mm512_i32gather_ps(index,table,4);
#else
    return _mm256_i32gather_ps(table,index,4);
#endif
}
inline int rimOffset(float a){return int(a);}
inline float bankIndex(float a){return std::floor(a);}
inline F bankIndex(F a){return floorF(a);}
inline I rimOffset(F a){return toI(a);}
inline float rimFloat(int a){return float(a);}
inline F rimFloat(I a){return toF(a);}
template<class T> struct RimSample {
    T foot,flight,rock,dx,dt,dr;
};
template<bool details,class T> inline RimSample<T> profileAt(const Rim& lip,T across){
    // Cubic B-splines are positive. Interpolated sheets stay on each
    // side of the control and cannot fold across each other's pools.
    lip.resolve();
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
        T a0=readRim(p,j),a1=readRim(p+1,j),a2=readRim(p+2,j),a3=readRim(p+3,j);
        if constexpr(details)slope=scale*((a2-a1)*(1.f-.5f*(c+b))+.5f*((a1-a0)*c+(a3-a2)*b));
        return ((w0*a0+w1*a1)+w2*a2)+w3*a3;
    };
    RimSample<T> q{};
    q.foot=read(lip.shift,q.dx);q.flight=read(lip.run,q.dt);q.rock=read(lip.ridge,q.dr);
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
template<bool material,class T> inline Stage<T> sheetAt(const Arc& arc,T v0,T across){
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
        T jetOpen=1;
        if(step.rim&&overlap(pass,step.rim->before,step.rim->after)){
            const auto& lip=*step.rim;
            auto p=profileAt<material>(lip,across);
            T reciprocal=1.f/p.flight;
            auto panel=spalled<material>(lip,across,pass,p);
            T jet=((pass-p.foot)+panel.pass)*reciprocal;
            x=confined(jet);l=x*x;
            // Round the hydraulic jump through the last half of its
            // runout. Both the first and second derivatives vanish
            // at rest. Form the complement to give an exact 1 there
            // even if another SIMD lane still intersects the lip.
            T contact=1.f-confined((1.f-x)*(1.f/.50f));
            T down=l+contact*contact*contact*(1.f-contact)*(1.f+2.75f*(1.f-contact));
            T a=confined(1.f+pass/(-lip.before));
            T b=confined((lip.after-pass)/(lip.after-1.f));
            T onset=a*a*(3.f-2.f*a),out=b*b*(3.f-2.f*b);
            T pulse=onset*out;
            T protrusion=lip.relief*nonnegative(p.rock);
            water=water-step.drop*down+protrusion*pulse;
            if constexpr(material){
                T taper=2.f*(3.f-4.f*contact)+5.5f*(1.f-contact)*(3.f-5.f*contact);
                T lateral=(2.f*x+contact*contact*taper)*(step.drop*reciprocal);
                T pulseT=6.f*(a*(1.f-a)*out/(-lip.before)-b*(1.f-b)*onset/(lip.after-1.f));
                fall=fall+step.inv*(lateral*(1.f+panel.along)-protrusion*pulseT);
                crossT=crossT+lateral*((p.dx+x*p.dt)-panel.side)+lip.relief*pulse*between(p.rock*.5f)*p.dr;
                T gap=ramp((p.rock+.069f)*4.42f);
                jetOpen=1.f-pulse*gap;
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
            T pulse=(.51f+.49f*step.roll)*ramp(1.f+pass*2.f)*(1.f-ramp((pass-.91f)*1.79f));
            rapid=rapid+nonnegative(pulse-rapid);
            // Resolve the vertical velocity from release height.
            // The submerged jump spreads over approximately two
            // jet lengths and loses momentum through entrainment.
            T sink=ramp((pass-.81f)*5.92f);
            T spray=step.speed*sink/(1.f+1.81f*nonnegative(pass-1.f));
            T recovery=1.f-ramp((pass-1.42f)*.561f);
            roller=roller+jetOpen*spray*recovery*(.16f+.84f*step.roll);
            if(step.rim)air=air+jetOpen*step.speed*x*(1.f-ramp((pass-1.f)*2.12f));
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
template<bool material,class T> inline Stage<T> releaseAt(const Arc& arc,T v0,T across){
    // At a junction the projection often places the entire wavefront
    // on one endpoint. All lanes share this exact scalar stage.
    int key=lowerEnd(v0)?0:upperEnd(v0)?1:-1;
    if(key<0)return sheetAt<material>(arc,v0,across);
    const auto& c=arc.section->cap[key];
    return {c.water,c.neck,c.release,c.neckT,c.releaseT,c.fall,c.rapid,c.roller,c.air,c.crossT,c.open,c.runout,c.issued};
}
template<bool material,class T>
inline Contact<T> shape(const Tile& tile,const Bin& bin,T x,T y,T bed,T alpha,T banks,Vec origin,T px,T py,T pz,Vec rest={}){
    if(bin.first==bin.last)return {};
    T z=0,mass=0,dry=1,wet=0,fx=0,fy=0,fz=0,deposit=0,margin=0;
    T current=0,shock=0,flight=0,ox=0,oy=0,oz=0;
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
        // Flatten each end cap along the chord. The terminal pool
        // still covers its own section but yields to a tributary that
        // already descends past the junction.
        T r2=4.f*along*along+across*across;
        if(!inside(r2))continue;
        T distance=root(.01f+r2);
        T q=arc.flow+arc.df*t;
        if(!humid(q))continue;
        T arrival=confined((q-14.f)*(1.f/15));
        T strength=arrival*arrival*(3.f-2.f*arrival);
        T qRoot=root(q);
        T radius=lower(1.43f+.936f*qRoot,21.f);
        radius=radius+7.56f*(confined(.5f+banks*(1.f/5.4f))-.5f);
        T spread=radius,jet=arc.jet+t*arc.dJet;
        // The channel cannot spread beyond its widest saturated
        // width. Reject the entire vector before opening its profile.
        if(!positive(19.f+5.33f*radius*jet-distance))continue;
        arc.resolve();
        T v0=confined(t*arc.estuary);
        const auto& path=arc.section->path;
        auto [water,neck,release,neckT,releaseT,fall,rapid,roller,air,crossT,opening,runout,issued]=releaseAt<material>(arc,v0,across);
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
        T reach=lower(19.f+3.72f*radius,66.f);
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
            mass=mass+w;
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
            T skirt=1.f/(reach-radius-.42f);
            T a=confined((reach-distance)*skirt);
            T shelf=confined((distance-radius-.38f)*(1.f/13.6f));
            T side=1.f-.37f*shelf*shelf*(3.f-2.f*shelf);
            T brim=a*a*(3.f-2.f*a)*side;
            amount=strength*brim;
            T bank=nonnegative(distance-radius);
            T coast=1,coastSlope=0,marine=0,marineSlope=0;
            T offshore=lower(bed,0.f);
            if(arc.estuary>1.f){
                T mouth=confined(water*(1.f/6.4f));
                coast=mouth*mouth*(3.f-2.f*mouth);
                // Keep the emerged channel above every coastal pebble.
                // Only the profile beyond sea level rejoins the ocean bed.
                T a=confined((t*arc.estuary-1.f)*4.f);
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
                T u=1.f-v0,v=bank*path.split;
                T curve=1.f/(1.f+v*v);
                T wall=v0*(u*u*(3.f*path.grade0)+v0*(u*(3.f*path.grade1)+v0*arc.dz));
                T relief=(arc.level-water)+wall;
                recovery=v*v*curve;
                terrace=terrace+relief*recovery;
                if constexpr(material){
                    T wr=(3.f*path.grade0)*u*u+(6.f*(path.grade1-path.grade0))*u*v0+
                            (3.f*(arc.dz-path.grade1))*v0*v0;
                    benchSlope=(2.f*path.split)*v*curve*curve*relief;
                    cutSlope=wr*between(v0);
                }
            }
            T target=water+terrace*coast+marine*offshore;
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
            mass=mass+w;
            if constexpr(material){
                // An incident channel and its successor share an endpoint.
                // Filter derivative discontinuities over a few metres there.
                // This changes only the finite footprint of the shading normal.
                T gate=ramp(station*33.f)*ramp((1.f-station)*33.f)*arc.inv;
                T tx=e.x*gate,ty=e.y*gate,tz=e.z*gate;
                T radial=1.f/distance;
                T offset=4.f*along-across*derivative*gate;
                T ux=(offset*e.x+across*b.x)*radial,uy=(offset*e.y+across*b.y)*radial,uz=(offset*e.z+across*b.z)*radial;
                T cl=arrival*(1.f-arrival)*(.4f*arc.df)*brim;
                // The profile width depends on supply and substrate. Include
                // the derivative of both the wetted bed and the eroded skirt.
                T g0=-6.f*a*(1.f-a)*strength*skirt*side;
                T g1=(-.37f*6.f/13.6f)*shelf*(1.f-shelf)*strength*a*a*(3.f-2.f*a);
                T gradient=g0+g1;
                T widthSlope=-g0*(a+3.72f*(1.f-a)*between(reach*(1.f/66)))-g1;
                T widthT=jet*(.468f*arc.df/qRoot*between(qRoot*(.936f/19.57f)))+spread*arc.dJet;
                T stretch=(.86f*arc.estuary)*between(change)*between(v0)*(0.413f*releaseT-0.445f*neckT+flare);
                widthT=widthT*breadth+spread*jet*stretch;
                T widthB=1.4f*jet*breadth*between(.5f+banks*(1.f/5.4f));
                T weightT=cl+widthSlope*widthT;
                T ax=gradient*ux+weightT*tx,ay=gradient*uy+weightT*ty,az=gradient*uz+weightT*tz,ab=widthSlope*widthB;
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
                T bankSlope=coast*confined(10.f*bank)*(.255f+.0094f*bank+.043f*banks+benchSlope);
                T gradientT=arc.estuary*(cutSlope*recovery*coast-fall*
                            (1.f+coastSlope*terrace-coast*recovery))+marineSlope*offshore-bankSlope*widthT;
                T azimuth=crossT*(1.f+coastSlope*terrace-coast*recovery);
                gradientT=gradientT-derivative*azimuth;
                T zx=gradientT*tx+bankSlope*ux+azimuth*b.x;
                T zy=gradientT*ty+bankSlope*uy+azimuth*b.y;
                T zz=gradientT*tz+bankSlope*uz+azimuth*b.z;
                T zb=coast*.043f*bank-bankSlope*widthB;
                totalB=totalB+w*zb+wb*(target-bed);
                massB=massB+wb;
                dryB=dryB*(1.f-amount)-dry*ab;
                totalX=totalX+w*zx+wx*(target-bed);
                totalY=totalY+w*zy+wy*(target-bed);
                totalZ=totalZ+w*zz+wz*(target-bed);
                massX=massX+wx;massY=massY+wy;massZ=massZ+wz;
                dryX=dryX*(1.f-amount)-dry*ax;
                dryY=dryY*(1.f-amount)-dry*ay;
                dryZ=dryZ*(1.f-amount)-dry*az;
                pond=opening*ramp((radius+.22f-distance)*(1.f/.46f))*ramp((strength-.94f)*(1.f/.057f));
            }
        }
        if constexpr(material){
            wet=wet+(1.f-wet)*pond;
            margin=margin+w*(distance-radius);
            T yaw=derivative*arc.inv;
            // Integrate the lateral shape over the section. Its mean
            // is one and the curvature term is odd. Faster outer-bank
            // water therefore preserves discharge while seeding shear.
            T cosine=1.f/root(1.f+yaw*yaw);
            T bank=2.f*confined(.5f+.5f*across/radius)-1.f;
            T second=-2.f*bow+2.f*(1.f-2.f*t)*turn+s*(-8.f*arc.sweep+24.f*arc.curve*(1.f-2.f*t));
            T curvature=second*(arc.inv*arc.inv)*cosine*cosine*cosine;
            T stress=2.f*confined(.5f+radius*curvature)-1.f;
            T profile=1.2f-.6f*bank*bank-.41f*stress*bank*(1.f-bank*bank);
            T swift=path.approach+(1.16f-path.approach)*rapid;
            T speed=runout*path.critical*swift*profile*(1.f-mouth)*cosine;
            // Pressure is local to the shoreline. Momentum and suspended
            // sediment mix over a finite share of the wetted section. Use
            // that width in the overlap kernel, including the endcaps.
            T scale=.44f*radius;
            T advect=w*((r2+.0039063f)/(r2+.16f+scale*scale));
            current=current+advect;
            fx=fx+advect*((e.x+b.x*yaw)*speed);
            fy=fy+advect*((e.y+b.y*yaw)*speed);
            fz=fz+advect*((e.z+b.z*yaw)*speed);
            deposit=deposit+advect*(arc.sediment+t*arc.ds);
            // The core of a jet enters its pool well inside the
            // widening banks. Conserve its width during spreading.
            T focus=ramp((radius*.937f-distance)/(1.f+.51f*radius));
            shock=shock+w*roller*focus;
            flight=flight+w*air;
            if(positive(issued)){
                T first=t-issued,p=first*(1.f-first);
                T before=(1.f-first)*arc.k0-first*arc.k1+4.f*p*(arc.sweep+arc.curve*(2.f*first-1.f));
                T reach=issued*arc.length,side=bend-p*before;
                ox=ox+w*(e.x*reach+b.x*side);
                oy=oy+w*(e.y*reach+b.y*side);
                oz=oz+w*(e.z*reach+b.z*side);
            }
        }
        dry=dry*(1.f-amount);
    }
    T gain=1.f/(mass+6.25e-14f);
    T cover=(1.f-dry)*alpha;
    T value=z*gain;
    Contact<T> out;
    out.delta=value*cover;
    if constexpr(material){
        out.cover=cover;
        out.dx=(totalX-value*massX)*(gain*cover)-value*dryX*alpha;
        out.dy=(totalY-value*massY)*(gain*cover)-value*dryY*alpha;
        out.dz=(totalZ-value*massZ)*(gain*cover)-value*dryZ*alpha;
        out.db=(totalB-value*massB)*(gain*cover)-value*dryB*alpha;
        out.wet=wet*alpha;
        T mix=1.f/(current+6.25e-14f);
        out.fx=fx*mix;out.fy=fy*mix;out.fz=fz*mix;
        out.deposit=deposit*mix;out.margin=margin*gain;
        out.plunge=shock*gain;out.jet=flight*gain;
        out.ox=ox*gain;out.oy=oy*gain;out.oz=oz*gain;
    }
    return out;
}
inline float value(F a){float x;__builtin_memcpy(&x,&a.v,sizeof x);return x;}
inline float component(F a,int lane){return a.v[lane];}
inline void put(F& a,int lane,float x){a.v[lane]=x;}
template<bool material> inline Contact<float> scalarPoint(const Chart& c,float x,float y,float bed,float alpha,float banks=0.f,Vec move={}){
    if(!(alpha>0))return {};
    int i=int(std::floor(x*(1.f/width))),j=int(std::floor(y*(1.f/width)));
    float a=x-i*width,b=y-j*width;
    const Tile& tile=fetch({c.face,c.i+i,c.j+j});
    return shape<material>(tile,tile.local.at(a,b),a,b,bed,alpha,banks,c.base,move.x,move.y,move.z,c.rest);
}
template<bool material> __attribute__((noinline)) inline Contact<F>
query(const Chart& c,V p,F range,F bed,F banks){
    if(!c.active||!any((range<10300.f)&(bed> -60.f)))return {};
    F alpha=smooth(10300.f,5800.f,range)*smooth(-60.f,-15.f,bed);
    if(!any(alpha>0))return {};
    F s=p.x,t=p.y,z=p.z;
    c.align(s,t,z);
    // For a small world-space packet every projected coordinate is
    // within 28 m along each chart axis. The local bin's 31 m guards
    // cover the entire footprint. Keep the same pointwise slab tests.
    if(!c.edge&&!any(hi(absF(s),hi(absF(t),absF(z)))>13.f)){
        const Tile& tile=fetch({c.face,c.i,c.j});
        const Bin& bin=tile.local.at(c.x,c.y);
        if(bin.first==bin.last)return {};
        auto project=[&](const Chart::Axis& m,F u){
            return u*(m.a+m.c*u+m.d*z)+z*(m.b+m.e*z);
        };
        F x=c.x+project(c.ax,s),y=c.y+project(c.ay,t);
        return shape<material>(tile,bin,x,y,bed,alpha,banks,c.base,p.x,p.y,p.z,c.rest);
    }
    F x=c.x+c.ax.move(s,z),y=c.y+c.ay.move(t,z);
    const auto valid=alpha>0;
    bool fold=false;
    if(c.edge){
        F u=absF(x+float(c.i*width)),v=absF(y+float(c.j*width));
        fold=any(valid&(hi(u,v)>float(limit+150)));
        if(!fold)alpha=alpha*smooth(4270.f,7430.f,float(limit)-lo(u,v));
    }
    const float px=value(x),py=value(y);
    F extent=hi(absF(x-px),absF(y-py));
    if(!fold&&px> -320000.f&&px<320000.f&&py> -320000.f&&py<320000.f&&!any(valid&(extent>175.f))){
        int i=int(std::floor(px*(1.f/width))),j=int(std::floor(py*(1.f/width)));
        F a=x-float(i*width),b=y-float(j*width);
        const Tile& tile=fetch({c.face,c.i+i,c.j+j});
        const Bin& bin=any(valid&(extent>30.f))?tile.wide.at(value(a),value(b)):tile.local.at(value(a),value(b));
        return shape<material>(tile,bin,a,b,bed,alpha,banks,c.base,p.x,p.y,p.z,c.rest);
    }
    Contact<F> r;
    for(int lane=0;lane<int(sizeof(F)/4);lane++){
        float gain=component(alpha,lane);
        if(!(gain>0.f))continue;
        Vec shift={component(p.x,lane),component(p.y,lane),component(p.z,lane)};
        Chart other;
        float a=component(x,lane),b=component(y,lane);
        if(fold){
            other.init(double(c.base.x)+c.rest.x+shift.x,double(c.base.y)+c.rest.y+shift.y,double(c.base.z)+c.rest.z+shift.z);
            a=other.x;b=other.y;
            gain*=other.taper();
            // The chart selects a bin only. Keep the original frame
            // split for identical arc coordinates in every packet.
            other.base=c.base;other.rest=c.rest;
        }
        auto q=scalarPoint<material>(fold?other:c,a,b,component(bed,lane),gain,component(banks,lane),shift);
        put(r.delta,lane,q.delta);
        if constexpr(material){
            put(r.db,lane,q.db);put(r.cover,lane,q.cover);
            put(r.dx,lane,q.dx);put(r.dy,lane,q.dy);put(r.dz,lane,q.dz);
            put(r.wet,lane,q.wet);put(r.fx,lane,q.fx);put(r.fy,lane,q.fy);put(r.fz,lane,q.fz);
            put(r.deposit,lane,q.deposit);put(r.margin,lane,q.margin);
            put(r.plunge,lane,q.plunge);put(r.jet,lane,q.jet);
            put(r.ox,lane,q.ox);put(r.oy,lane,q.oy);put(r.oz,lane,q.oz);
        }
    }
    return r;
}
}
