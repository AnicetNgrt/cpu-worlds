#pragma once
#include "parts.hpp"
// Inside peri::geo after lithosphere.hpp. A periodic steep catchment
// with an imposed downhill head step at the wrap. Coordinates are
// material coordinates, not screen coordinates. See server/fan.mjs.
namespace fan {
constexpr int N=128,size=N*N,width=N+1;
inline int index(int x,int y){return (x&(N-1))+N*(y&(N-1));}
inline int random(uint32_t p){
    p=(p^(p>>16))*0x7feb352du;
    p=(p^(p>>15))*0x846ca68bu;
    return int((p^(p>>16))>>24)-128;
}
inline int body(int x,int y,int span,uint32_t salt){
    int u=x/span,v=y/span,wrap=N/span-1;
    double a=(x-u*span)/double(span),b=(y-v*span)/double(span);
    double p=a*a*(3-2*a),q=b*b*(3-2*b);
    auto grid=[&](int i,int j){return random(salt+uint32_t(i&wrap)*0x33f6715bu+uint32_t(j&wrap)*0x7244bd91u);};
    double f=grid(u,v),g=grid(u,v+1);
    double r=f+(grid(u+1,v)-f)*p,t=g+(grid(u+1,v+1)-g)*p;
    return int(std::floor(r+(t-r)*q+.5));
}
struct Dataset {
    alignas(64) uint32_t rows[width*width];
    int64_t supplied=0,escaped=0,cut=0,retained=0,exported=0,creep=0,mean=0;
    IN_FRAME Dataset()
#ifdef PART_FRAME
    {
        std::vector<int> bed(size),land(size),runoff(size),water(size),mass(size),load(size),strength(size),rain(size);
        for(int y=0;y<N;y++)for(int x=0;x<N;x++){
            int i=index(x,y);
            int coarse=body(x,y,32,511),bend=body(x,y,8,325),fine=body(x,y,2,2931);
            bed[i]=coarse*5+bend*4+int(std::floor(fine*.41));
            double hard=body(x,y,16,124)+.4*body(x,y,4,923);
            strength[i]=std::clamp(int(std::floor(157+1.48*hard+.29*random(i+6829))),32,253);
            rain[i]=256+body(x,y,32,1173)+int(std::floor(.46*random(i+7131)));
        }
        // Every lower neighbour receives flow in proportion to the
        // cube of the metric slope. Rounding residue travels with the
        // steepest receiver, preserving both mass and discharge.
        for(int epoch=0;epoch<92;epoch++){
            std::fill(water.begin(),water.end(),0);
            std::fill(load.begin(),load.end(),0);land=bed;
            for(int y=0;y<N;y++)for(int x=0;x<N;x++){
                int i=index(x,y),best=0,spill=i,total=0,n=0;
                int target[8],weight[8],elevation=bed[i];
                for(int j=-1;j<=1;j++)for(int h=-1;h<=1;h++){
                    int k=index(x+h,y+j);
                    int grade=(elevation+136*h+73*j-bed[k])*(h&&j?181:256);
                    if(grade<=0)continue;
                    if(grade>best){best=grade;spill=k;}
                    int a=std::min(239,grade/1024)+1;
                    target[n]=k;weight[n]=a*a*a;total+=weight[n++];
                }
                int flux=runoff[i]+rain[i],slope=best/256;
                int capacity=std::min(1060,int(std::sqrt(double(flux))*slope/77));
                int delta=capacity-mass[i];
                int rock=(elevation+12*x-20*y)&511;
                int lid=rock>69&&rock<255?96:256;
                int mine=delta>0?delta*strength[i]*lid/72960:0;
                int drop=delta<0?-delta*182/256:0;
                int outgoing=mass[i]+mine-drop;
                int discharge=spill==i?0:flux*249/256;
                int sediment=spill==i?0:outgoing*193/256;
                int shed=std::max(0,slope-(507-strength[i]))*3/32;
                land[i]+=drop-mine-shed;land[spill]+=shed;
                int f=0,g=0;
                for(int j=0;j<n;j++){
                    int a=int(int64_t(discharge)*weight[j]/total);
                    int b=int(int64_t(sediment)*weight[j]/total);
                    water[target[j]]+=a;load[target[j]]+=b;f+=a;g+=b;
                }
                water[spill]+=discharge-f;load[spill]+=sediment-g;
                supplied+=rain[i];escaped+=flux-discharge;
                cut+=mine;retained+=drop;exported+=outgoing-sediment;creep+=shed;
            }
            bed.swap(land);runoff.swap(water);mass.swap(load);
        }
        int64_t flux=supplied-escaped,sediment=cut-retained-exported;
        for(int y=0;y<N;y++)for(int x=0;x<N;x++){
            int i=index(x,y);
            flux-=runoff[i];sediment-=mass[i];
            int near=bed[index(x-1,y)]+bed[index(x+1,y)]+bed[index(x,y-1)]+bed[index(x,y+1)];
            land[i]=int(std::floor((4*bed[i]+near+4)/8.));
            mean+=land[i];
        }
        if(flux||sediment)throw std::runtime_error("Incision flux imbalance");
        mean=int(std::floor(double(mean)/size+.5));
        auto tangent=[&](int i,int j,int k){
            int l=land[j]-land[i],r=land[k]-land[j];
            if(l*r<=0)return 0;
            return std::clamp(int(std::floor(.5*l*r/(l+r)+.5)),-511,511);
        };
        for(int y=0;y<=N;y++)for(int x=0;x<=N;x++){
            int k=index(x,y);
            int h=std::clamp(int(std::floor((land[k]-mean)*.25+.5)),-2047,2047);
            int u=tangent(index(x-1,y),k,index(x+1,y));
            int v=tangent(index(x,y-1),k,index(x,y+1));
            rows[y*width+x]=uint32_t(h&4095)|(uint32_t(u&1023)<<12)|(uint32_t(v)<<22);
        }
    }
#else
    ;
#endif
};
inline const Dataset& data(){static const Dataset d;return d;}
inline double cubic(double t,double a,double b,double da,double db){
    return a+t*(da+t*(3*(b-a)-2*da-db+t*(da+db-2*(b-a))));
}
inline double sample(double u,double v){
    double i=std::floor(u),j=std::floor(v),t=u-i,s=v-j;
    auto q=data().rows+(int(i)&127)+width*(int(j)&127);
    auto row=[&](uint32_t a,uint32_t b){
        return cubic(t,int32_t(a<<20)>>20,int32_t(b<<20)>>20,int32_t(a<<10)>>22,int32_t(b<<10)>>22);
    };
    auto slope=[&](uint32_t a,uint32_t b){
        int x=int32_t(a)>>22,y=int32_t(b)>>22;
        return x+t*t*(3-2*t)*(y-x);
    };
    return .25*cubic(s,row(q[0],q[1]),row(q[width],q[width+1]),slope(q[0],q[1]),slope(q[width],q[width+1]));
}
inline lithosphere::Knot<F> unpackSlope(I q){
    F a=toF(_mm512_srai_epi32(_mm512_slli_epi32(q,20),20));
    F b=toF(_mm512_srai_epi32(_mm512_slli_epi32(q,10),22));
    F c=toF(_mm512_srai_epi32(q,22));
    return {a,b,c,0,0};
}
inline lithosphere::Knot<F> read(I index,const uint32_t* base){
#ifdef __AVX512F__
    I q=_mm512_i32gather_epi32(index,base,4);
#else
    I q=_mm512_i32gather_epi32(reinterpret_cast<const int*>(base),index,4);
#endif
    return unpackSlope(q);
}
template<bool grad> inline lithosphere::Result<F> sample(F u,F v){
    F i=floorF(u),j=floorF(v);
    I x=_mm512_and_si512(toI(i),ivec(127)),y=_mm512_and_si512(toI(j),ivec(127));
    I spot=addi(x,muli(y,width));
    auto p=data().rows;
    return lithosphere::hermite<grad>(u-i,v-j,read(spot,p),read(spot,p+1),read(spot,p+width),read(spot,p+width+1));
}
// The same hillslope used by server/trees.mjs. Evaluate the analytic
// derivative at a tree's physical root. The upper and lower profiles
// use distinct material axes. Crests visible between the old 516 m
// cells can reject a tree even when both parent slopes are gentle.
struct Response { double dx,dy; };
inline Response derivatives(double u,double v){
    double i=std::floor(u),j=std::floor(v),t=u-i,s=v-j;
    auto q=data().rows+(int(i)&127)+width*(int(j)&127);
    auto slope=[](double t,double a,double b,double da,double db){
        return da+t*(6*(b-a)-4*da-2*db+t*(3*(da+db)-6*(b-a)));
    };
    double h[2],du[2],dv[2],both[2];
    for(int k=0;k<2;k++){
        uint32_t a=q[k*width],b=q[k*width+1];
        double ha=int32_t(a<<20)>>20,hb=int32_t(b<<20)>>20;
        double ua=int32_t(a<<10)>>22,ub=int32_t(b<<10)>>22;
        double va=int32_t(a)>>22,vb=int32_t(b)>>22;
        h[k]=cubic(t,ha,hb,ua,ub);du[k]=slope(t,ha,hb,ua,ub);
        dv[k]=va+t*t*(3-2*t)*(vb-va);both[k]=6*t*(1-t)*(vb-va);
    }
    double dx=.25*cubic(s,du[0],du[1],both[0],both[1]);
    double dy=.25*slope(s,h[0],h[1],dv[0],dv[1]);
    return {.88*dx+.474*dy,-.474*dx+.88*dy};
}
struct Legacy {
    // Three river terraces carry the calibrated flight paths and trunk-tip
    // nests in rookery.hpp. Retain the hydrographic survey there and
    // taper its influence over the neighbouring mountain profile.
    static constexpr int inner=2112*2112,outer=5580*5580,span=outer-inner;
    Vec terrace[3];
    float quiet=0;
    double gain=1;
    void protect(double x,double y,double z){
        int i=0;
        double best=1.e16;
        for(int site:{0,1,4}){
            const auto& p=lithosphere::soundings[site];
            double a=x-10.*p[0],b=y-10.*p[1],c=z-10.*p[2];
            terrace[i++]={float(a),float(b),float(c)};
            best=std::min(best,a*a+b*b+c*c);
        }
        double t=std::clamp((best-inner)/span,0.,1.);
        gain=t*t*(3-2*t);
        double d=std::sqrt(best);
        double margin=std::max({0.,d-5584.,2108.-d});
        quiet=float(margin*margin);
    }
    float x0=0,y0=0,x1=0,y1=0,first=0,offset=0;
    double init(double x,double y,double z,double bed,double summit,double ridge){
        double u=-summit/55,v=(.797*x-.561*y+.227*z)/97+0.00275*ridge;
        double i=.88*u-.474*v,j=.474*u+.88*v;
        double a=sample(i,j);
        double p=(-ridge-0.997*a)/12.3,q=(.429*x+.883*y+.184*z)/25-0.0035*summit;
        double m=.88*p-.474*q,n=.474*p+.88*q;
        auto fold=[](double t){return float(t-N*std::floor(t/N+.5));};
        x0=fold(i);y0=fold(j);x1=fold(m);y1=fold(n);first=float(a);
        double c=sample(m,n);
        double t=std::clamp((bed-8047.)/406.,0.,1.),b=t*t*(3-2*t);
        protect(x,y,z);
        double change=gain*b*(0.126*(bed-8047.)+2.41*a+0.491*c);
        offset=float(change);
        return change;
    }
    Vec support(Vec g,Vec mid,Vec rim,double altitude)const{
        if(altitude<=8047.||!gain)return g;
        auto a=derivatives(x0,y0),b=derivatives(x1,y1);
        double t=std::clamp((altitude-8047.)/406.,0.,1.),mask=gain*t*t*(3-2*t);
        auto part=[&](double slope,double m,double r,double e,double j){
            double du=-m/55,dv=e/97+0.00275*r;
            double first=a.dx*du+a.dy*dv;
            double dp=(-r-0.997*first)/12.3,dq=j/25-0.0035*m;
            double second=b.dx*dp+b.dy*dq;
            return float(slope+mask*(0.126*slope+2.41*first+0.491*second));
        };
        return {part(g.x,mid.x,rim.x,.797,.429),part(g.y,mid.y,rim.y,-.561,.883),part(g.z,mid.z,rim.z,.227,.184)};
    }
    template<bool grad> inline F change(F start,V dp,F footprint,F mid,F rim,
                                       V gm,V gr,V normal,V& slope)const{
        F h=start-offset;
        F t=sat(h*(1.f/406)),mask=ease(t)*smooth(9136.f,2910.f,footprint);
        if(!any(mask>0))return -offset;
        F apron=float(gain);
        V da(0);
        if(!quiet||any(dot(dp,dp)>quiet)){
            apron=1;
            for(Vec mark:terrace){
                V to=V(mark)+dp;
                F a=sat((dot(to,to)-float(inner))*(1.f/span));
                apron=lo(apron,ease(a));
                if constexpr(grad)da=da+to*((12.f/span)*a*(1-a));
            }
        }
        if(!any(apron>0))return -offset;
        F c0=smooth(217.f,42.f,footprint),c1=smooth(64.f,11.f,footprint);
        F broad=0,fine=0;
        V a(0),b(0);
        if(any(c0>0)){
            V firstAxis(.797f,-.561f,.227f);
            F du=-mid*(1.f/55),dv=dot(firstAxis,dp)*(1.f/97)+0.00275f*rim;
            auto cell=sample<grad>(x0+.88f*du-.474f*dv,y0+.474f*du+.88f*dv);
            broad=.25f*cell.h;
            if constexpr(grad){
                V mu=gm*(-1.f/55),mv=firstAxis*(1.f/97)+gr*0.00275f;
                a=mu*(.22f*cell.hx+.1185f*cell.hy)+mv*(-.1185f*cell.hx+.22f*cell.hy);
            }
            if(any(c1>0)){
                V secondAxis(.429f,.883f,.184f);
                F ds=(-rim-0.997f*(broad-first))*(1.f/12.3f);
                F dt=dot(secondAxis,dp)*(1.f/25)-0.0035f*mid;
                auto small=sample<grad>(x1+.88f*ds-.474f*dt,y1+.474f*ds+.88f*dt);
                fine=.25f*small.h;
                if constexpr(grad){
                    V ms=(-gr-a*0.997f)*(1.f/12.3f),mt=secondAxis*(1.f/25)-gm*0.0035f;
                    b=ms*(.22f*small.hx+.1185f*small.hy)+mt*(-.1185f*small.hx+.22f*small.hy);
                }
            }
        }
        F profile=0.126f*h+2.41f*c0*broad+0.491f*c1*fine;
        if constexpr(grad){
            F gate=(6.f/406.f)*t*(1.f-t)*smooth(9136.f,2910.f,footprint);
            slope=(normal*(gate*profile+0.126f*mask)+a*(2.41f*mask*c0)+b*(0.491f*mask*c1))*apron+da*(mask*profile);
        }
        return apron*mask*profile-offset;
    }
};
#include "incision.hpp"
inline double add(double x,double y,double z,double bed,double summit,double ridge,double modern=-1.){
    if(bed<=8047.)return 0.;
    Coordinates c;
    return c.init<true>(x,y,z,bed,summit,ridge,modern);
}
} // namespace fan
